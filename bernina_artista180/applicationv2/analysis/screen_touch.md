# screen_touch — not the routine, and probably not worth taking next

665 of 764 cases pass. The 99 that fail are the largest single block left,
and the routine's own code is not the reason.

## What was traced

`tools/whowrote.dart --sequence` lines the two write logs up and finds where
they part. For `screen_touch (02, strip)` the answer is one word:

    4623  original H'119EAF=B9 from H'21162E   rebuild H'119EAF=06 from H'225A6A

Both writers are `touch_hit`, at the instruction that stores the pressed
box's value into the "seen" word. Everything before it agrees: all 4,623
writes into the board RAM, and separately all 2,225 writes into the hitbox
table at `H'0E2000`.

The value comes from `hitbox_value_of`, and V2's code for it is instruction
for instruction what the C says -- the list pointer at `e+H'0C`, the index at
`e+H'08`, the shift, the read. So the two runs execute the same instructions
over memory that agrees, and get different answers.

## What that leaves

The read has to be from memory the comparison never sees. Two candidates,
and the evidence points at the first:

**The two sides do not start from the same state.** Each boots 1.9 million
instructions before the call -- the original boots V2's own code, the rebuild
boots this tree, which still has about a hundred functions wrong. After that
boot:

    the hitbox table  H'0E2000-H'0E3000:    0 of 4096 bytes differ
    the value list    H'116000-H'116040:   36 of   64 bytes differ
    the board RAM     H'110000-H'120000: 6966 of 65536 bytes differ

The case's fill covers a great deal of that but not all of it, and what it
misses is whatever the two boots disagree about.

**Or the list points into the application ROM.** `mergeapp` puts this tree's
code over `H'200000`-`H'230AE7`, so any table the original keeps in that
window is replaced by this tree's code unless the C reproduces it. That would
give exactly this: same instructions, same RAM, different table. Which of the
two it is has not been settled.

## Why it is a poor target

Either way the failure is downstream. If it is boot state, these cases come
right on their own as the rest of the tree becomes faithful, and nothing
written into `screen_touch` would help. If it is a ROM table, the fix belongs
to whatever should define that table, not here.

The number to watch is not 99. It is how many of the 99 survive once the
worklist is worked.

## Second look, after the ROM-table fix

The failures have changed shape. They used to be scattered; now all 99 say the
same thing: `H'119EAF: original B9, rebuild 06`, sometimes repeated at
H'11AE2F, H'11AFC3 and H'FFFEE1, which are copies of the same byte.

H'119EAE is where touch_hit puts the id of the box the touch landed in
(H'21161E in the V2 ROM). The id comes out of the descriptor two ways: the
long at descriptor+H'0C is a table pointer, and when it is nought the id is
the word at descriptor+H'08, otherwise it is
`*(word *)(table + 2 * word_at(+8))`. The original takes the second path and
reads H'B9; the rebuild reads 6.

The descriptor list itself is not the difference. The list base at the time of
the call is H'0E2000 (touch_hit reads it from H'11ADC8, which screen_touch
fills in), and after 1,900,000 boot steps H'0E2000-H'0E2400 is byte for byte
the same in both images, as is H'0E9000-H'0E92FF. So the table the descriptor
points at is what differs, and that lives in the application's own RAM, where
6,963 bytes of H'110000-H'11FFFF still differ after the boot.

Finding the first divergence in that RAM by stepping both images together does
not work and cannot be made to work: the rebuilt routines are the same
routines but not the same instructions, so the two runs are out of phase from
the first application call and a difference at step N in one is not at step N
in the other. Anything that syncs on step count reports the stack.

So this stays where it was: downstream of some other routine still being
wrong, and the way to it is to keep fixing routines, not to chase it directly.
The candidate to look at first is pattern_strip_restore, which fails seven of
its own cases and builds exactly this kind of per-pattern table.
