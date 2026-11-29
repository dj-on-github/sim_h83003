#!/usr/bin/env python3
"""Turns the unaligned stretches into a list of C functions to look at.

align.py says which instructions did not line up. This says what they
belong to: routines.json already maps every original-image address to the
function that was written for it, so a stretch inside one of those is that
function's problem. What is left over is either data -- which disassembles
into .WORD and nonsense and does not need a function at all -- or code the
V3 reconstruction never covered.

Usage:  python3 classify.py <v3.asm> <v2.asm> <analysis-dir> <routines.json>
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import sys
from bisect import bisect_right
from collections import defaultdict

_HEX = re.compile(r"H'([0-9A-F]+)")
_BRANCH = re.compile(r"\\b(?:B[A-Z]{1,2}|BRA|BSR|JMP)\\s+H'([0-9A-F]{6})")

INSTR = re.compile(r"^\s+H'([0-9A-F]{6})\s\s(.*?)\s*$")


def load(path):
    addrs, texts = [], []
    for line in open(path):
        m = INSTR.match(line)
        if m:
            addrs.append(int(m.group(1), 16))
            texts.append(m.group(2))
    return addrs, texts


def main():
    v3asm, v2asm, andir, rjson = sys.argv[1:5]
    a_addr, a_text = load(v3asm)
    b_addr, b_text = load(v2asm)

    # ---- where each reconstructed routine starts, in the original image ---
    spec = json.load(open(rjson))
    starts = {}
    for c in spec['cases']:
        sym = c['rebuilt'].get('symbol')
        addr = c['original'].get('addr')
        if sym and addr:
            starts.setdefault(int(addr, 16), sym)
    keys = sorted(starts)
    print(f'{len(keys)} routines with an address in the original image')

    # Where each routine actually ends.
    #
    # Attributing a stretch to whichever routine precedes it says a routine
    # differs when what really differs is the code after it -- and a good
    # part of that code was never reconstructed, so there is nothing to
    # change. A routine ends at the RTS after which the next instruction
    # starts a frame, which is what a compiler emits between functions.
    index = {a: i for i, a in enumerate(a_addr)}
    ends = {}
    for k in keys:
        i = index.get(k)
        if i is None:
            ends[k] = k
            continue
        # A routine ends at the first RTS that nothing inside it jumps
        # past. Branch targets are collected on the way down, so an early
        # return in the middle does not end the scan and a table sitting
        # after the real end does not get swallowed.
        stop = i
        furthest = k
        while stop + 1 < len(a_text):
            t = a_text[stop]
            mo = _BRANCH.search(t)
            if mo:
                tgt = int(mo.group(1), 16)
                if tgt > furthest:
                    furthest = tgt
            if (t.startswith('RTS') or t.startswith('RTE')) \
                    and a_addr[stop] >= furthest:
                break
            stop += 1
            if stop - i > 4000:
                break
        # And never past the next named routine.
        j = bisect_right(keys, k)
        limit = keys[j] - 1 if j < len(keys) else a_addr[-1]
        ends[k] = min(a_addr[min(stop, len(a_addr) - 1)], limit)

    def owner(addr):
        i = bisect_right(keys, addr) - 1
        if i < 0:
            return (None, None)
        base = keys[i]
        if addr > ends[base]:
            return (base, None)          # past the routine: not its problem
        return (base, starts[base])

    # ---- the stretches ---------------------------------------------------
    gaps = json.load(open(f'{andir}/gaps.json'))

    def datalike(texts):
        """A table read as instructions.

        The giveaway is illegal encodings: real code has none, and a table of
        coordinates or offsets is full of them. One in five is well clear of
        anything a compiler emits and well under what a table produces.
        """
        if not texts:
            return False
        word = sum(1 for t in texts if t.startswith('.WORD'))
        if word * 5 >= len(texts):
            return True
        # Erased flash reads as this one instruction over and over.
        return all(t == "MOV.B #H'FF,R7L" for t in texts)

    # The same shape the alignment used: the instruction with its addresses
    # blanked, so two builds of it look alike.
    def shape(text):
        def blank(mo):
            v = int(mo.group(1), 16)
            if 0x200000 <= v < 0x251000:
                return "H'<C>"
            if 0x000F0000 <= v < 0x00120000 or 0x00FFD000 <= v < 0x01000000:
                return "H'<D>"
            return mo.group(0)
        return _HEX.sub(blank, text)

    sa = [shape(t) for t in a_text]
    sb = [shape(t) for t in b_text]

    # Code that moved rather than changed.
    #
    # The alignment walks both images forwards, so a routine that V2 puts
    # somewhere else entirely cannot be matched in place: it comes out as
    # missing here and appearing there, and the routine before it gets the
    # blame. Looking the stretch up by its shape says whether V2 has that
    # code somewhere -- and if it does, there is nothing to rewrite.
    WINDOW = 12
    v2_at = {}
    for j in range(len(sb) - WINDOW + 1):
        v2_at.setdefault(tuple(sb[j:j + WINDOW]), j)

    def moved_elsewhere(a0, a1):
        """Whether V2 has this code somewhere else.

        Tried from several points into the stretch, not just its start: a
        stretch usually opens with the last instruction or two of the routine
        before it, and anchoring on those would miss a routine that V2 does
        have. A match anywhere inside is enough to say the code exists.
        """
        for off in (0, 2, 4, 8, 16):
            if a1 - (a0 + off) < WINDOW:
                break
            j = v2_at.get(tuple(sa[a0 + off:a0 + off + WINDOW]))
            if j is not None:
                return b_addr[j]
        return None

    per_fn = defaultdict(lambda: {'v3': 0, 'v2': 0, 'stretches': 0,
                                  'from': None, 'moved': 0})
    data_instrs = 0
    uncovered = 0
    for a0, a1, b0, b1 in gaps:
        texts = a_text[a0:a1] or b_text[b0:b1]
        if datalike(texts):
            data_instrs += max(a1 - a0, b1 - b0)
            continue
        at = a_addr[a0] if a0 < len(a_addr) else (
            a_addr[a0 - 1] if a0 else 0)
        base, sym = owner(at)
        # A stretch a long way past the start of the routine that precedes
        # it is not that routine: it is whatever sits after the routine ends,
        # which in this image is nearly always a table. No routine here is
        # anything like a kilobyte of code.
        if sym is None:
            uncovered += max(a1 - a0, b1 - b0)
            continue
        e = per_fn[sym]
        if moved_elsewhere(a0, a1) is not None:
            e['moved'] += a1 - a0
            if e['from'] is None:
                e['from'] = base
            continue
        e['v3'] += a1 - a0
        e['v2'] += b1 - b0
        e['stretches'] += 1
        if e['from'] is None:
            e['from'] = base

    real = {k: v for k, v in per_fn.items() if v['v3'] or v['v2']}
    only_moved = len(per_fn) - len(real)
    ranked = sorted(real.items(), key=lambda kv: -max(kv[1]['v3'],
                                                     kv[1]['v2']))
    with open(f'{andir}/functions.txt', 'w') as f:
        f.write('Functions whose code did not line up between the two '
                'builds.\n')
        f.write('v3/v2 are how many instructions of the stretch fell on '
                'each side.\n\n')
        f.write('Code that V2 simply puts somewhere else is not listed: it '
                'is the same code,\nand the alignment can only report a move '
                'as a gap on both sides.\n\n')
        f.write(f'{"function":<34} {"at":>8} {"v3":>6} {"v2":>6} '
                f'{"runs":>5} {"moved":>7}\n')
        for sym, e in ranked:
            f.write(f'{sym:<34} {e["from"]:06X} {e["v3"]:6d} {e["v2"]:6d} '
                    f'{e["stretches"]:5d} {e["moved"]:7d}\n')
    print(f'functions that really differ: {len(ranked)}')
    print(f'functions whose code only moved:  {only_moved}')
    print(f'instructions in data-looking stretches: {data_instrs}')
    print(f'instructions outside any known routine:  {uncovered}')
    print()
    print(f'{"function":<34} {"at":>8} {"v3":>6} {"v2":>6}')
    for sym, e in ranked[:25]:
        print(f'{sym:<34} {e["from"]:06X} {e["v3"]:6d} {e["v2"]:6d}')


if __name__ == '__main__':
    main()
