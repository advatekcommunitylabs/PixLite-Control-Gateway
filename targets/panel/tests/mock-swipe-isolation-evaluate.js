/* Offline fixtures: release-only movement and cancellation must not become a cue click. */
async () => {
 const checks=[],state=()=>window.TouchMock.snapshot(),panel=()=>document.querySelector('#panel-screen');
 const check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name);};
 const click=s=>document.querySelector(s).click();
 const reset=()=>{click('[data-action="reset"]');click('[data-action="reset-confirm"]');};
 const cue=()=>panel().querySelector('[data-action="cue"][data-id="facade-cue"]');
 const event=(target,type,x,y,extra={})=>target.dispatchEvent(new PointerEvent(type,{bubbles:true,cancelable:true,isPrimary:true,pointerId:1,pointerType:'touch',button:0,clientX:x,clientY:y,...extra}));
 const title=()=>panel().querySelector('.p-header h3').textContent;
 const ghost=(target,detail=1,pointerType='touch')=>target.dispatchEvent(new PointerEvent('click',{bubbles:true,cancelable:true,detail,pointerId:1,pointerType}));
 const wait=async fn=>{for(let i=0;i<320;i++){if(fn())return;await new Promise(resolve=>setTimeout(resolve,20));}throw Error('Swipe isolation timeout');};
 reset();const original=JSON.stringify(state().runtime),first=title();
 let box=panel().getBoundingClientRect(),scale=box.width/480,x=box.left+130*scale,y=box.top+170*scale;
 event(cue(),'pointerdown',x,y);event(cue(),'pointerup',x-100*scale,y);
 check('A release-only horizontal displacement changes page',title()!==first);
 ghost(panel().querySelector('[data-action="cue"]'));
 check('Release-only swipe sends no cue action',JSON.stringify(state().runtime)===original&&!state().lastResult);
 click('#panel-screen [data-action="panel-prev"]');
 for(const [name,dx,dy]of [['short drag',30,0],['vertical drag',4,80],['diagonal drag',60,80]]){
  event(cue(),'pointerdown',x,y);event(cue(),'pointerup',x+dx*scale,y+dy*scale);ghost(cue(),0);
  check(name+' neither activates a cue nor changes page',title()===first&&JSON.stringify(state().runtime)===original&&!state().lastResult);
 }
 event(cue(),'pointerdown',x,y);event(cue(),'pointercancel',x,y);ghost(cue());
 check('Cancelled contact never becomes a cue click',JSON.stringify(state().runtime)===original&&!state().lastResult);
 await new Promise(resolve=>setTimeout(resolve,500));ghost(cue());
 check('Delayed compatibility clicks remain cancelled until a fresh contact',JSON.stringify(state().runtime)===original&&!state().lastResult);
 event(cue(),'pointerdown',x,y);event(cue(),'lostpointercapture',x,y);ghost(cue());
 check('Unexpected capture loss cannot become a cue click',JSON.stringify(state().runtime)===original&&!state().lastResult);
 event(cue(),'pointerdown',x,y);event(cue(),'pointerup',x+30*scale,y);
 event(cue(),'pointerdown',x,y,{pointerId:2,isPrimary:false});ghost(cue());
 check('A secondary contact cannot clear drag suppression',JSON.stringify(state().runtime)===original&&!state().lastResult);
 ghost(cue(),0,'');await wait(()=>!state().busy.length);
 check('Keyboard activation remains available after a cancelled drag',!!state().lastResult);
 reset();
 event(cue(),'pointerdown',x,y);event(cue(),'pointerup',x+5*scale,y+3*scale);ghost(cue());await wait(()=>!state().busy.length);
 check('A small-jitter deliberate tap still activates its cue',!!state().lastResult);
 return {passed:checks.length,checks};
}
