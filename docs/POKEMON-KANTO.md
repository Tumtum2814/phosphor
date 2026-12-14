# Embedded Kanto catalog and sprite pack

`KantoCatalog.h` contains the original 151 National Pokédex species, 79 Kanto family roots and 72 evolution edges. It uses current canonical default-form types and base Attack, Defense and Speed from PokéAPI, with Red/Blue evolution methods limited to Kanto targets. In particular, Eevee has three stone branches, and trade/stone evolutions are not level evolutions. Egg rarity is a TamaPoke gameplay classification, not a claim about official encounter rates. The legacy browser and classic family catalog remain separate.

## Compact sprites

Every species has a normal `pNNN` and shiny `sNNN` asset. Both come from actual TamaPoke PMD packs, not a generic color transform. The TPK2 re-pack preserves the original RGB565 palette, all source Idle and Walk frames, and every source action present for a variant. It keeps up to two frames for actions 2–6 and one frame for other non-Idle/Walk actions. Transparent borders are cropped with a shared crop per action and the same horizontal center; retained frame durations absorb the omitted frames' time. No occupied pixels are resized, synthesized or recolored. On missing actions the existing allocation-free reader uses Idle.

The 302 packs contain 2,380 actions and 6,100 frames totaling 4,707,484 bytes. The complete PHPK, including the original scene art, uses 5,650,263 of the unchanged 6,291,456-byte asset partition (641,193 bytes free).

## Provenance and notices

- [TamaPoke binary source, pinned revision](https://github.com/socquique/TamaPoke/tree/5f377ea62b44abd727bff897b42f837de06c41b7/tools/sdcard/mons) · [credits and usage notices](https://github.com/socquique/TamaPoke/blob/5f377ea62b44abd727bff897b42f837de06c41b7/CREDITS.md) · [license](https://github.com/socquique/TamaPoke/blob/5f377ea62b44abd727bff897b42f837de06c41b7/LICENSE).
- [SpriteCollab credit reference, pinned snapshot](https://github.com/PMDCollab/SpriteCollab/tree/939768a8b2b7576c22434c8fdccc88749e1e5b5e) · [local normal/shiny credits, contributor names and license](../design/plugins/kanto/credits.txt). This credit snapshot is not a claim about the exact SpriteCollab revision used by TamaPoke.
- [PokéAPI metadata snapshot](https://github.com/PokeAPI/pokeapi/tree/5787c890a4d0650e4c624bf1d17e5e7286b4500c/data/v2/csv).
- [Manifest](../design/plugins/kanto/manifest.json): pinned revisions, source file names and SHA-256 values, per-variant credits, exact compact outputs and catalog values.

The separately credited SpriteCollab artwork is CC BY-NC 4.0, not GPL art. This is an unofficial personal, noncommercial fan port. Pokémon names, characters and designs belong to Nintendo / Game Freak / The Pokémon Company; neither the fan-art license nor inclusion here clears underlying IP rights. No TamaPoke gameplay code has been copied. See also [legacy asset notices](POKEMON-ASSET-LICENSES.md).

## Reproduce and verify

Ordinary builds run the offline check; no artwork or metadata downloads occur:

```sh
python3 tools/kanto_assets.py
bash tools/test_pet_sprites.sh
python3 tools/test_pet_catalog.py
python3 tools/pack_assets.py assets build/assets.bin kanto-local
python3 tools/verify_pet_pack.py build/assets.bin
```

To reconstruct the tracked files, use a TamaPoke checkout at the pinned revision, a directory containing `pokemon_species.csv`, `pokemon_species_names.csv`, `pokemon_types.csv`, `pokemon_stats.csv`, `pokemon_evolution.csv` and `item_names.csv` from the pinned PokéAPI snapshot, and a directory mirroring the SpriteCollab snapshot's `LICENSE.md`, `credit_names.txt`, `sprite/NNNN/credits.txt` and `sprite/NNNN/0000/0001/credits.txt` paths for dex 1–151. Then run:

```sh
python3 tools/kanto_assets.py --import-from /path/to/TamaPoke /path/to/csv /path/to/SpriteCollab
```

Keep these upstream checkouts outside the packed asset tree. Import writes the compact sprites, manifest, credits and generated Kanto header; compare the exact results with the checked-in files before updating any of the pins.
