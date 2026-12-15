import {installedFixtureOrigin} from './installed-fixture-origin.ts';
// All requests are intercepted. No device, USB port or controller is contacted.
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';
const assets=resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device');
const output=process.env.ADVATEK_IDENTIFY_ARTIFACT_DIR??'.local/identify-browser-'+Date.now();
await mkdir(output,{recursive:true});
const origin=installedFixtureOrigin,reports:object[]=[];
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{for(const width of [390,1440]){
  const context=await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
  const errors:string[]=[],unexpected:string[]=[];
  const profile={schemaVersion:15,language:'en-US',interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:95,idleMinutes:0,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:false,colourPageEnabled:true,
   controllers:[],groups:[],pages:model.defaults().pages.slice(0,1).map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}))}))};
  let posts=0,status=202,release: (()=>void)|null=null,hold=false;
  await context.route('**/*',async route=>{
   const request=route.request(),url=new URL(request.url());
   if(url.origin!==origin){unexpected.push(request.url());return route.abort();}
   if(url.pathname==='/api/identify'){
    ++posts;assert.equal(request.method(),'POST');assert.equal(request.postData(),null);
    assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
    assert.equal(request.headers()['x-advatek-profile'],'1');
    if(hold)await new Promise<void>(done=>{release=done;});
    return route.fulfill({status,body:status===202?'Identification requested':'Synthetic refusal'}).catch(()=>{});
   }
   if(url.pathname==='/api/interface-accent')return route.fulfill({body:profile.interfaceAccent});
   if(url.pathname==='/api/web-logo')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
   if(url.pathname==='/api/profile'&&request.method()==='GET')return route.fulfill({json:profile});
   if(url.pathname==='/api/observations'&&request.method()==='GET')return route.fulfill({json:{revision:7,missingCueSlots:[],controllers:[]}});
   if(url.pathname.startsWith('/api/')){unexpected.push(request.method()+' '+url.pathname);return route.abort();}
   const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
   return route.fulfill({body:await readFile(resolve(assets,file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(file)]??'text/plain'});
  });
  const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',e=>errors.push(e.message));
  const button=page.locator('[data-action="identify-panel"]');
  const login=async()=>{await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();};
  try{
   await page.goto(origin);await login();await button.waitFor();assert.equal(posts,0);
   hold=true;await button.click();await page.waitForFunction(()=>document.querySelector<HTMLButtonElement>('[data-action="identify-panel"]')?.disabled);
   assert.equal(posts,1);while(!release)await page.waitForTimeout(10);(release as ()=>void)();hold=false;
   await page.getByRole('status').filter({hasText:'Identification requested.'}).waitFor();
   await page.screenshot({path:output+'/'+engine+'-'+width+'-requested.png',fullPage:true});
   for(const [code,message]of [[409,'already running'],[503,'Panel display unavailable.'],[500,'Identification unconfirmed']] as const){
    status=code;const before=posts;await button.click();await page.getByRole('alert').filter({hasText:message}).waitFor();assert.equal(posts,before+1);
   }
   status=202;
   for(const language of ['fr','es']){
    await page.locator('header details summary').click();await page.locator('header [data-language="'+language+'"]').click();
    await page.waitForFunction(code=>document.documentElement.lang===code,language);
    assert.match(await button.innerText(),language==='fr'?/Identifier/:/Identificar/);
   }
   await page.locator('header details summary').click();await page.locator('header [data-language="en-US"]').click();
   status=401;await button.click();await page.locator('body[data-authorized="false"]').waitFor();
   await page.getByRole('alert').filter({hasText:'Admin session expired. Sign in again.'}).waitFor();
   const before=posts;await page.reload();await login();await button.waitFor();assert.equal(posts,before);
   assert.deepEqual(unexpected,[]);assert.deepEqual(errors,[]);
   reports.push({engine,width,posts,errors,unexpected});
  }finally{if(release)(release as ()=>void)();await context.close();}
 }}finally{await browser.close();}
}
await writeFile(output+'/results.json',JSON.stringify(reports,null,2)+'\n');console.log(JSON.stringify(reports));
