/* The segment fitter's subtree, rebuilt in C: the routines curve_fit and
 * narrow_fit reached through the fit_* thunks, and the originals those
 * called. Sixteen routines, bottom up; each has direct cases in
 * fitter_routines.json (gen_fitter_cases.py) against its original address.
 *
 *   H'22D064  ring_step        the six curvature scales and their two cursors
 *   H'22EC58  side_point       a point off a line's side, the farther one
 *   H'228794  line_intersect   where two lines given by point and heading meet
 *   H'2286AE  foot_point       the foot of a perpendicular onto a segment
 *   H'21FC9E  rail_walk        points along a segment at the gap H'05ED04
 *   H'22EF06  emit_point       a point out, or a run of them along the way
 *   H'21E59A  link_pair        two points pulled together or pushed apart
 *
 * Every argument that the original takes as a POINTER into its caller's
 * frame is a u32 address here (REG32 through it), so callers pass either
 * the address of a C local or a global; every argument the original
 * takes as a value is a value. The frames are the comparison's excluded
 * window, so locals are plain C variables.
 */

#include "app_native.h"

#define TWO_PI    REG32(0x0004E7D2UL)
#define PI        REG32(0x0004E7CAUL)
#define HALF_PI   REG32(0x0004E7CEUL)
#define F_HALF    0x3F000000UL
#define F_ONE     0x3F800000UL
#define F_TWO     0x40000000UL
#define NOWHERE_F 0x46EA6000UL

/* ---- H'22D064: the curvature scales' ring -------------------------------
 *
 * Six scales at H'05ED28 (H'05ED24 indexed one-based by H'05ED42) taken
 * from the per-step table H'058F1A that narrow_fit fills, walked by the
 * two cursors H'05ED5C/H'05ED5E against the block cursor H'05BE04; the
 * output cursor H'05ED40 steps round the six and goes back to one on a
 * scale of exactly 1.0. `kind` 1 is the call that first checks the window
 * has room; with the walk cursor at zero it is reset two blocks back and
 * the scales all set to 1.0. */
void ring_step(u16 kind)
{
    u16 k;

    if (kind == 1) {
        if ((s16)(u16)(REG16(0x0005BE04UL) + REG16(0x0005ED5EUL))
            > (s16)REG16(0x0005ED5CUL))
            goto step;
    }
    if (!((s16)REG16(0x0005ED5CUL) < (s16)REG16(0x0005BE04UL)))
        goto wrap;
    if (REG16(0x0005ED5CUL) == 0) {
        REG16(0x0005ED5CUL) = (u16)(REG16(0x0005BE04UL) - 2);
        REG16(0x0005ED5EUL) = (u16)(REG16(0x0005BE04UL) - 2);
    }
    for (k = 1; !((s16)k > 6); k++)
        REG32(0x0005ED28UL + (u32)(s32)(s16)(u16)((u16)(k - 1) << 2)) = F_ONE;

step:
    for (;;) {
        u16 r2;
        u32 v;

        REG16(0x0005ED5CUL) = (u16)(REG16(0x0005ED5CUL) + 1);
        REG16(0x0005ED42UL) = (u16)(REG16(0x0005ED42UL) + 1);
        if ((s16)REG16(0x0005ED42UL) > 6)
            REG16(0x0005ED42UL) = 6;
        r2 = (u16)(REG16(0x0005ED5CUL) - REG16(0x0005ED5EUL));
        v = REG32(0x00058F1AUL + (u32)(s32)(s16)(u16)(r2 << 2));
        if ((s32)v < (s32)F_ONE && (s32)v > 0) {
            if ((s16)REG16(0x0005ED42UL) < 2)
                REG16(0x0005ED42UL) = 2;
            REG32(0x0005ED24UL + (u32)(s32)(s16)(u16)(REG16(0x0005ED42UL) << 2)) = v;
            continue;
        }
        REG32(0x0005ED24UL + (u32)(s32)(s16)(u16)(REG16(0x0005ED42UL) << 2)) = F_ONE;
        REG16(0x0005ED42UL) = 1;
        if ((s16)REG16(0x0005ED5CUL) < (s16)REG16(0x0005BE04UL))
            continue;
        break;
    }
wrap:
    REG16(0x0005ED40UL) = (u16)(REG16(0x0005ED40UL) + 1);
    if ((s16)REG16(0x0005ED40UL) > 6)
        REG16(0x0005ED40UL) = 1;
    else if (REG32(0x0005ED24UL + (u32)(s32)(s16)(u16)(REG16(0x0005ED40UL) << 2)) == F_ONE)
        REG16(0x0005ED40UL) = 1;
}

/* ---- H'22EC58: a point off to the side ----------------------------------
 *
 * From A along the heading A->B turned a quarter turn either way, `dist`
 * out: two candidates, and the one farther from P is the answer. The
 * quarter turns are the seeded pi/2 (H'04E7CE), brought back under 2*pi
 * or up from below zero. */
void side_point(u32 dist, u32 ax, u32 ay, u32 bx, u32 by, u32 px, u32 py,
                u32 ox_at, u32 oy_at)
{
    u32 ang = 0, t, x1, y1, x2, y2, d1 = 0, d2 = 0;

    step_angle(ax, ay, bx, by, (u32)&ang);
    t = fp_add_sub(ang, HALF_PI);
    if (fp_cmp(t, TWO_PI) > 0)
        t = fp_subtract(t, TWO_PI);
    x1 = fp_add_sub(fp_multiply(fp_cos(t), dist), ax);
    y1 = fp_add_sub(fp_multiply(fp_sin(t), dist), ay);
    t = fp_subtract(ang, HALF_PI);
    if ((s32)t < 0)
        t = fp_add_sub(t, TWO_PI);
    x2 = fp_add_sub(fp_multiply(fp_cos(t), dist), ax);
    y2 = fp_add_sub(fp_multiply(fp_sin(t), dist), ay);
    step_length(px, py, x1, y1, (u32)&d1);
    step_length(px, py, x2, y2, (u32)&d2);
    if (fp_cmp(d1, d2) > 0) {
        REG32(ox_at) = x1;
        REG32(oy_at) = y1;
    } else {
        REG32(ox_at) = x2;
        REG32(oy_at) = y2;
    }
}

/* ---- H'228794: two lines meet -------------------------------------------
 *
 * Line 1 through (x1, y1) at heading ang1, line 2 through (x2, y2) at ang2,
 * as y = tan(a) x + c. A heading within a hundredth of pi/2 or 3pi/2 (the
 * literal H'3FC90FDA and H'4096CBE4, not the seeded constants) is vertical:
 * both vertical, or two slopes within a thousandth of each other (as
 * doubles), and nothing is written. The meeting point's y is the mean of
 * the two lines' values there. */
void line_intersect(u32 x1, u32 y1, u32 ang1, u32 x2, u32 y2, u32 ang2,
                    u32 ox_at, u32 oy_at)
{
    const u32 QPI = 0x3FC90FDAUL, TQPI = 0x4096CBE4UL, HUNDREDTH = 0x3C23D70AUL;
    u32 m1, m2, c1, c2, x;
    int v1, v2;

    v1 = !(fp_cmp(fp_subtract(ang1, QPI) & 0x7FFFFFFFUL, HUNDREDTH) > 0)
         || !(fp_cmp(fp_subtract(ang1, TQPI) & 0x7FFFFFFFUL, HUNDREDTH) > 0);
    v2 = !(fp_cmp(fp_subtract(ang2, QPI) & 0x7FFFFFFFUL, HUNDREDTH) > 0)
         || !(fp_cmp(fp_subtract(ang2, TQPI) & 0x7FFFFFFFUL, HUNDREDTH) > 0);
    if (v1) {
        if (v2)
            return;
        m2 = fp_tan(ang2);
        c2 = fp_subtract(y2, fp_multiply(m2, x2));
        REG32(ox_at) = x1;
        REG32(oy_at) = fp_add_sub(fp_multiply(REG32(ox_at), m2), c2);
        return;
    }
    if (v2) {
        m1 = fp_tan(ang1);
        c1 = fp_subtract(y1, fp_multiply(m1, x1));
        REG32(ox_at) = x2;
        REG32(oy_at) = fp_add_sub(fp_multiply(REG32(ox_at), m1), c1);
        return;
    }
    m1 = fp_tan(ang1);
    c1 = fp_subtract(y1, fp_multiply(m1, x1));
    m2 = fp_tan(ang2);
    c2 = fp_subtract(y2, fp_multiply(m2, x2));
    {
        u32 dv[2];
        const u32 dk[2] = { 0x3F50624DUL, 0xD2F1A9FCUL };      /* 0.001 */

        d_from_float(dv, fp_subtract(m1, m2) & 0x7FFFFFFFUL);
        if (!nat_dcmp_gt((u32)dv, (u32)dk))
            return;
    }
    x = fp_divide(fp_subtract(c1, c2), fp_subtract(m2, m1));
    REG32(ox_at) = x;
    REG32(oy_at) = fp_multiply(fp_add_sub(fp_add_sub(fp_multiply(x, m2), c2),
                                          fp_add_sub(fp_multiply(REG32(ox_at), m1), c1)),
                               F_HALF);
}

/* ---- H'2286AE: the foot of a perpendicular -------------------------------
 *
 * The heading of B->A, a quarter turn off it (brought up from below zero),
 * and the point where the line through P at that turned heading meets the
 * line through B at the heading itself. */
void foot_point(u32 px, u32 py, u32 ax, u32 ay, u32 bx, u32 by,
                u32 ox_at, u32 oy_at)
{
    u32 ang = 0, perp;

    step_angle(bx, by, ax, ay, (u32)&ang);
    perp = fp_subtract(ang, HALF_PI);
    if ((s32)perp < 0)
        perp = fp_add_sub(perp, TWO_PI);
    line_intersect(px, py, perp, bx, by, ang, ox_at, oy_at);
}

/* ---- H'21FC9E: points along a segment ------------------------------------
 *
 * The foot of P on the segment A->B, the segment's length, and the two
 * distances from the foot; the phase H'05ED10 plus `offset` plus the
 * length less the foot's distance from B is brought into [0, gap) with
 * H'05ED04 the gap. If that is past the segment's length the phase becomes
 * the shortfall; otherwise a point is aimed at along A->B at that
 * fraction, and then every `gap` back from B until under a hundredth is
 * left, the remainder becoming the phase. Every point goes out through
 * move_to_target. */
void rail_walk(u32 px_at, u32 py_at, u32 ax_at, u32 ay_at, u32 bx_at, u32 by_at,
               u32 offset)
{
    u32 fx = 0, fy = 0, len = 0, da = 0, db = 0, f00, frac, x, y, rest;

    foot_point(REG32(px_at), REG32(py_at), REG32(ax_at), REG32(ay_at),
               REG32(bx_at), REG32(by_at), (u32)&fx, (u32)&fy);
    step_length(REG32(ax_at), REG32(ay_at), REG32(bx_at), REG32(by_at), (u32)&len);
    step_length(fx, fy, REG32(ax_at), REG32(ay_at), (u32)&da);
    step_length(fx, fy, REG32(bx_at), REG32(by_at), (u32)&db);
    (void)da;

    f00 = fp_add_sub(fp_add_sub(fp_subtract(len, db), REG32(0x0005ED10UL)), offset);
    while (fp_cmp(f00, REG32(0x0005ED04UL)) > 0)
        f00 = fp_subtract(f00, REG32(0x0005ED04UL));
    while ((s32)f00 < 0)
        f00 = fp_add_sub(f00, REG32(0x0005ED04UL));

    if (fp_cmp(len, f00) < 0) {
        REG32(0x0005ED10UL) = fp_subtract(len, f00);
        while ((s32)REG32(0x0005ED10UL) < 0)
            REG32(0x0005ED10UL) = fp_add_sub(REG32(0x0005ED10UL), REG32(0x0005ED04UL));
        return;
    }
    frac = fp_divide(f00, len);
    x = fp_add_sub(fp_multiply(fp_subtract(REG32(bx_at), REG32(ax_at)), frac), REG32(ax_at));
    y = fp_add_sub(fp_multiply(fp_subtract(REG32(by_at), REG32(ay_at)), frac), REG32(ay_at));
    move_to_target(x, y);
    rest = fp_subtract(len, f00);
    for (;;) {
        if (!(fp_cmp(rest, REG32(0x0005ED04UL)) > 0))
            break;
        rest = fp_subtract(rest, REG32(0x0005ED04UL));
        if ((s32)rest < (s32)0x3C23D70AUL)              /* under a hundredth */
            continue;
        frac = fp_divide(rest, len);
        x = fp_add_sub(fp_multiply(fp_subtract(REG32(ax_at), REG32(bx_at)), frac), REG32(bx_at));
        y = fp_add_sub(fp_multiply(fp_subtract(REG32(ay_at), REG32(by_at)), frac), REG32(by_at));
        move_to_target(x, y);
    }
    REG32(0x0005ED10UL) = rest;
}

/* ---- H'22EF06: a point out --------------------------------------------
 *
 * With H'021FDC clear the point simply goes to move_to_target. Otherwise
 * the routine keeps the last point at H'021FD4/D8: a fresh start (H'021FCE
 * set) records it and goes; a step no longer than H'021FC4 less a
 * twentieth records and goes; a longer one is filled in with points every
 * H'021FC4 or so along the way -- the count is dist / H'021FC4 + 0.3
 * truncated, the spacing dist over that plus one -- offset by one of the
 * six phases at H'020004, which steps round (H'021FD2) whenever the slot
 * number differs from the last (H'021FD0). A fill point closer than
 * H'021FC8 to either end is not placed. */
void emit_point(u32 x, u32 y, u16 slot)
{
    u32 dx, dy, dist, step, phase, at, back, fx, fy;
    u16 n, k;

    if (REG16(0x00021FDCUL) == 0) {
        move_to_target(x, y);
        return;
    }
    if (REG16(0x00021FCEUL) != 0) {
        REG16(0x00021FCEUL) = 0;
        REG16(0x00021FD2UL) = 0;
        REG16(0x00021FD0UL) = 1;
        REG32(0x00021FD4UL) = x;
        REG32(0x00021FD8UL) = y;
        move_to_target(x, y);
        return;
    }
    dx = fp_subtract(x, REG32(0x00021FD4UL));
    dy = fp_subtract(y, REG32(0x00021FD8UL));
    dist = fp_sqrt(fp_add_sub(fp_multiply(dy, dy), fp_multiply(dx, dx)));
    if (fp_cmp(fp_add_sub(REG32(0x00021FC4UL), 0xBD4CCCCDUL), dist) < 0) {
        n = (u16)fp_to_int(fp_add_sub(fp_divide(dist, REG32(0x00021FC4UL)), 0x3E99999AUL));
        step = fp_divide(dist, fp_add_sub(fp_from_int((u32)(s32)(s16)n), F_ONE));
        if (REG16(0x00021FD0UL) != slot) {
            REG16(0x00021FD2UL) = (u16)(REG16(0x00021FD2UL) + 1);
            if (REG16(0x00021FD2UL) == 6)
                REG16(0x00021FD2UL) = 0;
        }
        phase = REG32(0x00020004UL + (u32)(s32)(s16)(u16)(REG16(0x00021FD2UL) << 2));
        REG16(0x00021FD0UL) = slot;
        for (k = 1; ; k++) {
            at = fp_multiply(fp_subtract(fp_from_int((u32)(s32)(s16)k), phase), step);
            back = fp_subtract(dist, at);
            if (fp_cmp(back, REG32(0x00021FC8UL)) < 0)
                break;
            if (fp_cmp(at, REG32(0x00021FC8UL)) > 0) {
                fx = REG32(0x00021FD4UL);
                if (dx != 0)
                    fx = fp_add_sub(fx, fp_multiply(fp_divide(at, dist), dx));
                fy = REG32(0x00021FD8UL);
                if (dy != 0)
                    fy = fp_add_sub(fy, fp_multiply(fp_divide(at, dist), dy));
                move_to_target(fx, fy);
            }
            if (fp_cmp(back, REG32(0x00021FC4UL)) < 0)
                break;
        }
    }
    REG32(0x00021FD4UL) = x;
    REG32(0x00021FD8UL) = y;
    move_to_target(x, y);
}

/* ---- H'21E59A: a pair of points pulled or pushed -------------------------
 *
 * The two headings between the points and their distance; the pull is the
 * distance times `scale` unless H'05EE98 is set, when it is the scale as
 * given. Twice the pull plus the distance, as a double, below zero means
 * the points cross: both become their midpoint. Otherwise each moves by
 * the pull along its heading to the other -- the first when `w1` is
 * positive, the second when `w2` is. */
void link_pair(u32 x1_at, u32 y1_at, u32 x2_at, u32 y2_at, u32 scale,
               u16 w1, u16 w2)
{
    u32 a12 = 0, a21 = 0, len = 0, pull, d[2], e[2];
    const u32 two[2] = { F_TWO, 0 }, zero[2] = { 0, 0 };

    pull = scale;
    step_angle(REG32(x1_at), REG32(y1_at), REG32(x2_at), REG32(y2_at), (u32)&a12);
    step_angle(REG32(x2_at), REG32(y2_at), REG32(x1_at), REG32(y1_at), (u32)&a21);
    step_length(REG32(x1_at), REG32(y1_at), REG32(x2_at), REG32(y2_at), (u32)&len);
    if (REG16(0x0005EE98UL) == 0)
        pull = fp_multiply(len, scale);

    d_from_float(d, pull);
    d_mul(d, two);
    d_from_float(e, len);
    d_add_copy(d, e);
    if (!nat_dcmp_ge((u32)d, (u32)zero)) {
        REG32(x1_at) = fp_multiply(fp_add_sub(REG32(x2_at), REG32(x1_at)), F_HALF);
        REG32(y1_at) = fp_multiply(fp_add_sub(REG32(y2_at), REG32(y1_at)), F_HALF);
        REG32(x2_at) = REG32(x1_at);
        REG32(y2_at) = REG32(y1_at);
        return;
    }
    if ((s16)w1 > 0) {
        REG32(x1_at) = fp_add_sub(REG32(x1_at), fp_multiply(fp_cos(a21), pull));
        REG32(y1_at) = fp_add_sub(REG32(y1_at), fp_multiply(fp_sin(a21), pull));
    }
    if ((s16)w2 > 0) {
        REG32(x2_at) = fp_add_sub(REG32(x2_at), fp_multiply(fp_cos(a12), pull));
        REG32(y2_at) = fp_add_sub(REG32(y2_at), fp_multiply(fp_sin(a12), pull));
    }
}

/* ---- H'21F3E8: the outline arm's pair out -------------------------------
 *
 * Two points, and the midpoints between each and the last pair kept at
 * H'05ED14..H'05ED20. `kind` 3 walks the rail from the last pair's second
 * point to the midpoints (rail_walk, offset H'05ED0C), aims at the first
 * point and leaves the last pair as it was. Otherwise: a fresh start
 * (H'05ECF4 set) records the first point as the last pair's and clears the
 * phase, or else the rail from the last second point is walked; the first
 * point is aimed at; the rail from the midpoints to the new pair is walked
 * (offset H'05ED08); the second point is aimed at; and the pair becomes
 * the last. H'05ECF6 at 2 is cleared and only the last pair is recorded.
 * H'05ED02 clear marks a command step in H'04E6A8 on the way in. */
void outline_emit(u16 kind, u32 x1_at, u32 y1_at, u32 x2_at, u32 y2_at)
{
    u32 mx1 = 0, my1 = 0, mx2 = 0, my2 = 0;

    if (REG16(0x0005ED02UL) == 0)
        REG16(0x0004E6A8UL) = 1;
    if (REG16(0x0005ECF6UL) == 2) {
        REG16(0x0005ECF6UL) = 0;
        goto tail;
    }
    mx1 = fp_multiply(fp_add_sub(REG32(x1_at), REG32(0x0005ED14UL)), F_HALF);
    my1 = fp_multiply(fp_add_sub(REG32(y1_at), REG32(0x0005ED18UL)), F_HALF);
    mx2 = fp_multiply(fp_add_sub(REG32(x2_at), REG32(0x0005ED1CUL)), F_HALF);
    my2 = fp_multiply(fp_add_sub(REG32(y2_at), REG32(0x0005ED20UL)), F_HALF);
    if (kind == 3) {
        rail_walk(0x0005ED1CUL, 0x0005ED20UL, (u32)&mx2, (u32)&my2, (u32)&mx1, (u32)&my1,
                  REG32(0x0005ED0CUL));
        move_to_target(REG32(x1_at), REG32(y1_at));
        return;
    }
    if (REG16(0x0005ECF4UL) != 0) {
        REG16(0x0005ECF4UL) = 0;
        REG32(0x0005ED14UL) = REG32(x1_at);
        REG32(0x0005ED18UL) = REG32(y1_at);
        REG32(0x0005ED10UL) = 0;
    } else {
        rail_walk(0x0005ED1CUL, 0x0005ED20UL, (u32)&mx2, (u32)&my2, (u32)&mx1, (u32)&my1,
                  REG32(0x0005ED0CUL));
    }
    move_to_target(REG32(x1_at), REG32(y1_at));
    rail_walk((u32)&mx1, (u32)&my1, x1_at, y1_at, x2_at, y2_at, REG32(0x0005ED08UL));
    move_to_target(REG32(x2_at), REG32(y2_at));
tail:
    REG32(0x0005ED14UL) = REG32(x1_at);
    REG32(0x0005ED18UL) = REG32(y1_at);
    REG32(0x0005ED1CUL) = REG32(x2_at);
    REG32(0x0005ED20UL) = REG32(y2_at);
}

/* ---- H'22BEDC: the pair out, blended with the last -----------------------
 *
 * The last pair is H'05ED44/48 and H'05ED4C/50, its scale H'05ED54 (the
 * one before at H'05ED58). With the last pair's x at or past NOWHERE it is
 * a fresh start: H'021FCE is raised and the pair is only recorded. Else
 * the first point is pulled toward the mean of the last second point and
 * the new second point by 1 - scale (when H'059EBE is set), the last
 * first point goes out, the last second point is pulled toward the mean
 * of the new first point and the last first point by 1 - the older scale
 * (H'059EC0), and goes out; a `kind` of 2 then pulls the new first point
 * toward the new second by 1 - the ring's scale and sends both out. The
 * record: the pair, the scales shifted, the ring's scale H'05ED24[H'05ED40]
 * taken; a `kind` of 3 sends the first point out after it.
 *
 * Each point goes out through emit_point when H'021FDC is set, with a slot
 * number that flips between 0 and 1 from call to call -- and its first
 * value is R4 AS THE CALLER LEFT IT, which is `kind` (H'22A3E6 copies the
 * kind into R4 before the call). Otherwise through move_to_target. */
static void pair_out(u32 x, u32 y, u16 *slot)
{
    if (REG16(0x00021FDCUL) != 0) {
        emit_point(x, y, *slot);
        *slot = (*slot == 0) ? 1 : 0;
    } else {
        move_to_target(x, y);
    }
}

void pair_emit(u16 kind, u32 x_at, u32 y_at, u32 ux, u32 uy)
{
    u16 slot = kind;

    REG16(0x0004E6A8UL) = 0;
    if ((s32)REG32(0x0005ED44UL) >= (s32)NOWHERE_F) {
        REG16(0x00021FCEUL) = 1;
        slot = 1;
        goto record;
    }
    if (REG16(0x00059EBEUL) != 0) {
        u32 t;

        t = fp_subtract(fp_divide(fp_add_sub(REG32(0x0005ED4CUL), ux), F_TWO), REG32(x_at));
        t = fp_multiply(t, fp_subtract(F_ONE, REG32(0x0005ED54UL)));
        REG32(x_at) = fp_add_sub(REG32(x_at), t);
        t = fp_subtract(fp_divide(fp_add_sub(REG32(0x0005ED50UL), uy), F_TWO), REG32(y_at));
        t = fp_multiply(t, fp_subtract(F_ONE, REG32(0x0005ED54UL)));
        REG32(y_at) = fp_add_sub(REG32(y_at), t);
    }
    if (REG16(0x0005ECF4UL) != 0)
        REG16(0x0005ECF4UL) = 0;
    pair_out(REG32(0x0005ED44UL), REG32(0x0005ED48UL), &slot);
    if (REG16(0x00059EC0UL) != 0) {
        u32 t;

        t = fp_subtract(fp_divide(fp_add_sub(REG32(x_at), REG32(0x0005ED44UL)), F_TWO),
                        REG32(0x0005ED4CUL));
        t = fp_multiply(t, fp_subtract(F_ONE, REG32(0x0005ED58UL)));
        REG32(0x0005ED4CUL) = fp_add_sub(REG32(0x0005ED4CUL), t);
        t = fp_subtract(fp_divide(fp_add_sub(REG32(y_at), REG32(0x0005ED48UL)), F_TWO),
                        REG32(0x0005ED50UL));
        t = fp_multiply(t, fp_subtract(F_ONE, REG32(0x0005ED58UL)));
        REG32(0x0005ED50UL) = fp_add_sub(REG32(0x0005ED50UL), t);
    }
    pair_out(REG32(0x0005ED4CUL), REG32(0x0005ED50UL), &slot);
    if (kind == 2) {
        if (REG16(0x00059EBEUL) != 0) {
            const u32 sc = REG32(0x0005ED24UL +
                                 (u32)(s32)(s16)(u16)(REG16(0x0005ED40UL) << 2));
            u32 t;

            t = fp_multiply(fp_subtract(F_ONE, sc), fp_subtract(ux, REG32(x_at)));
            REG32(x_at) = fp_add_sub(REG32(x_at), t);
            t = fp_multiply(fp_subtract(F_ONE, sc), fp_subtract(uy, REG32(y_at)));
            REG32(y_at) = fp_add_sub(REG32(y_at), t);
        }
        pair_out(REG32(x_at), REG32(y_at), &slot);
        pair_out(ux, uy, &slot);
        return;
    }
record:
    REG32(0x0005ED44UL) = REG32(x_at);
    REG32(0x0005ED48UL) = REG32(y_at);
    REG32(0x0005ED4CUL) = ux;
    REG32(0x0005ED50UL) = uy;
    REG32(0x0005ED58UL) = REG32(0x0005ED54UL);
    REG32(0x0005ED54UL) = REG32(0x0005ED24UL + (u32)(s32)(s16)(u16)(REG16(0x0005ED40UL) << 2));
    if (kind == 3)
        pair_out(REG32(x_at), REG32(y_at), &slot);
}

/* ---- H'22A3E6: one ring slot out ------------------------------------------
 *
 * The fitter's emit for a slot: the ring stepped (ring_step, unless the
 * kind is 3); then, on a satin run (H'04E69E) or the sweep drop (H'05ED26),
 * the pair linked by H'05EE9A/9E/A0 when that scale is set and sent as a
 * pair (pair_emit); on an outline run (H'04E6A2) sent through
 * outline_emit; otherwise nothing. */
void slot_emit(u16 kind, u32 x1_at, u32 y1_at, u32 x2_at, u32 y2_at)
{
    if (kind != 3)
        ring_step(kind);
    if (REG16(0x0004E69EUL) != 0 || REG16(0x0005ED26UL) != 0) {
        if (REG32(0x0005EE9AUL) != 0)
            link_pair(x1_at, y1_at, x2_at, y2_at, REG32(0x0005EE9AUL),
                      REG16(0x0005EE9EUL), REG16(0x0005EEA0UL));
        pair_emit(kind, x1_at, y1_at, REG32(x2_at), REG32(y2_at));
    } else if (REG16(0x0004E6A2UL) != 0) {
        outline_emit(kind, x1_at, y1_at, x2_at, y2_at);
    }
}

/* ---- H'22703E: the closing pair of a run ---------------------------------
 *
 * Called by curve_fit when the plan runs out on the second pass. The
 * heading from the second working point to the first; the first point's
 * offset from the line through ring slot `i` at that heading; the two
 * scales through out1/out2 (a zero becomes a hundredth), their ratio times the
 * offset -- the smaller over the larger, and capped at twice when the
 * second is the larger (as a double) -- and no more than the second times
 * H'05EDF2; then side_point, that far off the working pair on the side
 * away from ring slot `e1`, into the second point's slots. The two ring
 * tables are the caller's, indexed by eight bytes a slot from one. */
void closing_pair(u32 out1_at, u32 out2_at, u16 i, u16 e1, u32 tab_a, u32 tab_b,
                  u32 p22_at, u32 p1a_at, u32 p0a_at, u32 p12_at)
{
    u32 head = 0, off = 0, dist, cap;
    const u32 ia = (u32)(s32)(s16)(u16)(i << 3), ie = (u32)(s32)(s16)(u16)(e1 << 3);

    step_angle(REG32(p22_at + 4), REG32(p1a_at + 4), REG32(p22_at), REG32(p1a_at), (u32)&head);
    offset_from_line(REG32(tab_a + ia - 8), REG32(tab_b + ia - 8),
                     REG32(p0a_at), REG32(p12_at), head, (u32)&off);
    if (REG32(out1_at) == 0)
        REG32(out1_at) = 0x3C23D70AUL;
    if (REG32(out2_at) == 0)
        REG32(out2_at) = 0x3C23D70AUL;
    if (fp_cmp(REG32(out1_at), REG32(out2_at)) > 0) {
        dist = fp_multiply(fp_divide(REG32(out2_at), REG32(out1_at)), off);
    } else {
        const u32 two[2] = { F_TWO, 0 };
        u32 q, d[2];

        q = fp_divide(REG32(out2_at), REG32(out1_at));
        d_from_float(d, q);
        dist = fp_multiply(nat_dcmp_gt((u32)d, (u32)two) ? F_TWO : q, off);
    }
    cap = fp_multiply(REG32(out2_at), REG32(0x0005EDF2UL));
    if (fp_cmp(dist, cap) > 0)
        dist = cap;
    side_point(dist, REG32(p22_at + 4), REG32(p1a_at + 4), REG32(p22_at), REG32(p1a_at),
               REG32(tab_a + ie - 4), REG32(tab_b + ie - 4), p0a_at + 4, p12_at + 4);
}

/* ---- H'22EA74: the pair spread apart --------------------------------------
 *
 * Only when the spread H'05EDF2 is past 1.0 and v64 < v68 (fp_cmp): each
 * point of the working pair (x through p0a_at, y through p12_at, two
 * slots each) is moved off the line through the pair, away from ring slot
 * `i`'s point, by half the spread's excess over 1.0 times a scale -- `k`
 * for the first point, v4a for the second -- and both are written back
 * together, so the second's move sees the first still in place. */
void spread_pair(u32 k, u32 v4a, u32 v64, u32 v68, u32 tab_a, u32 tab_b, u16 i,
                 u32 p0a_at, u32 p12_at)
{
    u32 half, x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    const u32 ia = (u32)(s32)(s16)(u16)(i << 3);

    if (!((s32)REG32(0x0005EDF2UL) > (s32)F_ONE))
        return;
    if (!(fp_cmp(v64, v68) < 0))
        return;
    half = fp_multiply(fp_add_sub(REG32(0x0005EDF2UL), 0xBF800000UL), F_HALF);
    side_point(fp_multiply(half, k), REG32(p0a_at), REG32(p12_at),
               REG32(p0a_at + 4), REG32(p12_at + 4),
               REG32(tab_a + ia - 8), REG32(tab_b + ia - 8), (u32)&x1, (u32)&y1);
    side_point(fp_multiply(half, v4a), REG32(p0a_at + 4), REG32(p12_at + 4),
               REG32(p0a_at), REG32(p12_at),
               REG32(tab_a + ia - 4), REG32(tab_b + ia - 4), (u32)&x2, (u32)&y2);
    REG32(p0a_at) = x1;
    REG32(p12_at) = y1;
    REG32(p0a_at + 4) = x2;
    REG32(p12_at + 4) = y2;
}

/* ---- the point tables ----------------------------------------------------
 *
 * H'04EAFA (x) and H'050A3A (y): two longwords a plan row, a row eight
 * bytes and a column four, the index summed as a word and sign-extended.
 * A caller's ring table (the working pairs at curve_fit's frame 0x84 and
 * 0xAC) has the same shape, slot `p` counted from one. */
static u32 gidx(u16 row, u16 col)
{
    return (u32)(s32)(s16)(u16)((u16)(row << 3) + (u16)(col << 2));
}
#define GX(r, c) REG32(0x0004EAFAUL + gidx((r), (c)))
#define GY(r, c) REG32(0x00050A3AUL + gidx((r), (c)))

static u32 ring_at(u32 tab, u16 p, u16 c)
{
    return tab + (u32)(s32)(s16)(u16)(p << 3) + (u32)(s32)(s16)(u16)(c << 2) - 8;
}
#define RX(p, c) REG32(ring_at(tab_x, (p), (c)))
#define RY(p, c) REG32(ring_at(tab_y, (p), (c)))

/* ---- H'22E4AE: narrow_fit's tail ------------------------------------------
 *
 * Walks the plan rows from `w10` to `uw0c` through the block cursor
 * H'05BE04, counting the rows whose word at H'05874C is zero; at the next
 * non-zero row the run of zeros gets column `e1` of the point tables
 * filled in by linear interpolation between the row before the run and
 * this one. A run left at the end is filled in the same way only when
 * twice `uw0c` is not `count`. The word at out_at is cleared. */
static void narrow_span(u16 r0, u16 e0, u16 col)
{
    const u16 cur = REG16(0x0005BE04UL);
    u16 e2;

    for (e2 = 1; !((s16)e2 > (s16)e0); e2++) {
        const u16 r1 = (u16)(e2 + r0);
        const u32 t = fp_divide(fp_from_int((u32)(s32)(s16)e2),
                                fp_from_int((u32)(s32)(s16)(u16)(e0 + 1)));
        u32 base;

        base = GX(r0, col);
        GX(r1, col) = fp_add_sub(fp_multiply(fp_subtract(GX(cur, col), base), t), base);
        base = GY(r0, col);
        GY(r1, col) = fp_add_sub(fp_multiply(fp_subtract(GY(cur, col), base), t), base);
    }
}

void narrow_tail(u16 w10, u16 uw0c, u16 e1, u16 count, u32 out_at)
{
    const int mism = ((u16)(uw0c << 1) != count);
    u16 r0, e0 = 0;

    REG16(out_at) = 0;
    REG16(0x0005BE04UL) = (u16)(w10 - 1);
    r0 = (u16)(w10 - 1);
    for (;;) {
        const u16 cur = (u16)(REG16(0x0005BE04UL) + 1);

        REG16(0x0005BE04UL) = cur;
        if ((s16)cur > (s16)uw0c)
            break;
        if (REG16(0x0005874CUL + (u32)(s32)(s16)(u16)(cur << 1)) == 0) {
            e0++;
            continue;
        }
        if ((s16)e0 > 0)
            narrow_span(r0, e0, e1);
        r0 = REG16(0x0005BE04UL);
        e0 = 0;
    }
    if (mism && (s16)e0 > 0)
        narrow_span(r0, e0, e1);
}

/* ---- H'228248: the two offsets and their scale ---------------------------
 *
 * Three plan rows named by word pairs at p36_at (row) and p3c_at (column),
 * three words each: the block's own, the next, the one after. The heading
 * from the block cursor's row to the second is written through ang_at;
 * the first row's offset from the line through the second at that heading
 * goes out through o4e_at (with a row of zero or less, the point is
 * v84/H'05EEB4, vac/H'05EEB8 instead); the third row's offset from the
 * line through the cursor's row through o4a_at. When H'05EEA2 is set with
 * a positive H'05EEA4 on a satin run, both are scaled so the larger is
 * pulled toward the smaller by that fraction. The larger, times H'05EE84
 * on a satin run or the sweep drop and H'05EE8C otherwise, is the gap
 * through o2a_at, kept as the running maximum at o64_at and in H'04E7B4. */
void gap_scales(u32 p3c_at, u32 p36_at, u32 ang_at, u32 v84_at, u32 vac_at,
                u32 o4e_at, u32 o4a_at, u32 o2a_at, u32 o64_at)
{
    const u32 x0 = GX(REG16(p36_at), REG16(p3c_at));
    const u32 y0 = GY(REG16(p36_at), REG16(p3c_at));
    const u32 x1 = GX(REG16(p36_at + 4), REG16(p3c_at + 4));
    const u32 y1 = GY(REG16(p36_at + 4), REG16(p3c_at + 4));
    const u32 xc = GX(REG16(0x0005BE04UL), REG16(0x0005BE02UL));
    const u32 yc = GY(REG16(0x0005BE04UL), REG16(0x0005BE02UL));
    u32 x2, y2, mx;

    step_angle(xc, yc, x1, y1, ang_at);
    if ((s16)REG16(p36_at) > 0) {
        offset_from_line(x0, y0, x1, y1, REG32(ang_at), o4e_at);
    } else {
        const u32 px = fp_divide(REG32(v84_at), REG32(0x0005EEB4UL));
        const u32 py = fp_divide(REG32(vac_at), REG32(0x0005EEB8UL));

        offset_from_line(px, py, x1, y1, REG32(ang_at), o4e_at);
    }
    x2 = GX(REG16(p36_at + 2), REG16(p3c_at + 2));
    y2 = GY(REG16(p36_at + 2), REG16(p3c_at + 2));
    offset_from_line(x2, y2, xc, yc, REG32(ang_at), o4a_at);
    mx = (fp_cmp(REG32(o4e_at), REG32(o4a_at)) > 0) ? REG32(o4e_at) : REG32(o4a_at);
    if (REG16(0x0005EEA2UL) != 0 && (s32)REG32(0x0005EEA4UL) > 0
        && REG16(0x0004E69EUL) != 0) {
        const u32 mn = (fp_cmp(REG32(o4e_at), REG32(o4a_at)) < 0) ? REG32(o4e_at)
                                                                    : REG32(o4a_at);

        if (fp_cmp(mx, mn) > 0) {
            const u32 to = fp_subtract(mx, fp_multiply(fp_subtract(mx, mn),
                                                       REG32(0x0005EEA4UL)));
            const u32 k = fp_divide(mx, to);

            REG32(o4e_at) = fp_multiply(REG32(o4e_at), k);
            REG32(o4a_at) = fp_multiply(REG32(o4a_at), k);
        }
    }
    REG32(o2a_at) = (fp_cmp(REG32(o4e_at), REG32(o4a_at)) > 0) ? REG32(o4e_at)
                                                                 : REG32(o4a_at);
    if (REG16(0x0004E69EUL) != 0 || REG16(0x0005ED26UL) != 0)
        REG32(o2a_at) = fp_multiply(REG32(o2a_at), REG32(0x0005EE84UL));
    else
        REG32(o2a_at) = fp_multiply(REG32(o2a_at), REG32(0x0005EE8CUL));
    REG32(o64_at) = (fp_cmp(REG32(o2a_at), REG32(o64_at)) > 0) ? REG32(o2a_at)
                                                                 : REG32(o64_at);
    REG32(0x0004E7B4UL) = REG32(o2a_at);
}

/* ---- H'226C12: the ring opened ---------------------------------------------
 *
 * Both ring tables set to NOWHERE, five slots by two, and the flag word
 * cleared. Past the first block: the row pair's third words take the
 * cursor and, on a satin run or with H'05BE08 at zero or less, the cursor
 * is stepped back one (cursor_advance with -1), H'05EDCE dropped by two,
 * and slot `i` takes the four longwords at H'05ECF8/FC and H'05ECEC/F0;
 * otherwise plan_index is run for each column from the pass table
 * H'05DD46 and slot `i` takes the cursor's point scaled by
 * H'05EEB4/B8. Either way H'05ECF6 is set to 2. On the first block the
 * row pair's second and third words take the cursor and plan_step is
 * run twice, slot `i` taking the scaled cursor point each time. */
void fit_open(u32 step_at, u32 w1a_at, u32 tab_x, u32 tab_y, u16 i, u32 o5c_at,
              u32 p3c_at, u32 p36_at, u32 flag_at)
{
    u16 e2, r1, f02 = 0;

    REG16(flag_at) = 0;
    for (e2 = 1; !((s16)e2 > 2); e2++)
        for (r1 = 1; !((s16)r1 > 5); r1++) {
            RX(r1, (u16)(e2 - 1)) = NOWHERE_F;
            RY(r1, (u16)(e2 - 1)) = NOWHERE_F;
        }
    if ((s16)REG16(0x0005BE04UL) > 1)
        REG16(o5c_at) = 0;
    if ((s16)REG16(0x0005BE04UL) > 1) {
        if (REG16(0x0004E69EUL) != 0 || !((s16)REG16(0x0005BE08UL) > 0)) {
            REG16(p3c_at + 4) = REG16(0x0005BE02UL);
            REG16(p36_at + 4) = REG16(0x0005BE04UL);
            cursor_advance(0xFFFF, p3c_at + 4, p36_at + 4, (u32)&f02);
            REG32(0x0005EDCEUL) = REG32(0x0005EDCEUL) - 2;
            RX(i, 0) = REG32(0x0005ECF8UL);
            RY(i, 0) = REG32(0x0005ECFCUL);
            RX(i, 1) = REG32(0x0005ECECUL);
            RY(i, 1) = REG32(0x0005ECF0UL);
        } else {
            for (e2 = 1; !((s16)e2 > 2); e2++) {
                const u16 c = (u16)(e2 - 1);

                plan_index(REG16(0x0005DD46UL
                                 + (u32)(s32)(s16)(u16)((u16)(REG16(0x0005BE08UL) << 2)
                                                        + (u16)(c << 1))),
                           0x0005BE02UL, 0x0005BE04UL);
                RX(i, c) = fp_multiply(GX(REG16(0x0005BE04UL), REG16(0x0005BE02UL)),
                                       REG32(0x0005EEB4UL));
                RY(i, c) = fp_multiply(GY(REG16(0x0005BE04UL), REG16(0x0005BE02UL)),
                                       REG32(0x0005EEB8UL));
            }
        }
        REG16(0x0005ECF6UL) = 2;
        return;
    }
    REG16(p3c_at + 2) = REG16(0x0005BE02UL);
    REG16(p36_at + 2) = REG16(0x0005BE04UL);
    for (e2 = 1; !((s16)e2 > 2); e2++) {
        const u16 c = (u16)(e2 - 1);

        REG16(p3c_at + 4) = REG16(0x0005BE02UL);
        REG16(p36_at + 4) = REG16(0x0005BE04UL);
        plan_step(0, REG16(w1a_at), step_at, 0x0005BE02UL, 0x0005BE04UL,
                  0x0005BE06UL, 0x0005BE08UL, flag_at);
        RX(i, c) = fp_multiply(GX(REG16(0x0005BE04UL), REG16(0x0005BE02UL)),
                               REG32(0x0005EEB4UL));
        RY(i, c) = fp_multiply(GY(REG16(0x0005BE04UL), REG16(0x0005BE02UL)),
                               REG32(0x0005EEB8UL));
    }
}

/* ---- H'220C3A: the ring settled ------------------------------------------
 *
 * The ring of five working pairs (tab_x/tab_y, slot cursor at p00_at),
 * the target gap through p2a_at, the new pair at p22_at/p1a_at and the
 * pair of offsets at p02_at. With the larger offset at a tenth or more
 * the cursor steps on (round the five) and the slot it lands on goes out
 * (slot_emit, kind 0) if it holds a point; the new pair takes the slot.
 * The larger offset, less the gap when half the gap is under it, is the
 * error: its sign is kept, and under a tenth (as a double) nothing more
 * is done. The step is a quarter of it. Then, walking back round the ring
 * from the slot before the cursor to the one before the start, over the
 * empty slots: the previous slot's heading; the gap is set to the larger
 * of the back slot's offsets from the line through the previous slot,
 * plus the signed step; the offsets of the previous slot from the line
 * through the slot before it go out through p02_at; when the two agree
 * within the step, done; when the gap is under their larger the previous
 * slot is pulled toward the slot before it by the ratio, else it is
 * pushed toward the back slot by the fraction of the way (out of range,
 * by nothing, and the slot is marked to be emptied). Then the slot last
 * worked on is emptied if the error was positive and it was not held,
 * and the ring from the start goes out slot by slot, the last one with
 * kind 2, or kind 3 with `mode` set (which also clears H'059EBE/C0). */
void ring_settle(u16 mode, u32 p00_at, u32 p2a_at, u32 p22_at, u32 p1a_at,
                 u32 p02_at, u32 tab_x, u32 tab_y)
{
    const u16 N = 5;
    u32 err, step, head = 0, o36 = 0, o32 = 0, larger = 0, frac = 0, o18 = 0, o1c = 0;
    u16 start, back = 0, prev, fwd = 0, last = 0, held = 1, sign, r1, s;

    err = (fp_cmp(REG32(p02_at), REG32(p02_at + 4)) > 0) ? REG32(p02_at)
                                                          : REG32(p02_at + 4);
    if ((s32)err >= (s32)0x3DCCCCCDL) {
        u16 p = (u16)(REG16(p00_at) + 1);

        REG16(p00_at) = p;
        if ((s16)p > (s16)N)
            REG16(p00_at) = (u16)(REG16(p00_at) - N);
        p = REG16(p00_at);
        if ((s32)RX(p, 0) < (s32)NOWHERE_F)
            slot_emit(0, ring_at(tab_x, p, 0), ring_at(tab_y, p, 0),
                      ring_at(tab_x, p, 1), ring_at(tab_y, p, 1));
    }
    for (r1 = 0; r1 < 2; r1++) {
        RX(REG16(p00_at), r1) = REG32(p22_at + (u32)(s32)(s16)(u16)(r1 << 2));
        RY(REG16(p00_at), r1) = REG32(p1a_at + (u32)(s32)(s16)(u16)(r1 << 2));
    }
    start = REG16(p00_at);
    if (fp_cmp(fp_multiply(REG32(p2a_at), F_HALF), err) < 0)
        err = fp_subtract(err, REG32(p2a_at));
    {
        const u32 zero[2] = { 0, 0 }, tenth[2] = { 0x3FB99999UL, 0x9999999AUL };
        u32 d[2];

        d_from_float(d, err);
        sign = nat_dcmp_ge((u32)d, (u32)zero) ? 1 : 0xFFFF;
        d_from_float(d, err & 0x7FFFFFFFUL);
        if (!nat_dcmp_ge((u32)d, (u32)tenth))
            goto tail;
    }
    step = fp_divide(err & 0x7FFFFFFFUL, fp_from_int((u32)(s32)(s16)(u16)(N - 1)));
    back = (u16)(REG16(p00_at) - 1);
    if ((s16)back < 1)
        back = N;
    for (;;) {
        if ((s32)RX(REG16(p00_at), 0) < (s32)NOWHERE_F && (s32)RX(back, 0) < (s32)NOWHERE_F)
            break;
        REG16(p00_at) = back;
        back = (u16)(back - 1);
        if ((s16)back < 1)
            back = N;
        if (back == start)
            goto tail;
    }
    for (;;) {
        fwd = REG16(p00_at);
        REG16(p00_at) = back;
        back = (u16)(back - 1);
        if ((s16)back < 1)
            back = N;
        if (back == start)
            goto tail;
        if (!((s32)RX(back, 0) < (s32)NOWHERE_F))
            continue;
        prev = REG16(p00_at);
        last = prev;
        step_angle(RX(prev, 1), RY(prev, 1), RX(prev, 0), RY(prev, 0), (u32)&head);
        offset_from_line(RX(back, 0), RY(back, 0), RX(prev, 0), RY(prev, 0), head, (u32)&o36);
        offset_from_line(RX(back, 1), RY(back, 1), RX(prev, 1), RY(prev, 1), head, (u32)&o32);
        REG32(p2a_at) = (fp_cmp(o36, o32) > 0) ? o36 : o32;
        REG32(p2a_at) = fp_add_sub(REG32(p2a_at),
                                   fp_multiply(fp_from_int((u32)(s32)(s16)sign), step));
        offset_from_line(RX(prev, 0), RY(prev, 0), RX(fwd, 0), RY(fwd, 0), head, p02_at);
        offset_from_line(RX(prev, 1), RY(prev, 1), RX(fwd, 1), RY(fwd, 1), head, p02_at + 4);
        larger = (fp_cmp(REG32(p02_at), REG32(p02_at + 4)) > 0) ? REG32(p02_at)
                                                                 : REG32(p02_at + 4);
        if (!(fp_cmp(fp_subtract(REG32(p2a_at), larger) & 0x7FFFFFFFUL, step) > 0))
            goto tail;
        if (fp_cmp(REG32(p2a_at), larger) < 0) {
            frac = fp_divide(REG32(p2a_at), larger);
            for (r1 = 0; r1 < 2; r1++) {
                u32 b;

                b = RX(fwd, r1);
                RX(prev, r1) = fp_add_sub(fp_multiply(fp_subtract(RX(prev, r1), b), frac), b);
                b = RY(fwd, r1);
                RY(prev, r1) = fp_add_sub(fp_multiply(fp_subtract(RY(prev, r1), b), frac), b);
            }
        } else {
            u32 far;

            offset_from_line(RX(back, 0), RY(back, 0), RX(fwd, 0), RY(fwd, 0), head, (u32)&o18);
            offset_from_line(RX(back, 1), RY(back, 1), RX(fwd, 1), RY(fwd, 1), head, (u32)&o1c);
            far = (fp_cmp(o18, o1c) > 0) ? o18 : o1c;
            if (!(fp_cmp(fp_subtract(far, REG32(p2a_at)) & 0x7FFFFFFFUL, step) > 0))
                goto tail;
            frac = fp_divide(fp_subtract(REG32(p2a_at), larger), fp_subtract(far, larger));
            if ((s32)frac < 0 || (s32)frac > (s32)F_ONE) {
                frac = 0;
                held = 0;
            }
            for (r1 = 0; r1 < 2; r1++) {
                u32 t;

                t = fp_multiply(fp_subtract(RX(back, r1), RX(prev, r1)), frac);
                RX(prev, r1) = fp_add_sub(RX(prev, r1), t);
                t = fp_multiply(fp_subtract(RY(back, r1), RY(prev, r1)), frac);
                RY(prev, r1) = fp_add_sub(RY(prev, r1), t);
            }
        }
    }
tail:
    if ((s16)sign > 0 && last != 0 && held != 0)
        for (r1 = 0; r1 < 2; r1++) {
            RX(last, r1) = NOWHERE_F;
            RY(last, r1) = NOWHERE_F;
        }
    s = start;
    r1 = 1;
    do {
        s = (u16)(s + 1);
        if ((s16)s > (s16)N)
            s = (u16)(s - N);
        if (s == start) {
            if (mode != 0) {
                r1 = 3;
                REG16(0x00059EBEUL) = 0;
                REG16(0x00059EC0UL) = 0;
            } else {
                r1 = 2;
            }
        }
        if ((s32)RX(s, 0) < (s32)NOWHERE_F)
            slot_emit(r1, ring_at(tab_x, s, 0), ring_at(tab_y, s, 0),
                      ring_at(tab_x, s, 1), ring_at(tab_y, s, 1));
    } while (s != start);
}
