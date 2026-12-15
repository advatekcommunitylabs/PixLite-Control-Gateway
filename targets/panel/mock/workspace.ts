import * as L from './i18n.ts';
export function mountWorkspace(adapter: import('./types.ts').WorkspaceAdapter) {
  const preview=document.querySelector<HTMLElement>('.preview');
  let previewTimer: ReturnType<typeof setTimeout>|null=null, previewRevealed=false;
  const cancelReveal=()=>{if(previewTimer!==null)clearTimeout(previewTimer);previewTimer=null;};
  function preparePreview(boot: boolean) {
    if(!preview||previewRevealed)return;
    if(boot||document.readyState!=='complete'){cancelReveal();return;}
    if(previewTimer!==null)return;
    // Presentation only: keep its layout space while the workspace settles.
    previewTimer=setTimeout(()=>{
      previewTimer=null;
      if(adapter.status().boot||document.readyState!=='complete')return;
      previewRevealed=true;
      preview.removeAttribute('data-preview-pending');
      preview.removeAttribute('aria-hidden');
      preview.inert=false;
    },2000);
  }
  function update() {
    const s=adapter.status(), device=document.querySelector('#workspace-device');
    preparePreview(s.boot);
    if(device)device.textContent=s.hostname+(s.showAddress?' · '+s.ip:'');
    const state=document.querySelector('#workspace-draft');
    if(state)state.textContent=s.dirty?L.text('Unsaved changes'):L.text('Saved');
    for(const b of document.querySelectorAll<HTMLButtonElement>('#workspace-save button'))b.disabled=!s.dirty||s.boot||s.saving;
    document.querySelector('#external-change')?.toggleAttribute('hidden',!s.external);
    for(const preview of document.querySelectorAll('[data-action="toggle-preview"]')){const open=document.body.dataset.preview==='true';preview.textContent=open?L.text('Hide panel preview'):L.text('Show panel preview');preview.setAttribute('aria-expanded',String(open));}
  }
  document.addEventListener('workspace-render',update);
  window.addEventListener('load',update,{once:true});
  window.addEventListener('pagehide',cancelReveal);
  window.addEventListener('pageshow',update);
  for(const event of ['input','change','click'])document.addEventListener(event,()=>queueMicrotask(update));
  if(document.body.dataset.surface!=='simulator') {
    const route=()=>adapter.route(location.hash.slice(2)||'overview');
    window.addEventListener('hashchange',route);route();
  }
  update();
}
