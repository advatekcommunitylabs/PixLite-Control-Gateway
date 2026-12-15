interface Evaluation {passed?: number; error?: string}
interface CheckResult extends Evaluation {browser:string;version:string;file:string;errors:string[]}
interface RevealProbe {initialPending:boolean;initialInert:boolean;initialHidden:boolean;readyAt:number|null;revealAt:number|null;early:boolean;before:{top:number;height:number}|null;after:{top:number;height:number}|null}
// Host browser tests. The pinned development driver uses separately installed browsers.
const {chromium,firefox,webkit}=(require(process.env.PLAYWRIGHT_MODULE || 'playwright') as typeof import('playwright'));
const {readdirSync,readFileSync,existsSync,mkdirSync,writeFileSync}=(require('node:fs') as typeof import('node:fs'));
const {resolve}=(require('node:path') as typeof import('node:path'));
const assert: typeof import('node:assert/strict') = require('node:assert/strict');
const host=process.env.MOCK_URL||'http://127.0.0.1:4173',device=process.env.DEVICE_URL||'http://127.0.0.1:4174';
for(const url of [host,device])assert.ok(['localhost','127.0.0.1','[::1]'].includes(new URL(url).hostname),'Use disposable loopback previews only');
const directory=resolve(__dirname,'../tests'),output=resolve(process.env.MOCK_ARTIFACT_DIR||resolve(__dirname,'../.local/browser-tests'));
const available=readdirSync(directory).filter(f=>/^mock-[a-z-]+-evaluate\.js$/.test(f)&&!f.includes('-reload-')).sort();
const files=process.env.TEST_FILES?process.env.TEST_FILES.split(','):available;
for(const file of files)assert.ok(available.includes(file),'Unknown evaluator: '+file);
const engines: Record<string, import('playwright').BrowserType>={chromium,firefox,webkit},report: CheckResult[]=[];
const key='advatek-touch-offline-mock-v1';
const hostPages=new Set(['mock-workspace-evaluate.js','mock-spa-preview-evaluate.js','mock-scene-layout-evaluate.js']);
const embeddedPages=new Set(['mock-embedded-spa-evaluate.js','mock-embedded-preview-evaluate.js']);
mkdirSync(output,{recursive:true});
const record=(value: CheckResult)=>{report.push(value);writeFileSync(resolve(output,'report.json'),JSON.stringify(report,null,2)+'\n');};
async function checkReveal(browser: import('playwright').Browser,name: string){
 for(const width of [1440,390])for(const motion of ['no-preference','reduce'] as const){
  const label=`mock-workspace-reveal-evaluate.js (${width}px, ${motion})`,errors:string[]=[];
  const context=await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:motion});
  try{
   await context.route('**/*',route=>{const url=new URL(route.request().url());if(['data:','blob:'].includes(url.protocol)||url.origin===new URL(host).origin)return route.continue();errors.push('Blocked external reveal request');return route.abort();});
   await context.addInitScript(()=>{
    const probe:RevealProbe={initialPending:false,initialInert:false,initialHidden:false,readyAt:null,revealAt:null,early:false,before:null,after:null};
    (window as typeof window & {WorkspaceRevealProbe:RevealProbe}).WorkspaceRevealProbe=probe;
    let observed=false;
    const rect=(element:Element)=>{const value=element.getBoundingClientRect();return {top:value.top,height:value.height};};
    const sample=()=>{
     const preview=document.querySelector<HTMLElement>('.preview');
     if(preview){
      if(!observed){observed=true;probe.initialPending=preview.hasAttribute('data-preview-pending');probe.initialInert=preview.inert;probe.initialHidden=getComputedStyle(preview).visibility==='hidden';}
      if(probe.readyAt===null&&document.readyState==='complete'&&window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&document.querySelector('#simulator-controls')?.children.length){probe.readyAt=performance.now();probe.before=rect(preview);}
      if(!preview.hasAttribute('data-preview-pending')){probe.revealAt=performance.now();probe.early=probe.readyAt===null;probe.after=rect(preview);return;}
     }
     requestAnimationFrame(sample);
    };
    requestAnimationFrame(sample);
   });
   const page=await context.newPage();page.on('pageerror',error=>errors.push(error.message));
   await page.goto(host+'/simulator.html');
   await page.waitForFunction(()=>{const probe=(window as typeof window & {WorkspaceRevealProbe?:RevealProbe}).WorkspaceRevealProbe;return probe?.revealAt!==null&&probe?.revealAt!==undefined;},{},{timeout:8000});
   const result=await page.evaluate('('+readFileSync(resolve(directory,'mock-workspace-reveal-evaluate.js'),'utf8')+')()') as Evaluation;
   if(result.error)throw Error(result.error);assert.equal(errors.length,0,errors.join('\n'));
   record({browser:name,version:browser.version(),file:label,...result,errors});
  }catch(error){record({browser:name,version:browser.version(),file:label,error:(error as Error).message,errors});process.exitCode=1;}
  finally{await context.close();}
 }
}
async function run(name: string){
 assert.ok(Object.hasOwn(engines,name),'Unknown browser: '+name);
 const browser=await engines[name].launch();
 try{for(const file of files){
  if(file==='mock-workspace-reveal-evaluate.js'){await checkReveal(browser,name);continue;}
  // Motion suites start with movement enabled and are replayed reduced.
  const context=await browser.newContext({viewport:{width:file==='mock-scene-layout-evaluate.js'?390:1440,height:1000},serviceWorkers:'block',reducedMotion:['mock-connection-stability-evaluate.js','mock-menu-motion-evaluate.js','mock-wake-motion-evaluate.js','mock-surface-motion-evaluate.js','mock-workspace-reveal-evaluate.js'].includes(file)?'no-preference':'reduce'});
  try{
   const errors: string[]=[];
   await context.route('**/*',route=>{
    const url=route.request().url();
    if(['data:','blob:'].some(protocol=>url.startsWith(protocol))||[new URL(host).origin,new URL(device).origin].includes(new URL(url).origin))return route.continue();
    errors.push('Blocked external request');return route.abort();
   });
   const page=await context.newPage();
   page.on('pageerror',e=>errors.push(e.message));
   page.on('request',r=>{if(!['data:','blob:'].some(s=>r.url().startsWith(s))&&![new URL(host).origin,new URL(device).origin].includes(new URL(r.url()).origin))errors.push('Unexpected external request');});
   await page.goto(host+'/simulator.html');await page.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));
   if(hostPages.has(file)||embeddedPages.has(file)){
    await page.evaluate(()=>{document.querySelector<HTMLButtonElement>('[data-action="reset"]')!.click();document.querySelector<HTMLButtonElement>('[data-action="reset-confirm"]')!.click()});
    const profile=(await page.evaluate(k=>localStorage.getItem(k),key))!;
    await page.goto((embeddedPages.has(file)?device:host)+'/index.html');
    if(embeddedPages.has(file)){await page.evaluate(({key,profile})=>localStorage.setItem(key,profile),{key,profile});await page.reload();}
    await page.waitForFunction(()=>!document.querySelector('[aria-label="Panel starting up"]')&&!document.querySelector('.preview[data-preview-pending]'));
   }
   const evaluate=async (evaluator: string,label=evaluator)=>{
    let result: Evaluation;
    try{result=await page.evaluate('('+readFileSync(resolve(directory,evaluator),'utf8')+')()');}
    catch(error){record({browser:name,version:browser.version(),file:label,error:(error as Error).message,errors});throw error;}
    record({browser:name,version:browser.version(),file:label,...result,errors:[...errors]});
    assert.ok(!result.error&&Number.isInteger(result.passed)&&!errors.length,evaluator+': '+(result.error||errors.join(', ')||'Invalid result'));
    console.log(name,label,result.passed,'checks passed');
   };
   await evaluate(file);
   if(['mock-menu-motion-evaluate.js','mock-wake-motion-evaluate.js','mock-surface-motion-evaluate.js','mock-workspace-reveal-evaluate.js'].includes(file)){await page.emulateMedia({reducedMotion:'reduce'});await evaluate(file,file+' (reduced motion)');}
   const reload=file.replace('-evaluate.js','-reload-evaluate.js');
   if(existsSync(resolve(directory,reload))){await page.reload();await page.waitForFunction(()=>window.TouchMock&&!window.TouchMock.snapshot().session.boot.active&&!document.querySelector('.preview[data-preview-pending]'));await evaluate(reload);}
  }catch(error){
   if(!report.some(r=>r.browser===name&&r.file===file))record({browser:name,version:browser.version(),file,error:(error as Error).message,errors:[]});
   console.error(name,file,(error as Error).message);process.exitCode=1;
  }finally{await context.close();}
 }}finally{await browser.close();}
}
Promise.all((process.env.BROWSERS||'chromium,firefox,webkit').split(',').map(run)).catch(error=>{console.error(error);process.exitCode=1;});
