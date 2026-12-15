import {defaultOscPort, oscAddress, validIpv4, validOscPort} from '../../../installer/osc-settings.mjs';
import * as L from '../mock/i18n.ts';
import type {PanelProfileSession} from './cue-profile.ts';
import {PanelEthernetAccessError} from './ethernet.ts';
import {requestPanelSettings} from './services.ts';

interface OscSettings {
  sender: string;
  port: number;
  revision: number;
  cues: string[];
  oscVersion: 1;
}

function validSender(sender: string): boolean {
  const firstOctet = Number(sender.split('.')[0]);
  return validIpv4(sender) && firstOctet !== 127 && firstOctet < 224;
}

function decode(value: unknown): OscSettings {
  if (!value || typeof value !== 'object' || !('oscVersion' in value) || value.oscVersion !== 1 ||
      !('revision' in value) || typeof value.revision !== 'number' || !Number.isInteger(value.revision) ||
      value.revision < 1 || value.revision > 0xffffffff || !('port' in value) || typeof value.port !== 'number' ||
      !('sender' in value) || typeof value.sender !== 'string' || !('cues' in value) || !Array.isArray(value.cues) ||
      (value.port === 0 ? value.sender !== '' || value.cues.length !== 0 :
        !validOscPort(value.port, 1) || !validSender(value.sender) || !value.cues.length || value.cues.length > 32 ||
        value.cues.some(id => typeof id !== 'string' || id.length === 0 || id.length > 24) || new Set(value.cues).size !== value.cues.length))
    throw Error('Settings unconfirmed. Refresh to check.');
  return value as OscSettings;
}

export class PanelOscUI {
  #settings: OscSettings | null = null;
  #draft = {enabled:false, sender:'', port:String(defaultOscPort), rebuild:false};
  #request: AbortController | null = null;
  #error = '';
  #saved = false;
  #session: () => PanelProfileSession | null;
  #renderPage: () => void;
  #expired: (message: string) => void;
  #escape: (value: unknown) => string;

  constructor(session: () => PanelProfileSession | null, render: () => void, expired: (message: string) => void, escape: (value: unknown) => string) {
    this.#session = session;
    this.#renderPage = render;
    this.#expired = expired;
    this.#escape = escape;
  }

  clear() {
    this.#request?.abort();
    this.#request = this.#settings = null;
    this.#draft = {enabled:false, sender:'', port:String(defaultOscPort), rebuild:false};
    this.#error = '';
    this.#saved = false;
  }

  edit(input: HTMLInputElement, change: boolean) {
    if (!this.#settings || this.#request || !this.#session()) return;
    const field = input.dataset.osc;
    const clearStatus = this.#saved || Boolean(this.#error);
    this.#saved = false;
    this.#error = '';
    if (field === 'sender' || field === 'port') this.#draft[field] = input.value;
    const toggle = change && (field === 'enabled' || field === 'rebuild');
    if (toggle) {
      this.#draft[field] = input.checked;
    }
    if (toggle || clearStatus) this.#renderPage();
  }

  render(): string {
    const settings = this.#settings, draft = this.#draft, busy = this.#request ? 'disabled' : '';
    const session = this.#session();
    const cues = session?.profile.pages.flatMap(page => page.cues) ?? [];
    const shown = settings?.port && !draft.rebuild ? settings.cues : cues.map(cue => cue.id);
    const fields = `
      <div class="grid-two"><label>${L.html('Sender IPv4 address')}<input data-osc="sender" inputmode="decimal" maxlength="15" spellcheck="false" value="${this.#escape(draft.sender)}" ${busy}></label>
      <label>${L.html('Gateway UDP port')}<input data-osc="port" type="number" min="1" max="65535" value="${this.#escape(draft.port)}" ${busy}></label></div>
      ${settings?.port && cues.map(cue => cue.id).join() !== settings.cues.join() ? `<label class="check"><input type="checkbox" data-osc="rebuild" ${draft.rebuild ? 'checked' : ''} ${busy}>${L.html('Rebuild cue numbers from panel order')}</label>` : ''}
      ${shown.length ? `<details><summary>${L.html(draft.rebuild || !settings?.port ? 'Preview cue numbers' : 'Saved cue numbers')}</summary><ul>${shown.map((id, i) => {
        const cue = cues.find(candidate => candidate.id === id);
        return `<li><code>${oscAddress(i + 1)}</code> · ${cue?.visible ? this.#escape(cue.label) : L.html('Unavailable')}</li>`;
      }).join('')}</ul></details>` : `<p>${L.html('No cues configured')}</p>`}`;
    return `<div class="card"><div class="card-head"><h3>${L.html('OSC input')}</h3></div><div class="card-body stack">
      ${this.#error ? `<p role="alert">${this.#escape(L.message(this.#error))}</p>` : this.#saved ? `<p role="status">${L.html('Saved')}</p>` : ''}
      ${settings ? `<label class="check"><input type="checkbox" data-osc="enabled" ${draft.enabled ? 'checked' : ''} ${busy}>${L.html('Accept OSC from one IPv4 sender')}</label>${draft.enabled ? fields : ''}` : ''}
      <div class="network-actions"><button data-action="osc-read" ${busy}>${L.html('Refresh')}</button>${settings ? `<button class="primary" data-action="osc-save" ${busy}>${L.html('Save changes')}</button>` : ''}</div></div></div>`;
  }

  async run(save: boolean): Promise<void> {
    const session = this.#session(), settings = this.#settings;
    if (!session || this.#request || save && !settings) return;
    const draft = this.#draft;
    const keepBindings = Boolean(settings?.port) && !draft.rebuild;
    const body = save && settings ? {revision:settings.revision, sender:draft.enabled ? draft.sender.trim() : '',
      port:draft.enabled ? Number(draft.port) : 0, ...(draft.enabled && keepBindings ? {keepBindings:true} : {})} : undefined;
    const expected = body && draft.enabled ? keepBindings && settings ? settings.cues : session.profile.pages.flatMap(page => page.cues.map(cue => cue.id)) : [];
    if (body && settings && settings.revision !== session.profile.revision) {
      this.#error = 'The panel profile changed. Sign out and sign in again before saving.';
      this.#renderPage();
      return;
    }
    if (body && draft.enabled && (!validSender(body.sender) || !/^\d+$/.test(draft.port) || !validOscPort(body.port, 1) || !expected.length)) {
      this.#error = 'Enter a sender IPv4 address and UDP port. Save at least one cue.';
      this.#renderPage();
      return;
    }
    const request = this.#request = new AbortController();
    this.#error = '';
    this.#saved = false;
    this.#renderPage();
    try {
      const result = decode(await requestPanelSettings('/api/osc', session.code, request.signal, body));
      if (body && (result.port !== body.port || result.sender !== body.sender || result.revision !== body.revision || result.cues.join() !== expected.join()))
        throw Error('Settings unconfirmed. Refresh to check.');
      if (this.#request !== request || this.#session() !== session) return;
      this.#settings = result;
      this.#draft = {enabled:!!result.port, sender:result.sender, port:String(result.port || defaultOscPort), rebuild:false};
      this.#saved = save;
    } catch (error) {
      if (this.#request !== request || this.#session() !== session) return;
      if (error instanceof PanelEthernetAccessError) this.#expired(error.message);
      else {
        this.#settings = null;
        this.#error = 'Settings unconfirmed. Refresh to check.';
      }
    } finally {
      if (this.#request === request) {
        this.#request = null;
        this.#renderPage();
      }
    }
  }
}

export {decode as decodePanelOsc};
