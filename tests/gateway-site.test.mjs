import assert from 'node:assert/strict'
import { execFile, execFileSync } from 'node:child_process'
import { createServer } from 'node:http'
import { promisify } from 'node:util'
import { cp, mkdir, mkdtemp, readFile, readdir, rm, writeFile } from 'node:fs/promises'
import { createHash } from 'node:crypto'
import { fixtureRelease } from '../installer/tests/fixture-release.mjs'
import { gatewayRelease } from '../core/board-sources.mjs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { test } from 'node:test'
import { fileURLToPath } from 'node:url'

const builder = fileURLToPath(new URL('../tools/build_gateway_site.mjs', import.meta.url))
const build = (...args) => execFileSync(process.execPath, [builder, ...args], { stdio: 'pipe' })

test('SONOFF-only site stages one verified image and leaves every other board pending', async t => {
  // Exercise the actual CLI with synthetic pins in a disposable copy. Never
  // edit the working release manifest or open a hardware serial port.
  const temp = await mkdtemp(join(tmpdir(), 'gateway-sonoff-'))
  t.after(() => rm(temp, { recursive: true, force: true }))
  const root = fileURLToPath(new URL('../', import.meta.url))
  const copy = join(temp, 'source')
  for (const path of ['LICENSE', 'LICENSES', 'tools/build_gateway_site.mjs', 'tools/gateway_release.mjs', 'tools/stage_installer.py',
    'tools/check_sonoff_source.py', 'core', 'docs', 'installer', 'targets/contact/docs-site/installer', 'targets/contact/tools/installer-assets.mjs',
    'targets/panel/docs/guide', 'targets/panel/docs/assets', 'targets/panel/mock/assets']) {
    await cp(join(root, path), join(copy, path), { recursive: true })
  }
  const id = 'sonoff-dongle-m-mg24'
  const inputs = join(temp, 'packages')
  const folder = join(inputs, id)
  const site = join(temp, 'site')
  const { metadata, bytes } = fixtureRelease(id)
  metadata.version = (await gatewayRelease()).packageVersion
  await mkdir(folder, { recursive: true })
  await writeFile(join(folder, metadata.parts[0].path), bytes)
  await writeFile(join(folder, 'private-backup.bin'), 'never include')
  const archive = join(inputs, 'sonoff-source.zip')
  const fixture = revision => execFileSync(process.env.PIXLITE_SITE_PYTHON || 'python', ['-c', `
from io import BytesIO
import sys, zipfile
stream = BytesIO()
with zipfile.ZipFile(stream, "w") as z:
    z.writestr("BUILD.txt", "Gateway " + sys.argv[1] + "\\nFactory SHA-256 " + sys.argv[2])
    for name in ["Gateway/LICENSE", "Gateway/tools/prepare_sonoff.py", "Gateway/installer/brand-notice.txt",
                 "FIRMWARE-NOTICES.txt", "LICENSES/Apache-2.0.txt", "LICENSES/LGPL-2.1.txt",
                 "SDK-NOTICES.txt", "LICENSES/picolibc.txt",
                 "Tasmota/tools/unishox/compress-html-uncompressed.py", "Tasmota/tools/unishox/unishox.py",
                 "Tasmota/lib/libesp32_lvgl/lvgl/include/lvgl/debugging/test/lv_test.h",
                 "cJSON/LICENSE", "Tasmota/LICENSE.txt", "Tasmota/tasmota/pixlite_workspace.h",
                 "Tasmota/tasmota/user_config_override.h"]:
        z.writestr(name, "fixture")
    for ext in ["cpp", "h"]:
        z.writestr("Tasmota/lib/lib_ssl/tls_mini/src/WiFiClientSecureLightBearSSL." + ext,
                   "/* Modified by Advatek Community Labs on 2026-12-15 */")
sys.stdout.buffer.write(stream.getvalue())
`, revision, metadata.parts[0].sha256])
  let source = fixture('wrong revision')
  const stage = async () => {
    const sourceSha256 = createHash('sha256').update(source).digest('hex')
    const catalog = JSON.stringify(metadata)
    const catalogSha256 = createHash('sha256').update(catalog).digest('hex')
    await writeFile(join(folder, 'release.json'), catalog)
    await writeFile(join(copy, 'installer/release.json'), JSON.stringify({
      schemaVersion: 1, scope: 'sonoff-only', packageVersion: metadata.version,
      sourceRevision: metadata.sourceRevision, boards: { [id]: { catalogSha256, sourceSha256 } },
    }))
    execFileSync(process.execPath, [join(copy, 'tools/build_gateway_site.mjs'), site,
      '--contact-deps', join(root, 'targets/contact'), '--release-dir', inputs], { stdio: 'pipe' })
  }
  metadata.qualification.restoreVerified = false
  await assert.rejects(stage(), /incomplete or incompatible/)
  await assert.rejects(readdir(site), { code: 'ENOENT' })
  metadata.qualification.restoreVerified = true
  await assert.rejects(stage(), /sonoff-source\.zip/)
  await writeFile(archive, 'unreviewed')
  await assert.rejects(stage(), /reviewed SHA-256/)
  await writeFile(archive, source)
  await assert.rejects(stage(), /Firmware source does not match/)
  await assert.rejects(readdir(site), { code: 'ENOENT' })
  source = fixture(metadata.sourceRevision)
  await writeFile(archive, source)
  await stage()
  assert.deepEqual(await readFile(join(site, 'install/downloads/sonoff-source.zip')), source)
  const paths = (await readdir(site, { recursive: true })).map(name => name.replaceAll('\\', '/'))
  assert.deepEqual(paths.filter(name => name.endsWith('.bin')), ['install/usb/releases/' + id + '/firmware-factory.bin'])
  assert.ok(!paths.some(name => name.startsWith('install/touch-panel/')))
  const catalog = JSON.parse(await readFile(join(site, 'install/usb/catalog.json')))
  assert.equal(catalog.boards.length, 3)
  for (const board of catalog.boards) assert.equal(board.status, board.id === id ? 'qualified' : 'pending')
  const page = await readFile(join(site, 'install/index.html'), 'utf8')
  assert.match(page, /data-panel-update="" data-panel-stock=""/)
  assert.match(page, /USB installation and setup/)
  assert.equal(page.match(/USB installer pending/g)?.length, 3)
  assert.equal(page.match(/>Open USB installer</g)?.length, 1)
  assert.match(page, /sonoff-dongle-m-mg24#flash">Open USB installer/)
  assert.match(page, /href="downloads\/sonoff-source\.zip"/)
  const home = await readFile(join(site, 'index.html'), 'utf8')
  const installLink = 'href="install/?board=sonoff-dongle-m-mg24#flash"'
  assert.ok(home.includes(installLink))
  assert.ok(home.includes('href="install/">Open the USB installer'))
  assert.equal(page.match(/<svg class="board-art"/g)?.length, 4)
  assert.equal(page.match(/>View details<\/a>/g)?.length, 3)
  assert.equal(home.match(/rel="external"/g)?.length, 4)
  for (const guide of ['get-started.html', 'dongle-m.html']) {
    const body = await readFile(join(site, guide), 'utf8')
    assert.ok(body.includes(installLink), guide)
    assert.ok(body.includes('href="install/setup.html"'), guide)
    assert.doesNotMatch(body, /\.\.\/installer\/|esptool --chip/)
  }
  for (const module of ['backup-driver', 'backup-steps', 'flash-checksum', 'sonoff-backup']) {
    assert.ok(paths.includes('install/usb/' + module + '.mjs'), module)
  }
  const notices = await readFile(join(site, 'licences.html'), 'utf8')
  assert.match(notices, /GNU GENERAL PUBLIC LICENSE/)
  assert.match(notices, /Advatek authorised copying, modification/)
  assert.doesNotMatch(notices, /private prototype/)
  assert.match(notices, /href="install\/downloads\/sonoff-source\.zip"/)
  assert.ok(!paths.some(name => name.includes('sunworld-panel-')))
  assert.ok(paths.includes('assets/touch-panel/portworld.svg'))
  assert.match(await readFile(join(site, 'touch-panel-hardware.html'), 'utf8'), /assets\/touch-panel\/portworld\.svg/)
  assert.match(await readFile(join(site, 'markdown/touch-panel-hardware.md'), 'utf8'), /portworld\.svg/)
  for (const guide of ['index.html', 'dongle-m.html', 'get-started.html']) {
    const html = await readFile(join(site, guide), 'utf8')
    assert.match(html, /href="install\/workspace.css"/)
    assert.match(html, /src="install\/theme.mjs"/)
    for (const logo of ['standard', 'white']) assert.ok(html.includes('install/advatek-logo-' + logo + '.webp'))
  }
  for (const html of [page, await readFile(join(site, 'index.html'), 'utf8')]) {
    assert.match(html, /Touch Panel and Waveshare browser installs are pending/)
    assert.doesNotMatch(html, /Browser flashing is unavailable for all boards/)
  }
  // Opt in on a machine with Edge. Serve only files from the generated
  // site under a project subpath, never the input folder or the checkout.
  if (process.env.GATEWAY_TEST_SONOFF_EDGE === '1') {
    const files = new Set(paths)
    const server = createServer(async (req, res) => {
      const url = new URL(req.url, 'http://127.0.0.1')
      const file = url.pathname.slice('/gateway/'.length) + (url.pathname.endsWith('/') ? 'index.html' : '')
      if (!url.pathname.startsWith('/gateway/') || !files.has(file)) return res.writeHead(404).end()
      const mime = { js: 'text/javascript', mjs: 'text/javascript', css: 'text/css', html: 'text/html',
        json: 'application/json', webp: 'image/webp', svg: 'image/svg+xml' }
      try {
        const data = await readFile(join(site, file))
        res.writeHead(200, { 'Content-Type': mime[file.split('.').pop()] || 'application/octet-stream' }).end(data)
      } catch { res.writeHead(404).end() }
    })
    await new Promise((resolve, reject) => server.once('error', reject).listen(0, '127.0.0.1', resolve))
    try {
      const preview = 'http://127.0.0.1:' + server.address().port + '/gateway/install/'
      const { stdout } = await promisify(execFile)(process.execPath, [
        join(root, 'installer/tests/shared-flash-browser.mjs'), preview, '--sonoff-only',
      ], { timeout: 90000 })
      t.diagnostic(stdout.trim())
    } finally { server.close() }
  }
})

test('customer preview needs no private package, source repository or developer page', async t => {
  const folder = await mkdtemp(join(tmpdir(), 'gateway-site-'))
  t.after(() => rm(folder, { recursive: true, force: true }))
  const site = join(folder, 'preview')
  build(site, '--customer')
  const paths = (await readdir(site, { recursive: true })).map(path => path.replaceAll('\\', '/'))
  assert.ok(paths.includes('install/workspace.css') && paths.includes('install/setup.html'))
  assert.ok(paths.includes('touch-panel-install.html') && paths.includes('dongle-m.html'))
  assert.ok(!paths.some(path => /(?:development|installer-release|dongle-m-(?:network-)?bench)\.(?:html|md)$|\.(?:bin|zip|py)$/i.test(path)))
  const index = await readFile(join(site, 'install/index.html'), 'utf8')
  for (const page of [index, await readFile(join(site, 'index.html'), 'utf8')]) {
    assert.match(page, /Browser flashing is unavailable for all boards/)
  }
  for (const path of paths.filter(name => /\.(html|md)$/.test(name))) {
    const content = await readFile(join(site, path), 'utf8')
    assert.doesNotMatch(content, /Release 84|bench release|START-USB\.cmd|serve-offline\.py|Windows kit|localhost/i, path)
  }
  assert.ok(index.includes('data-dongle-manual="../dongle-m.html"'))
  assert.ok(!paths.some(name => name.includes('sunworld-panel-')))
  assert.ok(paths.includes('assets/touch-panel/portworld.svg'))
  assert.match(await readFile(join(site, 'touch-panel-hardware.html'), 'utf8'), /assets\/touch-panel\/portworld\.svg/)
  assert.match(await readFile(join(site, 'markdown/touch-panel-hardware.md'), 'utf8'), /portworld\.svg/)
  assert.deepEqual(await readFile(join(site, 'install/gateway-license.txt')), await readFile(new URL('../LICENSE', import.meta.url)))
  const notices = await readFile(join(site, 'licences.html'), 'utf8')
  for (const label of ['Advatek Lighting', 'PrimeTek', 'Jean-loup Gailly and Mark Adler', 'Apache License',
    'Copyright (c) 2017 Google LLC', 'Copyright (C) 2014-2017 by Vitaly Puzrin']) assert.ok(notices.includes(label), label)
  assert.doesNotMatch(notices, /sonoff-source\.zip/)
  for (const { name, version } of JSON.parse(await readFile(join(site, 'install/usb/licenses.json')))) {
    assert.ok(notices.includes(name + '@' + version))
  }
  for (const path of ['index.html', 'install/index.html', 'install/setup.html']) {
    assert.match(await readFile(join(site, path), 'utf8'), /href="(?:\.\.\/)?licences\.html"/)
  }
  const dialog = paths.find(name => /\/install-dialog-[\w-]+\.js$/.test(name))
  assert.match(await readFile(join(site, dialog), 'utf8'), /^\/\*! ESP Web Tools .*Advatek Community Labs modified/)
  assert.match(index, /data-panel-update="" data-panel-stock=""/)
  const catalog = JSON.parse(await readFile(join(site, 'install/usb/catalog.json')))
  assert.ok(catalog.boards.every(board => board.status === 'pending'))
  // Resolve relative references from a subfolder like a GitHub project site.
  const root = 'https://example.invalid/gateway/'
  for (const name of paths.filter(path => path.endsWith('.html'))) {
    const html = await readFile(join(site, name), 'utf8')
    for (const [, href] of html.matchAll(/(?:src|href)="([^"]+)"/g)) {
      const url = new URL(href, root + name)
      if (url.origin !== new URL(root).origin) continue
      assert.ok(url.href.startsWith(root), name + ': ' + href)
      const path = decodeURIComponent(url.pathname.slice(new URL(root).pathname.length))
      const file = path.endsWith('/') || !path ? path + 'index.html' : path
      assert.ok(paths.includes(file), name + ': ' + href)
      if (url.hash) {
        const target = await readFile(join(site, file), 'utf8')
        assert.ok(target.includes('id="' + url.hash.slice(1) + '"'), name + ': ' + href)
      }
    }
  }
  assert.throws(() => build(join(folder, 'mixed'), '--customer', '--panel-zip', 'private.zip'), /cannot be mixed/)
  assert.throws(() => build(join(folder, 'bad'), '--release-dir', folder))
  assert.deepEqual(await readdir(folder), ['preview'])
})
