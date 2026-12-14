#!/bin/sh
# Does the V1 switch actually take effect?
#
# compare_routines.dart cannot answer this. Every case in the spec runs
# against the V3.01 ROM, which has no V1 mode to be compared with, so not one
# of them executes a line of the V1 path -- see MODULE_V1_SUPPORT.md section
# 5. What the spec proves is the other half: that the V3 path is unchanged.
#
# This drives the two link interrupts in the simulator with the module's
# reply buffer seeded "V01.48" and then "V03.01", and checks the length or
# the destination each one decides on. It is a smoke test for the switch
# points, not a proof that a V1 module would be happy -- that needs either
# the real thing or a V1 module model.
#
#   tools/v1mode.sh [image]
#
# The image defaults to /tmp/appv5_v1mode.bin, built here if it is missing.
# Run from the applicationv5 directory.
set -e

IMG=${1:-/tmp/appv5_v1mode.bin}
ROOT=../..

if [ ! -f "$IMG" ]; then
    make >/dev/null
    ./mergeapp -a app.bin -m ../Bernina180_20260816.bin -o "$IMG" >/dev/null
    echo "built $IMG"
fi

TXI=$(awk '/ _isr_sci0_txi_body$/ {print toupper($1)}' app.sym)
RXI=$(awk '/ _isr_sci0_rxi_body$/ {print toupper($1)}' app.sym)
[ -n "$TXI" ] && [ -n "$RXI" ] || { echo "app.sym has no link ISRs"; exit 1; }
OVERLAY=$(awk '/ _module_colour_overlay$/ {print toupper($1)}' app.sym)
MINUTES=$(awk '/ _module_minutes_left$/ {print toupper($1)}' app.sym)
[ -n "$OVERLAY" ] && [ -n "$MINUTES" ] || { echo "app.sym has no panel routines"; exit 1; }

pass=0; fail=0

# The module's seven identity bytes, as message 5 sub-code H'0D leaves them.
# Only byte 2 decides: '1' is a V1 module, '3' a V3 one.
seed() {   # $1 = 31 for V1, 33 for V3, 00 for "has not spoken"
    echo "--poke 104C90:56 --poke 104C91:30 --poke 104C92:$1 --poke 104C93:2E"
}

check() {  # $1 = what, $2 = expected, $3... = the call
    what=$1; want=$2; shift 2
    got=$(dart run "$ROOT/tool/call_at.dart" "$@" 2>&1 \
          | sed -n 's/^ *[0-9A-F]*: //p' | tr -d ' \n')
    if [ "$got" = "$want" ]; then
        pass=$((pass + 1)); printf '  ok    %-46s %s\n' "$what" "$got"
    else
        fail=$((fail + 1)); printf '  FAIL  %-46s %s, wanted %s\n' "$what" "$got" "$want"
    fi
}

# --- the lengths, read out of H'11F2A8 after one transmit interrupt -------
# Each sends message [$2] sub-code [$3] at index [$4] and reads the length.
txlen() {  # $1 = seed digit, $2 = msg, $3 = sub, $4 = index, $5 = expected, $6 = label
    check "$6" "$5" "$IMG" "$TXI" $(seed "$1") \
        --poke 11F29E:01 --poke 11F2A1:"$2" --poke 11F2A2:"$3" \
        --poke 11F2A6:00 --poke 11F2A7:"$4" --poke 11F2A8:FF --poke 11F2A9:FF \
        --dump 11F2A8:2
}

echo "transmit lengths (H'11F2A8):"
txlen 33 02 00 00 0010 "msg 2, the slot record -- V3 module"
txlen 31 02 00 00 000B "msg 2, the slot record -- V1 module"
txlen 00 02 00 00 0010 "msg 2 -- no module has spoken yet (V3 path)"
txlen 33 0C 00 00 0015 "msg H'0C -- V3 module"
txlen 31 0C 00 00 000F "msg H'0C -- V1 module"
txlen 33 05 02 01 00AC "msg 5 sub 2 -- V3 module"
txlen 31 05 02 01 00AA "msg 5 sub 2 -- V1 module"
txlen 33 05 0C 00 0004 "msg 5 sub H'0C -- V3 module"
txlen 31 05 0C 00 0003 "msg 5 sub H'0C -- V1 module"
txlen 33 05 0E 00 0010 "msg 5 sub H'0E -- V3 module sends it"
txlen 31 05 0E 00 FFFF "msg 5 sub H'0E -- V1 module: not sent at all"

# Message 7's twelve-byte form, with bit 5 of H'114D51 up to ask for it.
check "msg 7, bit 5 up -- V3 module stretches to 12" 000C \
    "$IMG" "$TXI" $(seed 33) --poke 114D51:20 \
    --poke 11F29E:01 --poke 11F2A1:07 --poke 11F2A6:00 --poke 11F2A7:00 \
    --dump 11F2A8:2
check "msg 7, bit 5 up -- V1 module stays at 8" 0008 \
    "$IMG" "$TXI" $(seed 31) --poke 114D51:20 \
    --poke 11F29E:01 --poke 11F2A1:07 --poke 11F2A6:00 --poke 11F2A7:00 \
    --dump 11F2A8:2

# Message H'0F is past a V1 module's table, so the byte out is left alone.
echo "message H'0F, which only a V3 module has (byte out H'11F2A3):"
check "msg H'0F -- V3 module sends it" 00 \
    "$IMG" "$TXI" $(seed 33) \
    --poke 11F29E:01 --poke 11F2A1:0F --poke 11F2A2:01 \
    --poke 11F2A6:00 --poke 11F2A7:01 --poke 11F2A3:EE --dump 11F2A3:1
check "msg H'0F -- V1 module: past the bound, untouched" EE \
    "$IMG" "$TXI" $(seed 31) \
    --poke 11F29E:01 --poke 11F2A1:0F --poke 11F2A2:01 \
    --poke 11F2A6:00 --poke 11F2A7:01 --poke 11F2A3:EE --dump 11F2A3:1

# --- the slot record's placement pair ------------------------------------
# Wire byte 11 is record +9 in V1's layout and this build keeps the same
# quantity as a signed WORD at +H'0C on half the step, so the byte is half
# the word, clamped to what a signed byte can say. H'11A263 is +9 and
# H'11A266 is +H'0C, with the slot index at nought.
echo "the placement pair, transmitted (byte out H'11F2A3):"
# H'11F2A8 has to hold the length this frame announced at index 0, because
# that is what the layout now follows -- see tx_msg_02. Driving a mid-frame
# index means setting up a frame that is consistent, not just an index.
place() {  # $1 $2 = the word's bytes, $3 = expected byte, $4 = label
    check "$4" "$3" "$IMG" "$TXI" $(seed 31) \
        --poke 11A660:00 --poke 11A263:AB \
        --poke 11A266:"$1" --poke 11A267:"$2" \
        --poke 11F29E:01 --poke 11F2A1:02 --poke 11F2A2:00 \
        --poke 11F2A8:00 --poke 11F2A9:0B \
        --poke 11F2A6:00 --poke 11F2A7:0B --poke 11F2A3:EE --dump 11F2A3:1
}
place 00 64 32 "word +100 -> byte +50"
place FF 9C CE "word -100 -> byte -50"
place 04 00 7F "word +1024 -> byte clamped to +127"
place FC 00 80 "word -1024 -> byte clamped to -128"
place 00 01 00 "word +1 -> byte 0, the step is coarser"
check "V3 module sends record +9 raw instead" AB \
    "$IMG" "$TXI" $(seed 33) --poke 11A660:00 --poke 11A263:AB \
    --poke 11A266:00 --poke 11A267:64 \
    --poke 11F29E:01 --poke 11F2A1:02 --poke 11F2A2:00 \
    --poke 11F2A8:00 --poke 11F2A9:10 \
    --poke 11F2A6:00 --poke 11F2A7:0B --poke 11F2A3:EE --dump 11F2A3:1

# Received, the same byte goes to the other place. H'11F2C2 is the address
# the link records for the byte it just stored, which is what says which
# branch ran -- the incoming byte itself cannot be poked into RDR0 here.
echo "the placement pair, received (destination H'11F2C2):"
rxto() {   # $1 = seed digit, $2 = announced length low byte,
           # $3 = expected address, $4 = label
    check "$4" "$3" "$IMG" "$RXI" $(seed "$1") \
        --poke 11A660:00 --poke 11F2B6:01 --poke 11F2B9:02 --poke 11F2BA:00 \
        --poke 11F2C0:00 --poke 11F2C1:"$2" \
        --poke 11F2BE:00 --poke 11F2BF:0B --dump 11F2C2:4
}
rxto 33 10 0011A263 "V3 module: wire byte 11 -> record +9"
rxto 31 0B 0011A266 "V1 module: wire byte 11 -> the placement word +H'0C"

echo "receive lengths (H'11F2C0):"
check "msg 2 -- V3 module" 0010 \
    "$IMG" "$RXI" $(seed 33) --poke 11F2B6:01 --poke 11F2B9:02 \
    --poke 11F2BA:00 --poke 11F2BE:00 --poke 11F2BF:00 --dump 11F2C0:2
check "msg 2 -- V1 module" 000B \
    "$IMG" "$RXI" $(seed 31) --poke 11F2B6:01 --poke 11F2B9:02 \
    --poke 11F2BA:00 --poke 11F2BE:00 --poke 11F2BF:00 --dump 11F2C0:2

# --- the colour planes ----------------------------------------------------
# The same nine bytes at H'104D4A, read both ways. To a V3 module they are a
# record -- one byte by one row at (2, 3), and then the byte H'80. To a V1
# module they are a bare plane one byte wide and nine rows high. The box the
# pixels land in is H'11A62E: left, top, right, bottom.
echo "the colour picture (box H'11A62E):"
planes() {  # $1 = seed digit, $2 = expected box, $3 = label
    check "$3" "$2" "$IMG" "$OVERLAY" --r0 0 $(seed "$1") \
        --poke 1040BE:01 --poke 1040BF:09 \
        --poke 104D4A:00 --poke 104D4B:01 --poke 104D4C:00 --poke 104D4D:01 \
        --poke 104D4E:00 --poke 104D4F:02 --poke 104D50:00 --poke 104D51:03 \
        --poke 104D52:80 --dump 11A62E:8
}
planes 33 0088008A0094008B "V3 module: a record with its own place"
planes 31 00840088008B008F "V1 module: a flat plane, centred"

# The stitch totals only ever come from a V3 module, so with a V1 one the
# estimate already on the panel has to be left alone.
echo "the minutes left while sewing (H'11F4E4):"
minutes() {  # $1 = seed digit, $2 = expected, $3 = label
    check "$3" "$2" "$IMG" "$MINUTES" --r0 1 $(seed "$1") \
        --poke 11F4E4:00 --poke 11F4E5:1D --poke 11F592:00 --poke 11F593:01 \
        --poke 114D96:01 --poke 11A400:00 --dump 11F4E4:2
}
minutes 31 001D "V1 module: the whole design's estimate stays"

echo
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
