import {readProgress} from '../../targets/contact/docs-site/installer/backup-steps.mjs'
import {dongleFactoryFixture} from '../../targets/contact/tests/dongle-factory-fixture.mjs'
import {test} from 'node:test'
import assert from 'node:assert/strict'
import {createHash, randomBytes} from 'node:crypto'
import {flashChecksum, sha256} from '../../targets/contact/docs-site/installer/flash-checksum.mjs'
import {adapter, readBlock, readBackup, saveBackup, verifyFile, size, identify} from '../../targets/contact/docs-site/installer/sonoff-backup.mjs'

const md5 = bytes => createHash('md5').update(bytes).digest('hex')
const signal = new AbortController().signal

test('flash checksums match independent MD5 for unaligned subarrays and a full 16 MiB read', () => {
  for (const length of [64,512,65536,size]) {
    const bytes = randomBytes(length+1).subarray(1)
    assert.equal(flashChecksum(bytes),md5(bytes))
  }
  assert.throws(()=>flashChecksum(new Uint8Array(513)))
})

function simulated(bytes, options={}) {
  const events = []
  const port = {getInfo:()=>adapter}
  class Transport {
    async read() {
      if (this.remaining === 0) {
        this.remaining = -1
        const digest = createHash('md5').update(bytes.subarray(this.pos-65536,this.pos)).digest()
        if (options.badBlock) digest[0] ^= 1
        return digest
      }
      assert.equal(this.ack, this.pos%65536)
      this.pos += 512
      this.remaining -= 512
      return bytes.subarray(this.pos-512,this.pos-(options.short ? 1 : 0))
    }
    async write(data) {
      this.ack = new DataView(data.buffer).getUint32(0,true)
      assert.equal(this.ack,65536-this.remaining)
      options.cancel?.abort()
    }
    async disconnect() { events.push('close') }
  }
  class ESPLoader {
    constructor({transport}) {
      this.transport=transport
      this.IS_STUB=true
      this.chip={CHIP_NAME:'ESP32',readMac:async()=> '00:11:22:33:44:55'}
      this.ESP_READ_FLASH=0xd2
    }
    async main(){ port.writable=true; events.push('connect') }
    async after(mode){events.push(mode)}
    async detectFlashSize(){return options.capacity || '16MB'}
    async flashMd5sum(addr,length) {
      assert.deepEqual([addr,length],[0,size])
      events.push('digest')
      return options.badFull ? '0'.repeat(32) : md5(bytes)
    }
    async checkCommand(_,op,packet) {
      assert.equal(op,0xd2)
      const [start,len,frame,window]=[...new Uint32Array(packet.buffer)]
      assert.deepEqual([len,frame,window],[65536,512,1])
      assert.equal(start,this.transport.pos||0)
      if (start) assert.equal(this.transport.remaining,-1)
      Object.assign(this.transport,{pos:start,remaining:len,ack:0})
      return 0
    }
  }
  return {driver:{Transport,ESPLoader},port,events}
}

function fixture() {
  // Reconstruct the public Gateway partition bytes, never a user backup.
  const bytes = new Uint8Array(size).fill(255)
  bytes[0x1000]=bytes[0x10000]=0xe9
  bytes.set(new TextEncoder().encode('PixLite Gateway USB recovery'),0x10100)
  return bytes
}

test('a read consumes the end digest, verifies framing and acknowledges cumulative bytes', async()=>{
  const data=randomBytes(65536)
  const {driver}=simulated(data)
  const out=new Uint8Array(data.length)
  await readBlock(new driver.ESPLoader({transport:new driver.Transport()}),out,0,signal)
  assert.deepEqual(out,new Uint8Array(data))
})

test('USB faults, unsupported capacity, cancellation and corrupt full reads reset and close',async()=>{
  const data=fixture()
  for(const [options,message] of [
    [{capacity:'4MB'},/16 MiB/], [{short:true},/Incomplete/], [{badBlock:true},/did not match/],
    [{cancel:new AbortController()},/aborted/], [{badFull:true},/full backup/], [{},/Unrecognised/],
  ]) {
    const {driver,port,events}=simulated(data,options)
    await assert.rejects(readBackup(port,driver,options.cancel?.signal||signal,()=>{}),message)
    assert.deepEqual(events.slice(-2),['hard_reset','close'])
  }
  const {driver,events}=simulated(data)
  await assert.rejects(readBackup({getInfo:()=>({usbVendorId:0x303a})},driver,signal,()=>{}),/CP210x/)
  assert.deepEqual(events,[])
  await assert.rejects(identify(data),/Unrecognised/)
})

test('only a re-read of a new, complete file passes, and an earlier copy cannot be overwritten',async()=>{
  const bytes=fixture(),digest=await sha256(bytes)
  let saved=new Blob([])
  const handle={
    getFile:async()=>saved,
    createWritable:async()=>({write:async data=>{saved=new Blob([data])},close:async()=>{}}),
  }
  await saveBackup(handle,{bytes,digest})
  assert.equal(saved.size,size)
  await assert.rejects(saveBackup(handle,{bytes,digest}),/new file name/)
  bytes[42]^=1
  await assert.rejects(verifyFile(new Blob([bytes]),digest),/did not match/)
  await assert.rejects(verifyFile(saved.slice(1),digest),/did not match/)
})

test('complete verified Gateway snapshot is labelled as current firmware and USB is closed', async()=>{
  const bytes=fixture()
  bytes.set(dongleFactoryFixture())
  const {driver,port,events}=simulated(bytes)
  const backup=await readBackup(port,driver,signal,()=>{})
  assert.equal(backup.kind,'gateway')
  assert.equal(backup.digest,await sha256(bytes))
  assert.deepEqual(events,['connect','digest','digest','hard_reset','close'])
})

test('ETA excludes setup, follows the last MiB and never presents a read as a saved file',()=>{
  const show=readProgress()
  const block=65536
  const start=30000
  assert.match(show(block,start),/estimating time left/)
  for (let i=2;i<=16;i++) assert.doesNotMatch(show(block*i,start+(i-1)*4000),/minutes? left/)
  assert.match(show(17*block,start+16*4000),/6% read.*about 16 minutes left/)
  for(let i=1;i<16;i++) show((17+i)*block,start+16*4000+i*2000)
  assert.match(show(33*block,start+16*4000+32000),/12% read.*about 7 minutes left/)
  assert.match(show(size-block,600000),/99% read.*less than a minute/)
  assert.equal(show(size,601000),'100% read. Checking all 16 MiB against the dongle...')
})

test('a single long background pause does not turn an eight minute estimate into an hour',()=>{
  const show=readProgress()
  for(let i=1;i<=16;i++) show(65536*i,i*2000)
  assert.match(show(17*65536,154000),/about 8 minutes left/)
})
