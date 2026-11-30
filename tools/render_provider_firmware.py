#!/usr/bin/env python3
"""Convert real C++ RGB565 frames, never redraw the app UI.
All exports are explicitly seeded host fixtures, not live API/hardware evidence.
"""
import argparse
import hashlib
import json
import pathlib
import re
import struct
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]

def png(path, width, height, rgb):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    rows = b''.join(b'\0' + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('renders', type=pathlib.Path)
    args = parser.parse_args()
    folder = args.renders
    files = sorted(folder.glob('*.rgb565'))
    if len(files) != 44:
        raise SystemExit(f'Expected 44 fixture frames, found {len(files)}')
    names = sorted({p.stem.split('-', 1)[1] for p in files})
    width, height = 4 * 660 + 20, len(names) * 210 + 70
    sheet = bytearray(bytes((12, 15, 23)) * width * height)
    # Only OUTER evidence labels use the repository bitmap font. UI pixels are copied verbatim.
    font_text = (ROOT / 'firmware/src/boards/touch349/gadget/ThemeFonts.h').read_text().split('inline const uint8_t *c64_rows')[0]
    font = {int(cp, 16): bytes(int(n, 16) for n in re.findall(r'0x[0-9A-Fa-f]+', rows)) for cp, rows in re.findall(r'\{ 0x([0-9A-Fa-f]+), \{([^}]+)\}', font_text)}
    def label(text, x, y):
        for c in text.upper():
            for dy, bits in enumerate(font.get(ord(c), bytes(8))):
                for dx in range(8):
                    if bits & (128 >> dx):
                        p = ((y + dy) * width + x + dx) * 3
                        sheet[p:p + 3] = bytes((224, 230, 245))
            x += 8
    label('ACTUAL C++ FRAMEBUFFER / SEEDED FIXTURES / NOT LIVE DATA / NOT DEVICE PHOTOS', 20, 15)
    themes = ('VFD', 'C64', 'AMIGA', 'ATARI')
    for t, theme in enumerate(themes):
        label(theme, 20 + t * 660, 40)
    manifest = {'evidence': 'actual C++ RGB565; seeded host fixtures; NOT LIVE; no device writes', 'dimensions': [640, 172], 'frames': []}
    for p in files:
        raw = p.read_bytes()
        if len(raw) != 640 * 172 * 2:
            raise SystemExit(f'Bad RGB565 size: {p}')
        rgb = bytearray()
        for (v,) in struct.iter_unpack('<H', raw):
            rgb.extend((((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
        png(p.with_suffix('.png'), 640, 172, rgb)
        t, name = p.stem.split('-', 1)
        x, y = 20 + int(t) * 660, 70 + names.index(name) * 210
        label(name + ' / FIXTURE', x, y)
        for row in range(172):
            pos = ((y + 18 + row) * width + x) * 3
            sheet[pos:pos + 640 * 3] = rgb[row * 640 * 3:(row + 1) * 640 * 3]
        manifest['frames'].append({'file': p.name, 'sha256': hashlib.sha256(raw).hexdigest()})
    g = ROOT / 'firmware/src/boards/touch349/gadget'
    manifest['sources'] = {n: hashlib.sha256((g / n).read_bytes()).hexdigest() for n in ('NetworkApps.cpp', 'ProviderModels.cpp', 'SpotifyApp.cpp', 'StocksApp.cpp', 'Vfd.cpp', 'Theme.cpp', 'ThemeFonts.cpp')}
    png(folder / 'provider-sheet.png', width, height, sheet)
    (folder / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(f'44 fixture PNGs + {folder / "provider-sheet.png"} ({width}x{height}); source-hashed manifest.json')

if __name__ == '__main__':
    main()
