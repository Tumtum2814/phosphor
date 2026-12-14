# Embedded Pokémon app — port scope

This document records the first egg-and-habitat release. For the newer local firmware's timed care, offline clock, training, endings and save migration, see [TamaPoke parity on Phosphor](TAMAPOKE-PARITY.md).

Development branch: `feat/tamapoke-lifecycle`. This port targets the Waveshare ESP32-S3-Touch-LCD-3.49 at 640×172. It is separate from the browser-only example and the previously published experimental services firmware. No device writes or automatic website/firmware publication are included in this implementation.

## Integration contract

- Register `APP_POKEMON` (key `pokemon`) in `Mode::Play` after assets, settings, themes and hardware initialization. Default enabled; saved web-settings plugin preference overrides the default.
- Use the existing app lifecycle and swipes to return to Play. Main habitat remains fullscreen, without permanent meters or toolbar; middle-right touch opens stats/care.
- Include 32 forms across 11 independent families: the original 23 plus Abra/Kadabra/Alakazam, Machop/Machoke/Machamp and Geodude/Graveler/Golem. The initial egg hatches by three taps or three minutes of active app time, then offers Random or the eight requested species (Bulbasaur, Charmander, Pikachu, Gastly, Abra, Geodude, Machop, Pidgey). Random selects uniformly from those eight, not all 151 Kanto species.
- Keep sprite resources in the separately mapped PHPK asset partition, not a large frame array copied into internal heap or the application binary. The 32 source sprite binaries total 4,264,444 bytes; the verified full pack is 5,198,061 bytes of the 6,291,456-byte partition.
- Independently decode validated TPK2 frames. Retain source hashes and per-species PMD SpriteCollab credits separately from firmware code. TamaPoke gameplay source is not copied; its present project license is CC BY-NC-SA 4.0, while sprites carry separate CC BY-NC terms and Pokémon IP remains uncleared for commercial use.
- Save egg taps, hatch timer and independent family state using a versioned, checked binary codec and NVS. Version-1 Phosphor saves migrate to the new 11-family record without losing their existing eight-family progress. Debounce ordinary writes and flush egg cracks, starter selection, evolution/family switches and app exit. There is no migration from browser localStorage into a physical board.
- Advance active simulation only while the app is open and awake. No offline progression or unattended need decay is introduced by this port. Play spends available energy even at full joy, without XP for energy expenditure alone; sleeping restores energy through meaningful care and waking earns no XP. The host model test naturally reaches level 100 and witnesses both Charmander evolutions using care/active-time cycles, without injecting needs or XP.
- Preserve meaningful-care XP cooldown, finite eight-prop progression, well/windmill, bounded move effects, separate item/trade confirmation, sequential witnessed evolution and explicit reduced-motion control. Habitat scenery uses canonical primary/secondary Pokémon types, and the current Phosphor clock appears in the upper-right using the configured 12/24-hour format.

## TamaPoke comparison and deliberate limits

TamaPoke's README and `pet.cpp`/`pet.h` were consulted. Upstream initializes an egg with 80 food/joy/energy, 100 hygiene, and zero age/poop; it hatches after three taps or three minutes. Its first-run starter prompt is handled before active time advances. This Phosphor adaptation intentionally follows the requested egg-first interaction and opens the requested eight-species chooser after the egg cracks. The model uses a persistent egg and a three-minute active-time hatch, with no random species assignment until the user selects Random.

This is a first lifecycle/UI slice, not a complete TamaPoke clone. Phosphor's current care/progression model remains active-app-only and does not add TamaPoke's RTC catch-up, need decay, care-slip penalties, bond/streak/rarity/shiny breeding, minigames, farewell/release/runaway ceremonies, or 151-species Pokédex. The sprite packs are unchanged derived assets fetched from the pinned TamaPoke release; separate pinned SpriteCollab credit records are preserved. They are unofficial, noncommercial prototype assets, not commercially cleared Pokémon artwork.

## Local build and host evidence

The complete embedded build passed on ESP32 Arduino core 3.3.12 (`PHOSPHOR_VERSION=tama-egg-dev`): application 2,360,358 bytes of 4,718,592; static globals 126,776 bytes; actual PHPK image 5,198,061 bytes of 6,291,456 (108 entries). `tools/verify_pet_pack.py` verified all 32 exact Pokémon resources, 11 families, pinned additions' SHA-256 values, and the packed-image SHA-256. Hardware testing remains outstanding; no uploaded build is implied.

Executed model (including version-1 save migration), catalog, sprite-reader, actual App/controller tests under AddressSanitizer and UndefinedBehaviorSanitizer, mapped-asset lifetime tests, and the existing plugin framework suite. The C++ renderer exercised all 1,574 frames in 32 species packs at three walking positions, with framebuffer guards; lifecycle renders were captured from the host firmware renderer, not browser canvases. The optional Pillow-based renderer is unavailable in this environment, so selected PNGs were converted directly from the renderer's RGB565 captures.

```sh
bash tools/test_assets_lifetime.sh
./tools/test_pet_model.sh
./tools/test_pet_sprites.sh
bash tools/test_pet_app.sh
/Users/tom/.hermes/cache/scratch/phosphor-render-venv/bin/python tools/render_pet_firmware.py /Users/tom/.hermes/cache/scratch/phosphor-pet-app/renders
TMPDIR=/Users/tom/.hermes/cache/scratch SANITIZE=1 sh tools/test_plugins.sh
PHOSPHOR_VERSION=pokemon-dev-local ./build.sh
python3 tools/verify_pet_pack.py
```

Pet state occupies a checked 259-byte version-2 wire record in NVS namespace `pet3`; the decoder still migrates the prior 188-byte version-1 record. Writes are debounced to ten active seconds, with immediate flushes on egg cracks, starter selection, app exit, family switch and evolution consent/completion. Failure remains visible and progress remains usable in memory. The app exposes a reduced-motion control and retry-save action under Options. Host fixtures are not proof of ESP32 NVS power-loss durability.

## Verification gates

1. Pure C++ model tests: all families/species, exact thresholds, confirmation/defer/sequential evolution, cooldown, codec roundtrip/invalid records/transactional failures.
2. TPK2 tests: all original frames and malformed/truncated resources with sanitizers.
3. Actual C++ app/controller tests using hardware doubles, plus RGB565 captures from that renderer—not browser screenshots passed off as firmware output.
4. Existing plugin framework and runner regressions, packed-resource inspection and a complete ESP32 compile using Arduino core 3.3.12.
5. Independent review before an authorized commit/publication.

## Independent review and remaining limits

The lifetime regression frees cached backing bytes under ASan and verifies both normal species and accepted evolution targets recover after failed replacement/remapping; actual Assets.cpp tests verify invalidation is published before unmapping. Mapping generation detection assumes the existing single UI loop; it is not cross-task synchronization. The current lifecycle change has not received an independent code review.

The initial egg/starter flow, upper-right clock and type-driven scenery are implemented and locally verified; the broader TamaPoke mechanics listed above remain out of scope for this slice. No commit, push, firmware-site update or physical-device flash is part of this handoff. The live installer still serves the previously published experimental services build until separately updated.

Compilation and host captures do not validate the physical panel, flash filesystem, power-loss durability, touch driver responsiveness, actual PSRAM/DMA use or sustained hardware frame rate. Report those as untested until actual device testing is separately authorized and executed.
