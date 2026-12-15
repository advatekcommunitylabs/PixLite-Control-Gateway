import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { copyInstallerAssets } from './installer-assets.mjs';

const [dependencies, output] = process.argv.slice(2);
if (!dependencies || !output) throw new Error('Supply the Waveshare dependency checkout and the staged gateway site.');
const sourceRoot = fileURLToPath(new URL('../', import.meta.url));
copyInstallerAssets(resolve(dependencies), resolve(output), {sourceRoot, folder: 'usb'});
