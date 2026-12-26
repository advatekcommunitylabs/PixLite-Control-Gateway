// Isolate every request, including Web Serial. No local server or device required.
import assert from 'node:assert/strict'
import { createRequire } from 'node:module'
import { readFile } from 'node:fs/promises'
import { resolve, sep } from 'node:path'
const { chromium } = createRequire(new URL('../../targets/panel/package.json', import.meta.url))('playwright')
if (!process.argv[2]) throw Error('Pass the staged install directory.')
const directory = resolve(process.argv[2])
const base = 'http://127.0.0.1:9898/gateway/install/'
const browser = await chromium.launch(process.argv.includes('--edge') ? { channel:'msedge' } : {})
try {
  for (const width of [320, 390, 768, 1024, 1280]) {
    const page = await browser.newPage({ viewport: { width, height: 850 }, serviceWorkers: 'block' })
    const errors = []
    page.on('pageerror', error => errors.push(error.message))
    page.setDefaultTimeout(10000)
    await page.route('**/*', async route => {
      const url = route.request().url()
      if (!url.startsWith(base)) return route.abort()
      const name = new URL(url).pathname.slice(new URL(base).pathname.length)
      const path = resolve(directory, name || 'index.html')
      if (!path.startsWith(directory + sep)) return route.abort()
      await route.fulfill({ path })
    })
    await page.addInitScript(() => {
      window.webWrites = 0
      let connectedBefore = false, portBusy = true
      Object.defineProperty(navigator, 'serial', { value: { async requestPort() {
        if (portBusy) {
          portBusy = false
          return { async open() { throw new DOMException('Port in use', 'NetworkError') }, async close() {} }
        }
        const replies = {
          ZbStatus: 'RSL: RESULT = {"ZbStatus1":[]}',
          PixLiteStatus: 'PixLiteStatus Unconfigured',
          PixLiteProfile: 'PixLiteProfile {"profile":null,"siteTimeReady":true,"gatewayName":"PixLite Control Gateway","webEnabled":false,"webAddress":"192.0.2.25"}',
          NtpServer1: 'RSL: RESULT = {"NtpServer1":"192.0.2.5"}',
          PixLiteBrowseCapabilities: 'PixLiteBrowseCapabilities 1',
          PixLiteAssistant: 'PixLiteAssistant 0',
          PixLiteAssistantTags: 'PixLiteAssistantTags {"shared":false,"tags":[]}',
          PixLiteScan: 'PixLiteBrowseStart queued',
          'PixLiteBrowse 0': 'PixLiteBrowse {"index":0,"state":"item","value":{"ip":"192.0.2.10","mac":"02AABBCCDDEE","name":"Lobby"}}',
          'PixLiteBrowse 1': 'PixLiteBrowse {"index":1,"state":"item","value":{"ip":"192.0.2.11","mac":"02AABBCCDDEF","name":"Stage"}}',
          'PixLiteBrowse 2': 'PixLiteBrowse {"index":2,"state":"complete"}',
        }
        if (connectedBefore) {
          replies.PixLiteProfile = 'PixLiteProfile ' + JSON.stringify({profile:{target:'192.0.2.10',mac:'02AABBCCDDEE',
            osc:{sender:'192.0.2.42',port:8000}},actionVersion:2,learnVersion:1,peerLimit:3,webEnabled:false,siteTimeReady:true})
          replies.PixLitePeers = 'PixLitePeers {"peers":[]}'
        }
        connectedBefore = true
        let stream, pending = ''
        return {
          async open() {}, async close() {}, async setSignals() {},
          readable: new ReadableStream({ start(controller) { stream = controller } }),
          writable: new WritableStream({ write(bytes) {
            pending += new TextDecoder().decode(bytes)
            if (!pending.endsWith('\n')) return
            const command = pending.trim()
            pending = ''
            if (command.startsWith('PixLitePeer ')) {
              const peer = JSON.parse(command.slice('PixLitePeer '.length))
              if (peer.mac !== '02AABBCCDDEF' || (!peer.remove && (peer.ip !== '192.0.2.11' ||
                !/^[A-Za-z0-9_-]{43}$/.test(peer.token)))) throw Error('Wrong peer')
              replies[command] = 'PixLitePeerResult saved'
              replies.PixLitePeers = 'PixLitePeers ' + JSON.stringify({peers:peer.remove ? [] : [{mac:peer.mac,ip:peer.ip,name:peer.n}]})
            }
            if (/^PixLiteWeb (?:[a-f0-9]{64}|off)$/.test(command)) {
              window.webWrites++
              replies[command] = 'PixLiteWebResult saved'
              replies.PixLiteProfile = replies.PixLiteProfile.replace(/"webEnabled":(true|false)/,
                '"webEnabled":' + !command.endsWith(' off'))
            }
            if (command === 'PixLiteName Foyer West') {
              replies[command] = 'PixLiteNameResult saved'
              replies.PixLiteProfile = replies.PixLiteProfile.replace('PixLite Control Gateway', 'Foyer West')
            }
            if (!Object.hasOwn(replies, command)) throw Error('Unexpected serial request ' + command.split(' ')[0].slice(0,24))
            stream.enqueue(new TextEncoder().encode(replies[command] + '\r\n'))
          } }),
        }
      } } })
    })
    const fits = async () => assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), width + 'px')
    // Both direct and staged pages must load the approved image, even offline.
    const checkLogo = async variant => {
      const logo = page.locator('.wordmark img:visible')
      assert.equal(await logo.count(), 1)
      assert.equal(await logo.getAttribute('src'), 'advatek-logo-' + variant + '.webp')
      assert.equal(await logo.getAttribute('alt'), 'Advatek')
      assert.equal(await page.locator('.wordmark').innerText(), '')
      await logo.evaluate(image => image.decode())
      assert.deepEqual(await logo.evaluate(image => [image.naturalWidth, image.naturalHeight]), [240, 49])
    }
    await page.goto(base)
    await fits()
    await checkLogo('standard')
    await page.locator('#setup-theme').click()
    await checkLogo('white')
    // Follow the actual hardware card. The setup link moves into its workspace.
    await page.locator('#sonoff-dongle-m-mg24 .board-action').click()
    await page.locator('#flash').waitFor()
    await fits()
    await page.getByRole('link', { name: 'Set up an installed Dongle-M' }).click()
    await page.locator('body.setup-page #setup-theme:not([hidden])').waitFor()
    assert.equal(await page.locator('html').getAttribute('data-theme'), 'dark')
    await checkLogo('white')
    assert.equal(await page.locator('#profile').isVisible(), false)
    await fits()
    await page.locator('#connect').click()
    await page.locator('#connection').getByText(/Disconnect USB in other setup tabs/).waitFor()
    assert.equal(await page.locator('#usb-state').getAttribute('data-connected'), 'false')
    await fits()
    await page.locator('#connect').click()
    await page.locator('#usb-state[data-connected=true]').waitFor()
    await page.getByText('2 PixLite controllers found.').waitFor()
    assert.equal(await page.locator('#manual-controller').evaluate(el => el.open), false)
    assert.equal(await page.locator('#setup-progress li[data-done=true]').count(), 0)
    for (const [value,message] of [
      ['a'.repeat(14), /at least 15/], ['b'.repeat(97), /at most 96/],
      [' '.repeat(15), /just spaces/], ['an accent in café', /ASCII/],
    ]) {
      for (const id of ['#web-password','#web-repeat']) {
        await page.fill(id,value)
        assert.equal(await page.inputValue(id),value)
      }
      await page.locator('#web-save').click()
      assert.match(await page.innerText('#web-result'),message)
      assert.equal(await page.evaluate(()=>document.activeElement.id),'web-password')
    }
    await page.locator('#web-password').fill('test only passphrase')
    await page.locator('#web-repeat').fill('different')
    await page.locator('#web-save').click()
    await page.getByText(/passwords do not match/).waitFor()
    assert.equal(await page.evaluate(()=>document.activeElement.id),'web-repeat')
    assert.equal(await page.evaluate(()=>window.webWrites),0)
    await page.locator('#web-repeat').fill('test only passphrase')
    await page.locator('#web-save').click()
    await page.getByText(/Password saved/).waitFor()
    assert.equal(await page.evaluate(()=>window.webWrites),1)
    assert.equal(await page.inputValue('#web-repeat'),'')
    assert.equal(await page.locator('#web-password').inputValue(), '')
    assert.equal(await page.locator('#web-state a').getAttribute('href'), 'http://192.0.2.25/')
    assert.match(await page.innerText('#web-state'), /Disconnect USB here/)
    await fits()
    await page.locator('#web-off').click()
    await page.getByText('Ethernet workspace disabled.').waitFor()
    await page.locator('#gateway-name').fill('Foyer West')
    await page.locator('#save-name').click()
    await page.getByRole('heading', { name: 'Foyer West' }).waitFor()
    assert.equal(await page.locator('#setup-progress li[data-done=true]').count(), 1)
    await page.locator('#controller-list').selectOption('1')
    assert.equal(await page.locator('#setup-progress li[data-done=true]').count(), 1)
    assert.equal(await page.locator('#target').inputValue(), '192.0.2.11')
    assert.equal(await page.locator('#mac').inputValue(), '02AABBCCDDEF')
    await fits()
    await page.locator('#setup-theme').click()
    await checkLogo('standard')
    await page.fill('#web-password','unsubmitted fixture')
    await page.fill('#web-repeat','unsubmitted fixture')
    await page.locator('#disconnect').click()
    await page.locator('#usb-state[data-connected=false]').waitFor()
    assert.equal(await page.inputValue('#web-password'),'')
    assert.equal(await page.inputValue('#web-repeat'),'')
    assert.equal(await page.locator('#saved-setup').isVisible(), false)
    await page.locator('#connect').click()
    await page.locator('#extra-controllers').waitFor()
    await page.locator('#peer-select').selectOption('02AABBCCDDEF')
    await page.fill('#peer-name','Stage east')
    await page.fill('#peer-password','Fixture password only')
    await page.locator('#peer-save').click()
    await page.waitForFunction(()=>document.querySelector('#peer-status').textContent.length>0)
    assert.match(await page.innerText('#peer-status'), /Saved/)
    assert.deepEqual(errors, [])
    await page.locator('#peer-list').getByText('Stage east').waitFor()
    assert.equal(await page.inputValue('#peer-password'),'')
    assert.equal(await page.inputValue('#mac'),'02AABBCCDDEE')
    // Exercise a real JSON download and reimport in the isolated browser.
    // Extra Ethernet controllers and passwords must stay out of the export.
    const pendingDownload = page.waitForEvent('download')
    await page.locator('#export-backup').click()
    const download = await pendingDownload
    assert.equal(download.suggestedFilename(),'pixlite-dongle-m-backup.json')
    const file = await download.path()
    const json = await readFile(file,'utf8')
    assert.doesNotMatch(json,/password|token|02AABBCCDDEF|192\.0\.2\.11|Stage east|test only passphrase|unsubmitted fixture/i)
    assert.equal(JSON.parse(json).settings.cues.pixlite.mac,'02AABBCCDDEE')
    await page.locator('#setup-backup summary').first().click()
    await page.locator('#backup-file').setInputFiles(file)
    await page.locator('#import-backup').click()
    await page.locator('#backup-result').getByText(/Backup loaded/).waitFor({timeout:5000})
    assert.equal(await page.evaluate(()=>window.webWrites),2)
    await download.delete()
    await fits()
    page.once('dialog', d => d.accept())
    await page.locator('#peer-list').getByText('Remove').click()
    await page.getByText(/Removed. Refresh/).waitFor()
    assert.equal(await page.locator('#peer-list button').count(),0)
    await page.locator('#disconnect').click()
    await page.locator('#usb-state[data-connected=false]').waitFor()
    assert.deepEqual(errors, [])
    await page.close()
    console.log(width + 'px: chooser, theme, USB, discovery, selection, additional PixLite and disconnect passed')
  }
} finally {
  await browser.close()
}
