import {mime} from '../tools/web-mime.mts';
import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import { chromium, firefox, webkit } from 'playwright';
import model from '../mock/model.ts';

const origin = installedFixtureOrigin;
// Keep the normal installed suite portable. The bench can explicitly
// exercise a system Edge installation or a second Playwright engine.
const engine = process.env.ADVATEK_DISCOVERY_ENGINE || 'chromium';
if (engine !== 'chromium' && engine !== 'msedge' && engine !== 'firefox' && engine !== 'webkit')
  throw Error('Unknown discovery fixture engine');
const browser = engine === 'msedge' ? await chromium.launch({channel:engine}) :
  await ({chromium, firefox, webkit})[engine].launch();
console.log(engine,browser.version());
try {
  const context = await browser.newContext({
    viewport: {width: 1440, height: 1000}, serviceWorkers: 'block', reducedMotion: 'reduce',
  });
  const requests: [string, string][] = [];
  const errors: string[] = [];
  const automaticReads: string[] = [];
  let profile = {
    schemaVersion: 9, revision: 6, homePage: 0, brightness: 85, powerPageEnabled: true, colourPageEnabled: true,
    idleMinutes: 5, wakeEnabled: true, wakeTitle: 'Touch to wake',
    controllers: [] as {model: string; ip: string; mac: string; whiteOrder: 'unassigned' | 'warm-cool' | 'cool-warm'}[],
    pages: model.defaults().pages.map(page => ({
      id: page.id, name: page.name,
      cues: page.cues.map(cue => ({id: cue.id, label: cue.label, visible: true, icon: cue.icon, accent: cue.accent,
        accentMode: cue.accentMode ?? (cue.accent === '#F15A2C' ? 'theme' : 'fixed'),
        playback: null as {mac: string; file: string; loop: boolean} | null})),
    })),
  };
  const candidate = {model: 'PixLite A4-S Mk3', ip: '192.0.2.44', mac: '02ABCDEF0001'};
  const manual = {...candidate, model: 'PixLite Mk3', whiteOrder: 'unassigned' as const};
  let saveBinding = false;
  let expectedPowerPage: boolean | undefined;
  let expectedColourPage: boolean | undefined;
  let expectedWhiteOrder: 'unassigned' | 'warm-cool' | 'cool-warm' | undefined;
  let powerFixture: unknown = {electronicFuse: true, portVoltage: true, banksMillivolts: [12001, 12004],
    ports: [
      {currentMilliamps: 0, voltageMillivolts: 12000, fuse: 'active'},
      {currentMilliamps: 8000, voltageMillivolts: 12000, fuse: 'overcurrent'},
      {currentMilliamps: 1000, voltageMillivolts: 12000, fuse: 'no-bank-power'},
      {currentMilliamps: 1000, voltageMillivolts: 12000, fuse: 'unknown'},
    ]};
  let customCatalogue = false;
  let customPage: typeof profile.pages[number] | undefined;
  let backupRestore: typeof profile | undefined;
  let cardPresent = true;
  let catalogueFilePresent = true, verifyTransportFailed = false;
  let passcode = '02ABCDEF1234';
  let ethernetSnapshot: Record<string, unknown> = {link: 'up', ipv4: '169.254.42.10', netmask: '255.255.0.0',
    gateway: null, matchesHttpsOrigin: false};
  let firmwareBench = false, bootSelected = false, rejectActivation = true, reportSlots = false, recoveryReady = true;
  let runningRelease = 2, reportedRunningSlot = 'ota_0', stagedReleaseHeader: string | undefined;
  let nativeLastAction: Record<string, unknown> | null = null;
  const signedFixture = Buffer.alloc(8192, 0x2a);
  let stagedFile: Buffer | undefined;
  const stagingToken = '0123456789abcdef0123456789abcdef';
  let lockPolicy = {enabled: false, autoLockSeconds: 0, generation: 1};
  let clockSets=0;
  await context.route('**/*', async route => {
    const request = route.request();
    const url = new URL(request.url());
    if (url.origin !== origin) {
      errors.push('Unexpected external request');
      return route.abort();
    }
    if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
    if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
    if (url.pathname.startsWith('/api/')) {
      const automaticRead = url.pathname === '/api/controllers/verify' && request.method() === 'POST' && !request.postData();
      if (automaticRead) automaticReads.push(request.headers()['x-advatek-controller']);
      else if (url.pathname !== '/api/observations') requests.push([request.method(), url.pathname]);
      const headers = await request.allHeaders();
      if (headers.authorization !== 'Basic ' + Buffer.from('admin:' + passcode).toString('base64')) {
        if (url.pathname !== '/api/observations') errors.push('Incorrect test authorization');
        return route.fulfill({status: 401});
      }
      if (url.pathname === '/api/observations' && request.method() === 'GET' && headers['x-advatek-profile'] === '1') {
        return route.fulfill({json: {revision: profile.revision, missingCueSlots: [],
          controllers: profile.controllers.map(controller => ({mac: controller.mac, phase: 'unverified', blocked: false}))}});
      }
      if (url.pathname === '/api/firmware' && request.method() === 'GET' && headers['x-advatek-profile'] === '1') {
        const runningSlot = reportedRunningSlot;
        const slots = reportSlots ? {runningSlot, bootSlot: bootSelected ? 'ota_1' : runningSlot} : {};
        return firmwareBench ? route.fulfill({json: {release: runningRelease, state: bootSelected ? 'restart-required' : 'ready', ...(!bootSelected && {recoveryReady}), ...slots}}) :
          route.fulfill({status: 404});
      }
      if (url.pathname === '/api/network' && request.method() === 'GET' && headers['x-advatek-profile'] === '1') {
        return route.fulfill({json: ethernetSnapshot});
      }
      if (url.pathname === '/api/last-action' && request.method() === 'GET' && headers['x-advatek-profile'] === '1') {
        return route.fulfill({body: JSON.stringify(nativeLastAction), contentType: 'application/json'});
      }
      if (url.pathname === '/api/clock' && request.method() === 'PUT' && headers['x-advatek-profile'] === '1') {
        assert.equal(headers['content-type'], 'text/plain');
        assert.match(request.postData() ?? '', /^\d{10}$/);
        ++clockSets;
        ethernetSnapshot = {...ethernetSnapshot, clockReady: true};
        return route.fulfill({status: 204});
      }
      if (firmwareBench && headers['x-advatek-profile'] === '1' && request.method() === 'POST') {
        if (url.pathname === '/api/firmware/stage') {
          assert.equal(headers['content-type'], 'application/octet-stream');
          const body = request.postDataBuffer();
          if (engine === 'webkit') assert.deepEqual(stagedFile, signedFixture);
          assert.deepEqual(body ?? stagedFile, signedFixture);
          stagedFile = undefined;
          return route.fulfill({status: 201, body: stagingToken,
            headers: stagedReleaseHeader === undefined ? {} : {'X-Advatek-Release': stagedReleaseHeader}});
        }
        if (url.pathname === '/api/firmware/discard') {
          assert.equal(headers['x-advatek-stage'], stagingToken);
          return route.fulfill({status:200});
        }
        if (url.pathname === '/api/firmware/activate') {
          assert.equal(headers['x-advatek-stage'], stagingToken);
          assert.equal(request.postDataBuffer(), null);
          if (rejectActivation) return route.fulfill({status: 409});
          bootSelected = true;
          return route.fulfill({status: 200, body: 'Boot slot selected.'});
        }
      }
      if (url.pathname === '/api/profile' && request.method() === 'GET') {
        return route.fulfill({json: profile});
      }
      if (url.pathname === '/api/operator-lock') {
        if (request.method() === 'GET') return route.fulfill({json: lockPolicy});
        assert.equal(request.method(), 'PUT');
        assert.equal(headers['x-advatek-profile'], '1');
        assert.deepEqual(request.postDataJSON(), {enabled: true, autoLockSeconds: 30, generation: 1, code: '4826'});
        lockPolicy = {enabled: true, autoLockSeconds: 30, generation: 2};
        return route.fulfill({json: lockPolicy});
      }
      if (url.pathname === '/api/profile' && request.method() === 'PUT' &&
          headers['x-advatek-profile'] === '1') {
        const body: unknown = request.postDataJSON();
        if (body && typeof body === 'object' && 'revision' in body && body.revision !== profile.revision) {
          return route.fulfill({status: 409});
        }
        const expected = backupRestore ?? (expectedColourPage !== undefined
          ? {...profile, colourPageEnabled: expectedColourPage} : expectedWhiteOrder !== undefined
          ? {...profile, controllers: profile.controllers.map(controller => controller.mac === manual.mac
              ? {...controller, whiteOrder: expectedWhiteOrder!} : controller)} : expectedPowerPage !== undefined
          ? {...profile, powerPageEnabled: expectedPowerPage} : profile.controllers.length === 0
          ? {...profile, controllers: [manual]}
          : customPage ? {...profile, pages: [...profile.pages, customPage]}
          : saveBinding ? {...profile, pages: profile.pages.map(page => ({...page, cues: page.cues.map(cue =>
            cue.id === 'welcome' ? {...cue, playback: {mac: manual.mac, file: 'Rainbow.scn', loop: false}} : cue)}))}
          : {...profile, idleMinutes: 1, wakeEnabled: false, wakeTitle: 'Tap for venue controls'});
        try {
          assert.deepEqual(body, {...expected, schemaVersion: 11, pages: expected.pages.map(page => ({...page,
            cues: page.cues.map(cue => ({...cue, playback: cue.playback ? {...cue.playback, kind: 'file', colour: null} : null}))}))});
        } catch {
          errors.push('Unexpected profile save');
          return route.fulfill({status: 400});
        }
        profile = {...expected, schemaVersion: 11, revision: expected.revision + 1, pages: expected.pages.map(page => ({...page,
          cues: page.cues.map(cue => ({...cue, playback: cue.playback ? {...cue.playback, kind: 'file', colour: null} : null}))}))};
        return route.fulfill({json: profile});
      }
      if (url.pathname === '/api/admin/passcode' && request.method() === 'PUT' &&
          headers['x-advatek-profile'] === '1' && headers['content-type'] === 'text/plain' &&
          request.postData() === '27182818') {
        passcode = '27182818';
        return route.fulfill({status: 204});
      }
      if (automaticRead) return route.fulfill({status:403,body:'Controller verification failed.'});
      if (url.pathname === '/api/controllers/verify' && request.method() === 'POST' &&
          headers['x-advatek-profile'] === '1' && headers['x-advatek-controller'] === candidate.mac &&
          headers['content-type'] === 'text/plain' && request.postData() === 'fixture-operator') {
        if (verifyTransportFailed) return route.fulfill({status: 503, body: 'Controller unavailable in fixture.'});
        const nativeCredentialArmed = headers['x-advatek-native-playback'] === '1';
        return headers['x-advatek-revision'] === String(profile.revision)
          ? route.fulfill({json: cardPresent ? {apiMinor: 9, catalogue: 'complete', playbackEnabled: true, nativeCredentialArmed,
            power: powerFixture,
            intensity: [{output: 3, highPriority: false, liveFactor: 0, programmedFactor: 32},
              {output: 0, highPriority: true, liveFactor: 160, programmedFactor: 96}],
            statistics: {address: '192.0.2.45', netmask: '255.255.255.0', gateway: 'invalid', temperature: -5.5, cpu: 0,
              ports: [{up: true, speed: 100, fullDuplex: false}, {up: false, speed: 1000, fullDuplex: true}, null,
                {up: true, speed: 2500, fullDuplex: 'false'}]},
            status: {mode: 'playback', operation: 'File', file: 'After hours.pl', playlistItem: 'Rainbow.scn', paused: true}, files: [
            ...(catalogueFilePresent ? [{name: 'Rainbow.scn', visible: true, size: 32}] : []),
            {name: 'After hours.pl', visible: false, size: 22},
            ...(customCatalogue ? [{name: 'Show.pl', visible: true, size: 24}] : []),
            ...(nativeCredentialArmed ? Array.from({length: 7}, (_, index) =>
              ({name: `Test scene ${index + 1}.scn`, visible: true, size: 16})) : []),
          ]} : {apiMinor: 9, catalogue: 'no-card', files: null, status: null, playbackEnabled: true, nativeCredentialArmed}})
          : route.fulfill({status: 409, body: 'The saved panel profile changed. Sign in again.'});
      }
      if (url.pathname === '/api/controllers/play' && request.method() === 'POST' &&
          headers['x-advatek-profile'] === '1' && headers['x-advatek-controller'] === candidate.mac &&
          headers['x-advatek-revision'] === String(profile.revision) && headers['content-type'] === 'application/json') {
        assert.deepEqual(request.postDataJSON(), cardPresent
          ? {action: 'file', file: 'Rainbow.scn', loop: false, password: 'fixture-operator'}
          : {action: 'live', password: 'fixture-operator'});
        return route.fulfill({json: {outcome: 'verified'}});
      }
      if (url.pathname !== '/api/discovery' || request.method() !== 'POST' ||
          headers['x-advatek-profile'] !== '1' || request.postData() !== null) {
        errors.push('Unexpected panel request');
        return route.fulfill({status: 400});
      }
      return route.fulfill({json: [candidate]});
    }
    const file = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
    if (file !== 'index.html' && !/^assets\/[a-zA-Z0-9_.-]+$/.test(file)) return route.abort();
    const body = await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR ?? 'dist/device',file));
    const contentType = mime[extname(file)] ?? 'application/octet-stream';
    return route.fulfill({body, contentType});
  });

  const page = await context.newPage();
  await page.clock.install();
  page.setDefaultTimeout(10_000);
  page.on('pageerror', error => errors.push(error.message));
  // A profile save starts a fresh observations request. Reload only after
  // the response settles so WebKit need not cancel a mocked in-flight read.
  async function reloadAfterReads() {
    await page.waitForLoadState('networkidle');
    await page.reload();
  }
  await page.goto(origin);
  await page.locator('#admin-login').fill(passcode);
  assert.equal(await page.locator('#admin-login').inputValue(), passcode);
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  const requestsBeforeSettings = requests.length;
  for (const section of ['groups', 'visibility', 'protection']) {
    await page.locator(`[data-action="section"][data-id="${section}"]`).click();
    const editor = page.locator(`[data-section="${section}"]`);
    assert.equal(await editor.locator('#connection-notice [role="status"]').count(),0,'Installed settings must not show Simulator connection notices');
    await editor.locator('[role="status"]').waitFor();
    assert.equal(await editor.locator('input, select, textarea').count(), 0,
      `${section} must not offer settings that cannot be saved to the panel`);
  }
  await page.getByRole('button', {name: 'Display', exact: true}).click();
  assert.equal(await page.locator('[data-action="upload-palette"], [data-action="upload-splash"]').count(), 0);
  assert.equal(await page.locator('[data-appearance="wakeTitle"]').count(), 1);
  assert.equal(await page.locator('[data-field="brightness"]').count(), 1);
  assert.equal(requests.length, requestsBeforeSettings, 'Settings navigation must not send device writes');
  await page.getByRole('button', {name: 'Overview', exact: true}).click();
  if (!await page.locator('body[data-preview="true"]').count()) await page.locator('[data-action="toggle-preview"]').click();
  await page.locator('.preview:not([data-preview-pending])').waitFor({state: 'visible'});
  const setupAddress = page.locator('.preview').getByText(origin, {exact: true});
  await setupAddress.waitFor();
  assert.equal(await setupAddress.textContent(), origin);
  assert.equal(await page.locator('[data-action="panel-next"]').count(), 0);
  await page.getByRole('button', {name: 'Diagnostics', exact: true}).click();
  await page.getByRole('heading', {name: 'No saved PixLites'}).waitFor();
  assert.equal(await page.getByRole('button', {name: 'Restart PixLite'}).count(), 0);
  await page.getByRole('button', {name: 'PixLites', exact: true}).click();
  assert.deepEqual(requests, [['GET', '/api/profile']]);
  await page.locator('[data-action="discover"]').click();
  await page.getByText(`${candidate.ip} · ${candidate.mac}`, {exact: true}).waitFor();
  assert.deepEqual(requests, [['GET', '/api/profile'], ['POST', '/api/discovery']]);
  const adopt = page.getByRole('button', {name: 'Add to draft'});
  await adopt.click();
  await page.getByText('In draft', {exact: true}).waitFor();
  assert.equal(await adopt.isDisabled(), true);
  assert.equal(requests.length, 2);
  const openManual = () => page.getByRole('button', {name: 'Connect by IP', exact: true}).click();
  const manualDialog = page.getByRole('dialog', {name: 'Connect by IP'});
  const manualIp = manualDialog.getByLabel('Controller IPv4');
  const manualMac = manualDialog.getByLabel('Controller MAC');
  const addManual = () => manualDialog.getByRole('button', {name: 'Add to draft'}).click();
  await openManual();
  await manualIp.fill(candidate.ip);
  await manualMac.fill('02:ab:cd:ef:00:02');
  await addManual();
  await manualDialog.getByText('This address or MAC is already in the draft.').waitFor();
  await manualDialog.getByRole('button', {name: 'Cancel'}).click();
  await page.locator('button[data-action="discard"]:visible').first().click();
  assert.equal(await page.getByText('In draft', {exact: true}).count(), 0);
  await openManual();
  await manualIp.fill('127.0.0.1');
  await manualMac.fill('02:ab:cd:ef:00:01');
  await addManual();
  await manualDialog.getByText('Enter a valid controller IPv4 address and unicast Ethernet MAC.').waitFor();
  await manualIp.fill(candidate.ip);
  await manualMac.fill('01:ab:cd:ef:00:01');
  await addManual();
  await manualDialog.getByText('Enter a valid controller IPv4 address and unicast Ethernet MAC.').waitFor();
  await manualMac.fill('02:ab:cd:ef:00:01');
  await addManual();
  await page.getByText('In draft', {exact: true}).waitFor();
  assert.equal(await adopt.isDisabled(), true);
  assert.equal(await page.getByRole('button', {name: 'Verify controller'}).count(), 0);
  assert.equal(await setupAddress.count(), 1);
  await page.locator('[data-action="preview-draft"]').click();
  await page.locator('[data-action="panel-next"]').waitFor();
  assert.equal(await setupAddress.count(), 0);
  await page.locator('[data-action="preview-saved"]').click();
  await setupAddress.waitFor();
  assert.equal(requests.length, 2);
  const adopted = page.waitForResponse(response => response.url() === origin + '/api/profile' &&
    response.request().method() === 'PUT' && response.ok());
  await page.locator('button[data-action="save"]:visible').first().click();
  await adopted;
  await page.locator('[data-action="panel-next"]').waitFor();
  assert.equal(await setupAddress.count(), 0);
  await page.locator('[data-action="panel-next"]').click();
  assert.deepEqual(requests.at(-1), ['PUT', '/api/profile']);
  const screen = page.getByLabel('480 by 480 touchscreen preview');
  const more = screen.getByRole('button', {name: 'More', exact: true});
  const sleep = screen.getByRole('button', {name: 'Sleep screen'});
  const wake = screen.getByRole('button', {name: /^(Touch to wake|Tap for venue controls)$/});
  const cueTiles = screen.locator('[data-action="cue"]');
  assert.ok(await cueTiles.count() > 0, await screen.innerText());
  assert.equal(await screen.locator('[data-action="cue"]:not(:disabled)').count(), 0);
  assert.equal(await screen.locator('[data-action="panel-browse"], [data-action="panel-levels"]').count(), 0);
  assert.equal(await screen.getByRole('navigation', {name: 'Panel navigation'}).count(), 1);
  await more.click();
  const browserAccess = screen.getByRole('button', {name: /Configure in browser/});
  assert.equal(await browserAccess.getByText(origin, {exact: true}).count(),0);
  await browserAccess.click();
  await screen.getByText(origin, {exact: true}).waitFor();
  await screen.getByText('View the setup code on the physical panel.').waitFor();
  assert.equal(await screen.locator('[data-action="panel-reveal-code"]').count(), 0);
  await screen.locator('[data-action="panel-cancel"]').click();
  await screen.getByRole('button', {name: /Admin settings/}).click();
  await screen.getByText('Use Admin settings on the physical panel.').waitFor();
  assert.equal(await screen.locator('input').count(), 0);
  await screen.locator('[data-action="panel-cancel"]').click();
  const awakeFilter = await screen.evaluate(element => getComputedStyle(element).filter);
  await sleep.click();
  assert.equal(await wake.textContent(), 'Touch to wake');
  assert.equal(await screen.evaluate(element => getComputedStyle(element).filter), awakeFilter);
  await wake.click();
  await wake.waitFor({state: 'hidden'});
  await sleep.waitFor();
  assert.equal(await page.locator('body').getAttribute('data-authorized'), 'true');
  await screen.getByRole('button', {name: 'Back'}).click();
  assert.equal(requests.length, 3);

  await page.getByRole('button', {name: 'Network', exact: true}).click();
  await page.getByText('Change web access code', {exact: true}).click();
  await page.locator('#admin-new').fill('27182818');
  await page.locator('#admin-confirm').fill('27182818');
  await page.locator('[data-action="admin-change"]').click();
  await page.locator('#admin-login').fill('27182818');
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  assert.deepEqual(requests, [['GET', '/api/profile'], ['POST', '/api/discovery'],
    ['PUT', '/api/profile'], ['PUT', '/api/admin/passcode'], ['GET', '/api/profile']]);

  await page.getByRole('button', {name: 'Display', exact: true}).click();
  await page.locator('[data-field="idle"]').selectOption('1');
  await page.locator('[data-appearance="wakeEnabled"]').uncheck();
  await page.locator('[data-appearance="wakeTitle"]').fill('Tap for venue controls');
  await page.locator('[data-action="preview-draft"]').click();
  await more.click();
  await sleep.click();
  assert.equal(await wake.textContent(), 'Tap for venue controls');
  await wake.click();
  await page.locator('[data-action="preview-saved"]').click();
  await sleep.click();
  assert.equal(await wake.textContent(), 'Touch to wake');
  await wake.click();
  await screen.getByRole('button', {name: 'Back'}).click();
  assert.equal(requests.length, 5);
  const saved = page.waitForResponse(response => response.url() === origin + '/api/profile' &&
    response.request().method() === 'PUT' && response.ok());
  await page.locator('button[data-action="save"]:visible').first().click();
  await saved;
  assert.deepEqual(requests.at(-1), ['PUT', '/api/profile']);
  await reloadAfterReads();
  await page.locator('#admin-login').fill('27182818');
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  await page.getByRole('button', {name: 'Display', exact: true}).click();
  assert.equal(await page.locator('[data-field="idle"]').inputValue(), '1');
  assert.equal(await page.locator('[data-appearance="wakeEnabled"]').isChecked(), false);
  assert.equal(await page.locator('[data-appearance="wakeTitle"]').inputValue(), 'Tap for venue controls');
  await page.getByRole('button', {name: 'PixLites', exact: true}).click();
  await page.getByText(`${candidate.ip} · ${candidate.mac}`, {exact: true}).waitFor();
  await page.getByText(manual.model, {exact: true}).waitFor();
  assert.deepEqual(requests.slice(5), [['PUT', '/api/profile'], ['GET', '/api/profile']]);
  const password = page.locator('[data-pixlite-password="02ABCDEF0001"]');
  await password.fill('fixture-operator');
  assert.equal(requests.length, 7);
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('Identity verified. PixLite API v1.9.', {exact: true}).waitFor();
  await page.getByText('Last read: Playback · After hours.pl · Playlist item Rainbow.scn · Paused', {exact: true}).waitFor();
  assert.equal(await password.inputValue(), '');
  assert.deepEqual(requests.slice(7), [['POST', '/api/controllers/verify']]);
  await page.getByText('Scenes (1)', {exact: true}).click();
  await page.getByText('Rainbow.scn', {exact: true}).waitFor();
  await page.getByText('Playlists (1)', {exact: true}).click();
  await page.getByRole('listitem').filter({hasText: 'After hours.pl'}).waitFor();
  await page.getByText('(hidden on controller)', {exact: true}).waitFor();
  await page.getByRole('button', {name: 'Diagnostics', exact: true}).click();
  const diagnosticController = page.locator('[data-diagnostic-target]');
  assert.equal(await diagnosticController.inputValue(), manual.mac);
  assert.equal(await diagnosticController.locator('option').count(), 1);
  await page.getByText('Last read: Playback · After hours.pl · Playlist item Rainbow.scn · Paused', {exact: true}).waitFor();
  assert.equal(await page.getByRole('button', {name: 'Restart PixLite'}).count(), 0);
  assert.equal(requests.length, 8);
  const reading = (label: string) => page.getByText(label, {exact: true}).locator('..').locator('strong').textContent();
  assert.equal(await reading('Saved address'), manual.ip);
  assert.equal(await reading('Current IPv4'), '192.0.2.45');
  assert.equal(await reading('Subnet mask'), '255.255.255.0');
  assert.equal(await reading('Gateway'), 'Unavailable');
  assert.equal(await reading('Device temperature'), '-5.5 °C');
  assert.equal(await reading('CPU usage'), '0.0 %');
  assert.equal(await reading('Ethernet port 1'), 'Up · 100 Mb/s · Half duplex');
  assert.equal(await reading('Ethernet port 2'), 'Down');
  assert.equal(await reading('Ethernet port 3'), 'Unavailable');
  assert.equal(await reading('Ethernet port 4'), 'Up · Unavailable · Unavailable');
  await page.getByRole('button', {name: 'Verify in PixLites'}).click();
  cardPresent = false;
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('The controller reports no microSD card.', {exact: true}).waitFor();
  await page.getByText('Controller status could not be read.', {exact: true}).waitFor();
  assert.equal(await page.getByText('The controller reports no scene or playlist files.', {exact: true}).count(), 0);
  await page.getByRole('button', {name: 'Display', exact: true}).click();
  await page.locator('[data-appearance="wakeTitle"]').fill('Unsaved web draft');
  profile = {...profile, revision: profile.revision + 1, brightness: 64};
  await page.locator('button[data-action="save"]:visible').first().click();
  await page.getByText('The panel profile changed. Sign out and sign in again before saving.', {exact: true}).waitFor();
  assert.equal(await page.locator('[data-appearance="wakeTitle"]').inputValue(), 'Unsaved web draft');
  assert.equal(profile.brightness, 64);
  assert.deepEqual(requests.slice(8), [['POST', '/api/controllers/verify'], ['PUT', '/api/profile']]);
  await page.getByRole('button', {name: 'PixLites', exact: true}).click();
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('The saved panel profile changed. Sign in again.', {exact: true}).waitFor();
  assert.equal(await password.inputValue(), '');
  assert.deepEqual(requests.slice(10), [['POST', '/api/controllers/verify']]);
  cardPresent = true;
  await reloadAfterReads();
  await page.locator('#admin-login').fill('27182818');
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  await page.getByRole('button', {name: 'PixLites', exact: true}).click();
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('Identity verified. PixLite API v1.9.', {exact: true}).waitFor();
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Controls', exact: true}).click();
  const media = page.getByLabel('Scene or playlist');
  assert.equal(await media.locator('option').count(), 1);
  const previousRequests = requests.length;
  await page.getByRole('button', {name: 'Review playback'}).click();
  await page.getByRole('dialog').getByRole('button', {name: 'Cancel'}).click();
  assert.equal(requests.length, previousRequests);
  await page.getByRole('button', {name: 'Review playback'}).click();
  await page.getByRole('dialog').getByLabel('Operator password (if required)').fill('fixture-operator');
  assert.equal(requests.length, previousRequests);
  await page.getByRole('button', {name: 'Play on controller'}).click();
  await page.getByText('Controller readback confirmed the selected file and repeat setting.', {exact: true}).waitFor();
  assert.deepEqual(requests.slice(previousRequests), [['POST', '/api/controllers/play']]);
  assert.equal(await page.getByRole('button', {name: 'Review playback'}).count(), 0);
  cardPresent = false;
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('The controller reports no microSD card.', {exact: true}).waitFor();
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Controls', exact: true}).click();
  const modeRequests = requests.length;
  await page.getByRole('button', {name: 'Blank outputs', exact: true}).click();
  await page.getByRole('heading', {name: 'Confirm Blank', exact: true}).waitFor();
  await page.getByRole('dialog').getByRole('button', {name: 'Cancel'}).click();
  assert.equal(requests.length, modeRequests);
    await page.locator('[data-action="panel-prepare-play"][data-id="live"]').click();
  await page.getByRole('dialog').getByLabel('Operator password (if required)').fill('fixture-operator');
  await page.getByRole('button', {name: 'Return to Live on controller', exact: true}).click();
  await page.getByText('Controller readback confirmed Live mode.', {exact: true}).waitFor();
  assert.deepEqual(requests.slice(modeRequests), [['POST', '/api/controllers/play']]);
  cardPresent = true;
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('After hours.pl', {exact: false}).first().waitFor();
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
  await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
  const bindingRequests = requests.length;
  await page.getByLabel('Playback target').selectOption(manual.mac);
  const files = page.locator('[data-field="profile-playback-file"]');
  assert.deepEqual(await files.locator('option').evaluateAll(items => items.map(item => item.getAttribute('value'))),
    ['', 'Rainbow.scn']);
  await files.selectOption('Rainbow.scn');
  await page.locator('[data-field="profile-playback-repeat"]').selectOption('once');
  assert.equal(requests.length, bindingRequests);
  saveBinding = true;
  const bindingSaved = page.waitForResponse(response => response.url() === origin + '/api/profile' &&
    response.request().method() === 'PUT' && response.ok());
  await page.locator('button[data-action="save"]:visible').first().click();
  await bindingSaved;
  assert.deepEqual(requests.slice(bindingRequests), [['PUT', '/api/profile']]);
  await reloadAfterReads();
  await page.locator('#admin-login').fill('27182818');
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
  await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
  assert.equal(await page.getByLabel('Playback target').inputValue(), manual.mac);
  assert.equal(await files.inputValue(), 'Rainbow.scn');
  assert.equal(await page.locator('[data-field="profile-playback-repeat"]').inputValue(), 'once');
  customCatalogue = true;
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('Show.pl', {exact: true}).waitFor({state: 'attached'});
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
  await page.locator('[data-action="add-page"]').click();
  await page.locator('[data-field="page-name"]').fill('Venue cues');
  await page.locator('[data-action="add-profile-playback-cue"]').click();
  await page.getByLabel('Button label').fill('Evening show');
  const customId = await page.locator('[data-action="select-cue"]').getAttribute('data-id');
  assert.ok(customId && /^cue-[0-9a-f]{16}$/.test(customId));
  const pageId = await page.locator('[data-field="editor-page"]').inputValue();
  const customRequests = requests.length;
  await page.getByLabel('Playback target').selectOption(manual.mac);
  await files.selectOption('Show.pl');
  customPage = {id: pageId, name: 'Venue cues', cues: [
    {id: customId, label: 'Evening show', visible: true, icon: 'play', accent: '#F15A2C', accentMode: 'theme', playback: {mac: manual.mac, file: 'Show.pl', loop: true}},
  ]};
  const customSaved = page.waitForResponse(response => response.url() === origin + '/api/profile' &&
    response.request().method() === 'PUT' && response.ok());
  await page.locator('button[data-action="save"]:visible').first().click();
  await customSaved;
  assert.deepEqual(requests.slice(customRequests), [['PUT', '/api/profile']]);
  await reloadAfterReads();
  await page.locator('#admin-login').fill('27182818');
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
  await page.locator('[data-field="editor-page"]').selectOption(pageId);
  assert.equal(await page.getByLabel('Button label').inputValue(), 'Evening show');
  assert.equal(await files.inputValue(), 'Show.pl');
  assert.deepEqual(requests.slice(customRequests), [['PUT', '/api/profile'], ['GET', '/api/profile']]);
  const lockRequests = requests.length;
  await page.getByRole('button', {name: 'Display', exact: true}).click();
  await page.getByRole('button', {name: 'Edit touchscreen lock'}).click();
  const lockDialog = page.getByRole('dialog', {name: 'Passcode & auto-lock'});
  const lockEnabled = lockDialog.getByLabel('Require a passcode to unlock the panel');
  await lockEnabled.check();
  await lockDialog.getByLabel('Passcode', {exact: true}).fill('4826');
  await lockDialog.getByLabel('Confirm passcode').fill('4827');
  await lockDialog.getByRole('button', {name: 'Save changes'}).click();
  await lockDialog.getByText('Enter matching passcodes of 4 to 8 digits.').waitFor();
  assert.deepEqual(requests.slice(lockRequests), [['GET', '/api/operator-lock']]);
  await lockDialog.getByLabel('Confirm passcode').fill('4826');
  await lockDialog.getByLabel('Auto-lock after inactivity').selectOption('30');
  await lockDialog.getByRole('button', {name: 'Save changes'}).click();
  await lockDialog.waitFor({state: 'hidden'});
  await page.getByRole('button', {name: 'Edit touchscreen lock'}).click();
  await lockEnabled.waitFor();
  assert.equal(await lockEnabled.isChecked(), true);
  assert.equal(await lockDialog.getByLabel('Auto-lock after inactivity').inputValue(), '30');
  assert.equal(await lockDialog.getByLabel('Passcode', {exact: true}).inputValue(), '');
  await lockDialog.getByRole('button', {name: 'Cancel'}).click();
  assert.deepEqual(requests.slice(lockRequests), [['GET', '/api/operator-lock'], ['PUT', '/api/operator-lock'], ['GET', '/api/operator-lock']]);
  const nativeRequests = requests.length;
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  await page.getByLabel('Enable touchscreen credentials for 15 minutes').check();
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('Enter the controller Operator password to enable touchscreen credentials.').waitFor();
  assert.equal(requests.length, nativeRequests);
  await password.fill('fixture-operator');
  await page.getByRole('button', {name: 'Verify controller'}).click();
  await page.getByText('Identity verified. PixLite API v1.9. Touchscreen credentials enabled for up to 15 minutes.').waitFor();
  assert.equal(await password.inputValue(), '');
  assert.deepEqual(requests.slice(nativeRequests), [['POST', '/api/controllers/verify']]);
  assert.equal(await screen.getByRole('button', {name: 'Devices', exact: true}).count(), 0);
  await screen.getByRole('button', {name: 'Controls', exact: true}).click();
  await screen.getByRole('heading', {name: 'Scenes & playlists'}).waitFor();
  assert.equal(await screen.getByRole('button', {name: 'Blank', exact: true}).count(), 0);
  await screen.getByRole('button', {name: 'Output controls', exact: true}).click();
  await screen.getByText('Last read: Playback', {exact: true}).waitFor();
  assert.equal(await screen.getByRole('button', {name: 'Blank', exact: true}).isDisabled(), true);
  assert.equal(await screen.getByRole('button', {name: 'Return to Live', exact: true}).isDisabled(), true);
  const previewDiagnosticsRequests = requests.length;
  await screen.getByRole('button', {name: 'Diagnostics', exact: true}).click();
  const diagnosticPreview = screen.getByRole('heading', {name: 'Diagnostics', exact: true}).locator('..');
  await diagnosticPreview.getByText(manual.ip, {exact: true}).waitFor();
  await diagnosticPreview.getByText('192.0.2.45', {exact: true}).waitFor();
  await diagnosticPreview.getByText('-5.5 °C', {exact: true}).waitFor();
  await diagnosticPreview.getByText('0.0 %', {exact: true}).waitFor();
  assert.equal(await diagnosticPreview.getByText('Down', {exact: true}).count(), 1);
  assert.equal(await diagnosticPreview.getByText(/1000 Mb/).count(), 0);
  assert.equal(await diagnosticPreview.getByRole('button', {name: 'Refresh'}).isDisabled(), true);
  await diagnosticPreview.getByRole('button', {name: 'Back'}).click();
  await screen.getByRole('heading', {name: 'Output controls', exact: true}).waitFor();
  assert.equal(requests.length, previewDiagnosticsRequests);
  await screen.getByRole('button', {name: 'Intensity', exact: true}).click();
  const intensityPreview = screen.getByRole('heading', {name: 'Intensity', exact: true}).locator('..');
  await intensityPreview.getByText('No current intensity readback.').waitFor();
  assert.equal(await intensityPreview.getByRole('slider').isDisabled(), true);
  assert.equal(await intensityPreview.getByRole('button', {name: 'Refresh', exact:true}).isEnabled(), true);
  assert.equal(await intensityPreview.getByRole('button', {name: 'Apply intensity'}).isDisabled(), true);
  assert.equal(await intensityPreview.getByRole('button', {name: 'Release override'}).isDisabled(), true);
  await intensityPreview.getByRole('button', {name: 'Back'}).click();
  assert.equal(requests.length, previewDiagnosticsRequests);
  await verifySnapshot();
  const previewPowerRequests = requests.length;
  await screen.getByRole('button', {name: 'Power & fuses', exact: true}).click();
  const powerPreview = screen.getByRole('heading', {name: 'Power & fuses', exact: true}).locator('..');
  await powerPreview.getByText('10.0 A', {exact: true}).waitFor().catch(async error => {
    throw new Error(`Power preview did not show the sample. ${errors.join('; ')} ${await screen.textContent()}`, {cause: error});
  });
  await powerPreview.getByText('120.0 W', {exact: true}).waitFor();
  assert.equal(await powerPreview.getByText('12.0 V', {exact: true}).count(), 2);
  assert.equal(await powerPreview.locator('[data-bank-voltage="all"]').count(), 0);
  const meters = powerPreview.getByRole('meter');
  assert.equal(await meters.count(), 4);
  assert.equal(await meters.nth(0).getAttribute('value'), '0');
  assert.equal(await meters.nth(1).getAttribute('value'), '7');
  assert.match(await meters.nth(1).getAttribute('aria-valuetext') ?? '', /8\.0 A, above display scale/);
  await powerPreview.getByText('Overcurrent trip', {exact: true}).waitFor();
  assert.equal(await powerPreview.getByRole('button', {name: 'Refresh'}).isDisabled(), true);
  const powerBounds = await powerPreview.evaluate(element => {
    const panel = element.getBoundingClientRect();
    return [...element.querySelectorAll('h3,table,strong,button')].every(child => {
      const box = child.getBoundingClientRect();
      return box.x >= panel.x && box.right <= panel.right && box.y >= panel.y && box.bottom <= panel.bottom;
    });
  });
  assert.equal(powerBounds, true);
  await page.clock.fastForward(16000);
  await powerPreview.getByRole('status').filter({hasText: 'Stale sample. Readings unavailable.'}).waitFor();
  assert.equal(await powerPreview.getByRole('meter').count(), 0);
  assert.equal(requests.length, previewPowerRequests);
  await powerPreview.getByRole('button', {name: 'Back'}).click();
  async function verifySnapshot(expectSuccess = true) {
    await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
    await page.getByLabel('Enable touchscreen credentials for 15 minutes').check();
    await password.fill('fixture-operator');
    const verified = page.waitForResponse(response => response.url().endsWith('/api/controllers/verify') &&
      (expectSuccess ? response.ok() : response.status() === 503));
    await page.getByRole('button', {name: 'Verify controller'}).click();
    await verified;
    await page.getByText(expectSuccess
      ? 'Identity verified. PixLite API v1.9. Touchscreen credentials enabled for up to 15 minutes.'
      : 'Controller unavailable in fixture.').waitFor();
  }
  const savePowerVisibility = async (enabled: boolean) => {
    await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
    await page.locator('[data-power-page]').setChecked(enabled);
    expectedPowerPage = enabled;
    const saved = page.waitForResponse(response => response.url().endsWith('/api/profile') &&
      response.request().method() === 'PUT' && response.ok());
    await page.locator('button[data-action="save"]:visible').first().click();
    await saved;
    expectedPowerPage = undefined;
    assert.equal(profile.powerPageEnabled, enabled);
    await verifySnapshot();
  };
  await savePowerVisibility(false);
  assert.equal(await screen.getByRole('button', {name: 'Power & fuses', exact: true}).count(), 0);
  await savePowerVisibility(true);
  await screen.getByRole('button', {name: 'Power & fuses', exact: true}).click();
  await powerPreview.getByText('10.0 A', {exact: true}).waitFor();
  await powerPreview.getByRole('button', {name: 'Back'}).click();
  powerFixture = {electronicFuse: false, portVoltage: false, banksMillivolts: [0, 0],
    ports: Array.from({length: 16}, (_, index) => ({currentMilliamps: index ? null : 0,
      voltageMillivolts: 12000, fuse: index === 15 ? 'blown' : 'unknown'}))};
  await verifySnapshot();
  const finishedPowerRequests = requests.length;
  await screen.getByRole('button', {name: 'Power & fuses', exact: true}).click();
  await powerPreview.locator('[data-bank-voltage="all"]').getByText('0.0 V', {exact: true}).waitFor();
  assert.equal(await powerPreview.getByText('Unavailable', {exact: true}).count() >= 2, true);
  for (let index = 0; index < 5; ++index) await powerPreview.getByRole('button', {name: 'Next page'}).click();
  await powerPreview.getByText('6 / 6', {exact: true}).waitFor();
  await powerPreview.getByText('Fuse blown', {exact: true}).waitFor();
  assert.equal(await powerPreview.getByRole('button', {name: 'Next page'}).isDisabled(), true);
  assert.equal(await powerPreview.getByRole('meter').count(), 0);
  await powerPreview.getByRole('button', {name: 'Back'}).click();
  await screen.locator('[data-action="panel-cancel"]').click();
  await screen.getByRole('button', {name: 'Rainbow', exact: true}).click();
  assert.equal(await screen.getByRole('button', {name: 'Rainbow', exact: true}).getAttribute('aria-pressed'), 'true');
  await screen.getByRole('button', {name: 'Output controls', exact: true}).click();
  await screen.locator('[data-action="panel-cancel"]').click();
  assert.equal(await screen.getByRole('button', {name: 'Rainbow', exact: true}).getAttribute('aria-pressed'), 'true');
  const scenesTab = screen.getByRole('button', {name: 'Scenes', exact: true});
  assert.equal(await scenesTab.evaluate(button => getComputedStyle(button).borderBottomWidth), '2px');
  await scenesTab.click();
  assert.equal(await screen.getByRole('button', {name: 'Rainbow', exact: true}).getAttribute('aria-pressed'), 'true');
  await screen.getByRole('button', {name: 'Next', exact: true}).click();
  assert.equal(await screen.locator('[data-action="preview-media-file"]').count(),3);
  await screen.getByRole('button', {name: 'Test scene 3', exact:true}).waitFor();
  await screen.getByRole('button', {name: 'Next', exact: true}).click();
  await screen.getByRole('button', {name: 'Test scene 7', exact:true}).waitFor().catch(async error=>{
    throw new Error('Media pagination: '+await screen.innerText(),{cause:error});
  });
  await screen.getByRole('button', {name: 'Playlists', exact: true}).click();
  assert.equal(await screen.getByRole('button', {name: 'After hours', exact: true}).count(), 0);
  await screen.getByRole('button', {name: 'Show', exact: true}).click();
  await screen.getByRole('button', {name: 'Repeat: Show', exact:true}).click();
  await screen.getByRole('button', {name: 'Play once', exact: true}).click();
  assert.equal(await screen.getByRole('button', {name: 'Repeat: Show', exact:true}).getAttribute('title'),'Play once');
  assert.equal(await screen.getByRole('button', {name: 'Show', exact: true}).getAttribute('aria-pressed'), 'true');
  assert.equal(await screen.getByRole('button', {name: 'Play: Show', exact: true}).isDisabled(), true);
  assert.equal(await screen.getByRole('button', {name: 'Refresh', exact: true}).isDisabled(), true);
  await screen.getByRole('button', {name: 'Back'}).click();
  await screen.getByRole('button', {name: 'More'}).click();
  const lastAction = screen.getByRole('button', {name: 'Last action', exact: true});
  const closeLastAction = screen.locator('[data-action="panel-cancel"]');
  assert.equal(requests.length, finishedPowerRequests);
  await lastAction.click();
  await screen.getByText('No action recorded on the panel.').waitFor();
  assert.equal(await screen.locator('nav [data-action="panel-tab"][data-id="cues"]').evaluate(button => button.closest<HTMLElement>('nav')?.inert), true);
  await closeLastAction.click();
  nativeLastAction = {outcome: 'Playback outcome unknown. Check controller.', action: 'Play on loop',
    model: manual.model, address: manual.ip, file: 'Show.pl'};
  await lastAction.click();
  await screen.getByText('Playback outcome unknown. Check controller.').waitFor();
  await screen.getByText(/Show\.pl/).waitFor();
  await closeLastAction.click();
  // A missing file used to make the complete group readback disappear.
  // Paging is local. It must not run the cue again or re-fetch the result.
  nativeLastAction = {...nativeLastAction,group:'Lobby',members:[
    {model:'Front',address:'192.0.2.1',mac:'02ABCDEF0001',action:'Play once',file:'Door.scn',outcome:'Media missing'},
    {model:'Rear',address:'192.0.2.2',mac:'02ABCDEF0002',action:'Loop until stopped',file:'Dusk.pl',outcome:'Readback confirmed'},
  ]};
  await lastAction.click();
  const status = screen.locator('p[role=status]');
  await screen.getByText(/Playback outcome unknown\. Check controller\.\s+Lobby/).waitFor();
  const nextMember=screen.locator('[data-action="installed-result-page"][data-id="1"]');
  await nextMember.click();
  assert.match(await status.innerText(),/Front \(192\.0\.2\.1\)\s+Play once\s+Door\s+Media missing/);
  await nextMember.click();
  assert.match(await status.innerText(),/Rear \(192\.0\.2\.2\)\s+Loop until stopped\s+Dusk\s+Readback confirmed/);
  assert.ok(await nextMember.isDisabled());
  await closeLastAction.click();
  const filter = () => screen.evaluate(element => getComputedStyle(element).filter);
  const awakePreviewFilter = await filter();
  await sleep.click();
  await wake.waitFor();
  await page.clock.fastForward(58_000);
  assert.equal(await filter(), awakePreviewFilter);
  await page.clock.fastForward(3_000);
  assert.equal(await filter(), 'brightness(0.1)');
  const backlightTransition = () => screen.evaluate(element => getComputedStyle(element).transitionDuration);
  assert.equal(await backlightTransition(), '0s');
  await page.emulateMedia({reducedMotion: 'no-preference'});
  assert.equal(await backlightTransition(), '0.2s');
  await page.emulateMedia({reducedMotion: 'reduce'});
  // Keep the editor session active while the simulated display is idle.
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  await page.clock.fastForward(241_000);
  assert.equal(await filter(), 'brightness(0)');
  assert.equal(await screen.getAttribute('data-backlight-dimmed'), null);
  await wake.click();
  await sleep.waitFor();
  assert.equal(await filter(), awakePreviewFilter);
  assert.deepEqual(requests.slice(finishedPowerRequests),
    Array.from({length:3},()=>['GET', '/api/last-action']));

  const availabilityRequests = requests.length;
  const boundPage = profile.pages.find(entry => entry.cues.some(cue => cue.id === 'welcome'))!;
  const savedCue = JSON.stringify(boundPage.cues.find(cue => cue.id === 'welcome'));
  await verifySnapshot();
  await screen.getByRole('button', {name: 'Back', exact: true}).click();
  await screen.locator(`[data-action="panel-page"][data-id="${boundPage.id}"]`).click();
  const boundTile = screen.locator('[data-action="cue"][data-id="welcome"]');
  assert.equal(await boundTile.count(), 1);
  catalogueFilePresent = false;
  await verifySnapshot();
  assert.equal(await boundTile.count(), 0);
  await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
  await page.locator('[data-field="editor-page"]').selectOption(boundPage.id);
  await page.locator('[data-action="select-cue"][data-id="welcome"]').click();
  await page.getByRole('status').filter({hasText: 'Missing media: Rainbow.scn'}).waitFor();
  assert.equal(JSON.stringify(boundPage.cues.find(cue => cue.id === 'welcome')), savedCue);
  cardPresent = false;
  await verifySnapshot();
  assert.equal(await boundTile.count(), 0);
  cardPresent = true;
  verifyTransportFailed = true;
  await verifySnapshot(false);
  assert.equal(await boundTile.count(), 0);
  verifyTransportFailed = false;
  catalogueFilePresent = true;
  await verifySnapshot();
  assert.equal(await boundTile.count(), 1);
  assert.equal(JSON.stringify(boundPage.cues.find(cue => cue.id === 'welcome')), savedCue);
  assert.deepEqual(requests.slice(availabilityRequests), Array.from({length: 5}, () => ['POST', '/api/controllers/verify']));

  profile = {...profile, revision: profile.revision + 1, controllers: [manual,
    ...Array.from({length: 15}, (_, index) => ({model: 'PixLite Mk3', ip: `192.0.2.${45 + index}`,
      mac: `02ABCDEF00${(index + 2).toString(16).padStart(2, '0').toUpperCase()}`, whiteOrder: 'unassigned' as const}))]};
  await reloadAfterReads();
  await page.locator('#admin-login').fill(passcode);
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  const rosterRequests = requests.length;
  await screen.getByRole('button', {name: 'Devices', exact: true}).click();
  await screen.getByRole('heading', {name: 'Devices', exact: true}).waitFor();
  const rosterNext = screen.getByRole('button', {name: 'Next', exact: true});
  assert.equal(await screen.locator('[data-action="preview-device-browse"]').count(), 4);
  for (let pageNumber = 2; pageNumber <= 4; pageNumber++) {
    await rosterNext.click();
    assert.equal(await screen.getByRole('status').textContent(), `Page ${pageNumber} / 4`);
  }
  assert.equal(await rosterNext.isDisabled(), true);
  const lastDevice=screen.locator('[data-action="preview-device-browse"][data-id="02ABCDEF0010"]');
  assert.equal(await lastDevice.locator('strong').innerText(),'[0010] PixLite Mk3');
  assert.equal(await lastDevice.locator('small').innerText(),'Unverified');
  await lastDevice.click();
  assert.equal(await screen.getByLabel('Controller').inputValue(), '02ABCDEF0010');
  await screen.getByText('Verify the controller in PixLites to preview its catalogue.').waitFor();
  await screen.getByRole('button', {name: 'Back', exact: true}).click();
  assert.equal(await screen.getByRole('status').textContent(), 'Page 4 / 4');
  await screen.getByRole('button', {name: 'Back', exact: true}).click();
  await screen.getByRole('button', {name: 'Controls', exact: true}).click();
  assert.equal(await screen.getByLabel('Controller').inputValue(), '02ABCDEF0010', 'Navigation retains the selected controller');
  assert.equal(requests.length, rosterRequests);
  await page.getByRole('button', {name: 'Firmware update', exact: true}).click();
  // WebKit 26.5 does not expose File bytes in the intercepted stage request.
  // Inspect the actual File at fetch without replacing it. Still check the
  // intercepted body whenever available. No request leaves the fixture.
  if (engine === 'webkit') {
    await page.exposeFunction('observeStageFile', (bytes:number[])=>{stagedFile = Buffer.from(bytes);});
    await page.evaluate(()=>{
      const send = window.fetch.bind(window);
      const observe = 'observeStageFile' in window && window.observeStageFile;
      if (typeof observe !== 'function') throw Error('Missing stage file observer');
      window.fetch = async (input,options)=>{
        if (input === '/api/firmware/stage' && options?.body instanceof File)
          await observe(Array.from(new Uint8Array(await options.body.arrayBuffer())));
        return send(input,options);
      };
    });
  }
  const checkFirmware = page.getByRole('button', {name: 'Check firmware status'});
  await checkFirmware.click();
  await page.getByText('Signed updates are disabled on this build.').waitFor();
  assert.equal(await page.getByRole('button', {name: 'Stage signed app'}).count(), 0);
  firmwareBench = true;
  await checkFirmware.click();
  const stage = page.getByRole('button', {name: 'Stage signed app'});
  await stage.waitFor();
  assert.equal(await stage.isDisabled(), true);
  const runningSlot = page.getByText('Running app slot', {exact: true}).locator('..');
  const bootSlot = page.getByText('Next boot slot', {exact: true}).locator('..');
  await runningSlot.getByText('Unknown', {exact: true}).waitFor();
  reportSlots = true;
  await checkFirmware.click();
  await runningSlot.getByText('ota_0', {exact: true}).waitFor();
  assert.equal(await bootSlot.locator('strong').textContent(), 'ota_0');
  let otaRequests = requests.length;
  const selectFirmware = async (buffer: Buffer) => {
    const chooser = page.waitForEvent('filechooser');
    await page.getByRole('button', {name: 'Choose .bin file'}).click();
    await (await chooser).setFiles({name: 'test.bin', mimeType: 'application/octet-stream', buffer});
  };
  await selectFirmware(Buffer.alloc(10));
  assert.equal(await stage.isDisabled(), true);
  await selectFirmware(signedFixture);
  assert.equal(requests.length, otaRequests);
  await stage.click();
  const activate = page.getByRole('button', {name: 'Select for next boot'});
  await activate.waitFor();
  await page.getByText('The signed app is staged. Select it for the next boot when ready.').waitFor();
  assert.deepEqual(requests.slice(otaRequests), [['POST', '/api/firmware/stage']]);
  await page.getByRole('button',{name:'Clear',exact:true}).click();
  await stage.waitFor();
  assert.deepEqual(requests.slice(otaRequests), [['POST', '/api/firmware/stage'],['POST','/api/firmware/discard']]);
  await selectFirmware(signedFixture);
  otaRequests = requests.length;
  await stage.click();
  await activate.click();
  await page.getByText('The panel did not confirm the request. Check firmware status before trying again.').waitFor();
  assert.deepEqual(requests.slice(otaRequests), [['POST', '/api/firmware/stage'], ['POST', '/api/firmware/activate']]);
  assert.equal(await activate.count(), 0);
  rejectActivation = false;
  stagedReleaseHeader = '4294967296';
  await checkFirmware.click();
  await stage.click();
  await page.getByText('The panel returned an invalid staged release.').waitFor();
  assert.equal(await activate.count(), 0);
  stagedReleaseHeader = '3';
  await checkFirmware.click();
  await stage.click();
  await page.getByText('Release 3 is staged. Select it for the next boot when ready.').waitFor();
  await activate.click();
  await page.getByText(/A different app slot is selected/).waitFor();
  await page.getByText('Selected release: 3', {exact: true}).waitFor();
  assert.equal(await bootSlot.locator('strong').textContent(), 'Unknown');
  await checkFirmware.click();
  await bootSlot.getByText('ota_1', {exact: true}).waitFor();
  assert.equal(await runningSlot.locator('strong').textContent(), 'ota_0');
  bootSelected = false;
  recoveryReady = false;
  await checkFirmware.click();
  await page.getByText('Recovery firmware unavailable. Profile saves are paused.').waitFor();
  await page.getByText('Update unconfirmed. Running 2 in ota_0, expected 3 in ota_1.').waitFor();
  runningRelease = 3;
  await checkFirmware.click();
  assert.equal(await page.getByText('Release 3 is running and confirmed in ota_1.').count(),0);
  reportSlots = false;
  await checkFirmware.click();
  assert.equal(await page.getByText('Release 3 is running and confirmed in ota_1.').count(),0);
  reportSlots = true;
  reportedRunningSlot = 'ota_1';
  recoveryReady = true;
  assert.deepEqual(await page.evaluate(()=>sessionStorage.getItem('advatek-update-expectation')),'3:ota_1');
  await reloadAfterReads();
  await page.locator('#admin-login').fill(passcode);
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  await page.getByRole('button',{name:'Firmware update',exact:true}).click();
  await checkFirmware.click();
  await page.getByText('Release 3 is running and confirmed in ota_1.').waitFor();
  await page.getByRole('button', {name: 'Backup', exact: true}).click();
  const backupRequests = requests.length;
  const downloadPending = page.waitForEvent('download');
  await page.getByRole('button', {name: 'Export configuration'}).click();
  const download = await downloadPending;
  assert.equal(download.suggestedFilename(), 'advatek-panel-configuration.json');
  const exported = await readFile(await download.path(), 'utf8');
  const {revision: savedRevision, ...settings} = profile;
  assert.deepEqual(JSON.parse(exported), {format: 'pixlite-gateway-config', version: 1,
    device: {boardId: 'portworld-yc-sm43p-395hsd'}, settings});
  const importButton = page.getByRole('button', {name: 'Import to draft'});
  const chooseBackup = async (data: unknown) => {
    const pending = page.waitForEvent('filechooser');
    await importButton.click();
    await (await pending).setFiles({name: 'backup.json', mimeType: 'application/json', buffer: Buffer.from(JSON.stringify(data))});
  };
  await chooseBackup({format: 'offline-mock', version: 1, settings});
  await page.getByText('The file is not a valid installed Touch Panel backup.').waitFor();
  await chooseBackup({format: 'pixlite-gateway-config', version: 1, device: {boardId: 'sonoff-dongle-m-mg24'}, settings});
  await page.getByText('The file is not a valid installed Touch Panel backup.').waitFor();
  backupRestore = {...profile, brightness: 45, controllers: profile.controllers.slice(0, -1)};
  await chooseBackup({format: 'advatek-touch-panel-profile', version: 1, settings});
  await page.getByText('The file is not a valid installed Touch Panel backup.').waitFor();
  assert.equal(requests.length, backupRequests);
  await chooseBackup({format: 'pixlite-gateway-config', version: 1, device: {boardId: 'portworld-yc-sm43p-395hsd'},
    settings: {...settings, revision: 1, brightness: 45, controllers: backupRestore.controllers, code: 'ignored'}});
  await page.getByText('Imported to draft. Save changes to apply it to the panel.').waitFor();
  assert.equal(await importButton.isDisabled(), true);
  assert.equal(requests.length, backupRequests);
  const restored = page.waitForResponse(response => response.url() === origin + '/api/profile' &&
    response.request().method() === 'PUT' && response.ok());
  await page.getByRole('button', {name: 'Save changes', exact: true}).first().click();
  await restored;
  assert.equal(profile.revision, savedRevision + 1);
  assert.equal(profile.brightness, 45);
  assert.deepEqual(requests.slice(backupRequests), [['PUT', '/api/profile']]);
  await page.getByRole('button', {name: 'Network', exact: true}).click();
  const networkRequests = requests.length;
  const readEthernet = page.getByRole('button', {name: 'Read Ethernet status'});
  await readEthernet.click();
  await page.getByText('169.254.42.10', {exact: true}).waitFor();
  await page.getByText('255.255.0.0', {exact: true}).waitFor();
  assert.equal(await page.getByText(/The active address differs from the configured HTTPS origin/).count(), 0);
  ethernetSnapshot = {link: 'down', ipv4: null, netmask: null, gateway: null, matchesHttpsOrigin: null};
  await readEthernet.click();
  await page.getByText('Ethernet link down.', {exact: true}).waitFor();
  assert.equal(await page.getByText('169.254.42.10', {exact: true}).count(), 0);
  ethernetSnapshot = {...ethernetSnapshot, ipv4: '169.254.42.10'};
  await readEthernet.click();
  await page.getByText('Ethernet status unavailable.', {exact: true}).waitFor();
  assert.deepEqual(requests.slice(networkRequests), Array.from({length: 3}, () => ['GET', '/api/network']));
  const clockButton = page.getByRole('button', {name: 'Set panel clock from this computer'});
  assert.equal(await clockButton.count(), 0);
  ethernetSnapshot = {link: 'up', ipv4: '169.254.42.10', netmask: '255.255.0.0', gateway: null,
    matchesHttpsOrigin: true, clockReady: false};
  await readEthernet.click();
  await clockButton.waitFor();
  assert.deepEqual(requests.at(-1), ['GET', '/api/network']);
  await clockButton.click();
  await clockButton.waitFor();
  assert.equal(clockSets,1);
  assert.deepEqual(requests.slice(-2), [['PUT', '/api/clock'], ['GET', '/api/network']]);
  await clockButton.click();await clockButton.waitFor();
  assert.equal(clockSets,2,'A ready clock can be updated again');
  assert.deepEqual(requests.slice(-4), [['PUT', '/api/clock'], ['GET', '/api/network'],['PUT', '/api/clock'], ['GET', '/api/network']]);
  const savedEthernet = {mode: 'static', ipv4: '192.0.2.10', netmask: '255.255.255.0', gateway: '192.0.2.1', dns: null};
  ethernetSnapshot = {...ethernetSnapshot, activeMode: 'automatic', phase: 'trial', clockReady: false, saved: savedEthernet};
  await readEthernet.click();
  await page.getByRole('heading', {name: 'Saved for startup'}).waitFor();
  await page.getByText('192.0.2.10', {exact: true}).waitFor();
  await page.getByText('Ethernet trial active. Confirm or roll back on the panel.', {exact: true}).waitFor();
  assert.equal(await page.getByText('169.254.42.10', {exact: true}).count(), 1);
  assert.equal(await clockButton.count(), 0);
  ethernetSnapshot = {link: 'down', ipv4: null, netmask: null, gateway: null,
    matchesHttpsOrigin: null, activeMode: null, phase: 'idle', clockReady: false, saved: savedEthernet};
  await readEthernet.click();
  await page.getByText('Ethernet link down.', {exact: true}).waitFor();
  assert.equal(await page.getByText('192.0.2.10', {exact: true}).count(), 1);
  assert.equal(await page.getByText('169.254.42.10', {exact: true}).count(), 0);
  ethernetSnapshot = {...ethernetSnapshot, phase: 'storage-unknown', saved: null};
  await readEthernet.click();
  await page.getByText('The panel could not verify its saved Ethernet settings.', {exact: true}).waitFor();
  assert.equal(await page.getByText('192.0.2.10', {exact: true}).count(), 0);
  assert.equal(await clockButton.count(), 0);
  backupRestore = undefined;
  const colourRequests = requests.length;
  await page.getByRole('button', {name: 'Display', exact: true}).first().click();
  await page.locator('[data-colour-page]').setChecked(false);
  assert.equal(requests.length, colourRequests);
  expectedColourPage = false;
  let colourSaved = page.waitForResponse(response => response.url().endsWith('/api/profile') && response.request().method() === 'PUT' && response.ok());
  await page.locator('button[data-action="save"]:visible').first().click();
  await colourSaved;
  expectedColourPage = undefined;
  assert.equal(profile.colourPageEnabled, false);
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  const whiteRole = page.locator(`[data-panel-white-order="${manual.mac}"]`);
  await whiteRole.selectOption('cool-warm');
  assert.equal(requests.length, colourRequests + 1);
  expectedWhiteOrder = 'cool-warm';
  colourSaved = page.waitForResponse(response => response.url().endsWith('/api/profile') && response.request().method() === 'PUT' && response.ok());
  await page.locator('button[data-action="save"]:visible').first().click();
  await colourSaved;
  expectedWhiteOrder = undefined;
  assert.equal(profile.controllers.find(controller => controller.mac === manual.mac)?.whiteOrder, 'cool-warm');
  assert.deepEqual(requests.slice(colourRequests), [['PUT', '/api/profile'], ['PUT', '/api/profile']]);
  await reloadAfterReads();
  await page.locator('#admin-login').fill(passcode);
  await page.locator('[data-action="admin-login"]').click();
  await page.locator('body[data-authorized="true"]').waitFor();
  await page.getByRole('button', {name: 'Display', exact: true}).first().click();
  assert.equal(await page.locator('[data-colour-page]').isChecked(), false);
  await page.getByRole('button', {name: 'PixLites', exact: true}).first().click();
  assert.equal(await page.locator(`[data-panel-white-order="${manual.mac}"]`).inputValue(), 'cool-warm');
  assert.deepEqual(errors, []);
  assert(automaticReads.length > 0, 'Cue editing attempts automatic catalogue reads');
  console.log('Installed workspace passed setup, credentials, outputs, preview, signed update actions and backup restore.');
} finally {
  await browser.close();
}
