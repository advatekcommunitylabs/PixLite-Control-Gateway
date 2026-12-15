import assert from 'node:assert/strict';
import {mkdir, readFile, writeFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {chromium, firefox, webkit, type Page} from 'playwright';
import model from '../mock/model.ts';

const output = resolve('.local/installed-network-' + Date.now());
await mkdir(output);
const original = 'http://192.0.2.10', candidateOrigin = 'http://192.0.2.55';
const token = '0123456789abcdef0123456789abcdef';
for (const [engine, launcher] of Object.entries({chromium, firefox, webkit})) {
  const browser = await launcher.launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport: {width, height: 1000}, reducedMotion: 'reduce', serviceWorkers: 'block'});
      const errors: string[] = [], unexpected: string[] = [];
      context.on('page', page => {page.setDefaultTimeout(10000); page.on('pageerror', error => errors.push(error.message));});
      const profile = {schemaVersion: 11, revision: 1, homePage: 0, brightness: 85, idleMinutes: 5,
        wakeEnabled: true, wakeTitle: 'Touch to wake', powerPageEnabled: false, colourPageEnabled: false,
        controllers: [{mac: '02ABCDEF0001', ip: '192.0.2.44', model: 'PixLite Mk3', whiteOrder: 'unassigned'}],
        pages: model.defaults().pages.map(page => ({id: page.id, name: page.name, cues: page.cues.map(cue => ({
          id: cue.id, label: cue.label, visible: true, playback: null,
          icon: cue.icon, accent: cue.accent, accentMode: cue.accentMode ?? (cue.accent === '#F15A2C' ? 'theme' : 'fixed'),
        }))})),
      };
      const automatic = {mode: 'automatic', ipv4: null, netmask: null, gateway: null, dns: null} as const;
      const staticSettings = {mode: 'static' as const, ipv4: '192.0.2.55', netmask: '255.255.255.0', gateway: null, dns: null};
      let saved: typeof automatic | typeof staticSettings = automatic;
      let candidateSettings = staticSettings, expectedApply = staticSettings, activeToken = token, remaining = 120000, restores = 0, trialRevision = 1;
      let state = 'none', activeIp = '192.0.2.10', applies = 0, keeps = 0, reads = 0, rejectApply = false, malformed = false, authRejected = false;
      let adar = {available: true, enabled: false, name: 'Advatek Touch Panel', epoch: 1}, adarSaves = 0, rejectAdar = false;
      await context.route('**/*', async route => {
        const request = route.request(), url = new URL(request.url());
        if (![original, candidateOrigin].includes(url.origin)) {unexpected.push(request.url()); return route.abort();}
        if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
        if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
        if (url.pathname === '/api/profile' && request.method() === 'GET') return route.fulfill({json: profile});
        if (url.pathname === '/api/observations') return route.fulfill({status: 503, body: 'Synthetic snapshots unavailable'});
        if (url.pathname === '/api/adar') {
          assert.equal(request.headers().authorization, 'Basic ' + Buffer.from('admin:123456').toString('base64'));
          if (request.method() === 'GET') return route.fulfill({json: adar});
          assert.equal(request.method(), 'PUT'); ++adarSaves;
          const change = request.postDataJSON();
          assert.deepEqual(Object.keys(change).sort(), ['enabled', 'epoch', 'name']);
          assert.equal(change.epoch, adar.epoch); assert.equal(typeof change.enabled, 'boolean');
          assert.equal(change.name, 'Lobby panel');
          if (rejectAdar) return route.fulfill({status: 409, body: 'Synthetic busy'});
          adar = {...adar, enabled: change.enabled, name: change.name, epoch: adar.epoch + 1};
          return route.fulfill({json: adar});
        }
        if (url.pathname === '/api/network') {
          assert.equal(request.method(), 'GET');
          if (authRejected) return route.fulfill({status: 401, body: 'Synthetic invalidated session'});
          ++reads;
          if (url.hostname !== activeIp) return route.abort();
          return route.fulfill({json: {link: 'up', ipv4: activeIp, netmask: '255.255.255.0', gateway: null,
            matchesHttpsOrigin: false, clockReady: true, activeMode: state === 'none' ? 'automatic' : 'static',
            phase: state === 'trial' ? 'trial' : 'idle', editable: true, adarControl: true, profileRevision: profile.revision, saved}});
        }
        if (url.pathname === '/api/network/change') {
          assert.equal(request.headers().authorization, 'Basic ' + Buffer.from('admin:123456').toString('base64'));
          assert.equal(request.headers()['x-advatek-profile'], '1');
          if (request.method() === 'GET') return route.fulfill({json: state === 'none' ? {state} :
            {state: malformed ? ['trial'] : state, token: activeToken, revision: trialRevision, remainingMs: state === 'trial' ? remaining : 0, candidate: candidateSettings}});
          assert.equal(request.method(), 'POST');
          const command: unknown = request.postDataJSON();
          assert(command && typeof command === 'object' && 'operation' in command);
          if (command.operation === 'apply') {
            ++applies;
            if (rejectApply) return route.fulfill({status: 409, body: 'Synthetic busy refusal'});
            assert.deepEqual(command, {operation: 'apply', revision: profile.revision, settings: expectedApply});
            candidateSettings = expectedApply; trialRevision = profile.revision;
            activeToken = applies === 1 ? token : 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa';
            await route.fulfill({status: 202, json: {token: activeToken}});
            activeIp = '192.0.2.55'; state = 'trial';
            return;
          }
          if (command.operation === 'restore') {
            assert.deepEqual(command, {operation: 'restore', revision: trialRevision, token: activeToken});
            ++restores; state = 'restored';
            return route.fulfill({status: 202, json: {token: activeToken}});
          }
          assert.deepEqual(command, {operation: 'keep', revision: trialRevision, token: activeToken});
          assert.equal(url.origin, candidateOrigin);
          ++keeps; saved = staticSettings; state = 'kept';
          return route.fulfill({status: 202, json: {token: activeToken}});
        }
        if (url.pathname.startsWith('/api/')) {unexpected.push(url.pathname); return route.abort();}
        const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
        assert(!path.includes('..'));
        return route.fulfill({body: await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device', path)), contentType:
          ({'.html':'text/html','.css':'text/css','.js':'text/javascript','.webp':'image/webp'} as Record<string,string>)[extname(path)] ?? 'text/plain'});
      });
      const signIn = async (page: Page) => {
        assert.equal(await page.locator('#admin-login').inputValue(), '');
        await page.locator('#admin-login').fill('123456');
        await page.locator('[data-action="admin-login"]').click();
        await page.locator('body[data-authorized="true"]').waitFor();
        await page.getByRole('button', {name: 'Network', exact: true}).click();
      };
      const read = async (page: Page) => {
        await page.locator('[data-action="installed-network-read"]').click();
        await page.getByRole('heading', {name: 'Saved for startup', exact: true}).waitFor();
      };
      try {
        const page = await context.newPage();
        await page.goto(original);
        await signIn(page); await read(page);
        const discoveryToggle = page.locator('[data-installed-adar="enabled"]');
        assert.equal(await discoveryToggle.isChecked(), false);
        await discoveryToggle.check();
        await page.locator('[data-installed-adar="name"]').fill('Lobby panel');
        assert.equal(adarSaves, 0);
        await page.locator('[data-action="installed-adar-save"]').click();
        await page.getByText('ADAR discovery settings saved.', {exact: true}).waitFor();
        assert.equal(adarSaves, 1); assert.equal(adar.enabled, true);
        await read(page); assert.equal(await discoveryToggle.isChecked(), true);
        await discoveryToggle.uncheck(); rejectAdar = true;
        await page.locator('[data-action="installed-adar-save"]').click();
        await page.getByText('ADAR change unconfirmed. Read Ethernet status before trying again.', {exact: true}).waitFor();
        assert.equal(adarSaves, 2); assert.equal(adar.enabled, true);
        assert.equal(await page.locator('[data-action="installed-adar-save"]').isDisabled(), true);
        await page.locator('[data-action="installed-adar-save"]').dispatchEvent('click'); assert.equal(adarSaves, 2);
        rejectAdar = false; await read(page);
        await page.locator('[data-action="installed-adar-save"]').click();
        await page.getByText('ADAR discovery settings saved.', {exact: true}).waitFor();
        assert.equal(adarSaves, 3); assert.equal(adar.enabled, false);
        await read(page); assert.equal(await discoveryToggle.isChecked(), false);
        await page.locator('[data-installed-network="mode"]').selectOption('static');
        await page.locator('[data-installed-network="ipv4"]').fill('192.0.2.55');
        assert.equal(applies, 0); assert.equal(keeps, 0);
        const beforeReads = reads;
        await page.locator('[data-installed-network="netmask"]').fill('255.0.255.0');
        await page.locator('[data-action="installed-network-apply"]').click();
        await page.getByRole('alert').filter({hasText: 'Subnet mask'}).waitFor();
        assert.equal(applies, 0); assert.equal(reads, beforeReads);
        await page.locator('[data-installed-network="netmask"]').fill('255.255.255.0');
        await page.locator('[data-action="installed-network-apply"]').click();
        const link = page.getByRole('link', {name: 'Open candidate address', exact: true});
        await link.waitFor();
        assert.equal(applies, 1); assert.equal(keeps, 0);
        assert.equal(await link.getAttribute('href'), candidateOrigin + '/');
        assert.equal(await link.getAttribute('rel'), 'noopener noreferrer');
        const popup = context.waitForEvent('page');
        await link.click();
        const next = await popup;
        await next.waitForLoadState();
        await signIn(next); await read(next);
        const keep = next.locator('[data-action="installed-network-keep"]');
        await keep.waitFor(); assert.equal(await keep.isEnabled(), true);
        await next.getByText('Candidate settings', {exact: true}).waitFor();
        await next.screenshot({path: resolve(output, engine + '-' + width + '-trial.png'), fullPage: true});
        malformed = true;
        await next.locator('[data-action="installed-network-read"]').click();
        await next.getByText('Ethernet status unavailable.', {exact: true}).waitFor();
        assert.equal(await keep.isDisabled(), true); assert.equal(keeps, 0);
        malformed = false; await read(next);
        assert.equal(await keep.isEnabled(), true);
        await keep.click();
        await next.getByText('Request submitted. Read Ethernet status for the result.', {exact: true}).waitFor();
        assert.equal(keeps, 1);
        assert.equal(await next.getByText('Ethernet settings kept.', {exact: true}).count(), 0);
        await read(next);
        await next.getByText('Ethernet settings kept.', {exact: true}).waitFor();
        assert.equal(await next.locator('[data-installed-network="ipv4"]').inputValue(), staticSettings.ipv4);
        await next.locator('[data-installed-network="ipv4"]').fill('192.0.2.66');
        rejectApply = true;
        await next.locator('[data-action="installed-network-apply"]').click();
        await next.getByRole('alert').filter({hasText: 'result unknown'}).waitFor();
        const apply = next.locator('[data-action="installed-network-apply"]');
        assert.equal(await apply.isDisabled(), true);
        await apply.dispatchEvent('click');
        assert.equal(applies, 2); assert.equal(keeps, 1);
        profile.revision = 2; /* Another client saved the cue profile. Network read binds the fresh revision without replacing this draft. */
        await read(next);
        assert.equal(await apply.isEnabled(), true);
        assert.equal(await next.locator('[data-installed-network="ipv4"]').inputValue(), '192.0.2.66');
        rejectApply = false;
        expectedApply = {...staticSettings, netmask: '255.255.0.0'};
        await next.locator('[data-installed-network="ipv4"]').fill(staticSettings.ipv4);
        await next.locator('[data-installed-network="netmask"]').fill(expectedApply.netmask);
        await apply.click();
        await next.getByText('Request submitted. Read Ethernet status for the result.', {exact: true}).waitFor();
        remaining = 20;
        await read(next);
        await next.waitForFunction(() => document.querySelector<HTMLButtonElement>('[data-action="installed-network-keep"]')?.disabled);
        await next.locator('[data-action="installed-network-restore"]').click();
        await next.getByText('Request submitted. Read Ethernet status for the result.', {exact: true}).waitFor();
        assert.equal(restores, 1); assert.equal(keeps, 1); assert.equal(applies, 3);
        await read(next);
        await next.getByText('Previous Ethernet settings restored.', {exact: true}).waitFor();
        const savedCard = next.getByRole('heading', {name: 'Saved for startup', exact: true}).locator('..').locator('..');
        assert.equal(await savedCard.getByText(staticSettings.netmask, {exact: true}).count(), 1);
        await next.screenshot({path: resolve(output, engine + '-' + width + '-restored.png'), fullPage: true});
        authRejected = true;
        await next.locator('[data-action="installed-network-read"]').click();
        await next.locator('body[data-authorized="false"]').waitFor();
        assert.equal(applies, 3); assert.equal(keeps, 1); assert.equal(restores, 1);
        assert.equal(adarSaves, 3);
        assert.deepEqual(unexpected, []); assert.deepEqual(errors, []);
        console.log(engine + ' ' + width + ': draft-only edits, rejection, reconnect/new sign-in, captured trial, malformed read refusal, explicit Keep, uncertain-command hold, countdown expiry and explicit rollback passed.');
      } catch (error) {
        for (const [index, page] of context.pages().entries()) {
          if (page.isClosed()) continue;
          await writeFile(resolve(output, engine + '-' + width + '-' + index + '-failure.json'), JSON.stringify({
            error: String(error), page: await page.evaluate(() => ({
              url: location.href, ready: document.readyState, authorized: document.body.dataset.authorized,
              disabled: document.querySelector<HTMLInputElement>('#admin-login')?.disabled,
              startup: document.querySelector('[aria-label="Panel starting up"]')?.textContent,
              text: document.body.innerText.slice(0, 6000),
            })), errors, unexpected,
          }, null, 2));
          await page.screenshot({path: resolve(output, engine + '-' + width + '-' + index + '-failure.png'), fullPage: true});
        }
        throw error;
      } finally { await context.close(); }
    }
  } finally { await browser.close(); }
}
console.log('Rendered network fixture evidence: ' + output);
