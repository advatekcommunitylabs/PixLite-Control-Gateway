import type { PanelDataset } from './dom.ts';
import type { Config, Cue, CuePage, Target, Appearance, Network, MediaType, CueAction, DeviceRuntime, VirtualMetadata, PasscodeRecord, FirmwareState, ResultGroup, Activity, PendingAction, PendingRestart, PanelModal, PreviewProfile, StoredProfile, PreviewRuntime, ApplyAction, MediaRequest, ColourRequest, Output, NetworkField, ConfirmationPolicy, ProtectedArgs, Protection, MonitorPort, Monitoring } from './types.ts';
import * as L from './i18n.ts';
import * as M from './model-policy.ts';
import { cueMediaMatch, cueTargetOptions, cueTargetLabel, cueFileName as friendlyMedia, cueMediaOptions, cueSelect, cueActionSelect, cueRepeatSelect } from '../../../installer/cue-editor.mjs';
import { showProgress } from '../../../installer/progress.mjs';
import { mountWorkspace } from './workspace.ts';
import { sections, isSection, type SectionId } from './sections.ts';
import { applyPanelProfile, changePanelCode, customPanelCue, decodeCueColour, exportPanelBackup, isCustomPanelCue, openPanelProfile, operatorLockTimeouts, panelBackupMaxBytes, readPanelBackup, readPanelInterfaceAccent, requestOperatorLock, savePanelProfile, validPanelCode } from '../panel-web/cue-profile.ts';
import type { PanelProfileSession } from '../panel-web/cue-profile.ts';
import {planCueAddition, type PanelGroup} from '../panel-web/groups.ts';
import { manualController } from '../panel-web/controllers.ts';
import { discoverPanelControllers, playPanelMedia, readPanelLastAction, verifyPanelController, type ControllerInspection, type ControllerPlay, type DiscoveredController } from '../panel-web/discovery.ts';
import { activatePanelFirmware, discardPanelFirmware, firmwareExpectation, readPanelFirmware, stagePanelFirmware, validFirmwareFile, type PanelFirmwareStage, type PanelFirmwareStatus } from '../panel-web/firmware-update.ts';
import { PanelEthernetAccessError, ethernetDraftSettings, readPanelEthernet, readPanelNetworkChange, requestPanelNetwork, setPanelClock, type PanelEthernetDraft, type PanelNetworkChange, type PanelEthernetStatus } from '../panel-web/ethernet.ts';
import { readPanelObservations, setPanelDemo, type PanelObservations, type PanelConnection } from '../panel-web/observations.ts';
import { InstalledOutputControls, controllerDisplayName } from '../panel-web/output-controls.ts';
import {panelAdarPolicy, validAdarName, type PanelAdarPolicy} from '../panel-web/adar.ts';
import {decodeLogo,encodeLogo,importLogo,logoImage} from './logo.ts';
import {panelLogo} from '../panel-web/logo.ts';
import {identifyPanel, identifyDurationMs, identifyUnconfirmed} from '../panel-web/identify.ts';
import {PanelServicesUI} from '../panel-web/services.ts';
import {PanelOscUI} from '../panel-web/osc.ts';
import {importScreensaver, requestScreensaver, screensaverImage,
  screensaverReadError, screensaverSaveError, type Screensaver} from '../panel-web/screensaver.ts';
/* Shared presentation. Only the installed build enables panel-web requests. */
const logoWhite = new URL('./assets/advatek-logo-white.webp', import.meta.url).href;
const logoStandard = new URL('./assets/advatek-logo-standard.webp', import.meta.url).href;
const labsScreensaver = '/api/screensaver/default';
(() => {
  'use strict';
  L.captureStatic(document.body);
  let languageBusy=false, languageEpoch=0;
  const $ = <T extends HTMLElement = HTMLElement>(selector: string) => document.querySelector<T>(selector)!;
  const escape = (value: unknown) => String(value ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c as '&' | '<' | '>' | '"' | "'"]));
  const icon = (name: string, cls = '') => (window.PanelIcons[name] || window.PanelIcons.cog).replace(`<svg `, `<svg class="icon ${cls}" aria-hidden="true" focusable="false" `);
  const isSimulator = __HOST_PREVIEW__ && (document.body.dataset as PanelDataset).surface === 'simulator';
  (document.body.dataset as PanelDataset).preview = 'true';
  try {if(!isSimulator)(document.body.dataset as PanelDataset).preview=sessionStorage.getItem('advatek-panel-preview')==='false'?'false':'true';} catch { /* Preview works without browser storage. */ }
  const notifyWorkspace = () => document.dispatchEvent(new Event('workspace-render'));
  const assignDraftField = (target: object, key: string, value: unknown) => { (target as Record<string, unknown>)[key] = value; };
  const STORAGE = __PANEL_PROFILE__ ? 'advatek-touch-panel-bench-v1' : 'advatek-touch-offline-mock-v1';
  const LOGO_STORAGE = 'advatek-touch-logo-v1';
  let logoRecord=encodeLogo(0,0,new Uint8ClampedArray()),logoDraft=logoRecord,
    logoURL='',logoDraftURL='',logoKnown=false,logoBusy=false,logoEpoch=0,logoError='';
  let panelProfileSession: PanelProfileSession | null = null;
  let screensaver: Screensaver | null | undefined;
  let screensaverDraft = {mode: 0, pixels: null as Uint8Array | null, remove: false};
  let screensaverURL = '', screensaverDraftURL = '', screensaverError = '', screensaverBusy = false;
  let screensaverRequest: AbortController | null = null;
  let panelDraftConflict = false;
  let panelDiscovery: DiscoveredController[] | null = null, panelDiscoveryBusy = false, panelDiscoveryError = '';
  let panelControllerDraft: DiscoveredController[] = [];
  let panelGroupDraft: PanelGroup[] = [];
  let panelVerifying = false;
  let panelVerification: {mac: string; message: string; ok: boolean; inspection?: ControllerInspection; nativePlayback?: boolean} | null = null;
  const panelMediaCatalogues = new Map<string, {ip: string; revision: number; files: Set<string>}>();
  const panelCueReads = new Map<string, string>();
  let panelPlay: (ControllerPlay & {epoch: number; expires: number}) | null = null;
  let panelPlaying = false, panelPlayMessage = '';
  const createInstalledControls = (kind: 'colour' | 'intensity') => __PANEL_PROFILE__ ? new InstalledOutputControls({
    kind,
    presets: () => M.colourPresets(config().display.colourPresets),
    panelLanguage: () => {const code=panelProfileSession?.profile.language,values=code ? nativeLanguages.get(code) : undefined;return code&&values?{code,values}:undefined;},
    context: () => ({session: panelProfileSession, epoch: adminEpoch, authorized: adminActive(), draft: previewDraft,
      blocked: saving || panelPlaying || panelVerifying || firmwareBusy() || !!candidate || !!panelPlay,
      webActive: section === 'controls', panelActive: document.body.dataset.preview === 'true' &&
        !asleep && !locked && !showSplash && !boot.active &&
        (kind === 'colour' ? panelTab === 'colour' && !panelModal : panelModal?.type === 'installed-media-intensity'),
      controllers: previewDraft ? panelControllerDraft : panelProfileSession?.profile.controllers ?? []}),
    busy: (kind, active) => { if (kind === 'read') panelVerifying = active; else panelPlaying = active; render(); },
    activity: () => { if (adminActive()) adminUntil = performance.now() + ADMIN_IDLE_MS; },
  }) : null;
  const installedColourControls = createInstalledControls('colour');
  const installedIntensityControls = createInstalledControls('intensity');
  const installedCueColourControls = __PANEL_PROFILE__ ? new InstalledOutputControls({
    kind: 'colour',
    presets: () => M.colourPresets(config().display.colourPresets),
    context: () => ({session: panelProfileSession, epoch: adminEpoch, authorized: adminActive(), draft: true,
      blocked: saving || panelPlaying || panelVerifying || firmwareBusy() || !!candidate || !!panelPlay,
      webActive: section === 'pages' && installedCueColourBinding()?.kind === 'colour', panelActive: false,
      controllers: panelProfileSession?.profile.controllers.filter(controller => controller.mac === installedCueColourBinding()?.mac) ?? []}),
    selection: {
      current: () => {
        const cue = currentCue(), binding = installedCueColourBinding();
        const target = panelProfileSession?.profile.controllers.find(controller => controller.mac === binding?.mac);
        return binding?.kind === 'colour' && target ? {key: `${adminEpoch}:${cue.id}:${target.mac}:${target.whiteOrder}:${JSON.stringify(cue.panelGroupPlayback?.group ? panelGroupDraft : [])}:${panelProfileSession?.profile.revision}`,
          colour: binding.colour ?? null, targets: panelProfileSession?.profile.controllers.filter(controller =>
            cue.panelGroupPlayback ? panelGroupDraft.find(group => group.id === cue.panelGroupPlayback?.group)?.members.includes(controller.mac) : controller.mac === target.mac)} : null;
      },
      use: (mac, colour) => {
        const cue = currentCue();
        if (!requireAdmin() || saving || installedCueColourBinding()?.kind !== 'colour' || installedCueColourBinding()?.mac !== mac) return;
        if (cue.panelGroupPlayback) cue.panelGroupPlayback.colour = decodeCueColour(colour);
        else if (cue.panelPlayback) cue.panelPlayback.colour = decodeCueColour(colour);
        render();
      },
    },
    busy: (kind, active) => { if (kind === 'read') panelVerifying = active; render(); },
    activity: () => { if (adminActive()) adminUntil = performance.now() + ADMIN_IDLE_MS; },
  }) : null;
  let panelActionRequest: AbortController | null = null;
  let observationRequest: AbortController | null = null, observationNextAt = 0, observationFresh = false;
  let observationDirty = false;
  let panelObservations: {session: PanelProfileSession; report: PanelObservations; sampledAt: number} | null = null;
  let boot = { active: true, completed: 0, status: 'Starting up', leaving: false, error: '' }, bootEpoch = 0;
  const bootAssetsUnavailable = new Set();
  const brandLogo = (ink: string) => { const src = ink === '#000000' ? logoStandard : logoWhite; return bootAssetsUnavailable.has(src) ? `<span class="p-brand p-brand-fallback" style="color:${ink}">Advatek</span>` : `<img class="p-brand" src="${src}" width="240" height="49" alt="Advatek">`; };
  const wallpaperThemes = new Map<string, {ink: string; backing: string; logoInk: string; logoBacking: string}>();
  function welcomeTheme(a: Appearance, place: string, layout = 'welcome') {
    const fallback = { ink: '#FFFFFF', backing: 'transparent', logoInk: '#FFFFFF', logoBacking: 'transparent' };
    if (!a.image || bootAssetsUnavailable.has(a.image) || ![place, 'both'].includes(a.imageUse)) return fallback;
    const key = layout + a.fit + a.image;
    if (wallpaperThemes.has(key)) return wallpaperThemes.get(key);
    if (wallpaperThemes.size >= 2) wallpaperThemes.delete(wallpaperThemes.keys().next().value!);
    wallpaperThemes.set(key, fallback);
    const img = new Image(); img.src = a.image;
    img.decode().then(() => {
      const canvas = document.createElement('canvas'); canvas.width = canvas.height = 48;
      const ctx = canvas.getContext('2d', { willReadFrequently: true })!;
      ctx.fillStyle = '#171617'; ctx.fillRect(0, 0, 48, 48);
      const scale = Math[a.fit === 'contain' ? 'min' : 'max'](48 / img.width, 48 / img.height);
      const w = img.width * scale, h = img.height * scale;
      ctx.drawImage(img, (48 - w) / 2, (48 - h) / 2, w, h);
      const region = (x: number, y: number, width: number, height: number) => {
        const pixels = ctx.getImageData(x, y, width, height).data, levels = [];
        for (let i = 0; i < pixels.length; i += 4) {
          const rgb = [pixels[i], pixels[i + 1], pixels[i + 2]].map(v => (v /= 255) <= .04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4);
          levels.push(rgb[0] * .2126 + rgb[1] * .7152 + rgb[2] * .0722);
        }
        const mean = levels.reduce((a, b) => a + b, 0) / levels.length;
        const black = (mean + .05) / .05 >= 1.05 / (mean + .05);
        const contrast = black ? (Math.min(...levels) + .05) / .05 : 1.05 / (Math.max(...levels) + .05);
        return { ink: black ? '#000000' : '#FFFFFF', backing: contrast >= 4.5 ? 'transparent' : black ? '#FFFFFFEB' : '#000000EB' };
      };
      const text = layout === 'startup' ? region(10, 35, 28, 7) : region(3, 16, 42, 17), logo = layout === 'startup' ? region(13, 19, 22, 5) : region(13, 4, 22, 4);
      if (!wallpaperThemes.has(key)) return;
      wallpaperThemes.set(key, { ...text, logoInk: logo.ink, logoBacking: logo.backing });
      if (boot.active || asleep || showSplash) renderPanel();
    }).catch(() => { /* Unreadable artwork retains the dark-background fallback. */ });
    return fallback;
  }
  let passcodeRecord: PasscodeRecord | null = null, pendingPasscode = '', pendingConfirm = '', reEnroll = false;
  let adminRecord: PasscodeRecord | null = null, adminUntil = 0, adminBusy = false, adminError = '', adminCooldown = 0, adminEpoch = 0, adminInitial = true, automaticSource = 'dhcp', initialAdminCode = '';
  const ADMIN_IDLE_MS = 300000;
  const WEB_CODE_REVEAL_MS = 120000;
  let saved = M.factoryDefaults(), network = M.networkDefaults(), theme = 'light', legacyRadioSettings = false;
  try {
    const raw = JSON.parse(localStorage.getItem(STORAGE) || 'null') as StoredProfile | null;
    if (raw) { const restored = M.restore(raw); legacyRadioSettings = !!raw.network?.wifi || raw.network?.uplink === 'wifi'; saved = restored.config; network = restored.network; theme = raw.theme === 'dark' ? 'dark' : 'light'; if (raw.passcode?.version === 1 && /^[0-9a-f]{32}$/.test(raw.passcode.salt) && /^[0-9a-f]{64}$/.test(raw.passcode.hash)) passcodeRecord = { version: 1, salt: raw.passcode.salt, hash: raw.passcode.hash }; }
    if(raw?.adminInitial && /^\d{4,8}$/.test(raw.initialAdminCode!))initialAdminCode=raw.initialAdminCode!;
    if (raw?.adminPasscode?.version === 1 && /^[0-9a-f]{32}$/.test(raw.adminPasscode.salt) && /^[0-9a-f]{64}$/.test(raw.adminPasscode.hash)) { adminRecord = { version: 1, salt: raw.adminPasscode.salt, hash: raw.adminPasscode.hash }; adminInitial = raw.adminInitial === true; }
  } catch { /* Corrupt or unavailable local storage starts with an unconfigured panel. */ }
  if (legacyRadioSettings) { try { localStorage.setItem(STORAGE, JSON.stringify({ ...M.backup(saved, network), theme, passcode: passcodeRecord, adminPasscode: adminRecord, adminInitial, initialAdminCode })); } catch { /* The migrated in-memory state still uses Ethernet only. */ } }
  if(__PANEL_PROFILE__) {
    let language=M.displaySettings(saved.display).language;
    try {const preference=localStorage.getItem('advatek-panel-language');if(preference&&L.valid(preference))language=preference;} catch { /* View language also works without storage. */ }
    saved=M.factoryDefaults();saved.display.language=language;initialAdminCode='';
  }
  else if(!initialAdminCode)initialAdminCode=adminRecord&&adminInitial?'0000':!adminRecord?defaultAdminCode():'';
  let draft = M.clone(saved), networkDraft = M.clone(network), candidate: Network | null = null;
  let section: SectionId = isSimulator ? 'pages' : 'overview';
  let editorPage = saved.pages[0].id, selectedCue = saved.pages[0].cues[0]?.id || '';
  let panelPage = saved.display.home, panelTab = 'cues', panelTarget = 'group:lobby', output: Output = 'pixels';
  let panelPickerReturn = 'area', panelPickerBack = 'cues', panelBrowseBack = 'cues';
  let cuePageDirection = 0, cueFeedbackUntil = 0, cueFeedbackTimer: ReturnType<typeof setTimeout> | undefined;
  let cueGesture: {id: number; x: number; y: number; at: number; page: string; moved: boolean} | null = null, suppressCueClick = false;
  let mediaType: MediaType = 'scene', mediaFile = '', mediaRepeat = 'loop';
  let controlTab = 'intensity', selectedColor = '#F15A2C', selectedWhites = [0, 0], monitorTarget = 'facade', diagnosticTarget = 'facade';
  let previewDraft = false, scenario = 'normal', selectedLevel = 70, panelModal: PanelModal | null = null, asleep = false, locked = false;
  let demoEnabled = false, demoBusy = false, demoCue = '';
  const demoAvailable = () => __PANEL_PROFILE__ && adminActive() && typeof panelObservations?.report.demo === 'boolean' &&
    (demoEnabled || saved.targets.length > 0);
  const demoActive = () => demoAvailable() && demoEnabled && !previewDraft;
  let pendingPanelReset: {epoch: number; revision: number; expires: number} | null = null;
  let pendingAction: PendingAction | null = null, pendingRestart: PendingRestart | null = null, actionSurface = 'panel', paletteEpoch = 0, resultPage = 0, powerPage = 0, mediaNoticePage = 0, mediaNoticeText = '';
  let showSplash = false, enteredPasscode = '', unlockError = '', attempts = 0, cooldownUntil = 0, verifying = false, saving = false;
  let lastPanelActivity = performance.now();
  let installedSleepAt: number | null = null;
  let identifyRequest: AbortController | null = null, identifyMessage = '', identifyFailed = false;
  let identifyPreviewUntil = 0;
  const installedServices=new PanelServicesUI(()=>adminActive()?panelProfileSession:null,()=>render(),message=>endAdmin(message),escape);
  const installedOsc=__PANEL_PROFILE__ ? new PanelOscUI(()=>adminActive()&&panelProfileSession?.oscAvailable?panelProfileSession:null,render,endAdmin,escape) : null;
  const firmwareDefaults = () => ({ name: '', size: 0, sha256: '', state: 'No file selected', progress: 0, running: false, awaitingBoot: false, loading: false, error: '', scenario: 'success', demo: false });
  let firmware = firmwareDefaults(), firmwareEpoch = 0, ownFirmware = false;
  const installedFirmware = {status: undefined as PanelFirmwareStatus | null | undefined, file: null as File | null,
    stage: null as PanelFirmwareStage | null,
    expected: __PANEL_PROFILE__ ? firmwareExpectation() : null, error: '',
    request: null as AbortController | null};
  let installedEthernet: PanelEthernetStatus | null = null, ethernetRequest: AbortController | null = null, ethernetFailed = false;
  let installedAdar: PanelAdarPolicy | null = null, adarDraft: {enabled: boolean; name: string; epoch: number} | null = null;
  let adarError = '', adarUncertain = false;
  let installedNetworkDraft: PanelEthernetDraft | null = null, installedNetworkChange: PanelNetworkChange | null = null;
  let installedNetworkUncertain = false;
  let installedNetworkError = '', networkReadAt = 0, networkCountdown: ReturnType<typeof setInterval> | null = null;

  let externalProfile: PreviewProfile | null = null, loadExternalProfile: (value: PreviewProfile) => void = () => {};
  let virtualPresent = new Set(__HOST_PREVIEW__ ? saved.targets.map(t=>t.id) : Object.keys(M.media)), virtualMeta: Record<string, VirtualMetadata> = {};
  try { const v=__HOST_PREVIEW__ && JSON.parse(localStorage.getItem('advatek-touch-virtual-devices-v1') || 'null') as {present: string[]; meta: Record<string, VirtualMetadata>} | null; if(v) { virtualPresent=new Set(v.present.filter(id=>M.profiles[id])); virtualMeta=v.meta||{}; } } catch {}
  const virtualTargets = () => [...M.defaults().targets,{id:'studio',name:'Studio',model:'A16-S Mk3',ip:'192.0.2.43'}].map(t=>({...t,...virtualMeta[t.id],id:t.id,model:t.model}));
  const persistVirtual = () => { try {localStorage.setItem('advatek-touch-virtual-devices-v1',JSON.stringify({present:[...virtualPresent],meta:virtualMeta}));} catch {} };
  let discovered = false, errors: string[] = [], lastResult: ResultGroup | null = null, activeCue = '', log: Activity[] = [], rollbackTimer: ReturnType<typeof setInterval> | undefined = undefined, networkDeadline = 0, toastTimer: ReturnType<typeof setTimeout> | undefined;
  const timers = new Set<ReturnType<typeof setTimeout>>(), busy = new Set<string>(), ownBusy = new Set<string>();
  const runtime: Record<string, DeviceRuntime> = {};
  function initRuntime() {
    if (__PANEL_PROFILE__) return; /* Installed observations come from the panel, never demo fixtures. */
    for (const id of Object.keys(M.media)) runtime[id] = { online: virtualPresent.has(id), offlineSince: null, recoverySince: null, connectionPhase: 'Online', catalogue: M.clone(M.media[id]), fixtureCatalogue: M.clone(M.media[id]), sdInserted: true, mode: 'Live', media: '', color: null, colorType: 'RGB', colorChannels: null, pixels: 70, aux: 70, auxMode: id === 'facade' ? 'DMX512Out' : id === 'garden' ? 'DMX512In' : 'Off', pixelsOverride: false, auxOverride: false, result: 'Ready', telemetry: M.telemetryFixture(id), diagnostics:M.diagnosticsFixture(virtualTargets().find(t=>t.id===id)!.ip), restarting:false };
  }
  initRuntime();
  function setConnected(id: string, online: boolean) {
    const r = runtime[id];
    if (r.online === online) return false;
    const previousPhase = r.connectionPhase;
    r.online = online;
    if (online) r.recoverySince = performance.now();
    else { if (!Number.isFinite(r.offlineSince)) r.offlineSince = performance.now(); r.recoverySince = null; }
    r.connectionPhase = M.connectionState(r, performance.now());
    return previousPhase !== r.connectionPhase;
  }
  function refreshCatalogue(id: string) {
    const r = runtime[id];
    if (M.connectionReady(r, performance.now()) && r.sdInserted) r.catalogue = M.clone(r.fixtureCatalogue);
  }
  const connected = (c: Config, target: string) => { const ids = M.members(c, target); return ids.length > 0 && ids.every(id => M.connectionReady(runtime[id], performance.now())); };
  function connectionNotice() {
    if (__PANEL_PROFILE__) return ''; /* Installed screens use actual panel observations. */
    const lost = draft.targets.filter(t => M.connectionState(runtime[t.id], performance.now()) !== 'Online');
    return lost.length ? `<div class="connection-notice" data-state="${lost.some(t => M.connectionState(runtime[t.id], performance.now()) === 'Offline') ? "Offline" : "Reconnecting"}" role="status"><strong>${lost.map(t => `${escape(t.name)}: ${L.text(M.connectionState(runtime[t.id], performance.now()))}`).join(' · ')}</strong><p>${L.html("Setup retained. Commands pause until the connection is stable.")}</p></div>` : '';
  }
  function connectionDetail(id: string) {
    const r = runtime[id], phase = M.connectionState(r, performance.now());
    return phase === 'Online' ? L.text("Ready for control.") : r.online ? L.text("Reconnecting. Please wait.") : phase === 'Reconnecting' ? L.text("Waiting for the controller to respond.") : L.text("Check power and Ethernet.");
  }
  let connectionTransition: ViewTransition | null = null;
  function transitionConnections(update: () => void) {
    if (!document.startViewTransition || matchMedia('(prefers-reduced-motion: reduce)').matches) return update();
    connectionTransition?.skipTransition();
    const transition = document.startViewTransition(update); connectionTransition = transition;
    transition.finished.catch(() => {}).finally(() => { if (connectionTransition === transition) connectionTransition = null; });
  }
  function refreshConnections() {
    let changed = false, recovered = false;
    for (const [id, r] of Object.entries(runtime)) {
      if (Number.isFinite(r.offlineSince) && M.connectionReady(r, performance.now())) {
        r.offlineSince = r.recoverySince = null; refreshCatalogue(id); recovered = true;
      }
      const phase = M.connectionState(r, performance.now());
      if (phase !== r.connectionPhase) { changed = true; r.connectionPhase = phase; }
      document.querySelectorAll<HTMLElement>(`[data-connection-detail="${id}"]`).forEach(el => { el.textContent = connectionDetail(id); });
    }
    if (changed || recovered) transitionConnections(() => {
      for (const [id, r] of Object.entries(runtime)) document.querySelectorAll<HTMLElement>(`[data-connection-status="${id}"]`).forEach(el => { el.textContent = L.text(r.connectionPhase); el.className = `badge ${r.connectionPhase === 'Online' ? 'good' : r.connectionPhase === 'Offline' ? 'bad' : 'warn'}`; });
      if (section==='diagnostics'||recovered && ['devices', 'controls', 'pages', 'visibility'].includes(section)) render();
      else { if ($<HTMLElement>('#connection-notice')) $<HTMLElement>('#connection-notice')!.innerHTML = connectionNotice(); renderPanel(); }
    });
  }
  function missingCueDescription(c: Config, q: Cue) {
    const missing = M.cueMissingMedia(c, q, runtime);
    return missing.length ? L.text("Hidden from operator view. Missing {0} media: {1}. Choose an available file below.", L.text(q.action), missing.map(id => `${c.targets.find(t => t.id === id)?.name || id}: ${q.bindings?.[id] ? friendlyMedia(q.bindings[id]) : L.text("No file assigned")}`).join(', ')) : '';
  }
  function later(callback: () => void, ms: number) {
    const timer = setTimeout(() => { timers.delete(timer); callback(); }, ms);
    timers.add(timer); return timer;
  }
  function persist(accessOnly=false) {
    try { localStorage.setItem(STORAGE, JSON.stringify({ ...(accessOnly&&externalProfile?externalProfile.saved:M.backup(saved, network)), theme, passcode: passcodeRecord, adminPasscode: adminRecord, adminInitial, initialAdminCode })); }
    catch { toast('Browser storage is unavailable. This session still works.'); }
  }
  function toast(message: string) {
    clearTimeout(toastTimer); $<HTMLElement>('#toast')!.textContent = L.message(message); $<HTMLElement>('#toast')!.hidden = false;
    toastTimer = setTimeout(() => { $<HTMLElement>('#toast')!.hidden = true; }, 3200);
  }
  const config = () => previewDraft ? draft : saved;
  const unassignedCue = (cue: Cue) => isCustomPanelCue(cue.id) && !cue.panelPlayback && !cue.panelGroupPlayback;
  const panelConfigured = (c: Config, useDraft: boolean) => __PANEL_PROFILE__
    ? (useDraft ? panelControllerDraft.length > 0 || c.pages.some(page => page.cues.length) :
      !!panelProfileSession?.profile.controllers.length)
    : c.targets.length > 0;
  const dirty = (configuration = draft) => JSON.stringify(configuration) !== JSON.stringify(saved) || !!pendingPasscode || !!pendingConfirm || reEnroll ||
    (__PANEL_PROFILE__ && panelProfileSession !== null &&
      (JSON.stringify(panelControllerDraft) !== JSON.stringify(panelProfileSession.profile.controllers) ||
       JSON.stringify(panelGroupDraft) !== JSON.stringify(panelProfileSession.profile.groups ?? [])));
  const warningSelector = '.media-error,.error-box,.p-unlock-error,.p-net-error.has-error';
  const warningKey = (el: Element) => el.className.replace(/\bstate-enter\b/g, '').trim() + ':' + el.textContent!.trim();
  const warningSnapshot = (root: HTMLElement|null) => new Set([...(root)!.querySelectorAll<HTMLElement>(warningSelector)].filter(el => el.textContent!.trim()).map(warningKey));
  function animateWarnings(root: HTMLElement|null, previous: Set<string>) {
    for (const el of (root)!.querySelectorAll<HTMLElement>(warningSelector)) if (el.textContent!.trim() && !previous.has(warningKey(el))) el.classList.add('state-enter');
  }
  const modalKey = (root: HTMLElement|null) => root?.dataset.panelModalKey || '';
  let panelFocusReturn = '';
  let panelMarkup = '';
  function setPanelMarkup(html: string) {
    const root = $<HTMLElement>('#panel-screen');
    root.querySelector('.p-wake-exit')?.remove();
    if (html !== panelMarkup) { root.innerHTML = html; panelMarkup = html; }
  }
  function panelPresentation() {
    const root = $<HTMLElement>('#panel-screen')!, active = document.activeElement as HTMLElement | null;
    const action = active && root.contains(active) ? active.dataset.action : '';
    const focus = action ? `[data-action="${CSS.escape(action)}"]${active?.dataset.id ? `[data-id="${CSS.escape(active.dataset.id)}"]` : ''}` : '';
    return { warnings: warningSnapshot(root), modal: modalKey(root), obscured: (root.dataset as PanelDataset).obscured === 'true', route: root.dataset.panelRoute || '', content: root.dataset.panelContent || '', surface: root.dataset.panelSurface || '', wake: !!root.querySelector('.p-wake'), focus };
  }
  function presentPanel(previous: ReturnType<typeof panelPresentation>) {
    const root = $<HTMLElement>('#panel-screen')!, modal = root.querySelector<HTMLElement>('.p-modal:not(.p-welcome)')!;
    // Keys describe navigation only. Do not include PINs, editor values or telemetry.
    const route = panelConfigured(config(), previewDraft) ? panelTab : 'setup';
    const content = [route, route === 'setup' ? panelTab : '', ['area','intensity','colour','scenes','power'].includes(route) ? panelTarget : '', route === 'intensity' ? controlTab : '', route === 'scenes' ? mediaType : ''].join(':');
    const surface = boot.active ? 'startup' : showSplash ? 'splash' : asleep ? 'wake' : modal?.classList.contains('p-passcode') ? 'lock' : modal ? 'dialog' : 'content';
    const overlay = modal ? surface === 'lock' ? 'lock' : [panelModal?.type, panelModal?.view, panelModal?.field, panelModal?.id, panelModal?.cue?.id, panelModal?.page || 0, panelModal?.member || 0, panelModal?.type === 'results' ? resultPage : 0].join(':') : '';

    const order = ['cues','areas','area','scenes','devices','intensity','colour','power','more'];
    if (order.includes(previous.route) && order.includes(route) && previous.route !== route && !previous.obscured && !modal && !boot.active && !locked && !asleep && !showSplash) {
      const direction = order.indexOf(route) >= order.indexOf(previous.route) ? 'p-menu-next' : 'p-menu-back';
      for (const child of root.children) if (!child.matches('.p-nav,.p-modal')) child.classList.add(direction);
    }
    if (surface === 'content' && previous.surface && (previous.surface !== surface || previous.route === route && previous.content !== content)) {
      for (const child of root.children) if (!child.matches('.p-nav,.p-modal') && !child.classList.contains('p-menu-next') && !child.classList.contains('p-menu-back')) child.classList.add('p-content-enter');
    }
    root.dataset.panelRoute = route; root.dataset.panelContent = content; root.dataset.panelSurface = surface; root.dataset.panelModalKey = overlay;
    if (!previous.wake) root.querySelector('.p-wake')?.classList.add('p-wake-appear');
    if (surface === 'splash' && previous.surface !== surface) root.querySelector('.p-welcome')?.classList.add('p-screen-enter');
    animateWarnings(root, previous.warnings);
    if (modal && overlay !== previous.modal) modal.classList.add('state-enter');
    if (previous.obscured !== !!modal) for (const child of root.children) if (!child.classList.contains('p-modal')) child.classList.add(modal ? 'state-dim-in' : 'state-dim-out');
    (root.dataset as PanelDataset).obscured = String(!!modal);
    (root.dataset as PanelDataset).warning = String([...root.querySelectorAll<HTMLElement>(warningSelector)].some(el => el.textContent!.trim()) || config().targets.some(t => M.connectionState(runtime[t.id], performance.now()) !== 'Online'));
    if (modal) {
      // This dialog blocks only the preview. The web editor remains available.
      modal.setAttribute('role', 'dialog');
      modal.setAttribute('aria-label', modal.querySelector('h3')?.textContent || L.text('Panel preview'));
    }
    if (previous.focus) {
      if (modal && !previous.modal) panelFocusReturn = previous.focus;
      const next = modal && overlay !== previous.modal
        ? modal.querySelector<HTMLElement>('button:not(:disabled),input:not(:disabled),select:not(:disabled),[tabindex="0"]')
        : root.querySelector<HTMLElement>(!modal && previous.modal ? panelFocusReturn || previous.focus : previous.focus);
      next?.focus({preventScroll: true});
      if (!modal) panelFocusReturn = '';
    }
  }
  const currentPage = () => draft.pages.find(p => p.id === editorPage) || draft.pages[0];
  const currentCue = () => currentPage().cues.find(q => q.id === selectedCue) || currentPage().cues[0];
  const newCueId = () => 'cue-' + Array.from(crypto.getRandomValues(new Uint8Array(8)), byte => byte.toString(16).padStart(2, '0')).join('');
  function lightSwitchSource(cue?: Cue, requireCatalogue = true) {
    const binding = cue?.panelPlayback;
    if (draft.pages.length < 8 && !currentPage().id.startsWith('switch-') && cue?.visible !== false && binding?.file &&
        (binding.kind ?? 'file') === 'file' && (!requireCatalogue || cueCatalogue(binding.mac)?.files.has(binding.file))) return binding;
  }
  const targetName = (c: Config, id: string) => id?.startsWith('group:') ? L.text('{0} group',c.groups.find(g => g.id === id.slice(6))?.name || L.text('Missing group')) : c.targets.find(t => t.id === id)?.name || L.text('Missing device');
  const panelBindingLabel = (binding: NonNullable<Cue['panelPlayback']>) => binding.kind === 'live' ? 'Return to Live' :
    binding.kind === 'blank' ? 'Blank output' : binding.kind === 'colour' ? 'Colour' : friendlyMedia(binding.file) || 'Choose media';
  function installedCueColourBinding() {
    const cue = currentCue(), binding = cue?.panelGroupPlayback;
    if (!binding) return cue?.panelPlayback;
    const group = panelGroupDraft.find(group=>group.id === binding.group);
    return group && binding.kind === 'colour' ? {mac:group.members[0],kind:'colour' as const,colour:binding.colour} : undefined;
  }
  // An unshared draft has its own membership checkboxes. Saved and shared
  // groups can be extended from a cue only by selecting a different group.
  function editableCueGroup(group: PanelGroup, binding: Cue['panelGroupPlayback']) {
    return !panelProfileSession?.profile.groups?.some(g=>g.id===group.id) &&
      !draft.pages.some(p=>p.cues.some(c=>c.panelGroupPlayback!==binding && c.panelGroupPlayback?.group===group.id));
  }
  function cueAddition(cue: Cue, mac: string, controllers: DiscoveredController[]) {
    const single = cue.panelPlayback, binding = cue.panelGroupPlayback;
    if ((panelProfileSession?.profile.schemaVersion ?? 0) < 13 ||
        (single ?? binding)?.kind === 'colour') return;
    const group = panelGroupDraft.find(g=>g.id===binding?.group);
    if (group && editableCueGroup(group,binding)) return;
    return planCueAddition(controllers,panelGroupDraft,
      single ? [single.mac] : group?.members ?? [],mac);
  }
  function groupFiles(members: string[], previous: {mac:string,file:string}[] | null) {
    // Retain only exact controller matches. A roster reorder or a new member
    // must never copy another controller's media onto that row.
    return members.map(mac => ({mac, file: previous?.find(row => row.mac === mac)?.file ?? ''}));
  }
  function rebaseGroupCues(group: PanelGroup) {
    for (const page of draft.pages) for (const cue of page.cues) {
      const binding = cue.panelGroupPlayback;
      if (binding?.group === group.id && binding.kind === 'file')
        binding.files = groupFiles(group.members,binding.files);
    }
  }
  function installedCueFileMissing(c: Config, cue: Cue): boolean {
    const profile = panelProfileSession?.profile;
    if (cue.panelGroupPlayback) {
      const group = (c === draft ? panelGroupDraft : profile?.groups)?.find(group=>group.id === cue.panelGroupPlayback!.group);
      const binding = cue.panelGroupPlayback;
      if (!group?.members.length) return true;
      if (binding.kind !== 'file') return false;
      return group.members.some(mac=>{
        const file = binding.files?.find(entry=>entry.mac === mac)?.file;
        if (!file) return true;
        return installedCueFileMissing(c,{...cue,panelGroupPlayback:undefined,
          panelPlayback:{mac,file,kind:'file',loop:binding.loop,colour:null}});
      });
    }
    const binding = cue.panelPlayback;
    if (!binding || (binding.kind ?? 'file') !== 'file' || !profile) return false;
    const current = (c === draft ? panelControllerDraft : profile.controllers).find(device => device.mac === binding.mac);
    const saved = profile.controllers.find(device => device.mac === binding.mac);
    const known = panelMediaCatalogues.get(binding.mac);
    if (saved?.ip !== current?.ip) return false;
    if (known && known.revision === profile.revision && known.ip === current?.ip && !known.files.has(binding.file)) return true;
    if (panelObservations?.session !== panelProfileSession) return false;
    return profile.pages.some((page, pageIndex) => page.cues.some((savedCue, cueIndex) => savedCue.id === cue.id &&
      savedCue.playback?.mac === binding.mac && savedCue.playback.file === binding.file &&
      panelObservations!.report.missingCueSlots.includes(pageIndex * 6 + cueIndex)));
  }
  const panelCueVisible = (c: Config, cue: Cue) => __PANEL_PROFILE__
    ? cue.visible !== false && (unassignedCue(cue) && c === draft ||
      (isCustomPanelCue(cue.id) && !cue.panelGroupPlayback ? !!cue.panelPlayback?.mac &&
        ((cue.panelPlayback.kind ?? 'file') !== 'file' || !!cue.panelPlayback.file) : true)) && !installedCueFileMissing(c, cue)
    : M.cueVisible(c, cue, runtime);
  const panelCueTarget = (cue: Cue, c = draft) => (c === draft ? panelControllerDraft : panelProfileSession?.profile.controllers)
    ?.find(device => device.mac === cue.panelPlayback?.mac)?.model;
  function cueTargetCaption(c: Config, cue: Cue) {
    if (cue.panelGroupPlayback) return (c === draft ? panelGroupDraft : panelProfileSession?.profile.groups)
      ?.find(group=>group.id === cue.panelGroupPlayback!.group)?.name ?? 'Group unavailable';
    if (cue.panelPlayback) {
      const phase = installedConnection(cue.panelPlayback.mac);
      if (phase === 'reconnecting' || phase === 'offline' || phase === 'access' || phase === 'unavailable') return installedConnectionLabel(phase);
      return panelCueTarget(cue, c) ?? 'Controller unavailable';
    }
    if (__PANEL_PROFILE__) {
      return L.text("No controller assigned");
    }
    const states = M.members(c, cue.target).map(id => M.connectionState(runtime[id], performance.now()));
    return states.every(state => state === 'Online') ? targetName(c, cue.target)
      : states.includes('Offline') ? L.text("Target offline") : L.text("Reconnecting");
  }
  function cueEditorSummary(cue: Cue) {
    if (__PANEL_PROFILE__) {
      if (cue.panelGroupPlayback) {
        const binding = cue.panelGroupPlayback;
        const group = panelGroupDraft.find(group=>group.id === binding.group);
        return (group?.name ?? L.text('Group unavailable'))+' · '+(binding.kind === 'file' ?
          binding.mediaType === 'scene' ? L.text('Scene'):L.text('Playlist') :
          binding.kind === 'live' ? L.text('Return to Live') : binding.kind === 'blank' ? L.text('Blank outputs'):L.text('Set colour'));
      }
      return cue.panelPlayback ? (panelCueTarget(cue) ?? L.text('Controller unavailable'))+' · '+panelBindingLabel(cue.panelPlayback) : L.text('Unassigned playback');
    }
    return targetName(draft,cue.target)+' · '+(cue.action === 'playlist' ? L.text('Playlist') :
      cue.action === 'scene' ? L.text('Scene') : cue.action === 'colour' ? L.text('Set colour') :
      cue.action === 'blank' ? L.text('Blank outputs') : L.text('Return to Live'));
  }
  const tileIcon = (cue: Cue) => cue.icon;
  const editablePanelControllers = () => panelControllerDraft.filter(device => panelProfileSession?.profile.controllers
    .some(saved => saved.mac === device.mac && saved.ip === device.ip));

  async function inspectController(id: string, password = '', armNative = false) {
    if (saving || panelDiscoveryBusy || panelVerifying || panelPlaying || firmwareBusy() || candidate || panelPlay || !adminActive() || !panelProfileSession) return;
    const epoch = adminEpoch, session = panelProfileSession;
    panelCueReads.set(id, '');
    panelVerifying = true;
    panelVerification = {mac: id, message: 'Verifying identity and Operator access…', ok: true};
    render();
    try {
      const inspection = await verifyPanelController(session.code, id, session.profile.revision, password, armNative);
      if (epoch === adminEpoch && panelProfileSession === session) {
        const controller = session.profile.controllers.find(device => device.mac === id);
        if (controller && inspection.catalogue === 'complete') {
          panelMediaCatalogues.set(id, {ip: controller.ip, revision: session.profile.revision,
            files: new Set(inspection.files.filter(file => file.visible).map(file => file.name))});
        }
        panelCueReads.set(id, inspection.catalogue === 'complete' ? '' : 'A complete catalogue could not be read.');
        panelVerification = {
          mac: id, message: `Identity verified. PixLite API v1.${inspection.apiMinor}.` +
            (armNative ? ' Touchscreen credentials enabled for up to 15 minutes.' : ''), ok: true, inspection, nativePlayback: armNative,
        };
      }
    } catch (error) {
      if (epoch === adminEpoch && panelProfileSession === session) {
        panelCueReads.set(id, error instanceof Error ? error.message : 'Controller verification failed.');
        panelVerification = {mac: id, message: error instanceof Error ? error.message : 'Controller verification failed.', ok: false};
      }
    } finally {
      if (epoch === adminEpoch && panelProfileSession === session) { panelVerifying = false; render(); }
    }
  }
  function cueCatalogue(mac: string) {
    const report = panelMediaCatalogues.get(mac), device = editablePanelControllers().find(device=>device.mac === mac);
    return device && report?.ip === device.ip && report.revision === panelProfileSession?.profile.revision ? report : null;
  }
  function cueMediaStatus(mac: string) {
    if (!editablePanelControllers().some(device=>device.mac === mac)) return `<p class="field-help">${L.html("Controller removed from draft")}</p>`;
    const busy = panelVerifying && panelVerification?.mac === mac || !cueCatalogue(mac) && !panelCueReads.has(mac);
    return `<div class="stack cue-media-status" aria-live="polite" aria-busy="${busy}"><p class="field-help">${busy ? L.html('Loading…') : escape(L.message(panelCueReads.get(mac) || (cueCatalogue(mac)?.files.size === 0 ? 'No visible files' : '')))}</p>
      <div class="row"><label>${L.html('Operator password (if required)')}<input data-pixlite-password="${mac}" type="password" maxlength="127" autocomplete="off" ${busy || panelVerifying ? 'disabled' : ''}></label><button data-action="panel-verify-controller" data-id="${mac}" ${busy || panelVerifying ? 'disabled' : ''}>${L.html('Refresh')}</button></div></div>`;
  }
  function loadCueMedia() {
    if (!__PANEL_PROFILE__ || boot.active || section !== 'pages') return;
    const cue = currentCue();
    const binding = cue?.panelGroupPlayback;
    const ids = binding?.kind === 'file' ? panelGroupDraft.find(group=>group.id === binding.group)?.members ?? [] :
      cue?.panelPlayback && (cue.panelPlayback.kind ?? 'file') === 'file' ? [cue.panelPlayback.mac] : [];
    const id = ids.find(mac=>editablePanelControllers().some(device=>device.mac === mac) && !cueCatalogue(mac) && !panelCueReads.has(mac));
    if (id) void inspectController(id);
  }
  function playbackChoice(kind: string, prefix = '') {
    return cueActionSelect(prefix,kind,option,[L.html("Cue action"),L.text("Scene or playlist"),L.text("Return to Live"),L.text("Blank output"),L.text("Colour")]);
  }
  function repeatChoice(loop: boolean, prefix = '') {
    return cueRepeatSelect(prefix,loop,option,[L.html("Repeat"),L.text("Loop until stopped"),L.text("Play once")]);
  }
  function mediaOptions(files: string[], selected: string, showKind = false) {
    return cueMediaOptions(files, selected, option, L.text("Choose media"),
      name => L.text('{0} (saved selection)', name),
      file => showKind ? `${friendlyMedia(file)} (${L.text(file.endsWith('.scn') ? 'scene' : 'playlist')})` : friendlyMedia(file));
  }
  function renderPanelCuePlayback(cue: Cue) {
    const controllers = editablePanelControllers();
    if (unassignedCue(cue) && !controllers.length)
      return `<p class="field-help">${L.html("Assign a controller to save this cue.")}</p><button data-action="section" data-id="devices">${L.html("Configure PixLites")}</button>`;
    const binding = cue.panelPlayback;
    const kind = binding?.kind ?? 'file';
    const files = binding ? [...(cueCatalogue(binding.mac)?.files ?? [])] : [];
    const groupBinding = cue.panelGroupPlayback;
    const additions = controllers.filter(d=>cueAddition(cue,d.mac,controllers));
    const all = cueAddition(cue,'all',controllers);
    const add = additions.length || all
      ? cueSelect('add',L.html("Add PixLite"),option('',L.text("Choose controller"),'')+
          cueTargetOptions(additions,'',option)+(all ? option('all',L.text("All remaining ({0})",all.added),'') : '')) : '';
    return `${cueSelect("controller",L.html("Playback target"),`
      <option value="">${isCustomPanelCue(cue.id) ? L.text("Choose controller") : L.text("Use built-in cue")}</option>
      ${cueTargetOptions(controllers,binding?.mac ?? '',option,L.text("Controller removed from draft"))}
      ${panelProfileSession && panelProfileSession.profile.schemaVersion >= 13 ? panelGroupDraft.map(group=>option('group:'+group.id,L.text('{0} group', group.name),groupBinding ? 'group:'+groupBinding.group : '')).join('') : ''}
      `)}${add}${groupBinding ? renderPanelGroupCue(groupBinding) : binding ? `${playbackChoice(kind)}
${kind === 'file' ? `${cueSelect("file",L.html("Scene or playlist"),mediaOptions(files,binding.file,true))}${repeatChoice(!!binding.loop)}
${cueMediaStatus(binding.mac)}` :
      kind === 'colour' ? `<p class="field-help">${L.html("Read layout, use colour, then save. Editing does not change output.")}</p>${binding.colour ? `<p>${L.html('Saved: {0}', escape(binding.colour.pixelType))} | ${binding.colour.values.join(', ')}</p>` : ''}<div data-installed-cue-colour="web"></div>` :
      `<p class="field-help">${kind === 'blank' ? L.text("Blank output until the controller mode changes.") : L.text("Return control to the live input.")}</p>`}` : ''}`;
  }
  // The installed group stores one playback mode and repeat setting.
  // Each member owns its own file. Offer only this independently editable
  // field and never substitute a similarly named scene or playlist.
  function copyGroupMedia(source: string) {
    const cue = currentCue(), binding = cue?.panelGroupPlayback;
    const group = panelGroupDraft.find(g => g.id === binding?.group);
    const file = binding?.files?.find(row => row.mac === source)?.file;
    if (!cue || !group || !file || binding?.kind !== 'file' || !group.members.includes(source) ||
        !cueCatalogue(source)?.files.has(file) || !file.endsWith(binding.mediaType === 'scene' ? '.scn' : '.pl')) return;
    const eligible = (mac: string) => {
      const report = cueCatalogue(mac);
      return report && !panelCueReads.get(mac) && !cueMediaMatch(file, [...report.files]);
    };
    const recipients = group.members.filter(mac => mac !== source);
    const choices = recipients.map(mac => {
      const device = panelControllerDraft.find(device => device.mac === mac);
      const reason = eligible(mac) ? '' : cueCatalogue(mac) && !panelCueReads.get(mac) ? L.text('No matching file') : L.text('Unavailable');
      return `<label class="check-row"><input type="checkbox" name="copy-member" value="${escape(mac)}" ${reason ? 'disabled' : ''}>
        <span>${escape(device ? cueTargetLabel(device) : mac)}${reason ? ' ('+escape(reason)+')' : ''}</span></label>`;
    });
    showDialog(`<h2 id="dialog-title">${L.html('Copy to others')}</h2><p>${escape(file)}</p>
      <div class="stack"><label class="check-row"><input type="checkbox" name="copy-all">
        <span>${L.html('Select all')}</span></label>${choices.join('')}</div>
      <div class="dialog-actions"><button data-action="dialog-close">${L.html('Cancel')}</button>
        <button type="button" class="primary" data-copy-media disabled>${L.html('Copy file')}</button></div>`);
    const apply = $<HTMLButtonElement>('[data-copy-media]')!;
    const all = $<HTMLInputElement>('[name="copy-all"]')!;
    const targets = [...document.querySelectorAll<HTMLInputElement>('[name="copy-member"]:enabled')];
    all.disabled = targets.length === 0;
    const refresh = () => {
      const count = targets.filter(t => t.checked).length;
      apply.disabled = count === 0;
      all.checked = count > 0 && count === targets.length;
      all.indeterminate = count > 0 && !all.checked;
    };
    all.onchange = () => { for (const t of targets) t.checked = all.checked; refresh(); };
    for (const t of targets) t.onchange = refresh;
    apply.onclick = () => {
      $<HTMLDialogElement>('#web-dialog')!.close();
      if (!requireAdmin() || saving || panelVerifying || panelCueReads.get(source) || currentCue() !== cue || cue.panelGroupPlayback !== binding ||
          !panelGroupDraft.includes(group) || !cueCatalogue(source)?.files.has(file) ||
          binding.files?.find(row => row.mac === source)?.file !== file) return;
      for (const t of targets) {
        if (!t.checked || !recipients.includes(t.value) || !group.members.includes(t.value) || !eligible(t.value)) continue;
        const row = binding.files.find(r => r.mac === t.value);
        if (row) row.file = file;
      }
      render();
    };
  }

  function renderPanelGroupCue(binding: NonNullable<Cue['panelGroupPlayback']>) {
    const group = panelGroupDraft.find(group=>group.id === binding.group);
    const fresh = group && editableCueGroup(group,binding);
    return (fresh ? groupFields(group,saving || panelPlaying || panelVerifying) : '') +
      playbackChoice(binding.kind,'group-') +
      (binding.kind === 'file' ? `<label>${L.html("Media type")}<select data-field="profile-playback-group-media">${option('scene',L.text("Scenes"),binding.mediaType!)}${option('playlist',L.text("Playlists"),binding.mediaType!)}</select></label>` +
      (group?.members ?? []).map(mac=>{
        const device = panelControllerDraft.find(device=>device.mac === mac);
        const file = binding.files?.find(entry=>entry.mac === mac)?.file ?? '';
        const report = cueCatalogue(mac);
        const files = report ? [...report.files]
          .filter(file=>file.endsWith(binding.mediaType === 'scene' ? '.scn' : '.pl')) : [];
        return `<label>${escape(device ? cueTargetLabel(device) : mac)}<select data-field="profile-playback-group-file" data-member-mac="${mac}">
          ${mediaOptions(files,file)}</select></label>
          ${files.includes(file) && !panelCueReads.get(mac) && group && group.members.length > 1 ?
            `<button type="button" data-action="copy-group-media" data-id="${escape(mac)}">${L.html('Copy to others')}</button>` : ''}
          ${cueMediaStatus(mac)}`;
      }).join('') + repeatChoice(!!binding.loop,'group-') :
      binding.kind === 'colour' ? `<p class="field-help">${L.html("Group colour requires compatible channel layouts.")}</p><div data-installed-cue-colour="web"></div>` : '') +
      `<p class="field-help">${L.html("Group members share an action. Timing may vary.")}</p>`;
  }
  function targetOptions(c: Config, value: string) {
    return [...c.groups.map(g => [`group:${g.id}`, L.text('{0} group',g.name)]), ...c.targets.map(t => [t.id, t.name])].map(([id, name]) => `<option value="${escape(id)}" ${id === value ? 'selected' : ''}>${escape(name)}</option>`).join('');
  }
  const option = (value: unknown, name: unknown, selected: string) => `<option value="${escape(value)}" ${value === selected ? 'selected' : ''}>${escape(name)}</option>`;
  function addLog(message: string) { log.unshift({ time: Date.now(), message }); log = log.slice(0, 30); }
  function render() {
    renderLanguageMenu();
    renderWebAccess();
    const previousSection=$<HTMLElement>('#editor')!.dataset.section;
    const scroll = {left: scrollX, top: scrollY, behavior: 'instant' as const};
    const previousWarnings = warningSnapshot($<HTMLElement>('#editor')!);
    const active = (document.activeElement)!;
    const focusKey = ['data-field', 'data-network', 'data-installed-network', 'data-binding', 'data-target-name', 'data-group-name', 'data-osc'].find(key => active?.hasAttribute(key));
    const focusValue = focusKey ? active.getAttribute(focusKey) : '';
    (document.documentElement.dataset as PanelDataset).theme = theme;
    applyPalette(config());
    $<HTMLButtonElement>('#theme-button')!.innerHTML = icon(theme === 'light' ? 'moon' : 'sun');
    $<HTMLButtonElement>('#theme-button')!.setAttribute('aria-label', L.text(theme === 'light' ? 'Switch to dark theme' : 'Switch to light theme'));
    const routes = sections(), current = routes[section];
    $<HTMLElement>('#sidebar')!.innerHTML = `<small>${L.html("DEVICE WORKSPACE")}</small>${Object.entries(routes).map(([id, [i, name]]) => `<button data-action="section" data-id="${id}" class="${section === id ? 'active' : ''}" ${section === id ? 'aria-current="page"' : ''}>${icon(i)}${name}</button>`).join('')}<div class="sidebar-foot">${L.html("Ethernet only")}<br>${L.html("480 × 480 touchscreen")}</div>`;
    const heading = (title: string, description: string) => `<div class="editor-heading"><span class="eyebrow">${L.html("WEB CONFIGURATION")}</span><h1 tabindex="-1">${title}</h1>${__PANEL_PROFILE__ && ['groups', 'visibility', 'protection'].includes(section) ? '' : `<p>${description}</p>`}</div>`;
    const content: Record<SectionId, () => string> = { overview: () => renderOverview()+renderIdentification(), pages: renderPages, devices: renderDevices, controls: renderControls, protection: renderProtection, visibility: renderVisibility, groups: renderGroups, network: () => renderNetwork()+(__PANEL_PROFILE__&&panelProfileSession?.servicesAvailable?installedServices.render():'')+(panelProfileSession?.oscAvailable?installedOsc?.render()??'':''), firmware: renderFirmware, display: renderDisplay, backup: renderBackup, diagnostics: renderDiagnostics };
    $<HTMLElement>('#editor')!.innerHTML = heading(current[1], current[2]) + `<div id="connection-notice">${connectionNotice()}</div>` + (errors.length ? `<div class="error-box" role="alert">${errors.map(e=>escape(L.message(e))).join(`<br>`)}</div>` : '') + content[section]();
    if (__PANEL_PROFILE__ && section === 'overview' && panelProfileSession) {
      const profile = panelProfileSession.profile;
      const mapped = profile.pages.some(page => page.cues.some(cue => cue.visible && (cue.playback || cue.groupPlayback)));
      const steps: [string,string,boolean?][] = [
        [L.text(profile.controllers.length ? "Manage PixLites" : "Connect a PixLite"), 'devices', !!profile.controllers.length],
        [L.text("Edit cue"), 'pages', mapped],
      ];
      if (mapped) steps.push([L.text("Test on the touchscreen"), '']);
      showProgress($<HTMLElement>('[data-progress]')!, steps, L.text("Saved"), L.text("Set up"));
    }
    if(previousSection&&previousSection!==section)for(const child of $<HTMLElement>('#editor')!.children)child.classList.add('editor-route-enter');
    ($<HTMLElement>('#editor')!.dataset as PanelDataset).section=section;
    for(const b of document.querySelectorAll<HTMLElement>('#workspace-save button'))(b as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled=!dirty()||boot.active||saving||panelVerifying;
    if (!isSimulator) { const r=location.hash.slice(2); if(r!==section) history.replaceState(null,'','#/'+section); }
    animateWarnings($<HTMLElement>('#editor')!, previousWarnings);
    renderPanel();
    installedCueColourControls?.sync();
    $<HTMLElement>('#editor')!.inert = boot.active || saving; $<HTMLElement>('#sidebar')!.inert = boot.active || saving;
    if (section === 'display') { if ($<HTMLInputElement>('#new-passcode')) $<HTMLInputElement>('#new-passcode')!.value = pendingPasscode; if ($<HTMLInputElement>('#confirm-passcode')) $<HTMLInputElement>('#confirm-passcode')!.value = pendingConfirm; }
    notifyWorkspace();
    if (!isSimulator && previousSection && previousSection !== section && !boot.active && !saving) {
      focusEditor();
    } else if (focusKey) document.querySelector<HTMLElement>(`[${focusKey}="${CSS.escape(focusValue!)}"]`)?.focus({ preventScroll: true });
    revealNavigation();
    if (previousSection === section) window.scrollTo(scroll);
    loadCueMedia();
  }
  function revealNavigation() {
    const nav = $<HTMLElement>('#sidebar'), active = nav.querySelector<HTMLElement>('[aria-current="page"]');
    if (active && nav.scrollWidth > nav.clientWidth) nav.scrollLeft = active.offsetLeft - nav.clientWidth / 2 + active.offsetWidth / 2;
  }
  window.addEventListener('resize', revealNavigation);
  function focusEditor(preventScroll = true) {
    const heading = $<HTMLElement>('#editor h1');
    heading?.focus({preventScroll: true});
    if (!preventScroll) heading?.scrollIntoView({block: 'start', behavior: 'instant'});
  }
  function savebar() {
    return `<div class="savebar"><small id="draft-state">${dirty() ? L.text("Unsaved draft") : L.text("Saved")}</small><div class="save-actions"><button data-action="discard" ${!dirty() ? 'disabled' : ''}>${L.html("Discard")}</button><button data-action="save" class="primary" ${!dirty() || panelVerifying ? 'disabled' : ''}>${L.html("Save changes")}</button></div></div>`;
  }
  function renderIdentification() {
    return `<div class="card card-body"><p>8 s</p><button data-action="identify-panel" ${!adminActive()||identifyRequest||saving||boot.active?'disabled':''}>${L.html(identifyRequest?'Checking...':__PANEL_PROFILE__?'Identify panel':'Preview identification')}</button>${identifyMessage?`<p role="${identifyFailed?'alert':'status'}">${escape(L.message(identifyMessage))}</p>`:''}</div>`;
  }
  function renderOverview() {
    if (__PANEL_PROFILE__) {
      const roster = panelProfileSession?.profile.controllers;
      const heading = roster?.length ? L.html("Touch Panel overview") : L.html("Set up your Touch Panel.");
      const summary = roster
        ? roster.length ? L.text("Saved controllers still require live verification.") : L.text("Find a PixLite on Ethernet, add it to your draft, then save.")
        : L.text("Sign in to load the saved panel profile.");
      return `<div class="overview-hero"><div><h2>${heading}</h2><p>${L.html(summary)}</p>
        </div><div class="overview-panel-glyph" aria-hidden="true">${icon('th-large')}</div></div>
        ${roster ? '<ol data-progress></ol>' : ''}
        <div class="overview-stats"><div><small>${L.html("Saved controllers")}</small><strong>${roster?.length ?? '—'}</strong></div>
        <div><small>${L.html(roster?.length ? "Touchscreen pages" : "Panel address")}</small><strong class="address">${roster?.length ? L.number(saved.pages.length) : escape(location.host)}</strong>${roster?.length ? '' : '<span>Ethernet</span>'}</div></div>`;
    }
    const a=M.networkView(candidate||network,automaticSource), online=saved.targets.filter(t=>M.connectionReady(runtime[t.id],performance.now())).length;
    const steps=[['devices','1',L.text("Connect your PixLites"),L.text("Discover controllers or connect by IP."),saved.targets.length>0],['pages','2',L.text("Build the touchscreen"),L.text("Create cue pages and choose operator controls."),saved.pages.some(p=>p.cues.length)],['display','3',L.text("Make it yours"),L.text("Set artwork, colour palette and touch access."),false]];
    return `<div class="overview-hero"><div><span class="eyebrow">${saved.targets.length?L.text("VENUE CONTROL"):L.text("FIRST-TIME SETUP")}</span><h2>${saved.targets.length?L.text("Touch Panel overview"):L.text("Set up your Touch Panel.")}</h2><p>${saved.targets.length?L.text("Configure controllers and cues."):L.text("Connect controllers, build cue pages, then save.")}</p><button class="primary" data-action="section" data-id="${saved.targets.length?'pages':'devices'}">${saved.targets.length?L.text("Edit touchscreen pages"):L.text("Connect a PixLite")}</button></div><div class="overview-panel-glyph" aria-hidden="true">${icon('th-large')}</div></div><div class="overview-stats"><div><small>${L.text("Controllers")}</small><strong>${online}<span> / ${saved.targets.length} ${L.html("online")}</span></strong></div><div><small>${L.html("Touchscreen pages")}</small><strong>${saved.pages.length}<span> ${L.html("· {0} cues", L.number(saved.pages.reduce((n,p)=>n+p.cues.length,0)))}</span></strong></div>${saved.targets.length?'':`<div><small>${L.html("Panel address")}</small><strong class="address">${escape(a.ip)}</strong><span>${`${a.method} · Ethernet`}</span></div>`}</div><div class="setup-steps">${steps.map(([id,n,title,description,done])=>`<button data-action="section" data-id="${id}"><span class="step-index ${done?'done':''}">${done?'✓':n}</span><span><strong>${title}</strong><small>${description}</small></span>${icon('arrow-right')}</button>`).join('')}</div><div class="card"><div class="card-head"><h3>${L.html("Connected controllers")}</h3><button class="text-button" data-action="section" data-id="devices">${L.text("Manage")}</button></div><div class="card-body">${saved.targets.length?saved.targets.map(t=>`<div class="overview-controller"><span class="status-dot ${runtime[t.id].online?'':'warn'}"></span><span><strong>${escape(t.name)}</strong><small>${escape(t.model)} · ${escape(t.ip)}</small></span><span class="badge ${M.connectionReady(runtime[t.id],performance.now())?'good':'warn'}">${L.message(M.connectionState(runtime[t.id],performance.now()))}</span></div>`).join(''):`<p class="empty">${L.html("No controllers connected yet. Your setup starts here.")}</p>`}</div></div>`;
  }
  function applyPalette(c: Config) {
    const p = M.paletteSettings(c.palette), style = document.documentElement.style;
    style.setProperty('--orange', p.accent);
    style.setProperty('--orange-soft', p.accent === '#F15A2C' ? theme === 'dark' ? '#482a21' : '#fff0e9' : p.accent + (theme === 'dark' ? '2e' : '19'));
    style.setProperty('--accent-ink', M.paletteInk(p.accent));
    style.setProperty('--accent-label', p.accent === '#F15A2C' ? p.accent : M.paletteLabel(p.accent, theme === 'dark' ? '#262526' : '#FFFFFF'));
    style.setProperty('--panel-accent-label', p.accent === '#F15A2C' ? p.accent : M.paletteLabel(p.accent, '#242326'));
  }
  function commandReason(c: Config,key: string) {
    const rs=c.targets.map((t)=>runtime[t.id]);
    if(!rs.length)return L.text("Add a controller first.");
    if(key==='aux'&&!rs.some((r)=>r?.auxMode==='DMX512Out'))return rs.every((r)=>r?.auxMode==='DMX512In')?L.text("Aux 1 is configured as an input."):L.text("No Aux 1 port is configured as an output.");
    if(key==='scene'||key==='playlist') {
      if(!rs.some((r)=>r?.sdInserted===true))return rs.some(r=>typeof r?.sdInserted!=='boolean')?L.text("microSD status unavailable."):L.text("Insert a microSD card to use playback.");
      if(!c.targets.some((t)=>runtime[t.id]?.sdInserted&&M.catalogueFiles(t.id,key,runtime).length))return `No ${key==='scene'?'scenes':'playlists'} available.`;
    }
    if(key==='colour'&&!c.targets.some((t)=>M.colourLayout(c,t.id,runtime).available))return L.text("Pixel colour layout is unavailable.");
    return '';
  }
  function renderProtection() {
    if (__PANEL_PROFILE__) return `<div class="card"><div class="card-body"><p role="status">${L.html("Controller actions always require confirmation. Custom confirmation rules are not available on this panel.")}</p></div></div>`;
    const policies = M.protectionSettings(draft.protection);
    return `<div class="callout">${L.html("File prompts always apply. Group Blank requires confirmation.")}</div>${Object.entries(M.commands).map(([key, label]) => {const reason=commandReason(draft,key),p=policies.commands[key],help=reason||(!p.enabled?L.text("Enable confirmation to edit the message."):key==='aux'?L.text("Applies only to Aux 1 outputs."):'');return `<div class="card" data-command-setting="${key}" data-unavailable="${!!reason}"><div class="card-head"><h3>${L.html(label)}</h3><span class="badge ${reason?'':'changed'}">${reason?L.text("UNAVAILABLE"):L.text("DRAFT")}</span></div><div class="card-body stack"><label class="check-row"><input type="checkbox" data-protection="${key}" aria-describedby="reason-${key}" ${p.enabled ? 'checked' : ''} ${reason?'disabled':''}><span>${key==='scene'?L.text("Confirm all scenes"):key==='playlist'?L.text("Confirm all playlists"):L.text("Require confirmation")}</span></label><label>${L.html("Confirmation message")}<textarea data-protection-message="${key}" rows="3" maxlength="160" aria-describedby="reason-${key}" ${reason||!p.enabled ? 'disabled' : ''}>${escape(p.message)}</textarea></label><p class="field-help" id="reason-${key}">${escape(L.message(help))}</p>${(key==='scene'||key==='playlist')?mediaProtection(key,policies):''}</div></div>`;}).join('')}${savebar()}`;
  }
  function mediaProtection(type: MediaType,policies: Protection) {
    return draft.targets.map(t=>`<details><summary>${escape(t.name)} · ${type==='scene'?L.text('Scenes'):L.text('Playlists')}${runtime[t.id].sdInserted===true?'':L.text(" · microSD unavailable")}</summary>${M.catalogueFiles(t.id,type,runtime).map(file=>{const p=policies.media[t.id]?.[type]?.[file]||M.confirmationSettings();return `<div class="stack"><label class="check-row"><input type="checkbox" data-media-protection="${t.id}" data-type="${type}" data-file="${escape(file)}" ${p.enabled?'checked':''} ${runtime[t.id].sdInserted===true?'':'disabled'}><span>${escape(friendlyMedia(file))}</span></label>${p.enabled?`<label>${L.html("Confirmation message")}<textarea data-media-message="${t.id}" data-type="${type}" data-file="${escape(file)}" ${runtime[t.id].sdInserted===true?'':'disabled'} maxlength="160" rows="2">${escape(p.message)}</textarea></label>`:''}</div>`;}).join('')||`<p>${L.html("No media available.")}</p>`}</details>`).join('');
  }
  function editMediaProtection(el: HTMLInputElement | HTMLTextAreaElement,toggle: boolean) {
    const id=(((el)! as HTMLElement).dataset as PanelDataset).mediaProtection||(((el)! as HTMLElement).dataset as PanelDataset).mediaMessage,type=(((el)! as HTMLElement).dataset as PanelDataset).type,file=(((el)! as HTMLElement).dataset as PanelDataset).file;
    if(!['scene','playlist'].includes(type)||!draft.targets.some(t=>t.id===id)||runtime[id]?.sdInserted!==true||!M.catalogueFiles(id,type,runtime).includes(file))return;
    draft.protection=M.protectionSettings(draft.protection);
    const p=((draft.protection.media[id]??={})[type]??={})[file]??=M.confirmationSettings();
    if(toggle){p.enabled=((el)! as HTMLInputElement).checked;render();$<HTMLElement>('[data-media-protection="'+id+'"][data-type="'+type+'"]')!.closest<HTMLDetailsElement>('details')!.open=true;}else if(p.enabled){p.message=((el)! as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value;changed();}
  }
  function renderPalette() {
    const p = M.paletteSettings(draft.palette);
    const supported=!__PANEL_PROFILE__||(panelProfileSession?.profile.schemaVersion??0)>=14;
    const accent=`<div class="card"><div class="card-head"><h3>${L.html('Global interface accent')}</h3></div><div class="card-body stack"><div class="row"><label>${L.html('Theme accent')}<input type="color" data-interface-accent value="${p.accent}" ${supported&&!saving?'':'disabled'}></label><strong>${escape(p.accent)}</strong><button data-action="accent-reset" ${supported&&!saving?'':'disabled'}>${L.html('Restore Advatek orange')}</button></div><p class="field-help">${L.html(supported?'Draft preview shows the accent. Save changes applies it globally.':'Update panel firmware before changing the interface accent.')}</p></div></div>`;
    if (__PANEL_PROFILE__) return accent;
    return accent+`<div class="card"><div class="card-head"><h3>${L.html("Interface colour palette")}</h3><span class="badge changed">${L.text("DRAFT")}</span></div><div class="card-body stack palette-body"><p><strong>${escape(p.name)}</strong> · ${escape(p.accent)}</p><div class="palette-swatches">${[{ name: L.text("Theme accent"), value: p.accent }, ...p.colors].map(color => `<span style="--swatch:${color.value}"><i></i>${escape(color.name)}</span>`).join('')}</div><div class="row"><button data-action="upload-palette">${L.html("Upload palette")}</button><button data-action="palette-template">${L.html("Download JSON template")}</button><button data-action="palette-reset">${L.html("Restore Advatek orange")}</button></div><p class="field-help">${L.text("JSON, up to 8 KiB. One accent and 1 to 12 colours. Preview, then save.")}</p></div></div>`;
  }
  async function uploadPalette(file: { name: string; size: number; text: () => string|PromiseLike<string>; }) {
    const epoch = ++paletteEpoch;
    if (!file.name.toLowerCase().endsWith('.json') || !file.size || file.size > 8192) return toast('Choose a non-empty palette JSON file up to 8 KiB.');
    try {
      const p = M.parsePalette(JSON.parse(await file.text()));
      if (epoch !== paletteEpoch) return;
      if (!isSimulator && !requireAdmin()) return;
      draft.palette = p; render(); toast('Palette added to draft. Preview it, then save.');
    } catch (error) { if (epoch === paletteEpoch) toast(error instanceof SyntaxError ? 'Could not read palette JSON.' : (error as Error).message); }
  }
  function cueAccentOptions(q: Cue) {
    const p = M.paletteSettings(draft.palette), selected = q.accentMode === 'theme' || q.accentMode === undefined && q.accent.toUpperCase() === '#F15A2C' ? 'theme' : q.accent;
    const choices = [['theme', L.text("Theme accent ({0})", p.name)], ...p.colors.map(color => [color.value, color.name])];
    if (!choices.some(([value]) => value === selected)) choices.push([q.accent, L.text("Saved colour {0}", q.accent)]);
    return choices.map(([value, name]) => option(value, name, selected)).join('');
  }
  function renderVisibility() {
    if (__PANEL_PROFILE__) return `<div class="card"><div class="card-body"><p role="status">${L.html("Use Panel pages to show or hide individual cues. Other visibility settings are not available on this panel.")}</p></div></div>`;
    return `<div class="card"><div class="card-head"><h3>${L.html("Operator commands")}</h3><span class="badge changed">${L.text("DRAFT")}</span></div><div class="card-body"><p class="field-help">${L.html("Show or hide controls without stopping playback.")}</p>${Object.entries(M.commands).map(([key,label])=>{const reason=commandReason(draft,key);return `<label class="check-row" data-unavailable="${!!reason}"><input type="checkbox" data-command-visibility="${key}" ${M.commandVisible(draft,key)?'checked':''} ${reason?'disabled':''}><span>${L.html(label)}</span><small>${escape(L.message(reason))}</small></label>`;}).join('')}</div></div><div class="card"><div class="card-head"><h3>${L.html("Cue buttons")}</h3></div><div class="card-body">${draft.pages.map(p => `<h4 class="visibility-heading">${escape(p.name)}</h4>${p.cues.map(q => `<label class="check-row"><input type="checkbox" data-cue-visibility="${q.id}" ${q.visible !== false ? 'checked' : ''}><span>${escape(q.label)}</span><small>${!q.panelPlayback && M.cueMissingMedia(draft, q, runtime).length ? L.text("Missing media") : panelCueVisible(draft, q) ? L.text("Visible") : L.text("Hidden")}</small></label>`).join('')}`).join('')}</div></div><div class="card"><div class="card-head"><h3>${L.html("Scenes & playlists")}</h3></div><div class="card-body"><p class="field-help">${L.html("Lists follow controller reads. Confirmed deletions disappear.")}</p>${draft.targets.map(t => `<details class="visibility-device" open><summary>${escape(t.name)} · ${escape(t.model)}</summary>${(["scene", "playlist"] as const).map(type => `<div class="row between"><h4 class="visibility-heading">${type === 'scene' ? L.text("Scenes") : L.text("Playlists")}</h4><button data-action="show-all-media" data-id="${t.id}" data-type="${type}" class="text-button">${L.html("Show all {0}", type==='scene'?L.text('scenes'):L.text('playlists'))}</button></div>${M.catalogueFiles(t.id, type, runtime).map(file => `<label class="check-row"><input type="checkbox" data-media-visibility="${t.id}" data-type="${type}" data-file="${escape(file)}" ${!(draft.visibility?.media?.[t.id]?.[type] || []).includes(file) ? 'checked' : ''}><span>${escape(friendlyMedia(file))}</span></label>`).join('')}`).join('')}</details>`).join('')}</div></div>${savebar()}`;
  }
  function renderPages() {
    const p = currentPage(), q = currentCue();
    // A saved profile invalidates its catalogue read. Keep the control in place
    // during the refresh and require a verified file before enabling it.
    const lightSwitch = __PANEL_PROFILE__ && lightSwitchSource(q, false);
    const toolbar = `<div class="page-toolbar"><label>${L.html("Page")}<select data-field="editor-page">${draft.pages.map(p => option(p.id, p.name, editorPage)).join('')}</select></label><button data-action="add-page" ${draft.pages.length >= 8 ? 'disabled' : ''}>${L.html("+ Page")}</button><button data-action="remove-page" ${draft.pages.length < 2 ? 'disabled' : ''}>${L.html("Delete page")}</button></div>`;
    const title = `<label>${L.html("Page title")}<input data-field="page-name" maxlength="${__PANEL_PROFILE__ ? 24 : 40}" value="${escape(p.name)}"></label>` +
      (__PANEL_PROFILE__ && q?.panelPlayback && installedCueFileMissing(draft, q)
        ? `<p class="media-error" role="status">${L.html("Missing media")}: ${escape(q.panelPlayback.file)} (${escape(panelCueTarget(q) ?? q.panelPlayback.mac)})</p>` : '');
    const addPlayback = __PANEL_PROFILE__ && p.cues.length < 6
      ? `<button data-action="add-profile-playback-cue" ${saving ? 'disabled' : ''}>${L.html("+ Add cue")}</button>` : '';
    const destinations = __PANEL_PROFILE__ ? draft.pages.filter(page => page.id !== p.id && page.cues.length < 6) : [];
    const moveCue = destinations.length ? `<label>${L.html("Move cue to page")}<select data-field="move-profile-cue"><option value="">${L.html("Choose page")}</option>${destinations.map(page => option(page.id, page.name, '')).join('')}</select></label>` : '';
    const powerAvailable = __PANEL_PROFILE__ || draft.targets.some(t => M.profiles[t.id].pwrOut);
    const builtIn=`<div class="card"><div class="card-head"><h3>${L.html("Built-in pages")}</h3></div><div class="card-body"><label class="check-row"><input type="checkbox" data-power-page ${M.displaySettings(draft.display).powerPageEnabled?'checked':''} ${powerAvailable?'':'disabled'}><span>${L.text("Show Power & fuses on the touchscreen")}</span></label><p class="field-help">${L.html("Requires a powered A-Series controller.")}</p></div></div>`;
    if (!q && __PANEL_PROFILE__) return builtIn+toolbar+`<div class="card"><div class="card-body stack">${title}<h3>${L.html("No cues configured")}</h3>${addPlayback}</div></div>${savebar()}`;
    if (!q) return builtIn+`<div class="card"><div class="card-body stack"><h3>${L.html("No cues configured")}</h3><p>${draft.targets.length ? L.text("Add a cue for a saved controller, or use the output controls.") : L.text("Add a PixLite in the web PixLites page, then save to connect this panel.")}</p>${draft.targets.length ? `<button data-action="add-cue">${L.text("+ Add cue")}</button>` : `<button data-action="section" data-id="devices">${L.html("Configure PixLites")}</button>`}</div></div>${savebar()}`;
    return builtIn+toolbar+`
      <div class="card"><div class="card-body">${title}</div><div class="cue-list">${p.cues.map((c, n) => `<div class="row"><button data-action="select-cue" data-id="${escape(c.id)}" class="cue-row ${q.id === c.id ? 'selected' : ''}" style="flex:1"><span class="cue-number">${n + 1}</span><span class="cue-symbol">${icon(tileIcon(c))}</span><span class="cue-copy"><strong>${escape(c.label)}</strong><small>${escape(cueEditorSummary(c))}</small></span></button><span class="reorder"><button data-action="move-cue" data-id="${escape(c.id)}" data-direction="-1" aria-label="${L.html("Move {0} up", escape(c.label))}" ${n === 0 ? 'disabled' : ''}>${icon('arrow-right', 'turn-up')}</button><button data-action="move-cue" data-id="${escape(c.id)}" data-direction="1" aria-label="${L.html("Move {0} down", escape(c.label))}" ${n === p.cues.length - 1 ? 'disabled' : ''}>${icon('arrow-right', 'turn-down')}</button></span></div>`).join('')}</div>${__PANEL_PROFILE__ ? (addPlayback ? `<div class="card-body stack">${addPlayback}</div>` : '') : p.cues.length < 6 ? `<div class="card-body"><button data-action="add-cue">${L.text("+ Add cue")}</button></div>` : ''}</div>
      <div class="card"><div class="card-head"><h3>${L.html("Edit cue")}</h3><button data-action="remove-cue" data-id="${q.id}" class="text-button">${L.html("Delete cue")}</button></div><div class="card-body stack">
      ${moveCue}<label class="check-row"><input type="checkbox" data-field="cue-visible" ${q.visible !== false ? 'checked' : ''}><span>${L.html("Show this cue button")}</span></label><p class="field-help">${panelCueVisible(draft, q) ? L.text("Visible in draft") : L.text("Hidden in draft, including any command or media visibility rules")}</p>${!q.panelPlayback && missingCueDescription(draft, q) ? `<p class="media-error" role="status">${escape(missingCueDescription(draft, q))}</p>` : ''}<label>${L.html("Button label")}<input data-field="cue-label" maxlength="24" value="${escape(q.label)}"></label>
      ${__PANEL_PROFILE__ && (panelProfileSession?.profile.schemaVersion ?? 0) >= 18 ?
        '<label class="check-row"><input type="checkbox" data-field="confirm-touch" '+(q.confirmTouch ? 'checked' : '')+'><span>'+L.html("Confirm touchscreen taps")+'</span></label>' : ''}
      ${__PANEL_PROFILE__ ? renderPanelCuePlayback(q) : ''}<div class="grid-two"><label>${L.text("Icon")}<select data-field="cue-icon">${M.icons.map(i => option(i, ({ play: L.text("Play"), list: L.text("Playlist"), stop: L.text('Square'), 'arrow-right': L.text('Arrow'), 'th-large': L.text('Grid'), server: L.text("Devices"), 'sliders-h': L.text('Sliders'), cog: L.text('Settings') })[i], q.icon)).join('')}</select></label><label>${L.text("Accent")}<select data-field="cue-accent">${cueAccentOptions(q)}</select></label></div>
      ${lightSwitch ? `<button data-action="add-light-switch" ${saving || !lightSwitchSource(q) ? 'disabled' : ''}>${L.html("Create On/Off home page")}</button>` : ''}
      ${__PANEL_PROFILE__ ? '' : `<label class="check-row"><input type="checkbox" data-cue-protected ${q.confirmation?.enabled ? 'checked' : ''}><span>${L.html("Protect this cue with a confirmation")}</span></label><label>${L.html("Custom confirmation message")}<textarea data-cue-confirmation rows="3" maxlength="160" ${!q.confirmation?.enabled ? 'disabled' : ''}>${escape(M.confirmationSettings(q.confirmation).message)}</textarea><span class="field-help">${L.html("Overrides the command message.")}</span></label>
      <div class="grid-two"><label>${L.text("Action")}<select data-field="cue-action">${[["scene", L.text("Play scene")], ["playlist", L.text("Play playlist")], ['colour',L.text("Set colour")], ['blank', L.text("Blank outputs")], ['live', L.text("Return to Live")]].map(([v, n]) => option(v, n, q.action)).join('')}</select></label><label>${L.text("Target")}<select data-field="cue-target">${targetOptions(draft, q.target)}</select></label></div>
      ${q.action === 'colour' ? cueColourFields(q) : (q.action === 'scene' || q.action === 'playlist') ? `${M.members(draft, q.target).map(id => `<label>${L.html("{0} media", escape(draft.targets.find(t => t.id === id)!.name))}<select data-binding="${id}"><option value="">${L.html(q.action==='scene'?'Choose scene':'Choose playlist')}</option>${M.catalogueFiles(id, q.action as MediaType, runtime).map(name => option(name, friendlyMedia(name), q.bindings[id])).join('')}</select></label>`).join('')}<label>${L.text("Repeat")}<select data-field="cue-repeat">${option('loop', L.text("Loop until stopped"), q.repeat)}${option('once', L.text("Play once"), q.repeat)}</select></label>` : `<p class="field-help">${L.html("Saved cue actions run only when pressed.")}</p>`}`}
      </div></div>${savebar()}`;
  }
  function cueColourFields(q: Cue) {
    const layout=M.colourLayout(draft,q.target,runtime), color=q.colour||{hex:'#F15A2C',whites:[0,0]};
    return `<label>${L.html("Saved colour")}<input type="color" data-cue-colour value="${color.hex}"></label>${(layout.labels||[]).slice(3).map((name: string,i: number)=>`<label>${L.html(name)}<input type="range" min="0" max="255" data-cue-white="${i}" value="${color.whites[i]}"></label>`).join('')}<p class="field-help">${layout.available?layout.kind+' cue. Saving does not operate outputs.':escape(L.message(layout.reason))}</p>`;
  }
  function verificationText(verification: NonNullable<typeof panelVerification>) {
    return verification.inspection ? L.text('Identity verified. PixLite API v1.{0}.',verification.inspection.apiMinor) +
      (verification.nativePlayback ? ' '+L.text('Touchscreen credentials enabled for up to 15 minutes.') : '') : L.message(verification.message);
  }
  function controllerStatus({status}: ControllerInspection) {
    if (!status) return `<p class="field-help">${L.html("Controller status could not be read.")}</p>`;
    const mode = {live: L.text("Live"), testData: L.text("Test data"), playback: L.text("Playback"), record: L.text('Recording')}[status.mode];
    const fields = [mode, status.file || L.message(status.operation), status.playlistItem && L.text('Playlist item {0}', status.playlistItem),
      status.paused ? L.text('Paused') : '', status.errorCode === undefined ? '' : L.text('Controller error {0}', L.number(status.errorCode))];
    return `<p class="field-help">${L.html('Last read: {0}', escape(fields.filter(Boolean).join(' · ')))}</p>`;
  }
  function renderDevices() {
    if (__PANEL_PROFILE__) {
      const details = (device: DiscoveredController) => `<div><strong>${escape(device.model)}</strong><br><small>${escape(device.ip)} · ${escape(device.mac)}</small></div>`;
      const catalogue = (report: ControllerInspection) => {
        if (report.catalogue !== 'complete') {
          const message = {
            'no-card': L.text("The controller reports no microSD card."),
            busy: L.text("The controller reports the catalogue is busy."),
            refused: L.text("The controller refused the catalogue read."),
            limit: L.text("The catalogue exceeds the supported size or file count."),
            unavailable: L.text('A complete catalogue could not be read.'),
          }[report.catalogue];
          return `<p class="field-help">${message}</p>`;
        }
        if (!report.files.length) return `<p class="field-help">${L.html("The controller reports no scene or playlist files.")}</p>`;
        const lists = ['.scn', '.pl'].map(suffix => {
          const files = report.files.filter(file => file.name.endsWith(suffix));
          if (!files.length) return '';
          const title = suffix === '.scn' ? L.text("Scenes") : L.text("Playlists");
          return `<details><summary>${title} (${files.length})</summary><ul>${files.map(file =>
            `<li>${escape(file.name)}${file.visible ? '' : ` <small>${L.html("(hidden on controller)")}</small>`}</li>`).join('')}</ul></details>`;
        });
        return lists.join('');
      };
      const savedControllers = panelProfileSession?.profile.controllers ?? [];
      const rows = panelControllerDraft.map(device => {
        const persisted = savedControllers.some(saved => saved.mac === device.mac && saved.ip === device.ip);
        const verification = panelVerification?.mac === device.mac ? panelVerification : null;
        return `<div class="stack"><div class="row between">${details(device)}
          <small>${persisted ? L.text("Saved") : L.text("In draft")}</small>
          <button data-action="panel-remove-controller" data-id="${device.mac}" ${saving || panelVerifying ? 'disabled' : ''}>${L.html("Remove from draft")}</button></div>
          <label>${L.html("RGBWX white channel assignment")}<select data-panel-white-order="${device.mac}" ${saving || panelVerifying || panelPlaying ? 'disabled' : ''}>
            ${[['unassigned',L.text("Unassigned W / X")],['warm-cool',L.text("RGBCCT: W warm, X cool")],['cool-warm',L.text("RGBCCT: W cool, X warm")]].map(([v,n]) => option(v,n,device.whiteOrder || 'unassigned')).join('')}</select>
            <span class="field-help">${L.html("Match W/X roles to the pixel wiring.")}</span></label>
          ${persisted ? `<div class="row">
            <label>${L.html("Operator password (if required)")}<input data-pixlite-password="${device.mac}" type="password" maxlength="127" autocomplete="off"></label>
            <label class="check-row"><input data-pixlite-native="${device.mac}" type="checkbox"><span>${L.html("Enable touchscreen credentials for 15 minutes")}</span></label>
            <button data-action="panel-verify-controller" data-id="${device.mac}" ${saving || panelVerifying ? 'disabled' : ''}>${L.html("Verify controller")}</button>
            </div>` : ''}
          ${persisted && verification ? `<p class="${verification.ok ? 'field-help' : 'error-box'}" role="status">${escape(verificationText(verification))}</p>` : ''}
          ${persisted && verification?.inspection ? controllerStatus(verification.inspection) + catalogue(verification.inspection) : ''}
          </div>`;
      });
      const found = (panelDiscovery ?? []).map(device => {
        const duplicate = panelControllerDraft.some(other => other.mac === device.mac || other.ip === device.ip);
        return `<div class="row between">${details(device)}<button data-action="panel-adopt-controller" data-id="${device.mac}"
          ${saving || duplicate || panelControllerDraft.length >= 16 ? 'disabled' : ''}>${L.html("Add to draft")}</button></div>`;
      });
      return `<div class="card"><div class="card-body stack">
        <h3>${L.html("Controller setup")}</h3><p>${L.html("Add controllers to the draft, then save. Use Verify controller to check a saved controller's identity.")}</p>
        ${rows.join('') || `<p>${L.html("No controllers in the draft.")}</p>`}
        <button data-action="discover" ${panelDiscoveryBusy ? 'disabled aria-busy="true"' : ''}>${L.html("{0}Find controllers", icon('server'))}</button>
        <button data-action="manual-address" ${saving || panelVerifying || panelPlaying || panelControllerDraft.length >= 16 ? 'disabled' : ''}>${L.html("Connect by IP")}</button>
        ${panelDiscoveryError ? `<p class="error-box" role="alert">${escape(L.message(panelDiscoveryError))}</p>` : ''}
        ${panelDiscovery?.length === 0 ? `<p role="status">${L.html("No PixLite Mk3 controllers replied.")}</p>
          <button data-action="section" data-id="pages">${L.html("Panel pages")}</button>` : ''}
        ${found.join('')}${panelDiscovery?.length === 16 ? `<p>${L.html("Showing the first 16 replies.")}</p>` : ''}
        </div></div>`;
    }
    return `<div class="row between" style="margin-bottom:16px"><span class="badge">${L.html(draft.targets.length===1?"{0} CONTROLLER IN DRAFT":"{0} CONTROLLERS IN DRAFT",L.number(draft.targets.length))}</span><button data-action="discover">${L.html("{0}Find controllers", icon('server'))}</button><button data-action="manual-address">${L.html("Connect by IP")}</button></div><div class="card">${draft.targets.map(t => {
      const r = runtime[t.id], phase = M.connectionState(r, performance.now());
      const mediaStatus = !r.sdInserted ? `<p class="media-error" role="alert">${L.html("No microSD card inserted. Scenes and playlists unavailable.")}</p>` : '';
      return `<div class="device-card"><h3>${escape(t.name)}<span data-connection-status="${t.id}" style="view-transition-name:connection-${t.id}" class="badge ${phase === 'Online' ? 'good' : phase === 'Offline' ? 'bad' : 'warn'}">${L.html(phase)}</span></h3><p class="device-meta">${`PixLite® ${escape(t.model)} · ${escape(t.ip)}`}</p><p class="field-help" data-connection-detail="${t.id}">${escape(connectionDetail(t.id))}</p>${mediaStatus}<label>${L.html("Display name")}<input data-target-name="${t.id}" maxlength="40" value="${escape(t.name)}"></label>
      <label>${L.html("RGBWX white channel assignment")}<select data-white-order="${t.id}" ${r.colorType!=='RGBWX'?'disabled':''}>${[['unassigned',L.text("Unassigned W / X")],['warm-cool',L.text("RGBCCT: W warm, X cool")],['cool-warm',L.text("RGBCCT: W cool, X warm")]].map(([v,n]) => option(v,n,t.whiteOrder || 'unassigned')).join('')}</select><span class="field-help">${r.colorType==='RGBWX'?L.text("Match W/X roles to the pixel wiring."):L.text("Only used with RGB + W + X pixels.")}</span></label>
      <div class="row between" style="margin-top:14px"><small>${L.html("{0} scenes · {1} playlists{2}",L.number(M.catalogueFiles(t.id,'scene',runtime).length),L.number(M.catalogueFiles(t.id,'playlist',runtime).length),!r.online||!r.sdInserted?L.text(" (cached)"):'')}</small><button data-action="remove-target" data-id="${t.id}" class="text-button">${L.text("Remove")}</button></div></div>`;
    }).join('')}</div>${discovered ? virtualTargets().filter(t => virtualPresent.has(t.id) && !draft.targets.some(saved => saved.id === t.id)).map(t => `<div class="card"><div class="card-body"><span class="badge changed">${L.html("DISCOVERED CONTROLLER")}</span><h3 style="margin-top:12px">${escape(t.name)}</h3><p class="device-meta">${escape(t.model)} · ${escape(t.ip)}</p><button data-action="adopt" data-id="${t.id}">${L.html("Add to draft")}</button></div></div>`).join('') : ''}${savebar()}`;
  }
  function groupFields(group:PanelGroup, disabled:boolean) {
    return `<label>${L.html("Group name")}<input data-installed-group-name="${escape(group.id)}" maxlength="24" value="${escape(group.name)}" ${disabled ? 'disabled' : ''}></label>${panelControllerDraft.map(controller => `<label class="check-row"><input type="checkbox" data-installed-group-member="${escape(group.id)}" value="${controller.mac}" ${group.members.includes(controller.mac) ? 'checked' : ''} ${disabled ? 'disabled' : ''}><span>${escape(controller.model)} · ${escape(controller.ip)}</span><small>${controller.mac}</small></label>`).join('')}`;
  }
  function newPanelGroup(members:string[]): PanelGroup {
    let n = 1;
    const name = L.text("New group")+' ';
    while (panelGroupDraft.some(g=>g.name===name+n)) ++n;
    return {id:'group-'+hexBytes(crypto.getRandomValues(new Uint8Array(8))),name:name+n,members};
  }
  function renderGroups() {
    if (__PANEL_PROFILE__) {
      if (!panelProfileSession || panelProfileSession.profile.schemaVersion < 12)
        return `<div class="card"><div class="card-body"><p role="status">${L.html("Update the panel firmware to configure saved controller groups.")}</p></div></div>`;
      const disabled = saving || panelPlaying || panelVerifying;
      return `<div class="row between"><span class="badge">${L.html(panelGroupDraft.length===1?"{0} GROUP":"{0} GROUPS",L.number(panelGroupDraft.length))}</span><button class="primary" data-action="installed-group-add" ${disabled || !panelControllerDraft.length || panelGroupDraft.length >= 8 ? 'disabled' : ''}>${L.html("New group")}</button></div>` +
        (!panelControllerDraft.length ? `<div class="card"><div class="card-body"><p>${L.html("Connect a controller before creating a group.")}</p></div></div>` : '') +
        panelGroupDraft.map(group => `<div class="card"><div class="card-head"><h3>${escape(group.name)}</h3><button data-action="installed-group-remove" data-id="${escape(group.id)}" ${disabled ? 'disabled' : ''}>${L.html("Remove group")}</button></div><div class="card-body">${groupFields(group,disabled)}<p class="field-help">${L.html("Group playback is not synchronised. Map media per member.")}</p></div></div>`).join('') + savebar();
    }
    return `<div class="row between" style="margin-bottom:16px"><span class="badge">${L.html("{0} GROUPS",draft.groups.length)}</span><button class="primary" data-action="add-group" ${!draft.targets.length || draft.groups.length >= 8 ? 'disabled' : ''}>${L.html("New group")}</button></div>${!draft.targets.length ? `<div class="card"><div class="card-body"><p>${L.html("Connect a controller before creating a group.")}</p></div></div>` : ''}` + draft.groups.map(g => `<div class="card"><div class="card-head"><h3>${escape(g.name)}</h3><div class="row"><span class="badge">${L.html("{0} MEMBERS",g.members.length)}</span><button class="text-button" data-action="remove-group" data-id="${g.id}">${L.html("Remove group")}</button></div></div><div class="card-body"><label>${L.html("Group name")}<input data-group-name="${g.id}" maxlength="40" value="${escape(g.name)}"></label>${draft.targets.map(t => `<label class="check-row"><input type="checkbox" data-group-member="${g.id}" value="${t.id}" ${g.members.includes(t.id) ? 'checked' : ''}><span>${escape(t.name)}</span><small>${escape(t.model)}</small></label>`).join('')}<div class="callout">${L.html("Group playback is not synchronised. Map media per member.")}</div></div></div>`).join('') + savebar();
  }
  function colourWheel(surface: string, disabled: boolean) {
    const hsv = M.rgbToHsv(selectedColor), angle = (hsv.h - 90) * Math.PI / 180;
    return `<div class="colour-wheel" data-colour-wheel role="slider" tabindex="${disabled ? -1 : 0}" aria-label="${surface === 'Panel' ? L.text("Panel colour picker") : L.text("Web colour wheel")}" aria-disabled="${disabled}" aria-valuemin="0" aria-valuemax="359" aria-valuenow="${Math.round(hsv.h) % 360}" aria-valuetext="${L.html("Hue {0} degrees, saturation {1} percent. Arrow keys adjust hue and saturation.", Math.round(hsv.h), Math.round(hsv.s * 100))}"><i class="wheel-marker" style="left:${50 + Math.cos(angle) * hsv.s * 50}%;top:${50 + Math.sin(angle) * hsv.s * 50}%"></i></div>`;
  }
  function colourControls(surface: string, editing=false) {
    const c = config(), panel = surface === 'Panel';
    if (!M.commandVisible(c, 'colour')) return M.commandVisible(c, 'live') ? `<button data-action="controls-live" ${previewDraft ? 'disabled' : ''}>${L.html("Return to Live")}</button>` : '';
    const layout = M.colourLayout(c, panelTarget, runtime), disabled = previewDraft || !layout.available, attr = disabled ? 'disabled' : '';
    const channels = [...M.rgb(selectedColor)!, ...selectedWhites].slice(0, layout.labels?.length || 3);
    const sliders = layout.available ? layout.labels.map((name, i) => `<label class="rgb-channel" title="${L.html(name)}"><span>${panel ? layout.short[i] : L.html(name)}</span><input type="range" min="0" max="255" value="${channels[i]}" data-colour-channel="${i}" aria-label="${L.html("{0} {1} channel", L.text(surface), L.text(name))}" ${attr}><output data-channel-value="${i}">${channels[i]}</output></label>`).join('') : `<p class="colour-layout-error" role="status">${escape(L.message(layout.reason))}</p>`;
    const hex = `<input data-colour="hex" aria-label="${L.html("{0} hex colour", surface)}" value="${selectedColor}" pattern="#[0-9A-Fa-f]{6}" maxlength="7" style="--picked-colour:${selectedColor}" ${attr}>`;
    const presets = `<div class="colour-presets" aria-label="${L.html("Colour presets")}">${M.colourPresets(config().display.colourPresets).map(color => `<button data-action="colour-preset" data-id="${color}" style="--swatch:${color}" aria-label="${L.html("Choose {0}",color)}" ${attr}></button>`).join('')}</div>`;
    const actions = editing?`<div class="p-actions"><button data-action="local-back">${L.text("Back")}</button><button class="p-primary" data-action="local-save">${L.html("Save cue")}</button></div>`:`<div class="${panel ? 'p-actions' : 'row'}"><button data-action="colour-apply" class="${panel ? 'p-primary' : 'primary'}" ${attr}>${L.html("Apply colour")}</button><button data-action="controls-live" ${previewDraft ? 'disabled' : ''}>${L.html("Return to Live")}</button></div>`;
    if (panel) return `<div class="p-colour-main"><div class="p-colour-wheel-column">${colourWheel(surface, disabled)}${presets}</div><div class="p-colour-channels">${sliders}</div></div>${actions}`;
    return `<div class="web-colour-wheel-row">${colourWheel(surface, disabled)}<div class="colour-picker-row"><label class="colour-swatch">${L.html("Choose colour")}<input type="color" data-colour="picker" aria-label="${L.html("Web colour picker")}" value="${selectedColor}" ${attr}></label><label>${L.html("Hex colour{0}", hex)}<span class="field-help" data-colour-readback>RGB ${(M.rgb(selectedColor))!.join(', ')}</span></label></div></div><p class="field-help">${layout.available ? L.text("{0} · 8-bit channels, 0 to 255. White channels are independent of the RGB wheel.", layout.kind) : escape(L.message(layout.reason))}${layout.kind === 'RGBWX' ? L.text(" W/X roles are unassigned. Set warm/cool mapping in PixLites for RGBCCT.") : ''}</p>${presets}${sliders}${actions}`;
  }
  function renderColourPage(c: Config) {
    const layout = M.colourLayout(c, panelTarget, runtime);
    return `<div class="p-body p-controls p-colour-page"><div class="p-colour-target">${panelTargetControl(c)}<span>${layout.available ? layout.kind : L.text("Unavailable")}<small>${L.html("Preview only")}</small></span></div>${colourControls("Panel")}</div>`;
  }
  function modeReadback(c: Config) {
    return M.members(c, panelTarget).map(id => `<div class="mode-readback"><strong>${escape(c.targets.find((t) => t.id === id)!.name)}</strong><span>${escape(runtime[id].media ? friendlyMedia(runtime[id].media) : L.message(runtime[id].mode))}${runtime[id].mode === 'Colour' ? ` <i style="background:${runtime[id].color}" class="mini-swatch"></i>${runtime[id].color}${(runtime[id].colorChannels?.length)! > 3 ? L.html('· channels {0}',(runtime[id].colorChannels)!.join(', ')) : ''}` : ''}</span></div>`).join('');
  }
  function renderControls() {
    if (__PANEL_PROFILE__) {
      const report = panelVerification?.inspection;
      const target = panelProfileSession?.profile.controllers.find(device => device.mac === panelVerification?.mac);
      const media = report?.files?.filter(file => file.visible) ?? [];
      const enabled = report?.playbackEnabled && target && !previewDraft && !panelPlaying && !saving;
      return `<div class="card"><div class="card-head"><h3>${L.html("Scenes & playlists")}</h3></div><div class="card-body stack">
        ${panelPlayMessage ? `<p role="status">${escape(L.message(panelPlayMessage))}</p>` : ''}
        ${target ? `<p>${escape(target.model)} · ${escape(target.ip)}</p>` : `<p>${L.html("Verify a saved controller in PixLites before choosing media.")}</p>`}
        ${report && !report.playbackEnabled ? `<p>${L.html("Live playback is disabled on this build.")}</p>` : ''}
        ${enabled && media.length ? `<label>${L.html("Scene or playlist")}<select id="panel-live-file">
          ${media.map(file => option(file.name, `${friendlyMedia(file.name)} · ${file.name.endsWith('.scn') ? L.text("Scene") : L.text("Playlist")}`, '')).join('')}
          </select></label><label>${L.html("Repeat")}<select id="panel-live-repeat"><option value="once">${L.html("Play once")}</option><option value="loop">${L.html("Loop")}</option></select></label>
          <button data-action="panel-prepare-play" data-id="file" class="primary">${L.html("Review playback")}</button>` : ''}
        ${enabled ? `<div class="row"><button data-action="panel-prepare-play" data-id="blank">${L.html("Blank outputs")}</button>
          <button data-action="panel-prepare-play" data-id="live">${L.html("Return to Live")}</button></div>` : ''}
        <button data-action="section" data-id="devices">PixLites</button></div></div>
        <div class="card"><div class="card-head"><h3>${L.html("Output intensity")}</h3></div><div class="card-body" data-installed-intensity="web"></div></div>
        <div class="card"><div class="card-head"><h3>${L.html('Colour & Live')}</h3></div><div class="card-body" data-installed-colour="web"></div></div>`;
    }
    const c = config();
    if (!c.targets.length) return noControllers();
    if (!M.members(c, panelTarget).length) panelTarget = c.targets[0].id;
    normalizeOutput(c);
    return `<div class="card"><div class="card-head"><h3>${L.html("Selected targets")}</h3></div><div class="card-body stack"><label>${L.text("Target")}<select data-control-target>${targetOptions(c, panelTarget)}</select></label><div data-mode-readback>${modeReadback(c)}</div>${previewDraft ? `<p class="field-help">${L.html("Output actions are disabled in Draft preview.")}</p>` : ''}${!operatorTabs(c).length ? `<p class="field-help">${L.html("All output controls are hidden. Restore them in Visibility settings.")}</p>` : ''}</div></div><div class="card" data-operator-card="media"><div class="card-head"><h3>${L.html("Scenes & playlists")}</h3><button data-action="section" data-id="visibility" class="text-button">${L.html("Choose visible media")}</button></div><div class="card-body stack">${mediaControls(c, false)}</div></div><div class="card" data-operator-card="intensity"><div class="card-head"><h3>${L.html("Output intensity")}</h3>${icon('sliders-h')}</div><div class="card-body stack"><label>${L.text("Output")}<select data-intensity-output>${intensityOptions(c)}</select></label><label>${L.html("Requested intensity:")} <span data-intensity-value>${L.percent(selectedLevel)}</span><input data-intensity-level type="range" min="0" max="100" value="${selectedLevel}" aria-label="${L.html("Web lighting intensity")}" ${previewDraft ? 'disabled' : ''}></label><p class="field-help">${intensityReadback(c)}${auxReason(c)}</p><div class="row"><button data-action="intensity-apply" class="primary" ${previewDraft ? 'disabled' : ''}>${L.html("Set override")}</button><button data-action="intensity-release" ${previewDraft ? 'disabled' : ''}>${L.html("Release override")}</button></div><p class="field-help">${L.html("Release restores live-source intensity.")}</p></div></div><div class="card" data-operator-card="colour"><div class="card-head"><h3>${L.html("Colour & Live")}</h3>${icon('sliders-h')}</div><div class="card-body stack">${colourControls("Web")}<div class="callout">${L.html("Selection previews only. Apply starts colour playback. Return to Live restores network input and keeps intensity overrides.")}</div></div></div>`;
  }
  function normalizeOutput(c: Config) {
    if (!M.canSetIntensity(c, panelTarget, output, runtime)) { output = M.canSetIntensity(c, panelTarget, 'pixels', runtime) ? 'pixels' : M.canSetIntensity(c, panelTarget, 'aux', runtime) ? 'aux' : 'pixels'; selectedLevel = runtime[M.members(c, panelTarget)[0]][output]; }
  }
  function intensityOptions(c: Config) {
    return (M.commandVisible(c, 'pixels') ? option('pixels', L.text("Pixels"), output) : '') + (M.canSetIntensity(c, panelTarget, 'aux', runtime) ? option('aux', 'Aux 1', output) : '');
  }
  function auxReason(c: Config) {
    const excluded = M.members(c, panelTarget).filter(id => runtime[id].auxMode !== 'DMX512Out');
    return excluded.length ? ' '+L.html('Aux 1 unavailable: {0}.',excluded.map(id=>L.html(runtime[id].auxMode==='DMX512In'?'{0} is an input':runtime[id].auxMode==='Off'?'{0} is disabled':'{0}: Aux 1 mode unavailable',escape(c.targets.find((t)=>t.id===id)!.name))).join(', ')) : '';
  }
  function intensityReadback(c: Config) {
    if (!M.canSetIntensity(c, panelTarget, output, runtime)) return L.text("No visible intensity output is available.");
    return M.members(c, panelTarget).map(id => `${escape(c.targets.find((t) => t.id === id)!.name)}: ${runtime[id][output]}% (${runtime[id][(output + 'Override') as 'pixelsOverride' | 'auxOverride'] ? L.text('override') : L.text("live priority")})`).join(' · ');
  }
  function panelIntensitySummary(c: Config) {
    if (!connected(c,panelTarget)) return L.text('Target disconnected. Last known intensity is unverified.');
    if (!M.canSetIntensity(c,panelTarget,output,runtime)) return L.text('No visible intensity output is available.');
    const ids=M.members(c,panelTarget),values=ids.map(id=>runtime[id][output]);
    const equal=values.every(value=>value===values[0]);
    const flags=ids.map(id=>runtime[id][(output+'Override') as 'pixelsOverride'|'auxOverride']);
    const samePriority=flags.every(flag=>flag===flags[0]);
    const priority=samePriority?L.text(flags[0]?'Override active':'Live priority'):L.text('Mixed priorities');
    if (!equal&&!samePriority) return L.text('Mixed levels and priorities');
    return equal&&values[0]===selectedLevel?priority:L.text('Readback {0} · {1}',equal?L.percent(values[0]):L.text('Mixed'),priority);
  }
  function panelTargetControl(c: Config) {
    if (c.targets.length === 1) return `<div class="p-target-name" aria-label="${L.html("Selected controller")}">${escape(c.targets[0].name)}</div>`;
    return `<div class="p-target-picker"><select id="panel-target" aria-label="${L.html("Control targets")}"><optgroup label="${L.html("Controllers")}">${c.targets.map(t => option(t.id,t.name,panelTarget)).join('')}</optgroup>${c.groups.length ? `<optgroup label="${L.html("Saved selections")}">${c.groups.map(g => option('group:' + g.id,g.name,panelTarget)).join('')}</optgroup>` : ''}</select></div>`;
  }
  function panelAreas(c: Config) {
    const item = (id: string, name: string, group: boolean) => {
      const ids = M.members(c, id), online = ids.filter(member => M.connectionState(runtime[member], performance.now()) === 'Online').length;
      return `<button data-action="panel-area-select" data-id="${escape(id)}" class="p-area-choice" aria-pressed="${panelTarget === id}" ${!ids.length ? 'disabled' : ''}>${icon(group ? 'th-large' : 'server')}<span><strong>${escape(name)}</strong><small>${online}/${ids.length} ${L.html('online')}</small></span><span class="p-area-mark" aria-hidden="true">${panelTarget === id ? '✓' : icon('arrow-right')}</span></button>`;
    };
    return `<div class="p-body p-area-browser"><p class="p-faint">${L.html("Choose an area or controller.")}</p><div class="p-area-list" data-scroll-list="controllers">${c.groups.length ? `<h4>${L.html('Groups')}</h4>${c.groups.map(g => item('group:' + g.id,g.name,true)).join('')}` : ''}<h4>${L.html('Controllers')}</h4>${c.targets.map(t => item(t.id,t.name,false)).join('')}</div></div>`;
  }
  function panelArea(c: Config) {
    const ids = M.members(c,panelTarget);
    return `<div class="p-body p-area-overview"><div class="p-area-summary ${targetName(c,panelTarget).length > 24 ? 'p-area-long' : ''}"><small>${L.html('Selected area')}</small><strong>${escape(targetName(c,panelTarget))}</strong><p>${ids.map(id => escape(c.targets.find(t => t.id === id)!.name)).join(' · ')}</p></div><button data-action="panel-browse" data-id="area" class="p-area-shortcut" ${!M.commandVisible(c,'scene')&&!M.commandVisible(c,'playlist') ? `disabled title="${L.html('All output controls are hidden.')}"` : ''}>${icon('play')}<span>${L.html('Scenes & playlists')}</span>${icon('arrow-right')}</button><button data-action="panel-levels" class="p-area-shortcut" ${!operatorTabs(c,true).some(t => t[0] === 'intensity') ? `disabled title="${L.html('No visible intensity output is available.')}"` : ''}>${icon('sliders-h')}<span>${L.html('Adjust intensity')}</span>${icon('arrow-right')}</button><button data-action="panel-areas" data-id="area" class="p-area-change">${L.html('Areas & groups')}</button></div>`;
  }
  function panelPager(action: string, page: number, count: number) {
    return count > 1 ? `<div class="p-pager"><button data-action="${action}" data-id="-1" aria-label="${L.html("Previous page")}" ${page === 0 ? 'disabled' : ''}>${L.text("Previous")}</button><span>${page + 1} / ${count}</span><button data-action="${action}" data-id="1" aria-label="${L.html("Next page")}" ${page + 1 === count ? 'disabled' : ''}>${L.text("Next")}</button></div>` : '';
  }
  function panelTextPages(text: string, maxLines = 7) {
    const ctx = document.createElement('canvas').getContext('2d')!; ctx.font = '16px ' + getComputedStyle($<HTMLElement>('#panel-screen')!).fontFamily;
    const lines: string[] = [];
    for (const paragraph of String(text).split('\n')) {
      let line = '';
      for (const word of paragraph.split(/( +)/)) {
        if (ctx.measureText(line + word).width <= 408) { line += word; continue; }
        if (line.trim()) { lines.push(line.trimEnd()); line = ''; }
        for (const char of word.trimStart()) {
          if (ctx.measureText(line + char).width > 408) { lines.push(line); line = ''; }
          line += char;
        }
      }
      lines.push(line.trimEnd());
    }
    return Array.from({length: Math.max(1, Math.ceil(lines.length / maxLines))}, (_,i) => lines.slice(i * maxLines,(i + 1) * maxLines).join('\n'));
  }
  function mediaControls(c: Config, panel: boolean) {
    const availability=M.mediaAvailability(c,panelTarget,runtime), blocked=!availability.ready, compact=panel&&panelTab==='scenes';
    if(!M.commandVisible(c,mediaType)){mediaType=M.commandVisible(c,'scene')?'scene':'playlist';mediaFile='';}
    if(blocked||!M.sharedMedia(c,panelTarget,mediaType,runtime).includes(mediaFile))mediaFile='';
    const list=(type: MediaType)=>`<section class="media-catalogue ${blocked?'media-disabled':''}" aria-label="${type==='scene'?L.text("Scenes"):L.text("Playlists")}"><h4>${type==='scene'?L.text("Scenes"):L.text("Playlists")}</h4><div class="media-items" data-scroll-list="media">${M.sharedMedia(c,panelTarget,type,runtime).map(file=>`<button data-action="media-select" data-type="${type}" data-file="${escape(file)}" aria-pressed="${mediaType===type&&mediaFile===file}" ${blocked?'disabled':''}>${icon(type==='scene'?'play':'list')}<span>${escape(friendlyMedia(file))}</span></button>`).join('')||`<p>${L.html("No available items")}</p>`}</div></section>`;
    const tabs=(['scene','playlist'] as const).filter(t=>M.commandVisible(c,t));
    const compactTarget=c.targets.length===1?`<div class="p-target-name">${escape(targetName(c,panelTarget))}</div>`:`<button class="p-media-target" data-action="panel-areas" data-id="scenes" aria-label="${L.html("Control targets")}: ${escape(targetName(c,panelTarget))}"><span>${escape(targetName(c,panelTarget))}</span>${icon('chevron-right','turn-down')}</button>`;
    const toolbar=`<div class="p-media-toolbar">${compactTarget}<button class="p-media-options" data-action="media-options" aria-label="${L.html("Repeat")}: ${L.html(mediaRepeat==='once'?'Play once':'Loop')}" ${blocked?'disabled':''}>${icon('sliders-h')}<span>${L.html(mediaRepeat==='once'?'Play once':'Loop')}</span></button></div>`;
    const tabButtons=`<div class="p-actions media-tabs">${tabs.map(t=>`<button data-action="media-type" data-id="${t}" aria-pressed="${mediaType===t}" ${blocked?'disabled':''}>${t==='scene'?L.text("Scenes"):L.text("Playlists")}</button>`).join('')}</div>`;
    const selection=compact?`${toolbar}${tabButtons}${list(mediaType)}`:panel?`<div class="p-two">${panelTargetControl(c)}<select data-media-repeat aria-label="${L.text("Repeat")}" ${blocked?'disabled':''}>${option('loop',L.text("Loop"),mediaRepeat)}${option('once',L.text("Play once"),mediaRepeat)}</select></div><div class="p-actions media-tabs">${tabs.map(t=>`<button data-action="media-type" data-id="${t}" aria-pressed="${mediaType===t}" ${blocked?'disabled':''}>${t==='scene'?L.text("Scenes"):L.text("Playlists")}</button>`).join('')}</div>${list(mediaType)}`:`<div class="media-columns">${tabs.map(list).join('')}</div><label>${L.text("Repeat")}<select data-media-repeat ${blocked?'disabled':''}>${option('loop',L.text("Loop"),mediaRepeat)}${option('once',L.text("Play once"),mediaRepeat)}</select></label>`;
    const ids=M.members(c,panelTarget),working=ids.some(id=>busy.has(id));
    let note=blocked?storageError(c,availability):!connected(c,panelTarget)?L.text("Connection unavailable. Cached media retained."):mediaFile?L.text("Selected: {0}. Press Play to start.", friendlyMedia(mediaFile)):L.text("Select an item, then Play. Selection alone changes no output.");
    if(compact&&!blocked&&connected(c,panelTarget)) note='';
    if(compact&&!blocked&&connected(c,panelTarget)&&mediaFile&&lastResult?.label==='Play '+friendlyMedia(mediaFile)&&lastResult.results.length===ids.length&&ids.every(id=>lastResult!.results.some(result=>result.id===id))) note=L.text('Last action: {0}',L.message(lastResult.status));
    if(mediaNoticeText!==note){mediaNoticeText=note;mediaNoticePage=0;}
    const pages=panel?panelTextPages(note,2):[note];mediaNoticePage=Math.min(mediaNoticePage,pages.length-1);
    return `${selection}<button data-action="media-play" class="${panel?'p-primary':'primary'}" aria-busy="${working}" ${previewDraft||blocked||!mediaFile||working||!connected(c,panelTarget)?'disabled':''}>${L.html(mediaType==='scene'?'Play scene':'Play playlist')}</button><div class="p-media-notice ${compact&&!note?'is-empty':''}"><p class="${blocked?'media-error':panel?'p-faint':'field-help'}" role="${blocked?'alert':'status'}">${escape(pages[panel?mediaNoticePage:0])}</p>${panel?panelPager('media-notice-page',mediaNoticePage,pages.length):''}</div>`;
  }
  function storageError(c: Config, availability: {missing: string[]; unknown: string[]}) {
    const names = (ids: string[]) => ids.map(id => c.targets.find(t => t.id === id)?.name || id).join(', ');
    return [availability.missing.length ? L.text("No microSD card inserted: {0}.", names(availability.missing)) : '', availability.unknown.length ? L.text("microSD status unavailable: {0}.", names(availability.unknown)) : '', L.text("Scenes and playlists unavailable.")].filter(Boolean).join(' ');
  }
  function monitoringBody(id: string) {
    const r = runtime[id];
    return monitoringReadings(M.monitor(id, r.telemetry, r.online));
  }
  function monitoringReadings(view: Monitoring, knownFuses = true) {
    const value = (n: number|null, unit: string) => n === null ? L.text("Unavailable") : `${L.number(n,1)} ${unit}`;
    if (!view.available) return `<div class="monitor-unavailable" role="status">${escape(L.message(view.reason))}<small>${view.supported ? L.text("No healthy status is inferred from missing data.") : L.text("Colour, Live and intensity controls remain available.")}</small></div>`;
    const summaryValue = (n: number|null, unit: string, attr = '') => `<strong${n === null ? " class=\"reading-unavailable\"" : ''}${attr}>${value(n,unit)}</strong>`;
    const sameVoltage = view.banks.length > 0 && view.banks.every(v => v !== null && v === view.banks[0]);
    const bankReadings = sameVoltage ? [{bank:'all',volts:view.banks[0]}] : view.banks.length ? view.banks.map((volts,i) => ({bank:i + 1,volts})) : [{bank:'all',volts:null}];
    const voltage = bankReadings.map(b => `<div class="power-voltage"><small>${b.bank === 'all' ? L.text("Bank voltage") : L.text('B{0} voltage',b.bank)}</small>${summaryValue(b.volts,'V',` data-bank-voltage="${b.bank}"`)}</div>`).join('');
    const summaryColumns = 2 + bankReadings.length;
      const perPage = view.ports.length <= 4 ? 4 : 3, count = Math.ceil(view.ports.length / perPage); powerPage = Math.min(powerPage, Math.max(0,count - 1));
      const current = (p: MonitorPort) => {
        const load = (p.amps)! >= 6.3 ? 'high' : (p.amps)! >= 4.9 ? 'medium' : 'low';
        return `<div class="p-load-reading"><span>${value(p.amps,'A')}</span>${p.amps === null ? `<span class="p-load-missing" aria-hidden="true"></span>` : `<meter class="p-load-meter ${p.severity}${p.amps > 7 ? ' over-scale' : ''}" data-load="${load}" min="0" max="7" value="${Math.min(p.amps,7)}" aria-label="${L.html("Port {0} current, 0 to 7 amperes",p.port)}" aria-valuetext="${L.html("{0} A{1}, {2} load", L.number(p.amps,1), p.amps > 7 ? L.text(", above display scale") : '', L.text(load))}">${value(p.amps,'A')}</meter>`}</div>`;
      };
      return `<div class="p-power-summary power-summary" style="--summary-columns:${summaryColumns}"><div><small>${L.html("Output current")}</small>${summaryValue(view.amps,'A')}</div><div><small>${L.html("Output power")}</small>${summaryValue(view.watts,'W')}</div>${voltage}</div><div class="p-power-state">${view.faults ? L.text("{0} output fault(s)", view.faults) : L.text(knownFuses ? "No fuse faults" : "Fuse status unavailable")}</div><table class="power-table ${count === 1 ? 'p-power-all' : ''}"><thead><tr><th>${L.text("Port")}</th><th>${L.html("Fuse / output")}</th><th>${L.html("Current (0 to 7 A)")}</th></tr></thead><tbody>${view.ports.slice(powerPage * perPage,powerPage * perPage + perPage).map(p => `<tr><td>${p.port}</td><td><span class="fuse-state ${p.severity}">${escape(L.message(p.state))}</span></td><td>${current(p)}</td></tr>`).join('')}</tbody></table>${panelPager('power-page',powerPage,count)}`;
    }
  function cueColour(target: string,c=saved) { const l=M.colourLayout(c,target,runtime);return {hex:'#F15A2C',whites:[0,0],type:l.type||'RGB',kind:l.kind||'RGB'}; }
  function renderLanguageMenu() {
    let menu=document.querySelector<HTMLElement>('#language-menu')!;
    if(!menu){menu=document.createElement('details');menu.id='language-menu';menu.className='language-menu';document.querySelector<HTMLElement>('.app-header')!.append(menu);}
    const open=(menu as HTMLDetailsElement).open, language=(L.languages.find(l=>l.code===L.current()))!;
    menu.innerHTML=`<summary aria-label="${L.html('Language')}">${L.flag(language.code)}<span lang="${language.code}">${language.name}</span></summary><div role="radiogroup" aria-label="${L.html('Interface language')}">${L.choices('header',languageBusy)}</div>`;(menu as HTMLDetailsElement).open=open;
  }
  async function changeLanguage(code: string, source: string) {
    if(!L.valid(code)||boot.active||languageBusy)return;
    const panel=source==='panel';
    if(panel&&(locked||asleep||previewDraft||panelModal?.type!=='admin'||panelModal.view!=='language'||!requireAdmin()))return;
    const shared=adminActive(), epoch=adminEpoch, revision=saved.revision, generation=++languageEpoch;
    languageBusy=true;cancelProtected();render();
    try {
      const values=await L.load(code);
      if(generation!==languageEpoch)return;
      if(shared&&(!adminActive()||epoch!==adminEpoch||revision!==saved.revision)||panel&&(locked||asleep||panelModal?.type!=='admin'||panelModal.view!=='language'))return;
      const writable=shared&&!externalProfile&&!saving&&!candidate&&!firmwareBusy();
      if(panel&&!writable)return;
      let storageFailed=false;
      if(__PANEL_PROFILE__){
        saved.display.language=code;draft.display.language=code;
        try{localStorage.setItem('advatek-panel-language',code);}catch{storageFailed=true;}
      }else if(writable){const changed=M.displaySettings(saved.display).language!==code;saved.display.language=code;draft.display.language=code;if(changed){saved.revision++;draft.revision=saved.revision;persist();}}
      L.activate(code,values);
      if(storageFailed)toast('Browser storage is unavailable. This session still works.');
      if(!__PANEL_PROFILE__&&shared&&!writable)toast('Language changed for this view. Finish the pending operation before saving the shared language.');
      document.querySelector<HTMLDetailsElement>('#language-menu')!.open=false;
    } catch {toast('Language could not be loaded. Try again.');}
    finally {if(generation===languageEpoch){languageBusy=false;render();document.querySelector<HTMLElement>(source==='header'?'#language-menu summary':`[data-language="${L.current()}"][data-language-source="panel"]`)?.focus();}}
  }
  async function syncLanguage() {
    const code=M.displaySettings(saved.display).language, epoch=++languageEpoch;
    try{const values=await L.load(code);if(epoch===languageEpoch)L.activate(code,values);}catch{toast('Language could not be loaded. Try again.');}
    finally{if(epoch===languageEpoch){languageBusy=false;render();}}
  }
  function localCueOverlay() {
    const m=(panelModal)!, q=(m.cue)!, c=saved;
    const back=`<button data-action="local-home">${L.text("Back")}</button>`;
    if(m.view==='language')return `<div class="p-modal p-language"><h3>${L.html('Language')}</h3><div class="language-list" data-scroll-list="languages" role="radiogroup" aria-label="${L.html('Interface language')}">${L.choices('panel',languageBusy)}</div>${back}</div>`;
    if(m.view==='home')return `<div class="p-modal p-local-cue"><h3>${L.html("Admin settings")}</h3><p>${L.html("Cue changes are saved without running them.")}</p><button data-action="local-cues" ${!c.targets.length?'disabled':''}>${L.html("Configure cues")}</button><button data-action="panel-network">${L.html("Network settings")}</button><button data-action="local-language">${L.html("Language")}</button><button data-action="local-maintenance">${L.html("Backups & reset")}</button><button data-action="panel-net-close">${L.html("Done / sign out")}</button></div>`;
    if(m.view==='maintenance')return `<div class="p-modal p-local-cue p-maintenance"><h3>${L.html("Backups & reset")}</h3><p>${L.html("Before resetting, open Backup in the web interface and choose Export configuration.")}</p><p class="p-faint">${L.html("Passcodes are not included in backups.")}</p>${m.error?`<p class="p-reset-error" role="alert">${escape(L.message(m.error))}</p>`:''}<button data-action="local-reset-review" ${!panelResetReady()?'disabled':''}>${L.html("Factory reset panel")}</button>${back}</div>`;
    if(m.view==='reset')return `<div class="p-modal p-local-cue p-local-reset"><h3>${L.html("Factory reset this mock?")}</h3><p>${L.html("Erase this panel's settings, network setup and access codes. PixLites and their files are unchanged.")}</p><p class="p-faint">${L.html("Before resetting, open Backup in the web interface and choose Export configuration.")}</p><label class="p-reset-ack"><input type="checkbox" data-reset-ack ${m.value==='acknowledged'?'checked':''}><span>${L.html("I understand that this panel's settings will be erased.")}</span></label><small>${L.html("Confirm within 30 seconds.")}</small><div class="p-actions"><button data-action="local-maintenance">${L.html("Cancel")}</button><button data-action="panel-reset-confirm" class="p-primary p-reset-confirm" ${!panelResetReady()||m.value!=='acknowledged'||!pendingPanelReset||performance.now()>=pendingPanelReset.expires?'disabled':''}>${L.html("Factory reset")}</button></div></div>`;
    if(m.view==='cues')return `<div class="p-modal p-local-cue"><h3>${L.html("Configure cues")}</h3><div class="local-cue-list" data-scroll-list="cues">${c.pages.map(p=>`<h4>${escape(p.name)}</h4>${p.cues.map(q=>`<button data-action="local-edit" data-id="${q.id}" data-page="${p.id}">${escape(q.label)}</button>`).join('')}<button data-action="local-add" data-page="${p.id}" ${p.cues.length>=6?'disabled':''}>${L.text("+ Add cue")}</button>`).join('')}</div>${back}</div>`;
    const actions=`<div class="p-actions"><button data-action="local-back">${L.text("Back")}</button><button class="p-primary" data-action="local-save">${L.html("Save cue")}</button></div>`;
    if(m.view==='edit')return `<div class="p-modal p-local-cue"><h3>${L.html("Edit cue")}</h3><label>${L.text("Label")}<input data-local-label maxlength="24" value="${escape(q.label)}"></label><label>${L.text("Action")}<select data-local-field="action">${[['scene',L.text("Scene")],['playlist',L.text("Playlist")],['colour',L.text("Colour")],['live',L.text("Return to Live")],['blank',L.text("Blank outputs")]].map(([v,n])=>option(v,n,q.action)).join('')}</select></label><label>${L.text("Target")}<select data-local-field="target">${targetOptions(c,q.target)}</select></label><div class="p-actions"><button data-action="local-cues">${L.text("Cancel")}</button><button data-action="local-next" class="p-primary">${L.text("Next")}</button></div></div>`;
    if(q.action==='colour')return `<div class="p-modal p-local-cue p-local-colour"><h3>${L.html("Cue colour")}</h3>${colourControls("Panel",true)}</div>`;
    const ids=M.members(c,q.target), id=ids[m.member||0], files=M.catalogueFiles(id,q.action as MediaType,runtime);
    return `<div class="p-modal p-local-cue"><h3>${q.action==='scene'?L.text("Choose scene"):q.action==='playlist'?L.text("Choose playlist"):L.text("Save cue")}</h3>${['scene','playlist'].includes(q.action)?`<select data-local-member aria-label="${L.html("Controller media binding")}">${ids.map((id,i)=>option(String(i),c.targets.find(t=>t.id===id)!.name,String(m.member||0))).join('')}</select><div class="media-items" data-scroll-list="media">${files.map(file=>`<button data-action="local-file" data-file="${escape(file)}" data-id="${id}" aria-pressed="${q.bindings[id]===file}">${escape(friendlyMedia(file))}</button>`).join('')||`<p>${L.html("No media available")}</p>`}</div>`:`<p>${L.html("Saving this cue does not run it.")}</p>`}${m.error?`<p class="p-net-error has-error">${escape(L.message(m.error))}</p>`:''}${actions}</div>`;
  }
  async function localCueAction(action: string,id: string,button: HTMLButtonElement) {
    if(locked||asleep||previewDraft||!requireAdmin()||panelModal?.type!=='admin')return;
    const m=panelModal;
    if(action==='local-home'){cancelProtected();m.view='home';m.error='';}
    if(action==='local-maintenance'){cancelProtected();m.view='maintenance';m.error='';m.value='';}
    if(action==='local-reset-review'){
      if(m.view!=='maintenance'||!panelResetReady())return;
      cancelProtected();pendingPanelReset={epoch:adminEpoch,revision:saved.revision,expires:performance.now()+30000};
      m.view='reset';m.value='';m.error='';
    }
    if(action==='local-language')m.view='language';
    if(action==='local-cues')m.view='cues';
    if(action==='local-edit'||action==='local-add') {
      const p=saved.pages.find(p=>p.id===(button.dataset as PanelDataset).page);if(!p)return;m.page=p.id;m.member=0;
      m.cue=action==='local-edit'?M.clone(p.cues.find(q=>q.id===id)):{id:'cue-'+Date.now(),label:'New cue',action:'scene',target:saved.targets[0].id,bindings:{},repeat:'loop',icon:'play',accent:'#F15A2C',accentMode:'theme',confirmation:M.confirmationSettings()};m.view='edit';
    }
    if(action==='local-back')m.view='edit';
    if(action==='local-next') {m.view='values';m.error='';if((m.cue)!.action==='colour'){(m.cue)!.colour??=cueColour((m.cue)!.target);panelTarget=(m.cue)!.target;selectedColor=(m.cue)!.colour.hex;selectedWhites=(m.cue)!.colour.whites.slice();}}
    if(action==='local-file'){(m.cue)!.bindings[id]=(button.dataset as PanelDataset).file;}
    if(action==='local-save') {
      if(candidate||firmwareBusy()||busy.size)return toast('Finish the pending operation first.');
      const next=M.clone(saved), q=(M.clone(m.cue))!, p=(next.pages.find(p=>p.id===m.page))!;
      if(q.action==='colour'){const l=M.colourLayout(saved,q.target,runtime);if(!l.available)return toast(l.reason);q.colour={hex:selectedColor,whites:selectedWhites.slice(),type:l.type,kind:l.kind};}
      const index=p.cues.findIndex(old=>old.id===q.id);if(index<0)p.cues.push(q);else p.cues[index]=q;
      const errors=M.validateConfig(next);if(errors.length){m.error=errors[0];renderPanel();return toast(errors[0]);}
      next.revision++;saved=next;draft=M.clone(saved);persist();m.view='cues';addLog('Cue saved locally. No output action.');toast('Cue saved.');render();return;
    }
    renderPanel();
  }
  function defaultAdminCode() { return '000000'; }
  const canRevealSetupCode=()=>!saved.targets.length&&!boot.active&&!locked&&!asleep&&(isSimulator||adminActive())&&adminInitial&&!!initialAdminCode;
  function codeNotice() { return canRevealSetupCode()?`<p class="p-admin-code">${L.html("Initial setup code")} <strong>${escape(initialAdminCode)}</strong><small>${L.html("Same code for web and local Admin settings")}</small></p>`:''; }
  const panelResetReady=()=>!boot.active&&!locked&&!asleep&&!previewDraft&&adminActive()&&!saving&&!candidate&&!firmwareBusy()&&!busy.size&&!pendingAction&&!pendingRestart&&!languageBusy;
  function adminForm() {
    const disabled=boot.active||adminBusy||performance.now()<adminCooldown;
    if (__PANEL_PROFILE__) return `${adminError ? `<p class="error-box" role="alert">${escape(adminError)}</p>` : ''}${adminActive()
      ? `<p>${L.html("Web access and on-device Admin settings use separate codes.")}</p><p>${L.html('Cue profile saves reach the physical panel.')}</p>${isSimulator?`<button data-action="admin-logout">${L.html("Sign out")}</button>`:''}<details><summary>${L.html("Change web access code")}</summary><label>${L.html("New code")}<input id="admin-new" type="password" inputmode="numeric" maxlength="8" autocomplete="new-password" ${disabled?'disabled':''}></label><label>${L.html("Confirm code")}<input id="admin-confirm" type="password" inputmode="numeric" maxlength="8" autocomplete="new-password" ${disabled?'disabled':''}></label><button data-action="admin-change" ${disabled?'disabled':''}>${L.html("Change passcode")}</button></details>`
      : `<label>${L.html("Web access code")}<input id="admin-login" type="password" inputmode="text" maxlength="12" autocomplete="current-password" autocapitalize="characters" ${disabled?'disabled':''}></label><button data-action="admin-login" class="primary" ${disabled?'disabled':''}>${adminBusy?L.text('Checking...'):L.text("Sign in")}</button><p>${L.html('For first-time access, tap Web access code on the physical panel.')}</p>`}`;
    return `${adminError?`<p class="error-box" role="alert">${escape(L.message(adminError))}</p>`:''}${adminActive()?`<p>${L.html("Web and local Admin settings use the same code.")}</p>${isSimulator?`<button data-action="admin-logout">${L.html("Sign out")}</button>`:''}<details><summary>${L.html("Change admin passcode")}</summary><label>${L.html("New code")}<input id="admin-new" type="password" inputmode="numeric" maxlength="8" autocomplete="new-password"></label><label>${L.html("Confirm code")}<input id="admin-confirm" type="password" inputmode="numeric" maxlength="8" autocomplete="new-password"></label><button data-action="admin-change">${L.html("Change passcode")}</button></details>`:`<label>${L.html("Admin passcode")}<input id="admin-login" type="password" inputmode="numeric" maxlength="8" autocomplete="current-password" ${disabled?'disabled':''}></label><button data-action="admin-login" class="primary" ${disabled?'disabled':''}>${adminBusy?L.text('Checking...'):L.text("Sign in")}</button><p>${L.html("Find the initial code on the unlocked setup screen or under More > Configure in browser.")}</p>${performance.now()<adminCooldown?`<p>${L.html("Wait 30 seconds before trying again.")}</p>`:''}`}`;
  }
  function renderWebAccess() {
    const signout=$<HTMLButtonElement>('#web-signout');if(signout)signout.hidden=isSimulator||!adminActive();
    const denied=!isSimulator&&!adminActive();(document.body.dataset as PanelDataset).authorized=String(!denied);
    let gate=$<HTMLElement>('#web-access')!;if(!gate){gate=document.createElement('section');gate.id='web-access';document.querySelector<HTMLElement>('header')!.after(gate);}
    gate.hidden=!denied;gate.innerHTML=denied?`<div class="card"><div class="card-body stack"><img class="sign-in-logo" data-sign-in-logo src="${escape(logoURL || (theme==='dark'?logoWhite:logoStandard))}" alt="${L.html(logoURL?'Custom logo':'Advatek')}"><span class="eyebrow">${L.html("ADVATEK TOUCH PANEL")}</span><h1>${L.html("Administrator sign-in")}</h1><p>${L.html(__PANEL_PROFILE__ ? "Web access and on-device Admin settings use separate codes." : "Use the same admin code as the local panel.")}</p>${adminForm()}</div></div>`:'';
  }

  const logoChanged=()=>logoDraft.length!==logoRecord.length||logoDraft.subarray(8).some((byte,i)=>byte!==logoRecord[i+8]);
  function acceptLogo(record: Uint8Array) {
    decodeLogo(record); logoRecord=record;logoDraft=record;logoURL=logoImage(record);logoDraftURL=logoURL;logoKnown=true;logoError='';
  }
  async function loadLogo() {
    if(logoBusy)return;
    const epoch=++logoEpoch;logoBusy=true;
    try {
      if(__PANEL_PROFILE__) {
        const record=await panelLogo(new AbortController().signal);
        if(epoch===logoEpoch)acceptLogo(record);
      } else {
        const text=localStorage.getItem(LOGO_STORAGE);
        if(text&&(text.length>21848||!/^[A-Za-z0-9+/]+={0,2}$/.test(text)))throw Error('Invalid logo data.');
        acceptLogo(text?Uint8Array.from(atob(text),c=>c.charCodeAt(0)):encodeLogo(0,0,new Uint8ClampedArray()));
      }
    } catch(error) {if(epoch===logoEpoch){logoKnown=false;logoError=(error as Error).message;}}
    finally {if(epoch===logoEpoch){
      logoBusy=false;
      const image=$<HTMLImageElement>('[data-sign-in-logo]');
      if(!isSimulator&&!adminActive()&&image){image.src=logoURL||(theme==='dark'?logoWhite:logoStandard);image.alt=L.text(logoURL?'Custom logo':'Advatek');}
      else render();
    }}
  }
  async function chooseLogo(file: File) {
    if(!requireAdmin()||logoBusy||saving||!logoKnown)return;
    const epoch=++logoEpoch,access=adminEpoch;logoError='';logoBusy=true;render();
    try {
      const record=await importLogo(file);
      if(epoch!==logoEpoch||access!==adminEpoch||!requireAdmin())return;
      logoDraft=record;logoDraftURL=logoImage(record);render();
    } catch(error) {if(epoch===logoEpoch)logoError=(error as Error).message;}
    finally {if(epoch===logoEpoch){logoBusy=false;render();}}
  }
  async function saveLogo() {
    if(!requireAdmin()||saving||logoBusy||!logoKnown||!logoChanged()||candidate||firmwareBusy())return;
    const access=adminEpoch,record=logoDraft.slice(),view=new DataView(record.buffer);
    view.setUint32(4,decodeLogo(logoRecord).revision,true);
    saving=logoBusy=true;logoError='';render();
    try {
      if(__PANEL_PROFILE__) {
        if(!panelProfileSession)throw Error('Sign in to change the logo.');
        const result=await panelLogo(new AbortController().signal,{code:panelProfileSession.code,revision:panelProfileSession.profile.revision,record});
        acceptLogo(result);
      } else {
        const old=localStorage.getItem(LOGO_STORAGE);
        const actual=old?decodeLogo(Uint8Array.from(atob(old),c=>c.charCodeAt(0))).revision:0;
        if(actual!==view.getUint32(4,true)||actual===0xffffffff)throw Error('Logo save unconfirmed. Reload before trying again.');
        view.setUint32(4,actual+1,true);
        localStorage.setItem(LOGO_STORAGE,btoa(String.fromCharCode(...record)));acceptLogo(record);
      }
      if(access===adminEpoch)toast('Logo saved.');
    } catch(error) {if(error instanceof PanelEthernetAccessError)endAdmin(error.message);logoKnown=false;logoError=(error as Error).message;}
    finally {saving=logoBusy=false;render();}
  }
  function logoCard() {
    const disabled=logoBusy||saving||!logoKnown;
    return `<div class="card"><div class="card-head"><h3>${L.html('Custom logo')}</h3></div><div class="card-body stack">
      <p>${L.html('Shown above web sign-in and on the touchscreen Cues header only.')}</p>
      <p class="field-help">${L.html('Static PNG or WebP, up to 240 × 64 pixels and 32 KiB. Transparent background recommended. Processed limit: 16 KiB.')}</p>
      <div class="custom-logo-preview"><img src="${escape(logoDraftURL || (theme==='dark'?logoWhite:logoStandard))}" alt="${L.html('Custom logo')}"><div class="custom-logo-cue"><img src="${escape(logoDraftURL||logoWhite)}" alt="${L.html('Cues')}"></div></div>
      ${logoError?`<p class="error-box" role="alert">${escape(L.message(logoError))}</p>`:''}
      <div class="row custom-logo-actions"><button data-action="logo-upload" ${disabled?'disabled':''}>${L.html('Upload logo')}</button><button data-action="logo-remove" ${disabled?'disabled':''}>${L.html('Restore Advatek logo')}</button><button data-action="logo-read" ${logoBusy||saving?'disabled':''}>${L.html('Reload logo')}</button><button class="primary" data-action="logo-save" ${disabled||!logoChanged()?'disabled':''}>${L.html('Save logo')}</button></div>
      <p class="field-help">${L.html('Logo changes save separately. Reload discards the logo preview. Keep your original image; configuration backups exclude it.')}</p>
    </div></div>`;
  }
  function acceptScreensaver(value: Screensaver | null) {
    screensaver = value;
    screensaverURL = screensaverImage(value?.pixels ?? null);
    screensaverDraftURL = screensaverURL;
    screensaverDraft = {mode: value?.mode ?? 0, pixels: null, remove: false};
  }
  async function loadScreensaver(commit = false) {
    if (!__PANEL_PROFILE__ || !panelProfileSession?.screensaverAvailable || screensaverBusy || saving || candidate ||
        firmwareBusy() || (commit && !screensaver) || !requireAdmin()) return;
    const request = new AbortController(), code = panelProfileSession.code;
    const update = commit && screensaver ? {...screensaverDraft, revision: screensaver.revision} : undefined;
    screensaverRequest = request;
    screensaverBusy = true;
    screensaverError = '';
    if (commit) saving = true;
    render();
    try {
      const value = await requestScreensaver(code, request.signal, update);
      if (screensaverRequest === request && adminActive()) acceptScreensaver(value);
    } catch (error) {
      if (screensaverRequest === request) {
        if (error instanceof PanelEthernetAccessError) endAdmin(error.message);
        else {
          acceptScreensaver(null);
          screensaverError = commit ? screensaverSaveError : screensaverReadError;
        }
      }
    } finally {
      if (commit) saving = false;
      if (screensaverRequest === request) {
        screensaverRequest = null;
        screensaverBusy = false;
      }
      render();
    }
  }
  async function chooseScreensaver(file: File) {
    if (!screensaver || screensaverBusy || !requireAdmin()) return;
    const epoch = adminEpoch;
    screensaverBusy = true;
    screensaverError = '';
    render();
    try {
      const pixels = await importScreensaver(file);
      if (epoch !== adminEpoch || !adminActive()) return;
      screensaverDraftURL = screensaverImage(pixels);
      screensaverDraft = {mode: 2, pixels, remove: false};
    } catch (error) {
      if (epoch === adminEpoch) screensaverError = (error as Error).message;
    } finally {if (epoch === adminEpoch) {screensaverBusy = false; render();}}
  }
  function screensaverCard() {
    if (!__PANEL_PROFILE__ || !panelProfileSession?.screensaverAvailable || !adminActive()) return '';
    if (!screensaver && !screensaverError) return '';
    const disabled = screensaverBusy || saving;
    const hasImage = !!screensaverDraftURL;
    const changed = screensaver && (screensaver.mode !== screensaverDraft.mode || screensaverDraft.pixels || screensaverDraft.remove);
    const preview = screensaverDraft.mode === 0 ? labsScreensaver : screensaverDraft.mode === 2 ? screensaverDraftURL : '';
    return `<div class="card"><div class="card-head"><h3>${L.html('Screensaver')}</h3></div><div class="card-body stack">
      ${screensaver ? `<label>${L.html('Screensaver artwork')}<select data-screensaver-mode ${disabled ? 'disabled' : ''}>
        ${[L.html('Labs default'),L.html('Blank'),L.html('Custom image')].map((name, mode) => `<option value="${mode}" ${mode === screensaverDraft.mode ? 'selected' : ''} ${mode === 2 && !hasImage ? 'disabled' : ''}>${name}</option>`).join('')}
      </select></label><div class="screensaver-sample" data-screensaver-preview>${preview ? `<img src="${escape(preview)}" alt="${L.html('Screensaver preview')}">` : ''}</div>
      <p class="field-help">${L.html('Factory reset keeps the screensaver.')}</p>` : ''}
      ${screensaverError ? `<p class="error-box" role="alert">${escape(L.message(screensaverError))}</p>` : ''}
      <div class="row">
        ${screensaver ? `<button data-action="screensaver-upload" ${disabled ? 'disabled' : ''}>${L.html('Upload image')}</button>
        <button data-action="screensaver-remove" ${disabled || !hasImage ? 'disabled' : ''}>${L.html('Remove image')}</button>` : ''}
        <button data-action="screensaver-reload" ${disabled ? 'disabled' : ''}>${L.html('Reload')}</button>
        ${screensaver ? `<button class="primary" data-action="screensaver-save" ${disabled || !changed ? 'disabled' : ''}>${L.html('Save screensaver')}</button>` : ''}
      </div></div></div>`;
  }
  function networkRemaining() {
    const change = installedNetworkChange;
    return change && change.state !== 'none' ? Math.max(0, change.remainingMs - Math.floor(performance.now() - networkReadAt)) : 0;
  }
  function canKeepInstalledNetwork() {
    const change = installedNetworkChange, status = installedEthernet;
    return !installedNetworkUncertain && change?.state === 'trial' && networkRemaining() > 0 && status?.phase === 'trial' &&
      status.ipv4 === location.hostname && status.activeMode === change.candidate.mode &&
      (change.candidate.mode === 'automatic' || status.ipv4 === change.candidate.ipv4) &&
      change.revision === status.profileRevision;
  }
  function updateNetworkCountdown() {
    if (networkCountdown) clearInterval(networkCountdown);
    networkCountdown = null;
    if (installedNetworkChange?.state !== 'trial') return;
    networkCountdown = setInterval(() => {
      const label = document.querySelector('[data-network-remaining]');
      if (label) label.textContent = L.number(Math.ceil(networkRemaining() / 1000));
      const keep = document.querySelector<HTMLButtonElement>('[data-action="installed-network-keep"]');
      if (keep && networkRemaining() === 0) keep.disabled = true;
    }, 1000);
  }
  function renderInstalledNetworkEditor() {
    const status = installedEthernet, change = installedNetworkChange, fields = installedNetworkDraft;
    if (!status?.editable && !change) return '';
    const active = change && !['none', 'kept', 'restored', 'refused'].includes(change.state);
    const busy = installedNetworkUncertain || !!ethernetRequest || !!active || status?.phase !== 'idle' || firmwareBusy();
    const state = change?.state;
    const notice = state === 'kept' ? L.text("Ethernet settings kept.") : state === 'restored' ? L.text("Previous Ethernet settings restored.") :
      state === 'refused' ? L.text("Ethernet change refused. Read status before trying again.") :
      state === 'trial' ? L.text("Check the address shown on the touchscreen. Reconnect there, sign in and read Ethernet status before choosing Keep.") :
      state === 'recovery' ? L.text("Ethernet recovery needs attention on the panel.") :
      state === 'queued' || state === 'changing' ? L.text("Request submitted. Read Ethernet status for the result.") : '';
    const candidate = change && change.state !== 'none' ? change.candidate : null;
    return `<div class="card"><div class="card-head"><h3>${L.html("Panel Ethernet settings")}</h3></div><div class="card-body stack">
      ${fields && !active ? `<fieldset class="network-fields stack" ${busy ? 'disabled' : ''}><legend class="sr-only">${L.html("Panel Ethernet settings")}</legend>
      <label>${L.html("Address assignment")}<select data-installed-network="mode">
        ${option('automatic', L.text('Automatic (DHCP / AutoIP)'), fields.mode)}${option('static', L.text('Static IPv4'), fields.mode)}</select></label>
      ${fields.mode === 'static' ? `<div class="grid-two">${(['ipv4', 'netmask', 'gateway', 'dns'] as const).map((key, i) =>
        `<label>${L.html(['IP address', 'Subnet mask', 'Gateway', 'DNS server'][i])}<input data-installed-network="${key}" value="${escape(fields[key])}" inputmode="decimal" maxlength="15"></label>`).join('')}</div>` :
        `<p class="field-help">${L.html("DHCP preferred, with AutoIP fallback.")}</p>`}
      <button data-action="installed-network-apply" class="primary">${L.html("Apply network settings")}</button></fieldset>` : ''}
      <p class="field-help">${L.html("Network changes apply separately. Confirm within 120 seconds or the previous settings are restored.")}</p>
      ${notice ? `<p role="status">${notice}</p>` : ''}
      ${active && candidate ? `<div><strong>${L.html("Candidate settings")}</strong><p>${candidate.mode === 'automatic' ? L.text("Automatic (DHCP / AutoIP)") :
        `${escape(candidate.ipv4)}<br>Subnet mask: ${escape(candidate.netmask)}<br>Gateway: ${escape(candidate.gateway || 'None')}<br>DNS: ${escape(candidate.dns || 'None')}`}</p></div>` : ''}
      ${state === 'trial' ? `<p>${L.html('{0} seconds left.', '<span data-network-remaining>'+L.number(Math.ceil(networkRemaining() / 1000))+'</span>')}</p>` : ''}
      ${active && candidate?.mode === 'static' ? `<a href="http://${candidate.ipv4}/" target="_blank" rel="noopener noreferrer">${L.html("Open candidate address")}</a>` : ''}
      ${active && candidate?.mode === 'automatic' ? `<p>${L.html("Use the current address shown on the touchscreen to reconnect.")}</p>` : ''}
      ${state === 'trial' ? `<button data-action="installed-network-keep" class="primary" ${ethernetRequest || !canKeepInstalledNetwork() ? 'disabled' : ''}>${L.html("Keep settings")}</button>` : ''}
      ${state === 'trial' || state === 'recovery' ? `<button data-action="installed-network-restore" ${ethernetRequest || installedNetworkUncertain ? 'disabled' : ''}>${L.html("Roll back")}</button>` : ''}
      ${installedNetworkError ? `<p role="alert">${escape(L.message(installedNetworkError))}</p>` : ''}
      </div></div>`;
  }
  async function changeInstalledNetwork(operation: 'apply' | 'keep' | 'restore') {
    const session = panelProfileSession, change = installedNetworkChange, applyRevision = installedEthernet?.profileRevision;
    if (!session || ethernetRequest || installedNetworkUncertain || !requireAdmin() || firmwareBusy()) return;
    let settings: ReturnType<typeof ethernetDraftSettings> | null = null;
    if (operation === 'apply') {
      if (!installedEthernet?.editable || !applyRevision || installedEthernet.phase !== 'idle' || !installedNetworkDraft ||
          (change && !['none', 'kept', 'restored', 'refused'].includes(change.state))) return;
      try {
        settings = ethernetDraftSettings(installedNetworkDraft);
        if (settings.mode === 'static') {
          const address = settings.ipv4;
          if (session.profile.controllers.some(target => target.ip === address))
            throw new Error('IP address is already assigned to a saved PixLite.');
        }
      } catch (error) { installedNetworkError = (error as Error).message; render(); return; }
    } else if (!change || change.state === 'none' || change.revision !== installedEthernet?.profileRevision ||
      (operation === 'keep' && !canKeepInstalledNetwork())) return;
    const request = new AbortController();
    ethernetRequest = request; installedNetworkError = ''; render();
    try {
      const command = operation === 'apply' && settings && applyRevision ? {operation, revision: applyRevision, settings} :
        change && change.state !== 'none' && operation !== 'apply' ? {operation, revision: change.revision, token: change.token} : null;
      if (!command) return;
      const token = await requestPanelNetwork(session.code, command, request.signal);
      if (ethernetRequest !== request || panelProfileSession !== session) return;
      installedNetworkChange = operation === 'apply' && settings && applyRevision ?
        {state: 'queued', token, revision: applyRevision, remainingMs: 0, candidate: settings} :
        change && change.state !== 'none' ? {...change, state: 'changing'} : null;
      installedEthernet = null;
    } catch (error) {
      if (ethernetRequest === request && error instanceof PanelEthernetAccessError) {
        endAdmin(error.message); render(); return;
      }
      if (ethernetRequest === request) {
        installedNetworkUncertain = true;
        installedNetworkError = 'Network command result unknown. Check the address on the panel and read Ethernet status. Do not repeat Apply.';
      }
    } finally {
      if (ethernetRequest === request) { ethernetRequest = null; updateNetworkCountdown(); render(); }
    }
  }
  function renderInstalledAdar() {
    if (!installedEthernet?.adarControl && !installedAdar) return '';
    const changed = installedAdar?.available && adarDraft && installedAdar.epoch !== adarDraft.epoch;
    const disabled = !!ethernetRequest || adarUncertain || installedNetworkUncertain ||
      !installedAdar?.available || installedEthernet?.phase !== 'idle' || firmwareBusy() || changed;
    return `<div class="card"><div class="card-head"><h3>${L.html("Advatek Assistant discovery")}</h3></div><div class="card-body stack">
      ${adarDraft ? `<fieldset class="stack" ${disabled ? 'disabled' : ''}><legend class="sr-only">${L.html("ADAR compatibility settings")}</legend>
        <label><input type="checkbox" data-installed-adar="enabled" ${adarDraft.enabled ? 'checked' : ''}> ${L.html("Show in Advatek Assistant (A4-S compatibility)")}</label>
        <label>${L.html("Name shown in Assistant")}<input data-installed-adar="name" maxlength="32" value="${escape(adarDraft.name)}"></label>
        <button data-action="installed-adar-save" class="primary">${L.html("Save discovery settings")}</button></fieldset>` : ''}
      <p class="field-help">${L.html("Uses this panel's Ethernet MAC and device name. Enabling this mode permits IP changes from Assistant without a passcode. It does not enable PixLite controller APIs or firmware recovery.")}</p>
      ${changed ? `<p>${L.html("These settings changed elsewhere. Use the saved settings before editing again.")}</p><button data-action="installed-adar-reload">${L.html("Use saved ADAR settings")}</button>` : ''}
      ${installedAdar?.available === false ? `<p role="status">${L.html("ADAR settings unavailable. No discovery is advertised.")}</p>` : ''}
      ${adarError ? `<p role="status">${escape(L.message(adarError))}</p>` : ''}
      </div></div>`;
  }

  async function saveInstalledAdar() {
    const session = panelProfileSession, policy = installedAdar, draft = adarDraft;
    if (!session || !policy?.available || !draft || draft.epoch !== policy.epoch || ethernetRequest ||
        adarUncertain || installedNetworkUncertain || installedEthernet?.phase !== 'idle' || firmwareBusy() || !requireAdmin()) return;
    if (!validAdarName(draft.name)) { adarError = 'Enter a device name of 1 to 32 printable English characters.'; render(); return; }
    const update = {...draft}, request = new AbortController();
    ethernetRequest = request; adarError = ''; render();
    try {
      const saved = await panelAdarPolicy(session.code, request.signal, update);
      if (ethernetRequest !== request || panelProfileSession !== session) return;
      installedAdar = saved;
      adarDraft = saved.available ? {enabled: saved.enabled, name: saved.name, epoch: saved.epoch} : null;
      adarError = 'ADAR discovery settings saved.';
    } catch (error) {
      if (ethernetRequest === request && error instanceof PanelEthernetAccessError) { endAdmin(error.message); render(); return; }
      if (ethernetRequest === request) { adarUncertain = true; adarError = 'ADAR change unconfirmed. Read Ethernet status before trying again.'; }
    } finally {
      if (ethernetRequest === request) { ethernetRequest = null; render(); }
    }
  }

  function renderNetwork() {
    if (__PANEL_PROFILE__) {
      if (!adminActive()) return '';
      const status = installedEthernet;
      const message = ethernetRequest ? L.text("Reading Ethernet status…") : ethernetFailed ? L.text("Ethernet status unavailable.") :
        !status ? L.text("Read the panel’s Ethernet status.") : status.link === 'down' ? L.text("Ethernet link down.") :
        status.link === 'unavailable' ? L.text("Ethernet interface unavailable.") : !status.ipv4 ? L.text("Ethernet link up. Waiting for an address.") :
        status.ipv4.startsWith('169.254.') ? L.text("Last read: Ethernet link up with a link-local IPv4 address.") : L.text("Last read: Ethernet link up.");
      const modeLabel = (mode: 'automatic' | 'static') => mode === 'automatic' ? L.text('Automatic (DHCP / AutoIP)') : L.text('Static IPv4');
      const showRows = (fields: [string, string | null][]) => fields.map(([label, value]) =>
        `<div class="stat-row"><span>${escape(label)}</span><strong>${escape(value ?? L.text("Unavailable"))}</strong></div>`).join('');
      const rows = status?.ipv4 ? showRows([
        ...(status.activeMode ? [[L.text("Address assignment"), modeLabel(status.activeMode)] as [string, string]] : []),
        [L.text("IP address"), status.ipv4], [L.text("Subnet mask"), status.netmask], [L.text("Gateway"), status.gateway ?? L.text("Not set")],
      ]) : '';
      const phaseMessage = status?.phase === 'trial' ? installedNetworkChange?.state === 'trial' ?
        L.text("Browser Ethernet trial awaiting confirmation.") : L.text("Ethernet trial active. Confirm or roll back on the panel.") :
        status?.phase === 'changing' ? L.text("The panel is changing Ethernet settings. Read again when it finishes.") :
        status?.phase === 'restore-required' ? L.text("Ethernet restoration requires attention on the panel.") :
        status?.phase === 'storage-unknown' ? L.text("The panel could not verify its saved Ethernet settings.") : '';
      const saved = status?.saved;
      const savedRows = saved ? showRows([
        [L.text("Address assignment"), modeLabel(saved.mode)],
        ...(saved.mode === 'static' ? [
          [L.text("IP address"), saved.ipv4], [L.text("Subnet mask"), saved.netmask],
          [L.text("Gateway"), saved.gateway ?? L.text("Not set")], [L.text("DNS server"), saved.dns ?? L.text("Not set")],
        ] as [string, string | null][] : []),
      ]) : '';
      const allowClock = status?.phase == null || status.phase === 'idle';
      return `<div class="card"><div class="card-head"><h3>${L.html("Ethernet connection")}</h3></div><div class="card-body stack">
        <p role="status">${message}</p>${rows}${phaseMessage ? `<p>${phaseMessage}</p>` : ''}${location.protocol === 'https:' && status?.matchesHttpsOrigin === false ? `<p class="field-help">${L.html("The active address differs from the configured HTTPS origin. Use wired service to check the panel identity.")}</p>` : ''}
        <button data-action="installed-network-read" ${ethernetRequest ? 'disabled' : ''}>${L.html("Read Ethernet status")}</button>
        ${typeof status?.clockReady === 'boolean' && allowClock ? `<p class="field-help">${L.html("Check this computer’s date and time before updating the panel clock.")}</p><button data-action="installed-clock-set">${L.html("Set panel clock from this computer")}</button>` : ''}</div></div>
        ${status ? `<div class="card"><div class="card-head"><h3>${L.html("Saved for startup")}</h3></div><div class="card-body stack">
          ${savedRows || `<p>${L.html("Saved Ethernet settings unavailable.")}</p>`}
          ${!status.editable ? `<p class="field-help">${L.html("Change Ethernet settings under Admin settings on the physical panel.")}</p>` : ''}</div></div>` : ''}
        ${renderInstalledNetworkEditor()}${renderInstalledAdar()}
        <div class="card"><div class="card-head"><h3>${L.html("Administrator access")}</h3></div><div class="card-body stack">${adminForm()}</div></div>`;
    }
    const n = networkDraft, p = n.ethernet, active = candidate || network, a = M.networkView(active, automaticSource);
    const authorized = adminActive(), cooling = performance.now() < adminCooldown;
    return `<div class="card"><div class="card-head"><h3>${L.html("Ethernet connection")}</h3><span class="badge ${candidate ? 'warn' : 'good'}">${candidate ? L.text("PENDING CONFIRMATION") : L.text("Current")}</span></div><div class="card-body active-network"><strong>${escape(a.ip)}</strong> ${`· Ethernet · ${a.method}`}<br><span class="muted">${L.html("Subnet {0}",escape(a.mask))}<br>${L.html("{0}.local", escape(active.hostname))}</span></div>
    <div class="card"><div class="card-head"><h3>${L.html("Administrator access")}</h3></div><div class="card-body stack">${adminForm()}</div></div>
    <div class="card"><div class="card-head"><h3>${L.html("Panel Ethernet settings")}</h3><span class="badge changed">${authorized ? L.text("SEPARATE APPLY") : L.text("ADMIN REQUIRED")}</span></div><div class="card-body stack"><fieldset class="network-fields stack" ${!authorized || adminBusy || candidate || firmwareBusy() ? 'disabled' : ''}><legend class="sr-only">${L.html("Panel Ethernet settings")}</legend><label>${L.html("Address assignment")}<select data-network="mode">${option('dhcp',L.text('Automatic (DHCP / AutoIP)'),p.mode)}${option('static',L.text("Static IPv4"),p.mode)}</select></label>${p.mode === 'static' ? `<div class="grid-two">${[['ip',L.text("IP address")],['mask',L.text("Subnet mask")],['gateway',L.text("Gateway")],['dns',L.text("DNS server")]].map(([key,name]) => `<label>${name}<input data-network="${key}" value="${escape(p[key as NetworkField])}" inputmode="decimal"></label>`).join('')}</div>` : `<p class="field-help">${L.text("DHCP preferred, with AutoIP fallback.")}</p>`}<label>${L.text("Hostname")}<input data-network="hostname" value="${escape(n.hostname)}" maxlength="63"><span class="field-help">${L.html("Use the numeric address if .local resolution fails.")}</span></label><button data-action="network-apply" class="primary" ${!authorized || adminBusy || candidate || firmwareBusy() ? 'disabled' : ''}>${L.html("Apply network settings")}</button></fieldset><p class="field-help">${L.html("Confirm within 120 seconds or the previous address is restored. Offline preview changes no network interface.")}</p></div></div>`;
  }
  async function refreshInstalledEthernet(setClock = false) {
    const session = panelProfileSession;
    if (!session || ethernetRequest || (setClock && (typeof installedEthernet?.clockReady !== 'boolean' ||
        (installedEthernet.phase !== null && installedEthernet.phase !== 'idle') ||
        firmwareBusy() || panelDiscoveryBusy || panelVerifying || panelPlaying)) || !requireAdmin()) return;
    const requestStarted = performance.now();
    const request = new AbortController();
    ethernetRequest = request;
    installedEthernet = null;
    ethernetFailed = false;
    render();
    try {
      if (setClock) await setPanelClock(session.code, request.signal);
      const status = await readPanelEthernet(session.code, request.signal);
      if (ethernetRequest === request) installedEthernet = status;
      const change = status.editable ? await readPanelNetworkChange(session.code, request.signal) : null;
      const adar = status.adarControl ? await panelAdarPolicy(session.code, request.signal) : null;
      if (ethernetRequest === request) {
        const previous = installedNetworkChange;
        const justKept = change?.state === 'kept' && (previous?.state !== 'kept' || previous.token !== change.token);
        installedEthernet = status;
        installedNetworkChange = change;
        const cleanAdar = installedAdar?.available && adarDraft && adarDraft.epoch === installedAdar.epoch &&
          adarDraft.name === installedAdar.name && adarDraft.enabled === installedAdar.enabled;
        installedAdar = adar;
        if (!adarDraft || cleanAdar) adarDraft = adar?.available ? {enabled: adar.enabled, name: adar.name, epoch: adar.epoch} : null;
        adarUncertain = false; adarError = '';
        networkReadAt = requestStarted;
        installedNetworkError = ''; installedNetworkUncertain = false;
        if (!installedNetworkDraft || justKept) {
          const saved = status.saved;
          installedNetworkDraft = saved?.mode === 'static' ?
            {mode: 'static', ipv4: saved.ipv4, netmask: saved.netmask, gateway: saved.gateway || '', dns: saved.dns || ''} :
            {mode: 'automatic', ipv4: status.ipv4 || '', netmask: status.netmask || '', gateway: status.gateway || '', dns: ''};
        }
        updateNetworkCountdown();
      }
    } catch (error) {
      if (ethernetRequest === request && error instanceof PanelEthernetAccessError) {
        endAdmin(error.message); render(); return;
      }
      if (ethernetRequest === request) {
        ethernetFailed = true; installedNetworkUncertain = true;
        if (setClock) toast('Clock update unconfirmed. Read Ethernet status before trying again.');
      }
    } finally {
      if (ethernetRequest === request) { ethernetRequest = null; render(); }
    }
  }
  function firmwareBusy() { return firmware.running || firmware.awaitingBoot || installedFirmware.request !== null; }
  function renderInstalledFirmware() {
    const {status, file, stage, expected, error, request} = installedFirmware;
    const expectedRelease = expected?.release ?? null;
    const summary = status === null ? L.text("Signed updates are disabled on this build.") :
      status?.state === 'restart-required' ? L.text('A different app slot is selected. Restart the panel, then check firmware status.') :
      status?.state === 'trial' ? L.text("The running app is awaiting its first-boot check.") :
      status?.state === 'unavailable' ? L.text("The running app slot is not confirmed.") :
      status?.state === 'ready' ? expected && status.release === expected.release && status.runningSlot === status.bootSlot && status.bootSlot === expected.slot ?
        L.text('Release {0} is running and confirmed in {1}.', expected.release, expected.slot) :
        expected ? L.text('Update unconfirmed. Running {0} in {1}, expected {2} in {3}.', status.release, status.runningSlot ?? L.text('Unknown'), expected.release, expected.slot) :
        L.text("The running app slot is confirmed.") :
        L.text("Check the panel for signed update support.");
    const blocked = !!request || saving || dirty() || panelVerifying || panelDiscoveryBusy || panelPlay !== null;
    return `<div class="card"><div class="card-head"><h3>${L.html("Panel software")} · YC-SM43P</h3></div><div class="card-body stack">
      <div class="stat-row"><span>${L.html("Running firmware")}</span><strong>${panelProfileSession?.build ?? status?.release ?? L.text("Unknown")}</strong></div>
      ${status ? `<div class="stat-row"><span>${L.html("Running app slot")}</span><strong>${status.runningSlot ?? L.text("Unknown")}</strong></div>
      <div class="stat-row"><span>${L.html("Next boot slot")}</span><strong>${status.bootSlot ?? L.text("Unknown")}</strong></div>` : ''}
      ${status?.recoveryReady === false ? `<p class="error-box">${L.html('Recovery firmware unavailable. Profile saves are paused.')}</p>` : ''}
      <p role="status">${request ? L.text("Checking or transferring firmware…") : summary}</p>
      ${expectedRelease !== null && status?.state !== 'ready' ? `<p>${L.html('Selected release: {0}', expectedRelease)}</p>` : ''}
      <button data-action="installed-ota-status" ${request || stage ? 'disabled' : ''}>${L.html("Check firmware status")}</button></div></div>
      ${status?.state === 'ready' ? `<div class="card"><div class="card-head"><h3>${L.html("Update from a file")}</h3></div><div class="card-body stack">
      <p>${L.html("Staging checks the file without writing flash. Selecting it for the next boot replaces the previous recovery app.")}</p>
      <div class="row"><button data-action="firmware-select" ${blocked || stage ? 'disabled' : ''}>${L.html("Choose .bin file")}</button>
      <button data-action="installed-ota-clear" ${request || (!file && !stage) ? 'disabled' : ''}>${L.html("Clear")}</button></div>
      ${file ? `<p>${escape(file.name)} · ${L.html('{0} bytes',L.number(file.size))}</p>` : ''}
      ${stage ? `<p>${stage.release === null ? L.html('The signed app is staged. Select it for the next boot when ready.') : L.html('Release {0} is staged. Select it for the next boot when ready.', stage.release)}</p><button class="primary" data-action="installed-ota-activate" ${blocked ? 'disabled' : ''}>${L.html("Select for next boot")}</button>` :
        `<button class="primary" data-action="installed-ota-stage" ${blocked || !file ? 'disabled' : ''}>${L.html("Stage signed app")}</button>`}</div></div>` : ''}
      ${error ? `<div class="error-box" role="alert">${escape(L.message(error))}</div>` : ''}`;
  }

  async function runInstalledFirmware(action: 'status' | 'stage' | 'activate' | 'discard') {
    const session = panelProfileSession;
    const {file, stage, status} = installedFirmware;
    if (!session || installedFirmware.request || !requireAdmin()) return;
    if (action === 'status' ? !!stage : action !== 'discard' && (status?.state !== 'ready' || saving || dirty() || panelVerifying || panelDiscoveryBusy || panelPlay !== null)) return;
    if (action === 'stage' && (!file || stage) || (action === 'activate' || action === 'discard') && !stage) return;
    const request = new AbortController();
    installedFirmware.request = request;
    installedFirmware.error = '';
    if (action === 'activate') {
      installedFirmware.stage = null;
      if (stage?.release && status?.runningSlot) {
        installedFirmware.expected = firmwareExpectation({release: stage.release,
          slot: status.runningSlot === 'ota_0' ? 'ota_1' : 'ota_0'});
      }
    }
    render();
    try {
      if (action === 'status') {
        const reported = await readPanelFirmware(session.code, request.signal);
        if (installedFirmware.request === request) installedFirmware.status = reported;
      } else if (action === 'stage' && file) {
        const staged = await stagePanelFirmware(session.code, file, request.signal);
        if (staged.release !== null && status && staged.release <= status.release) throw new Error('Unexpected staged release.');
        if (installedFirmware.request === request) installedFirmware.stage = staged;
      } else if (action === 'discard' && stage) {
        await discardPanelFirmware(session.code, stage.token, request.signal);
        if (installedFirmware.request === request) {
          installedFirmware.stage = null;
          installedFirmware.file = null;
        }
      } else if (stage && status) {
        await activatePanelFirmware(session.code, stage.token, request.signal);
        if (installedFirmware.request === request) {
          installedFirmware.status = {...status, state: 'restart-required', bootSlot: null, recoveryReady: null};
          installedFirmware.file = null;
        }
      }
    } catch (error) {
      if (installedFirmware.request === request) {
        if (action !== 'discard') installedFirmware.status = undefined;
        installedFirmware.error = error instanceof Error && error.name === 'Error' ?
          error.message : 'The panel did not confirm the request. Check firmware status before trying again.';
      }
    } finally {
      if (installedFirmware.request === request) { installedFirmware.request = null; render(); }
    }
  }
  function renderFirmware() {
    if (__PANEL_PROFILE__) return renderInstalledFirmware();
    const busyUpdate = firmwareBusy();
    return `<div class="card"><div class="card-head"><h3>${L.html("Panel software")} · YC-SM43P</h3></div><div class="card-body"><div class="stat-row"><span>${L.html("Running firmware")}</span><strong>${L.text("Not installed (browser mock)")}</strong></div></div></div>
    <div class="card"><div class="card-head"><h3>${L.html("Update from a file")}</h3>${icon('server')}</div><div class="card-body stack"><p>${L.html("Choose an application image to update over Ethernet.")}</p><div class="row"><button data-action="firmware-select" class="primary" ${busyUpdate || firmware.loading ? 'disabled' : ''}>${L.html("Choose .bin file")}</button><button data-action="firmware-clear" ${busyUpdate || !firmware.name ? 'disabled' : ''}>${L.text("Clear")}</button></div>${firmware.name ? `<div class="firmware-file"><strong>${escape(firmware.name)}</strong><small>${L.html("{0} bytes{1}", L.number(firmware.size), firmware.demo ? L.text(" · Demonstration file, not firmware") : '')}</small></div>` : `<p class="field-help">${L.html("No file selected. Preview limit: 16 MiB.")}</p>`}${firmware.error ? `<div class="error-box" role="alert">${escape(L.message(firmware.error))}</div>` : ''}<div class="firmware-progress" role="status"><strong>${escape(L.message(firmware.state))}</strong><progress max="100" value="${firmware.progress}" aria-label="${L.html("Simulated firmware update progress")}"></progress><small>${L.text("{0}% · simulated only", firmware.progress)}</small></div>${firmware.awaitingBoot ? `<p class="field-help">${L.html("Complete the test restart in Simulator.")}</p>` : `<div class="row"><button data-action="firmware-start" class="primary" ${!firmware.sha256 || firmware.loading || busyUpdate || busy.size || candidate ? 'disabled' : ''}>${L.html("Update firmware")}</button>${firmware.running ? `<button data-action="firmware-cancel">${L.html("Cancel simulation")}</button>` : ''}</div>`}<p class="field-help">${L.html("Settings are retained. Controls pause during updates.")}</p></div></div>`;
  }
  async function selectFirmware(file: File | undefined, demo = false) {
    if (firmwareBusy()) return;
    const epoch = ++firmwareEpoch, access = adminEpoch, scenario = firmware.scenario;
    firmware = { ...firmwareDefaults(), scenario, loading: true, state: 'Reading local file' }; render();
    try {
      const error = M.validateFirmwareFile((file)!.name, (file)!.size); if (error) throw Error(error);
      if (!crypto?.subtle) throw Error('Fingerprint unavailable. Use a current browser on loopback.');
      const digest = await crypto.subtle.digest('SHA-256', await (file)!.arrayBuffer());
      if (epoch !== firmwareEpoch || access !== adminEpoch) return;
      if (!isSimulator && !requireAdmin()) return;
      firmware = { ...firmwareDefaults(), scenario, name: (file)!.name, size: (file)!.size, sha256: hexBytes(new Uint8Array(digest)), state: 'File loaded. Compatibility unverified.', demo };
    } catch (error) { if (epoch === firmwareEpoch) firmware = { ...firmwareDefaults(), scenario, state: 'File rejected', error: (error as Error).message }; }
    if (epoch === firmwareEpoch) render();
  }
  function startFirmware() {
    if (__PANEL_PROFILE__) return;
    if (firmwareBusy() || firmware.loading || !firmware.sha256) return;
    if (busy.size || candidate || saving) return toast('Finish the pending action or network change first.');
    const epoch = ++firmwareEpoch, scenario = firmware.scenario;
    ownFirmware = true; firmware.running = true; firmware.error = ''; firmware.progress = 0; firmware.state = 'Preparing update simulation'; render();
    const step = (ms: number, callback: { (): void; (): void; (): void; (): void; (): void; }) => later(() => { if (epoch !== firmwareEpoch) return; callback(); if (section === 'firmware') render(); }, ms);
    step(350, () => { firmware.progress = 35; firmware.state = 'Simulated Ethernet upload'; });
    step(800, () => { if (scenario === 'upload-failure') { ownFirmware = false; firmware.running = false; firmware.state = 'Simulated upload interrupted'; firmware.error = 'Previous firmware retained in this scenario. No automatic retry.'; } else { firmware.progress = 70; firmware.state = 'Simulated device image check'; } });
    step(1250, () => { if (!firmware.running) return; if (scenario === 'invalid-image') { ownFirmware = false; firmware.running = false; firmware.state = 'Simulated image rejection'; firmware.error = 'The device rejects this image in the selected scenario. No restart or retry.'; } else { firmware.progress = 90; firmware.state = 'Simulated restart'; } });
    step(1800, () => { if (!firmware.running) return; ownFirmware = false; firmware.running = false; firmware.awaitingBoot = true; firmware.progress = 100; firmware.state = 'Simulated boot awaiting health check'; if(!__HOST_PREVIEW__){firmware.awaitingBoot=false;firmware.state='Simulation complete. No firmware installed.';} });
  }
  function renderColourPresets() {
    const disabled=__PANEL_PROFILE__ && (panelProfileSession?.profile.schemaVersion??0)<16;
    return `<fieldset class="colour-preset-settings" ${disabled?'disabled':''}><legend>${L.html('Colour presets')}</legend><div class="row">${M.colourPresets(draft.display.colourPresets).map((colour,index)=>`<label>${L.html('Colour')} ${index+1}<input type="color" data-colour-preset="${index}" value="${colour}"></label>`).join('')}</div>${disabled?`<p class="field-help">${L.html('Update firmware.')}</p>`:''}</fieldset>`;
  }
  function renderDisplay() {
    const d = M.displaySettings(draft.display), a = d.appearance;
    return `${logoCard()}${renderPalette()}<div class="card"><div class="card-head"><h3>${L.html("Colour page")}</h3></div><div class="card-body"><label class="check-row"><input type="checkbox" data-colour-page ${M.displaySettings(draft.display).colourPageEnabled ? 'checked' : ''}><span>${L.html("Show optional Colour page on the touchscreen")}</span></label><p class="field-help">${L.html("Uses the configured pixel layout.")}</p>${renderColourPresets()}</div></div><div class="card"><div class="card-head"><h3>${L.html("Screen")}</h3></div><div class="card-body stack"><label>${L.text("Brightness")} <span id="brightness-label">${L.percent(d.brightness)}</span><input type="range" min="25" max="100" value="${d.brightness}" data-field="brightness" aria-label="${L.html("Display brightness")}"></label><label>${L.html("Home page")}<select data-field="home-page">${draft.pages.map(p => option(p.id, p.name, d.home)).join('')}</select></label><label>${L.html("Idle / wake screen timeout")}<select data-field="idle">${[[0, L.text("Never")], [1, L.text('After 1 minute')], [5, L.text('After 5 minutes')], [15, L.text('After 15 minutes')]].map(([v, n]) => option(String(v), n, String(d.idle))).join('')}</select></label></div></div>
    ${__PANEL_PROFILE__ ? '' : `<div class="card"><div class="card-head"><h3>${L.text("Splash & wake image")}</h3></div><div class="card-body stack">${a.image ? `<img class="display-image-preview" src="${a.image}" alt="${L.html("Uploaded panel artwork preview")}" style="object-fit:${a.fit}">` : `<div class="display-image-empty">${L.text("480 × 480 panel artwork")}</div>`}<div class="row"><button data-action="upload-splash">${L.html("Upload image")}</button><button data-action="remove-splash" ${!a.image ? 'disabled' : ''}>${L.html("Remove image")}</button></div><p class="field-help">${L.text("PNG, JPEG or WebP, up to 2 MiB. Resized to 480 × 480 locally.")}</p><div class="grid-two"><label>${L.html("Use image on")}<select data-appearance="imageUse">${[['wake',L.text("Wake screen")],['splash',L.text("Startup splash")],['both',L.text("Splash and wake")]].map(([v,n]) => option(v,n,a.imageUse)).join('')}</select></label><label>${L.html("Image fit")}<select data-appearance="fit">${option('cover',L.text('Fill / crop'),a.fit)}${option('contain',L.text("Fit whole image"),a.fit)}</select></label></div><button data-action="toggle-preview">${L.html("Show panel preview")}</button><p class="field-help">${L.html("Preview saved or draft settings.")}</p></div></div>`}
    <div class="card"><div class="card-head"><h3>${L.html("Touch to wake")}</h3></div><div class="card-body stack"><label class="check-row"><input type="checkbox" data-appearance="wakeEnabled" ${a.wakeEnabled ? 'checked' : ''}><span>${L.html("Enable touch-to-wake screen")}</span></label>${panelProfileSession?.screensaverAvailable ? '' : `<label>${L.html("Wake title")}<input data-appearance="wakeTitle" maxlength="40" value="${escape(a.wakeTitle)}"></label>`}<p class="field-help">${L.html("Touch anywhere to wake without operating a control.")}</p></div></div>${screensaverCard()}
    ${__PANEL_PROFILE__ ? `<div class="card"><div class="card-head"><h3>${L.html("Passcode & auto-lock")}</h3></div><div class="card-body"><button data-action="operator-lock-edit">${L.html("Edit touchscreen lock")}</button></div></div>` : `<div class="card"><div class="card-head"><h3>${L.html("Passcode & auto-lock")}</h3><span class="badge">${L.html("LOCAL TOUCH LOCK")}</span></div><div class="card-body stack"><label class="check-row"><input type="checkbox" data-lock="enabled" ${d.lock.enabled ? 'checked' : ''}><span>${L.html("Require a passcode to unlock the panel")}</span></label><p class="field-help">${L.html("{0} This code unlocks the touchscreen only. The Network page uses the shared admin passcode.", passcodeRecord && !reEnroll ? L.text("A passcode is configured. Leave both fields empty to keep it.") : L.text("Set and confirm a passcode before enabling the lock."))}</p><div class="grid-two"><label>${passcodeRecord ? L.text("New passcode") : L.text("Passcode")}<input id="new-passcode" type="password" inputmode="numeric" autocomplete="new-password" maxlength="8" placeholder="${L.html("4 to 8 digits")}" ${!d.lock.enabled ? 'disabled' : ''}></label><label>${L.html("Confirm passcode")}<input id="confirm-passcode" type="password" inputmode="numeric" autocomplete="new-password" maxlength="8" ${!d.lock.enabled ? 'disabled' : ''}></label></div><label>${L.html("Auto-lock after inactivity")}<select data-lock="autoLock" ${!d.lock.enabled ? 'disabled' : ''}>${[[0,L.text("Never")],[30,L.text('30 seconds')],[60,L.text('1 minute')],[120,L.text('2 minutes')],[300,L.text('5 minutes')],[900,L.text('15 minutes')]].map(([v,n]) => option(String(v),n,String(d.lock.autoLock))).join('')}</select></label><div class="row"><button data-action="panel-lock">${L.html("Lock panel now")}</button></div><p class="field-help">${L.html("Independent wake and lock timers. Passcodes are not backed up.")}</p></div></div>`}${savebar()}`;
  }
  function renderBackup() {
    if (__PANEL_PROFILE__) {
      const enabled = !!panelProfileSession && adminActive() && !saving && !firmwareBusy();
      return `<div class="card"><div class="card-body stack"><h3>${L.html("Configuration backup")}</h3>
        <p class="muted">${L.html("Export saved cue pages, controller addresses, playback bindings and display settings. Credentials and network settings are excluded.")}</p>
        <div class="row"><button data-action="export" class="primary" ${enabled ? '' : 'disabled'}>${L.html("Export configuration")}</button>
        <button data-action="import" ${enabled && !dirty() ? '' : 'disabled'}>${L.html("Import to draft")}</button></div>
        <div class="callout">${dirty() ? L.text("Save or discard your draft before importing another backup.") : L.text("Review the imported draft and select Save changes to apply it to this panel.")}</div>
        ${savebar()}</div></div>`;
    }
    return `<div class="card"><div class="card-body stack"><h3>${L.html("Configuration backup")}</h3><p class="muted">${L.text("Export saved pages, controllers, groups and network settings. Credentials and output state are excluded.")}</p><div class="row"><button data-action="export" class="primary">${L.html("Export configuration")}</button><button data-action="import">${L.html("Import to draft")}</button><button data-action="factory-reset">${L.html("Factory reset panel")}</button></div><div class="callout">${L.text("Import to draft, then save. Apply networking separately.")}</div></div></div>`;
  }

  async function importInstalledBackup(file: File) {
    const session = panelProfileSession;
    if (!session || !adminActive() || dirty() || saving || firmwareBusy()) return;
    if (!file.size || file.size > panelBackupMaxBytes) return toast('Choose a configuration backup up to 128 KiB.');
    const epoch = ++assetEpoch;
    try {
      const text = await file.text();
      if (epoch !== assetEpoch || session !== panelProfileSession || !adminActive() || dirty() || saving || firmwareBusy()) return;
      const catalogue = M.defaults();
      const restored = readPanelBackup(text, session, catalogue);
      cancelProtected();
      draft = applyPanelProfile(saved, restored, catalogue);
      panelControllerDraft = restored.controllers;
      panelGroupDraft = M.clone(restored.groups ?? []);
      editorPage = draft.pages[0].id;
      selectedCue = draft.pages[0].cues[0]?.id ?? '';
      errors = [];
      render();
      toast('Imported to draft. Save changes to apply it to the panel.');
    } catch {
      if (epoch === assetEpoch && session === panelProfileSession) toast('The file is not a valid installed Touch Panel backup.');
    }
  }
  function diagnosticValue(value: string){return String(value).split(' · ').map(v=>{const match=v.match(/^(-?\d+(?:\.\d+)?) (°C|%|Mb\/s)$/);return match?L.number(+match[1],match[2]==='Mb/s'?0:1)+' '+match[2]:L.message(v);}).join(' · ');}
  function installedDiagnosticRows(statistics: ControllerInspection['statistics'] | undefined) {
    const unavailable = L.text('Unavailable');
    const readings = [
      [L.text("Current IPv4"), statistics?.address], [L.text("Subnet mask"), statistics?.netmask], [L.text("Gateway"), statistics?.gateway],
      [L.text("Device temperature"), statistics?.temperature == null ? null : L.number(statistics.temperature, 1) + ' °C'],
      [L.text("CPU usage"), statistics?.cpu == null ? null : L.number(statistics.cpu, 1) + ' %'],
    ] as const;
    const ports = statistics?.ports ?? [];
    const portReadings = ports.length ? ports.map(({up, speed, fullDuplex}, index) => [
      L.text('Ethernet port ') + L.number(index + 1),
      up === null ? unavailable : !up ? L.text('Down') : [
        L.text('Up'), speed === null ? unavailable : L.number(speed) + ' Mb/s',
        fullDuplex === null ? unavailable : L.text(fullDuplex ? 'Full duplex' : 'Half duplex'),
      ].join(' · '),
    ]) : [[L.text('Ethernet port ').trimEnd(), unavailable]];
    return [...readings.map(([label, value]) => [L.text(label), value ?? unavailable]), ...portReadings];
  }

  function renderInstalledDiagnostics() {
    if (!panelProfileSession) return `<p>${L.html("Sign in to view saved controllers.")}</p>`;
    const controllers = panelProfileSession.profile.controllers;
    const selected = controllers.find(controller => controller.mac === diagnosticTarget) ?? controllers[0];
    if (!selected) return noControllers();
    diagnosticTarget = selected.mac;
    const verification = panelVerification?.mac === selected.mac ? panelVerification : null;
    const rows = installedDiagnosticRows(verification?.inspection?.statistics);
    return `<div class="card"><div class="card-head"><h3>${L.html("Controller diagnostics")}</h3></div><div class="card-body stack">
      <label>${L.html("Controller")}<select data-diagnostic-target>${controllers.map(controller =>
        option(controller.mac, controller.model + ' · ' + controller.ip, diagnosticTarget)).join('')}</select></label>
      <div class="stat-row"><span>${L.html("Saved address")}</span><strong>${escape(selected.ip)}</strong></div>
      <div class="stat-row"><span>${L.html("Saved Ethernet MAC")}</span><strong>${escape(selected.mac)}</strong></div>
      <p role="status">${verification ? escape(verificationText(verification)) : L.text("No verification for this controller in this session.")}</p>
      ${verification?.inspection ? controllerStatus(verification.inspection) : ''}
      <h4>${L.html("Last read statistics")}</h4>
      ${rows.map(([label, value]) => `<div class="stat-row"><span>${L.html(label)}</span><strong>${escape(value)}</strong></div>`).join('')}
      <button data-action="section" data-id="devices">${L.html("Verify in PixLites")}</button></div></div>`;
  }
  function renderDiagnostics() {
    if (__PANEL_PROFILE__) return renderInstalledDiagnostics();
    if(!saved.targets.length)return noControllers();
    if(!saved.targets.some(t=>t.id===diagnosticTarget))diagnosticTarget=saved.targets[0].id;
    const t=(saved.targets.find(t=>t.id===diagnosticTarget))!,r=runtime[t.id],d=M.diagnostics(r.diagnostics,M.connectionReady(r,performance.now()));
    return `<div class="card"><div class="card-head"><h3>${L.html("Controller diagnostics")}</h3></div><div class="card-body stack"><label>${L.text("Controller")}<select data-diagnostic-target>${saved.targets.map(t=>option(t.id,t.name+' · '+t.model,diagnosticTarget)).join('')}</select></label><p>${escape(r.restarting?L.text("Restarting"):L.text(M.connectionState(r,performance.now())))} · ${escape(L.message(d.state))}</p>${[[L.text("Saved address"),t.ip],...d.rows].map(([name,value])=>`<div class="stat-row"><span>${L.html(name)}</span><strong>${escape(diagnosticValue(value))}</strong></div>`).join('')}<p class="field-help">${L.html("Missing readings are shown as unavailable.")}</p><button data-action="restart-pixlite" data-id="${t.id}" ${!adminActive()||!canRestart(t.id)?'disabled':''}>${L.html("Restart PixLite")}</button></div></div>`;
  }
  const canRestart=(id: string)=>!__PANEL_PROFILE__&&!boot.active&&!saving&&!previewDraft&&!candidate&&!firmwareBusy()&&saved.targets.some(t=>t.id===id)&&!busy.has(id)&&M.connectionReady(runtime[id],performance.now());
  function restartPixLite() {
    if (__PANEL_PROFILE__) return;
    const request=pendingRestart;cancelProtected();
    if(!request||!requireAdmin()||request.epoch!==adminEpoch||request.revision!==saved.revision||performance.now()>=request.expires||!canRestart(request.id))return;
    const id=request.id,r=runtime[id];busy.add(id);ownBusy.add(id);r.restarting=true;r.diagnostics=null;setConnected(id,false);r.result='Restarting';addLog('Restart requested (simulation). No lighting command sent.');render();
    later(()=>{r.restarting=false;busy.delete(id);ownBusy.delete(id);if(virtualPresent.has(id)){setConnected(id,true);r.diagnostics=M.diagnosticsFixture(virtualTargets().find(t=>t.id===id)!.ip);r.result='Responses restored';}else r.result='Restart result unknown';addLog(r.result+' (simulation). No automatic retry.');render();},1800);
  }
  function noControllers() {
    return `<div class="card"><div class="card-body stack"><h3>${L.html("No saved PixLites")}</h3><p>${L.html("Configure a PixLite and save before using controller controls.")}</p><button data-action="section" data-id="devices">${L.html("Configure PixLites")}</button></div></div>`;
  }
  function renderSetup(c: Config) {
    const previous = panelPresentation();
    if (__PANEL_PROFILE__) {
      asleep = false;
      installedSleepAt = null;
      syncInstalledBacklight();
    }
    const a = M.networkView(candidate || network, automaticSource);
    $<HTMLButtonElement>('#preview-saved')!.classList.toggle('active', !previewDraft); $<HTMLButtonElement>('#preview-draft')!.classList.toggle('active', previewDraft);
    $<HTMLButtonElement>('#preview-saved')!.setAttribute('aria-pressed', String(!previewDraft)); $<HTMLButtonElement>('#preview-draft')!.setAttribute('aria-pressed', String(previewDraft));
    $<HTMLElement>('#preview-note')!.textContent = __PANEL_PROFILE__
      ? panelProfileSession ? L.text("Setup preview. Add a controller in PixLites and save.") : L.text("Sign in to load the saved panel profile.")
      : previewDraft ? L.text("Draft preview. Save a controller to complete setup.") : L.text("Not configured. This address is simulated in the offline mock.");
    const more = panelTab === 'more';
    const address = __PANEL_PROFILE__ ? escape(location.origin) : L.html("http://{0}", escape(a.ip));
    const details = __PANEL_PROFILE__
      ? panelProfileSession ? '<small>Ethernet</small>' : `<small>${L.html("Sign in to load the saved profile.")}</small>`
      : `<small>Ethernet · ${a.method}${candidate ? L.text(" · Pending confirmation") : ''}</small>${codeNotice()}`;
    const actions = __PANEL_PROFILE__ ? '' : `<div class="p-setup-actions">${more ? `<button data-action="panel-tab" data-id="cues">${L.text("Back")}</button><button data-action="panel-network">${L.html("Network settings")}</button>` : `<button data-action="panel-tab" data-id="more">${icon('cog')}${L.html("More")}</button>`}</div>`;
    setPanelMarkup(`<div class="p-setup"><div class="p-setup-backdrop" aria-hidden="true"></div><div class="p-setup-brand">${brandLogo('#FFFFFF')}</div><div class="p-setup-message"><span class="p-setup-label">${L.html("Device setup")}</span><p class="p-setup-connect">${L.html("Connect to")}</p><strong class="p-setup-address">${address}</strong><p>${L.html("to configure this device")}<br>${L.html("and connect to PixLite.")}</p>${details}</div>${actions}</div>${!__PANEL_PROFILE__ || boot.active ? panelOverlay(c) : ''}`);
    cuePageDirection = 0;
    presentPanel(previous);
    for (const child of $<HTMLElement>('#panel-screen')!.children) (child as HTMLElement).inert = (boot.active || locked || asleep || showSplash || !!panelModal) && !child.classList.contains('p-modal');
    $<HTMLElement>('#panel-screen')!.style.filter = `brightness(${.55 + c.display.brightness * .0045})`;
    $<HTMLElement>('#last-result')!.textContent = L.text('No controllers configured. No device commands are sent.');
    scalePanel(); notifyWorkspace();
  }
  const installedMedia = {mac: '', playlists: false, page: 0, file: '', repeat: 'loop', fromDevices: false, once: [] as string[], onceMac: ''};
  const installedMediaPageSize = 3;
  const installedDevicesPageSize = 4;
  let installedDevicesPage = 0;

  function installedMediaControllers() {
    return previewDraft ? panelControllerDraft : panelProfileSession?.profile.controllers ?? [];
  }

  function renderInstalledDevices() {
    const controllers = installedMediaControllers();
    const pages = Math.ceil(controllers.length / installedDevicesPageSize);
    installedDevicesPage = Math.min(installedDevicesPage, pages - 1);
    const first = installedDevicesPage * installedDevicesPageSize;
    return `<div class="p-installed-devices">
      <div class="p-installed-device-list">${controllers.slice(first, first + installedDevicesPageSize).map(controller =>
        `<button data-action="preview-device-browse" data-id="${escape(controller.mac)}"><span><strong>${escape(controllerDisplayName(controllers, controller))}</strong><small data-observed-mac="${escape(controller.mac)}">${escape(installedConnectionLabel(installedConnection(controller.mac)))}</small></span>${icon('chevron-right')}</button>`).join('')}</div>
      <div class="p-installed-device-pages">
        <button data-action="preview-devices-page" data-id="previous" ${installedDevicesPage === 0 ? 'disabled' : ''}>${L.html("Previous")}</button>
        <p role="status">${L.html("Page")} ${installedDevicesPage + 1} / ${pages}</p>
        <button data-action="preview-devices-page" data-id="next" ${installedDevicesPage + 1 >= pages ? 'disabled' : ''}>${L.html("Next")}</button>
      </div>
    </div>`;
  }

  function installedMediaInspection() {
    const selected = installedMediaControllers().find(controller => controller.mac === installedMedia.mac);
    const saved = panelProfileSession?.profile.controllers.find(controller => controller.mac === selected?.mac);
    return selected && panelVerification?.mac === selected.mac && saved?.ip === selected.ip
      ? panelVerification?.inspection : undefined;
  }

  function installedMediaFiles() {
    const report = installedMediaInspection();
    if (report?.catalogue !== 'complete') return null;
    return report.files.filter(file => file.visible && file.name.endsWith(installedMedia.playlists ? '.pl' : '.scn'));
  }

  function installedPowerReadings() {
    const reading = installedMediaInspection()?.power;
    if (!reading || performance.now() - reading.sampledAt >= 15000) {
      return monitoringReadings({supported: true, available: false,
        reason: reading ? 'Stale sample. Readings unavailable.' : 'Telemetry unavailable.'});
    }
    const labels = {unknown: 'Unknown', active: reading.electronicFuse ? 'Output active' : 'Fuse OK',
      inactive: 'Output inactive', overcurrent: 'Overcurrent trip', blown: 'Fuse blown', 'no-bank-power': 'No bank power'};
    const ports: MonitorPort[] = reading.ports.map((port, index) => ({
      port: index + 1, state: labels[port.fuse],
      severity: port.fuse === 'active' ? 'good' : port.fuse === 'overcurrent' || port.fuse === 'blown' ? 'bad' : 'warn',
      amps: port.currentMilliamps === null ? null : port.currentMilliamps / 1000,
      volts: port.voltageMillivolts === null ? null : port.voltageMillivolts / 1000,
      watts: port.currentMilliamps === null || port.voltageMillivolts === null ? null :
        port.currentMilliamps * port.voltageMillivolts / 1000000,
    }));
    return monitoringReadings({supported: true, available: true, ports,
      banks: reading.banksMillivolts.map(value => value === null ? null : value / 1000),
      amps: ports.every(port => port.amps !== null) ? ports.reduce((sum, port) => sum + port.amps!, 0) : null,
      watts: ports.every(port => port.watts !== null) ? ports.reduce((sum, port) => sum + port.watts!, 0) : null,
      faults: ports.filter(port => port.severity === 'bad').length,
    }, reading.ports.every(port => port.fuse !== 'unknown'));
  }

  function renderInstalledMedia() {
    const controllers = installedMediaControllers();
    if (!controllers.some(controller => controller.mac === installedMedia.mac)) {
      installedMedia.mac = controllers[0]?.mac ?? '';
      installedMedia.page = 0;
      installedMedia.file = '';
    }
    const files = installedMediaFiles();
    if (installedMedia.onceMac !== installedMedia.mac) { installedMedia.onceMac = installedMedia.mac; installedMedia.once = []; }
    installedMedia.once = installedMedia.once.filter(name => files?.some(file => file.name === name));
    const pages = Math.ceil((files?.length ?? 0) / installedMediaPageSize);
    installedMedia.page = Math.min(installedMedia.page, Math.max(0, pages - 1));
    const start = installedMedia.page * installedMediaPageSize;
    const rows = files?.slice(start, start + installedMediaPageSize) ?? [];
    const status = pages ? `${L.text("Page")} ${installedMedia.page + 1} / ${pages}` :
      files ? L.text("No visible files") : L.text("Verify the controller in PixLites to preview its catalogue.");
    return `<div class="p-installed-media">
      <div class="p-installed-media-target"><select aria-label="${L.html("Controller")}" data-preview-media-target>${controllers.map(controller =>
        option(controller.mac, controllerDisplayName(controllers, controller), installedMedia.mac)).join('')}</select></div>
      <div class="p-installed-media-tabs">${[false, true].map(playlists =>
        `<button data-action="preview-media-tab" data-id="${playlists ? "playlists" : "scenes"}" aria-pressed="${playlists === installedMedia.playlists}">${L.html(playlists ? 'Playlists' : 'Scenes')}</button>`).join('')}<button data-action="preview-media-page" data-id="previous" aria-label="${L.html("Previous")}" ${installedMedia.page === 0 ? 'disabled' : ''}>${icon("chevron-right", "turn-back")}</button><button data-action="preview-media-page" data-id="next" aria-label="${L.html("Next")}" ${installedMedia.page + 1 >= pages ? 'disabled' : ''}>${icon("chevron-right")}</button></div>
      <div class="p-installed-media-list">${!rows.length ? `<p>${L.html(files ? "No visible files" : "Unverified")}</p>` : ''}${rows.map(file =>
        `<div class="p-installed-media-row"><button data-action="preview-media-file" data-id="${escape(file.name)}" aria-pressed="${file.name === installedMedia.file}"><span>${escape(friendlyMedia(file.name))}</span></button><button data-action="preview-media-repeat" data-id="${escape(file.name)}" aria-label="${L.html("Repeat")}: ${escape(friendlyMedia(file.name))}" title="${L.html(installedMedia.once.includes(file.name) ? "Play once" : "Loop")}">${icon("replay")}${installedMedia.once.includes(file.name) ? '<small aria-hidden="true">1</small>' : ''}</button><button disabled aria-label="${L.html("Play")}: ${escape(friendlyMedia(file.name))}">${icon("play")}</button></div>`).join('')}</div>
      <p role="status">${escape(status)}</p>
      <div class="p-installed-media-play"><button data-action="preview-media-output" ${installedMedia.mac ? '' : 'disabled'}>${icon("sliders-h")}${L.html("Output controls")}</button></div>
    </div>`;
  }

  function installedMore() {
    return `<div class="p-body p-venue-more">
      <div class="p-more-actions"><button data-action="panel-sleep">${icon('moon')}<span>${L.html("Sleep screen")}</span></button></div>
      <button class="p-web-card" data-action="panel-web-access"><span class="p-web-card-label">${L.html("Configure in browser")}</span><small>${L.html("Web access code")}</small>${icon('chevron-right')}</button>
      <div class="p-more-secondary"><button data-action="panel-admin">${icon('cog')}<span>${L.html("Admin settings")}<small>${L.html("Passcode protected")}</small></span>${icon('chevron-right')}</button>
      ${previewDraft ? '' : `<button data-action="installed-last-action">${icon('list')}<span>${L.html("Last action")}</span>${icon('chevron-right')}</button>`}</div>
    </div>`;
  }

  const nativeLanguages=new Map<string,Record<string,string>>(),nativeLanguageLoads=new Set<string>();
  function renderPanel() {
    if ($<HTMLElement>('#operation-status')) $<HTMLElement>('#operation-status')!.innerHTML = lastResult ? `<span><strong>${escape(lastResult.label)}</strong> · ${escape(L.message(lastResult.status))}</span><button data-action="web-results">${L.html("View result")}</button>` : '';
    const language=__PANEL_PROFILE__?panelProfileSession?.profile.language:undefined;
    const values=language ? nativeLanguages.get(language) : undefined;
    if(language && values)L.withCatalog(language,values,renderPanelContent);
    else {
      renderPanelContent();
      if(language && !nativeLanguageLoads.has(language)){
        nativeLanguageLoads.add(language);
        void L.load(language).then(values=>{nativeLanguages.set(language,values);renderPanel();}).catch(()=>nativeLanguageLoads.delete(language));
      }
    }
    if(__PANEL_PROFILE__){installedColourControls?.sync();installedIntensityControls?.sync();}
    notifyWorkspace();
  }
  function renderPanelContent() {
    const demoToggle = $<HTMLButtonElement>('#preview-demo');
    if (demoToggle) {
      demoToggle.hidden = !demoAvailable();
      demoToggle.disabled = demoBusy || panelPlaying;
      demoToggle.textContent = demoEnabled ? L.text("End cue demo") : L.text("Start cue demo");
      demoToggle.setAttribute('aria-pressed', String(demoEnabled));
    }
    const previous = panelPresentation();
    const c = config();
    const screen = $<HTMLElement>('#panel-screen')!;
    screen.lang = L.current();
    if(!__PANEL_PROFILE__ && identifyPreviewUntil>performance.now()){
      // The shared timer updates seconds in place. Stable cached markup keeps
      // other renders from replacing the surface and restarting its animation.
      setPanelMarkup(`<div class="p-identify" role="status"><img src="${logoWhite}" alt="Advatek" class="p-identify-brand"><div class="p-identify-light" aria-hidden="true"></div><div class="p-identify-copy"><h2>${L.html('Identify panel')}</h2><p>${escape(network.hostname)}</p></div><small>YC-SM43P</small><div class="p-identify-rail"><i class="p-identify-progress"></i></div><span class="p-identify-time">8 s</span></div>`);
      screen.style.filter='brightness(1)';
      return;
    }
    screen.classList.toggle('p-installed-preview', __PANEL_PROFILE__);
    if (!panelConfigured(c, previewDraft)) { renderSetup(c); return; }
    const hasInstalledDevices = __PANEL_PROFILE__ && installedMediaControllers().length > 1;
    const p = c.pages.find(p => p.id === panelPage) || c.pages[0], online = c.targets.filter(t => M.connectionState(runtime[t.id], performance.now()) === 'Online').length;
    if (c.targets.length === 1) panelTarget = c.targets[0].id;
    if (panelTab === 'devices' && (__PANEL_PROFILE__ ? !hasInstalledDevices : c.targets.length === 1)) panelTab = 'cues';
    if (!M.members(c, panelTarget).length) panelTarget = c.targets[0].id;
    const allowedTabs = operatorTabs(c, true);
    if (!allowedTabs.some(t => t[0] === controlTab)) controlTab = allowedTabs[0]?.[0] || '';
    panelPage = p.id;
    $<HTMLButtonElement>('#preview-saved')!.classList.toggle('active', !previewDraft); $<HTMLButtonElement>('#preview-draft')!.classList.toggle('active', previewDraft);
    $<HTMLButtonElement>('#preview-saved')!.setAttribute('aria-pressed', String(!previewDraft)); $<HTMLButtonElement>('#preview-draft')!.setAttribute('aria-pressed', String(previewDraft));
    $<HTMLElement>('#preview-note')!.textContent = previewDraft ? L.text("Draft preview. All output actions are disabled.")
      : __PANEL_PROFILE__ ? demoActive() ? L.text("Demo mode. Cue taps do not change output.") : L.text("Saved preview. Controls are read-only.")
      : L.text("Tap the screen to try the saved configuration. All outcomes are simulated.");
    if(panelTab==='power'&&!M.displaySettings(c.display).powerPageEnabled)panelTab='cues';
    if (panelTab === 'colour' && (!M.displaySettings(c.display).colourPageEnabled || !M.commandVisible(c, 'colour'))) panelTab = 'cues';
    const title = panelTab === 'cues' ? p.name : panelTab === 'area' ? targetName(c,panelTarget) : { scenes: L.text('Scenes & playlists'), areas: L.text('Areas & groups'), colour: L.text("Colour"), devices: L.text("Devices"), intensity: L.text("Output controls"), power: L.text('Power & fuses'), more: L.text("More") }[panelTab];
    let body = '';
    if (panelTab === 'cues') {
      const lightSwitch = __PANEL_PROFILE__ && p.cues.length === 2 && p.id.startsWith('switch-');
      body = `<div class="p-cue-pager ${c.pages.length > 1 ? 'p-cue-multiple' : ''} ${cuePageDirection ? cuePageDirection > 0 ? 'p-cue-forward' : 'p-cue-backward' : ''}" data-cue-pager tabindex="0" role="region" aria-label="${L.html("Cue pages")}" aria-description="${L.html("Swipe left or right to change cue pages.")}"><div class="p-cues" ${lightSwitch ? 'data-switch' : ''}>${p.cues.map((q, index) => panelCueVisible(c, q) ? `<button data-action="cue" data-id="${escape(q.id)}" style="${lightSwitch ? `grid-row:${index + 1};` : ''}--cue-accent:${M.resolveAccent(c, q.accent, q.accentMode)}" class="${(demoActive() ? demoCue === q.id : __PANEL_PROFILE__ ? !previewDraft && observationsFresh() &&
        panelObservations?.report.playing?.includes(c.pages.indexOf(p) * 6 + index) : activeCue === q.id) ? 'active' : ''}" ${(__PANEL_PROFILE__ ? !demoActive() : previewDraft || q.panelPlayback || !connected(c, q.target)) ? 'disabled' : ''}>${icon(tileIcon(q))}<span class="p-cue-copy"><strong>${escape(q.label)}</strong><small ${__PANEL_PROFILE__ && q.panelPlayback ? `data-observed-mac="${escape(q.panelPlayback.mac)}"` : ''}>${escape(cueTargetCaption(c, q))}</small></span></button>` : '').join('')}</div>${c.pages.length > 1 ? `<button class="p-cue-edge p-cue-prev" data-action="panel-prev" aria-label="${L.html("Previous cue page")}">${icon("chevron-right", "turn-back")}</button><button class="p-cue-edge p-cue-next" data-action="panel-next" aria-label="${L.html("Next cue page")}">${icon("chevron-right")}</button><div class="p-cue-dots">${c.pages.map((page,index) => `<button data-action="panel-page" data-id="${escape(page.id)}" aria-label="${L.html("Cue page {0}: {1}", index+1, escape(page.name))}" ${page.id === p.id ? 'aria-current="page"' : ''}><span></span></button>`).join('')}</div>` : ''}</div>${demoActive() && p.cues.some(cue => cue.id === demoCue) ? `<div class="p-cue-feedback" role="status"><strong>${L.html("Demo")}</strong><span>${escape(p.cues.find(cue => cue.id === demoCue)?.label)}</span></div>` : lastResult && performance.now() < cueFeedbackUntil ? `<button class="p-cue-feedback" data-action="results" aria-live="polite" aria-atomic="true" aria-description="${L.html("View member results")}"><strong>${escape(L.message(lastResult.status))}</strong><span>${escape(lastResult.label)}</span></button>` : ''}`;
    } else if (panelTab === 'devices') {
      body = __PANEL_PROFILE__ ? renderInstalledDevices() : `<div class="p-body p-controller-list" data-scroll-list="controllers">${c.targets.map(t => { const r = runtime[t.id]; return `<button data-action="device-detail" data-id="${t.id}" class="p-device"><span><span class="p-device-name">${escape(t.name)}</span><small>${`${M.connectionState(r, performance.now()) === 'Online' ? '' : L.text("Last known: ")}${escape(r.media ? friendlyMedia(r.media) : L.message(r.mode))} · ${r.pixels}% ${L.html("pixels")}`}</small></span><span class="p-device-status ${M.connectionState(r, performance.now()).toLowerCase()}">${L.message(M.connectionState(r, performance.now()))}<small>${M.connectionState(r, performance.now()) === 'Online' ? escape(L.message(r.result)) : L.text("Last known state")}</small></span></button>`; }).join('')}</div>`;
    } else if (panelTab === 'intensity') {
      if (!M.members(c, panelTarget).length) panelTarget = c.targets[0].id;
      normalizeOutput(c);
      body = `<div class="p-body p-controls p-intensity"><div class="p-two p-target-row"><div class="p-control-field"><span>${L.html("Target")}</span>${panelTargetControl(c)}</div><label class="p-control-field"><span>${L.html("Output")}</span><select id="panel-output" aria-label="${L.text("Output")}">${intensityOptions(c)}</select></label></div><div class="p-level-readback"><div class="p-value" id="p-requested">${L.percent(selectedLevel)}</div><div class="p-subvalue">${escape(panelIntensitySummary(c))}</div></div><input type="range" id="panel-level" aria-label="${L.html("Requested lighting intensity")}" min="0" max="100" value="${selectedLevel}" ${previewDraft ? 'disabled' : ''}><div class="p-actions"><button data-action="intensity-apply" class="p-primary" ${previewDraft ? 'disabled' : ''}>${L.html("Set override")}</button><button data-action="intensity-release" ${previewDraft ? 'disabled' : ''}>${L.html("Release override")}</button></div></div>`;
    } else if (panelTab === 'power') {
      if (!c.targets.some(t => t.id === monitorTarget)) monitorTarget = c.targets[0].id;
      body = `<div class="p-body p-power"><select data-monitor-target aria-label="${L.text("Controller")}">${c.targets.map(t => option(t.id, t.name, monitorTarget)).join('')}</select>${monitoringBody(monitorTarget)}</div>`;
    } else if (__PANEL_PROFILE__) {
      body = installedMore();
    } else {
      const canLock=M.displaySettings(c.display).lock.enabled&&!!passcodeRecord;
      body = `<div class="p-body p-venue-more"><div class="p-more-actions"><button data-action="panel-sleep">${icon('moon')}<span>${L.html("Sleep screen")}</span></button>${canLock?`<button data-action="panel-lock">${icon('lock')}<span>${L.html("Lock screen")}</span></button>`:''}</div><button class="p-web-card" data-action="panel-web-access"><span class="p-web-card-label">${L.html("Configure in browser")}</span><small>${L.html("Web access code")}</small>${icon('chevron-right')}</button><div class="p-more-secondary"><button data-action="panel-admin" ${previewDraft?'disabled':''}>${icon('cog')}<span>${L.html("Admin settings")}<small>${L.html("Passcode protected")}</small></span>${icon('chevron-right')}</button>${c.targets.length===1&&M.displaySettings(c.display).powerPageEnabled&&M.profiles[c.targets[0].id].pwrOut?`<button data-action="device-power" data-id="${c.targets[0].id}">${icon('list')}<span>${L.html("Power & fuses")}</span>${icon('chevron-right')}</button>`:''}${lastResult?`<button data-action="results">${icon('list')}<span>${L.html("Last action")}</span>${icon('chevron-right')}</button>`:''}</div></div>`;
    }
    if (panelTab === 'colour') body = __PANEL_PROFILE__ ? '<div data-installed-colour="panel"></div>' : renderColourPage(c);
    const mediaVisible = M.commandVisible(c,"scene") || M.commandVisible(c,"playlist");
    if (__PANEL_PROFILE__ && panelTab === 'cues') body = body.replace('class="p-cues"', 'class="p-cues p-favourites"');

    if (!__PANEL_PROFILE__ && panelTab === 'cues') body = `<div class="p-home-shortcuts"><button data-action="panel-browse" data-id="cues" ${!mediaVisible ? `disabled title="${L.html('All output controls are hidden.')}"` : ''}>${icon('list')}<span>${L.html('Browse scenes')}</span></button><button data-action="${c.targets.length > 1 ? 'panel-areas' : 'panel-levels'}" data-id="area" ${c.targets.length === 1 && !allowedTabs.some(t => t[0] === 'intensity') ? `disabled title="${L.html('No visible intensity output is available.')}"` : ''}>${icon(c.targets.length > 1 ? 'th-large' : 'sliders-h')}<span>${L.html(c.targets.length > 1 ? 'Areas & groups' : 'Adjust intensity')}</span></button></div>` + body.replace('class="p-cues"','class="p-cues p-favourites"');
    if (panelTab === 'scenes') body = __PANEL_PROFILE__ ? renderInstalledMedia() :
      mediaVisible ? `<div class="p-body p-controls p-media p-scene-browser">${mediaControls(c,true)}</div>` : `<div class="p-body"><p class="p-empty">${L.html('All output controls are hidden.')}<br>${L.html('Use web Visibility settings to restore them.')}</p></div>`;
    if (panelTab === 'areas') body = panelAreas(c);
    if (panelTab === 'area') body = panelArea(c);
    if (panelTab === 'intensity') {
      const tabs = `<div class="p-control-tabs" style="grid-template-columns:repeat(${Math.max(1, allowedTabs.length)},1fr)">${allowedTabs.map(([id, label]) => `<button data-action="control-tab" data-id="${id}" aria-pressed="${controlTab === id}" class="${controlTab === id ? 'active' : ''}">${L.html(label)}</button>`).join('')}</div>`;
      if (!allowedTabs.length) body = `<div class="p-body"><p class="p-empty">${L.html("All output controls are hidden.")}<br>${L.html("Use web Visibility settings to restore them.")}</p></div>`;
      else if (controlTab === 'media') body = `<div class="p-body p-controls p-media">${tabs}${mediaControls(c, true)}</div>`;
      else if (controlTab !== 'intensity') {
        const modes = M.members(c,panelTarget).map(id => runtime[id].mode), summary = [...new Set(modes)].map(mode => `${modes.filter(m => m === mode).length} ${mode}`).join(' · ');
        body = `<div class="p-body p-controls p-live">${tabs}${panelTargetControl(c)}<div class="p-live-summary"><strong>${L.html("{0} controller(s) selected",M.members(c,panelTarget).length)}</strong><p>${escape(summary)}</p><small>${L.html("Intensity settings are preserved.")}</small></div><button data-action="controls-live" class="p-primary" ${previewDraft ? 'disabled' : ''}>${L.html("Return to Live")}</button></div>`;
      }
      else body = body.replace(`<div class="p-body p-controls p-intensity">`, `<div class="p-body p-controls p-intensity">${tabs}`);
    }
    const back = panelTab === 'areas' ? panelPickerBack : panelTab === 'scenes' ? panelBrowseBack : 'cues';
    const nested = ['areas','area',"scenes"].includes(panelTab);
    const navigation = `<nav class="p-nav" aria-label="${L.html("Panel navigation")}">${[['cues', 'th-large', L.text("Cues")], ...((__PANEL_PROFILE__ ? hasInstalledDevices : c.targets.length > 1) ? [['devices', 'server', L.text("Devices")]] : []), [__PANEL_PROFILE__ ? 'scenes' : 'intensity', 'sliders-h', L.text("Controls")], ...(M.displaySettings(c.display).colourPageEnabled && (__PANEL_PROFILE__ || M.commandVisible(c, 'colour')) ? [['colour', 'palette', L.text("Colour")]] : []), ['more', 'cog', L.text("More")]].map(([id, image, name]) => {
      const active = panelTab === id || (!__PANEL_PROFILE__ && id === 'intensity' && ['areas', 'area', 'scenes'].includes(panelTab)) || (id === 'devices' && panelTab === 'power');
      return `<button data-action="panel-tab" data-id="${id}" class="${active ? 'active' : ''}" aria-pressed="${active}">${icon(image)}${name}</button>`;
    }).join('')}</nav>`;
    const header = __PANEL_PROFILE__ ? `<div class="p-header">${panelTab === 'cues' ? ((previewDraft?logoDraftURL:logoURL) ? `<img class="p-brand p-customer-logo" src="${escape(previewDraft?logoDraftURL:logoURL)}" alt="${L.html('Custom logo')}">` : brandLogo('#FFFFFF')) : '<h3>' + escape(title) + '</h3>'}${panelTab === 'scenes' ? `<button class="p-header-refresh" disabled aria-label="${L.html('Refresh')}">${icon('replay')}</button>` : ''}${['more', 'devices', 'scenes'].includes(panelTab) ? `<button data-action="${panelTab === 'scenes' && installedMedia.fromDevices && hasInstalledDevices ? 'preview-devices-return' : 'panel-tab'}" data-id="cues">${L.html('Back')}</button>` : ''}</div>${panelTab === 'cues' ? `<h3 class="p-installed-page-name">${escape(title)}</h3>` : ''}` :
      `<div class="p-header ${nested ? 'p-nested-header' : ''}">${nested ? `<button data-action="panel-back" data-id="${escape(back)}" aria-label="${L.html('Back')}">${icon('chevron-right','turn-back')}</button>` : ''}<h3>${escape(title)}</h3><span class="p-count">${previewDraft ? L.text("DRAFT") : `<i class="status-dot ${online < c.targets.length ? 'warn' : ''}"></i>${online}/${c.targets.length} ${L.html("online")}`}</span></div>`;
    setPanelMarkup(`${header}${body}${navigation}${panelOverlay(c)}`);
    cuePageDirection = 0;
    presentPanel(previous);
    for (const child of $<HTMLElement>('#panel-screen')!.children) (child as HTMLElement).inert = (boot.active || locked || asleep || showSplash || !!panelModal) && !child.classList.contains('p-modal');
    const brightness = .55 + c.display.brightness * .0045;
    screen.style.filter = __PANEL_PROFILE__ ? `brightness(var(--preview-backlight, ${brightness}))` :
      `brightness(${asleep ? .9 : brightness})`;
    if (__PANEL_PROFILE__) syncInstalledBacklight();
    $<HTMLElement>('#last-result')!.innerHTML = lastResult ? `<strong>${escape(lastResult.label)}</strong> · ${escape(L.message(lastResult.status))}<br>${lastResult.results.map(r => `${escape(r.name)}: ${escape(L.message(r.status))}`).join(' · ')}<br><button data-action="results">${L.html("View member results")}</button>` : L.text(__PANEL_PROFILE__ ? "No action yet" : "No simulated actions yet.");
    applyOperatorVisibility(c);
    scalePanel(); notifyWorkspace();
  }
  function networkKeypad(field = false) {
    return `<div class="p-keypad p-network-keypad">${['1','2','3','4','5','6','7','8','9',field ? '.' : 'clear','0','backspace'].map(key => `<button data-action="panel-net-key" data-id="${key}" ${adminBusy || !field && performance.now() < adminCooldown ? 'disabled' : ''} aria-label="${key === 'backspace' ? L.text("Delete last character") : key === 'clear' ? L.text("Clear code") : key}">${key === 'backspace' ? '⌫' : key === 'clear' ? L.text('Clear') : key}</button>`).join('')}</div>`;
  }
  function panelNetworkOverlay() {
    const m = panelModal;
    if (!m || !['network','admin'].includes(m.type)) return '';
    if(m.type==='admin'&&m.view!=='pin'&&adminActive())return localCueOverlay();
    if (m.view !== 'pin' && !adminActive()) return `<div class="p-modal p-network"><h3>${L.html("Admin session ended")}</h3><button data-action="panel-net-relogin">${L.html("Sign in again")}</button><button data-action="panel-net-close">${L.html("Close")}</button></div>`;
    if (m.view === 'pin') return `<div class="p-modal p-network p-network-pin"><h3>${L.text("Administrator")}</h3><p>${L.html("Same passcode as the web interface")}</p><input class="p-net-entry" type="password" readonly value="${m.pin || ''}" aria-label="${L.html("Admin passcode")}">${networkKeypad()}<p class="p-net-error ${m.error || performance.now() < adminCooldown ? 'has-error' : ''}" role="status">${performance.now() < adminCooldown ? L.text("Wait 30 seconds before trying again.") : escape(L.message(m.error || ''))}</p><div class="p-actions"><button data-action="panel-net-close">${L.text("Cancel")}</button><button data-action="panel-net-login" class="p-primary" ${adminBusy || performance.now() < adminCooldown || (m.pin || '').length < 4 ? 'disabled' : ''}>${adminBusy ? L.text("Checking...") : L.text("Unlock")}</button></div></div>`;
    if (m.view === 'field') return `<div class="p-modal p-network p-network-field"><h3>${{ip:L.text("Static IP address"),mask:L.text("Subnet mask"),gateway:L.text("Gateway (optional)"),dns:L.text("DNS (optional)")}[m.field!]}</h3><div class="p-net-octets" role="group" aria-label="${L.html("Network address entry")}">${Array.from({length:4},(_,index)=>`<button class="p-net-entry" data-action="panel-net-octet" data-id="${index}" aria-label="${L.html('Octet {0}',index+1)}" aria-pressed="${index===(m.octet??0)}" aria-invalid="${!!m.error}" aria-describedby="panel-network-error">${escape((m.value||'').split('.')[index]||'')}</button>${index<3?'<span aria-hidden="true">.</span>':''}`).join('')}</div>${networkKeypad(true)}<p id="panel-network-error" class="p-net-error ${m.error ? 'has-error' : ''}" role="status">${escape(L.message(m.error || L.text("Enter digits and dots.")))}</p><div class="p-actions"><button data-action="panel-net-field-cancel">${L.text("Cancel")}</button><button data-action="panel-net-clear">${L.text("Clear")}</button><button data-action="panel-net-done" class="p-primary">${L.html("Done")}</button></div></div>`;
    if (m.view === 'confirm') {
      const a = M.networkView(candidate || network,automaticSource);
      return `<div class="p-modal p-network p-network-confirm"><h3>${L.text("Keep network settings?")}</h3><div class="p-net-address"><strong>${escape(a.ip)}</strong><span>${L.html("Subnet {0}",escape(a.mask))}<br>${L.html("{0} · simulated",a.method)}</span></div><strong id="panel-network-count">${m.remaining}s</strong><p>${L.text("Keep these settings, or restore the previous network when the timer expires.")}</p><div class="p-actions"><button data-action="network-rollback">${L.html("Roll back")}</button><button data-action="network-keep" class="p-primary">${L.html("Keep settings")}</button></div></div>`;
    }
    const routing = m.view === 'routing', p = networkDraft.ethernet;
    return `<div class="p-modal p-network p-network-settings"><h3>${routing ? L.text("Routing (optional)") : L.text("Panel networking")}</h3>${routing ? `<p>${L.html("Gateway and DNS may be blank for local operation.")}</p>` : `<div class="p-actions"><button data-action="panel-net-mode" data-id="dhcp" aria-pressed="${p.mode === 'dhcp'}" class="${p.mode === 'dhcp' ? 'p-primary' : ''}">${L.text("Automatic")}</button><button data-action="panel-net-mode" data-id="static" aria-pressed="${p.mode === 'static'}" class="${p.mode === 'static' ? 'p-primary' : ''}">${L.html("Static IP")}</button></div>`}${(routing ? [['gateway',L.text("Gateway")],['dns',"DNS"]] : [['ip',L.text("IP address")],['mask',L.text("Subnet mask")]]).map(([key,name]) => `<button class="p-net-field-button" data-action="panel-net-field" data-id="${key}" ${p.mode !== 'static' ? 'disabled' : ''}><span>${name}</span><strong>${escape(p.mode === 'static' ? p[key as NetworkField] || L.text("Not set") : M.networkView(networkDraft,automaticSource)[key as NetworkField])}</strong></button>`).join('')}${routing ? `<p>${L.html("Other setup and admin code changes use the web interface.")}</p>` : `<button data-action="panel-net-routing" ${p.mode !== 'static' ? 'disabled' : ''}>${L.html("Gateway / DNS")}</button>`}<p class="p-net-error ${m.error && !/confirmed|restored/i.test(m.error) ? 'has-error' : ''}" role="status">${escape(L.message(m.error || (p.mode === 'dhcp' ? L.text("Automatic uses DHCP with AutoIP fallback.") : L.text("Unapplied network draft."))))}</p><div class="p-actions"><button data-action="${routing ? 'panel-net-back' : 'panel-net-close'}">${routing ? L.text("Back") : L.text('Cancel / close')}</button>${routing ? '' : `<button data-action="panel-net-apply" class="p-primary">${L.html("Apply network")}</button>`}</div></div>`;
  }
  function panelOverlay(c: Config) {
    const settings = M.displaySettings(c.display), a = settings.appearance;
    const image = (place: string) => a.image && !bootAssetsUnavailable.has(a.image) && [place, 'both'].includes(a.imageUse) ? `<img class="p-wallpaper" src="${a.image}" alt="" style="object-fit:${a.fit}">` : '<div class="p-setup-backdrop" aria-hidden="true"></div>';
    if (boot.active) {
      const t = (welcomeTheme(a, 'splash', 'startup'))!;
      return `<div class="p-modal p-welcome p-startup ${boot.leaving ? 'p-startup-leaving' : ''}" style="--welcome-ink:${t.ink};--welcome-backing:${t.backing}" aria-label="${L.html("Panel starting up")}">${image('splash')}<div class="p-welcome-content"><div class="p-boot-brand" style="background:${t.logoBacking}">${brandLogo(t.logoInk)}</div><div class="p-boot-status" style="background:${t.backing};color:${t.ink}"><p role="status">${escape(L.message(boot.error || boot.status))}</p><div class="p-boot-progress" role="progressbar" aria-label="${L.html("Local startup preparation")}" aria-valuemin="0" aria-valuemax="5" aria-valuenow="${boot.completed}"><i style="width:${boot.completed * 20}%"></i></div>${boot.error ? `<button data-action="boot-retry">${L.html("Try again")}</button>` : ''}</div></div></div>`;
    }
    if (asleep && !showSplash && panelProfileSession?.screensaverAvailable) {
      const mode = screensaver?.mode ?? 0;
      const src = mode === 0 ? labsScreensaver : mode === 2 ? screensaverURL : '';
      return `<div class="p-modal p-wake p-wake-artwork" role="button" tabindex="0" aria-label="${L.html('Touch to wake')}">${src ? `<img src="${escape(src)}" alt="">` : ''}</div>`;
    }
    if (showSplash || asleep) {
      const place = showSplash ? 'splash' : 'wake', t = (welcomeTheme(a, place))!;
      const brand = `<div class="p-welcome-brand" style="background:${t.logoBacking}">${brandLogo(t.logoInk)}</div>`;
      return `<div class="p-modal p-welcome ${showSplash ? '' : 'p-wake'}" ${showSplash ? '' : `role="button" tabindex="0" aria-label="${escape(a.wakeTitle)}"`} style="--welcome-ink:${t.ink};--welcome-backing:${t.backing}">${image(place)}<div class="p-welcome-content">${brand}<div class="p-welcome-prompt"><h3>${showSplash ? L.text("Touch Panel") : escape(a.wakeTitle)}</h3>${!showSplash && locked && settings.lock.enabled ? `<p>${L.html("Passcode required to unlock")}</p>` : ''}</div>${showSplash ? `<button data-action="splash-dismiss">${L.text("Continue")}</button>` : ''}</div></div>`;
    }
    if (locked && settings.lock.enabled) return `<div class="p-modal p-passcode">${brandLogo('#FFFFFF')}<h3>${L.html("Unlock panel")}</h3><p>${!passcodeRecord || reEnroll ? L.text("Set a passcode in web Display settings and save.") : L.text("Enter your passcode")}</p><input class="p-pin-entry" type="password" readonly value="${enteredPasscode}" aria-label="${L.html("Entered passcode")}"><div class="p-keypad">${['1','2','3','4','5','6','7','8','9','clear','0','backspace'].map(key => `<button data-action="pin-key" data-id="${key}" ${verifying || performance.now() < cooldownUntil ? 'disabled' : ''} aria-label="${key === 'backspace' ? L.text("Delete last digit") : key === 'clear' ? L.text("Clear passcode") : key}">${key === 'backspace' ? '⌫' : key === 'clear' ? L.text("Clear") : key}</button>`).join('')}</div><p class="p-unlock-error" role="status">${performance.now() < cooldownUntil ? L.text("Too many attempts. Wait 30 seconds.") : escape(L.message(unlockError))}</p><button data-action="pin-unlock" class="p-primary" ${verifying || !passcodeRecord || enteredPasscode.length < 4 || performance.now() < cooldownUntil ? 'disabled' : ''}>${verifying ? L.text("Checking...") : L.text("Unlock")}</button></div>`;
    if (locked) return `<div class="p-modal"><h3>${L.html("Touch controls locked")}</h3><p>${L.html("This is a local touch lock.")}</p><button data-action="panel-unlock">${L.html("Unlock preview")}</button></div>`;
    if (!panelModal) return '';
    if (__PANEL_PROFILE__ && panelModal.type === 'installed-media-output') {
      const target = installedMediaControllers().find(controller => controller.mac === installedMedia.mac);
      const snapshot = installedMediaInspection()?.status;
      const mode = snapshot?.mode;
      const modeText = mode ? L.text('Last read: {0}',L.text(snapshot?.operation === 'Blank' ? 'Playback (Blank)' : {live:'Live',playback:'Playback',record:'Record',testData:'Test data'}[mode])) :
        L.text('Mode unavailable. Verify in PixLites.');
      return `<div class="p-modal p-installed-output"><h3>${L.html("Output controls")}</h3><button class="p-sheet-back" data-action="panel-cancel">${L.html("Back")}</button>
        ${target ? `<p class="p-output-target">${escape(target.model)}</p>` : ''}
        <p class="p-output-mode" role="status">${escape(modeText)}</p>
        <div class="p-actions p-output-mode-actions"><button disabled>${L.html("Blank")}</button><button disabled>${L.html("Return to Live")}</button></div>
        <div class="p-actions p-output-pages"><button data-action="preview-media-intensity" ${target ? '' : 'disabled'}>${L.html("Intensity")}</button>
        ${M.displaySettings(c.display).powerPageEnabled && installedMediaInspection()?.power ? `<button data-action="preview-media-power">${L.html("Power & fuses")}</button>` : ''}</div>
        <div class="p-actions p-output-footer"><button disabled>${L.html("Refresh")}</button>
        <button data-action="preview-media-diagnostics" ${target ? '' : 'disabled'}>${L.html("Diagnostics")}</button></div></div>`;
    }
    if (__PANEL_PROFILE__ && panelModal.type === 'installed-media-power') {
      return `<div class="p-modal p-installed-power"><h3>${L.html("Power & fuses")}</h3><button class="p-sheet-back" data-action="panel-cancel">${L.html("Back")}</button>
        ${installedPowerReadings()}<div class="p-actions"><button disabled>${L.html("Refresh")}</button>
        </div></div>`;
    }
    if (__PANEL_PROFILE__ && panelModal.type === 'installed-media-intensity') {
      return `<div class="p-modal p-intensity-controls"><h3>${L.html("Intensity")}</h3>
        <button class="p-intensity-back" data-action="panel-cancel">${L.html("Back")}</button>
        <div data-installed-intensity="panel"></div></div>`;
    }
    if (__PANEL_PROFILE__ && panelModal.type === 'installed-media-diagnostics') {
      const target = installedMediaControllers().find(controller => controller.mac === installedMedia.mac);
      const statistics = installedMediaInspection()?.statistics;
      return `<div class="p-modal p-installed-diagnostics"><h3>${L.html("Diagnostics")}</h3><button class="p-sheet-back" data-action="panel-cancel">${L.html("Back")}</button>
        ${target ? `<p>${L.html("Saved address")} <strong>${escape(target.ip)}</strong></p>` : ''}
        <p role="status">${L.html(statistics ? 'Last read statistics' : 'Verify in PixLites to preview diagnostics.')}</p>
        <dl>${installedDiagnosticRows(statistics).map(([label, value]) => `<div><dt>${escape(label)}</dt><dd>${escape(value)}</dd></div>`).join('')}</dl>
        <div class="p-actions"><button disabled>${L.html("Refresh")}</button></div></div>`;
    }
    if (__PANEL_PROFILE__ && panelModal.type === 'installed-last-action') {
      const {message, label, targets, value, memberResults} = panelModal;
      // Keep each controller and its readback together on the fixed-size panel.
      const pages = panelTextPages([L.message(message || 'Reading the panel last action'),targets,
        !memberResults && L.message(label),!memberResults && value].filter(Boolean).join('\n\n'));
      memberResults?.forEach((member,index)=>pages.push(...panelTextPages([
        `${L.number(index+1)}. ${member.model} (${member.address})`,L.message(member.action),
        friendlyMedia(member.file),L.message(member.outcome)].filter(Boolean).join('\n'))));
      panelModal.page = Math.min(Number(panelModal.page) || 0,pages.length-1);
      return `<div class="p-modal p-confirmation"><h3>${L.html("Last action")}</h3>
        <p class="confirmation-message" role="status">${escape(pages[panelModal.page])}</p>${panelPager('installed-result-page',panelModal.page,pages.length)}
        <button data-action="panel-cancel">${L.html("Back")}</button></div>`;
    }
    if (__PANEL_PROFILE__ && (panelModal.type === 'access' || panelModal.type === 'admin')) {
      const access = panelModal.type === 'access';
      return `<div class="p-modal p-web-access"><h3>${L.html(access ? 'Configure in browser' : 'Admin settings')}</h3>
        ${access ? `<p><strong>${escape(location.origin)}</strong></p>` : ''}
        <p>${L.html(access ? 'View the setup code on the physical panel.' : 'Use Admin settings on the physical panel.')}</p>
        <button data-action="panel-cancel">${L.html('Back')}</button></div>`;
    }
    if (panelModal.type === 'media-options') {
      const repeat = __PANEL_PROFILE__ ? installedMedia.repeat : mediaRepeat;
      return `<div class="p-modal p-repeat-settings"><h3>${L.html("Repeat")}</h3>${__PANEL_PROFILE__ ? `<p>${escape(friendlyMedia(installedMedia.file))}</p>` : ''}<div class="p-repeat-choices">${['loop','once'].map(value=>`<button data-action="media-repeat-choice" data-id="${value}" aria-pressed="${repeat===value}"><span>${L.html(value==='loop'?'Loop':'Play once')}</span>${repeat===value?'<span aria-hidden="true">✓</span>':''}</button>`).join('')}</div><button class="p-sheet-back" data-action="panel-cancel">${L.html("Back")}</button></div>`;
    }
    if(panelModal.type==='access')return `<div class="p-modal p-web-access"><h3>${L.html("Configure in browser")}</h3><p>${L.html("Connect to")}<br><strong>${L.html("http://{0}", escape(M.networkView(network,automaticSource).ip))}</strong></p>${canRevealSetupCode()?panelModal.value==='revealed'&&(panelModal.remaining||0)>performance.now()?codeNotice():`<button data-action="panel-reveal-code">${L.html("Show setup code")}</button>`:`<p>${L.html("Use your configured admin passcode.")}</p>`}<button class="p-sheet-back" data-action="panel-cancel">${L.text("Back")}</button></div>`;
    if (!__PANEL_PROFILE__ && ['network','admin'].includes(panelModal.type)) return panelNetworkOverlay();
    if (panelModal.type === 'protected') {
      const pages = panelTextPages(panelModal.message + '\n\n' + panelModal.label + '\n' + L.text('{0} controller(s): {1}',L.number(panelModal.count!),panelModal.targets));
      panelModal.page = Math.min((panelModal.page as number) || 0,pages.length - 1);
      return `<div class="p-modal p-confirmation"><h3>${L.text("Are you sure?")}</h3><p class="confirmation-message">${escape(pages[panelModal.page])}</p>${panelPager('confirmation-page',panelModal.page,pages.length)}<p class="p-faint">${L.html("Confirm within 30 seconds.")}</p><div class="p-actions"><button data-action="panel-cancel">${L.text("Cancel")}</button><button data-action="${panelModal.confirmAction}" class="p-primary">${L.text("Confirm")}</button></div></div>`;
    }
    if (panelModal.type === 'device') {
      const t = (c.targets.find(t => t.id === (panelModal)!.id))!, r = runtime[t.id];
      return `<div class="p-modal p-device-detail"><h3>${escape(t.name)}</h3><p>${`${escape(L.message(r.mode))} · ${r.pixels}% ${L.html("pixels")}`}<br>${L.message(M.connectionState(r, performance.now()))}${M.connectionState(r, performance.now()) === 'Online' ? '' : L.text(" · Last known state")}</p><div class="p-actions"><button data-action="device-media" data-id="${t.id}">${L.text("Play")}</button><button data-action="device-intensity" data-id="${t.id}">${L.text("Intensity")}</button><button data-action="device-colour" data-id="${t.id}">${L.text("Colour")}</button></div><button data-action="device-live" data-id="${t.id}" ${previewDraft ? 'disabled' : ''}>${L.html("Return to Live")}</button>${M.displaySettings(c.display).powerPageEnabled && M.profiles[t.id].pwrOut ? `<button data-action="device-power" data-id="${t.id}">${L.html("Power & fuses")}</button>` : `<p class="p-faint">${L.html("Powered-output monitoring unavailable.")}</p>`}<button data-action="panel-cancel">${L.text("Back")}</button></div>`;
    }
    const results = lastResult?.results || []; resultPage = Math.min(resultPage,Math.max(0,results.length - 1));
    const member = results[resultPage];
    return `<div class="p-modal p-member-results"><h3>${escape(lastResult?.label || L.text("No action yet"))}</h3><p>${L.text("{0} · simulated results", escape(lastResult?.status || L.text("Choose a cue to see results.")))}</p>${member ? `<div class="p-result"><span>${escape(member.name)}<small>${escape(member.detail || '')}</small></span><strong>${escape(L.message(member.status))}</strong></div>` : ''}${panelPager('result-page',resultPage,results.length)}<button data-action="panel-cancel">${L.text("Back")}</button></div>`;
  }
  const hexBytes = (bytes: Uint8Array<ArrayBuffer>) => [...bytes].map(v => v.toString(16).padStart(2, '0')).join('');
  async function derivePasscode(pin: string, salt: string) {
    if (!window.crypto?.subtle) throw Error('This browser cannot store a passcode verifier. Use the loopback preview in a current browser.');
    const key = await crypto.subtle.importKey('raw', new TextEncoder().encode(pin), 'PBKDF2', false, ['deriveBits']);
    const bits = await crypto.subtle.deriveBits({ name: 'PBKDF2', salt: Uint8Array.from(salt.match(/../g)!, h => parseInt(h, 16)), iterations: 100000, hash: 'SHA-256' }, key, 256);
    return hexBytes(new Uint8Array(bits));
  }
  function adminActive() { return !!(__PANEL_PROFILE__ ? panelProfileSession : adminRecord) && performance.now() < adminUntil; }
  function endAdmin(message = '') {
    screensaverRequest?.abort();
    screensaverRequest = null;
    screensaverBusy = false;
    screensaverError = '';
    acceptScreensaver(null);
    screensaver = undefined;
    installedServices.clear();
    installedOsc?.clear();
    identifyRequest?.abort(); identifyRequest=null; identifyMessage=''; identifyFailed=false;
    ++logoEpoch;logoDraft=logoRecord;logoDraftURL=logoURL;logoBusy=false;
    if (__PANEL_PROFILE__) {
      demoEnabled = demoBusy = false; demoCue = '';
      clearObservations();
      clearInstalledAction();
      ethernetRequest?.abort();
      ethernetRequest = null; installedEthernet = null; ethernetFailed = false;
      installedNetworkDraft = null; installedNetworkChange = null; installedNetworkError = ''; installedNetworkUncertain = false;
      installedAdar = null; adarDraft = null; adarError = ''; adarUncertain = false;
      if (networkCountdown) clearInterval(networkCountdown);
      networkCountdown = null;
      installedFirmware.request?.abort();
      Object.assign(installedFirmware, {request: null, status: undefined, file: null, stage: null, expected: firmwareExpectation(), error: ''});
      const dialog = $<HTMLDialogElement>('#web-dialog')!;
      if (dialog.querySelector('[data-action="operator-lock-save"], [data-operator-lock-loading]')) {
        dialog.close();
        dialog.replaceChildren();
      }
      if (panelPlay) closePanelPlay();
      panelProfileSession = null;
      panelControllerDraft = [];
      panelGroupDraft = [];
      panelVerifying = false;
      panelVerification = null;
      panelMediaCatalogues.clear(); panelCueReads.clear();
      panelPlayMessage = '';
      panelDiscovery = null;
      panelDiscoveryBusy = false;
      panelDiscoveryError = '';
      // Session boundaries discard edits rather than carrying them into a new sign-in.
      draft = M.clone(saved);
      previewDraft = false;
      panelDraftConflict = false;
      pendingPasscode = pendingConfirm = '';
      reEnroll = false;
    }
    adminEpoch++; paletteEpoch++; assetEpoch++; cancelProtected(); adminUntil = 0; adminBusy = false; adminError = message;
    if (firmware.loading) { firmwareEpoch++; firmware = { ...firmwareDefaults(), scenario: firmware.scenario }; }
    if (candidate) finishNetwork(false);
    networkDraft = M.clone(network);
    if (['network','admin'].includes(panelModal?.type!)) panelModal = { type:(panelModal)!.type, view:'pin',pin:'',error:message };
    errors=[]; render();
  }
  function requireAdmin() {
    if (adminActive()) { adminUntil = performance.now() + ADMIN_IDLE_MS; return true; }
    endAdmin('Enter the shared admin passcode.');
    toast('Administrator access required.'); return false;
  }
  function checkAdminExpiry() {
    if (adminUntil && !adminActive()) endAdmin('Admin session expired. Sign in again. Unconfirmed changes were discarded.');
    if (adminCooldown && performance.now() >= adminCooldown) { adminCooldown = 0; adminError = ''; render(); }
  }
  async function authenticateAdmin(action: string, panelPin: string | null = null) {
    if (adminBusy || performance.now() < adminCooldown) return;
    const changing = action === 'admin-change', login = action === 'admin-login';
    if (changing && !requireAdmin()) return;
    if (action === 'admin-setup' && (adminRecord||!isSimulator)) return;
    const pin = panelPin === null ? $<HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement>(login ? '#admin-login' : '#admin-new')?.value || '' : panelPin;
    if (__PANEL_PROFILE__) {
      if (changing && panelProfileSession) {
        if (!validPanelCode(pin) || pin.length > 8 || pin === panelProfileSession.code || pin !== $<HTMLInputElement>('#admin-confirm')?.value) {
          adminError = 'Enter and confirm a different passcode of six to eight digits.';
          render();
          return;
        }
        const epoch = adminEpoch, current = panelProfileSession.code;
        adminBusy = true; adminError = ''; render();
        try {
          await changePanelCode(current, pin);
          if (epoch === adminEpoch) { endAdmin(); toast('Passcode changed. Sign in with the new code.'); }
        } catch {
          if (epoch === adminEpoch) endAdmin('The panel did not confirm the passcode change. Sign in before trying again.');
        }
        return;
      }
      if (!login) return;
      const epoch = adminEpoch, original = saved;
      const keepDraft = dirty();
      adminBusy = true; adminError = ''; render();
      try {
        const session = await openPanelProfile(pin, M.defaults());
        if (epoch !== adminEpoch || original !== saved) return;
        clearInstalledAction();
        clearObservations();
        panelProfileSession = session;
        panelControllerDraft = [...session.profile.controllers];
        panelGroupDraft = M.clone(session.profile.groups ?? []);
        panelVerification = null;
        panelMediaCatalogues.clear(); panelCueReads.clear();
        const layout=M.defaults();layout.display.language=L.current();
        saved = applyPanelProfile(layout, session.profile);
        panelDraftConflict = keepDraft && (panelDraftConflict || original.revision !== saved.revision);
        if (keepDraft) draft.revision = saved.revision;
        else draft = M.clone(saved);
        panelPage = saved.display.home;
        if (!draft.pages.some(page => page.id === editorPage)) editorPage = draft.pages[0].id;
        adminUntil = performance.now() + ADMIN_IDLE_MS;
        void loadScreensaver();
        if (panelPin !== null && panelModal?.type === 'admin') panelModal.view = 'home';
      } catch (error) { if (epoch === adminEpoch) adminError = (error as Error).message; }
      finally { if (epoch === adminEpoch) { adminBusy = false; render(); } }
      return;
    }
    const confirm = $<HTMLInputElement>('#admin-confirm')?.value || '';
    if (!/^\d{4,8}$/.test(pin) || !login && pin !== confirm) { adminError = login ? 'Enter a 4 to 8 digit admin passcode.' : 'Enter matching admin passcodes of 4 to 8 digits.'; render(); return; }
    const epoch = adminEpoch, record = adminRecord;
    adminBusy = true; adminError = ''; render();
    try {
      const salt = login && record ? record.salt : hexBytes(crypto.getRandomValues(new Uint8Array(16)));
      const hash = await derivePasscode(pin, salt);
      if (epoch !== adminEpoch) return;
      if (changing && !adminActive()) { endAdmin('Admin session expired. Sign in again.'); return; }
      if (login && (record ? hash !== record.hash : pin !== initialAdminCode)) {

        adminError = 'Incorrect admin passcode.';
      } else {
        if (!login || !record) { adminRecord = { version: 1, salt, hash }; adminInitial = login && adminInitial; if(!adminInitial)initialAdminCode=''; persist(true); }
        adminUntil = performance.now() + ADMIN_IDLE_MS; adminCooldown = 0;
        addLog(login ? 'Administrator signed in (simulation).' : 'Administrator passcode saved (simulation).');
      }
    } catch (error) { if (epoch === adminEpoch) adminError = (error as Error).message; }
    finally { if (epoch === adminEpoch) { adminBusy = false; if (panelPin !== null && ['network','admin'].includes(panelModal?.type!)) { (panelModal)!.view = adminActive() ? (panelModal)!.type==='admin'?'home':'settings' : 'pin'; (panelModal)!.pin = ''; (panelModal)!.error = adminError; } render(); } }
  }
  function beginSave() {
    saving = true;
    $<HTMLElement>('#editor').inert = true;
    $<HTMLElement>('#sidebar').inert = true;
    for (const button of document.querySelectorAll<HTMLButtonElement>('[data-action="save"],[data-action="discard"]')) button.disabled = true;
    notifyWorkspace();
  }
  async function saveConfiguration() {
    if (saving || (__PANEL_PROFILE__ && (panelVerifying || panelPlaying))) return;
    if (firmwareBusy()) return toast('Wait for the update simulation to finish.');
    cancelProtected();
    const epoch = adminEpoch, original = saved, assets = assetEpoch;
    const candidateConfig = M.clone(draft), lock = M.displaySettings(candidateConfig.display).lock;
    if (__PANEL_PROFILE__) {
      if (!requireAdmin() || !panelProfileSession) return;
      if (panelDraftConflict) return toast('The panel changed while you were signed out. Review or discard the old draft before saving.');
      // The panel codec validates native bindings. The mock validator still checks the remaining draft fields.
      errors = M.validateConfig({...candidateConfig, pages: candidateConfig.pages.map(page => ({
        ...page, cues: page.cues.filter(cue => !isCustomPanelCue(cue.id)),
      }))});
      if (errors.length) { render(); return; }
      const pages = candidateConfig.pages.map(page => ({...page, cues: page.cues.filter(cue => !unassignedCue(cue))}));
      const profileDraft = {...candidateConfig, pages};
      const keepUnassigned = candidateConfig.pages.some(page => page.cues.some(unassignedCue));
      if (keepUnassigned && !dirty(profileDraft)) return toast('Assign a controller to save this cue.');
      beginSave();
      try {
        const catalogue = M.defaults();
        const candidateGroups = M.clone(panelGroupDraft);
        const session = await savePanelProfile(panelProfileSession, original, profileDraft, catalogue, panelControllerDraft, candidateGroups);
        if (epoch !== adminEpoch || original !== saved) return;
        const editedDuringSave = JSON.stringify(draft) !== JSON.stringify(candidateConfig);
        const groupsEditedDuringSave = JSON.stringify(panelGroupDraft) !== JSON.stringify(candidateGroups);
        if (!groupsEditedDuringSave) panelGroupDraft = M.clone(session.profile.groups ?? []);
        clearInstalledAction();
        clearObservations();
        panelProfileSession = session;
        panelControllerDraft = [...session.profile.controllers];
        panelVerification = null;
        panelMediaCatalogues.clear(); panelCueReads.clear();
        saved = applyPanelProfile(original, session.profile, catalogue);
        if (editedDuringSave || keepUnassigned) draft.revision = saved.revision;
        else draft = M.clone(saved);
        if (original.display.home !== saved.display.home) panelPage = saved.display.home;
        toast(L.text(keepUnassigned ? 'Assign a controller to save this cue.' : 'Saved settings to the panel.'));
      } catch (error) { if (epoch === adminEpoch) errors = [(error as Error).message]; }
      finally { saving = false; render(); }
      return;
    }
    errors = [...M.validateConfig(candidateConfig), ...M.validateNetwork(network,candidateConfig.targets)];
    if (lock.enabled && (pendingPasscode || pendingConfirm || !passcodeRecord || reEnroll)) {
      if (!/^\d{4,8}$/.test(pendingPasscode) || pendingPasscode !== pendingConfirm) errors.push('Set matching passcodes of 4 to 8 digits.');
    }
    if (errors.length) { section = lock.enabled ? 'display' : section; render(); return; }
    beginSave();
    try {
      let nextRecord = lock.enabled ? passcodeRecord : null;
      const changedPasscode = lock.enabled && !!pendingPasscode;
      if (changedPasscode) { const salt = hexBytes(crypto.getRandomValues(new Uint8Array(16))); nextRecord = { version: 1, salt, hash: await derivePasscode(pendingPasscode, salt) }; }
      // A reset, sign-out, import, discard or newer saved profile wins over slow hashing.
      if (epoch !== adminEpoch || original !== saved || assets !== assetEpoch) return;
      if (!isSimulator && !requireAdmin()) return;
      const invalid = M.validateNetwork(network,candidateConfig.targets); if(invalid.length){errors=invalid;return;}
      const wasEnabled = M.displaySettings(saved.display).lock.enabled;
      if (candidateConfig.targets.some(t => (t.whiteOrder || 'unassigned') !== (saved.targets.find(old => old.id === t.id)?.whiteOrder || 'unassigned'))) selectedWhites = [0, 0];
      saved = candidateConfig; saved.revision++; syncLanguage(); draft = M.clone(saved); passcodeRecord = nextRecord;
      pendingPasscode = pendingConfirm = ''; reEnroll = false; enteredPasscode = ''; unlockError = ''; attempts = 0; cooldownUntil = 0;
      if (!lock.enabled) locked = false;
      else if (!wasEnabled || changedPasscode) { locked = true; asleep = M.displaySettings(saved.display).appearance.wakeEnabled; }
      lastPanelActivity = performance.now(); persist(); addLog('Configuration saved. No output action.'); toast('Saved to simulated panel. No cue was triggered.');
    } catch (error) { errors = [(error as Error).message]; }
    finally { saving = false; render(); }
  }
  let wakeInputUntil = 0;
  function wakePanel() {
    if (!asleep || boot.active) return;
    const root = $<HTMLElement>('#panel-screen')!;
    const wake = root.querySelector<HTMLElement>('.p-wake');
    const animate = !!wake && !matchMedia('(prefers-reduced-motion: reduce)').matches;
    // A noninteractive visual copy fades out; no deferred state change or action.
    const exiting = animate ? wake!.cloneNode(true) as HTMLElement : null;
    if (exiting) exiting.style.setProperty('--wake-exit-opacity',getComputedStyle(wake!).opacity);
    asleep = false; installedSleepAt = null; enteredPasscode = ''; unlockError = ''; lastPanelActivity = performance.now();
    renderPanel();
    if (exiting) {
      exiting.classList.remove('p-wake','p-wake-appear'); exiting.classList.add('p-wake-exit');
      exiting.inert = true; exiting.setAttribute('aria-hidden','true');
      for (const element of [exiting,...exiting.querySelectorAll<HTMLElement>('[role],[tabindex],[data-action]')]) {
        element.removeAttribute('role'); element.removeAttribute('tabindex'); element.removeAttribute('data-action');
      }
      for (const child of root.children) if (!child.matches('.p-nav') && (!child.classList.contains('p-modal') || child.classList.contains('p-passcode'))) child.classList.add('p-wake-arrive');
      root.append(exiting); wakeInputUntil = performance.now() + 240;
    } else wakeInputUntil = 0;
    if (locked) $<HTMLElement>('.p-pin-entry')?.focus({ preventScroll: true });
  }
  // Consume repeated touches/keys until the newly revealed controls are visible.
  for (const type of ['pointerdown','click','keydown','input','change']) document.addEventListener(type,event=>{
    if (event.target instanceof Element && event.target.closest('#panel-screen') && performance.now() < wakeInputUntil && !matchMedia('(prefers-reduced-motion: reduce)').matches && $<HTMLElement>('#panel-screen')!.querySelector('.p-wake-exit')) {
      event.preventDefault(); event.stopImmediatePropagation();
    }
  },true);
  function lockPanel() { cancelProtected(); if (adminActive()||['network','admin'].includes(panelModal?.type!)) endAdmin(); locked = true; enteredPasscode = ''; unlockError = ''; panelModal = null; renderPanel(); }
  function syncInstalledBacklight() {
    const elapsed = installedSleepAt === null ? 0 : performance.now() - installedSleepAt;
    const backlight = elapsed >= 300000 ? '0' : elapsed >= 60000 ? '0.1' : '';
    const screen = $<HTMLElement>('#panel-screen')!;
    screen.toggleAttribute('data-backlight-dimmed', backlight === '0.1');
    const style = screen.style;
    if (style.getPropertyValue('--preview-backlight') !== backlight) style.setProperty('--preview-backlight', backlight);
  }

  function sleepPanel() {
    if (!__PANEL_PROFILE__) {
      cancelProtected();
      if (adminActive() || ['network','admin'].includes(panelModal?.type!)) endAdmin();
    } else {
      if (panelTab === 'scenes' || panelTab === 'devices') panelTab = 'cues';
      installedSleepAt = performance.now();
    }
    clearInstalledAction();
    asleep = true; panelModal = null; enteredPasscode = ''; renderPanel();
  }

  function clearInstalledAction() {
    panelActionRequest?.abort();
    panelActionRequest = null;
    if (panelModal?.type === 'installed-last-action') panelModal = null;
  }

  function stopObservationRead() {
    observationRequest?.abort();
    observationRequest = null;
    observationNextAt = 0;
    if (panelObservations) panelObservations.sampledAt = -Infinity;
  }

  function clearObservations() {
    stopObservationRead();
    panelObservations = null;
    observationFresh = false;
    observationDirty = true;
  }

  function observationsFresh() {
    return panelObservations?.session === panelProfileSession && performance.now() - panelObservations.sampledAt < 5000;
  }

  function installedConnection(mac: string): PanelConnection | 'unavailable' {
    if (!observationsFresh()) return 'unavailable';
    const original = panelProfileSession?.profile.controllers.find(controller => controller.mac === mac);
    if (previewDraft && !panelControllerDraft.some(controller => controller.mac === mac && controller.ip === original?.ip)) return 'unverified';
    return panelObservations?.report.controllers.find(controller => controller.mac === mac)?.phase ?? 'unverified';
  }

  function installedConnectionLabel(phase: PanelConnection | 'unavailable') {
    return phase === 'online' ? L.text('Online') : phase === 'offline' ? L.text('Offline') :
      phase === 'reconnecting' ? L.text('Reconnecting') : phase === 'access' ? L.text('Credentials needed') : L.text('Unverified');
  }

  function refreshObservedPreview() {
    if (!observationDirty || cueGesture || saving) return;
    observationDirty = false;
    const root = $<HTMLElement>('#panel-screen');
    const previous = new Map([...root.querySelectorAll<HTMLElement>('[data-observed-mac]')]
      .map(element => [element.dataset.observedMac, element.textContent]));
    renderPanel();
    for (const element of root.querySelectorAll<HTMLElement>('[data-observed-mac]')) {
      if (previous.has(element.dataset.observedMac) && previous.get(element.dataset.observedMac) !== element.textContent) {
        element.classList.add('state-enter');
      }
    }
  }

  function observationPreviewVisible() {
    return __PANEL_PROFILE__ && adminActive() && !document.hidden &&
      (document.body.dataset as PanelDataset).preview === 'true';
  }

  async function pollInstalledObservations() {
    if (!__PANEL_PROFILE__) return;
    if (!observationPreviewVisible()) { stopObservationRead(); return; }
    const fresh = observationsFresh();
    if (fresh !== observationFresh) { observationFresh = fresh; observationDirty = true; }
    refreshObservedPreview();
    const session = panelProfileSession;
    if (!session || observationRequest || demoBusy || performance.now() < observationNextAt) return;
    const request = new AbortController(), epoch = adminEpoch, startedAt = performance.now();
    observationRequest = request;
    const current = () => observationRequest === request && panelProfileSession === session &&
      adminEpoch === epoch && observationPreviewVisible();
    try {
      const report = await readPanelObservations(session, request.signal);
      if (!current()) return;
      observationDirty ||= panelObservations?.session !== session ||
        JSON.stringify(panelObservations.report) !== JSON.stringify(report) || !observationsFresh();
      if (demoEnabled !== (report.demo === true)) {
        demoEnabled = report.demo === true;
        demoCue = '';
        if (demoEnabled && panelPlay) closePanelPlay();
      }
      panelObservations = {session, report, sampledAt: startedAt};
    } catch {
      if (!current()) return;
      if (panelObservations) panelObservations.sampledAt = -Infinity;
    } finally {
      if (current()) {
        observationRequest = null;
        observationNextAt = performance.now() + 2000;
        const currentFresh = observationsFresh();
        if (observationFresh !== currentFresh) observationDirty = true;
        observationFresh = currentFresh;
        refreshObservedPreview();
      }
    }
  }

  if (__PANEL_PROFILE__) {
    document.addEventListener('visibilitychange', () => { if (document.hidden) stopObservationRead(); });
    window.addEventListener('pagehide', stopObservationRead);
  }

  async function openInstalledAction() {
    const session = panelProfileSession;
    if (!session || previewDraft || !requireAdmin()) return;
    clearInstalledAction();
    const request = new AbortController();
    panelActionRequest = request;
    const modal: PanelModal = {type: 'installed-last-action'};
    panelModal = modal;
    renderPanel();
    try {
      const result = await readPanelLastAction(session.code, request.signal);
      if (panelModal !== modal || panelProfileSession !== session) return;
      if (result) Object.assign(modal, {message: result.outcome, label: result.action,
        targets: result.group ?? `${result.model} (${result.address})`, value: result.file, memberResults: result.members});
      else modal.message = 'No action recorded on the panel.';
    } catch {
      if (panelModal === modal) modal.message = 'Last action unavailable.';
    } finally {
      if (panelActionRequest === request) panelActionRequest = null;
      if (panelModal === modal) renderPanel();
    }
  }

  function installedPreviewClick(action: string, id: string) {
    if (panelModal) {
      if (action === 'installed-result-page' && panelModal.type === 'installed-last-action') {
        panelModal.page = Math.max(0,(Number(panelModal.page) || 0)+Number(id)); renderPanel(); return;
      }
      if (action === 'panel-cancel') {
        if (panelModal.type === 'installed-media-diagnostics' || panelModal.type === 'installed-media-intensity' ||
            panelModal.type === 'installed-media-power')
          panelModal = {type: 'installed-media-output'};
        else { clearInstalledAction(); panelModal = null; }
        renderPanel();
      } else if (panelModal.type === 'installed-media-output' &&
          (action === 'preview-media-diagnostics' || action === 'preview-media-intensity')) {
        if (action === 'preview-media-intensity') installedIntensityControls?.selectTarget(installedMedia.mac);
        panelModal = {type: action === 'preview-media-intensity' ? 'installed-media-intensity' : 'installed-media-diagnostics'};
        renderPanel();
      } else if (panelModal.type === 'installed-media-output' && action === 'preview-media-power' &&
          M.displaySettings(config().display).powerPageEnabled && installedMediaInspection()?.power) {
        powerPage = 0;
        panelModal = {type: 'installed-media-power'};
        renderPanel();
      } else if (panelModal.type === 'installed-media-power' && action === 'power-page' &&
          (id === '-1' || id === '1')) {
        powerPage = Math.max(0, powerPage + Number(id));
        renderPanel();
      } else if (panelModal.type === 'media-options' && panelTab === 'scenes' && action === 'media-repeat-choice' &&
          (id === 'once' || id === 'loop')) {
        if (panelModal.value !== installedMedia.mac + '/' + installedMedia.file || !installedMediaFiles()?.some(file => file.name === installedMedia.file)) { panelModal = null; renderPanel(); return; }
        installedMedia.repeat = id;
        installedMedia.once = installedMedia.once.filter(name => name !== installedMedia.file);
        if (id === 'once') installedMedia.once.push(installedMedia.file);
        panelModal = null;
        renderPanel();
      }
      return;
    }
    if (action === 'panel-tab' && (id === 'cues' || id === 'more' || id === 'scenes' ||
        id === 'devices' && installedMediaControllers().length > 1 || id === 'colour' && M.displaySettings(config().display).colourPageEnabled && !locked)) {
      panelTab = id;
      renderPanel();
    } else if (action === 'cue' && panelTab === 'cues' && demoActive() && !locked && !showSplash) {
      const page = saved.pages.find(candidate => candidate.id === panelPage);
      const cue = page?.cues.find(candidate => candidate.id === id && panelCueVisible(saved, candidate));
      if (!cue) return;
      demoCue = cue.id;
      renderPanel();
    } else if (action === 'preview-devices-return' && panelTab === 'scenes' && installedMedia.fromDevices && installedMediaControllers().length > 1) {
      panelTab = 'devices';
      renderPanel();
    } else if (action === 'preview-devices-page' && panelTab === 'devices') {
      installedDevicesPage = Math.max(0, installedDevicesPage + (id === 'next' ? 1 : -1));
      renderPanel();
    } else if (action === 'preview-device-browse' && panelTab === 'devices' && installedMediaControllers().some(controller => controller.mac === id)) {
      installedMedia.fromDevices = true;
      installedMedia.mac = id;
      installedMedia.page = 0;
      installedMedia.file = '';
      panelTab = 'scenes';
      renderPanel();
    } else if (panelTab === 'scenes') {
      if (action === 'preview-media-output' && installedMedia.mac) {
        panelModal = {type: 'installed-media-output'};
      } else if (action === 'preview-media-repeat' && installedMediaFiles()?.some(file => file.name === id)) {
        installedMedia.file = id;
        installedMedia.repeat = installedMedia.once.includes(id) ? 'once' : 'loop';
        panelModal = {type: 'media-options', value: installedMedia.mac + '/' + id};
      } else if (action === 'preview-media-tab') {
        const playlists = id === 'playlists';
        if (playlists === installedMedia.playlists) return;
        installedMedia.playlists = playlists;
        installedMedia.page = 0;
        installedMedia.file = '';
      } else if (action === 'preview-media-page') {
        const page = installedMedia.page + (id === 'next' ? 1 : -1);
        if (page < 0 || page >= Math.ceil((installedMediaFiles()?.length ?? 0) / installedMediaPageSize)) return;
        installedMedia.page = page;
        installedMedia.file = '';
      } else if (action === 'preview-media-file' && installedMediaFiles()?.some(file => file.name === id)) {
        installedMedia.file = id;
      } else return;
      renderPanel();
    } else if (action === 'panel-next' || action === 'panel-prev') {
      changeCuePage(action === 'panel-next' ? 1 : -1);
    } else if (action === 'panel-page') {
      selectCuePage(id);
    } else if (panelTab === 'more') {
      if (action === 'panel-sleep') sleepPanel();
      if (action === 'installed-last-action') void openInstalledAction();
      if (action === 'panel-web-access' || action === 'panel-admin') {
        panelModal = {type: action === 'panel-web-access' ? 'access' : 'admin'};
        renderPanel();
      }
    }
  }
  function checkInactivity() {
    if (__PANEL_PROFILE__ && installedSleepAt !== null) syncInstalledBacklight();
    if (cooldownUntil && performance.now() >= cooldownUntil) { cooldownUntil = 0; attempts = 0; unlockError = ''; renderPanel(); }
    if (boot.active || previewDraft || showSplash || !panelConfigured(saved, false)) return;
    const action = M.idleAction(saved.display, performance.now() - lastPanelActivity, asleep, locked);
    if (action === 'lock') { cancelProtected(); if (adminActive()||['network','admin'].includes(panelModal?.type!)) endAdmin(); locked = true; asleep = M.displaySettings(saved.display).appearance.wakeEnabled; enteredPasscode = ''; panelModal = null; renderPanel(); }
    else if (action === 'sleep') sleepPanel();
  }
  function pinKey(key: string) {
    if (!locked || asleep || showSplash || verifying || performance.now() < cooldownUntil) return;
    lastPanelActivity = performance.now();
    if (key === 'clear') enteredPasscode = '';
    else if (key === 'backspace') enteredPasscode = enteredPasscode.slice(0, -1);
    else if (/^\d$/.test(key) && enteredPasscode.length < 8) enteredPasscode += key;
    unlockError = ''; renderPanel(); $<HTMLElement>('.p-pin-entry')?.focus({ preventScroll: true });
  }
  async function unlockPanel() {
    if (!locked || asleep || showSplash || verifying || !passcodeRecord || reEnroll || enteredPasscode.length < 4 || performance.now() < cooldownUntil) return;
    verifying = true; const entered = enteredPasscode, record = passcodeRecord; renderPanel();
    try {
      const hash = await derivePasscode(entered, record.salt);
      if (record !== passcodeRecord) return;
      if (hash === record.hash) { locked = false; attempts = 0; cooldownUntil = 0; lastPanelActivity = performance.now(); unlockError = ''; }
      else { attempts++; unlockError = 'Incorrect passcode. Try again.'; if (attempts >= 5) cooldownUntil = performance.now() + 30000; }
    } catch (error) { if(record===passcodeRecord)unlockError = (error as Error).message; }
    finally { enteredPasscode = ''; verifying = false; renderPanel(); }
  }
  let assetEpoch = 0;
  async function uploadImage(file: File | undefined) {
    const epoch = ++assetEpoch;
    try {
      if (!['image/png', 'image/jpeg', 'image/webp'].includes((file)!.type) || (file)!.size > 2 * 1024 * 1024) throw Error('Choose a PNG, JPEG or WebP image up to 2 MiB.');
      const url = await new Promise<string>((resolve, reject) => { const reader = new FileReader(); reader.onload = () => resolve(reader.result as string); reader.onerror = () => reject(Error('Could not read this image.')); reader.readAsDataURL(file!); });
      const img = new Image(); img.src = url; await img.decode();
      if (img.width > 4096 || img.height > 4096 || !img.width || !img.height) throw Error('Use an image no larger than 4096 × 4096 pixels.');
      const scale = Math.min(1, 480 / img.width, 480 / img.height), canvas = document.createElement('canvas');
      canvas.width = Math.max(1, Math.round(img.width * scale)); canvas.height = Math.max(1, Math.round(img.height * scale)); canvas.getContext('2d')!.drawImage(img, 0, 0, canvas.width, canvas.height);
      const image = canvas.toDataURL('image/webp', .85);
      if (!M.validImage(image)) throw Error('The resized image is too large. Use simpler artwork.');
      if (epoch !== assetEpoch) return;
      if (!isSimulator && !requireAdmin()) return;
      draft.display = M.displaySettings(draft.display); draft.display.appearance.image = image; render(); toast('Image added to draft. Preview it, then save.');
    } catch (error) { if (epoch === assetEpoch) toast((error as Error).message); }
  }
  function operatorTabs(c: Config, panel = false): [string, string, boolean][] {
    const visible = (key: string) => M.commandVisible(c, key);
    return ([['media', L.text("Play"), visible('scene') || visible('playlist')], ['colour', L.text("Colour"), visible('colour') && !panel], ['intensity', L.text("Intensity"), visible('pixels') || visible('aux')], ['live', L.text("Live"), visible('live')]] as [string,string,boolean][]).filter(x => x[2]);
  }
  function applyOperatorVisibility(c: Config) {
    const has = (key: string) => operatorTabs(c).some(t => t[0] === key);
    document.querySelectorAll<HTMLElement>('[data-operator-card]').forEach(el => el.classList.toggle('operator-hidden', (el.dataset as PanelDataset).operatorCard === 'colour' ? !has('colour') && !has('live') : !has((el.dataset as PanelDataset).operatorCard)));
    for (const [selector, visible] of ([['[data-action="device-live"],[data-action="controls-live"]', has('live')], ['[data-action="device-colour"]', has('colour')], ['[data-action="device-media"]', has('media')], ['[data-action="device-intensity"]', has('intensity')]] as [string,boolean][])) {
      document.querySelectorAll<HTMLElement>(selector).forEach(el => el.classList.toggle('operator-hidden', !visible || (el.dataset as PanelDataset).action === 'device-colour' && !M.displaySettings(c.display).colourPageEnabled));
    }
    const unreachable = !connected(c, panelTarget);
    const intensityDisabled = previewDraft || unreachable || !M.canSetIntensity(c, panelTarget, output, runtime);
    document.querySelectorAll<HTMLElement>('[data-action="intensity-apply"],[data-action="intensity-release"],#panel-level,[data-intensity-level]').forEach(el => (el as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled = intensityDisabled);
    document.querySelectorAll<HTMLElement>('[data-action="colour-apply"],[data-action="controls-live"]').forEach(el => (el as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled = previewDraft || unreachable || (el.dataset as PanelDataset).action === 'colour-apply' && !M.colourLayout(c, panelTarget, runtime).available);
    document.querySelectorAll<HTMLElement>('[data-action="device-live"]').forEach(el => (el as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled = previewDraft || !M.connectionReady(runtime[(el.dataset as PanelDataset).id], performance.now()));
    document.querySelectorAll<HTMLElement>('[data-action="media-play"]').forEach(el => (el as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled = (el as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled || unreachable);
    if (panelTab === 'intensity' && controlTab === 'intensity' && intensityDisabled && !previewDraft) { const readback = document.querySelector<HTMLElement>('.p-subvalue')!; if (readback) readback.textContent = L.text(unreachable ? 'Target disconnected. Last known intensity is unverified.' : 'No visible intensity output is available.'); }
    if (panelTab === 'cues' && !c.pages.find(p => p.id === panelPage)?.cues.some(q => panelCueVisible(c, q))) document.querySelector<HTMLElement>('.p-cues')!.innerHTML = `<p class="p-empty">${L.html("No available cues on this page.")}<br>${L.html("Check media and Visibility in web configuration.")}</p>`;
  }
  function scalePanel() {
    const width = $<HTMLElement>('#panel-stage')!.getBoundingClientRect().width;
    $<HTMLElement>('#panel-screen')!.style.transform = `scale(${width / 480})`;
  }
  function updateColour(hex: string, source: HTMLInputElement | null = null) {
    const channels = M.rgb(hex);
    if (!channels) { source?.setCustomValidity(L.text('Use a six-digit hex colour, for example #F15A2C.')); return; }
    source?.setCustomValidity(''); selectedColor = hex.toUpperCase();
    document.querySelectorAll<HTMLElement>('[data-colour]').forEach(el => { if (el !== source) (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value = selectedColor; (el as HTMLInputElement).setCustomValidity(''); });
    document.querySelectorAll<HTMLElement>('[data-colour-readback]').forEach(el => { el.textContent = 'RGB ' + channels.join(', '); });
    document.querySelectorAll<HTMLElement>('[data-colour-channel]').forEach(el => { (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value = String(Number((el.dataset as PanelDataset).colourChannel) < 3 ? channels[Number((el.dataset as PanelDataset).colourChannel)] : selectedWhites[Number((el.dataset as PanelDataset).colourChannel) - 3]); });
    updateColourWidgets(); notifyWorkspace();
  }
  function updateColourWidgets() {
    const hsv = M.rgbToHsv(selectedColor), angle = (hsv.h - 90) * Math.PI / 180;
    document.querySelectorAll<HTMLElement>('[data-channel-value]').forEach(el => { const i = Number((el.dataset as PanelDataset).channelValue); el.textContent = String(i < 3 ? (M.rgb(selectedColor))![i] : selectedWhites[i - 3]); });
    document.querySelectorAll<HTMLElement>('[data-colour-wheel]').forEach(el => { el.setAttribute('aria-valuenow', String(Math.round(hsv.h) % 360)); el.setAttribute('aria-valuetext', `Hue ${Math.round(hsv.h)} degrees, saturation ${Math.round(hsv.s * 100)} percent. Arrow keys adjust hue and saturation.`); const marker = el.querySelector<HTMLElement>('.wheel-marker')!; marker.style.left = (50 + Math.cos(angle) * hsv.s * 50) + '%'; marker.style.top = (50 + Math.sin(angle) * hsv.s * 50) + '%'; });
    document.querySelectorAll<HTMLElement>('[data-colour="hex"]').forEach(el => el.style.setProperty('--picked-colour', selectedColor));
  }
  function wheelEnabled(el: HTMLElement | null): el is HTMLElement { return !!el && el.getAttribute('aria-disabled') !== 'true' && !previewDraft && (!el.closest<HTMLElement>('#panel-screen')! || !locked && !asleep && !showSplash); }
  function wheelPoint(el: HTMLElement, event: PointerEvent) {
    const rect = el.getBoundingClientRect(), x = (event.clientX - rect.left) / rect.width - .5, y = (event.clientY - rect.top) / rect.height - .5;
    const hsv = M.rgbToHsv(selectedColor);
    updateColour(M.hsvToHex(Math.atan2(y, x) * 180 / Math.PI + 90, Math.min(1, Math.hypot(x, y) * 2), hsv.v || 1));
  }
  document.addEventListener('pointerdown', event => { const wheel = (event.target instanceof Element ? event.target.closest<HTMLElement>('[data-colour-wheel]') : null); if (!wheelEnabled(wheel) || event.button !== 0) return; event.preventDefault(); wheel.focus(); wheel.setPointerCapture(event.pointerId); wheelPoint(wheel, event); });
  document.addEventListener('pointermove', event => { const wheel = (event.target instanceof Element ? event.target.closest<HTMLElement>('[data-colour-wheel]') : null); if (wheelEnabled(wheel) && wheel.hasPointerCapture(event.pointerId)) wheelPoint(wheel, event); });
  document.addEventListener('pointerup', event => { const wheel = (event.target instanceof Element ? event.target.closest<HTMLElement>('[data-colour-wheel]') : null); if (wheel?.hasPointerCapture(event.pointerId)) wheel.releasePointerCapture(event.pointerId); });
  document.addEventListener('keydown', event => {
    const wheel = (event.target instanceof Element ? event.target.closest<HTMLElement>('[data-colour-wheel]') : null); if (!wheelEnabled(wheel) || !['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','Home','End'].includes(event.key)) return;
    event.preventDefault(); const hsv = M.rgbToHsv(selectedColor);
    if (event.key === 'ArrowLeft') hsv.h -= 3; else if (event.key === 'ArrowRight') hsv.h += 3;
    else if (event.key === 'ArrowUp') hsv.s += .05; else if (event.key === 'ArrowDown') hsv.s -= .05;
    else hsv.s = event.key === 'Home' ? 0 : 1;
    updateColour(M.hsvToHex(hsv.h,hsv.s,hsv.v || 1));
  });
  function returnLive(ids: string[]) {
    if (!M.commandVisible(saved, 'live')) return;
    runAction('Return to Live', ids, r => { r.mode = 'Live'; r.media = ''; r.color = null; r.colorChannels = null; }, '', false, null, 'live');
  }
  function cancelProtected() {
    pendingAction = pendingRestart = null; pendingPanelReset=null;
    if(panelModal?.type==='admin'&&panelModal.view==='reset'){panelModal.view='maintenance';panelModal.value='';}
    if (panelModal?.type === 'protected') panelModal = null;
    if ($<HTMLDialogElement>('#web-dialog')!.querySelector<HTMLElement>('[data-action="confirm-protected"],[data-action="confirm-blank"],[data-action="restart-confirm"]')) $<HTMLDialogElement>('#web-dialog')!.close();
  }
  function openProtected(policy: ConfirmationPolicy, args: ProtectedArgs) {
    const [label, ids] = args;
    if ($<HTMLDialogElement>('#web-dialog')!.open) return toast('Close the current dialog before requesting another action.');
    pendingAction = { args, revision: saved.revision, expires: performance.now() + 30000, surface: actionSurface };
    panelModal = { type: 'protected', label, count: ids.length, message: policy.generated ? L.message(policy.message) : policy.message, targets: ids.map(id => saved.targets.find(t => t.id === id)?.name || id).join(', '), confirmAction: policy.mandatory ? 'confirm-blank' : 'confirm-protected' };
    renderPanel();
    if (actionSurface === 'web') showDialog(`<h2 id="dialog-title">${L.text("Are you sure?")}</h2><p class="confirmation-message">${escape(panelModal.message)}</p><p class="confirmation-targets">${escape(label)} · ${L.html("{0} controller(s): {1}",L.number(ids.length),escape(panelModal.targets))}<br>${L.html("Confirm within 30 seconds.")}</p><div class="dialog-actions"><button data-action="cancel-protected">${L.text("Cancel")}</button><button data-action="${panelModal.confirmAction}" class="primary">${L.text("Confirm")}</button></div>`);
  }
  function confirmProtected() {
    const request = pendingAction;
    if (!request) return;
    cancelProtected();
    if (request.revision !== saved.revision || performance.now() >= request.expires || previewDraft || request.surface === 'panel' && (locked || asleep || showSplash)) { renderPanel(); return toast('Confirmation expired or settings changed. Request the action again.'); }
    runAction(...request.args, true);
  }
  function checkProtectedExpiry() {
    if (panelPlay && (performance.now() >= panelPlay.expires || section !== 'controls')) {
      closePanelPlay();
      toast('Playback confirmation expired.');
    }
    if(panelModal?.type==='access'&&panelModal.value==='revealed'&&performance.now()>=(panelModal.remaining||0)){panelModal.value='';delete panelModal.remaining;renderPanel();}
    if(pendingPanelReset&&(performance.now()>=pendingPanelReset.expires||pendingPanelReset.epoch!==adminEpoch||pendingPanelReset.revision!==saved.revision||!adminActive())){
      pendingPanelReset=null;
      if(panelModal?.type==='admin'&&panelModal.view==='reset'){panelModal.view='maintenance';panelModal.value='';panelModal.error='Reset confirmation expired. Review it again.';renderPanel();}
    }
    if ((pendingAction||pendingRestart) && performance.now() >= ((pendingAction||pendingRestart))!.expires) { cancelProtected(); renderPanel(); toast('Confirmation expired. No action was sent.'); }
  }
  new ResizeObserver(scalePanel).observe($<HTMLElement>('#panel-stage')!);
  // Reserve the actual translated footer height, including wrapped buttons and
  // mobile safe areas, so the final form fields can scroll clear of it.
  new ResizeObserver(() => {
    document.documentElement.style.setProperty('--savebar-height', `${$<HTMLElement>('#workspace-save')!.getBoundingClientRect().height}px`);
  }).observe($<HTMLElement>('#workspace-save')!);
  function runAction(label: string, ids: string[], apply: ApplyAction, cueId = '', requiresStorage = false, mediaRequest: MediaRequest | null = null, protectionKey = '', cue: Cue | null = null, colourRequest: ColourRequest | null = null, confirmed = false) {
    if (__PANEL_PROFILE__ || boot.active) return;
    if (previewDraft) return;
    if ((pendingAction||pendingRestart||pendingPanelReset) && !confirmed) return toast('Confirm or cancel the pending action first.');
    if (firmwareBusy()) return toast('Output commands are blocked during the update simulation.');
    if (protectionKey && !M.commandVisible(saved, protectionKey)) return;
    if (colourRequest && ids.some(id => { const layout = M.colourLayout(saved, id, runtime); return !layout.available || layout.type !== colourRequest.layoutsById[id]?.type || layout.kind !== colourRequest.layoutsById[id]?.kind; })) return toast('Pixel colour layout changed. Select the colour again before applying.');
    if (protectionKey === 'aux' && ids.some(id => runtime[id].auxMode !== 'DMX512Out')) return toast('Aux 1 must still be configured as an output on every selected target.');
    if (ids.some(id => busy.has(id))) return toast('A target is already processing a simulated action.');
    if (mediaRequest && ids.some(id => !M.catalogueFiles(id, mediaRequest.type, runtime).includes(mediaRequest.bindings[id]))) return toast('Media is no longer available on every target. Refresh the cue mapping.');
    if (requiresStorage && ids.some(id => runtime[id].sdInserted !== true)) {
      const missing = ids.filter(id => runtime[id].sdInserted === false), unknown = ids.filter(id => typeof runtime[id].sdInserted !== 'boolean');
      const detail = storageError(saved, { missing, unknown });
      lastResult = { label, status: 'Blocked', results: ids.map(id => ({ id, name: saved.targets.find(t => t.id === id)?.name || id, status: missing.includes(id) ? 'No microSD' : unknown.includes(id) ? 'Storage unknown' : 'Not sent', detail })) };
      cueFeedback(); addLog(`${label}: Blocked. ${detail}`); renderPanel(); if (section === 'controls') render(); return;
    }
    const offline = ids.some(id => !M.connectionReady(runtime[id], performance.now()));
    const policy = M.confirmationFor(saved, protectionKey, ids, cue,mediaRequest);
    if (!offline && !confirmed && policy.enabled) return openProtected(policy, [label, ids.slice(), apply, cueId, requiresStorage, mediaRequest ? M.clone(mediaRequest) : null, protectionKey, cue ? M.clone(cue) : null, colourRequest ? M.clone(colourRequest) : null]);
    const result = { label, status: offline ? 'Blocked' : 'Sending', results: ids.map(id => ({ id, name: saved.targets.find(t => t.id === id)?.name || id, status: offline ? (!M.connectionReady(runtime[id], performance.now()) ? (M.connectionState(runtime[id], performance.now()) === 'Online' ? 'Connection pending' : M.connectionState(runtime[id], performance.now())) : 'Not sent') : 'Sending', detail: offline ? 'Group preflight blocked dispatch' : '' })) };
    lastResult = result; activeCue = cueId; cueFeedback();
    addLog(`${L.html(label)}: ${result.status}`);
    if (offline) { renderPanel(); return; }
    const fault = scenario;
    for (const id of ids) { busy.add(id); ownBusy.add(id); runtime[id].result = 'Sending'; }
    renderPanel();
    later(() => {
      result.status = 'Accepted'; cueFeedback();
      result.results.forEach(r => { r.status = 'Accepted'; runtime[r.id].result = 'Accepted'; });
      renderPanel();
    }, 320);
    later(() => {
      result.results.forEach((r, i) => {
        const fails = i === ids.length - 1;
        if (!M.connectionReady(runtime[r.id], performance.now())) { r.status = 'Unknown'; r.detail = 'Connection lost after sending. No automatic retry.'; }
        else if (requiresStorage && runtime[r.id].sdInserted !== true) { r.status = 'Failed'; r.detail = 'microSD card unavailable after sending. No automatic retry.'; }
        else if (mediaRequest && !M.catalogueFiles(r.id, mediaRequest.type, runtime).includes(mediaRequest.bindings[r.id])) { r.status = 'Failed'; r.detail = 'Media removed after sending. No automatic retry.'; }
        else if (fails && fault === 'partial') { r.status = 'Failed'; r.detail = 'Simulated rejection after preflight'; }
        else if (fails && fault === 'unknown') { r.status = 'Unknown'; r.detail = 'Response lost. No automatic retry.'; }
        else { apply(runtime[r.id], r.id); r.status = 'Verified'; r.detail = 'Simulated readback'; }
        runtime[r.id].result = r.status; busy.delete(r.id); ownBusy.delete(r.id);
      });
      const states = result.results.map(r => r.status);
      result.status = states.every(s => s === 'Verified') ? 'Verified' : states.includes('Verified') ? 'Partial' : states.includes('Unknown') ? 'Unknown' : 'Failed';
      cueFeedback();
      addLog(`${L.html(label)}: ${result.status}. ${result.results.map(r => r.name + ' ' + r.status).join(', ')}`);
      renderPanel(); if (['diagnostics', 'controls'].includes(section)) render();
    }, 900);
  }
  function fireCue(q: Cue) {
    const ids = M.members(saved, q.target);
    executeCue(q, ids);
  }
  function executeCue(q: Cue, ids: string[]) {
    if (q.panelPlayback || q.panelGroupPlayback || !M.cueVisible(saved, q, runtime)) return;
    if(q.action==='colour') {
      const layout=M.colourLayout(saved,q.target,runtime), color=(q.colour)!;
      if(!layout.available||layout.type!==color.type||layout.kind!==color.kind)return toast('Cue colour layout changed. Edit this cue before running it.');
      const request=M.colourRequest(saved,q.target,runtime,color.hex,color.whites);
      return runAction(q.label,ids,(r,id)=>{r.mode='Colour';r.color=color.hex;r.media='';r.colorChannels=request.valuesById[id];},q.id,false,null,'colour',q,request);
    }
    runAction(q.label, ids, (r, id) => { r.mode = q.action === 'live' ? 'Live' : q.action === 'blank' ? 'Blank' : 'Playback'; r.media = (q.action === 'scene' || q.action === 'playlist') ? q.bindings[id] : ''; r.repeat = q.repeat; r.color = null; r.colorChannels = null; }, q.id, (q.action === 'scene' || q.action === 'playlist'), (q.action === 'scene' || q.action === 'playlist') ? { type: q.action, bindings: M.clone(q.bindings) } : null, q.action, q);
  }
  function changed() {
    const badge = $<HTMLElement>('#draft-state')!; if (badge) badge.textContent = dirty() ? L.text('Unsaved draft') : L.text("Saved");
    for (const b of document.querySelectorAll<HTMLElement>('[data-action="save"],[data-action="discard"]')) (b as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled = !dirty() || panelVerifying;
    if (previewDraft) renderPanel();
    notifyWorkspace();
  }
  function showDialog(html: string) { const d = $<HTMLDialogElement>('#web-dialog')!; d.innerHTML = html; if (!d.open) d.showModal(); }

  async function editOperatorLock() {
    const session = panelProfileSession;
    if (!session || !adminActive()) return;
    showDialog(`<h2 id="dialog-title" data-operator-lock-loading>${L.html("Passcode & auto-lock")}</h2><p>${L.html("Loading…")}</p><button data-action="dialog-close">${L.html("Cancel")}</button>`);
    const dialog = $<HTMLDialogElement>('#web-dialog')!;
    const loading = dialog.firstElementChild;
    try {
      const policy = await requestOperatorLock(session.code);
      if (panelProfileSession !== session || !dialog.open || dialog.firstElementChild !== loading) return;
      const labels = ["Never", "30 seconds", "1 minute", "2 minutes", "5 minutes", "15 minutes"];
      showDialog(`<h2 id="dialog-title">${L.html("Passcode & auto-lock")}</h2><div class="stack">
        <label class="check-row"><input id="operator-lock-enabled" type="checkbox" ${policy.enabled ? 'checked' : ''}><span>${L.html("Require a passcode to unlock the panel")}</span></label>
        <p>${L.html(policy.enabled ? "A passcode is configured. Leave both fields empty to keep it." : "Set and confirm a passcode before enabling the lock.")}</p>
        <label>${L.html("Passcode")}<input id="operator-lock-code" type="password" inputmode="numeric" autocomplete="new-password" maxlength="8"></label>
        <label>${L.html("Confirm passcode")}<input id="operator-lock-confirm" type="password" inputmode="numeric" autocomplete="new-password" maxlength="8"></label>
        <label>${L.html("Auto-lock after inactivity")}<select id="operator-lock-timeout">${operatorLockTimeouts.map((seconds, index) => option(String(seconds), L.text(labels[index]), String(policy.autoLockSeconds))).join('')}</select></label>
        <p id="operator-lock-error" role="alert"></p>
        <div class="dialog-actions"><button data-action="dialog-close">${L.html("Cancel")}</button><button data-action="operator-lock-save" data-id="${policy.generation}" data-lock-configured="${policy.enabled}" class="primary">${L.html("Save changes")}</button></div>
      </div>`);
    } catch (error) {
      if (dialog.open && dialog.firstElementChild === loading) {
        dialog.close();
        toast((error as Error).message);
      }
    }
  }

  async function saveOperatorLock(button: HTMLButtonElement, generation: number) {
    const session = panelProfileSession;
    if (!session || !adminActive()) return;
    const dialog = $<HTMLDialogElement>('#web-dialog')!;
    const enabled = dialog.querySelector<HTMLInputElement>('#operator-lock-enabled')!;
    const code = dialog.querySelector<HTMLInputElement>('#operator-lock-code')!;
    const confirm = dialog.querySelector<HTMLInputElement>('#operator-lock-confirm')!;
    const timeout = dialog.querySelector<HTMLSelectElement>('#operator-lock-timeout')!;
    const error = dialog.querySelector<HTMLElement>('#operator-lock-error')!;
    const pin = code.value;
    if (enabled.checked && (pin !== confirm.value || (pin && !/^[0-9]{4,8}$/.test(pin)) ||
        (!pin && button.dataset.lockConfigured !== 'true'))) {
      error.textContent = L.text("Enter matching passcodes of 4 to 8 digits.");
      return;
    }
    code.value = confirm.value = '';
    const controls = [button, enabled, code, confirm, timeout];
    controls.forEach(control => { control.disabled = true; });
    error.textContent = '';
    try {
      await requestOperatorLock(session.code, {enabled: enabled.checked,
        autoLockSeconds: enabled.checked ? Number(timeout.value) : 0, generation,
        ...(enabled.checked && pin ? {code: pin} : {})});
      if (panelProfileSession === session && dialog.open && button.isConnected) {
        dialog.close();
        dialog.replaceChildren();
        toast(L.text("Saved"));
      }
    } catch (failure) {
      if (dialog.open && button.isConnected) error.textContent = (failure as Error).message;
    } finally {
      controls.forEach(control => { control.disabled = false; });
    }
  }
  function closePanelPlay() {
    panelPlay = null;
    const password = $<HTMLInputElement>('#panel-play-password');
    if (password) {
      password.value = '';
      $<HTMLDialogElement>('#web-dialog').close();
    }
  }
  function applyNetwork(panel = false) {
    if (!requireAdmin() || adminBusy || candidate) return;
    if (firmwareBusy()) return toast('Finish the update simulation before changing networking.');
    errors = M.validateNetwork(networkDraft, saved.targets);
    if (errors.length) { if (panel && panelModal?.type === 'network') panelModal.error = errors[0]; return render(); }
    if (busy.size) return toast('Wait for the simulated action to finish before applying networking.');
    cancelProtected(); candidate = M.backup(saved,networkDraft).network; render(); networkDialog(panel);
  }
  function networkDialog(panel = false) {
    if (panel) { panelModal = { type: 'network', view: 'confirm', remaining: 120, error: '' }; renderPanel(); }
    else showDialog(`<h2 id="dialog-title">${L.text("Keep these network settings?")}</h2><p>${L.html("Reconnect at the new address before confirming. This preview changes no real network settings.")}</p><div class="active-network"><strong>${escape(M.networkView(candidate!, automaticSource).ip)}</strong> ${`· ${escape((candidate)!.hostname)}.local`}</div><div class="network-count" id="network-count">120s</div><p>${L.html("Rollback restores the previous confirmed profile.")}</p><div class="stack"><button data-action="network-keep" class="primary">${L.html("Keep these settings")}</button><button data-action="network-rollback">${L.html("Simulate failed connection / Roll back")}</button></div>`);
    // A throttled background tab must not extend network confirmation time.
    networkDeadline=performance.now()+120000;
    let remaining = 120;
    rollbackTimer = setInterval(() => { remaining=Math.max(0,Math.ceil((networkDeadline-performance.now())/1000)); if ($<HTMLElement>('#network-count')) $<HTMLElement>('#network-count')!.textContent = remaining + 's'; if (panelModal?.type === 'network' && panelModal.view === 'confirm') { panelModal.remaining = remaining; const count = $<HTMLElement>('#panel-network-count')!; if (count) count.textContent = remaining + 's'; } if (!remaining) finishNetwork(false); }, 1000);
  }
  function finishNetwork(keep: boolean) {
    if (!candidate) return;
    if (keep && !requireAdmin()) return;
    if(keep&&performance.now()>=networkDeadline)keep=false;
    if (keep) {
      const invalid = M.validateNetwork(candidate, saved.targets);
      if (invalid.length) {
        finishNetwork(false); errors = invalid;
        if (panelModal?.type === 'network') panelModal.error = invalid[0];
        return render();
      }
    }
    clearInterval(rollbackTimer); rollbackTimer = undefined;
    if (keep) { network = M.clone(candidate); persist(); addLog('Panel network candidate confirmed (simulation). No output action.'); }
    else addLog('Panel network candidate rolled back (simulation). No output action.');
    candidate = null; networkDraft = M.clone(network); if (panelModal?.type === 'network') panelModal = { type: 'network', view: adminActive() ? 'settings' : 'pin', pin: '', error: keep ? 'Settings confirmed.' : 'Previous network restored.' }; $<HTMLDialogElement>('#web-dialog')!.close(); toast(keep ? 'Demo network settings confirmed.' : 'Previous demo network restored.'); render();
  }
  document.addEventListener('keydown', event => {
    if (asleep && (event.target as HTMLElement).closest<HTMLElement>('.p-wake')! && ['Enter', ' '].includes(event.key)) { event.preventDefault(); wakePanel(); }
  });
  document.addEventListener('click', async event => {
    if (boot.active) {
      const startupAction = event.target instanceof Element ? event.target.closest<HTMLElement>('[data-action]')?.dataset.action : undefined;
      if (!['reset','reset-confirm','factory-reset-confirm','dialog-close','boot-retry'].includes(startupAction || '')) return;
    }
    if (asleep && (event.target as HTMLElement).closest<HTMLElement>('.p-wake')!) { wakePanel(); return; }
    const button = (event.target as HTMLElement).closest<HTMLButtonElement>('button[data-action]')!; if (!button || button.disabled) return;
    const { action, id } = button.dataset as Record<string, string>; if(!isSimulator&&!button.closest<HTMLElement>('#panel-screen')!&&!adminActive()&&!['admin-login','theme','dialog-close','language'].includes(action))return; if(adminActive()&&!button.closest<HTMLElement>('#panel-screen')!)adminUntil=performance.now()+ADMIN_IDLE_MS; actionSurface = button.closest<HTMLElement>('#panel-screen')! ? 'panel' : 'web';
    if (__PANEL_PROFILE__ && actionSurface === 'panel' && action !== 'boot-retry') {
      if (!boot.active && !asleep) installedPreviewClick(action, id);
      return;
    }
    if(actionSurface==='panel'&&['factory-reset','factory-reset-confirm'].includes(action))return;
    if(action === 'toggle-preview') { const open=(document.body.dataset as PanelDataset).preview!=='true';(document.body.dataset as PanelDataset).preview=String(open);try{sessionStorage.setItem('advatek-panel-preview',String(open));}catch{}button.setAttribute('aria-expanded',String(open));button.textContent=L.text(open?'Hide panel preview':'Show panel preview');if (__PANEL_PROFILE__) { if (!open) stopObservationRead(); else void pollInstalledObservations(); installedColourControls?.sync(); installedIntensityControls?.sync(); }requestAnimationFrame(scalePanel);return; }
    if(action==='language'){await changeLanguage((button.dataset as PanelDataset).language,(button.dataset as PanelDataset).languageSource);return;}
    if (action === 'preview-demo') {
      const session = panelProfileSession;
      if (!session || !demoAvailable() || demoBusy || panelPlaying) return;
      const enabled = !demoEnabled;
      demoBusy = true;
      stopObservationRead();
      renderPanel();
      try {
        await setPanelDemo(session, enabled);
        if (session !== panelProfileSession) return;
        demoEnabled = enabled; demoCue = '';
        clearInstalledAction();
        if (enabled) { if (panelPlay) closePanelPlay(); previewDraft = false; panelTab = 'cues'; panelModal = null; }
      } catch (error) {
        if (session === panelProfileSession) toast((error as Error).message);
      } finally {
        if (session === panelProfileSession) { demoBusy = false; renderPanel(); void pollInstalledObservations(); }
      }
      return;
    }
    if (__HOST_PREVIEW__ && isSimulator && action === 'virtual-create') {
      const key=$<HTMLSelectElement>('#virtual-profile')!.value, name=$<HTMLInputElement>('#virtual-name')!.value.trim(), ip=$<HTMLInputElement>('#virtual-ip')!.value;
      if(!M.profiles[key]||virtualPresent.has(key)) return toast('Choose an available virtual profile.');
      const invalid=M.validateNetwork({hostname:'virtual-controller',uplink:'ethernet',ethernet:{mode:'static',ip,mask:'255.255.255.0',gateway:'',dns:''}});
      if(!name||name.length>40||invalid.length) return toast(invalid[0]||'Enter a controller name.');
      if(virtualTargets().some(t=>virtualPresent.has(t.id)&&t.ip===ip)) return toast('That IP address is already used by a virtual controller.');
      virtualMeta[key]={name,ip};virtualPresent.add(key);persistVirtual();setConnected(key,true);render();return;
    }
    if (__HOST_PREVIEW__ && isSimulator && action === 'virtual-remove') { if(!M.profiles[id]) return;virtualPresent.delete(id);persistVirtual();setConnected(id,false);render();return; }
    if(action==='show-all-media'){const type=(button.dataset as PanelDataset).type;if(!draft.targets.some(t=>t.id===id)||!['scene','playlist'].includes(type))return;draft.visibility??=M.visibilityDefaults();draft.visibility.commands[type]=true;(draft.visibility.media[id]??={})[type]=[];render();return;}
    if(action==='restart-pixlite'){if(!requireAdmin()||!canRestart(id)||pendingAction||pendingRestart)return;pendingRestart={id,epoch:adminEpoch,revision:saved.revision,expires:performance.now()+30000};showDialog(`<h2 id="dialog-title">${L.text("Restart PixLite?")}</h2><p>${escape(saved.targets.find(t=>t.id===id)!.name)} · ${escape(saved.targets.find(t=>t.id===id)!.ip)}</p><p>${L.html("Lighting may be interrupted. Startup playback follows the controller configuration. No lighting command will be replayed.")}</p><div class="dialog-actions"><button data-action="cancel-protected">${L.text("Cancel")}</button><button class="primary" data-action="restart-confirm">${L.html("Restart PixLite")}</button></div>`);return;}
    if(action==='restart-confirm'){restartPixLite();return;}
    if(action==='media-type'){mediaType=id as MediaType;mediaFile='';render();return;}
    if(action==='media-select'){mediaType=(button.dataset as PanelDataset).type;mediaFile=(button.dataset as PanelDataset).file;render();return;}
    if(action==='panel-web-access'){cancelProtected();panelModal={type:'access'};renderPanel();return;}
    if(action==='panel-reveal-code'){if(panelModal?.type!=='access'||!canRevealSetupCode())return;panelModal.value='revealed';panelModal.remaining=performance.now()+WEB_CODE_REVEAL_MS;renderPanel();return;}
    if(action==='panel-admin'){if(previewDraft)return;cancelProtected();panelModal={type:'admin',view:adminActive()?'home':'pin',pin:'',error:''};renderPanel();return;}
    if(!__PANEL_PROFILE__&&(action)!.startsWith('local-')){await localCueAction(action,id,button);return;}
    if (action === 'manual-address') {
      if (__PANEL_PROFILE__ && (!requireAdmin() || saving || panelVerifying || panelPlaying || panelControllerDraft.length >= 16)) return;
      const manualFields = __PANEL_PROFILE__ ? `<p>${L.html('Enter the IPv4 address and Ethernet MAC shown for the controller. Save the draft before verifying its identity.')}</p>
        <label>${L.html('Controller MAC')}<input id="manual-controller-mac" maxlength="17" autocomplete="off" spellcheck="false"></label><p id="manual-controller-error" class="field-help" role="alert"></p>` : '';
      showDialog(`<h2 id="dialog-title">${L.html("Connect by IP")}</h2><label>${L.html("Controller IPv4")}<input id="manual-controller-ip" inputmode="decimal" maxlength="15" placeholder="192.168.1.100"></label>
        ${manualFields}<div class="row"><button data-action="dialog-close">${L.text("Cancel")}</button><button data-action="manual-adopt" class="primary">${L.text(__PANEL_PROFILE__ ? "Add to draft" : "Connect")}</button></div>`);
      return;
    }
    if (action === 'manual-adopt') {
      if (__PANEL_PROFILE__) {
        if (!requireAdmin() || saving || panelVerifying || panelPlaying || panelControllerDraft.length >= 16) return;
        const ip = $<HTMLInputElement>('#manual-controller-ip');
        const mac = $<HTMLInputElement>('#manual-controller-mac');
        const message = $('#manual-controller-error');
        if (!ip || !mac || !message) return;
        let device: DiscoveredController;
        try {
          device = manualController(ip.value, mac.value);
        } catch {
          message.textContent = 'Enter a valid controller IPv4 address and unicast Ethernet MAC.';
          return;
        }
        if (panelControllerDraft.some(other => other.mac === device.mac || other.ip === device.ip)) {
          message.textContent = 'This address or MAC is already in the draft.';
          return;
        }
        panelControllerDraft = [...panelControllerDraft, device];
        $<HTMLDialogElement>('#web-dialog').close();
        render();
        return;
      }
      const ip=$<HTMLInputElement>('#manual-controller-ip')!.value, error=M.validateNetworkField('ip',ip);
      if(error) return toast(error);
      const target=virtualTargets().find(t=>virtualPresent.has(t.id)&&t.ip===ip);
      if(!target) return toast('No controller responded at this address. Check the network and try again.');
      if(draft.targets.some(t=>t.id===target.id)) return toast('This controller is already in the setup.');
      draft.targets.push(M.clone(target));$<HTMLDialogElement>('#web-dialog')!.close();render();return;
    }
    if (action === 'installed-group-add' || action === 'installed-group-remove') {
      if (!__PANEL_PROFILE__ || !requireAdmin() || saving || panelPlaying || panelVerifying ||
          !panelProfileSession || panelProfileSession.profile.schemaVersion < 12) return;
      if (action === 'installed-group-add') {
        if (!panelControllerDraft.length || panelGroupDraft.length >= 8) return;
        panelGroupDraft.push(newPanelGroup([panelControllerDraft[0].mac]));
      } else {
        if (draft.pages.some(page=>page.cues.some(cue=>cue.panelGroupPlayback?.group === id)))
          return toast('Change cues that use this group before removing it.');
        panelGroupDraft = panelGroupDraft.filter(group => group.id !== id);
      }
      render(); return;
    }
    if (action === 'add-group') { if(!draft.targets.length||draft.groups.length>=8)return;draft.groups.push({id:'selection-'+Date.now(),name:'New group',members:[draft.targets[0].id]});render();return; }
    if (action === 'remove-group') { if(draft.pages.some(p=>p.cues.some(q=>q.target==='group:'+id)))return toast('Change cues that use this group before removing it.');draft.groups=draft.groups.filter(g=>g.id!==id);render();return; }
    if (action === 'remove-target') { if(draft.groups.some(g=>g.members.includes(id))||draft.pages.some(p=>p.cues.some(q=>q.target===id||Object.hasOwn(q.bindings||{},id))))return toast('Remove this controller from groups and cue mappings first.');draft.targets=draft.targets.filter(t=>t.id!==id);if(draft.protection?.media)delete draft.protection.media[id];if(draft.visibility?.media)delete draft.visibility.media[id];render();return; }
    if (action === 'remove-cue') { const page=currentPage();page.cues=page.cues.filter(q=>q.id!==id);selectedCue=page.cues[0]?.id||'';render();return; }
    if (action === 'remove-page') { if(draft.pages.length<2)return;draft.pages=draft.pages.filter(p=>p.id!==editorPage);editorPage=draft.pages[0].id;if(!draft.pages.some(p=>p.id===draft.display.home))draft.display.home=editorPage;selectedCue=currentPage().cues[0]?.id||'';render();return; }
    if (action === 'load-external') { showDialog(`<h2 id="dialog-title">${L.text("Load the latest saved settings?")}</h2><p>${L.html("This replaces your current unsaved draft with the settings saved in another tab.")}</p><div class="row"><button data-action="dialog-close">${L.html("Keep my draft")}</button><button data-action="load-external-confirm" class="primary">${L.html("Load saved settings")}</button></div>`);return; }
    if (action === 'load-external-confirm') { if(externalProfile){draft=M.clone(saved);pendingPasscode=pendingConfirm='';reEnroll=false;loadExternalProfile(externalProfile);externalProfile=null;}$<HTMLDialogElement>('#web-dialog')!.close();render();return; }
    if (action === 'web-results') { if(lastResult)showDialog(`<h2 id="dialog-title">${escape(lastResult.label)}</h2><p>${escape(L.message(lastResult.status))}</p>${lastResult.results.map(r=>`<p><strong>${escape(r.name)}</strong>: ${escape(L.message(r.status))}<br>${escape(r.detail||'')}</p>`).join('')}<p>${L.html("Unknown results are never retried automatically.")}</p><button data-action="dialog-close">${L.html("Close")}</button>`);return; }
    if (button.closest<HTMLElement>('#panel-screen')! && (locked || asleep || showSplash) && !['panel-wake', 'panel-unlock', 'pin-key', 'pin-unlock', 'splash-dismiss'].includes(action)) return;
    if (action === 'skip-editor') { focusEditor(false); return; }
    if (action === 'section') { const next=id==='monitoring'?'pages':id;if(!isSection(next))return;if(next===section&&!isSimulator){focusEditor();return;}cancelProtected(); section = next; if(!isSimulator&&location.hash!=='#/'+section)history.pushState(null,'','#/'+section); errors = []; render(); if(!isSimulator)window.scrollTo({top:0,behavior:'instant'}); }
    else if (__PANEL_PROFILE__ && action === 'operator-lock-edit') await editOperatorLock();
    else if (__PANEL_PROFILE__ && action === 'operator-lock-save') await saveOperatorLock(button, Number(id));
    else if (action === 'theme') { theme = theme === 'light' ? 'dark' : 'light'; persist(); render(); }
    else if (action === 'select-cue') { selectedCue = id; render(); }
    else if (action === 'move-cue') { const cues = currentPage().cues, i = cues.findIndex(q => q.id === id), j = i + Number((button.dataset as PanelDataset).direction); if (j >= 0 && j < cues.length) [cues[i], cues[j]] = [cues[j], cues[i]]; render(); }
    else if (__PANEL_PROFILE__ && action === 'add-profile-playback-cue') {
      const page = currentPage();
      if (saving || !requireAdmin() || page.cues.length >= 6) return;
      const key = newCueId();
      if (draft.pages.some(page => page.cues.some(cue => cue.id === key))) return toast('Could not create a unique cue. Try again.');
      page.cues.push(customPanelCue(key, 'New cue', true));
      selectedCue = key;
      previewDraft = true;
      render();
    }
    else if (__PANEL_PROFILE__ && action === 'add-light-switch') {
      const binding = lightSwitchSource(currentCue());
      if (saving || !requireAdmin() || !binding) return;
      const on = newCueId(), off = newCueId();
      const pageId = 'switch-' + on.slice(4);
      if (on === off || draft.pages.some(page => page.id === pageId || page.cues.some(cue => cue.id === on || cue.id === off)))
        return toast('Could not create a unique cue. Try again.');
      const onCue = customPanelCue(on, L.text("On"), true, {mac: binding.mac, kind: 'file', file: binding.file, loop: true, colour: null});
      const offCue = customPanelCue(off, L.text("Off (light switch)"), true, {mac: binding.mac, kind: 'blank', file: '', loop: false, colour: null});
      offCue.icon = 'stop';
      draft.pages.push({id: pageId, name: L.text("Lights"), cues: [onCue, offCue]});
      draft.display.home = editorPage = panelPage = pageId;
      selectedCue = on;
      previewDraft = true;
      render();
      return;
    }
    else if (action === 'add-page') { const page: CuePage = { id: 'page-' + Date.now(), name: 'New page', cues: __PANEL_PROFILE__ ? [] : [{ id: 'cue-' + Date.now(), label: 'Return to Live', icon: 'arrow-right', action: 'live', target: draft.targets[0].id, bindings: {}, repeat: 'loop', accent: '#F15A2C', accentMode: 'theme', confirmation: M.confirmationSettings() }] }; draft.pages.push(page); editorPage = page.id; selectedCue = page.cues[0]?.id || ''; render(); }
    else if (action === 'add-cue') { const q: Cue = { id: 'cue-' + Date.now(), label: 'New cue', icon: 'play', action: 'scene', target: draft.targets[0].id, bindings: {}, repeat: 'loop', accent: '#F15A2C', accentMode: 'theme', confirmation: M.confirmationSettings() }; currentPage().cues.push(q); selectedCue = q.id; render(); }
    else if (action === 'save') await saveConfiguration();
    else if (action === 'discard') {
      if (__PANEL_PROFILE__ && saving) return;
      cancelProtected(); paletteEpoch++; assetEpoch++; pendingPasscode = pendingConfirm = ''; reEnroll = false;
      if (__PANEL_PROFILE__) {
        panelDraftConflict = false;
        panelControllerDraft = [...(panelProfileSession?.profile.controllers ?? [])];
        panelGroupDraft = M.clone(panelProfileSession?.profile.groups ?? []);
      }
      draft = M.clone(saved); errors = []; render();
    }
    else if (action === 'preview-saved' || action === 'preview-draft') { cancelProtected(); clearInstalledAction(); demoCue = ''; previewDraft = action === 'preview-draft'; panelModal = null; render(); }
    else if (action === 'panel-tab') { cancelProtected(); if (['network','admin'].includes(panelModal?.type!)) endAdmin(); panelTab = id; if (id === 'intensity' && controlTab === 'colour') controlTab = 'intensity'; panelModal = null; renderPanel(); }
    else if (action === 'panel-browse') { if (!M.commandVisible(config(),'scene')&&!M.commandVisible(config(),'playlist')) return; cancelProtected(); panelBrowseBack = id === 'area' ? 'area' : 'cues'; panelTab = 'scenes'; panelModal = null; renderPanel(); }
    else if (action === 'panel-areas') { cancelProtected(); panelPickerBack = panelTab; panelPickerReturn = ['area','scenes','intensity','colour'].includes(id) ? id : 'area'; panelTab = 'areas'; panelModal = null; renderPanel(); }
    else if (action === 'panel-area-select') { const c = config(), ids = M.members(c,id); if (!ids.length) return; cancelProtected(); panelTarget = id; normalizeOutput(c); selectedLevel = runtime[ids[0]][output]; selectedWhites = [0,0]; mediaFile = ''; panelTab = panelPickerReturn; panelModal = null; renderPanel(); }
    else if (action === 'panel-levels') { if (!operatorTabs(config(),true).some(t => t[0] === 'intensity')) return; cancelProtected(); const ids = M.members(config(),panelTarget); if (!ids.length) return; normalizeOutput(config()); selectedLevel = runtime[ids[0]][output]; controlTab = 'intensity'; panelTab = 'intensity'; panelModal = null; renderPanel(); }
    else if (action === 'panel-back') { cancelProtected(); panelTab = ['cues','area','scenes','intensity','colour'].includes(id) ? id : 'cues'; panelModal = null; renderPanel(); }
    else if (action === 'media-options') { if(panelTab!=='scenes'||!M.mediaAvailability(config(),panelTarget,runtime).ready)return; cancelProtected(); panelModal={type:'media-options'};renderPanel(); }
    else if (action === 'media-repeat-choice') { if(panelModal?.type!=='media-options'||!['loop','once'].includes(id))return; mediaRepeat=id;panelModal=null;renderPanel(); }
    else if (action === 'panel-next' || action === 'panel-prev') changeCuePage(action === 'panel-next' ? 1 : -1);
    else if (action === 'panel-page') selectCuePage(id);
    else if (action === 'cue') { const q = saved.pages.flatMap(p => p.cues).find(q => q.id === id); if (q) { const ids = M.members(saved,q.target); if (!previewDraft && ids.length) { panelTarget = q.target; normalizeOutput(saved); selectedLevel = runtime[ids[0]][output]; } fireCue(q); } }
    else if (action === 'confirm-blank' || action === 'confirm-protected') confirmProtected();
    else if (action === 'cancel-protected') { cancelProtected(); renderPanel(); }
    else if (action === 'panel-cancel') { cancelProtected(); panelModal = null; renderPanel(); }
    else if (action === 'confirmation-page') { if (panelModal?.type === 'protected') { panelModal.page = Math.max(0,((panelModal.page as number) || 0) + Number(id)); renderPanel(); } }
    else if (action === 'result-page') { resultPage = Math.max(0,resultPage + Number(id)); renderPanel(); }
    else if (action === 'media-notice-page') { mediaNoticePage = Math.max(0,mediaNoticePage + Number(id)); renderPanel(); }
    else if (action === 'power-page') { powerPage = Math.max(0,powerPage + Number(id)); renderPanel(); }
    else if (action === 'results') { resultPage = 0; panelModal = { type: 'results' }; renderPanel(); }
    else if (action === 'device-detail') { panelModal = { type: 'device', id }; renderPanel(); }
    else if (['device-intensity', 'device-colour', 'device-media'].includes(action)) { panelTarget = id; selectedLevel = runtime[id][output]; controlTab = action === 'device-colour' ? 'colour' : action === 'device-media' ? 'media' : 'intensity'; panelModal = null; panelTab = action === 'device-colour' ? 'colour' : 'intensity'; selectedWhites = [0, 0]; render(); }
    else if (action === 'device-live') { panelModal = null; returnLive([id]); }
    else if (action === 'control-tab') { if (!operatorTabs(config(),true).some(t => t[0] === id)) return; cancelProtected(); controlTab = id; renderPanel(); }
    else if (action === 'media-play') {
      if (!M.sharedMedia(saved, panelTarget, mediaType, runtime).includes(mediaFile)) return toast('Choose available media for every target.');
      const file = mediaFile, repeat = mediaRepeat;
      runAction('Play ' + friendlyMedia(file), M.members(saved, panelTarget), r => { r.mode = 'Playback'; r.media = file; r.repeat = repeat; r.color = null; r.colorChannels = null; }, '', true, { type: mediaType, bindings: Object.fromEntries(M.members(saved, panelTarget).map(id => [id, file])) }, mediaType);
    }
    else if (action === 'colour-preset') updateColour(id);
    else if (action === 'colour-apply') {
      if (!M.commandVisible(saved, 'colour') || button.closest<HTMLElement>('#panel-screen')! && !M.displaySettings(saved.display).colourPageEnabled) return;
      if ([...document.querySelectorAll<HTMLElement>('[data-colour="hex"]')].some(el => !(el as HTMLInputElement).checkValidity())) return toast('Enter a valid six-digit hex colour.');
      try { const hex = selectedColor, request = M.colourRequest(saved, panelTarget, runtime, hex, selectedWhites); runAction('Colour ' + hex, M.members(saved, panelTarget), (r, id) => { r.mode = 'Colour'; r.media = ''; r.color = hex; r.colorChannels = request.valuesById[id].slice(); }, '', false, null, 'colour', null, request); }
      catch (error) { toast((error as Error).message); }
    }
    else if (action === 'controls-live') returnLive(M.members(saved, panelTarget));
    else if (action === 'device-power') { if (!M.displaySettings(config().display).powerPageEnabled || !config().targets.some(t => t.id === id) || M.profiles[id]?.pwrOut !== true) return; monitorTarget = id; powerPage = 0; panelModal = null; panelTab = 'power'; renderPanel(); }
    else if (action === 'upload-palette') $<HTMLInputElement>('#palette-file')!.click();
    else if (action === 'accent-reset') {if(requireAdmin()&&!saving){draft.palette={...M.paletteSettings(draft.palette),accent:'#F15A2C'};render();}}
    else if (action === 'palette-reset') { paletteEpoch++; draft.palette = M.paletteDefaults(); render(); }
    else if (action === 'palette-template') { const data = { schemaVersion: 1, name: 'Ocean', accent: '#3564C8', colors: [{ name: 'Ocean blue', value: '#3564C8' }, { name: 'Sea green', value: '#187B65' }, { name: 'Neutral', value: '#E8E8E8' }] }; const url = URL.createObjectURL(new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' })); const a = document.createElement('a'); a.href = url; a.download = 'panel-palette.json'; a.click(); setTimeout(() => URL.revokeObjectURL(url), 1000); }
    else if (action === 'intensity-apply' || action === 'intensity-release') { const level = selectedLevel, out = output; if (!M.canSetIntensity(saved, panelTarget, out, runtime)) return toast('Aux 1 must be configured as an output on every selected target.'); runAction(action === 'intensity-apply' ? `Set ${out} ${level}%` : `Release ${out} override`, M.members(saved, panelTarget), r => { r[(out + 'Override') as 'pixelsOverride' | 'auxOverride'] = action === 'intensity-apply'; if (action === 'intensity-apply') r[out] = level; }, '', false, null, out); }
    else if (action === 'panel-sleep' || (__HOST_PREVIEW__ && isSimulator && action === 'preview-wake')) sleepPanel();
    else if (action === 'panel-wake') wakePanel();
    else if (action === 'panel-lock') lockPanel();
    else if (action === 'panel-unlock') { if (!M.displaySettings(config().display).lock.enabled) { locked = false; lastPanelActivity = performance.now(); renderPanel(); } }
    else if (action === 'pin-key') pinKey(id);
    else if (action === 'pin-unlock') await unlockPanel();
    else if (action === 'firmware-select') $<HTMLInputElement>('#firmware-file')!.click();
    else if (__PANEL_PROFILE__ && action === 'installed-ota-status') await runInstalledFirmware('status');
    else if (__PANEL_PROFILE__ && action === 'installed-ota-stage') await runInstalledFirmware('stage');
    else if (__PANEL_PROFILE__ && action === 'installed-ota-activate') await runInstalledFirmware('activate');
    else if (__PANEL_PROFILE__ && action === 'installed-ota-clear' && !installedFirmware.request) {
      if (installedFirmware.stage) await runInstalledFirmware('discard');
      else { installedFirmware.file = null; installedFirmware.error = ''; render(); }
    }
    else if (__HOST_PREVIEW__ && isSimulator && action === 'firmware-demo') await selectFirmware(new File([new Uint8Array(128).fill(42)], 'demo-panel-app.bin', { type: 'application/octet-stream' }), true);
    else if (action === 'firmware-start') startFirmware();
    else if (action === 'firmware-clear' || action === 'firmware-cancel') { firmwareEpoch++; ownFirmware=false; firmware = firmwareDefaults(); render(); }
    else if (__HOST_PREVIEW__ && isSimulator && (action === 'firmware-confirm' || action === 'firmware-rollback')) { if (!firmware.awaitingBoot) return; firmware.awaitingBoot = false; firmware.state = action === 'firmware-confirm' ? 'Simulation complete. No firmware installed.' : 'Simulated rollback complete. Previous firmware retained.'; render(); }
    else if (action === 'upload-splash') $<HTMLInputElement>('#splash-file')!.click();
    else if (action === 'logo-upload') {if(requireAdmin()&&!logoBusy&&!saving&&logoKnown)$<HTMLInputElement>('#logo-file').click();}
    else if (action === 'logo-remove') {if(requireAdmin()&&!logoBusy&&!saving&&logoKnown){++logoEpoch;logoDraft=encodeLogo(0,0,new Uint8ClampedArray());logoDraftURL='';logoError='';render();}}
    else if (action === 'logo-read') loadLogo();
    else if (action === 'logo-save') saveLogo();
    else if (action === 'screensaver-upload') {
      if (screensaver && !screensaverBusy && !saving && requireAdmin()) $<HTMLInputElement>('#screensaver-file').click();
    }
    else if (action === 'screensaver-remove') {
      if (screensaver && !screensaverBusy && !saving && requireAdmin()) {
        screensaverDraft = {mode: screensaverDraft.mode === 2 ? 1 : screensaverDraft.mode, pixels: null, remove: !!screensaver.pixels};
        screensaverDraftURL = '';
        screensaverError = '';
        render();
      }
    }
    else if (action === 'screensaver-reload') void loadScreensaver();
    else if (action === 'screensaver-save') void loadScreensaver(true);
    else if (action === 'remove-splash') { assetEpoch++; draft.display = M.displaySettings(draft.display); draft.display.appearance.image = ''; render(); }
    else if ((__HOST_PREVIEW__ && isSimulator && action === 'preview-boot') || action === 'boot-retry') { if (candidate || busy.size || firmwareBusy()) return toast('Finish the pending operation before previewing startup.'); cancelProtected(); panelModal = null; startBoot(); }
    else if (__HOST_PREVIEW__ && isSimulator && action === 'preview-splash') { showSplash = true; renderPanel(); }
    else if (action === 'splash-dismiss') { showSplash = false; asleep = M.displaySettings(config().display).appearance.wakeEnabled; lastPanelActivity = performance.now(); renderPanel(); }
    else if (__HOST_PREVIEW__ && isSimulator && action === 'simulate-idle') { lastPanelActivity = performance.now() - M.displaySettings(saved.display).lock.autoLock * 1000; checkInactivity(); }
    else if (action === 'discover') {
      if (__PANEL_PROFILE__) {
        if (panelDiscoveryBusy || panelVerifying || panelPlaying || !requireAdmin() || !panelProfileSession) return;
        const epoch = adminEpoch;
        panelDiscovery = null;
        panelDiscoveryBusy = true;
        panelDiscoveryError = '';
        render();
        try {
          const candidates = await discoverPanelControllers(panelProfileSession.code);
          if (epoch === adminEpoch) panelDiscovery = candidates;
        } catch (error) {
          if (epoch === adminEpoch) panelDiscoveryError = error instanceof Error ? error.message : 'Discovery failed.';
        } finally {
          if (epoch === adminEpoch) { panelDiscoveryBusy = false; render(); }
        }
      } else {
        discovered = true;
        addLog('Demo discovery fixtures shown. No packets sent.');
        render();
        toast('Available fixture devices shown.');
      }
    }
    else if (__PANEL_PROFILE__ && action === 'panel-adopt-controller') {
      if (saving || !requireAdmin()) return;
      const device = panelDiscovery?.find(candidate => candidate.mac === id);
      if (!device || panelControllerDraft.length >= 16 ||
          panelControllerDraft.some(other => other.mac === id || other.ip === device.ip)) return;
      panelControllerDraft = [...panelControllerDraft, device];
      render();
    }
    else if (__PANEL_PROFILE__ && action === 'panel-remove-controller') {
      if (saving || panelVerifying || !requireAdmin()) return;
      if (draft.pages.some(page => page.cues.some(cue => cue.panelPlayback?.mac === id))) {
        return toast('Reassign or delete cues using this controller before removing it.');
      }
      if (panelGroupDraft.some(group => group.members.includes(id))) return toast('Remove this controller from groups before removing it.');
      panelControllerDraft = panelControllerDraft.filter(device => device.mac !== id);
      render();
    }
    else if (__PANEL_PROFILE__ && action === 'copy-group-media') {
      if (!saving && requireAdmin()) copyGroupMedia(id);
    }
    else if (__PANEL_PROFILE__ && action === 'panel-verify-controller') {
      if (saving || panelDiscoveryBusy || panelVerifying || panelPlaying || !requireAdmin() || !panelProfileSession) return;
      if (!panelProfileSession.profile.controllers.some(device => device.mac === id)) return;
      const field = $<HTMLInputElement>(`[data-pixlite-password="${CSS.escape(id)}"]`);
      if (!field) return;
      const password = field.value;
      const armNative = $<HTMLInputElement>(`[data-pixlite-native="${CSS.escape(id)}"]`)?.checked === true;
      if (armNative && !password) return toast('Enter the controller Operator password to enable touchscreen credentials.');
      field.value = '';
      await inspectController(id, password, armNative);
    }
    else if (__PANEL_PROFILE__ && action === 'panel-prepare-play') {
      const report = panelVerification?.inspection, mac = panelVerification?.mac;
      const session = panelProfileSession;
      const file = $<HTMLSelectElement>('#panel-live-file')?.value;
      if (section !== 'controls' || previewDraft || panelPlaying || saving || !requireAdmin() ||
          !session || !mac || !report?.playbackEnabled) return;
      const controller = session.profile.controllers.find(entry => entry.mac === mac);
      if (!controller) return;
      const context = {mac, revision: session.profile.revision, epoch: adminEpoch, expires: performance.now() + 30000};
      let summary: string;
      if (id === 'file' && file && report.files?.some(entry => entry.name === file && entry.visible)) {
        const loop = $<HTMLSelectElement>('#panel-live-repeat')?.value === 'loop';
        panelPlay = {...context, action: 'file', file, loop};
        summary = `${escape(file)} · ${L.html(loop ? 'Loop' : 'Play once')}`;
      } else if (id === 'blank' || id === 'live') {
        panelPlay = {...context, action: id};
        summary = id === 'blank' ? 'Blank outputs until another mode is selected.' : 'Return outputs to the configured live inputs.';
      } else return;
      showDialog(`<h2 id="dialog-title">${L.html(id === 'file' ? 'Confirm playback' : id === 'blank' ? 'Confirm Blank' : 'Confirm Return to Live')}</h2><p>${id === 'file' ? summary : L.html(L.message(summary))}</p>
        <p>${escape(controller.model)} · ${escape(controller.ip)}</p>
        <label>${L.html('Operator password (if required)')}<input id="panel-play-password" type="password" maxlength="127" autocomplete="off"></label>
        <div class="row"><button data-action="dialog-close">${L.html('Cancel')}</button><button data-action="panel-confirm-play" class="primary">${L.html(id === 'file' ? 'Play on controller' : id === 'blank' ? 'Blank on controller' : 'Return to Live on controller')}</button></div>`);
    }
    else if (__PANEL_PROFILE__ && action === 'panel-confirm-play') {
      const pending = panelPlay, session = panelProfileSession;
      const password = $<HTMLInputElement>('#panel-play-password')?.value ?? '';
      closePanelPlay();
      if (!pending || !session || pending.epoch !== adminEpoch || pending.revision !== session.profile.revision ||
          pending.expires <= performance.now() || section !== 'controls' || previewDraft || panelPlaying || saving ||
          !requireAdmin()) return;
      if (new TextEncoder().encode(password).length > 127) return toast('Operator password is too long.');
      panelPlaying = true;
      panelVerification = null;
      panelMediaCatalogues.clear(); panelCueReads.clear();
      panelPlayMessage = 'Checking controller before sending…';
      render();
      try {
        const outcome = await playPanelMedia(session.code, pending, password);
        if (pending.epoch === adminEpoch) panelPlayMessage = {
          blocked: 'The action was blocked before sending. Verify the controller again.',
          rejected: 'The controller rejected the command.',
          accepted: 'The controller accepted the command. Readback did not confirm the requested state.',
          unknown: 'Outcome unknown. Verify the controller before taking another action.',
          verified: pending.action === 'file' ? 'Controller readback confirmed the selected file and repeat setting.' :
            pending.action === 'blank' ? 'Controller readback confirmed Blank mode.' : 'Controller readback confirmed Live mode.',
        }[outcome];
      } catch {
        if (pending.epoch === adminEpoch) panelPlayMessage = 'Outcome unknown. Verify the controller before taking another action.';
      } finally { panelPlaying = false; render(); }
    }
    else if (action === 'adopt') { const target = virtualTargets().find(t => t.id === id && virtualPresent.has(t.id)); if (target && !draft.targets.some(t => t.id === target.id) && draft.targets.length < 16) draft.targets.push(M.clone(target)); render(); }
    else if (__HOST_PREVIEW__ && isSimulator && action === 'toggle-online') { if (busy.has(id)) return toast('Wait for the simulated request to finish.'); if (setConnected(id, !runtime[id].online)) transitionConnections(render); else render(); }
    else if (action === 'panel-network') {
      if (previewDraft || candidate || firmwareBusy()) return toast('Finish the pending operation before changing networking.');
      cancelProtected(); panelModal = { type: 'network', view: adminActive() ? 'settings' : 'pin', pin: '', error: '' }; renderPanel();
    }
    else if (action === 'panel-net-key') {
      if (!['network','admin'].includes(panelModal?.type!) || adminBusy) return;
      const m = (panelModal)!, field = m.view === 'field';
      if (!field && (m.view !== 'pin' || performance.now() < adminCooldown)) return;
      if (field && !requireAdmin()) return;
      if(field && !__PANEL_PROFILE__){
        const parts=Array.from({length:4},(_,i)=>(m.value||'').split('.')[i]||'');let index=m.octet??0;
        if(id==='clear'){parts.fill('');index=0;m.replaceOctet=true;}
        else if(id==='backspace'){
          if(m.replaceOctet)parts[index]='';
          else{if(!parts[index]&&index)index--;parts[index]=parts[index].slice(0,-1);}
          m.replaceOctet=false;
        }else if(id==='.'){
          if(!m.replaceOctet&&/^(0|[1-9][0-9]{0,2})$/.test(parts[index])&&Number(parts[index])<=255&&index<3){index++;m.replaceOctet=true;}
        }else if(/^[0-9]$/.test(id)){
          if(m.replaceOctet!==false)parts[index]='';m.replaceOctet=false;
          if(parts[index].length<3)parts[index]+=id;
          if(parts[index].length===3&&Number(parts[index])<=255&&!parts[index].startsWith('0')&&index<3){index++;m.replaceOctet=true;}
        }
        m.value=parts.some(Boolean)?parts.join('.'):'';m.octet=index;m.error='';renderPanel();return;
      }
      const key = 'pin', max = 8;
      if (id === 'clear') m[key] = ''; else if (id === 'backspace') m[key] = (m[key] || '').slice(0,-1);
      else if ((field ? /^[0-9.]$/ : /^[0-9]$/).test(id) && (m[key] || '').length < max) m[key] = (m[key] || '') + id;
      m.error = ''; renderPanel();
    }
    else if (action === 'panel-net-login') { if (['network','admin'].includes(panelModal?.type!) && (panelModal)!.view === 'pin') await authenticateAdmin('admin-login',(panelModal)!.pin || ''); }
    else if (action === 'panel-net-close') { endAdmin(); panelModal = null; render(); }
    else if (action === 'panel-net-relogin') { panelModal = { type: 'network', view: 'pin', pin: '', error: '' }; renderPanel(); }
    else if (action === 'panel-net-mode') {
      if (panelModal?.type !== 'network' || !requireAdmin() || !['dhcp','static'].includes(id) || candidate || firmwareBusy()) return;
      if (id === 'static' && networkDraft.ethernet.mode !== 'static') { const a = M.networkView(networkDraft,automaticSource); networkDraft.ethernet = { mode: 'static', ip: a.ip, mask: a.mask, gateway: '', dns: '' }; }
      else networkDraft.ethernet.mode = id as 'dhcp' | 'static';
      panelModal.view = 'settings'; panelModal.error = ''; render();
    }
    else if (!__PANEL_PROFILE__ && action === 'panel-net-octet') {
      if(panelModal?.type==='network'&&panelModal.view==='field'&&requireAdmin()&&/^[0-3]$/.test(id)){
        panelModal.octet=Number(id);panelModal.replaceOctet=true;renderPanel();
      }
    }
    else if (action === 'panel-net-field') {
      if (panelModal?.type !== 'network' || !requireAdmin() || networkDraft.ethernet.mode !== 'static' || !['ip','mask','gateway','dns'].includes(id) || candidate || firmwareBusy()) return;
      panelModal = { type: 'network', view: 'field', octet:0,replaceOctet:true,field: id as NetworkField, value: networkDraft.ethernet[id as NetworkField], error: '' }; renderPanel();
    }
    else if (action === 'panel-net-clear') { if (panelModal?.type === 'network' && panelModal.view === 'field' && requireAdmin()) { panelModal.value = ''; panelModal.octet=0;panelModal.replaceOctet=true;panelModal.error = ''; renderPanel(); } }
    else if (action === 'panel-net-done' || action === 'panel-net-field-cancel') {
      if (panelModal?.type !== 'network' || panelModal.view !== 'field' || !requireAdmin()) return;
      const m = panelModal;
      if (action === 'panel-net-done') {
        const error = M.validateNetworkField(m.field!, m.value!);
        if (error) { m.error = error; return renderPanel(); }
        networkDraft.ethernet[m.field!] = m.value!;
      }
      panelModal = { type: 'network', view: ['gateway','dns'].includes(m.field!) ? 'routing' : 'settings', error: '' }; render();
    }
    else if (action === 'panel-net-routing' || action === 'panel-net-back') { if (panelModal?.type === 'network' && requireAdmin()) { panelModal.view = action === 'panel-net-routing' ? 'routing' : 'settings'; panelModal.error = ''; renderPanel(); } }
    else if (action === 'panel-net-apply') { if (panelModal?.type === 'network' && panelModal.view === 'settings') applyNetwork(true); }
    else if (['admin-setup', 'admin-login', 'admin-change'].includes(action)) await authenticateAdmin(action);
    else if (action === 'services-read' || action === 'services-save') {await installedServices.run(action==='services-save');}
    else if (action === 'osc-read' || action === 'osc-save') {await installedOsc?.run(action==='osc-save');}
    else if (action === 'identify-panel') {
      if(!adminActive()||identifyRequest||saving||boot.active)return;
      if(!__PANEL_PROFILE__&&identifyPreviewUntil>performance.now()){
        identifyMessage='Identification is already running.';identifyFailed=true;render();return;
      }
      const request=new AbortController(),epoch=adminEpoch;
      identifyRequest=request;identifyMessage='';identifyFailed=false;render();
      try {
        if(__PANEL_PROFILE__){
          const session=panelProfileSession;if(!session)return;
          await identifyPanel(session.code,request.signal);
          if(epoch!==adminEpoch)return;
          identifyMessage='Identification requested.';
        }else{
          await import('./identify-preview.css');
          if(epoch!==adminEpoch)return;
          identifyPreviewUntil=performance.now()+identifyDurationMs;
          identifyMessage='Preview only';
          setTimeout(()=>{identifyPreviewUntil=0;renderPanel();},identifyDurationMs);
        }
      }catch(error){
        if(epoch!==adminEpoch)return;
        if(error instanceof PanelEthernetAccessError){endAdmin(error.message);return;}
        identifyFailed=true;identifyMessage=error instanceof Error?error.message:identifyUnconfirmed;
      }finally{if(epoch===adminEpoch){identifyRequest=null;render();}}
    }
    else if (action === 'admin-logout') endAdmin();
    else if (__HOST_PREVIEW__ && isSimulator && action === 'admin-expire' && adminActive()) { adminUntil = performance.now(); checkAdminExpiry(); }
    else if (__PANEL_PROFILE__ && action === 'installed-network-read') await refreshInstalledEthernet();
    else if (__PANEL_PROFILE__ && action === 'installed-network-apply') await changeInstalledNetwork('apply');
    else if (__PANEL_PROFILE__ && action === 'installed-adar-save') await saveInstalledAdar();
    else if (__PANEL_PROFILE__ && action === 'installed-adar-reload' && installedAdar?.available && !ethernetRequest && requireAdmin()) {
      adarDraft = {enabled: installedAdar.enabled, name: installedAdar.name, epoch: installedAdar.epoch}; render();
    }
    else if (__PANEL_PROFILE__ && action === 'installed-network-keep') await changeInstalledNetwork('keep');
    else if (__PANEL_PROFILE__ && action === 'installed-network-restore') await changeInstalledNetwork('restore');
    else if (__PANEL_PROFILE__ && action === 'installed-clock-set') await refreshInstalledEthernet(true);
    else if (action === 'network-apply') applyNetwork();
    else if (action === 'network-keep' || action === 'network-rollback') finishNetwork(action === 'network-keep');
    else if (action === 'export') {
      const session = panelProfileSession;
      if (__PANEL_PROFILE__ && (!session || !adminActive() || saving || firmwareBusy())) return;
      const data = __PANEL_PROFILE__ && session ? exportPanelBackup(session, M.defaults()) : JSON.stringify(M.backup(saved, network), null, 2);
      const url = URL.createObjectURL(new Blob([data], {type: 'application/json'}));
      const link = document.createElement('a');
      link.href = url; link.download = __PANEL_PROFILE__ ? 'advatek-panel-configuration.json' : 'advatek-touch-backup.json'; link.click();
      setTimeout(() => URL.revokeObjectURL(url), 1000);
      toast(__PANEL_PROFILE__ ? 'Saved panel configuration exported without credentials.' : 'Saved mock backup exported without credentials.');
    }
    else if (action === 'import') $<HTMLInputElement>('#import-file')!.click();
    else if (__HOST_PREVIEW__ && isSimulator && action === 'clear-log') { log = []; render(); }
    else if (__HOST_PREVIEW__ && isSimulator && action === 'reset') { showDialog(`<h2 id="dialog-title">${L.text("Reset the offline mock?")}</h2><p>${L.text("Restore the example devices, cues and network settings in this browser only.")}</p><div class="dialog-actions"><button data-action="dialog-close">${L.text("Cancel")}</button><button data-action="reset-confirm" class="primary">${L.html("Reset demo")}</button></div>`); }
    else if (action === 'factory-reset') { showDialog(`<h2 id="dialog-title">${L.text("Factory reset this mock?")}</h2><p>${L.text("Remove saved controllers, cues, artwork, passcodes and network settings in this browser. The panel will return to Ethernet setup with no controllers connected.")}</p><div class="dialog-actions"><button data-action="dialog-close">${L.text("Cancel")}</button><button data-action="factory-reset-confirm" class="primary">${L.html("Factory reset")}</button></div>`); }
    else if (action === 'dialog-close') {
      if (panelPlay) closePanelPlay();
      else $<HTMLDialogElement>('#web-dialog')!.close();
    }
    else if ((__HOST_PREVIEW__ && isSimulator && action === 'reset-confirm') || action === 'factory-reset-confirm' || action === 'panel-reset-confirm') { const factoryReset=action!=='reset-confirm';
      if(action==='panel-reset-confirm'){
        const request=pendingPanelReset;pendingPanelReset=null;
        if(!panelResetReady()||!requireAdmin()||!request||request.epoch!==adminEpoch||request.revision!==saved.revision||performance.now()>=request.expires||panelModal?.type!=='admin'||panelModal.view!=='reset'||panelModal.value!=='acknowledged'){
          if(panelModal?.type==='admin'&&panelModal.view==='reset'){panelModal.view='maintenance';panelModal.error='Reset confirmation expired. Review it again.';}
          renderPanel();return;
        }
      }
      if(factoryReset){++logoEpoch;logoRecord=encodeLogo(0,0,new Uint8ClampedArray());logoDraft=logoRecord;logoURL=logoDraftURL='';logoKnown=true;logoError='';try{localStorage.removeItem(LOGO_STORAGE);}catch{/* Offline storage may be unavailable. */}}
      const interrupted=[...busy]; cancelProtected();bootEpoch++; boot.active = false; cueFeedbackUntil=0; clearTimeout(cueFeedbackTimer); cueGesture=null; suppressCueClick=false; bootAssetsUnavailable.clear(); for (const t of timers) clearTimeout(t); timers.clear(); busy.clear(); ownBusy.clear(); clearInterval(rollbackTimer); candidate = null; if(action === 'reset-confirm'){virtualPresent=new Set(Object.keys(M.media));virtualMeta={};persistVirtual();} saved = factoryReset ? M.factoryDefaults() : M.defaults(); if (factoryReset) section = 'devices'; theme = 'light'; draft = M.clone(saved); network = M.networkDefaults(); networkDraft = M.clone(network); if(!factoryReset)initRuntime();else for(const id of interrupted){if(runtime[id])runtime[id].result='Unknown';} firmwareEpoch++; ownFirmware=false; firmware = firmwareDefaults(); pendingAction = null; paletteEpoch++; assetEpoch++; adminEpoch++; adminRecord = null; adminInitial = true; initialAdminCode=factoryReset?defaultAdminCode():'0000'; automaticSource = 'dhcp'; adminUntil = 0; adminBusy = false; adminError = ''; adminCooldown = 0; passcodeRecord = null; pendingPasscode = pendingConfirm = ''; reEnroll = false; enteredPasscode = ''; unlockError = ''; attempts = 0; cooldownUntil = 0; verifying = false; showSplash = false; lastPanelActivity = performance.now(); mediaType = 'scene'; mediaFile = ''; mediaRepeat = 'loop'; controlTab = 'intensity'; selectedColor = '#F15A2C'; selectedWhites = [0, 0]; monitorTarget = 'facade'; log = []; lastResult = null; panelModal = null; locked = asleep = previewDraft = false; panelPage = editorPage = 'main'; selectedCue = saved.pages[0].cues[0]?.id || ''; panelTab = 'cues'; panelTarget = saved.groups.length ? 'group:lobby' : saved.targets[0]?.id || ''; selectedLevel = 70; output = 'pixels'; scenario = 'normal'; if($<HTMLSelectElement>('#scenario'))$<HTMLSelectElement>('#scenario')!.value = 'normal'; errors = []; discovered = false; activeCue = ''; persist(); $<HTMLDialogElement>('#web-dialog')!.close(); languageEpoch++;languageBusy=false;L.reset();render(); }
  });
  document.addEventListener('input', event => {
    const el = event.target as HTMLInputElement; if(!isSimulator&&!el.closest<HTMLElement>('#panel-screen')!&&!adminActive()&&!['admin-login'].includes(el.id))return;
    if(__PANEL_PROFILE__&&el.hasAttribute('data-services')){installedServices.edit(el);return;}
    if(installedOsc&&el instanceof HTMLInputElement&&el.hasAttribute('data-osc')){installedOsc.edit(el,false);return;}
    if (__PANEL_PROFILE__ && el.hasAttribute('data-installed-network') && el.tagName === 'INPUT') {
      const key = el.getAttribute('data-installed-network');
      if (installedNetworkDraft && !ethernetRequest && installedEthernet?.phase === 'idle' &&
          (key === 'ipv4' || key === 'netmask' || key === 'gateway' || key === 'dns')) installedNetworkDraft[key] = el.value;
      return;
    }
    if (__PANEL_PROFILE__ && el.hasAttribute('data-installed-adar')) {
      if (adarDraft && !ethernetRequest && !adarUncertain && adminActive()) {
        if (el.dataset.installedAdar === 'name') adarDraft.name = el.value;
        else if (el.dataset.installedAdar === 'enabled') adarDraft.enabled = el.checked;
      }
      return;
    }
    if(el.hasAttribute('data-local-label')){if(panelModal?.type==='admin'&&adminActive())(panelModal.cue)!.label=(el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value;return;}
    if(el.hasAttribute('data-cue-colour')||el.hasAttribute('data-cue-white')){const q=currentCue();q.colour??=cueColour(q.target);const l=M.colourLayout(draft,q.target,runtime);if(l.available){q.colour.type=l.type;q.colour.kind=l.kind;}if(el.hasAttribute('data-cue-colour'))q.colour.hex=(el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value.toUpperCase();else q.colour.whites[Number(((el as HTMLElement).dataset as PanelDataset).cueWhite)]=Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value);changed();return;}
    if(el.hasAttribute('data-media-message')){editMediaProtection(el,false);return;}
    if (el.hasAttribute('data-cue-confirmation')) { currentCue().confirmation = { ...M.confirmationSettings(currentCue().confirmation), message: (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value }; changed(); }
    else if (el.hasAttribute('data-protection-message')) { if(commandReason(draft,((el as HTMLElement).dataset as PanelDataset).protectionMessage)||!M.protectionSettings(draft.protection).commands[((el as HTMLElement).dataset as PanelDataset).protectionMessage]?.enabled)return; draft.protection = M.protectionSettings(draft.protection); draft.protection.commands[((el as HTMLElement).dataset as PanelDataset).protectionMessage].message = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (el.id === 'new-passcode' || el.id === 'confirm-passcode') { if (el.id === 'new-passcode') pendingPasscode = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; else pendingConfirm = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (((el as HTMLElement).dataset as PanelDataset).appearance && el.tagName === 'INPUT' && !['checkbox','color'].includes((el as HTMLInputElement).type)) { draft.display = M.displaySettings(draft.display); assignDraftField(draft.display.appearance, ((el as HTMLElement).dataset as PanelDataset).appearance, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); changed(); }
    else if (((el as HTMLElement).dataset as PanelDataset).colour) updateColour((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value, el);
    else if (((el as HTMLElement).dataset as PanelDataset).colourChannel !== undefined) { const i = Number(((el as HTMLElement).dataset as PanelDataset).colourChannel), value = Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); if (previewDraft || !Number.isInteger(value) || value < 0 || value > 255) return; if (i < 3) { const channels = (M.rgb(selectedColor))!; channels[i] = value; updateColour('#' + channels.map(c => c.toString(16).padStart(2, '0')).join('')); } else if (i < (M.colourLayout(config(), panelTarget, runtime).labels?.length)!) { selectedWhites[i - 3] = value; updateColour(selectedColor); } }
    else if (el.id === 'panel-level' || el.hasAttribute('data-intensity-level')) { selectedLevel = Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); if ($<HTMLElement>('#p-requested')) $<HTMLElement>('#p-requested')!.textContent = L.percent(selectedLevel); if ($<HTMLElement>('#panel-screen .p-intensity .p-subvalue')) $<HTMLElement>('#panel-screen .p-intensity .p-subvalue').textContent=panelIntensitySummary(config()); document.querySelectorAll<HTMLElement>('[data-intensity-value]').forEach(x => x.textContent = L.percent(selectedLevel)); document.querySelectorAll<HTMLElement>('#panel-level,[data-intensity-level]').forEach(x => (x as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value = String(selectedLevel)); }
    else if (((el as HTMLElement).dataset as PanelDataset).field === 'brightness') { draft.display.brightness = Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); $<HTMLElement>('#brightness-label')!.textContent = L.percent(Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)); changed(); }
    else if (['cue-label', 'page-name'].includes(((el as HTMLElement).dataset as PanelDataset).field)) { if (((el as HTMLElement).dataset as PanelDataset).field === 'cue-label') currentCue().label = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; else currentPage().name = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (((el as HTMLElement).dataset as PanelDataset).targetName) { draft.targets.find(t => t.id === ((el as HTMLElement).dataset as PanelDataset).targetName)!.name = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (el.dataset.installedGroupName || el.dataset.installedGroupMember) {
      if (!__PANEL_PROFILE__ || !requireAdmin() || saving || panelPlaying || panelVerifying) return;
      const group = panelGroupDraft.find(group => group.id === (el.dataset.installedGroupName || el.dataset.installedGroupMember));
      if (!group) return;
      if (el.dataset.installedGroupName) { group.name = el.value; changed(); }
      else if (panelControllerDraft.some(controller => controller.mac === el.value)) {
        group.members = panelControllerDraft.filter(controller => controller.mac === el.value ? el.checked : group.members.includes(controller.mac)).map(controller => controller.mac);
        rebaseGroupCues(group);
        render();
      }
    }
    else if (((el as HTMLElement).dataset as PanelDataset).groupName) { draft.groups.find(g => g.id === ((el as HTMLElement).dataset as PanelDataset).groupName)!.name = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (((el as HTMLElement).dataset as PanelDataset).network && el.tagName === 'INPUT') { if (!requireAdmin() || adminBusy || candidate || firmwareBusy()) return; if (((el as HTMLElement).dataset as PanelDataset).network === 'hostname') networkDraft.hostname = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; else assignDraftField(networkDraft[networkDraft.uplink], ((el as HTMLElement).dataset as PanelDataset).network, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); }
  });
  document.addEventListener('change', event => {
    const el = event.target as HTMLInputElement, field = (((el as HTMLElement).dataset as PanelDataset).field)!; if(!isSimulator&&!el.closest<HTMLElement>('#panel-screen')!&&!adminActive())return;
    if(__PANEL_PROFILE__&&el.hasAttribute('data-services')){installedServices.edit(el);return;}
    if(installedOsc&&el instanceof HTMLInputElement&&el.hasAttribute('data-osc')){installedOsc.edit(el,true);return;}
    if (__PANEL_PROFILE__ && el.closest('#panel-screen')) {
      if (panelTab !== 'scenes' || asleep || locked || boot.active || !(el instanceof HTMLSelectElement)) return;
      if (panelModal) return;
      if (el.hasAttribute('data-preview-media-target') && installedMediaControllers().some(controller => controller.mac === el.value)) {
        installedMedia.mac = el.value;
        installedMedia.file = '';
        installedMedia.page = 0;
        renderPanel();
      }
      return;
    }
    if(el.hasAttribute('data-reset-ack')){
      if(panelModal?.type!=='admin'||panelModal.view!=='reset'||!requireAdmin())return;
      panelModal.value=(el as HTMLInputElement).checked?'acknowledged':'';renderPanel();return;
    }
    if(el.hasAttribute('data-local-field')){if(panelModal?.type!=='admin'||!requireAdmin())return;const q=(panelModal.cue)!;assignDraftField(q, ((el as HTMLElement).dataset as PanelDataset).localField, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value);q.bindings={};if(q.action==='colour')q.colour=cueColour(q.target);renderPanel();return;}
    if(el.hasAttribute('data-local-member')){(panelModal)!.member=Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value);renderPanel();return;}
    if(el.hasAttribute('data-media-protection')){editMediaProtection(el,true);return;}
    if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-address-source')) { if (['dhcp','autoip'].includes((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)) automaticSource = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; render(); }
    else if(el.hasAttribute('data-power-page')){if(!__PANEL_PROFILE__&&!draft.targets.some(t=>M.profiles[t.id].pwrOut))return;draft.display.powerPageEnabled=(el as HTMLInputElement).checked;render();}
    else if (__PANEL_PROFILE__ && el instanceof HTMLSelectElement && el.hasAttribute('data-panel-white-order')) {
      if (!requireAdmin() || saving || panelVerifying || panelPlaying) return;
      const order = el.value;
      if (order !== 'unassigned' && order !== 'warm-cool' && order !== 'cool-warm') return;
      const mac = el.getAttribute('data-panel-white-order');
      if (!panelControllerDraft.some(controller => controller.mac === mac)) return;
      cancelProtected();
      panelControllerDraft = panelControllerDraft.map(controller => controller.mac === mac ? {...controller, whiteOrder: order} : controller);
      render();
    }
    else if (el instanceof HTMLInputElement && el.hasAttribute('data-colour-preset')) {
      if(!requireAdmin()||saving)return;
      const index=Number(el.dataset.colourPreset);
      if(!Number.isInteger(index)||index<0||index>2||el.value.length!==7||!/^#[0-9a-fA-F]{6}$/.test(el.value))return;
      const colours=M.colourPresets(draft.display.colourPresets);colours[index]=el.value.toUpperCase();
      draft.display.colourPresets=colours;render();
    }
    else if (el.hasAttribute('data-colour-page')) { draft.display.colourPageEnabled = (el as HTMLInputElement).checked; render(); }
    else if (el.hasAttribute('data-white-order')) { if(runtime[((el as HTMLElement).dataset as PanelDataset).whiteOrder]?.colorType!=='RGBWX')return; draft.targets.find(t => t.id === ((el as HTMLElement).dataset as PanelDataset).whiteOrder)!.whiteOrder = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value as import('./types.ts').WhiteOrder; render(); }
    else if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-pixel-colour-type')) { const id = ((el as HTMLElement).dataset as PanelDataset).pixelColourType; if (busy.has(id)) return toast('Wait for this target to finish its simulated action.'); if (['RGB','RGBW','RGBWX',''].includes((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)) { cancelProtected(); runtime[id].colorType = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; selectedWhites = [0, 0]; render(); } }
    else if (el instanceof HTMLInputElement && el.hasAttribute('data-interface-accent')) {
      if(!requireAdmin()||saving||(__PANEL_PROFILE__&&(panelProfileSession?.profile.schemaVersion??0)<14))return;
      if(!/^#[0-9a-fA-F]{6}$/.test(el.value))return;
      draft.palette={...M.paletteSettings(draft.palette),accent:el.value.toUpperCase()};render();
    }
    else if (el.id === 'palette-file'  && ((el as HTMLInputElement).files)![0]) { const file = ((el as HTMLInputElement).files)![0]; (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value = ''; uploadPalette(file); }
    else if (el.hasAttribute('data-cue-protected')) { currentCue().confirmation = { ...M.confirmationSettings(currentCue().confirmation), enabled: (el as HTMLInputElement).checked }; render(); }
    else if (el.hasAttribute('data-protection')) { if(commandReason(draft,((el as HTMLElement).dataset as PanelDataset).protection))return; draft.protection = M.protectionSettings(draft.protection); draft.protection.commands[((el as HTMLElement).dataset as PanelDataset).protection].enabled = (el as HTMLInputElement).checked; render(); }
    else if (__HOST_PREVIEW__ && isSimulator && el.id === 'scenario') { scenario = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; let phaseChanged = false; for (const t of saved.targets) phaseChanged = setConnected(t.id, true) || phaseChanged; if (scenario === 'offline' && saved.targets.length) phaseChanged = setConnected((saved.targets.at(-1))!.id, false) || phaseChanged; if (phaseChanged) transitionConnections(render); else render(); }
    else if (el instanceof HTMLInputElement && el.id === 'firmware-file' && el.files?.[0]) {
      const file = el.files[0];
      el.value = '';
      if (!__PANEL_PROFILE__) selectFirmware(file);
      else if (adminActive() && installedFirmware.status?.state === 'ready' && !installedFirmware.request && !installedFirmware.stage) {
        installedFirmware.file = validFirmwareFile(file) ? file : null;
        installedFirmware.error = installedFirmware.file ? '' : 'Choose a signed .bin app between 8 KiB and 5 MiB in whole 4 KiB sectors.';
        render();
      }
    }
    else if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-firmware-scenario')) { if (!firmwareBusy()) firmware.scenario = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; }
    else if (el.id === 'splash-file' && ((el as HTMLInputElement).files)![0]) { const file = ((el as HTMLInputElement).files)![0]; (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value = ''; uploadImage(file); }
    else if (el instanceof HTMLInputElement && el.id === 'logo-file' && el.files?.[0]) {const file=el.files[0];el.value='';chooseLogo(file);}
    else if (el instanceof HTMLInputElement && el.id === 'screensaver-file' && el.files?.[0]) {
      const file = el.files[0]; el.value = ''; void chooseScreensaver(file);
    }
    else if (el instanceof HTMLSelectElement && el.hasAttribute('data-screensaver-mode') && screensaver && !screensaverBusy && !saving && requireAdmin()) {
      const mode = Number(el.value);
      if (mode === 0 || mode === 1 || (mode === 2 && !screensaverDraft.remove && (screensaverDraft.pixels || screensaver.pixels))) {
        screensaverDraft.mode = mode;
        render();
      }
    }
    else if (((el as HTMLElement).dataset as PanelDataset).appearance) {
      draft.display = M.displaySettings(draft.display);
      assignDraftField(draft.display.appearance, ((el as HTMLElement).dataset as PanelDataset).appearance,
        (el as HTMLInputElement).type === 'checkbox' ? (el as HTMLInputElement).checked : (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value);
      // Text edits already update on input. Replacing the navigation on blur loses its first click.
      if (el instanceof HTMLInputElement && !['checkbox', 'color'].includes(el.type)) changed();
      else render();
    }
    else if (((el as HTMLElement).dataset as PanelDataset).lock) { draft.display = M.displaySettings(draft.display); assignDraftField(draft.display.lock, ((el as HTMLElement).dataset as PanelDataset).lock, (el as HTMLInputElement).type === 'checkbox' ? (el as HTMLInputElement).checked : Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)); render(); }
    else if (el.hasAttribute('data-command-visibility')) { if(commandReason(draft,((el as HTMLElement).dataset as PanelDataset).commandVisibility))return; draft.visibility ??= M.visibilityDefaults(); draft.visibility.commands[((el as HTMLElement).dataset as PanelDataset).commandVisibility] = (el as HTMLInputElement).checked; render(); }
    else if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-catalogue-file')) {
      const id = ((el as HTMLElement).dataset as PanelDataset).catalogueFile, type = ((el as HTMLElement).dataset as PanelDataset).type, file = ((el as HTMLElement).dataset as PanelDataset).file, r = runtime[id];
      if (!r?.sdInserted || !M.media[id]?.[type]?.includes(file)) return render();
      const files = new Set(r.fixtureCatalogue[type]);
      if ((el as HTMLInputElement).checked) files.add(file); else files.delete(file);
      r.fixtureCatalogue[type] = M.media[id][type].filter((f: string) => files.has(f)); refreshCatalogue(id);
      addLog(`${id}: simulated controller contents changed. ${M.connectionReady(r, performance.now()) ? 'Media list refreshed.' : 'Cached list retained until stable reconnect.'} No output action.`); render();
    }
    else if (el.hasAttribute('data-media-visibility')) { draft.visibility ??= M.visibilityDefaults(); const id = ((el as HTMLElement).dataset as PanelDataset).mediaVisibility, type = ((el as HTMLElement).dataset as PanelDataset).type, file = ((el as HTMLElement).dataset as PanelDataset).file; const media = draft.visibility.media[id] ??= {}; const hidden = media[type] || []; media[type] = (el as HTMLInputElement).checked ? hidden.filter(f => f !== file) : [...new Set([...hidden, file])]; render(); }
    else if (field === 'confirm-touch' && __PANEL_PROFILE__ && (panelProfileSession?.profile.schemaVersion ?? 0) >= 18) {
      const cue = currentCue();
      if (!cue) return;
      if ((el as HTMLInputElement).checked) cue.confirmTouch = true;
      else delete cue.confirmTouch;
      render();
    }
    else if (el.hasAttribute('data-cue-visibility') || field === 'cue-visible') { const cue = (field === 'cue-visible' ? currentCue() : draft.pages.flatMap(p => p.cues).find(q => q.id === ((el as HTMLElement).dataset as PanelDataset).cueVisibility))!; cue.visible = (el as HTMLInputElement).checked; render(); }
    else if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-sd-inserted')) { const id = ((el as HTMLElement).dataset as PanelDataset).sdInserted; runtime[id].sdInserted = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value === 'true'; refreshCatalogue(id); render(); }
    else if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-aux-mode')) { const id = ((el as HTMLElement).dataset as PanelDataset).auxMode; if (busy.has(id)) { render(); return toast('Wait for this target to finish its simulated action.'); } if (['Off', 'DMX512In', 'DMX512Out'].includes((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)) runtime[id].auxMode = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; render(); }
    else if (el.hasAttribute('data-media-type')) { if (['scene', 'playlist'].includes((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)) mediaType = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value as MediaType; mediaFile = ''; render(); }
    else if (el.hasAttribute('data-media-file')) { mediaFile = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; render(); }
    else if (el.hasAttribute('data-media-repeat')) { if (['loop', 'once'].includes((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value)) mediaRepeat = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; render(); }
    else if (el.id === 'panel-target' || el.hasAttribute('data-control-target')) { cancelProtected(); selectedWhites = [0, 0]; panelTarget = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; const ids = M.members(config(), panelTarget); selectedLevel = runtime[ids[0]][output]; render(); }
    else if(el.hasAttribute('data-diagnostic-target')){cancelProtected();diagnosticTarget=(el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value;render();}
    else if(__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-diagnostic-condition')){const id=((el as HTMLElement).dataset as PanelDataset).diagnosticCondition;runtime[id].diagnostics=M.diagnosticsFixture(virtualTargets().find(t=>t.id===id)!.ip,(el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value);render();}
    else if (el.hasAttribute('data-monitor-target')) { monitorTarget = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; powerPage = 0; render(); }
    else if (__HOST_PREVIEW__ && isSimulator && el.hasAttribute('data-monitor-condition')) { const id = ((el as HTMLElement).dataset as PanelDataset).monitorCondition; runtime[id].telemetry = M.telemetryFixture(id, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); render(); }
    else if (el.id === 'panel-output' || el.hasAttribute('data-intensity-output')) { if (M.canSetIntensity(config(), panelTarget, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value, runtime)) { output = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value as Output; const ids = M.members(config(), panelTarget); selectedLevel = runtime[ids[0]][output]; } render(); }
    else if (el instanceof HTMLInputElement && el.id === 'import-file' && el.files?.[0]) {
      const file = el.files[0];
      if (__PANEL_PROFILE__) { el.value = ''; void importInstalledBackup(file); return; }
      if (file.size > 1048576) { toast('Backup exceeds 1 MiB.'); el.value = ''; return; }
      const epoch=++assetEpoch, access=adminEpoch, reader = new FileReader(); reader.onload = () => { if(epoch!==assetEpoch||access!==adminEpoch)return;if(!isSimulator&&!requireAdmin())return;try { const b = M.restore(JSON.parse(reader.result as string)); cancelProtected(); paletteEpoch++; assetEpoch++; pendingPasscode = pendingConfirm = ''; reEnroll = M.displaySettings(b.config.display).lock.enabled; draft = b.config; networkDraft = b.network; editorPage = draft.pages[0].id; selectedCue = draft.pages[0].cues[0]?.id || ''; errors = []; section = 'pages'; render(); toast('Imported to draft. Network has not been applied.'); } catch (e) { toast((e as Error).message); } }; reader.onerror = () => toast('Could not read backup.'); reader.readAsText(file); (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value = '';
    }
    else if (field === 'editor-page') { editorPage = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; selectedCue = currentPage().cues[0]?.id || ''; render(); }
    else if (__PANEL_PROFILE__ && field === 'move-profile-cue' && el instanceof HTMLSelectElement) {
      const source = currentPage(), cue = currentCue();
      const destination = draft.pages.find(page => page.id === el.value);
      if (!cue || !destination || destination === source || destination.cues.length >= 6) return;
      source.cues = source.cues.filter(tile => tile.id !== cue.id);
      destination.cues.push(cue);
      editorPage = destination.id;
      selectedCue = cue.id;
      render();
    }
    else if (__PANEL_PROFILE__ && el instanceof HTMLSelectElement && field?.startsWith('profile-playback-')) {
      if (!requireAdmin() || saving) return;
      const cue = currentCue(), binding = cue?.panelPlayback;
      if (!cue) return;
      const groupBinding = cue.panelGroupPlayback;
      if (field === 'profile-playback-controller' || field === 'profile-playback-add') {
        const add = field === 'profile-playback-add';
        const available = editablePanelControllers();
        let value = el.value;
        if (add) {
          const plan = cueAddition(cue,value,available);
          if (!plan) return;
          const group = plan.match ?? newPanelGroup(plan.members);
          if (!plan.match) panelGroupDraft.push(group);
          if (groupBinding) {
            groupBinding.group = group.id;
            if (groupBinding.kind==='file') groupBinding.files = groupFiles(group.members,groupBinding.files);
          }
          value = 'group:'+group.id;
        }
        if (!value) {delete cue.panelPlayback; delete cue.panelGroupPlayback;}
        else if (value.startsWith('group:') && panelProfileSession && panelProfileSession.profile.schemaVersion >= 13) {
          const group = panelGroupDraft.find(group=>'group:'+group.id === value);
          if (group && groupBinding?.group !== group.id) {
            // Only retain the original selection on the exact same controller.
            // Colour requires a new layout check whenever the targets change.
            const source = binding && binding.kind !== 'colour' && group.members.includes(binding.mac) ? binding : null;
            const retained = groupBinding?.kind === 'file' && groupBinding.files?.some(row=>group.members.includes(row.mac))
              ? groupBinding : null;
            const kind = source?.kind ?? 'file', media = kind === 'file';
            cue.panelGroupPlayback = {group:group.id,kind,loop:media && (source?.loop ?? retained?.loop ?? true),
              mediaType:media ? retained?.mediaType ?? (source?.file.endsWith('.pl') ? 'playlist' : 'scene') : null,
              files:media ? groupFiles(group.members,source ? [source] : retained?.files ?? null) : null,colour:null};
            delete cue.panelPlayback;
          }
        } else if (value !== binding?.mac && available.some(device=>device.mac===value)) {
          const member = groupBinding && panelGroupDraft.find(g=>g.id===groupBinding.group)?.members.includes(value)
            && groupBinding.kind !== 'colour' ? groupBinding : null;
          const kind = binding?.kind ?? member?.kind ?? 'file';
          const file = member?.files?.find(row=>row.mac===value)?.file ?? '';
          cue.panelPlayback = {mac:value, file, loop:kind === 'file' && (member?.loop ?? true), kind, colour:null};
          delete cue.panelGroupPlayback;
        }
      } else if (groupBinding && field === 'profile-playback-group-kind' &&
          (el.value === 'file' || el.value === 'live' || el.value === 'blank' || el.value === 'colour')) {
        const group = panelGroupDraft.find(group=>group.id === groupBinding.group);
        cue.panelGroupPlayback = {...groupBinding,kind:el.value,loop:el.value === 'file',colour:null,
          mediaType:el.value === 'file' ? 'scene':null,
          files:el.value === 'file' ? group?.members.map(mac=>({mac,file:''})) ?? [] : null};
      } else if (groupBinding?.kind === 'file' && field === 'profile-playback-group-media' &&
          (el.value === 'scene' || el.value === 'playlist')) {
        groupBinding.mediaType = el.value;
        groupBinding.files?.forEach(entry=>entry.file='');
      } else if (groupBinding?.kind === 'file' && field === 'profile-playback-group-repeat' && ['loop','once'].includes(el.value)) {
        groupBinding.loop = el.value === 'loop';
      } else if (groupBinding?.kind === 'file' && field === 'profile-playback-group-file') {
        const entry = groupBinding.files?.find(entry=>entry.mac === el.dataset.memberMac);
        const device = panelControllerDraft.find(device=>device.mac === entry?.mac);
        const report = entry && panelMediaCatalogues.get(entry.mac);
        if (entry && (!el.value || report && report.ip === device?.ip && report.revision === panelProfileSession?.profile.revision &&
            report.files.has(el.value) && el.value.endsWith(groupBinding.mediaType === 'scene' ? '.scn':'.pl'))) entry.file = el.value;
      } else if (field === 'profile-playback-kind' && binding && (el.value === 'file' || el.value === 'live' || el.value === 'blank' || el.value === 'colour')) {
        cue.panelPlayback = {...binding, kind: el.value, file: '', loop: el.value === 'file', colour: null};
      } else if (field === 'profile-playback-file' && binding && (binding.kind ?? 'file') === 'file') {
        if (!el.value || cueCatalogue(binding.mac)?.files.has(el.value)) binding.file = el.value;
      } else if (field === 'profile-playback-repeat' && binding && (binding.kind ?? 'file') === 'file' && ['loop', 'once'].includes(el.value)) {
        binding.loop = el.value === 'loop';
      }
      render();
    }
    else if (field === 'cue-accent') { const q = currentCue(); q.accentMode = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value === 'theme' ? 'theme' : 'fixed'; q.accent = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value === 'theme' ? '#F15A2C' : (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; render(); }
    else if (['cue-icon', 'cue-action', 'cue-target', 'cue-repeat'].includes(field)) { const q = currentCue(), key = field.slice(4); assignDraftField(q, key, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); if (['action', 'target'].includes(key)) {q.bindings = {};if(q.action==='colour')q.colour=cueColour(q.target,draft);} render(); }
    else if (((el as HTMLElement).dataset as PanelDataset).binding) { currentCue().bindings[((el as HTMLElement).dataset as PanelDataset).binding] = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (((el as HTMLElement).dataset as PanelDataset).groupMember) { const g = (draft.groups.find(g => g.id === ((el as HTMLElement).dataset as PanelDataset).groupMember))!; g.members = (el as HTMLInputElement).checked ? [...new Set([...g.members, (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value])] : g.members.filter(id => id !== (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); render(); }
    else if (field === 'home-page') { draft.display.home = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value; changed(); }
    else if (field === 'idle') { draft.display.idle = Number((el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value); changed(); }
    else if (__PANEL_PROFILE__ && el.hasAttribute('data-installed-network')) {
      if (!requireAdmin() || ethernetRequest || !installedNetworkDraft || installedEthernet?.phase !== 'idle') return;
      const key = el.getAttribute('data-installed-network'), value = (el as HTMLInputElement | HTMLSelectElement).value;
      if (key === 'mode' && (value === 'automatic' || value === 'static')) { installedNetworkDraft.mode = value; render(); }
      else if (key === 'ipv4' || key === 'netmask' || key === 'gateway' || key === 'dns') installedNetworkDraft[key] = value;
    }
    else if (((el as HTMLElement).dataset as PanelDataset).network === 'mode') { if (!requireAdmin() || adminBusy || candidate || firmwareBusy()) return; networkDraft.ethernet.mode = (el as HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).value as 'dhcp' | 'static'; render(); }
    else if (__PANEL_PROFILE__ && field === 'cue-label') {
      const cue = currentCue();
      const row = cue && $<HTMLElement>(`[data-action="select-cue"][data-id="${CSS.escape(cue.id)}"]`);
      const title = row?.querySelector('strong');
      if (title) title.textContent = cue.label;
    }
    else if (__PANEL_PROFILE__ && field === 'page-name') {
      const choice = $<HTMLSelectElement>('[data-field="editor-page"]')?.selectedOptions[0];
      if (choice) choice.textContent = currentPage().name;
    }
    else if (['cue-label', 'page-name'].includes(field) || ((el as HTMLElement).dataset as PanelDataset).targetName || ((el as HTMLElement).dataset as PanelDataset).groupName) render();
  });
  $<HTMLDialogElement>('#web-dialog')!.addEventListener('cancel', event => { if (panelPlay) { event.preventDefault(); closePanelPlay(); } else if (pendingAction||pendingRestart) { event.preventDefault(); cancelProtected(); renderPanel(); } else if (candidate) { event.preventDefault(); finishNetwork(false); } });
  if (__PANEL_PROFILE__) $<HTMLDialogElement>('#web-dialog')!.addEventListener('close', event => {
    const dialog = event.currentTarget as HTMLDialogElement;
    if (!dialog.open && dialog.querySelector('[data-action="operator-lock-save"], [data-operator-lock-loading]')) {
      dialog.replaceChildren();
    }
  });
  document.addEventListener('keydown', event => {
    if (event.key !== 'Enter' || !['admin-login', 'admin-new', 'admin-confirm'].includes((event.target as HTMLElement).id)) return;
    event.preventDefault();
    authenticateAdmin((event.target as HTMLElement).id === 'admin-login' ? 'admin-login' :
      (__PANEL_PROFILE__ ? adminActive() : !!adminRecord) ? 'admin-change' : 'admin-setup');
  });
  if(__HOST_PREVIEW__) window.TouchMock = Object.freeze({ snapshot: () => M.clone({ saved, draft, network, networkDraft, candidate, runtime, lastResult, previewDraft, scenario, automaticSource, virtual:{present:[...virtualPresent],meta:virtualMeta}, busy: [...busy], firmware, activity:log, admin: { configured: !!adminRecord, initialCode: adminInitial, authorized: adminActive(), busy: adminBusy, cooldown: performance.now() < adminCooldown }, session: { boot: M.clone(boot), confirmationPending: !!(pendingAction||pendingRestart||pendingPanelReset), locked, asleep, showSplash, passcodeConfigured: !!passcodeRecord, verifying, cooldown: performance.now() < cooldownUntil } }) });
  mountWorkspace({status:()=>({hostname:__PANEL_PROFILE__ ? 'Advatek Touch Panel' : network.hostname,
    ip:__PANEL_PROFILE__ ? location.host : M.networkView(candidate||network,automaticSource).ip,
    showAddress:!panelConfigured(saved,false)||section==='network',
    revision:saved.revision,dirty:dirty(),boot:boot.active,saving,external:!!externalProfile}),
    route:id=>{if(isSimulator)return;if(id==='monitoring')id='pages';if(isSection(id)&&section!==id){cancelProtected();section=id;render();}},});
  if(__HOST_PREVIEW__) import('./preview-bridge.ts').then(({mountPreviewBridge})=>{
  function receiveProfile(value: PreviewProfile, force = false) {
    const next=M.restore(value.saved), current=JSON.stringify(M.backup(saved,network));
    const changed=JSON.stringify(next)!==current;
    if(!isSimulator&&!force&&changed&&(dirty()||candidate||JSON.stringify(networkDraft)!==JSON.stringify(network))) {externalProfile=value;toast('Settings changed in another tab. Your draft has been kept.');return;}
    if(changed) {
      cancelProtected();clearInterval(rollbackTimer);rollbackTimer=undefined;candidate=null;
      saved=next.config;network=next.network;draft=M.clone(saved);networkDraft=M.clone(network);adminUntil=0;
      panelPage=saved.pages.some(p=>p.id===panelPage)?panelPage:saved.display.home;
      editorPage=draft.pages.some(p=>p.id===editorPage)?editorPage:draft.pages[0].id;
      selectedCue=currentPage().cues.some(q=>q.id===selectedCue)?selectedCue:currentPage().cues[0]?.id||'';
      if(!M.members(saved,panelTarget).length)panelTarget=saved.groups.length?'group:'+saved.groups[0].id:saved.targets[0]?.id||'';
    }
    if(isSimulator&&value.draft) {try{const d=M.restore(value.draft);draft=d.config;networkDraft=d.network;}catch{draft=M.clone(saved);networkDraft=M.clone(network);}}
    if(changed){syncLanguage();}else if(isSimulator)render();
  }
  loadExternalProfile=value=>receiveProfile(value,true);
  mountPreviewBridge({
    capture:()=>({profile:{saved:M.backup(saved,network),draft:M.backup(draft,networkDraft)},runtime:{origin:performance.timeOrigin,values:M.clone(runtime),busy:[...busy],lastResult,activeCue,scenario,automaticSource,activity:log,screen:{locked,asleep,showSplash,activity:lastPanelActivity},firmwareScenario:firmware.scenario,firmware:M.clone(firmware),virtual:{present:[...virtualPresent],meta:virtualMeta}}}),
    storage:(input: unknown)=>{
      const raw = input as StoredProfile;
      const valid=(v: PasscodeRecord|null|undefined): v is PasscodeRecord=>v?.version===1&&/^[0-9a-f]{32}$/.test(v.salt)&&/^[0-9a-f]{64}$/.test(v.hash);
      const changed=JSON.stringify(raw.passcode)!==JSON.stringify(passcodeRecord);
      const adminChanged=JSON.stringify(raw.adminPasscode)!==JSON.stringify(adminRecord);
      initialAdminCode=raw.adminInitial&&/^\d{4,8}$/.test(raw.initialAdminCode!)?raw.initialAdminCode!:'';
      passcodeRecord=valid(raw.passcode)?raw.passcode:null;adminRecord=valid(raw.adminPasscode)?raw.adminPasscode:null;adminInitial=raw.adminInitial===true;
      receiveProfile({saved:raw});if(adminChanged)endAdmin('Admin code updated. Sign in again.');
      if(changed){locked=M.displaySettings(saved.display).lock.enabled;enteredPasscode='';renderPanel();}
    },
    disconnected:()=>{for(const id of [...busy])if(!ownBusy.has(id)){busy.delete(id);runtime[id].restarting=false;runtime[id].diagnostics=null;runtime[id].result='Unknown';if(lastResult){lastResult.status='Unknown';const member=lastResult.results.find(r=>r.id===id);if(member){member.status='Unknown';member.detail='Preview tab disconnected. Check state before retrying.';}}}if(!ownFirmware&&firmware.running){firmware.running=false;firmware.error='Update result unknown. Check the panel before retrying.';}render();},
    receive:(type: string,input: PreviewProfile&PreviewRuntime,source: string)=>{
      const value = input as PreviewProfile & PreviewRuntime;
      if(type==='profile') return receiveProfile(value);
      if(!value||!Number.isFinite(value.origin)||!value.values||!Array.isArray(value.busy))return;
      // Simulator owns fixture identities. A delayed editor snapshot from before
      // creation/removal must not replace the current virtual environment.
      if(isSimulator&&source==='web'&&JSON.stringify(value.virtual)!==JSON.stringify({present:[...virtualPresent],meta:virtualMeta}))return;
      for(const id of Object.keys(runtime)) {
        const r=value.values[id];if(!r||typeof r.online!=='boolean'||typeof r.sdInserted!=='boolean'||!Number.isFinite(r.pixels)||!Number.isFinite(r.aux)||r.pixels<0||r.pixels>100||r.aux<0||r.aux>100)return;
      }
      for(const id of Object.keys(runtime)) {
        if(ownBusy.has(id))continue;
        const r=M.clone(value.values[id]);
        for(const key of ['offlineSince','recoverySince'] as const)if(Number.isFinite(r[key]))r[key]!+=value.origin-performance.timeOrigin;
        runtime[id]=r;busy.delete(id);if(value.busy.includes(id))busy.add(id);
      }
      if(!ownBusy.size){lastResult=value.lastResult;activeCue=value.activeCue||'';}
      if(Array.isArray(value.activity))log=value.activity.slice(0,30).filter(e=>Number.isFinite(e?.time)&&typeof e.message==='string'&&e.message.length<=500).map(e=>({time:e.time,message:e.message}));
      if(['normal','partial','unknown','offline'].includes(value.scenario)){scenario=value.scenario;if($<HTMLSelectElement>('#scenario'))$<HTMLSelectElement>('#scenario')!.value=scenario;}
      if(!ownFirmware&&value.firmware&&typeof value.firmware.name==='string'&&value.firmware.name.length<=256&&Number.isFinite(value.firmware.size)&&value.firmware.size<=16777216&&typeof value.firmware.state==='string'&&value.firmware.state.length<=256){firmware=Object.fromEntries(Object.keys(firmwareDefaults()).map(k=>[k,value.firmware[k as keyof FirmwareState]])) as unknown as FirmwareState;} if(['dhcp','autoip'].includes(value.automaticSource))automaticSource=value.automaticSource; if(['success','upload-failure','invalid-image'].includes(value.firmwareScenario))firmware.scenario=value.firmwareScenario; if(value.screen && (['locked','asleep','showSplash'] as const).every(k=>typeof value.screen[k]==='boolean')){if(asleep&&!value.screen.asleep||locked&&!value.screen.locked)lastPanelActivity=performance.now();if(Number.isFinite(value.screen.activity))lastPanelActivity=Math.max(lastPanelActivity,Math.min(performance.now(),value.screen.activity+value.origin-performance.timeOrigin));locked=value.screen.locked;asleep=value.screen.asleep;showSplash=value.screen.showSplash;}
      if(value.virtual&&Array.isArray(value.virtual.present)){virtualPresent=new Set(value.virtual.present.filter(id=>M.profiles[id]));virtualMeta=value.virtual.meta||{};}
      render();
    }
  });
  });
  document.addEventListener('keydown',event=>{
    const radio=(event.target as HTMLElement).closest<HTMLElement>('[data-action="language"]')!;
    if(!radio||!['ArrowDown','ArrowUp','ArrowRight','ArrowLeft','Home','End'].includes(event.key))return;
    event.preventDefault();const index=L.languages.findIndex(l=>l.code===(radio.dataset as PanelDataset).language),forward=['ArrowDown','ArrowRight'].includes(event.key);
    const next=event.key==='Home'?0:event.key==='End'?L.languages.length-1:(index+(forward?1:-1)+L.languages.length)%L.languages.length;
    document.querySelector<HTMLElement>(`[data-language="${L.languages[next].code}"][data-language-source="${(radio.dataset as PanelDataset).languageSource}"]`)?.click();
  });
  const cueNavigationReady = () => !boot.active && !asleep && !showSplash && !locked && !panelModal && panelTab === 'cues';
  function selectCuePage(id: string) {
    const pages = config().pages;
    const index = pages.findIndex(page => page.id === id);
    const current = pages.findIndex(page => page.id === panelPage);
    if (index >= 0 && index !== current) changeCuePage(index - current);
  }

  function changeCuePage(delta: number) {
    if (!cueNavigationReady()) return;
    const pages = config().pages, i = pages.findIndex(p => p.id === panelPage);
    if (pages.length < 2) return;
    if (!__PANEL_PROFILE__) cancelProtected();
    panelPage = pages[(i + delta + pages.length) % pages.length].id;
    cuePageDirection = Math.sign(delta); lastPanelActivity = performance.now(); renderPanel();
    panelScreen.querySelector<HTMLElement>('[data-cue-pager]')?.focus({preventScroll:true});
  }
  function cueFeedback() {
    cueFeedbackUntil = performance.now()+5000; clearTimeout(cueFeedbackTimer);
    cueFeedbackTimer = setTimeout(() => { cueFeedbackUntil = 0; if (panelTab === 'cues') renderPanel(); }, 5000);
  }
  const panelScreen = $<HTMLElement>('#panel-screen');
  function cueDisplacement(event: PointerEvent, gesture: NonNullable<typeof cueGesture>) {
    const scale = 480 / panelScreen.getBoundingClientRect().width;
    const dx = (event.clientX - gesture.x) * scale, dy = (event.clientY - gesture.y) * scale;
    if (Math.hypot(dx, dy) > 12) gesture.moved = true;
    return {dx, dy, horizontal: Math.abs(dx) > Math.abs(dy) * 1.5};
  }
  panelScreen.addEventListener('pointerdown', event => {
    if (!event.isPrimary || event.button !== 0) return;
    suppressCueClick = false; cueGesture = null;
    if (!asleep && !showSplash) lastPanelActivity = performance.now();
    if (!cueNavigationReady() || !(event.target as Element).closest('[data-cue-pager]') || (event.target as Element).closest('.p-cue-edge,.p-cue-dots')) return;
    cueGesture = {id:event.pointerId,x:event.clientX,y:event.clientY,at:performance.now(),page:panelPage,moved:false};
  });
  panelScreen.addEventListener('pointermove', event => {
    if (!cueGesture || cueGesture.id !== event.pointerId) return;
    const movement = cueDisplacement(event, cueGesture);
    if (cueGesture.moved) {
      if (movement.horizontal) event.preventDefault();
      if (!panelScreen.hasPointerCapture(event.pointerId)) panelScreen.setPointerCapture(event.pointerId);
    }
  });
  panelScreen.addEventListener('pointerup', event => {
    const gesture=cueGesture; if (!gesture || gesture.id !== event.pointerId) return;
    const {dx,horizontal}=cueDisplacement(event,gesture);
    cueGesture=null;
    if (gesture.moved) suppressCueClick=true;
    if (gesture.moved && horizontal && Math.abs(dx)>=48 && performance.now()-gesture.at<=1000 && panelPage===gesture.page) changeCuePage(dx<0?1:-1);
  });
  const cancelCueGesture = (event: PointerEvent) => {
    if (cueGesture?.id !== event.pointerId) return;
    suppressCueClick=true; cueGesture=null;
  };
  panelScreen.addEventListener('pointercancel', cancelCueGesture);
  panelScreen.addEventListener('lostpointercapture', cancelCueGesture);
  panelScreen.addEventListener('click', event => {
    if (suppressCueClick && (event.detail!==0 || event instanceof PointerEvent && !!event.pointerType)) {
      event.preventDefault(); event.stopImmediatePropagation();
    }
  },true);
  panelScreen.addEventListener('keydown', event => {
    if (cueNavigationReady() && (event.target as Element).closest('[data-cue-pager]') && ['ArrowLeft','ArrowRight'].includes(event.key)) { event.preventDefault(); changeCuePage(event.key==='ArrowRight'?1:-1); }
  });
  $<HTMLElement>('#panel-screen')!.addEventListener('keydown', event => {
    if (boot.active) { event.preventDefault(); return; }
    if (['network','admin'].includes(panelModal?.type!) && !locked && !asleep && !showSplash) {
      lastPanelActivity = performance.now();
      const key = event.key === 'Backspace' ? 'backspace' : event.key;
      if (/^[0-9.]$/.test(key) || key === 'backspace') { const b = document.querySelector<HTMLElement>(`[data-action="panel-net-key"][data-id="${key}"]`)!; if (b && !(b as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled) { event.preventDefault(); b.click(); } }
      else if (event.key === 'Enter') { const b = document.querySelector<HTMLElement>('[data-action="panel-net-login"],[data-action="panel-net-done"]')!; if (b && !(b as HTMLButtonElement | HTMLInputElement | HTMLSelectElement | HTMLTextAreaElement).disabled) { event.preventDefault(); b.click(); } }
      return;
    }
    if (locked && !asleep && !showSplash && M.displaySettings(config().display).lock.enabled) {
      if (/^\d$/.test(event.key)) { event.preventDefault(); pinKey(event.key); }
      else if (event.key === 'Backspace') { event.preventDefault(); pinKey('backspace'); }
      else if (event.key === 'Enter') { event.preventDefault(); unlockPanel(); }
    } else if (!locked && !asleep && !showSplash) lastPanelActivity = performance.now();
  });
  setInterval(() => {
    checkInactivity(); checkAdminExpiry(); refreshConnections(); checkProtectedExpiry();
    if(!__PANEL_PROFILE__&&identifyPreviewUntil>performance.now()){
      const remaining=document.querySelector<HTMLElement>('.p-identify-time');
      if(remaining)remaining.textContent=Math.ceil((identifyPreviewUntil-performance.now())/1000)+' s';
    }
    void pollInstalledObservations();
    const power = __PANEL_PROFILE__ ? installedMediaInspection()?.power : undefined;
    if (panelModal?.type === 'installed-media-power' && power &&
        performance.now() - power.sampledAt >= 15000 && panelModal.value !== 'stale') {
      panelModal.value = 'stale';
      renderPanel();
    }
  }, 500);
  const bootDelay = (ms: number|undefined) => new Promise(resolve => setTimeout(resolve, ms));
  const bootFrame = () => Promise.race([new Promise(resolve => requestAnimationFrame(resolve)), bootDelay(120)]);
  async function bootBounded(work: PromiseLike<unknown>, ms: number) {
    let timer;
    try { return await Promise.race([work, new Promise((_, reject) => { timer = setTimeout(() => reject(Error('Startup resource timeout')), ms); })]); }
    finally { clearTimeout(timer); }
  }
  async function startBoot() {
    const epoch = ++bootEpoch, began = performance.now(), c = M.clone(config()), a = M.displaySettings(c.display).appearance;
    const current = () => epoch === bootEpoch;
    boot = { active: true, completed: 0, status: 'Restoring settings', leaving: false, error: '' };
    showSplash = false; bootAssetsUnavailable.clear();
    render();
    const advance = (status: string) => { if (current()) { boot.completed++; boot.status = status; renderPanel(); } };
    try {
      await bootFrame(); if (!current()) return;
      if (M.validateConfig(c).length || M.validateNetwork(network).length) throw Error('Invalid startup settings');
      advance('Loading screen assets');
      const sources = [...new Set([logoWhite, logoStandard, ...(a.image ? [a.image] : [])])], warnings = [];
      await Promise.all([
        Promise.all(sources.map(async src => { try { const img = new Image(); img.src = src; await bootBounded(img.decode(), 2500); } catch { if (current()) bootAssetsUnavailable.add(src); } })).then(() => advance('Preparing display')),
        bootBounded(document.fonts.ready, 1500).catch(() => warnings.push('Font fallback in use')).then(() => advance('Preparing controls'))
      ]);
      if (!current()) return;
      // The operator screen is already built under the overlay. Settle its layout
      // and two browser frames before exposing controls, without controller I/O.
      renderPanel(); $<HTMLElement>('#panel-screen')!.getBoundingClientRect();
      await bootFrame(); await bootFrame(); if (!current()) return;
      advance('Finishing startup');
      await bootDelay(Math.max(0, 650 - (performance.now() - began))); if (!current()) return;
      advance('Ready');
      await bootFrame(); if (!current()) return;
      boot.leaving = true; renderPanel();
      await bootDelay(matchMedia('(prefers-reduced-motion: reduce)').matches ? 0 : 180); if (!current()) return;
      boot.active = false; lastPanelActivity = performance.now(); render();
      if (bootAssetsUnavailable.size) warnings.push('Some artwork is unavailable');
      if (warnings.length) toast(warnings.join('. ') + '. Local controls are ready.');
    } catch {
      if (current()) { boot.error = 'Startup could not finish. Try again.'; boot.leaving = false; renderPanel(); }
    }
  }
  const startup = M.displaySettings(saved.display);
  locked = startup.lock.enabled;
  asleep = locked && startup.appearance.wakeEnabled;
  if(!adminRecord)persist();
  syncLanguage().then(startBoot);
  loadLogo();
  if(__PANEL_PROFILE__){const epoch=adminEpoch;void readPanelInterfaceAccent().then(accent=>{
    if(!accent||epoch!==adminEpoch||adminActive())return;
    saved.palette={...M.paletteSettings(saved.palette),accent};draft.palette={...M.paletteSettings(draft.palette),accent};applyPalette(config());
  });}
  if (__PANEL_PROFILE__) window.addEventListener('pagehide', () => endAdmin());
})();
