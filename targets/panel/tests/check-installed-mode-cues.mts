import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {mkdir, readFile, writeFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import model from '../mock/model.ts';
import type {PanelCuePlayback} from '../mock/types.ts';

const origin = installedFixtureOrigin, output = resolve('.local/mode-cues-' + Date.now());
await mkdir(output);
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport: {width, height: 1000}, reducedMotion: 'reduce', serviceWorkers: 'block'});
      const page = await context.newPage(); page.setDefaultTimeout(10000);
      const errors: string[] = [], actions: string[] = [];
      page.on('pageerror', error => errors.push(error.message));
      const initialBinding: PanelCuePlayback = {kind: 'file', mac: '02ABCDEF0001', file: 'Venue.scn', loop: false, colour: null};
      let profile = {schemaVersion: 11, revision: 1, homePage: 0, brightness: 85, idleMinutes: 5,
        wakeEnabled: true, wakeTitle: 'Touch to wake', powerPageEnabled: true, colourPageEnabled: true,
        controllers: [{mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'PixLite Mk3', whiteOrder: 'unassigned'}],
        pages: model.defaults().pages.map((page, i) => ({id: page.id, name: page.name, cues: page.cues.map((cue, j) => ({
          id: i === 0 && j === 0 ? 'cue-0123456789abcdef' : cue.id, label: cue.label, visible: true,
          playback: i === 0 && j === 0 ? initialBinding : null,
          icon: cue.icon, accent: cue.accent, accentMode: cue.accentMode ?? (cue.accent === '#F15A2C' ? 'theme' : 'fixed'),
        }))})),
      };
      let override: unknown, saves = 0, catalogueReads=0;
      let expected: typeof profile | undefined;
      await context.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url());
        assert.equal(url.origin, origin);
        if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
        if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
        if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: override ?? profile});
        if (url.pathname === '/api/profile' && request.method() === 'PUT') {
          assert(expected); assert.deepEqual(request.postDataJSON(), expected);
          ++saves; profile = {...expected, revision: expected.revision + 1}; expected = undefined;
          return route.fulfill({json: profile});
        }
        if (url.pathname === '/api/observations') return route.fulfill({json: {revision: profile.revision,
          controllers: profile.controllers.map(controller => ({mac: controller.mac, phase: 'online', blocked: false})), missingCueSlots: [0]}});
        if(url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
          const headers=request.headers();
          assert.equal(headers.authorization,'Basic '+btoa('admin:123456'));
          assert.equal(headers['x-advatek-profile'],'1');
          assert.equal(headers['x-advatek-controller'],profile.controllers[0].mac);
          assert.equal(headers['x-advatek-revision'],String(profile.revision));
          assert.equal(headers['x-advatek-native-playback'],undefined);
          ++catalogueReads;
          return route.fulfill({json:{apiMinor:9,catalogue:'complete',files:[],status:null,playbackEnabled:false}});
        }
        if (url.pathname.startsWith('/api/')) {actions.push(url.pathname); return route.abort();}
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        assert(!path.includes('..'));
        return route.fulfill({body: await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device', path)), contentType:
          ({'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'} as Record<string,string>)[extname(path)] ?? 'text/plain'});
      });
      const signIn = async () => {
        await page.locator('#admin-login').fill('123456');
        await page.locator('[data-action="admin-login"]').click();
        await page.locator('body[data-authorized="true"]').waitFor();
        const toggle = page.locator('[data-action="toggle-preview"]');
        if (await toggle.getAttribute('aria-expanded') !== 'true') await toggle.click();
        await page.locator('.preview:not([data-preview-pending])').waitFor({state: 'visible'});
        await page.getByRole('button', {name: 'Panel pages', exact: true}).click();
        await page.locator('[data-action="select-cue"][data-id="cue-0123456789abcdef"]').click();
      };
      const withBinding = (binding: PanelCuePlayback): typeof profile => ({...profile,
        pages: profile.pages.map((page, i) => ({...page, cues: page.cues.map((cue, j) =>
          i === 0 && j === 0 ? {...cue, playback: binding} : cue)}))});
      try {
        await page.goto(origin); await signIn();
        await page.locator('[data-field="profile-playback-controller"]').selectOption(profile.controllers[0].mac);
        for (const kind of ['live', 'blank'] as const) {
          await page.locator('[data-field="profile-playback-kind"]').selectOption(kind);
          assert.equal(await page.locator('[data-field="profile-playback-file"]').count(), 0);
          assert.equal(await page.locator('[data-field="profile-playback-repeat"]').count(), 0);
          assert.equal(saves, kind === 'live' ? 0 : 1); assert.deepEqual(actions, []);
          expected = withBinding({kind, mac: profile.controllers[0].mac, file: '', loop: false, colour: null});
          const response = page.waitForResponse(response => response.url() === origin + '/api/profile' && response.request().method() === 'PUT');
          await page.locator('button[data-action="save"]:visible').first().click();
          assert((await response).ok()); assert.equal(saves, kind === 'live' ? 1 : 2);
          await page.reload(); await signIn();
          assert.equal(await page.locator('[data-field="profile-playback-kind"]').inputValue(), kind);
          await page.locator('[data-action="cue"][data-id="cue-0123456789abcdef"]').waitFor({state: 'visible'});
          assert.equal(await page.locator('[data-action="cue"][data-id="cue-0123456789abcdef"]').count(), 1);
          assert.equal(await page.locator('[data-action="cue"][data-id="cue-0123456789abcdef"]').isDisabled(), true);
        }
        await page.screenshot({path: resolve(output, `${engine}-${width}.png`), fullPage: true});
        await page.locator('[data-field="profile-playback-kind"]').selectOption('file');
        assert.equal(await page.locator('[data-field="profile-playback-file"]').inputValue(), '');
        assert.equal(saves, 2); assert.deepEqual(actions, []);
        await page.reload(); await signIn();
        assert.equal(await page.locator('[data-field="profile-playback-kind"]').inputValue(), 'blank');
        for (const malformed of [{kind: 'live', file: 'Wrong.scn', loop: false}, {kind: 'blank', file: '', loop: true},
          {kind: 'live\n', file: '', loop: false}, {kind: 'unknown', file: '', loop: false}, {file: '', loop: false}]) {
          override = {...profile, pages: profile.pages.map((page, i) => ({...page,
            cues: page.cues.map((cue, j) => i === 0 && j === 0 ? {...cue,
              playback: {mac: profile.controllers[0].mac, ...malformed}} : cue)}))};
          await page.reload();
          await page.locator('#admin-login').fill('123456');
          await page.locator('[data-action="admin-login"]').click();
          await page.getByText('Choose a saved controller and a valid cue action.', {exact: true}).waitFor();
          assert.notEqual(await page.locator('body').getAttribute('data-authorized'), 'true');
        }
        assert.equal(saves, 2); assert.deepEqual(actions, []); assert.deepEqual(errors, []);
        assert(catalogueReads>=1&&catalogueReads<=3);
        console.log(`${engine} ${width}: saved Live/Blank drafts, exact saves, reload, preview isolation and malformed action refusals passed`);
      } catch (error) {
        await page.screenshot({path: resolve(output, `${engine}-${width}-failed.png`), fullPage: true});
        await writeFile(resolve(output, `${engine}-${width}-failed.json`), JSON.stringify({error: String(error), errors, actions,
          panel: await page.locator('body').innerText()}, null, 2));
        console.error('Mode-cue fixture evidence: ' + output); throw error;
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
console.log('Synthetic installed mode-cue screenshots: ' + output);
