import {transpileModule, ScriptTarget, ModuleKind} from 'typescript';
interface GuideGroup {label:string;pages:[string,string,string,string][]}
interface GuidePage {source:string;slug:string;label:string;description:string;group:string}
// Adapted from Contact Trigger guide site, commit 37b428909523bf1570f83423e1d005cb2b6b33bc. MIT, Advatek Lighting.
import {createHash} from 'node:crypto';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {
  copyFileSync,
  cpSync,
  existsSync,
  mkdirSync,
  readFileSync,
  rmSync,
  statSync,
  writeFileSync,
} from 'node:fs';
import {dirname, extname, join, relative, resolve, sep} from 'node:path';
import {Marked, Renderer} from 'marked';
import {buildUsbInstaller} from './build-usb-installer.mts';

const root = fileURLToPath(new URL('../',import.meta.url));
const installer: unknown = JSON.parse(readFileSync(resolve(root,'docs-site/installer.json'),'utf8'));
if(!installer || typeof installer!=='object' || !('schemaVersion' in installer) || installer.schemaVersion!==1 ||
   !('model' in installer) || installer.model!=='Portworld YC-SM43P' ||
   !('profile' in installer) || installer.profile!=='395HSD' ||
   !('chip' in installer) || installer.chip!=='ESP32-S3' ||
   !('installEnabled' in installer) || installer.installEnabled!==false ||
   !('status' in installer) || typeof installer.status!=='string' ||
   !('pending' in installer) || !Array.isArray(installer.pending) || installer.pending.length!==3 ||
   !installer.pending.every((item: unknown)=>typeof item==='string'))throw Error('Unreviewed panel installer policy. USB installation must remain disabled.');
const installerStatus=installer.status;
const installerPending=installer.pending as string[];
const checkOnly = process.argv.includes('--check');
const output = resolve(root, checkOnly ? '.local/guide-check' : 'dist/guide');
const repositoryUrl =
  'https://github.com/advatekcommunitylabs/PixLite-Mk3-Touch-Panel';
const sourceRef = process.env.GUIDE_SOURCE_REF || execFileSync('git',['branch','--show-current'],{cwd:root,encoding:'utf8'}).trim() || 'main';
const docsCssSource = resolve(root, 'docs-site/docs.css');
const docsJsSource = resolve(root, 'docs-site/docs.ts');
const docsJs = transpileModule(readFileSync(docsJsSource,'utf8'), {compilerOptions:{target:ScriptTarget.ES2022,module:ModuleKind.None,removeComments:true}}).outputText;
const docsAssetVersion = createHash('sha256')
  .update(readFileSync(docsCssSource))
  .update(docsJs)
  .digest('hex')
  .slice(0, 10);

// The manifest is the documentation site's information architecture. Adding a
// guide here renders the existing Markdown without creating a second source
// of truth for its content.
const groups = JSON.parse(readFileSync(resolve(root,'docs-site/pages.json'),'utf8')) as GuideGroup[];

const pages = groups.flatMap(group =>
  group.pages.map(([source, slug, label, description]) => ({
    source,
    slug,
    label,
    description,
    group: group.label,
  })),
);
const slugs=new Set();
for(const page of pages){
  if(!/^docs\/guide\/[a-z-]+\.md$/.test(page.source)||!/^[a-z-]+$/.test(page.slug)||slugs.has(page.slug))throw Error('Invalid or duplicate guide manifest entry.');
  slugs.add(page.slug);
}
const pageBySource = new Map(
  pages.map(page => [page.source.replaceAll('\\', '/'), page]),
);

function escapeHtml(value: unknown) {
  return String(value)
    .replaceAll('&', '&amp;')
    .replaceAll('<', '&lt;')
    .replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;')
    .replaceAll("'", '&#39;');
}

function stripInlineMarkdown(value: string) {
  return value
    .replace(/!\[([^\]]*)]\([^)]*\)/g, '$1')
    .replace(/\[([^\]]+)]\([^)]*\)/g, '$1')
    .replace(/[*_`~]/g, '')
    .trim();
}

function slugText(value: string, used: Map<string,number>) {
  const base = stripInlineMarkdown(value)
    .toLowerCase()
    .replace(/&(?:#\d+|#x[a-f0-9]+|[a-z]+);/gi, '-')
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-|-$/g, '') || 'section';
  const count = used.get(base) || 0;
  used.set(base, count + 1);
  return count ? `${base}-${count + 1}` : base;
}

function pathInsideWorkspace(path: string) {
  const relativePath = relative(root, path);
  return relativePath && !relativePath.startsWith(`..${sep}`) &&
    relativePath !== '..';
}

const copiedAssets = new Set();

function copyLocalAsset(absolutePath: string) {
  if (!existsSync(absolutePath) || !pathInsideWorkspace(absolutePath) ||
      !statSync(absolutePath).isFile()) return null;
  const repositoryPath = relative(root, absolutePath).replaceAll('\\', '/');
  const destination = join(output, 'files', ...repositoryPath.split('/'));
  if (!copiedAssets.has(repositoryPath)) {
    copiedAssets.add(repositoryPath);
    mkdirSync(dirname(destination), {recursive: true});
    copyFileSync(absolutePath, destination);

    // Keep local SVG image dependencies together when future guide artwork
    // references another asset, so project-relative hosting remains portable.
    if (extname(absolutePath).toLowerCase() === '.svg') {
      const svg = readFileSync(absolutePath, 'utf8');
      for (const match of svg.matchAll(/href="([^"]+)"/g)) {
        const dependency = match[1];
        if (!dependency || dependency.startsWith('#') ||
            /^(?:https?:|data:)/i.test(dependency)) continue;
        copyLocalAsset(resolve(dirname(absolutePath), dependency));
      }
    }
  }
  return `files/${repositoryPath}`;
}

function splitTarget(target: string) {
  const hashIndex = target.indexOf('#');
  const queryIndex = target.indexOf('?');
  const indexes = [hashIndex, queryIndex].filter(index => index >= 0);
  const suffixAt = indexes.length ? Math.min(...indexes) : target.length;
  return [target.slice(0, suffixAt), target.slice(suffixAt)];
}

function rewriteTarget(target: string, source: string, forImage = false) {
  if (!target || target.startsWith('#') ||
      /^(?:https?:|mailto:|tel:|data:)/i.test(target)) {
    return {href: target, external: /^https?:/i.test(target)};
  }

  const [pathPart, suffix] = splitTarget(target);
  const absolute = resolve(dirname(resolve(root, source)), decodeURIComponent(pathPart));
  const repositoryPath = relative(root, absolute).replaceAll('\\', '/');
  const publishedPage = pageBySource.get(repositoryPath);
  if (!forImage && publishedPage) {
    return {href: `${publishedPage.slug}.html${suffix}`, external: false};
  }

  if (forImage) {
    const copied = copyLocalAsset(absolute);
    if (copied) return {href: `${copied}${suffix}`, external: false};
  }

  if (existsSync(absolute)) {
    const view = statSync(absolute).isDirectory() ? 'tree' : 'blob';
    return {
      href: `${repositoryUrl}/${view}/${sourceRef}/${repositoryPath}${suffix}`,
      external: true,
    };
  }
  return {href: target, external: false};
}

function navigation(activeSlug: string) {
  return groups.map(group => `
    <div class="nav-group">
      <b>${escapeHtml(group.label)}</b>
      ${group.pages.map(([, slug, label]) =>
        `<a href="${slug}.html" class="${slug === activeSlug ? 'active' : ''}" ${slug === activeSlug ? 'aria-current="page"' : ''}>${escapeHtml(label)}</a>`,
      ).join('')}
    </div>`).join('');
}

function mobileNavigation(activeSlug: string) {
  return `<select class="mobile-nav" data-mobile-navigation aria-label="Choose a guide">
    ${groups.map(group => `<optgroup label="${escapeHtml(group.label)}">
      ${group.pages.map(([, slug, label]) =>
        `<option value="${slug}.html" ${slug === activeSlug ? 'selected' : ''}>${escapeHtml(label)}</option>`,
      ).join('')}
    </optgroup>`).join('')}
  </select>`;
}

function tableOfContents(markdown: string) {
  const used = new Map();
  const entries = [];
  for (const match of markdown.matchAll(/^(#{2,3})\s+(.+?)\s*#*\s*$/gm)) {
    entries.push({
      depth: match[1].length,
      title: stripInlineMarkdown(match[2]),
      id: slugText(match[2], used),
    });
  }
  if (!entries.length) return '';
  return `<aside class="toc" aria-label="On this page">
    <b>On this page</b>
    ${entries.map(entry =>
      `<a class="depth-${entry.depth}" href="#${entry.id}">${escapeHtml(entry.title)}</a>`,
    ).join('')}
  </aside>`;
}

function renderMarkdown(markdown: string, page: GuidePage) {
  const renderer = new Renderer();
  const usedHeadings = new Map();

  renderer.heading = function ({tokens, depth}) {
    const content = this.parser.parseInline(tokens);
    const plain = content.replace(/<[^>]*>/g, '');
    const id = slugText(plain, usedHeadings);
    return `<h${depth} id="${id}">${content}</h${depth}>\n`;
  };
  renderer.link = function ({href, title, tokens}) {
    const rewritten = rewriteTarget(href, page.source);
    const titleAttribute = title ? ` title="${escapeHtml(title)}"` : '';
    const external = rewritten.external
      ? ' target="_blank" rel="noopener noreferrer"'
      : '';
    return `<a href="${escapeHtml(rewritten.href)}"${titleAttribute}${external}>${this.parser.parseInline(tokens)}</a>`;
  };
  renderer.image = function ({href, title, text}) {
    const rewritten = rewriteTarget(href, page.source, true);
    const titleAttribute = title ? ` title="${escapeHtml(title)}"` : '';
    return `<img src="${escapeHtml(rewritten.href)}" alt="${escapeHtml(text)}"${titleAttribute} loading="lazy">`;
  };

  const marked = new Marked({gfm: true, renderer});
  // Marked emits task-list checkboxes but does not add a class to the list
  // item. Add one here so older browsers can suppress the ordinary
  // bullet without relying on the newer :has() selector.
  return marked.parse(markdown, {async:false})
    .replace(
      /<li><input disabled="" type="checkbox"/g,
      '<li class="task-list-item"><input disabled="" type="checkbox"',
    )
    .replace(
      /<li>✓\s*/g,
      '<li class="static-check"><span class="static-check-mark" aria-hidden="true">✓</span>',
    )
    // GitHub renders these blockquotes as alerts. Marked deliberately stays
    // platform-neutral, so remove the source marker and expose a styling hook.
    .replace(
      /<blockquote>\s*<p>\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*/gi,
      (_, type) => `<blockquote class="alert alert-${type.toLowerCase()}"><p>`,
    );
}

function renderPage(page: GuidePage) {
  const sourcePath = resolve(root, page.source);
  if (!existsSync(sourcePath)) {
    throw new Error(`Documentation site source is missing: ${page.source}`);
  }
  const original = readFileSync(sourcePath, 'utf8');
  const titleMatch = original.match(/^#\s+(.+?)\s*$/m);
  const title = titleMatch ? stripInlineMarkdown(titleMatch[1]) : page.label;
  const markdown = titleMatch
    ? `${original.slice(0, titleMatch.index)}${original.slice(titleMatch.index! + titleMatch[0].length)}`.trim()
    : original;
  const article = renderMarkdown(markdown, page);
  const toc = tableOfContents(markdown);

  const downloadName = `${page.slug}.md`;
  const downloadPath = join(output, 'downloads', downloadName);
  mkdirSync(dirname(downloadPath), {recursive: true});
  copyFileSync(sourcePath, downloadPath);

  const html = `<!doctype html>
<html lang="en-US">
  <head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta name="theme-color" content="#202020">
    <meta name="robots" content="noindex, nofollow">
    <meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' data:; font-src 'self'; connect-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'">
    <meta name="description" content="${escapeHtml(page.description)}">
    <title>${escapeHtml(title)} · Advatek Community Labs</title>
    <link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1 1'%3E%3Cpath fill='%23f15a2c' d='M0 0v1l1-.5z'/%3E%3C/svg%3E">
    <link rel="stylesheet" href="assets/docs.css?v=${docsAssetVersion}">
  </head>
  <body>
    <a class="skip-link" href="#guide-content">Skip to guide</a>
    <header class="topbar">
      <a class="brand" href="index.html" aria-label="Advatek Community Labs Touch Panel guide home">
        <span><img class="guide-logo logo-light" src="assets/advatek-logo-standard.webp" width="150" height="31" alt="Advatek"><img class="guide-logo logo-dark" src="assets/advatek-logo-white.webp" width="150" height="31" alt="Advatek"><b>COMMUNITY LABS</b></span><small>PixLite Mk3<br>Touch Panel</small>
      </a>
      <span class="top-context">Private guide draft</span>
      <div class="top-actions">
        <a class="button" href="preview/simulator.html" target="advatek-touch-preview" rel="noopener">Explore interface ↗</a>
        <a class="button download-markdown" href="downloads/${downloadName}" download>Download Markdown</a>
        <button class="button primary" type="button" data-print>Print / Save PDF</button>
        <button class="button icon-button" type="button" data-theme-toggle aria-label="Change colour theme">◐</button>
      </div>
    </header>
    <div class="layout">
      <nav class="sidebar" aria-label="Guide navigation">${navigation(page.slug)}</nav>
      <main class="page" id="guide-content">
        ${mobileNavigation(page.slug)}
        <header class="hero">
          <p class="eyebrow">${escapeHtml(page.group)}</p>
          <h1>${escapeHtml(title)}</h1>
          <p>${escapeHtml(page.description)}</p>
        </header>
        <div class="draft-note"><strong>Prototype guide</strong><span>Bench firmware exists; a general installer is not available yet. <a href="installation.html">Installation status</a> · <a href="preview.html">Try the offline preview</a></span></div>
        <article class="article">${article}${page.slug==='installation'?`<section class="usb-installer" aria-labelledby="usb-installer-title"><h2 id="usb-installer-title">Browser USB installer</h2><p><strong>Portworld YC-SM43P</strong> · ESP32-S3 · 395HSD profile</p><p role="status">${escapeHtml(installerStatus)}</p><a class="button primary" href="usb/index.html">Open USB installer</a><h3>Required before installation opens</h3><ul>${installerPending.map(item=>`<li>${escapeHtml(item)}</li>`).join('')}</ul><p>Keep the original firmware and each panel's identity. Contact Trigger downloads cannot be installed on this hardware.</p></section>`:''}</article>
        <nav class="page-turns" aria-label="Previous and next guides">${pages.indexOf(page)>0?`<a class="button" href="${pages[pages.indexOf(page)-1].slug}.html">← ${escapeHtml(pages[pages.indexOf(page)-1].label)}</a>`:''}${pages.indexOf(page)<pages.length-1?`<a class="button" href="${pages[pages.indexOf(page)+1].slug}.html">${escapeHtml(pages[pages.indexOf(page)+1].label)} →</a>`:''}</nav>
        <footer class="page-footer">
          <span>Private review · Interface images show example devices</span>
          <a href="${repositoryUrl}" target="_blank" rel="noopener noreferrer">View private repository</a>
          <a href="assets/project-license.txt">License</a>
          <a href="assets/hardware-imagery.txt">Hardware image credits</a>
        </footer>
      </main>
      ${toc}
    </div>
    <script src="assets/docs.js?v=${docsAssetVersion}"></script>
  </body>
</html>`;

  writeFileSync(join(output, `${page.slug}.html`), html, 'utf8');
}

// Output locations are fixed descendants of the workspace. This guard keeps a
// future refactor from turning the clean build into a broad deletion.
if (![resolve(root,'dist/guide'),resolve(root,'.local/guide-check')].includes(output) || !pathInsideWorkspace(output)) {
  throw new Error(`Refusing to clean documentation output outside the workspace: ${output}`);
}
rmSync(output, {recursive: true, force: true});
mkdirSync(join(output, 'assets'), {recursive: true});
cpSync(docsCssSource, join(output, 'assets/docs.css'));
writeFileSync(join(output, 'assets/docs.js'), docsJs);
for(const [source,name]of [['mock/assets/advatek-logo-standard.webp','advatek-logo-standard.webp'],['mock/assets/advatek-logo-white.webp','advatek-logo-white.webp'],['LICENSE','project-license.txt'],['docs/assets/advatek/NOTICE.txt','advatek-brand.txt'],['docs/assets/primeicons/LICENSE','primeicons-license.txt']])copyFileSync(resolve(root,source),join(output,'assets',name));
copyFileSync(resolve(root, 'docs/assets/guide/HARDWARE-NOTICE.md'), join(output, 'assets/hardware-imagery.txt'));
const preview=resolve(root,'dist/web');
if(!existsSync(join(preview,'simulator.html')))throw Error('Build the production web preview first with npm run build.');
cpSync(preview,join(output,'preview'),{recursive:true});
mkdirSync(join(output,'preview/licenses'),{recursive:true});
for(const name of ['project-license.txt','advatek-brand.txt','primeicons-license.txt'])copyFileSync(join(output,'assets',name),join(output,'preview/licenses',name));

for (const page of pages) renderPage(page);
await buildUsbInstaller(output);
writeFileSync(join(output, '.nojekyll'), '', 'utf8');
writeFileSync(join(output,'guide-manifest.json'),JSON.stringify({schema:1,privateReview:true,sourceRef,pages:pages.map(p=>({source:p.source,file:p.slug+'.html'})),reference:'Contact Trigger 37b428909523bf1570f83423e1d005cb2b6b33bc'},null,2)+'\n');

const expected = pages.map(page => join(output, `${page.slug}.html`));
if (expected.some(file => !existsSync(file))) {
  throw new Error('One or more documentation pages were not generated.');
}

const brokenOutputLinks = [];
for (const htmlPath of expected) {
  const html = readFileSync(htmlPath, 'utf8');
  for (const match of html.matchAll(/(?:href|src)="([^"]+)"/g)) {
    const target = match[1];
    if (!target || target.startsWith('#') ||
        /^(?:https?:|mailto:|tel:|data:)/i.test(target)) continue;
    const [pathPart] = splitTarget(target);
    const absolute = resolve(dirname(htmlPath), decodeURIComponent(pathPart));
    if (!existsSync(absolute)) {
      brokenOutputLinks.push(
        `${relative(output, htmlPath)} -> ${target}`,
      );
    }
  }
}
if (brokenOutputLinks.length) {
  throw new Error(
    `Broken generated documentation links:\n${brokenOutputLinks.map(link => `  ${link}`).join('\n')}`,
  );
}

console.log(
  `${checkOnly ? 'Validated' : 'Built'} ${pages.length} documentation pages in ${relative(root, output)}.`,
);
