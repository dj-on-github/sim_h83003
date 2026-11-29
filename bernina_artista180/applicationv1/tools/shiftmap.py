#!/usr/bin/env python3
"""Turns the address map into a model that can translate an address the map
never saw.

The map only knows the addresses that appear as operands somewhere. The C
reaches plenty more through base-plus-offset, so a bare lookup would leave
holes. But the variables did not move independently: they moved in blocks,
because the V3 build inserted a few things and pushed everything after them
along. Twenty-odd blocks of constant shift cover the whole of RAM, and inside
a block any address can be translated whether it was seen or not.

Two things are held fixed rather than modelled:

  H'FFD000 and up   on-chip RAM and the register file. This is the chip's own
                    layout and does not move between builds -- and the map
                    agrees, mapping all 73 of them to themselves.

A boundary between two blocks is where something was inserted. An address
that falls in a gap between blocks of *different* shift cannot be placed by
this model, and is listed rather than guessed at.

Usage:  python3 shiftmap.py <analysis-dir>
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import sys

FIXED_FROM = 0x00FFD000     # the chip's own memory, which does not move
MIN_VOTES = 2               # one sighting can be an alignment that slipped
MIN_DEPTH = 3               # ...unless it had this many aligned neighbours
MAX_SHIFT = 0xA000          # V1 moved RAM by tens of KiB, not hundreds of bytes

# Bases whose block runs on to the next one. See the note in main().
BUFFER_BASES = {0x11B11E, 0x11B198, 0x11B212}


def main():
    andir = sys.argv[1]
    d = json.load(open(f'{andir}/map.json'))
    votes = d['dataVotes']
    depth = d.get('dataDepth', {})
    pairs = sorted((int(k, 16), int(v, 16), votes[k], depth.get(k, 0))
                   for k, v in d['data'].items())

    kept, dropped = [], []
    for a, b, n, dep in pairs:
        if a >= FIXED_FROM:
            if a != b:
                dropped.append((a, b, n, 'the chip does not move'))
            continue
        # Most addresses are referenced from exactly one instruction, so
        # requiring two sightings throws away most of the map. What makes a
        # lone sighting trustworthy is where it sat: well inside a run of
        # aligned instructions, not at the edge where the alignment could
        # have slipped by one.
        if n < MIN_VOTES and dep < MIN_DEPTH:
            dropped.append((a, b, n, 'one sighting, at the edge of a run'))
            continue
        # The whole of this RAM is under 200K. Between V3 and V2 the largest
        # real move was under a kilobyte; between V2 and V1 it is nearer
        # forty, because V1 is a smaller program and its variables sit that
        # much lower. What is still noise is a "shift" of sixty thousand or
        # more -- two unrelated instructions that happened to line up -- and
        # left in it would drag every address near it somewhere that does
        # not exist.
        if abs(b - a) > MAX_SHIFT:
            dropped.append((a, b, n, 'further than anything really moved'))
            continue
        kept.append((a, b))

    runs = []
    for a, b in kept:
        sh = b - a
        if runs and runs[-1]['shift'] == sh:
            runs[-1]['hi'] = a
            runs[-1]['n'] += 1
        else:
            runs.append({'lo': a, 'hi': a, 'shift': sh, 'n': 1})

    # A run resting on a single address, with the same shift either side of
    # it, is a stray rather than a block of its own.
    cleaned = []
    for i, r in enumerate(runs):
        if (r['n'] == 1 and 0 < i < len(runs) - 1
                and runs[i - 1]['shift'] == runs[i + 1]['shift']):
            continue
        cleaned.append(r)
    merged = []
    for r in cleaned:
        if merged and merged[-1]['shift'] == r['shift']:
            merged[-1]['hi'] = r['hi']
            merged[-1]['n'] += r['n']
        else:
            merged.append(dict(r))

    # Three buffers that V2 makes bigger.
    #
    # H'11B11E, H'11B198 and H'11B212 in V3 are 122 bytes apart; the three
    # they correspond to in V2 are 202 apart. They are not an array -- the
    # code loads each base separately -- they are three buffers of the same
    # kind, and the V2 build gives each one 80 bytes more room.
    #
    # The front of them is laid out the same way: both builds read a count
    # word from the base and hand the base to the same routine. So an offset
    # into a V3 buffer is the same offset into the V2 one, and each block
    # can be carried forward to where the next begins rather than left as a
    # single address with a hole after it.
    for i, r in enumerate(merged[:-1]):
        if r['lo'] == r['hi'] and r['lo'] in BUFFER_BASES:
            r['hi'] = merged[i + 1]['lo'] - 1

    ambiguous = [(merged[i]['hi'], merged[i + 1]['lo'])
                 for i in range(len(merged) - 1)
                 if merged[i]['shift'] != merged[i + 1]['shift']]

    out = {
        'fixedFrom': f'{FIXED_FROM:06X}',
        'blocks': [{'lo': f'{r["lo"]:06X}', 'hi': f'{r["hi"]:06X}',
                    'shift': r['shift'], 'seen': r['n']} for r in merged],
        'ambiguous': [{'after': f'{a:06X}', 'before': f'{b:06X}'}
                      for a, b in ambiguous],
    }
    with open(f'{andir}/shifts.json', 'w') as f:
        json.dump(out, f, indent=1)

    print(f'{len(pairs)} mapped addresses, {len(kept)} kept, '
          f'{len(dropped)} dropped')
    print(f'{len(merged)} blocks of constant shift')
    for r in merged:
        print(f"  H'{r['lo']:06X}-H'{r['hi']:06X}  {r['shift']:+6d}  "
              f"({r['n']} seen)")
    print(f'\n{len(ambiguous)} gaps between blocks of differing shift; an '
          f'address inside one cannot be placed:')
    for a, b in ambiguous:
        print(f"  after H'{a:06X}, before H'{b:06X}  ({b - a - 1} bytes)")


if __name__ == '__main__':
    main()
