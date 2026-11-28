# Plugin browser studies — 640 × 172

Open `index.html` directly. It is self-contained, with embedded firmware bitmap fonts and actual Charmander animation frames; no network resources are needed to render or interact. The three device faces remain landscape-only 640 × 172 canvases, scaled proportionally in narrow windows. All provider data and pet state are explicitly **sample browser simulation**, not working firmware integrations.

## Experiences

- **Spotify:** now playing, sample pause/play/next, playlist browser. Fictional sample tracks and original abstract sleeve art. Device speaker playback remains **EXPERIMENTAL / unverified**, and the prototype produces no audio.
- **Stocks:** the existing eight-symbol paginated sample watchlist, quote selection/detail, fresh/stale switching, and page wraparound. No real market feed or investment claims.
- **Charmander:** an immersive, edge-to-edge pixel habitat, with actual downloaded TamaPoke / PMDCollab sprites. Idle, timed left/right wandering, sleep, eat, nod/petting, and pose animations use source frames. The habitat has no permanent heading, meters, care buttons, status bar or theme chrome. A subtle middle-right edge mark is the only persistent affordance.

### Pet touch paths

- Touch the creature: pet it (+8 sample joy); a brief HAPPY response disappears after 1.8 seconds.
- Touch terrain (y ≥ 112): set a walking destination, bounded to the habitat.
- Touch lower terrain (y ≥ 142): drop a snack; Charmander walks there, then eats (+20 sample food). Needs do not change until it reaches the snack.
- Tap the middle-right edge (x ≥ 596, y 55–117): open a **separate stats/care screen**. Same edge returns to the habitat.
- Care screen: 44px-high Feed, Play, Sleep/Wake and Clean regions. Sleeping blocks other care; wake it from care. Actions animate source frames and update illustrative needs.
- Keyboard with the canvas focused: C / Escape toggles care; arrows choose destinations; P pets; F drops food. Reset sample habitat is outside the device face.

This is a browser-only progression prototype, not a device integration. Fresh habitat has **zero unlocked props**. Active simulation time unlocks grass at **120 s**, flowers at **300 s**, mushrooms at **600 s**. Independently, levels **2 / 3 / 4** unlock a stump / pond / shelter at total **30 / 60 / 90 XP**. Level 1 starts at zero XP; maximum level is 4. The finite six-prop list is derived from thresholds, so crossing/repeating/reloading cannot duplicate objects. Props use each landscape's palette; foreground props sit below the foot line, and the far-bank shelter is left of the creature's walking bounds (96–568). Native sprite frames and actual painted-prop bounds are checked for non-overlap.

Meaningful care that improves a need (pet joy, feeding on snack arrival or Feed, Play joy, Clean hygiene, going to sleep for energy) awards **10 XP**, with one **global 30-active-second cooldown** across all actions. Walking, food placement alone, waking, blocked sleeping actions, and already-full needs award nothing. No need decay or evolution is implied. The outside-device **DEMO +2 active minutes / +1 level** controls bypass waiting/XP for review, use the same progression, and persist their changes; they are not live data.

Progression saves under versioned localStorage key `phosphor.habitat.v1`: validated version, bounded elapsed simulation seconds, XP, and cooldown position. Props are derived, not trusted serialized objects. Saves occur at unlock/care/demo changes, about once per active second, and on page hide. Reload retains habitat progress but resets illustrative care values, sleeping, position and animation. **No offline progression**: no wall-clock timestamps are used; hidden tabs pause, returning starts a new frame baseline, and live frame deltas cap at 0.1 s rather than catching up after stalls. Malformed/unsupported storage starts fresh; denied/quota storage runs in memory and reports the limitation outside the device. Reset intentionally removes saved progression/props; if storage removal is denied, it reports that only this tab reset.

## Sprite provenance / licenses

See **[CREDITS.md](CREDITS.md)** and preserved notices in `assets/`.

`assets/p004.bin` is the unmodified TPK2 Charmander asset from [socquique/TamaPoke](https://github.com/socquique/TamaPoke/blob/a441be28270b6d48cc922454df11618fe04d1e45/tools/sdcard/mons/p004.bin). Its original source is [PMDCollab/SpriteCollab sprite/0004](https://github.com/PMDCollab/SpriteCollab/tree/master/sprite/0004), whose per-species record credits **CHUNSOFT**. SpriteCollab publishes CC BY-NC 4.0 terms; TamaPoke code has separate CC BY-NC-SA 4.0 terms. Underlying Pokémon rights remain with their respective owners; these notices do not establish permission for all underlying IP.

No TamaPoke gameplay code was copied. `build.py` independently decodes the binary's documented palette/frames/durations. All 12 action groups / 59 source frames are embedded; rendering preserves the original RGB565 palette and pixel silhouette at integer 3× nearest-neighbor scale. No handmade substitute is used.

These noncommercial sprite assets, sprite-bearing HTML and exports are **prototype-only, not GPL firmware assets**. Firmware licensing is unchanged; no compatibility or production-distribution clearance is claimed.

## Build and verify

From repository root:

```sh
python3 design/plugins/build.py
# One-time browser verification dependencies in a chosen venv:
python -m pip install playwright pillow
python -m playwright install chromium
python design/plugins/verify-browser.py
node design/plugins/verify-progression.mjs
node design/plugins/verify.mjs
open design/plugins/index.html
```

`prototype.html` is the editable source template, not the runnable artifact. `build.py` embeds actual VFD/C64/Amiga firmware glyphs and the TPK2 asset into `index.html`. No other repo paths are changed.

`verify-progression.mjs`: **31 deterministic model checks** covering exact time and level boundaries, independent routes, global care cooldown, meaningful changes only, finite unique props and placements, simulation partition invariance, versioned reload, malformed/unsupported storage and quota/read failures.

`verify.mjs`: **80 state/behavior checks**, including redirected-snack preservation and food/XP only on actual snack arrival, actual painted prop bounds and sprite-pixel non-overlap along the entire walking range, demo controls, all stock rows/pages, care isolation and edge boundaries, timed movement/frame selection/sleep, pet/terrain/food responses, transient expiry, care actions, reset, keyboard paths, and no permanent habitat text. It also checks the asset SHA-256, self-contained HTML, exact 24-native-export matrix, derived image dimensions, GIF presence, and browser evidence matching the built HTML hash.

`verify-browser.py`: **41 real Chromium checks**, using touchscreen input (including scaled narrow-window hit mapping), actual requestAnimationFrame progression/wandering, all themes, care open/back, all care actions, petting, snack arrival/eating, feedback expiry, Spotify and stock regression paths, demo time/levels, real localStorage reload, malformed data, cooldown and denied/quota storage. Errors are collected; successful output records zero runtime/console errors in `renders/browser-verification.json`. The export tab alone freezes animation for deterministic captures; the live test tab does not.

## Actual canvas exports

All native PNGs and GIF frames come from the built browser's `canvas.toDataURL('image/png')`, not a separate drawing script.

- `renders/{theme}-{spotify,stocks,pet}.png`: 12 first screens; pet is the habitat.
- `renders/*-alternate.png`: 12 alternate screens; playlists, stale stock detail, **separate pet stats/care**.
- `renders/contact-sheet.png`: 1984 × 882, four theme rows × three plugin columns.
- `renders/pet-habitat-stats-comparison.png`: 2608 × 1576, all four themes, habitat versus care at **2× nearest-neighbor**.
- `renders/pet-habitat-2x.png`, `pet-stats-2x.png`: individual 1280 × 344 VFD views.
- `renders/pet-habitat-animated.gif`: 1280 × 344, eight-second canvas sequence demonstrating idle, walking, and pet response (80 source frames).
- `renders/habitat-progression.png`: 1984 × 882, all four themes × fresh / 10-active-minute level-1 / 10-active-minute level-4 habitats. Generated from 12 actual canvas captures.
- `renders/habitat-progression.gif`: 1280 × 374, ten-second progression demo (100 source frames) with clearly labeled time/level skips above, not inside, the device canvas.
- `renders/export-manifest.json`: exact 24 native files, theme/plugin/state/dimensions.

The comparison and first-screen contact sheet were visually inspected for actual sprite silhouette, landscape composition, text legibility and clipping. Rebuild **and rerun browser exports** after source changes; state verification rejects stale browser evidence by HTML hash.

## Visual audit

Pet: **Explore**, secondary care/inspect. Spotify/stocks retain their existing monitor/operate compositions. No hero, generic feature tile grid, glass, gradients, monument stats or decorative icon toppers: anti-slop score 0/10. Habitat themes change terrain/sky palettes, not the sprite's authentic pixel artwork. Firmware glyphs remain theme-specific on care and the other plugins; permanent C64 borders and Amiga window chrome are deliberately absent from the immersive habitat.

No commits, pushes, device writes, firmware changes, or root-license changes are part of this prototype revision.
