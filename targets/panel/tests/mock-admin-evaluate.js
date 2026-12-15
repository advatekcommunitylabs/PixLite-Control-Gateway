/* Run in a disposable Playwright page. Fake codes only. Leaves a verifier for reload checks. */
async () => {
  const checks = [], state = () => window.TouchMock.snapshot();
  const check = (name, ok) => { if (!ok) throw Error(name); checks.push(name); };
  const click = selector => { const e = document.querySelector(selector); if (!e || e.matches(':disabled')) throw Error('Unavailable: ' + selector); e.click(); };
  const input = (selector, value, type = 'input') => { const e = document.querySelector(selector); e.value = value; e.dispatchEvent(new Event(type, { bubbles: true })); };
  const until = async predicate => { for (let i = 0; i < 150; i++) { if (predicate()) return; await new Promise(r => setTimeout(r, 20)); } throw Error('UI timeout'); };
  const authenticate = async (action, code, confirm = code) => {
    if (action === 'login') input('#admin-login', code);
    else { input('#admin-new', code); input('#admin-confirm', confirm); }
    click(`[data-action="admin-${action}"]`); await until(() => !state().admin.busy);
  };
  const raw = () => JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1'));
  click('[data-action="reset"]'); click('[data-action="reset-confirm"]');
  click('[data-action="section"][data-id="network"]');
  const runtime = JSON.stringify(state().runtime);
  check('Initial admin state keeps network fields locked until sign-in or enrolment', !state().admin.configured && document.querySelector('[data-network="mode"]').matches(':disabled') && document.querySelector('[data-action="network-apply"]').disabled);
  input('[data-network="mode"]', 'static', 'change');
  check('Synthetic edits cannot bypass the network gate', state().networkDraft.ethernet.mode === 'dhcp');
  const apply = document.querySelector('[data-action="network-apply"]'); apply.disabled = false; apply.click();
  check('Enabling Apply in the DOM still cannot stage a candidate', !state().candidate);
  await authenticate('login','0000');const initialHash=raw().adminPasscode.hash;
  await authenticate('change', '1234', '9876');
  check('Mismatched code change is rejected', raw().adminPasscode.hash===initialHash && document.querySelector('[role="alert"]').textContent.includes('matching'));
  await authenticate('change', '73a2');
  check('Non-numeric code change is rejected', raw().adminPasscode.hash===initialHash);
  await authenticate('change', '7382');
  check('Authenticated code change retains the admin session', state().admin.configured && state().admin.authorized && !document.querySelector('[data-network="mode"]').matches(':disabled'));
  const record = raw().adminPasscode;
  check('Only a salted verifier is persisted', record.version === 1 && /^[a-f0-9]{32}$/.test(record.salt) && /^[a-f0-9]{64}$/.test(record.hash) && Object.keys(record).sort().join(',') === 'hash,salt,version');
  check('Admin record stays out of backups and snapshots', !JSON.stringify(window.TouchMockModel.backup(state().saved, state().network)).includes(record.hash) && !JSON.stringify(state()).includes(record.hash));
  input('[data-network="mode"]', 'static', 'change'); input('[data-network="ip"]', '192.0.2.20'); input('[data-network="mask"]', '255.0.255.0'); click('[data-action="network-apply"]');
  check('Authenticated invalid subnet is rejected', !state().candidate && !!document.querySelector('.error-box'));
  input('[data-network="mask"]', '255.255.255.128'); click('[data-action="network-apply"]');
  check('Authenticated IP and subnet are staged together', state().candidate.ethernet.ip === '192.0.2.20' && state().candidate.ethernet.mask === '255.255.255.128' && state().network.ethernet.ip === '192.0.2.10');
  click('[data-action="network-keep"]');
  check('Explicit confirmation saves the panel IP and subnet', state().network.ethernet.ip === '192.0.2.20' && state().network.ethernet.mask === '255.255.255.128');
  input('[data-network="ip"]', '192.0.2.21'); click('[data-action="admin-logout"]');
  check('Logout discards unapplied changes and locks fields', !state().admin.authorized && state().networkDraft.ethernet.ip === '192.0.2.20' && document.querySelector('[data-network="ip"]').matches(':disabled'));
  await authenticate('login', '0000');
  check('Wrong admin code is rejected', !state().admin.authorized && document.querySelector('[role="alert"]').textContent.includes('Incorrect'));
  await authenticate('login', '7382');
  check('Correct admin code opens a new session', state().admin.authorized);
  input('[data-network="ip"]', '192.0.2.21'); click('[data-action="network-apply"]');
  const nativeNow = performance.now.bind(performance);
  Object.defineProperty(performance, 'now', { configurable: true, value: () => nativeNow() + 300001 });
  try { click('[data-action="network-keep"]'); }
  finally { delete performance.now; }
  check('Expired session cannot confirm even before the timer tick', !state().candidate && !state().admin.authorized && state().network.ethernet.ip === '192.0.2.20');
  await authenticate('login', '7382'); input('[data-network="ip"]', '192.0.2.21'); click('[data-action="admin-expire"]');
  check('Idle expiry clears unapplied edits through the shared expiry check', !state().admin.authorized && state().networkDraft.ethernet.ip === '192.0.2.20');
  for (let i = 0; i < 5; i++) await authenticate('login', '0000');
  check('Incorrect admin codes are refused without a timed lockout', !state().admin.authorized && !state().admin.cooldown && !document.querySelector('[data-action="admin-login"]').disabled);
  await authenticate('login', '7382'); await authenticate('change', '6491');
  check('Signed-in administrator can change the code', state().admin.authorized && raw().adminPasscode.hash !== record.hash);
  click('[data-action="admin-logout"]'); await authenticate('login', '7382');
  check('Old admin code no longer works', !state().admin.authorized);
  await authenticate('login', '6491');
  check('New admin code works', state().admin.authorized);
  input('[data-network="ip"]', '192.0.2.21'); click('[data-action="network-apply"]');
  Object.defineProperty(performance, 'now', { configurable: true, value: () => nativeNow() + 300001 });
  try { await until(() => !state().candidate); }
  finally { delete performance.now; }
  check('Idle timer automatically rolls back a pending network change', !state().admin.authorized && state().network.ethernet.ip === '192.0.2.20' && !document.querySelector('#web-dialog').open);
  await authenticate('login', '6491');
  click('[data-action="section"][data-id="display"]');
  const enable = document.querySelector('[data-lock="enabled"]'); enable.checked = true; enable.dispatchEvent(new Event('change', { bubbles: true }));
  input('#new-passcode', '2846'); input('#confirm-passcode', '2846'); click('[data-action="save"]'); await until(() => state().session.passcodeConfigured);
  click('[data-action="section"][data-id="network"]'); click('[data-action="admin-logout"]'); await authenticate('login', '2846');
  check('Touchscreen unlock code does not authorize networking', !state().admin.authorized && state().session.locked);
  await authenticate('login', '6491');
  check('Admin code does not unlock the touchscreen', state().admin.authorized && state().session.locked);
  check('Admin and network changes send no PixLite actions', JSON.stringify(state().runtime) === runtime && !state().lastResult);
  return { passed: checks.length, checks };
}
