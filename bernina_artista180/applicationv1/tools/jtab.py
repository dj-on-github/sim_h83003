#!/usr/bin/env python3
"""A switch's jump table, read out as addresses.

The disassembler reads a table as instructions, which is unreadable and
misleading. This reads it as what it is: N four-byte addresses, with the
arms that repeat collapsed so the default is obvious.

Usage:  python3 jtab.py <v3|v2> <address> <count> [--base N]
        --base is what the index is offset by, so the arms can be labelled
        with the value that reaches them rather than with 0..N.
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import sys
from collections import Counter

IMAGES = {
    'v3': 'bernina_artista180/MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin',
    'v2': ('bernina_artista180/'
           'artista180_v1_flat.bin'),
}


def main():
    which, addr, count = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3])
    base = 0
    if '--base' in sys.argv:
        base = int(sys.argv[sys.argv.index('--base') + 1], 0)
    img = open(IMAGES[which], 'rb').read()

    arms = []
    for i in range(count):
        a = addr + 4 * i
        arms.append(int.from_bytes(img[a:a + 4], 'big'))
    common = Counter(arms).most_common(1)[0]
    default = common[0] if common[1] > 1 else None

    print(f"{which} table at H'{addr:06X}, {count} arms, index + {base}")
    if default is not None:
        print(f"  default H'{default:06X}  ({common[1]} arms)")
    for i, t in enumerate(arms):
        if t == default:
            continue
        print(f"  {base + i:3d} (H'{base + i:02X})  ->  H'{t:06X}")


if __name__ == '__main__':
    main()
