#!/usr/bin/env python3
"""Pointers into the flash data, paired between the two builds.

align.py pairs code addresses and RAM addresses. It does not pair anything
else, and the graphics and pattern data above the code is "anything else":
a constant like H'34C8D3 is neither, so it falls through to the report as an
unexplained difference and the C keeps V3's value. Pointed at the V2 image
that value lands in the wrong bitmap, which comes out as the wrong pixels and
nothing else -- no crash, no wrong branch, just a picture that is not the one
the ROM draws.

They are easy to pair once you look in the right place. A routine that is
otherwise identical differs in one instruction, the two instructions have the
same shape, and the only thing between them is the constant. That is a pair.

Usage:  python3 datamap.py <v3.asm> <v2.asm> <analysis-dir>
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import sys
from collections import Counter

INSTR = re.compile(r"^\s+H'([0-9A-F]{6})\s\s(.*?)\s*$")
HEX = re.compile(r"H'([0-9A-F]+)")

# The flash above the application: pattern data, bitmaps, tables.
DATA_LO, DATA_HI = 0x000251000, 0x00600000


def load(path):
    a, t = [], []
    for line in open(path):
        m = INSTR.match(line)
        if m:
            a.append(int(m.group(1), 16))
            t.append(m.group(2))
    return a, t


def main():
    v3asm, v2asm, andir = sys.argv[1:4]
    a_addr, a_text = load(v3asm)
    b_addr, b_text = load(v2asm)
    gaps = json.load(open(f'{andir}/gaps.json'))

    votes = {}
    for a0, a1, b0, b1 in gaps:
        # One instruction against one instruction, and nothing else.
        if a1 - a0 != 1 or b1 - b0 != 1:
            continue
        x, y = a_text[a0], b_text[b0]
        hx = [int(m.group(1), 16) for m in HEX.finditer(x)]
        hy = [int(m.group(1), 16) for m in HEX.finditer(y)]
        if len(hx) != len(hy) or not hx:
            continue
        # The same instruction with the numbers blanked.
        if HEX.sub("#", x) != HEX.sub("#", y):
            continue
        for p, q in zip(hx, hy):
            if p == q or not (DATA_LO <= p < DATA_HI and DATA_LO <= q < DATA_HI):
                continue
            votes.setdefault(p, Counter())[q] += 1

    out, contested = {}, 0
    for p, c in votes.items():
        best, n = c.most_common(1)[0]
        if len(c) > 1 and n <= sum(c.values()) - n:
            contested += 1
            continue
        out[p] = best

    with open(f'{andir}/datamap.json', 'w') as f:
        json.dump({f'{k:06X}': f'{v:06X}' for k, v in sorted(out.items())}, f,
                  indent=0)
    print(f'{len(out)} data pointers paired ({contested} contested)')
    shifts = Counter(v - k for k, v in out.items())
    print('shifts, most common first:')
    for s, n in shifts.most_common(8):
        print(f'  {s:+8d}  x{n}')


if __name__ == '__main__':
    main()
