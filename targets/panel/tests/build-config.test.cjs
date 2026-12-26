const {test}=require('node:test');
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
const {resolve}=require('node:path');
const {readFileSync,existsSync}=require('node:fs');
const config=import(pathToFileURL(resolve(__dirname,'../vite.config.mts')).href);

test('validation asset outputs refuse source, other checkouts and junctions',async()=>{
 const fs=await import('node:fs/promises'),path=await import('node:path'),{assetOutput}=await import('../tools/asset-output.mts');
 const root=resolve(__dirname,'..'),privateRoot=path.join(root,'.local');await fs.mkdir(privateRoot,{recursive:true});
 const stage=await fs.mkdtemp(path.join(privateRoot,'asset-output-test-'));
 try{
  const output=path.join(stage,'build');await fs.mkdir(output);assert.equal(await assetOutput(root,output),output);
  for(const invalid of ['mock','firmware','../another-checkout','.local-neighbour/build'])await assert.rejects(assetOutput(root,invalid),/Build output must/);
  const link=path.join(stage,'linked');await fs.symlink(output,link,process.platform==='win32'?'junction':'dir');
  await assert.rejects(assetOutput(root,link),/symlink or junction/);
 }finally{assert(stage.startsWith(privateRoot+path.sep));await fs.rm(stage,{recursive:true,force:true});}
});

test('fresh SDK overlay includes project-local header and optional build dependencies',()=>{
  const overlay=resolve(__dirname,'../firmware/yc-sm43p');
  const manifest=readFileSync(resolve(overlay,'prepare_sdk.py'),'utf8').match(/APP_FILES = \(([\s\S]*?)\n\)/);
  assert(manifest);
  const files=new Set([...manifest[1].matchAll(/"([^"]+)"/g)].map(match=>match[1]));
  const cmake=readFileSync(resolve(overlay,'main/CMakeLists.txt'),'utf8');
  for(const [,file] of cmake.matchAll(/"([a-zA-Z0-9_/.-]+\.c)"/g)){
    if(existsSync(resolve(overlay,'main',file))) assert(files.has(file),`${file} is a local build input`);
  }
  for(const file of files){
    const source=readFileSync(resolve(overlay,'main',file),'utf8');
    for(const include of source.matchAll(/#include "([^"\n]+)"/g)){
      if(existsSync(resolve(overlay,'main',include[1]))) assert(files.has(include[1]),`${file} needs ${include[1]} in the fresh SDK overlay`);
    }
  }
});

test('panel packaging drops only obsolete mock controls and retains installed styles',async()=>{
  const factory=(await config).default;
  const fixture='.log-row{gap:7px}.radio-policy{gap:8px}.p-info{gap:9px}.p-colour-page{color:red}.p-intensity{color:orange}.p-installed-colour{color:green}.p-intensity-controls{color:blue}.panel-screen .p-reset-confirm{color:pink}.preview{opacity:1}.p-local-cue,.keep{margin:0}.p-scene-browser{padding:3px}.p-installed-media{padding:4px}.p-network-pin,.keep-network{padding:5px}.installed-network{padding:6px}';
  const panel=factory({mode:'panel'}).plugins[0].transform(fixture,'/mock/styles.css');
  assert(!/gap:[789]px/.test(panel));
  assert(!panel.includes('color:red')&&!panel.includes('color:orange'));
  assert(panel.includes('color:green')&&panel.includes('color:blue'));
  assert(!panel.includes('color:pink'));
  assert(panel.includes('.preview{opacity:1}')&&panel.includes('.keep{margin:0}'));
  assert(!panel.includes('.panel-screen .preview'));
  assert(!panel.includes('padding:3px') && panel.includes('padding:4px'));
  assert(!panel.includes('.p-network-pin') && panel.includes('.keep-network{padding:5px}') && panel.includes('.installed-network{padding:6px}'));
  const offline=factory({mode:'embedded'}).plugins[0].transform(fixture,'/mock/styles.css');
  assert(offline.includes('color:red')&&offline.includes('color:orange'));
  assert(offline.includes(',.keep-network{padding:5px}'));
  const areas='.p-area-choice,.keep-area{padding:7px}.p-installed-device-list{padding:8px}';
  const legacy='.p-live-summary,.keep-live{gap:12px}.p-device-detail{padding:24px}.p-installed-output{padding:16px}';
  const installedLegacy=factory({mode:'panel'}).plugins[0].transform(legacy,'/mock/styles.css');
  assert(installedLegacy.includes('.keep-live{gap:12px}')&&!installedLegacy.includes('padding:24px')&&installedLegacy.includes('padding:16px'));
  const embeddedLegacy=factory({mode:'embedded'}).plugins[0].transform(legacy,'/mock/styles.css');
  assert(embeddedLegacy.includes('padding:24px')&&embeddedLegacy.includes('.keep-live{gap:12px}')&&embeddedLegacy.includes('padding:16px'));
  const installedAreas=factory({mode:'panel'}).plugins[0].transform(areas,'/mock/styles.css');
  assert(installedAreas.includes('.keep-area{padding:7px}')&&installedAreas.includes('padding:8px'));
  assert(factory({mode:'embedded'}).plugins[0].transform(areas,'/mock/styles.css').includes(',.keep-area{padding:7px}'));
});

test('installed saved Colour cues retain semantic channels through saves and backups and refuse malformed layouts',async()=>{
  const {openPanelProfile,applyPanelProfile,savePanelProfile,exportPanelBackup,readPanelBackup,decodeCueColour}=
    await import('../panel-web/cue-profile.ts');
  const model=(await import('../mock/model.ts')).default;
  const catalogue=model.defaults();
  const colour={pixelType:'WS2811',channels:5,whiteMode:'warm-cool',values:[1,2,3,51,62]};
  let stored={schemaVersion:11,revision:1,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',
    powerPageEnabled:true,colourPageEnabled:false,
    controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3',whiteOrder:'cool-warm'}],
    pages:catalogue.pages.map((page,i)=>({id:page.id,name:page.name,cues:page.cues.map((cue,j)=>({
      id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,
      accentMode:cue.accentMode??(cue.accent==='#F15A2C'?'theme':'fixed'),
      playback:i===0&&j===0?{mac:'02ABCDEF0001',file:'',loop:false,kind:'colour',colour}:null}))}))};
  const oldFetch=globalThis.fetch,oldLocation=globalThis.location;
  let writes=0;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch=async(route,options)=>{
    assert.equal(route,'/api/profile');
    if(options.method==='PUT'){++writes;stored={...JSON.parse(options.body),revision:stored.revision+1};}
    return Response.json(stored);
  };
  try{
    const session=await openPanelProfile('123456',catalogue);
    const original=applyPanelProfile(catalogue,session.profile),draft=model.clone(original);
    draft.pages[0].cues[0].panelPlayback.colour.values[3]=80;
    assert.equal(original.pages[0].cues[0].panelPlayback.colour.values[3],51);
    const saved=await savePanelProfile(session,original,draft,catalogue,session.profile.controllers);
    assert.equal(writes,1);
    assert.deepEqual(saved.profile.pages[0].cues[0].playback.colour.values,[1,2,3,80,62]);
    const backup=readPanelBackup(exportPanelBackup(saved,catalogue),saved,catalogue);
    assert.deepEqual(backup.pages[0].cues[0].playback.colour,saved.profile.pages[0].cues[0].playback.colour);
    for(const bad of [null,{...colour,pixelType:' WS2811'},{...colour,channels:3},{...colour,values:[1,2,3,4,256]},
      {...colour,values:[1,2,3,4.5,5]},{...colour,values:[1,2,3,4]},{...colour,extra:0}]) assert.throws(()=>decodeCueColour(bad));
    for(const channels of [3,4,5])assert.deepEqual(decodeCueColour({...colour,channels,whiteMode:'raw',values:colour.values.slice(0,channels)}).values,colour.values.slice(0,channels));
    stored.pages[0].cues[0].playback.kind='live';
    await assert.rejects(openPanelProfile('123456',catalogue),/Unexpected colour values/);
    stored.pages[0].cues[0].playback.kind='colour';stored.schemaVersion=10;
    await assert.rejects(openPanelProfile('123456',catalogue),/valid cue action/);
    assert.equal(writes,1);
  }finally{globalThis.fetch=oldFetch;Object.defineProperty(globalThis,'location',{configurable:true,value:oldLocation});}
});

test('embedded presentation transforms preserve model calls, prose and saved fields',async()=>{
  const make=(await config).default;
  const source="import './workspace.ts'; M.restore(file); M.members(c, target); M.mediaAvailability(c); M.media(c); const text='restore the previous network'; const saved={groups:[{members:['facade']}],commands:{scene:true}};";
  for(const mode of ['production','panel','embedded']) {
    assert.equal(make({mode}).plugins[0].transform(source,'/mock/app.ts'),source);
  }
});

test('fixture model presents the same helpers as the named module',async()=>{
  const {default:model}=await import('../mock/model.ts');
  const helpers=await import('../mock/model-policy.ts');
  assert.equal(model, helpers);
  assert.equal(typeof model.telemetryFixture,'function');
  assert.equal(typeof model.diagnosticsFixture,'function');
});

test('class compaction preserves JavaScript and TypeScript module paths', async () => {
  const plugin=(await config).default({mode:'embedded'}).plugins[0];
  for(const extension of ['js','mjs','cjs','ts','mts','cts']) {
    const path='./workspace.'+extension;
    assert(plugin.transform("import '"+path+"';",'/mock/app.ts').includes(path));
  }
});

test('installed Colour compacts presentation names without rewriting model or wire fields', async () => {
  const make=(await config).default, device=make({mode:'panel'}).plugins[0], host=make({mode:'production'}).plugins[0];
  const source=`M.rgbToHsv(value); M.hsvToHex(h,s,v); const settings={whiteOrder:'cool-warm',pixelType:'WS2811'}; const html='<div class="p-installed-colour"></div>';`;
  const transformed=device.transform(source,'/panel-web/output-controls.ts');
  assert(transformed.includes('M.rgbToHsv('));assert(transformed.includes('M.hsvToHex('));
  assert(transformed.includes("whiteOrder:'cool-warm',pixelType:'WS2811'"));
  const style=device.transform('.p-installed-colour{}','/panel-web/output-controls.css');
  assert(transformed.includes('class="'+style.slice(1,-2)+'"'));
  assert.equal(host.transform(source,'/panel-web/output-controls.ts'),source);
});

test('only previews bundle simulations and load optional catalogs as separate chunks', async () => {
  const {build}=await import('vite');
  for(const mode of ['panel','embedded','production']) {
    // Inspect real exports after tree shaking. Minified names in JS text
    // cannot show whether a fixture generator reached the installed build.
    const result=await build({mode,configFile:resolve(__dirname,'../vite.config.mts'),
      logLevel:'silent',build:{write:false}});
    const chunks=result.output.filter(item=>item.type==='chunk');
    const dynamic = new Set(chunks.flatMap(chunk => chunk.dynamicImports));
    const chunkFor = name => chunks.find(chunk => Object.keys(chunk.modules)
      .some(path => path.endsWith('/mock/'+name+'.ts')));
    if (mode === 'panel') {
      const grouped = chunkFor('catalog-loaders');
      assert(grouped && grouped === chunkFor('locales/en-US'));
      assert(!dynamic.has(grouped.fileName));
    } else {
      for (const code of ['fr','es']) assert(dynamic.has(chunkFor('locales/'+code)?.fileName));
    }
    const rendered=chunks.flatMap(chunk=>Object.entries(chunk.modules)
      .filter(([path])=>path.endsWith('/mock/model-policy.ts'))
      .flatMap(([,mod])=>mod.renderedExports));
    assert(rendered.includes('validateConfig'));
    for(const name of ['telemetryFixture','diagnosticsFixture','validateFirmwareFile','confirmationFor'])
      assert.equal(rendered.includes(name),mode!=='panel',name);
    assert.equal(chunks.some(chunk=>chunk.code.includes('TouchMockModel')),mode!=='panel');
  }
});

test('strict checking covers browser source, tools and compile-only contracts', () => {
  const fs=require('node:fs');
  for(const file of ['tsconfig.json','tsconfig.tools.json']) {
    const c=JSON.parse(fs.readFileSync(resolve(__dirname,'../'+file),'utf8'));
    assert.equal(c.compilerOptions.strict,true);
    assert.equal(c.compilerOptions.noEmit,true);
    assert.equal(c.compilerOptions.erasableSyntaxOnly,true);
    assert.equal(c.compilerOptions.allowJs,undefined);
    assert(!Object.keys(c.compilerOptions).some(k=>/^noImplicit|^strict/.test(k)&&c.compilerOptions[k]===false));
  }
  const pkg=require('../package.json');
  assert(pkg.scripts.build.includes('npm run typecheck'));
  assert(pkg.scripts.test.includes('npm run typecheck'));
  assert(pkg.scripts.typecheck.includes('tsconfig.type-tests.json'));
});

test('packed device catalogs retain every localized value across remapped message IDs', async () => {
  const make = (await config).default, plugin = make({mode:'embedded'}).plugins[0];
  const {default:english} = await import('../mock/locales/en-US.ts');
  const keys=Object.keys(english), bundle={};
  for(const code of ['en-US','fr','es'])bundle[code]={type:'chunk',fileName:code+'.js',code:plugin.transform('', '/mock/locales/'+code+'.ts')};
  bundle['en-US'].code+=';'+JSON.stringify(keys.map((_,id)=>'\x01'+id));
  plugin.generateBundle({},bundle);
  const englishUrl='data:text/javascript;base64,'+Buffer.from(bundle['en-US'].code).toString('base64');
  const {default:packedEnglish,messageKeys}=await import(englishUrl);
  assert.deepEqual(messageKeys,[...keys].sort());assert.deepEqual(packedEnglish,english);
  for(const code of ['fr','es']){
    const {default:catalog}=await import('../mock/locales/'+code+'.ts');
    const module=bundle[code].code.replace('./en-US.ts',englishUrl);
    const {default:packed}=await import('data:text/javascript;base64,'+Buffer.from(module).toString('base64'));
    keys.forEach(key=>assert.equal(packed[key]??packedEnglish[key],catalog[key],code+': '+key));
  }
});

test('installed language selection decodes each optional catalog once and preserves every message', async () => {
  const plugin = (await config).default({mode:'panel'}).plugins[0];
  const {default:english} = await import('../mock/locales/en-US.ts');
  const keys = Object.keys(english);
  const bundle = {
    en: {type:'chunk',fileName:'en.js',code:plugin.transform('', '/mock/locales/en-US.ts')},
    loaders: {type:'chunk',fileName:'loaders.js',code:plugin.transform('', '/mock/catalog-loaders.ts')},
  };
  // Mark every ID used so this test compares the whole source catalog.
  bundle.en.code += ';' + JSON.stringify(keys.map((_,id) => '\x01'+id));
  plugin.generateBundle({},bundle);
  const moduleUrl = text => 'data:text/javascript;base64,' + Buffer.from(text).toString('base64');
  const en = moduleUrl(bundle.en.code);
  const measured = moduleUrl(`
    import {messageKeys,unpack as decode} from "${en}";
    export {messageKeys};
    export let calls = 0;
    export function unpack(...args) { calls++; return decode(...args); }
  `);
  const meter = await import(measured);
  const {optionalCatalogs} = await import(moduleUrl(bundle.loaders.code.replace('./locales/en-US.ts',measured)));
  assert.equal(meter.calls, 0);
  assert.deepEqual(Object.keys(optionalCatalogs).sort(), ['es','fr']);
  for (const code of ['fr','es']) {
    const {default:source} = await import('../mock/locales/'+code+'.ts');
    const before = meter.calls;
    const catalog = await optionalCatalogs[code]();
    assert.equal(meter.calls, before + 1);
    assert.strictEqual(await optionalCatalogs[code](), catalog);
    assert.equal(meter.calls, before + 1);
    for (const key of keys) assert.equal(catalog[key] ?? english[key], source[key], code+': '+key);
  }
});

test('catalog word packing roundtrips escaped tokens, Unicode and formatting without ambiguity',async()=>{
 const {packCatalogText,catalogDecoder}=await import('../tools/pack-catalog-text.mts');
 const {unpack}=await import('data:text/javascript;base64,'+Buffer.from(catalogDecoder()).toString('base64'));
 for(const input of ['', '~0 ~~ ~7 ~8 ~x', '\u0001\n{0} %s \\"', 'éclairage configuración '.repeat(30)+'~0 ~~\n', 'controller address connection '.repeat(50)+'~7']){
  const packed=packCatalogText(input);assert.equal(unpack(packed.text,packed.words),input);assert.deepEqual(packCatalogText(input),packed);
 }
 const letters = 'abcdefghijklmnopqrstuvwxyz';
 const manyWords = [...letters].flatMap(letter => ['fixture','configuration','éclairage'].map(prefix => prefix + letter));
 const input = manyWords.join(' ').repeat(20) + ' ~~ ~A ~z';
 const packed = packCatalogText(input);
 assert.match(packed.text, /(?<!~)~[A-Z]/);
 assert.equal(unpack(packed.text,packed.words),input);
});

test('embedded catalog pruning preserves IDs, dynamic patterns, wire errors and cache identity',async()=>{
 const plugin=(await config).default({mode:'panel'}).plugins[0];
 const {default:english}=await import('../mock/locales/en-US.ts');
 const keys=Object.keys(english), selected=keys.indexOf('Saved controllers'), unused=keys.indexOf('Find a PixLite on Ethernet, add it to your draft, then save.');
 const bundle={en:{type:'chunk',fileName:'en.js',code:plugin.transform('', '/mock/locales/en-US.ts')+';'+JSON.stringify('\x01'+selected)+';'+JSON.stringify('The panel access code is incorrect.')}};
 plugin.generateBundle({},bundle);
 const {default:packed,messageKeys}=await import('data:text/javascript;base64,'+Buffer.from(bundle.en.code).toString('base64'));
 assert(messageKeys.includes(keys[selected]));assert(!messageKeys.includes(keys[unused]));
 assert.equal(packed['Find a PixLite on Ethernet, add it to your draft, then save.'],undefined);
 assert.equal(packed['The panel access code is incorrect.'],english['The panel access code is incorrect.']);
 for(const key of keys.filter(key=>/\{\d+\}/.test(key)))assert.equal(packed[key],english[key]);
 assert(!/__PANEL_(?:EN_KEYS|EN_OVERRIDES)__/.test(bundle.en.code));
 const fr=(await import('../mock/locales/fr.ts')).default,original=fr['Saved controllers'],before=plugin.augmentChunkHash();
 try{fr['Saved controllers']=original+' changed';assert.notEqual(plugin.augmentChunkHash(),before);}finally{fr['Saved controllers']=original;}
 assert.equal(plugin.augmentChunkHash(),before);
});

test('embedded wire error compaction keeps canonical English independently of the view language',async()=>{
 const plugin=(await config).default({mode:'panel'}).plugins[0];
 const error='The panel access code is incorrect.';
 const compiled=plugin.transform('export function fail(){throw new Error('+JSON.stringify(error)+')}', '/panel-web/example.ts');
 const bundle={en:{type:'chunk',fileName:'en.js',code:plugin.transform('', '/mock/locales/en-US.ts')},api:{type:'chunk',fileName:'api.js',code:compiled}};
 plugin.generateBundle({},bundle);
 const dataModule=code=>'data:text/javascript;base64,'+Buffer.from(code).toString('base64');
 const {transpileModule,ModuleKind,ScriptTarget}=require('typescript');
 const i18nSource=readFileSync(resolve(__dirname,'../mock/i18n.ts'),'utf8')
   .replace('./locales/en-US.ts',dataModule(bundle.en.code))
   .replace('./catalog-loaders.ts',pathToFileURL(resolve(__dirname,'../mock/catalog-loaders.ts')).href);
 const compiledI18n=dataModule(transpileModule(i18nSource,{compilerOptions:{module:ModuleKind.ESNext,target:ScriptTarget.ES2022}}).outputText);
 const api=await import(dataModule(bundle.api.code.replace('../mock/i18n.ts',compiledI18n)));
 const L=await import(compiledI18n);global.document={documentElement:{}};
 try{
  L.activate('fr',(await import('../mock/locales/fr.ts')).default);
  assert.throws(()=>api.fail(),{message:error});
  assert.notEqual(L.message(error),error);
 }finally{L.reset();delete global.document;}
});

test('only the installed panel build allows same-origin profile requests', async () => {
  const make = (await config).default;
  const html = `<meta content="connect-src 'none'">`;
  for (const mode of ['production','embedded','panel']) {
    const build = make({mode});
    assert.equal(build.define.__PANEL_PROFILE__, String(mode === 'panel'));
    assert.match(build.plugins[0].transformIndexHtml(html), mode === 'panel' ? /connect-src 'self'/ : /connect-src 'none'/);
  }
});

test('installed discovery validates and deduplicates candidate identities', async () => {
  const {decodeDiscovery} = await import('../panel-web/discovery.ts');
  const controller = {mac:'02abcdef0001', ip:'192.0.2.44', model:'PixLite A4-S Mk3'};
  assert.deepEqual(decodeDiscovery([]), []);
  assert.deepEqual(decodeDiscovery([controller]), [{...controller,mac:'02ABCDEF0001'}]);
  for (const value of [
    {}, [null], [{...controller,ip:'192.0.2.256'}], [{...controller,ip:'192.00.2.44'}],
    [{...controller,model:'Invalid\nmodel'}], [controller,{...controller,mac:'02ABCDEF0001'}],
    Array(17).fill(controller),
  ]) assert.throws(() => decodeDiscovery(value), /controller/i);
});

test('shared panel observations bind every target and missing slot to the saved profile', async () => {
  const {decodeObservations, readPanelObservations} = await import('../panel-web/observations.ts');
  const controller = {mac:'02ABCDEF0001', ip:'192.0.2.44', model:'PixLite Mk3'};
  const profile = {revision:7,controllers:[controller],pages:[{cues:[{playback:{mac:controller.mac,file:'Show.scn'}}]}]};
  const row = {mac:controller.mac,phase:'online',blocked:false};
  const valid = {revision:7,controllers:[row],missingCueSlots:[0]};
  assert.deepEqual(decodeObservations(valid,profile),valid);
  for (const demo of [false, true]) assert.equal(decodeObservations({...valid,demo},profile).demo,demo);
  for (const phase of ['unverified','online','reconnecting','offline','access']) {
    assert.equal(decodeObservations({...valid,controllers:[{...row,phase,blocked:true}]},profile).controllers[0].phase,phase);
  }
  for (const invalid of [
    null, [], {}, {...valid,revision:'7'}, {...valid,revision:8}, {...valid,controllers:[]},
    {...valid,demo:'true'}, {...valid,demo:null},
    {...valid,controllers:[row,row]}, {...valid,controllers:[null]}, {...valid,controllers:[{...row,mac:'02ABCDEF0002'}]},
    {...valid,controllers:[{...row,phase:'Online'}]}, {...valid,controllers:[{...row,blocked:0}]},
    ...['reconnecting','offline','access'].map(phase=>({...valid,controllers:[{...row,phase}]})),
    ...[[0,0],[1],[47],[-1],[.5],['0'],[null],Array(49).fill(0)].map(missingCueSlots=>({...valid,missingCueSlots})),
  ]) assert.throws(()=>decodeObservations(invalid,profile),/observations/);
  const originalFetch = globalThis.fetch;
  const originalLocation = Object.getOwnPropertyDescriptor(globalThis,'location');
  const session = {code:'123456',profile};
  let body = JSON.stringify(valid), responseStatus = 200;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch = async (url,options) => {
    assert.equal(url,'/api/observations');
    assert.deepEqual(options.headers,{Authorization:'Basic '+btoa('admin:123456'),'X-Advatek-Profile':'1'});
    assert.equal(options.credentials,'omit'); assert.equal(options.redirect,'error'); assert.equal(options.cache,'no-store');
    assert.equal(options.body,undefined); assert.ok(options.signal instanceof AbortSignal);
    return new Response(body,{status:responseStatus});
  };
  try {
    assert.deepEqual(await readPanelObservations(session,new AbortController().signal),valid);
    body=' '.repeat(4097);
    await assert.rejects(readPanelObservations(session,new AbortController().signal),/too large/);
    responseStatus=503;
    await assert.rejects(readPanelObservations(session,new AbortController().signal),/unavailable/);
    globalThis.location.protocol='http:';
    responseStatus=200; body=JSON.stringify(valid);
    assert.deepEqual(await readPanelObservations(session,new AbortController().signal),valid);
    globalThis.location.protocol='file:';
    await assert.rejects(readPanelObservations(session,new AbortController().signal),/Sign in/);
  } finally {
    globalThis.fetch=originalFetch;
    if(originalLocation) Object.defineProperty(globalThis,'location',originalLocation); else delete globalThis.location;
  }
});

test('installed power readings preserve unknown values and reject malformed capability data', async () => {
  const {verifyPanelController} = await import('../panel-web/discovery.ts');
  const originalFetch = globalThis.fetch;
  const originalLocation = Object.getOwnPropertyDescriptor(globalThis,'location');
  const valid = {electronicFuse:true,portVoltage:false,banksMillivolts:[0,null],
    ports:Array.from({length:4},()=>({currentMilliamps:0,voltageMillivolts:12000,fuse:'unknown'}))};
  let sample = valid;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch = async () => Response.json({apiMinor:9,playbackEnabled:false,status:null,
    catalogue:'complete',files:[],power:sample});
  try {
    const report = await verifyPanelController('123456','02ABCDEF0001',1,'');
    assert.deepEqual(report.power.banksMillivolts,[0,null]);
    assert.equal(report.power.ports[0].currentMilliamps,0);
    assert.equal(report.power.ports[0].voltageMillivolts,null);
    assert.equal(report.power.ports[0].fuse,'unknown');
    for (const invalid of [
      {...valid,electronicFuse:1}, {...valid,portVoltage:'false'}, {...valid,banksMillivolts:[0,-1]},
      {...valid,ports:valid.ports.slice(1)},
      {...valid,ports:[{...valid.ports[0],currentMilliamps:false},...valid.ports.slice(1)]},
      {...valid,ports:[{...valid.ports[0],fuse:'blown'},...valid.ports.slice(1)]},
    ]) {
      sample = invalid;
      assert.equal((await verifyPanelController('123456','02ABCDEF0001',1,'')).power,null);
    }
  } finally {
    globalThis.fetch = originalFetch;
    if (originalLocation) Object.defineProperty(globalThis,'location',originalLocation);
    else delete globalThis.location;
  }
});

test('installed Colour validates layouts and sends only an explicit captured channel array', async () => {
  const {decodeColourLayout,physicalColourChannels,readPanelColourLayout}=await import('../panel-web/colour.ts');
  const {playPanelMedia}=await import('../panel-web/discovery.ts');
  const layout=decodeColourLayout({pixelType:'WS2811',channels:5,playbackEnabled:true});
  for(const bad of [null,[],{}, {...layout,channels:6},{...layout,channels:'5'}, {...layout,playbackEnabled:1},
      {...layout,pixelType:'WS2811\n'}, {...layout,pixelType:' WS2811'}, {...layout,pixelType:'x'.repeat(64)}]) {
    assert.throws(()=>decodeColourLayout(bad),/pixel layout/);
  }
  assert.deepEqual(physicalColourChannels(layout,'warm-cool',[1,2,3,4,5]),[1,2,3,4,5]);
  assert.deepEqual(physicalColourChannels(layout,'cool-warm',[1,2,3,4,5]),[1,2,3,5,4]);
  assert.deepEqual(physicalColourChannels(layout,'unassigned',[1,2,3,4,5]),[1,2,3,4,5]);
  assert.throws(()=>physicalColourChannels(layout,'unassigned',[1,2,3]),/selection/);
  assert.throws(()=>physicalColourChannels(layout,'unassigned',[1,2,3,4,256]),/selection/);
  assert.throws(()=>physicalColourChannels(layout,'infer',[1,2,3,4,5]),/assignment/);
  const previousFetch=globalThis.fetch, previousLocation=Object.getOwnPropertyDescriptor(globalThis,'location');
  const requests=[];
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch=async(route,options)=>{requests.push({route,options});return Response.json(route.endsWith('verify')?layout:{outcome:'verified'});};
  try {
    const signal=new AbortController().signal;
    assert.deepEqual(await readPanelColourLayout('123456','02ABCDEF0001',8,'fixture',signal),layout);
    assert.equal(requests[0].route,'/api/controllers/verify');
    assert.equal(requests[0].options.headers['X-Advatek-Colour-Layout'],'1');
    assert.equal(requests[0].options.body,'fixture');
    const command={mac:'02ABCDEF0001',revision:8,action:'colour',pixelType:'WS2811',channels:[1,2,3,5,4]};
    assert.equal(await playPanelMedia('123456',command,'fixture',signal),'verified');
    command.channels[0]=255;
    assert.deepEqual(JSON.parse(requests[1].options.body),{action:'colour',pixelType:'WS2811',channels:[1,2,3,5,4],password:'fixture'});
    for(const entry of requests) {
      assert.equal(entry.options.credentials,'omit');assert.equal(entry.options.redirect,'error');assert.equal(entry.options.cache,'no-store');
    }
    await assert.rejects(playPanelMedia('123456',{...command,pixelType:'WS2811\n'},'fixture',signal),/selection/);
    await assert.rejects(playPanelMedia('123456',{...command,channels:[1,2,3,4,256]},'fixture',signal),/selection/);
    assert.equal(requests.length,2);
  } finally {
    globalThis.fetch=previousFetch;
    if(previousLocation)Object.defineProperty(globalThis,'location',previousLocation);else delete globalThis.location;
  }
});

test('installed intensity reads explicit outputs and sends captured set or release requests only', async () => {
  const {ControllerReadError,readPanelIntensity,playPanelMedia}=await import('../panel-web/discovery.ts');
  const previousFetch=globalThis.fetch,previousLocation=Object.getOwnPropertyDescriptor(globalThis,'location');
  const outputs=[{output:0,highPriority:false,liveFactor:0,programmedFactor:96},
    {output:3,highPriority:true,liveFactor:255,programmedFactor:128}];
  let response={intensity:outputs,playbackEnabled:true};
  const requests=[];
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch=async(url,options)=>{requests.push({url,options});return Response.json(url.endsWith('/play')?{outcome:'verified'}:response);};
  try {
    const signal=new AbortController().signal;
    assert.deepEqual(await readPanelIntensity('123456','02ABCDEF0001',8,'fixture',signal),{outputs,playbackEnabled:true});
    assert.equal(requests[0].options.headers['X-Advatek-Intensity'],'1');
    assert.equal(requests[0].options.headers['X-Advatek-Colour-Layout'],undefined);
    assert.equal(requests[0].options.body,'fixture');
    for(const intensity of [[],[outputs[0],outputs[0]],[{...outputs[0],output:9}],
      [{...outputs[0],highPriority:1}],[{...outputs[0],liveFactor:null}],[{...outputs[0],programmedFactor:256}]]) {
      response={intensity,playbackEnabled:true};
      await assert.rejects(readPanelIntensity('123456','02ABCDEF0001',8,'fixture',signal),error=>error instanceof ControllerReadError&&error.reason==='protocol');
    }
    const command={action:'intensity-set',mac:'02ABCDEF0001',revision:8,output:3,percent:37};
    assert.equal(await playPanelMedia('123456',command,'fixture',signal),'verified');
    command.percent=99;
    assert.deepEqual(JSON.parse(requests.at(-1).options.body),{action:'intensity-set',output:3,percent:37,password:'fixture'});
    assert.equal(await playPanelMedia('123456',{...command,action:'intensity-release'},'fixture',signal),'verified');
    assert.deepEqual(JSON.parse(requests.at(-1).options.body),{action:'intensity-release',output:3,password:'fixture'});
    const count=requests.length;
    for(const invalid of [{...command,output:9},{...command,output:-1},{...command,output:.5},
      {...command,percent:101},{...command,percent:-1},{...command,percent:'37'},{...command,percent:37.5}])
      await assert.rejects(playPanelMedia('123456',invalid,'fixture',signal),/selection/);
    assert.equal(requests.length,count);
    for(const {options} of requests) {
      assert.equal(options.credentials,'omit');assert.equal(options.redirect,'error');assert.equal(options.cache,'no-store');
      assert.ok(options.signal instanceof AbortSignal);
    }
  } finally {
    globalThis.fetch=previousFetch;
    if(previousLocation)Object.defineProperty(globalThis,'location',previousLocation);else delete globalThis.location;
  }
});

test('installed Colour settings migrate, preserve per-MAC white roles and reject unknown assignments', async () => {
  const {default:model} = await import('../mock/model.ts');
  const {openPanelProfile,applyPanelProfile,savePanelProfile,exportPanelBackup,readPanelBackup} = await import('../panel-web/cue-profile.ts');
  const catalogue = model.defaults();
  const first = {mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3'};
  const second = {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite Mk3'};
  let stored = {schemaVersion:7,revision:9,homePage:0,brightness:85,powerPageEnabled:false,
    idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',controllers:[{...first,whiteOrder:'cool-warm'},second],
    pages:catalogue.pages.map(page=>({id:page.id,name:page.name,
      cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,playback:null}))}))};
  const originalFetch = globalThis.fetch, originalLocation = Object.getOwnPropertyDescriptor(globalThis,'location');
  let writes = 0;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch = async(route,options)=>{
    assert.equal(route,'/api/profile');
    if(options.method==='PUT') { ++writes; stored={...JSON.parse(options.body),revision:stored.revision+1}; }
    return Response.json(stored);
  };
  try {
    const migrated = await openPanelProfile('123456',catalogue);
    assert.equal(migrated.profile.schemaVersion,11);
    assert.equal(migrated.profile.colourPageEnabled,true);
    assert.deepEqual(migrated.profile.controllers.map(c=>c.whiteOrder),['unassigned','unassigned']);
    assert.equal(writes,0);
    stored={...stored,schemaVersion:8,colourPageEnabled:false,
      controllers:[{...first,whiteOrder:'warm-cool'},{...second,whiteOrder:'cool-warm'}]};
    const session=await openPanelProfile('123456',catalogue);
    const original=applyPanelProfile(catalogue,session.profile), draft=model.clone(original);
    draft.display.colourPageEnabled=true;
    const saved=await savePanelProfile(session,original,draft,catalogue,[...session.profile.controllers].reverse());
    assert.equal(writes,1);
    assert.equal(saved.profile.controllers.find(c=>c.mac===first.mac).whiteOrder,'warm-cool');
    assert.equal(saved.profile.controllers.find(c=>c.mac===second.mac).whiteOrder,'cool-warm');
    const backup=exportPanelBackup(saved,catalogue);
    assert.deepEqual(readPanelBackup(backup,saved,catalogue),saved.profile);
    for(const whiteOrder of ['from-product-name','W warm',null,1]) {
      const invalid=JSON.parse(backup);
      invalid.settings.controllers[0].whiteOrder=whiteOrder;
      assert.throws(()=>readPanelBackup(JSON.stringify(invalid),saved,catalogue),/white channel/);
    }
    const missing=JSON.parse(backup);
    delete missing.settings.controllers[0].whiteOrder;
    assert.throws(()=>readPanelBackup(JSON.stringify(missing),saved,catalogue),/Missing white channel/);
    for(const colourPageEnabled of [1,'false',null]) {
      const invalid=JSON.parse(backup);
      invalid.settings.colourPageEnabled=colourPageEnabled;
      assert.throws(()=>readPanelBackup(JSON.stringify(invalid),saved,catalogue),/incompatible/);
    }
    assert.equal(writes,1);
  } finally {
    globalThis.fetch=originalFetch;
    if(originalLocation)Object.defineProperty(globalThis,'location',originalLocation);
    else delete globalThis.location;
  }
});

test('installed cue layouts round-trip stable IDs and reject unsupported action edits', async () => {
  const {default:model} = await import('../mock/model.ts');
  const {applyPanelProfile,openPanelProfile,savePanelProfile} = await import('../panel-web/cue-profile.ts');
  const catalogue = model.defaults();
  const initial = {
    schemaVersion: 6, revision: 6, homePage: 0, brightness: 85,
    idleMinutes: 5, wakeEnabled: true, wakeTitle: 'Touch to wake',
    controllers: [],
    pages: catalogue.pages.map(page => ({
      id:page.id, name:page.name, cues:page.cues.map(cue => ({id:cue.id,label:cue.label,visible:true,playback:null})),
    })),
  };
  const originalFetch = globalThis.fetch;
  const originalLocation = Object.getOwnPropertyDescriptor(globalThis,'location');
  let stored = initial, writes = 0;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch = async (route, options) => {
    assert.equal(route,'/api/profile');
    if (options.method === 'PUT') {
      writes++;
      const body = JSON.parse(options.body);
      assert.equal(body.revision,stored.revision);
      stored = {...body,revision:body.revision+1};
    }
    return Response.json(stored);
  };
  try {
    const session = await openPanelProfile('123456',catalogue);
    const original = applyPanelProfile(catalogue,session.profile);
    const draft = model.clone(original);
    const cue = draft.pages[0].cues.shift();
    cue.visible = false;
    cue.icon = 'cog'; cue.accent = '#1234AB'; cue.accentMode = 'fixed';
    draft.pages[0].cues.reverse();
    draft.pages.push({id:'moved-page',name:'Moved',cues:[cue]});
    draft.display.home = 'moved-page';
    draft.display.idle = 15;
    draft.display.appearance.wakeEnabled = false;
    draft.display.appearance.wakeTitle = 'Tap for venue controls';
    draft.display.powerPageEnabled = false;
    draft.display.colourPageEnabled = false;
    assert.deepEqual(model.validateConfig(draft),[]);
    const saved = await savePanelProfile(session,original,draft,catalogue,[]);
    const readback = applyPanelProfile(catalogue,saved.profile);
    assert.deepEqual(readback,{...draft,revision:7});
    assert.equal(stored.schemaVersion,11);
    assert.equal(stored.powerPageEnabled,false);
    assert.equal(stored.colourPageEnabled,false);
    assert.equal(readback.pages[2].cues[0].target,catalogue.pages[0].cues[0].target);
    const badIcon = model.clone(readback);
    badIcon.pages[2].cues[0].icon = 'unknown-icon';
    await assert.rejects(savePanelProfile(saved,readback,badIcon,catalogue,[]),/supported cue icon/);
    const changedAction = model.clone(readback);
    changedAction.pages[2].cues[0].repeat = 'once';
    await assert.rejects(savePanelProfile(saved,readback,changedAction,catalogue,[]),/Cue actions outside playback/);
    const duplicate = model.clone(readback);
    duplicate.pages[1].cues.push(duplicate.pages[2].cues[0]);
    await assert.rejects(savePanelProfile(saved,readback,duplicate,catalogue,[]),/unique cue IDs/);
    const unsupported = model.clone(readback);
    unsupported.display.idle = 2;
    await assert.rejects(savePanelProfile(saved,readback,unsupported,catalogue,[]),/incompatible/);
    assert.equal(writes,1);
  } finally {
    globalThis.fetch = originalFetch;
    if (originalLocation) Object.defineProperty(globalThis,'location',originalLocation);
    else delete globalThis.location;
  }
});

test('installed Ethernet drafts are pure and trial commands require typed responses and explicit same-origin requests', async () => {
  const api = require('../panel-web/ethernet.ts');
  const originalFetch = globalThis.fetch, originalLocation = Object.getOwnPropertyDescriptor(globalThis, 'location');
  const requests = [], controller = new AbortController();
  Object.defineProperty(globalThis, 'location', {configurable: true, value: {protocol: 'http:'}});
  let reply = {state: 'none'};
  globalThis.fetch = async (url, options) => {
    requests.push({url, options});
    return Response.json(reply, {status: options.method === 'POST' ? 202 : 200});
  };
  try {
    const draft = {mode: 'static', ipv4: '192.0.2.55', netmask: '255.255.255.0', gateway: '', dns: ''};
    assert.deepEqual(api.ethernetDraftSettings(draft), {mode: 'static', ipv4: '192.0.2.55', netmask: '255.255.255.0', gateway: null, dns: null});
    assert.throws(() => api.ethernetDraftSettings({...draft, ipv4: '192.0.2.0'}));
    assert.throws(() => api.ethernetDraftSettings({...draft, netmask: '255.0.255.0'}));
    assert.equal(requests.length, 0);
    assert.deepEqual(await api.readPanelNetworkChange('314159', controller.signal), {state: 'none'});
    const token = '0123456789abcdef0123456789abcdef';
    reply = {state: 'trial', token, revision: 7, remainingMs: 119999,
      candidate: {mode: 'static', ipv4: draft.ipv4, netmask: draft.netmask, gateway: null, dns: null}};
    const current = await api.readPanelNetworkChange('314159', controller.signal);
    assert.equal(current.token, token);
    for (const field of [{state: ['trial']}, {revision: 0}, {token: token + 'a'}, {token: token + '\n'}, {remainingMs: 120001},
      {candidate: {mode: 'wifi'}}, {unknown: true}]) {
      const valid = reply; reply = {...reply, ...field};
      await assert.rejects(api.readPanelNetworkChange('314159', controller.signal));
      reply = valid;
    }
    reply = {token};
    assert.equal(await api.requestPanelNetwork('314159', {operation: 'apply', revision: 7, settings: api.ethernetDraftSettings(draft)}, controller.signal), token);
    const request = requests.at(-1);
    assert.equal(request.url, '/api/network/change');
    assert.equal(request.options.credentials, 'omit');
    assert.equal(request.options.redirect, 'error');
    assert.equal(request.options.headers.Authorization, 'Basic ' + btoa('admin:314159'));
    assert.deepEqual(JSON.parse(request.options.body), {operation: 'apply', revision: 7,
      settings: {mode: 'static', ipv4: draft.ipv4, netmask: draft.netmask, gateway: null, dns: null}});
    await api.requestPanelNetwork('314159', {operation: 'keep', revision: 7, token}, controller.signal);
    assert.deepEqual(JSON.parse(requests.at(-1).options.body), {operation: 'keep', revision: 7, token});
    const count = requests.length;
    await assert.rejects(api.requestPanelNetwork('314159', {operation: 'keep', revision: 7, token: 'bad'}, controller.signal));
    await assert.rejects(api.requestPanelNetwork('314159', {operation: 'keep', revision: 7, token: token + '\n'}, controller.signal));
    assert.equal(requests.length, count);
    globalThis.fetch = async () => new Response('Unauthorized', {status: 401});
    await assert.rejects(api.readPanelEthernet('314159', controller.signal), api.PanelEthernetAccessError);
    await assert.rejects(api.readPanelNetworkChange('314159', controller.signal), api.PanelEthernetAccessError);
    await assert.rejects(api.requestPanelNetwork('314159', {operation: 'keep', revision: 7, token}, controller.signal), api.PanelEthernetAccessError);
  } finally {
    globalThis.fetch = originalFetch;
    if (originalLocation) Object.defineProperty(globalThis, 'location', originalLocation); else delete globalThis.location;
  }
});

test('installed ADAR compatibility uses explicit authenticated saves and strict returned policy', async () => {
  const {panelAdarPolicy, validAdarName} = require('../panel-web/adar.ts');
  const {PanelEthernetAccessError} = require('../panel-web/ethernet.ts');
  const originalFetch = globalThis.fetch, originalLocation = Object.getOwnPropertyDescriptor(globalThis, 'location');
  Object.defineProperty(globalThis, 'location', {configurable: true, value: {protocol: 'http:'}});
  const requests = [], signal = new AbortController().signal;
  let policy = {available: true, enabled: false, name: 'Advatek Touch Panel', epoch: 1};
  globalThis.fetch = async (url, options) => { requests.push({url, options}); return Response.json(policy); };
  try {
    assert.equal(validAdarName('Lobby panel'), true);
    for (const bad of ['', 'a'.repeat(33), 'Panel\n', 'Pañel']) assert.equal(validAdarName(bad), false);
    assert.deepEqual(await panelAdarPolicy('314159', signal), policy);
    const good = policy;
    for (const changed of [{available: 1}, {enabled: 0}, {epoch: 0}, {epoch: 1.5}, {name: 'Panel\n'}, {unknown: true}]) {
      policy = {...good, ...changed}; await assert.rejects(panelAdarPolicy('314159', signal));
    }
    policy = {available: true, enabled: true, name: 'Lobby panel', epoch: 2};
    const update = {enabled: true, name: 'Lobby panel', epoch: 1};
    assert.deepEqual(await panelAdarPolicy('314159', signal, update), policy);
    const last = requests.at(-1);
    assert.equal(last.url, '/api/adar'); assert.equal(last.options.method, 'PUT');
    assert.equal(last.options.redirect, 'error'); assert.equal(last.options.credentials, 'omit');
    assert.deepEqual(JSON.parse(last.options.body), update);
    assert.equal(last.options.headers.Authorization, 'Basic ' + btoa('admin:314159'));
    const count = requests.length;
    await assert.rejects(panelAdarPolicy('314159', signal, {...update, enabled: 1}));
    assert.equal(requests.length, count);
    await assert.rejects(panelAdarPolicy('314159', signal, {...update, epoch: 2}));
    globalThis.fetch = async () => new Response('Unauthorized', {status: 401});
    await assert.rejects(panelAdarPolicy('314159', signal), PanelEthernetAccessError);
  } finally {
    globalThis.fetch = originalFetch;
    if (originalLocation) Object.defineProperty(globalThis, 'location', originalLocation); else delete globalThis.location;
  }
});


test('installed web code accepts a complete hardware MAC and rejects separators or truncated values',async()=>{
  const {validPanelCode}=await import('../panel-web/cue-profile.ts');
  for(const code of ['02ABCDEF1234','02abcdef1234','314159','27182818']) assert.equal(validPanelCode(code),true,code);
  for(const code of ['0000','02:AB:CD:EF:12:34','02ABCDEF123','02ABCDEF12345','02ABCDEG1234','02ABCDEF1234\n',' 02ABCDEF1234']) assert.equal(validPanelCode(code),false,code);
});


test('custom web replacements refuse a MAC or trailing newline before sending',async()=>{
  const {changePanelCode}=await import('../panel-web/cue-profile.ts');
  const oldFetch=globalThis.fetch,oldLocation=globalThis.location;let calls=0;
  globalThis.location={protocol:'http:'};globalThis.fetch=async()=>{calls++;return new Response('',{status:200});};
  try {
    for(const code of ['02ABCDEF1234','123456\n','1234567\n']) await assert.rejects(changePanelCode('02ABCDEF1234',code));
    assert.equal(calls,0);
  } finally {globalThis.fetch=oldFetch;if(oldLocation)globalThis.location=oldLocation;else delete globalThis.location;}
});


test('cue additions use exact membership, preserve order and reject stale selections',async()=>{
 const {planCueAddition}=await import('../panel-web/groups.ts');
 const devices=['c','b','a','d'].map(mac=>({mac}));
 const groups=Array.from({length:8},(_,i)=>({id:'g'+i,name:'Zone '+i,members:['b','a']}));
 groups[7].members=['c','b','a'];
 const saved=structuredClone(groups);
 assert.equal(planCueAddition([...devices,devices[0]],[],['a'],'all'),undefined);
 assert.equal(planCueAddition([...devices,devices[0]],[],['a','gone'],'c'),undefined);
 const plan=planCueAddition(devices,groups,['a','b'],'c');
 assert.equal(plan.match,groups[7]);
 assert.deepEqual(plan.members,['c','b','a']);
 assert.deepEqual(groups,saved);
 assert.equal(planCueAddition(devices,groups,['a','b'],'d'),undefined);
 assert.equal(planCueAddition(devices,groups,['a'],'all'),undefined);
 const complete={id:'full',name:'All',members:['a','b','c','d']};
 const all=planCueAddition(devices,[...groups.slice(0,7),complete],['a','b'],'all');
 assert.equal(all.match,complete);
 assert.deepEqual(all.members,['c','b','a','d']);
 assert.equal(all.added,2);
 for(const old of [[],['missing'],['a','a'],['a','b','c'],complete.members])
  assert.equal(planCueAddition(devices,[],old,'all'),undefined);
 assert.equal(planCueAddition(Array.from({length:17},(_,i)=>({mac:String(i)})),[],['1'],'all'),undefined);
 assert.deepEqual(planCueAddition(devices,[],['a','b'],'d').members,['b','a','d']);
 for(const [members,mac] of [[[],'a'],[['a'],'a'],[['a'],'missing'],[['missing'],'a'],[['a','a'],'b']])
  assert.equal(planCueAddition(devices,[],members,mac),undefined);
});

test('installed groups are bounded, MAC-bound and canonical across roster reordering',async()=>{
 const {decodePanelGroups}=await import('../panel-web/groups.ts');
 const controllers=[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3'},
  {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite Mk3'}];
 const group={id:'lobby',name:'Lobby',members:controllers.map(c=>c.mac).reverse()};
 assert.deepEqual(decodePanelGroups([group],controllers)[0].members,controllers.map(c=>c.mac));
 assert.deepEqual(decodePanelGroups([group],[...controllers].reverse())[0].members,group.members);
 for(const groups of [[{...group,members:[]}],[{...group,members:[group.members[0],group.members[0]]}],
  [{...group,members:['02ABCDEF0003']}],[{...group,id:'lobby\n'}],[{...group,name:' Lobby'}],
  [{...group,name:'x'.repeat(25)}],[group,group],Array.from({length:9},(_,i)=>({...group,id:'g'+i})),
  [{...group,hidden:true}]]) assert.throws(()=>decodePanelGroups(groups,controllers));
});


test('installed group cue bindings preserve distinct files, missing selections and strict targets', async()=>{
 const {decodeGroupCue,openPanelProfile,applyPanelProfile,savePanelProfile,exportPanelBackup,readPanelBackup}=await import('../panel-web/cue-profile.ts');
 const {default:M}=await import('../mock/model.ts');
 const layout=M.defaults();
 const controllers=[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3',whiteOrder:'unassigned'},
  {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite Mk3',whiteOrder:'unassigned'}];
 const groups=[{id:'lobby',name:'Lobby',members:controllers.map(c=>c.mac)}];
 const binding={group:'lobby',kind:'file',mediaType:'scene',loop:true,files:[{mac:controllers[1].mac,file:'Bar.scn'},
  {mac:controllers[0].mac,file:'Lobby.scn'}],colour:null};
 assert.deepEqual(decodeGroupCue(binding,groups).files,binding.files.toReversed());
 assert.equal(decodeGroupCue({...binding,files:binding.files.map(f=>({...f,file:''}))},groups).files[0].file,'');
 for(const change of [{group:'unknown'},{kind:'file\n'},{loop:1},{files:binding.files.slice(1)},
  {files:[binding.files[0],binding.files[0]]},{files:binding.files.map(f=>({...f,file:'Wrong.pl'}))},
  {colour:{}},{hidden:true}]) assert.throws(()=>decodeGroupCue({...binding,...change},groups));
 for(const kind of ['live','blank','colour']) {
  const selected={...binding,kind,loop:false,mediaType:null,files:null,
   colour:kind==='colour'?{pixelType:'WS2811',channels:3,whiteMode:'raw',values:[128,64,32]}:null};
  assert.equal(decodeGroupCue(selected,groups).kind,kind);
  assert.throws(()=>decodeGroupCue({...selected,files:[]},groups));
 }
 let stored={schemaVersion:13,revision:4,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',
  powerPageEnabled:true,colourPageEnabled:true,controllers,groups,
  pages:[{id:'main',name:'Main',cues:[{id:'cue-0000000000000001',label:'Lobby',visible:true,icon:'play',
    accent:'#F15A2C',accentMode:'theme',playback:null,groupPlayback:decodeGroupCue(binding,groups)}]}]};
 const previousFetch=globalThis.fetch,previousLocation=Object.getOwnPropertyDescriptor(globalThis,'location');
 Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'http:'}});
 let writes=0;
 globalThis.fetch=async(route,options)=>{
  assert.equal(route,'/api/profile');
  if(options.method==='PUT'){++writes;stored={...JSON.parse(options.body),revision:stored.revision+1};}
  return Response.json(stored);
 };
 try {
  const session=await openPanelProfile('123456',layout), original=applyPanelProfile(layout,session.profile),draft=M.clone(original);
  assert.equal(draft.pages[0].cues[0].panelGroupPlayback.files[1].file,'Bar.scn');
  draft.pages[0].cues[0].label='Venue';
  const saved=await savePanelProfile(session,original,draft,layout,controllers,groups);
  assert.equal(writes,1);
  const backup=exportPanelBackup(saved,layout);
  assert.deepEqual(readPanelBackup(backup,saved,layout),saved.profile);
  const invalid=JSON.parse(backup);
  invalid.settings.pages[0].cues[0].playback={mac:controllers[0].mac,file:'Lobby.scn',kind:'file',loop:true,colour:null};
  assert.throws(()=>readPanelBackup(JSON.stringify(invalid),saved,layout),/one cue target/);
  delete invalid.settings.pages[0].cues[0].groupPlayback;
  assert.throws(()=>readPanelBackup(JSON.stringify(invalid),saved,layout));
 } finally {globalThis.fetch=previousFetch;if(previousLocation)Object.defineProperty(globalThis,'location',previousLocation);else delete globalThis.location;}
});


test('installed group results retain uncertain members and reject duplicate or padded identities', async()=>{
 const {readPanelLastAction}=await import('../panel-web/discovery.ts');
 const oldFetch=globalThis.fetch,oldLocation=Object.getOwnPropertyDescriptor(globalThis,'location');
 Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'http:'}});
 const member={mac:'02ABCDEF0001',model:'PixLite Mk3',address:'192.0.2.44',file:'Lobby.scn',outcome:'Outcome unknown. Check controller.'};
 let result={outcome:'Group has unconfirmed members. See results.',action:'Play once',model:member.model,address:member.address,file:member.file,
  group:'Lobby',members:[member,{...member,mac:'02ABCDEF0002',outcome:'Blocked before sending'}]};
 globalThis.fetch=async()=>Response.json(result);
 const signal=new AbortController().signal;
 try {
  assert.equal((await readPanelLastAction('123456',signal)).members[0].outcome,member.outcome);
  // Every outcome produced by panel_group_result_label must survive decoding.
  // One bad file must not hide a different controller's successful readback.
  for(const outcome of ['Media missing','Scene missing from playlist']) {
   const second={...member,mac:'02ABCDEF0002',file:'',action:'Return to Live',outcome:'Readback confirmed'};
   result.members=[{...member,action:'Play on loop',outcome},second];
   const rows=(await readPanelLastAction('123456',signal)).members;
   assert.equal(rows[0].outcome,outcome);
   assert.equal(rows[0].action,'Play on loop');
   assert.deepEqual(rows[1],second);
  }
  for(const bad of [[member,member],[{...member,mac:member.mac+'\n'}],[{...member,outcome:'Success'}],
   [{...member,action:'Unknown'}],[{...member,action:'Blank output'}],[{...member,action:'Play once',file:''}]]) {
   result={...result,members:bad}; await assert.rejects(readPanelLastAction('123456',signal));
  }
 } finally {globalThis.fetch=oldFetch;if(oldLocation)Object.defineProperty(globalThis,'location',oldLocation);else delete globalThis.location;}
});


test('covering installed Colour layouts choose the maximum and preserve explicit white semantics',async()=>{
 const {coveringColourLayout}=await import('../panel-web/colour.ts');
 const member=(channels,order='unassigned')=>({layout:{pixelType:'Head '+channels,channels,playbackEnabled:true},order});
 for(const counts of [[3],[4],[5],[3,4],[3,5],[4,5],[3,4,5]]){
  const result=coveringColourLayout(counts.map(c=>member(c)));
  assert.equal(result.layout.channels,Math.max(...counts));assert.equal(result.order,'unassigned');
 }
 assert.equal(coveringColourLayout([member(3),member(5,'cool-warm')]).order,'warm-cool');
 assert.equal(coveringColourLayout([member(4),member(5,'cool-warm')]).order,'unassigned');
 for(const a of ['unassigned','warm-cool','cool-warm'])for(const b of ['unassigned','warm-cool','cool-warm'])
  assert.equal(coveringColourLayout([member(5,a),member(5,b)]).order,a==='unassigned'||b==='unassigned'?'unassigned':'warm-cool');
 assert.throws(()=>coveringColourLayout([]));
});


test('global installed accent saves with the profile, survives backup and leaves fixed cue and lighting values intact',async()=>{
 const api=await import('../panel-web/cue-profile.ts'),model=(await import('../mock/model.ts')).default,catalogue=model.defaults();
 let profile={schemaVersion:14,interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,groups:[],controllers:[],
  pages:catalogue.pages.map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:cue.accentMode??(cue.accent==='#F15A2C'?'theme':'fixed'),playback:null,groupPlayback:null}))}))};
 const previousFetch=global.fetch,previousLocation=global.location;global.location={protocol:'http:'};let writes=0;
 try{
  global.fetch=async(url,options)=>{assert.equal(url,'/api/profile');if(options.method==='PUT'){++writes;profile={...JSON.parse(options.body),revision:profile.revision+1};}return Response.json(profile);};
  const session=await api.openPanelProfile('123456',catalogue),original=api.applyPanelProfile(catalogue,session.profile),draft=model.clone(original);
  draft.palette.accent='#3564C8';const cues=JSON.stringify(draft.pages);
  const saved=await api.savePanelProfile(session,original,draft,catalogue,[]);
  assert.equal(writes,1);assert.equal(saved.profile.interfaceAccent,'#3564C8');assert.equal(JSON.stringify(api.applyPanelProfile(catalogue,saved.profile).pages),cues);
  const backup=api.readPanelBackup(api.exportPanelBackup(saved,catalogue),saved,catalogue);assert.equal(backup.interfaceAccent,'#3564C8');
  for(const bad of ['blue','#123','#1234567','#12345G','#123456\n',null,1]){profile.interfaceAccent=bad;await assert.rejects(api.openPanelProfile('123456',catalogue),/six-digit interface/);}
  delete profile.interfaceAccent;profile.schemaVersion=13;
  const old=await api.openPanelProfile('123456',catalogue),before=api.applyPanelProfile(catalogue,old.profile),changed=model.clone(before);changed.palette.accent='#3564C8';
  await assert.rejects(api.savePanelProfile(old,before,changed,catalogue,[]),/Update panel firmware/);assert.equal(writes,1);
 }finally{global.fetch=previousFetch;if(previousLocation===undefined)delete global.location;else global.location=previousLocation;}
});


test('public accent reads expose only a bounded hex colour and safely ignore older firmware or malformed replies',async()=>{
 const {readPanelInterfaceAccent}=await import('../panel-web/cue-profile.ts');const previous=global.fetch;
 try{
  global.fetch=async(url,options)=>{assert.equal(url,'/api/interface-accent');assert.equal(options.credentials,'omit');assert.equal(options.headers,undefined);return new Response('#3564c8');};
  assert.equal(await readPanelInterfaceAccent(),'#3564C8');
  for(const body of ['#12345','#1234567','<script>','red','#123456\n','x'.repeat(8192)]){global.fetch=async()=>new Response(body);assert.equal(await readPanelInterfaceAccent(),undefined);}
  global.fetch=async()=>new Response('',{status:404});assert.equal(await readPanelInterfaceAccent(),undefined);
  global.fetch=async()=>{throw Error('offline');};assert.equal(await readPanelInterfaceAccent(),undefined);
 }finally{global.fetch=previous;}
});


test('native language is a separate persisted device setting and survives unrelated web edits and backups',async()=>{
 const api=await import('../panel-web/cue-profile.ts'),model=(await import('../mock/model.ts')).default,catalogue=model.defaults();
 let profile={schemaVersion:15,language:'fr',interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,groups:[],controllers:[],
  pages:catalogue.pages.map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:cue.accentMode??(cue.accent==='#F15A2C'?'theme':'fixed'),playback:null,groupPlayback:null}))}))};
 const oldFetch=global.fetch,oldLocation=global.location;global.location={protocol:'http:'};let writes=0;
 try{
  global.fetch=async(url,options)=>{assert.equal(url,'/api/profile');if(options.method==='PUT'){++writes;profile={...JSON.parse(options.body),revision:profile.revision+1};}return Response.json(profile);};
  const session=await api.openPanelProfile('123456',catalogue),original=api.applyPanelProfile(catalogue,session.profile),draft=model.clone(original);
  assert.equal(original.display.language,catalogue.display.language);draft.display.brightness=80;
  const saved=await api.savePanelProfile(session,original,draft,catalogue,[]);assert.equal(saved.profile.language,'fr');assert.equal(writes,1);
  assert.equal(api.readPanelBackup(api.exportPanelBackup(saved,catalogue),saved,catalogue).language,'fr');
  for(const value of ['de','fr ',1,null,{}]){profile.language=value;await assert.rejects(api.openPanelProfile('123456',catalogue),/Unsupported interface language/);}
 }finally{global.fetch=oldFetch;if(oldLocation===undefined)delete global.location;else global.location=oldLocation;}
});

test('native preview catalog scopes do not change browser language or leak through a failed render',async()=>{
 const L=await import('../mock/i18n.ts'),before=L.current(),values=await L.load('fr');
 assert.equal(L.withCatalog('fr',values,()=>L.current()),'fr');assert.equal(L.current(),before);
 assert.throws(()=>L.withCatalog('fr',values,()=>{throw Error('render failure');}));assert.equal(L.current(),before);
});

test('custom RGB presets survive installed saves and backups and refuse unsupported or malformed profiles',async()=>{
 const api=await import('../panel-web/cue-profile.ts'),M=(await import('../mock/model.ts')).default,catalogue=M.defaults();
 let profile={schemaVersion:16,colourPresets:['#FF0000','#00FF00','#0000FF'],language:'en-US',interfaceAccent:'#F15A2C',revision:7,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,groups:[],controllers:[],
  pages:catalogue.pages.map(page=>({id:page.id,name:page.name,cues:page.cues.map(cue=>({id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:cue.accentMode??(cue.accent==='#F15A2C'?'theme':'fixed'),playback:null,groupPlayback:null}))}))};
 const oldFetch=global.fetch,oldLocation=global.location;global.location={protocol:'http:'};let writes=0;
 try{
  global.fetch=async(url,options)=>{assert.equal(url,'/api/profile');if(options.method==='PUT'){++writes;profile={...JSON.parse(options.body),revision:profile.revision+1};}return Response.json(profile);};
  const session=await api.openPanelProfile('123456',catalogue),before=api.applyPanelProfile(catalogue,session.profile),draft=M.clone(before);
  draft.display.colourPresets=['#123ABC','#000000','#FFFFFF'];
  draft.display=Object.fromEntries(Object.entries(draft.display).reverse());
  const saved=await api.savePanelProfile(session,before,draft,catalogue,[]);
  assert.deepEqual(saved.profile.colourPresets,['#123ABC','#000000','#FFFFFF']);assert.equal(writes,1);
  assert.deepEqual(api.readPanelBackup(api.exportPanelBackup(saved,catalogue),saved,catalogue).colourPresets,saved.profile.colourPresets);
  for(const value of [null,[],['#000000','#111111','#123456\n'],['#000000','#111111',1]]){profile.colourPresets=value;await assert.rejects(api.openPanelProfile('123456',catalogue),/hex colours/);}
  profile.schemaVersion=15;delete profile.colourPresets;
  const old=await api.openPanelProfile('123456',catalogue),original=api.applyPanelProfile(catalogue,old.profile),changed=M.clone(original);
  assert.deepEqual(original.display.colourPresets,['#FF0000','#00FF00','#0000FF']);changed.display.colourPresets=['#123456','#000000','#FFFFFF'];
  await assert.rejects(api.savePanelProfile(old,original,changed,catalogue,[]),/Update firmware/);assert.equal(writes,1);
 }finally{global.fetch=oldFetch;if(oldLocation===undefined)delete global.location;else global.location=oldLocation;}
});

test('schema 18 saves touch confirmation per cue and refuses legacy or oversized drafts before writing',async()=>{
  const {openPanelProfile,applyPanelProfile,savePanelProfile,exportPanelBackup,readPanelBackup} =
    await import('../panel-web/cue-profile.ts');
  const model=(await import('../mock/model.ts')).default;
  const catalogue=model.defaults();
  const page=catalogue.pages[0];
  let stored={schemaVersion:18,revision:3,homePage:0,brightness:85,idleMinutes:5,wakeEnabled:true,wakeTitle:'Touch to wake',
    language:'en-US',interfaceAccent:'#F15A2C',colourPresets:['#FF0000','#00FF00','#0000FF'],
    powerPageEnabled:true,colourPageEnabled:false,controllers:[],groups:[],
    pages:[{id:page.id,name:page.name,cues:page.cues.slice(0,2).map(cue=>({
      id:cue.id,label:cue.label,visible:true,icon:cue.icon,accent:cue.accent,accentMode:'theme',
      confirmTouch:false,playback:null,groupPlayback:null}))}]};
  const oldFetch=globalThis.fetch, oldLocation=Object.getOwnPropertyDescriptor(globalThis,'location');
  let writes=0;
  Object.defineProperty(globalThis,'location',{configurable:true,value:{protocol:'https:'}});
  globalThis.fetch=async(route,options)=>{
    assert.equal(route,'/api/profile');
    if(options.method==='PUT'){++writes;stored={...JSON.parse(options.body),revision:stored.revision+1};}
    return Response.json(stored);
  };
  try {
    const session=await openPanelProfile('123456',catalogue);
    const original=applyPanelProfile(catalogue,session.profile),draft=model.clone(original);
    draft.pages[0].cues[0].confirmTouch=true;
    const saved=await savePanelProfile(session,original,draft,catalogue,[]);
    assert.deepEqual(stored.pages[0].cues.map(q=>q.confirmTouch),[true,false]);
    const text=exportPanelBackup(saved,catalogue);
    assert.deepEqual(readPanelBackup(text,saved,catalogue),saved.profile);
    const beforeConfirmation=JSON.parse(text);
    beforeConfirmation.settings.schemaVersion=17;
    for (const cue of beforeConfirmation.settings.pages[0].cues) delete cue.confirmTouch;
    const priorText=JSON.stringify(beforeConfirmation);
    const priorSession={...saved,profile:{...beforeConfirmation.settings,revision:saved.profile.revision}};
    assert.deepEqual(readPanelBackup(priorText,priorSession,catalogue),priorSession.profile);
    const restored=readPanelBackup(priorText,saved,catalogue);
    const imported=applyPanelProfile(original,restored,catalogue);
    assert.deepEqual(imported.pages[0].cues.map(q=>q.confirmTouch),[true,true]);
    assert.equal(writes,1,'import is draft only');
    const bad=JSON.parse(text);
    assert.throws(()=>readPanelBackup(JSON.stringify({...bad,format:'advatek-touch-panel-profile'}),saved,catalogue));
    bad.settings.pages[0].cues[0].confirmTouch='false';
    assert.throws(()=>readPanelBackup(JSON.stringify(bad),saved,catalogue));
    draft.pages[0].cues=Array(33).fill(draft.pages[0].cues[0]);
    await assert.rejects(savePanelProfile(saved,original,draft,catalogue,[]),/32 cues/);
    assert.equal(writes,1);
    await savePanelProfile(saved,original,imported,catalogue,[]);
    assert.deepEqual(stored.pages[0].cues.map(q=>q.confirmTouch),[true,true]);
    assert.equal(writes,2);
  } finally {
    globalThis.fetch=oldFetch;
    if(oldLocation) Object.defineProperty(globalThis,'location',oldLocation);
    else delete globalThis.location;
  }
});
