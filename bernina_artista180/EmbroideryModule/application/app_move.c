/* The move planner: the arm the screen's per-frame work drives the carriage
 * with, rebuilt in C.
 *
 * screen_frame_update (H'22D228, app_cardleaf.c) ends every frame by asking
 * whether the two screen coordinates have moved. When they have, it hands
 * them to this block, which turns a pair of float coordinates into a run of
 * integer steps and feeds them to the motion side one at a time.
 *
 * The chain is
 *
 *   move_to_target        H'22A29A  a new target in millimetres
 *     screen_rotate_pair  H'2296C4  mirror and rotate the pair in place
 *     fp_round_to_int     H'22DE26  round-half-away-from-zero to an int
 *     move_run_steps      H'22A4E0  walk from where we are to there
 *       H'228CEC move_step_count           how many steps that takes
 *       H'228A9C (native)           take one step
 *
 * and move_scale_table_init (H'22A706) is the unrelated neighbour the frame
 * work calls first: a table of float constants derived from H'04E7DA.
 *
 * Everything here is IEEE single precision held in a longword and worked on
 * through the H'2006xx-H'2009xx float library (app_float.c). There is no
 * hardware float on an H8/3003, so `float` never appears -- the patterns are
 * carried as u32 and the library is called by name.
 */

#include "app_native.h"

/* ---- H'22DE26: round a float to an integer --------------------------
 *
 * Add a half of the argument's own sign and truncate. The sign test is a
 * SIGNED compare of the bit pattern against zero, which is the sign bit --
 * so negative zero rounds through the -0.5 arm, the same as any other
 * negative.
 */
u32 fp_round_to_int(u32 v)
{
    if ((s32)v < 0)
        return fp_to_int(fp_add_sub(v, 0xBF000000UL));   /* -0.5f */
    return fp_to_int(fp_add_sub(v, 0x3F000000UL));       /* +0.5f */
}

/* ---- H'2296C4: mirror and rotate a coordinate pair in place ----------
 *
 * Two settings drive it, and either can be off:
 *
 *   H'05EE90 (word)  non-zero: negate *pa -- the mirror
 *   H'05EE92 (long)  non-zero: rotate the pair by the cosine and sine at
 *                    H'05EEBC and H'05EEC0
 *
 * The mirror is done by flipping the sign bit rather than by a subtract,
 * and it is SKIPPED when the top sixteen bits of the value are zero. That
 * spares +0.0 -- and, incidentally, the handful of denormals below 2^-110,
 * which is what the test really says.
 */
void screen_rotate_pair(u32 pa, u32 pb)
{
    u32 a, b;

    if (REG16(0x0005EE90UL) != 0) {
        u32 v = REG32(pa);
        if ((u16)(v >> 16) != 0)
            v ^= 0x80000000UL;
        REG32(pa) = v;
    }

    if (REG32(0x0005EE92UL) == 0)
        return;

    a = fp_subtract(fp_multiply(REG32(pa), REG32(0x0005EEBCUL)),
                    fp_multiply(REG32(pb), REG32(0x0005EEC0UL)));
    b = fp_add_sub(fp_multiply(REG32(pb), REG32(0x0005EEBCUL)),
                   fp_multiply(REG32(pa), REG32(0x0005EEC0UL)));
    REG32(pa) = a;
    REG32(pb) = b;
}

/* ---- H'22A4E0: walk to a target one step at a time -------------------
 *
 * The two arguments are where to end up; H'05EDEE and H'05EDF0 hold where
 * we are, as integers. The delta is divided into `count` equal float steps
 * -- count comes back from H'228CEC, which is handed both deltas and two
 * out-parameters -- and each step is rounded to an integer and given to
 * H'228A9C. The rounding error is carried forward: after each step the
 * accumulator is corrected by (ideal step - integer step taken), so the run
 * lands exactly on the target rather than drifting.
 *
 * H'04E68B non-zero aborts the whole thing and takes one null step instead.
 */
void move_run_steps(u32 x_target, u32 y_target)
{
    volatile u16 count;     /* out-parameter: how many steps H'228CEC wants */
    volatile u16 divided;   /* out-parameter, and then the "count > 1" flag */
    u32 dx_f, dy_f, x_acc, y_acc;
    s16 i;

    if (REG8(0x0004E68BUL) != 0) {
        /* The abort arm. R1, R3, E3 and E1 are all still zero here and ER6
         * still holds the incoming first argument -- only its LOW word is
         * replaced by the (zero) step, so the high half of x_target is what
         * H'228A9C actually sees in E6. */
        nat_stkww(0x228A9CUL, 0x0000, 0x0000, x_target & 0xFFFF0000UL);
        return;
    }

    divided = 0;
    dx_f = fp_subtract(x_target,
                       fp_from_int((u32)(s32)(s16)REG16(0x0005EDEEUL)));
    dy_f = fp_subtract(y_target,
                       fp_from_int((u32)(s32)(s16)REG16(0x0005EDF0UL)));

    move_step_count(dx_f, dy_f, (u32)&divided, (u32)&count);

    if (count == 0x0001) {
        x_acc = dx_f;
        y_acc = dy_f;
    } else {
        x_acc = fp_divide(dx_f, fp_from_int((u32)(s32)(s16)count));
        y_acc = fp_divide(dy_f, fp_from_int((u32)(s32)(s16)count));
        divided = 0x0001;
        REG32(0x0005EDDEUL) = x_acc;
        REG32(0x0005EDE2UL) = y_acc;
    }

    for (i = 0;;) {
        const u32 rx = fp_round_to_int(x_acc);
        const u32 ry = fp_round_to_int(y_acc);
        const s16 dx = (s16)(u16)rx;
        const s16 dy = (s16)(u16)ry;
        u16 last;

        /* H'05EDD4 forces the flag on whatever the step count said. */
        last = (REG16(0x0005EDD4UL) != 0) ? (u16)0x0001 : divided;

        /* E6 is left over from rounding the y step -- only R6 is written --
         * so what H'228A9C is handed is that half beside the x step. */
        nat_stkww(0x228A9CUL, (u16)dy, last, (ry & 0xFFFF0000UL) | (u16)dx);

        REG16(0x0005EDEEUL) = (u16)(REG16(0x0005EDEEUL) + (u16)dx);
        REG16(0x0005EDF0UL) = (u16)(REG16(0x0005EDF0UL) + (u16)dy);

        i++;
        if (!(i < (s16)count))
            break;
        if ((s16)(u16)(count - 1) == i)
            divided = 0;

        x_acc = fp_add_sub(x_acc,
                           fp_subtract(REG32(0x0005EDDEUL),
                                       fp_from_int((u32)(s32)dx)));
        y_acc = fp_add_sub(y_acc,
                           fp_subtract(REG32(0x0005EDE2UL),
                                       fp_from_int((u32)(s32)dy)));
    }

    REG16(0x0005EDD4UL) = 0;
}

/* Both coordinates are checked the same way, and the original really does
 * convert twice -- once for each bound -- rather than keeping the result. */
static int coord_in_range(u32 v)
{
    if ((s16)(u16)fp_round_to_int(v) > 0x0D48)
        return 0;
    return (s16)(u16)fp_round_to_int(v) >= (s16)0xF2B8;
}

/* ---- H'22A29A: aim at a new target ----------------------------------
 *
 * H'05ECF6 is a hold-off counter: while it is positive the target is thrown
 * away and the counter ticks down. Past that the pair is mirrored and
 * rotated, checked against +-3400 in tenths of a millimetre, scaled by ten
 * and walked to.
 *
 * The last two stores keep the ARGUMENTS AS THEY ARRIVED, not the rotated
 * and scaled pair -- the original reads them back out of the incoming
 * argument slots, which the working copies never touch.
 */
void move_to_target(u32 x, u32 y)
{
    u32 lx, ly;
    u16 hold;
    s16 k;

    for (k = 1; k <= 5; k++)
        REG8(0x0004E68BUL + (u32)(s32)(s16)(u16)(k - 1)) = 0x00;

    lx = x;
    ly = y;

    hold = REG16(0x0005ECF6UL);
    if ((s16)hold >= 1) {
        REG16(0x0005ECF6UL) = (u16)(hold - 1);
        return;
    }

    /* H'46EA6000 is 30000.0f. Either coordinate at or above it -- as a
     * SIGNED compare of the pattern, so any negative passes -- is refused
     * outright, before the rotation. */
    if ((s32)lx >= (s32)0x46EA6000UL)
        return;
    if ((s32)ly >= (s32)0x46EA6000UL)
        return;

    screen_rotate_pair((u32)&lx, (u32)&ly);

    if (coord_in_range(lx) && coord_in_range(ly)) {
        lx = fp_multiply(lx, 0x41200000UL);     /* 10.0f */
        ly = fp_multiply(ly, 0x41200000UL);
        move_run_steps(lx, ly);
        REG16(0x0004E6A6UL) = 0x0001;
    }

    if (REG16(0x0004E69EUL) != 0)
        return;
    if (REG16(0x0004E6A2UL) != 0)
        return;
    REG32(0x0005ECECUL) = x;
    REG32(0x0005ECF0UL) = y;
}

/* ---- H'22A706: lay down the frame's float constants ------------------
 *
 * Straight-line initialisation of H'05EDF2..H'05EE92. Most entries are the
 * scale at H'04E7DA multiplied by a round number of units; the rest are
 * bare constants. The table is not in address order and has gaps -- the
 * original writes it in whatever order the source listed the fields, and
 * H'05EDFE, H'05EE0A, H'05EE4A and others land out of sequence -- so it is
 * reproduced write by write rather than tidied into a loop.
 *
 * H'05EE90 gets the LOW WORD of H'3F800000, which is zero: the mirror flag
 * screen_rotate_pair reads is cleared here, not set.
 */
void move_scale_table_init(void)
{
    const u32 k = REG32(0x0004E7DAUL);
    u32 ten;

    REG32(0x0005EDF2UL) = 0x3F800000UL;                       /* 1.0 */
    REG32(0x0005EDF6UL) = fp_multiply(k, 0x42700000UL);       /* 60 */
    REG32(0x0005EE06UL) = fp_multiply(k, 0x42340000UL);       /* 45 */
    ten = fp_multiply(k, 0x41200000UL);                       /* 10 */
    REG32(0x0005EE62UL) = ten;
    REG32(0x0005EDFEUL) = 0x40400000UL;                       /* 3.0 */
    REG32(0x0005EE66UL) = 0x3E99999AUL;                       /* 0.3 */
    REG32(0x0005EE6AUL) = 0x3F800000UL;                       /* 1.0 */
    REG32(0x0005EDFAUL) = fp_multiply(k, 0x42A00000UL);       /* 80 */
    REG32(0x0005EE32UL) = fp_multiply(k, 0x41F00000UL);       /* 30 */
    REG32(0x0005EE02UL) = fp_multiply(k, 0x428C0000UL);       /* 70 */
    REG32(0x0005EE3EUL) = fp_multiply(k, 0x42B40000UL);       /* 90 */
    REG32(0x0005EE2AUL) = 0x40C00000UL;                       /* 6.0 */
    REG32(0x0005EE2EUL) = 0x3ECCCCCDUL;                       /* 0.4 */
    REG32(0x0005EE6EUL) = 0x3FE66666UL;                       /* 1.8 */
    REG32(0x0005EE46UL) = fp_multiply(k, 0x42BE0000UL);       /* 95 */
    REG32(0x0005EE36UL) = 0x3E99999AUL;                       /* 0.3 */
    REG32(0x0005EE3AUL) = 0x3DCCCCCDUL;                       /* 0.1 */
    REG32(0x0005EE0EUL) = fp_multiply(k, 0x41A00000UL);       /* 20 */
    REG32(0x0005EE12UL) = fp_multiply(k, 0x42200000UL);       /* 40 */
    REG32(0x0005EE42UL) = fp_multiply(k, 0x41700000UL);       /* 15 */
    REG32(0x0005EE52UL) = fp_multiply(k, 0x40A00000UL);       /* 5 */
    REG32(0x0005EE1EUL) = fp_multiply(k, 0x43340000UL);       /* 180 */
    REG32(0x0005EE22UL) = 0x41100000UL;                       /* 9.0 */
    REG32(0x0005EE26UL) = 0x3E4CCCCDUL;                       /* 0.2 */
    REG32(0x0005EE16UL) = 0x41100000UL;                       /* 9.0 */
    REG32(0x0005EE1AUL) = 0x3FC00000UL;                       /* 1.5 */
    REG32(0x0005EE4AUL) = 0x3E4CCCCDUL;                       /* 0.2 */
    REG32(0x0005EE4EUL) = 0x40400000UL;                       /* 3.0 */
    REG32(0x0005EE56UL) = 0x3DCCCCCDUL;                       /* 0.1 */
    REG32(0x0005EE5AUL) = 0x3F8CCCCDUL;                       /* 1.1 */
    REG32(0x0005EE5EUL) = ten;
    REG32(0x0005EE80UL) = 0x3F800000UL;
    REG32(0x0005EE84UL) = 0x3F800000UL;
    REG32(0x0005EE88UL) = 0x3F800000UL;
    REG32(0x0005EE8CUL) = 0x3F800000UL;
    REG16(0x0005EE90UL) = 0x0000;
    REG32(0x0005EE92UL) = 0x00000000UL;
}

/* ---- H'22952A: plot a design's points --------------------------------
 *
 * The routine both the hub and plan_arm reach for a colour block that is
 * to be drawn straight, without any smoothing: it walks the plan a step at
 * a time and aims the machine at each point in turn.
 *
 * For each step 1..count it decodes the (block, pass) pair, reads the
 * point from the two coordinate tables at H'04EAFA and H'050A3A, stops the
 * moment a coordinate reaches the 7000.0 "no point" marker, scales the
 * pair by the block's two axis factors (H'05EEB4 and H'05EEB8), copies the
 * step's span into H'04E73A, measures the distance from the previous point
 * (into a slot nothing reads -- H'220A14 is called for its side effects on
 * the float library's rounding state, not its answer), and walks to it.
 *
 * The distance's output slot and two frame words are written before they
 * are read, so there is nothing uninitialised here despite the small
 * frame; the SP-tracker confirmed the offsets across the step_length and
 * move_to_target pushes.
 *
 * plan_index, step_length and move_to_target are all C.
 */
void step_plot(u16 count)
{
    u32 prev_x, prev_y, len = 0;
    s16 n;

    REG16(0x0004E6A8UL) = 0;
    prev_y = REG32(0x0005ECF0UL);
    prev_x = REG32(0x0005ECECUL);

    for (n = 1; !((s16)n > (s16)count); n = (s16)(n + 1)) {
        u32 ix, sx, sy;

        plan_index((u16)n, 0x0005BE02UL, 0x0005BE04UL);
        ix = (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0005BE04UL) << 3) +
                                  (u16)((u16)REG16(0x0005BE02UL) << 2));
        if (!((s32)REG32(0x0004EAFAUL + ix) < (s32)0x46EA6000L))
            return;

        sx = fp_multiply(REG32(0x0004EAFAUL + ix), REG32(0x0005EEB4UL));
        sy = fp_multiply(REG32(0x00050A3AUL + ix), REG32(0x0005EEB8UL));
        REG32(0x0004E73AUL +
              (u32)(s32)(s16)(u16)((u16)REG16(0x0005BE02UL) << 2)) =
            REG32(0x00059EB6UL + ix);
        step_length(prev_x, prev_y, sx, sy, (u32)&len);
        move_to_target(sx, sy);
        prev_x = sx;
        prev_y = sy;
    }
}

/* H'228CEC.  How many steps a move takes. Both deltas come in as floats
 * (dx in ER6, dy stacked) with two word out-parameters after them. The
 * larger magnitude is compared with the threshold float at H'05EEAC: under
 * it the move is one step and `divided` is 0 -- unless `count` came in as
 * H'3E7, which forces the division. Over it, the larger magnitude is
 * divided by the step float at H'05EEB0 and truncated to an integer; when
 * that left a remainder the count goes up by one. */
void move_step_count(u32 dx_f, u32 dy_f, u32 divided, u32 count)
{
    const u32 ax = dx_f & 0x7FFFFFFFUL, ay = dy_f & 0x7FFFFFFFUL;
    const u16 forced = (REG16(count) == 0x03E7) ? 1 : 0;
    u32 big, q;

    REG16(count) = 1;
    big = fp_cmp(ax, ay) > 0 ? ax : ay;
    if (fp_cmp(big, REG32(0x0005EEACUL)) > 0) {
        REG16(divided) = 1;
    } else {
        REG16(divided) = 0;
        REG16(count) = 1;
    }
    if (forced)
        REG16(divided) = 1;
    if (REG16(divided) == 0)
        return;
    big = ax;
    if (fp_cmp(ay, ax) > 0)
        big = ay;
    q = fp_divide(big, REG32(0x0005EEB0UL));
    REG16(count) = (u16)fp_to_int(q);
    if (fp_subtract(q, fp_from_int((u32)(s32)(s16)REG16(count))) != 0)
        REG16(count) = (u16)(REG16(count) + 1);
}
