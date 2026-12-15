import {colourMaximum, validColourPrecision} from '../mock/colour-values.ts';
import { panelWebProtocol, validPanelCode } from './cue-profile.ts';
import { decodeControllers, type DiscoveredController } from './controllers.ts';
import { ipv4 } from '../mock/network.ts';

export type { DiscoveredController } from './controllers.ts';

export function decodeDiscovery(value: unknown): DiscoveredController[] {
  return decodeControllers(value, false);
}

export async function discoverPanelControllers(code: string): Promise<DiscoveredController[]> {
  if (!panelWebProtocol() || !validPanelCode(code)) {
    throw new Error('Open the panel address and sign in first.');
  }
  const response = await fetch('/api/discovery', {
    method: 'POST',
    headers: {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1'},
    credentials: 'omit', redirect: 'error', cache: 'no-store', signal: AbortSignal.timeout(5000),
  });
  if (!response.ok) throw new Error('Wired discovery is unavailable. Check the Ethernet connection and sign-in.');
  const body = await response.text();
  if (body.length > 4096) throw new Error('Invalid controller discovery response.');
  return decodeDiscovery(JSON.parse(body) as unknown);
}

export interface ControllerStatus {
  mode: 'live' | 'testData' | 'playback' | 'record';
  operation?: 'File' | 'Blank' | 'Freeze' | 'Color';
  file?: string;
  playlistItem?: string;
  count?: number;
  paused?: boolean;
  errorCode?: number;
}

type ControllerPortStatistics = {
  up: boolean | null;
  speed: number | null;
  fullDuplex: boolean | null;
};

type ControllerStatistics = {
  address: string | null;
  netmask: string | null;
  gateway: string | null;
  temperature: number | null;
  cpu: number | null;
  ports: ControllerPortStatistics[];
};

export type IntensityReading = {
  output: number;
  highPriority: boolean;
  liveFactor: number;
  programmedFactor: number;
};

export interface ControllerPower {
  sampledAt: number;
  electronicFuse: boolean;
  portVoltage: boolean;
  banksMillivolts: (number | null)[];
  ports: {currentMilliamps: number | null; voltageMillivolts: number | null;
    fuse: 'unknown' | 'active' | 'inactive' | 'overcurrent' | 'blown' | 'no-bank-power'}[];
}

export type ControllerInspection = {
  apiMinor: number; playbackEnabled: boolean; status: ControllerStatus | null; statistics: ControllerStatistics | null;
  intensity: IntensityReading[] | null;
  power: ControllerPower | null;
} & (
  {catalogue: 'complete'; files: {name: string; size: number; visible: boolean}[]} |
  {catalogue: 'unavailable' | 'no-card' | 'busy' | 'refused' | 'limit'; files: null}
);

export function mediaName(name: unknown): name is string {
  return typeof name === 'string' && /^[\s\S]+(?:\.scn|\.pl)$/.test(name) &&
    new TextEncoder().encode(name).length <= 63 && !/[\u0000-\u001f\u007f"\/\\:*?<>|]/.test(name);
}

export async function readPanelLastAction(code: string, signal: AbortSignal) {
  if (!panelWebProtocol() || !validPanelCode(code)) throw new Error('Sign in to read the last action.');
  const response = await fetch('/api/last-action', {
    headers: {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1'},
    cache: 'no-store', credentials: 'omit', redirect: 'error',
    signal: AbortSignal.any([signal, AbortSignal.timeout(8000)]),
  });
  if (!response.ok) throw new Error('Last action unavailable.');
  const body = await response.text();
  if (body.length > 8192) throw new Error('Last action response is too large.');
  const value: unknown = JSON.parse(body);
  if (value === null) return null;
  if (typeof value !== 'object' || Array.isArray(value)) throw new Error('Invalid last action.');
  const {outcome, action, model, address, file} = value as Record<string, unknown>;
  if (typeof outcome !== 'string' || !outcome || outcome.length > 96 ||
      typeof action !== 'string' || !action || action.length > 32 ||
      typeof model !== 'string' || !model || model.length > 63 ||
      typeof address !== 'string' || ipv4(address) === null || (file !== '' && !mediaName(file))) {
    throw new Error('Invalid last action.');
  }
  const extra = value as Record<string,unknown>;
  let group: string | undefined;
  let members: {mac:string;model:string;address:string;file:string;outcome:string;action:string}[] | undefined;
  if (extra.group !== undefined || extra.members !== undefined) {
    if (typeof extra.group !== 'string' || extra.group.length < 1 || extra.group.length > 24 || /[^ -~]/.test(extra.group) || !Array.isArray(extra.members) ||
        !extra.members.length || extra.members.length > 16) throw new Error('Invalid group results.');
    group = extra.group;
    const seen = new Set<string>();
    members = extra.members.map((value:unknown)=>{
      if (!value || typeof value !== 'object' || Array.isArray(value)) throw new Error('Invalid group member.');
      // Older firmware sent the action only on the group. Reject unknown
      // actions and incompatible files rather than mislabelling a member.
      const {mac,model,address,file,outcome,action:step=action} = value as Record<string,unknown>;
      const playsFile = step === 'Play once' || step === 'Play on loop' || step === 'Loop until stopped';
      if (typeof mac !== 'string' || mac.length !== 12 || /[^0-9A-F]/.test(mac) || seen.has(mac) || typeof model !== 'string' ||
          !model.length || model.length > 63 || /[^ -~]/.test(model) || typeof address !== 'string' || ipv4(address) === null ||
          (!playsFile && step !== 'Return to Live' && step !== 'Blank output' && step !== 'Apply colour') ||
          typeof file !== 'string' || (playsFile ? !mediaName(file) : file !== '') ||
          typeof outcome !== 'string' || !['Readback confirmed','Controller refused','Outcome unknown. Check controller.',
            'Accepted, not verified','Credentials needed','Blocked before sending','Media missing','Scene missing from playlist'].includes(outcome)) throw new Error('Invalid group member.');
      seen.add(mac); return {mac,model,address,file,outcome,action:step};
    });
  }
  return {outcome, action, model, address, file,group,members};
}

function decodeStatus(value: unknown): ControllerStatus | null {
  if (value === null) return null;
  if (!value || typeof value !== 'object' || Array.isArray(value)) throw new Error('Invalid controller status.');
  const {mode, operation, file, playlistItem, count, paused, errorCode} = value as Record<string, unknown>;
  const integer = (entry: unknown): entry is number =>
    typeof entry === 'number' && Number.isInteger(entry) && entry >= 0 && entry <= 65535;
  if ((mode !== 'live' && mode !== 'testData' && mode !== 'playback' && mode !== 'record') ||
      (operation !== undefined && operation !== 'File' && operation !== 'Blank' && operation !== 'Freeze' && operation !== 'Color') ||
      (file !== undefined && !mediaName(file)) || (playlistItem !== undefined && !mediaName(playlistItem)) ||
      (count !== undefined && !integer(count)) || (paused !== undefined && typeof paused !== 'boolean') ||
      (errorCode !== undefined && !integer(errorCode))) throw new Error('Invalid controller status.');
  return {mode, operation, file, playlistItem, count, paused, errorCode};
}

function decodeStatistics(value: unknown): ControllerStatistics | null {
  if (!value || typeof value !== 'object' || Array.isArray(value)) return null;
  const {address, netmask, gateway, temperature, cpu, ports} = value as Record<string, unknown>;
  const ip = (field: unknown) => typeof field === 'string' && ipv4(field) !== null ? field : null;
  return {
    address: ip(address), netmask: ip(netmask), gateway: ip(gateway),
    temperature: typeof temperature === 'number' && Number.isFinite(temperature) ? temperature : null,
    cpu: typeof cpu === 'number' && cpu >= 0 && cpu <= 100 ? cpu : null,
    ports: Array.isArray(ports) && ports.length <= 8 ? ports.map((entry: unknown) => {
      const fields = entry && typeof entry === 'object' && !Array.isArray(entry) ? entry as Record<string, unknown> : {};
      const {up, speed, fullDuplex} = fields;
      return {
        up: typeof up === 'boolean' ? up : null,
        speed: up === true && (speed === 10 || speed === 100 || speed === 1000) ? speed : null,
        fullDuplex: up === true && typeof fullDuplex === 'boolean' ? fullDuplex : null,
      };
    }) : [],
  };
}

function decodeIntensity(value: unknown): IntensityReading[] | null {
  if (!Array.isArray(value) || !value.length || value.length > 9) return null;
  const readings: IntensityReading[] = [];
  const seen = new Set<number>();
  const integer = (entry: unknown, maximum: number): entry is number =>
    typeof entry === 'number' && Number.isInteger(entry) && entry >= 0 && entry <= maximum;
  for (const entry of value) {
    if (!entry || typeof entry !== 'object' || Array.isArray(entry)) return null;
    const {output, highPriority, liveFactor, programmedFactor} = entry as Record<string, unknown>;
    if (!integer(output, 8) || seen.has(output) || typeof highPriority !== 'boolean' ||
        !integer(liveFactor, 255) || !integer(programmedFactor, 255)) return null;
    seen.add(output);
    readings.push({output, highPriority, liveFactor, programmedFactor});
  }
  return readings.sort((a, b) => a.output - b.output);
}

function decodePower(value: unknown, sampledAt: number): ControllerPower | null {
  if (!value || typeof value !== 'object' || Array.isArray(value)) return null;
  const {electronicFuse, portVoltage, banksMillivolts, ports} = value as Record<string, unknown>;
  const reading = (field: unknown): field is number | null => field === null ||
    (typeof field === 'number' && Number.isInteger(field) && field >= 0 && field <= 65535);
  if (typeof electronicFuse !== 'boolean' || typeof portVoltage !== 'boolean' ||
      !Array.isArray(banksMillivolts) || banksMillivolts.length > 2 || !banksMillivolts.every(reading) ||
      !Array.isArray(ports) || ports.length !== (electronicFuse ? 4 : 16)) return null;
  const decoded: ControllerPower = {sampledAt, electronicFuse, portVoltage, banksMillivolts, ports: []};
  for (const entry of ports) {
    if (!entry || typeof entry !== 'object' || Array.isArray(entry)) return null;
    const {currentMilliamps, voltageMillivolts, fuse} = entry as Record<string, unknown>;
    if (!reading(currentMilliamps) || !reading(voltageMillivolts) ||
        (fuse !== 'unknown' && fuse !== 'active' && fuse !== 'inactive' &&
         fuse !== 'overcurrent' && fuse !== 'blown' && fuse !== 'no-bank-power')) return null;
    if ((electronicFuse && fuse === 'blown') || (!electronicFuse && fuse === 'overcurrent')) return null;
    decoded.ports.push({currentMilliamps, voltageMillivolts: portVoltage ? voltageMillivolts : null, fuse});
  }
  return decoded;
}

function decodeInspection(value: unknown, sampledAt: number): ControllerInspection {
  if (!value || typeof value !== 'object' || !('apiMinor' in value) ||
      typeof value.apiMinor !== 'number' || !Number.isInteger(value.apiMinor) ||
      value.apiMinor < 0 || value.apiMinor > 9 || !('catalogue' in value) || !('files' in value) || !('status' in value) ||
      !('playbackEnabled' in value) || typeof value.playbackEnabled !== 'boolean') {
    throw new Error('Invalid controller verification response.');
  }
  const {apiMinor, catalogue, files, playbackEnabled} = value;
  const status = decodeStatus(value.status);
  const statistics = decodeStatistics('statistics' in value ? value.statistics : undefined);
  const intensity = decodeIntensity('intensity' in value ? value.intensity : undefined);
  const power = decodePower('power' in value ? value.power : undefined, sampledAt);
  if (catalogue !== 'complete') {
    if (files === null && (catalogue === 'unavailable' || catalogue === 'no-card' ||
        catalogue === 'busy' || catalogue === 'refused' || catalogue === 'limit')) {
      return {apiMinor, status, statistics, intensity, power, catalogue, files, playbackEnabled};
    }
    throw new Error('Invalid controller catalogue state.');
  }
  if (!Array.isArray(files) || files.length > 128) throw new Error('Invalid controller catalogue.');
  const seen = new Set<string>();
  return {apiMinor, status, statistics, intensity, power, catalogue, playbackEnabled, files: files.map((entry: unknown) => {
    if (!entry || typeof entry !== 'object' || !('name' in entry) || !mediaName(entry.name) || seen.has(entry.name) ||
        !('size' in entry) || typeof entry.size !== 'number' || !Number.isSafeInteger(entry.size) ||
        entry.size < 0 || !('visible' in entry) || typeof entry.visible !== 'boolean') {
      throw new Error('Invalid controller catalogue entry.');
    }
    seen.add(entry.name);
    return {name: entry.name, size: entry.size, visible: entry.visible};
  })};
}

export function controllerHeaders(code: string, mac: string, revision: number, password: string, contentType: string) {
  if (!panelWebProtocol() || !validPanelCode(code) || mac.length !== 12 || /[^0-9A-F]/.test(mac) ||
      !Number.isInteger(revision) || revision < 1 || revision > 0xffffffff ||
      new TextEncoder().encode(password).length > 127) throw new Error('Invalid controller verification details.');
  return {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1',
    'X-Advatek-Controller': mac, 'X-Advatek-Revision': String(revision), 'Content-Type': contentType};
}

export async function verifyPanelController(code: string, mac: string, revision: number, password: string,
    armNative = false): Promise<ControllerInspection> {
  const headers = {...controllerHeaders(code, mac, revision, password, 'text/plain'),
    ...(armNative ? {'X-Advatek-Native-Playback': '1'} : {})};
  const sampledAt = performance.now();
  const response = await fetch('/api/controllers/verify', {
    method: 'POST',
    headers,
    body: password, credentials: 'omit', redirect: 'error', cache: 'no-store', signal: AbortSignal.timeout(18000),
  });
  if (!response.ok) {
    const message = await response.text();
    throw new Error(message.length > 0 && message.length < 160 ? message : 'Controller verification failed.');
  }
  const body = await response.text();
  if (body.length > 32768) throw new Error('Invalid controller verification response.');
  const value: unknown = JSON.parse(body);
  if (armNative && (!value || typeof value !== 'object' || !('nativeCredentialArmed' in value) ||
      value.nativeCredentialArmed !== true)) throw new Error('The panel did not confirm temporary touchscreen credentials.');
  return decodeInspection(value, sampledAt);
}

export type ControllerPlay = {mac: string; revision: number} & (
  {action: 'file'; file: string; loop: boolean} | {action: 'blank' | 'live'}
  | {action: 'colour'; pixelType: string; channels: number[]; colorRes?: '8Bit' | '16Bit'; rgbLevel?: number}
  | {action: 'intensity-set'; output: number; percent: number} | {action: 'intensity-release'; output: number}
);

export class ControllerReadError extends Error {
  readonly reason: 'password' | 'operator' | 'identity' | 'protocol' | 'transport' | 'unavailable' | 'panel' | 'timeout' | 'expired';
  constructor(reason: ControllerReadError['reason']) {
    super(reason);
    this.reason = reason;
  }
}

export async function readPanelControl(code: string, mac: string, revision: number, password: string,
    operation: 'Colour-Layout' | 'Intensity', signal: AbortSignal): Promise<unknown> {
  const headers = {...controllerHeaders(code, mac, revision, password, 'text/plain'), ['X-Advatek-' + operation]: '1'};
  let response: Response, body: string;
  try {
    response = await fetch('/api/controllers/verify', {
    method: 'POST', headers,
    body: password, credentials: 'omit', redirect: 'error', cache: 'no-store',
    signal: AbortSignal.any([signal, AbortSignal.timeout(18000)]),
    });
    body = await response.text();
  } catch (error) {
    throw new ControllerReadError(error instanceof Error && ['AbortError', 'TimeoutError'].includes(error.name) ? 'timeout' : 'panel');
  }
  if (body.length > 1024) throw new ControllerReadError('protocol');
  if (!response.ok) {
    if ([401,403,409].includes(response.status)) throw new ControllerReadError('expired');
    // Match only our fixed firmware responses. Never surface arbitrary response text.
    switch (body) {
      case "The controller's Operator account is disabled": throw new ControllerReadError('operator');
      case "Enter the controller's Operator password": throw new ControllerReadError('password');
      case 'Controller identity or Operator read could not be verified': throw new ControllerReadError('identity');
      case 'Controller API version could not be verified': throw new ControllerReadError('protocol');
      case 'Controller HTTPS request failed': throw new ControllerReadError('transport');
      case 'Controller API request failed': throw new ControllerReadError('transport');
    }
    throw new ControllerReadError('unavailable');
  }
  try { return JSON.parse(body) as unknown; }
  catch { throw new ControllerReadError('protocol'); }
}

export async function readPanelIntensity(code: string, mac: string, revision: number, password: string, signal: AbortSignal) {
  const value = await readPanelControl(code, mac, revision, password, 'Intensity', signal);
  if (!value || typeof value !== 'object' || Array.isArray(value)) throw new ControllerReadError('protocol');
  const {intensity, playbackEnabled} = value as Record<string, unknown>;
  const outputs = decodeIntensity(intensity);
  if (!outputs || typeof playbackEnabled !== 'boolean') throw new ControllerReadError('protocol');
  return {outputs, playbackEnabled};
}

export async function playPanelMedia(code: string, request: ControllerPlay, password: string, signal?: AbortSignal) {
  if (request.action === 'file' && !mediaName(request.file)) throw new Error('Invalid media filename.');
  if (request.action === 'colour' && (!validColourPrecision(request.colorRes,request.rgbLevel) || typeof request.pixelType !== 'string' || request.pixelType !== request.pixelType.trim() ||
      !/^[!-~](?:[ -~]{0,61}[!-~])?$/.test(request.pixelType) ||
      !Array.isArray(request.channels) || request.channels.length < 3 || request.channels.length > 5 ||
      !request.channels.every(value => Number.isInteger(value) && value >= 0 && value <= colourMaximum(request.colorRes)))) throw new Error('Invalid colour selection.');
  if ((request.action === 'intensity-set' || request.action === 'intensity-release') &&
      (!Number.isInteger(request.output) || request.output < 0 || request.output > 8 ||
       (request.action === 'intensity-set' && (!Number.isInteger(request.percent) || request.percent < 0 || request.percent > 100)))) {
    throw new Error('Invalid intensity selection.');
  }
  const response = await fetch('/api/controllers/play', {
    method: 'POST', headers: controllerHeaders(code, request.mac, request.revision, password, 'application/json'),
    body: JSON.stringify(request.action === 'file'
      ? {action: 'file', file: request.file, loop: request.loop, password} : request.action === 'colour'
      ? {action: 'colour', pixelType: request.pixelType, channels: [...request.channels], ...(request.colorRes && {colorRes:request.colorRes,rgbLevel:request.rgbLevel}), password} : request.action === 'intensity-set'
      ? {action: request.action, output: request.output, percent: request.percent, password} : request.action === 'intensity-release'
      ? {action: request.action, output: request.output, password} : {action: request.action, password}),
    credentials: 'omit', redirect: 'error', cache: 'no-store',
    signal: signal ? AbortSignal.any([signal, AbortSignal.timeout(18000)]) : AbortSignal.timeout(18000),
  });
  if (response.status === 409 || response.status === 400 || response.status === 401 || response.status === 403 ||
      response.status === 404 || response.status === 429) return 'blocked';
  if (!response.ok) return 'unknown';
  const value: unknown = await response.json();
  const outcome = value && typeof value === 'object' && 'outcome' in value ? value.outcome : null;
  return outcome === 'blocked' || outcome === 'rejected' || outcome === 'accepted' ||
    outcome === 'verified' ? outcome : 'unknown';
}
