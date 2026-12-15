import { readFile } from 'node:fs/promises';

const readJSON = async name => JSON.parse(await readFile(new URL(name, import.meta.url), 'utf8'));
const [boards, modules] = await Promise.all([readJSON('./boards.json'), readJSON('./modules.json')]);

export async function gatewayRelease() {
  const header = await readFile(new URL('./gateway_release.h', import.meta.url), 'utf8');
  const version = /^#define PIXLITE_GATEWAY_VERSION "((?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*))"\r?$/m.exec(header)?.[1];
  const suffix = /^#define PIXLITE_GATEWAY_RELEASE_SUFFIX "((?:-(?:bench|beta)\.\d+)?)"\r?$/m.exec(header)?.[1];
  if (!version || version.length > 31 || suffix === undefined) throw Error('Invalid shared Gateway release.');
  return { version, packageVersion: version + suffix };
}

export function boardSources(id, target) {
  const board = Object.hasOwn(boards, id) ? boards[id] : undefined;
  if (board?.target !== target || !Array.isArray(board.modules) || !board.modules.length ||
      !['panel-usb', 'esp-web-tools'].includes(board.installer)) {
    throw Error(`Missing ${target} build profile for ${id}.`);
  }
  const files = [];
  const included = new Set();
  for (const name of board.modules) {
    const spec = typeof name === 'string' && Object.hasOwn(modules, name) ? modules[name] : undefined;
    if (!spec || typeof spec !== 'object' || Array.isArray(spec)) throw Error(`Unknown module ${name} for ${id}.`);
    if (included.has(name)) throw Error(`Duplicate module ${name} for ${id}.`);
    const { files: sources, requires = [] } = spec;
    if (!Array.isArray(sources) || !sources.length) throw Error(`Missing source files for ${name} on ${id}.`);
    if (!Array.isArray(requires) || requires.some(dependency => typeof dependency !== 'string')) {
      throw Error(`Invalid prerequisites for ${name} on ${id}.`);
    }
    for (const dependency of requires) {
      if (!included.has(dependency)) throw Error(`Module ${name} requires ${dependency} earlier in ${id}.`);
    }
    included.add(name);
    files.push(...sources);
  }
  // Both vendor SDK overlays copy these sources into a flat application directory.
  if (files.some(file => typeof file !== 'string' || !/^[A-Za-z0-9_]+\.[ch]$/.test(file)) ||
      new Set(files).size !== files.length) {
    throw Error(`Invalid or duplicate shared source for ${id}.`);
  }
  return { board, files };
}
