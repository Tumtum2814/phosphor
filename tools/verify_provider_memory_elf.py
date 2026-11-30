#!/usr/bin/env python3
"""Verify that the final ESP32 ELF really installs the scoped mbedTLS allocator.

A compiled wrapper alone is insufficient: the SDK's calloc function pointer
must refer to it. Uses installed Xtensa binutils; does not access a device.
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import sys


def verify(elf: Path, tools: Path) -> None:
    prefix = str(tools / 'xtensa-esp32s3-elf-')
    symbols = subprocess.check_output([prefix + 'nm', '-a', str(elf)], text=True)
    needed = {'mbedtls_calloc_func', '__wrap_esp_mbedtls_mem_calloc'}
    found = {}
    for line in symbols.splitlines():
        columns = line.split()
        if len(columns) == 3 and columns[2] in needed:
            if columns[2] in found:
                raise ValueError('Ambiguous allocator symbol: ' + columns[2])
            found[columns[2]] = int(columns[0], 16)
    if found.keys() != needed:
        raise ValueError('Missing allocator symbols: ' + ', '.join(sorted(needed - found.keys())))
    pointer = found['mbedtls_calloc_func']
    wrapper = found['__wrap_esp_mbedtls_mem_calloc']
    data = subprocess.check_output([
        prefix + 'objdump', '-s', '--start-address=' + hex(pointer),
        '--stop-address=' + hex(pointer + 4), str(elf)
    ], text=True)
    match = re.search(r'^\s*' + format(pointer, 'x') + r'\s+([0-9a-fA-F]{8})\b', data, re.M)
    if not match:
        raise ValueError('Cannot read allocator function pointer from ELF data')
    actual = struct.unpack('<I', bytes.fromhex(match.group(1)))[0]
    if actual != wrapper:
        raise ValueError(f'Allocator bypasses PSRAM wrapper: 0x{actual:x} != 0x{wrapper:x}')
    print(f'PASS final ELF: mbedtls_calloc_func@0x{pointer:x} -> scoped PSRAM wrapper@0x{wrapper:x}')
    print('This verifies linkage, not physical TLS or available hardware memory.')


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--elf', type=Path, default=Path('build/firmware.ino.elf'))
    parser.add_argument('--tools', type=Path, help='directory containing Xtensa binutils')
    args = parser.parse_args()
    try:
        tools = args.tools
        if tools is None:
            matches = list((Path.home() / 'Library/Arduino15/packages/esp32/tools/esp-x32').glob('*/bin/xtensa-esp32s3-elf-nm'))
            if len(matches) != 1:
                raise ValueError('Use --tools to select the installed Xtensa toolchain')
            tools = matches[0].parent
        verify(args.elf, tools)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print('FAIL final ELF allocator verification: ' + str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
