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

A comment that says NOT PLACED, UNREACHABLE, NO V1 ADDRESS or ADDRESS IS
RIGHT is tagged
"(comment says so)": the address in it is wrong and the routine says why, so
it is not work.

    filler     H'1658 repeated, or H'FFFF, or a run of NOPs -- not code
    rts        a single RTS: a stub, which may be right (see H'23155E)
    v2code     H'23C980 or above, past the end of V1's code at H'23C940:
               the address is V2's own, untranslated
    unreached  real-looking code, but nothing in V1 calls it and no jump
               table holds it, so it is probably the middle of a routine --
               OR a static helper V1 writes out inline at each call site,
               or an arm reached by a branch from a dispatch. Both of those
               look identical to a tool that follows only JSR, BSR and
               table entries, so this class is the one that needs reading
               rather than believing.

               Naming the kinds up here was a mistake: the list said the
               five module_* routines under embroidery_service were of that
               kind and that was its own answer, so nobody read the
               listings -- and module_size_step, in the same class and not
               on the list, turned out to have TWO wrong addresses and a
               missing module_hoop_fits with them. Each routine now carries
               its own ADDRESS IS RIGHT note with the enclosing V1 entry
               and the byte offset into it, so the report reads without
               this header and a new entry is visibly new.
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


def reachable(d):
    """Every address V1 calls or holds as a four-byte pointer.

    A routine's address has to be reached somehow: a JSR/BSR, or an entry in
    one of the jump tables the screen bodies and the message arms are
    dispatched through. An address in the middle of a routine is reached by
    neither -- which is how H'21D0FC, claimed by screen_stack_push, shows up
    as the tail of the picker code instead.
    """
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
    for a in range(0x200000, 0x23C980, 2):
        v = int.from_bytes(d[a:a + 4], 'big')
        if 0x200000 <= v < 0x23C980:
            out.add(v)
    return out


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
    if a not in REACHABLE:
        why = ''
        if d[a - 2] == 0x6D and 0xF0 <= d[a - 1] <= 0xF7:
            why = 'a push ends here, so the entry is earlier'
        return 'unreached', why
    return 'code', ''


REACHABLE = set()


def main():
    global REACHABLE
    show_all = '--all' in sys.argv
    d = open(IMAGE, 'rb').read()
    REACHABLE = reachable(d)
    rows = []
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        lines = open(path).read().split('\n')
        # The comment blocks since the last line of code, newest last. The
        # address is looked for in the LAST block first and in all of them
        # only if that one has none: a section header several paragraphs up
        # -- "Seven routines from the top of H'21DD14" -- was being read as
        # a claim about each of the routines under it, which is how
        # module_is_idle's own H'242C44 went unnoticed for a week.
        blocks = []
        in_block = False
        for i, line in enumerate(lines):
            s = line.strip()
            if not in_block and s.startswith('/*'):
                blocks.append([s])
                in_block = not s.endswith('*/')
                continue
            if in_block:
                blocks[-1].append(s)
                if s.endswith('*/'):
                    in_block = False
                continue
            m = FUNC.match(line)
            if m and blocks:
                def codes(text):
                    return [h for h in (int(x, 16) for x in ADDR.findall(text))
                            if 0x200000 <= h < 0x260000]
                last = ' '.join(blocks[-1])
                every = ' '.join(' '.join(b) for b in blocks)
                text = last if codes(last) else every
                hits = [int(h, 16) for h in ADDR.findall(text)]
                # The first address in the code range, not the first address
                # of any kind: a comment that opens with a RAM address --
                # "H'119E9B is a depth followed by that many screen numbers"
                # -- was being read as a claim about where the routine is.
                code = [h for h in hits if 0x200000 <= h < 0x260000]
                if code:
                    a = code[0]
                    kind, why = classify(d, a)
                    # The "comment says so" test reads EVERY block since the
                    # last line of code, not just the one the address came
                    # out of: the UNREACHABLE note is nearly always a
                    # paragraph of its own above the address line.
                    rows.append((kind, os.path.basename(path), i + 1,
                                 m.group(1), a, why,
                                 'NOT PLACED' in every or
                                 'UNREACHABLE' in every or
                                 'NOT AN ENTRY' in every or
                                 'NO V1 ADDRESS' in every or
                                 'ADDRESS IS RIGHT' in every))
            if s and not s.startswith('*'):
                blocks = []
    order = {'filler': 0, 'rts': 1, 'v2code': 2, 'unreached': 3,
             'notcode': 4, 'code': 5}
    rows.sort(key=lambda r: (order[r[0]], r[1], r[2]))
    counts = {}
    for r in rows:
        counts[r[0]] = counts.get(r[0], 0) + 1
    print('%d routines carry an address in their comment' % len(rows))
    for k in ('filler', 'rts', 'v2code', 'unreached', 'notcode', 'code'):
        print('  %-8s %4d' % (k, counts.get(k, 0)))
    print()
    for kind, f, ln, name, a, why, noted in rows:
        if kind in ('code', 'notcode') and not show_all:
            continue
        tag = '  (comment says so)' if noted else ''
        print("  %-8s H'%06X  %-28s %s:%d%s%s"
              % (kind, a, name, f, ln, ('  ' + why) if why else '', tag))


main()
