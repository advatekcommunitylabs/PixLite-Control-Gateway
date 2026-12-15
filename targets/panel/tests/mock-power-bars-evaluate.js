/* Disposable host Simulator production preview only. Local fixtures, no hardware. */
async () => {
  const checks=[],M=window.TouchMockModel,state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const change=(s,v)=>{const e=document.querySelector(s);e.value=v;e.dispatchEvent(new Event('change',{bubbles:true}));};
  for(let i=0;i<150&&state().session.boot.active;i++)await new Promise(r=>setTimeout(r,20));
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  const outputs=()=>JSON.stringify(Object.values(state().runtime).map(r=>[r.mode,r.media,r.color,r.pixels,r.aux]));
  const initial=outputs(),panel=()=>document.querySelector('#panel-screen .p-power');
  const fixed=()=>panel().scrollHeight<=panel().clientHeight&&panel().scrollWidth<=panel().clientWidth&&[...panel().querySelectorAll('.power-summary > div')].every(e=>e.scrollWidth<=e.clientWidth&&e.scrollHeight<=e.clientHeight);
  click('[data-action="panel-tab"][data-id="devices"]');click('[data-action="device-detail"][data-id="facade"]');click('[data-action="device-power"]');
  check('All four A4 ports fit without a monitoring pager',fixed()&&[...panel().querySelectorAll('tbody tr')].map(r=>r.children[0].textContent).join(',')==='1,2,3,4'&&!panel().querySelector('.p-pager'));
  check('Every port has an accessible 0 to 7 A meter alongside its actual current',[...panel().querySelectorAll('meter')].every((m,i)=>m.min===0&&m.max===7&&m.value===[1.2,1.5,.8,1.1][i]&&m.getAttribute('aria-label').includes('Port '+(i+1)))&&panel().querySelectorAll('meter').length===4);
  check('Scale is explicit in the table header',panel().querySelector('thead').textContent.includes('0 to 7 A'));
  const numericSize=getComputedStyle(panel().querySelector('.power-summary strong')).fontSize;
  check('Matching banks share one voltage value at the same size as current and power',panel().querySelector('.power-summary').children.length===3&&panel().querySelectorAll('[data-bank-voltage]').length===1&&panel().querySelector('[data-bank-voltage="all"]').textContent==='12.0 V'&&getComputedStyle(panel().querySelector('[data-bank-voltage="all"]')).fontSize===numericSize&&fixed());
  check('Load bars have a 144-pixel width and 10-pixel height',[...panel().querySelectorAll('meter')].every(m=>m.offsetWidth===144&&m.offsetHeight===10));
  check('Normal low-current readings use green load colour',[...panel().querySelectorAll('meter')].every(m=>m.dataset.load==='low'&&getComputedStyle(m).getPropertyValue('--load-fill').trim()==='#83d4ab'));
  click('[data-action="section"][data-id="diagnostics"]');change('[data-monitor-condition="facade"]','trip');
  check('A trip retains its fault label and zero-current bar',fixed()&&panel().querySelectorAll('tbody tr')[1].textContent.includes('Overcurrent trip')&&panel().querySelectorAll('meter')[1].value===0&&panel().querySelectorAll('meter')[1].classList.contains('bad'));
  change('[data-monitor-condition="facade"]','no-power');
  check('Known zero readings render empty meters rather than missing data',fixed()&&panel().querySelectorAll('meter').length===4&&[...panel().querySelectorAll('meter')].every(m=>m.value===0));
  check('Matching zero-voltage banks combine into a valid zero reading',panel().querySelector('[data-bank-voltage="all"]').textContent==='0.0 V');
  change('[data-monitor-condition="facade"]','stale');
  check('Stale monitoring hides the table and bars',panel().textContent.includes('Stale sample')&&!panel().querySelector('meter,table'));
  change('[data-monitor-condition="facade"]','unavailable');
  check('Absent telemetry never displays a zero load',panel().textContent.includes('Telemetry unavailable')&&!panel().querySelector('meter,table'));
  const original=M.monitor;
  let currents=[0,7,8.2,null];
  let banks=[12,24];
  try {
    M.monitor=(...args)=>{const v=original(...args);if(args[0]==='facade'&&v.available){v.ports=v.ports.map((p,i)=>({...p,amps:currents[i]}));v.banks=banks;v.amps=v.watts=null;}return v;};
    change('[data-monitor-condition="facade"]','normal');
    const rows=panel().querySelectorAll('tbody tr'),meters=panel().querySelectorAll('meter');
    check('Zero and full-scale values use the two bar endpoints',meters[0].value===0&&meters[1].value===7);
    check('Above-scale load keeps the true value and marks the clipped bar',rows[2].textContent.includes('8.2 A')&&meters[2].value===7&&meters[2].classList.contains('over-scale')&&meters[2].getAttribute('aria-valuetext').includes('8.2 A, above display scale'));
    check('Missing per-port current has no meter and is labelled unavailable',rows[3].textContent.includes('Unavailable')&&!rows[3].querySelector('meter')&&!!rows[3].querySelector('.p-load-missing'));
    check('Edge readings fit without scrolling',fixed());
    check('Different bank voltages have separate full-size boxes on the panel',panel().querySelector('.power-summary').children.length===4&&panel().querySelector('[data-bank-voltage="1"]').textContent==='12.0 V'&&panel().querySelector('[data-bank-voltage="2"]').textContent==='24.0 V'&&[...panel().querySelectorAll('[data-bank-voltage]')].every(e=>getComputedStyle(e).fontSize===numericSize)&&fixed());
    banks=[null,12];change('[data-monitor-condition="facade"]','normal');
    check('An unknown bank voltage is separate and unavailable instead of zero',panel().querySelector('[data-bank-voltage="1"]').textContent==='Unavailable'&&panel().querySelector('[data-bank-voltage="2"]').textContent==='12.0 V'&&!panel().querySelector('[data-bank-voltage="all"]')&&fixed());
    banks=[null,null];change('[data-monitor-condition="facade"]','normal');
    check('Two unavailable banks are not mistaken for matching measurements',panel().querySelectorAll('[data-bank-voltage]').length===2&&!panel().querySelector('[data-bank-voltage="all"]')&&fixed());
    banks=[12.01,12.04];change('[data-monitor-condition="facade"]','normal');
    check('Different raw voltages remain separate even when rounded text matches',panel().querySelectorAll('[data-bank-voltage]').length===2&&[...panel().querySelectorAll('[data-bank-voltage]')].every(e=>e.textContent==='12.0 V')&&fixed());
    currents=[4.899,4.9,6.299,6.3];change('[data-monitor-condition="facade"]','normal');
    check('Load colours change at the 70 and 90 percent boundaries',[...panel().querySelectorAll('meter')].map(m=>m.dataset.load).join(',')==='low,medium,medium,high');
    check('Green amber and red fills follow current while fuse labels stay active',fixed()&&[...panel().querySelectorAll('meter')].map(m=>getComputedStyle(m).getPropertyValue('--load-fill').trim()).join(',')==='#83d4ab,#f3c574,#f3c574,#ff9c8f'&&[...panel().querySelectorAll('.fuse-state')].every(e=>e.textContent==='Output active'));
  } finally {M.monitor=original;change('[data-monitor-condition="facade"]','normal');}
  change('#panel-screen [data-monitor-target]','garden');
  check('Unsupported E-Series has no power current voltage or load widgets',panel().textContent.includes('not supported')&&!panel().querySelector('.power-summary,meter,table')&&!document.querySelector('#editor .power-summary'));
  click('[data-action="panel-tab"][data-id="devices"]');click('[data-action="device-detail"][data-id="garden"]');
  const injected=document.createElement('button');injected.dataset.action='device-power';injected.dataset.id='garden';document.body.append(injected);injected.click();injected.remove();
  check('Unsupported controller has no monitoring action and cannot force one',!!document.querySelector('.p-device-detail')&&!document.querySelector('#panel-screen [data-action="device-power"]')&&!panel());
  check('Reading and browsing monitoring operated no outputs',outputs()===initial&&!state().lastResult);
  return {passed:checks.length,checks};
}
