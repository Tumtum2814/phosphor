#!/usr/bin/env python3
"""Verify that the actual PHPK image includes every exact pet resource."""
from pathlib import Path
import hashlib
import json
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]

def verify(pack_path):
    blob = pack_path.read_bytes()
    magic, fmt, count, total, version = struct.unpack_from('<4sHHI16s', blob)
    assert magic == b'PHPK' and fmt == 1 and total == len(blob)
    assert total <= 0x600000
    entries = {}
    table_end = 28 + count * 32
    last_end = table_end
    for i in range(count):
        raw, offset, size = struct.unpack_from('<24sII', blob, 28 + i * 32)
        name = raw.split(b'\0')[0].decode('ascii')
        assert name not in entries and offset % 4 == 0
        assert last_end <= offset and offset + size <= len(blob)
        entries[name] = blob[offset:offset + size]
        last_end = offset + size
    catalog = json.loads((ROOT / 'design/plugins/species.json').read_text())
    additions = json.loads((ROOT / 'design/plugins/assets/starter-additions.json').read_text())
    catalog.update({k: v for k, v in additions.items()})
    assert len(catalog) == 32
    assert len({entry['family'] for entry in catalog.values()}) == 11
    for dex, entry in catalog.items():
        name = f'p{int(dex):03}'
        source = entry.get('binary', {})
        expected = (ROOT / 'design/plugins' / source['path']).read_bytes() if source else (ROOT / f'design/plugins/assets/{name}.bin').read_bytes()
        assert hashlib.sha256(expected).hexdigest() == source.get('sha256', hashlib.sha256(expected).hexdigest())
        assert entries.get(name) == expected, f'Pack missing or altered sprite: {name}'
        assert expected[:4] == b'TPK2'
    print(f'PASS: {len(catalog)} exact pet resources, 11 families, {count} pack entries; '
          f'{total} / {0x600000} bytes; SHA-256 {hashlib.sha256(blob).hexdigest()}; '
          f'version {version.rstrip(bytes([0])).decode()}')

if __name__ == '__main__':
    verify(Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'build/assets.bin')
