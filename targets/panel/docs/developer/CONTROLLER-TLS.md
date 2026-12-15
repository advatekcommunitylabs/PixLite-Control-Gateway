# Controller TLS identity

## Transport default, candidate 91

HTTP on port 80 is now the saved default, per the user's 14 November 2026 instruction. NTP is off by default. HTTP bypasses certificate and clock prerequisites, but retains API version, family, saved-MAC, Operator authentication, captured action and readback checks. These API identity checks do not authenticate the remote peer cryptographically. HTTP traffic, credentials and ordinary NTP time responses are not protected against an attacker on the network. Use a trusted network.

Network services can explicitly select HTTPS where an approved CA is compiled in. HTTPS never silently downgrades after a failure. The following certificate policy applies to that mode. Clock changes are no longer limited to one forward update per boot. Authenticated browser updates and optional NTP may set any in-range time while the shared controller transaction gate is free. Monotonic deadlines remain independent. A disabled or changed NTP policy rejects queued responses from the previous revision under that same gate.

The native HTTPS client connects to the saved numeric IPv4 address on port 4443 and sets ESP-IDF's `common_name` to the saved twelve-digit MAC address. Chain, validity-date and certificate-name checks stay enabled. The subsequent API identity read must independently match that saved MAC and the supported controller family. A changing address must not change the device identity being accepted.

The prior client left `common_name` unset, which asks ESP-IDF to check the numeric connection address. A new host regression failed against that configuration before the correction. Both the version read and authenticated API client now use the saved MAC name. This is a configuration defect found offline, not an observed failure on a controller.

## Source basis

- Advatek Lighting, PixLite Mk3 API v1.9, 17 June 2026, documents HTTPS on port 4443 and obtaining the controller root certificate from Advatek. It does not specify the MAC certificate-name policy.
- Read-only inspection of installed Advatek Assistant package version 1.1.4 found a non-test device root and a verifier that checks the controller certificate name against the view's MAC address. Archive SHA-256: `bb7e1472e8ad3974f46a1602b90031bb56ca917a987d7e682810edb7f9e3ac71`. Main member SHA-256: `8e5b2c5eb379b27dab35d4cb132cd5eda86e9060a3a8f4dd52111c34d44e9325`. This establishes the inspected package's policy only. No vendor code, test-root exceptions or private keys are copied into this repository.
- Espressif, [ESP-IDF 5.5 HTTP client](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/protocols/esp_http_client.html), inspected 5 November 2026. The pinned 5.5.1 implementation forwards the explicit certificate name to ESP-TLS and mbedTLS. `skip_cert_common_name_check` remains false.

The bench anchor candidate extracted from that installed package is `CN=Advatek Lighting Device Root CA 1`, DER SHA-256 `221b86c50a93c056979c28e7822fd30c58c01e48b7a34b5f8c4ab78d58510344`. Its CA constraint, certificate-signing usage and self-signature were checked. Certificate validity spans 14 October 2021 to 4 October 2061. Test and OEM roots are excluded. The public PEM and provenance remain local. These checks do not establish a current controller's chain or approve this anchor for a product release.

## Local checks

The protocol host suite asserts the saved MAC name, trusted CA, numeric destination, wired interface, disabled redirects and enabled name verification whenever the actual client creates a connection. Its simulated transport errors do not execute TLS.

Run `node --experimental-strip-types tools/check-controller-tls.mts <absolute-OpenSSL-path>` with OpenSSL 3.5 or newer 3.x for eleven real Node/OpenSSL handshakes over disposable loopback sockets. The fixture accepts the MAC SAN and legacy MAC common name, then rejects a different MAC, conflicting SAN, numeric-address identity, untrusted root, absent intermediate, expired leaf, wrong purpose and modified signature. It uses synthetic keys, explicit trust, default name verification and bounded connection waits. Its temporary files and sockets close on completion. This validates the host policy with [Node TLS](https://nodejs.org/docs/latest-v24.x/api/tls.html), not the ESP-TLS implementation.

Before hardware acceptance, verify the current controller chain and MAC on the isolated bench, provision the panel clock, and run the same acceptance and refusal boundaries on the panel. No insecure fallback or automatic retry is permitted. Playback still requires its separate build option, authenticated explicit action and readback. ADAR identity allocation, native TLS memory/timing, recovery and full physical parity remain open.
