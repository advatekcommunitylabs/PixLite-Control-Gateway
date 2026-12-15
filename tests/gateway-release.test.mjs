import assert from 'node:assert/strict'
import { createHash } from 'node:crypto'
import { mkdtemp, readFile, rm, writeFile } from 'node:fs/promises'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { test } from 'node:test'
import { gatewayRelease } from '../core/board-sources.mjs'
import { fixtureRelease } from '../installer/tests/fixture-release.mjs'
import { checkPlan, readDongle, readFactory } from '../tools/gateway_release.mjs'

const panel = 'portworld-yc-sm43p-395hsd'
const dongle = 'sonoff-dongle-m-mg24'
const { packageVersion } = await gatewayRelease()
const sha = value => createHash('sha256').update(value).digest('hex')
const plan = {
  schemaVersion: 1, packageVersion, sourceRevision: 'a'.repeat(40),
  boards: { [panel]: { catalogSha256: '1'.repeat(64), factorySha256: '3'.repeat(64) },
    [dongle]: { catalogSha256: '2'.repeat(64), sourceSha256: '4'.repeat(64) } },
}

test('default release requires two exact boards, both pins and the shared version', async () => {
  await checkPlan(plan)
  await assert.rejects(checkPlan({ ...plan, packageVersion: 'unrelated' }))
  await assert.rejects(checkPlan({ ...plan, boards: { [panel]: plan.boards[panel] } }))
  await assert.rejects(checkPlan({ ...plan, boards: { ...plan.boards, other: {} } }))
  await assert.rejects(checkPlan({ ...plan, boards: { ...plan.boards, [dongle]: { catalogSha256: null } } }))
  const checkedIn = JSON.parse(await readFile(new URL('../installer/release.json', import.meta.url)))
  assert.deepEqual(Object.keys(checkedIn.boards), checkedIn.scope === 'sonoff-only' ? [dongle] : [panel, dongle])
  if (checkedIn.packageVersion === null) await assert.rejects(checkPlan(checkedIn))
  else await checkPlan(checkedIn)
})

test('SONOFF-only scope must be explicit and cannot include another board', async () => {
  const single = { ...plan, scope: 'sonoff-only', boards: { [dongle]: plan.boards[dongle] } }
  await checkPlan(single)
  for (const policy of [plan, single]) {
    await assert.rejects(checkPlan({ ...policy, boards: { ...policy.boards, [dongle]: { catalogSha256: '2'.repeat(64) } } }))
  }
  for (const scope of [undefined, null, '', 'sonoff', 'all']) await assert.rejects(checkPlan({ ...single, scope }))
  await assert.rejects(checkPlan({ ...plan, scope: single.scope }))
  await assert.rejects(checkPlan({ ...single, sourceRevision: null }))
  await assert.rejects(checkPlan({ ...single, boards: { [dongle]: { catalogSha256: null } } }))
  await assert.rejects(checkPlan({ ...single, boards: { [panel]: plan.boards[panel] } }))
})

test('Dongle-M staging reuses browser gates and refuses stale evidence, NVS data or altered files', async t => {
  const folder = await mkdtemp(join(tmpdir(), 'gateway-package-'))
  t.after(() => rm(folder, { recursive: true, force: true }))
  const { metadata, bytes } = fixtureRelease(dongle)
  metadata.version = packageVersion
  const path = join(folder, metadata.parts[0].path)
  await writeFile(path, bytes)
  const save = async () => {
    const data = JSON.stringify(metadata)
    await writeFile(join(folder, 'release.json'), data)
    return { ...plan, boards: { ...plan.boards, [dongle]: { catalogSha256: sha(data) } } }
  }
  const approved = await save()
  assert.deepEqual((await readDongle(folder, approved)).bytes, bytes)
  await assert.rejects(readDongle(folder, { ...approved, sourceRevision: 'b'.repeat(40) }), /revision/)
  metadata.qualification.restoreVerified = false
  await assert.rejects(readDongle(folder, await save()), /incompatible/)
  await assert.rejects(readDongle(folder, approved), /SHA-256/)
  metadata.qualification.restoreVerified = true
  bytes[0x9000] = 0
  await writeFile(path, bytes)
  await assert.rejects(readDongle(folder, await save()), /SHA-256/)
  metadata.parts[0].sha256 = metadata.qualification.factorySha256 = sha(bytes)
  await assert.rejects(readDongle(folder, await save()), /incompatible/)
})

test('a signed update or a Windows kit cannot qualify a new panel', async t => {
  for (const extra of [{}, {stockKitSha256:'3'.repeat(64)}]) {
    const policy = {catalogSha256:plan.boards[panel].catalogSha256, ...extra}
    await assert.rejects(checkPlan({...plan,boards:{...plan.boards,[panel]:policy}}), /browser factory/)
  }
  const root = await mkdtemp(join(tmpdir(), 'gateway-factory-'))
  t.after(() => rm(root, {recursive:true, force:true}))
  const parts = {}
  const receipt = {board:panel, version:packageVersion, sourceRevision:plan.sourceRevision,
    catalogSha256:plan.boards[panel].catalogSha256, parts,
    qualification:{browserUsb:true,stockBackup:true,stockRestore:true,unitIdentity:true,normalBoot:true,fallbackBoot:true}}
  async function review() {
    const raw = JSON.stringify(receipt)
    await writeFile(join(root,'factory.json'), raw)
    return {...plan,boards:{...plan.boards,[panel]:{...plan.boards[panel],factorySha256:sha(raw)}}}
  }
  for (const name of ['app.bin','partitions.bin','bootloader.bin']) {
    await writeFile(join(root,name),name)
    parts[name] = sha(name)
  }
  const approved = await review()
  assert.equal((await readFactory(root,approved))['app.bin'].toString(),'app.bin')
  await writeFile(join(root,'app.bin'),'panel-wifi-bench')
  parts['app.bin'] = sha('panel-wifi-bench')
  await assert.rejects(readFactory(root,await review()), /Private Touch Panel/)
  await writeFile(join(root,'app.bin'),'app.bin')
  parts['app.bin'] = sha('app.bin')
  for (const key of Object.keys(receipt.qualification)) {
    receipt.qualification[key] = false
    await assert.rejects(readFactory(root, await review()), /evidence/)
    receipt.qualification[key] = true
  }
  for (const key of ['board','sourceRevision','version','catalogSha256']) {
    const prior = receipt[key]
    receipt[key] = 'wrong'
    await assert.rejects(readFactory(root, await review()), /evidence/)
    receipt[key] = prior
  }
  await review()
  await writeFile(join(root,'app.bin'),'changed')
  await assert.rejects(readFactory(root,approved), /SHA-256/)
  await rm(join(root,'bootloader.bin'))
  await assert.rejects(readFactory(root,approved), /ENOENT/)
})
