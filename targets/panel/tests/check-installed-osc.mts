import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {extname,resolve} from 'node:path';
import {editorEngines} from './editor-engines.ts';
import model from '../mock/model.ts';
import {installedFixtureOrigin as origin} from './installed-fixture-origin.ts';

// Each browser uses a synthetic panel at an intercepted origin.
const assets = resolve(process.env.ADVATEK_UI_ASSET_DIR ?? 'dist/device');
const mime = {'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'};
const accessCode = '02ABCDEF1234';
const sourcePage = model.defaults().pages[0];
const cues = sourcePage.cues.slice(0,2).map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}));
const panelOrder = cues.map(cue=>cue.id);

for (const {engine,launch} of editorEngines) {
  const browser = await launch();
  try {
    for (const width of [390,1440]) {
      const context = await browser.newContext({viewport:{width,height:920},serviceWorkers:'block',reducedMotion:'reduce'});
      try {
        const profile = {schemaVersion:15,language:'en-US',interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:95,idleMinutes:0,
          wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:false,colourPageEnabled:true,controllers:[],groups:[],pages:[{...sourcePage,cues}]};
        let capable = false, failure = 0, mismatchedReadback = false, reads = 0;
        let saved = {revision:7,port:0,sender:'',cues:[] as string[],oscVersion:1};
        const writes: {revision:number;port:number;sender:string;keepBindings?:boolean}[] = [];
        const errors: string[] = [];
        await context.route('**/*',async route=>{
          const request = route.request(), url = new URL(request.url());
          if (url.origin !== origin) {errors.push(request.url());return route.abort();}
          if (url.pathname === '/api/interface-accent') return route.fulfill({body:profile.interfaceAccent});
          if (url.pathname === '/api/web-logo') return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
          if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json:profile,headers:capable ? {'X-Advatek-Osc':'1'} : {}});
          if (url.pathname === '/api/observations') return route.fulfill({json:{revision:profile.revision,missingCueSlots:[],controllers:[]}});
          if (url.pathname === '/api/osc') {
            assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:'+accessCode).toString('base64'));
            assert.equal(request.headers()['x-advatek-profile'],'1');
            if (request.method() === 'GET') {++reads;return route.fulfill({json:saved});}
            assert.equal(request.method(),'PUT');
            const body = request.postDataJSON() as typeof writes[number];
            writes.push(body);
            if (failure) return route.fulfill({status:failure});
            assert.equal(body.revision,saved.revision);
            const {revision,port,sender} = body;
            saved = {revision,port,sender,oscVersion:1,cues:port ? body.keepBindings ? saved.cues : [...panelOrder] : []};
            return route.fulfill({json:mismatchedReadback ? {...saved,cues:[...saved.cues].reverse()} : saved});
          }
          if (url.pathname.startsWith('/api/')) {errors.push(request.method()+' '+url.pathname);return route.abort();}
          const file = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
          assert(!file.includes('..'));
          return route.fulfill({body:await readFile(resolve(assets,file)),contentType:mime[extname(file) as keyof typeof mime]});
        });
        const page = await context.newPage();
        page.setDefaultTimeout(12000);
        page.on('pageerror',error=>errors.push(error.message));
        const login = async()=>{
          await page.goto(origin);
          await page.locator('#admin-login:not([disabled])').fill(accessCode);
          await page.locator('[data-action="admin-login"]').click();
          await page.locator('body[data-authorized="true"]').waitFor();
          await page.getByRole('button',{name:'Network',exact:true}).click();
        };
        await login();
        assert.equal(await page.getByRole('heading',{name:'OSC input'}).count(),0);
        capable = true;
        await login();
        const card = page.locator('.card').filter({has:page.getByRole('heading',{name:'OSC input'})});
        const read = card.getByRole('button',{name:'Refresh'}), save = card.getByRole('button',{name:'Save changes'});
        const enabled = card.getByRole('checkbox',{name:'Accept OSC from one IPv4 sender'});
        const sender = card.getByLabel('Sender IPv4 address'), port = card.getByLabel('Gateway UDP port');
        const alert = card.getByRole('alert');
        assert.equal(reads,0);
        await read.click();
        await enabled.check();
        await sender.fill('127.0.0.1');
        await save.click();
        await alert.waitFor();
        assert.equal(writes.length,0);
        await sender.fill('192.0.2.42');
        await port.fill('800');
        await card.getByText('Preview cue numbers',{exact:true}).click();
        assert.deepEqual(await card.locator('li').allTextContents(),cues.map((cue,i)=>'/pixlite/cue/'+(i+1)+' · '+cue.label));
        await save.click();
        await card.getByRole('status').filter({hasText:'Saved'}).waitFor();
        assert.deepEqual(writes[0],{revision:7,sender:'192.0.2.42',port:800});
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));

        // A saved binding order predating a cue reorder remains authoritative.
        saved.cues.reverse();
        await read.click();
        const rebuild = card.getByRole('checkbox',{name:'Rebuild cue numbers from panel order'});
        await rebuild.waitFor();
        await sender.fill('192.0.2.43');
        await save.click();
        await card.getByRole('status').filter({hasText:'Saved'}).waitFor();
        assert.equal(writes[1].keepBindings,true);
        assert.deepEqual(saved.cues,[...panelOrder].reverse());
        await rebuild.check();
        await save.click();
        await card.getByRole('status').filter({hasText:'Saved'}).waitFor();
        assert.equal(writes[2].keepBindings,undefined);
        assert.deepEqual(saved.cues,panelOrder);

        // A response with a different cue order is uncertain even if port and sender agree.
        mismatchedReadback = true;
        await save.click();
        await alert.waitFor();
        assert.equal(await save.count(),0);
        mismatchedReadback = false;
        await read.click();
        await enabled.waitFor();
        saved.revision = 8;
        await read.click();
        await enabled.waitFor();
        await save.click();
        await alert.filter({hasText:'The panel profile changed.'}).waitFor();
        assert.equal(writes.length,4);
        saved.revision = 7;
        await read.click();
        await enabled.uncheck();
        await save.click();
        await card.getByRole('status').filter({hasText:'Saved'}).waitFor();
        assert.deepEqual(writes[4],{revision:7,sender:'',port:0});
        assert.deepEqual(saved.cues,[]);
        failure = 401;
        await save.click();
        await page.locator('body[data-authorized="false"]').waitFor();
        assert.equal(await card.count(),0);
        assert.deepEqual(errors,[]);
        console.log(engine+' '+width+': validated enable, saved numbering, rebuild, refusal and disable');
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
