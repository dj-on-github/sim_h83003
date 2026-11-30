#!/usr/bin/env python3
"""Case addresses that are not where the routine starts.

compare_routines calls the original at the address the case names, with a
sentinel return address on the stack. If the address is a few bytes INTO
the routine, the prologue's first pushes are skipped and the epilogue pops
that many bytes too many: RTS returns to whatever the frame held, the run
wanders off, and the case reads as "the original did not return" -- which
the tally files as not-work.

Three have been found by hand. queue_entry_unpack's H'203C56 was four bytes
past V1's extra PUSH.L ER3; sew_mode_arbitrate's H'205B34 was two pushes
in; module_sizes_screen's H'226568 was six bytes past PUSH.L ER2 and
PUSH.W R3, and took forty-nine cases with it.

The test: is there a push immediately before the address? PUSH.W Rn is
6D Fn and PUSH.L ERn is 01 00 6D Fn, so both are recognisable backwards.
An address that is also a call target is left alone -- two entries can
share a tail, and V1 does that -- unless nothing calls it at all.

Usage:  python3 tools/entrycheck.py
"""
import json
import os

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(HERE)
IMAGE = os.path.join(ROOT, 'artista180_v1_flat.bin')


def call_targets(d):
    out = set()
    for a in range(0x200000, 0x23C980):
        b = d[a]
        if b == 0x5E:
            out.add(int.from_bytes(d[a + 1:a + 4], 'big'))
        elif b == 0x5C and d[a + 1] == 0:
            disp = int.from_bytes(d[a + 2:a + 4], 'big', signed=True)
            out.add(a + 4 + disp)
        elif b == 0x55:
            disp = d[a + 1] - (256 if d[a + 1] >= 128 else 0)
            out.add(a + 2 + disp)
    return out


def table_targets(d):
    """Addresses that appear as a four-byte big-endian word in the image,
    which is how the screen bodies and the message arms are reached."""
    out = set()
    for a in range(0x200000, 0x23C980, 2):
        v = int.from_bytes(d[a:a + 4], 'big')
        if 0x200000 <= v < 0x23C980:
            out.add(v)
    return out


def push_before(d, a):
    """The address of the push that ends at [a], or None."""
    if d[a - 2] == 0x6D and 0xF0 <= d[a - 1] <= 0xF7:
        if a >= 4 and d[a - 4] == 0x01 and d[a - 3] == 0x00:
            return a - 4
        return a - 2
    return None


def classify(d, a):
    """What the V1 image holds at a case address."""
    if not (0x200000 <= a < 0x260000):
        return 'outside'
    if 0x23C966 <= a <= 0x23C973:
        return 'ROM THUNK'
    seg = d[a:a + 8]
    if seg[:4] in (b'\xff\xff\xff\xff', b'\x16\x58\x16\x58') or seg == b'\x00' * 8:
        return 'filler'
    if a >= 0x23C980:
        return 'past the end'
    return 'code'


def main():
    d = open(IMAGE, 'rb').read()
    spec = json.load(open(os.path.join(HERE, 'routines.json')))
    cases = {}
    for c in spec['cases']:
        a = c['original'].get('addr')
        if a:
            cases.setdefault(int(a, 16), []).append(
                c['rebuilt'].get('symbol') or c['name'])
    calls = call_targets(d)
    tables = table_targets(d)
    rows = []
    for a in sorted(cases):
        if not (0x200000 <= a < 0x23C980):
            continue
        p = push_before(d, a)
        if p is None:
            continue
        entry = p
        while True:
            q = push_before(d, entry)
            if q is None:
                break
            entry = q
        reached = a in calls or a in tables
        rows.append((len(cases[a]), a, entry, reached,
                     sorted(set(cases[a]))[:2]))
    rows.sort(reverse=True)

    # A second check, and the one that found queue_items_renumber: a case
    # address that is not application code at all. H'23C966..H'23C973 is a
    # table of JMP @@aa:8 thunks into the boot ROM, so a case there calls
    # the ROM's flash writer or host service with the routine's arguments.
    bad = []
    for a in sorted(cases):
        k = classify(d, a)
        if k != 'code':
            bad.append((len(cases[a]), a, k, sorted(set(cases[a]))[:2]))
    bad.sort(reverse=True)
    print('%d case addresses are not V1 application code' % len(bad))
    for n, a, k, syms in bad:
        print("  %4d cases  H'%06X  %-12s %s" % (n, a, k, ' '.join(syms)))
    print()
    print('%d case addresses have a push immediately before them' % len(rows))
    print()
    for n, a, entry, reached, syms in rows:
        print("  %4d cases  H'%06X -> H'%06X  %-6s %s"
              % (n, a, entry, 'called' if reached else 'UNCALLED',
                 ' '.join(syms)))


main()
