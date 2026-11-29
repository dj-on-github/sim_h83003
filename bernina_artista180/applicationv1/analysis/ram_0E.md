# The H'0Exxxx buffers, which both tools were skipping

`align.py` had `RAM_RANGES` starting at H'0F0000 and `translate.py` had the
same boundary in `looks_like_data`. The board's RAM starts at H'0E0000, so
everything between was treated as a plain constant: not mapped, not moved,
and -- worse -- not even aligned, because `shape()` blanks a RAM operand to
`H'<D>` and leaves a constant alone, so

    V2   MOV.L #H'000E8010,ER6
    V1   MOV.L #H'000E4000,ER6

read as two different instructions and broke the run they sat in. Both tools
now start at H'0E0000.

## What moved

Re-running the alignment with the wider range: 59.7% to 60.0% aligned,
60,209 to 60,564 code addresses, 1,007 to 1,021 data addresses. Nine of the
new ones are in H'0Exxxx:

    H'0E0000  -> H'0E0000     9 sightings   unchanged
    H'0E0200  -> H'0E0100     2
    H'0E8010  -> H'0E4000   100            the scratch buffer
    H'0ECB10  -> H'0E8B00     4            the screen store
    H'0E4010  -> H'115DAE     7            the stride-16 record block
    H'0E4011  -> H'115DAF     1
    H'0E4020  -> H'115DBE     2

H'0E8010 is the most-referenced H'0Exxxx address in each build -- 148 in V2
against 130 for H'0E4000 in V1 -- and a hundred sightings is as firm as this
map gets. It is three macros in `app.h`: `LCD_FRAME_C`, `LCD_SCRATCH` and
`PREVIEW_SCRATCH`.

The interesting one is **H'0E4010, which did not stay in the buffer area at
all**: it moved to H'115DAE, out among the ordinary variables, H'31D9E
higher. Three independent sightings agree on that delta (H'0E4010, H'0E4011
and H'0E4020 → H'115DAE, H'115DAF, H'115DBE), and the C uses the block as
`H'0E4010 + (n << 4)` with +1 and +5 offsets inside each sixteen, so one
delta places all thirteen of its literals.

Six of those thirteen have **no reference anywhere in V1** -- H'0E4021,
H'0E4025, H'0E4031, H'0E4035, H'0E4041, H'0E4045, each referenced once in V2
and never here. They are the +H'11/+H'21/+H'31/+H'41 and +H'15/+H'25/+H'35/
+H'45 offsets `app_service.c` reads for the diagnostic screen, and
`diag_screen` is one of the routines that does not align at all. They are
mapped by the same delta so the block stays self-consistent, but nothing in
V1 reads them and the code that does will be rewritten before it matters.

## A check that was not planned

H'115DAE lands in the middle of a run of addresses `translate.py` had
already placed from the ordinary RAM map, by a different route and before
any of this: H'115D88, H'115D95, H'115DA1, H'115DAC and H'115DE2 are all in
`app_queuerec.c` and `app_stitch.c` already. A block arriving from H'0Exxxx
by a delta of H'31D9E and landing inside a region that was mapped
independently is two methods agreeing.

(The first application of this had the sign the wrong way round and put the
block at H'0B2272. It compiled without a murmur, which is the failure
`translate.py`'s own header warns about -- an address placed somewhere
plausible and wrong. What caught it was printing the before and after.)
