# Offline venue-flow validation

27 October 2026. Browser mock only; no panel firmware, device transport or
physical lighting qualification is claimed.

## Implemented interaction

The six bound favourites retain direct cue operation. Browse scenes opens the
existing scene/playlist catalogue in a focused view. Areas & groups chooses
saved groups or individual controllers, without configuration or discovery.
Its overview links to media and intensity, with visible Back navigation.

Selection and slider staging send no action. Explicit Play/Apply reuse the
existing per-target dispatch, visibility and protected-file rules. A favourite
carries its bound target into adjustments. The library shows the matching last
action result and prevents repeat Play while that action is busy. First touch
still wakes only. Single-controller operation avoids a redundant area chooser.

No configuration schema, controller model, firmware or transport was changed.
Advatek palette, logos and pinned PrimeIcons remain in use.

## Executed checks

| Check | Result |
| --- | --- |
| Strict TypeScript and Vite host/embedded builds | Passed before and after visual-review corrections |
| Locale catalogue / placeholders | Final build passed 872 messages in English (US), French Beta and Spanish Beta |
| Unit suite | 67 passed on the initial UI batch; model/type sources unchanged by the subsequent UI corrections |
| Initial focused browser regressions | 21 evaluations, 471 assertions, zero reported errors |
| Final corrected venue flow | 38 assertions per browser, 114 total, zero reported errors |
| Embedded package | 118,297 bytes including manifest, 115.5 KiB against the 128 KiB repository guard |
| Cleanup | Disposable previews, browser contexts and browser instances closed normally; no retained test listeners |

Browsers: Chromium 151.0.7922.34, Firefox 153.0 and WebKit 26.5. The initial
focused set covered venue flow/operation, media protection including reload,
scene lists, colour and startup. The final set reran the changed venue flow
after correcting area-row wording, compact target labels and action feedback.

[Venue-flow evaluator](../tests/mock-venue-flow-evaluate.js) checks navigation,
group/individual selection, no output on selection/drag, captured-target apply,
release, protection/cancel, hidden commands, missing microSD, French/Spanish
layout and single-controller simplification. Four panel screenshots were also
visually inspected. Raw host process and test evidence is retained privately.

## Remaining gates

The complete responsive/guide/browser regression matrix has not yet been rerun
on this updated UI. It remains required before the conditional repository push.
The separate paired-controller scene/playlist validation, exact restoration,
independent shutdown and fixture cleanup also remain pending. Existing passes
must not be relabelled as a complete current-source or native-panel pass.

The size guard measures packaged web assets, not physical flash allocation.
Rendering, touch feel, panel memory/latency, Ethernet, boot, firmware updates
and recovery still need the exact delivered board and implementation.

## Cue navigation checkpoint

Horizontal paging passed 16 navigation and 15 startup checks plus seven real
pointer cases in each of Chromium, Firefox and WebKit (114 checks). The first
run exposed an outdated startup test that read only the cue grid's own inert
attribute. The corrected test checks every cue's inert ancestor during startup
and its absence after readiness, retaining the synthetic-click output guard.
The browser test driver now aborts external requests and blocks service workers.
Strict checking passed. All test previews and processes stopped normally.

The subsequent chevron icons and direct media-browser cleanup are source-only
and have not been built or tested. Their pending build and focused regression
are deferred until the coordinated test window, no earlier than 27 October
2026 at 23:36:53 UTC. Earlier results do not qualify these newer changes.
The existing assessment tab still displays the earlier validated navigation
build. No new commit or push has been made.

Further source-only refinements simplify Intensity and More. More now groups
networking under Admin settings, combines browser instructions with the address,
and exposes the screen lock only when a code is configured. The unconfigured
setup screen retains its direct gated Network entry. Network/admin test journeys
and user-guide paths have been updated, without changing their code, validation
or rollback requirements. These refinements are part of the same deferred,
unvalidated candidate.

The latest source-only maintenance refinement adds Backups & reset under local
Admin settings, web-export guidance and a gated, acknowledged 30-second reset.
Configured browser access now hides the initial code until explicit reveal and
hides it again after 30 seconds. Custom credentials are never displayed. Reset
rotates panel credentials and clears panel setup without changing simulated
controller playback or media. A disposable maintenance evaluator has been added
to the deferred batch. None of these additions has been executed, built or
browser-validated yet; the existing assessment profile has not been reset.

The subsequent menu-transition candidate adds short directional section entry,
keeps bottom navigation stationary and retains dialog fade/dimming. A new
menu-motion evaluator covers direction, repeated selection, immediate input,
no output dispatch and dialog isolation. The host driver will run it with
normal and reduced motion. These are unexecuted source additions in the same
deferred candidate, not an extension of the earlier passing result.

The latest wake-screen refinement is also source-only: a 200 ms entry fade,
160 ms outgoing fade with a short controls/passcode overlap, inert visual-only
copy and repeated-input guard for 240 ms. Reduced motion stays immediate.
The new wake-motion evaluator is queued for normal and reduced motion, including
locked wake, no dispatch, fast repeated input and stale-completion avoidance.
No new tests, browser refresh or hardware check has run for this candidate.

Device-wide consistency is a further source-only refinement: shared motion tokens,
stable navigation-only modal keys, context fades, local admin/network subpage
fades, splash entry and return from dialogs/lock. Typed values, acknowledgements
and live readings are excluded from keys to prevent animation replay. The new
surface-motion evaluator covers subpages, typing, cancellation, context changes,
no output and reduced motion. The expanded focused driver/pins remain unexecuted
and need fresh source review before the coordinated test batch. Earlier passes
cannot be applied to this current source.

The latest CSS-only refinement removes native application scrollbar chrome from
panel lists and web widgets, including Configure cues. It preserves overflow,
focus scrolling and range-input controls, and removes the superseded thin-track
rules. No new runtime logic or implementation-mirroring test was added for this
reversible styling change. Existing list reachability/layout and browser suites
remain pending on the current source; no preview refresh has occurred.

Independent static review of the expanded candidate found an unsafe startup
click lookup when no data-action ancestor exists. The path-only review request
was withdrawn before a minimal Element/optional-access guard correction. The
held-asset startup evaluator now clicks background, text and a text-node target,
checking for window errors, rejected promises and output changes. The revised
candidate requires renewed review/capture; this is not an executed pass.

Review also requested explicit negatives for a saved revision changing during a
reset review, replay of a consumed reset intent and an injected custom-code
reveal. These cases are now authored but unexecuted. Request revision 2 was
withdrawn before the test-only additions; revision 3 awaits graph expansion and
independent review. The small selected source list is not a complete binding:
executed reloads, configuration/tool/type-check closure, licences, installed
dependencies, browser bytes and inherited overrides must be covered or bounded
by the independently reviewed launcher before any run.


28 October, source only: the direct human request adds a delayed host Panel
preview reveal. Initial HTML reserves the preview space but hides and disables
it. Document load plus completed local startup starts a two-second settling
period, then a 200ms opacity fade; reduced motion skips the fade. Web route
changes receive a 160ms content entry. Existing panel menu/cue swipe motion stays.
The new workspace-reveal evaluator authors desktop/mobile initial-hidden, delay,
layout-preservation, accessibility, no-output and repeat-startup checks, with
normal/reduced replay in the deferred runner (now19 evaluator files). Drivers
wait for host reveal before pointer work. Request revision4 was archived before
these edits; revision5 needs fresh delta review, full graph capture and Root
allocation. No build, typecheck, parser, test, capture, preview refresh, hardware
or push occurred. Capture-guard/unit-parent/test sources remain unchanged.

Existing responsive/guide/capture drivers also await the delayed host reveal
before interactions or screenshots. These are source-only readiness changes;
no capture, guide, responsive or browser check was run.

Independent static review accepted the revision5 product presentation changes
but found its new nested-frame evaluator incompatible with production CSP and
sharing parent storage/BroadcastChannel. Revision5 and that test source were
archived before correction. Revision6 replaces it with driver-owned fresh
contexts/pages at1440/390, normal/reduced, each with pre-navigation observation,
exact-origin request blocking, service workers blocked and finally closure.
No CSP relaxation or product logic change was made for the test. All checks
remain authored/unrun; independent replacement-test review is pending.

28 October: Root completed and accepted stopped release for sixteen synthetic
extracted capture-guard unit tests. Outer, parent and test exits were normal;
Root recorded unchanged six bound inputs and absent owned processes. This
qualifies those guard-function cases only. No actual graph capture, Node/npm,
app, browser, network, controller or profile operation was part of this run.
The current UI source, effective environment and complete runtime/browser graph
still need separate capture/admission and actual build/browser validation.
