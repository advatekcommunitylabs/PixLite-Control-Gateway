import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import {decodePanelGroups, type PanelGroup} from '../panel-web/groups.ts';

const origin = installedFixtureOrigin;
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
      try {
        const page = await context.newPage(); page.setDefaultTimeout(10000);
        const errors: string[] = [], unexpected: string[] = [];
        page.on('pageerror', error => errors.push(error.message));
        let saves = 0;
        let profile = {schemaVersion:12,revision:1,homePage:0,brightness:85,idleMinutes:5,
          wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
          controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3',whiteOrder:'unassigned'},
            {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite Mk3',whiteOrder:'unassigned'}],
          groups:[] as PanelGroup[],pages:[{id:'main',name:'Main',cues:[]}]};
        await context.route('**/*', async route => {
          const request = route.request(), url = new URL(request.url());
          assert.equal(url.origin, origin);
          if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
          if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
          if (url.pathname === '/api/profile') {
            assert.equal(request.headers().authorization, 'Basic '+btoa('admin:02ABCDEF1234'));
            if (request.method() === 'GET') return route.fulfill({json:profile});
            assert.equal(request.method(),'PUT');
            const body = request.postDataJSON() as typeof profile;
            assert.equal(body.schemaVersion,12); assert.equal(body.revision,profile.revision);
            assert.deepEqual(body.controllers,profile.controllers);
            assert.deepEqual(body.pages,profile.pages);
            assert.deepEqual(decodePanelGroups(body.groups,body.controllers),body.groups);
            ++saves; profile={...body,revision:body.revision+1};
            return route.fulfill({json:profile});
          }
          if (url.pathname === '/api/observations') return route.fulfill({status:503,body:'Synthetic snapshot unavailable'});
          if (url.pathname.startsWith('/api/')) {unexpected.push(url.pathname); return route.abort();}
          const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
          assert(!path.includes('..'));
          return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device',path)),contentType:
            ({'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'} as Record<string,string>)[extname(path)] ?? 'text/plain'});
        });
        const signIn = async () => {
          await page.locator('#admin-login').fill('02ABCDEF1234');
          await page.locator('[data-action="admin-login"]').click();
          await page.locator('body[data-authorized="true"]').waitFor();
          await page.getByRole('button',{name:'Groups',exact:true}).click();
        };
        await page.goto(origin); await signIn();
        const preview=page.getByRole('complementary',{name:'Interactive panel preview'});
        const toggle=page.locator('header [data-action="toggle-preview"]');
        assert.equal(await page.locator('body').getAttribute('data-preview'),'true');
        await preview.locator(':scope:not([data-preview-pending])').waitFor();
        assert(await preview.isVisible()); assert.equal(await toggle.getAttribute('aria-expanded'),'true');
        await toggle.click(); assert.equal(await preview.isVisible(),false);
        await page.reload(); await signIn();
        assert.equal(await page.locator('body').getAttribute('data-preview'),'false');
        assert.equal(await toggle.getAttribute('aria-expanded'),'false');
        await toggle.click(); await preview.waitFor({state:'visible'});
        assert.equal(saves,0);

        await page.locator('[data-action="installed-group-add"]').click();
        const name = page.locator('[data-installed-group-name]').first();
        await name.fill('Lobby');
        await page.locator('[data-installed-group-member][value="02ABCDEF0002"]').check();
        assert.equal(saves,0); assert.deepEqual(unexpected,[]);
        const saved = page.waitForResponse(response => response.url() === origin+'/api/profile' && response.request().method()==='PUT');
        await page.locator('[data-action="save"]:visible').first().click();
        assert((await saved).ok()); assert.equal(saves,1);
        assert.equal(profile.groups[0].name,'Lobby');
        assert.deepEqual(profile.groups[0].members,profile.controllers.map(controller=>controller.mac));
        await page.reload(); await signIn();
        assert.equal(await name.inputValue(),'Lobby');
        assert(await page.locator('[data-installed-group-member][value="02ABCDEF0002"]').isChecked());
        await name.fill('Unconfirmed');
        await page.locator('[data-action="discard"]:visible').first().click();
        assert.equal(await name.inputValue(),'Lobby'); assert.equal(saves,1);
        await page.locator('[data-installed-group-member][value="02ABCDEF0001"]').uncheck();
        await page.locator('[data-installed-group-member][value="02ABCDEF0002"]').uncheck();
        await page.locator('[data-action="save"]:visible').first().click();
        await page.getByText('Use a unique group ID, a name of up to 24 characters and saved controllers only.',{exact:true}).waitFor();
        assert.equal(saves,1);
        await page.locator('[data-action="discard"]:visible').first().click();
        for (let i=1;i<8;i++) await page.locator('[data-action="installed-group-add"]').click();
        assert.equal(await page.locator('[data-installed-group-name]').count(),8);
        assert(await page.locator('[data-action="installed-group-add"]').isDisabled());
        assert.equal(saves,1); assert.deepEqual(errors,[]); assert.deepEqual(unexpected,[]);
        await page.evaluate(()=>sessionStorage.setItem('advatek-panel-preview','invalid'));
        await page.reload(); await signIn();
        assert.equal(await page.locator('body').getAttribute('data-preview'),'true');
        await page.addInitScript(()=>Object.defineProperty(window,'sessionStorage',{get(){throw new Error('Storage denied');}}));
        await page.reload(); await signIn();
        assert.equal(await page.locator('body').getAttribute('data-preview'),'true');
        await preview.locator(':scope:not([data-preview-pending])').waitFor();
        assert(await preview.isVisible());
        await toggle.click(); assert.equal(await preview.isVisible(),false);
        await toggle.click(); assert(await preview.isVisible());
        assert.equal(saves,1); assert.deepEqual(errors,[]); assert.deepEqual(unexpected,[]);
        console.log(`${engine} ${width}: installed group draft isolation, explicit save, reload, discard, empty-member refusal and capacity passed.`);
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
