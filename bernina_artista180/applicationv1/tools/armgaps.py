#!/usr/bin/env python3
"""Which arms of one routine no case ever runs.

tools/check.sh says whether a case agrees with the original.  It cannot say
anything about an arm no case enters, and an arm no case enters is exactly
where a V2 leftover survives a clean run: nothing ever executes it, so
nothing ever disagrees.  tool/coverage.dart --partial ranks the routines by
how much of their span never ran; this goes one level in and says *which*
bytes, so a new case can be aimed at them.

    tools/armgaps.py module_state_machine
    tools/armgaps.py screen_body_30 --all

For the whole tree at once, which is this question asked of every routine
rather than one, use coverage.dart's --own:

    dart run tool/coverage.dart <spec> --rebuilt IMG --own FILE

That is one pass of the suite instead of one dart start-up and one boot per
routine, and it applies the same two ownership rules. Come here afterwards
for the routine you want the byte ranges of.

By default only the cases whose rebuilt symbol IS this routine are run,
which is seconds rather than the hour a whole-spec coverage run costs.  That
undercounts: a routine is also entered through its callers, and an arm this
reports as never run may in fact run under some other routine's case.  Use
--all to run every case in the spec when the short answer looks wrong.

The image it measures is a copy, so this is safe to run while a full
tools/check.sh is in flight -- the thing that must never be shared is the
image a run is reading.

The step cap matters and is easy to be fooled by. Marking stops when the
budget does, so a case that has not finished leaves everything after its
last call reading as never run -- which looks exactly like an untested
arm. This defaults to twenty million; raise it with --steps if a routine
has cases that draw more than one screenful. Since tool/coverage.dart
started honouring each case's own "steps" and "uncapped", the cap here is
the CEILING rather than the limit, so a case that carries 400,000,000 gets
them.

--every is the same trap one step further on, and it fooled me rather than
somebody else. A sampled run is not a smaller version of the real answer:
at --every 40 module_state_machine read as 64 of 854 bytes with two cases,
and it is 854 of 854 with all 104. Every figure a sample prints is a floor,
and for a routine whose cases are many and similar the floor is nowhere
near the answer. Use --every to see whether the machinery works, never to
decide whether an arm is covered.

What comes out is a byte range, not an instruction: a run starts at the
first byte no case reached, which is an instruction boundary only when the
run begins where a branch landed.  Feed the address to

    dart run tool/disasm.dart app.bin --start 0xADDR --count 20

to see the arm.  And read the caveat in tool/coverage.dart's header: gcc
emits an out-of-line body for a routine it also inlined at its one call
site, and that body is dead however many cases run.  A gap is a question.
"""
import json
import os
import shutil
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.dirname(here)          # .../applicationv1
repo = os.path.dirname(os.path.dirname(root))

def main(argv):
    # 20 million, not tool/coverage.dart's own four: a case that draws a
    # whole screen costs seven million steps, and with the lower cap the
    # marking stops in the middle of it and every address past the call
    # reads as never run. screen_body_3A looked like 266 of 336 bytes for
    # that reason alone and is 336 of 336 once the budget is real. Only a
    # routine's own cases run here, so the cost is seconds either way.
    names, every, want_all, steps = [], None, False, '20000000'
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--all':
            want_all = True
        elif a == '--every':
            i += 1
            every = argv[i]
        elif a == '--steps':
            i += 1
            steps = argv[i]
        elif a.startswith('-'):
            sys.exit('unknown option %s' % a)
        else:
            names.append(a)
        i += 1
    if not names:
        sys.exit(__doc__)

    spec = json.load(open(os.path.join(root, 'routines.json')))
    symbols = {'_' + n if not n.startswith('_') else n for n in names}
    if not want_all:
        # Two ways a case belongs to a routine: it calls it by symbol, or it
        # is NAMED after it and enters through something else. Every screen
        # body is in the second group -- gcc inlines the body into
        # screen_dispatch, so the case calls the dispatcher and the body has
        # no case of its own by symbol at all.
        bare = tuple(n.lstrip('_') for n in names)
        spec['cases'] = [c for c in spec['cases']
                         if c['rebuilt'].get('symbol') in symbols
                         or c['name'].startswith(bare)]
        if not spec['cases']:
            sys.exit('no case names %s; try --all' % ', '.join(sorted(symbols)))

    scratch = os.environ.get('TMPDIR', '/tmp')
    img = os.path.join(scratch, 'armgaps.bin')
    src = os.environ.get('IMG', '/tmp/appv1_merged.bin')
    if not os.path.exists(src):
        sys.exit('%s does not exist; run tools/check.sh first' % src)
    shutil.copyfile(src, img)

    spec['rebuiltImage'] = img
    spec['symbols'] = 'bernina_artista180/applicationv1/app.sym'
    spec['originalImage'] = 'bernina_artista180/artista180_v1_flat.bin'
    out = os.path.join(scratch, 'armgaps_spec.json')
    json.dump(spec, open(out, 'w'))

    cmd = ['dart', 'run', 'tool/coverage.dart', out,
           '--map', ','.join(names)]
    if every:
        cmd += ['--every', every]
    if steps:
        cmd += ['--steps', steps]
    print('%d cases' % len(spec['cases']), file=sys.stderr)
    r = subprocess.run(cmd, cwd=repo)
    return r.returncode

if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
