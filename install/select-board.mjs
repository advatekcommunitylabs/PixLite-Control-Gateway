const panelBoard = 'portworld-yc-sm43p-395hsd'
const hardware = document.querySelector('.hardware-grid')
const flash = document.querySelector('#flash')
const controls = document.querySelector('#flash-controls')
const status = document.querySelector('#flash-status')
const help = document.querySelector('#flash-help')

// Keep old #model guide links usable. Only known cards may supply a route.
/** @param {string | null} id */
function findBoard(id) {
  const board = id && document.getElementById(id)
  return board instanceof HTMLElement && board.matches('article') && board.parentElement === hardware ? board : null
}

function openLinkedBoard() {
  const link = findBoard(location.hash.slice(1))?.querySelector('.board-action')
  if (link instanceof HTMLAnchorElement) location.replace(link.href)
}

function showPanelFrame(path, title) {
  const frame = document.createElement('iframe')
  frame.className = 'panel-installer'
  frame.title = title
  frame.allow = "serial 'self'"
  frame.src = path
  let observer
  frame.addEventListener('load', () => {
    observer?.disconnect()
    const content = frame.contentDocument
    const main = content?.querySelector('main')
    if (!main) return
    // The original signed pages own the USB session. Only match the surrounding
    // presentation and fit the same-origin frame to its current step.
    content.documentElement.dataset.theme = document.documentElement.dataset.theme
    content.body.classList.add('gateway-panel-embed')
    const style = content.createElement('link')
    style.rel = 'stylesheet'
    style.href = new URL('./installer.css', location.href)
    content.head.append(style)
    const resize = () => {
      frame.height = String(Math.ceil(main.getBoundingClientRect().bottom + 16))
    }
    observer = new ResizeObserver(resize)
    observer.observe(main)
    resize()
  })
  controls.append(frame)
  status.hidden = true
}

function selectPanel(params) {
  const mode = params.get('mode') === 'stock' ? 'stock' : 'update'
  const paths = document.querySelector('#panel-install-path')
  paths.hidden = false
  paths.querySelector(`[data-panel-mode="${mode}"]`).setAttribute('aria-current', 'page')
  const stockDownload = help.querySelector('[data-download="stock"]')
  if (stockDownload) stockDownload.hidden = mode !== 'stock'

  if (mode === 'stock') {
    // The stock kit issues a fresh identity over its own loopback origin.
    if (flash.dataset.panelStock === 'usb/' && location.hostname === '127.0.0.1') {
      showPanelFrame('./usb/', 'Touch Panel first installation and recovery')
    } else {
      status.textContent = stockDownload
        ? 'Private bench kit. Extract it and run START-USB.cmd to open the local installer.'
        : 'First installation is awaiting hardware checks. Keep the factory firmware installed.'
    }
  } else if (['usb/', 'touch-panel/usb/index.html'].includes(flash.dataset.panelUpdate)) {
    // The staged updater links to its own recovery guide. Keep older release downloads out of this path.
    help.hidden = true
    showPanelFrame(flash.dataset.panelUpdate, 'Touch Panel signed USB update')
  } else {
    status.textContent = 'Signed updates are awaiting hardware checks. Keep your current firmware installed.'
  }
}

if (flash.dataset.panelUpdate) document.querySelector('[data-panel-state]').textContent = 'Signed update'
if (flash.dataset.panelStock) document.querySelector('[data-panel-state]').textContent = 'Factory installation'
const params = new URLSearchParams(location.search)
const card = findBoard(params.get('board'))
if (card) {
  // Move the selected card’s artwork and help into the common workspace.
  // Availability still comes from the signed panel slots or the ESP catalogue.
  const art = card.querySelector('.board-art')
  const title = card.querySelector('h2')
  const description = card.querySelector('[data-description]')
  const links = card.querySelector('[data-help]')
  if (!(art instanceof SVGSVGElement) || !title || !description || !(links instanceof HTMLElement)) {
    throw new Error('Incomplete hardware card')
  }
  hardware.hidden = true
  flash.hidden = false
  flash.querySelector('.board-id').prepend(art)
  document.querySelector('#flash-title').textContent = title.textContent
  document.querySelector('#flash-description').textContent = description.textContent
  links.hidden = false
  help.append(links)
  if (card.id !== 'sonoff-dongle-m-mg24') {
    document.querySelector('#flash-options').hidden = false
    const source = document.querySelector('[data-firmware-source]')
    if (source instanceof HTMLElement) source.hidden = true
  }
  flash.focus({ preventScroll: true })

  if (card.id === panelBoard) {
    selectPanel(params)
  } else {
    status.textContent = 'Checking browser installation options…'
    try {
      const { initialize } = await import('./usb/page.mjs')
      await initialize(controls, card.id)
      status.hidden = true
    } catch {
      status.textContent = 'The browser installer is unavailable in this copy. Use the hardware guide below.'
    }
  }
} else {
  openLinkedBoard()
  window.addEventListener('hashchange', openLinkedBoard)
}
