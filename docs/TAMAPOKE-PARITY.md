# TamaPoke parity on Phosphor

Behavior reference: TamaPoke [`5f377ea62b44`](https://github.com/socquique/TamaPoke/tree/5f377ea62b44abd727bff897b42f837de06c41b7). Compare its [manual](https://github.com/socquique/TamaPoke/blob/5f377ea62b44abd727bff897b42f837de06c41b7/README.md#game-manual-the-actual-numbers), `pet.cpp`, tests and changelog. Implement behavior independently; retain the Phosphor license and existing separate sprite attribution. Where the manual and source conflict, follow tested runtime behavior where practical (e.g. the one-hour care-slip cooldown).

| Area | Disposition for Phosphor |
|---|---|
| Egg and hatch | **Keep/adapt:** three taps or three minutes, including elapsed time away when the board clock is valid. Preserve the egg-first chooser and Random plus eight requested starter options. |
| Care and age | **Implement:** minute ticks; hourly levels; food, joy, energy, hygiene, waste, baths, sleep floors, candy/weight, berry preferences, affection and care mistakes. Prior earned levels must not be lost. |
| Evolution | **Implement/adapt:** needs and mistakes gate level-based evolution; witness or defer. Retain Phosphor’s explicit item and simulated-trade choices and existing family progress. |
| Play | **Adapt:** timing game and strength bag with touch targets for the 640×172 panel; return results to care/training. Preserve cosmetic move effects as a separate activity. |
| Time and saves | **Adapt:** validate the existing Phosphor RTC, bound catch-up to 14 days, use gentler offline floors, and do not count clock rollback as time played. Decode older Phosphor saves; no TamaPoke NVS or browser save import. |
| Endings | **Implement/adapt:** explicitly witness release, farewell or runaway before returning to an egg, preserving other family records. Never delete a pet unattended. |
| Retention and catalog | **Implemented:** daily care streaks with milestones, eight medals, per-hatch genes, rarity and shiny rolls, and all 151 Kanto forms with separately tracked shinies. See [the embedded catalog and sprite pack](POKEMON-KANTO.md) for flash-budget adaptations. |
| Presentation and hardware | **Adapt:** keep Phosphor’s landscape, right-edge inspector, 12/24-hour clock, themes, and touch-aligned rotation. Do not port the round-panel firmware or Bluetooth time pairing. |

Open the right-edge inspector, then **Options → Pokédex / Medals**. The first egg keeps the requested starter chooser. Later rolled eggs hatch into the touring slot, which can be resumed from **Family → Touring Pet** without disturbing the 11 classic slots. If a touring pet is parked, ending a classic family's run returns to the chooser instead of replacing it. Version 4 saves migrate versions 1–3 without resetting classic family progress. The new genes and trained stats are displayed in **Medals**; they do not enable battles.
