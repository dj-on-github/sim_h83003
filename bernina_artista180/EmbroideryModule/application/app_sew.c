/* H'20545A -- the sewing arm (sew_command).
 *
 * The last of main_dispatch's arms to come across, and the one that turns
 * the current design record into motion. It is a state machine over a mode
 * byte H'0203D6 and a phase H'FFFEEA, run once per tick:
 *
 *   mode 1  place the design: the four phases each work the record's scale,
 *           position and angle through the float library into a hoop
 *           position at H'FFFD50/52, then start the motion engine. Phase 0
 *           places the raw record; phases 1..3 wait a delay first and also
 *           check the placement fits (H'208B28) before moving.
 *   mode 2  return to the record's position and idle.
 *   mode 3  sew: phase 1 walks the stitch buffer at H'028F48 -- an H'80
 *           byte starts a command whose code the one jump table at
 *           H'2068AC dispatches, anything else is a stitch delta -- until
 *           the end at H'02076C, then phase 2 and 3 confirm and start.
 *
 * Every phase is gated on the motion flags H'FFFED2/FFFED3 both being at
 * most 1, and every mode ends the same way at H'206686.
 *
 * The float work uses a 0x2E-byte frame; its slots are named locals here.
 * Two record fields recur: the design's one-based card slot (H'0201DC in the
 * item table) indexes the scale tables at H'028ECE/H'028F06, and the
 * sixteen-byte record at H'02001C carries x/y scale (+0/+1), the rotation
 * sense (+5), the angle (+6) and the offset (+C/+E).
 *
 * The three callees still native -- H'208B28 the fit check, H'209AB6 and
 * H'206ADE the sew confirm and its follow-up -- take no arguments and are
 * reached at their addresses.
 */
#include "app_native.h"

#define REC(o)   REG8(0x0002001CUL + rec_base() + (o))
#define RECW(o)  REG16(0x0002001CUL + rec_base() + (o))

/* the sixteen-byte record's base: item << 4, as the SHLL x4 / EXTS pair */
static u32 rec_base(void)
{
    return (u32)(s32)(s16)(u16)((u16)REG8(0x00020422UL) << 4);
}

/* the slot's index into the two scale tables: slot << 1, sign-extended */
static u32 slot_idx(void)
{
    return (u32)(s32)(s16)(u16)((u16)REG8(0x000201DCUL + item_base()) << 1);
}

/* the original's float negation: flip the sign bit, unless the high word
 * is zero */
static u32 fneg(u32 x)
{
    return (x & 0xFFFF0000UL) ? (x ^ 0x80000000UL) : x;
}

/* both motion flags at most 1 */
static int motion_idle(void)
{
    return REG8(0x00FFFED2UL) <= 0x01 && REG8(0x00FFFED3UL) <= 0x01;
}

/* the frame */
struct sew_frame {
    u32 a;      /* +00  x scale, float                              */
    u32 b;      /* +04  y scale, float                              */
    u32 at;     /* +08  the scale ratio's angle (atan)              */
    u32 ang;    /* +0C  the record's angle in radians               */
    u32 dy;     /* +10  rotated y                                   */
    u32 dx;     /* +14  rotated x                                   */
    u32 ry;     /* +18  |y move| as float                           */
    u32 rx;     /* +1C  |x move| as float                           */
    u32 s;      /* +20  sin                                         */
    u32 c;      /* +24  cos                                         */
    u32 hyp;    /* +28  sqrt(b*b + b*b) -- the original's, as is    */
};

/* fold the slot's scale table entries into a and b, and take the ratio's
 * angle into `at` when a is nonzero, then the hypotenuse into hyp */
static void scale_by_slot(struct sew_frame *f)
{
    const u32 i = slot_idx();
    u32 t;

    f->a = fp_multiply(f->a, fp_from_uint(REG16(0x00028ECEUL + i)));
    f->b = fp_multiply(f->b, fp_from_uint(REG16(0x00028F06UL + i)));
    if (f->a != 0)
        f->at = fp_atan_signed(fp_divide(f->b, f->a));
    /* the second operand is read after a push, so it is slot 0, a --
     * the decompiler's frame labels do not follow the moved SP */
    t = fp_multiply(f->b, f->b);
    f->hyp = fp_sqrt(fp_add_sub(t, fp_multiply(f->a, f->a)));
}

/* the rotation: cos and sin of (at - ang), or of (-ang - at), each
 * optionally negated -- the four phases differ only in which */
static void rotate(struct sew_frame *f, int neg_in, int neg_out)
{
    const u32 d = neg_in ? fp_subtract(fneg(f->ang), f->at)
                         : fp_subtract(f->at, f->ang);
    f->c = fp_cos(d);
    f->s = fp_sin(d);
    if (neg_out) {
        f->c = fneg(f->c);
        f->s = fneg(f->s);
    }
}

/* the record's offset (+C, +E) times ten, against the hoop origin */
static void hoop_target(const struct sew_frame *f)
{
    u16 v;

    v = (u16)(REG16(0x000203E0UL) - (u16)(RECW(0x0C) * 0x000A));
    REG16(0x00FFFD50UL) = v;
    REG16(0x00FFFD50UL) = (u16)(v - (u16)fp_to_int(f->dx));
    v = (u16)((u16)(RECW(0x0E) * 0x000A) + REG16(0x000203E2UL));
    REG16(0x00FFFD52UL) = v;
    REG16(0x00FFFD52UL) = (u16)(v - (u16)fp_to_int(f->dy));
}

/* phases 1..3 of mode 1: does the placement fit? Compares the x and y
 * moves' ratio against H'0205AA both ways, H'FFFD48 = 1 when both pass. */
static void fit_check(struct sew_frame *f)
{
    f->rx = fp_from_int((u32)(s32)(s16)abs_word(
                (u16)fp_to_int(fp_subtract(f->dx, REG32(0x00020864UL)))));
    f->ry = fp_from_int((u32)(s32)(s16)abs_word(
                (u16)fp_to_int(fp_subtract(f->dy, REG32(0x00020868UL)))));
    REG32(0x00020864UL) = f->dx;
    REG32(0x00020868UL) = f->dy;
    REG8(0x00FFFD48UL) = 0;
    if (nat_r(0x00208B28UL) != 0) {
        if (fp_cmp(f->rx, f->ry) > 0) {
            REG32(0x00FFFD68UL) = 0x3F800000UL;
            REG32(0x00FFFD6CUL) = fp_divide(f->rx, f->ry);
        } else {
            REG32(0x00FFFD6CUL) = 0x3F800000UL;
            REG32(0x00FFFD68UL) = fp_divide(f->ry, f->rx);
        }
        if (fp_le(REG32(0x00FFFD68UL), REG32(0x000205AAUL)) &&
            fp_le(REG32(0x00FFFD6CUL), REG32(0x000205AAUL)))
            REG8(0x00FFFD48UL) = 0x01;
    }
}

/* mode 1, phases 1..3: wait, rescale, rotate, fit, move */
static void place_step(struct sew_frame *f, u16 delay, int neg_in,
                       int neg_out)
{
    delay_service(delay);
    scale_by_slot(f);
    if (REC(0x05) == 0) rotate(f, neg_in, neg_out);
    else                rotate(f, !neg_in, !neg_out);
    f->dx = fp_multiply(f->hyp, f->c);
    f->dy = fp_multiply(f->hyp, f->s);
    fit_check(f);
    hoop_target(f);
    motion_reset();
    motion_start();
    REG8(0x00FFFEEAUL)++;
}

/* mode 3, phase 1: one pass over the stitch buffer. Answers 1 when the end
 * was reached (the mode is closed down), 0 when the pass ended normally. */
static int sew_pass(struct sew_frame *f)
{
    u32 n = 0;
    u32 p;

    for (;;) {
        if (REG8(0x00020862UL) != 0) {
            u8 lo, hi;

            p  = 0x00028F48UL + n;
            lo = REG8(p);
            n++;
            p  = 0x00028F48UL + n;
            hi = REG8(p);
            n++;
            if (lo != 0x80) {
                REG16(0x00FFFD50UL) -= (u16)((s16)(s8)lo << 1);
                REG16(0x00FFFD52UL) += (u16)((s16)(s8)hi << 1);
                REG32(0x00FFFD64UL) += 2;
                REG8(0x00020862UL) = 0;
            } else {
                const u8 code = hi;

                switch (code) {
                case 0x01: case 0x03: case 0x05: case 0x07:
                case 0x09: case 0x0D: case 0x0F:      /* H'2068F8 */
                case 0x02: case 0x04: case 0x06: case 0x0A:
                case 0x0C: case 0x0E:                 /* H'206966 */
                    lo = REG8(0x00028F48UL + n);
                    n++;
                    p  = 0x00028F48UL + n;
                    hi = REG8(p);
                    n++;
                    REG16(0x00FFFD50UL) -= (u16)((s16)(s8)lo << 1);
                    REG16(0x00FFFD52UL) += (u16)((s16)(s8)hi << 1);
                    REG32(0x00FFFD64UL) += 4;
                    REG8(0x00020862UL) =
                        (code == 0x02 || code == 0x04 || code == 0x06 ||
                         code == 0x0A || code == 0x0C || code == 0x0E)
                            ? 0x01 : 0x00;
                    break;
                default:                              /* 80, 81, unknown */
                    REG8(0x00020862UL) = 0;
                    break;
                }
            }
            if (REG32(0x0002076CUL) + 0x00028F48UL < p) {
                REG16(0x00FFFED4UL) |= 0x0020;
                REG32(0x00FFFD64UL) = 0;
                REG16(0x00FFFD50UL) = REG16(0x00FFFD54UL);
                REG16(0x00FFFD52UL) = REG16(0x00FFFD56UL);
                REG8(0x00FFFEEAUL) = 0;
                REG8(0x000203D6UL) = 0;
                return 1;
            }
            continue;
        }
        return 0;
    }
    (void)f;
}

void sew_command(void)
{
    struct sew_frame f;
    u32 tmp[2], k[2];

    /* the record's scale into a and b, and its angle in radians */
    {
        const u32 i = slot_idx();
        u32 t;

        t    = fp_multiply(fp_from_uint(REG16(0x00028ECEUL + i)), 0x40000000UL);
        f.a  = fp_divide(fp_multiply(t, fp_from_uint(REC(0x00))), 0x42C80000UL);
        t    = fp_multiply(fp_from_uint(REG16(0x00028F06UL + i)), 0x40000000UL);
        f.b  = fp_divide(fp_multiply(t, fp_from_uint(REC(0x01))), 0x42C80000UL);
    }

    if (REG8(0x000203D6UL) == 0x01 && (REG8(0x00FFFED9UL) & 0x10) &&
        REG8(0x00FFFDBAUL) == 0) {
        REG8(0x00FFFDBAUL) = 0x01;
        REG8(0x000203D6UL) = 0x00;
        REG8(0x000203D5UL) = 0x02;
        return;
    }
    if (extent_fits() == 0) {
        REG8(0x00FFFEEAUL) = 0;
        REG8(0x000203D6UL) = 0;
        REG16(0x00FFFED4UL) |= 0x0100;
        REG8(0x00FFFED9UL) |= 0x20;
        REG8(0x00FFFEDDUL) |= 0x01;
        return;
    }
    if (REG8(0x00FFFED6UL) == 0) {
        REG8(0x00FFFEEAUL) = 0;
        REG8(0x000203D6UL) = 0;
        return;
    }

    f.a = fp_divide(fp_multiply(fp_from_uint(REC(0x00)), 0x40000000UL),
                    0x42C80000UL);
    f.b = fp_divide(fp_multiply(fp_from_uint(REC(0x01)), 0x40000000UL),
                    0x42C80000UL);
    /* the angle byte, times five less 180, into radians through the double
     * runtime: the constant is pi/180. The result is stored while SP sits
     * sixteen lower for the double temporaries, so it lands in slot 0x0C --
     * ang -- not the 0x1C the decompiler's frame label suggests. */
    f.ang = fp_from_uint(REC(0x06));
    d_from_float(tmp, fp_add_sub(fp_multiply(f.ang, 0x40A00000UL),
                                 0xC3340000UL));
    k[0] = 0x3F91DF45UL;
    k[1] = 0xA50DE270UL;
    f.ang = d_to_float(d_mul(tmp, k));

    if (REG8(0x000203D6UL) == 0x01) {
        const u8 ph = REG8(0x00FFFEEAUL);

        if (ph == 0x00) {
            REG32(0x00FFFD64UL) = 0;
            if (motion_idle()) {
                scale_by_slot(&f);
                if (REC(0x05) == 0) rotate(&f, 0, 0);
                else                rotate(&f, 1, 1);
                f.dx = fp_multiply(f.hyp, f.c);
                f.dy = fp_multiply(f.hyp, f.s);
                REG32(0x00020864UL) = f.dx;
                REG32(0x00020868UL) = f.dy;
                hoop_target(&f);
                motion_reset();
                motion_start();
                REG8(0x00FFFEEAUL)++;
            }
        } else if (ph == 0x01) {
            if (motion_idle()) place_step(&f, 0x03E8, 1, 1);
        } else if (ph == 0x02) {
            if (motion_idle()) place_step(&f, 0x01F4, 0, 1);
        } else if (ph == 0x03) {
            if (motion_idle()) place_step(&f, 0x01F4, 1, 0);
        }
        return;
    }

    if (REG8(0x000203D6UL) == 0x02) {
        const u8 ph = REG8(0x00FFFEEAUL);

        if (ph == 0x00) {
            REG32(0x00FFFD64UL) = 0;
            if (motion_idle()) {
                REG16(0x00FFFD50UL) = (u16)(REG16(0x000203E0UL)
                                            - (u16)(RECW(0x0C) * 0x000A));
                REG16(0x00FFFD52UL) = (u16)((u16)(RECW(0x0E) * 0x000A)
                                            + REG16(0x000203E2UL));
                motion_reset();
                motion_start();
                REG8(0x00FFFEEAUL)++;
            }
        } else if (ph != 0x01) {
            return;
        }
        if (motion_idle()) {
            REG8(0x000203D6UL) = 0;
            REG8(0x00FFFEEAUL) = 0;
        }
        return;
    }

    if (REG8(0x000203D6UL) == 0x03) {
        const u8 ph = REG8(0x00FFFEEAUL);

        if (ph == 0x00) {
            REG32(0x00FFFD64UL) = 0;
            REG8(0x00020862UL) = 0x01;
            REG8(0x00FFFEEAUL)++;
        }
        if (ph == 0x00 || ph == 0x01) {
            REG16(0x00FFFD50UL) = (u16)(REG16(0x000203E0UL)
                                        - (u16)(RECW(0x0C) * 0x000A));
            REG16(0x00FFFD52UL) = (u16)((u16)(RECW(0x0E) * 0x000A)
                                        + REG16(0x000203E2UL));
            if (sew_pass(&f))
                return;
            REG8(0x00FFFEEAUL)++;
        }
        if (ph <= 0x02) {
            if (nat_r(0x00209AB6UL) != 0)
                nat0(0x00206ADEUL);
            REG8(0x00FFFEEAUL)++;
        }
        if (ph <= 0x03) {
            if (motion_idle()) {
                motion_reset();
                motion_start();
                REG8(0x00FFFEEAUL)++;
            }
            return;
        }
        if (ph == 0x04 && motion_idle()) {      /* H'206A92 */
            REG8(0x00FFFEEAUL) = 0;
            REG8(0x000203D6UL) = 0;
        }
    }
}
