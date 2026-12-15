import {createHash} from 'node:crypto';
import {cp,mkdir,readFile,rename,writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {build} from 'vite';
import {finalRanges,flashBytes,prepare,staticParts,stockRanges} from '../docs-site/usb/stock-install.ts';
import {includeGatewayInstaller} from './gateway-installer-shell.mts';

const root = fileURLToPath(new URL('..',import.meta.url));
const [, , output, catalogFile, appFile, bootFile, tableFile, stockFile, idfLicense, ...extra] = process.argv;
if (!output || !catalogFile || !appFile || !bootFile || !tableFile || !stockFile || !idfLicense || extra.length) {
  throw Error('Usage: build-stock-installer.mts <output> <catalog> <signed app> <bootloader> <partition table> <known stock image> <ESP-IDF LICENSE>');
}
const source = resolve(root,'docs-site/usb');
const [catalogText,app,boot,table,stock] = await Promise.all([
  readFile(catalogFile,'utf8'),readFile(appFile),readFile(bootFile),readFile(tableFile),readFile(stockFile),
]);
const stockSHA = createHash('sha256').update(stock).digest('hex');
if (stock.length !== flashBytes || stockSHA !== '1a945a43bfa1e5ef2f1c86aa62250d1d9cbddf6946c4a24af5c0cb9a82b612ed') {
  throw Error('Use the exact verified Portworld stock reference image.');
}
const md5 = (bytes: Uint8Array) => createHash('md5').update(bytes).digest('hex');
const parts = staticParts(boot,table,app);
const final = Buffer.from(stock);
for (const part of parts) final.set(part.bytes,part.address);
const policy = {
  schema:3,
  stockMd5:stockRanges.map(({address,size})=>md5(stock.subarray(address,address+size))),
  finalMd5:finalRanges.map(({address,size})=>md5(final.subarray(address,address+size))),
  staticMd5:parts.map(part=>md5(part.bytes)),
};
await prepare(JSON.parse(catalogText) as unknown,policy,boot,table,app);
const usb = resolve(output,'usb');
await mkdir(usb,{recursive:false});
await build({
  configFile:resolve(root,'vite.usb.config.mts'),
  build:{outDir:usb,rollupOptions:{input:resolve(source,'stock.html')}},
});
await rename(resolve(usb,'stock.html'),resolve(usb,'index.html'));
await Promise.all([
  writeFile(resolve(usb,'release.json'),catalogText),
  writeFile(resolve(usb,'stock.json'),JSON.stringify(policy)),
  writeFile(resolve(usb,'app.bin'),app),
  writeFile(resolve(usb,'bootloader.bin'),boot),
  writeFile(resolve(usb,'partitions.bin'),table),
]);
const licenses = resolve(usb,'licenses');
await mkdir(licenses);
await Promise.all([
  ...['serve-stock.py','generate_nvs.py','requirements-stock.txt','START-USB.cmd'].map(name=>
    cp(resolve(source,name),resolve(output,name))),
  cp(resolve(source,'serve-offline.py'),resolve(output,'serve_offline.py')),
  ...['esptool-js','pako'].map(name=>cp(resolve(root,'node_modules',name,'LICENSE'),resolve(licenses,name+'.txt'))),
  cp(idfLicense,resolve(licenses,'esp-idf.txt')),
  cp(resolve(root,'LICENSE'),resolve(output,'LICENSE')),
  cp(resolve(root,'firmware/yc-sm43p/main/provision_profile.py'),resolve(output,'provision_profile.py')),
]);
await includeGatewayInstaller(root,output,'stock');
