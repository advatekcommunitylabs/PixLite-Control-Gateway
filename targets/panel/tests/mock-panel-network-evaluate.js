/* Disposable host Simulator production preview only. Local fixtures, no hardware. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='input')=>{const e=document.querySelector(s);e.value=v;e.dispatchEvent(new Event(type,{bubbles:true}));};
  const until=async f=>{for(let i=0;i<200;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('UI timeout');};
  const key=c=>click(`[data-action="panel-net-key"][data-id="${c}"]`);
  const login=async code=>{for(const c of code)key(c);click('[data-action="panel-net-login"]');await until(()=>!state().admin.busy);if(state().admin.authorized&&document.querySelector('.p-local-cue [data-action="panel-network"]'))click('.p-local-cue [data-action="panel-network"]');};
  const field=(name,value)=>{click(`[data-action="panel-net-field"][data-id="${name}"]`);click('[data-action="panel-net-clear"]');for(const c of value)key(c);click('[data-action="panel-net-done"]');};
  const open=()=>{click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');if(document.querySelector('.p-local-cue [data-action="panel-network"]'))click('.p-local-cue [data-action="panel-network"]');};
  const fixed=()=>{const e=document.querySelector('#panel-screen .p-network'),r=document.querySelector('#panel-screen').getBoundingClientRect();return e.scrollHeight<=e.clientHeight&&e.scrollWidth<=e.clientWidth&&[...e.querySelectorAll('button,input')].every(b=>b.offsetHeight>=48&&b.getBoundingClientRect().bottom<=r.bottom);};
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  const output=JSON.stringify(state().runtime);
  check('Factory networking is automatic Ethernet with initial code active',state().network.ethernet.mode==='dhcp'&&state().network.uplink==='ethernet'&&state().admin.initialCode&&!state().admin.authorized);
  click('[data-action="section"][data-id="network"]');input('[data-address-source]','autoip','change');click('[data-action="panel-tab"][data-id="more"]');
  click('#panel-screen [data-action="panel-web-access"]');
  check('Automatic fallback is visible in Configure in browser without a configuration write',document.querySelector('.p-web-access').textContent.includes('169.254.42.10')&&state().network.ethernet.mode==='dhcp');
  click('#panel-screen [data-action="panel-cancel"]');
  click('[data-action="panel-admin"]');
  check('Network keypad is gated and fits without scrolling',fixed()&&!!document.querySelector('[data-action="panel-net-login"]')&&!document.querySelector('[data-action="panel-net-mode"]'));
  await login('1111');check('Incorrect initial code stays locked',!state().admin.authorized&&document.querySelector('.p-net-error').textContent.includes('Incorrect'));
  const injected=document.createElement('button');injected.dataset.action='panel-net-mode';injected.dataset.id='static';document.body.append(injected);injected.click();injected.remove();
  check('Synthetic mode action cannot bypass authorization',state().networkDraft.ethernet.mode==='dhcp'&&!state().candidate);
  await login('0000');check('Initial 0000 signs in without enabling touchscreen unlocking',state().admin.authorized&&state().admin.initialCode&&!state().session.passcodeConfigured&&fixed());
  const raw=JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1'));
  check('Initial sign-in persists a salted verifier and no plaintext PIN',Object.keys(raw.adminPasscode).sort().join(',')==='hash,salt,version'&&raw.adminPasscode.hash.length===64&&!Object.hasOwn(raw,'pin'));
  click('[data-action="panel-net-mode"][data-id="static"]');
  check('Choosing Static creates a draft from the automatic address',state().network.ethernet.mode==='dhcp'&&state().networkDraft.ethernet.mode==='static'&&state().networkDraft.ethernet.ip==='169.254.42.10'&&state().networkDraft.ethernet.gateway==='');
  click('[data-action="panel-net-field"][data-id="ip"]');check('Numeric IP keypad fits without scrolling',fixed());click('[data-action="panel-net-field-cancel"]');
  field('ip','10.20.30.0');field('mask','255.255.255.0');click('[data-action="panel-net-apply"]');
  check('Invalid static host is rejected before apply',!state().candidate&&document.querySelector('.p-net-error').textContent.includes('usable'));
  field('ip','10.20.30.10');click('[data-action="panel-net-routing"]');check('Optional routing settings fit',fixed());field('gateway','10.20.30.1');field('dns','10.20.30.2');click('[data-action="panel-net-back"]');
  click('[data-action="panel-net-apply"]');
  check('Apply stages a candidate and shows a local confirmation',state().candidate.ethernet.ip==='10.20.30.10'&&state().network.ethernet.mode==='dhcp'&&!document.querySelector('#web-dialog').open&&!!document.querySelector('#panel-network-count')&&fixed());
  click('#panel-screen [data-action="network-rollback"]');check('Panel rollback restores the confirmed automatic profile',!state().candidate&&state().networkDraft.ethernet.mode==='dhcp'&&fixed());
  click('[data-action="panel-net-mode"][data-id="static"]');field('ip','10.20.30.10');field('mask','255.255.255.0');
  const original=window.setInterval;let tick;window.setInterval=callback=>{tick=callback;return original(()=>{},1000000);};
  try{click('[data-action="panel-net-apply"]');}finally{window.setInterval=original;}
  const timerNow=performance.now.bind(performance);let timerOffset=0;Object.defineProperty(performance,'now',{configurable:true,value:()=>timerNow()+timerOffset});
  try {for(let i=0;i<119;i++){timerOffset+=1000;tick();}check('Panel candidate remains pending before the shared deadline',!!state().candidate&&document.querySelector('#panel-network-count').textContent==='1s');timerOffset+=1000;tick();
  check('Panel confirmation timeout rolls back without a replay',!state().candidate&&state().network.ethernet.mode==='dhcp');}finally{delete performance.now;}
  click('[data-action="panel-net-mode"][data-id="static"]');field('ip','10.20.30.10');field('mask','255.255.255.0');click('[data-action="panel-net-apply"]');click('#panel-screen [data-action="network-keep"]');
  check('Keep commits the static IP and subnet',state().network.ethernet.ip==='10.20.30.10'&&state().network.ethernet.mask==='255.255.255.0'&&!state().candidate);
  field('ip','10.20.30.11');click('[data-action="panel-net-apply"]');
  const now=performance.now.bind(performance);Object.defineProperty(performance,'now',{configurable:true,value:()=>now()+300001});
  try{click('#panel-screen [data-action="network-keep"]');}finally{delete performance.now;}
  check('Expired admin session cannot confirm and rolls back',!state().admin.authorized&&!state().candidate&&state().network.ethernet.ip==='10.20.30.10'&&!!document.querySelector('[data-action="panel-net-login"]'));
  await login('0000');field('ip','10.20.30.12');click('[data-action="panel-net-close"]');
  check('Close locks networking and discards unconfirmed edits',!state().admin.authorized&&state().networkDraft.ethernet.ip==='10.20.30.10');
  open();for(let i=0;i<5;i++)await login('1111');
  check('Panel code failures are rejected without disabling the keypad',!state().admin.authorized&&!state().admin.cooldown&&!document.querySelector('[data-action="panel-net-key"]').disabled);
  await login('0000');
  check('A correct panel admin code works immediately after repeated failures',state().admin.authorized);
  click('[data-action="section"][data-id="network"]');input('#admin-new','8642');input('#admin-confirm','8642');click('[data-action="admin-change"]');await until(()=>!state().admin.busy);
  check('Changing the admin code retires initial-code status',!state().admin.initialCode&&state().admin.authorized);
  click('[data-action="panel-net-close"]');open();await login('0000');check('Initial 0000 cannot override a changed code',!state().admin.authorized);await login('8642');
  check('Custom web admin code also unlocks the local network screen',state().admin.authorized&&fixed());
  click('[data-action="panel-net-mode"][data-id="dhcp"]');click('[data-action="panel-net-apply"]');click('#panel-screen [data-action="network-keep"]');
  check('Return to Automatic uses AutoIP fixture rather than stale static fields',state().network.ethernet.mode==='dhcp'&&document.querySelector('#panel-screen').textContent.includes('169.254.42.10'));
  click('[data-action="panel-net-mode"][data-id="static"]');field('ip','10.20.30.55');field('mask','255.255.255.0');click('[data-action="panel-net-apply"]');click('#panel-screen [data-action="network-keep"]');
  const backup=window.TouchMockModel.backup(state().saved,state().network),record=JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1')).adminPasscode;
  check('Backup retains confirmed networking without verifier or session state',backup.network.ethernet.ip==='10.20.30.55'&&!JSON.stringify(backup).includes(record.hash)&&!JSON.stringify(state()).includes(record.hash));
  check('Network commissioning operates no PixLite outputs',JSON.stringify(state().runtime)===output&&!state().lastResult);
  return {passed:checks.length,checks};
}
