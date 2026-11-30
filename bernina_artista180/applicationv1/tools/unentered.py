#!/usr/bin/env python3
"""Of the routines no case enters, which ones do not say why.

tool/coverage.dart --out writes the list of routines no case runs a single
instruction of. Most of them are meant to be there: the address was never
found in V1, or it is not an entry, or the only caller is itself
unreachable, and the routine's own comment says so. This prints the REST --
the ones that are silent about it, which is the only part of that list worth
reading.

    python3 tools/unentered.py <never-entered-list> [--all]

  --all   list the ones that do explain themselves as well

The list file is coverage.dart's --out: one symbol a line, leading
underscore optional.

The comment scan is claimedaddr.py's, and for its reason: the blocks since
the last line of CODE are all kept, because the note that explains a
routine is nearly always a paragraph of its own with a blank line under it,
and a scanner that starts afresh at every blank line loses exactly the
sentence it is looking for. Forty-six routines read as silent that way.

False reports: a routine whose note uses wording not in PHRASES below reads
as silent. Add the wording rather than the routine.
"""
import os
import re
import sys
import glob

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long'
                  r'|int|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')

PHRASES = (
    'NOT PLACED', 'UNREACHABLE', 'NOT AN ENTRY', 'NO V1 ADDRESS',
    'not an entry', 'V1 HAS NO', 'Reached from nowhere',
    'reached from nowhere', 'never reached', 'no call in front of it',
    'kept only as transcription', 'libgcc', 'gcc emits',
    'inlined', 'out-of-line', 'timer-driven',
    'NOT ENTERED BY ANY CASE',
)
# 'only the' was in this list and had to come out: it matches ordinary
# prose -- "only the receive interrupt puts it back" -- so it counted
# routines as explained that had said nothing of the kind.


def notes():
    """symbol -> the comment text above it, blank lines and all."""
    out = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        blocks = []
        in_block = False
        for line in open(path).read().split('\n'):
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
            # A one-line definition -- `u8 queue_get_bit3(u16 r) { ... }`
            # and every interrupt handler -- ends with '}', and leaving
            # that out skipped 30-odd real routines while a declaration,
            # which ends with ';', stays excluded either way.
            if m and line.rstrip().endswith(('{', ')', '}')):
                out[m.group(1)] = ' '.join(' '.join(b) for b in blocks)
                blocks = []
    return out


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    want = [l.split()[0].lstrip('_')
            for l in open(sys.argv[1]) if l.strip()]
    text = notes()
    here = [n for n in want if n in text]
    said = [n for n in here if any(p in text[n] for p in PHRASES)]
    silent = [n for n in here if n not in said]
    print('%d of the %d never-entered routines are in the C; '
          '%d say why, %d do not'
          % (len(here), len(want), len(said), len(silent)))
    for n in sorted(silent):
        print('   ', n)
    if '--all' in sys.argv:
        print('\n-- and the ones that say why --')
        for n in sorted(said):
            print('   ', n)


main()
