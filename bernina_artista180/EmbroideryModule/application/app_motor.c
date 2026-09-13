/* The two ITU stepper interrupt handlers, rebuilt in C -- what actually
 * moves the hoop.
 *
 *   H'211894   ITU channel 3 compare match, port A, the X phases
 *   H'2119B4   ITU channel 4 compare match, port B, the Y phases
 *
 * These were the last stubs in the application. The entry table at H'200000
 * names them in slots 36 and 40, and until now those slots pointed at
 * two-byte RTE stubs -- so a merged image ran with no motor timing at all.
 *
 * Like the SCI handlers, each is a thin interrupt_handler wrapper round an
 * ordinary function, because the comparison harness cannot call something
 * that returns by RTE.
 *
 * The rest of the motion engine is below them in this file: the phase
 * generation, the acceleration profile, the home switches and the hoop
 * identification. The only thing still reached at its original address is
 * H'211AD4, from motion_reset. The profile's arithmetic goes through the
 * reconstructed floating-point runtime in app_float.c rather than the
 * original's.
 *
 * WHAT ONE INTERRUPT DOES
 * The first thing, before anything else, is to put the next phase pattern on
 * the port: H'FFFDC8 for X, H'FFFDC9 for Y. Those shadow bytes are what the
 * per-pass routines below leave behind, so the pattern for step n is written
 * at the start of interrupt n and computed during it, which is what keeps the
 * phase timing even.
 *
 * H'028E8E is the motion control byte -- the same one receive command E
 * writes -- and its two low bits are read every interrupt:
 *
 *   bit 0   STOP NOW. Both axes are forced idle, both timers stopped and
 *           both status flags cleared, from whichever handler saw it first.
 *           That is why command E halts the machine on the spot.
 *   bit 1   RAMP. While an axis is in state 3 the step interval is walked
 *           down -- fast above H'CA, slowly above H'16, and at H'16 the bit
 *           clears itself and the ramp is over.
 *
 * The two handlers are mirror images. They differ in which port and shadow
 * they drive, which busy count and interval they read, which per-pass
 * routines they call, and the order they stop the two axes in -- each stops
 * its own first.
 */

#include "app_native.h"

#define MOTION      0x00028E8EUL        /* the control byte, bits 0 and 1 */
#define BUSY_X      0xFFFED2UL
#define BUSY_Y      0xFFFED3UL
#define IVAL_X      0xFFFDD8UL          /* step interval, X */
#define IVAL_Y      0xFFFDDAUL          /* step interval, Y */
#define RAMP_COUNT  0xFFFD4EUL

/* Stop one axis: force its busy count to 1, stop its timer, run its own
 * wind-down routine and clear its compare-match flags. */
static void stop_x(void)
{
    REG8(BUSY_X) = 0x01;
    TSTR = (u8)(TSTR & (u8)~0x08);
    motor_down_x();
    TSR3 = (u8)(TSR3 & 0xF8);
}

static void stop_y(void)
{
    REG8(BUSY_Y) = 0x01;
    TSTR = (u8)(TSTR & (u8)~0x10);
    motor_down_y();
    TSR4 = (u8)(TSR4 & 0xF8);
}

/* The ramp. `interval` is the axis's own -- X's handler watches H'FFFDD8 and
 * Y's watches H'FFFDDA -- but the step is applied to BOTH intervals, so the
 * two axes stay in step with each other however the ramp is entered.
 *
 * H'CA and H'16 are the two thresholds; H'C8 and H'14 the two step sizes.
 * Below H'16 the ramp bit clears itself and nothing further changes. */
static void ramp(u32 interval)
{
    const u16 v = REG16(interval);

    if (v > 0x00CA) {
        REG16(RAMP_COUNT) += 0x000A;
        REG16(IVAL_X) -= 0x00C8;
        REG16(IVAL_Y) -= 0x00C8;
    } else if (v > 0x0016) {
        REG16(RAMP_COUNT) += 1;
        REG16(IVAL_X) -= 0x0014;
        REG16(IVAL_Y) -= 0x0014;
    } else {
        REG8(MOTION) &= (u8)~0x02;
    }
}

/* ---- H'211894: the X axis ---------------------------------------------- */
void isr_itu3_body(void)
{
    u8 flags;

    PADR = REG8(0xFFFDC8UL);            /* the phase pattern for this step */

    if (REG8(0xFFFD43UL) == 0x01)
        motor_home_x();
    if (REG8(0xFFFD46UL) == 0x01)
        motor_count_x();
    motor_profile_x();                   /* work out the next pattern */

    flags = REG8(MOTION);

    if (flags & 0x01) {                 /* stop now, this axis first */
        REG8(MOTION) &= (u8)~0x01;
        stop_x();
        stop_y();
        return;
    }

    if (flags & 0x02) {
        REG8(0xFFFD4AUL) = 0x01;
        if (REG8(BUSY_X) == 0x03)
            ramp(IVAL_X);
    }

    if (REG8(BUSY_X) != 0x01)
        motor_next_x();               /* another step to take */

    TSR3 = (u8)(TSR3 & 0xF8);
}

/* ---- H'2119B4: the Y axis ---------------------------------------------- */
void isr_itu4_body(void)
{
    u8 flags;

    PBDR = REG8(0xFFFDC9UL);

    if (REG8(0xFFFD45UL) == 0x01)
        motor_hoop_id();
    if (REG8(0xFFFD44UL) == 0x01)
        motor_home_y();
    motor_profile_y();

    flags = REG8(MOTION);

    if (flags & 0x01) {                 /* stop now, this axis first */
        REG8(MOTION) &= (u8)~0x01;
        stop_y();
        stop_x();
        return;
    }

    if (flags & 0x02) {
        REG8(0xFFFD4AUL) = 0x01;
        if (REG8(BUSY_Y) == 0x03)
            ramp(IVAL_Y);
    }

    if (REG8(BUSY_Y) != 0x01)
        motor_next_y();

    TSR4 = (u8)(TSR4 & 0xF8);
}

void isr_36(void) __attribute__((interrupt_handler));
void isr_36(void) { isr_itu3_body(); }

void isr_40(void) __attribute__((interrupt_handler));
void isr_40(void) { isr_itu4_body(); }

/* ======================================================================
 * The rest of the motion engine
 *
 * Everything the two handlers above call. The axes are mirror images, so
 * each pair is one helper with the axis's addresses passed in; where the
 * two genuinely differ -- and they do, in the homing and hoop detection --
 * they are written out separately.
 * ====================================================================== */

/* H'212C3C / H'212C58. Wind an axis down: if the phase pattern has no drive
 * bits left (nothing in H'1E), put H'0C on the port to hold the motor. */
static void wind_down(u32 shadow, int is_x)
{
    if ((REG8(shadow) & 0x1E) == 0) {
        const u8 v = (u8)(REG8(shadow) | 0x0C);
        if (is_x) PADR = v; else PBDR = v;
    }
}

/* H'2128AC / H'212906. Work out the next phase pattern.
 *
 * The direction comes from H'FFFF00 -- bit 0 for X, bit 1 for Y, tested with
 * BLD straight into the carry. Set counts the index up, clear counts it
 * down, and the index wraps in three bits into one of two eight-entry
 * tables in the prologue:
 *
 *     H'20021A   00 07 01 39 21 26 20 18     forward
 *     H'200222   00 06 01 19 21 27 20 38     reverse
 *
 * Those are the stepper's phase patterns. prologue.S calls the block they
 * sit in "descriptor words", which is wrong -- they are the motor drive.
 */
static void next_step(u32 index, u32 shadow, u8 dir_bit)
{
    u8 i = REG8(index);

    if (REG8(0xFFFF00UL) & dir_bit) {
        i = (u8)((i + 1) & 0x07);
        REG8(index)  = i;
        REG8(shadow) = REG8(0x0020021AUL + i);
    } else {
        i = (u8)((i - 1) & 0x07);
        REG8(index)  = i;
        REG8(shadow) = REG8(0x00200222UL + i);
    }
}

/* H'212960 / H'212ACE. The acceleration profile, and the reason the machine
 * does not lose steps.
 *
 * The axis busy count doubles as a phase of the move:
 *
 *   2  accelerating -- walk the profile index up until it reaches the limit
 *      at H'FFFDDC, then reload it from H'FFFDCE and move to phase 3
 *   3  cruising -- count the remaining steps at H'FFFDD8 down, and when it
 *      reaches zero move to phase 4 and start the index moving again
 *   4  decelerating -- walk the index up to H'1E, then stop the timer, wind
 *      the axis down and finish
 *
 * The index then picks a word out of the thirty-entry table at H'200150 --
 * also in the prologue -- which is turned into a float, multiplied by a rate,
 * clamped to 65535.0 and truncated back into the timer's compare register.
 * That is the step interval, so the table is the speed curve. All four float
 * routines are the reconstructed ones in app_float.c.
 *
 * H'FFFD47 short-circuits the whole thing with a fixed interval of H'FB00,
 * which is what the homing moves use; H'FFFD48 picks the second rate.
 */
static void profile(u32 busy, u32 index, u32 limit, u32 reload, u32 interval,
                    u8 tstr_bit, u32 rate1, u32 rate2, int is_x)
{
    const u8 phase = REG8(busy);

    if (phase == 0x02) {
        if (REG8(index) == REG8(limit)) {
            REG8(index) = REG8(reload);
            REG8(busy)++;
        } else {
            REG8(index)++;
        }
    } else if (phase == 0x03) {
        if (REG16(interval) == 0) {
            REG8(busy)++;
            REG8(index)++;
        } else {
            REG16(interval)--;
        }
    } else if (phase == 0x04) {
        if (REG8(index) == 0x1E) {
            REG8(busy) = 0x01;
            TSTR = (u8)(TSTR & (u8)~tstr_bit);
            if (is_x) wind_down(0xFFFDC8UL, 1); else wind_down(0xFFFDC9UL, 0);
            return;
        }
        REG8(index)++;
    }

    if (REG8(0xFFFD47UL) == 0x01) {
        if (is_x) GRA3 = 0xFB00; else GRA4 = 0xFB00;
        return;
    }

    {
        const u32 rate = (REG8(0xFFFD48UL) == 0x01) ? REG32(rate1)
                                                    : REG32(rate2);
        u32 v = fp_multiply(
                    fp_from_uint((u32)REG16(0x00200150UL
                                          + (u32)(u16)(REG8(index) * 2))),
                    rate);

        REG32(0xFFFDDEUL) = v;
        if ((s32)v > (s32)0x477FFF00UL) {       /* 65535.0f */
            v = 0x477FFF00UL;
            REG32(0xFFFDDEUL) = v;
        }
        if (is_x) GRA3 = (u16)fp_to_int(v); else GRA4 = (u16)fp_to_int(v);
    }
}

void motor_profile_x(void) { profile(BUSY_X, 0xFFFDCCUL, 0xFFFDDCUL,
                                     0xFFFDCEUL, IVAL_X, 0x08,
                                     0xFFFD68UL, 0xFFFDD0UL, 1); }
void motor_profile_y(void) { profile(BUSY_Y, 0xFFFDCDUL, 0xFFFDDDUL,
                                     0xFFFDCFUL, IVAL_Y, 0x10,
                                     0xFFFD6CUL, 0xFFFDD4UL, 0); }
void motor_next_x(void)    { next_step(0xFFFDCAUL, 0xFFFDC8UL, 0x01); }
void motor_next_y(void)    { next_step(0xFFFDCBUL, 0xFFFDC9UL, 0x02); }
void motor_down_x(void)    { wind_down(0xFFFDC8UL, 1); }
void motor_down_y(void)    { wind_down(0xFFFDC9UL, 0); }

/* H'213A36. The X home switch: P8DR bit 0 going low means the carriage has
 * reached the stop, so jump the axis to phase 4 and drop the request. */
void motor_home_x(void)
{
    if ((P8DR & 0x01) == 0) {
        REG8(BUSY_X)      = 0x04;
        REG8(0xFFFD43UL)  = 0x00;
    }
}

/* H'213A54. The same switch counted rather than acted on -- H'FFFD60 is how
 * far past the stop the carriage has gone. */
void motor_count_x(void)
{
    if ((P8DR & 0x01) == 0)
        REG16(0xFFFD60UL)++;
}

/* H'213A74. The Y home switch, P8DR bit 1, is debounced rather than trusted:
 * H'FFFED6 counts while the switch reads low and is reset the moment it does
 * not, so only H'B4 consecutive readings count as home. */
void motor_home_y(void)
{
    const u8 sw = (u8)(P8DR & 0x02);

    if (sw == 0)
        REG8(0xFFFED6UL)++;
    if (sw != 0)
        REG8(0xFFFED6UL) = 0x00;

    if (REG8(0xFFFED6UL) == 0xB4) {
        REG8(BUSY_Y)     = 0x04;
        REG8(0xFFFD44UL) = 0x00;
    }
}

/* H'213AB6. HOW THE MACHINE WORKS OUT WHICH HOOP IS FITTED.
 *
 * Driven from the Y stepper interrupt during a homing move, it samples the
 * same P8DR bit 1 at three fixed points along the travel -- step H'5A, H'10E
 * and H'1C2 -- and puts each reading into a bit of H'FFFED6. The switch is
 * closed at a position that depends on the hoop's own tab, so the three
 * readings come out as a code.
 *
 * That code is exactly what ready_sequence's step 6 turns into hoop bounds:
 * H'07, H'05, H'03, H'01 and "no hoop". A low reading sets its bit and a
 * high one clears it, so an absent hoop reads as all three set.
 *
 * H'FFFDE2 is the pass flag: zero means "waiting for the switch to close and
 * start the measurement", one means "measuring". Until it closes, H'FFFD62
 * just counts.
 */
void motor_hoop_id(void)
{
    const u8 sw = (u8)(P8DR & 0x02);

    if (REG8(0xFFFDE2UL) == 0x00) {
        if (sw == 0) {
            REG16(0xFFFD62UL)++;                /* not started yet */
            return;
        }
        REG8(0xFFFDE2UL)++;
        REG8(0xFFFED6UL)   = 0x00;
        REG16(0x00020884UL) = 0;
        return;
    }

    if (REG8(0xFFFDE2UL) != 0x01)
        return;

    REG16(0x00020884UL)++;

    if (REG16(0x00020884UL) == 0x005A) {
        if (sw == 0) REG8(0xFFFED6UL) |= 0x01;
        else         REG8(0xFFFED6UL) &= (u8)~0x01;
    }
    if (REG16(0x00020884UL) == 0x010E) {
        if (sw == 0) REG8(0xFFFED6UL) |= 0x02;
        else         REG8(0xFFFED6UL) &= (u8)~0x02;
    }
    if (REG16(0x00020884UL) == 0x01C2) {
        if (sw == 0) REG8(0xFFFED6UL) |= 0x04;
        else         REG8(0xFFFED6UL) &= (u8)~0x04;
        REG8(0xFFFD45UL) = 0x00;                /* the measurement is done */
        REG8(0xFFFDE2UL) = 0x00;
    }
}

/* H'21187C. Put both axes back to idle before a move is loaded. */
void motion_reset(void)
{
    REG8(BUSY_X) = 0x00;
    REG8(BUSY_Y) = 0x00;
    motion_plan();
}

/* H'212836. Start the move that has been loaded.
 *
 * Each axis gets its held phase pattern put on the port if it has any steps
 * at all, and is then started properly only if it has MORE THAN ONE --
 * a single step is not worth spinning a timer up for, so that axis is wound
 * down instead. H'FFFD58 and H'FFFD5A are the two step counts, and both
 * comparisons are signed.
 */
void motion_start(void)
{
    if ((s16)REG16(0xFFFD58UL) > 0)
        PADR = REG8(0xFFFDC8UL);
    if ((s16)REG16(0xFFFD5AUL) > 0)
        PBDR = REG8(0xFFFDC9UL);

    if ((s16)REG16(0xFFFD58UL) > (s16)0x0001) {
        TSTR |= 0x08;
        motor_profile_x();
        if (REG8(BUSY_X) != 0x01)
            motor_next_x();
    } else {
        motor_down_x();
    }

    if ((s16)REG16(0xFFFD5AUL) > (s16)0x0001) {
        TSTR |= 0x10;
        motor_profile_y();
        if (REG8(BUSY_Y) != 0x01)
            motor_next_y();
    } else {
        motor_down_y();
    }
}

/* ---- H'211AD4: plan the next move ---------------------------------------
 *
 * The last thing the motion engine still reached at its own address, and the
 * routine motion_reset exists to call. It turns "the frame is at X,Y and
 * wants to be at U,V" into a direction, a step count and a speed profile for
 * each axis, and then hands both to motor_next_x and motor_next_y.
 *
 * DIRECTION AND DISTANCE. H'FFFD50/52 are where the frame wants to be and
 * H'FFFD54/56 where it is; the difference goes to H'FFFD58/5A as an unsigned
 * count and the sign to two bits of H'FFFF00. The X bit is set for a
 * positive move and the Y bit for a negative one -- the axes are wired
 * opposite ways round, which is the same asymmetry stitch_step shows. The
 * "where it is" pair is then updated, so the routine is destructive and can
 * only be run once per move.
 *
 * THE TWO RATIOS at H'FFFDD0 and H'FFFDD4 are the axes' relative speeds, as
 * floats: the longer axis gets 1.0 and the shorter one gets long/short, so
 * the two finish together. Three things can override that back to 1.0 -- a
 * clear H'FFFD42, a ratio above the float limit at H'0205AA, or a ratio
 * above 3.0 on a move longer than 256 steps in either axis. A stitch-mode
 * move (H'0203D8 set) with H'FFFEE4 at 4 forces both to 2.0 instead.
 *
 * THE PROFILE is a 140-entry jump table per axis, one entry per step count,
 * collapsing to sixteen distinct rows -- and the rows are a plain
 * acceleration table. The longer the move, the more ramp steps it is given
 * (H'FFFDDC), the earlier it starts slowing (H'FFFDD8, the count less a
 * bias), and the shorter its top interval (H'FFFDCE, which counts DOWN from
 * H'17 to H'08 as the move gets longer). The two ends are special: one or
 * two steps do not ramp at all, and two to seven steps run at an interval
 * taken from H'FFFD59 rather than a constant.
 *
 * Both tables are identical in shape, so they are one table here, read twice
 * -- the original writes the two axes out separately, arm for arm.
 *
 * The interval bytes are indices into the speed table at H'200150, which is
 * where the two timer compare registers finally get their values.
 */

/* One row of the acceleration table. `kind` says which of the four shapes
 * the arm has, because the first two do not write every field. */
struct step_profile {
    u16 upto;       /* the largest step count this row covers */
    u8  kind;       /* 0 no ramp, 1 crawl, 2 flat, 3 ramped */
    u8  ramp;       /* H'FFFDDC / H'FFFDDD */
    s16 bias;       /* added to the count for H'FFFDD8 / H'FFFDDA */
    u8  state;      /* H'FFFED2 / H'FFFED3 */
    u8  slow;       /* H'FFFDCC / H'FFFDCD */
    u8  fast;       /* H'FFFDCE / H'FFFDCF */
};

static const struct step_profile step_table[] = {
    {   1, 0, 0,   0, 0x01, 0x00, 0x00 },
    {   7, 1, 0,   0, 0x04, 0x00, 0x00 },
    {  13, 2, 0,  -8, 0x03, 0x17, 0x17 },
    {  17, 2, 0, -10, 0x03, 0x15, 0x15 },
    {  23, 3, 0, -13, 0x02, 0x00, 0x13 },
    {  27, 3, 1, -15, 0x02, 0x00, 0x12 },
    {  33, 3, 1, -16, 0x02, 0x00, 0x11 },
    {  39, 3, 1, -17, 0x02, 0x00, 0x10 },
    {  47, 3, 2, -19, 0x02, 0x00, 0x0F },
    {  55, 3, 2, -20, 0x02, 0x00, 0x0E },
    {  67, 3, 3, -22, 0x02, 0x00, 0x0D },
    {  79, 3, 4, -24, 0x02, 0x00, 0x0C },
    {  95, 3, 4, -25, 0x02, 0x00, 0x0B },
    { 115, 3, 5, -27, 0x02, 0x00, 0x0A },
    { 139, 3, 6, -29, 0x02, 0x00, 0x09 },
    {   0, 3, 7, -31, 0x02, 0x00, 0x08 },   /* H'8C and above */
};

/* One axis's worth: `count` is its step count, and the four addresses are
 * that axis's copies of the five state bytes. */
static void plan_axis(u16 count, u32 ramp, u32 slow_at, u32 state,
                      u32 slow, u32 fast, u32 seed)
{
    const struct step_profile *p = &step_table[15];
    int i;

    for (i = 0; i < 15; i++) {                  /* H'211D1E, bounded at H'8B */
        if (count <= step_table[i].upto) {
            p = &step_table[i];
            break;
        }
    }

    switch (p->kind) {
    case 0:                                     /* H'211F68 */
        REG16(slow_at) = 0;
        REG8(state)    = p->state;
        REG8(slow)     = 0x00;
        break;
    case 1:                                     /* H'211F84 */
        REG8(ramp)     = 0x00;
        REG16(slow_at) = 0;
        REG8(state)    = p->state;
        REG8(slow)     = (u8)(0x1F - REG8(seed));
        break;
    case 2:                                     /* H'211FB0 */
        REG8(ramp)     = 0x00;
        REG16(slow_at) = (u16)(count + (u16)p->bias);
        REG8(state)    = p->state;
        REG8(slow)     = p->slow;
        REG8(fast)     = p->slow;
        break;
    default:                                    /* H'212014 */
        REG8(ramp)     = p->ramp;
        REG16(slow_at) = (u16)(count + (u16)p->bias);
        REG8(state)    = p->state;
        REG8(slow)     = 0x00;
        REG8(fast)     = p->fast;
        break;
    }
}

/* The ratio one axis gets when it is the shorter of the two: long / short,
 * clamped by the float at H'0205AA and again at 3.0 on a long move. */
static u32 axis_ratio(u16 longer, u16 shorter)
{
    u32 r = fp_divide(fp_from_int((u32)(s32)(s16)longer),
                      fp_from_int((u32)(s32)(s16)shorter));

    if (!fp_le(r, REG32(0x000205AAUL)))          /* H'211BEE, BLE skips */
        r = 0x3F800000UL;
    return r;
}

void motion_plan(void)
{
    u16 dx, dy;

    REG16(0xFFFF86UL) = 0;
    REG16(0xFFFF96UL) = 0;
    REG16(0xFFFD4EUL) = 0;
    REG8(0xFFFD4AUL)  = 0;
    if (REG8(0x000203D8UL) != 0)
        stitch_plan();

    if ((s16)REG16(0xFFFD50UL) >= (s16)REG16(0xFFFD54UL)) {
        REG16(0xFFFD58UL) = (u16)(REG16(0xFFFD50UL) - REG16(0xFFFD54UL));
        REG8(0xFFFF00UL) |= 0x01;
    } else {
        REG16(0xFFFD58UL) = (u16)(REG16(0xFFFD54UL) - REG16(0xFFFD50UL));
        REG8(0xFFFF00UL) = (u8)(REG8(0xFFFF00UL) & (u8)~0x01);
    }
    if ((s16)REG16(0xFFFD52UL) >= (s16)REG16(0xFFFD56UL)) {
        REG16(0xFFFD5AUL) = (u16)(REG16(0xFFFD52UL) - REG16(0xFFFD56UL));
        REG8(0xFFFF00UL) = (u8)(REG8(0xFFFF00UL) & (u8)~0x02);
    } else {
        REG16(0xFFFD5AUL) = (u16)(REG16(0xFFFD56UL) - REG16(0xFFFD52UL));
        REG8(0xFFFF00UL) |= 0x02;
    }
    REG16(0xFFFD54UL) = REG16(0xFFFD50UL);
    REG16(0xFFFD56UL) = REG16(0xFFFD52UL);
    if (REG8(0x000203D8UL) != 0)
        stitch_direction_classify();

    dx = REG16(0xFFFD58UL);
    dy = REG16(0xFFFD5AUL);

    if (REG8(0xFFFD42UL) == 0) {                /* H'211CDA */
        REG32(0xFFFDD0UL) = 0x3F800000UL;
        REG32(0xFFFDD4UL) = 0x3F800000UL;
    } else if ((s16)dx > (s16)dy) {             /* H'211BA2 */
        REG32(0xFFFDD0UL) = 0x3F800000UL;
        if (dy != 0)
            REG32(0xFFFDD4UL) = axis_ratio(dx, dy);
        else if (!fp_le(REG32(0xFFFDD4UL), REG32(0x000205AAUL)))
            REG32(0xFFFDD4UL) = 0x3F800000UL;
        if ((s16)dy > 0x0100 || (s16)dx > 0x0100)
            if ((s32)REG32(0xFFFDD4UL) > (s32)0x40400000UL)
                REG32(0xFFFDD4UL) = 0x3F800000UL;
    } else {                                    /* H'211C3C */
        REG32(0xFFFDD4UL) = 0x3F800000UL;
        if (dx != 0)
            REG32(0xFFFDD0UL) = axis_ratio(dy, dx);
        else if (!fp_le(REG32(0xFFFDD0UL), REG32(0x000205AAUL)))
            REG32(0xFFFDD0UL) = 0x3F800000UL;
        if ((s16)dx > 0x0100 || (s16)dy > 0x0100)
            if ((s32)REG32(0xFFFDD0UL) > (s32)0x40400000UL)
                REG32(0xFFFDD0UL) = 0x3F800000UL;
    }

    if (REG8(0x000203D8UL) != 0 && REG8(0xFFFEE4UL) == 0x04) {
        REG32(0xFFFDD0UL) = 0x40000000UL;       /* 2.0f */
        REG32(0xFFFDD4UL) = 0x40000000UL;
    }

    plan_axis(REG16(0xFFFD58UL), 0xFFFDDCUL, 0xFFFDD8UL, 0xFFFED2UL,
              0xFFFDCCUL, 0xFFFDCEUL, 0xFFFD59UL);
    plan_axis(REG16(0xFFFD5AUL), 0xFFFDDDUL, 0xFFFDDAUL, 0xFFFED3UL,
              0xFFFDCDUL, 0xFFFDCFUL, 0xFFFD5BUL);

    REG16(0xFFFF88UL) =                         /* H'2127E0 */
        REG16(0x00200150UL + (u32)(s32)(s16)((u16)REG8(0xFFFDCCUL) << 1));
    REG16(0xFFFF98UL) =
        REG16(0x00200150UL + (u32)(s32)(s16)((u16)REG8(0xFFFDCDUL) << 1));

    if ((s16)REG16(0xFFFD58UL) > 0)
        motor_next_x();                         /* H'2128AC */
    if ((s16)REG16(0xFFFD5AUL) > 0)
        motor_next_y();                         /* H'212906 */
}

/* ---- H'2131DA: the stitch-mode planner --------------------------------
 *
 * Run from motion_plan when H'0203D8 (stitch mode) is set, before the
 * step counts are worked out. It looks ahead in the sewing buffer from the
 * position H'FFFD64, up to four stitches, to choose a speed for the move
 * about to start, then takes one stitch (or one command and its pair) off
 * the buffer into the target H'FFFD50/52, two steps per unit.
 *
 * THE LOOK-AHEAD. Plain pairs contribute the larger of |dx| and |dy| to a
 * running maximum. An H'80 command is dispatched on its code through the
 * first of two sixteen-key jump tables (indexed in reverse, the panel-arm
 * idiom): an odd code (a colour change) or H'80 sets H'FFFEE4 to 1 or 3 --
 * only if it is the first pair looked at -- and stops the look-ahead at the
 * top speed H'1FF; H'81 does the same with 2; a code the table does not
 * know does the same with 2 as well. An even code (a jump) runs the inner
 * look-ahead: its own pair and the run of jump pairs after it are summed,
 * a plain stitch after them is summed too and ends the run, and any other
 * command backs the run out. The sum against the two limits at
 * H'FFFD4B/4C (times ten) then picks: a short run raises the maximum to
 * the sum; a middling one, on the first pair, asks for state 5 and
 * clears or sets the flag H'020882; a long one, on the first pair, asks
 * for state 4 and doubles the maximum, otherwise pins the speed at H'1FF.
 * A run of more than two jumps is always "long". A run that met another
 * command floors the maximum at the lower limit. A jump pair anywhere but
 * the first position ends the look-ahead. Four plain stitches end it too.
 *
 * THE SPEED, when nothing pinned it, is the same curve sew_time_estimate
 * uses -- the seventy words at H'20018C over 100, then a line -- slewed
 * against the last speed H'020880 (which is clamped to 100 after).
 *
 * THE TAKE. One pair comes off the buffer: a plain pair moves the target
 * (x down by 2dx, y up by 2dy); an H'80 command goes through the second
 * table: H'81 backs the position up onto itself, H'80 skips the pair
 * after it, an odd code takes the pair after it as a stitch, an even code
 * takes its pair and then -- unless the look-ahead asked for state 5 --
 * every following jump pair and the first plain pair after them as one
 * move, stopping on any other command.
 *
 * One detail the look-ahead repeats four times over is the "larger
 * component" step, written once as bigger_component; the original inlines
 * it with NEG.B on each byte (so a byte of H'80 stays H'80 = -128, which
 * is what the C's (s8) negation does too). */

#define SEW     0x00028F48UL

static u16 bigger_component(u8 a, u8 b)
{
    s8 x = (s8)a, y = (s8)b;

    if (x < 0) x = (s8)(-x);
    if (y < 0) y = (s8)(-y);
    return (u16)(s16)(x > y ? x : y);
}

/* The curve speed for a component, as sew_time_estimate has it but through
 * the float library, the way this routine does it. */
static u16 curve_speed(u16 m)
{
    if (m <= 0x46)
        return (u16)fp_to_int(fp_divide(fp_from_uint(REG16(0x0020018CUL + (u32)m * 2)),
                                        0x42C80000UL));
    return (u16)fp_to_int(fp_divide(
        fp_add_sub(fp_multiply(fp_multiply(0x42800000UL, 0x40000000UL),
                               fp_from_uint((u16)(m - 0x46))),
                   fp_from_uint(REG16(0x00200218UL))),
        0x42C80000UL));
}

static void take_pair(u32 *at)
{
    const u8 a = REG8(SEW + *at), b = REG8(SEW + *at + 1);

    *at += 2;
    REG16(0xFFFD50UL) = (u16)(REG16(0xFFFD50UL) - (u16)((s16)(s8)a << 1));
    REG16(0xFFFD52UL) = (u16)(REG16(0xFFFD52UL) + (u16)((s16)(s8)b << 1));
}

void stitch_plan(void)
{
    const u16 lim_hi = (u16)(REG8(0xFFFD4CUL) * 10);
    const u16 lim_lo = (u16)(REG8(0xFFFD4BUL) * 10);
    u32 at = REG32(0xFFFD64UL);
    u16 largest = 0, speed;
    u8 n = 0;                   /* R2L: pairs looked at, two per pair */
    u8 seen_jump = 0;           /* f+12 */
    u8 stop = 0;                /* R2H reaching H'F0 ends the look-ahead */

    REG16(0x00020424UL) = 0;
    REG8(0xFFFEE4UL) = 0;
    while (n < 0xF0) {
        const u8 b0 = REG8(SEW + at);

        stop = 0;
        if (b0 != 0x80) {
            {
                const u16 m = bigger_component(b0, REG8(SEW + at + 1));

                at += 2;
                if (m > largest)
                    largest = m;
                if (n == 0)
                    REG8(0x00020882UL) = 0;
            }
        } else {
            const u8 code = REG8(SEW + at + 1);

            at += 1;                                    /* on the code */
            switch (code) {
            case 0x01: case 0x03: case 0x05: case 0x07: case 0x09:
            case 0x0B: case 0x0D: case 0x0F:
                if (n == 0)
                    REG8(0xFFFEE4UL) = 1;
                REG16(0x00020424UL) = 0x01FF;
                n = 0xF0;
                break;
            case 0x81:
                if (n == 0)
                    REG8(0xFFFEE4UL) = 2;
                REG16(0x00020424UL) = 0x01FF;
                n = 0xF0;
                break;
            case 0x80:
                if (n == 0)
                    REG8(0xFFFEE4UL) = 3;
                REG16(0x00020424UL) = 0x01FF;
                n = 0xF0;
                break;
            case 0x02: case 0x04: case 0x06: case 0x0A: case 0x0C: case 0x0E:
                if (seen_jump != 0) {
                    REG16(0x00020424UL) = 0x01FF;
                    n = 0xF0;
                    break;
                }
                {
                    u16 sum, run_sum, m;
                    u8 jumps = 1, other = 0, inner = 0;

                    at += 1;                            /* the jump's pair */
                    m = bigger_component(REG8(SEW + at), REG8(SEW + at + 1));
                    at += 2;
                    if (m > largest)
                        largest = m;
                    seen_jump = 1;
                    sum = m;
                    run_sum = m;
                    while (inner < 0xF0) {
                        const u8 c0 = REG8(SEW + at);

                        if (c0 == 0x80) {
                            const u8 c1 = REG8(SEW + at + 1);

                            at += 1;
                            if (c1 == 0x02 || c1 == 0x04 || c1 == 0x06
                                || c1 == 0x0A || c1 == 0x0C || c1 == 0x0E) {
                                at += 1;
                                jumps++;
                                m = bigger_component(REG8(SEW + at), REG8(SEW + at + 1));
                                at += 2;
                                if (m > largest)
                                    largest = m;
                                run_sum = (u16)(run_sum + m);
                            } else {
                                other = 1;
                                at += 3;
                                inner = 0xF0;
                                stop = 0xF0;
                            }
                        } else {
                            m = bigger_component(c0, REG8(SEW + at + 1));
                            at += 2;
                            if (m > largest)
                                largest = m;
                            sum = (u16)(sum + m);
                            run_sum = (u16)(run_sum + m);
                            inner = 0xF0;
                        }
                    }
                    if (jumps == 1) {
                        if (sum <= lim_lo && REG8(0x00020882UL) == 0) {
                            if (sum > largest)
                                largest = sum;
                        } else if (sum <= lim_hi || REG8(0x00020882UL) != 0) {
                            if (n == 0) {
                                REG8(0xFFFEE4UL) = 5;
                                REG8(0x00020882UL) = 0;
                            }
                        } else {
                            stop = 0xF0;
                            if (n == 0) {
                                REG8(0xFFFEE4UL) = 4;
                                if (sum > largest)
                                    largest = sum;
                                largest = (u16)(largest << 1);
                            } else {
                                REG16(0x00020424UL) = 0x01FF;
                            }
                        }
                    } else if (jumps == 2) {
                        if (run_sum <= lim_lo) {
                            if (run_sum > largest)
                                largest = run_sum;
                        } else if (run_sum <= lim_hi) {
                            if (n == 0) {
                                REG8(0xFFFEE4UL) = 5;
                                REG8(0x00020882UL) = 1;
                            }
                        } else {
                            stop = 0xF0;
                            if (n == 0) {
                                REG8(0xFFFEE4UL) = 4;
                                if (run_sum > largest)
                                    largest = run_sum;
                                largest = (u16)(largest << 1);
                            } else {
                                REG16(0x00020424UL) = 0x01FF;
                            }
                        }
                    } else {
                        stop = 0xF0;
                        if (n == 0) {
                            REG8(0xFFFEE4UL) = 4;
                            if (run_sum > largest)
                                largest = run_sum;
                            largest = (u16)(largest << 1);
                        } else {
                            REG16(0x00020424UL) = 0x01FF;
                        }
                    }
                    if (other != 0 && lim_lo > largest)
                        largest = lim_lo;
                    if (stop >= 0xF0)
                        n = 0xF0;
                }
                break;
            default:
                REG8(0xFFFEE4UL) = 2;
                REG16(0x00020424UL) = 0x01FF;
                n = 0xF0;
                break;
            }
        }
        if (n >= 0x05)
            n = 0xF0;
        n = (u8)(n + 2);
    }

    if (REG16(0x00020424UL) == 0)
        REG16(0x00020424UL) = curve_speed(largest);
    speed = REG16(0x00020424UL);
    if ((u16)(speed + 0x14) < REG16(0x00020880UL))
        REG16(0x00020424UL) = (u16)(REG16(0x00020880UL) - 0x14);
    REG16(0x00020880UL) = REG16(0x00020424UL);
    if (REG16(0x00020880UL) >= 0x64)
        REG16(0x00020880UL) = 0x64;

    at = REG32(0xFFFD64UL);
    {
        const u8 b0 = REG8(SEW + at), b1 = REG8(SEW + at + 1);

        at += 2;
        REG32(0xFFFD64UL) = at;
        if (b0 != 0x80) {
            REG16(0xFFFD50UL) = (u16)(REG16(0xFFFD50UL) - (u16)((s16)(s8)b0 << 1));
            REG16(0xFFFD52UL) = (u16)(REG16(0xFFFD52UL) + (u16)((s16)(s8)b1 << 1));
            return;
        }
        switch (b1) {
        case 0x81:
            REG32(0xFFFD64UL) = at - 2;
            break;
        case 0x80:
            REG32(0xFFFD64UL) = at + 2;
            break;
        case 0x01: case 0x03: case 0x05: case 0x07: case 0x09:
        case 0x0B: case 0x0D: case 0x0F:
            take_pair(&at);
            REG32(0xFFFD64UL) = at;
            break;
        case 0x02: case 0x04: case 0x06: case 0x0A: case 0x0C: case 0x0E:
            take_pair(&at);
            REG32(0xFFFD64UL) = at;
            if (REG8(0xFFFEE4UL) == 0x05)
                break;
            for (;;) {
                const u8 c0 = REG8(SEW + at), c1 = REG8(SEW + at + 1);

                at += 2;
                REG32(0xFFFD64UL) = at;
                if (c0 != 0x80) {
                    REG16(0xFFFD50UL) = (u16)(REG16(0xFFFD50UL) - (u16)((s16)(s8)c0 << 1));
                    REG16(0xFFFD52UL) = (u16)(REG16(0xFFFD52UL) + (u16)((s16)(s8)c1 << 1));
                    break;
                }
                if (c1 == 0x02 || c1 == 0x04 || c1 == 0x06 || c1 == 0x0A
                    || c1 == 0x0C || c1 == 0x0E) {
                    take_pair(&at);
                    REG32(0xFFFD64UL) = at;
                    continue;
                }
                REG32(0xFFFD64UL) = at - 2;
                break;
            }
            break;
        default:
            break;
        }
    }
}

/* ---- H'212C74: the stitch-mode direction classifier -------------------
 *
 * Run from motion_plan when H'0203D8 (stitch mode) is set, once the two
 * step counts and the direction bits are in. The move's angle is
 * atan(dy / dx) as a float, put into the quadrant the direction bits
 * H'FFFF00 bit 0 (x) and bit 1 (y) say -- both set: as it is, flag bit 4;
 * y only: less pi, flag bit 5; neither: plus pi, flag bit 6; x only:
 * negated, flag bit 7 -- the quadrant arithmetic through the double
 * runtime. The angle is then compared, as a double, against four
 * constants: between -15 and -45 degrees the counters H'02087E (to 2) and
 * H'02087C (to 3) step and, at their limits, flag bits 0 and 1; between
 * 135 and 165 degrees H'02087F and H'02087D do the same for bits 2 and 3.
 * Neither band and all four counters are cleared. The flags are the byte
 * H'020423, cleared on entry.
 *
 * WITH NO X STEPS THE ORIGINAL'S ANGLE IS GARBAGE: the atan is only taken
 * when H'FFFD58 is nonzero, and the slot it would have gone into is a
 * stack local the routine never initialises, so a pure-y move classifies
 * whatever the caller's frame left there. The C uses 0 for that angle. No
 * case has dx = 0 -- the two sides cannot agree on it -- and it is the
 * only path here that is transcribed rather than measured. */
void stitch_direction_classify(void)
{
    static const u32 PI[2]    = { 0x400921F9UL, 0xF01B866EUL };
    static const u32 M15[2]   = { 0xBFD0C154UL, 0xC985F06FUL };  /* -0.2618 */
    static const u32 M45[2]   = { 0xBFE921FFUL, 0x2E48E8A7UL };  /* -0.7854 */
    static const u32 P135[2]  = { 0x4002D97FUL, 0x62B6AE7DUL };  /*  2.3562 */
    static const u32 P165[2]  = { 0x400709D4UL, 0x95182A99UL };  /*  2.8798 */
    const u8 dir = REG8(0xFFFF00UL);
    u32 ang = 0, d[2];
    u8 hit = 0;

    REG8(0x00020423UL) = 0;
    if (REG16(0xFFFD58UL) != 0)
        ang = fp_atan_signed(fp_divide(fp_from_int((u32)(s32)(s16)REG16(0xFFFD5AUL)),
                                       fp_from_int((u32)(s32)(s16)REG16(0xFFFD58UL))));
    if ((dir & 0x01) && (dir & 0x02))
        REG8(0x00020423UL) |= 0x10;
    if (!(dir & 0x01) && (dir & 0x02)) {
        REG8(0x00020423UL) |= 0x20;
        d_from_float(d, ang);
        d_sub_copy(d, PI);
        ang = d_to_float(d);
    }
    if (!(dir & 0x01) && !(dir & 0x02)) {
        REG8(0x00020423UL) |= 0x40;
        d_from_float(d, ang);
        d_add_copy(d, PI);
        ang = d_to_float(d);
    }
    if ((dir & 0x01) && !(dir & 0x02)) {
        REG8(0x00020423UL) |= 0x80;
        if (ang & 0xFFFF0000UL)
            ang ^= 0x80000000UL;
    }

    d_from_float(d, ang);
    if (nat_dcmp_lt((u32)d, (u32)M15)) {
        d_from_float(d, ang);
        if (nat_dcmp_gt((u32)d, (u32)M45)) {
            if (REG8(0x0002087EUL) == 0x02)
                REG8(0x00020423UL) |= 0x01;
            if (REG8(0x0002087EUL) < 0x02)
                REG8(0x0002087EUL) = (u8)(REG8(0x0002087EUL) + 1);
            if (REG8(0x0002087CUL) == 0x03)
                REG8(0x00020423UL) |= 0x02;
            if (REG8(0x0002087CUL) < 0x03)
                REG8(0x0002087CUL) = (u8)(REG8(0x0002087CUL) + 1);
            hit = 1;
        }
    }
    d_from_float(d, ang);
    if (nat_dcmp_gt((u32)d, (u32)P135)) {
        d_from_float(d, ang);
        if (nat_dcmp_lt((u32)d, (u32)P165)) {
            if (REG8(0x0002087FUL) == 0x02)
                REG8(0x00020423UL) |= 0x04;
            if (REG8(0x0002087FUL) < 0x02)
                REG8(0x0002087FUL) = (u8)(REG8(0x0002087FUL) + 1);
            if (REG8(0x0002087DUL) == 0x03)
                REG8(0x00020423UL) |= 0x08;
            if (REG8(0x0002087DUL) < 0x03)
                REG8(0x0002087DUL) = (u8)(REG8(0x0002087DUL) + 1);
            hit = 1;
        }
    }
    if (!hit) {
        REG8(0x0002087DUL) = 0;
        REG8(0x0002087CUL) = 0;
        REG8(0x0002087FUL) = 0;
        REG8(0x0002087EUL) = 0;
    }
}
