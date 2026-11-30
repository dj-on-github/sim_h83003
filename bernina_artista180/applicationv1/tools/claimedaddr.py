#!/usr/bin/env python3
"""Every address a C routine's comment claims, checked for being code at all.

The port's doc comments name the V1 address each routine stands for. Three
of those have now turned out to be wrong in a way nothing else catches:
H'23155E is a lone RTS, H'23C0C4 is a run of NOPs and H'23C732 is the
H'1658 filler the image is padded with. A routine whose address is filler
was never placed -- the comment is V2's address translated by a model that
had nothing to translate it to -- and no case can tell you, because the
case runs the C against whatever happens to be at that address.

This reads the first H'xxxxxx out of each function's doc comment and asks
what the V1 image holds there:

    filler     H'1658 repeated, or H'FFFF, or a run of NOPs -- not code
    rts        a single RTS: a stub, which may be right (see H'23155E)
    v2code     H'23C980 or above, past the end of V1's code at H'23C940:
               the address is V2's own, untranslated
    notcode    outside H'200000..H'23C980 and not V2 code either -- nearly
               always a RAM or flash address the comment names first, so
               not a claim about where the routine is
    code       something else, which this does not try to verify further

Usage:  python3 tools/claimedaddr.py [--all]

Without --all the notcode and code classes are left out, which leaves the
work.
"""
import re
import sys
import glob
import os

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMAGE = os.path.join(os.path.dirname(HERE), 'artista180_v1_flat.bin')

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long|int|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')
ADDR = re.compile(r"H'([0-9A-F]{6})")


def classify(d, a):
    if 0x23C980 <= a < 0x260000:
        return 'v2code', 'above V1\'s code, so V2\'s own address'
    if not (0x200000 <= a < 0x23C980):
        # Most of these are a RAM or flash address the comment happens to
        # name before any code address; they are not a claim about where the
        # routine is.
        return 'notcode', ''
    seg = d[a:a + 16]
    if seg[:4] == b'\x16\x58\x16\x58':
        return 'filler', 'H\'1658 repeated'
    if seg[:4] == b'\xff\xff\xff\xff':
        return 'filler', 'H\'FFFF repeated'
    if seg[:8] == b'\x00' * 8:
        return 'filler', 'NOPs'
    if seg[:2] == b'\x54\x70':
        return 'rts', 'RTS and nothing else'
    return 'code', ''


def main():
    show_all = '--all' in sys.argv
    d = open(IMAGE, 'rb').read()
    rows = []
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        lines = open(path).read().split('\n')
        comment = []
        for i, line in enumerate(lines):
            s = line.strip()
            if s.startswith('/*') or (comment and s.startswith('*')):
                comment.append(s)
                if s.endswith('*/') and not s.startswith('/*'):
                    pass
                continue
            m = FUNC.match(line)
            if m and comment:
                text = ' '.join(comment)
                hits = ADDR.findall(text)
                if hits:
                    a = int(hits[0], 16)
                    kind, why = classify(d, a)
                    rows.append((kind, os.path.basename(path), i + 1,
                                 m.group(1), a, why,
                                 'NOT PLACED' in text or
                                 'UNREACHABLE' in text))
            if s and not s.startswith('*'):
                comment = []
    order = {'filler': 0, 'rts': 1, 'v2code': 2, 'notcode': 3, 'code': 4}
    rows.sort(key=lambda r: (order[r[0]], r[1], r[2]))
    counts = {}
    for r in rows:
        counts[r[0]] = counts.get(r[0], 0) + 1
    print('%d routines carry an address in their comment' % len(rows))
    for k in ('filler', 'rts', 'v2code', 'notcode', 'code'):
        print('  %-8s %4d' % (k, counts.get(k, 0)))
    print()
    for kind, f, ln, name, a, why, noted in rows:
        if kind in ('code', 'notcode') and not show_all:
            continue
        tag = '  (comment says so)' if noted else ''
        print("  %-8s H'%06X  %-28s %s:%d%s%s"
              % (kind, a, name, f, ln, ('  ' + why) if why else '', tag))


main()
