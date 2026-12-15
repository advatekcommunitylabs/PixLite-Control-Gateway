import { createHash } from 'node:crypto';
import { readFile, writeFile } from 'node:fs/promises';
import { chromium } from 'playwright';

const output = process.argv[2];
if (!output) throw new Error('Supply the generated artwork header path.');

const root = new URL('../', import.meta.url);
const icons = new URL('docs/assets/primeicons/', root);
const manifest = JSON.parse(await readFile(new URL('sources.json', icons), 'utf8')) as {
  commit: string;
  files: { file: string; sha256: string }[];
};
const commit = '8257188285aea5a50ebbd340d71c9f673e8c0323';
if (manifest.commit !== commit) throw new Error('Review the PrimeIcons revision before embedding it.');

async function checkedBytes(url: URL, digest: string | undefined) {
  const bytes = await readFile(url);
  if (createHash('sha256').update(bytes).digest('hex') !== digest) {
    throw new Error(`Artwork checksum mismatch for ${url.pathname}`);
  }
  return bytes;
}

const art = await Promise.all(['play', 'list', 'stop', 'arrow-right', 'th-large', 'server', 'sliders-h', 'cog', 'chevron-right', 'moon', 'lock', 'palette', 'replay'].map(async name => {
  const file = `${name}.svg`;
  const bytes = await checkedBytes(new URL(file, icons), manifest.files.find(entry => entry.file === file)?.sha256);
  const size = name === 'chevron-right' ? 28 : name === 'lock' ? 18 : 24;
  return { name: name.replaceAll('-', '_'), src: `data:image/svg+xml;base64,${bytes.toString('base64')}`,
    width: size, height: size, flip: false, whiteLogo: false };
}));
art.push({ ...art.find(entry => entry.name === 'cog')!, name: 'cog_small', width: 18, height: 18 });
const chevron = art.find(entry => entry.name === 'chevron_right')!;
art.push({ ...chevron, name: 'chevron_left', flip: true });
const logo = await checkedBytes(new URL('mock/assets/advatek-logo-white.webp', root),
  '377eb2fac2f80b1dfefa3c3e344184e1f493de9c2f728ec559f430517594046a');
art.push({ name: 'advatek_logo', src: `data:image/webp;base64,${logo.toString('base64')}`,
  width: 144, height: 29, flip: false, whiteLogo: true });
art.push({ name: 'advatek_setup_logo', src: `data:image/webp;base64,${logo.toString('base64')}`,
  width: 192, height: 39, flip: false, whiteLogo: true });

// The native accent comes from the same palette as both browser workspaces.
const css = (await Promise.all(['../../installer/workspace.css', 'mock/styles.css']
  .map(path => readFile(new URL(path, root), 'utf8')))).join('\n');
function colour(selector: string, property: string) {
  const start = css.indexOf(`${selector}{`);
  if (start < 0) throw new Error(`Missing browser styling block ${selector}`);
  const block = css.slice(start + selector.length + 1, css.indexOf('}', start));
  const match = block.match(new RegExp(`(?:^|;)\\s*${property}:\\s*#([0-9a-f]{6}|[0-9a-f]{3})\\s*(?:;|$)`, 'im'));
  if (!match) throw new Error(`Missing browser colour ${selector} ${property}`);
  return '0x' + (match[1].length === 3 ? [...match[1]].map(digit => digit.repeat(2)).join('') : match[1]);
}

const colours = {
  PANEL_ORANGE: colour(':root', '--orange'),
  PANEL_BACKGROUND: colour('.panel-screen', 'background'),
  PANEL_TEXT: colour('.panel-screen', 'color'),
  PANEL_MUTED: colour('.panel-screen', '--p-muted'),
  PANEL_LINE: colour('.panel-screen', '--p-line'),
  PANEL_SURFACE: colour('.panel-screen button', 'background'),
  SETUP_ADDRESS: colour('.p-setup-address', 'background'),
  SETUP_LABEL: colour('.p-setup-label', 'color'),
  SETUP_MESSAGE: colour('.p-setup-message p', 'color'),
  SETUP_NETWORK: colour('.p-setup-message small', 'color'),
  SETUP_BUTTON: colour('.p-setup-actions button', 'background'),
};
const browser = await chromium.launch();
try {
  const page = await browser.newPage({ offline: true, serviceWorkers: 'block' });
  await page.route('**/*', route => route.abort());
  const header = Object.entries(colours).map(([key, value]) => `#define ${key} ${value}`);
  header.push('#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP', '#error "Panel artwork requires native RGB565 colour order"', '#endif');
  for (const image of art) {
    const alpha = await page.evaluate(async ({ src, width, height, flip, whiteLogo }) => {
      const image = new Image();
      image.src = src;
      await image.decode();
      if (whiteLogo && (image.naturalWidth !== 240 || image.naturalHeight !== 49)) {
        throw new Error('Unexpected dimensions for the white Advatek logo.');
      }
      const canvas = document.createElement('canvas');
      canvas.width = width;
      canvas.height = height;
      const context = canvas.getContext('2d');
      if (!context) throw new Error('Canvas 2D is unavailable.');
      if (flip) context.setTransform(-1, 0, 0, 1, width, 0);
      context.drawImage(image, 0, 0, width, height);
      const rgba = context.getImageData(0, 0, width, height).data;
      const mask: number[] = [];
      for (let i = 0; i < rgba.length; i += 4) {
        if (whiteLogo && rgba[i + 3] && (rgba[i] !== 255 || rgba[i + 1] !== 255 || rgba[i + 2] !== 255)) {
          throw new Error('The logo must be white wherever visible for alpha-only conversion.');
        }
        mask.push(rgba[i + 3]);
      }
      return mask;
    }, image);
    if (alpha.length !== image.width * image.height || !alpha.includes(0) || !alpha.some(value => value > 128)) {
      throw new Error(`Invalid alpha mask for ${image.name}`);
    }
    const symbol = `art_${image.name}`;
    // LVGL 8.4's masked A8 path has no A8 conversion branch. Icons can be
    // clipped by buttons and scroll lists; use its RGB565 + alpha path instead.
    // Keep full-screen logos as compact masks and preserve 8-bit antialiasing.
    const pixels = image.whiteLogo ? alpha : alpha.flatMap(value => [255, 255, value]);
    header.push(`\nstatic const uint8_t ${symbol}_pixels[] = {`);
    for (let i = 0; i < pixels.length; i += 16) {
      header.push('    ' + pixels.slice(i, i + 16).join(', ') + ',');
    }
    header.push('};', `static const lv_img_dsc_t ${symbol} = {`,
      `    .header = { .cf = ${image.whiteLogo ? 'LV_IMG_CF_ALPHA_8BIT' : 'LV_IMG_CF_TRUE_COLOR_ALPHA'}, .w = ${image.width}, .h = ${image.height} },`,
      `    .data_size = sizeof(${symbol}_pixels), .data = ${symbol}_pixels,`, '};');
  }
  await writeFile(output, `/* Generated from the mock CSS, Advatek white logo and PrimeIcons ${commit}. */\n${header.join('\n')}\n`, 'ascii');
} finally {
  await browser.close();
}
