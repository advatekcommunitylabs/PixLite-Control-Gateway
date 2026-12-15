/* Disposable host Simulator. AV terminology, localized data states and 480-square fit. */
async()=>{
 const checks=[],q=s=>document.querySelector(s),state=()=>TouchMock.snapshot();
 const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
 const wait=async f=>{for(let i=0;i<300;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Technical locale timeout');};
 const click=s=>{const e=q(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
 const input=(s,v,type='change')=>{const e=q(s);if(!e)throw Error('Missing '+s);e.value=v;e.dispatchEvent(new Event(type,{bubbles:true}));};
 const section=id=>click(`[data-action="section"][data-id="${id}"]`);
 const outputs=()=>JSON.stringify(Object.values(state().runtime).map(r=>[r.mode,r.color,r.media,r.pixels,r.aux,r.pixelsOverride,r.auxOverride]));
 const fit=e=>e.scrollWidth<=e.clientWidth&&e.scrollHeight<=e.clientHeight;
 await wait(()=>!state().session.boot.active);
 for(const locale of ['fr','es']){
  click('[data-action="reset"]');click('[data-action="reset-confirm"]');section('network');input('#admin-login','0000','input');click('[data-action="admin-login"]');await wait(()=>state().admin.authorized);
  const original=outputs(),originalNames=JSON.stringify(state().saved.targets.map(t=>t.name));
  click(`[data-language="${locale}"][data-language-source="header"]`);await wait(()=>document.documentElement.lang===locale);
  check(locale+': translation alone changes no output',outputs()===original&&!state().lastResult);
  check(locale+': device names remain verbatim',JSON.stringify(state().saved.targets.map(t=>t.name))===originalNames);
  for(const id of ['overview','devices','groups','pages','display','visibility','controls','protection','network','backup','firmware','diagnostics']){section(id);check(locale+': full SPA route '+id,!!q('#editor h1')&&q('#editor').dataset.section===id);if(id==='display')check(locale+': idle timer choices are translated',q('[data-field="idle"] option[value="0"]').textContent===(locale==='fr'?'Jamais':'Nunca'));}
  section('display');
  check(locale+': every auto-lock duration is translated',JSON.stringify([...q('[data-lock="autoLock"]').options].map(o=>o.textContent))===JSON.stringify(locale==='fr'?['Jamais','30 secondes','1 minute','2 minutes','5 minutes','15 minutes']:['Nunca','30 segundos','1 minuto','2 minutos','5 minutos','15 minutos']));
  section('devices');
  check(locale+': RGBCCT assignment choices are translated without changing W/X roles',q('[data-white-order="facade"] option[value="warm-cool"]').textContent===(locale==='fr'?'RGBCCT : W chaud, X froid':'RGBCCT: W cálido, X frío')&&q('[data-white-order="facade"] option[value="cool-warm"]').textContent===(locale==='fr'?'RGBCCT : W froid, X chaud':'RGBCCT: W frío, X cálido'));
  click('[data-action="toggle-online"][data-id="facade"]');
  const nativeNow=performance.now.bind(performance);
  try{Object.defineProperty(performance,'now',{configurable:true,value:()=>nativeNow()+4000});await new Promise(r=>setTimeout(r,600));check(locale+': periodic connection updates stay translated',q('[data-connection-status="facade"]').textContent===(locale==='fr'?'Reconnexion':'Reconectando'));section('diagnostics');check(locale+': diagnostics connection summary is translated',q('#editor').textContent.includes(locale==='fr'?'Reconnexion':'Reconectando')&&!q('#editor').textContent.includes('Reconnecting'));section('devices');}finally{delete performance.now;}
  click('[data-action="toggle-online"][data-id="facade"]');await wait(()=>TouchMockModel.connectionReady(state().runtime.facade,performance.now()));section('diagnostics');
  check(locale+': current statistics use data freshness terminology',q('#editor').textContent.includes(locale==='fr'?'Données à jour':'Datos actualizados'));
  check(locale+': telemetry decimals localize but IP addresses retain dots',q('#editor').textContent.includes('32,5 °C')&&q('#editor').textContent.includes('192.0.2.41'));
  input('[data-diagnostic-condition="facade"]','stale');
  check(locale+': stale statistics stay unavailable',q('#editor').textContent.includes(locale==='fr'?'Données périmées':'Datos obsoletos')&&!q('#editor').textContent.includes('32,5 °C'));
  input('[data-diagnostic-condition="facade"]','normal');
  click('[data-action="panel-tab"][data-id="devices"]');click('[data-action="device-detail"][data-id="facade"]');click('[data-action="device-power"]');
  const power=()=>q('#panel-screen .p-power');
  check(locale+': power and lighting intensity remain distinct',power().textContent.includes(locale==='fr'?'Courant de sortie':'Corriente de salida')&&power().textContent.includes('4,6 A'));
  check(locale+': normal power page and summary labels fit',fit(power())&&[...power().querySelectorAll('.power-summary>div')].every(fit));
  input('[data-monitor-condition="facade"]','trip');
  check(locale+': electronic trips have distinct fault wording',power().textContent.includes(locale==='fr'?'Surintensité':'Disparo sobrecorriente')&&!power().textContent.includes(locale==='fr'?'Fusible fondu':'Fusible fundido'));
  check(locale+': trip table fits without scrolling',fit(power()));
  input('[data-monitor-condition="facade"]','normal');
  click('[data-action="panel-tab"][data-id="more"]');
  const more=q('#panel-screen .p-venue-more');
  check(locale+': More actions and access card fit without clipping',fit(more)&&
    ['panel-sleep','panel-web-access','panel-admin'].every(action=>fit(more.querySelector(`[data-action="${action}"]`))));
  click('[data-action="panel-tab"][data-id="cues"]');
  const blank=state().saved.pages.flatMap(p=>p.cues).find(c=>c.action==='blank');click(`[data-action="cue"][data-id="${blank.id}"]`);
  check(locale+': generated blackout warning translates',q('#panel-screen').textContent.replace(/\s+/g,' ').includes(locale==='fr'?'au noir':'a negro'));
  check(locale+': translated blackout confirmation remains on screen',q('#panel-screen [data-action="confirm-blank"]').getBoundingClientRect().bottom<=q('#panel-screen').getBoundingClientRect().bottom);
  click('#panel-screen [data-action="panel-cancel"]');check(locale+': cancel blackout sends nothing',outputs()===original);
  section('protection');const toggle=q('[data-protection="blank"]');toggle.checked=true;toggle.dispatchEvent(new Event('change',{bubbles:true}));
  input('[data-protection-message="blank"]','Crew: keep Live / SAFE','input');click('[data-action="save"]');await wait(()=>state().saved.protection.commands.blank.enabled);
  click(`[data-action="cue"][data-id="${blank.id}"]`);check(locale+': custom warning is not translated',q('#panel-screen').textContent.includes('Crew: keep Live / SAFE'));click('#panel-screen [data-action="panel-cancel"]');
  section('devices');input('[data-pixel-colour-type="facade"]','RGBWX');input('[data-white-order="facade"]','cool-warm');click('[data-action="save"]');await wait(()=>state().saved.targets[0].whiteOrder==='cool-warm');
  section('controls');input('[data-control-target]','facade');
  input('#editor [data-colour="hex"]','#XYZ123','input');
  check(locale+': invalid color has a localized validation message',q('#editor [data-colour="hex"]').validationMessage===(locale==='fr'?'Saisissez un code couleur hexadécimal à six chiffres, par exemple #F15A2C.':'Introduzca un código de color hexadecimal de seis dígitos, por ejemplo #F15A2C.'));
  input('#editor [data-colour="hex"]','#F15A2C','input');
  check(locale+': RGBCCT labels distinguish warm and cool white',q('#editor').textContent.includes(locale==='fr'?'Blanc chaud':'Blanco cálido')&&q('#editor').textContent.includes(locale==='fr'?'Blanc froid':'Blanco frío'));
  check(locale+': raw channel type and W/X mapping stay unchanged',state().runtime.facade.colorType==='RGBWX'&&state().saved.targets[0].whiteOrder==='cool-warm');
  input('#editor [data-intensity-level]','42','input');click('#editor [data-action="intensity-apply"]');await wait(()=>state().lastResult?.status==='Verified');
  check(locale+': programmed level gains manual priority',state().runtime.facade.pixels===42&&state().runtime.facade.pixelsOverride&&q('#editor').textContent.includes(locale==='fr'?'priorité manuelle':'prioridad manual'));
  click('#editor [data-action="colour-apply"]');await wait(()=>state().lastResult.status==='Verified'&&state().runtime.facade.mode==='Colour');
  check(locale+': fixed color preserves all five channels',state().runtime.facade.colorChannels.length===5);
  click('#editor [data-action="controls-live"]');await wait(()=>state().lastResult.status==='Verified'&&state().runtime.facade.mode==='Live');
  check(locale+': Return to Live preserves intensity priority',state().runtime.facade.pixels===42&&state().runtime.facade.pixelsOverride);
  click('#editor [data-action="intensity-release"]');await wait(()=>state().lastResult.status==='Verified'&&!state().runtime.facade.pixelsOverride);
  check(locale+': releasing priority does not force 100 percent or change Live mode',state().runtime.facade.pixels===42&&state().runtime.facade.mode==='Live');
  click('[data-action="panel-tab"][data-id="colour"]');input('#panel-target','facade');check(locale+': five-channel panel fits localized buttons',fit(q('#panel-screen .p-colour-page'))&&q('#panel-screen').querySelectorAll('[data-colour-channel]').length===5);
 }
 section('network');click('[data-action="admin-logout"]');const finalRevision=state().saved.revision,finalOutput=outputs();
 click('[data-language="fr"][data-language-source="header"]');await wait(()=>document.documentElement.lang==='fr');
 check('View-only language switching refreshes Simulator terminology',q('#simulator-controls [data-diagnostic-condition="facade"] option[value="normal"]').textContent==='Données à jour');
 check('View-only translation refresh changes neither the shared preference nor outputs',state().saved.display.language==='es'&&state().saved.revision===finalRevision&&outputs()===finalOutput);
 return {passed:checks.length,checks};
}
