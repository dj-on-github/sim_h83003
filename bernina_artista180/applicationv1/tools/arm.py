#!/usr/bin/env python3
"""A stretch of V2 code, with every address named the way V3 names it.

Reading V2 on its own means recognising H'11A366 as the thing V3 calls
H'11A25A, over and over, for a couple of thousand instructions. The shift
model already knows the answer, so this puts it in the margin: each line
gets the V3 address its operands correspond to, and a call gets the name of
the V3 routine it lands in when that routine has one.

Usage:  python3 arm.py <start> <end> [--plain]
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import subprocess
import sys

ROOT = 'bernina_artista180'
V2_IMAGE = (f'{ROOT}/artista180_v1_flat.bin')
ANALYSIS = f'{ROOT}/applicationv1/analysis'

HEX = re.compile(r"H'([0-9A-F]+)")


def main():
    start, end = int(sys.argv[1], 16), int(sys.argv[2], 16)

    sh = json.load(open(f'{ANALYSIS}/shifts.json'))
    blocks = [(int(b['lo'], 16), int(b['hi'], 16), b['shift'])
              for b in sh['blocks']]
    # The model runs V3 -> V2; reading V2 needs it the other way, and
    # inverted the blocks can overlap: a block resting on a single address
    # can land inside a wide one. So this looks for every block that holds
    # the address and takes the best-evidenced -- which is the widest, a
    # block's width being how many sightings agreed on it.
    back = sorted((lo + s, hi + s, -s) for lo, hi, s in blocks)

    def to_v3(a):
        if a >= 0xFFD000 or a < 0xF0000 or a >= 0x120000:
            return None                      # the chip, and what did not move
        holding = [(hi - lo, s) for lo, hi, s in back if lo <= a <= hi]
        return a + max(holding)[1] if holding else None

    code = json.load(open(f'{ANALYSIS}/map.json'))['code']
    v2_to_v3 = {int(v, 16): int(k, 16) for k, v in code.items()}

    spec = json.load(open(f'{ROOT}/application/routines.json'))
    named = {}
    for c in spec['cases']:
        s, a = c['rebuilt'].get('symbol'), c['original'].get('addr')
        if s and a:
            named.setdefault(int(a, 16), s.lstrip('_'))

    r = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', V2_IMAGE, '--start', f'{start:06X}',
         '--end', f'{end:06X}', '--no-bytes', '--no-labels'],
        capture_output=True, text=True)

    for line in r.stdout.splitlines():
        m = re.match(r"^\s+H'([0-9A-F]{6})\s\s(.*?)\s*$", line)
        if not m:
            continue
        addr, text = int(m.group(1), 16), m.group(2)
        notes = []
        for h in HEX.finditer(text):
            v = int(h.group(1), 16)
            if 0x200000 <= v < 0x251000:
                w = v2_to_v3.get(v)
                if w is not None:
                    notes.append(named.get(w, f"v3 H'{w:06X}"))
            else:
                w = to_v3(v)
                if w is not None and w != v:
                    notes.append(f"= v3 H'{w:06X}")
        note = ('   ; ' + ', '.join(notes)) if notes else ''
        print(f"  H'{addr:06X}  {text:<32}{note}")


if __name__ == '__main__':
    main()
