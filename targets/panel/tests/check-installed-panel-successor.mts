import {installedFixtureOrigin} from './installed-fixture-origin.ts';
// Offline native-layout comparison. Every API response is supplied before navigation.
import assert from 'node:assert/strict';
import {readFile, mkdir, writeFile} from 'node:fs/promises';
import {resolve, extname} from 'node:path';
import {chromium, firefox, webkit, type Locator} from 'playwright';
import model from '../mock/model.ts';

const output = process.env.ADVATEK_PANEL_ARTIFACT_DIR ?? '.local/panel-successor-' + Date.now();
await mkdir(output, {recursive: true});
const origin = installedFixtureOrigin, reports: object[] = [];
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  const browser = await launcher.launch();
  try {
    for (const count of [1, 2]) for (const colour of [false, true]) {
      const context = await browser.newContext({viewport: {width: 1920, height: 1100}, serviceWorkers: 'block', reducedMotion: 'reduce'});
      const errors: string[] = [], unexpected: string[] = [];
      const controllers = Array.from({length: count}, (_, index) => ({model: count > 1 ? 'W'.repeat(63) : 'PixLite Mk3',
        mac: '02ABCDEF000' + (index + 1), ip: '192.0.2.' + (44 + index), whiteOrder: index === 0 ? 'warm-cool' : 'unassigned'}));
      const profile = {schemaVersion: 13, revision: 8, homePage: 0, brightness: 85, idleMinutes: 0,
        wakeEnabled: true, wakeTitle: 'Touch to wake', colourPageEnabled: colour, powerPageEnabled: true, controllers,
        groups: [], pages: model.defaults().pages.map(page => ({id: page.id, name: page.name,
          cues: page.cues.map(cue => ({id: cue.id, label: cue.label === 'Welcome' ? 'Architectural scene name' : cue.label, visible: true, icon: cue.icon, accent: cue.accent, accentMode: 'theme', playback: null, groupPlayback: null}))}))};
      try {
        await context.route('**/*', async route => {
          const request = route.request(), url = new URL(request.url());
          if (url.origin !== origin) { unexpected.push('External request'); return route.abort(); }
          if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
          if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
          if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: profile});
          if (url.pathname === '/api/observations') return route.fulfill({json: {revision: 8, missingCueSlots: [],
            controllers: controllers.map(controller => ({mac: controller.mac, phase: 'unverified', blocked: false}))}});
          if (url.pathname === '/api/controllers/verify' && request.method() === 'POST') {
            if (request.headers()['x-advatek-colour-layout'] === '1') return route.fulfill({json: {
              pixelType: 'WS2811', channels: 5, playbackEnabled: true}});
            return route.fulfill({json: {apiMinor: 9, catalogue: 'complete', playbackEnabled: true, status: null,
              power:{electronicFuse:count===1,portVoltage:true,banksMillivolts:[12000,12000],
                ports:Array.from({length:count===1?4:16},()=>({currentMilliamps:1000,voltageMillivolts:12000,fuse:'active'}))},
              files: ['Rainbow.scn','Long scene name for an architectural lighting installation.scn','Third.scn','Fourth.scn','Evening.pl'].map(name=>({name,size:32,visible:true}))}});
          }
          if (url.pathname.startsWith('/api/')) { unexpected.push(request.method() + ' ' + url.pathname); return route.abort(); }
          const file = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
          assert(!file.includes('..'));
          return route.fulfill({body: await readFile(resolve(process.env.ADVATEK_PANEL_ASSET_DIR ?? 'dist/device', file)), contentType:
            ({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(file)] ?? 'text/plain'});
        });
        const page = await context.newPage(); page.setDefaultTimeout(10_000);
        page.on('pageerror', error => errors.push(error.message));
        await page.goto(origin);
        await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');
        await page.locator('[data-action="admin-login"]').click();
        await page.locator('body[data-authorized="true"]').waitFor();
        await page.locator('.preview:not([data-preview-pending])').waitFor({state:'visible'});
        const screen = page.getByLabel('480 by 480 touchscreen preview');
        const stage=screen.locator('..'), shell=stage.locator('..'), shellBox=await shell.boundingBox(), lcdBox=await screen.boundingBox();
        assert(shellBox && lcdBox);
        assert(lcdBox.x>shellBox.x+16 && lcdBox.y>shellBox.y+16, 'Hardware bezel stays outside the active LCD');
        assert(Math.abs(lcdBox.width-lcdBox.height)<1, 'The LCD remains square');
        assert(await stage.evaluate(el=>getComputedStyle(el).borderTopLeftRadius==='0px'),
          'The square hardware LCD must not be clipped into rounded software corners');
        const headerBounds = async (button: Locator) => {
          const frame = await screen.boundingBox(), box = await button.boundingBox();
          assert(frame && box);
          const scale = frame.width / 480;
          assert(Math.abs((box.x - frame.x) / scale - 368) < 1);
          assert(Math.abs((box.y - frame.y) / scale - 4) < 1);
          assert(Math.abs(box.width / scale - 96) < 1 && Math.abs(box.height / scale - 44) < 1);
        };
        const refreshHeader = async (refresh: Locator, back: Locator, target: Locator) => {
          const frame = await screen.boundingBox(), r = await refresh.boundingBox(),
            b = await back.boundingBox(), t = await target.boundingBox();
          assert(frame && r && b && t);
          const scale = frame.width / 480;
          assert(Math.abs(r.y-b.y)<1 && r.x+r.width<b.x, 'Refresh and Back share one non-overlapping header row');
          assert(Math.abs(r.width/scale-44)<1 && Math.abs(r.height/scale-44)<1);
          assert(Math.abs((r.x-frame.x)/scale-312)<1);
          const icon = await refresh.locator('svg').boundingBox(); assert(icon);
          assert(Math.abs(icon.width/scale-24)<1 && Math.abs(icon.height/scale-24)<1);
          assert(await refresh.locator('svg').evaluate(svg=>{
            const style=getComputedStyle(svg);
            return style.fill===style.color && style.fill!=='rgb(0, 0, 0)';
          }), 'Refresh uses the neutral icon colour instead of a default black SVG');
          assert(Math.abs((t.x-frame.x)/scale-16)<1 && Math.abs(t.width/scale-448)<1,
            'The controller has the full content width');
          assert(t.y>r.y+r.height, 'Controller selection stays below the header');
        };
        const navigation = screen.getByRole('navigation', {name:'Panel navigation'});
        const buttons = navigation.getByRole('button');
        assert.equal(await buttons.count(), 3 + Number(count > 1) + Number(colour));
        const barBefore = await navigation.boundingBox(), bounds = await screen.boundingBox();
        assert(barBefore && bounds);
        assert(Math.abs(barBefore.y - bounds.y - bounds.width * 420 / 480) < 1);
        assert(Math.abs(barBefore.height - bounds.width * 60 / 480) < 1);
        const capture = async (name: string) => {
          if (engine === 'chromium') await screen.screenshot({path: output + '/' + count + '-' + Number(colour) + '-' + name + '.png'});
        };
        await capture('preview-navigation-' + (3 + Number(count > 1) + Number(colour)));
        if (count > 1) {
          await navigation.getByRole('button', {name:'Devices', exact:true}).click();
          const rows = screen.locator('[data-action="preview-device-browse"]');
          assert.equal(await rows.count(), 2);
          assert((await rows.first().innerText()).includes('[0001]'));
          assert((await rows.last().innerText()).includes('[0002]'));
          assert(!(await rows.first().innerText()).includes('192.'));
          const name = await rows.first().locator('strong').boundingBox();
          const status = await rows.first().locator('small').boundingBox();
          const row = await rows.first().boundingBox();
          assert(name && status && row && name.y + name.height <= status.y && status.y + status.height <= row.y + row.height);
          await capture('preview-long-controller-names');
        }
        await navigation.getByRole('button', {name:'More', exact:true}).click();
        await capture('preview-more');
        await headerBounds(screen.getByRole('button',{name:'Back',exact:true}));
        await screen.getByRole('button',{name:'Sleep screen',exact:true}).click();
        const wake=screen.getByRole('button',{name:'Touch to wake',exact:true});
        const decoration=wake.locator(':scope>div[aria-hidden="true"]');
        assert.equal(await decoration.count(),1);
        assert(await decoration.evaluate(el=>getComputedStyle(el).pointerEvents==='none'&&getComputedStyle(el,'::before').animationName==='none'&&getComputedStyle(el,'::after').animationName==='none'));
        const wakeFrame=await screen.boundingBox(),wakeBrand=await wake.getByAltText('Advatek',{exact:true}).boundingBox();
        assert(wakeFrame&&wakeBrand);const wakeScale=wakeFrame.width/480;
        assert(Math.abs(wakeBrand.width/wakeScale-144)<1&&Math.abs(wakeBrand.height/wakeScale-29)<1);
        assert(Math.abs((wakeBrand.y-wakeFrame.y)/wakeScale-197)<1);
        await capture('preview-wake-background');
        await wake.click();
        assert.equal(await wake.count(),0);

        if (colour) {
          await navigation.getByRole('button', {name:'Color', exact:true}).click();
          const panel = screen.locator('[data-installed-colour="panel"]');
          await panel.locator('[data-installed-colour-action="read"]').click();
          const dialog = page.locator('[data-installed-colour-dialog]');
          await dialog.locator('[data-colour-dialog="confirm"]').click();
          await panel.getByLabel('Panel Warm white (W) channel').waitFor();
          await capture('preview-colour');
          await panel.getByRole('button', {name:'Fine tune', exact:true}).click();
          await panel.getByRole('dialog', {name:'Fine tune', exact:true}).waitFor();
          const target = panel.locator('[data-installed-fine-target]');
          assert.equal(await target.innerText(), count > 1 ? '[0001] ' + 'W'.repeat(63) : 'PixLite Mk3');
          const contextBounds = await target.boundingBox(), red = await panel.getByLabel('Panel Red channel').boundingBox();
          assert(contextBounds && red && contextBounds.y + contextBounds.height < red.y);
          await capture('preview-fine-tune');
          await panel.getByRole('dialog', {name:'Fine tune', exact:true}).getByRole('button', {name:'Back', exact:true}).click();
        }
        await navigation.getByRole('button', {name:'Controls', exact:true}).click();
        await capture('preview-media-unavailable');
        assert.equal(await screen.getByText('Unverified',{exact:true}).count(),1);
        await page.locator('[data-action="section"][data-id="devices"]').first().click();
        await page.getByRole('button', {name:'Verify controller', exact:true}).first().click();
        await page.getByText('Identity verified. PixLite API v1.9.', {exact:true}).waitFor();
        await navigation.getByRole('button', {name:'Controls', exact:true}).click();
        const media = screen;
        const rows = media.locator('[data-action="preview-media-file"]');
        await rows.first().waitFor().catch(async error=>{
          await page.screenshot({path:output+'/paging-failure.png',fullPage:true});
          await writeFile(output+'/paging-failure.txt',await page.locator('body').innerText());
          await writeFile(output+'/paging-failure.html',await screen.evaluate(el=>el.outerHTML));
          throw error;
        });
        assert.equal(await rows.count(), 3, 'Media pages show three readable rows');
        const scale = (await screen.boundingBox())!.width / 480;
        for (const row of await rows.all()) {
          const box = await row.boundingBox();
          assert(box && Math.abs(box.height / scale - 48) < 1);
          const text = await row.locator('span').boundingBox();
          assert(text && text.height / scale <= 40.5 && text.x >= box.x && text.x + text.width <= box.x + box.width + 1);
          const controls = row.locator('..').locator(':scope>button').nth(1);
          const play = row.locator('..').locator(':scope>button').nth(2);
          const repeatBounds = await controls.boundingBox(), playBounds = await play.boundingBox();
          assert(repeatBounds && playBounds && repeatBounds.width / scale >= 43.5 && playBounds.width / scale >= 43.5);
          assert(box.x + box.width <= repeatBounds.x && repeatBounds.x + repeatBounds.width <= playBounds.x);
          assert.equal(await play.isDisabled(), true, 'The installed preview does not send playback');
        }
        await capture('preview-media-three-rows');
        if(engine==='chromium') await shell.screenshot({path:output+'/'+count+'-'+Number(colour)+'-hardware-bezel.png'});
        await refreshHeader(screen.getByRole('button',{name:'Refresh',exact:true}),
          screen.getByRole('button',{name:'Back',exact:true}),screen.locator('[data-preview-media-target]'));
        await screen.locator('[data-action="preview-media-output"]').click();
        const outputSheet = screen.getByRole('dialog');
        await headerBounds(outputSheet.getByRole('button',{name:'Back',exact:true}));
        for (const name of ['Blank', 'Refresh']) {
          const controls = outputSheet.getByRole('button',{name,exact:true}).locator('..').locator(':scope>button');
          const a = await controls.nth(0).boundingBox(), b = await controls.nth(1).boundingBox();
          const frame = await screen.boundingBox(); assert(a && b && frame);
          const scale = frame.width / 480;
          assert(Math.abs(a.y-b.y)<1 && Math.abs(a.width-b.width)<1 && Math.abs(a.height-b.height)<1);
          assert(Math.abs((b.x-a.x-a.width)/scale-12)<1);
          assert(Math.abs((a.x-frame.x)/scale-16)<1);
        }
        await capture('preview-output-controls');
        await outputSheet.locator('[data-action="preview-media-power"]').click();
        const powerSheet = screen.getByRole('dialog');
        await headerBounds(powerSheet.getByRole('button',{name:'Back',exact:true}));
        const powerFrame = await screen.boundingBox(), table = await powerSheet.locator('table').boundingBox();
        const refreshPower = await powerSheet.getByRole('button',{name:'Refresh',exact:true}).boundingBox();
        assert(powerFrame && table && refreshPower);
        assert(table.x>=powerFrame.x&&table.x+table.width<=powerFrame.x+powerFrame.width);
        if(count>1){
          const previousPower=await powerSheet.getByRole('button',{name:'Previous page',exact:true}).boundingBox();
          assert(previousPower&&table.y+table.height<=previousPower.y&&previousPower.y+previousPower.height<refreshPower.y);
        }else assert(table.y+table.height<refreshPower.y);
        assert(refreshPower.y+refreshPower.height<=powerFrame.y+powerFrame.height);
        assert(await powerSheet.locator('[data-bank-voltage]').locator('..').evaluate(card=>{
          const canvas=document.createElement('canvas');canvas.width=canvas.height=1;
          const ctx=canvas.getContext('2d');if(!ctx)throw Error('Canvas unavailable');
          ctx.fillStyle=getComputedStyle(card).backgroundColor;ctx.fillRect(0,0,1,1);
          return Math.max(...ctx.getImageData(0,0,1,1).data.slice(0,3))<100;
        }),'Native power cards must retain charcoal surfaces in a light web theme');
        await capture('preview-power-controls');
        await powerSheet.getByRole('button',{name:'Back',exact:true}).click();
        await outputSheet.locator('[data-action="preview-media-intensity"]').click();
        await headerBounds(screen.getByRole('dialog').getByRole('button',{name:'Back',exact:true}));
        await refreshHeader(screen.getByRole('dialog').getByRole('button',{name:'Refresh',exact:true}),
          screen.getByRole('dialog').getByRole('button',{name:'Back',exact:true}),screen.getByLabel('Intensity controller',{exact:true}));
        await capture('preview-intensity-controls');
        await screen.getByRole('dialog').getByRole('button',{name:'Back',exact:true}).click();
        await outputSheet.locator('[data-action="preview-media-diagnostics"]').click();
        const diagnostics = screen.getByRole('dialog');
        await headerBounds(diagnostics.getByRole('button',{name:'Back',exact:true}));
        await capture('preview-diagnostics');
        await diagnostics.getByRole('button',{name:'Back',exact:true}).click();
        await screen.getByRole('dialog').getByRole('button',{name:'Back',exact:true}).click();
        await screen.locator('[data-action="preview-media-repeat"]').first().click();
        await headerBounds(screen.getByRole('dialog').getByRole('button',{name:'Back',exact:true}));
        await capture('preview-repeat-settings');
        await screen.getByRole('dialog').getByRole('button',{name:'Back',exact:true}).click();
        const repeats = screen.locator('[data-action="preview-media-repeat"]');
        await repeats.first().click();
        await screen.locator('[data-action="media-repeat-choice"][data-id="once"]').click();
        assert.equal(await repeats.first().getAttribute('title'),'Play once');
        assert.equal(await repeats.nth(1).getAttribute('title'),'Loop');
        assert.equal(await repeats.first().locator('small').innerText(),'1');
        await capture('preview-row-repeat-once');
        if(count>1){
          await repeats.first().click();
          await screen.locator('[data-preview-media-target]').evaluate((element,mac)=>{
            if(!(element instanceof HTMLSelectElement))throw Error('Missing target');
            element.value=mac;element.dispatchEvent(new Event('change',{bubbles:true}));
          },controllers[1].mac);
          await screen.locator('[data-action="media-repeat-choice"][data-id="once"]').click();
          assert.equal(await screen.locator('[data-action="media-repeat-choice"]').count(),0);
          await screen.locator('[data-preview-media-target]').selectOption(controllers[0].mac);
        }
        await media.getByRole('button', {name:'Next',exact:true}).click();
        assert.equal(await rows.count(), 1);
        assert.equal(await rows.first().innerText(), 'Fourth');
        await media.getByRole('button', {name:'Previous',exact:true}).click();
        assert.equal(await rows.count(), 3);
        await screen.locator('[data-action="preview-media-tab"][data-id="playlists"]').click();
        await screen.locator('[data-action="preview-media-file"]').first().click();
        await capture('preview-scenes-playlists');
        const barAfter = await navigation.boundingBox();
        const frameAfter = await screen.boundingBox();
        assert(barAfter && frameAfter);
        assert.equal(barAfter.width, barBefore.width);
        assert.equal(barAfter.height, barBefore.height);
        assert(Math.abs((barAfter.y - frameAfter.y) / frameAfter.width * 480 - 420) < 1, JSON.stringify({message:'Navigation stays fixed within the panel',barAfter,frameAfter,style:await navigation.evaluate(el=>({top:getComputedStyle(el).top,transform:getComputedStyle(el).transform,parent:el.parentElement?.getBoundingClientRect().toJSON()}))}));
        assert.deepEqual(unexpected, [], 'Navigation and selection cannot dispatch output');
        assert.deepEqual(errors, []);
        reports.push({engine, count, colour, buttons: await buttons.count(), bounds, pass:true});
      } finally { await context.close(); }
    }
  } finally { await browser.close(); }
}
await writeFile(output + '/results.json', JSON.stringify(reports, null, 2) + '\n');
console.log('PASS ' + reports.length + ' panel layouts, fixed footer, duplicate names, preview captures and zero output.');
