/* Disposable host Simulator origin. No physical devices or transport. */
async () => {
 const checks=[],q=s=>document.querySelector(s),state=()=>TouchMock.snapshot();
 const check=(n,v)=>{if(!v)throw Error(n);checks.push(n);};
 const wait=async f=>{for(let i=0;i<250;i++){if(f())return;await new Promise(r=>setTimeout(r,20));}throw Error('Language timeout');};
 const click=s=>{const e=q(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click();};
 const input=(s,v,type='input')=>{q(s).value=v;q(s).dispatchEvent(new Event(type,{bubbles:true}));};
 await wait(()=>!state().session.boot.active);click('[data-action="reset"]');click('[data-action="reset-confirm"]');await wait(()=>document.documentElement.lang==='en-US');
 check('English US is the factory and example default',state().saved.display.language==='en-US');
 const outputs=()=>JSON.stringify(Object.values(state().runtime).map(r=>[r.mode,r.media,r.color,r.pixels,r.aux]));const before=outputs(),names=JSON.stringify(state().saved.targets.map(t=>t.name));
 click('[data-action="panel-tab"][data-id="more"]');click('[data-action="panel-admin"]');
 check('Touchscreen language is behind the admin passcode',!!q('[data-action="panel-net-login"]')&&!q('[data-action="local-language"]'));
 for(const digit of '0000')click(`[data-action="panel-net-key"][data-id="${digit}"]`);click('[data-action="panel-net-login"]');await wait(()=>state().admin.authorized);
 click('[data-action="local-language"]');
 const list=()=>q('.language-list');
 check('Admin languages use a scrollable single-selection list',getComputedStyle(list()).overflowY==='auto'&&list().querySelectorAll('[role="radio"]').length===3&&list().querySelectorAll('[aria-checked="true"]').length===1);
 check('Every language has a real SVG flag and readable autonym',[...list().querySelectorAll('button')].every(b=>b.querySelector('.language-flag')&&b.querySelector('[lang]')));
 check('Beta languages are clearly labelled',list().textContent.includes('Français')&&list().textContent.includes('Español')&&list().querySelectorAll('small').length===2);
 click('[data-language="fr"][data-language-source="panel"]');await wait(()=>state().saved.display.language==='fr');
 check('Panel selection changes both surfaces and saves one shared setting',document.documentElement.lang==='fr'&&q('#language-menu summary').textContent.includes('Français')&&q('.p-language h3').textContent==='Langue');
 check('Exactly one selected language is ticked',list().querySelectorAll('[aria-checked="true"]').length===1&&list().querySelector('[aria-checked="true"]').dataset.language==='fr'&&list().querySelector('[aria-checked="true"] .language-tick').textContent==='✓');
 const pane=q('.p-language');check('French admin list fits the 480-square panel',pane.scrollHeight<=pane.clientHeight&&pane.scrollWidth<=pane.clientWidth&&[...list().querySelectorAll('button')].every(b=>b.offsetHeight>=48));
 click('[data-action="local-home"]');click('[data-action="panel-net-close"]');
 click('[data-action="section"][data-id="network"]');input('#admin-login','0000');click('[data-action="admin-login"]');await wait(()=>state().admin.authorized);
 click('[data-action="section"][data-id="pages"]');input('[data-field="cue-label"]','Color');
 click('[data-language="es"][data-language-source="header"]');await wait(()=>state().saved.display.language==='es');
 check('Header choice preserves an unsaved custom label',state().draft.pages[0].cues[0].label==='Color'&&state().saved.pages[0].cues[0].label==='Welcome');
 check('Switching language preserves all controller names',JSON.stringify(state().saved.targets.map(t=>t.name))===names);
 check('Switching language does not operate outputs',outputs()===before&&!state().lastResult);
 for(const [id,title]of [['overview','Resumen'],['devices','PixLites'],['groups','Grupos'],['pages','Páginas del panel'],['display','Pantalla'],['visibility','Visibilidad'],['controls','Controles de salida'],['protection','Acciones protegidas'],['network','Red'],['backup','Copia de seguridad'],['firmware','Actualizar firmware'],['diagnostics','Diagnóstico']]){
  click(`[data-action="section"][data-id="${id}"]`);check('Spanish route heading '+id,q('#editor h1').textContent===title);
 }
 check('Diagnostics application-owned labels are translated',q('#editor').textContent.includes('Temperatura del dispositivo')&&q('#editor').textContent.includes('Datos actualizados'));
 click('[data-action="section"][data-id="network"]');click('[data-action="admin-logout"]');const revision=state().saved.revision;
 click('[data-language="en-US"][data-language-source="header"]');await wait(()=>document.documentElement.lang==='en-US');
 check('Signed-out header switches login language without editing device settings',state().saved.display.language==='es'&&state().saved.revision===revision&&!state().admin.authorized);
 click('[data-action="section"][data-id="network"]');input('#admin-login','0000');click('[data-action="admin-login"]');await wait(()=>state().admin.authorized);
 const beforeExpired=JSON.stringify(state().saved),nativeNow=performance.now.bind(performance);
 try{click('[data-language="fr"][data-language-source="header"]');Object.defineProperty(performance,'now',{configurable:true,value:()=>nativeNow()+301000});await new Promise(r=>setTimeout(r,650));check('Admin expiry during language loading prevents a shared write',JSON.stringify(state().saved)===beforeExpired&&!state().admin.authorized);}finally{delete performance.now;}
 input('#admin-login','0000');click('[data-action="admin-login"]');await wait(()=>state().admin.authorized);
 click('[data-language="fr"][data-language-source="header"]');await wait(()=>state().saved.display.language==='fr');
 check('Language changes preserve the shared admin credential',state().admin.authorized);
 return {passed:checks.length,checks};
}
