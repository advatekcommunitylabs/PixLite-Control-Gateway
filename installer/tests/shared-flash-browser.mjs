import {mockBackup,runBackup} from './backup-browser.mjs'
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { fixtureRelease } from './fixture-release.mjs'
import { createRequire } from 'node:module'
import { createInterface } from 'node:readline'
import { resolve } from 'node:path'

const { chromium } = createRequire(new URL('../../targets/panel/package.json', import.meta.url))('playwright')
const [preview, option] = process.argv.slice(2)
const sonoffOnly = option === '--sonoff-only'
const gated = option === '--gated' || sonoffOnly
const stockDirectory = gated ? undefined : option
if (!preview) throw Error('Pass the staged installer URL and optionally a built Touch Panel stock kit directory.')

const panel = 'portworld-yc-sm43p-395hsd'
const dongle = 'sonoff-dongle-m-mg24'
const espBoards = ['waveshare-esp32-s3-eth', 'waveshare-esp32-s3-eth-8di-8ro', dongle]
const installationUrl = (board, mode) => {
  const url = new URL(preview)
  url.searchParams.set('board', board)
  if (mode) url.searchParams.set('mode', mode)
  url.hash = 'flash'
  return url.href
}

async function ownStockServer(directory, callback) {
  const child = spawn(process.env.PIXLITE_STOCK_PYTHON || 'python', ['-u', 'serve-stock.py'], {
    cwd: resolve(directory), stdio: ['ignore', 'pipe', 'inherit'], windowsHide: true,
  })
  const exit = new Promise(done => child.once('close', done))
  const lines = createInterface({ input: child.stdout })
  try {
    const address = await new Promise((done, reject) => {
      const timer = setTimeout(() => reject(Error('The stock server did not announce its installer page.')), 5000)
      child.once('error', reject)
      lines.once('line', line => {
        clearTimeout(timer)
        const match = line.match(/http:\/\/127\.0\.0\.1:\d+\/\?\S+/)
        if (match) done(match[0])
        else reject(Error('The stock launcher did not announce the shared entry page.'))
      })
    })
    await callback(address)
  } finally {
    lines.close()
    child.kill()
    await exit
  }
}

async function withinViewport(page) {
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth))
}

const browser = await chromium.launch(sonoffOnly ? { channel: 'msedge' } : {})
try {
  const page = await browser.newPage()
  for (const width of [320, 390, 768, 1280]) {
    await page.setViewportSize({ width, height: 850 })
    await page.goto(preview)
    await withinViewport(page)
    const drawings = page.locator('.hardware-grid article .board-art:visible')
    assert.equal(await drawings.count(), 4)
    assert.equal(await page.locator('.hardware-grid article .board-action:visible').count(), 4)
    if (sonoffOnly) assert.equal(await page.locator('.hardware-grid .primary').count(), 1)
    const panelAction = page.locator(`#${panel} a.primary`)
    if (sonoffOnly || (gated && await panelAction.count() === 0)) {
      // Customers see the guide. A bookmarked installer URL must stay gated too.
      assert.equal(await panelAction.count(), 0)
      assert.equal(await page.locator('.hardware-grid small').filter({ hasText: 'USB installer pending' }).count(), 3)
      await page.locator(`#${panel} .board-action`).click()
      await page.getByRole('link', { name: 'Panel setup and recovery guide' }).waitFor()
      assert(await page.locator('.board-id .board-art').isVisible())
      await withinViewport(page)
    } else {
      await panelAction.click()
    }
    await page.getByRole('heading', { name: 'Portworld YC-SM43P', exact: true }).waitFor()
    assert.equal(new URL(page.url()).pathname, new URL(preview).pathname)
    if (gated) {
      await page.getByText(/Signed updates are awaiting hardware checks/).waitFor()
      assert.equal(await page.locator('#flash iframe').count(), 0)
      await withinViewport(page)
      continue
    }
    const frame = page.frameLocator('#flash iframe')
    await frame.getByText(/Signed release \d+ is available/).waitFor()
    assert.equal(await frame.locator('#install').isDisabled(), true)
    await page.locator('#setup-theme').click()
    const theme = await page.locator('html').getAttribute('data-theme')
    assert.equal(await frame.locator('html').getAttribute('data-theme'), theme)
    assert(await frame.locator('html').evaluate(html => html.scrollWidth <= html.clientWidth))
    await withinViewport(page)
  }

  await page.getByRole('link', { name: 'Factory Portworld firmware', exact: true }).click()
  await page.getByText(/First installation is awaiting hardware checks|Private bench kit/).waitFor()
  assert.equal(await page.locator('#flash iframe').count(), 0)
  await page.getByRole('link', { name: 'Choose another device' }).click()
  await page.locator('.hardware-grid').waitFor()

  const releaseFetches = []
  page.on('request', request => {
    if (request.url().includes('/usb/releases/')) releaseFetches.push(request.url())
  })
  for (const board of espBoards) {
    if (sonoffOnly && board === dongle) continue
    await page.goto(preview)
    await page.locator('#' + board + ' .board-action').click()
    assert.equal(page.url(), installationUrl(board))
    assert(await page.locator('.board-id .board-art').isVisible())
    await page.locator('#flash [data-status]').filter({ hasText: /qualification|gated/ }).waitFor()
    assert.equal(await page.locator('esp-web-install-button').count(), 0)
    await withinViewport(page)
  }
  assert.deepEqual(releaseFetches, [])

  if (sonoffOnly) {
    // Check the production entry points and the common mobile / non-serial case.
    await page.goto(preview)
    await mockBackup(page)
    const entry = page.locator('#' + dongle + ' a.primary')
    assert(await entry.isVisible())
    await entry.click()
    await runBackup(page,true)
    await page.locator('#flash [data-confirm]:enabled').waitFor()
    assert.equal(await page.locator('esp-web-install-button').count(), 0)
    const backup = page.locator('#flash [data-backup-guide]')
    const guide = await browser.newPage()
    await guide.goto(await backup.evaluate(a => a.href))
    await guide.locator('#before-you-install').waitFor()
    await guide.close()
    for (const width of [320, 390, 768, 1280]) {
      await page.setViewportSize({ width, height: 850 })
      await withinViewport(page)
    }
    const unsupported = await browser.newPage()
    await unsupported.addInitScript(() => Object.defineProperty(navigator, 'serial', { value: undefined }))
    await unsupported.goto(installationUrl(dongle))
    await unsupported.getByText(/USB serial is unavailable/).waitFor()
    assert(await unsupported.locator('#flash [data-confirm]').isDisabled())
    assert.equal(await unsupported.locator('esp-web-install-button').count(), 0)
    await unsupported.close()

    const noPicker = await browser.newPage()
    await noPicker.addInitScript(() => {
      Object.defineProperty(navigator, 'serial', { value:{ requestPort() { throw Error('Unexpected USB access') } } })
      Object.defineProperty(window, 'showSaveFilePicker', { value:undefined })
    })
    await noPicker.goto(installationUrl(dongle))
    await noPicker.getByText(/Saving a local recovery file requires/).waitFor()
    assert(await noPicker.locator('#flash [data-read]').isHidden())
    assert(await noPicker.locator('#flash [data-confirm]').isDisabled())
    assert.equal(await noPicker.locator('#flash [manifest]').count(), 0)
    await noPicker.close()

    // A firmware integrity failure precedes any flash write. Never suggest
    // recovery when the user only needs to retry a download.
    await page.route('**/firmware-factory.bin', route => route.fulfill({ body: 'invalid firmware' }))
    await page.locator('#flash [data-confirm]').check()
    await page.getByText(/Nothing was written/).waitFor()
    assert.equal(await page.locator('esp-web-install-button').count(), 0)
    await page.unroute('**/firmware-factory.bin')
    await page.evaluate(()=>window.testPort.dispatchEvent(new Event('disconnect')))
    await page.getByText(/USB disconnected\. Your saved backup is safe/).waitFor()
    assert(await page.locator('[data-confirm]').isDisabled())
    assert.equal(await page.locator('#flash [manifest]').count(), 0)
  }

  // For a staged SONOFF release use the actual catalogue and download.
  // The completion dialog remains simulated. Never request a serial port.
  for (const board of sonoffOnly ? [dongle] : espBoards) {
    const fixture = fixtureRelease(board)
    const context = await browser.newContext()
    try {
      if (!sonoffOnly) await context.route('**/usb/catalog.json', async route => {
        const response = await route.fetch()
        const index = await response.json()
        index.boards.find(entry => entry.id === board).status = 'qualified'
        await route.fulfill({ response, json: index })
      })
      if (!sonoffOnly) await context.route('**/usb/releases/**', async route => {
        const path = new URL(route.request().url()).pathname
        assert(path.includes(`/usb/releases/${board}/`))
        if (path.endsWith('/release.json')) await route.fulfill({ json: fixture.metadata })
        else await route.fulfill({ body: fixture.bytes, contentType: 'application/octet-stream' })
      })
      const qualified = await context.newPage()
      const downloads = []
      qualified.on('request', request => {
        const path = new URL(request.url()).pathname
        if (path.includes('/usb/releases/')) downloads.push(path.split('/usb/releases/')[1])
      })
      if (board === dongle) await mockBackup(qualified)
      await qualified.goto(installationUrl(board))
      if (board === dongle) await runBackup(qualified)
      await qualified.locator('#flash [data-confirm]:enabled').waitFor()
      assert.deepEqual(downloads, [])
      await qualified.locator('#flash [data-confirm]').check()
      const installer = qualified.locator('#flash [manifest]')
      await installer.waitFor()
      if (sonoffOnly) {
        assert.equal(await qualified.locator('#flash a[href$="setup.html"]:visible').count(), 0)
        for (const width of [320, 390, 768, 1280]) {
          await qualified.setViewportSize({ width, height: 850 })
          await withinViewport(qualified)
          if (width >= 761) {
            const tick = await qualified.locator('[data-stages] li').first()
              .evaluate(el => getComputedStyle(el, '::before').content)
            assert.equal(tick, '"✓"')
          }
        }
      }
      const manifest = await installer.evaluate(async element => (await fetch(element.getAttribute('manifest'))).json())
      assert.deepEqual(downloads, [board + '/release.json', ...fixture.metadata.parts.map(part => board + '/' + part.path)])
      assert.equal(manifest.new_install_prompt_erase, true)
      assert.equal(manifest.builds[0].chipFamily, fixture.metadata.chipFamily)
      assert.deepEqual(manifest.builds[0].parts.map(part => part.offset), fixture.offsets)

      // Exercise the real activation and close handlers. A manually inserted
      // dialog would miss a second picker request or a port left open on Done.
      await qualified.evaluate(async () => {
        const entry = new URL('usb/esp-web-tools/install-button.js', location.href)
        const source = await (await fetch(entry)).text()
        const bundle = /import\("(\.\/install-dialog-[\w-]+\.js)"\)/.exec(source)?.[1]
        if (!bundle) throw new Error('Pinned installer dialog bundle is missing')
        await import(new URL(bundle, entry))
        if(!window.testPort){
        const events = window.portEvents = []
        Object.defineProperty(navigator, 'serial', { value: {
          async requestPort() {
            events.push('picker')
            return {
              async open() { events.push('open') },
              async close() { events.push('close') },
            }
          },
        } })
        }
        // Only device communications and the write result are simulated.
        const Dialog = customElements.get('ewt-install-dialog')
        Dialog.prototype._initialize = async function () {
          this._manifest = await (await fetch(this.manifestPath)).json()
          this._state = 'INSTALL'
        }
      })
      await qualified.locator('#flash [manifest] [slot="activate"]').click()
      // Entering INSTALL resets progress. Wait for the confirmation screen
      // before simulating a verified write on this isolated mock port.
      await qualified.getByText('Confirm Installation', { exact: true }).waitFor({ timeout: 5000 })
      await qualified.locator('ewt-install-dialog').evaluate(async dialog => {
        dialog._installConfirmed = true
        dialog._client = null
        dialog._installState = { state: 'finished' }
        dialog.requestUpdate()
        await dialog.updateComplete
        if (dialog.shadowRoot?.querySelector('ewt-page-message')?.label !== 'Installation complete!') {
          throw new Error('The pinned dialog did not render its completed state')
        }
      })
      await qualified.getByText('Done', { exact: true }).click()
      const next = qualified.getByRole('link', { name: board === dongle ? 'Continue to Dongle-M setup' : 'Open Contact Trigger setup guide' })
      await next.waitFor()
      assert.deepEqual(await qualified.evaluate(() => window.portEvents), ['picker', 'open', 'close'])
      const instructions = qualified.locator('[data-after-install]')
      assert.equal(await instructions.locator('li').count(), 4)
      if (board === dongle) {
        assert.equal(await qualified.locator('[data-stages] [aria-current="step"]').textContent(), 'Set up')
        assert.equal(await qualified.locator('#flash a[href$="setup.html"]:visible').count(), 1)
        assert.equal(await qualified.locator('#flash-help a[href*="dongle.sonoff.tech"]').isVisible(), true)
        assert.match(await instructions.innerText(), /CP210x/)
        assert.match(await qualified.locator('[data-status]').innerText(), /Installation complete\. Backup saved and verified\./)
        assert.match(await instructions.innerText(), /Enable Ethernet access/)
        const manual = instructions.getByRole('link', { name: 'Dongle-M user manual' })
        assert.equal(await manual.getAttribute('href'), '../dongle-m.html')
        assert.equal(await next.getAttribute('href'), new URL('setup.html', qualified.url()).href)
      } else {
        assert.equal(await instructions.locator('li a').getAttribute('href'), 'http://advatrigger.local/')
        assert.match(await instructions.innerText(), board.endsWith('8ro') ? /isolated input/ : /GPIO pin/)
        assert.match(await next.getAttribute('href'), /Contact-Trigger\/user-guide\.html$/)
      }
      assert.equal(await qualified.locator('ewt-install-dialog').count(), 0)
      assert.equal(await qualified.getByRole('button', { name: 'Reconnect for logs or recovery' }).isVisible(), false)
      if (board !== dongle) {
        await qualified.getByText('Troubleshooting', { exact: true }).click()
        await qualified.getByRole('button', { name: 'Reconnect for logs or recovery' }).waitFor()
      } else {
        assert.equal(await qualified.locator('#flash [manifest]').count(), 0)
      }
      assert.deepEqual(await qualified.evaluate(() => window.portEvents), ['picker', 'open', 'close'])
    } finally {
      await context.close()
    }
  }

  if (stockDirectory) {
    await ownStockServer(stockDirectory, async url => {
      await page.goto(url)
      await page.locator('#panel-install-path [data-panel-mode="stock"][aria-current]').waitFor()
      const frame = page.frameLocator('#flash iframe')
      await frame.locator('#ready:enabled').waitFor()
      assert.equal(await frame.locator('#install').isDisabled(), true)
      assert(await frame.locator('html').evaluate(html => html.scrollWidth <= html.clientWidth))
      const identity = await frame.locator('body').evaluate(async () => {
        const reply = await fetch('./identity', { method: 'POST', headers: { 'X-Advatek-Installer': 'stock-103' } })
        const bytes = await reply.arrayBuffer()
        const digest = await crypto.subtle.digest('SHA-256', bytes)
        const hex = [...new Uint8Array(digest)].map(byte => byte.toString(16).padStart(2, '0')).join('')
        return { status: reply.status, size: bytes.byteLength, verified: hex === reply.headers.get('X-Identity-SHA256') }
      })
      assert.deepEqual(identity, { status: 200, size: 0x4000, verified: true })
      await withinViewport(page)
    })
  }

  console.log('Four viewport widths passed. ' + (sonoffOnly ? 'Staged SONOFF download and simulated completion passed in Edge.' :
    'Panel mode: ' + (gated ? 'gated' : 'signed update') + '. Factory routing and ESP fixtures passed.'))
} finally {
  await browser.close()
}
