/* The artista 180 application, rebuilt in C: the module's floating point,
 * and the geometry it works out.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

u32 f2u(float f) { f32bits b; b.f = f; return b.u; }
float u2f(u32 u) { f32bits b; b.u = u; return b.f; }

/* H'237450. Splits a float into a fraction in [H'0.5, 1) and a power of two,
 * the C library's frexp. The exponent is worked out a byte at a time and
 * comes back sign extended from eight bits. */
float float_frexp(float x, short *power)
{
    const u32 u = f2u(x);
    u16 hi;
    u8 e;

    if (u == 0) { *power = 0; return u2f(0); }

    hi = (u16)(u >> 16);
    e  = (u8)((u16)((u16)(hi << 1)) >> 8);
    e  = (u8)(e + 0x82);
    *power = (short)(signed char)e;

    return u2f((u & 0x0000FFFFUL)
               | ((u32)(u16)(((u16)(hi & 0x807F)) | 0x3F00) << 16));
}

/* H'237490. The whole part out into [ip] and the fraction back, the C
 * library's modf. Anything H'1E7 or bigger is all whole part. */
float float_modf(float x, float *ip)
{
    if ((long)(f2u(x) & 0x7FFFFFFFUL) >= (long)0x4B189680UL) {
        *ip = x;
        return u2f(0);
    }
    *ip = (float)(long)(int)x;
    return x - *ip;
}

/* H'237580. The arc tangent of the size of a number, by a rational fit.
 * Above one the argument is folded to (a-1)/(a+1) and a quarter pi added
 * back at the end. */
float float_atan_core(float x)
{
    float a = u2f(f2u(x) & 0x7FFFFFFFUL);
    float hi, t, n, d;

    if ((long)f2u(a) <= (long)0x3F800000UL) {
        if (f2u(a) == 0x3F800000UL) return 0.7853982f;
        hi = 0.0f;
    } else {
        hi = 0.7853982f;
        a = (a + -1.0f) / (a + 1.0f);
    }

    t = a * a;
    n = ((t * -0.010497842f + 0.3247416f) * t + 2.9960995f) * t + 3.640485f;
    d = (t + 4.209584f) * t + 3.6404853f;

    return hi + a * (n / d);
}

/* H'2372F2. The arc tangent proper: the size, and then the sign put back
 * unless the answer came out as a positive zero. */
float float_atan(float x)
{
    const float r = float_atan_core(x);

    if ((long)f2u(x) >= 0) return r;
    if ((u16)(f2u(r) >> 16) == 0) return r;
    return u2f(f2u(r) ^ 0x80000000UL);
}

/* H'2376A2. Sine and cosine share one routine: the argument is scaled by
 * two over pi, the whole quarter-turns taken off, and what is left run
 * through a five-term fit of sin(pi/2 x). [quad] is 0 for sine and 1 for
 * cosine, and a negative argument adds two more quarter turns.
 *
 * Above 65532 quarter-turns the reduction is done the long way, with two
 * calls to H'237490, because (float)(int) would have nothing left to say. */
float float_sincos(float x, u8 quad)
{
    u8 n = (u8)(quad + (((long)f2u(x) < 0) ? 0x02 : 0x00));
    float y = u2f(f2u(x) & 0x7FFFFFFFUL) * 0.63661975f;
    float f, t, p;

    if ((long)f2u(y) > (long)0x477FFC00UL) {
        float whole, quarters;

        f = float_modf(y, &whole);
        whole = whole + (float)(u32)n;
        float_modf(whole * 0.25f, &quarters);
        n = (u8)(int)(whole - quarters * 4.0f);
    } else {
        const int k = (int)y;

        f = y - (float)(u32)k;
        n = (u8)((u8)(n + (u8)k) & 0x03);
    }

    if (n & 0x01) f = 1.0f - f;
    if (n > 0x01) { if ((u16)(f2u(f) >> 16) != 0) f = u2f(f2u(f) ^ 0x80000000UL); }

    t = f * f;
    p = (((t * 0.00015148513f + -0.0046737664f) * t + 0.07968968f) * t
         + -0.6459637f) * t + 1.5707964f;

    return f * p;
}

/* H'23731C and H'237502. Sine, and cosine of the size -- cosine is even, so
 * dropping the sign first costs nothing. */
float float_sin(float x) { return float_sincos(x, 0x00); }

float float_cos(float x)
{
    return float_sincos(u2f(f2u(x) & 0x7FFFFFFFUL), 0x01);
}

/* H'23732C. The square root: a first guess out of the mantissa, one
 * Newton step, the exponent halved by adding to the top half of the float,
 * and one more step. Nought comes back as nought; anything below it sets
 * H'11EF70 to H'21 and comes back as the largest float there is. */
float float_sqrt(float x)
{
    short power;
    float m, e;

    if ((long)f2u(x) <= 0) {
        if (f2u(x) == 0) return u2f(0);
        REG16(0x0011EF70UL) = 0x0021;
        return 3.4028235e+38f;
    }

    m = float_frexp(x, &power);
    e = (m + 0.75787f) * 0.57155f;
    e = e + m / e;

    /* the exponent is read back as a single byte, halved as a signed byte,
     * and the result shifted into the top half of the float */
    if (power & 0x0001) {
        const short q = (short)((short)(signed char)(u8)(power - 1) / 2);

        e = e * 1.4142135f;
        e = u2f((f2u(e) & 0x0000FFFFUL)
                | ((u32)(u16)((u16)(f2u(e) >> 16) + (u16)(short)(q << 7))
                   << 16));
    } else {
        const short q = (short)((short)(signed char)(u8)power / 2);

        e = u2f((f2u(e) & 0x0000FFFFUL)
                | ((u32)(u16)((u16)(f2u(e) >> 16) + (u16)(short)(q << 7))
                   << 16));
    }

    return x / e + e * 0.25f;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its two callers are module_stitches_walk and pattern_half_extent, and both are unreachable. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23F424. Finds one pattern's header in the stream at H'1081B7 and copies
 * it into the H'15-byte record the caller hands over.
 *
 * The stream is a run of blocks, each three bytes of kind, count and size
 * followed by its data: kind H'01 is count * size bytes and kind H'02 is
 * eight. Anything else, or running past H'10F6E7, sets bit 1 of H'11A34D
 * and gives up. The step of H'0C between blocks is byte H'14 of the record,
 * which this routine sets to H'0F itself and nothing else touches.
 *
 * The index is decremented in the caller's own stack slot, a store the
 * reconstruction cannot make; the cases leave that address out. */
/* NOT PLACED. H'23F424 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 pattern_record_at(u8 *rec, u8 index)
{
    const u32 limit = 0x0010F6E7UL;
    u32 p = 0x001081B7UL;
    u8 i;

    rec[0x14] = 0x0F;
    if (index != 0) index = (u8)(index - 1);

    for (i = 0; i < index; i++) {
        const u8 kind = REG8(p);
        const u8 count = REG8(p + 1);
        const u8 size = REG8(p + 2);

        p += 3;
        p = (u32)(p + (u32)(long)(short)(u16)((u16)rec[0x14] - 3));

        if (kind == 0x01)      p = (u32)(p + (u32)(u16)((u16)count * (u16)size));
        else if (kind == 0x02) p = p + 8;
        else { REG8(0x0011A34DUL) |= 0x02; return 0x00; }

        if (p >= limit) { REG8(0x0011A34DUL) |= 0x02; return 0x00; }
    }

    REG32((u32)(unsigned long)(rec + 0x10)) = p;

    rec[0] = REG8(p);
    rec[1] = REG8(p + 1);
    rec[2] = REG8(p + 2);
    rec[3] = REG8(p + 3);
    rec[4] = REG8(p + 4);

    REG16((u32)(unsigned long)(rec + 0x06)) =
        (u16)(((u16)REG8(p + 5) << 8) | (u16)REG8(p + 6));
    REG16((u32)(unsigned long)(rec + 0x08)) =
        (u16)(((u16)REG8(p + 7) << 8) | (u16)REG8(p + 8));
    REG16((u32)(unsigned long)(rec + 0x0A)) =
        (u16)(((u16)REG8(p + 9) << 8) | (u16)REG8(p + 10));
    REG16((u32)(unsigned long)(rec + 0x0C)) =
        (u16)(((u16)REG8(p + 11) << 8) | (u16)REG8(p + 12));
    REG16((u32)(unsigned long)(rec + 0x0E)) =
        (u16)(((u16)REG8(p + 13) << 8) | (u16)REG8(p + 14));

    return 0x01;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is pattern_run_extent, which only module_fetch_step calls. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'240350. How far one pattern reaches from its own centre, along each
 * axis, once its own scale and rotation are applied.
 *
 * The pattern's header gives a width and a height in fifths of a
 * millimetre; H'1158EE and H'1158EF scale them (twice the byte, over a
 * hundred), H'1158F4 turns them (five degrees a step, minus a hundred and
 * eighty, into radians) and H'1158F3 says which way round.
 *
 * The four corners are worked out from the half-diagonal and the angle to
 * it, and the largest size along each axis is what comes back.
 *
 * When the scaled width is nought the angle to the corner is never worked
 * out and the ROM uses whatever the stack held; this starts it at nought,
 * and no case goes there. */
/* NOT PLACED. H'240350 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void pattern_half_extent(u16 *half_w, u16 *half_h, u8 slot)
{
    u8 rec[0x18];
    const u32 base = 0x001158FEUL + (u32)(long)(short)(u16)(0x0C * (u16)slot);
    const float sx = (float)(u32)REG8(base - 0x10) * 2.0f / 100.0f;
    const float sy = (float)(u32)REG8(base - 0x0F) * 2.0f / 100.0f;
    float hw, hh, angle, theta = 0.0f, r;
    float cx[4], cy[4];
    const u8 flip = REG8(base - 0x0B);
    short i;

    pattern_record_at(rec, slot);

    hw = (float)(long)(short)REG16((u32)(unsigned long)(rec + 0x0A)) / 5.0f;
    hh = (float)(long)(short)REG16((u32)(unsigned long)(rec + 0x0C)) / 5.0f;
    hw = hw * sx;
    hh = hh * sy;

    angle = ((float)(u32)REG8(0x001158F4UL) * 5.0f + -180.0f) * 0.017453277f;

    if (f2u(hw) != 0) theta = float_atan(hh / hw);

    r = float_sqrt(hh * hh + hw * hw) / 2.0f;

    {
        const float nr = ((u16)(f2u(r) >> 16) != 0)
                         ? u2f(f2u(r) ^ 0x80000000UL) : r;
        const float a  = theta - angle;
        const float b  = (((u16)(f2u(theta) >> 16) != 0)
                          ? u2f(f2u(theta) ^ 0x80000000UL) : theta) - angle;

        if (flip == 0) {
            cx[0] = float_cos(a) * r;   cy[0] = float_sin(a) * r;
            cx[1] = float_cos(b) * r;   cy[1] = float_sin(b) * r;
            cx[2] = nr * float_cos(a);  cy[2] = nr * float_sin(a);
            cx[3] = nr * float_cos(b);  cy[3] = nr * float_sin(b);
        } else {
            cx[0] = nr * float_cos(a);  cy[0] = float_sin(a) * r;
            cx[1] = nr * float_cos(b);  cy[1] = float_sin(b) * r;
            cx[2] = float_cos(a) * r;   cy[2] = nr * float_sin(a);
            cx[3] = float_cos(b) * r;   cy[3] = nr * float_sin(b);
        }
    }

    *half_w = (u16)(int)u2f(f2u(cx[0]) & 0x7FFFFFFFUL);
    *half_h = (u16)(int)u2f(f2u(cy[0]) & 0x7FFFFFFFUL);

    for (i = 1; i < 4; i++) {
        const u16 x = (u16)(int)u2f(f2u(cx[i]) & 0x7FFFFFFFUL);
        const u16 y = (u16)(int)u2f(f2u(cy[i]) & 0x7FFFFFFFUL);

        if ((short)*half_w < (short)x) *half_w = x;
        if ((short)*half_h < (short)y) *half_h = y;
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_fetch_step, which is unreachable and says so. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'240176. Every pattern in the run taken together, and the current slot's
 * centre moved to the middle of the box that holds them all. Each pattern is
 * asked for its own reach around the centre it is pinned to, and the centres
 * live sixteen bytes apart at H'119F72 and H'119F74. */
/* NOT PLACED. H'240176 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void pattern_run_extent(void)
{
    u16 hw = 0, hh = 0;
    short minx, maxx, miny, maxy;
    u8 i;

    pattern_half_extent(&hw, &hh, 0x01);

    minx = (short)(REG16(0x00119F72UL) - hw);
    maxx = (short)(REG16(0x00119F72UL) + hw);
    miny = (short)(REG16(0x00119F74UL) - hh);
    maxy = (short)(REG16(0x00119F74UL) + hh);

    for (i = 0; (short)(u16)REG8(0x0011A34CUL) > (short)(signed char)i; i++) {
        const u32 at = 0x00119F72UL
                     + (u32)(long)(short)((short)(signed char)i << 4);

        pattern_half_extent(&hw, &hh, (u8)(i + 1));

        if ((short)(REG16(at) - hw) < minx) minx = (short)(REG16(at) - hw);
        if ((short)(REG16(at) + hw) > maxx) maxx = (short)(REG16(at) + hw);
        if ((short)(REG16(at + 2) - hh) < miny) miny = (short)(REG16(at + 2) - hh);
        if ((short)(REG16(at + 2) + hh) > maxy) maxy = (short)(REG16(at + 2) + hh);
    }

    {
        const u32 slot = 0x00119F72UL
                       + (u32)(long)(short)(u16)((u16)REG8(0x00115C6EUL) << 4);

        REG16(slot)     = (u16)(short)(minx + (short)((short)(maxx - minx) / 2));
        REG16(slot + 2) = (u16)(short)(miny + (short)((short)(maxy - miny) / 2));
    }
}

u8 module_can_talk(void);
void module_talk_end(void);
void label_percent_left(u8 value);
void module_stop_sequence(u8 *step);

/* The link-quiet test the machines make over and over: the two masks on
 * H'110C8E with the send and receive flags between them, six reads in a
 * fixed order. The ROM writes it out in full at every site. */
u8 module_link_quiet(void)
{
    if ((REG8(0x00110C8EUL) & 0x21) != 0) return 0x00;
    if (REG8(0x0011EEC0UL) != 0) return 0x00;
    if (REG8(0x0011EED8UL) != 0) return 0x00;
    if ((REG8(0x00110C8EUL) & 0x22) != 0) return 0x00;
    if (REG8(0x0011EEC0UL) != 0) return 0x00;
    if (REG8(0x0011EED8UL) != 0) return 0x00;
    return 0x01;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * V2 calls this from state H'02 of its state machine (H'234738,
 * JSR @H'23F9D4). V1's dispatch table at H'22C040 has sixteen entries where
 * V2's at H'23464E has eighteen, and the handler pairing is gapless except
 * for V2's H'02 and H'0B -- so V1 has no state that reaches here, and the C
 * has no other call site. The alignment never found a V1 counterpart (0%).
 *
 * Left in place rather than deleted: the evidence is that V1 cannot reach
 * it, which is weaker than the evidence that killed module_flash_step
 * (where V1's image referenced none of the addresses it writes). If a V1
 * caller turns up, this is the body to start from. It has no cases.
 */
/* H'23F9D4. Nine states that fetch the run of patterns out of the module and
 * set the machine up to sew them. H'11A349 walks the states and H'11A34C is
 * how many patterns there are.
 *
 * Nothing happens at all unless there is something to fetch: no patterns and
 * a record that is not kind three moves the caller's step on and leaves.
 *
 * States nought and one share a body -- nought only sets the counter to
 * H'FF first -- which is the same shared-tail trick the jump table itself
 * uses. Every state but the two early exits finishes by blinking the box.
 */
/* NOT PLACED. H'23F9D4 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_fetch_step(u8 *step)
{
    u8 n;

    if (REG8(0x0011A34CUL) == 0 && REG8(PAT_B(0x03)) != 0x03) {
        *step = (u8)(*step + 1);
        return;
    }

    n = REG8(0x0011A349UL);
    if (n > 0x08) n = 0xFF;              /* anything past eight is the default */

    switch (n) {
    case 0x00:
        if (REG8(0x00110C8FUL) & 0x40) { *step = (u8)(*step + 1); return; }
        if (!(REG8(0x00110CDBUL) & 0x02)) { *step = (u8)(*step + 1); return; }
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        REG8(0x0011F375UL) = 0xFF;
        /* fall through -- states nought and one share a body */
        __attribute__((fallthrough));
    case 0x01:
        if (REG8(0x0011A34CUL) == 0) {
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
            break;
        }
        if (!module_link_quiet()) break;
        {
            u8 slot = (u8)(REG8(0x0011F375UL) + 1);
            u32 to, from;
            short k;

            REG8(0x0011F375UL) = slot;
            REG8(0x00115C6EUL) = slot;
            to   = 0x001158FEUL + (u32)(long)(short)(u16)(0x0C * (u16)slot);
            from = 0x0011F114UL + (u32)(long)(short)(u16)((u16)slot << 4);
            for (k = 0; k < 4; k++) REG32(to + (u32)k * 4) = REG32(from + (u32)k * 4);

            REG8(0x0011EEC3UL) = 0x02;
            link_send_start();

            /* the ROM compares a word whose high byte is whatever the
             * send left behind; it is nought on every path there is */
            if ((u16)((u16)REG8(0x0011A34CUL) - 1) == (u16)REG8(0x00115C6EUL))
                REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        break;

    case 0x02:
        if (module_link_quiet()) {
            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C50UL) = 0x07;
            /* V2 arms the run control here; V1 has none. */
            link_send_start();
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        break;

    case 0x03:
        REG8(0x00115C6EUL) = REG8(0x0011A34CUL);
        stitch_reset_current();
        pattern_run_extent();
        REG8(PAT_B(0x00)) = 0x1C;
        REG8(PAT_B(0x04)) = REG8(0x0011A34CUL);
        REG8(PAT_B(0x03)) = 0x03;
        {
            const u32 w = (u32)(long)(short)(u16)((u16)REG8(PAT_B(0x00)) << 1);
            const u32 b = (u32)REG8(PAT_B(0x00));

            REG16(0x00100BEEUL + w) = 0x0000;
            REG16(0x00100C26UL + w) = 0x0000;
            REG16(0x00100BB6UL + w) = 0x0000;
            REG8(0x000FBE0CUL + b) = 0x00;
            REG8(0x000FBE28UL + b) = 0x00;
        }
        REG8(0x000FFFFAUL) = 0x00;
        REG8(0x000FFFFBUL) = 0x00;
        REG8(0x0011F375UL) = 0x00;

        if (REG8(0x00110CC2UL) == 0x04) {
            /* H'23FD0C. V3 draws one more than the byte; this build draws
             * the byte. */
            int_to_decimal((short)(signed char)REG8(0x0011F375UL),
                           (char *)0x0011EEF4UL);
            REG8(0x0011EEF6UL) = 0x00;
            text_top_CB((const char *)0x0011EEF4UL);
            int_to_decimal((short)(u16)REG8(0x0011A34CUL),
                           (char *)0x0011EEF4UL);
            REG8(0x0011EEF6UL) = 0x00;
            text_top_102((const char *)0x0011EEF4UL);
            label_percent_left(REG8(0x0011EF53UL));
        } else if (REG8(0x00110CC2UL) == 0x07) {
            label_percent_left(REG8(0x0011EF53UL));
            module_speed_show(0x0000, 0x0001);
        }
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x04:
        if (module_link_quiet()) {
            if (REG16(0x00110C8AUL) & 0x0002) REG8(0x00110C98UL) = 0x0C;
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);

            if (REG8(0x00110CC2UL) == 0x04) {
                int_to_decimal((short)(u16)REG8(0x0011A34CUL),
                               (char *)0x0011EEF4UL);
                REG8(0x0011EEF6UL) = 0x00;
                text_top_CB((const char *)0x0011EEF4UL);
                text_top_102((const char *)0x0011EEF4UL);
                label_percent_left(0x64);
            } else if (REG8(0x00110CC2UL) == 0x07) {
                label_percent_left(0x64);
            }
            break;
        }

        if (REG8(0x00110C8DUL) & 0x04) {
            const u8 v = (u8)(REG8(0x0011F375UL) + 1);
            float pct;

            REG8(0x00110C8DUL) &= (u8)~0x04;
            REG8(0x0011EF53UL) = 0x01;
            REG8(0x0011F375UL) = v;

            pct = (float)(long)(short)(signed char)v * 100.0f
                / (float)(u32)REG8(0x0011A34CUL);
            if ((int)pct == 0) pct = pct + 1.0f;
            label_percent_left((u8)(int)pct);

            if (REG8(0x00110CC2UL) == 0x04) {
                /* H'23FEE6. V3 asks whether H'11A34C is past the byte and
                 * draws one more when it is; this build always draws the
                 * byte itself. */
                int_to_decimal((short)(signed char)REG8(0x0011F375UL),
                               (char *)0x0011EEF4UL);
                REG8(0x0011EEF6UL) = 0x00;
                text_top_CB((const char *)0x0011EEF4UL);
            }
        }
        {
            float done = ((float)(u32)REG8(0x0011EF53UL)
                          + (float)(long)(short)(signed char)REG8(0x0011F375UL)
                            * 100.0f)
                       / (float)(u32)REG8(0x0011A34CUL);

            if ((int)done == 0) done = done + 1.0f;
            module_speed_show((u16)(int)done, 0x0001);
        }
        break;

    case 0x05:
        module_stop_sequence((u8 *)0x0011A349UL);
        module_speed_show(0x0064, 0x0001);
        break;

    case 0x06:
        if (module_link_quiet()) {
            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C50UL) = 0x08;
            link_send_start();
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        module_speed_show(0x0064, 0x0001);
        break;

    case 0x07:
        if (module_link_quiet()) {
            REG8(0x00110CC1UL) = REG8(0x000FBE0CUL + (u32)REG8(PAT_B(0x00)));
            REG8(0x00110CC7UL) = pattern_attr_bit3() != 0 ? 0x01 : 0x00;
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        module_speed_show(0x0064, 0x0001);
        break;

    case 0x08:
        if (module_link_quiet()) {
            REG8(0x00110CC4UL) = 0xFF;
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        module_speed_show(0x0064, 0x0001);
        break;

    default:
        if (REG8(0x00110CB1UL) == 0) REG8(0x00110CA9UL) = 0x01;
        else                         REG8(0x00110C9CUL) = 0x00;
        REG8(0x00110CDBUL) &= (u8)~0x02;
        *step = (u8)(*step + 1);
        REG8(0x0011A349UL) = 0x00;
        module_speed_show(0x00C8, 0x0001);
        break;
    }

    module_panel_blink(0x01);
}

/* H'232E20. Whether the pattern, where it is placed and turned, still fits
 * inside the hoop.
 *
 * The same four corners as H'240350, but this time with the hoop's own
 * middle and the pattern's placement added in, and each corner tested
 * against the hoop's width and height in H'115C5A and H'115C5C. Any corner
 * past an edge, or behind the origin, and the answer is no.
 *
 * The corner comparisons go through H'20072A, which compares two floats by
 * their bit patterns -- and gets it right, including both-negative, so
 * ordinary C comparison does the same thing. */
u8 module_hoop_fits(void)
{
    const u32 a16 = 0x001158FEUL
                  + (u32)(long)(short)(u16)(0x0C * (u16)REG8(0x00115C6EUL));
    const u32 b18 = 0x00115A4EUL
                  + (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x00115C6EUL));
    const u32 pat = (u32)(long)(short)(u16)((u16)REG8(b18) << 1);
    const float sx = (float)(u32)REG8(a16) * 2.0f / 100.0f;
    const float sy = (float)(u32)REG8(a16 + 1) * 2.0f / 100.0f;
    const float w  = (float)(u32)REG16(0x00100BEEUL + pat) * sx;
    const float h  = (float)(u32)REG16(0x00100C26UL + pat) * sy;
    const float angle = ((float)(u32)REG8(a16 + 6) * 5.0f + -180.0f)
                      * 0.017453277f;
    const u8 flip = REG8(a16 + 5);
    const float hoopx = (float)(u32)REG16(0x00115C5AUL);
    const float hoopy = (float)(u32)REG16(0x00115C5CUL);
    /* H'232F72 and H'232F94. The hoop's centre offset is the SIGNED BYTE
     * pair at a16 + 9 and a16 + 10 -- bytes H'09 and H'0A of the H'0C byte
     * record, which is H'115907 and H'115908 -- taken through the signed
     * long-to-float at H'2006E0 and scaled by TEN. The port had two WORDS
     * at H'119F72 and H'119F74 on a stride of sixteen, scaled by five, and
     * neither address occurs once in V1's image. The pair is the same one
     * module_design_draw plots the design at. */
    const float ox = hoopx / 2.0f
                   + (float)(long)(short)(signed char)REG8(a16 + 9) * 10.0f;
    const float oy = hoopy / 2.0f
                   + (float)(long)(short)(signed char)REG8(a16 + 10) * 10.0f;
    float theta = 0.0f, r;
    float cx[4], cy[4];
    short i;

    if (f2u(w) != 0) theta = float_atan(h / w);

    r = float_sqrt(h * h + w * w) / 2.0f;

    {
        const float nr = ((u16)(f2u(r) >> 16) != 0)
                         ? u2f(f2u(r) ^ 0x80000000UL) : r;
        const float p  = theta - angle;
        const float q  = (((u16)(f2u(theta) >> 16) != 0)
                          ? u2f(f2u(theta) ^ 0x80000000UL) : theta) - angle;

        if (flip == 0) {
            cx[0] = float_cos(p) * r  + ox;  cy[0] = float_sin(p) * r  + oy;
            cx[1] = float_cos(q) * r  + ox;  cy[1] = float_sin(q) * r  + oy;
            cx[2] = nr * float_cos(p) + ox;  cy[2] = nr * float_sin(p) + oy;
            cx[3] = nr * float_cos(q) + ox;  cy[3] = nr * float_sin(q) + oy;
        } else {
            cx[0] = nr * float_cos(p) + ox;  cy[0] = float_sin(p) * r  + oy;
            cx[1] = nr * float_cos(q) + ox;  cy[1] = float_sin(q) * r  + oy;
            cx[2] = float_cos(p) * r  + ox;  cy[2] = nr * float_sin(p) + oy;
            cx[3] = float_cos(q) * r  + ox;  cy[3] = nr * float_sin(q) + oy;
        }
    }

    for (i = 0; i < 4; i++) {
        if (cx[i] > hoopx) return 0x00;
        if (cy[i] > hoopy) return 0x00;
        if ((long)f2u(cx[i]) < 0) return 0x00;
        if ((long)f2u(cy[i]) < 0) return 0x00;
    }
    return 0x01;
}

/* H'231F46. The ten states that start the module sewing and stop it again,
 * walked by H'110CB1, with the caller's own step counter handed in.
 *
 * The address was H'2412C8, which is V2's, and almost everything about the
 * port's version came from there:
 *
 *   * which state it starts in. V1 asks module_hoop_fits, once: H'01 when
 *     the design fits and H'0A when it does not. The port had H'110C8C,
 *     H'110C8F bit 4 and H'114D73 -- and H'114D73 is an address V1's image
 *     never names.
 *   * the states themselves. V1 has H'01, H'02, H'03, H'0A, H'0B, H'0C,
 *     H'0D, H'0E and H'0F, and nothing at H'04, H'05, H'10 or the default.
 *     The port had twelve, in a different order, with a key table at
 *     H'241376 that does not exist here.
 *   * module_can_talk, which is V2's H'242D46. Where the port asked it, V1
 *     asks module_ready_gate (H'234634) in state H'0A and H'0D, and
 *     module_running_gate (H'234452) in state H'02 and H'0E.
 *
 * Two pairs of states are the same code twice over: H'02 and H'0C both
 * count the percentage up off bit 5 of H'110C8D, and H'02 asks the running
 * gate at the end where H'0C just steps on. H'03 and H'0F both hand the
 * step counter on and put H'110CB1 back to nought, H'03 behind the link
 * gate and H'0F unconditionally.
 */
void module_run_step(u8 *step)
{
    u8 n = REG8(0x00110CB1UL);

    if (n == 0x00) {
        if (module_hoop_fits() != 0) n = 0x01;
        else                         n = 0x0A;
        REG8(0x00110CB1UL) = n;
    }

    if (n == 0x01) {
        if (module_link_quiet() == 0) { module_panel_blink(0x01); return; }
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4BUL) = 0x01;
        link_send_start();
        REG8(0x0011EF53UL) = 0x00;
        REG8(0x0011EF54UL) = 0x00;
        REG8(0x00110C8DUL) |= 0x20;
        REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
        return;
    }

    if (n == 0x02 || n == 0x0C) {
        /* H'231FF8 and H'2321CE, the same twenty instructions twice. */
        if (REG8(0x00110C8DUL) & 0x20) {
            REG8(0x00110C8DUL) &= (u8)~0x20;
            REG8(0x0011EF53UL) = (u8)(REG8(0x0011EF53UL) + 1);
            if (REG8(0x0011EF53UL) <= 0x64) {
                label_percent_left(REG8(0x0011EF53UL));
            }
        }

        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            module_panel_blink(0x01);
            return;
        }

        if (REG8(0x0011EF54UL) == 0) {
            module_fixed_box(0x01);
            REG8(0x0011EF54UL) = 0x01;
        }
        if (REG8(0x0011EF53UL) > 0x32) {
            while (REG8(0x0011EF53UL) <= 0x64) {
                label_percent_left(REG8(0x0011EF53UL));
                REG8(0x0011EF53UL) = (u8)(REG8(0x0011EF53UL) + 1);
            }
        }

        if (n == 0x0C) {
            REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
            return;
        }

        /* H'23207A. Only state H'02 asks the gate before it steps on. */
        if (module_running_gate() != 0) {
            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C48UL) = 0x03;
            link_send_start();
            REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
        }
        return;
    }

    if (n == 0x03) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            module_panel_blink(0x01);
            return;
        }
        *step = (u8)(*step + 1);
        REG8(0x00110CB1UL) = 0x00;
        return;
    }

    if (n == 0x0A) {
        if (module_ready_gate() == 0) return;
        if (REG8(0x00110CD0UL) == 0) module_talk_end();
        if (module_link_quiet() == 0) { module_panel_blink(0x01); return; }

        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C46UL) = 0x01;
        link_send_start();
        REG8(0x0011EF53UL) = 0x00;
        REG8(0x0011EF54UL) = 0x00;
        REG8(0x00110C8DUL) |= 0x20;
        REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
        return;
    }

    if (n == 0x0B) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            module_panel_blink(0x01);
            return;
        }
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4BUL) = 0x01;
        link_send_start();
        REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
        return;
    }

    if (n == 0x0D) {
        if (module_ready_gate() == 0) return;

        if (module_hoop_fits() != 0) {
            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C48UL) = 0x03;
            link_send_start();
            REG8(0x00110CDCUL) = 0x00;
        } else if (REG8(0x00110C8CUL) != 0) {
            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C47UL) = 0x02;
            link_send_start();
            REG8(0x00110CD8UL) = 0x01;
            REG8(0x00110CDCUL) = 0x01;
        }
        REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
        return;
    }

    if (n == 0x0E) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            return;
        }
        if (module_running_gate() == 0) return;
        REG8(0x00110CB1UL) = (u8)(REG8(0x00110CB1UL) + 1);
        return;
    }

    if (n == 0x0F) {
        *step = (u8)(*step + 1);
        REG8(0x00110CB1UL) = 0x00;
    }
}

u8 touch_hit(u16 first, u16 last, u16 *out_value, u16 *out_index);
u8 module_home_request(void);
void module_restart(void);
void embroidery_panel_save(void);
u8 module_identify(void);
void stitch_reset_current(void);
void module_reset_wait(void);
void module_unpark(void);
void link_delay(u16 units);
void module_screen_step(void);
void pattern_mark_ready(void);
void module_link_lost(void);
void module_wait_pass(void);
void module_state_machine(void);
void module_fetch_step(u8 *step);
void module_run_step(u8 *step);
void module_hoop_check(u8 *step);
void module_ask_time(u8 *step);
void module_buffers_clear(void);
void module_cursor_erase(void);
void module_fixed_box(u8 mode);
void label_colours(void);
void label_colours_picture(void);
void label_minutes(short value);
void module_size_labels(short across, short down);
void module_minutes_left(u8 mode);
u8 module_edge_service(void);
u8 module_lid_check(void);
void module_arrow_fwd_2(u8 lit);
void module_arrow_back_1(u8 lit);
void module_arrow_fwd_3(u8 lit);
void module_arrow_back_2(u8 lit);
void module_colour_bitmap(u8 index);
void module_panel_blink(u8 on);
void pedal_service(void);
void main_motor_service(void);

static void module_give_up(void);
static void module_wait_reset(void);
static void module_lost_home(void);
static void module_state_0D(u8 *wait);
static void module_state_0E(u8 *wait);

/* State H'0D of H'22BEC4, written out because it is a third of the routine.
 * The module is running: the lid, the stop button and the hardware state are
 * all watched, and when the hardware settles at five the speed is worked out
 * in floating point and written to H'FFFECB.
 *
 * The speed is sixty over four thousandths of the reading, held down to
 * H'110CE6, less one. Two ways to the reading, by whether H'57FF80 says this
 * is a H'B4 machine: the other kind adds three to the tenths and takes five
 * off at the end. */
static void module_state_0D(u8 *wait)
{
    *wait = 0;

    if (!(REG8(0x00FFFEC1UL) & 0x08)) {
        REG8(0x00110CC5UL) = 0x01;
        module_home_request();
    }

    /* H'22C550. One test of H'FFFEC6, not three: nought or H'05 puts H'14
     * in H'FFFECB and that is the whole arm. The port had an H'FFFEC7 bit 0
     * test in front of it with a link_claim(H'1A), which is V2's and which
     * nothing in V1 does. */
    {
        const u8 s = REG8(0x00FFFEC6UL);

        if (s == 0x00 || s == 0x05) { REG8(0x00FFFECBUL) = 0x14; return; }
    }

    REG8(0x00110CCBUL) = 0x01;
    REG8(0x00110CC9UL) = 0x01;

    /* H'22C56E. The answer is thrown away: V1 calls it and goes straight on
     * to the H'FFFEC0 test. */
    (void)module_edge_service();

    /* H'22C572. Nothing between the edge service and this: the port had an
     * H'FFFEC0 == H'01 test, an H'FFFEC4 bit 4 and H'FFFEC7 bit 0 block, an
     * H'11F336 block and a wait loop on H'FFFEC0, and V1 has none of them.
     * H'11F336 does not occur once in V1's image. */
    if (REG8(0x00FFFEC0UL) != 0x05) return;

    if (REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
        module_lost_home();
        return;
    }

    /* H'22C592. The message first, then the sentinel. */
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4AUL) = 0x01;
    REG16(0x00115C70UL) = 0x1FFF;
    link_send_start();
    link_delay(0x0008);

    if (REG16(0x00115C70UL) == 0x1FFF) { module_lost_home(); return; }

    /* NO CASE CAN GET PAST THE LINE ABOVE, so everything from here to the
     * end of the arm -- 458 bytes of the rebuild, by tools/armgaps.py -- is
     * verified by reading V1 and by nothing else. H'115C70 is written only
     * by the H'11EEDD reply handler in app_sci.c, which runs from the SCI
     * interrupt; a case runs with interrupts masked and no module on the
     * other end, so the sentinel is still H'1FFF when the delay ends and
     * every case turns back here. Read against H'22C5EE..H'22C7FA it
     * matches instruction for instruction: the H'110C92 ladder H'02, H'04,
     * H'05, H'01 and the fall-through, the picture label at H'22E2BA, and
     * the float tail with H'41200000 ten, H'447A0000 a thousand,
     * H'40800000 four, H'42700000 sixty and H'C0A00000 minus five. */

    /* H'22C5EE. Four stores, and the last is bit 0 of H'110C8E. The port
     * had module_home_request and a link_claim(H'10) instead. */
    if (REG8(0x00110C92UL) == 0x02) {
        REG8(0x00110C98UL) = 0x00;
        REG8(0x00FFFEC4UL) |= 0x20;
        REG8(0x00110C9CUL) = 0x00;
        REG8(0x00110C8EUL) &= (u8)~0x01;
        return;
    }

    REG8(0x00FFFEC1UL) &= (u8)~0x20;

    /* H'22C62A. Two stores. The port wrote H'11F337 and H'FFFED1 as well,
     * and neither is in V1's arm. */
    if (REG8(0x00110C92UL) == 0x04) {
        REG8(0x00FFFECBUL) = 0x14;
        REG8(0x00110C98UL) = 0x0D;
        return;
    }

    if (REG8(0x00110C92UL) == 0x05) REG8(0x00FFFEC1UL) |= 0x20;

    /* H'22C656. The state goes to H'09 here, not H'0C -- H'0C belongs to
     * the fall-through below -- and there is no link_delay and no H'11EF39,
     * an address V1's image never names. */
    if (REG8(0x00110C92UL) == 0x01) {
        if (REG8(0x00110CC7UL) == 0) {
            REG8(0x00110C98UL) = 0x09;
            REG8(0x00110CB0UL) = 0x01;
            REG8(0x00FFFEC7UL) |= 0x40;
            REG8(0x00FFFEC3UL) = 0x00;
        }
        if (REG8(0x00110CB0UL) == 0) {
            REG8(0x00110C8DUL) &= (u8)~0x01;
            REG8(0x00110CBDUL) = (u8)(REG8(0x00110CBDUL) + 1);
            REG8(0x00FFFEC1UL) |= 0x20;
            label_colours_picture();
        }
        return;
    }

    /* H'22C6BC. Every other H'110C92 falls through to here. */
    REG8(0x00110C98UL) = 0x0C;

    {
        float v;

        if (REG8(0x0057FF80UL) < 0xB4)
            v = (float)(long)(short)(u16)((u16)REG8(0x00110CE4UL) + 3) / 10.0f
                  * (float)(u32)REG16(0x00115C70UL)
                + (float)(u32)REG8(0x00110CE5UL) + -5.0f;
        else
            v = (float)(u32)REG8(0x00110CE4UL) / 10.0f
                  * (float)(u32)REG16(0x00115C70UL)
                + (float)(u32)REG8(0x00110CE5UL);

        v = 60.0f / (v / 1000.0f * 4.0f);
        if (!((float)(u32)REG8(0x00110CE6UL) >= v))
            v = (float)(u32)REG8(0x00110CE6UL);

        REG8(0x00FFFECBUL) = (u8)((u8)(int)v - 1);
    }

    /* H'22C7E6. V1 stops here: after the H'01FF test it branches straight
     * to the exit. V2 goes on to test H'11F336, set state H'0E and tick the
     * flash -- none of which exists in this build. */
    if (REG16(0x00115C70UL) == 0x01FF) REG8(0x00FFFECBUL) = 0x14;
}

/* State H'0E. Waits for the hardware to reach the state that means one
 * stitch is done -- seven on this machine, three on a H'B4 one -- turning
 * the delay over up to H'FF times, then sends message H'03/H'02 and goes
 * back to H'0D. H'11EF39 says this was the last one. */
static void module_state_0E(u8 *wait)
{
    const u8 want = (REG8(0x0057FF80UL) < 0xB4) ? 0x07 : 0x03;

    {
        const u8 s = REG8(0x00FFFEC6UL);

        if (s == 0x00 || s == 0x05) return;
    }

    for (;;) {
        if (REG8(0x00FFFEC0UL) == want) break;
        if (*wait == 0xFF) break;
        link_delay(0x0001);
        *wait = (u8)(*wait + 1);
        if (REG8(0x00FFFEC0UL) == want) break;
        if (REG8(0x00FFFEC0UL) == 0x01) break;
        if (REG8(0x00FFFEC0UL) == 0x00) break;
    }

    if (REG8(0x00FFFEC0UL) != want) return;

    if (REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
        module_lost_home();
        return;
    }

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4AUL) = 0x02;
    link_send_start();
    REG8(0x00110C98UL) = 0x0B;
    /* H'22C8EE and H'22C94E both end the arm here. The port followed them
     * with an H'11EF39 test that put the state back to H'09 and called
     * module_minutes_left either way -- and H'11EF39, H'11F37C, H'11A35C
     * and H'11A360, which that routine works through, are four addresses
     * V1's image never names. */
}

/* H'232CEC's own reset: everything cleared and message H'03/H'04 sent. */
static void module_wait_reset(void)
{
    REG8(0x00110CB7UL) = 0x00;
    REG8(0x00110C9CUL) = 0x00;
    REG8(0x00110C98UL) = 0x00;
    REG8(0x00110CC6UL) = 0x00;
    REG8(0x00110C8EUL) &= (u8)~0x01;
    REG8(0x00110C8EUL) &= (u8)~0x02;
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4EUL) = 0x04;
    link_send_start();
}

/* The block H'22BEC4 writes out to give up on the module:
 * everything cleared, the hardware released, message H'03/H'04 sent, and the
 * screen asked for again if a homing was pending. */
static void module_give_up(void)
{
    REG8(0x00110C9BUL) = 0x00;
    REG8(0x00110C9CUL) = 0x00;
    REG8(0x00110C98UL) = 0x00;
    REG8(0x00110CC6UL) = 0x00;
    REG8(0x00FFFEC4UL) |= 0x20;
    REG8(0x00110C8EUL) &= (u8)~0x01;
    REG8(0x00110C8EUL) &= (u8)~0x02;
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4EUL) = 0x04;
    link_send_start();

    if (REG8(0x00110CC5UL) != 0) {
        REG8(0x00110C9CUL) = 0x01;
        REG8(0x00110C98UL) = 0x07;
    }
    module_screen_step();
}

/* The failure every state of H'22BEC4 shares, written out four times over at
 * H'22C5C4, H'22C7FC, H'22C8F6 and H'22C956: the H'20 request bit in
 * H'FFFEC4, bit H'0200 of H'110C8A, and the state machine stood right down.
 *
 * V3 does something else here: it leaves H'FFFEC4 alone, raises H'110D26 and
 * H'110D25 instead of clearing the state, and calls the homing request.  This
 * build never asks the module to home on a failure -- it just stops. */
static void module_lost_home(void)
{
    REG8(0x00FFFEC4UL) |= 0x20;
    REG16(0x00110C8AUL) |= 0x0200;
    REG8(0x00110C98UL) = 0x00;
    REG8(0x00110C9CUL) = 0x00;
}

/* H'22BEC4. The module's own state machine: eighteen states in H'110C98,
 * with a four-step settling sub-machine in H'110C9B in front of them that
 * only runs once the main states are past seven.
 *
 * H'232CEC turns this over in a loop and this calls H'228584, which calls
 * H'2286D4, which calls H'232CEC -- the four of them are one knot and are
 * written together.
 *
 * Two registers the ROM never initialises are reproduced as locals starting
 * at nought: R1, the H'C8 spin count in state H'0A, and R3L, the delay
 * counter states H'0D and H'0E share. Neither survives a call, so neither
 * ever counts in the original either.
 */
void module_state_machine(void)
{
    u16 spin = 0;
    u8 wait = 0;

    /* H'22BED8. Two arms, not V2's four. V2 has a settle step for
     * H'110C9B at 1, 2 and 3 and tests H'FFFEC0 in each; V1 has one at 1
     * and no H'FFFEC0 test, and it hands ITU1 back and waits ten rather
     * than writing H'FFFECB. The guard is state > H'06, V2's is > H'07.
     *
     * At H'110C9B == 1, state H'0C drops through into the dispatch instead
     * of settling. H'22BEFE is CMP.B #H'0C: the port had H'0A on the belief
     * that V1's state numbers were two below V2's here, and they are not. */
    if (REG8(0x00110C9BUL) != 0 && REG8(0x00110C98UL) > 0x06) {
        if (REG8(0x00110C9BUL) == 0x01) {
            if (REG8(0x00110C98UL) != 0x0C) {
                REG8(0x00FFFEC7UL) |= 0x40;
                REG8(0x00FFFEC3UL) = 0x00;
                link_delay(0x000A);
                REG8(0x00110C9BUL) = (u8)(REG8(0x00110C9BUL) + 1);
                return;
            }
            /* state H'0A: on into the dispatch */
        } else {
            link_delay(0x0014);
            REG8(0x00110C9BUL) = (u8)(REG8(0x00110C9BUL) + 1);

            if (REG8(0x00110C9BUL) == 0xC8) module_give_up();
            {
                const u8 s = REG8(0x00FFFEC6UL);

                if (s == 0x00 || s == 0x05) module_give_up();
            }
            return;
        }
    }

    switch (REG8(0x00110C98UL)) {
    case 0x00:
        if (module_link_quiet()) {
            REG8(0x0011EEC3UL) = 0x04;
            REG8(0x0011EEC4UL) = 0x02;
            link_send_start();
            /* H'22C0C8.  V3 waits H'7D ticks for the reply; this build H'46. */
            REG8(0x0011EF38UL) = 0x46;
            REG8(0x00110CCAUL) = 0x00;
            REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        } else {
            module_panel_blink(0x01);
        }
        return;

    case 0x01:
        if (REG8(0x0011EF38UL) != 0) {
            REG8(0x0011EF38UL) = (u8)(REG8(0x0011EF38UL) - 1);
            module_panel_blink(0x01);
        } else {
            REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        }
        return;

    case 0x02:
        module_hoop_check((u8 *)0x00110C98UL);
        return;

    case 0x03:
        if (!module_link_quiet()) return;
        module_fixed_box(0x01);
        REG8(0x00110CC3UL) = 0x01;
        label_colours();
        module_box6_press(REG8(0x00110CC7UL));
        /* V3 draws the percentage here as well; this build does not. */
        module_arrow_back_2(0x00);
        module_arrow_fwd_3(0x01);
        {
            const u32 pat = (u32)(long)(short)(u16)
                            ((u16)REG8(PAT_B(0x00)) << 1);
            const u16 w = (u16)(REG16(0x00100BEEUL + pat) / 10);
            const u16 h = (u16)(REG16(0x00100C26UL + pat) / 10);

            REG16(0x0011EF32UL) = h;
            REG16(0x0011EF30UL) = w;
            module_size_labels((short)w, (short)h);
        }
        REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        return;

    case 0x04:
        /* H'22C1F4. ONE byte against H'110CC4 -- the slot's byte nought and
         * nothing else. The port added the colour, byte H'05 times H'1B, to
         * both the comparison and the store; V1 does neither, and the whole
         * arm is nine instructions. */
        if (REG8(PAT_B(0x00)) != REG8(0x00110CC4UL)) {
            REG8(0x00110CAFUL) = 0x01;
            REG8(0x0011EF36UL) = 0x00;
            REG8(0x00110CB0UL) = 0x00;
        } else {
            REG8(0x00110CAFUL) = 0x14;
        }
        REG8(0x00110CC4UL) = REG8(PAT_B(0x00));
        REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        return;

    case 0x05:
        if (REG8(0x00110CAFUL) != 0) return;
        module_run_step((u8 *)0x00110C98UL);
        return;

    case 0x06:
        /* H'22C278. The message goes out here: code H'04 with H'11EEC4
         * H'02. The port only stepped the counter on, and it asked
         * H'114D71, which V1's image never names. */
        if (module_link_quiet() == 0) { module_panel_blink(0x01); return; }
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x02;
        link_send_start();
        REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        return;

    case 0x07:
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            module_fixed_box(0x01);
            return;
        }
        REG8(0x00FFFECBUL) = 0x14;
        {
            const u32 pat = (u32)(long)(short)(u16)
                            ((u16)REG8(PAT_B(0x00)) << 1);
            const u16 w = (u16)(REG16(0x00100BEEUL + pat) / 10);
            const u16 h = (u16)(REG16(0x00100C26UL + pat) / 10);

            REG16(0x0011EF32UL) = h;
            REG16(0x0011EF30UL) = w;
            module_size_labels((short)w, (short)h);
            REG16(0x0011EF34UL) = REG16(0x00100BB6UL + pat);
            if (REG16(0x0011EF34UL) != 0)
                label_minutes((short)REG16(0x0011EF34UL));
        }
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x01;
        link_send_start();
        REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        return;

    case 0x08:
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            module_fixed_box(0x01);
            return;
        }
        /* H'22C3D0. V2 claims the link here first; V1 does not. */
        module_panel_blink(0x00);
        REG8(0x00110C98UL) = (u8)(REG8(0x00110C98UL) + 1);
        return;

    case 0x09:
        if (REG8(0x00110CB0UL) != 0) {
            const u8 k = REG8(0x00110CB0UL);

            if (k == 0x01) {
                spin = 0;
                REG8(0x00110CB0UL) = (u8)(k + 1);
            } else if (k == 0x02) {
                const u8 s = REG8(0x00FFFEC6UL);

                if (s != 0x00 && s != 0x05) {
                    spin = (u16)(spin + 1);
                    if (spin == 0x00C8) REG8(0x00FFFEC4UL) |= 0x20;
                    return;
                }
                REG8(0x00110CB0UL) = (u8)(REG8(0x00110CB0UL) + 1);
            } else if (k == 0x03) {
                REG8(0x00FFFEC4UL) |= 0x20;
                REG8(0x00110C8DUL) |= 0x01;
                REG8(0x00110CB0UL) = (u8)(REG8(0x00110CB0UL) + 1);
            } else if (k == 0x04) {
                REG8(0x00110CB0UL) = 0x00;
                REG8(0x00110C8EUL) &= (u8)~0x01;
                REG8(0x00110C8EUL) &= (u8)~0x02;
            }
            return;
        }

        /* H'22C488. Four guards, then three tests that each have their own
         * way out. V2's conjunction had H'110CB1 and H'114D71 in it, which
         * this build does not name, and no H'110CDC; and where V1 marks
         * H'110CC9 and drops bit 5 of H'FFFEC4 on the way to state H'0A,
         * V2 clears H'11EF39 instead and tests H'11F10C -- both V2's. */
        if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0 &&
            REG8(0x00110CAFUL) == 0) {
            if (REG8(0x00110C8CUL) == 0) {
                REG8(0x00110CC9UL) = 0x00;
                return;
            }
            if (REG8(0x00110CDCUL) != 0) {
                REG8(0x00110CC9UL) = 0x00;
                return;
            }
            if (!(REG8(0x00FFFEC1UL) & 0x08)) {
                module_lid_check();
                return;
            }
            if (REG8(0x00110CBAUL) == 0) {
                REG8(0x00110C98UL) = 0x0A;
                REG8(0x00110CC9UL) = 0x01;
                REG8(0x00FFFEC4UL) &= (u8)~0x20;
            }
            return;
        }
        REG8(0x00110CC9UL) = 0x00;
        return;

    case 0x0A:
        {
            const u8 s = REG8(0x00FFFEC6UL);

            if (s != 0x00 && s != 0x05) {
                REG8(0x00110C98UL) = 0x0B;
                REG8(0x00110CC6UL) = 0x01;
                REG8(0x00110CCAUL) = 0x00;
            }
        }
        /* H'22C510 is the whole arm: ten instructions. V2 follows it with
         * three more tests -- H'11F10C, and bit 4 of H'FFFEC4 against bit 0
         * of H'FFFEC7 and bit 3 of H'FFFEC1 -- each of which claims the
         * link and drops the state back to H'09. None of that is here, and
         * H'11F10C is an address this build never names. */
        return;

    case 0x0B:
        module_state_0D(&wait);
        return;

    case 0x0C:
        module_state_0E(&wait);
        return;

    case 0x0D:
        if (REG8(0x00FFFEC0UL) == 0x03) {
            if (REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4AUL) = 0x02;
                link_send_start();
                REG8(0x00110C98UL) = 0x0E;
            } else {
                /* H'22C9B8. The four stores module_lost_home is, and no
                 * more: the port copied H'11F337 into H'FFFED1 as well, and
                 * H'11F337 is an address V1's image never names. */
                module_lost_home();
            }
        }
        return;

    case 0x0E:
        if (REG8(0x00FFFEC0UL) == 0x04) {
            REG8(0x00FFFECBUL) = 0x00;
            pedal_service();
            main_motor_service();
            REG8(0x00110C98UL) = 0x0F;
        }
        return;

    case 0x0F:
        /* H'22CA04. V2 copies H'11F337 into H'FFFED1 first; V1 has no such
         * store, and H'11F337 is an address this build never names. */
        link_delay(REG16(0x00115C70UL));
        REG8(0x00FFFECBUL) = 0x14;
        pedal_service();
        main_motor_service();
        REG8(0x00110C98UL) = 0x0B;
        return;

    default:
        return;
    }
}

/* H'228584. Which screen the module wants next, by H'110CBE.
 *
 * Four states and a default, where V3's H'2315A4 has six: it has a state
 * three that goes to screen H'16 and a state four that goes to H'37 and
 * marks the pattern ready, and neither is here. Every state this build has
 * clears the request afterwards; V3's state four does not.
 */
void module_screen_step(void)
{
    switch (REG8(0x00110CBEUL)) {
    case 0x01:
        screen_switch(0x15, 0x01, 0x00);
        /* H'2285A0. The same question module_run_control asks, and the same
         * call to H'2281A0, which is one RTS. V3 puts H'01 in H'110CA8 and
         * asks nothing. */
        if (REG8(0x0011EF36UL) == 0x00) {
            REG8(0x00110CA8UL) = 0x04;
            REG8(0x0011EF36UL) = 0x01;
        } else {
            REG8(0x00110CA8UL) = 0x01;
        }
        REG8(0x00110CBEUL) = 0x00;
        break;

    case 0x02:
        if (REG8(0x00110CD1UL) == 0x01) screen_switch(0x14, 0x01, 0x00);
        else                            screen_switch(0x13, 0x01, 0x00);
        REG8(0x00110CB2UL) = 0x01;
        if (REG8(0x00110CCCUL) == 0) REG8(0x00110CDFUL) = 0x01;
        REG8(0x00110CBEUL) = 0x00;
        break;

    case 0x05:
        REG8(0x00110CA8UL) = 0x2D;
        screen_switch(0x24, 0x01, 0x00);
        REG8(0x00110CBEUL) = 0x00;
        module_arrow_fwd_2(0x01);
        module_arrow_back_1(0x01);
        module_colour_bitmap(REG8(0x00110CBDUL));
        break;

    case 0x06:
        module_link_lost();
        break;

    default:
        REG8(0x00110CBEUL) = 0x00;
        break;
    }
}

/* H'2286D4. The module has gone: everything cleared out, the screen put back
 * to the one that matches what bit 0 of H'110C8F says was attached, and the
 * whole thing marked as unplugged. If the hardware is still moving it waits
 * a pass instead and asks again next time. */
void module_link_lost(void)
{
    const u8 state = REG8(0x00FFFEC6UL);

    if (state == 0x00 || state == 0x05) {
        module_buffers_clear();

        /* H'22870E and H'228754 are both MOV.B #H'01 into H'110CDB, where
         * V2 calls H'2448D0 with H'05 -- the owner mechanism the C has as
         * link_claim. Whatever that routine does in V2, what V1 does in
         * this slot is raise H'110CDB. */
        if (REG8(0x00110C8FUL) & 0x01) {
            REG8(0x00110CB2UL) = 0x01;
            REG8(0x00110CBFUL) = 0x00;
            REG8(0x00110CCCUL) = 0x01;
            REG8(0x00110CDBUL) = 0x01;
            screen_switch(0x14, 0x01, 0x00);
            REG8(0x00110CD1UL) = 0x01;
            REG8(PAT_B(0x03)) = 0x01;
            REG8(0x00110CC2UL) = 0x03;
        } else {
            REG8(0x00110CB2UL) = 0x01;
            REG8(0x00110CDBUL) = 0x01;
            REG8(0x00110CBFUL) = 0x00;
            REG8(0x00110CCCUL) = 0x01;
            screen_switch(0x13, 0x01, 0x00);
            REG8(0x00110CD1UL) = 0x00;
            REG8(PAT_B(0x03)) = 0x00;
            REG8(0x00110CC2UL) = 0x02;
        }
        REG8(0x00110CBEUL) = 0x00;
        return;
    }

    if (REG8(0x00110CBEUL) == 0) module_wait_pass();
    REG8(0x00110CBEUL) = 0x06;
}

/* H'232CEC. A pass held open while the module finishes moving: the state
 * machine, the pedal and the main motor turned over until H'110CB7 comes
 * back to nought. H'110CB7 counting to H'C8 gives up and puts everything
 * back, and so does the hardware coming to rest. */
void module_wait_pass(void)
{
    module_cursor_erase();

    {
        const u8 s = REG8(0x00FFFEC6UL);

        if (s == 0x00 || s == 0x05) return;
    }

    do {
        const u8 n = REG8(0x00110CB7UL);

        if (n == 0x00) {
            REG8(0x00110CB7UL) = (u8)(n + 1);
        } else if (n == 0x01) {
            if (REG8(0x00110C98UL) != 0x0C) {
                REG8(0x00FFFEC4UL) |= 0x20;
                link_delay(0x000A);
                REG8(0x00110CB7UL) = (u8)(REG8(0x00110CB7UL) + 1);
            }
        } else {
            link_delay(0x0014);
            REG8(0x00110CB7UL) = (u8)(REG8(0x00110CB7UL) + 1);

            /* this routine's own giving-up block, which is not the one
             * H'22BEC4 uses: it clears H'110CB7 rather than H'110C9B, does
             * not touch H'FFFEC4, and does not ask for a screen */
            if (REG8(0x00110CB7UL) == 0xC8) module_wait_reset();

            {
                const u8 s = REG8(0x00FFFEC6UL);

                if (s == 0x00 || s == 0x05) module_wait_reset();
            }
        }

        if (REG8(0x00110C9CUL) != 0) module_state_machine();
        pedal_service();
        main_motor_service();
    } while (REG8(0x00110CB7UL) != 0);

    REG8(0x00110CC9UL) = 0x00;
    REG8(0x00110CCAUL) = 0x01;
}

/* H'228940. The module reset held open: H'11F9C walks two steps, the first
 * turning a whole pass over and the second clearing everything out and going
 * back to screen H'12. Nothing happens unless H'110CCF asks for it. */
void module_reset_wait(void)
{
    if (REG8(0x00110CCFUL) == 0) return;

    do {
        const u8 n = REG8(0x00110CCDUL);

        if (n == 0x00) {
            REG8(0x00110C8DUL) &= (u8)~0x08;
            REG8(0x00110CB4UL) = 0x00;
            module_wait_pass();
            REG8(0x00110CCDUL) = (u8)(REG8(0x00110CCDUL) + 1);
        } else if (n == 0x01) {
            if (REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
                module_buffers_clear();
                screen_switch(0x12, 0x01, 0x00);
                REG8(0x00110CCDUL) = 0x00;
            }
        }
    } while (REG8(0x00110CCDUL) != 0);
}

/* H'22DD84. A key press while the embroidery module is attached.
 *
 * Eight codes, tested one after another rather than through a table, and
 * every one of them but H'79 behind the same two guards: H'110CAC at H'EE
 * means the module is mid-something, and bit 0 of H'FFFEC4 means it is
 * really there.
 *
 * Every code here is V2's plus five, the same renumbering the panel keys
 * carry (see analysis/panel_switch.md): H'79 is V2's H'74, the group
 * H'75..H'77 with H'7D and H'82 is V2's H'70..H'72 with H'78 and H'7D, and
 * H'78, H'7E, H'7C, H'7A are V2's H'73, H'79, H'77, H'75. The arms pair up
 * one for one under the shift, which is what makes the shift certain.
 *
 * H'110CBC is put down on the way in and raised again only by H'78 and
 * H'7E. V2 keeps a second copy of that flag at H'11F103 and writes both; V1
 * has the one.
 *
 * V3's H'237E3C is more than twice the size and works from a reversed
 * twelve-entry jump table at H'237E7A. It has three keys this build has not
 * got -- V2's H'6D, the button that leaves the embroidery screens and the
 * biggest arm in the routine, V2's H'81, and a longer H'74 that sends the
 * module a message and waits for the link before setting H'110CC2. Here
 * H'79 just clears up, and nothing in the routine touches the link at all.
 *
 * The group arm is shorter here too: V2 parks the carriage and clears
 * H'114D4C between the H'FF and the pass, V1 goes straight to the pass.
 */
void module_key(u8 key)
{
    REG8(0x00110CBCUL) = 0x00;

    switch (key) {
    case 0x79:
        if (REG8(0x00110CACUL) <= 0x01) return;

        module_wait_pass();
        if (REG8(0x00110CACUL) == 0xEE) module_restart();

        if ((REG8(0x00110C8DUL) & 0x08) || REG8(0x00110CCDUL) != 0)
            module_reset_wait();
        else
            module_buffers_clear();
        return;

    case 0x75: case 0x76: case 0x77: case 0x7D: case 0x82:
        if (REG8(0x00110CACUL) == 0xEE) return;
        if (!(REG8(0x00FFFEC4UL) & 0x01)) return;
        REG8(0x00110CACUL) = 0xFF;
        module_wait_pass();
        return;

    case 0x78: case 0x7E:
        if (REG8(0x00110CACUL) == 0xEE) return;
        if (!(REG8(0x00FFFEC4UL) & 0x01)) return;
        {
            const u8 s = REG8(0x00FFFEC6UL);

            if (s == 0x00 || s == 0x05) {
                REG8(0x00FFFEC4UL) |= 0x20;
                REG8(0x00110C9CUL) = 0x00;
            }
        }
        module_wait_pass();
        REG8(0x00110CBCUL) = 0x01;
        return;

    case 0x7A:
        if (REG8(0x00110CACUL) == 0xEE) return;
        if (!(REG8(0x00FFFEC4UL) & 0x01)) return;
        {
            const u8 s = REG8(0x00FFFEC6UL);

            if (s == 0x00 || s == 0x05) {
                REG8(0x00FFFEC4UL) |= 0x20;
                REG8(0x00110C9CUL) = 0x00;
            }
        }
        module_wait_pass();
        return;

    case 0x7C:
        if (REG8(0x00110CACUL) == 0xEE) return;
        if (!(REG8(0x00FFFEC4UL) & 0x01)) return;
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x00110CB8UL) = 0x01;
        return;

    default:
        return;
    }
}


/* H'2289BE. The two steps that put the module back to nothing, walked round
 * until H'110CCD is nought again -- so one call is the whole walk, the same
 * shape as the colour walks on screen H'37.
 *
 * Nothing happens at all unless H'110CCF says a reset is wanted. Step nought
 * puts bit 3 of H'110C8D down and holds a pass open while the module comes
 * to rest -- which is no wait at all when it is at rest already; step one
 * waits for
 * the link to go quiet, clears the buffers, goes to screen H'13 and puts the
 * slot's own byte back. A link that stays busy at step one leaves the walk
 * going round, which is why only the quiet way through can be run by a case.
 */
void module_reset_walk(void)
{
    if (REG8(0x00110CCFUL) == 0) return;

    do {
        const u8 st = REG8(0x00110CCDUL);

        if (st == 0x00) {
            REG8(0x00110C8DUL) &= (u8)~0x08;
            REG8(0x00110CB4UL) = 0x00;
            module_wait_pass();
            REG8(0x00110CCDUL) = (u8)(REG8(0x00110CCDUL) + 1);
        } else if (st == 0x01) {
            if (REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
                module_buffers_clear();
                REG8(0x00110CB2UL) = 0x01;
                screen_switch(0x13, 0x01, 0x00);
                REG8(0x00110CD1UL) = 0x00;
                REG8(0x00115A51UL +
                     (u32)(long)(short)(u16)(
                         0x0012 * (u16)REG8(0x00115C6EUL))) = 0x00;
                REG8(0x00110CCDUL) = 0x00;
            }
        }
    } while (REG8(0x00110CCDUL) != 0);
}
