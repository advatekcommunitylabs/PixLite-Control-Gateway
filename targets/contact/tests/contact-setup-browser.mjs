// Run after pnpm build:web. Use the actual embedded page and mock all device I/O.
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {gunzipSync} from 'node:zlib'
import {chromium} from 'playwright'

const html = gunzipSync(await readFile(new URL('../build/web/index.html.gz', import.meta.url)))
const {boards} = JSON.parse(await readFile(new URL('../boards/manifest.json', import.meta.url)))
const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH})
try {
  for (const board of boards) {
    const isolated = board.inputHardware === 'isolated-digital-input'
    const page = await browser.newPage({serviceWorkers:'block'})
    const errors = [], writes = []
    page.setDefaultTimeout(5000)
    page.on('pageerror', error => errors.push(error.message))
    const config = {
      boardCapabilities:{allowedInputPins:board.allowedInputPins,inputHardware:isolated?'isolated':'direct'},
      inputs:Array.from({length:8}, () => ({enabled:false})),
      pixlites:[{id:'main',host:'192.0.2.3',name:'القاعة 1'}],
      network:{uplink:'ethernet', hostname:'gateway', ethernet:{mode:'dhcp'}},
    }
    await page.route('**/*', route => {
      const request = route.request()
      const url = new URL(request.url())
      const path = url.pathname
      if (url.origin === 'http://127.0.0.1:9887') {
        if (path === '/') return route.fulfill({contentType:'text/html',body:html})
        if (path === '/api/config') {
          if (request.method() === 'POST') writes.push(request.postDataJSON())
          return route.fulfill({json:config})
        }
        if (path === '/api/state') return route.fulfill({json:{uplinkOnline:true,ip:'192.0.2.4',uplink:'Ethernet'}})
        if (path === '/api/media') return route.fulfill({json:{scenes:['Welcome.scn']}})
        if (path === '/api/inputs') return route.fulfill({json:{inputs:[]}})
      }
      errors.push(path)
      return route.abort()
    })
    await page.goto('http://127.0.0.1:9887/')
    await page.getByText('2 of 3 setup steps').waitFor()
    await page.getByRole('button',{name:'Add input',exact:true}).click()
    const pin = page.locator('#i0-gpio')
    assert.equal(await pin.locator('option').nth(1).innerText(), isolated?'DI1 (GPIO 4)':'GPIO 1')
    await pin.selectOption({index:1})
    const saved = page.locator('#input-save-status')
    await saved.getByText('Saved',{exact:true}).waitFor()
    assert.equal(await page.innerText('#setup-progress'),'2 of 3 setup steps')
    await page.locator('#i0-name').fill('مدخل ٢')
    await page.locator('#i0-onAction-kind').selectOption('playScene')
    await page.locator('#i0-onAction-media').fill('Welcome.scn')
    await saved.getByText('Saved',{exact:true}).waitFor()
    assert.equal(writes.at(-1).inputs[0].onAction.mediaName,'Welcome.scn')
    assert.equal(writes.at(-1).inputs[0].gpio,board.allowedInputPins[0])
    await page.getByText('Cue assigned',{exact:true}).waitFor()
    for (const dir of ['ltr','rtl']) {
      await page.evaluate(dir => { document.documentElement.dir = dir },dir)
      for (const [width,height] of [[320,568],[390,844],[640,360],[768,1024],[900,640],[1280,800]]) {
        await page.setViewportSize({width,height})
        const clipped = await page.evaluate(() => {
          const issues = [...document.querySelectorAll('button,input,select,.input-card,.quick-start a')].filter(el => {
            const rect = el.getBoundingClientRect()
            return rect.width && (rect.left < -1 || rect.right > innerWidth+1)
          }).map(el => el.id || el.className)
          if (document.documentElement.scrollWidth > innerWidth+1) issues.push('page')
          return issues
        })
        assert.deepEqual(clipped,[],board.id+' '+dir+' '+width+' '+clipped)
      }
    }
    assert.deepEqual(errors,[])
    await page.close()
    console.log(board.id, 'passed')
  }
} finally { await browser.close() }
