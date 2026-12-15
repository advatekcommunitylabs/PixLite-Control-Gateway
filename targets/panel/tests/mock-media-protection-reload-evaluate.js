/* Reload immediately after mock-media-protection-evaluate.js. */
async () => {
  const state=()=>TouchMock.snapshot();for(let i=0;i<250&&state().session.boot.active;i++)await new Promise(r=>setTimeout(r,20));
  const checks=[],check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  check('Reload restores per-scene protection',state().saved.protection.media.facade.scene['Warm white.scn'].enabled);
  check('Reload restores independent playlist wording',state().saved.protection.media.facade.playlist['Evening.pl'].message==='Start evening sequence?');
  check('Reload does not replay a protected request',!state().session.confirmationPending&&!state().lastResult&&state().runtime.facade.mode==='Live');
  return {passed:checks.length,checks};
}
