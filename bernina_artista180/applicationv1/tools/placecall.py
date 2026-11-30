#!/usr/bin/env python3
"""Candidate V1 addresses for a routine whose own address is not placed.

analysis/unplaced_routines.md lists forty-one routines carrying an address
V1 has no code at. The way the two that have been settled were settled is
the same both times: find a CALLER whose V1 address is known and real, read
that caller's calls out of the V1 disassembly, and see which targets no
other routine has claimed. One unclaimed target and one call to the routine
in the C makes the pairing; several of either makes a shortlist.

    python3 tools/placecall.py module_hoop_sewable
    python3 tools/placecall.py --all          every unplaced routine

The claimed-address table is built the same way tools/claimedaddr.py builds
it, so a routine whose comment names a RAM address first is skipped as a
caller rather than trusted.
"""
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(HERE)
REPO = os.path.dirname(ROOT)
IMAGE = os.path.join(ROOT, 'artista180_v1_flat.bin')
ARM = os.path.join(HERE, 'tools', 'arm.py')

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long|int|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')
ADDR = re.compile(r"H'([0-9A-F]{6})")
CALL = re.compile(r"(?:JSR @|BSR )H'([0-9A-F]{6})")


def call_targets(d):
    """Every address V1 calls, by JSR @aa:24, BSR d:8 or BSR d:16.

    A caller is only worth reading if V1 really calls it. The image's dead
    regions disassemble into plausible-looking instructions -- H'23C25C
    reads as CMP.B #H'71,R6L -- so "the bytes are not filler" is not enough.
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
    return out


def is_code(d, a, targets):
    """Whether the V1 image holds a routine at [a]. Used for a CALLER."""
    if not (0x200000 <= a < 0x23C980):
        return False
    seg = d[a:a + 8]
    if (seg[:4] in (b'\xff\xff\xff\xff', b'\x16\x58\x16\x58')
            or seg == b'\x00' * 8):
        return False
    return a in targets


def unplaced(d, a):
    """Whether [a] is a claim that wants settling -- the three classes
    tools/claimedaddr.py calls filler, rts and v2code. An address outside
    V1's code that is not V2 code either is nearly always a RAM or flash
    address the comment named first, which is not a claim at all."""
    # V1's application ends at H'23C940; everything above H'23D000 is
    # filler, so an address there is past the end of V1's code.
    if 0x23C980 <= a < 0x260000:
        return True
    if not (0x200000 <= a < 0x23C980):
        return False
    seg = d[a:a + 8]
    return (seg[:4] in (b'\xff\xff\xff\xff', b'\x16\x58\x16\x58')
            or seg == b'\x00' * 8 or seg[:2] == b'\x54\x70')


def scan():
    """name -> (claimed address or None, file, line). A second return gives
    EVERY address any comment names, which is what "unclaimed" has to be
    measured against: a routine whose comment says "H'236486 and H'236588"
    owns both, and counting only the first made the second look free."""
    out = {}
    seen = set()
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        text = open(path).read()
        lines = text.split('\n')
        comment = []
        for i, line in enumerate(lines):
            s = line.strip()
            if s.startswith('/*') or (comment and s.startswith('*')):
                comment.append(s)
                continue
            m = FUNC.match(line)
            if m:
                hits = [int(h, 16) for h in ADDR.findall(' '.join(comment))]
                code = [h for h in hits if 0x200000 <= h < 0x260000]
                out[m.group(1)] = (code[0] if code else None,
                                   os.path.basename(path), i + 1)
                seen.update(hits)
                seen.update(int(h, 16) for h in hits)
            if s and not s.startswith('*'):
                comment = []
    return out, seen


def callers_of(name):
    """C routines whose body contains a call to [name]."""
    out = []
    pat = re.compile(r'\b%s\s*\(' % re.escape(name))
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        lines = open(path).read().split('\n')
        current = None
        for line in lines:
            m = FUNC.match(line)
            if m:
                current = m.group(1)
            elif current and pat.search(line) and current != name:
                if current not in out:
                    out.append(current)
    return out


def calls_from(a, limit=0x400):
    """The JSR/BSR targets in the V1 routine starting at [a]."""
    end = a + limit
    r = subprocess.run(['python3', ARM, '%X' % a, '%X' % end, '--plain'],
                       capture_output=True, text=True, cwd=REPO)
    out = []
    for line in r.stdout.split('\n'):
        # Stop at the routine's own RTS, so a neighbour's calls do not
        # count: the first RTS that is not inside a branch is close enough.
        for t in CALL.findall(line):
            v = int(t, 16)
            if v not in out:
                out.append(v)
        if re.search(r"H'[0-9A-F]{6}  RTS", line):
            break
    return out


def report(name, table, d, claimed_set, targets):
    print('%s  (%s:%d)' % (name, table[name][1], table[name][2]))
    cs = callers_of(name)
    if not cs:
        print('    no caller in the C: nothing to go on')
        return
    for c in cs:
        a = table.get(c, (None,))[0]
        if a is None or not is_code(d, a, targets):
            print("    %-28s caller's own address is not placed" % c)
            continue
        targets = calls_from(a)
        free = [t for t in targets if t not in claimed_set]
        print("    %-28s H'%06X calls %d, unclaimed %s"
              % (c, a, len(targets),
                 ' '.join("H'%06X" % t for t in free) or '(none)'))


def main():
    d = open(IMAGE, 'rb').read()
    table, claimed = scan()
    targets = call_targets(d)
    if '--all' in sys.argv:
        names = [n for n, (a, _, _) in sorted(table.items())
                 if a is not None and unplaced(d, a)]
    else:
        names = [sys.argv[1].lstrip('_')]
    for n in names:
        report(n, table, d, claimed, targets)
        print()


main()
