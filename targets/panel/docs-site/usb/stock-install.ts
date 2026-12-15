import {bootSector, digest, parseRelease, verifyImage} from './install.ts';

export const flashBytes = 0x1000000;
export const identityAddress = 0xf20000;
export const identitySize = 0x4000;
const blank = (size: number) => new Uint8Array(size).fill(255);
const hex32 = (value: unknown): value is string => typeof value === 'string' && /^[0-9a-f]{32}$/.test(value);

// Portworld's NVS varies across units and boots. Every sector outside it is pinned.
export const stockRanges = [{address:0,size:0x9000},{address:0xf000,size:flashBytes-0xf000}] as const;
export const finalRanges = [
  {address:0,size:identityAddress},
  {address:identityAddress+identitySize,size:flashBytes-identityAddress-identitySize},
] as const;

type Part = {label: string; address: number; bytes: Uint8Array};
type Prepared = {stockMd5: string[]; finalMd5: string[]; staticMd5: string[]; parts: Part[]};
export type StockDevice = {
  chipId: number;
  flashSize: string | undefined;
  flashId: number;
  locked: boolean;
  mac: string;
  md5(address: number, size: number): Promise<string>;
  write(address: number, bytes: Uint8Array): Promise<void>;
};
export type Identity = {bytes: Uint8Array; md5: string};

export function staticParts(boot: Uint8Array, table: Uint8Array, app: Uint8Array): Part[] {
  const trial = blank(0x2000);
  trial.set(bootSector(1));
  return [
    {label:'blank panel settings',address:identityAddress+identitySize,bytes:blank(0x40000)},
    {label:'blank legacy settings',address:0x9000,bytes:blank(0x6000)},
    {label:'signed release 103',address:0x20000,bytes:Uint8Array.from(app)},
    {label:'Advatek partition table',address:0x8000,bytes:Uint8Array.from(table)},
    {label:'trial boot record',address:0xf000,bytes:trial},
    {label:'Advatek bootloader',address:0,bytes:Uint8Array.from(boot)},
  ];
}

export async function prepare(
  catalog: unknown, input: unknown, boot: Uint8Array, table: Uint8Array, app: Uint8Array,
): Promise<Prepared> {
  const release = parseRelease(catalog);
  if (!input || typeof input !== 'object' || Array.isArray(input)) throw Error('Missing stock installer policy.');
  const {schema,stockMd5,finalMd5,staticMd5} = input as Record<string,unknown>;
  const parts = staticParts(boot,table,app);
  if (schema !== 3 || release.app.release !== 103 ||
      !validDigests(stockMd5,stockRanges.length) || !validDigests(finalMd5,finalRanges.length) ||
      !validDigests(staticMd5,parts.length)) throw Error('Invalid stock installer policy.');
  if (boot.length !== 0x8000 || table.length !== 0x1000 ||
      await digest(boot) !== release.bootloader || await digest(table) !== release.partitions) {
    throw Error('The installer bootloader or partition table failed verification.');
  }
  await verifyImage(release,app);
  return {stockMd5,finalMd5,staticMd5,parts};
}

function validDigests(values: unknown, length: number): values is string[] {
  return Array.isArray(values) && values.length === length && values.every(hex32);
}

export async function checkStock(device: StockDevice, prepared: Prepared): Promise<void> {
  if (device.chipId !== 9 || device.flashSize !== '16MB' || device.flashId !== 0x184046 ||
      device.locked !== false || !/^(?:[0-9a-f]{2}:){5}[0-9a-f]{2}$/i.test(device.mac) ||
      device.mac === '00:00:00:00:00:00' || (parseInt(device.mac.slice(0,2),16)&1) !== 0) {
    throw Error('Unsupported chip, flash or security configuration. No firmware was written.');
  }
  for (const [i,{address,size}] of stockRanges.entries()) {
    if (await device.md5(address,size) !== prepared.stockMd5[i]) {
      throw Error('The installed stock firmware does not match the supported Portworld build. No firmware was written.');
    }
  }
}

export async function installStock(
  device: StockDevice, prepared: Prepared, provision: ()=>Promise<Identity>, progress: (message: string)=>void,
): Promise<void> {
  await checkStock(device,prepared);
  progress('Generating a new identity locally…');
  const identity = await provision();
  try {
    if (identity.bytes.length !== identitySize || !hex32(identity.md5) || identity.bytes.every(byte=>byte===255)) {
      throw Error('The local launcher supplied an invalid device identity.');
    }
    const parts = [{label:'device identity',address:identityAddress,bytes:identity.bytes},...prepared.parts];
    const expected = [identity.md5,...prepared.staticMd5];
    for (const [i,part] of parts.entries()) {
      progress('Writing '+part.label+'… Keep power and USB connected.');
      await device.write(part.address,part.bytes);
      if (await device.md5(part.address,part.bytes.length) !== expected[i]) {
        throw Error('Readback failed for '+part.label+'.');
      }
    }
    progress('Verifying the complete flash…');
    for (const [i,{address,size}] of finalRanges.entries()) {
      if (await device.md5(address,size) !== prepared.finalMd5[i]) throw Error('Whole-flash verification failed.');
    }
    if (await device.md5(identityAddress,identitySize) !== identity.md5) throw Error('Final device identity verification failed.');
  } finally {
    identity.bytes.fill(0);
  }
}
