import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { test } from 'node:test'

const drawings = [
  'targets/panel/docs/assets/guide/portworld.svg',
  ...['waveshare', 'input-edge', 'dry-contact', 'poe-switch', 'isolated-module']
    .map(name => 'targets/contact/docs/assets/hardware-schematics/' + name + '.svg'),
]

test('hardware drawings stay accessible and independent of supplier photos', async () => {
  for (const path of drawings) {
    const svg = await readFile(new URL('../' + path, import.meta.url), 'utf8')
    assert.match(svg, /<title>[^<]+<\/title>/, path)
    assert.match(svg, /<desc>[^<]+<\/desc>/, path)
    // A cropped SVG can still contain the entire original product photograph.
    assert.doesNotMatch(svg, /<image\b|data:image|base64,|(?:href|src)\s*=|url\s*\(/i, path)
  }
})
