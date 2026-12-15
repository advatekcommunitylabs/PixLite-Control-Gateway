export const board = 'YC-SM43P/395HSD';
export const sector = 4096;
export const slotSize = 5 * 1024 * 1024;
export const slots = [0x20000, 0x520000] as const;
export const metadata = 0xf000;

type App = {release: number; size: number; sha256: string};
export type Release = {board: typeof board; bootloader: string; partitions: string; signer: string; current: App[]; app: App};
export type Device = {
  chipId: number; flashSize: string | undefined; locked: boolean;
  read(address: number, size: number): Promise<Uint8Array>;
  write(address: number, bytes: Uint8Array): Promise<void>;
};
export function panelSecurityLocked(stub: boolean, secureDownload: boolean, security: {
  chipId: number | null; flags: number; flashCryptCnt: number; keyPurposes: readonly number[];
}): boolean {
  // The ROM response has seven purpose bytes, but ESP32-S3 only implements KEY0 through KEY5.
  return !stub || secureDownload || security.chipId !== 9 || security.flags !== 0 || security.flashCryptCnt !== 0 ||
    security.keyPurposes.length !== 7 || security.keyPurposes.slice(0, 6).some(purpose => purpose !== 0);
}
const sha = (value: unknown): value is string => typeof value === 'string' && /^[a-f0-9]{64}$/.test(value);
function record(value: unknown): Record<string, unknown> {
  if (!value || typeof value !== 'object' || Array.isArray(value)) throw Error('Invalid installer release catalog.');
  return value as Record<string, unknown>;
}
function app(value: unknown): App {
  const {release, size, sha256} = record(value);
  if (typeof release !== 'number' || !Number.isInteger(release) || release < 1 || release > 0xffffffff ||
      typeof size !== 'number' || size < 2 * sector || size > slotSize || size % sector !== 0 || !sha(sha256)) {
    throw Error('Invalid installer app record.');
  }
  return {release, size, sha256};
}
export function parseRelease(value: unknown): Release {
  const data = record(value);
  if (data.schema !== 1 || data.board !== board || !sha(data.bootloader) || !sha(data.partitions) || !sha(data.signer) ||
      !Array.isArray(data.current) || data.current.length < 1 || data.current.length > 16) {
    throw Error('Invalid installer release catalog.');
  }
  const next = app(data.app), current = data.current.map(app);
  if (current.some(entry => entry.release >= next.release) || new Set(current.map(entry=>entry.release)).size !== current.length) {
    throw Error('Invalid installer release order.');
  }
  return {board, bootloader:data.bootloader, partitions:data.partitions, signer:data.signer, current, app:next};
}
export async function digest(bytes: Uint8Array): Promise<string> {
  const copy = Uint8Array.from(bytes);
  const hash = await crypto.subtle.digest('SHA-256', copy);
  return [...new Uint8Array(hash)].map(byte => byte.toString(16).padStart(2,'0')).join('');
}

function descriptor(bytes: Uint8Array): number {
  const header = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const name = new TextDecoder().decode(bytes.subarray(288, 312));
  if (bytes.length < 320 || bytes[0] !== 0xe9 || header.getUint16(12, true) !== 9 ||
      header.getUint32(32, true) !== 0xabcd5432 ||
      name !== board.padEnd(24, '\0') || bytes[316] !== 2 || bytes[319] !== 2) return 0;
  return header.getUint32(312, true);
}

function crc32(bytes: Uint8Array, seed: number): number {
  let crc = ~seed;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
  }
  return (~crc) >>> 0;
}
const sequenceCrc = (sequence: number) => crc32(Uint8Array.of(sequence,sequence>>>8,sequence>>>16,sequence>>>24),0xffffffff);

const base64url = (bytes: Uint8Array)=>btoa(String.fromCharCode(...bytes))
  .replaceAll('+','-').replaceAll('/','_').replace(/=+$/,'');
async function signedBy(bytes: Uint8Array, signer: string): Promise<boolean> {
  const block = bytes.subarray(bytes.length-sector);
  const data = new DataView(block.buffer,block.byteOffset,block.byteLength);
  const keyBytes = block.subarray(36,812);
  if (block[0] !== 0xe7 || block[1] !== 2 || !block.subarray(1216).every(value=>value===255) ||
      crc32(block.subarray(0,1196),0) !== data.getUint32(1196,true) ||
      await digest(keyBytes) !== signer) return false;

  // ESP32-S3 SBv2 uses little-endian RSA-3072 components, SHA-256 and PSS salt length 32.
  const modulus = Uint8Array.from(block.subarray(36,420)).reverse();
  const exponent = Uint8Array.from(block.subarray(420,424)).reverse();
  const first = exponent.findIndex(value=>value!==0);
  if (!(modulus[0]&0x80) || first < 0) return false;
  const key = await crypto.subtle.importKey('jwk',
    {kty:'RSA',n:base64url(modulus),e:base64url(exponent.subarray(first))},
    {name:'RSA-PSS',hash:'SHA-256'},false,['verify']);
  const body = Uint8Array.from(bytes.subarray(0,bytes.length-sector));
  if (await digest(body) !== [...block.subarray(4,36)].map(value=>value.toString(16).padStart(2,'0')).join('')) return false;
  return crypto.subtle.verify({name:'RSA-PSS',saltLength:32}, key, Uint8Array.from(block.subarray(812,1196)).reverse(),body);
}

export async function verifyImage(policy: Release, bytes: Uint8Array): Promise<void> {
  if (bytes.length !== policy.app.size || descriptor(bytes) !== policy.app.release ||
      await digest(bytes) !== policy.app.sha256 || !await signedBy(bytes,policy.signer)) {
    throw Error('The installer file failed release verification.');
  }
}

function bootRecord(bytes: Uint8Array) {
  if (bytes.every(byte => byte === 255)) return null;
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const sequence = data.getUint32(0, true), state = data.getUint32(24, true);
  if (sequence === 0 || sequence >= 0xfffffffe || data.getUint32(28, true) !== sequenceCrc(sequence) ||
      ![0,1,2,3,4,0xffffffff].includes(state)) throw Error('Unrecognized boot record. Use the recovery guide.');
  return {sequence,state};
}

export function bootSector(sequence: number): Uint8Array<ArrayBuffer> {
  const bytes = new Uint8Array(sector).fill(255);
  const view = new DataView(bytes.buffer);
  view.setUint32(0,sequence,true);
  view.setUint32(24,0,true); // ESP_OTA_IMG_NEW: the bootloader treats the first boot as a trial.
  view.setUint32(28,sequenceCrc(sequence),true);
  return bytes;
}

async function exact(device: Device, address: number, size: number) {
  const bytes = await device.read(address,size);
  if (bytes.length !== size) throw Error('USB read ended early. The panel could not be verified.');
  return bytes;
}
// The browser may finish setup after a repeat check. Only a verified
// upgrade path returns a writable target and the boot record to replace.
export async function checkUpdate(device: Device, policy: Release) {
  if (device.chipId !== 9 || device.flashSize !== '16MB' || device.locked) {
    throw Error('This installer requires the supported ESP32-S3 with 16 MB flash and its approved security configuration.');
  }
  if (await digest(await exact(device,0,0x8000)) !== policy.bootloader ||
      await digest(await exact(device,0x8000,sector)) !== policy.partitions) {
    throw Error('This panel does not have the approved bootloader and partition layout.');
  }
  const bytes = await exact(device,metadata,2*sector);
  const first = bootRecord(bytes.subarray(0,sector)), second = bootRecord(bytes.subarray(sector));
  if ((!first && !second) || first?.sequence === second?.sequence ||
      [first,second].some(entry => entry && [0,1,0xffffffff].includes(entry.state))) {
    throw Error('The current app has not been confirmed. Use the recovery guide.');
  }
  const firstValid = first?.state === 2 ? first.sequence : 0;
  const secondValid = second?.state === 2 ? second.sequence : 0;
  const sequence = Math.max(firstValid,secondValid);
  if (!sequence || sequence >= 0xfffffffd) throw Error('No confirmed boot record is available.');
  const activeRecord = firstValid > secondValid ? 0 : 1;
  const active = (sequence-1)%2, target = 1-active;
  if (firstValid && secondValid && (firstValid-secondValid)%2 === 0) {
    throw Error('The boot records do not describe two distinct app slots.');
  }
  const release = descriptor(await exact(device,slots[active],320));
  const approved = policy.current.find(candidate => candidate.release === release);
  const expected = approved ?? (release === policy.app.release ? policy.app : undefined);
  if (!expected) {
    throw Error(`Release ${release} is outside this installer's approved upgrade path to release ${policy.app.release}.`);
  }
  const installed = await exact(device,slots[active],expected.size);
  if (await digest(installed) !== expected.sha256 || !await signedBy(installed,policy.signer)) {
    throw Error('The confirmed app does not match the approved release and signing key.');
  }
  if (!approved) return {installed:true as const,release};
  return {installed:false as const,inspection:{release,target,sequence,activeRecord,metadataHash:await digest(bytes)}};
}

export async function inspect(device: Device, policy: Release) {
  const result = await checkUpdate(device,policy);
  if (result.installed) throw Error(`Signed release ${result.release} is already installed and confirmed.`);
  return result.inspection;
}
export type Inspection = Awaited<ReturnType<typeof inspect>>;

export async function inspectMissingRecovery(device: Device, policy: Release): Promise<Inspection> {
  // The factory installer starts one signed app. Seed its identical approved
  // image only when the panel has confirmed that app and has no confirmed fallback.
  const repair = { ...policy, current: [policy.app] };
  const current = await inspect(device, repair);
  const address = metadata + (1 - current.activeRecord) * sector;
  if (bootRecord(await exact(device, address, sector))?.state === 2) {
    throw Error('A confirmed recovery record is already present. Check Firmware status in the panel workspace.');
  }
  return current;
}

export async function seedRecovery(device: Device, policy: Release, bytes: Uint8Array, inspected: Inspection,
    progress: (message: string) => void): Promise<void> {
  const current = await inspectMissingRecovery(device, policy);
  if (current.metadataHash !== inspected.metadataHash) {
    throw Error('Boot state changed. Disconnect and check the panel again.');
  }
  await install(device, { ...policy, current: [policy.app] }, bytes, current, progress);
}

export async function install(device: Device, policy: Release, bytes: Uint8Array, inspected: Inspection,
    progress: (message: string)=>void): Promise<void> {
  await verifyImage(policy,bytes);
  const current = await inspect(device,policy);
  if (current.metadataHash !== inspected.metadataHash || current.release !== inspected.release) {
    throw Error('Boot state changed. Disconnect and check the panel again.');
  }
  // Discard only the older boot record before replacing its image. The
  // confirmed app, its boot record and all identity/settings regions stay intact.
  const recordAddress = metadata + (1-current.activeRecord)*sector;
  const blank = new Uint8Array(sector).fill(255);
  progress('Preparing the inactive slot...');
  await device.write(recordAddress,blank);
  if (await digest(await exact(device,recordAddress,sector)) !== await digest(blank)) {
    throw Error('Inactive boot record could not be cleared.');
  }
  progress('Writing the signed app...');
  await device.write(slots[current.target],bytes);
  if (await digest(await exact(device,slots[current.target],bytes.length)) !== policy.app.sha256) {
    throw Error('The written app failed readback verification.');
  }
  progress('Selecting the verified app for a trial boot...');
  const next = bootSector(current.sequence+1);
  await device.write(recordAddress,next);
  if (await digest(await exact(device,recordAddress,sector)) !== await digest(next)) {
    throw Error('The trial boot selection could not be verified.');
  }
}
