# Integration setup (trusted LAN only)

## Security boundary

Open `http://DEVICE-IP/settings` only on private, trusted Wi-Fi. **Do not use guest/public Wi-Fi.** Device HTTP is not encrypted, NVS credentials are not encrypted by default, and this LAN interface has no user authentication. Do not expose/port-forward it to the Internet. A password input hides typing; it does not encrypt transport. Use your own Alpaca keys; setup does not create accounts or place trades.

The integration section has a separate **Save Integration** button. The ordinary Save, radio import/export and plugin settings do not include credentials. Blank integration inputs keep existing values; successful saves blank the credential inputs again. Explicit disconnect/clear buttons ask for confirmation. Clear Spotify erases both client ID and refresh token; clear stocks erases both Alpaca fields and restores default symbols.

## Spotify local authorization

1. In your own Spotify developer app, register exactly `http://127.0.0.1:8765/callback` as a redirect URI. Obtain its client ID (not a client secret).
2. From this repository on your computer, run:

   ```sh
   python3 tools/spotify_authorize.py --device http://192.168.25.47 --client-id YOUR_CLIENT_ID
   ```

   Replace the LAN IP with your device address. `--device` is required; only RFC1918/link-local IPv4 or `.local` HTTP base URLs are accepted (optional port, no credentials/query/fragment/extra path). `--no-browser` prints an authorization URL for you to open instead of automatically opening it. `--help` requires no credentials/network.
3. Authorize in your computer browser. The helper binds only `127.0.0.1:8765`, waits up to 180 seconds, checks the exact cryptographically random state and exchanges the authorization code with Spotify over verified HTTPS using PKCE S256. No client secret is used. Neither codes nor tokens are printed or stored in a file. Callback access logging is disabled. HTTP redirects and environment proxies are disabled for requests.
4. The helper writes client ID and refresh token directly to the device, then reads back configured flags. Success means saved configuration, **not** verified account access, playback, or speaker audio. Spotify Web API control does not itself stream full-track audio to the device.

Requested scopes: `user-read-playback-state user-read-currently-playing user-modify-playback-state playlist-read-private playlist-read-collaborative`.

If setup fails, check the exact registered redirect, port availability, app account access and trusted LAN address. Retry locally; never paste credentials/tokens into chat. Disconnect on the device to remove saved Spotify credentials; revoke app access in your Spotify account separately if needed.

## Stocks

Enter your own Alpaca key and secret in Settings and press **Save Integration**. No signup or provider request is performed by the configuration endpoint. Default symbols: `DIS, GOOGL, NVDA, TSLA, AAPL, MSFT, AMZN, META`. Supply 1–8 symbols, each 1–11 characters from uppercase `A–Z`, digits, dot or dash. These are symbols, not URLs. Configured status means both fields exist, not validated market access or freshness.

## Local API contract

All responses include `Cache-Control: no-store`. `GET /api/integrations` returns only:

- Boolean `has_spotify_client`, `has_spotify_refresh`, `has_alpaca_key`, `has_alpaca_secret`.
- Boolean `spotify_configured`, `stocks_configured` (both corresponding credential fields present).
- Integer `spotify_revision`, `stock_revision`.
- Array `stock_symbols`.

No client ID, key, secret, refresh token or access token values are readable through HTTP. There is no CORS allowance. POST requires `X-Phosphor: 1`, JSON Content-Type, and a Host independently allowlisted against the device's current LAN IP (`Net_Ip()`) or its configured `NAME.local`. An arbitrary attacker-controlled Host is rejected even when Origin matches it. If Origin is present it must exactly match `http://` plus the allowlisted Host. Use the default HTTP port without an explicit port suffix. Origin-less local helper requests are permitted for those same allowlisted hosts. These are DNS-rebinding/cross-site browser-write guards, **not authentication of a LAN client**; knowing the device IP does not authenticate anyone.

`POST /api/integrations` accepts a JSON object up to 8192 bytes containing only optional `spotify_client_id` (max 64), `spotify_refresh_token` (max 2048), `alpaca_key` and `alpaca_secret` (max 128 each), `stock_symbols`, `clear_spotify` and `clear_stocks`. Credential strings must be nonempty printable ASCII without spaces/control characters. Unknown keys, wrong types, blank credentials and clear-with-edit conflicts are rejected without echoing input. Omitted fields keep values. Explicit boolean clear flags erase the respective pair; false does nothing. Success returns the same public status schema. Errors use generic JSON, never credential-bearing request data.

### Bounded credential ingestion

The custom request handler owns POST ingestion during Arduino-ESP32 3.3.12's **early `canHandle(WebServer&, ...)` route selection**, before SDK header/body parsing. It uses a `canRaw`/`HTTPRaw` START/WRITE/END/ABORTED lifecycle with one 8193-byte PSRAM payload buffer. It never creates an SDK `plain` argument, calls its body parser, or logs credential data. Merely registering the SDK's `canRaw` callback would be insufficient: that core bypasses it for multipart requests and its raw reader uses per-read idle timeouts. The route therefore pumps its own bounded headers/raw chunks and closes the connection after its response; no SDK installation patch is required.

The early POST response is self-contained HTTP/1.1 JSON with exactly one Content-Length, Content-Type, no-store and Connection: close header. It never calls WebServer `send`, `sendHeader` or response-state setters, nor accesses protected SDK fields. In this core, stopping during early selection causes parsing to fail **before** the SDK resets its response fields: using its send APIs here would accumulate headers across POSTs and inherit a previous `/screen` framebuffer Content-Length. Normal GET status still uses the standard WebServer response handler. POST serializes the same flag-only status schema without involving that response object.

Responses are capped at 1024 body bytes plus a fixed 192-byte header buffer. Partial writes share a separate **one-second absolute response deadline** and every path stops the client. Writes use the client's public socket descriptor with a single `send(..., MSG_DONTWAIT)` per iteration; NetworkClient's ordinary `write` has its own select/retry loop that would defeat an outer deadline. A disconnected/blocked peer can receive a truncated response, but cannot keep the handler writing indefinitely. This response deadline excludes NVS commit time. After the handler stops the client, the SDK may attempt its own raw 408 on the already-closed socket; NetworkClient rejects that write immediately. Its subsequent bounded discard loop can add up to 50 ms but cannot send a second response or drain credential bytes from the stopped client.

After the core has read the request line, this route allows at most 2048 header bytes, 512 bytes per header line, and **five seconds total for headers plus body**, not five seconds per byte/chunk. A strictly decimal `Content-Length` is required; values above 8192 produce 413 and close **without draining or allocating the announced body**, even for unauthenticated, multipart or URL-encoded requests. Supported-size multipart, URL-encoded and other non-JSON media are rejected before any body read. Missing length yields 411; malformed/duplicate framing or Transfer-Encoding yields 400. Timeout/aborted bodies never persist. Each JSON document has a hard 12 KiB PSRAM-only allocator ceiling (including allocator metadata), nesting is limited to four, and unknown keys are rejected. The parse pool is released before allocating the persistence document. Shared WebServer collected headers are left unchanged, including OTA's `X-Token`.

Persistence is one versioned JSON blob in Preferences namespace `integrations`, key `credentials`, using NVS blob replacement before publishing the runtime state. Failed writes do not partially change runtime credentials or revisions. A FreeRTOS mutex serializes commits and snapshots (no long copies/NVS operations inside interrupt-disabled critical sections); both large pending/current state objects live in PSRAM, not static internal RAM or a worker stack. Missing state/payload allocation or a failed read/parse of an existing credential blob makes saves fail with 503 instead of reporting successful setup or overwriting unread credentials; unavailable state snapshots return absent credentials. Each edited/cleared integration has its own revision. Token rotation is compare-and-save against the Spotify revision; stale worker results cannot resurrect a disconnected integration. NVS operations must run on an internal-stack task; provider workers must dispatch refresh persistence to that task rather than writing NVS from a PSRAM stack. This uses the NVS library's transaction/power-loss guarantees; host tests do not simulate physical flash power loss.

## Verification without real accounts or device writes

```sh
sh tools/test_integration_config.sh
# Optional: reuse an existing full build's flags, compiling current source
# against installed ESP32 headers without flashing or changing build outputs.
PHOSPHOR_CHECK_TARGET=1 sh tools/test_integration_config.sh
python3 -m unittest discover -s tools -p test_spotify_authorize.py
python3 tools/spotify_authorize.py --help
sh tools/test_plugins.sh
```

C++ tests execute the actual custom configuration handler and raw lifecycle against real ArduinoJson (7.4.2), with host Preferences/WebServer/client/RTOS doubles and ASan/UBSan. The client generates advertised 1 MiB bodies without allocating them; tests cover no body read on oversized/rejected media, hostile matching Host/Origin, framing, aborted/slow bodies, JSON budgets and PSRAM failures, as well as existing transaction/CAS behavior. The WebServer double explicitly models installed 3.3.12's retained response-header list and content length, successful-parse-only reset, stopped-client 408 attempt and next-request handler selection; it is **not execution of SDK WebServer.cpp/Parsing.cpp or TCP on a board**. Sixty-four repeated screen GET → successful POST → invalid/oversized POST → status GET cycles check precise wire lengths/single headers, flag-only readbacks, no early SDK response calls/field mutations, and no duplicate NVS commit. Additional cases check partial/zero/error/disconnected and deadline-limited writes. The optional target check compiles current `IntegrationConfig.cpp` using installed ESP32 headers and flags in `build/compile_commands.json`, and checks the installed 3.3.12 SDK source contracts supporting this model; it is not a full linked firmware or hardware test. Embedded JS is executed with a DOM/fetch test double. Python tests use clearly labeled fixture tokens and mocked HTTPS/provider/device responses; they do not authorize an account. Hardware NVS, socket behavior, live Spotify access and on-device playback require separate verification.
