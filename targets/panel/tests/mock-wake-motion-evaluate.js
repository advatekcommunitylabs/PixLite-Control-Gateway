/* Disposable loopback profile, both motion preferences. No hardware transport. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const wait=async fn=>{for(let i=0;i<300;i++){if(fn())return;await new Promise(r=>setTimeout(r,20));}throw Error('Wake motion timeout');};
  const reduced=matchMedia('(prefers-reduced-motion: reduce)').matches;
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  const before=JSON.stringify(state().runtime);
  click('#panel-screen [data-action="panel-tab"][data-id="more"]');click('#panel-screen [data-action="panel-sleep"]');
  check('Sleep displays one touch-to-wake surface',state().session.asleep&&panel().querySelectorAll('.p-wake').length===1);
  const backdrop=panel().querySelector('.p-wake>.p-setup-backdrop');
  check('Default wake artwork is decorative and cannot intercept input',!!backdrop&&backdrop.getAttribute('aria-hidden')==='true'&&!backdrop.hasAttribute('tabindex')&&getComputedStyle(backdrop).pointerEvents==='none');
  check('Default corner graphics are static in both motion modes',getComputedStyle(backdrop,'::before').animationName==='none'&&getComputedStyle(backdrop,'::after').animationName==='none');
  if(!reduced)check('Entering sleep uses a restrained fade',getComputedStyle(panel().querySelector('.p-wake')).animationName==='wake-screen-in');
  click('#panel-screen .p-wake');
  check('First touch wakes without lighting output',!state().session.asleep&&JSON.stringify(state().runtime)===before&&!state().lastResult);
  if(reduced){
    check('Reduced motion wakes immediately without a visual copy',!panel().querySelector('.p-wake-exit,.p-wake-arrive'));
  } else {
    const visual=panel().querySelector('.p-wake-exit');
    check('Outgoing wake screen uses the short opacity fade',!!visual&&getComputedStyle(visual).animationName==='wake-screen-out'&&getComputedStyle(visual).animationDuration==='0.16s');
    check('Outgoing copy is hidden from assistive technology and noninteractive',visual.inert&&visual.getAttribute('aria-hidden')==='true'&&!visual.hasAttribute('role')&&!visual.querySelector('[data-action],[tabindex]')&&getComputedStyle(visual).pointerEvents==='none');
    check('Incoming controls fade in without moving the navigation bar',!!panel().querySelector('.p-wake-arrive')&&!panel().querySelector('.p-nav.p-wake-arrive'));
    click('#panel-screen [data-action="panel-tab"][data-id="cues"]');
    check('A repeated touch during the fade cannot navigate',panel().dataset.panelRoute==='more');
    const key=new KeyboardEvent('keydown',{key:'Enter',bubbles:true,cancelable:true});panel().querySelector('.p-nav button').dispatchEvent(key);
    check('Repeated keys are consumed during the wake fade',key.defaultPrevented);
    await new Promise(r=>setTimeout(r,280));
    check('Outgoing copy reaches zero opacity',getComputedStyle(visual).opacity==='0');
  }
  click('#panel-screen [data-action="panel-tab"][data-id="cues"]');
  check('Navigation works after wake and clears the visual copy',panel().dataset.panelRoute==='cues'&&!panel().querySelector('.p-wake-exit'));
  click('#panel-screen [data-action="panel-tab"][data-id="more"]');click('#panel-screen [data-action="panel-sleep"]');click('#panel-screen .p-wake');
  click('[data-action="preview-wake"]');await new Promise(r=>setTimeout(r,280));
  check('A newer sleep screen cannot be removed by stale wake completion',state().session.asleep&&!!panel().querySelector('.p-wake')&&!panel().querySelector('.p-wake-exit'));
  check('Sleep, wake and navigation never dispatch output',JSON.stringify(state().runtime)===before&&!state().lastResult);
  click('#panel-screen .p-wake');if(!reduced)await new Promise(r=>setTimeout(r,280));
  click('[data-action="section"][data-id="display"]');
  const enabled=document.querySelector('[data-lock="enabled"]');enabled.checked=true;enabled.dispatchEvent(new Event('change',{bubbles:true}));
  for(const selector of ['#new-passcode','#confirm-passcode']){const e=document.querySelector(selector);e.value='3456';e.dispatchEvent(new Event('input',{bubbles:true}));}
  click('[data-action="save"]');await wait(()=>state().session.passcodeConfigured);
  check('Protected sleep is still locked',state().session.locked&&state().session.asleep);
  click('#panel-screen .p-wake');
  check('Wake reveals the passcode screen without unlocking',state().session.locked&&!state().session.asleep&&!!panel().querySelector('.p-passcode'));
  if(!reduced)check('The passcode screen receives the same subtle entry',!!panel().querySelector('.p-passcode.p-wake-arrive'));
  check('Protected wake sends no output',JSON.stringify(state().runtime)===before&&!state().lastResult);
  return {passed:checks.length,checks};
}
