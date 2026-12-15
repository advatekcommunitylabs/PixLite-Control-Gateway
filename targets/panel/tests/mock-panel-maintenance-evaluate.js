/* Disposable Simulator context only. Never reset an assessment profile or log codes. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const wait=async fn=>{for(let i=0;i<300;i++){if(fn())return;await new Promise(r=>setTimeout(r,20));}throw Error('Maintenance timeout');};
  const originalNow=performance.now.bind(performance);let offset=0;
  const clock=()=>Object.defineProperty(performance,'now',{configurable:true,value:()=>originalNow()+offset});
  const lighting=()=>JSON.stringify(Object.fromEntries(Object.entries(state().runtime).map(([id,r])=>[id,{mode:r.mode,media:r.media,color:r.color,colorChannels:r.colorChannels,pixels:r.pixels,aux:r.aux,catalogue:r.catalogue,fixtureCatalogue:r.fixtureCatalogue}])));
  const more=()=>click('#panel-screen [data-action="panel-tab"][data-id="more"]');
  const inject=action=>{const e=document.createElement('button');e.dataset.action=action;panel().append(e);e.click();e.remove();};
  const login=async()=>{more();click('#panel-screen [data-action="panel-admin"]');for(const d of '0000')click(`[data-action="panel-net-key"][data-id="${d}"]`);click('[data-action="panel-net-login"]');await wait(()=>!state().admin.busy);check('Shared admin credential is required',state().admin.authorized);};
  const maintenance=()=>click('#panel-screen [data-action="local-maintenance"]');
  const review=()=>click('#panel-screen [data-action="local-reset-review"]');
  const ack=()=>{const e=panel().querySelector('[data-reset-ack]');e.checked=true;e.dispatchEvent(new Event('change',{bubbles:true}));};
  const fresh=()=>{offset=0;delete performance.now;click('[data-action="reset"]');click('[data-action="reset-confirm"]');};
  try {
    fresh();const untouched=JSON.stringify(state().saved),before=lighting();
    inject('factory-reset-confirm');inject('panel-reset-confirm');
    check('Injected panel reset without admin cannot erase setup',JSON.stringify(state().saved)===untouched&&lighting()===before);
    more();click('#panel-screen [data-action="panel-web-access"]');
    check('Commissioned access card omits the setup code and reveal action',!panel().querySelector('.p-admin-code')&&!panel().querySelector('[data-action="panel-reveal-code"]'));
    inject('panel-reveal-code');
    check('Injected reveal leaves a configured browser profile private',!panel().querySelector('.p-admin-code'));
    clock();offset=31000;await new Promise(r=>setTimeout(r,600));
    check('Configured setup code remains hidden after 30 seconds',!panel().querySelector('.p-admin-code'));
    offset=121000;await new Promise(r=>setTimeout(r,600));
    check('Configured setup code stays hidden after two minutes',!panel().querySelector('.p-admin-code')&&!panel().querySelector('[data-action="panel-reveal-code"]'));
    click('#panel-screen [data-action="panel-cancel"]');await login();maintenance();
    check('Backup guidance names the web export path',panel().textContent.includes('Export configuration')&&panel().textContent.includes('Passcodes are not included'));
    check('Maintenance fits the fixed panel',panel().querySelector('.p-maintenance').scrollHeight<=480);
    review();check('Reset requires acknowledgement',panel().querySelector('[data-action="panel-reset-confirm"]').disabled&&state().session.confirmationPending);
    check('Reset confirmation fits the fixed panel',panel().querySelector('.p-local-reset').scrollHeight<=480);
    inject('panel-reset-confirm');
    check('Synthetic unacknowledged confirmation cannot erase setup',JSON.stringify(state().saved)===untouched&&lighting()===before);
    review();ack();click('#panel-screen [data-action="local-maintenance"]');
    check('Cancel discards reset intent without output',!state().session.confirmationPending&&JSON.stringify(state().saved)===untouched&&lighting()===before);
    review();ack();offset+=31000;inject('panel-reset-confirm');
    check('Expired confirmation cannot erase setup',JSON.stringify(state().saved)===untouched&&!state().session.confirmationPending);
    review();ack();offset+=300001;inject('panel-reset-confirm');
    check('Expired admin authorization cannot erase setup',JSON.stringify(state().saved)===untouched&&!state().admin.authorized);
    fresh();click('[data-action="section"][data-id="display"]');await login();maintenance();review();ack();
    const oldRevision=state().saved.revision;
    const brightness=document.querySelector('[data-field="brightness"]');brightness.value='84';brightness.dispatchEvent(new Event('input',{bubbles:true}));
    click('[data-action="save"]');await wait(()=>!state().session.confirmationPending&&state().saved.revision>oldRevision);
    const revised=JSON.stringify(state().saved);inject('panel-reset-confirm');
    check('A saved revision change invalidates the previous reset intent',JSON.stringify(state().saved)===revised&&state().saved.targets.length===2&&state().saved.display.brightness===84);
    fresh();await login();maintenance();review();ack();
    const preserved=lighting();click('#panel-screen [data-action="panel-reset-confirm"]');
    check('Confirmed reset clears saved panel controllers and groups',!state().saved.targets.length&&!state().saved.groups.length);
    check('Confirmed reset restores automatic Ethernet',state().network.uplink==='ethernet'&&state().network.ethernet.mode==='dhcp');
    check('Reset ends admin access and protected intent',!state().admin.authorized&&!state().session.confirmationPending);
    const code=panel().querySelector('.p-admin-code strong')?.textContent;
    check('Reset restores the six-digit default admin code',code==='000000');
    check('Factory reset preserves controller playback and media',lighting()===preserved&&!state().lastResult);
    check('Factory reset returns to first-use setup',!!panel().querySelector('.p-setup'));
    const resetState=JSON.stringify(state().saved);inject('panel-reset-confirm');
    check('A consumed reset intent cannot be replayed to rotate credentials again',JSON.stringify(state().saved)===resetState&&panel().querySelector('.p-admin-code strong')?.textContent===code&&lighting()===preserved);
    more();click('#panel-screen [data-action="panel-network"]');
    for(const digit of code)click(`#panel-screen [data-action="panel-net-key"][data-id="${digit}"]`);
    click('#panel-screen [data-action="panel-net-login"]');await wait(()=>!state().admin.busy);
    check('The fresh reset credential authorizes a new session',state().admin.authorized);
    inject('panel-reset-confirm');
    check('Reauthentication cannot revive a consumed reset intent',JSON.stringify(state().saved)===resetState&&state().admin.authorized&&panel().querySelector('.p-admin-code strong')?.textContent===code&&lighting()===preserved);

  } finally {delete performance.now;}
  return {passed:checks.length,checks};
}
