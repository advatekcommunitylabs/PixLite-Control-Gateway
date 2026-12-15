import {colourMaximum, colourHsv, hsvChannels, dimmedChannels, type ColourResolution} from '../mock/colour-values.ts';
import * as M from '../mock/model-policy.ts';
import * as L from '../mock/i18n.ts';
import './output-controls.css';
import type { PanelProfileSession } from './cue-profile.ts';
import type { Language, PanelCueColour, WhiteOrder } from '../mock/types.ts';
import { ControllerReadError, playPanelMedia, readPanelIntensity, type ControllerPlay, type DiscoveredController, type IntensityReading } from './discovery.ts';
import { colourLabels, physicalColourChannels, coveringColourLayout, readPanelColourLayout, type ControllerColourLayout } from './colour.ts';

type Surface = 'web' | 'panel';
interface Context {
  session: PanelProfileSession | null;
  epoch: number;
  authorized: boolean;
  draft: boolean;
  blocked: boolean;
  webActive: boolean;
  panelActive: boolean;
  controllers: DiscoveredController[];
}
interface Options {
  kind: 'colour' | 'intensity';
  presets?(): import('../mock/colour-presets.ts').ColourPresets;
  context(): Context;
  busy(kind: 'read' | 'write', active: boolean): void;
  activity(): void;
  panelLanguage?(): {code: Language; values: Record<string,string>} | undefined;
  selection?: {
    current(): {key: string; colour: PanelCueColour | null; targets?: DiscoveredController[]} | null;
    use(mac: string, colour: PanelCueColour): void;
  };
}
interface Pending {
  kind: 'read' | 'write';
  source: Surface;
  session: PanelProfileSession;
  epoch: number;
  target: DiscoveredController;
  expires: number;
  command?: ControllerPlay;
  selectionKey?: string;
}
const escape = (value: string | number) => String(value).replace(/[&<>"']/g, char =>
  ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'}[char]!));

export function controllerDisplayName(roster: readonly DiscoveredController[], controller: DiscoveredController) {
  const peers = roster.filter(item => item.mac !== controller.mac && item.model === controller.model);
  if (!peers.length) return controller.model;
  let size = 4;
  while (size < 12 && peers.some(item => item.mac.slice(-size) === controller.mac.slice(-size))) size += 2;
  return `[${controller.mac.slice(-size)}] ${controller.model}`;
}

/** Installed transport and selections are deliberately independent of the mock runtime. */
export class InstalledOutputControls {
  #options: Options;
  #target = '';
  #selectionKey = '';
  #initial: PanelCueColour | null = null;
  #values = [241, 90, 44, 0, 0];
  #fine = false;
  #resolution: ColourResolution = '8Bit';
  #rgbLevel = 65535;
  #snapshot: {session: PanelProfileSession; mac: string; layout: ControllerColourLayout | null;
    order?: WhiteOrder; outputs: IntensityReading[]; playbackEnabled: boolean; expires: number} | null = null;
  #output = 0;
  #percent = 70;
  #views: HTMLElement[] = [];
  #wired = new WeakSet<HTMLElement>();
  #markup = new WeakMap<HTMLElement, string>();
  #layouts = new Map<string, {layout: ControllerColourLayout; order: WhiteOrder; physicalOrder: WhiteOrder}>();
  #layoutSession: PanelProfileSession | null = null;
  #pending: Pending | null = null;
  #request: AbortController | null = null;
  #running = false;
  #message = 'Read the controller pixel layout before choosing a color.';
  #timer: ReturnType<typeof setTimeout> | undefined;
  #layoutTimer: ReturnType<typeof setTimeout> | undefined;
  #wheelPointer: {element: HTMLElement; id: number} | null = null;
  #armedAction: HTMLButtonElement | null = null;
  #dialog: HTMLDialogElement;

  constructor(options: Options) {
    this.#options = options;
    if (options.kind === 'intensity') this.#message = 'Read the available outputs before choosing an intensity.';
    this.#dialog = document.createElement('dialog');
    this.#dialog.className = 'installed-colour-dialog';
    this.#dialog.setAttribute(this.#field('-dialog'), '');
    this.#dialog.setAttribute('aria-labelledby', this.#field('-dialog-title'));
    document.body.append(this.#dialog);
    this.#dialog.addEventListener('cancel', event => { event.preventDefault(); this.#cancel(); });
    this.#dialog.addEventListener('click', event => {
      const action = (event.target as Element).closest<HTMLElement>('[data-colour-dialog]')?.dataset.colourDialog;
      if (action === 'cancel') this.#cancel();
      if (action === 'confirm') void this.#confirm();
    });
    document.addEventListener('visibilitychange', () => this.sync());
    document.addEventListener('pointerdown', event => {
      this.#armedAction = event.target instanceof Element ? event.target.closest<HTMLButtonElement>(`button[${this.#field('-action')}]`) : null;
    }, true);
    document.addEventListener('pointermove', event => {
      const pointer = this.#wheelPointer;
      if (pointer?.id === event.pointerId && (event.buttons & 1) === 0) { this.#wheelPointer = null; return; }
      const view = pointer?.element.closest<HTMLElement>(`[${this.#field()}]`);
      if (pointer?.id === event.pointerId && view) this.#wheel(view, event);
    });
    for (const name of ['pointerup', 'pointercancel'] as const) document.addEventListener(name, event => {
      const pointer = this.#wheelPointer;
      if (!pointer || pointer.id !== event.pointerId) return;
      this.#wheelPointer = null;
      if (pointer.element.hasPointerCapture(pointer.id)) pointer.element.releasePointerCapture(pointer.id);
    }, true);
  }

  #field(suffix = '') { return 'data-installed-' + (this.#options.selection ? 'cue-colour' : this.#options.kind) + suffix; }
  #surface(view: HTMLElement): Surface { return view.getAttribute(this.#field()) === 'panel' ? 'panel' : 'web'; }
  selectTarget(mac: string) {
    if (mac === this.#target) return;
    this.#cancel(); this.#target = mac; this.#snapshot = null;
  }

  #current(pending: Pending) {
    const context = this.#options.context();
    const target = context.session?.profile.controllers.find(controller => controller.mac === pending.target.mac);
    return !document.hidden && context.authorized && (!context.draft || !!this.#options.selection) && context.session === pending.session &&
      (!this.#options.selection || this.#options.selection.current()?.key === pending.selectionKey) &&
      context.epoch === pending.epoch && performance.now() < pending.expires && this.#target === pending.target.mac &&
      target?.ip === pending.target.ip && target.whiteOrder === pending.target.whiteOrder &&
      (pending.source === 'web' ? context.webActive : context.panelActive);
  }

  #ready() {
    const context = this.#options.context(), snapshot = this.#snapshot;
    return !this.#running && !context.blocked && (!context.draft || !!this.#options.selection) && context.authorized && !document.hidden &&
      snapshot && snapshot.session === context.session && snapshot.mac === this.#target &&
      performance.now() < snapshot.expires && (snapshot.playbackEnabled || !!this.#options.selection) &&
      (this.#options.kind === 'colour' ? snapshot.layout !== null : snapshot.outputs.some(output => output.output === this.#output));
  }
  #validValues() { return !this.#views.some(view=>view.querySelector('input[type=number]:invalid')); }
  #layout() { return this.#snapshot?.layout ?? this.#layouts.get(this.#target)?.layout; }
  #previewReady() {
    if (this.#options.kind === 'intensity') return this.#ready();
    const c = this.#options.context();
    return !c.blocked && (!c.draft || !!this.#options.selection) && c.authorized && !document.hidden;
  }
  #order() { return this.#snapshot?.order ?? this.#layouts.get(this.#target)?.order ?? this.#options.context().controllers.find(c => c.mac === this.#target)?.whiteOrder ?? 'unassigned'; }
  #active(view: HTMLElement) {
    const context = this.#options.context();
    return view.isConnected && !document.hidden && (this.#surface(view) === 'panel' ? context.panelActive : context.webActive);
  }

  sync() {
    const context = this.#options.context();
    if (this.#layoutSession !== context.session || !context.authorized) { this.#layouts.clear(); this.#layoutSession = context.session; }
    if (this.#options.selection) {
      const selected = context.webActive && context.authorized ? this.#options.selection.current() : null;
      if ((selected?.key ?? '') !== this.#selectionKey) {
        this.#cancel(); this.#snapshot = null;
        this.#layouts.clear();
        this.#selectionKey = selected?.key ?? '';
        this.#initial = selected?.colour ?? null;
        this.#resolution = this.#initial?.colorRes ?? '8Bit';
        this.#rgbLevel = this.#initial?.rgbLevel ?? 65535;
        this.#values = this.#initial ? [...this.#initial.values, 0, 0].slice(0, 5) : [241, 90, 44, 0, 0];
      }
    }
    if (document.hidden) { this.#wheelPointer = null; this.#armedAction = null; }
    this.#views = [...document.querySelectorAll<HTMLElement>(`[${this.#field()}]`)];
    if (this.#snapshot && (this.#snapshot.session !== context.session || !context.authorized ||
        performance.now() >= this.#snapshot.expires)) {
      this.#snapshot = null;
      this.#message = 'Readback expired. Refresh before applying.';
    }
    if (this.#pending && !this.#current(this.#pending)) {
      this.#message = this.#running && this.#pending.kind === 'write' ? 'Outcome unknown. Check the controller.' : 'Read or confirmation canceled.';
      this.#cancel();
    }
    if (!context.controllers.some(controller => controller.mac === this.#target)) {
      this.#target = context.controllers[0]?.mac ?? '';
      this.#values[3] = this.#values[4] = 0;
      this.#snapshot = null;
    }
    for (const view of this.#views) {
      if (!this.#wired.has(view)) {
        this.#wired.add(view);
        view.addEventListener('click', event => this.#click(view, event));
        view.addEventListener('input', event => this.#input(event));
        view.addEventListener('change', event => {
          const select = event.target;
          if (!(select instanceof HTMLSelectElement) || !this.#active(view)) return;
          if (this.#running || this.#options.context().blocked) return;
          if (select.hasAttribute('data-installed-output')) {
            const output = this.#snapshot?.outputs.find(output => output.output === Number(select.value));
            if (!this.#ready() || !output) return;
            this.#cancel(); this.#output = output.output; this.#percent = Math.round(output.programmedFactor * 100 / 255);
            this.#render(); return;
          }
          if (select.hasAttribute('data-installed-resolution') && this.#previewReady()) {
            if (select.value !== '8Bit' && select.value !== '16Bit') return;
            const maximum=colourMaximum(select.value),previous=colourMaximum(this.#resolution);
            this.#values=this.#values.map(value=>Math.round(value*maximum/previous));
            this.#resolution=select.value;this.#initial=null;this.#render();return;
          }
          if (!select.hasAttribute(this.#field('-target'))) return;
          this.#cancel(); this.#target = select.value; this.#snapshot = null;
          this.#values[3] = this.#values[4] = 0; this.#message = 'Read the controller before choosing a new value.';
          this.#render();
        });
        view.addEventListener('pointerdown', event => this.#wheel(view, event));
        view.addEventListener('keydown', event => {
          const fine = (event.target as Element).closest<HTMLElement>('.installed-fine');
          if (fine && event.key === 'Escape') {
            event.preventDefault();
            this.#toggleFine(view,false);
            return;
          }
          if (fine && event.key === 'Tab') {
            const fields = [...fine.querySelectorAll<HTMLElement>('button:enabled,select:enabled,input:enabled')];
            const edge = fields[event.shiftKey ? 0 : fields.length-1];
            if (document.activeElement === fine || document.activeElement === edge) {
              event.preventDefault();
              fields[event.shiftKey ? fields.length-1 : 0]?.focus();
            }
            return;
          }
          if (!(event.target as Element).closest('[data-installed-wheel]') || !this.#active(view) || !this.#previewReady() ||
              !['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End'].includes(event.key)) return;
          event.preventDefault();
          this.#options.activity();
          const hsv = colourHsv(this.#values,colourMaximum(this.#resolution));
          if (event.key === 'ArrowLeft') hsv.h -= 3;
          else if (event.key === 'ArrowRight') hsv.h += 3;
          else if (event.key === 'ArrowUp') hsv.s += .05;
          else if (event.key === 'ArrowDown') hsv.s -= .05;
          else hsv.s = event.key === 'Home' ? 0 : 1;
          this.#setHsv(hsv.h, hsv.s, hsv.v || 1);
        });
      }
    }
    this.#render();
  }

  #paint(view: HTMLElement, markup: string) {
    if (this.#markup.get(view) === markup) return;
    const fineWasFocused = view.querySelector('.installed-fine')?.contains(document.activeElement);
    view.innerHTML = markup;
    if (fineWasFocused) view.querySelector<HTMLElement>('.installed-fine')?.focus({preventScroll: true});
    this.#markup.set(view, markup);
  }

  #localized<T>(view: HTMLElement, render: () => T): T {
    const language=this.#surface(view)==='panel' ? this.#options.panelLanguage?.() : undefined;
    return language ? L.withCatalog(language.code,language.values,render) : render();
  }

  #render() {
    const views=this.#views;
    try {
      for(const view of views) {
        this.#views=[view];
        this.#localized(view,()=>this.#renderCurrent());
      }
    } finally { this.#views=views; }
  }

  #renderCurrent() {
    if (this.#options.kind === 'intensity') { this.#renderIntensity(); return; }
    const context = this.#options.context();
    const target = context.controllers.find(controller => controller.mac === this.#target);
    const layout = this.#layout();
    const labels = layout ? colourLabels(layout, this.#order(), this.#layouts.get(this.#target)?.physicalOrder ?? target?.whiteOrder ?? 'unassigned') : ['Red', 'Green', 'Blue'];
    const disabled = this.#previewReady() ? '' : 'disabled', actionDisabled = this.#ready() ? '' : 'disabled';
    for (const view of this.#views) {
      const panel = this.#surface(view) === 'panel';
      const channelLabels = panel && layout?.channels === 4 ? [...labels.slice(0, 3), 'White (W)'] : labels;
      view.className = panel ? 'p-installed-colour' : 'installed-colour-web stack';
      const limit = colourMaximum(this.#resolution);
      const channels = channelLabels.map((label,index) => panel && !this.#fine && index < 3 ? '' :
        `<label style="--channel:${index}"><span>${L.html(label)}</span><input type="range" min="0" max="${limit}" data-installed-channel="${index}" aria-label="${L.html(panel ? 'Panel {0} channel' : 'Web {0} channel', L.html(label))}" ${disabled}><input type="number" required min="0" max="${limit}" data-installed-value="${index}" aria-label="${L.html('Preview {0}',L.text(label))}" ${disabled}></label>`).join('');
      if (panel && this.#fine) {
        this.#paint(view,`<section class="installed-fine" role="dialog" aria-modal="true" tabindex="-1" aria-label="${L.html('Fine tune')}">
          <h3>${L.html('Fine tune')}</h3>${this.#resolutionControl(disabled)}
          <button data-installed-colour-action="fine-back">${L.html('Back')}</button>
          <p><strong data-installed-fine-target>${escape(target ? controllerDisplayName(context.controllers, target) : '')}</strong>${L.html(this.#resolution==='16Bit'?'16-bit preview values (0-65535)':'8-bit preview values (0-255)')}</p>
          <div class="installed-colour-channels">${channels}</div><small role="status">${escape(L.message(this.#message))}</small>
        </section>`);
        continue;
      }
      const markup = `${this.#options.selection ? '' : `<label class="installed-colour-target">${panel ? '' : L.text("Controller")}<select data-installed-colour-target aria-label="${L.html('Color controller')}" ${this.#running || context.blocked ? 'disabled' : ''}>
        ${context.controllers.map(controller => `<option value="${controller.mac}" ${controller.mac === this.#target ? 'selected' : ''}>${escape(panel ? controllerDisplayName(context.controllers, controller) : controller.model + ' (' + controller.ip + ')')}</option>`).join('')}</select></label>`}
        <button class="installed-colour-refresh" data-installed-colour-action="read" ${!target || this.#running || context.blocked || context.draft && !this.#options.selection || !context.authorized ? 'disabled' : ''}>${panel ? L.text("Refresh") : L.text("Read pixel layout")}</button>
        <div class="installed-colour-wheel" data-installed-wheel role="slider" aria-label="${L.html(panel ? 'Panel color picker' : 'Web color picker')}" aria-disabled="${!!disabled}" tabindex="${disabled ? -1 : 0}" aria-valuemin="0" aria-valuemax="359"><i></i></div>
        ${panel ? '' : `<label>${L.html('Hex colour{0}', '')}<input data-installed-colour-hex maxlength="7" ${disabled}></label>`}
        <div class="installed-colour-presets">${(this.#options.presets?.()??M.colourPresets(context.session?.profile.colourPresets)).map((colour, index) => `<button data-installed-colour-action="preset" data-channel="${index}" aria-label="${L.html('Colour')+' '+(index+1)}" title="${colour}" ${disabled}><i style="background:${colour}" aria-hidden="true"></i></button>`).join('')}</div>
        <p class="installed-colour-message" role="status">${layout && this.#ready() ? `${escape(layout.pixelType)} | ${layout.channels === 5 && this.#order() !== 'unassigned' ? 'RGBCCT' : ['RGB', 'RGBW', 'RGBWX'][layout.channels - 3]}<br>` : ''}${escape(L.message(this.#message))}</p>
        <div class="installed-colour-channels">${channels}</div>
        <label class="installed-rgb-level"><span>${L.html('RGB level')}</span><input type="range" min="0" max="65535" data-installed-rgb-level aria-label="${L.html('RGB level')}" ${disabled}><output data-installed-rgb-value></output></label>
        ${panel ? `<button class="installed-fine-open" data-installed-colour-action="fine" ${disabled}>${L.html('Fine tune')}</button>` : this.#resolutionControl(disabled)}
        <div class="installed-colour-actions"><button data-installed-colour-action="colour" ${panel ? 'disabled' : actionDisabled}>${this.#options.selection ? L.text("Use colour") : L.html('Apply colour')}</button>${this.#options.selection ? '' : `<button data-installed-colour-action="live" ${panel ? 'disabled' : actionDisabled}>${L.html("Return to Live")}</button>`}</div>`;
      this.#paint(view, this.#options.selection ? markup.replaceAll('data-installed-colour', this.#field()) : markup);
    }
    this.#updateValues();
  }

  #renderIntensity() {
    const context = this.#options.context(), outputs = this.#snapshot?.outputs ?? [];
    const selected = outputs.find(output => output.output === this.#output);
    const disabled = this.#ready() ? '' : 'disabled';
    for (const view of this.#views) {
      const panel = this.#surface(view) === 'panel';
      view.className = panel ? 'p-output-intensity' : 'installed-intensity-web stack';
      this.#paint(view, `<div class="installed-intensity-target"><label>${panel ? '' : L.text("Controller")}<select aria-label="${L.html('Intensity controller')}" ${this.#field('-target')} ${this.#running || context.blocked ? 'disabled' : ''}>
        ${context.controllers.map(controller => `<option value="${controller.mac}" ${controller.mac === this.#target ? 'selected' : ''}>${escape(panel ? controllerDisplayName(context.controllers, controller) : controller.model + ' (' + controller.ip + ')')}</option>`).join('')}</select></label>
        <button ${panel ? `class="p-header-refresh" aria-label="${L.html('Refresh')}"` : ''} ${this.#field('-action')}="read" ${!this.#target || this.#running || context.blocked || context.draft || !context.authorized ? 'disabled' : ''}>${panel ? window.PanelIcons.replay.replace('<svg ', '<svg class="icon" aria-hidden="true" ') : L.html("Read intensity")}</button></div>
        <label class="installed-intensity-output">${L.html("Output")}<select aria-label="${L.html('Intensity output')}" data-installed-output ${disabled}>${outputs.map(output =>
          `<option value="${output.output}" ${output.output === this.#output ? 'selected' : ''}>${output.output ? L.html('Aux {0}', L.number(output.output)) : L.html('Pixels')}</option>`).join('') || `<option>${L.html("Unavailable")}</option>`}</select></label>
        <p class="installed-intensity-value" data-installed-percent></p>
        <p class="installed-intensity-readback">${selected ? `${L.html(selected.highPriority ? 'High programmed priority' : 'Low programmed priority')}<br>${L.html('Live {0}/255 | Programmed {1}/255', L.number(selected.liveFactor), L.number(selected.programmedFactor))}` : L.text("No current intensity readback.")}</p>
        <input data-installed-level type="range" min="0" max="100" aria-label="${L.html(panel ? 'Panel requested intensity' : 'Web requested intensity')}" ${disabled}>
        <p class="installed-intensity-message" role="status">${escape(L.message(this.#message))}</p>
        <div class="installed-colour-actions"><button ${this.#field('-action')}="intensity-set" ${panel ? 'disabled' : disabled}>${L.html("Apply intensity")}</button>
        <button ${this.#field('-action')}="intensity-release" ${panel ? 'disabled' : disabled}>${L.html("Release override")}</button></div>`);
    }
    this.#updateIntensity();
  }

  #resolutionControl(disabled: string) { return `<select data-installed-resolution aria-label="${L.html('Colour resolution')}" ${disabled}><option value="8Bit" ${this.#resolution==='8Bit'?'selected':''}>${L.html('8-bit')}</option><option value="16Bit" ${this.#resolution==='16Bit'?'selected':''}>${L.html('16-bit')}</option></select>`; }
  #precision() { return this.#resolution==='16Bit'||this.#rgbLevel!==65535 ? {colorRes:this.#resolution,rgbLevel:this.#rgbLevel} : {}; }
  #setHsv(h:number,s:number,v:number) { this.#initial=null;this.#values.splice(0,3,...hsvChannels(h,s,v,colourMaximum(this.#resolution)));this.#updateValues(); }
  #hex() { return '#' + this.#values.slice(0, 3).map(value => Math.round(value*255/colourMaximum(this.#resolution)).toString(16).padStart(2, '0')).join('').toUpperCase(); }
  #setHex(value: string) {
    const rgb = M.rgb(value);
    if (!rgb) return;
    this.#initial = null;
    this.#values.splice(0, 3, ...rgb.map(value=>value*(this.#resolution==='16Bit'?257:1)));
    this.#updateValues();
  }
  #updateValues() {
    const hsv = colourHsv(this.#values,colourMaximum(this.#resolution));
    const radians = (hsv.h - 90) * Math.PI / 180;
    for (const view of this.#views) {
      view.querySelectorAll<HTMLInputElement>('[data-installed-channel]').forEach(input => {
        const value = this.#values[Number(input.dataset.installedChannel)];
        input.value = String(value); input.style.setProperty('--level', value * 100 / colourMaximum(this.#resolution) + '%');
      });
      view.querySelectorAll<HTMLInputElement>('[data-installed-value]').forEach(output => {if(document.activeElement!==output)output.value=String(this.#values[Number(output.dataset.installedValue)]);});
      const level = view.querySelector<HTMLInputElement>('[data-installed-rgb-level]');
      if (level) { level.value = String(this.#rgbLevel); level.style.setProperty('--level', this.#rgbLevel*100/65535 + '%'); }
      const levelValue = view.querySelector<HTMLElement>('[data-installed-rgb-value]');
      if (levelValue) levelValue.textContent = this.#localized(view,()=>L.percent(Math.round(this.#rgbLevel*100/65535)));
      view.querySelectorAll<HTMLButtonElement>(`[${this.#field('-action')}=colour]`).forEach(button=>button.disabled=this.#surface(view)==='panel'||!this.#ready()||!this.#validValues());
      const hex = view.querySelector<HTMLInputElement>(`[${this.#field('-hex')}]`);
      if (hex && document.activeElement !== hex) hex.value = this.#hex();
      const wheel = view.querySelector<HTMLElement>('[data-installed-wheel]');
      const marker = wheel?.querySelector<HTMLElement>('i');
      if (wheel && marker) {
        wheel.setAttribute('aria-valuenow', String(Math.round(hsv.h) % 360));
        wheel.setAttribute('aria-valuetext', `Hue ${Math.round(hsv.h)} degrees, saturation ${Math.round(hsv.s * 100)} percent.`);
        marker.style.left = `${50 + Math.cos(radians) * hsv.s * 48}%`;
        marker.style.top = `${50 + Math.sin(radians) * hsv.s * 48}%`;
        marker.style.background = this.#hex();
      }
    }
  }
  #updateIntensity() {
    for (const view of this.#views) {
      const level = view.querySelector<HTMLInputElement>('[data-installed-level]');
      const value = view.querySelector<HTMLElement>('[data-installed-percent]');
      if (level) { level.value = String(this.#percent); level.style.setProperty('--level', this.#percent + '%'); }
      if (value) value.textContent = this.#localized(view,()=>L.percent(this.#percent));
    }
  }
  #input(event: Event) {
    if (!this.#previewReady() || !(event.target instanceof HTMLInputElement)) return;
    const view = event.target.closest<HTMLElement>(`[${this.#field()}]`);
    if (!view || !this.#active(view)) return;
    this.#options.activity();
    const input = event.target;
    if (this.#options.kind === 'intensity') {
      if (!input.hasAttribute('data-installed-level')) return;
      const percent = Number(input.value);
      if (!Number.isInteger(percent) || percent < 0 || percent > 100) return;
      this.#percent = percent;
      this.#updateIntensity();
      return;
    }
    if (input.hasAttribute('data-installed-rgb-level')) {
      const level = Number(input.value);
      if (Number.isInteger(level) && level>=0 && level<=65535) {this.#rgbLevel=level;this.#updateValues();}
      return;
    }
    this.#initial = null;
    if (input.hasAttribute(this.#field('-hex'))) { this.#setHex(input.value); return; }
    if (!input.hasAttribute('data-installed-channel') && !input.hasAttribute('data-installed-value')) return;
    const index = Number(input.dataset.installedChannel ?? input.dataset.installedValue), value = Number(input.value);
    if (!input.value || !input.checkValidity()) {
      for(const view of this.#views)view.querySelectorAll<HTMLButtonElement>(`[${this.#field('-action')}=colour]`).forEach(button=>button.disabled=true);
      return;
    }
    if (!Number.isInteger(index) || index < 0 || index >= (this.#layout()?.channels ?? 3) ||
        !Number.isInteger(value) || value < 0 || value > colourMaximum(this.#resolution)) return;
    this.#values[index] = value; this.#updateValues();
  }
  #wheel(view: HTMLElement, event: PointerEvent) {
    const wheel = event.type === 'pointermove' ? this.#wheelPointer?.element :
      (event.target as Element).closest<HTMLElement>('[data-installed-wheel]');
    if (!wheel || !view.contains(wheel) || !this.#active(view) || !this.#previewReady()) return;
    this.#options.activity();
    if (event.type === 'pointerdown') {
      if (event.button !== 0) return;
      event.preventDefault(); wheel.focus({preventScroll: true});
      this.#wheelPointer = {element: wheel, id: event.pointerId};
    } else if (this.#wheelPointer?.id !== event.pointerId) return;
    const box = wheel.getBoundingClientRect(), x = (event.clientX - box.left) / box.width - .5, y = (event.clientY - box.top) / box.height - .5;
    this.#setHsv(Math.atan2(y, x) * 180 / Math.PI + 90, Math.min(1, Math.hypot(x, y) * 2), colourHsv(this.#values,colourMaximum(this.#resolution)).v || 1);
  }
  #toggleFine(view: HTMLElement, open: boolean) {
    this.#fine = open;
    this.#render();
    view.querySelector<HTMLElement>(open ? '.installed-fine' : '.installed-fine-open')?.focus({preventScroll: true});
  }

  #click(view: HTMLElement, event: MouseEvent) {
    const button = (event.target as Element).closest<HTMLButtonElement>(`[${this.#field('-action')}]`);
    if (!button || button.disabled || !this.#active(view)) return;
    if (event.detail !== 0 && button !== this.#armedAction) return;
    this.#armedAction = null;
    this.#options.activity();
    const action = button.getAttribute(this.#field('-action'));
    if (this.#surface(view) === 'panel' && (action === 'fine-back' || action === 'fine' && this.#previewReady())) {
      this.#toggleFine(view,action === 'fine');
      return;
    }
    if (action === 'preset' && this.#previewReady()) {
      this.#initial = null;
      const channel = Number(button.dataset.channel);
      if (Number.isInteger(channel) && channel >= 0 && channel < 3) {
        const colour=(this.#options.presets?.()??M.colourPresets(this.#options.context().session?.profile.colourPresets))[channel];
        this.#setHex(colour);
      }
      return;
    }
    const context = this.#options.context(), target = context.session?.profile.controllers.find(controller => controller.mac === this.#target);
    if (!context.session || !target || !context.authorized || context.draft && !this.#options.selection || context.blocked || this.#running ||
        this.#pending || document.querySelector('dialog[open]')) return;
    if (action !== 'read' && this.#surface(view) === 'panel') return;
    if (action === 'colour' && !this.#validValues()) return;
    if (this.#options.selection && action !== 'read') {
      const layout = this.#snapshot?.layout;
      if (action !== 'colour' || !this.#ready() || !layout || !this.#selectionKey ||
          this.#options.selection.current()?.key !== this.#selectionKey) return;
      this.#options.selection.use(target.mac, {pixelType: layout.pixelType, channels: layout.channels,
        whiteMode: layout.channels === 5 && this.#order() !== 'unassigned' ? 'warm-cool' : 'raw',
        values: this.#values.slice(0, layout.channels),...this.#precision()});
      return;
    }
    const intensity = action === 'intensity-set' || action === 'intensity-release';
    const allowed = this.#options.kind === 'colour' ? action === 'colour' || action === 'live' : intensity;
    if (action !== 'read' && (!this.#ready() || !allowed)) return;
    const pending: Pending = {kind: action === 'read' ? 'read' : 'write', source: this.#surface(view),
      session: context.session, epoch: context.epoch, target: {...target}, expires: performance.now() + 30000,
      selectionKey: this.#options.selection ? this.#selectionKey : undefined};
    if (action === 'colour' && this.#snapshot?.layout) pending.command = {action: 'colour', mac: target.mac, revision: context.session.profile.revision,
      pixelType: this.#snapshot.layout.pixelType, channels: physicalColourChannels(this.#snapshot.layout, target.whiteOrder ?? 'unassigned', this.#values.slice(0, this.#snapshot.layout.channels),this.#resolution),...this.#precision()};
    if (action === 'live') pending.command = {action: 'live', mac: target.mac, revision: context.session.profile.revision};
    if (action === 'intensity-set') pending.command = {action, mac: target.mac, revision: context.session.profile.revision, output: this.#output, percent: this.#percent};
    if (action === 'intensity-release') pending.command = {action, mac: target.mac, revision: context.session.profile.revision, output: this.#output};
    this.#pending = pending;
    const title = action === 'read' ? this.#options.kind === 'colour' ? 'Read pixel layout' : 'Read intensity' : action === 'colour' ? 'Confirm color' : intensity ? 'Confirm intensity' : 'Confirm Return to Live';
    const detail = pending.command?.action === 'colour' ? `${escape(pending.command.pixelType)} | ${this.#resolution==='16Bit'?'16-bit':'8-bit'}<br>${dimmedChannels(pending.command.channels,pending.command.rgbLevel).map((value, index) => `${['R', 'G', 'B', 'W', 'X'][index]} ${value}`).join(' | ')}` : intensity ? `${this.#output ? L.html('Aux {0}', L.number(this.#output)) : L.html('Pixels')}<br>${action === 'intensity-set' ? L.html('Set programmed intensity to {0}% at high priority.', L.number(this.#percent)) : L.html('Release programmed priority to the live source.')}<br>${L.html('Playback mode stays unchanged.')}` : action === 'live' ? L.html('Return outputs to the configured live inputs.') : L.html('This reads the controller without changing output.');
    this.#dialog.innerHTML = `<h2 id="${this.#field('-dialog-title')}">${L.html(title)}</h2><p>${escape(pending.source === 'panel' ? controllerDisplayName(context.controllers, target) : target.model + ' (' + target.ip + ')')}</p><p>${detail}</p>
      <label>${L.html('Operator password (if required)')}<input data-colour-password type="password" maxlength="127" autocomplete="off"></label>
      <div class="row"><button data-colour-dialog="cancel">${L.html('Cancel')}</button><button data-colour-dialog="confirm">${L.html(action === 'read' ? 'Read controller' : 'Apply on controller')}</button></div>`;
    this.#dialog.showModal();
    clearTimeout(this.#timer);
    this.#timer = setTimeout(() => { if (this.#pending === pending && !this.#running) { this.#message = 'Confirmation expired. No action was sent.'; this.#cancel(); this.#render(); } }, 30000);
  }
  #cancel() {
    clearTimeout(this.#timer);
    this.#request?.abort();
    if (!this.#running) this.#pending = null;
    const password = this.#dialog.querySelector<HTMLInputElement>('[data-colour-password]');
    if (password) password.value = '';
    if (this.#dialog.open) this.#dialog.close();
  }
  async #confirm() {
    const pending = this.#pending;
    if (this.#options.selection && pending?.kind === 'write') { this.#cancel(); return; }
    if (!pending || this.#running || !this.#current(pending) || this.#options.context().blocked) { this.#cancel(); return; }
    const password = this.#dialog.querySelector<HTMLInputElement>('[data-colour-password]')?.value ?? '';
    this.#cancel();
    this.#pending = pending;
    this.#snapshot = null;
    this.#running = true;
    this.#request = new AbortController();
    this.#message = pending.kind === 'read' ? 'Reading controller' : 'Checking controller before applying';
    this.#options.busy(pending.kind, true);
    this.#render();
    try {
      if (pending.kind === 'read' && this.#options.kind === 'colour') {
        const members = [];
        for (const target of this.#options.selection?.current()?.targets ?? [pending.target]) {
          const layout = await readPanelColourLayout(pending.session.code, target.mac, pending.session.profile.revision, password, this.#request.signal);
          if (!this.#current(pending)) return;
          members.push({layout, order: target.whiteOrder ?? 'unassigned'});
        }
        const {layout, order} = coveringColourLayout(members);
        const orders = members.filter(member => member.layout.channels === 5).map(member => member.order);
        const physicalOrder = orders.every(value => value === orders[0]) ? orders[0] ?? 'unassigned' : 'unassigned';
        if (this.#current(pending)) {
          this.#snapshot = {session: pending.session, mac: pending.target.mac, layout, order, outputs: [], playbackEnabled: layout.playbackEnabled, expires: performance.now() + 30000};
          this.#layouts.set(pending.target.mac,{layout,order,physicalOrder});
          if (this.#options.selection && this.#initial) {
            const assigned = layout.channels === 5 && order !== 'unassigned';
            if (layout.pixelType === this.#initial.pixelType && layout.channels === this.#initial.channels &&
                this.#initial.whiteMode === (assigned ? 'warm-cool' : 'raw')) this.#values = [...this.#initial.values, 0, 0].slice(0, 5);
            else this.#values[3] = this.#values[4] = 0;
            this.#initial = null;
          }
          for (let i = layout.channels; i < 5; ++i) this.#values[i] = 0;
          this.#message = this.#options.selection ? 'Preview only. Use colour, then save the cue.' : layout.playbackEnabled ? 'Preview only' : 'Live playback is disabled on this build.';
        }
      } else if (pending.kind === 'read') {
        const reading = await readPanelIntensity(pending.session.code, pending.target.mac, pending.session.profile.revision, password, this.#request.signal);
        if (this.#current(pending)) {
          this.#snapshot = {session: pending.session, mac: pending.target.mac, layout: null, ...reading, expires: performance.now() + 30000};
          const selected = reading.outputs.find(output => output.output === this.#output) ?? reading.outputs[0];
          this.#output = selected.output; this.#percent = Math.round(selected.programmedFactor * 100 / 255);
          this.#message = reading.playbackEnabled ? 'Preview only' : 'Live playback is disabled on this build.';
        }
      } else if (pending.command && !this.#options.selection) {
        const outcome = await playPanelMedia(pending.session.code, pending.command, password, this.#request.signal);
        if (this.#current(pending)) this.#message = {blocked: 'Blocked before sending. Read the controller again.', rejected: 'Controller refused the change.',
          accepted: 'Accepted. Readback did not match.', unknown: 'Outcome unknown. Check the controller.',
          verified: pending.command.action === 'colour' ? 'Controller readback confirmed color.' :
            pending.command.action === 'live' ? 'Controller readback confirmed Live.' : 'Controller readback confirmed intensity.'}[outcome];
      }
    } catch (error) {
      if (this.#current(pending)) this.#message = pending.kind === 'write' ? 'Outcome unknown. Check the controller.' : error instanceof ControllerReadError ? {
        password: 'Check the controller Operator password.', operator: 'Enable Operator access on this controller.',
        identity: 'Verify controller identity in PixLites.', protocol: 'Controller response invalid. Verify it in PixLites.',
        transport: 'Controller connection failed. Verify it in PixLites.', unavailable: 'Check Ethernet and controller access.',
        panel: 'Panel request failed. Check Ethernet and try again.', timeout: 'Controller read timed out. Read again.',
        expired: 'Reading expired or canceled. Read again.',
      }[error.reason] : 'Controller reading unavailable. Read again to retry.';
    } finally {
      if (!this.#current(pending)) {
        this.#snapshot = null;
        this.#message = pending.kind === 'write' ? 'Outcome unknown. Check the controller.' : 'Reading expired or canceled. Read again.';
      }
      this.#running = false; this.#request = null; this.#pending = null;
      const current = this.#options.context();
      if (current.session === pending.session && current.epoch === pending.epoch) this.#options.busy(pending.kind, false);
      clearTimeout(this.#timer);
      clearTimeout(this.#layoutTimer);
      if (this.#snapshot) {
        const snapshot = this.#snapshot;
        this.#layoutTimer = setTimeout(() => {
          if (this.#snapshot !== snapshot) return;
          this.#snapshot = null; this.#message = 'Readback expired. Refresh before applying.'; this.#cancel(); this.#render();
        }, 30000);
      }
      this.#render();
    }
  }
}
