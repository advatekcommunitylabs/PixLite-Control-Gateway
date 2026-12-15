// The default suite intercepts all requests. The optional Windows smoke
// test adds the Dongle-M workspace served on ephemeral loopback only.
// Native, hardware, USB and controller acceptance remain separate gates.
import {spawn,execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {access,mkdir,mkdtemp,readdir,readFile,writeFile} from 'node:fs/promises';
import {openSync,closeSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {resolve} from 'node:path';
import {build} from 'vite';
import {parseArgs} from 'node:util';

const {values} = parseArgs({options:{'gateway-edge':{type:'boolean'}}});
const gatewayEdge = values['gateway-edge'] === true;

const root=fileURLToPath(new URL('../',import.meta.url));
const gateway=fileURLToPath(new URL('../../../',import.meta.url));
// Keep a focused Edge report distinct from the complete installed matrix.
const suite = gatewayEdge ? 'gateway-edge' : 'installed-suite';
const digestExe = resolve(gateway,'.build/host/Release/test_digest.exe');
if (gatewayEdge) {
 if (process.platform !== 'win32') throw Error('The Dongle-M Digest fixture requires Windows.');
 try {await access(digestExe);} catch {throw Error('Build the Release host tests in .build/host first.');}
}
await mkdir(resolve(root,'.local'),{recursive:true});
const stage=await mkdtemp(resolve(root,'.local/'+suite+'-')),output=resolve(stage,'dist');
await mkdir(output);
const environment:NodeJS.ProcessEnv={...process.env,ADVATEK_BUILD_DIR:output,
 ADVATEK_UI_ASSET_DIR:resolve(output,'device'),ADVATEK_PANEL_ASSET_DIR:resolve(output,'device')};
for(const name of Object.keys(environment))if(/^ADVATEK_.*_(ENGINE|WIDTH|ARTIFACT_DIR)$/.test(name))delete environment[name];
if(gatewayEdge){
 environment.ADVATEK_EDITOR_ENGINE='msedge';
 environment.ADVATEK_DISCOVERY_ENGINE='msedge';
}
const files=gatewayEdge ? ['gateway','group-cues','osc','discovery'].map(name=>'check-installed-'+name+'.mts') :
 (await readdir(resolve(root,'tests'))).filter(name=>/^check-installed-[a-z-]+\.mts$/.test(name)).sort();
async function sourceDigest():Promise<string>{
 // The installed application imports shared gateway modules. An edit to any
 // of those inputs during the fixture run invalidates its evidence as well.
 const names=execFileSync('git',['ls-files','--cached','--others','--exclude-standard','-z','--','targets/panel','core','installer',
  ...(gatewayEdge ? ['targets/sonoff','tools','tests','CMakeLists.txt'] : [])],
  {cwd:gateway,encoding:'utf8'}).split('\0').filter(Boolean).sort();
 const hash=createHash('sha256');for(const name of names){hash.update(name+'\0');hash.update(await readFile(resolve(gateway,name)));}
 if(gatewayEdge) hash.update(await readFile(digestExe));
 return hash.digest('hex');
}
async function run(name:string,args:string[],cwd=root):Promise<number>{
 const fd=openSync(resolve(stage,name+'.log'),'wx');
 return new Promise((done,reject)=>{
  let settled=false;
  const child=spawn(process.execPath,['--experimental-strip-types',...args],{cwd,env:environment,windowsHide:true,stdio:['ignore',fd,fd]});
  child.once('error',error=>{if(!settled){settled=true;closeSync(fd);reject(error);}});
  child.once('close',code=>{if(!settled){settled=true;closeSync(fd);done(code??1);}});
 });
}
const before=await sourceDigest(),results:{file:string;exit:number}[]=[];
console.log('Installed fixture evidence: '+stage);
await build({configFile:resolve(root,'vite.config.mts'),mode:'panel',build:{outDir:resolve(output,'device'),emptyOutDir:false}});
for(const args of [['--panel'],['--panel','--check']]){
 if(await run(args.length===1?'package':'package-check',['tools/package-web-assets.mts',...args]))throw Error('Installed asset check failed. See '+stage);
}
for(const file of files){
 const exit=await run(file.replace(/\.mts$/,''),['tests/'+file]);results.push({file,exit});console.log(file+': '+(exit?'FAILED':'passed'));
}
if(gatewayEdge) {
 const file='tests/sonoff-ethernet-browser.mjs';
 const exit=await run('sonoff-ethernet-browser',[file,'--edge-only'],gateway);
 results.push({file,exit});console.log(file+': '+(exit?'FAILED':'passed'));
}
const after=await sourceDigest(),complete=before===after&&results.every(item=>item.exit===0);
await writeFile(resolve(stage,'result.json'),JSON.stringify({suite,complete,sourceBefore:before,sourceAfter:after,hardwareTested:false,results},null,2)+'\n');
if(!complete)throw Error('Installed fixture suite incomplete or failed. See '+stage);
console.log(suite+': '+results.length+' fixture programs passed. No hardware acceptance is inferred.');
