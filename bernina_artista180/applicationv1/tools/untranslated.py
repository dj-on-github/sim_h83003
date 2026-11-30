#!/usr/bin/env python3
"""Routines whose RAM addresses are still exactly applicationv2's.

The two builds' RAM differs by 16,000 to 39,000 bytes across a hundred-odd
blocks, so a routine that reads and writes the same application RAM in both
trees is one the translation never touched. The on-chip registers --
H'FFFFxx and H'FFFExx -- are the same in both and are left out of the
comparison; what counts is the H'0Exxxx to H'11xxxx range, where the two
images agree on almost nothing.

    python3 tools/untranslated.py [--min N]

  --min N   only routines with at least N such addresses (default 1).
            A routine with a SINGLE shared address counts: six of the
            eleven below have exactly one, so a default of 2 hides them.

A routine listed here either has not been looked at, or is one of the few
whose RAM genuinely did not move. H'0E0000 and the bytes just above it are
the block on the external bus, which is the same hardware in both machines,
so bus_byte_10 and bus_byte_11 reading H'0E0010 and H'0E0011 in both trees
is right rather than untranslated. The way to tell is the same as always:
read the original at the address its comment claims.

False reports: a routine whose body is only hardware registers and
constants has no addresses in the range and is not listed at all, so the
absence of a name here says nothing.
"""
import os
import re
import sys
import glob
import collections

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
V2 = os.path.join(os.path.dirname(HERE), 'applicationv2')

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long|int'
                  r'|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')
REG = re.compile(r'0[xX]((?:00)?(?:0[Ee]|1[01])[0-9A-Fa-f]{4})(?:UL)?\b')


def bodies(root):
    """name -> the set of application-RAM addresses the body names."""
    out = {}
    for path in sorted(glob.glob(os.path.join(root, 'app_*.c'))):
        text = open(path).read()
        lines = text.split('\n')
        name = None
        depth = 0
        acc = []
        for line in lines:
            if name is None:
                m = FUNC.match(line)
                # Ends with '}' too: a one-line definition is still a
                # definition. See tools/unentered.py for what leaving it
                # out costs.
                if m and line.rstrip().endswith(('{', ')', '}')):
                    name = m.group(1)
                    acc = [line]
                    depth = line.count('{') - line.count('}')
                continue
            acc.append(line)
            depth += line.count('{') - line.count('}')
            if depth <= 0 and '{' in ''.join(acc):
                body = '\n'.join(acc)
                body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
                out.setdefault(name, set()).update(
                    int(h, 16) for h in REG.findall(body))
                name = None
    return out


def main():
    least = 1
    if '--min' in sys.argv:
        least = int(sys.argv[sys.argv.index('--min') + 1])
    mine = bodies(HERE)
    theirs = bodies(V2)
    rows = []
    for name, a in sorted(mine.items()):
        b = theirs.get(name)
        if not b or not a:
            continue
        if a == b and len(a) >= least:
            rows.append((len(a), name, sorted(a)[:4]))
    rows.sort(reverse=True)
    print('%d routines name the same application RAM as applicationv2'
          % len(rows))
    for n, name, sample in rows:
        print('  %3d  %-32s %s' % (n, name,
                                   ' '.join("H'%06X" % x for x in sample)))


main()
