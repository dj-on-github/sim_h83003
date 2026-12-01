#!/usr/bin/env python3
"""Builds $APPDIR/routines.json (default applicationv3) from its two parts.

    python3 tool/gen_cases.py          # the generated cases -> /tmp/newcases.json (8 min)
    python3 tool/build_routines.py     # hand_cases.json + those -> routines.json

routines.json is not committed: at 40 MB (60 MB in one past version) it is
past what GitHub takes comfortably, and 1,979 of its 6,813 cases are made
by gen_cases.py anyway. The 4,834 hand-written cases -- the ones that exist
nowhere else -- are committed in hand_cases.json, factored and compact
(4.2 MB), and this puts the two together in the order the file always had:
hand-written first, generated after, in gen_cases.py's order. The result is
case for case what the last committed routines.json held (checked when the
split was made). tool/merge_cases.py, which folded fresh generated cases into
an existing routines.json, is superseded by this; edits to hand-written
cases go in hand_cases.json now.
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import spec_fills

# Which application tree, since there is now more than one. Same variable
# gen_cases.py takes, and both steps must be run with the same value.
APPDIR = os.environ.get('APPDIR', 'bernina_artista180/applicationv3')
HAND = APPDIR + '/hand_cases.json'
OUT = APPDIR + '/routines.json'
NEW = '/tmp/newcases.json'
if not os.path.exists(NEW):
    sys.exit("%s missing: run python3 tool/gen_cases.py first" % NEW)
d = spec_fills.load(HAND)
newc = json.load(open(NEW))
names = {c['name'] for c in newc}
clash = [c['name'] for c in d['cases'] if c['name'] in names]
if clash:
    sys.exit("%d hand-written case name(s) are also generated: %s" % (len(clash), clash[:5]))
d['cases'] = d['cases'] + newc

spec_fills.factor(d)
json.dump(d, open(OUT, 'w'), separators=(',', ':'))
print("%s: %d hand-written + %d generated = %d cases, %.1f MB"
      % (OUT, len(d['cases']) - len(newc), len(newc), len(d['cases']), os.path.getsize(OUT) / 1048576))
