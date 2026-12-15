import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {resolve, extname} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';

const origin=installedFixtureOrigin;
for (const [engine, launcher] of Object.entries({chromium,firefox,webkit})) {
 const browser=await launcher.launch();
 try { for (const width of [1440,390]) {
  const context=await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
  const page=await context.newPage();page.setDefaultTimeout(10000);
  const errors:string[]=[],unexpected:string[]=[],reads:string[]=[];
  let counts=[3,4,5];
  const controllers=counts.map((_,i)=>({mac:'02ABCDEF000'+(i+1),ip:'192.0.2.'+(44+i),model:'Head '+(i+1),whiteOrder:i===1?'cool-warm':'warm-cool'}));
  const profile={schemaVersion:13,revision:4,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
   controllers,groups:[{id:'mixed',name:'Mixed heads',members:controllers.map(c=>c.mac)}],
   pages:[{id:'main',name:'Main cues',cues:[{id:'cue-0123456789abcdef',label:'Mixed colour',visible:true,icon:'play',accent:'#F15A2C',accentMode:'theme',playback:null,
    groupPlayback:{group:'mixed',kind:'colour',loop:false,mediaType:null,files:null,colour:{pixelType:'Head 5',channels:5,whiteMode:'raw',values:[1,2,3,40,180]}}}]}]};
  page.on('pageerror',error=>errors.push(error.message));
  await context.route('**/*',async route=>{
   const request=route.request(),url=new URL(request.url());
   if(url.origin!==origin){unexpected.push(request.url());return route.abort();}
   if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
   if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
   if(url.pathname==='/api/profile'&&request.method()==='GET')return route.fulfill({json:profile});
   if(url.pathname==='/api/observations')return route.fulfill({status:503,body:'Synthetic unavailable'});
   if(url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
    const mac=request.headers()['x-advatek-controller'];const index=controllers.findIndex(c=>c.mac===mac);assert(index>=0);
    assert.equal(request.headers()['x-advatek-revision'],'4');
    if(request.headers()['x-advatek-colour-layout']==='1'){
     assert.equal(request.postData(),'fixture-operator');reads.push(mac);
     return route.fulfill({json:{pixelType:'Head '+counts[index],channels:counts[index],playbackEnabled:false}});
    }
    return route.fulfill({json:{apiMinor:9,catalogue:'complete',files:[],status:null,playbackEnabled:false}});
   }
   if(url.pathname.startsWith('/api/')||request.method()!=='GET'){unexpected.push(request.method()+' '+url.pathname);return route.abort();}
   const path=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!path.includes('..'));
   return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_PANEL_ASSET_DIR??'dist/device',path)),contentType:
    ({'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'} as Record<string,string>)[extname(path)]??'application/octet-stream'});
  });
  try {
   await page.goto(origin); await page.waitForFunction(()=>!document.getElementById('editor')?.inert);await page.locator('#admin-login').fill('123456');await page.locator('[data-action="admin-login"]').click();
   await page.locator('body[data-authorized="true"]').waitFor();await page.getByRole('button',{name:'Panel pages',exact:true}).click();
   await page.locator('[data-action="select-cue"][data-id="cue-0123456789abcdef"]').click();
   const picker=page.locator('[data-installed-cue-colour="web"]'),use=picker.getByRole('button',{name:'Use colour',exact:true});
   const read=async()=>{
    reads.length=0;await picker.getByRole('button',{name:'Read pixel layout',exact:true}).click();
    const dialog=page.locator('[data-installed-cue-colour-dialog]');await dialog.locator('[data-colour-password]').fill('fixture-operator');
    await dialog.getByRole('button',{name:'Read controller',exact:true}).click();
   };
   assert.equal(await use.isDisabled(),true);assert.equal(await picker.locator('[data-installed-channel]').count(),3);
   for(const channels of [[3,4,5],[3,3,3],[3,4,4],[3,5,5]]){
    counts=channels;await read();await picker.getByText('Preview only. Use colour, then save the cue.',{exact:false}).waitFor();
    assert.deepEqual(reads,controllers.map(c=>c.mac));assert.equal(await picker.locator('[data-installed-channel]').count(),Math.max(...channels));
    if(channels.join()==='3,5,5'){
     await picker.getByLabel('Web Warm white channel',{exact:true}).waitFor();
     await picker.getByLabel('Web Cold white channel',{exact:true}).waitFor();
     assert.equal(await picker.getByLabel('Web Warm white (W) channel',{exact:true}).count(),0);
    }
    assert.equal(await use.isEnabled(),true);await use.click();
   }
   counts=[3,4,6];await read();await picker.getByText('Controller response invalid. Verify it in PixLites.',{exact:false}).waitFor();
   assert.equal(await use.isDisabled(),true);assert.equal(await picker.getByLabel('Web Red channel',{exact:true}).isEnabled(),true);
   assert.deepEqual(unexpected,[]);assert.deepEqual(errors,[]);
   console.log(`${engine} ${width}: group picker reads every member, covers RGB/RGBW/RGBWX, rejects unknown layout and remains preview-only.`);
  } finally {await context.close();}
 }} finally {await browser.close();}
}
