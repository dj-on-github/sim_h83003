#!/usr/bin/env python3
"""Routines whose claimed address is the one applicationv2's comment claims.

This tree was made by copying ../applicationv2 and translating the
addresses. A doc comment that still names the SAME address as V2's comment
for the same routine is one the translation never touched -- and since the
two images put almost nothing in the same place, such an address is V2's
and is wrong here.

tools/claimedaddr.py catches the ones that land outside V1's code or on
filler. This catches the ones that land on real V1 code and so look fine:
picker_pos_low's H'22B38C is V2's word-store into H'110C8A, and the six
queue getters' H'229010, H'22904C, H'228EC8, H'229214, H'2290AE and
H'229114 are all inside V1's serial transmit handler. Every one of them
had a case that did not return, which is how they were noticed one at a
time.

    python3 tools/v2addr.py

A routine whose comment says NOT PLACED, UNREACHABLE or NO V1 ADDRESS is
marked "(comment says so)" and is not work.

False reports: a routine the two builds genuinely share an address for.
There are a few -- the boot ROM's own entry points are at the same place in
both -- so read the address before changing anything.

A rule that used to be here and is not any more: a comment naming a SECOND
code address was taken as evidence that somebody had looked at it, and the
routine was skipped before the four phrases were even tested. It hid three
-- build_tables, bus_byte_10 and module_number_centred -- and
module_number_centred was the plainest case the tool could have: its
comment names H'230BEC, which is its own sister routine's address, so the
cross-reference that was meant to prove attention is what bought the
exemption. Whether a comment has been read is what the phrases record, and
nothing else is allowed to stand in for them.
"""
import os
import re
import glob

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
V2 = os.path.join(os.path.dirname(HERE), 'applicationv2')

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long|int'
                  r'|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')
ADDR = re.compile(r"H'([0-9A-F]{6})")


def claims(root):
    """name -> (address, the comment text, file, line)."""
    out = {}
    for path in sorted(glob.glob(os.path.join(root, 'app_*.c'))):
        lines = open(path).read().split('\n')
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
                last = ' '.join(blocks[-1])
                every = ' '.join(' '.join(b) for b in blocks)
                def codes(t):
                    return [h for h in (int(x, 16) for x in ADDR.findall(t))
                            if 0x200000 <= h < 0x260000]
                text = last if codes(last) else every
                c = codes(text)
                if c and m.group(1) not in out:
                    out[m.group(1)] = (c[0], every, os.path.basename(path),
                                       i + 1)
            if s and not s.startswith('*'):
                blocks = []
    return out


def main():
    mine = claims(HERE)
    theirs = claims(V2)
    rows = []
    for name, (a, text, f, ln) in sorted(mine.items()):
        if name not in theirs:
            continue
        if theirs[name][0] != a:
            continue
        said = ('NOT PLACED' in text or 'UNREACHABLE' in text
                or 'NO V1 ADDRESS' in text or 'ADDRESS IS RIGHT' in text
                or 'NOT AN ENTRY' in text)
        rows.append((said, a, name, f, ln))
    work = [r for r in rows if not r[0]]
    print('%d routines claim the address applicationv2 claims; %d of them say '
          'nothing about it' % (len(rows), len(work)))
    for said, a, name, f, ln in sorted(work, key=lambda r: r[2]):
        print("  H'%06X  %-30s %s:%d" % (a, name, f, ln))


main()
