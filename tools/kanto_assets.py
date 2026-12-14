#!/usr/bin/env python3
"""Import pinned TamaPoke/PMD artwork and canonical Kanto catalog data.

Ordinary builds use checked-in compact packs, provenance and catalog, offline.
Use --import-from with the pinned source checkouts/snapshots to rebuild them.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from generate_pet_assets import ROOT, validate

TAMAPOKE = '5f377ea62b44abd727bff897b42f837de06c41b7'
SPRITECOLLAB = '939768a8b2b7576c22434c8fdccc88749e1e5b5e'
POKEAPI = '5787c890a4d0650e4c624bf1d17e5e7286b4500c'
DEX = range(1, 152)
SPRITES = ROOT / 'assets/pokemon'
DATA = ROOT / 'design/plugins/kanto'
HEADER = ROOT / 'firmware/src/boards/touch349/gadget/KantoCatalog.h'
TYPES = 'None Normal Fighting Flying Poison Ground Rock Bug Ghost Steel Fire Water Grass Electric Psychic Ice Dragon Dark Fairy'.split()
RARE = {58, 77, 83, 88, 95, 106, 107, 108, 111, 113, 114, 115, 122, 123,
        124, 125, 126, 127, 128, 131, 132, 137, 138, 140, 142, 143, 147}
LEGENDARY = {144, 145, 146, 150, 151}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def keys():
    return [f'{variant}{dex:03}' for dex in DEX for variant in ('p', 's')]


def compact(blob):
    """Copy real frames and drop transparent borders.

    Sample evenly within each action, putting the elapsed time of dropped
    frames onto the preceding retained frame to preserve the cycle length.
    Keep the horizontal anchor, and one common crop for the whole action.
    """
    if blob[:4] != b'TPK2':
        raise ValueError('unknown source codec')
    count, colors = struct.unpack_from('<BH', blob, 4)
    offset = 7 + colors * 2
    out = bytearray(blob[:offset])
    retained = []
    for _ in range(count):
        aid, w, h, n = struct.unpack_from('<BBBB', blob, offset)
        offset += 4
        dur = struct.unpack_from(f'<{n}H', blob, offset)
        offset += 2*n
        area = w*h
        pixels = blob[offset:offset + n*area]
        offset += n*area
        # Preserve full everyday movement. Keep two poses for common care
        # actions; ancillary actions still get one authentic pose each.
        limit = n if aid in (0, 1) else 2 if aid in (2, 3, 4, 5, 6) else 1
        nout = min(limit, n)
        selected = [i*n//nout for i in range(nout)] + [n]
        frames = [pixels[i*area:(i+1)*area] for i in selected[:-1]]
        xs, ys = [], []
        for frame in frames:
            for i, p in enumerate(frame):
                if p != 255:
                    xs.append(i % w)
                    ys.append(i // w)
        margin = min(min(xs), w - 1 - max(xs))
        top, bottom = min(ys), max(ys) + 1
        out.extend(struct.pack('<BBBB', aid, w-2*margin, bottom-top, nout))
        out.extend(struct.pack(f'<{nout}H', *(sum(dur[a:b]) for a, b in zip(selected, selected[1:]))))
        for frame in frames:
            for row in range(top, bottom):
                out.extend(frame[row*w+margin:(row+1)*w-margin])
        retained.append(aid)
    if offset != len(blob) or not {0, 1} <= set(retained):
        raise ValueError(f'invalid source or missing idle/walk: {retained}')
    out[4] = len(retained)
    return bytes(out)


def read_catalog(source):
    def rows(name):
        with (source / (name + '.csv')).open(encoding='utf-8', newline='') as f:
            return list(csv.DictReader(f))

    species = {int(r['id']): r for r in rows('pokemon_species')}
    names = {int(r['pokemon_species_id']): r['name'] for r in rows('pokemon_species_names')
             if r['local_language_id'] == '9'}
    types = {(int(r['pokemon_id']), int(r['slot'])): TYPES[int(r['type_id'])]
             for r in rows('pokemon_types') if int(r['pokemon_id']) in DEX}
    stats = {(int(r['pokemon_id']), int(r['stat_id'])): int(r['base_stat'])
             for r in rows('pokemon_stats') if int(r['pokemon_id']) in DEX}
    items = {r['item_id']: r['name'] for r in rows('item_names') if r['local_language_id'] == '9'}
    result = []
    edges = {}
    for r in rows('pokemon_evolution'):
        dex = int(r['evolved_species_id'])
        if dex not in DEX or r['version_group_id'] != '1':
            continue
        parent = int(species[dex]['evolves_from_species_id'])
        edges.setdefault(parent, []).append([dex, {'1': 'Level', '2': 'Trade', '3': 'Item'}[r['evolution_trigger_id']],
                                            int(r['minimum_level'] or 0), items.get(r['trigger_item_id'], '')])
    for dex in DEX:
        family = dex
        while int(species[family]['evolves_from_species_id'] or 0) in DEX:
            family = int(species[family]['evolves_from_species_id'])
        result.append(dict(id=dex, name=names[dex], family=family,
                           types=[types[dex, 1], types.get((dex, 2), 'None')],
                           edges=sorted(edges.get(dex, [])),
                           rarity=255 if family != dex else 2 if dex in LEGENDARY else 1 if dex in RARE else 0,
                           stats=[stats[dex, stat] for stat in (2, 3, 6)]))
    return result


def render_header(catalog):
    q = json.dumps
    arr = lambda values: '{' + ', '.join(map(str, values)) + '}'
    def types(entry):
        return ', '.join('PokemonType::' + t for t in entry['types'])
    lines = ['// Generated by tools/kanto_assets.py. Do not edit.', '#pragma once', '#include "PetTypes.h"',
             '', 'namespace pet {', 'struct KantoEntry {', '  uint16_t id, family;', '  const char *name;',
             '  PokemonType primary, secondary;', '  uint16_t next[3];', '  uint8_t level[3];',
             '  EvolutionKind evolution[3];', '  uint8_t rarity;', '  uint8_t atk, def, spe;', '};',
             'constexpr uint16_t KANTO_COUNT = 151;', 'static const KantoEntry KANTO[KANTO_COUNT] = {']
    for s in catalog:
        edges = (s['edges'] + [[0, 'None', 0, '']] * 3)[:3]
        lines.append('  {%d, %d, %s, %s, %s, %s, %s, %d, %s},' %
                     (s['id'], s['family'], q(s['name']), types(s), arr(e[0] for e in edges),
                      arr(e[2] for e in edges), arr('EvolutionKind::'+e[1] for e in edges), s['rarity'],
                      ', '.join(map(str, s['stats']))))
    lines += ['};', 'inline const KantoEntry *kanto(uint16_t id) {',
              '  return id && id <= KANTO_COUNT ? &KANTO[id-1] : nullptr;', '}',
              '// Single-edge legacy view; use kanto() for all branches.',
              'inline const Species *kantoSpecies(uint16_t id) {', '  static const Species all[KANTO_COUNT] = {']
    for s in catalog:
        edge = (s['edges'] or [[0, 'None', 0, '']])[0]
        lines.append('    {%d, %d, %s, %s, %d, EvolutionKind::%s, %d, %s, {}, 0},' %
                     (s['id'], s['family'], q(s['name']), types(s), *edge[:3], q(edge[3])))
    lines += ['  };', '  return id && id <= KANTO_COUNT ? &all[id-1] : nullptr;', '}', '} // namespace pet', '']
    return '\n'.join(lines).encode()


def manifest():
    return json.loads((DATA / 'manifest.json').read_text())


def verify():
    data = manifest()
    records = data['sprites']
    assert set(records) == set(keys())
    assert {p.name for p in SPRITES.iterdir()} == {key+'.bin' for key in records}
    assert HEADER.read_bytes() == render_header(data['catalog'])
    frames = size = 0
    for key, row in records.items():
        blob = (SPRITES / (key+'.bin')).read_bytes()
        assert len(blob) == row['bytes'] and digest(blob) == row['sha256'], key
        actions, count = validate(blob)
        assert actions == row['actions'], key
        frames += count
        size += len(blob)
    assert digest((DATA / 'credits.txt').read_bytes()) == data['credits_sha256']
    print(f'Verified {len(records)} authentic Kanto packs, {frames} frames, {size} sprite bytes')


def import_sources(tamapoke, pokeapi, credits):
    head = subprocess.check_output(['git', '-C', tamapoke, 'rev-parse', 'HEAD'], text=True).strip()
    assert head == TAMAPOKE, head
    records = {}
    data = dict(tamapoke=TAMAPOKE, spritecollab=SPRITECOLLAB, pokeapi=POKEAPI,
                catalog=read_catalog(pokeapi), sprites=records)
    credit_text = [f'SpriteCollab reference snapshot {SPRITECOLLAB}\n']
    for relative in ('LICENSE.md', 'credit_names.txt'):
        credit_text += [f'\n--- {relative} ---\n', (credits / relative).read_text(encoding='utf-8')]
    for key in keys():
        dex, shiny = int(key[1:]), key[0] == 's'
        original = 'tools/sdcard/mons/' + ('p'+key if shiny else key) + '.bin'
        full = subprocess.check_output(['git', '-C', tamapoke, 'show', TAMAPOKE+':'+original])
        blob = compact(full)
        actions, _ = validate(blob)
        credit_path = f'sprite/{dex:04}/' + ('0000/0001/' if shiny else '') + 'credits.txt'
        credit = (credits / credit_path).read_bytes()
        credit_text += [f'\n--- {key}: {credit_path} ---\n', credit.decode('utf-8')]
        records[key] = dict(source=original, source_sha256=digest(full), credit=credit_path,
                            credit_sha256=digest(credit), bytes=len(blob), sha256=digest(blob), actions=actions)
        (SPRITES / (key+'.bin')).write_bytes(blob)
    credit_blob = ''.join(credit_text).encode()
    data['credits_sha256'] = digest(credit_blob)
    DATA.mkdir(exist_ok=True)
    (DATA / 'credits.txt').write_bytes(credit_blob)
    (DATA / 'manifest.json').write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    HEADER.write_bytes(render_header(data['catalog']))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--import-from', type=Path, nargs=3, metavar=('TAMAPOKE', 'POKEAPI_CSV', 'SPRITECOLLAB_CREDITS'))
    args = parser.parse_args()
    if args.import_from:
        import_sources(*args.import_from)
    verify()
