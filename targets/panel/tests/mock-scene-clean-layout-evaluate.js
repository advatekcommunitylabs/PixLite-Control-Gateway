/* Direct scene browsing stays staged and gives list content priority. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const until=async fn=>{for(let i=0;i<200;i++){if(fn())return;await new Promise(r=>setTimeout(r,20));}throw Error('Interaction timeout');};
  const outputs=()=>JSON.stringify(state().runtime);
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  const initial=outputs();click('#panel-screen [data-action="panel-browse"]');
  check('Media uses one target control without a duplicate picker',panel().querySelectorAll('.p-media-toolbar [data-action="panel-areas"]').length===1&&!panel().querySelector('#panel-target'));
  check('Repeat settings are secondary rather than a permanent dropdown',!!panel().querySelector('[data-action="media-options"]')&&!panel().querySelector('[data-media-repeat]'));
  check('The initial scene list has at least 160 logical pixels',panel().querySelector('.media-items').clientHeight>=160);
  check('Routine guidance takes no permanent footer space',getComputedStyle(panel().querySelector('.p-media-notice')).display==='none');
  click('#panel-screen [data-action="media-options"]');
  check('Repeat settings expose Loop and Play once',panel().querySelectorAll('[data-action="media-repeat-choice"]').length===2);
  click('#panel-screen [data-action="media-repeat-choice"][data-id="once"]');
  check('Changing repeat does not start playback',outputs()===initial&&!state().lastResult&&panel().querySelector('.p-media-options').textContent.includes('Play once'));
  click('#panel-screen [data-action="media-select"][data-file="Welcome.scn"]');
  check('A selected row is explicit while playback remains staged',!!panel().querySelector('[data-action="media-select"][aria-pressed="true"]')&&outputs()===initial&&!panel().querySelector('[data-action="media-play"]').disabled);
  check('Unselected list rows do not look like play buttons',[...panel().querySelectorAll('.media-items svg.icon')].every(e=>getComputedStyle(e).display==='none'));
  click('#panel-screen [data-action="media-play"]');await until(()=>!state().busy.length);
  check('The anchored Play action still applies to both selected members',state().lastResult.status==='Verified'&&state().lastResult.results.length===2);
  check('Readback feedback stays concise',panel().querySelector('.p-media-notice').textContent.trim()==='Last action: Verified');
  const body=panel().querySelector('.p-body'),bounds=panel().getBoundingClientRect();
  check('Only the media list scrolls',body.scrollHeight<=body.clientHeight+1&&panel().querySelector('[data-action="media-play"]').getBoundingClientRect().bottom<=bounds.bottom);
  return {passed:checks.length,checks};
}
