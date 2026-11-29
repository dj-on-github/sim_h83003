#!/usr/bin/env python3
"""One routine, aligned against its V2 counterpart, differences only.

show.py prints both side by side from the top, which is fine for a short
routine and useless for a long one -- the two drift apart after the first
inserted instruction and every line after it reads as different. This aligns
the two routines against each other the way align.py aligns the images, and
prints only the hunks that really differ.

Usage:  python3 fdiff.py <name> [--context N] [--all]
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import subprocess
import sys

ROOT = 'bernina_artista180'
V3_IMAGE = f'{ROOT}/MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin'
V2_IMAGE = f'{ROOT}/artista180_v1_flat.bin'
ANALYSIS = f'{ROOT}/applicationv1/analysis'
CASES = f'{ROOT}/applicationv2/routines.json'

HEX = re.compile(r"H'([0-9A-F]+)")
BRANCH = re.compile(r"\b(?:B[A-Z]{1,2}|BRA|BSR|JMP)\s+H'([0-9A-F]{6})")


def shape(text):
    def blank(mo):
        v = int(mo.group(1), 16)
        if 0x200000 <= v < 0x251000:
            return "H'<C>"
        if 0x000F0000 <= v < 0x00120000 or 0x00FFD000 <= v < 0x01000000:
            return "H'<D>"
        return mo.group(0)
    return HEX.sub(blank, text)


def disasm(image, start, span):
    r = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', image, '--start', f'{start:06X}',
         '--end', f'{start + span:06X}', '--no-bytes', '--no-labels'],
        capture_output=True, text=True)
    out = []
    for l in r.stdout.splitlines():
        m = re.match(r"^\s+H'([0-9A-F]{6})\s\s(.*?)\s*$", l)
        if m:
            out.append((int(m.group(1), 16), m.group(2)))
    return out


def routine(image, start, limit):
    """From the entry to the RTS that nothing inside jumps past, and never
    past [limit].

    The limit is what makes this work at all on the screen handlers: they
    branch out to a shared epilogue that sits well past the end of the
    routine, so a target beyond the next routine's entry says nothing about
    where this one stops and is ignored.
    """
    body = disasm(image, start, min(limit - start, 0x4000))
    furthest = start
    for i, (a, t) in enumerate(body):
        mo = BRANCH.search(t)
        if mo:
            tgt = int(mo.group(1), 16)
            if start <= tgt < limit:
                furthest = max(furthest, tgt)
        if (t.startswith('RTS') or t.startswith('RTE')) and a >= furthest:
            return body[:i + 1]
    return body


def align(sa, sb):
    """Longest common subsequence over shapes.

    The routines here are a couple of thousand instructions at most, so the
    quadratic table is affordable and exact -- which the image-wide alignment
    cannot be, and which matters when the question is what one routine does
    differently rather than roughly where the two builds part company.
    """
    n, m = len(sa), len(sb)
    table = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(n):
        row, prev = table[i + 1], table[i]
        ai = sa[i]
        for j in range(m):
            row[j + 1] = prev[j] + 1 if ai == sb[j] else max(row[j], prev[j + 1])
    i, j, pairs = n, m, []
    while i > 0 and j > 0:
        if sa[i - 1] == sb[j - 1] and table[i][j] == table[i - 1][j - 1] + 1:
            pairs.append((i - 1, j - 1))
            i -= 1
            j -= 1
        elif table[i - 1][j] >= table[i][j - 1]:
            i -= 1
        else:
            j -= 1
    return pairs[::-1]


def main():
    name = sys.argv[1]
    if not name.startswith('_'):
        name = '_' + name
    ctx = 3
    if '--context' in sys.argv:
        ctx = int(sys.argv[sys.argv.index('--context') + 1])

    spec = json.load(open(CASES))
    starts = {}
    for c in spec['cases']:
        s, a = c['rebuilt'].get('symbol'), c['original'].get('addr')
        if s and a:
            starts.setdefault(s, int(a, 16))
    v3 = starts[name]
    code = {int(k, 16): int(v, 16)
            for k, v in json.load(open(f'{ANALYSIS}/map.json'))['code'].items()}
    # overrides.json wins over the alignment, the same way it does for
    # translate.py -- without this a routine the alignment could not pair, or
    # paired wrongly, is compared against whatever it happened to land on.
    try:
        code.update({int(k, 16): int(v, 16) for k, v in
                     json.load(open(f'{ANALYSIS}/overrides.json'))['code'].items()})
    except (FileNotFoundError, KeyError):
        pass
    v2 = code.get(v3)
    if v2 is None:
        print(f"{name}: V3 H'{v3:06X} has no mapped V2 address")
        return

    # The next routine's entry bounds each side.
    from bisect import bisect_right
    v3_all = sorted(starts.values())
    i = bisect_right(v3_all, v3)
    v3_limit = v3_all[i] if i < len(v3_all) else v3 + 0x4000
    v2_all = sorted(a for a in (code.get(x) for x in v3_all) if a)
    j = bisect_right(v2_all, v2)
    v2_limit = v2_all[j] if j < len(v2_all) else v2 + 0x4000

    A = routine(V3_IMAGE, v3, v3_limit)
    B = routine(V2_IMAGE, v2, v2_limit)
    sa = [shape(t) for _, t in A]
    sb = [shape(t) for _, t in B]
    pairs = align(sa, sb)
    print(f"{name}   V3 H'{v3:06X} ({len(A)} instrs)   "
          f"V2 H'{v2:06X} ({len(B)} instrs)")
    # Both ratios, because one of them on its own is misleading and that
    # cost real time. A low share of the V2 side can mean the pairing is
    # wrong OR that V1's routine is simply much smaller and sits inside
    # V2's. queue_edit_screen is 104 of 521 on the V2 side -- 20%, which
    # reads as "not found" -- and 104 of 126 on the V1 side, which is 83%
    # and says the pairing is right and the C is carrying 395 instructions
    # V1 has not got. functions.txt prints one number and cannot tell these
    # apart; module_run_control had 41% there and belonged somewhere else.
    #
    # Read them as a pair:
    #   V1 high, V2 low    the pairing is right; V1 is smaller. Trim the C.
    #   both high          the pairing is right and the two are close.
    #   both low           the tool did not find it. Place it by hand.
    print(f'{len(pairs)} of {len(A)} line up on the V2 side '
          f'({100 * len(pairs) / max(len(A), 1):.0f}%), '
          f'{len(pairs)} of {len(B)} on the V1 side '
          f'({100 * len(pairs) / max(len(B), 1):.0f}%)')
    print('=' * 92)

    ia = ib = 0
    hunks = 0
    for pa, pb in pairs + [(len(A), len(B))]:
        if pa > ia or pb > ib:
            hunks += 1
            print(f"--- V3 H'{A[ia][0]:06X}  ({pa - ia} instr)"
                  f"   V2 H'{B[ib][0]:06X}  ({pb - ib} instr)" if ia < len(A)
                  and ib < len(B) else '---')
            for k in range(max(ia - ctx, 0), ia):
                print(f'      {A[k][1]}')
            for k in range(ia, pa):
                print(f"  V3  H'{A[k][0]:06X}  {A[k][1]}")
            for k in range(ib, pb):
                print(f"  V2  H'{B[k][0]:06X}  {B[k][1]}")
            print()
        ia, ib = pa + 1, pb + 1
    print(f'{hunks} differing hunk(s)')


if __name__ == '__main__':
    main()
