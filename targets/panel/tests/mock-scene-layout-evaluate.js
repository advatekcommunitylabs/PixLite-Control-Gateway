/* Disposable host SPA at a 390 px browser viewport. Run after example fixtures
   are loaded. A completed local catalogue snapshot contains maximum-size names. */
async () => {
  const checks=[],state=()=>TouchMock.snapshot(),q=s=>document.querySelector(s);
  const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
  const wait=async f=>{for(let i=0;i<200;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Scene layout timeout');};
  const click=s=>q(s).click(),input=(s,v,type='change')=>{q(s).value=v;q(s).dispatchEvent(new Event(type,{bubbles:true}));};
  await wait(()=>!state().session.boot.active);
  if(!state().admin.authorized){input('#admin-login',JSON.parse(localStorage.getItem('advatek-touch-offline-mock-v1')).initialAdminCode,'input');click('#web-access [data-action="admin-login"]');await wait(()=>state().admin.authorized);}
  click('[data-action="section"][data-id="controls"]');input('[data-control-target]','facade');
  const file='W'.repeat(59)+'.scn',values=state().runtime;values.facade.catalogue.scene.push(file);values.facade.fixtureCatalogue.scene.push(file);
  const channel=new BroadcastChannel('advatek-touch-workspace-v1');
  try{channel.postMessage({version:1,id:'layout-fixture',surface:'simulator',type:'runtime',value:{origin:performance.timeOrigin,values,busy:[],lastResult:null,virtual:state().virtual}});await wait(()=>q(`#editor [data-file="${file}"]`));}finally{channel.close();}
  const label=q(`#editor [data-file="${file}"] span`),button=label.closest('button');
  check('Narrow SPA has no horizontal overflow',document.documentElement.scrollWidth<=innerWidth);
  check('Web long names wrap without clipping or horizontal button overflow',getComputedStyle(label).overflowWrap==='anywhere'&&button.scrollWidth<=button.clientWidth+1&&label.scrollHeight<=label.clientHeight+1);
  check('Visibility shortcut fits inside its media card',q('#editor [data-id="visibility"]').getBoundingClientRect().right<=innerWidth);
  if(document.body.dataset.preview!=='true')click('[data-action="toggle-preview"]');click('[data-action="panel-tab"][data-id="intensity"]');click('[data-action="control-tab"][data-id="media"]');click(`#panel-screen [data-file="${file}"]`);
  const panel=q('#panel-screen'),body=q('#panel-screen .p-media');
  check('Preview keeps its logical 480 by 480 layout',panel.offsetWidth===480&&panel.offsetHeight===480);
  check('Narrow preview fits the viewport with a fixed non-scrolling control body',panel.getBoundingClientRect().right<=innerWidth+1&&body.scrollHeight<=body.clientHeight+1);
  check('Long-name selection is preview-only',!state().lastResult&&state().runtime.facade.mode==='Live');
  click('[data-action="section"][data-id="visibility"]');const row=q(`[data-media-visibility="facade"][data-file="${file}"]`).closest('label');
  check('Maximum-length names also fit the narrow visibility editor',document.documentElement.scrollWidth<=innerWidth&&row.scrollWidth<=row.clientWidth+1);
  return {passed:checks.length,checks};
}
