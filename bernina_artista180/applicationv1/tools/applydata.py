#!/usr/bin/env python3
"""Puts the paired flash-data pointers into the C.

translate.py runs once, over the pristine V3 tree. By the time datamap.json
exists the C has been edited by hand, so this patches the constants in place
and touches nothing else. Only pointers datamap.json actually paired are
changed; the rest are left at their V3 values and listed.

Usage:  python3 applydata.py <analysis-dir> <src-dir> [--dry-run]
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import os
import re
import sys

HEX_C = re.compile(r'\b0x0*([0-9A-Fa-f]{1,8})UL\b')
DATA_LO, DATA_HI = 0x00251000, 0x00600000


def main():
    andir, src = sys.argv[1], sys.argv[2]
    dry = '--dry-run' in sys.argv
    m = {int(k, 16): int(v, 16)
         for k, v in json.load(open(f'{andir}/datamap.json')).items()}

    changed = left = 0
    unpaired = set()
    for name in sorted(os.listdir(src)):
        if not name.endswith(('.c', '.h')):
            continue
        text = open(f'{src}/{name}').read()

        def sub(mo):
            nonlocal changed, left
            v = int(mo.group(1), 16)
            if not (DATA_LO <= v < DATA_HI):
                return mo.group(0)
            if v in m:
                changed += 1
                return f'0x{m[v]:08X}UL'
            left += 1
            unpaired.add(v)
            return mo.group(0)

        new = HEX_C.sub(sub, text)
        if new != text and not dry:
            open(f'{src}/{name}', 'w').write(new)

    print(f'pointers moved: {changed}')
    print(f'left at their V3 value: {left} ({len(unpaired)} distinct)')
    if unpaired:
        with open(f'{andir}/unpaired_data.txt', 'w') as f:
            f.write('Flash-data pointers in the C that datamap.json could not '
                    'pair.\nThey still hold their V3 value, which in the V2 '
                    'image points at the wrong\ndata -- wrong picture, no other '
                    'symptom.\n\n')
            for a in sorted(unpaired):
                f.write(f"  H'{a:06X}\n")


if __name__ == '__main__':
    main()
