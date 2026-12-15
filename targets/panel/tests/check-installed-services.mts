import {installedFixtureOrigin} from './installed-fixture-origin.ts';
// Every request is intercepted. No USB, controller, NTP server or panel access.
import assert from 'node:assert/strict';
import {mkdir,readFile,writeFile} from 'node:fs/promises';
import {extname,resolve} from 'node:path';
import {chromium,firefox,webkit} from 'playwright';
import model from '../mock/model.ts';
const assets=resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device');
const output=resolve(process.env.ADVATEK_SERVICES_ARTIFACT_DIR??'.local/services-browser-'+Date.now());
await mkdir(output,{recursive:true});
const origin=installedFixtureOrigin,reports:object[]=[];
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{for(const width of [390,1440]){
  const context=await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
  const errors:string[]=[],unexpected:string[]=[];
  const profile={schemaVersion:15,language:'en-US',interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:95,idleMinutes:0,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:false,colourPageEnabled:true,controllers:[],groups:[],
   pages:model.defaults().pages.slice(0,1).map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}))}))};
  let saved={revision:1,transport:'http',ntpEnabled:false,ntpServer:'pool.ntp.org',httpsAvailable:true,ntpStatus:'off'},reads=0,writes=0,reject=0;
  await context.route('**/*',async route=>{
   const request=route.request(),url=new URL(request.url());
   if(url.origin!==origin){unexpected.push(request.url());return route.abort();}
   if(url.pathname==='/api/interface-accent')return route.fulfill({body:profile.interfaceAccent});
   if(url.pathname==='/api/web-logo')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
   if(url.pathname==='/api/profile'&&request.method()==='GET')return route.fulfill({json:profile,headers:{'X-Advatek-Services':'1'}});
   if(url.pathname==='/api/observations')return route.fulfill({json:{revision:7,missingCueSlots:[],controllers:[]}});
   if(url.pathname==='/api/services'){
    assert.equal(request.headers().authorization,'Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'));
    assert.equal(request.headers()['x-advatek-profile'],'1');
    if(request.method()==='GET'){++reads;return route.fulfill({json:saved});}
    ++writes;assert.equal(request.method(),'PUT');const value:unknown=request.postDataJSON();assert(value&&typeof value==='object');
    assert.deepEqual(Object.keys(value).sort(),['ntpEnabled','ntpServer','revision','transport']);
    if(reject)return route.fulfill({status:reject,body:'Synthetic refusal'});
    const change=request.postDataJSON() as {revision:number;transport:string;ntpEnabled:boolean;ntpServer:string};assert.equal(change.revision,saved.revision);
    saved={...saved,...change,revision:saved.revision+1,ntpStatus:change.ntpEnabled?'waiting':'off'};
    return route.fulfill({json:saved});
   }
   if(url.pathname.startsWith('/api/')){unexpected.push(request.method()+' '+url.pathname);return route.abort();}
   const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
   return route.fulfill({body:await readFile(resolve(assets,file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(file)]??'text/plain'});
  });
  const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',e=>errors.push(e.message));
  const login=async()=>{await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();await page.locator('body[data-authorized="true"]').waitFor();await page.getByRole('button',{name:'Network',exact:true}).click();};
  const read=page.locator('[data-action="services-read"]'),save=page.locator('[data-action="services-save"]'),ntp=page.locator('[data-services="ntpEnabled"]'),server=page.locator('[data-services="ntpServer"]'),transport=page.locator('[data-services="transport"]');
  try{
   await page.goto(origin);await login();await read.waitFor();assert.equal(reads,0);assert.equal(writes,0);
   await read.click();await server.waitFor();assert.equal(await transport.inputValue(),'http');assert.equal(await ntp.isChecked(),false);
   await page.screenshot({path:output+'/'+engine+'-'+width+'-defaults.png',fullPage:true});
   await ntp.check();await server.fill('clock.local');assert.equal(writes,0);await save.click();await page.waitForFunction(()=>!document.querySelector<HTMLButtonElement>('[data-action="services-save"]')?.disabled);
   assert.equal(writes,1);assert.equal(saved.ntpEnabled,true);assert.equal(saved.ntpServer,'clock.local');assert.equal(saved.transport,'http');
   await page.reload();await login();await read.click();await server.waitFor();assert.equal(await server.inputValue(),'clock.local');assert(await ntp.isChecked());
   await ntp.uncheck();await transport.selectOption('https');await save.click();await page.waitForFunction(()=>!document.querySelector<HTMLButtonElement>('[data-action="services-save"]')?.disabled);
   assert.equal(saved.transport,'https');assert.equal(saved.ntpEnabled,false);assert.equal(writes,2);
   await transport.selectOption('http');reject=409;await save.click();await page.getByRole('alert').filter({hasText:'Settings unconfirmed.'}).waitFor();assert(await save.isDisabled());assert.equal(saved.transport,'https');assert.equal(writes,3);
   reject=0;await read.click();await page.waitForFunction(()=>!document.querySelector<HTMLButtonElement>('[data-action="services-save"]')?.disabled);assert.equal(await transport.inputValue(),'https');
   await server.fill('http://bad');await save.click();await page.getByRole('alert').filter({hasText:'Use an IPv4 address or DNS hostname.'}).waitFor();assert.equal(writes,3);
   for(const language of ['fr','es']){
    await page.locator('header details summary').click();await page.locator('header [data-language="'+language+'"]').click();await page.waitForFunction(code=>document.documentElement.lang===code,language);
    assert.equal(await server.inputValue(),'http://bad');assert(await page.locator('[data-action="services-read"]').isVisible());
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
   }
   await page.locator('header details summary').click();await page.locator('header [data-language="en-US"]').click();
   await server.fill('clock.local');reject=401;await save.click();await page.locator('body[data-authorized="false"]').waitFor();assert.equal(writes,4);
   assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);reports.push({engine,width,reads,writes,errors,unexpected});
  }finally{await context.close();}
 }}finally{await browser.close();}
}
await writeFile(output+'/results.json',JSON.stringify(reports,null,2)+'\n');console.log(JSON.stringify(reports));
