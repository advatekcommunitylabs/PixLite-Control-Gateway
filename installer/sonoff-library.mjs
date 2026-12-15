// SPDX-License-Identifier: MIT
// Projection of the Ethernet cue library for the version 2 transfer draft.
// USB setup, independent credential selection and network settings belong
// to separate stages. Never spread a raw profile or a live receipt into it.
import { gestures, learnedEventLabel, readAction, validPeer, validateProfile } from './sonoff-usb.mjs'
import { dongle, previewGateway } from './config-transfer.mjs'
import { validOscPort } from './osc-settings.mjs'

function requireValue(value) {
  if (!value) throw Error('Invalid or incomplete Dongle-M cue library.')
}

function macOf(value) {
  requireValue(typeof value === 'string' && /^[0-9a-f]{12}$/i.test(value))
  return value.toUpperCase()
}

function actionsFor(row) {
  const mac = macOf(row.mac)
  const action = readAction(row.action, true, (_,message) => { throw Error(message) })
  const actions = []
  if (action.kind !== 'intensity') {
    const playback = {mac, kind:action.kind}
    if (action.kind === 'file') {
      playback.kind = action.file.endsWith('.pl') ? 'playlist' : 'scene'
      playback.files = {[mac]:action.file}
      playback.loop = action.loop
    }
    if (action.fadeMs) playback.fadeMs = action.fadeMs
    actions.push(playback)
  }
  const level = action.intensity
  if (level?.kind === 'release') actions.push({mac, kind:'intensity-release'})
  if (level?.kind === 'set') actions.push({mac, kind:'intensity', percent:level.percent,
    ...(level.fadeMs ? {fadeMs:level.fadeMs} : {})})
  return actions
}

// The one-based input index only has meaning within this snapshot. Match
// the remote and the exact learned gesture even if the roster is reordered.
function inputId(profile, index, allowUsb = false) {
  const input = profile.inputs?.[index-1]
  requireValue(input && (allowUsb || !input.a) && Number.isInteger(input.d) && input.d >= 0 && learnedEventLabel(input.e))
  const device = profile.devices?.[input.d]?.id
  requireValue(typeof device === 'string' && /^[0-9A-F]{16}$/.test(device) &&
    device !== '0000000000000000' && device !== profile.button)
  return 'zigbee/' + device + '/' + input.e.toString(16).padStart(8,'0').toUpperCase()
}

export function sonoffCueLibrary(state) {
  const p = state?.profile
  requireValue(p && state.fault === false && Array.isArray(state.peers) && state.peers.length < controllerLimit(state) &&
    Array.isArray(state.cues) && state.cues.length <= 32)
  const controllers = [
    {mac:macOf(p.mac), ip:p.target, name:state.primaryName ?? 'Main PixLite'},
    ...state.peers.map(t => ({mac:macOf(t.mac), ip:t.ip, name:t.name}))
  ]
  const inputs = [], mappings = []
  const cues = state.cues.map(c => {
    requireValue(Number.isInteger(c.id) && c.id > 0 && c.id <= 0xffffffff &&
      Array.isArray(c.actions) && c.actions.length && c.actions.length <= controllers.length &&
      Number.isInteger(c.osc) && c.osc >= 0 && c.osc <= 32 &&
      Number.isInteger(c.input) && c.input >= 0 && c.input <= 8)
    requireValue(new Set(c.actions.map(row => macOf(row.mac))).size === c.actions.length)
    const id = 'sonoff-' + c.id
    if (c.input) inputs.push({id:inputId(p,c.input),cueId:id})
    if (c.osc) {
      requireValue(p.osc)
      mappings.push({number:c.osc,cueId:id})
    }
    // Direct pairing has no touch input. Never turn a trigger into a prompt.
    return {id, name:c.n, confirmTouch:false, actions:c.actions.flatMap(actionsFor)}
  })
  const osc = mappings.length ? {sender:p.osc.sender, port:p.osc.port, mappings} : null
  // The common exporter validates references, group conflicts, duplicates
  // and field lengths before producing a file.
  return {name:state.name,controllers,groups:[],cues,osc,inputs}
}

// Expand a group once per MAC. The common validator already rejects two
// playbacks or two intensity operations for one member. The worker always
// performs playback before the optional intensity step on that controller.
// Old firmware has a four-controller roster and a shared 32-row budget.
// Capability detection keeps previews honest for those installed units.
function controllerLimit(state) {
  return state.controllerLimit === 16 ? 16 : 4
}

function reviewRows(cue, groups, targets, issues, limit) {
  const byMac = new Map()
  for (const step of cue.actions) {
    const members = step.group ? groups.get(step.group) : [step.mac]
    for (const mac of members) {
      const action = byMac.get(mac) ?? {kind:'intensity'}
      byMac.set(mac,action)
      const fade = step.fadeMs ? {fadeMs:step.fadeMs} : {}
      if (step.kind === 'intensity-release') action.intensity = {kind:'release'}
      else if (step.kind === 'intensity') action.intensity = {kind:'set',percent:step.percent,...fade}
      else {
        const file = step.files?.[mac]
        if (file) {
          const extension = step.kind === 'playlist' ? '.pl' : '.scn'
          if (!file.endsWith(extension)) issues.push(mac + ' needs a ' + extension + ' file.')
          Object.assign(action,{kind:'file',file,loop:step.loop},fade)
        } else Object.assign(action,{kind:step.kind},fade)
      }
    }
  }
  // A missing MAC stays visible for repair. Never substitute the controller
  // currently at its old address. Sort known rows in device dispatch order.
  const order = [...targets,...[...byMac.keys()].filter(mac => !targets.includes(mac))]
  if (byMac.size > limit) issues.push('A cue can control up to ' + (limit === 4 ? 'four' : '16') + ' saved PixLites.')
  return order.filter(mac => byMac.has(mac)).map(mac => {
    if (!targets.includes(mac)) issues.push('Save PixLite ' + mac + ' in USB setup.')
    const action = byMac.get(mac)
    readAction(action,true,(_,message) => issues.push(mac + ' · ' + message))
    return {mac,action}
  })
}

// Read-only review of a whole replacement library. Never return a write
// request, an operator token or a live cue ID. Even a clean preview still
// needs a destination transaction and a fresh identity and capacity check.
export function previewSonoffLibrary(text, {unitId, state, inventory}) {
  const current = sonoffCueLibrary(state)
  const {session,generation,revision} = state
  requireValue([session,generation,revision].every(n => Number.isInteger(n) && n >= 0 && n <= 0xffffffff))
  const {profile,errors} = validateProfile({...state.profile,button:state.profile.button ?? '',
    actionVersion:2,learnVersion:1})
  requireValue(!Object.keys(errors).length)
  const targets = current.controllers.map(t => t.mac)
  requireValue(current.controllers.every(validPeer) && new Set(targets).size === targets.length &&
    new Set(current.controllers.map(t => t.ip)).size === targets.length)
  const buttons = new Map((profile.inputs ?? []).map((input,i) =>
    [inputId(profile,i+1,true), {slot:i+1, assigned:!!input.a,device:profile.devices[input.d].n,press:input.n}]))
  const {draft,addressIssues} = previewGateway(text,{board:dongle,unitId,revision,inventory,
    inputs:current.inputs,inputIds:[...buttons.keys()]})
  const {settings,warnings,unresolved} = draft
  const groups = new Map(settings.groups.map(g => [g.id,g.members]))
  // The full import proposes new addresses. Cue-only review keeps the
  // receiving gateway's saved roster, so check those addresses instead.
  const imported = new Set(settings.controllers.map(c => c.mac))
  const issues = addressIssues(current.controllers.filter(c => imported.has(c.mac)))
  if (groups.size) warnings.push('Group actions become individual PixLite rows. Group membership stays on the source.')
  if (unresolved.length) issues.push('Review the unresolved trigger assignments.')
  if (settings.osc) {
    const {sender,port} = settings.osc
    if (!validOscPort(port,1024)) issues.push('Choose an OSC port from 1024 to 65535.')
    if (sender !== profile.osc?.sender || port !== profile.osc?.port)
      issues.push('Check the OSC sender and port in USB setup before using these mappings.')
  }
  let extraRows = 0
  const cues = settings.cues.map(cue => {
    const problems = []
    const actions = reviewRows(cue,groups,targets,problems,controllerLimit(state))
    extraRows += actions.length-1
    const osc = settings.osc?.mappings.filter(link => link.cueId === cue.id) ?? []
    const inputs = settings.inputs.filter(link => link.cueId === cue.id)
    const number = osc.length === 1 ? osc[0].number : 0
    const button = inputs.length === 1 ? buttons.get(inputs[0].id) : null
    if (unresolved.some(link => link.cueId === cue.id))
      problems.push('Check the linked press on this gateway.')
    if (osc.length > 1) problems.push('Choose one OSC number for this cue.')
    if (inputs.length > 1) problems.push('Choose one learned press for this cue.')
    const alias = gestures[number-1]
    const reserved = alias && profile[alias]
    if (reserved) problems.push('OSC ' + number + ' already runs a USB action.')
    if (button?.assigned) problems.push(button.device + ' / ' + button.press + ' already runs a USB action.')
    if (cue.confirmTouch) warnings.push(cue.name + ' runs without touch confirmation on the Dongle-M.')
    return {sourceId:cue.id,n:cue.name,actions,osc:reserved ? 0 : number,
      input:button && !button.assigned ? button.slot : 0,issues:problems,
      numbers:osc.map(link => link.number), presses:inputs.map(link => link.id)}
  })
  // Replace rather than append. Existing extra rows are reclaimed, but a
  // large library may still fail the device's NVS transaction.
  const capacity = controllerLimit(state) === 16 ? 480 : 32
  if (extraRows > capacity) issues.push('These cues need ' + extraRows + ' extra rows. The limit is ' + capacity + '.')
  // A caller must not miss a conflict simply because it belongs to a
  // particular cue. Warnings (such as an offline controller) stay separate.
  const hasConflicts = !!issues.length || cues.some(cue => cue.issues.length > 0)
  return {unitId,session,generation,revision,cues,extraRows,issues,warnings,unresolved,hasConflicts,
    learned:[...buttons].map(([id,{device,press}]) => ({id,device,press})),
    controllers:current.controllers,osc:settings.osc}
}
