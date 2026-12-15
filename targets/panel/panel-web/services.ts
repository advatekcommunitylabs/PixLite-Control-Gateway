import * as L from '../mock/i18n.ts';
import {PanelEthernetAccessError} from './ethernet.ts';
import type {PanelProfileSession} from './cue-profile.ts';

export interface PanelServices {
  revision: number;
  transport: 'http'|'https';
  ntpEnabled: boolean;
  ntpServer: string;
  httpsAvailable: boolean;
  ntpStatus: 'off'|'waiting'|'synced'|'unavailable';
}
export function validTimeServer(value: string): boolean {
  return value.length>0&&value.length<64&&!/[^A-Za-z0-9.-]/.test(value)&&value.split('.').every(label=>label.length>0&&!label.startsWith('-')&&!label.endsWith('-'));
}
export function decodeServices(value: unknown): PanelServices {
  if(!value||typeof value!=='object'||!('revision'in value)||typeof value.revision!=='number'||!Number.isInteger(value.revision)||value.revision<1||value.revision>0xffffffff||
    !('transport'in value)||value.transport!=='http'&&value.transport!=='https'||!('ntpEnabled'in value)||typeof value.ntpEnabled!=='boolean'||
    !('ntpServer'in value)||typeof value.ntpServer!=='string'||!validTimeServer(value.ntpServer)||!('httpsAvailable'in value)||typeof value.httpsAvailable!=='boolean'||
    !('ntpStatus'in value)||!['off','waiting','synced','unavailable'].some(status=>status===value.ntpStatus)||!value.ntpEnabled&&value.ntpStatus!=='off')throw Error('Settings unconfirmed. Refresh to check.');
  return value as PanelServices;
}

export async function requestPanelSettings(path: '/api/services'|'/api/osc', code: string, signal: AbortSignal, body?: object): Promise<unknown> {
  const headers = {Authorization:'Basic '+btoa('admin:'+code),'X-Advatek-Profile':'1',...(body ? {'Content-Type':'application/json'} : {})};
  const response = await fetch(path, {method:body ? 'PUT' : 'GET', headers, body:body&&JSON.stringify(body),
    credentials:'omit',cache:'no-store',redirect:'error',signal:AbortSignal.any([signal,AbortSignal.timeout(8000)])});
  if(response.status===401||response.status===429)throw new PanelEthernetAccessError('Admin session expired. Sign in again.');
  if(!response.ok)throw Error('Settings unconfirmed. Refresh to check.');
  return response.json();
}

export class PanelServicesUI {
  #draft: PanelServices|null=null;
  #request: AbortController|null=null;
  #uncertain=false;
  #error='';
  #session:()=>PanelProfileSession|null;
  #renderPage:()=>void;
  #expired:(message:string)=>void;
  #escape:(value:unknown)=>string;
  constructor(session:()=>PanelProfileSession|null,renderPage:()=>void,expired:(message:string)=>void,escape:(value:unknown)=>string){
    this.#session=session;this.#renderPage=renderPage;this.#expired=expired;this.#escape=escape;
  }
  clear(){this.#request?.abort();this.#request=null;this.#draft=null;this.#uncertain=false;this.#error='';}
  edit(input: HTMLInputElement|HTMLSelectElement|HTMLTextAreaElement){
    if(!this.#draft||this.#request||!this.#session())return;
    const field=input.getAttribute('data-services');
    if(field==='transport'&&(input.value==='http'||input.value==='https'))this.#draft.transport=input.value;
    if(field==='ntpServer')this.#draft.ntpServer=input.value;
    if(field==='ntpEnabled'&&input instanceof HTMLInputElement)this.#draft.ntpEnabled=input.checked;
  }
  render():string{
    const draft=this.#draft,disabled=this.#request||this.#uncertain?'disabled':'';
    return `<div class="card"><div class="card-head"><h3>${L.html('Network services')}</h3></div><div class="card-body stack">${this.#error?`<p role="alert">${this.#escape(L.message(this.#error))}</p>`:''}
    ${draft?`<label>${L.html('PixLite API')}<select data-services="transport" ${disabled}><option value="http" ${draft.transport==='http'?'selected':''}>HTTP</option><option value="https" ${draft.transport==='https'?'selected':''} ${!draft.httpsAvailable?'disabled':''}>HTTPS</option></select></label>
    <p class="field-help">${L.html('HTTP is unencrypted. Use a trusted network.')}</p>
    <label class="check"><input type="checkbox" data-services="ntpEnabled" ${draft.ntpEnabled?'checked':''} ${disabled}>${L.html('Enable NTP time sync')}</label>
    <label>${L.html('NTP server')}<input data-services="ntpServer" maxlength="63" value="${this.#escape(draft.ntpServer)}" autocomplete="off" spellcheck="false" ${disabled}></label>
    <p>${L.html('NTP status')}: ${L.html(this.#uncertain?'Unavailable':draft.ntpStatus==='synced'?'Time synchronized':draft.ntpStatus==='waiting'?'Waiting':draft.ntpStatus==='off'?'Off':'Unavailable')}</p>`:''}
    <div class="network-actions"><button data-action="services-read" ${this.#request?'disabled':''}>${L.html('Refresh')}</button>${draft?`<button class="primary" data-action="services-save" ${disabled}>${L.html('Save changes')}</button>`:''}</div></div></div>`;
  }
  async run(save: boolean):Promise<void>{
    const session=this.#session();if(!session||this.#request||save&&(!this.#draft||this.#uncertain))return;
    const body=save&&this.#draft?{revision:this.#draft.revision,transport:this.#draft.transport,ntpEnabled:this.#draft.ntpEnabled,ntpServer:this.#draft.ntpServer}:undefined;
    if(body&&(!validTimeServer(body.ntpServer)||body.transport==='https'&&!this.#draft?.httpsAvailable)){this.#error='Use an IPv4 address or DNS hostname.';this.#renderPage();return;}
    const request=new AbortController();this.#request=request;this.#error='';this.#renderPage();
    try{
      const value=decodeServices(await requestPanelSettings('/api/services',session.code,request.signal,body));
      if(body&&(value.revision!==body.revision+1||value.transport!==body.transport||value.ntpEnabled!==body.ntpEnabled||value.ntpServer!==body.ntpServer))throw Error('Settings unconfirmed. Refresh to check.');
      if(this.#session()!==session||this.#request!==request)return;
      this.#draft=value;this.#uncertain=false;
    }catch(error){
      if(this.#session()!==session||this.#request!==request)return;
      if(error instanceof PanelEthernetAccessError){this.#expired(error.message);return;}
      this.#uncertain=true;this.#error='Settings unconfirmed. Refresh to check.';
    }finally{if(this.#request===request){this.#request=null;this.#renderPage();}}
  }
}
