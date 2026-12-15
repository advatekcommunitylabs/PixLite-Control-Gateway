/* Disposable index.html context only. The Simulator owns all test fixtures. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name)};
  const until=async f=>{for(let i=0;i<400;i++){if(f())return;await new Promise(r=>setTimeout(r,20))}throw Error('Preview workspace timeout')};
  const click=(selector,win=window)=>{const e=win.document.querySelector(selector);if(!e||e.disabled)throw Error('Unavailable '+selector);e.click()};
  const input=(selector,value,type='input',win=window)=>{const e=win.document.querySelector(selector);if(!e)throw Error('Missing '+selector);e.value=value;e.dispatchEvent(new win.Event(type,{bubbles:true}))};
  const section=id=>click(`#sidebar [data-id="${id}"]`);
  let peer;
  try{
    await until(()=>!state().session.boot.active);
    peer=window.open('./simulator.html','spa-preview-boundary-test');
    await until(()=>peer?.TouchMock&&!peer.TouchMock.snapshot().session.boot.active&&peer.document.querySelector('[data-mock-creator]'));
    const ps=()=>peer.TouchMock.snapshot(),pc=s=>click(s,peer),pi=(s,v,type='input')=>input(s,v,type,peer);
    pc('[data-action="reset"]');pc('[data-action="reset-confirm"]');await until(()=>state().saved.targets.length===2);
    input('#admin-login','0000');click('#web-access [data-action="admin-login"]');await until(()=>state().admin.authorized);
    click('#panel-screen [data-action="panel-tab"][data-id="more"]');click('#panel-screen [data-action="panel-web-access"]');
    check('Authenticated configured web preview offers no setup code or reveal control',state().admin.initialCode&&!document.querySelector('#panel-screen .p-admin-code,#panel-screen [data-action="panel-reveal-code"]'));
    const reveal=document.createElement('button');reveal.dataset.action='panel-reveal-code';document.querySelector('#panel-screen').append(reveal);reveal.click();reveal.remove();
    check('A synthetic reveal cannot expose the configured code in the web interface',!document.querySelector('#panel-screen .p-admin-code'));
    click('#panel-screen [data-action="panel-cancel"]');
    check('A single short notice identifies the device SPA as a preview',document.querySelectorAll('.demo-ribbon').length===1&&document.querySelector('.demo-ribbon').textContent.includes('PREVIEW'));
    const fixtureSelectors='[data-mock-creator],[data-action="virtual-create"],[data-action="virtual-remove"],[data-sd-inserted],[data-aux-mode],[data-monitor-condition],[data-firmware-scenario],[data-action="firmware-confirm"],[data-action="firmware-rollback"]';
    const routes=['overview','devices','groups','pages','display','visibility','controls','protection','network','backup','firmware','diagnostics'];
    for(const id of routes){
      section(id);
      check('Device page has no fixture controls: '+id,!document.querySelector('#editor').querySelector(fixtureSelectors));
      check('Device page omits engineering notes: '+id,!/Server authentication|Board profile|flash layout|SHA-256|signature verification|Read-only fixture|OFFLINE SIMULATION|Simulated activity/.test(document.querySelector('#editor').textContent));
    }
    section('devices');
    check('The host SPA does not load the Simulator creator module',!performance.getEntriesByType('resource').some(r=>r.name.includes('virtual-creator')||r.name.includes('/simulator-')));
    const baseline=JSON.stringify({saved:state().saved,virtual:state().virtual,runtime:state().runtime});
    for(const action of ['virtual-create','virtual-remove','reset-confirm']){
      const button=document.createElement('button');button.dataset.action=action;button.dataset.id='facade';document.querySelector('#editor').append(button);button.click();button.remove();
    }
    const field=document.createElement('select');field.dataset.sdInserted='facade';field.innerHTML='<option value="false">false</option>';document.querySelector('#editor').append(field);field.dispatchEvent(new Event('change',{bubbles:true}));field.remove();
    check('Device-side attempts cannot create, remove, reset or alter fixtures',JSON.stringify({saved:state().saved,virtual:state().virtual,runtime:state().runtime})===baseline);
    pc('[data-action="virtual-remove"][data-id="studio"]');await until(()=>!state().virtual.present.includes('studio')&&!ps().virtual.present.includes('studio')&&!peer.document.querySelector('[data-action="virtual-create"]').disabled);
    pi('#virtual-profile','studio','change');pi('#virtual-name','Example third controller');pi('#virtual-ip','192.0.2.63');pc('[data-action="virtual-create"]');await until(()=>state().virtual.present.includes('studio'));
    click('[data-action="discover"]');check('Simulator creation still requires explicit adoption',!state().saved.targets.some(t=>t.id==='studio')&&!!document.querySelector('[data-action="adopt"][data-id="studio"]'));
    click('[data-action="adopt"][data-id="studio"]');click('#workspace-save [data-action="save"]');await until(()=>ps().saved.targets.length===3);
    check('Creation, discovery, adoption and save send no output action',!state().lastResult&&!ps().lastResult&&state().runtime.facade.mode==='Live');
    pi('[data-sd-inserted="facade"]','false','change');await until(()=>!state().runtime.facade.sdInserted);
    check('Simulator card controls still reach the device interface',document.querySelector('#editor').textContent.includes('No microSD'));
    pi('[data-sd-inserted="facade"]','true','change');await until(()=>state().runtime.facade.sdInserted);
    section('controls');input('[data-control-target]','facade','change');input('[aria-label="Web hex color"]','#112233');click('#editor [data-action="colour-apply"]');await until(()=>state().lastResult?.status==='Verified'&&ps().runtime.facade.color==='#112233');
    check('Explicit device actions still update the Simulator',ps().lastResult.status==='Verified');
    await until(()=>ps().activity?.length>0);
    section('diagnostics');check('Engineering activity is shown only in Simulator',!document.querySelector('#editor [data-action="clear-log"]')&&!!peer.document.querySelector('[data-simulator-activity]'));
    const outputState=()=>JSON.stringify(Object.fromEntries(Object.entries(state().runtime).map(([id,r])=>[id,Object.fromEntries(['mode','media','color','colorChannels','pixels','aux','pixelsOverride','auxOverride'].map(key=>[key,r[key]]))])));
    const output=outputState();
    section('firmware');const transfer=new DataTransfer();transfer.items.add(new File([new Uint8Array([1,2,3,4])],'example.bin'));document.querySelector('#firmware-file').files=transfer.files;document.querySelector('#firmware-file').dispatchEvent(new Event('change',{bubbles:true}));await until(()=>!!state().firmware.sha256&&ps().firmware.sha256===state().firmware.sha256);
    check('File selection keeps the fingerprint in Simulator, outside the SPA',!document.querySelector('#editor').textContent.includes(state().firmware.sha256)&&peer.document.querySelector('.simulator-notes').textContent.includes(state().firmware.sha256));
    click('[data-action="firmware-start"]');await until(()=>ps().firmware.awaitingBoot);
    check('Test restart controls appear only in Simulator',!document.querySelector('#editor [data-action="firmware-confirm"]')&&!!peer.document.querySelector('[data-test-restart]'));
    pc('[data-action="firmware-confirm"]');await until(()=>!state().firmware.awaitingBoot);
    check('Simulator restart completion releases the SPA update lock',document.querySelector('#editor').textContent.includes('Preview complete')&&!state().firmware.running);
    check('Update selection and completion preserve controller output',outputState()===output);
    const record=JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1'));
    check('Activity does not expose the administrator verifier',!record.adminPasscode||!JSON.stringify(ps().activity).includes(record.adminPasscode.hash));
    for(const locale of ['fr','es','en-US']){
      click('header details summary');click(`[data-language="${locale}"][data-language-source="header"]`);await until(()=>document.documentElement.lang===locale&&peer.document.documentElement.lang===locale);
      for(const id of routes){section(id);check(locale+' page keeps fixtures out: '+id,!document.querySelector('#editor').querySelector(fixtureSelectors))}
      check(locale+' Simulator notes are localized',peer.document.querySelector('.simulator-notes summary').textContent===(locale==='fr'?'Détails de l’aperçu':locale==='es'?'Detalles de la vista previa':'Preview details'));
    }
    return {passed:checks.length,checks};
  }catch(error){return {passed:checks.length,checks,error:error.message}}
  finally{if(peer&&!peer.closed)peer.close()}
}
