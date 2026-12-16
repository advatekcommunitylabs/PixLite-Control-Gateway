import { flashChecksum, hex, sha256 } from './flash-checksum.mjs'

export const size = 16 * 1024 * 1024
const block = 64 * 1024, frame = 512
export const adapter = { usbVendorId: 0x10c4, usbProductId: 0xea60 }
const stockTable = '38c699b6d5e0ca1b38094ce9abb60cd2ac5e614427329de83ee094e0adb6a03a'
const gatewayTable = '619e5a9b645198b25d04949997221f587776965dfd13cbceddf9862c53e655c1'

export class BackupError extends Error {}
function requireCheck(ok, message) {
  if (!ok) throw new BackupError(message)
}

function words(...values) {
  const data = new DataView(new ArrayBuffer(4 * values.length))
  values.forEach((value, i) => data.setUint32(i * 4, value, true))
  return new Uint8Array(data.buffer)
}

// Mirror tools/read_sonoff_backup.py. One unacknowledged 512-byte frame
// keeps the CP210x from overrunning. Consume the final digest before sending
// another command. The library's default readFlash returns before that digest.
export async function readBlock(loader, data, offset, signal) {
  signal.throwIfAborted()
  const result = await loader.checkCommand('read flash', loader.ESP_READ_FLASH, words(offset, block, frame, 1))
  requireCheck(result === 0, 'The ESP32 refused the backup read.')
  for (let pos = 0; pos < block; pos += frame) {
    signal.throwIfAborted()
    const packet = await loader.transport.read(5000)
    requireCheck(packet?.length === frame, 'Incomplete USB data. Try a direct USB data cable.')
    data.set(packet, offset + pos)
    await loader.transport.write(words(pos + frame))
  }
  const checksum = await loader.transport.read(5000)
  requireCheck(checksum?.length === 16 && hex(checksum) === flashChecksum(data.subarray(offset, offset + block)),
    'The USB data did not match the dongle. Try a direct USB data cable.')
}

// A serial bridge cannot identify the board. Match the known partition
// layout and application identity, never a name found in user settings.
export async function identify(bytes) {
  const table = await sha256(bytes.subarray(0x8000, 0x9000))
  const matches = (offset, text) => bytes[offset] === 0xe9 &&
    new TextDecoder().decode(bytes.subarray(offset, offset + 0x20000)).includes(text)
  if (bytes[0x1000] === 0xe9) {
    if (table === stockTable && [0x60000,0x660000].some(offset => matches(offset, 'Dongle-M'))) return 'sonoff'
    if (table === gatewayTable && matches(0x10000, 'PixLite Gateway USB recovery')) return 'gateway'
  }
  throw new BackupError('Unrecognised firmware layout. Keep the existing firmware and check your model.')
}

export async function readBackup(port, driver, signal, report) {
  const info = port.getInfo()
  requireCheck(info.usbVendorId === adapter.usbVendorId && info.usbProductId === adapter.usbProductId,
    'Choose the Silicon Labs CP210x adapter on your Dongle-M.')
  const transport = new driver.Transport(port)
  const loader = new driver.ESPLoader({
    transport, baudrate:460800, enableTracing:false,
    terminal: { clean() {}, write() {}, writeLine() {} },
  })
  const bytes = new Uint8Array(size)
  let connected = false
  try {
    signal.throwIfAborted()
    await loader.main()
    connected = true
    requireCheck(loader.IS_STUB && !loader.secureDownloadMode && loader.chip.CHIP_NAME === 'ESP32' &&
      await loader.detectFlashSize() === '16MB', 'Expected a 16 MiB ESP32. Check the model and USB port.')
    const mac = (await loader.chip.readMac(loader)).replaceAll(':', '').toLowerCase()
    requireCheck(/^[0-9a-f]{12}$/.test(mac) && !/^(0{12}|f{12})$/.test(mac), 'Could not identify this ESP32.')
    signal.throwIfAborted()
    const before = await loader.flashMd5sum(0, size)
    for (let offset = 0; offset < size; offset += block) {
      await readBlock(loader, bytes, offset, signal)
      report(offset + block)
    }
    signal.throwIfAborted()
    requireCheck(flashChecksum(bytes) === before && await loader.flashMd5sum(0, size) === before,
      'The full backup did not match the ESP32. Try another USB data cable.')
    const kind = await identify(bytes)
    return { bytes, kind, suffix:mac.slice(-6), digest:await sha256(bytes) }
  } finally {
    // No flash or erase commands. Return to normal boot even after a bad read.
    try {
      if (connected && port.writable) await loader.after('hard_reset')
    } finally {
      if (port.readable || port.writable) await transport.disconnect()
    }
  }
}

export async function verifyFile(file, digest) {
  requireCheck(file.size === size && await sha256(await file.arrayBuffer()) === digest,
    'The file did not match this backup. Save a new copy before installing.')
}

export async function saveBackup(handle, backup) {
  requireCheck((await handle.getFile()).size === 0, 'Choose a new file name to keep your earlier recovery copy.')
  const writer = await handle.createWritable()
  try {
    await writer.write(backup.bytes)
    await writer.close()
  } catch (error) {
    await writer.abort().catch(() => {})
    throw error
  }
  await verifyFile(await handle.getFile(), backup.digest)
}
