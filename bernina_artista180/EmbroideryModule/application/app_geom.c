/* The two routines the path smoother and the hub both lean on, rebuilt in C.
 *
 *   H'223B32  block_reset   put a colour block's working set back to its
 *                           defaults, and size the two per-step tables
 *   H'220A14  step_length   the distance between two points
 *   H'22F48C  fp_tan            the tangent
 *   H'220A8A  offset_from_line  how far a point lies off a line
 *   H'220B20  offset_from_step  the same, with the line taken from a step
 *
 * They are the two the smoother's own cases kept running into: block_reset
 * is what CLEARS H'04E6A4 on the way into every block -- so a case that
 * seeds it finds it gone again by the time anything reads it -- and
 * step_length is where every length the "still going the same way" tests
 * compare comes from.
 *
 * offset_from_step is the one the outline and satin steps put their
 * curvature through -- six stacked arguments, and until now the last thing
 * in either of them that was still native. It produces both H'04E728, the
 * offset the too-sharp bound is compared against, and H'04E736, the newest
 * entry of the curvature history curve_check keeps.
 *
 * H'22F268, the square root, is here too -- Newton's method, and almost
 * all of it in double precision -- together with H'22F82C, the split into
 * mantissa and exponent that it stands on. Nothing under the root is
 * native any more.
 */

#include "app_native.h"

/* ---- H'223B32: a colour block's working set ------------------------- */

/* H'45DAC000 is 7000.0 -- the "no bound yet" value the extents start at.
 * H'4158FAB8 is 13.561 and H'44424000 is 777.0; H'42C7FAE1 is 99.99. */
#define FAR_OFF   0x45DAC000UL
#define THIRTEEN  0x4158FAB8UL
#define ONE       0x3F800000UL

void block_reset(void)
{
    s16 e0, e2, r2, r0;
    s16 span;

    REG16(0x000577A6UL) = 0x0001;
    REG16(0x000577A8UL) = 0x0001;
    REG16(0x0005ECF4UL) = 0x0001;

    REG16(0x0004E69CUL) = 0;
    REG16(0x0004E69EUL) = 0;
    REG16(0x0004E6A0UL) = 0;
    REG16(0x0004E6A4UL) = 0;
    REG16(0x0004E6A2UL) = 0;
    REG16(0x0004E70CUL) = 0;
    REG16(0x0004E70AUL) = 0;
    REG16(0x0004E70EUL) = 0;
    REG16(0x0004E6D6UL) = 0;
    REG16(0x0004E73AUL) = 0;
    REG16(0x0004E704UL) = 0;
    REG16(0x0004E6D4UL) = 0x0001;
    REG16(0x0004E6F6UL) = 0;
    REG16(0x0005BE02UL) = 0x0001;
    REG16(0x0005BE04UL) = 0x0001;
    REG32(0x0005EE0AUL) = 0x42C7FAE1UL;

    /* How much of the two tables to clear: half the steps the last block
     * came to, plus five, and never more than a thousand -- which is the
     * bound the hub and the smoother both stop at. */
    span = (s16)(((s32)(s16)REG16(0x0004E6D8UL) / 2) + 5);
    if ((s16)span > 0x03E8)
        span = 0x03E8;
    REG16(0x0004E6D8UL) = 0;

    for (e0 = 1; e0 <= 2; e0++) {
        e2 = (s16)(e0 - 1);

        for (r2 = 1; !((s16)r2 > (s16)span); r2++) {
            u32 k, w;

            r0 = (s16)(r2 - 1);
            k = (u32)(s32)(s16)(u16)((u16)((u16)r0 << 3)
                                     + (u16)((u16)e2 << 2));
            REG32(0x0004EB06UL + k) = FAR_OFF;
            REG32(0x00050A46UL + k) = FAR_OFF;

            w = (u32)(s32)(s16)(u16)((u16)((u16)r0 << 2)
                                     + (u16)((u16)e2 << 1));
            REG16(0x00056806UL + w) = 0;
            REG16(0x000577AAUL + w) = 0x0001;

            REG32(0x00052986UL + k) = THIRTEEN;
            REG32(0x000548C6UL + k) = THIRTEEN;
            REG32(0x0005BE0AUL + k) = THIRTEEN;
            REG32(0x00059EC2UL + k) = 0;
        }

        REG16(0x0005874AUL + (u32)(s32)(s16)(u16)((u16)((u16)e2 << 1))) = 0;
        REG32(0x0004E72EUL + (u32)(s32)(s16)(u16)((u16)((u16)e2 << 2))) = 0;
        REG32(0x00058F1EUL + (u32)(s32)(s16)(u16)((u16)((u16)e2 << 2))) =
            0x3F800000UL;
    }

    for (e0 = 1; e0 <= 3; e0++) {
        u32 k;

        e2 = (s16)(e0 - 1);
        REG16(0x0004E6CEUL + (u32)(s32)(s16)(u16)((u16)((u16)e2 << 1))) = 0;
        k = (u32)(s32)(s16)(u16)((u16)((u16)e2 << 2));
        REG32(0x0004E6B6UL + k) = FAR_OFF;
        REG32(0x0004E6C2UL + k) = FAR_OFF;
        REG32(0x0004E710UL + k) = FAR_OFF;
        REG32(0x0004E6AAUL + k) = THIRTEEN;
    }

    REG16(0x0004E73CUL) = 0;
    REG32(0x0004E6E2UL) = 0;
    REG32(0x0004E706UL) = 0;
    REG32(0x0004E6F8UL) = 0;
    REG32(0x0004E720UL) = THIRTEEN;
    REG32(0x0004E724UL) = THIRTEEN;
    REG32(0x0004E728UL) = 0x44424000UL;

    /* The first entry of the word table the loop above cleared goes back
     * to one, AFTER the loop -- it is the only entry that does. */
    REG16(0x00056806UL) = 0x0001;
}

/* ---- H'220A14: the distance between two points ----------------------
 *
 * The sum of squares is made absolute before the square root, which on a
 * sum of two squares can only matter when one of them has overflowed --
 * the float library saturates rather than producing an infinity, and the
 * saturated value carries whatever sign the multiply left.
 *
 * The y difference is squared FIRST and is the left operand of the add, so
 * the rounding is y*y + x*x rather than the other way round.
 */
void step_length(u32 x0, u32 y0, u32 x1, u32 y1, u32 out)
{
    const u32 dx = fp_subtract(x0, x1);
    const u32 dy = fp_subtract(y0, y1);

    REG32(out) = fp_sqrt(fp_add_sub(fp_multiply(dy, dy),
                                    fp_multiply(dx, dx)) & 0x7FFFFFFFUL);
}

/* ---- H'22F48C: the tangent ------------------------------------------
 *
 * A float in, a float out, and everything between the two in double
 * precision. It is Cody and Waite's TAN, with the coefficients already
 * scaled for an argument measured in EIGHTHS OF A TURN rather than in
 * radians: `p0/q0` is exactly pi/4, which is what makes `r * P/Q` come out
 * in radians when `r` does not.
 *
 *     4/pi   H'3FF45F30_6DC9C882   1.2732395447351625
 *     q1     H'C051DA87_ACC20270   -71.4145309347748
 *     q0     H'4070DBC2_9D1E6989   269.7350131214121
 *     p1     H'C0290ECA_80DAA207   -12.5288887278448
 *     p0     H'406A7B2E_094A33A8   211.849369664121
 *
 * The shape is: take the magnitude, multiply by 4/pi, split off the
 * integer part `n`, and work on the fraction `r` with
 *
 *     tan = r * (p1*r^2 + p0) / ((r^2 + q1)*r^2 + q0)
 *
 * putting the octant back afterwards from `n & 3` -- the fourth quadrant
 * is the third's answer negated, and the two odd octants are the even
 * ones' reciprocal, so between them the two flags cover all four.
 *
 * Three things are worth writing down rather than leaving in the listing:
 *
 * - **the range reduction is ONE multiply.** There is no two-part
 *   subtraction of pi/4 in extended precision, which is what Cody and
 *   Waite's own reduction does and what keeps it accurate for large
 *   arguments. This one is only as good as a double's worth of 4/pi, and
 *   the guard against that is the plain range check below;
 * - **out of range it answers tan(0) of the WRONG octant, not an error.**
 *   Past 1e7 in units of pi/4 the fraction is set to ZERO and the octant
 *   is taken from the unreduced value, so what comes back is 0, or the
 *   reciprocal of 0 -- the library's saturated H'7FFFFFFF -- depending on
 *   which octant the count lands in. Nothing above it checks;
 * - **the integer part is TRUNCATED, not rounded to nearest**, so `r` is
 *   always in [0, 1) and never in [-0.5, 0.5). That is what makes the
 *   octant table below the plain `n & 3` it is.
 *
 * The sign question is asked TWICE against the same zero -- once for the
 * flag and once for the branch that takes the magnitude. H'2010AC answers
 * only in the CCR and writes nothing, so the two calls cannot disagree;
 * both are kept so a trace of the reconstruction lines up with a trace of
 * the original call for call.
 *
 * One instruction is dead and is not reproduced: at H'22F6BA the octant-0
 * arm compares the octant count with the flip flag and branches to the
 * instruction it would have fallen through to anyway.
 */
u32 fp_tan(u32 x)
{
    u32 a[2];               /* the working double: argument, then answer */
    u32 b[2];               /* the octant count, then r*r */
    u32 z[2], c[2];
    u8  neg, flip;

    d_from_float(a, x);

    z[0] = 0;
    z[1] = 0;
    neg = (u8)(nat_dcmp_ge((u32)a, (u32)z) ? 0 : 1);

    if (!nat_dcmp_ge((u32)a, (u32)z)) {
        /* The magnitude, and the sign flip is guarded on the high longword
         * being non-zero -- which it always is when the value is negative,
         * because the sign bit lives there. */
        if (a[0] != 0)
            a[0] ^= 0x80000000UL;
    }

    c[0] = 0x3FF45F30UL;
    c[1] = 0x6DC9C882UL;
    d_mul(a, c);

    flip = 0;

    {
        u32 lim[2], w[2];

        lim[0] = 0x416312D0UL;              /* 1e7 */
        lim[1] = 0x00000000UL;
        d_from_float(w, d_to_float(a) & 0x7FFFFFFFUL);

        if (nat_dcmp_lt((u32)w, (u32)lim)) {
            d_from_long(b, d_to_long(a));
            d_sub_copy(a, b);
        } else {
            b[0] = a[0];
            b[1] = a[1];
            a[0] = 0;
            a[1] = 0;
        }
    }

    {
        const s32 oct = d_to_long(b) & 3;
        u32 one[2], *r;

        one[0] = 0x3FF00000UL;
        one[1] = 0x00000000UL;

        if (oct == 1) {
            r = d_sub_copy(one, a);
            a[0] = r[0];
            a[1] = r[1];
            flip = 1;
        } else if (oct == 2) {
            neg = (u8)(neg != 0 ? 0 : 1);
            flip = 1;
        } else if (oct == 3) {
            r = d_sub_copy(one, a);
            a[0] = r[0];
            a[1] = r[1];
            neg = (u8)(neg != 0 ? 0 : 1);
        }
    }

    {
        u32 num[2], den[2], k[2], sq[2], *r;

        sq[0] = a[0];
        sq[1] = a[1];
        r = d_mul(sq, a);
        b[0] = r[0];
        b[1] = r[1];

        den[0] = b[0];
        den[1] = b[1];
        k[0] = 0xC051DA87UL; k[1] = 0xACC20270UL;       /* q1 */
        d_add_copy(den, k);
        d_mul(den, b);
        k[0] = 0x4070DBC2UL; k[1] = 0x9D1E6989UL;       /* q0 */
        d_add_copy(den, k);

        num[0] = b[0];
        num[1] = b[1];
        k[0] = 0xC0290ECAUL; k[1] = 0x80DAA207UL;       /* p1 */
        d_mul(num, k);
        k[0] = 0x406A7B2EUL; k[1] = 0x094A33A8UL;       /* p0 */
        d_add_copy(num, k);

        d_div(num, den);
        d_mul(a, num);
    }

    if (flip != 0) {
        u32 one[2], *r;

        one[0] = 0x3FF00000UL;
        one[1] = 0x00000000UL;
        r = d_div(one, a);
        a[0] = r[0];
        a[1] = r[1];
    }

    if (neg != 0) {
        u32 m[2];

        m[1] = a[1];
        m[0] = a[0];
        if (m[0] != 0)
            m[0] ^= 0x80000000UL;
        return d_to_float(m);
    }

    return d_to_float(a);
}

/* ---- H'220A8A: how far a point lies off a line ----------------------
 *
 * The line is given as a point on it and a heading, and the heading is an
 * angle in radians of the kind step_angle produces. H'22F48C turns that
 * angle into the line's slope, and what comes back is the ordinary
 * point-to-line distance,
 *
 *     | m * (x0 - x1) - y0 + y1 | / sqrt(m * m + 1)
 *
 * made absolute at the very end by clearing the result's sign bit rather
 * than by a comparison -- so a negative zero comes back as a positive one,
 * which a test against zero elsewhere can see.
 *
 * The numerator is built in the original's order and it matters: the
 * multiply first, then y0 subtracted, then y1 added, each rounded
 * separately in single precision rather than as one expression.
 *
 * Nothing under this pair is native any more: `fp_tan` above is H'22F48C,
 * and the double library it stands on is app_double.c.
 */
void offset_from_line(u32 x0, u32 y0, u32 x1, u32 y1, u32 heading, u32 out)
{
    const u32 m = fp_tan(heading);
    const u32 scale = fp_sqrt(fp_add_sub(fp_multiply(m, m), ONE));
    u32 num;

    num = fp_multiply(fp_subtract(x0, x1), m);
    num = fp_subtract(num, y0);
    num = fp_add_sub(num, y1);

    REG32(out) = fp_divide(num, scale) & 0x7FFFFFFFUL;
}

/* ---- H'220B20: how far a point lies off a step ----------------------
 *
 * A wrapper, and nothing else: it takes the heading of the step from
 * (x1,y1) to (x2,y2) and asks H'220A8A how far (x0,y0) lies off the line
 * that runs through (x1,y1) on that heading. The heading goes into a
 * longword on its own stack frame, so nothing outside can see it.
 *
 * The line is anchored at the step's START, not at its midpoint or at the
 * point being measured, so the answer is a perpendicular offset from an
 * infinite line rather than a distance to the segment: a point beyond
 * either end of the step measures as though the step continued.
 *
 * Six of its seven arguments are stacked -- the only call in the tree that
 * runs out of registers -- and the original leaves ER5 holding y2 across
 * the second call, where it is not an argument to anything. It is the
 * remains of the register it used to push y2 with, and it is dead.
 */
void offset_from_step(u32 x0, u32 y0, u32 x1, u32 y1, u32 x2, u32 y2,
                      u32 out)
{
    u32 heading = 0;

    step_angle(x1, y1, x2, y2, (u32)&heading);
    offset_from_line(x0, y0, x1, y1, heading, out);
}

/* ---- H'2281F6: a plan index becomes a (block, pass) pair -------------
 *
 * Everything in the screen block is addressed by `(block << 3) + (pass <<
 * 2)` -- eight bytes a colour block, four a pass within it -- and this is
 * what turns a plain step number into the two halves. The pass is the step
 * number's parity, with ZERO written out as two so that the pair is always
 * one-based; the block is the step number plus one, halved.
 *
 * Both halves go through SEPARATE pointers, which is why callers hold them
 * at frame offsets that need not be adjacent.
 */
void plan_index(u16 n, u32 pass_at, u32 block_at)
{
    const s16 rem = (s16)((s32)(s16)n % 2);

    REG16(pass_at) = (u16)rem;
    if ((u16)rem == 0)
        REG16(pass_at) = 0x0002;

    REG16(block_at) = (u16)(s16)((s32)(s16)(u16)(n + 1) / 2);
}

/* ---- H'2276EE: the cursor moves on -----------------------------------
 *
 * plan_index builds a (block, pass) pair out of a step number; this is what
 * MOVES one. It is handed the two halves as addresses again -- always
 * H'05BE02 and H'05BE04, in every one of the six call sites -- so it is
 * why nothing above may cache the index: `blk_ix()` has to be recomputed at
 * every use, and the smoother's tables are not static.
 *
 * There are two passes to a block, so a move of n steps is n/2 blocks and
 * a flip of the pass when n is odd. The magnitude comes through H'22F8CC,
 * a sixteen-bit absolute value, and the halving is a DIVXS.W -- so the
 * remainder is 0 or 1, never -1, and the parity test is against 1.
 *
 * The third pointer is an out-of-range flag: cleared on the way in, and set
 * to H'FFFF if the move leaves the block at or below zero. That is the
 * word frame_hub's own argument points at.
 *
 * ONE ASYMMETRY IS REPRODUCED AS IT STANDS. Reading the pair as the index
 * 2*block + pass, the block should move by n/2 from pass 1 and by n/2 + 1
 * from pass 2 going forward, and the mirror of that going back. The
 * original applies the +1 to the pass-2 arm forward and to the PASS-1 arm
 * backward, unconditionally in both -- which is right for an odd n and off
 * by one block for an even one. Every call site in the image passes 1, so
 * it has never shown; it is transcribed rather than corrected.
 */
void cursor_advance(u16 n, u32 pass_at, u32 block_at, u32 flag_at)
{
    const u16 mag = (s16)n < 0 ? (u16)(0u - (unsigned)(u16)n) : (u16)n;
    const s16 odd = (s16)((s32)(s16)mag % 2);
    const s16 half = (s16)((s32)(s16)mag / 2);

    REG16(flag_at) = 0;

    if ((s16)n < 0) {
        if ((s16)REG16(pass_at) == 1) {
            if (odd == 1)
                REG16(pass_at) = 0x0002;
            REG16(block_at) = (u16)(REG16(block_at) - (u16)(half + 1));
        } else {
            if (odd == 1)
                REG16(pass_at) = 0x0001;
            REG16(block_at) = (u16)(REG16(block_at) - (u16)half);
        }
    } else {
        if ((s16)REG16(pass_at) == 1) {
            if (odd == 1)
                REG16(pass_at) = 0x0002;
            REG16(block_at) = (u16)(REG16(block_at) + (u16)half);
        } else {
            if (odd == 1)
                REG16(pass_at) = 0x0001;
            REG16(block_at) = (u16)(REG16(block_at) + (u16)(half + 1));
        }
    }

    if (!((s16)REG16(block_at) > 0))
        REG16(flag_at) = 0xFFFF;
}

/* ---- H'22F82C: a double becomes a mantissa and an exponent -----------
 *
 * The half of the square root that is not Newton's method: it splits a
 * double into a mantissa in [0.5, 1) and the power of two that goes with
 * it. The mantissa is built by REPLACING the exponent field with H'3FE --
 * biased 1022, which is what puts the value in [0.5, 1) -- and the
 * exponent answers `((top & H'7FFF) >> 4) - 1022` as a sixteen-bit word.
 *
 * Two details are the original's and are kept:
 *
 *   - the zero test looks at the double's TOP SIXTEEN BITS only, and not
 *     at the other six bytes. A value with a zero sign, a zero exponent
 *     and zero top four mantissa bits answers zero and zero however much
 *     is left in the low longword.
 *   - the SIGN is kept in the mantissa. Nothing above cares -- fp_sqrt has
 *     already refused anything at or below zero -- but a negative double
 *     comes back with a negative mantissa rather than a magnitude.
 *
 * The original uses its own incoming argument slots as the scratch it
 * builds the adjusted double in, and reads the answer back out of them.
 * Those bytes are inside the frame window the comparison ignores, and
 * nothing reads them after the call, so the reconstruction uses a local
 * and the difference is invisible either way. It is written down here
 * rather than left for someone to find in the disassembly.
 */
void d_split(u32 hi, u32 lo, u32 expo_at, u32 mant_at)
{
    const u16 top = (u16)(hi >> 16);

    if (top == 0) {
        REG16(expo_at) = 0;
        REG32(mant_at + 4) = 0;
        REG32(mant_at) = 0;
        return;
    }

    REG16(expo_at) = (u16)((u16)((u16)(top & 0x7FFF) >> 4) + 0xFC02);

    {
        const u32 adjusted =
            ((u32)(u16)((u16)(top & 0x800F) | 0x3FE0) << 16) | (u16)hi;

        REG32(mant_at + 4) = lo;
        REG32(mant_at) = adjusted;
    }
}

/* ---- H'22F268: the square root --------------------------------------
 *
 * Newton's method, and almost all of it in DOUBLE precision even though
 * what goes in and comes out is a float.
 *
 *   1. anything at or below zero answers zero, and anything BELOW zero
 *      also leaves H'21 at H'021FDE on the way out
 *   2. d_split (H'22F82C) splits the value into a mantissa in 0.5..1 and
 *      an exponent
 *   3. a first guess, straight-line in the mantissa: (m + 0.7568) * 0.5715
 *   4. one Newton step, g + m/g -- which lands near TWICE the root, and
 *      the halving is folded into the last line rather than done here
 *   5. an odd exponent is corrected by sqrt(1/2), and then the exponent's
 *      half is put back by ADDING it to the double's exponent field
 *      directly, four bits up, rather than by multiplying
 *   6. a second Newton step against the original value: v/e + e/4
 *
 * Step five is eight-bit arithmetic: DIVXS.B on the exponent's LOW BYTE.
 */
#define SQRT_HALF 0x3FB504F3UL

static const u32 D_SQ_A[2] = { 0x3FE84078UL, 0x9613D31CUL };   /* 0.7568 */
static const u32 D_SQ_B[2] = { 0x3FE24A23UL, 0x39C0EBEEUL };   /* 0.5715 */
static const u32 D_QUARTER[2] = { 0x3FD00000UL, 0x00000000UL };

u32 fp_sqrt(u32 v)
{
    u32 mant[2], work[2];
    u16 expo;
    u32 g, est;

    {
        u32 dv[2];
        const u32 zero[2] = { 0UL, 0UL };

        d_from_float(dv, v);
        if (!nat_dcmp_gt((u32)dv, (u32)zero)) {
            if (v != 0)
                REG16(0x00021FDEUL) = 0x0021;    /* the domain error */
            return 0;
        }
    }

    {
        u32 dv[2];

        d_from_float(dv, v);
        d_split(dv[0], dv[1], (u32)&expo, (u32)mant);
    }

    g = d_to_float(mant);
    d_from_float(work, g);
    g = d_to_float(d_mul(d_add_copy(work, D_SQ_A), D_SQ_B));

    {
        const u32 m = d_to_float(mant);

        est = fp_add_sub(g, fp_divide(m, g));
    }

    {
        /* The double is reached both as two longwords and as its top word,
         * so it is a union rather than a cast -- the exponent goes in by
         * addition, not by a multiply. */
        union { u32 l[2]; u16 w[4]; } dd;
        s16 q;

        if (((u8)expo & 0x01) != 0) {
            est = fp_multiply(est, SQRT_HALF);
            d_from_float(dd.l, est);
            q = (s16)(s8)((s16)(s8)(u8)((u8)expo - 1) / 2);
        } else {
            d_from_float(dd.l, est);
            q = (s16)(s8)((s16)(s8)(u8)expo / 2);
        }
        dd.w[0] = (u16)(dd.w[0] + (u16)((u16)q << 4));
        est = d_to_float(dd.l);
    }

    {
        u32 d1[2], d2[2];

        d_from_float(d1, fp_divide(v, est));
        d_from_float(d2, est);
        return d_to_float(d_add_copy(d1, d_mul(d2, D_QUARTER)));
    }
}
