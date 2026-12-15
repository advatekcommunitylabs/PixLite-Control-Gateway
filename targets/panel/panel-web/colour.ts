import {colourMaximum, type ColourResolution} from '../mock/colour-values.ts';
import { ControllerReadError, readPanelControl } from './discovery.ts';
import type { WhiteOrder } from '../mock/types.ts';

export interface ControllerColourLayout {
  pixelType: string;
  channels: 3 | 4 | 5;
  playbackEnabled: boolean;
}

export function decodeColourLayout(value: unknown): ControllerColourLayout {
  if (!value || typeof value !== 'object' || Array.isArray(value)) throw new Error('Invalid pixel layout.');
  const {pixelType, channels, playbackEnabled} = value as Record<string, unknown>;
  if (typeof pixelType !== 'string' || pixelType !== pixelType.trim() || !/^[!-~](?:[ -~]{0,61}[!-~])?$/.test(pixelType) ||
      (channels !== 3 && channels !== 4 && channels !== 5) || typeof playbackEnabled !== 'boolean') {
    throw new Error('Invalid pixel layout.');
  }
  return {pixelType, channels, playbackEnabled};
}

export function colourLabels(layout: ControllerColourLayout, order: WhiteOrder, physicalOrder = order) {
  return ['Red', 'Green', 'Blue', ...(layout.channels === 3 ? [] : layout.channels === 4 ? ['White'] :
    order === 'unassigned' ? ['White (W)', 'Extra (X)'] : physicalOrder === 'warm-cool' ?
      ['Warm white (W)', 'Cold white (X)'] : physicalOrder === 'cool-warm' ?
      ['Warm white (X)', 'Cold white (W)'] : ['Warm white', 'Cold white'])];
}

export function coveringColourLayout(members: {layout: ControllerColourLayout; order: WhiteOrder}[]) {
  if (!members.length) throw new Error('Invalid pixel layout.');
  const largest = members.reduce((a, b) => a.layout.channels >= b.layout.channels ? a : b);
  const extra = members.filter(member => member.layout.channels === 5);
  const order: WhiteOrder = extra.length && !members.some(member => member.layout.channels === 4) &&
    extra.every(member => member.order !== 'unassigned') ? 'warm-cool' : 'unassigned';
  return {layout: {...largest.layout, playbackEnabled: members.every(member => member.layout.playbackEnabled)}, order};
}

export function physicalColourChannels(layout: ControllerColourLayout, order: WhiteOrder, values: readonly number[], resolution?: ColourResolution): number[] {
  if (order !== 'unassigned' && order !== 'warm-cool' && order !== 'cool-warm') throw new Error('Invalid white channel assignment.');
  if (values.length !== layout.channels || !values.every(value => Number.isInteger(value) && value >= 0 && value <= colourMaximum(resolution))) {
    throw new Error('Invalid colour selection.');
  }
  const channels = [...values];
  if (layout.channels === 5 && order === 'cool-warm') [channels[3], channels[4]] = [channels[4], channels[3]];
  return channels;
}

export async function readPanelColourLayout(code: string, mac: string, revision: number, password: string,
    signal: AbortSignal): Promise<ControllerColourLayout> {
  const value = await readPanelControl(code, mac, revision, password, 'Colour-Layout', signal);
  try { return decodeColourLayout(value); }
  catch { throw new ControllerReadError('protocol'); }
}
