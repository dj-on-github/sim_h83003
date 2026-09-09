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
        REG16(0x0004E76CUL) = nat_stkll_rw(0x21CF70UL, 0x0004E760UL,
                                           0x0004E762UL, 0x0004E75EUL);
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

    REG16(0x0004E76CUL) = nat_stkll_rw(0x21CF70UL, 0x0004E760UL,
                                       0x0004E762UL, 0x0004E75EUL);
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
