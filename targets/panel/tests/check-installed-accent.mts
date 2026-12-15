import {installedFixtureOrigin} from './installed-fixture-origin.ts';
// Offline only: profile writes are intercepted, with no controller transport.
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';

const assets=resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device');
const output=process.env.ADVATEK_ACCENT_ARTIFACT_DIR??'.local/accent-browser-'+Date.now();
await mkdir(output,{recursive:true});
const origin=installedFixtureOrigin,reports:object[]=[];
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{for(const width of [390,1440]){
  const context=await browser.newContext({viewport:{width,height:1100},serviceWorkers:'block',reducedMotion:'reduce'});
  const errors:string[]=[],unexpected:string[]=[];let writes=0;
  let profile={schemaVersion:16,colourPresets:['#FF0000','#00FF00','#0000FF'],language:'en-US',interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:95,idleMinutes:0,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
   controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite A4-S Mk3',whiteOrder:'unassigned'}],groups:[],
   pages:model.defaults().pages.slice(0,1).map(page=>({id:page.id,name:page.name,cues:page.cues.map((cue,index)=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:index===1?'#00AA44':cue.accent,accentMode:index===1?'fixed':'theme',playback:null,groupPlayback:null}))}))};
  const originalCues=JSON.stringify(profile.pages);
  await context.route('**/*',async route=>{
   const request=route.request(),url=new URL(request.url());
   if(url.origin!==origin){unexpected.push(request.url());return route.abort();}
   if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:profile.interfaceAccent,contentType:'text/plain'});
   if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
   if(url.pathname==='/api/profile'){
    assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
    if(request.method()==='PUT'){
     const next=request.postDataJSON() as typeof profile;assert.equal(next.revision,profile.revision);assert.equal(JSON.stringify(next.pages),originalCues);
     assert(/^#[0-9A-F]{6}$/.test(next.interfaceAccent));++writes;profile={...next,revision:profile.revision+1};
    }else assert.equal(request.method(),'GET');
    return route.fulfill({json:profile});
   }
   if(url.pathname==='/api/observations')return route.fulfill({json:{revision:profile.revision,missingCueSlots:[],controllers:[{mac:profile.controllers[0].mac,phase:'unverified',blocked:false}]}});
   if(url.pathname.startsWith('/api/')){unexpected.push(request.method()+' '+url.pathname);return route.abort();}
   const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
   return route.fulfill({body:await readFile(resolve(assets,file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(file)]??'text/plain'});
  });
  const page=await context.newPage();page.setDefaultTimeout(10000);page.setDefaultNavigationTimeout(30000);page.on('pageerror',error=>errors.push(error.message));
  const login=async()=>{await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();};
  const display=async()=>{await page.locator('[data-action="section"][data-id="display"]').click();await page.locator('[data-interface-accent]:not([disabled])').waitFor();};
  const accent=()=>page.evaluate(()=>document.documentElement.style.getPropertyValue('--orange'));
  const select=async(value:string)=>{await page.locator('[data-interface-accent]').fill(value);await page.locator('[data-interface-accent]').dispatchEvent('change');};
  const save=async()=>{const response=page.waitForResponse(r=>r.url().endsWith('/api/profile')&&r.request().method()==='PUT');await page.locator('[data-action="save"]:visible').first().click();await response;await page.locator('[data-action="save"]:visible').first().waitFor();};
  try{
   await page.goto(origin);await login();await display();assert.equal(await accent(),'#F15A2C');
   for(const [index,value] of ['#123456','#000000','#FFFFFF'].entries()){
    const input=page.locator('[data-colour-preset="'+index+'"]');await input.fill(value);await input.dispatchEvent('change');
   }
   await select('#3564c8');assert.equal(writes,0);assert.equal(profile.interfaceAccent,'#F15A2C');
   await page.locator('[data-action="preview-draft"]').click();assert.equal(await accent(),'#3564C8');
   await save();assert.equal(writes,1);assert.equal(profile.interfaceAccent,'#3564C8');assert.deepEqual(profile.colourPresets,['#123456','#000000','#FFFFFF']);
   const screen=page.getByLabel('480 by 480 touchscreen preview');
   await page.getByRole('complementary',{name:'Interactive panel preview'}).locator(':scope:not([data-preview-pending])').waitFor();
   assert.equal(await screen.locator('[data-action="cue"]').first().evaluate(el=>(el as HTMLElement).style.getPropertyValue('--cue-accent')),'#3564C8');
   assert.equal(await screen.locator('[data-action="cue"]').nth(1).evaluate(el=>(el as HTMLElement).style.getPropertyValue('--cue-accent')),'#00AA44');
   await screen.screenshot({path:output+'/'+engine+'-'+width+'-blue-cues.png'});
   await page.reload();await page.waitForFunction(()=>document.documentElement.style.getPropertyValue('--orange')==='#3564C8');await login();await display();assert.equal((await page.locator('[data-interface-accent]').inputValue()).toUpperCase(),'#3564C8');assert.equal(await accent(),'#3564C8');
   for(const [index,value] of profile.colourPresets.entries())assert.equal((await page.locator('[data-colour-preset="'+index+'"]').inputValue()).toUpperCase(),value);
   await page.locator('fieldset:has([data-colour-preset])').screenshot({path:output+'/'+engine+'-'+width+'-presets.png'});
   await select('#187b65');await page.locator('[data-action="preview-draft"]').click();assert.equal(await accent(),'#187B65');
   await page.locator('[data-action="discard"]:visible').first().click();assert.equal((await page.locator('[data-interface-accent]').inputValue()).toUpperCase(),'#3564C8');assert.equal(writes,1);
   await page.locator('[data-action="accent-reset"]').click();await save();assert.equal(profile.interfaceAccent,'#F15A2C');assert.equal(writes,2);
   for(const language of ['fr','es']){
    await page.locator('header details summary').click();await page.locator('header [data-language="'+language+'"]').click();await page.waitForFunction(code=>document.documentElement.lang===code,language);
    assert.equal(await page.getByText('Global interface accent',{exact:true}).count(),0);
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth));
   }
   assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);reports.push({engine,width,writes,passed:true});console.log(JSON.stringify(reports.at(-1)));
  }catch(error){await page.screenshot({path:output+'/'+engine+'-'+width+'-failure.png'});await writeFile(output+'/'+engine+'-'+width+'-failure.txt',await page.locator('body').innerText());throw error;}
  finally{await context.close();await writeFile(output+'/report.json',JSON.stringify(reports,null,2));}
 }}finally{await browser.close();}
}
