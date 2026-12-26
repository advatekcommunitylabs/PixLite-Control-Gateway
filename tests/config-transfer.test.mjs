import { test } from 'node:test'
import assert from 'node:assert/strict'
import { applyGatewaySettings, exportGateway, previewGateway, panel, dongle } from '../installer/config-transfer.mjs'

const a = '020000000001', b = '020000000002'
const all = {network:true, gateway:true, operators:true}
const password = 'example test only'
const secrets = {gateway:'fixture-password', [a]:'first-secret', [b]:'second-secret'}
const snapshot = {
  board:panel, network:{mode:'static',ip:'192.0.2.4',mask:'255.255.255.0',gateway:'192.0.2.1'},
  settings:{
    name:'Lobby', controllers:[{name:'Stage',mac:a,ip:'192.0.2.11'},{name:'Bar',mac:b,ip:'192.0.2.12'}],
    groups:[{id:'house',name:'House',members:[a,b]}],
    cues:[{id:'welcome',name:'Welcome',confirmTouch:true,actions:[
      {kind:'scene',group:'house',loop:true,files:{[a]:'Blue.scn',[b]:'Warm.scn'}},
      {kind:'intensity',mac:a,percent:50,fadeMs:2000},
    ]}],
    osc:{sender:'192.0.2.82',port:9000,mappings:[{number:1,cueId:'welcome'}]},
    inputs:[{id:'page-1/tile-3',cueId:'welcome'}],
  },
}
const destination = {board:dongle,unitId:'local-test-unit',revision:25,inputIds:['door/on','door/off'],
  inputs:[{id:'door/on',cueId:'welcome'},{id:'door/off',cueId:'removed'}]}
const {text} = await exportGateway(snapshot,all,secrets,password)

test('all eight transfer options are independent in both directions', async () => {
  for (const [source, target] of [[panel,dongle],[dongle,panel]]) {
    const from = {...snapshot,board:source}
    const to = {...destination,board:target}
    const before = structuredClone(to)
    const full = await exportGateway(from,all,secrets,password)
    for (let mask=0; mask<8; mask++) {
      const options = {network:!!(mask&1),gateway:!!(mask&2),operators:!!(mask&4)}
      const backup = await exportGateway(from,options,secrets,password)
      for (const secret of Object.values(secrets)) assert.equal(backup.text.includes(secret),false)
      assert.ok(backup.text.includes('Warm.scn'))
      assert.equal(Boolean(JSON.parse(backup.text).network),options.network)
      const expected = [...(options.gateway ? ['gateway'] : []),...(options.operators ? [a,b] : [])]
      assert.deepEqual(JSON.parse(backup.text).protected.map(v=>v.owner),expected)
      const {draft,unlock} = previewGateway(full.text,to,options)
      assert.deepEqual(draft.credentials,expected)
      assert.deepEqual(draft.network,options.network ? snapshot.network : null)
      assert.equal(draft.expectedRevision,25)
      assert.deepEqual(draft.settings.inputs,[to.inputs[0]])
      assert.deepEqual(draft.unresolved,[to.inputs[1]])
      assert.equal(draft.settings.osc.mappings[0].cueId,'welcome')
      assert.ok(draft.warnings.some(w=>w.includes('OSC')))
      assert.deepEqual([...await unlock(password)],expected.map(owner=>[owner,secrets[owner]]))
    }
    assert.deepEqual(to,before)
  }
})

test('wrong backup password, modified ciphertext, credential swapping and wrong controller fail closed',async()=>{
  await assert.rejects(previewGateway(text,destination,all).unlock('wrong'))
  for (const change of [
    file=>{ file.protected[0].data=(file.protected[0].data[0]==='a'?'b':'a')+file.protected[0].data.slice(1) },
    file=>{ [file.protected[1].owner,file.protected[2].owner]=[b,a] },
    file=>{ [file.protected[0].owner,file.protected[2].owner]=[b,'gateway'] },
    file=>{ file.board=dongle },
  ]) {
    const file=JSON.parse(text)
    change(file)
    await assert.rejects(previewGateway(JSON.stringify(file),destination,all).unlock(password))
  }
  const bad=JSON.parse(text)
  bad.protected[1].owner='020000000099'
  assert.throws(()=>previewGateway(JSON.stringify(bad),destination,all))
})

test('default transfer excludes all secrets and network, missing secrets request re-entry',async()=>{
  const normal=await exportGateway(snapshot,{},secrets)
  const {draft,unlock}=previewGateway(normal.text,destination)
  assert.equal(draft.network,null)
  assert.equal((await unlock()).size,0)
  assert.equal(JSON.parse(normal.text).salt,undefined)
  const partial=await exportGateway(snapshot,all,{[a]:secrets[a]},password)
  assert.deepEqual(partial.unavailable,['gateway',b])
  assert.deepEqual(previewGateway(partial.text,destination,all).draft.unavailable,['gateway',b])
  await assert.rejects(exportGateway(snapshot,all,secrets))
  assert.throws(()=>previewGateway('{"format":"advatek-touch-panel-profile","version":1}',destination))
})

test('validate 32 distinct cues and reject conflicting targets, duplicate OSC, missing media and embedded secrets', async()=>{
  const full=structuredClone(snapshot)
  for (let i=1;i<32;i++) full.settings.cues.push({...structuredClone(snapshot.settings.cues[0]),id:'cue'+i})
  const backup=await exportGateway(full)
  assert.equal(previewGateway(backup.text,destination).draft.settings.cues.length,32)
  full.settings.cues.push({...snapshot.settings.cues[0],id:'too-many'})
  await assert.rejects(exportGateway(full),/32/)
  for(const change of [
    s=>s.cues[0].actions.push({kind:'blank',mac:b}),
    s=>s.osc.mappings.push({number:1,cueId:'other'}),
    s=>{delete s.cues[0].actions[0].files[b]},
    s=>{s.controllers[0].token='secret'},
    s=>{s.inputs[0].key='secret'},
    s=>{s.groups[0].members.push(a)},
  ]) {
    const invalid=structuredClone(snapshot)
    change(invalid.settings)
    await assert.rejects(exportGateway(invalid))
  }
})

test('restore Live and release overrides without substituting a zero intensity',async()=>{
  const source = structuredClone(snapshot)
  const cue = source.settings.cues[0]
  cue.actions = [
    {kind:'live',group:'house',fadeMs:1500},
    {kind:'intensity-release',mac:a},
    {kind:'intensity',mac:b,percent:0},
  ]
  for (const board of [panel,dongle]) {
    const backup = await exportGateway({...source,board})
    const {draft} = previewGateway(backup.text,{...destination,board:board===panel?dongle:panel})
    assert.deepEqual(draft.settings.cues[0].actions,cue.actions)
    assert.equal(draft.settings.cues[0].confirmTouch,true)
  }

  // Never allow two level operations on the same target via a group.
  for (const invalid of [
    {kind:'intensity-release',mac:a,percent:0},
    {kind:'intensity-release',mac:a,fadeMs:0},
    {kind:'intensity-release',group:'house'},
  ]) {
    const bad = structuredClone(source)
    bad.settings.cues[0].actions[1] = invalid
    await assert.rejects(exportGateway(bad))
  }
  cue.actions = [{kind:'intensity-release',group:'house'}]
  const valid = await exportGateway(source)
  const changed = JSON.parse(valid.text)
  changed.settings.cues[0].actions.push({kind:'intensity-release',mac:b})
  assert.throws(()=>previewGateway(JSON.stringify(changed),destination),/Conflicting actions/)
})

test('verified identity wins over an old IP and missing media is never substituted',()=>{
  const target={...destination,inventory:[{mac:a,ip:'192.0.2.55',files:['Other.scn']}]}
  const {draft}=previewGateway(text,target)
  assert.equal(draft.settings.controllers[0].ip,'192.0.2.55')
  assert.ok(draft.warnings.some(w=>w.includes('Blue.scn')))
  assert.ok(draft.warnings.some(w=>w.includes('Bar was not found')))
  assert.equal(draft.settings.cues[0].actions[0].files[a],'Blue.scn')
})

test('settings commit is scoped and revision checked, without replay after lost readback',async()=>{
  const preview=previewGateway(text,destination,all)
  const identity={board:dongle,unitId:destination.unitId}
  let saved={...identity,revision:24}, attempts=0, lose=false
  const adapter={
    async readSettings(){ return saved },
    async replaceSettings({expectedRevision:revision,unitId},settings){
      assert.equal(unitId,identity.unitId)
      assert.equal(revision,saved.revision)
      assert.equal('network' in settings,false)
      assert.equal('credentials' in settings,false)
      assert.equal('protected' in settings,false)
      attempts++
      if (!lose) saved={...identity,revision:revision+1,settings}
    },
  }
  await assert.rejects(applyGatewaySettings(preview,adapter), /changed/)
  assert.equal(attempts,0)
  saved.revision=25
  saved.unitId='another-unit'
  await assert.rejects(applyGatewaySettings(preview,adapter),/gateway changed/)
  assert.equal(attempts,0)
  saved.unitId=identity.unitId
  lose=true
  await assert.rejects(applyGatewaySettings(preview,adapter), /unconfirmed/)
  assert.equal(attempts,1)
  lose=false
  assert.equal(await applyGatewaySettings(previewGateway(text,destination),adapter),26)
  assert.equal(attempts,2)
  await assert.rejects(applyGatewaySettings(preview,adapter),/changed/)
  assert.equal(attempts,2)
})

test('reject duplicate addresses in portable files and edited drafts',async()=>{
  const file = JSON.parse(text)
  file.settings.controllers[1].ip = file.settings.controllers[0].ip
  assert.throws(()=>previewGateway(JSON.stringify(file),destination),/same IP/)
  await assert.rejects(exportGateway({board:panel,settings:file.settings}),/same IP/)
  const preview = previewGateway(text,destination)
  preview.draft.settings.controllers[1].ip = file.settings.controllers[0].ip
  await assert.rejects(applyGatewaySettings(preview,{}),/same IP/)
})

test('check IP ownership after all MAC moves and before any settings I/O',async()=>{
  const inventory = [{mac:a,ip:'192.0.2.12'},{mac:b,ip:'192.0.2.11'}]
  const swapped = previewGateway(text,{...destination,inventory})
  assert.deepEqual(swapped.draft.addressIssues,[])
  assert.deepEqual(swapped.draft.settings.controllers.map(c=>c.ip),['192.0.2.12','192.0.2.11'])
  const partial = previewGateway(text,{...destination,inventory:inventory.slice(0,1)})
  assert.ok(partial.draft.addressIssues.some(s=>s.includes('Bar') && s.includes(a)))
  const unknown = {mac:'020000000033',ip:'192.0.2.11'}
  const conflict = previewGateway(text,{...destination,inventory:[unknown]})
  assert.ok(conflict.draft.addressIssues.some(s=>s.includes('Stage') && s.includes(unknown.ip)))
  // Changing the display list or next scan must not change a pending review.
  conflict.draft.addressIssues.length = 0
  unknown.ip = '192.0.2.99'
  await assert.rejects(applyGatewaySettings(conflict,{}),/192\.0\.2\.11/)
  swapped.draft.settings.controllers[0].ip = '192.0.2.60'
  await assert.rejects(applyGatewaySettings(swapped,{}),/192\.0\.2\.12/)
})

test('edited trigger assignments must still resolve before reading the gateway', async () => {
  let reads = 0
  const adapter = {async readSettings() { reads++ }}
  for (const board of [dongle, panel]) {
    for (const edit of [
      settings => { settings.cues[0].id = 'renamed' },
      settings => { settings.osc.mappings[0].cueId = 'deleted' },
      settings => { settings.inputs[0].cueId = 'deleted' },
      settings => { settings.inputs[0].id = 'later' },
    ]) {
      const inputIds = [...destination.inputIds, 'page-1/tile-3']
      const preview = previewGateway(text, {...destination, board, inputIds})
      inputIds.push('later')
      edit(preview.draft.settings)
      await assert.rejects(applyGatewaySettings(preview, adapter), /input|OSC/)
    }
  }
  assert.equal(reads, 0)
})

test('an input list or media catalogue cannot match by substring', () => {
  assert.throws(() => previewGateway(text, {...destination, inputIds:'door/on-2'}))
  const inventory = [{mac:a, ip:'192.0.2.11', files:'DarkBlue.scn'}]
  assert.throws(() => previewGateway(text, {...destination, inventory}))
})
