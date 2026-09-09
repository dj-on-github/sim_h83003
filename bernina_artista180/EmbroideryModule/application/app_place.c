/* H'22AC02, the stitch placer, rebuilt in C.
 *
 * This is the arm frame_hub takes when a block wants its stitches placed at
 * a spacing rather than drawn as they come (H'04E69C set, and neither of
 * the two flags above it). It walks the plan the smoother left behind and
 * drops a needle penetration every `len * H'05EE80` along it, interpolating
 * between plan points when the spacing lands between two of them.
 *
 * It keeps a RING of five recent points -- `ax` and `ay`, one-based, filled
 * with 30000.0 to mean "nothing here yet" -- because the tail has to walk
 * BACKWARDS through what it just laid down to spread the leftover distance
 * over the last few stitches. That backward pass is most of the routine.
 *
 * Everything it calls is C: plan_index (app_geom.c), step_length
 * (app_geom.c), move_to_target (app_move.c) and the float library.
 */

#include "app_native.h"

/* 30000.0 -- the ring's "empty" marker, and the bound the plan's own
 * coordinates are refused at. */
#define NOWHERE  0x46EA6000UL
#define TWO      0x40000000UL
#define A_HALF   0x3F000000UL

/* A tenth, as a double: the smallest leftover worth spreading. */
static const u32 D_TENTH[2] = { 0x3FB99999UL, 0x9999999AUL };
static const u32 D_NOUGHT[2] = { 0x00000000UL, 0x00000000UL };

/* The same index the hub and the smoother use, recomputed at every use --
 * cursor_advance moves the two words underneath it. */
static u32 blk_ix(void)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0005BE04UL) << 3)
                                + (u16)((u16)REG16(0x0005BE02UL) << 2));
}

void stitch_place(u16 n)
{
    const s16 ring = 5;

    /* The ring. Index 0 is never used; the original's slot 0 holds the
     * ring's own size, which is where `ring` comes from. */
    u32 ax[6], ay[6];

    u32 len = 0;        /* this step's length, after the corner scaling  */
    u32 prev = 0;       /* the one before it                             */
    u32 spacing = 0;    /* len * the stitch-length setting               */
    u32 dist = 0;       /* how far the current point is from the ring    */
    u32 back = 0;       /* how much of the last gap is already used up   */
    u32 turn = 0;
    u32 cur_x = 0, cur_y = 0;
    u32 last_x = 0, last_y = 0;
    u32 rem = 0;        /* the leftover the backward pass spreads        */
    u32 quarter = 0;    /* that leftover, split four ways                */
    u32 gap = 0;
    u32 t = 0;
    s16 sign = 0;
    s16 marked = 0;     /* the slot the backward pass blanks at the end  */

    /* The original has a second flag here and a whole branch that turns on
     * it -- the one that puts the last point back into the ring and gives
     * up on the step. NOTHING IN THE ROUTINE EVER SETS IT: it is cleared in
     * the prologue, tested twice and cleared again inside the branch it
     * guards. The branch is dead. It is kept here, as the original has it,
     * rather than quietly dropped. */
    const u16 resumed = 0;

    s16 r0, r1 = 0, r2 = 0, r3 = 0;
    s16 e1, e2, e3 = 0;

    e2 = 1;
    for (e1 = 1; !(e1 > ring); e1++) {
        ax[e1] = NOWHERE;
        ay[e1] = NOWHERE;
    }

step:
    r3++;
    if ((s16)r3 > (s16)n)
        goto tail;

    plan_index((u16)r3, 0x0005BE02UL, 0x0005BE04UL);
    if (!((s32)REG32(0x0004EAFAUL + blk_ix()) < (s32)NOWHERE))
        goto tail;

    /* The step's length goes to H'04E73A + 4*pass as well as into `len` --
     * a longword either side of the word the smoother counts steps in. */
    REG32(0x0004E73AUL
          + (u32)(s32)(s16)(u16)((u16)REG16(0x0005BE02UL) << 2))
        = REG32(0x00059EB6UL + blk_ix());
    len = REG32(0x00059EB6UL + blk_ix());

    /* A turn that is neither small nor nearly a full circle gets the step
     * shortened by H'05EDF2 -- but only when that setting is below one. */
    if (!((s32)REG32(0x0005EDF2UL) >= (s32)0x3F800000UL)) {
        turn = REG32(0x000548BAUL + blk_ix()) & 0x7FFFFFFFUL;
        if (fp_cmp(turn, REG32(0x0005EE62UL)) > 0
            && fp_cmp(fp_subtract(REG32(0x0004E7D2UL),
                                  REG32(0x0005EE62UL)), turn) > 0)
            len = fp_multiply(len, REG32(0x0005EDF2UL));
    }

    /* Two steps in a row: the spacing is the mean of the two lengths. */
    if ((s32)prev > 0)
        len = fp_divide(fp_add_sub(len, prev), TWO);

    cur_x = fp_multiply(REG32(0x0004EAFAUL + blk_ix()), REG32(0x0005EEB4UL));
    cur_y = fp_multiply(REG32(0x00050A3AUL + blk_ix()), REG32(0x0005EEB8UL));

    if (!(r3 > 1)) {
        ax[e2] = cur_x;
        ay[e2] = cur_y;
    }

    if (len == 0)
        goto carry;

    spacing = fp_multiply(len, REG32(0x0005EE80UL));

inner:
    step_length(ax[e2], ay[e2], cur_x, cur_y, (u32)&dist);
    if (fp_cmp(dist, spacing) < 0 && resumed == 0)
        goto carry;

    e2++;
    if (e2 > ring)
        e2 -= ring;

    if ((s32)ax[e2] < (s32)NOWHERE)
        move_to_target(ax[e2], ay[e2]);

    if (resumed != 0) {
        ax[e2] = last_x;
        ay[e2] = last_y;
        goto carry;
    }

    /* How far along the gap the next stitch falls. */
    t = fp_divide(fp_subtract(spacing, back), fp_subtract(dist, back));
    ax[e2] = fp_add_sub(fp_multiply(fp_subtract(cur_x, last_x), t), last_x);
    ay[e2] = fp_add_sub(fp_multiply(fp_subtract(cur_y, last_y), t), last_y);
    back = 0;
    last_x = ax[e2];
    last_y = ay[e2];
    goto inner;

carry:
    prev = len;
    back = dist;
    last_x = cur_x;
    last_y = cur_y;
    goto step;

    /* ---- the backward pass -------------------------------------------
     *
     * What is left of the last gap is spread over the last few stitches by
     * sliding each one along the leg it sits on. Anything under a tenth is
     * not worth moving anything for.
     */
tail:
    rem = back;
    {
        u32 dv[2];

        d_from_float(dv, back & 0x7FFFFFFFUL);
        if (nat_dcmp_lt((u32)dv, (u32)D_TENTH))
            goto settled;
    }

    e2++;
    if (e2 > ring)
        e2 -= ring;
    if ((s32)ax[e2] < (s32)NOWHERE)
        move_to_target(ax[e2], ay[e2]);
    ax[e2] = last_x;
    ay[e2] = last_y;

settled:
    e3 = e2;
    if (!(fp_cmp(fp_multiply(spacing, A_HALF), rem) >= 0))
        rem = fp_subtract(back, spacing);

    {
        u32 dv[2];

        d_from_float(dv, rem);
        sign = nat_dcmp_ge((u32)dv, (u32)D_NOUGHT) ? 1 : -1;
    }
    {
        u32 dv[2];

        d_from_float(dv, rem & 0x7FFFFFFFUL);
        if (!nat_dcmp_ge((u32)dv, (u32)D_TENTH))
            goto flush;
    }

    quarter = fp_divide(rem & 0x7FFFFFFFUL,
                        fp_from_int((u32)(s32)(s16)(ring - 1)));
    r2 = (s16)(e2 - 1);
    if (!(r2 >= 1))
        r2 = ring;

scan:
    /* Walk back to the first pair of slots that both hold a real point. */
    if ((s32)ax[e2] < (s32)NOWHERE && (s32)ax[r2] < (s32)NOWHERE)
        goto found;
    e2 = r2;
    r2--;
    if (!(r2 >= 1))
        r2 = ring;
    if (r2 == e3)
        goto flush;
    goto scan;

found:
    r1 = e2;
    e2 = r2;
    r2--;
    if (!(r2 >= 1))
        r2 = ring;
    if (r2 == e3)
        goto flush;
    if (!((s32)ax[r2] < (s32)NOWHERE))
        goto found;

    marked = e2;
    step_length(ax[r2], ay[r2], ax[e2], ay[e2], (u32)&gap);
    len = fp_add_sub(fp_multiply(fp_from_int((u32)(s32)sign), quarter), gap);
    step_length(ax[e2], ay[e2], ax[r1], ay[r1], (u32)&back);

    /* Pulling a stitch BACK may not take it past its neighbour. */
    if (!(sign > 0)
        && !(fp_cmp(fp_subtract(back, len) & 0x7FFFFFFFUL, quarter) > 0))
        goto flush;

    step_length(ax[r2], ay[r2], ax[r1], ay[r1], (u32)&dist);
    if (!(fp_cmp(fp_subtract(dist, len) & 0x7FFFFFFFUL, quarter) > 0))
        goto flush;

    if (fp_cmp(len, back) >= 0) {
        /* Past the near neighbour: slide along the far leg instead, and
         * note that this arm ADDS to the point where the other replaces
         * it, with the difference taken the other way round. */
        t = fp_divide(fp_subtract(len, back), fp_subtract(dist, back));
        ax[e2] = fp_add_sub(ax[e2],
                            fp_multiply(fp_subtract(ax[r2], ax[e2]), t));
        ay[e2] = fp_add_sub(ay[e2],
                            fp_multiply(fp_subtract(ay[r2], ay[e2]), t));
    } else {
        t = fp_divide(len, back);
        ax[e2] = fp_add_sub(fp_multiply(fp_subtract(ax[e2], ax[r1]), t),
                            ax[r1]);
        ay[e2] = fp_add_sub(fp_multiply(fp_subtract(ay[e2], ay[r1]), t),
                            ay[r1]);
    }
    goto found;

flush:
    /* A stitch that was pushed FORWARD leaves its old slot empty. */
    if (sign > 0 && marked != 0) {
        ax[marked] = NOWHERE;
        ay[marked] = NOWHERE;
    }

    r0 = e3;
    do {
        r0++;
        if (r0 > ring)
            r0 -= ring;
        if ((s32)ax[r0] < (s32)NOWHERE)
            move_to_target(ax[r0], ay[r0]);
    } while (r0 != e3);
}
