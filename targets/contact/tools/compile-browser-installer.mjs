// Build firmware only. No --upload, port enumeration, erase or serial access.
import {readFile,writeFile,mkdir} from 'node:fs/promises';
import {resolve,join} from 'node:path';
import {spawnSync,execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {flashArguments} from './build-browser-installer.mjs';
import {gatewayRelease} from '../../../core/board-sources.mjs';
const [cli,outputArg]=process.argv.slice(2);
if(!cli||!outputArg)throw Error('Usage: node tools/compile-browser-installer.mjs <arduino-cli-executable> <new-build-directory>');
if(execFileSync('git',['status','--porcelain'],{encoding:'utf8'}).trim())throw Error('Commit/review source before producing installer builds.');
// Installer receipts must describe the sketches produced by the current shared source.
execFileSync(process.execPath,[resolve('tools/build-sketch.mjs'),'--check'],{stdio:'inherit',windowsHide:true});
const revision=execFileSync('git',['rev-parse','HEAD'],{encoding:'utf8'}).trim();
const boards=JSON.parse(await readFile('boards/manifest.json','utf8')).boards;
const {packageVersion:version}=await gatewayRelease();
const output=resolve(outputArg);await mkdir(output);const builds=[];
const hash=bytes=>createHash('sha256').update(bytes).digest('hex');
for(const board of boards){
 const sketch=resolve('generated',board.artifact.slice(0,-4)),source=join(sketch,board.artifact),before=hash(await readFile(source));
 const directory=join(output,board.id);await mkdir(directory);
 const fqbn=board.fqbn+':'+Object.entries(board.buildProperties).map(([key,value])=>key+'='+value).join(',');
 const args=['compile','--fqbn',fqbn,'--build-path',directory,sketch];
 const properties=spawnSync(cli,[...args,'--show-properties=expanded'],{encoding:'utf8',windowsHide:true,maxBuffer:8*1024*1024});
 if(properties.status!==0)throw Error('Arduino build properties unavailable. Install ESP32 core 3.3.10 first.');
 const platform=properties.stdout.split(/\r?\n/).find(line=>line.startsWith('runtime.platform.path='));
 if(!platform||!/[\\/]3\.3\.10$/.test(platform))throw Error('Installer builds require Arduino-ESP32 3.3.10.');
 const result=spawnSync(cli,args,{stdio:'inherit',windowsHide:true});if(result.status!==0)throw Error('Arduino compilation failed; partial build retained.');
 if(before!==hash(await readFile(source)))throw Error('Sketch changed during compilation.');
 const options=JSON.parse(await readFile(join(directory,'build.options.json'),'utf8'));if(options.fqbn!==fqbn)throw Error('Unexpected board configuration.');
 const parts=[];
 for(const part of flashArguments(await readFile(join(directory,'flash_args'),'utf8')))
  parts.push({file:part.file,sha256:hash(await readFile(join(directory,part.file)))});
 await writeFile(join(directory,'installer-build.json'),JSON.stringify({board:board.id,sourceRevision:revision,core:'3.3.10',fqbn,sketchSHA256:before,parts},null,2)+'\n',{flag:'wx'});
 builds.push({board:board.id,directory});
}
await writeFile(join(output,'builds.json'),JSON.stringify({version,sourceRevision:revision,builds},null,2)+'\n',{flag:'wx'});
console.log(`Compiled ${builds.length} board profiles without opening USB.`);
