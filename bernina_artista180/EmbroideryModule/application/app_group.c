/* H'21E7EA -- the design-list group committer (group_commit).
 *
 * plan_blocks groups neighbouring designs that are both short and close,
 * and hands each group here to be committed to the plan.  The routine
 * walks the design-index cursor H'05BE08 over the design table at
 * H'05DD44 (three words a record at +0/+2/+4, indexed by 4*index), decides
 * where the group's join goes -- either two consecutive long designs
 * (state H'05ED24 == 1), or a curvature turn, or the far end -- accumulates
 * a join ratio into H'05ED08 / H'05ED0C, and then hands the whole run to
 * curve_fit (H'22180A) twice, once in each mode.
 *
 * plan_index, step_angle, curve_fit and the float ops are C.  Two small
 * routines it still shares with the original -- H'227FA2 (the per-rail
 * emit) and H'2278B4 (the long-run emit) -- are reached through the
 * hlp_227FA2 / hlp_2278B4 thunks in app_native.h.
 *
 * The 0x24-byte frame is a byte buffer; the saved ER6 above it is the
 * caller's &w06 (w06_ptr).  Labels carry the original addresses and every
 * comparison mirrors the asm branch condition literally.
 */
#include "app_native.h"

#define L(o)   (*(u32 *)(fr + (o)))
#define UW(o)  (*(u16 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))

#define ED24   REG16(0x0005ED24UL)
#define BE08   REG16(0x0005BE08UL)
#define ED08   REG32(0x0005ED08UL)
#define ED0C   REG32(0x0005ED0CUL)
#define ED04   REG32(0x0005ED04UL)
#define ECEA   REG16(0x0005ECEAUL)
#define TWO_PI REG32(0x0004E7D2UL)

static u32 ix16(u16 v) { return (u32)(s32)(s16)v; }

/* the design table: three words a record, record k at 4*k */
#define DD46(k)  REG16(0x0005DD46UL + ix16((u16)((u16)(k) << 2)))
#define DD48(k)  REG16(0x0005DD48UL + ix16((u16)((u16)(k) << 2)))

/* the point tables, indexed by 8*block + 4*pass */
static u32 ixc(u16 blk, u16 ps)
{
    return ix16((u16)((u16)((u16)blk << 3) + (u16)((u16)ps << 2)));
}
#define X(i)  REG32(0x0004EAFAUL + (i))
#define Y(i)  REG32(0x00050A3AUL + (i))

void group_commit(u32 w06_ptr, u32 count_ptr, u32 w04_ptr, u32 end_ptr,
                  u32 flag_at)
{
    u8  fr[0x24];
    u16 r0, r1 = 0, e1 = 0, e4 = 0;
    unsigned i;

    for (i = 0; i < sizeof fr; i++) fr[i] = 0;
    L(0x0C) = fp_multiply(REG32(0x0004E7DAUL), 0x41200000UL);   /* *10.0 */

    {
        u16 c = REG16(w04_ptr);
        r0 = ((s16)c > 1) ? (u16)(c - 1) : c;
    }

    if (ED24 != 1)
        goto L21E99A;

    /* ---- ED24 == 1: two consecutive long designs -------------------- */
    BE08 = (u16)(r0 - 1);
L21E888:
    BE08 = (u16)(BE08 + 1);
    if (!((s16)BE08 > 1)) goto L21E888;
    if (!((s16)REG16(end_ptr) > (s16)BE08)) goto L21ECB8;
    {
        s16 diff = (s16)(u16)(DD48(BE08) - DD46(BE08));
        if (diff < 2) { e4 = 0; goto L21E888; }
        e4 = (u16)(e4 + 1);
        if ((s16)e4 < 2) goto L21E888;
    }
    plan_index(DD46(BE08), AP(0x06), AP(0x02));
    { const u32 a[4] = { UW(0x06), UW(0x02), 0x0005ED08UL, flag_at };
      hlp_227FA2(1, a); }
    plan_index(DD48((u16)(BE08 - 1)), AP(0x04), AP(0x00));
    { const u32 a[4] = { UW(0x04), UW(0x00), 0x0005ED0CUL, flag_at };
      hlp_227FA2(1, a); }
    goto L21ECB8;

    /* ---- ED24 != 1: scan for a curvature turn ----------------------- */
L21E99A:
    BE08 = (u16)(r0 - 1);
L21E9A4:
    BE08 = (u16)(BE08 + 1);
    if (!((s16)REG16(end_ptr) > (s16)BE08)) goto L21EB1C;
    plan_index(DD46(BE08), AP(0x06), AP(0x02));
    plan_index(DD48(BE08), AP(0x04), AP(0x00));
    {
        u32 i1 = ixc(UW(0x00), UW(0x04));      /* DD48 rail */
        u32 i2 = ixc(UW(0x02), UW(0x06));      /* DD46 rail */
        step_angle(X(i2), Y(i2), X(i1), Y(i1), AP(0x10));
    }
    if (BE08 == 1) { L(0x14) = L(0x10); goto L21E9A4; }
    L(0x08) = fp_subtract(L(0x10), L(0x14));
    if ((s32)L(0x08) < 0)
        L(0x08) = fp_add_sub(L(0x08), TWO_PI);
    if (fp_cmp(L(0x08), L(0x0C)) <= 0) goto L21E9A4;
    if (fp_cmp(fp_subtract(TWO_PI, L(0x0C)), L(0x08)) <= 0) goto L21E9A4;
    /* a turn: state 3, then the max-run emit */
    ED24 = 3;
    goto L21EB26;

L21EB1C:
    ED24 = 2;
L21EB26:
    BE08 = (u16)(r0 - 1);
    r1 = 0;
    e1 = (u16)(r0 - 1);
L21EB34:
    BE08 = (u16)(BE08 + 1);
    if (!((s16)REG16(end_ptr) > (s16)BE08)) goto L21EB7E;
    {
        s16 d = (s16)(u16)(DD48(BE08) - DD46(BE08));
        if ((s16)d > (s16)r1) { r1 = (u16)d; e1 = BE08; }
    }
    goto L21EB34;
L21EB7E:
    if (!((s16)e1 > (s16)r0)) e1 = (u16)(r0 + 1);
    if (!((s16)e1 < (s16)ECEA)) e1 = (u16)(ECEA - 1);
    plan_index(DD46(e1), AP(0x06), AP(0x02));
    plan_index(DD48(e1), AP(0x04), AP(0x00));
    r1 = (u16)(DD48(e1) - DD46(e1));
    if ((s16)r1 >= 4) {
        const u32 a[7] = { UW(0x06), UW(0x02), UW(0x04), UW(0x00),
                           0x0005ED08UL, 0x0005ED0CUL, flag_at };
        hlp_2278B4(r1, a);
    }
    if ((s16)REG16(flag_at) >= 0 && (s16)r1 >= 4) goto L21ECB8;
    { const u32 a[4] = { UW(0x06), UW(0x02), 0x0005ED08UL, flag_at };
      hlp_227FA2(1, a); }
    { const u32 a[4] = { UW(0x04), UW(0x00), 0x0005ED0CUL, flag_at };
      hlp_227FA2(1, a); }
    goto L21ECB8;

    /* ---- normalise the two join ratios and hand off to curve_fit ---- */
L21ECB8:
    while ((s32)ED08 < 0) ED08 = fp_add_sub(ED08, ED04);
    while ((s32)ED0C < 0) ED0C = fp_add_sub(ED0C, ED04);
    if (fp_cmp(ED08, ED0C) > 0) {
        ED08 = fp_multiply(ED04, 0x3F400000UL);        /* 0.75 */
        ED0C = fp_multiply(ED04, 0x3E800000UL);        /* 0.25 */
    } else {
        ED08 = fp_multiply(ED04, 0x3E800000UL);        /* 0.25 */
        ED0C = fp_multiply(ED04, 0x3F400000UL);        /* 0.75 */
    }
    REG16(0x0005ED64UL) = 1;
    REG16(0x0005ED62UL) = 1;
    {
        u16 sav_w04 = REG16(w04_ptr);
        u16 sav_w06 = REG16(w06_ptr);
        curve_fit(REG16(w06_ptr), count_ptr, w04_ptr, end_ptr, flag_at, 1);
        REG16(w06_ptr) = sav_w06;
        REG16(w04_ptr) = sav_w04;
        curve_fit(REG16(w06_ptr), count_ptr, w04_ptr, end_ptr, flag_at, 0);
    }
    ED24 = 0;
}
