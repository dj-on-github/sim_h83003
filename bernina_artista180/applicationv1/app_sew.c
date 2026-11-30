/* The artista 180 application, rebuilt in C: a stitch turned into motor
 * positions, interpolated, and driven.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* ---- turning a stitch into two motor positions --------------------------
 * A stitch in the data is a pair of numbers: how far to move the needle
 * sideways and how far to move the feed. Neither goes to a motor as it
 * stands. Both are scaled by what the operator has set, offset by the
 * pattern's own trim, clamped, and turned round when the pattern is
 * mirrored. H'115CA1 is where the feed ends up and H'115CA2/H'115CA3 the
 * two ends of the needle's swing.
 */

/* H'203882. The feed.
 *
 * The low six bits of the stitch's second byte are a code, and thirteen of
 * the codes mean something other than a distance -- a fixed step, a stop, or
 * a step worked out from how far past a limit the counter has run. Anything
 * else is a plain proportion of the stitch length.
 */
void feed_position_set(void)
{
    /* H'203890. The length is H'115C86 as it stands: V2 takes H'115DA1 and
     * clamps it to H'115C86, and V1 never reads H'115DA1 for it. The
     * overshoot is a byte here, not a word. */
    const u8 len  = REG8(0x00115C86UL);
    u8  full  = 0x64;
    u8  trim  = REG8(0x00FFFEFCUL);
    u8  over  = (u8)sew_limit_overshoot();
    u8  code, amount, result;
    u8  idx;

    if (REG8(0x00110D04UL) & 0x80) code = REG8(0x00115DA1UL);
    else                         code = REG8(0x00115C9CUL);

    if (code & 0x80) REG8(0x00115C82UL) |=        0x40;
    else             REG8(0x00115C82UL) &= (u8)~0x40;

    idx = (u8)((u8)(code & 0x3F) + 0xCD);

    /* H'2038F0. EVERY one of the flat arms raises bit 6 of H'115C82, not
     * just the six that answer nought; V2 raises it on those six alone.
     * And V1 has no arm for index 4 -- H'2038F0 + 16 points at the default
     * -- where V2 answers H'1E. */
    switch (idx) {
    case 0x00: amount = 0x00; REG8(0x00115C82UL) |= 0x40; break;
    case 0x01: amount = 0x02; REG8(0x00115C82UL) |= 0x40; break;
    case 0x07: amount = 0x14; REG8(0x00115C82UL) |= 0x40; break;
    case 0x08: amount = 0x28; REG8(0x00115C82UL) |= 0x40; break;
    case 0x05: case 0x06: case 0x09:
    case 0x0A: case 0x0B: case 0x0C:
        amount = 0x00;
        REG8(0x00115C82UL) |= 0x40;
        break;

    /* H'203974 and H'2039BE. The overshoot arms answer three times the
     * overshoot, with the overshoot held up to three first; V2 answers
     * three times it plus four, held up to H'0C. The thresholds are V1's
     * too: H'10 on the overshoot itself in the first, and H'115C86 over
     * three against it in the second, where V2 compares three times the
     * overshoot against H'32 and against the length. Neither else-arm
     * holds the answer up to H'0C. */
    case 0x02:
        if ((REG8(0x00110D04UL) & 0x08) && !(REG8(0x00FFFEF8UL) & 0x01)) {
            if (over >= 0x10) {
                amount = 0x32;
            } else {
                if (over <= 0x02) over = 0x03;
                amount = (u8)((u8)(over - 1) * 3);
            }
        } else {
            amount = (u8)((short)((short)(u16)((u16)((u16)full * (u16)len)
                                              + 0x0032) / (short)0x0064));
        }
        break;

    case 0x03:
        if ((REG8(0x00110D04UL) & 0x08) &&
            (u8)(REG8(0x00115C86UL) / 3) > over &&
            !(REG8(0x00FFFEF8UL) & 0x01)) {
            if (over <= 0x02) over = 0x03;
            amount = (u8)(3 * over);
        } else {
            amount = (u8)((short)((short)(u16)((u16)((u16)full * (u16)len)
                                              + 0x0032) / (short)0x0064));
        }
        break;

    default:
        amount = (u8)((short)((short)(u16)(
                     (u16)((u16)((u16)(u8)(code & 0x3F) << 1) * (u16)len)
                     + 0x0032) / (short)0x0064));
        break;
    }

    if (!((REG8(0x00115D94UL) & 0x02) && !(code & 0x40))) {
        /* The original writes the same addition in both halves of a test on
         * the sign of the trim, so the sign makes no difference here --
         * H'203A42 to H'203A4C, ADD.B R2H,R4H either way.
         *
         * And there is nothing else in the way: the port had an H'110D08
         * bit 4 gate around the addition, which is V2's. V1 goes from the
         * H'115D94 and code tests straight to the add. */
        full = (u8)(full + trim);
    }

    if (REG8(0x00110D09UL) & 0x20) amount = 0;

    /* H'203A5A. The flags are read once, and bit 5 decides whether the
     * H'3C clamp is applied at all: with it up the routine goes straight to
     * the addition. V2 asks stitch_run_head first and flips bit 6 on the
     * answer, clamps either way, and then throws the amount away whenever
     * any flag at all is set; none of that is here. */
    {
        const u8 bits = REG8(0x00115C82UL);
        const int subtract = ((bits & 0x20) != 0) == ((bits & 0x40) != 0);

        if (!(bits & 0x20)) {
            if (amount >= 0x3C && (REG8(0x00110D0BUL) & 0x01)) amount = 0x3C;
        }

        if (subtract) {
            result = (full >= amount) ? (u8)(full - amount) : 0;
        } else if ((short)(u16)(0x00C8 - (u16)full) >= (short)(u16)amount) {
            result = (u8)(full + amount);
        } else {
            result = 0xC8;
        }
    }

    REG8(0x00115CA1UL) = (u8)((u8)(REG8(0xFFFED8UL) + result) + 2);
}

/* H'203AF0. The needle. Only patterns marked as three bytes a stitch have a
 * sideways component at all; the rest sit in the middle. The two ends come
 * out either side of H'18, and bit 6 of the stitch's own byte says which
 * way round. */
void needle_position_apply(void)
{
    /* H'203AFA. The trim is H'FFFEFB, not V2's H'11A4E8, which V1 names
     * nowhere. */
    u8 trim = REG8(0x00FFFEFBUL);
    u8 raw  = 0;
    u8 v    = 0;
    u8 t;

    if (REG8(0x00115D94UL) & 0x04) {
        if (REG8(0x00110D04UL) & 0x80) raw = REG8(0x00115DA2UL);
        else                         raw = REG8(0x00115C9DUL);
        v = (u8)(raw & 0x3F);

        /* H'203B32. One scaling: the position times H'115C86 over H'14,
         * and only while H'115C86 is H'14 or less. V2 scales by H'115DA1
         * over H'115C86 and has a second arm on bit 5 of H'11A4CA that
         * scales by H'115C84 over H'115D98; V1 reads neither byte. */
        if (REG8(0x00115D95UL) & 0x10) {
            const u8 w = REG8(0x00115C86UL);

            if (w <= 0x14) {
                v = (u8)((short)((short)(u16)((u16)w * (u16)v)
                                 / (short)0x0014));
            }
        }

        /* H'203B64 is reached with no H'110D08 test: V2's H'20597E asks bit
         * 4 of H'114D82 and gives up on the trim when it is set. */
        if (!((REG8(0x00115D94UL) & 0x02) && !(REG8(0x00115DA1UL) & 0x40))) {
            if (trim & 0x80) {
                trim = (u8)(-(signed char)trim);
                if (!(raw & 0x40)) {
                    if (v >= trim) v = (u8)(v - trim);
                    else           v = 0;
                }
            } else {
                if (raw & 0x40) {
                    if (v >= trim) v = (u8)(v - trim);
                    else           v = 0;
                }
            }
        }

        /* H'203BA6 always flips bit 6 for H'119DB2 of one or two; V2's
         * H'2059CA asks stitch_run_head for H'11 first. */
        t = REG8(0x00119DB2UL);
        if (t == 0x00 || t == 0x03) {
            v = (u8)(v | (u8)(raw & 0xC0));
        } else if (t >= 0x01 && t <= 0x02) {
            v = (u8)(v | (u8)((u8)(raw & 0xC0) ^ 0x40));
        }
    } else {
        raw = 0;
        v = 0;
    }

    if (v & 0x40) {
        v = (u8)(v & ~0x40);
        t = (u8)((u8)(v / 2) + 0x18);
        REG8(0x00115CA3UL) = t;
        if (v & 0x01) {
            t = (u8)(t + 1);
            REG8(0x00115CA3UL) = t;
        }
        REG8(0x00115CA2UL) = (u8)(t - v);
    } else {
        if (v == 0x01) REG8(0x00115CA3UL) = 0x17;
        else           REG8(0x00115CA3UL) = (u8)(0x18 - (u8)(v / 2));
        REG8(0x00115CA2UL) = (u8)(REG8(0x00115CA3UL) + v);
    }

    REG8(0x00115CA3UL) = (u8)(REG8(0x00115CA3UL) + 1);
    REG8(0x00115CA2UL) = (u8)(REG8(0x00115CA2UL) + 1);
}

/* ---- interpolating between stitches --------------------------------------
 * A repeated stitch does not repeat the same needle position: it walks from
 * one to the next in as many steps as the repeat count. The four positions
 * of the stitch being worked on are held at H'115C72, H'115C74, H'115C76 and
 * H'115C78 as 8.8 fixed point, the three step sizes between them at
 * H'115C7A, H'115C7C and H'115C7E, and bits 4 to 7 of H'110D0B say which way
 * round each pair is. H'110CF9 counts the step.
 */

/* Rounding a 8.8 value to the whole number nearest it. */
static u8 fixed_round(u16 v)
{
    return (u8)((u16)(v + 0x0080) >> 8);
}

/* H'2020D0. The four positions out of the stitch bytes, and the three step
 * sizes between them. */
void stitch_spans_build(void)
{
    u16 a, b, c, d;
    u8  rep;

    if (REG8(0x00115DA0UL) & 0x80) {
        if (REG8(0x00115DA3UL) & 0x80) REG8(0x00110D0BUL) |= 0x10;
    } else {
        REG8(0x00110D0BUL) &= (u8)~0x10;
    }

    a = (u16)((u16)(u8)(REG8(0x00115DA0UL) & 0x3F) << 8);
    b = (u16)((u16)(u8)(REG8(0x00115DA3UL) & 0x3F) << 8);
    SPAN_B = b;
    c = (u16)((u16)(u8)(REG8(0x00115DA6UL) & 0x3F) << 8);
    d = (u16)((u16)(u8)(REG8(0x00115DA9UL) & 0x3F) << 8);
    SPAN_D = d;
    SPAN_C = c;
    SPAN_A = a;

    rep = REG8(0x00110CFAUL);

    if (c > a) { REG8(0x00110D0BUL) &= (u8)~0x20; STEP_P = (u16)((u32)(u16)(c - a) / rep); }
    else       { REG8(0x00110D0BUL) |=       0x20; STEP_P = (u16)((u32)(u16)(a - c) / rep); }

    if (d > b) { REG8(0x00110D0BUL) &= (u8)~0x40; STEP_Q = (u16)((u32)(u16)(d - b) / rep); }
    else       { REG8(0x00110D0BUL) |=       0x40; STEP_Q = (u16)((u32)(u16)(b - d) / rep); }

    if (b > a) { REG8(0x00110D0BUL) &= (u8)~0x80; STEP_R = (u16)((u32)(u16)(b - a) / rep); }
    else       { REG8(0x00110D0BUL) |=       0x80; STEP_R = (u16)((u32)(u16)(a - b) / rep); }
}

/* H'202F56. Where the needle goes on step H'110CF9 of a repeat, walking
 * between the first two positions. */
u8 needle_step(void)
{
    u8 i   = REG8(0x00110CF9UL);
    u8 rep = REG8(0x00110CFAUL);
    u8 f   = REG8(0x00110D0BUL);

    if (i == 0x00) {
        stitch_spans_build();
        return REG8(0x00115C72UL);
    }
    if (i == 0x01) {
        return (f & 0x80) ? fixed_round((u16)(SPAN_A - STEP_R))
                          : fixed_round((u16)(SPAN_A + STEP_R));
    }
    if (i == 0x02) {
        if (rep == 0x03) {
            return (f & 0x80) ? fixed_round((u16)(STEP_R + SPAN_B))
                              : fixed_round((u16)(SPAN_B - STEP_R));
        }
        return (f & 0x80) ? fixed_round((u16)(SPAN_A - (u16)(STEP_R << 1)))
                          : fixed_round((u16)((u16)(STEP_R << 1) + SPAN_A));
    }
    if (i == 0x03) {
        if (rep == 0x04) {
            return (f & 0x80) ? fixed_round((u16)(STEP_R + SPAN_B))
                              : fixed_round((u16)(SPAN_B - STEP_R));
        }
        return (f & 0x80) ? fixed_round((u16)((u16)(STEP_R << 1) + SPAN_B))
                          : fixed_round((u16)(SPAN_B - (u16)(STEP_R << 1)));
    }
    if (i == 0x04) {
        return (f & 0x80) ? fixed_round((u16)(STEP_R + SPAN_B))
                          : fixed_round((u16)(SPAN_B - STEP_R));
    }
    return REG8(0x00115C72UL);
}

/* H'2030F6. The same for a mirrored pattern, which walks all four positions
 * rather than two, so there are ten steps rather than five. */
u8 needle_step_mirrored(void)
{
    u8 i   = REG8(0x00110CF9UL);
    u8 rep = REG8(0x00110CFAUL);
    u8 f   = REG8(0x00110D0BUL);

    switch (i) {
    case 0x00:
        stitch_spans_build();
        return REG8(0x00115C72UL);
    case 0x01:
        return REG8(0x00115C74UL);
    case 0x02:
        return (f & 0x20) ? fixed_round((u16)(SPAN_A - STEP_P))
                          : fixed_round((u16)(STEP_P + SPAN_A));
    case 0x03:
        return (f & 0x40) ? fixed_round((u16)(SPAN_B - STEP_Q))
                          : fixed_round((u16)(STEP_Q + SPAN_B));
    case 0x04:
        if (rep == 0x03) {
            return (f & 0x20) ? fixed_round((u16)(STEP_P + SPAN_C))
                              : fixed_round((u16)(SPAN_C - STEP_P));
        }
        return (f & 0x20) ? fixed_round((u16)(SPAN_A - (u16)(STEP_P << 1)))
                          : fixed_round((u16)((u16)(STEP_P << 1) + SPAN_A));
    case 0x05:
        if (rep == 0x03) {
            return (f & 0x40) ? fixed_round((u16)(STEP_Q + SPAN_D))
                              : fixed_round((u16)(SPAN_D - STEP_Q));
        }
        return (f & 0x40) ? fixed_round((u16)(SPAN_B - (u16)(STEP_Q << 1)))
                          : fixed_round((u16)((u16)(STEP_Q << 1) + SPAN_B));
    case 0x06:
        if (rep == 0x04) {
            return (f & 0x20) ? fixed_round((u16)(STEP_P + SPAN_C))
                              : fixed_round((u16)(SPAN_C - STEP_P));
        }
        return (f & 0x20) ? fixed_round((u16)((u16)(STEP_P << 1) + SPAN_C))
                          : fixed_round((u16)(SPAN_C - (u16)(STEP_P << 1)));
    case 0x07:
        if (rep == 0x04) {
            return (f & 0x40) ? fixed_round((u16)(STEP_Q + SPAN_D))
                              : fixed_round((u16)(SPAN_D - STEP_Q));
        }
        return (f & 0x40) ? fixed_round((u16)((u16)(STEP_Q << 1) + SPAN_D))
                          : fixed_round((u16)(SPAN_D - (u16)(STEP_Q << 1)));
    case 0x08:
        return (f & 0x20) ? fixed_round((u16)(STEP_P + SPAN_C))
                          : fixed_round((u16)(SPAN_C - STEP_P));
    case 0x09:
        return (f & 0x40) ? fixed_round((u16)(STEP_Q + SPAN_D))
                          : fixed_round((u16)(SPAN_D - STEP_Q));
    default:
        return REG8(0x00115C72UL);
    }
}

/* H'2034FC, not V2's H'205266, which in V1 is in the middle of
 * stitch_state_init. The needle's own position for this stitch.
 *
 * H'115D96's low three bits are how wide the swing is in whole units, and
 * H'115C84 the width the operator has set -- capped at H'38 on the H'B4 data
 * set, and scaled by H'43/H'64 when the pattern asks. From those come the
 * two ends of the swing, either side of H'19.
 *
 * Then the same thirteen codes the feed uses, and again most of them are a
 * fixed place rather than a proportion. The last case is the one that
 * matters: it is a plain position, walked through a repeat if there is one,
 * turned round if the pattern is mirrored, and finally interpolated between
 * the two ends by sew_interpolate.
 */
void needle_span_set(void)
{
    const u8 head = REG8(stitch_record(REG16(0x00115CB2UL)) + 0x17);
    u8 span = (u8)(REG8(0x00115D96UL) & 0x07);
    u8 trim = 0;
    u8 wide = REG8(0x00115C84UL);
    u8 lo, hi, half, idx, code, k;

    if (STITCH_SET == 0xB4 && !(REG8(0xFFFEF8UL) & 0x10)) {
        if (wide > 0x38) wide = 0x38;
    }

    /* H'20355C asks H'FFFEF5 and nothing else; V2's H'2052B2 also wants bit
     * 5 of H'11A4C8 -- H'115D94 here -- and with that the scaling never
     * happened, which left H'115CA5 three out at every pass. */
    if (!(REG8(0x00FFFEF5UL) & 0x04)) {
        wide = (u8)((short)((short)(u16)((u16)0x43 * (u16)wide)
                            / (short)0x0064));
    }

    if (wide >= 0x42 && (REG8(0xFFFEF8UL) & 0x10)) span = (u8)(span + 1);

    if (REG8(0x00115D96UL) & 0x10) {
        lo = (u8)(0x19 - (u8)(span / 2));
        hi = (u8)(lo + span);
    } else {
        hi = (u8)((u8)(span / 2) + 0x19);
        lo = (u8)(hi - span);
    }

    half = (u8)(wide / 2);
    code = REG8(0x00115DA0UL);
    idx  = (u8)((u8)(code & 0x3F) + 0xCD);

    switch (idx) {
    case 0x00:
        REG8(0x00115CA5UL) = (u8)(lo - (u8)((short)((short)(u16)
                                ((u16)half - (u16)span) / (short)2)));
        break;
    case 0x04:
        half = (u8)((short)((short)((short)(u16)((u16)0x57 * (u16)wide)
                                    / (short)0x0064)) / (short)2);
        REG8(0x00115CA5UL) = (u8)(lo - (u8)((short)((short)(u16)
                                ((u16)half - (u16)span) / (short)2)));
        break;
    case 0x05:
        half = (u8)((short)((short)((short)(u16)((u16)0x4B * (u16)wide)
                                    / (short)0x0064)) / (short)2);
        REG8(0x00115CA5UL) = (u8)(lo - (u8)((short)((short)(u16)
                                ((u16)half - (u16)span) / (short)2)));
        break;
    /* H'2035D8 is a table of THIRTEEN longwords and entries H'06 and H'07
     * both hold H'203762, which is also where the out-of-range branch at
     * H'2035C0 goes. V1 has no arm of its own for either: codes H'39 and
     * H'3A fall through to the general case. V2's H'06 is `lo - 3' and its
     * H'07 is `hi + 3', and the port had both. */
    case 0x01: REG8(0x00115CA5UL) = lo;              break;
    case 0x08: REG8(0x00115CA5UL) = 0x19;            break;
    case 0x02: REG8(0x00115CA5UL) = hi;              break;
    case 0x09:
        half = (u8)((short)((short)((short)(u16)((u16)0x4B * (u16)wide)
                                    / (short)0x0064)) / (short)2);
        REG8(0x00115CA5UL) = (u8)((u8)((short)((short)(u16)
                                ((u16)half - (u16)span) / (short)2)) + hi);
        break;
    case 0x0A:
        half = (u8)((short)((short)((short)(u16)((u16)0x57 * (u16)wide)
                                    / (short)0x0064)) / (short)2);
        REG8(0x00115CA5UL) = (u8)((u8)((short)((short)(u16)
                                ((u16)half - (u16)span) / (short)2)) + hi);
        break;
    case 0x03:
        REG8(0x00115CA5UL) = (u8)((u8)((short)((short)(u16)
                                ((u16)half - (u16)span) / (short)2)) + hi);
        break;
    case 0x0B: REG8(0xFFFEFAUL) |= 0x10; break;
    case 0x0C: break;

    default:
        REG8(0x00115CA5UL) = (u8)(code & 0x3F);

        if (REG8(0x00110CFAUL) != 0) {
            if (REG8(0x00110D0BUL) & 0x10) REG8(0x00115CA5UL) = needle_step_mirrored();
            else                          REG8(0x00115CA5UL) = needle_step();
        }

        /* H'203798 asks H'119DB2 straight off: V2's H'205524 guards the
         * flip with its run head and bit 2 of H'11A4C8. */
        k = REG8(0x00119DB2UL);
        if (k == 0x01 || k == 0x03) {
            REG8(0x00115CA5UL) = (u8)(0x32 - REG8(0x00115CA5UL));
        }

        /* H'2037CC compares the record's own byte H'17 -- read once at
         * H'203526 -- with H'14, where V2 walks the run back for its head
         * and compares with H'15, and it does not ask H'110D08 at all. */
        if ((REG8(0x00110D0CUL) & 0x80) && (REG8(0x00115D94UL) & 0x20) &&
            head != 0x14) {
            trim = 0x16;
        }

        REG8(0x00115CA5UL) = (u8)(sew_interpolate(
                                    (u8)(REG8(0x00115CA5UL) << 1), wide, trim)
                                / 2);
        break;
    }

    REG8(0x00115CA0UL) = (u8)(REG8(0x00115CA5UL) + 2);
}

/* H'205A7E. H'119DB2 made up out of the two top bits of H'FFFEF6, with
 * which bit means which decided by bit 1 of H'110D08: normally bit 6 of the
 * mode byte means H'01 and bit 7 means H'02, and with that bit up the two
 * swap over. Both bits up gives H'03 either way.
 *
 * V2's H'2079C4 is the same routine and nothing in V2 calls it; in V1 it is
 * sew_pass's fifth call, and H'119DB2 is what the interpolation, the feed
 * and sew_watch_7E1 read to know the pattern is mirrored. */
void sew_mirror_set(void)
{
    u8 first = 0x01;
    u8 second = 0x02;

    REG8(0x00119DB2UL) = 0x00;

    if (REG8(0x00110D08UL) & 0x02) {
        first = 0x02;
        second = 0x01;
    }

    if (REG8(0xFFFEF6UL) & 0x40) REG8(0x00119DB2UL) |= first;
    if (REG8(0xFFFEF6UL) & 0x80) REG8(0x00119DB2UL) |= second;
}

/* H'205AD2. A whole pass of the sewing side: the panel, the stop check, the
 * interpolation offset, the refresh tick, the mirror flags, and then -- only
 * when nothing is mid-rebuild -- the geometry that turns the current stitch
 * into the two motor positions. The other data set has no geometry of its
 * own and parks everything at H'FF.
 *
 * V2's H'207A18 calls sew_service second; V1 does not call it here at all,
 * stitch_state_init runs it instead, and has display_refresh_tick and
 * sew_mirror_set after sew_offset_set, which V2 has not got.
 *
 * The gate is bit 7 of H'110D0A, not the whole byte: H'205AEC is BTST #7
 * where V2 tests H'11A376 for non-zero.
 *
 * H'205AD2 is the address sew_params_writeback's two cases named, which is
 * why they were running this; V2's sew_params_writeback is H'2082BE and
 * nothing in V1 has been found at its address.
 */
void sew_pass(void)
{
    panel_service();
    needle_stop_service();
    sew_offset_set();
    display_refresh_tick();
    sew_mirror_set();

    /* H'205AEC. The gate skips the two geometry calls and NOTHING ELSE:
     * H'205AEE branches to H'205AF8, which is the data-set test, so the
     * other set still parks its five bytes at H'FF while a rebuild is
     * under way. The port had a return here, and with it V1's three
     * stores to H'115CA2, H'115CA3 and H'115CA4 went missing on that
     * path. */
    if (!(REG8(0x00110D0AUL) & 0x80)) {
        needle_span_set();
        feed_position_set();
    }

    if (STITCH_SET == 0xB4) {
        needle_position_apply();
        sew_limit_6BB();
    } else {
        REG8(0xFFFED1UL) = 0xFF;
        REG8(0x00115CA4UL) = 0xFF;
        REG8(0xFFFED7UL) = 0xFF;
        REG8(0x00115CA2UL) = 0xFF;
        REG8(0x00115CA3UL) = 0xFF;
    }
}

/* NOT PLACED. V2's is H'2082BE; the H'205AD2 this carried is sew_pass, and
 * nothing in this build calls it. Left as it stands, with V2's addresses,
 * until its V1 address is found -- H'11A4FC and the eight bytes above it
 * are V2's RAM and are not in analysis/unplaced_ram.md's placed set.
 *
 * The live parameters written back into the working copies.
 *
 * Eight of them are watched against the copy at H'11A4FC, and only a real
 * change is written through -- every write is a flash-backed setting for
 * that pattern, and the panel calls this on every pass.
 *
 * A change does not necessarily belong to one pattern. Byte +H'17 of a
 * descriptor marks a pattern as a continuation of the one before it, so a
 * run of them is one thing as far as the operator is concerned; the walk
 * forward and back finds the head of the run, and if the head is marked
 * H'10 the change goes to every member rather than to the one.
 */
void sew_params_writeback(u16 n)
{
    u16 first = n;
    u8  changed = 0;
    u8  count = 0;
    u8  mark;
    u8  i;

    mark = REG8(stitch_record(n) + 0x17);

    if (REG16(0x0011A506UL) != n) {
        REG8(0x0011A504UL) = 0; REG8(0x0011A503UL) = 0; REG8(0x0011A502UL) = 0;
        REG8(0x0011A501UL) = 0; REG8(0x0011A500UL) = 0; REG8(0x0011A4FFUL) = 0;
        REG8(0x0011A4FEUL) = 0; REG8(0x0011A4FDUL) = 0; REG8(0x0011A4FCUL) = 0;
    }

    if (REG8(0x00115C84UL) != REG8(0x0011A4FCUL)) {
        REG8(0x0011A4FCUL) = REG8(0x00115C84UL); changed = 1;
    }
    if (REG8(0x00115D95UL) & 0x40) {
        if (REG8(0x00FFFEE7UL) != REG8(0x0011A4FEUL)) {
            REG8(0x0011A4FEUL) = REG8(0x00FFFEE7UL); changed = 1;
        }
    } else {
        if (REG8(0x00FFFEE7UL) != REG8(0x0011A4FDUL)) {
            REG8(0x0011A4FDUL) = REG8(0x00FFFEE7UL); changed = 1;
        }
    }
    if (REG8(0xFFFEEAUL) != REG8(0x0011A4FFUL)) {
        REG8(0x0011A4FFUL) = REG8(0xFFFEEAUL); changed = 1;
    }
    if (REG8(0xFFFEECUL) != REG8(0x0011A500UL)) {
        REG8(0x0011A500UL) = REG8(0xFFFEECUL); changed = 1;
    }
    if (REG8(0x00115D95UL) & 0x40) {
        if (REG8(0xFFFEFCUL) != REG8(0x0011A502UL)) {
            REG8(0x0011A502UL) = REG8(0xFFFEFCUL); changed = 1;
        }
    } else {
        if (REG8(0xFFFEFCUL) != REG8(0x0011A501UL)) {
            REG8(0x0011A501UL) = REG8(0xFFFEFCUL); changed = 1;
        }
    }
    if (REG8(0xFFFEFBUL) != REG8(0x0011A503UL)) {
        REG8(0x0011A503UL) = REG8(0xFFFEFBUL); changed = 1;
    }
    if (REG8(0x00115D88UL) != REG8(0x0011A504UL)) {
        REG8(0x0011A504UL) = REG8(0x00115D88UL); changed = 1;
    }

    if (changed == 0 && REG16(0x0011A506UL) == n) return;

    REG16(0x0011A506UL) = n;

    do {
        n = (u16)(n + 1);
        mark = REG8(stitch_record(n) + 0x17);
    } while (mark == 0x01);

    do {
        count = (u8)(count + 1);
        n = (u16)(n - 1);
        mark = REG8(stitch_record(n) + 0x17);
    } while (mark == 0x01);

    if (mark == 0x10) {
        for (i = 0; i < count; i++) {
            stitch_params_set(0, n,
                              1, REG8(0x00115C84UL), 1, REG8(0x00FFFEE7UL),
                              1, REG8(0xFFFEEAUL), 1, REG8(0xFFFEECUL),
                              1, REG8(0xFFFEFCUL), 1, REG8(0xFFFEFBUL),
                              1, REG8(0x00115D88UL));
            n = (u16)(n + 1);
        }
    } else {
        stitch_params_set(0, first,
                          1, REG8(0x00115C84UL), 1, REG8(0x00FFFEE7UL),
                          1, REG8(0xFFFEEAUL), 1, REG8(0xFFFEECUL),
                          1, REG8(0xFFFEFCUL), 1, REG8(0xFFFEFBUL),
                          1, REG8(0x00115D88UL));
    }
}

/* H'204FBE. Once H'110D28 has counted past the word at H'110CFC, three of
 * the numbers the panel shows get bit 7 set. That bit is what tells the
 * display the value has been refreshed rather than left over.
 *
 * V2's H'206ECC compares against the literal H'03E8; V1 reads the interval
 * out of H'110CFC. The entry is H'204FBE, two bytes before the PUSH.W R6
 * the cases named, and the two bytes are a PUSH.W R5 -- so every case was
 * entering past half the prologue. That address was also home_state_b's,
 * which is how the two came to collide; see app_queue.c. */
void display_refresh_tick(void)
{
    u8 v;

    if (REG16(0x00110D28UL) < REG16(0x00110CFCUL)) return;

    REG16(0x00110D28UL) = 0;
    REG8(0xFFFEE5UL) = (u8)(REG8(0xFFFEE5UL) + 0x80);
    REG8(0xFFFEE8UL) = (u8)(REG8(0xFFFEE8UL) + 0x80);
    REG8(0xFFFEEDUL) = (u8)(REG8(0xFFFEEDUL) + 0x80);

    v = REG8(0x00110D05UL);
    if (v & 0x40) REG8(0x00110D05UL) = (u8)(v & ~0x40);
}

/* H'202EEA. The two parameters handed to the panel.
 *
 * V2 scales and then clamps H'FFFEE7 against itself; V1 writes H'FFFEE4 from
 * H'115C84 -- through sew_display_scale on the H'B4 data set, straight
 * otherwise -- and clamps H'FFFEE7 from H'115C86. The C had V2's addresses
 * on both halves: H'11A3AD where V1 reads H'115D97, and H'FFFEE8 where it
 * writes H'FFFEE5.
 *
 * H'202F0C stores sew_display_scale's return into H'FFFEE4; that routine
 * does not write it.
 */
void display_params_publish(void)
{
    u8 v;

    if (STITCH_SET == 0xB4 && !(REG8(0x00FFFEF8UL) & 0x10)) {
        REG8(0x00FFFEE4UL) = sew_display_scale(REG8(0x00115C84UL));
    } else {
        REG8(0x00FFFEE4UL) = REG8(0x00115C84UL);
        REG8(0x00FFFEE5UL) = (u8)((u8)(REG8(0x00FFFEE5UL) & 0x80) |
                                  REG8(0x00115D97UL));
    }

    v = REG8(0x00115C86UL);
    if (v > 0x64) REG8(0x00FFFEE7UL) = 0x64;
    else          REG8(0x00FFFEE7UL) = v;
}

/* H'207AEA. The widest the needle may swing, which depends on which presser
 * foot is fitted -- H'FFFEEA is the foot, one to eight -- and on which data
 * set the machine is running. Three tables, one per set, and a foot outside
 * the range means no limit beyond the pattern's own.
 *
 * The argument says whether this is a fresh selection. On a fresh one the
 * width is left alone; otherwise a foot that has just appeared pulls the
 * width back to what the pattern asks for, which is what stops a wide stitch
 * being sewn into a narrow foot.
 */
static const u8 sew_width_alt[8]  = { 0x4D, 0x4B, 0x3F, 0x33,
                                      0x26, 0x1A, 0x0E, 0x00 };
static const u8 sew_width_setA[8] = { 0x3A, 0x3C, 0x28, 0x14,
                                      0x00, 0x00, 0x00, 0x00 };
static const u8 sew_width_setB[8] = { 0x23, 0x24, 0x18, 0x0C,
                                      0x00, 0x00, 0x00, 0x00 };

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Nothing in the C calls it. The note on sew_service at H'205E70 names it
 * as one of the four routines V2 calls from nowhere but its own 243
 * instructions, so with those gone V1 reaches none of them.
 *
 * AND THE ADDRESS IS WRONG. H'207AEA in V1 is the tail of a sensor
 * routine -- it writes H'FFFD30, H'0A0000, H'119DDA, H'57FF92 and
 * H'FFFEDF and returns -- not this. H'11A37C and H'11A37D, the two limits
 * it works through, are addresses V1's image never names, and the three
 * tables below hold the same eight caps as sew_mode_arbitrate's, which is
 * the routine V1 does the job in.
 */
void sew_width_limit_set(u8 fresh)
{
    u8 foot = REG8(0x00FFFEEAUL);
    u8 idx  = (u8)(foot + 0xFF);
    u8 v;

    REG8(0x0011A37CUL) = REG8(0x00115D98UL);
    REG8(0x0011A37DUL) = REG8(0x00115C86UL);

    if (foot != 0) {
        REG8(0x00110D0DUL) |= 0x01;
        if (fresh == 0) REG8(0xFFFEEAUL) = 0x05;
        REG8(0x00FFFEEAUL) = 0x05;
    }

    if (idx <= 0x07) {
        if (REG8(0xFFFEF8UL) & 0x10)   REG8(0x0011A37CUL) = sew_width_alt[idx];
        else if (STITCH_SET == 0xAA)   REG8(0x0011A37CUL) = sew_width_setA[idx];
        else                           REG8(0x0011A37CUL) = sew_width_setB[idx];
        return;
    }

    REG8(0x0011A37CUL) = REG8(0x00FFFEE6UL);

    v = REG8(0x00110D0DUL);
    if (!(v & 0x01)) return;
    REG8(0x00110D0DUL) = (u8)(v & ~0x01);
    if (fresh != 0) return;

    REG8(0x00115C84UL) = REG8(0x00115D97UL);
    REG8(0x00115C84UL) = REG8(0x00115D97UL);
    sew_param_a_set(REG8(0x00115D97UL));
    REG8(0x00FFFEEAUL) = (u8)(REG8(0x00115D9BUL) & 0x0F);
    REG8(0xFFFEEAUL) = (u8)(REG8(0x00115D9BUL) & 0x0F);
}

/* H'2022B4. The variant walked on, and the stop points watched.
 *
 * The handwheel position is the BYTE at H'FFFEF2 throughout, and the gate
 * is a plain comparison against H'CC: V2 works a span out from two bus
 * bytes and compares a word at H'11A4BA against it, and asks H'115D95 as
 * well. The four stop points are the bytes H'115D8A to H'115D8D, not V2's
 * words at H'11A4BA to H'11A4C0; each arm answers one of them and H'FA,
 * and nothing is written to H'11A375.
 *
 * Bit 0 of H'FFFEF8 splits the routine in two. With it up the walk is
 * driven by the count at H'110CFE and the state at H'115D89 remembers
 * where in the four it is; with it down the variant steps on by itself and
 * the stop points are set from the position.
 */
void variant_advance(void)
{
    const u8 now = REG8(0x00FFFEF2UL);
    u8 st;

    if (REG8(0x00FFFEFDUL) == 0x02) return;

    if (!(REG8(0x00110D04UL) & 0x08) && !(REG8(0x00110D09UL) & 0x20)) {
        if (now < 0xCC) return;
    }

    if (REG8(0x00FFFEF8UL) & 0x01) {
        if (REG8(0x00110D09UL) & 0x20) {
            REG8(0x00110D09UL) &= (u8)~0x20;
            REG8(0x00115D84UL) = (u8)(REG8(0x00115D84UL) + 1);
            if (REG8(0x00115D84UL) >= REG8(0x00115D86UL)) {
                REG8(0x00115D84UL) = 0x00;
            }

            if (REG16(0x00110CFEUL) >= 0x0002) {
                if (REG8(0x00115D89UL) == 0x01) {
                    REG16(0x00110D00UL) = REG16(0x00110CFEUL);
                    REG8(0x00115D89UL) = 0x00;
                } else {
                    REG16(0x00110D02UL) = REG16(0x00110CFEUL);
                    REG8(0x00115D89UL) = 0x01;
                    REG8(0x00110D04UL) |= 0x08;
                    REG8(0x00FFFEFAUL) |= 0x80;
                }
                REG16(0x00110CFEUL) = 0x0000;
            }
            return;
        }

        if (REG8(0x00115D89UL) == 0x00) {
            if ((u16)(REG16(0x00110CFEUL) + 1) >= REG16(0x00110D02UL)) {
                REG8(0x00115D89UL) = 0x01;
                variant_step();
                REG16(0x00110CFEUL) = 0x0000;
            }
            return;
        }

        if ((u16)(REG16(0x00110CFEUL) + 1) >= REG16(0x00110D00UL)) {
            REG8(0x00115D89UL) = 0x00;
            variant_step();
            REG16(0x00110CFEUL) = 0x0000;
        }
        return;
    }

    if (!(REG8(0x00110D04UL) & 0x08)) {
        REG8(0x00110D09UL) &= (u8)~0x20;
        REG8(0x00115D84UL) = (u8)(REG8(0x00115D84UL) + 1);
        if (REG8(0x00115D84UL) >= REG8(0x00115D86UL)) REG8(0x00115D84UL) = 0;

        if (now >= 0x22) {
            REG8(0x00110D04UL) |= 0x08;
            REG8(0x00FFFEFAUL) |= 0x80;
            REG8(0x00115D8DUL) = (u8)(now - 1);
            REG8(0x00115D8BUL) = (u8)(now - 1);
            REG8(0x00115D88UL) =
                (u8)((u8)(now - 1) - REG8(0x00115D8AUL));
            REG8(0x00115D89UL) = 0x02;
        }
        return;
    }

    st = REG8(0x00115D89UL);
    if (st == 0x00) {
        if (now <= REG8(0x00115D8AUL) || now >= 0xFA) {
            REG8(0x00115D89UL) = (u8)(st + 1);
            variant_step();
        }
    } else if (st == 0x01) {
        if (now >= REG8(0x00115D8BUL) && now <= 0xFA) {
            REG8(0x00115D89UL) = (u8)(st + 1);
            variant_step();
        }
    } else if (st == 0x02) {
        if (now <= REG8(0x00115D8CUL) || now >= 0xFA) {
            REG8(0x00115D89UL) = (u8)(st + 1);
            variant_step();
        }
    } else if (st == 0x03) {
        if (now >= REG8(0x00115D8DUL) && now <= 0xFA) {
            REG8(0x00115D89UL) = 0x00;
            variant_step();
        }
    } else {
        REG8(0x00115D89UL) = 0x00;
    }
}

/* ---- the main motor's state machine -------------------------------------
 * H'FFFEC6 is what the motor is doing: 0 stopped, 1 running, 2 slowing, 3
 * hunting for the needle-up position, 4 braking, 5 the winder, 6 the
 * thread cutter. H'119E02 is how long it has been in that state, counted by
 * the timer handler, and H'119E00 the speed it is being asked for.
 *
 * ITU channel 3 is the position sensor's input capture; channel 4 is the
 * PWM. Both are stopped while their registers are changed, which is why
 * TSTR bit 4 goes down and up around every write to GRA4.
 */

/* H'20ADB6, H'20ADC0. The PWM's compare-match A interrupt, which is what
 * drives the winder, on and off with the mask up. */
void pwm4_matcha_on(void)
{
    __asm__ volatile("orc #0xc0,ccr" ::: "cc", "memory");
    TIER4 |= 0x01;
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
}

void pwm4_matcha_off(void)
{
    __asm__ volatile("orc #0xc0,ccr" ::: "cc", "memory");
    TIER4 &= (u8)~0x01;
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
}

/* H'20ADCA. ITU channel 3 set up to capture the position sensor. */
void position_capture_init(void)
{
    u8 v;

    TSNC &= (u8)~0x08;
    TMDR &= (u8)~0x08;
    TOER = (u8)(TOER & 0xF6);
    REG8(0xFFFF82UL) = 0x28;          /* TCR3: count at the clock */

    v = (u8)(PBDDR_SHADOW & ~0x01);
    PBDDR = v;
    PBDDR_SHADOW = v;
    PBDR &= (u8)~0x01;

    REG8(0xFFFF83UL) = 0x55;          /* TIOR3: capture on both edges */
    REG16(0xFFFF88UL) = 0xFFFF;       /* GRA3 */
    REG16(0xFFFF8AUL) = 0xFFFF;       /* GRB3 */
    REG8(0xFFFF84UL) = 0x00;          /* TIER3 */
    TSTR |= 0x08;
}

/* H'20AE0E, H'20AE3E. The capture interrupts on and off. */
void position_capture_on(void)
{
    position_capture_init();
    REG8(0x00119E04UL) |= 0x10;
    REG16(0xFFFECEUL) = 0;
    REG8(0x00119E01UL) = 0;
    __asm__ volatile("orc #0xc0,ccr" ::: "cc", "memory");
    REG8(0xFFFF84UL) |= 0x01;
    REG8(0xFFFF84UL) |= 0x04;
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
}

void position_capture_off(void)
{
    __asm__ volatile("orc #0xc0,ccr" ::: "cc", "memory");
    REG8(0xFFFF84UL) &= (u8)~0x01;
    REG8(0xFFFF84UL) &= (u8)~0x04;
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
}

/* H'20AFCC. The brake, off and straight back on -- a pulse on P6 bit 2. */
void motor_brake_pulse(void)
{
    P6DR &= (u8)~0x04;
    P6DR |=        0x04;
}

/* H'20AEE0. The speed out to the PWM. Below H'0A the mark is parked past
 * the period, which is off; above it the mark is worked back from the
 * period, and there are two scales because the period itself differs
 * between the sewing motor and the winder. */
void main_motor_speed_set(u8 speed)
{
    TSTR &= (u8)~0x10;

    if (speed < 0x0A) {
        GRA4 = 0x2B98;
    } else if (GRB4 == 0x2B34) {
        GRA4 = (u16)(0x2B34 - (u16)((u16)((u16)speed - 1) * (u16)0x002B));
    } else {
        GRA4 = (u16)(0x0E67 - (u16)((u16)((u16)speed - 1) * (u16)0x000E));
    }

    TSTR |= 0x10;
}

/* H'20AFD6. One pass of the state machine. */
void main_motor_service(void)
{
    u8 mode = REG8(0xFFFEC0UL);
    u8 st, v;

    main_motor_speed_set(REG8(0x00119E00UL));

    st = REG8(0xFFFEC6UL);

    if (st == 0x00) {
        P4DR |= 0x01;
        REG8(0x00119E00UL) = 0;

        if (REG8(0xFFFEC7UL) & 0x80) {
            if (REG8(0xFFFEC3UL) != 0) {
                REG8(0xFFFEC6UL) = 0x06;
                motor_brake_pulse();
                P4DR &= (u8)~0x01;
                position_capture_on();
                REG16(0x00119E02UL) = 0;
                return;
            }
        /* H'20B02E. The winder bit alone: there is no second test. V2 asks
         * bit 0 of H'FFFEC4 and H'110C98 against H'0B first -- the module
         * holding the motor -- and the port had it in both of the two
         * places V2 does, here and in state H'05. */
        } else if (REG8(0xFFFEC7UL) & 0x01) {
            GRA4 = 0x2B98;
            P4DR |= 0x01;
            TSTR &= (u8)~0x10;
            TMDR &= (u8)~0x10;
            TSTR |=        0x10;
            REG8(0xFFFEC6UL) = 0x05;
        } else if (REG8(0xFFFEC3UL) == 0x01) {
            REG8(0xFFFEC6UL) = 0x03;
            P4DR &= (u8)~0x01;
            motor_brake_pulse();
            REG8(0x00119E04UL) |= 0x04;
            REG16(0x00119E02UL) = 0;
        } else if (REG8(0xFFFEC3UL) >= 0x03 && REG8(0xFFFEC3UL) <= 0x05) {
            REG8(0xFFFEC6UL) = 0x01;
            P4DR &= (u8)~0x01;
            motor_brake_pulse();
        }
        REG16(0x00119E02UL) = 0;
        return;
    }

    if (st == 0x01) {
        REG8(0x00119E00UL) = REG8(0xFFFEC8UL);
        if (REG8(0xFFFEC7UL) & 0x40) {
            REG8(0xFFFEC6UL) = 0x02;
            P4DR |= 0x01;
        } else if (REG8(0xFFFEC3UL) < 0x03) {
            REG8(0xFFFEC6UL) = 0x02;
            P4DR |= 0x01;
        } else if (adc_get_result(3) >= 0x32) {
            /* still turning: nothing to do */
        } else {
            if (REG16(0x00119E02UL) > 0x1388) {
                REG8(0xFFFEC6UL) = 0x04;
                P4DR |= 0x01;
                motor_brake_pulse();
            }
            return;
        }
        REG16(0x00119E02UL) = 0;
        return;
    }

    if (st == 0x02) {
        REG8(0x00119E00UL) = REG8(0xFFFECAUL);
        if (adc_get_result(5) < 0x16) {
            REG8(0xFFFEC6UL) = 0x03;
            P4DR &= (u8)~0x01;
            REG16(0x00119E02UL) = 0;
        } else if (REG16(0x00119E02UL) > 0x03E8) {
            REG8(0xFFFEC6UL) = 0x03;
            P4DR &= (u8)~0x01;
            REG16(0x00119E02UL) = 0;
        } else if (REG8(0xFFFEC3UL) == 0x03 && !(REG8(0xFFFEC7UL) & 0x40)) {
            REG8(0xFFFEC6UL) = 0x01;
            P4DR &= (u8)~0x01;
        }
        return;
    }

    if (st == 0x03) {
        REG8(0x00119E00UL) = REG8(0xFFFECAUL);

        if (REG16(0x00119E02UL) > 0x0028) {
            if ((REG8(0xFFFEC7UL) & 0x02) || (REG8(0x00119E04UL) & 0x04)) {
                v = REG8(0x00119E04UL);
                if (v & 0x01) {
                    if (mode == 0x04) {
                        REG8(0x00119E04UL) = (u8)(v & ~0x07);
                        P4DR |= 0x01;
                        motor_brake_pulse();
                        REG8(0xFFFEC6UL) = 0x04;
                    }
                } else if (mode == 0x06) {
                    REG8(0x00119E04UL) = (u8)(v | 0x01);
                }
            }
            if ((REG8(0xFFFEC7UL) & 0x04) || (REG8(0x00119E04UL) & 0x04)) {
                v = REG8(0x00119E04UL);
                if (v & 0x02) {
                    if (mode == 0x02) {
                        REG8(0x00119E04UL) = (u8)(v & ~0x07);
                        P4DR |= 0x01;
                        motor_brake_pulse();
                        REG8(0xFFFEC6UL) = 0x04;
                    }
                } else if (mode == 0x01) {
                    REG8(0x00119E04UL) = (u8)(v | 0x02);
                }
            }
        }

        if (REG16(0x00119E02UL) > 0x03E8) {
            P4DR |= 0x01;
            motor_brake_pulse();
            REG8(0xFFFEC6UL) = 0x04;
            REG8(0x00119E04UL) &= (u8)~0x04;
        }
        if (REG8(0xFFFEC3UL) > 0x02 && !(REG8(0xFFFEC7UL) & 0x40)) {
            REG8(0xFFFEC6UL) = 0x01;
            P4DR &= (u8)~0x01;
            REG8(0x00119E04UL) &= (u8)~0x04;
        }
        return;
    }

    if (st == 0x04) {
        P4DR &= (u8)~0x01;
        REG16(0x00119E02UL) = 0;
        REG8(0x00119E00UL) = 0;
        if (REG8(0xFFFEC3UL) == 0) REG8(0xFFFEC6UL) = 0x00;
        return;
    }

    if (st == 0x05) {
        v = REG8(0xFFFEC8UL);
        if (v > 0x0A && !(REG8(0x00119E04UL) & 0x20)) {
            TSTR &= (u8)~0x10;
            pwm4_matcha_on();
            TSTR |= 0x10;
            REG8(0x00119E04UL) |= 0x20;
        }
        if (REG8(0xFFFEC8UL) <= 0x0A) {
            TSTR &= (u8)~0x10;
            pwm4_matcha_off();
            TSTR |= 0x10;
            REG8(0x00119E04UL) &= (u8)~0x20;
        }
        v = REG8(0xFFFEC8UL);
        REG8(0x00119E00UL) = (v > 0xDC) ? 0xDC : v;
        REG16(0x00119E02UL) = 0;

        /* H'20B34C, the same again: the winder bit gone is the whole test. */
        if (!(REG8(0xFFFEC7UL) & 0x01)) {
            REG8(0x00119E04UL) &= (u8)~0x20;
            GRA4 = 0x2B98;
            TSTR &= (u8)~0x10;
            pwm4_matcha_off();
            PBDR &= (u8)~0x08;
            TMDR |= 0x10;
            TSTR |= 0x10;
            REG8(0xFFFEC6UL) = 0x04;
        }
        return;
    }

    if (st == 0x06) {
        REG8(0x00119E00UL) = REG8(0xFFFEC8UL);
        REG8(0xFFFECDUL) = (u8)((u32)((u32)(u16)(0x012C -
                                (u16)adc_get_result(3)) *
                                (u32)REG16(0xFFFECEUL)) / 0x03F0UL);
        if (!(REG8(0xFFFEC7UL) & 0x80)) {
            REG8(0xFFFEC6UL) = 0x04;
            P4DR |= 0x01;
            motor_brake_pulse();
            position_capture_off();
        } else {
            REG16(0x00119E02UL) = 0;
        }
    }
}

/* Puts a message up. The front end of the display subsystem, and its own
 * part -- see the README. */

/* H'205E70. The whole of "make the machine agree with what is selected".
 *
 * THIRTY-FOUR instructions. V2's is 243 and 31 of V1's line up, so the
 * pairing is right and the C was carrying 209 instructions this build has
 * not got: `H'110D0A = 0`, both of the big `H'110D08 & H'02` blocks, and
 * with them sew_params_capture, sew_width_limit_set, sew_limits_apply and
 * sew_params_clamp -- four routines V2 calls from nowhere else, so V1 never
 * reaches any of them. sew_params_capture alone held five of the collapsed
 * stores halftrans.py reports.
 *
 * It matters out of proportion to its size: plot_pixel and mem_fill call
 * service_hook, service_hook calls service_tick and service_tick calls
 * this, so every drawing operation in the application ran all 243
 * instructions of V2's version and scattered RAM before putting a pixel
 * down. See analysis/service_tick_chain.md.
 *
 *   H'205AD6  a routine at H'201ED2 in sew_pass's second slot -- V1 hoists
 *             sew_service out of sew_pass into here and puts that there
 *             instead.
 * H'205ED6's routine at H'205DFA is now stitch_working_refresh, and the
 * H'204860 it calls is sew_params_to_working; both are in app_queue.c beside
 * sew_params_from_working, whose inverse the second one is. One thing V1
 * does that is still not written:
 *
 * V1 asks the two H'FFFEF7 bits together and clears both in one arm; V2 and
 * the C ask them separately and show H'09 for one and H'1C for the other.
 */
void stitch_state_init(void)
{
    sew_running_flags();
    sew_params_scale_for_mode();

    if (REG8(0xFFFEC4UL) & 0x01) {
        sew_mechanism_service();
    } else {
        if ((REG8(0xFFFEF7UL) & 0x02) || (REG8(0xFFFEF7UL) & 0x04)) {
            if (REG8(0x00110D04UL) & 0x80) {
                REG8(0xFFFEC7UL) |= 0x40;
            } else {
                message_show(0x0009);
                REG8(0xFFFEF7UL) &= (u8)~0x02;
                REG8(0xFFFEF7UL) &= (u8)~0x04;
            }
        }
        sew_pass();
        sew_service();
    }

    if (REG16(0x00115CB2UL) != 0) stitch_working_refresh();

    sew_mode_arbitrate();
    sew_counters_service();
    display_params_publish();
}
