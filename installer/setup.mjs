import { GatewayUsb, actionSlots, createSetupBackup, gestures, ikeaModel, learnedEventLabel, learnedLimits, operatorToken, profilePayload, readSetupBackup, rockerDoubles, setupBackupMaxBytes, validateProfile, validGatewayName, validSiteTime, workspacePasswordError } from './sonoff-usb.mjs'
import { showProgress, actionDescription } from './progress.mjs'
import { defaultOscPort, oscAddress } from './osc-settings.mjs'

const byId = id => document.getElementById(id)
const form = byId('profile')
const password = byId('password')
const connect = byId('connect')
const disconnect = byId('disconnect')
const status = byId('read-status')
const save = byId('save')
const paired = byId('paired-device')
const manual = byId('button')
const siteTime = byId('ntp')
const openPairing = byId('open-pairing')
const finishPairing = byId('finish-pairing')
const findButtons = byId('find-buttons')
const zigbeeMode = byId('zigbee-mode')
const switchZigbeeMode = byId('switch-zigbee-mode')
const zigbeeModeResult = byId('zigbee-mode-result')
const bindIkea = byId('bind-ikea')
const learnButton = byId('learn-button')
const cancelLearn = byId('cancel-learn')
const controllerList = byId('controller-list')
const targetAddress = byId('target')
const targetMac = byId('mac')
const loadMedia = byId('load-media')
const readOutput = byId('read-output')
const clearProfile = byId('clear-profile')
const assistantIp = byId('assistant-ip')
const assistantResult = byId('assistant-result')
const shareTags = byId('assistant-share-tags')
const tagSelect = byId('assistant-tag-select')
const tagType = byId('assistant-tag-type')
const tagName = byId('assistant-tag-name')
const tagSave = byId('assistant-tag-save')
const tagRemove = byId('assistant-tag-remove')
const tagsResult = byId('assistant-tags-result')
const backupFile = byId('backup-file')
const backupResult = byId('backup-result')
const exportBackup = byId('export-backup')
const importBackup = byId('import-backup')
const restoreTags = byId('restore-tags')
const browserUsb = window.isSecureContext && navigator.serial && crypto.subtle
let session
let usbConnected = false
let busy = false
let usbLost = false
let pairingTimer
let devices = []
let pairedSnapshot
let learning
let modeSupported = false
let radioMode
let browseSupported = false
let outputSupported = false
let numberedOsc = false
let advancedActions = false
let supportsLearned = false
let learnedDevices = []
let assistantSeconds
let assistantTimer
let assistantTags
let gatewayName, webEnabled, webAddress, webCues
let gatewayResult = ''
let savedProfile
let importedProfile
let importedTags
let peers
let controllers = []
let scanned = false
let media = []

const sections = byId('setup-sections')
function showSection() {
  for (const link of sections.querySelectorAll('a')) {
    if (link.hash === (location.hash || '#saved-setup')) link.setAttribute('aria-current', 'location')
    else link.removeAttribute('aria-current')
  }
}
window.addEventListener('hashchange', showSection)

const labels = { single: 'Single press', double: 'Double press', long: 'Long press' }
const ikeaLabels = {
  single: 'On · single tap', double: 'Off · single tap', long: 'OSC long input',
  onTwice: 'On · double tap', offTwice: 'Off · double tap',
}
function gestureAddress(gesture) {
  return oscAddress(numberedOsc ? gestures.indexOf(gesture) + 1 : gesture)
}
const cueFields = new Map()
function mountCue(gesture, container) {
  const row = byId('cue-row').content.cloneNode(true)
  const select = row.querySelector('select')
  const fileFields = row.querySelector('.cue-file')
  const mediaSelect = fileFields.querySelector('.cue-media')
  const [file, loop] = fileFields.querySelectorAll('input')
  const fieldset = row.querySelector('fieldset')
  const legend = row.querySelector('legend')
  const fade = row.querySelector('.playback-fade input')
  const intensityFields = row.querySelector('.cue-intensity')
  const intensity = intensityFields.querySelector('select')
  const level = intensityFields.querySelector('.intensity-level')
  const percent = level.querySelector('.intensity-percent')
  const intensityFade = level.querySelector('.intensity-fade')
  select.id = `${gesture}-kind`
  file.id = `${gesture}-file`
  mediaSelect.id = `${gesture}-media`
  loop.id = `${gesture}-loop`
  fade.id = `${gesture}-fade`
  intensity.id = `${gesture}-intensity`
  percent.id = `${gesture}-percent`
  intensityFade.id = `${gesture}-intensity-fade`
  const renderFileFields = () => {
    const hasFile = select.value === 'file'
    const usePicker = media.length > 0
    fileFields.hidden = !hasFile
    file.closest('label').hidden = usePicker
    mediaSelect.closest('label').hidden = !usePicker
    file.disabled = !hasFile || usePicker
    mediaSelect.disabled = !hasFile || !usePicker
    loop.disabled = !hasFile
    file.required = hasFile && !usePicker
    mediaSelect.required = hasFile && usePicker
  }
  const renderActionFields = () => {
    const adjustOnly = select.value === 'intensity'
    const active = advancedActions && Boolean(select.value)
    const showFade = active && !adjustOnly
    const option = select.querySelector('[value="intensity"]')
    option.hidden = option.disabled = !advancedActions
    fade.closest('label').hidden = fade.disabled = !showFade
    fade.required = showFade
    intensityFields.hidden = intensity.disabled = !active
    const keep = intensity.querySelector('[value="keep"]')
    keep.hidden = keep.disabled = adjustOnly
    if (adjustOnly && intensity.value === 'keep') intensity.value = 'set'
    const setLevel = active && intensity.value === 'set'
    level.hidden = percent.disabled = intensityFade.disabled = !setLevel
    percent.required = intensityFade.required = setLevel
    intensityFields.querySelector('.intensity-priority').hidden = !setLevel
  }
  select.addEventListener('change', () => {
    renderFileFields()
    renderActionFields()
  })
  intensity.addEventListener('change', renderActionFields)
  mediaSelect.addEventListener('change', () => { file.value = mediaSelect.value })
  cueFields.set(gesture, { fieldset, legend, mediaSelect, file, renderFileFields, renderActionFields })
  container.append(row)
}
for (const gesture of actionSlots) mountCue(gesture, byId('cues'))

const selectedButton = () => devices.find(device => device.ieee === paired.value)
const isIkea = () => selectedButton()?.model === ikeaModel
const deviceName = device => device.model === ikeaModel ? 'IKEA TRÅDFRI E1743' :
  device.model === 'SNZB-01P' ? 'SONOFF SNZB-01P' : device.model || 'Zigbee device'
function defaultDeviceName(device) {
  const suffix = device.ieee.slice(-4)
  if (pairedSnapshot.some(other => other.ieee !== device.ieee && other.ieee.endsWith(suffix))) {
    return `Zigbee ${device.ieee}`
  }
  const label = device.model === ikeaModel || device.model === 'SNZB-01P' ? deviceName(device) : 'Zigbee device'
  return `${label} ${suffix}`
}
const pairingStatus = (device, snapshot) => device?.interviewPending ? 'Setup incomplete' :
  device ? 'Paired' : snapshot ? 'Missing from paired list' : 'Pairing status unknown'
const inputKey = (device, input) => `input-${device.id}-${input.e}`
const directZigbee = () => !modeSupported || radioMode?.active === 'direct'

function element(tag, label, className) {
  const node = document.createElement(tag)
  if (label) node.textContent = label
  if (className) node.className = className
  return node
}

function row(title, detail) {
  const wrapper = element('div', '', 'device-row')
  const info = element('div')
  info.append(element('strong', title), element('small', detail))
  wrapper.append(info)
  return wrapper
}

function addActions(wrapper, entries) {
  if (!entries.length) return
  const list = element('ul')
  for (const [label, cue] of entries) list.append(element('li', `${label} → ${actionDescription(cue)}`))
  wrapper.append(list)
}

function fillPeer(peer) {
  byId('peer-mac').value = peer?.mac ?? ''
  byId('peer-ip').value = peer?.ip ?? ''
  byId('peer-name').value = peer?.name ?? ''
  byId('peer-password').value = ''
}

function changePeer(peer, password) {
  byId('peer-password').value = ''
  runUsb(async () => {
    const status = byId('peer-status')
    try {
      peers = await session.changePeer(peer, password)
      fillPeer()
      byId('peer-select').value = ''
      status.textContent = (password === null ? 'Removed.' : 'Saved.') + ' Refresh the Ethernet workspace.'
    } catch (e) { status.textContent = e.message }
  })
}

byId('peer-select').onchange = e => fillPeer(controllers.find(p => p.mac === e.target.value))
byId('peer-save').onclick = () => changePeer({
  name:byId('peer-name').value.trim(), ip:byId('peer-ip').value.trim(),
  mac:byId('peer-mac').value.trim().replace(/[:-]/g,'').toUpperCase()
}, byId('peer-password').value)

function renderPeers(unavailable) {
  const box = byId('extra-controllers')
  box.hidden = !peers || !savedProfile
  if (box.hidden) return
  const list = byId('peer-list')
  list.replaceChildren()
  for (const peer of peers) {
    const view = row(peer.name, peer.ip + ' · ' + peer.mac)
    for (const name of ['Edit','Remove']) {
      const button = element('button',name)
      button.type = 'button'
      button.onclick = () => {
        if (name === 'Edit') fillPeer(peer)
        else if (confirm('Remove ' + peer.name + '?')) changePeer(peer, null)
      }
      view.append(button)
    }
    list.append(view)
  }
  const select = byId('peer-select'), previous = select.value
  select.replaceChildren(new Option('Enter details manually',''))
  for (const peer of controllers) {
    if (peer.mac.toUpperCase() !== savedProfile.mac) select.add(new Option(peer.name + ' · ' + peer.ip,peer.mac))
  }
  select.value = previous
  for (const field of box.querySelectorAll('button,input,select')) field.disabled = unavailable
}

function renderOverview(unavailable) {
  renderPeers(unavailable)
  byId('web-access').hidden = webEnabled === undefined
  byId('web-state').textContent = webEnabled
    ? (webAddress ? 'Sign in as admin.' : 'Enabled. Connect Ethernet and read gateway status for the address.')
    : 'Off. USB setup still works.'
  if (webEnabled && webAddress) {
    const link = document.createElement('a')
    link.href = 'http://' + webAddress + '/'
    link.target = '_blank'
    link.rel = 'noreferrer'
    link.textContent = ' Open ' + webAddress
    // The dashboard opens separately. Keep USB until the user has verified access.
    byId('web-state').append(link, '. Once the dashboard opens, choose Disconnect USB here to free the port.')
  }
  if (webCues) byId('web-state').append(' ' + webCues + ' Ethernet cues. The JSON export excludes them. Remove them in the workspace before changing PixLite or clearing setup.')
  byId('web-save').textContent = webEnabled ? 'Change password' : 'Enable Ethernet access'
  byId('web-off').disabled = unavailable || !webEnabled
  for (const id of ['web-password', 'web-repeat', 'web-save']) byId(id).disabled = unavailable || webEnabled === undefined
  const canName = gatewayName !== undefined
  byId('gateway-identity').hidden = !canName
  byId('gateway-name').disabled = byId('save-name').disabled = unavailable || !canName
  byId('saved-setup-title').textContent = gatewayName || 'Overview'
  byId('gateway-result').textContent = gatewayResult ? 'Last gateway status: ' + gatewayResult : ''
  const list = byId('setup-progress')
  list.replaceChildren()
  if (savedProfile === undefined) return
  // Progress comes only from device readback. Unsaved drafts and imported
  // settings cannot complete setup. The status is not a per-cue receipt.
  // Learning stores an event even if no action was selected for it.
  const hasInput = Boolean(savedProfile?.inputs?.length || savedProfile?.button || savedProfile?.osc)
  const mapped = Boolean(savedProfile?.inputs?.some(input => input.a) ||
    (savedProfile?.button || savedProfile?.osc) && actionSlots.some(slot => savedProfile[slot]))
  const steps = [
    ...(canName ? [['Name gateway', '#gateway-identity', gatewayName !== 'PixLite Control Gateway']] : []),
    ['Choose PixLite', '#setup-controller', Boolean(savedProfile?.mac)],
    ['Choose input', '#setup-inputs', hasInput],
    ['Save cue', byId('setup-actions-link').hidden ? '#setup-inputs' : byId('setup-actions-link').hash, mapped],
  ]
  if (mapped) steps.push(['Trigger a cue, then read status', '#read-status'])
  showProgress(list, steps, 'Saved', 'Set up')
}

function renderInventory(unavailable) {
  renderOverview(unavailable)
  const saved = byId('saved-devices')
  const roster = byId('paired-devices')
  saved.replaceChildren()
  roster.replaceChildren()
  if (!savedProfile) {
    saved.append(element('div', savedProfile === null ? 'No setup saved on this dongle.' :
      usbConnected ? 'Saved setup is unavailable.' : 'Connect USB to view the saved setup.', 'empty-state'))
  } else {
    const matches = controllers.filter(item => item.mac.toUpperCase() === savedProfile.mac)
    const peer = matches.find(item => item.ip === savedProfile.target)
    const moved = !peer && matches.length === 1 ? matches[0] : undefined
    const network = peer ? 'Found on Ethernet' : moved ? `New address ${moved.ip}. Choose it under PixLites.` :
      scanned ? 'Not found in the last scan' : 'Ethernet status unknown'
    saved.append(row(peer?.name ?? moved?.name ?? 'PixLite Mk3', `${savedProfile.target} · ${network}`))
    if (savedProfile.button) {
      const current = pairedSnapshot?.find(item => item.ieee === savedProfile.button)
      const wrapper = row(current ? deviceName(current) : 'Saved Zigbee button', pairingStatus(current, pairedSnapshot))
      const display = current?.model === ikeaModel || savedProfile.onTwice || savedProfile.offTwice ? ikeaLabels : labels
      addActions(wrapper, actionSlots.filter(slot => savedProfile[slot]).map(slot => [display[slot] ?? labels[slot], savedProfile[slot]]))
      saved.append(wrapper)
    }
    for (const [index, device] of (savedProfile.devices ?? []).entries()) {
      const current = pairedSnapshot?.find(item => item.ieee === device.id)
      const wrapper = row(device.n, pairingStatus(current, pairedSnapshot))
      const inputs = savedProfile.inputs.filter(input => input.d === index)
      addActions(wrapper, inputs.map(input => [input.n, input.a]))
      saved.append(wrapper)
    }
    if (savedProfile.osc) {
      const wrapper = row('OSC', `Sender ${savedProfile.osc.sender} · port ${savedProfile.osc.port}`)
      addActions(wrapper, gestures.filter(slot => savedProfile[slot]).map(slot => [gestureAddress(slot), savedProfile[slot]]))
      saved.append(wrapper)
    }
  }
  if (!pairedSnapshot?.length) {
    roster.append(element('div', pairedSnapshot ? 'No Zigbee devices paired.' :
      'Connect USB or select Find paired buttons to view paired devices.', 'empty-state'))
    return
  }
  for (const device of pairedSnapshot) {
    const named = learnedDevices.find(item => item.id === device.ieee)
    if (device.interviewPending) {
      roster.append(row(named?.n ?? deviceName(device),
        `Setup incomplete · ${device.ieee.slice(-4)} · Wake it, then select Find paired buttons.`))
      continue
    }
    const original = paired.value === device.ieee || manual.value.trim().toUpperCase() === device.ieee
    const count = named?.inputs.filter(input => input.a).length ?? 0
    const wrapper = row(named?.n ?? deviceName(device), `Paired · ${device.ieee.slice(-4)} · ${named ?
      `${count} ${count === 1 ? 'action' : 'actions'}` : original ? 'Original button setup' : 'Ready to set up'}`)
    if (supportsLearned && !original) {
      const configure = element('button', named ? 'Edit cues' : 'Set up')
      wrapper.firstElementChild.id = `paired-${device.ieee}`
      configure.setAttribute('aria-describedby', wrapper.firstElementChild.id)
      configure.type = 'button'
      configure.disabled = unavailable || (!named && learnedDevices.length >= learnedLimits.devices)
      configure.addEventListener('click', () => {
        if (!named) {
          learnedDevices.push({ id: device.ieee, n: defaultDeviceName(device), inputs: [] })
          rebuildLearned()
          render()
        }
        byId(`name-${device.ieee}`)?.focus()
      })
      wrapper.append(configure)
    }
    roster.append(wrapper)
  }
}

function showOscFields() {
  const enabled = byId('osc').checked
  byId('button').setCustomValidity('')
  byId('osc-settings').hidden = !enabled
  for (const field of byId('osc-settings').querySelectorAll('input')) {
    field.disabled = !enabled
    field.required = enabled
  }
}

byId('osc').addEventListener('change', () => {
  showOscFields()
  render()
})

function targetMacValue() {
  return targetMac.value.trim().replace(/[:-]/g, '').toUpperCase()
}

function savedOperatorAvailable() {
  return savedProfile?.target === targetAddress.value.trim() && savedProfile.mac === targetMacValue()
}

function showConnection(message, tone = '') {
  const connection = byId('connection')
  connection.textContent = message
  connection.dataset.tone = tone
}

function showGatewayStatus(value) {
  gatewayResult = value
  showConnection(value === 'Unconfigured' ? 'Ready to set up.' : `Gateway status: ${value}`, value === 'Configured' ? 'success' : '')
}

function showResult(message) {
  byId('save-result').textContent = message
}

function showPairing(message) { byId('pairing-result').textContent = message }
function showTime(message) { byId('time-result').textContent = message }
function showLearn(message) { byId('learn-result').textContent = message }
function showControllers(message) { byId('controller-result').textContent = message }
function showMedia(message) { byId('media-result').textContent = message }

function showZigbeeMode(mode) {
  radioMode = mode
  zigbeeMode.value = mode?.active ?? ''
  if (!mode) {
    zigbeeModeResult.textContent = usbConnected ? modeSupported ?
      'Zigbee mode could not be read. Read gateway status to check again.' :
      'This firmware provides direct Zigbee setup.' : 'Connect USB to view the current mode.'
  } else if (mode.state === 'ready') {
    if (mode.available.length > 1) {
      zigbeeModeResult.textContent = 'Switching pauses Zigbee input while the radio changes mode.'
    } else {
      zigbeeModeResult.textContent = mode.active === 'direct' ? 'Direct Zigbee is active on this firmware.' :
        'Smart-home hub mode is active on this firmware.'
    }
  } else {
    zigbeeModeResult.textContent = mode.state === 'recovery'
      ? 'The radio needs recovery. Use the Dongle-M recovery instructions.'
      : mode.state === 'switching' ? 'The Zigbee radio is switching modes.' :
        'The Zigbee radio is starting. Read gateway status to check again.'
  }
}

function displayMedia(names) {
  media = names
  const choices = document.createDocumentFragment()
  choices.append(new Option('Choose a scene or playlist', ''))
  for (const [label, extension] of [['Scenes', '.scn'], ['Playlists', '.pl']]) {
    const group = element('optgroup')
    group.label = label
    for (const name of names.filter(item => item.endsWith(extension))) group.append(new Option(name, name))
    if (group.children.length) choices.append(group)
  }
  for (const { mediaSelect, file, renderFileFields } of cueFields.values()) {
    mediaSelect.replaceChildren(choices.cloneNode(true))
    mediaSelect.value = media.includes(file.value) ? file.value : ''
    renderFileFields()
  }
}

function fillCue(slot, cue) {
  byId(`${slot}-kind`).value = cue?.kind ?? ''
  byId(`${slot}-file`).value = cue?.file ?? ''
  byId(`${slot}-loop`).checked = cue?.loop ?? false
  byId(`${slot}-fade`).value = (cue?.fadeMs ?? 0) / 1000
  byId(`${slot}-intensity`).value = cue?.intensity?.kind ?? 'keep'
  byId(`${slot}-percent`).value = cue?.intensity?.percent ?? 100
  byId(`${slot}-intensity-fade`).value = (cue?.intensity?.fadeMs ?? 0) / 1000
}

function rebuildLearned() {
  const editor = byId('learned-devices')
  editor.replaceChildren()
  for (const slot of cueFields.keys()) if (slot.startsWith('input-')) cueFields.delete(slot)
  for (const device of learnedDevices) {
    const card = element('article', '', 'learned-device')
    const label = element('label', 'Device name')
    const name = element('input')
    name.id = `name-${device.id}`
    name.dir = 'auto'
    name.value = device.n
    name.maxLength = 24
    name.required = true
    name.addEventListener('input', () => { device.n = name.value })
    label.append(name)
    const actions = element('div', '', 'links')
    const learn = element('button', 'Learn a press')
    learn.type = 'button'
    learn.id = `learn-${device.id}`
    learn.addEventListener('click', () => learnState(device))
    const remove = element('button', 'Remove setup')
    remove.type = 'button'
    remove.addEventListener('click', () => {
      if (busy) return
      learnedDevices = learnedDevices.filter(item => item !== device)
      rebuildLearned()
      render()
      byId('save').focus()
    })
    actions.append(learn, remove)
    const cues = element('div', '', 'cue-list')
    card.append(label, actions, cues)
    if (pairedSnapshot?.find(item => item.ieee === device.id)?.model === ikeaModel) {
      const help = element('details', '', 'pair-help')
      const link = element('button', 'Link rockers')
      link.type = 'button'
      link.addEventListener('click', () => linkIkea(
        pairedSnapshot?.find(item => item.ieee === device.id),
        value => { byId('event-result').textContent = value }, true))
      help.append(element('summary', 'IKEA rocker troubleshooting'),
        element('p', 'If Learn misses a press, tap On to wake the remote, then link its rockers.'), link)
      card.append(help)
    }
    editor.append(card)
    for (const input of device.inputs) {
      const slot = inputKey(device, input)
      mountCue(slot, cues)
      const { fieldset, legend, renderActionFields } = cueFields.get(slot)
      legend.textContent = input.n
      const stateLabel = element('label', 'State name')
      const stateName = element('input')
      stateName.value = input.n
      stateName.maxLength = 24
      stateName.required = true
      stateName.addEventListener('input', () => {
        input.n = stateName.value
        legend.textContent = stateName.value || 'Learned state'
      })
      stateLabel.append(stateName)
      legend.after(stateLabel)
      const removeState = element('button', 'Remove state')
      removeState.type = 'button'
      removeState.addEventListener('click', () => {
        if (busy) return
        device.inputs = device.inputs.filter(item => item !== input)
        rebuildLearned()
        render()
        byId(`learn-${device.id}`)?.focus()
      })
      fieldset.append(removeState)
      fillCue(slot, input.a)
      renderActionFields()
      const update = () => { input.a = readCue(slot) }
      fieldset.addEventListener('input', update)
      fieldset.addEventListener('change', update)
    }
  }
  displayMedia(media)
}

function resetTargetMedia(clearAssignments) {
  if (clearAssignments) {
    // A typed Operator password belongs to the previous controller.
    password.value = ''
    for (const { file } of cueFields.values()) file.value = ''
    for (const device of learnedDevices) {
      for (const input of device.inputs) if (input.a?.kind === 'file') input.a.file = ''
    }
  }
  displayMedia([])
  showMedia('')
  byId('output-result').textContent = ''
  byId('output-levels').hidden = true
}

function applyController(row) {
  const sameController = targetMacValue() === row.mac.toUpperCase()
  if (!sameController || targetAddress.value.trim() !== row.ip) {
    // Media mappings follow the controller MAC. A new IP still needs fresh
    // Operator authorization, and the media list must be read at that address.
    password.value = ''
    resetTargetMedia(!sameController)
  }
  targetAddress.value = row.ip
  targetMac.value = row.mac
  targetAddress.setCustomValidity('')
  targetMac.setCustomValidity('')
  byId('manual-controller').open = false
}

async function scanControllers() {
  showControllers('Looking for PixLite Mk3 controllers on Ethernet…')
  try {
    const found = await session.scanControllers()
    scanned = true
    controllers = found
    controllerList.replaceChildren(new Option('Choose a PixLite', ''))
    for (const [index, row] of found.entries()) controllerList.add(new Option(`${row.name} (${row.ip})`, String(index)))
    const previous = found.findIndex(row => row.ip === targetAddress.value && row.mac.toUpperCase() === targetMac.value.toUpperCase())
    if (previous >= 0) {
      controllerList.value = String(previous)
      byId('manual-controller').open = false
    } else if (found.length === 1 && !targetAddress.value && !targetMac.value) {
      controllerList.value = '0'
      applyController(found[0])
    } else {
      // Offer discovery first. Keep a manual draft visible if it didn't match.
      byId('manual-controller').open = !found.length || Boolean(targetAddress.value || targetMac.value)
    }
    showControllers(found.length ? `${found.length} PixLite ${found.length === 1 ? 'found' : 'controllers found'}.` :
      'No PixLite Mk3 found. Check Ethernet or enter the controller address manually.')
  } catch (error) {
    scanned = false
    controllers = []
    controllerList.replaceChildren(new Option('Choose a PixLite', ''))
    byId('manual-controller').open = true
    showControllers(error.message)
  }
}

function render() {
  const unavailable = busy || !session
  const pairing = Boolean(pairingTimer)
  const direct = directZigbee()
  const ikea = isIkea()
  // Keep double taps visible when the device interview is temporarily unavailable.
  const previousProfile = importedProfile ?? savedProfile
  const savedIkea = (paired.value || manual.value.trim()) === previousProfile?.button &&
    rockerDoubles.some(gesture => Boolean(previousProfile?.[gesture]))
  const rocker = ikea || savedIkea
  const osc = byId('osc').checked
  const oscOnly = osc && !paired.value && !manual.value.trim()
  const cueLabels = rocker ? ikeaLabels : labels
  byId('osc-addresses').textContent = gestures.map(gestureAddress).join(', ')
  const usbState = byId('usb-state')
  const usbLabel = usbConnected ? 'Dongle-M connected over USB' : 'USB disconnected'
  if (usbState.textContent !== usbLabel) usbState.textContent = usbLabel
  usbState.dataset.connected = String(usbConnected)
  // The USB handshake establishes capabilities. Until then, keep draft
  // controls intact but out of the tab order and show one clear next step.
  form.hidden = byId('saved-setup').hidden = sections.hidden = byId('setup-time').hidden = !usbConnected
  byId('setup-start').hidden = byId('connection-instructions').hidden = usbConnected
  byId('usb-help').hidden = byId('usb-port-help').hidden = usbConnected
  connect.disabled = !browserUsb || busy || Boolean(session)
  connect.hidden = Boolean(session)
  disconnect.disabled = unavailable
  disconnect.hidden = !session
  status.disabled = unavailable
  status.hidden = !session
  byId('controller-picker').hidden = !browseSupported
  byId('scan-controllers').disabled = unavailable || pairing
  controllerList.disabled = unavailable || pairing || !controllers.length
  loadMedia.hidden = !browseSupported
  byId('controller-output').hidden = !outputSupported
  const savedOperator = savedOperatorAvailable()
  password.required = !savedOperator
  byId('saved-operator').hidden = !savedOperator
  byId('operator-help').hidden = savedOperator
  password.setAttribute('aria-describedby', savedOperator ? 'saved-operator' : 'operator-help')
  loadMedia.disabled = unavailable || pairing || !targetAddress.value.trim() || !targetMac.value.trim() || (!password.value && !savedOperator)
  readOutput.disabled = !outputSupported || loadMedia.disabled
  byId('saved-profile-actions').hidden = !savedProfile
  clearProfile.disabled = unavailable || pairing || !direct || !savedProfile || !!peers?.length
  save.disabled = unavailable || pairing || !direct
  byId('save-time').disabled = unavailable || pairing
  exportBackup.disabled = backupFile.disabled = unavailable || pairing || savedProfile === undefined
  importBackup.disabled = backupFile.disabled || !backupFile.files.length
  byId('backup-tags').hidden = !importedTags
  restoreTags.disabled = unavailable || pairing || !assistantTags || !importedTags
  if (importedTags) {
    const count = importedTags.tags.length
    byId('backup-tags-summary').textContent = assistantTags
      ? `Backup has ${count} ${count === 1 ? 'tag' : 'tags'}. Discovery sharing is ${importedTags.shared ? 'on' : 'off'}.`
      : 'This gateway has no confirmed tag support.'
  }
  byId('assistant-settings').hidden = assistantSeconds === undefined
  assistantIp.disabled = unavailable || pairing
  assistantIp.checked = assistantSeconds > 0
  assistantIp.indeterminate = assistantSeconds === null
  byId('assistant-tags').hidden = assistantTags === undefined
  for (const field of [shareTags, tagSelect, tagType, tagName, tagSave]) field.disabled = unavailable || pairing || !assistantTags
  tagRemove.disabled = tagSave.disabled || tagSelect.value === 'new'
  shareTags.checked = assistantTags?.shared === true
  shareTags.indeterminate = assistantTags === null
  const canSwitch = !unavailable && !pairing && radioMode?.state === 'ready' && radioMode.available.length > 1
  zigbeeMode.disabled = !canSwitch
  for (const option of zigbeeMode.options) {
    option.disabled = !radioMode?.available.includes(option.value)
  }
  switchZigbeeMode.disabled = !canSwitch || !radioMode.available.includes(zigbeeMode.value) ||
    zigbeeMode.value === radioMode.active
  byId('zigbee-direct-setup').hidden = !direct
  openPairing.disabled = unavailable || pairing || !direct
  openPairing.hidden = pairing
  finishPairing.disabled = unavailable
  finishPairing.hidden = !pairing
  findButtons.disabled = unavailable || pairing
  paired.disabled = unavailable || pairing || devices.length === 0
  bindIkea.disabled = unavailable || pairing
  byId('ikea-link').hidden = !ikea
  byId('learn-controls').hidden = !paired.value
  learnButton.disabled = unavailable || pairing || !paired.value
  learnButton.hidden = Boolean(learning)
  cancelLearn.hidden = !learning || learning.event
  cancelLearn.disabled = Boolean(learning?.cancelled)
  manual.disabled = Boolean(learning)
  byId('rocker-timing').hidden = !rocker || !advancedActions
  const showOriginal = direct && (!supportsLearned || Boolean(paired.value || manual.value.trim() || osc))
  byId('setup-cues').hidden = !showOriginal
  for (const gesture of actionSlots) {
    const { fieldset, legend, renderActionFields } = cueFields.get(gesture)
    const address = osc && gestures.includes(gesture) ? gestureAddress(gesture) : ''
    legend.textContent = oscOnly ? address : [cueLabels[gesture], address].filter(Boolean).join(' · ')
    const hidden = rockerDoubles.includes(gesture) ? !rocker || !advancedActions : rocker && gesture === 'long' && !osc
    fieldset.hidden = fieldset.disabled = hidden || !showOriginal
    renderActionFields()
  }
  const showLearned = direct && supportsLearned && learnedDevices.length > 0
  byId('learned-setup').hidden = !showLearned
  const actionsLink = byId('setup-actions-link')
  actionsLink.hidden = !showLearned && !showOriginal
  actionsLink.setAttribute('href', showLearned ? '#learned-setup' : '#setup-cues')
  showSection()
  const full = learnedDevices.reduce((sum, device) => sum + device.inputs.length, 0) >= learnedLimits.inputs
  for (const device of learnedDevices) {
    const learn = byId(`learn-${device.id}`)
    learn.disabled = unavailable || pairing || full || !pairedSnapshot?.some(item => item.ieee === device.id && !item.interviewPending)
  }
  for (const field of byId('learned-devices').querySelectorAll('button:not([id^="learn-"])')) {
    field.disabled = unavailable || pairing
  }
  byId('cancel-event').hidden = !learning?.event
  byId('cancel-event').disabled = Boolean(learning?.cancelled)
  renderInventory(unavailable || pairing)
}

function endPairing() {
  clearTimeout(pairingTimer)
  pairingTimer = undefined
}

function displayDevices(found) {
  pairedSnapshot = found
  const previousProfile = importedProfile ?? savedProfile
  const manualSaved = manual.value === previousProfile?.button ? previousProfile.button : ''
  const previous = paired.value || manualSaved
  devices = found.filter(device => device.model === ikeaModel || device.model === 'SNZB-01P')
  paired.options.length = 1
  for (const device of devices) {
    const name = device.model === ikeaModel ? 'IKEA TRÅDFRI E1743' : 'SONOFF SNZB-01P'
    paired.add(new Option(`${name} (${device.ieee})`, device.ieee))
  }
  paired.value = devices.some(device => device.ieee === previous) ? previous : ''
  if (paired.value && manualSaved) manual.value = ''
  if (!paired.value && previous && !manual.value) {
    // Preserve the draft identity if the device disappears, without keeping
    // a stale short address available for Link or Learn.
    manual.value = previous
    manual.closest('details').open = true
  }
}

function loadProfileDraft(profile) {
  targetAddress.value = profile?.target ?? ''
  targetMac.value = profile?.mac ?? ''
  paired.value = ''
  manual.value = profile?.button ?? ''
  manual.closest('details').open = Boolean(manual.value)
  byId('osc').checked = Boolean(profile?.osc)
  byId('osc-sender').value = profile?.osc?.sender ?? ''
  byId('osc-port').value = profile?.osc?.port ?? defaultOscPort
  showOscFields()
  for (const gesture of actionSlots) {
    fillCue(gesture, profile?.[gesture])
  }
  learnedDevices = (profile?.devices ?? []).map((device, index) => ({
    ...device, inputs: (profile?.inputs ?? []).filter(input => input.d === index).map(input => ({ ...input })),
  }))
  rebuildLearned()
  byId('legacy-input').open = !supportsLearned || Boolean(profile?.button)
  resetTargetMedia(false)
  controllerList.value = ''
  byId('manual-controller').open = Boolean(profile) || !controllers.length
  for (const field of form.querySelectorAll('input, select')) field.setCustomValidity('')
}

function loadSavedProfile(profile) {
  savedProfile = profile
  importedProfile = undefined
  loadProfileDraft(profile)
  showResult(profile ? 'Saved cue setup loaded.' : '')
}

async function closeSession() {
  const closing = session
  session = undefined
  usbConnected = false
  modeSupported = false
  showZigbeeMode(undefined)
  browseSupported = false
  outputSupported = false
  numberedOsc = false
  advancedActions = false
  supportsLearned = false
  clearTimeout(assistantTimer)
  assistantSeconds = undefined
  assistantResult.textContent = ''
  assistantTags = undefined
  peers = undefined
  for (const key of ['mac','ip','name','password']) byId('peer-'+key).value = ''
  byId('peer-status').textContent = ''
  webEnabled = webAddress = webCues = undefined
  byId('web-repeat').value = byId('web-password').value = byId('web-result').textContent = ''
  gatewayName = undefined
  gatewayResult = byId('gateway-name').value = byId('name-result').textContent = ''
  savedProfile = undefined
  importedProfile = importedTags = undefined
  backupFile.value = ''
  backupResult.textContent = ''
  tagsResult.textContent = ''
  tagSelect.replaceChildren(new Option('New tag', 'new'))
  tagType.value = tagName.value = ''
  controllers = []
  scanned = false
  controllerList.replaceChildren(new Option('Choose a PixLite', ''))
  loadProfileDraft(null)
  siteTime.value = ''
  showControllers('')
  if (learning) learning.cancelled = true
  endPairing()
  displayDevices([])
  pairedSnapshot = undefined
  password.value = ''
  await closing?.close()
}

async function runUsb(operation) {
  if (busy) return
  busy = true
  render()
  try {
    await operation()
  } finally {
    if (usbLost) {
      usbLost = false
      if (session) {
        await closeSession()
        showConnection('USB connection lost. Reconnect to continue.', 'error')
      }
    }
    busy = false
    render()
  }
}

function showAssistantStatus(seconds, message) {
  clearTimeout(assistantTimer)
  assistantSeconds = seconds
  const text = message || (seconds ? 'IP changes are enabled. Refresh your device list before changing the IP.' : 'IP changes are disabled.')
  if (assistantResult.textContent !== text) assistantResult.textContent = text
  if (seconds > 0) {
    assistantTimer = setTimeout(function refresh() {
      if (!session) return
      if (busy) {
        assistantTimer = setTimeout(refresh, 1000)
        return
      }
      void runUsb(async () => {
        try { showAssistantStatus(await session.assistantStatus()) } catch {
          showAssistantStatus(null, 'Permission could not be confirmed. Read gateway status over USB.')
        }
      })
    }, Math.min(seconds, 5) * 1000)
  }
}

function loadTagFields() {
  const tag = assistantTags?.tags[Number(tagSelect.value)]
  tagType.value = tag?.type ?? ''
  tagName.value = tag?.name ?? ''
}

function showAssistantTags(info, preferred = tagSelect.value) {
  assistantTags = info
  if (!info) return
  const options = info.tags.map((tag, index) => new Option(tag.type ? `${tag.type}: ${tag.name}` : tag.name, String(index)))
  if (options.length < 10) options.unshift(new Option('New tag', 'new'))
  tagSelect.replaceChildren(...options)
  if (options.some(option => option.value === preferred)) tagSelect.value = preferred
  loadTagFields()
}

async function refreshAssistantTags(usb, probe = false) {
  try { showAssistantTags(await usb.assistantTags(probe)) } catch {
    if (assistantTags !== undefined) showAssistantTags(null)
  }
}

async function connectUsb() {
  showResult('')
  showPairing('')
  showTime('')
  showLearn('')
  showConnection('Choose the Dongle-M in the USB picker.')
  let port
  try {
    port = await navigator.serial.requestPort()
  } catch (error) {
    showConnection(error.name === 'NotFoundError' ? 'No USB port selected.' : 'USB access was blocked. Check browser permissions.', error.name === 'NotFoundError' ? 'warning' : 'error')
    return
  }
  showConnection('Opening the USB port…')
  const usb = new GatewayUsb(port, () => {
    // An in-flight exchange reports its own failure, including an unconfirmed write.
    if (session !== usb) return
    if (busy) usbLost = true
    else runUsb(async () => {
      await closeSession()
      showConnection('USB connection lost. Reconnect to continue.', 'error')
    })
  })
  session = usb
  try {
    await usb.open()
  } catch {
    await closeSession()
    showConnection('USB port unavailable. Choose Disconnect USB in other setup tabs, close any serial monitor and try again.', 'error')
    return
  }
  showConnection('Waiting for the gateway. This can take about 12 seconds.')
  try {
    const value = await usb.waitForStatus()
    usbConnected = true
    showGatewayStatus(value)
    render()
    let settings
    try { settings = await usb.readProfile(true) } catch { /* Earlier builds do not report a saved profile. */ }
    if (settings) {
      advancedActions = settings.actionVersion === 2
      supportsLearned = settings.learnVersion === 1
      outputSupported = settings.outputVersion === 1
      if ([3,15].includes(settings.peerLimit)) {
        byId('peer-limit').textContent = settings.peerLimit
        try { peers = await usb.readPeers() } catch { peers = undefined }
      }
      webAddress = settings.webAddress
      webCues = settings.webCues
      webEnabled = settings.webEnabled
      gatewayName = settings.gatewayName
      byId('gateway-name').value = gatewayName ?? ''
      numberedOsc = settings.oscVersion === 1
      modeSupported = settings.zigbeeModeVersion === 1
      loadSavedProfile(settings.profile)
      try {
        const server = await usb.readSiteTime()
        siteTime.value = server && validSiteTime(server) ? server : ''
        if (siteTime.value) showTime(settings.siteTimeReady ? 'Site time synced.' : 'Waiting for the time server.')
      } catch { /* Keep the form available if the time-server read does not answer. */ }
    }
    if (modeSupported) {
      try { showZigbeeMode(await usb.zigbeeMode()) } catch { showZigbeeMode(undefined) }
    } else showZigbeeMode(undefined)
    // Prior bench builds still support manual commissioning.
    try { browseSupported = await usb.browseCapabilities(true) === '1' } catch { browseSupported = false }
    try { showAssistantStatus(await usb.assistantStatus(true)) } catch { assistantSeconds = undefined }
    if (assistantSeconds !== undefined) await refreshAssistantTags(usb, true)
    if (browseSupported) {
      render()
      await scanControllers()
    }
    if (directZigbee() && (savedProfile?.button || advancedActions)) await findPairedButtons()
  } catch {
    await closeSession()
    showConnection('No gateway reply. Check the USB port and installed firmware.', 'error')
  }
}

assistantIp.addEventListener('change', () => {
  const enabled = assistantIp.checked
  void runUsb(async () => {
    try {
      const seconds = await session.setAssistantIp(enabled)
      showAssistantStatus(seconds, seconds === null ? 'Connect Ethernet and wait for a gateway IP address, then try again.' : '')
    } catch {
      showAssistantStatus(null, 'Permission could not be confirmed. Read gateway status over USB.')
    }
  })
})

tagSelect.addEventListener('change', () => {
  loadTagFields()
  tagsResult.textContent = ''
  render()
})

async function updateTags(operation, message, select) {
  await runUsb(async () => {
    try {
      const info = await operation()
      if (!info) {
        tagsResult.textContent = 'The Dongle-M rejected this tag change. Check for duplicates or shorten the tag list.'
        return
      }
      showAssistantTags(info, select)
      tagsResult.textContent = message
    } catch (error) {
      if (!(error instanceof RangeError)) {
        showAssistantTags(null)
        tagsResult.textContent = 'The tag change could not be confirmed. Read gateway status over USB.'
      } else {
        tagsResult.textContent = error.message
      }
    }
  })
}

shareTags.addEventListener('change', () => {
  const enabled = shareTags.checked
  void updateTags(() => session.shareAssistantTags(enabled), enabled ? 'Tags are shared in discovery.' : 'Tags are hidden from discovery.')
})

tagSave.addEventListener('click', () => {
  const index = tagSelect.value === 'new' ? assistantTags.tags.length : Number(tagSelect.value)
  if (!tagName.value.trim()) {
    tagsResult.textContent = 'Enter a tag name.'
    tagName.focus()
    return
  }
  const tag = { name: tagName.value.trim(), type: tagType.value.trim() }
  void updateTags(() => session.editAssistantTag(index, tag), 'Tag saved.', String(index))
})

tagRemove.addEventListener('click', () => {
  const index = Number(tagSelect.value)
  void updateTags(() => session.editAssistantTag(index), 'Tag removed.', 'new')
})

connect.addEventListener('click', async () => {
  await runUsb(connectUsb)
  if (document.activeElement === document.body || document.activeElement === connect) (session ? status : connect).focus()
})

status.addEventListener('click', () => runUsb(async () => {
  showConnection('Reading gateway status…')
  try {
    showGatewayStatus(await session.status())
    if (modeSupported) {
      try {
        const wasDirect = directZigbee()
        showZigbeeMode(await session.zigbeeMode())
        if (!wasDirect && directZigbee()) await findPairedButtons()
      } catch { showZigbeeMode(undefined) }
    }
    if (assistantSeconds !== undefined) {
      try { showAssistantStatus(await session.assistantStatus()) } catch {
        showAssistantStatus(null, 'Permission could not be confirmed. Read gateway status over USB.')
      }
      await refreshAssistantTags(session)
    }
  } catch {
    await closeSession()
    showConnection('Gateway status unavailable. Reconnect USB and try again.', 'error')
  }
}))

disconnect.addEventListener('click', async () => {
  await runUsb(async () => {
    if (pairingTimer) await session.permitJoin(false).catch(() => {})
    await closeSession()
    showConnection('Dongle-M disconnected')
  })
  connect.focus()
})

function changeWeb(disable) {
  const password = byId('web-password')
  const repeat = byId('web-repeat')
  const status = byId('web-result')
  const error = disable ? '' : workspacePasswordError(password.value)
  if (!disable && (error || password.value !== repeat.value)) {
    status.textContent = error || 'The passwords do not match. Repeat the new password.'
    const field = error ? password : repeat
    field.focus()
    return
  }
  const value = disable ? null : password.value
  password.value = repeat.value = ''
  runUsb(async () => {
    status.textContent = 'Saving…'
    try {
      webEnabled = await session.setWeb(value)
      status.textContent = webEnabled ? 'Password saved. Sign in as admin.' : 'Ethernet workspace disabled.'
    } catch {
      webEnabled = undefined
      showConnection('Ethernet access unconfirmed. Reconnect USB to check.', 'error')
    }
  })
}
byId('web-save').addEventListener('click', () => changeWeb(false))
byId('web-off').addEventListener('click', () => changeWeb(true))

byId('save-name').addEventListener('click', () => {
  const input = byId('gateway-name')
  const name = input.value.trim()
  const result = byId('name-result')
  if (!validGatewayName(name)) {
    result.textContent = 'Use 1 to 31 printable ASCII characters without double quotes or backslashes.'
    input.focus()
    return
  }
  runUsb(async () => {
    result.textContent = 'Saving name…'
    try {
      gatewayName = await session.rename(name)
      input.value = gatewayName
      result.textContent = 'Name saved. Scan again in Advatek Assistant.'
    } catch {
      result.textContent = 'Name unconfirmed. Reconnect to check.'
    }
  })
})

byId('save-time').addEventListener('click', () => {
  const value = siteTime.value.trim()
  if (!validSiteTime(value)) {
    siteTime.setCustomValidity('Enter a site NTP hostname or IPv4 address.')
    siteTime.reportValidity()
    return
  }
  runUsb(async () => {
    showTime('Saving the site time server…')
    try {
      await session.setSiteTime(value)
      showTime('Time server saved. Test an action to check it.')
    } catch {
      showTime('Save unconfirmed. Check the server address and USB.')
    }
  })
})
siteTime.addEventListener('input', () => siteTime.setCustomValidity(''))

exportBackup.addEventListener('click', () => runUsb(async () => {
  backupResult.textContent = 'Reading saved settings…'
  try {
    const settings = await session.readProfile()
    if (!settings) throw new Error('Saved settings are unavailable')
    const server = await session.readSiteTime()
    const tags = assistantTags === undefined ? undefined : await session.assistantTags()
    if (tags === null) throw new Error('Saved tags are unavailable')
    const backup = createSetupBackup({ profile: settings.profile,
      timeServer: validSiteTime(server) ? server : undefined, assistantTags: tags })
    const url = URL.createObjectURL(new Blob([JSON.stringify(backup, null, 2) + '\n'], { type: 'application/json' }))
    const link = element('a')
    link.href = url
    link.download = 'pixlite-dongle-m-backup.json'
    link.click()
    setTimeout(() => URL.revokeObjectURL(url), 1000)
    backupResult.textContent = 'Download requested. Check your downloads for pixlite-dongle-m-backup.json.'
  } catch {
    backupResult.textContent = 'Could not read saved settings. Check USB and try exporting again.'
  }
}))

backupFile.addEventListener('change', () => {
  backupResult.textContent = ''
  render()
})

importBackup.addEventListener('click', () => runUsb(async () => {
  const file = backupFile.files[0]
  if (!file || file.size > setupBackupMaxBytes) {
    backupResult.textContent = 'Choose a Dongle-M backup no larger than 16 KB.'
    return
  }
  let backup
  try {
    backup = JSON.parse(await file.text())
  } catch {
    backupResult.textContent = 'This file could not be read as JSON.'
    return
  }
  try {
    const draft = readSetupBackup(backup, {
      actionVersion: advancedActions ? 2 : 1,
      learnVersion: supportsLearned ? 1 : 0,
    })
    if (draft.profile) {
      importedProfile = draft.profile
      password.value = ''
      loadProfileDraft(draft.profile)
      if (pairedSnapshot) displayDevices(pairedSnapshot)
      showResult('Review the imported cue setup before saving.')
    }
    if (draft.timeServer) {
      siteTime.value = draft.timeServer
      siteTime.setCustomValidity('')
      showTime('From backup. Select Save time server to apply.')
    }
    importedTags = draft.assistantTags
    const parts = []
    if (draft.profile) parts.push('review and save the cues')
    if (draft.timeServer) parts.push('save the time server')
    if (importedTags && assistantTags) parts.push('replace the tags if needed')
    backupFile.value = ''
    backupResult.textContent = parts.length ? `Backup loaded. Next, ${parts.join(', ')}.` : 'No settings to apply on this gateway.'
  } catch (error) {
    backupResult.textContent = error.message
  }
}))

restoreTags.addEventListener('click', () => runUsb(async () => {
  backupResult.textContent = 'Replacing saved tags…'
  try {
    showAssistantTags(await session.restoreAssistantTags(importedTags))
    importedTags = undefined
    backupResult.textContent = 'Tags and sharing restored.'
  } catch {
    await refreshAssistantTags(session)
    backupResult.textContent = 'Tag restore stopped. Review the current tags before trying again.'
  }
}))

openPairing.addEventListener('click', () => runUsb(async () => {
  showPairing('Opening pairing…')
  try {
    if (await session.permitJoin(true) === null) {
      showPairing('Zigbee is starting. Wait up to a minute, then retry.')
      return
    }
    showPairing('Pairing open for 60 seconds. Pair your device, then select Finish pairing.')
  } catch {
    showPairing('Pairing unconfirmed. Select Finish pairing before retrying.')
  }
  // The dongle enforces the join timeout independently, including if the browser closes.
  pairingTimer = setTimeout(() => {
    endPairing()
    showPairing('Pairing ended. Select Find paired buttons.')
    render()
  }, 60_000)
}))

async function findPairedButtons() {
  showPairing('Reading paired buttons…')
  try {
    displayDevices(await session.devices())
    if (learnedDevices.length) rebuildLearned()
    const restored = Boolean(paired.value && paired.value === savedProfile?.button)
    if (advancedActions && !supportsLearned && !savedProfile && !manual.value.trim() && !paired.value && devices.length === 1) {
      paired.value = devices[0].ieee
    }
    if (paired.value) manual.closest('details').open = false
    showPairing(restored ? 'Saved button selected.' : paired.value ? 'Button selected. Map its actions below.' :
      supportsLearned && pairedSnapshot.length ? 'Choose a paired device to set up.' :
      devices.length ? 'Choose your button from the list.' :
      'No recognized button was found. If it just joined, wait a few seconds and select Find paired buttons again.')
  } catch {
    displayDevices([])
    pairedSnapshot = undefined
    showPairing('Could not read paired devices. Check USB and Zigbee startup.')
  }
}

finishPairing.addEventListener('click', () => runUsb(async () => {
  try {
    if (await session.permitJoin(false) !== false) throw new Error('Join closure not confirmed')
    endPairing()
    await findPairedButtons()
  } catch {
    showPairing('Pairing closure unconfirmed. Wait for the window to end, then find devices.')
  }
}))
findButtons.addEventListener('click', () => runUsb(findPairedButtons))

zigbeeMode.addEventListener('change', render)
switchZigbeeMode.addEventListener('click', () => runUsb(async () => {
  const desired = zigbeeMode.value
  zigbeeModeResult.textContent = 'Switching Zigbee mode…'
  try {
    const actual = await session.switchZigbeeMode(desired)
    showZigbeeMode(actual)
    pairedSnapshot = undefined
    if (actual.active === 'direct') await findPairedButtons()
    zigbeeModeResult.textContent = actual.active === 'direct' ? 'Direct Zigbee is active.' : 'Smart-home hub mode is active.'
  } catch (error) {
    try { showZigbeeMode(await session.zigbeeMode()) } catch { showZigbeeMode(undefined) }
    zigbeeModeResult.textContent = error.message
  }
}))

paired.addEventListener('change', () => {
  if (paired.value) manual.value = ''
  manual.setCustomValidity('')
  showPairing(isIkea() ? 'Use Learn button under Assign cues to check On and Off.' : '')
  showLearn('')
  render()
})
manual.addEventListener('input', () => {
  if (manual.value) paired.value = ''
  showLearn('')
  render()
})
function linkIkea(button, message = showPairing, bindLevel = false) {
  return runUsb(async () => {
    if (button?.model !== ikeaModel || !await ikeaFirmware(message)) return
    message('Linking the On and Off buttons…')
    try {
      const reply = await session.bindOnOff(button.short)
      if (reply.status !== 0) throw new Error('Binding rejected')
    } catch {
      message('The remote did not confirm the link. Tap On to wake it and try again.')
      return
    }
    if (bindLevel) {
      try {
        const reply = await session.bindLevel(button.short)
        if (reply.status !== 0) throw new Error('Binding rejected')
      } catch {
        message('On and Off linked. The remote did not confirm the link for holds and releases.')
        return
      }
    }
    message(bindLevel ? 'Rockers linked. Try Learn again.' : 'On and Off linked. Try Learn again.')
  })
}
bindIkea.addEventListener('click', () => linkIkea(selectedButton()))

async function ikeaFirmware(message = showPairing) {
  try {
    await session.capabilities()
    return true
  } catch {
    message('The dongle did not confirm E1743 support. Check USB and the installed bench firmware before continuing.')
    return false
  }
}

async function detectButtonPress(usb, button, attempt, message) {
  if (await usb.startLearn(button.ieee, attempt.event) !== 'armed') return 'rejected'
  if (attempt.cancelled) return 'cancelled'
  message(attempt.event ? 'Use the device now. For example, press a button or hold a rocker.' :
    button.model === ikeaModel ? 'Press On or Off on the IKEA remote now.' : 'Press the SONOFF button now.')
  const deadline = performance.now() + 16_000
  while (!attempt.cancelled && performance.now() < deadline) {
    const reply = await usb.learnProgress()
    if (reply !== 'waiting') return reply
    await new Promise(resolve => setTimeout(resolve, 300))
  }
  return 'expired'
}

async function runLearning(button, event, message, cancel) {
  const usb = session
  if (!usb || !button || busy || pairingTimer) return
  const attempt = { cancelled: false, event }
  learning = attempt
  let input
  await runUsb(async () => {
    message('Starting Learn…')
    cancel.focus()
    try {
      input = await detectButtonPress(usb, button, attempt, message)
    } catch {
      input = 'unconfirmed'
    } finally {
      // A missing start reply can still leave the dongle listening. It also has its own timeout.
      const armedOrUnknown = session === usb && !usbLost && input !== 'rejected'
      const stopped = armedOrUnknown && await usb.cancelLearn().then(() => true, () => false)
      learning = undefined
      if (!stopped && input !== 'rejected') {
        input = 'unconfirmed'
      } else if (attempt.cancelled) {
        input = 'cancelled'
      }
    }
  })
  return session === usb ? input : undefined
}

learnButton.addEventListener('click', async () => {
  const button = selectedButton()
  const input = await runLearning(button, false, showLearn, cancelLearn)
  if (!input) return
  if (gestures.includes(input) && (button.model !== ikeaModel || input !== 'long')) {
    const label = (button.model === ikeaModel ? ikeaLabels : labels)[input]
    showLearn(`${label} detected. Choose its action below, then save to the Dongle-M.`)
    byId(`${input}-kind`).focus()
  } else {
    const message = input === 'cancelled' ? 'Learning cancelled.' :
      input === 'expired' ? 'No press detected. Check the selected remote and link the IKEA On and Off buttons if needed.' :
      'Learn could not be confirmed. Check the USB connection and bench firmware. Cue assignment is available below.'
    showLearn(message)
    learnButton.focus()
  }
})

async function learnState(device) {
  const button = pairedSnapshot?.find(item => item.ieee === device.id)
  const message = value => { byId('event-result').textContent = value }
  const input = await runLearning(button, true, message, byId('cancel-event'))
  if (!input) return
  if (typeof input === 'number') {
    let state = device.inputs.find(item => item.e === input)
    if (!state) {
      state = { e: input, n: learnedEventLabel(input) }
      if (device.inputs.some(item => item.n === state.n)) {
        state.n += ` ${device.inputs.length + 1}`
      }
      device.inputs.push(state)
      rebuildLearned()
      render()
      message(`${state.n} learned. Name the state, choose an action and save.`)
    } else message(`${state.n} is already learned. Review its action below.`)
    byId(`${inputKey(device, state)}-kind`).focus()
    return
  }
  const hint = button.model === ikeaModel ? ' If needed, open IKEA rocker troubleshooting.' : ''
  message(input === 'cancelled' ? 'Learning cancelled.' : input === 'expired' ?
    `No supported event was detected. Wake the device and try again.${hint}` : 'Could not confirm Learn. Check USB and try again.')
  byId(`learn-${device.id}`)?.focus()
}

for (const [button, message] of [[cancelLearn, showLearn], [byId('cancel-event'), value => { byId('event-result').textContent = value }]]) {
  button.addEventListener('click', () => {
    if (!learning) return
    learning.cancelled = true
    button.disabled = true
    message('Stopping Learn…')
  })
}

byId('scan-controllers').addEventListener('click', () => runUsb(scanControllers))
controllerList.addEventListener('change', () => {
  const row = controllerList.value && controllers[Number(controllerList.value)]
  if (row) applyController(row)
  else {
    targetAddress.value = targetMac.value = ''
    resetTargetMedia(true)
    byId('manual-controller').open = true
  }
  render()
})
for (const field of [targetAddress, targetMac]) field.addEventListener('input', () => {
  controllerList.value = ''
  password.value = ''
  resetTargetMedia(field === targetMac)
  render()
})
password.addEventListener('input', render)
loadMedia.addEventListener('click', () => runUsb(async () => {
  const ip = targetAddress.value.trim()
  const mac = targetMacValue()
  showMedia('Loading scenes and playlists…')
  try {
    const names = await session.loadMedia(ip, mac, password.value ? await operatorToken(password.value) : undefined)
    if (targetAddress.value.trim() !== ip || targetMacValue() !== mac) return
    displayMedia(names)
    showMedia(names.length ? `${names.length} ${names.length === 1 ? 'scene or playlist' : 'scenes and playlists'} available under Assign cues.` :
      'This PixLite has no visible scenes or playlists. You can enter a filename manually.')
  } catch (error) { showMedia(error.message) }
}))

readOutput.addEventListener('click', () => runUsb(async () => {
  const ip = targetAddress.value.trim()
  const mac = targetMacValue()
  const selected = () => ip === targetAddress.value.trim() && mac === targetMacValue()
  const message = byId('output-result')
  const levels = byId('output-levels')
  levels.hidden = true
  message.textContent = 'Reading output…'
  try {
    const output = await session.readOutput(ip, mac, password.value ? await operatorToken(password.value) : undefined)
    if (!selected()) return
    const modes = { live: 'Live', playback: 'Playback', record: 'Recording', testData: 'Test mode' }
    const operations = { Blank: 'Blank', Freeze: 'Freeze', Color: 'Colour', File: 'File playback' }
    const details = [modes[output.mode], output.file || operations[output.operation]]
    if (output.playlistItem && output.playlistItem !== output.file) details.push(output.playlistItem)
    if (output.paused) details.push('Paused')
    if (output.error !== undefined) details.push(`Playback error ${output.error}`)
    message.textContent = details.filter(Boolean).join(' · ')
    if (output.live !== undefined) {
      byId('output-live').textContent = `${Math.round(output.live * 100 / 255)}%`
      byId('output-programmed').textContent = `${Math.round(output.programmed * 100 / 255)}%`
      byId('output-priority').textContent = output.override ? 'Programmed' : 'Live'
      levels.hidden = false
    }
  } catch (error) {
    if (selected()) message.textContent = error.message
  }
}))

function readCue(slot) {
  const value = id => byId(id).value
  const millis = id => Math.round(byId(id).valueAsNumber * 1000)
  const kind = value(`${slot}-kind`)
  if (!kind || (!advancedActions && kind === 'intensity')) return
  const action = {
    kind,
    file: value(`${slot}-${media.length ? 'media' : 'file'}`), loop: byId(`${slot}-loop`).checked,
  }
  if (advancedActions) {
    if (kind !== 'intensity') action.fadeMs = millis(`${slot}-fade`)
    const adjustment = value(`${slot}-intensity`)
    if (adjustment === 'release') action.intensity = { kind: adjustment }
    if (adjustment === 'set') {
      action.intensity = {
        kind: adjustment,
        percent: byId(`${slot}-percent`).valueAsNumber,
        fadeMs: millis(`${slot}-intensity-fade`),
      }
    }
  }
  return action
}

function readValues() {
  const value = id => byId(id).value
  const values = { target: value('target'), mac: value('mac'), button: paired.value || value('button') }
  if (advancedActions) values.actionVersion = 2
  for (const gesture of actionSlots) {
    if (!cueFields.get(gesture).fieldset.disabled) values[gesture] = readCue(gesture)
  }
  if (supportsLearned) {
    values.learnVersion = 1
    values.devices = learnedDevices.map(({ id, n }) => ({ id, n: n.trim() }))
    values.inputs = learnedDevices.flatMap((device, d) =>
      device.inputs.map(({ e, n }) => ({ d, e, n: n.trim(), a: readCue(inputKey(device, { e })) })))
  }
  if (byId('osc').checked) values.osc = { sender: value('osc-sender'), port: value('osc-port') }
  return values
}

form.addEventListener('input', event => {
  event.target.setCustomValidity('')
  if (!busy) showResult('')
})

form.addEventListener('submit', event => {
  event.preventDefault()
  if (!session || busy || pairingTimer || !directZigbee()) return
  const { profile, errors } = validateProfile(readValues())
  const ikea = isIkea()
  if (errors.learned) {
    showResult(errors.learned)
    return
  }
  if (errors.button) {
    manual.closest('details').open = true
    byId('legacy-input').open = true
  }
  if (errors.target || errors.mac) byId('manual-controller').open = true
  for (const [id, message] of Object.entries(errors)) byId(media.length ? id.replace(/-file$/, '-media') : id).setCustomValidity(message)
  if (!form.reportValidity()) return
  if (importedProfile) {
    const senders = [profile.button, ...(profile.devices ?? []).map(device => device.id)].filter(Boolean)
    if (senders.some(id => !pairedSnapshot?.some(peer => peer.ieee === id && !peer.interviewPending))) {
      showResult('Pair the backup’s Zigbee devices and refresh the paired list before saving.')
      return
    }
    if (!ikea && rockerDoubles.some(gesture => profile[gesture])) {
      showResult('Select the paired IKEA rocker before saving the imported double taps.')
      return
    }
  }

  // Check size before deriving a replacement token or touching USB.
  const passwordValue = password.value
  try {
    profilePayload(profile, passwordValue ? 'A'.repeat(43) : undefined)
  } catch (error) {
    showResult(error.message)
    return
  }
  runUsb(async () => {
    if (ikea && !await ikeaFirmware()) {
      showResult('The installed gateway firmware did not confirm E1743 support. The profile was not sent.')
      return
    }
    showResult('Saving profile over USB…')
    try {
      const reply = await session.save(profilePayload(profile, passwordValue ? await operatorToken(passwordValue) : undefined))
      if (reply === 'rejected') {
        showResult('The gateway rejected the profile. Check the fields and try again.')
        return
      }
      password.value = ''
      if (savedProfile !== undefined) savedProfile = profile
      importedProfile = undefined
      showConnection('Gateway status: Configured')
      showResult(profile.devices?.length ? 'Setup saved. Check the saved actions above, then try each learned state.' : profile.button
        ? 'Profile saved. Press the paired button to verify each assigned cue.'
        : 'Profile saved. Send an OSC message to verify an assigned cue.')
    } catch {
      // USB has no request IDs. Do not resend a write after an ambiguous outcome.
      await closeSession()
      showConnection('USB disconnected')
      showResult('Save could not be confirmed. Reconnect and verify the profile before saving again.')
    }
  })
})

clearProfile.addEventListener('click', () => runUsb(async () => {
  if (!directZigbee()) return
  showResult('Removing the saved cue setup…')
  try {
    if (await session.clearProfile() !== 'cleared') {
      showResult('The gateway could not remove the saved setup.')
      return
    }
    loadSavedProfile(null)
    byId('saved-profile-actions').open = false
    password.value = ''
    showGatewayStatus('Unconfigured')
    showResult('Saved cues and Operator credential removed. Paired buttons and site settings are kept.')
  } catch {
    await closeSession()
    showConnection('USB disconnected')
    showResult('Removal could not be confirmed. Reconnect to check the saved setup.')
  }
}))

window.addEventListener('pagehide', () => {
  void closeSession()
  showConnection('Dongle-M disconnected')
  render()
})

if (!browserUsb) {
  byId('usb-help').textContent = 'USB setup requires desktop Chrome or Edge over HTTPS or localhost. For terminal setup, use the Dongle-M bench guide.'
}
render()
