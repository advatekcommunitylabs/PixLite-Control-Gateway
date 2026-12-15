import { panelWebProtocol, validPanelCode, type PanelProfileSession } from './cue-profile.ts';

export type PanelConnection = 'unverified' | 'online' | 'reconnecting' | 'offline' | 'access';
export interface PanelObservations {
  revision: number;
  controllers: {mac: string; phase: PanelConnection; blocked: boolean}[];
  missingCueSlots: number[];
  playing?: number[];
  demo?: boolean;
}

export function decodeObservations(value: unknown, profile: PanelProfileSession['profile']): PanelObservations {
  const invalid = () => { throw new Error('Invalid panel observations.'); };
  if (!value || typeof value !== 'object' || Array.isArray(value)) return invalid();
  const {revision, controllers, missingCueSlots, playing, demo} = value as Record<string, unknown>;
  if (demo !== undefined && typeof demo !== 'boolean') return invalid();
  if (revision !== profile.revision || !Array.isArray(controllers) || controllers.length !== profile.controllers.length ||
      controllers.length > 16 || !Array.isArray(missingCueSlots) || missingCueSlots.length > 48) return invalid();
  const seen = new Set<string>();
  const decoded = controllers.map<PanelObservations['controllers'][number]>((entry: unknown) => {
    if (!entry || typeof entry !== 'object' || Array.isArray(entry)) return invalid();
    const {mac, phase, blocked} = entry as Record<string, unknown>;
    if (typeof mac !== 'string' || seen.has(mac) || !profile.controllers.some(controller => controller.mac === mac) ||
        (phase !== 'unverified' && phase !== 'online' && phase !== 'reconnecting' && phase !== 'offline' && phase !== 'access') ||
        typeof blocked !== 'boolean' || (phase !== 'unverified' && phase !== 'online' && !blocked)) return invalid();
    seen.add(mac);
    return {mac, phase, blocked};
  });
  // Slot numbers refer to the saved revision, including hidden tiles.
  const slots = (items: unknown[], group: boolean) => items.map((slot: unknown) => {
    if (typeof slot !== 'number' || !Number.isInteger(slot) || slot < 0 || slot >= 48) return invalid();
    const cue = profile.pages[Math.floor(slot / 6)]?.cues[slot % 6];
    if (!cue?.playback && !(group && cue?.groupPlayback)) return invalid();
    return slot;
  });
  const missing = slots(missingCueSlots, false);
  if (new Set(missing).size !== missing.length ||
      (playing !== undefined && (!Array.isArray(playing) || playing.length > 48))) return invalid();
  return {revision: profile.revision, controllers: decoded, missingCueSlots: missing, ...(playing && {playing: slots(playing,true)}), ...(demo === undefined ? {} : {demo})};
}

export async function setPanelDemo(session: PanelProfileSession, enabled: boolean): Promise<void> {
  if (!panelWebProtocol() || !validPanelCode(session.code)) throw new Error('Sign in to the panel.');
  const response = await fetch('/api/demo', {
    method: 'PUT', headers: {Authorization: 'Basic ' + btoa('admin:' + session.code),
      'X-Advatek-Profile': '1', 'Content-Type': 'application/json'},
    body: JSON.stringify(enabled), cache: 'no-store', credentials: 'omit', redirect: 'error',
    signal: AbortSignal.timeout(8000),
  });
  if (!response.ok || await response.text() !== String(enabled)) throw new Error('Demo mode change not confirmed.');
}

export async function readPanelObservations(session: PanelProfileSession, signal: AbortSignal): Promise<PanelObservations> {
  if (!panelWebProtocol() || !validPanelCode(session.code)) throw new Error('Sign in to the panel.');
  const response = await fetch('/api/observations', {
    headers: {Authorization: 'Basic ' + btoa('admin:' + session.code), 'X-Advatek-Profile': '1'},
    cache: 'no-store', credentials: 'omit', redirect: 'error',
    signal: AbortSignal.any([signal, AbortSignal.timeout(4000)]),
  });
  if (!response.ok) throw new Error('Panel observations unavailable.');
  const body = await response.text();
  if (body.length > 4096) throw new Error('Panel observations response is too large.');
  return decodeObservations(JSON.parse(body) as unknown, session.profile);
}
