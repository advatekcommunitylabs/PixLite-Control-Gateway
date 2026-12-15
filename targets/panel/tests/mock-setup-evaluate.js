/* Disposable context only: clear the mock storage key and reload before running. */
async () => {
  const checks = [], state = () => window.TouchMock.snapshot();
  const check = (name, ok) => { if (!ok) throw Error(name); checks.push(name); };
  const click = selector => { const e = document.querySelector(selector); if (!e || e.disabled) throw Error('Unavailable ' + selector); e.click(); };
  const input = (selector, value, type = 'input') => { const e = document.querySelector(selector); e.value = value; e.dispatchEvent(new Event(type, { bubbles: true })); };
  const until = async condition => { for (let i = 0; i < 150; i++) { if (condition()) return; await new Promise(resolve => setTimeout(resolve, 20)); } throw Error('Setup UI timeout'); };
  await until(() => !state().session.boot.active);
  // Provision virtual hardware separately from the unconfigured panel profile.
  for(const id of ['facade','garden','studio'])if(!state().virtual.present.includes(id)) {
    input('#virtual-profile',id,'change');click('[data-action="virtual-create"]');
  }
  await until(()=>Object.values(state().runtime).every(r=>r.online));
  const initialCode=document.querySelector('.p-admin-code strong').textContent;
  const initial = JSON.stringify(state().runtime);
  check('First boot starts without saved controllers or example cues', !state().saved.targets.length && !state().saved.groups.length && !state().saved.pages[0].cues.length);
  check('Setup gives the active DHCP configuration address and requested instruction', document.querySelector('.p-setup-address').textContent === 'http://192.0.2.10' && /to configure this device\s+and connect to PixLite\./.test(document.querySelector('.p-setup-message').innerText));
  const panel = document.querySelector('#panel-screen'), setup = document.querySelector('.p-setup');
  check('Setup fits 480 square with a usable More target', setup.scrollHeight <= setup.clientHeight && setup.scrollWidth <= setup.clientWidth && panel.offsetWidth === 480 && panel.offsetHeight === 480 && setup.querySelector('button').offsetHeight >= 48);
  check('Setup exposes no controller discovery or output actions on the panel', !panel.querySelector('[data-action="discover"],[data-action="cue"],[data-action="colour-apply"],[data-id="devices"]'));
  for (const section of ['controls',  'groups', 'visibility', 'display', 'pages']) click(`[data-action="section"][data-id="${section}"]`);
  check('Empty setup web sections remain usable without inventing a target', !state().saved.targets.length && !!document.querySelector('[data-action="section"][data-id="devices"]'));
  click('[data-action="section"][data-id="network"]'); input('[data-address-source]', 'autoip', 'change');
  check('Setup tracks AutoIP fallback without adding a controller', document.querySelector('.p-setup-address').textContent === 'http://169.254.42.10' && state().network.ethernet.mode === 'dhcp');
  click('[data-action="panel-tab"][data-id="more"]'); click('[data-action="panel-network"]');
  check('Network changes remain passcode gated during setup', !!document.querySelector('[data-action="panel-net-login"]') && !state().admin.authorized);
  for (const digit of initialCode) click(`[data-action="panel-net-key"][data-id="${digit}"]`);
  click('[data-action="panel-net-login"]'); await until(() => !state().admin.busy);
  check('Initial admin code opens setup networking', state().admin.authorized && !!document.querySelector('[data-action="panel-net-mode"]'));
  click('[data-action="panel-net-close"]');
  check('Closing setup networking ends the admin session', !state().admin.authorized);
  input('#admin-login', initialCode); click('[data-action="admin-login"]'); await until(() => !state().admin.busy);
  input('[data-network="mode"]', 'static', 'change'); input('[data-network="ip"]', '192.0.2.25');
  click('[data-action="network-apply"]'); click('[data-action="network-keep"]');
  check('Setup instruction follows the confirmed static address', document.querySelector('.p-setup-address').textContent === 'http://192.0.2.25' && !state().candidate);
  click('[data-action="section"][data-id="devices"]'); click('[data-action="discover"]');
  check('Web discovery lists fixtures but leaves setup unconfigured', document.querySelectorAll('[data-action="adopt"]').length === 3 && !state().saved.targets.length && !!document.querySelector('.p-setup'));
  click('[data-action="adopt"][data-id="facade"]');
  check('Adoption stays in draft and does not dismiss saved setup', state().draft.targets.length === 1 && !state().saved.targets.length && !!document.querySelector('.p-setup'));
  click('[data-action="preview-draft"]');
  check('Draft preview can assess the proposed controller without saving it', !document.querySelector('.p-setup') && !state().saved.targets.length);
  click('[data-action="preview-saved"]'); click('[data-action="save"]');
  check('Saving the first controller dismisses setup without requiring a cue', state().saved.targets.length === 1 && !document.querySelector('.p-setup') && !state().lastResult);
  click('#panel-screen [data-action="panel-tab"][data-id="more"]');click('#panel-screen [data-action="panel-web-access"]');
  check('Saving the first controller hides setup credentials without changing the initial code',state().admin.initialCode&&!panel.querySelector('.p-admin-code,[data-action="panel-reveal-code"]'));
  click('#panel-screen [data-action="panel-cancel"]');
  check('Setup, discovery, preview and save changed no output state', JSON.stringify(state().runtime) === initial);
  click('[data-action="toggle-online"][data-id="facade"]');
  check('Disconnect does not return a configured panel to initial setup', state().saved.targets.length === 1 && !document.querySelector('.p-setup'));
  click('[data-action="section"][data-id="devices"]');click('[data-action="remove-target"][data-id="facade"]');click('[data-action="preview-draft"]');
  check('An empty unsaved draft cannot reveal the commissioned setup code',state().saved.targets.length===1&&!state().draft.targets.length&&!!panel.querySelector('.p-setup')&&!panel.querySelector('.p-admin-code,[data-action="panel-reveal-code"]'));
  click('[data-action="preview-saved"]');click('[data-action="discard"]');
  click('[data-action="section"][data-id="backup"]'); click('[data-action="factory-reset"]'); click('[data-action="dialog-close"]');
  check('Cancelling factory reset retains configuration', state().saved.targets.length === 1 && state().network.ethernet.ip === '192.0.2.25');
  click('[data-action="factory-reset"]'); click('[data-action="factory-reset-confirm"]');
  check('Factory reset returns to setup and clears credentials and custom networking', !!document.querySelector('.p-setup') && !state().saved.targets.length && state().network.ethernet.mode === 'dhcp' && !state().admin.configured && !state().session.passcodeConfigured && state().admin.initialCode);
  check('Factory reset restores orange and does not send an output action', state().saved.palette.accent === '#F15A2C' && !state().lastResult && state().saved.pages[0].cues.length === 0);
  return { passed: checks.length, checks };
}
