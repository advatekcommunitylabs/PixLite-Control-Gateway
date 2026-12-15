import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';

const origin=installedFixtureOrigin,output=process.env.ADVATEK_SESSION_ARTIFACT_DIR??'.local/session-boundaries-'+Date.now();
await mkdir(output,{recursive:true});const reports:object[]=[];
async function pageDiagnostic(context:import('playwright').BrowserContext,name:string){const page=context.pages()[0];if(!page)return;await page.screenshot({path:output+'/'+name+'.png'});await writeFile(output+'/'+name+'.txt',await page.locator('body').innerText());}
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{
  for(const configured of [false,true])for(const end of ['logout','expiry','pagehide']){
   const context=await browser.newContext({viewport:{width:configured?390:1440,height:1100},serviceWorkers:'block',reducedMotion:'reduce'});
   const profile={schemaVersion:13,revision:6,homePage:0,brightness:95,idleMinutes:5,wakeEnabled:true,wakeTitle:'Saved wake title',powerPageEnabled:true,colourPageEnabled:true,
    controllers:configured?[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite A4-S Mk3',whiteOrder:'unassigned'},
     {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite E16-S Mk3',whiteOrder:'unassigned'}]:[],
    groups:configured?[{id:'lobby',name:'Saved group',members:['02ABCDEF0001','02ABCDEF0002']}]:[],
    pages:model.defaults().pages.slice(0,2).map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}))}))};
   const original=JSON.stringify(profile),failures:string[]=[],errors:string[]=[],mutations:string[]=[];
   try{
    await context.route('**/*',async route=>{
     const request=route.request(),url=new URL(request.url());
     if(url.origin!==origin||request.method()!=='GET'){mutations.push(request.method()+' '+url.pathname);return route.abort();}
     if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
     if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
     if(url.pathname.startsWith('/api/')){
      if(request.headers().authorization!=='Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'))return route.fulfill({status:401});
      if(url.pathname==='/api/profile')return route.fulfill({json:profile});
      if(url.pathname==='/api/observations')return route.fulfill({json:{revision:6,missingCueSlots:[],controllers:profile.controllers.map(controller=>({mac:controller.mac,phase:'unverified',blocked:false}))}});
      mutations.push('Unexpected API '+url.pathname);return route.abort();
     }
     const path=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!path.includes('..'));
     return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device',path)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(path)]??'text/plain'});
    });
    const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',e=>errors.push(e.message));await page.clock.install();
    const section=async(id:string)=>{await page.locator('[data-action="section"][data-id="'+id+'"]').first().click();await page.locator('[data-section="'+id+'"]').waitFor();};
    const login=async()=>{await page.locator('#admin-login').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();};
    await page.goto(origin);
    if(!await page.getByText('Web access and on-device Admin settings use separate codes.',{exact:true}).isVisible())failures.push('Installed sign-in copy incorrectly implies a shared code');
    await login();await page.getByRole('complementary',{name:'Interactive panel preview'}).locator(':scope:not([data-preview-pending])').waitFor();
    assert.equal((await page.locator('#workspace-device').innerText()).includes(new URL(origin).hostname),!configured,'Only uncommissioned headers show the setup address');
    await section('network');assert((await page.locator('#workspace-device').innerText()).includes(new URL(origin).hostname),'Network settings retain the address');
    const language=end==='expiry'?'fr':end==='pagehide'?'es':'en-US';
    if(language!=='en-US'){await page.locator('header details summary').click();await page.locator('header [data-language="'+language+'"]').click();await page.waitForFunction(code=>document.documentElement.lang===code,language);}
    await section('pages');await page.locator('[data-field="page-name"]').fill('Unsaved page');await page.locator('[data-field="cue-label"]').fill('Unsaved cue');
    await section('display');await page.locator('[data-field="brightness"]').fill('71');await page.locator('[data-appearance="wakeTitle"]').fill('Unsaved wake');
    if(configured){await section('groups');await page.locator('[data-installed-group-name]').fill('Unsaved group');}
    await page.locator('[data-action="preview-draft"]').click();
    await section('network');
    if(end==='logout')await page.locator('[data-action="admin-logout"]').click();
    else if(end==='expiry')await page.clock.fastForward(300001);
    else await page.evaluate(()=>window.dispatchEvent(new Event('pagehide')));
    await page.locator('body[data-authorized="false"]').waitFor();await login();
    assert.equal(await page.locator('html').getAttribute('lang'),language,'Session end must retain the browser language preference');
    if(await page.locator('[data-action="preview-draft"]').getAttribute('aria-pressed')!=='false')failures.push('Draft preview survived session end');
    await section('pages');
    if(await page.locator('[data-field="page-name"]').inputValue()!==profile.pages[0].name)failures.push('Unsaved page survived session end');
    if(await page.locator('[data-field="cue-label"]').inputValue()!==profile.pages[0].cues[0].label)failures.push('Unsaved cue survived session end');
    if(!await page.locator('[data-action="save"]:visible').first().isDisabled())failures.push('Discarded session still reports unsaved settings');
    await section('display');
    if(await page.locator('[data-field="brightness"]').inputValue()!=='95')failures.push('Unsaved brightness survived session end');
    if(await page.locator('[data-appearance="wakeTitle"]').inputValue()!==profile.wakeTitle)failures.push('Unsaved wake title survived session end');
    if(configured){await section('groups');if(await page.locator('[data-installed-group-name]').inputValue()!==profile.groups[0].name)failures.push('Unsaved group survived session end');}
    assert.equal(JSON.stringify(profile),original);assert.deepEqual(errors,[]);assert.deepEqual(mutations,[]);
    const report={engine,configured,end,language,failures,configurationWrites:0};reports.push(report);console.log(JSON.stringify(report));
    assert.deepEqual(failures,[],engine+' '+configured+' '+end);
   }catch(error){await pageDiagnostic(context,engine+'-'+configured+'-'+end);throw error;}finally{await context.close();await writeFile(output+'/report.json',JSON.stringify(reports,null,2));}
  }
 }finally{await browser.close();}
}
