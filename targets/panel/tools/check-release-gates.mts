// Local release preflight. This validates recorded evidence, not physical claims.
// It never signs, flashes, pushes, publishes or changes repository visibility.
import {execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {readFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {resolve} from 'node:path';
import {boardSources} from '../../../core/board-sources.mjs';

const root=fileURLToPath(new URL('../',import.meta.url)),sha=(bytes:Uint8Array|string)=>createHash('sha256').update(bytes).digest('hex');
const record=(value:unknown):value is Record<string,unknown>=>!!value&&typeof value==='object'&&!Array.isArray(value);
const names=execFileSync('git',['ls-files','--cached','--others','--exclude-standard','-z'],{cwd:root,encoding:'utf8'}).split('\0').filter(name=>name&&name!=='docs/release-gates.json').sort();
const code=createHash('sha256'),content=createHash('sha256');
for(const name of names){
 const bytes=await readFile(resolve(root,name));content.update(name+'\0').update(bytes);
 if(!name.endsWith('.md')&&name!=='docs/developer/release-audit-result.json')code.update(name+'\0').update(bytes);
}
// The ESP-IDF staging tool also compiles files outside targets/panel.
const panelId='portworld-yc-sm43p-395hsd';
const {board,files}=boardSources(panelId,'panel');
code.update(`core/boards.json#${panelId}\0`).update(JSON.stringify(board));
for(const name of ['board-sources.mjs','board_sources.py',...files]){
 code.update(`core/${name}\0`).update(await readFile(resolve(root,'../../core',name)));
}
// The installed workspace imports these shared browser modules outside its target.
for (const path of ['installer/workspace.css','installer/backup-format.mjs','installer/progress.mjs','installer/progress.d.mts','installer/cue-editor.mjs','installer/cue-editor.d.mts','installer/osc-settings.d.mts','installer/osc-settings.mjs']) {
 const bytes=await readFile(resolve(root,'../..',path));
 code.update(path+'\0').update(bytes);
 content.update(path+'\0').update(bytes);
}
const codeSHA256=code.digest('hex'),contentSHA256=content.digest('hex');
if(process.argv.includes('--source'))console.log(JSON.stringify({codeSHA256,contentSHA256}));
else {
 const value:unknown=JSON.parse(await readFile(resolve(root,'docs/release-gates.json'),'utf8'));
 const required=['code_audit','offline_suite','hardware_identity','usb_update_and_recovery','installed_web_setup','adar_dual_role','a4s_playback_restoration','e16s_playback_restoration','lcd_acceptance','publication_content_review'];
 const installer:unknown=JSON.parse(await readFile(resolve(root,'docs-site/installer.json'),'utf8'));
 if(!record(installer)||typeof installer.installEnabled!=='boolean')throw Error('Invalid installer readiness record');
 if(installer.installEnabled)required.push('browser_usb_installer');
 const failures:string[]=[];
 if(!record(value)||value.schemaVersion!==1||value.model!=='Portworld YC-SM43P'||value.boardProfile!=='395HSD'||!record(value.gates))throw Error('Invalid release gate record');
 if(value.codeSHA256!==codeSHA256)failures.push('Current code has not been bound to this release record');
 if(value.contentSHA256!==contentSHA256)failures.push('Current publishable content has not been reviewed');
 for(const name of required){
  const gate=value.gates[name];
  if(!record(gate)||gate.status!=='passed'){failures.push(name+': pending or failed');continue;}
  if(typeof gate.evidence!=='string'||!/^docs\/developer\/[A-Za-z0-9_-]+\.(md|json)$/.test(gate.evidence)||!gate.evidence.endsWith('.md')&&!gate.evidence.endsWith('.json')||typeof gate.sha256!=='string'||gate.sha256.length!==64||!/^[0-9a-f]{64}$/.test(gate.sha256)){
   failures.push(name+': missing bounded evidence reference');continue;
  }
  try{if(sha(await readFile(resolve(root,gate.evidence)))!==gate.sha256)failures.push(name+': evidence changed');}
  catch{failures.push(name+': evidence unavailable');}
 }
 if(failures.length){console.error('PUBLICATION BLOCKED\n'+failures.join('\n'));process.exitCode=1;}
 else console.log('Recorded gates pass for current source. Public visibility still requires explicit destination readback.');
}
