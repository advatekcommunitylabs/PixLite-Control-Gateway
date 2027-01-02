import {mime} from '../tools/web-mime.mts';
import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { extname, resolve } from 'node:path';
import { chromium, firefox, webkit } from 'playwright';
import model from '../mock/model.ts';

const origin = installedFixtureOrigin, output = resolve('.local/cue-style-' + Date.now());
await mkdir(output);
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport: {width, height: 1000}, reducedMotion: 'reduce', serviceWorkers: 'block'});
      const page = await context.newPage(); page.setDefaultTimeout(10000);
      const errors: string[] = [], actions: string[] = [];
      page.on('pageerror', error => errors.push(error.message));
      let profile = {schemaVersion: 9, revision: 1, homePage: 0, brightness: 85, idleMinutes: 5,
        wakeEnabled: true, wakeTitle: 'Touch to wake', powerPageEnabled: true, colourPageEnabled: true,
        controllers: [{mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'PixLite Mk3', whiteOrder: 'unassigned'}],
        pages: model.defaults().pages.map(page => ({id: page.id, name: page.name, cues: page.cues.map(cue => ({
          id: cue.id, label: cue.label, visible: true, playback: null,
          icon: cue.icon, accent: cue.accent, accentMode: cue.accentMode ?? (cue.accent === '#F15A2C' ? 'theme' : 'fixed'),
        }))})),
      };
      let override: unknown, saves = 0;
      await context.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url());
        assert.equal(url.origin, origin);
        if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
        if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
        if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: override ?? profile});
        if (url.pathname === '/api/profile' && request.method() === 'PUT') {
          const expected = {...profile, schemaVersion: 11, pages: profile.pages.map((page, index) => ({...page, cues: page.cues.map((cue, slot) =>
            index === 0 && slot === 0 ? {...cue, icon: 'cog', accent: '#E8E8E8', accentMode: 'fixed' as const} : cue)}))};
          assert.deepEqual(request.postDataJSON(), expected);
          ++saves; profile = {...expected, revision: profile.revision + 1};
          return route.fulfill({json: profile});
        }
        if (url.pathname === '/api/observations') return route.fulfill({status: 503, body: 'Synthetic snapshot unavailable'});
        if (url.pathname.startsWith('/api/')) {actions.push(url.pathname); return route.abort();}
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        assert(!path.includes('..'));
        return route.fulfill({body: await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device', path)), contentType:
          mime[extname(path)] ?? 'text/plain'});
      });
      const signIn = async () => {
        await page.locator('#admin-login').fill('123456');
        await page.locator('[data-action="admin-login"]').click();
      };
      try {
        await page.goto(origin); await signIn();
        await page.locator('body[data-authorized="true"]').waitFor();
        if (!await page.locator('body[data-preview="true"]').count()) await page.locator('[data-action="toggle-preview"]').click();
        await page.locator('.preview:not([data-preview-pending])').waitFor({state: 'visible'});
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
        await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
        await page.locator('[data-action="preview-draft"]').click();
        const icon = page.locator('[data-field="cue-icon"]'), accent = page.locator('[data-field="cue-accent"]');
        for (const name of model.icons) {
          await icon.selectOption(name);
          assert.equal(await icon.inputValue(), name);
          assert.equal(saves, 0);
        }
        await icon.selectOption('cog'); await accent.selectOption('#E8E8E8');
        assert.equal(saves, 0); assert.deepEqual(actions, []);
        const tile = page.locator('[data-action="cue"][data-id="welcome"]');
        await tile.waitFor({state: 'visible'});
        assert.equal(await tile.evaluate(button => button.style.getPropertyValue('--cue-accent')), '#E8E8E8');
        assert.equal(await tile.locator('svg').evaluate(svg => svg.innerHTML), await page.evaluate(() => {
          const icons = (window as unknown as {PanelIcons: Record<string,string>}).PanelIcons;
          return new DOMParser().parseFromString(icons.cog, 'text/html').body.firstElementChild!.innerHTML;
        }));
        await page.screenshot({path: resolve(output, `${engine}-${width}.png`), fullPage: true});
        const saved = page.waitForResponse(response => response.url() === origin + '/api/profile' && response.request().method() === 'PUT');
        await page.locator('button[data-action="save"]:visible').first().click();
        assert((await saved).ok()); assert.equal(saves, 1);
        // This is a profile codec fixture; finish visible-preview polling before
        // the repeated legacy/malformed navigation cases below.
        await page.locator('header [data-action="toggle-preview"]').click();
        assert.equal(await page.locator('body').getAttribute('data-preview'),'false');
        await page.reload(); await signIn();
        await page.locator('body[data-authorized="true"]').waitFor();
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
        await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
        assert.equal(await icon.inputValue(), 'cog'); assert.equal(await accent.inputValue(), '#E8E8E8');
        for (const schemaVersion of [6, 7, 8]) {
          override = {...profile, schemaVersion, pages: profile.pages.map(page => ({...page,
            cues: page.cues.map(({icon, accent, accentMode, ...cue}) => cue)}))};
          await page.reload(); await signIn();
          await page.locator('body[data-authorized="true"]').waitFor();
          await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
          await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
          assert.equal(await icon.inputValue(), model.defaults().pages[0].cues[0].icon);
        }
        for (const malformed of [{icon: 'unknown-icon'}, {accent: '#123456\n'}, {accentMode: 'automatic'}]) {
          override = {...profile, pages: profile.pages.map((page, index) => ({...page, cues: page.cues.map((cue, slot) =>
            index === 0 && slot === 0 ? {...cue, ...malformed} : cue)}))};
          await page.reload(); await signIn();
          await page.getByText('Choose a supported cue icon and a six-digit accent colour.', {exact: true}).waitFor();
          assert.notEqual(await page.locator('body').getAttribute('data-authorized'), 'true');
        }
        override = {...profile, pages: profile.pages.map((page, index) => index === 0 ? {...page, id: page.id + '\n'} : page)};
        await page.reload(); await signIn();
        await page.getByText('The panel returned an incompatible cue page.', {exact: true}).waitFor();
        assert.notEqual(await page.locator('body').getAttribute('data-authorized'), 'true');
        assert.equal(saves, 1); assert.deepEqual(actions, []); assert.deepEqual(errors, []);
        console.log(`${engine} ${width}: cue appearance draft, preview, save, reload, three legacy schemas and malformed-profile refusals passed`);
      } catch (error) {
        await page.screenshot({path: resolve(output, `${engine}-${width}-failed.png`), fullPage: true});
        await writeFile(resolve(output, `${engine}-${width}-failed.json`), JSON.stringify({
          error: String(error), panel: await page.locator('body').innerText(), errors, actions,
        }, null, 2));
        console.error('Cue-style fixture evidence: ' + output); throw error;
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
console.log('Synthetic installed cue-style screenshots: ' + output);
