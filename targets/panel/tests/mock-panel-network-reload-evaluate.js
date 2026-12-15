/* Reload immediately after mock-panel-network-evaluate.js. */
async () => {
  for (let i = 0; i < 250 && window.TouchMock.snapshot().session.boot.active; i++) await new Promise(resolve => setTimeout(resolve, 20));
  if (window.TouchMock.snapshot().session.boot.active) throw Error('Startup did not settle');
  const checks=[],state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>document.querySelector(s).click();
  const login=async code=>{for(const c of code)click(`[data-action="panel-net-key"][data-id="${c}"]`);click('[data-action="panel-net-login"]');for(let i=0;i<200&&state().admin.busy;i++)await new Promise(r=>setTimeout(r,20));};
  check('Reload keeps custom credential status but ends the admin session',state().admin.configured&&!state().admin.initialCode&&!state().admin.authorized);
  check('Confirmed static address survives reload',state().network.ethernet.ip==='10.20.30.55'&&state().network.ethernet.mask==='255.255.255.0');
  click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');await login('0000');
  check('Reload does not re-enable the initial code',!state().admin.authorized);await login('8642');check('Saved custom code authorizes a fresh local session',state().admin.authorized);
  click('[data-action="panel-net-close"]');click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  check('Reset restores automatic addressing and initial 0000',state().network.ethernet.mode==='dhcp'&&state().admin.initialCode&&!state().admin.authorized&&!state().admin.configured);
  return {passed:checks.length,checks};
}
