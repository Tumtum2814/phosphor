# Phosphor plugins — working brief

Status: first development slice; not a release. Fork: https://github.com/Tumtum2814/phosphor. Local branch: `feat/plugin-system`.

## Confirmed product decisions

- Hardware: Waveshare ESP32-S3-Touch-LCD-3.49, 640×172. Read-only `/status` on the user's board reports V2 and upstream v2.0.3.
- Plugins are compiled into firmware. Their enable/disable preferences belong in the existing browser settings and must persist across reboot. No executable downloads, native module loader, or app marketplace in v1.
- Preserve the upstream VFD, C64, Amiga and Atari styles and built-in apps.
- No flashing, settings writes to the live board, or release publication in this initial iteration.
- Screen concepts use explicitly labeled sample data. They are not proof of live provider integration.

## Spotify

Required outcome: now-playing metadata, playlist browsing, controls AND actual Spotify audio from the board's speaker. A remote-control-only implementation does not meet the audio requirement.

Spotify Web API is a metadata/control interface, not a full-track audio source. Do not pass Spotify track URLs into the internet-radio decoder or substitute short previews for playback. Investigate a separate experimental Connect engine such as cspot before committing to support. Official embedded SDK access is a different path and is not assumed available.

Feasibility gates before integration:

1. Confirm the selected engine currently authenticates and plays a full track with an authorized Premium account.
2. Build for ESP32-S3 with the ESP-IDF version underpinning Arduino core 3.3.12, or explicitly quantify the cost of changing that toolchain.
3. Connect PCM output through the board's actual codec/I2S path. Guarantee exclusive audio ownership: stop/release radio before acquiring Spotify and restore it correctly on exit/error/disable.
4. Measure internal heap, PSRAM, audio underruns, touch/display responsiveness, and flash size under concurrent display + Wi-Fi load. A few seconds of playback is not a soak test.
5. Verify discovery, reconnection, account revocation, network loss and reboot. Never log account secrets or commit tokens.

Source inspection of cspot default-branch commit `1b07a9c00ba6d5e878e5b33dcbf89bff493cde26` found an ESP32-S3 configuration, but not verified compatibility with this board. Its supplied Bell ES8311 sink uses legacy I2S and different pins; it must NOT be instantiated alongside Phosphor's modern I2S driver. Phosphor uses 48 kHz output while cspot supplies 44.1 kHz PCM, so conversion or safe clock reconfiguration is required. The example's 1 MiB PCM buffer fits available PSRAM in principle, but the live board's approximately 37 KB free internal heap makes integration headroom a major unknown. Open issues [180](https://github.com/feelfreelinux/cspot/issues/180) and [181](https://github.com/feelfreelinux/cspot/issues/181) report 2026 CDN resolution and build problems. These reports do not establish universal failure, but make current full-track decoding the first gate. No playback or cspot build has been verified in this project.

Development-mode Web API access has Premium/account/endpoint restrictions. Verify the current Spotify migration guide when implementing; handle empty/no active playback, 401 refresh, 403 entitlement and 429 Retry-After. Do not promise unrestricted public playlist contents.

## Stocks

Default ordered watchlist: `DIS, GOOGL, NVDA, TSLA, AAPL, MSFT, AMZN, META`.

The user accepts approximately a couple minutes of delay, NOT an unqualified 15-minute feed. Choose the provider only after checking entitlement and actual exchange coverage. A 60-second poll does not turn 15-minute-delayed source data into 60-second-delayed quotes. IEX-only prices must be labeled as IEX, not consolidated US market data.

Display provider/exchange, source quote timestamp, age and market state. Preserve last good values with a STALE indicator during failures; never render a failed request as a zero-dollar quote. Use bounded requests, backoff and per-provider rate budgets. Do not include API credentials in the repository or render exports.

Candidate: [Alpaca Basic](https://docs.alpaca.markets/us/docs/about-market-data-api), explicitly `feed=iex`, provides a free real-time single-exchange feed, not consolidated US prices. It requires an account/API credentials; none have been created or configured. Label IEX and mark a quote stale when its source event is older than 120 seconds. Free delayed SIP data is 15 minutes old and does not meet the requested delay. Provider selection remains pending user acceptance of IEX coverage; do not silently subscribe to paid consolidated data.

## Retro Pokémon pet

Desired direction (revised after render feedback): use actual TamaPoke/PMD animated Pokémon sprite assets for the personal fan-project prototype, with source attribution and their non-commercial notices retained. The hand-drawn Charmander concept was rejected. Do not represent those assets as newly authored or GPL-licensed.

The default pet screen is an immersive landscape with the Pokémon moving, idling and living in it: no permanent need meters, care toolbar or dashboard chrome. Touch the creature to pet/interact; touch the landscape for contextual interactions. Tap the middle of the right edge to switch to a separate stats/care screen and tap its back/edge control to return. Use large touch regions, nearest-neighbor sprite rendering and coherent terrain in each of Phosphor's four styles. Sample/prototype disclaimers belong outside the device face, not across the habitat.

Care loop: food, joy, energy, hygiene; feed/play/sleep/clean; saved progress and bounded offline catch-up in the eventual firmware. Browser interactions are a sample simulation, not durable firmware progress. Evolution and collection can follow after the basic loop and visual direction are approved.

Do not transplant current TamaPoke code or assets into GPL Phosphor: current source is CC BY-NC-SA 4.0 and the PMD sprite set is separately non-commercial. The upstream README says versions through v1.21 were MIT; if reusing any older code, verify the exact historical commit and retain its actual notices. Personal/non-profit intent alone does not establish compatibility or permission. New artwork does not transfer rights to the underlying Pokémon characters. Keep provenance explicit and do not describe this fork as licensed by Nintendo.

Implement independently written care logic rather than copying TamaPoke gameplay source. Prototype sprite copies are explicitly asset-licensed, attributed, and separate from the GPL firmware; bundling them in a firmware distribution remains a separate licensing/design decision. User choice of fan-project assets is not approval to relicense upstream code or sprites.

## Milestones

1. Host-tested registry, integrated app lifecycle/menu, persisted settings switches.
2. Review device-shaped screen concepts in all four styles with the user.
3. Spotify playback feasibility gate; select an appropriately fresh stock-data provider.
4. One working plugin at a time with deterministic state tests, network error coverage and actual firmware compile.
5. Separately authorized device installation, backup/recovery discussion, hardware tests and soak.

## Baseline verification

A clean archive of upstream commit `4524626` built locally with Arduino CLI 1.6.0 and ESP32 core 3.3.12. `build.sh` completed successfully: app 2,200,866 bytes of a 4,718,592-byte slot; static globals 120,152 bytes; asset pack 932,532 bytes (76 items). This is the unchanged baseline, not verification of the plugin modifications or hardware playback.

## References

- Phosphor: https://github.com/melihkoray/phosphor
- TamaPoke source/license: https://github.com/socquique/TamaPoke/blob/main/LICENSE
- Spotify hardware: https://developer.spotify.com/documentation/commercial-hardware
- Spotify migration: https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide
- Experimental cspot: https://github.com/feelfreelinux/cspot
