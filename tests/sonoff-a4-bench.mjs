// SPDX-License-Identifier: MIT
// Opt-in only. This switches a real A4-S from Live to a looping scene and back.
// See targets/sonoff/README.md. Never include this in the simulated suite.
import assert from 'node:assert/strict'
import {createSocket} from 'node:dgram'
import {readFileSync} from 'node:fs'
import {createRequire} from 'node:module'
import {isIPv4} from 'node:net'
import {setTimeout as wait} from 'node:timers/promises'

const [flag, gateway, controller, mac, file, ...options] = process.argv.slice(2)
assert.equal(flag, '--run-isolated-a4')
const pair = options.includes('--osc-pair')
assert(pair ? options.length === 1 : options.every(arg => ['--osc-live','--rapid'].includes(arg)))
const mode = pair || options.includes('--osc-live')
const gap = pair ? 100 : options.includes('--rapid') ? 500 : 3000
assert(isIPv4(gateway) && isIPv4(controller) && gateway !== controller)
assert.match(mac, /^[0-9A-F]{12}$/)
assert.match(file, /\.scn$/i)
const password = readFileSync(0, 'utf8').replace(/\r?\n$/, '')
assert(password.length > 0)
const origin = 'http://' + gateway
const sources = [pair ? 'OSC' : 'Web', mode ? 'OSC' : 'Web']
const confirmed = 'PixLite status confirmed'

async function read(req, params) {
  const options = {redirect:'error', signal:AbortSignal.timeout(3500)}
  if (req) Object.assign(options, {
    method:'POST', headers:{'Content-Type':'application/json'},
    body:JSON.stringify({req, id:1, params})
  })
  const res = await fetch('http://' + controller + (req ? '/v1.9/?user=admin' : '/ver'), options)
  assert.equal(res.status, 200)
  return (await res.json()).result
}
const status = async () => (await read('statusRead')).status
assert.equal((await read()).prodName, 'PixLite A4-S Mk3')
const identity = await read('constantRead', {path:['dev.macAddr','dev.prodFamily']})
assert.equal(identity.constant.dev.macAddr, mac)
assert.equal((await status()).mode, 'live')

const {chromium} = createRequire(new URL('../targets/panel/package.json',import.meta.url))('playwright')
const browser = await chromium.launch({channel:'msedge', args:['--no-proxy-server']})
try {
  const page = await browser.newPage({httpCredentials:{username:'admin',password,origin}})
  page.setDefaultTimeout(7000)
  await page.goto(origin)
  assert.equal(new URL(page.url()).origin, origin)
  await page.locator('#count').filter({hasText:'2 of 32'}).waitFor()
  let osc, identityAtStart
  const snapshot = async () => {
    const state = await page.evaluate(async () => (await fetch('/api')).json())
    const identity = [state.session,state.generation,state.revision]
    assert(identity.every(Number.isInteger))
    identityAtStart ??= identity
    assert.deepEqual(identity, identityAtStart, 'Gateway changed during this run. Check Live manually.')
    assert.equal(state.profile.target, controller)
    assert.equal(state.profile.mac, mac)
    assert.equal(state.peers.length, 0)
    assert.equal(state.clock, true)
    assert.equal(state.cues.length, 2)
    const find = (name, action) => {
      const cue = state.cues.find(c => c.n === name)
      assert.equal(cue.actions.length, 1)
      assert.equal(cue.actions[0].mac, mac)
      assert.deepEqual(cue.actions[0].action, action)
      return cue
    }
    const scene = find('A4 Ember', {kind:'file',file,loop:true})
    const live = find('A4 Live', {kind:'live'})
    if (pair) assert.equal(scene.osc, 1, 'A4 Ember must use OSC 1')
    if (mode) {
      assert.equal(live.osc, 2, 'A4 Live must use OSC 2')
      osc ??= state.profile.osc
      assert.deepEqual(state.profile.osc,osc)
      assert(isIPv4(osc.sender) && Number.isInteger(osc.port) && osc.port >= 1024 && osc.port <= 65535)
    }
    return [scene, live]
  }
  const run = async cue => {
    const result = page.waitForResponse(r => r.url() === origin + '/api' && r.request().method() === 'POST')
    await page.getByRole('button',{name:'Run ' + cue.n,exact:true}).click()
    assert.equal((await result).status(), 202)
  }
  const initial = await snapshot()
  assert(initial.every(c => c.last !== 'Queued'))
  const start = Date.now()
  let liveVerified = false
  let stopped = false, observationError
  const samples = []
  // A queued follow-up can finish between browser refreshes. Poll the
  // controller separately, with at most one read in flight on this bench.
  async function sample() {
    const actual = await status()
    if (actual.mode === 'playback') assert.equal(actual.params?.file, file)
    if (actual.mode !== samples.at(-1)?.mode) {
      samples.push({mode:actual.mode, ms:Date.now() - start})
    }
    return actual.mode
  }
  async function observe() {
    while (!stopped && Date.now() - start < 35000) {
      await sample()
      if (!stopped) await wait(45)
    }
  }
  const observation = observe().catch(error => { observationError = error })
  try {
    if (!pair) {
      await run(initial[0])
      await wait(gap)
    }
    if (mode) {
      // Use one bound sender for the pair. Send Live even if the host
      // timer overruns, then refuse to count a slow pair as burst proof.
      const socket = createSocket('udp4')
      const send = n => new Promise((resolve,reject) => {
        socket.send(Buffer.from('/pixlite/cue/'+n+'\0\0,\0\0\0'), osc.port, gateway,
          error => error ? reject(error) : resolve())
      })
      try {
        await new Promise((resolve,reject) => {
          socket.once('error',reject)
          socket.bind(0,osc.sender,resolve)
        })
        const sent = performance.now()
        if (pair) {
          await send(1)
          await wait(gap)
        }
        await send(2)
        const interval = performance.now() - sent
        console.log(Date.now() - start, 'ms requested Live via OSC')
        if (pair) {
          console.log('Host OSC gap (ms)',interval)
          assert(interval < 250,'OSC send interval exceeded the old guard. Repeat the check.')
        }
        await wait(350)
      } finally { socket.close() }
    } else {
      console.log(Date.now() - start, 'ms requesting Live via Web')
      await run(initial[1])
    }
    const pending = await snapshot()
    assert(pending.every((c,i) => c.source === sources[i] && c.ticket && c.ticket !== initial[i].ticket),
      'Missing cue receipt or unexpected source')
    assert.notEqual(pending[0].ticket, pending[1].ticket)
    // A quick scene may already be confirmed at the normal three-second gap.
    // The rapid variant must observe both tickets in the queue.
    if (gap <= 500) assert(pending.every(c => c.last === 'Queued'), 'Did not observe overlapping jobs')
    let previous = ''
    while (Date.now() - start < 35000) {
      const cues = await snapshot()
      if (observationError) throw observationError
      const trace = JSON.stringify([samples.at(-1)?.mode, ...cues.map(c => [c.ticket,c.source,c.last])])
      if (trace !== previous) console.log(Date.now() - start, 'ms', trace)
      previous = trace
      assert(cues.every((c,i) => c.source === sources[i] && c.ticket === pending[i].ticket))
      if (cues.every(c => c.last !== 'Queued')) {
        assert(cues.every(c => c.last === confirmed && c.actions[0].result === confirmed))
        // Drain any slower playback response before the final status read.
        // Count that read in the trace, even if it is the first Live sample.
        stopped = true
        await observation
        assert.equal(await sample(), 'live', 'A4-S did not return to Live')
        liveVerified = true
        if (observationError) throw observationError
        // The gateway clock starts at input receipt. It excludes browser
        // polling, so retain the independent A4-S observations as well.
        // Older applications do not report a device-side breakdown.
        for (const cue of cues) {
          if (!Object.hasOwn(cue,'timingMs')) continue
          const {wait,version,socket,total} = cue.timingMs
          assert([wait,version,socket,total].every(n => Number.isInteger(n) && n >= 0 && n < 65535))
          assert(total > 0 && wait + version + socket <= total, 'Invalid gateway timings')
          console.log('Gateway ms', {ticket:cue.ticket,source:cue.source,wait,version,socket,
            remaining:total-wait-version-socket,total})
        }
        console.log('A4-S transitions', samples)
        assert.deepEqual(samples.map(s => s.mode), ['live','playback','live'], 'Missing A4-S transition or unexpected mode')
        break
      }
      await wait(225)
    }
    assert(liveVerified, 'Timed out waiting for both cue receipts')
  } finally {
    stopped = true
    await observation
    // A scene may still be in flight without a confirmed Live ticket.
    // Once both tickets and Live are verified, bad timing data or a missed
    // transition fails the measurement without issuing another command.
    if (!liveVerified) {
      const [, live] = await snapshot()
      await run(live)
      const deadline = Date.now() + 33000
      let restored = false
      while (Date.now() < deadline) {
        await wait(750)
        const [, current] = await snapshot()
        if (current.ticket && current.ticket !== live.ticket && current.source === 'Web' &&
            current.last === confirmed && current.actions[0].result === confirmed &&
            (await status()).mode === 'live') {
          restored = true
          break
        }
      }
      assert(restored, 'Check A4-S manually. Live recovery could not be confirmed')
    }
  }
} finally {
  await browser.close()
}
