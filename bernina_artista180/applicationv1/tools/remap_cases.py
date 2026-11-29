#!/usr/bin/env python3
"""Moves the V3 test cases onto the V2 build.

routines.json is what proves a rebuilt routine behaves like the original: it
runs both and compares. The cases are worth far more than the effort of
rewriting them, and nothing about them is V3-specific except the addresses --
which is exactly what the map and the shift model know how to move.

Anything that cannot be moved is dropped, with a count, rather than being
carried over pointing at the wrong place.

Usage:  python3 remap_cases.py <analysis-dir> <routines.json> <out.json>
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import re
import sys
from bisect import bisect_right

V2_IMAGE = ('bernina_artista180/'
            'artista180_v1_flat.bin')
V2_SYMBOLS = 'bernina_artista180/applicationv1/app.sym'
FIXED_FROM = 0x00FFD000


class Shift:
    def __init__(self, shifts):
        self.blocks = [(int(b['lo'], 16), int(b['hi'], 16), b['shift'])
                       for b in shifts['blocks']]
        self.los = [b[0] for b in self.blocks]

    def __call__(self, a):
        if a >= FIXED_FROM or a < 0x000F0000:
            return a          # the chip, and everything outside its RAM
        if 0x00120000 <= a:
            return a          # flash and the data area, which did not move
        i = bisect_right(self.los, a) - 1
        if i < 0:
            return None
        lo, hi, sh = self.blocks[i]
        if a <= hi:
            return a + sh
        if i + 1 < len(self.blocks) and self.blocks[i + 1][2] == sh:
            return a + sh
        return None


def main():
    andir, src, out = sys.argv[1:4]
    m = json.load(open(f'{andir}/map.json'))
    code = {int(k, 16): int(v, 16) for k, v in m['code'].items()}
    # Pairs the alignment got wrong, settled by other evidence. See the note
    # in overrides.json.
    try:
        over = json.load(open(f'{andir}/overrides.json'))
        code.update({int(k, 16): int(v, 16) for k, v in over['code'].items()})
    except FileNotFoundError:
        pass
    shift = Shift(json.load(open(f'{andir}/shifts.json')))
    # The shift model is a fallback, not the first answer. align.py observed
    # 1,007 data addresses directly and the model keeps only 347 of them --
    # the rest fall in the gaps between blocks of different shift, which the
    # model will not guess at and does not have to, because for those the
    # alignment already said where they went.
    data = {int(k, 16): int(v, 16) for k, v in m['data'].items()}
    try:
        data.update({int(k, 16): int(v, 16) for k, v in over['data'].items()})
    except (NameError, KeyError, TypeError):
        pass

    def place(a):
        d = data.get(a)
        return d if d is not None else shift(a)

    spec = json.load(open(src))

    ADDR_LEN = re.compile(r'^([0-9A-Fa-f]{1,6}):([0-9A-Fa-f]+)$')

    def move_keys(d):
        """A dict keyed by an address, or by ADDRESS:LENGTH."""
        out, lost = {}, 0
        for k, v in d.items():
            mo = ADDR_LEN.match(k)
            if mo:
                a = place(int(mo.group(1), 16))
                if a is None:
                    lost += 1
                    continue
                out[f'{a:06X}:{mo.group(2)}'] = v
            else:
                a = place(int(k, 16))
                if a is None:
                    lost += 1
                    continue
                out[f'{a:06X}'] = v
        return out, lost

    kept, dropped, lost_seeds = [], 0, 0
    for c in spec['cases']:
        addr = c.get('original', {}).get('addr')
        if addr is None or int(addr, 16) not in code:
            dropped += 1
            continue
        n = dict(c)
        n['original'] = dict(c['original'])
        n['original']['addr'] = f'{code[int(addr, 16)]:06X}'
        for field in ('seed', 'fill'):
            if isinstance(c.get(field), dict):
                moved, lost = move_keys(c[field])
                n[field] = moved
                lost_seeds += lost
        # fillBase names one of the shared fills ("f000"), not an address.
        # It happens to parse as hex, which is exactly why it is worth saying
        # so here.
        kept.append(n)

    fills, lost_fill = {}, 0
    for tag, body in spec.get('fills', {}).items():
        moved, lost = move_keys(body)
        fills[tag] = moved
        lost_fill += lost

    json.dump({
        'originalImage': V2_IMAGE,
        'rebuiltImage': spec['rebuiltImage'],
        'symbols': V2_SYMBOLS,
        'cases': kept,
        'fills': fills,
    }, open(out, 'w'))

    print(f'cases: {len(kept)} moved, {dropped} dropped '
          f'(their routine has no counterpart in the V2 build)')
    print(f'seed/fill addresses dropped: {lost_seeds} in cases, '
          f'{lost_fill} in the shared fills')


if __name__ == '__main__':
    main()
