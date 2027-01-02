// Run with Node 24 from the repository root. Serve both packaged pages from
// intercepted requests only. Neither navigation nor history may write to a board.
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import {readFileSync} from 'node:fs'
import {createRequire} from 'node:module'
import {gunzipSync} from 'node:zlib'
import type {ChromiumBrowser} from '../targets/panel/node_modules/playwright/index.d.ts'

const require = createRequire(new URL('../targets/panel/package.json', import.meta.url))
const {chromium} = require('playwright') as typeof import('../targets/panel/node_modules/playwright/index.d.ts')
const header = readFileSync('targets/contact/firmware/AdvatekTrigger/src/web/WebAsset.h','utf8')
const contact = Buffer.from(Array.from(header.matchAll(/0x([\da-f]{2})/gi), m => parseInt(m[1],16)))
const sonoff = execFileSync('python',['-B','-c',
  'from tools.prepare_sonoff import workspace_assets;import sys;sys.stdout.buffer.write(workspace_assets()[0])'])
const browser: ChromiumBrowser = await chromium.launch({channel:'msedge'})
try {
  for (const [name, bytes, links] of [
    ['SONOFF',sonoff,['overview','target','library','input-title','gateway-settings']],
    ['Contact',contact,['status','pixlites','inputs','network']]
  ] as const) {
    for (const width of [320,768,1280]) {
      const page = await browser.newPage({viewport:{width,height:740},serviceWorkers:'block'})
      const errors:string[] = []
      page.setDefaultTimeout(10000)
      page.on('pageerror',e=>errors.push(e.message))
      const origin = 'https://gateway.invalid/'
      await page.route('**/*', async route=>{
        const request = route.request()
        if (!request.url().startsWith(origin) || request.method() !== 'GET') {
          errors.push(request.method()+' '+request.url())
          return route.abort()
        }
        if (request.isNavigationRequest()) return route.fulfill({contentType:'text/html',body:gunzipSync(bytes)})
        if (name === 'Contact') return route.fulfill({status:401,json:{error:'Sign in'}})
        return route.fulfill({json:{session:1,generation:1,revision:1,name:'Fixture',build:'test',result:'Configured',clock:true,profile:null,cues:[]}})
      })
      await page.goto(origin+(name==='SONOFF'?'#inputs':'#status'))
      const current = page.locator('nav [aria-current=location]')
      const active = async (id:string)=>{
        await page.locator('nav a[aria-current=location][href="#'+id+'"]').waitFor()
        assert.equal(await current.count(),1)
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
      }
      if (name==='SONOFF') {
        await active('input-title')
        await page.waitForFunction(()=>document.activeElement?.id==='input-title')
        await page.locator('#progress a[href="#input-title"]').click()
        await page.waitForURL('**/#input-title')
      }
      for (const id of links) {
        const link = page.locator('nav a[href="#'+id+'"]')
        await link.focus()
        await link.press('Enter')
        await active(id)
        await page.waitForFunction(key=>document.activeElement?.id===key,id)
      }
      await page.goBack()
      await active(links[links.length-2])
      await page.goForward()
      await active(links[links.length-1])
      assert.deepEqual(errors,[])
      await page.close()
      console.log(name,width,'keyboard, links and history passed')
    }
  }
} finally {await browser.close()}
