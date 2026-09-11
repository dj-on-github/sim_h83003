/* H'2237BC -- the pass-mode decider (pass_mode).
 *
 * The hub calls this once per pass to settle the pass's mode. From the run
 * state in the H'04E6xx block -- the pass flag H'04E6A2, the two-pass counts
 * H'04E6D2/D4/D6/D8, the edge flags H'04E70A/70E and H'04E6A8/A0/9C/9E -- it
 * works out the mode word H'04E6F6, clamps it under the pass length H'04E6D8,
 * and writes H'04E6D8 - H'04E6F6 through the caller's frame pointer as the
 * pass's first word. It then winds the plan cursor H'05EDCA back through the
 * run with step_cursor_read until the per-step flags at H'04E690 clear, and
 * finally stores two plan points -- one at the mode index into
 * H'04E6DA/DE, one plan_index step short of the pass end into H'04E7AC/B0.
 *
 * fp_cmp, plan_index and step_cursor_read are all C; nothing here is native.
 * The 0x14-byte frame is a byte buffer; the mode word the caller reads back
 * and the frame pointer above it are the arguments. Labels are the
 * original's addresses.
 */
#include "app_native.h"

#define L(o)   (*(u32 *)(fr + (o)))
#define UW(o)  (*(u16 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))

#define E6F6 REG16(0x0004E6F6UL)
#define E6A2 REG16(0x0004E6A2UL)
#define E6D2 REG16(0x0004E6D2UL)
#define E6D4 REG16(0x0004E6D4UL)
#define E6D6 REG16(0x0004E6D6UL)
#define E6D8 REG16(0x0004E6D8UL)
#define E73C REG16(0x0004E73CUL)
#define E70A REG16(0x0004E70AUL)
#define E70E REG16(0x0004E70EUL)
#define E6A8 REG16(0x0004E6A8UL)
#define E6A0 REG16(0x0004E6A0UL)
#define E69C REG16(0x0004E69CUL)
#define E69E REG16(0x0004E69EUL)
#define EDCA REG32(0x0005EDCAUL)

static u32 ix16(u16 v) { return (u32)(s32)(s16)v; }
static u32 ixc(u16 blk, u16 ps)
{
    return ix16((u16)((u16)((u16)blk << 3) + (u16)((u16)ps << 2)));
}
#define X(i)  REG32(0x0004EAFAUL + (i))
#define Y(i)  REG32(0x00050A3AUL + (i))

void pass_mode(u16 r3, u16 w30, u32 fp32)
{
    u8  fr[0x14];
    u16 r2, r0, e1, n;
    unsigned i;

    for (i = 0; i < sizeof fr; i++) fr[i] = 0;

    if (r3 == 0) goto L22385C;
    if ((s16)E6F6 > 0) goto L22385C;
    if (E6A2 == 0) goto L22384C;
    {
        s16 q = (s16)((s32)(s16)E6D4 / 2);
        if ((u16)((u16)q << 1) == E6D4)          /* E6D4 even */
            E6F6 = (u16)(E6D8 - E73C);
        else                                     /* E6D4 odd  */
            E6F6 = (u16)(E6D8 - E6D2);
    }
    goto L22385C;

L22384C:
    if (w30 != 0) goto L22385C;
    E6F6 = 1;

L22385C:
    if (E6A2 != 0) goto L22386E;
    if (E70A == 0) goto L2238F4;
L22386E:
    if (!((s16)E70E > 1)) E6A8 = 0;
    if ((s16)E70E > 2) goto L2238E6;
    if (E6A8 != 0) goto L2238E6;
    E6A2 = 0;
    if ((s16)E6D6 > 0) {
        E6F6 = (u16)(E6D8 - E6D6);
        goto L2238F4;
    }
    E6F6 = (u16)(E6D8 - 2);
    E6A0 = 1;
    E69C = 0;
    E69E = 0;
    goto L2238F4;
L2238E6:
    E69C = 0;
    E69E = 0;

L2238F4:
    if (E6A2 != 0) goto L22398C;
    if (E69E == 0) goto L22393C;
    if ((s16)(u16)(E6D8 - E6F6) >= 4) goto L22398C;
    E6F6 = (u16)(E6D8 - 2);
    E69E = 0;
    E6A0 = 1;
    goto L22398C;
L22393C:
    if (E69C == 0) goto L223982;
    if ((s16)(u16)(E6D8 - E6F6) > 3) goto L22398C;
    if (fp_cmp(REG32(0x000548CAUL), REG32(0x0005EE0EUL)) <= 0) goto L22398C;
    E69C = 0;
    E6A0 = 1;
    goto L22398C;
L223982:
    E6A0 = 1;

L22398C:
    if (!((s16)E6F6 < (s16)E6D8))
        E6F6 = (u16)(E6D8 - 2);
    REG16(fp32) = (u16)(E6D8 - E6F6);

    /* wind the cursor back over the run until the per-step flags clear */
    r2 = 1;
L2239C4:
    if ((s16)r2 > (s16)E6F6) goto L223A3A;
L2239CC:
    EDCA = EDCA - 1;
    step_cursor_read(0x0005EDCAUL, AP(0x0C), AP(0x08));
    EDCA = EDCA - 1;
    {
        u16 e2;
        for (e2 = 1; (s16)e2 <= 5; e2 = (u16)(e2 + 1))
            if (REG8(0x0004E690UL + ix16((u16)(e2 - 1))) != 0)
                goto L2239CC;
    }
    r2 = (u16)(r2 + 1);
    goto L2239C4;

    /* the two plan points */
L223A3A:
    {
        s16 v = (s16)REG16(fp32);
        s16 rem = (s16)((s32)v % 2);
        r0 = (rem != 0) ? (u16)rem : 2;
    }
    e1 = (u16)(s16)((s32)(s16)(u16)(REG16(fp32) + 1) / 2);
    {
        u32 idx = ixc(e1, r0);
        REG32(0x0004E6DAUL) = X(idx);
        REG32(0x0004E6DEUL) = Y(idx);
    }
    n = (u16)(E6D8 - E6F6 - 1);
    plan_index(n, AP(0x12), AP(0x10));
    {
        u32 idx2 = ixc(UW(0x10), UW(0x12));
        REG32(0x0004E7ACUL) = X(idx2);
        REG32(0x0004E7B0UL) = Y(idx2);
    }
    (void)r3;
}
