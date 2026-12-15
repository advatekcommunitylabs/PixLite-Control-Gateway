import type { Page, BrowserType, LaunchOptions } from 'playwright';
interface Counts {layouts:number;simulatorLayouts:number;interactions:number}
interface BrowserResult extends Counts {name:string;build:string;version:string;errors:string[]}
type Failure = {name:string;build:string;error:string} | {name:string;build:string;locale:string;width:number;height:number;preview:boolean;route:string;problems:string[]};
// Host-only browser regression runner. The development Playwright driver uses
// separately installed browsers; neither is added to embedded assets.
const { chromium, firefox, webkit } = (require(process.env.PLAYWRIGHT_MODULE || 'playwright') as typeof import('playwright'));
const assert: typeof import('node:assert/strict') = require('node:assert/strict');
const fs = (require('node:fs') as typeof import('node:fs'));
const path = (require('node:path') as typeof import('node:path'));
const host = process.env.MOCK_URL || 'http://127.0.0.1:4173';
const embedded = process.env.DEVICE_URL || 'http://127.0.0.1:4174';
for (const url of [host, embedded]) assert.ok(['localhost','127.0.0.1','[::1]'].includes(new URL(url).hostname), 'Use disposable loopback previews only');
const sizes = [[320,568],[360,640],[390,844],[430,932],[568,320],[640,360],[844,390],[932,430],[768,1024],[1024,768],[1440,900]];
const routes = ['overview','devices','groups','pages','display','visibility','controls','protection','network','backup','firmware','diagnostics'];
const definitions: Record<string, [BrowserType, LaunchOptions]> = {chromium:[chromium,{}],firefox:[firefox,{}],webkit:[webkit,{}],chrome:[chromium,{channel:'chrome'}],edge:[chromium,{channel:'msedge'}]};
const names = (process.env.BROWSERS || 'chromium,firefox,webkit').split(',');
const interactionsOnly=process.env.RESPONSIVE_INTERACTIONS_ONLY==='1';
const directory = path.resolve('.local/responsive'); fs.mkdirSync(directory,{recursive:true});
const reportFile=path.join(directory,interactionsOnly?'report-interactions.json':'report.json');
const report = {mode:interactionsOnly?'interactions':'full',sizes,routes,languages:['en-US','fr','es'],results:[] as BrowserResult[],failures:[] as Failure[]};
const key = 'advatek-touch-offline-mock-v1';
const tick = (page: Page) => page.waitForTimeout(40);
async function language(page: Page, locale: string) {
 if (await page.evaluate(l=>document.documentElement.lang===l,locale)) return;
 await page.locator('header details summary').click();
 await page.locator(`[data-language="${locale}"][data-language-source="header"]`).click();
 await page.waitForFunction(l=>document.documentElement.lang===l&&!document.querySelector<HTMLButtonElement>('[data-language-source="header"]')!.disabled,locale);
}
async function section(page: Page, id: string, name: string) {
 // WebKit limits history mutations. Keep automated navigation below that quota.
 if(name==='webkit')await page.waitForTimeout(125);
 await page.evaluate(id=>document.querySelector<HTMLButtonElement>(`[data-action="section"][data-id="${id}"]`)!.click(),id);
}
async function signIn(page: Page) {
 await page.locator('#admin-login').fill('0000');
 await page.locator('[data-action="admin-login"]').click();
 await page.waitForFunction(()=>document.body.dataset.authorized==='true');
}
async function simulator(page: Page, name: string, result: Counts){
 for(const locale of report.languages){
  await language(page,locale);
  for(const [width,height]of sizes){
   await page.setViewportSize({width,height});await tick(page);
   assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1),`${name}: Simulator overflow at ${width}x${height}`);
   result.simulatorLayouts++;
  }
 }
}
async function preview(page: Page, open: boolean) {
 if(await page.evaluate(()=>document.body.dataset.preview==='true')!==open)await page.locator('header [data-action="toggle-preview"]').click();
 await tick(page);
}
async function matrix(page: Page, name: string, build: string, result: Counts) {
 for(const locale of report.languages){
  await language(page,locale);
  for(const [width,height]of sizes){
   await page.setViewportSize({width,height});
   for(const open of [false,true]){
    await preview(page,open);
    for(const route of routes){
     await section(page,route,name);
     const problems=await page.evaluate(({open})=>{
      const issues=[],editor=document.querySelector<HTMLElement>('section[data-section]')!;
      const visible=(e: Element)=>{const b=e.getBoundingClientRect(),s=getComputedStyle(e);return b.width>0&&b.height>0&&s.visibility!=='hidden'&&s.display!=='none'};
      if(document.documentElement.scrollWidth>innerWidth+1)issues.push('Document overflows horizontally');
      if(editor.getBoundingClientRect().width<Math.min(260,innerWidth-40))issues.push('Editor occupies a narrow navigation column');
      for(const b of editor.querySelectorAll<HTMLElement>('button'))if(visible(b)&&b.scrollWidth>b.clientWidth+2)issues.push('Clipped button: '+b.textContent!.slice(0,70));
      const footer=document.querySelector<HTMLElement>('body>div:has([data-action="save"])')!;
      if(parseFloat(getComputedStyle(document.body).paddingBottom)+1<footer.getBoundingClientRect().height)issues.push('Footer obscures end of document');
      if(open){const panel=document.querySelector<HTMLElement>('main>aside [aria-label][style*="transform"]')!,aside=document.querySelector<HTMLElement>('main>aside')!;
       if(panel.offsetWidth!==480||panel.offsetHeight!==480)issues.push('Panel logical dimensions changed');
       const b=panel.getBoundingClientRect();if(b.left< -1||b.right>innerWidth+1)issues.push('Preview overflows viewport');
       if(aside.getBoundingClientRect().width<1||b.width<1)issues.push('Preview collapsed');
      }
      return issues;
     },{open});
     result.layouts++;
     if(problems.length)report.failures.push({name,build,locale,width,height,preview:open,route,problems});
    }
   }
  }
  console.log(name,build,locale,'layout sweep complete');
 }
}
async function interactions(page: Page, name: string, build: string, result: Counts) {
 await preview(page,false);
 for(const [width,height]of [[390,844],[844,390]]){
  await page.setViewportSize({width,height});
  for(const route of routes){
   if(name==='webkit')await page.waitForTimeout(125);
   await page.locator(`nav [data-action="section"][data-id="${route}"]`).click();
   assert.equal(await page.locator('section[data-section]').getAttribute('data-section'),route);
   result.interactions++;
  }
 }
 for(const locale of report.languages){
  await language(page,locale);
  for(const [width,height]of [[320,568],[568,320]]){
   await page.setViewportSize({width,height});
   await section(page,'diagnostics',name);
   await page.locator('[data-action="restart-pixlite"]').click();
   await tick(page);
   const fit=await page.locator('dialog[open]').evaluate(d=>{const b=d.getBoundingClientRect();return b.top>=0&&b.bottom<=innerHeight+1&&b.left>=0&&b.right<=innerWidth+1});
   assert.ok(fit,`${name} ${build} ${locale}: restart dialog bounds`);
   await page.locator('dialog [data-action="cancel-protected"]').click();result.interactions++;
   await section(page,'network',name);
   await page.locator('[data-network="mode"]').selectOption('static');
   await page.locator('[data-network="ip"]').fill('192.0.2.60');
   await page.locator('[data-network="mask"]').fill('255.255.255.0');
   await page.locator('[data-action="network-apply"]').click();
   await page.locator('dialog[open] [data-action="network-rollback"]').click();result.interactions++;
   await page.locator('[data-network="mode"]').selectOption('static');
   await page.locator('[data-network="ip"]').fill('192.0.2.60.....');
   await page.locator('[data-action="network-apply"]').click();
   assert.equal(await page.locator('dialog[open]').count(),0,'Invalid address must not open confirmation');result.interactions++;
   // Rotate a real, unsaved input and verify the value survives.
   await page.setViewportSize({width:height,height:width});
   assert.equal(await page.locator('[data-network="ip"]').inputValue(),'192.0.2.60.....');result.interactions++;
   await page.locator('[data-network="mode"]').selectOption('dhcp');
   await section(page,'display',name);
   const durations=await page.locator('[data-lock="autoLock"] option').allTextContents();
   assert.equal(durations[1],locale==='fr'?'30 secondes':locale==='es'?'30 segundos':'30 seconds');
   assert.equal(durations[3],locale==='es'?'2 minutos':'2 minutes');result.interactions++;
   await section(page,'devices',name);
   const assignments=await page.locator('[data-white-order="facade"] option').allTextContents();
   assert.equal(assignments[1],locale==='fr'?'RGBCCT : W chaud, X froid':locale==='es'?'RGBCCT: W cálido, X frío':'RGBCCT: W warm, X cool');result.interactions++;
  }
 }
 await language(page,'en-US');await page.setViewportSize({width:390,height:844});
 await section(page,'controls',name);await preview(page,true);
 await page.locator('[data-action="panel-tab"][data-id="more"]').click();
 await page.locator('[data-action="panel-admin"]').click();
 await page.locator('[data-action="local-language"]').click();
 assert.equal(await page.locator('[data-language-source="panel"][aria-checked="true"]').count(),1);
 await page.locator('[data-language="fr"][data-language-source="panel"]').click();
 await page.waitForFunction(()=>document.documentElement.lang==='fr');result.interactions++;
 await page.screenshot({path:path.join(directory,name+'-'+build+'-portrait.png'),fullPage:true});
 await page.setViewportSize({width:844,height:390});await tick(page);
 await page.screenshot({path:path.join(directory,name+'-'+build+'-landscape.png'),fullPage:true});
}
(async()=>{
 for(const name of names){
  assert.ok(definitions[name],'Unknown browser '+name);
  const [engine,options]=definitions[name],browser=await engine.launch({headless:true,...options});
  try{
   for(const build of ['host','device']){
    const context=await browser.newContext({viewport:{width:390,height:844},hasTouch:true,reducedMotion:'reduce'});
    try{
     const page=await context.newPage(),result: BrowserResult={name,build,version:browser.version(),layouts:0,simulatorLayouts:0,interactions:0,errors:[]};report.results.push(result);
     page.on('pageerror',e=>result.errors.push(e.message));
     page.on('request',r=>{if(!['data:','blob:'].some(s=>r.url().startsWith(s))&&![new URL(host).origin,new URL(embedded).origin].includes(new URL(r.url()).origin))result.errors.push('Unexpected external request');});
     await page.goto(host+'/simulator.html');await page.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));
     await page.evaluate(()=>{document.querySelector<HTMLButtonElement>('[data-action="reset"]')!.click();document.querySelector<HTMLButtonElement>('[data-action="reset-confirm"]')!.click()});
     if(build==='host')await simulator(page,name,result);
     const profile=(await page.evaluate(k=>localStorage.getItem(k),key))!;
     await page.goto((build==='host'?host:embedded)+'/index.html');
     if(build==='device'){await page.evaluate(({key,profile})=>localStorage.setItem(key,profile),{key,profile});await page.reload();}
     await page.waitForFunction(()=>!document.querySelector<HTMLElement>('main>aside [role="progressbar"]')!);
     await signIn(page);
     if(!interactionsOnly)await matrix(page,name,build,result);
     await interactions(page,name,build,result);
     console.log(name,build,result.layouts,'layouts,',result.interactions,'interaction checks,',result.errors.length,'errors');
    }catch(error){report.failures.push({name,build,error:(error as Error).message});console.error(name,build,(error as Error).message)}
    finally{await context.close();fs.writeFileSync(reportFile,JSON.stringify(report,null,2));}
   }
  }finally{await browser.close();}
 }
 if(report.failures.length||report.results.some(r=>r.errors.length))process.exitCode=1;
 console.log('Saved '+reportFile+'; failures:',report.failures.length);
})().catch(error=>{console.error(error);process.exitCode=1});
