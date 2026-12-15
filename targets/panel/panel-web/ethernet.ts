import { validateNetwork } from '../mock/network.ts';
import { panelWebProtocol, validPanelCode } from './cue-profile.ts';

const phases = ['idle', 'changing', 'trial', 'restore-required', 'storage-unknown'] as const;
type EthernetMode = 'automatic' | 'static';
export type SavedEthernet = {mode: 'automatic'} |
  {mode: 'static'; ipv4: string; netmask: string; gateway: string | null; dns: string | null};

export interface PanelEthernetStatus {
  adarControl: boolean;
  editable: boolean;
  profileRevision: number | null;
  link: 'up' | 'down' | 'unavailable';
  ipv4: string | null;
  netmask: string | null;
  gateway: string | null;
  matchesHttpsOrigin: boolean | null;
  clockReady: boolean | null;
  activeMode: EthernetMode | null;
  phase: typeof phases[number] | null;
  saved: SavedEthernet | null;
}

export class PanelEthernetAccessError extends Error {}
function checkAccess(response: Response) {
  if (response.status === 401 || response.status === 429) throw new PanelEthernetAccessError('Sign in again to use Network settings.');
}

function ipv4(value: unknown): value is string {
  return typeof value === 'string' && /^(?:\d{1,3}\.){3}\d{1,3}$/.test(value) &&
    value.split('.').every(octet => String(Number(octet)) === octet && Number(octet) <= 255);
}

function readSavedEthernet(value: unknown): SavedEthernet | null {
  if (value === undefined || value === null) return null;
  if (typeof value !== 'object' || !('mode' in value) || !('ipv4' in value) ||
      !('netmask' in value) || !('gateway' in value) || !('dns' in value)) throw new Error('Invalid saved Ethernet settings.');
  const {mode, ipv4: address, netmask, gateway, dns} = value;
  if (mode === 'automatic' && address === null && netmask === null && gateway === null && dns === null) {
    return {mode};
  }
  if (mode === 'static' && ipv4(address) && address !== '0.0.0.0' && ipv4(netmask) &&
      (gateway === null || ipv4(gateway)) && (dns === null || ipv4(dns))) {
    return {mode, ipv4: address, netmask, gateway, dns};
  }
  throw new Error('Invalid saved Ethernet settings.');
}

function networkRequest(code: string, signal: AbortSignal, body?: string) {
  if (!panelWebProtocol() || !validPanelCode(code)) throw new Error('Sign in to read Ethernet status.');
  const headers: Record<string, string> = {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1'};
  if (body !== undefined) headers['Content-Type'] = 'text/plain';
  return fetch(body === undefined ? '/api/network' : '/api/clock', {
    headers, method: body === undefined ? 'GET' : 'PUT', body,
    credentials: 'omit', redirect: 'error', cache: 'no-store',
    signal: AbortSignal.any([signal, AbortSignal.timeout(8000)]),
  });
}

export async function setPanelClock(code: string, signal: AbortSignal): Promise<void> {
  const epoch = Math.floor(Date.now() / 1000);
  if (epoch < 1767225600 || epoch >= 4102444800) throw new Error('Check this computer’s date and time.');
  const response = await networkRequest(code, signal, String(epoch));
  checkAccess(response);
  if (response.status !== 204) throw new Error('The panel did not confirm the clock update.');
}

export async function readPanelEthernet(code: string, signal: AbortSignal): Promise<PanelEthernetStatus> {
  const response = await networkRequest(code, signal);
  checkAccess(response);
  if (!response.ok) throw new Error('Ethernet status unavailable.');
  const value: unknown = await response.json();
  if (!value || typeof value !== 'object' || !('link' in value) || !('ipv4' in value) || !('netmask' in value) ||
      !('gateway' in value) || !('matchesHttpsOrigin' in value)) throw new Error('Invalid Ethernet status.');
  const {link, ipv4: address, netmask, gateway, matchesHttpsOrigin} = value;
  const clockReady = 'clockReady' in value && typeof value.clockReady === 'boolean' ? value.clockReady : null;
  const activeMode = 'activeMode' in value ? value.activeMode : null;
  const phaseValue = 'phase' in value ? value.phase : null;
  const phase = phases.find(candidate => candidate === phaseValue) ?? null;
  const editable = 'editable' in value ? value.editable : false;
  const adarControl = 'adarControl' in value ? value.adarControl : false;
  if (typeof adarControl !== 'boolean') throw new Error('Invalid ADAR capability.');
  if (typeof editable !== 'boolean') throw new Error('Invalid network editing capability.');
  const profileRevision = 'profileRevision' in value ? value.profileRevision : null;
  if (profileRevision !== null && (typeof profileRevision !== 'number' || !Number.isInteger(profileRevision) ||
      profileRevision < 1 || profileRevision > 0xffffffff) || editable && profileRevision === null)
    throw new Error('Invalid Ethernet profile revision.');
  const saved = readSavedEthernet('saved' in value ? value.saved : undefined);
  if ((activeMode !== null && activeMode !== 'automatic' && activeMode !== 'static') ||
      (phaseValue !== null && phase === null) ||
      ((phase === 'changing' || phase === 'storage-unknown') && saved !== null)) {
    throw new Error('Invalid Ethernet status.');
  }
  if (link !== 'up' && link !== 'down' && link !== 'unavailable') throw new Error('Invalid Ethernet status.');
  if (address === null && netmask === null && gateway === null && matchesHttpsOrigin === null && activeMode === null) {
    return {adarControl, editable, profileRevision, link, ipv4: null, netmask: null, gateway: null, matchesHttpsOrigin: null, clockReady, activeMode, phase, saved};
  }
  if (link !== 'up' || !ipv4(address) || address === '0.0.0.0' || !ipv4(netmask) ||
      (gateway !== null && !ipv4(gateway)) || (matchesHttpsOrigin !== null && typeof matchesHttpsOrigin !== 'boolean')) {
    throw new Error('Invalid Ethernet status.');
  }
  return {adarControl, editable, profileRevision, link, ipv4: address, netmask, gateway, matchesHttpsOrigin, clockReady, activeMode, phase, saved};
}

export interface PanelEthernetDraft {
  mode: 'automatic' | 'static';
  ipv4: string;
  netmask: string;
  gateway: string;
  dns: string;
}
export type PanelNetworkChange = {state: 'none'} | {
  state: 'queued' | 'changing' | 'trial' | 'kept' | 'restored' | 'refused' | 'recovery';
  token: string;
  revision: number;
  remainingMs: number;
  candidate: SavedEthernet;
};

export function ethernetDraftSettings(draft: PanelEthernetDraft): SavedEthernet {
  const errors = validateNetwork({uplink: 'ethernet', hostname: 'panel', ethernet: {
    mode: draft.mode === 'automatic' ? 'dhcp' : draft.mode,
    ip: draft.ipv4, mask: draft.netmask, gateway: draft.gateway, dns: draft.dns,
  }});
  if (errors.length) throw new Error(errors[0]);
  return draft.mode === 'automatic' ? {mode: 'automatic'} : {
    mode: 'static', ipv4: draft.ipv4, netmask: draft.netmask, gateway: draft.gateway || null, dns: draft.dns || null,
  };
}

function changeHeaders(code: string) {
  if (!panelWebProtocol() || !validPanelCode(code)) throw new Error('Sign in to change Ethernet settings.');
  return {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1', 'Content-Type': 'application/json'};
}

export async function readPanelNetworkChange(code: string, signal: AbortSignal): Promise<PanelNetworkChange> {
  const response = await fetch('/api/network/change', {
    method: 'GET', headers: changeHeaders(code), credentials: 'omit', redirect: 'error', cache: 'no-store',
    signal: AbortSignal.any([signal, AbortSignal.timeout(8000)]),
  });
  checkAccess(response);
  if (!response.ok) throw new Error('Ethernet trial status unavailable.');
  const value: unknown = await response.json();
  if (!value || typeof value !== 'object' || !('state' in value)) throw new Error('Invalid Ethernet trial.');
  if (value.state === 'none' && Object.keys(value).length === 1) return {state: 'none'};
  if (Object.keys(value).length !== 5 || typeof value.state !== 'string' || !['queued', 'changing', 'trial', 'kept', 'restored', 'refused', 'recovery'].includes(value.state) ||
      !('token' in value) || typeof value.token !== 'string' || !/^[a-f0-9]{32}$/.test(value.token) ||
      !('revision' in value) || typeof value.revision !== 'number' || !Number.isInteger(value.revision) || value.revision < 1 || value.revision > 0xffffffff ||
      !('remainingMs' in value) || typeof value.remainingMs !== 'number' || !Number.isInteger(value.remainingMs) || value.remainingMs < 0 || value.remainingMs > 120000 ||
      !('candidate' in value)) throw new Error('Invalid Ethernet trial.');
  const candidate = readSavedEthernet(value.candidate);
  if (!candidate) throw new Error('Invalid Ethernet candidate.');
  return {state: value.state as Exclude<PanelNetworkChange['state'], 'none'>,
    token: value.token, revision: value.revision, remainingMs: value.remainingMs, candidate};
}

export async function requestPanelNetwork(code: string, command:
  {operation: 'apply'; revision: number; settings: SavedEthernet} |
  {operation: 'keep' | 'restore'; revision: number; token: string}, signal: AbortSignal): Promise<string> {
  if (!Number.isInteger(command.revision) || command.revision < 1 || command.revision > 0xffffffff ||
      (command.operation !== 'apply' && !/^[a-f0-9]{32}$/.test(command.token))) throw new Error('Read the current Ethernet trial.');
  const body = command.operation === 'apply' ? {operation: command.operation, revision: command.revision, settings: {
    mode: command.settings.mode, ipv4: command.settings.mode === 'static' ? command.settings.ipv4 : null,
    netmask: command.settings.mode === 'static' ? command.settings.netmask : null,
    gateway: command.settings.mode === 'static' ? command.settings.gateway : null,
    dns: command.settings.mode === 'static' ? command.settings.dns : null,
  }} : command;
  const response = await fetch('/api/network/change', {
    method: 'POST', headers: changeHeaders(code), body: JSON.stringify(body),
    credentials: 'omit', redirect: 'error', cache: 'no-store',
    signal: AbortSignal.any([signal, AbortSignal.timeout(8000)]),
  });
  checkAccess(response);
  if (response.status !== 202) throw new Error('Network command unconfirmed. Read trial status before trying again.');
  const value: unknown = await response.json();
  if (!value || typeof value !== 'object' || Object.keys(value).length !== 1 || !('token' in value) ||
      typeof value.token !== 'string' || !/^[a-f0-9]{32}$/.test(value.token) ||
      (command.operation !== 'apply' && value.token !== command.token)) throw new Error('Network command unconfirmed.');
  return value.token;
}
