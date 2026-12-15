import {existsSync, readFileSync, writeFileSync} from 'node:fs';
import {basename, dirname, join, relative, resolve} from 'node:path';

const root = process.cwd();
const checkOnly = process.argv.includes('--check');
const orange = '#f15a2c';

// Coordinates are deliberately kept beside the source filename. Updating a
// screenshot requires reviewing only its small set of guide-specific callouts.
const annotations = [
  {
    source: 'docs/assets/arduino-flash-guide/00-install-esp32-core.png',
    width: 1920, height: 1032,
    title: 'Espressif ESP32 board package and installed version',
    rectangles: [[48, 376, 315, 180]],
  },
  {
    source: 'docs/assets/arduino-flash-guide/01-open-sketch.png',
    width: 1920, height: 1032,
    title: 'Generated board-specific Arduino sketch',
    rectangles: [[48, 88, 342, 35]],
  },
  {
    source: 'docs/assets/arduino-flash-guide/02-select-board-and-port.png',
    width: 1920, height: 1032,
    title: 'ESP32S3 Dev Module board and connected serial port',
    rectangles: [[112, 279, 420, 70], [766, 311, 318, 38]],
  },
  {
    source: 'docs/assets/arduino-flash-guide/03-tools-settings.png',
    width: 1920, height: 1032,
    title: 'Required ESP32-S3 build settings in the Arduino Tools menu',
    rectangles: [[112, 407, 420, 456]],
  },
  {
    source: 'docs/assets/arduino-flash-guide/04-upload-firmware.png',
    width: 1073, height: 744,
    title: 'Arduino Upload control and compiling status',
    rectangles: [[43, 56, 38, 38], [550, 618, 512, 96]],
  },
  {
    source: 'docs/assets/arduino-flash-guide/05-upload-complete.png',
    width: 1073, height: 744,
    title: 'Successful firmware write and reset messages',
    rectangles: [[48, 580, 1012, 150]],
  },
  {
    source: 'docs/assets/arduino-flash-guide/06-first-boot.png',
    width: 1073, height: 744,
    title: 'Board profile, flash and PSRAM lines in Serial Monitor',
    rectangles: [[49, 627, 1010, 105]],
  },
  {
    source: 'docs/assets/user-guide/01-status-and-pixlite-mk3.png',
    width: 1265, height: 712,
    title: 'Device address, network status and setup progress',
    rectangles: [[58, 75, 1122, 277]],
  },
  {
    source: 'docs/assets/user-guide/02-pixlite-mk3-media.png',
    width: 1265, height: 712,
    title: 'Saved PixLite Mk3 controller and available media',
    rectangles: [[58, 118, 1122, 316]],
  },
  {
    source: 'docs/assets/user-guide/03-input-configuration.png',
    width: 1265, height: 712,
    title: 'Input terminal, contact type, debounce, actions and test control',
    rectangles: [[76, 171, 1098, 348]],
  },
  {
    source: 'docs/assets/user-guide/04-scene-stepping.png',
    width: 1265, height: 712,
    title: 'Scene stepping action and playback repeat mode',
    rectangles: [[88, 311, 535, 177]],
  },
  {
    source: 'docs/assets/user-guide/05-test-colour-fade.png',
    width: 1265, height: 712,
    title: 'RGB colour-fade Test mode action',
    rectangles: [[88, 311, 535, 151]],
  },
  {
    source: 'docs/assets/user-guide/06-intensity-action.png',
    width: 1265, height: 712,
    title: 'GPIO-driven intensity target and value controls',
    rectangles: [[88, 311, 535, 205]],
  },
  {
    source: 'docs/assets/user-guide/07-network-and-recovery.png',
    width: 1265, height: 712,
    title: 'Network settings, recovery guidance and save control',
    rectangles: [[631, 77, 560, 358]],
  },
  {
    source: 'docs/assets/user-guide/08-diagnostics.png',
    width: 1265, height: 712,
    title: 'Diagnostics event log and refresh control',
    rectangles: [[632, 498, 560, 194]],
  },
  {
    source: 'docs/assets/user-guide/09-mobile-status.png',
    width: 375, height: 811,
    title: 'Status information on a phone',
    rectangles: [[10, 60, 345, 575]],
  },
  {
    source: 'docs/assets/user-guide/10-mobile-input.png',
    width: 375, height: 811,
    title: 'Input configuration and test controls on a phone',
    rectangles: [[10, 61, 345, 724]],
  },
  {
    source: 'docs/assets/user-guide/11-mobile-network.png',
    width: 375, height: 811,
    title: 'Network and recovery controls on a phone',
    rectangles: [[10, 61, 345, 490]],
  },
];

function escapeXml(value) {
  return String(value)
    .replaceAll('&', '&amp;')
    .replaceAll('<', '&lt;')
    .replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;');
}

function outputPath(source) {
  const filename = basename(source, '.png');
  return join(dirname(resolve(root, source)), `${filename}-annotated.svg`);
}

function render(annotation) {
  const sourcePath = resolve(root, annotation.source);
  if (!existsSync(sourcePath)) {
    throw new Error(`Guide screenshot is missing: ${annotation.source}`);
  }
  // Embed the source capture so the annotated SVG renders consistently when
  // loaded as an image by GitHub Pages and by local browsers. Some browsers
  // block an SVG image document from loading a second, relative image file.
  const embeddedImage = readFileSync(sourcePath).toString('base64');
  const strokeWidth = Math.max(4, Math.round(annotation.width / 320));
  const radius = Math.max(5, Math.round(annotation.width / 240));
  const rectangles = annotation.rectangles.map(([x, y, width, height]) =>
    `    <rect x="${x}" y="${y}" width="${width}" height="${height}" rx="${radius}"/>`,
  ).join('\n');

  return `<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 ${annotation.width} ${annotation.height}" role="img" aria-labelledby="title description">
  <title id="title">${escapeXml(annotation.title)}</title>
  <desc id="description">Original guide screenshot with Advatek orange rectangles highlighting the relevant controls.</desc>
  <image href="data:image/png;base64,${embeddedImage}" width="${annotation.width}" height="${annotation.height}"/>
  <g fill="${orange}" fill-opacity=".035" stroke="${orange}" stroke-width="${strokeWidth}">
${rectangles}
  </g>
</svg>
`;
}

const drift = [];
for (const annotation of annotations) {
  const destination = outputPath(annotation.source);
  const expected = render(annotation);
  if (checkOnly) {
    if (!existsSync(destination) || readFileSync(destination, 'utf8') !== expected) {
      drift.push(relative(root, destination));
    }
  } else {
    writeFileSync(destination, expected, 'utf8');
  }
}

if (drift.length) {
  throw new Error(
    `Guide annotation assets have drifted:\n${drift.map(path => `  ${path}`).join('\n')}`,
  );
}

console.log(
  `${checkOnly ? 'Validated' : 'Built'} ${annotations.length} annotated guide screenshots.`,
);
