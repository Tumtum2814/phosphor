# Embedded Pokémon app — port scope

Development branch: `feat/plugin-system`. This port targets the Waveshare ESP32-S3-Touch-LCD-3.49 at 640×172. It is separate from the prior browser-only example and the currently published `plugin-dev-5f7675f` framework installer. No device writes or automatic website/firmware publication are included in implementation work.

## Integration contract

- Register `APP_POKEMON` (key `pokemon`) in `Mode::Play` after assets, settings, themes and hardware initialization. Default enabled; saved web-settings plugin preference overrides the default.
- Use the existing app lifecycle and swipes to return to Play. Main habitat remains fullscreen, without permanent meters or toolbar; middle-right touch opens stats/care.
- Include all 23 forms from the eight catalog families, using the same evolution requirements and move definitions as `design/plugins/species.json`.
- Keep sprite resources in the separately mapped PHPK asset partition, not a large frame array copied into internal heap or the application binary. Source sprite files total 3,054,561 bytes, with existing scene art approximately 933 KB; measure the final packed image against the actual 6 MB partition.
- Independently decode validated TPK2 frames. Retain resource provenance and asset licenses separately from GPL source code. Do not transplant TamaPoke gameplay code or represent assets as commercially cleared.
- Save independent family state using a versioned, checked binary codec and NVS. Debounce flash writes and flush consent/completed evolution/family switches/app exit. There is no migration from browser localStorage into a physical board.
- Advance active simulation only while the app is open and awake. No offline progression or unattended need decay is introduced by this port. Play spends available energy even at full joy, without XP for energy expenditure alone; sleeping restores energy through meaningful care and waking earns no XP. The host model test naturally reaches level 100 and witnesses both Charmander evolutions using care/active-time cycles, without injecting needs or XP.
- Preserve meaningful-care XP cooldown, finite eight-prop progression, well/windmill, family habitat accents, bounded move effects, separate item/trade confirmation, sequential witnessed evolution and explicit reduced-motion control.

## Local build and host evidence

The complete embedded build passed after the gameplay and asset-lifetime fixes using ESP32 Arduino core 3.3.12 (`PHOSPHOR_VERSION=pet-dev-local`): application 2,221,982 bytes of 4,718,592; static globals 121,752 bytes; actual PHPK asset image 3,987,873 bytes of 6,291,456 (99 entries, including all 23 exact Pokémon binaries). Hardware testing remains outstanding; no uploaded build is implied.

Executed model, sprite-reader and actual App/controller tests under AddressSanitizer and UndefinedBehaviorSanitizer, plus the existing plugin framework suite. The C++ renderer exercised all 1,159 authentic sprite frames at three walking positions, with framebuffer guards and no frame-time C++ allocations in the host harness. Render sheets are produced by `tools/render_pet_firmware.py` from that renderer's RGB565 buffers, not browser canvases.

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

Pet state occupies a checked 188-byte wire record in NVS namespace `pet3`. Writes are debounced to ten active seconds, with immediate flushes on app exit, family switch and evolution consent/completion. Failure remains visible and progress remains usable in memory. The app exposes a reduced-motion control and retry-save action under Options. Host fixtures are not proof of ESP32 NVS power-loss durability.

## Verification gates

1. Pure C++ model tests: all families/species, exact thresholds, confirmation/defer/sequential evolution, cooldown, codec roundtrip/invalid records/transactional failures.
2. TPK2 tests: all original frames and malformed/truncated resources with sanitizers.
3. Actual C++ app/controller tests using hardware doubles, plus RGB565 captures from that renderer—not browser screenshots passed off as firmware output.
4. Existing plugin framework and runner regressions, packed-resource inspection and a complete ESP32 compile using Arduino core 3.3.12.
5. Independent review before an authorized commit/publication.

## Independent review and remaining limits

Independent review approved the embedded scope after the full-joy progression and mapped-asset lifetime fixes. The lifetime regression frees cached backing bytes under ASan and verifies both normal species and accepted evolution targets recover after failed replacement/remapping; actual Assets.cpp tests verify invalidation is published before unmapping. Mapping generation detection assumes the existing single UI loop; it is not cross-task synchronization.

Implementation and local verification are complete. No commit, push, firmware-site update or physical-device flash is part of this handoff. The live installer still serves the older framework-only build until separately updated.

Compilation and host captures do not validate the physical panel, flash filesystem, power-loss durability, touch driver responsiveness, actual PSRAM/DMA use or sustained hardware frame rate. Report those as untested until actual device testing is separately authorized and executed.
