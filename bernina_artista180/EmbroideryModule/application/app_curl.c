/* H'22C32C -- the narrow arm's curl classifier (narrow_fit).
 *
 * plan_sweep's narrow arm hands this two ratios (f0C, f08), a run length
 * (w1E) and a few out-parameters, and it walks the plan cursor H'05BE04
 * classifying the run's curvature.  It fills the per-step curvature-scale
 * table at H'058F1A and the flag table at H'05874C, sets the curl-direction
 * flags H'059EBE / H'059EC0, writes a reason code through *w12 (3/2/1/FFFF)
 * and a step index through *w04, and leaves the running length in EE72
 * (H'05EE72).  The one routine it still shares with the original is
 * H'22E4AE, reached through fit_22E4AE in app_native.h; step_length,
 * step_angle and the float ops are C.
 *
 * The tables it indexes are globals, so the routine is largely direct; the
 * 0x3A-byte local frame is modelled as a byte buffer `fr` for a handful of
 * scalars.  The H8 registers R0/R1/E0/E1 the routine keeps live across the
 * body are the locals r0/r1/e0/e1.  f+5A..f+6C are the caller's stacked
 * arguments (parameters here) and f+3A is the saved &w10 (w10_ptr), so
 * those live outside `fr`.  Labels carry the original addresses; every
 * comparison mirrors the asm branch condition literally -- fp_cmp(a,b)
 * keeps the operand order the JSR saw -- so the reversed-operand traps of
 * the first draft cannot recur.
 */
#include "app_native.h"

#define L(o)   (*(u32 *)(fr + (o)))
#define UW(o)  (*(u16 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))

#define BE04   REG16(0x0005BE04UL)
#define EE72   REG32(0x0005EE72UL)
#define TWO_PI REG32(0x0004E7D2UL)
#define EE3A   REG32(0x0005EE3AUL)
#define EE46   REG32(0x0005EE46UL)
#define P95    0x3F733333UL          /* 0.95 */

static u32 ix8(u16 blk, u16 p)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)blk << 3) + (u16)((u16)p << 2));
}
static u32 ix2(u16 x) { return (u32)(s32)(s16)(u16)((u16)((u16)x << 1)); }
static u32 ix4(u16 x) { return (u32)(s32)(s16)(u16)((u16)((u16)x << 2)); }

#define G6(blk, p)  REG32(0x00059EB6UL + ix8((blk), (p)))
#define GE(blk, p)  REG32(0x00059EBEUL + ix8((blk), (p)))
#define X(blk, p)   REG32(0x0004EAFAUL + ix8((blk), (p)))
#define Y(blk, p)   REG32(0x00050A3AUL + ix8((blk), (p)))
#define SC(x)       REG32(0x00058F1AUL + ix4((x)))   /* 058F1A scale table */
#define FL(x)       REG16(0x0005874CUL + ix2((x)))   /* 05874C flag table  */

void narrow_fit(u32 w10_ptr, u16 w1E, u32 f0C, u32 f08, u32 w04_ptr,
                u32 w12_ptr, u32 count_ptr)
{
    u8  fr[0x40];
    u16 w5a = w1E;                 /* f+5A: the run length / loop bound */
    u16 r0, r1 = 0, e0 = 0, e1;
    unsigned i;

    /* prologue: the frame is excluded from the comparison, so only the net
     * state of the slots read before being written matters -- zeroing the
     * whole buffer then stamping f+26/f+30 reproduces it. */
    for (i = 0; i < sizeof fr; i++) fr[i] = 0;
    UW(0x26) = 1;
    UW(0x30) = 2;
    EE72 = 0;
    REG16(w12_ptr) = 0;

    /* choose (r0, e1) = ordering of the two ratios, or bail to FFFF ----- */
    if (fp_cmp(f0C, EE3A) > 0 || fp_cmp(f0C, f08) > 0) {
        if (fp_cmp(f08, EE3A) > 0 || fp_cmp(f08, f0C) > 0)
            goto L22D038;
        r0 = UW(0x30);             /* 2 */
        e1 = UW(0x26);             /* 1 */
    } else {
        r0 = UW(0x26);             /* 1 */
        e1 = UW(0x30);             /* 2 */
    }

    if (e1 == 1 && (s32)f08 == 0)
        UW(0x1C) = 1;
    if (e1 == 2 && (s32)f0C == 0)
        UW(0x1C) = 1;
    if (UW(0x1C) != 0)
        goto L22C79E;

    /* seed L04 (e1 ratio) and L00 (r0 ratio) at the cursor -------------- */
    BE04 = REG16(w10_ptr);
    if (L(0x04) != 0) goto L22C4C0;
    L(0x04) = G6(BE04, e1);
    if (L(0x04) != 0) goto L22C4C0;
    L(0x04) = GE(BE04, e1);
L22C4C0:
    L(0x00) = G6(BE04, r0);

    /* ---- the two-pointer divergence scan ----------------------------- */
L22C4E4:
    BE04 = (u16)(BE04 + 1);
    if (!((s16)BE04 <= (s16)w5a)) goto L22CF5C;
    if ((s16)BE04 >= (s16)w5a) goto L22C572;
    if (fp_cmp(G6(BE04, e1), fp_multiply(L(0x04), P95)) >= 0) goto L22C572;
    if (fp_cmp(G6(BE04, e1), GE(BE04, e1)) >= 0) goto L22C572;
    goto L22C63E;
L22C572:
    if ((s16)BE04 >= (s16)w5a) goto L22C5F0;
    if (fp_cmp(G6(BE04, r0), fp_multiply(L(0x00), P95)) >= 0) goto L22C5F0;
    if (fp_cmp(G6(BE04, r0), GE(BE04, r0)) >= 0) goto L22C5F0;
    goto L22C6E4;
L22C5F0:
    L(0x04) = G6(BE04, e1);
    L(0x00) = G6(BE04, r0);
    goto L22C4E4;

    /* divergence on the e1 pointer: step one back and confirm ---------- */
L22C63E:
    if (e1 == 1) { e0 = 2; BE04 = (u16)(BE04 - 1); } else { e0 = 1; }
    if (!((s16)BE04 > 0)) goto L22C79E;
    if (fp_cmp(G6(BE04, e0), fp_multiply(L(0x04), P95)) >= 0) goto L22C79E;
    if (fp_cmp(G6(BE04, e0), GE(BE04, e0)) >= 0) goto L22C79E;
    goto L22C786;

    /* divergence on the r0 pointer ------------------------------------- */
L22C6E4:
    if (r0 == 1) { e0 = 2; BE04 = (u16)(BE04 - 1); } else { e0 = 1; }
    if (!((s16)BE04 > 0)) goto L22C79E;
    if (fp_cmp(G6(BE04, e0), fp_multiply(L(0x00), P95)) >= 0) goto L22C79E;
    if (fp_cmp(G6(BE04, e0), GE(BE04, e0)) >= 0) goto L22C79E;
    goto L22C786;

    /* swap the two ratio roles ----------------------------------------- */
L22C786:
    if (e1 == 1) { e1 = 2; r0 = 1; } else { e1 = 1; r0 = 2; }

    /* ------- second pass: fill the scale/flag tables ------------------ */
L22C79E:
    if ((u16)(w5a << 1) != REG16(count_ptr))
        UW(0x32) = 1;
    r1 = 0;
    EE72 = 0;
    L(0x00) = 0;
    UW(0x0C) = w5a;
    {
        u16 b0 = REG16(w10_ptr);
        FL(b0) = 1;
        SC(b0) = 0x3F800000UL;
        BE04 = b0;
    }
    L(0x14) = X(BE04, e1);
    L(0x10) = Y(BE04, e1);
    EE72 = G6(BE04, e1);
    if (EE72 == 0)
        step_length(X(BE04, e1), Y(BE04, e1), X(BE04, r0), Y(BE04, r0),
                    0x0005EE72UL);
    L(0x00) = G6(BE04, r0);
    L(0x18) = 0x4158FAB8UL;

L22C8F8:
    BE04 = (u16)(BE04 + 1);
    if (!((s16)BE04 <= (s16)w5a)) goto L22CF5C;
    FL(BE04) = 0;
    if ((s16)BE04 < (s16)w5a) {
        if (fp_cmp(G6(BE04, e1), fp_multiply(EE72, P95)) < 0) {
            if (fp_cmp(G6(BE04, e1), GE(BE04, e1)) < 0)
                goto L22CF38;
        }
    }
    if (UW(0x32) != 0) {
        if (fp_cmp(G6(BE04, e1), fp_multiply(EE72, P95)) < 0) {
            if (fp_cmp(G6(BE04, e1), GE(BE04, e1)) < 0)
                goto L22CF38;
        }
    }

    /* distance from the anchor and from the previous r0 point ---------- */
    step_length(X(BE04, e1), Y(BE04, e1), L(0x14), L(0x10), AP(0x28));
    step_length(X(BE04, r0), Y(BE04, r0),
                REG32(0x0004EAF2UL + ix8(BE04, r0)),
                REG32(0x00050A32UL + ix8(BE04, r0)), AP(0x1E));
    L(0x2C) = fp_subtract(L(0x1E), L(0x28));
    {
        u32 t = fp_from_int((u32)(s32)(s16)r1);
        t = fp_multiply(t, 0x3E800000UL);            /* *0.25 */
        t = fp_add_sub(t, 0x3F800000UL);             /* +1.0  */
        t = fp_multiply(t, L(0x1E));
        if (fp_cmp(t, L(0x2C)) <= 0)
            goto L22CEFE;
    }

    /* angle test against the anchor direction -------------------------- */
    step_angle(L(0x14), L(0x10), X(BE04, e1), Y(BE04, e1), AP(0x22));
    if (!(fp_cmp(L(0x18), TWO_PI) > 0)) {
        L(0x08) = fp_subtract(L(0x22), L(0x18));
        if ((s32)L(0x08) < 0)
            L(0x08) = fp_add_sub(L(0x08), TWO_PI);
        if (fp_cmp(L(0x08), EE46) < 0)
            goto L22CBF2;
        if (fp_cmp(fp_subtract(TWO_PI, EE46), L(0x08)) < 0)
            goto L22CBF2;
        goto L22D038;
    }

    /* accept the point: flag it, average the ratios, back-scan --------- */
L22CBF2:
    FL(BE04) = 1;
    SC(BE04) = 0x3F800000UL;
    UW(0x34) = 1;
    if (EE72 == 0)
        EE72 = G6(BE04, e1);
    else
        EE72 = fp_divide(fp_add_sub(G6(BE04, e1), EE72), 0x40000000UL);
    if (L(0x00) == 0)
        L(0x00) = G6(BE04, r0);
    else
        L(0x00) = fp_divide(fp_add_sub(G6(BE04, r0), L(0x00)), 0x40000000UL);
    UW(0x36) = 0;

L22CD06:
    if (!((s16)r1 > 0)) goto L22CE7E;
    if (UW(0x1C) != 0) goto L22CE06;
    if (UW(0x36) != 0) goto L22CE06;
    UW(0x36) = 1;
    if (e1 == 1) { e0 = 2; UW(0x0E) = (u16)((u16)(BE04 - r1) - 1); }
    else         { e0 = 1; UW(0x0E) = (u16)(BE04 - r1); }
    if (!((s16)UW(0x0E) > 0)) goto L22CE06;
    if (!((s16)(u16)(UW(0x0E) - REG16(w10_ptr)) > 1)) goto L22CE06;
    if (fp_cmp(G6(UW(0x0E), e0), fp_multiply(L(0x00), P95)) >= 0) goto L22CE06;
    if (fp_cmp(G6(UW(0x0E), e0), GE(UW(0x0E), e0)) >= 0) goto L22CE06;
    /* 22CDE0: a sharper divergence lies behind us -- report it */
    UW(0x0C) = (u16)(BE04 - r1);
    REG16(w04_ptr) = (u16)((u16)(BE04 - r1) << 1);
    REG16(w12_ptr) = 3;
    goto L22CFE8;
L22CE06:
    {
        u16 back = (u16)(BE04 - r1);
        SC(back) = fp_divide(G6(back, e1), EE72);
        if ((s32)SC(back) > (s32)0x3F866666L)
            goto L22D038;
    }
    r1 = (u16)(r1 - 1);
    goto L22CD06;

    /* r1 exhausted: re-anchor on the current point and continue -------- */
L22CE7E:
    L(0x14) = X(BE04, e1);
    L(0x10) = Y(BE04, e1);
    EE72 = G6(BE04, e1);
    L(0x00) = G6(BE04, r0);
    L(0x18) = L(0x22);
    r1 = 0;
    goto L22CF38;

    /* the anchor distance shrank: report reason 2 --------------------- */
L22CEFE:
    if ((s16)(u16)(BE04 - r1) < 5)
        goto L22D038;
    REG16(w12_ptr) = 2;
    UW(0x0C) = (u16)((u16)(BE04 - r1) - 1);
    REG16(w04_ptr) = (u16)((u16)((u16)(BE04 - r1) - 1) << 1);
    goto L22CFE8;

L22CF38:
    if (FL(BE04) == 0)
        r1 = (u16)(r1 + 1);
    if (!((s16)r1 <= 5))
        goto L22D038;
    goto L22C8F8;

    /* ran off the end: reason 1, then normalise the trailing scales ---- */
L22CF5C:
    REG16(w12_ptr) = 1;
    while ((s16)r1 > 0 && UW(0x34) != 0) {
        u16 back = (u16)(BE04 - r1);
        SC(back) = fp_divide(G6(back, e1), EE72);
        if ((s32)SC(back) > (s32)0x3F866666L)
            goto L22D038;
        r1 = (u16)(r1 - 1);
    }

    /* hand the run to H'22E4AE and set the curl-direction flag --------- */
L22CFE8:
    {
        const u32 a[4] = { (u32)UW(0x0C), (u32)e1,
                           (u32)REG16(count_ptr), AP(0x38) };
        fit_22E4AE(REG16(w10_ptr), a);
    }
    if (e1 == UW(0x26))
        REG16(0x00059EBEUL) = 1;
    else
        REG16(0x00059EC0UL) = 1;
    return;

L22D038:
    REG16(w12_ptr) = 0xFFFF;
    (void)e0;
}
