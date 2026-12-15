import {decodeLogo, logoBytes} from '../mock/logo.ts';
import {panelWebProtocol,validPanelCode} from './cue-profile.ts';
import {PanelEthernetAccessError} from './ethernet.ts';

interface LogoUpdate {code: string; revision: number; record: Uint8Array}
export async function panelLogo(signal: AbortSignal, update?: LogoUpdate): Promise<Uint8Array> {
  try {return await requestLogo(signal,update);}
  catch(error) {
    if(error instanceof PanelEthernetAccessError)throw error;
    throw Error(update?'Logo save unconfirmed. Reload before trying again.':'Logo unavailable. Restart the panel.');
  }
}
async function requestLogo(signal: AbortSignal, update?: LogoUpdate): Promise<Uint8Array> {
  if (!panelWebProtocol()) throw Error('Logo unavailable. Restart the panel.');
  if (update && (!validPanelCode(update.code) || !Number.isInteger(update.revision) || update.revision < 0 || update.revision > 0xffffffff))
    throw Error('Sign in to change the logo.');
  const expected = update ? decodeLogo(update.record) : null;
  if(expected?.revision===0xffffffff)throw Error('Invalid logo data.');
  const response = await fetch('/api/web-logo',{method:update?'PUT':'GET',
    credentials:'omit',cache:'no-store',redirect:'error',
    headers:update?{Authorization:'Basic '+btoa('admin:'+update.code),'X-Advatek-Profile':'1','X-Advatek-Revision':String(update.revision),'Content-Type':'application/octet-stream'}:{},
    body:update?Uint8Array.from(update.record).buffer:undefined,
    signal:AbortSignal.any([signal,AbortSignal.timeout(10000)])});
  if(update&&[401,403].includes(response.status))throw new PanelEthernetAccessError('Sign in to change the logo.');
  if (!response.ok || !response.body) throw Error(update?'Logo save unconfirmed. Reload before trying again.':'Logo unavailable. Restart the panel.');
  const reader=response.body.getReader(),chunks:Uint8Array[]=[];
  let size=0;
  try {
    while (true) {
      const {done,value}=await reader.read();if(done)break;
      size+=value.length;if(size>logoBytes)throw Error('Invalid logo data.');chunks.push(value);
    }
  } finally {await reader.cancel();reader.releaseLock();}
  const record=new Uint8Array(size);let at=0;
  for(const chunk of chunks){record.set(chunk,at);at+=chunk.length;}
  const actual=decodeLogo(record);
  if (update && (actual.revision!==expected!.revision+1 || record.length!==update.record.length ||
      record.subarray(8).some((byte,i)=>byte!==update.record[i+8]))) throw Error('Logo save unconfirmed. Reload before trying again.');
  return record;
}
