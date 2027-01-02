import type { PreviewAdapter, Surface } from './types.ts';
import { parsePreviewMessage, type PreviewMessage } from './preview-message.ts';
const stateKeys = ['profile', 'runtime'] as const;
// Local preview coordination only. This is not a device transport or auth boundary.
export function mountPreviewBridge(adapter: PreviewAdapter) {
  const simulator = document.body.dataset.surface === 'simulator';
  const id = crypto.randomUUID(), peers = new Map<string, {surface: Surface; at: number}>(), cache = new Map<string, string>();
  const channel = typeof BroadcastChannel === 'function' ? new BroadcastChannel('advatek-touch-workspace-v1') : null;
  let receiving = false, ready = false, queued = false;
  const post = (type: PreviewMessage['type'], value?: unknown) => channel?.postMessage({version:1,id,surface:simulator?'simulator':'web',type,value});
  const remember = () => { const state=adapter.capture(); for(const key of stateKeys) cache.set(key,JSON.stringify(state[key])); };
  function publish() {
    queued=false; decorate();
    if (!ready || receiving) return;
    const state=adapter.capture();
    for(const key of stateKeys) {
      const value = state[key];
      const text=JSON.stringify(value);
      if(cache.get(key)!==text) { cache.set(key,text); post(key,value); }
    }
    document.dispatchEvent(new CustomEvent('workspace-state'));
  }
  function schedule() { if(!queued) {queued=true;queueMicrotask(publish);} }
  function decorate() {
    for(const [key,peer] of peers)if(Date.now()-peer.at>16000){peers.delete(key);adapter.disconnected?.();}
    const link=document.querySelector<HTMLElement>('#simulator-link');
    if(link)link.dataset.connected=String([...peers.values()].some(p=>p.surface==='simulator'&&Date.now()-p.at<16000));
  }
  if(channel) channel.onmessage=event=>{
    const m = parsePreviewMessage(event.data, id);
    if (!m) return;
    peers.set(m.id,{surface:m.surface,at:Date.now()});
    if(m.type==='hello') {
      const state=adapter.capture(); post('runtime',state.runtime);
      if(!simulator||m.surface==='simulator') post('profile',state.profile);
      decorate(); return;
    }
    if(m.type==='ping') return decorate();
    if (m.type !== 'profile' && m.type !== 'runtime') return;
    receiving=true;
    try {adapter.receive(m.type,m.value,m.surface);remember();} catch { /* Ignore malformed local preview state. */ }
    finally { receiving=false;decorate();document.dispatchEvent(new CustomEvent('workspace-state')); }
  };
  document.addEventListener('workspace-render',schedule);
  document.addEventListener('input',schedule);
  document.addEventListener('change',schedule);
  document.addEventListener('click',schedule);
  window.addEventListener('storage',event=>{
    if(event.key!=='advatek-touch-offline-mock-v1'||!event.newValue) return;
    // A queued notification can outlive a replacement, deletion or clear.
    try {
      if (event.storageArea !== window.localStorage || window.localStorage.getItem(event.key) !== event.newValue) return;
    } catch { return; }
    receiving=true;
    try {adapter.storage(JSON.parse(event.newValue));remember();} catch { /* Keep this session and its draft. */ }
    finally {receiving=false;decorate();}
  });
  remember();post('hello');
  setTimeout(()=>{ready=true;schedule();},180);
  const heartbeat=setInterval(()=>{post('ping');decorate();},5000);
  window.addEventListener('pagehide',()=>{clearInterval(heartbeat);channel?.close();});
  return {schedule};
}
