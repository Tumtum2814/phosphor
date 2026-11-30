# Spotify and stocks — embedded integration scope

Branch: `feat/plugin-system`. Implementation work does not automatically update `gh-pages`, merge `main`, publish firmware, flash a device, create provider accounts or authorize account access.

## User-confirmed choices

- Stocks: Alpaca real-time **IEX**, with explicit single-exchange coverage and quote timestamps. Default watchlist: DIS, GOOGL, NVDA, TSLA, AAPL, MSFT, AMZN, META. No silent switch to 15-minute delayed consolidated prices.
- Spotify: user has Premium and a Developer app. Original requirement includes speaker audio on the ESP32, not merely a remote controller.
- No credentials have been provided. Do not invent account data or represent fixtures as real responses.

## Implementation boundaries

- Embedded stock app belongs under Tools and Spotify under Play. Both use compiled-plugin saved enable/disable controls; neither should block the UI while waiting for HTTPS.
- One shared bounded network worker serializes requests, with TLS certificate validation, bounded response bodies and connection/read timeouts.
- Provider HTTP uses `ProviderHttpExchange` directly on a fresh CA-bundle/hostname-verified `NetworkClientSecure`; it does not use SDK `HTTPClient`, predrain, redirects, or connection reuse. Request targets are origin-form paths (2 KiB cap, no controls/spaces/fragments/backslashes, valid percent escapes), with three fixed provider hosts, GET/POST/PUT/HEAD only, four explicit credential/content header names, bounded header values and an 8 KiB payload cap. Host, Connection: close, and exact Content-Length are emitted explicitly. Existing Engine strings are borrowed rather than assembled into another request buffer.
- Response status/header parsing is allocation-free: one 1025-byte line buffer, at most 16 KiB total metadata and 64 header fields across all interim/final responses, strict CRLF, HTTP/1.0 or HTTP/1.1 and three-digit 100–599 status. At most three `100 Continue` responses are accepted; all other 1xx (including 101) are rejected. Duplicate Content-Length (even identical), duplicate Transfer-Encoding, TE+CL, malformed lengths and unsupported transfer codings are rejected. 204/304/HEAD have empty bodies. Retry-After accepts only decimal seconds on error statuses and clamps to 86400; dates/nondecimal values are ignored. Existing `ProviderHttpBody` still bounds/dechunks fixed-length, chunked and close-delimited bodies without API changes.
- A single 15-second monotonic budget spans request writes, status/header bytes and body consumption after TLS connect. Reads ask for one available byte during headers; writes ask for at most 1024 bytes and handle partial/zero progress with cancellation/deadline checks. The permission callback is checked after verified connect, immediately before command bytes, around each I/O and during waits; socket stop precedes response-buffer release on every post-allocation exit. Worker PSRAM/TLS allocator scope and internal-stack persistence remain unchanged.
- **Timeout limitation:** this is an absolute budget for our exchange loops, not a hard preemption bound on every SDK TLS call. Arduino-ESP32 3.3.12 `send_ssl_data()` calls `mbedtls_ssl_write()` internally and resets its idle timer after progress. Connect/read/write are configured to 7000 ms and handshake to 8 seconds, but cancellation cannot interrupt a currently executing SDK call, DNS/handshake/write can overrun the exchange budget, and no board-level wall-clock SSL bound has been verified. The exchange detects an overrun once control returns and stops the socket; it never kills a TLS task.
- App lifecycle generation and service-specific configuration revisions must fence both request dispatch and response application, including token rotation, app close/disable and clearing credentials.
- Stock snapshots retain last good values during errors, show STALE after source event age exceeds 120 seconds and identify IEX rather than claiming consolidated coverage. Polling frequency is not source-data freshness.
- Spotify Web API features are now-playing state, playlist browse and control of an existing Spotify playback device. The Web API does not supply full-track PCM/audio. A separate isolated native-audio spike must establish a working engine before an embedded speaker-playback claim.
- Spotify refresh uses PKCE-derived refresh tokens without a client secret; the local helper is for initial user authorization, not a permanent playback companion.

## Credential handling

- `/api/integrations` is a separate JSON settings endpoint with redacted GET and write-only secret fields. No credentials in ordinary `/api/settings`, logs, rendered screens, source commits or published build metadata.
- POST requires the same-origin custom header; there is no permissive CORS. Store provider configuration separately in NVS, validating bounded fields and committing atomically before exposing changes to worker snapshots.
- Secret input fields remain blank on reload and successful save. Blank UI fields retain existing values; explicit clear actions remove them and invalidate in-flight work.
- Trusted LAN only: the device settings page is HTTP and default NVS is not encrypted at rest. Do not claim the custom header is authentication or that local-network credentials are end-to-end encrypted by this firmware.
- Initial Spotify authorization uses the user's browser and an exact loopback callback with PKCE/state, no password collection or token logging. The helper posts the resulting refresh token only to the explicitly selected local device.

## Required evidence

1. Actual C++ configuration, provider parsers, request generation, lifecycle and renderer tests with labelled fixtures; negative cases for 204/401/403/429, malformed/oversized bodies, connection failure and stale results.
2. Credential redaction, failed-persistence rollback, stale rotation rejection, strict schema and same-origin tests; helper PKCE/state/callback and no-secret-output tests.
3. Complete ESP32 build with Arduino core 3.3.12 and ArduinoJson 7.4.2, plus Pokémon/asset/plugin/runner regressions.
4. Actual C++ screen captures—not browser mockups labelled as firmware.
5. Live authenticated provider validation after the user configures credentials and authorizes access. Fixture success does not satisfy this step.
6. Spotify audio: compile/auth/full-track playback and safe modern-I2S/codec ownership must be proved separately. No fake PCM, preview substitution, radio URL substitution or success claim based on Connect discovery alone.

### Provider HTTP regression commands

- `bash tools/test_provider_http_exchange.sh`: actual exchange plus unchanged body reader under ASan/UBSan, covering trickled/stalled/growing headers, line/aggregate/count limits, strict statuses, interim limits, truncation, framing ambiguity, chunked/fixed/close bodies, decimal retry, cancellation in header and write waits, partial/zero/payload writes, no predrain and uint64 deadline wrap. Also run by `tools/test_provider_apps.sh`.
- `python3 tools/test_provider_memory_startup.py`: actual embedded adapter/startup with TLS/task/allocation doubles, including post-connect permission loss (zero command bytes), CA-bundle setup, explicit close and socket-stop-before-buffer-free.
- `python3 tools/test_provider_memory_target.py`: compiles actual NetworkApps, ProviderHttpExchange, ProviderHttpBody and ProviderMemory translation units against installed ESP32 SDK; checks the SDK allocator-wrapper relocation. This is not a complete firmware link, physical TLS test, or wall-clock bound on SDK SSL internals.
