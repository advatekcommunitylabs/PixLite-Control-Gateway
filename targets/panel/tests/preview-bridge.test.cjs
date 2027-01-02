const { test } = require('node:test');
const assert = require('node:assert/strict');
const { parsePreviewMessage } = require('../mock/preview-message.ts');

const envelope = { version: 1, id: 'other-preview', surface: 'simulator' };
const parse = value => parsePreviewMessage(value, 'this-preview');

test('preview protocol accepts only supported envelopes and ignores its own messages', () => {
  for (const type of ['hello', 'ping']) {
    assert.deepEqual(parse({ ...envelope, type }), { ...envelope, type });
  }
  for (const value of [null, false, 'hello', [], {},
    { ...envelope, type: 'unknown' }, { ...envelope, type: 'hello', version: '1' },
    { ...envelope, type: 'hello', id: 'this-preview' }, { ...envelope, type: 'hello', id: '' },
    { ...envelope, type: 'hello', surface: 'device' }]) {
    assert.equal(parse(value), null);
  }
});

test('state snapshots keep their source and payload without granting schema validity', () => {
  for (const surface of ['web', 'simulator']) for (const type of ['profile', 'runtime']) {
    const value = { arbitrary: 'still validated by the receiving adapter' };
    const result = parse({ ...envelope, surface, type, value });
    assert.equal(result.type, type);
    assert.equal(result.surface, surface);
    assert.equal(result.value, value);
  }
});

test('missing and non-JSON channel payloads are rejected without escaping the parser', () => {
  const cycle = {}; cycle.self = cycle;
  for (const value of [undefined, 1n, { count: 1n }, cycle]) {
    assert.equal(parse({ ...envelope, type: 'runtime', value }), null);
  }
});

test('state size limit includes JSON syntax and preserves the exact boundary', () => {
  const value = 'x'.repeat(3_000_000 - 2);
  assert.equal(parse({ ...envelope, type: 'profile', value }).value, value);
  assert.equal(parse({ ...envelope, type: 'profile', value: value + 'x' }), null);
});

test('bridge rejects bad messages and stale storage events without losing subsequent state', async () => {
  const { mountPreviewBridge } = await import('../mock/preview-bridge.ts');
  const previous = new Map();
  const install = (name, value) => {
    previous.set(name, Object.getOwnPropertyDescriptor(globalThis, name));
    Object.defineProperty(globalThis, name, { configurable: true, writable: true, value });
  };
  const listeners = new Map(), received = [], sent = [];
  let channel, captured = 0;
  const link = { dataset: {} };
  try {
    install('document', {
      body: { dataset: { surface: 'web' } },
      addEventListener() {}, dispatchEvent() {}, querySelector: () => link,
    });
    install('window', { addEventListener: (name, listener) => listeners.set(name, listener) });
    install('BroadcastChannel', class {
      constructor() { channel = this; }
      postMessage(message) { sent.push(message); }
      close() { this.closed = true; }
    });
    install('setTimeout', () => 0);
    install('setInterval', () => 0);
    install('clearInterval', () => {});
    const state = { profile: { saved: {} }, runtime: {} };
    const stored = [];
    mountPreviewBridge({
      capture: () => { captured++; return state; },
      receive: (...args) => received.push(args), storage: value => stored.push(value),
    });
    const cycle = {}; cycle.self = cycle;
    for (const value of [undefined, cycle, 1n, 'x'.repeat(3_000_001)]) {
      assert.doesNotThrow(() => channel.onmessage({ data: { ...envelope, type: 'runtime', value } }));
    }
    channel.onmessage({ data: { ...envelope, type: 'ping', id: sent[0].id } });
    assert.equal(link.dataset.connected, undefined, 'Rejected messages cannot register a peer');
    assert.equal(captured, 1, 'Rejected messages cannot trigger a response or state capture');
    const value = { fixture: 'valid next message' };
    channel.onmessage({ data: { ...envelope, type: 'runtime', value } });
    assert.deepEqual(received, [['runtime', value, 'simulator']]);
    assert.equal(link.dataset.connected, 'true');
    const key = 'advatek-touch-offline-mock-v1';
    const newValue = JSON.stringify({ revision: 2 });
    const storage = listeners.get('storage');
    let current = null;
    const storageArea = { getItem: name => name === key ? current : null };
    window.localStorage = storageArea;
    const notify = () => storage({ key, storageArea, newValue });
    for (current of ['{"revision":3}', null, '{']) notify();
    current = newValue;
    storage({ key, storageArea: {}, newValue });
    Object.defineProperty(window, 'localStorage', { configurable: true, get() { throw new Error('denied'); } });
    assert.doesNotThrow(notify);
    assert.equal(stored.length, 0, 'Stale, deleted, corrupt, foreign and inaccessible records must be ignored');
    Object.defineProperty(window, 'localStorage', { value: storageArea });
    notify();
    assert.deepEqual(stored, [{ revision: 2 }]);
    listeners.get('pagehide')();
    assert.equal(channel.closed, true);
  } finally {
    for (const [name, descriptor] of previous) {
      if (descriptor) Object.defineProperty(globalThis, name, descriptor);
      else delete globalThis[name];
    }
  }
});
