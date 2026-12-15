import english, {messageKeys} from './locales/en-US.ts';
import type { Language } from './types.ts';
type Catalog = Record<string, string>;
const fallback: Catalog = english;

export const languages = Object.freeze([
  { code: 'en-US', name: 'English (US)', flag: 'us' },
  { code: 'fr', name: 'Français', flag: 'fr', beta: true },
  { code: 'es', name: 'Español', flag: 'es', beta: true }
]);
let locale: Language = 'en-US', catalog: Catalog = english;
const staticNodes: [Node, string][] = [], staticAttributes: [Element, string, string][] = [];
const loaders = { 'en-US': async () => english, fr: () => import('./locales/fr.ts').then(m => m.default), es: () => import('./locales/es.ts').then(m => m.default) };
export const current = () => locale;
export const valid = (code: string): code is Language => Object.hasOwn(loaders, code);
export async function load(code: string) {
  if (!valid(code)) throw Error('Unsupported interface language.');
  return loaders[code]();
}
export function activate(code: string, values: Catalog) {
  if (!valid(code) || !values || typeof values !== 'object') throw Error('Invalid language catalog.');
  locale = code; catalog = values;
  document.documentElement.lang = code;
  for (const [node, source] of staticNodes) if (node.isConnected) node.textContent = source.replace(source.trim(), message(source.trim()));
  for (const [node, attribute, source] of staticAttributes) if (node.isConnected) node.setAttribute(attribute, message(source));
}
const interpolate = (source: string, values: unknown[]) => source.replace(/\{(\d+)\}/g, (token: string, index: `${number}`) => values[index] === undefined ? token : String(values[index]));
// The embedded build replaces literal message keys with their catalog index.
// IDs are build-local only; stored configuration and protocol strings stay intact.
const translated = (source: string | number) => {
  const key = typeof source === 'number' ? (Number.isSafeInteger(source) ? messageKeys[source] : undefined) : source;
  return key === undefined ? '' : Object.hasOwn(catalog,key) ? catalog[key] : Object.hasOwn(english,key) ? fallback[key] : key;
};
export function text(source: string | number, ...values: unknown[]) { return interpolate(translated(source), values); }
// Build-only callers reuse canonical English errors without localizing state.
export const source = (id: number) => messageKeys[id] ?? '';
export function reset(){activate('en-US',english);}
const escaped = (value: unknown) => String(value).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c as '&' | '<' | '>' | '"' | "'"]));
// Existing template arguments are already escaped HTML or intentional markup.
// Escape translated literal chunks, then interpolate those original arguments.
export function html(source: string | number, ...values: unknown[]) { return interpolate(escaped(translated(source)), values); }
const patterns = Object.keys(english).filter(key => /\{\d+\}/.test(key)).map(key => {
  const slots: number[] = [], expression = key.split(/(\{\d+\})/).map(part => /^\{\d+\}$/.test(part) ? (slots.push(+part.slice(1,-1)), '(.+?)') : part.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')).join('');
  return {key, slots, regex:new RegExp('^'+expression+'$','s')};
});
// Translate application-owned errors/status only. Never call this on user labels.
export function message(input: unknown) {
  const source = String(input ?? '');
  if (Object.hasOwn(english, source)) return text(source);
  for (const p of patterns) {
    const match = source.match(p.regex); if (!match) continue;
    const values: string[] = []; p.slots.forEach((slot,i) => { values[slot] = match[i+1]; });
    return text(p.key, ...values);
  }
  return source;
}
export const number = (value: number, digits = 0) => new Intl.NumberFormat(locale, {minimumFractionDigits:digits, maximumFractionDigits:digits}).format(value);
export const percent = (value: number) => new Intl.NumberFormat(locale, {style:'percent',maximumFractionDigits:0}).format(value/100);
export const time = (value: number | Date) => new Intl.DateTimeFormat(locale, {timeStyle:'medium'}).format(value);
export function captureStatic(root: Element) {
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  while (walker.nextNode()) {
    const node = walker.currentNode as Text;
    if (!node.textContent.trim() || node.parentElement!.closest('script,style,svg,noscript')) continue;
    const original=node.textContent, source=original.trim();
    staticNodes.push([node, original]);
    if (Object.hasOwn(english, source)) node.textContent=original.replace(source,text(source));
  }
  for (const node of root.querySelectorAll('[aria-label],[title],[placeholder]')) for (const attribute of ['aria-label','title','placeholder']) {
    if (node.hasAttribute(attribute)) staticAttributes.push([node,attribute,node.getAttribute(attribute)!]);
  }
}
export function flag(code: string) {
  const common='<svg class="language-flag" viewBox="0 0 30 20" aria-hidden="true" focusable="false">';
  if(code==='fr')return common+'<path fill="#fff" d="M0 0h30v20H0z"/><path fill="#002654" d="M0 0h10v20H0z"/><path fill="#ed2939" d="M20 0h10v20H20z"/></svg>';
  if(code==='es')return common+'<path fill="#aa151b" d="M0 0h30v20H0z"/><path fill="#f1bf00" d="M0 5h30v10H0z"/><path fill="#aa151b" d="M8 8h3v5H8z"/></svg>';
  return common+'<path fill="#fff" d="M0 0h30v20H0z"/><path stroke="#b22234" stroke-width="1.54" d="M0 .77h30M0 3.85h30M0 6.92h30M0 10h30M0 13.08h30M0 16.15h30M0 19.23h30"/><path fill="#3c3b6e" d="M0 0h13v10.77H0z"/><path stroke="#fff" stroke-width="1" stroke-dasharray="1 2" d="M2 2h10M2 4h10M2 6h10M2 8h10"/></svg>';
}
export function choices(source: string, busy=false) {
  return languages.map(language=>`<button type="button" role="radio" aria-label="${language.name}${language.beta?' (Beta)':''}" tabindex="${language.code===locale?0:-1}" aria-checked="${language.code===locale}" data-action="language" data-language="${language.code}" data-language-source="${source}" ${busy?'disabled':''}>${flag(language.code)}<span lang="${language.code}">${language.name}${language.beta?' <small>Beta</small>':''}</span><span class="language-tick" aria-hidden="true">${language.code===locale?'✓':''}</span></button>`).join('');
}


// Local renderer scope. Does not change document language, preferences or static DOM.
export function withCatalog<T>(code: Language, values: Catalog, render: ()=>T): T {
  const previousLocale=locale,previousCatalog=catalog;
  try{locale=code;catalog=values;return render();}
  finally{locale=previousLocale;catalog=previousCatalog;}
}
