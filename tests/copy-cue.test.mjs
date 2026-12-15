import test from 'node:test'
import assert from 'node:assert/strict'
import {cueCopySettings as copy} from '../installer/cue-editor.mjs'

const source = {kind:'file',file:'Show.scn',loop:true,fadeMs:2000,intensity:{kind:'set',percent:0,fadeMs:400}}
const target = {kind:'file',file:'Other.pl',loop:false,fadeMs:1000,intensity:{kind:'set',percent:50,fadeMs:800}}
const all = {playback:true,intensity:true,fades:true}

test('copy matches raw names and types, and keeps each row independent',()=>{
  const result = copy(source,target,all,['Show.pl','Show.scn'])
  assert.deepEqual(result,{action:source,skipped:''})
  result.action.intensity.percent = 90
  assert.equal(source.intensity.percent,0)
  assert.equal(target.intensity.percent,50)
  assert.deepEqual(copy(source,target,{intensity:true}).action,{...target,intensity:{...target.intensity,percent:0}})
  assert.deepEqual(copy(source,target,{fades:true}).action,{...target,fadeMs:2000,intensity:{...target.intensity,fadeMs:400}})
  assert.deepEqual(copy({...source,file:'Show.pl'},target,all,['Show.scn','Show.pl']).action.file,'Show.pl')
})
test('incompatible playback never displaces the saved selection',()=>{
  for (const [reason,files] of [['missing',['Show.pl']],['unavailable',undefined],['duplicate',['Show.scn','Show.scn']]]) {
    const result = copy(source,target,all,files)
    assert.equal(result.skipped,reason)
    assert.deepEqual(result.action,{...target,intensity:source.intensity})
  }
  const intensity = {kind:'intensity',intensity:{kind:'release'}}
  assert.deepEqual(copy({kind:'live'},intensity,{intensity:true}),{skipped:'empty',action:intensity})
  assert.deepEqual(copy(intensity,source,all).action,intensity)
  assert.deepEqual(copy({kind:'live',fadeMs:0},target,all).action,{kind:'live',fadeMs:0})
})
