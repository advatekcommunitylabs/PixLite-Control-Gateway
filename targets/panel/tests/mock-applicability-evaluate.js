/* Disposable Simulator context. Opens its own SPA window. No device transport. */
async () => {
  const checks=[],state=()=>TouchMock.snapshot();let web,failure;
  const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  const wait=async f=>{for(let i=0;i<250;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Applicability timeout');};
  const click=(s,w=window)=>{const e=w.document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='change',w=window)=>{const e=w.document.querySelector(s);if(!e)throw Error('Missing '+s);e.value=v;e.dispatchEvent(new w.Event(type,{bubbles:true}));};
  const section=id=>click(`#sidebar [data-id="${id}"]`,web);
  const ws=()=>web.TouchMock.snapshot(),element=s=>web.document.querySelector(s),card=k=>element(`[data-command-setting="${k}"]`);
  const output=()=>JSON.stringify(Object.values(state().runtime).map(r=>[r.mode,r.media,r.color,r.pixels,r.aux]));
  try {
    await wait(()=>!state().session.boot.active);click('[data-action="reset"]');click('[data-action="reset-confirm"]');const initial=output();
    web=window.open('./index.html','applicability-test');await wait(()=>web.TouchMock&&!ws().session.boot.active);
    input('#admin-login','0000','input',web);click('#web-access [data-action="admin-login"]',web);await wait(()=>ws().admin.authorized&&state().admin.configured);
    section('protection');
    check('Unchecked confirmation leaves its message greyed with an explanation',element('[data-protection-message="aux"]').disabled&&card('aux').textContent.includes('Enable confirmation'));
    const toggle=element('[data-protection="aux"]');toggle.checked=true;toggle.dispatchEvent(new web.Event('change',{bubbles:true}));input('[data-protection-message="aux"]','Confirm auxiliary levels.','input',web);click('#workspace-save [data-action="save"]',web);await wait(()=>state().saved.protection.commands.aux.enabled);
    check('One output among mixed controllers keeps the global Aux policy relevant',!element('[data-protection="aux"]').disabled&&card('aux').textContent.includes('Aux 1 outputs'));
    input('[data-aux-mode="facade"]','DMX512In');await wait(()=>element('[data-protection="aux"]').disabled);
    check('All-input Aux ports grey the complete policy card with a short reason',card('aux').dataset.unavailable==='true'&&card('aux').textContent.includes('configured as an input'));
    check('Disabled Aux settings retain their saved confirmation and message',element('[data-protection="aux"]').checked&&element('[data-protection-message="aux"]').disabled&&ws().draft.protection.commands.aux.message==='Confirm auxiliary levels.');
    const before=JSON.stringify(ws().draft.protection);const blocked=element('[data-protection="aux"]');blocked.disabled=false;blocked.checked=false;blocked.dispatchEvent(new web.Event('change',{bubbles:true}));
    input('[data-protection-message="aux"]','Must not replace','input',web);
    check('Synthetic edits cannot mutate an irrelevant confirmation policy',JSON.stringify(ws().draft.protection)===before);
    section('visibility');check('Visibility shows the same disabled Aux option and reason',element('[data-command-visibility="aux"]').disabled&&element('[data-command-visibility="aux"]').closest('label').textContent.includes('configured as an input'));
    const visible=ws().draft.visibility.commands.aux,hidden=element('[data-command-visibility="aux"]');hidden.disabled=false;hidden.checked=!visible;hidden.dispatchEvent(new web.Event('change',{bubbles:true}));
    check('Synthetic visibility changes are ignored for irrelevant commands',ws().draft.visibility.commands.aux===visible);
    input('[data-aux-mode="facade"]','Off');await wait(()=>element('[data-command-visibility="aux"]').closest('label').textContent.includes('No Aux 1 port'));
    check('Disabled Aux configuration is distinguished from input mode',element('[data-command-visibility="aux"]').disabled);
    input('[data-aux-mode="facade"]','DMX512Out');await wait(()=>!element('[data-command-visibility="aux"]').disabled);section('protection');
    check('Restoring output mode restores the previous policy without re-enabling it manually',!element('[data-protection="aux"]').disabled&&element('[data-protection="aux"]').checked&&element('[data-protection-message="aux"]').value==='Confirm auxiliary levels.');
    input('[data-sd-inserted="facade"]','false');await wait(()=>!ws().runtime.facade.sdInserted);
    check('One controller with media keeps global playback policies available',!element('[data-protection="scene"]').disabled);
    input('[data-sd-inserted="garden"]','false');await wait(()=>element('[data-protection="scene"]').disabled);
    check('No microSD greys scene and playlist policies with insertion guidance',element('[data-protection="playlist"]').disabled&&card('scene').textContent.includes('Insert a microSD'));
    for(const id of ['facade','garden'])input(`[data-sd-inserted="${id}"]`,'true');await wait(()=>!element('[data-protection="scene"]').disabled);
    for(const id of ['facade','garden'])for(const e of [...document.querySelectorAll(`[data-catalogue-file="${id}"][data-type="playlist"]`)]){const f=e.dataset.file,el=document.querySelector(`[data-catalogue-file="${id}"][data-file="${f}"]`);el.checked=false;el.dispatchEvent(new Event('change',{bubbles:true}));}
    await wait(()=>element('[data-protection="playlist"]').disabled);
    check('An empty playlist catalogue has a distinct explanation',card('playlist').textContent.includes('No playlists available')&&!element('[data-protection="scene"]').disabled);
    for(const id of ['facade','garden'])click(`[data-action="toggle-online"][data-id="${id}"]`);await wait(()=>!ws().runtime.facade.online);
    check('Offline status alone does not remove cached configuration capability',!element('[data-protection="scene"]').disabled&&!element('[data-protection="aux"]').disabled);
    for(const id of ['facade','garden'])input(`[data-pixel-colour-type="${id}"]`,'');await wait(()=>element('[data-protection="colour"]').disabled);
    check('Unknown pixel layouts grey colour policy with an explanation',card('colour').textContent.includes('layout is unavailable'));
    for(const id of ['facade','garden'])input(`[data-pixel-colour-type="${id}"]`,'RGB');await wait(()=>!element('[data-protection="colour"]').disabled);
    section('devices');check('White-role assignment is greyed for RGB with a reason',element('[data-white-order="facade"]').disabled&&element('[data-white-order="facade"]').closest('label').textContent.includes('Only used with RGB + W + X'));
    input('[data-white-order="facade"]','warm-cool','change',web);check('Unavailable white-role edits preserve configuration',(ws().draft.targets[0].whiteOrder||'unassigned')==='unassigned');
    input('[data-pixel-colour-type="facade"]','RGBWX');await wait(()=>!element('[data-white-order="facade"]').disabled);input('[data-white-order="facade"]','cool-warm','change',web);click('#workspace-save [data-action="save"]',web);await wait(()=>state().saved.targets[0].whiteOrder==='cool-warm');input('[data-pixel-colour-type="facade"]','RGB');await wait(()=>element('[data-white-order="facade"]').disabled);
    check('Existing W/X mapping survives a temporary incompatible pixel type',ws().saved.targets[0].whiteOrder==='cool-warm');
    check('Availability and policy edits never issue an output action',output()===initial&&!state().lastResult&&!ws().lastResult);
  }catch(error){failure=error.message;}
  finally{window.ApplicabilityTestResult={passed:checks.length,checks,...(failure?{error:failure}:{})};if(web&&!web.closed)web.close();}
  return window.ApplicabilityTestResult;
}
