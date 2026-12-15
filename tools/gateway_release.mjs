// Local packaging only. The reviewed pins live in Git. Firmware, signing
// keys and bench records stay outside it. Never import programs from a kit.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { mkdir, readFile, stat, unlink, writeFile } from 'node:fs/promises'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { boardSources, gatewayRelease } from '../core/board-sources.mjs'
import { checkedParts, dongleM, release } from '../targets/contact/docs-site/installer/policy.mjs'

const panel = 'portworld-yc-sm43p-395hsd'
const panelRoot = fileURLToPath(new URL('../targets/panel/', import.meta.url))
const sha = bytes => createHash('sha256').update(bytes).digest('hex')
const pin = value => typeof value === 'string' && /^[0-9a-f]{64}$/.test(value)
const json = async path => JSON.parse(await readFile(path, 'utf8'))

export async function checkPlan(plan) {
  const { packageVersion } = await gatewayRelease()
  // An omitted scope still means the original two-board release. A missing
  // panel pin must never silently turn that release into a Dongle-M build.
  const onlyDongle = plan?.scope === 'sonoff-only'
  if (plan?.schemaVersion !== 1 || plan.packageVersion !== packageVersion ||
      typeof plan.sourceRevision !== 'string' || !/^[0-9a-f]{40}$/.test(plan.sourceRevision) ||
      (!onlyDongle && plan.scope !== undefined) || !pin(plan.boards?.[dongleM]?.catalogSha256) ||
      !pin(plan.boards[dongleM].sourceSha256) ||
      Object.keys(plan.boards).length !== (onlyDongle ? 1 : 2) ||
      (!onlyDongle && !pin(plan.boards[panel]?.catalogSha256))) {
    throw Error('Check the release scope, source revision, firmware source and board catalogue pins for ' + packageVersion + '.')
  }
  if (!onlyDongle && ('stockKitSha256' in plan.boards[panel] || !pin(plan.boards[panel].factorySha256))) {
    throw Error('Pin the browser factory receipt. The Windows kit is for private bench use only.')
  }
  if ((!onlyDongle && boardSources(panel, 'panel').board.installer !== 'panel-usb') ||
      boardSources(dongleM, 'sonoff').board.installer !== 'esp-web-tools') {
    throw Error('Gateway installer profiles have changed.')
  }
}

async function pinned(path, hash, limit) {
  if ((await stat(path)).size > limit) throw Error('Package exceeds the size limit.')
  const bytes = await readFile(path)
  if (sha(bytes) !== hash) throw Error('Package differs from its reviewed SHA-256.')
  return bytes
}

// Reuse the browser's exact qualification, flash layout and byte checks.
// A directory can contain backups. Copy only verified parts named by policy.
export async function readDongle(directory, plan) {
  const catalog = await pinned(join(directory, 'release.json'), plan.boards[dongleM].catalogSha256, 8192)
  const metadata = release(JSON.parse(catalog), dongleM)
  if (metadata.version !== plan.packageVersion || metadata.sourceRevision !== plan.sourceRevision) {
    throw Error('Dongle-M version or source revision differs from the Gateway release.')
  }
  const [factory] = metadata.parts
  const bytes = await pinned(join(directory, factory.path), factory.sha256, factory.bytes)
  await checkedParts(metadata, 'https://offline.invalid/', async () => new Response(bytes))
  return { catalog, name: factory.path, bytes }
}

// Signed updates prove nothing about a new panel. Check the independently
// reviewed receipt and every static part before exposing either board.
export async function readFactory(directory, plan) {
  const policy = plan.boards[panel]
  const receipt = JSON.parse(await pinned(join(directory, 'factory.json'), policy.factorySha256, 4096))
  if (receipt?.board !== panel || receipt.version !== plan.packageVersion ||
      receipt.sourceRevision !== plan.sourceRevision || receipt.catalogSha256 !== policy.catalogSha256 ||
      ['browserUsb', 'stockBackup', 'stockRestore', 'unitIdentity', 'normalBoot', 'fallbackBoot']
        .some(key => receipt.qualification?.[key] !== true)) {
    throw Error('Factory evidence does not qualify this exact panel release.')
  }
  const parts = {}
  for (const [name, limit] of [['bootloader.bin', 0x8000], ['partitions.bin', 0x1000], ['app.bin', 0x500000]]) {
    const hash = receipt.parts?.[name]
    if (!pin(hash)) throw Error('Missing factory pin for ' + name)
    const bytes = await pinned(join(directory, name), hash, limit)
    if (!bytes.length) throw Error('Empty factory part ' + name)
    if (name === 'app.bin' && bytes.includes('panel-wifi-bench')) {
      throw Error('Private Touch Panel Wi-Fi test firmware cannot be released.')
    }
    parts[name] = bytes
  }
  return parts
}

async function stagePanel(directory, install, plan) {
  const gate = await json(join(panelRoot, 'docs-site/installer.json'))
  if (gate.installEnabled !== true) throw Error('Touch Panel browser USB gate is closed.')
  execFileSync(process.execPath, ['tools/check-release-gates.mts'], { cwd: panelRoot, stdio: 'inherit' })

  const policy = plan.boards[panel]
  const source = join(directory, panel)
  const catalog = join(source, 'release.json')
  const expected = JSON.parse(await pinned(catalog, policy.catalogSha256, 8192))
  const parts = await readFactory(source, plan)
  // A checked-in, reviewed browser provisioner must be in the build. The
  // bench endpoint POST /identity and a static kit cannot issue unit keys.
  if (gate.browserFactoryEnabled !== true) throw Error('Browser factory provisioning is not qualified.')

  // Build the updater from this checkout. The panel verifier checks the
  // signature, descriptor, slot limit and eligible starting releases.
  const { buildUpdateKit } = await import('../targets/panel/tools/build-usb-installer.mts')
  const output = join(install, 'touch-panel')
  await buildUpdateKit(output, { catalog, app: join(source, 'app.bin') })
  await unlink(join(output, 'serve-offline.py'))
  if (JSON.stringify(await json(join(output, 'usb/release.json'))) !== JSON.stringify(expected)) {
    throw Error('Panel catalogue changed during packaging.')
  }
  if (sha(await readFile(join(source, 'app.bin'))) !== sha(parts['app.bin'])) {
    throw Error('Panel app changed during packaging.')
  }
  // Require a real standalone route built from this checkout. Never accept
  // an entry point from the private input folder or alias the updater.
  if (!(await stat(join(install, 'touch-panel', 'factory', 'index.html')).catch(() => null))?.isFile())
    throw Error('This checkout has no browser factory installer.')
}

export async function stageRelease(directory, install) {
  const plan = await json(new URL('../installer/release.json', import.meta.url))
  await checkPlan(plan)
  const dongle = await readDongle(join(directory, dongleM), plan)
  // Both release scopes distribute the modified Tasmota image. Never copy a
  // build tree or backup folder. Publish only the reviewed source archive.
  const source = await pinned(join(directory, 'sonoff-source.zip'), plan.boards[dongleM].sourceSha256, 90 * 1024 * 1024)
  const includesPanel = plan.scope !== 'sonoff-only'
  if (includesPanel) await stagePanel(directory, install, plan)
  const usb = join(install, 'usb')
  const indexPath = join(usb, 'catalog.json')
  const index = await json(indexPath)
  const matches = index.boards.filter(board => board.id === dongleM)
  if (matches.length !== 1 || index.boards.some(board => board.status !== 'pending')) {
    throw Error('Expected a clean installer catalogue with all hardware pending.')
  }
  const target = join(usb, 'releases', dongleM)
  await mkdir(target, { recursive: true })
  await mkdir(join(install, 'downloads'), { recursive: true })
  const archive = join(install, 'downloads', 'sonoff-source.zip')
  await writeFile(archive, source, { flag: 'wx' })
  // Check the staged copy before enabling the route. The site builder
  // discards the entire staging directory on any validation failure.
  execFileSync(process.env.PIXLITE_SITE_PYTHON || 'python', [
    fileURLToPath(new URL('./check_sonoff_source.py', import.meta.url)), archive, plan.sourceRevision, sha(dongle.bytes),
  ])
  await writeFile(join(target, 'release.json'), dongle.catalog, { flag: 'wx' })
  await writeFile(join(target, dongle.name), dongle.bytes, { flag: 'wx' })
  Object.assign(matches[0], { status: 'qualified', message: 'Back up settings before installing ' + plan.packageVersion + '.' })
  await writeFile(indexPath, JSON.stringify(index) + '\n')
  return { version: plan.packageVersion, includesPanel }
}
