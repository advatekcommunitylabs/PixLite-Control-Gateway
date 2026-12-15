/* Disposable host-preview Simulator only. Uses generated test codes internally.
   Never logs credentials. Opens and closes its own device-interface window. */
async () => {
  const checks=[],state=()=>TouchMock.snapshot();let web,failure;
  const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  const wait=async f=>{for(let i=0;i<300;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Admin/cue test timeout');};
  const click=(s,w=window)=>{const e=w.document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='input',w=window)=>{const e=w.document.querySelector(s);if(!e)throw Error('Missing '+s);e.value=v;e.dispatchEvent(new w.Event(type,{bubbles:true}));};
  const section=(id,w=window)=>click(`[data-action="section"][data-id="${id}"]`,w);
  const pin=code=>{for(const k of code)click(`[data-action="panel-net-key"][data-id="${k}"]`);click('[data-action="panel-net-login"]');};
  const login=async code=>{input('#admin-login',code,'input',web);click('#web-access [data-action="admin-login"]',web);await wait(()=>!web.TouchMock.snapshot().admin.busy);};
  const output=()=>JSON.stringify(Object.values(state().runtime).map(r=>[r.mode,r.media,r.color,r.colorChannels,r.pixels,r.aux]));
  try {
    await wait(()=>!state().session.boot.active);
    click('[data-action="factory-reset"]');click('[data-action="factory-reset-confirm"]');
    const initial=document.querySelector('.p-admin-code strong').textContent, untouched=output();
    check('Factory reset shows the default admin code on the unlocked setup screen',initial==='000000'&&!state().admin.authorized);
    check('Setup and code fit the fixed panel',document.querySelector('.p-setup').scrollHeight<=480);
    web=window.open('./index.html','admin-cue-review');await wait(()=>web.TouchMock&&!web.TouchMock.snapshot().session.boot.active);
    check('Web interface starts behind admin sign-in with no code disclosure',web.document.body.dataset.authorized==='false'&&!web.document.body.textContent.includes(initial)&&getComputedStyle(web.document.querySelector('.workspace')).display==='none');
    await login('99999999');check('Incorrect web code cannot open the SPA',!web.TouchMock.snapshot().admin.authorized&&web.document.querySelector('#web-access').textContent.includes('Incorrect'));
    await login(initial);await wait(()=>state().admin.configured);check('Generated panel code opens the complete web interface',web.TouchMock.snapshot().admin.authorized&&web.document.body.dataset.authorized==='true');
    click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-network"]');pin(initial);await wait(()=>!state().admin.busy);
    check('The identical code authorizes local administration',state().admin.authorized);click('[data-action="panel-net-close"]');
    check('Commissioning and both sign-ins issue no output action',output()===untouched&&!state().lastResult);
    if(!state().virtual.present.includes('facade')){input('#virtual-profile','facade','change');click('[data-action="virtual-create"]');}
    section('devices');click('[data-action="discover"]');click('[data-action="adopt"][data-id="facade"]');click('[data-action="save"]');
    await wait(()=>web.TouchMock.snapshot().saved.targets.length===1);
    if(!web.TouchMock.snapshot().admin.authorized)await login(initial);
    section('controls',web);await wait(()=>!web.document.querySelector('[data-action="colour-apply"]').disabled);
    check('Scenes and playlists have separate visible lists',web.document.querySelectorAll('#editor .media-catalogue').length===2&&web.document.querySelector('#editor [aria-label="Scenes"]')&&web.document.querySelector('#editor [aria-label="Playlists"]'));
    check('Media list labels omit extensions',![...web.document.querySelectorAll('#editor [data-action="media-select"]')].some(e=>/\.(pl|scn)\b/i.test(e.textContent)));
    const beforeSelect=output();click('[data-action="media-select"][data-file="Weekend.pl"]',web);check('Selecting a playlist changes no output',output()===beforeSelect);
    click('#editor [data-action="media-play"]',web);await wait(()=>web.TouchMock.snapshot().lastResult?.status==='Verified'&&state().runtime.facade.media==='Weekend.pl');
    check('Playback retains the actual protocol filename',state().runtime.facade.mode==='Playback');
    click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');pin(initial);await wait(()=>!state().admin.busy);
    click('[data-action="local-cues"]');click('[data-action="local-add"]');input('[data-local-label]','Local colour');input('[data-local-field="action"]','colour','change');click('[data-action="local-next"]');
    check('Local admin colour editor is fixed and has three channel sliders',document.querySelector('.p-local-colour').scrollHeight<=document.querySelector('.p-local-colour').clientHeight&&document.querySelectorAll('.p-local-colour [data-colour-channel]').length===3);
    const beforeSave=output();for(const [i,v] of [11,22,33].entries())input(`.p-local-colour [data-colour-channel="${i}"]`,String(v));click('[data-action="local-save"]');
    await wait(()=>web.TouchMock.snapshot().saved.pages[0].cues.some(q=>q.label==='Local colour'));
    const q=state().saved.pages[0].cues.find(q=>q.label==='Local colour');check('Local colour cue saves exact values without execution',q.action==='colour'&&q.colour.hex==='#0B1621'&&output()===beforeSave);
    click('[data-action="local-home"]');click('[data-action="panel-net-close"]');click('[data-action="panel-tab"][data-id="cues"]');click(`[data-action="cue"][data-id="${q.id}"]`);await wait(()=>state().lastResult?.status==='Verified');
    check('Explicit cue touch applies the saved colour',state().runtime.facade.color==='#0B1621'&&state().runtime.facade.mode==='Colour');
    if(!web.TouchMock.snapshot().admin.authorized)await login(initial);
    section('pages',web);click(`[data-action="select-cue"][data-id="${q.id}"]`,web);input('[data-cue-colour]','#ABCDEF','input',web);click('#workspace-save [data-action="save"]',web);await wait(()=>state().saved.pages[0].cues.find(c=>c.id===q.id).colour.hex==='#ABCDEF');
    check('The same colour cue can be edited on the web without changing playback',state().runtime.facade.color==='#0B1621');
    input('[data-pixel-colour-type="facade"]','RGBWX','change');await wait(()=>web.TouchMock.snapshot().runtime.facade.colorType==='RGBWX');
    section('devices',web);input('[data-white-order="facade"]','warm-cool','change',web);click('#workspace-save [data-action="save"]',web);await wait(()=>state().saved.targets[0].whiteOrder==='warm-cool');
    section('pages',web);click(`[data-action="select-cue"][data-id="${q.id}"]`,web);input('[data-cue-colour]','#446688','input',web);input('[data-cue-white="0"]','64','input',web);input('[data-cue-white="1"]','192','input',web);const beforeWhiteSave=output();click('#workspace-save [data-action="save"]',web);await wait(()=>state().saved.pages[0].cues.find(c=>c.id===q.id).colour.kind==='RGBCCT');
    check('RGBCCT cue configuration saves white roles and levels without operating outputs',output()===beforeWhiteSave&&state().saved.pages[0].cues.find(c=>c.id===q.id).colour.whites.join(',')==='64,192');
    click(`[data-action="cue"][data-id="${q.id}"]`);await wait(()=>state().runtime.facade.color==='#446688'&&state().lastResult.status==='Verified');
    check('Saved RGBCCT cue dispatch retains all five channels',state().runtime.facade.colorChannels.join(',')==='68,102,136,64,192');
    input('[data-pixel-colour-type="facade"]','RGB','change');const beforeMismatch=output();click(`[data-action="cue"][data-id="${q.id}"]`);
    check('Changed pixel layout blocks a saved colour cue without dropping white channels',output()===beforeMismatch&&document.querySelector('#toast').textContent.includes('layout changed'));
    click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');pin(initial);await wait(()=>!state().admin.busy);click('[data-action="local-cues"]');click(`[data-action="local-edit"][data-id="${q.id}"]`);input('[data-local-field="action"]','scene','change');click('[data-action="local-next"]');
    check('Scene assignment is a friendly media list',!!document.querySelector('[data-action="local-file"][data-file="Welcome.scn"]')&&!/\.scn/.test(document.querySelector('.p-local-cue').innerText));
    click('[data-action="local-file"][data-file="Welcome.scn"]');const beforeScene=output();click('[data-action="local-save"]');
    check('Reassigning a colour cue to a scene saves without replay',state().saved.pages[0].cues.find(c=>c.id===q.id).bindings.facade==='Welcome.scn'&&output()===beforeScene);
    click('[data-action="local-home"]');click('[data-action="panel-net-close"]');click('[data-action="panel-tab"][data-id="cues"]');click(`[data-action="cue"][data-id="${q.id}"]`);await wait(()=>state().lastResult?.status==='Verified'&&state().runtime.facade.mode==='Playback');
    check('Reassigned scene cue executes only after its own touch',state().runtime.facade.media==='Welcome.scn');
    if(!web.TouchMock.snapshot().admin.authorized)await login(initial);section('network',web);input('#admin-new','765432','input',web);input('#admin-confirm','765432','input',web);click('[data-action="admin-change"]',web);await wait(()=>!web.TouchMock.snapshot().admin.busy&&!state().admin.initialCode);
    click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-web-access"]');check('A custom code is not displayed or recoverable from backups',!document.querySelector('.p-admin-code')&&!JSON.stringify(TouchMockModel.backup(state().saved,state().network)).includes('765432')&&!JSON.stringify(state()).includes('765432'));
    const reveal=document.createElement('button');reveal.dataset.action='panel-reveal-code';document.querySelector('#panel-screen').append(reveal);reveal.click();reveal.remove();
    check('An injected reveal request cannot display a custom admin code',!document.querySelector('.p-web-access .p-admin-code')&&!document.querySelector('.p-web-access [data-action="panel-reveal-code"]')&&!document.querySelector('.p-web-access').textContent.includes('765432'));
    click('[data-action="panel-cancel"]');click('[data-action="panel-admin"]');pin(initial);await wait(()=>!state().admin.busy);check('Changing the web code retires the previous local code',!state().admin.authorized);pin('765432');await wait(()=>!state().admin.busy);check('The new web code works on the local panel',state().admin.authorized);click('[data-action="panel-net-close"]');
    click('[data-action="factory-reset"]');click('[data-action="factory-reset-confirm"]');await wait(()=>web.document.body.dataset.authorized==='false');
    const rotated=document.querySelector('.p-admin-code strong').textContent;check('Factory reset restores the default code and ends web access',rotated==='000000'&&rotated!=='765432'&&!state().saved.targets.length);
    await login('765432');check('Pre-reset credentials cannot reopen the web interface',!web.TouchMock.snapshot().admin.authorized);
    click('[data-action="panel-lock"]');check('Locked screen does not expose the reset code',!document.querySelector('.p-admin-code'));
  } catch(error){failure=error.message;}
  finally {window.AdminCueTestResult={passed:checks.length,checks,...(failure?{error:failure}:{})};if(web&&!web.closed)web.close();}
  return window.AdminCueTestResult;
}
