# Plugin browser studies — 640 × 172

**Browser prototype only**, not firmware, a deployed site or a device installation. Open built **`index.html`** directly after the build below. `prototype.html` is the editable template; fonts, authentic sprite frames and `species.json` are embedded by `build.py`. No runtime network is needed.

## Preserved experiences

- **Spotify:** fictional sample tracks, playlist browser and local pause/play/next; **no audio**. Device speaker playback remains EXPERIMENTAL / unverified.
- **Stocks:** DIS, GOOGL, NVDA, TSLA, AAPL, MSFT, AMZN, META; sample pagination/detail and fresh/stale states. No live feed or invented provider integration.
- **Pokémon:** ambient landscape, no permanent need meters or care toolbar. Four existing Phosphor machine styles: VFD / C64 / Amiga / Atari. Original indexed pixels, nearest-neighbor integer scaling, real action frames with authentic idle fallback when an action is unavailable.

## Eight independent families / 23 forms

The outside-device **Family** selector starts or resumes a family without overwriting the others. Only the selected family accumulates active simulation time. Scene details include a water-edge pond, ghost mist, grass/forest canopy, distant birds, hanging silk and insect meadow accents. Style chrome, pixel fonts and the original Charmander landscape remain intact.

| Family | Explicit evolution sequence |
| --- | --- |
| Bulbasaur | Ivysaur at level 16 → Venusaur at level 32 |
| Charmander | Charmeleon at level 16 → Charizard at level 36 |
| Squirtle | Wartortle at level 16 → Blastoise at level 36 |
| Pikachu | Raichu using **Thunder Stone**; no level threshold |
| Gastly | Haunter at level 25 → Gengar via **simulated trade**; no invented trade level |
| Pidgey | Pidgeotto at level 18 → Pidgeot at level 36 |
| Caterpie | Metapod at level 7 → Butterfree at level 10 |
| Weedle | Kakuna at level 7 → Beedrill at level 10 |

Reaching eligibility never changes species. Stats **EVOLVE >**, keyboard E, or the outside review action opens **WITNESS / LATER**. Item and trade prompts explicitly label **USE THUNDER STONE / SIMULATE TRADE**; the labeled witness action performs that local simulation. No item inventory, battle rules or networking is implied. Later keeps the source and defers the transient hint until the next level; manual review remains available. Every transition requires separate consent, even after a level jump. Accepted targets survive reload and family switching; the already-consented reveal restarts from its source, without skipping stages.

The reveal lasts 2.4 active seconds, with slow silhouette changes and small sparkles, not full-screen flashing. Reduced motion uses a 0.25-second static reveal. Final animation uses an available real source action or idle.

## Moves: visual play, not a battle simulator

The outside **Move** selector and **Perform move — no XP** button are keyboard/screen-reader controls. In stats, the 44-pixel **MOVES** target opens a separate menu of the current form's catalog moves. Touching the creature still pets it; petting and care gestures were not replaced.

The catalog dispatches vine, water, electric, ghost, gust, silk, poison, fire and harden effects: local animated particles, projectiles, vine strokes, lightning, wind arcs, silk threads, poison bubbles and a hardened outline. Effects last **2.4 active seconds**, have a **5-active-second cooldown**, do not change needs or award XP, and never flash the whole display. Reduced motion uses a **1.2-second static effect**. Move names come from each form's metadata; this is a small illustrative move selection, not a complete canonical learnset or combat engine.

## Care and habitat

Touch the creature to pet (+8 sample joy); terrain at y ≥ 112 to walk; lower terrain at y ≥ 142 drops a snack. Redirection preserves the snack at its original location. Food and XP change only on actual arrival there, once. The middle-right edge (x ≥ 596, y 55–117) opens separate stats/care and returns. Feed, Play, Sleep/Wake and Clean retain 44px-high targets; sleeping blocks other care. Keyboard: C / Escape toggles care, arrows move, P pets, F drops food; E reviews evolution, Enter witnesses and Escape defers a prompt.

Active time independently unlocks grass / flowers / mushrooms at **120 / 300 / 600 seconds**. Levels **2 / 3 / 4 / 5 / 6** unlock stump / pond / shelter / well / windmill at **30 / 60 / 90 / 120 / 150 total XP**. Props are a finite derived set of eight, not serialized or appended. Windmill animation freezes with reduced motion. Bounds checks cover every species/action/frame over the full **132–516** walking interval, props and the edge control.

Meaningfully improving a need earns **10 XP**, at most once per **30 active seconds globally within the selected family**. Walking, move play, snack placement, waking, blocked care and full needs earn nothing. Each level takes **30 XP**, through **level 100 / 2970 XP**. The original brief LEVEL UP celebration remains separate from species evolution. No need decay or offline catch-up.

Outside **DEMO** controls persist changes: +2 active minutes, exactly one level, or jump to the next **level-based** evolution threshold. Threshold jump is disabled for item/trade/final forms, so it cannot invent a canonical level. Demo use sets the selected family's `demo` marker. **Reset all saved families** intentionally clears the entire existing key and resets the selected family to Charmander.

## Persistence / compatibility

The original localStorage key **`phosphor.habitat.v1`** is retained. Schema **version 3** keeps active fields directly accessible:

`{version:3, family, elapsed, xp, lastCare, species, evolution, deferredLevel, demo, records}`

`records` holds independent inactive family snapshots keyed by base dex. Switching snapshots the old family and resumes the chosen record or a fresh base. XP, species, elapsed time, cooldown, accepted evolution, deferral and demo marker remain independent. Position, illustrative needs, sleeping, move effects and transient prompts are intentionally not saved.

Valid v1 (through 150 XP) and v2 Charmander-family saves migrate without losing XP, elapsed time, cooldown, species, consent, deferral or demo marker. Only v1 lacks species/consent/demo fields and receives their original defaults. Normal saving writes version 3 back to the same key. Validation rejects malformed JSON, unsupported versions, impossible/mixed-family species, out-of-bounds fields, invalid adjacent targets and malformed inactive records. Invalid data starts fresh; storage read/write/quota denial leaves a usable in-memory simulation. Failed reset removal reports a tab-only reset, not a claim that saved data was erased.

Hidden tabs pause, frame deltas cap at 0.1 seconds, no wall-clock/offline progression. Saves occur on changes, approximately every active second, and page hide.

## Build and verification

From repository root:

```sh
python3 design/plugins/build.py
node design/plugins/verify-progression.mjs
/Users/tom/.hermes/cache/scratch/phosphor-render-venv/bin/python design/plugins/verify-browser.py
node design/plugins/verify.mjs
open design/plugins/index.html
```

- **`verify-progression.mjs`** checks catalog's exact 23 forms, all level boundaries, item/trade eligibility without fabricated levels, separate consent/defer/adjacent completion, switching/reload, v1/v2 migration, malformed inactive records, care cooldown/finite props/storage denial, every catalog move's effect, expiry, cooldown and static alternative. While catalog integration is pending, it can use a clearly labeled explicit contract fixture; that is model evidence, not sprite/browser evidence.
- **`verify.mjs`** exercises integrated UI, move-menu/dispatch, stats, care, original snack redirection, Spotify/stocks, all supplied sprite actions/frames against bounds, asset hashes, output dimensions and stale browser/source/export rejection. It rejects unresolved catalog/build placeholders.
- **`verify-browser.py`** runs actual Chromium animation, touch/scaled mapping, persistence and evolution/move controls. It exports actual canvas pixels and refreshes existing evidence plus the new family sheets/GIF. Dependencies: Playwright Chromium and Pillow in the rendering environment above.

**Integration checkpoint:** the UI/model change was developed alongside the independent asset/build change. A build must embed **both `__SPECIES_CATALOG__` as CATALOG and all 23 real `__SPRITE_DATA__` entries**. If those producer files are not yet ready, do not treat the template or unresolved built HTML as runnable, do not fabricate missing sprites, and do not reuse stale render hashes as fresh evidence. Run all commands above once integrated and visually inspect the sheets before delivery.

## Actual-canvas artifacts

All frames come from the built browser renderer, never independently redrawn:

- **`renders/family-contact-sheet.png`** — all 23 labeled real forms, 1984 × 1756.
- **`renders/family-evolutions.png`** — seven new family lines with level/item/trade labels, 1984 × 1530.
- **`renders/moves-demo.gif`** — seven new families' signature effects, 1280 × 374; 224 source frames.
- **`renders/family-captures.json`** — collected species/family/source-frame counts, asserted 23 forms and seven new families by Python.
- Existing `evolution-comparison.png`, `evolution-stats-comparison.png`, `evolution-demo.gif` preserve Charmander-line four-theme evidence.
- Existing `contact-sheet.png`, habitat/stats 2× and comparison PNGs; habitat progression PNG/GIF; well/windmill/level-up PNGs and GIFs; animated habitat GIF are all re-exported by the same script.
- `export-manifest.json`: exact 36 native theme/plugin/state mappings. `browser-verification.json`: executed checks, console errors, source/HTML/artifact hashes and dynamic source-frame totals.

These paths describe the exporter outputs, **not a substitute for successful current-run verification**. Check the current report hashes and commands before claiming completion.

## Artwork / scope

See **[CREDITS.md](CREDITS.md)** and original per-species asset credits for pinned URLs, binary hashes and notices. SpriteCollab art is CC BY-NC 4.0; TamaPoke project code has separate CC BY-NC-SA 4.0 notices. Decoder reuse is limited to indexed asset data, not gameplay. Pokémon rights remain with Nintendo / Game Freak / The Pokémon Company; unofficial, noncommercial fan prototype, not endorsed. These are **prototype-only assets, not GPL firmware assets**. No commercial/underlying-IP clearance or root-license change is implied.

Primary surface is an ambient **Monitor**, secondary care/inspect. No hero, card grid or permanent care dashboard. No commits, pushes, deployments, device writes or firmware modifications are included.
