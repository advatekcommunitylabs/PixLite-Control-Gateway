/* Disposable offline fixture context. Never run against a user's assessment tab. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),M=window.TouchMockModel;
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const change=(s,v,type='change')=>{const e=document.querySelector(s);e.value=v;e.dispatchEvent(new Event(type,{bubbles:true}));};
  const section=id=>click(`[data-action="section"][data-id="${id}"]`),tab=id=>click(`[data-action="panel-tab"][data-id="${id}"]`);
  const reset=()=>{click('[data-action="reset"]');click('[data-action="reset-confirm"]');};
  const until=async pred=>{for(let i=0;i<200;i++){if(pred())return;await new Promise(r=>setTimeout(r,20));}throw Error('UI timeout');};
  const output=()=>JSON.stringify(Object.fromEntries(Object.entries(state().runtime).map(([id,r])=>[id,{mode:r.mode,pixels:r.pixels,aux:r.aux,color:r.color,channels:r.colorChannels}])));
  const fixed=()=>{const e=document.querySelector('#panel-screen .p-modal')||document.querySelector('#panel-screen .p-body');if(!e)return true;const bounds=document.querySelector('#panel-screen').getBoundingClientRect();return e.scrollHeight<=e.clientHeight&&e.scrollWidth<=e.clientWidth&&getComputedStyle(e).overflowY==='hidden'&&[...e.querySelectorAll('button,input,select')].filter(x=>x.offsetParent&&!x.closest('[data-scroll-list]')).every(x=>{const r=x.getBoundingClientRect();return r.top>=bounds.top&&r.bottom<=bounds.bottom&&r.right<=bounds.right;});};
  reset(); const initial=output();tab('intensity');
  check('Intensity fits without scroll and retains 48-pixel input targets',fixed()&&document.querySelector('#panel-level').offsetHeight>=48&&document.querySelector('[data-action="intensity-apply"]').offsetHeight>=48);
  check('Controls has Play Intensity Live without nested Colour tabs',[...document.querySelectorAll('.p-control-tabs button')].map(e=>e.textContent).join(',')==='Play,Intensity,Live');
  check('Targets distinguish controllers from saved selections',!!document.querySelector('#panel-target optgroup[label="Controllers"]')&&!!document.querySelector('#panel-target optgroup[label="Saved selections"]'));
  check('Groups have no separate panel destination',![...document.querySelectorAll('.p-nav button')].some(e=>/group/i.test(e.textContent)));
  click('[data-action="control-tab"][data-id="live"]');check('Live uses a fixed aggregate view',fixed()&&!!document.querySelector('.p-live-summary')&&!document.querySelector('#panel-screen .mode-readback'));
  click('[data-action="control-tab"][data-id="media"]');check('Play form fits without a scrolling control page',fixed());
  section('devices');change('[data-sd-inserted="garden"]','false');check('Missing microSD error fits beside disabled playback controls',fixed()&&document.querySelector('#panel-screen .media-error').textContent.includes('Garden'));
  change('[data-sd-inserted="garden"]','true');tab('colour');check('Colour remains fixed',fixed());
  tab('more');check('More is fixed with one admin entry and no top-level network or discovery route',fixed()&&!!document.querySelector('#panel-screen [data-action="panel-admin"]')&&!document.querySelector('#panel-screen [data-action="panel-network"]')&&!document.querySelector('#panel-screen [data-action="open-network"]')&&!document.querySelector('#panel-screen [data-action="discover"]')&&!document.querySelector('#panel-screen [data-network]'));
  tab('devices');check('Multiple configured controllers expose Devices with only saved members',document.querySelectorAll('.p-controller-list [data-action="device-detail"]').length===2&&!document.querySelector('.p-controller-list').textContent.includes('Lobby'));
  check('Configured controller list is an allowed scroll surface',getComputedStyle(document.querySelector('.p-controller-list')).overflowY==='auto');
  click('[data-action="discover"]');check('Discovery remains in web and does not add panel devices',document.querySelectorAll('.p-controller-list [data-action="device-detail"]').length===2&&!document.querySelector('#panel-screen').textContent.includes('Studio'));
  click('[data-action="adopt"]');click('[data-action="save"]');
  click('[data-action="device-detail"][data-id="facade"]');check('Device detail fits and offers operation rather than setup',fixed()&&!document.querySelector('.p-device-detail').textContent.includes('192.0.2.41'));
  click('[data-action="device-power"]');check('Monitoring summary and port rows fit without scrolling',fixed());
  change('[data-monitor-target]','studio');let ports=[];
  for(let i=0;i<6;i++) {check(`Monitoring page ${i+1} is fixed`,fixed());ports.push(...[...document.querySelectorAll('#panel-screen .power-table tbody tr')].map(e=>Number(e.children[0].textContent)));const next=document.querySelector('[data-action="power-page"][data-id="1"]');if(next&&!next.disabled)next.click();else break;}
  check('Monitoring pagination preserves all sixteen ports',ports.join(',')===Array.from({length:16},(_,i)=>i+1).join(','));
  check('Browsing and setup edits have operated no lighting',output()===initial&&!state().lastResult);
  section('devices'); const names=state().saved.targets.map(t=>({id:t.id,name:t.name}));
  for(const [i,t] of names.entries())change(`[data-target-name="${t.id}"]`,['F','G','S'][i].repeat(40),'input');click('[data-action="save"]');
  for(const t of names)change(`[data-sd-inserted="${t.id}"]`,'false');tab('intensity');click('[data-action="control-tab"][data-id="media"]');
  let notices='';for(let i=0;i<20;i++){if(!fixed())throw Error('Storage error overflows');notices+=document.querySelector('.p-media-notice p').textContent;const next=document.querySelector('[data-action="media-notice-page"][data-id="1"]');if(!next||next.disabled)break;next.click();}
  check('Long storage errors are paged intact without scrolling',names.slice(0,2).every((t,i)=>notices.replace(/\s/g,'').includes(['F','G'][i].repeat(40)))&&!notices.includes('S'.repeat(40))&&!!document.querySelector('[data-action="media-notice-page"]'));
  section('devices');for(const t of names){change(`[data-sd-inserted="${t.id}"]`,'true');change(`[data-target-name="${t.id}"]`,t.name,'input');}click('[data-action="save"]');
  section('pages');const message='Check\n'.repeat(22)+'READY?';
  const protectedToggle=document.querySelector('[data-cue-protected]');protectedToggle.checked=true;protectedToggle.dispatchEvent(new Event('change',{bubbles:true}));change('[data-cue-confirmation]',message,'input');click('[data-action="save"]');tab('cues');click('[data-action="cue"][data-id="welcome"]');
  let text='';for(let i=0;i<20;i++){if(!fixed())throw Error('Confirmation content overflows');text+=document.querySelector('#panel-screen .confirmation-message').textContent;const next=document.querySelector('[data-action="confirmation-page"][data-id="1"]');if(!next||next.disabled)break;next.click();}
  check('Multiline protected wording is paged intact without scroll',text.replace(/\s/g,'').includes(message.replace(/\s/g,''))&&!!document.querySelector('[data-action="confirmation-page"]'));
  check('Paging protected text sends no request',state().session.confirmationPending&&output()===initial&&!state().lastResult);click('[data-action="panel-cancel"]');
  tab('intensity');click('[data-action="control-tab"][data-id="intensity"]');change('#panel-level','37','input');click('#panel-screen [data-action="intensity-apply"]');await until(()=>state().lastResult?.status==='Verified');
  check('Saved selection applies intensity to its explicit members',state().runtime.facade.pixels===37&&state().runtime.garden.pixels===37&&state().runtime.studio.pixels===70);
  tab('cues');click('#panel-screen [data-action="results"]');check('Per-member results are fixed pages',fixed()&&document.querySelectorAll('#panel-screen .p-result').length===1);click('[data-action="result-page"][data-id="1"]');check('Result paging retains the second member',fixed()&&document.querySelector('.p-result').textContent.includes('Garden'));click('[data-action="panel-cancel"]');
  const one=M.clone(state().saved);one.targets=one.targets.filter(t=>t.id==='facade');one.groups=one.groups.map(g=>({...g,members:['facade']}));
  for(const p of one.pages)for(const q of p.cues){q.target='facade';if(['scene','playlist'].includes(q.action))q.bindings={facade:q.action==='playlist'?'Evening.pl':'Facade.scn'};else q.bindings={};}
  const file=new File([JSON.stringify(M.backup(one,state().network))],'single.json',{type:'application/json'}),dt=new DataTransfer();dt.items.add(file);const input=document.querySelector('#import-file');input.files=dt.files;input.dispatchEvent(new Event('change',{bubbles:true}));await until(()=>state().draft.targets.length===1);click('[data-action="save"]');
  check('One configured controller removes the Devices menu',!document.querySelector('.p-nav [data-id="devices"]'));
  tab('intensity');check('Single controller is selected automatically without a target chooser',fixed()&&!document.querySelector('#panel-target')&&document.querySelector('.p-target-name').textContent==='Facade');
  tab('more');check('Single A-Series monitoring remains accessible without Devices',fixed()&&!!document.querySelector('#panel-screen [data-action="device-power"]'));click('[data-action="device-power"]');check('Single controller monitoring fits',fixed());
  section('devices');click('[data-action="toggle-online"][data-id="facade"]');tab('intensity');
  check('Single-controller disconnect retains fixed layout and blocks commands',fixed()&&!document.querySelector('.p-nav [data-id="devices"]')&&document.querySelector('#panel-screen [data-action="intensity-apply"]').disabled);
  reset();check('Restoring multiple controllers restores Devices',!!document.querySelector('.p-nav [data-id="devices"]'));
  return {passed:checks.length,checks};
}
