/* H'22FB94 / H'22F258 / H'22F8E0 -- the sine and cosine (trig_core, fp_sin,
 * fp_cos).
 *
 * H'22F258 (sin) and H'22F8E0 (cos) are thin wrappers over the shared core
 * H'22FB94: sin passes the angle through with its sign, cos passes |angle|,
 * and each hands the core a flag (0 for sin, 1 for cos) that becomes the
 * starting quadrant. The core reduces the angle to a fraction of a quarter
 * turn -- x * 2/pi, split into an integer quadrant count and a fraction --
 * and evaluates a five-term odd polynomial in that fraction, everything but
 * the polynomial's final product done in DOUBLE precision through the
 * app_double.c helpers, exactly as the original does.
 *
 * The reduction has two arms. For |x|*2/pi <= 65535 the quadrant count fits
 * a single float; above that a Cody-Waite style split keeps the precision.
 * The machine's angles never reach the second arm, but it is reconstructed
 * too and exercised by direct cases. Nothing here is native.
 *
 * The routine is a pure function of the angle, so it is written as ordinary
 * C over local doubles rather than a byte-frame transliteration; the
 * operation ORDER is what the original fixes, and it is preserved call for
 * call.
 */
#include "app_native.h"

/* doubles are stored high word first, the way the helpers read them */
static const u32 D_2_PI[2]   = { 0x3FE45F30UL, 0x6DC9C882UL };  /* 2/pi     */
static const u32 D_QUARTER[2]= { 0x3FD00000UL, 0x00000000UL };  /* 0.25     */
static const u32 D_BIG[2]    = { 0x416312D0UL, 0x00000000UL };  /* 1.0e7    */
static const u32 D_ZERO[2]   = { 0x00000000UL, 0x00000000UL };
static const u32 D_C0[2]     = { 0x3F23DAFFUL, 0x598A924AUL };
static const u32 D_C1[2]     = { 0xBF7324CCUL, 0xABD34CABUL };
static const u32 D_C2[2]     = { 0x3FB4668AUL, 0xF4E6DD01UL };
static const u32 D_C3[2]     = { 0xBFE4ABBCUL, 0x166D9DCFUL };
static const u32 D_C4[2]     = { 0x3FF921FBUL, 0x52060833UL };  /* pi/2     */

static u32 trig_core(u32 angle, u16 flag)
{
    u8  quad = (u8)flag;
    u32 scaled, frac = 0, ipart;
    u32 dt[2], dx[2];

    /* the sign of the angle folds two quadrants in (sin is odd) */
    d_from_float(dt, angle);
    if (!nat_dcmp_ge((u32)dt, (u32)D_ZERO))
        quad = (u8)(quad + 2);

    /* scaled = |angle| * 2/pi, back to a float */
    d_from_float(dt, angle & 0x7FFFFFFFUL);
    d_mul(dt, D_2_PI);
    scaled = d_to_float(dt);

    if ((s32)scaled <= (s32)0x477FFC00L) {
        /* the quadrant count fits a float */
        u32 ni = fp_to_int(scaled);
        u32 nf = fp_from_uint((u32)(u16)ni);
        frac = fp_subtract(scaled, nf);
        quad = (u8)((quad + (u8)ni) & 3);
    } else {
        /* the Cody-Waite arm */
        u32 mf;
        d_from_float(dt, scaled & 0x7FFFFFFFUL);
        if (nat_dcmp_lt((u32)dt, (u32)D_BIG)) {
            u32 nf = fp_from_int((s32)fp_to_int(scaled));
            ipart = nf;
            frac = fp_subtract(scaled, nf);
        } else {
            ipart = scaled;
            frac = 0;
        }
        ipart = fp_add_sub(ipart, fp_from_uint((u32)quad));
        d_from_float(dt, ipart);
        d_mul(dt, D_QUARTER);                 /* dt = ipart / 4 (double) */
        d_from_float(dx, d_to_float(dt) & 0x7FFFFFFFUL);
        if (nat_dcmp_lt((u32)dx, (u32)D_BIG))
            mf = fp_from_int(d_to_long(dt));
        else
            mf = d_to_float(dt);
        /* quadrant = ipart - 4*floor(ipart/4) = ipart mod 4 */
        quad = (u8)fp_to_int(fp_subtract(ipart,
                                         fp_multiply(mf, 0x40800000UL)));
    }

    /* fold the quadrant into the fraction */
    if (quad & 1)
        frac = fp_subtract(0x3F800000UL, frac);
    if (quad > 1 && (u16)(frac >> 16) != 0)
        frac ^= 0x80000000UL;

    /* the odd polynomial, in double until the final narrowing */
    {
        u32 x2 = fp_multiply(frac, frac);
        u32 dp[2];

        d_from_float(dp, x2);          d_mul(dp, D_C0);
        d_add_copy(dp, D_C1);
        d_from_float(dx, x2);          d_mul(dp, dx);
        d_add_copy(dp, D_C2);
        d_from_float(dx, x2);          d_mul(dp, dx);
        d_add_copy(dp, D_C3);
        d_from_float(dx, x2);          d_mul(dp, dx);
        d_add_copy(dp, D_C4);
        d_from_float(dx, frac);        d_mul(dp, dx);
        return d_to_float(dp);
    }
}

/* H'22F258 -- sine: the core with the sign kept and quadrant flag 0. */
u32 fp_sin(u32 x)
{
    return trig_core(x, 0);
}

/* H'22F8E0 -- cosine: the core on |x| with quadrant flag 1. */
u32 fp_cos(u32 x)
{
    return trig_core(x & 0x7FFFFFFFUL, 1);
}
