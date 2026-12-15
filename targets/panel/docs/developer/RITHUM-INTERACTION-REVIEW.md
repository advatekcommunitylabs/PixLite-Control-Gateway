# Rithum interaction reference and venue adaptation

Reviewed 27 October 2026. Interaction is a user priority. The offline mock now
implements the favourites, direct scene library, area/group picker and contextual
intensity flow below. Browser validation is recorded separately after execution;
this is not a human usability study or native hardware benchmark.

## Observed reference

Rithum describes favourites, scene groups with macro/list/step modes, group or
device level controls, proximity wake and standby hold/double-tap actions. Its
Pro adds Ethernet/PoE and intercom/video. Sources: Rithum Ltd,
[How it works](https://rithumhome.com/how-it-works/) and
[Switch comparison](https://rithumhome.com/compare/), publication dates
unavailable, checked 27 October 2026. These are vendor descriptions, not an
independent usability assessment. The pages do not establish processor
equivalence with the ordered ESP32 panel.

## Proposed venue interaction

Borrow the short route to a familiar task. Retain Advatek branding and PixLite
capability boundaries; do not copy artwork or code or claim feature parity.

| Need | Behaviour | Constraint |
| --- | --- | --- |
| Usual lighting | Six large named favourites, such as Daytime or Evening | Keep six-tile budget and identifiable action/target context |
| Occasional states | Optional marked category opens one list with visible Back | Category is navigation, not a controller group or macro |
| Correct area | Persistent named area/device/group context on adjustment pages | Home cues already bind targets; no redundant target selection |
| Brightness | Large slider, requested number and explicit Apply/Release | Drag previews; observed value and per-target results remain separate |
| Colour | Dedicated wheel and channel sliders | Explicit Apply and verified RGB/W/X layout |
| Feedback | Immediate pressed state, then pending and observed outcome | Press animation is not controller/physical success |
| Mistakes | Visible Back/Cancel before dispatch and honest results after | No generic Undo restoring a guessed lighting state |
| Protected states | Quick ordinary cues, configured prompt for protected cues | Cleaning/Blank protections apply through every route |
| Wake | First touch wakes, then require release before commands | No standby output shortcut or double-tap command by default |
| Visitors | Visible labels/controls without gesture training | A future swipe may duplicate navigation, never be its only route |
| Unattended use | Configured local lock and inactivity handling | Admin and operator unlock stay distinct |
| Problems | Affected target and aged last-known state remain clear | No warning flicker or stale-as-current readings |

Avoid blind cycle buttons initially. External controllers can change lighting,
making the next step surprising. Avoid long-press actions that overload cue taps.
Later shortcuts need an explicit mapping, visible affordance, cancellation/lock
tests and the same protection rules as the normal route.

```mermaid
flowchart LR
    Wake[Wake touch consumed] --> Home[Named favourites]
    Home --> Cue[Tap bound cue]
    Cue --> Protect{Protected?}
    Protect -->|Yes| Confirm[Read and confirm]
    Protect -->|No| Check[Revalidate captured action]
    Confirm --> Check
    Check --> Outcome[Per-target pending and result]
    Home --> Category[Open labelled category]
    Category --> List[Choose named state]
    List --> Cue
    Home --> Levels[Named target and intensity]
    Levels --> Apply[Preview then explicit Apply]
    Apply --> Check
```

Generic cue categories remain proposed, not implemented folders. The implemented
area picker chooses saved controller/group targets and opens their controls.
The direct library reuses existing media validity,
visibility and per-scene/playlist protection so secondary routes cannot expose
hidden/deleted media. Complex setup remains in the web UI; local administration
stays limited and passcode-gated.

## Visual and performance direction

Use spacing, restrained type, hierarchy, few icons and short transitions.
Prefer pre-rendered backgrounds and bounded dirty-area updates over continuous
full-screen blur/video. Preserve reduced motion and black/white contrast on
custom backgrounds.

These control workflows are plausible ESP32-class goals in my engineering
assessment, not measured capacity. Graphics/buffer bandwidth, Ethernet/TLS and
flash contention need combined board measurements; see
[pre-hardware readiness](PRE-HARDWARE-READINESS.md). Do not promise proximity wake
without a confirmed sensor. Audio/video, cloud plugins, weather and climate
control are not added to the PixLite first release.

## Proposed offline usability checks

Use the 480 x 480 mock separately from hardware. Start without explanations and
record wrong taps, backtracking and uncertainty, not only completion. These
checks have not been run as a user study.

1. Wake and select Evening without the wake touch activating a cue.
2. Find an occasional event state and return home.
3. Change the intended area's intensity, cancel, then explicitly apply.
4. Explain a partial result when one group member is offline.
5. Cancel protected Cleaning, then deliberately re-enter and confirm.
6. Recognize missing microSD without losing controller setup.
7. Repeat with long French/Spanish names and custom accents.
8. Recover after another operator changes the controller externally.

Include sleeping, locked and active starts, edge touches, drag release outside a
slider, accidental double taps and input while pending. Reach, viewing angle,
touch feel and speed require the real panel, not a desktop browser claim.
