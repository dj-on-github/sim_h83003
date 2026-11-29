#!/usr/bin/env python3
"""Builds the flat V1 image the harness reads from the flash image.

host/artista_180_flash_v1.bin is not a picture of the address space. It is
0x8000 of boot ROM, then 3 MiB of flash that belongs at H'200000, then a
0x100 trailer of "5;5;5;..." that is the dump tool talking to itself. And the
1 MiB device at the top of that flash answers at two addresses: the code
reads the item catalogue at H'400000 and the settings at H'57FF80, which is
the same part seen through an alias, so the flat image has to carry both.

analysis/image_layout.md shows the evidence for all of it.

Usage:  python3 tools/mkflat.py            (from the repository root)
"""
import os
import sys

SRC = 'host/artista_180_flash_v1.bin'
OUT = 'bernina_artista180/artista180_v1_flat.bin'

BOOT_LEN = 0x8000          # boot ROM, at address nought
FLASH_AT = 0x200000        # where the flash belongs
FLASH_LEN = 0x300000       # 3 MiB of it
ALIAS_FROM = 0x400000      # the 1 MiB device at the top of the flash...
ALIAS_TO = 0x500000        # ...and the window the settings are read through
ALIAS_LEN = 0x100000


def main():
    if not os.path.exists(SRC):
        sys.exit(f'{SRC} not found -- run this from the repository root')
    src = open(SRC, 'rb').read()
    want = BOOT_LEN + FLASH_LEN + 0x100
    if len(src) != want:
        sys.exit(f'{SRC} is {len(src):#x} bytes, expected {want:#x}')

    flat = bytearray(b'\xFF' * 0x1000000)
    flat[0:BOOT_LEN] = src[0:BOOT_LEN]
    flat[FLASH_AT:FLASH_AT + FLASH_LEN] = src[BOOT_LEN:BOOT_LEN + FLASH_LEN]
    flat[ALIAS_TO:ALIAS_TO + ALIAS_LEN] = flat[ALIAS_FROM:ALIAS_FROM + ALIAS_LEN]

    # Three things that have to be true if the layout is right.
    assert flat[0x200100:0x200109] == b'NMMV01.47', 'identity block misplaced'
    assert flat[0x57FFB0:0x57FFB9] == b'NMMV01.47', 'settings alias misplaced'
    assert flat[0x57FF80] == 0xB4, 'configuration byte misplaced'

    open(OUT, 'wb').write(bytes(flat))
    print(f'wrote {OUT}, {len(flat):#x} bytes')


if __name__ == '__main__':
    main()
