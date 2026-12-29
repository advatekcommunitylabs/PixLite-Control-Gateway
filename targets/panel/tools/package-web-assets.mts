interface Asset { route:string; file:string; contentType:string; contentEncoding:string; cacheControl:string; vary:string; rawBytes:number; gzipBytes:number; sha256:string }
interface AssetManifest {schemaVersion:number;indexAlias:string;rawBytes:number;gzipBytes:number;assets:Asset[]}
// Static packaging only. No firmware, device transport, credentials or user state.
import { readFile, writeFile, readdir, mkdir, rm, lstat } from 'node:fs/promises';
import { resolve, dirname, relative, isAbsolute, extname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHash } from 'node:crypto';
import { gzipSync, gunzipSync } from 'node:zlib';
import {assetOutput} from './asset-output.mts';

const root = fileURLToPath(new URL('../', import.meta.url));
const output=await assetOutput(root,process.env.ADVATEK_BUILD_DIR);
const web = resolve(output, 'device'), embedded = resolve(output, 'embedded');
const installed = process.argv.includes('--panel');
const rawBudget = (installed ? 420 : 384) * 1024, storageBudget = 128 * 1024;
const mime: Record<string,string> = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.txt': 'text/plain; charset=utf-8', '.webp': 'image/webp', '.svg': 'image/svg+xml' };
// Only the two reviewed, static brand assets may be served as SVG.
// This does not extend the customer logo formats.
const wordmarks = new Set([
  'd4e47d8dd56d0c781efb11ce1a0b66bc253f414729500b224e65e26c931bc488',
  'bab495ec50cc0082b81d059bd6ec689dc3809f17282a50386684a498248d134e',
]);
const sha256 = (data: import('node:crypto').BinaryLike) => createHash('sha256').update(data).digest('hex');
function within(base: string, path: string) {
  const rel = relative(base, path);
  if (!rel || rel.startsWith('..') || isAbsolute(rel)) throw Error('Invalid build output path: ' + path);
  return path;
}
async function filesIn(dir: string, prefix = ''): Promise<string[]> {
  const result = [];
  for (const entry of await readdir(dir, { withFileTypes: true })) {
    const name = prefix + entry.name;
    if (entry.isSymbolicLink()) throw Error('Symlinks are not allowed in web assets.');
    if (entry.isDirectory()) result.push(...await filesIn(resolve(dir, entry.name), name + '/'));
    else if (entry.isFile()) result.push(name);
  }
  return result.sort();
}
function enforce(rawBytes: number, storageBytes: number) {
  if (rawBytes > rawBudget || storageBytes > storageBudget) throw Error(`Web budget exceeded: ${rawBytes}/${rawBudget} raw bytes, ${storageBytes}/${storageBudget} embedded bytes.`);
}
// One response lets gzip reuse the common MIT terms. Keep each complete
// original verbatim and check the combined content against its sources.
const noticePath = 'licenses/notices.txt';
async function notices() {
  const files = [
    ['PixLite Control Gateway', 'LICENSE'],
    ['PrimeIcons', 'docs/assets/primeicons/LICENSE'],
    ['Advatek brand assets', 'docs/assets/advatek/NOTICE.txt'],
  ] as const;
  const sections = await Promise.all(files.map(async ([name, path]) =>
    Buffer.concat([Buffer.from(name + '\n\n'), await readFile(resolve(root, path)), Buffer.from('\n')])));
  return Buffer.concat(sections);
}
async function verify() {
  const manifestData = await readFile(resolve(embedded, 'asset-manifest.json'));
  const manifest = JSON.parse(manifestData.toString('utf8')) as AssetManifest;
  if (manifest.schemaVersion !== 1 || manifest.indexAlias !== '/index.html') throw Error('Invalid asset manifest.');
  const missingMarks = new Set(wordmarks);
  const expected = [];
  let rawBytes = 0, gzipBytes = 0;
  for (const asset of manifest.assets) {
    if (!asset.route.startsWith('/') || asset.file !== asset.route.slice(1) + '.gz' || asset.contentEncoding !== 'gzip' || asset.contentType !== mime[extname(asset.route)] || asset.vary !== 'Accept-Encoding' || asset.cacheControl !== (asset.route.startsWith('/assets/')?'public, max-age=31536000, immutable':'no-cache')) throw Error('Invalid asset route or response headers.');
    if (asset.route.endsWith('.svg') && !missingMarks.delete(asset.sha256))
      throw Error('Unexpected or duplicate SVG wordmark.');
    const source = await readFile(within(web, resolve(web, asset.route.slice(1))));
    const packed = await readFile(within(embedded, resolve(embedded, asset.file)));
    if (!gunzipSync(packed).equals(source) || sha256(source) !== asset.sha256 || source.length !== asset.rawBytes || packed.length !== asset.gzipBytes) throw Error('Asset verification failed: ' + asset.route);
    rawBytes += source.length; gzipBytes += packed.length; expected.push(asset.file);
  }
  if (missingMarks.size) throw Error('Missing SVG wordmark.');
  if (!expected.includes('index.html.gz') || !expected.includes(noticePath + '.gz') || !(await readFile(resolve(web, noticePath))).equals(await notices()) || !expected.some(p => p.endsWith('.js.gz')) || !expected.some(p => p.endsWith('.css.gz'))) throw Error('Missing runtime asset or license.');
  if (rawBytes !== manifest.rawBytes || gzipBytes !== manifest.gzipBytes || new Set(expected).size !== expected.length) throw Error('Asset totals or duplicate paths are invalid.');
  if (JSON.stringify((await filesIn(embedded)).sort()) !== JSON.stringify([...expected, 'asset-manifest.json'].sort())) throw Error('Unexpected embedded files.');
  if (JSON.stringify((await filesIn(web)).sort()) !== JSON.stringify(manifest.assets.map(a => a.route.slice(1)).sort())) throw Error('Unpackaged production files.');
  const html = await readFile(resolve(web, 'index.html'), 'utf8');
  if (!html.includes(installed ? "connect-src 'self'" : "connect-src 'none'") || /(?:src|href)=["']https?:|@vite\/client/.test(html)) throw Error('The asset connection policy does not match this build.');
  if (manifest.assets.some(a=>/simulator|preview-bridge|virtual-creator/.test(a.route)) || /simulator\.html/.test(html)) throw Error('Host Simulator tools must not ship on the device.');
  let hasProfileClient = false;
  for(const asset of manifest.assets.filter(a=>a.route.endsWith('.js'))) {
    const js=await readFile(resolve(web,asset.route.slice(1)),'utf8');
    if(/BroadcastChannel|\.TouchMock\s*=|advatek-touch-workspace-v1|virtual-create|data-mock-creator|simulator\.html/.test(js))throw Error('Host preview coordination leaked into the device bundle.');
    hasProfileClient ||= js.includes('/api/profile');
  }
  if (hasProfileClient !== installed) throw Error('Panel profile client is missing or present in the wrong build.');
  const storageBytes = gzipBytes + manifestData.length;
  enforce(rawBytes, storageBytes);
  console.log(`Verified ${expected.length} assets: ${rawBytes} raw bytes, ${gzipBytes} gzip bytes, ${storageBytes} embedded bytes including manifest (${(storageBytes / 1024).toFixed(1)} KiB / 128 KiB guard).`);
}

try {
if (process.argv.includes('--check')) await verify();
else {
  const {gzipAsync}=await import('@gfx/zopfli');
  await mkdir(resolve(web, 'licenses'), { recursive: true });
  await writeFile(resolve(web, noticePath), await notices());
  // Only this validated build's generated embedded directory can be replaced.
  within(output, embedded);
  const previous=await lstat(embedded).catch((error:unknown)=>{
    if(error&&typeof error==='object'&&'code'in error&&error.code==='ENOENT')return null;
    throw error;
  });
  if(previous?.isSymbolicLink())throw Error('Embedded output must not be a symlink or junction.');
  await rm(embedded, { recursive: true, force: true });
  await mkdir(embedded, { recursive: true });
  const assets = [];
  for (const name of await filesIn(web)) {
    if (!mime[extname(name)]) throw Error('Unexpected production asset: ' + name);
    const source = await readFile(resolve(web, name)), baseline=gzipSync(source,{level:9}), optimized=Buffer.from(await gzipAsync(source,{numiterations:installed ? 45 : 15})), packed=optimized.length<baseline.length?optimized:baseline;
    const file = name + '.gz', destination = within(embedded, resolve(embedded, file));
    await mkdir(dirname(destination), { recursive: true }); await writeFile(destination, packed);
    assets.push({ route: '/' + name, file, contentType: mime[extname(name)], contentEncoding: 'gzip', cacheControl: name.startsWith('assets/') ? 'public, max-age=31536000, immutable' : 'no-cache', vary: 'Accept-Encoding', rawBytes: source.length, gzipBytes: packed.length, sha256: sha256(source) });
  }
  const rawBytes = assets.reduce((n, a) => n + a.rawBytes, 0), gzipBytes = assets.reduce((n, a) => n + a.gzipBytes, 0);
  await writeFile(resolve(embedded, 'asset-manifest.json'), JSON.stringify({ schemaVersion: 1, indexAlias: '/index.html', rawBytes, gzipBytes, assets }) + '\n');
  await verify();
}

} catch(error) { console.error((error as Error).message); process.exitCode=1; }
