/* Disposable host Simulator production preview only. Local fixtures, no hardware. */
async () => {
  const checks=[], state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.matches(':disabled'))throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='input')=>{const e=document.querySelector(s);e.value=v;e.dispatchEvent(new Event(type,{bubbles:true}));};
  const until=async f=>{for(let i=0;i<200;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('UI timeout');};
  await until(()=>!state().session.boot.active);
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  const initial=JSON.stringify(state().network), outputs=JSON.stringify(state().runtime);
  click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');
  for(const digit of '0000')click(`[data-action="panel-net-key"][data-id="${digit}"]`);
  click('[data-action="panel-net-login"]');await until(()=>!state().admin.busy);click('.p-local-cue [data-action="panel-network"]');
  click('[data-action="panel-net-mode"][data-id="static"]');
  click('[data-action="panel-net-field"][data-id="ip"]');
  for(const digit of '192.0.2.55')click(`[data-action="panel-net-key"][data-id="${digit}"]`);
  check('Address has exactly four labelled octets',document.querySelectorAll('.p-net-entry').length===4&&[...document.querySelectorAll('.p-net-entry')].map(e=>e.textContent).join('.')==='192.0.2.55'&&!!document.querySelector('[aria-label="Octet 4"]'));
  click('[data-action="panel-net-done"]');
  check('Valid octets update the draft without applying networking',state().networkDraft.ethernet.ip==='192.0.2.55'&&!state().candidate&&JSON.stringify(state().network)===initial);
  for(const [field,value] of [['ip','192..2.10'],['ip','256.0.2.10'],['ip','192.000.2.10'],['mask','255.0.255.0'],['mask','255.255.255.255'],['gateway','127.0.0.1'],['dns','224.0.0.1']]) {
    if(['gateway','dns'].includes(field))click('[data-action="panel-net-routing"]');
    const prior=state().networkDraft.ethernet[field];
    click(`[data-action="panel-net-field"][data-id="${field}"]`);click('[data-action="panel-net-clear"]');
    for(const digit of value)click(`[data-action="panel-net-key"][data-id="${digit}"]`);
    click('[data-action="panel-net-done"]');
    const e=document.querySelector('.p-network-field');
    check(`Keypad rejects ${field} ${value} without changing draft`,!!e&&state().networkDraft.ethernet[field]===prior&&!state().candidate&&JSON.stringify(state().network)===initial&&document.querySelector('.p-net-entry').getAttribute('aria-invalid')==='true');
    check(`Error for ${field} ${value} stays visible without scrolling`,e.scrollHeight<=e.clientHeight&&e.scrollWidth<=e.clientWidth&&!!e.querySelector('.p-net-error.has-error')&&[...e.querySelectorAll('button')].every(b=>b.offsetHeight>=48));
    click('[data-action="panel-net-field-cancel"]');
    if(['gateway','dns'].includes(field))click('[data-action="panel-net-back"]');
  }
  // The web editor remains an independent full-profile validation boundary.
  click('[data-action="panel-net-close"]');click('[data-action="section"][data-id="network"]');
  input('#admin-login','0000');click('[data-action="admin-login"]');await until(()=>!state().admin.busy);
  input('[data-network="mode"]','static','change');
  const valid={ip:'192.0.2.10',mask:'255.255.255.0',gateway:'192.0.2.1',dns:'192.0.2.53'};
  for(const patch of [{ip:'192.0.2.10.....'},{ip:'192.0.2.0'},{ip:'192.0.2.255'},{mask:'255.0.255.0'},{gateway:'192.0.3.1'},{gateway:'192.0.2.10'},{dns:'255.255.255.255'},{dns:'192.0.2.10'},{dns:'8.8.8.8',gateway:''},{ip:'192.0.2.41'}]) {
    for(const [field,value] of Object.entries({...valid,...patch}))input(`[data-network="${field}"]`,value);
    click('[data-action="network-apply"]');
    check('Web Apply blocks '+JSON.stringify(patch),!state().candidate&&JSON.stringify(state().network)===initial&&!document.querySelector('#web-dialog').open&&!!document.querySelector('.error-box'));
  }
  for(const [field,value] of Object.entries(valid))input(`[data-network="${field}"]`,value);
  click('[data-action="network-apply"]');
  check('Corrected valid profile reaches confirmation',!!state().candidate&&document.querySelector('#web-dialog').open);
  click('[data-action="network-rollback"]');
  check('Rollback preserves confirmed network and outputs',JSON.stringify(state().network)===initial&&JSON.stringify(state().runtime)===outputs&&!state().lastResult);
  return {passed:checks.length,checks};
}
