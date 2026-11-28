# Prototype-only sprite attribution and license boundaries

## Actual Charmander asset

- Downloaded unchanged from [socquique/TamaPoke — tools/sdcard/mons/p004.bin](https://github.com/socquique/TamaPoke/blob/a441be28270b6d48cc922454df11618fe04d1e45/tools/sdcard/mons/p004.bin).
- Local original: `assets/p004.bin` (112,641 bytes), SHA-256 `9c76c734948f1de831a97651019b51326caf9a4d8d4ffa469c160157a85acd04`.
- TamaPoke revision: `a441be28270b6d48cc922454df11618fe04d1e45`.
- Original art source: [PMDCollab/SpriteCollab, sprite/0004](https://github.com/PMDCollab/SpriteCollab/tree/72b906e7dae9a4c2f1477e7c538c8f2fd8c225a5/sprite/0004). Per-species `credits.txt` names **CHUNSOFT** for these animations. The original credit record is preserved in `assets/Charmander-credits.txt`.
- SpriteCollab's repository license is **Creative Commons Attribution-NonCommercial 4.0 International** ([legal code](https://creativecommons.org/licenses/by-nc/4.0/legalcode)); local full copy: `assets/SpriteCollab-LICENSE.md`. This does not establish ownership or permission for underlying Pokémon intellectual property.
- Pokémon characters, names, designs and related rights belong to **Nintendo / Game Freak / The Pokémon Company**. This is an unofficial, noncommercial personal fan prototype, not endorsed by those companies.

## Transformation

`build.py` independently reads the documented TPK2 binary layout (little-endian RGB565 palette, indexed frames, per-frame millisecond durations). See [TamaPoke tools/pack_pmd.py](https://github.com/socquique/TamaPoke/blob/a441be28270b6d48cc922454df11618fe04d1e45/tools/pack_pmd.py) and [sdmon.cpp](https://github.com/socquique/TamaPoke/blob/a441be28270b6d48cc922454df11618fe04d1e45/sdmon.cpp) for format provenance. No TamaPoke gameplay code was copied.

All 12 supplied action groups / 59 source frames are embedded as indexed data in the self-contained HTML. Runtime uses original idle, left/right walk, sleep, eat, pose and nod frames at original packaged durations. Sprite pixels are not redrawn, smoothed, or palette-replaced: original RGB565 colors are expanded to RGB888 and enlarged at an integer 3× scale. Foot anchoring uses the lowest occupied pixel across each action. Habitat artwork and browser sample interactions are new prototype code. PNG/GIF exports reproduce the actual canvas including those sprite assets and retain these same attribution/noncommercial limitations.

## Separate licenses — not a firmware license change

TamaPoke's own project code is **CC BY-NC-SA 4.0**, credited to **Quique Tortosa and contributors**. Its original license summary and credits are preserved in `assets/TamaPoke-LICENSE` and `assets/TamaPoke-CREDITS.md`. The packaged sprites derive from the separately licensed SpriteCollab art, as TamaPoke's credits explicitly state.

These assets and the sprite-bearing HTML/exports are confined to `design/plugins/` for noncommercial visual review. They are **not relicensed under GPL**, and no claim is made that noncommercial assets are compatible with GPL firmware distribution. The Phosphor firmware license remains unchanged. Do not include these sprite binaries/data in production firmware or commercial distribution without resolving all relevant rights separately. The presence of copied sprites here is not permission to redistribute underlying Pokémon IP.
