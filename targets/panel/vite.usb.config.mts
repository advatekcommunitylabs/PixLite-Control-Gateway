// This entry has its own config so USB tooling is never linked into panel flash assets.
import {defineConfig} from 'vite';
import {readFileSync} from 'node:fs';
import {Marked, Renderer} from 'marked';
import {fileURLToPath} from 'node:url';

export default defineConfig({
  root: fileURLToPath(new URL('./docs-site/usb/',import.meta.url)),
  base: './',
  publicDir: false,
  // Both USB kits can run offline. Render the same setup chapter as the
  // Gateway site, without links to sibling chapters absent from the kit.
  plugins: [{
    name: 'panel-setup-manual',
    generateBundle() {
      const source = new URL('./docs/guide/setup.md',import.meta.url);
      this.addWatchFile(fileURLToPath(source));
      const renderer = new Renderer();
      renderer.link = function({tokens}) {return this.parser.parseInline(tokens);};
      const body = new Marked({renderer}).parse(readFileSync(source,'utf8'),{async:false});
      this.emitFile({type:'asset',fileName:'setup.html',source:`<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Touch Panel setup manual | Advatek Community Labs</title>
<style>body{margin:auto;max-width:44rem;padding:1.5rem;border-top:5px solid #f15a2c;font:1rem/1.55 system-ui;color:#353436;overflow-wrap:anywhere}th,td{text-align:left;vertical-align:top;padding:.5rem;border-bottom:1px solid #ddd}h2{margin-top:1.5em}</style>
<main><strong>ADVATEK COMMUNITY LABS / Touch Panel</strong>${body}</main></html>`});
    },
  }],
  build: {target:'es2022',emptyOutDir:false,modulePreload:{polyfill:false}},
});
