# HTTP port 80 default candidate

Requested 5 November 2026. The panel workspace and local API default to HTTP on port 80. There is no HTTPS redirect or panel HTTPS listener in this candidate. Local passcodes and API traffic are consequently unencrypted. Controller HTTPS trust, name/date checks and signed update verification remain unchanged.

The server uses ESP-IDF's ordinary `httpd_start`, explicitly selects port 80, retains the 10 KiB server task stack, three open sockets and three-second send/receive limits, and stops the server if route registration fails. The HTTPS-server dependency and unused TLS configuration function were removed. Provisioned identity and credential records are retained; this change does not rewrite their certificate or key data.

Mutations require both a matching numeric HTTP Origin and a Host matching the active Ethernet IPv4 address, with an optional explicit port 80. Foreign hosts, HTTPS origins, non-default ports, stale addresses, a missing address or a down link are refused. The UI advertises the current HTTP address, including AutoIP. Obsolete certificate-mismatch setup recovery state was removed. The separate native static-address restriction to the initial provisioned address remains outside this change.

## Local evidence

- Strict TypeScript, 907 catalogue entries and all 86 unit tests passed. HTTP observation access and refusal of unsupported URL schemes are covered.
- The offline host/device runtime remains byte-identical to the release 48 artifacts that passed the full offline matrix. Installed-client changes are isolated to the panel build.
- The comprehensive installed-workspace fixture passed over plain HTTP, including sign-in, controller workflows, saves, backup/restore and signed-update interface actions. Its requests were intercepted.
- Six Colour cue and six Live/Blank cue browser contexts passed over HTTP across Chromium, Firefox and WebKit. The three-engine observation fixtures and six-context Colour and intensity regressions also passed over HTTP, with intercepted requests.
- Production C protocol and admission fixtures passed. New server-startup cases exercise port 80, preserved resource limits, authentication failure, startup failure, registration failure cleanup and gzip assets. New mutation cases exercise numeric Host/Origin checks and address changes. Native touch, wake, administrator and network regressions passed with HTTP setup URLs.
- ESP-IDF 5.5.1 compiled the candidate. The build configuration changed only by removing the HTTPS-server component's settings. The partition table, bootloader and initial OTA metadata remained byte-identical to release 48. The linked image contains `httpd_start` and no `httpd_ssl_start` or `profile_tls_config` symbol.

The HTTP server API follows Espressif's [ESP-IDF 5.5 HTTP server documentation](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/protocols/esp_http_server.html), checked 5 November 2026, together with the pinned 5.5.1 SDK headers.

## Physical boundary

The running older panel was reachable on HTTPS after correcting the PC's IPv4 address; port 80 refused a connection. A read-only TLS check using the saved identity stopped at certificate validation before sending credentials. No firmware, settings, controller output or trust setting was changed. The candidate has not been flashed. A verified current full-flash backup, preservation of identity/settings, storage-range inspection, initial wired migration, physical HTTP/API checks, signed OTA/rollback and recovery remain required. Ordinary ADAR discovery still needs the allocated panel identity; Assistant embedded configuration retains its separate HTTPS compatibility gate.
