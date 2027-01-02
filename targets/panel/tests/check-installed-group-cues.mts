import {mime} from '../tools/web-mime.mts';
import {installedFixtureOrigin} from './installed-fixture-origin.ts';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {extname, resolve} from 'node:path';
import {editorEngines} from './editor-engines.ts';
import type {PanelProfileSession} from '../panel-web/cue-profile.ts';
import {decodePanelGroups, type PanelGroup} from '../panel-web/groups.ts';

const origin = installedFixtureOrigin;
for (const {engine,launch} of editorEngines) {
  const browser = await launch();
  try {
    for (const width of [1440, 390]) {
      const context = await browser.newContext({viewport:{width,height:1000},serviceWorkers:'block',reducedMotion:'reduce'});
      try {
        // This fixture reloads during editing. Close the optional panel preview
        // so its independent status poll cannot be aborted mid-navigation in
        // WebKit. The discovery fixture exercises the live preview separately.
        await context.addInitScript(()=>sessionStorage.setItem('advatek-panel-preview','false'));
        const page = await context.newPage(); page.setDefaultTimeout(10000);
        const errors: string[] = [], unexpected: string[] = [];
        page.on('pageerror', error => errors.push(error.message));
        let saves = 0;
        const catalogueReads:string[]=[];
        let profile:PanelProfileSession['profile'] & {groups:PanelGroup[]} = {schemaVersion:13,revision:1,homePage:0,brightness:85,idleMinutes:5,
          wakeEnabled:true,wakeTitle:'Touch to wake',powerPageEnabled:true,colourPageEnabled:true,
          controllers:[{mac:'02ABCDEF0001',ip:'192.0.2.44',model:'PixLite Mk3',whiteOrder:'unassigned'},
            {mac:'02ABCDEF0002',ip:'192.0.2.45',model:'PixLite Mk3',whiteOrder:'unassigned'}],
          groups:[{id:'lobby',name:'Lobby',members:['02ABCDEF0001','02ABCDEF0002']}],
          pages:[{id:'main',name:'Main',cues:[{id:'cue-0000000000000001',label:'Lobby scene',visible:true,
            icon:'play',accent:'#F15A2C',accentMode:'theme',playback:null,
            groupPlayback:{group:'lobby',kind:'file',loop:true,mediaType:'scene',colour:null,
              files:[{mac:'02ABCDEF0001',file:'Lobby.scn'},{mac:'02ABCDEF0002',file:'Bar.scn'}]}},
            {id:'welcome',label:'Welcome',visible:true,icon:'play',accent:'#F15A2C',accentMode:'theme',playback:null,groupPlayback:null}]}]};
        await context.route('**/*', async route => {
          const request = route.request(), url = new URL(request.url());
          assert.equal(url.origin, origin);
          if(url.pathname==='/api/interface-accent'&&request.method()==='GET')return route.fulfill({body:'#F15A2C',contentType:'text/plain'});
          if(url.pathname==='/api/web-logo'&&request.method()==='GET')return route.fulfill({body:Buffer.from([80,76,71,1,...Array(12).fill(0)]),contentType:'application/octet-stream'});
          if (url.pathname === '/api/profile') {
            assert.equal(request.headers().authorization, 'Basic '+btoa('admin:02ABCDEF1234'));
            if (request.method() === 'GET') return route.fulfill({json:profile});
            assert.equal(request.method(),'PUT');
            const body = request.postDataJSON() as typeof profile;
            assert.equal(body.schemaVersion,13); assert.equal(body.revision,profile.revision);
            assert.deepEqual(body.controllers,profile.controllers);

            assert.deepEqual(decodePanelGroups(body.groups,body.controllers),body.groups);
            ++saves; profile={...body,revision:body.revision+1};
            return route.fulfill({json:profile});
          }
          if (url.pathname === '/api/observations') return route.fulfill({status:503,body:'Synthetic snapshot unavailable'});
          if(url.pathname==='/api/controllers/verify'&&request.method()==='POST'){
            const headers=request.headers(),mac=headers['x-advatek-controller'];
            assert.equal(headers.authorization,'Basic '+btoa('admin:02ABCDEF1234'));
            assert.equal(headers['x-advatek-profile'],'1');
            assert.equal(headers['x-advatek-revision'],String(profile.revision));
            assert.equal(headers['x-advatek-native-playback'],undefined);
            assert(profile.controllers.some(controller=>controller.mac===mac));
            catalogueReads.push(mac);
            return route.fulfill({json:{apiMinor:9,catalogue:'complete',files:[{name:'Lobby.scn',size:32,visible:true},{name:'Bar.scn',size:32,visible:true}],status:null,playbackEnabled:false}});
          }
          if (url.pathname.startsWith('/api/')) {unexpected.push(url.pathname); return route.abort();}
          const path = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
          assert(!path.includes('..'));
          return route.fulfill({body:await readFile(resolve(process.env.ADVATEK_UI_ASSET_DIR??'dist/device',path)),contentType:
            mime[extname(path)] ?? 'text/plain'});
        });
        const signIn = async () => {
          await page.locator('#admin-login').fill('02ABCDEF1234');
          await page.locator('[data-action="admin-login"]').click();
          await page.locator('body[data-authorized="true"]').waitFor();
          await page.getByRole('button',{name:'Groups',exact:true}).click();
        };
        await page.goto(origin); await signIn();
        await page.locator('[data-action="installed-group-remove"]').click();
        await page.getByText('Change cues that use this group before removing it.',{exact:true}).waitFor();
        assert.equal(await page.locator('[data-installed-group-name]').count(),1);
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
        await page.locator('[data-action="select-cue"][data-id="cue-0000000000000001"]').click();
        assert.equal(await page.locator('[data-action="select-cue"]').first().locator('small').innerText(),'Lobby · Scene');
        assert.equal(await page.locator('[data-action="select-cue"][data-id="welcome"] small').innerText(),'Unassigned playback');
        const target=page.locator('[data-field="profile-playback-controller"]');
        assert.equal(await target.inputValue(),'group:lobby');
        assert.equal(await page.locator('[data-member-mac="02ABCDEF0001"]').inputValue(),'Lobby.scn');
        assert.equal(await page.locator('[data-member-mac="02ABCDEF0002"]').inputValue(),'Bar.scn');
        await page.locator('[data-field="cue-label"]').fill('Venue scene');
        const save=async()=>{
          const response=page.waitForResponse(response=>response.url()===origin+'/api/profile' && response.request().method()==='PUT');
          await page.locator('[data-action="save"]:visible').first().click();
          assert((await response).ok());
          await page.waitForFunction(()=>{
            const editor=document.querySelector<HTMLElement>('[data-section]');
            return editor&&!editor.inert&&[...document.querySelectorAll<HTMLButtonElement>('[data-action="save"]')]
              .some(button=>button.getClientRects().length>0&&button.disabled);
          });
        };
        await save();
        assert.equal(saves,1); assert.equal(profile.pages[0].cues[0].groupPlayback?.files?.[1].file,'Bar.scn');
        await page.locator('[data-field="profile-playback-group-kind"]').selectOption('blank');
        assert.equal(saves,1); await save();
        assert.equal(profile.pages[0].cues[0].groupPlayback?.kind,'blank');
        assert.equal(profile.pages[0].cues[0].groupPlayback?.files,null);
        // Wait for post-save and discard catalogue checks on every navigation.
        // WebKit reports interrupted requests as access control failures.
        const reload=async()=>{
          // Load state may already be idle before a later save. Wait for
          // the editor to finish all queued controller verifications too.
          await page.waitForFunction(()=>!document.querySelector('[data-pixlite-password]:disabled'));
          await page.waitForLoadState('networkidle');
          await page.reload(); await signIn();
        };
        await reload();
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
        await page.locator('[data-action="select-cue"][data-id="cue-0000000000000001"]').click();
        assert.equal(await page.locator('[data-field="profile-playback-group-kind"]').inputValue(),'blank');
        await page.locator('[data-field="profile-playback-group-kind"]').selectOption('file');
        assert.equal(await page.locator('[data-member-mac="02ABCDEF0001"]').inputValue(),'');
        await page.locator('[data-action="discard"]:visible').first().click();
        assert.equal(await page.locator('[data-field="profile-playback-group-kind"]').inputValue(),'blank');
        assert.equal(saves,2); assert.deepEqual(errors,[]); assert.deepEqual(unexpected,[]);
        assert(catalogueReads.length>=2&&catalogueReads.length<=6);
        assert(profile.controllers.every(controller=>catalogueReads.includes(controller.mac)));
        // A second saved PixLite can be added from a cue. Never propagate
        // the original filename to a different controller or edit its group.
        const first='02ABCDEF0001', second='02ABCDEF0002', third='02ABCDEF0003', fourth='02ABCDEF0004';
        const welcome=page.locator('[data-action="select-cue"][data-id="welcome"]');
        const add=page.locator('[data-field="profile-playback-add"]');
        const assign=async (mac:string)=>{
          await welcome.click();
          await target.selectOption(first);
          await page.locator('[data-field="profile-playback-file"]').selectOption('Lobby.scn');
          await page.locator('[data-field="profile-playback-repeat"]').selectOption('once');
          assert.equal(await add.locator('option[value="'+first+'"]').count(),0);
          await add.selectOption(mac);
          assert.equal(await page.locator('[data-member-mac="'+first+'"]').inputValue(),'Lobby.scn');
          for (const member of mac==='all' ? [second,third,fourth] : [mac])
            assert.equal(await page.locator('[data-member-mac="'+member+'"]').inputValue(),'');
          assert.equal(await page.locator('[data-field="profile-playback-group-repeat"]').inputValue(),'once');
        };
        await assign(second);
        assert.equal(await target.inputValue(),'group:lobby');
        assert.equal(await page.locator('[data-installed-group-name]').count(),0);
        assert.equal(saves,2);
        await page.locator('[data-action="discard"]:visible').first().click();
        profile.controllers.push({mac:third,ip:'192.0.2.46',model:'PixLite Mk3',whiteOrder:'unassigned'},
          {mac:fourth,ip:'192.0.2.47',model:'PixLite Mk3',whiteOrder:'unassigned'});
        await reload();
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();
        const savedGroupCue=page.locator('[data-action="select-cue"][data-id="cue-0000000000000001"]');
        await savedGroupCue.click();
        const kind=page.locator('[data-field="profile-playback-group-kind"]');
        await kind.selectOption('colour');
        assert.equal(await add.count(),0);
        await kind.selectOption('live');
        await add.selectOption(third);
        assert.equal(await kind.inputValue(),'live');
        assert.equal(await page.locator('[data-member-mac]').count(),0);
        await page.locator('[data-action="discard"]:visible').first().click();
        await assign('all');
        assert.equal(await page.locator('[data-member-mac]').count(),4);
        assert.equal(saves,2);
        await page.locator('[data-action="discard"]:visible').first().click();
        await assign(third);
        await page.locator('[data-member-mac="'+third+'"]').selectOption('Bar.scn');
        await page.locator('[data-installed-group-name]:enabled').fill('Doors');
        assert.equal(saves,2);
        await save();
        assert.deepEqual(profile.groups[0],{id:'lobby',name:'Lobby',members:[first,second]});
        assert.equal(profile.groups[1].name,'Doors');
        assert.deepEqual(profile.groups[1].members,[first,third]);
        assert.equal(profile.pages[0].cues[0].groupPlayback?.kind,'blank');
        await reload();
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();await welcome.click();
        assert.equal(await target.inputValue(),'group:'+profile.groups[1].id);
        assert.equal(await page.locator('[data-member-mac="'+third+'"]').inputValue(),'Bar.scn');
        assert.equal(await page.locator('[data-member-mac="'+first+'"]').inputValue(),'Lobby.scn');
        assert.equal(saves,3);assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);
        // Changing scope must retain only the exact matching rows. Never
        // take the first file in another PixLite's catalogue.
        await target.selectOption('group:lobby');
        assert.equal(await page.locator('[data-member-mac="'+first+'"]').inputValue(),'Lobby.scn');
        assert.equal(await page.locator('[data-member-mac="'+second+'"]').inputValue(),'');
        await target.selectOption(first);
        assert.equal(await page.locator('[data-field="profile-playback-file"]').inputValue(),'Lobby.scn');
        assert.equal(await page.locator('[data-field="profile-playback-repeat"]').inputValue(),'once');
        await page.locator('[data-action="discard"]:visible').first().click();
        // Extend the saved pair without changing the pair itself. A new
        // draft already has membership checkboxes, so offer one way to add.
        await welcome.click();
        await target.selectOption(second);
        assert.equal(await page.locator('[data-field="profile-playback-file"]').inputValue(),'');
        await page.locator('[data-action="discard"]:visible').first().click();
        await welcome.click();
        const originals=structuredClone(profile.groups);
        await add.selectOption(second);
        assert.equal(await add.count(),0);
        const fileFor=(mac:string)=>page.locator('[data-member-mac="'+mac+'"]');
        assert.equal(await fileFor(second).inputValue(),'');
        assert.equal(await fileFor(first).inputValue(),'Lobby.scn');
        assert.equal(await fileFor(third).inputValue(),'Bar.scn');
        await fileFor(second).selectOption('Bar.scn');
        await page.locator('[data-installed-group-name]:enabled').fill('All rooms');
        await page.locator('[data-installed-group-member][value="'+fourth+'"]').check();
        assert.equal(await fileFor(fourth).inputValue(),'');
        await fileFor(fourth).selectOption('Lobby.scn');
        assert.equal(await page.locator('[data-field="profile-playback-group-repeat"]').inputValue(),'once');
        assert.equal(saves,3);
        await save();
        assert.deepEqual(profile.groups.slice(0,2), originals);
        assert.equal(profile.groups.length,3);
        assert.deepEqual(profile.groups[2].members,[first,second,third,fourth]);
        assert.equal(profile.groups[2].name,'All rooms');
        assert.deepEqual(profile.pages[0].cues[1].groupPlayback?.files?.map(r=>r.file),
          ['Lobby.scn','Bar.scn','Bar.scn','Lobby.scn']);
        for (let i=3;i<8;i++) profile.groups.push({id:'zone-'+i,name:'Zone '+i,members:[third]});
        await reload();
        await page.getByRole('navigation', {name: 'Configuration', exact: true}).getByRole('button', {name: 'Cues', exact: true}).click();await welcome.click();
        // The saved four-controller cue survives reload. Selecting a
        // member retains that controller's file, even at the group limit.
        await target.selectOption(second);
        assert.equal(await page.locator('[data-field="profile-playback-file"]').inputValue(),'Bar.scn');
        assert.deepEqual(await add.locator('option').evaluateAll(nodes=>nodes.map(node=>(node as HTMLOptionElement).value)),['',first,'all']);
        await add.selectOption('all');
        assert.equal(await target.inputValue(),'group:'+profile.groups[2].id);
        assert.equal(await fileFor(second).inputValue(),'Bar.scn');
        assert.equal(await fileFor(first).inputValue(),'');
        await target.selectOption(second);
        await add.selectOption(first);
        assert.equal(await target.inputValue(),'group:lobby');
        assert.equal(profile.groups.length,8);
        assert.equal(saves,4);assert.deepEqual(errors,[]);assert.deepEqual(unexpected,[]);
        console.log(engine,width,'four targets, group reuse at capacity, modes, row identity, reload and isolation passed');
      } finally {await context.close();}
    }
  } finally {await browser.close();}
}
