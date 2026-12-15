import assert from 'node:assert/strict';
import {mkdir, readFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import {installedFixtureOrigin as origin} from './installed-fixture-origin.ts';

const assets = resolve(process.env.ADVATEK_UI_ASSET_DIR ?? 'dist/device');
const output = resolve(process.env.ADVATEK_SCREENSAVER_ARTIFACT_DIR ?? '.local/screensaver-browser-' + Date.now());
const artwork = await readFile('firmware/yc-sm43p/main/labs_screensaver.webp');
const nativeArtwork = await readFile('firmware/yc-sm43p/main/labs_screensaver.rgb565');
await mkdir(output, {recursive:true});
const token = 'Basic ' + Buffer.from('admin:02ABCDEF1234').toString('base64');
const profile = {schemaVersion:15, revision:1, language:'en-US', interfaceAccent:'#F15A2C', homePage:0, brightness:85,
  idleMinutes:5, wakeEnabled:true, wakeTitle:'Touch to wake', powerPageEnabled:true, colourPageEnabled:true,
  controllers:[], groups:[], pages:[{id:'main', name:'Main cues', cues:[]}]};

for (const [name, engine] of Object.entries({chromium, firefox, webkit})) {
  const browser = await engine.launch();
  try {
    const page = await browser.newPage({viewport:{width:1440,height:1100}, serviceWorkers:'block'});
    const errors: string[] = [], unexpected: string[] = [];
    let mode = 0, revision = 0, stored: Buffer | null = null, writes = 0, rejectSave = false;
    page.on('pageerror', error => errors.push(error.message));
    await page.route('**/*', async route => {
      const request = route.request(), url = new URL(request.url());
      if (url.origin !== origin) {unexpected.push(url.origin); return route.abort();}
      if (url.pathname === '/api/screensaver/default') return route.fulfill({body:artwork, contentType:'image/webp'});
      if (url.pathname === '/api/screensaver') {
        assert.equal(request.headers().authorization, token);
        if (request.method() === 'PUT') {
          const data = request.postDataBuffer();
          assert(data);
          assert.equal(data[0], 83);
          assert.equal(data[1], 1);
          assert.equal(request.headers()['x-advatek-profile'], '1');
          if (rejectSave) return route.fulfill({status:409});
          assert.equal(data.readUInt32LE(4), revision);
          mode = data[2];
          if (data[3] === 1) {
            stored = data.subarray(8);
            assert.equal(stored.length, 480 * 480 * 2);
          } else {
            assert.equal(data.length, 8);
            if (data[3] === 2) stored = null;
          }
          revision++;
          writes++;
        }
        const header = Buffer.from([83, 1, mode, stored ? 1 : 0, 0, 0, 0, 0]);
        header.writeUInt32LE(revision, 4);
        return route.fulfill({body:stored ? Buffer.concat([header,stored]) : header, contentType:'application/octet-stream'});
      }
      if (url.pathname === '/api/profile') {
        assert.equal(request.method(), 'GET');
        assert.equal(request.headers().authorization, token);
        return route.fulfill({json:profile, headers:{'X-Advatek-Screensaver':'1'}});
      }
      if (url.pathname === '/api/interface-accent') return route.fulfill({body:profile.interfaceAccent});
      if (url.pathname === '/api/web-logo') return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)])});
      if (url.pathname === '/api/observations') return route.fulfill({json:{revision:1, missingCueSlots:[], controllers:[]}});
      if (url.pathname.startsWith('/api/')) {unexpected.push(url.pathname); return route.abort();}
      const file = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
      const types: Record<string,string> = {'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'};
      return route.fulfill({body:await readFile(resolve(assets,file)), contentType:types[extname(file)] ?? 'text/plain'});
    });
    await page.goto(origin);
    await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');
    await page.locator('[data-action="admin-login"]').click();
    await page.locator('[data-action="section"][data-id="display"]').click();
    const select = page.locator('[data-screensaver-mode]'), sample = page.locator('[data-screensaver-preview]');
    const save = page.locator('[data-action="screensaver-save"]');
    const commit = async () => {await save.click(); await page.locator('[data-screensaver-mode]').waitFor(); await save.locator('xpath=self::*[@disabled]').waitFor();};
    await select.waitFor();
    assert.equal(await select.inputValue(), '0');
    const actualPixels = await sample.locator('img').evaluate(async (element: HTMLImageElement) => {
      await element.decode();
      const canvas = document.createElement('canvas');
      canvas.width = canvas.height = 480;
      const context = canvas.getContext('2d')!;
      context.drawImage(element, 0, 0);
      const rgba = context.getImageData(0, 0, 480, 480).data;
      let binary = '';
      for (let at = 0; at < rgba.length; at += 4) {
        const pixel = (rgba[at] >> 3) << 11 | (rgba[at+1] >> 2) << 5 | rgba[at+2] >> 3;
        binary += String.fromCharCode(pixel & 255, pixel >> 8);
      }
      return btoa(binary);
    });
    assert(Buffer.from(actualPixels,'base64').equals(nativeArtwork), 'Browser artwork must match the native RGB565 frame');
    await sample.screenshot({path:resolve(output,name+'-labs.png')});
    await select.selectOption('1');
    assert.equal(await sample.locator('img').count(), 0);
    await commit();
    assert.equal(mode, 1);

    const picker = page.locator('#screensaver-file');
    await picker.setInputFiles({name:'oversize.webp', mimeType:'image/webp', buffer:Buffer.alloc(256 * 1024 + 1)});
    await page.getByRole('alert').filter({hasText:'Use a static PNG'}).waitFor();
    await picker.setInputFiles({name:'sample.webp', mimeType:'image/webp', buffer:artwork});
    await page.waitForFunction(() => (document.querySelector('[data-screensaver-mode]') as HTMLSelectElement)?.value === '2');
    await commit();
    assert.equal(mode, 2);
    assert(Buffer.from(stored ?? []).equals(nativeArtwork));

    await select.selectOption('0');
    await commit();
    assert.equal(mode, 0);
    assert(stored, 'Changing the mode must keep the custom image');
    await select.selectOption('2');
    await commit();
    await page.locator('[data-action="screensaver-remove"]').click();
    await commit();
    assert.equal(mode, 1);
    assert.equal(stored, null);

    rejectSave = true;
    await select.selectOption('0');
    await save.click();
    await page.getByRole('alert').filter({hasText:'Settings unconfirmed'}).waitFor();
    await page.locator('[data-action="screensaver-reload"]').click();
    await select.waitFor();
    assert.equal(await select.inputValue(),'1');
    assert.equal(writes,5);
    assert.deepEqual(errors,[]);
    assert.deepEqual(unexpected,[]);
    console.log(name + ': Labs frame, Blank, custom upload, removal and stale-save recovery passed.');
  } finally {await browser.close();}
}
