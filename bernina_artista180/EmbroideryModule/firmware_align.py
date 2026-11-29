#!/usr/bin/env python3
"""firmware_align -- which address in one module firmware is which in another.

    firmware_align.py OLD.bin OLD_CODE_END NEW.bin NEW_CODE_END [--lookup HEX...]

Two builds of the embroidery module's application are mostly the same source
compiled with its variables in different places. This lines the two programs
up instruction by instruction and reads the moves off the operands: where the
same instruction names H'0208A1 in one build and H'0203E9 in the other, those
are the same variable.

Both files are full 16 Mbyte memory dumps (what host/artista180download -e
writes). The application's code is taken to start at H'200000 and to end at
the address given for each, e.g.

    firmware_align.py ../../host/embroidery_rom_SRMV01.48.bin 226000 \\
        MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin \\
        231000

How it works

 1. Each code range is disassembled with tool/disasm.dart (run from the
    repository root, which is found from this file's own location).
 2. Every operand that is an address -- anything of five or more hex digits,
    or with a :16 or :24 size -- is replaced by a placeholder, so that two
    instructions compare equal when they differ only in where they point.
    Operands in the :8 page are the on-chip registers and are left alone:
    they do not move.
 3. Runs of seven instructions that occur exactly once in each program are
    the anchors. Each is extended forwards and backwards for as long as the
    two programs go on agreeing.
 4. For each pair of aligned instructions the addresses in the placeholders'
    positions are paired, and each pairing is a vote. Branch and call targets
    are counted separately from data addresses.

What comes out

 * how much of each program was aligned;
 * the data addresses in RAM and the on-chip RAM, grouped into runs that all
   moved by the same amount, with the number of addresses and votes behind
   each run;
 * with --lookup, the counterpart of each address asked for (give addresses
   as they are in NEW), with its votes.

An address with one vote is a guess. An address whose votes disagree is
printed with both counts. Constants that happen to look like addresses (a
size limit of H'11940, say) are paired like anything else: read the listing
before believing a lone pairing that fits no run.
"""

import collections
import os
import re
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                     "..", ".."))
CODE_START = 0x200000
GRAM = 7

LINE = re.compile(r"^\s+H'([0-9A-F]{6})\s+(\S+)\s*(.*)$")
VALUE = re.compile(r"H'([0-9A-F]+)(:\d+)?")
BRANCH = re.compile(r"^(B[A-Z]{1,2}|BSR|JSR|JMP)$")


def disassemble(image, end):
    """[(address, normalised text, (addresses...), mnemonic)] for the code."""
    out = subprocess.run(
        ["dart", "run", "tool/disasm.dart", os.path.abspath(image),
         "--start", "%X" % CODE_START, "--end", "%X" % (end - 1), "--no-bytes"],
        cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
        universal_newlines=True, check=True).stdout
    program = []
    for line in out.splitlines():
        m = LINE.match(line)
        if not m:
            continue
        address, mnemonic, operands = int(m.group(1), 16), m.group(2), m.group(3)
        found = []

        def mask(v):
            size = v.group(2) or ""
            if size == ":8":
                return v.group(0)
            if len(v.group(1)) >= 5 or size in (":16", ":24"):
                found.append(int(v.group(1), 16))
                return "A" + size
            return v.group(0)

        text = mnemonic + " " + VALUE.sub(mask, operands.strip())
        program.append((address, text, tuple(found), mnemonic))
    return program


def align(old, new):
    """{index in old: index in new} for every instruction paired."""
    def grams(program):
        table = collections.defaultdict(list)
        for i in range(len(program) - GRAM + 1):
            table[tuple(p[1] for p in program[i:i + GRAM])].append(i)
        return table

    in_old, in_new = grams(old), grams(new)
    anchors = sorted((at[0], in_new[g][0]) for g, at in in_old.items()
                     if len(at) == 1 and len(in_new.get(g, ())) == 1)
    paired, taken = {}, set()
    for i, j in anchors:
        if i in paired:
            continue
        while (i > 0 and j > 0 and old[i - 1][1] == new[j - 1][1]
               and i - 1 not in paired and j - 1 not in taken):
            i, j = i - 1, j - 1
        while (i < len(old) and j < len(new) and old[i][1] == new[j][1]
               and i not in paired and j not in taken):
            paired[i] = j
            taken.add(j)
            i, j = i + 1, j + 1
    return paired


def votes(old, new, paired):
    """({new data address: Counter(old)}, {new code address: Counter(old)})"""
    data = collections.defaultdict(collections.Counter)
    code = collections.defaultdict(collections.Counter)
    for i, j in paired.items():
        if len(old[i][2]) != len(new[j][2]):
            continue
        kind = code if BRANCH.match(old[i][3]) else data
        for a, b in zip(old[i][2], new[j][2]):
            kind[b][a] += 1
    return data, code


def is_ram(address):
    """External RAM, or the H8/3003's on-chip RAM and what sits beside it."""
    return 0x010000 <= address < 0x100000 or 0xFFFD00 <= address < 0xFFFF10


def main(argv):
    lookups = []
    if "--lookup" in argv:
        at = argv.index("--lookup")
        lookups = [int(x, 16) for x in argv[at + 1:]]
        argv = argv[:at]
    if len(argv) != 4:
        sys.stderr.write(__doc__)
        return 2
    old_image, old_end, new_image, new_end = argv
    old = disassemble(old_image, int(old_end, 16))
    new = disassemble(new_image, int(new_end, 16))
    paired = align(old, new)
    print("instructions: OLD %d, NEW %d" % (len(old), len(new)))
    print("aligned: %d (%.0f%% of OLD, %.0f%% of NEW)" % (
        len(paired), 100.0 * len(paired) / len(old),
        100.0 * len(paired) / len(new)))
    data, code = votes(old, new, paired)

    settled = []
    for b, counter in data.items():
        if not is_ram(b):
            continue
        (a, n), total = counter.most_common(1)[0], sum(counter.values())
        if n >= 2 and n >= 0.8 * total and is_ram(a):
            settled.append((b, a, n))
    settled.sort()
    runs = []
    for b, a, n in settled:
        delta = a - b
        if runs and runs[-1][2] == delta and b - runs[-1][1] <= 0x400:
            runs[-1][1] = b
            runs[-1][3] += 1
            runs[-1][4] += n
        else:
            runs.append([b, b, delta, 1, n])
    print("\nRAM addresses with two or more agreeing votes: %d" % len(settled))
    print("NEW range             OLD range             moved    addresses votes")
    for first, last, delta, count, n in runs:
        print("H'%06X-H'%06X  H'%06X-H'%06X  %+7X  %6d %6d" % (
            first, last, first + delta, last + delta, delta, count, n))

    if lookups:
        print("\nNEW       OLD       votes")
        for b in lookups:
            counter = data.get(b) or code.get(b)
            if not counter:
                print("H'%06X  no aligned instruction names it" % b)
                continue
            (a, n), total = counter.most_common(1)[0], sum(counter.values())
            print("H'%06X  H'%06X  %d of %d" % (b, a, n, total))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
