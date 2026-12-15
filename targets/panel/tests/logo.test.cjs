const {test}=require('node:test');
const assert=require('node:assert/strict');
const {readFileSync}=require('node:fs');
const {deflateSync}=require('node:zlib');
const {checkLogoWebp,checkLogoPng,logoCrc,decodeLogo,encodeLogo,logoBytes,logoFileBytes}=require('../mock/logo.ts');
function chunk(type,data){const body=Buffer.concat([Buffer.from(type),data]),out=Buffer.alloc(body.length+8);out.writeUInt32BE(data.length);body.copy(out,4);out.writeUInt32BE(logoCrc(body),out.length-4);return out;}
function png(w=240,h=64,extra=[]){const header=Buffer.alloc(13);header.writeUInt32BE(w);header.writeUInt32BE(h,4);header[8]=8;header[9]=6;return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),...extra,chunk('IDAT',deflateSync(Buffer.alloc((w*4+1)*h))),chunk('IEND',Buffer.alloc(0))]);}
function fixture(){const text=readFileSync('firmware/yc-sm43p/tests/logo_fixture.h','utf8');return Uint8Array.from([...text.matchAll(/0x([0-9a-f]{2})/g)],m=>parseInt(m[1],16));}

test('logo PNG validation enforces source geometry, bytes, signature, CRC and static-only content',()=>{
  assert.equal(logoCrc(Buffer.from('123456789')),0xcbf43926);
  for(const [w,h]of [[1,1],[240,64],[144,29]])assert.deepEqual(checkLogoPng(png(w,h)),{width:w,height:h});
  for(const bytes of [png(241,64),png(240,65),Buffer.alloc(0),Buffer.alloc(logoFileBytes+1),Buffer.from('<svg/>'),Buffer.concat([png(),Buffer.from('extra')]),png(1,1,[chunk('acTL',Buffer.alloc(8))])])assert.throws(()=>checkLogoPng(bytes));
  const bad=png();bad[bad.length-1]^=1;assert.throws(()=>checkLogoPng(bad));
  for(const cut of [8,24,32,png().length-1])assert.throws(()=>checkLogoPng(png().subarray(0,cut)));
});

test('logo raster has a shared native golden vector with exact RGB565 and independent alpha',()=>{
  const record=fixture(),image=decodeLogo(record);
  assert.equal(image.revision,1);assert.equal(image.width,32);assert.equal(image.height,8);
  assert.deepEqual([...image.pixels.subarray(0,4)],[255,0,0,255]);
  assert.deepEqual([...image.pixels.subarray(32*4,32*4+4)],[0,255,0,255]);
  assert.equal(image.pixels[6*32*4+3],0);assert.equal(image.pixels[7*32*4+3],128);
  assert.deepEqual(encodeLogo(image.width,image.height,image.pixels,1),record);
});

test('logo wire rejects malformed dimensions, runs, truncation, checksum, limits and unfinished pixels',()=>{
  const good=fixture();
  for(const mutate of [r=>r[0]=0,r=>r[8]=241,r=>r[10]=65,r=>r[8]=0,r=>r[16]=0,r=>r[16]=255,r=>r[12]^=1]){
    const bad=good.slice();mutate(bad);if(bad[16]!==good[16])new DataView(bad.buffer).setUint32(12,logoCrc(bad.subarray(16)),true);assert.throws(()=>decodeLogo(bad));
  }
  for(const bytes of [good.subarray(0,15),good.subarray(0,good.length-1),new Uint8Array(logoBytes+4)])assert.throws(()=>decodeLogo(bytes));
  const blank=encodeLogo(0,0,new Uint8ClampedArray(),0);assert.equal(blank.length,16);assert.equal(decodeLogo(blank).width,0);
  for(const [w,h]of [[241,64],[240,65],[-1,1],[1.5,1],[0,1]])assert.throws(()=>encodeLogo(w,h,new Uint8ClampedArray()));
  const noise=new Uint8ClampedArray(240*64*4);
  for(let i=0;i<240*64;i++){noise[i*4]=i%2?255:0;noise[i*4+3]=255;}
  assert.throws(()=>encodeLogo(240,64,noise),/simpler logo/);
});

test('logo public read and authenticated write preserve record/profile revisions and bounded replies',async()=>{
  const api=await import('../panel-web/logo.ts');const oldFetch=global.fetch,oldLocation=global.location;
  global.location={protocol:'http:'};const record=fixture();let writes=0;
  try {
    global.fetch=async(url,options)=>{assert.equal(url,'/api/web-logo');assert.equal(options.credentials,'omit');assert.equal(options.method,'GET');assert.equal(options.headers.Authorization,undefined);return new Response(record);};
    assert.deepEqual(await api.panelLogo(new AbortController().signal),record);
    global.fetch=async(url,options)=>{++writes;assert.equal(options.method,'PUT');assert.equal(options.headers['X-Advatek-Revision'],'7');assert.equal(options.headers.Authorization,'Basic '+btoa('admin:123456'));const saved=record.slice();new DataView(saved.buffer).setUint32(4,2,true);return new Response(saved);};
    const saved=await api.panelLogo(new AbortController().signal,{code:'123456',revision:7,record});assert.equal(decodeLogo(saved).revision,2);assert.equal(writes,1);
    global.fetch=async()=>new Response(new Uint8Array(logoBytes+4));await assert.rejects(()=>api.panelLogo(new AbortController().signal));
    global.fetch=async()=>new Response(record,{status:200});await assert.rejects(()=>api.panelLogo(new AbortController().signal,{code:'123456',revision:7,record}));
    global.fetch=async()=>{throw new TypeError('Failed to fetch');};await assert.rejects(()=>api.panelLogo(new AbortController().signal,{code:'123456',revision:7,record}),/Logo save unconfirmed/);
    global.fetch=async()=>new Response('denied',{status:401});await assert.rejects(()=>api.panelLogo(new AbortController().signal,{code:'123456',revision:7,record}),/Sign in/);
  } finally {global.fetch=oldFetch;if(oldLocation===undefined)delete global.location;else global.location=oldLocation;}
});

function webp(w=240,h=64,extended=false,lossy=false){
  const chunks=[];
  function add(type,data){const head=Buffer.alloc(8);head.write(type);head.writeUInt32LE(data.length,4);chunks.push(head,data);if(data.length%2)chunks.push(Buffer.alloc(1));}
  if(extended){const data=Buffer.alloc(10);data.writeUIntLE(w-1,4,3);data.writeUIntLE(h-1,7,3);add('VP8X',data);}
  if(lossy){const data=Buffer.alloc(10);data.set([0x9d,1,0x2a],3);data.writeUInt16LE(w,6);data.writeUInt16LE(h,8);add('VP8 ',data);}
  else{const data=Buffer.alloc(5);data[0]=0x2f;data.writeUInt32LE((w-1)|((h-1)<<14),1);add('VP8L',data);}
  const body=Buffer.concat([Buffer.from('WEBP'),...chunks]),head=Buffer.alloc(8);head.write('RIFF');head.writeUInt32LE(body.length,4);return Buffer.concat([head,body]);
}
test('WebP validates static lossy, lossless and extended dimensions before browser decoding',()=>{
  for(const extended of [false,true])for(const lossy of [false,true])assert.deepEqual(checkLogoWebp(webp(240,64,extended,lossy)),{width:240,height:64});
  for(const bytes of [webp(241,64),webp(240,65),Buffer.alloc(logoFileBytes+1),Buffer.concat([webp(),Buffer.alloc(2)]),webp().subarray(0,25)])assert.throws(()=>checkLogoWebp(bytes));
  for(const mutate of [b=>b[0]=0,b=>b[20]=0,b=>b[25]=1,b=>b.writeUInt32LE(1000,16)]){const b=webp();mutate(b);assert.throws(()=>checkLogoWebp(b));}
  for(const mutate of [b=>b[20]=2,b=>b.write('ANIM',30),b=>b.write('ANMF',30),b=>b[34]=0,b=>b[24]=240]){const b=webp(240,64,true);mutate(b);assert.throws(()=>checkLogoWebp(b));}
});
