/* Intensity keeps selection and preview separate from explicit output actions. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const change=(s,value,type='change')=>{const e=document.querySelector(s);e.value=value;e.dispatchEvent(new Event(type,{bubbles:true}));};
  const until=async fn=>{for(let i=0;i<200;i++){if(fn())return;await new Promise(r=>setTimeout(r,20));}throw Error('Interaction timeout');};
  const outputs=()=>JSON.stringify(state().runtime);
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  click('#panel-screen [data-action="panel-tab"][data-id="intensity"]');
  check('Target and output have two labelled controls',panel().querySelectorAll('.p-control-field').length===2&&!!panel().querySelector('#panel-target')&&!!panel().querySelector('#panel-output'));
  check('The redundant controller icon button is removed',!panel().querySelector('.p-target-picker button'));
  check('Matching requested and current levels are not repeated',panel().querySelector('#p-requested').textContent==='70%'&&!panel().querySelector('.p-subvalue').textContent.includes('70%'));
  const initial=outputs();change('#panel-target','facade');
  check('Choosing a controller changes no output',outputs()===initial&&!state().lastResult);
  change('#panel-level','35','input');
  check('A staged level retains the actual current readback',panel().querySelector('#p-requested').textContent==='35%'&&panel().querySelector('.p-subvalue').textContent.includes('70%'));
  check('Dragging does not apply intensity',outputs()===initial&&!state().lastResult);
  click('#panel-screen [data-action="intensity-apply"]');await until(()=>!state().busy.length);
  check('Apply affects only the selected controller',state().runtime.facade.pixels===35&&state().runtime.garden.pixels===70);
  check('Matching applied readback shows priority without repeating the level',panel().querySelector('.p-subvalue').textContent.includes('Override active')&&!panel().querySelector('.p-subvalue').textContent.includes('35%'));
  change('#panel-target','group:lobby');
  check('Mixed group levels remain explicit',panel().querySelector('.p-subvalue').textContent.includes('Mixed'));
  change('#panel-target','facade');change('#panel-output','aux');
  const auxBefore=outputs();change('#panel-level','20','input');
  check('AUX preview does not dispatch',outputs()===auxBefore);
  click('#panel-screen [data-action="intensity-apply"]');await until(()=>!state().busy.length);
  check('An already configured AUX output retains explicit Apply',state().runtime.facade.aux===20&&state().runtime.garden.aux===70);
  change('#panel-target','garden');
  check('An input AUX port remains unavailable',!panel().querySelector('#panel-output option[value="aux"]')&&panel().querySelector('#panel-output').value==='pixels');
  const body=panel().querySelector('.p-intensity');
  check('Intensity remains fixed without internal scrolling',body.scrollWidth<=body.clientWidth&&body.scrollHeight<=body.clientHeight+1&&panel().querySelector('#panel-level').offsetHeight>=48);
  return {passed:checks.length,checks};
}
