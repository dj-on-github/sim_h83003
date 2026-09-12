/* The design's transformed extent, and laying it out on the hoop.
 *
 * H'20398C is the largest routine in the module: reached from main_dispatch,
 * it scales the design record's fields, rotates the four corners of the
 * design's box, works out where that box sits in the hoop, and starts the
 * motion that sews it. This file holds that routine and the small helpers it
 * leans on, rebuilt as they are reached.
 *
 * THE BOUNDING-BOX HELPERS
 * H'207B3E and H'207BAC find the far and near edge of a set of four floats
 * -- the four rotated corner coordinates on one axis -- and push the edge
 * out by ten units of margin. The module hands them the four values the
 * module's way: the first in ER6, the other three stacked, the one nearest
 * the return address read as `@(H'0C,ER7)` once the two-slot prologue is in
 * place. The rebuild takes them as four ordinary arguments; the comparison
 * cases marshal each side its own way.
 */
#include "app_native.h"

/* H'207B3E -- the far edge of four values, plus ten. */
u32 outer_max(u32 v0, u32 v1, u32 v2, u32 v3)
{
    u32 m = v0;

    if (fp_cmp(m, v1) <= 0) m = v1;
    if (fp_cmp(m, v2) <= 0) m = v2;
    if (fp_cmp(m, v3) <= 0) m = v3;
    return fp_add_sub(m, 0x41200000UL);        /* + 10.0 */
}

/* H'207BAC -- the near edge of four values, less ten. */
u32 outer_min(u32 v0, u32 v1, u32 v2, u32 v3)
{
    u32 m = v0;

    if (fp_cmp(m, v1) >= 0) m = v1;
    if (fp_cmp(m, v2) >= 0) m = v2;
    if (fp_cmp(m, v3) >= 0) m = v3;
    return fp_add_sub(m, 0xC1200000UL);        /* - 10.0 */
}

/* H'205388 -- lock a pair to the smaller magnitude.
 *
 * Both *a and *b come back at the SMALLER of their two magnitudes, each
 * keeping its own sign. H'20398C uses it to make the design's box square to
 * whichever side is shorter. The sign is taken as the original does, from a
 * signed compare of the float's bit pattern, so a negative zero counts as
 * negative; the magnitude is the pattern with its top bit cleared.
 *
 * The module hands *a's address in ER6 and *b's stacked; the rebuild takes
 * the two as ordinary pointer arguments. */
void pair_min_mag(u32 a_ptr, u32 b_ptr)
{
    const u32 sa = ((s32)REG32(a_ptr) >= 0) ? 0x3F800000UL : 0xBF800000UL;
    const u32 sb = ((s32)REG32(b_ptr) >= 0) ? 0x3F800000UL : 0xBF800000UL;
    const u32 ma = REG32(a_ptr) & 0x7FFFFFFFUL;
    const u32 mb = REG32(b_ptr) & 0x7FFFFFFFUL;
    const u32 m  = (fp_cmp(ma, mb) < 0) ? ma : mb;

    REG32(a_ptr) = fp_multiply(m, sa);
    REG32(b_ptr) = fp_multiply(m, sb);
}

/* H'208388 -- does the design's rotated box fit the region?
 *
 * The gate H'20398C passes before it starts a sew. It rebuilds the design's
 * box the way the routine proper does -- scale the record's fields, turn the
 * rotation field into radians, put the four corners at +-(the corner angle)
 * and +-(the half-diagonal) about the centre -- and then asks whether all
 * four corners land inside the region [0, H'0203E8] x [0, H'0203EA]. It
 * answers 1 when they do and 0 the moment one does not.
 *
 * The record and the two coordinate tables are addressed exactly as the
 * original does: the item at H'020422 picks a sixteen-byte record at
 * H'02001C and, through the H'0201DC index, a pair of design dimensions in
 * the H'028ECE / H'028F06 tables. The rotation reduction runs through the
 * double helpers, as everywhere. `neg_if` reproduces the original's
 * `negate unless the top word is zero`, which leaves a true zero alone.
 */

/* the record item, and the byte/word fields of its sixteen-byte record */
#define ITEM      REG8(0x00020422UL)
static u32 ib16(void) { return (u32)(s32)(s16)(u16)((u16)ITEM << 4); }
#define REC(f)    REG8(0x0002001CUL + ib16() + (f))
#define RECW(a)   REG16((a) + ib16())

/* negate a float unless its top word is zero (the original's MOV.W E6,E6 /
 * BEQ / XOR #H'8000,E6) */
static u32 neg_if(u32 v)
{
    return ((u16)(v >> 16) != 0) ? (v ^ 0x80000000UL) : v;
}

/* degrees of the rotation field, then radians through the double helpers */
static u32 field_radians(void)
{
    u32 dt[2];
    static const u32 D_PI_180[2] = { 0x3F91DF45UL, 0xA50DE270UL };  /* pi/180 */
    u32 deg = fp_add_sub(fp_multiply(fp_from_uint(REC(6)), 0x40A00000UL),
                         0xC3340000UL);                             /* *5 - 180 */
    d_from_float(dt, deg);
    d_mul(dt, D_PI_180);
    return d_to_float(dt);
}

u8 extent_fits(void)
{
    /* the record's two scale factors, as fraction of fifty */
    const u32 xscale = fp_divide(fp_multiply(fp_from_uint(REC(0)),
                                             0x40000000UL), 0x42C80000UL);
    const u32 yscale = fp_divide(fp_multiply(fp_from_uint(REC(1)),
                                             0x40000000UL), 0x42C80000UL);
    /* the design's two dimensions from the H'028ECE / H'028F06 tables */
    const u32 tbl   = (u32)(s32)(s16)(u16)((u16)REG8(0x000201DCUL + ib16()) << 1);
    const u32 width  = fp_multiply(fp_from_uint(REG16(0x00028ECEUL + tbl)), xscale);
    const u32 height = fp_multiply(fp_from_uint(REG16(0x00028F06UL + tbl)), yscale);

    const u32 rot = field_radians();

    /* the region limits, and the centre the box turns about */
    const u32 xlimit = fp_from_uint(REG16(0x000203E8UL));
    const u32 ylimit = fp_from_uint(REG16(0x000203EAUL));
    const u32 v028 = fp_multiply(fp_from_int((u32)(s32)(s16)RECW(0x00020028UL)),
                                 0x40A00000UL);                     /* * 5 */
    const u32 v02A = fp_multiply(fp_from_int((u32)(s32)(s16)RECW(0x0002002AUL)),
                                 0x40A00000UL);
    const u32 xc = fp_add_sub(fp_divide(xlimit, 0x40000000UL), v028);
    const u32 yc = fp_add_sub(fp_divide(ylimit, 0x40000000UL), v02A);

    /* the corner angle (atan of the aspect) and the half-diagonal */
    u32 ang = 0;
    u32 radius;
    if (width != 0)
        ang = fp_atan_signed(fp_divide(height, width));
    radius = fp_divide(fp_sqrt(fp_add_sub(fp_multiply(height, height),
                                          fp_multiply(width, width))),
                       0x40000000UL);

    /* the four corners: A/B/C/D, each an (x,y) about (xc,yc). The mirror
     * flag (record byte 5) flips which corners take the negated half-
     * diagonal on x. */
    u32 ax, ay, bx, by, cx, cy, dx, dy;

    if (REC(5) == 0) {
        ax = fp_add_sub(fp_multiply(fp_cos(fp_subtract(ang, rot)), radius), xc);
        ay = fp_add_sub(fp_multiply(fp_sin(fp_subtract(ang, rot)), radius), yc);
        bx = fp_add_sub(fp_multiply(fp_cos(fp_subtract(neg_if(ang), rot)), radius), xc);
        by = fp_add_sub(fp_multiply(fp_sin(fp_subtract(neg_if(ang), rot)), radius), yc);
        cx = fp_add_sub(fp_multiply(fp_cos(fp_subtract(ang, rot)), neg_if(radius)), xc);
        cy = fp_add_sub(fp_multiply(fp_sin(fp_subtract(ang, rot)), neg_if(radius)), yc);
        dx = fp_add_sub(fp_multiply(fp_cos(fp_subtract(neg_if(ang), rot)), neg_if(radius)), xc);
        dy = fp_add_sub(fp_multiply(fp_sin(fp_subtract(neg_if(ang), rot)), neg_if(radius)), yc);
    } else {
        ax = fp_add_sub(fp_multiply(neg_if(radius), fp_cos(fp_subtract(ang, rot))), xc);
        ay = fp_add_sub(fp_multiply(fp_sin(fp_subtract(ang, rot)), radius), yc);
        bx = fp_add_sub(fp_multiply(neg_if(radius), fp_cos(fp_subtract(neg_if(ang), rot))), xc);
        by = fp_add_sub(fp_multiply(fp_sin(fp_subtract(neg_if(ang), rot)), radius), yc);
        cx = fp_add_sub(fp_multiply(fp_cos(fp_subtract(ang, rot)), radius), xc);
        cy = fp_add_sub(fp_multiply(neg_if(radius), fp_sin(fp_subtract(ang, rot))), yc);
        dx = fp_add_sub(fp_multiply(fp_cos(fp_subtract(neg_if(ang), rot)), radius), xc);
        dy = fp_add_sub(fp_multiply(neg_if(radius), fp_sin(fp_subtract(neg_if(ang), rot))), yc);
    }

    /* every corner inside [0, xlimit] x [0, ylimit], or the design does not
     * fit and the answer is zero */
    if (fp_cmp(ax, xlimit) > 0) return 0;
    if (fp_cmp(ay, ylimit) > 0) return 0;
    if ((s32)ax < 0) return 0;
    if ((s32)ay < 0) return 0;
    if (fp_cmp(bx, xlimit) > 0) return 0;
    if (fp_cmp(by, ylimit) > 0) return 0;
    if ((s32)bx < 0) return 0;
    if ((s32)by < 0) return 0;
    if (fp_cmp(cx, xlimit) > 0) return 0;
    if (fp_cmp(cy, ylimit) > 0) return 0;
    if ((s32)cx < 0) return 0;
    if ((s32)cy < 0) return 0;
    if (fp_cmp(dx, xlimit) > 0) return 0;
    if (fp_cmp(dy, ylimit) > 0) return 0;
    if ((s32)dx < 0) return 0;
    if ((s32)dy < 0) return 0;
    return 1;
}
