/* Disposable dist/device origin only. No host snapshot or Simulator code.
   Generated fixture credentials are consumed internally, never returned. */
async () => {
  const checks=[], read=()=>JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1'));
  const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  const wait=async f=>{for(let i=0;i<200;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Embedded SPA timeout');};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='input')=>{const e=document.querySelector(s);e.value=v;e.dispatchEvent(new Event(type,{bubbles:true}));};
  const section=id=>click(`[aria-label="Configuration"] [data-id="${id}"]`);
  await wait(()=>!document.querySelector('[aria-label="Panel starting up"]'));
  check('Embedded build has no host snapshot or Simulator link',!window.TouchMock&&!document.querySelector('[href*="simulator"]'));
  if(document.body.dataset.authorized!=='true') {input('#admin-login',read().initialAdminCode);click('#web-access [data-action="admin-login"]');await wait(()=>document.body.dataset.authorized==='true');}
  click('[aria-label="Configuration"] [data-id="backup"]');click('[data-action="factory-reset"]');click('[data-action="factory-reset-confirm"]');input('#admin-login',read().initialAdminCode);click('#web-access [data-action="admin-login"]');await wait(()=>document.body.dataset.authorized==='true');
  for(const id of [...document.querySelectorAll('[aria-label="Configuration"] button')].map(b=>b.dataset.id)){section(id);check('Embedded route '+id,document.querySelector('[aria-label="Web configuration"]').dataset.section===id&&!document.querySelector('[href*="simulator"]'));}
  check('Navigation follows setup, operation and maintenance workflow',[...document.querySelectorAll('[aria-label="Configuration"] button')].map(b=>b.dataset.id).join(',')==='overview,devices,groups,pages,display,visibility,controls,protection,network,backup,firmware,diagnostics');
  section('devices');if(!read().config.targets.length){click('[data-action="discover"]');click('[data-action="adopt"][data-id="facade"]');click('#workspace-save [data-action="save"]');}
  section('controls');check('Compacted embedded styles retain separate media lists',document.querySelectorAll('[aria-label="Web configuration"] section[aria-label="Scenes"],[aria-label="Web configuration"] section[aria-label="Playlists"]').length===2);
  check('Embedded media labels are extension-free',![...document.querySelectorAll('[aria-label="Web configuration"] [data-action="media-select"]')].some(e=>/\.(pl|scn)\b/.test(e.innerText)));
  section('protection');
  const sceneRule=document.querySelector('[data-media-protection="facade"][data-type="scene"][data-file="Welcome.scn"]');sceneRule.checked=true;sceneRule.dispatchEvent(new Event('change',{bubbles:true}));
  input('[data-media-message="facade"][data-file="Welcome.scn"]','Embedded scene warning');
  const playlistRule=document.querySelector('[data-media-protection="facade"][data-type="playlist"][data-file="Evening.pl"]');playlistRule.checked=true;playlistRule.dispatchEvent(new Event('change',{bubbles:true}));
  input('[data-media-message="facade"][data-file="Evening.pl"]','Embedded playlist warning');click('#workspace-save [data-action="save"]');
  check('Embedded build persists independent file rules',read().config.protection.media.facade.scene['Welcome.scn'].message==='Embedded scene warning'&&read().config.protection.media.facade.playlist['Evening.pl'].message==='Embedded playlist warning');
  section('controls');input('[data-control-target]','facade','change');click('[aria-label="Web configuration"] [data-action="media-select"][data-file="Welcome.scn"]');click('[aria-label="Web configuration"] [data-action="media-play"]');
  check('Embedded scene playback uses the saved file warning',document.querySelector('#web-dialog').open&&document.querySelector('#web-dialog').textContent.includes('Embedded scene warning'));click('#web-dialog [data-action="cancel-protected"]');
  click('[aria-label="Web configuration"] [data-action="media-select"][data-file="Evening.pl"]');click('[aria-label="Web configuration"] [data-action="media-play"]');
  check('Embedded playlist playback uses its separate warning',document.querySelector('#web-dialog').open&&document.querySelector('#web-dialog').textContent.includes('Embedded playlist warning'));click('#web-dialog [data-action="cancel-protected"]');
  section('pages');click('[data-action="add-cue"]');input('[data-field="cue-action"]','colour','change');input('[data-field="cue-label"]','Embedded colour');input('[data-cue-colour]','#2468AC');click('#workspace-save [data-action="save"]');
  check('Embedded SPA saves a colour cue',read().config.pages.some(p=>p.cues.some(q=>q.label==='Embedded colour'&&q.colour.hex==='#2468AC')));
  if(document.body.dataset.preview!=='true')click('[data-action="toggle-preview"]');
  const panel=()=>document.querySelector('[aria-label="480 by 480 touchscreen preview"]');
  check('Compacted panel still has a 480-square logical layout',panel().offsetWidth===480&&panel().offsetHeight===480);
  click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');
  check('Embedded local Admin settings opens correctly',panel().innerText.includes('Configure cues'));
  click('[data-action="local-cues"]');click('[data-action="local-edit"]');input('[data-local-label]','Edited locally');click('[data-action="local-next"]');click('[data-action="local-save"]');
  check('Compacted local editor saves without requiring host tools',read().config.pages.some(p=>p.cues.some(q=>q.label==='Edited locally')));
  click('[data-action="local-home"]');click('[data-action="panel-net-close"]');
  check('Local sign-out also closes this browser session',document.body.dataset.authorized==='false');
  check('Unauthenticated page DOM does not contain the provisioning code',!document.body.textContent.includes(read().initialAdminCode));
  check('Embedded runtime resources stay on the local origin',performance.getEntriesByType('resource').every(r=>new URL(r.name).origin===location.origin));
  input('#admin-login',read().initialAdminCode);click('#web-access [data-action="admin-login"]');await wait(()=>document.body.dataset.authorized==='true');
  const M=window.TouchMockModel,c=M.factoryDefaults();c.targets=[M.defaults().targets[1]];
  const upload=new DataTransfer();upload.items.add(new File([JSON.stringify(M.backup(c,read().network))],'input-only.json',{type:'application/json'}));
  const file=document.querySelector('#import-file');file.files=upload.files;file.dispatchEvent(new Event('change',{bubbles:true}));await wait(()=>document.querySelector('[aria-label="Web configuration"]')?.textContent.includes('Add a cue'));click('#workspace-save [data-action="save"]');
  section('protection');const aux=document.querySelector('[data-command-setting="aux"]');
  check('Embedded Aux policy is disabled for an input-only controller',document.querySelector('[data-protection="aux"]').disabled&&aux.textContent.includes('configured as an input'));
  check('Compacted disabled styling is applied',getComputedStyle(aux.querySelector('h3')).color!==getComputedStyle(document.body).color);
  section('visibility');check('Embedded visibility uses the same applicability guard',document.querySelector('[data-command-visibility="aux"]').disabled);
  section('devices');check('Embedded white-role mapping is disabled for RGB',document.querySelector('[data-white-order="garden"]').disabled);
  click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');click('[data-action="local-language"]');
  const list=()=>document.querySelector('[data-scroll-list="languages"]');
  check('Embedded admin language choices retain SVG flags',list().querySelectorAll('svg').length===3);
  click('[data-language="fr"][data-language-source="panel"]');await wait(()=>document.documentElement.lang==='fr');
  check('Embedded lazy French module changes the shared preference',read().config.display.language==='fr');
  check('Compacted language list scrolls and has one selected tick',getComputedStyle(list()).overflowY==='auto'&&list().querySelectorAll('[aria-checked="true"]').length===1&&list().querySelector('[aria-checked="true"]').dataset.language==='fr');
  check('Embedded French list fits the logical panel',list().parentElement.scrollHeight<=list().parentElement.clientHeight&&list().parentElement.scrollWidth<=list().parentElement.clientWidth);
  check('Embedded language labels are accessible',list().querySelector('[data-language="es"]').getAttribute('aria-label')==='Español (Beta)');
  return {passed:checks.length,checks};
}
