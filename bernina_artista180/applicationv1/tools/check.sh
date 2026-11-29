#!/bin/sh
# Rebuild and run the cases, all of them or just one routine's.
#
# --cap-steps 10000000 is here because this tree is early: a case whose
# routine does not return burns its whole step limit, 348 of them carry
# 400,000,000 from the V2 spec, and uncapped a full run takes over two hours.
# 10M is a little over the 8M default, so only the cases that already ran
# long are affected.
# The cap costs a few false "did not return" verdicts. Take it off before
# quoting a figure as final.
#   tools/check.sh                 everything, with a tally
#   tools/check.sh touch_hit       one routine, in full
set -e
cd "$(dirname "$0")/.."
make >/dev/null
./mergeapp -a app.bin \
    -m ../artista180_v1_flat.bin \
    -o /tmp/appv1_merged.bin >/dev/null
cd ../..
if [ -n "$1" ]; then
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv1/routines.json \
        --rebuilt /tmp/appv1_merged.bin --cap-steps 10000000 --only "$1"
else
    out=$(mktemp)
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv1/routines.json \
        --rebuilt /tmp/appv1_merged.bin --cap-steps 10000000 > "$out" 2>&1 || true
    p=$(grep -c '^  pass' "$out" || true)
    f=$(grep -c '^  FAIL' "$out" || true)
    echo "pass $p   FAIL $f   of $((p+f))"
    grep '^  FAIL' "$out" | sed 's/^  FAIL  //; s/ (.*//; s/ addr=.*//' \
        | sort -u > bernina_artista180/applicationv1/analysis/failing_routines.txt
    echo "$(wc -l < bernina_artista180/applicationv1/analysis/failing_routines.txt) distinct routines failing"
    cp "$out" /tmp/appv1_cmp.txt
fi
