// Host-only preview. Intercept every asset request; no panel or network services.
import assert from 'node:assert/strict';
import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {resolve,extname} from 'node:path';
import {chromium} from 'playwright';
import model from '../mock/model.ts';
const assets=resolve(process.env.ADVATEK_HOST_ASSET_DIR??'dist/web');
const output=resolve(process.env.ADVATEK_PREVIEW_ARTIFACT_DIR??'.local/identify-preview-'+Date.now());
const origin='http://127.0.0.1:18791'; // Secure-context semantics for the host-only Web Crypto verifier.
await mkdir(output,{recursive:true});
const browser=await chromium.launch(),results:object[]=[];
try{for(const accent of ['#F15A2C','#3564C8']){
 const context=await browser.newContext({viewport:{width:1440,height:1100},serviceWorkers:'block'});
 const config=model.factoryDefaults();config.palette.accent=accent;
 const saved=model.backup(config,model.networkDefaults());
 await context.addInitScript(value=>localStorage.setItem('advatek-touch-offline-mock-v1',JSON.stringify({...value,adminInitial:true,initialAdminCode:'000000'})),saved);
 const errors:string[]=[],unexpected:string[]=[];
 await context.route('**/*',async route=>{
  const url=new URL(route.request().url());
  if(url.origin!==origin||url.pathname.startsWith('/api/')){unexpected.push(route.request().url());return route.abort();}
  const file=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!file.includes('..'));
  return route.fulfill({body:await readFile(resolve(assets,file)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp','.svg':'image/svg+xml','.woff2':'font/woff2'} as Record<string,string>)[extname(file)]??'text/plain'});
 });
 const page=await context.newPage();page.setDefaultTimeout(15000);page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.goto(origin);await page.locator('#admin-login:not([disabled])').fill('000000');await page.locator('[data-action="admin-login"]').click();
  const identify=page.locator('[data-action="identify-panel"]');await identify.waitFor();await identify.click();
  const effect=page.locator('.p-identify');await effect.waitFor();
  assert.equal(await effect.getByText('Lighting is unchanged.',{exact:true}).count(),0);
  const colour=await effect.locator('.p-identify-copy').evaluate(el=>getComputedStyle(el,'::before').backgroundColor);
  assert.equal(colour,accent==='#F15A2C'?'rgb(241, 90, 44)':'rgb(53, 100, 200)');
  await page.waitForTimeout(500);await page.locator('#panel-screen').screenshot({path:output+'/'+accent.slice(1)+'.png'});
  assert.equal(await effect.evaluate(el=>getComputedStyle(el).width),'480px');
  const original=await effect.elementHandle();assert(original);
  await page.waitForTimeout(1200);await identify.click();
  await page.getByText('Identification is already running.',{exact:true}).waitFor();
  assert(await original.evaluate(el=>el.isConnected),'A busy request must retain the same animated surface');
  await effect.waitFor({state:'detached',timeout:10000});assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);
  results.push({accent,colour,errors,unexpected});
 }finally{await context.close();}
}}finally{await browser.close();}
await writeFile(output+'/results.json',JSON.stringify(results,null,2)+'\n');console.log(JSON.stringify(results));
