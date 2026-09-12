/* The design's transformed extent, and laying it out on the hoop.
 *
 * H'20398C is the largest routine in the module: reached from main_dispatch,
 * it scales the design record's fields, rotates the four corners of the
 * design's box, works out where that box sits in the hoop, and starts the
 * motion that sews it. This file holds that routine and the small helpers it
 * leans on, rebuilt as they are reached.
 *
 * THE BOUNDING-BOX HELPERS
 * H'207B3E and H'207BAC find the far and near edge of a set of four floats
 * -- the four rotated corner coordinates on one axis -- and push the edge
 * out by ten units of margin. The module hands them the four values the
 * module's way: the first in ER6, the other three stacked, the one nearest
 * the return address read as `@(H'0C,ER7)` once the two-slot prologue is in
 * place. The rebuild takes them as four ordinary arguments; the comparison
 * cases marshal each side its own way.
 */
#include "app_native.h"

/* the record item, and the byte/word fields of its sixteen-byte record,
 * shared by every routine here that reads the design record */
#define ITEM      REG8(0x00020422UL)
static u32 ib16(void) { return (u32)(s32)(s16)(u16)((u16)ITEM << 4); }
#define REC(f)    REG8(0x0002001CUL + ib16() + (f))
#define RECW(a)   REG16((a) + ib16())

/* negate a float unless its top word is zero (the original's MOV.W E6,E6 /
 * BEQ / XOR #H'8000,E6) */
static u32 neg_if(u32 v)
{
    return ((u16)(v >> 16) != 0) ? (v ^ 0x80000000UL) : v;
}

/* H'207B3E -- the far edge of four values, plus ten. */
u32 outer_max(u32 v0, u32 v1, u32 v2, u32 v3)
{
    u32 m = v0;

    if (fp_cmp(m, v1) <= 0) m = v1;
    if (fp_cmp(m, v2) <= 0) m = v2;
    if (fp_cmp(m, v3) <= 0) m = v3;
    return fp_add_sub(m, 0x41200000UL);        /* + 10.0 */
}

/* H'207BAC -- the near edge of four values, less ten. */
u32 outer_min(u32 v0, u32 v1, u32 v2, u32 v3)
{
    u32 m = v0;

    if (fp_cmp(m, v1) >= 0) m = v1;
    if (fp_cmp(m, v2) >= 0) m = v2;
    if (fp_cmp(m, v3) >= 0) m = v3;
    return fp_add_sub(m, 0xC1200000UL);        /* - 10.0 */
}

/* H'205388 -- lock a pair to the smaller magnitude.
 *
 * Both *a and *b come back at the SMALLER of their two magnitudes, each
 * keeping its own sign. H'20398C uses it to make the design's box square to
 * whichever side is shorter. The sign is taken as the original does, from a
 * signed compare of the float's bit pattern, so a negative zero counts as
 * negative; the magnitude is the pattern with its top bit cleared.
 *
 * The module hands *a's address in ER6 and *b's stacked; the rebuild takes
 * the two as ordinary pointer arguments. */
void pair_min_mag(u32 a_ptr, u32 b_ptr)
{
    const u32 sa = ((s32)REG32(a_ptr) >= 0) ? 0x3F800000UL : 0xBF800000UL;
    const u32 sb = ((s32)REG32(b_ptr) >= 0) ? 0x3F800000UL : 0xBF800000UL;
    const u32 ma = REG32(a_ptr) & 0x7FFFFFFFUL;
    const u32 mb = REG32(b_ptr) & 0x7FFFFFFFUL;
    const u32 m  = (fp_cmp(ma, mb) < 0) ? ma : mb;

    REG32(a_ptr) = fp_multiply(m, sa);
    REG32(b_ptr) = fp_multiply(m, sb);
}

/* H'208BDE / H'208F9A -- does the box still clear the x / y region edge?
 *
 * The positioner asks before a nudge whether the design's rotated box, at
 * the position it holds now and a rotation the `mode` argument tweaks, still
 * sits inside the region on one axis. It answers 1 while it fits and 0 when
 * a corner would cross. `fits_x` reads the x position (H'020028) and x edge
 * (H'0203E8); `fits_y` is the same over the y globals (H'02002A / H'0203EA)
 * with the y motor register -- one written from the other's shape.
 *
 * Two short-circuits come first: a box already pushed to the near or far
 * edge in a matching state is taken as fitting. Then the box's half-diagonal
 * and corner angle, the rotation (turned by the record's field, less six
 * units when `mode` is 1, then to radians), and two cos projections that
 * must BOTH clear `edge - |pos|*10 - 22`.
 *
 * `mode` arrives in ER6 (the rebuild takes it as an argument). Modes other
 * than 0 and 1 never occur -- the callers pass one of the two -- and the
 * original would read an unset frame slot for the rotation there; the
 * rebuild leaves it zero, which no case reaches.
 */
static const u32 D_PI_180[2] = { 0x3F91DF45UL, 0xA50DE270UL };

static u8 axis_fits_body(u32 mode, u32 pos_addr, u32 edge_addr)
{
    const u16 pos = RECW(pos_addr);
    u32 width, height, diag, ang = 0, rot = 0, dt[2];
    int b;

    {
        const u32 xs = fp_divide(fp_multiply(fp_from_uint(REC(0)),
                                             0x40000000UL), 0x42C80000UL);
        const u32 ys = fp_divide(fp_multiply(fp_from_uint(REC(1)),
                                             0x40000000UL), 0x42C80000UL);
        const u32 tbl = (u32)(s32)(s16)(u16)((u16)REG8(0x000201DCUL + ib16()) << 1);
        width  = fp_multiply(fp_from_uint(REG16(0x00028ECEUL + tbl)), xs);
        height = fp_multiply(fp_from_uint(REG16(0x00028F06UL + tbl)), ys);
    }
    diag = fp_sqrt(fp_add_sub(fp_multiply(height, height),
                              fp_multiply(width, width)));
    if (width != 0)
        ang = fp_atan_signed(fp_divide(height, width));

    if ((u8)mode == 1)
        rot = fp_add_sub(fp_from_uint(REC(6)), 0xC0C00000UL);   /* - 6 */
    else if ((u8)mode == 0)
        rot = fp_from_uint(REC(6));
    rot = fp_add_sub(fp_multiply(rot, 0x40A00000UL), 0xC3340000UL);  /* *5 - 180 */
    d_from_float(dt, rot);
    d_mul(dt, D_PI_180);
    rot = d_to_float(dt);
    if (REC(5) == 1)
        rot = neg_if(rot);

    for (b = 0; b < 2; b++) {
        u32 proj = fp_multiply(fp_cos((b == 0) ? fp_add_sub(ang, rot)
                                               : fp_subtract(rot, ang)), diag);
        u16 r2, e2;

        if ((s32)proj < 0) proj = neg_if(proj);
        r2 = (u16)(abs_word(pos) * 10);
        e2 = (u16)(REG16(edge_addr) - (u16)fp_to_int(proj));
        if ((s16)(u16)(e2 - 22) < (s16)r2) return 0;
    }
    return 1;
}

/* The x check's own edge short-circuits: at the far edge in a late state, or
 * the near edge in an early one, the box is taken as fitting. */
u8 fits_x(u32 mode)
{
    const u16 pos = RECW(0x00020028UL);
    const u8 state = REG8(0x000203D7UL);

    if ((s16)pos > 0 && state >= 6 && state <= 8) return 1;
    if ((s16)pos < 0 && state >= 2 && state <= 4) return 1;
    return axis_fits_body(mode, 0x00020028UL, 0x000203E8UL);
}

/* The y check's short-circuit states are its own -- a different band above
 * and the set {1,2,8} below. */
u8 fits_y(u32 mode)
{
    const u16 pos = RECW(0x0002002AUL);
    const u8 state = REG8(0x000203D7UL);

    if ((s16)pos > 0 && state >= 4 && state <= 6) return 1;
    if ((s16)pos < 0 && (state == 1 || state == 2 || state == 8)) return 1;
    return axis_fits_body(mode, 0x0002002AUL, 0x000203EAUL);
}

/* H'2082DE -- is there still travel room this way?
 *
 * The design positioner asks this before every nudge: is the motor still
 * short of the region bound it is heading for? `mode` picks the axis (1 the
 * x register H'FFFD54, 2 the y register H'FFFD56), `which` the direction (1
 * the upper bound, else the lower). The bounds are the region's, the same
 * four hoop_place's clamps use. It answers 1 while there is room and 0 at
 * the limit, and 0 for any other mode.
 *
 * The module hands `mode` in ER6 and `which` stacked; the rebuild takes them
 * as two arguments. */
u8 travel_room(u32 mode, u32 which)
{
    const u16 up_x = (u16)(REG16(0x000203E8UL) + REG16(0x000203E0UL));
    const u16 up_y = (u16)(REG16(0x000203E2UL) + REG16(0x000203EAUL));
    const u16 lo_x = (u16)(REG16(0x000203E0UL) - REG16(0x000203E8UL));
    const u16 lo_y = (u16)(REG16(0x000203E2UL) - REG16(0x000203EAUL));

    if ((u8)mode == 1) {
        if ((u8)which == 1)
            return (u8)((s16)REG16(0x00FFFD54UL) < (s16)up_x);
        return (u8)((s16)REG16(0x00FFFD54UL) > (s16)lo_x);
    }
    if ((u8)mode == 2) {
        if ((u8)which == 1)
            return (u8)((s16)REG16(0x00FFFD56UL) < (s16)up_y);
        return (u8)((s16)REG16(0x00FFFD56UL) > (s16)lo_y);
    }
    return 0;
}

/* H'208388 -- does the design's rotated box fit the region?
 *
 * The gate H'20398C passes before it starts a sew. It rebuilds the design's
 * box the way the routine proper does -- scale the record's fields, turn the
 * rotation field into radians, put the four corners at +-(the corner angle)
 * and +-(the half-diagonal) about the centre -- and then asks whether all
 * four corners land inside the region [0, H'0203E8] x [0, H'0203EA]. It
 * answers 1 when they do and 0 the moment one does not.
 *
 * The record and the two coordinate tables are addressed exactly as the
 * original does: the item at H'020422 picks a sixteen-byte record at
 * H'02001C and, through the H'0201DC index, a pair of design dimensions in
 * the H'028ECE / H'028F06 tables. The rotation reduction runs through the
 * double helpers, as everywhere. `neg_if` reproduces the original's
 * `negate unless the top word is zero`, which leaves a true zero alone.
 */


/* The four corners of the design's box, turned by `rot` about (xc,yc) at
 * `radius` and `ang`. c[] takes them as ax,ay,bx,by,cx,cy,dx,dy. The mirror
 * flag flips which corners carry the negated half-diagonal on x -- the same
 * transform extent_fits and hoop_place both need, so it is written once. */
static void rotate_box(u32 ang, u32 rot, u32 radius, u32 xc, u32 yc,
                       int mirror, u32 c[8])
{
    if (!mirror) {
        c[0] = fp_add_sub(fp_multiply(fp_cos(fp_subtract(ang, rot)), radius), xc);
        c[1] = fp_add_sub(fp_multiply(fp_sin(fp_subtract(ang, rot)), radius), yc);
        c[2] = fp_add_sub(fp_multiply(fp_cos(fp_subtract(neg_if(ang), rot)), radius), xc);
        c[3] = fp_add_sub(fp_multiply(fp_sin(fp_subtract(neg_if(ang), rot)), radius), yc);
        c[4] = fp_add_sub(fp_multiply(fp_cos(fp_subtract(ang, rot)), neg_if(radius)), xc);
        c[5] = fp_add_sub(fp_multiply(fp_sin(fp_subtract(ang, rot)), neg_if(radius)), yc);
        c[6] = fp_add_sub(fp_multiply(fp_cos(fp_subtract(neg_if(ang), rot)), neg_if(radius)), xc);
        c[7] = fp_add_sub(fp_multiply(fp_sin(fp_subtract(neg_if(ang), rot)), neg_if(radius)), yc);
    } else {
        c[0] = fp_add_sub(fp_multiply(neg_if(radius), fp_cos(fp_subtract(ang, rot))), xc);
        c[1] = fp_add_sub(fp_multiply(fp_sin(fp_subtract(ang, rot)), radius), yc);
        c[2] = fp_add_sub(fp_multiply(neg_if(radius), fp_cos(fp_subtract(neg_if(ang), rot))), xc);
        c[3] = fp_add_sub(fp_multiply(fp_sin(fp_subtract(neg_if(ang), rot)), radius), yc);
        c[4] = fp_add_sub(fp_multiply(fp_cos(fp_subtract(ang, rot)), radius), xc);
        c[5] = fp_add_sub(fp_multiply(neg_if(radius), fp_sin(fp_subtract(ang, rot))), yc);
        c[6] = fp_add_sub(fp_multiply(fp_cos(fp_subtract(neg_if(ang), rot)), radius), xc);
        c[7] = fp_add_sub(fp_multiply(neg_if(radius), fp_sin(fp_subtract(neg_if(ang), rot))), yc);
    }
}

/* degrees of the rotation field, then radians through the double helpers */
static u32 field_radians(void)
{
    u32 dt[2];
    static const u32 D_PI_180[2] = { 0x3F91DF45UL, 0xA50DE270UL };  /* pi/180 */
    u32 deg = fp_add_sub(fp_multiply(fp_from_uint(REC(6)), 0x40A00000UL),
                         0xC3340000UL);                             /* *5 - 180 */
    d_from_float(dt, deg);
    d_mul(dt, D_PI_180);
    return d_to_float(dt);
}

u8 extent_fits(void)
{
    /* the record's two scale factors, as fraction of fifty */
    const u32 xscale = fp_divide(fp_multiply(fp_from_uint(REC(0)),
                                             0x40000000UL), 0x42C80000UL);
    const u32 yscale = fp_divide(fp_multiply(fp_from_uint(REC(1)),
                                             0x40000000UL), 0x42C80000UL);
    /* the design's two dimensions from the H'028ECE / H'028F06 tables */
    const u32 tbl   = (u32)(s32)(s16)(u16)((u16)REG8(0x000201DCUL + ib16()) << 1);
    const u32 width  = fp_multiply(fp_from_uint(REG16(0x00028ECEUL + tbl)), xscale);
    const u32 height = fp_multiply(fp_from_uint(REG16(0x00028F06UL + tbl)), yscale);

    const u32 rot = field_radians();

    /* the region limits, and the centre the box turns about */
    const u32 xlimit = fp_from_uint(REG16(0x000203E8UL));
    const u32 ylimit = fp_from_uint(REG16(0x000203EAUL));
    const u32 v028 = fp_multiply(fp_from_int((u32)(s32)(s16)RECW(0x00020028UL)),
                                 0x40A00000UL);                     /* * 5 */
    const u32 v02A = fp_multiply(fp_from_int((u32)(s32)(s16)RECW(0x0002002AUL)),
                                 0x40A00000UL);
    const u32 xc = fp_add_sub(fp_divide(xlimit, 0x40000000UL), v028);
    const u32 yc = fp_add_sub(fp_divide(ylimit, 0x40000000UL), v02A);

    /* the corner angle (atan of the aspect) and the half-diagonal */
    u32 ang = 0;
    u32 radius;
    if (width != 0)
        ang = fp_atan_signed(fp_divide(height, width));
    radius = fp_divide(fp_sqrt(fp_add_sub(fp_multiply(height, height),
                                          fp_multiply(width, width))),
                       0x40000000UL);

    /* the four corners: A/B/C/D, each an (x,y) about (xc,yc). The mirror
     * flag (record byte 5) flips which corners take the negated half-
     * diagonal on x. */
    u32 c[8];

    rotate_box(ang, rot, radius, xc, yc, REC(5) != 0, c);

    /* every corner inside [0, xlimit] x [0, ylimit], or the design does not
     * fit and the answer is zero. c[] is ax,ay,bx,by,cx,cy,dx,dy. */
    {
        int i;
        for (i = 0; i < 8; i += 2) {
            if (fp_cmp(c[i], xlimit) > 0) return 0;
            if (fp_cmp(c[i + 1], ylimit) > 0) return 0;
            if ((s32)c[i] < 0) return 0;
            if ((s32)c[i + 1] < 0) return 0;
        }
    }
    return 1;
}

/* H'20398C -- lay the design out on the hoop and start the sew.
 *
 * The module's largest routine, and one of main_dispatch's arms. Driven by
 * two counters: H'FFFEEA sequences the whole operation (0 positions the
 * design, 1 starts the motion, 2+ steps it), and H'0203D7 selects which of
 * ten positioning cases -- or, in the stepping phase, which of eight nudges
 * -- to apply. It gates on extent_fits, rebuilds the design's box the way
 * that routine does, works out where the box sits in the region, writes the
 * result to the motor-position registers H'FFFD50..H'FFFD56 and the
 * H'020028 / H'02002A position tables, and hands off to motion_reset /
 * motion_start / link_session_reset.
 *
 * The 0x74-byte frame is a byte buffer, because pair_min_mag is handed
 * pointers into it. Offsets are the SP annotator's, not the raw
 * displacements. The two computed jumps become switches; every branch keeps
 * the original's comparison sense.
 */

#define L(o)   (*(u32 *)(fr + (o)))
#define AP(o)  ((u32)(fr + (o)))
#define PX     RECW(0x00020028UL)          /* x position, H'020028[item] */
#define PY     RECW(0x0002002AUL)          /* y position, H'02002A[item] */
#define D4E    REG16(0x00FFFD4EUL)
#define D50    REG16(0x00FFFD50UL)
#define D52    REG16(0x00FFFD52UL)
#define D54    REG16(0x00FFFD54UL)
#define D56    REG16(0x00FFFD56UL)

static u16 f2i(u32 x) { return (u16)fp_to_int(x); }

void hoop_place(void)
{
    u8  fr[0x74];
    u16 r0 = 0, r2 = 0, e0 = 0, e1 = 0;
    u16 e2, e3, r1, r3;

    /* ---- the entry gate (2039AE) ------------------------------------- */
    if (REG8(0x00FFFEF8UL) == 0) {
        if (extent_fits() == 0) {
            REG8(0x00FFFEEAUL) = 0;
            REG8(0x000203D7UL) = 0;
            REG16(0x00FFFED4UL) |= 0x0100;   /* BSET #0,R6H */
            return;
        }
    }
    if (REG8(0x00FFFED6UL) == 0) {
        REG8(0x00FFFEEAUL) = 0;
        REG8(0x000203D7UL) = 0;
        return;
    }
    {
        u8 phase = REG8(0x00FFFEEAUL);
        if (phase == 1) goto L_204D84;
        if (phase != 0) goto L_204DB2;
    }

    /* ---- the geometry (203A0A): rebuild the rotated box -------------- */
    {
        const u32 xscale = fp_divide(fp_multiply(fp_from_uint(REC(0)),
                                                 0x40000000UL), 0x42C80000UL);
        const u32 yscale = fp_divide(fp_multiply(fp_from_uint(REC(1)),
                                                 0x40000000UL), 0x42C80000UL);
        const u32 tbl = (u32)(s32)(s16)(u16)((u16)REG8(0x000201DCUL + ib16()) << 1);
        u32 ang = 0, rot, radius, xc, yc;

        L(0x48) = fp_multiply(fp_from_uint(REG16(0x00028ECEUL + tbl)), xscale);
        L(0x4C) = fp_multiply(fp_from_uint(REG16(0x00028F06UL + tbl)), yscale);
        L(0x14) = rot = field_radians();
        L(0x54) = fp_from_uint(REG16(0x000203E8UL));
        L(0x50) = fp_from_uint(REG16(0x000203EAUL));
        xc = fp_add_sub(fp_divide(L(0x54), 0x40000000UL), 0);
        yc = fp_add_sub(fp_divide(L(0x50), 0x40000000UL), 0);
        L(0x24) = xc;
        L(0x20) = yc;
        if (L(0x48) != 0)
            ang = fp_atan_signed(fp_divide(L(0x4C), L(0x48)));
        L(0x1C) = ang;
        radius = fp_divide(fp_sqrt(fp_add_sub(fp_multiply(L(0x4C), L(0x4C)),
                                              fp_multiply(L(0x48), L(0x48)))),
                           0x40000000UL);
        L(0x18) = radius;

        {
            u32 c[8];
            rotate_box(ang, rot, radius, xc, yc, REC(5) != 0, c);
            L(0x44) = c[0]; L(0x34) = c[1];    /* corner A (x,y) */
            L(0x40) = c[2]; L(0x30) = c[3];    /* corner B */
            L(0x3C) = c[4]; L(0x2C) = c[5];    /* corner C */
            L(0x38) = c[6]; L(0x28) = c[7];    /* corner D */
        }
    }

    /* the region bounds the positioning clamps against (203FF0) */
    e1 = (u16)(REG16(0x000203E8UL) + REG16(0x000203E0UL));
    r0 = (u16)(REG16(0x000203E2UL) + REG16(0x000203EAUL));
    e0 = (u16)(REG16(0x000203E0UL) - REG16(0x000203E8UL));
    r2 = (u16)(REG16(0x000203E2UL) - REG16(0x000203EAUL));
    L(0x00) = 0x40A00000UL;                 /* 5.0 */

    /* ---- the ten positioning cases (204096) -------------------------- */
    switch (REG8(0x000203D7UL)) {
    case 1:
        L(0x08) = fp_subtract(L(0x50), outer_max(L(0x34), L(0x30), L(0x2C), L(0x28)));
        L(0x08) = fp_subtract(L(0x08),
                              fp_multiply(fp_from_int((u32)(s32)(s16)PY), L(0x00)));
        if ((s32)(L(0x08) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        e3 = f2i(L(0x08));
        e2 = f2i(fp_divide(L(0x08), L(0x00)));
        D52 = (u16)(D52 + (u16)(e3 << 1));
        if ((s16)D52 > (s16)r0) D52 = r0;
        PY = (u16)(PY + e2);
        break;
    case 2:
        L(0x08) = fp_subtract(L(0x50), outer_max(L(0x34), L(0x30), L(0x2C), L(0x28)));
        L(0x08) = fp_subtract(L(0x08),
                              fp_multiply(fp_from_int((u32)(s32)(s16)PY), L(0x00)));
        if ((s32)(L(0x08) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        L(0x0C) = outer_min(L(0x44), L(0x40), L(0x3C), L(0x38));
        L(0x0C) = fp_subtract(fp_multiply(fp_from_int((u32)(s32)(s16)PX), L(0x00)), L(0x0C));
        if ((s32)(L(0x0C) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        pair_min_mag(AP(0x0C), AP(0x08));
        r1 = f2i(L(0x08));
        e2 = f2i(fp_divide(L(0x08), L(0x00)));
        D52 = (u16)(D52 + (u16)(r1 << 1));
        PY = (u16)(PY + e2);
        r3 = f2i(L(0x0C));
        e2 = f2i(fp_divide(neg_if(L(0x0C)), L(0x00)));
        D50 = (u16)(D50 + (u16)(r3 << 1));
        PX = (u16)(PX + e2);
        while ((s16)D52 > (s16)r0) { D52 = (u16)(D52 - 20); D50 = (u16)(D50 + 20); }
        while ((s16)D50 < (s16)e0) { D52 = (u16)(D52 - 20); D50 = (u16)(D50 + 20); }
        break;
    case 3:
        L(0x0C) = outer_min(L(0x44), L(0x40), L(0x3C), L(0x38));
        L(0x0C) = fp_subtract(fp_multiply(fp_from_int((u32)(s32)(s16)PX), L(0x00)), L(0x0C));
        if ((s32)(L(0x0C) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        e3 = f2i(L(0x0C));
        e2 = f2i(fp_divide(neg_if(L(0x0C)), L(0x00)));
        D50 = (u16)(D50 + (u16)(e3 << 1));
        if ((s16)D50 < (s16)e0) D50 = e0;
        PX = (u16)(PX + e2);
        break;
    case 4:
        L(0x04) = outer_min(L(0x34), L(0x30), L(0x2C), L(0x28));
        L(0x04) = fp_subtract(neg_if(fp_multiply(fp_from_int((u32)(s32)(s16)PY), L(0x00))), L(0x04));
        if ((s32)(L(0x04) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        L(0x0C) = outer_min(L(0x44), L(0x40), L(0x3C), L(0x38));
        L(0x0C) = fp_subtract(fp_multiply(fp_from_int((u32)(s32)(s16)PX), L(0x00)), L(0x0C));
        if ((s32)(L(0x0C) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        pair_min_mag(AP(0x0C), AP(0x04));
        r1 = f2i(L(0x04));
        e2 = f2i(fp_divide(L(0x04), L(0x00)));
        D52 = (u16)(D52 + (u16)(r1 << 1));
        PY = (u16)(PY + e2);
        r3 = f2i(L(0x0C));
        e2 = f2i(fp_divide(neg_if(L(0x0C)), L(0x00)));
        D50 = (u16)(D50 + (u16)(r3 << 1));
        PX = (u16)(PX + e2);
        while ((s16)D52 < (s16)r2) { D52 = (u16)(D52 + 20); D50 = (u16)(D50 + 20); }
        while ((s16)D50 < (s16)e0) { D52 = (u16)(D52 + 20); D50 = (u16)(D50 + 20); }
        break;
    case 5:
        L(0x04) = outer_min(L(0x34), L(0x30), L(0x2C), L(0x28));
        L(0x04) = fp_subtract(neg_if(fp_multiply(fp_from_int((u32)(s32)(s16)PY), L(0x00))), L(0x04));
        if ((s32)(L(0x04) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        e3 = f2i(L(0x04));
        e2 = f2i(fp_divide(L(0x04), L(0x00)));
        D52 = (u16)(D52 + (u16)(e3 << 1));
        if ((s16)D52 < (s16)r2) D52 = r2;
        PY = (u16)(PY + e2);
        break;
    case 6:
        L(0x04) = outer_min(L(0x34), L(0x30), L(0x2C), L(0x28));
        L(0x04) = fp_subtract(neg_if(fp_multiply(fp_from_int((u32)(s32)(s16)PY), L(0x00))), L(0x04));
        if ((s32)(L(0x04) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        L(0x10) = fp_subtract(L(0x54), outer_max(L(0x44), L(0x40), L(0x3C), L(0x38)));
        L(0x10) = fp_add_sub(L(0x10), fp_multiply(fp_from_int((u32)(s32)(s16)PX), L(0x00)));
        if ((s32)(L(0x10) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        pair_min_mag(AP(0x10), AP(0x04));
        r1 = f2i(L(0x04));
        e2 = f2i(fp_divide(L(0x04), L(0x00)));
        D52 = (u16)(D52 + (u16)(r1 << 1));
        PY = (u16)(PY + e2);
        r3 = f2i(L(0x10));
        e2 = f2i(fp_divide(neg_if(L(0x10)), L(0x00)));
        D50 = (u16)(D50 + (u16)(r3 << 1));
        PX = (u16)(PX + e2);
        while ((s16)D52 < (s16)r2) { D52 = (u16)(D52 + 20); D50 = (u16)(D50 - 20); }
        while ((s16)D50 > (s16)e1) { D52 = (u16)(D52 + 20); D50 = (u16)(D50 - 20); }
        break;
    case 7:
        L(0x10) = fp_subtract(L(0x54), outer_max(L(0x44), L(0x40), L(0x3C), L(0x38)));
        L(0x10) = fp_add_sub(L(0x10), fp_multiply(fp_from_int((u32)(s32)(s16)PX), L(0x00)));
        if ((s32)(L(0x10) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        e3 = f2i(L(0x10));
        e2 = f2i(fp_divide(neg_if(L(0x10)), L(0x00)));
        D50 = (u16)(D50 + (u16)(e3 << 1));
        if ((s16)D50 > (s16)e1) D50 = e1;
        PX = (u16)(PX + e2);
        break;
    case 8:
        L(0x08) = fp_subtract(L(0x50), outer_max(L(0x34), L(0x30), L(0x2C), L(0x28)));
        L(0x08) = fp_subtract(L(0x08),
                              fp_multiply(fp_from_int((u32)(s32)(s16)PY), L(0x00)));
        if ((s32)(L(0x08) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        L(0x10) = fp_subtract(L(0x54), outer_max(L(0x44), L(0x40), L(0x3C), L(0x38)));
        L(0x10) = fp_add_sub(L(0x10), fp_multiply(fp_from_int((u32)(s32)(s16)PX), L(0x00)));
        if ((s32)(L(0x10) & 0x7FFFFFFFUL) < (s32)0x41200000L) break;
        pair_min_mag(AP(0x10), AP(0x08));
        r1 = f2i(L(0x08));
        e2 = f2i(fp_divide(L(0x08), L(0x00)));
        D52 = (u16)(D52 + (u16)(r1 << 1));
        PY = (u16)(PY + e2);
        r3 = f2i(L(0x10));
        e2 = f2i(fp_divide(neg_if(L(0x10)), L(0x00)));
        D50 = (u16)(D50 + (u16)(r3 << 1));
        PX = (u16)(PX + e2);
        while ((s16)D52 > (s16)r0) { D52 = (u16)(D52 - 20); D50 = (u16)(D50 - 20); }
        while ((s16)D50 > (s16)e1) { D52 = (u16)(D52 - 20); D50 = (u16)(D50 - 20); }
        break;
    case 9:
        PX = 0;
        PY = 0;
        D50 = REG16(0x000203E0UL);
        D52 = REG16(0x000203E2UL);
        break;
    case 10:
        PX = 0;
        D50 = REG16(0x000203E0UL);
        break;
    default:
        break;
    }

    REG8(0x00FFFEEAUL) = (u8)(REG8(0x00FFFEEAUL) + 1);
L_204D84:
    if (REG8(0x00FFFED2UL) <= 1 && REG8(0x00FFFED3UL) <= 1) {
        motion_reset();
        motion_start();
        REG8(0x00FFFEEAUL) = (u8)(REG8(0x00FFFEEAUL) + 1);
    }
    return;

L_204DB2:
    if (REG8(0x00FFFEEAUL) != 2) return;
    if (REG8(0x00FFFED2UL) > 1) return;
    if (REG8(0x00FFFED3UL) > 1) return;
    if (REG8(0x00FFFD4AUL) == 0 && (REG8(0x00028E8EUL) & 0x02) == 0) return;
    if (REG8(0x00020886UL) != 0) return;
    if (REG8(0x0002089EUL) != 0) return;
    if (REG8(0x00FFFD4AUL) == 0) goto L_205338;

    /* the stepping phase's advance: H'FFFD4E, doubled through the double
     * helpers (times twenty over ten) */
    {
        u32 dt[2];
        static const u32 D_TWENTY[2] = { 0x40340000UL, 0 };
        static const u32 D_TEN[2]    = { 0x40240000UL, 0 };
        d_from_float(dt, fp_from_int((u32)(s32)(s16)D4E));
        d_mul(dt, D_TWENTY);
        d_div(dt, D_TEN);
        L(0x00) = d_to_float(dt);
    }

    {
        const u16 t = (u16)(D4E * 20);
        switch (REG8(0x000203D7UL)) {
        case 1:
            D56 = (u16)(D56 - t); D52 = D56;
            PY = (u16)(PY - f2i(L(0x00)));
            break;
        case 2:
            D56 = (u16)(D56 - t); D52 = D56;
            PY = (u16)(PY - f2i(L(0x00)));
            D54 = (u16)(D54 + t); D50 = D54;
            PX = (u16)(PX - f2i(L(0x00)));
            break;
        case 3:
            D54 = (u16)(D54 + t); D50 = D54;
            PX = (u16)(PX - f2i(L(0x00)));
            break;
        case 4:
            D56 = (u16)(D56 + t); D52 = D56;
            PY = (u16)(PY + f2i(L(0x00)));
            D54 = (u16)(D54 + t); D50 = D54;
            PX = (u16)(PX - f2i(L(0x00)));
            break;
        case 5:
            D56 = (u16)(D56 + t); D52 = D56;
            PY = (u16)(PY + f2i(L(0x00)));
            break;
        case 6:
            D56 = (u16)(D56 + t); D52 = D56;
            PY = (u16)(PY + f2i(L(0x00)));
            D54 = (u16)(D54 - t); D50 = D54;
            PX = (u16)(PX + f2i(L(0x00)));
            break;
        case 7:
            D54 = (u16)(D54 - t); D50 = D54;
            PX = (u16)(PX + f2i(L(0x00)));
            break;
        case 8:
            D56 = (u16)(D56 - t); D52 = D56;
            PY = (u16)(PY - f2i(L(0x00)));
            D54 = (u16)(D54 - t); D50 = D54;
            PX = (u16)(PX + f2i(L(0x00)));
            break;
        default:
            break;
        }
    }

L_205338:
    REG8(0x00020889UL) = 0x02;
    link_session_reset();
    REG8(0x000203D7UL) = 0;
    REG8(0x00FFFEEAUL) = 0;
    REG8(0x00FFFD4AUL) = 0;
    REG8(0x00028E8EUL) &= (u8)~0x02;        /* BCLR #1 */
    return;
}

/* H'203380 -- nudge the design towards fitting the hoop (hoop_nudge).
 *
 * The sibling of hoop_place, and another of main_dispatch's arms. Where
 * hoop_place computes the box extent and clamps to it, this steps the design
 * one unit at a time: each of ten cases moves the position (H'020028 /
 * H'02002A) and the motor-display registers (H'FFFD50 / H'FFFD52) in a
 * direction, but only after fits_x / fits_y confirm the move stays inside
 * the region and travel_room confirms the motor has room. A blocked move
 * sets H'FFFED4 bit 8 instead. H'FFFEEA sequences it as in hoop_place, but
 * the stepping phase re-runs the positioning rather than a second machine.
 *
 * The head computes the design's width and height into frame slots nothing
 * ever reads; being pure and dead, that is left out. The nudge unit is one
 * (ten on the display registers). Everything it calls is C.
 */
void hoop_nudge(void)
{
    u16 e4, e1;    /* the x and y position, worked on locally, written at the
                    * tail; the fit checks read the globals until then */

    if (REG8(0x00FFFEF8UL) == 0) {
        if (extent_fits() == 0) {
            REG8(0x00FFFEEAUL) = 0;
            REG8(0x000203D7UL) = 0;
            REG16(0x00FFFED4UL) |= 0x0100;
            return;
        }
    }
    if (REG8(0x00FFFED6UL) == 0) {
        REG8(0x00FFFEEAUL) = 0;
        REG8(0x000203D7UL) = 0;
        return;
    }

reload:
    e4 = RECW(0x00020028UL);
    e1 = RECW(0x0002002AUL);
    {
        const u8 phase = REG8(0x00FFFEEAUL);
        if (phase == 1) goto motion;
        if (phase != 0) goto phase2;
    }

    switch (REG8(0x000203D7UL)) {
    case 1:                                             /* up */
        if (fits_y(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e1 = (u16)(e1 + 1);
        if (travel_room(2, 1))
            REG16(0x00FFFD52UL) = (u16)(REG16(0x00FFFD52UL) + 10);
        break;
    case 2:                                             /* up-left */
        if (fits_y(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        if (fits_x(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e1 = (u16)(e1 + 1); e4 = (u16)(e4 + 1);
        if (travel_room(2, 1) && travel_room(1, 0)) {
            REG16(0x00FFFD52UL) = (u16)(REG16(0x00FFFD52UL) + 10);
            REG16(0x00FFFD50UL) = (u16)(REG16(0x00FFFD50UL) - 10);
        }
        break;
    case 3:                                             /* left */
        if (fits_x(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e4 = (u16)(e4 + 1);
        if (travel_room(1, 0))
            REG16(0x00FFFD50UL) = (u16)(REG16(0x00FFFD50UL) - 10);
        break;
    case 4:                                             /* down-left */
        if (fits_y(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        if (fits_x(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e1 = (u16)(e1 - 1); e4 = (u16)(e4 + 1);
        if (travel_room(2, 0) && travel_room(1, 0)) {
            REG16(0x00FFFD52UL) = (u16)(REG16(0x00FFFD52UL) - 10);
            REG16(0x00FFFD50UL) = (u16)(REG16(0x00FFFD50UL) - 10);
        }
        break;
    case 5:                                             /* down */
        if (fits_y(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e1 = (u16)(e1 - 1);
        if (travel_room(2, 0))
            REG16(0x00FFFD52UL) = (u16)(REG16(0x00FFFD52UL) - 10);
        break;
    case 6:                                             /* down-right */
        if (fits_y(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        if (fits_x(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e4 = (u16)(e4 - 1); e1 = (u16)(e1 - 1);
        if (travel_room(2, 0) && travel_room(1, 1)) {
            REG16(0x00FFFD52UL) = (u16)(REG16(0x00FFFD52UL) - 10);
            REG16(0x00FFFD50UL) = (u16)(REG16(0x00FFFD50UL) + 10);
        }
        break;
    case 7:                                             /* right */
        if (fits_x(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e4 = (u16)(e4 - 1);
        if (travel_room(1, 1))
            REG16(0x00FFFD50UL) = (u16)(REG16(0x00FFFD50UL) + 10);
        break;
    case 8:                                             /* up-right */
        if (fits_y(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        if (fits_x(0) == 0) { REG16(0x00FFFED4UL) |= 0x0100; break; }
        e4 = (u16)(e4 - 1); e1 = (u16)(e1 + 1);
        if (travel_room(2, 1) && travel_room(1, 1)) {
            REG16(0x00FFFD52UL) = (u16)(REG16(0x00FFFD52UL) + 10);
            REG16(0x00FFFD50UL) = (u16)(REG16(0x00FFFD50UL) + 10);
        }
        break;
    case 9:                                             /* centre */
        e4 = 0; e1 = 0;
        REG16(0x00FFFD50UL) = REG16(0x000203E0UL);
        REG16(0x00FFFD52UL) = REG16(0x000203E2UL);
        break;
    case 10:                                            /* centre x only */
        e4 = 0;
        REG16(0x00FFFD50UL) = REG16(0x000203E0UL);
        break;
    default:
        break;
    }

    RECW(0x00020028UL) = e4;
    RECW(0x0002002AUL) = e1;
    REG8(0x00FFFEEAUL) = (u8)(REG8(0x00FFFEEAUL) + 1);

motion:
    if (REG8(0x00FFFED2UL) <= 1 && REG8(0x00FFFED3UL) <= 1) {
        REG8(0x000203D7UL) = 0xFF;
        motion_reset();
        motion_start();
        REG8(0x00FFFEEAUL) = (u8)(REG8(0x00FFFEEAUL) + 1);
    }
    return;

phase2:
    if (REG8(0x00FFFEEAUL) != 2) return;
    if (REG8(0x000203D7UL) != 0xFF) {
        REG8(0x00FFFEEAUL) = 0;
        goto reload;
    }
    if (REG8(0x00FFFED2UL) > 1) return;
    if (REG8(0x00FFFED3UL) > 1) return;
    if (REG8(0x00020886UL) != 0) return;
    if (REG8(0x0002089EUL) != 0) return;
    REG8(0x00020889UL) = 0x02;
    link_session_reset();
    REG8(0x000203D7UL) = 0;
    REG8(0x00FFFEEAUL) = 0;
}
