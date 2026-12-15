// One preference for the chooser and the USB workspace on this origin.
// The embedded panel keeps its own theme, credentials and storage.
const toggle = document.getElementById('setup-theme')
const key = document.querySelector('.device-frame') ? 'advatekTheme' : 'pixlite-gateway-setup-theme'
function setTheme(theme) {
  document.documentElement.dataset.theme = theme
  const next = theme === 'dark' ? 'light' : 'dark'
  toggle.title = `Switch to ${next} theme`
  toggle.setAttribute('aria-label', toggle.title)
  document.querySelector('.panel-installer')?.contentDocument?.documentElement.setAttribute('data-theme', theme)
}
let theme = 'light'
try { if (localStorage.getItem(key) === 'dark') theme = 'dark' } catch { /* Storage can be disabled. */ }
setTheme(theme)
toggle.hidden = false
toggle.addEventListener('click', () => {
  theme = theme === 'dark' ? 'light' : 'dark'
  setTheme(theme)
  try { localStorage.setItem(key, theme) } catch { /* Keep the in-page selection. */ }
})
