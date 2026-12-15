// SPDX-License-Identifier: MIT
// Run manually from the repo root. Both HTTP listeners must bind before
// starting Edge. Never accept a device address or password from the caller.
import assert from 'node:assert/strict'
import {execFileSync, spawn} from 'node:child_process'
import {createSocket} from 'node:dgram'
import {once} from 'node:events'
import {createServer} from 'node:http'
import {setTimeout as wait} from 'node:timers/promises'

const gateway = '127.0.0.1', controller = '127.0.0.2'
const mac = '02ABCDEF0001', file = 'Test.scn'
const bundle = execFileSync('python', ['-c',
  'from tools.prepare_sonoff import workspace_assets; import base64,json; page,csp=workspace_assets(); print(json.dumps([base64.b64encode(page).decode(),csp]))'])
const [page, policy] = JSON.parse(bundle)
const json = (res, data) => res.writeHead(200, {'Content-Type':'application/json','Cache-Control':'no-store'}).end(JSON.stringify(data))
async function body(req) {
  let raw = ''
  for await (const chunk of req) raw += chunk
  return JSON.parse(raw)
}

let scenario, state, commands, playback, reading, recoveryRead
function queue(number, source) {
  commands.push(source + '/' + number)
  Object.assign(state.cues[number-1], {ticket:commands.length, source, last:'Queued'})
}
function confirm(cue) {
  cue.last = cue.actions[0].result = 'PixLite status confirmed'
  cue.timingMs = {wait:20, version:210, socket:200, total:scenario === 'bad timing' ? 10 : 495}
}

const web = createServer(async (req, res) => {
  if (req.url === '/') return res.writeHead(200, {'Content-Type':'text/html; charset=utf-8',
    'Content-Encoding':'gzip','Content-Security-Policy':policy}).end(Buffer.from(page,'base64'))
  if (req.url !== '/api') return res.writeHead(404).end()
  const [scene, live] = state.cues
  if (req.method === 'GET') {
    // First show the runner both queued tickets. Advance the simulated
    // controller only after that snapshot, independently of browser speed.
    json(res,state)
    if (scene.last === 'Queued' && live.last === 'Queued') {
      confirm(scene)
      if (scenario === 'missed scene') confirm(live)
      else playback = true
    }
    return
  }
  const change = await body(req)
  assert.equal(change.op,'run')
  assert.equal(change.id,2)
  queue(2,'Web')
  confirm(live)
  playback = false
  res.writeHead(202).end()
})

const device = createServer(async (req, res) => {
  if (req.url === '/ver') return json(res,{result:{prodName:'PixLite A4-S Mk3'}})
  assert.equal(req.url,'/v1.9/?user=admin')
  const {req:method} = await body(req)
  if (method === 'constantRead') return json(res,{result:{constant:{dev:{macAddr:mac}}}})
  assert.equal(method,'statusRead')
  assert(!reading, 'Concurrent controller status requests')
  reading = true
  const status = playback ? {mode:'playback',params:{file}} : {mode:'live'}
  if (commands.at(-1) === 'Web/2' && status.mode === 'live') recoveryRead = true
  if (playback) {
    playback = scenario === 'still playing'
    confirm(state.cues[1])
    // Live is confirmed while an older playback response is in flight.
    if (scenario === 'late playback') await wait(850)
  }
  json(res,{result:{status}})
  reading = false
})

const osc = createSocket('udp4')
osc.on('message',(packet, sender) => {
  assert.equal(sender.address,gateway)
  const match = /^\/pixlite\/cue\/([12])\0\0,\0\0\0$/.exec(packet.toString())
  assert(match)
  const number = Number(match[1])
  if (number === 2 && scenario === 'lost Live') return
  if (number === 2 && scenario === 'reboot') state.session++
  queue(number,'OSC')
})

async function rehearse(name, expected, error) {
  scenario = name
  commands = []
  reading = playback = recoveryRead = false
  const cue = (id,n,action) => ({id,n,osc:id,actions:[{mac,action}]})
  state = {session:9,generation:1,revision:17,name:'Simulation',clock:true,fault:false,peers:[],
    profile:{mac,target:controller,osc:{sender:gateway,port:osc.address().port}},
    cues:[cue(1,'A4 Ember',{kind:'file',file,loop:true}),cue(2,'A4 Live',{kind:'live'})]}
  if (name === 'wrong assignment') state.cues[0].osc = 3
  const child = spawn(process.execPath, ['tests/sonoff-a4-bench.mjs','--run-isolated-a4',
    gateway,controller,mac,file,'--osc-pair'], {windowsHide:true,timeout:30000})
  let output = ''
  child.stdout.on('data', chunk => output += chunk)
  child.stderr.on('data', chunk => output += chunk)
  child.stdin.end('synthetic loopback only\n')
  const [code] = await once(child,'close')
  assert.deepEqual(commands,expected,name + '\n' + output)
  assert.equal(recoveryRead,expected.includes('Web/2'), 'Check independent Live readback after recovery')
  assert.equal(code,error ? 1 : 0,output)
  assert.match(output,error || /A4-S transitions/)
  console.log('Simulated:',name,'passed')
}

try {
  await once(web.listen(80,gateway),'listening')
  await once(device.listen(80,controller),'listening')
  osc.bind(0,gateway)
  await once(osc,'listening')
  const pair = ['OSC/1','OSC/2']
  await rehearse('late playback',pair)
  await rehearse('bad timing',pair,/Invalid gateway timings/)
  await rehearse('missed scene',pair,/Missing A4-S transition/)
  await rehearse('lost Live',['OSC/1','Web/2'],/Missing cue receipt/)
  await rehearse('still playing',[...pair,'Web/2'],/A4-S did not return to Live/)
  await rehearse('reboot',pair,/Gateway changed during this run/)
  await rehearse('wrong assignment',[],/A4 Ember must use OSC 1/)
} finally {
  if (web.listening) web.close()
  if (device.listening) device.close()
  try { osc.close() } catch (error) { if (error.code !== 'ERR_SOCKET_DGRAM_NOT_RUNNING') throw error }
}
