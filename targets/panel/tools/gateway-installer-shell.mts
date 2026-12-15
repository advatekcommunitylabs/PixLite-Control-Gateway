import { cp, readFile, writeFile } from 'node:fs/promises'
import { resolve } from 'node:path'

export async function includeGatewayInstaller(panelRoot: string, output: string, mode: 'update' | 'stock') {
  const source = resolve(panelRoot, '../../installer')
  let html: string
  try {
    html = await readFile(resolve(source, 'index.html'), 'utf8')
  } catch (error) {
    // A standalone Touch Panel checkout keeps its original offline entry point.
    if ((error as NodeJS.ErrnoException).code === 'ENOENT') return
    throw error
  }
  const slot = `data-panel-${mode}=""`
  if (html.split(slot).length !== 2) throw Error('The shared installer is missing its Touch Panel slot.')
  await Promise.all([
    writeFile(resolve(output, 'index.html'), html.replace(slot, `data-panel-${mode}="usb/"`), {flag: 'wx'}),
    ...['installer.css', 'workspace.css', 'theme.mjs', 'select-board.mjs'].map(file => cp(resolve(source, file), resolve(output, file))),
  ])
}
