// Optional host tool. Captures only disposable offline example data.
const {chromium}=(require(process.env.PLAYWRIGHT_MODULE || 'playwright') as typeof import('playwright'));
const {readFileSync,writeFileSync}=(require('node:fs') as typeof import('node:fs'));
const {createHash}=(require('node:crypto') as typeof import('node:crypto'));
const {resolve}=(require('node:path') as typeof import('node:path'));
const base=process.env.MOCK_URL||'http://127.0.0.1:4173';
if(!['127.0.0.1','localhost','[::1]'].includes(new URL(base).hostname))throw Error('Capture only the loopback offline mock.');
(async()=>{
 const browser=await chromium.launch({headless:true});
 try{
  const context=await browser.newContext({viewport:{width:1440,height:1400},deviceScaleFactor:1,reducedMotion:'reduce'}),page=await context.newPage();
  page.on('request',r=>{if(!r.url().startsWith('data:')&&new URL(r.url()).origin!==new URL(base).origin)throw Error('Unexpected capture request');});
  await page.goto(base+'/simulator.html');await page.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));
  await page.locator('[data-action="reset"]').click();await page.locator('[data-action="reset-confirm"]').click();
  const capture=async(selector: string,name: string)=>{await page.locator(selector).screenshot({path:resolve('docs/assets/guide',name)});};
  await capture('#panel-screen','panel-cues.png');
  await page.locator('[data-action="panel-tab"][data-id="colour"]').click();
  await page.locator('#panel-target').selectOption('facade');
  await capture('#panel-screen','panel-colour.png');
  await page.goto(base+'/index.html');await page.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));
  await page.locator('#admin-login').fill('0000');await page.locator('#web-access [data-action="admin-login"]').click();
  await page.waitForFunction(()=>window.TouchMock!.snapshot().admin.authorized);
  await page.locator('#sidebar [data-action="section"][data-id="pages"]').click();
  await capture('.card:has([data-field="cue-label"])','web-pages.png');
  await page.locator('#sidebar [data-action="section"][data-id="network"]').click();
  await page.locator('[data-network="mode"]').selectOption('static');
  await page.locator('[data-network="mode"]').locator('xpath=ancestor::div[@class="card"][1]').screenshot({path:resolve('docs/assets/guide/web-network.png')});
  const files=['panel-cues.png','panel-colour.png','web-pages.png','web-network.png'];
  writeFileSync('docs-site/captures.json',JSON.stringify({kind:'Offline example screenshots, not hardware',sourceFiles:['mock/app.ts','../../installer/workspace.css','mock/styles.css','mock/model.ts','mock/model-policy.ts'].map(file=>({file,sha256:createHash('sha256').update(readFileSync(file)).digest('hex')})),images:files.map(file=>({file,sha256:createHash('sha256').update(readFileSync(resolve('docs/assets/guide',file))).digest('hex')}))},null,2)+'\n');
  console.log('Captured '+files.length+' offline guide images. No output action was issued.');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
