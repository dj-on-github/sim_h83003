#!/usr/bin/env python3
"""Line the V2 application up against the V3 one, instruction by instruction.

The two images are the same program built twice. Almost every routine is the
same instructions in the same order; what moved is where things live -- the
RAM layout shifted, and the code with it. So a byte comparison says 90% of
the image differs and tells you nothing, while a comparison that ignores
addresses says most of it is identical and points straight at the parts that
are not.

The alignment is patience-style: instructions whose *shape* (the instruction
with its addresses blanked) occurs exactly once on each side are unambiguous
anchors, the longest increasing run of those is the skeleton, and the gaps
between them are filled in by matching outwards. Nothing is assumed about a
constant offset, because there isn't one.

Out of it come three things:

  map.json     V3 address -> V2 address, for code and for data separately
  diff.txt     the stretches that did not line up, which are the real changes
  report.txt   the counts

Usage:  python3 align.py <v3.asm> <v2.asm> <outdir>
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import sys
from bisect import bisect_left
from collections import Counter, defaultdict

# Where things live, so an operand can be told from a constant.
CODE_LO, CODE_HI = 0x200000, 0x251000
RAM_RANGES = [
    (0x000E0000, 0x00120000),   # the board's RAM: it starts at H'0E0000, not H'0F0000
    (0x00FFD000, 0x01000000),   # on-chip RAM and the register file
]

INSTR = re.compile(r"^\s+H'([0-9A-F]{6})\s\s(.*?)\s*$")
HEX = re.compile(r"H'([0-9A-F]+)")


def is_ram(v):
    return any(lo <= v < hi for lo, hi in RAM_RANGES)


def is_code(v):
    return CODE_LO <= v < CODE_HI


def load(path):
    """(addresses, texts) for one image."""
    addrs, texts = [], []
    with open(path) as f:
        for line in f:
            m = INSTR.match(line)
            if not m:
                continue
            addrs.append(int(m.group(1), 16))
            texts.append(m.group(2))
    return addrs, texts


def shape(text):
    """The instruction with every address blanked, so two builds of the same
    instruction look the same. A constant that is neither code nor RAM is
    left alone: changing one is a real difference and has to survive this."""
    def blank(m):
        v = int(m.group(1), 16)
        if is_code(v):
            return "H'<C>"
        if is_ram(v):
            return "H'<D>"
        return m.group(0)
    return HEX.sub(blank, text)


def operands(text):
    """The addresses in an instruction, in order."""
    return [int(m.group(1), 16) for m in HEX.finditer(text)]


def unique_anchors(sa, sb, a0, a1, b0, b1, n):
    """Positions starting a run of [n] shapes that occurs exactly once in
    each side's slice.

    One instruction on its own is nowhere near unique -- a machine this size
    has thousands of "MOV.B R0L,R0L" -- so the window is what makes an anchor
    mean something. It starts long enough to be unique almost everywhere and
    is shortened on the way down into the gaps, where there is less left to
    be ambiguous with.
    """
    if a1 - a0 < n or b1 - b0 < n:
        return []
    ca = Counter(tuple(sa[i:i + n]) for i in range(a0, a1 - n + 1))
    cb = Counter(tuple(sb[j:j + n]) for j in range(b0, b1 - n + 1))
    where_b = {}
    for j in range(b0, b1 - n + 1):
        g = tuple(sb[j:j + n])
        if cb[g] == 1:
            where_b[g] = j
    out = []
    for i in range(a0, a1 - n + 1):
        g = tuple(sa[i:i + n])
        if ca[g] == 1 and g in where_b:
            out.append((i, where_b[g]))
    return out


def longest_increasing(pairs):
    """The longest run of anchors that go forwards on both sides. Anchors
    that cross are code that moved relative to its neighbours, and taking
    the longest run is what drops them without having to decide which."""
    if not pairs:
        return []
    tails, back, idx = [], [None] * len(pairs), []
    for k, (_, j) in enumerate(pairs):
        p = bisect_left(tails, j)
        if p == len(tails):
            tails.append(j)
            idx.append(k)
        else:
            tails[p] = j
            idx[p] = k
        back[k] = idx[p - 1] if p else None
    out, k = [], idx[-1]
    while k is not None:
        out.append(pairs[k])
        k = back[k]
    return out[::-1]


# Window lengths, longest first. Below the last one a gap is taken to be a
# real difference rather than an alignment that has not been found yet.
WINDOWS = (8, 5, 3, 2, 1)


def align(sa, sb, a0, a1, b0, b1, depth=0, out=None):
    """Lines one slice up against another, and then does the same inside
    every gap it leaves. Common heads and tails are taken first, which is
    what makes the recursion terminate on the easy cases."""
    if out is None:
        out = []
    # A gap on one side only is an insertion or a deletion; nothing to align.
    if a0 >= a1 or b0 >= b1:
        return out

    while a0 < a1 and b0 < b1 and sa[a0] == sb[b0]:
        out.append((a0, b0))
        a0 += 1
        b0 += 1
    while a1 > a0 and b1 > b0 and sa[a1 - 1] == sb[b1 - 1]:
        a1 -= 1
        b1 -= 1
        out.append((a1, b1))
    if a0 >= a1 or b0 >= b1 or depth >= len(WINDOWS):
        return out

    anchors = longest_increasing(
        unique_anchors(sa, sb, a0, a1, b0, b1, WINDOWS[depth]))
    if not anchors:
        return align(sa, sb, a0, a1, b0, b1, depth + 1, out)

    prev_i, prev_j = a0 - 1, b0 - 1
    for i, j in anchors:
        if i <= prev_i or j <= prev_j:
            continue
        align(sa, sb, prev_i + 1, i, prev_j + 1, j, depth + 1, out)
        out.append((i, j))
        prev_i, prev_j = i, j
    align(sa, sb, prev_i + 1, a1, prev_j + 1, b1, depth + 1, out)
    return out


def main():
    v3asm, v2asm, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    a_addr, a_text = load(v3asm)
    b_addr, b_text = load(v2asm)
    sa = [shape(t) for t in a_text]
    sb = [shape(t) for t in b_text]
    print(f'V3 {len(sa)} instructions, V2 {len(sb)}')

    sys.setrecursionlimit(100000)
    matched = sorted(set(align(sa, sb, 0, len(sa), 0, len(sb))))
    print(f'aligned instructions: {len(matched)} '
          f'({100 * len(matched) / len(sa):.1f}% of V3)')

    # ---- the address map, from operands of aligned instructions ----------
    code_votes = defaultdict(Counter)
    data_votes = defaultdict(Counter)
    # How far inside a run of aligned instructions each sighting was. One
    # sighting at the edge of a run may be an alignment that slipped by an
    # instruction; one with several aligned neighbours either side is as
    # good as several sightings, and most addresses are only referenced once.
    data_depth = defaultdict(int)
    matchset = {i for i, _ in matched}
    def depth_at(i):
        d = 0
        while d < 4 and (i - d - 1) in matchset and (i + d + 1) in matchset:
            d += 1
        return d
    const_changes = []
    for i, j in matched:
        oa, ob = operands(a_text[i]), operands(b_text[j])
        if len(oa) != len(ob):
            continue
        for x, y in zip(oa, ob):
            if is_code(x) and is_code(y):
                code_votes[x][y] += 1
            elif is_ram(x) and is_ram(y):
                data_votes[x][y] += 1
                data_depth[x] = max(data_depth[x], depth_at(i))
            elif x != y:
                const_changes.append((a_addr[i], b_addr[j], x, y, a_text[i],
                                      b_text[j]))
    # every aligned instruction is itself a code correspondence
    for i, j in matched:
        code_votes[a_addr[i]][b_addr[j]] += 1

    def settle(votes):
        out, contested = {}, 0
        for k, c in votes.items():
            best, n = c.most_common(1)[0]
            if len(c) > 1 and n <= sum(c.values()) - n:
                contested += 1
                continue
            out[k] = best
        return out, contested

    code_map, code_bad = settle(code_votes)
    data_map, data_bad = settle(data_votes)
    print(f'code map: {len(code_map)} addresses ({code_bad} contested)')
    print(f'data map: {len(data_map)} addresses ({data_bad} contested)')

    with open(f'{outdir}/map.json', 'w') as f:
        json.dump({
            'code': {f'{k:06X}': f'{v:06X}' for k, v in sorted(code_map.items())},
            'data': {f'{k:06X}': f'{v:06X}' for k, v in sorted(data_map.items())},
            # How many aligned instructions agreed on each data mapping. One
            # is a single sighting and may be an alignment that slipped; the
            # shift model uses this to tell a real move from a stray vote.
            'dataVotes': {f'{k:06X}': data_votes[k][v]
                          for k, v in sorted(data_map.items())},
            'dataDepth': {f'{k:06X}': data_depth[k]
                          for k, v in sorted(data_map.items())},
        }, f, indent=0)

    # ---- what did not line up -------------------------------------------
    gaps = []
    prev_i, prev_j = -1, -1
    for i, j in matched:
        if i > prev_i + 1 or j > prev_j + 1:
            gaps.append((prev_i + 1, i, prev_j + 1, j))
        prev_i, prev_j = i, j
    if prev_i + 1 < len(sa) or prev_j + 1 < len(sb):
        gaps.append((prev_i + 1, len(sa), prev_j + 1, len(sb)))

    with open(f'{outdir}/gaps.json', 'w') as f:
        json.dump(gaps, f)
    gaps.sort(key=lambda g: -(max(g[1] - g[0], g[3] - g[2])))
    with open(f'{outdir}/diff.txt', 'w') as f:
        f.write(f'{len(gaps)} stretches did not line up.\n')
        f.write('Largest first. "V3 only" is code the V2 build does not have '
                'in that place, and the other way round.\n\n')
        for a0, a1, b0, b1 in gaps:
            f.write('=' * 70 + '\n')
            f.write(f"V3 H'{a_addr[a0] if a0 < len(a_addr) else 0:06X}"
                    f"-H'{a_addr[a1 - 1] if a1 - 1 < len(a_addr) and a1 > a0 else 0:06X}"
                    f'  {a1 - a0} instruction(s)\n')
            f.write(f"V2 H'{b_addr[b0] if b0 < len(b_addr) else 0:06X}"
                    f"-H'{b_addr[b1 - 1] if b1 - 1 < len(b_addr) and b1 > b0 else 0:06X}"
                    f'  {b1 - b0} instruction(s)\n')
            for k in range(a0, min(a1, a0 + 60)):
                f.write(f"  V3  H'{a_addr[k]:06X}  {a_text[k]}\n")
            if a1 - a0 > 60:
                f.write(f'  V3  ... {a1 - a0 - 60} more\n')
            for k in range(b0, min(b1, b0 + 60)):
                f.write(f"  V2  H'{b_addr[k]:06X}  {b_text[k]}\n")
            if b1 - b0 > 60:
                f.write(f'  V2  ... {b1 - b0 - 60} more\n')
            f.write('\n')

    with open(f'{outdir}/report.txt', 'w') as f:
        f.write(f'V3 instructions      {len(sa)}\n')
        f.write(f'V2 instructions      {len(sb)}\n')
        f.write(f'aligned              {len(matched)}'
                f'  ({100 * len(matched) / len(sa):.1f}% of V3)\n')
        f.write(f'unaligned stretches  {len(gaps)}\n')
        f.write(f'code addresses mapped {len(code_map)}\n')
        f.write(f'data addresses mapped {len(data_map)}\n')
        f.write(f'constant changes      {len(const_changes)}\n\n')
        f.write('Constants that changed inside otherwise identical '
                'instructions:\n')
        for aa, bb, x, y, ta, tb in const_changes[:400]:
            f.write(f"  V3 H'{aa:06X} {ta}\n  V2 H'{bb:06X} {tb}\n\n")
    print(f'constant changes: {len(const_changes)}')
    print(f'unaligned stretches: {len(gaps)}')


if __name__ == '__main__':
    main()
