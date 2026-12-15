import {dongleFactoryFixture} from './dongle-factory-fixture.mjs';
import {test} from 'node:test';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {mkdtemp,readFile,writeFile,mkdir,rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {candidate,dongleM,release,checkedParts,webManifest} from '../docs-site/installer/policy.mjs';
import {flashArguments,checkParts,build} from '../tools/build-browser-installer.mjs';

const digest=bytes=>createHash('sha256').update(bytes).digest('hex');
const offsets=[0,0x8000,0xe000,0x10000];
const board='waveshare-esp32-s3-eth',revision='a'.repeat(40);
const data=new Uint8Array([1,2,3]);
function approved(){return {schemaVersion:1,board,version:'1.0.0-beta.7',sourceRevision:revision,chipFamily:'ESP32-S3',flashBytes:16777216,
 qualification:{browserUsb:true,boardVerified:true,restoreVerified:true,settingsPreserved:true,sourceRevision:revision},
 parts:offsets.map((offset,i)=>({offset,path:`firmware-part-${i}.bin`,bytes:data.length,sha256:digest(data)}))};}

// Use a Uint8Array so slice() always copies a test's mutation.
const factory = Uint8Array.from(dongleFactoryFixture());
const factorySha = digest(factory);
function approvedDongle(){
 return {schemaVersion:1,board:dongleM,version:'0.1.0-bench.1',sourceRevision:revision,chipFamily:'ESP32',flashBytes:0x400000,
  qualification:{browserUsb:true,boardVerified:true,restoreVerified:true,poeBootVerified:true,mg24Verified:true,zigbeeCuesVerified:true,
   sourceRevision:revision,factorySha256:factorySha},
  parts:[{offset:0,path:'firmware-factory.bin',bytes:factory.length,sha256:factorySha}]};
}
const args='--flash-mode dio --flash-freq 80m --flash-size 16MB\n0x0 boot.bin\n0x8000 partitions.bin\n0xe000 bootapp.bin\n0x10000 app.bin';
function firmware(){
 const header=Buffer.alloc(64);header[0]=0xe9;header[2]=2;header[3]=0x4f;header.writeUInt16LE(9,12);
 const table=Buffer.alloc(4096,255);
 const row=(at,type,subtype,offset,size)=>{table.writeUInt16LE(0x50aa,at);table[at+2]=type;table[at+3]=subtype;table.writeUInt32LE(offset,at+4);table.writeUInt32LE(size,at+8);};
 row(0,1,2,0x9000,0x5000);row(32,0,0,0x10000,0x300000);
 return [header,table,Buffer.alloc(8192,255),Buffer.from(header)].map((bytes,i)=>({offset:offsets[i],bytes}));
}

test('approved board produces an erase prompt and no wireless provisioning',()=>{
 const value=release(approved(),board),manifest=webManifest(value,offsets.map((_,i)=>`blob:part${i}`));
 assert.equal(manifest.new_install_prompt_erase,true);assert.equal(manifest.new_install_improv_wait_time,0);
 assert.deepEqual(manifest.builds[0].parts.map(p=>p.offset),offsets);
});
for(const [label,change] of Object.entries({
 board:v=>v.board='other',chip:v=>v.chipFamily='ESP32',unqualified:v=>v.qualification.browserUsb=false,
 revision:v=>v.sourceRevision='prefix'+revision,path:v=>v.parts[0].path='../private.bin',
 offset:v=>v.parts[1].offset=0x9000,oversize:v=>v.parts[3].bytes=3145729,
 duplicate:v=>v.parts[1].path=v.parts[0].path,
 revisionLinefeed:v=>v.sourceRevision+='\n',digestLinefeed:v=>v.parts[0].sha256+='\n',
 versionLinefeed:v=>v.version+='\n',pathLinefeed:v=>v.parts[0].path+='\n',
}))test(`rejects release ${label}`,()=>{const v=approved();change(v);assert.throws(()=>release(v,board));});

test('Dongle-M uses its own 4 MiB ESP32 factory image and prompts before extra erase',async()=>{
 const value=release(approvedDongle(),dongleM);
 const [part]=await checkedParts(value,'https://installer.test/release.json',async()=>new Response(factory));
 assert.equal(part.offset,0);
 const manifest=webManifest(value,['blob:factory']);
 assert.equal(manifest.new_install_prompt_erase,true);
 assert.equal(manifest.new_install_improv_wait_time,0);
 assert.deepEqual(manifest.builds,[{chipFamily:'ESP32',parts:[{path:'blob:factory',offset:0}]}]);
 assert.equal(release({...value,version:'0.1.0'},dongleM).version,'0.1.0');
 assert.throws(()=>release(value,board));
 assert.throws(()=>release(approved(),dongleM));
});

for(const [fault,offset] of Object.entries({
 'populated NVS':0x9000,'wrong app partition':0x8065,'invalid partition checksum':0x80b0,
 'wrong boot selection':0xe000,'changed second boot record':0xf000,'missing USB recovery marker':0x11000,
 'missing app digest flag':0xe0000+23,'corrupted app payload':0xe0000+24,'corrupted app digest':factory.length-1,
}))test('Dongle-M rejects '+fault+' even when the package digest matches',async()=>{
 const bytes=factory.slice();
 bytes[offset]^=1;
 const value=approvedDongle();
 value.parts[0].sha256=value.qualification.factorySha256=digest(bytes);
 await assert.rejects(checkedParts(release(value,dongleM),'https://installer.test/release.json',async()=>new Response(bytes)));
});

for(const probe of [false,true])test(probe?'private probe cannot pass with fresh app and package digests':
 'the normal app cannot supply a missing Safeboot marker',async()=>{
 const bytes=factory.slice();
 if(!probe)bytes[0x11000]=0;
 bytes.set(new TextEncoder().encode(probe?'PixLiteProbe':'PixLite Gateway USB recovery\r\n\0'),0xe0000+24);
 bytes.set(createHash('sha256').update(bytes.subarray(0xe0000,-32)).digest(),bytes.length-32);
 const value=approvedDongle();
 value.parts[0].bytes=bytes.length;
 value.parts[0].sha256=value.qualification.factorySha256=digest(bytes);
 await assert.rejects(checkedParts(release(value,dongleM),'https://installer.test/release.json',async()=>new Response(bytes)));
});

test('a pending Dongle-M candidate can be checked for a local hardware trial',async()=>{
 const value=approvedDongle();
 value.qualification.browserUsb=false;
 const checked=candidate(value,dongleM);
 assert.equal(checked.qualification.browserUsb,false);
 assert.throws(()=>release(checked,dongleM));
 const [part]=await checkedParts(checked,'http://localhost/release.json',async()=>new Response(factory));
 assert.equal(part.offset,0);
 const changed=factory.slice();
 changed[changed.length-1]^=1;
 await assert.rejects(checkedParts(checked,'http://localhost/release.json',async()=>new Response(changed)));
});

for(const key of ['browserUsb','boardVerified','restoreVerified','poeBootVerified','mg24Verified','zigbeeCuesVerified']){
 test(`Dongle-M refuses a pending ${key} check`,()=>{
  const value=approvedDongle();value.qualification[key]=false;
  assert.throws(()=>release(value,dongleM));
 });
}

test('Dongle-M blocks packages written before the physical Zigbee cue gate',()=>{
 const value=approvedDongle();delete value.qualification.zigbeeCuesVerified;
 assert.throws(()=>release(value,dongleM));
});

for(const [label,change] of Object.entries({
 chip:v=>v.chipFamily='ESP32-S3',size:v=>v.flashBytes=0x1000000,
 name:v=>v.parts[0].path='firmware-app.bin',offset:v=>v.parts[0].offset=0xe0000,
 short:v=>v.parts[0].bytes=24,long:v=>v.parts[0].bytes=0x3b0001,
 image:v=>v.parts[0].sha256='b'.repeat(64),revision:v=>v.qualification.sourceRevision='b'.repeat(40),
}))test(`Dongle-M rejects a mismatched ${label}`,()=>{
 const value=approvedDongle();change(value);assert.throws(()=>release(value,dongleM));
});

test('checks every downloaded byte before producing flash parts',async()=>{
 let calls=0;const result=await checkedParts(approved(),'https://installer.test/releases/release.json',async url=>{
  assert.equal(url.origin,'https://installer.test');++calls;return new Response(data);
 });assert.equal(calls,4);assert.deepEqual(result.map(p=>p.offset),offsets);
});
for(const [label,response] of Object.entries({short:()=>new Response(data.slice(0,2)),long:()=>new Response(new Uint8Array(4)),
 digest:()=>new Response(new Uint8Array(3)),http:()=>new Response('',{status:404})}))
 test(`download ${label} prevents installation`,async()=>{await assert.rejects(checkedParts(approved(),'https://installer.test/release.json',async()=>response()));});

test('accepts split Arduino flash map and refuses private/merged write maps',()=>{
 assert.deepEqual(flashArguments(args).map(p=>p.offset),offsets);
 for(const value of [args.replace('0x8000','0x9000'),args.replace('boot.bin','../boot.bin'),args.replace('16MB','8MB'),args+' 0x9000 identity.bin'])assert.throws(()=>flashArguments(value));
 checkParts(firmware());const merged=firmware();merged[0].bytes=Buffer.alloc(65536);assert.throws(()=>checkParts(merged),/persistent data/);
 const wrong=firmware();wrong[3].bytes.writeUInt16LE(0,12);assert.throws(()=>checkParts(wrong),/ESP32-S3/);
});

test('packages two source-bound candidates without enabling them; refuses overwrite and changed build bytes',async()=>{
 const root=await mkdtemp(join(tmpdir(),'advatek-installer-'));
 try{
  const builds=[];
  for(const id of [board,board+'-8di-8ro']){
   const directory=join(root,id);await mkdir(directory);const parts=firmware(),map=flashArguments(args);
   for(let i=0;i<parts.length;++i)await writeFile(join(directory,map[i].file),parts[i].bytes);
   await writeFile(join(directory,'flash_args'),args);
   await writeFile(join(directory,'installer-build.json'),JSON.stringify({board:id,sourceRevision:revision,core:'3.3.10',parts:map.map((p,i)=>({file:p.file,sha256:digest(parts[i].bytes)}))}));
   builds.push({board:id,directory});
  }
  const input={version:'1.0.0-beta.7',sourceRevision:revision,builds},output=join(root,'output');await build(input,output);
  const candidate=JSON.parse(await readFile(join(output,board,'release.json'),'utf8'));
  assert.equal(candidate.qualification.browserUsb,false);assert.throws(()=>release(candidate,board));
  await assert.rejects(build(input,output),/EEXIST/);
  await writeFile(join(builds[0].directory,'app.bin'),Buffer.alloc(64));
  await assert.rejects(build(input,join(root,'changed')),/changed after compilation/);
 }finally{await rm(root,{recursive:true,force:true});}
});
