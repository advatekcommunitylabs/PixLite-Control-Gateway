const { test } = require('node:test');
const assert = require('node:assert/strict');
const M = require('../mock/model.ts').default;

test('three RGB presets default, normalize and round-trip without aliasing or output state', () => {
  const config=M.defaults();
  assert.deepEqual(M.displaySettings(config.display).colourPresets,['#FF0000','#00FF00','#0000FF']);
  config.display.colourPresets=['#123abc','#000000','#FFFFFF'];
  assert.deepEqual(M.validateConfig(config),[]);
  const backup=M.backup(config,M.networkDefaults());
  config.display.colourPresets[0]='#FF0000';
  assert.deepEqual(M.restore(backup).config.display.colourPresets,['#123ABC','#000000','#FFFFFF']);
  assert.equal('runtime' in backup,false);
});

test('RGB presets reject missing entries, wrong count, types and malformed hex', () => {
  for(const presets of [null,[],['#000000'],['#000000','#111111','#222222','#333333'],
    ['#000000','#111111',null],['#000000','#111111','#123456\n'],['#000000','#111111','red'],Array(3)]){
    const config=M.defaults();config.display.colourPresets=presets;
    assert(M.validateConfig(config).length);
    assert.throws(()=>M.colourPresets(presets));
  }
});

test('saved colour cues retain bounded colour values and drop unrelated fields', () => {
  const c=M.defaults(), q=c.pages[0].cues[0];q.action='colour';q.bindings={};
  q.colour={hex:'#123456',type:'RGBWX',kind:'RGBCCT',whites:[17,230],secret:'discard-me'};
  assert.deepEqual(M.validateConfig(c),[]);
  const backup=M.backup(c,M.networkDefaults());
  assert.deepEqual(backup.config.pages[0].cues[0].colour,{hex:'#123456',type:'RGBWX',kind:'RGBCCT',whites:[17,230]});
  q.colour.whites[0]=99;assert.equal(backup.config.pages[0].cues[0].colour.whites[0],17);
  assert.deepEqual(M.restore(backup).config.pages[0].cues[0].colour,backup.config.pages[0].cues[0].colour);
});

test('colour cue validation rejects invalid channels and incompatible layout metadata', () => {
  for(const colour of [null,{hex:'red',type:'RGB',kind:'RGB',whites:[0,0]},
    {hex:'#123456',type:'RGB',kind:'RGBCCT',whites:[0,0]},
    {hex:'#123456',type:'RGBW',kind:'RGBW',whites:[256,0]},
    {hex:'#123456',type:'RGBW',kind:'RGBW',whites:[0]},
    {hex:'#123456',type:'RGBWX',kind:'RGBCCT',whites:[0,NaN]}]) {
    const c=M.defaults();c.pages[0].cues[0].action='colour';c.pages[0].cues[0].colour=colour;
    assert(M.validateConfig(c).some(e=>e.includes('cue colour')));
  }
});

test('factory setup has no controllers, groups or cues and round-trips without adding examples', () => {
  const c = M.factoryDefaults(), n = M.networkDefaults();
  assert.deepEqual(M.validateConfig(c), []);
  assert.equal(c.targets.length, 0); assert.equal(c.groups.length, 0);
  assert.equal(c.pages.length, 1); assert.equal(c.pages[0].cues.length, 0);
  assert.equal(c.palette.accent, '#F15A2C');
  assert.deepEqual(M.restore(M.backup(c, n)).config, M.backup(c, n).config);
  c.groups.push({ id: 'invalid', name: 'Missing member', members: ['facade'] });
  assert.ok(M.validateConfig(c).length, 'Empty setup must not permit dangling controller references');
});

test('automatic Ethernet defaults prefer DHCP and expose an AutoIP fixture without editing the profile', () => {
  const n=M.networkDefaults(), before=JSON.stringify(n);
  assert.equal(n.ethernet.mode,'dhcp');
  assert.equal(M.networkView(n).method,'DHCP');
  assert.deepEqual(M.networkView(n,'autoip'),{mode:'dhcp',method:'AutoIP',ip:'169.254.42.10',mask:'255.255.0.0',gateway:'',dns:''});
  assert.equal(JSON.stringify(n),before);
});

test('static address display is independent of automatic source and returning to automatic ignores old manual fields', () => {
  const n=M.networkDefaults();n.ethernet.mode='static';n.ethernet.ip='10.20.30.40';
  assert.equal(M.networkView(n,'autoip').ip,'10.20.30.40');
  n.ethernet.mode='dhcp';assert.equal(M.networkView(n).ip,'192.0.2.10');
  assert.equal(M.networkView(n,'autoip').ip,'169.254.42.10');
});

test('RGB, RGBW and RGBCCT requests preserve independent channels and per-target W/X order', () => {
  const c = M.defaults(), r = { facade: { colorType: 'RGBW' }, garden: { colorType: 'RGBW' } };
  assert.deepEqual(M.colourRequest(c,'facade',r,'#123456',[34,200]).valuesById.facade,[18,52,86,34]);
  r.facade.colorType = r.garden.colorType = 'RGBWX';
  assert.equal(M.colourLayout(c,'facade',r).kind,'RGBWX');
  c.targets[0].whiteOrder='warm-cool'; c.targets[1].whiteOrder='cool-warm';
  const request = M.colourRequest(c,'group:lobby',r,'#010203',[40,180]);
  assert.equal(request.kind,'RGBCCT');
  assert.deepEqual(request.valuesById.facade,[1,2,3,40,180]);
  assert.deepEqual(request.valuesById.garden,[1,2,3,180,40]);
  assert.equal(request.colorRes,'8Bit');
  assert.throws(()=>M.colourRequest(c,'facade',r,'#010203',[-1,0]));
  assert.throws(()=>M.colourRequest(c,'facade',r,'#010203',[0,256]));
});

test('mixed colour layouts use the covering picker and project only supported channels', () => {
  const c=M.defaults(), r={facade:{colorType:'RGBW'},garden:{colorType:'RGB'}};
  assert.equal(M.colourLayout(c,'group:lobby',r).type,'RGBW');
  const request=M.colourRequest(c,'group:lobby',r,'#123456',[40,180]);
  assert.deepEqual(request.valuesById.facade,[18,52,86,40]);
  assert.deepEqual(request.valuesById.garden,[18,52,86]);
  r.facade.colorType='RGBWX';
  assert.equal(M.colourLayout(c,'group:lobby',r).type,'RGBWX');
  assert.deepEqual(M.colourRequest(c,'group:lobby',r,'#010203',[40,180]).valuesById.facade,[1,2,3,40,180]);
  r.facade.colorType=r.garden.colorType='RGBWX'; c.targets[0].whiteOrder='warm-cool';
  assert.equal(M.colourLayout(c,'group:lobby',r).kind,'RGBWX');
  r.facade.colorType='RGBW';c.targets[1].whiteOrder='cool-warm';
  assert.equal(M.colourLayout(c,'group:lobby',r).kind,'RGBWX');
  assert.deepEqual(M.colourRequest(c,'group:lobby',r,'#010203',[40,180]).valuesById.garden,[1,2,3,40,180]);
  r.facade.colorType=''; assert.equal(M.colourLayout(c,'facade',r).available,false);
});

test('wheel HSV conversion round-trips saturated, dimmed and neutral colours', () => {
  for(const hex of ['#FF0000','#00FF00','#0000FF','#F15A2C','#FFFFFF','#000000','#428A76','#220022']) {
    const hsv=M.rgbToHsv(hex); assert.equal(M.hsvToHex(hsv.h,hsv.s,hsv.v),hex);
  }
  assert.equal(M.hsvToHex(360,1,1),'#FF0000');
  assert.equal(M.hsvToHex(-120,1,1),'#0000FF');
});

test('optional colour page and explicit white order migrate and survive backups', () => {
  const c=M.defaults(); delete c.display.colourPageEnabled;
  assert.equal(M.backup(c,M.networkDefaults()).config.display.colourPageEnabled,true);
  c.display.colourPageEnabled=false; c.targets[0].whiteOrder='cool-warm';
  const restored=M.restore(M.backup(c,M.networkDefaults())).config;
  assert.equal(restored.display.colourPageEnabled,false); assert.equal(restored.targets[0].whiteOrder,'cool-warm');
  c.targets[0].whiteOrder='guess'; assert.ok(M.validateConfig(c).length);
  c.targets[0].whiteOrder='unassigned'; c.display.colourPageEnabled='yes'; assert.ok(M.validateConfig(c).length);
});

test('confirmation policy inherits commands, supports cue overrides and retains group blank protection', () => {
  const c = M.defaults(), q = c.pages[0].cues[0];
  c.protection.commands.scene = { enabled: true, message: 'Start the lobby show?' };
  assert.equal(M.confirmationFor(c, 'scene', ['facade','garden'], q).message, 'Start the lobby show?');
  q.confirmation = { enabled: true, message: 'Start this special scene?' };
  assert.equal(M.confirmationFor(c, 'scene', ['facade','garden'], q).message, q.confirmation.message);
  assert.equal(M.confirmationFor(c, 'blank', ['facade','garden']).enabled, true);
  assert.equal(M.confirmationFor(c, 'blank', ['facade']).enabled, false);
});

test('protected settings reject empty enabled messages, non-booleans and over-limit content', () => {
  const c = M.defaults();
  c.pages[0].cues[0].confirmation = { enabled: true, message: ' ' };
  assert.ok(M.validateConfig(c).some(e => e.includes('confirmation message')));
  c.pages[0].cues[0].confirmation = { enabled: false, message: '' };
  c.protection.commands.live = { enabled: 'yes', message: 'Return to live?' };
  assert.ok(M.validateConfig(c).some(e => e.includes('protected action')));
  c.protection.commands.live = { enabled: true, message: 'x'.repeat(161) };
  assert.ok(M.validateConfig(c).some(e => e.includes('protected action')));
});

test('palette import is bounded, rejects CSS and whitelists data fields', () => {
  const p = { schemaVersion: 1, name: ' Site ', accent: '#365acb', colors: [{ name: 'Blue', value: '#365acb' }], url: 'https://example.invalid/', password: 'do-not-keep' };
  assert.deepEqual(M.parsePalette(p), { schemaVersion: 1, name: 'Site', accent: '#365ACB', colors: [{ name: 'Blue', value: '#365ACB' }] });
  assert.throws(() => M.parsePalette({ ...p, accent: 'red;url(x)' }));
  assert.throws(() => M.parsePalette({ ...p, colors: [] }));
  assert.throws(() => M.parsePalette({ ...p, colors: Array(13).fill(p.colors[0]) }));
  assert.throws(() => M.parsePalette({ ...p, colors: [p.colors[0], p.colors[0]] }));
});

test('theme accents follow the palette while explicit cue colours stay fixed', () => {
  const c = M.defaults(); c.palette.accent = '#FFFFFF';
  assert.equal(M.resolveAccent(c, '#F15A2C'), '#FFFFFF');
  assert.equal(M.resolveAccent(c, '#F15A2C', 'fixed'), '#F15A2C');
  assert.equal(M.paletteInk('#FFFFFF'), '#000000');
  assert.equal(M.paletteInk('#000000'), '#FFFFFF');
  assert.notEqual(M.paletteLabel('#FFFFFF', '#FFFFFF').toUpperCase(), '#FFFFFF');
});

test('backup keeps protected policies and palette, and legacy configurations acquire defaults', () => {
  const c = M.defaults(); c.protection.commands.live.enabled = true;
  c.pages[0].cues[0].confirmation = { enabled: true, message: 'Proceed?' };
  const b = M.backup(c, M.networkDefaults()), restored = M.restore(b);
  assert.equal(restored.config.protection.commands.live.enabled, true);
  assert.equal(restored.config.pages[0].cues[0].confirmation.message, 'Proceed?');
  delete b.config.protection; delete b.config.palette; delete b.config.pages[0].cues[0].confirmation; delete b.config.pages[0].cues[0].accentMode;
  const legacy = M.restore(b).config;
  assert.equal(legacy.palette.accent, '#F15A2C');
  assert.equal(legacy.protection.commands.live.enabled, false);
  assert.equal(legacy.pages[0].cues[0].confirmation.enabled, false);
  assert.equal(legacy.pages[0].cues[0].accentMode, 'theme');
});

test('disconnect grace lasts beyond ten seconds and expires at fifteen', () => {
  const r = { online: false, offlineSince: 1000 };
  for (const age of [0, 2999]) { assert.equal(M.connectionState(r, 1000 + age), 'Online'); assert.equal(M.connectionReady(r, 1000 + age), false); }
  for (const age of [3000, 10000, 10001, 14999]) assert.equal(M.connectionState(r, 1000 + age), 'Reconnecting');
  for (const age of [15000, 60000, 3600000]) assert.equal(M.connectionState(r, 1000 + age), 'Offline');
  assert.equal(M.connectionState({ online: true }, 99999), 'Online');
  assert.equal(M.connectionState({}, 0), 'Offline');
});

test('brief recoveries retain the outage age and require two stable seconds', () => {
  const r = { online: true, offlineSince: 1000, recoverySince: 14000 };
  assert.equal(M.connectionState(r, 15999), 'Reconnecting');
  assert.equal(M.connectionReady(r, 15999), false);
  assert.equal(M.connectionState(r, 16000), 'Online');
  assert.equal(M.connectionReady(r, 16000), true);
  assert.equal(M.connectionState({ ...r, online: false, recoverySince: null }, 16000), 'Offline');
  // A short loss followed by stable success never promotes a warning during recovery.
  assert.equal(M.connectionState({ ...r, recoverySince: 2000 }, 3999), 'Online');
  assert.equal(M.connectionReady({ ...r, recoverySince: 2000 }, 3999), false);
});

test('connection loss, missing card and unknown catalogue do not imply deleted cues', () => {
  const c = M.defaults(), q = c.pages[0].cues[0];
  const runtime = Object.fromEntries(['facade', 'garden'].map(id => [id, { online: false, sdInserted: false, catalogue: M.clone(M.media[id]) }]));
  assert.equal(M.cueVisible(c, q, runtime), true);
  runtime.garden.catalogue = null;
  assert.equal(M.cueVisible(c, q, runtime), true);
  assert.deepEqual(M.sharedMedia(c, q.target, 'scene', runtime), []);
});

test('confirmed deletion hides affected mapped cues and shared media without destroying bindings', () => {
  const c = M.defaults(), q = c.pages[0].cues[0], original = M.clone(q);
  const runtime = Object.fromEntries(['facade', 'garden'].map(id => [id, { catalogue: M.clone(M.media[id]) }]));
  runtime.garden.catalogue.scene = [];
  assert.equal(M.cueVisible(c, q, runtime), false);
  assert.deepEqual(M.cueMissingMedia(c, q, runtime), ['garden']);
  assert.equal(M.cueVisible(c, c.pages[0].cues[2], runtime), true);
  assert.deepEqual(M.sharedMedia(c, q.target, 'scene', runtime), []);
  assert.equal(M.cueVisible(c, c.pages[0].cues[1], runtime), true);
  assert.deepEqual(q, original);
  runtime.garden.catalogue = M.clone(M.media.garden);
  assert.equal(M.cueVisible(c, q, runtime), true);
});

test('unassigned media cues disappear but non-media commands remain visible', () => {
  const c = M.defaults(), q = c.pages[0].cues[0];
  delete q.bindings.garden;
  assert.equal(M.cueVisible(c, q), false);
  assert.equal(M.cueVisible(c, c.pages[0].cues[4]), true);
  assert.equal(M.cueVisible(c, c.pages[0].cues[5]), true);
  c.groups[0].members = [];
  assert.equal(M.cueVisible(c, q), false);
});

test('fixture configuration is valid and resolves group members explicitly', () => {
  const config = M.defaults();
  assert.deepEqual(M.validateConfig(config), []);
  assert.deepEqual(M.members(config, 'group:lobby'), ['facade', 'garden']);
  assert.deepEqual(M.members(config, 'missing'), []);
});
test('a new member cannot silently inherit another device media binding', () => {
  const c = M.defaults();
  c.pages[0].cues[0].bindings.garden = '../Facade.scn';
  assert.ok(M.validateConfig(c).some(e => e.includes('choose scene media for Garden')));
  delete c.pages[0].cues[0].bindings.garden;
  assert.ok(M.validateConfig(c).some(e => e.includes('Garden')));
});
test('configuration validation rejects dangling targets and empty groups', () => {
  const c = M.defaults();
  c.groups[0].members = [];
  assert.ok(M.validateConfig(c).some(e => e.includes('group')));
  c.pages[0].cues[0].target = 'removed-device';
  assert.ok(M.validateConfig(c).some(e => e.includes('choose a target')));
});
test('network validation distinguishes a usable host from network and broadcast addresses', () => {
  const n = M.networkDefaults(); n.ethernet.mode = 'static';
  assert.deepEqual(M.validateNetwork(n), []);
  for (const ip of ['192.0.2.0', '192.0.2.255', '127.0.0.1', '224.0.0.1', '300.0.0.1']) {
    n.ethernet.ip = ip;
    assert.ok(M.validateNetwork(n).length, ip);
  }
});
test('invalid subnet masks and off-subnet gateways are rejected before apply', () => {
  const n = M.networkDefaults(); n.ethernet.mode = 'static';
  n.ethernet.mask = '255.0.255.0'; assert.ok(M.validateNetwork(n).length);
  n.ethernet.mask = '255.255.255.0'; n.ethernet.gateway = '192.0.3.1';
  assert.ok(M.validateNetwork(n).some(e => e.includes('Gateway')));
  n.ethernet.gateway = ''; n.ethernet.dns = ''; assert.deepEqual(M.validateNetwork(n), []);
});
test('network configuration permits Ethernet only', () => {
  const n = M.networkDefaults();
  assert.ok(!Object.hasOwn(n, 'wifi'));
  n.uplink = 'wifi'; assert.ok(M.validateNetwork(n).some(e => e.includes('disabled')));
  n.uplink = 'bluetooth'; assert.ok(M.validateNetwork(n).length);
});

test('every static field rejects malformed and ambiguous dotted decimal input', () => {
  for (const field of ['ip', 'mask', 'gateway', 'dns']) {
    for (const value of ['192.0.2.10.....', '192..2.10', '192.0.2', '192.0.2.256', '01.2.3.4', '1.2.3.04', ' 192.0.2.1', '192.0.2.1 ', '1e2.0.0.1', '0xC0.0.2.1', '1.2.3.-1', '::1', null, 123, {}]) {
      assert.ok(M.validateNetworkField(field, value), `${field}: ${JSON.stringify(value)}`);
    }
  }
  assert.ok(M.validateNetworkField('ip', ''));
  assert.ok(M.validateNetworkField('mask', ''));
  assert.equal(M.validateNetworkField('gateway', ''), '');
  assert.equal(M.validateNetworkField('dns', ''), '');
});

test('IP, gateway and DNS reject unspecified, loopback, multicast and reserved hosts', () => {
  for (const field of ['ip', 'gateway', 'dns']) for (const value of ['0.0.0.0', '0.1.2.3', '127.0.0.1', '127.255.255.254', '224.0.0.1', '239.1.2.3', '240.0.0.1', '255.255.255.255']) {
    assert.ok(M.validateNetworkField(field, value), `${field}: ${value}`);
  }
  const n = M.networkDefaults(); Object.assign(n.ethernet, {mode:'static',ip:'1.2.3.4',mask:'128.0.0.0',gateway:'127.0.0.1',dns:''});
  assert.ok(M.validateNetwork(n).some(e=>e.includes('Gateway')));
});

test('all supported contiguous prefixes work and unsupported masks fail', () => {
  const n = M.networkDefaults(); Object.assign(n.ethernet,{mode:'static',ip:'131.77.42.18',gateway:'',dns:''});
  for (let prefix=1;prefix<=30;prefix++) {
    n.ethernet.mask = Array.from({length:4},(_,i)=>(0xffffffff << (32-prefix) >>> 0) >>> (24-i*8) & 255).join('.');
    assert.deepEqual(M.validateNetwork(n), [], '/'+prefix);
  }
  for (const mask of ['0.0.0.0','255.255.255.254','255.255.255.255','255.0.255.0','254.255.0.0']) assert.ok(M.validateNetworkField('mask',mask));
});

test('host and gateway validation follows the mask rather than the final octet', () => {
  const n=M.networkDefaults(); Object.assign(n.ethernet,{mode:'static',ip:'10.20.30.0',mask:'255.255.0.0',gateway:'10.20.0.1',dns:''});
  assert.deepEqual(M.validateNetwork(n),[]);
  n.ethernet.ip='10.20.30.255'; assert.deepEqual(M.validateNetwork(n),[]);
  for (const gateway of ['10.20.0.0','10.20.255.255','10.21.0.1','10.20.30.255']) {
    n.ethernet.gateway=gateway; assert.ok(M.validateNetwork(n).some(e=>e.includes('Gateway')),gateway);
  }
});

test('DNS rejects self and local network endpoints and requires a route for off-subnet servers', () => {
  const n=M.networkDefaults(); n.ethernet.mode='static';
  for (const dns of ['192.0.2.10','192.0.2.0','192.0.2.255']) {n.ethernet.dns=dns; assert.ok(M.validateNetwork(n).some(e=>e.includes('DNS')));}
  n.ethernet.dns='8.8.8.8'; assert.deepEqual(M.validateNetwork(n),[]);
  n.ethernet.gateway=''; assert.ok(M.validateNetwork(n).some(e=>e.includes('DNS outside')));
  n.ethernet.dns='192.0.2.53'; assert.deepEqual(M.validateNetwork(n),[]);
});

test('link-local compatibility uses the whole local prefix without routing', () => {
  const n=M.networkDefaults(); Object.assign(n.ethernet,{mode:'static',ip:'169.254.42.10',mask:'255.255.0.0',gateway:'',dns:''});
  assert.deepEqual(M.validateNetwork(n),[]);
  n.ethernet.mask='255.255.255.0'; assert.ok(M.validateNetwork(n).length);
  n.ethernet.mask='255.255.0.0'; n.ethernet.gateway='169.254.42.1'; assert.ok(M.validateNetwork(n).length);
  for(const ip of ['169.254.0.10','169.254.255.10']) assert.ok(M.validateNetworkField('ip',ip));
});

test('static panel addresses cannot duplicate saved PixLites, including on import', () => {
  const c=M.defaults(),n=M.networkDefaults(); n.ethernet.mode='static'; n.ethernet.ip=c.targets[0].ip;
  assert.ok(M.validateNetwork(n,c.targets).some(e=>e.includes('saved PixLite')));
  assert.throws(()=>M.restore(M.backup(c,n)),/saved PixLite/);
});

test('automatic addressing ignores stale manual fields and validates hostname types', () => {
  const n=M.networkDefaults(); Object.assign(n.ethernet,{ip:'bad',mask:'bad',gateway:'bad',dns:'bad'});
  assert.deepEqual(M.validateNetwork(n),[]);
  n.hostname=123; assert.ok(M.validateNetwork(n).length);
});
test('export/import whitelists fields and never retains injected credentials', () => {
  const c = M.defaults(), n = M.networkDefaults();
  c.password = 'top-secret'; c.targets[0].credential = 'device-secret';
  c.pages[0].cues[0].password = 'cue-secret'; n.wifi = { password: 'wifi-secret' };
  const b = M.backup(c, n);
  assert.ok(!JSON.stringify(b).includes('secret'));
  b.network.wifi = { password: 'injected-secret' };
  assert.ok(!JSON.stringify(M.restore(b)).includes('secret'));
  assert.throws(() => M.restore({ kind: 'firmware', config: c, network: n }));
});
test('legacy wireless backups retain layouts and Ethernet settings while discarding radios', () => {
  const b = M.backup(M.defaults(), M.networkDefaults());
  b.network.uplink = 'wifi'; b.network.wifi = { ssid: 'old network', password: 'old-secret' };
  b.config.pages[0].cues[0].label = 'Preserved layout';
  const restored = M.restore(b);
  assert.equal(restored.network.uplink, 'ethernet');
  assert.ok(!Object.hasOwn(restored.network, 'wifi'));
  assert.equal(restored.config.pages[0].cues[0].label, 'Preserved layout');
  assert.equal(restored.network.ethernet.ip, b.network.ethernet.ip);
});
test('firmware file selection enforces host limits without claiming image compatibility', () => {
  assert.equal(M.validateFirmwareFile('panel.bin', 128), null);
  for (const [name, size] of [['panel.zip', 128], ['panel.bin', 0], ['panel.bin', 16 * 1024 * 1024 + 1], ['x'.repeat(161) + '.bin', 4]]) assert.ok(M.validateFirmwareFile(name, size));
});
test('backup snapshot is independent of later edits and caps pages/cues', () => {
  const c = M.defaults(), b = M.backup(c, M.networkDefaults());
  c.groups[0].members.pop(); assert.equal(b.config.groups[0].members.length, 2);
  c.pages[0].cues.push({ ...c.pages[0].cues[0], id: 'seventh' });
  assert.ok(M.validateConfig(c).some(e => e.includes('six cues')));
});
test('colour parser rejects malformed values and preserves RGB channel order', () => {
  assert.deepEqual(M.rgb('#F15A2C'), [241, 90, 44]);
  assert.deepEqual(M.rgb('#00ccff'), [0, 204, 255]);
  for (const value of ['#fff', 'ff0000', '#GG0000', '#1234567', null]) assert.equal(M.rgb(value), null);
});
test('monitoring gates powered output capabilities and distinguishes physical and electronic fuses', () => {
  assert.equal(M.monitor('garden', M.telemetryFixture('facade'), true).supported, false);
  const electronic = M.monitor('facade', M.telemetryFixture('facade', 'trip'), true);
  const physical = M.monitor('studio', M.telemetryFixture('studio', 'trip'), true);
  assert.equal(electronic.ports[1].state, 'Overcurrent trip');
  assert.equal(physical.ports[1].state, 'Fuse blown');
  assert.equal(physical.ports.length, 16);
  assert.equal(physical.watts, null);
  assert.equal(electronic.faults, 1);
  assert.ok(Object.isFrozen(M.profiles.facade));
});
test('watts require valid output voltage and current, never coerce null into zero', () => {
  const sample = M.telemetryFixture('facade');
  assert.equal(M.monitor('facade', sample, true).watts, 55.2);
  sample.voltage[1] = null;
  let view = M.monitor('facade', sample, true);
  assert.equal(view.watts, null); assert.equal(view.ports[1].volts, null);
  sample.current[2] = null;
  view = M.monitor('facade', sample, true);
  assert.equal(view.amps, null); assert.equal(view.ports[2].amps, null);
});
test('offline, stale and absent samples cannot be presented as healthy readings', () => {
  assert.equal(M.monitor('facade', M.telemetryFixture('facade'), false).available, false);
  assert.equal(M.monitor('facade', M.telemetryFixture('facade', 'stale'), true).available, false);
  assert.equal(M.monitor('facade', null, true).available, false);
  const noPower = M.monitor('facade', M.telemetryFixture('facade', 'no-power'), true);
  assert.equal(noPower.ports[0].state, 'No bank power');
  assert.equal(noPower.ports[0].severity, 'warn');
});
test('direct media selection intersects filenames across explicit group members', () => {
  const c = M.defaults();
  assert.deepEqual(M.sharedMedia(c, 'facade', 'scene'), ['Welcome.scn', 'Facade.scn', 'Warm white.scn']);
  assert.deepEqual(M.sharedMedia(c, 'group:lobby', 'scene'), ['Welcome.scn', 'Warm white.scn']);
  assert.deepEqual(M.sharedMedia(c, 'group:lobby', 'playlist'), ['Evening.pl', 'Weekend.pl']);
  assert.deepEqual(M.sharedMedia(c, 'missing', 'scene'), []);
  assert.deepEqual(M.sharedMedia(c, 'facade', 'invalid'), []);
});
test('Aux intensity requires every selected port to be an output', () => {
  const c = M.defaults(), runtime = { facade: { auxMode: 'DMX512Out' }, garden: { auxMode: 'DMX512In' } };
  assert.equal(M.canSetIntensity(c, 'group:lobby', 'pixels', runtime), true);
  assert.equal(M.canSetIntensity(c, 'group:lobby', 'aux', runtime), false);
  assert.equal(M.canSetIntensity(c, 'facade', 'aux', runtime), true);
  for (const mode of ['Off', 'DMX512In', undefined]) { runtime.garden.auxMode = mode; assert.equal(M.canSetIntensity(c, 'garden', 'aux', runtime), false); }
  runtime.garden.auxMode = 'DMX512Out';
  assert.equal(M.canSetIntensity(c, 'group:lobby', 'aux', runtime), true);
  assert.equal(M.canSetIntensity(c, 'missing', 'pixels', runtime), false);
  assert.equal(M.canSetIntensity(c, 'facade', 'invalid', runtime), false);
});
test('media availability requires a known inserted card on every selected member', () => {
  const c = M.defaults(), runtime = { facade: { sdInserted: true }, garden: { sdInserted: true } };
  assert.equal(M.mediaAvailability(c, 'group:lobby', runtime).ready, true);
  runtime.facade.sdInserted = false;
  assert.deepEqual(M.mediaAvailability(c, 'group:lobby', runtime), { ready: false, missing: ['facade'], unknown: [] });
  assert.equal(M.mediaAvailability(c, 'garden', runtime).ready, true);
  delete runtime.garden.sdInserted;
  assert.deepEqual(M.mediaAvailability(c, 'group:lobby', runtime), { ready: false, missing: ['facade'], unknown: ['garden'] });
  assert.equal(M.mediaAvailability(c, 'missing', runtime).ready, false);
});
test('visibility is backward compatible and survives a redacted backup round trip', () => {
  const c = M.defaults(); delete c.visibility;
  assert.equal(M.commandVisible(c, 'live'), true);
  assert.equal(M.cueVisible(c, c.pages[0].cues[0]), true);
  const legacy = M.backup(c, M.networkDefaults());
  delete legacy.config.visibility;
  legacy.config.pages.forEach(p => p.cues.forEach(q => delete q.visible));
  const old = M.restore(legacy).config;
  assert.equal(old.visibility.commands.live, true);
  old.visibility.commands.live = false; old.pages[0].cues[0].visible = false;
  old.visibility.media.facade.playlist = ['Evening.pl'];
  old.visibility.password = 'private-secret';
  const b = M.backup(old, M.networkDefaults());
  assert.ok(!JSON.stringify(b).includes('private-secret'));
  const restored = M.restore(b).config;
  assert.equal(restored.visibility.commands.live, false);
  assert.equal(restored.pages[0].cues[0].visible, false);
  assert.deepEqual(restored.visibility.media.facade.playlist, ['Evening.pl']);
});
test('file and command visibility cover group browsers and bound cue shortcuts', () => {
  const c = M.defaults();
  c.visibility.media.facade = { playlist: ['Evening.pl'] };
  assert.deepEqual(M.sharedMedia(c, 'group:lobby', 'playlist'), ['Weekend.pl']);
  assert.deepEqual(M.sharedMedia(c, 'garden', 'playlist'), ['Evening.pl', 'Weekend.pl']);
  assert.equal(M.cueVisible(c, c.pages[0].cues[1]), false);
  assert.ok(M.media.facade.playlist.includes('Evening.pl'));
  c.visibility.commands.scene = false;
  assert.equal(M.cueVisible(c, c.pages[0].cues[0]), false);
  assert.deepEqual(M.sharedMedia(c, 'facade', 'scene'), []);
  c.visibility.commands.pixels = false;
  assert.equal(M.canSetIntensity(c, 'facade', 'pixels', {}), false);
});
test('visibility rejects malformed state instead of silently coercing it', () => {
  for (const visibility of [null, [], { commands: 1, media: {} }, { commands: { live: 'false' }, media: {} }, { commands: {}, media: { facade: { playlist: ['../missing.pl'] } } }, { commands: {}, media: { facade: { playlist: ['Evening.pl', 'Evening.pl'] } } }]) {
    const c = M.defaults(); c.visibility = visibility;
    assert.ok(M.validateConfig(c).some(e => e.includes('visibility') || e.includes('hidden media')));
  }
  const c = M.defaults(); c.pages[0].cues[0].visible = 'false';
  assert.ok(M.validateConfig(c).some(e => e.includes('visibility')));
});
test('legacy display settings acquire wake defaults and backup drops passcode fields', () => {
  const c = M.defaults(); delete c.display.appearance; delete c.display.lock;
  const old = M.restore({ kind: 'advatek-touch-offline-mock', config: c, network: M.networkDefaults() }).config;
  assert.equal(old.display.appearance.buttonText, 'Wake screen');
  assert.equal(old.display.lock.enabled, false);
  old.display.lock.passcode = '1234'; old.display.lock.hash = 'private-secret'; old.display.appearance.password = 'another-secret';
  assert.ok(!JSON.stringify(M.backup(old, M.networkDefaults())).includes('secret'));
  assert.ok(!JSON.stringify(M.backup(old, M.networkDefaults())).includes('1234'));
});
test('display validation rejects unsafe images and invalid lock or wake settings', () => {
  for (const image of ['https://example.com/image.png', 'data:image/svg+xml;base64,PHN2Zz4=', 'data:image/png;base64,' + 'A'.repeat(700001)]) {
    const c = M.defaults(); c.display.appearance.image = image; assert.ok(M.validateConfig(c).some(e => e.includes('wake')));
  }
  const c = M.defaults(); c.display.lock.autoLock = 1; assert.ok(M.validateConfig(c).some(e => e.includes('auto-lock')));
  c.display.lock.autoLock = 30; c.display.appearance.buttonText = ''; assert.ok(M.validateConfig(c).some(e => e.includes('wake')));
});
test('auto-lock and wake timeout decisions respect boundaries and disabled settings', () => {
  const d = M.defaults().display; d.lock = { enabled: true, autoLock: 30 };
  assert.equal(M.idleAction(d, 29999, false, false), null);
  assert.equal(M.idleAction(d, 30000, false, false), 'lock');
  assert.equal(M.idleAction(d, 30000, true, true), null);
  d.lock.enabled = false; d.idle = 1;
  assert.equal(M.idleAction(d, 60000, false, false), 'sleep');
  d.appearance.wakeEnabled = false;
  assert.equal(M.idleAction(d, 60000, false, false), null);
});

test('media protection matches exact controller, type and raw file for direct and cue playback', () => {
  const c=M.defaults();c.protection.media={facade:{scene:{'Warm white.scn':{enabled:true,message:'Enable cleaners lights?'}}}};
  const rule=(ids,type,bindings,cue)=>M.confirmationFor(c,type,ids,cue,{type,bindings});
  assert.equal(rule(['facade'],'scene',{facade:'Welcome.scn'}).enabled,false);
  assert.equal(rule(['garden'],'scene',{garden:'Warm white.scn'}).enabled,false);
  assert.equal(rule(['facade'],'playlist',{facade:'Evening.pl'}).enabled,false);
  assert.equal(rule(['facade'],'scene',{facade:'Warm white.scn'}).message,'Enable cleaners lights?');
  const cue={confirmation:{enabled:false,message:''},bindings:{facade:'Warm white.scn'}};
  assert.equal(M.confirmationFor(c,'scene',['facade'],cue).message,'Enable cleaners lights?');
  cue.confirmation={enabled:true,message:'Cue warning'};
  assert.equal(M.confirmationFor(c,'scene',['facade'],cue).message,'Cue warning\n\nEnable cleaners lights?');
});

test('group protection combines distinct member messages and preserves broader policies', () => {
  const c=M.defaults();c.protection.media={facade:{scene:{'Welcome.scn':{enabled:true,message:'Facade warning'}}},garden:{scene:{'Welcome.scn':{enabled:true,message:'Garden warning'}}}};
  const request={type:'scene',bindings:{facade:'Welcome.scn',garden:'Welcome.scn'}};
  const result=()=>M.confirmationFor(c,'scene',['facade','garden'],null,request);
  assert.deepEqual(result(),{enabled:true,message:'Facade warning\n\nGarden warning',mandatory:false});
  c.protection.media.garden.scene['Welcome.scn'].message='Facade warning';
  assert.equal(result().message,'Facade warning');
  c.protection.commands.scene={enabled:true,message:'Global scene warning'};
  c.protection.media.facade.scene['Welcome.scn'].enabled=false;
  c.protection.media.garden.scene['Welcome.scn'].enabled=false;
  assert.equal(result().message,'Global scene warning');
  assert.equal(M.confirmationFor(c,'blank',['facade','garden']).mandatory,true);
  c.protection.media.facade.playlist={'Evening.pl':{enabled:true,message:'Start evening?'}};
  assert.equal(M.confirmationFor(c,'playlist',['facade'],null,{type:'playlist',bindings:{facade:'Evening.pl'}}).message,'Start evening?');
});

test('media protection survives redacted backups with independent copies and legacy migration', () => {
  const c=M.defaults();c.protection.media={facade:{scene:{'Warm white.scn':{enabled:true,message:'Cleaners?',privateField:'discard-me'}}}};
  const b=M.backup(c,M.networkDefaults());
  assert(!JSON.stringify(b).includes('discard-me'));
  c.protection.media.facade.scene['Warm white.scn'].message='Changed';
  assert.equal(b.config.protection.media.facade.scene['Warm white.scn'].message,'Cleaners?');
  const restored=M.restore(b).config;assert.deepEqual(M.validateConfig(restored),[]);
  assert.equal(M.confirmationFor(restored,'scene',['facade'],null,{type:'scene',bindings:{facade:'Warm white.scn'}}).enabled,true);
  delete b.config.protection.media;assert.deepEqual(M.restore(b).config.protection.media,{});
  delete b.config.protection;assert.deepEqual(M.restore(b).config.protection.media,{});
});

test('media protection rejects malformed or unbound rules', () => {
  const policy={enabled:true,message:'Confirm?'};
  for(const media of [null,[],{missing:{scene:{'Welcome.scn':policy}}},{facade:[]},{facade:{colour:{}}},{facade:{scene:[]}},{facade:{scene:{'../missing.scn':policy}}},
    ...[null,{enabled:'true',message:'Confirm?'},{enabled:true,message:''},{enabled:true,message:'x'.repeat(161)}].map(p=>({facade:{scene:{'Welcome.scn':p}}}))]){
    const c=M.defaults();c.protection.media=media;assert(M.validateConfig(c).some(e=>e.includes('media protection')));
  }
  const c=M.defaults();c.targets=c.targets.filter(t=>t.id!=='garden');c.groups=[];c.pages.forEach(p=>p.cues=[]);
  c.protection.media={garden:{scene:{'Welcome.scn':policy}}};assert(M.validateConfig(c).some(e=>e.includes('media protection target')));
});

test('configuration validation rejects malformed nested records without throwing', () => {
  const mutations=[c=>c.targets=[null],c=>c.groups=[null],c=>c.pages=[null],c=>c.pages[0].cues=[null],c=>c.pages[0].cues=[[]],c=>c.pages[0].cues='bad'];
  for(const mutate of mutations){const c=M.defaults();mutate(c);assert.doesNotThrow(()=>M.validateConfig(c));assert(M.validateConfig(c).length);assert.throws(()=>M.restore({kind:'advatek-touch-offline-mock',config:c,network:M.networkDefaults()}));}
});

test('import rejects unsafe or oversized IDs and unusable revision counters', () => {
  for(const id of ['','a" data-injected="yes','<img>','a b','x'.repeat(65),1,null])for(const collection of ['cue','group','page']){
    const c=M.defaults();if(collection==='cue')c.pages[0].cues[0].id=id;else if(collection==='group'){c.groups[0].id=id;for(const p of c.pages)for(const q of p.cues)if(q.target==='group:lobby')q.target='group:'+id;}else{c.pages[0].id=id;c.display.home=id;}
    assert(M.validateConfig(c).length,collection+' ID rejected');
  }
  for(const revision of [undefined,null,-1,1.5,'1',Infinity,Number.MAX_SAFE_INTEGER]){const c=M.defaults();c.revision=revision;assert(M.validateConfig(c).length);}
  const c=M.defaults();c.pages[0].id='page_1-OK';c.display.home='page_1-OK';assert.deepEqual(M.validateConfig(c),[]);
});

test('controller import enforces usable IPv4 addresses, unique hosts and bounded model labels', () => {
  for(const ip of ['0.0.0.0','127.0.0.1','239.1.1.1','255.255.255.255','192.000.2.1']){const c=M.defaults();c.targets[0].ip=ip;assert(M.validateConfig(c).length);}
  const c=M.defaults();c.targets[1].ip=c.targets[0].ip;assert(M.validateConfig(c).includes('Controller IP addresses must be unique.'));
  c.targets[1].ip='192.0.2.42';c.targets[0].model={};assert(M.validateConfig(c).length);
});

test('polled filenames survive visibility, protection and cue backup independently of demo inventory', () => {
  const c=M.defaults(),file='A'.repeat(59)+'.scn',q=c.pages[0].cues[0];q.target='facade';q.bindings={facade:file};
  c.visibility.media.facade={scene:[file]};c.protection.media.facade={scene:{[file]:{enabled:true,message:'Long file warning'}}};
  assert.deepEqual(M.validateConfig(c),[]);const restored=M.restore(M.backup(c,M.networkDefaults())).config;
  assert.deepEqual(restored.visibility.media.facade.scene,[file]);assert.equal(restored.pages[0].cues[0].bindings.facade,file);assert.equal(restored.protection.media.facade.scene[file].message,'Long file warning');
  restored.visibility.media.facade.scene=[];const runtime={facade:{catalogue:{scene:[file],playlist:[]}}};
  assert.deepEqual(M.sharedMedia(restored,'facade','scene',runtime),[file]);assert.equal(M.cueVisible(restored,restored.pages[0].cues[0],runtime),true);
  runtime.facade.catalogue.scene=[];assert.equal(M.cueVisible(restored,restored.pages[0].cues[0],runtime),false);assert.equal(restored.pages[0].cues[0].bindings.facade,file);
});

test('media names are bounded by UTF-8 bytes with no paths or wildcards', () => {
  for(const file of ['A'.repeat(60)+'.scn','暖'.repeat(20)+'.scn','../Welcome.scn','dir/Welcome.scn','dir\\Welcome.scn','Bad?.scn','Bad*.scn','bad\u0000.scn','.scn','Evening.pl']){
    const c=M.defaults();c.visibility.media.facade={scene:[file]};assert(M.validateConfig(c).some(e=>e.includes('hidden media')));
  }
  const c=M.defaults();c.visibility.media.facade={scene:['暖'.repeat(19)+'.scn']};assert.deepEqual(M.validateConfig(c),[]);
  c.visibility.media.facade.scene=Array.from({length:129},(_,i)=>i+'.scn');assert(M.validateConfig(c).some(e=>e.includes('hidden media')));
});
