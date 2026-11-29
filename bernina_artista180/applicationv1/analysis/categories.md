# Item categories — there is no blanket shift

Every descriptor in the catalogue carries a category at +H'17, and the code
branches on it in a lot of places. The catalogue moved -- H'400000 here
against V2's H'500000 -- and the numbering changed with it, so the obvious
move is to take one off every category constant in the C. That would be
wrong.

## What the catalogues say

Counts over the first 1,200 entries:

    cat   00   01   02   03   04   05   06   07   08  ...  0F   10   11   12   13   14   15   16
    V1   428  138   25   12   19   13   10   18   13  ...   2    8   60   60   60   40   32    -
    V2   382  138    1   26   12   20   22   54   18  ...  13    2    8   71   60   64   40   32

Category 1 is 138 in both. Below that nothing lines up by number, and above
it V1's n matches V2's n+1 for a long run: V1's 2/12/19 against V2's 3/26/12
is already ragged, but V1's 11-15 at 60/60/60/40/32 against V2's 12-16 at
71/60/64/40/32 is the same five bands of patterns one number lower.

The terminator settles it one way. V2's category 2 appears **once**, at index
900: that is `ITEM_CAT_END`, and `build_item_list` breaks on it. V1's
category 2 appears twenty-five times, so 2 is not a terminator here and V1
ends its table some other way. That has not been found yet.

## What the code says

`item_preview` is the clean case. V2 picks between three styles and V1
between two:

    V2   cat 5..H'0F  -> plain     cat >= H'12 -> pattern   else stitch
    V1                             cat >= H'11 -> pattern   else stitch

One `CMP.B #H'11` and a `BCC`, and that is the whole test -- V1 has no plain
preview at all, which is why `item_preview_plain` has no counterpart in the
code map. V2 inserted that style and moved the pattern threshold up with its
numbering.

Everywhere else, the constants disagree about whether they moved. Pairing
each category test by the code map, taking only a `CMP.B` against the same
register the category was read into:

    V2 site   const    V1 site   const
    H'216ED6  H'0A     H'212CB2  H'0A     same
    H'218ADE  H'10     H'21464E  H'10     same
    H'218B68  H'10     H'2146B6  H'10     same
    H'21FBEC  H'16     H'21A5AA  H'13     three lower
    H'223164  H'16     H'21D57E  H'15     one lower
    H'22378E  H'04     H'21DB7C  H'03     one lower

Three unchanged, two one lower, one three lower. **So each site has to be
read on its own.** A blanket minus one would break the three that do not
move and the one that moves by three, and it would not help the rest anyway:

V2 has **31** category tests and V1 has **14**. Twenty-five of V2's have no
paired V1 site at all -- the constants H'01, H'02, H'04, H'05, H'10, H'11,
H'12 and H'16 among them. Most of that is code V1 does not have, and it will
come out of the C routine by routine rather than constant by constant.
