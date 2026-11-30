#!/usr/bin/env python3
"""Cases that are the same run under two names.

A case's name says what it is for. When two cases of a routine have the
same composed fill, the same seed, the same arguments and the same boot,
they are the same run -- so one of the two names is a claim nothing backs.
That is nearly always a distinction somebody meant to draw and did not:
module_sizes_screen's "the first width down at its floor" and "one above
its floor" had identical fills and neither set the two scale bytes, so both
were measuring whatever the base left, and the arm one of them was named
for had never run.

    python3 tools/dupcase.py [--max N]

Each group printed is one run and the names it answers to. A group whose
names are deliberately the same question asked twice -- a few families
repeat a case under a second name on purpose -- is a false report, and the
only way to tell is to read the names.

What it does NOT see: two cases that differ in a fill the routine never
reads, which are also the same run in everything but spelling. Only
coverage can tell you that.
"""
import collections
import json
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def compose(case, fills):
    over = case.get('fill') or {}
    base = case.get('fillBase')
    if base is None:
        return dict(over)
    out = {}
    for k, v in fills[base].items():
        out[k] = over[k] if k in over else v
    for k, v in over.items():
        out.setdefault(k, v)
    return out


def main():
    top = 40
    if '--max' in sys.argv:
        top = int(sys.argv[sys.argv.index('--max') + 1])
    spec = json.load(open(os.path.join(HERE, 'routines.json')))
    fills = spec.get('fills', {})
    groups = collections.defaultdict(list)
    for c in spec['cases']:
        key = json.dumps({
            'o': c.get('original'),
            'r': c.get('rebuilt'),
            'seed': c.get('seed'),
            'boot': c.get('boot'),
            'exclude': c.get('exclude'),
            'fill': sorted(compose(c, fills).items()),
            # The peripheral inputs decide the run as much as the fill does,
            # and leaving them out reported the three isr_sci0_eri cases that
            # differ ONLY in the byte that arrived as the same run.
            'analog': c.get('analog'),
            'reading': c.get('reading'),
            'serial': c.get('serial'),
            'ssr': c.get('ssr'),
        }, sort_keys=True)
        groups[key].append(c['name'])
    dups = [n for n in groups.values() if len(n) > 1]
    dups.sort(key=len, reverse=True)
    print('%d cases, %d of them in %d groups that are the same run'
          % (len(spec['cases']), sum(len(d) for d in dups), len(dups)))
    for names in dups[:top]:
        print()
        for n in names:
            print('   ', n)


main()
