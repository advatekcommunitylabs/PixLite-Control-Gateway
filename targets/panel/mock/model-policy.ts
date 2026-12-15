import { networkDefaults, networkView, ipv4, validateNetworkField, validateNetwork, cleanNetwork } from './network.ts';
import {colourPresets, validColourPresets} from './colour-presets.ts';
import type { Appearance, Display, Config, Cue, CueAction, Network, Backup, Confirmation, ConfirmationPolicy, Protection, Palette, Visibility, MediaType, MediaInventory, RuntimeMap, RuntimeView, Profile, Telemetry, DiagnosticSample, Monitoring, ColourLayout, ColourRequest } from './types.ts';
/* Pure fixture policy. This module has no transport, timers or browser storage. */
const finite = (value: unknown): value is number => typeof value === 'number' && Number.isFinite(value);
const icons = ['play', 'list', 'stop', 'arrow-right', 'th-large', 'server', 'sliders-h', 'cog'];
const clone = <T>(value: T): T => JSON.parse(JSON.stringify(value)) as T;
const appearanceDefaults = (): Appearance => ({ image: '', imageUse: 'wake', fit: 'cover', wakeEnabled: true, wakeTitle: 'Touch to wake', buttonText: 'Wake screen', buttonIcon: 'arrow-right', buttonColor: '#F15A2C', buttonPosition: 'bottom', tapAnywhere: false });
function displaySettings(d: Omit<Display, 'appearance' | 'lock'> & Partial<Pick<Display, 'appearance' | 'lock'>>): Required<Display> {
  const a = { ...appearanceDefaults(), ...d.appearance }, lock = { enabled: false, autoLock: 0, ...d.lock };
  return { language: d.language || 'en-US', colourPresets: colourPresets(d.colourPresets), brightness: d.brightness, idle: d.idle, home: d.home, colourPageEnabled: d.colourPageEnabled !== false, powerPageEnabled: d.powerPageEnabled !== false,
    appearance: { image: a.image, imageUse: a.imageUse, fit: a.fit, wakeEnabled: a.wakeEnabled, wakeTitle: a.wakeTitle,
      buttonText: a.buttonText, buttonIcon: a.buttonIcon, buttonColor: a.buttonColor, buttonPosition: a.buttonPosition, tapAnywhere: a.tapAnywhere },
    lock: { enabled: lock.enabled, autoLock: lock.autoLock } };
}
function validImage(value: unknown) {
  return value === '' || (typeof value === 'string' && value.length <= 700000 && /^data:image\/(png|jpeg|webp);base64,[A-Za-z0-9+/]+={0,2}$/.test(value));
}
function idleAction(d: Display, idleMs: number, asleep: boolean, locked: boolean) {
  const s = displaySettings(d);
  if (s.lock.enabled && s.lock.autoLock > 0 && !locked && idleMs >= s.lock.autoLock * 1000) return 'lock';
  if (s.appearance.wakeEnabled && d.idle > 0 && !asleep && idleMs >= d.idle * 60000) return 'sleep';
  return null;
}
const commands: Readonly<Record<string, string>> = Object.freeze({ scene: 'Play scenes', playlist: 'Play playlists', colour: 'Set colour', pixels: 'Pixel intensity', aux: 'Aux intensity', blank: 'Blank outputs', live: 'Return to Live' });
const whiteOrders = ['unassigned', 'warm-cool', 'cool-warm'];
function colourLayout(c: Config, target: string, runtime: RuntimeMap): ColourLayout {
  const ids = members(c, target), types = ids.map(id => runtime[id]?.colorType);
  if (!ids.length || types.some(type => !['RGB', 'RGBW', 'RGBWX'].includes(type!))) return { available: false, reason: 'Pixel colour type is unavailable. Select a configured controller.' };
  const type = types.includes('RGBWX') ? 'RGBWX' : types.includes('RGBW') ? 'RGBW' : 'RGB', orders = ids.filter(id => runtime[id]?.colorType === 'RGBWX').map(id => c.targets.find(t => t.id === id)?.whiteOrder || 'unassigned');
  const kind = type === 'RGBWX' && !types.includes('RGBW') && orders.every(order => order !== 'unassigned') ? 'RGBCCT' : type;
  const labels = ['Red', 'Green', 'Blue', ...(type === 'RGBW' ? ['White'] : kind === 'RGBCCT' ? ['Warm white', 'Cool white'] : type === 'RGBWX' ? ['White (W)', 'Extra (X)'] : [])];
  return { available: true, type, kind, labels, short: ['R', 'G', 'B', ...(type === 'RGBW' ? ['W'] : kind === 'RGBCCT' ? ['WW', 'CW'] : type === 'RGBWX' ? ['W', 'X'] : [])] };
}
function colourRequest(c: Config, target: string, runtime: RuntimeMap, hex: string, whites: number[]): ColourRequest {
  const layout = colourLayout(c, target, runtime), channels = rgb(hex);
  if (!layout.available) throw Error(layout.reason);
  if (!channels || !Array.isArray(whites) || whites.length !== 2 || whites.some(v => !Number.isInteger(v) || v < 0 || v > 255)) throw Error('Use 8-bit colour channel values from 0 to 255.');
  const valuesById = Object.fromEntries(members(c, target).map(id => {
    const type = runtime[id]!.colorType;
    let extra = type === 'RGB' ? [] : type === 'RGBW' ? whites.slice(0, 1) : whites.slice();
    if (layout.kind === 'RGBCCT' && c.targets.find(t => t.id === id)!.whiteOrder === 'cool-warm') extra.reverse();
    return [id, [...channels, ...extra]];
  }));
  const layoutsById = Object.fromEntries(members(c, target).map(id => { const l = colourLayout(c, id, runtime); return [id, {type: l.type!, kind: l.kind!}]; }));
  return { type: layout.type, kind: layout.kind, colorRes: '8Bit', valuesById, layoutsById };
}
function rgbToHsv(hex: string) {
  const [r, g, b] = rgb(hex)!.map(v => v / 255), max = Math.max(r, g, b), min = Math.min(r, g, b), delta = max - min;
  const hue = !delta ? 0 : max === r ? ((g - b) / delta) % 6 : max === g ? (b - r) / delta + 2 : (r - g) / delta + 4;
  return { h: (hue * 60 + 360) % 360, s: max ? delta / max : 0, v: max };
}
function hsvToHex(h: number, s: number, v: number) {
  h = ((h % 360) + 360) % 360; s = Math.max(0, Math.min(1, s)); v = Math.max(0, Math.min(1, v));
  const high = v * s, x = high * (1 - Math.abs((h / 60) % 2 - 1)), low = v - high;
  const channels = h < 60 ? [high, x, 0] : h < 120 ? [x, high, 0] : h < 180 ? [0, high, x] : h < 240 ? [0, x, high] : h < 300 ? [x, 0, high] : [high, 0, x];
  return '#' + channels.map(n => Math.round((n + low) * 255).toString(16).padStart(2, '0')).join('').toUpperCase();
}
const record = (value: unknown): value is Record<string, unknown> => !!value && typeof value === 'object' && !Array.isArray(value);
const validConfirmation = (value: unknown): value is Confirmation => record(value) && typeof value.enabled === 'boolean' && typeof value.message === 'string' && value.message.length <= 160 && (!value.enabled || value.message.trim().length > 0);
const confirmationSettings = (value?: Partial<Confirmation>): Confirmation => ({ enabled: value?.enabled === true, message: typeof value?.message === 'string' ? value.message : 'Are you sure you want to run this control?' });
const protectionDefaults = (): Protection => ({ commands: Object.fromEntries(Object.keys(commands).map(key => [key, { enabled: false, message: `Are you sure? ${commands[key]} will affect the selected controllers.` }])), media:{} });
function protectionSettings(value?: Protection): Protection {
  const defaults = protectionDefaults();
  const out: Protection={commands:Object.fromEntries(Object.keys(commands).map(key=>[key,confirmationSettings(value?.commands?.[key]||defaults.commands[key])])),media:{}};
  for(const id of Object.keys(media))for(const type of ['scene','playlist'] as const)for(const [file,p] of Object.entries(value?.media?.[id]?.[type]||{})) {
    if(validMediaFile(file,type))((out.media[id]??={})[type]??={})[file]=confirmationSettings(p);
  }
  return out;
}
function confirmationFor(c: Config, key: string, ids: string[], cue?: Cue | null, request: {type: string; bindings: Record<string, string>} | null | undefined = cue && {type:key,bindings:cue.bindings}): ConfirmationPolicy {
  const p=protectionSettings(c.protection),policies: (Confirmation | undefined)[]=[cue?.confirmation?.enabled?confirmationSettings(cue.confirmation):p.commands[key]];
  if((key==='scene'||key==='playlist')&&request?.type===key)for(const id of ids)policies.push(p.media[id]?.[key]?.[request.bindings?.[id]]);
  const messages=[...new Set(policies.filter((p): p is Confirmation=>!!p?.enabled).map(p=>p.message))];
  const mandatory = key === 'blank' && ids.length > 1;
  return { enabled: mandatory || messages.length>0, message:messages.join('\n\n')||(mandatory?`This will blank ${ids.length} controllers. Other controllers are unaffected.`:''), mandatory, ...(mandatory&&!messages.length?{generated:true}:{}) };
}
const paletteDefaults = (): Palette => ({ schemaVersion: 1, name: 'Advatek', accent: '#F15A2C', colors: [{ name: 'Advatek orange', value: '#F15A2C' }, { name: 'Neutral', value: '#E8E8E8' }] });
function parsePalette(value: unknown): Palette {
  const hex = (color: unknown): color is string => typeof color === 'string' && /^#[0-9a-f]{6}$/i.test(color);
  const name = (text: unknown): text is string => typeof text === 'string' && text.trim().length > 0 && text.length <= 40;
  if (!record(value) || value.schemaVersion !== 1 || !name(value.name) || !hex(value.accent) || !Array.isArray(value.colors) || value.colors.length < 1 || value.colors.length > 12 || value.colors.some(c => !record(c) || !name(c.name) || !hex(c.value))) throw Error('Use palette version 1, a name, a six-digit hex accent, and 1 to 12 named hex colours.');
  if (new Set(value.colors.map(c => c.name.trim().toLowerCase())).size !== value.colors.length) throw Error('Palette colour names must be unique.');
  return { schemaVersion: 1, name: value.name.trim(), accent: value.accent.toUpperCase(), colors: value.colors.map(c => ({ name: c.name.trim(), value: c.value.toUpperCase() })) };
}
const paletteSettings = (value?: Palette): Palette => value === undefined ? paletteDefaults() : parsePalette(value);
const resolveAccent = (c: Config, color: string, mode?: string) => mode === 'theme' || mode === undefined && color.toUpperCase() === '#F15A2C' ? paletteSettings(c.palette).accent : color;
function paletteLuminance(hex: string) {
  const linear = rgb(hex)!.map(v => (v /= 255) <= .04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4);
  return linear[0] * .2126 + linear[1] * .7152 + linear[2] * .0722;
}
function paletteInk(hex: string) {
  const luminance = paletteLuminance(hex);
  return (luminance + .05) / .05 > 1.05 / (luminance + .05) ? '#000000' : '#FFFFFF';
}
function paletteLabel(hex: string, background: string) {
  const source = rgb(hex)!, target = rgb(paletteInk(background))!, bg = paletteLuminance(background);
  for (let step = 0; step <= 20; step++) {
    const color = '#' + source.map((v, i) => Math.round(v + (target[i] - v) * step / 20).toString(16).padStart(2, '0')).join('');
    const lum = paletteLuminance(color);
    if ((Math.max(lum, bg) + .05) / (Math.min(lum, bg) + .05) >= 4.5) return color;
  }
  return paletteInk(background);
}
const visibilityDefaults = (): Visibility => ({ commands: Object.fromEntries(Object.keys(commands).map(key => [key, true])), media: {} });
const commandVisible = (c: Config, key: string) => Object.hasOwn(commands, key) && c.visibility?.commands?.[key] !== false;
const mediaVisible = (c: Config, id: string, type: MediaType, file: string) => commandVisible(c, type) && !(c.visibility?.media?.[id]?.[type] || []).includes(file);
function cueVisible(c: Config, q: Cue, runtime: RuntimeMap) {
  if (q.visible === false || !commandVisible(c, q.action)) return false;
  if (!(q.action === 'scene' || q.action === 'playlist')) return true;
  const ids = members(c, q.target), action = q.action;
  return ids.length > 0 && !cueMissingMedia(c, q, runtime).length && ids.every(id => mediaVisible(c, id, action, q.bindings?.[id]));
}
function catalogueFiles(id: string, type: MediaType, runtime?: RuntimeMap) {
  return (runtime === undefined ? media[id]?.[type] : runtime[id]?.catalogue?.[type]) || [];
}
function cueMissingMedia(c: Config, q: Cue, runtime: RuntimeMap) {
  if (!(q.action === 'scene' || q.action === 'playlist')) return [];
  const action = q.action;
  return members(c, q.target).filter(id => {
    const file = q.bindings?.[id], known = runtime === undefined ? media[id]?.[action] : runtime[id]?.catalogue?.[action];
    return !file || Array.isArray(known) && !known.includes(file);
  });
}
const DISCONNECT_DEBOUNCE_MS = 3000, DISCONNECT_GRACE_MS = 15000, RECOVERY_STABLE_MS = 2000;
function connectionReady(r: RuntimeView | undefined, now: number) {
  return r?.online === true && (!finite(r.offlineSince) || finite(r.recoverySince) && now - r.recoverySince >= RECOVERY_STABLE_MS);
}
function connectionState(r: RuntimeView | undefined, now: number) {
  if (connectionReady(r, now)) return 'Online';
  if (!finite(r?.offlineSince)) return 'Offline';
  // Hold the previous fault level while successful responses are settling.
  const age = (r.online && finite(r.recoverySince) ? r.recoverySince : now) - r.offlineSince;
  return age < DISCONNECT_DEBOUNCE_MS ? 'Online' : age < DISCONNECT_GRACE_MS ? 'Reconnecting' : 'Offline';
}
// Immutable demo profiles, not inferred from editable product names or imported data.
// A live implementation must read constant:dev capabilities from the controller.
const profiles: Readonly<Record<string, Profile>> = Object.freeze({
  facade: Object.freeze({ pwrOut: true, pwrPixVolts: true, ports: 4, fuse: 'electronic' }),
  garden: Object.freeze({ pwrOut: false, pwrPixVolts: false, ports: 16, fuse: null }),
  studio: Object.freeze({ pwrOut: true, pwrPixVolts: false, ports: 16, fuse: 'physical' })
});
function rgb(hex: string) {
  if (!/^#[0-9a-f]{6}$/i.test(hex)) return null;
  return [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16));
}
function telemetryFixture(id: string, condition = 'normal'): Telemetry | null {
  const p = profiles[id];
  if (!p?.pwrOut || condition === 'unavailable') return null;
  const count = p.ports;
  const current = Array.from({ length: count }, (_, i) => [1200, 1500, 800, 1100][i % 4]);
  const voltage = p.pwrPixVolts ? Array(count).fill(12000) : null;
  const states = Array(count).fill('Good'), fuseGood = Array(count).fill(true);
  if (condition === 'trip') { states[1] = p.fuse === 'physical' ? 'FuseBlwn' : 'OvrCur'; fuseGood[1] = false; current[1] = 0; if (voltage) voltage[1] = 0; }
  if (condition === 'no-power') { states.fill('Inactv'); current.fill(0); if (voltage) voltage.fill(0); }
  return { condition, stale: condition === 'stale', bankVolt: condition === 'no-power' ? [0, 0] : [12000, 12000], current, voltage, states, fuseGood, temperature: 32.5 };
}
function diagnosticsFixture(ip: string, condition = 'normal'): DiagnosticSample | null {
  return condition==='unavailable'?null:{stale:condition==='stale',net:{ipAddr:ip,netmask:'255.255.255.0',gateway:'192.0.2.1'},dev:{temp:{current:32.5},cpu:12},eth:{extp:{linkUp:[true],linkSpeed:[1000],linkFullDup:[true]}}};
}
function diagnostics(sample: DiagnosticSample | null, online: boolean) {
  const cpu=sample?.dev?.cpu;
  const ready=online&&sample&&!sample.stale, unavailable='Unavailable', number=(v: unknown,u: string)=>ready&&typeof v==='number'&&finite(v)?v.toFixed(1)+u:unavailable;
  const address=(v: unknown)=>ready&&typeof v==='string'&&ipv4(v)!==null?v:unavailable, eth=sample?.eth?.extp;
  return {state:!online?'Disconnected':!sample?'Unavailable':sample.stale?'Stale sample':'Current sample',rows:[
    ['Current IPv4',address(sample?.net?.ipAddr)],['Subnet mask',address(sample?.net?.netmask)],['Gateway',address(sample?.net?.gateway)],['Device temperature',number(sample?.dev?.temp?.current,' °C')],['CPU usage',number(typeof cpu==='number'&&cpu>=0&&cpu<=100?cpu:null,' %')],
    ...(Array.isArray(eth?.linkUp)?eth.linkUp:[null]).map((up,i)=>['Ethernet port '+(i+1),!ready||typeof up!=='boolean'?unavailable:!up?'Down':'Up · '+([10,100,1000].includes(eth!.linkSpeed?.[i]!)?eth!.linkSpeed![i]+' Mb/s':unavailable)+' · '+(typeof eth!.linkFullDup?.[i]==='boolean'?eth!.linkFullDup![i]?'Full duplex':'Half duplex':unavailable)])]};
}
function monitor(id: string, sample: Telemetry | null, online: boolean): Monitoring {
  const p = profiles[id];
  if (!p?.pwrOut) return { supported: false, available: false, reason: 'Powered-output monitoring is not supported by this device profile.' };
  if (!online || !sample || sample.stale) return { supported: true, available: false, reason: !online ? 'Disconnected. Readings unavailable.' : sample?.stale ? 'Stale sample. Readings unavailable.' : 'Telemetry unavailable.' };
  const valid = (value: unknown): value is number => typeof value === 'number' && finite(value) && value >= 0;
  const labels: Record<string, string> = { Good: p.fuse === 'physical' ? 'Fuse OK' : 'Output active', Inactv: 'No bank power', OvrCur: 'Overcurrent trip', FuseBlwn: 'Fuse blown' };
  const ports = Array.from({ length: p.ports }, (_, i) => {
    const code = sample.states?.[i];
    const ma = sample.current?.[i], mv = p.pwrPixVolts ? sample.voltage?.[i] : null;
    return { port: i + 1, state: labels[code] || (sample.fuseGood?.[i] === false ? 'Fuse / output fault' : 'Unknown'),
      severity: ['OvrCur', 'FuseBlwn'].includes(code) || sample.fuseGood?.[i] === false ? 'bad' : code === 'Good' && sample.fuseGood?.[i] === true ? 'good' : 'warn',
      amps: valid(ma) ? ma / 1000 : null, volts: valid(mv) ? mv / 1000 : null,
      watts: valid(ma) && valid(mv) ? ma * mv / 1000000 : null };
  });
  return { supported: true, available: true, ports, banks: (sample.bankVolt || []).map(v => valid(v) ? v / 1000 : null),
    amps: ports.every(p => p.amps !== null) ? ports.reduce((s, p) => s + p.amps!, 0) : null,
    watts: ports.every(p => p.watts !== null) ? ports.reduce((s, p) => s + p.watts!, 0) : null,
    faults: ports.filter(p => p.severity === 'bad').length };
}
const media: Record<string, MediaInventory> = {
  facade: { scene: ['Welcome.scn', 'Facade.scn', 'Warm white.scn'], playlist: ['Evening.pl', 'Weekend.pl'] },
  garden: { scene: ['Welcome.scn', 'Garden.scn', 'Warm white.scn'], playlist: ['Evening.pl', 'Weekend.pl'] },
  studio: { scene: ['Welcome.scn', 'Studio.scn'], playlist: ['Evening.pl'] }
};
function sharedMedia(c: Config, target: string, type: MediaType, runtime?: RuntimeMap) {
  const ids = members(c, target);
  if (!ids.length || !['scene', 'playlist'].includes(type)) return [];
  return catalogueFiles(ids[0], type, runtime).filter(file => ids.every(id => catalogueFiles(id, type, runtime).includes(file) && mediaVisible(c, id, type, file)));
}
function mediaAvailability(c: Config, target: string, runtime: RuntimeMap) {
  const ids = members(c, target);
  return { ready: ids.length > 0 && ids.every(id => runtime[id]?.sdInserted === true),
    missing: ids.filter(id => runtime[id]?.sdInserted === false),
    unknown: ids.filter(id => typeof runtime[id]?.sdInserted !== 'boolean') };
}
function canSetIntensity(c: Config, target: string, output: string, runtime: RuntimeMap) {
  const ids = members(c, target);
  return ids.length > 0 && commandVisible(c, output) && (output === 'pixels' || (output === 'aux' && ids.every(id => runtime[id]?.auxMode === 'DMX512Out')));
}
function defaults(): Config {
  const cue = (id: string, label: string, icon: string, action: CueAction, target: string, bindings: Record<string, string> = {}): Cue => ({ id, label, icon, action, target, bindings, repeat: 'loop', accent: '#F15A2C', accentMode: 'theme', confirmation: confirmationSettings() });
  return {
    schemaVersion: 1, revision: 1, visibility: visibilityDefaults(), protection: protectionDefaults(), palette: paletteDefaults(),
    targets: [{ id: 'facade', name: 'Facade', model: 'A4-S Mk3', ip: '192.0.2.41' }, { id: 'garden', name: 'Garden', model: 'E16-S Mk3', ip: '192.0.2.42' }],
    groups: [{ id: 'lobby', name: 'Lobby', members: ['facade', 'garden'] }],
    pages: [
      { id: 'main', name: 'Main cues', cues: [
        cue('welcome', 'Welcome', 'play', 'scene', 'group:lobby', { facade: 'Welcome.scn', garden: 'Welcome.scn' }),
        cue('evening', 'Evening', 'list', 'playlist', 'group:lobby', { facade: 'Evening.pl', garden: 'Evening.pl' }),
        cue('facade-cue', 'Facade', 'play', 'scene', 'facade', { facade: 'Facade.scn' }),
        cue('garden-cue', 'Garden', 'play', 'scene', 'garden', { garden: 'Garden.scn' }),
        cue('blank', 'Blank outputs', 'stop', 'blank', 'group:lobby'),
        cue('live', 'Return to Live', 'arrow-right', 'live', 'group:lobby')
      ] },
      { id: 'late', name: 'After hours', cues: [cue('warm', 'Warm white', 'play', 'scene', 'group:lobby', { facade: 'Warm white.scn', garden: 'Warm white.scn' }), cue('late-live', 'Return to Live', 'arrow-right', 'live', 'group:lobby')] }
    ],
    display: { language: 'en-US', brightness: 85, idle: 5, home: 'main', colourPageEnabled: true, powerPageEnabled: true, appearance: appearanceDefaults(), lock: { enabled: false, autoLock: 0 } }
  };
}
function factoryDefaults(): Config {
  const c = defaults();
  c.targets = []; c.groups = [];
  c.pages = [{ id: 'main', name: 'Main cues', cues: [] }];
  return c;
}
function validateFirmwareFile(name: string, size: number) {
  if (typeof name !== 'string' || name.length > 160 || !/\.bin$/i.test(name)) return 'Choose a .bin application image for this panel.';
  if (!Number.isInteger(size) || size <= 0 || size > 16 * 1024 * 1024) return 'Choose a non-empty file up to 16 MiB (mock limit).';
  return null;
}
function members(config: Config, target: string) {
  if (typeof target !== 'string') return [];
  return target.startsWith('group:') ? (config.groups.find(g => g.id === target.slice(6))?.members || []).slice() : (config.targets.some(t => t.id === target) ? [target] : []);
}
// File identity is controller data, not membership in the built-in demo catalogue.
const validMediaFile = (file: unknown,type: string) => typeof file==='string' && file.length>4 && new TextEncoder().encode(file).length<=63 && !/[\\/\x00-\x1f\x7f*?]/.test(file) && file.toLowerCase().endsWith(type==='scene'?'.scn':'.pl');
function validateConfig(input: unknown) {
  // Inspection view only; this function validates every field before restore accepts it.
  const c = input as Config | null | undefined;
  const errors = [];
  if (!c || c.schemaVersion !== 1 || !Array.isArray(c.targets) || !Array.isArray(c.groups) || !Array.isArray(c.pages)) return ['Unsupported backup structure.'];
  // IDs enter DOM attributes and selectors. Reject malformed records before traversal.
  const idOk = (id: unknown) => typeof id === 'string' && /^[a-zA-Z0-9_-]{1,64}$/.test(id);
  if (!Number.isSafeInteger(c.revision) || c.revision < 0 || c.revision >= Number.MAX_SAFE_INTEGER || ![c.targets,c.groups,c.pages].every(items => items.every(x => record(x) && idOk(x.id))) || c.pages.some(p => !Array.isArray(p.cues) || p.cues.some(q => !record(q) || !idOk(q.id)))) return ['Invalid configuration records, IDs or revision.'];
  if (c.targets.length > 16 || !c.pages.length || c.pages.length > 8 || c.groups.length > 8) errors.push('Device, group or page limits exceeded.');
  if (c.palette !== undefined) { try { parsePalette(c.palette); } catch (error) { errors.push((error as Error).message); } }
  if (c.protection !== undefined && (!record(c.protection) || !record(c.protection.commands) || Object.entries(c.protection.commands).some(([key, value]) => !Object.hasOwn(commands, key) || !validConfirmation(value)))) errors.push('Invalid protected action settings. Use a message of 1 to 160 characters for each enabled prompt.');
  if(c.protection?.media!==undefined) {
    if(!record(c.protection.media))errors.push('Invalid media protection.');
    else for(const [id,types] of Object.entries(c.protection.media)) {
      if(!c.targets.some(t=>t.id===id)||!record(types)){errors.push('Invalid media protection target.');continue;}
      for(const [type,files] of Object.entries(types))if(!['scene','playlist'].includes(type)||!record(files)||Object.keys(files).length>128||Object.entries(files).some(([file,p])=>!validMediaFile(file,type)||!validConfirmation(p)))errors.push('Invalid media protection. Use a 1 to 160 character message.');
    }
  }
  if (c.visibility !== undefined) {
    const v = c.visibility;
    if (!record(v) || !record(v.commands) || !record(v.media) || Object.entries(v.commands).some(([key, value]) => !Object.hasOwn(commands, key) || typeof value !== 'boolean')) errors.push('Invalid command visibility.');
    else for (const [id, types] of Object.entries(v.media)) {
      if (!c.targets.some(t => t.id === id) || !record(types)) { errors.push('Invalid media visibility target.'); continue; }
      for (const [type, files] of Object.entries(types)) if (!['scene', 'playlist'].includes(type) || !Array.isArray(files) || files.length>128 || new Set(files).size !== files.length || files.some(file => !validMediaFile(file,type))) errors.push('Invalid hidden media list.');
    }
  }
  const unique = (items: {id: string}[]) => new Set(items.map(x => x.id)).size === items.length;
  const nameOk = (x: unknown) => typeof x === 'string' && x.trim().length > 0 && x.length <= 40;
  if (![c.targets, c.groups, c.pages].every(unique)) errors.push('IDs must be unique within each collection.');
  const allCueIds = [];
  for (const t of c.targets) if (!Object.hasOwn(media, t.id) || !nameOk(t.name) || !nameOk(t.model) || validateNetworkField('ip',t.ip) || t.whiteOrder !== undefined && !whiteOrders.includes(t.whiteOrder)) errors.push('Invalid demo device.');
  if (new Set(c.targets.map(t => t.ip)).size !== c.targets.length) errors.push('Controller IP addresses must be unique.');
  for (const g of c.groups) {
    if (!nameOk(g.name) || !Array.isArray(g.members) || !g.members.length || new Set(g.members).size !== g.members.length || g.members.some(id => !c.targets.some(t => t.id === id))) errors.push('Each group needs valid, unique members.');
  }
  for (const p of c.pages) {
    if (!nameOk(p.name) || !Array.isArray(p.cues) || p.cues.length > 6) { errors.push('Each page needs a name and at most six cues.'); continue; }
    for (const q of p.cues) {
      allCueIds.push(q.id);
      if (q.accentMode !== undefined && !['theme', 'fixed'].includes(q.accentMode)) errors.push('Invalid cue accent mode.');
      if (q.visible !== undefined && typeof q.visible !== 'boolean') errors.push('Cue visibility must be a boolean.');
      if (q.confirmation !== undefined && !validConfirmation(q.confirmation)) errors.push(`${q.label}: use a confirmation message of 1 to 160 characters.`);
      if (!nameOk(q.label) || q.label.length > 24 || !icons.includes(q.icon) || !['scene', 'playlist', 'colour', 'blank', 'live'].includes(q.action) || !['loop', 'once'].includes(q.repeat) || !/^#[0-9a-f]{6}$/i.test(q.accent)) errors.push('Invalid cue name, icon or action.');
      if(q.action==='colour' && (!rgb(q.colour?.hex!)||!['RGB','RGBW','RGBWX'].includes(q.colour?.type!)||!({RGB:['RGB'],RGBW:['RGBW'],RGBWX:['RGBWX','RGBCCT']}[q.colour?.type!]||[]).includes(q.colour?.kind!)||!Array.isArray(q.colour?.whites)||q.colour!.whites.length!==2||q.colour!.whites.some(v=>!Number.isInteger(v)||v<0||v>255))) errors.push('Choose a valid cue colour and white channels.');
      const ids = members(c, q.target);
      if (!ids.length) errors.push(`${q.label}: choose a target.`);
      if ((q.action === 'scene' || q.action === 'playlist')) for (const id of ids) {
        if (!validMediaFile(q.bindings?.[id],q.action)) errors.push(`${q.label}: choose ${q.action} media for ${c.targets.find(t => t.id === id)?.name || id}.`);
      }
    }
  }
  if (new Set(allCueIds).size !== allCueIds.length) errors.push('Cue IDs must be unique.');
  if (!c.display || !finite(c.display.brightness) || c.display.brightness < 25 || c.display.brightness > 100 || ![0, 1, 5, 15].includes(c.display.idle) || !c.pages.some(p => p.id === c.display.home)) errors.push('Invalid display settings.');
  if (c.display) {
    if(c.display.language!==undefined&&!['en-US','fr','es'].includes(c.display.language))errors.push('Unsupported interface language.');
    if ((['colourPageEnabled','powerPageEnabled'] as const).some(k=>c.display[k]!==undefined&&typeof c.display[k]!=='boolean')) errors.push('Page visibility must be a boolean.');
    if (c.display.colourPresets !== undefined && !validColourPresets(c.display.colourPresets)) errors.push('Use three hex colours.');
    for (const key of ['appearance','lock'] as const) if (c.display[key] !== undefined && (!c.display[key] || typeof c.display[key] !== 'object' || Array.isArray(c.display[key]))) errors.push('Invalid display object.');
    const { appearance: a, lock } = displaySettings({...c.display,colourPresets:undefined});
    if (!validImage(a.image) || !['wake', 'splash', 'both'].includes(a.imageUse) || !['cover', 'contain'].includes(a.fit) || typeof a.wakeEnabled !== 'boolean' || typeof a.tapAnywhere !== 'boolean' || typeof a.wakeTitle !== 'string' || !a.wakeTitle.trim() || a.wakeTitle.length > 40 || typeof a.buttonText !== 'string' || !a.buttonText.trim() || a.buttonText.length > 24 || !icons.includes(a.buttonIcon) || !/^#[0-9a-f]{6}$/i.test(a.buttonColor) || !['center', 'bottom'].includes(a.buttonPosition)) errors.push('Invalid splash or wake settings.');
    if (typeof lock.enabled !== 'boolean' || ![0, 30, 60, 120, 300, 900].includes(lock.autoLock)) errors.push('Invalid auto-lock settings.');
  }
  return [...new Set(errors)];
}
function backup(c: Config, n: Network): Backup {
  const config = {
    schemaVersion: c.schemaVersion, revision: c.revision,
    protection: protectionSettings(c.protection), palette: paletteSettings(c.palette),
    visibility: { commands: Object.fromEntries(Object.keys(commands).map(key => [key, commandVisible(c, key)])), media: Object.fromEntries(c.targets.map(t => [t.id, Object.fromEntries((['scene', 'playlist'] as const).map(type => [type, (c.visibility?.media?.[t.id]?.[type] || []).filter(file => validMediaFile(file,type))]))])) },
    targets: c.targets.map(({ id, name, model, ip, whiteOrder }) => ({ id, name, model, ip, whiteOrder: whiteOrder || 'unassigned' })),
    groups: c.groups.map(({ id, name, members: ids }) => ({ id, name, members: ids.slice() })),
    pages: c.pages.map(p => ({ id: p.id, name: p.name, cues: p.cues.map(({ id, label, icon, action, target, repeat, accent, accentMode, bindings, visible, confirmation, colour }) => ({ ...(action==='colour'?{colour:{hex:colour!.hex,type:colour!.type,kind:colour!.kind,whites:colour!.whites.slice()}}:{}), id, label, icon, action, target, repeat, accent, accentMode: accentMode || (accent.toUpperCase() === '#F15A2C' ? 'theme' : 'fixed'), confirmation: confirmationSettings(confirmation), visible: visible !== false, bindings: Object.fromEntries(Object.entries(bindings || {}).filter(([key]) => c.targets.some(t => t.id === key))) })) })),
    display: displaySettings(c.display)
  };
  return { kind: 'advatek-touch-offline-mock', config, network: cleanNetwork(n) };
}
function restore(input: unknown): Backup {
  const value = input as Backup | null | undefined;
  if (value?.kind !== 'advatek-touch-offline-mock') throw new Error('Choose an offline mock backup, not a firmware configuration.');
  // Keep legacy layouts and Ethernet profiles while discarding retired radio settings.
  const network = (value.network as unknown as {uplink?: string})?.uplink === 'wifi' ? { ...value.network, uplink: 'ethernet' as const } : value.network;
  const errors = validateConfig(value.config);
  if(!errors.length)errors.push(...validateNetwork(network,value.config.targets));
  if (errors.length) throw new Error(errors[0]);
  return backup(value.config, network);
}
// Named exports allow the device build to retain only the helpers it uses.
export {
  colourPresets, diagnosticsFixture, diagnostics, networkView, colourLayout,
  colourRequest, rgbToHsv, hsvToHex, confirmationSettings, protectionDefaults,
  protectionSettings, confirmationFor, paletteDefaults, parsePalette, paletteSettings,
  resolveAccent, paletteInk, paletteLabel, defaults, factoryDefaults,
  networkDefaults, validateFirmwareFile, appearanceDefaults, displaySettings, validImage,
  idleAction, commands, visibilityDefaults, commandVisible, mediaVisible,
  cueVisible, cueMissingMedia, catalogueFiles, connectionState, connectionReady,
  DISCONNECT_DEBOUNCE_MS, DISCONNECT_GRACE_MS, RECOVERY_STABLE_MS, media, sharedMedia,
  mediaAvailability, canSetIntensity, icons, profiles, rgb,
  telemetryFixture, monitor, clone, members, validateConfig,
  validateNetworkField, validateNetwork, backup, restore,
};
