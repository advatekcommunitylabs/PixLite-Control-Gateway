import {panelWebProtocol, validPanelCode} from './cue-profile.ts';
import {PanelEthernetAccessError} from './ethernet.ts';

export const identifyDurationMs = 8000;
export const identifyUnconfirmed = 'Identification unconfirmed. Check the display.';
const signedOut = () => new PanelEthernetAccessError('Admin session expired. Sign in again.');

export async function identifyPanel(code: string, signal: AbortSignal): Promise<void> {
  if (!panelWebProtocol() || !validPanelCode(code)) throw signedOut();
  let response: Response;
  try {
    response = await fetch('/api/identify', {
      method: 'POST', headers: {Authorization: 'Basic '+btoa('admin:'+code), 'X-Advatek-Profile': '1'},
      credentials: 'omit', cache: 'no-store', redirect: 'error',
      signal: AbortSignal.any([signal, AbortSignal.timeout(5000)]),
    });
  } catch {
    throw Error(identifyUnconfirmed);
  }
  if (response.status === 401 || response.status === 429) throw signedOut();
  if (response.status === 409) throw Error('Identification is already running.');
  if (response.status === 503) throw Error('Panel display unavailable.');
  if (response.status !== 202) throw Error(identifyUnconfirmed);
}
