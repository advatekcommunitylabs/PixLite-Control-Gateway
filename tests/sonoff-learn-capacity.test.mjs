/* SPDX-License-Identifier: MIT */
import assert from 'node:assert/strict'
import test from 'node:test'
import { learnedEventLabel, profilePayload, validateProfile } from '../installer/sonoff-usb.mjs'

// Synthetic endpoint layout only. A real switch has to emit a distinct
// event per key. No manufacturer-specific six-key behaviour is assumed.
const base = {
  target: '192.0.2.10', mac: '02AABBCCDDEE', button: '', actionVersion: 2, learnVersion: 1,
  devices: [{ id: '00124B0001234567', n: 'Wall switch' }],
}
const token = '0'.repeat(43)
const keys = Array.from({ length: 6 }, (_, i) =>
  [0x060100, 0x080101, 0x080300].map(command => {
    const e = ((i + 1) << 24) | command
    return { d: 0, e, n: 'Key ' + (i + 1) + ' ' + learnedEventLabel(e) }
  }))

test('six On events survive commissioning as independent endpoints', () => {
  const inputs = keys.map(key => key[0])
  const { errors, profile } = validateProfile({ ...base, inputs })
  assert.deepEqual(errors, {})
  const saved = JSON.parse(profilePayload(profile, token))
  assert.deepEqual(saved.inputs, inputs)
  assert.equal(new Set(saved.inputs.map(input => input.e)).size, 6)
})

test('distinguish recognised Zigbee events from the number the board can save', () => {
  const inputs = keys.flat()
  assert.equal(new Set(inputs.map(input => input.e)).size, 18)
  for (const key of keys) {
    assert.deepEqual(key.map(input => learnedEventLabel(input.e)), ['On', 'Hold down', 'Release'])
  }
  const { errors, profile } = validateProfile({ ...base, inputs: inputs.slice(0, 8) })
  assert.deepEqual(errors, {})
  assert.equal(JSON.parse(profilePayload(profile, token)).inputs.length, 8)
  assert.ok(validateProfile({ ...base, inputs }).errors.learned)

  // Size experiment only. Even if the count limit were raised, the
  // USB writer must never truncate a profile to fit the command buffer.
  const actions = inputs.map(input => ({ ...input, a: { kind: 'file', file: 'Ember Tail.scn', loop: true } }))
  assert.throws(() => profilePayload({ ...profile, inputs: actions }, token), RangeError)
})
