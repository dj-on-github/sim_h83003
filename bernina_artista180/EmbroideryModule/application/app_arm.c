/* The hub's fourth arm: the one that walks a whole design's plan.
 *
 *   H'220BB0  plan_arm     picks between the two below on H'04E69E
 *   H'22B854  plan_sweep   walks the cursor forward, watching the angles
 *   H'21EE46  plan_blocks  walks the design list, grouping what is close
 *
 * `plan_arm` is forty-three instructions and does nothing but choose. With
 * H'04E69E set it calls `plan_sweep` and then, if H'04E6A6 came back clear,
 * raises H'05ECF6 and hands the step count to H'22952A; with H'04E69E clear
 * it calls H'21EE46 instead. Both arms get the same three things: the word
 * count the caller points at, a scratch word of `plan_arm`'s own, and the
 * caller's answer word.
 *
 * ONE THING IN plan_sweep IS NOT WELL-FORMED and is reproduced rather
 * than tidied: its per-pass counters live in a frame array indexed by the
 * pass cursor, and the array runs into the rest of the frame. It is set
 * out where it happens.
 *
 * What the three drive is still the original's and is reached natively:
 * H'22180A and H'22C32C under the sweep, H'21F682 and H'21E7EA under
 * plan_blocks. They are the next thing under here.
 */

#include "app_native.h"

#define CURSOR_PASS   0x0005BE02UL
#define CURSOR_BLOCK  0x0005BE04UL

/* The two pass numbers, which the original keeps in frame words rather
 * than as constants: H'1C holds one and H'06 holds two, and neither is
 * ever written again. */
#define PASS_A  1
#define PASS_B  2

/* The original builds every table index as a SIGNED WORD and then sign
 * extends it, so an index big enough to overflow sixteen bits wraps rather
 * than running off the top. */
static u32 ix16(u16 v)
{
    return (u32)(s32)(s16)v;
}

/* ---- H'22B854: the sweep -------------------------------------------- */

void plan_sweep(u16 start, u32 count_at, u32 spare_at, u32 flag_at)
{
    /* The frame, named by the offsets the listing uses. `cnt` is the array
     * at H'00: the original indexes it by the PASS CURSOR, one-based, and
     * entries three and up are the rest of the frame -- H'04, H'06 and the
     * two floats. Only one and two are ever reached, because the cursor is
     * set to two before the loop and `cursor_advance` only ever flips it
     * between one and two, but the array itself has no bound. */
    u16 cnt[PASS_B + 1];
    u16 w04, w10, w12, w14, w1A, w1E, w20, w22, w24, w26, w2A, w2C;
    u32 f08, f0C, f16;
    u16 ix, jx, phase;
    u16 table_a;

    w14 = 0;
    REG16(0x0004E6A6UL) = 0;
    w2C = REG16(CURSOR_PASS);
    w2A = REG16(CURSOR_BLOCK);
    w10 = 0;
    ix = 0;
    REG16(0x0005ED64UL) = 0x0001;
    phase = 0;
    jx = 0;
    w1A = 0;
    w20 = 0;
    w22 = 0;
    w04 = 0;
    w12 = 0;
    w1E = 0;
    cnt[PASS_A] = 0;
    cnt[PASS_B] = 0;
    f0C = 0;
    f08 = 0;
    f16 = 0;

    /* Half the step count, and the six per-block scales back to 1.0. */
    w1E = (u16)((s32)(s16)REG16(count_at) / 2);
    w10 = 1;
    REG16(0x00059EBEUL) = 0;
    REG16(0x00059EC0UL) = 0;
    w24 = 0;
    ix = start;
    {
        u16 k;

        for (k = 1; !((s16)k > 6); k = (u16)(k + 1))
            REG32(0x0005ED28UL + ix16((u16)((u16)(k - 1) << 2))) =
                0x3F800000UL;
    }
    REG16(0x0005ED40UL) = 0x0001;
    REG16(0x0005ED42UL) = 0x0001;
    REG16(0x0005ED5CUL) = 0;
    REG16(0x0005ED5EUL) = 0;

    /* The two ratios everything below is decided on: each pass's entry in
     * the table at H'058748 over the step count, as floats. */
    table_a = REG16(0x00058748UL + ix16((u16)(PASS_A << 1)));
    {
        const u32 num = fp_from_int((u32)(s32)(s16)table_a);
        const u32 den = fp_from_int((u32)(s32)(s16)REG16(count_at));

        f0C = fp_divide(num, den);
    }
    /* H'22B9A8 keeps the table word for the test below. It is written
     * with a PUSH still in flight -- `MOV.W R5,@(H'2A:16,ER7)` with the
     * stack four bytes lower than the rest of the frame reads -- so it
     * lands at H'26, not at H'2A. R5 is still the table word here because
     * H'200964 saves and restores R4 and never touches R5. */
    w26 = table_a;
    {
        const u32 num =
            fp_from_int((u32)(s32)(s16)REG16(0x00058748UL +
                                             ix16((u16)(PASS_B << 1))));
        const u32 den = fp_from_int((u32)(s32)(s16)REG16(count_at));

        f08 = fp_divide(num, den);
    }

    /* Neither pass has any steps of its own: there is nothing to sweep. */
    if (w26 == 0 &&
        REG16(0x00058748UL + ix16((u16)(PASS_B << 1))) == 0) {
        phase = 1;
        goto finish;
    }

    if (fp_cmp(f0C, REG32(0x0005EE36UL)) > 0 &&
        fp_cmp(f08, REG32(0x0005EE36UL)) > 0) {
        phase = 4;
        goto finish;
    }

    if (fp_cmp(f0C, REG32(0x0005EE3AUL)) > 0 ||
        fp_cmp(f08, REG32(0x0005EE3AUL)) > 0)
        goto narrow;

    /* ---- the sweep: one step at a time, watching the closing angle --- */
    jx = ix;
    REG16(CURSOR_PASS) = PASS_B;
    REG16(CURSOR_BLOCK) = 0;
    cnt[PASS_A] = 0;
    cnt[PASS_B] = 0;

step:
    jx = (u16)(jx + 1);
    if (!((s16)REG16(count_at) >= (s16)jx))
        goto tally;

    cursor_advance(1, CURSOR_PASS, CURSOR_BLOCK, flag_at);

    REG32(0x0004E73AUL + ix16((u16)(REG16(CURSOR_PASS) << 2))) =
        REG32(0x00059EB6UL +
              ix16((u16)((u16)(REG16(CURSOR_BLOCK) << 3) +
                         (u16)(REG16(CURSOR_PASS) << 2))));

    if (REG16(0x000577A4UL +
              ix16((u16)((u16)(REG16(CURSOR_BLOCK) << 2) +
                         (u16)(REG16(CURSOR_PASS) << 1)))) != 0) {
        const u16 p = REG16(CURSOR_PASS);

        cnt[p] = (u16)(cnt[p] + 1);
        goto step;
    }

    if ((s16)(u16)(jx - ix) < 3)
        goto step;

    if (fp_cmp(REG32(0x0005BDFEUL +
                     ix16((u16)((u16)(REG16(CURSOR_BLOCK) << 3) +
                                (u16)(REG16(CURSOR_PASS) << 2)))),
               REG32(0x0004E7D2UL)) > 0)
        goto step;

    f16 = REG32(0x0005BDFEUL +
                ix16((u16)((u16)(REG16(CURSOR_BLOCK) << 3) +
                           (u16)(REG16(CURSOR_PASS) << 2)))) & 0x7FFFFFFFUL;
    if (fp_cmp(f16, REG32(0x0005EE3EUL)) < 0)
        goto tally;
    if (fp_cmp(fp_subtract(REG32(0x0004E7D2UL), REG32(0x0005EE3EUL)), f16) >= 0)
        goto narrow;
    goto tally;

    /* ---- the run is settled: hand it over ---------------------------- */
tally:
    phase = 2;
    if (!((s16)REG16(count_at) > (s16)jx)) {
        jx = REG16(count_at);
        REG16(0x0005ED62UL) = 0x0001;
    } else {
        REG16(0x0005ED62UL) = 0;
    }

    if ((s16)REG16(count_at) > (s16)jx) {
        const u16 span = (u16)(jx - ix);
        const u16 halves = (u16)((s32)(s16)span / (s16)phase);

        /* An odd run is left alone; an even one gives its last step back. */
        if ((u16)(halves << 1) == span) {
            cursor_advance(0xFFFF, CURSOR_PASS, CURSOR_BLOCK, flag_at);
            REG32(0x0004E73AUL + ix16((u16)(REG16(CURSOR_PASS) << 2))) =
                REG32(0x00059EB6UL +
                      ix16((u16)((u16)(REG16(CURSOR_BLOCK) << 3) +
                                 (u16)(REG16(CURSOR_PASS) << 2))));
            jx = (u16)(jx - 1);
        }
    }

    w1A = jx;
    w20 = REG16(CURSOR_BLOCK);
    w22 = REG16(CURSOR_PASS);
    {
        const u32 args[4] = { (u32)&w1A, spare_at, (u32)&w14, flag_at };

        nat_stk4lw(0x0022180AUL, args, 0, ix);
    }
    if (!((s16)REG16(count_at) > (s16)jx))
        goto done;

    REG16(CURSOR_BLOCK) = w20;
    REG16(CURSOR_PASS) = w22;
    ix = (u16)(w1A + 1);
    w10 = REG16(CURSOR_BLOCK);
    cnt[PASS_A] = 0;
    cnt[PASS_B] = 0;
    goto step;

    /* ---- the narrow arm: H'22C32C decides, and can ask to go again --- */
narrow:
    {
        const u32 args[5] = { f0C, f08, (u32)&w04, (u32)&w12, count_at };

        nat_stkw5l(0x0022C32CUL, w1E, args, (u32)&w10);
    }
    if ((s16)w12 < 0) {
        phase = 4;
        goto finish;
    }
    if (w12 == 2)
        w24 = 0x0001;
    phase = 3;
    if (w12 == phase) {
        REG16(0x0005ED62UL) = 0;
        {
            const u32 args[4] = { (u32)&w04, spare_at, (u32)&w14, flag_at };

            nat_stk4lw(0x0022180AUL, args, 0, ix);
        }
        REG16(0x00059EBEUL) = 0;
        REG16(0x00059EC0UL) = 0;
        ix = (u16)(w04 + 1);
        w10 = (u16)((s32)(s16)w04 / 2);
        goto narrow;
    }
    if (w24 == 0)
        goto finish;

    REG16(0x0005ED62UL) = 0;
    {
        const u32 args[4] = { (u32)&w04, spare_at, (u32)&w14, flag_at };

        nat_stk4lw(0x0022180AUL, args, 0, ix);
    }
    REG16(0x00059EBEUL) = 0;
    REG16(0x00059EC0UL) = 0;
    ix = (u16)(w04 + 1);
    phase = 4;

finish:
    REG16(0x0005ED62UL) = 0x0001;
    {
        const u32 args[4] = { count_at, spare_at, (u32)&w14, flag_at };

        nat_stk4lw(0x0022180AUL, args, 0, ix);
    }

done:
    /* H'22BE9C clears the phase and nothing reads it again; it is in E0,
     * which the epilogue pops back. Kept as a store to nowhere. */
    phase = 0;
    (void)phase;
    if (REG16(0x0004E6A6UL) == 0) {
        REG16(CURSOR_PASS) = w2C;
        REG16(CURSOR_BLOCK) = w2A;
    }
}

/* ---- H'220BB0: which arm ---------------------------------------------
 *
 * Forty-three instructions, and all of them are the choice. Both arms get
 * the same three things -- the caller's step count, a scratch word, and
 * the caller's answer word -- but they take them differently: the sweep
 * gets the scratch word's ADDRESS and the other word's VALUE, and
 * H'21EE46 gets the other word's ADDRESS. The two words are adjacent in
 * the original's frame and are set to one and zero on the way in.
 */
void plan_arm(u32 count_at, u32 flag_at)
{
    u16 one = 0x0001;
    u16 zero = 0;

    REG16(flag_at) = 0;

    if (REG16(0x0004E69EUL) != 0) {
        plan_sweep(one, count_at, (u32)&zero, flag_at);
        if (REG16(0x0004E6A6UL) == 0) {
            REG16(0x0005ECF6UL) = 0x0001;
            nat_a(0x0022952AUL, REG16(count_at));
        }
    } else {
        plan_blocks((u32)&one, count_at, flag_at);
    }
}

/* ---- H'21EE46: the other arm -----------------------------------------
 *
 * Where the sweep walks one design's plan a step at a time, this walks the
 * DESIGN LIST: H'05BE08 is the design index, H'05ECEA the last one, and
 * the two tables at H'05DD44/H'05DD46/H'05DD48 hold each design's first
 * and last step in each of the two passes. It groups neighbouring designs
 * that are close enough together, hands each group to H'21E7EA, and drops
 * into `plan_sweep` for the one design that is not part of a group.
 *
 * The two it drives -- H'21F682 and H'21E7EA -- are still the original's.
 *
 * `R2` is the pass this is working in: one means the second table
 * (H'05DD48) and zero the first (H'05DD46). It starts at one and is
 * cleared the moment a design's entry in the second table is not positive,
 * which is what makes a one-pass design list run through the H'05DD46 arms
 * everywhere below.
 */
void plan_blocks(u32 start_at, u32 count_at, u32 flag_at)
{
    u16 w00, w02, w04, w06, w08, w0A, w10, w12;
    u32 f0C, f14, f18, i1C, i20;
    u16 r0, r1, r2, r3, e0, e1, e2, e3;

    e0 = 0;
    e1 = 0;
    w00 = 0;
    w0A = 0;
    w08 = 0;
    w12 = 0;
    w10 = 0;
    r0 = 0;
    r1 = 0;
    w02 = 0;
    f0C = 0;
    f18 = 0x41000000UL;              /* 8.0, the upper gap bound */
    w06 = REG16(start_at);
    e3 = (u16)((s32)(s16)(u16)(w06 + 1) / 2);
    w04 = e3;
    REG16(0x0005ED26UL) = 0;
    r2 = 1;
    r3 = 0;

    f14 = 0;
    nat_stkll(0x0021F682UL, count_at, flag_at, REG16(start_at));
    f14 = REG32(0x0005ED04UL);

design:
    e2 = 0;
    REG16(0x0005BE08UL) = (u16)(w04 - 1);
    REG16(0x0005ECF4UL) = 0x0001;

step:
    REG16(0x0005BE08UL) = (u16)(REG16(0x0005BE08UL) + 1);
    if (REG16(0x0005BE08UL) == REG16(0x0005ECEAUL)) {
        if (!((s16)REG16(0x0005DD48UL +
                         ix16((u16)(REG16(0x0005BE08UL) << 2))) > 0))
            r2 = 0;
    }

    if ((s16)REG16(0x0005BE08UL) > (s16)REG16(0x0005ECEAUL)) {
        /* Past the end of the list: hand what is left over and leave. */
        REG16(0x0005ED00UL) = 0;
        if (REG16(0x0005ED02UL) != 0)
            REG16(0x0005ED00UL) = 0x0001;
        nat_stkllll(0x0021E7EAUL, count_at, (u32)&w04, 0x0005ECEAUL,
                    flag_at, (u32)&w06);
        return;
    }

    plan_index(REG16(0x0005DD46UL +
                     ix16((u16)(REG16(0x0005BE08UL) << 2))),
               (u32)&w0A, (u32)&w12);
    REG32(0x0004E73AUL + ix16((u16)(w0A << 2))) =
        REG32(0x00059EB6UL + ix16((u16)((u16)(w12 << 3) + (u16)(w0A << 2))));

    if (r2 != 0) {
        plan_index(REG16(0x0005DD48UL +
                         ix16((u16)(REG16(0x0005BE08UL) << 2))),
                   (u32)&w08, (u32)&w10);
        REG32(0x0004E73AUL + ix16((u16)(w08 << 2))) =
            REG32(0x00059EB6UL +
                  ix16((u16)((u16)(w10 << 3) + (u16)(w08 << 2))));

        /* How far the two passes' ends are apart. */
        i1C = ix16((u16)((u16)(w10 << 3) + (u16)(w08 << 2)));
        i20 = ix16((u16)((u16)(w12 << 3) + (u16)(w0A << 2)));
        step_length(REG32(0x0004EAFAUL + i20), REG32(0x00050A3AUL + i20),
                    REG32(0x0004EAFAUL + i1C), REG32(0x00050A3AUL + i1C),
                    (u32)&f0C);
    }

    if ((s16)REG16(0x0005BE08UL) > 1) {
        e0 = (u16)(REG16(0x0005DD46UL +
                         ix16((u16)(REG16(0x0005BE08UL) << 2))) -
                   REG16(0x0005DD44UL +
                         ix16((u16)(REG16(0x0005BE08UL) << 2))));
    } else {
        e0 = 0;
    }
    if (r2 != 0)
        e1 = (u16)(REG16(0x0005DD48UL +
                         ix16((u16)(REG16(0x0005BE08UL) << 2))) -
                   REG16(0x0005DD46UL +
                         ix16((u16)(REG16(0x0005BE08UL) << 2))));

    r3 = 0;
    if (!((s16)e0 > 1) && !((s16)e1 > 1))
        r3 = 0x0001;

    if (!(fp_cmp(f0C, f14) > 0) && fp_cmp(f0C, f18) <= 0)
        goto not_grouped;
    if (r3 == 0)
        goto not_grouped;

    /* A group: walk on while the designs stay short and close. */
    r0 = (u16)(REG16(0x0005BE08UL) - 1);
    for (;;) {
        REG16(0x0005BE08UL) = (u16)(REG16(0x0005BE08UL) + 1);
        if ((s16)REG16(0x0005BE08UL) > (s16)REG16(0x0005ECEAUL))
            break;
        if (r2 == 0)
            break;
        if ((s16)(u16)(REG16(0x0005DD46UL +
                             ix16((u16)(REG16(0x0005BE08UL) << 2))) -
                       REG16(0x0005DD44UL +
                             ix16((u16)(REG16(0x0005BE08UL) << 2)))) > 1)
            break;
        if ((s16)(u16)(REG16(0x0005DD48UL +
                             ix16((u16)(REG16(0x0005BE08UL) << 2))) -
                       REG16(0x0005DD46UL +
                             ix16((u16)(REG16(0x0005BE08UL) << 2)))) > 1)
            break;
    }

    r1 = (u16)(REG16(0x0005BE08UL) - 1);
    if (!((s16)e2 > 0))
        r0 = w04;
    w02 = r0;
    if ((s16)r0 > (s16)e3) {
        w00 = REG16((r2 != 0 ? 0x0005DD48UL : 0x0005DD46UL) +
                    ix16((u16)(r0 << 2)));
        if (!((s16)w00 > 0))
            w00 = REG16(count_at);

        if ((s16)w04 > (s16)w02)
            return;

        REG16(0x0005ED00UL) = 0x0001;
        nat_stkllll(0x0021E7EAUL, (u32)&w00, (u32)&w04, (u32)&w02,
                    flag_at, (u32)&w06);
        REG16(0x0005ECF4UL) = 0x0001;
        e2 = 0;
        w04 = (u16)(w02 + 1);
        w06 = (u16)(w00 + 1);
    }

    if (!((s16)(u16)(r1 - r0) > 2)) {
        e2 = (u16)(e2 + 1);
        goto step;
    }

    REG16(0x0005ED26UL) = 0x0001;
    REG16(0x0005BE08UL) = w04;
    w02 = r1;
    w00 = REG16((r2 != 0 ? 0x0005DD48UL : 0x0005DD46UL) +
                ix16((u16)(r1 << 2)));
    if (!((s16)w00 > 0))
        w00 = REG16(count_at);

    plan_sweep(w06, (u32)&w00, 0x0005BE08UL, flag_at);
    REG16(0x0005ECF4UL) = 0x0001;
    REG16(0x0005ED26UL) = 0;
    goto next;

not_grouped:
    if ((s16)e0 > 1 || (s16)e1 > 1)
        e2 = (u16)(e2 + 1);
    goto step;

next:
    w04 = (u16)(w02 + 1);
    REG16(0x0005BE08UL) = w04;
    w06 = (u16)(w00 + 1);
    if ((s16)REG16(0x0005BE08UL) >= (s16)REG16(0x0005ECEAUL))
        return;
    goto design;
}
