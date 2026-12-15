import {dongleFactoryFixture} from '../../targets/contact/tests/dongle-factory-fixture.mjs'
// Synthetic bytes for packaging and browser tests. Never use a physical port.
import { createHash } from 'node:crypto'
const dongle = 'sonoff-dongle-m-mg24'

export function fixtureRelease(board) {
  const isDongle = board === dongle
  const revision = 'a'.repeat(40)
  const bytes = isDongle ? dongleFactoryFixture() : Buffer.from([1, 2, 3])
  const offsets = isDongle ? [0] : [0, 0x8000, 0xe000, 0x10000]
  const sha256 = createHash('sha256').update(bytes).digest('hex')
  const evidence = isDongle
    ? { poeBootVerified: true, mg24Verified: true, zigbeeCuesVerified: true, factorySha256: sha256 }
    : { settingsPreserved: true }
  const version = isDongle ? '0.1.0-bench.1' : '1.0.0-beta.7'
  return {
    bytes,
    offsets,
    metadata: {
      schemaVersion: 1, board, version, sourceRevision: revision,
      chipFamily: isDongle ? 'ESP32' : 'ESP32-S3', flashBytes: isDongle ? 0x400000 : 0x1000000,
      qualification: { ...evidence, browserUsb: true, boardVerified: true, restoreVerified: true, sourceRevision: revision },
      parts: offsets.map((offset, i) => ({
        path: isDongle ? 'firmware-factory.bin' : `firmware-part-${i}.bin`,
        offset, sha256, bytes: bytes.length,
      })),
    },
  }
}
