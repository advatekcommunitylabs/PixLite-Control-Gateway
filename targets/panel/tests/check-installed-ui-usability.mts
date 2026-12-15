import {installedFixtureOrigin} from './installed-fixture-origin.ts';
// No device connection: every response is supplied before navigation.
import assert from 'node:assert/strict';
import {readFile, mkdir, writeFile} from 'node:fs/promises';
import {resolve, extname} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import model from '../mock/model.ts';

const origin=installedFixtureOrigin;
const assets=resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device');
const output=process.env.ADVATEK_UI_ARTIFACT_DIR??'.local/ui-usability-'+Date.now();
await mkdir(output,{recursive:true});
const reports:object[]=[];
for(const [engine, launcher] of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{
  for(const language of ['en-US','fr','es'])for(const width of [320,1440]){
   const context=await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
   const failures:string[]=[],errors:string[]=[],unexpected:string[]=[];
   const profile={schemaVersion:13,revision:6,homePage:0,brightness:95,idleMinutes:5,wakeEnabled:true,wakeTitle:'Saved wake title',powerPageEnabled:true,colourPageEnabled:true,
    controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite A4-S Mk3',whiteOrder:'unassigned'}],groups:[],
    pages:model.defaults().pages.slice(0,2).map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',playback:null,groupPlayback:null}))}))};
   try{
    await context.route('**/*',async route=>{
     const request=route.request(),url=new URL(request.url());
     if(url.origin!==origin||request.method()!=='GET'){unexpected.push(request.method()+' '+url.pathname);return route.abort();}
     if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
     if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
     if(url.pathname.startsWith('/api/')){
      if(request.headers().authorization!=='Basic '+Buffer.from('admin:02ABCDEF1234').toString('base64'))return route.fulfill({status:401});
      if(url.pathname==='/api/profile')return route.fulfill({json:profile});
      if(url.pathname==='/api/observations')return route.fulfill({json:{revision:6,missingCueSlots:[],controllers:[{mac:'02ABCDEF0001',phase:'unverified',blocked:false}]}});
      unexpected.push('Unexpected API '+url.pathname);return route.abort();
     }
     const path=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!path.includes('..'));
     return route.fulfill({body:await readFile(resolve(assets,path)),contentType:({'.html':'text/html','.js':'text/javascript','.css':'text/css','.webp':'image/webp'} as Record<string,string>)[extname(path)]??'text/plain'});
    });
    const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',error=>errors.push(error.message));
    await page.goto(origin);await page.locator('#admin-login').fill('02ABCDEF1234');await page.locator('#admin-login').press('Enter');
    await page.locator('body[data-authorized="true"]').waitFor();
    if(language!=='en-US'){
     await page.locator('header details summary').click();await page.locator('header [data-language="'+language+'"]').click();
     await page.waitForFunction(value=>document.documentElement.lang===value,language);
    }
    await page.getByRole('complementary').waitFor();
    // Tab from the document start must offer a visible bypass without altering the hash route.
    await page.locator('body').click({position:{x:1,y:1}});await page.keyboard.press('Control+Home');
    await page.evaluate(()=>{(document.activeElement as HTMLElement)?.blur();});
    await page.keyboard.press('Tab');
    assert.equal(await page.locator('[data-action="skip-editor"]').evaluate(el=>el===document.activeElement),true,'First tab must expose the skip control');
    await page.keyboard.press('Enter');assert.equal(await page.locator('[data-section] h1').evaluate(el=>el===document.activeElement),true);
    await page.evaluate(()=>window.scrollTo(0,document.body.scrollHeight));
    await page.locator('[data-action="skip-editor"]').focus();await page.keyboard.press('Enter');
    assert(await page.locator('[data-section] h1').evaluate(el=>{const box=el.getBoundingClientRect();return box.top>=0&&box.bottom<=innerHeight;}),'Bypass must bring its destination into view');
    for(const theme of ['light','dark']){
     if(await page.locator('html').getAttribute('data-theme')!==theme)await page.locator('[data-action="theme"]').click();
     await page.waitForFunction(()=>{const current=document.querySelector('nav [aria-current="page"]')!,nav=current.closest('nav')!,box=current.getBoundingClientRect(),bounds=nav.getBoundingClientRect();return box.left>=bounds.left-1&&box.right<=bounds.right+1;});
     const themeButton=page.locator('[data-action="theme"]');
     assert(await themeButton.getAttribute('aria-label'),'Theme action must be named');
     assert.equal(await themeButton.locator('svg path').first().getAttribute('d'),await page.evaluate(mode=>window.PanelIcons[mode==='light'?'moon':'sun'].match(/d="([^"]+)/)?.[1],theme));
     for(const id of ['overview','devices','groups','pages','display','visibility','controls','protection','network','backup','firmware','diagnostics']){
      const nav=page.locator('[data-action="section"][data-id="'+id+'"]').first();await nav.focus();await page.keyboard.press('Enter');
      await page.locator('[data-section="'+id+'"]').waitFor();
      assert.equal(await page.locator('[data-section] h1').evaluate(el=>el===document.activeElement),true,'Route focus: '+id);
      const measurements=await page.evaluate(()=>{
       const luminance=(color:string)=>{const rgb=color.match(/[\d.]+/g)!.slice(0,3).map(Number).map(c=>{c/=255;return c<=.04045?c/12.92:((c+.055)/1.055)**2.4;});return .2126*rgb[0]+.7152*rgb[1]+.0722*rgb[2];};
       const contrast=(a:string,b:string)=>{const values=[luminance(a),luminance(b)].sort((a,b)=>b-a);return(values[0]+.05)/(values[1]+.05);};
       const fields=[...document.querySelectorAll<HTMLInputElement|HTMLSelectElement|HTMLTextAreaElement>('[data-section] input:not([type=checkbox]):not([type=range]),[data-section] select,[data-section] textarea')].filter(el=>!el.disabled&&el.getClientRects().length);
       const current=document.querySelector('nav [aria-current="page"]')!,nav=current.closest('nav')!,box=current.getBoundingClientRect(),bounds=nav.getBoundingClientRect();
       return {navVisible:box.left>=bounds.left-1&&box.right<=bounds.right+1,overflow:document.documentElement.scrollWidth>innerWidth+1,ratios:fields.map(el=>{const style=getComputedStyle(el);return contrast(style.borderColor,style.backgroundColor);}),
        unnamed:[...document.querySelectorAll<HTMLButtonElement>('[data-section] button')].filter(el=>el.getClientRects().length&&!el.textContent?.trim()&&!el.title&&!el.getAttribute('aria-label')).length,
        shortButtons:[...document.querySelectorAll<HTMLButtonElement>('[data-section] button')].filter(el=>el.getClientRects().length&&el.getBoundingClientRect().height<41.5).length,
        fieldRowMisalignment:[...document.querySelectorAll<HTMLElement>('[data-section] .row:has(>label input:not([type=checkbox]):not([type=range]))')].filter(row=>{
          const controls=[...row.querySelectorAll<HTMLElement>(':scope>button,:scope>label>input:not([type=checkbox]):not([type=range])')].filter(el=>el.getClientRects().length).map(el=>el.getBoundingClientRect());
          return controls.some(a=>controls.some(b=>Math.min(a.bottom,b.bottom)>Math.max(a.top,b.top)&&Math.abs(a.bottom-b.bottom)>1));
        }).length};
      });
      if(measurements.overflow)failures.push(theme+'/'+id+': document overflow');
      if(!measurements.navVisible)failures.push(theme+'/'+id+': active route outside navigation');
      if(measurements.ratios.some(ratio=>ratio<3))failures.push(theme+'/'+id+': field contrast below 3:1');
      if(measurements.unnamed)failures.push(theme+'/'+id+': unnamed button');
      if(measurements.shortButtons)failures.push(theme+'/'+id+': short action button');
      if(measurements.fieldRowMisalignment)failures.push(theme+'/'+id+': misaligned field actions');
      if(engine==='chromium'&&theme==='dark'&&['devices','pages','display'].includes(id))await page.screenshot({path:output+'/'+language+'-'+width+'-'+id+'.png',fullPage:true});
     }
    }
    if(width===1440){
     await page.setViewportSize({width:320,height:1000});
     await page.waitForFunction(()=>{const box=document.querySelector('nav [aria-current="page"]')!.getBoundingClientRect();return box.left>=0&&box.right<=innerWidth;});
     await page.setViewportSize({width,height:1000});
    }
    const preview=page.getByRole('complementary');
    await preview.locator('[data-action="panel-tab"][data-id="more"]').click();
    const opener=preview.locator('[data-action="panel-admin"]');await opener.focus();await page.keyboard.press('Enter');
    const dialog=preview.getByRole('dialog');await dialog.waitFor();
    assert(await dialog.getAttribute('aria-label'),'Preview dialog must be named');
    assert.equal(await dialog.locator('button').evaluate(el=>el===document.activeElement),true,'Focus must enter the preview dialog');
    assert.equal(await dialog.evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(31, 30, 31)','Dialog must not reveal underlying text');
    await page.keyboard.press('Enter');await dialog.waitFor({state:'detached'});
    assert.equal(await opener.evaluate(el=>el===document.activeElement),true,'Dialog must return focus to its opener');
    await page.locator('[data-action="admin-logout"]').click();await page.locator('body[data-authorized="false"]').waitFor();
    assert.equal(await page.locator('[data-action="admin-logout"]').isVisible(),false);
    assert.deepEqual(unexpected,[],'No writes or unprovided network responses');assert.deepEqual(errors,[]);assert.deepEqual(failures,[]);
    reports.push({engine,language,width,themes:2,routes:24,pass:true});
   }catch(error){const page=context.pages()[0];await page?.screenshot({path:output+'/'+engine+'-'+language+'-'+width+'.png',fullPage:true});throw error;}
   finally{await context.close();}
  }
 }finally{await browser.close();}
}
await writeFile(output+'/result.json',JSON.stringify(reports,null,2)+'\n');
console.log('PASS '+reports.length+' contexts, 432 route/theme checks, keyboard sign-in, bypass, route focus, control contrast and sign-out.');
