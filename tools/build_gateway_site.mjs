import { spawnSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, renameSync, rmSync, statSync, writeFileSync } from 'node:fs'
import { createRequire } from 'node:module'
import { basename, dirname, join, posix, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { parseArgs } from 'node:util'
import { stageRelease } from './gateway_release.mjs'
import { copyInstallerAssets } from '../targets/contact/tools/installer-assets.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
const contact = join(root, 'targets/contact')
const repository = 'https://github.com/advatekcommunitylabs/PixLite-Control-Gateway'
const templates = join(root, 'docs/site')

// As on the Contact Trigger site, published guides render the same Markdown
// readers see in GitHub. Only this manifest's guides and assets are packaged.
const pages = [
  ['docs/dongle-m.md', 'dongle-m.html', 'Dongle-M setup'],
  ['docs/getting-started.md', 'get-started.html', 'Get started'],
  ['docs/configuration-backups.md', 'configuration-backups.html', 'Configuration backups'],
  ['targets/panel/docs/guide/installation.md', 'touch-panel-install.html', 'Touch Panel installation'],
  ['targets/panel/docs/guide/hardware.md', 'touch-panel-hardware.html', 'Touch Panel hardware'],
  ['targets/panel/docs/guide/setup.md', 'touch-panel-setup.html', 'Touch Panel setup'],
  ['targets/panel/docs/guide/panel-setup.md', 'touch-panel-cues.html', 'Touch Panel cue layout'],
  ['targets/panel/docs/guide/operation.md', 'touch-panel-operation.html', 'Touch Panel operation'],
  ['targets/panel/docs/guide/display.md', 'touch-panel-display.html', 'Touch Panel display and access'],
  ['targets/panel/docs/guide/preview.md', 'touch-panel-preview.html', 'Touch Panel preview'],
  ['targets/panel/docs/guide/maintenance.md', 'touch-panel-maintenance.html', 'Touch Panel maintenance'],
  ['targets/panel/docs/guide/updates.md', 'touch-panel-updates.html', 'Touch Panel updates'],
  ['targets/panel/docs/guide/troubleshooting.md', 'touch-panel-help.html', 'Touch Panel troubleshooting'],
]

// Bench logs and developer pages stay out of customer builds.
const developerPages = [
  ['targets/sonoff/README.md', 'dongle-m-bench.html', 'Dongle-M bench guide'],
  ['docs/development.md', 'development.html', 'Development and verification'],
  ['docs/gateway-implementation.md', 'gateway-implementation.html', 'Gateway implementation checkpoint'],
  ['installer/README.md', 'installer-release.html', 'Stage and qualify installers'],
]
const routes = new Map([...pages, ...developerPages].map(([source, route]) => [source, route]))
routes.set('README.md', 'index.html')
routes.set('installer/index.html', 'install/')
routes.set('installer/setup.html', 'install/setup.html')

const assets = new Map([
  ['docs/assets/gateway-overview.png', 'assets/gateway-overview.png'],
  ['docs/assets/gateway-overview-mobile.png', 'assets/gateway-overview-mobile.png'],
  ['docs/assets/hardware-guide.png', 'assets/hardware-guide.png'],
  ...['portworld.svg', 'panel-poe-pixlites.svg', 'panel-poe-pixlites-mobile.svg', 'web-network.png', 'web-pages.png']
    .map(file => [`targets/panel/docs/assets/guide/${file}`, `assets/touch-panel/${file}`]),
])

function escape(value) {
  return value.replace(/[&<>"']/g, char => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[char])
}

function resolveGuideLink(href, source, image = false) {
  // GitHub must open the running app. A staged guide should stay on its own
  // origin so a local preview never sends a tester to production firmware.
  const published = 'https://advatekcommunitylabs.github.io/PixLite-Control-Gateway/'
  if (href.startsWith(published + 'install/')) return href.slice(published.length)
  if (href.startsWith('#') || /^https?:\/\//i.test(href)) return href
  const index = href.search(/[?#]/)
  const base = index < 0 ? href : href.slice(0, index)
  const suffix = index < 0 ? '' : href.slice(index)
  const path = posix.join(posix.dirname(source), decodeURIComponent(base))
  if (path.startsWith('../') || path.startsWith('/') || /[:\\]/.test(path)) throw new Error(`Invalid guide link ${href} in ${source}`)
  const asset = assets.get(path)
  if (asset) return asset + suffix
  if (image) throw new Error(`Add the referenced image to the site asset list: ${path}`)
  if (routes.has(path)) return routes.get(path) + suffix
  const target = join(root, path)
  if (!existsSync(target)) throw new Error(`Missing guide link ${href} in ${source}`)
  const view = statSync(target).isDirectory() ? 'tree' : 'blob'
  return `${repository}/${view}/main/${path.split('/').map(encodeURIComponent).join('/')}${suffix}`
}

function renderGuide(source, contents, Marked, Renderer) {
  const renderer = new Renderer()
  const headings = new Map()
  renderer.heading = function ({ tokens, depth }) {
    const content = this.parser.parseInline(tokens)
    const base = content.replace(/<[^>]*>/g, '').toLowerCase().replace(/&[a-z]+;/g, '').replace(/[^a-z0-9_ -]/g, '').replace(/ +/g, '-') || 'section'
    const count = headings.get(base) ?? 0
    headings.set(base, count + 1)
    const id = count ? `${base}-${count}` : base
    return `<h${depth} id="${id}">${content}</h${depth}>\n`
  }
  renderer.link = function ({ href, tokens }) {
    return `<a href="${escape(resolveGuideLink(href, source))}">${this.parser.parseInline(tokens)}</a>`
  }
  renderer.image = function ({ href, text }) {
    return `<img src="${escape(resolveGuideLink(href, source, true))}" alt="${escape(text)}" loading="lazy">`
  }
  return new Marked({ gfm: true, renderer }).parse(contents)
}

function layout(title, active, content, customer) {
  const links = [
    ['index.html', 'Overview'], ['get-started.html', 'Get started'], ['install/', 'Install firmware'],
    ['get-started.html#if-the-first-cue-does-not-run', 'Troubleshooting'],
  ]
  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>${escape(title)}</title>
  <link rel="stylesheet" href="install/workspace.css">
  <link rel="stylesheet" href="site.css">
  <script type="module" src="install/theme.mjs"></script>
  <script type="module" src="site.mjs"></script>
</head>
<body>
  <a class="skip" href="#content">Skip to the guide</a>
  <header class="site-header"><div class="wrap">
    <a class="wordmark" href="index.html" aria-label="Advatek Gateway overview">
      <img class="brand-light" src="install/advatek-logo-standard.webp" width="160" height="33" alt="Advatek">
      <img class="brand-dark" src="install/advatek-logo-white.webp" width="160" height="33" alt="Advatek">
    </a>
    <div class="project-name">PixLite Control Gateway<span>Community Labs · User guides</span></div>
    <nav class="site-nav" aria-label="Guide navigation">
      ${links.map(([href, label]) => `<a href="${href}"${active === href ? ' aria-current="page"' : ''}>${label}</a>`).join('\n      ')}
    </nav>
    <button type="button" id="setup-theme" hidden aria-label="Switch theme"><span aria-hidden="true">&#9680;</span></button>
  </div></header>
  <main class="wrap" id="content" tabindex="-1">${content}</main>
  <footer class="site-footer"><div class="wrap">
    <p>Advatek Community Labs project. ${customer ? '<a href="get-started.html">Installation and help</a>' :
      `<a href="development.html">Developer documentation</a> · <a href="${repository}">Project repository</a>`} · <a href="licences.html">Licences and credits</a></p>
  </div></footer>
</body>
</html>
`
}

function writeNotices(stage, install, customer, release) {
  // Bundle the exact texts locally. GitHub Pages and other static hosts
  // can interpret percent-encoded scoped package names differently.
  const usb = join(install, 'usb')
  const packages = JSON.parse(readFileSync(join(usb, 'licenses.json'), 'utf8'))
  const text = path => escape(readFileSync(path, 'utf8').trim())
  const section = (title, files) => `<details><summary>${escape(title)}</summary>
    ${files.map(file => `<pre style="white-space:pre-wrap;overflow-wrap:anywhere">${text(file)}</pre>`).join('')}</details>`
  const credits = [
    '<article class="guide"><h1>Licences and credits</h1>',
    section('PixLite Control Gateway · MIT', [join(install, 'gateway-license.txt')]),
    section('Advatek logos and artwork', [join(install, 'brand-notice.txt')]),
    '<p>Original Gateway graphics and PixLite illustration by Advatek Lighting, available for reuse. Advatek reserves its trademark rights.</p>',
    section('PrimeIcons 7.0.0 · PrimeTek · MIT', [join(install, 'primeicons-license.txt')]),
    '<h2>USB installer</h2><p>Advatek Community Labs exposed the bundled serial reader for local recovery backups and modified the ESP Web Tools completion button to close the dialog and continue to device setup.</p>',
    ...packages.map(({ name, version, license, files }) => {
      const id = name + '@' + version
      if (!files.length || !license) throw Error('Missing installer notice for ' + id)
      return section(id + ' · ' + license, files.map(file => join(usb, 'licenses', encodeURIComponent(id), file)))
    }),
  ]
  if (release) credits.push('<h2>Dongle-M firmware</h2>',
    '<p>Modified Tasmota by Theo Arends and contributors. The combined ESP32 firmware is GPL-3.0-only and comes without warranty. <a href="install/downloads/sonoff-source.zip">Download source, build steps and notices</a>.</p>',
    section('GNU General Public License version 3', [join(root, 'LICENSES/GPL-3.0-only.txt')]))
  credits.push('</article>')
  writeFileSync(join(stage, 'licences.html'), layout('Licences and credits', 'licences.html', credits.join('\n'), customer))
}

async function build(output, dependencies, panel, stock, releaseDir, customer) {
  const require = createRequire(join(dependencies, 'package.json'))
  const { Marked, Renderer } = require('marked')
  if (existsSync(output)) throw new Error('Choose a new output directory.')
  mkdirSync(dirname(output), { recursive: true })
  const stage = mkdtempSync(join(dirname(output), '.gateway-site-'))
  try {
    await renderSite(stage, dependencies, panel, stock, releaseDir, customer, Marked, Renderer)
    if (customer) checkCustomerSite(stage)
    renameSync(stage, output)
  } catch (error) {
    // Only remove this invocation's private staging directory, never output.
    if (dirname(stage) === dirname(output) && basename(stage).startsWith('.gateway-site-')) {
      rmSync(stage, { recursive: true, force: true })
    }
    throw error
  }
  process.stdout.write(`Staged gateway site at ${output}\n`)
}

async function renderSite(stage, dependencies, panel, stock, releaseDir, customer, Marked, Renderer) {

  // Keep the existing release verifier and installer layout. A normal site
  // build has no private panel package unless the maintainer supplies its ZIP.
  const install = join(stage, 'install')
  const args = [join(root, 'tools/stage_installer.py')]
  if (panel) args.push(panel)
  args.push(install)
  const child = spawnSync(process.env.PIXLITE_SITE_PYTHON || 'python', args, { stdio: 'inherit' })
  if (child.error) throw child.error
  if (child.status !== 0) throw new Error('Installer staging failed.')
  copyInstallerAssets(dependencies, install, { sourceRoot: contact, folder: 'usb', copySource: false })
  const installerPage = join(install, 'index.html')
  // Only the firmware-free preview gets this message. A release still
  // goes through stageRelease and the individual board checks below.
  const release = releaseDir ? await stageRelease(releaseDir, install) : null
  let availability = ''
  if (customer && !release) {
    availability = '<p><strong>Installer preview.</strong> Browser flashing is unavailable for all boards. You can check your model and read the setup guides.</p>'
  } else if (release && !release.includesPanel) {
    availability = '<p>Browser installation is available for <strong>SONOFF Dongle-M (EFR32MG24)</strong> only. Touch Panel and Waveshare browser installs are pending.</p>'
  }
  let installerHtml = readFileSync(installerPage, 'utf8').replace('<!-- gateway-guides-link -->',
    '<nav aria-label="Gateway guides"><a href="../">&larr; Gateway overview</a> · <a href="../get-started.html#installation-routes">Installation guide</a></nav>')
  if (release && !installerHtml.includes('<!-- gateway-availability -->')) throw Error('Missing firmware source link slot.')
  const sourceLink = release ? '<p data-firmware-source><a href="downloads/sonoff-source.zip">Dongle-M firmware source and licences (ZIP)</a> · Includes modified Tasmota (GPLv3).</p>' : ''
  installerHtml = installerHtml.replace('<!-- gateway-availability -->', availability)
    .replace('<!-- gateway-downloads -->', sourceLink)
  installerHtml = installerHtml.replace('id="flash-controls"', 'id="flash-controls" data-dongle-manual="../dongle-m.html"')
  installerHtml = installerHtml.replace('<!-- gateway-panel-guide -->',
    '<p><a href="../touch-panel-install.html">Panel setup and recovery guide</a></p>')
  // Leave the board visible without offering a write path on SONOFF-only sites.
  if (customer && !release?.includesPanel) {
    installerHtml = installerHtml.replace(/<!-- panel-action-start -->[\s\S]*?<!-- panel-action-end -->/,
      '<a class="board-action" aria-label="View details for Portworld YC-SM43P" href="?board=portworld-yc-sm43p-395hsd#flash">View details</a>')
    if (installerHtml.includes('href="?board=portworld-yc-sm43p-395hsd#flash">Open USB installer')) {
      throw Error('Unexpected Touch Panel install action on a gated site')
    }
  }
  if (release) {
    if (!installerHtml.includes('data-panel-update="" data-panel-stock=""') || !installerHtml.includes('<!-- gateway-stock-download -->')) {
      throw Error('Missing panel package slots.')
    }
    if (release.includesPanel) {
      installerHtml = installerHtml.replace('data-panel-update=""', 'data-panel-update="touch-panel/usb/index.html"')
    }
    installerHtml = installerHtml.replace('USB setup only', 'USB installation and setup')
      .replace('USB installer</span>', 'USB installer ' + release.version + '</span>')
  }
  // The generic preview and local panel kits never imply SONOFF approval.
  if (release) {
    installerHtml = installerHtml.replace(
      '<a class="board-action" href="?board=sonoff-dongle-m-mg24#flash">View options</a>',
      '<a class="board-action primary" href="?board=sonoff-dongle-m-mg24#flash">Open USB installer</a>')
    if (!installerHtml.includes('sonoff-dongle-m-mg24#flash">Open USB installer')) throw Error('Missing SONOFF card')
  }
  if (stock) {
    const downloads = join(install, 'downloads')
    mkdirSync(downloads)
    writeFileSync(join(downloads, 'touch-panel-stock-usb-windows.zip'), stock)
    installerHtml = installerHtml.replace(
      '<!-- gateway-stock-download -->',
      '<a data-download="stock" href="downloads/touch-panel-stock-usb-windows.zip">Download Windows stock kit</a>',
    )
  }
  const creditsLink = '<p class="links"><a href="../licences.html">Licences and credits</a></p>'
  writeFileSync(installerPage, installerHtml.replace('</main>', creditsLink + '</main>'))
  const setupPage = join(install, 'setup.html')
  writeFileSync(setupPage, readFileSync(setupPage, 'utf8').replace('</main>', creditsLink + '</main>').replace('<!-- gateway-dongle-guide -->',
    customer ? '<p><a href="../dongle-m.html">Dongle-M setup guide</a></p>' :
      '<p><a href="../dongle-m-bench.html#bench-commissioning">Dongle-M bench guide and terminal setup</a></p>'))

  writeNotices(stage, install, customer, release)
  for (const [source, dest] of assets) {
    const path = join(stage, dest)
    mkdirSync(dirname(path), { recursive: true })
    copyFileSync(join(root, source), path)
  }
  for (const file of ['site.css', 'site.mjs']) copyFileSync(join(templates, file), join(stage, file))
  let home = readFileSync(join(templates, 'home.html'), 'utf8').replace('<!-- gateway-availability -->', availability)
  if (release && !release.includesPanel) {
    home = home.replace('href="#hardware">Choose your hardware', 'href="install/">Open the USB installer')
      .replace('href="get-started.html#try-one-input">Set up your first cue', 'href="install/setup.html">Set up an installed Dongle-M')
      .replace('href="install/#sonoff-dongle-m-mg24">Dongle-M install and setup', 'href="install/?board=sonoff-dongle-m-mg24#flash">Install via USB')
      .replace('<!-- gateway-install-help -->', '<p>Use desktop Chrome or Edge and a USB data cable. The browser loads the firmware and saves a private recovery copy to your computer. Allow 10 to 15 minutes for the backup and a few more for installation.</p>')
  }
  writeFileSync(join(stage, 'index.html'), layout('PixLite Control Gateway', 'index.html', home, customer))
  mkdirSync(join(stage, 'markdown'))
  for (const [source, route, label] of customer ? pages : [...pages, ...developerPages]) {
    const contents = readFileSync(join(root, source), 'utf8')
    const download = `markdown/${route.replace(/\.html$/, '.md')}`
    const actions = `<div class="guide-actions actions">
      <button type="button" class="button" data-print hidden>Print / Save PDF</button>
      <a href="${download}" download>Download Markdown</a>
    </div>`
    const body = `<article class="guide">${actions}${renderGuide(source, contents, Marked, Renderer)}</article>`
    writeFileSync(join(stage, route), layout(`${label} | PixLite Control Gateway`, route, body, customer))
    writeFileSync(join(stage, download), contents)
  }
  writeFileSync(join(stage, '.nojekyll'), '')
}

function checkCustomerSite(stage) {
  for (const path of readdirSync(stage, { recursive: true })) {
    if (!/\.(?:html|md)$/i.test(path)) continue
    const text = readFileSync(join(stage, path), 'utf8')
    if (/\blocalhost\b|127\.0\.0\.1|serve-offline\.py|START-USB\.cmd|Windows kit|bench guide/i.test(text)) {
      throw Error('Local installer instructions in customer content: ' + path)
    }
    if (/PixLite-Mk3-Touch-Panel|advatek\.atlassian\.net|sharepoint\.com|github\.com\/advatekcommunitylabs\/PixLite-Control-Gateway/i.test(text)) {
      throw Error('Private reference in customer content: ' + path)
    }
  }
}

try {
  const { positionals, values } = parseArgs({ allowPositionals: true, options: {
    customer: { type: 'boolean' }, 'release-dir': { type: 'string' }, 'contact-deps': { type: 'string' }, 'panel-zip': { type: 'string' },
    'stock-zip': { type: 'string' }, 'stock-sha256': { type: 'string' },
  } })
  if (positionals.length !== 1) {
    throw new Error('Usage: node tools/build_gateway_site.mjs <output> [--customer | --release-dir <approved assets>] [--contact-deps <checkout>] [--panel-zip <signed ZIP>] [--stock-zip <kit ZIP> --stock-sha256 <SHA-256>]')
  }
  if (values['release-dir'] !== undefined && !values['release-dir'].trim()) throw Error('Missing release directory.')
  const customer = values.customer || Boolean(values['release-dir'])
  if (customer && (values['panel-zip'] || values['stock-zip'] || values['stock-sha256'])) {
    throw Error('Private preview packages cannot be mixed with a Gateway release.')
  }
  let stock
  if (values['stock-zip'] || values['stock-sha256']) {
    if (!values['stock-zip'] || !/^[a-f0-9]{64}$/i.test(values['stock-sha256'] ?? '')) {
      throw new Error('Supply the stock ZIP and its reviewed SHA-256 together.')
    }
    stock = readFileSync(values['stock-zip'])
    if (createHash('sha256').update(stock).digest('hex') !== values['stock-sha256'].toLowerCase()) {
      throw new Error('The stock kit does not match its reviewed SHA-256.')
    }
  }
  await build(resolve(positionals[0]), values['contact-deps'] ? resolve(values['contact-deps']) : contact,
    values['panel-zip'] ? resolve(values['panel-zip']) : undefined, stock, values['release-dir'] ? resolve(values['release-dir']) : undefined, customer)
} catch (error) {
  process.stderr.write(`Could not stage the gateway site. ${error.message}\n`)
  process.exitCode = 1
}
