import * as L from './i18n.ts';
// RELEASE: Simulator-only creator. Excluded from the device build and device SPA.
// The embedded build excludes this module. Real PixLites must be discovered or
// connected by IP, never synthesized from an editable product label.
const M=window.TouchMockModel;
const esc=(v: unknown)=>String(v??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c as '&' | '<' | '>' | '"' | "'"]));
const profiles=()=>[...M.defaults().targets,{id:'studio',name:'Studio',model:'A16-S Mk3',ip:'192.0.2.43'}];
export function virtualCreator(s: import('./types.ts').Snapshot) {
  const all=profiles(),available=all.find(t=>!s.virtual.present.includes(t.id));
  return `<div class="card" data-mock-creator><div class="card-head"><h3>${L.html("Create a mock PixLite")}</h3><span class="badge changed">${L.html("PREVIEW ONLY")}</span></div><div class="card-body stack"><label>${L.html("Product profile")}<select id="virtual-profile" data-lab-input>${all.map(t=>`<option value="${t.id}" ${s.virtual.present.includes(t.id)?'disabled':''} ${t.id===available?.id?'selected':''}>${esc(t.model)}${s.virtual.present.includes(t.id)?L.text(" (already present)"):''}</option>`).join('')}</select></label><div class="grid-two"><label>${L.html("Name")}<input id="virtual-name" data-lab-input maxlength="40" placeholder="${L.html("Lobby controller")}" value="${esc(available?.name)}"></label><label>${L.html("IPv4 address")}<input id="virtual-ip" data-lab-input maxlength="15" placeholder="192.0.2.41" value="${esc(available?.ip)}"></label></div><button class="primary" data-action="virtual-create" ${available?'':'disabled'}>${L.html("Create virtual controller")}</button><p class="field-help">${available?L.text("Local fixture only. After creation, choose Find controllers, add it to the draft, then Save changes. No hardware is contacted."):L.text("All three fixture profiles already exist. Remove an unused virtual device in Simulator to create it again.")}</p></div></div>`;
}
export function selectVirtualProfile(root: HTMLElement,id: string) {
  const t=profiles().find(t=>t.id===id);
  if(t){root.querySelector<HTMLInputElement>('#virtual-name')!.value=t.name;root.querySelector<HTMLInputElement>('#virtual-ip')!.value=t.ip;}
}
