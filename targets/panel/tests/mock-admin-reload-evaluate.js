/* Reload immediately after mock-admin-evaluate.js, then evaluate this function. */
async () => {
  for (let i = 0; i < 250 && window.TouchMock.snapshot().session.boot.active; i++) await new Promise(resolve => setTimeout(resolve, 20));
  if (window.TouchMock.snapshot().session.boot.active) throw Error('Startup did not settle');
  const checks = [], state = () => window.TouchMock.snapshot();
  const check = (name, ok) => { if (!ok) throw Error(name); checks.push(name); };
  document.querySelector('[data-action="section"][data-id="network"]').click();
  check('Reload retains the admin verifier but ends the session', state().admin.configured && !state().admin.authorized && document.querySelector('[data-action="network-apply"]').disabled);
  check('Confirmed panel IP and subnet survive reload', state().network.ethernet.ip === '192.0.2.20' && state().network.ethernet.mask === '255.255.255.128');
  document.querySelector('#admin-login').value = '6491'; document.querySelector('[data-action="admin-login"]').click();
  for (let i = 0; i < 150 && state().admin.busy; i++) await new Promise(r => setTimeout(r, 20));
  check('Persisted admin code authorizes a fresh session', state().admin.authorized && state().session.locked);
  document.querySelector('[data-action="reset"]').click(); document.querySelector('[data-action="reset-confirm"]').click();
  check('Reset demo clears admin and touchscreen credentials', !state().admin.configured && !state().admin.authorized && !state().session.passcodeConfigured && !JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1')).adminPasscode);
  return { passed: checks.length, checks };
}
