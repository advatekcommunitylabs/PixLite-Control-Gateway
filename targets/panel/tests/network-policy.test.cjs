const { test } = require('node:test');
const assert = require('node:assert/strict');
const network = require('../mock/network.ts');
const model = require('../mock/model.ts').default;

test('IPv4 rejects whitespace, overflow, leading zeros and incomplete octets', () => {
  for(const value of ['192.0.2.1\n','192.0.2.1\r\n','192.0.2.1 ',' 192.0.2.1','192.0.2.256','192.00.2.1','192..2.1','192.0.2','192.0.2.1.2'])assert.equal(network.ipv4(value),null);
  assert.equal(network.ipv4('192.0.2.1'),0xc0000201);assert.equal(network.ipv4('255.255.255.255'),0xffffffff);
});

test('unknown field names cannot resolve through Object.prototype', () => {
  for (const field of ['constructor', 'toString', '__proto__', 'valueOf', 'unknown']) {
    assert.equal(network.validateNetworkField(field, '192.0.2.10'), 'Unknown network field.');
  }
  assert.equal(network.validateNetworkField('ip', '192.0.2.10'), '');
  assert.equal(network.validateNetworkField('mask', '255.255.255.0'), '');
});

test('network validation checks untrusted structures before reading profiles', () => {
  for (const value of [null, true, 1, 'ethernet', [], {}, { uplink: 'wifi' },
    { uplink: 'ethernet', hostname: 'panel', ethernet: null },
    { uplink: 'ethernet', hostname: 'panel', ethernet: [] },
    { uplink: 'ethernet', hostname: 'panel', ethernet: { mode: 'static', ip: {}, mask: null, gateway: 1, dns: [] } }]) {
    const errors = network.validateNetwork(value);
    assert(errors.length > 0);
  }
  assert.deepEqual(network.validateNetwork(network.networkDefaults()), []);
});

test('network module keeps model integration and credential-free backup projection', () => {
  const config = model.factoryDefaults(), settings = network.networkDefaults();
  settings.password = 'must not persist'; settings.ethernet.token = 'must not persist';
  const snapshot = model.backup(config, settings);
  assert.deepEqual(Object.keys(snapshot.network).sort(), ['ethernet', 'hostname', 'uplink']);
  assert.deepEqual(Object.keys(snapshot.network.ethernet).sort(), ['dns', 'gateway', 'ip', 'mask', 'mode']);
  assert.deepEqual(model.restore(snapshot), snapshot);
  assert.deepEqual(model.networkView(settings), network.networkView(settings));
});
