// Highlight the section in view without changing the URL as the user scrolls.
// A short final section may never reach the top of the viewport.
const deviceLinks = [...document.querySelectorAll('.device-frame>nav a')]
const deviceSections = deviceLinks.map(link => document.getElementById(link.hash.slice(1)))
let currentSection, pendingSection
function showDeviceSection() {
  pendingSection = false
  const nav = deviceLinks[0].parentElement
  const edge = nav.scrollWidth > nav.clientWidth || getComputedStyle(nav).display === 'flex' ? nav.offsetHeight + 24 : 32
  const end = window.scrollY + innerHeight >= document.documentElement.scrollHeight - 2
  const selected = deviceLinks.findIndex(link => link.hash === location.hash)
  let index = 0
  for (let i = 0; i < deviceSections.length; i++) {
    const rect = deviceSections[i].getBoundingClientRect()
    if (rect.top <= edge && rect.top > deviceSections[index].getBoundingClientRect().top) index = i
    if (i === selected && rect.bottom > 0 && (Math.abs(rect.top - edge) <= 26 || (end && rect.top < innerHeight))) {
      index = i
      break
    }
  }
  if (end && window.scrollY > 0 && index !== selected) index = deviceLinks.length - 1
  if (index === currentSection) return
  currentSection = index
  for (const [i, link] of deviceLinks.entries()) {
    if (i === index) link.setAttribute('aria-current', 'location')
    else link.removeAttribute('aria-current')
  }
  const active = deviceLinks[index]
  if (nav.scrollWidth > nav.clientWidth) nav.scrollLeft = active.offsetLeft - (nav.clientWidth - active.offsetWidth) / 2
}
function scheduleDeviceSection() {
  if (pendingSection) return
  pendingSection = true
  requestAnimationFrame(showDeviceSection)
}
for (const event of ['scroll', 'hashchange', 'resize']) window.addEventListener(event, scheduleDeviceSection)
new ResizeObserver(scheduleDeviceSection).observe(document.querySelector('main'))
showDeviceSection()
