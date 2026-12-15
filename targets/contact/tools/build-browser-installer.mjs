// Offline packaging only. This command never opens a serial port or flashes.
import {readFile,mkdir,writeFile,lstat,realpath} from 'node:fs/promises';
import {resolve,join} from 'node:path';
import {createHash} from 'node:crypto';
import {pathToFileURL} from 'node:url';
const sha=bytes=>createHash('sha256').update(bytes).digest('hex');
const matches=(pattern,value)=>typeof value==='string'&&pattern.exec(value)?.[0]===value;
export function flashArguments(text){
 const tokens=text.trim().split(/\s+/),options={};
 while(tokens[0]?.startsWith('--')){
  const key=tokens.shift().replaceAll('_','-');if(options[key]!==undefined||!['--flash-mode','--flash-freq','--flash-size'].includes(key))throw Error('Unexpected flash option');options[key]=tokens.shift();
 }
 if(options['--flash-mode']!=='dio'||options['--flash-freq']!=='80m'||options['--flash-size']!=='16MB'||tokens.length!==8)throw Error('Expected the reviewed 16MB DIO/80m build map');
 const parts=[];
 for(let i=0;i<tokens.length;i+=2){
  if(!/^0x[0-9a-f]+$/i.test(tokens[i])||!/^[A-Za-z0-9_.-]+\.bin$/.test(tokens[i+1])||tokens[i+1].includes('..'))throw Error('Invalid build path/address');
  parts.push({offset:Number(tokens[i]),file:tokens[i+1]});
 }
 if(parts.map(p=>p.offset).join()!=='0,32768,57344,65536')throw Error('Unsupported build map');return parts;
}
export function partitions(bytes){
 const records=[];
 for(let at=0;at+32<=bytes.length;at+=32){
  const magic=bytes.readUInt16LE(at);if(magic===65535)break;
  if(magic===0xebeb){if(!createHash('md5').update(bytes.subarray(0,at)).digest().equals(bytes.subarray(at+16,at+32)))throw Error('Partition checksum mismatch');break;}
  if(magic!==0x50aa)throw Error('Invalid partition table');
  const row={type:bytes[at+2],subtype:bytes[at+3],offset:bytes.readUInt32LE(at+4),size:bytes.readUInt32LE(at+8)};
  if(!row.size||row.offset+row.size>16777216||records.some(p=>row.offset<p.offset+p.size&&p.offset<row.offset+row.size))throw Error('Invalid partition range');records.push(row);
 }
 if(!records.some(p=>p.type===1&&p.subtype===2&&p.offset===0x9000&&p.size===0x5000)||!records.some(p=>p.type===0&&p.offset===0x10000&&p.size===0x300000))throw Error('Wrong Arduino partition scheme');return records;
}
export function checkParts(parts){
 if(!Array.isArray(parts)||parts.length!==4||parts.some(p=>!Buffer.isBuffer(p.bytes)||p.bytes.length<16))throw Error('Incomplete firmware parts');
 const table=partitions(parts[1].bytes);
 for(const part of parts){
  const end=part.offset+Math.ceil(part.bytes.length/4096)*4096;
  if(table.some(p=>p.type===1&&p.subtype!==0&&part.offset<p.offset+p.size&&p.offset<end))throw Error('Write would erase persistent data');
 }
 for(const i of [0,3])if(parts[i].bytes[0]!==0xe9||parts[i].bytes.readUInt16LE(12)!==9)throw Error('Expected ESP32-S3 firmware');
 if(parts[0].bytes[2]!==2||parts[0].bytes[3]!==0x4f)throw Error('Bootloader flash header must already be DIO/80m/16MB');
 if(parts[0].bytes.length>32768||parts[1].bytes.length>4096||parts[2].bytes.length>8192||parts[3].bytes.length>3145728||parts.some(p=>p.bytes.length<16))throw Error('Firmware part outside reviewed bounds');
}
export async function build(input,output){
 const boards=JSON.parse(await readFile(new URL('../boards/manifest.json',import.meta.url),'utf8')).boards;
 if(!input||!matches(/^[0-9]+\.[0-9]+\.[0-9]+(?:-(?:bench|beta)\.[0-9]+)?$/,input.version)||!matches(/^[0-9a-f]{40}$/,input.sourceRevision)||!Array.isArray(input.builds)||input.builds.length!==boards.length)throw Error('Invalid build receipt');
 const prepared=[];
 for(const board of boards){
  const selected=input.builds.find(b=>b.board===board.id);if(!selected)throw Error('Missing board build');
  const directory=await realpath(selected.directory),receipt=JSON.parse(await readFile(join(directory,'installer-build.json'),'utf8'));
  if(receipt.board!==board.id||receipt.sourceRevision!==input.sourceRevision||receipt.core!=='3.3.10'||!Array.isArray(receipt.parts))throw Error('Compiled build receipt does not match');
  const parts=[];
  for(const part of flashArguments(await readFile(join(directory,'flash_args'),'utf8'))){
   const file=join(directory,part.file);if(!(await lstat(file)).isFile()||await realpath(file)!==file)throw Error('Only regular build files are accepted');
   const max=[32768,4096,8192,3145728][parts.length];if((await lstat(file)).size>max)throw Error('Oversized build file');
   const bytes=await readFile(file),digest=sha(bytes);
   if(!receipt.parts.some(p=>p.file===part.file&&p.sha256===digest))throw Error('Build bytes changed after compilation');parts.push({...part,bytes});
  }
  checkParts(parts);
  const release={schemaVersion:1,board:board.id,version:input.version,sourceRevision:input.sourceRevision,chipFamily:'ESP32-S3',flashBytes:16777216,
   qualification:{browserUsb:false,boardVerified:false,restoreVerified:false,settingsPreserved:false,sourceRevision:input.sourceRevision},
   parts:parts.map((part,i)=>({path:'firmware-'+['bootloader','partitions','boot-app','application'][i]+'.bin',offset:part.offset,bytes:part.bytes.length,sha256:sha(part.bytes)}))};
  prepared.push({board,parts,release});
 }
 // CreateNew prevents overwriting a release or earlier failure evidence.
 await mkdir(output);
 for(const item of prepared){const directory=join(output,item.board.id);await mkdir(directory);
  for(let i=0;i<item.parts.length;++i)await writeFile(join(directory,item.release.parts[i].path),item.parts[i].bytes,{flag:'wx'});
  await writeFile(join(directory,'release.json'),JSON.stringify(item.release,null,2)+'\n',{flag:'wx'});
 }
 await writeFile(join(output,'README.txt'),'Candidate packages only. Complete browser USB, board, restore and settings-preservation qualification before deployment. No serial operation was performed.\n',{flag:'wx'});
}
if(process.argv[1]&&import.meta.url===pathToFileURL(resolve(process.argv[1])).href){
 const [source,output]=process.argv.slice(2);if(!source||!output)throw Error('Usage: node tools/build-browser-installer.mjs <builds.json> <new-output-directory>');
 await build(JSON.parse(await readFile(source,'utf8')),resolve(output));console.log('Built candidate installer packages; Connect remains disabled pending qualification.');
}
