/* group_commit's two emit leaves, H'2278B4 (join_offsets) and H'227FA2
 * (rail_emit). Both take a rail's cursor position, walk the plan cursor out
 * from it with cursor_advance, measure with step_length, and leave a value
 * that is flushed to zero when it comes out below a tiny epsilon -- the one
 * place either widens to double, through d_from_float and the H'2010AC
 * compare, exactly as the originals do. Everything they call is C.
 *
 * ---- H'2278B4 -- the long-run edge-offset measure (join_offsets).
 *
 * group_commit's long-run emit. It is handed a run (its length in ER6) and
 * the two rails' end (pass, block) pairs, and it measures how far each rail
 * bows away from the straight chord across the run -- walking the plan
 * cursor out from each end with cursor_advance, taking a perpendicular
 * offset with offset_from_step and a chord length with step_length, and
 * combining them (chord^2 - offset^2, square-rooted) into an along-track
 * distance. The two results land as join ratios in *ED08 (the DD46 rail)
 * and *ED0C (the DD48 rail), each flushed to zero when it comes out below a
 * tiny epsilon -- the one place the routine widens to double, through
 * d_from_float / H'2010AC, exactly as the original does.
 *
 * cursor_advance, offset_from_step, step_length, fp_sqrt, d_from_float and
 * the float ops are all C; nothing here is still native. The 0x28-byte
 * frame is a byte buffer; the run length and the four (pass, block) words
 * and three pointers above it are the caller's arguments. Labels carry the
 * original addresses.
 */
#include "app_native.h"

#define L(o)   (*(u32 *)(fr + (o)))
#define UW(o)  (*(u16 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))

static u32 ix16(u16 v) { return (u32)(s32)(s16)v; }
static u32 ixc(u16 blk, u16 ps)
{
    return ix16((u16)((u16)((u16)blk << 3) + (u16)((u16)ps << 2)));
}
#define G6(blk, ps)  REG32(0x00059EB6UL + ixc((blk), (ps)))
#define X(i)  REG32(0x0004EAFAUL + (i))
#define Y(i)  REG32(0x00050A3AUL + (i))

/* flush *p to +0.0 when |*p| is below the epsilon the original carries as a
 * double (H'3F50624D_D2F1A9FC ~ 0.001), decided by the double compare. */
static void flush_tiny(u32 p)
{
    const u32 eps[2] = { 0x3F50624DUL, 0xD2F1A9FCUL };
    u32 dv[2];

    d_from_float(dv, REG32(p) & 0x7FFFFFFFUL);
    if (!nat_dcmp_ge((u32)dv, (u32)eps))
        REG32(p) = 0;
}

/* pass2 and block2 are u32 only so every stacked argument is a clean
 * four-byte slot; they hold word values and are used as u16 below. */
void join_offsets(u16 runlen, u16 pass1, u16 block1, u32 pass2, u32 block2,
                  u32 ed08_ptr, u32 ed0c_ptr, u32 flag_ptr)
{
    u8  fr[0x28];
    u16 e3 = (u16)block2;
    u16 r3;
    unsigned i;

    for (i = 0; i < sizeof fr; i++) fr[i] = 0;
    REG16(flag_ptr) = 0;
    REG32(ed08_ptr) = 0;
    REG32(ed0c_ptr) = 0;
    L(0x20) = fp_multiply(REG32(0x0005ED04UL), 0x3F666666UL);   /* *0.9 */

    /* ---- rail 1 (DD46), backward from (block1, pass1) --------------- */
    r3 = 0;
    UW(0x02) = pass1;
    UW(0x00) = block1;
L227956:
    cursor_advance(0xFFFFU, AP(0x02), AP(0x00), flag_ptr);
    if ((s16)REG16(flag_ptr) < 0) goto FAIL;
    if (!(fp_cmp(G6(UW(0x00), UW(0x02)), L(0x20)) >= 0)) {
        r3 = (u16)(r3 + 1);
        if ((s16)r3 <= (s16)runlen) goto L227956;
        goto FAIL;
    }
    {
        u32 p0 = ixc(e3, pass2);          /* DD48 endpoint */
        u32 p1 = ixc(block1, pass1);      /* DD46 endpoint */
        u32 p2 = ixc(UW(0x00), UW(0x02)); /* the backward cursor */
        offset_from_step(X(p2), Y(p2), X(p1), Y(p1), X(p0), Y(p0), AP(0x14));
        step_length(X(p2), Y(p2), X(p1), Y(p1), AP(0x10));
    }
    L(0x08) = fp_sqrt((fp_subtract(fp_multiply(L(0x10), L(0x10)),
                                   fp_multiply(L(0x14), L(0x14)))) & 0x7FFFFFFFUL);

    /* ---- rail 1, forward: *ED08 = forward chord - along ------------- */
    r3 = 0;
    UW(0x06) = pass1;
    UW(0x04) = block1;
L227B1C:
    cursor_advance(1, AP(0x06), AP(0x04), flag_ptr);
    if ((s16)REG16(flag_ptr) < 0) goto FAIL;
    {
        u32 pc = ixc(UW(0x04), UW(0x06));
        u32 p1 = ixc(block1, pass1);
        step_length(X(pc), Y(pc), X(p1), Y(p1), AP(0x0C));
    }
    if (!(fp_cmp(L(0x0C), L(0x08)) >= 0)) {
        r3 = (u16)(r3 + 1);
        if ((s16)r3 <= (s16)runlen) goto L227B1C;
        goto FAIL;
    }
    REG32(ed08_ptr) = fp_subtract(L(0x0C), L(0x08));
    flush_tiny(ed08_ptr);

    /* ---- rail 2 (DD48), backward from (block2, pass2) --------------- */
    r3 = 0;
    UW(0x02) = pass2;
    UW(0x00) = e3;
L227C74:
    cursor_advance(0xFFFFU, AP(0x02), AP(0x00), flag_ptr);
    if ((s16)REG16(flag_ptr) < 0) goto FAIL;
    if (!(fp_cmp(G6(UW(0x00), UW(0x02)), L(0x20)) >= 0)) {
        r3 = (u16)(r3 + 1);
        if ((s16)r3 <= (s16)runlen) goto L227C74;
        goto FAIL;
    }
    {
        u32 p0 = ixc(e3, pass2);          /* DD48 endpoint */
        u32 pc = ixc(UW(0x00), UW(0x02)); /* the backward cursor */
        step_length(X(pc), Y(pc), X(p0), Y(p0), AP(0x08));
    }

    /* ---- rail 2, forward: *ED0C = along - backward distance --------- */
    r3 = 0;
    UW(0x06) = pass2;
    UW(0x04) = e3;
L227D66:
    cursor_advance(1, AP(0x06), AP(0x04), flag_ptr);
    if ((s16)REG16(flag_ptr) < 0) goto FAIL;
    {
        u32 a = ixc(block1, pass1);       /* DD46 endpoint */
        u32 b = ixc(e3, pass2);           /* DD48 endpoint */
        u32 pc = ixc(UW(0x04), UW(0x06)); /* the forward cursor */
        offset_from_step(X(pc), Y(pc), X(b), Y(b), X(a), Y(a), AP(0x14));
        step_length(X(pc), Y(pc), X(b), Y(b), AP(0x10));
    }
    L(0x0C) = fp_sqrt((fp_subtract(fp_multiply(L(0x10), L(0x10)),
                                   fp_multiply(L(0x14), L(0x14)))) & 0x7FFFFFFFUL);
    if (!(fp_cmp(L(0x0C), L(0x08)) >= 0)) {
        r3 = (u16)(r3 + 1);
        if ((s16)r3 <= (s16)runlen) goto L227D66;
        goto FAIL;
    }
    REG32(ed0c_ptr) = fp_subtract(L(0x0C), L(0x08));
    flush_tiny(ed0c_ptr);
    return;

FAIL:
    REG16(flag_ptr) = 0xFFFF;
}

/* H'227FA2 -- group_commit's per-rail emit (rail_emit).
 *
 * For one rail point, this leaves in *acc how much closer the run is on one
 * side of the point than the other: it takes the neighbours n steps back and
 * n steps forward (cursor_advance, skipping the backward step at pass 1 or
 * block 1 so the point stands as its own neighbour there), measures the two
 * chord lengths with step_length, and stores forward - backward, flushed to
 * zero below the same epsilon. n arrives in ER6 (group_commit passes 1); the
 * pass and block words and the two pointers sit above the 0x16-byte frame.
 */
void rail_emit(u16 n, u16 pass, u16 block, u32 acc_ptr, u32 flag_ptr)
{
    u8  fr[0x16];
    unsigned i;

    for (i = 0; i < sizeof fr; i++) fr[i] = 0;
    REG16(flag_ptr) = 0;

    /* the backward neighbour -- left where it is at pass 1 or block 1 */
    UW(0x02) = pass;
    UW(0x00) = block;
    if (pass != 1 && block != 1)
        cursor_advance((u16)(0u - (unsigned)n), AP(0x02), AP(0x00), flag_ptr);

    /* the forward neighbour */
    UW(0x06) = pass;
    UW(0x04) = block;
    cursor_advance(n, AP(0x06), AP(0x04), flag_ptr);

    {
        u32 c = ixc(block, pass);                 /* the point itself   */
        u32 b = ixc(UW(0x00), UW(0x02));          /* the backward point */
        u32 f = ixc(UW(0x04), UW(0x06));          /* the forward point  */
        step_length(X(b), Y(b), X(c), Y(c), AP(0x08));
        step_length(X(c), Y(c), X(f), Y(f), AP(0x0C));
    }
    REG32(acc_ptr) = fp_subtract(L(0x0C), L(0x08));
    flush_tiny(acc_ptr);
}
