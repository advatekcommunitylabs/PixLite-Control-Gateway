import assert from 'node:assert/strict'
import test from 'node:test'
import { GatewayUsb, createSetupBackup, gatewayReply, ikeaModel, operatorToken, profilePayload, readSetupBackup, validateProfile, validGatewayName, validSiteTime } from '../sonoff-usb.mjs'

test('the additional controller list retains only bounded public identities', () => {
  const parse = peers => gatewayReply('PixLitePeers ' + JSON.stringify({peers}))
  const west = {name:'West',mac:'020000000001',ip:'192.0.2.21'}
  const east = {name:'East',mac:'020000000002',ip:'192.0.2.22'}
  const gallery = {name:'Gallery',mac:'020000000003',ip:'192.0.2.23'}
  assert.deepEqual(parse([{...west,token:'fixture'},east,gallery]),{command:'Peers',value:[west,east,gallery]})
  assert.equal(parse([east,{...west,mac:east.mac}]),null)
  const peers = Array.from({length:16}, (_,i) => ({
    name:'Room '+i,mac:'0200000000'+String(i+1).padStart(2,'0'),ip:'192.0.2.'+(21+i)
  }))
  assert.deepEqual(parse(peers.slice(0,15)),{command:'Peers',value:peers.slice(0,15)})
  assert.equal(parse(peers),null)
  assert.equal(parse([east,{...west,ip:east.ip}]),null)
  assert.equal(parse([{...west,name:'x'.repeat(25)}]),null)
  assert.equal(parse([{...west,mac:'000000000000'}]),null)
  assert.equal(parse([{...west,ip:'192.0.2.256'}]),null)
  assert.equal(gatewayReply('PixLitePeer '+JSON.stringify({...west,token:'fixture'})),null)
  assert.deepEqual(gatewayReply('PixLiteStatus Check individual PixLite results'),
    {command:'Status',value:'Check individual PixLite results'})
})

const original = {
  target: '192.0.2.42', mac: '00:11:22:33:44:55', button: '0x00124b0001234567',
  single: { kind: 'file', file: 'Café 🌈.scn', loop: true }, double: { kind: 'blank' }, long: { kind: '' },
  osc: { sender: '192.0.2.5', port: '9000' },
}

test('normalizes hardware addresses and preserves the exact Unicode media name', async () => {
  const { profile, errors } = validateProfile(original)
  assert.deepEqual(errors, {})
  assert.deepEqual(profile, {
    target: '192.0.2.42', mac: '001122334455', button: '00124B0001234567',
    single: original.single, double: { kind: 'blank' }, osc: { sender: '192.0.2.5', port: 9000 },
  })
  const token = await operatorToken('abc')
  assert.equal(token, 'ungWv48Bz-pBQUDeXa4iI7ADYaOWF3qctBD_YfIAFa0')
  const payload = profilePayload(profile, token)
  assert.match(payload, /Caf\\u00e9 \\ud83c\\udf08\.scn/)
  assert.deepEqual(JSON.parse(payload), { ...profile, token })
})

test('rejects invalid network fields, media paths or oversized profiles', () => {
  const { errors } = validateProfile({
    ...original, target: '192.0.02.42', mac: '00-11:22-33-44-55', button: '0000000000000000',
    single: { kind: 'file', file: '../escape.scn' }, long: { kind: 'file', file: 'é'.repeat(30) + '.scn' },
    osc: { sender: '0.0.0.0', port: '9e3' },
  })
  assert.deepEqual(Object.keys(errors), ['target', 'mac', 'button', 'single-file', 'long-file', 'osc-sender', 'osc-port'])
  assert.throws(() => profilePayload({ file: 'é'.repeat(80) }, 'A'.repeat(43)), RangeError)
})

test('OSC can be commissioned without a Zigbee device', () => {
  const { profile, errors } = validateProfile({ ...original, button: '' })
  assert.deepEqual(errors, {})
  assert.equal('button' in profile, false)
  assert.deepEqual(profile.osc, { sender: '192.0.2.5', port: 9000 })
  assert.ok(validateProfile({ ...original, button: '', osc: null }).errors.button)
})

test('round-trips playback with intensity, a double-tap fade, and a release on firmware v2', () => {
  const values = {
    ...original, actionVersion: 2,
    single: { ...original.single, fadeMs: 500, intensity: { kind: 'set', percent: 45 } },
    onTwice: { kind: 'intensity', intensity: { kind: 'set', percent: 20, fadeMs: 1500 } },
    offTwice: { kind: 'intensity', intensity: { kind: 'release' } },
  }
  const { profile, errors } = validateProfile(values)
  assert.deepEqual(errors, {})
  const payload = JSON.parse(profilePayload(profile))
  assert.deepEqual(payload.single, values.single)
  assert.deepEqual(payload.onTwice, values.onTwice)
  assert.deepEqual(payload.offTwice, values.offTwice)
  const message = settings => gatewayReply(`PixLiteProfile ${JSON.stringify(settings)}`)
  delete payload.actionVersion
  assert.equal(message({ profile: payload, siteTimeReady: true }), null)
  assert.deepEqual(message({ profile: payload, siteTimeReady: true, actionVersion: 2 }), {
    command: 'Profile', value: { profile: payload, siteTimeReady: true, actionVersion: 2 },
  })
})

test('requires valid intensity ranges and an assigned button for rocker doubles', () => {
  const { errors } = validateProfile({
    ...original, actionVersion: 2, button: '',
    single: { kind: 'live', fadeMs: 60001, intensity: { kind: 'set', percent: 20.5, fadeMs: -1 } },
    onTwice: { kind: 'blank' },
  })
  assert.deepEqual(Object.keys(errors), ['single-fade', 'single-percent', 'single-intensity-fade', 'onTwice-kind'])
  assert.ok(validateProfile({ ...original, single: { kind: 'live', intensity: { kind: 'release' } } }).errors['single-intensity'])
})

test('keeps the same learned command separate across paired devices', () => {
  const inputs = [
    { d: 0, n: 'Entry On', e: 0x01060100, a: { kind: 'live' } },
    { d: 1, n: 'Exit On', e: 0x01060100, a: { kind: 'blank' } },
  ]
  const devices = [{ id: '00124B0001234567', n: 'Entry' }, { id: '00124B0001234577', n: 'Exit' }]
  const values = { target: original.target, mac: original.mac, button: '', actionVersion: 2, learnVersion: 1, devices, inputs }
  const { profile, errors } = validateProfile(values)
  assert.deepEqual(errors, {})
  assert.deepEqual(profile.inputs, inputs)
  assert.deepEqual(profile.devices, devices)
  assert.ok(validateProfile({ ...values, inputs: [inputs[0], inputs[0]] }).errors.learned)
  assert.ok(validateProfile({ ...values, button: devices[0].id }).errors.learned)
  assert.ok(validateProfile({ ...values, inputs: [{ ...inputs[0], e: 0x01070100 }] }).errors.learned)
  const saved = { ...profile }
  delete saved.learnVersion
  delete saved.actionVersion
  const reply = gatewayReply(`PixLiteProfile ${JSON.stringify({ profile: saved, actionVersion: 2, learnVersion: 1, siteTimeReady: true })}`)
  assert.deepEqual(reply.value.profile, saved)
  assert.deepEqual(gatewayReply(`PixLiteLearn event:${0x01060100}`), { command: 'Learn', value: 0x01060100 })
  assert.equal(gatewayReply(`PixLiteLearn event:${0x01070100}`), null)
})

test('sends a large learned profile as one serial command with bounded chunks', async () => {
  let line = ''
  const { port, writes } = device((chunk, send) => {
    line += chunk
    if (line.endsWith('\n')) send('PixLiteConfig saved\r\n')
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  const payload = JSON.stringify({ learnVersion: 1, data: 'x'.repeat(950) })
  assert.equal(await usb.save(payload), 'saved')
  assert.ok(writes.length > 1 && writes.every(chunk => chunk.length <= 128))
  assert.equal(line, `PixLiteConfig ${payload}\n`)
  await usb.close()
})

test('matches exact acknowledgements with Tasmota timestamps and ignores echoed commands', () => {
  assert.deepEqual(gatewayReply('09:10:11.123-999/12 PixLiteStatus Waiting for site time'), { command: 'Status', value: 'Waiting for site time' })
  assert.deepEqual(gatewayReply('09:10:11.123 PixLiteConfig rejected'), { command: 'Config', value: 'rejected' })
  assert.equal(gatewayReply('09:10:11.123 CMD: PixLiteStatus Configured'), null)
  assert.equal(gatewayReply('PixLiteConfig {"token":"private"}'), null)
  assert.equal(gatewayReply('PixLiteStatus unknown output'), null)
})

function device(respond) {
  const writes = []
  const encoder = new TextEncoder()
  const decoder = new TextDecoder()
  let reader
  const port = {
    async open(options) { assert.deepEqual(options, { baudRate: 115200 }) },
    async setSignals(signals) { assert.deepEqual(signals, { dataTerminalReady: false, requestToSend: false }) },
    readable: new ReadableStream({ start(controller) { reader = controller } }),
    writable: new WritableStream({ write(bytes) {
      const command = decoder.decode(bytes)
      writes.push(command)
      respond(command, part => reader.enqueue(encoder.encode(part)))
    } }),
    async close() { assert.equal(this.readable.locked || this.writable.locked, false) },
  }
  return { port, writes, loseConnection: () => reader.error(new Error('USB removed')) }
}

test('requires an explicit USB command to permit Assistant IP changes', async () => {
  const replies = new Map([['PixLiteAssistant\n', '0'], ['PixLiteAssistant 1\n', '300'], ['PixLiteAssistant 0\n', '0']])
  const { port, writes } = device((command, send) => send(`PixLiteAssistant ${replies.get(command)}\r\n`))
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.equal(await usb.assistantStatus(), 0)
  assert.equal(await usb.setAssistantIp(true), 300)
  assert.equal(await usb.setAssistantIp(false), 0)
  assert.deepEqual(writes, [...replies.keys()])
  assert.equal(gatewayReply('PixLiteAssistant 301'), null)
  assert.deepEqual(gatewayReply('PixLiteAssistant ethernet'), { command: 'Assistant', value: null })
  await usb.close()
})

test('writes one validated device tag and controls discovery sharing independently', async () => {
  const { port, writes } = device((command, send) => {
    const shared = command === 'PixLiteAssistantTags 1\n'
    send(`PixLiteAssistantTags ${JSON.stringify({ shared, tags: [{ name: 'Entrée', type: 'Zone' }] })}\r\n`)
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.equal((await usb.assistantTags()).shared, false)
  assert.throws(() => usb.editAssistantTag(0, { name: 'á'.repeat(16), type: '' }), RangeError)
  assert.throws(() => usb.editAssistantTag(0, { name: 'Lobby', type: 'sYsTeM' }), RangeError)
  assert.throws(() => usb.editAssistantTag(10, { name: 'Lobby', type: '' }), RangeError)
  assert.equal((await usb.editAssistantTag(0, { name: 'Entrée', type: 'Zone' })).tags[0].name, 'Entrée')
  assert.equal((await usb.shareAssistantTags(true)).shared, true)
  await usb.editAssistantTag(0)
  assert.deepEqual(writes, ['PixLiteAssistantTags\n', 'PixLiteAssistantTag {"index":0,"name":"Entr\\u00e9e","type":"Zone"}\n',
    'PixLiteAssistantTags 1\n', 'PixLiteAssistantTag {"index":0}\n'])
  assert.equal(gatewayReply('PixLiteAssistantTags {"shared":true,"tags":[{"name":"","type":"Zone"}]}'), null)
  await usb.close()
})

test('reads saved cues without returning credentials and clears an acknowledged setup', async () => {
  const profile = {
    target: '192.0.2.42', mac: '02aabbccddee', button: '00124b0001234567',
    single: { kind: 'file', file: 'Café.scn', loop: true }, double: { kind: 'blank' },
  }
  const { port, writes } = device((command, send) => {
    if (command === 'PixLiteProfile\n') {
      send(`PixLiteProfile ${JSON.stringify({ profile: { ...profile, token: 'unexpected' }, siteTimeReady: true })}\r\n`)
    } else if (command === 'NtpServer1\n') {
      send('RSL: RESULT = {"NtpServer1":"192.0.2.42"}\r\n')
    } else if (command === 'PixLiteProfileClear\n') {
      send('PixLiteProfileClear cleared\r\n')
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.deepEqual(await usb.readProfile(), { profile: { ...profile, mac: '02AABBCCDDEE', button: '00124B0001234567' }, siteTimeReady: true })
  assert.equal(await usb.readSiteTime(), '192.0.2.42')
  assert.equal(await usb.clearProfile(), 'cleared')
  assert.deepEqual(writes, ['PixLiteProfile\n', 'NtpServer1\n', 'PixLiteProfileClear\n'])
  assert.deepEqual(gatewayReply('PixLiteProfile {"profile":null,"siteTimeReady":false}'), {
    command: 'Profile', value: { profile: null, siteTimeReady: false },
  })
  assert.deepEqual(gatewayReply('PixLiteProfile {"profile":null,"siteTimeReady":false,"oscVersion":1}'), {
    command: 'Profile', value: { profile: null, siteTimeReady: false, oscVersion: 1 },
  })
  const malformed = { profile: { ...profile, single: { kind: 'file', file: '../../missing.scn', loop: true } }, siteTimeReady: true }
  assert.equal(gatewayReply(`PixLiteProfile ${JSON.stringify(malformed)}`), null)
  await usb.close()
})

test('high Zigbee endpoints retain unsigned event IDs through USB and backup', () => {
  for (const [endpoint,e] of [[127,2131099904],[128,2147877120],[240,4026925312]]) {
    const profile = {target:'192.0.2.42',mac:'02AABBCCDDEE',
      devices:[{id:'00124B0001234567',n:'Rocker'}],inputs:[{d:0,e,n:'On'}]}
    const response = gatewayReply('PixLiteProfile ' + JSON.stringify({
      profile,siteTimeReady:true,actionVersion:2,learnVersion:1,
    }))
    assert.deepEqual(response.value.profile,profile)
    const backup = createSetupBackup({profile:response.value.profile})
    assert.equal(backup.settings.cues.zigbee.devices[0].states[0].event.endpoint,endpoint)
    assert.deepEqual(readSetupBackup(JSON.parse(JSON.stringify(backup))).profile,profile)
  }
})

test('round-trips a redacted backup with learned devices, actions, time and tags', () => {
  const profile = {
    target: '192.0.2.42', mac: '02AABBCCDDEE', osc: { sender: '192.0.2.5', port: 9000 },
    devices: [{ id: '00124B0001234567', n: 'Lobby switch' }],
    inputs: [{ d: 0, e: 0x01060100, n: 'On', a: { kind: 'file', file: 'Café 🌈.scn', loop: true,
      fadeMs: 450, intensity: { kind: 'set', percent: 70, fadeMs: 800 } } }],
  }
  const timeServer = 'time.site.example'
  const assistantTags = { shared: false, tags: [{ name: 'Entrée', type: 'Zone' }] }
  const backup = createSetupBackup({ profile: { ...profile, token: 'private' }, timeServer, assistantTags,
    password: 'private', network: { staticIp: 'private' }, pairingKey: 'private', assistantUnlock: true })
  assert.deepEqual(backup.device, { boardId: 'sonoff-dongle-m-mg24' })
  assert.deepEqual(backup.settings.cues.pixlite, { ipv4: profile.target, mac: profile.mac })
  assert.deepEqual(backup.settings.cues.zigbee.devices[0], {
    name: 'Lobby switch', ieeeAddress: profile.devices[0].id,
    states: [{ name: 'On', event: { endpoint: 1, cluster: 6, command: 1, mode: 0 }, action: profile.inputs[0].a }],
  })
  assert.doesNotMatch(JSON.stringify(backup), /private|unlock|token|password/i)
  assert.deepEqual(readSetupBackup(JSON.parse(JSON.stringify(backup))), { profile, timeServer, assistantTags })
  assert.throws(() => readSetupBackup(backup, { actionVersion: 2 }), /firmware cannot use/)
  assert.throws(() => readSetupBackup({ ...backup, device: { boardId: 'portworld-yc-sm43p-395hsd' } }), /supported configuration/)
  assert.throws(() => readSetupBackup({ ...backup, version: 2 }), /supported configuration/)
  assert.throws(() => readSetupBackup({ ...backup, settings: { ...backup.settings, siteTimeServer: 'x\nRestart 1' } }), /invalid site time/)
  assert.throws(() => createSetupBackup({ profile: null, assistantTags: { shared: true,
    tags: [{ name: 'Lobby' }, { name: 'Lobby', type: '' }] } }), /invalid Assistant tags/)
  assert.deepEqual(readSetupBackup(createSetupBackup({ profile: null, timeServer }), {}), { profile: null, timeServer })
})

test('restores Assistant tags in order and stops after an unconfirmed change', async () => {
  for (const rejectRemoval of [false, true]) {
    const state = { shared: true, tags: [{ name: 'Keep' }, { name: 'Old' }] }
    const expected = { shared: true, tags: [{ name: 'Keep' }, { name: 'New', type: 'Zone' }] }
    const { port, writes } = device((command, send) => {
      if (command.startsWith('PixLiteAssistantTag ')) {
        const { index, name, type } = JSON.parse(command.slice('PixLiteAssistantTag '.length))
        if (!name && rejectRemoval) {
          send('PixLiteAssistantTags rejected\r\n')
          return
        }
        state.tags.splice(index, 1, ...(name ? [{ name, type }] : []))
      } else if (command === 'PixLiteAssistantTags 0\n' || command === 'PixLiteAssistantTags 1\n') {
        state.shared = command.endsWith('1\n')
      }
      send(`PixLiteAssistantTags ${JSON.stringify(state)}\r\n`)
    })
    const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
    await usb.open()
    const restore = usb.restoreAssistantTags(expected)
    const prefix = ['PixLiteAssistantTags\n', 'PixLiteAssistantTags 0\n', 'PixLiteAssistantTag {"index":1}\n']
    if (rejectRemoval) {
      await assert.rejects(restore, /could not be confirmed/)
      assert.equal(state.shared, false)
      assert.deepEqual(writes, prefix)
    } else {
      assert.deepEqual(await restore, expected)
      assert.deepEqual(writes, [...prefix, 'PixLiteAssistantTag {"index":1,"name":"New","type":"Zone"}\n', 'PixLiteAssistantTags 1\n'])
    }
    await usb.close()
  }
})

test('can edit cues and request media without transmitting a replacement Operator token', async () => {
  const { port, writes } = device((command, send) => {
    if (command.startsWith('PixLiteConfig ')) send('PixLiteConfig saved\r\n')
    if (command.startsWith('PixLiteMedia ')) send('PixLiteBrowseStart queued\r\n')
    if (command === 'PixLiteBrowse 0\n') send('PixLiteBrowse {"index":0,"state":"complete"}\r\n')
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  const profile = { target: '192.0.2.42', mac: '02AABBCCDDEE', button: '00124B0001234567', double: { kind: 'blank' } }
  await usb.open()
  assert.equal(await usb.save(profilePayload(profile)), 'saved')
  assert.deepEqual(await usb.loadMedia(profile.target, profile.mac), [])
  assert.deepEqual(writes, [
    `PixLiteConfig ${JSON.stringify(profile)}\n`,
    'PixLiteMedia {"ip":"192.0.2.42","mac":"02AABBCCDDEE"}\n', 'PixLiteBrowse 0\n',
  ])
  await usb.close()
})

test('reassembles split lines and discards oversized output and echoes', async () => {
  const { port, writes } = device((command, send) => {
    if (command === 'PixLiteStatus\n') {
      send('a'.repeat(2100) + 'PixLiteStatus Configured\r\n')
      send('12:30:01.001 PixLiteSta')
      send('tus Unconfigured\r')
      send('\n')
    } else {
      send(`09:00:17.123 ${command}`)
      send('09:00:17.124 PixLiteConfig saved\r\n')
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.equal(await usb.status(), 'Unconfigured')
  assert.equal(await usb.save('{}'), 'saved')
  assert.deepEqual(writes, ['PixLiteStatus\n', 'PixLiteConfig {}\n'])
  await usb.close()
})

test('reports USB loss and a missing acknowledgement without repeating the write', async () => {
  const { port, writes, loseConnection } = device(() => {})
  let losses = 0
  const usb = new GatewayUsb(port, () => losses++, 20)
  await usb.open()
  await assert.rejects(usb.save('{}'), /No USB reply/)
  const nextStatus = usb.status()
  loseConnection()
  await assert.rejects(nextStatus, /connection was lost/)
  assert.deepEqual(writes, ['PixLiteConfig {}\n', 'PixLiteStatus\n'])
  assert.equal(losses, 1)
  await usb.close()
})

test('the initial read-only USB probe waits for the gateway to boot', async () => {
  let attempts = 0
  const { port, writes } = device((command, send) => {
    assert.equal(command, 'PixLiteStatus\n')
    if (++attempts === 3) send('PixLiteStatus Unconfigured\r\n')
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'), 20)
  await usb.open()
  assert.equal(await usb.waitForStatus(), 'Unconfigured')
  assert.equal(writes.length, 3)
  await usb.close()
})

test('controller discovery and media browsing are read-only and scoped to the selected PixLite', async () => {
  const token = 'a'.repeat(43)
  const row = { ip: '192.0.2.44', mac: '02ABCDEF0001', name: 'Lobby A4-S' }
  let items = []
  let startPending = true
  const { port, writes } = device((command, send) => {
    function reply(index, state, value) { send(`12:30:01.001 PixLiteBrowse ${JSON.stringify({ index, state, value })}\r\n`) }
    if (command === 'PixLiteBrowseCapabilities\n') send('PixLiteBrowseCapabilities 1\r\n')
    else if (command === 'PixLiteScan\n') {
      items = [row, { ...row, ip: 'invalid' }]
      send('PixLiteBrowseStart queued\r\n')
    } else if (command.startsWith('PixLiteMedia ')) {
      assert.deepEqual(JSON.parse(command.slice(13)), { ip: row.ip, mac: row.mac, token })
      items = ['Welcome.scn', 'Café 🌈.pl', '../unsafe.scn', 'Welcome.scn']
      send('PixLiteBrowseStart queued\r\n')
    } else {
      const index = Number(/^PixLiteBrowse (\d+)\n$/.exec(command)[1])
      reply(index + 1, 'item', 'wrong request')
      if (startPending) { startPending = false; reply(index, 'pending') }
      else reply(index, items[index] === undefined ? 'complete' : 'item', items[index])
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.equal(await usb.browseCapabilities(), '1')
  assert.deepEqual(await usb.scanControllers(), [row])
  assert.deepEqual(await usb.loadMedia(row.ip, row.mac, token), ['Welcome.scn', 'Café 🌈.pl'])
  await assert.rejects(usb.loadMedia(row.ip, row.mac, 'invalid'), /Operator password/)
  assert.equal(writes.some(command => command.startsWith('PixLiteConfig')), false)
  await usb.close()
})

test('media browse reports missing site time without saving or repeating the request', async () => {
  const { port, writes } = device((command, send) => {
    if (command.startsWith('PixLiteMedia ')) send('PixLiteBrowseStart queued\r\n')
    else send('PixLiteBrowse {"index":0,"state":"time"}\r\n')
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  await assert.rejects(usb.loadMedia('192.0.2.44', '02ABCDEF0001', 'a'.repeat(43)), /site time/)
  assert.equal(writes.length, 2)
  await usb.close()
})

test('SHOWTime output reads only the selected PixLite and validates its snapshot', async () => {
  const target = { ip: '192.0.2.44', mac: '02ABCDEF0001' }
  const valid = { mode: 'playback', operation: 'File', file: 'Programme.pl', playlistItem: 'Welcome.scn', paused: false,
    live: 51, programmed: 153, override: true }
  let snapshot = valid
  const { port, writes } = device((command, send) => {
    if (command === 'PixLiteProfile\n') {
      send('PixLiteProfile {"profile":null,"siteTimeReady":true,"outputVersion":1}\r\n')
    } else if (command.startsWith('PixLiteOutput ')) {
      assert.deepEqual(JSON.parse(command.slice('PixLiteOutput '.length)), target)
      send('PixLiteBrowseStart queued\r\n')
    } else if (command === 'PixLiteBrowse 0\n') {
      send(`PixLiteBrowse ${JSON.stringify({ index: 0, state: 'item', value: snapshot })}\r\n`)
    } else if (command === 'PixLiteBrowse 1\n') {
      send('PixLiteBrowse {"index":1,"state":"complete"}\r\n')
    } else assert.fail('Unexpected command')
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.equal((await usb.readProfile()).outputVersion, 1)
  assert.deepEqual(await usb.readOutput(target.ip, target.mac), { ...valid, error: undefined })
  for (const patch of [{ mode: 'unknown' }, { programmed: 256 }, { file: '../Welcome.scn' }]) {
    snapshot = { ...valid, ...patch }
    await assert.rejects(usb.readOutput(target.ip, target.mac), /output reply could not be verified/)
  }
  await assert.rejects(usb.readOutput(target.ip, 'invalid'), /selected PixLite/)
  assert.equal(writes.filter(line => line.startsWith('PixLiteOutput ')).length, 4)
  await usb.close()
})

test('checks supported Zigbee roles before sending a mode change', async () => {
  const direct = { active: 'direct', available: ['direct'], state: 'ready' }
  const { port, writes } = device((command, send) => {
    assert.equal(command, 'PixLiteZigbeeMode\n')
    send(`PixLiteZigbeeMode ${JSON.stringify(direct)}\r\n`)
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  await assert.rejects(usb.switchZigbeeMode('hub'), /mode is unavailable/)
  assert.deepEqual(await usb.switchZigbeeMode('direct'), direct)
  assert.deepEqual(writes, ['PixLiteZigbeeMode\n', 'PixLiteZigbeeMode\n'])
  await usb.close()
})

test('sends one mode change and waits for the radio readback', async () => {
  const available = ['direct', 'hub']
  let reads = 0
  const { port, writes } = device((command, send) => {
    if (command === 'PixLiteZigbeeMode hub\n') send('PixLiteZigbeeModeSet accepted\r\n')
    else {
      assert.equal(command, 'PixLiteZigbeeMode\n')
      const state = [{ active: 'direct', state: 'ready' }, { active: null, state: 'switching' },
        { active: 'hub', state: 'ready' }][reads++]
      send(`PixLiteZigbeeMode ${JSON.stringify({ ...state, available })}\r\n`)
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.deepEqual(await usb.switchZigbeeMode('hub'), { active: 'hub', available, state: 'ready' })
  assert.deepEqual(writes, ['PixLiteZigbeeMode\n', 'PixLiteZigbeeMode hub\n', 'PixLiteZigbeeMode\n', 'PixLiteZigbeeMode\n'])
  assert.equal(gatewayReply('PixLiteZigbeeMode {"active":"hub","available":["direct"],"state":"ready"}'), null)
  await usb.close()
})

test('sends only validated site time, one-minute pairing and paired-device commands', async () => {
  const result = value => `08:56:05.327 RSL: RESULT = ${JSON.stringify(value)}\r\n`
  const { port, writes } = device((command, send) => {
    if (command === 'NtpServer1 time.site.example\n') {
      send(result({ NtpServer1: 'wrong.site.example' }))
      send(result({ NtpServer1: 'TIME.site.example' }))
    } else if (command === 'ZbPermitJoin 1\n') {
      send(result({ ZbPermitJoin: 'Done' }))
      send(result({ ZbState: { Status: 20 } }))
      send(result({ ZbState: { Status: 21 } }))
    } else if (command === 'ZbPermitJoin 0\n') {
      send(result({ ZbState: { Status: 20 } }))
    } else if (command === 'ZbStatus\n') {
      send(result({ ZbStatus1: [null, { Device: '0x0000' }, { Device: '0x1a2b' }, { Device: '0x1A2B' }, { Device: '0xABBA' }] }))
    } else if (command === 'ZbStatus2 0x1A2B\n') {
      send(result({ ZbStatus2: [{ Device: '0xFFFF', IEEEAddr: '0x1111111111111111' }] }))
      send(result({ ZbStatus2: [null, { Device: '0x0000', IEEEAddr: '0x1920020100000000' },
        { Device: '0x1a2b', IEEEAddr: '0x00124b0001234567', ModelId: ikeaModel }] }))
    } else if (command === 'ZbStatus2 0xABBA\n') {
      send(result({ ZbStatus: 'Unknown device' }))
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  for (const input of ['1', '0.0.0.0', '999.1.2.3', 'time\nZbPermitJoin 1', 'time;bad', '-hostname']) {
    assert.equal(validSiteTime(input), false)
    assert.throws(() => usb.setSiteTime(input))
  }
  assert.equal(await usb.setSiteTime('time.site.example'), 'TIME.site.example')
  assert.equal(await usb.permitJoin(true), true)
  assert.equal(await usb.permitJoin(false), false)
  assert.deepEqual(await usb.devices(), [{ ieee: '00124B0001234567', short: '0x1A2B', model: ikeaModel }])
  assert.deepEqual(writes, ['NtpServer1 time.site.example\n', 'ZbPermitJoin 1\n', 'ZbPermitJoin 0\n',
    'ZbStatus\n', 'ZbStatus2 0x1A2B\n', 'ZbStatus2 0xABBA\n'])
  await usb.close()
})

test('requires the E1743 capability reply and the selected device’s bind result', async () => {
  const { port, writes } = device((command, send) => {
    if (command === 'PixLiteCapabilities\n') {
      send('01:23:45.678 PixLiteCapabilities E1743\r\n')
    } else {
      send('RSL: RESULT = {"ZbBind":"Done"}\n')
      send('RSL: RESULT = {"ZbBind":{"Device":"0x1900","Status":0}}\n')
      send('RSL: RESULT = {"ZbBind":{"Device":"0x1AAB","Status":132}}\n')
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.equal(await usb.capabilities(), 'E1743')
  assert.throws(() => usb.bindOnOff('0x1ABC\nZbPermitJoin 1'))
  assert.deepEqual(await usb.bindOnOff('0x1AAB'), { device: '0x1AAB', status: 132 })
  assert.deepEqual(writes, ['PixLiteCapabilities\n', 'ZbBind {"Device":"0x1AAB","Endpoint":1,"Cluster":6}\n'])
  await usb.close()
})

test('keeps an announced device separate from devices ready to learn', () => {
  const devices = [
    { Device: '0x1A2B', IEEEAddr: '0x00124B0001234567', Endpoints: [] },
    { Device: '0x2B3C', IEEEAddr: '0x00124B0001234568', Endpoints: [1] },
  ]
  assert.deepEqual(gatewayReply(`RSL: RESULT = ${JSON.stringify({ ZbStatus2: devices })}`), {
    command: 'DeviceDetails',
    value: [
      { short: '0x1A2B', ieee: '00124B0001234567', model: '', interviewPending: true },
      { short: '0x2B3C', ieee: '00124B0001234568', model: '' },
    ],
  })
})

test('learn accepts only its exact serial acknowledgements and never saves a cue', async () => {
  const { port, writes } = device((command, send) => {
    if (command.startsWith('PixLiteLearnStart ')) {
      send(`08:56:04.123 CMD: ${command}`)
      send('08:56:04.124 PixLiteLearn single\r\n')
      send('08:56:04.125 PixLiteLearnStart armed\r\n')
    } else if (command === 'PixLiteLearn\n') {
      send('PixLiteLearnCancel cancelled\r\n')
      send('08:56:04.126 PixLiteLea')
      send('rn double\r\n')
    } else if (command === 'PixLiteLearnCancel\n') {
      send('PixLiteLearn waiting\r\n')
      send('PixLiteLearnCancel cancelled\r\n')
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('unexpected transport loss'))
  await usb.open()
  assert.throws(() => usb.startLearn('00124B0001234567\nPixLiteConfig {}'))
  assert.throws(() => usb.startLearn('0000000000000000'))
  assert.equal(gatewayReply('PixLiteLearn unsupported'), null)
  assert.equal(await usb.startLearn('00124B0001234567'), 'armed')
  assert.equal(await usb.learnProgress(), 'double')
  assert.equal(await usb.cancelLearn(), 'cancelled')
  assert.deepEqual(writes, ['PixLiteLearnStart 00124B0001234567\n', 'PixLiteLearn\n', 'PixLiteLearnCancel\n'])
  await usb.close()
})

test('gateway nickname is bounded, distinct from the target and safe on one serial line', () => {
  assert.equal(validGatewayName('A'.repeat(31)), true)
  for (const name of [undefined, 1, '', ' ', ' Hall', 'Hall ', 'Line\nPixLiteProfileClear', '\t', 'a\\b', 'a"b', 'A'.repeat(32)]) {
    assert.equal(validGatewayName(name), false)
  }
  assert.equal(gatewayReply('PixLiteStatus Queued').value, 'Queued')
  assert.equal(gatewayReply('PixLiteName saved'), null)
  assert.deepEqual(gatewayReply('PixLiteNameResult saved'), { command: 'NameResult', value: 'saved' })
  const state = gatewayReply('PixLiteProfile {"siteTimeReady":true,"profile":null,"gatewayName":"North Wing"}')
  assert.equal(state.value.gatewayName, 'North Wing')
  assert.equal(state.value.profile, null)
})

test('USB password setup transmits only a verifier and checks the reported enable state', async () => {
  const {createHash} = await import('node:crypto')
  const passwords = ['a'.repeat(15), 'pass phrase '.repeat(8)]
  const hashes = passwords.map(value => createHash('sha256').update('admin:PixLite Gateway:' + value).digest('hex'))
  let enabled = false
  const {port, writes} = device((line, send) => {
    if (line === 'PixLiteProfile\n') send('PixLiteProfile ' + JSON.stringify({siteTimeReady:true,profile:null,webEnabled:enabled}) + '\r\n')
    else {
      assert.ok(line === 'PixLiteWeb off\n' || line === 'PixLiteWeb ' + hashes.shift() + '\n')
      enabled = !line.includes(' off')
      send('PixLiteWebResult saved\r\n')
    }
  })
  const usb = new GatewayUsb(port, () => assert.fail('lost'))
  await usb.open()
  try {
    for (const invalid of ['a'.repeat(14), 'b'.repeat(97), ' '.repeat(15), 'c'.repeat(15)+'é', 'x'.repeat(15)+'\n'])
      await assert.rejects(usb.setWeb(invalid))
    assert.equal(writes.length, 0)
    for (const value of passwords) assert.equal(await usb.setWeb(value), true)
    assert.equal(await usb.setWeb(null), false)
    assert.equal(writes.length, 6)
    for (const value of passwords) assert.equal(writes.join('').includes(value), false)
    assert.equal(gatewayReply(writes[0].trim()), null)
  } finally { await usb.close() }
})
