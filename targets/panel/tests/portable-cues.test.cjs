// SPDX-License-Identifier: MIT
const {test} = require('node:test');
const assert = require('node:assert/strict');
const adapter = import('../tools/portable-cues.mts');
const a = '02ABCDEF0001', b = '02ABCDEF0002';
const group = 'group-0123456789abcdef', scene = 'cue-0123456789abcdef';

function panelData() {
  const base = {icon:'play',accentMode:'theme',accent:'#F15A2C',visible:true,confirmTouch:false,
    groupPlayback:null,playback:null};
  const profile = {schemaVersion:18,revision:7,homePage:0,brightness:85,idleMinutes:5,
    wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:false,colourPageEnabled:true,
    language:'en-US',interfaceAccent:'#F15A2C',colourPresets:['#FF0000','#00FF00','#0000FF'],
    controllers:[{mac:a,ip:'192.0.2.10',model:'PixLite Mk3',whiteOrder:'unassigned'},
      {mac:b,ip:'192.0.2.20',model:'PixLite Mk3',whiteOrder:'unassigned'}],
    groups:[{id:group,name:'Both',members:[b,a]}],
    pages:[{id:'first',name:'First',cues:[
      {...base,id:scene,label:'Doors',confirmTouch:true,groupPlayback:{group,kind:'file',mediaType:'scene',
        files:[{mac:b,file:'Stage.scn'},{mac:a,file:'Lobby.scn'}],loop:true,colour:null}},
      {...base,id:'welcome',label:'Welcome',visible:false,playback:{kind:'file',mac:a,file:'Arrival.pl',loop:false,colour:null}},
    ]},{id:'second',name:'Second',cues:[
      {...base,id:'live',label:'Live',groupPlayback:{group,kind:'live',mediaType:null,files:null,loop:false,colour:null}},
      {...base,id:'blank',label:'Blank',playback:{mac:b,kind:'blank',file:'',loop:false,colour:null}},
    ]}]};
  const osc = {oscVersion:1,revision:7,sender:'192.0.2.31',port:9000,cues:['live',scene,'welcome']};
  return {profile,osc};
}

test('read an installed panel library into the Dongle-M draft by MAC and saved OSC number',async()=>{
  const {reviewPanelLibrary} = await adapter;
  const {exportGateway,panel} = await import('../../../installer/config-transfer.mjs');
  const {previewSonoffLibrary} = await import('../../../installer/sonoff-library.mjs');
  const {profile,osc} = panelData();
  const before = structuredClone({profile,osc});
  const result = reviewPanelLibrary('Foyer',profile,osc);
  assert.deepEqual(result.issues,[]);
  assert.equal(result.revision,7);
  assert.match(result.warnings[0],/Welcome is hidden/);
  assert.equal(result.settings.cues[0].confirmTouch,true);
  const {text} = await exportGateway({board:panel,settings:result.settings});
  assert.doesNotMatch(text,/whiteOrder|brightness|revision|accent|wakeTitle/);
  const state = {name:'Stage',fault:false,session:11,generation:1,revision:5,cues:[],
    primaryName:'Back',peers:[{mac:a,ip:'192.0.2.10',name:'Front'}],
    profile:{mac:b,target:'192.0.2.20',osc:{sender:osc.sender,port:osc.port}}};
  const draft = previewSonoffLibrary(text,{unitId:'receiving-unit',state});
  assert.equal(draft.hasConflicts,false);
  assert.deepEqual(draft.cues.map(c=>[c.sourceId,c.osc]),[[scene,2],['welcome',3],['live',1],['blank',0]]);
  assert.deepEqual(draft.cues.map(c=>c.actions),[
    [{mac:b,action:{kind:'file',file:'Stage.scn',loop:true}},{mac:a,action:{kind:'file',file:'Lobby.scn',loop:true}}],
    [{mac:a,action:{kind:'file',file:'Arrival.pl',loop:false}}],
    [{mac:b,action:{kind:'live'}},{mac:a,action:{kind:'live'}}],
    [{mac:b,action:{kind:'blank'}}]
  ]);
  assert.ok(draft.warnings.some(w=>w.includes('without touch confirmation')));
  assert.deepEqual({profile,osc},before);
});

test('an unavailable or stale OSC read cannot disable or renumber existing triggers',async()=>{
  const {reviewPanelLibrary} = await adapter;
  const {profile,osc} = panelData();
  const read = input=>reviewPanelLibrary('Foyer',profile,input);
  assert.throws(()=>read(null),/unconfirmed/);
  assert.throws(()=>read({...osc,revision:8}),/changed/);
  assert.throws(()=>read({...osc,port:0}),/unconfirmed/);
  assert.throws(()=>read({...osc,cues:['live','live']}),/unconfirmed/);
  const lost = read({...osc,cues:['live','removed',scene]});
  assert.equal(lost.settings,null);
  assert.match(lost.issues[0],/OSC 2/);
  assert.equal(read({...osc,port:0,sender:'',cues:[]}).settings.osc,null);
});

test('unsupported or incomplete actions block the whole draft and identify what needs review',async()=>{
  const {reviewPanelLibrary} = await adapter;
  const {profile,osc} = panelData();
  const [doors,welcome] = profile.pages[0].cues;
  doors.groupPlayback.files[0].file = '';
  welcome.playback = null;
  profile.pages[1].cues[1].playback = {mac:b,kind:'colour',file:'',loop:false,
    colour:{pixelType:'RGB',channels:3,whiteMode:'raw',values:[255,0,0]}};
  const result = reviewPanelLibrary('Foyer',profile,osc);
  assert.equal(result.settings,null);
  assert.equal(result.issues.length,3);
  assert.match(result.issues[0],new RegExp('Doors.*'+b));
  assert.match(result.issues[1],/Welcome.*assigned/);
  assert.match(result.issues[2],/Blank.*colour/);
});

test('reuse profile validation without coercing old schemas, long IDs or mismatched file owners',async()=>{
  const {reviewPanelLibrary} = await adapter;
  const {profile,osc} = panelData();
  const read = ()=>reviewPanelLibrary('Foyer',profile,osc);
  profile.schemaVersion = 17;
  assert.throws(read,/current Gateway/);
  profile.schemaVersion = 18;
  const binding = profile.pages[0].cues[0].groupPlayback;
  profile.groups[0].id = binding.group = 'g'.repeat(25);
  profile.pages[1].cues[0].groupPlayback.group = profile.groups[0].id;
  assert.equal(read().settings,null);
  assert.match(read().issues[0],/shorter group ID/);
  binding.files[0].mac = a;
  assert.throws(read,/group member/);
});

// Feed a real Ethernet snapshot shape through the same public JSON boundary
// as an uploaded file. Never let a destination silently drop an action.
async function dongleFile(change = ()=>{}) {
  const {sonoffCueLibrary} = await import('../../../installer/sonoff-library.mjs');
  const {dongle,exportGateway} = await import('../../../installer/config-transfer.mjs');
  const state = {name:'Stage',fault:false,session:11,generation:1,revision:5,primaryName:'Back',
    profile:{mac:b,target:'192.0.2.20',osc:{sender:'192.0.2.31',port:9000},
      devices:[{id:'0000000000000001',n:'Door'}],inputs:[{d:0,e:0x01060100,n:'On'}]},
    peers:[{mac:a,ip:'192.0.2.10',name:'Front'}],cues:[
      {id:8,n:'Live',osc:2,input:0,actions:[{mac:b,action:{kind:'live'}}]},
      {id:7,n:'Doors',osc:1,input:1,actions:[
        {mac:b,action:{kind:'file',file:'Stage.scn',loop:true}},
        {mac:a,action:{kind:'file',file:'Lobby.scn',loop:true}}]},
    ]};
  const settings = sonoffCueLibrary(state);
  change(settings);
  return (await exportGateway({board:dongle,settings})).text;
}

const receive = import('../tools/preview-panel-library.mts');
const destination = () => ({unitId:'receiver',...panelData(),immediateTouchSupported:true});

test('preview Dongle-M cues on a panel in OSC order and re-export the exact per-MAC files',async()=>{
  const {previewPanelLibrary} = await receive;
  const {reviewPanelLibrary} = await adapter;
  const dest = destination(), before = structuredClone(dest);
  const result = previewPanelLibrary(await dongleFile(),dest);
  assert.deepEqual(dest,before);
  assert.deepEqual(result.issues,[]);
  assert.ok(result.warnings.some(w=>w.includes('hardware inputs')));
  assert.ok(result.warnings.some(w=>w.includes('OSC numbers')));
  const {profile,osc} = result.replacement;
  assert.deepEqual(profile.controllers,dest.profile.controllers);
  assert.equal(profile.groups.length,1);
  assert.equal(profile.groups[0].id,group);
  assert.equal(profile.brightness,dest.profile.brightness);
  const cues = profile.pages[0].cues;
  assert.deepEqual(cues.map(c=>[c.label,c.confirmTouch]),[['Doors',false],['Live',false]]);
  assert.deepEqual(osc.cues,cues.map(c=>c.id));
  assert.ok(osc.cues.every(id=>!dest.osc.cues.includes(id)));
  assert.equal(cues[1].playback.mac,b);
  const roundtrip = reviewPanelLibrary('Test',profile,osc);
  assert.deepEqual(roundtrip.issues,[]);
  assert.deepEqual(roundtrip.settings.cues[0].actions,[{group,kind:'scene',
    files:{[a]:'Lobby.scn',[b]:'Stage.scn'},loop:true}]);
  assert.deepEqual(roundtrip.settings.inputs,[]);
  assert.deepEqual(roundtrip.settings.osc.mappings,osc.cues.map((cueId,i)=>({number:i+1,cueId})));
});

test('preserve the panel fallback guard, reject stale snapshots and report address conflicts',async()=>{
  const {previewPanelLibrary} = await receive;
  const text = await dongleFile(), dest = destination();
  delete dest.immediateTouchSupported;
  const blocked = previewPanelLibrary(text,dest);
  assert.equal(blocked.replacement,null);
  assert.match(blocked.issues[0],/firmware slots/);
  const reviewed = await dongleFile(s=>s.cues.forEach(c=>c.confirmTouch=true));
  assert.equal(previewPanelLibrary(reviewed,dest).replacement.profile.pages[0].cues[0].confirmTouch,true);
  dest.inventory = [{mac:b,ip:'192.0.2.10'}];
  const moved = previewPanelLibrary(reviewed,dest);
  assert.equal(moved.replacement,null);
  assert.ok(moved.issues.some(issue=>issue.includes(b)));
  dest.osc.revision++;
  assert.throws(()=>previewPanelLibrary(text,dest),/changed/);
});

test('a panel review never compacts OSC gaps, adds a number to an unmapped cue or loses a target',async()=>{
  const {previewPanelLibrary} = await receive;
  for(const [change,expected] of [
    [s=>s.osc.mappings[0].number=32,/without gaps/],
    [s=>s.osc.mappings.pop(),/one number per cue/],
    [s=>s.osc.mappings[0].cueId=s.cues[1].id,/one number per cue/],
    [s=>s.osc.mappings[0].cueId='removed',/unresolved/],
    [s=>s.cues[0].actions.push({mac:b,kind:'intensity',percent:0}),/intensity/],
    [s=>s.cues[0].actions.push({mac:b,kind:'intensity-release'}),/intensity/],
    [s=>s.cues[0].actions[0].fadeMs=500,/fade/],
    [s=>s.cues[1].actions[0].loop=false,/repeat/],
    [s=>s.cues[1].actions[1]={mac:a,kind:'blank'},/playback type/],
    [s=>s.cues[1].actions[0].files[b]='Other.pl',/scene file/],
    [s=>s.cues[1].name='Entrée',/ASCII/],
  ]){
    const review = previewPanelLibrary(await dongleFile(change),destination());
    assert.equal(review.replacement,null);
    assert.match(review.issues.join(' '),expected);
  }
});

test('reuse groups across pages, preserve 32 numbers and handle a full panel group table',async()=>{
  const {previewPanelLibrary} = await receive;
  const text = await dongleFile(s=>{
    s.cues=Array.from({length:32},(_,i)=>({...s.cues[1],id:'id'+i,name:'Cue '+(i+1)}));
    s.osc.mappings=s.cues.map((c,i)=>({number:i+1,cueId:c.id})).reverse();
    s.inputs=[];
  });
  const dest = destination();
  dest.profile.groups=[];
  dest.profile.pages[0].cues=[];
  dest.profile.pages[1].cues=[];
  const result = previewPanelLibrary(text,dest);
  assert.deepEqual(result.issues,[]);
  const {profile,osc}=result.replacement;
  assert.deepEqual(profile.pages.map(p=>p.cues.length),[6,6,6,6,6,2]);
  assert.equal(profile.groups.length,1);
  assert.equal(new Set(osc.cues).size,32);
  assert.equal(osc.cues[31],profile.pages.at(-1).cues[1].id);
  dest.profile.groups=Array.from({length:8},(_,i)=>({id:'g'+i,name:'Group '+i,members:[a]}));
  const full = previewPanelLibrary(text,dest);
  assert.equal(full.replacement,null);
  assert.match(full.issues[0],/eight/);
});

test('keep the local controller identity and never substitute the occupant of a saved address',async()=>{
  const {previewPanelLibrary} = await receive;
  const dest = destination();
  const text = await dongleFile(s=>{s.osc=null;});
  const local = previewPanelLibrary(text,dest);
  assert.ok(local.warnings.some(w=>w.includes('turn off')));
  assert.deepEqual(local.replacement.osc,{oscVersion:1,revision:7,port:0,sender:'',cues:[]});
  dest.profile.pages=[{name:'Empty',id:'empty',cues:[]}];
  dest.profile.groups=[];
  dest.profile.controllers[0].mac='02ABCDEF0003';
  const blocked = previewPanelLibrary(text,dest);
  assert.equal(blocked.replacement,null);
  assert.ok(blocked.issues.some(i=>i.includes(a)));
});

test('an empty set cannot clear a working panel and a missing OSC read blocks review',async()=>{
  const {previewPanelLibrary} = await receive;
  const dest = destination();
  const text = await dongleFile(s=>{s.osc=null;s.inputs=[];s.cues=[];});
  const review = previewPanelLibrary(text,dest);
  assert.equal(review.replacement,null);
  assert.match(review.issues[0],/no cues/);
  assert.throws(()=>previewPanelLibrary(text,{...dest,osc:null}),/unconfirmed/);
});

test('a cue preview leaves network and both encrypted credential categories out',async()=>{
  const {previewPanelLibrary} = await receive;
  const {exportGateway,dongle} = await import('../../../installer/config-transfer.mjs');
  const {settings} = JSON.parse(await dongleFile());
  const network = {mode:'static',ip:'192.0.2.98',mask:'255.255.255.0',gateway:'192.0.2.1'};
  const {text} = await exportGateway({board:dongle,settings,network},
    {network:true,gateway:true,operators:true},{gateway:'fixture-only',[a]:'first-test',[b]:'second-test'},'test-backup');
  const result = previewPanelLibrary(text,destination());
  assert.ok(result.replacement);
  const protectedFields = JSON.parse(text).protected;
  assert.equal(protectedFields.length,3);
  const output = JSON.stringify(result);
  for (const field of protectedFields) assert(!output.includes(field.data));
  assert(!output.includes(network.ip));
  assert.doesNotMatch(output,/fixture-only|first-test|second-test|test-backup|credentials|protected/);
});
