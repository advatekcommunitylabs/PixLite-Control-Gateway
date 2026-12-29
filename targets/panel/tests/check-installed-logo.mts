import {installedFixtureOrigin} from './installed-fixture-origin.ts';
// Offline only. All network responses are supplied before navigation.
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';
import {checkLogoPng,checkLogoWebp,decodeLogo,encodeLogo} from '../mock/logo.ts';

const assets=resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device');
const output=process.env.ADVATEK_LOGO_ARTIFACT_DIR??'.local/logo-browser-'+Date.now();
await mkdir(output,{recursive:true});
const origin=installedFixtureOrigin,reports:object[]=[];
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{for(const width of [390,1440]){
  const context=await browser.newContext({viewport:{width,height:1100},serviceWorkers:'block',reducedMotion:'reduce'});
  const errors:string[]=[],unexpected:string[]=[];
  let logo=encodeLogo(0,0,new Uint8ClampedArray()),puts=0,failWrite=false,reads=0;
  let releaseLogo=()=>{};
  const initialRead=new Promise<void>(done=>{releaseLogo=done;});
  const profile={schemaVersion:13,revision:7,homePage:0,brightness:95,idleMinutes:0,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
   controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite A4-S Mk3',whiteOrder:'unassigned'}],groups:[],
   pages:model.defaults().pages.slice(0,1).map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}))}))};
  await context.route('**/*',async route=>{
   const request=route.request(),url=new URL(request.url());
   if(url.origin!==origin){unexpected.push(request.url());return route.abort();}
   if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
   if(url.pathname==='/api/web-logo'){
    if(request.method()==='GET'){assert.equal(request.headers().authorization,undefined);if(!reads++)await initialRead;return route.fulfill({body:Buffer.from(logo),contentType:'application/octet-stream'});}
    assert.equal(request.method(),'PUT');++puts;
    assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
    assert.equal(request.headers()['x-advatek-revision'],'7');
    const data=Uint8Array.from(request.postDataBuffer()!);assert.equal(decodeLogo(data).revision,decodeLogo(logo).revision);
    if(failWrite)return route.fulfill({status:409});
    new DataView(data.buffer).setUint32(4,decodeLogo(logo).revision+1,true);logo=data;
    return route.fulfill({body:Buffer.from(logo),contentType:'application/octet-stream'});
   }
   if(url.pathname==='/api/profile'&&request.method()==='GET')return route.fulfill({json:profile});
   if(url.pathname==='/api/observations'&&request.method()==='GET')return route.fulfill({json:{revision:7,missingCueSlots:[],controllers:[{mac:profile.controllers[0].mac,phase:'unverified',blocked:false}]}});
   if(url.pathname.startsWith('/api/')){unexpected.push(request.method()+' '+url.pathname);return route.abort();}
   const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
   return route.fulfill({body:await readFile(resolve(assets,file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp','.svg':'image/svg+xml'} as Record<string,string>)[extname(file)]??'text/plain'});
  });
  const page=await context.newPage();page.setDefaultTimeout(10000);page.setDefaultNavigationTimeout(30000);page.on('pageerror',error=>errors.push(error.message));
  const login=async()=>{await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();};
  const display=async()=>{const more=page.locator('nav details:not([open]) > summary');if(await more.isVisible())await more.click();await page.locator('[data-action="section"][data-id="display"]').click();await page.locator('[data-action="logo-upload"]:not([disabled])').waitFor();};
  const save=async()=>{const response=page.waitForResponse(r=>r.url().endsWith('/api/web-logo')&&r.request().method()==='PUT');await page.locator('[data-action="logo-save"]').click();await response;await page.locator('[data-action="logo-read"]:not([disabled])').waitFor();};
  try{
   await page.goto(origin);await page.locator('[data-sign-in-logo]').waitFor();assert(!(await page.locator('[data-sign-in-logo]').getAttribute('src'))!.startsWith('data:'));
   await page.locator('#admin-login').fill('02ABC');
   const firstRead=page.waitForResponse(response=>response.url().endsWith('/api/web-logo'));releaseLogo();await firstRead;
   await page.evaluate(()=>new Promise<void>(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
   assert.equal(await page.locator('#admin-login').inputValue(),'02ABC','Late logo load preserves a code being typed');
   await login();await display();
   const header=await page.locator('body>header img').first().getAttribute('src');
   for(const type of ['image/png','image/webp']){
    const bytes=await page.evaluate(async type=>{const canvas=document.createElement('canvas');canvas.width=240;canvas.height=64;const ctx=canvas.getContext('2d')!;ctx.fillStyle='#f15a2c';ctx.fillRect(0,0,160,64);ctx.fillStyle='#ffffff';ctx.fillRect(160,16,80,32);const blob=await new Promise<Blob>(done=>canvas.toBlob(b=>done(b!),type,1));return [...new Uint8Array(await blob.arrayBuffer())];},type);
    console.log(engine,width,type,bytes.length,type==='image/png'?checkLogoPng(Uint8Array.from(bytes)):checkLogoWebp(Uint8Array.from(bytes)));
    await page.locator('#logo-file').setInputFiles({name:'logo.'+(type==='image/png'?'png':'webp'),mimeType:type,buffer:Buffer.from(bytes)});
    await page.locator('[data-action="logo-save"]:not([disabled])').waitFor();
    const before=puts;await save();assert.equal(puts,before+1);assert.equal(decodeLogo(logo).width,240);assert.equal(decodeLogo(logo).height,64);
    assert.equal(await page.locator('body>header img').first().getAttribute('src'),header,'Workspace branding stays Advatek');
    // Make the next source different so Save remains meaningful.
    if(type==='image/png'){await page.locator('[data-action="logo-remove"]').click();await save();}
   }
   await page.getByRole('complementary',{name:'Interactive panel preview'}).locator(':scope:not([data-preview-pending])').waitFor();
   const screen=page.getByLabel('480 by 480 touchscreen preview');
   assert.equal(await screen.locator('img[src^="data:image/png"]').count(),1,'Saved Cues header uses the custom pixels');
   await screen.screenshot({path:output+'/'+engine+'-'+width+'-cues.png'});
   const before=puts;
   for(const file of [
    {name:'large.webp',mimeType:'image/webp',buffer:Buffer.alloc(32769)},
    {name:'bad.webp',mimeType:'image/webp',buffer:Buffer.from('RIFFinvalid')},
    {name:'bad.svg',mimeType:'image/svg+xml',buffer:Buffer.from('<svg/>')}
   ]){await page.locator('#logo-file').setInputFiles(file);await page.getByRole('alert').filter({hasText:'static PNG or WebP'}).waitFor();assert.equal(puts,before);}
   await page.locator('[data-action="admin-logout"]').click();
   assert((await page.locator('[data-sign-in-logo]').getAttribute('src'))!.startsWith('data:image/png'));
   await page.screenshot({path:output+'/'+engine+'-'+width+'-login.png'});
   await page.reload();await page.locator('[data-sign-in-logo][src^="data:"]').waitFor();await login();await display();
   failWrite=true;await page.locator('[data-action="logo-remove"]').click();await save();
   await page.getByRole('alert').filter({hasText:'Logo save unconfirmed'}).waitFor();assert(await page.locator('[data-action="logo-save"]').isDisabled());
   failWrite=false;await page.locator('[data-action="logo-read"]').click();await page.locator('[data-action="logo-upload"]:not([disabled])').waitFor();
   await page.locator('[data-action="logo-remove"]').click();await save();assert.equal(decodeLogo(logo).width,0);
   assert.equal(await screen.locator('img[src^="data:"]').count(),0);
   for(const language of ['fr','es']){
    await page.locator('header details summary').click();await page.locator('header [data-language="'+language+'"]').click();
    await page.waitForFunction(code=>document.documentElement.lang===code,language);
    assert.equal(await page.getByText('Static PNG or WebP, up to 240 × 64 pixels and 32 KiB. Transparent background recommended. Processed limit: 16 KiB.',{exact:true}).count(),0);
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth),'Translated logo card does not overflow');
    await page.locator('[data-action="logo-upload"]').scrollIntoViewIfNeeded();
    await page.screenshot({path:output+'/'+engine+'-'+width+'-'+language+'-display.png'});
   }
   assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);
   reports.push({engine,width,puts,passed:true});console.log(JSON.stringify(reports.at(-1)));
  }catch(error){await page.screenshot({path:output+'/'+engine+'-'+width+'-failure.png'});await writeFile(output+'/'+engine+'-'+width+'-failure.txt',await page.locator('body').innerText());throw error;}
  finally{await context.close();await writeFile(output+'/report.json',JSON.stringify(reports,null,2));}
 }}finally{await browser.close();}
}
