import { writeFile } from 'node:fs/promises';
import model from '../mock/model.ts';
import type { RuntimeMap } from '../mock/types.ts';

const config = model.defaults();
const errors = model.validateConfig(config);
if (errors.length) throw new Error(errors.join('\n'));

const runtime: RuntimeMap = Object.fromEntries(config.targets.map(({id}) =>
  [id, {catalogue: model.media[id], sdInserted: true}],
));
const home = config.pages.findIndex(page => page.id === config.display.home);
if (home < 0) throw new Error('The default firmware layout needs a home page.');

function cString(text: string, maximum = 24): string {
  const bytes = Buffer.from(text, 'utf8');
  if (!bytes.length || bytes.length > maximum || text.trim() !== text || bytes.some(byte => byte < 32 || byte > 126)) {
    throw new Error('Unsupported display label in the default firmware layout.');
  }
  return '"' + [...bytes].map(byte =>
    byte >= 32 && byte <= 126 && byte !== 34 && byte !== 63 && byte !== 92
      ? String.fromCharCode(byte)
      : '\\' + byte.toString(8).padStart(3, '0'),
  ).join('') + '"';
}

const pages = config.pages.map(page => {
  const cues = page.cues.filter(cue => model.cueVisible(config, cue, runtime));
  const entries = cues.map(cue => {
    const accent = model.resolveAccent(config, cue.accent, cue.accentMode);
    const target = cue.target.startsWith('group:')
      ? config.groups.find(group => group.id === cue.target.slice(6))
      : config.targets.find(entry => entry.id === cue.target);
    if (!target) throw new Error(`Missing target for default cue ${cue.id}`);
    return `        { ${cString(cue.id)}, ${cString(cue.label)}, ${cString(cue.icon)}, ${cString(target.name)}, 0x${accent.slice(1)} },`;
  });
  if (!entries.length) entries.push('        { 0 },');
  return `    { ${cString(page.id, 64)}, ${cString(page.name)}, ${cues.length}, {\n${entries.join('\n')}\n    } },`;
});

const output = process.argv[2];
if (!output) throw new Error('Supply the generated header path.');
await writeFile(output,
  `/* Generated from the validated Advatek simulation defaults. */\n` +
  `static const size_t initial_cue_page = ${home};\n` +
  `static const unsigned initial_panel_brightness = ${config.display.brightness};\n` +
  `static const unsigned initial_panel_idle_minutes = ${config.display.idle};\n` +
  `static const unsigned initial_panel_wake_enabled = ${config.display.appearance.wakeEnabled ? 1 : 0};\n` +
  `static const unsigned initial_panel_power_page_enabled = ${config.display.powerPageEnabled ? 1 : 0};\n` +
  `static const unsigned initial_panel_colour_page_enabled = ${config.display.colourPageEnabled !== false ? 1 : 0};\n` +
  `static const char initial_panel_wake_title[] = ${cString(config.display.appearance.wakeTitle, 40)};\n` +
  `static const cue_page_t cue_pages[] = {\n${pages.join('\n')}\n};\n`, 'ascii');
