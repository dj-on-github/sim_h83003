/* The direction of a step, rebuilt in C.
 *
 *   H'21E404  step_angle       the angle from one point to the next, in
 *                              [0, 2*pi), which is atan2 with the quadrant
 *                              worked out by hand
 *   H'22F1FC  fp_atan_signed   arctan with the sign put back on
 *   H'22F8F4  fp_atan          the arctan itself
 *
 * step_angle is to the smoother and the hub what step_length (app_geom.c)
 * is: every "still going the same way" test, every turn written into
 * H'0548BA, and the corner measurement itself all come from here.
 *
 * Nothing under these three is native any more: the whole path from a pair
 * of points to an angle is C, and the only thing it stands on is the double
 * library in app_double.c.
 */

#include "app_native.h"

/* ---- H'22F8F4: the arctan ---------------------------------------------
 *
 * A minimax rational in x*x, evaluated in DOUBLE precision, with the
 * argument folded into [0, 1] first:
 *
 *     |v| > 1     x = (|v| - 1) / (|v| + 1)  and  pi/4 is added at the end
 *     |v| == 1    the answer IS pi/4, and nothing else runs
 *     |v| < 1     x = |v|, nothing added
 *
 *     atan(x) = x * ((((C1*x2 + C2)*x2 + C3)*x2 + C4)
 *                    / (((x2 + C5)*x2) + C6))
 *
 * The sign is not this routine's business: it masks bit 31 off at its first
 * instruction and only ever answers for a magnitude. fp_atan_signed above
 * is what puts the sign back.
 *
 * Two shapes are worth keeping as the original has them. The reduction
 * ratio is narrowed to a FLOAT before the polynomial starts, so the whole
 * double-precision evaluation runs on a value that has already lost its low
 * bits -- and x*x is a float multiply, not a double one, for the same
 * reason. And the fold's test is done TWICE: once for the ">" that picks
 * the arm, and again for the "==" that answers pi/4 outright.
 *
 * C4 and C6 differ only in their last six hex digits, which is what makes
 * atan(x)/x tend to 1 as x goes to zero.
 */
#define PI_OVER_4 0x3F490FDBUL

static const u32 D_ONE[2]       = { 0x3FF00000UL, 0x00000000UL };
static const u32 D_MINUS_ONE[2] = { 0xBFF00000UL, 0x00000000UL };

static const u32 AT_C1[2] = { 0xBF857FE4UL, 0x8036540DUL };   /* -0.010498 */
static const u32 AT_C2[2] = { 0x3FD4C891UL, 0x015FC9F0UL };   /*  0.324742 */
static const u32 AT_C3[2] = { 0x4007F802UL, 0xF06E9C4EUL };   /*  2.996099 */
static const u32 AT_C4[2] = { 0x400D1FB6UL, 0xAF7431F5UL };   /*  3.6404852 */
static const u32 AT_C5[2] = { 0x4010D69DUL, 0x4C177D36UL };   /*  4.209584 */
static const u32 AT_C6[2] = { 0x400D1FB6UL, 0xBCF7B02FUL };   /*  3.6404853 */

u32 fp_atan(u32 v)
{
    u32 x = v & 0x7FFFFFFFUL;
    u32 extra;
    u32 x2;
    u32 acc[2], den[2], t[2];

    {
        u32 dv[2];

        d_from_float(dv, x);
        if (!nat_dcmp_gt((u32)dv, (u32)D_ONE)) {
            /* The original converts and compares a second time rather than
             * keeping the flags from the first. */
            u32 dv2[2];

            d_from_float(dv2, x);
            if (nat_dcmp_eq((u32)dv2, (u32)D_ONE))
                return PI_OVER_4;
            extra = 0;
        } else {
            u32 lo[2], hi[2];

            d_from_float(lo, x);
            d_add_copy(lo, D_MINUS_ONE);
            d_from_float(hi, x);
            d_add_copy(hi, D_ONE);
            x = d_to_float(d_div(lo, hi));
            extra = PI_OVER_4;
        }
    }

    x2 = fp_multiply(x, x);

    d_from_float(acc, x2);
    d_mul(acc, AT_C1);
    d_add_copy(acc, AT_C2);
    d_from_float(t, x2); d_mul(acc, t); d_add_copy(acc, AT_C3);
    d_from_float(t, x2); d_mul(acc, t); d_add_copy(acc, AT_C4);

    d_from_float(den, x2);
    d_add_copy(den, AT_C5);
    d_from_float(t, x2); d_mul(den, t); d_add_copy(den, AT_C6);

    d_div(acc, den);
    d_from_float(t, x); d_mul(acc, t);

    return fp_add_sub(extra, d_to_float(acc));
}

/* ---- H'22F1FC: arctan, with the sign ---------------------------------
 *
 * fp_atan below masks its argument's sign bit off before it does anything,
 * so it only ever answers for |v|; this is the wrapper that puts the sign
 * back. The test is not on the float's sign bit, though -- the original
 * widens v to a DOUBLE and compares that against 0.0 through H'2010AC,
 * which is why the reconstruction has to as well.
 *
 * The guard on the flip is worth keeping: the sign is only turned over
 * when the answer's HIGH WORD is non-zero, so an arctan that comes back as
 * zero stays a positive zero rather than becoming H'80000000.
 */
u32 fp_atan_signed(u32 v)
{
    const u32 zero[2] = { 0UL, 0UL };
    u32 dv[2];
    int negative;

    d_from_float(dv, v);
    negative = nat_dcmp_lt((u32)dv, (u32)zero);

    if (negative) {
        u32 r = fp_atan(v);

        if ((u16)(r >> 16) != 0)
            r ^= 0x80000000UL;
        return r;
    }
    return fp_atan(v);
}

/* ---- H'21E404: the angle from one point to the next -------------------
 *
 * atan2 in [0, 2*pi), with the three constants block_reset's caller puts
 * in RAM: H'04E7CA is pi, H'04E7CE is pi/2 and H'04E7D2 is 2*pi.
 *
 * The three axis-aligned cases are settled before any arithmetic happens:
 *
 *   x2 == x1   straight up is pi/2, straight down is pi + pi/2, and a step
 *              that goes nowhere at all is 0
 *   y2 == y1   straight right is 0 and straight left is pi
 *
 * Everything else divides and takes the arctan, and then puts the quadrant
 * back by adding pi or 2*pi. What decides the quadrant is the SLOPE's own
 * sign -- and the original tests it as a signed LONG, not as a float, which
 * works because a float's sign is its top bit. The reconstruction keeps
 * that shape rather than testing the float, because the two disagree on
 * negative zero and the original's reading is the one that counts.
 *
 * The argument order is the one the hub and the smoother both use: x1 in
 * ER6 and the other four stacked, `out` furthest from the return address.
 */
void step_angle(u32 x1, u32 y1, u32 x2, u32 y2, u32 out)
{
    u32 slope;

    if (fp_cmp(x2, x1) == 0) {
        REG32(out) = REG32(0x0004E7CEUL);
        if (fp_cmp(y1, y2) > 0)
            REG32(out) = fp_add_sub(REG32(0x0004E7CAUL),
                                    REG32(0x0004E7CEUL));
        if (fp_cmp(y1, y2) == 0)
            REG32(out) = 0;
        return;
    }

    if (fp_cmp(y1, y2) == 0) {
        REG32(out) = 0;
        if (fp_cmp(x1, x2) > 0)
            REG32(out) = REG32(0x0004E7CAUL);
        return;
    }

    slope = fp_divide(fp_subtract(y2, y1), fp_subtract(x2, x1));
    REG32(out) = fp_atan_signed(slope);

    /* Up and to the left: the second quadrant, so add pi. */
    if ((s32)slope > 0 && fp_cmp(y1, y2) > 0)
        REG32(out) = fp_add_sub(REG32(out), REG32(0x0004E7CAUL));
    /* Down and to the left: the third, so add pi as well. */
    if ((s32)slope < 0 && fp_cmp(y1, y2) < 0)
        REG32(out) = fp_add_sub(REG32(out), REG32(0x0004E7CAUL));
    /* Down and to the right: the fourth, so bring it round by 2*pi. */
    if ((s32)slope < 0 && fp_cmp(y1, y2) > 0)
        REG32(out) = fp_add_sub(REG32(out), REG32(0x0004E7D2UL));
}
