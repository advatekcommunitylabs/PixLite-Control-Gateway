import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { resolve, extname } from 'node:path';
import { chromium, firefox, webkit } from 'playwright';
import model from '../mock/model.ts';

const origin = installedFixtureOrigin;
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  if (process.env.ADVATEK_COLOUR_ENGINE && process.env.ADVATEK_COLOUR_ENGINE !== engine) continue;
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      if (process.env.ADVATEK_COLOUR_WIDTH && Number(process.env.ADVATEK_COLOUR_WIDTH) !== width) continue;
      const context = await browser.newContext({viewport: {width, height: 1000}, serviceWorkers: 'block', reducedMotion: 'reduce'});
      const page = await context.newPage();
      page.setDefaultTimeout(10_000);
      await page.clock.install();
      const errors: string[] = [];
      page.on('pageerror', error => errors.push(error.message));
      const controllers = [{mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'RGBWX controller', whiteOrder: 'cool-warm'},
        {mac: '02ABCDEF0002', ip: '192.0.2.45', model: 'RGB controller', whiteOrder: 'unassigned'}];
      const profile = {schemaVersion: 17,colourPresets:['#123456','#000000','#FFFFFF'],language:'en-US',interfaceAccent:'#F15A2C',groups:[], revision: 8, homePage: 0, brightness: 85, powerPageEnabled: true,
        colourPageEnabled: true, idleMinutes: 0, wakeEnabled: true, wakeTitle: 'Touch to wake', controllers,
        pages: model.defaults().pages.map(page => ({id: page.id, name: page.name,
          cues: page.cues.map(cue => ({id: cue.id, label: cue.label, visible: true, icon:cue.icon,accent:cue.accent,accentMode:cue.accentMode??(cue.accent==='#F15A2C'?'theme':'fixed'),groupPlayback:null,playback: null}))}))};
      let reads = 0, result = 'verified', malformed = false, secondChannels = 3;
      let failure: {status:number;body:string} | null = null;
      const writes: Record<string, unknown>[] = [];
      await context.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url()), headers = request.headers();
        if (url.origin !== origin) { errors.push('External request'); await route.abort(); return; }
        if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
        if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
        if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: profile});
        if (url.pathname === '/api/observations') return route.fulfill({json: {revision: 8, controllers: controllers.map(controller =>
          ({mac: controller.mac, phase: 'unverified', blocked: false})), missingCueSlots: []}});
        if (url.pathname === '/api/controllers/verify' && headers['x-advatek-colour-layout'] === '1') {
          assert.equal(headers['x-advatek-profile'], '1'); assert.equal(headers['x-advatek-revision'], '8');
          assert.equal(request.postData(), 'fixture-operator');
          ++reads;
          if (failure) return route.fulfill(failure);
          return route.fulfill({json: {pixelType: 'WS2811', channels: malformed ? 6 : headers['x-advatek-controller'] === controllers[0].mac ? 5 : secondChannels,
            playbackEnabled: true}});
        }
        if (url.pathname === '/api/controllers/play') {
          assert.equal(headers['x-advatek-profile'], '1'); assert.equal(headers['x-advatek-revision'], '8');
          writes.push(request.postDataJSON() as Record<string, unknown>);
          return route.fulfill({json: {outcome: result}});
        }
        if (url.pathname.startsWith('/api/')) { errors.push('Unexpected API request: ' + url.pathname); return route.abort(); }
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        if (path.includes('..')) return route.abort();
        const body = await readFile(resolve(process.env.ADVATEK_PANEL_ASSET_DIR ?? 'dist/device', path));
        return route.fulfill({body, contentType: ({'.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.webp': 'image/webp'} as Record<string, string>)[extname(path)] ?? 'text/plain'});
      });
      try {
        await page.goto(origin);
        await page.locator('#admin-login:not([disabled])').fill('123456');
        await page.locator('[data-action="admin-login"]').click();
        await page.locator('body[data-authorized="true"]').waitFor();
        await page.getByRole('button', {name: 'Output controls', exact: true}).first().click();
        const web = page.locator('[data-installed-colour="web"]');
        const panel = page.locator('[data-installed-colour="panel"]');
        const dialog = page.locator('[data-installed-colour-dialog]');
        assert.equal(reads, 0); assert.equal(writes.length, 0);
        assert.equal(await web.getByRole('button', {name: 'Apply color', exact: true}).isDisabled(), true);
        assert.equal(await web.getByLabel('Web Red channel').isEnabled(), true);
        await web.locator('[data-installed-colour-hex]').fill('#123456');
        assert.equal(reads,0);assert.equal(writes.length,0);
        const finishDialog = async () => {
          await dialog.locator('[data-colour-password]').fill('fixture-operator');
          await dialog.locator('[data-colour-dialog="confirm"]').click();
        };
        const readLayout = async (surface = web) => {
          await surface.locator('[data-installed-colour-action="read"]').click();
          const response = page.waitForResponse(response => response.url().endsWith('/api/controllers/verify'));
          await Promise.all([response,finishDialog()]);
          await surface.locator('[data-installed-colour-action="read"]:enabled').waitFor();
        };
        await readLayout();
        await web.getByLabel('Web Warm white (X) channel').waitFor();
        const originalRed=await web.locator('[data-installed-value="0"]').inputValue();
        await web.locator('[data-installed-value="0"]').fill('256');
        assert.equal(await web.getByRole('button',{name:'Apply color',exact:true}).isDisabled(),true);
        await web.getByRole('button',{name:'Return to Live',exact:true}).click();
        await dialog.getByRole('heading',{name:'Confirm Return to Live'}).waitFor();
        await dialog.getByRole('button',{name:'Cancel',exact:true}).click();
        assert.equal(writes.length,0);
        await web.locator('[data-installed-value="0"]').fill(originalRed);

        for(const action of ['colour','live']){
          const button=web.locator('[data-installed-colour-action="'+action+'"]');
          await button.scrollIntoViewIfNeeded();
          const before=await button.evaluate(el=>getComputedStyle(el).boxShadow),box=await button.boundingBox();assert(box);
          await page.mouse.move(box.x+box.width/2,box.y+box.height/2);await page.mouse.down();
          assert.notEqual(await button.evaluate(el=>getComputedStyle(el).boxShadow),before,'Enabled colour actions need pressed feedback');
          await page.mouse.move(1,1);await page.mouse.up();
          assert.equal(writes.length,0);assert.equal(await dialog.isVisible(),false);
        }
        const applyButton=web.getByRole('button',{name:'Apply color',exact:true});
        // Exercise the mutated action on this exact element before a periodic render can replace it.
        await applyButton.evaluate(button=>{button.setAttribute('data-installed-colour-action','intensity-set');button.click();});
        assert.equal(await dialog.isVisible(),false);assert.equal(writes.length,0);
        await applyButton.evaluate(button=>button.setAttribute('data-installed-colour-action','colour'));
        assert.equal(await web.locator('[data-installed-channel]').count(), 5);
        await web.locator('[data-installed-colour-hex]').fill('#010203');
        for (const [index, value] of [[3, 4], [4, 5]]) await web.locator(`[data-installed-channel="${index}"]`).evaluate((input, value) => {
          (input as HTMLInputElement).value = String(value); input.dispatchEvent(new Event('input', {bubbles: true}));
        }, value);
        for(const [index,hex] of profile.colourPresets.entries()){
          await web.locator('[data-installed-colour-action="preset"][data-channel="'+index+'"]').click();
          assert.deepEqual(await web.locator('[data-installed-channel]').evaluateAll(inputs=>inputs.map(input=>(input as HTMLInputElement).value)),[...model.rgb(hex)!.map(String),'4','5']);
          assert.equal(writes.length,0);
        }
        await web.locator('[data-installed-colour-hex]').fill('#010203');
        assert.equal(writes.length, 0);
        await web.getByRole('button', {name: 'Apply color', exact: true}).click();
        await dialog.getByRole('heading', {name: 'Confirm color'}).waitFor();
        await dialog.getByText('R 1 | G 2 | B 3 | W 5 | X 4', {exact: false}).waitFor();
        await web.locator('[data-installed-colour-hex]').evaluate(input => {
          (input as HTMLInputElement).value = '#FFFFFF'; input.dispatchEvent(new Event('input', {bubbles: true}));
        });
        await finishDialog();
        await web.getByText('Controller readback confirmed color.', {exact: false}).waitFor();
        assert.deepEqual(writes, [{action: 'colour', pixelType: 'WS2811', channels: [1, 2, 3, 5, 4], password: 'fixture-operator'}]);
        assert.equal(await web.getByRole('button', {name: 'Apply color', exact: true}).isDisabled(), true);
        if (await page.locator('body[data-preview="true"]').count() === 0) await page.locator('[data-action="toggle-preview"]').first().click();
        await page.locator('.preview:not([data-preview-pending])').waitFor({state: 'visible'});
        const previewScreen = page.getByLabel('480 by 480 touchscreen preview');
        assert.equal(await previewScreen.getByRole('button', {name: 'Color', exact: true}).count(), 1,
          JSON.stringify({text: await previewScreen.innerText(), errors}));
        await previewScreen.getByRole('button', {name: 'Color', exact: true}).click();
        await readLayout(panel);
        await panel.getByLabel('Panel Warm white (X) channel').waitFor();
        assert.equal(await panel.locator('[data-installed-colour-hex]').count(), 0);
        const screen = await page.getByLabel('480 by 480 touchscreen preview').boundingBox();
        assert(screen);
        for (const input of await panel.locator('[data-installed-channel]:visible').all()) {
          const box = await input.boundingBox(); assert(box);
          assert(box.x >= screen.x && box.x + box.width <= screen.x + screen.width + 1);
          assert(box.height >= screen.width / 480 * 47);
        }
        const setRange = async (selector: string, value: number) => panel.locator(selector).evaluate((input, value) => {
          (input as HTMLInputElement).value = String(value); input.dispatchEvent(new Event('input', {bubbles: true}));
        }, value);
        await setRange('[data-installed-channel="3"]', 51);
        await setRange('[data-installed-channel="4"]', 62);
        const beforeFine = await panel.locator('[data-installed-channel="3"]').inputValue();
        await panel.getByRole('button', {name: 'Fine tune', exact: true}).click();
        assert.equal(await panel.getByRole('dialog', {name: 'Fine tune', exact: true}).isVisible(), true);
        assert.equal(await panel.getByRole('dialog', {name:'Fine tune',exact:true}).locator('[data-installed-channel]').count(),5);
        const fine = panel.getByRole('dialog', {name:'Fine tune',exact:true});
        assert.equal(await fine.evaluate(sheet=>sheet===document.activeElement),true);
        const lastValue = fine.locator('[data-installed-value="4"]');
        await lastValue.focus();
        await page.keyboard.press('Tab');
        assert.equal(await fine.evaluate(sheet=>sheet.contains(document.activeElement)),true);
        assert.equal(await dialog.isVisible(),false);
        const [rangeBounds,valueBounds] = await Promise.all([
          fine.locator('[data-installed-channel="4"]').boundingBox(),lastValue.boundingBox()]);
        assert(rangeBounds && valueBounds && valueBounds.height >= 24 && rangeBounds.x+rangeBounds.width <= valueBounds.x);
        await page.keyboard.press('Escape');
        assert.equal(await panel.getByRole('button',{name:'Fine tune',exact:true}).evaluate(button=>button===document.activeElement),true);
        await panel.getByRole('button',{name:'Fine tune',exact:true}).click();
        const extraBefore = await panel.locator('[data-installed-channel="3"]').inputValue();
        await setRange('[data-installed-channel="3"]', 53);
        assert.equal(await panel.locator('[data-installed-channel="4"]').inputValue(),'62');
        await setRange('[data-installed-channel="3"]', Number(extraBefore));
        assert.equal(await panel.locator('[data-installed-fine-target]').innerText(), controllers[0].model);
        await setRange('[data-installed-channel="0"]', 200);
        await setRange('[data-installed-channel="1"]', 100);
        await setRange('[data-installed-channel="2"]', 50);
        await panel.getByRole('dialog', {name: 'Fine tune', exact: true}).getByRole('button', {name: 'Back', exact: true}).click();
        assert.equal(await panel.locator('[data-installed-channel="3"]').inputValue(), beforeFine);
        await setRange('[data-installed-rgb-level]', 0);
        await panel.getByRole('button',{name:'Fine tune',exact:true}).click();
        assert.deepEqual(await fine.locator('[data-installed-channel]').evaluateAll(inputs => inputs.slice(0, 3).map(input => (input as HTMLInputElement).value)), ['200', '100', '50']);
        await fine.getByRole('button',{name:'Back',exact:true}).click();
        await setRange('[data-installed-rgb-level]', 65535);
        assert.equal(await panel.locator('[data-installed-channel="3"]').inputValue(), '51');
        assert.equal(await panel.locator('[data-installed-channel="4"]').inputValue(), '62');
        assert.equal(writes.length, 1, 'Fine tune and RGB level cannot dispatch output');
        // Full 16-bit bases, normalized dimming and W/X survive repeated fades without writes.
        await panel.getByRole('button',{name:'Fine tune',exact:true}).click();
        await panel.locator('[data-installed-resolution]').selectOption('16Bit');
        const exact16=[65535,12345,1,50123,65432];
        for(const [index,value]of exact16.entries())await panel.locator('[data-installed-value="'+index+'"]').fill(String(value));
        await panel.locator('[data-installed-value="0"]').fill('65536');
        assert.equal(await panel.locator('[data-installed-colour-action="colour"]').count(),0);
        await panel.locator('[data-installed-value="0"]').fill('65535');
        assert.equal(await panel.locator('[data-installed-colour-action="colour"]').count(),0);
        await panel.getByRole('dialog',{name:'Fine tune',exact:true}).locator('p').filter({hasText:'16-bit preview values (0-65535)'}).waitFor();
        if(process.env.ADVATEK_COLOUR_ARTIFACT_DIR)await panel.locator('..').screenshot({path:resolve(process.env.ADVATEK_COLOUR_ARTIFACT_DIR,`browser-fine-16-${engine}-${width}.png`)});
        await panel.getByRole('dialog',{name:'Fine tune',exact:true}).getByRole('button',{name:'Back',exact:true}).click();
        await panel.locator('[data-installed-rgb-level]').evaluate(input=>{
          for(let sweep=0;sweep<4;++sweep)for(let step=0;step<=256;++step){
            (input as HTMLInputElement).value=String(Math.round((sweep%2?256-step:step)*65535/256));
            input.dispatchEvent(new Event('input',{bubbles:true}));
          }
        });
        assert.equal(writes.length,1);
        await panel.getByRole('button',{name:'Fine tune',exact:true}).click();
        assert.deepEqual(await fine.locator('[data-installed-channel]').evaluateAll(inputs=>inputs.map(input=>Number((input as HTMLInputElement).value))),exact16);
        const precision=await panel.locator('[data-installed-resolution]').boundingBox(),fineBack=await panel.getByRole('dialog',{name:'Fine tune',exact:true}).getByRole('button',{name:'Back',exact:true}).boundingBox();
        assert(precision&&fineBack&&precision.x+precision.width<=fineBack.x);
        await panel.locator('[data-installed-resolution]').selectOption('8Bit');
        await panel.getByRole('dialog',{name:'Fine tune',exact:true}).getByRole('button',{name:'Back',exact:true}).click();
        await setRange('[data-installed-rgb-level]',65535);
        const final = await panel.locator('[data-installed-channel="4"]').boundingBox();
        const apply = await panel.getByRole('button', {name: 'Apply color', exact: true}).boundingBox();
        const wheel = await panel.locator('[data-installed-wheel]').boundingBox();
        assert(final && apply && wheel && final.y + final.height <= apply.y + 1);
        assert(Math.abs(wheel.width / screen.width * 480 - 180) < 1);
        await page.mouse.move(wheel.x + wheel.width / 2, wheel.y + wheel.height / 2); await page.mouse.down();
        await page.mouse.move(apply.x + apply.width / 2, apply.y + apply.height / 2, {steps: 6}); await page.mouse.up();
        assert.equal(await dialog.isVisible(), false); assert.equal(writes.length, 1);
        await page.waitForTimeout(120);
        await panel.getByRole('button', {name: 'Apply color', exact: true}).dispatchEvent('click');
        await page.locator('[data-action="toggle-preview"]').first().evaluate(button => (button as HTMLButtonElement).click());
        assert.equal(await dialog.isVisible(), false); assert.equal(writes.length, 1);
        await web.locator('[data-installed-colour-target]').selectOption(controllers[1].mac);
        assert.equal(reads, 2); assert.equal(writes.length, 1);
        await readLayout();
        await web.getByLabel('Web Red channel').waitFor();
        assert.equal(await web.locator('[data-installed-channel]').count(), 3);
        assert.equal(await web.getByLabel('Web Warm white (X) channel').count(), 0);
        await page.locator('[data-action="toggle-preview"]').first().click();
        await panel.getByRole('button', {name:'Fine tune',exact:true}).click();
        assert.equal(await panel.locator('[data-installed-fine-target]').innerText(), controllers[1].model);
        assert.equal(await panel.getByRole('dialog', {name:'Fine tune',exact:true}).locator('[data-installed-channel]').count(),3);
        await panel.getByRole('dialog', {name:'Fine tune',exact:true}).getByRole('button',{name:'Back',exact:true}).click();
        await page.locator('[data-action="toggle-preview"]').first().click();
        const switchReads=reads;
        await web.locator('[data-installed-colour-target]').selectOption(controllers[0].mac);
        assert.equal(await web.locator('[data-installed-channel]').count(),5);
        assert.equal(await web.getByRole('button',{name:'Apply color',exact:true}).isDisabled(),true);
        await web.locator('[data-installed-colour-target]').selectOption(controllers[1].mac);
        assert.equal(await web.locator('[data-installed-channel]').count(),3);assert.equal(reads,switchReads);
        secondChannels=4;await readLayout();
        assert.equal(await web.locator('[data-installed-channel]').count(),4);
        await web.getByLabel('Web White channel',{exact:true}).waitFor();
        await page.locator('[data-action="toggle-preview"]').first().click();
        await panel.getByRole('button', {name:'Fine tune',exact:true}).click();
        const rgbwFine = panel.getByRole('dialog', {name:'Fine tune',exact:true});
        assert.equal(await rgbwFine.locator('[data-installed-channel]').count(),4);
        await rgbwFine.getByLabel('Panel White (W) channel',{exact:true}).waitFor();
        await rgbwFine.getByRole('button',{name:'Back',exact:true}).click();
        await page.locator('[data-action="toggle-preview"]').first().click();
        secondChannels=3;await readLayout();
        result = 'unknown';
        await web.getByRole('button', {name: 'Apply color', exact: true}).click(); await finishDialog();
        await web.getByText('Outcome unknown. Check the controller.', {exact: false}).waitFor();
        assert.equal(writes.length, 2);
        await page.waitForTimeout(100);
        assert.equal(writes.length, 2);
        malformed = true; await readLayout();
        await web.getByText('Controller response invalid. Verify it in PixLites.', {exact: true}).waitFor();
        assert.equal(await web.getByRole('button', {name: 'Apply color', exact: true}).isDisabled(), true);
        malformed = false; await readLayout();
        await web.getByLabel('Web Red channel').waitFor();
        await page.locator('[data-action="toggle-preview"]').first().click();
        await page.locator('[data-action="preview-draft"]').click();
        assert.equal(await web.getByRole('button', {name: 'Apply color', exact: true}).isDisabled(), true);
        assert.equal(await web.locator('[data-installed-colour-action="read"]').isDisabled(), true);
        assert.equal(writes.length, 2);
        await page.locator('[data-action="preview-saved"]').click();
        await web.getByRole('button', {name: 'Apply color', exact: true}).click();
        await page.clock.fastForward(31000);
        assert.equal(await dialog.isVisible(), false);
        assert.equal(writes.length, 2);
        assert.equal(await web.getByRole('button', {name: 'Apply color', exact: true}).isDisabled(), true);
        await readLayout();
        await web.getByLabel('Web Red channel').waitFor();
        await panel.getByRole('button', {name:'Fine tune',exact:true}).click();
        assert.equal(await panel.locator('[data-installed-fine-target]').innerText(), controllers[1].model);
        await page.clock.fastForward(31000);
        await panel.getByRole('dialog', {name:'Fine tune',exact:true}).getByText('Readback expired. Refresh before applying.', {exact:true}).waitFor();
        assert.equal(writes.length, 2);
        await panel.getByRole('dialog', {name:'Fine tune',exact:true}).getByRole('button', {name:'Back',exact:true}).click();
        const failures = [
          [422,"Enter the controller's Operator password",'Check the controller Operator password.'],
          [422,"The controller's Operator account is disabled",'Enable Operator access on this controller.'],
          [502,'Controller identity or Operator read could not be verified','Verify controller identity in PixLites.'],
          [502,'Controller API version could not be verified','Controller response invalid. Verify it in PixLites.'],
          [502,'Controller HTTPS request failed','Controller connection failed. Verify it in PixLites.'],
          [503,'Approved controller trust or Ethernet unavailable','Check Ethernet and controller access.'],
          [502,'<script>private-response-fixture</script>','Check Ethernet and controller access.'],
          [200,'{broken','Controller response invalid. Verify it in PixLites.'],
          [409,'Session fixture','Reading expired or canceled. Read again.'],
        ] as const;
        for (const [status,body,message] of failures) {
          failure = {status,body}; const before = reads;
          await readLayout();
          await web.getByText(message,{exact:true}).waitFor();
          assert.equal(await web.getByRole('button',{name:'Apply color',exact:true}).isDisabled(),true);
          assert.equal(reads,before+1); assert.equal(writes.length,2);
          assert(!(await page.locator('body').innerText()).includes('private-response-fixture'));
        }
        failure = null;
        await readLayout();
        await web.getByRole('button', {name: 'Apply color', exact: true}).click();
        await dialog.getByRole('heading', {name: 'Confirm color'}).waitFor();
        await page.locator('[data-action="admin-logout"]').evaluate(button => (button as HTMLButtonElement).click());
        assert.equal(await dialog.isVisible(), false);
        assert.equal(writes.length, 2);
        assert.deepEqual(errors, []);
        console.log(`${engine} ${width}: explicit layout reads, captured RGBCCT mapping, preview geometry, drag isolation, hide cancellation, RGB and unknown outcomes passed.`);
      } catch (error) {
        console.error('Colour fixture failure body: '+await page.locator('body').innerText());
        console.error('Page errors: '+JSON.stringify(errors));throw error;
      } finally { await context.close(); }
    }
  } finally { await browser.close(); }
}
