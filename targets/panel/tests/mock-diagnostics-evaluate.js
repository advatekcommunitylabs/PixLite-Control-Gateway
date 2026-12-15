/* Disposable Simulator. Restart is an in-memory maintenance fixture only. */
async()=>{
 const checks=[],q=s=>document.querySelector(s),state=()=>TouchMock.snapshot(),wait=async f=>{for(let i=0;i<300;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Diagnostics timeout');};
 const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);},click=s=>{if(!q(s)||q(s).disabled)throw Error('Unavailable '+s);q(s).click();},section=id=>click(`[data-action="section"][data-id="${id}"]`),input=(s,v,type='input')=>{q(s).value=v;q(s).dispatchEvent(new Event(type,{bubbles:true}));};
 await wait(()=>!state().session.boot.active);click('[data-action="reset"]');click('[data-action="reset-confirm"]');await wait(()=>document.documentElement.lang==='en-US');
 const outputs=()=>JSON.stringify(Object.values(state().runtime).map(r=>[r.mode,r.media,r.color,r.pixels,r.aux]));const before=outputs();
 check('Redundant power page is absent from SPA navigation',!q('#sidebar [data-id="monitoring"]'));
 section('pages');check('Panel power visibility is available in Panel pages',!!q('[data-power-page]')&&q('[data-power-page]').checked);
 q('[data-power-page]').checked=false;q('[data-power-page]').dispatchEvent(new Event('change',{bubbles:true}));check('Power visibility edits remain draft-first',state().saved.display.powerPageEnabled&&!state().draft.display.powerPageEnabled);
 click('[data-action="save"]');await wait(()=>!state().saved.display.powerPageEnabled);
 click('[data-action="panel-tab"][data-id="devices"]');click('[data-action="device-detail"][data-id="facade"]');check('Saved hidden power page removes the local device action',!q('#panel-screen [data-action="device-power"]'));
 section('diagnostics');check('Diagnostics shows network, CPU, temperature and link information',['Current IPv4','Subnet mask','Gateway','Device temperature','CPU usage','Ethernet port 1'].every(t=>q('#editor').textContent.includes(t)));
 check('Diagnostics has no writable statistics fields',q('#editor').querySelectorAll('input,textarea').length===0);
 check('Restart is disabled without a shared admin session',q('[data-action="restart-pixlite"]').disabled);
 input('[data-diagnostic-target]','garden','change');check('E-Series still exposes non-power diagnostics',q('#editor').textContent.includes('32.5 °C')&&!q('#editor .power-summary'));
 input('[data-diagnostic-condition="garden"]','stale','change');check('Stale diagnostics never become healthy zero values',q('#editor').textContent.includes('Stale sample')&&!q('#editor').textContent.includes('32.5 °C')&&q('#editor').textContent.includes('Unavailable'));
 input('[data-diagnostic-condition="garden"]','normal','change');
 section('network');input('#admin-login','0000');click('[data-action="admin-login"]');await wait(()=>state().admin.authorized);section('diagnostics');
 check('Restart requires a stable saved target',!q('[data-action="restart-pixlite"]').disabled);
 click('[data-action="restart-pixlite"]');check('Restart confirmation warns of lighting interruption',q('#web-dialog').textContent.includes('Lighting may be interrupted'));
 click('[data-action="cancel-protected"]');check('Cancel restart changes no output or connection state',outputs()===before&&state().runtime.garden.online&&!state().runtime.garden.restarting);
 click('[data-action="restart-pixlite"]');click('[data-action="restart-confirm"]');check('Restart enters an unavailable in-flight state',state().runtime.garden.restarting&&!state().runtime.garden.online&&q('[data-action="restart-pixlite"]').disabled&&!q('#editor').textContent.includes('32.5 °C'));
 await wait(()=>!state().runtime.garden.restarting);await new Promise(r=>setTimeout(r,2500));
 check('Restart waits for stable recovery and restores diagnostic values',state().runtime.garden.online&&q('#editor').textContent.includes('32.5 °C'));
 check('Restart replays no lighting action',outputs()===before&&!state().lastResult);
 click('[data-action="restart-pixlite"]');section('pages');check('Navigation cancels captured restart confirmation',!q('#web-dialog').open&&!state().session.confirmationPending&&!state().runtime.garden.restarting);
 return {passed:checks.length,checks};
}
