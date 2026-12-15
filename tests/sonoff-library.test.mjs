// SPDX-License-Identifier: MIT
import {test} from 'node:test'
import assert from 'node:assert/strict'
import {sonoffCueLibrary,previewSonoffLibrary} from '../installer/sonoff-library.mjs'
import {exportGateway,previewGateway,dongle,panel} from '../installer/config-transfer.mjs'

const a = '02AABBCCDD01', b = '02AABBCCDD02'
const press = 'zigbee/0000000000000002/F0060100'
const state = {
  name:'Studio',fault:false,session:23,generation:11,revision:21,watch:'transient',primaryName:'Lobby',
  profile:{target:'192.0.2.10',mac:a.toLowerCase(),token:'omitted',
    devices:[{id:'0000000000000001',n:'Desk'},{id:'0000000000000002',n:'Door'}],
    inputs:[{d:0,e:0x01060100,n:'On'},{d:1,e:0xf0060100,n:'On',seen:true}],
    osc:{sender:'192.0.2.11',port:9000}},
  peers:[{mac:b,ip:'192.0.2.20',name:'Stage',token:'omitted'}],
  cues:[{id:0xffffffff,n:'Evening',osc:32,input:2,source:'Zigbee',ticket:5,timingMs:{wait:50,version:0,socket:0,total:552},actions:[
    {mac:b,action:{kind:'file',file:'Music.pl',loop:true,intensity:{kind:'release'}}},
    {mac:a,action:{kind:'file',file:'Blue.scn',loop:false,fadeMs:300,
      intensity:{kind:'set',percent:0,fadeMs:500}},result:'transient'},
  ]},{id:13,n:'Restore',osc:0,input:0,actions:[
    {mac:a,action:{kind:'live'}},{mac:b,action:{kind:'intensity',intensity:{kind:'release'}}}
  ]}],
}
const encode = source => exportGateway({board:dongle,settings:sonoffCueLibrary(source)})

test('project the saved library by MAC and learned event without exporting runtime data',async()=>{
  const before = structuredClone(state)
  const {text} = await encode(state)
  assert.deepEqual(state,before)
  assert.doesNotMatch(text,/omitted|transient|session|ticket|timingMs|seen|revision/)
  const destination = {unitId:'target',revision:4,board:dongle,inputs:[],inputIds:[press]}
  const {draft} = previewGateway(text,destination)
  const settings = draft.settings, id = 'sonoff-4294967295'
  assert.deepEqual(settings.controllers.map(c=>c.name),['Lobby','Stage'])
  assert.deepEqual(settings.cues[0],{id,name:'Evening',confirmTouch:false,actions:[
    {mac:b,kind:'playlist',files:{[b]:'Music.pl'},loop:true},
    {mac:b,kind:'intensity-release'},
    {mac:a,kind:'scene',files:{[a]:'Blue.scn'},loop:false,fadeMs:300},
    {mac:a,kind:'intensity',percent:0,fadeMs:500},
  ]})
  assert.deepEqual(settings.cues[1].actions,[{mac:a,kind:'live'},{mac:b,kind:'intensity-release'}])
  assert.deepEqual(settings.osc.mappings,[{number:32,cueId:id}])
  assert.deepEqual(settings.inputs,[{id:press,cueId:id}])
  assert.deepEqual(previewGateway(text,{...destination,inputIds:[]}).draft.unresolved,settings.inputs)
  const other = previewGateway(text,{...destination,board:panel}).draft
  assert.deepEqual(other.settings.inputs,[])
  assert.deepEqual(other.settings.cues,settings.cues)
  assert.ok(other.warnings.some(w=>w.includes('OSC')))
})

test('a new roster order preserves input identity and all 32 OSC numbers',async()=>{
  const reordered = structuredClone(state)
  reordered.profile.devices.reverse()
  reordered.profile.inputs.reverse()
  for (const input of reordered.profile.inputs) input.d = 1-input.d
  reordered.cues[0].input = 1
  assert.deepEqual(sonoffCueLibrary(reordered),sonoffCueLibrary(state))
  reordered.cues = Array.from({length:32},(_,i)=>({
    id:i+1,n:'Cue '+(i+1),osc:i+1,input:0,actions:[{mac:a,action:{kind:'blank'}}],
  }))
  const {text} = await encode(reordered)
  assert.deepEqual(JSON.parse(text).settings.osc.mappings,
    reordered.cues.map(c=>({number:c.osc,cueId:'sonoff-'+c.id})))
})

test('reject incomplete snapshots, ambiguous targets and invalid or lost bindings',async()=>{
  for (const mutate of [
    s=>{s.fault=true}, s=>{delete s.peers}, s=>{s.cues[0].input=3},
    s=>{s.profile.inputs[1].e=0xf1060100}, s=>{delete s.profile.osc},
    s=>{s.cues[1].actions[1].mac=a.toLowerCase()},
    s=>{s.cues[0].actions[1].mac=b}, s=>{s.cues[0].actions[0].mac='020000000009'},
    s=>{s.cues[0].actions[1].action.fadeMs=60001}, s=>{s.cues[0].actions[0].action.file='../Music.pl'},
    s=>{s.cues[1].actions[1].action.intensity.percent=0},
  ]) {
    const source = structuredClone(state)
    mutate(source)
    await assert.rejects(async()=>encode(source))
  }
})

const review = (text, gateway=state, inventory) =>
  previewSonoffLibrary(text,{unitId:'unit-a',state:gateway,inventory})

test('restore editor rows by controller, not source address, order or transient slots',async()=>{
  const gateway = structuredClone(state)
  gateway.profile.inputs.reverse()
  gateway.cues[0].input = 1
  gateway.profile.target = '192.0.2.31'
  gateway.peers[0].name = 'Local stage'
  gateway.extraFree = 0
  const before = structuredClone(gateway)
  const {text} = await encode(state)
  const draft = review(text,gateway)
  assert.deepEqual(gateway,before)
  assert.equal(draft.hasConflicts,false)
  assert.deepEqual(draft.issues,[])
  assert.deepEqual(draft.unresolved,[])
  assert.equal(draft.extraRows,2)
  assert.deepEqual(draft.controllers.map(c=>c.ip),['192.0.2.31','192.0.2.20'])
  assert.equal(draft.controllers[1].name,'Local stage')
  assert.equal(draft.session,23)
  assert.equal(draft.generation,11)
  assert.equal(draft.revision,21)
  assert.equal(draft.cues[0].input,1)
  assert.deepEqual(draft.learned[0],{id:press,device:'Door',press:'On'})
  assert.equal(draft.cues[0].osc,32)
  assert.deepEqual(draft.cues[0].presses,[press])
  assert.deepEqual(draft.cues[0].actions,[
    {mac:a,action:state.cues[0].actions[1].action},
    {mac:b,action:state.cues[0].actions[0].action},
  ])
  assert.deepEqual(draft.cues[1].actions,state.cues[1].actions)
  assert.ok(draft.cues.every(c => !c.issues.length && !('id' in c)))
  assert.doesNotMatch(JSON.stringify(draft),/omitted|transient|token|ticket/)
})

test('expand group media by MAC, merge level steps and surface unsupported panel settings',async()=>{
  const settings = sonoffCueLibrary(state)
  settings.groups = [{id:'all',name:'All',members:[b,a]}]
  settings.cues = [{id:'panel-new',name:'Summer',confirmTouch:true,actions:[
    {kind:'intensity',mac:b,percent:75,fadeMs:1100},
    {kind:'scene',group:'all',files:{[a]:'First.scn',[b]:'Second.scn'},loop:true},
    {kind:'intensity-release',mac:a},
  ]}]
  settings.osc = null
  settings.inputs = [{id:'screen',cueId:'panel-new'}]
  const snapshot = {board:panel,settings}
  const result = review((await exportGateway(snapshot)).text,state,[
    {...settings.controllers[0],files:[]}, {...settings.controllers[1],files:['Second.scn']},
  ])
  assert.deepEqual(result.cues[0].actions,[
    {mac:a,action:{kind:'file',file:'First.scn',loop:true,intensity:{kind:'release'}}},
    {mac:b,action:{kind:'file',file:'Second.scn',loop:true,intensity:{kind:'set',percent:75,fadeMs:1100}}},
  ])
  assert.ok(result.warnings.some(w=>w.includes('First.scn')))
  assert.ok(result.warnings.some(w=>w.includes('without touch confirmation')))
  assert.ok(result.warnings.some(w=>w.includes('hardware inputs')))
  assert.ok(result.warnings.some(w=>w.includes('individual PixLite rows')))
  assert.equal(result.cues[0].input,0)
  assert.deepEqual(result.unresolved,sonoffCueLibrary(state).inputs)

  settings.cues[0].actions[0].fadeMs=60001
  settings.cues[0].actions[1].files[a]='First.pl'
  const invalid = review((await exportGateway(snapshot)).text)
  assert.ok(invalid.cues[0].issues.some(x=>x.includes('60 seconds')))
  assert.ok(invalid.cues[0].issues.some(x=>x.includes('.scn')))
})

test('do not reassign USB actions or guess among several source triggers',async()=>{
  const settings = sonoffCueLibrary(state)
  settings.osc.port = 999
  settings.osc.mappings[0].number = 1
  const gateway = structuredClone(state)
  gateway.cues = []
  gateway.profile.single = {kind:'live'}
  gateway.profile.inputs[1].a = {kind:'blank'}
  const project = async () => review((await exportGateway({board:dongle,settings})).text,gateway)
  const conflict = await project()
  assert.ok(conflict.hasConflicts)
  assert.equal(conflict.cues[0].osc,0)
  assert.equal(conflict.cues[0].input,0)
  assert.equal(conflict.cues[0].issues.filter(w=>w.includes('USB action')).length,2)
  assert.equal(conflict.issues.length,2)
  settings.osc.mappings.push({number:3,cueId:settings.cues[0].id})
  settings.inputs.push({id:'zigbee/0000000000000001/01060100',cueId:settings.cues[0].id})
  const several = await project()
  assert.deepEqual(several.cues[0].numbers,[1,3])
  assert.equal(several.cues[0].presses.length,2)
  assert.equal(several.cues[0].issues.length,2)
  assert.equal(several.cues[0].osc,0)
  assert.equal(several.cues[0].input,0)
})

test('check whole-library capacity and flag missing controllers even at a familiar IP',async()=>{
  const settings = sonoffCueLibrary(state)
  settings.osc = null
  settings.inputs = []
  const third = {mac:'020000000003',name:'Back',ip:'192.0.2.21'}
  const gateway = structuredClone(state)
  gateway.peers.push(third)
  settings.controllers.push(third)
  settings.cues = Array.from({length:16},(_,i)=>({
    id:'row'+i,name:'Row '+i,confirmTouch:false,
    actions:settings.controllers.map(({mac})=>({kind:'blank',mac})),
  }))
  const project = async () => review((await exportGateway({board:dongle,settings})).text,gateway)
  const full = await project()
  assert.equal(full.extraRows,32)
  assert.deepEqual(full.issues,[])
  settings.cues.push({...settings.cues[0],id:'extra'})
  const overflow = await project()
  assert.equal(overflow.extraRows,34)
  assert.ok(overflow.issues.some(w=>w.includes('limit is 32')))
  gateway.peers[1]={...third,mac:'020000000004'}
  const missing = await project()
  assert.ok(missing.hasConflicts)
  assert.ok(missing.cues.every(c=>c.issues.some(w=>w.includes(third.mac))))
  assert.deepEqual(missing.cues[0].actions.map(r=>r.mac),[a,b,third.mac])
})

test('review cannot adopt a replacement switch, a duplicate address or a stale source index',async()=>{
  const {text} = await encode(state)
  const target = structuredClone(state)
  target.cues = []
  target.profile.devices[1].id = '0000000000000003'
  const changed = review(text,target)
  assert.equal(changed.cues[0].input,0)
  assert.ok(changed.cues[0].issues.some(message=>message.includes('press')))
  assert.deepEqual(changed.unresolved,[{id:press,cueId:'sonoff-4294967295'}])
  for (const mutate of [
    t=>{t.peers[0].ip=t.profile.target}, t=>{t.peers[0].mac=t.profile.mac},
    t=>{t.profile.inputs[1].d=99}, t=>{delete t.session}, t=>{t.fault=true},
  ]) {
    const invalid = structuredClone(target)
    mutate(invalid)
    assert.throws(()=>review(text,invalid))
  }
})

test('round-trip 32 cues and 32 extra controller rows in a different roster order',async()=>{
  const source = structuredClone(state)
  source.peers.push({mac:'020000000003',name:'Hall',ip:'192.0.2.21'},
    {mac:'020000000004',name:'Studio',ip:'192.0.2.22'})
  const macs = [a,...source.peers.map(t=>t.mac)]
  const actions = [
    {kind:'intensity',intensity:{kind:'set',percent:0,fadeMs:60000}},
    {kind:'live',fadeMs:1,intensity:{kind:'release'}},
    {kind:'file',file:'Океан.scn',loop:false,fadeMs:60000},
    {kind:'file',file:'Evening.pl',loop:true,intensity:{kind:'set',percent:100,fadeMs:1}},
    {kind:'blank'},
  ]
  source.cues = Array.from({length:32},(_,i)=>({
    id:0xffffffff-i,n:'Show '+(i+1),input:i<2?i+1:0,osc:i+1,
    // Ten four-target cues, one three-target cue and 21 single targets.
    actions:Array.from({length:i<10?4:i===10?3:1},(_,j)=>({
      mac:macs[(i+j)%4],action:actions[(i+j)%actions.length],
    })),
  }))
  const {text} = await encode(source)
  const target = structuredClone(source)
  target.peers.reverse()
  target.profile.inputs.reverse()
  target.cues = []
  const draft = review(text,target)
  assert.equal(draft.hasConflicts,false)
  assert.equal(draft.extraRows,32)
  assert.equal(draft.cues.length,32)
  const byTarget = rows => new Map(rows.map(({mac,action})=>[mac,action]))
  for (const [i,cue] of draft.cues.entries()) {
    assert.equal(cue.osc,i+1)
    assert.equal(cue.input,i<2?2-i:0)
    assert.deepEqual(byTarget(cue.actions),byTarget(source.cues[i].actions))
  }
})

test('flag a stale saved IP even if the file already matches the verified inventory',async()=>{
  const {text} = await encode(state)
  const target = structuredClone(state)
  target.profile.target = '192.0.2.30'
  const inventory = sonoffCueLibrary(state).controllers
  const moved = review(text,target,inventory)
  assert.ok(moved.hasConflicts)
  assert.ok(moved.issues.some(x=>x.includes('192.0.2.30') && x.includes('192.0.2.10')))
  assert.equal(moved.controllers[0].ip,'192.0.2.30')
  // Absence from the latest scan is an advisory, not a replacement MAC.
  const offline = review(text,target,inventory.slice(1))
  assert.equal(offline.hasConflicts,false)
  assert.ok(offline.warnings.some(x=>x.includes('Lobby was not found')))
  assert.equal(offline.cues[0].actions[0].mac,a)
})

test('a different MAC on the saved address blocks review even if the expected controller is missing',async()=>{
  const {text} = await encode(state)
  const gateway = structuredClone(state)
  gateway.profile.target = '192.0.2.30'
  const owner = {ip:gateway.profile.target,mac:'020000000033'}
  const conflict = review(text,gateway,[owner])
  assert.equal(conflict.hasConflicts,true)
  assert.ok(conflict.issues.some(x=>x.includes(owner.ip) && x.includes(owner.mac) && x.includes('Lobby')))
  assert.equal(conflict.cues[0].actions[0].mac,a)
  assert.equal(conflict.controllers[0].ip,owner.ip)
  // Only the source backup uses .10. A different controller there is harmless.
  assert.equal(review(text,gateway,[{...owner,ip:state.profile.target}]).hasConflicts,false)
  assert.equal(review(text,gateway,[]).hasConflicts,false)
})

test('normalise scan IDs before checking duplicate claims on an address',async()=>{
  const {text} = await encode(state)
  const match = {ip:state.profile.target,mac:a.toLowerCase()}
  const other = {...match,mac:'020000000033'}
  const draft = review(text,state,[match,other])
  assert.equal(draft.hasConflicts,true)
  assert.ok(draft.issues.some(x=>x.includes(other.mac) && x.includes(match.ip)))
  assert.ok(!draft.warnings.some(x=>x.includes('Lobby was not found')))
  assert.equal(match.mac,a.toLowerCase())
  assert.throws(()=>review(text,state,[match,{...match,mac:a}]),/Duplicate mac/)
  assert.throws(()=>review(text,state,[{...match,mac:'FFFFFFFFFFFF'}]),/Invalid Gateway/)
  assert.throws(()=>review(text,state,[{...match,ip:'192.0.2.999'}]),/Invalid Gateway/)
})

test('round-trip all 512 independent playback and intensity rows by identity',async()=>{
  const source = structuredClone(state)
  source.controllerLimit = 16
  source.peers = Array.from({length:15},(_,i)=>({
    mac:'0200000000'+String(i+1).padStart(2,'0'),name:'Hall '+i,ip:'192.0.2.'+(21+i)
  }))
  const macs = [a,...source.peers.map(t=>t.mac)]
  source.cues = Array.from({length:32},(_,i)=>({
    id:i+1,n:'Show '+i,input:0,osc:i+1,
    actions:macs.map((mac,j)=>({mac,action:{
      kind:'file',file:(i+'_'+j).padEnd(59,'a')+'.scn',loop:true,fadeMs:300,
      intensity:{kind:'set',percent:(i+j)%101,fadeMs:1200}
    }}))
  }))
  const {text} = await encode(source)
  const target = structuredClone(source)
  target.peers.reverse()
  target.cues = []
  const draft = review(text,target)
  assert.deepEqual(draft.issues,[])
  assert.equal(draft.extraRows,480)
  for (const [i,cue] of source.cues.entries()) {
    const asMap = rows => new Map(rows.map(({mac,action}) => [mac,action]))
    assert.deepEqual(asMap(draft.cues[i].actions),asMap(cue.actions))
  }
})
