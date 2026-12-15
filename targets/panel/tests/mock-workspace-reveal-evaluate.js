/* Driver-owned fresh context/page only, with observation installed before navigation. */
async () => {
  const checks=[],probe=window.WorkspaceRevealProbe,preview=document.querySelector('.preview');
  const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
  check('First observed preview is hidden and inert',probe&&probe.initialPending&&probe.initialInert&&probe.initialHidden);
  check('Preview reveals only after observed workspace readiness',!probe.early&&probe.readyAt!==null&&probe.revealAt!==null&&probe.revealAt-probe.readyAt>=1850);
  check('Reveal preserves the settled layout box',probe.before&&probe.after&&probe.before.height>0&&Math.abs(probe.before.top-probe.after.top)<1&&Math.abs(probe.before.height-probe.after.height)<1);
  check('Revealed preview is accessible and interactive',!preview.inert&&!preview.hasAttribute('aria-hidden')&&!preview.hasAttribute('data-preview-pending'));
  const transition=getComputedStyle(preview).transitionDuration;
  check('Fade respects reduced motion',matchMedia('(prefers-reduced-motion: reduce)').matches?transition.split(',').every(value=>parseFloat(value)===0):parseFloat(transition)>0);
  await new Promise(resolve=>setTimeout(resolve,260));
  check('Preview becomes fully visible without an output action',Number(getComputedStyle(preview).opacity)>.99&&getComputedStyle(preview).visibility==='visible'&&!window.TouchMock.snapshot().lastResult);
  document.querySelector('[data-action="preview-boot"]').click();
  check('Explicit startup preview does not hide the host panel again',!preview.hasAttribute('data-preview-pending')&&!preview.inert);
  return {passed:checks.length,checks};
}
