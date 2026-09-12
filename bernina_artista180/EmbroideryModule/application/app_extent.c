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
