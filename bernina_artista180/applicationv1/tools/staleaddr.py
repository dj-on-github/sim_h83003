#!/usr/bin/env python3
"""Which addresses in the C are V2's and were never translated.

The mechanical port left behind every address the data map could not place.
A store to one of them writes somewhere this build does not use: it compiles,
it runs, the routine's own cases may well pass, and it surfaces as a
*caller's* case failing on a byte the original never touched.

The map cannot find them -- that is why they were left. But the two images
can: an address V1's code never mentions and V2's does is V2's, whatever the
map says. That is all this does, and it is the cheapest triage available.

Four classes come out, and only the first is actionable in bulk:

  V2 only      V1 never refs it, V2 does        stale, must change
  both         both ref it                      per-site check; the ranges
                                                 overlap, so counting cannot
                                                 settle these
  V1 only      V1 refs it, V2 does not          fine
  neither      neither refs it directly         a computed base or an offset
                                                 into a block; fine

The "both" class is the trap. H'115CBA is referenced 150 times by V2 and 11
by V1, and H'115C86 19 times by V1 and once by V2 -- the same H'115Cxx page
holds live variables in both builds, so neither a range rule nor the map's
vote count can decide a site. Read the routine.

  python3 tools/staleaddr.py [--class v2only|both|v1only|neither] [--top N]

Needs the two disassemblies cached; it makes them if they are missing.
"""
import collections
import glob
import os
import re
import subprocess
import sys

ROOT = 'bernina_artista180'
V1_IMAGE = f'{ROOT}/artista180_v1_flat.bin'
V2_IMAGE = f'{ROOT}/MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin'
V1_END, V2_END = 0x23C97C, 0x24E6AF
CACHE = ('/private/tmp/claude-501/-Users-dj-src-sim-h83003/'
         '0e173d8a-2071-4e4b-b0a4-836ec01bbc06/scratchpad')
SRC = f'{ROOT}/applicationv1'


def disasm(image, end, path):
    if os.path.exists(path) and os.path.getsize(path) > 0:
        return open(path).read()
    out = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', image, '--start', '200000',
         '--end', f'{end:06X}', '--no-bytes', '--no-labels'],
        capture_output=True, text=True).stdout
    os.makedirs(CACHE, exist_ok=True)
    open(path, 'w').write(out)
    return out


def refs(text):
    c = collections.Counter()
    for a in re.findall(r"H'0*([0-9A-F]{5,6})\b", text):
        c[a.zfill(6)] += 1
    return c


def main():
    want = 'v2only'
    top = 20
    only = None
    args = sys.argv[1:]
    for i, a in enumerate(args):
        if a == '--class':
            want = args[i + 1]
        elif a == '--top':
            top = int(args[i + 1])
        elif a == '--addr':
            # Ask about named addresses rather than the worst of a class:
            # settling one routine means asking about the dozen bytes it
            # touches, and "is H'104078 in V1" is the whole question.
            only = [x.strip().upper().lstrip('H').lstrip("'")
                    for x in args[i + 1].split(',')]

    r1 = refs(disasm(V1_IMAGE, V1_END, f'{CACHE}/v1.asm'))
    r2 = refs(disasm(V2_IMAGE, V2_END, f'{CACHE}/v2.asm'))

    occ = collections.Counter()
    files = collections.defaultdict(set)
    for f in glob.glob(f'{SRC}/*.c') + glob.glob(f'{SRC}/*.h'):
        for a in re.findall(r'0x00([0-9A-F]{6})UL', open(f).read()):
            # Hardware registers and ROM are the same in both builds.
            #
            # The lower bound used to be H'100000, which threw away the
            # whole H'0Fxxxx page -- and that page is RAM, not hardware.
            # H'0FFFF2 against H'0FFFE1 in MOD_NUMBERS is exactly the kind
            # of thing this sweep exists to find, and it was invisible.
            # H'0E0000 is the real floor: below it is the data area both
            # builds share.
            if a.startswith('FF') or a < '0E0000':
                continue
            occ[a] += 1
            files[a].add(os.path.basename(f))

    klass = {}
    for a in occ:
        if r1[a] == 0 and r2[a] > 0:
            klass[a] = 'v2only'
        elif r1[a] and r2[a]:
            klass[a] = 'both'
        elif r1[a]:
            klass[a] = 'v1only'
        else:
            klass[a] = 'neither'

    tally = collections.Counter(klass.values())
    places = collections.Counter()
    for a, k in klass.items():
        places[k] += occ[a]
    print(f'addresses the C uses: {len(occ)} in {sum(occ.values())} places')
    for k, label in (('v2only', 'V2 only  (stale, must change)'),
                     ('both', 'both builds (per-site check) '),
                     ('v1only', 'V1 only  (fine)             '),
                     ('neither', 'neither (computed/offset)   ')):
        print(f'  {label}: {tally[k]:4} in {places[k]:5} places')

    if only:
        print()
        for a in only:
            if a not in occ:
                print(f"  H'{a}  not used by the C   "
                      f'V1 refs {r1[a]:3}  V2 refs {r2[a]:3}')
            else:
                print(f"  H'{a}  {occ[a]:3} places   V1 refs {r1[a]:3}  "
                      f'V2 refs {r2[a]:3}   {klass[a]}'
                      f"   {' '.join(sorted(files[a])[:3])}")
        return

    print(f'\n{want}, worst first:')
    rows = [(a, occ[a]) for a in occ if klass[a] == want]
    for a, n in sorted(rows, key=lambda x: -x[1])[:top]:
        print(f"  H'{a}  {n:3} places   V1 refs {r1[a]:3}  V2 refs {r2[a]:3}"
              f"   {' '.join(sorted(files[a])[:3])}")


main()
