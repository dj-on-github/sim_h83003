# cold_start, and the class of address translate.py cannot see

## How it was found

`screen_touch` was 705 of 2,939 failures, 24% of the total, and the chase
through it came out somewhere else entirely.

Everything in the path checked out. The dispatch table is identical: twelve
screens, the same handlers, all twelve pairing through the code map.
`touch_hit`, `hitbox_value_of` and `hitbox_press` align instruction for
instruction with the C -- stride H'12, the +H'10/+00/+04/+02/+06 rectangle
tests in that order, `*(u16 *)(list + 2 * word_at(e + 8))` for the value,
then `touch_allowed`, `message_beep(1 or 2)`, the H'115889 test.

At depth two the call sequences agreed except for one call: the original
reached `touch_holdoff_done` where the rebuild reached
`touch_holdoff_start`. That is the `value != REG16(seen)` branch in
`hitbox_press`, so `value` differed. `seen` at H'1158A2, the table pointer at
H'11A672 and H'115889 all agreed at entry -- watched and confirmed.

`value` is read at a box picked by comparing the scaled touch coordinates,
and those are scaled by the calibration floats at H'119E30:

    original   00 00 00 00  00 00 00 00  00 00 00 00  00 00 00 00
    rebuild    FF FF FF FF  FF FF FF FF  FF FF FF FF  FF FF FF FF

Four words of H'FFFFFFFF is four NaNs. Every `screen_touch` case was scaling
its coordinates with NaN.

## What was wrong

Nothing had cleared that region, because `cold_start` was still V2's. Read out
of V1's own start-up at H'200220, almost every range differs:

                      V2 (what the C had)        V1
    clear      H'119F56 -> H'11F392      H'1158EE -> H'11EF72
    clear      H'FFFEC0 -> H'FFFF10      the same
    clear      H'0E0000 -> H'0E1800      the same
    clear      H'0FFE00 -> H'114D07      H'0FBDF0 -> H'110C87
    clear      H'114D08 -> H'114D7A      H'110C88 -> H'110CE9
    clear      H'0E8010 -> H'0FFC13      H'0E4000 -> H'0FBC03
    copy   H'24913E-H'24E31A -> H'114D7A   H'2379EC-H'23C5F0 -> H'110CEA

V2 also has a `fill32(H'FFFD40, H'FFFD40)` that V1 has not, and the empty
table walk runs from H'24E31A in V2 and H'23C5F0 here.

The copy is the damaging one. H'24913E to H'24E31A is **above H'23C97B**,
where V1's code stops, so the rebuild was copying unprogrammed flash into
RAM -- H'FF over the whole initialised-data block. That is where the NaNs
came from, and everything else that reads an initialised variable was
reading H'FF too.

This was the single biggest fix in the V2 port as well, for the same reason.

## Why the tool could not do it

`translate.py` moves an address when `looks_like_data` says so, which means
RAM. Two things in `cold_start` are neither:

  * **the clear list is a list of ranges**, not of variables -- pairs of
    bounds that happen to be RAM addresses but describe extents, so moving
    each end independently through a per-address map is meaningless even when
    it is possible;
  * **the copy's source is a pair of code addresses.** `translate.py`
    rewrites code addresses *in comments only*, from the code map, so the
    comment above the call ended up correctly citing V1's H'2379EC to
    H'23C5F0 while the call under it still read V2's H'24913E to H'24E31A.
    The comment was right and the code was wrong, in the same function.

## The rest of the class

Sweeping the C for code-region literals outside comments found **49 distinct,
83 occurrences**, and 43 of them -- 70 occurrences -- are above H'23C97B and
therefore certainly wrong. They are ROM data tables, mostly in `app_isr.c`,
and the code map already knew every one of their counterparts. All 43 moved.

Two needed care. The map put H'24E31A, H'24E320 and H'24E326 all on
H'23C5F0, which cannot be right for three addresses six bytes apart; the
consistent delta in that neighbourhood is H'11D36 and the C reads them as
six-byte records (`for (n = 0; n < 6; n++) REG8(base + n)`), so they are
H'23C5E4, H'23C5EA and H'23C5F0. The content at those addresses is nearly
all zeros and does not discriminate, so this pair is inferred from the
delta and its neighbours rather than seen.

The six at or below H'23C97B are fine: H'200100 and H'200103 are the
identity block, H'2379EC/H'23C5F0/H'23C966 are the new `cold_start` values,
and H'200000 is `mergeapp`'s own base.
