/* Disposable Simulator production preview only. Delayed local work and fake
   credentials exercise reset/session boundaries. No device transport. */
async () => {
  const checks=[],state=()=>TouchMock.snapshot(),q=s=>document.querySelector(s);let web,failure;
  const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  const wait=async f=>{for(let i=0;i<300;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Audit timeout');};
  const click=(s,w=window)=>{const e=w.document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='input',w=window)=>{const e=w.document.querySelector(s);if(!e)throw Error('Missing '+s);e.value=v;e.dispatchEvent(new w.Event(type,{bubbles:true}));};
  const toggle=(s,v,w=window)=>{const e=w.document.querySelector(s);e.checked=v;e.dispatchEvent(new w.Event('change',{bubbles:true}));};
  const section=(id,w=window)=>click(`[data-action="section"][data-id="${id}"]`,w);
  const reset=()=>{click('[data-action="reset"]');click('[data-action="reset-confirm"]');};
  const upload=b=>{const d=new DataTransfer();d.items.add(new File([JSON.stringify(b)],'audit.json',{type:'application/json'}));const e=q('#import-file');e.files=d.files;e.dispatchEvent(new Event('change',{bubbles:true}));};
  try {
    await wait(()=>!state().session.boot.active);reset();section('display');toggle('[data-lock="enabled"]',true);input('#new-passcode','2468');input('#confirm-passcode','2468');
    const native=crypto.subtle.deriveBits.bind(crypto.subtle);let release,finished=false;const hold=new Promise(r=>release=r);
    crypto.subtle.deriveBits=async(...args)=>{await hold;try{return await native(...args);}finally{finished=true;}};
    try {
      click('[data-action="save"]');
      check('Pending passcode save keeps the editor inert and global Save disabled',q('#editor').inert&&q('#workspace-save [data-action="save"]').disabled);
      click('[data-action="factory-reset"]');click('[data-action="factory-reset-confirm"]');release();await wait(()=>finished);await new Promise(r=>setTimeout(r,30));
      check('A late save cannot resurrect controllers or passcodes after factory reset',state().saved.targets.length===0&&!state().session.passcodeConfigured&&state().saved.pages[0].cues.length===0);
    } finally {release();crypto.subtle.deriveBits=native;}
    reset();section('pages');input('[data-field="page-name"]','Unsaved page');
    const backup=TouchMockModel.backup(state().saved,state().network);backup.config.pages[0].name='Stale import';
    const NativeReader=window.FileReader;let finishRead;
    window.FileReader=class{readAsText(){finishRead=()=>{this.result=JSON.stringify(backup);this.onload();};}};
    try {upload(backup);click('[data-action="discard"]');finishRead();check('Discard wins over an older asynchronous backup import',state().draft.pages[0].name===state().saved.pages[0].name&&!state().lastResult);}finally{window.FileReader=NativeReader;}
    section('network');input('#admin-login','0000');click('[data-action="admin-login"]');await wait(()=>state().admin.authorized);
    input('[data-network="mode"]','static','change');input('[data-network="ip"]','192.0.2.43');click('[data-action="network-apply"]');click('[data-action="network-keep"]');
    input('[data-network="ip"]','192.0.2.44');click('[data-action="network-apply"]');
    const deadlineNow=performance.now.bind(performance);Object.defineProperty(performance,'now',{configurable:true,value:()=>deadlineNow()+120001});
    try{click('[data-action="network-keep"]');check('Late network confirmation rolls back even before a delayed timer callback',!state().candidate&&state().network.ethernet.ip==='192.0.2.43');}finally{delete performance.now;}
    section('devices');click('[data-action="discover"]');click('[data-action="adopt"][data-id="studio"]');click('[data-action="save"]');
    check('Adopting a controller cannot save an IP conflict with the active static panel',state().saved.targets.length===2&&state().draft.targets.length===3&&q('#editor .error-box').textContent.includes('already assigned'));
    reset();const c=TouchMockModel.defaults();c.groups=[];c.pages.forEach(p=>p.cues=[]);c.visibility.media.garden={scene:['Welcome.scn']};c.protection.media.garden={scene:{'Welcome.scn':{enabled:true,message:'Garden warning'}}};
    upload(TouchMockModel.backup(c,state().network));await wait(()=>state().draft.groups.length===0);click('[data-action="save"]');section('devices');click('[data-action="remove-target"][data-id="garden"]');click('[data-action="save"]');
    check('Removing a controller cleans both hidden files and protected-file rules',state().saved.targets.length===1&&!state().saved.visibility.media.garden&&!state().saved.protection.media.garden);
    reset();for(const id of ['facade','garden','studio'])click(`[data-action="virtual-remove"][data-id="${id}"]`);
    click('[data-action="factory-reset"]');click('[data-action="factory-reset-confirm"]');
    web=window.open('./index.html#/devices','audit-device-interface');await wait(()=>web.TouchMock&&!web.TouchMock.snapshot().session.boot.active);
    const ws=()=>web.TouchMock.snapshot(),element=s=>web.document.querySelector(s),code=JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1')).initialAdminCode;
    const login=async pin=>{input('#admin-login',pin,'input',web);click('#web-access [data-action="admin-login"]',web);await wait(()=>!ws().admin.busy);};
    await login(code);section('devices',web);
    check('Host PixLites page keeps fixture creation in Simulator',!element('[data-mock-creator]')&&!!document.querySelector('[data-mock-creator]'));
    input('#virtual-profile','facade','change');input('#virtual-name','<b>Venue A4</b>','input');input('#virtual-ip','192.0.2.61','input');click('[data-action="virtual-create"]');
    await wait(()=>state().virtual.present.includes('facade')&&ws().virtual.meta.facade?.name==='<b>Venue A4</b>');
    check('Creating a fixture in Simulator reaches the device interface without saving',state().saved.targets.length===0&&ws().saved.targets.length===0&&state().virtual.meta.facade.name==='<b>Venue A4</b>');
    click('[data-action="discover"]',web);
    check('Discovered controller names are literal text, never injected markup',element('#editor').textContent.includes('<b>Venue A4</b>')&&!element('#editor h3 b'));
    click('[data-action="adopt"][data-id="facade"]',web);click('#workspace-save [data-action="save"]',web);await wait(()=>state().saved.targets.length===1);
    check('Explicit adoption and Save persist the mock fixture without output',ws().saved.targets[0].ip==='192.0.2.61'&&!ws().lastResult&&!state().lastResult);
    const storage=Object.getPrototypeOf(web.sessionStorage),set=storage.setItem;
    try{storage.setItem=function(){throw Error('Simulated storage denied');};const before=web.document.body.dataset.preview;click('[data-action="toggle-preview"]',web);check('Preview remains usable when session storage writes fail',web.document.body.dataset.preview!==before);}finally{storage.setItem=set;}
    section('network',web);click('[data-action="admin-logout"]',web);for(let i=0;i<5;i++)await login('1111');
    check('Five failed SPA sign-ins remain rejected without an admin delay',!ws().admin.authorized&&!ws().admin.cooldown&&!element('#admin-login').disabled);
    await login(code);section('protection',web);toggle('[data-media-protection="facade"][data-file="Welcome.scn"]',true,web);click('#workspace-save [data-action="save"]',web);section('controls',web);input('[data-control-target]','facade','change',web);click('#editor [data-action="media-select"][data-file="Welcome.scn"]',web);
    await wait(()=>element('#editor [data-action="media-play"]')&&!element('#editor [data-action="media-play"]').disabled);
    click('#editor [data-action="media-play"]',web);
    check('File confirmation is pending before the sign-out boundary',ws().session.confirmationPending);
    const logout=web.document.createElement('button');logout.dataset.action='admin-logout';web.document.body.append(logout);logout.click();logout.remove();
    check('Sign-out consumes pending playback confirmation without dispatch',!ws().session.confirmationPending&&!element('#web-dialog').open&&!ws().lastResult);
    await login(code);section('display',web);toggle('[data-lock="enabled"]',true,web);input('#new-passcode','2468','input',web);input('#confirm-passcode','2468','input',web);
    const revision=ws().saved.revision,derive=web.crypto.subtle.deriveBits.bind(web.crypto.subtle),clock=web.performance.now.bind(web.performance);
    // Expire at hash completion, before a throttled expiry timer can run.
    web.crypto.subtle.deriveBits=async(...args)=>{const bits=await derive(...args);Object.defineProperty(web.performance,'now',{configurable:true,value:()=>clock()+300001});return bits;};
    try{click('#workspace-save [data-action="save"]',web);await wait(()=>!element('#editor').inert);check('Passcode Save rechecks the admin deadline after hashing',ws().saved.revision===revision&&!ws().session.passcodeConfigured&&!ws().admin.authorized);}finally{web.crypto.subtle.deriveBits=derive;delete web.performance.now;}
    await login(code);section('backup',web);
    const beforeImport=JSON.stringify(ws().draft),late=TouchMockModel.backup(ws().saved,ws().network);late.config.pages[0].name='Expired import';
    const Reader=web.FileReader;let complete;
    web.FileReader=class{readAsText(){complete=()=>{this.result=JSON.stringify(late);this.onload();};}};
    try{
      const data=new web.DataTransfer();data.items.add(new web.File([JSON.stringify(late)],'late.json',{type:'application/json'}));const field=element('#import-file');field.files=data.files;field.dispatchEvent(new web.Event('change',{bubbles:true}));
      const instant=web.performance.now();Object.defineProperty(web.performance,'now',{configurable:true,value:()=>instant+300001});complete();
      check('Backup import rechecks the admin deadline before replacing a draft',JSON.stringify(ws().draft)===beforeImport&&!ws().admin.authorized);
    }finally{web.FileReader=Reader;delete web.performance.now;}
    const expire=()=>{const instant=web.performance.now();Object.defineProperty(web.performance,'now',{configurable:true,value:()=>instant+300001});};
    const selectFile=(selector,file)=>{const data=new web.DataTransfer();data.items.add(file);const field=element(selector);field.files=data.files;field.dispatchEvent(new web.Event('change',{bubbles:true}));};
    await login(code);section('firmware',web);
    const digest=web.crypto.subtle.digest.bind(web.crypto.subtle);
    web.crypto.subtle.digest=async(...args)=>{const bytes=await digest(...args);expire();return bytes;};
    try{selectFile('#firmware-file',new web.File([new Uint8Array([1,2,3,4])],'late.bin'));await wait(()=>!ws().firmware.loading);check('Expired firmware selection clears its pending state without installing a file',!ws().firmware.name&&!ws().admin.authorized);}finally{web.crypto.subtle.digest=digest;delete web.performance.now;}
    await login(code);check('Firmware selection is usable after signing in again',!element('[data-action="firmware-select"]').disabled);section('display',web);
    const palette=JSON.stringify(ws().draft.palette),text=web.File.prototype.text;
    web.File.prototype.text=async function(){const value=await text.call(this);expire();return value;};
    try{selectFile('#palette-file',new web.File([JSON.stringify({schemaVersion:1,name:'Late palette',accent:'#123456',colors:[{name:'Blue',value:'#123456'}]})],'late.json'));await wait(()=>!ws().admin.authorized);check('Palette import rechecks the admin deadline before changing a draft',JSON.stringify(ws().draft.palette)===palette);}finally{web.File.prototype.text=text;delete web.performance.now;}
    await login(code);section('display',web);
    const artwork=ws().draft.display.appearance.image,decode=web.HTMLImageElement.prototype.decode;
    web.HTMLImageElement.prototype.decode=async function(){await decode.call(this);expire();};
    try{const canvas=web.document.createElement('canvas');canvas.width=canvas.height=2;const bytes=Uint8Array.from(web.atob(canvas.toDataURL('image/png').split(',')[1]),c=>c.charCodeAt(0));selectFile('#splash-file',new web.File([bytes],'late.png',{type:'image/png'}));await wait(()=>!ws().admin.authorized);check('Artwork import rechecks the admin deadline before changing a draft',ws().draft.display.appearance.image===artwork);}finally{web.HTMLImageElement.prototype.decode=decode;delete web.performance.now;}
  } catch(error){failure=error.message;}
  finally{if(web&&!web.closed)web.close();window.AuditTestResult={passed:checks.length,checks,...(failure?{error:failure}:{})};}
  return window.AuditTestResult;
}
