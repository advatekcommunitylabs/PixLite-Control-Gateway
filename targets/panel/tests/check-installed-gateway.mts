// Exercise the packaged UI with a gateway profile. Intercept every request,
// including unexpected ones, so this test cannot contact a live controller.
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {editorEngines} from './editor-engines.ts';
import model from '../mock/model.ts';
import {previewPanelLibrary} from '../tools/preview-panel-library.mts';
import {reviewPanelLibrary} from '../tools/portable-cues.mts';
import {installedFixtureOrigin as origin} from './installed-fixture-origin.ts';

for (const {engine,launch} of editorEngines) {
  const browser = await launch();
  try {
    for (const width of [320,768,1440]) {
      const page = await browser.newPage({viewport:{width,height:900},serviceWorkers:'block',reducedMotion:'reduce'});
      const errors: string[] = [];
      page.on('pageerror', error => errors.push(error.message));
      page.setDefaultTimeout(8000);
      let writes = 0;
      const verified = new Set<string>();
      let projected: ReturnType<typeof previewPanelLibrary>['replacement'] = null;
      const profile = {schemaVersion:18, revision:1, homePage:0, brightness:85, idleMinutes:5,
        wakeEnabled:true,wakeTitle:'Touch to wake', powerPageEnabled:false,colourPageEnabled:false,
        groups:[],language:'en-US',interfaceAccent:'#F15A2C',colourPresets:['#FF0000','#00FF00','#0000FF'],
        controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3',whiteOrder:'unassigned'}],
        pages:model.defaults().pages.slice(0,1).map(p=>({id:p.id,name:p.name,cues:p.cues.slice(0,2).map((q,i)=>({
          id:q.id,label:q.label,visible:true,icon:q.icon,accent:q.accent,accentMode:'theme',confirmTouch:false,
          groupPlayback:null,playback:{kind:i ? 'blank' : 'live',mac:'02ABCDEF0001',file:'',loop:false,colour:null}
        }))}))};
      await page.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url());
        assert.equal(url.origin,origin);
        if (url.pathname === '/api/profile') {
          if (request.method() === 'PUT') {
            const next = structuredClone(profile);
            next.pages[0].cues[0].confirmTouch = true;
            assert.deepEqual(request.postDataJSON(), next);
            Object.assign(profile, next);
            profile.revision++;
            writes++;
          } else assert.equal(request.method(),'GET');
          return route.fulfill({json:projected?.profile ?? profile,headers:{'X-Advatek-Build':'0.1.0-bench.1 (117)'}});
        }
        if (projected && url.pathname==='/api/controllers/verify' && request.method()==='POST') {
          const headers=request.headers(), mac=headers['x-advatek-controller'];
          assert.equal(headers['x-advatek-native-playback'],undefined);
          assert.equal(headers['x-advatek-revision'],String(projected.profile.revision));
          assert(projected.profile.controllers.some(c=>c.mac===mac));
          verified.add(mac);
          return route.fulfill({json:{apiMinor:9,catalogue:'complete',status:null,playbackEnabled:false,
            files:[{name:mac===profile.controllers[0].mac?'Foyer.scn':'Stage.scn',size:32,visible:true}]}});
        }
        if (url.pathname.startsWith('/api/')) {
          if (request.method() !== 'GET') errors.push(request.method()+' '+url.pathname);
          if (url.pathname === '/api/interface-accent') return route.fulfill({body:'#F15A2C'});
          if (url.pathname === '/api/web-logo') return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)])});
          return route.fulfill({status:503,body:'No device'});
        }
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        assert(!path.includes('..'));
        const types: Record<string,string> = {'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'};
        return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR ?? 'dist/device',path)),contentType:types[extname(path)]});
      });
      try {
        await page.goto(origin);
        await page.locator('#admin-login').fill('123456');
        await page.locator('[data-action="admin-login"]').click();
        const checklist = page.locator('[data-progress]');
        await checklist.waitFor();
        assert.equal(await checklist.locator('[data-done=true]').count(),2);
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        await checklist.locator('[data-id="pages"]').click();
        await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
        const confirmation = page.locator('[data-field="confirm-touch"]');
        assert.equal(await confirmation.isChecked(),false);
        await confirmation.check();
        assert.equal(writes,0);
        const saved = page.waitForResponse(r=>r.url()===origin+'/api/profile' && r.request().method()==='PUT');
        await page.locator('button[data-action="save"]:visible').first().click();
        assert((await saved).ok());
        assert.equal(writes,1);
        // Replay the actual saved profile through the portable projection.
        // The synthetic OSC order intentionally differs from the panel.
        const ids = profile.pages[0].cues.map(c=>c.id);
        const review = reviewPanelLibrary('Studio',profile,{revision:profile.revision,
          oscVersion:1,cues:[ids[1],ids[0]],sender:'192.0.2.31',port:9000});
        assert.deepEqual(review.issues,[]);
        assert.deepEqual(review.settings?.cues.map(c=>c.confirmTouch),[true,false]);
        assert.deepEqual(review.settings?.osc?.mappings,[{number:1,cueId:ids[1]},{number:2,cueId:ids[0]}]);
        await page.locator('nav [data-id="firmware"]').click();
        await page.getByText('0.1.0-bench.1 (117)',{exact:true}).waitFor();
        assert.equal(await page.locator('[data-action="installed-ota-stage"]').count(),0);
        // Restoring a pre-18 backup must preserve the old tap-to-review
        // behaviour, even when the saved cue here currently runs directly.
        await page.getByRole('button',{name:'Backup',exact:true}).click();
        const {revision, ...settings}=profile;
        const older={...settings,schemaVersion:17,pages:profile.pages.map(p=>({
          ...p,cues:p.cues.map(({confirmTouch,...cue})=>cue)
        }))};
        const chooser=page.waitForEvent('filechooser');
        await page.getByRole('button',{name:'Import to draft',exact:true}).click();
        await (await chooser).setFiles({name:'backup.json',mimeType:'application/json',
          buffer:Buffer.from(JSON.stringify({format:'pixlite-gateway-config',version:1,
            device:{boardId:'portworld-yc-sm43p-395hsd'},settings:older}))});
        await page.getByText('Imported to draft. Save changes to apply it to the panel.').waitFor();
        await page.locator('nav [data-id="pages"]').click();
        await page.locator(`[data-action="select-cue"][data-id="${ids[1]}"]`).click();
        assert.equal(await confirmation.isChecked(),true);
        assert.equal(writes,1);
        assert.deepEqual(errors,[]);
        // Serve the read-only review as a fresh profile. The installed
        // panel does not import version 2 or update OSC from a file.
        const a=profile.controllers[0].mac, b='02ABCDEF0002';
        const controllers=[...profile.controllers,{...profile.controllers[0],mac:b,ip:'192.0.2.45'}];
        const text=JSON.stringify({format:'pixlite-gateway-config',version:2,board:'sonoff-dongle-m-mg24',
          network:null,protected:[],settings:{name:'Guest room',inputs:[],groups:[],osc:null,
            controllers:controllers.map(({mac,ip},i)=>({mac,ip,name:'PixLite '+i})),
            cues:[{id:'sonoff-2',name:'Opening',confirmTouch:false,actions:[b,a].map(mac=>({
              mac,kind:'scene',files:{[mac]:mac===a?'Foyer.scn':'Stage.scn'},loop:true
            }))}]}});
        projected=previewPanelLibrary(text,{unitId:'panel',profile:{...profile,controllers},
          osc:{oscVersion:1,revision:profile.revision,cues:[],sender:'',port:0},immediateTouchSupported:true}).replacement;
        assert(projected);
        await page.reload();
        if (await page.locator('#admin-login').isVisible()) {
          await page.locator('#admin-login').fill('123456');
          await page.locator('[data-action="admin-login"]').click();
        }
        await page.getByRole('button',{name:'Panel pages',exact:true}).click();
        await page.locator('[data-action="select-cue"]').filter({hasText:'Opening'}).click();
        assert.equal(await confirmation.isChecked(),false);
        await page.waitForFunction(()=>[...document.querySelectorAll<HTMLSelectElement>('[data-member-mac]')]
          .filter(s=>s.options.length>1).length===2);
        assert.deepEqual(verified,new Set([a,b]));
        for (const [mac,file] of [[a,'Foyer.scn'],[b,'Stage.scn']]) {
          assert.equal(await page.locator(`[data-member-mac="${mac}"]`).inputValue(),file);
        }
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        assert.equal(writes,1);
        assert.deepEqual(errors,[]);
        console.log(engine,width,'Overview, cue edit, single settings write and projected group passed');
      } finally { await page.close(); }
    }
  } finally { await browser.close(); }
}
