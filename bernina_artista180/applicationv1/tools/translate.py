#!/usr/bin/env python3
"""Rewrites the V3 C for the V2 build's memory layout.

Most of the firmware is the same code in both builds. What differs is where
its variables live, and shifts.json says how RAM moved block by block. So the
mechanical part of the port is exactly this: walk the C, and move every
address that names a variable.

What is *not* touched:

  the chip's own memory   H'FFD000 and up -- registers and on-chip RAM, which
                          do not move between builds
  code addresses          H'200000-H'250FFF appear only in comments, where
                          they cite the routine in the original image; those
                          are rewritten from the code map so the comments
                          cite the V2 image they now describe
  everything else         constants, masks, sizes, key codes

An address the model cannot place -- one sitting in a gap between two blocks
that moved by different amounts -- is left alone and reported. Guessing at one
would put a variable somewhere plausible and wrong, which is the one outcome
worth avoiding: the code would build and run and quietly corrupt something.

Usage:  python3 translate.py <analysis-dir> <src-dir> <out-dir> [--dry-run]
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import os
import re
import sys
from bisect import bisect_right

HEX_C = re.compile(r'\b0x0*([0-9A-Fa-f]{1,8})UL\b')
HEX_COMMENT = re.compile(r"H'([0-9A-F]{6})")

CODE_LO, CODE_HI = 0x200000, 0x251000


class Model:
    def __init__(self, shifts, code_map):
        self.fixed_from = int(shifts['fixedFrom'], 16)
        self.blocks = [(int(b['lo'], 16), int(b['hi'], 16), b['shift'])
                       for b in shifts['blocks']]
        self.los = [b[0] for b in self.blocks]
        self.gaps = [(int(g['after'], 16), int(g['before'], 16))
                     for g in shifts['ambiguous']]
        self.code = code_map
        self.seen = {}
        self.unplaceable = set()

    def data(self, addr):
        """The V2 address of a V3 variable, or None when it cannot be told."""
        if addr >= self.fixed_from:
            return addr
        # An address the alignment saw directly needs no model. That matters
        # more here than it did for V3 to V2: this RAM moved by tens of
        # kilobytes and in a hundred blocks, so the gaps between blocks are
        # many and the direct sightings are the only thing that can speak for
        # an address inside one.
        if addr in self.seen:
            return self.seen[addr]
        i = bisect_right(self.los, addr) - 1
        if i < 0:
            return None
        lo, hi, shift = self.blocks[i]
        if addr <= hi:
            return addr + shift
        # Past the end of a block: only safe when the next block moved by the
        # same amount, in which case there was no boundary here at all.
        if i + 1 < len(self.blocks) and self.blocks[i + 1][2] == shift:
            return addr + shift
        self.unplaceable.add(addr)
        return None


def looks_like_data(v):
    return 0x000F0000 <= v < 0x00120000 or 0x00FFD000 <= v < 0x01000000


def main():
    andir, src, out = sys.argv[1], sys.argv[2], sys.argv[3]
    dry = '--dry-run' in sys.argv

    shifts = json.load(open(f'{andir}/shifts.json'))
    code_map = {int(k, 16): int(v, 16)
                for k, v in json.load(open(f'{andir}/map.json'))['code'].items()}
    m = Model(shifts, code_map)
    m.seen = {int(k, 16): int(v, 16)
              for k, v in json.load(
                  open(f'{andir}/map.json'))['data'].items()}

    os.makedirs(out, exist_ok=True)
    moved = kept = failed = comments = 0
    per_file = {}

    for name in sorted(os.listdir(src)):
        if not name.endswith(('.c', '.h', '.S', '.ld')):
            continue
        text = open(f'{src}/{name}').read()
        f_moved = f_failed = 0

        def sub_data(mo):
            nonlocal moved, kept, failed, f_moved, f_failed
            v = int(mo.group(1), 16)
            if not looks_like_data(v):
                kept += 1
                return mo.group(0)
            nv = m.data(v)
            if nv is None:
                failed += 1
                f_failed += 1
                return mo.group(0)
            if nv == v:
                kept += 1
                return mo.group(0)
            moved += 1
            f_moved += 1
            return f'0x{nv:08X}UL'

        new = HEX_C.sub(sub_data, text)

        def sub_comment(mo):
            nonlocal comments
            v = int(mo.group(1), 16)
            if CODE_LO <= v < CODE_HI and v in m.code:
                comments += 1
                return f"H'{m.code[v]:06X}"
            if looks_like_data(v):
                nv = m.data(v)
                if nv is not None and nv != v:
                    comments += 1
                    return f"H'{nv:06X}"
            return mo.group(0)

        new = HEX_COMMENT.sub(sub_comment, new)
        per_file[name] = (f_moved, f_failed)
        if not dry:
            with open(f'{out}/{name}', 'w') as f:
                f.write(new)

    print(f'data addresses moved:       {moved}')
    print(f'left where they were:       {kept}')
    print(f'could not be placed:        {failed} '
          f'({len(m.unplaceable)} distinct)')
    print(f'addresses rewritten in comments: {comments}')
    print()
    print(f'{"file":<20} {"moved":>7} {"unplaced":>9}')
    for name, (mv, fl) in per_file.items():
        if mv or fl:
            print(f'{name:<20} {mv:7d} {fl:9d}')
    if m.unplaceable:
        with open(f'{andir}/unplaceable.txt', 'w') as f:
            f.write('Addresses in the V3 C that the shift model cannot place '
                    'in the V2 build.\n')
            f.write('Each sits in a gap between two blocks of RAM that moved '
                    'by different amounts,\nso where it went has to be worked '
                    'out from the V2 disassembly by hand.\n\n')
            for a in sorted(m.unplaceable):
                f.write(f"  H'{a:06X}\n")


if __name__ == '__main__':
    main()
