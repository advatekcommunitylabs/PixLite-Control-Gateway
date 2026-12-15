import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import model from '../mock/model.ts';
import type {PanelConnection} from '../panel-web/observations.ts';

for (const engine of [chromium, firefox, webkit]) {
  const browser = await engine.launch();
  try {
    const context = await browser.newContext({viewport: {width: 1440, height: 1000},
      serviceWorkers: 'block', reducedMotion: 'reduce'});
    // This fixture starts hidden to exercise polling admission and cancellation.
    await context.addInitScript(()=>sessionStorage.setItem('advatek-panel-preview','false'));
    const origin = installedFixtureOrigin;
    const controllers = [{mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'PixLite A4-S Mk3'},
      {mac: '02ABCDEF0002', ip: '192.0.2.45', model: 'PixLite E16-S Mk3'}];
    const profile = {schemaVersion: 7, revision: 4, homePage: 0, brightness: 85, powerPageEnabled: true,
      idleMinutes: 5, wakeEnabled: true, wakeTitle: 'Touch to wake', controllers,
      pages: model.defaults().pages.map(page => ({id: page.id, name: page.name,
        cues: page.cues.map(cue => ({id: cue.id, label: cue.label, visible: true,
          playback: cue.id === 'welcome' ? {mac: controllers[0].mac, file: 'Rainbow.scn', loop: false} : null}))}))};
    const pageIndex = profile.pages.findIndex(page => page.cues.some(cue => cue.id === 'welcome'));
    const cueIndex = profile.pages[pageIndex].cues.findIndex(cue => cue.id === 'welcome');
    const originalProfile = JSON.stringify(profile);
    let playing = false;
    let phase: PanelConnection = 'online', missing = false, unavailable = false, malformed = false, demo = false;
    const demoChanges: boolean[] = [];
    let holdNext = false;
    let releaseHeld: (() => void) | undefined;
    let heldArrived = () => {};
    let observations = 0;
    const requests: [string, string][] = [], errors: string[] = [];
    await context.route('**/*', async route => {
      const request = route.request(), url = new URL(request.url());
      if (url.origin !== origin) { errors.push('External request'); return route.abort(); }
      if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
      if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
      if (url.pathname.startsWith('/api/')) {
        requests.push([request.method(), url.pathname]);
        const headers = await request.allHeaders();
        assert.equal(headers.authorization, 'Basic ' + Buffer.from('admin:314159').toString('base64'));
        if (url.pathname === '/api/demo') {
          assert.equal(request.method(), 'PUT');
          assert.equal(headers['x-advatek-profile'], '1');
          assert.equal(headers['content-type'], 'application/json');
          const value: unknown = request.postDataJSON();
          assert.equal(typeof value, 'boolean');
          demo = value === true;
          demoChanges.push(demo);
          return route.fulfill({body:String(demo),contentType:'text/plain'});
        }
        assert.equal(request.method(), 'GET');
        assert.equal(request.postData(), null);
        if (url.pathname === '/api/profile') return route.fulfill({json: profile});
        assert.equal(url.pathname, '/api/observations');
        assert.equal(headers['x-advatek-profile'], '1');
        observations++;
        const json = {revision: malformed ? profile.revision + 1 : profile.revision, demo,
          controllers: controllers.map((controller, index) => ({mac: controller.mac,
            phase: index ? 'online' : phase, blocked: !index && phase !== 'online' && phase !== 'unverified'})),
          playing: playing ? [pageIndex * 6 + cueIndex] : undefined,
          missingCueSlots: missing ? [pageIndex * 6 + cueIndex] : []};
        if (holdNext) {
          holdNext = false;
          await new Promise<void>(resolve => {releaseHeld = resolve; heldArrived();});
          // The preview deliberately aborts this request while its old response is held.
          return route.fulfill({json}).catch(() => {});
        }
        return unavailable ? route.fulfill({status: 503}) : route.fulfill({json});
      }
      const file = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
      if (file !== 'index.html' && !/^assets\/[a-zA-Z0-9_.-]+$/.test(file)) return route.abort();
      const body = await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR ?? 'dist/device',file));
      const contentType = file.endsWith('.js') ? 'text/javascript' : file.endsWith('.css') ? 'text/css' :
        file.endsWith('.webp') ? 'image/webp' : 'text/html';
      return route.fulfill({body, contentType});
    });
    const page = await context.newPage();
    page.setDefaultTimeout(10_000);
    page.on('pageerror', error => errors.push(error.message));
    await page.clock.install();
    await page.goto(origin);
    await page.locator('#admin-login').fill('314159');
    await page.locator('[data-action="admin-login"]').click();
    await page.locator('body[data-authorized="true"]').waitFor();
    assert.equal(observations, 0);
    const toggle = page.locator('[data-action="toggle-preview"]');
    await toggle.click();
    await page.locator('.preview:not([data-preview-pending])').waitFor({state: 'visible'});
    const screen = page.getByLabel('480 by 480 touchscreen preview');
    await screen.locator(`[data-action="panel-page"][data-id="${profile.pages[pageIndex].id}"]`).click();
    const tile = screen.locator('[data-action="cue"][data-id="welcome"]');
    const caption = tile.locator('small');
    await caption.getByText(controllers[0].model, {exact: true}).waitFor();
    assert.equal(await tile.isDisabled(), true);
    assert.equal(await tile.evaluate(el=>el.classList.contains('active')), false);
    playing = true;
    await page.clock.runFor(2600);
    await screen.locator('[data-id="welcome"].active').waitFor();
    assert.equal(await tile.isDisabled(), true);
    playing = false;
    for (const [next, label] of [['reconnecting', 'Reconnecting'], ['offline', 'Offline'], ['access', 'Credentials needed']] as const) {
      phase = next;
      await page.clock.runFor(2600);
      await caption.getByText(label, {exact: true}).waitFor();
      assert.equal(await tile.evaluate(el=>el.classList.contains('active')), false);
    }
    phase = 'offline';
    await page.clock.runFor(2600);
    await caption.getByText('Offline', {exact: true}).waitFor();
    await page.getByRole('button', {name:'Start cue demo'}).click();
    await page.getByRole('button', {name:'End cue demo'}).waitFor();
    await tile.click();
    await screen.getByText('Demo', {exact: true}).waitFor();
    await caption.getByText('Offline', {exact: true}).waitFor();
    assert.deepEqual(demoChanges, [true]);
    await page.getByRole('button', {name:'End cue demo'}).click();
    await page.getByRole('button', {name:'Start cue demo'}).waitFor();
    assert(await tile.isDisabled());
    assert.deepEqual(demoChanges, [true, false]);
    phase = 'online'; missing = true;
    await page.clock.runFor(2600);
    await tile.waitFor({state: 'detached'});
    unavailable = true;
    const failed = page.waitForResponse(response => response.url().endsWith('/api/observations') && response.status() === 503);
    await page.clock.runFor(2600);
    await failed;
    assert.equal(await tile.count(), 0);
    unavailable = false; malformed = true;
    await page.clock.runFor(2600);
    assert.equal(await tile.count(), 0);
    malformed = missing = false;
    await page.clock.runFor(2600);
    await tile.waitFor();
    assert.equal(JSON.stringify(profile), originalProfile);
    await screen.getByRole('button', {name: 'Devices', exact: true}).click();
    const first = screen.locator(`[data-action="preview-device-browse"][data-id="${controllers[0].mac}"] small`);
    await first.getByText('Online', {exact: true}).waitFor();
    phase = 'offline';
    await page.clock.runFor(2600);
    await first.getByText('Offline', {exact: true}).waitFor();
    const second = screen.locator(`[data-action="preview-device-browse"][data-id="${controllers[1].mac}"] small`);
    assert.equal(await second.textContent(), 'Online');
    assert(!await screen.innerText().then(text=>controllers.some(controller=>text.includes(controller.ip))),'Operator device lists omit addresses');

    holdNext = true;
    const held = new Promise<void>(resolve => {heldArrived = resolve;});
    await page.clock.runFor(2600);
    await held;
    await toggle.click();
    const hiddenCount = observations;
    releaseHeld!();
    await page.clock.runFor(5000);
    assert.equal(observations, hiddenCount);
    phase = 'online';
    await toggle.click();
    await first.getByText('Online', {exact: true}).waitFor();
    await page.clock.runFor(2600);
    assert.equal(await first.textContent(), 'Online');
    unavailable = true;
    await page.clock.runFor(2600);
    await first.getByText('Unverified', {exact: true}).waitFor();
    assert.ok(observations > hiddenCount);
    assert.ok(requests.every(([method, path]) => method === 'PUT' && path === '/api/demo' ||
      method === 'GET' && ['/api/profile', '/api/observations'].includes(path)));
    assert.deepEqual(errors, []);
    console.log(`${engine.name()}: shared cue and Devices states, retained missing media, stale response rejection and hidden-preview cancellation passed without output.`);
  } finally {
    await browser.close();
  }
}
