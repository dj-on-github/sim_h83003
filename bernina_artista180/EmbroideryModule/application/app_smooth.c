/* H'224398, the path smoother, rebuilt in C.
 *
 * The hub calls this first thing in every colour block. It looks ahead
 * along the plan, compares each step's direction and length against its
 * neighbours', and decides whether a corner is gentle enough to run
 * through, tight enough to round off, or so tight the plan has to be cut
 * and restarted there.
 *
 * Its answer is the hub's own three-word block: H'FFFF into the first word
 * means "cut here", and the pass flags at H'04E6A4, H'04E7B8 and H'04E6F6
 * carry the rest.
 *
 *   argument   ER6  the cursor the hub started this pass on
 *              +4   the hub's three-word block
 *
 * THE FRAME IS 118 BYTES and thirty-seven slots of it are live, which is
 * why they are addressed through one array here rather than declared as
 * locals: H'2281F6 and the two geometry arms are handed POINTERS into it,
 * so the layout has to be the original's, not the compiler's.
 *
 * H'2281F6 turns a plan index into the (block, pass) pair the six tables
 * are addressed by -- pass = n mod 2 (or 2 when that is zero), block =
 * (n+1)/2 -- and it writes the two halves through SEPARATE pointers, which
 * is why the same `(block << 3) + (pass << 2)` index appears against four
 * different pairs of frame offsets.
 *
 * Still original, reached natively: only H'2010AC, the double compare.
 * H'229790, the corner emitter, is curve_emit in app_curve.c; H'223B32,
 * H'220A14, H'2281F6, H'22F268 and H'2276EE are rebuilt next door in
 * app_geom.c, and H'21E404 in app_angle.c.
 */

#include "app_native.h"

/* The three doubles the eleven H'2010AC comparisons test against. */
static const u32 D_ONE[2]   = { 0x3FF00000UL, 0x00000000UL };   /* 1.0   */
static const u32 D_TWENTY[2] = { 0x3FA99999UL, 0x9999999AUL };  /* 0.05  */
static const u32 D_MILLI[2] = { 0x3F50624DUL, 0xD2F1A9FCUL };   /* 0.001 */

/* `(block << 3) + (pass << 2)`, in SIXTEEN bits and then sign-extended --
 * eight bytes per block and four per pass within it. The two halves are
 * given as separate addresses because H'2281F6 writes them that way. */
static u32 ix_at(u32 block_at, u32 pass_at)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)REG16(block_at) << 3)
                                + (u16)((u16)REG16(pass_at) << 2));
}

/* The hub's own index, off H'05BE04 and H'05BE02. */
static u32 blk_ix(void)
{
    return ix_at(0x0005BE04UL, 0x0005BE02UL);
}

/* Widen |v| to a double and ask H'2010AC for the BLE. */
static int abs_le(u32 v, const u32 *k)
{
    u32 d[2];

    d_from_float(d, v & 0x7FFFFFFFUL);
    return nat_dcmp_le((u32)d, (u32)k);
}

static int abs_ge(u32 v, const u32 *k)
{
    u32 d[2];

    d_from_float(d, v & 0x7FFFFFFFUL);
    return nat_dcmp_ge((u32)d, (u32)k);
}

/* An angle brought back into -3pi/2 .. 3pi/2 by a whole turn either way.
 * H'4096B852 is 4.71 and H'04E7D2 is 2*pi. */
static u32 wrap_turn(u32 a)
{
    if ((s32)a > (s32)0x4096B852UL)
        a = fp_subtract(a, REG32(0x0004E7D2UL));
    if (!fp_le(0xC096B852UL, a))
        a = fp_add_sub(a, REG32(0x0004E7D2UL));
    return a;
}

void path_smooth(u32 start, u32 blk)
{
    u16 frame[59];                 /* the original's 118 bytes, exactly */
    const u32 f = (u32)frame;
    s16 r1, e1, e2, i;

    REG32(f + 0x70) = REG32(0x0005EDCAUL);
    REG16(f + 0x2C) = 0;
    REG16(f + 0x2A) = 0;
    block_reset();

    if ((s32)REG32(0x0005ECECUL) >= (s32)0x46EA6000UL) {
        REG16(0x0005ECF6UL) = 0;
        REG32(0x0004E6DAUL) = 0;
        REG32(0x0004E6DEUL) = 0;
    } else {
        REG32(0x0004EAFAUL + blk_ix()) =
            fp_divide(REG32(0x0005ECECUL), REG32(0x0005EEB4UL));
        REG32(0x00050A3AUL + blk_ix()) =
            fp_divide(REG32(0x0005ECF0UL), REG32(0x0005EEB8UL));
        {
            const u32 k = blk_ix();
            REG32(0x0004E6DAUL) = REG32(0x0004EAFAUL + k);
            REG32(0x0004E6DEUL) = REG32(0x00050A3AUL + k);
        }
        cursor_advance(1, 0x0005BE02UL, 0x0005BE04UL, blk);
        REG16(0x0004E6D8UL) = (u16)(REG16(0x0004E6D8UL) + 1);
        REG16(0x0004E73AUL) = (u16)(REG16(0x0004E73AUL) + 1);
    }

next_step:                                              /* H'22450C */
    if (REG16(0x0004E6A4UL) != 0) {
        if (!((s32)(s16)REG16(0x0004E69AUL) >= (s32)REG32(0x0005EDCAUL)))
            goto give_up;
    } else {
        if (!((s32)REG32(0x0005EDCAUL) <= (s32)start))
            goto give_up;
    }

    if (REG16(f + 0x2C) != 0) {
        REG16(f + 0x2A) = 0x0001;
        goto look_ahead_init;                           /* H'224834 */
    }

    step_cursor_read(0x0005EDCAUL, 0x0004E6EAUL, 0x0004E6EEUL);
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        REG8(0x0004E695UL + (u32)(s32)i) = REG8(0x0004E690UL + (u32)(s32)i);
    }

    if (REG8(0x0004E690UL) != 0) {
        for (e2 = 1; e2 <= 5; e2++)
            if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) == 0x63)
                goto give_up;

        if (REG16(0x0004E6A4UL) != 0) {
            /* Mid-smoothing an end-of-design marker on its own is passed
             * over; a stitch is passed over; anything else stops. */
            if (REG8(0x0004E690UL) == 0x0A && REG8(0x0004E691UL) == 0)
                goto next_step;
            for (e2 = 1; e2 <= 5; e2++) {
                i = (s16)(e2 - 1);
                if (REG8(0x0004E690UL + (u32)(s32)i) == 0x01)
                    goto next_step;
                if (REG8(0x0004E690UL + (u32)(s32)i) != 0)
                    goto give_up;
            }
        }
        for (e2 = 1; e2 <= 5; e2++)
            if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) != 0)
                goto next_step;
    }

    /* H'22464C: the step is plain, so it goes into the tables. */
    REG32(0x0004EAFAUL + blk_ix()) = REG32(0x0004E6EAUL);
    REG32(0x00050A3AUL + blk_ix()) = REG32(0x0004E6EEUL);
    REG16(0x0004E6D8UL) = (u16)(REG16(0x0004E6D8UL) + 1);
    {
        const u16 n = (u16)(REG16(0x0004E73AUL) + 1);
        const u16 limit = REG16(0x0004E72CUL);

        REG16(0x0004E73AUL) = n;
        if (!((s16)n < (s16)limit)) {
            step_length(REG32(0x0004E6DAUL), REG32(0x0004E6DEUL),
                        REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                        blk_ix() + 0x00059EB6UL);
            step_angle(REG32(0x0004E6DAUL), REG32(0x0004E6DEUL),
                       REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                       blk_ix() + 0x0005297AUL);
        }
    }

    REG32(0x0004E6DAUL) = REG32(0x0004E6EAUL);
    REG32(0x0004E6DEUL) = REG32(0x0004E6EEUL);
    cursor_advance(1, 0x0005BE02UL, 0x0005BE04UL, blk);

    if (!((s32)(s16)REG16(0x0004E69AUL) >= (s32)REG32(0x0005EDCAUL)))
        goto give_up;
    if ((s16)REG16(0x0005BE04UL) > 0x03E8)
        goto give_up;

    REG16(blk) = 0;
    if (REG16(0x0004E6A4UL) != 0)
        goto finish_corner;                             /* H'225346 */

    /* Fewer than six steps and there is nothing to look along yet; more
     * than twelve and the run is too long to smooth. */
    if (!((s16)REG16(0x0004E6D8UL) >= 6))
        goto next_step;
    if ((s16)REG16(0x0004E6D8UL) > 0x000C)
        goto give_up;

    REG16(f + 0x2C) = 0;
    REG16(f + 0x2A) = 0;
    REG16(f + 0x24) = 0;

look_ahead_init:                                        /* H'224834 */
    for (e2 = 1; e2 <= 4; e2++) {
        const u32 k = (u32)(s32)(s16)(u16)((u16)((u16)(e2 - 1) << 2));

        REG32(0x0004E78CUL + k) = 0;
        REG32(0x0004E79CUL + k) = 0;
    }

    REG16(f + 0x48) = REG16(0x0004E6D8UL);
    REG32(f + 0x10) = 0;
    REG16(f + 0x74) = 0;
    REG16(f + 0x52) = 0;
    REG16(0x0004E7B8UL) = 0;

    REG32(f + 0x2E) = 0;
    REG32(f + 0x32) = 0;
    REG32(f + 0x60) = 0;
    REG32(f + 0x64) = 0;
    REG32(f + 0x00) = 0;
    REG32(f + 0x08) = 0;
    REG32(f + 0x0C) = 0;
    REG32(f + 0x40) = 0;
    REG32(f + 0x26) = 0;
    REG32(f + 0x1C) = 0;
    REG32(f + 0x20) = 0;
    REG32(f + 0x14) = 0;
    REG32(f + 0x18) = 0;
    REG32(f + 0x3C) = 0;
    REG32(f + 0x38) = 0;

    REG32(0x0004E78CUL) = REG32(0x0004E7ACUL);
    REG32(0x0004E79CUL) = REG32(0x0004E7B0UL);

    r1 = 1;
    e1 = 1;
    REG16(f + 0x36) = 0x0001;

look_ahead:                                             /* H'224912 */
    if (!((s16)r1 <= (s16)REG16(f + 0x48)))
        goto next_step;

    plan_index((u16)r1, f + 0x06, f + 0x04);

    if (e1 == 1) {
        REG32(0x0004E790UL) = REG32(0x0004EAFAUL + ix_at(f + 0x04, f + 0x06));
        REG32(0x0004E7A0UL) = REG32(0x00050A3AUL + ix_at(f + 0x04, f + 0x06));
    }

    if (e1 == 2) {
        if (REG16(f + 0x2A) == 0) {
            /* H'224B7A: the second point's direction, straight out of the
             * table rather than recomputed. */
            REG32(f + 0x10) = REG32(0x0005297AUL + ix_at(f + 0x04, f + 0x06));
        } else {
            plan_index((u32)(u16)(r1 - 1), f + 0x50, f + 0x4C);
            plan_index((u32)(u16)(r1 + 1), f + 0x4E, f + 0x4A);

            /* The step before and the step after have to differ by at
             * least a thousandth on ONE of the two axes, or there is no
             * direction to take. */
            if (!abs_ge(fp_subtract(
                            REG32(0x0004EAFAUL + ix_at(f + 0x4C, f + 0x50)),
                            REG32(0x0004EAFAUL + ix_at(f + 0x4A, f + 0x4E))),
                        D_MILLI)
                && !abs_ge(fp_subtract(
                               REG32(0x00050A3AUL + ix_at(f + 0x4C, f + 0x50)),
                               REG32(0x00050A3AUL + ix_at(f + 0x4A, f + 0x4E))),
                           D_MILLI))
                goto give_up;

            {
                const u32 a = ix_at(f + 0x4C, f + 0x50);
                const u32 b = ix_at(f + 0x4A, f + 0x4E);

                step_angle(REG32(0x0004EAFAUL + a), REG32(0x00050A3AUL + a),
                           REG32(0x0004EAFAUL + b), REG32(0x00050A3AUL + b),
                           f + 0x10);
            }
            REG16(f + 0x2C) = 0;
        }
    }

    r1++;
    e1++;

    /* Three tests in a row that say "this step is still going the same way
     * as the run so far": the direction within H'05EE66, and each axis
     * within H'05EE6A. */
    if (fp_le(REG32(0x0005EE66UL),
              fp_subtract(REG32(f + 0x2E),
                          REG32(0x00059EB6UL + ix_at(f + 0x04, f + 0x06)))
              & 0x7FFFFFFFUL))
        goto carry_on;
    if (!fp_le(fp_subtract(REG32(f + 0x1C),
                           REG32(0x0004EAFAUL + ix_at(f + 0x04, f + 0x06)))
               & 0x7FFFFFFFUL,
               REG32(0x0005EE6AUL)))
        goto carry_on;
    if (!fp_le(fp_subtract(REG32(f + 0x14),
                           REG32(0x00050A3AUL + ix_at(f + 0x04, f + 0x06)))
               & 0x7FFFFFFFUL,
               REG32(0x0005EE6AUL)))
        goto carry_on;

    if ((s16)r1 > (s16)REG16(f + 0x48))
        goto next_step;

    REG32(f + 0x00) = wrap_turn(fp_subtract(REG32(f + 0x0C), REG32(f + 0x10)));

    if (e1 != 5) {
        if (REG16(f + 0x2A) == 0) {
            if (e1 == 4)
                REG16(f + 0x2C) = 0x0001;
        } else if (e1 == 4) {
            goto corner_found;                          /* H'224D86 */
        }

        /* H'224CE6: start the look-ahead again one step further on. */
        e1 = 1;
        {
            const u16 n = (u16)(REG16(f + 0x36) + 1);

            REG16(f + 0x36) = n;
            if (!((s16)n < 3))
                goto next_step;
            r1 = (s16)n;
        }
        plan_index((u32)(u16)(r1 - 1), f + 0x06, f + 0x04);
        {
            const u32 k = ix_at(f + 0x04, f + 0x06);

            REG32(0x0004E78CUL) = REG32(0x0004EAFAUL + k);
            REG32(0x0004E79CUL) = REG32(0x00050A3AUL + k);
        }
        REG32(f + 0x2E) = 0;
        REG32(f + 0x0C) = 0;
        REG32(f + 0x1C) = 0;
        REG32(f + 0x14) = 0;
        REG32(f + 0x20) = 0;
        REG32(f + 0x18) = 0;
        goto look_ahead;
    }

corner_found:                                           /* H'224D86 */
    if (!abs_le(REG32(f + 0x00), D_ONE))
        goto next_step;

    plan_index((u16)r1, f + 0x06, f + 0x04);
    r1++;
    e1++;

    REG32(f + 0x08) =
        wrap_turn(fp_subtract(REG32(0x0005297AUL + ix_at(f + 0x04, f + 0x06)),
                              REG32(f + 0x10)));

    if (!abs_le(REG32(f + 0x08), D_ONE))
        goto next_step;
    if (!abs_le(fp_add_sub(REG32(f + 0x00), REG32(f + 0x08)), D_ONE))
        goto next_step;

    /* The two turns have to go OPPOSITE ways -- that is what makes it a
     * corner rather than a curve. */
    if ((s32)REG32(f + 0x00) < 0) {
        if (!((s32)REG32(f + 0x08) > 0))
            goto next_step;
    } else {
        if (!((s32)REG32(f + 0x08) < 0))
            goto next_step;
    }

    if (fp_le(REG32(0x0005EE66UL),
              fp_subtract(REG32(f + 0x2E),
                          REG32(0x00059EB6UL + ix_at(f + 0x04, f + 0x06)))
              & 0x7FFFFFFFUL))
        goto carry_on;
    goto measure_corner;                                /* H'224FEE */

carry_on:                                               /* H'224F64 */
    {
        const u32 k = ix_at(f + 0x04, f + 0x06);

        REG32(f + 0x2E) = REG32(0x00059EB6UL + k);
        REG32(f + 0x0C) = REG32(0x0005297AUL + k);
        REG32(f + 0x1C) = REG32(f + 0x20);
        REG32(f + 0x14) = REG32(f + 0x18);
        REG32(f + 0x20) = REG32(0x0004EAFAUL + k);
    }
    REG32(f + 0x18) = REG32(0x00050A3AUL + ix_at(f + 0x04, f + 0x06));
    goto look_ahead;

measure_corner:                                         /* H'224FEE */
    step_length(REG32(0x0004E78CUL), REG32(0x0004E79CUL), REG32(0x0004E790UL), REG32(0x0004E7A0UL),
                f + 0x5C);
    {
        const u32 k = ix_at(f + 0x04, f + 0x06);

        step_length(REG32(0x0004EAFAUL + k), REG32(0x00050A3AUL + k), REG32(0x0004E790UL), REG32(0x0004E7A0UL),
                f + 0x44);
    }

    if (REG32(f + 0x44) == 0)
        goto next_step;
    /* The two legs have to be within 0.6 and 1.4 of each other. */
    if (!((s32)fp_divide(REG32(f + 0x5C), REG32(f + 0x44))
          >= (s32)0x3F19999AUL))
        goto next_step;
    if (!((s32)fp_divide(REG32(f + 0x5C), REG32(f + 0x44))
          <= (s32)0x3FB33333UL))
        goto next_step;

    step_angle(REG32(0x0004E790UL), REG32(0x0004E7A0UL),
               REG32(0x0004E78CUL), REG32(0x0004E79CUL), f + 0x32);
    REG32(f + 0x60) = REG32(f + 0x32) & 0x7FFFFFFFUL;
    {
        const u32 k = ix_at(f + 0x04, f + 0x06);

        step_angle(REG32(0x0004E790UL), REG32(0x0004E7A0UL),
                   REG32(0x0004EAFAUL + k), REG32(0x00050A3AUL + k),
                   f + 0x32);
    }
    REG32(f + 0x64) = REG32(f + 0x32) & 0x7FFFFFFFUL;

    {
        u32 d = fp_subtract(REG32(f + 0x64), REG32(f + 0x60)) & 0x7FFFFFFFUL;

        REG32(f + 0x00) = d;
        if ((s32)d > (s32)0x4096B852UL) {
            d = fp_subtract(d, REG32(0x0004E7D2UL));
            REG32(f + 0x00) = d;
        }
        /* H'3F866666 is 1.05 radians -- sixty degrees. */
        if ((s32)d > (s32)0x3F866666UL)
            goto next_step;
    }

    REG16(0x0004E6A4UL) = 0x0001;

walk_out:                                               /* H'2251CE */
    if ((s16)r1 > (s16)REG16(f + 0x48))
        goto next_step;
    plan_index((u16)r1, f + 0x06, f + 0x04);
    r1++;

    if (abs_le(fp_subtract(REG32(0x0004EAFAUL + ix_at(f + 0x04, f + 0x06)),
                           REG32(0x0004E790UL)),
               D_TWENTY)
        && abs_le(fp_subtract(REG32(0x00050A3AUL + ix_at(f + 0x04, f + 0x06)),
                              REG32(0x0004E7A0UL)),
                  D_TWENTY))
        REG16(f + 0x52) = 0x0001;

    {
        const u32 k = ix_at(f + 0x04, f + 0x06);

        REG32(f + 0x3C) = REG32(0x0004EAFAUL + k);
        REG32(f + 0x38) = REG32(0x00050A3AUL + k);
        REG32(f + 0x26) = REG32(0x00059EB6UL + k);
        REG32(f + 0x40) = REG32(f + 0x0C);
        REG32(f + 0x0C) = REG32(0x0005297AUL + k);
    }
    goto walk_out;

finish_corner:                                          /* H'225346 */
    plan_index((u32)REG16(0x0004E6D8UL), f + 0x06, f + 0x04);

    if (REG16(f + 0x52) == 0) {
        if (!abs_le(fp_subtract(REG32(0x0004EAFAUL + ix_at(f + 0x04, f + 0x06)),
                                REG32(0x0004E790UL)),
                    D_TWENTY))
            goto step_on;                               /* H'2256DA */
        if (!abs_le(fp_subtract(REG32(0x00050A3AUL + ix_at(f + 0x04, f + 0x06)),
                                REG32(0x0004E7A0UL)),
                    D_TWENTY))
            goto step_on;
        REG16(f + 0x52) = 0x0001;
        goto advance;                                   /* H'2258F0 */
    }

    /* H'22545E: the run is shrinking away, so remember it and stop. */
    if (!((s32)fp_divide(REG32(0x00059EB6UL + ix_at(f + 0x04, f + 0x06)),
                         REG32(f + 0x26)) >= (s32)0x3F000000UL)) {
        REG16(0x0004E7B8UL) = 0x0001;
        goto advance;
    }

    if (REG16(0x0004E7B8UL) != 0) {
        REG32(0x0004E798UL) = REG32(0x0004EAFAUL + ix_at(f + 0x04, f + 0x06));
        REG32(0x0004E7A8UL) = REG32(0x00050A3AUL + ix_at(f + 0x04, f + 0x06));
    } else {
        u32 d = fp_subtract(REG32(f + 0x0C), REG32(f + 0x10)) & 0x7FFFFFFFUL;

        REG32(f + 0x00) = d;
        if ((s32)d > (s32)0x4096B852UL) {
            d = fp_subtract(d, REG32(0x0004E7D2UL)) & 0x7FFFFFFFUL;
            REG32(f + 0x00) = d;
        }
        /* The corner has to be between 0.4 and 1.5 radians to be worth
         * cutting; outside that it is a curve or a spike. */
        if ((s32)d > (s32)0x3FC00000UL)
            goto advance;
        if (!((s32)d >= (s32)0x3ECCCCCDUL))
            goto advance;
        REG32(0x0004E798UL) = REG32(f + 0x3C);
        REG32(0x0004E7A8UL) = REG32(f + 0x38);
    }

    /* H'225560: the midpoint of the corner, and the point reflected
     * through it. */
    {
        const u32 mx = fp_divide(fp_add_sub(REG32(0x0004E78CUL),
                                            REG32(0x0004E798UL)),
                                 0x40000000UL);
        u32 my;

        REG32(f + 0x58) = mx;
        my = fp_divide(fp_add_sub(REG32(0x0004E79CUL), REG32(0x0004E7A8UL)),
                       0x40000000UL);
        REG32(f + 0x54) = my;
        REG32(0x0004E794UL) =
            fp_add_sub(fp_subtract(REG32(f + 0x58), REG32(0x0004E790UL)),
                       REG32(f + 0x58));
        REG32(0x0004E7A4UL) =
            fp_add_sub(fp_subtract(REG32(f + 0x54), REG32(0x0004E7A0UL)),
                       REG32(f + 0x54));
    }

    step_length(REG32(0x0004E78CUL), REG32(0x0004E79CUL), REG32(0x0004E790UL), REG32(0x0004E7A0UL),
                f + 0x6C);
    step_length(REG32(0x0004E78CUL), REG32(0x0004E79CUL), REG32(0x0004E798UL), REG32(0x0004E7A8UL),
                f + 0x68);

    {
        const u32 d = fp_subtract(REG32(f + 0x6C), REG32(f + 0x68))
                      & 0x7FFFFFFFUL;

        REG32(f + 0x00) = d;
        if ((s32)d > (s32)0x40400000UL)     /* 3.0 */
            goto advance;
    }

    /* Cut the plan here. */
    REG16(blk) = 0xFFFF;
    REG16(0x0004E6F6UL) = 0x0001;
    curve_emit();
    REG16(0x0004E6A4UL) = 0;
    REG16(0x0004E6F6UL) = 0x0001;
    REG32(0x0005EDCAUL) = REG32(0x0005EDCAUL) - 1;
    return;

step_on:                                                /* H'2256DA */
    if (REG16(f + 0x24) == 0x0001) {
        if (!((s32)(fp_subtract(REG32(f + 0x26),
                                REG32(0x00059EB6UL + ix_at(f + 0x04, f + 0x06)))
                    & 0x7FFFFFFFUL)
              < (s32)REG32(0x0005EE66UL)))
            goto give_up;
    }
    if (REG16(f + 0x24) != 0x0002)
        goto advance;

    if (fp_le(REG32(0x0005EE66UL),
              fp_subtract(REG32(f + 0x26),
                          REG32(0x00059EB6UL + ix_at(f + 0x04, f + 0x06)))
              & 0x7FFFFFFFUL))
        goto give_up;

    REG32(f + 0x00) = wrap_turn(fp_subtract(REG32(f + 0x40), REG32(f + 0x10)));
    if (!abs_le(REG32(f + 0x00), D_ONE))
        goto give_up;

    REG32(f + 0x08) =
        wrap_turn(fp_subtract(REG32(0x0005297AUL + ix_at(f + 0x04, f + 0x06)),
                              REG32(f + 0x10)));
    if (!abs_le(REG32(f + 0x08), D_ONE))
        goto give_up;

    if ((s32)REG32(f + 0x00) < 0) {
        if (!((s32)REG32(f + 0x08) > 0))
            goto give_up;
    } else {
        if (!((s32)REG32(f + 0x08) < 0))
            goto give_up;
    }

advance:                                                /* H'2258F0 */
    {
        const u32 k = ix_at(f + 0x04, f + 0x06);

        REG32(f + 0x3C) = REG32(0x0004EAFAUL + k);
        REG32(f + 0x38) = REG32(0x00050A3AUL + k);
    }
    {
        const u16 n = (u16)(REG16(f + 0x24) + 1);

        REG16(f + 0x24) = n;
        if ((s16)n > 3)
            REG16(f + 0x24) = 0;
    }
    {
        const u32 k = ix_at(f + 0x04, f + 0x06);

        REG32(f + 0x26) = REG32(0x00059EB6UL + k);
        REG32(f + 0x40) = REG32(f + 0x0C);
        REG32(f + 0x0C) = REG32(0x0005297AUL + k);
    }
    if (!((s16)REG16(0x0004E6D8UL) < 0x0064))
        goto give_up;
    goto next_step;

give_up:                                                /* H'225996 */
    REG16(0x0004E6A4UL) = 0;
    REG32(0x0005EDCAUL) = REG32(f + 0x70);
    REG16(f + 0x2C) = 0;
    REG16(f + 0x2A) = 0;
}
