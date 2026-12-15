# Colour, Live and powered-output monitoring

Offline implementation checkpoint, 23 October 2026. All actions and readings in the browser mock are simulated. No transport or live integration is implemented.

## Control behaviour

The panel has an optional dedicated Colour page with a wheel and RGB/RGBW/RGBWX channel sliders. Controls offers Play, Intensity and Live. See [Colour page](COLOUR-PAGE.md) for explicit RGBCCT white assignment, layout compatibility and optional visibility. Device detail also opens the selected device's media browser. The web Output controls page offers scene/playlist selection, manual output intensity, a colour picker, validated six-digit hex entry, RGB sliders, presets, target selection and mode readback. Targets may be individual devices or saved groups. Selection is a local preview until Play, Apply colour or Set override is pressed. Actions follow the existing per-target in-flight guard, preflight block and Sending/Accepted/Verified/Failed/Unknown result model. There is no automatic retry. Draft preview disables output controls on both surfaces.

The media browser switches between scenes and playlists and supports Play once or Loop. For groups it lists the intersection of filenames present on all selected controllers. Matching filenames do not establish identical file contents. Different files per member remain available through configured cues. Changing target or media type invalidates unavailable selections without playing anything. The playback fixture records the repeat choice; it does not simulate file duration or natural playback completion.

A missing microSD card greys out and disables media type, file, repeat and Play controls on both surfaces. An explicit error identifies affected controllers. The target selector stays usable so the user can select another device. Unknown card state also blocks media and is labelled unavailable rather than assumed present. Both direct playback and cached scene/playlist cues check all selected members before dispatch. A card removed while an action is in flight makes that member fail without applying playback or retrying. Reinsertion restores selection without replay. Colour playback, Live and intensity do not require a card.

Simulator simulates insertion/removal with a runtime-only `sdInserted` fixture. No card status is persisted or exported, and no hardware storage state is queried or changed. A real adapter must resolve readiness from the documented storage status (`status.store`, section 7.14.1.2) and distinguish absence, unknown state and other card faults. This boolean mock does not model formatting, full media, filesystem errors or ongoing playback impairment after physical removal.

Manual intensity controls are independent for Pixels and Aux 1 and can be used in Live or playback mode. Aux is offered only when `config:auxPort.mode[0]` is `DMX512Out` for every selected controller. Input, disabled or unknown Aux modes are excluded. A mixed group cannot silently skip ineligible members. Simulator can simulate Aux mode changes for this demonstration; this changes runtime fixture state only and is not an actual configuration write or a saved setting. Mode changes are blocked while that target has an in-flight simulated action.

API terminology matters: section 7.11 calls manual API control `progInt`, or programmed intensity. Live intensity in the glossary is DMX-channel-driven. This mock models manual programmed intensity and release of its priority override. It does not transmit sACN, Art-Net or DMX, and does not add a separate API live-intensity setter. A configured network intensity source can take priority after release, so the stored manual value is not proof of effective output brightness.

Return to Live is explicit and preserves programmed intensity values and priority overrides. It changes the playback mode, not intensity priority, network configuration or a controller's configured input source. Colour playback is separate from Administrator test-data mode. The mock supports 8-bit RGB, RGBW and RGBWX channel arrays, including explicit RGBCCT white-role mapping. Mixed layouts are blocked. It does not implement 16-bit colour or physical CCT calibration.

## Monitoring behaviour

Power & fuses is read-only and available from a powered device's panel detail when enabled under web Panel pages. Diagnostics replaces the redundant web telemetry view. Monitoring is selected per device, not aggregated across a group. Profiles are immutable fixtures keyed to fixture identity, so an editable product name or imported configuration cannot grant capabilities.

- Facade, A4-S fixture: four electronic fuse outputs, current, bank voltage and output voltage.
- Garden, E16-S fixture: powered-output monitoring unavailable.
- Studio, A16-S fixture: sixteen physical fuse outputs and current, with output voltage unavailable in this demo profile.

The bank count, readings and optional measurement capabilities are illustrative fixture choices. They are not hardware qualification or a statement that all units of a named product have these exact capabilities. A live adapter must use the controller's reported `constant:dev.pwrOut`, `pwrPixVolts`, `pixPorts` and `pwrBanksIn`, plus supported API fields. Capability absence, null statistics, an offline connection or a stale sample must never become a healthy zero reading.

The interface distinguishes output active, fuse OK, overcurrent trip, physical fuse blown, no bank power and unknown status. Missing or stale samples suppress numeric readings. The fault selector changes fixture telemetry only. No fuse reset, protection configuration or automatic polling is implemented. Fixture samples are labelled explicitly and are not claimed to be live or freshly polled.

Per-port DC output watts are calculated from measured millivolts and milliamps, divided by 1,000,000. Total watts require valid values for every port. No bank-to-port voltage mapping is assumed when output voltage is absent. Calculated output power is not PSU input power, PSU capacity or a calibrated energy measurement.

## Primary reference and implementation limits

Advatek Lighting, *PixLite Mk3 API v1.9*, V20260617, 17 June 2026, is the versioned source in the shared protocol references. See [SOURCES.md](SOURCES.md) for its hash and [the shared reference README](../../references/advatek/protocols/README.md) for provenance. The PDF is not redistributed in this repository.

| Future adapter operation | Source |
| --- | --- |
| `modeLive` | Section 7.7.1, printed page 74 |
| `progInt`, separate `Pix` / `Aux:N` outputs and priority operations | Section 7.11, Table 68, printed page 97 |
| Aux output eligibility, `Off`, `DMX512In`, `DMX512Out` | Section 7.1.1, configuration object, printed page 39 |
| `modePlayback`, `op: "Color"`, `color`, `colorRes` | Section 7.7.3, Table 46, printed pages 78 and 79 |
| Powered outputs and optional voltage capability | Section 7.2.1 constant object, `dev.pwrOut`, `dev.pwrPixVolts`, `dev.pixPorts`, `dev.pwrBanksIn` |
| Bank voltage, per-port current and fuse state | Section 7.13.1, Table 69, printed pages 98 to 100 |
| Reading/subscribing to statistics | Sections 7.13.2 and 7.13.3 |

The statistic fields are `dev.bankVolt` in millivolts, `pixPwrOuts.current` in milliamps, `pixPwrOuts.fuseGood`, `pixPwrOuts.stat` and optional `pixPwrOuts.voltage` in millivolts. Status codes documented on page 100 are `Good`, `Inactv`, `OvrCur` and `FuseBlwn`. The PDF table layout for page 100 was visually inspected. Its continuation formatting does not completely resolve the wire shape of `stat`; confirm that field against a captured authorised response before writing a transport parser. The mock uses its own normalized per-port `states` array and is not an API wire fixture.

No Assistant or ADAR changes are introduced by this checkpoint. Real capability discovery, freshness deadlines, transport parsing, authentication and colour/Live readback remain bench validation work.
