#!/usr/bin/env python3
"""Verify that the actual PHPK contains all 302 pinned embedded pet resources."""
from pathlib import Path
import struct
import sys

from kanto_assets import DEX, ROOT, digest, keys, manifest


def verify(pack_path):
    blob = pack_path.read_bytes()
    magic, fmt, count, total, version = struct.unpack_from('<4sHHI16s', blob)
    assert magic == b'PHPK' and fmt == 1 and total == len(blob)
    partition = next(line.split(',') for line in (ROOT / 'firmware/partitions.csv').read_text().splitlines()
                     if line.split(',')[0].strip() == 'assets')
    capacity = int(partition[4].strip(), 0)
    assert total <= capacity
    entries = {}
    last_end = 28 + count * 32
    for i in range(count):
        raw, offset, size = struct.unpack_from('<24sII', blob, 28 + i * 32)
        name = raw.split(b'\0')[0].decode('ascii')
        assert name and name not in entries and offset % 4 == 0
        assert last_end <= offset and offset + size <= len(blob)
        entries[name] = blob[offset:offset + size]
        last_end = offset + size
    assert last_end == total
    records = manifest()['sprites']
    assert set(records) == set(keys())
    for name, record in records.items():
        data = entries.get(name)
        assert data is not None, f'Pack missing sprite: {name}'
        assert len(data) == record['bytes'] and digest(data) == record['sha256'], f'Altered sprite: {name}'
    print(f'PASS: {len(DEX)} normal + {len(DEX)} shiny resources, {count} pack entries; '
          f'{total} / {capacity} bytes; SHA-256 {digest(blob)}; '
          f'version {version.rstrip(bytes([0])).decode()}')


if __name__ == '__main__':
    verify(Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'build/assets.bin')
