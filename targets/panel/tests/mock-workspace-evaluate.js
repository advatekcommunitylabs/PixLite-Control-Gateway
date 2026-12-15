/* Disposable host-preview context only, starting on index.html. Opens and closes
   a same-origin Simulator window. Never use a user's assessment profile. */
async () => {
  const checks=[], state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const until=async f=>{for(let i=0;i<250;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Workspace timeout waiting for '+f.toString());};
  const click=(s,doc=document)=>{const e=doc.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,value,type='input',win=window)=>{const e=win.document.querySelector(s);e.value=value;e.dispatchEvent(new win.Event(type,{bubbles:true}));};
  const section=id=>click(`[data-action="section"][data-id="${id}"]`);
  const signIn=async()=>{if(state().admin.authorized)return;const raw=JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1'));input('#admin-login',raw.initialAdminCode);click('#web-access [data-action="admin-login"]');await until(()=>state().admin.authorized);};
  await until(()=>!state().session.boot.active);
  check('Device SPA is the default surface with a real overview route',document.body.dataset.surface==='web'&&!!document.querySelector('[data-id="overview"]'));
  check('Panel preview is open by default in a fresh web session',document.body.dataset.preview==='true');
  await signIn();section('backup');click('[data-action="factory-reset"]');click('[data-action="factory-reset-confirm"]');await signIn();
  for(const id of ['overview','devices','pages','groups','controls','visibility','protection','display','network','firmware','backup','diagnostics']) {
    section(id);check('SPA route renders '+id,document.querySelector('#editor').dataset.section===id&&location.hash==='#/'+id);
  }
  check('Simulator fixture controls are absent from device configuration',!document.querySelector('#editor [data-sd-inserted],#editor [data-monitor-condition],#editor [data-pixel-colour-type],#editor [data-address-source],#editor [data-firmware-scenario]'));
  section('overview');
  if(document.body.dataset.preview!=='true')click('[data-action="toggle-preview"]');
  check('The SPA retains a visible 480-square panel preview',getComputedStyle(document.querySelector('.preview')).display!=='none'&&document.querySelector('#panel-screen').offsetWidth===480&&document.querySelector('#panel-screen').offsetHeight===480);
  click('[data-action="toggle-preview"]');
  check('Preview can collapse without changing saved settings',getComputedStyle(document.querySelector('.preview')).display==='none'&&state().saved.targets.length===0);
  let peer, failure;
  try {
    peer=window.open('./simulator.html','advatek-workspace-test');
    if(!peer)throw Error('Allow the test Simulator window in this disposable context');
    await until(()=>peer.TouchMock&&!peer.TouchMock.snapshot().session.boot.active&&peer.document.querySelector('#virtual-profile'));
    const ps=()=>peer.TouchMock.snapshot(),pc=s=>click(s,peer.document),pi=(s,v,type='input')=>input(s,v,type,peer);
    check('Simulator exposes virtual hardware independently of the device SPA',peer.document.body.dataset.surface==='simulator'&&getComputedStyle(peer.document.querySelector('#editor')).display==='none'&&!!peer.document.querySelector('[data-action="virtual-create"]'));
    for(const id of ['facade','garden','studio']){const e=peer.document.querySelector(`[data-action="virtual-remove"][data-id="${id}"]`);if(e)e.click();}
    await until(()=>state().virtual.present.length===0);
    pi('#virtual-profile','facade','change');pi('#virtual-name','Venue A4');pi('#virtual-ip','192.0.2.10.....');pc('[data-action="virtual-create"]');
    check('Virtual creation validates the controller IP',ps().virtual.present.length===0);
    pi('#virtual-ip','192.0.2.61');pc('[data-action="virtual-create"]');await until(()=>state().virtual.present.includes('facade'));
    section('devices');click('[data-action="discover"]');
    check('Device discovery sees only created virtual controllers',document.querySelectorAll('[data-action="adopt"]').length===1&&document.querySelector('#editor').textContent.includes('Venue A4')&&document.querySelector('#editor').textContent.includes('192.0.2.61'));
    click('[data-action="adopt"][data-id="facade"]');await until(()=>ps().draft.targets.length===1);
    check('Adoption and cross-tab draft preview do not save or send commands',state().saved.targets.length===0&&ps().saved.targets.length===0&&!state().lastResult&&state().runtime.facade.mode==='Live');
    click('#workspace-save [data-action="save"]');await until(()=>ps().saved.targets.length===1);
    check('Saving updates the separate panel without output replay',ps().saved.targets[0].name==='Venue A4'&&!peer.document.querySelector('.p-setup')&&ps().runtime.facade.mode==='Live');
    check('Commissioned workspace header omits the setup address',document.querySelector('#workspace-device').textContent===state().network.hostname);
    section('network');check('Network settings retain the panel address',document.querySelector('#workspace-device').textContent.startsWith(state().network.hostname+' · '));
    section('display');input('[data-field="brightness"]','80');pc('[data-action="preview-draft"]');await until(()=>ps().draft.display.brightness===80);
    check('Unsaved display changes reach only the draft preview',state().saved.display.brightness!==80&&ps().saved.display.brightness!==80&&ps().previewDraft);
    click('#workspace-save [data-action="save"]');await until(()=>ps().saved.display.brightness===80);pc('[data-action="preview-saved"]');
    section('groups');click('[data-action="add-group"]');input('[data-group-name]','Lobby','input');click('#workspace-save [data-action="save"]');await until(()=>ps().saved.groups.some(g=>g.name==='Lobby'));
    check('New groups can be configured from an empty profile',state().saved.groups[0].members.join(',')==='facade');
    section('pages');click('[data-action="add-cue"]');input('[data-field="cue-action"]','live','change');input('[data-field="cue-label"]','Venue live');click('#workspace-save [data-action="save"]');await until(()=>ps().saved.pages[0].cues.some(q=>q.label==='Venue live'));
    check('Cue creation and labels propagate after Save',peer.document.querySelector('#panel-screen').textContent.includes('Venue live')&&!state().lastResult);
    section('controls');input('[aria-label="Web hex color"]','#123456');await until(()=>!document.querySelector('#editor [data-action="colour-apply"]').disabled);click('#editor [data-action="colour-apply"]');await until(()=>state().lastResult?.status==='Verified'&&ps().runtime.facade.color==='#123456');
    check('One explicit web command updates the virtual panel state',ps().runtime.facade.mode==='Colour'&&ps().lastResult.status==='Verified');
    click('[data-action="web-results"]');check('SPA shows controller outcomes without needing Simulator',document.querySelector('#web-dialog').textContent.includes('Venue A4')&&document.querySelector('#web-dialog').textContent.includes('Verified'));click('[data-action="dialog-close"]');
    pi('[data-sd-inserted="facade"]','false','change');await until(()=>!state().runtime.facade.sdInserted);
    check('Simulator card removal updates the device interface without a new command',document.querySelector('#editor').textContent.includes('No microSD')&&state().runtime.facade.mode==='Colour');
    click('[data-action="panel-tab"][data-id="more"]');click('[data-action="device-power"]');section('diagnostics');pi('[data-monitor-condition="facade"]','no-power','change');await until(()=>document.querySelector('#panel-screen .power-summary')?.textContent.includes('0.0 A'));
    check('Monitoring conditions propagate to the panel preview',document.querySelector('#panel-screen').textContent.includes('No bank power'));
    pi('[data-monitor-condition="facade"]','normal','change');
    const nativePeerNow=peer.performance.now.bind(peer.performance);
    try {
      Object.defineProperty(peer.performance,'now',{configurable:true,value:()=>nativePeerNow()+301000});
      try { await until(()=>ps().session.asleep&&state().session.asleep); }
      catch(error) {
        const view=(win,snapshot)=>({now:win.performance.now(),hidden:win.document.hidden,
          session:snapshot.session,previewDraft:snapshot.previewDraft,idle:snapshot.saved.display.idle,
          wakeEnabled:snapshot.saved.display.appearance.wakeEnabled});
        throw Error(error.message+' '+JSON.stringify({web:view(window,state()),simulator:view(peer,ps())}));
      }
      click('#panel-screen .p-wake');await until(()=>!ps().session.asleep&&!state().session.asleep);
      await new Promise(r=>setTimeout(r,1100));
      check('Waking either preview resets shared inactivity without changing outputs',!ps().session.asleep&&!state().session.asleep&&state().runtime.facade.mode==='Colour');
    } finally {delete peer.performance.now;}
    section('display');input('[data-appearance="wakeTitle"]','Keep my draft');
    pc('[data-action="factory-reset"]');pc('[data-action="factory-reset-confirm"]');await until(()=>!document.querySelector('#external-change').hidden);
    check('A remote reset preserves an unsaved editor draft',state().draft.display.appearance.wakeTitle==='Keep my draft'&&state().saved.targets.length===1);
    // The profile notice can arrive over BroadcastChannel before the credential
    // storage event. Reauthenticate only after the prior session is revoked.
    await until(()=>!state().admin.authorized);
    check('Remote credential reset revokes the old session before reauthentication',!state().admin.authorized);
    await signIn();check('Reauthentication preserves the remotely reset committed profile',JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1')).config.targets.length===0);
    const remoteProfile=localStorage.getItem('advatek-touch-offline-mock-v1');
    click('[data-language="es"][data-language-source="header"]');await until(()=>document.documentElement.lang==='es');
    check('Language recovery does not overwrite a queued external profile',localStorage.getItem('advatek-touch-offline-mock-v1')===remoteProfile&&state().draft.display.appearance.wakeTitle==='Keep my draft');
    click('[data-language="en-US"][data-language-source="header"]');await until(()=>document.documentElement.lang==='en-US');
    click('[data-action="load-external"]');click('[data-action="dialog-close"]');
    check('Cancelling external reload retains the draft',state().draft.display.appearance.wakeTitle==='Keep my draft');
    click('[data-action="load-external"]');click('[data-action="load-external-confirm"]');await until(()=>state().saved.targets.length===0);
    check('Explicit external reload adopts the latest saved profile',state().draft.display.appearance.wakeTitle!=='Keep my draft'&&document.querySelector('#external-change').hidden);
    check('Host bridge does not share administrator authorization',!state().admin.authorized&&!ps().admin.authorized);
  } catch(error) {failure=error.message;}
  finally {window.WorkspaceTestResult={passed:checks.length,checks,...(failure?{error:failure}:{})};if(peer&&!peer.closed)peer.close();}
  return window.WorkspaceTestResult;
}
