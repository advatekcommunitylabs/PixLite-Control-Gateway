import {readFile, readdir} from 'node:fs/promises';
import {parse} from '@babel/parser';
import en from '../mock/locales/en-US.ts';
import fr from '../mock/locales/fr.ts';
import es from '../mock/locales/es.ts';
const keys=Object.keys(en).sort(), slots=(s: string)=>[...s.matchAll(/\{\d+\}/g)].map(m=>m[0]).sort().join(',');
// Duplicate object keys otherwise silently overwrite a translation at import.
for(const name of ['en-US','fr','es']){
 const source=await readFile(new URL('../mock/locales/'+name+'.ts',import.meta.url),'utf8');
 const ast=parse(source,{sourceType:'module',plugins:['typescript']}),declaration=ast.program.body.find(n=>n.type==='ExportDefaultDeclaration')?.declaration,catalog=declaration?.type==='Identifier'?ast.program.body.flatMap(n=>n.type==='VariableDeclaration'?n.declarations:[]).find(n=>n.id.type==='Identifier'&&n.id.name===declaration.name)?.init:declaration,seen=new Set();
 if(catalog?.type!=='ObjectExpression')throw Error(name+': expected a literal catalog');
 for(const property of catalog.properties){
  const key=property.type==='ObjectProperty'&&property.key.type==='StringLiteral'?property.key.value:undefined;
  if(property.type!=='ObjectProperty'||property.computed||typeof key!=='string')throw Error(name+': expected a literal message key');
  if(seen.has(key))throw Error(name+': duplicate message '+key);
  seen.add(key);
 }
}
for(const [name,values]of Object.entries({'en-US':en,fr,es})){
 if(JSON.stringify(Object.keys(values).sort())!==JSON.stringify(keys))throw Error(name+': catalog keys differ');
 for(const key of keys){const value=(values as Record<string,string>)[key];if(typeof value!=='string'||!value.trim()||slots(value)!==slots(key)||/[\uFFFD\u2013\u2014]/.test(value))throw Error(name+': invalid message '+key);}
}
function literalMessages(node: import('@babel/types').Node | null | undefined): string[] {
 if(node?.type==='StringLiteral')return [node.value];
 if(node?.type==='ConditionalExpression')return [...literalMessages(node.consequent),...literalMessages(node.alternate)];
 return [];
}
const panelFiles=(await readdir(new URL('../panel-web/',import.meta.url))).filter(name=>name.endsWith('.ts')).map(name=>'panel-web/'+name.slice(0,-3));
for(const name of ['mock/app','mock/simulator','mock/virtual-creator','mock/workspace','mock/sections',...panelFiles]){
 const code=await readFile(new URL('../'+name+'.ts',import.meta.url),'utf8'),ast=parse(code,{sourceType:'module',plugins:['typescript']});
 function visit(n: unknown): void {
  if(!n||typeof n!=='object')return;
  const node=n as Record<string, unknown>;
  if(['mock/app','panel-web/output-controls'].includes(name)&&(node.type==='StringLiteral'||node.type==='TemplateElement')){
   const value=node.type==='StringLiteral'?(n as import('@babel/types').StringLiteral).value:(n as import('@babel/types').TemplateElement).value.raw;
   for(const match of value.matchAll(/>([^<>\n]+)</g)){
    const text=match[1].trim();
    if(/[A-Za-z]{2}/.test(text)&&!['Advatek','PixLites','Ethernet','YC-SM43P'].includes(text))throw Error(name+': untranslated HTML text '+text);
   }
  }
  if(name.startsWith('panel-web/')&&['NewExpression','CallExpression'].includes(String(node.type))){
   const call=n as import('@babel/types').NewExpression | import('@babel/types').CallExpression;
   if(call.callee.type==='Identifier'&&['Error','PanelEthernetAccessError'].includes(call.callee.name))for(const key of literalMessages(call.arguments[0]))if(!Object.hasOwn(en,key))throw Error(name+': untranslated error '+key);
  }
  if(node.type==='CallExpression') {
   const call=n as import('@babel/types').CallExpression;
   if(call.callee.type==='MemberExpression'&&call.callee.object.type==='Identifier'&&call.callee.object.name==='L'&&call.callee.property.type==='Identifier'&&['html','text'].includes(call.callee.property.name))for(const key of literalMessages(call.arguments[0]))if(!Object.hasOwn(en,key))throw Error(name+': missing key '+key);
  }
  for(const[k,v]of Object.entries(node)){if(['loc','extra'].includes(k))continue;if(Array.isArray(v))v.forEach(visit);else if(v&&typeof v==='object')visit(v);}
 }visit(ast);
}
console.log(keys.length+' messages checked across English (US), French Beta and Spanish Beta.');
