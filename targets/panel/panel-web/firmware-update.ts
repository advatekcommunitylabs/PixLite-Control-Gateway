import { panelWebProtocol, validPanelCode } from './cue-profile.ts';

const states = ['ready', 'restart-required', 'trial', 'unavailable'] as const;
const slots = ['ota_0', 'ota_1'] as const;
type AppSlot = typeof slots[number];
export type PanelFirmwareStatus = {
  release: number;
  state: typeof states[number];
  runningSlot: AppSlot | null;
  bootSlot: AppSlot | null;
  recoveryReady: boolean | null;
};
export type PanelFirmwareStage = {token: string; release: number | null};

function readSlot(value: unknown): AppSlot | null {
  if (value === undefined || value === null) return null;
  const slot = slots.find(candidate => candidate === value);
  if (!slot) throw new Error('The panel returned invalid firmware status.');
  return slot;
}

export function validFirmwareFile(file: File): boolean {
  return /\.bin$/i.test(file.name) && file.size >= 8192 && file.size <= 5 * 1024 * 1024 && file.size % 4096 === 0;
}

function request(code: string, signal: AbortSignal, action: 'status' | 'stage' | 'activate' | 'discard', data?: File | string) {
  if (!panelWebProtocol() || !validPanelCode(code)) throw new Error('Open the panel address and sign in.');
  const headers: Record<string, string> = {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1'};
  if (action === 'stage') headers['Content-Type'] = 'application/octet-stream';
  if (typeof data === 'string') headers['X-Advatek-Stage'] = data;
  return fetch(action === 'status' ? '/api/firmware' : `/api/firmware/${action}`, {
    method: action === 'status' ? 'GET' : 'POST', headers, body: data instanceof File ? data : undefined,
    cache: 'no-store', credentials: 'omit', redirect: 'error',
    signal: AbortSignal.any([signal, AbortSignal.timeout(action === 'stage' ? 125_000 : action === 'activate' ? 35_000 : 8_000)]),
  });
}

export async function readPanelFirmware(code: string, signal: AbortSignal): Promise<PanelFirmwareStatus | null> {
  const response = await request(code, signal, 'status');
  if (response.status === 404) return null;
  if (!response.ok) throw new Error('The panel did not return firmware status.');
  const body: unknown = await response.json();
  if (!body || typeof body !== 'object' || !('release' in body) || typeof body.release !== 'number' ||
      !Number.isInteger(body.release) || body.release < 1 || body.release > 0xffffffff || !('state' in body)) {
    throw new Error('The panel returned invalid firmware status.');
  }
  const state = states.find(value => value === body.state);
  if (!state) throw new Error('The panel returned invalid firmware status.');
  const runningSlot = readSlot('runningSlot' in body ? body.runningSlot : undefined);
  const bootSlot = readSlot('bootSlot' in body ? body.bootSlot : undefined);
  const slotsDisagree = runningSlot !== bootSlot;
  if (runningSlot && bootSlot && slotsDisagree !== (state === 'restart-required')) {
    throw new Error('The panel returned contradictory firmware slots.');
  }
  const recoveryReady = 'recoveryReady' in body ? body.recoveryReady : null;
  if (recoveryReady !== null && (typeof recoveryReady !== 'boolean' || state !== 'ready')) {
    throw new Error('The panel returned invalid firmware status.');
  }
  return {release: body.release, state, runningSlot, bootSlot, recoveryReady};
}

export async function stagePanelFirmware(code: string, file: File, signal: AbortSignal): Promise<PanelFirmwareStage> {
  if (!validFirmwareFile(file)) throw new Error('Choose a signed .bin app between 8 KiB and 5 MiB in whole 4 KiB sectors.');
  const response = await request(code, signal, 'stage', file);
  if (response.status === 400) throw new Error('Upload interrupted');
  if (response.status === 422) throw new Error('Choose a compatible, newer signed app for this panel.');
  if (response.status !== 201) throw new Error('The panel did not confirm the request. Check firmware status before trying again.');
  const token = await response.text();
  if (!/^[a-f0-9]{32}$/.test(token) || token.length !== 32) throw new Error('The panel returned an invalid staging token.');
  const header = response.headers.get('X-Advatek-Release');
  if (header === null) return {token, release: null};
  const release = Number(header);
  if (!Number.isInteger(release) || release < 1 || release > 0xffffffff || String(release) !== header) {
    throw new Error('The panel returned an invalid staged release.');
  }
  return {token, release};
}

export async function activatePanelFirmware(code: string, token: string, signal: AbortSignal): Promise<void> {
  if (!/^[a-f0-9]{32}$/.test(token) || token.length !== 32) throw new Error('Stage a signed app before activation.');
  const response = await request(code, signal, 'activate', token);
  if (response.status !== 200) throw new Error('The panel did not confirm the request. Check firmware status before trying again.');
}

export async function discardPanelFirmware(code: string, token: string, signal: AbortSignal): Promise<void> {
  const response = await request(code, signal, 'discard', token);
  if (response.status !== 200 && response.status !== 410) {
    throw new Error('The panel did not confirm the request. Check firmware status before trying again.');
  }
}

type Expected = {release: number; slot: AppSlot};
const expectationKey = 'advatek-update-expectation';
export function firmwareExpectation(value?: Expected): Expected | null {
  try {
    if (value) {
      sessionStorage.setItem(expectationKey, value.release + ':' + value.slot);
      return value;
    }
    const data = /^(\d{1,10}):(ota_[01])$/.exec(sessionStorage.getItem(expectationKey) ?? '');
    if (data && +data[1] > 0 && +data[1] <= 0xffffffff) {
      return {release: +data[1], slot: data[2] === 'ota_0' ? 'ota_0' : 'ota_1'};
    }
    return null;
  } catch { return value ?? null; }
}
