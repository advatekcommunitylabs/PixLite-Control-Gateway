import {panelWebProtocol, validPanelCode} from './cue-profile.ts';
import {PanelEthernetAccessError} from './ethernet.ts';

export type PanelAdarPolicy = {available: false} | {available: true; enabled: boolean; name: string; epoch: number};
export function validAdarName(name: string) { return name.length > 0 && name.length <= 32 && /^[\x20-\x7e]+$/.test(name); }
function parsePolicy(value: unknown): PanelAdarPolicy {
  if (!value || typeof value !== 'object' || !('available' in value)) throw Error('Invalid ADAR settings.');
  if (value.available === false && Object.keys(value).length === 1) return {available: false};
  if (value.available !== true || Object.keys(value).length !== 4 || !('enabled' in value) || typeof value.enabled !== 'boolean' ||
      !('name' in value) || typeof value.name !== 'string' || !validAdarName(value.name) || !('epoch' in value) ||
      typeof value.epoch !== 'number' || !Number.isInteger(value.epoch) || value.epoch < 1 || value.epoch > 0xffffffff)
    throw Error('Invalid ADAR settings.');
  return {available: true, enabled: value.enabled, name: value.name, epoch: value.epoch};
}
export async function panelAdarPolicy(code: string, signal: AbortSignal,
  update?: {enabled: boolean; name: string; epoch: number}): Promise<PanelAdarPolicy> {
  if (!panelWebProtocol() || !validPanelCode(code)) throw Error('Sign in to use ADAR settings.');
  if (update && (typeof update.enabled !== 'boolean' || !validAdarName(update.name) || !Number.isInteger(update.epoch) || update.epoch < 1 || update.epoch >= 0xffffffff))
    throw Error('Enter a device name of 1 to 32 printable English characters.');
  const response = await fetch('/api/adar', {method: update ? 'PUT' : 'GET',
    headers: {Authorization: 'Basic ' + btoa('admin:' + code), 'X-Advatek-Profile': '1', 'Content-Type': 'application/json'},
    body: update ? JSON.stringify(update) : undefined, credentials: 'omit', redirect: 'error', cache: 'no-store',
    signal: AbortSignal.any([signal, AbortSignal.timeout(8000)]),
  });
  if (response.status === 401 || response.status === 429) throw new PanelEthernetAccessError('Sign in again to use ADAR settings.');
  if (!response.ok) throw Error('ADAR settings unconfirmed. Read status before trying again.');
  const policy = parsePolicy(await response.json());
  if (update && (!policy.available || policy.enabled !== update.enabled || policy.name !== update.name || policy.epoch !== update.epoch + 1))
    throw Error('ADAR settings unconfirmed. Read status before trying again.');
  return policy;
}
