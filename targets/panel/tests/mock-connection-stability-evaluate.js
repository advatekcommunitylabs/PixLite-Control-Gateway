/* Disposable host Simulator production preview only. Local fixtures, no hardware. */
async () => {
  const checks = [], state = () => window.TouchMock.snapshot();
  const check = (name, ok) => { if (!ok) throw Error(name); checks.push(name); };
  const click = selector => { const e = document.querySelector(selector); if (!e || e.disabled) throw Error('Unavailable: ' + selector); e.click(); };
  const until = async predicate => { for (let i = 0; i < 150; i++) { if (predicate()) return; await new Promise(r => setTimeout(r, 20)); } throw Error('UI timeout'); };
  const phase = () => document.querySelector('[data-connection-status="garden"]').textContent;
  const toggle = () => click('[data-action="toggle-online"][data-id="garden"]');
  const notice = () => document.querySelector('#connection-notice');
  click('[data-action="reset"]'); click('[data-action="reset-confirm"]');
  click('[data-action="section"][data-id="devices"]');
  const original = JSON.stringify(state().saved), nativeNow = performance.now.bind(performance);
  const originalMedia = window.matchMedia, originalTransition = document.startViewTransition;
  let clock = nativeNow(), transitions = 0;
  if (originalTransition) document.startViewTransition = function(update) { transitions++; return originalTransition.call(this, update); };
  Object.defineProperty(performance, 'now', { configurable: true, value: () => clock });
  try {
    toggle(); const firstLoss = state().runtime.garden.offlineSince;
    clock += 2500; await new Promise(r => setTimeout(r, 520));
    check('First three seconds hold the Online label and suppress notices', phase() === 'Online' && !notice().textContent && document.querySelector('[data-action="cue"][data-id="welcome"]').textContent.includes('Lobby group'));
    check('Quiet debounce still blocks commands immediately', document.querySelector('[data-action="cue"][data-id="welcome"]').disabled && state().busy.length === 0);
    toggle(); clock += 1500; await new Promise(r => setTimeout(r, 520));
    check('A short restored response does not prematurely clear the outage', state().runtime.garden.offlineSince === firstLoss && phase() === 'Online' && !notice().textContent && document.querySelector('[data-action="cue"][data-id="welcome"]').disabled);
    clock += 500; await until(() => state().runtime.garden.offlineSince === null && !document.querySelector('[data-action="cue"][data-id="welcome"]').disabled);
    check('Short interruption recovers without ever displaying Reconnecting', phase() === 'Online' && !notice().textContent);
    toggle(); const secondLoss = state().runtime.garden.offlineSince;
    clock += 1500; toggle(); clock += 800; toggle();
    check('Flapping responses retain the first-loss deadline', state().runtime.garden.offlineSince === secondLoss && phase() === 'Online' && !notice().textContent);
    clock = secondLoss + 3100; await until(() => phase() === 'Reconnecting');
    const before = notice().getBoundingClientRect();
    check('Sustained loss promotes one stable Reconnecting notice', notice().textContent.includes('Garden: Reconnecting') && !document.querySelector('[data-action="cue"][data-id="facade-cue"]').disabled);
    clock = secondLoss + 15000; await until(() => phase() === 'Offline');
    const after = notice().getBoundingClientRect();
    check('Offline changes the existing notice without a layout jump', notice().textContent.includes('Garden: Offline') && Math.abs(before.y-after.y) < 1 && Math.abs(before.height-after.height) < 1);
    check('Offline transition uses a bounded crossfade where supported', !originalTransition || transitions >= 2 && getComputedStyle(document.querySelector('#panel-screen')).viewTransitionName === 'connection-panel');
    if (originalTransition) await until(() => document.getAnimations().some(a => a.animationName?.includes('view-transition') && a.effect?.getTiming().duration === 240));
    toggle(); clock += 1000; await new Promise(r => setTimeout(r, 520));
    check('Brief recovery from Offline retains its label and disabled controls', phase() === 'Offline' && notice().textContent.includes('Garden: Offline') && document.querySelector('[data-action="cue"][data-id="welcome"]').disabled);
    toggle(); check('Another missed response keeps the original outage age', state().runtime.garden.offlineSince === secondLoss && phase() === 'Offline');
    toggle(); clock += 2000; await until(() => phase() === 'Online' && !notice().textContent);
    check('Two stable seconds restore Online without replaying outputs', state().runtime.garden.offlineSince === null && !state().lastResult && state().runtime.garden.mode === 'Live' && JSON.stringify(state().saved) === original);
    window.matchMedia = query => query === '(prefers-reduced-motion: reduce)' ? { matches: true } : originalMedia.call(window, query);
    const beforeReduced = transitions;
    toggle(); clock += 3100; await until(() => phase() === 'Reconnecting');
    clock += 12000; await until(() => phase() === 'Offline');
    check('Reduced-motion preference skips view-transition animation', transitions === beforeReduced && phase() === 'Offline');
  } finally {
    delete performance.now; window.matchMedia = originalMedia;
    if (originalTransition) document.startViewTransition = originalTransition;
    click('[data-action="reset"]'); click('[data-action="reset-confirm"]');
  }
  return { passed: checks.length, checks };
}
