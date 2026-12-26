import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { createRequire } from 'node:module'
import { extname, resolve } from 'node:path'

const [siteArg, contactArg = 'targets/contact'] = process.argv.slice(2)
if (!siteArg) throw new Error('Pass a staged gateway site directory.')
const site = resolve(siteArg)
const require = createRequire(resolve(contactArg, 'package.json'))
const { chromium, firefox, webkit } = require('playwright')
const origin = 'http://127.0.0.1:9154'
const mime = { '.html': 'text/html', '.mjs': 'text/javascript', '.css': 'text/css', '.webp': 'image/webp' }

// Emulate the serial replies inside each isolated browser context. No serial
// devices, controller requests or local server are involved in these checks.
function installSerialFixture() {
  const legacy = '00124B0000000123'
  const learned = '00124B0000000456'
  const e1743 = 'TRADFRI on/off switch'
  const siteTime = 'time.site.example'
  const saved = {
    target: '192.0.2.42', mac: '001122334455', button: legacy,
    osc: { sender: '192.0.2.5', port: 9000 },
    single: { kind: 'file', file: 'Welcome.scn', loop: false },
    devices: [{ id: learned, n: 'Hall switch' }],
    inputs: [{ d: 0, e: 0x01060100, n: 'On', a: { kind: 'live' } }],
  }
  if (location.search === '?learned-only') {
    delete saved.single
    delete saved.button
    delete saved.osc
    delete saved.inputs[0].a
  }
  const rows = [
    { name: 'Lobby PixLite', mac: saved.mac, ip: '192.0.2.43' },
    { name: 'Stage PixLite', mac: '001122334466', ip: '192.0.2.44' },
  ]
  const fixture = { commands: [], failScan: false, failDevices: false }
  window.setupFixture = fixture
  const encoder = new TextEncoder(), decoder = new TextDecoder()
  const json = value => 'RSL: RESULT = ' + JSON.stringify(value)
  const send = command => {
    fixture.commands.push(command)
    if (command === 'PixLiteStatus') return 'PixLiteStatus Configured'
    if (command === 'PixLiteProfile') return 'PixLiteProfile ' + JSON.stringify({ profile: saved, siteTimeReady: true,
      actionVersion: 2, learnVersion: 1, oscVersion: 1, zigbeeModeVersion: 1, outputVersion: 1 })
    if (command === 'NtpServer1') return json({ NtpServer1: siteTime })
    if (command === 'PixLiteZigbeeMode') return 'PixLiteZigbeeMode {"state":"ready","active":"direct","available":["direct"]}'
    if (command === 'PixLiteBrowseCapabilities') return 'PixLiteBrowseCapabilities 1'
    if (command === 'PixLiteAssistant') return 'PixLiteAssistant 0'
    if (command === 'PixLiteAssistantTags') return 'PixLiteAssistantTags {"shared":false,"tags":[]}'
    if (command === 'PixLiteScan') return 'PixLiteBrowseStart queued'
    if (command.startsWith('PixLiteBrowse ')) {
      const index = Number(command.split(' ')[1])
      const state = fixture.failScan ? 'failed' : rows[index] ? 'item' : 'complete'
      return 'PixLiteBrowse ' + JSON.stringify({index,state,value:rows[index]})
    }
    if (command === 'ZbStatus') return fixture.failDevices ? '' : json({ZbStatus1:[{Device:'0x0101'},{Device:'0x0102'}]})
    if (command === 'ZbStatus2 0x0101') return json({ZbStatus2:[{Device:'0x0101',IEEEAddr:'0x'+legacy,ModelId:e1743,Endpoints:[1]}]})
    if (command === 'ZbStatus2 0x0102') return json({ZbStatus2:[{Device:'0x0102',IEEEAddr:'0x'+learned,ModelId:e1743,Endpoints:[1]}]})
    throw new Error('Unexpected serial command '+command)
  }
  Object.defineProperty(navigator,'serial',{value:{async requestPort(){
    let stream, buffer = ''
    return {
      async open({baudRate}) { if (baudRate !== 115200) throw new Error('Incorrect USB baud rate') },
      async setSignals({dataTerminalReady,requestToSend}) {
        if (dataTerminalReady || requestToSend) throw new Error('Unexpected USB reset request')
      },
      readable: new ReadableStream({start(controller){stream = controller}}),
      writable: new WritableStream({write(bytes){
        buffer += decoder.decode(bytes,{stream:true})
        for (let newline = buffer.indexOf('\n'); newline >= 0; newline = buffer.indexOf('\n')) {
          const reply = send(buffer.slice(0,newline))
          buffer = buffer.slice(newline+1)
          if (reply) stream.enqueue(encoder.encode(reply+'\n'))
        }
      }}),
      async close() {},
    }
  }}})
}

for (const [engine,launcher] of Object.entries({chromium,firefox,webkit})) {
  const browser = await launcher.launch()
  try {
    for (const width of [320,390,768,1440]) {
      const context = await browser.newContext({viewport:{width,height:960},serviceWorkers:'block'})
      try {
        const errors = []
        await context.addInitScript(installSerialFixture)
        await context.route('**/*',async route=>{
          const url = new URL(route.request().url())
          if (url.origin !== origin || !/^\/install\/[A-Za-z0-9.-]+$/.test(url.pathname)) {
            errors.push(route.request().url())
            return route.abort()
          }
          return route.fulfill({body:await readFile(resolve(site,url.pathname.slice(1))),contentType:mime[extname(url.pathname)]})
        })
        const page = await context.newPage()
        page.on('pageerror',error=>errors.push(error.message))
        page.setDefaultTimeout(10000)
        await page.goto(origin+'/install/setup.html')
        await page.getByRole('button',{name:'Connect USB',exact:true}).click()
        await page.getByText('Dongle-M connected over USB',{exact:true}).waitFor()
        const saved = page.locator('#saved-devices')
        await saved.getByText('Hall switch',{exact:true}).waitFor()
        const controllers = page.locator('#controller-list')
        const roster = page.locator('#paired-devices')
        await roster.getByText('Hall switch',{exact:true}).waitFor()
        const expectText = async (section, text) => section.getByText(text,{exact:false}).first().waitFor()
        await expectText(saved,'New address 192.0.2.43')
        await expectText(saved,'On → Return to Live')
        await expectText(saved,'/pixlite/cue/1 → Play Welcome.scn')
        await controllers.selectOption({label:'Lobby PixLite (192.0.2.43)'})
        assert.equal(await page.locator('#target').inputValue(),'192.0.2.43')
        assert.equal(await page.locator('#single-file').inputValue(),'Welcome.scn')
        assert.equal(await page.locator('#password').getAttribute('required'),'')
        await controllers.selectOption({label:'Stage PixLite (192.0.2.44)'})
        assert.equal(await page.locator('#single-file').inputValue(),'')
        await page.evaluate(()=>{window.setupFixture.failScan = true; window.setupFixture.failDevices = true})
        await page.getByRole('button',{name:'Find PixLites'}).click()
        await expectText(page.locator('#controller-result'),'could not scan')
        assert(await controllers.isDisabled())
        await page.getByRole('button',{name:'Find paired buttons',exact:true}).click()
        await expectText(page.locator('#pairing-result'),'Could not read paired devices')
        assert(await page.locator('#paired-device').isDisabled())
        assert.equal(await page.locator('#button').inputValue(),'00124B0000000123')
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
        await page.getByRole('button',{name:'Disconnect USB',exact:true}).click()
        await page.getByRole('button',{name:'Connect USB',exact:true}).waitFor()
        assert.equal(await page.locator('#target').inputValue(),'')
        assert.equal(await page.locator('#button').inputValue(),'')
        assert.equal(await page.locator('#ntp').inputValue(),'')
        assert(!await page.locator('#osc').isChecked())
        await page.goto(origin+'/install/setup.html?learned-only')
        await page.getByRole('button',{name:'Connect USB',exact:true}).click()
        await expectText(saved, 'On → No action')
        const progress = page.locator('#setup-progress')
        await progress.locator('li[data-done=true] a[href="#setup-inputs"]').waitFor()
        const next = progress.locator('li[data-done=false] a[href="#learned-setup"]')
        await next.focus()
        await page.keyboard.press('Enter')
        await page.waitForURL('**#learned-setup')
        await page.getByRole('button',{name:'Learn a press',exact:true}).waitFor()
        assert.equal(await progress.getByText(/Trigger a cue/).count(), 0)
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
        assert.deepEqual(errors,[])
        assert((await page.evaluate(()=>window.setupFixture.commands)).every(command=>!/^PixLiteConfig|^ZbBind|^NtpServer1 /.test(command)))
        console.log(engine+' '+width+': connection, mappings, changed address and stale-device recovery passed')
      } finally { await context.close() }
    }
  } finally { await browser.close() }
}
