import {createHash} from 'node:crypto';
import {readFileSync,writeFileSync,readdirSync,existsSync,statSync,realpathSync,mkdirSync,copyFileSync,cpSync} from 'node:fs';
import {resolve,join} from 'node:path';
import {createRequire} from 'node:module';
export function copyInstallerAssets(root,output,{sourceRoot=root,folder='installer',copySource=true}={}){
 const tool=resolve(root,'node_modules/esp-web-tools');
 if(JSON.parse(readFileSync(join(tool,'package.json'),'utf8')).version!=='10.5.2')throw Error('Unexpected installer dependency version');
 const stage=join(output,folder);
 if(copySource)cpSync(resolve(sourceRoot,'docs-site/installer'),stage,{recursive:true});
 const webTools=join(stage,'esp-web-tools');
 cpSync(join(tool,'dist/web'),webTools,{recursive:true});
 // The pinned installer has no completion callback. Change only its success
 // action in the staged copy, retaining the port close and recovery UI.
 const dialogs=readdirSync(webTools).filter(name=>/^install-dialog-[\w-]+\.js$/.test(name));
 if(dialogs.length!==1)throw Error('Expected one pinned ESP Web Tools installer dialog');
 const dialogPath=join(webTools,dialogs[0]);
 const dialog=readFileSync(dialogPath,'utf8');
 const success=/@click=\$\{\(\)=>\{this\._state=i&&this\._installErase\?"PROVISION":"DASHBOARD"\}\}(\s*>\s*)Next(\s*<\/ew-text-button>)/g;
 if([...dialog.matchAll(success)].length!==1)throw Error('Review the pinned ESP Web Tools completion action');
 // Apache 2.0 section 4(b) requires a notice in the modified file itself.
 const change='/*! ESP Web Tools 10.5.2, Apache-2.0. Advatek Community Labs modified the completion action to close the dialog and hand off to setup. */\n';
 writeFileSync(dialogPath,change+dialog.replace(success,'@click=${()=>{this.dispatchEvent(new CustomEvent("pixlite-install-finished",{bubbles:!0,detail:this.manifestPath}));this._closeDialog()}}$1Done$2'));
 if(folder==='usb'){
  // Reuse the exact esptool-js instance that installs the firmware. These
  // export names are private to this pinned bundle, so fail a dependency
  // update before publishing even if its completion handler still matches.
  if(createHash('sha256').update(dialog).digest('hex')!=='eafa63234f09779380ca2421c1c91e2cd4dbf3ec375a07d14541f75f317ac25a')
   throw Error('Review the pinned ESP Web Tools USB reader exports');
  const exposed='\n/*! Advatek Community Labs also exposed the existing serial reader for local backup. */\nexport {ra as ESPLoader,Zs as Transport};\n';
  writeFileSync(dialogPath,readFileSync(dialogPath,'utf8')+exposed);
  writeFileSync(join(stage,'backup-driver.mjs'),`export { ESPLoader, Transport } from './esp-web-tools/${dialogs[0]}';\n`);
 }
 const visited=new Set(),notices=[];
 function license(directory){
  directory=realpathSync(directory);const metadata=JSON.parse(readFileSync(join(directory,'package.json'),'utf8'));
  const id=metadata.name+'@'+metadata.version;if(visited.has(id))return;visited.add(id);
  const target=join(stage,'licenses',encodeURIComponent(id));mkdirSync(target,{recursive:true});
  const files=readdirSync(directory).filter(name=>/^(license|licence|copying|notice)(\.|$)/i.test(name)&&statSync(join(directory,name)).isFile());
  if(!files.length&&id==='@lit-labs/ssr-dom-shim@1.6.0'){
   // This npm tarball omits the repository license. Preserve the pinned tag's
   // BSD text alongside its existing per-file copyright comments.
   copyFileSync(join(sourceRoot,'docs-site/installer/notices/lit-LICENSE'),join(target,'LICENSE'));
   files.push('LICENSE');
  }else if(!files.length)throw Error('Missing dependency license: '+id);
  for(const file of files)if(existsSync(join(directory,file)))copyFileSync(join(directory,file),join(target,file));
  if(metadata.name==='pako'){
   // The package LICENSE contains the MIT text only. Preserve the zlib
   // notice from the shipped implementation too, even after minification.
   const zlib=readFileSync(join(directory,'lib/zlib/inflate.js'),'utf8').replaceAll('\r\n','\n');
   const notice=zlib.match(/^\/\/ \(C\) 1995-2013 Jean-loup Gailly and Mark Adler\n(?:\/\/.*\n)*?\/\/ 3\. This notice may not be removed or altered from any source distribution\./m);
   if(!notice)throw Error('Review the pako zlib notice before packaging');
   writeFileSync(join(target,'ZLIB-NOTICE.txt'),notice[0]+'\n');
   files.push('ZLIB-NOTICE.txt');
  }
  notices.push({name:metadata.name,version:metadata.version,license:metadata.license,files});
  const require=createRequire(join(directory,'package.json'));
  for(const dependency of Object.keys(metadata.dependencies??{})){
   const folder=require.resolve.paths(dependency).map(base=>join(base,dependency)).find(base=>existsSync(join(base,'package.json')));
   if(!folder)throw Error('Cannot resolve dependency license: '+dependency);
   license(folder);
  }
 }
 license(tool);writeFileSync(join(stage,'licenses.json'),JSON.stringify(notices,null,2)+'\n');
}
