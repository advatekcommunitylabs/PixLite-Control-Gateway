import { defineConfig } from 'vite';
import { fileURLToPath } from 'node:url';
import { join, relative } from 'node:path';
import { readFileSync, readdirSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { parse } from '@babel/parser';
import english from './mock/locales/en-US.ts';
import french from './mock/locales/fr.ts';
import spanish from './mock/locales/es.ts';
import {packCatalogText,catalogDecoder} from './tools/pack-catalog-text.mts';

// Short, deterministic presentation identifiers in device assets only.
// Persistent configuration keys and protocol filenames are never rewritten.
const workspaceCss='../../installer/workspace.css';
const cssSource=[workspaceCss,'./mock/styles.css','./panel-web/output-controls.css'].map(path=>readFileSync(new URL(path,import.meta.url),'utf8')).join('\n');
const compactNames: [RegExp,string][]=[...new Set([...cssSource.matchAll(/\.([a-z][a-z0-9-]{4,})/g)].map(m=>m[1]))].filter(name=>(name.includes('-')||['primary','callout','stack','eyebrow','wordmark','reorder','badge','sidebar','workspace','editor'].includes(name))&&name!=='state-enter').sort().map((name,i)=>[new RegExp('(?<![\\w-])'+name+'(?![\\w-]|\\.[cm]?[jt]s\\b)','g'),'z'+i.toString(36)]);
const compact=(code: string)=>compactNames.reduce((s,[pattern,name])=>s.replace(pattern,name),code);
const installedPreviewNotice = 'Saved controller actions require verification and confirmation.';
const hostStyles = ['surface-links','surface-current','simulation-controls','simulator-notes'];
const mockStyles = [
  'setup-steps','step-index','overview-controller','palette-swatches','palette-body',
  'visibility-device','visibility-heading','device-meta','mode-readback','mini-swatch',
  'display-image-empty','display-image-preview','p-setup-actions','p-controller-list',
  'firmware-progress','p-language','language-list','p-nested-header','p-count','confirmation-targets',
];
const localeKeys = Object.keys(english);
const messageIds = new Map(localeKeys.map((key, index) => [key, index]));
function compactMessages(code: string, wireErrors = false) {
  const edits: [number, number, string][] = [];
  let sourceImport = false;
  const ast = parse(code, {sourceType: 'module', plugins: ['typescript']});
  function visit(value: unknown): void {
    if (!value || typeof value !== 'object') return;
    const node = value as Record<string, unknown>;
    if(wireErrors && ['NewExpression','CallExpression'].includes(String(node.type))){
      const call=value as import('@babel/types').NewExpression | import('@babel/types').CallExpression, argument=call.arguments[0];
      if(call.callee.type==='Identifier'&&['Error','PanelEthernetAccessError'].includes(call.callee.name)&&argument?.type==='StringLiteral'){
        const id=messageIds.get(argument.value);
        if(id===undefined||argument.start==null||argument.end==null)throw Error('Unregistered wire error: '+argument.value);
        edits.push([argument.start,argument.end,'__panelMessageSource('+JSON.stringify('\x01'+id)+')']);sourceImport=true;
      }
    }
    if (node.type === 'CallExpression') {
      const call = value as import('@babel/types').CallExpression;
      if (call.callee.type === 'MemberExpression' && call.callee.object.type === 'Identifier' &&
          call.callee.object.name === 'L' && call.callee.property.type === 'Identifier' &&
          ['text', 'html'].includes(call.callee.property.name)) {
        function register(argument: import('@babel/types').Node | undefined | null): void {
          if(argument?.type==='ConditionalExpression'){register(argument.consequent);register(argument.alternate);return;}
          if(argument?.type!=='StringLiteral')return;
          const id = messageIds.get(argument.value);
          if (id === undefined || argument.start == null || argument.end == null) throw Error('Unregistered embedded message: ' + argument.value);
          edits.push([argument.start, argument.end, JSON.stringify('\x01'+id)]);
        }
        register(call.arguments[0]);
      }
    }
    for (const [key, child] of Object.entries(node)) {
      if (['loc', 'extra'].includes(key)) continue;
      if (Array.isArray(child)) child.forEach(visit); else if (child && typeof child === 'object') visit(child);
    }
  }
  visit(ast);
  for (const [start, end, text] of edits.sort((a,b) => b[0] - a[0])) code = code.slice(0,start) + text + code.slice(end);
  return sourceImport ? 'import {source as __panelMessageSource} from "../mock/i18n.ts";'+code : code;
}
const packedLocales: Record<string, Record<string, string>> = { fr: french, es: spanish };

function catalogArguments(language: string) {
  const catalog = packedLocales[language];
  if (Object.keys(catalog).length !== localeKeys.length || localeKeys.some(key => typeof catalog[key] !== 'string'))
    throw new Error('Embedded locale keys differ.');
  const marker = '__PANEL_LOCALE_' + language + '__';
  return [marker, marker + '_WORDS'].map(value => JSON.stringify(value)).join(',');
}
const decodeCatalog = `Object.fromEntries(unpack(text,words).split("\\n")
  .flatMap((value,i) => value ? [[messageKeys[i],value]] : []))`;

export default defineConfig(({ mode }) => {
  const installed = mode === 'panel';
  const embedded = mode === 'embedded' || installed;
  return ({
  root: fileURLToPath(new URL('./mock/', import.meta.url)),
  base: './',
  publicDir: false,
  css: {lightningcss:{unusedSymbols: embedded ? [...hostStyles, ...(installed ? mockStyles : [])].map(compact) : []}},
  define: { __HOST_PREVIEW__: JSON.stringify(!embedded), __PANEL_PROFILE__: JSON.stringify(installed) },
  plugins: [{ name: 'embedded-host-tools',
    transform(code,id) {
      // English keys and both translations already share one installed asset.
      // Decode and cache each language on first use. A dynamic import here
      // would add a preload helper for a file the browser already fetched.
      if (installed && id.endsWith('/mock/catalog-loaders.ts')) {
        const entries = Object.keys(packedLocales).map(language =>
          JSON.stringify(language) + ':lazy(' + catalogArguments(language) + ')');
        return `import {messageKeys,unpack} from "./locales/en-US.ts";
          function lazy(text,words) {
            let catalog;
            return async () => catalog ??= ${decodeCatalog};
          }
          export const optionalCatalogs = {${entries.join(',')}};`;
      }
      const locale = /\/mock\/locales\/(fr|es)\.ts$/.exec(id);
      if (embedded && locale) {
        return `import {messageKeys,unpack} from "./en-US.ts";
          const [text,words]=[${catalogArguments(locale[1])}];
          export default ${decodeCatalog};`;
      }
      if (embedded && id.endsWith('/mock/locales/en-US.ts')) {
        return `${catalogDecoder()}export const messageKeys=unpack("__PANEL_EN_KEYS__","__PANEL_EN_KEYS___WORDS").split("\\n");const overrides=JSON.parse("__PANEL_EN_OVERRIDES__");export default Object.fromEntries(messageKeys.flatMap((key,i)=>key?[[key,overrides[i]??key]]:[]));`;
      }
      if(embedded && /\/(mock|panel-web)\/[^?]+\.ts$/.test(id) && !id.includes('/locales/'))code=compactMessages(code,id.includes('/panel-web/'));
      if(id.endsWith('/mock/app.ts')||id.endsWith('/panel-web/output-controls.ts'))code=code.replace(/>\s+</g,'><');
      if(embedded&&id.endsWith('/mock/styles.css'))code=code.replace(/body\[data-surface=simulator\][^{]*\{[^}]*\}/g,'').replace(/\.(lab-controller|catalogue-fixture)[^{}]*\{[^}]*\}/g,'');
      // Installed controls replace these mock-only routes. Remove complete selectors,
      // retaining mixed rules and adjacent rules rather than leaving a parent prefix.
      if(installed&&id.endsWith('/mock/styles.css'))code=code.replace(/([^{}]+)\{([^{}]*)\}/g,(rule,selectors:string,body:string)=>{
        const obsolete=/\.(?:radio-policy|log-row|p-info|colour-wheel|wheel-marker|web-colour-wheel-row|colour-picker-row|colour-swatch|colour-presets|rgb-channel|p-colour-[a-z-]+|p-local-colour|p-local-cue|colour-layout-error|p-intensity|p-maintenance|p-local-reset|p-reset-ack|p-reset-error|p-reset-confirm|p-home-shortcuts|p-scene-browser|p-device-status|p-device|p-network(?:-[a-z-]+)?|p-net-[a-z-]+|local-cue-list|p-area-[a-z-]+|p-areas|p-live(?:-[a-z-]+)?|p-device-detail)(?![\w-])/;
        if(!obsolete.test(selectors))return rule;
        const retained=selectors.split(',').filter(selector=>!obsolete.test(selector));
        return retained.length?retained.join(',')+'{'+body+'}':'';
      });
      return embedded&&(id.endsWith('/installer/workspace.css')||/\/mock\/[^?]+\.([cm]?ts|css)$/.test(id)||/\/panel-web\/(?:output-controls\.(ts|css)|(?:osc|services)\.ts)$/.test(id))?compact(code):code;
    },
    generateBundle(_options, bundle) {
      if (!embedded) return;
      // Prune only after tree shaking, retaining dynamic message patterns,
      // compiled literal IDs, static HTML and application-owned wire errors.
      const used = new Set<number>(), literals: string[] = installed ? [installedPreviewNotice] : [];
      const initialHtml=readFileSync(new URL('./mock/index.html',import.meta.url),'utf8').replaceAll('&amp;','&').replaceAll('&#39;', "'");
      for(const match of initialHtml.matchAll(/>([^<>]+)</g))literals.push(match[1].trim());
      for(const match of initialHtml.matchAll(/(?:aria-label|title|placeholder)="([^"]+)"/g))literals.push(match[1]);
      function visit(value: unknown): void {
        if (!value || typeof value !== 'object') return;
        const node = value as Record<string, unknown>;
        if (node.type === 'StringLiteral' || node.type === 'TemplateElement') {
          const text = node.type === 'StringLiteral' ? (value as import('@babel/types').StringLiteral).value :
            (value as import('@babel/types').TemplateElement).value.cooked ?? '';
          if (/^\x01\d+$/.test(text)) used.add(Number(text.slice(1))); else literals.push(text);
        }
        for (const [key, child] of Object.entries(node)) {
          if (['loc','extra'].includes(key)) continue;
          if (Array.isArray(child)) child.forEach(visit); else if (child && typeof child === 'object') visit(child);
        }
      }
      for (const item of Object.values(bundle)) {
        if (item.type === 'chunk') visit(parse(item.code, {sourceType:'module'}));
        else if (item.fileName.endsWith('.html')) {
          const html=String(item.source).replaceAll('&amp;','&').replaceAll('&#39;', "'");
          for(const match of html.matchAll(/>([^<>]+)</g))literals.push(match[1].trim());
          for(const match of html.matchAll(/(?:aria-label|title|placeholder)="([^"]+)"/g))literals.push(match[1]);
        }
      }
      const native = fileURLToPath(new URL('./firmware/yc-sm43p/main/', import.meta.url));
      // Native-only LCD captions cannot be returned by the HTTP client.
      if(installed)for (const file of readdirSync(native).filter(file=>file.endsWith('.c')&&!['main.c','panel_colour_ui.c','panel_services_ui.c'].includes(file))) for(const match of
        readFileSync(native+'/'+file,'utf8').matchAll(/"((?:\\.|[^"\\])*)"/g)) {
          try { literals.push(JSON.parse('"'+match[1]+'"')); } catch { /* Non-JSON C escapes are not interface keys. */ }
        }
      const runtimeText = new Set(literals);
      localeKeys.forEach((key,id)=>{if (/\{\d+\}/.test(key) || runtimeText.has(key)) used.add(id);});
      if(localeKeys.some(key=>key.includes('\n'))||Object.values(packedLocales).some(catalog=>Object.values(catalog).some(value=>value.includes('\n'))))throw Error('Embedded messages must be single-line literals');
      // Message IDs are build-local. Omit unused slots and group similar
      // phrases for gzip while keeping every retained translation intact.
      const keys = [...used].map(id=>localeKeys[id]).sort();
      const packedIds = new Map(keys.map((key,id)=>[key,id]));
      const replacements: Record<string,string> = {
        __PANEL_EN_KEYS__: keys.join('\n'),
        __PANEL_EN_OVERRIDES__: JSON.stringify(Object.fromEntries(keys.flatMap((key,id)=>{
          const value = english[key as keyof typeof english];
          return key === value ? [] : [[id,value]];
        })))
      };
      for (const [language,catalog] of Object.entries(packedLocales)) replacements['__PANEL_LOCALE_'+language+'__'] =
        keys.map(key=>catalog[key]!==english[key as keyof typeof english]?catalog[key]:'').join('\n');
      for(const marker of Object.keys(replacements).filter(key=>key!=='__PANEL_EN_OVERRIDES__')){
        const packed=packCatalogText(replacements[marker]);replacements[marker]=packed.text;replacements[marker+'_WORDS']=packed.words;
      }
      for (const item of Object.values(bundle)) if (item.type==='chunk') {
        const edits: [number,number,string][] = [];
        function replace(value: unknown): void {
          if (!value || typeof value !== 'object') return;
          const node=value as Record<string,unknown>;
          const text=node.type==='StringLiteral' ? (value as import('@babel/types').StringLiteral).value :
            node.type==='TemplateLiteral' && !(value as import('@babel/types').TemplateLiteral).expressions.length ?
              (value as import('@babel/types').TemplateLiteral).quasis[0].value.cooked : null;
          if (text && (Object.hasOwn(replacements,text) || /^\x01\d+$/.test(text))) {
            const bounds=value as import('@babel/types').Node;
            if (bounds.start==null || bounds.end==null) throw Error('Missing catalog replacement bounds');
            const chunk = /^\x01\d+$/.test(text) ? String(packedIds.get(localeKeys[Number(text.slice(1))])) : JSON.stringify(replacements[text]);
            edits.push([bounds.start,bounds.end,chunk]); return;
          }
          for(const[key,child]of Object.entries(node)) {
            if(['loc','extra'].includes(key))continue;
            if(Array.isArray(child))child.forEach(replace);else if(child&&typeof child==='object')replace(child);
          }
        }
        replace(parse(item.code,{sourceType:'module'}));
        for(const[start,end,text]of edits.sort((a,b)=>b[0]-a[0]))item.code=item.code.slice(0,start)+text+item.code.slice(end);
        if(/__PANEL_(?:EN_KEYS|EN_OVERRIDES|LOCALE_fr|LOCALE_es)__/.test(item.code))throw Error('Unfilled embedded catalog');
      }
      console.log(`Embedded translations retain ${used.size}/${localeKeys.length} messages after tree shaking.`);
    },
    augmentChunkHash() {
      const native=fileURLToPath(new URL('./firmware/yc-sm43p/main/',import.meta.url));
      const root=fileURLToPath(new URL('./',import.meta.url));
      const hash=createHash('sha256').update(JSON.stringify([english,french,spanish]));
      // Catalogs are packed after bundling. The locale chunk hash must change
      // when a caller adds/removes a message, even if its catalog is unchanged.
      const inputs=[workspaceCss,'../../installer/progress.mjs','../../installer/cue-editor.mjs','vite.config.mts','tools/pack-catalog-text.mts','package-lock.json'];
      for (const directory of ['mock','panel-web']) for (const entry of readdirSync(join(root,directory),{recursive:true,withFileTypes:true})) {
        if(entry.isFile()&&/\.(?:[cm]?ts|html|css)$/.test(entry.name))inputs.push(relative(root,join(entry.parentPath,entry.name)).replaceAll('\\','/'));
      }
      for(const path of inputs.sort())hash.update(path+'\0').update(readFileSync(join(root,path)));
      if(installed)for(const file of readdirSync(native).filter(file=>file.endsWith('.c')&&!['main.c','panel_colour_ui.c'].includes(file)))hash.update(file).update(readFileSync(native+'/'+file));
      return hash.digest('hex');
    },
    transformIndexHtml(html) {
      if (!embedded) return html;
      if (installed) html = html.replace("connect-src 'none'", "connect-src 'self'")
        .replace('Example devices. Changes stay in this browser.', installedPreviewNotice);
      return compact(html.replace(/<nav class="surface-links"[\s\S]*?<\/nav>/, '')
        .replace(/<div id="external-change"[\s\S]*?<\/div>/, '')
        .replace(/^[ \t]+/gm, ''));
    }
  }],
  build: {
    outDir: fileURLToPath(new URL(embedded ? './dist/device/' : './dist/web/', import.meta.url)),
    emptyOutDir: true,
    target: 'es2022',
    modulePreload: false,
    cssCodeSplit: false,
    minify: 'oxc',
    cssMinify: 'lightningcss',
    sourcemap: false,
    assetsInlineLimit: 0,
    rolldownOptions: {
      input: embedded ? fileURLToPath(new URL('./mock/index.html', import.meta.url)) : { index: fileURLToPath(new URL('./mock/index.html', import.meta.url)), simulator: fileURLToPath(new URL('./mock/simulator.html', import.meta.url)) },
      // The embedded route table and manifest repeat every path. Content hashes
      // alone preserve immutable caching without storing source filenames.
      output: installed ? {
        entryFileNames: 'assets/[hash].js',
        chunkFileNames: 'assets/[hash].js',
        assetFileNames: 'assets/[hash][extname]',
        codeSplitting: {groups: [{name: 'l', test: /\/mock\/(catalog-loaders|locales\/en-US)\.ts$/}]},
      } : undefined,
    },
    reportCompressedSize: false
  },
  server: { host: '127.0.0.1', port: 5173, strictPort: true },
  preview: { host: '127.0.0.1', port: 4173, strictPort: true }
  });
});
