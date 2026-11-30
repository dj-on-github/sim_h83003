#!/usr/bin/env python3
"""Tally a compare_routines run, and write the work list.

A failing case fails in one of three ways, and they are not the same kind of
news:

  mismatch   the two images both returned and disagree. The ordinary case,
             and the only one earlier versions of this tally counted.

  rebuild    "the rebuild did not return" -- the C hangs. A real fault, and a
             bad one: the routine has no verdict at all, only a step budget
             burnt. These MUST be on the work list.

  original   "the original did not return" -- the ORIGINAL image's routine
             does not come back inside the case's own step budget, so the
             case cannot pass whatever the C does. The spec is at fault, not
             the C, and these do not belong on the work list.

The two "did not return" messages differ by one word, and for a long while
this tally matched the shared part of them and filed both under the step cap.
That hid 70 hanging-C cases, module_sew_step's 22 among them, behind a label
that said there was nothing to fix. Match the whole message, never the tail.

The step cap is nearly irrelevant to this split: at --cap-steps 10000000 the
originals that did not return numbered 169, and with no cap at all, 166. The
per-case budgets in the spec, up to 400,000,000, are what those cases run
out of, not the cap.
"""
import collections
import re
import sys

out_path, spec_cases, list_path = sys.argv[1], int(sys.argv[2]), sys.argv[3]

cases = []
cur = None
for line in open(out_path):
    if line.startswith(('  pass  ', '  FAIL  ')):
        if cur:
            cases.append(cur)
        name = re.sub(r' \(.*', '', line[8:].rstrip())
        name = re.sub(r' addr=.*', '', name).split(' -- ')[0].strip()
        cur = {'fail': line[2:6] == 'FAIL', 'name': name, 'body': []}
    elif cur is not None:
        cur['body'].append(line)
if cur:
    cases.append(cur)


def kind(c):
    body = ''.join(c['body'])
    if 'the original did not return' in body:
        return 'original'
    if 'the rebuild did not return' in body:
        return 'rebuild'
    return 'mismatch'


npass = sum(1 for c in cases if not c['fail'])
nfail = len(cases) - npass
got = len(cases)

by_name = collections.defaultdict(collections.Counter)
for c in cases:
    by_name[c['name']][kind(c) if c['fail'] else 'pass'] += 1
counts = collections.Counter(kind(c) for c in cases if c['fail'])

if got != spec_cases:
    print('*** THE RUN DID NOT FINISH: %d cases of %d ***' % (got, spec_cases))

print('pass %d   FAIL %d   of %d' % (npass, nfail, got))
print('    %d disagree, %d hang in the C, %d the original never returns'
      % (counts['mismatch'], counts['rebuild'], counts['original']))

# Cases that pass by WAITING. They are not failures and so never reach the
# classification above, which is right -- but the figure has to stay in the
# summary, because a run where it changed would otherwise look identical to
# one where it did not.
for line in open(sys.argv[1]):
    if 'wait for ever, as they say they will' in line:
        print('    %s' % line.strip())
        break

# Same again for the cases whose difference is PINNED: they pass, so they
# never reach the classification either, and the figure has to stay in the
# summary for the same reason.
for line in open(sys.argv[1]):
    if 'difference is pinned and came out exactly as pinned' in line:
        print('    %s' % line.strip())
        break

if got != spec_cases:
    print('failing_routines.txt left alone -- a partial list is worse than a'
          ' stale one')
    sys.exit(0)

real, orig_only = [], []
for name, k in sorted(by_name.items()):
    bad = set(k) - {'pass'}
    if not bad:
        continue
    (orig_only if bad == {'original'} else real).append(name)

with open(list_path, 'w') as f:
    for name in real:
        f.write(name + '\n')
print('    %d distinct routines failing for a reason in the C' % len(real))
print('    %d more fail only because the original never returns' % len(orig_only))
