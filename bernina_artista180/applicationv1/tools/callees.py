#!/usr/bin/env python3
"""What a routine calls, and which of those differ or are failing.

A routine on the worklist often does not need rewriting at all: its own code
is fine and something below it is wrong. This walks down from a routine and
says where the first real difference is, so the search stops at the routine
that has to change rather than at the one whose cases happen to fail.

Usage:  python3 callees.py <name> [--depth N]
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
CALL = re.compile(r"(?:JSR @|BSR )H'([0-9A-F]{6})")


def main():
    name = sys.argv[1].lstrip('_')
    depth = 2
    if '--depth' in sys.argv:
        depth = int(sys.argv[sys.argv.index('--depth') + 1])

    code = {int(k, 16): int(v, 16)
            for k, v in json.load(open(f'{A}/map.json'))['code'].items()}
    try:
        code.update({int(k, 16): int(v, 16)
                     for k, v in json.load(open(f'{A}/overrides.json'))['code'].items()})
    except FileNotFoundError:
        pass
    inv = {}
    for k, v in code.items():
        inv.setdefault(v, k)

    spec = json.load(open(f'{ROOT}/application/routines.json'))
    v3_of, v2_of = {}, {}
    for x in spec['cases']:
        s, a = x['rebuilt'].get('symbol'), x['original'].get('addr')
        if s and a:
            s = s.lstrip('_')
            v3_of.setdefault(s, int(a, 16))
    for s, a in v3_of.items():
        if a in code:
            v2_of[s] = code[a]
    name_at = {v: k for k, v in v2_of.items()}
    starts = sorted(v2_of.values())

    differ = {m.group(1).lstrip('_')
              for l in open(f'{A}/functions.txt')
              for m in [re.match(r'^(_\w+)\s', l)] if m}
    failing = {l.strip() for l in open(f'{A}/failing_routines.txt')}

    def body(a):
        i = bisect_right(starts, a)
        end = starts[i] if i < len(starts) else a + 0x1000
        r = subprocess.run(
            ['dart', 'run', 'tool/disasm.dart', V2_IMAGE, '--start',
             f'{a:06X}', '--end', f'{min(end, a + 0x2000):06X}',
             '--no-bytes', '--no-labels'], capture_output=True, text=True)
        out = []
        for l in r.stdout.splitlines():
            for m in CALL.finditer(l):
                t = int(m.group(1), 16)
                if t in name_at and name_at[t] != name_at.get(a):
                    out.append(name_at[t])
        return out

    seen = set()

    def walk(n, d, prefix=''):
        if n in seen or d > depth or n not in v2_of:
            return
        seen.add(n)
        for callee in dict.fromkeys(body(v2_of[n])):
            mark = ('DIFFERS' if callee in differ else
                    ('fails' if callee in failing else ''))
            if mark:
                print(f"{prefix}  {callee:<28} {mark}")
            walk(callee, d + 1, prefix + '  ')

    print(f'{name}: what it reaches that differs or fails')
    walk(name, 0)


if __name__ == '__main__':
    main()
