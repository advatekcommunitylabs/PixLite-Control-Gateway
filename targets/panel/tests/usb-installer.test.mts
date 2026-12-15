import {strict as assert} from 'node:assert';
import {signedFixture} from './usb-fixture.mts';
import {test} from 'node:test';
import {crc32} from 'node:zlib';
import {runUsbWrite} from '../docs-site/usb/finish.ts';
import {board,bootSector,digest,inspect,inspectMissingRecovery,install,metadata,panelSecurityLocked,parseRelease,sector,seedRecovery,slots,verifyImage,type Device} from '../docs-site/usb/install.ts';

test('ESP32-S3 USB security check uses the six implemented key blocks', () => {
  const security = {chipId: 9, flags: 0, flashCryptCnt: 0, keyPurposes: [0, 0, 0, 0, 0, 0, 12]};
  assert.equal(panelSecurityLocked(true, false, security), false);
  assert.equal(panelSecurityLocked(false, false, security), true);
  assert.equal(panelSecurityLocked(true, true, security), true);
  for (const change of [
    {chipId: null}, {chipId: 0}, {flags: 1}, {flashCryptCnt: 1},
    {keyPurposes: [0, 0, 0, 0, 0, 1, 12]}, {keyPurposes: [0, 0, 0, 0, 0, 0]},
  ]) {
    assert.equal(panelSecurityLocked(true, false, {...security, ...change}), true);
  }
});

const old = signedFixture(96), next = signedFixture(97);
const bootloader = Buffer.alloc(0x8000,3), partitions = Buffer.alloc(sector,4);
const app = {release:97,size:next.length,sha256:await digest(next)};
const catalog = {schema:1,board,bootloader:await digest(bootloader),partitions:await digest(partitions),
  signer:await digest(old.subarray(sector+36,sector+812)),
  current:[{release:96,size:old.length,sha256:await digest(old)}],app};
const policy = parseRelease(catalog);
function chip() {
  const flash = Buffer.alloc(0x1000000,255);
  bootloader.copy(flash);
  partitions.copy(flash,0x8000);
  old.copy(flash,slots[0]);
  old.copy(flash,slots[1]);
  const confirmed = Buffer.from(bootSector(3));
  confirmed.writeUInt32LE(2,24);
  confirmed.copy(flash,metadata+sector);
  const fallback = Buffer.from(bootSector(2));
  fallback.writeUInt32LE(2,24);
  fallback.copy(flash,metadata);
  const writes: number[] = [];
  const device: Device = {chipId:9,flashSize:'16MB',locked:false,
    read:async(address,size)=>Buffer.from(flash.subarray(address,address+size)),
    write:async(address,bytes)=>{writes.push(address);flash.set(bytes,address);}};
  return {device,flash,writes};
}

test('candidate requires the exact board, release digest and trusted RSA-PSS signature', async()=>{
  await verifyImage(policy,next);
  assert.throws(()=>parseRelease({...catalog,board:'unknown'}));
  assert.throws(()=>parseRelease({...catalog,current:[app]}));
  await assert.rejects(verifyImage({...policy,signer:'0'.repeat(64)},next),/release verification/);
  const damaged = Buffer.from(next);
  damaged[sector+1000] ^= 1;
  damaged.writeUInt32LE(crc32(damaged.subarray(sector,sector+1196)),sector+1196);
  await assert.rejects(verifyImage({...policy,app:{...app,sha256:await digest(damaged)}},damaged),/release verification/);
});

test('wrong security state, wrong layout, pending boot and short reads do not write flash', async()=>{
  const {device,flash,writes} = chip();
  await assert.rejects(inspect({...device,locked:true},policy),/security configuration/);
  await assert.rejects(inspect({...device,flashSize:'8MB'},policy),/16 MB/);
  flash[0x8000] ^= 1;
  await assert.rejects(inspect(device,policy),/partition layout/);
  flash[0x8000] ^= 1;
  flash.writeUInt32LE(1,metadata+sector+24);
  await assert.rejects(inspect(device,policy),/not been confirmed/);
  await assert.rejects(inspect({...device,read:async()=>new Uint8Array()},policy),/ended early/);
  assert.deepEqual(writes,[]);
});

test('rechecks boot state immediately before writing',async()=>{
  const {device,flash,writes}=chip();
  const checked = await inspect(device,policy);
  flash[metadata+48] ^= 1;
  await assert.rejects(install(device,policy,next,checked,()=>{}),/Boot state changed/);
  assert.deepEqual(writes,[]);
});

test('reports an already-installed release only after verifying the confirmed app', async () => {
  const {device,flash,writes} = chip();
  const inspected = await inspect(device,policy);
  next.copy(flash,slots[0]);
  const installed = {message:'Signed release 97 is already installed and confirmed.'};
  await assert.rejects(inspect(device,policy),installed);
  await assert.rejects(install(device,policy,next,inspected,()=>{}),installed);
  flash[slots[0]+321] ^= 1;
  await assert.rejects(inspect(device,policy),/does not match the approved release and signing key/);
  assert.deepEqual(writes,[]);
});

test('a first installation can seed its exact recovery copy as a trial', async () => {
  const {device, flash, writes} = chip();
  next.copy(flash, slots[0]);
  flash.fill(255, metadata, metadata + sector);
  flash.fill(255, slots[1], slots[1] + next.length);
  const confirmed = Buffer.from(flash.subarray(metadata + sector, metadata + 2 * sector));
  const checked = await inspectMissingRecovery(device, policy);
  await seedRecovery(device, policy, next, checked, () => {});
  assert.deepEqual(writes, [metadata, slots[1], metadata]);
  assert.deepEqual(flash.subarray(slots[0], slots[0] + next.length), next);
  assert.deepEqual(flash.subarray(slots[1], slots[1] + next.length), next);
  assert.deepEqual(flash.subarray(metadata + sector, metadata + 2 * sector), confirmed);
  assert.equal(flash.readUInt32LE(metadata + 24), 0);
});

test('recovery setup preserves a confirmed fallback and rejects a different running release', async () => {
  const {device, flash, writes} = chip();
  await assert.rejects(inspectMissingRecovery(device, policy), {
    message: "Release 96 is outside this installer's approved upgrade path to release 97.",
  });
  next.copy(flash, slots[0]);
  await assert.rejects(inspectMissingRecovery(device, policy), /confirmed recovery record/);
  assert.deepEqual(writes, []);
});

test('verifies the inactive app and a NEW boot record while retaining all other bytes',async()=>{
  const {device,flash,writes}=chip();
  const before = Buffer.from(flash);
  await install(device,policy,next,await inspect(device,policy),()=>{});
  assert.deepEqual(writes,[metadata,slots[1],metadata]);
  assert.deepEqual(flash.subarray(slots[1],slots[1]+next.length),next);
  const nextRecord=flash.subarray(metadata,metadata+sector);
  assert.equal(nextRecord.readUInt32LE(0),4);
  assert.equal(nextRecord.readUInt32LE(24),0);
  assert.equal(nextRecord.readUInt32LE(28),crc32(nextRecord.subarray(0,4),0xffffffff));
  flash.set(before.subarray(metadata,metadata+sector),metadata);
  flash.set(before.subarray(slots[1],slots[1]+next.length),slots[1]);
  assert.deepEqual(flash,before);
});

test('write interruptions preserve the confirmed app and boot record, with no automatic reattempt',async()=>{
  for (const phase of [1,2,3]) {
    const {device,flash,writes}=chip();
    const before=Buffer.from(flash);
    const checked=await inspect(device,policy);
    const write=device.write;
    device.write=async(address,bytes)=>{
      if(writes.length===phase-1) {
        await write(address,bytes.subarray(0,32));
        throw Error('USB interrupted');
      }
      await write(address,bytes);
    };
    await assert.rejects(install(device,policy,next,checked,()=>{}),/interrupted/);
    assert.equal(writes.length,phase);
    assert.deepEqual(flash.subarray(metadata+sector,metadata+2*sector),before.subarray(metadata+sector,metadata+2*sector));
    assert.deepEqual(flash.subarray(slots[0],slots[0]+old.length),old);
  }
});

test('a second signed update requires a confirmed first boot and retains that fallback', async () => {
  const {device,flash,writes} = chip();
  const last = signedFixture(98);
  const finalPolicy = parseRelease({...catalog, current:[app],
    app:{release:98,size:last.length,sha256:await digest(last)}});

  await assert.rejects(inspect(device,finalPolicy), /outside/);
  assert.deepEqual(writes,[]);
  await install(device,policy,next,await inspect(device,policy),()=>{});

  // Only the bootloader and the running app may advance a trial. Model their
  // outcomes in memory so a pending or failed first step cannot authorise 98.
  for (const state of [0,1,3,4]) {
    flash.writeUInt32LE(state,metadata+24);
    await assert.rejects(inspect(device,finalPolicy),state < 2 ? /not been confirmed/ : /outside/);
  }
  assert.deepEqual(writes,[metadata,slots[1],metadata]);
  flash.writeUInt32LE(2,metadata+24);
  const confirmed = Buffer.from(flash.subarray(metadata,metadata+sector));
  const checked = await inspect(device,finalPolicy);
  assert.equal(checked.release,97);
  await install(device,finalPolicy,last,checked,()=>{});
  assert.deepEqual(writes.slice(3),[metadata+sector,slots[0],metadata+sector]);
  assert.deepEqual(flash.subarray(metadata,metadata+sector),confirmed);
  assert.deepEqual(flash.subarray(slots[1],slots[1]+next.length),next);
  assert.deepEqual(flash.subarray(slots[0],slots[0]+last.length),last);
  assert.equal(flash.readUInt32LE(metadata+sector+24),0);
  await assert.rejects(inspect(device,finalPolicy), /not been confirmed/);
  flash.writeUInt32LE(2,metadata+sector+24);
  await assert.rejects(inspect(device,finalPolicy), /already installed and confirmed/);
});

test('verified status precedes port close and survives a failed close', async()=>{
  const {device,writes}=chip();
  const checked=await inspect(device,policy);
  const messages:string[]=[];
  let release!:()=>void;
  const waiting=new Promise<void>(resolve=>{release=resolve;});
  let closing!:()=>void;
  const started=new Promise<void>(resolve=>{closing=resolve;});
  const result=runUsbWrite(()=>install(device,policy,next,checked,()=>{}),async()=>{
    closing();
    await waiting;
    throw Error('close failed');
  },message=>messages.push(message),'Trial verified.','Check recovery.');
  await started;
  assert.deepEqual(messages,['Trial verified.']);
  release();
  await result;
  assert.match(messages.at(-1)!,/^Trial verified\.[\s\S]*could not close/);
  assert.deepEqual(writes,[metadata,slots[1],metadata]);
});

test('an interrupted write stays unverified even if USB cleanup also fails', async()=>{
  const messages:string[]=[];
  let attempts=0;
  await runUsbWrite(async()=>{attempts++;throw Error('USB lost');},
    async()=>{throw Error('close failed');},message=>messages.push(message),'Trial verified.','Check recovery.');
  assert.equal(attempts,1);
  assert.equal(messages.length,2);
  for (const message of messages) {
    assert.match(message,/Installation not verified/);
    assert.match(message,/USB lost/);
    assert.match(message,/Check recovery/);
    assert.doesNotMatch(message,/Trial verified/);
  }
});

test('flash corruption blocks trial selection',async()=>{
  const {device,flash,writes}=chip();
  const checked=await inspect(device,policy), read=device.read;
  device.read=async(address,size)=>{
    if(writes.length===2 && address===slots[1]) flash[slots[1]] ^= 1;
    return read(address,size);
  };
  await assert.rejects(install(device,policy,next,checked,()=>{}),/readback verification/);
  assert.deepEqual(writes,[metadata,slots[1]]);
  assert(flash.subarray(metadata,metadata+sector).every(value=>value===255));
});
