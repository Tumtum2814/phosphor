"""Embed actual firmware bitmap glyphs; no external resources at runtime."""
from pathlib import Path
import json
import re
root = Path(__file__).resolve().parents[2]
out = Path(__file__).resolve().parent
src = root / 'firmware/src/boards/touch349/gadget'
def glyphs(data):
    return {int(cp, 16): [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', rows)]
            for cp, rows in re.findall(r'\{\s*0x([0-9A-Fa-f]+),\s*\{([^}]+)\}', data)}
vfd = glyphs((src / 'VfdFont.h').read_text())
retro = (src / 'ThemeFonts.h').read_text()
fonts: dict[str, dict] = {'vfd': dict(w=5, h=7, adv=6, glyphs=vfd)}
for name in ('c64', 'amiga'):
    block = retro.split(f'{name}_glyphs[] = {{', 1)[1].split('};', 1)[0]
    fonts[name] = dict(w=8, h=8, adv=8, glyphs=glyphs(block))
# Decode the published TPK2 asset, not TamaPoke gameplay code. Preserve indexed pixels.
import struct
blob = (out / 'assets/p004.bin').read_bytes()
assert blob[:4] == b'TPK2'
nacts, ncolors = struct.unpack_from('<BH', blob, 4)
colors = struct.unpack_from(f'<{ncolors}H', blob, 7)
palette = [f'#{round(((c >> 11) & 31)*255/31):02x}{round(((c >> 5) & 63)*255/63):02x}{round((c & 31)*255/31):02x}' for c in colors]
actions = {}
offset = 7 + ncolors * 2
for _ in range(nacts):
    aid, w, h, nf = struct.unpack_from('4B', blob, offset)
    offset += 4
    ms = list(struct.unpack_from(f'<{nf}H', blob, offset))
    offset += nf * 2
    frames = [list(blob[offset+i*w*h:offset+(i+1)*w*h]) for i in range(nf)]
    offset += w*h*nf
    baseline = max(i//w+1 for fr in frames for i,p in enumerate(fr) if p != 255)
    actions[aid] = dict(w=w, h=h, ms=ms, frames=frames, baseline=baseline)
assert offset == len(blob)
pmd = dict(source='TamaPoke/tools/sdcard/mons/p004.bin', palette=palette, actions=actions)
template = (out / 'prototype.html').read_text().replace('__SPRITE_DATA__', json.dumps(pmd, separators=(',', ':'))).replace('__PROGRESSION_CODE__', (out / 'progression.js').read_text())
assert template.count('__FONT_DATA__') == 1
(out / 'index.html').write_text(template.replace('__FONT_DATA__', json.dumps(fonts, separators=(',', ':'))))
print('Built self-contained index.html:', {k: len(v['glyphs']) for k, v in fonts.items()})
