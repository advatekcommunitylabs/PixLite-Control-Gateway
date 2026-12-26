// SPDX-License-Identifier: MIT
// Portable Gateway files never contain a unit identity, TLS key, pairing key,
// recovery code, live session token or a command to execute on import.
import { validIpv4, validOscPort } from './osc-settings.mjs'

export const panel = 'portworld-yc-sm43p-395hsd'
export const dongle = 'sonoff-dongle-m-mg24'
const format = 'pixlite-gateway-config'
const version = 2
const encoder = new TextEncoder()
const check = (ok, message = 'Invalid Gateway configuration.') => {
  if (!ok) throw Error(message)
}
function fields(value, names) {
  check(value && typeof value === 'object' && !Array.isArray(value) &&
    Object.keys(value).every(key => names.includes(key)))
}
function label(value, max = 63) {
  check(typeof value === 'string' && value.length && value.trim() === value &&
    encoder.encode(value).length <= max && !/[\x00-\x1f\x7f]/.test(value))
}
function unique(items, key) {
  check(Array.isArray(items))
  const ids = new Set(items.map(item => item[key]))
  check(ids.size === items.length, 'Duplicate ' + key + '.')
  return ids
}
function id(value) {
  label(value, 24)
  check(/^[a-zA-Z0-9_-]+$/.test(value))
}
function board(value) {
  check(value === panel || value === dongle, 'Unsupported board.')
}

function checkController(mac, ip) {
  check(typeof mac === 'string' && /^[0-9A-F]{12}$/.test(mac) &&
    mac !== '000000000000' && !(parseInt(mac.slice(0, 2), 16) & 1))
  check(typeof ip === 'string' && validIpv4(ip))
}

// MACs identify controllers. A destination never adopts a controller by IP,
// list position, media display name or an input's numeric slot.
function validate(settings, {review = false} = {}) {
  fields(settings, ['name', 'controllers', 'groups', 'cues', 'osc', 'inputs'])
  label(settings.name, 31)
  const macs = unique(settings.controllers, 'mac')
  for (const item of settings.controllers) {
    fields(item, ['mac', 'name', 'ip'])
    label(item.name)
    checkController(item.mac, item.ip)
  }
  // The review can temporarily contain a collision after a partial scan.
  // Files and settings submitted to the adapter must already be unambiguous.
  if (!review) check(new Set(settings.controllers.map(c => c.ip)).size === macs.size,
    'Two controllers have the same IP. Check their addresses.')
  const groups = new Map()
  unique(settings.groups, 'id')
  for (const group of settings.groups) {
    fields(group, ['id', 'name', 'members'])
    id(group.id)
    label(group.name)
    check(Array.isArray(group.members) && group.members.length &&
      group.members.length === new Set(group.members).size && group.members.every(mac => macs.has(mac)))
    groups.set(group.id, group.members)
  }
  const cues = unique(settings.cues, 'id')
  check(cues.size <= 32, 'Maximum 32 cues per gateway.')
  for (const cue of settings.cues) {
    fields(cue, ['id', 'name', 'confirmTouch', 'actions'])
    id(cue.id)
    label(cue.name, 24)
    check(typeof cue.confirmTouch === 'boolean' && Array.isArray(cue.actions) && cue.actions.length)
    const seen = new Set()
    for (const action of cue.actions) {
      // Release removes a controller override. It has no percentage or
      // transition and occupies the same per-target slot as a level change.
      const release = action.kind === 'intensity-release'
      const level = action.kind === 'intensity' || release
      const media = action.kind === 'scene' || action.kind === 'playlist'
      check(media || level || action.kind === 'live' || action.kind === 'blank')
      fields(action, release ? ['mac', 'group', 'kind'] :
        ['mac', 'group', 'kind', 'fadeMs', ...(media ? ['files', 'loop'] : level ? ['percent'] : [])])
      check(('mac' in action) !== ('group' in action))
      const members = 'group' in action ? groups.get(action.group) : [action.mac]
      check(members?.length && members.every(mac => macs.has(mac)))
      if ('fadeMs' in action) check(Number.isSafeInteger(action.fadeMs) && action.fadeMs >= 0 && action.fadeMs <= 0xffffffff)
      if (level && !release) check(Number.isInteger(action.percent) && action.percent >= 0 && action.percent <= 100)
      if (media) {
        fields(action.files, members)
        check(typeof action.loop === 'boolean')
      }
      for (const mac of members) {
        const key = mac + (level ? '/intensity' : '/playback')
        check(!seen.has(key), 'Conflicting actions for ' + mac)
        seen.add(key)
        if (media) label(action.files[mac])
      }
    }
  }
  if (settings.osc !== null) {
    const osc = settings.osc
    fields(osc, ['sender', 'port', 'mappings'])
    check(typeof osc.sender === 'string' && validIpv4(osc.sender) && validOscPort(osc.port, 1))
    unique(osc.mappings, 'number')
    for (const link of osc.mappings) {
      fields(link, ['number', 'cueId'])
      check(Number.isInteger(link.number) && link.number >= 1 && link.number <= 32)
      id(link.cueId)
    }
  }
  unique(settings.inputs, 'id')
  for (const link of settings.inputs) {
    fields(link, ['id', 'cueId'])
    label(link.id, 128)
    id(link.cueId)
  }
  return { macs, cues }
}

function network(value) {
  if (value === null) return
  fields(value, value?.mode === 'dhcp' ? ['mode'] : ['mode', 'ip', 'mask', 'gateway'])
  if (value.mode === 'dhcp') return
  check(value.mode === 'static' && [value.ip, value.mask, value.gateway].every(ip => typeof ip === 'string' && validIpv4(ip)))
}

function hex(bytes) {
  return Array.from(bytes, b => b.toString(16).padStart(2, '0')).join('')
}
function bytes(value, size) {
  check(typeof value === 'string' && value.length === size * 2 && /^[0-9a-f]+$/.test(value))
  return Uint8Array.from(value.match(/../g), pair => parseInt(pair, 16))
}
async function keyFor(password, salt) {
  check(globalThis.crypto?.subtle, 'Open the secure installer to handle credentials.')
  check(typeof password === 'string' && password.length > 0 && password.length <= 1024, 'Enter a separate backup password.')
  const raw = encoder.encode(password)
  try {
    const key = await crypto.subtle.importKey('raw', raw, 'PBKDF2', false, ['deriveKey'])
    return await crypto.subtle.deriveKey({name:'PBKDF2', hash:'SHA-256', iterations:600000, salt}, key,
      {name:'AES-GCM', length:256}, false, ['encrypt', 'decrypt'])
  } finally { raw.fill(0) }
}

// Bind each encrypted value to the file, its purpose and the intended MAC.
// Never permit a file to select a cheaper KDF or inject unbounded work.
function params(file, owner, iv) {
  return {name:'AES-GCM', iv, additionalData:encoder.encode(JSON.stringify([format, version, file.board, file.salt, owner]))}
}
function owners(macs, options) {
  return [...(options.gateway === true ? ['gateway'] : []), ...(options.operators === true ? macs : [])]
}
export async function exportGateway(snapshot, options = {}, credentials = {}, password) {
  board(snapshot.board)
  const settings = structuredClone(snapshot.settings)
  const {macs} = validate(settings)
  const file = {format, version, board:snapshot.board, settings,
    network:options.network === true ? structuredClone(snapshot.network) : null, protected:[]}
  network(file.network)
  const selected = owners(macs, options)
  const unavailable = selected.filter(owner => !Object.hasOwn(credentials, owner) || !credentials[owner])
  const supplied = selected.filter(owner => !unavailable.includes(owner))
  if (supplied.length) {
    check(globalThis.crypto?.subtle, 'Open the secure installer to handle credentials.')
    const salt = crypto.getRandomValues(new Uint8Array(16))
    file.salt = hex(salt)
    const key = await keyFor(password, salt)
    for (const owner of supplied) {
      const iv = crypto.getRandomValues(new Uint8Array(12))
      const value = credentials[owner]
      check(typeof value === 'string' && encoder.encode(value).length <= 1024)
      const raw = encoder.encode(value)
      try {
        const encrypted = new Uint8Array(await crypto.subtle.encrypt(params(file, owner, iv), key, raw))
        file.protected.push({owner, iv:hex(iv), data:hex(encrypted)})
      } finally { raw.fill(0) }
    }
  }
  const text = JSON.stringify(file, null, 2)
  check(encoder.encode(text).length <= 524288, 'Configuration exceeds the transfer limit.')
  return {text, unavailable}
}

// This is an inert preview. It has no USB, HTTP, playback or storage callbacks.
// Destination adapters still validate limits, networking and media before save.
export function previewGateway(text, destination, options = {}) {
  board(destination.board)
  label(destination.unitId)
  check(Number.isSafeInteger(destination.revision) && destination.revision > 0)
  check(typeof text === 'string' && text.length <= 524288 && encoder.encode(text).length <= 524288)
  check(Array.isArray(destination.inputIds))
  const inputIds = new Set(destination.inputIds)
  const file = JSON.parse(text)
  fields(file, ['format', 'version', 'board', 'settings', 'network', 'protected', 'salt'])
  check(file.format === format && file.version === version, 'Choose a Gateway version 2 backup.')
  board(file.board)
  const {macs, cues} = validate(file.settings)
  network(file.network)
  const available = unique(file.protected, 'owner')
  if (available.size) bytes(file.salt, 16)
  for (const item of file.protected) {
    fields(item, ['owner', 'iv', 'data'])
    check(item.owner === 'gateway' || macs.has(item.owner))
    bytes(item.iv, 12)
    check(typeof item.data === 'string' && item.data.length >= 34 && item.data.length <= 2080 && item.data.length % 2 === 0)
    bytes(item.data, item.data.length / 2)
  }
  const selected = owners(macs, options)
  const settings = structuredClone(file.settings)
  const warnings = []
  const unresolved = []
  // A verified inventory is optional during offline review. Never replace a
  // MAC based on an address match or silently pick another file with that name.
  const inventory = new Map()
  const ownersByIp = new Map()
  if (destination.inventory) {
    check(Array.isArray(destination.inventory))
    for (const {mac, ip, files} of destination.inventory) {
      check(typeof mac === 'string')
      const key = mac.toUpperCase()
      checkController(key, ip)
      check(!inventory.has(key), 'Duplicate mac.')
      check(files === undefined || (Array.isArray(files) && files.every(name => typeof name === 'string')))
      inventory.set(key, {ip, files})
      if (!ownersByIp.has(ip)) ownersByIp.set(ip, [])
      ownersByIp.get(ip).push(key)
    }
    for (const controller of settings.controllers) {
      const current = inventory.get(controller.mac)
      if (!current) {
        warnings.push(controller.name + ' was not found. Verify its identity before playback.')
        continue
      }
      if (current.ip !== controller.ip) {
        warnings.push(controller.name + ' moved to ' + current.ip + '.')
        controller.ip = current.ip
      }
      for (const cue of settings.cues) {
        for (const action of cue.actions) {
          const file = action.files?.[controller.mac]
          if (file && current.files && !current.files.includes(file)) {
            warnings.push(cue.name + ' on ' + controller.name + ' needs ' + file + '.')
          }
        }
      }
    }
  }
  const keep = link => {
    const exists = cues.has(link.cueId)
    if (!exists) unresolved.push(link)
    return exists
  }
  if (settings.osc) {
    warnings.push('Check the OSC sender and cue numbers. Two gateways may respond to the same trigger.')
    settings.osc.mappings = settings.osc.mappings.filter(keep)
    if (!settings.osc.mappings.length) settings.osc = null
  }
  // Preserve the receiving board's local inputs across hardware families.
  // Pairing material never moves. An input ID must exist on the destination.
  const cross = file.board !== destination.board
  if (cross && settings.inputs.length) warnings.push('Source hardware inputs are excluded.')
  settings.inputs = (cross ? structuredClone(destination.inputs) : settings.inputs).filter(link => {
    fields(link, ['id', 'cueId'])
    id(link.cueId)
    label(link.id, 128)
    if (!inputIds.has(link.id)) { unresolved.push(link); return false }
    return keep(link)
  })
  if (cross && settings.inputs.length)
    warnings.push('Check the local input assignments against the replacement cues before applying.')
  // Resolve every MAC before checking addresses so a DHCP swap is valid.
  // The cue-only reviewer checks its existing roster against this same scan.
  function addressIssues(controllers) {
    const issues = []
    for (const {mac, ip, name} of controllers) {
      const found = inventory.get(mac)
      if (found && found.ip !== ip) {
        issues.push(name + ' is saved at ' + ip + ' but was found at ' + found.ip + '. Check its address.')
        continue
      }
      const other = ownersByIp.get(ip)?.find(owner => owner !== mac)
      if (other) issues.push(name + ' expects ' + mac + ' at ' + ip + '. Found ' + other + ' there. Check its address.')
    }
    return issues
  }
  validate(settings, {review:true})
  const draft = {expectedRevision:destination.revision, unitId:destination.unitId, board:destination.board,
    settings, warnings, unresolved, addressIssues:addressIssues(settings.controllers),
    network:options.network === true ? file.network : null,
    unavailable:selected.filter(owner => !available.has(owner)), credentials:selected.filter(owner => available.has(owner))}
  if (draft.network) warnings.push('Apply network changes separately. The gateway may move to another address.')
  // The caller receives plaintext only for the independently selected stage.
  // A bad tag aborts the entire stage before any value can be applied.
  const selectedOwners = new Set(draft.credentials)
  // Edits can remove a cue or change a binding after the preview filtered
  // unresolved links. Reject these edits instead of silently losing a trigger.
  function checkAssignments(settings, cueIds) {
    for (const link of settings.inputs)
      check(inputIds.has(link.id) && cueIds.has(link.cueId), 'Check the input assignment for ' + link.id + '.')
    for (const link of settings.osc?.mappings ?? [])
      check(cueIds.has(link.cueId), 'Check the OSC assignment for cue number ' + link.number + '.')
  }
  return {draft, addressIssues, checkAssignments, async unlock(password) {
    const result = new Map()
    if (!selectedOwners.size) return result
    const key = await keyFor(password, bytes(file.salt, 16))
    for (const item of file.protected) {
      if (!selectedOwners.has(item.owner)) continue
      const raw = new Uint8Array(await crypto.subtle.decrypt(params(file, item.owner, bytes(item.iv, 12)),
        key, bytes(item.data, item.data.length / 2)))
      try { result.set(item.owner, new TextDecoder('utf-8', {fatal:true}).decode(raw)) }
      finally { raw.fill(0) }
    }
    return result
  }}
}

// Adapters must implement compare-and-replace in their storage transaction.
// The read here catches stale previews early. A concurrent edit after the read
// is still rejected by replaceSettings. Never retry a missing acknowledgement.
export async function applyGatewaySettings(preview, adapter) {
  const {expectedRevision, settings, unitId, board} = preview.draft
  const copy = structuredClone(settings)
  const {cues} = validate(copy)
  preview.checkAssignments(copy, cues)
  // Recheck the edited draft against the original scan before device I/O.
  const issues = preview.addressIssues(copy.controllers)
  check(!issues.length, issues[0])
  check(Number.isSafeInteger(expectedRevision) && expectedRevision > 0 && expectedRevision < 0xffffffff)
  const current = await adapter.readSettings()
  check(current.unitId === unitId && current.board === board, 'Connected gateway changed. Review the import again.')
  check(current.revision === expectedRevision, 'Settings changed. Review the import again.')
  await adapter.replaceSettings({expectedRevision, unitId, board}, structuredClone(copy))
  const saved = await adapter.readSettings()
  const canonical = object => JSON.stringify(object, (_key, value) =>
    value && typeof value === 'object' && !Array.isArray(value)
      ? Object.fromEntries(Object.keys(value).sort().map(k => [k, value[k]])) : value)
  check(saved.unitId === unitId && saved.board === board && saved.revision === expectedRevision + 1 &&
    canonical(saved.settings) === canonical(copy),
    'Import unconfirmed. Reload settings before continuing.')
  return saved.revision
}
