/* More keeps operator actions separate from gated setup. Fixture-only credentials. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,value,type='input')=>{const e=document.querySelector(s);e.value=value;e.dispatchEvent(new Event(type,{bubbles:true}));};
  const until=async fn=>{for(let i=0;i<250;i++){if(fn())return;await new Promise(r=>setTimeout(r,20));}throw Error('Interaction timeout');};
  const outputs=()=>JSON.stringify(state().runtime);
  const more=()=>click('#panel-screen [data-action="panel-tab"][data-id="more"]');
  const pin=async code=>{for(const digit of code)click(`[data-action="panel-net-key"][data-id="${digit}"]`);click('[data-action="panel-net-login"]');await until(()=>!state().admin.busy);};
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');more();
  const initial=outputs(),network=JSON.stringify(state().network);
  check('More has one administration entry without a duplicate Network button',panel().querySelectorAll('[data-action="panel-admin"]').length===1&&!panel().querySelector('[data-action="panel-network"]'));
  check('Commissioned More keeps one configuration entry without repeating the setup IP',panel().querySelectorAll('[data-action="panel-web-access"]').length===1&&!panel().querySelector('.p-web-card').textContent.includes('192.0.2.10'));
  check('Lock is omitted without a configured screen passcode',!panel().querySelector('[data-action="panel-lock"]'));
  click('#panel-screen [data-action="panel-web-access"]');
  check('The configuration view retains the panel address',panel().querySelector('.p-web-access').textContent.includes('192.0.2.10'));
  check('Commissioned access hides the setup code and reveal control even with the initial credential',state().admin.initialCode&&!panel().querySelector('.p-web-access .p-admin-code')&&!panel().querySelector('[data-action="panel-reveal-code"]'));
  const reveal=document.createElement('button');reveal.dataset.action='panel-reveal-code';panel().append(reveal);reveal.click();reveal.remove();
  check('An injected reveal cannot expose a commissioned setup code',!panel().querySelector('.p-web-access .p-admin-code'));
  click('#panel-screen [data-action="panel-cancel"]');click('#panel-screen [data-action="panel-admin"]');
  check('Administration still requires the shared passcode',!!panel().querySelector('[data-action="panel-net-login"]')&&!panel().querySelector('[data-action="panel-network"]'));
  await pin('1111');
  check('A wrong code cannot expose network settings',!state().admin.authorized&&!panel().querySelector('[data-action="panel-network"]'));
  await pin('0000');
  check('Network is available inside authenticated Admin settings',state().admin.authorized&&!!panel().querySelector('.p-local-cue [data-action="panel-network"]'));
  click('#panel-screen .p-local-cue [data-action="panel-network"]');
  check('Opening Network changes no profile or lighting',!!panel().querySelector('.p-network')&&JSON.stringify(state().network)===network&&outputs()===initial&&!state().lastResult);
  click('#panel-screen [data-action="panel-net-close"]');
  click('#panel-screen [data-action="panel-sleep"]');
  check('Sleep is display-only',state().session.asleep&&outputs()===initial&&!state().lastResult);
  click('#panel-screen .p-wake');
  check('The first wake touch remains consumed',!state().session.asleep&&outputs()===initial&&!state().lastResult);
  click('[data-action="section"][data-id="display"]');
  const lock=document.querySelector('[data-lock="enabled"]');lock.checked=true;lock.dispatchEvent(new Event('change',{bubbles:true}));
  input('#new-passcode','3456');input('#confirm-passcode','3456');click('[data-action="save"]');await until(()=>state().session.passcodeConfigured);
  if(state().session.asleep)click('#panel-screen .p-wake');
  if(state().session.locked){for(const digit of '3456')click(`#panel-screen [data-action="pin-key"][data-id="${digit}"]`);click('#panel-screen [data-action="pin-unlock"]');await until(()=>!state().session.locked);}
  more();
  check('A configured screen lock appears with a lock icon',!!panel().querySelector('[data-action="panel-lock"] svg'));
  const body=panel().querySelector('.p-venue-more');
  check('Operator and setup groups fit without scrolling',body.scrollHeight<=body.clientHeight+1&&body.scrollWidth<=body.clientWidth);
  click('#panel-screen [data-action="panel-lock"]');
  check('Lock now requires the configured unlock code without changing lighting',state().session.locked&&!!panel().querySelector('.p-passcode')&&outputs()===initial&&!state().lastResult);
  return {passed:checks.length,checks};
}
