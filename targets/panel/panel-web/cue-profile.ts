import {configurationSettings, createConfigurationBackup, isConfigurationBackup} from '../../../installer/backup-format.mjs';
import {colourMaximum, validColourPrecision} from '../mock/colour-values.ts';
import * as M from '../mock/model-policy.ts';
import {colourPresets, validColourPresets, type ColourPresets} from '../mock/colour-presets.ts';
import type { Config, Cue, PanelCuePlayback, PanelCueColour, PanelGroupPlayback } from '../mock/types.ts';
import { decodeControllers, type DiscoveredController } from './controllers.ts';
import {decodePanelGroups, type PanelGroup} from './groups.ts';
import { mediaName } from './discovery.ts';

interface CueProfile {
  schemaVersion: 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18;
  colourPresets?: ColourPresets;
  language?: 'en-US'|'fr'|'es';
  interfaceAccent?: string;
  groups?: PanelGroup[];
  revision: number;
  homePage: number;
  brightness: number;
  idleMinutes: number;
  wakeEnabled: boolean;
  wakeTitle: string;
  powerPageEnabled: boolean;
  colourPageEnabled: boolean;
  controllers: DiscoveredController[];
  pages: { id: string; name: string; cues: {id: string; label: string; visible: boolean; confirmTouch?: boolean; icon: string;
    accent: string; accentMode: 'theme' | 'fixed'; playback: PanelCuePlayback | null; groupPlayback?: PanelGroupPlayback | null}[] }[];
}

const cueIcons = ['play', 'list', 'stop', 'arrow-right', 'th-large', 'server', 'sliders-h', 'cog'];

export interface PanelProfileSession {
  code: string;
  profile: CueProfile;
  servicesAvailable?: boolean;
  screensaverAvailable?: boolean;
  oscAvailable?: boolean;
  build?: string;
}

export const operatorLockTimeouts = [0, 30, 60, 120, 300, 900] as const;

interface OperatorLockPolicy {
  enabled: boolean;
  autoLockSeconds: number;
  generation: number;
}

export async function requestOperatorLock(code: string, change?: OperatorLockPolicy & {code?: string}): Promise<OperatorLockPolicy> {
  if (!panelWebProtocol() || !validPanelCode(code)) throw new Error('Sign in to edit the touchscreen lock.');
  const headers: Record<string, string> = {Authorization: 'Basic ' + btoa('admin:' + code)};
  if (change) {
    headers['Content-Type'] = 'application/json';
    headers['X-Advatek-Profile'] = '1';
  }
  const response = await fetch('/api/operator-lock', {
    method: change ? 'PUT' : 'GET', headers, body: change && JSON.stringify(change),
    cache: 'no-store', credentials: 'omit', redirect: 'error', signal: AbortSignal.timeout(8000),
  });
  if (!response.ok) {
    if (response.status === 409) throw new Error('Lock settings or administrator credentials changed. Reopen lock settings.');
    if (response.status === 400) throw new Error('Choose a touchscreen passcode different from the administrator code.');
    throw new Error('The panel did not confirm its touchscreen lock settings.');
  }
  const value: unknown = await response.json();
  if (!record(value) || typeof value.enabled !== 'boolean' || typeof value.autoLockSeconds !== 'number' ||
      !operatorLockTimeouts.some(seconds => seconds === value.autoLockSeconds) ||
      (!value.enabled && value.autoLockSeconds !== 0) || typeof value.generation !== 'number' ||
      !Number.isSafeInteger(value.generation) || value.generation < 1 || value.generation > 0x1fffff) {
    throw new Error('The panel returned invalid touchscreen lock settings.');
  }
  return {enabled: value.enabled, autoLockSeconds: value.autoLockSeconds, generation: value.generation};
}

export function isCustomPanelCue(id: string): boolean {
  return id.length === 20 && /^cue-[a-f0-9]{16}$/.test(id);
}

export function customPanelCue(id: string, label: string, visible: boolean, playback?: PanelCuePlayback): Cue {
  return {id, label, visible, icon: 'play', action: 'scene', target: '', bindings: {}, repeat: 'loop',
    accent: '#F15A2C', accentMode: 'theme', ...(playback && {panelPlayback: playback})};
}

export function validPanelCode(code: string): boolean {
  return (code.length >= 6 && code.length <= 8 && !/[^0-9]/.test(code)) ||
    (code.length === 12 && !/[^0-9A-Fa-f]/.test(code));
}

export function panelWebProtocol(): boolean {
  return location.protocol === 'http:' || location.protocol === 'https:';
}

function record(value: unknown): value is Record<string, unknown> {
  return !!value && typeof value === 'object' && !Array.isArray(value);
}

function label(value: unknown): value is string {
  return typeof value === 'string' && /^[ -~]{1,24}$/.test(value) && value === value.trim();
}

function integer(value: unknown, minimum: number, maximum: number): value is number {
  return typeof value === 'number' && Number.isInteger(value) && value >= minimum && value <= maximum;
}

function id(value: unknown): value is string {
  return typeof value === 'string' && value.length >= 1 && value.length <= 64 && !/[^a-zA-Z0-9_-]/.test(value);
}

export function decodeCueColour(value: unknown): PanelCueColour {
  if (!record(value) || Object.keys(value).length !== (value.colorRes === undefined ? 4 : 6) || !validColourPrecision(value.colorRes,value.rgbLevel) || typeof value.pixelType !== 'string' ||
      value.pixelType.length < 1 || value.pixelType.length > 63 || /[^ -~]/.test(value.pixelType) ||
      value.pixelType !== value.pixelType.trim() ||
      (value.channels !== 3 && value.channels !== 4 && value.channels !== 5) ||
      (value.whiteMode !== 'raw' && value.whiteMode !== 'warm-cool') ||
      (value.channels !== 5 && value.whiteMode !== 'raw') || !Array.isArray(value.values) ||
      value.values.length !== value.channels || !value.values.every(channel => integer(channel, 0, colourMaximum(value.colorRes as PanelCueColour['colorRes'])))) {
    throw new Error('Read the layout and choose valid channels.');
  }
  return {pixelType: value.pixelType, channels: value.channels, whiteMode: value.whiteMode, values: [...value.values], ...((value.colorRes === '16Bit' || value.rgbLevel !== undefined && value.rgbLevel !== 65535) && {colorRes:value.colorRes as PanelCueColour['colorRes'],rgbLevel:value.rgbLevel as number})};
}

export function decodeGroupCue(value: unknown, groups: PanelGroup[]): PanelGroupPlayback {
  if (!record(value) || Object.keys(value).length !== 6 || typeof value.group !== 'string' ||
      (value.kind !== 'file' && value.kind !== 'live' && value.kind !== 'blank' && value.kind !== 'colour') ||
      typeof value.loop !== 'boolean') throw new Error('Choose a saved group and a valid cue action.');
  const group = groups.find(group => group.id === value.group);
  if (!group) throw new Error('Choose a saved group and a valid cue action.');
  let files: PanelGroupPlayback['files'] = null;
  let mediaType: PanelGroupPlayback['mediaType'] = null;
  if (value.kind === 'file') {
    if ((value.mediaType !== 'scene' && value.mediaType !== 'playlist') || !Array.isArray(value.files) ||
        value.files.length !== group.members.length) throw new Error('Map each group member to its media file.');
    mediaType = value.mediaType;
    const selected = new Map<string,string>();
    for (const entry of value.files) {
      if (!record(entry) || Object.keys(entry).length !== 2 || typeof entry.mac !== 'string' ||
          !group.members.includes(entry.mac) || selected.has(entry.mac) || typeof entry.file !== 'string' ||
          (entry.file !== '' && (!mediaName(entry.file) || !entry.file.endsWith(mediaType === 'scene' ? '.scn' : '.pl'))))
        throw new Error('Map each group member to its media file.');
      selected.set(entry.mac,entry.file);
    }
    files = group.members.map(mac=>({mac,file:selected.get(mac)!}));
  } else if (value.loop || value.mediaType !== null || value.files !== null)
    throw new Error('Non-file group cues must not contain file mappings or repeat.');
  const colour = value.kind === 'colour' ? decodeCueColour(value.colour) : null;
  if (value.kind !== 'colour' && value.colour !== null) throw new Error('Unexpected group colour values.');
  return {group:group.id,kind:value.kind,loop:value.loop,mediaType,files,colour};
}

function sameSettings(left: unknown,right: unknown): boolean {
  const canonical=(value:unknown)=>JSON.stringify(value,(_key,entry:unknown)=>record(entry)?Object.fromEntries(Object.keys(entry).sort().map(key=>[key,entry[key]])):entry);
  return canonical(left)===canonical(right);
}

function decode(value: unknown, layout: Config): CueProfile {
  if (!record(value) || (value.schemaVersion !== 6 && value.schemaVersion !== 7 && value.schemaVersion !== 8 && value.schemaVersion !== 9 && value.schemaVersion !== 10 && value.schemaVersion !== 11 && value.schemaVersion !== 12 && value.schemaVersion !== 13 && value.schemaVersion !== 14 && value.schemaVersion !== 15 && value.schemaVersion !== 16 && value.schemaVersion !== 17 && value.schemaVersion !== 18) ||
      !integer(value.revision, 1, 0xffffffff) || !integer(value.brightness, 25, 100) ||
      typeof value.idleMinutes !== 'number' || ![0, 1, 5, 15].includes(value.idleMinutes) ||
      typeof value.wakeEnabled !== 'boolean' || typeof value.wakeTitle !== 'string' ||
      value.wakeTitle.length < 1 || value.wakeTitle.length > 40 ||
      value.wakeTitle !== value.wakeTitle.trim() || /[^ -~]/.test(value.wakeTitle) ||
      (value.schemaVersion >= 7 && typeof value.powerPageEnabled !== 'boolean') ||
      (value.schemaVersion >= 8 && typeof value.colourPageEnabled !== 'boolean') ||
      !Array.isArray(value.pages) || value.pages.length < 1 || value.pages.length > 8 ||
      !integer(value.homePage, 0, value.pages.length - 1)) {
    throw new Error('The panel returned an incompatible cue profile.');
  }
  const schema = value.schemaVersion;
  if(schema>=16 && !validColourPresets(value.colourPresets)) throw new Error('Use three hex colours.');
  if(schema>=14 && (typeof value.interfaceAccent!=='string'||!/^#[0-9a-fA-F]{6}$/.test(value.interfaceAccent)))
    throw new Error('Choose a six-digit interface accent colour.');
  if(schema>=15 && (typeof value.language!=='string'||!['en-US','fr','es'].includes(value.language)))throw new Error('Unsupported interface language.');
  const knownCues = new Set(layout.pages.flatMap(page => page.cues.map(cue => cue.id)));
  const definitions = new Map(layout.pages.flatMap(page => page.cues.map(cue => [cue.id, cue] as const)));
  const controllers = decodeControllers(value.controllers, true).map(controller => {
    if (schema >= 8 && controller.whiteOrder === undefined) throw new Error('Missing white channel assignment.');
    const whiteOrder = schema >= 8 ? controller.whiteOrder ?? 'unassigned' : 'unassigned';
    return {...controller, whiteOrder};
  });
  const groups = schema >= 12 ? decodePanelGroups(value.groups, controllers) : undefined;
  if (schema < 12 && value.groups !== undefined) throw new Error('Groups require newer panel firmware.');
  const pageIds = new Set<string>(), cueIds = new Set<string>();
  const pages = value.pages.map((page: unknown) => {
    if (!record(page) || !id(page.id) || pageIds.has(page.id) || !label(page.name) ||
        !Array.isArray(page.cues) || page.cues.length > 6) {
      throw new Error('The panel returned an incompatible cue page.');
    }
    pageIds.add(page.id);
    const cues = page.cues.map((cue: unknown) => {
      if (!record(cue) || !id(cue.id) || (!knownCues.has(cue.id) && !isCustomPanelCue(cue.id)) || cueIds.has(cue.id) ||
          !label(cue.label) || typeof cue.visible !== 'boolean') {
        throw new Error('Use unique cue IDs and names of up to 24 characters.');
      }
      if (schema >= 18 && (typeof cue.confirmTouch !== 'boolean' || cueIds.size >= 32))
        throw new Error('The panel returned an incompatible cue page.');
      cueIds.add(cue.id);
      const playback = cue.playback;
      const legacy = definitions.get(cue.id);
      const icon = schema >= 9 ? cue.icon : legacy?.icon ??
        (record(playback) && typeof playback.file === 'string' && playback.file.endsWith('.pl') ? 'list' : 'play');
      const accent = schema >= 9 ? cue.accent : legacy?.accent ?? '#F15A2C';
      const accentMode = schema >= 9 ? cue.accentMode : legacy?.accentMode ?? (accent === '#F15A2C' ? 'theme' : 'fixed');
      if (typeof icon !== 'string' || !cueIcons.includes(icon) || typeof accent !== 'string' ||
          accent.length !== 7 || !/^#[0-9A-Fa-f]{6}$/.test(accent) || (accentMode !== 'theme' && accentMode !== 'fixed')) {
        throw new Error('Choose a supported cue icon and a six-digit accent colour.');
      }
      const appearance: {icon: string; accent: string; accentMode: 'theme' | 'fixed'; confirmTouch?: boolean} = {
        icon, accent: accent.toUpperCase(), accentMode, ...(schema >= 18 && {confirmTouch:cue.confirmTouch === true})};
      const groupPlayback = schema >= 13 && cue.groupPlayback !== null ? decodeGroupCue(cue.groupPlayback, groups ?? []) : null;
      if (schema < 13 && cue.groupPlayback !== undefined) throw new Error('Group cues require newer panel firmware.');
      const groupField = schema >= 13 ? {groupPlayback} : {};
      if (schema<17 && groupPlayback?.colour?.colorRes) throw new Error('Update panel firmware before saving this colour.');
      if (groupPlayback) {
        if (playback !== null) throw new Error('Choose one cue target, controller or group.');
        return {id:cue.id,label:cue.label,visible:cue.visible,...appearance,playback:null,...groupField};
      }
      if (playback === null && knownCues.has(cue.id)) return {id: cue.id, label: cue.label, visible: cue.visible, ...appearance, playback, ...groupField};
      const kind = schema >= 10 && record(playback) ? playback.kind : 'file';
      if (!record(playback) || (kind !== 'file' && kind !== 'live' && kind !== 'blank' && !(schema >= 11 && kind === 'colour')) || typeof playback.mac !== 'string' ||
          !controllers.some(controller => controller.mac === playback.mac) ||
          typeof playback.file !== 'string' || typeof playback.loop !== 'boolean' ||
          (kind === 'file' ? !mediaName(playback.file) : playback.file !== '' || playback.loop)) {
        throw new Error('Choose a saved controller and a valid cue action.');
      }
      const colour = kind === 'colour' ? decodeCueColour(playback.colour) : null;
      if (schema<17 && colour?.colorRes) throw new Error('Update panel firmware before saving this colour.');
      if (schema >= 11 && kind !== 'colour' && playback.colour !== null) throw new Error('Unexpected colour values on a different cue action.');
      const selected: PanelCuePlayback = {mac: playback.mac, file: playback.file, loop: playback.loop, kind, colour};
      return {id: cue.id, label: cue.label, visible: cue.visible, ...appearance, playback: selected, ...groupField};
    });
    return {id: page.id, name: page.name, cues};
  });
  return {schemaVersion: schema >= 18 ? 18 : schema >= 17 ? 17 : schema >= 16 ? 16 : schema >= 15 ? 15 : schema >= 14 ? 14 : schema >= 13 ? 13 : schema >= 12 ? 12 : 11, ...(schema>=16 && {colourPresets:colourPresets(value.colourPresets)}), ...(schema>=15 && {language:value.language as 'en-US'|'fr'|'es'}), ...(schema>=14 && {interfaceAccent:(value.interfaceAccent as string).toUpperCase()}), ...(groups && {groups}), revision: value.revision, homePage: value.homePage, brightness: value.brightness,
    idleMinutes: value.idleMinutes, wakeEnabled: value.wakeEnabled, wakeTitle: value.wakeTitle,
    powerPageEnabled: schema === 6 || value.powerPageEnabled === true,
    colourPageEnabled: schema < 8 || value.colourPageEnabled === true,
    controllers, pages};
}

const panelBoardId = 'portworld-yc-sm43p-395hsd';
export const panelBackupMaxBytes = 128 * 1024;

export function exportPanelBackup(session: PanelProfileSession, catalogue: Config): string {
  const {revision, ...settings} = decode(session.profile, catalogue);
  const backup = createConfigurationBackup(panelBoardId, settings);
  const readable = JSON.stringify(backup, null, 2);
  // Large profiles still need to fit the installed import file limit.
  return new TextEncoder().encode(readable).length <= panelBackupMaxBytes ? readable : JSON.stringify(backup);
}

export function readPanelBackup(text: string, session: PanelProfileSession, catalogue: Config): CueProfile {
  const envelope: unknown = JSON.parse(text);
  if (!isConfigurationBackup(envelope)) throw new Error('Choose an installed Touch Panel configuration backup.');
  const {settings} = configurationSettings(envelope, [panelBoardId]);
  const restored = decode({...settings, revision: session.profile.revision}, catalogue);
  // Before schema 18 a physical tap always opened review. Match the native
  // upgrade path. Only new cues should default to immediate execution.
  if (restored.schemaVersion < 18 && session.profile.schemaVersion >= 18) {
    for (const page of restored.pages) for (const cue of page.cues) cue.confirmTouch = true;
  }
  return restored;
}

async function request(code: string, layout: Config, body?: CueProfile, metadata?: (headers: Headers) => void): Promise<CueProfile> {
  if (!panelWebProtocol() || !validPanelCode(code)) {
    throw new Error('Open the panel address and enter its web access code.');
  }
  const headers: Record<string, string> = {Authorization: 'Basic ' + btoa('admin:' + code)};
  if (body) {
    headers['Content-Type'] = 'application/json';
    headers['X-Advatek-Profile'] = '1';
  }
  const result = await fetch('/api/profile', {
    method: body ? 'PUT' : 'GET', headers, body: body && JSON.stringify(body),
    cache: 'no-store', credentials: 'omit', redirect: 'error', signal: AbortSignal.timeout(8000),
  });
  if (!result.ok) {
    if (result.status === 412) throw new Error('Install compatible recovery firmware before saving new profile features.');
    throw new Error(result.status === 409 ? 'The panel profile changed. Sign out and sign in again before saving.' :
      result.status === 401 ? 'The panel access code is incorrect.' :
      result.status === 429 ? 'Wait 30 seconds before trying again.' : 'The panel refused the cue profile.');
  }
  const profile = decode(await result.json() as unknown, layout);
  metadata?.(result.headers);
  return profile;
}

export async function openPanelProfile(code: string, layout: Config): Promise<PanelProfileSession> {
  let build: string | undefined;
  let servicesAvailable = false, screensaverAvailable = false, oscAvailable = false;
  const profile = await request(code, layout, undefined, headers => {
    servicesAvailable = headers.get('X-Advatek-Services') === '1';
    screensaverAvailable = headers.get('X-Advatek-Screensaver') === '1';
    oscAvailable = headers.get('X-Advatek-Osc') === '1';
    const reported = headers.get('X-Advatek-Build');
    if (reported && /^[0-9]+\.[0-9]+\.[0-9]+(?:-[a-z0-9.]+)?(?: \([0-9]+\))?$/.test(reported)) build = reported;
  });
  return {code, profile, servicesAvailable, screensaverAvailable, oscAvailable, ...(build && {build})};
}

export async function changePanelCode(current: string, replacement: string): Promise<void> {
  if (!panelWebProtocol() || !validPanelCode(current) ||
      (!validPanelCode(replacement) || replacement.length > 8) || current === replacement) throw new Error('Choose a different code of six to eight digits.');
  const result = await fetch('/api/admin/passcode', {
    method: 'PUT',
    headers: {Authorization: 'Basic ' + btoa('admin:' + current), 'X-Advatek-Profile': '1', 'Content-Type': 'text/plain'},
    body: replacement, cache: 'no-store', credentials: 'omit', redirect: 'error', signal: AbortSignal.timeout(8000),
  });
  if (result.status !== 204) throw new Error('The panel did not confirm the passcode change. Sign in before trying again.');
}

export function applyPanelProfile(layout: Config, profile: CueProfile, catalogue = layout): Config {
  const definitions = new Map(catalogue.pages.flatMap(page => page.cues.map(cue => [cue.id, cue] as const)));
  return {
    ...layout,
    revision: profile.revision,
    ...(profile.interfaceAccent!==undefined && {palette:{...M.paletteSettings(layout.palette),accent:profile.interfaceAccent}}),
    display: {...layout.display, brightness: profile.brightness, home: profile.pages[profile.homePage].id,
      colourPresets:colourPresets(profile.colourPresets),
      idle: profile.idleMinutes, powerPageEnabled: profile.powerPageEnabled, colourPageEnabled: profile.colourPageEnabled,
      appearance: {...layout.display.appearance,
        wakeEnabled: profile.wakeEnabled, wakeTitle: profile.wakeTitle}},
    pages: profile.pages.map(page => ({
      id: page.id, name: page.name,
      cues: page.cues.map(cue => {
        const appearance = {icon: cue.icon, accent: cue.accent, accentMode: cue.accentMode,
          ...(cue.confirmTouch && {confirmTouch:true}),
          ...(cue.groupPlayback && {panelGroupPlayback:cue.groupPlayback})};
        if (isCustomPanelCue(cue.id)) return {...customPanelCue(cue.id, cue.label, cue.visible, cue.playback ?? undefined), ...appearance};
        const definition = definitions.get(cue.id);
        if (!definition) throw new Error('A cue definition is unavailable.');
        return {...definition, label: cue.label, visible: cue.visible, ...appearance, ...(cue.playback && {panelPlayback: cue.playback})};
      }),
    })),
  };
}

export async function savePanelProfile(session: PanelProfileSession, original: Config, draft: Config,
    catalogue: Config, controllers: DiscoveredController[], groups: PanelGroup[] = session.profile.groups ?? []): Promise<PanelProfileSession> {
  if (session.profile.schemaVersion >= 18 && draft.pages.flatMap(page=>page.cues).length > 32)
    throw new Error('Maximum 32 cues per gateway.');
  if(session.profile.schemaVersion<17 && draft.pages.some(page=>page.cues.some(cue=>(cue.panelPlayback?.colour ?? cue.panelGroupPlayback?.colour)?.colorRes)))
    throw new Error('Update panel firmware before saving this colour.');
  if (session.profile.schemaVersion < 12 && groups.length) throw new Error('Update panel firmware before saving groups.');
  if (session.profile.schemaVersion < 13 && draft.pages.some(page=>page.cues.some(cue=>cue.panelGroupPlayback)))
    throw new Error('Update panel firmware before saving group cues.');
  if(session.profile.schemaVersion<14 && M.paletteSettings(draft.palette).accent!==M.paletteSettings(original.palette).accent)
    throw new Error('Update panel firmware before changing the interface accent.');
  if(session.profile.schemaVersion<16 && JSON.stringify(colourPresets(draft.display.colourPresets))!==JSON.stringify(colourPresets(original.display.colourPresets)))
    throw new Error('Update firmware.');
  const body = decode({
    schemaVersion: session.profile.schemaVersion,
    ...(session.profile.schemaVersion>=16 && {colourPresets:colourPresets(draft.display.colourPresets)}),
    ...(session.profile.schemaVersion>=15 && {language:session.profile.language}),
    ...(session.profile.schemaVersion>=14 && {interfaceAccent:M.paletteSettings(draft.palette).accent}),
    ...(session.profile.schemaVersion >= 12 && {groups}),
    revision: session.profile.revision,
    homePage: draft.pages.findIndex(page => page.id === draft.display.home),
    brightness: draft.display.brightness,
    idleMinutes: draft.display.idle,
    wakeEnabled: draft.display.appearance.wakeEnabled,
    wakeTitle: draft.display.appearance.wakeTitle,
    powerPageEnabled: draft.display.powerPageEnabled !== false,
    colourPageEnabled: draft.display.colourPageEnabled !== false,
    controllers: controllers.map(controller => ({...controller, whiteOrder: controller.whiteOrder ?? 'unassigned'})),
    pages: draft.pages.map(page => ({id: page.id, name: page.name, cues: page.cues.map(cue => ({
      id: cue.id, label: cue.label, visible: cue.visible !== false,
      ...(session.profile.schemaVersion >= 18 && {confirmTouch: cue.confirmTouch === true}),
      playback: cue.panelPlayback ? {...cue.panelPlayback, kind: cue.panelPlayback.kind ?? 'file', colour: cue.panelPlayback.colour ?? null} : null,
      ...(session.profile.schemaVersion >= 13 && {groupPlayback:cue.panelGroupPlayback ?? null}),
      icon: cue.icon, accent: cue.accent, accentMode: cue.accentMode ?? (cue.accent.toUpperCase() === '#F15A2C' ? 'theme' : 'fixed'),
    }))})),
  }, catalogue);
  if (!sameSettings(applyPanelProfile(original, body, catalogue),draft)) {
    throw new Error('This firmware saves cue layout, icons, accents, playback bindings, brightness and wake settings. Cue actions outside playback still use built-in definitions.');
  }
  const confirmed = await request(session.code, catalogue, body);
  if (!sameSettings(confirmed,{...body, revision: body.revision + 1})) {
    throw new Error('The panel returned unexpected save results. Sign in again before retrying.');
  }
  return {...session, profile: confirmed};
}


// Public presentation metadata, independently bounded and never used for writes.
export async function readPanelInterfaceAccent(): Promise<string | undefined> {
  try {
    const response=await fetch('/api/interface-accent',{credentials:'omit',cache:'no-store',redirect:'error',signal:AbortSignal.timeout(4000)});
    if(!response.ok||!response.body)return;
    const reader=response.body.getReader();let text='';
    try {while(true){const {done,value}=await reader.read();if(done)break;
      if(text.length+value.length>7)return;text+=String.fromCharCode(...value);}}
    finally{await reader.cancel();reader.releaseLock();}
    return /^#[0-9A-Fa-f]{6}$/.test(text)?text.toUpperCase():undefined;
  }catch{return undefined;}
}

export {decode as decodePanelProfile};
