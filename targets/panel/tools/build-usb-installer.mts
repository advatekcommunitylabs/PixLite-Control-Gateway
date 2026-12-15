import {cp,mkdir,readFile,stat,writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
import {build} from 'vite';
import {parseRelease,verifyImage} from '../docs-site/usb/install.ts';
import {includeGatewayInstaller} from './gateway-installer-shell.mts';

const root = fileURLToPath(new URL('..',import.meta.url));
type Inputs = {catalog: string; app: string};

export async function buildUsbInstaller(output: string, inputs?: Inputs) {
  const catalog = inputs ? await readCatalog(inputs) : null;
  const target = resolve(output,'usb');
  await mkdir(target,{recursive:true});
  await build({configFile:resolve(root,'vite.usb.config.mts'),build:{outDir:target}});
  await writeFile(resolve(target,'release.json'), JSON.stringify(catalog?.json ?? null)+'\n');
  if (catalog) await writeFile(resolve(target,'app.bin'),catalog.image);
  await cp(resolve(root,'docs-site/usb/OFFLINE.txt'),resolve(target,'OFFLINE.txt'));
  await cp(resolve(root,'docs-site/usb/serve-offline.py'),resolve(output,'serve-offline.py'));
  await mkdir(resolve(target,'licenses'),{recursive:true});
  for (const name of ['esptool-js','pako']) {
    await cp(resolve(root,'node_modules',name,'LICENSE'),resolve(target,'licenses',name+'.txt'));
  }
}

async function readCatalog(inputs: Inputs) {
  if ((await stat(inputs.catalog)).size > 8192) throw Error('Installer catalog exceeds 8 KiB.');
  const json: unknown = JSON.parse(await readFile(inputs.catalog,'utf8'));
  const catalog = parseRelease(json);
  if ((await stat(inputs.app)).size !== catalog.app.size) throw Error('App length differs from the catalog.');
  const image = await readFile(inputs.app);
  await verifyImage(catalog,image);
  return {json,image};
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [output,catalog,app,...extra] = process.argv.slice(2);
  if (!output || !catalog || !app || extra.length) {
    throw Error('Usage: node --experimental-strip-types tools/build-usb-installer.mts <new-output-folder> <approved-catalog.json> <signed-app.bin>');
  }
  await buildUpdateKit(output,{catalog,app});
  await includeGatewayInstaller(root,output,'update');
}

// Both the offline kit and the Gateway site use the same verifier, recovery
// instructions and serial code. Only the standalone kit needs its own chooser.
export async function buildUpdateKit(output: string, inputs: Inputs) {
  await mkdir(resolve(output),{recursive:false});
  await buildUsbInstaller(output,inputs);
  await writeFile(resolve(output,'installation.html'),`<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Touch Panel recovery</title><link rel="stylesheet" href="./usb/assets/recovery.css">
<main><h1>Touch Panel recovery</h1>
<p>If installation was interrupted, disconnect USB and reconnect power. Check the running release and saved configuration before a new attempt.</p>
<p>Keep the exported configuration and the original installer. This package needs a confirmed, supported Advatek app and cannot restore factory firmware or an unconfirmed boot state. If the panel still cannot start, contact the release maintainer with the model, previous release and last installer status.</p>
<p><a href="./usb/">Return to the USB installer</a></p></main></html>`);
  await cp(resolve(root,'docs-site/usb/style.css'),resolve(output,'usb/assets/recovery.css'));
}
