# Pokémon families and move-effect scope

This expansion is for the **browser example**, not the ESP32 firmware or the published framework installer. Existing uncommitted browser work must be preserved.

## Requested families

| Family | Evolution path | Method |
|---|---|---|
| Bulbasaur | Bulbasaur → Ivysaur → Venusaur | Level 16, then 32 |
| Squirtle | Squirtle → Wartortle → Blastoise | Level 16, then 36 |
| Pikachu | Pikachu → Raichu | Explicit Thunder Stone action |
| Gastly (user wrote “ghastly”) | Gastly → Haunter → Gengar | Level 25, then explicitly simulated trade |
| Pidgey | Pidgey → Pidgeotto → Pidgeot | Level 18, then 36 |
| Caterpie | Caterpie → Metapod → Butterfree | Level 7, then 10 |
| Weedle | Weedle → Kakuna → Beedrill | Level 7, then 10 |
| Existing Charmander | Charmander → Charmeleon → Charizard | Level 16, then 36 |

Seven new families, 20 new forms; with the existing family, eight selectable families and 23 forms. No pre-evolutions, regional forms or Mega Evolutions are included in this request. Each transition must be witnessed/confirmed, may be deferred, and cannot skip an intermediate species after a level jump. Thunder Stone and simulated trade are explicit browser interactions, not fabricated canonical level requirements or networking.

## Experiences

- Keep the landscape-first default with the right-middle-edge stats/care toggle, four authentic Phosphor styles, actual TamaPoke sprite art and notices.
- Give families distinct habitat accents and move visuals, not only different labels.
- Moves are visual demonstrations, **not a battle simulator or a complete canonical moveset**. Use appropriate names/effects: vines/leaves, bubbles/water jets, electric arcs, ghostly mist/shadow projectiles, gusts, silk, hardening, poison stings and existing fire effects.
- Keep effects bounded, temporary, cooldown-limited and compatible with reduced motion; never use rapid full-screen flashing or award farmable care XP for effects.
- Preserve progress independently per family, including accepted/deferred evolution; migrate previous Charmander saves without data loss. Validate all saved IDs/relationships.
- Keep demo family/level/evolution/move controls outside the habitat. Stats carries authoritative species, level/XP and next evolution method.

## Verification requirements

Count/catalog all 23 forms and seven new families in a machine-readable asset manifest. Verify every requested asset, provenance and relevant credits. No fabricated replacement sprites when downloads fail. Test every transition, item/trade action, saved state migration, family switching and persistence; all sprite frames/action bounds against props; all move effects/cooldowns; reduced motion; original care/snack behavior and untouched Spotify/stocks samples. Refresh actual-browser evidence and canvas-derived images/GIFs, reject stale hashes.

No publication, commit, push, device writes or firmware changes are authorized by this expansion alone.
