#!/bin/sh
# Rebuild and run the cases, all of them or just one routine's.
#
# The step cap is here because this tree is early: a case whose routine does
# not return burns its whole step limit, 348 of them carry 400,000,000 from
# the V2 spec, and uncapped a full run takes over two hours. 10M is a little
# over the 8M default, so only the cases that already ran long are affected.
#
# The cap does not cost a "few" false verdicts -- it costs 159 cases across
# eighteen routines, and for a long while the four worst-looking routines in
# the tree were all cap and nothing else. The tally below reports them
# apart, and failing_routines.txt leaves them out. Before quoting a figure
# as final, run it off:
#
#   CAP=0 tools/check.sh           no cap, over two hours
#   CAP=50000000 tools/check.sh    a bigger cap
set -e
#   tools/check.sh                 everything, with a tally
#   tools/check.sh touch_hit       one routine, in full
set -e
cd "$(dirname "$0")/.."

CAP=${CAP-10000000}
if [ "$CAP" = "0" ]; then CAPARG=""; else CAPARG="--cap-steps $CAP"; fi
make >/dev/null
./mergeapp -a app.bin \
    -m ../artista180_v1_flat.bin \
    -o /tmp/appv1_merged.bin >/dev/null
cd ../..
if [ -n "$1" ]; then
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv1/routines.json \
        --rebuilt /tmp/appv1_merged.bin $CAPARG --only "$1"
else
    out=$(mktemp)
    dart run tool/compare_routines.dart \
        bernina_artista180/applicationv1/routines.json \
        --rebuilt /tmp/appv1_merged.bin $CAPARG > "$out" 2>&1 || true
    # The compare is run with "|| true" so a long run is not lost to a
    # single bad case. That also hides anything that stops the run dead, so
    # check for completeness directly rather than for one cause of its
    # absence: an exception, a kill and a timeout all truncate the output,
    # and the first draft of this caught only the exception. One case naming
    # a symbol the build no longer defined once aborted a run at case 1440
    # of 5355, and a kill later stopped one at 4614, and both times the
    # tally below printed the partial count as though it were the answer.
    want=$(python3 -c "import json,sys; print(len(json.load(open(sys.argv[1]))['cases']))" \
           bernina_artista180/applicationv1/routines.json)
    p=$(grep -c '^  pass' "$out" || true)
    f=$(grep -c '^  FAIL' "$out" || true)
    got=$((p+f))

    # "the original did not return" is the step cap stopping the ORIGINAL
    # image, not a fault in the C. Those cases cannot pass at this cap
    # whatever the C does, so they are counted apart: with them in the
    # headline the worst-looking routines are the slowest ones, not the
    # most wrong. module_sizes_screen, module_run_control, module_run_fetch
    # and module_sew_step were the top of the list for a while on 132 cases
    # that were all cap.
    capped=$(grep -B1 'did not return' "$out" | grep -c '^  FAIL' || true)

    if [ "$got" -ne "$want" ]; then
        echo "*** THE RUN DID NOT FINISH: $got cases of $want ***"
        grep -m1 -A2 'Unhandled exception' "$out" || true
    fi
    echo "pass $p   FAIL $f   of $got        ($capped of the failures are the step cap)"

    if [ "$got" -ne "$want" ]; then
        echo "failing_routines.txt left alone -- a partial list is worse" \
             "than a stale one"
    else
        # A routine whose every failure is the cap does not belong on the
        # work list; one with a mix keeps its real failures.
        grep '^  FAIL' "$out" | sed 's/^  FAIL  //; s/ (.*//; s/ addr=.*//' \
            | sort -u > /tmp/appv1_failing_all.txt
        grep -B1 'did not return' "$out" | grep '^  FAIL' \
            | sed 's/^  FAIL  //; s/ (.*//; s/ addr=.*//' | sort -u \
            > /tmp/appv1_failing_cap.txt
        grep '^  FAIL' "$out" | grep -v -F -f /tmp/appv1_failing_cap.txt \
            > /dev/null 2>&1 || true
        # real = routines with at least one failure that is not the cap
        awk '/^  FAIL/{name=$0; sub(/^  FAIL  /,"",name); sub(/ \(.*/,"",name);
                       sub(/ addr=.*/,"",name); pend=name; next}
             /did not return/{pend=""; next}
             {if (pend!="") {print pend; pend=""}}
             END{if (pend!="") print pend}' "$out" | sort -u \
            > bernina_artista180/applicationv1/analysis/failing_routines.txt
        echo "$(wc -l < bernina_artista180/applicationv1/analysis/failing_routines.txt) distinct routines failing for a real reason"
        echo "$(wc -l < /tmp/appv1_failing_cap.txt) more fail only on the step cap"
    fi
    cp "$out" /tmp/appv1_cmp.txt
fi
