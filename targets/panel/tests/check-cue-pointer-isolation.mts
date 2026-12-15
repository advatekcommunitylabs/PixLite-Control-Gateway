import assert from 'node:assert/strict';
import {mkdir,writeFile} from 'node:fs/promises';
import {chromium,firefox,webkit} from 'playwright';
import {preview} from 'vite';
import type {} from '../mock/types.ts';
const output=process.env.ADVATEK_POINTER_ARTIFACT_DIR??'.local/swipe-pointer-'+Date.now();await mkdir(output,{recursive:true});
const server=await preview({configFile:'vite.config.mts',mode:'production',preview:{host:'127.0.0.1',port:0,strictPort:true,open:false}});
const address=server.httpServer.address();assert(address&&typeof address!=='string');const origin='http://127.0.0.1:'+address.port,reports:object[]=[];
try{for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();try{for(const width of [390,1440]){
  const context=await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'no-preference'}),errors:string[]=[];
  try{
   await context.route('**/*',route=>{const url=new URL(route.request().url());if(url.origin!==origin&&!['data:','blob:'].includes(url.protocol))throw Error('External request');return route.continue();});
   const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',error=>errors.push(error.message));await page.goto(origin+'/simulator.html');
   const reset=async()=>{await page.locator('[data-action="reset"]').click();await page.locator('[data-action="reset-confirm"]').click();await page.locator('[data-action="cue"][data-id="facade-cue"]').waitFor();};
   const state=()=>page.evaluate(()=>{const s=window.TouchMock!.snapshot();return {runtime:JSON.stringify(s.runtime),result:s.lastResult,busy:s.busy.length,title:document.querySelector('#panel-screen .p-header h3')!.textContent};});
   const position=async()=>{await page.locator('#panel-screen').scrollIntoViewIfNeeded();const box=await page.locator('#panel-screen').boundingBox();assert(box);return {x:box.x+130*box.width/480,y:box.y+156*box.width/480,scale:box.width/480};};
   await reset();let before=await state(),p=await position();
   await page.mouse.move(p.x,p.y);await page.mouse.down();
   await page.evaluate(()=>new Promise<void>(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))));
   assert.equal(await page.locator('#panel-screen [data-action="cue"]').first().evaluate(el=>getComputedStyle(el).boxShadow),'none','Undecided contact has no orange selection shadow');
   await page.mouse.move(p.x+180*p.scale,p.y,{steps:8});await page.mouse.up();let after=await state();
   assert.notEqual(after.title,before.title);assert.equal(after.runtime,before.runtime);assert.equal(after.result,null);
   p=await position();await page.mouse.move(p.x,p.y);await page.mouse.down();await page.mouse.move(p.x-105*p.scale,p.y,{steps:6});await page.mouse.up();after=await state();
   assert.equal(after.title,before.title);assert.equal(after.runtime,before.runtime);assert.equal(after.result,null);
   for(const kind of ['short','vertical','return','slow']){
    await reset();before=await state();p=await position();await page.mouse.move(p.x,p.y);await page.mouse.down();
    if(kind==='vertical')await page.mouse.move(p.x,p.y+90*p.scale,{steps:6});
    else if(kind==='return'){await page.mouse.move(p.x+90*p.scale,p.y,{steps:6});await page.mouse.move(p.x,p.y,{steps:6});}
    else{await page.mouse.move(p.x+(kind==='short'?30:90)*p.scale,p.y,{steps:6});if(kind==='slow')await new Promise(resolve=>setTimeout(resolve,1100));}
    await page.mouse.up();after=await state();assert.equal(after.title,before.title,kind+' does not change page');assert.equal(after.runtime,before.runtime,kind+' sends no output');assert.equal(after.result,null);
   }
   // The next genuine tap must work immediately after an abandoned drag.
   await page.locator('[data-action="cue"][data-id="facade-cue"]').click();await page.waitForFunction(()=>!!window.TouchMock!.snapshot().lastResult&&!window.TouchMock!.snapshot().busy.length);
   assert((await state()).result);assert.deepEqual(errors,[]);reports.push({engine,width,drags:6,pressedSelectionShadow:false,tapAfterDrag:true,passed:true});
  } catch (error) {
   // A stalled renderer can time out during capture as well. Retain the
   // original interaction failure, including which engine and viewport ran.
   const page=context.pages()[0],prefix=output+'/'+engine+'-'+width;
   console.error(engine,width,error);
   if(page) await Promise.allSettled([
    page.screenshot({path:prefix+'.png'}),
    page.locator('body').innerText().then(text=>writeFile(prefix+'.txt',text)),
   ]);
   throw error;
  }
  finally{await context.close();}
 }}finally{await browser.close();}
}}finally{await server.close();}
await writeFile(output+'/report.json',JSON.stringify(reports,null,2));console.log('Real pointer swipe isolation passed 36 drags, pressed styling and six immediate deliberate taps across three engines and two viewports.');
