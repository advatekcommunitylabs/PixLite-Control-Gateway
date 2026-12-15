import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';

const output=process.env.ADVATEK_MEDIA_ARTIFACT_DIR??'.local/cue-media-'+Date.now();
await mkdir(output,{recursive:true});
const origin=installedFixtureOrigin,reports:object[]=[];
const deferred=()=>{let release!:()=>void;const promise=new Promise<void>(resolve=>{release=resolve;});return {promise,release};};
for(const [engine,launcher] of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{
  for(const width of [390,1440]){
   const context=await browser.newContext({viewport:{width,height:1100},serviceWorkers:'block',reducedMotion:'reduce'});
   const controllers=['A4-S','E16-S','A4-S'].map((name,index)=>({model:'PixLite '+name+' Mk3',mac:'02ABCDEF000'+(index+1),ip:'192.0.2.'+(44+index),whiteOrder:'unassigned'}));
   const [a,b,c]=controllers.map(controller=>controller.mac);
   const source=model.defaults().pages[0];
   const profile={schemaVersion:13,revision:6,homePage:0,brightness:95,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
    controllers,groups:[{id:'room',name:'Room',members:[a,b,c]}],pages:[{id:source.id,name:source.name,cues:source.cues.slice(0,2).map((cue,index)=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:{mac:index?b:a,kind:'file',file:index?'B.scn':'Retained.scn',loop:true,colour:null},groupPlayback:null}))}]};
   const before=JSON.stringify(profile),errors:string[]=[],requests:string[]=[],unexpected:string[]=[];
   let active=0,maxActive=0,hold=deferred(),mode:'complete'|'no-card'|'failed'|'empty'='complete',next=hold;
   const reads:{mac:string;password:string}[]=[];let started=deferred();
   try{
    await context.route('**/*',async route=>{
     const request=route.request(),url=new URL(request.url());
     if(url.origin!==origin){unexpected.push('External request');return route.abort();}
     if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
     if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
     if(url.pathname.startsWith('/api/')){
      requests.push(request.method()+' '+url.pathname);
      assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
      if(url.pathname==='/api/profile'&&request.method()==='GET')return route.fulfill({json:profile});
      if(url.pathname==='/api/observations'&&request.method()==='GET')return route.fulfill({json:{revision:6,missingCueSlots:[],controllers:controllers.map(controller=>({mac:controller.mac,phase:'unverified',blocked:false}))}});
      if(url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
       const headers=request.headers(),mac=headers['x-advatek-controller'],password=request.postData()??'';
       assert.equal(headers['x-advatek-revision'],'6');assert.equal(headers['x-advatek-native-playback'],undefined);
       assert.equal(headers['x-advatek-colour-layout'],undefined);assert.equal(headers['x-advatek-intensity'],undefined);
       reads.push({mac,password});started.release();active++;maxActive=Math.max(active,maxActive);
       const gate=next,state=mode;next=deferred();next.release();
       try{
        await gate.promise;
        if(mac===c&&password!=='fixture-operator')return await route.fulfill({status:403,body:'Controller verification failed.'});
        if(state==='failed')return await route.fulfill({status:503,body:'Controller unavailable in fixture.'});
        const files=state==='empty'?[]:[{name:mac===a?'A.scn':mac===b?'B.scn':'C.scn',size:32,visible:true},...(mac===c?[{name:'A.scn',size:48,visible:true}]:[]),{name:'Hidden.scn',size:32,visible:false},{name:'Evening.pl',size:32,visible:true}];
        return await route.fulfill({json:{apiMinor:9,catalogue:state==='no-card'?'no-card':'complete',files:state==='no-card'?null:files,status:null,playbackEnabled:true}});
       }finally{active--;}
      }
      unexpected.push(request.method()+' '+url.pathname);return route.fulfill({status:500});
     }
     const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
     return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device',file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(file)]??'text/plain'});
    });
    const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',error=>errors.push(error.message));
    await page.goto(origin);
    const login=async()=>{await page.locator('#admin-login').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();};
    await login();assert.equal(reads.length,0,'No catalogue reads on boot or login to Overview');
    await page.getByRole('button',{name:'Panel pages',exact:true}).click();
    const target=page.locator('[data-field="profile-playback-controller"]'),files=page.locator('[data-field="profile-playback-file"]');
    await page.getByText('Loading…',{exact:true}).waitFor();await started.promise;
    assert.equal(await files.inputValue(),'Retained.scn','Loading preserves saved raw binding');
    await target.selectOption(b);assert.equal(reads.length,1,'A pending read prevents overlap with B');
    const bGate=deferred();next=bGate;started=deferred();hold.release();
    await page.waitForFunction(()=>document.querySelectorAll('[aria-busy="true"]').length>0);
    // Wait for the second routed request without relying on product timers.
    await started.promise;
    assert.equal(await files.locator('option[value="A.scn"]').count(),0,'Late A does not populate B');
    bGate.release();await files.locator('option[value="B.scn"]').waitFor({state:'attached'});
    assert.equal(await files.locator('option[value="Hidden.scn"]').count(),0);
    await target.selectOption(a);await files.locator('option[value="A.scn"]').waitFor({state:'attached'});
    assert.equal(reads.length,2,'Cached A is reused after visiting B');
    await files.selectOption('A.scn');assert.equal(await files.inputValue(),'A.scn');
    await page.locator('[data-field="cue-label"]').fill('Unsaved user label');
    mode='no-card';await page.locator('[data-action="panel-verify-controller"]').click();
    await page.getByText('A complete catalogue could not be read.',{exact:true}).waitFor();
    assert.equal(await files.inputValue(),'A.scn','Partial reads retain selection');
    assert.equal(await files.locator('option[value="A.scn"]').count(),1,'Partial reads retain catalogue');
    mode='failed';await page.locator('[data-action="panel-verify-controller"]').click();
    await page.getByText('Controller unavailable in fixture.',{exact:true}).waitFor();
    assert.equal(await files.inputValue(),'A.scn','Failed reads retain selection');
    assert.equal(await page.locator('[data-field="cue-label"]').inputValue(),'Unsaved user label');
    mode='complete';await target.selectOption('group:room');
    await page.getByText('Controller verification failed.',{exact:true}).waitFor();
    assert.equal(reads.filter(read=>read.mac===c).length,1,'No automatic authentication retry');
    await page.locator('[data-pixlite-password="'+c+'"]').fill('fixture-operator');
    await page.locator('[data-action="panel-verify-controller"][data-id="'+c+'"]').click();
    const member=page.locator('[data-field="profile-playback-group-file"][data-member-mac="'+c+'"]');
    await member.locator('option[value="C.scn"]').waitFor({state:'attached'});
    assert.equal(await page.locator('[data-pixlite-password="'+c+'"]').inputValue(),'','Password is cleared after read');
    await member.selectOption('C.scn');assert.equal(await member.inputValue(),'C.scn');
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'Cue editor fits the viewport');
    assert.equal(maxActive,1,'Reads remain serialized');assert.equal(JSON.stringify(profile),before,'Editing and reads do not save');
    const field=page.locator('[data-field="profile-playback-group-file"][data-member-mac="'+a+'"]');await field.selectOption('A.scn');
    const copy=page.locator('[data-action="copy-group-media"][data-id="'+a+'"]');
    assert.equal(await copy.count(),0,'Failed catalogue refresh keeps the repair selection but prevents copying');
    await page.locator('[data-action="panel-verify-controller"][data-id="'+a+'"]').click();
    await copy.click();
    const modal=page.locator('#web-dialog');
    assert(await modal.locator('[name="copy-member"][value="'+b+'"]').isDisabled(),'No automatic substitution for a missing scene');
    assert(await modal.locator('[data-copy-media]').isDisabled());
    await modal.locator('[name="copy-all"]').check();
    assert(await modal.locator('[name="copy-member"][value="'+c+'"]').isChecked());
    await modal.locator('[data-copy-media]').click();
    assert.equal(await member.inputValue(),'A.scn','Exact matches update the selected draft rows');
    assert.equal(JSON.stringify(profile),before,'Copy does not save or send a playback command');
    mode='empty';await page.locator('[data-action="panel-verify-controller"][data-id="'+a+'"]').click();
    await page.getByText('No visible files',{exact:true}).waitFor();
    assert.equal(await field.inputValue(),'A.scn','Confirmed empty catalogue retains the repair mapping');
    assert.equal(await field.locator('option').count(),2,'Only placeholder and retained selection remain');
    // A delayed completion from the old authorization must not reappear after logout.
    hold=deferred();next=hold;mode='complete';await page.locator('[data-action="panel-verify-controller"][data-id="'+b+'"]').click();
    const oldFinished=page.waitForResponse(response=>response.url().endsWith('/api/controllers/verify'));
    await page.locator('[data-action="admin-logout"]').click();hold.release();await oldFinished;
    await page.locator('body[data-authorized="false"]').waitFor();
    assert.equal(await files.locator('option[value="B.scn"]').count(),0,'Late response is discarded after logout');
    const beforeLogin=reads.length;await login();await files.locator('option[value="A.scn"]').waitFor({state:'attached'});
    assert.equal(reads.length,beforeLogin+1,'New session reads again rather than accepting the late old result');
    assert.equal(await files.locator('option[value="B.scn"]').count(),0);
    assert.equal(JSON.stringify(profile),before);assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);
    assert(!requests.some(request=>/play|PUT|DELETE|discovery/.test(request)),'No output, saves or discovery');
    reports.push({engine,width,reads:reads.length,maxActive,passed:true});
   }catch(error){const page=context.pages()[0];await page?.screenshot({path:output+'/'+engine+'-'+width+'.png'});await writeFile(output+'/'+engine+'-'+width+'.txt',await page?.locator('body').innerText()??'');throw error;}
   finally{hold.release();next.release();await context.close();}
  }
 }finally{await browser.close();}
}
await writeFile(output+'/report.json',JSON.stringify(reports,null,2));console.log('Cue media fixtures passed delayed selection, cache, failures, groups, credentials, logout and zero writes across six browser/viewport contexts.');
