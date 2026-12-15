# Third-party notices

Firmware uses only libraries supplied by the Espressif Arduino-ESP32 core. See
that project for its component licenses.

`JsonLite.h` is an original allocation-free tokenizer whose design is inspired
by **jsmn**, Copyright (c) 2010 Serge Zaitsev, distributed under the
[MIT licence](jsmn-LICENSE.txt).

The browser installer bundles ESP Web Tools and its dependencies. The
staged dialog includes a notice of the modified completion action.
Keep the generated `licenses.json` index and `licenses/` folder with it.
See the [Gateway notices](../../THIRD_PARTY_NOTICES.md#usb-installer-and-guides).

The maintainer UI and documentation site use Vite, TypeScript, Vitest, Marked
and their transitive development dependencies. They are build/test tools and
are not shipped in the ESP32 firmware; their license metadata is recorded in
`pnpm-lock.yaml`.

The [hardware illustrations](docs/assets/hardware-schematics/README.md)
are original project artwork. Manufacturer references identify compatible
models and are linked for verification.

PixLite API and ADAR documentation are used as protocol specifications with
authorization from Advatek. Those documents are not redistributed here.
