/* H'2072DE, the design scaling routine, rebuilt in C.
 *
 * main_dispatch runs it when H'0203DB holds 1, 2 or 3, and clears the byte
 * afterwards. Anything else and it does nothing at all -- the three tests
 * fall through to the epilogue.
 *
 * WHAT THE THREE REQUESTS ARE
 *
 *   1  scale by the item's own setting. Each axis has a percentage byte in
 *      the item record, H'32 (50) meaning 100%, and the scale is
 *          setting x 2 / 100 x 0.076
 *      so the default 50 gives exactly 0.076. The design's stored width and
 *      height are multiplied by it.
 *
 *   2  scale to 100% and then fit to 150. Both axes get the fixed scale
 *      0.076 (`H'3D9BA5E3`, which is that value as a float), the two
 *      dimensions are scaled, and whichever came out larger is divided into
 *      150.0 to give a factor both are then multiplied by -- so the bigger
 *      side lands on 150 and the aspect ratio is kept. The rotation and
 *      mirror bytes are forced back to their defaults, H'24 and zero.
 *
 *   3  fit to the screen. min(72/width, 62/height), where the width and
 *      height here come from H'020582 and H'020584 rather than from the
 *      design record. The X result is multiplied by 8 and the Y result is
 *      not, and H'21A948 is handed 72x8 = 576 for X against a plain 62 for
 *      Y, so the two axes really are in different units and the asymmetry is
 *      deliberate.
 *
 * WHY THIS ROUTINE NEEDED A DOUBLE-PRECISION LIBRARY
 *
 * 0.076 is not representable in binary, and the module cares about the
 * difference. Request 1 does the percentage arithmetic in single precision,
 * converts the result to a double (H'200ECE), multiplies by the 64-bit
 * constant H'3FB374BC 6A7EF9DB -- which is 0.076 to seventeen digits -- and
 * converts back (H'200F26). That one multiply is what the whole doubles
 * runtime in app_double.c exists for; request 2, which does not need a
 * percentage first, just uses the float 0.076 directly and stays in 32 bits.
 *
 * THE COMPARISON THAT CANNOT BE A FUNCTION
 *
 * Requests 2 and 3 both pick the smaller of two floats through H'2009AE,
 * which answers ONLY in the CCR -- it is a bare CMP.L and an RTS. There is
 * nothing for a C function to return, so it is not rebuilt; what is rebuilt
 * is the test the two call sites actually make of it, `BLE`, written out as
 * fp_le below. The three-way shape of the original is preserved there: the
 * bit patterns compare as signed integers unless BOTH are negative, and then
 * the magnitudes compare the other way round.
 *
 * ARGUMENTS THAT CARRY A HIGH BYTE NOBODY MEANT TO SEND
 *
 * H'21999A and H'21A948 (app_preview.c) each take seven arguments, six of
 * them pushed, and some of those are built with a `MOV.B` into R6L or R5L
 * over whatever the previous instruction left in the other half of the
 * register. It is not random: it is always the high byte of the last thing
 * computed, and the reconstruction sends the same bytes.
 *
 *   H'2075A4, H'2075AC, H'2075C0   ROT, MIRROR and REQ carry the high byte
 *   H'207868, H'207870, H'207884   of the scaled Y that H'20092C has just
 *                                  put in R6 and H'20759E stored to H'020588
 *
 *   H'207A52                       REQ carries the high byte of the float
 *                                  scale, which is still in R5 from H'207A24
 *
 * None of the three is read: both callees pick those arguments up with
 * `MOV.B` at the odd offset -- H'2199B8, H'2199BC, H'2199C0 and H'21A95E --
 * so it makes no difference to the machine, which is what draw/high-bytes
 * and fit/high-bytes in preview_routines.json check on both sides. They are
 * reproduced anyway because it costs one line and it is what the original
 * sends.
 */

#include "app_native.h"

#define REQ         0x000203DBUL   /* 1, 2 or 3; main_dispatch clears it */
#define ITEM        0x00020422UL
#define REC18       0x000201DCUL   /* the H'12-byte per-item records */
#define REC16       0x0002001CUL   /* the H'10-byte per-item settings */
#define SIZE_X      0x00028ECEUL   /* per design, indexed by REC18[0] x 2 */
#define SIZE_Y      0x00028F06UL
#define SIZE_Z      0x00028E96UL
#define SAVE_X      0x0002086CUL   /* the three sizes, put back at the end */
#define SAVE_Y      0x0002086EUL
#define SAVE_Z      0x00020870UL
#define SCALE_X     0x00020590UL   /* floats */
#define SCALE_Y     0x00020594UL
#define OUT_X       0x00020586UL   /* the scaled sizes, as integers */
#define OUT_Y       0x00020588UL
#define RAW_X       0x0002058AUL   /* the unscaled sizes */
#define RAW_Y       0x0002058CUL
#define ROT         0x00020598UL   /* record byte 6, default H'24 */
#define MIRROR      0x00020599UL   /* record byte 5, default zero */
#define BUSY        0xFFFED8UL     /* bits 2 and 3 held while this runs */
#define RELOAD      0xFFFDB7UL     /* "the design needs opening again" */

#define F_TWO       0x40000000UL   /* 2.0f */
#define F_HUNDRED   0x42C80000UL   /* 100.0f */
#define F_ONE_FIFTY 0x43160000UL   /* 150.0f */
#define F_EIGHT     0x41000000UL   /* 8.0f */
#define F_076       0x3D9BA5E3UL   /* 0.076f */

/* The record byte selecting this item's design, doubled: every one of the
 * three size tables is indexed by it. */
static u32 design2(void)
{
    return (u32)(u16)((u16)REG8(REC18 + item_base()) << 1);
}

static u32 rec16(void)
{
    return REC16 + ((u32)REG8(ITEM) << 4);
}

/* The percentage-to-scale conversion, H'207404-H'207460 and again at
 * H'207466-H'2074D0. The single-precision half is exact -- x2 and /100 are
 * both exact for a byte -- and the 0.076 comes in as a double so that it is
 * not rounded to a float first. */
static u32 scale_from_percent(u8 pct)
{
    u32 d[2];
    u32 k[2];

    d_from_float(d, fp_divide(fp_multiply(fp_from_uint(pct), F_TWO), F_HUNDRED));
    k[0] = 0x3FB374BCUL;                        /* 0.076, exactly as pushed */
    k[1] = 0x6A7EF9DBUL;
    d_mul(d, k);
    return d_to_float(d);
}

/* H'207332-H'2073AC and H'207662-H'2076D6. The same reopen-the-design block
 * twice over with two differences: request 1 calls H'21BE3A when the query
 * says busy and request 2 does not, and they ask different questions about
 * the item -- H'20E956 for one, H'20F11E for the other. */
static void reload_design(int is_request_1)
{
    if (REG8(RELOAD) != 0x01)
        return;

    if (item_attr3_query() != 0) {
        if (is_request_1)
            colour_sequence_apply();
    } else if (is_request_1 ? (item_kind_not3() != 0)
                            : (status_ready_query() != 0)) {
        const u32 ib = item_base();
        const u8  v  = design_load(REG8(REC18 + ib));

        REG8(0x00020776UL) = v;
        if (v == 0)
            nat_stkw(0x219746UL, (u16)REG8(REC18 + ib + 1), REG8(REC18 + ib));
        item_defaults_reset();
        design_prepare(0x01);
    }
    REG8(RELOAD) = 0x00;
}

/* The six words both size handlers hand to H'21999A, and the write-back that
 * puts the design's stored size back where it was. */
static void finish(u16 out_x, u16 out_y, u16 raw_x, u16 raw_y)
{
    const u16 stale = (u16)(out_y & 0xFF00U);   /* still in R6H; see above */
    u16 w[6];

    REG16(RAW_Y) = raw_y;
    REG16(RAW_X) = raw_x;

    w[0] = out_y;
    w[1] = raw_x;
    w[2] = raw_y;
    w[3] = (u16)(stale | REG8(ROT));
    w[4] = (u16)(stale | REG8(MIRROR));
    w[5] = (u16)(stale | REG8(REQ));
    preview_draw(out_x, w[0], w[1], w[2], w[3], w[4], w[5]);
}

static void restore_sizes(int with_z)
{
    REG16(SIZE_X + design2()) = REG16(SAVE_X);
    REG16(SIZE_Y + design2()) = REG16(SAVE_Y);
    if (with_z)
        REG16(SIZE_Z + design2()) = REG16(SAVE_Z);
}

/* ---- request 1: scale by the item's percentage settings ---------------- */
static void request_1(void)
{
    const u32 rec = rec16();
    u32 sx, sy;
    u16 raw_x, raw_y, out_x, out_y;

    REG8(0xFFFEFBUL) = 0x01;
    REG8(BUSY) |= 0x04;
    REG8(BUSY) |= 0x08;

    if (item_attr3_query() != 0)
        REG8(RELOAD) = 0x01;
    reload_design(1);

    REG16(SAVE_X) = REG16(SIZE_X + design2());
    REG16(SAVE_Y) = REG16(SIZE_Y + design2());

    sx = scale_from_percent(REG8(rec + 0));
    REG32(SCALE_X) = sx;
    sy = scale_from_percent(REG8(rec + 1));
    REG32(SCALE_Y) = sy;

    REG8(ROT)    = REG8(rec + 6);
    REG8(MIRROR) = REG8(rec + 5);
    nat_stkw(0x21B72AUL, REG8(MIRROR), REG8(ROT));

    raw_x = REG16(SIZE_X + design2());
    out_x = (u16)fp_to_int(fp_multiply(fp_from_uint(raw_x), sx));
    REG16(OUT_X) = out_x;
    raw_y = REG16(SIZE_Y + design2());
    out_y = (u16)fp_to_int(fp_multiply(fp_from_uint(raw_y), sy));
    REG16(OUT_Y) = out_y;

    finish(out_x, out_y, raw_x, raw_y);
    delay_service(0x03E8);

    REG8(BUSY) = (u8)(REG8(BUSY) & (u8)~0x04);
    REG8(BUSY) = (u8)(REG8(BUSY) & (u8)~0x08);
    restore_sizes(0);
}

/* ---- request 2: 100%, then fit the larger side to 150 ------------------ */
static void request_2(void)
{
    const u32 d2 = design2();
    u32 sx, sy, k;
    u16 raw_x, raw_y, out_x, out_y;

    REG8(BUSY) |= 0x04;
    REG8(BUSY) |= 0x08;
    reload_design(0);

    REG16(SAVE_X) = REG16(SIZE_X + d2);
    REG16(SAVE_Y) = REG16(SIZE_Y + d2);

    REG8(MIRROR)   = 0x00;
    REG8(ROT)      = 0x24;
    REG32(SCALE_Y) = F_076;
    REG32(SCALE_X) = F_076;
    nat_stkw(0x21B72AUL, 0x0000, 0x24);

    sx = fp_multiply(REG32(SCALE_X), fp_from_uint(REG16(SIZE_X + design2())));
    REG32(SCALE_X) = sx;
    sy = fp_multiply(REG32(SCALE_Y), fp_from_uint(REG16(SIZE_Y + design2())));
    REG32(SCALE_Y) = sy;

    /* H'2077B6. The larger of the two is what 150 is divided by. */
    k = fp_le(REG32(SCALE_X), REG32(SCALE_Y))
            ? fp_divide(F_ONE_FIFTY, REG32(SCALE_Y))
            : fp_divide(F_ONE_FIFTY, REG32(SCALE_X));

    REG32(SCALE_X) = fp_multiply(REG32(SCALE_X), k);
    REG32(SCALE_Y) = fp_multiply(REG32(SCALE_Y), k);

    out_x = (u16)fp_to_int(REG32(SCALE_X));
    REG16(OUT_X) = out_x;
    out_y = (u16)fp_to_int(REG32(SCALE_Y));
    raw_x = REG16(SIZE_X + design2());
    raw_y = REG16(SIZE_Y + design2());
    REG16(OUT_Y) = out_y;

    finish(out_x, out_y, raw_x, raw_y);

    REG8(BUSY) = (u8)(REG8(BUSY) & (u8)~0x04);
    REG8(BUSY) = (u8)(REG8(BUSY) & (u8)~0x08);
    restore_sizes(0);
}

/* ---- request 3: fit to the screen -------------------------------------- */
static void request_3(void)
{
    const u32 d2 = design2();
    u32 a, b, s;
    u16 w[6];
    u16 out_x, out_y;

    REG16(SAVE_X) = REG16(SIZE_X + d2);
    REG16(SAVE_Y) = REG16(SIZE_Y + d2);
    REG16(SAVE_Z) = REG16(SIZE_Z + d2);

    REG16(RAW_X) = REG16(0x00020582UL);
    a = fp_divide(fp_from_uint(0x0048), fp_from_uint(REG16(RAW_X)));
    REG16(RAW_Y) = REG16(0x00020584UL);
    b = fp_divide(fp_from_uint(0x003E), fp_from_uint(REG16(RAW_Y)));
    s = fp_le(a, b) ? a : b;                    /* H'2079D6 */

    /* X carries a factor of eight that Y does not; see the header. */
    out_x = (u16)fp_to_int(fp_multiply(
                fp_multiply(fp_from_uint(REG16(RAW_X)), s), F_EIGHT));
    REG16(OUT_X) = out_x;
    out_y = (u16)fp_to_int(fp_multiply(fp_from_uint(REG16(RAW_Y)), s));
    REG16(OUT_Y) = out_y;

    w[0] = 0x003E;
    w[1] = out_x;
    w[2] = out_y;
    w[3] = REG16(RAW_X);
    w[4] = REG16(RAW_Y);
    w[5] = (u16)((s & 0xFF00UL) | REG8(REQ));   /* still in R5H; see above */
    preview_draw_fit(0x0048 << 3, w[0], w[1], w[2], w[3], w[4], w[5]);

    REG32(0x00028F44UL) = 0;
    REG8(0xFFFDB5UL)    = 0x01;
    restore_sizes(1);
}

void design_transform(void)
{
    const u8 req = REG8(REQ);

    if (req == 0x01)      request_1();
    else if (req == 0x02) request_2();
    else if (req == 0x03) request_3();
}
