// Highlight the section in view without changing the URL as the user scrolls.
// Explicit navigation survives asynchronous status/layout changes until the
// user scrolls; ordinary scrolling then resumes viewport-based highlighting.
const deviceLinks = [...document.querySelectorAll('.device-frame>nav a, nav[data-gateway-anchor-nav] a')]
const deviceSections = deviceLinks.map(link => document.getElementById(link.hash.slice(1)))
const deviceNav = deviceLinks[0].parentElement
const deviceHeader = deviceNav.hasAttribute('data-gateway-anchor-nav') ? deviceNav.closest('header') : null
const hashSection = (hash = location.hash) => deviceLinks.findIndex(link => link.hash === hash || link.dataset.anchorAlias === hash)
let currentSection, pendingSection, requestedSection = hashSection()
function sectionEdge() {
  // Contact has a sticky header; the SONOFF mobile sidebar itself is sticky.
  const sticky = deviceHeader || (getComputedStyle(deviceNav).display === 'flex' &&
    getComputedStyle(deviceNav).position === 'sticky' ? deviceNav : null)
  return (sticky?.offsetHeight || 0) + 16
}
function showDeviceSection() {
  pendingSection = false
  const edge = sectionEdge()
  const end = window.scrollY + innerHeight >= document.documentElement.scrollHeight - 2
  let index = requestedSection
  if (index < 0) {
    index = 0
    for (let i = 0; i < deviceSections.length; i++) {
      const rect = deviceSections[i].getBoundingClientRect()
      if (rect.top <= edge && rect.top > deviceSections[index].getBoundingClientRect().top) index = i
    }
    if (end && window.scrollY > 0) index = deviceLinks.length - 1
  }
  if (index === currentSection) return
  currentSection = index
  for (const [i, link] of deviceLinks.entries()) {
    if (i === index) link.setAttribute('aria-current', 'location')
    else link.removeAttribute('aria-current')
  }
  const active = deviceLinks[index]
  if (deviceNav.scrollWidth > deviceNav.clientWidth) deviceNav.scrollLeft = active.offsetLeft - (deviceNav.clientWidth - active.offsetWidth) / 2
}
function scheduleDeviceSection() {
  if (pendingSection) return
  pendingSection = true
  requestAnimationFrame(showDeviceSection)
}
function refreshDeviceLayout() {
  const edge = sectionEdge()
  for (const section of deviceSections) section.style.scrollMarginTop = edge + 'px'
  // If a refreshed layout moved the intended heading outside the readable
  // viewport, restore that anchor, not an unrelated scrollspy section.
  if (requestedSection >= 0) {
    const target = deviceSections[requestedSection]
    const rect = target.getBoundingClientRect()
    if (rect.top < edge - 2 || rect.top >= innerHeight - 2) target.scrollIntoView({block:'start', behavior:'instant'})
  }
  scheduleDeviceSection()
}
for (const section of deviceSections) {
  // Native fragment navigation moves sequential keyboard focus to the
  // destination without making it an additional Tab stop.
  if (!section.hasAttribute('tabindex')) section.tabIndex = -1
}
function followDeviceHash(hash) {
  const index = hashSection(hash)
  requestedSection = index
  scheduleDeviceSection()
  if (index < 0 || deviceLinks[index].hash === hash) return
  // Preserve old fragment URLs and history, but focus their named heading.
  requestAnimationFrame(() => {
    if (location.hash !== hash || requestedSection !== index) return
    const target = deviceSections[index]
    target.focus({preventScroll:true})
    target.scrollIntoView({block:'start',behavior:'instant'})
  })
}
// The setup checklist may be re-rendered during polling. Delegation also
// captures repeated clicks on the current fragment, which emit no hashchange.
document.addEventListener('click', event => {
  if (event.defaultPrevented || event.button !== 0 || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return
  const link = event.target.closest?.('a[href^="#"]')
  if (link && hashSection(link.hash) >= 0) followDeviceHash(link.hash)
})
window.addEventListener('hashchange', () => followDeviceHash(location.hash))
window.addEventListener('load', () => {
  if (requestedSection >= 0 && deviceLinks[requestedSection].hash !== location.hash) followDeviceHash(location.hash)
})
window.addEventListener('scroll', scheduleDeviceSection)
window.addEventListener('resize', refreshDeviceLayout)
const releaseSection = () => {requestedSection = -1}
window.addEventListener('wheel', releaseSection, {passive:true})
window.addEventListener('touchmove', releaseSection, {passive:true})
window.addEventListener('pointerdown', event => {if (!deviceNav.contains(event.target)) releaseSection()}, {passive:true})
window.addEventListener('keydown', event => {
  const target = event.target
  if (event.key === 'Tab' || (['PageUp','PageDown','Home','End','ArrowUp','ArrowDown',' '].includes(event.key) &&
    !target.closest?.('input,select,textarea,[contenteditable]') &&
    !(event.key === ' ' && target.closest?.('button,summary')))) releaseSection()
})
// Native scrollbar dragging is not guaranteed to deliver a DOM pointer event.
window.addEventListener('scrollend', () => {
  if (requestedSection < 0) return
  const rect = deviceSections[requestedSection].getBoundingClientRect()
  if (rect.bottom <= sectionEdge() || rect.top >= innerHeight) {releaseSection();scheduleDeviceSection()}
})
const deviceLayout = new ResizeObserver(refreshDeviceLayout)
deviceLayout.observe(document.querySelector('main'))
deviceLayout.observe(deviceHeader || deviceNav)
refreshDeviceLayout()
showDeviceSection()
