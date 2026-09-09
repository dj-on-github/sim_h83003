/* H'2225FE, the outline step, rebuilt in C.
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
    s16 r2, r3;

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
    nat_a(0x002269AAUL, out);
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

    /* The history shifts down by one. */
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

    REG32(0x0004E6BEUL) = REG32(0x0004E6DAUL);
    REG32(0x0004E6CAUL) = REG32(0x0004E6DEUL);
    REG32(0x0004E718UL) = REG32(0x0004E724UL);
    REG16(0x0004E73CUL) = REG16(0x0004E6D2UL);
    REG16(0x0004E6D2UL) = (u16)(REG16(0x0004E6D8UL) - 1);
    REG16(0x00056800UL
          + (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0004E6F4UL) << 2)
                                 + (u16)((u16)REG16(0x0004E6F2UL) << 1)))
        = 0x0001;

    if ((s16)REG16(0x0004E6D4UL) >= 3) {
        step_angle(REG32(0x0004E6B6UL), REG32(0x0004E6C2UL),
                   REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E6B2UL);
        if (!(fp_cmp(REG32(0x0004E6AAUL), TWO_PI) > 0)) {
            t = fp_subtract(REG32(0x0004E6B2UL), REG32(0x0004E6AAUL))
                & 0x7FFFFFFFUL;
            REG32(0x0005BDF6UL
                  + (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0004E6F4UL) << 3)
                                         + (u16)((u16)REG16(0x0004E6F2UL)
                                                 << 2))) = t;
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

    nat_a(0x002269AAUL, out);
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
