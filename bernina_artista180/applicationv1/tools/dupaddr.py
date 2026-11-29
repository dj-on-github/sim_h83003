#!/usr/bin/env python3
"""Two different routines' cases calling one address in the original.

A case says which address to call in the original image and which symbol to
call in the rebuild. When two *different* symbols' cases name one original
address, at most one of them can be right, and the cases of the other are
testing a routine they are not named after. That is what happened to
module_sew_step: its 22 cases called H'231560, which is module_colour_check
and has ten cases of its own there, while H'231636 -- the real sew_step --
carried module_run_fetch's 29.

The cause is how most of this tree was placed: pairing a caller's calls by
position. Where V1 swaps two calls or drops one, everything after it comes
out one slot off, and the slip is handed down the whole cluster. Reading the
aligned% would have caught it too -- 7% and 0% on routines of 627 and 461
instructions -- but a collision is a flat contradiction and needs no
judgement about what percentage is low.

What is NOT a finding here, and why the filter is on symbols rather than
names:

  * one routine with parameterised case names (`hall_step_settle count=0`
    and `count=0B`) shares an address and a symbol, correctly;
  * a dispatcher and its bodies share an entry: screen_dispatch and all
    seventy screen_body_XX cases call H'21DD14, because that is how the
    screen bodies are reached. Those have different symbols and are still
    right, so the tool prints them and says how many share it -- a cluster
    that large is a family, not a mistake.

Usage:  python3 dupaddr.py [--max N]     N = widest cluster to show (default 3)
"""
import collections
import json
import os
import sys

SPEC = os.path.join(os.path.dirname(__file__), '..', 'routines.json')


def main():
    widest = 3
    args = sys.argv[1:]
    for i, a in enumerate(args):
        if a == '--max':
            widest = int(args[i + 1])

    spec = json.load(open(SPEC))
    names = collections.defaultdict(collections.Counter)
    syms = collections.defaultdict(set)
    for c in spec['cases']:
        addr = c['original']['addr']
        names[addr][c['name'].split(' (')[0].split(' ')[0]] += 1
        syms[addr].add(c['rebuilt']['symbol'])

    rows = [(a, n) for a, n in names.items()
            if len(syms[a]) > 1 and len(syms[a]) <= widest]
    rows.sort(key=lambda x: -sum(x[1].values()))
    print(f'{len(rows)} addresses carry the cases of two or more different '
          f'symbols:\n')
    for addr, n in rows:
        total = sum(n.values())
        print(f"  H'{addr}  {total:3} cases  "
              + '  '.join(f'{k} {v}' for k, v in n.most_common()))
    print('\nAt most one symbol per address is right. Settle it by content --'
          '\nwhat the original at that address actually does -- never by '
          'position.')


main()
