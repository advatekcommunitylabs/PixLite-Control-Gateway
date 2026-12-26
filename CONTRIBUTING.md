# Working on PixLite Control Gateway

Start with the [build commands](docs/development.md) and [commissioning tests](docs/commissioning-test-plan.md). Pick one user task. Reproduce it in a fixture before changing a board.

## Follow a cue

A button press, contact edge, OSC number or tile selects a cue. The cue names the destination and action. The board checks the saved identity and current state, then sends the command. A response belongs to that attempt and that controller. Saving settings and testing an output are separate operations.

| If you need to change | Start here | Preserve |
| --- | --- | --- |
| Board selection | [Board profiles](core/boards.json) and [module dependencies](core/modules.json) | Both build resolvers must agree. A chip name cannot select a pin map or recovery image. |
| Playback | [Shared commands](core/pixlite_commands.h) and [cue planning](core/pixlite_cue_plan.h) | Keep raw filenames and stable target identities. Let each target own transport and timeouts. |
| Browser controls | [Cue controls](installer/cue-editor.mjs), [checklist](installer/progress.mjs), [styles](installer/workspace.css) | Pass in supported options, labels and saved state. Keep I/O outside the renderer. |
| Addressing | [OSC settings](installer/osc-settings.mjs), [panel network rules](targets/panel/mock/network.ts) and [installed Ethernet adapter](targets/panel/panel-web/ethernet.ts) | Share syntax. Let the board decide which addresses, interfaces and recovery paths it supports. |
| Configuration | [Device backups](installer/backup-format.mjs) and [portable drafts](installer/config-transfer.mjs) | Version 1 restores to the matching board. Version 2 is a separate host review path for SONOFF and the panel. Never move pairing state. |

## One task, four boards

Use the same questions throughout setup. Which PixLite? What triggers the cue? What should it do? How do I know it was saved? Make a live test a deliberate final choice.

- [SONOFF USB](installer/setup.mjs) handles pairing and learning. The [Ethernet editor](targets/sonoff/web/editor.mjs) links existing inputs. A joined device can have no learned press. A learned press can have no action.
- Both Waveshare variants use [one input editor](targets/contact/web/src/main.ts). Use the capability list returned by the board. Keep GPIO and isolated terminal labels distinct. Preserve independent close and open actions and the autosave indicator.
- The [panel editor](targets/panel/mock/app.ts) produces both host and installed web experiences. Check the installed profile path in [panel-web](targets/panel/panel-web). Page layout, touch locks and local confirmation belong to the physical panel. A browser simulator cannot qualify those features.

## Before adding another module

1. Find two callers with the same rule. Put that rule in one pure helper or renderer and give it a fixture. Prefer an existing module. Keep capability differences at the call site.
2. Browser code should accept translated strings, render user labels as text and keep addresses and protocol tokens readable in both directions. Preserve focus during polling and draft values during validation. Do not infer a capability from an editable product name.
3. Trace packaging. The installer stages a file list, SONOFF embeds a single page, contact embeds compressed HTML in Arduino sketches, and the panel fingerprints its shared inputs. Check the packaged result for each consumer. Never hand-edit generated sketches.
4. Report host checks, browser checks and physical observations separately. Include the tested build, before and after sizes for embedded changes, and any untested equipment. Keep releases and credentials out of the review.

## Good next extractions

- Keep the cue form independent of touchscreen page placement. Reuse the target picker, media selector and repeat choices. Test one controller, a missing file and a mixed group before moving more of the panel editor.
- Give network forms the same field labels and validation feedback. Keep the panel trial and rollback flow separate from a contact board restart. Verify there is no wireless fallback on the Ethernet-only panel.
- Compare playback results per member. Exercise an unavailable second controller, a stale reply and a lost acknowledgement. Avoid building a shared retry loop around a live output.
