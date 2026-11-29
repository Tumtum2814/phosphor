"""Embed firmware glyphs and independently decoded TPK2 artwork, never gameplay."""
from pathlib import Path
import json
import re
import struct

root = Path(__file__).resolve().parents[2]
out = Path(__file__).resolve().parent
src = root / 'firmware/src/boards/touch349/gadget'


def glyphs(data):
    return {int(cp, 16): [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', rows)]
            for cp, rows in re.findall(r'\{\s*0x([0-9A-Fa-f]+),\s*\{([^}]+)\}', data)}


def decode(species, name):
    """Preserve every authentic frame; derive bounds, never synthesize actions."""
    blob = (out / f'assets/p{species:03}.bin').read_bytes()
    assert blob[:4] == b'TPK2', f'{name}: expected TPK2'
    nacts, ncolors = struct.unpack_from('<BH', blob, 4)
    assert 0 < ncolors <= 255 and nacts > 0
    colors = struct.unpack_from(f'<{ncolors}H', blob, 7)
    palette = [f'#{round(((c >> 11) & 31)*255/31):02x}{round(((c >> 5) & 63)*255/63):02x}{round((c & 31)*255/31):02x}' for c in colors]
    actions = {}
    offset = 7 + ncolors * 2
    for _ in range(nacts):
        aid, w, h, nf = struct.unpack_from('4B', blob, offset)
        assert w and h and nf and aid not in actions
        offset += 4
        ms = list(struct.unpack_from(f'<{nf}H', blob, offset))
        assert all(t > 0 for t in ms)
        offset += nf * 2
        frames = [list(blob[offset+i*w*h:offset+(i+1)*w*h]) for i in range(nf)]
        offset += w*h*nf
        assert all(len(fr) == w*h for fr in frames)
        assert all(v == 255 or v < ncolors for fr in frames for v in fr)
        bounds = []
        for fr in frames:
            occupied = [(i % w, i // w) for i, p in enumerate(fr) if p != 255]
            assert occupied, f'{name} action {aid}: empty source frame'
            bounds.append([min(x for x, y in occupied), min(y for x, y in occupied),
                           max(x for x, y in occupied)+1, max(y for x, y in occupied)+1])
        baseline = max(b[3] for b in bounds)
        scale = min(3, 108 // baseline, 150 // w)
        assert scale >= 1, f'{name} action {aid}: cannot fit habitat without downsampling'
        actions[aid] = dict(w=w, h=h, ms=ms, frames=frames, bounds=bounds,
                            baseline=baseline, scale=scale)
    assert offset == len(blob)
    assert 0 in actions, f'{name}: no authentic idle fallback'
    return dict(name=name, source=f'TamaPoke/tools/sdcard/mons/p{species:03}.bin',
                palette=palette, actions=actions, scale=actions[0]['scale'])


def build():
    vfd = glyphs((src / 'VfdFont.h').read_text())
    retro = (src / 'ThemeFonts.h').read_text()
    fonts: dict[str, dict] = {'vfd': dict(w=5, h=7, adv=6, glyphs=vfd)}
    for name in ('c64', 'amiga'):
        block = retro.split(f'{name}_glyphs[] = {{', 1)[1].split('};', 1)[0]
        fonts[name] = dict(w=8, h=8, adv=8, glyphs=glyphs(block))
    catalog = json.loads((out / 'species.json').read_text())
    species = {dex: decode(int(dex), entry['name']) for dex, entry in catalog.items()}
    template = (out / 'prototype.html').read_text()
    assert template.count('__SPECIES_CATALOG__') <= 1
    # Placeholder is optional while the independently owned template integrates it.
    template = template.replace('__SPECIES_CATALOG__', json.dumps(catalog, separators=(',', ':')))
    template = template.replace('__SPRITE_DATA__', json.dumps(species, separators=(',', ':')))
    template = template.replace('__PROGRESSION_CODE__', (out / 'progression.js').read_text())
    assert template.count('__FONT_DATA__') == 1
    (out / 'index.html').write_text(template.replace('__FONT_DATA__', json.dumps(fonts, separators=(',', ':'))))
    print('Built self-contained index.html:', len(species), 'species;',
          {k: len(v['glyphs']) for k, v in fonts.items()})


if __name__ == '__main__':
    build()
