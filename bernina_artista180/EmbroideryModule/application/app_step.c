/* The step cursor and the design record reader, rebuilt in C.
 *
 * Three routines the frame's two halves share. frame_path_plan (H'228E20)
 * builds the path by calling design_step_read once per step;
 * frame_command_run (H'22DE5C) walks it back with step_cursor_read, and
 * step_cursor_rewind shifts what is left of it down to the front.
 *
 * The path lives in three parallel arrays, one entry per step:
 *
 *   H'044E08[n]  the step's first coordinate, a float
 *   H'047CF4[n]  its second
 *   H'04ABE3 + H'0BBB*lane + n   its commands, five lanes of one byte
 *
 * and the arrays are indexed from ONE, which is why the bases the writers
 * use (H'044E0C, H'047CF8, H'04ABE4) are one entry past the bases the
 * readers use. H'04E69A says how many steps the path came to.
 *
 * The cursor itself is a longword the caller owns -- frame_command_run
 * passes H'0005EDCA -- and both cursor routines take a POINTER to it and
 * move it themselves.
 */

#include "app_native.h"

/* ---- H'22A9A2: read the step the cursor is on -----------------------
 *
 * A cursor at zero or below reads nothing: it only steps forward, so the
 * pass after this one lands on step one. Otherwise the step's two floats
 * go to the caller's two out-parameters and its five commands to
 * H'04E690, and the cursor moves on.
 *
 * The two index shapes are DIFFERENT and both are reproduced as written:
 * the coordinate index is a 32-bit shift of the whole cursor, while the
 * command index sign-extends a 16-bit lane offset and adds the cursor to
 * it as a longword.
 */
void step_cursor_read(u32 cursor_at, u32 out1, u32 out2)
{
    s16 i;

    if (!((s32)REG32(cursor_at) > 0)) {
        REG32(cursor_at) = REG32(cursor_at) + 1;
        return;
    }

    REG32(out1) = REG32(0x00044E08UL + (REG32(cursor_at) << 2));
    REG32(out2) = REG32(0x00047CF4UL + (REG32(cursor_at) << 2));

    for (i = 1; i <= 5; i++) {
        const u32 lane = (u32)(s32)(s16)(u16)(0x0BBBu * (u16)(i - 1));

        REG8(0x0004E690UL + (u32)(s32)(s16)(i - 1)) =
            REG8(0x0004ABE3UL + lane + REG32(cursor_at));
    }

    REG32(cursor_at) = REG32(cursor_at) + 1;
}

/* ---- H'22AA50: shift what is left of the path down to the front ------
 *
 * Called when the runner has finished with everything before the cursor.
 * Past the end -- a cursor above H'04E69A -- the cursor goes back to one
 * and nothing moves. Otherwise the cursor steps back one, the steps from
 * there to the end are copied down to the front, the tail they came from
 * is cleared, and the cursor is set to how many steps are now left.
 *
 * The count comes from the cursor's OWN LOW WORD, read as a word two bytes
 * past the pointer, not from a separate field.
 */
void step_cursor_rewind(u32 cursor_at)
{
    s16 r0, r2, r3;
    u16 span, total;

    if (!((s32)REG32(cursor_at)
          < (s32)(s16)(u16)(REG16(0x0004E69AUL) + 1))) {
        REG32(cursor_at) = 0x00000001UL;
        return;
    }

    r2 = 0;
    REG32(cursor_at) = REG32(cursor_at) - 1;
    span = (u16)(REG16(0x0004E69AUL) - REG16(cursor_at + 2));

    for (r0 = 1; !((s16)r0 > (s16)span); r0++) {
        s16 e2;

        r2++;
        {
            const u32 to = (u32)(s32)(s16)(u16)((u16)(r2 << 2));
            const u32 from = (REG32(cursor_at) + (u32)(s32)(s16)r2) << 2;

            REG32(0x00044E08UL + to) = REG32(0x00044E08UL + from);
            REG32(0x00047CF4UL + to) = REG32(0x00047CF4UL + from);
        }
        for (e2 = 1; e2 <= 5; e2++) {
            const u16 lane = (u16)(0x0BBBu * (u16)(e2 - 1));
            const u32 to = (u32)(s32)(s16)(u16)(lane + (u16)r2);
            const u32 from = (u32)(s32)(s16)lane
                           + REG32(cursor_at) + (u32)(s32)(s16)r2;

            REG8(0x0004ABE3UL + to) = REG8(0x0004ABE3UL + from);
        }
    }

    total = REG16(0x0004E69AUL);
    for (r2 = (s16)(u16)(REG16(0x0004E69AUL) - REG16(cursor_at + 2) + 1);
         !((s16)r2 > (s16)total); r2++) {
        s16 e2;

        r3 = (s16)(r2 - 1);
        REG32(0x00044E0CUL + (u32)(s32)(s16)(u16)((u16)(r3 << 2))) = 0;
        REG32(0x00047CF8UL + (u32)(s32)(s16)(u16)((u16)(r3 << 2))) = 0;
        for (e2 = 1; e2 <= 5; e2++)
            REG8(0x0004ABE4UL
                 + (u32)(s32)(s16)(u16)((u16)(0x0BBBu * (u16)(e2 - 1))
                                        + (u16)r3)) = 0x00;
    }

    REG32(cursor_at) = (u32)(s32)(s16)REG16(0x0004E69AUL)
                     - REG32(cursor_at) + 1;
}

/* ---- H'227394: read one step out of the design ----------------------
 *
 * H'21CF70 is the reader proper: it is handed three pointers -- a word for
 * each axis at H'04E75E and H'04E760 and the five command words at
 * H'04E762 -- and answers with whether there is more to come, which is
 * kept at H'04E76C.
 *
 * The two coordinates come back as INTEGERS and are added to the running
 * position at H'04E776 and H'04E77A, so what the caller is handed is where
 * the step ends up rather than how far it moved.
 *
 * H'04E752 set means "the first record has already been read"; the reader
 * then runs at the BOTTOM of the pass instead of the top, so the record
 * that was read last time is the one turned into a step this time.
 */
void design_step_read(u32 out1, u32 out2)
{
    /* THE ORIGINAL LEAVES THESE UNINITIALISED on one path -- H'04E752 set
     * and H'21CF70 answering zero jumps straight to the test at H'2274D4,
     * which reads them. What it tests there is stack garbage. Pinned to
     * zero here, which is what a fresh stack gives; no case can decide it. */
    u32 step1 = 0, step2 = 0;
    s16 r2 = 1;
    s16 e2, e0, i;

    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) = 0x00;

    if (REG16(0x0004E752UL) != 0) {
        REG16(0x0004E76CUL) = step_next(0x0004E75EUL, 0x0004E760UL,
                                      0x0004E762UL);
        if (REG16(0x0004E76CUL) == 0)
            goto no_record;
    }

    REG16(0x0004E752UL) = 0;
    step1 = fp_from_int((u32)(s32)(s16)REG16(0x0004E75EUL));
    step2 = fp_from_int((u32)(s32)(s16)REG16(0x0004E760UL));

    /* This store is DEAD and provably so: H'04E763 is the low byte of the
     * word at H'04E762, so when that word is non-zero the loop below writes
     * the same byte to the same place, and when it is zero this writes zero
     * over the zero the clear above left. No case can tell it apart from
     * nothing, and taking it out fails none of them. It is reproduced
     * because the original does it. */
    REG8(0x0004E690UL) = REG8(0x0004E763UL);
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG16(0x0004E762UL + (u32)(s32)(s16)(u16)((u16)(i << 1))) == 0)
            continue;
        REG8(0x0004E68FUL + (u32)(s32)r2) =
            REG8(0x0004E763UL + (u32)(s32)(s16)(u16)((u16)(i << 1)));
        r2++;
    }

    if (REG16(0x0004E76CUL) == 0) {
        REG16(0x0004E75CUL) = 0x0001;
        goto place;
    }

    REG16(0x0004E76CUL) = step_next(0x0004E75EUL, 0x0004E760UL,
                                  0x0004E762UL);
    if (REG16(0x0004E76CUL) != 0) {
        REG32(0x0004E786UL) = REG32(0x0004E786UL) + 1;
        goto place;
    }

no_record:
    /* Nothing read and nowhere to go: end the design with a jump and a
     * stop, and tell the runner to start again. */
    if (step1 == 0 && step2 == 0) {
        REG8(0x0004E68FUL + (u32)(s32)r2) = 0x0B;
        r2++;
        REG8(0x0004E68FUL + (u32)(s32)r2) = 0x63;
        r2++;
        REG16(0x0004E75CUL) = 0x0001;
        goto place;
    }

    /* There is still a move to make: put the jump and the stop in the
     * first free COMMAND WORD instead, so the next pass reads them. */
    REG16(0x0004E75EUL) = 0;
    REG16(0x0004E760UL) = 0;
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG16(0x0004E762UL + (u32)(s32)(s16)(u16)((u16)(i << 1))) != 0)
            continue;
        e0 = e2;
        REG16(0x0004E760UL + (u32)(s32)(s16)(u16)((u16)(e0 << 1))) = 0x000B;
        e0++;
        REG16(0x0004E760UL + (u32)(s32)(s16)(u16)((u16)(e0 << 1))) = 0x0063;
        break;
    }

place:
    REG32(out1) = fp_add_sub(REG32(0x0004E776UL), step1);
    REG32(out2) = fp_add_sub(REG32(0x0004E77AUL), step2);
    REG32(0x0004E776UL) = REG32(out1);
    REG32(0x0004E77AUL) = REG32(out2);

    if (step1 == 0 && step2 == 0) {
        REG8(0x0004E68FUL + (u32)(s32)r2) = 0x0A;
        r2++;
    }
}

/* ---- H'21CF70 and H'21D214: the step cursor's design reader -------------
 *
 * The frame set up two sources (frame_source_select / frame_scale_setup,
 * app_frame.c): a pointer at H'044E00 with a running offset at H'021FAE,
 * and a second at H'044E04 / H'021FB2, with the selector H'021FAC saying
 * where the design lives. H'21CF70 reads the next stitch pair from the
 * first source into the two out-words the caller passes, and H'21D214
 * decodes a command pair -- H'80 followed by a code -- reading the pair
 * after it. */

/* The next pair of the design, by the selector: from the inserted-move
 * tables while H'021FC3 counts them down; through the source pointer for
 * selectors 1 and 2; two bytes through the card page pointer for 3; two
 * bytes popped from the stream otherwise. `lo`/`hi` are the two tables'
 * bases for the move form (H'FFFD6F/7F in the stitch reader, H'FFFD8F/9F in
 * the command reader), and only the command reader counts a move down
 * (`dec`) -- the stitch reader takes the same pending move again, which is
 * what the original does and what the moves cases showed. */
static void next_pair(u32 dst, u32 base, u32 lo, u32 hi, u8 dec)
{
    const u8 moves = REG8(0x00021FC3UL);

    if (moves != 0) {
        REG8(dst)     = REG8(lo + moves);
        REG8(dst + 1) = REG8(hi + moves);
        if (dec)
            REG8(0x00021FC3UL) = (u8)(moves - 1);
        return;
    }
    switch (REG8(0x00021FACUL)) {
    case 0x01: case 0x02: {
        u32 at = REG32(0x00021FAEUL);

        REG32(0x00044E08UL) = base + at;
        REG8(dst) = REG8(base + at);
        at++;
        REG32(0x00044E08UL) = base + at;
        REG8(dst + 1) = REG8(base + at);
        REG32(0x00021FAEUL) = at + 1;
        break;
    }
    case 0x03:
        REG32(0x00021FAEUL) = REG32(0x00021FAEUL) + 2;
        REG8(dst)     = card_page_locate(0, 0x0A);
        REG8(dst + 1) = card_page_locate(0, 0x0A);
        break;
    default:
        REG32(0x00021FAEUL) = REG32(0x00021FAEUL) + 2;
        REG8(dst)     = stream_pop_arm();
        REG8(dst + 1) = stream_pop_arm();
        break;
    }
}

/* H'21D214.  Decode a command pair at `pair` (H'80, code) for the step
 * cursor: an odd code (H'01-H'0F odd, H'0B included) is a colour change,
 * `*kind` = 2; an even code (H'02-H'0E even, not H'08) a jump, `*kind` =
 * 1; each then reads the pair after it into `*dx` / `*dy`, sign-extended.
 * H'80 reads the pair after it, zeroes both deltas, and makes `*kind` 3 if
 * that pair's first byte is 7. Any other code does nothing. Answers 0. The
 * odd arm alone writes the source position H'044E08 before it looks at
 * the selector (the original's three arms are three copies of the reader,
 * and only that copy has the store); with a move pending it does not. */
u8 step_command_decode(u32 pair, u32 base, u32 dx, u32 dy, u32 kind)
{
    const u8 code = REG8(pair + 1);

    switch (code) {
    case 0x01: case 0x03: case 0x05: case 0x07: case 0x09: case 0x0B:
    case 0x0D: case 0x0F:
        REG16(kind) = 2;
        if (REG8(0x00021FC3UL) == 0)
            REG32(0x00044E08UL) = base + REG32(0x00021FAEUL);
        next_pair(pair, base, 0xFFFD8FUL, 0xFFFD9FUL, 1);
        REG16(dx) = (u16)(s16)(s8)REG8(pair);
        REG16(dy) = (u16)(s16)(s8)REG8(pair + 1);
        break;
    case 0x02: case 0x04: case 0x06: case 0x0A: case 0x0C: case 0x0E:
        REG16(kind) = 1;
        next_pair(pair, base, 0xFFFD8FUL, 0xFFFD9FUL, 1);
        REG16(dx) = (u16)(s16)(s8)REG8(pair);
        REG16(dy) = (u16)(s16)(s8)REG8(pair + 1);
        break;
    case 0x80:
        next_pair(pair, base, 0xFFFD8FUL, 0xFFFD9FUL, 1);
        REG16(dx) = 0;
        REG16(dy) = 0;
        if (REG8(pair) == 0x07)
            REG16(kind) = 3;
        break;
    default:
        break;
    }
    return 0;
}

/* H'21CF70.  The next stitch for the step cursor. The five words at `rec`
 * and the two deltas are cleared; the second source's position is checked
 * against the design area's end (H'0444C8): past it the design is cut with
 * H'80 H'81 at H'1B57E past the pointer, H'FFFED4 bit 7 raised with bit 5
 * (bit 1 for selector 2), and the answer is 0. With H'028E8E bit 2 set the
 * answer is 0 too. Otherwise the offset scaled by the H'021FBA factor
 * becomes the progress byte H'FFFEF2, the boot ROM is polled, and the next
 * pair is read into H'021FB6/B7: a plain pair is the two deltas,
 * sign-extended, answer 1; H'80 H'81 and H'80 H'88 answer 0; any other
 * H'80 pair goes to the command decoder, its answer to H'020002, and the
 * answer is 1. */
u16 step_next(u32 dx, u32 dy, u32 rec)
{
    u32 pos;

    REG16(rec)     = 0;
    REG16(rec + 2) = 0;
    REG16(rec + 4) = 0;
    REG16(rec + 6) = 0;
    REG16(rec + 8) = 0;
    REG16(dx) = 0;
    REG16(dy) = 0;
    pos = REG32(0x00044E04UL) + REG32(0x00021FB2UL);
    REG32(0x00044E08UL) = pos;
    if (pos > 0x000444C8UL) {
        REG16(0xFFFED4UL) |= 0x0080;
        REG16(0xFFFED4UL) |= (REG8(0x00021FACUL) == 0x02) ? 0x0002 : 0x0020;
        pos = REG32(0x00044E04UL) + 0x0001B57EUL;
        REG32(0x00044E08UL) = pos;
        REG8(pos) = 0x80;
        REG32(0x00044E08UL) = pos + 1;
        REG8(pos + 1) = 0x81;
        return 0;
    }
    if (REG8(0x00028E8EUL) & 0x04)
        return 0;
    REG8(0xFFFEF2UL) = (u8)fp_to_int(fp_multiply(fp_from_uint(REG32(0x00021FAEUL)),
                                                 REG32(0x00021FBAUL)));
    nat0(0x20022AUL);
    next_pair(0x00021FB6UL, REG32(0x00044E00UL), 0xFFFD6FUL, 0xFFFD7FUL, 0);
    if (REG8(0x00021FB6UL) != 0x80) {
        REG16(dx) = (u16)(s16)(s8)REG8(0x00021FB6UL);
        REG16(dy) = (u16)(s16)(s8)REG8(0x00021FB7UL);
        return 1;
    }
    if (REG8(0x00021FB7UL) == 0x81 || REG8(0x00021FB7UL) == 0x88)
        return 0;
    REG8(0x00020002UL) = step_command_decode(0x00021FB6UL, REG32(0x00044E00UL),
                                             dx, dy, rec);
    return 1;
}
