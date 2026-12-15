import type { WhiteOrder } from '../mock/types.ts';

export interface DiscoveredController {
  mac: string;
  ip: string;
  model: string;
  whiteOrder?: WhiteOrder;
}

export function manualController(ip: string, mac: string): DiscoveredController {
  const address = mac.trim();
  const formatted = /^(?:[\da-f]{2}:){5}[\da-f]{2}$/i.test(address) ||
    /^(?:[\da-f]{2}-){5}[\da-f]{2}$/i.test(address);
  const identity = (formatted ? address.replace(/[:-]/g, '') : address).toUpperCase();
  return decodeControllers([{ip: ip.trim(), mac: identity, model: 'PixLite Mk3'}], true)[0];
}

export function decodeControllers(value: unknown, saved: boolean): DiscoveredController[] {
  if (!Array.isArray(value) || value.length > 16) throw new Error('Invalid controller list.');
  const macs = new Set<string>(), addresses = new Set<string>();
  return value.map((entry: unknown) => {
    if (entry === null || typeof entry !== 'object' || Array.isArray(entry)) {
      throw new Error('Invalid controller entry.');
    }
    const {mac, ip, model, whiteOrder} = entry as Record<string, unknown>;
    if (whiteOrder !== undefined && whiteOrder !== 'unassigned' && whiteOrder !== 'warm-cool' && whiteOrder !== 'cool-warm') {
      throw new Error('Invalid white channel assignment.');
    }
    if (typeof mac !== 'string' || mac.length !== 12 || /[^0-9a-f]/i.test(mac) ||
        mac === '000000000000' || (parseInt(mac[1], 16) & 1) !== 0 ||
        typeof ip !== 'string' || !/^(?:\d{1,3}\.){3}\d{1,3}$/.test(ip) ||
        ip.split('.').some((octet, i) => {
          const number = Number(octet);
          return number > 255 || String(number) !== octet || (i === 0 && (number === 0 || number === 127 || number >= 224));
        }) ||
        typeof model !== 'string' || !model.length || model.length > 63 || /[^ -~]/.test(model) ||
        model !== model.trim()) throw new Error('Invalid controller entry.');
    const key = mac.toUpperCase();
    if (macs.has(key) || (saved && (key !== mac || addresses.has(ip)))) {
      throw new Error('Duplicate or invalid saved controller identity.');
    }
    macs.add(key);
    addresses.add(ip);
    return {mac: key, ip, model, ...(whiteOrder !== undefined && {whiteOrder})};
  });
}
