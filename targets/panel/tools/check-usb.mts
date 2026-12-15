// Run the production installer entry points with temporary keys and synthetic
// USB responses. Intercept every request. No real kit, server or USB is needed.
import {strict as assert} from 'node:assert';
import {resolve} from 'node:path';
import {chromium} from 'playwright';
import {build} from 'vite';
import {board,digest,sector} from '../docs-site/usb/install.ts';
import {identitySize,staticParts} from '../docs-site/usb/stock-install.ts';
import {signedFixture} from '../tests/usb-fixture.mts';

const result = await build({
  configFile:resolve('vite.usb.config.mts'), logLevel:'error',
  resolve:{alias:{'esptool-js':resolve('tests/usb-port.ts')}},
  build:{write:false, rollupOptions:{input:['index.html','stock.html'].map(n=>resolve('docs-site/usb',n))}},
});
assert('output' in result);
const files = new Map<string,string|Buffer>();
for (const file of result.output) {
  const body = file.type === 'asset' ? file.source : file.code;
  files.set('/'+file.fileName,typeof body === 'string' ? body : Buffer.from(body));
}
const boot = Buffer.alloc(0x8000,3), table = Buffer.alloc(sector,4);
const old = signedFixture(102), next = signedFixture(103);
files.set('/bootloader.bin',boot);
files.set('/partitions.bin',table);
files.set('/old.bin',old);
files.set('/app.bin',next);
files.set('/release.json',JSON.stringify({
  schema:1,board,bootloader:await digest(boot),partitions:await digest(table),
  signer:await digest(old.subarray(sector+36,sector+812)),
  current:[{release:102,size:old.length,sha256:await digest(old)}],
  app:{release:103,size:next.length,sha256:await digest(next)},
}));
const sums = (count:number) => Array<string>(count).fill('0'.repeat(32));
files.set('/stock.json',JSON.stringify({schema:3,stockMd5:sums(2),finalMd5:sums(2),
  staticMd5:sums(staticParts(boot,table,next).length)}));

const identity = Buffer.alloc(identitySize,1);
const identityHash = await digest(identity);
const origin = 'http://127.0.0.1:50317';
const browser = await chromium.launch({channel:process.argv.includes('--edge') ? 'msedge' : undefined});
try {
  for (const path of ['index.html','stock.html','stock.html?mode=recovery']) {
    const page = await browser.newPage({serviceWorkers:'block'});
    const errors:string[] = [];
    page.on('pageerror',error=>errors.push(error.message));
    page.setDefaultTimeout(5000);
    await page.route('**/*',route=>{
      const url = new URL(route.request().url());
      if (url.origin === origin && url.pathname === '/identity') {
        return route.fulfill({body:identity,headers:{'X-Identity-SHA256':identityHash,'X-Identity-MD5':'0'.repeat(32)}});
      }
      const body = files.get(url.pathname);
      if (url.origin !== origin || body === undefined) return route.abort();
      const contentType = url.pathname.endsWith('.js') ? 'application/javascript' :
        url.pathname.endsWith('.css') ? 'text/css' : url.pathname.endsWith('.html') ? 'text/html' : 'application/octet-stream';
      return route.fulfill({body,contentType});
    });
    for (const loss of ['check','idle']) {
      const url = new URL(path,origin);
      url.searchParams.set('loss',loss);
      await page.goto(url.href);
      const resume = page.locator('#recovery-setup');
      await page.getByText('How much space does recovery use?').click();
      await page.getByText(/two 5 MiB slots/).waitFor();
      if (path === 'stock.html') {
        await resume.waitFor();
        assert.match(await page.innerText('#intro'), /Step 1 of 2/);
      } else if (path.includes('mode=recovery')) {
        await page.getByText(/Step 2 of 2/).waitFor();
        assert(await resume.isHidden());
        assert.equal(await page.innerText('#install'), 'Save firmware copy');
      }
      await page.check('#ready');
      await page.click('#connect');
      if (loss === 'idle') {
        await page.waitForSelector('#install:enabled');
        assert(await resume.isHidden());
        await page.evaluate(()=>window.dispatchEvent(new Event('test-unplug')));
      }
      await page.getByText(/USB disconnected/i).waitFor();
      assert(await page.isDisabled('#install'));
      assert(!await page.isChecked('#ready'));
      assert.equal(await page.locator('html').getAttribute('data-write-attempt'),null);
      if (loss === 'idle') await page.click('#disconnect');
      await page.waitForSelector('#ready:enabled');
      assert(await page.isDisabled('#connect'));
      if (path === 'stock.html') assert(await resume.isVisible());
      assert.deepEqual(errors,[]);
      console.log(path,loss,'passed');
    }
    if (path === 'index.html') {
      for (const [scenario,expected] of [
        ['confirmed',/103 is already installed and confirmed/],
        ['pending',/has not been confirmed/],
        ['damaged',/does not match the approved release/],
        ['lost',/USB disconnected/],
      ] as const) {
        const url = new URL(path,origin);
        url.searchParams.set('recheck',scenario);
        if (scenario === 'lost') url.searchParams.set('loss','check');
        await page.goto(url.href);
        await page.check('#ready');
        await page.click('#connect');
        await page.locator('#status').filter({hasText:expected}).waitFor();
        assert.equal(await page.locator('html').getAttribute('data-write-attempt'),null);
        if (scenario === 'confirmed') {
          await page.locator('#panel-setup').waitFor();
          assert.equal(await page.locator('#install,#connect').count(),0);
          assert.match(await page.innerText('#status'), /No changes made/);
        } else {
          assert(await page.locator('#panel-setup').isHidden());
          assert(await page.isDisabled('#install'));
        }
        assert.deepEqual(errors,[]);
        console.log(path,'recheck',scenario,'passed');
      }
    }
    for (const fixture of ['failure','success']) {
      const url = new URL(path,origin);
      url.searchParams.set('fixture',fixture);
      await page.goto(url.href);
      await page.check('#ready');
      await page.click('#connect');
      await page.click('#install');
      const setup = page.locator('#panel-setup');
      if (fixture === 'failure') {
        await page.getByText(/Installation not verified/).waitFor();
        assert(await setup.isHidden());
        assert(await page.locator('#recovery-setup').isHidden());
      } else if (path === 'stock.html') {
        await page.getByText('Continue to step 2 after restart').waitFor();
        assert(await setup.isHidden());
      } else {
        await setup.waitFor();
        assert.match(await setup.innerText(),/More > Configure in browser/);
        assert.match(await setup.innerText(),/Web access code/);
        assert.equal(await setup.locator('a').getAttribute('href'),'./setup.html');
        await page.goto(new URL('setup.html',origin).href);
        await page.getByRole('heading',{name:'Connect and configure'}).waitFor();
        assert.equal(await page.locator('a[href$=".md"]').count(),0);
      }
      assert.deepEqual(errors,[]);
      console.log(path,fixture,'passed');
    }
    await page.close();
  }
} finally {
  await browser.close();
}
