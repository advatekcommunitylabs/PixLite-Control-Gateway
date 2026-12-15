# Setup access footer and default administrator code

Date: 11 November 2026. The user requested PrimeVue-style access buttons, both at the bottom of the native setup screen, and an initial administrator code of `000000`.

## Behaviour

The two 216 by 44 pixel outlined buttons share an aligned footer, 16 pixel side margins and gap, eight pixel corners and muted 18 pixel PrimeIcons gear/lock artwork. The icons use the existing pinned PrimeIcons 7 sources and retained MIT notice. Native LVGL renders the visual style; no Vue runtime or new icon package is added. The flat setup background remains unchanged.

Both native administrator entry points use `000000` when no custom administrator record exists. A valid saved custom verifier still takes precedence. A malformed credential record still fails closed. The default cannot reopen a profile protected by a custom code, and an update does not erase that verifier. Following the user's clarification, shared Admin access rejects incorrect codes without a timed lockout. Legacy `admin_retry` flags no longer delay login after a restart, and login does not write those flags. Session expiry, password derivation and the separate operator lock are unchanged. The legacy identity/code partition remains intact for older rollback images; new firmware does not use that old identity field as its initial admin credential. New identity creation records the requested default.

Fresh offline mock profiles and mock factory resets use the same default. Existing saved browser commissioning credentials and custom codes remain until changed or reset. The host-only Load example venue fixture still uses its established `0000` test credential. The native factory-reset feature is not added by this change.

## Local verification

Strict TypeScript, 907 catalogue entries and 88 Node tests passed. The actual native authentication fixtures pass default access, refusal of the retired identity code, custom-code change and restart, default rejection after customization, malformed records and cooldown. The protocol host suite passes. The full native host suite passes with the unchanged 96 KiB UI heap, including pointer access at the new footer positions, code reveal, maximum catalogues and Colour screens.

The first styled candidate used extra image objects and exhausted the existing heap in a Colour render. Its source, frame and failure log are retained locally. The corrected version draws the small icons within the existing buttons' draw callbacks. No heap limit was increased. Optional native frames were inspected for alignment, icon clarity and label fit.

Focused browser checks passed in Chromium, Firefox and WebKit: 25 maintenance and 28 admin/cue checks per engine. Reset explicitly restores `000000` and rejects the old custom credential. The previous expectation that every reset must generate a different initial value was updated for the user's new default-code policy; its failed fixture report is retained. Disposable previews were closed.

The installed web package has ten assets: 422,532 raw bytes, 124,828 gzip bytes and 128,112 stored bytes including its manifest. Existing size limits are retained. The signed release 56 app is 1,445,888 bytes, SHA-256 `ff1223bdcb8cc63a3d7987dce693bbacf2cc43926393f86accbc30b8279f0680`. ESP-IDF 5.5.1 built it successfully. All 54 staged overlay files match source. Signature, board, chip revision, release, profile schema and storage preflight passed.

## Physical verification

Release 56 installed and passed application readback, startup acceptance and a separate restart. Fresh private readback showed no custom admin record on this unit, so the requested default applies. The saved failed-login marker was set, which explained the old restart delay. The subsequent no-delay build ignores that marker. Release 57 was built but superseded before installation when the user requested live brightness and the aligned Display action row. The final combined candidate is release 58; its physical result is recorded separately. No controller, colour-calibration or whole-product qualification is inferred.

The final focused browser run passed 132 checks per engine in Chromium, Firefox and WebKit, covering shared-admin access/reload, reset and session races, local networking/reload, maintenance and cue editing. It verifies that a correct code works immediately after repeated incorrect attempts. Removing the old delay exposed an audit fixture's implicit wait for controller readiness; that fixture now waits for the actual Play control to become enabled before its explicit action, within its existing bounded wait. The initial failed report is retained. Its sign-out and confirmation assertions remain intact.
