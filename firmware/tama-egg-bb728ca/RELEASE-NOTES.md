# Phosphor experimental release — `tama-egg-bb728ca`

Source: [`bb728ca7ef63234fb5dca2ef8c1766a968ff329f`](https://github.com/Tumtum2814/phosphor/commit/bb728ca7ef63234fb5dca2ef8c1766a968ff329f) on `feat/tamapoke-lifecycle`.

## Pokémon and display updates

First launch opens a persistent egg. Crack it with three taps or wait three minutes while the Pokémon app is active, then choose Random or Bulbasaur, Charmander, Pikachu, Gastly, Abra, Geodude, Machop or Pidgey. The embedded catalog has 32 forms across 11 evolution families. Habitats use the Pokémon's canonical types; the upper-right clock follows the existing 12/24-hour setting. Version-1 pet saves migrate to the new save format.

To rotate the display, open **Settings → Display** and select **Upside down**. Touch input rotates with the display. The default remains **Normal**.

This is an initial lifecycle slice inspired by TamaPoke, not a full TamaPoke port. Offline RTC catch-up, care-slip penalties, breeding, minigames and the full 151-species Pokédex are not included.

## Existing integrations

The build retains the Alpaca IEX stock app and Spotify Web API controls for now-playing, playlists and existing Spotify devices. You must configure your own provider accounts. **Spotify audio does not play through the device speaker.** Review `INTEGRATIONS-SETUP.md` before entering credentials; the device setup interface is trusted-LAN HTTP, has no LAN-client authentication, and stores NVS credentials without encryption.

## Install and validation

Install with desktop Chrome or Edge from the [Phosphor fork installer](https://tumtum2814.github.io/phosphor/?v=tama-egg-bb728ca) over USB. The manifest writes the app and matching asset pack. Flashing replaces firmware and this installer does not back up your device; review its erase option and preserve your own backup if needed.

The exact source commit, build toolchain, test results and SHA-256 values are in `build-info.json` and `SHA256SUMS.txt`. The build and host tests passed, but the firmware has **not** been flashed or validated on physical hardware or against live provider accounts. The Pokémon sprite packs have separate non-commercial notices; no underlying Pokémon rights or commercial clearance is claimed. See `POKEMON-ASSET-LICENSES.md`.
