# The 224 addresses still at V2's values

With everything mechanical applied the tree passes 2,402 of 5,341 and 591
distinct routines fail. The question was whether that is 591 routines of
genuinely different logic, or something systematic still wrong underneath.

A cheap test: every RAM address the C names ought to appear somewhere in
V1's disassembly. Of 988 distinct, 731 do and **257 do not**. Of those 257,
**224 are named by V2's disassembly** -- which is to say they were never
translated at all, and account for 956 occurrences in the C. None of the 224
had been seen by the alignment and only one falls inside a shift block: the
model declined them and nothing else picked them up.

A routine reading one variable from the wrong address fails every case that
touches it, so this was worth attacking before any single routine.

## What did not work

**Interpolating between neighbouring mapped addresses.** The block model
says RAM moved in runs of constant shift, so an unplaced address between two
mapped ones with the same shift should take that shift.

    window   placed by agreeing neighbours   ambiguous   no neighbour
    H'040          27                          158           39
    H'100          36                          163           25
    H'400          10                          203           11

Thirty-six at best, and only half to two thirds of those land on an address
V1 actually names -- so a third to a half would be wrong. That is worse than
leaving them alone: a wrong address compiles and quietly corrupts. The
ambiguity is the finding. Between V3 and V2 the RAM moved in blocks; here it
did not, and in these regions there is no shift to interpolate.

## What did work, partly

**Pairing the instruction rather than the address.** For each V2 instruction
naming an unplaced address, take the code map's nearest mapped addresses
either side, look in that window of V1 for an instruction of the same shape
with registers *and* addresses blanked, and if exactly one matches, read the
address out of it. Vote across every reference.

    33 of 224 addresses placed, all 33 on addresses V1 really names

Ten were held back. They collide -- two or more V2 addresses landing on one
V1 address:

    H'114D6B, H'114D6C  -> H'110CCE
    H'114D88, H'114D89  -> H'110CFB
    H'11A4BA, H'11A4BC, H'11A4BE, H'11A4C0 -> H'110CFE
    H'11F330, H'11F336  -> H'11EEC0

Four consecutive words at stride two collapsing onto one address is the
method matching a loop body, not a merge. (V2 does have one real merge of
this kind against V3 -- H'114D94 -- so a collision is not proof of error, but
it is not evidence either.)

That left **23 addresses, 140 occurrences**, applied. They corroborate each
other where they should:

    H'11B0E2 H'11B0E4 H'11B0E6 H'11B0E8  ->  H'11AEFE H'11AF00 H'11AF02 H'11AF04
    H'119F66 H'119F67 H'119F6B H'119F6C  ->  H'1158FE H'1158FF H'115903 H'115904

stride two to stride two at a constant -H'1E4, and four at a constant
-H'4668.

## Where that leaves it

201 of the 224 are still at V2's values, 816 occurrences. Neither systematic
method reaches them, and the reason is the same both times: V1's RAM in these
regions is not a displaced copy of V2's. They have to come out of the V1
disassembly routine by routine, which is the same conclusion the alignment
reached from the other end -- 400-odd routines needing real work, of which
230 read from scratch.
