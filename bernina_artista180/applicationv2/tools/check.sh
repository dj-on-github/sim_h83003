#!/bin/sh
# Rebuild and run the cases, all of them or just one routine's.
#   tools/check.sh                 everything, with a tally
#   tools/check.sh touch_hit       one routine, in full
set -e
cd "$(dirname "$0")/.."
make >/dev/null
./mergeapp -a app.bin \
    -m ../MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin \
    -o /tmp/appv2_merged.bin >/dev/null
cd ../..
if [ -n "$1" ]; then
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv2/routines.json \
        --rebuilt /tmp/appv2_merged.bin --only "$1"
else
    out=$(mktemp)
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv2/routines.json \
        --rebuilt /tmp/appv2_merged.bin > "$out" 2>&1 || true
    p=$(grep -c '^  pass' "$out" || true)
    f=$(grep -c '^  FAIL' "$out" || true)
    echo "pass $p   FAIL $f   of $((p+f))"
    grep '^  FAIL' "$out" | sed 's/^  FAIL  //; s/ (.*//; s/ addr=.*//' \
        | sort -u > bernina_artista180/applicationv2/analysis/failing_routines.txt
    echo "$(wc -l < bernina_artista180/applicationv2/analysis/failing_routines.txt) distinct routines failing"
    cp "$out" /tmp/appv2_cmp.txt
fi
