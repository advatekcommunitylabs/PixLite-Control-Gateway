const root = document.documentElement;
const themeButton = document.querySelector('[data-theme-toggle]');
const mobileNavigation = document.querySelector('[data-mobile-navigation]');

// Storage may be unavailable in a restricted browser or private preview.
let savedTheme;
try { savedTheme = localStorage.getItem('advatekTouchGuideTheme'); } catch {}
root.dataset.theme = savedTheme === 'light' ? 'light' : 'dark';
const labelTheme = () => themeButton?.setAttribute('aria-label', `Use ${root.dataset.theme === 'light' ? 'dark' : 'light'} theme`);
labelTheme();

themeButton?.addEventListener('click', () => {
  const next = root.dataset.theme === 'light' ? 'dark' : 'light';
  root.dataset.theme = next;
  try { localStorage.setItem('advatekTouchGuideTheme', next); } catch {}
  labelTheme();
});

document.querySelector('[data-print]')?.addEventListener('click', () => {
  window.print();
});

mobileNavigation?.addEventListener('change', event => {
  const destination = (event.currentTarget as HTMLSelectElement).value;
  if (/^[a-z-]+\.html$/.test(destination)) window.location.href = destination;
});

new ResizeObserver(([entry]) => {
  const value = `${Math.ceil(entry.target.getBoundingClientRect().height)}px`;
  if (root.style.getPropertyValue('--guide-top') !== value) root.style.setProperty('--guide-top', value);
}).observe(document.querySelector('.topbar')!);
