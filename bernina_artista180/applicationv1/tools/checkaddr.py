#!/usr/bin/env python3
"""Every address a C function uses, checked against the ROM routine it stands
for.

translate.py moves addresses by a model. A model can be wrong in one place
and right everywhere else, and the result builds, runs, and quietly reads the
wrong variable. This reads the addresses out of the C and out of the V2
routine and says which appear in one and not the other.

An address in the C that the ROM never mentions is the interesting case: it
is either a translation that landed somewhere the ROM does not use, or a
value the reconstruction computes rather than names. Either way it is worth a
look. The other direction -- in the ROM, not in the C -- is usually the
reconstruction folding several accesses into one expression.

Usage:  python3 checkaddr.py <name> <c-file>
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import subprocess
import sys
from bisect import bisect_right

ROOT = 'bernina_artista180'
V2_IMAGE = f'{ROOT}/artista180_v1_flat.bin'
A = f'{ROOT}/applicationv1/analysis'

C_HEX = re.compile(r'\b0x0*([0-9A-Fa-f]{1,8})UL\b')
ASM_HEX = re.compile(r"H'([0-9A-F]{6,8})")


def interesting(v):
    return (0x000F0000 <= v < 0x00120000 or 0x00FFD000 <= v < 0x01000000
            or 0x00251000 <= v < 0x00600000)


def main():
    name, cfile = sys.argv[1].lstrip('_'), sys.argv[2]

    code = {int(k, 16): int(v, 16)
            for k, v in json.load(open(f'{A}/map.json'))['code'].items()}
    try:
        code.update({int(k, 16): int(v, 16) for k, v in
                     json.load(open(f'{A}/overrides.json'))['code'].items()})
    except FileNotFoundError:
        pass
    spec = json.load(open(f'{ROOT}/application/routines.json'))
    v3 = {}
    for x in spec['cases']:
        s, a = x['rebuilt'].get('symbol'), x['original'].get('addr')
        if s and a:
            v3.setdefault(s.lstrip('_'), int(a, 16))
    start = code[v3[name]]
    ends = sorted(code[a] for a in v3.values() if a in code)
    i = bisect_right(ends, start)
    end = ends[i] if i < len(ends) else start + 0x1000

    src = open(cfile).read()
    m = re.search(r'^[a-z].*\b' + name + r'\s*\([^;]*$', src, re.M)
    body = src[m.start():src.index('\n}\n', m.start())]
    in_c = {int(x, 16) for x in C_HEX.findall(body)}
    in_c = {v for v in in_c if interesting(v)}

    r = subprocess.run(['dart', 'run', 'tool/disasm.dart', V2_IMAGE, '--start',
                        f'{start:06X}', '--end', f'{end:06X}', '--no-bytes',
                        '--no-labels'], capture_output=True, text=True)
    in_rom = {int(x, 16) for x in ASM_HEX.findall(r.stdout)}
    in_rom = {v for v in in_rom if interesting(v)}

    print(f"{name}: C has {len(in_c)}, the V2 routine "
          f"(H'{start:06X}-H'{end:06X}) has {len(in_rom)}")
    only_c = sorted(in_c - in_rom)
    print(f'  in the C, not in the ROM: '
          + (', '.join(f"H'{a:06X}" for a in only_c) if only_c else 'none'))
    only_rom = sorted(in_rom - in_c)
    print(f'  in the ROM, not in the C: '
          + (', '.join(f"H'{a:06X}" for a in only_rom) if only_rom else 'none'))


if __name__ == '__main__':
    main()
