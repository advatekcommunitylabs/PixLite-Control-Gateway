/* Run immediately after reloading the disposable context used by mock-setup-evaluate.js. */
async () => {
  for (let i = 0; i < 250 && window.TouchMock.snapshot().session.boot.active; i++) await new Promise(resolve => setTimeout(resolve, 20));
  if (window.TouchMock.snapshot().session.boot.active) throw Error('Startup did not settle');
  const s = window.TouchMock.snapshot(), setup = document.querySelector('.p-setup');
  if (s.saved.targets.length || !setup || setup.textContent.includes('169.254.42.10') || !setup.textContent.includes('192.0.2.10') || s.admin.authorized || s.session.locked || s.lastResult) throw Error('Factory setup did not survive reload');
  return { passed: 1, checks: ['Factory setup survives reload with DHCP guidance, no controllers and no output replay'] };
}
