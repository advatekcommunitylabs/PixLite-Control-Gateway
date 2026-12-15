import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';
import type {PanelProfileSession} from '../panel-web/cue-profile.ts';
import english from '../mock/locales/en-US.ts';
import french from '../mock/locales/fr.ts';
import spanish from '../mock/locales/es.ts';

const output=process.env.ADVATEK_COMMISSIONING_ARTIFACT_DIR??'.local/empty-commissioning-'+Date.now();
await mkdir(output,{recursive:true});const reports:object[]=[];
for(const [engine,launcher] of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{for(const legacy of [false,true]){
  const context=await browser.newContext({viewport:{width:legacy?1440:390,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
  const origin=installedFixtureOrigin,mac='02ABCDEF0001',ip='192.0.2.44';
  let profile:PanelProfileSession['profile']={schemaVersion:13,revision:1,homePage:0,brightness:95,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,groups:[],
   controllers:legacy?[{model:'PixLite Mk3',mac,ip,whiteOrder:'unassigned'}]:[],
   pages:legacy?model.defaults().pages.map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:'Saved '+cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}))})):[{id:'main',name:'Main cues',cues:[]}]};
  const legacyPages=JSON.stringify(profile.pages),errors:string[]=[],requests:string[]=[];let expectedCues=legacy?profile.pages.flatMap(page=>page.cues).length:0;
  let missingCueSlots:number[]=[];
  try{
   await context.route('**/*',async route=>{
    const request=route.request(),url=new URL(request.url());assert.equal(url.origin,origin,'No external traffic');
    if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
    if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
    if(url.pathname.startsWith('/api/')){
     requests.push(request.method()+' '+url.pathname);
     assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
     if(url.pathname==='/api/profile'&&request.method()==='GET')return route.fulfill({json:profile});
     if(!legacy&&url.pathname==='/api/discovery'&&request.method()==='POST')return route.fulfill({json:[]});
     if(url.pathname==='/api/profile'&&request.method()==='PUT'){
      const body:unknown=request.postDataJSON();assert(body&&typeof body==='object'&&'pages'in body&&Array.isArray(body.pages)&&'controllers'in body&&Array.isArray(body.controllers));
      const next=body as PanelProfileSession['profile'];assert.equal(next.revision,profile.revision);assert.equal(next.controllers.length,1);assert.equal(next.controllers[0].mac,mac);
      assert.equal(next.pages.flatMap(page=>page.cues).length,expectedCues,'Saving a controller does not seed cues');
      if(legacy)assert.equal(JSON.stringify(next.pages),legacyPages,'An upgrade or ordinary save preserves legacy cues');
      profile={...next,revision:next.revision+1};return route.fulfill({json:profile});
     }
     if(url.pathname==='/api/observations'&&request.method()==='GET')return route.fulfill({json:{revision:profile.revision,missingCueSlots,controllers:profile.controllers.map(controller=>({mac:controller.mac,phase:'unverified',blocked:false}))}});
     if(url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
      assert.equal(request.headers()['x-advatek-native-playback'],undefined);
      return route.fulfill({json:{apiMinor:9,catalogue:'complete',files:[{name:'User selected.scn',size:32,visible:true}],status:null,playbackEnabled:true}});
     }
     throw Error('Unexpected API '+request.method()+' '+url.pathname);
    }
    const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
    return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device',file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'}as Record<string,string>)[extname(file)]??'text/plain'});
   });
   const page=await context.newPage();await page.clock.install();page.setDefaultTimeout(10000);page.on('pageerror',error=>errors.push(error.message));
   const login=async()=>{await page.locator('#admin-login:not([disabled])').waitFor();await page.locator('#admin-login').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();};
   const pages=()=>page.locator('nav [data-action="section"][data-id="pages"]').click();
   const save=async()=>{
    const response=page.waitForResponse(response=>response.url().endsWith('/api/profile')&&response.request().method()==='PUT'&&response.ok());
    await page.locator('[data-action="save"]:visible').first().click();await response;
    await page.locator('main>section:not([inert])').first().waitFor();
    // A saved binding refreshes its catalogue at the new revision. Let that
    // response settle before reload, rather than aborting a synthetic response.
    await page.locator('main>section [aria-busy="true"]').waitFor({state:'detached'});
   };
   await page.goto(origin);
   assert.equal(await page.locator('[data-action="select-cue"]').count(),0,'Pre-sign-in state contains no demo cues');
   await login();await pages();assert.equal(await page.locator('[data-field="add-profile-cue"]').count(),0,'No template picker');
   if(!legacy){
    await page.getByRole('heading',{name:'No cues configured'}).waitFor();assert.equal(await page.locator('[data-action="select-cue"]').count(),0);
    await page.locator('[data-action="section"][data-id="devices"]').click();
    await page.locator('[data-action="discover"]').click();
    await page.getByText('No PixLite Mk3 controllers replied.').waitFor();
    await page.locator('section [data-action="section"][data-id="pages"]').click();
    await page.locator('[data-action="add-profile-playback-cue"]').click();
    await page.locator('[data-field="cue-label"]').fill('My first cue');
    await page.clock.runFor(2500);
    const placeholder=page.locator('[data-action="cue"]');
    await placeholder.waitFor();
    assert(await placeholder.isDisabled(),'An unassigned draft cue cannot run');
    assert(!requests.some(request=>request.startsWith('PUT ')),'Creating a placeholder does not save the profile');
    await page.locator('[data-action="save"]:visible').first().click();
    await page.locator('#toast').filter({hasText:'Assign a controller to save this cue.'}).waitFor();
    assert(!requests.some(request=>request.startsWith('PUT ')),'Saving a placeholder alone does not write the profile');
    await page.getByRole('button',{name:'Configure PixLites',exact:true}).click();
    await page.locator('[data-action="manual-address"]').click();
    await page.locator('#manual-controller-ip').fill(ip);await page.locator('#manual-controller-mac').fill(mac);await page.locator('[data-action="manual-adopt"]').click();
    await save();assert.equal(profile.pages.length,1);assert.equal(profile.pages[0].cues.length,0);
    await pages();
    assert.equal(await page.locator('[data-action="select-cue"]').count(),1,'Saving the controller keeps the unassigned browser draft');
    assert.equal(await page.locator('[data-field="cue-label"]').inputValue(),'My first cue');
    await page.locator('[data-field="profile-playback-controller"]').selectOption(mac);
    const files=page.locator('[data-field="profile-playback-file"]');await files.locator('option[value="User selected.scn"]').waitFor({state:'attached'});
    assert.equal(await page.getByRole('button',{name:'Create On/Off home page'}).count(),0);
    assert.equal(await files.inputValue(),'','A catalogue read does not choose media');await files.selectOption('User selected.scn');expectedCues=1;await save();
    await page.reload();await login();await pages();assert.equal(await page.locator('[data-action="select-cue"]').count(),1);assert.equal(await page.locator('[data-field="cue-label"]').inputValue(),'My first cue');
    assert.equal(profile.pages[0].cues[0].playback?.file,'User selected.scn');
    const [language,strings]=engine==='firefox'?['fr',french] as const:engine==='webkit'?['es',spanish] as const:['en-US',english] as const;
    if(language!=='en-US'){
     await page.locator('header details summary').click();
     await page.locator(`header [data-language="${language}"]`).click();
     await page.waitForFunction(locale=>document.documentElement.lang===locale,language);
    }
    const original=JSON.stringify(profile.pages[0]);
    const writesBefore=requests.filter(request=>request==='PUT /api/profile').length;
    const createSwitch=page.getByRole('button',{name:strings['Create On/Off home page']});
    await createSwitch.click();
    const switchPreview=page.locator('[data-action="cue"]');
    await page.clock.runFor(2500);
    await switchPreview.nth(1).waitFor();
    const labels=[strings.On,strings['Off (light switch)']];
    assert.deepEqual(await switchPreview.locator('strong').allTextContents(),labels);
    const [upper,lower]=await Promise.all([switchPreview.nth(0).boundingBox(),switchPreview.nth(1).boundingBox()]);
    assert(upper&&lower&&upper.x===lower.x&&upper.width===lower.width&&upper.y+upper.height<lower.y);
    assert.equal(await createSwitch.count(),0);
    assert(await switchPreview.nth(0).isDisabled()&&await switchPreview.nth(1).isDisabled());
    assert.equal(requests.filter(request=>request==='PUT /api/profile').length,writesBefore);
    expectedCues=3;await save();
    assert.equal(profile.homePage,1);
    assert.equal(JSON.stringify(profile.pages[0]),original);
    assert.equal(profile.pages[1].name,strings.Lights);
    const [on,off]=profile.pages[1].cues;
    assert.deepEqual([on.label,off.label],labels);
    assert.deepEqual(on.playback,{mac,kind:'file',file:'User selected.scn',loop:true,colour:null});
    assert.deepEqual(off.playback,{mac,kind:'blank',file:'',loop:false,colour:null});
    await page.reload();await login();await page.clock.runFor(2500);
    await switchPreview.nth(1).waitFor();
    assert.deepEqual(await switchPreview.locator('strong').allTextContents(),labels);
    const offButton=switchPreview.and(page.locator(`[data-id="${off.id}"]`));
    const offTop=()=>offButton.evaluate(button=>button.getBoundingClientRect().top-button.parentElement!.getBoundingClientRect().top);
    const originalTop=await offTop();
    missingCueSlots=[6];
    await page.reload();await login();await page.clock.runFor(2500);
    await offButton.waitFor();
    await switchPreview.and(page.locator(`[data-id="${on.id}"]`)).waitFor({state:'hidden'});
    assert(Math.abs(await offTop()-originalTop)<0.5,'Off stays in its own row when On is missing');
   }else{
    assert.equal(await page.locator('[data-action="select-cue"]').count(),profile.pages[0].cues.length);
    await page.locator('[data-action="section"][data-id="display"]').click();await page.locator('[data-field="brightness"]').fill('84');await save();
    await page.reload();await login();await pages();assert.equal(JSON.stringify(profile.pages),legacyPages);assert.equal(await page.locator('[data-field="cue-label"]').inputValue(),profile.pages[0].cues[0].label);
   }
   assert(!requests.some(request=>/controllers\/play|DELETE/.test(request)),'No output or deletion');
   assert.equal(requests.filter(request=>request==='POST /api/discovery').length,legacy?0:1,'Discovery runs only on request');
   assert.deepEqual(errors,[]);
   reports.push({engine,legacy,cues:profile.pages.flatMap(page=>page.cues).length,passed:true});
  }catch(error){const page=context.pages()[0];console.error(error);await page?.screenshot({path:output+'/'+engine+'-'+legacy+'.png',timeout:3000}).catch(()=>{});await writeFile(output+'/'+engine+'-'+legacy+'-errors.json',JSON.stringify(errors));throw error;}
  finally{await context.close();}
 }}finally{await browser.close();}
}
await writeFile(output+'/report.json',JSON.stringify(reports,null,2));console.log('Empty commissioning and legacy preservation passed across all three browsers.');
