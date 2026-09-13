/* The four routines screen_frame_update calls directly, rebuilt in C.
 *
 * H'22D228 (screen_frame_update, app_cardleaf.c) opens each frame with
 *
 *     frame_state_reset       H'220028   put the whole engine back to zero
 *     move_scale_table_init   H'22A706   (app_move.c)
 *     frame_transform_load    H'21DC4E   the item's scale, rotation, mirror
 *     frame_path_plan         H'228E20   turn the design into a path
 *     frame_command_run       H'22DE5C   walk the path, driving the carriage
 *
 * and then rescales the two coordinates and terminates the buffer.
 *
 * They share one working set in the H'04E6xx-H'05EExx block, which is why
 * they read as four halves of one program rather than four functions:
 *
 *   H'04E68B[5]  the commands the motion side is being given now
 *   H'04E690[5]  the commands this step produced
 *   H'04E695[5]  the commands held over to the next step
 *   H'04E69A     how many steps the plan came to
 *   H'04E75A     stop
 *   H'04E75C     restart from the top
 *   H'04E786     how far along the design the planner has got
 *   H'05EDCA     the step the runner is on
 *   H'05EDEE/F0  where the carriage is, in integer units
 *   H'05EEB4/B8  the x and y scales; H'05EEBC/C0 the rotation's cos and sin
 *
 * Still original, reached natively: H'21CF70 (the design record
 * reader, under design_step_read), H'21CD9A and H'21D58C. The cos and sin
 * H'22F8E0 / H'22F258 are fp_cos / fp_sin (app_trig.c); H'227394, H'22A9A2
 * and H'22AA50 are in app_step.c, and H'22D3F8 -- the hub -- in app_hub.c.
 */

#include "app_native.h"

/* H'020422 selects one SIXTEEN-byte item record at H'02001C -- not the
 * eighteen-byte one at H'020000 that item_base() indexes. The original
 * recomputes this from H'020422 before every single field, eleven times
 * over, rather than keeping it. */
static u32 item16(void)
{
    return 0x0002001CUL + (u32)(s32)(s16)(u16)((u16)REG8(0x00020422UL) << 4);
}

/* The shape every scale field is read with: a byte, doubled, then divided
 * by a hundred IN DOUBLE PRECISION and brought back to single. The divide
 * is the only reason the double runtime is in this path at all. */
static u32 field_over(u32 byte, u32 scale, const u32 *by)
{
    u32 tmp[2];

    d_from_float(tmp, fp_multiply(fp_from_uint(byte), scale));
    return d_to_float(d_div(tmp, by));
}

static const u32 D_HUNDRED[2] = { 0x40590000UL, 0x00000000UL };  /* 100.0 */
static const u32 D_TEN[2]     = { 0x40240000UL, 0x00000000UL };  /*  10.0 */

/* A clamp that appears seven times: outside the band, the field goes to
 * 1.0 rather than to the bound it broke. The two tests are applied in
 * sequence to the SAME register, so a value that fails the first is tested
 * again as 1.0 and passes the second. */
static u32 clamp_to_one(u32 v, u32 lo, u32 hi, int hi_is_lt)
{
    if ((s32)v < (s32)lo)
        v = 0x3F800000UL;
    if (hi_is_lt ? !((s32)v < (s32)hi) : ((s32)v > (s32)hi))
        v = 0x3F800000UL;
    return v;
}

/* ---- H'21DC4E: load the item's transform ----------------------------
 *
 * Eleven fields out of the sixteen-byte record, each converted the same
 * way, then clamped, then turned into the rotation's cosine and sine.
 *
 * Answers 1 when H'21CD9A had something to say and 0 when it answered
 * H'FFFF -- and screen_frame_update gives up on the frame when it is 0.
 */
u8 frame_transform_load(void)
{
    const u32 rec = item16();
    u32 v;

    REG32(0x0005EEB4UL) = field_over(REG8(rec + 0x00), 0x40000000UL, D_HUNDRED);
    REG32(0x0005EEB8UL) = field_over(REG8(rec + 0x01), 0x40000000UL, D_HUNDRED);
    REG32(0x0005EE84UL) = field_over(REG8(rec + 0x02), 0x40000000UL, D_HUNDRED);
    REG32(0x0005EE8CUL) = field_over(REG8(rec + 0x03), 0x40000000UL, D_HUNDRED);

    /* Field four is the stitch length: a tenth of a millimetre per count,
     * and no doubling -- H'200ECE is handed the plain conversion. */
    {
        u32 tmp[2];
        d_from_float(tmp, fp_from_uint(REG8(rec + 0x04)));
        REG32(0x0005EEACUL) = d_to_float(d_div(tmp, D_TEN));
    }

    REG16(0x0005EE90UL) = (REG8(rec + 0x05) != 0) ? 0x0001 : 0x0000;

    /* Five degrees a count, offset so zero is -180. */
    REG32(0x0005EE92UL) =
        fp_add_sub(fp_multiply(fp_from_uint(REG8(rec + 0x06)), 0x40A00000UL),
                   0xC3340000UL);

    REG32(0x0005EE88UL) = field_over(REG8(rec + 0x07), 0x40000000UL, D_HUNDRED);
    REG32(0x0005EE80UL) = field_over(REG8(rec + 0x08), 0x40000000UL, D_HUNDRED);

    if (REG8(rec + 0x0A) != 0) {
        /* The outline width IS doubled before the divide -- unlike the
         * stitch length four fields up, which is the other field over ten
         * and is not. */
        REG16(0x00021FDCUL) = 0x0001;
        REG8(rec + 0x09) = 0x01;
        REG32(0x00021FC4UL) = field_over(REG8(rec + 0x0A), 0x40000000UL,
                                         D_TEN);
    } else {
        REG16(0x00021FDCUL) = 0x0000;
        REG8(rec + 0x09) = 0x00;
    }

    if (REG8(rec + 0x0B) != 0) {
        u32 tmp[2];
        d_from_float(tmp, fp_from_uint(REG8(rec + 0x0B)));
        REG32(0x0005EE9AUL) = d_to_float(d_div(tmp, D_TEN));
        REG16(0x0005EE98UL) = 0x0001;
    } else {
        REG16(0x0005EE98UL) = 0x0000;
    }

    REG32(0x00021FC8UL) = 0x3F800000UL;

    /* The stitch length falls back to 9.2 rather than to the bound. */
    v = REG32(0x0005EEACUL);
    if ((s32)v < (s32)0x3F000000UL) {           /* below 0.5 */
        v = 0x41133333UL;
        REG32(0x0005EEACUL) = v;
    }
    if ((s32)v > (s32)0x414B3333UL) {           /* above 12.7 */
        v = 0x41133333UL;
        REG32(0x0005EEACUL) = v;
    }

    if (!((s32)REG32(0x00021FC4UL) > 0))
        REG32(0x00021FC4UL) = fp_add_sub(REG32(0x0005EEACUL), 0xBF000000UL);

    v = fp_multiply(REG32(0x0005EEACUL), 0x41200000UL);
    REG32(0x0005EEACUL) = v;
    REG32(0x0005EEB0UL) = v;

    /* The two scales: anything outside 0.01..3.0 is 1.0, and anything that
     * is not exactly 1.0 raises both "something is scaled" flags. */
    v = clamp_to_one(REG32(0x0005EEB4UL), 0x3C23D70AUL, 0x40400000UL, 0);
    REG32(0x0005EEB4UL) = v;
    if (v != 0x3F800000UL) {
        REG16(0x0004E754UL) = 0x0001;
        REG16(0x0004EB00UL) = 0x0001;
    }
    v = clamp_to_one(REG32(0x0005EEB8UL), 0x3C23D70AUL, 0x40400000UL, 0);
    REG32(0x0005EEB8UL) = v;
    if (v != 0x3F800000UL) {
        REG16(0x0004E754UL) = 0x0001;
        REG16(0x0004EB00UL) = 0x0001;
    }

    /* A design that is not scaled but IS being outlined gets nudged to
     * 1.01, so the path builder has something to work with. */
    if (REG16(0x00021FDCUL) != 0
        && REG32(0x0005EEB4UL) == 0x3F800000UL
        && REG32(0x0005EEB8UL) == 0x3F800000UL) {
        REG32(0x0005EEB4UL) = 0x3F8147AEUL;
        REG32(0x0005EEB8UL) = 0x3F8147AEUL;
        REG16(0x0004E754UL) = 0x0001;
        REG16(0x0004EB00UL) = 0x0001;
    }

    /* The four density fields: band 0.1..4.0, and the upper test is a
     * BLT rather than a BGT, so exactly 4.0 is out. */
    v = clamp_to_one(REG32(0x0005EE80UL), 0x3DCCCCCDUL, 0x40800000UL, 1);
    REG32(0x0005EE80UL) = v;
    if (v != 0x3F800000UL)
        REG16(0x0004EB00UL) = 0x0001;

    v = clamp_to_one(REG32(0x0005EE84UL), 0x3DCCCCCDUL, 0x40800000UL, 1);
    REG32(0x0005EE84UL) = v;
    if (v != 0x3F800000UL)
        REG16(0x0004EB00UL) = 0x0001;

    if (REG32(0x0005EE9AUL) != 0)
        REG16(0x0004EB00UL) = 0x0001;

    v = clamp_to_one(REG32(0x0005EE8CUL), 0x3DCCCCCDUL, 0x40800000UL, 1);
    REG32(0x0005EE8CUL) = v;
    if (v != 0x3F800000UL) {
        REG16(0x0004E754UL) = 0x0001;
        REG16(0x0004EB00UL) = 0x0001;
    }

    v = clamp_to_one(REG32(0x0005EE88UL), 0x3DCCCCCDUL, 0x40800000UL, 1);
    REG32(0x0005EE88UL) = v;
    if (v != 0x3F800000UL) {
        REG16(0x0004E754UL) = 0x0001;
        REG16(0x0004EB00UL) = 0x0001;
    }

    /* The angle: out of -180..180 it goes to zero, not to the bound. The
     * low test is the float compare at H'2009AE followed by a BGE, which
     * is "angle >= -180" -- fp_le with the operands the other way round. */
    if (!fp_le(0xC3340000UL, REG32(0x0005EE92UL)))
        REG32(0x0005EE92UL) = 0;
    if ((s32)REG32(0x0005EE92UL) > (s32)0x43340000UL)
        REG32(0x0005EE92UL) = 0;
    REG32(0x0005EE92UL) = fp_multiply(REG32(0x0005EE92UL),
                                      REG32(0x0004E7DAUL));
    REG32(0x0005EEBCUL) = fp_cos(REG32(0x0005EE92UL));
    REG32(0x0005EEC0UL) = fp_sin(REG32(0x0005EE92UL));

    REG32(0x0005EDF2UL) = fp_divide(fp_add_sub(REG32(0x0005EEB4UL),
                                               REG32(0x0005EEB8UL)),
                                    0x40000000UL);

    if (frame_source_select() == 0xFFFF)
        return 0x00;
    frame_scale_setup();
    return 0x01;
}

/* ---- H'220028: put the whole engine back to zero --------------------
 *
 * Straight-line, apart from five counted loops. The three big tables it
 * fills are one entry per step: a thousand entries of eight bytes for the
 * bounds, and three thousand of four for the per-step records. That is why
 * a case of this runs a third of a million instructions.
 *
 * H'45DAC000 is 7000.0f and H'4158FAB8 is 13.561; H'42B80000 is 92.0 and
 * H'41133333 is 9.2 -- the stitch length's default and its ten-times
 * companion. H'40490FDC, H'3FC90FD8, H'40C90FDA, H'42652EDE and
 * H'3C8EFA03 are pi, pi/2, 2pi, 57.295 (degrees per radian) and its
 * reciprocal.
 */
void frame_state_reset(void)
{
    s16 i;

    REG16(0x0004EB00UL) = 0x0000;
    REG16(0x0004EB02UL) = 0x0000;
    REG16(0x0004EB04UL) = 0x0001;
    REG16(0x0004EAFEUL) = 0x0001;
    REG32(0x0005EEACUL) = 0x41133333UL;
    REG32(0x0005EEB0UL) = 0x42B80000UL;
    REG32(0x0005EE72UL) = 0;
    REG16(0x0005EE76UL) = 0;
    REG16(0x0005EE78UL) = 0;
    REG32(0x0005EE7AUL) = 0;
    REG16(0x0005EE7EUL) = 0;
    REG16(0x0004E78AUL) = 0x0001;

    REG32(0x0004E7CAUL) = 0x40490FDCUL;
    REG32(0x0004E7CEUL) = 0x3FC90FD8UL;
    REG32(0x0004E7D2UL) = 0x40C90FDAUL;
    REG32(0x0004E7D6UL) = 0x42652EDEUL;
    REG32(0x0004E7DAUL) = 0x3C8EFA03UL;

    REG32(0x0004E78CUL) = 0;
    REG32(0x0004E79CUL) = 0;
    REG32(0x0004E790UL) = 0;
    REG32(0x0004E7A0UL) = 0;
    REG32(0x0004E794UL) = 0;
    REG32(0x0004E7A4UL) = 0;
    REG32(0x0004E798UL) = 0;
    REG32(0x0004E7A8UL) = 0;
    REG32(0x0004E7ACUL) = 0;
    REG32(0x0004E7B0UL) = 0;
    REG32(0x0004E7B4UL) = 0x3DCCCCCDUL;
    REG16(0x0004E7B8UL) = 0;
    REG16(0x0005EDEEUL) = 0;
    REG16(0x0005EDF0UL) = 0;
    REG32(0x0005EEB4UL) = 0x3F800000UL;
    REG32(0x0005EEB8UL) = 0x3F800000UL;
    REG16(0x0004E77EUL) = 0x0001;
    REG32(0x0004E786UL) = 0;
    REG32(0x0005EDCAUL) = 0x00000001UL;
    REG32(0x0005EDCEUL) = 0x00000001UL;
    REG16(0x0005EDD2UL) = 0;
    REG16(0x0005EDD4UL) = 0;
    REG32(0x0005EDD6UL) = 0;
    REG32(0x0005EDDAUL) = 0;
    REG32(0x0005EDDEUL) = 0;
    REG32(0x0005EDE2UL) = 0;
    REG32(0x0005EDF2UL) = 0x3F800000UL;

    /* The constant table move_scale_table_init fills, cleared here. Not in
     * address order -- H'05EE0A comes first and H'05EE52 sits between
     * H'05EE16 and H'05EE1A -- because the original is clearing named
     * fields, not a range. */
    REG32(0x0005EE0AUL) = 0;
    REG32(0x0005EDF6UL) = 0;
    REG32(0x0005EDFAUL) = 0;
    REG32(0x0005EDFEUL) = 0;
    REG32(0x0005EE02UL) = 0;
    REG32(0x0005EE06UL) = 0;
    REG32(0x0005EE0EUL) = 0;
    REG32(0x0005EE12UL) = 0;
    REG32(0x0005EE16UL) = 0;
    REG32(0x0005EE52UL) = 0;
    REG32(0x0005EE1AUL) = 0;
    REG32(0x0005EE1EUL) = 0;
    REG32(0x0005EE22UL) = 0;
    REG32(0x0005EE26UL) = 0;
    REG32(0x0005EE2AUL) = 0;
    REG32(0x0005EE2EUL) = 0;
    REG32(0x0005EE32UL) = 0;
    REG32(0x0005EE36UL) = 0;
    REG32(0x0005EE3AUL) = 0;
    REG32(0x0005EE3EUL) = 0;
    REG32(0x0005EE42UL) = 0;
    REG32(0x0005EE46UL) = 0;
    REG32(0x0005EE4AUL) = 0;
    REG32(0x0005EE4EUL) = 0;
    REG32(0x0005EE56UL) = 0;
    REG32(0x0005EE5AUL) = 0;
    REG32(0x0005EE5EUL) = 0;
    REG32(0x0005EE62UL) = 0;
    REG32(0x0005EE66UL) = 0;
    REG32(0x0005EE6AUL) = 0;
    REG32(0x0005EE6EUL) = 0;
    REG32(0x0005EDE6UL) = 0;
    REG32(0x0005EDEAUL) = 0;

    for (i = 1; i <= 0x03E8; i++) {
        const u32 k = (u32)(s32)(s16)(u16)((u16)(i - 1) << 3);
        const u32 h = (u32)(s32)(s16)(u16)((u16)(i - 1) << 2);
        const u32 w = (u32)(s32)(s16)(u16)((u16)(i - 1) << 1);

        REG32(0x0004EB06UL + k) = 0x45DAC000UL;
        REG32(0x0004EB0AUL + k) = 0x45DAC000UL;
        REG32(0x00050A4AUL + k) = 0x45DAC000UL;
        REG32(0x00050A46UL + k) = 0x45DAC000UL;
        REG32(0x0005298AUL + k) = 0x4158FAB8UL;
        REG32(0x00052986UL + k) = 0x4158FAB8UL;
        REG32(0x000548CAUL + k) = 0x4158FAB8UL;
        REG32(0x000548C6UL + k) = 0x4158FAB8UL;
        REG32(0x00058F1EUL + h) = 0x3F800000UL;
        REG32(0x00059EC6UL + k) = 0;
        REG32(0x00059EC2UL + k) = 0;
        REG32(0x0005BE0EUL + k) = 0x4158FAB8UL;
        REG32(0x0005BE0AUL + k) = 0x4158FAB8UL;
        REG16(0x0005DD4CUL + h) = 0x0001;
        REG16(0x0005DD4AUL + h) = 0x0001;
        REG16(0x00056808UL + h) = 0x0000;
        REG16(0x00056806UL + h) = 0x0000;
        REG16(0x000577ACUL + h) = 0x0001;
        REG16(0x000577AAUL + h) = 0x0001;
        REG16(0x0005874EUL + w) = 0x0000;
    }

    REG16(0x00059EBEUL) = 0;
    REG16(0x00059EC0UL) = 0;
    REG16(0x0005ECF4UL) = 0x0001;
    REG16(0x000577A6UL) = 0x0001;
    REG16(0x000577A8UL) = 0x0001;
    REG16(0x0005ECEAUL) = 0;
    REG32(0x0005ECECUL) = 0;
    REG32(0x0005ECF0UL) = 0;
    REG16(0x0005ECF6UL) = 0;
    REG32(0x0005ECF8UL) = 0;
    REG32(0x0005ECFCUL) = 0;
    REG16(0x0005BE02UL) = 0x0001;
    REG16(0x0005874CUL) = 0;
    REG16(0x0005874AUL) = 0;
    REG16(0x0005BE04UL) = 0x0001;
    REG16(0x0005BE06UL) = 0x0001;
    REG16(0x0005BE08UL) = 0x0001;

    for (i = 1; i <= 6; i++)
        REG32(0x0005ED28UL + (u32)(s32)(s16)(u16)((u16)(i - 1) << 2)) =
            0x3F800000UL;

    REG16(0x0005ED40UL) = 0x0001;
    REG16(0x0005ED42UL) = 0x0001;
    REG32(0x0005ED44UL) = 0;
    REG32(0x0005ED48UL) = 0;
    REG32(0x0005ED4CUL) = 0;
    REG32(0x0005ED50UL) = 0;
    REG32(0x0005ED54UL) = 0;
    REG32(0x0005ED58UL) = 0;
    REG16(0x0005ED5CUL) = 0x0001;
    REG16(0x0005ED5EUL) = 0x0001;
    REG16(0x0005ED60UL) = 0;
    REG16(0x0005ED62UL) = 0;
    REG16(0x0005ED64UL) = 0x0001;
    REG32(0x0005ED04UL) = 0x3F800000UL;
    REG32(0x0005ED08UL) = 0;
    REG32(0x0005ED0CUL) = 0;
    REG32(0x0005ED10UL) = 0;
    REG32(0x0005ED14UL) = 0;
    REG32(0x0005ED18UL) = 0;
    REG32(0x0005ED1CUL) = 0;
    REG32(0x0005ED20UL) = 0;
    REG16(0x0005ED24UL) = 0x0001;
    REG16(0x0005ED26UL) = 0;
    REG16(0x0004E69CUL) = 0;
    REG16(0x0004E69EUL) = 0;
    REG16(0x0004E6A0UL) = 0x0001;
    REG16(0x0004E6A2UL) = 0;
    REG16(0x0004E6A4UL) = 0;
    REG16(0x0004E6A6UL) = 0;
    REG16(0x0004E6A8UL) = 0;
    REG32(0x0004E746UL) = 0;
    REG32(0x0004E74AUL) = 0;
    REG32(0x0004E74EUL) = 0;

    for (i = 1; i <= 3; i++) {
        const u32 h = (u32)(s32)(s16)(u16)((u16)(i - 1) << 2);
        const u32 w = (u32)(s32)(s16)(u16)((u16)(i - 1) << 1);

        REG32(0x0004E6AAUL + h) = 0;
        REG32(0x0004E6B6UL + h) = 0;
        REG32(0x0004E6C2UL + h) = 0;
        REG16(0x0004E6CEUL + w) = 0x0001;
        REG32(0x0004E710UL + h) = 0;
    }

    REG16(0x0004E73CUL) = 0;
    REG16(0x0004E6D4UL) = 0;
    REG16(0x0004E6D6UL) = 0;
    REG16(0x0004E6D8UL) = 0;
    REG16(0x0004E73AUL) = 0;
    REG32(0x0004E6DAUL) = 0;
    REG32(0x0004E6DEUL) = 0;
    REG32(0x0004E6E2UL) = 0;
    REG32(0x0004E73EUL) = 0;
    REG32(0x0004E742UL) = 0;
    REG32(0x0004E6E6UL) = 0;
    REG32(0x0004E6EAUL) = 0;
    REG32(0x0004E6EEUL) = 0;
    REG16(0x0004E6F2UL) = 0x0001;
    REG16(0x0004E6F4UL) = 0x0001;
    REG16(0x0004E6F6UL) = 0;
    REG32(0x0004E6F8UL) = 0x45DAC000UL;
    REG32(0x0004E6FCUL) = 0x45DAC000UL;
    REG32(0x0004E700UL) = 0;
    REG16(0x0004E704UL) = 0;
    REG32(0x0004E706UL) = 0;
    REG16(0x0004E70AUL) = 0;
    REG16(0x0004E70CUL) = 0;
    REG16(0x0004E70EUL) = 0;
    REG32(0x0004E71CUL) = 0;
    REG32(0x0004E720UL) = 0x45DAC000UL;
    REG32(0x0004E724UL) = 0x45DAC000UL;
    REG32(0x0004E728UL) = 0x45DAC000UL;
    REG16(0x0004E72CUL) = 0x0003;
    REG32(0x0004E72EUL) = 0x3F800000UL;
    REG32(0x0004E732UL) = 0x3F800000UL;
    REG32(0x0004E736UL) = 0x3F800000UL;

    for (i = 1; i <= 10; i++) {
        const u32 h = (u32)(s32)(s16)(u16)((u16)(i - 1) << 2);

        REG32(0x0005ED66UL + h) = 0x3F800000UL;
        REG32(0x0005ED8EUL + h) = 0x3F800000UL;
    }

    REG16(0x0005EDB6UL) = 0;
    REG16(0x0005EDB8UL) = 0;
    REG32(0x0005EDBAUL) = 0;
    REG32(0x0005EDBEUL) = 0;
    REG16(0x0005EDC2UL) = 0x0001;
    REG16(0x0005EDC4UL) = 0x0001;
    REG16(0x0005EDC6UL) = 0x0001;
    REG16(0x0005EDC8UL) = 0x0001;
    REG32(0x0005EE80UL) = 0x3F800000UL;
    REG32(0x0005EE84UL) = 0x3F800000UL;
    REG32(0x0005EE88UL) = 0x3F800000UL;
    REG32(0x0005EE8CUL) = 0x3F800000UL;
    REG16(0x0005EE90UL) = 0x0000;      /* the LOW word of H'3F800000 */
    REG32(0x0005EE92UL) = 0;
    REG16(0x0005EE96UL) = 0;
    REG16(0x0005EE98UL) = 0;
    REG32(0x0005EE9AUL) = 0;
    REG16(0x0005EE9EUL) = 0x0001;
    REG16(0x0005EEA0UL) = 0x0001;
    REG16(0x0005EEA2UL) = 0;
    REG32(0x0005EEA4UL) = 0;
    REG32(0x0005EEBCUL) = 0x3F800000UL;
    REG32(0x0005EEC0UL) = 0;
    REG16(0x0004E756UL) = 0;

    for (i = 1; i <= 0x0BB8; i++) {
        const u32 h = (u32)(s32)(s16)(u16)((u16)(i - 1) << 2);
        s16 j;

        REG32(0x00044E0CUL + h) = 0;
        REG32(0x00047CF8UL + h) = 0;
        for (j = 1; j <= 5; j++) {
            const u32 s = (u32)(s32)(s16)(u16)
                          ((u16)(0x0BBBu * (u16)(j - 1)) + (u16)(i - 1));

            REG8(0x0004ABE4UL + s) = 0x00;
            REG8(0x0004E68BUL + (u32)(s32)(s16)(u16)(j - 1)) = 0x00;
            REG8(0x0004E690UL + (u32)(s32)(s16)(u16)(j - 1)) = 0x00;
            REG8(0x0004E695UL + (u32)(s32)(s16)(u16)(j - 1)) = 0x00;
        }
    }

    REG16(0x0004E69AUL) = 0x012C;
    REG16(0x0004E780UL) = 0;
    REG16(0x0004E75AUL) = 0;
    REG16(0x0004E75CUL) = 0;
    REG16(0x0004E7BAUL) = 0x0001;
    REG16(0x0004E7BCUL) = 0;
    REG16(0x0004E7BEUL) = 0;
    REG16(0x0004E7C0UL) = 0;
    REG16(0x0004E7C2UL) = 0;
    REG16(0x0004E7C4UL) = 0;
    REG16(0x0004E7C6UL) = 0;
    REG16(0x0004E7C8UL) = 0;
    REG32(0x0004E776UL) = 0;
    REG32(0x0004E77AUL) = 0;
    REG16(0x0004E782UL) = 0;
    REG16(0x0004E784UL) = 0;
    REG16(0x0004E754UL) = 0;
    REG16(0x0004E76CUL) = 0;
    REG16(0x0004E75EUL) = 0;
    REG16(0x0004E760UL) = 0;
    REG16(0x0004E762UL) = 0;
    REG16(0x0004E764UL) = 0;
    REG16(0x0004E766UL) = 0;
    REG16(0x0004E768UL) = 0;
    REG16(0x0004E76AUL) = 0;
    REG32(0x0004E76EUL) = 0;
    REG32(0x0004E772UL) = 0;
}

/* The two index shapes the planner uses everywhere.
 *
 * Both are computed in SIXTEEN bits and then sign-extended, because the
 * original multiplies with MULXU.W and adds with ADD.W before the EXTS.L.
 * Nothing here gets near the wrap -- five lanes of H'0BBB plus three
 * thousand steps is H'4693 -- but the arithmetic is reproduced as written
 * rather than widened. */
static u32 lane_ix(u16 lane, u16 step)
{
    return (u32)(s32)(s16)(u16)((u16)(0x0BBBu * lane) + step);
}

static u32 rec_ix(u16 page, u16 step)
{
    return (u32)(s32)(s16)(u16)((u16)(0x2EECu * page) + (u16)(step << 2));
}

/* ---- H'228E20: turn the design into a path --------------------------
 *
 * One pass per step. H'227394 hands back the step's x and y as floats and
 * leaves its commands in H'04E690; this decides what to do with them and
 * writes the step's record.
 *
 * Two arrays of bounds sit at H'04E7DA and H'04E96A, four bytes an entry,
 * indexed by the colour block at H'04EB04. H'04E7DA is ALSO the
 * degrees-to-radians constant frame_state_reset writes and
 * frame_transform_load reads -- entry zero of the array and that constant
 * are the same four bytes. The planner only ever indexes from entry one.
 *
 * A bound whose top byte is set (H'FFFFFFFF, written when it is used up)
 * is skipped; a bound the design has passed puts H'60 or H'61 -- grow or
 * shrink -- into the first free command slot.
 */
void frame_path_plan(void)
{
    u32 l00, l04, l0C;
    u16 l0A, l10, l12, l1A, l1C;
    const u16 page = 0x0001;         /* L08: set to 1 and never changed */
    u8 held[5];
    s16 r0, r3;
    s16 i, e0, e2, e3;

    l12 = 0;
    r3 = 0;
    l0A = 0;
    l00 = 0;
    l04 = 0;

    if (REG16(0x0004E77EUL) == 0x0001) {
        REG32(0x0004E76EUL) = 0;
        REG32(0x0004E772UL) = 0;
    }

    if (REG16(0x0004E78AUL) == 0x0001) {
        REG32(0x0004E786UL) = 0x00000001UL;
        REG32(0x00044E0CUL) = 0x46F23000UL;      /* 31000.0 */
        REG32(0x00047CF8UL) = 0x3F800000UL;
        REG32(0x00044E10UL) = 0;
        REG32(0x00047CFCUL) = 0;
        REG8(0x0004ABE5UL) = 0x0A;
        l0C = 0x00000003UL;
    } else {
        l0C = REG32(0x0005EDCAUL);
    }
    r0 = (s16)(u16)l0C;

loop:
    if (!((s16)r0 < 0x0BB8))
        goto finish;

    l12 = (u16)(l12 + 1);
    design_step_read((u32)&l00, (u32)&l04);

    if (REG16(0x0004EAFEUL) != 0)
        goto compact;

    {
        const u32 ix = (u32)(s32)(s16)(u16)((u16)(REG16(0x0004EB04UL) << 2));

        if ((REG8(0x0004E7DAUL + ix) & 0x80) != 0)
            goto shrink;
        if ((s32)REG32(0x0004E7DAUL + ix) > (s32)REG32(0x0004E786UL))
            goto shrink;
        for (e2 = 1; e2 <= 5; e2++) {
            i = (s16)(e2 - 1);
            if (REG8(0x0004E690UL + (u32)(s32)i) == 0x01)
                goto shrink;
            if (REG8(0x0004E690UL + (u32)(s32)i) != 0)
                continue;
            REG8(0x0004E690UL + (u32)(s32)i) = 0x60;
            REG32(0x0004E7DAUL
                  + (u32)(s32)(s16)(u16)((u16)(REG16(0x0004EB04UL) << 2))) =
                0xFFFFFFFFUL;
            goto shrink;
        }
    }

shrink:
    {
        const u32 ix = (u32)(s32)(s16)(u16)((u16)(REG16(0x0004EB04UL) << 2));

        if ((REG8(0x0004E96AUL + ix) & 0x80) != 0)
            goto compact;
        if ((s32)REG32(0x0004E96AUL + ix) > (s32)REG32(0x0004E786UL))
            goto compact;
        for (e2 = 1; e2 <= 5; e2++) {
            u16 next, limit;

            i = (s16)(e2 - 1);
            if (REG8(0x0004E690UL + (u32)(s32)i) == 0x01)
                goto compact;
            if (REG8(0x0004E690UL + (u32)(s32)i) != 0)
                continue;
            REG8(0x0004E690UL + (u32)(s32)i) = 0x61;
            REG32(0x0004E96AUL
                  + (u32)(s32)(s16)(u16)((u16)(REG16(0x0004EB04UL) << 2))) =
                0xFFFFFFFFUL;

            /* Past the last block, both arrays get a used-up entry so the
             * next pass stops looking. */
            next = (u16)(REG16(0x0004EB04UL) + 1);
            limit = REG16(0x0004EB02UL);
            REG16(0x0004EB04UL) = next;
            if ((s16)next > (s16)limit) {
                const u32 k = (u32)(s32)(s16)(u16)((u16)(next << 2));
                REG32(0x0004E7DAUL + k) = 0xFFFFFFFFUL;
                REG32(0x0004E96AUL + k) = 0xFFFFFFFFUL;
            }
            goto shrink;
        }
    }

compact:
    /* Take the commands off H'04E690 and put the non-empty ones back
     * packed from the front. H'04E68F + E0 with E0 starting at one IS
     * H'04E690 -- the base is written one low so the counter can be
     * one-based, which is how every loop in this block is written. */
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        held[i] = REG8(0x0004E690UL + (u32)(s32)i);
        REG8(0x0004E690UL + (u32)(s32)i) = 0x00;
    }
    e0 = 1;
    for (e2 = e0; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (held[i] == 0)
            continue;
        REG8(0x0004E68FUL + (u32)(s32)e0) = held[i];
        e0++;
    }

    /* Past 30000 the step is out of range and only the record is written.
     * Note this is the TRUNCATING conversion; the same test at the end of
     * the pass rounds. */
    if ((s16)(u16)fp_to_int(l00) >= 0x7530)
        goto record;

    l00 = fp_divide(l00, 0x41200000UL);
    l04 = fp_divide(l04, 0x41200000UL);
    REG32(0x0004E76EUL) = l00;
    REG32(0x0004E772UL) = l04;

    if (r3 != 0)
        goto second;

    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x0A) {
            r3 = 1;
            continue;
        }
        if (REG8(0x0004E690UL + (u32)(s32)i) != 0)
            l0A = 0x0001;
    }
    if (l0A != 0)
        r3 = 0;
    goto record;

second:
    l0A = 0;
    for (e2 = 1; e2 <= 5; e2++)
        if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) != 0)
            r3 = 0;
    if (r3 != 0)
        goto record;

    {
        const u32 ix = rec_ix(page, (u16)r0);
        REG32(0x00041F1CUL + ix) = l00;
        REG32(0x00044E08UL + ix) = l04;
    }
    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004ABE3UL + lane_ix((u16)(e2 - 1), (u16)r0)) = 0x00;
    REG8(0x0004ABE3UL + (u32)(s32)r0) = 0x0A;
    r0++;

record:
    REG16(0x0004E78AUL) = 0;
    r3 = 0;
    l0A = 0;
    {
        const u32 ix = rec_ix(page, (u16)r0);
        REG32(0x00041F1CUL + ix) = l00;
        REG32(0x00044E08UL + ix) = l04;
    }
    l1C = 0;
    l10 = 0;
    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004ABE3UL + lane_ix((u16)(e2 - 1), (u16)r0)) = 0x00;

    if (REG8(0x0004E690UL) == 0)
        goto tail;

    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x0A)
            continue;
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x01)
            continue;
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x63) {
            l10 = 0x0001;
            REG16(0x0004E75CUL) = 0x0001;
            break;
        }
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x0B) {
            l10 = 0x0001;
            REG16(0x0004E75CUL) = 0x0001;
            break;
        }
        if (REG8(0x0004E690UL + (u32)(s32)i) != 0)
            l1C = 0x0001;
    }

    if (l1C == 0)
        goto plain;

    r0++;
    {
        const u32 ix = rec_ix(page, (u16)r0);
        REG32(0x00041F1CUL + ix) = l00;
        REG32(0x00044E08UL + ix) = l04;
    }
    l1A = 0;
    e0 = 1;
    e3 = 1;
    for (e2 = e0; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0)
            goto at_zero;
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x0A) {
            REG8(0x0004A027UL + lane_ix((u16)e0, (u16)r0)) = 0x0A;
            l1A = 0x0001;
            e0++;
        }
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x01) {
            REG8(0x0004A027UL + lane_ix((u16)e0, (u16)r0)) = 0x01;
            e0++;
            if (l10 != 0)
                continue;
        }
        REG8(0x0004A028UL + lane_ix((u16)e3, (u16)r0)) =
            REG8(0x0004E690UL + (u32)(s32)i);
        e3++;
    }
    goto tail;

at_zero:
    e0 = e2;
    if (l1A == 0) {
        REG8(0x0004A028UL + lane_ix((u16)e0, (u16)r0)) = 0x0A;
        e0++;
    }
    REG8(0x0004A028UL + lane_ix((u16)e0, (u16)r0)) = 0x62;
    goto tail;

plain:
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        REG8(0x0004ABE3UL + lane_ix((u16)i, (u16)r0)) =
            REG8(0x0004E690UL + (u32)(s32)i);
    }

tail:
    REG16(0x0004E78AUL) = 0;
    if (REG16(0x0004E77EUL) == 0x0001
        && (s16)(u16)fp_round_to_int(l00) < 0x7530)
        REG16(0x0004E77EUL) = 0;
    r0++;
    for (e2 = 1; e2 <= 5; e2++)
        if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) == 0x63)
            goto finish;
    goto loop;

finish:
    REG32(0x0005EDCAUL) = 0x00000001UL;
    REG16(0x0004E69AUL) = (u16)(r0 - 1);
}

/* ---- H'22DE5C: walk the path, driving the carriage -------------------
 *
 * Two nested loops around H'22A9A2, which reads the step the cursor at
 * H'05EDCA is on and hands back its x and y. H'04E690 carries the step's
 * commands; H'04E695 carries the ones held over to the pass after.
 *
 * The commands that matter here:
 *
 *   H'01  a stitch -- counted, not acted on
 *   H'02  move to the point just computed
 *   H'0A  end of the design
 *   H'0B  a jump: same as H'02, and it also stops the pass
 *   H'62  hand the frame to H'227294
 *   H'63  a stop: the point is taken and H'04E75C says start again
 *
 * The outer loop only ends through H'04E75A -- there is no other way out.
 */
void frame_command_run(void)
{
    u32 l00, l04, l08, l0C;
    /* H'22D3F8 is handed a pointer to three CONSECUTIVE words, so they
     * have to be one object rather than three locals. */
    u16 blk[3];
    s16 r1, e1, r3;
    s16 i, e0, e2;

    r3 = 1;
    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) = 0x00;
    blk[0] = 0;
    blk[1] = 0;
    l0C = 0;
    l08 = 0;
    l04 = 0;
    l00 = 0;
    blk[2] = 0x0001;
    REG32(0x0005ECECUL) = 0x46EA6000UL;
    REG32(0x0005ECF0UL) = 0x46EA6000UL;

loop_a:
    REG32(0x0005EDE6UL) = REG32(0x0005EDCAUL);
    REG32(0x0005EDEAUL) = REG32(0x0005EDCAUL);
    r1 = 0;
    e1 = 0;

loop_b:
    REG16(0x0004E756UL) = 0;
    REG16(0x0004E780UL) = 0;
    if (REG16(0x0004E75AUL) != 0)
        goto after;

    /* Past the end of the plan: say so and let H'22D3F8 deal with it. */
    if (!((s32)(s16)REG16(0x0004E69AUL) >= (s32)REG32(0x0005EDCAUL))) {
        REG16(0x0004E756UL) = 0x0001;
        goto after;
    }
    if (!((s32)REG32(0x0005EDCAUL) > 0))
        REG32(0x0005EDCAUL) = 0x00000001UL;

    step_cursor_read(0x0005EDCAUL, (u32)&l0C, (u32)&l08);

    /* A stop takes the point, flags the restart and gives the cursor back
     * one step, so the pass after this one lands on the same step. */
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E690UL + (u32)(s32)i) != 0x63)
            continue;
        l04 = fp_multiply(fp_multiply(l0C, REG32(0x0005EEB4UL)), 0x41200000UL);
        l00 = fp_multiply(fp_multiply(l08, REG32(0x0005EEB8UL)), 0x41200000UL);
        screen_rotate_pair((u32)&l04, (u32)&l00);
        REG16(0x0004E782UL) = (u16)fp_round_to_int(l04);
        REG16(0x0004E784UL) = (u16)fp_round_to_int(l00);
        REG16(0x0004E75CUL) = 0x0001;
        REG32(0x0005EDCAUL) = REG32(0x0005EDCAUL) - 1;
        goto after;
    }

    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E690UL + (u32)(s32)i) != 0x02
            && REG8(0x0004E690UL + (u32)(s32)i) != 0x0B)
            continue;
        l04 = fp_multiply(fp_multiply(l0C, REG32(0x0005EEB4UL)), 0x41200000UL);
        l00 = fp_multiply(fp_multiply(l08, REG32(0x0005EEB8UL)), 0x41200000UL);
        screen_rotate_pair((u32)&l04, (u32)&l00);
        REG16(0x0004E782UL) = (u16)fp_round_to_int(l04);
        REG16(0x0004E784UL) = (u16)fp_round_to_int(l00);
    }

    if (REG8(0x0004E690UL) == 0x01) {
        REG32(0x0005EDD6UL) = l0C;
        REG32(0x0005EDDAUL) = l08;
        for (e2 = 1; e2 <= 5; e2++)
            if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) == 0x0A)
                goto no_mark;
        REG16(0x0005EDD2UL) = 0x0001;
    }

no_mark:
    if (REG8(0x0004E690UL) == 0) {
        r1++;
        REG16(0x0005EDD2UL) = 0;
        goto loop_b;
    }

    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0)
            goto loop_b;
        if (REG8(0x0004E690UL + (u32)(s32)i) == 0x01) {
            e1++;
            continue;
        }
        /* Anything else, once stitches or empty steps have gone by, gives
         * the cursor back a step and lets the hub see it. */
        if ((s16)r1 > 0 || (s16)e1 > 0) {
            REG32(0x0005EDCAUL) = REG32(0x0005EDCAUL) - 1;
            goto after;
        }
        for (e0 = 1; e0 <= 5; e0++)
            REG8(0x0004E695UL + (u32)(s32)(s16)(e0 - 1)) =
                REG8(0x0004E690UL + (u32)(s32)(s16)(e0 - 1));
        goto stage2;
    }
    r1++;
    REG16(0x0005EDD2UL) = 0;
    goto loop_b;

after:
    {
        const s32 planned = (s32)(s16)REG16(0x0004E69AUL);
        u32 keep = REG32(0x0005EDCAUL);

        if (!(planned >= (s32)keep)) {
            keep = (u32)planned;
            REG32(0x0005EDCAUL) = keep;
        }
        REG32(0x0005EDEAUL) = REG32(0x0005EDE6UL);
        REG32(0x0005EDE6UL) = keep;
    }
    frame_hub((u32)&blk[0]);
    if (REG16(0x0004E756UL) != 0 && REG16(0x0004E780UL) != 0
        && REG16(0x0004E75CUL) == 0)
        goto restart;

stage2:
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E695UL + (u32)(s32)i) == 0x60)
            REG16(0x0004EB00UL) = 0x0001;
        if (REG8(0x0004E695UL + (u32)(s32)i) == 0x61)
            REG16(0x0004EB00UL) = 0;
    }
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E695UL + (u32)(s32)i) == 0x01)
            continue;
        if (REG8(0x0004E695UL + (u32)(s32)i) == 0)
            continue;
        goto have_work;
    }
    goto sweep;

have_work:
    /* The first pass never moves: R3 is set on the way in and cleared at
     * the bottom, so a frame that arrives here immediately does its
     * bookkeeping and comes round again. */
    if (r3 != 0)
        goto sweep;

    if (REG16(0x0005EDD2UL) != 0) {
        u32 t;
        REG16(0x0005EDD4UL) = 0x0001;
        REG32(0x0005EDD6UL) = fp_multiply(REG32(0x0005EDD6UL),
                                          REG32(0x0005EEB4UL));
        t = fp_multiply(REG32(0x0005EDDAUL), REG32(0x0005EEB8UL));
        REG16(0x0005ECF6UL) = 0;
        REG32(0x0005EDDAUL) = t;
        move_to_target(REG32(0x0005EDD6UL), t);
        REG16(0x0005EDD2UL) = 0;
    }

    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        if (REG8(0x0004E695UL + (u32)(s32)i) != 0x02)
            continue;
        if (REG16(0x0004E782UL) == REG16(0x0005EDEEUL)
            && REG16(0x0004E784UL) == REG16(0x0005EDF0UL))
            continue;
        REG16(0x0005EDD4UL) = 0x0001;
        l04 = fp_from_int((u32)(s32)(s16)REG16(0x0004E782UL));
        l00 = fp_from_int((u32)(s32)(s16)REG16(0x0004E784UL));
        for (e0 = 1; e0 <= 5; e0++)
            REG8(0x0004E68BUL + (u32)(s32)(s16)(e0 - 1)) = 0x00;
        move_run_steps(l04, l00);
    }

    for (e2 = 1; e2 <= 5; e2++)
        if (REG8(0x0004E695UL + (u32)(s32)(s16)(e2 - 1)) == 0x62)
            goto hand_over;

    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004E68BUL + (u32)(s32)(s16)(e2 - 1)) =
            REG8(0x0004E695UL + (u32)(s32)(s16)(e2 - 1));
    move_run_steps(l04, l00);
    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004E695UL + (u32)(s32)(s16)(e2 - 1)) = 0x00;
    goto sweep;

hand_over:
    frame_codes_handover();
    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004E695UL + (u32)(s32)(s16)(e2 - 1)) = 0x00;

sweep:
    r3 = 0;
    if (REG16(0x0004E75AUL) != 0)
        return;
    if (REG16(0x0004E75CUL) != 0)
        goto loop_a;

restart:
    step_cursor_rewind(0x0005EDCAUL);
    if (REG16(0x0004E75CUL) != 0)
        REG32(0x0005EDCAUL) = 0x00000001UL;
    else
        frame_path_plan();
    goto loop_a;
}

/* H'227294.  Hand the frame's five pending codes at H'04E695 over as words
 * at H'04E7BE + 2, + 4, ...: a zero code ends the list, and codes H'0A,
 * H'0B and H'60-H'63 are passed over without taking a slot. The original
 * stores each code sign-extended and then, if that came out negative, adds
 * H'100 -- which is the code zero-extended, so that is what is written. */
void frame_codes_handover(void)
{
    u16 slot = 1;
    s16 i;

    for (i = 1; i <= 5; i++) {
        const u8 code = REG8(0x0004E695UL + (u32)(s32)(s16)(i - 1));

        if (code == 0)
            return;
        if (code == 0x0A || code == 0x0B || code == 0x63 || code == 0x62
            || code == 0x60 || code == 0x61)
            continue;
        REG16(0x0004E7BEUL + (u32)(s32)(s16)(slot << 1)) = (u16)code;
        slot++;
    }
}

/* ---- H'21CD9A and H'21D58C: the frame's design source ------------------
 * Both pick where the frame reads the design from -- the working design at
 * H'03C7C8, the card page, the merge source or the sewing buffer -- into a
 * pointer and a running offset, by a selector at H'021FAC they build the
 * same way: 1 if the item has attribute bit 3, 2 for an item of kind 3, 3
 * if the slot's page is on the card. */

/* H'21CD9A.  The first source: pointer H'044E00, offset H'021FAE. The
 * design's length goes in as 100 / length at H'021FBA and the move count
 * H'FFFDB0 is kept at H'021FC3. An item of any kind but 0, 1 or 3 answers
 * H'FFFF (the decompiler nested that test so that only kind 1 went on;
 * the kind-0 case showed all three do). Selector 1 is the working design,
 * 2 the merge source at H'020406 (or the card window when H'020402 is
 * clear) with the move count dropped, 3 the sewing buffer, and none of
 * those the sewing buffer after the slot is seeked to. Answers 0. */
u16 frame_source_select(void)
{
    u8 kind;

    REG32(0x00021FBAUL) = fp_divide(0x42C80000UL,
                                    fp_from_uint(REG32(0x00028F40UL)));
    REG8(0x00021FACUL) = 0;
    REG8(0x00021FC3UL) = REG8(0xFFFDB0UL);
    kind = REG8(0x000201DFUL + item_base());
    if (kind != 0x01 && kind != 0x00 && kind != 0x03)
        return 0xFFFF;
    if (item_attr3_query() != 0)
        REG8(0x00021FACUL) = 1;
    if (REG8(0x000201DFUL + item_base()) == 0x03)
        REG8(0x00021FACUL) = 2;
    if (card_page_locate(REG8(0x000201DCUL + item_base()), 0x00) != 0)
        REG8(0x00021FACUL) = 3;
    switch (REG8(0x00021FACUL)) {
    case 0x01:
        REG32(0x00044E00UL) = 0x0003C7C8UL;
        REG32(0x00021FAEUL) = 0;
        REG8(0x00028E8EUL) &= (u8)~0x04;
        break;
    case 0x02:
        REG8(0x00021FC3UL) = 0;
        REG32(0x00044E00UL) = REG8(0x00020402UL) != 0 ? REG32(0x00020406UL)
                                                      : 0x00250000UL;
        REG32(0x00021FAEUL) = 0;
        break;
    case 0x03:
        REG32(0x00044E00UL) = 0x00028F48UL;
        REG32(0x00021FAEUL) = 0;
        REG8(0x00028E8EUL) &= (u8)~0x04;
        break;
    default:
        REG32(0x00044E00UL) = 0x00028F48UL;
        REG32(0x00021FAEUL) = 0;
        (void)slot_load_seek(REG8(0x000201DCUL + item_base()),
                             REG8(0x000201DDUL + item_base()));
        REG8(0x00028E8EUL) &= (u8)~0x04;
        break;
    }
    return 0;
}

/* One record scale as a factor: below H'32 it is 1.0, otherwise
 * scale * 2 / 100. */
static u32 scale_factor(u8 v)
{
    if (v < 0x32)
        return 0x3F800000UL;
    return fp_divide(fp_multiply(fp_from_uint(v), 0x40000000UL), 0x42C80000UL);
}

/* H'21D58C.  The second source: pointer H'044E04, offset H'021FB2. The
 * two record scales as factors, their product times the design's length,
 * and 100 divided by that at H'021FBE; H'021FC2 cleared. The selector is
 * built the same way (the page located in mode 9) and only 2 differs:
 * the merge source at H'02040A, or the sewing buffer when H'020402 is
 * clear; every other value is the sewing buffer. */
void frame_scale_setup(void)
{
    const u32 rec = 0x0002001CUL + ((u32)REG8(0x00020422UL) << 4);
    const u32 xs = scale_factor(REG8(rec));
    const u32 ys = scale_factor(REG8(rec + 1));
    u32 prod;

    prod = fp_multiply(fp_multiply(xs, ys), fp_from_uint(REG32(0x00028F40UL)));
    REG32(0x00021FBEUL) = fp_divide(0x42C80000UL, prod);
    REG8(0x00021FC2UL) = 0;
    if (item_attr3_query() != 0)
        REG8(0x00021FACUL) = 1;
    if (REG8(0x000201DFUL + item_base()) == 0x03)
        REG8(0x00021FACUL) = 2;
    if (card_page_locate(REG8(0x000201DCUL + item_base()), 0x09) != 0)
        REG8(0x00021FACUL) = 3;
    if (REG8(0x00021FACUL) == 0x02)
        REG32(0x00044E04UL) = REG8(0x00020402UL) != 0 ? REG32(0x0002040AUL)
                                                      : 0x00028F48UL;
    else
        REG32(0x00044E04UL) = 0x00028F48UL;
    REG32(0x00021FB2UL) = 0;
}
