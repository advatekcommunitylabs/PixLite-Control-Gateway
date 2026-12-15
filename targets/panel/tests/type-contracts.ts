// Compile-only negative cases: each directive must correspond to an actual type error.
import model from '../mock/model.ts';
import type { Command, MediaType, ApplyAction, DeviceRuntime } from '../mock/types.ts';
import { parsePreviewMessage } from '../mock/preview-message.ts';

const config = model.defaults();
config.display.language = 'fr';
// @ts-expect-error Only the three supported languages can be saved.
config.display.language = 'de';
// @ts-expect-error Brightness is numeric, even though form controls contain text.
config.display.brightness = '85';
// @ts-expect-error A cue cannot issue an arbitrary command.
config.pages[0].cues[0].action = 'restart';
// @ts-expect-error Protocol credentials do not belong in saved target configuration.
config.targets[0].password = 'fixture';
const command: Command = 'colour';
// @ts-expect-error Commands and media types are distinct.
const media: MediaType = command;
const network = model.networkDefaults();
network.ethernet.mode = 'static';
// @ts-expect-error Wireless setup is not an available network mode.
network.uplink = 'wifi';
// @ts-expect-error Only automatic or static Ethernet is supported.
network.ethernet.mode = 'automatic';
const layout = model.colourLayout(config, 'facade', {});
// @ts-expect-error Unavailable colour layouts have no usable channel labels.
layout.labels.map(label => label);
if (layout.available) layout.labels.map(label => label.toUpperCase());
const apply: ApplyAction = (runtime: DeviceRuntime) => { runtime.pixels = 50; };
// @ts-expect-error Output intensity remains numeric throughout dispatch.
const invalidApply: ApplyAction = runtime => { runtime.pixels = '50'; };
// Parsed/imported content remains unknown until the existing runtime validator accepts it.
const imported: unknown = { kind: 'invalid' };
model.restore(imported);
void media; void apply; void invalidApply;
const message = parsePreviewMessage(imported, 'this-preview');
if (message?.type === 'runtime' || message?.type === 'profile') {
  // @ts-expect-error A valid envelope does not validate or authenticate state contents.
  const runtime: DeviceRuntime = message.value;
  void runtime;
}
