#!/bin/sh
# Rebuild and run the cases, all of them or just one routine's.
#
# The step cap was put here on the belief that this tree is early and that a
# case whose routine does not return burns its whole limit -- 348 cases carry
# 400,000,000 steps from the V2 spec. An uncapped run was then measured
# against a 10,000,000-step one: 3745 passes against 3742, and 166 originals
# that did not return against 169. Three cases in 5343. The cap buys the two
# hours and costs almost nothing, so it stays on by default -- but do not
# describe anything as cap-blocked without measuring it, which is how the
# four worst-looking routines in this tree came to be mislabelled for a week.
#
#   tools/check.sh                 everything, with a tally
#   tools/check.sh touch_hit       one routine, in full
#   CAP=0 tools/check.sh           no cap, over two hours
#   CAP=50000000 tools/check.sh    a bigger cap
#   IMG=/tmp/mine.bin tools/check.sh touch_hit    its own merged image
#
# IMG exists so a one-routine check can run while a full run is in flight.
# compare_routines re-reads the image for every case, so overwriting the one
# a run is using invalidates it from that case on -- that happened once and
# cost a whole run. Give a parallel check its own IMG.
#
# The IMAGE is the only thing that matters. app.sym is read ONCE, before the
# first case (compare_routines.dart:328), so rebuilding while a run is in
# flight does not move the symbols under it -- a run was stopped on the
# belief that it did, and did not need to be. routines.json is read once
# too; editing it mid-run only makes tally.py count against the wrong
# total, which is what the "want" below is taken early for.
#
# tools/tally.py does the counting, and its header explains the three ways a
# case can fail and why two of them must not be added together.
set -e
cd "$(dirname "$0")/.."

CAP=${CAP-10000000}
IMG=${IMG-/tmp/appv1_merged.bin}
if [ "$CAP" = "0" ]; then CAPARG=""; else CAPARG="--cap-steps $CAP"; fi
make >/dev/null

# A case naming a symbol the build no longer defines aborts the whole run at
# that case, and the figures printed then are a partial count that looks
# like a real one. Renaming a C function is enough to do it, so the names
# are checked against the symbol file before anything runs.
python3 - <<'PYEOF' || exit 1
import json, sys
spec = json.load(open('routines.json'))
have = {p[2] for p in (l.split() for l in open('app.sym')) if len(p) == 3}
want = {c['rebuilt'].get('symbol') for c in spec['cases']} - {None}
missing = sorted(want - have)
if missing:
    print('routines.json names symbols the build does not define:')
    for m in missing:
        print('   ', m)
    sys.exit(1)
PYEOF

./mergeapp -a app.bin \
    -m ../artista180_v1_flat.bin \
    -o "$IMG" >/dev/null
cd ../..
if [ -n "$1" ]; then
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv1/routines.json \
        --rebuilt "$IMG" $CAPARG --only "$1"
else
    out=$(mktemp)
    # The count is taken BEFORE the run, not after: editing routines.json
    # while a run is in flight made tally.py compare the cases the run saw
    # against the cases the file now holds and call a finished run partial.
    want=$(python3 -c "import json,sys; print(len(json.load(open(sys.argv[1]))['cases']))" \
           bernina_artista180/applicationv1/routines.json)
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv1/routines.json \
        --rebuilt "$IMG" $CAPARG > "$out" 2>&1 || true
    # The compare is run with "|| true" so a long run is not lost to a
    # single bad case. That also hides anything that stops the run dead, so
    # tally.py checks for completeness directly rather than for one cause of
    # its absence: an exception, a kill and a timeout all truncate the
    # output. One case naming a symbol the build no longer defined once
    # aborted a run at case 1440 of 5355, and a kill later stopped one at
    # 4614, and both times the tally printed the partial count as the answer.
    python3 bernina_artista180/applicationv1/tools/tally.py "$out" "$want" \
        bernina_artista180/applicationv1/analysis/failing_routines.txt
    cp "$out" /tmp/appv1_cmp.txt
fi
