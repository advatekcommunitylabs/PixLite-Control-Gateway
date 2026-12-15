import {realpath} from 'node:fs/promises';
import {resolve,relative,sep} from 'node:path';

// A dedicated validation build must never replace source or another checkout.
export async function assetOutput(root:string,requested?:string):Promise<string>{
  const output=resolve(root,requested??'dist'),rel=relative(root,output);
  if(rel!=='dist'&&!rel.startsWith('.local'+sep))throw Error('Build output must be dist or a private .local directory.');
  const actual=await realpath(output),same=(a:string,b:string)=>process.platform==='win32'?a.toLowerCase()===b.toLowerCase():a===b;
  if(!same(actual,output))throw Error('Build output must not use a symlink or junction.');
  return output;
}
