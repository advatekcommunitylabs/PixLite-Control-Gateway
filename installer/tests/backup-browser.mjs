import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
import {dongleFactoryFixture} from '../../targets/contact/tests/dongle-factory-fixture.mjs'

// Browser-only substitute for the serial device and the operating system file
// chooser. All reader logic, checksum checks and UI handlers run unmodified.
export async function mockBackup(page) {
  const data=Buffer.alloc(16*1024*1024,255)
  dongleFactoryFixture().copy(data)
  const md5=bytes=>createHash('md5').update(bytes).digest('hex')
  const digests=Array.from({length:256},(_,i)=>md5(data.subarray(i*65536,(i+1)*65536)))
  await page.route('**/usb/backup-driver.mjs',async route=>{
    const driver=await route.fetch()
    const source=await driver.text()
    assert.match(source,/export \{ ESPLoader, Transport \}/)
    // Import the real dialog for the confirmation and completion test.
    const bundle=source.split("'")[1]
    await route.fulfill({contentType:'text/javascript',body:`
      import {ESPLoader as RealLoader, Transport as RealTransport} from '${bundle}'
      if (!RealLoader.prototype.checkCommand || !RealTransport.prototype.read) throw Error('Missing ESP driver')
      const data=new Uint8Array(16777216).fill(255)
      data.set(Uint8Array.from(atob('${data.subarray(0,0x12000).toString('base64')}'),c=>c.charCodeAt(0)))
      data.set(${JSON.stringify([...data.subarray(0xe0000,0xe0080)])},0xe0000)
      const digests=${JSON.stringify(digests)}
      export class Transport {
        constructor(port){this.port=port}
        async disconnect(){this.port.writable=null}
        async read(){
          if (this.end===this.pos) return Uint8Array.from(digests[this.end/65536-1].match(/../g),x=>parseInt(x,16))
          this.pos+=512
          return data.subarray(this.pos-512,this.pos)
        }
        async write(){}
      }
      export class ESPLoader {
        constructor({transport}){
          this.transport=transport
          this.chip={CHIP_NAME:'ESP32',readMac:async()=> '10:11:12:13:14:15'}
          this.IS_STUB=true
        }
        async main(){this.transport.port.writable=true}
        async detectFlashSize(){return '16MB'}
        async flashMd5sum(){return '${md5(data)}'}
        async checkCommand(_,op,packet){
          this.transport.pos=new DataView(packet.buffer).getUint32(0,true)
          this.transport.end=this.transport.pos+65536
          if (this.transport.pos===8388608 && window.pauseAtHalf) {
            await new Promise(resolve=>{ window.resumeBackup=resolve })
          }
          return 0
        }
        async after(){}
      }`})
  })
  await page.addInitScript(()=>{
    window.portEvents=[]
    const port=window.testPort=Object.assign(new EventTarget(),{
      getInfo(){return {usbVendorId:0x10c4,usbProductId:0xea60}},
      async open(){window.portEvents.push('open')},
      async close(){window.portEvents.push('close')},
    })
    Object.defineProperty(navigator,'serial',{value:{
      async requestPort(){window.portEvents.push('picker');return port},
    }})
    window.showSaveFilePicker=async options=>{
      if(window.saveMode==='cancel')throw new DOMException('cancel','AbortError')
      if(window.saveMode==='file'){
        // Use a real FileSystemFileHandle inside this disposable browser
        // context. The OS picker and USB device are still simulated.
        const directory=await navigator.storage.getDirectory()
        window.savedName=options.suggestedName
        return directory.getFileHandle(options.suggestedName,{create:true})
      }
      let file=new Blob([])
      return { name:options.suggestedName, getFile:async()=>file, createWritable:async()=>({
        async write(bytes){file=new Blob([window.saveMode==='corrupt'?bytes.slice(1):bytes])},
        async close(){},
      }) }
    }
  })
}

export async function runBackup(page, testRetry=false) {
  await page.getByText('Allow 10 to 15 minutes for the backup.',{exact:true}).waitFor()
  const stage = page.locator('[data-stages] [aria-current="step"]')
  const heading = page.locator('[data-backup] h2')
  const meter = page.locator('[data-backup] progress')
  assert.equal(await stage.textContent(), 'Back up')
  await page.locator('[data-label]').check()
  const canLeave=()=>page.evaluate(()=>window.dispatchEvent(new Event('beforeunload',{cancelable:true})))
  assert.equal(await canLeave(),true)
  if(testRetry)await page.evaluate(()=>{ window.pauseAtHalf=true })
  await page.locator('[data-read]:enabled').click()
  if(testRetry){
    await page.waitForFunction(()=>typeof window.resumeBackup==='function')
    assert.match(await page.locator('[data-counter]').innerText(),/^50% read \(8\.0 of 16 MiB\)/)
    assert.equal(await meter.evaluate(el=>el.position), 0.5)
    assert.equal(await canLeave(),false)
    assert(await page.locator('[data-save]').isHidden())
    assert(await page.locator('[data-confirm]').isDisabled())
    // A late frame from a lost connection must never unlock installation.
    await page.evaluate(()=>{
      window.testPort.dispatchEvent(new Event('disconnect'))
      window.pauseAtHalf=false
      window.resumeBackup()
    })
    await page.getByText(/USB disconnected. Reconnect/).waitFor()
    assert.equal(await heading.innerText(), 'Back up your Dongle-M')
    assert(await meter.isHidden())
    await page.locator('[data-read]:enabled').waitFor()
    assert.equal(await canLeave(),true)
    assert(await page.locator('[data-save]').isHidden())
    assert(await page.locator('[data-confirm]').isDisabled())
    assert.equal(await page.locator('[manifest]').count(),0)
    await page.locator('[data-read]').click()
  }
  await page.locator('[data-save]').waitFor()
  assert.equal(await canLeave(),false)
  assert.equal(await heading.innerText(), 'Ready to save')
  assert.match(await page.locator('[data-counter]').innerText(),/100% read and checked. File not saved yet/)
  assert(await meter.isVisible())
  assert.equal(await meter.evaluate(el=>el.position), 1)
  const confirm=page.locator('[data-confirm]')
  assert.equal(await confirm.isEnabled(),false)
  if(testRetry){
    for(const [mode,message] of [['cancel',/Save cancelled/],['corrupt',/did not match/]]){
      await page.evaluate(value=>window.saveMode=value,mode)
      await page.locator('[data-save]').click()
      await page.getByText(message).waitFor()
      assert.equal(await page.locator('[data-note]').getAttribute('data-tone'),mode==='cancel'?'warning':'error')
      assert.equal(await stage.textContent(), 'Back up')
      assert.equal(await heading.innerText(), 'Ready to save')
      assert.equal(await meter.evaluate(el=>el.position), 1)
      assert.equal(await confirm.isEnabled(),false)
    }
    await page.evaluate(()=>window.saveMode='file')
  }
  await page.locator('[data-save]').click()
  await page.getByText(/Saved and verified 16 MiB/).waitFor()
  assert.equal(await stage.textContent(), 'Install')
  assert(await heading.isVisible())
  assert.equal(await heading.innerText(), 'Backup complete')
  assert(await meter.isHidden())
  assert.equal(await page.locator('[data-note]').getAttribute('data-tone'),'success')
  assert.equal(await canLeave(),true)
  assert.match(await page.locator('[data-note]').textContent(),/Current Gateway copy/)
  if(testRetry){
    const saved=await page.evaluate(async()=>{
      const directory=await navigator.storage.getDirectory()
      const handle=await directory.getFileHandle(window.savedName)
      const file=await handle.getFile()
      await directory.removeEntry(window.savedName)
      return {name:file.name,size:file.size}
    })
    assert.match(saved.name,/^Dongle-M-gateway-131415-.*[.]bin$/)
    assert.equal(saved.size,16*1024*1024)
  }
  assert.deepEqual(await page.evaluate(()=>window.portEvents),testRetry?['picker','picker']:['picker'])
}
