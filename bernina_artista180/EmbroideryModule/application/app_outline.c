/* The two of frame_hub's four arms that carry a run on, rebuilt in C.
 *
 *   H'2225FE  outline_step  the arm for H'04E6A2 / H'04E70A
 *   H'225F4A  satin_step    the arm for H'04E69E
 *
 * They are siblings: both answer "does this step continue the run?" in the
 * word their caller points them at, both shift the same three-deep history
 * down by one when they accept, and both end by measuring the closing
 * angle against H'05EE02. What differs is what they test on the way -- the
 * outline arm compares ANGLES against two windows, the satin arm compares
 * the step's LENGTH against the last one's and keeps a reason code in
 * H'04E6F6 for the hub to read.
 *
 * H'220B20 (33) is still the original's; H'2269AA is rebuilt here as
 * curve_check, because it writes H'04E736 immediately before both arms
 * test it and no case could control that test while it was native.
 */

/* H'2225FE, the outline step.
 *
 * This is the first of the four arms `frame_hub` dispatches a step to, and
 * the one it takes when a run is already under way -- H'04E6A2 or H'04E70A
 * set. It decides whether the step in hand CONTINUES the run or breaks it,
 * and it says so by leaving zero or H'FFFF in the word its caller points
 * it at. The hub reads that word and stops the pass on H'FFFF.
 *
 * Almost everything it does is angles. It keeps a three-deep history of
 * points (H'04E6B6 through H'04E6CA), their angles (H'04E710/H'04E714 and
 * H'04E6AA/H'04E6AE) and their step counts (H'04E6CE/H'04E6D0), shifts that
 * history down by one every time a step is accepted, and compares the new
 * step's direction against what came before at four different tolerances.
 *
 * H'2269AA (115) and H'220B20 (33) are still the original's and are reached
 * natively; everything else it calls -- step_angle, step_length -- is C.
 */

#include "app_native.h"

#define TWO_PI   REG32(0x0004E7D2UL)
#define PI       REG32(0x0004E7CAUL)

#define F3       0x40400000UL
#define F4       0x40800000UL
#define F20      0x41A00000UL
#define F45      0x42340000UL
#define F90      0x42B40000UL
#define F1_5     0x3FC00000UL
#define F0_001   0x3A83126FUL
#define FAR_OFF  0x45DAC000UL           /* 7000.0 */

/* The same index the hub uses; cursor_advance moves the two words it is
 * built from, so it is recomputed at every use. */
static u32 blk_ix(void)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0005BE04UL) << 3)
                                + (u16)((u16)REG16(0x0005BE02UL) << 2));
}

/* The step counter's shortfall, which is what every "give up" path leaves
 * behind for the hub. Two different pairs are used and both appear. */
static void shortfall_from_d2(void)
{
    REG16(0x0004E6F6UL) =
        (u16)(REG16(0x0004E6D8UL) - REG16(0x0004E6D2UL));
}

static void shortfall_from_ce(void)
{
    REG16(0x0004E6F6UL) =
        (u16)(REG16(0x0004E6D8UL) - REG16(0x0004E6CEUL));
}

/* The three-deep history moves down by one. Both arms do this, with the
 * same five tables and the same two-iteration loop; the word pair has a
 * stride of two and the four longword pairs a stride of four. */
static void history_shift(void)
{
    s16 r2, r3;

    for (r2 = 1; !((s32)r2 > 2); r2++) {
        r3 = (s16)(r2 - 1);
        REG16(0x0004E6CEUL + (u32)(s32)(r3 * 2)) =
            REG16(0x0004E6D0UL + (u32)(s32)(r3 * 2));
        REG32(0x0004E6B6UL + (u32)(s32)(r3 * 4)) =
            REG32(0x0004E6BAUL + (u32)(s32)(r3 * 4));
        REG32(0x0004E6C2UL + (u32)(s32)(r3 * 4)) =
            REG32(0x0004E6C6UL + (u32)(s32)(r3 * 4));
        REG32(0x0004E710UL + (u32)(s32)(r3 * 4)) =
            REG32(0x0004E714UL + (u32)(s32)(r3 * 4));
        REG32(0x0004E6AAUL + (u32)(s32)(r3 * 4)) =
            REG32(0x0004E6AEUL + (u32)(s32)(r3 * 4));
    }
}

/* The two indices the per-step tables are addressed by: the flag table at
 * H'056800 and H'0577A0 uses a word stride, the coordinate tables a
 * longword one. */
static u32 flag_ix(void)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0004E6F4UL) << 2)
                                + (u16)((u16)REG16(0x0004E6F2UL) << 1));
}

static u32 turn_ix(void)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0004E6F4UL) << 3)
                                + (u16)((u16)REG16(0x0004E6F2UL) << 2));
}

/* pi with its sign turned over -- the original builds it inline, guarding
 * the flip on the high word being non-zero so a zero stays positive. */
static u32 minus_pi(void)
{
    u32 v = PI;

    if ((u16)(v >> 16) != 0)
        v ^= 0x80000000UL;
    return v;
}

/* An angle brought back into (-pi, pi]: the same eight instructions appear
 * twice in the original, once for each of the two history entries it
 * compares, and both copies are identical. */
static u32 fold_to_pi(u32 a)
{
    if (fp_cmp(minus_pi(), a) > 0)
        a = fp_add_sub(a, TWO_PI);
    if (fp_cmp(a, PI) > 0)
        a = fp_subtract(TWO_PI, a);
    return a;
}

void outline_step(u32 out)
{
    u32 f00 = 0, f04 = 0, f08 = 0, f0C = 0, f10 = 0, f14 = 0, f18 = 0;
    u32 f1C = 0, f24 = 0, f28, f2C, f30, f34, f38, f3C, f40, f44;
    u32 f48, f4C, f50, f54, f58, f20;
    u32 t;
    REG16(out) = 0;
    f50 = fp_multiply(REG32(0x0004E7DAUL), F20);
    f20 = fp_multiply(REG32(0x0004E7DAUL), F45);

    /* Is the turn the hub just measured inside the window? */
    if (fp_cmp(REG32(0x0004E700UL), f20) >= 0
        && fp_cmp(fp_subtract(TWO_PI, f20), REG32(0x0004E700UL)) >= 0)
        goto inside;

    /* ---- outside the window: the run may have to start over ---------- */
    if (REG16(0x0004E70CUL) != 0 && REG16(0x0004E70AUL) != 0)
        goto give_up;

    if ((s16)REG16(0x0004E6D4UL) > 3) {
        step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                   REG32(0x0004E6EAUL), REG32(0x0004E6EEUL), 0x0004E724UL);
        f00 = fp_subtract(REG32(0x0004E724UL), REG32(0x0004E714UL));
        if ((s32)f00 < 0)
            f00 = fp_add_sub(f00, TWO_PI);
        if (fp_cmp(f00, REG32(0x0005EE42UL)) > 0
            && fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE42UL)), f00) > 0)
            goto give_up;
    }

    if (REG16(0x0004E70CUL) != 0) {
        f1C = fp_subtract(REG32(0x0005EE7AUL), REG32(0x0004E6E6UL));
        if ((s32)f1C < 0)
            f1C = fp_add_sub(f1C, TWO_PI);
        if (fp_cmp(f1C, f20) > 0
            && fp_cmp(fp_subtract(TWO_PI, f20), f1C) > 0)
            goto give_up;
    } else {
        REG32(0x0005EE7AUL) = REG32(0x0004E6E6UL);
    }

    REG16(0x0005EE76UL) = 0x0001;
    REG16(0x0004E6A2UL) = 0x0001;
    REG16(0x0004E70CUL) = 0x0001;
    REG16(0x0004E70AUL) = 0;
    return;

    /* ---- inside the window ------------------------------------------- */
inside:
    if (REG16(0x0005EE76UL) != 0)
        step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                   REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f58);

    step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
               REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E724UL);
    REG16(0x0005EE76UL) = 0;

    REG32(0x0004E720UL) =
        fp_subtract(REG32(0x0004E6E6UL), REG32(0x0004E724UL));
    if ((s32)REG32(0x0004E720UL) < 0)
        REG32(0x0004E720UL) = fp_add_sub(REG32(0x0004E720UL), TWO_PI);
    t = fp_subtract(REG32(0x0004E720UL) & 0x7FFFFFFFUL, PI) & 0x7FFFFFFFUL;
    if (fp_cmp(t, f50) > 0)
        goto too_sharp;

check:
    if ((s16)REG16(0x0004E6D4UL) >= 3) {
        f00 = fp_subtract(REG32(0x0004E724UL), REG32(0x0004E714UL));
        if ((s32)f00 < 0)
            f00 = fp_add_sub(f00, TWO_PI);
        if (fp_cmp(f00, REG32(0x0005EE42UL)) > 0
            && fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE42UL)), f00) > 0) {
            shortfall_from_d2();
            goto fail;
        }
    }

    if (REG16(0x0004E6D4UL) == 1) {
        if ((s32)REG32(0x0004E6BAUL) < (s32)FAR_OFF)
            step_angle(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                       REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                       0x0005EE0AUL);
        else
            step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                       REG32(0x0004E6DAUL), REG32(0x0004E6DEUL),
                       0x0005EE0AUL);
    }

    step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
               REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f54);
    step_length(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f4C);

    /* A short step gets three times the tolerance a long one does -- and
     * then NOTHING READS IT. The original's frame slot H'48 is written on
     * both arms and never loaded again; the store is dead and is kept here
     * only because working it out from the disassembly twice is a waste. */
    if ((s32)f4C < (s32)F4)
        f48 = fp_multiply(REG32(0x0005EE52UL), F3);
    else
        f48 = REG32(0x0005EE52UL);
    (void)f48;

    step_length(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f10);

    /* The step's length against the last one's, as a RATIO, and always the
     * smaller over the larger. */
    if (REG32(0x0004E706UL) != 0) {
        if (fp_cmp(REG32(0x0004E706UL), f10) < 0) {
            if (fp_cmp(fp_divide(REG32(0x0004E706UL), f10),
                       REG32(0x0005EE26UL)) < 0) {
                shortfall_from_d2();
                goto fail;
            }
        } else {
            if (fp_cmp(fp_divide(f10, REG32(0x0004E706UL)),
                       REG32(0x0005EE26UL)) < 0) {
                shortfall_from_d2();
                goto fail;
            }
        }
    }

    step_length(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f10);
    if (REG32(0x0004E706UL) != 0) {
        t = fp_subtract(REG32(0x0004E706UL), f10) & 0x7FFFFFFFUL;
        if (fp_cmp(t, REG32(0x0005EE22UL)) > 0) {
            shortfall_from_d2();
            goto fail;
        }
    }

    REG32(0x0004E706UL) = f10;
    curve_check(out);
    if ((s32)REG32(0x0004E736UL) > (s32)F1_5) {
        shortfall_from_d2();
        goto fail;
    }
    if ((s16)REG16(out) < 0) {
        shortfall_from_d2();
        goto fail;
    }

    f24 = F0_001;
    f18 = fp_subtract(REG32(0x0004E724UL), REG32(0x0004E718UL));
    if ((s32)f18 < 0)
        f18 = fp_add_sub(f18, TWO_PI);
    t = fp_subtract(f18, PI) & 0x7FFFFFFFUL;
    if (fp_cmp(t, f24) < 0) {
        shortfall_from_d2();
        goto fail;
    }

    /* ---- the step is accepted ---------------------------------------- */
    REG16(0x0004E6A2UL) = 0x0001;
    REG16(0x0004E70AUL) = 0;
    REG16(0x0004E6D4UL) = (u16)(REG16(0x0004E6D4UL) + 1);

    if ((s16)REG16(0x0004E6D4UL) > 3) {
        step_angle(REG32(0x0004E6B6UL), REG32(0x0004E6C2UL),
                   REG32(0x0004E6BAUL), REG32(0x0004E6C6UL), (u32)&f44);
        step_angle(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                   REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), (u32)&f28);
        step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                   REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f40);

        /* Which way the run is curling, decided once and then held. */
        if (REG16(0x000577A8UL) != 0) {
            f0C = fp_subtract(f44, f28);
            if ((s32)f0C < 0)
                f0C = fp_add_sub(f0C, PI);
            else
                f0C = fp_subtract(f0C, PI);
            REG16(0x0005EE78UL) = ((s32)f0C < 0) ? 0x0001 : 0x0000;
            REG16(0x000577A8UL) = 0;
        }

        f0C = fp_subtract(f28, f40);
        if ((s32)f0C < 0)
            f0C = fp_add_sub(f0C, PI);
        else
            f0C = fp_subtract(f0C, PI);

        if (REG16(0x0005EE78UL) != 0) {
            if (!((s32)f0C > 0)) {
                shortfall_from_ce();
                REG16(0x0004E70CUL) = 0;
                goto fail;
            }
            REG16(0x0005EE78UL) = 0;
        } else {
            if (!((s32)f0C < 0)) {
                shortfall_from_ce();
                REG16(0x0004E70CUL) = 0;
                goto fail;
            }
            REG16(0x0005EE78UL) = 0x0001;
        }
    }

    history_shift();

    REG32(0x0004E6BEUL) = REG32(0x0004E6DAUL);
    REG32(0x0004E6CAUL) = REG32(0x0004E6DEUL);
    REG32(0x0004E718UL) = REG32(0x0004E724UL);
    REG16(0x0004E73CUL) = REG16(0x0004E6D2UL);
    REG16(0x0004E6D2UL) = (u16)(REG16(0x0004E6D8UL) - 1);
    REG16(0x00056800UL + flag_ix()) = 0x0001;

    if ((s16)REG16(0x0004E6D4UL) >= 3) {
        step_angle(REG32(0x0004E6B6UL), REG32(0x0004E6C2UL),
                   REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E6B2UL);
        if (!(fp_cmp(REG32(0x0004E6AAUL), TWO_PI) > 0)) {
            t = fp_subtract(REG32(0x0004E6B2UL), REG32(0x0004E6AAUL))
                & 0x7FFFFFFFUL;
            REG32(0x0005BDF6UL + turn_ix()) = t;
            REG32(0x0004E720UL) = t;
            if (!(fp_cmp(t, REG32(0x0005EE1EUL)) < 0)
                && !(fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE1EUL)),
                            REG32(0x0004E720UL)) < 0)) {
                shortfall_from_ce();
                goto fail;
            }
        }
    }

    if (REG16(0x0004E70CUL) != 0)
        REG16(0x0004E70EUL) = (u16)(REG16(0x0004E70EUL) + 1);
    REG16(0x0004E70CUL) = 0;
    return;

    /* ---- the turn is too sharp for the run to carry on --------------- */
too_sharp:
    if (REG16(0x0004E70AUL) != 0)
        goto give_up;

    f2C = F3;
    if (REG16(0x0004E70CUL) != 0) {
        const u32 args[6] = {
            REG32(0x0004E6EEUL), REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
            REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E728UL
        };

        nat_stk6l(0x00220B20UL, args, REG32(0x0004E6EAUL));

        if (fp_cmp(REG32(0x00059EB6UL + blk_ix()), REG32(0x0005EE16UL)) >= 0)
            goto give_up;
        if (fp_cmp(REG32(0x0004E728UL), f2C) >= 0)
            goto give_up;
        REG16(0x0004E70AUL) = 0x0001;
        if (!((s16)REG16(0x0004E6D4UL) >= 3))
            return;
    } else {
        const u32 args[6] = {
            REG32(0x0004E6EEUL), REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
            REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), 0x0004E728UL
        };

        nat_stk6l(0x00220B20UL, args, REG32(0x0004E6EAUL));

        if (fp_cmp(REG32(0x0004E6E2UL), REG32(0x0005EE16UL)) >= 0)
            goto give_up;
        if (fp_cmp(REG32(0x0004E728UL), f2C) >= 0)
            goto give_up;
        REG16(0x0004E70AUL) = 0x0001;
        if (!((s16)REG16(0x0004E6D4UL) >= 2))
            return;

        step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                   REG32(0x0004E6EAUL), REG32(0x0004E6EEUL), (u32)&f3C);
        step_angle(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                   REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), (u32)&f38);
        REG32(0x0004E720UL) = fp_subtract(f3C, f38);
        if ((s32)REG32(0x0004E720UL) < 0)
            REG32(0x0004E720UL) = fp_add_sub(REG32(0x0004E720UL), TWO_PI);
        f34 = fp_subtract(REG32(0x0004E720UL) & 0x7FFFFFFFUL, PI);
        f30 = fp_multiply(REG32(0x0004E7DAUL), F90);
        if (!(fp_cmp(f34 & 0x7FFFFFFFUL, f30) >= 0))
            return;
    }

    /* Both arms end in the same comparison of two folded angles, written
     * out twice in the original and identical both times. */
    step_angle(REG32(0x0004E6DAUL), REG32(0x0004E6DEUL),
               REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), (u32)&f14);
    f04 = fold_to_pi(fp_subtract(REG32(0x0004E6E6UL), f14));
    f08 = fold_to_pi(fp_subtract(REG32(0x0004E6AEUL), f14));
    if (fp_cmp(f04 & 0x7FFFFFFFUL, f08 & 0x7FFFFFFFUL) >= 0)
        return;
    REG16(0x0004E70AUL) = 0;
    goto check;

    /* ---- the run is broken ------------------------------------------- */
give_up:
    shortfall_from_d2();
    if (!((s16)REG16(0x0004E6D4UL) > 3))
        goto fail;

    step_angle(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
               REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E724UL);
    f00 = fp_subtract(REG32(0x0004E724UL), REG32(0x0004E714UL));
    if ((s32)f00 < 0)
        f00 = fp_add_sub(f00, TWO_PI);
    if (fp_cmp(f00, REG32(0x0005EE42UL)) > 0
        && fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE42UL)), f00) > 0)
        goto fail;

    curve_check(out);
    if ((s16)REG16(out) < 0)
        goto fail;

    step_length(REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f10);
    if (REG32(0x0004E706UL) != 0) {
        t = fp_subtract(REG32(0x0004E706UL), f10) & 0x7FFFFFFFUL;
        (void)fp_cmp(t, REG32(0x0005EE22UL));
    }
    /* Every road out of here ends in the same place: the original's last
     * three branches all land on the store below. */

fail:
    REG16(out) = 0xFFFF;
}

/* ---- H'225F4A: the satin step ----------------------------------------
 *
 * frame_hub's third arm, taken when H'04E69E is set. Where outline_step
 * measures angles against two windows, this one measures the step's
 * LENGTH against the last one's -- as a ratio and as a difference, both
 * ways round so the smaller is always over the larger -- and it leaves a
 * REASON CODE in H'04E6F6 rather than only a shortfall: 1 for a break the
 * length tests found, 2 for one the fallback at the bottom found.
 *
 * There are two length tables and it matters which is which: H'059EB6 is
 * the plan's own length for the step, H'059EAE is the one this arm
 * compares against when it is deciding how far BACK to give up to.
 *
 * The wide arm at the top -- taken when the turn is too far from pi -- is
 * where H'04E6D6 comes from: the step to rewind to, one back normally and
 * two back if the length changed by more than 2.0 or by more than a
 * factor of 0.6.
 */
#define D_HUNDREDTH_HI 0x3F847AE1UL
#define D_HUNDREDTH_LO 0x47AE147BUL
#define F0_6 0x3F19999AUL

static const u32 D_HUNDREDTH[2] = { D_HUNDREDTH_HI, D_HUNDREDTH_LO };
static const u32 D_TWO[2] = { 0x40000000UL, 0x00000000UL };

/* The index of the step BEFORE this one, which is the only place in the
 * tree that indexes the coordinate tables by block minus one. */
static u32 prev_ix(void)
{
    return (u32)(s32)(s16)(u16)(
        (u16)((u16)(REG16(0x0005BE04UL) - 1) << 3)
        + (u16)((u16)REG16(0x0005BE02UL) << 2));
}

/* Is |a - b| more than the double `bound`? */
static int wider_than(u32 a, u32 b, const u32 *bound)
{
    u32 dv[2];

    d_from_float(dv, fp_subtract(a, b) & 0x7FFFFFFFUL);
    return nat_dcmp_gt((u32)dv, (u32)bound);
}

void satin_step(u32 out)
{
    u32 f00, f04, f08 = 0, t;

    REG16(out) = 0;

    /* The turn has to be within a hundredth of a half-circle for this arm
     * to carry the run on at all. */
    t = fp_subtract(REG32(0x0004E700UL), PI) & 0x7FFFFFFFUL;
    if (!(fp_cmp(t, REG32(0x0005EDFAUL)) < 0))
        goto wide;

    /* Which way the run is curling, decided once and then held -- the same
     * shape outline_step has, on a different pair of flags. */
    if (REG16(0x000577A6UL) != 0) {
        f00 = fp_subtract(REG32(0x0004E74EUL), REG32(0x0004E74AUL));
        if ((s32)f00 < 0)
            f00 = fp_add_sub(f00, PI);
        else
            f00 = fp_subtract(f00, PI);
        REG16(0x0005EE7EUL) = ((s32)f00 < 0) ? 0x0001 : 0x0000;
        REG16(0x000577A6UL) = 0;
    }

    f00 = fp_subtract(REG32(0x0004E74AUL),
                      REG32(0x0005297AUL + blk_ix()));
    if ((s32)f00 < 0)
        f00 = fp_add_sub(f00, PI);
    else
        f00 = fp_subtract(f00, PI);

    if (REG16(0x0005EE7EUL) != 0) {
        if ((s32)f00 < 0)
            goto wide;
        REG16(0x0005EE7EUL) = 0;
    } else {
        if ((s32)f00 > 0)
            goto wide;
        REG16(0x0005EE7EUL) = 0x0001;
    }

    /* A turn within a hundredth of pi is no turn at all. */
    {
        u32 dv[2];

        d_from_float(dv, fp_subtract(REG32(0x0004E700UL), PI) & 0x7FFFFFFFUL);
        if (!nat_dcmp_ge((u32)dv, (u32)D_HUNDREDTH)) {
            REG16(0x0004E6F6UL) = 0x0001;
            goto other_reason;
        }
    }

    /* The step's length against the last one's, smaller over larger. */
    if (fp_cmp(REG32(0x00059EB6UL + blk_ix()), REG32(0x0004E6E2UL)) > 0) {
        if (fp_cmp(fp_divide(REG32(0x0004E6E2UL),
                             REG32(0x00059EB6UL + blk_ix())),
                   REG32(0x0005EE2EUL)) < 0) {
            REG16(0x0004E6F6UL) = 0x0001;
            goto other_reason;
        }
    } else {
        if (fp_cmp(fp_divide(REG32(0x00059EB6UL + blk_ix()),
                             REG32(0x0004E6E2UL)),
                   REG32(0x0005EE2EUL)) < 0) {
            REG16(0x0004E6F6UL) = 0x0001;
            goto other_reason;
        }
    }

    /* And as a plain difference. */
    t = fp_subtract(REG32(0x00059EB6UL + blk_ix()), REG32(0x0004E6E2UL))
        & 0x7FFFFFFFUL;
    if (fp_cmp(t, REG32(0x0005EE2AUL)) > 0) {
        REG16(0x0004E6F6UL) = 0x0001;
        goto other_reason;
    }

    f04 = fp_subtract(REG32(0x0004E6E6UL), REG32(0x0004E6FCUL));
    if ((s32)f04 < 0)
        f04 = fp_add_sub(f04, TWO_PI);
    if (fp_cmp(f04, REG32(0x0005EE32UL)) > 0
        && fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE32UL)), f04) > 0) {
        REG16(0x0004E6F6UL) = 0x0001;
        goto other_reason;
    }

    curve_check(out);
    if ((s16)REG16(out) < 0) {
        REG16(0x0004E6F6UL) = 0x0001;
        goto other_reason;
    }

    /* ---- the step is accepted ---------------------------------------- */
    REG16(0x0004E6D4UL) = (u16)(REG16(0x0004E6D4UL) + 1);
    history_shift();

    REG32(0x0004E6BEUL) = REG32(0x0004E6DAUL);
    REG32(0x0004E6CAUL) = REG32(0x0004E6DEUL);
    REG32(0x0004E718UL) = REG32(0x0004E71CUL);
    REG16(0x0004E73CUL) = REG16(0x0004E6D2UL);
    REG16(0x0004E6D2UL) = (u16)(REG16(0x0004E6D8UL) - 1);
    REG16(0x00056800UL + flag_ix()) = 0x0001;

    if ((s16)REG16(0x0004E6D4UL) >= 3) {
        step_angle(REG32(0x0004E6B6UL), REG32(0x0004E6C2UL),
                   REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E6B2UL);
        if (!(fp_cmp(REG32(0x0004E6AAUL), TWO_PI) > 0)) {
            t = fp_subtract(REG32(0x0004E6B2UL), REG32(0x0004E6AAUL))
                & 0x7FFFFFFFUL;
            REG32(0x0005BDF6UL + turn_ix()) = t;
            REG32(0x0004E720UL) = t;
            if (!(fp_cmp(t, REG32(0x0005EE02UL)) < 0)
                && !(fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE02UL)),
                            REG32(0x0004E720UL)) < 0)) {
                REG16(0x000577A0UL + flag_ix()) = 0;
                REG16(0x00058748UL
                      + (u32)(s32)(s16)(u16)((u16)REG16(0x0004E6F2UL) << 1)) =
                    (u16)(REG16(0x00058748UL
                                + (u32)(s32)(s16)(u16)(
                                      (u16)REG16(0x0004E6F2UL) << 1)) + 1);
            }
        }
    }
    return;

    /* ---- the turn is too far from a half-circle ---------------------- */
wide:
    REG16(0x0004E6D6UL) = (u16)(REG16(0x0004E6D8UL) - 1);

    if (wider_than(REG32(0x0004E6E2UL),
                   REG32(0x00059EAEUL + blk_ix()), D_TWO))
        REG16(0x0004E6D6UL) = (u16)(REG16(0x0004E6D8UL) - 2);

    if (fp_cmp(REG32(0x00059EAEUL + blk_ix()), REG32(0x0004E6E2UL)) > 0) {
        if (!((s32)fp_divide(REG32(0x0004E6E2UL),
                             REG32(0x00059EAEUL + blk_ix())) >= (s32)F0_6))
            REG16(0x0004E6D6UL) = (u16)(REG16(0x0004E6D8UL) - 2);
    } else {
        if (!((s32)fp_divide(REG32(0x00059EAEUL + blk_ix()),
                             REG32(0x0004E6E2UL)) >= (s32)F0_6))
            REG16(0x0004E6D6UL) = (u16)(REG16(0x0004E6D8UL) - 2);
    }

    if (!(fp_cmp(REG32(0x0004E6AEUL), TWO_PI) > 0)) {
        step_angle(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                   REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), (u32)&f08);
        t = fp_subtract(f08, REG32(0x0004E6AEUL)) & 0x7FFFFFFFUL;
        REG32(0x0005BDF6UL + turn_ix()) = t;
        REG32(0x0004E720UL) = t;
        if (!(fp_cmp(t, REG32(0x0005EE02UL)) < 0)
            && !(fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE02UL)),
                        REG32(0x0004E720UL)) < 0)) {
            REG16(0x000577A0UL + flag_ix()) = 0;
            REG16(0x00058748UL
                  + (u32)(s32)(s16)(u16)((u16)REG16(0x0004E6F2UL) << 1)) =
                (u16)(REG16(0x00058748UL
                            + (u32)(s32)(s16)(u16)(
                                  (u16)REG16(0x0004E6F2UL) << 1)) + 1);
        }
    }

    step_length(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), 0x0004E706UL);

    if (!(fp_cmp(REG32(0x0004E700UL), REG32(0x0005EE0EUL)) >= 0
          && fp_cmp(fp_subtract(TWO_PI, REG32(0x0005EE0EUL)),
                    REG32(0x0004E700UL)) >= 0)) {
        REG16(0x0004E6A2UL) = 0x0001;
        return;
    }

    {
        const u32 args[6] = {
            REG32(0x0004E6EEUL), REG32(0x0004EAFAUL + prev_ix()),
            REG32(0x00050A3AUL + prev_ix()), REG32(0x0004E6DAUL),
            REG32(0x0004E6DEUL), 0x0004E728UL
        };

        nat_stk6l(0x00220B20UL, args, REG32(0x0004E6EAUL));
    }

    if (fp_cmp(REG32(0x00059EB6UL + blk_ix()), REG32(0x0005EE16UL)) < 0
        && fp_cmp(REG32(0x0004E728UL), REG32(0x0005EE1AUL)) < 0) {
        REG16(0x0004E70AUL) = 0x0001;
        return;
    }

    REG16(0x0004E6F6UL) =
        (u16)(REG16(0x0004E6D8UL) - REG16(0x0004E6D6UL));
    goto broken;

    /* The fallback reason: a length ratio under 0.6 says the run broke
     * because the step CHANGED SIZE, which is reason 2 and overwrites
     * whatever the tests above left. */
other_reason:
    if (fp_cmp(REG32(0x00059EAEUL + blk_ix()), REG32(0x0004E6E2UL)) > 0) {
        if (!((s32)fp_divide(REG32(0x0004E6E2UL),
                             REG32(0x00059EAEUL + blk_ix())) >= (s32)F0_6))
            REG16(0x0004E6F6UL) = 0x0002;
    } else {
        if (!((s32)fp_divide(REG32(0x00059EAEUL + blk_ix()),
                             REG32(0x0004E6E2UL)) >= (s32)F0_6))
            REG16(0x0004E6F6UL) = 0x0002;
    }

broken:
    REG16(out) = 0xFFFF;
}

/* ---- H'2269AA: the curvature check ------------------------------------
 *
 * Both arms above call this immediately before the test that reads
 * H'04E736 -- which is why no case could ever control that test: this
 * routine WRITES H'04E736 on the way past.
 *
 * It keeps a three-deep history of curvature, H'04E72E / H'04E732 /
 * H'04E736, shifts it down by one on the way out, and answers H'FFFF in
 * its caller's word when the newest value is outside the band the two
 * settings H'05EE4A and H'05EE4E scale out of the one before it.
 *
 * There are two arms and they are not symmetric:
 *
 *   H'04E6A2 set    measure BACKWARDS from the current point through the
 *                   two behind it, and flag outright if the new curvature
 *                   is outside the band
 *   H'04E6A2 clear  measure FORWARDS through the next point instead, and
 *                   flag only if the turn at H'04E700 is also more than
 *                   H'05EE5E away from pi -- with two extra bounds,
 *                   H'05EE56 and H'05EE5A, that let a value through the
 *                   band test and into an AVERAGING step instead
 *
 * Both "out of band" exits return WITHOUT shifting the history; the
 * averaging step and every early bail shift it.
 *
 * The two comparisons against 7000.0 are exact equality on the bit
 * pattern (BEQ after CMP.L), not the signed-magnitude test the rest of
 * this block uses for that constant.
 */
void curve_check(u32 out)
{
    u32 t;

    REG16(out) = 0;
    REG32(0x0004E736UL) = 0;

    if ((s16)REG16(0x0004E6D4UL) < 2)
        goto shift;

    if (REG16(0x0004E6A2UL) != 0) {
        if (REG32(0x0004E6BAUL) == FAR_OFF)
            goto shift;
        {
            const u32 args[6] = {
                REG32(0x0004E6DEUL), REG32(0x0004E6BAUL),
                REG32(0x0004E6C6UL), REG32(0x0004E6BEUL),
                REG32(0x0004E6CAUL), 0x0004E736UL
            };

            nat_stk6l(0x00220B20UL, args, REG32(0x0004E6DAUL));
        }
        if (!((s32)REG32(0x0004E732UL) > 0))
            goto shift;

        if (fp_cmp(fp_multiply(REG32(0x0005EE4EUL), REG32(0x0004E732UL)),
                   REG32(0x0004E736UL)) < 0
            || fp_cmp(fp_multiply(REG32(0x0005EE4AUL), REG32(0x0004E732UL)),
                      REG32(0x0004E736UL)) > 0) {
            REG16(out) = 0xFFFF;
            return;
        }
        goto shift;
    }

    /* ---- the forward arm --------------------------------------------- */
    if (REG32(0x0004E6BEUL) == FAR_OFF)
        goto shift;
    if (REG16(0x0004E70AUL) != 0)
        goto shift;
    {
        const u32 args[6] = {
            REG32(0x0004E6EEUL), REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
            REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E736UL
        };

        nat_stk6l(0x00220B20UL, args, REG32(0x0004E6EAUL));
    }
    if (!((s32)REG32(0x0004E72EUL) > 0))
        goto shift;

    if ((!(fp_cmp(fp_multiply(REG32(0x0005EE4EUL), REG32(0x0004E72EUL)),
                  REG32(0x0004E736UL)) >= 0)
         && fp_cmp(REG32(0x0004E736UL), REG32(0x0005EE5AUL)) > 0)
        || (fp_cmp(fp_multiply(REG32(0x0005EE4AUL), REG32(0x0004E72EUL)),
                   REG32(0x0004E736UL)) > 0
            && !(fp_cmp(REG32(0x0004E736UL), REG32(0x0005EE56UL)) >= 0))) {
        /* Out of band -- but only a turn well away from pi is a break. */
        t = fp_subtract(REG32(0x0004E700UL), PI) & 0x7FFFFFFFUL;
        if (fp_cmp(t, REG32(0x0005EE5EUL)) > 0)
            REG16(out) = 0xFFFF;
        return;
    }

    /* In band: the new curvature is averaged with the one before it. */
    REG32(0x0004E736UL) =
        fp_multiply(fp_add_sub(REG32(0x0004E736UL), REG32(0x0004E72EUL)),
                    0x3F000000UL);

shift:
    REG32(0x0004E72EUL) = REG32(0x0004E732UL);
    REG32(0x0004E732UL) = REG32(0x0004E736UL);
}
