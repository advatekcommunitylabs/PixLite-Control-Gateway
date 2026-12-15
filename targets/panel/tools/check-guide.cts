interface GuideGroup {label:string;pages:[string,string,string,string][]}
interface GuideResult {browser:string;version:string;layouts:number;flows:number;errors:string[];screenshotOnlyCspBypass:boolean}
// Optional local browser check. No browser package is bundled into the site.
const {chromium,firefox,webkit}=(require(process.env.PLAYWRIGHT_MODULE || 'playwright') as typeof import('playwright'));
const {createServer}=(require('node:http') as typeof import('node:http'));
const {readFile,mkdir,writeFile}=(require('node:fs/promises') as typeof import('node:fs/promises'));
const {readFileSync}=(require('node:fs') as typeof import('node:fs'));
const {resolve,extname,sep}=(require('node:path') as typeof import('node:path'));
const assert: typeof import('node:assert/strict') = require('node:assert/strict');
const root=resolve('dist/guide'),prefix='/PixLite-Mk3-Touch-Panel/';
const routes=(JSON.parse(readFileSync('docs-site/pages.json','utf8')) as GuideGroup[]).flatMap(g=>g.pages.map(p=>p[1]+'.html'));
const sizes=[[320,568],[390,844],[568,320],[844,390],[768,1024],[1440,900]];
const types: Record<string,string>={'.html':'text/html','.css':'text/css','.js':'text/javascript','.png':'image/png','.webp':'image/webp','.svg':'image/svg+xml','.json':'application/json','.md':'text/markdown','.txt':'text/plain'};
const server=createServer(async(req,res)=>{
 try{const pathname=decodeURIComponent(new URL(req.url!,'http://localhost').pathname);if(!pathname.startsWith(prefix))throw Error('Wrong base');
 const file=resolve(root,pathname.slice(prefix.length)||'index.html');if(!file.startsWith(root+sep))throw Error('Outside guide');
 res.writeHead(200,{'Content-Type':types[extname(file)]||'application/octet-stream'}).end(await readFile(file));
 }catch{res.writeHead(404).end();}
});
(async()=>{
 await new Promise<void>(r=>server.listen(0,'127.0.0.1',r));const base=`http://127.0.0.1:${(server.address() as import('node:net').AddressInfo).port}${prefix}`;
 await mkdir('.local/guide-tests',{recursive:true});const report: GuideResult[]=[];
 const engines: Record<string, import('playwright').BrowserType>={chromium,firefox,webkit};
 for(const name of(process.env.BROWSERS||'chromium,firefox,webkit').split(',')){
  const engine=engines[name];assert.ok(engine,'Unknown guide browser');
  const browser=await engine.launch({headless:true});
  try{
   const context=await browser.newContext({hasTouch:true,reducedMotion:'reduce'}),page=await context.newPage(),errors: string[]=[];
   page.on('pageerror',e=>errors.push(e.message));page.on('console',m=>{if(m.type()==='error')errors.push(m.text());});
   page.on('request',r=>{if(!r.url().startsWith('data:')&&new URL(r.url()).origin!==new URL(base).origin)errors.push('External runtime request');});
   let layouts=0;
   for(const[width,height]of sizes){
    await page.setViewportSize({width,height});
    for(const route of routes){
     await page.goto(base+route);await page.waitForFunction(()=>document.documentElement.style.getPropertyValue('--guide-top'));
     await page.locator('img').evaluateAll(images=>{for(const image of images)(image as HTMLImageElement).loading='eager';});
     await page.waitForFunction(()=>[...document.images].every(i=>i.complete&&i.naturalWidth));
     for(const theme of ['dark','light']){
      if(await page.locator('html').getAttribute('data-theme')!==theme)await page.locator('[data-theme-toggle]').click();
      const issues=await page.evaluate(()=>{
       const problems=[];
       if(document.documentElement.scrollWidth>innerWidth+1)problems.push('Horizontal overflow');
       if([...document.images].some(i=>!i.complete||!i.naturalWidth))problems.push('Missing image');
       if(!document.querySelector<HTMLMetaElement>('meta[name="robots"]')?.content.includes('noindex'))problems.push('Missing private review marker');
       if([...document.querySelectorAll<HTMLAnchorElement>('.toc a')].some(a=>!document.getElementById(a.hash.slice(1))!))problems.push('Broken contents anchor');
       if(!document.querySelector<HTMLElement>('.draft-note')!.textContent!.includes('a general installer is not available yet'))problems.push('Missing installation boundary');
       return problems;
      });
      assert.deepEqual(issues,[],`${name} ${width}x${height} ${route} ${theme}`);layouts++;
     }
    }
   }
   await page.goto(base+'installation.html');
   await page.locator('.usb-installer a').click();
   await page.getByRole('status').getByText(/no approved installation package/).waitFor();
   assert.equal(await page.getByRole('button',{name:'Check panel over USB'}).isDisabled(),true);
   assert.equal(await page.getByRole('button',{name:'Install signed update'}).isDisabled(),true);
   await page.goBack();
   assert.match(await page.locator('.usb-installer').innerText(),/Portworld YC-SM43P/);
   assert.equal(await page.locator('esp-web-install-button').count(),0);
   await page.setViewportSize({width:390,height:844});await page.goto(base+'index.html');
   await page.locator('[data-mobile-navigation]').selectOption('operation.html');await page.waitForURL('**/operation.html');
   await page.locator('[data-theme-toggle]').click();const theme=await page.locator('html').getAttribute('data-theme');await page.reload();assert.equal(await page.locator('html').getAttribute('data-theme'),theme);
   await page.evaluate(()=>{window.print=()=>{(window as Window & {didPrint?:boolean}).didPrint=true;}});await page.locator('[data-print]').click();assert.equal(await page.evaluate(()=>(window as Window & {didPrint?:boolean}).didPrint),true);
   await page.emulateMedia({media:'print'});assert.equal(await page.locator('.topbar').isVisible(),false);assert.equal(await page.locator('.draft-note').isVisible(),true);await page.emulateMedia({media:'screen'});
   await page.setViewportSize({width:1440,height:1000});
   const download=page.waitForEvent('download');await page.locator('.download-markdown').click();assert.equal((await download).suggestedFilename(),'operation.md');
   const popup=context.waitForEvent('page');await page.locator('.top-actions a[href="preview/simulator.html"]').click();const simulator=await popup;
   await simulator.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));
   await simulator.locator('[data-action="reset"]').click();await simulator.locator('[data-action="reset-confirm"]').click();
   const web=await context.newPage();await web.goto(base+'preview/index.html');await web.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));
   await web.locator('#admin-login').fill('0000');await web.locator('#web-access [data-action="admin-login"]').click();await web.waitForFunction(()=>window.TouchMock!.snapshot().admin.authorized);
   assert.equal(await web.evaluate(()=>window.TouchMock!.snapshot().lastResult),null);await web.close();await simulator.close();
   const restricted=await browser.newContext();await restricted.addInitScript(()=>{Storage.prototype.getItem=()=>{throw Error('Storage denied')};Storage.prototype.setItem=()=>{throw Error('Storage denied')};});
   const noStorage=await restricted.newPage();noStorage.on('pageerror',e=>errors.push(e.message));await noStorage.goto(base+'setup.html');await noStorage.locator('[data-theme-toggle]').click();assert.equal(await noStorage.locator('h1').textContent(),'Connect and configure');await restricted.close();
   assert.deepEqual(errors,[],'Browser errors');
   // WebKit's screenshot operation triggers inline-style CSP errors. Keep
   // capture tooling separate; all functional checks above enforce the CSP.
   const capture=await browser.newContext({viewport:{width:1440,height:1000},reducedMotion:'reduce',bypassCSP:name==='webkit'});
   const image=await capture.newPage();await image.goto(base+'index.html');
   await image.locator('img').evaluateAll(images=>{for(const image of images)(image as HTMLImageElement).loading='eager';});
   await image.waitForFunction(()=>[...document.images].every(i=>i.complete&&i.naturalWidth));
   await image.screenshot({path:'.local/guide-tests/'+name+'-desktop.png',fullPage:true,caret:'initial'});
   await image.setViewportSize({width:390,height:844});await image.screenshot({path:'.local/guide-tests/'+name+'-phone.png',fullPage:true,caret:'initial'});
   await image.goto(base+'installation.html');await image.locator('.usb-installer').screenshot({path:'.local/guide-tests/'+name+'-installer.png'});await capture.close();
   report.push({browser:name,version:browser.version(),layouts,flows:9,errors,screenshotOnlyCspBypass:name==='webkit'});console.log(name,layouts,'layouts and 9 interaction flows passed');
  }finally{await browser.close();}
 }
 await writeFile('.local/guide-tests/report.json',JSON.stringify(report,null,2)+'\n');
})().catch(e=>{console.error(e);process.exitCode=1}).finally(()=>server.close());
