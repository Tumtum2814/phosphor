# Embedded connector candidate: validation and remaining work

## Scope

Pre-publication validation of the connector implementation on `feat/plugin-system`, based on pet commit `79a8741ad3c64aa38f455aff6dbe0d25ecbf6155`. This document records the development candidate. For a published experimental image's exact source SHA, version and hashes, use the versioned `build-info.json` and `SHA256SUMS.txt` linked from the fork installer. Publication does not mean the image has been tested on the user's board.

The experimental image includes the existing pet implementation, an Alpaca IEX stock application, a Spotify Web API metadata/playlist/device/controller application, and separate write-only integration setup. **It does not include native Spotify speaker audio.** The native engine is a separate compile/link spike.

## Executed checks

The parent ran these against the integrated working tree, all passing:

```sh
PHOSPHOR_CHECK_TARGET=1 sh tools/test_integration_config.sh
bash tools/test_provider_apps.sh
./tools/test_provider_http_body.sh
./tools/test_provider_http_exchange.sh
python3 tools/test_provider_memory_startup.py
python3 tools/test_provider_memory_target.py
python3 tools/test_spotify_authorize.py
PHOSPHOR_VERSION=services-dev ./build.sh
python3 tools/verify_provider_memory_elf.py
python3 tools/verify_pet_pack.py
git diff --check
python3 spikes/spotify-audio/verify-target.py
```

Evidence includes sanitizer fixtures, installed-core compilation, configuration transaction/CAS tests, 64 SDK-state lifecycle cycles, bounded HTTP framing/header/body tests, cancellation and allocation failure tests, seven OAuth-helper tests and 44 actual C++ RGB565 framebuffer fixtures. These are not live service or physical-device tests. The SDK-state lifecycle execution uses an explicitly documented faithful double, not real SDK TCP execution.

Full firmware build reports 2,356,106 bytes of application storage and 126,704 bytes of static RAM. Static totals are **not runtime heap margins**. The final ELF's initialized `mbedtls_calloc_func` pointer was verified to reference the task-scoped PSRAM allocator wrapper, not merely to contain a wrapper symbol.

The pet asset verifier checked 23 exact resources, eight families and 99 total pack entries. Provider rendering fixtures use seeded data, not authenticated prices or music activity.

## Targeted review

A read-only independent review passed after the fixes for credential-response header accumulation/stale Content-Length and unbounded HTTPClient header ingestion. Early credential responses now independently frame bounded raw-socket output without reading or mutating retained WebServer response fields. Provider HTTP uses a fresh verified TLS connection and bounded status/header/body parsing, without HTTPClient predrain or connection reuse.

This was a focused review, not certification or a complete security audit.

## Exact local build artifacts

These hashes identify the local candidate only. They do not identify a published release or authorize installation.

| File | Bytes | SHA-256 |
|---|---:|---|
| `build/firmware.ino.bin` | 2356256 | `461006eb6a892c2df4fb7771637d212e8cb189d904925f03e023bb4471698942` |
| `build/assets.bin` | 3987873 | `8d4d9073bde2e08e9a62d337f03e25525de378133e333e58a3e50669470a8372` |
| `build/phosphor-full.bin` | 16777216 | `37f910f500ea0fe33bd527512574edf10b15518da5612596d03216293b461123` |
| `build/firmware.ino.elf` | 34927172 | `aaab45bbc579a7f99752a3c41a5daa75397ef44693fe67776a11ec5b97f60424` |

## Native Spotify audio: separate evidence

An isolated ESP32-S3 engine build compiled 45 C++ units and 41 real C units, including generated protobufs, nanopb, Tremor Vorbis, Helix MP3 and cJSON. Both archives were whole-archive linked and all 1,957 rooted engine global symbols were found in the resulting target ELF. The parent reran `verify-target.py`; input/archive/ELF hashes, rooted symbols and SDK-baseline undefined symbols passed verification.

No target execution, authentication, decoding or PCM delivery occurred. This gate does not establish service compatibility or runtime fit. The isolated image uses 43,600 bytes of static DRAM; the source-derived seven-task scenario configures 229,376 bytes of stacks, normally in PSRAM, excluding significant TLS/codec/DMA and UI overhead. This is separate local research: its spike scripts and engine are not part of the published connector firmware.

## Remaining work and limitations

- Verify real Spotify/Alpaca requests, TLS, memory minima, stack high-water, refresh persistence, cancellation and socket behavior on the actual board, after explicit permission for installation and local account setup.
- Configuration uses **trusted-LAN HTTP**, without LAN-client authentication or transport encryption. NVS credentials are not encrypted. Never enter keys/passwords/tokens in chat or publish them.
- Synchronous SDK DNS/connect/handshake/read/write calls cannot be interrupted by application cancellation. SDK write progress can refresh its idle timer. The application exchange budget is **not a hard absolute TLS wall-clock guarantee**.
- Early rejection closes connections with unread incoming data; a TCP reset may prevent the rejection response reaching the sender. Physical socket delivery remains untested.
- Audit the native engine's authentication, credential storage, TLS trust and transitive licenses before account-assisted testing or distribution.
- Implement and test the native PCM/I2S ownership/rate adapter; then prove account-authorized Spotify playback on this board. Native engine compilation/linking and Web API controls do not fulfill speaker playback.
