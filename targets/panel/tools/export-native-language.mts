import {readFile,writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import french from '../mock/locales/fr.ts';
import spanish from '../mock/locales/es.ts';

const target=process.argv[2];
if(!target)throw Error('Supply the native catalog header path.');
const extra:unknown=JSON.parse(await readFile(new URL('../firmware/yc-sm43p/native-messages.json',import.meta.url),'utf8'));
if(!extra||typeof extra!=='object'||Array.isArray(extra))throw Error('Invalid native catalog.');
const messages=new Map<string,[string,string]>();
for(const key of Object.keys(french) as (keyof typeof french)[])messages.set(key,[french[key],spanish[key]]);
for(const [key,value]of Object.entries(extra)){
 if(!value||typeof value!=='object'||Array.isArray(value)||Object.keys(value).sort().join()!=='es,fr')throw Error('Invalid native message: '+key);
 const translated=value as {fr:unknown;es:unknown};
 if(![key,translated.fr,translated.es].every(text=>typeof text==='string'&&Buffer.byteLength(text)<=2048&&!/[\x00-\x08\x0b-\x1f]/.test(text)))throw Error('Invalid native text: '+key);
 const tokens=(text:string)=>text.match(/%(?:[-+ #0]*\d*(?:\.\d+)?(?:hh|ll|[hlzjt])?[diuoxXfFeEgGcs]|%)/g)?.join()??'';
 if(tokens(key)!==tokens(translated.fr as string)||tokens(key)!==tokens(translated.es as string))throw Error('Native format mismatch: '+key);
 messages.set(key,[translated.fr as string,translated.es as string]);
}
const entries=[...messages].sort(([a],[b])=>Buffer.compare(Buffer.from(a),Buffer.from(b)));
await writeFile(resolve(target),'/* Generated from shared and native Beta catalogs. */\nstatic const struct {const char *source,*fr,*es;} panel_messages[]={\n'+
 entries.map(([key,values])=>'{'+[key,...values].map(text=>JSON.stringify(text)).join(',')+'}').join(',\n')+'\n};\n');
console.log('Native catalog: '+entries.length+' messages.');
