import { configurationSettings, createConfigurationBackup } from './backup-format.mjs'
import { validOscPort, validIpv4 as ipv4 } from './osc-settings.mjs'

const textEncoder = new TextEncoder()
const textDecoder = new TextDecoder()
const statusReplies = new Set([
  'Unconfigured', 'Configured', 'Queued', 'Check individual PixLite results', 'Waiting for site time', 'Wired HTTPS unavailable',
  'Identity, media or action rejected', 'Cue expired', 'Busy', 'Outcome unknown',
  'Accepted, confirmation unavailable', 'PixLite status confirmed',
  'Playback accepted, intensity unconfirmed',
])

export const gestures = ['single', 'double', 'long']
export const rockerDoubles = ['onTwice', 'offTwice']
export const actionSlots = ['single', 'double', ...rockerDoubles, 'long']
export const ikeaModel = 'TRADFRI on/off switch'
export const learnedLimits = { devices: 4, inputs: 8 }
export const setupBackupMaxBytes = 16 * 1024
const tagLimit = 10
const backupBoard = 'sonoff-dongle-m-mg24'

function validTag(name, type = '') {
  const validField = (value, bytes) => typeof value === 'string' && value === value.trim() &&
    !/[\x00-\x1f\x7f]/.test(value) && textEncoder.encode(value).length <= bytes
  return Boolean(name) && validField(name, 31) && validField(type, 15) && !/^(system|no type)$/i.test(type)
}

function hexAddress(value, bytes) {
  const input = value.replace(/^0x/i, '')
  if (input.length === bytes * 2 && /^[a-f0-9]+$/i.test(input)) return input.toUpperCase()
  const groups = input.split(input.includes(':') ? ':' : '-')
  if (groups.length === bytes && groups.every(group => /^[a-f0-9]{2}$/i.test(group))) return groups.join('').toUpperCase()
  return ''
}

export function validSiteTime(value) {
  // Exclude Tasmota's numeric shortcuts and allow only an IPv4 address or DNS name.
  return ipv4(value) || (value.length <= 253 && /[a-z]/i.test(value) && value.split('.').every(label =>
    /^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/i.test(label)))
}

function commissioningReply(line) {
  const response = /^(?:\d{2}:\d{2}:\d{2}(?:\.\d{3})?(?:-\d+(?:\/\d+)?)? )?RSL: RESULT = (\{.+\})$/.exec(line)
  if (!response) return null
  let value
  try { value = JSON.parse(response[1]) } catch { return null }
  if (typeof value.NtpServer1 === 'string') return { command: 'Ntp', value: value.NtpServer1 }
  if ([20, 21].includes(value.ZbState?.Status)) return { command: 'Join', value: value.ZbState.Status === 21 }
  if (value.ZbPermitJoin === 'Zigbee not started') return { command: 'Join', value: null }
  if (Array.isArray(value.ZbStatus1)) {
    const addresses = value.ZbStatus1.map(device => hexShort(device?.Device)).filter(Boolean)
    return { command: 'DeviceList', value: [...new Set(addresses)] }
  }
  if (value.ZbStatus === 'Unknown device') return { command: 'DeviceDetails', value: [] }
  if (Array.isArray(value.ZbStatus2)) {
    const devices = []
    for (const device of value.ZbStatus2) {
      const short = hexShort(device?.Device)
      if (!short || typeof device.IEEEAddr !== 'string' || !/^0x[\da-f]{16}$/i.test(device.IEEEAddr)) continue
      const ieee = hexAddress(device.IEEEAddr, 8)
      if (/^0+$/.test(ieee)) continue
      const model = typeof device.ModelId === 'string' ? device.ModelId.slice(0, 70) : ''
      const peer = { ieee, short, model }
      // An address announcement can arrive before the device reports any endpoints.
      if (!model && Array.isArray(device.Endpoints) && device.Endpoints.length === 0) peer.interviewPending = true
      devices.push(peer)
    }
    return { command: 'DeviceDetails', value: devices }
  }
  if (typeof value.ZbBind?.Device === 'string' && Number.isInteger(value.ZbBind.Status)) {
    return { command: 'Bind', value: { device: value.ZbBind.Device, status: value.ZbBind.Status } }
  }
  return null
}

function hexShort(value) {
  return typeof value === 'string' && /^0x[\da-f]{4}$/i.test(value) && value.slice(2) !== '0000'
    ? `0x${value.slice(2).toUpperCase()}` : ''
}

function mediaFilename(file) {
  return typeof file === 'string' && /^.+\.(scn|pl)$/.test(file) &&
    !/[\x00-\x1f\x7f"/\\:*?<>|]/.test(file) && textEncoder.encode(file).length <= 63
}

export function readAction(cue, advanced, issue) {
  const { kind, file, loop, fadeMs, intensity } = cue ?? {}
  const action = { kind }
  if (kind === 'file') {
    if (!mediaFilename(file) || typeof loop !== 'boolean') issue('file', 'Choose a scene or playlist, or enter its exact filename.')
    Object.assign(action, { file, loop })
  } else if (kind !== 'blank' && kind !== 'live' && !(advanced && kind === 'intensity')) {
    issue('kind', 'Choose a supported action.')
  }
  if (fadeMs !== undefined) {
    if (!advanced || kind === 'intensity' || !Number.isInteger(fadeMs) || fadeMs < 0 || fadeMs > 60000) {
      issue('fade', 'Enter a fade from 0 to 60 seconds.')
    } else if (fadeMs) action.fadeMs = fadeMs
  }
  if (intensity !== undefined || kind === 'intensity') {
    if (advanced && intensity?.kind === 'release' && intensity.percent === undefined && intensity.fadeMs === undefined) {
      action.intensity = { kind: 'release' }
    } else if (advanced && intensity?.kind === 'set') {
      const { percent, fadeMs: duration = 0 } = intensity
      if (!Number.isInteger(percent) || percent < 0 || percent > 100) issue('percent', 'Enter a whole percentage from 0 to 100.')
      if (!Number.isInteger(duration) || duration < 0 || duration > 60000) issue('intensity-fade', 'Enter a fade from 0 to 60 seconds.')
      action.intensity = { kind: 'set', percent, ...(duration ? { fadeMs: duration } : {}) }
    } else issue('intensity', 'Choose a pixel intensity action.')
  }
  return action
}

export function learnedEventLabel(event) {
  if (!Number.isInteger(event) || event < 1 || event > 0xffffffff) return ''
  const endpoint = event >>> 24
  const cluster = (event >>> 16) & 255
  const command = (event >>> 8) & 255
  const mode = event & 255
  if (!endpoint || endpoint > 240) return ''
  if (cluster === 6 && mode === 0) return ['Off', 'On', 'Toggle'][command] ?? ''
  if (cluster === 8 && (command === 1 || command === 5)) return ['Hold up', 'Hold down'][mode] ?? ''
  if (cluster === 8 && (command === 3 || command === 7) && !mode) return 'Release'
  return ''
}

function readLearned(source, profile, issue) {
  if (source.devices === undefined && source.inputs === undefined) return
  if (!Array.isArray(source.devices) || !Array.isArray(source.inputs) ||
      source.devices.length > learnedLimits.devices || source.inputs.length > learnedLimits.inputs) {
    issue('Check the number of devices and learned states.')
    return
  }
  const validName = name => typeof name === 'string' && name.trim() === name &&
    name.length > 0 && !/[\x00-\x1f\x7f]/.test(name) && textEncoder.encode(name).length <= 24
  const peers = new Set()
  for (const device of source.devices) {
    if (!/^[0-9A-F]{16}$/.test(device?.id ?? '') || /^0+$/.test(device.id) || !validName(device.n) ||
        profile.button === device.id || peers.has(device.id)) {
      issue('Name each device using up to 24 UTF-8 bytes. A device can use Learn or the original button assignments.')
      return
    }
    peers.add(device.id)
  }
  const events = new Set()
  const inputs = []
  for (const input of source.inputs) {
    const key = `${input?.d}:${input?.e}`
    if (!Number.isInteger(input?.d) || input.d < 0 || input.d >= peers.size ||
        !learnedEventLabel(input.e) || !validName(input.n) || events.has(key)) {
      issue('Give each learned state a name of up to 24 UTF-8 bytes. Learn each state once per device.')
      return
    }
    const { d, e, n, a } = input
    inputs.push({ d, e, n, ...(a ? { a: readAction(a, true, (_field, message) => issue(message)) } : {}) })
    events.add(key)
  }
  if (peers.size) {
    profile.devices = source.devices.map(({ id, n }) => ({ id, n }))
    profile.inputs = inputs
  }
}

export function validateProfile(values) {
  const profile = { target: values.target.trim(), mac: hexAddress(values.mac.trim(), 6) }
  const button = values.button.trim()
  const errors = {}
  if (!ipv4(profile.target)) errors.target = 'Enter the PixLite IPv4 address, such as 192.0.2.42.'
  if (!profile.mac) errors.mac = 'Enter the 12 hex digits of the PixLite MAC address.'
  if (button || (!values.osc && !values.devices?.length)) {
    profile.button = hexAddress(button, 8)
    if (!profile.button || /^0+$/.test(profile.button)) errors.button = 'Enter a paired button’s 16-digit IEEE address or enable OSC input.'
  }
  const advanced = values.actionVersion === 2
  if (advanced) profile.actionVersion = 2
  if (advanced && values.learnVersion === 1) {
    profile.learnVersion = 1
    readLearned(values, profile, message => { errors.learned = message })
    if (!button && !values.osc && !profile.devices && !errors.learned) {
      errors.learned = 'Set up a paired Zigbee device or enable OSC input.'
    }
  }
  for (const gesture of actionSlots) {
    const cue = values[gesture]
    if (!cue || cue.kind === '') continue
    if (rockerDoubles.includes(gesture) && (!advanced || !profile.button)) {
      errors[`${gesture}-kind`] = 'A double tap needs a paired IKEA button and compatible firmware.'
      continue
    }
    profile[gesture] = readAction(cue, advanced, (field, message) => { errors[`${gesture}-${field}`] = message })
  }
  if (values.osc) {
    const sender = values.osc.sender.trim()
    const port = Number(values.osc.port)
    if (!ipv4(sender)) errors['osc-sender'] = 'Enter the IPv4 address of the allowed OSC sender.'
    if (!/^[0-9]+$/.test(values.osc.port) || !validOscPort(port, 1024)) errors['osc-port'] = 'Enter a UDP port from 1024 to 65535.'
    profile.osc = { sender, port }
  }
  return { profile, errors }
}

function storedProfile(value, advanced, learnVersion) {
  if (value === null) return null
  if (typeof value?.target !== 'string' || !ipv4(value.target) || typeof value.mac !== 'string' || !/^[\da-f]{12}$/i.test(value.mac)) return
  const result = { target: value.target, mac: value.mac.toUpperCase() }
  if (value.button !== undefined) {
    if (typeof value.button !== 'string' || !/^[\da-f]{16}$/i.test(value.button) || /^0+$/.test(value.button)) return
    result.button = value.button.toUpperCase()
  }
  if (value.osc !== undefined) {
    const { sender, port } = value.osc ?? {}
    if (typeof sender !== 'string' || !ipv4(sender) || !validOscPort(port, 1024)) return
    result.osc = { sender, port }
  }
  if (learnVersion) {
    let invalid = false
    readLearned(value, result, () => { invalid = true })
    if (invalid) return
  }
  if (!result.button && !result.osc && !result.devices) return
  for (const gesture of actionSlots) {
    const cue = value[gesture]
    if (cue === undefined) continue
    if (rockerDoubles.includes(gesture) && (!advanced || !result.button)) return
    let invalid = false
    result[gesture] = readAction(cue, advanced, () => { invalid = true })
    if (invalid) return
  }
  return result
}

function storedTags(value) {
  if (typeof value?.shared !== 'boolean' || !Array.isArray(value.tags) || value.tags.length > tagLimit) return
  const tags = []
  const names = new Set()
  for (const tag of value.tags) {
    if (!validTag(tag?.name, tag?.type)) return
    const { name, type = '' } = tag
    const key = JSON.stringify([name, type])
    if (names.has(key)) return
    names.add(key)
    tags.push(type ? { name, type } : { name })
  }
  // The firmware reserves one byte for the terminator in its tag list.
  if (textEncoder.encode(JSON.stringify(tags)).length >= 810) return
  return { shared: value.shared, tags }
}

function backupActions(source) {
  return Object.fromEntries(actionSlots.filter(slot => source?.[slot] !== undefined).map(slot => [slot, source[slot]]))
}

function backupEvent(event) {
  return { endpoint: event >>> 24, cluster: (event >>> 16) & 255, command: (event >>> 8) & 255, mode: event & 255 }
}

function readBackupEvent(event) {
  const bytes = [event?.endpoint, event?.cluster, event?.command, event?.mode]
  if (!bytes.every(byte => Number.isInteger(byte) && byte >= 0 && byte <= 255)) return 0
  // The serial profile packs the same four fields into one unsigned integer.
  return ((bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3]) >>> 0
}

function backupCues(profile) {
  const zigbee = {}
  if (profile.button) zigbee.originalButtonAddress = profile.button
  if (profile.devices) {
    zigbee.devices = profile.devices.map(({ id, n }, index) => ({
      ieeeAddress: id, name: n,
      states: profile.inputs.filter(input => input.d === index).map(({ e, n: name, a }) => ({
        name, event: backupEvent(e), ...(a && { action: a }),
      })),
    }))
  }
  const actions = backupActions(profile)
  return {
    pixlite: { ipv4: profile.target, mac: profile.mac },
    ...(Object.keys(zigbee).length && { zigbee }),
    ...(profile.osc && { osc: profile.osc }),
    ...(Object.keys(actions).length && { actions }),
  }
}

function readBackupCues(cues, advanced, learned) {
  if (cues === undefined) return null
  if (!cues || typeof cues !== 'object' || Array.isArray(cues)) return
  const { pixlite, zigbee, osc, actions } = cues
  const profile = { target: pixlite?.ipv4, mac: pixlite?.mac, button: zigbee?.originalButtonAddress, osc, ...backupActions(actions) }
  if (zigbee?.devices !== undefined) {
    if (!learned || !Array.isArray(zigbee.devices) || zigbee.devices.length > learnedLimits.devices) return
    profile.devices = []
    profile.inputs = []
    for (const [d, device] of zigbee.devices.entries()) {
      if (!Array.isArray(device?.states) || profile.inputs.length + device.states.length > learnedLimits.inputs) return
      profile.devices.push({ id: device.ieeeAddress, n: device.name })
      for (const state of device.states) {
        profile.inputs.push({ d, e: readBackupEvent(state?.event), n: state?.name, a: state?.action })
      }
    }
  }
  return storedProfile(profile, advanced, learned)
}

export function readSetupBackup(backup, capabilities = { actionVersion: 2, learnVersion: 1 }) {
  const { settings } = configurationSettings(backup, [backupBoard])
  const advanced = capabilities.actionVersion === 2
  const learned = advanced && capabilities.learnVersion === 1
  const profile = readBackupCues(settings.cues, advanced, learned)
  if (profile === undefined) throw new Error('The backup contains cue settings this gateway firmware cannot use.')
  const timeServer = settings.siteTimeServer
  if (timeServer !== undefined && (typeof timeServer !== 'string' || !validSiteTime(timeServer))) {
    throw new Error('The backup contains an invalid site time server.')
  }
  const assistantTags = settings.assistantTags === undefined ? undefined : storedTags(settings.assistantTags)
  if (settings.assistantTags !== undefined && !assistantTags) throw new Error('The backup contains invalid Assistant tags.')
  return { profile, ...(timeServer !== undefined && { timeServer }), ...(assistantTags && { assistantTags }) }
}

export function createSetupBackup(settings) {
  // Rebuild from the settings this format supports. USB replies and import files
  // may contain other fields, which must never reach the downloaded file.
  const profile = storedProfile(settings.profile, true, true)
  if (profile === undefined) throw new Error('Saved cue settings are invalid.')
  const { timeServer, assistantTags } = settings
  const backup = createConfigurationBackup(backupBoard, {
    ...(profile && { cues: backupCues(profile) }),
    ...(timeServer !== undefined && { siteTimeServer: timeServer }),
    ...(assistantTags !== undefined && { assistantTags: storedTags(assistantTags) ?? null }),
  })
  readSetupBackup(backup)
  return backup
}

export function profilePayload(profile, token) {
  // Tasmota reads printable ASCII. Escape UTF-16 code units so cJSON recovers UTF-8 names.
  const payload = JSON.stringify({ ...profile, token }).replace(/[\u007f-\uffff]/g, unit =>
    `\\u${unit.charCodeAt(0).toString(16).padStart(4, '0')}`)
  const limit = profile.learnVersion === 1 ? 1472 : profile.actionVersion === 2 ? 760 : 480
  if (payload.length > limit) {
    throw new RangeError('The USB profile is too long. Use shorter filenames or fewer assignments.')
  }
  return payload
}

export async function operatorToken(password) {
  const passwordBytes = textEncoder.encode(password)
  let digest
  try {
    digest = new Uint8Array(await crypto.subtle.digest('SHA-256', passwordBytes))
    return btoa(String.fromCharCode(...digest)).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '')
  } finally {
    passwordBytes.fill(0)
    digest?.fill(0)
  }
}

// Extra controllers are provisioned over USB and identified by MAC.
export function validPeer(p) {
  return typeof p?.mac === 'string' && /^[0-9A-F]{12}$/.test(p.mac) && !/^0+$/.test(p.mac) &&
    typeof p.ip === 'string' && ipv4(p.ip) && typeof p.name === 'string' && p.name.trim() === p.name &&
    !!p.name && textEncoder.encode(p.name).length <= 24 && !/[\x00-\x1f\x7f{}\[\]]/.test(p.name)
}

// The ESP32 receives only the Digest verifier. Apply the same password
// policy before either the setup form or another USB client submits it.
export function workspacePasswordError(value) {
  if (typeof value !== 'string' || value.length < 15) return 'Use at least 15 characters. Try several unrelated words.'
  if (value.length > 96) return 'Use at most 96 characters. Nothing was saved.'
  if (/[^\x20-\x7e]/.test(value)) return 'Use English letters, numbers, spaces or standard ASCII punctuation.'
  if (!value.trim()) return 'Use more than just spaces.'
  return ''
}

export function validGatewayName(name) {
  return typeof name === 'string' && name.length > 0 && name.length <= 31 &&
    name === name.trim() && !/[^\x20-\x7e]|["\\]/.test(name)
}

const zigbeeModes = ['direct', 'hub']

export function gatewayReply(line) {
  // Tasmota may prefix its time and optional heap counts. Exact replies ignore echoes and other logs.
  const response = /^(?:\d{2}:\d{2}:\d{2}(?:\.\d{3})?(?:-\d+(?:\/\d+)?)? )?PixLite(Status|Peers|PeerResult|NameResult|WebResult|Config|Capabilities|LearnStart|LearnCancel|Learn|BrowseCapabilities|BrowseStart|Browse|Assistant|AssistantTags|Profile|ProfileClear|ZigbeeMode|ZigbeeModeSet) (.+)$/.exec(line)
  if (!response) return commissioningReply(line)
  const [, command, value] = response
  if (command === 'Status' && statusReplies.has(value)) return { command, value }
  if ((command === 'Config' || command === 'WebResult' || command === 'NameResult') && (value === 'saved' || value === 'rejected')) return { command, value }
  if (command === 'ProfileClear' && (value === 'cleared' || value === 'rejected')) return { command, value }
  if (command === 'PeerResult' && ['saved','rejected'].includes(value)) return {command,value}
  if (command === 'Peers') {
    try {
      const {peers} = JSON.parse(value)
      if (Array.isArray(peers) && peers.length <= 15 && peers.every(p => validPeer(p)) &&
          new Set(peers.map(p => p.mac.toUpperCase())).size === peers.length &&
          new Set(peers.map(p => p.ip)).size === peers.length)
        return {command, value:peers.map(({name,ip,mac}) => ({name,ip,mac}))}
    } catch { /* Ignore malformed serial replies. */ }
    return null
  }
  if (command === 'Profile') {
    if (value === 'unavailable') return { command, value: null }
    try {
      const settings = JSON.parse(value)
      const advanced = settings?.actionVersion === 2
      const learnVersion = advanced && settings?.learnVersion === 1
      const profile = storedProfile(settings?.profile, advanced, learnVersion)
      if (profile !== undefined && typeof settings?.siteTimeReady === 'boolean') {
        return { command, value: { profile, siteTimeReady: settings.siteTimeReady, ...(advanced ? { actionVersion: 2 } : {}),
          ...(learnVersion ? { learnVersion: 1 } : {}), ...(settings.outputVersion === 1 ? { outputVersion: 1 } : {}),
          ...(settings.zigbeeModeVersion === 1 ? { zigbeeModeVersion: 1 } : {}),
          ...([3,15].includes(settings.peerLimit) ? {peerLimit:settings.peerLimit} : {}),
          ...(typeof settings.webAddress === 'string' && ipv4(settings.webAddress) ? { webAddress: settings.webAddress } : {}),
          ...(Number.isInteger(settings.webCues) && settings.webCues >= 0 && settings.webCues <= 32 ? { webCues: settings.webCues } : {}),
          ...(typeof settings.webEnabled === 'boolean' ? { webEnabled: settings.webEnabled } : {}),
          ...(validGatewayName(settings.gatewayName) ? { gatewayName: settings.gatewayName } : {}),
          ...(settings.oscVersion === 1 ? { oscVersion: 1 } : {}) } }
      }
    } catch { return null }
  }
  if (command === 'ZigbeeModeSet' && ['accepted', 'rejected'].includes(value)) return { command, value }
  if (command === 'ZigbeeMode') {
    try {
      const { active, available, state } = JSON.parse(value)
      if (!Array.isArray(available) || available.length > zigbeeModes.length ||
          new Set(available).size !== available.length || available.some(mode => !zigbeeModes.includes(mode)) ||
          !['ready', 'starting', 'switching', 'recovery'].includes(state) ||
          (state === 'ready' ? !available.includes(active) : active !== null)) return null
      return { command, value: { active, available, state } }
    } catch { return null }
  }
  if (command === 'Capabilities' && value === 'E1743') return { command, value }
  if (command === 'LearnStart' && (value === 'armed' || value === 'rejected')) return { command, value }
  if (command === 'LearnCancel' && value === 'cancelled') return { command, value }
  if (command === 'Learn' && (gestures.includes(value) || ['waiting', 'idle', 'expired'].includes(value))) return { command, value }
  if (command === 'Learn' && /^event:[0-9]{1,10}$/.test(value) && learnedEventLabel(Number(value.slice(6)))) {
    return { command, value: Number(value.slice(6)) }
  }
  if (command === 'BrowseCapabilities' && value === '1') return { command, value }
  if (command === 'Assistant') {
    if (value === 'ethernet') return { command, value: null }
    if (/^(0|[1-9][0-9]{0,2})$/.test(value) && Number(value) <= 300) return { command, value: Number(value) }
  }
  if (command === 'AssistantTags') {
    if (value === 'rejected') return { command, value: null }
    try {
      const result = storedTags(JSON.parse(value))
      if (result) return { command, value: result }
    } catch { return null }
  }
  if (command === 'BrowseStart' && ['queued', 'busy'].includes(value)) return { command, value }
  if (command === 'Browse') {
    try {
      const item = JSON.parse(value)
      if (Number.isInteger(item?.index) && item.index >= 0 && item.index <= 1024 &&
          ['pending', 'item', 'complete', 'time', 'failed'].includes(item.state)) return { command, value: item }
    } catch { /* Ignore unrelated or interrupted log lines. */ }
  }
  return null
}

class UsbReplyTimeout extends Error {}

export class GatewayUsb {
  #port
  #reader
  #readTask
  #pending
  #closing

  constructor(port, onLost, responseTimeout = 4000) {
    this.#port = port
    this.onLost = onLost
    this.responseTimeout = responseTimeout
  }

  async open() {
    await this.#port.open({ baudRate: 115200 })
    await this.#port.setSignals({ dataTerminalReady: false, requestToSend: false })
    this.#reader = this.#port.readable.getReader()
    this.#readTask = this.#readReplies()
  }

  async #readReplies() {
    // Bound the receive buffer and drop the remainder of an overlong log line.
    const line = new Uint8Array(2048)
    let size = 0
    try {
      for (;;) {
        const { value, done } = await this.#reader.read()
        if (done) break
        for (const byte of value) {
          if (byte !== 10) {
            if (size < line.length) line[size++] = byte
            continue
          }
          if (size < line.length) {
            const end = line[size - 1] === 13 ? size - 1 : size
            const reply = gatewayReply(textDecoder.decode(line.subarray(0, end)))
            if (reply && reply.command === this.#pending?.command && this.#pending.matches(reply.value)) {
              this.#pending.resolve(reply.value)
            }
          }
          size = 0
        }
      }
    } catch {
      // Removal of the cable can reject a read. Treat both stream endings alike.
    } finally {
      this.#reader.releaseLock()
      this.#reader = undefined
      if (!this.#closing) {
        this.#pending?.reject(new Error('The USB connection was lost.'))
        this.onLost()
      }
    }
  }

  status() { return this.#exchange('Status', 'PixLiteStatus\n') }

  async waitForStatus() {
    // Opening a USB-to-UART bridge can reset the ESP32. Retry only this read-only probe.
    for (let attempt = 1; ; attempt++) {
      try { return await this.status() } catch (error) {
        if (!(error instanceof UsbReplyTimeout) || attempt === 3) throw error
      }
    }
  }

  save(payload) { return this.#exchange('Config', `PixLiteConfig ${payload}\n`) }
  readProfile(probe = false) {
    return this.#exchange('Profile', 'PixLiteProfile\n', () => true, this.#replyTimeout(probe))
  }
  readPeers() { return this.#exchange('Peers', 'PixLitePeers\n') }

  async changePeer({mac, name, ip}, password) {
    const remove = password === null
    if (!/^[0-9A-F]{12}$/.test(mac) || (!remove && (!password || !validPeer({mac,name,ip}))))
      throw Error('Check name, IP, MAC and Operator password.')
    const data = remove ? {mac,remove:true} : {mac,ip,n:name,token:await operatorToken(password)}
    const json = JSON.stringify(data).replace(/[^\x20-\x7e]/g, c => '\\u'+c.charCodeAt(0).toString(16).padStart(4,'0'))
    const reply = await this.#exchange('PeerResult', 'PixLitePeer ' + json + '\n')
    if (reply !== 'saved') throw Error('Check for duplicate controllers or cues using this PixLite.')
    const list = await this.readPeers()
    const peer = list.find(p => p.mac === mac)
    if (remove ? !!peer : peer?.ip !== ip || peer?.name !== name) throw Error('Reconnect USB to verify the controller.')
    return list
  }

  // Only send HA1 over physical USB. Treat it as a password.
  async setWeb(password) {
    let value = 'off'
    if (password !== null) {
      const error = workspacePasswordError(password)
      if (error) throw new Error(error)
      const bytes = new TextEncoder().encode('admin:PixLite Gateway:' + password)
      try {
        const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))
        value = Array.from(hash, b => b.toString(16).padStart(2, '0')).join('')
      } finally { bytes.fill(0) }
    }
    const reply = await this.#exchange('WebResult', 'PixLiteWeb ' + value + '\n')
    if (reply !== 'saved' || (await this.readProfile())?.webEnabled !== (password !== null))
      throw new Error('Ethernet access was not confirmed.')
    return password !== null
  }
  async rename(name) {
    if (!validGatewayName(name)) throw new Error('Invalid gateway name.')
    const reply = await this.#exchange('NameResult', 'PixLiteName ' + name + '\n')
    if (reply !== 'saved' || (await this.readProfile())?.gatewayName !== name)
      throw new Error('Gateway name was not confirmed.')
    return name
  }
  clearProfile() { return this.#exchange('ProfileClear', 'PixLiteProfileClear\n') }
  capabilities() { return this.#exchange('Capabilities', 'PixLiteCapabilities\n') }
  browseCapabilities(probe = false) {
    return this.#exchange('BrowseCapabilities', 'PixLiteBrowseCapabilities\n', () => true, this.#replyTimeout(probe))
  }
  assistantStatus(probe = false) {
    return this.#exchange('Assistant', 'PixLiteAssistant\n', () => true, this.#replyTimeout(probe))
  }
  setAssistantIp(enabled) { return this.#exchange('Assistant', `PixLiteAssistant ${enabled ? '1' : '0'}\n`) }
  assistantTags(probe = false) {
    return this.#exchange('AssistantTags', 'PixLiteAssistantTags\n', () => true, this.#replyTimeout(probe))
  }
  shareAssistantTags(enabled) { return this.#exchange('AssistantTags', `PixLiteAssistantTags ${enabled ? '1' : '0'}\n`) }

  editAssistantTag(index, tag) {
    if (!Number.isInteger(index) || index < 0 || index >= tagLimit || (tag && !validTag(tag.name, tag.type))) {
      throw new RangeError('Enter a tag of up to 31 UTF-8 bytes and an optional group of up to 15 bytes. The groups System and No type are reserved.')
    }
    const payload = JSON.stringify(tag ? { index, name: tag.name, type: tag.type } : { index })
      .replace(/[\u007f-\uffff]/g, unit => `\\u${unit.charCodeAt(0).toString(16).padStart(4, '0')}`)
    return this.#exchange('AssistantTags', `PixLiteAssistantTag ${payload}\n`)
  }

  async restoreAssistantTags(value) {
    const desired = storedTags(value)
    if (!desired) throw new Error('Invalid Assistant tags.')
    let current = await this.assistantTags()
    if (!current) throw new Error('Assistant tags are unavailable.')
    const matches = (left, right) => JSON.stringify(left) === JSON.stringify(right)
    const confirm = (reply, expected) => {
      if (!matches(reply, expected)) throw new Error('The tag change could not be confirmed.')
      current = reply
    }
    if (!matches(current.tags, desired.tags)) {
      // Avoid sharing a partly replaced list. Each write is checked before
      // continuing. An uncertain reply stops the restore without replaying it.
      if (current.shared) confirm(await this.shareAssistantTags(false), { ...current, shared: false })
      let prefix = 0
      while (prefix < current.tags.length && matches(current.tags[prefix], desired.tags[prefix])) prefix++
      for (let index = current.tags.length - 1; index >= prefix; index--) {
        confirm(await this.editAssistantTag(index), { ...current, tags: current.tags.slice(0, index) })
      }
      for (const tag of desired.tags.slice(prefix)) {
        const tags = [...current.tags, tag]
        confirm(await this.editAssistantTag(current.tags.length, { ...tag, type: tag.type ?? '' }), { ...current, tags })
      }
    }
    if (current.shared !== desired.shared) confirm(await this.shareAssistantTags(desired.shared), desired)
    return current
  }

  async scanControllers() {
    const rows = await this.#browse('PixLiteScan\n', 'The gateway could not scan for PixLites. Check the Ethernet connection.')
    return rows.filter(row => row && typeof row.ip === 'string' && ipv4(row.ip) &&
      typeof row.mac === 'string' && /^[\da-f]{12}$/i.test(row.mac) &&
      typeof row.name === 'string' && row.name.length > 0 && row.name.length < 64)
  }

  zigbeeMode() {
    return this.#exchange('ZigbeeMode', 'PixLiteZigbeeMode\n')
  }

  async switchZigbeeMode(mode) {
    if (!zigbeeModes.includes(mode)) throw new Error('Choose a Zigbee mode.')
    const previous = await this.zigbeeMode()
    if (previous.state !== 'ready' || !previous.available.includes(mode)) {
      throw new Error('That mode is unavailable on the connected gateway.')
    }
    if (previous.active === mode) return previous
    // The device owns recovery and can keep switching after the browser disconnects.
    // Send the request once and accept only a fresh readback of the new running mode.
    if (await this.#exchange('ZigbeeModeSet', `PixLiteZigbeeMode ${mode}\n`) !== 'accepted') {
      throw new Error('The gateway rejected the mode change.')
    }
    const deadline = performance.now() + 40_000
    while (performance.now() < deadline) {
      const current = await this.zigbeeMode()
      if (current.state === 'ready' && current.active === mode) return current
      if (current.state === 'recovery') throw new Error('The gateway reports that Zigbee needs recovery.')
      await new Promise(resolve => setTimeout(resolve, 400))
    }
    throw new Error('The new Zigbee mode could not be confirmed.')
  }

  async loadMedia(ip, mac, token) {
    const names = await this.#browseTarget('Media', ip, mac, token,
      'The gateway could not read the media list. Check Ethernet and the PixLite Operator password.')
    return [...new Set(names.filter(mediaFilename))]
  }

  async readOutput(ip, mac, token) {
    const rows = await this.#browseTarget('Output', ip, mac, token,
      'The gateway could not read output. Check Ethernet and the PixLite Operator password.')
    const [value] = rows
    const factor = input => Number.isInteger(input) && input >= 0 && input <= 255
    const output = value && ['live', 'playback', 'record', 'testData'].includes(value.mode)
    const operation = value?.operation === undefined ||
      (value.mode === 'playback' && ['File', 'Blank', 'Freeze', 'Color'].includes(value.operation))
    const file = value?.file === undefined || (value.operation === 'File' && mediaFilename(value.file))
    const item = value?.playlistItem === undefined ||
      (value.operation === 'File' && mediaFilename(value.playlistItem))
    const intensity = value?.live === undefined && value?.programmed === undefined && value?.override === undefined ||
      factor(value?.live) && factor(value?.programmed) && typeof value.override === 'boolean'
    if (rows.length !== 1 || !output || !operation || !file || !item || !intensity ||
        (value.paused !== undefined && typeof value.paused !== 'boolean') ||
        (value.error !== undefined && (!Number.isInteger(value.error) || value.error < 0 || value.error > 65535))) {
      throw new Error('The PixLite output reply could not be verified.')
    }
    const { mode, operation: kind, file: name, playlistItem, paused, error, live, programmed, override } = value
    return { mode, operation: kind, file: name, playlistItem, paused, error, live, programmed, override }
  }

  #browseTarget(kind, ip, mac, token, failure) {
    if (!ipv4(ip) || !/^[\da-f]{12}$/i.test(mac) || (token !== undefined && !/^[\da-z_-]{43}$/i.test(token))) {
      throw new Error('Check the selected PixLite and Operator password.')
    }
    return this.#browse(`PixLite${kind} ${JSON.stringify({ ip, mac, token })}\n`, failure)
  }

  async #browse(command, failureMessage) {
    if (await this.#exchange('BrowseStart', command) !== 'queued') throw new Error('The gateway is busy. Try again.')
    const entries = []
    const deadline = performance.now() + 30_000
    while (performance.now() < deadline && entries.length <= 1024) {
      const index = entries.length
      const reply = await this.#exchange('Browse', `PixLiteBrowse ${index}\n`, value => value.index === index)
      if (reply.state === 'complete') return entries
      if (reply.state === 'item') entries.push(reply.value)
      else if (reply.state === 'time') throw new Error('The gateway needs site time. Save the NTP server and wait for it to sync.')
      else if (reply.state === 'failed') throw new Error(failureMessage)
      else await new Promise(resolve => setTimeout(resolve, 200))
    }
    throw new Error('The list did not finish loading. Try again.')
  }
  async devices() {
    // The pinned Tasmota firmware returns details only when ZbStatus2 names a device.
    const addresses = await this.#exchange('DeviceList', 'ZbStatus\n')
    const devices = []
    for (const address of addresses) {
      const details = await this.#exchange('DeviceDetails', `ZbStatus2 ${address}\n`,
        reply => reply.length === 0 || reply.some(device => device.short === address))
      devices.push(...details.filter(device => device.short === address))
    }
    return devices
  }
  learnProgress() { return this.#exchange('Learn', 'PixLiteLearn\n') }
  cancelLearn() { return this.#exchange('LearnCancel', 'PixLiteLearnCancel\n') }

  startLearn(ieee, event = false) {
    if (!/^[0-9a-f]{16}$/i.test(ieee) || /^0+$/.test(ieee)) throw new Error('Choose a paired button.')
    return this.#exchange('LearnStart', `PixLiteLearnStart ${ieee}${event ? ' event' : ''}\n`)
  }

  setSiteTime(host) {
    if (!validSiteTime(host)) throw new Error('Enter a site NTP hostname or IPv4 address.')
    return this.#exchange('Ntp', `NtpServer1 ${host}\n`, value => value.toLowerCase() === host.toLowerCase())
  }
  readSiteTime() { return this.#exchange('Ntp', 'NtpServer1\n') }

  permitJoin(open) {
    return this.#exchange('Join', `ZbPermitJoin ${open ? 1 : 0}\n`, value => value === open || value === null)
  }

  bindOnOff(short) { return this.#bind(short, 6) }
  bindLevel(short) { return this.#bind(short, 8) }

  #bind(short, cluster) {
    if (!/^0x[0-9a-f]{4}$/i.test(short) || short.toLowerCase() === '0x0000') throw new Error('Select a paired button.')
    // With no destination, the pinned Tasmota build binds to its own endpoint 1.
    const payload = JSON.stringify({ Device: short, Endpoint: 1, Cluster: cluster })
    return this.#exchange('Bind', `ZbBind ${payload}\n`, reply => reply.device.toLowerCase() === short.toLowerCase())
  }

  #replyTimeout(probe) {
    // USB is confirmed before these probes. An older build may never reply.
    return probe ? Math.min(1200, this.responseTimeout) : this.responseTimeout
  }

  async #write(writer, bytes, command) {
    if (command !== 'Config' || bytes.length <= 800) {
      await writer.write(bytes)
      return
    }
    // The dongle can miss UART bytes during a long uninterrupted write.
    // Send one command with short gaps, keeping the newline in the final chunk.
    const chunk = 128
    for (let start = 0; start < bytes.length; start += chunk) {
      await writer.write(bytes.subarray(start, start + chunk))
      if (start + chunk < bytes.length) await new Promise(resolve => setTimeout(resolve, 40))
    }
  }

  async #exchange(command, line, matches = () => true, responseTimeout = this.responseTimeout) {
    if (this.#pending || !this.#reader || this.#closing) throw new Error('USB is unavailable.')
    const writer = this.#port.writable.getWriter()
    let timeout
    const reply = new Promise((resolve, reject) => {
      this.#pending = { command, matches, resolve, reject }
      timeout = setTimeout(() => reject(new UsbReplyTimeout('No USB reply received.')), responseTimeout)
    })
    const bytes = textEncoder.encode(line)
    try {
      // Register the response first. A short connection can answer before write completes.
      const write = this.#write(writer, bytes, command).finally(() => bytes.fill(0))
      const [, response] = await Promise.all([write, reply])
      return response
    } finally {
      clearTimeout(timeout)
      this.#pending = undefined
      writer.releaseLock()
    }
  }

  close() {
    this.#closing ??= this.#closePort()
    return this.#closing
  }

  async #closePort() {
    this.#pending?.reject(new Error('USB was disconnected.'))
    await this.#reader?.cancel().catch(() => {})
    await this.#readTask
    // A port that never opened, or was unplugged, may already be closed.
    await this.#port.close().catch(() => {})
  }
}
