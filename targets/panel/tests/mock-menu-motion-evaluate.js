/* Disposable loopback context. Menu animation must never dispatch lighting. */
async () => {
  const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const tab=id=>click(`#panel-screen [data-action="panel-tab"][data-id="${id}"]`);
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');
  const before=JSON.stringify(state().runtime);
  tab('intensity');
  check('Forward menu change has one short entry direction',!!panel().querySelector('.p-header.p-menu-next'));
  check('The navigation bar stays stationary',!panel().querySelector('.p-nav.p-menu-next,.p-nav.p-menu-back'));
  check('New controls are immediately usable',!!panel().querySelector('#panel-level:not(:disabled)')&&!panel().querySelector('#panel-level').closest('[inert]'));
  const slider=panel().querySelector('#panel-level');slider.value='42';slider.dispatchEvent(new Event('input',{bubbles:true}));
  check('Slider changes remain preview-only during movement',JSON.stringify(state().runtime)===before&&!state().lastResult);
  tab('cues');check('Returning to an earlier section reverses movement',!!panel().querySelector('.p-header.p-menu-back'));
  const moving=panel().querySelector('.p-header'),movement=moving.getAnimations();
  tab('cues');check('Repeated selection retains the same elements and does not restart menu movement',panel().querySelector('.p-header')===moving&&moving.getAnimations().every(animation=>movement.includes(animation)));
  tab('more');click('#panel-screen [data-action="panel-web-access"]');
  check('Opening a dialog uses the existing fade and dim state',panel().dataset.obscured==='true'&&!!panel().querySelector('.p-modal.state-enter'));
  check('Dialog does not start a background menu slide',!panel().querySelector('.p-menu-next,.p-menu-back'));
  click('#panel-screen [data-action="panel-cancel"]');
  check('Closing a dialog does not move the underlying page',!panel().querySelector('.p-menu-next,.p-menu-back'));
  check('Menu and dialog navigation send no output',JSON.stringify(state().runtime)===before&&!state().lastResult);
  tab('intensity');
  if(matchMedia('(prefers-reduced-motion: reduce)').matches)check('Reduced motion skips menu animation',getComputedStyle(panel().querySelector('.p-header')).animationName==='none');
  else check('Normal motion uses the bounded 160ms menu animation',getComputedStyle(panel().querySelector('.p-header')).animationDuration==='0.16s');
  return {passed:checks.length,checks};
}
