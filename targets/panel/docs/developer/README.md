# Developer documentation

The [user guide](../guide/index.md) covers ordering, setup and everyday operation.
Implementation decisions, hardware qualification and validation evidence belong
in the documents below, outside the generated guide navigation.

- [TypeScript development](../TYPESCRIPT.md): strict configuration, runtime
  boundaries, compile-only contracts and the complete offline test suite.

## Hardware and installation

- [Current release audit](RELEASE-AUDIT-2026-11-15.md): Identify successor,
  ADAR coexistence regression, complete installed tests and publication gate.

- [Public beta readiness](PUBLIC-BETA-READINESS.md): requested Community beta
  identity, remaining acceptance gates and Labs listing handoff.

- [Work before the panel arrives](PRE-HARDWARE-READINESS.md): current gaps,
  reusable host evidence and the native acceptance handoff.
- [Board intake and supplier questions](BOARD-INTAKE.md): exact-revision evidence
  template and an unsent supplier questionnaire.
- [Installation implementation and qualification](INSTALLATION-READINESS.md):
  browser USB installer structure, offline fallback, provisioning/recovery
  requirements and current bench evidence.
- [Hardware qualification](../HARDWARE.md): supplier claims, exact-board checklist,
  driver/pin/memory questions, power/mounting verification and bring-up sequence.
- [Firmware updates](../FIRMWARE-UPDATES.md): image validation, OTA slots,
  authenticity, boot confirmation, rollback and recovery.
- [Sources and evidence limits](../SOURCES.md): reference provenance and dated
  inspection limits. Supplier imagery is not delivered-board evidence.

## Interface implementation

- [Global interface accent](VALIDATION-GLOBAL-ACCENT-2026-11-14.md): shared
  web/native setting, profile migration and recovery compatibility.


- [Custom login and Cues logo](VALIDATION-CUSTOM-LOGO-2026-11-14.md): upload
  limits, shared native pixels, storage recovery and offline verification.


- [Panel parity checklist](PANEL-PARITY.md): current native and installed web coverage and the remaining bench gates.

- [Rithum interaction reference](RITHUM-INTERACTION-REVIEW.md): task-first venue
  controls, gesture decisions and proposed usability checks.
- [Offline venue-flow validation](../VENUE-FLOW-VALIDATION-2026-10-27.md):
  implemented interaction, focused three-browser evidence and remaining gates.
- [Web/native/firmware boundary](FIRMWARE-BOUNDARY.md): draft ownership,
  settings/action/state semantics and port acceptance requirements.
- [Implementation notes moved from the guide](GUIDE-IMPLEMENTATION-NOTES.md).
- [Architecture](../ARCHITECTURE.md), [plan](../PLAN.md) and [backlog](../BACKLOG.md).
- [Network and administrator access](../NETWORK.md).
- [Connection and media handling](../CONNECTION-AND-MEDIA.md).
- [Venue controls and monitoring](../VENUE-OPERATION.md).
- [Color channels and white-role mapping](../COLOUR-PAGE.md).
- [Protected actions](../PROTECTED-ACTIONS-AND-PALETTES.md).
- [Admin access and cues](../ADMIN-AND-CUES.md).
- [Display and lock](../DISPLAY-AND-LOCK.md), [startup](../STARTUP.md) and
  [localization](../LOCALIZATION.md).

## Build and validate

- [Guide website build, privacy and browser checks](../../docs-site/README.md).
- [Embedded web asset packaging](../WEB-ASSETS.md).
- [SPA preview and Simulator workflow](../WEB-WORKSPACE.md), including fixture ownership and browser evaluators.
- [Offline mock boundary](../OFFLINE-MOCK.md) and [validation requirements](../VALIDATION.md).
- [Guide validation record](../GUIDE-VALIDATION-2026-10-25.md).
- [SPA wording and Simulator validation](../SPA-VALIDATION-2026-10-25.md).
- [Merge audit and dependency review](../CODE-AUDIT-2026-10-25.md).

Keep the repository private. The guide has no firmware download, qualified
flashing recipe or public hosting. Do not turn a description of the intended
user workflow into a claim of hardware completion.
