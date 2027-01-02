// The firmware builder includes the shared showProgress module in this script.
// Treat labels and filenames from the gateway as data, including in the editor.
const el = id => document.getElementById(id)
const dialog = document.querySelector('dialog')
const bytes = s => new TextEncoder().encode(s).length
const gestureNames = ['single', 'double', 'long', 'onTwice', 'offTwice']
const press = (p, i) => p.devices[i.d].n + ' / ' + i.n
let state, editing, renaming, busy = false, stale = false

function row(parent, title, text, buttons = [], previous) {
  // A watch response keeps the same roster and cue order. Update controls
  // in place so a keyboard focus or a pointer press survives a new receipt.
  if (previous) {
    previous.querySelector('strong').textContent = title
    previous.querySelector('p').textContent = text
    previous.querySelectorAll('button').forEach((b,i) => {
      b.setAttribute('aria-label',buttons[i][0] + ' ' + title)
      b.onclick = buttons[i][1]
    })
    return
  }
  const line = document.createElement('div')
  line.className = 'row'
  const info = document.createElement('div')
  const label = document.createElement('strong')
  label.textContent = title
  const detail = document.createElement('p')
  detail.textContent = text
  info.append(label, detail)
  line.append(info)
  if (buttons.length) {
    const tools = document.createElement('div')
    tools.className = 'tools'
    for (const [name, action] of buttons) {
      const b = document.createElement('button')
      b.textContent = name
      b.setAttribute('aria-label', name + ' ' + title)
      b.onclick = action
      tools.append(b)
    }
    line.append(tools)
  }
  parent.append(line)
}

// A row can finish while another PixLite is still connecting. Keep
// polling until the whole cue finishes, even when all rows have results.
function receiptText(c) {
  const done = c.last === 'Queued' && c.actions?.filter(row => row.result).length
  return done ? done + ' of ' + c.actions.length + ' results' : c.last
}

function render(live = false) {
  const { profile: p, cues } = state
  el('name').textContent = state.name
  el('build').textContent = state.build ? 'Firmware ' + state.build : ''
  if (!live) el('target').textContent = p ? '' : 'Choose a PixLite in USB setup'
  if (p) for (const [i,t] of targets().entries()) {
    const detail = t.mac === p.mac ? 'Main · ' + t.ip : t.ip
    row(el('target'), t.name, detail, [['Rename', () => rename(t)]], live && el('target').children[i])
  }
  el('clock').textContent = state.clock ? 'Time synced' : 'Waiting for site time'
  el('last').textContent = state.result === 'Configured' ? '' : 'Gateway status · ' + state.result
  const linked = cues.some(c => c.input || c.osc) || p?.inputs?.some(i => i.a) || gestureNames.some(k => p?.[k])
  el('progress').hidden = !!(p && cues.length && linked)
  showProgress(el('progress'), [
    ['PixLite', '#target', !!p], ['Saved cues', '#library', !!cues.length],
    ['Linked inputs', '#input-title', linked]
  ], 'Saved', 'Not set')
  el('count').textContent = cues.length + ' of 32'
  el('watch').hidden = !state.watch || !p || !cues.length
  if (!live) el('cues').replaceChildren()
  el('inputs').replaceChildren()
  if (!cues.length) el('cues').textContent = p ? 'Create a cue to run here or link it to an input.' : 'USB setup is required first.'
  for (const [i,c] of cues.entries()) {
    const links = []
    if (c.osc) links.push('/pixlite/cue/' + c.osc)
    if (c.input) links.push(press(p, p.inputs[c.input-1]))
    if (c.ticket) links.push('Latest ' + c.source + ' · ' + receiptText(c))
    row(el('cues'), c.n, [describeRows(c), links.join(' · ')].filter(Boolean).join('\n'),
      [['Edit', () => edit(c)], ['Run', () => submit('run', c)]], live && el('cues').children[i])
  }
  if (p?.osc) {
    const paths = cues.filter(c => c.osc).sort((a,b) => a.osc-b.osc)
    row(el('inputs'), 'OSC', ['From ' + p.osc.sender + ' · UDP ' + p.osc.port,
      ...paths.map(c => '/pixlite/cue/' + c.osc + ' · ' + c.n)].join('\n'))
  }
  for (const [index, key] of gestureNames.entries()) {
    if (p?.[key]) row(el('inputs'), 'USB mapping · ' + key + (p.osc && index < 3 ? ' / OSC ' + (index+1) : ''), actionDescription(p[key]))
  }
  for (const [d, device] of (p?.devices || []).entries()) {
    if (!p.inputs?.some(i => i.d === d)) row(el('inputs'), device.n, 'Learn a press in USB setup.')
  }
  for (const [index, input] of (p?.inputs || []).entries()) {
    const cue = cues.find(c => c.input === index+1)
    row(el('inputs'), press(p, input) + (input.seen ? ' · Seen since restart' : ''), cue ? cue.n + '\n' + describeRows(cue) :
      input.a ? 'USB mapping · ' + actionDescription(input.a) : 'Unassigned')
  }
  if (!el('inputs').childElementCount) el('inputs').textContent = 'No inputs configured.'
}

function controls() {
  el('refresh').disabled = busy
  const blocked = busy || stale || !state?.profile || state.fault
  el('watch').disabled = blocked
  el('add').disabled = blocked || state.cues.length >= 32
  for (const button of document.querySelectorAll('.tools button,#save,#remove')) button.disabled = blocked
  if (dialog.open && !renaming) updateTargets()
  el('label').readOnly = busy
  el('cancel').disabled = busy
}

function message(text, failed = false) {
  const label = el(dialog.open ? 'error' : 'message')
  label.dataset.fail = String(failed)
  label.textContent = text
}

// A reboot can reuse cue IDs and tickets. Only an explicit refresh can adopt
// a different session. A save advances both counters, a run advances neither.
function matches(snapshot, expected) {
  return snapshot.session === expected.session && snapshot.generation === expected.generation &&
    snapshot.revision === expected.revision
}

function conflict() {
  stale = true
  message(dialog.open ? 'Settings changed. Close the editor and refresh.' : 'Settings changed. Refresh to continue.', true)
}

async function read(expected = state) {
  const response = await fetch('/api', { cache:'no-store', signal: AbortSignal.timeout(10000) })
  if (!response.ok) throw Error()
  const updated = await response.json()
  if (expected && !matches(updated, expected)) throw Error()
  state = updated
  stale = false
  render()
}

// A saved cue can wait 15 s and then spend 15 s per target in serial
// fallback. The first four polls are 800 ms apart, then 1800 ms.
// Automatic receipts and Watch share one cancellable GET. Leave Run and
// Edit available even on a slow reply. Only foreground writes own busy.
let watching
function followQueued(attempt = 0) {
  if (watching || dialog.open || document.hidden || stale || !state?.cues.some(c => c.last === 'Queued')) return
  const longest = Math.max(4, ...state.cues.filter(c => c.last === 'Queued').map(c => c.actions?.length || 1))
  if (attempt >= 45 + 9 * (longest - 4)) return message('Still waiting. Refresh for the latest result.')
  const run = watching = {automatic:true, attempt, abort:new AbortController()}
  run.timer = setTimeout(() => observe(run), attempt < 4 ? 800 : 1800)
}

function stopWatch() {
  if (!watching) return
  clearTimeout(watching.timer)
  clearTimeout(watching.end)
  watching.abort.abort()
  watching = null
  el('watch').textContent = 'Watch cues'
  el('latest').textContent = ''
}

function finishWatch() {
  stopWatch()
  followQueued()
}

async function observe(run) {
  try {
    // Older builds have no change token. Keep their full GET fallback.
    const headers = state.watch ? {'X-Gateway-Watch':state.watch} : {}
    const response = await fetch('/api', {cache:'no-store',headers,
      signal:AbortSignal.any([run.abort.signal,AbortSignal.timeout(10000)])})
    if (!response.ok) throw Error()
    const updated = await response.json()
    if (watching !== run) return
    if (updated.same && !state.watch) throw Error()
    if (updated.same !== true) {
      if (!matches(updated,state) || (state.watch && !updated.watch)) {
        if (run.automatic) throw Error()
        conflict()
        stopWatch()
        controls()
        return
      }
      state = updated
      render(true)
      if (state.fault) {
        stale = true
        stopWatch()
        controls()
        return message('Cue storage needs USB review. No changes allowed.',true)
      }
    }
    if (run.automatic) {
      watching = null
      return followQueued(run.attempt + 1)
    }
    if (updated.same !== true) {
      // A second input can supersede the first. Never attach an older
      // controller's result to the most recent ticket.
      const c = state.cues.find(c => c.ticket && c.ticket === state.latest)
      if (c && c.ticket !== run.start) {
        const source = c.source === 'OSC' ? '/pixlite/cue/'+c.osc :
          c.source === 'Zigbee' ? press(state.profile,state.profile.inputs[c.input-1]) : c.source
        el('latest').textContent = [source,c.n,receiptText(c)].join(' · ')
      } else if (!c && state.latest !== run.start) el('latest').textContent = 'Check individual cue results.'
    }
    run.timer = setTimeout(() => observe(run), 1500)
  } catch {
    if (watching !== run) return
    stale = true
    stopWatch()
    controls()
    message(run.automatic ? 'Refresh to check the latest result.' :
      'Watch stopped. Refresh to check the latest result.',true)
  }
}

el('watch').onclick = () => {
  if (watching && !watching.automatic) return finishWatch()
  stopWatch()
  el('watch').textContent = 'Stop watching'
  message('')
  el('latest').textContent = 'Watching saved cues for 2 minutes.'
  // Include the result of a cue that was already running when we started.
  const pending = state.cues.some(c => c.ticket === state.latest && c.last === 'Queued')
  watching = {start:pending ? 0 : state.latest, abort:new AbortController(), end:setTimeout(finishWatch,120000)}
  observe(watching)
}
document.addEventListener('visibilitychange', () => {
  if (document.hidden) stopWatch()
  else if (!dialog.open && !busy) followQueued()
})

async function refresh() {
  if (busy) return
  stopWatch()
  busy = true
  controls()
  try {
    await read(null)
    followQueued()
    message(state.fault ? 'Cue storage needs USB review. No changes allowed.' : '', state.fault)
  } catch {
    stale = true
    message('Gateway unavailable. Check Ethernet and refresh.', true)
  } finally { busy = false; controls() }
}

function choose(id, list, current) {
  const select = el(id)
  select.replaceChildren(new Option('None', '0'))
  for (const [index, title] of list) select.add(new Option(title, String(index)))
  select.value = String(current || 0)
  select.disabled = !list.length
}

// One row owns one controller's complete operation. Never carry a filename
// over to a different MAC or reuse a second controller's catalogue.
const cards = () => Array.from(el('actions').children)
const field = (card, key) => card.querySelector('[data-key="' + key + '"]')
const targets = () => [{mac:state.profile.mac, ip:state.profile.target, name:state.primaryName || 'Main PixLite'}, ...(state.peers || [])]
const rowsFor = c => c.actions || [{mac:state.profile.mac,action:c.action}]
function targetName(mac) {
  const device = targets().find(p => p.mac === mac)
  return device ? cueTargetLabel(device) : mac
}

function describeRows(c) {
  return rowsFor(c).map(r => targetName(r.mac) + ' · ' + actionDescription(r.action) +
    (r.result ? ' · ' + r.result : '')).join('\n')
}

function option(value, name, selected) {
  const node = new Option(name, value)
  if (value === selected) node.defaultSelected = true
  return node.outerHTML
}

function updateTargets() {
  const all = cards()
  // Rows append in order. Promote the next row if the first was removed.
  if (all.length && !field(all[0],'controller').id)
    for (const node of all[0].querySelectorAll('[data-key]')) node.id = node.dataset.key
  const used = all.map(card => field(card,'controller').value)
  for (const card of all) {
    const select = field(card,'controller')
    // Repeated controls belong to a named group, including after retargeting.
    card.setAttribute('aria-label', select.selectedOptions[0].textContent)
    const missing = !targets().some(p => p.mac === select.value)
    select.setCustomValidity(missing ? 'Choose a saved PixLite or remove this action.' : '')
    for (const item of select.options) item.disabled = !targets().some(p => p.mac === item.value) ||
      (item.value !== select.value && used.includes(item.value))
    field(card,'drop').hidden = field(card,'copy').hidden = all.length === 1
    if (!busy && !field(card,'copyPanel').hidden) copyPanel(card)
    for (const node of card.querySelectorAll('button,select[data-key="controller"]'))
      node.disabled = busy || stale || (node.dataset.key === 'browse' && (missing || !state.clock))
  }
  const remaining = targets().filter(t => !used.includes(t.mac))
  const room = (state.extraFree ?? 0) + (editing?.actions?.length || 1) - all.length
  const missing = used.some(mac => !targets().some(t => t.mac === mac))
  el('more-targets').hidden = !remaining.length
  addTarget.disabled = busy || stale || missing || !remaining.length || room < 1
  addTarget.innerHTML = option('','Choose controller','') + cueTargetOptions(remaining,'',option) +
    (remaining.length > 1 && remaining.length <= room ? option('all','All remaining ('+remaining.length+')','') : '')
  el('capacity').textContent = !remaining.length || missing ? '' : room < 1 ?
    'No extra actions left. Remove one from another cue first.' :
    'Copies the first action. Choose files separately.'
}

// Save reads the manual field. Show that exact value even if it isn't
// listed, without adding it to the catalogue or another controller's row.
function syncPicker(get) {
  const pick = get('pick'), file = get('file').value
  pick.querySelector('[data-manual]')?.remove()
  pick.value = file
  if (file && !pick.value) {
    const custom = new Option(file + ' (manual)', file, false, true)
    custom.dataset.manual = ''
    pick.add(custom)
  }
  get('choices').hidden = pick.options.length === 1
}

function showFiles(card, snapshot) {
  const get = key => field(card,key)
  if (snapshot.media === 'ready' && snapshot.mediaMac === get('controller').value)
    catalogues.set(card,snapshot.files || [])
  const files = snapshot.mediaMac === get('controller').value ? snapshot.files || [] : []
  // Keep the saved choice separate from any edits made during discovery.
  get('pick').innerHTML = cueMediaOptions(files, get('file').defaultValue, option, 'Choose media',
    name => name + ' (saved selection)', name => cueFileName(name) + (name.endsWith('.pl') ? ' (playlist)' : ' (scene)'))
  syncPicker(get)
  get('manual').open = get('choices').hidden || document.activeElement === get('file')
  get('catalogue').textContent = !state.clock ? 'Waiting for site time.' :
    snapshot.media === 'ready' && snapshot.mediaMac === get('controller').value && !files.length ? 'No visible files.' : ''
}

// A catalogue belongs to one controller in this draft. Never borrow
// options from another row, including during a failed catalogue refresh.
const catalogues = new WeakMap()
function copyPanel(source) {
  const tray = field(source,'copyPanel')
  tray.hidden = !tray.hidden
  field(source,'copy').setAttribute('aria-expanded', String(!tray.hidden))
  tray.replaceChildren()
  if (tray.hidden) return
  const list = (title, entries) => {
    const group = document.createElement('div')
    const heading = document.createElement('strong')
    heading.textContent = title
    group.append(heading)
    tray.append(group)
    const checks = []
    for (const text of ['Select all',...entries]) {
      const label = document.createElement('label'), box = document.createElement('input')
      box.type = 'checkbox'
      label.append(box, text)
      group.append(label)
      checks.push(box)
    }
    const all = checks.shift()
    all.onchange = () => { for (const c of checks) c.checked = all.checked }
    for (const c of checks) c.onchange = () => {
      all.checked = checks.every(x => x.checked)
      all.indeterminate = !all.checked && checks.some(x => x.checked)
    }
    return checks
  }
  const settings = list('Settings',['Playback and repeat','Intensity','Fade times'])
  const others = cards().filter(c => c !== source)
  const chosen = list('Copy to',others.map(c => field(c,'controller').selectedOptions[0].textContent))
  const apply = document.createElement('button')
  apply.type = 'button'
  apply.textContent = 'Apply to rows'
  apply.onclick = async () => {
    if (busy || stale) return
    const [playback,intensity,fades] = settings.map(c => c.checked)
    const destinations = others.filter((c,i)=>chosen[i].checked)
    if (!(playback || intensity || fades) || !destinations.length)
      return message('Choose settings and at least one PixLite.',true)
    const readAction = card => {
      for (const node of card.querySelectorAll('input[type=number]:enabled'))
        if (!node.reportValidity()) throw Error('Check the highlighted value.')
      const action = actionFor(card,true).action
      if (action.kind === 'file') action.file = field(card,'file').value
      return action
    }
    let from, before
    try {
      from = readAction(source)
      if (playback && from.kind === 'file') actionFor(source)
      before = destinations.map(readAction)
    } catch (err) { return message(err.message,true) }
    // Keep the old rows until every lookup finishes. A changed gateway
    // revision must leave the draft untouched.
    const pending = []
    for (const [i,card] of destinations.entries()) {
      const mac = field(card,'controller').value
      if (playback && from.kind === 'file' && state.clock && !catalogues.has(card)) {
        el('draft').inert = true
        message('Checking ' + targetName(mac) + '…')
        try { await browse(card) } finally { el('draft').inert = false }
        if (stale || !dialog.open) return
      }
      pending.push([card,mac,cueCopySettings(from,before[i],{playback,intensity,fades},catalogues.get(card))])
    }
    let skipped = 0
    for (const [card,mac,result] of pending) {
      const fresh = addAction(mac,result.action)
      card.replaceWith(fresh)
      if (catalogues.has(card)) showFiles(fresh,{mediaMac:mac,media:'ready',files:catalogues.get(card)})
      if (result.skipped) {
        skipped++
        field(fresh,'copyResult').textContent = ({
          unavailable:'Playback kept. Find files to check this PixLite.',
          missing:'Playback kept. No matching scene or playlist.',
          duplicate:'Playback kept. Multiple matches. Choose a file.',
          empty:'Settings kept. This row needs an action.'
        })[result.skipped]
      }
    }
    updateTargets()
    message(skipped ? 'Check ' + skipped + ' unchanged selections.' : 'Settings copied. Save the cue to keep changes.')
    field(source,'copy').focus()
  }
  tray.append(apply)
}

function addAction(mac, a) {
  const card = el('template').content.firstElementChild.cloneNode(true)
  const get = key => field(card,key)
  const labels = ['Cue action','Scene or playlist','Return to Live','Blank output',null,'Leave playback as is']
  const choices = cueTargetOptions(targets(), mac, option, 'Unavailable · ' + mac)
  get('selectors').innerHTML = cueSelect('controller','Playback target',choices) + cueActionSelect('',a.kind,option,labels)
  get('repeat').innerHTML = cueRepeatSelect('',!!a.loop,option,['Repeat','Loop until stopped','Play once'])
  get('choices').innerHTML = cueSelect('file','Scene or playlist','')
  for (const [name,key] of Object.entries({controller:'controller',kind:'kind',repeat:'loop',file:'pick'}))
    card.querySelector('[data-field="profile-playback-'+name+'"]').dataset.key = key
  el('actions').append(card)
  get('fade').value = (a.fadeMs || 0)/1000
  get('file').defaultValue = a.file || ''
  get('file').oninvalid = () => { get('manual').open = true }
  get('level').value = a.intensity?.kind || ''
  get('percent').value = a.intensity?.percent ?? 100
  get('duration').value = (a.intensity?.fadeMs || 0)/1000
  function toggle(key, visible) {
    get(key).hidden = !visible
    for (const input of get(key).querySelectorAll('input,select')) input.disabled = !visible
  }
  function update() {
    const only = get('kind').value === 'intensity'
    toggle('media', get('kind').value === 'file')
    toggle('fade-row', !only)
    get('level').options[0].disabled = only
    if (only && !get('level').value) get('level').value = 'set'
    toggle('adjust', get('level').value === 'set')
  }
  get('copy').onclick = () => copyPanel(card)
  get('controller').onchange = () => {
    catalogues.delete(card)
    get('copyResult').textContent = ''
    get('file').defaultValue = get('file').value = ''
    showFiles(card, state)
    updateTargets()
  }
  get('drop').onclick = () => {
    const next = card.nextElementSibling || card.previousElementSibling
    if (!next) return
    card.remove()
    updateTargets()
    field(next,'controller').focus()
  }
  get('pick').onchange = () => {
    get('file').value = get('pick').value
    syncPicker(get)
  }
  get('file').oninput = () => syncPicker(get)
  get('browse').onclick = () => { catalogues.delete(card); return browse(card) }
  get('kind').onchange = get('level').onchange = update
  showFiles(card, state)
  update()
  updateTargets()
  return card
}

// Use the same labelled selector as the panel. Never choose a controller
// implicitly or reuse a filename just because two catalogues look alike.
el('more-targets').innerHTML = cueSelect('add','Add PixLite','')
const addTarget = el('more-targets').querySelector('select')
addTarget.id = 'add-target'
addTarget.onchange = () => {
  const selected = addTarget.value
  addTarget.value = ''
  if (addTarget.disabled || !selected) return
  const rows = cards()
  const chosen = targets().filter(t => (selected === 'all' || selected === t.mac) &&
    !rows.some(card => field(card,'controller').value === t.mac))
  for (const input of rows[0].querySelectorAll('input[type=number]:enabled'))
    if (!input.reportValidity()) return
  // Duplicate only settings. Each new row remains independent from here.
  const {action} = actionFor(rows[0],true)
  const added = chosen.map(t => addAction(t.mac,action))
  if (added.length) field(added[0],'controller').focus()
}


// Names are local to this gateway. Keep the MAC visible while editing
// so identical controller models can be distinguished even after DHCP.
function rename(target) {
  stopWatch()
  renaming = target
  el('actions').replaceChildren()
  el('cue-options').hidden = el('remove').hidden = true
  el('title').textContent = 'Rename PixLite'
  el('name-label').textContent = 'Name on this gateway'
  el('label').value = target.name
  el('save').textContent = 'Save name'
  el('help').textContent = target.ip + ' · ' + target.mac
  el('error').textContent = ''
  dialog.showModal()
  el('label').select()
}

function edit(c = { id:0, action:{kind:'live'} }) {
  stopWatch()
  renaming = null
  el('cue-options').hidden = false
  el('name-label').textContent = 'Cue name'
  el('save').textContent = 'Save cue'
  editing = c
  const {profile:p, cues} = state
  const others = cues.filter(item => item.id !== c.id)
  const osc = [], buttons = []
  if (p.osc) for (let n=1; n<=32; ++n) {
    if ((n <= 3 && p[gestureNames[n-1]]) || others.some(item => item.osc === n)) continue
    osc.push([n, '/pixlite/cue/' + n])
  }
  for (const [i, input] of (p.inputs || []).entries()) {
    if (!input.a && p.devices[input.d].id !== p.button && !others.some(item => item.input === i+1))
      buttons.push([i+1, press(p, input)])
  }
  choose('osc', osc, c.osc)
  choose('input', buttons, c.input)
  el('title').textContent = c.id ? 'Edit cue' : 'New cue'
  el('remove').hidden = !c.id
  el('label').value = c.n || ''
  el('actions').replaceChildren()
  for (const row of rowsFor(c)) addAction(row.mac,row.action)
  el('help').textContent = 'Only free inputs are listed. Saving does not run the cue.'
  el('error').textContent = ''
  dialog.showModal()
  el('label').focus()
}

async function browse(card) {
  const mac = field(card,'controller').value
  const get = key => field(card,key)
  if (busy || stale) return
  busy = true
  controls()
  const {session, generation, revision} = state
  // Keep the current selection visible if lookup times out or fails.
  get('catalogue').textContent = 'Checking the saved PixLite…'
  try {
    const start = await fetch('/api', {method:'POST', headers:{'Content-Type':'application/json','X-Gateway':'1'},
      body: JSON.stringify({op:'media',id:0,session,generation,revision,mac}), signal:AbortSignal.timeout(8000)})
    if (start.status === 409) {
      get('catalogue').textContent = ''
      return conflict()
    }
    if (start.status !== 202) throw Error()
    // Poll only the read route. Never repeat a command on a lost response.
    for (let i=0; i<15; ++i) {
      await new Promise(resolve => setTimeout(resolve, 800))
      const reply = await fetch('/api', {cache:'no-store',signal:AbortSignal.timeout(5000)})
      if (!reply.ok) throw Error()
      const snapshot = await reply.json()
      if (!matches(snapshot,state)) {
        get('catalogue').textContent = ''
        return conflict()
      }
      if (snapshot.media === 'pending') continue
      if (snapshot.media !== 'ready' || snapshot.mediaMac !== mac) throw Error()
      state = snapshot
      return showFiles(card,snapshot)
    }
    throw Error()
  } catch {
    get('catalogue').textContent = 'Could not read files. Check the PixLite or enter the filename.'
  } finally { busy = false; controls() }
}

function actionFor(card, copy = false) {
  const get = key => field(card,key)
  const action = { kind: get('kind').value }
  if (action.kind === 'file') {
    if (!copy) {
      action.file = get('file').value
      if (bytes(action.file)>63 || !/^[^"/\\:*?<>|]+\.(scn|pl)$/.test(action.file)) throw Error('Use a .scn or .pl filename up to 63 UTF-8 bytes.')
    }
    action.loop = get('loop').value === 'loop'
  }
  if (action.kind !== 'intensity') action.fadeMs = Math.round(+get('fade').value*1000)
  const level = get('level').value
  if (level) action.intensity = level === 'release' ? {kind:level} :
    {kind:level, percent:+get('percent').value, fadeMs:Math.round(+get('duration').value*1000)}
  return {mac:get('controller').value,action}
}

function fields() {
  const n = el('label').value.trim()
  if (!n || bytes(n) > 24) throw Error('Enter a name up to 24 UTF-8 bytes.')
  const actions = cards().map(card => actionFor(card))
  if (actions.some(a => !targets().some(p => p.mac === a.mac))) throw Error('Choose a saved PixLite.')
  if (new Set(actions.map(a => a.mac)).size !== actions.length) throw Error('Use each PixLite once.')
  return {n, actions, input:+el('input').value, osc:+el('osc').value}
}

async function submit(op, c) {
  if (busy || stale || state.fault) return
  stopWatch()
  const {session, generation, revision} = state
  const body = {op, id:c.id, session, generation, revision}
  if (op === 'rename') {
    const n = el('label').value.trim()
    if (!n || bytes(n)>24 || /[\x00-\x1f\x7f{}\[\]]/.test(n))
      return message('Use up to 24 UTF-8 bytes. Avoid brackets and braces.', true)
    if (n === renaming.name) return dialog.close()
    Object.assign(body, {mac:renaming.mac, previous:renaming.name, n})
  }
  if (op === 'save') {
    try { Object.assign(body, fields()) } catch (e) { message(e.message, true); return }
  }
  busy = true
  controls()
  try {
    const response = await fetch('/api', {method:'POST', headers:{'Content-Type':'application/json','X-Gateway':'1'},
      body:JSON.stringify(body), signal:AbortSignal.timeout(10000)})
    if (op === 'run' && response.status === 503) {
      return message('Gateway busy. Cue not queued.', true)
    }
    if (response.status === 507) return message('Storage full. Your saved cues are unchanged.', true)
    if (op === 'rename' && response.status === 400) return message('Check the PixLite name.', true)
    if (response.status === 400) return message('Check the cue, filename and input assignments.', true)
    if (response.status === 409) return conflict()
    if (op === 'run' && response.status === 202) {
      message('')
      await read()
      return
    }
    if (op === 'run' || response.status !== 200) throw Error()
    if (op === 'rename') {
      // Cosmetic edits keep the active run and cue revision. Require the
      // exact label back from the same MAC before reporting success.
      await read()
      if (!targets().some(t => t.mac === body.mac && t.name === body.n)) return conflict()
      dialog.close()
      message('Name saved.')
      return
    }
    await read({session,generation:generation+1,revision:revision+1})
    dialog.close()
    message(op === 'remove' ? 'Cue deleted.' : 'Cue saved.')
  } catch {
    stale = true
    message('Result unknown. Refresh to check. No automatic retry.', true)
  } finally {
    busy = false
    controls()
    // Rejection of a second Run does not cancel the earlier cue's result.
    if (op === 'run') followQueued()
  }
}

el('editor').onsubmit = event => {
  event.preventDefault()
  if (renaming) submit('rename', {id:0})
  else submit('save', editing)
}
el('remove').onclick = () => { if (confirm('Delete ' + editing.n + ' and unlink its inputs?')) submit('remove', editing) }
dialog.onclose = () => {
  if (!stale) return followQueued()
  // The alert inside the closed dialog is no longer visible.
  message('Refresh to check settings before continuing.', true)
  el('refresh').focus()
}
dialog.oncancel = event => { if (busy) event.preventDefault() }
el('cancel').onclick = () => dialog.close()
el('add').onclick = () => edit()
el('refresh').onclick = refresh
refresh()
