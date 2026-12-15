import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { extname, resolve } from 'node:path';
import { chromium, firefox, webkit } from 'playwright';
import model from '../mock/model.ts';

const origin = installedFixtureOrigin;
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  if (process.env.ADVATEK_INTENSITY_ENGINE && process.env.ADVATEK_INTENSITY_ENGINE !== engine) continue;
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport: {width, height: 1000}, reducedMotion: 'reduce', serviceWorkers: 'block'});
      const page = await context.newPage(); page.setDefaultTimeout(10000); await page.clock.install();
      const errors: string[] = [], writes: Record<string, unknown>[] = [];
      page.on('pageerror', error => errors.push(error.message));
      const controller = {mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'Long-controller-label-'.repeat(3).slice(0,63), whiteOrder: 'unassigned'};
      const profile = {schemaVersion: 8, revision: 8, homePage: 0, brightness: 85, powerPageEnabled: true, colourPageEnabled: true,
        idleMinutes: 0, wakeEnabled: true, wakeTitle: 'Touch to wake', controllers: [controller],
        pages: model.defaults().pages.map(page => ({id: page.id, name: page.name,
          cues: page.cues.map(cue => ({id: cue.id, label: cue.label, visible: true, playback: null}))}))};
      let reads = 0, outcome = 'verified', malformed = false, playback = true, holdWrite: Promise<void> | null = null;
      let writeObserved: (() => void) | undefined;
      await context.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url()), headers = request.headers();
        if (url.origin !== origin) {errors.push('External request'); return route.abort();}
        if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
        if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
        if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: profile});
        if (url.pathname === '/api/observations') return route.fulfill({json: {revision: 8,
          controllers: [{mac: controller.mac, phase: 'unverified', blocked: false}], missingCueSlots: []}});
        if (url.pathname === '/api/controllers/verify' && headers['x-advatek-intensity'] === '1') {
          assert.equal(headers['x-advatek-controller'], controller.mac); assert.equal(headers['x-advatek-revision'], '8');
          assert.equal(headers['x-advatek-native-playback'], undefined); assert.equal(headers['x-advatek-colour-layout'], undefined);
          assert.equal(request.postData(), 'fixture-operator'); ++reads;
          return route.fulfill({json: {playbackEnabled: playback, intensity: [
            {output: 0, highPriority: true, liveFactor: 160, programmedFactor: 96},
            {output: 3, highPriority: false, liveFactor: 0, programmedFactor: malformed ? 256 : 32},
          ]}});
        }
        if (url.pathname === '/api/controllers/play') {
          assert.equal(headers['x-advatek-revision'], '8'); writes.push(request.postDataJSON() as Record<string, unknown>);
          writeObserved?.(); writeObserved = undefined;
          if (holdWrite) await holdWrite;
          return route.fulfill({json: {outcome}});
        }
        if (url.pathname.startsWith('/api/')) {errors.push('Unexpected API: ' + url.pathname); return route.abort();}
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        if (path.includes('..')) return route.abort();
        return route.fulfill({body: await readFile(resolve(process.env.ADVATEK_PANEL_ASSET_DIR ?? 'dist/device', path)),
          contentType: ({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(path)] ?? 'text/plain'});
      });
      try {
        await page.goto(origin); await page.locator('#admin-login:not([disabled])').fill('123456');
        await page.locator('[data-action="admin-login"]').click(); await page.locator('body[data-authorized="true"]').waitFor();
        await page.getByRole('button', {name: 'Output controls', exact: true}).first().click();
        const web = page.locator('[data-installed-intensity="web"]'), panel = page.locator('[data-installed-intensity="panel"]');
        const dialog = page.locator('[data-installed-intensity-dialog]');
        const confirm = async () => {await dialog.locator('[data-colour-password]').fill('fixture-operator'); await dialog.locator('[data-colour-dialog="confirm"]').click();};
        const read = async (view = web) => {await view.getByRole('button', {name: view === panel ? 'Refresh' : 'Read intensity', exact: true}).click(); await confirm();};
        assert.equal(reads, 0); assert.equal(writes.length, 0);
        assert.equal(await web.getByRole('slider').isDisabled(), true);
        const readControl = await web.getByRole('button', {name:'Read intensity',exact:true}).elementHandle();
        assert(readControl);
        for (let i=0;i<2;i++) await page.locator('[data-action="toggle-preview"]').first().evaluate(button=>(button as HTMLButtonElement).click());
        assert(await readControl.evaluate(button=>button.isConnected), 'Unchanged web controls survive preview refresh without losing a click');
        await read(); await web.getByText(/High programmed priority/).waitFor();
        const applyButton=web.getByRole('button',{name:'Apply intensity',exact:true});
        await applyButton.evaluate(button=>{button.setAttribute('data-installed-intensity-action','colour');button.click();});assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,0);
        await applyButton.evaluate(button=>button.setAttribute('data-installed-intensity-action','intensity-set'));
        if (!await page.locator('body[data-preview="true"]').count()) await page.locator('[data-action="toggle-preview"]').first().click();
        await page.locator('.preview:not([data-preview-pending])').waitFor({state:'visible'});
        await applyButton.click();await dialog.getByRole('heading',{name:'Confirm intensity'}).waitFor();
        await page.locator('[data-action="preview-draft"]').evaluate(button=>(button as HTMLButtonElement).click());
        assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,0);assert.equal(reads,1);
        assert.equal(await web.getByRole('button',{name:'Apply intensity'}).isDisabled(),true);
        assert.equal(await web.getByRole('button',{name:'Read intensity'}).isDisabled(),true);
        await page.locator('[data-action="preview-saved"]').click();
        await page.locator('[data-action="toggle-preview"]').first().click();
        assert.deepEqual(await web.getByLabel('Intensity output').locator('option').allTextContents(), ['Pixels', 'Aux 3']);
        assert.equal(await web.getByRole('slider').inputValue(), '38');
        await web.getByRole('slider').fill('37');
        assert.equal(reads, 1); assert.equal(writes.length, 0);
        await web.getByRole('button', {name: 'Apply intensity', exact: true}).click();
        await dialog.getByText(/Set programmed intensity to 37% at high priority/).waitFor();
        await web.getByRole('slider').evaluate(input => {(input as HTMLInputElement).value='90';input.dispatchEvent(new Event('input',{bubbles:true}));});
        await confirm(); await web.getByText('Controller readback confirmed intensity.').waitFor();
        assert.deepEqual(writes[0], {action: 'intensity-set', output: 0, percent: 37, password: 'fixture-operator'});
        assert.equal(await web.getByRole('button', {name: 'Apply intensity'}).isDisabled(), true);
        await read(); await web.getByLabel('Intensity output').selectOption('3');
        assert.equal(await web.getByRole('slider').inputValue(), '13'); await web.getByText(/Live 0\/255/).waitFor();
        await web.getByRole('button', {name: 'Release override', exact: true}).click();
        await dialog.getByText(/Aux 3/).waitFor(); await confirm();
        await web.getByText('Controller readback confirmed intensity.').waitFor();
        assert.deepEqual(writes[1], {action:'intensity-release',output:3,password:'fixture-operator'});
        if (!await page.locator('body[data-preview="true"]').count()) await page.locator('[data-action="toggle-preview"]').first().click();
        await page.locator('.preview:not([data-preview-pending])').waitFor({state:'visible'});
        const screen = page.getByLabel('480 by 480 touchscreen preview');
        const beforeOpening = reads;
        await screen.getByRole('button', {name:'Controls',exact:true}).click();
        await screen.getByRole('button', {name:'Output controls',exact:true}).click();
        await screen.getByRole('button', {name:'Intensity',exact:true}).click();
        assert.equal(reads,beforeOpening); assert.equal(writes.length,2);
        await read(panel); await panel.getByText(/Low programmed priority/).waitFor();
        const screenBox=await screen.boundingBox();assert(screenBox);
        for(const control of await panel.locator('button,input,select').all()) {
          const box=await control.boundingBox();assert(box);
          assert(box.y>=screenBox.y&&box.y+box.height<=screenBox.y+screenBox.height+1);
          assert(box.x>=screenBox.x&&box.x+box.width<=screenBox.x+screenBox.width+1);
        }
        const level=await panel.getByRole('slider').boundingBox(),apply=await panel.getByRole('button',{name:'Apply intensity'}).boundingBox();assert(level&&apply);
        const release=await panel.getByRole('button',{name:'Release override',exact:true}).boundingBox();
        assert(release && apply.x > release.x, 'The primary Apply action belongs on the right');
        assert(level.height>=screenBox.width/480*47);
        await page.mouse.move(level.x+level.width/2,level.y+level.height/2);await page.mouse.down();
        await page.mouse.move(apply.x+apply.width/2,apply.y+apply.height/2,{steps:6});await page.mouse.up();
        assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,2);
        await panel.getByRole('button',{name:'Apply intensity'}).dispatchEvent('click');
        await page.locator('[data-action="toggle-preview"]').first().evaluate(button=>(button as HTMLButtonElement).click());
        assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,2);
        outcome='unknown';await read();await web.getByRole('button',{name:'Apply intensity'}).click();await confirm();
        await web.getByText('Outcome unknown. Check the controller.').waitFor();assert.equal(writes.length,3);
        assert.equal(await web.getByRole('button',{name:'Apply intensity'}).isDisabled(),true);
          malformed=true;await read();await web.getByText('Controller response invalid. Verify it in PixLites.').waitFor();
        assert.equal(await web.getByRole('slider').isDisabled(),true);
        malformed=false;playback=false;await read();await web.getByText('Live playback is disabled on this build.').waitFor();
        assert.equal(await web.getByRole('button',{name:'Apply intensity'}).isDisabled(),true);
        playback=true;await read();await web.getByRole('button',{name:'Apply intensity'}).click();
        await page.clock.fastForward(31000);assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,3);
        await read();
        const gate = {release: () => {}};
        holdWrite = new Promise<void>(resolve => {gate.release=resolve;});
        await web.getByRole('button',{name:'Apply intensity'}).click();
        await page.clock.fastForward(29000);
        const sent = page.waitForRequest(request=>request.url().endsWith('/api/controllers/play'));
        // A request event can precede its route callback recording the intercepted payload.
        const observed = new Promise<void>(resolve => {writeObserved = resolve;});
        outcome='verified';await confirm();await sent;await observed;assert.equal(writes.length,4);
        await page.clock.fastForward(2000);gate.release();holdWrite=null;
        await page.waitForFunction(()=>document.querySelector<HTMLButtonElement>('[data-installed-intensity="web"] [data-installed-intensity-action="read"]')?.disabled===false);
        assert.equal(await web.getByRole('status').textContent(),'Outcome unknown. Check the controller.');
        assert.equal(await web.getByRole('button',{name:'Apply intensity'}).isDisabled(),true);
        await read();
        await page.locator('[data-action="toggle-preview"]').first().click();
        await web.getByRole('button',{name:'Apply intensity'}).click();
        await dialog.getByRole('heading',{name:'Confirm intensity'}).waitFor();
        await page.locator('[data-action="admin-logout"]').evaluate(button=>(button as HTMLButtonElement).click());
        assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,4);assert.deepEqual(errors,[]);
        console.log(`${engine} ${width}: explicit intensity reads, captured Apply/Release, fixed preview, drag isolation, malformed/disabled reads, unknown outcome, expiry and sign-out passed.`);
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
