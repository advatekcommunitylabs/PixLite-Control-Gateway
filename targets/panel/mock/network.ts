import type { Network, Ethernet, Target } from './types.ts';

// Pure Ethernet policy, shared by configuration validation and monitoring.
export function networkDefaults(): Network {
  const profile = (): Ethernet => ({ mode: 'dhcp', ip: '192.0.2.10', mask: '255.255.255.0', gateway: '192.0.2.1', dns: '192.0.2.1' });
  return { uplink: 'ethernet', hostname: 'advatek-panel', ethernet: profile() };
}
export function networkView(n: Network, automaticSource = 'dhcp') {
  if (n.ethernet.mode === 'static') return { ...n.ethernet, method: 'Static IPv4' };
  if (automaticSource === 'autoip') return { mode: 'dhcp', method: 'AutoIP', ip: '169.254.42.10', mask: '255.255.0.0', gateway: '', dns: '' };
  return { ...networkDefaults().ethernet, method: 'DHCP' };
}
export function ipv4(s: unknown) {
  if (typeof s !== 'string' || s!==s.trim() || !/^(?:(?:0|[1-9]\d{0,2})\.){3}(?:0|[1-9]\d{0,2})$/.test(s)) return null;
  const parts = s.split('.').map(Number);
  return parts.every(x => x <= 255) ? parts.reduce((n, x) => n * 256 + x, 0) : null;
}
const unicast = (ip: number | null): ip is number => ip !== null && ip >= 0x01000000 && ip < 0xe0000000 && (ip >>> 24) !== 127;
const linkLocal = (ip: number | null) => ip !== null && (ip >>> 16) === 0xa9fe;
function subnetMask(mask: number | null): mask is number {
  if (mask === null) return false;
  const inverted = (~mask) >>> 0;
  return mask !== 0 && inverted >= 3 && (inverted & (inverted + 1)) === 0;
}
export function validateNetworkField(field: string, value: unknown) {
  const labels = { ip: 'IP address', mask: 'Subnet mask', gateway: 'Gateway', dns: 'DNS server' };
  const name = Object.hasOwn(labels, field) ? labels[field as keyof typeof labels] : undefined;
  if (!name) return 'Unknown network field.';
  if ((field === 'gateway' || field === 'dns') && value === '') return '';
  const address = ipv4(value);
  if (address === null) return `${name}: enter four decimal octets (0 to 255), without leading zeros.`;
  if (field === 'mask') return subnetMask(address) ? '' : 'Subnet mask must be contiguous, /1 to /30.';
  if (!unicast(address)) return `${name} must be a usable unicast address.`;
  if (linkLocal(address) && ((address >>> 8 & 255) === 0 || (address >>> 8 & 255) === 255)) return `${name}: this link-local range is reserved.`;
  if (field === 'gateway' && linkLocal(address)) return 'Gateway cannot be a link-local address.';
  return '';
}
export function validateNetwork(input: unknown, targets: Target[] = []) {
  const record = (value: unknown): value is Record<string, unknown> => value !== null && typeof value === 'object' && !Array.isArray(value);
  if (!record(input) || input.uplink !== 'ethernet') return ['Use Ethernet. Wi-Fi and Bluetooth are disabled.'];
  const n = input, errors: string[] = [], p = n.ethernet;
  if (typeof n.hostname !== 'string' || !/^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/i.test(n.hostname)) errors.push('Hostname needs 1 to 63 letters, digits or internal hyphens.');
  if (!record(p) || (p.mode !== 'dhcp' && p.mode !== 'static')) return [...errors, 'Choose DHCP or static IPv4.'];
  if (p.mode === 'static') {
    for (const field of ['ip', 'mask', 'gateway', 'dns'] as const) {
      const error = validateNetworkField(field, p[field]);
      if (error) errors.push(error);
    }
    const ip = ipv4(p.ip), mask = ipv4(p.mask), gw = ipv4(p.gateway), dns = ipv4(p.dns);
    if (unicast(ip) && subnetMask(mask)) {
      const subnet = (ip & mask) >>> 0, broadcast = (subnet | ~mask) >>> 0;
      const host = (address: number | null) => unicast(address) && ((address & mask) >>> 0) === subnet && address !== subnet && address !== broadcast;
      if (!host(ip)) errors.push('IP must be a usable host, not the subnet or broadcast address.');
      if (p.gateway && (!host(gw) || gw === ip)) errors.push('Gateway must be a different usable host in the same subnet.');
      if (linkLocal(ip) && (mask !== 0xffff0000 || p.gateway !== '')) errors.push('Link-local IP needs mask 255.255.0.0 and a blank gateway.');
      if (p.dns && dns !== null) {
        if (dns === ip || dns === subnet || dns === broadcast) errors.push('DNS must be a different usable host, not this panel or a broadcast.');
        if (((dns & mask) >>> 0) !== subnet && !p.gateway) errors.push('DNS outside this subnet needs a valid gateway, or leave DNS blank.');
        if (linkLocal(dns) && !linkLocal(ip)) errors.push('Link-local DNS requires a link-local panel address.');
      }
      if (targets.some(t => ipv4(t.ip) === ip)) errors.push('IP address is already assigned to a saved PixLite.');
    }
  }
  return errors;
}
// Whitelist fields rather than relying on callers to remove credentials.
export function cleanNetwork(n: Network): Network {
  const profile = (p: Ethernet): Ethernet => ({ mode: p.mode, ip: p.ip, mask: p.mask, gateway: p.gateway, dns: p.dns });
  return { uplink: 'ethernet', hostname: n.hostname, ethernet: profile(n.ethernet) };
}
