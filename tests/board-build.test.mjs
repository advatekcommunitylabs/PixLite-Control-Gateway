import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { gunzipSync } from 'node:zlib';
import { execFileSync } from 'node:child_process';
import { copyFile, mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { test } from 'node:test';
import { boardSources, gatewayRelease } from '../core/board-sources.mjs';

const source = path => new URL(`../${path}`, import.meta.url);
const read = path => readFile(source(path), 'utf8');
const readJSON = async path => JSON.parse(await read(path));
const panelId = 'portworld-yc-sm43p-395hsd';
const python = process.env.PIXLITE_SITE_PYTHON || 'python';
const pythonSources = 'import json, sys; from board_sources import board_sources; print(json.dumps([p.name for p in board_sources(*sys.argv[1:])]))';

test('SONOFF packs only line-oriented modules and pins the served script', () => {
  const build = [
    'import json, sys, base64',
    'from tools.prepare_sonoff import compact_module, workspace_assets',
    'page, policy = workspace_assets()',
    'print(json.dumps([[compact_module(s) for s in json.load(sys.stdin)],base64.b64encode(page).decode(),policy]))',
  ].join('\n');
  const unchanged = [
    'const label = \x60Start\n // inside template\n  End\x60',
    'const label = "Start\\\n // inside string"',
    '/*\n // inside comment\n */', '// SPDX-License-Identifier: MIT\n  run()',
    '// Copyright holder\n  run()', '// @license Example\n  run()',
    'const title = "https://example.org"; // inline',
  ];
  const [modules, data, policy] = JSON.parse(execFileSync(python, ['-c', build], {
    cwd: fileURLToPath(source('')), encoding:'utf8',
    input: JSON.stringify(['  run()\n  // detail\n  return\n    next()', ...unchanged]),
  }));
  assert.deepEqual(modules, ['run()\n\nreturn\nnext()', ...unchanged]);
  const html = gunzipSync(Buffer.from(data, 'base64')).toString('utf8');
  const script = html.match(/<script type="module">([\s\S]*?)<\/script>/)[1];
  assert.ok(policy.includes("script-src 'sha256-" + createHash('sha256').update(script).digest('base64') + "';"));
  execFileSync(process.execPath, ['--input-type=module', '--check'], {input:script});
});

test('installer routes and target build profiles use the same board IDs', async () => {
  const profiles = Object.entries(await readJSON('core/boards.json'));
  const installer = await read('installer/index.html');
  const installerIds = Array.from(installer.matchAll(/<article id="([^"]+)">/g), match => match[1]);
  assert.deepEqual(installerIds.sort(), profiles.map(([id]) => id).sort());

  const espCatalog = await readJSON('targets/contact/docs-site/installer/catalog.json');
  const espIds = profiles.filter(([, board]) => board.installer === 'esp-web-tools').map(([id]) => id);
  assert.deepEqual(espCatalog.boards.map(board => board.id).sort(), espIds.sort());

  const contact = await readJSON('targets/contact/boards/manifest.json');
  const contactIds = profiles.filter(([, board]) => board.target === 'contact').map(([id]) => id);
  assert.deepEqual(contact.boards.map(board => board.id).sort(), contactIds.sort());
  for (const [id, { target }] of profiles) {
    const { files } = boardSources(id, target);
    assert.ok(files.includes('gateway_release.h'), `${id} uses the common release`);
    await Promise.all(files.map(file => read(`core/${file}`)));
  }
  assert.throws(() => boardSources(panelId, 'contact'), /Missing contact build profile/);
  assert.throws(() => boardSources('unknown-board', 'panel'), /Missing panel build profile/);
});

test('Gateway packages use the numeric firmware version and the release channel', async () => {
  const {version, packageVersion} = await gatewayRelease();
  assert.match(version, /^\d+\.\d+\.\d+$/);
  assert.ok(packageVersion === version || packageVersion.startsWith(`${version}-`));
});

test('all SDKs agree on selected module files and the panel consumes the staged source list', async () => {
  const profiles = Object.entries(await readJSON('core/boards.json'));
  const cmake = await read('targets/panel/firmware/yc-sm43p/main/CMakeLists.txt');
  const modules = Object.values(await readJSON('core/modules.json')).flatMap(spec => spec.files);
  assert.match(cmake,/include\("\$\{CMAKE_CURRENT_LIST_DIR}\/advatek_shared_sources\.cmake"\)/);
  assert.match(cmake,/\bSRCS\b[\s\S]*\$\{ADVATEK_SHARED_SOURCES}\s+INCLUDE_DIRS/);
  for (const file of modules.filter(name=>name.endsWith('.c'))) assert(!cmake.includes('"'+file+'"'));
  for (const [id, { target }] of profiles) {
    const selected = execFileSync(python, ['-B','-c',pythonSources,id,target],
      {cwd:fileURLToPath(source('core/')),encoding:'utf8'});
    assert.deepEqual(JSON.parse(selected),boardSources(id,target).files,id);
  }
});

test('panel shared modules cannot overwrite target overlay source files', async () => {
  const build = [
    'import json, sys',
    'sys.path.insert(0, "targets/panel/firmware/yc-sm43p")',
    'from prepare_sdk import APP_FILES',
    'print(json.dumps(APP_FILES))',
  ].join('\n');
  const targetFiles = new Set(JSON.parse(execFileSync(python, ['-B','-c',build], {
    cwd:fileURLToPath(source('')),encoding:'utf8',
  })));
  for (const file of boardSources(panelId, 'panel').files) {
    assert.ok(!targetFiles.has(file), 'Shared source collides with panel overlay: ' + file);
  }
});

test('both SDK selectors reject a missing or misplaced prerequisite and a repeated module', async t => {
  const fixture = await mkdtemp(join(tmpdir(), 'pixlite-module-validation-'));
  t.after(() => rm(fixture, {recursive:true,force:true}));
  for (const [name,modules,error] of [
    ['missing',['release','commands','pixlite'],/requires adar earlier/],
    ['misplaced',['release','adar-discovery','adar','pixlite','commands'],/requires commands earlier/],
    ['duplicate',['release','commands','commands'],/Duplicate module commands/],
  ]) {
    const cwd = join(fixture,name);
    await mkdir(cwd);
    for (const file of ['board-sources.mjs','board_sources.py','modules.json']) await copyFile(source('core/'+file),join(cwd,file));
    await writeFile(join(cwd,'boards.json'),JSON.stringify({[panelId]:{target:'panel',installer:'panel-usb',modules}}));
    const {boardSources: select} = await import(pathToFileURL(join(cwd,'board-sources.mjs')).href);
    assert.throws(()=>select(panelId,'panel'),error);
    assert.throws(()=>execFileSync(python,['-B','-c',pythonSources,panelId,'panel'],{cwd,stdio:'pipe'}),error);
  }
});

test('a shared panel source edit requires fresh code evidence', async t => {
  const fixture = await mkdtemp(join(tmpdir(), 'pixlite-board-build-'));
  t.after(() => rm(fixture, { recursive: true, force: true }));
  const releaseCheck = 'targets/panel/tools/check-release-gates.mts';
  const backupFormat = 'installer/backup-format.mjs';
  const oscSettings = 'installer/osc-settings.mjs';
  const { files } = boardSources(panelId, 'panel');
  const inputs = ['boards.json', 'modules.json', 'board-sources.mjs', 'board_sources.py', ...files];
  for (const path of [releaseCheck, 'installer/workspace.css', backupFormat, oscSettings, 'installer/cue-editor.mjs', 'installer/cue-editor.d.mts', 'installer/progress.mjs', 'installer/progress.d.mts', 'installer/osc-settings.d.mts', ...inputs.map(file => `core/${file}`)]) {
    const dest = join(fixture, path);
    await mkdir(dirname(dest), { recursive: true });
    await copyFile(source(path), dest);
  }
  execFileSync('git', ['init', '--quiet'], { cwd: fixture });
  const fingerprint = () => JSON.parse(execFileSync(process.execPath, [releaseCheck, '--source'], {
    cwd: fixture,
    encoding: 'utf8',
  }));
  const before = fingerprint();
  const changedFile = join(fixture, 'core/adar_wire.c');
  const original = await readFile(changedFile, 'utf8');
  await writeFile(changedFile, `${original}\n/* Source changed. */\n`);
  const after = fingerprint();
  assert.notEqual(after.codeSHA256, before.codeSHA256);
  assert.equal(after.contentSHA256, before.contentSHA256);
  await writeFile(join(fixture, backupFormat), `${await read(backupFormat)}\n// Backup format changed.\n`);
  const changedBackup = fingerprint();
  assert.notEqual(changedBackup.codeSHA256, after.codeSHA256);
  assert.notEqual(changedBackup.contentSHA256, after.contentSHA256);
  await writeFile(join(fixture, oscSettings), (await read(oscSettings)) + '\n// OSC validator changed.\n');
  const changedOsc = fingerprint();
  assert.notEqual(changedOsc.codeSHA256, changedBackup.codeSHA256);
  assert.notEqual(changedOsc.contentSHA256, changedBackup.contentSHA256);
  const css = 'installer/workspace.css';
  await writeFile(join(fixture, css), (await read(css)) + '\n/* New theme */\n');
  assert.notEqual(fingerprint().codeSHA256, changedOsc.codeSHA256);
});
