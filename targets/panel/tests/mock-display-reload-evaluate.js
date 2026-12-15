/* Reload after mock-display-evaluate.js, then evaluate this function. */
async () => {
  const checks = [], state = () => window.TouchMock.snapshot();
  const check = (name, condition) => { if (!condition) throw Error(name); checks.push(name); };
  check('Reload runs readiness-based startup with the saved artwork', !!state().session.boot && state().saved.display.appearance.image && (state().session.boot.active ? !!document.querySelector('.p-startup .p-wallpaper') : state().session.boot.completed === 5));
  for (let i = 0; i < 250 && state().session.boot.active; i++) await new Promise(resolve => setTimeout(resolve, 20));
  check('Prepared startup hands over to the locked keypad when wake is disabled', !state().session.boot.active && !state().session.showSplash && state().session.locked && !state().session.asleep);
  for (const key of '5678') document.querySelector(`[data-action="pin-key"][data-id="${key}"]`).click();
  document.querySelector('[data-action="pin-unlock"]').click();
  for (let i = 0; i < 100 && state().session.verifying; i++) await new Promise(resolve => setTimeout(resolve, 30));
  check('Stored verifier survives reload and unlocks correctly', !state().session.locked && !state().lastResult);
  document.querySelector('[data-action="reset"]').click(); document.querySelector('[data-action="reset-confirm"]').click();
  check('Reset demo clears the saved verifier and lock settings', !state().session.passcodeConfigured && !state().saved.display.lock.enabled && JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1')).passcode === null);
  return { passed: checks.length, checks };
}
