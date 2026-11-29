# Every panel key code is V2's plus five

This is the largest single difference found between the two builds so far
and the one that masked the most others, so it is worth having written down
on its own: **V1 numbers the panel keys five higher than V2 does.**

    V2   6D  6E  6F  70  71  72  73  74  75  76  77  78  79  7A  7B  7C  7D  81
    V1   72  73  74  75  76  77  78  79  7A  7B  7C  7D  7E  7F  80  81  82  86

The numbers are what `key_scan` writes to H'11A6C6 and what everything
downstream of it compares against. Nothing else moved: `panel_switch`'s low
keys, H'01 to H'0A, are identical in both builds, and so are the touch box
indices, which are a separate numbering that happens to overlap this one.

## Why it is certain

Four places say so, and none of them depends on the others.

**`key_scan`, at the source.** The scan tests the latch bit by bit and
stores a code for each. V1 stores H'72 for the first bit it tests, H'FFFEDC
bit 2, where V2 stores H'6D; the rest of the sequence follows.

**`screen_request`, from the other end.** It gates the code it will handle:

    V1  H'21D202  ADD.W #H'FF8B,R6      ; -H'75
        H'21D206  CMP.W #H'0011,R6
    V2  H'222CF8  ADD.W #H'FF90,R6      ; -H'70
        H'222CFC  CMP.W #H'0011,R6

Same width, base five higher -- H'75 to H'86 against H'70 to H'81, which is
KEY_BUTTONHOLE to KEY_SMART once shifted.

**`panel_switch`'s jump table.** Its twenty-byte key list carries four high
keys, and the code map -- not guesswork -- pairs V2's H'6E, H'6F, H'76 and
H'7B with V1's H'73, H'74, H'7B and H'80. All four moved by five. (The four
middle keys moved by nine, ten and eleven and became three; that is a
different change, recorded in panel_switch.md.)

**`module_key`.** All six arms pair one for one under the shift:

    V2   74   {70,71,72} u {78} u {7D}   73   79   77   75
    V1   79   {75,76,77} u {7D} u {82}   78   7E   7C   7A

H'7D appears on both sides of that table meaning two different keys, and
H'78 likewise, so the pairing is not what a coincidence would produce. The
arm bodies match instruction for instruction once the codes are lined up.

## What it cost to find

The shift was found late, after a great deal of per-routine work that was
really this one fault seen from eighteen different angles. Fixing it in
`app_keys.h` turned 120 cases from failing to passing in one change, across
routines that had each looked like a separate problem -- `screen_request`
alone accounted for 57 of them.

The general lesson, which this tree keeps teaching: when a dozen routines
all fail in a way that looks specific to each, suspect a constant they
share. Checking a numbering costs one grep; working through the dozen
routines costs a week.

## Where it still has to be applied

The shift is in `app_keys.h`, and the routines that use the KEY_ names got
it for free. Routines that spell the codes as bare hex did not, and have to
be done one at a time. `module_key` was one of those; the remainder show up
as cases whose original takes an arm the rebuild does not.

Spec cases need the same treatment. `module_key`'s 39 cases were inherited
from the V2 tree with V2's codes, so 24 of them were asking V1 about keys it
has not got and passing vacuously -- the routine read 39 of 39 before the
codes were corrected and 24 of those meant nothing. Renumbering them and
adding seven for the arms nothing reached is what exposed the two real
remaining faults, both of them outside the routine:

  * the three "moving" cases fail on H'110D27, where **both sides make the
    same single write** and only the value already there differs; H'110D20
    to H'110D2F disagrees after boot, before the routine is called at all.
  * "(79, at two)" fails in `module_restart`, which fails three of its own
    six cases, writing H'0E00xx -- the RAM class whose addresses are still
    at V2's values.

A renumbered case that passes vacuously is worse than a failing one,
because it is counted as evidence. Any case list copied from another tree
should be checked against that tree's constants before its numbers are
believed.
