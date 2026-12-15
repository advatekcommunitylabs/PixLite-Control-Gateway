import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';
import type {PanelProfileSession} from '../panel-web/cue-profile.ts';

type Sample={y:number;height:number;panelSame:boolean;editorSame:boolean};
declare global {interface Window {saveProbe:{samples:Sample[];running:boolean;sample:()=>Sample;html:string;changed:string}}}
const output=process.env.ADVATEK_SAVE_ARTIFACT_DIR??'.local/save-stability-'+Date.now();
await mkdir(output,{recursive:true});const reports:object[]=[];
const deferred=()=>{let release!:()=>void;const promise=new Promise<void>(resolve=>{release=resolve;});return {promise,release};};
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{for(const width of [390,1440])for(const reducedMotion of ['reduce','no-preference']as const){
  const context=await browser.newContext({viewport:{width,height:844},serviceWorkers:'block',reducedMotion});
  const origin=installedFixtureOrigin,mac='02ABCDEF0001';
  let profile:PanelProfileSession['profile']={schemaVersion:13,revision:1,homePage:0,brightness:95,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
   controllers:[{mac,ip:'192.0.2.44',model:'PixLite Mk3',whiteOrder:'unassigned'}],groups:[],
   pages:model.defaults().pages.map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:{mac,kind:'file',file:'Test.scn',loop:true,colour:null},groupPlayback:null}))}))};
  let fail=false,writes=0,started=deferred(),gate=deferred();const errors:string[]=[],unexpected:string[]=[];
  try{
   await context.route('**/*',async route=>{
    const request=route.request(),url=new URL(request.url());if(url.origin!==origin){unexpected.push('External request');return route.abort();}
    if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
    if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
    if(url.pathname.startsWith('/api/')){
     assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
     if(url.pathname==='/api/profile'){
      if(request.method()==='PUT'){
       writes++;started.release();await gate.promise;
       if(fail)return route.fulfill({status:503,body:'Fixture save refused'});
       const next:unknown=request.postDataJSON();assert(next&&typeof next==='object'&&'revision'in next&&next.revision===profile.revision);
       profile={...next as PanelProfileSession['profile'],revision:profile.revision+1};
      }else assert.equal(request.method(),'GET');return route.fulfill({json:profile});
     }
     if(url.pathname==='/api/observations'&&request.method()==='GET')return route.fulfill({json:{revision:profile.revision,missingCueSlots:[],controllers:[{mac,phase:'unverified',blocked:false}]}});
     if(url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
      assert.equal(request.headers()['x-advatek-native-playback'],undefined);await new Promise(resolve=>setTimeout(resolve,400));
      return route.fulfill({json:{apiMinor:9,catalogue:'complete',files:[{name:'Test.scn',visible:true,size:64}],status:null,playbackEnabled:true}});
     }
     unexpected.push(request.method()+' '+url.pathname);return route.fulfill({status:500});
    }
    const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
    return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device',file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'}as Record<string,string>)[extname(file)]??'text/plain'});
   });
   const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',error=>errors.push(error.message));await page.goto(origin);
   await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();
   await page.locator('.preview:not([data-preview-pending])').waitFor({state:'visible'});
   for(const section of ['pages','display'])for(fail of [false,true]){
    started=deferred();gate=deferred();const beforeWrites=writes,revision=profile.revision;
    await page.locator('nav [data-action="section"][data-id="'+section+'"]').click();
    if(section==='pages')await page.locator('[data-pixlite-password]:not([disabled])').first().waitFor();
    const field=page.locator(section==='pages'?'[data-field="cue-label"]':'[data-appearance="wakeTitle"]');
    const value=(fail?'Refused ':'Saved ')+section;await field.fill(value);
    await page.waitForFunction(()=>document.querySelector('[data-observed-mac]')?.textContent==='PixLite Mk3');
    await page.evaluate(()=>scrollTo(0,document.documentElement.scrollHeight));
    // Sample actual rendered frames, including the pending request and catalogue refresh.
    await page.evaluate(()=>{
     document.querySelector<HTMLButtonElement>('#workspace-save [data-action="save"]')!.addEventListener('click',()=>{
     const editor=document.querySelector('[data-section]')!,heading=editor.firstElementChild,panel=document.querySelector('[aria-label="480 by 480 touchscreen preview"]')!,first=panel.firstElementChild;
     window.saveProbe={samples:[],running:true,html:panel.innerHTML,changed:'',sample:()=>({y:scrollY,height:document.documentElement.scrollHeight,panelSame:first===panel.firstElementChild,editorSame:heading===editor.firstElementChild})};
     const tick=()=>{window.saveProbe.samples.push(window.saveProbe.sample());if(!window.saveProbe.sample().panelSame&&!window.saveProbe.changed)window.saveProbe.changed=panel.innerHTML;if(window.saveProbe.running)requestAnimationFrame(tick);};tick();
     }, {once:true,capture:true});
    });
    await page.locator('#workspace-save [data-action="save"]').click();
    await new Promise<void>((resolve,reject)=>{
      const timeout=setTimeout(()=>reject(Error('Save did not reach the profile endpoint')),10000);
      started.promise.then(()=>{clearTimeout(timeout);resolve();},error=>{clearTimeout(timeout);reject(error);});
    });
    assert.equal(await page.locator('#workspace-save [data-action="save"]').isDisabled(),true);
    const pending=await page.evaluate(()=>window.saveProbe.sample());assert(pending.editorSame,'Pending save retains form nodes');assert(pending.panelSame,'Pending save retains preview nodes');
    await page.evaluate(()=>document.querySelector<HTMLButtonElement>('#workspace-save [data-action="save"]')!.click());
    assert.equal(writes,beforeWrites+1,'Repeated click does not duplicate the request');
    const response=page.waitForResponse(response=>response.url().endsWith('/api/profile')&&response.request().method()==='PUT');gate.release();await response;
    if(fail){await page.getByText('The panel refused the cue profile.',{exact:true}).waitFor();assert.equal(profile.revision,revision);}
    else{assert.equal(profile.revision,revision+1);if(section==='pages')await page.locator('[data-pixlite-password]:not([disabled])').first().waitFor();}
    await page.evaluate(()=>new Promise<void>(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))));
    const samples=await page.evaluate(()=>{window.saveProbe.running=false;return window.saveProbe.samples;});
    const min=Math.min(...samples.map(sample=>sample.y)),max=Math.max(...samples.map(sample=>sample.y));
    assert(max-min<=1,`${engine}/${width}/${section}/${fail}: scroll moved ${max-min}px`);
    assert.equal(await field.inputValue(),value,'Form value survives success or refusal');
    if(fail)assert(samples.every(sample=>sample.panelSame),'A refused save does not rebuild the unchanged preview');
    assert.equal(writes,beforeWrites+1,'No automatic save retry');
    reports.push({engine,width,reducedMotion,section,fail,scrollDelta:max-min,passed:true});await writeFile(output+'/progress.json',JSON.stringify(reports,null,2));
    if(fail)await page.locator('#workspace-save [data-action="discard"]').click();
   }
   assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);
  }catch(error){const page=context.pages()[0];if(page)await writeFile(output+'/probe-failure.json',JSON.stringify(await page.evaluate(()=>window.saveProbe??null),null,2));await page?.screenshot({path:output+'/'+engine+'-'+width+'-'+reducedMotion+'.png'});await writeFile(output+'/'+engine+'-'+width+'-'+reducedMotion+'.txt',await page?.locator('body').innerText()??'');throw error;}
  finally{gate.release();await context.close();}
 }}finally{await browser.close();}
}
await writeFile(output+'/report.json',JSON.stringify(reports,null,2));console.log('Save stability passed 48 success/refusal cases across engines, viewports and motion preferences.');
