const {test}=require('node:test');
const assert=require('node:assert/strict');

async function fixture(run){
  const oldFetch=globalThis.fetch, oldLocation=globalThis.location;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'http:'}});
  try { await run(await import('../panel-web/discovery.ts')); }
  finally { globalThis.fetch=oldFetch; if(oldLocation===undefined)delete globalThis.location;else Object.defineProperty(globalThis,'location',{configurable:true,value:oldLocation}); }
}
const args=()=>['123456','02ABCDEF0001',8,'fixture-only','Colour-Layout',new AbortController().signal];

test('controller read errors expose fixed reasons, never response bodies, and preserve session refusal',()=>fixture(async api=>{
  const cases=[
    [422,"The controller's Operator account is disabled",'operator'],
    [422,"Enter the controller's Operator password",'password'],
    [502,'Controller identity or Operator read could not be verified','identity'],
    [502,'Controller API version could not be verified','protocol'],
    [502,'Controller HTTPS request failed','transport'],
    [503,'Approved controller trust or Ethernet unavailable','unavailable'],
    [502,'<script>secret-controller-response</script>','unavailable'],
    [502,'toString','unavailable'],
    [200,'x'.repeat(1025),'protocol'],[200,'{broken','protocol'],
    ...[401,403,409].map(status=>[status,"The controller's Operator account is disabled",'expired']),
  ];
  for(const [status,body,reason]of cases){
    globalThis.fetch=async(url,options)=>{
      assert.equal(url,'/api/controllers/verify');assert.equal(options.method,'POST');
      assert.equal(options.body,'fixture-only');assert.equal(options.headers['X-Advatek-Colour-Layout'],'1');
      return new Response(body,{status});
    };
    await assert.rejects(()=>api.readPanelControl(...args()),error=>error instanceof api.ControllerReadError&&error.reason===reason&&error.message===reason);
  }
}));

test('read transport, timeout and malformed successful layouts retain their own failure categories',()=>fixture(async api=>{
  const colour=await import('../panel-web/colour.ts');
  for(const [failure,reason]of [[new TypeError('fixture-network-secret'),'panel'],[new DOMException('fixture-timeout-secret','TimeoutError'),'timeout']]){
    globalThis.fetch=async()=>{throw failure;};
    await assert.rejects(()=>api.readPanelControl(...args()),error=>error instanceof api.ControllerReadError&&error.reason===reason);
  }
  globalThis.fetch=async()=>new Response(JSON.stringify({pixelType:'WS2811',channels:6,playbackEnabled:true}));
  await assert.rejects(()=>colour.readPanelColourLayout('123456','02ABCDEF0001',8,'',new AbortController().signal),error=>error instanceof api.ControllerReadError&&error.reason==='protocol');
  globalThis.fetch=async()=>new Response(JSON.stringify({intensity:[],playbackEnabled:true}));
  await assert.rejects(()=>api.readPanelIntensity('123456','02ABCDEF0001',8,'',new AbortController().signal),error=>error instanceof api.ControllerReadError&&error.reason==='protocol');
}));

test('white labels name physical W/X only for explicit five-channel assignments',async()=>{
  const {colourLabels}=await import('../panel-web/colour.ts');
  const five={pixelType:'WS2811',channels:5,playbackEnabled:true};
  assert.deepEqual(colourLabels(five,'warm-cool').slice(3),['Warm white (W)','Cold white (X)']);
  assert.deepEqual(colourLabels(five,'cool-warm').slice(3),['Warm white (X)','Cold white (W)']);
  assert.deepEqual(colourLabels(five,'unassigned').slice(3),['White (W)','Extra (X)']);
  assert.deepEqual(colourLabels(five,'warm-cool','cool-warm').slice(3),['Warm white (X)','Cold white (W)']);
  assert.deepEqual(colourLabels(five,'warm-cool','unassigned').slice(3),['Warm white','Cold white']);
  assert.deepEqual(colourLabels({...five,channels:4},'warm-cool').slice(3),['White']);
});


test('normalized dimmer keeps RGB bases and independent W/X across both resolutions', async()=>{
  const {dimmedChannels,colourMaximum,colourHsv,hsvChannels}=await import('../mock/colour-values.ts');
  const {decodeCueColour}=await import('../panel-web/cue-profile.ts');
  const {physicalColourChannels}=await import('../panel-web/colour.ts');
  for(const colorRes of ['8Bit','16Bit'])for(const channels of [3,4,5]){
    const maximum=colourMaximum(colorRes),values=[maximum,Math.floor(maximum/3),Math.floor(maximum/7),21,42].slice(0,channels),before=[...values];
    for(const rgbLevel of [0,1,255,256,32768,65534,65535]){
      const colour={pixelType:'fixture',channels,whiteMode:'raw',values,colorRes,rgbLevel};
      assert.deepEqual(decodeCueColour(colour),colorRes==='8Bit'&&rgbLevel===65535?{pixelType:'fixture',channels,whiteMode:'raw',values}:colour);
      const scaled=dimmedChannels(values,rgbLevel);
      assert.deepEqual(scaled.slice(3),values.slice(3));
      assert.deepEqual(values,before);
      assert.deepEqual(dimmedChannels(values,65535),before);
      assert.deepEqual(dimmedChannels(values,0).slice(0,3),[0,0,0]);
      assert.deepEqual(physicalColourChannels({pixelType:'fixture',channels,playbackEnabled:true},'unassigned',values,colorRes),values);
    }
    const hsv=colourHsv(values,maximum);
    assert.deepEqual(hsvChannels(hsv.h,hsv.s,hsv.v,maximum),values.slice(0,3));
    for(const change of [{rgbLevel:-1},{rgbLevel:65536},{rgbLevel:.5},{rgbLevel:null},{colorRes:'16bit'},{values:[maximum+1,...values.slice(1)]}])assert.throws(()=>decodeCueColour({...{pixelType:'fixture',channels,whiteMode:'raw',values,colorRes,rgbLevel:65535},...change}));
  }
  assert.throws(()=>decodeCueColour({pixelType:'RGB',channels:3,whiteMode:'raw',values:[1,2,3],colorRes:'16Bit'}));
});

test('16-bit commands retain bases and normalized level until server serialization',()=>fixture(async api=>{
  let calls=0;
  globalThis.fetch=async(url,options)=>{++calls;const body=JSON.parse(options.body);assert.deepEqual(body.channels,[65535,12345,1,321,456]);assert.equal(body.colorRes,'16Bit');assert.equal(body.rgbLevel,32768);return new Response(JSON.stringify({outcome:'verified'}));};
  const request={action:'colour',mac:'02ABCDEF0001',revision:8,pixelType:'fixture',channels:[65535,12345,1,321,456],colorRes:'16Bit',rgbLevel:32768};
  assert.equal(await api.playPanelMedia('123456',request,''),'verified');
  for(const change of [{rgbLevel:-1},{rgbLevel:65536},{rgbLevel:undefined},{colorRes:'8Bit'},{channels:[65536,2,3]}])await assert.rejects(()=>api.playPanelMedia('123456',{...request,...change},''));
  assert.equal(calls,1);
}));
