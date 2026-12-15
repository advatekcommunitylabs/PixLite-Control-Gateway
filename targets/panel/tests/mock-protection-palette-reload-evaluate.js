/* Reload after mock-protection-palette-evaluate.js, then run this function. */
async () => {
  for (let i = 0; i < 250 && window.TouchMock.snapshot().session.boot.active; i++) await new Promise(resolve => setTimeout(resolve, 20));
  if (window.TouchMock.snapshot().session.boot.active) throw Error('Startup did not settle');
  const checks=[], state=()=>window.TouchMock.snapshot();
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  check('Reload restores the saved palette',state().saved.palette.accent==='#3564C8'&&document.documentElement.style.getPropertyValue('--orange')==='#3564C8');
  check('Reload restores custom protected-command messages',state().saved.protection.commands.live.enabled&&state().saved.protection.commands.live.message==='Return the stage to live input?');
  check('Reload does not restore a pending confirmation or replay output',!state().session.confirmationPending&&!state().lastResult&&state().runtime.facade.mode==='Live');
  document.querySelector('[data-action="reset"]').click();document.querySelector('[data-action="reset-confirm"]').click();
  check('Reset demo restores Advatek orange on both surfaces',state().saved.palette.accent==='#F15A2C'&&document.documentElement.style.getPropertyValue('--orange')==='#F15A2C'&&document.querySelector('[data-action="cue"][data-id="welcome"]').style.getPropertyValue('--cue-accent')==='#F15A2C');
  check('Reset clears custom protection but retains mandatory group blank confirmation',!state().saved.protection.commands.live.enabled&&window.TouchMockModel.confirmationFor(state().saved,'blank',['facade','garden']).enabled);
  return {passed:checks.length,checks};
}
