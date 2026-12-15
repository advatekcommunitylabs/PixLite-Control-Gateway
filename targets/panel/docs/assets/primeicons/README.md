# PrimeIcons subset

Source: [PrimeIcons 7.0.0](https://github.com/primefaces/primeicons/tree/7.0.0), PrimeTek. Pinned upstream commit: `8257188285aea5a50ebbd340d71c9f673e8c0323`. Retrieved 23 October 2026 from `raw-svg/`.

The fourteen SVG files in this folder are unchanged upstream assets: `play`, `list`, `stop`, `arrow-right`, `th-large`, `server`, `sliders-h`, `cog`, `chevron-right`, `moon`, `lock`, `sun`, `palette` and `replay`. Their SHA-256 hashes are recorded in [sources.json](sources.json).

[LICENSE](LICENSE) is the upstream MIT notice. The surrounding project license does not replace it. The browser embeds, scales and recolours these shapes. `tools/export-firmware-art.mts` converts the selected firmware subset; adding a browser icon does not qualify a physical display update.

`chevron-right` was added from the same pinned commit on 27 October 2026 for cue-page navigation. Its mirrored shape supplies the previous-page control.

`moon` was added from the same pinned commit on 27 October 2026 for the Sleep screen action. It does not indicate a lighting blackout or power-off command.

`replay` was added from the same pinned commit on 14 November 2026 for per-file repeat settings. Browser embedding removes its redundant group wrapper; the source SVG and paths are unchanged. The original MIT notice remains applicable.

`lock` was added from the same pinned commit on 27 October 2026 for the optional passcode-protected screen lock.

`sun` was added from the same pinned commit on 12 November 2026. Sun and moon identify the browser theme action.
