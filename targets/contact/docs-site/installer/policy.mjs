// Release metadata is trusted only after its containing site/release is reviewed.
// Digests bind downloaded bytes; they are not independent publisher authentication.
export const dongleM='sonoff-dongle-m-mg24';
const version=/^[0-9]+\.[0-9]+\.[0-9]+(?:-(?:bench|beta)\.[0-9]+)?$/;
const waveshare={chipFamily:'ESP32-S3',flashBytes:0x1000000,version,
 offsets:[0,0x8000,0xe000,0x10000],limits:[0x8000,0x1000,0x2000,0x300000]};
const dongleAppOffset=0xe0000;
const sonoff={chipFamily:'ESP32',flashBytes:0x400000,version,
 offsets:[0],limits:[0x3b0000]};
const profiles=new Map([['waveshare-esp32-s3-eth',waveshare],['waveshare-esp32-s3-eth-8di-8ro',waveshare],[dongleM,sonoff]]);
export const ids=new Set(profiles.keys());
const record=value=>value!==null&&typeof value==='object'&&!Array.isArray(value);
const fail=()=>{throw Error('This installer package is incomplete or incompatible. Use the hardware guide.');};
const integer=value=>Number.isSafeInteger(value)&&value>=0;
const matches=(pattern,value)=>typeof value==='string'&&pattern.exec(value)?.[0]===value;
// Validate the image metadata for a bench trial. The shared page uses release() before downloading parts.
export function candidate(value,expectedBoard){
 const profile=profiles.get(expectedBoard);
 if(!record(value)||value.schemaVersion!==1||!profile||value.board!==expectedBoard||
   value.chipFamily!==profile.chipFamily||value.flashBytes!==profile.flashBytes||
   !matches(profile.version,value.version)||
   !matches(/^[0-9a-f]{40}$/,value.sourceRevision)||
   !Array.isArray(value.parts)||value.parts.length!==profile.offsets.length)fail();
 const names=new Set();
 value.parts.forEach((part,i)=>{
  if(!record(part)||part.offset!==profile.offsets[i]||!integer(part.bytes)||!part.bytes||part.bytes>profile.limits[i]||
    !matches(/^firmware-[a-z0-9-]+\.bin$/,part.path)||names.has(part.path)||
    !matches(/^[0-9a-f]{64}$/,part.sha256))fail();
  names.add(part.path);
 });
 const approved=value.qualification;
 if(!record(approved)||approved.sourceRevision!==value.sourceRevision)fail();
 if(expectedBoard===dongleM){
  const [factory]=value.parts;
  if(factory.path!=='firmware-factory.bin'||factory.bytes<dongleAppOffset+56||approved.factorySha256!==factory.sha256)fail();
 }
 return value;
}
export function release(value,expectedBoard){
 candidate(value,expectedBoard);
 const approved=value.qualification;
 if(approved.browserUsb!==true||approved.boardVerified!==true||approved.restoreVerified!==true)fail();
 if(expectedBoard===dongleM){
  if(approved.poeBootVerified!==true||approved.mg24Verified!==true||approved.zigbeeCuesVerified!==true)fail();
 }else if(approved.settingsPreserved!==true)fail();
 return value;
}

async function sha256(bytes){
 const digest=await crypto.subtle.digest('SHA-256',bytes);
 return [...new Uint8Array(digest)].map(n=>n.toString(16).padStart(2,'0')).join('');
}

// Match the factory packager's layout, including erased partition padding
// and both boot records. A valid package hash alone cannot tell us whether
// the merged image would boot the gateway or stay in USB recovery.
const partitionSha='619e5a9b645198b25d04949997221f587776965dfd13cbceddf9862c53e655c1';
const bootSelectionSha='f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0';
const recoveryMarker=new TextEncoder().encode('PixLite Gateway USB recovery\r\n\0');
const probeMarker=new TextEncoder().encode('PixLiteProbe');
function contains(bytes,marker){
 for(let i=bytes.indexOf(marker[0]);i>=0;i=bytes.indexOf(marker[0],i+1)){
  if(marker.every((byte,n)=>byte===bytes[i+n]))return true;
 }
 return false;
}
async function checkDongleFactory(bytes){
 for(const offset of [0x1000,0x10000,dongleAppOffset]){
  if(bytes[offset]!==0xe9||bytes[offset+12]!==0||bytes[offset+13]!==0)fail();
 }
 if(bytes.subarray(0x9000,0xe000).some(byte=>byte!==0xff)||
    await sha256(bytes.subarray(0x8000,0x9000))!==partitionSha||
    await sha256(bytes.subarray(0xe000,0x10000))!==bootSelectionSha)fail();
 // Search only the Safeboot slot. Text in the main app cannot qualify it.
 if(!contains(bytes.subarray(0x10000,dongleAppOffset),recoveryMarker))fail();
 // Local staging and browser downloads must both reject the private probe,
 // even if someone generates a fresh catalogue for the wrong build.
 const app=bytes.subarray(dongleAppOffset);
 if(app.length<56||app[23]!==1||contains(app,probeMarker))fail();
 const hash=new Uint8Array(await crypto.subtle.digest('SHA-256',app.subarray(0,-32)));
 if(!app.subarray(-32).every((byte,i)=>byte===hash[i]))fail();
}

export async function checkedParts(value,base,fetcher=fetch){
 const parts=[];
 for(const part of value.parts){
  const url=new URL(part.path,base);if(url.origin!==new URL(base).origin)fail();
  const response=await fetcher(url,{credentials:'omit',redirect:'error'});if(!response.ok)fail();
  const stream=response.body?.getReader();if(!stream)fail();
  const chunks=[];let count=0;
  try{for(;;){const next=await stream.read();if(next.done)break;count+=next.value.byteLength;
   if(count>part.bytes)fail();chunks.push(next.value);}}
  finally{await stream.cancel().catch(()=>{});}
  if(count!==part.bytes)fail();const bytes=new Uint8Array(count);let position=0;
  for(const chunk of chunks){bytes.set(chunk,position);position+=chunk.length;}
  if(await sha256(bytes)!==part.sha256)fail();
  if(value.board===dongleM)await checkDongleFactory(bytes);
  parts.push({offset:part.offset,bytes});
 }
 return parts;
}
export function webManifest(value,paths){
 const profile=profiles.get(value.board);
 if(!profile||paths.length!==value.parts.length)fail();
 const isDongle=value.board===dongleM;
 // ESP Web Tools 10.5.2 erases a new device without asking if this flag is false.
 return {name:isDongle?'PixLite Control Gateway - SONOFF Dongle-M MG24':'Advatek Contact Trigger - '+value.board,version:value.version,
  new_install_prompt_erase:true,new_install_improv_wait_time:0,
  builds:[{chipFamily:profile.chipFamily,parts:value.parts.map((part,i)=>({path:paths[i],offset:part.offset}))}]};
}
