/* Disposable Simulator preview. Complete file-list fixtures emulate polling;
   no hardware, timers standing in for network I/O, or playback commands. */
async () => {
  const checks=[],state=()=>TouchMock.snapshot();let web,failure,channel;
  const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  const wait=async f=>{for(let i=0;i<300;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Scene-list timeout');};
  const click=(s,w=window)=>{const e=w.document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
  const input=(s,v,type='change',w=window)=>{const e=w.document.querySelector(s);e.value=v;e.dispatchEvent(new w.Event(type,{bubbles:true}));};
  const section=(id,w=window)=>click(`[data-action="section"][data-id="${id}"]`,w);
  const toggle=(s,v,w)=>{const e=w.document.querySelector(s);e.checked=v;e.dispatchEvent(new w.Event('change',{bubbles:true}));};
  try {
    await wait(()=>!state().session.boot.active);click('[data-action="reset"]');click('[data-action="reset-confirm"]');
    web=window.open('./index.html','scene-list-test');await wait(()=>web.TouchMock&&!web.TouchMock.snapshot().session.boot.active);
    input('#admin-login','0000','input',web);click('#web-access [data-action="admin-login"]',web);await wait(()=>web.TouchMock.snapshot().admin.authorized);
    const ws=()=>web.TouchMock.snapshot(),q=s=>web.document.querySelector(s),button=file=>`#editor [data-action="media-select"][data-file="${file}"]`;
    channel=new BroadcastChannel('advatek-touch-workspace-v1');
    const poll=edit=>{const values=ws().runtime;edit(values);channel.postMessage({version:1,id:'scene-list-fixture',surface:'simulator',type:'runtime',value:{origin:web.performance.timeOrigin,values,busy:[],lastResult:null,virtual:state().virtual}});};
    const first='W'.repeat(58)+'A.scn',second='W'.repeat(58)+'B.scn';
    poll(r=>{r.facade.catalogue.scene.push(first,second);r.facade.fixtureCatalogue.scene.push(first,second);});await wait(()=>ws().runtime.facade.catalogue.scene.includes(second));
    section('controls',web);input('[data-control-target]','facade','change',web);
    check('All valid names from a completed controller list appear automatically',!!q(button(first))&&!!q(button(second))&&q(button(first)).textContent.includes(first.slice(0,-4)));
    check('Similar long names keep distinct full raw bindings',q(button(first)).dataset.file!==q(button(second)).dataset.file&&new TextEncoder().encode(first).length===63);
    click('#editor [data-action="section"][data-id="visibility"]',web);
    check('Output controls provides a direct visible-media configuration shortcut',q('#editor').dataset.section==='visibility');
    toggle(`[data-media-visibility="facade"][data-file="${first}"]`,false,web);
    check('Hiding a polled name remains draft-only',!ws().saved.visibility.media.facade?.scene?.includes(first)&&ws().draft.visibility.media.facade.scene.includes(first));
    click('#workspace-save [data-action="save"]',web);section('controls',web);input('[data-control-target]','facade','change',web);
    check('A saved hidden scene disappears while its neighbouring long name remains',!q(button(first))&&!!q(button(second)));
    check('Hiding never deletes media on the controller fixture',ws().runtime.facade.catalogue.scene.includes(first)&&!ws().lastResult);
    section('visibility',web);click('[data-action="show-all-media"][data-id="facade"][data-type="scene"]',web);
    check('Show all scenes clears exclusions in draft without silently saving',ws().draft.visibility.media.facade.scene.length===0&&ws().saved.visibility.media.facade.scene.includes(first));
    click('#workspace-save [data-action="save"]',web);section('controls',web);input('[data-control-target]','facade','change',web);
    check('Show all scenes restores the full current controller catalogue',!!q(button(first))&&!!q(button(second)));
    click(button(first),web);check('Selecting a long scene sends no output command',!ws().lastResult&&ws().runtime.facade.mode==='Live');
    if(web.document.body.dataset.preview!=='true')click('[data-action="toggle-preview"]',web);
    click('[data-action="panel-tab"][data-id="intensity"]',web);click('[data-action="control-tab"][data-id="media"]',web);
    check('Panel file labels use a bounded two-line display',web.getComputedStyle(q(`#panel-screen [data-file="${first}"] span`)).webkitLineClamp==='2');
    let displayed=q('#panel-screen .p-media-notice p').textContent;while(q('#panel-screen [data-action="media-notice-page"][data-id="1"]')&&!q('#panel-screen [data-action="media-notice-page"][data-id="1"]').disabled){click('#panel-screen [data-action="media-notice-page"][data-id="1"]',web);displayed+=q('#panel-screen .p-media-notice p').textContent;}
    check('The full selected long name is readable through the existing notice pages',displayed.replace(/\s/g,'').includes(first.slice(0,-4)));
    const panel=q('#panel-screen'),body=q('#panel-screen .p-media');
    check('Long labels keep the fixed panel body and playback button inside 480 pixels',panel.offsetWidth===480&&body.scrollHeight<=body.clientHeight+1&&q('#panel-screen [data-action="media-play"]').getBoundingClientRect().bottom<=panel.getBoundingClientRect().bottom);
    const third='Newly polled evening scene.scn';poll(r=>{r.facade.catalogue.scene.push(third);r.facade.fixtureCatalogue.scene.push(third);});await wait(()=>!!q(button(third)));
    check('New controller scenes join the list without manual cue creation',!!q(button(third))&&ws().saved.pages.length===2&&!ws().saved.pages.some(p=>p.cues.some(c=>Object.values(c.bindings||{}).includes(third))));
    const before=JSON.stringify(ws().saved);poll(r=>{r.facade.catalogue.scene=r.facade.catalogue.scene.filter(f=>f!==first);r.facade.fixtureCatalogue.scene=r.facade.fixtureCatalogue.scene.filter(f=>f!==first);});await wait(()=>!q(button(first)));
    check('Confirmed deletion automatically removes only that scene and clears its selection',!q(button(first))&&!!q(button(second))&&q('#editor [data-action="media-play"]').disabled);
    check('Catalogue updates do not rewrite saved cue layouts or operate outputs',JSON.stringify(ws().saved)===before&&!ws().lastResult);
    poll(r=>{r.facade.online=false;r.facade.offlineSince=web.performance.now();});await wait(()=>!ws().runtime.facade.online);
    check('Disconnect retains the last complete scene list',!!q(button(second))&&!!q(button(third)));
    const b=TouchMockModel.backup(ws().saved,ws().network);check('Current settings remain valid and exportable after catalogue changes',TouchMockModel.validateConfig(b.config).length===0);
  }catch(error){failure=error.message;}
  finally{channel?.close();if(web&&!web.closed)web.close();window.SceneListTestResult={passed:checks.length,checks,...(failure?{error:failure}:{})};}
  return window.SceneListTestResult;
}
