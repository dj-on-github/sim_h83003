/* H'21999A and H'21A948, the design preview rasterisers, rebuilt in C.
 *
 * These are what design_transform (app_transform.c) hands its scaled sizes
 * to. Both walk the design data at H'028F48 exactly as stitch_step does --
 * signed byte pairs, H'80 introducing a command -- but instead of driving
 * the frame they draw the stitches as lines into a one-bit-per-pixel bitmap
 * at H'04D2D0, which is what the machine puts on the screen.
 *
 *   H'21999A  preview_draw      scale, rotate and mirror; requests 1 and 2
 *   H'21A948  preview_draw_fit  scale only; request 3, the fit-to-screen
 *
 * They are near-identical below the transform, so the line rasteriser and
 * the plot are written once here and used by both. The original repeats
 * them, register for register.
 *
 * THE BITMAP
 * H'04D2D0 is 72,000 bytes (`H'11940`), cleared in full by H'21A918 before
 * anything is drawn. H'21A8E2 then clears 6,000 more at H'05D2AC, which is
 * H'FFDC further in -- and H'FFDC is where preview_draw's own plotting goes,
 * so for that routine the second clear is the one that matters and the first
 * is a great deal of work for nothing. preview_draw_fit plots from H'04D2D0
 * itself and pages by whole bitmaps, so for that one it is the reverse.
 * Both are reproduced; both are called by both, as the original has it.
 *
 * A pixel is `byte = y * stride + x / 8`, `bit = H'80 >> (x % 8)`, and the
 * bit is OR-ed in -- nothing is ever cleared, so the preview accumulates.
 *
 * THE ROTATION IS A TAYLOR SERIES
 * H'219C88-H'219E76 is cos and sin computed from scratch in single
 * precision, five terms each:
 *
 *     cos x = 1 - x^2/2 + x^4/24 - x^6/720 + x^8/40320
 *     sin x = x - x^3/6 + x^5/120 - x^7/5040 + x^9/362880
 *
 * with the divisors appearing as the float constants H'40000000, H'41C00000,
 * H'44340000, H'471D8000, H'40C00000, H'42F00000, H'459D8000 and H'48B13000.
 * The terms are added in the order the original adds them, because floating
 * point addition is not associative and the answer is compared byte for byte.
 *
 * Both are then multiplied by ten twice and truncated, so the rotation is
 * carried through the stitch loop as a pair of integers scaled by 100 and
 * every rotated coordinate is divided by 100 again.
 *
 * THE ANGLE comes from the rotation byte: `(rot - 36) x 5` degrees, so H'24
 * is upright and one step is five degrees. Degrees become radians through
 * the DOUBLE constant H'3F91DF45 A50DE270, which is not pi/180 but
 * 3.14159/180 -- pi truncated to six digits. That multiply is the second
 * place in the firmware that needs app_double.c, and the only reason the
 * conversion is done in 64 bits is that the single-precision product would
 * round differently.
 *
 * THE HALF-STEP TOGGLE
 * H'FFFDF6 is the step the line loops walk by, in hundredths, and for a
 * preview between 26 and 129 pixels wide it alternates 50, 100, 50, 100 from
 * stitch to stitch -- H'21A128. The test that drives it is H'2010AC, the
 * double comparison, against a stack-built H'3FE00000 00000000: the float at
 * H'FFFDF8 is widened and compared with 0.5. It answers only in the CCR, so
 * what is rebuilt here is the equality the call site tests with `BNE`, not
 * the routine. Wider than 129 and the step stays 50; 25 or narrower and only
 * every second stitch is drawn at all (H'21A104).
 *
 * WHAT IS NOT REBUILT
 * Nothing below these two, now. H'20022A -- the boot ROM's serial service,
 * polled once per stitch -- always was reached natively and still is.
 */

#include "app_native.h"

#define BITMAP      0x0004D2D0UL   /* 72,000 bytes */
#define BITMAP_LEN  0x00011940UL
#define TAIL_OFF    0x0000FFDCUL   /* where preview_draw plots */
#define TAIL_LEN    0x00001770UL
#define DESIGN      0x00028F48UL
#define DESIGN_END  0x00023A50UL   /* the cursor's limit, not an address */

/* The working state, all in the H'FFFDxx/H'FFFExx block the original uses.
 * Named rather than commented one at a time, because every one of them is
 * written by these two routines and compared. */
#define SCRATCH_F   0xFFFDE6UL     /* the float about to be truncated */
#define CENTRE_X    0xFFFDE4UL     /* signed byte offsets applied to the */
#define CENTRE_Y    0xFFFDE5UL     /* design's own centre */
#define SCALE_X100  0xFFFDEAUL
#define SCALE_Y100  0xFFFDECUL
#define SCALE_XF    0xFFFDEEUL
#define SCALE_YF    0xFFFDF2UL
#define STEP        0xFFFDF6UL     /* 50 or 100 */
#define STEP_F      0xFFFDF8UL     /* the same, as 0.5f or 1.0f */
#define ANGLE       0xFFFDFCUL     /* radians, or zero for upright */
#define CUR_X       0xFFFE00UL     /* the line loops' running point */
#define CUR_Y       0xFFFE02UL
#define PREV_X      0xFFFE04UL     /* the previous stitch's end */
#define PREV_Y      0xFFFE0CUL
#define PEN_X       0xFFFE06UL     /* where the pen is now */
#define PEN_Y       0xFFFE0EUL
#define QUOT_X      0xFFFE08UL
#define QUOT_Y      0xFFFE0AUL
#define MAJOR_X     0xFFFE12UL     /* the count each line half walks down */
#define MAJOR_Y     0xFFFE18UL
#define DX_BACK     0xFFFE14UL
#define DX_FWD      0xFFFE16UL
#define DY_BACK     0xFFFE1AUL
#define DY_FWD      0xFFFE1CUL
#define ACC_A       0xFFFE1EUL     /* longwords the rotation works in */
#define ACC_A_LO    0xFFFE20UL
#define ACC_B       0xFFFE22UL
#define DELTA_X     0xFFFE26UL     /* the scaled stitch, before rotation */
#define DELTA_Y     0xFFFE28UL
#define ROT_X       0xFFFE2AUL     /* and after it */
#define ROT_Y       0xFFFE2CUL
#define COS100      0xFFFE2EUL
#define SIN100      0xFFFE32UL
#define COS_F       0xFFFE36UL
#define SIN_F       0xFFFE3AUL
#define ORIGIN_X    0xFFFE3EUL
#define ORIGIN_Y    0xFFFE40UL
#define CURSOR      0xFFFE42UL     /* byte offset into the design */
#define PAGE        0xFFFE46UL     /* bitmap offset for the current colour */
#define COLOUR      0xFFFE4AUL
#define LAST_MASK   0xFFFE4BUL
#define BIT_IN_BYTE 0xFFFE4CUL
#define BYTE_IN_ROW 0xFFFE4EUL
#define PLOT_Y      0xFFFE50UL
#define LAST_ADDR   0xFFFE52UL
#define BITMAP_SIZE 0xFFFE56UL     /* stride x height */
#define STRIDE      0xFFFE58UL
#define BYTE_A      0xFFFE5AUL     /* the stitch pair being read */
#define BYTE_B      0xFFFE5BUL
#define SKIP        0xFFFE5CUL     /* the every-other-stitch counter */
#define PAD_X       0xFFFE5DUL
#define PAD_Y       0xFFFE5EUL

#define F_HALF      0x3F000000UL
#define F_ONE       0x3F800000UL
#define F_TWO       0x40000000UL
#define F_SIX       0x40C00000UL
#define F_TEN       0x41200000UL
#define F_24        0x41C00000UL
#define F_120       0x42F00000UL
#define F_720       0x44340000UL
#define F_5040      0x459D8000UL
#define F_40320     0x471D8000UL
#define F_362880    0x48B13000UL
#define F_FIVE      0x40A00000UL
#define F_MINUS180  0xC3340000UL

/* ---- H'21A918 and H'21A8E2, the two clears --------------------------- */

void bitmap_clear(void)
{
    u32 i;

    for (i = 0; i < BITMAP_LEN; i++)
        REG8(BITMAP + i) = 0;
}

void bitmap_clear_tail(void)
{
    u32 i;

    for (i = 0; i < TAIL_LEN; i++)
        REG8(BITMAP + TAIL_OFF + i) = 0;
}

/* ---- the plot, H'21A2A2 and H'21AC9E --------------------------------- */

/* Both routines divide the running point by 100 to get pixels, add the
 * origin, and split the x into a byte and a bit. `paged` picks between the
 * two address formulas, which is the only difference between them: the
 * rotating one always plots into the H'FFDC window and truncates the row
 * offset to sixteen bits, the fitting one adds the page base and the byte
 * index as full longwords. */
static void plot(int paged)
{
    const s16 xq = (s16)((s32)(s16)REG16(CUR_X) / 100);
    const s16 yq = (s16)((s32)(s16)REG16(CUR_Y) / 100);
    const u16 xa = (u16)(REG16(ORIGIN_X) + (u16)xq);
    const u16 ya = (u16)(REG16(ORIGIN_Y) + (u16)yq);
    u8  mask = 0x80;
    u8  n;
    u32 addr;

    REG16(QUOT_X) = (u16)xq;
    REG16(QUOT_Y) = (u16)yq;
    REG16(BYTE_IN_ROW) = (u16)((s16)xa / 8);
    REG16(BIT_IN_BYTE) = (u16)((s16)xa % 8);
    REG16(PLOT_Y)      = ya;

    /* H'21A312. A byte counter, so a negative remainder walks it all the way
     * round to zero and leaves the mask empty rather than shifting up. */
    for (n = (u8)REG16(BIT_IN_BYTE); n != 0; n--)
        mask = (u8)(mask >> 1);

    if (paged)
        addr = (u32)(u16)(ya * REG16(STRIDE)) + REG32(PAGE)
             + (u32)(s32)(s16)REG16(BYTE_IN_ROW) + BITMAP;
    else
        addr = (u32)(u16)((u16)(ya * REG16(STRIDE)) + REG16(BYTE_IN_ROW))
             + TAIL_OFF + BITMAP;

    REG32(LAST_ADDR) = addr;
    REG8(addr)       = (u8)(REG8(addr) | mask);
    REG8(LAST_MASK)  = mask;
}

/* ---- the line, H'21A19E-H'21A500 and H'21ABAE-H'21AF08 ---------------- */

/* The deltas both ways round, and which of them the first half walks. */
static void line_setup(void)
{
    REG16(DX_FWD)  = (u16)(REG16(PEN_X) - REG16(PREV_X));
    REG16(DX_BACK) = (u16)(REG16(PREV_X) - REG16(PEN_X));
    REG16(DY_FWD)  = (u16)(REG16(PEN_Y) - REG16(PREV_Y));
    REG16(DY_BACK) = (u16)(REG16(PREV_Y) - REG16(PEN_Y));
    REG16(MAJOR_X) = ((s16)REG16(PEN_X) > (s16)REG16(PREV_X))
                         ? REG16(DX_FWD) : REG16(DX_BACK);
}

/* Two halves, one stepping x and interpolating y, one the other way about.
 * Neither is Bresenham: each step multiplies the distance travelled by the
 * other axis's delta and divides, so a whole signed multiply and divide per
 * pixel. The step is H'FFFDF6 hundredths, which is why the coordinates are
 * carried at a hundred times pixel scale throughout. */
static void draw_line(int paged)
{
    REG16(CUR_X) = REG16(PEN_X);                    /* H'21A208 */
    while ((s16)REG16(MAJOR_X) > 0) {
        if (REG16(DX_FWD) != 0) {
            const s16 d = (s16)(REG16(CUR_X) - REG16(PREV_X));
            const s16 dx = (s16)REG16(DX_FWD);

            REG32(ACC_B) = (u32)((s32)d * (s32)(s16)REG16(DY_FWD));
            REG16(CUR_Y) = (u16)d;
            REG16(CUR_Y) = (u16)(int_sdiv(REG32(ACC_B), (u32)(s32)dx)
                                 + REG16(PREV_Y));
            if (dx <= 0) REG16(CUR_X) = (u16)(REG16(CUR_X) + REG16(STEP));
            else         REG16(CUR_X) = (u16)(REG16(CUR_X) - REG16(STEP));
        }
        plot(paged);
        REG16(MAJOR_X) = (u16)(REG16(MAJOR_X) - REG16(STEP));
    }

    REG16(MAJOR_Y) = ((s16)REG16(PEN_Y) > (s16)REG16(PREV_Y))
                         ? REG16(DY_FWD) : REG16(DY_BACK);
    REG16(CUR_Y) = REG16(PEN_Y);                    /* H'21A39A */
    while ((s16)REG16(MAJOR_Y) > 0) {
        if (REG16(DY_FWD) != 0) {
            const s16 d = (s16)(REG16(CUR_Y) - REG16(PREV_Y));
            const s16 dy = (s16)REG16(DY_FWD);

            REG32(ACC_A) = (u32)((s32)(s16)REG16(DX_FWD) * (s32)d);
            REG16(CUR_X) = (u16)d;
            REG16(CUR_X) = (u16)(int_sdiv(REG32(ACC_A), (u32)(s32)dy)
                                 + REG16(PREV_X));
            if (dy <= 0) REG16(CUR_Y) = (u16)(REG16(CUR_Y) + REG16(STEP));
            else         REG16(CUR_Y) = (u16)(REG16(CUR_Y) - REG16(STEP));
        }
        plot(paged);
        REG16(MAJOR_Y) = (u16)(REG16(MAJOR_Y) - REG16(STEP));
    }
}

/* ---- shared set-up --------------------------------------------------- */

/* float(v) x 10 x 10, truncated -- how both routines turn a scale into the
 * hundredths they carry it in. H'FFFDE6 really is written on the way past. */
static u16 times_100(u32 f)
{
    const u32 v = fp_multiply(fp_multiply(f, F_TEN), F_TEN);

    REG32(SCRATCH_F) = v;
    return (u16)fp_to_int(v);
}

/* The design pair at the cursor, recorded where the original records it. */
static void read_pair(u32 cursor)
{
    REG32(LAST_ADDR) = cursor + DESIGN;
    REG8(BYTE_A)     = REG8(cursor + DESIGN);
    REG32(LAST_ADDR) = cursor + DESIGN + 1;
    REG8(BYTE_B)     = REG8(cursor + DESIGN + 1);
}

/* The escape codes, in the order both jump tables list them. The first group
 * changes colour, the second is a jump stitch; both then consume the pair
 * that follows without drawing it. */
#define CODES_COLOUR  case 0x01: case 0x03: case 0x05: case 0x07: \
                      case 0x09: case 0x0D: case 0x0F
#define CODES_JUMP    case 0x02: case 0x04: case 0x06: \
                      case 0x0A: case 0x0C: case 0x0E

/* ---- H'21999A: scale, rotate and mirror ------------------------------ */

/* The transform applied to one stitch pair. `mirror` flips x; a zero angle
 * skips the rotation entirely and the scaled deltas go through unchanged. */
static void transform(u8 mirror)
{
    if (mirror != 0) {
        if (REG32(ANGLE) != 0) {                    /* H'219FF2 */
            REG16(DELTA_X) = (u16)(-(s16)REG16(DELTA_X));
        } else {                                    /* H'21A0BC */
            REG16(ROT_X) = (u16)(-(s16)REG16(DELTA_X));
            REG16(ROT_Y) = REG16(DELTA_Y);
            return;
        }
    } else if (REG32(ANGLE) == 0) {                 /* H'219FCA */
        REG16(ROT_X) = REG16(DELTA_X);
        REG16(ROT_Y) = REG16(DELTA_Y);
        return;
    }

    /* H'219F0C. The rotation, in hundredths, through the 32-bit multiply and
     * signed divide the module has no instructions for. */
    REG32(ACC_A) = (u32)(fp_int_mul((u32)(s32)(s16)REG16(DELTA_X), REG32(COS100))
                       - fp_int_mul((u32)(s32)(s16)REG16(DELTA_Y), REG32(SIN100)));
    REG32(ACC_A) = int_sdiv(REG32(ACC_A), 100);
    REG32(ACC_B) = (u32)(fp_int_mul((u32)(s32)(s16)REG16(DELTA_Y), REG32(COS100))
                       + fp_int_mul((u32)(s32)(s16)REG16(DELTA_X), REG32(SIN100)));
    {
        const u32 q = int_sdiv(REG32(ACC_B), 100);

        REG16(ROT_X)  = REG16(ACC_A_LO);
        REG32(ACC_B)  = q;
        REG16(ROT_Y)  = (u16)q;
    }
}

/* One scaled stitch pair into DELTA_X/DELTA_Y. */
static void scale_pair(void)
{
    REG16(DELTA_X) = (u16)((s16)(s8)REG8(BYTE_A) * REG16(SCALE_X100));
    REG16(DELTA_Y) = (u16)((s16)(s8)REG8(BYTE_B) * REG16(SCALE_Y100));
}

/* H'219C88. cos and sin of ANGLE, five terms each, in the original's own
 * order of accumulation. */
static void sin_cos(void)
{
    const u32 x  = REG32(ANGLE);
    const u32 x2 = fp_multiply(x, x);
    const u32 x3 = fp_multiply(x2, x);
    const u32 x4 = fp_multiply(x3, x);
    const u32 x5 = fp_multiply(x4, x);
    const u32 x6 = fp_multiply(x5, x);
    const u32 x7 = fp_multiply(x6, x);
    const u32 x8 = fp_multiply(x7, x);
    const u32 x9 = fp_multiply(x8, x);
    u32 t;

    t = fp_divide(x8, F_40320);
    t = fp_add_sub(t, fp_divide(x4, F_24));
    t = fp_subtract(t, fp_divide(x2, F_TWO));
    t = fp_subtract(t, fp_divide(x6, F_720));
    t = fp_add_sub(t, F_ONE);
    REG32(COS_F) = t;
    REG32(COS100) = (u32)(s32)(s16)times_100(t);

    t = fp_divide(x9, F_362880);
    t = fp_add_sub(t, fp_divide(x5, F_120));
    t = fp_subtract(t, fp_divide(x3, F_SIX));
    t = fp_subtract(t, fp_divide(x7, F_5040));
    t = fp_add_sub(t, x);
    REG32(SIN_F) = t;
    REG32(SIN100) = (u32)(s32)(s16)times_100(t);
}

/* H'21A128. Alternate the line step between a half pixel and a whole one.
 * The original widens the float to a double and calls H'2010AC, whose only
 * answer is the CCR; the widening is exact, so the test is an equality. */
static void toggle_step(void)
{
    u32 d[2], half[2];

    d_from_float(d, REG32(STEP_F));
    half[0] = 0x3FE00000UL;
    half[1] = 0x00000000UL;
    if (d[0] == half[0] && d[1] == half[1]) {
        REG32(STEP_F) = F_ONE;
        REG16(STEP)   = 0x0064;
    } else {
        REG32(STEP_F) = F_HALF;
        REG16(STEP)   = 0x0032;
    }
}

void preview_draw(u16 out_x, u16 out_y, u16 raw_x, u16 raw_y,
                  u16 rot_w, u16 mirror_w, u16 req_w)
{
    const u8 rot = (u8)rot_w, mirror = (u8)mirror_w, req = (u8)req_w;
    u16 w = out_x, h = out_y;
    int drew;

    bitmap_clear();
    bitmap_clear_tail();
    REG8(PAD_Y) = 0x00;

    REG32(SCALE_XF) = fp_divide(fp_from_uint((u16)(w - 2)), fp_from_uint(raw_x));
    REG32(SCALE_YF) = fp_divide(fp_from_uint((u16)(h - 2)), fp_from_uint(raw_y));
    REG16(SCALE_X100) = times_100(REG32(SCALE_XF));
    REG16(SCALE_Y100) = times_100(REG32(SCALE_YF));
    REG32(STEP_F)     = F_HALF;
    REG16(STEP)       = times_100(F_HALF);

    if (req == 0x01) {                              /* H'219ABC */
        if (w > 0x0096) w = 0x0096;
        if (h > 0x0096) h = 0x0096;
    }
    if (req == 0x02) {                              /* H'219AD4, the same */
        if (w > 0x0096) w = 0x0096;
        if (h > 0x0096) h = 0x0096;
    }

    if (rot != 0x24) {                              /* H'219AEC */
        u32 d[2], k[2];

        REG32(ANGLE) = fp_from_uint(rot);
        REG32(ANGLE) = fp_add_sub(fp_multiply(REG32(ANGLE), F_FIVE), F_MINUS180);
        d_from_float(d, REG32(ANGLE));
        k[0] = 0x3F91DF45UL;                        /* 3.14159 / 180 */
        k[1] = 0xA50DE270UL;
        d_mul(d, k);
        REG32(ANGLE) = d_to_float(d);
    } else {
        REG32(ANGLE) = 0;
    }

    if ((w & 0x0007) == 0) {                        /* H'219B58 */
        REG16(BITMAP_SIZE) = (u16)((u16)(w >> 3) * h);
        REG16(STRIDE)      = (u16)(w >> 3);
        REG8(PAD_X)        = 0x00;
    } else {
        REG16(BITMAP_SIZE) = (u16)((u16)((w >> 3) + 1) * h);
        REG16(STRIDE)      = (u16)((w >> 3) + 1);
        REG8(PAD_X)        = 0x03;
    }
    REG32(PAGE) = 0;

    /* The origin: half the design, shifted by the two signed centre bytes,
     * scaled, and offset by whatever padding the stride rounding left. */
    REG16(ORIGIN_X) = (u16)(fp_to_int(fp_multiply(
            fp_from_uint((u16)((u16)(raw_x >> 1) - (u16)(s16)(s8)REG8(CENTRE_X))),
            REG32(SCALE_XF))) + REG8(PAD_X));
    REG16(ORIGIN_Y) = (u16)(fp_to_int(fp_multiply(
            fp_from_uint((u16)((u16)(raw_y >> 1) + (u16)(s16)(s8)REG8(CENTRE_Y))),
            REG32(SCALE_YF))) + REG8(PAD_Y));

    if (req == 0x01) {                              /* H'219C26 */
        REG8(0x000282BCUL) = REG8(0xFFFE59UL);
        REG8(0x000282BDUL) = (u8)h;
    } else if (req == 0x02) {
        REG8(0x000282BEUL) = REG8(0xFFFE59UL);
        REG8(0x000282BFUL) = (u8)h;
    }

    REG16(PREV_X) = 0; REG16(PEN_X) = 0;
    REG16(PREV_Y) = 0; REG16(PEN_Y) = 0;
    REG8(COLOUR)  = 0; REG8(SKIP)   = 0;

    if (REG32(ANGLE) != 0)
        sin_cos();
    REG32(CURSOR) = 0;

    for (;;) {                                      /* H'219E88 */
        u32 cursor = REG32(CURSOR);
        u8  code;

        if (cursor >= DESIGN_END)
            break;
        read_pair(cursor);
        drew = 0;

        if (REG8(BYTE_A) != 0x80) {
            scale_pair();
            transform(mirror);
            REG16(PEN_X) = (u16)(REG16(PEN_X) + REG16(ROT_X));
            REG16(PEN_Y) = (u16)(REG16(PEN_Y) - REG16(ROT_Y));

            /* H'21A0FE. Above 25 pixels wide, draw every second stitch. */
            drew = 1;
            if (w > 0x0019) {
                REG8(SKIP)++;
                if (REG8(SKIP) < 0x02)
                    drew = 0;
                else
                    REG8(SKIP) = 0;
            }
            if (drew) {
                if (w > 0x0019 && w < 0x0082)
                    toggle_step();
                line_setup();
                draw_line(0);
            }
        } else {
            code = REG8(BYTE_B);
            switch (code) {
            CODES_COLOUR:                           /* H'21A5CC */
                row_copy(REG16(BITMAP_SIZE), REG8(COLOUR),
                         (u16)(((u16)mirror << 8) | req));
                bitmap_clear_tail();
                REG8(COLOUR)++;
                REG32(PAGE) = fp_int_mul((u32)REG8(COLOUR),
                                         (u32)REG16(BITMAP_SIZE));
                __attribute__((fallthrough));   /* into H'21A60C */
            CODES_JUMP:
                cursor = REG32(CURSOR) + 2;
                REG32(LAST_ADDR) = cursor + DESIGN;
                REG8(BYTE_A)     = REG8(cursor + DESIGN);
                REG32(CURSOR)    = cursor;
                REG32(LAST_ADDR) = cursor + DESIGN + 1;
                REG8(BYTE_B)     = REG8(cursor + DESIGN + 1);
                scale_pair();
                transform(mirror);
                REG16(PEN_X) = (u16)(REG16(PEN_X) + REG16(ROT_X));
                REG16(PEN_Y) = (u16)(REG16(PEN_Y) - REG16(ROT_Y));
                break;

            case 0x80:                              /* H'21A87E, skip a pair */
                REG32(CURSOR) = REG32(CURSOR) + 2;
                break;

            case 0x81:                              /* H'21A578, end */
                REG8(SKIP) = 0;
                for (;;) {
                    delay_service(0x0064);
                    REG8(SKIP)++;
                    if (REG8(SKIP) == 0x05)
                        break;
                    nat0(0x20022AUL);
                    if (row_copy(REG16(BITMAP_SIZE), REG8(COLOUR),
                                 (u16)(((u16)mirror << 8) | req)) != 0)
                        break;
                }
                REG32(CURSOR) = DESIGN_END;
                break;

            default:                                /* H'21A892 */
                break;
            }
        }

        REG16(PREV_X) = REG16(PEN_X);               /* H'21A894 */
        REG16(PREV_Y) = REG16(PEN_Y);
        nat0(0x20022AUL);
        REG32(CURSOR) = REG32(CURSOR) + 2;
    }
}

/* ---- H'21A948: scale only, and page by colour ------------------------ */

void preview_draw_fit(u16 wpix, u16 hpix, u16 out_x, u16 out_y,
                      u16 raw_x, u16 raw_y, u16 req_w)
{
    const u16 req = req_w;

    bitmap_clear();
    bitmap_clear_tail();

    REG32(SCALE_XF) = fp_divide(fp_from_uint((u16)(out_x - 2)),
                                fp_from_uint(raw_x));
    REG32(SCALE_YF) = fp_divide(fp_from_uint((u16)(out_y - 2)),
                                fp_from_uint(raw_y));
    REG16(SCALE_X100) = times_100(REG32(SCALE_XF));
    REG16(SCALE_Y100) = times_100(REG32(SCALE_YF));
    REG32(STEP_F)     = F_HALF;
    REG16(STEP)       = times_100(F_HALF);

    REG16(BITMAP_SIZE) = (u16)((u16)(wpix >> 3) * hpix);
    REG16(STRIDE)      = (u16)(wpix >> 3);
    REG8(PAD_X) = 0x00;
    REG8(PAD_Y) = 0x00;
    REG32(PAGE) = 0;

    /* Centred rather than offset by the two centre bytes: half the scaled
     * design, plus half of whatever the box has left over. */
    REG16(ORIGIN_X) = (u16)(fp_to_int(fp_divide(
            fp_multiply(fp_from_uint(raw_x), REG32(SCALE_XF)), F_TWO))
            + (u16)((u16)(wpix - out_x) >> 1));
    REG16(ORIGIN_Y) = (u16)(fp_to_int(fp_divide(
            fp_multiply(fp_from_uint(raw_y), REG32(SCALE_YF)), F_TWO))
            + (u16)((u16)(hpix - out_y) >> 1));

    REG16(PREV_X) = 0; REG16(PEN_X) = 0;
    REG16(PREV_Y) = 0; REG16(PEN_Y) = 0;
    REG8(COLOUR)  = 0; REG8(SKIP)   = 0;
    REG32(CURSOR) = 0;

    for (;;) {                                      /* H'21AB2C */
        u32 cursor = REG32(CURSOR);
        u8  code;

        if (cursor >= DESIGN_END)
            break;
        read_pair(cursor);

        if (REG8(BYTE_A) != 0x80) {
            scale_pair();
            REG16(PEN_X) = (u16)(REG16(PEN_X) + REG16(DELTA_X));
            REG16(PEN_Y) = (u16)(REG16(PEN_Y) - REG16(DELTA_Y));
            line_setup();
            draw_line(1);
        } else {
            code = REG8(BYTE_B);
            switch (code) {
            CODES_COLOUR:                           /* H'21AFAC */
                row_copy(REG16(BITMAP_SIZE), REG8(COLOUR), req);
                REG8(COLOUR)++;
                {
                    const u32 end = (u32)(u16)(REG16(BITMAP_SIZE) << 1);
                    u32 i = REG16(BITMAP_SIZE);

                    while (i < end) {               /* clear the next page */
                        REG32(LAST_ADDR) = i + BITMAP;
                        REG8(i + BITMAP) = 0;
                        i++;
                    }
                }
                REG32(PAGE) = REG16(BITMAP_SIZE);
                __attribute__((fallthrough));   /* into H'21B010 */
            CODES_JUMP:
                cursor = REG32(CURSOR) + 2;
                REG32(LAST_ADDR) = cursor + DESIGN;
                REG8(BYTE_A)     = REG8(cursor + DESIGN);
                REG32(CURSOR)    = cursor;
                REG32(LAST_ADDR) = cursor + DESIGN + 1;
                REG8(BYTE_B)     = REG8(cursor + DESIGN + 1);
                scale_pair();
                REG16(PEN_X) = (u16)(REG16(PEN_X) + REG16(DELTA_X));
                REG16(PEN_Y) = (u16)(REG16(PEN_Y) - REG16(DELTA_Y));
                break;

            case 0x80:                              /* H'21B09A */
                REG32(CURSOR) = REG32(CURSOR) + 2;
                break;

            case 0x81:                              /* H'21AF80 */
                row_copy(REG16(BITMAP_SIZE), REG8(COLOUR), req);
                preview_downscale();
                REG32(CURSOR) = DESIGN_END;
                break;

            default:                                /* H'21B0AE */
                break;
            }
        }

        REG16(PREV_X) = REG16(PEN_X);               /* H'21B0B0 */
        REG16(PREV_Y) = REG16(PEN_Y);
        nat0(0x20022AUL);
        REG32(CURSOR) = REG32(CURSOR) + 2;
    }
}


/* ---- H'21B6BA: tell the session the preview is ready ------------------
 *
 * A gate and two nearly identical arms. It does nothing at all while either
 * H'020886 or H'02089E is set -- the first is the flag link_session_reset
 * itself raises, so a second call in the same session is a no-op -- and
 * otherwise stamps a pair of phase bytes, copies the busy word out to
 * H'0282C0 and resets the session. The only difference between requests 1
 * and 2 is the second phase byte, H'05 against H'04.
 *
 * The request arrives in R6L and is pushed straight away, because reading
 * the two gate bytes needs R6L; H'21B6CE reads it back off the stack. A
 * request outside 1 and 2 falls through both arms and still answers 1.
 */
u8 session_notify(u8 req)
{
    if (REG8(0x00020886UL) != 0) return 0;      /* H'21B6BE */
    if (REG8(0x0002089EUL) != 0) return 0;      /* H'21B6C6 */

    if (req == 0x01) {
        REG8(0x00020889UL) = 0x05;
        REG8(0x0002088AUL) = 0x05;
        REG8(0x000282C0UL) = REG8(0xFFFED8UL);
        link_session_reset();                   /* H'2167F2 */
    } else if (req == 0x02) {
        REG8(0x00020889UL) = 0x05;
        REG8(0x0002088AUL) = 0x04;
        REG8(0x000282C0UL) = REG8(0xFFFED8UL);
        link_session_reset();
    }
    return 1;
}

/* ---- H'21B0FA: reduce the eight-times drawing to the screen ----------
 *
 * This is why preview_draw_fit's X axis carries a factor of eight that its Y
 * axis does not. The fitting rasteriser draws 576 pixels wide -- 72 bytes a
 * row, 62 rows -- and this walks that back down to 72 pixels wide by taking
 * each source BYTE as one destination BIT: the bit is set when three or more
 * of the byte's eight pixels are. So the horizontal axis is drawn at eight
 * times the resolution it will be shown at and then averaged down, with a
 * threshold rather than an OR, which is what keeps a nearly-empty run of
 * eight from lighting a pixel. The vertical axis is 62 either way and is not
 * touched.
 *
 * The result is 9 bytes a row and 62 rows -- 558 bytes, H'22E -- at
 * H'02452E, and it takes no arguments at all: every bound is a constant it
 * writes into its own frame first.
 *
 * TWO OF ITS FIVE LOOPS ARE DEGENERATE, in a way that reads like a general
 * routine that was later fixed to one case. H'21B188 sets a counter to zero
 * and leaves at one, so its body runs exactly once with the counter at zero
 * and the `x 72` it computes from it is always zero. H'21B204 sets a counter
 * to one and leaves at one, so its body -- which would have summed the
 * neighbouring counts together -- never runs at all. Both are reproduced by
 * being written out flat, since that is what they do.
 *
 * The eight per-byte counts live in the frame at ER7+2, so nothing about the
 * counting is visible outside; only the 558 bytes written at the end are.
 */
void preview_downscale(void)
{
    u16 y;

    for (y = 0; y < 0x003E; y++) {                  /* H'21B13E, 62 rows */
        const u16 row_src = (u16)(y * 0x0048);      /* 72 bytes a row */
        const u16 row_dst = (u16)(y * 0x0009);      /* 9 bytes a row */
        u16 across = 0;
        u16 e3;

        for (e3 = 0; e3 < 0x0009; e3++) {           /* H'21B164 */
            const u32 dst = 0x0002452EUL + (u32)(u16)(row_dst + e3);
            const u16 base = (u16)(row_src + across);
            u8  count[8];
            u8  out  = 0;
            u8  mask = 0x80;
            u16 e2;

            for (e2 = 0; e2 < 8; e2++) {            /* H'21B1A0, eight bytes */
                const u8 src = REG8(BITMAP + (u32)(u16)(base + e2));
                u8  bit = 0x80;
                u16 e4;

                count[e2] = 0;
                for (e4 = 0; e4 < 8; e4++) {        /* H'21B1CA, eight bits */
                    if ((u8)(bit & src) == bit)
                        count[e2]++;
                    bit = (u8)(bit >> 1);
                }
            }

            for (e2 = 0; e2 < 8; e2++) {            /* H'21B1FE */
                if (count[e2] >= 0x03)              /* H'21B238 */
                    out = (u8)(out | mask);
                mask = (u8)(mask >> 1);
            }

            REG8(dst) = out;                        /* H'21B244 */
            across = (u16)(across + 8);
        }
    }
}

/* ---- H'21B414: crop the drawing to its bounding box and append it -----
 *
 * The other half of getting a preview out, and the one request 2 wants. It
 * scans the drawing window for the smallest rectangle that holds every set
 * pixel, writes an eight-byte header describing it, and copies just that
 * rectangle's bytes after it. Records accumulate: colour 0 resets the write
 * pointer to H'04D2D0 and every colour after it appends, so the packed form
 * is built OVER the bitmap it is packing -- which works only because the
 * cropped copy is always shorter than what it came from.
 *
 * The header is four big-endian words: width in bytes, height in rows, then
 * the left and top of the box, both one less than the row and column the
 * scan settled on. H'021EF2 carries the record's own length (width x height
 * plus the eight header bytes) and H'021EF0 the running total of the ones
 * before it; the two are copied out to H'0208B4 and H'0208B6 at the end.
 *
 * THE SCAN'S ROW AND COLUMN COUNTERS ARE ONE-BASED and the accumulators
 * start at the far end -- the minimum column at the stride, the minimum row
 * at the height -- so an empty drawing leaves them crossed and the two tests
 * at H'21B4F4 and H'21B514 both take their else arm: a 1x1 box at the bottom
 * right corner. That is the only thing that happens for a blank bitmap, and
 * it is reproduced rather than special-cased.
 *
 * THIS IS THE ROUTINE THAT WOULD NOT RETURN under the harness, and the
 * reason is H'21B66A: it waits for BOTH H'020886 and H'02089E to be clear,
 * polling H'20022A, and neither of those changes on its own inside a
 * comparison run. They are ordinary work-RAM bytes, so seeding them clear is
 * all it takes -- the same two H'21B6BA gates on. No stub was needed after
 * all; the earlier specs stubbed it because that had not been established.
 *
 * The width and height it scans come from H'0282BE and H'0282BF, which
 * preview_draw sets for request 2 -- and the routine leaves ER6 holding
 * H'021EF2 on the way out, which nothing reads.
 */
void preview_pack(u8 colour)
{
    const u16 stride = REG8(0x000282BEUL);
    const u16 rows   = REG8(0x000282BFUL);
    const u16 total  = (u16)(rows * stride);        /* H'21B47E, MULXU.B */
    u16 col = 1, row = 1;                           /* both one-based */
    u16 min_col = stride, max_col = 0;
    u16 min_row = rows,   max_row = 0;
    u16 width, height, left, top;
    u32 p;
    u16 i, y, x;

    if (colour == 0x00) {                           /* H'21B438 */
        REG32(0xFFFE7AUL)   = BITMAP;
        REG32(0x00020896UL) = BITMAP;
        REG16(0x00021EF0UL) = 0;
        REG16(0x00021EF2UL) = 0;
    } else {                                        /* H'21B45E */
        REG16(0x00021EF0UL) = (u16)(REG16(0x00021EF0UL) + REG16(0x00021EF2UL));
    }

    for (i = 0; i < total; i++) {                   /* H'21B4AC */
        if (REG8(BITMAP + TAIL_OFF + i) != 0) {
            if (min_col > col) min_col = col;
            if (max_col < col) max_col = col;
            if (min_row > row) min_row = row;
            if (max_row < row) max_row = row;
        }
        if (col == stride) {                        /* H'21B4D6 */
            col = 0;
            row++;
        }
        col++;
    }

    width  = (max_col > min_col) ? (u16)(max_col - min_col + 1) : 1;
    left   = (u16)(min_col - 1);
    height = (max_row > min_row) ? (u16)(max_row - min_row + 1) : 1;
    top    = (u16)(min_row - 1);

    REG16(0x00021EF2UL) = (u16)((u16)(height * width) + 8);

    p = REG32(0xFFFE7AUL);                          /* H'21B544, the header */
    REG8(p++) = (u8)(width  >> 8);  REG8(p++) = (u8)width;
    REG8(p++) = (u8)(height >> 8);  REG8(p++) = (u8)height;
    REG8(p++) = (u8)(left   >> 8);  REG8(p++) = (u8)left;
    REG8(p++) = (u8)(top    >> 8);  REG8(p++) = (u8)top;
    REG32(0xFFFE7AUL) = p;

    {                                               /* H'21B602, the rows */
        u16 at = (u16)((u16)(stride * top) + left);

        for (y = 0; y < height; y++) {
            const u32 src = (u32)at + TAIL_OFF + BITMAP;

            for (x = 0; x < width; x++) {
                REG8(REG32(0xFFFE7AUL)) = REG8(src + x);
                REG32(0xFFFE7AUL) = REG32(0xFFFE7AUL) + 1;
            }
            at = (u16)(at + stride);
        }
    }

    while (REG8(0x00020886UL) != 0 || REG8(0x0002089EUL) != 0)
        nat0(0x20022AUL);                           /* H'21B66A */

    REG16(0x000208B4UL) = REG16(0x00021EF0UL);
    REG16(0x000208B6UL) = REG16(0x00021EF2UL);
}

/* ---- H'21B284: get the drawn bitmap out of the drawing buffer --------
 *
 * Called at every colour change and once at the terminator. Three arguments:
 * the bitmap size in ER6, and two pushed words of which only the low bytes
 * are read -- the colour index at H'21B29A and the request byte at H'21B29E.
 * The request picks between three different jobs, and anything else answers
 * zero without doing any of them.
 *
 *   1  copy the H'FFDC drawing window out to H'0282C1, and notify
 *   2  hand the colour to H'21B414, record it, and notify
 *   3  fold the second bitmap page down onto the first
 *
 * THE COLOUR INDEX PICKS THE OPERATOR, not the source or the destination:
 * colour 0 stores, colour 1 ORs, anything else XORs. So the first thread of
 * a design lays the bitmap down and every thread after it is merged into the
 * same place -- which is why the preview accumulates rather than being
 * redrawn per colour, and why an odd number of passes over the same pixel
 * with a third or later thread clears it again.
 *
 * Request 3 has the same three-way choice but folds page two onto page one
 * in the bitmap itself, and skips the whole thing for colour 0.
 *
 * REQUEST 1'S DESTINATION IS 3,207 BYTES BELOW THE DESIGN DATA. H'0282C1
 * plus the bitmap size runs into H'028F48 as soon as the bitmap is bigger
 * than that, which the fitting rasteriser's 72 x 62 = 4,464 always is and
 * the rotating one's largest, 19 x 150 = 2,850, never is. In a comparison
 * that is plainly visible: fit/req1 walks off the end of its seeded design
 * afterwards and wanders through the copied bitmap for another 56,000
 * stitch positions, where fit/screen stops at the terminator after six.
 * Both sides do exactly the same thing, so the case still decides something;
 * it is recorded here because it is measured, not because it is understood.
 * Whether the machine cares is not visible from this routine -- the design
 * may well be reloaded from the card before it is walked again.
 *
 * ONE TEST IN HERE CANNOT FIRE, AND IT LOOKS LIKE AN OVERSIGHT. H'21B352
 * raises bit 5 of H'FFFED4 when the copy has run past H'05EC10 -- which is
 * exactly the end of the 72,000-byte bitmap, so the bound is the right one.
 * But the address it compares is `size + H'04D2D0`, without the H'FFDC that
 * every source address in the loop above carries, and a size arriving as a
 * word cannot exceed H'FFFF: the value tops out at H'05D2CF and the branch
 * is never taken. With the bias included it would fire for any size above
 * H'1964 -- 6,500 -- which is about the 6,000 bytes H'21A8E2 clears, so that
 * is very likely the limit it was meant to police. Reproduced as written,
 * and it has no case, because no input reaches it.
 */
u8 row_copy(u16 size, u16 colour_w, u16 req_w)
{
    const u8 colour = (u8)colour_w;
    const u8 req    = (u8)req_w;
    u32 i;

    if (req == 0x01) {
        for (i = 0; i < size; i++) {            /* H'21B2AE, H'21B2E2, H'21B316 */
            const u8  src = REG8(BITMAP + TAIL_OFF + i);
            const u32 dst = 0x000282C1UL + (u32)(u16)i;

            if (colour == 0x00)      REG8(dst) = src;
            else if (colour == 0x01) REG8(dst) = (u8)(REG8(dst) | src);
            else                     REG8(dst) = (u8)(REG8(dst) ^ src);
        }
        if (BITMAP + i > 0x0005EC10UL)          /* H'21B352; see above */
            REG16(0xFFFED4UL) |= 0x0020;
        return session_notify(req);
    }

    if (req == 0x02) {                          /* H'21B372 */
        preview_pack(colour);
        REG8(0x0002089CUL) = colour;
        return session_notify(req);
    }

    if (req == 0x03) {                          /* H'21B38A */
        const u32 end = (u32)(u16)(size << 1);

        if (colour != 0x00) {
            u32 j = 0;

            for (i = size; i < end; i++, j++) {
                const u8  src = REG8(BITMAP + i);
                const u32 dst = BITMAP + (u32)(u16)j;

                if (colour == 0x01) REG8(dst) = (u8)(REG8(dst) | src);
                else                REG8(dst) = (u8)(REG8(dst) ^ src);
            }
        }
        return 1;
    }
    return 0;                                   /* H'21B3FA */
}
