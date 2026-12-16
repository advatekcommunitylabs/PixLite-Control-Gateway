// ESP32 READ_FLASH returns an MD5 transfer checksum (RFC 1321). Browsers
// deliberately omit MD5 from Web Crypto. Never use this for authentication.
// Use SHA-256 separately for the local file and the release download.
export const hex = bytes => Array.from(bytes, b => b.toString(16).padStart(2, '0')).join('')
export async function sha256(bytes) {
  return hex(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)))
}

const shifts = [7,12,17,22, 5,9,14,20, 4,11,16,23, 6,10,15,21]
const constants = Int32Array.from({length:64}, (_, i) => Math.floor(Math.abs(Math.sin(i + 1)) * 2 ** 32))

// Only aligned, bounded flash reads. Handle the mandatory final padding
// block separately so a full backup never needs a second copy for MD5.
export function flashChecksum(bytes) {
  if (!bytes.length || bytes.length % 64 || bytes.length > 0x1000000) throw Error('Invalid flash block')
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.length)
  const words = new Int32Array(16)
  let a = 0x67452301, b = 0xefcdab89, c = 0x98badcfe, d = 0x10325476
  for (let pos = 0; pos <= bytes.length; pos += 64) {
    if (pos === bytes.length) {
      words.fill(0)
      words[0] = 0x80
      words[14] = bytes.length * 8
    } else {
      for (let i = 0; i < 16; i++) words[i] = data.getInt32(pos + i * 4, true)
    }
    const aa = a, bb = b, cc = c, dd = d
    for (let i = 0; i < 64; i++) {
      let f, k
      if (i < 16) { f = (b & c) | (~b & d); k = i }
      else if (i < 32) { f = (d & b) | (~d & c); k = (5 * i + 1) % 16 }
      else if (i < 48) { f = b ^ c ^ d; k = (3 * i + 5) % 16 }
      else { f = c ^ (b | ~d); k = (7 * i) % 16 }
      const value = (a + f + constants[i] + words[k]) | 0
      const s = shifts[(i >> 4) * 4 + i % 4]
      const next = (b + ((value << s) | (value >>> (32 - s)))) | 0
      a = d; d = c; c = b; b = next
    }
    a = (a + aa) | 0; b = (b + bb) | 0; c = (c + cc) | 0; d = (d + dd) | 0
  }
  const result = new DataView(new ArrayBuffer(16))
  ;[a,b,c,d].forEach((word, i) => result.setInt32(i * 4, word, true))
  return hex(new Uint8Array(result.buffer))
}
