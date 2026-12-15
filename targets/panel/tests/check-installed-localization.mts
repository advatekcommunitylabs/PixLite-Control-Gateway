import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {mkdir, readFile, writeFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {chromium, firefox, webkit} from 'playwright';
import english from '../mock/locales/en-US.ts';
import french from '../mock/locales/fr.ts';
import spanish from '../mock/locales/es.ts';

const origin=installedFixtureOrigin;
const output=process.env.ADVATEK_LOCALIZATION_ARTIFACT_DIR??'.local/installed-localization-'+Date.now();
await mkdir(output,{recursive:true});
const catalogs: Record<string,Record<string,string>>={'en-US':english,fr:french,es:spanish};
const routes=['overview','devices','groups','pages','display','visibility','controls','protection','network','backup','firmware','diagnostics'];
const reports: object[]=[];
for(const [engine,launcher]of Object.entries({chromium,firefox,webkit})){
 const browser=await launcher.launch();
 try{
  for(const width of [1440,390])for(const configured of [false,true]){
   const context=await browser.newContext({viewport:{width,height:1100},serviceWorkers:'block',reducedMotion:'reduce'});
   const errors:string[]=[],unexpected:string[]=[];
   const profile={schemaVersion:13,revision:1,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'User wake title',powerPageEnabled:true,colourPageEnabled:true,
    controllers:configured?[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite A4-S Mk3',whiteOrder:'warm-cool'},
     {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite E16-S Mk3',whiteOrder:'unassigned'}]:[],
    groups:configured?[{id:'lobby',name:'User & group',members:['02ABCDEF0001','02ABCDEF0002']}]:[],
    pages:[{id:'main',name:'User <page> & title',cues:configured?[{id:'cue-0000000000000001',label:'User <cue> & name',visible:true,icon:'play',accent:'#F15A2C',accentMode:'theme',
     playback:{mac:'02ABCDEF0001',file:'User.scn',loop:true,kind:'file',colour:null},groupPlayback:null}]:[]}]};
   const baseline=JSON.stringify(profile);
   let readFailure=false;
   try{
    await context.route('**/*',async route=>{
     const request=route.request(),url=new URL(request.url());
     if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
     if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
     if(url.origin===origin&&url.pathname==='/api/controllers/verify'&&request.method()==='POST'&&request.headers()['x-advatek-colour-layout']==='1'){
      assert(configured);assert.equal(request.headers()['x-advatek-revision'],'1');assert.equal(request.headers()['x-advatek-controller'],'02ABCDEF0001');assert.equal(request.postData(),'locale-fixture-operator');
      if(readFailure)return route.fulfill({status:422,body:"The controller's Operator account is disabled"});
      return route.fulfill({json:{pixelType:'WS2811',channels:5,playbackEnabled:true}});
     }
     if(url.origin===origin&&url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
      assert(configured);assert.equal(request.headers()['x-advatek-revision'],'1');
      assert(profile.controllers.some(controller=>controller.mac===request.headers()['x-advatek-controller']));
      return route.fulfill({json:{apiMinor:9,catalogue:'complete',files:[{name:'User.scn',size:32,visible:true}],status:null,playbackEnabled:true}});
     }
     if(url.origin!==origin||request.method()!=='GET'){unexpected.push(request.method()+' '+request.url());return route.abort();}
     if(url.pathname==='/api/profile')return route.fulfill({json:profile});
     if(url.pathname==='/api/observations')return route.fulfill({status:503,body:'Synthetic snapshot unavailable'});
     if(url.pathname==='/api/network')return route.fulfill({json:{link:'up',ipv4:'192.0.2.10',netmask:'255.255.255.0',gateway:null,matchesHttpsOrigin:true,clockReady:true,activeMode:'automatic',phase:'idle',editable:true,adarControl:true,profileRevision:1,saved:{mode:'automatic',ipv4:null,netmask:null,gateway:null,dns:null}}});
     if(url.pathname==='/api/network/change')return route.fulfill({json:{state:'none'}});
     if(url.pathname==='/api/adar')return route.fulfill({json:{available:true,enabled:false,name:'User panel name',epoch:1}});
     if(url.pathname==='/api/firmware')return route.fulfill({json:{release:70,state:'ready',runningSlot:'ota_1',bootSlot:'ota_1'}});
     if(url.pathname.startsWith('/api/')){unexpected.push(url.pathname);return route.abort();}
     const path=url.pathname==='/'?'index.html':url.pathname.slice(1);assert(!path.includes('..'));
     return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_PANEL_ASSET_DIR ?? 'dist/device',path)),contentType:({'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'} as Record<string,string>)[extname(path)]??'text/plain'});
    });
    const page=await context.newPage();page.setDefaultTimeout(10000);page.on('pageerror',e=>errors.push(e.message));
    await page.goto(origin);
    await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();
    await page.locator('body[data-authorized="true"]').waitFor();
    await page.getByRole('complementary',{name:'Interactive panel preview'}).locator(':scope:not([data-preview-pending])').waitFor();
    for(const language of ['en-US','fr','es']){
     if(language!=='en-US'){
      await page.locator('header details summary').click();
      await page.locator('header [data-language="'+language+'"]').click();
      await page.waitForFunction(code=>document.documentElement.lang===code,language);
     }
     const dark=language==='fr';
     if((await page.locator('html').getAttribute('data-theme')==='dark')!==dark)await page.locator('[data-action="theme"]').click();
     const localizedValues=new Set(Object.values(catalogs[language]));
     const untranslated=Object.entries(catalogs[language]).filter(([key,value])=>value!==english[key as keyof typeof english])
      .map(([key])=>english[key as keyof typeof english]).filter(value=>!localizedValues.has(value));
     for(const route of routes){
      await page.locator('[data-action="section"][data-id="'+route+'"]').first().click();
      if(route==='groups'){const key=profile.groups.length===1?'{0} GROUP':'{0} GROUPS';assert(await page.getByText(catalogs[language][key].replace('{0}',String(profile.groups.length)),{exact:true}).isVisible());}
      if(route==='pages'){
       assert.equal(await page.locator('[data-field="page-name"]').inputValue(),profile.pages[0].name);
       if(configured)assert.equal(await page.locator('[data-field="cue-label"]').inputValue(),profile.pages[0].cues[0].label);
      }
      if(route==='network'){
       await page.locator('[data-action="installed-network-read"]').click();
       await page.locator('[data-installed-adar="name"]').waitFor();
      }
      if(route==='firmware')await page.locator('[data-action="installed-ota-status"]').click();
      if(route==='overview'&&!configured){
       for(const key of ['Find a PixLite on Ethernet, add it to your draft, then save.','Saved controllers','Saved controller actions require verification and confirmation.','Setup preview. Add a controller in PixLites and save.'])if(width>760||key!=='Saved controller actions require verification and confirmation.')assert(await page.getByText(catalogs[language][key],{exact:true}).isVisible(),language+': '+key);
      }
      if(route==='controls'&&configured){
       for(const [selector,key]of [['[data-installed-colour-action="read"]','Read pixel layout'],['[data-installed-intensity-action="read"]','Read intensity']]){
        await page.locator(selector).first().click();
        const dialog=page.locator('dialog[open]');
        assert(await dialog.getByRole('heading',{name:catalogs[language][key],exact:true}).isVisible());
        for(const message of ['This reads the controller without changing output.','Operator password (if required)','Cancel','Read controller'])assert(await dialog.getByText(catalogs[language][message],{exact:true}).isVisible(),language+': '+message);
        await dialog.locator('[data-colour-dialog="cancel"]').click();
       }
       const web=page.locator('[data-installed-colour="web"]');
       await web.locator('[data-installed-colour-action="read"]').click();
       const dialog=page.locator('dialog[open]');await dialog.locator('[data-colour-password]').fill('locale-fixture-operator');
       await dialog.locator('[data-colour-dialog="confirm"]').click();
       await web.getByLabel(catalogs[language]['Web {0} channel'].replace('{0}',catalogs[language]['Warm white (W)']),{exact:true}).waitFor();
       const screen=page.locator('main>aside [data-panel-route]');
       await screen.locator('[data-action="panel-tab"][data-id="colour"]').click();
       await screen.getByLabel(catalogs[language]['Panel {0} channel'].replace('{0}',catalogs[language]['Warm white (W)']),{exact:true}).waitFor();
       const clipping=await screen.evaluate(root=>[...root.querySelectorAll<HTMLElement>('button')]
        .filter(button=>button.getClientRects().length&&button.textContent?.trim()&&(button.scrollWidth>button.clientWidth+1||button.scrollHeight>button.clientHeight+1))
        .map(button=>button.textContent));
       assert.deepEqual(clipping,[],engine+' '+width+' '+language+': preview button clipping');
       if(engine==='chromium')await page.screenshot({path:output+'/'+width+'-'+language+'-colour-preview.png'});
       const fine=screen.locator('[data-installed-colour-action="fine"]'); await fine.click();
       assert.equal(await screen.locator('[data-installed-fine-target]').innerText(),profile.controllers[0].model);
       const targetBounds=await screen.locator('[data-installed-fine-target]').boundingBox();
       const firstSlider=await screen.locator('[data-installed-channel="0"]').boundingBox();
       assert(targetBounds&&firstSlider&&targetBounds.y+targetBounds.height<firstSlider.y);
       if(engine==='chromium')await screen.screenshot({path:output+'/'+width+'-'+language+'-fine-target.png'});
       await screen.locator('[data-installed-colour-action="fine-back"]').click();
       readFailure=true;
       await web.locator('[data-installed-colour-action="read"]').click();
       await page.locator('dialog[open] [data-colour-password]').fill('locale-fixture-operator');
       await page.locator('dialog[open] [data-colour-dialog="confirm"]').click();
       await web.getByText(catalogs[language]['Enable Operator access on this controller.'],{exact:true}).waitFor();
       const status=screen.locator('[data-installed-colour="panel"]>p[role="status"]');
       assert.equal(await status.innerText(),catalogs[language]['Enable Operator access on this controller.']);
       assert(await status.evaluate(element=>element.scrollHeight<=element.clientHeight+1));
       if(engine==='chromium')await screen.screenshot({path:output+'/'+width+'-'+language+'-controller-error.png'});
       readFailure=false;
       await screen.locator('nav [data-action="panel-tab"][data-id="cues"]').click();
       await screen.locator('[data-action="panel-tab"][data-id="scenes"]').click();
       await screen.locator('[data-action="preview-media-output"]').click();
       await screen.getByText(catalogs[language]['Mode unavailable. Verify in PixLites.'],{exact:true}).waitFor();
       await screen.locator('[data-action="preview-media-intensity"]').click();
       await screen.getByRole('dialog').getByRole('button',{name:catalogs[language]['Refresh'],exact:true}).waitFor();
       const intensityClipping=await screen.evaluate(root=>[...root.querySelectorAll<HTMLElement>('button')]
        .filter(button=>button.getClientRects().length&&button.textContent?.trim()&&(button.scrollWidth>button.clientWidth+1||button.scrollHeight>button.clientHeight+1))
        .map(button=>button.textContent));
       assert.deepEqual(intensityClipping,[],engine+' '+width+' '+language+': intensity preview button clipping');
       if(engine==='chromium')await page.screenshot({path:output+'/'+width+'-'+language+'-intensity-preview.png'});
       await screen.locator('[data-action="panel-cancel"]').click();
       await screen.locator('[data-action="preview-media-intensity"]').waitFor();
       await screen.locator('[data-action="panel-cancel"]').click();
       await screen.locator('nav [data-action="panel-tab"][data-id="cues"]').click();
      }
      const audit=await page.evaluate(({untranslated,width})=>{
       const leaks:string[]=[],clipped:string[]=[],texts:string[]=[];
       const visible=(el:Element)=>el.getClientRects().length>0&&getComputedStyle(el).visibility!=='hidden';
       const walker=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);
       while(walker.nextNode()){
        const node=walker.currentNode,element=node.parentElement;
        if(!element||!visible(element)||element.closest('script,style,svg'))continue;
        const text=node.textContent?.trim()??'';if(text)texts.push(text);
        if(untranslated.includes(text))leaks.push(text);
       }
       for(const el of document.querySelectorAll('[aria-label],[title],[placeholder]'))if(visible(el))for(const attr of ['aria-label','title','placeholder']){
        const text=el.getAttribute(attr);if(text&&untranslated.includes(text))leaks.push(attr+': '+text);
       }
       if(document.documentElement.scrollWidth>innerWidth+1)clipped.push('document horizontal overflow');
       if(width>760)for(const button of document.querySelectorAll<HTMLButtonElement>('main>nav button')){
        const icon=button.querySelector('svg'),box=button.getBoundingClientRect();
        if(getComputedStyle(button).textAlign!=='left')clipped.push('sidebar alignment');
        if(icon&&icon.getBoundingClientRect().width<16)clipped.push('sidebar icon shrank');
        for(const node of button.childNodes)if(node.nodeType===Node.TEXT_NODE){
         const range=document.createRange();range.selectNodeContents(node);
         for(const rect of range.getClientRects())if(rect.left<(icon?.getBoundingClientRect().right??box.left)+5||rect.right>box.right+1)clipped.push('sidebar label overflow: '+node.textContent);
        }
       }
       for(const button of document.querySelectorAll<HTMLElement>('[data-section] button'))if(visible(button)&&button.textContent?.trim()&&button.scrollWidth>button.clientWidth+1)clipped.push('button text overflow: '+button.textContent);
       const heading=document.querySelector('[data-section] h1')?.textContent??'';
       return {leaks:[...new Set(leaks)],clipped:[...new Set(clipped)],heading,texts};
      },{untranslated,width});
      const report={engine,width,configured,language,route,...audit};reports.push(report);
      if(audit.leaks.length||audit.clipped.length){await page.screenshot({path:output+'/failure-'+engine+'-'+width+'-'+configured+'-'+language+'-'+route+'.png'});throw Error(JSON.stringify(report));}
      if(engine==='chromium'&&language==='fr'&&['overview','pages','display','network','firmware'].includes(route))await page.screenshot({path:output+'/'+width+'-'+configured+'-fr-'+route+'.png'});
      assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);assert.equal(JSON.stringify(profile),baseline);
     }
    }
    await page.reload();
    await page.locator('#admin-login:not([disabled])').fill('02ABCDEF1234');await page.locator('[data-action="admin-login"]').click();
    await page.locator('body[data-authorized="true"]').waitFor();
    await page.waitForFunction(()=>document.documentElement.lang==='es');
    assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);assert.equal(JSON.stringify(profile),baseline);
    console.log(JSON.stringify({engine,width,configured,locales:3,routes:routes.length,mutations:0,passed:true}));
   }finally{await context.close();await writeFile(output+'/report.json',JSON.stringify(reports,null,2));}
  }
 }finally{await browser.close();}
}
