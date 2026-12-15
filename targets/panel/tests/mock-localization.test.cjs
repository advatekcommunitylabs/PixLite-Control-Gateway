const {test}=require('node:test');
const assert=require('node:assert/strict');
const M=require('../mock/model.ts').default;

test('language and power-page choices migrate and survive redacted backups',()=>{
 const c=M.defaults();delete c.display.language;delete c.display.powerPageEnabled;
 assert.equal(M.displaySettings(c.display).language,'en-US');assert.equal(M.displaySettings(c.display).powerPageEnabled,true);
 c.display.language='fr';c.display.powerPageEnabled=false;
 const out=M.restore(M.backup(c,M.networkDefaults())).config;
 assert.equal(out.display.language,'fr');assert.equal(out.display.powerPageEnabled,false);
 c.display.language='de';assert.ok(M.validateConfig(c).some(e=>e.includes('language')));
});
test('diagnostics retain signed temperature and reject stale, missing or invalid samples',()=>{
 const sample=M.diagnosticsFixture('192.0.2.41');sample.dev.temp.current=-5.2;sample.dev.cpu=null;sample.net.ipAddr='999.0.2.1';
 let d=M.diagnostics(sample,true);const row=n=>d.rows.find(r=>r[0]===n)?.[1];
 assert.equal(row('Device temperature'),'-5.2 °C');assert.equal(row('CPU usage'),'Unavailable');assert.equal(row('Current IPv4'),'Unavailable');
 sample.eth.extp.linkUp=[false];assert.equal(M.diagnostics(sample,true).rows.at(-1)[1],'Down');
 for(const [s,online]of [[{...sample,stale:true},true],[null,true],[sample,false]])assert.ok(M.diagnostics(s,online).rows.every(r=>r[1]==='Unavailable'));
});
test('localization preserves placeholders, literal safety, fallback and localized numeric formatting',async()=>{
 const L=await import('../mock/i18n.ts'),fr=(await import('../mock/locales/fr.ts')).default;
 global.document={documentElement:{}};
 L.activate('fr',fr);
 assert.equal(document.documentElement.lang,'fr');assert.equal(L.text('Admin settings'),'Paramètres admin');
 assert.equal(L.text('Selected: {0}. Press Play to start.','Welcome <custom>'),'Sélection : Welcome <custom>. Appuyez sur Lecture pour démarrer.');
 assert.equal(L.message('No microSD card inserted: Venue A.'),'Aucune carte microSD insérée : Venue A.');
 assert.equal(L.number(12.5,1),'12,5');assert.equal(L.percent(85),'85\u00a0%');assert.equal(L.text('UNREGISTERED USER NAME'),'UNREGISTERED USER NAME');
 L.activate('fr',{'Test {0}':'<b>& {0}'});assert.equal(L.html('Test {0}','<i>kept</i>'),'&lt;b&gt;&amp; <i>kept</i>');
 assert.equal(L.text('Cancel'),'Cancel');
 assert.equal(L.text('Slots {0} {00} {1}', 'first'),'Slots first {00} {1}');
 const en=(await import('../mock/locales/en-US.ts')).default;L.activate('en-US',en);assert.equal(L.text('Colour'),'Color');assert.equal(L.number(12.5,1),'12.5');assert.equal(L.percent(85),'85%');
 assert.equal(L.valid('__proto__'),false);await assert.rejects(L.load('de'));delete global.document;
});

test('only generated confirmation copy is eligible for translation',()=>{
 const c=M.defaults(),ids=c.groups[0].members;
 const original=M.confirmationFor(c,'blank',ids);assert.equal(original.generated,true);
 c.protection.commands.blank={enabled:true,message:original.message};
 const custom=M.confirmationFor(c,'blank',ids);assert.equal(custom.generated,undefined);assert.equal(custom.message,original.message);assert.equal(custom.mandatory,true);
});

test('build-local message IDs preserve every catalog value, escaping and placeholders',async()=>{
 const L=await import('../mock/i18n.ts');
 const {default:en,messageKeys}=await import('../mock/locales/en-US.ts');
 global.document={documentElement:{}};
 try{
  for(const code of ['en-US','fr','es']){
   L.activate(code,await L.load(code));
   messageKeys.forEach((key,id)=>{
    assert.equal(L.text(id,'A<&>','B'),L.text(key,'A<&>','B'),code+': '+key);
    assert.equal(L.html(id,'<i>literal argument</i>'),L.html(key,'<i>literal argument</i>'));
   });
  }
  for(const id of [-1,NaN,Infinity,0.5,messageKeys.length])assert.equal(L.text(id),'');
 }finally{L.activate('en-US',en);delete global.document;}
});
