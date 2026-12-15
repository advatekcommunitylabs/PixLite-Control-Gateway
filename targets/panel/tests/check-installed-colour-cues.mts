import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {mkdir, readFile, writeFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import model from '../mock/model.ts';
import type {PanelCuePlayback} from '../mock/types.ts';

const origin = installedFixtureOrigin, output = resolve('.local/colour-cues-' + Date.now());
await mkdir(output);
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport: {width, height: 1000}, reducedMotion: 'reduce', serviceWorkers: 'block'});
      const page = await context.newPage(); page.setDefaultTimeout(10000);
      const errors: string[] = [], actions: string[] = [];
      page.on('pageerror', error => errors.push(error.message));
      const initialBinding: PanelCuePlayback = {kind: 'live', mac: '02ABCDEF0001', file: '', loop: false, colour: null};
      const precision=process.env.ADVATEK_COLOUR_PRECISION==='16';
      let profile = {...(precision?{schemaVersion:17,colourPresets:['#FF0000','#00FF00','#0000FF'],language:'en-US',interfaceAccent:'#F15A2C',groups:[]}:{schemaVersion:11}), revision: 1, homePage: 0, brightness: 85, idleMinutes: 5,
        wakeEnabled: true, wakeTitle: 'Touch to wake', powerPageEnabled: true, colourPageEnabled: false,
        controllers: [{mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'PixLite Mk3', whiteOrder: 'cool-warm'}],
        pages: model.defaults().pages.map((page, i) => ({id: page.id, name: page.name, cues: page.cues.map((cue, j) => ({
          id: i === 0 && j === 0 ? 'cue-0123456789abcdef' : cue.id, label: cue.label, visible: true,
          playback: i === 0 && j === 0 ? initialBinding : null,...(precision&&{groupPlayback:null}),
          icon: cue.icon, accent: cue.accent, accentMode: cue.accentMode ?? (cue.accent === '#F15A2C' ? 'theme' : 'fixed'),
        }))})),
      };
      let saves = 0, reads = 0, channels: 3 | 4 | 5 = 5;
      let expected: typeof profile | undefined;
      await context.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url());
        assert.equal(url.origin, origin);
        if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
        if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
        if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: profile});
        if (url.pathname === '/api/profile' && request.method() === 'PUT') {
          assert(expected); assert.deepEqual(request.postDataJSON(), expected);
          ++saves; profile = {...expected, revision: expected.revision + 1}; expected = undefined;
          return route.fulfill({json: profile});
        }
        if (url.pathname === '/api/controllers/verify' && request.headers()['x-advatek-colour-layout'] === '1') {
          assert.equal(request.headers()['x-advatek-revision'], String(profile.revision));
          assert.equal(request.headers()['x-advatek-controller'], profile.controllers[0].mac);
          ++reads; return route.fulfill({json: {pixelType: 'WS2811', channels, playbackEnabled: false}});
        }
        if (url.pathname === '/api/controllers/verify' && request.method() === 'POST') {
          assert.equal(request.headers()['x-advatek-revision'], String(profile.revision));
          assert.equal(request.headers()['x-advatek-controller'], profile.controllers[0].mac);
          return route.fulfill({json: {apiMinor: 9, catalogue: 'complete', files: [], status: null, playbackEnabled: false}});
        }
        if (url.pathname === '/api/observations') return route.fulfill({status: 503, body: 'Synthetic snapshot unavailable'});
        if (url.pathname.startsWith('/api/')) {actions.push(url.pathname); return route.abort();}
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        assert(!path.includes('..'));
        return route.fulfill({body: await readFile(resolve(process.env.ADVATEK_PANEL_ASSET_DIR ?? 'dist/device', path)), contentType:
          ({'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'} as Record<string,string>)[extname(path)] ?? 'text/plain'});
      });
      const signIn = async () => {
        await page.locator('#admin-login:not([disabled])').fill('123456');
        await page.locator('[data-action="admin-login"]').click();
        await page.locator('body[data-authorized="true"]').waitFor();
        await page.getByRole('button', {name: 'Panel pages', exact: true}).click();
        await page.locator('[data-action="select-cue"][data-id="cue-0123456789abcdef"]').click();
      };
      const picker = page.locator('[data-installed-cue-colour="web"]');
      const read = async () => {
        await picker.getByRole('button', {name: 'Read pixel layout', exact: true}).click();
        const dialog = page.locator('[data-installed-cue-colour-dialog]');
        await dialog.locator('[data-colour-password]').fill('fixture-operator');
        await Promise.all([page.waitForResponse(response => response.url().endsWith('/api/controllers/verify') && response.request().headers()['x-advatek-colour-layout'] === '1'),
          dialog.getByRole('button', {name: 'Read controller', exact: true}).click()]);
        await picker.getByText('Preview only. Use colour, then save the cue.', {exact: false}).waitFor();
      };
      try {
        await page.goto(origin); await signIn();
        await page.locator('[data-field="profile-playback-kind"]').selectOption('colour');
        assert.equal(await picker.getByRole('button', {name: 'Use colour', exact: true}).isDisabled(), true);
        await read();
        assert.equal(await picker.locator('[data-installed-channel]').count(), 5);
        assert.equal(await picker.getByRole('button', {name: 'Return to Live', exact: true}).count(), 0);
        const use = picker.getByRole('button', {name: 'Use colour', exact: true});
        await use.evaluate(button => button.setAttribute('data-installed-cue-colour-action', 'live'));
        await use.click();
        assert.equal(await page.locator('dialog[open]').count(), 0); assert.deepEqual(actions, []);
        await use.evaluate(button => button.setAttribute('data-installed-cue-colour-action', 'colour'));
        await picker.locator('[data-installed-cue-colour-hex]').fill('#010203');
        for (const [index, value] of [[3, 51], [4, 62]]) await picker.locator(`[data-installed-channel="${index}"]`).evaluate((input, value) => {
          (input as HTMLInputElement).value = String(value); input.dispatchEvent(new Event('input', {bubbles: true}));
        }, value);
        const exact=precision?[65535,12345,1,50123,65432]:[1,2,3,51,62];
        if(precision){
          await picker.locator('[data-installed-resolution]').selectOption('16Bit');
          for(const [index,value]of exact.entries())await picker.locator('[data-installed-value="'+index+'"]').fill(String(value));
          await picker.locator('[data-installed-rgb-level]').fill('32768');
        }
        await picker.getByRole('button', {name: 'Use colour', exact: true}).click();
        assert.equal(saves, 0); assert.deepEqual(actions, []);
        const binding: PanelCuePlayback = {kind: 'colour', mac: profile.controllers[0].mac, file: '', loop: false,
          colour: {pixelType: 'WS2811', channels: 5, whiteMode: 'warm-cool', values: exact,...(precision&&{colorRes:'16Bit' as const,rgbLevel:32768})}};
        expected = {...profile, pages: profile.pages.map((page, i) => ({...page,
          cues: page.cues.map((cue, j) => i === 0 && j === 0 ? {...cue, playback: binding} : cue)}))};
        const saved = page.waitForResponse(response => response.url() === origin + '/api/profile' && response.request().method() === 'PUT');
        await page.locator('button[data-action="save"]:visible').first().click();
        assert((await saved).ok()); assert.equal(saves, 1);
        // Allow the refreshed catalogue to settle before navigating away.
        await page.waitForLoadState('networkidle');
        await page.reload(); await signIn();
        await read();
        for (const [index, value] of exact.entries()) assert.equal(await picker.locator(`[data-installed-channel="${index}"]`).inputValue(), String(value));
        if(precision){assert.equal(await picker.locator('[data-installed-resolution]').inputValue(),'16Bit');assert.equal(await picker.locator('[data-installed-rgb-level]').inputValue(),'32768');}
        await page.screenshot({path: resolve(output, `${engine}-${width}.png`), fullPage: true});
        // A different cue cannot consume the preceding cue's layout or selections.
        const other = profile.pages[0].cues[1];
        await page.locator(`[data-action="select-cue"][data-id="${other.id}"]`).click();
        await page.locator('[data-field="profile-playback-controller"]').selectOption(profile.controllers[0].mac);
        await page.locator('[data-field="profile-playback-kind"]').selectOption('colour');
        assert.equal(await picker.getByRole('button', {name: 'Use colour', exact: true}).isDisabled(), true);
        channels = 3; await read();
        assert.equal(await picker.locator('[data-installed-channel]').count(), 3);
        await picker.getByRole('button', {name: 'Use colour', exact: true}).click();
        await page.reload(); await signIn();
        assert.equal(saves, 1); assert.equal(reads, 3); assert.deepEqual(actions, []); assert.deepEqual(errors, []);
        console.log(`${engine} ${width}: installed Colour cue selection, exact semantic values, save/reload and cue isolation passed without output`);
      } catch (error) {
        await writeFile(resolve(output, `${engine}-${width}-failed.json`), JSON.stringify({error: String(error), errors, actions,
          panel: await page.locator('body').innerText({timeout: 1000}).catch(() => 'Page unavailable')}, null, 2));
        try { await page.screenshot({path: resolve(output, `${engine}-${width}-failed.png`), fullPage: true}); }
        catch (captureError) { console.error('Diagnostic screenshot failed: '+String(captureError)); }
        console.error('Colour cue evidence: ' + output); throw error;
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
console.log('Synthetic installed Colour cue screenshots: ' + output);
