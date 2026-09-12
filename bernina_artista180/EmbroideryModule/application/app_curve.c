/* H'229790 -- the smoothed-corner stitch emitter (curve_emit).
 *
 * path_smooth (H'224398, app_smooth.c) decides where to cut a plan and,
 * having loaded a cubic's four control points into the eight globals at
 * H'04E78C..H'04E7A8, calls here to lay the corner down as stitches. The
 * four points, each an (x,y) float pair, are
 *
 *     P0 (H'04E78C, H'04E79C)   P1 (H'04E790, H'04E7A0)
 *     P2 (H'04E794, H'04E7A4)   P3 (H'04E798, H'04E7A8)
 *
 * The routine
 *   - scales the four x's by H'05EEB4 and the four y's by H'05EEB8;
 *   - unless H'05EE9A is zero, pushes each coordinate away from the
 *     opposite endpoint by a distance-scaled amount (the perturbation loop
 *     22998C), so a straight run bows out into a curve;
 *   - measures the control polygon -- two chord lengths and the turning
 *     angles at P1 and P2 -- and from them a step count and a per-step
 *     advance;
 *   - walks the curve in that many steps, and at each step hands four
 *     points to move_to_target (H'22A29A): the centreline, one rail, the
 *     centreline again, and the other rail -- a satin rail;
 *   - closes with the polygon's own corners.
 *
 * Everything it calls is C already: step_length (H'220A14, app_geom.c),
 * step_angle (H'21E404, app_angle.c), move_to_target (H'22A29A,
 * app_move.c), the float and double leaves, and fp_sin / fp_cos. Only the
 * double COMPARE H'2010AC stays native, reached through nat_dcmp_ge as
 * everywhere else.
 *
 * The 0x8C-byte frame is a byte buffer; nothing above it is an argument --
 * the routine reads all its inputs from globals and returns nothing. Frame
 * offsets are the ones the SP annotator resolved, not the raw
 * displacements, so the reads and writes that happen while a scratch double
 * is on the stack land where the original's did.
 */
#include "app_native.h"

#define L(o)   (*(u32 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))

/* The eight control coordinates. A(1)=X0, A(2)=X1 .. A(4)=X3 are the x's;
 * A(5)=Y0 .. A(8)=Y3 the y's; A(0) is the word below them (H'04E788), which
 * the perturbation loop reaches as the reflected partner of X3. The index is
 * the original's `value << 2, sign-extended`, i.e. four bytes a slot. */
#define A(k)  REG32(0x0004E788UL + (u32)(s32)(s16)(u16)((u16)(k) << 2))
#define X0    REG32(0x0004E78CUL)
#define Y0    REG32(0x0004E79CUL)
#define X1    REG32(0x0004E790UL)
#define Y1    REG32(0x0004E7A0UL)
#define X2    REG32(0x0004E794UL)
#define Y2    REG32(0x0004E7A4UL)
#define X3    REG32(0x0004E798UL)
#define Y3    REG32(0x0004E7A8UL)

/* +1.0f if (double)(a - b) >= 0, else -1.0f -- the sign of the difference,
 * taken the way the original does it: convert the float difference to a
 * double and compare it against a zero double through H'2010AC. Zero counts
 * as non-negative (the BGE is taken on equal), so it yields +1.0f. */
static u32 diff_sign(u32 a, u32 b)
{
    u32 d[2], zero[2];
    zero[0] = 0;
    zero[1] = 0;
    d_from_float(d, fp_subtract(a, b));
    return nat_dcmp_ge((u32)d, (u32)zero) ? 0x3F800000UL : 0xBF800000UL;
}

/* 0.25 * H'04E7CA >= |chord difference| ?  and the two siblings below it,
 * each building both doubles fresh and comparing through H'2010AC. `hi` is
 * the quarter-turn fraction as a double: H'3FD00000=0.25, 3FE00000=0.5,
 * 3FE80000=0.75. */
static int quarter_ge(u32 hi, u32 abs_diff)
{
    u32 da[2], db[2], c[2];
    c[0] = hi;
    c[1] = 0;
    d_from_float(da, abs_diff);
    d_from_float(db, REG32(0x0004E7CAUL));
    d_mul(db, c);                       /* db = fraction * H'04E7CA */
    return nat_dcmp_ge((u32)db, (u32)da);
}

void curve_emit(void)
{
    u8  fr[0x8C];
    u16 e0, e1, e2, r0, r1, r2;

    REG16(0x0005ECF6UL) = 0;               /* move_to_target's hold-off */
    L(0x00) = REG32(0x0004E7B4UL);

    /* Scale the x's by H'05EEB4 and the y's by H'05EEB8 (2297C2..229896). */
    X0 = fp_multiply(X0, REG32(0x0005EEB4UL));
    X1 = fp_multiply(X1, REG32(0x0005EEB4UL));
    X2 = fp_multiply(X2, REG32(0x0005EEB4UL));
    X3 = fp_multiply(X3, REG32(0x0005EEB4UL));
    Y0 = fp_multiply(Y0, REG32(0x0005EEB8UL));
    Y1 = fp_multiply(Y1, REG32(0x0005EEB8UL));
    Y2 = fp_multiply(Y2, REG32(0x0005EEB8UL));
    Y3 = fp_multiply(Y3, REG32(0x0005EEB8UL));

    if (REG32(0x0005EE9AUL) == 0)          /* 2298AC */
        goto emit_setup;

    /* The two scaled push distances: from the raw H'05EE9A when H'05EE98 is
     * set, otherwise from the P0-P1 and P0-P2 chords (2298B0..229986). */
    if (REG16(0x0005EE98UL) != 0) {
        L(0x28) = REG32(0x0005EE9AUL);
        L(0x24) = REG32(0x0005EE9AUL);
    } else {
        step_length(X0, Y0, X1, Y1, AP(0x14));
        L(0x24) = fp_multiply(L(0x14), REG32(0x0005EE9AUL));
        step_length(X0, Y0, X2, Y2, AP(0x14));
        L(0x28) = fp_multiply(L(0x14), REG32(0x0005EE9AUL));
    }

    /* The perturbation loop (22998C). For E0 = 1..4, with E2 = E0-1 the
     * forward index and R2 = 4-E2 the reflected one, push each x away from
     * its mirror by L(0x28) and each y by L(0x24), the direction taken from
     * the sign of the difference. */
    r2 = 5;
    for (e0 = 1; (s16)e0 <= 4; e0++) {
        e2 = (u16)(e0 - 1);
        r2 = (u16)(r2 - 1);
        A(e2 + 1) = fp_add_sub(A(e2 + 1),
                               fp_multiply(diff_sign(A(e2 + 1), A(r2)),
                                           L(0x28)));
        A(e2 + 5) = fp_add_sub(A(e2 + 5),
                               fp_multiply(diff_sign(A(e2 + 5), A(4 + r2)),
                                           L(0x24)));
    }

emit_setup:                                 /* 229AEE */
    e1 = 1;
    L(0x04) = L(0x00);

    /* The P1-P2 chord: over 4.0 clears the short-segment flag. The *0.8
     * into L(0x04) that follows is immediately overwritten at 229B66 and so
     * has no effect; it is reproduced because the original computes it. */
    step_length(X1, Y1, X2, Y2, AP(0x74));
    if ((s32)L(0x74) > (s32)0x40800000L)    /* 4.0 */
        e1 = 0;
    if (e1 == 0)
        L(0x04) = fp_multiply(L(0x00), 0x3F4CCCCDUL);    /* 0.8 (dead) */
    L(0x04) = L(0x00);                      /* 229B66 */

    /* L(0x08): three quarters of the base, raised to nine tenths when the
     * P1-P3 chord reaches 4.0. */
    L(0x08) = fp_multiply(L(0x00), 0x3F400000UL);        /* 0.75 */
    step_length(X1, Y1, X3, Y3, AP(0x70));
    if ((s32)L(0x70) >= (s32)0x40800000L)
        L(0x08) = fp_multiply(L(0x00), 0x3F666666UL);    /* 0.9 */

    /* The turn at P1: the absolute angle between the P1->P0 and P1->P3
     * headings (229BE8..229C82). */
    step_angle(X1, Y1, X0, Y0, AP(0x88));
    step_angle(X1, Y1, X3, Y3, AP(0x84));
    L(0x10) = fp_subtract(L(0x84), L(0x88)) & 0x7FFFFFFFUL;

    /* Three graded adjustments to L(0x04)/L(0x08) keyed on how the turn
     * compares with quarter, half and three-quarter turns of H'04E7CA. */
    if (quarter_ge(0x3FD00000UL, L(0x10))) {             /* 0.25 */
        L(0x04) = L(0x00);
        if (e1 == 0)
            L(0x04) = fp_multiply(L(0x00), 0x3F4CCCCDUL);/* 0.8 */
    }
    if (!quarter_ge(0x3FE00000UL, L(0x10))) {            /* 0.5 */
        u32 t = fp_subtract(L(0x10),
                            fp_multiply(REG32(0x0004E7CAUL), 0x3F000000UL));
        t = fp_multiply(t, 0x3EA2D0E5UL);                /* 1/pi */
        t = fp_add_sub(t, 0x3F400000UL);                 /* 0.75 */
        L(0x08) = fp_multiply(t, L(0x00));
    }
    if (!quarter_ge(0x3FE80000UL, L(0x10)))              /* 0.75 */
        L(0x08) = L(0x00);

    /* The step count: the larger of the P2-P0 and P2-P3 chords, less
     * L(0x04), over the base, plus 0.8 and truncated (229DF4..229EC8). */
    step_length(X2, Y2, X0, Y0, AP(0x30));
    step_length(X2, Y2, X3, Y3, AP(0x2C));
    L(0x78) = (fp_cmp(L(0x30), L(0x2C)) > 0) ? L(0x30) : L(0x2C);
    L(0x20) = fp_divide(fp_subtract(L(0x78), L(0x04)), L(0x00)) & 0x7FFFFFFFUL;
    r1 = (u16)fp_to_int(fp_add_sub(L(0x20), 0x3F4CCCCDUL));

    /* The satin rail's trigonometry. L(0x64)/L(0x54) advance the
     * centreline along the P2->P1 heading; L(0x5C)/L(0x4C) start the first
     * rail one span out along P1->P2; L(0x80)/L(0x6C) and L(0x7C)/L(0x68)
     * are the rail directions at P2 (229ECA..22A0A8). */
    step_angle(X2, Y2, X1, Y1, AP(0x38));
    step_angle(X1, Y1, X2, Y2, AP(0x40));
    L(0x64) = fp_multiply(fp_cos(L(0x38)), L(0x08));
    L(0x54) = fp_multiply(fp_sin(L(0x38)), L(0x08));
    L(0x44) = fp_multiply(L(0x20), L(0x08));
    L(0x5C) = fp_add_sub(fp_multiply(L(0x44), fp_cos(L(0x40))), X1);
    L(0x4C) = fp_add_sub(fp_multiply(L(0x44), fp_sin(L(0x40))), Y1);
    step_angle(X2, Y2, X0, Y0, AP(0x3C));
    L(0x80) = fp_cos(L(0x3C));
    L(0x6C) = fp_sin(L(0x3C));
    step_angle(X2, Y2, X3, Y3, AP(0x34));
    L(0x7C) = fp_cos(L(0x34));
    L(0x68) = fp_sin(L(0x34));

    /* Walk the curve. At step t = 0,1,.. the centreline is L(0x1C)/L(0x18)
     * and the point along it is L(0x0C); the four emits are centreline,
     * far rail, centreline, near rail (22A0B2..22A200). */
    r0 = 1;
    do {
        u32 t = fp_from_int((u32)(s32)(s16)(u16)(r0 - 1));

        L(0x1C) = fp_add_sub(fp_multiply(t, L(0x64)), L(0x5C));
        L(0x18) = fp_add_sub(fp_multiply(t, L(0x54)), L(0x4C));
        L(0x0C) = fp_add_sub(fp_multiply(t, L(0x00)), L(0x04));
        L(0x60) = fp_add_sub(fp_multiply(L(0x0C), L(0x80)), X2);
        L(0x50) = fp_add_sub(fp_multiply(L(0x0C), L(0x6C)), Y2);
        L(0x58) = fp_add_sub(fp_multiply(L(0x0C), L(0x7C)), X2);
        L(0x48) = fp_add_sub(fp_multiply(L(0x0C), L(0x68)), Y2);

        move_to_target(L(0x1C), L(0x18));
        move_to_target(L(0x58), L(0x48));
        move_to_target(L(0x1C), L(0x18));
        move_to_target(L(0x60), L(0x50));

        r0 = (u16)(r0 + 1);
    } while (!((s16)r0 > (s16)r1));

    /* Close on the polygon corners: P1 always; P2 then P1 again when the
     * short-segment flag is still set; P3 unless H'04E7B8 says otherwise. */
    move_to_target(X1, Y1);
    if (e1 != 0) {
        move_to_target(X2, Y2);
        move_to_target(X1, Y1);
    }
    if (REG16(0x0004E7B8UL) == 0)
        move_to_target(X3, Y3);
}
