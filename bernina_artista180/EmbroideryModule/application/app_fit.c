/* H'22180A -- the straight-run segment fitter (curve_fit).
 *
 * The largest routine under the screen block: plan_sweep and H'21EDxx hand
 * it a run of the plan and it fits a smoothed segment, leaning on six
 * routines that are still the original's -- H'226C12, H'228248, H'22703E,
 * H'22EA74, H'22A3E6 and H'220C3A -- reached through the fit_* thunks in
 * app_native.h. The float ops, step_angle, offset_from_line, plan_index and
 * plan_step it also calls are C.
 *
 * Deliberately literal: the original's 212-byte frame is a byte buffer `fr`
 * and every @(disp,ER7) access is translated by the offset the SP-tracker
 * gave, so the several interleaved five-entry tables are reproduced rather
 * than re-interpreted. The frame is inside the window the comparison
 * excludes, so what is checked is the globals it writes and the words it
 * leaves at its out-parameters. Register temporaries keep their H8 names.
 * Labels are named for the original's addresses.
 *
 * See EmbroideryModule/H22180A_reconstruction_notes.md.
 */
#include "app_native.h"

#define NOWHERE 0x46EA6000UL
#define L(o)   (*(u32 *)(fr + (o)))
#define UW(o)  (*(u16 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))
#define IDX(hi, lo) ((u32)(u16)((u16)((u16)REG16(hi) << 3) + \
                                (u16)((u16)REG16(lo) << 2)))

void curve_fit(u16 ix, u32 run_end_ptr, u32 spare_ptr, u32 w14_ptr,
               u32 flag_ptr, u16 mode)
{
    u8 fr[0xE0];
    u16 r2, e1, e2, cur;

    (void)w14_ptr;

    if (mode != 0)
        REG32(0x0005EEC4UL) = 0;
    UW(0x5E) = 0; L(0x60) = 0; UW(0x5C) = 0;
    L(0x56) = 0; L(0x42) = 0; L(0x52) = 0; L(0x7E) = 0; L(0x6C) = 0;
    L(0x46) = 0; L(0x22) = 0; L(0x1A) = 0; L(0x02) = 0; L(0x0A) = 0;
    L(0x12) = 0; L(0x2E) = 0; L(0x26) = 0; L(0x1E) = 0; L(0x06) = 0;
    L(0x0E) = 0; L(0x16) = 0; L(0x32) = 0;

    for (r2 = 1; !((s16)r2 > 5); r2 = (u16)(r2 + 1)) {
        e2 = (u16)(r2 - 1);
        L(0x84 + 8 * e2) = NOWHERE;
        L(0xAC + 8 * e2) = NOWHERE;
        L(0x88 + 8 * e2) = NOWHERE;
        L(0xB0 + 8 * e2) = NOWHERE;
    }

    UW(0x3C) = 0; UW(0x36) = 0; UW(0x3E) = 0; UW(0x38) = 0;
    UW(0x40) = 0; UW(0x3A) = 0;
    UW(0x82) = 1;
    REG32(0x0005ED44UL) = NOWHERE; REG32(0x0005ED48UL) = NOWHERE;
    REG32(0x0005ED4CUL) = NOWHERE; REG32(0x0005ED50UL) = NOWHERE;
    REG32(0x0005ED54UL) = 0x3F800000UL; REG32(0x0005ED58UL) = 0x3F800000UL;
    REG16(0x0005ED60UL) = 0;
    UW(0x5C) = 1;
    L(0x4E) = 0; L(0x4A) = 0; L(0x2A) = 0; L(0x64) = 0;
    L(0x68) = 0x3F666666UL;
    UW(0x00) = 1;
    e1 = 1;
    UW(0x5A) = (u16)(ix - 1);

    UW(0x7C) = 2;
    plan_index(UW(0x5A), 0x0005BE02UL, 0x0005BE04UL);
    REG16(0x0005BE06UL) = UW(0x7C);
    REG16(0x0005BE08UL) = (u16)(REG16(spare_ptr) - 1);

    {
        const u32 a[8] = { run_end_ptr, AP(0x84), AP(0xAC), (u32)UW(0x00),
                           AP(0x5C), AP(0x3C), AP(0x36), flag_ptr };
        fit_226C12(AP(0x5A), a);
    }

    if (!((s16)REG16(run_end_ptr) > (s16)ix)) {
        REG16(flag_ptr) = 0xFFFF;
        goto out;
    }
    if ((s16)REG16(flag_ptr) < 0)
        goto out;

    /* seed the two working slots from the fitter's first record */
    for (r2 = 1; !((s16)r2 > 2); r2 = (u16)(r2 + 1)) {
        e2 = (u16)(r2 - 1);
        UW(0x3C + 2 * e2) = 0;
        UW(0x36 + 2 * e2) = 0;
        L(0x22 + 4 * e2) = L(0x7C + 8 * UW(0x00) + 4 * e2);
        L(0x1A + 4 * e2) = L(0xA4 + 8 * UW(0x00) + 4 * e2);
        L(0x02 + 4 * e2) = 0;
    }

L221B58:
    for (r2 = 1; !((s16)r2 > 2); r2 = (u16)(r2 + 1)) {
        u16 r0;

        e2 = (u16)(r2 - 1);
        for (r0 = 1; !((s16)r0 > 2); r0 = (u16)(r0 + 1)) {
            u16 e0 = (u16)(r0 - 1);
            UW(0x3C + 2 * e0) = UW(0x3E + 2 * e0);
            UW(0x36 + 2 * e0) = UW(0x38 + 2 * e0);
        }
        UW(0x40) = REG16(0x0005BE02UL);
        UW(0x3A) = REG16(0x0005BE04UL);
        plan_step(0, REG16(run_end_ptr), AP(0x5A), 0x0005BE02UL,
                  0x0005BE04UL, 0x0005BE06UL, 0x0005BE08UL, flag_ptr);

        if (!((s16)REG16(flag_ptr) >= 0)) {
            if (r2 == 2) {
                REG16(0x0005ED60UL) = 1;
                {
                    const u32 a[9] = { AP(0x4A), (u32)UW(0x00), (u32)e1,
                                       AP(0x84), AP(0xAC), AP(0x22),
                                       AP(0x1A), AP(0x0A), AP(0x12) };
                    fit_22703E(AP(0x4E), a);
                }
                if ((s32)REG32(0x0005EDF2UL) > (s32)0x3F800000L &&
                    fp_cmp(L(0x64), L(0x68)) < 0) {
                    const u32 a[8] = { L(0x4A), L(0x64), L(0x68), AP(0x84),
                                       AP(0xAC), (u32)UW(0x00), AP(0x0A),
                                       AP(0x12) };
                    fit_22EA74(L(0x4E), a);
                }
                goto L221F8E;
            }
            goto L222568;
        }

        /* advance: pull the next plan point into the working slot */
        if (!((s32)REG32(0x0004EAFAUL + IDX(0x0005BE04UL, 0x0005BE02UL))
              < (s32)NOWHERE))
            goto L222568;
        {
            u32 pix = IDX(0x0005BE04UL, 0x0005BE02UL);
            L(0x0A + 4 * e2) = fp_multiply(REG32(0x0004EAFAUL + pix),
                                           REG32(0x0005EEB4UL));
            L(0x12 + 4 * e2) = fp_multiply(REG32(0x00050A3AUL + pix),
                                           REG32(0x0005EEB8UL));
        }
        REG32(0x0005ECF8UL) = REG32(0x0005ECECUL);
        REG32(0x0005ECFCUL) = REG32(0x0005ECF0UL);
        REG32(0x0005ECECUL) = L(0x0A + 4 * e2);
        REG32(0x0005ECF0UL) = L(0x12 + 4 * e2);
    }

    /* after the pass loop */
    if (!((s16)REG16(run_end_ptr) > (s16)UW(0x5A))) {
        if (REG16(0x0005ED62UL) != 0)
            REG16(0x0005ED62UL) = 0;
    }
    {
        const u32 a[8] = { AP(0x36), AP(0x56), AP(0x84), AP(0xAC), AP(0x4E),
                           AP(0x4A), AP(0x2A), AP(0x64) };
        fit_228248(AP(0x3C), a);
    }

    if (mode != 0) {
        u32 t;
        t = fp_multiply(L(0x4A), REG32(0x0005EE8CUL));
        t = fp_add_sub(t, fp_multiply(L(0x4E), REG32(0x0005EE8CUL)));
        t = fp_multiply(t, 0x3F000000UL);
        t = fp_add_sub(L(0x60), t);
        UW(0x5E) = (u16)(UW(0x5E) + 1);
        L(0x60) = t;                       /* the running sum stays here */
        /* the sum over the running count is what H'05EEC4 receives */
        REG32(0x0005EEC4UL) =
            fp_divide(L(0x60), fp_from_int((u32)(s32)(s16)UW(0x5E)));
    }
    if (mode == 0 && REG16(0x0004E6A2UL) != 0)
        L(0x2A) = REG32(0x0005EEC4UL);
    if (UW(0x5C) != 0 && REG16(0x0005ED64UL) != 0) {
        UW(0x5C) = 0;
        REG16(0x0005ED64UL) = 0;
    }

L221F8E:
    {
        u32 mx = (fp_cmp(L(0x02), L(0x06)) > 0) ? L(0x02) : L(0x06);
        L(0x42) = mx;
        if (fp_cmp(mx, L(0x2A)) < 0)
            goto L222122;
    }
    if ((s32)L(0x2A) <= 0)
        goto L222122;

    /* ring advance */
    e1 = UW(0x00);
    cur = (u16)(e1 + 1);
    UW(0x00) = cur;
    if ((s16)cur > 5)
        UW(0x00) = (u16)(cur - 5);

    if (mode == 0) {
        cur = UW(0x00);
        if ((s32)L(0x7C + 8 * cur) < (s32)NOWHERE) {
            const u32 a[4] = { AP(0x7C + 8 * cur), AP(0xA4 + 8 * cur),
                               AP(0x80 + 8 * cur), AP(0xA8 + 8 * cur) };
            fit_22A3E6(a);
        }
    }

    for (r2 = 1; !((s16)r2 > 2); r2 = (u16)(r2 + 1)) {
        e2 = (u16)(r2 - 1);
        cur = UW(0x00);
        L(0x7C + 8 * cur + 4 * e2) = L(0x22 + 4 * e2);
        L(0xA4 + 8 * cur + 4 * e2) = L(0x1A + 4 * e2);
        L(0x02 + 4 * e2) = 0;
    }
    {
        u32 mx = (fp_cmp(L(0x02), L(0x06)) > 0) ? L(0x02) : L(0x06);
        L(0x42) = mx;
    }

L222122:
    if (REG16(0x0005ED60UL) == 0)
        step_angle(L(0x0E), L(0x16), L(0x0A), L(0x12), AP(0x56));

    cur = UW(0x00);
    offset_from_line(L(0x7C + 8 * cur), L(0xA4 + 8 * cur),
                     L(0x0A), L(0x12), L(0x56), AP(0x2E));
    cur = UW(0x00);
    offset_from_line(L(0x80 + 8 * cur), L(0xA8 + 8 * cur),
                     L(0x0E), L(0x16), L(0x56), AP(0x32));

    {
        u32 mx = (fp_cmp(L(0x2E), L(0x32)) > 0) ? L(0x2E) : L(0x32);
        L(0x52) = mx;
        if (!(fp_cmp(mx, L(0x2A)) >= 0))
            goto L2224E8;
    }

    e1 = UW(0x00);
    cur = (u16)(e1 + 1);
    UW(0x00) = cur;
    if ((s16)cur > 5)
        UW(0x00) = (u16)(cur - 5);

    if (mode == 0) {
        cur = UW(0x00);
        if ((s32)L(0x7C + 8 * cur) < (s32)NOWHERE) {
            const u32 a[4] = { AP(0x7C + 8 * cur), AP(0xA4 + 8 * cur),
                               AP(0x80 + 8 * cur), AP(0xA8 + 8 * cur) };
            fit_22A3E6(a);
        }
    }

    L(0x6C) = fp_subtract(L(0x52), L(0x42));
    if ((s32)L(0x6C) > 0) {
        u32 num = fp_subtract(L(0x2A), L(0x42));
        u32 den = fp_subtract(L(0x52), L(0x42));
        L(0x46) = fp_divide(num, den);
    } else {
        L(0x46) = 0;
    }

    /* The interpolation. Two of the four frame reads here are made with a
     * longword PUSHED -- the ring-slot pointer at H'2223AA and H'222412 --
     * so their @(disp,ER7) is four short of the slot it names: @(H'26) and
     * @(H'1E) are L(0x22) and L(0x1A), the working point, not L(0x26) and
     * L(0x1E). The first version read the latter and interpolated the x
     * against the y (and the y against the threshold), which only shows
     * once the refinement runs on real geometry: a random-seed search found
     * it, with H'04E69E set so plan_step goes straight on. */
    for (r2 = 1; !((s16)r2 > 2); r2 = (u16)(r2 + 1)) {
        u32 t;
        e2 = (u16)(r2 - 1);
        cur = UW(0x00);
        t = fp_subtract(L(0x0A + 4 * e2), L(0x22 + 4 * e2));
        t = fp_multiply(t, L(0x46));
        t = fp_add_sub(t, L(0x22 + 4 * e2));
        L(0x7C + 8 * cur + 4 * e2) = t;
        t = fp_subtract(L(0x12 + 4 * e2), L(0x1A + 4 * e2));
        t = fp_multiply(t, L(0x46));
        t = fp_add_sub(t, L(0x1A + 4 * e2));
        L(0xA4 + 8 * cur + 4 * e2) = t;
        L(0x22 + 4 * e2) = L(0x7C + 8 * cur + 4 * e2);
        L(0x1A + 4 * e2) = L(0xA4 + 8 * cur + 4 * e2);
        L(0x02 + 4 * e2) = 0;
    }

    if ((s32)L(0x2A) > (s32)0x3DB851ECL && (s32)L(0x46) > 0)
        goto L221F8E;

L2224E8:
    for (r2 = 1; !((s16)r2 > 2); r2 = (u16)(r2 + 1)) {
        e2 = (u16)(r2 - 1);
        L(0x22 + 4 * e2) = L(0x0A + 4 * e2);
        L(0x1A + 4 * e2) = L(0x12 + 4 * e2);
        L(0x02 + 4 * e2) = L(0x2E + 4 * e2);
    }
    if (REG16(0x0005ED60UL) == 0)
        goto L221B58;

L222568:
    if (mode == 0) {
        const u32 a[7] = { AP(0x00), AP(0x2A), AP(0x22), AP(0x1A), AP(0x02),
                           AP(0x84), AP(0xAC) };
        fit_220C3A((u32)REG16(0x0005ED60UL), a);
    }

out:
    REG16(spare_ptr) = 0;
    (void)e1; (void)cur;
}
