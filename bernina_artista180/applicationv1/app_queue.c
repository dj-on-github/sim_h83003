/* The artista 180 application, rebuilt in C: the queue, stepping through
 * it, and stopping in the right place.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

static u32 queue_entry(u16 i)
{
    return QUEUE + (u32)(u16)((u16)0x000D * i);
}

/* H'201846. The first two bytes of an entry, as a word. Callers mask it
 * with H'03FF to get the pattern number. */
u16 queue_entry_ref(u16 i)
{
    u32 e = queue_entry(i);

    return (u16)((u16)REG8(e) | (u16)((u16)REG8(e + 1) << 8));
}

/* H'203C52. The queue entry at the current position unpacked into the live
 * parameters.
 *
 * EIGHTY-FOUR instructions, and not one of them touches H'110CEA, H'110CF0
 * or H'110CF4 -- those belong to stitch_begin, which is the other half of
 * the pairing functions.txt had the wrong way round. V1 reads the
 * thirteen-byte entry:
 *
 *   +1  bits 6 and 7 go to H'FFFEF6; bits 2..5 to H'FFFEEA
 *   +2  H'115C86, and twice it to H'119DB4
 *   +3  H'115C84, and twice it to H'119DB3
 *   +4  bit 7 to H'FFFEF5 bit 2; H'FFFEEC is masked with H'3F on the way
 *   +5  H'FFFEFB        +6  H'FFFEFC
 *   +7  bits 0..1 and bit 3 to H'FFFEF5, bits 4..7 to H'FFFEF9
 *
 * and ends with H'FFFEEB at H'01. The port had V2's H'205B68 here -- which
 * is V2's stitch_begin, the routine that works out the two ends the stitch
 * fetch walks between -- and wrote H'119DB2, H'115DA1, H'11A4E8, H'11A4EC
 * and H'110CFA, none of which V1 touches.
 *
 * The entry is H'203C52, not the H'203C56 the cases named: V1 opens with a
 * PUSH.L ER3 that V2 has not got, so entering four bytes in left a
 * longword on the stack and the original never returned.
 */
void queue_entry_unpack(void)
{
    const u32 e = queue_entry(QUEUE_POS);
    u8 b;

    b = REG8(e + 0x01);
    if (b & 0x40) REG8(0xFFFEF6UL) |=        0x40;
    else          REG8(0xFFFEF6UL) &= (u8)~0x40;
    if (b & 0x80) REG8(0xFFFEF6UL) |=        0x80;
    else          REG8(0xFFFEF6UL) &= (u8)~0x80;
    REG8(0xFFFEEAUL) = (u8)((u8)(b & 0x3C) >> 2);

    REG8(0x00115C86UL) = REG8(e + 0x02);
    REG8(0x00119DB4UL) = (u8)(REG8(e + 0x02) << 1);
    REG8(0x00115C84UL) = REG8(e + 0x03);
    REG8(0x00119DB3UL) = (u8)(REG8(e + 0x03) << 1);

    b = REG8(e + 0x04);
    REG8(0xFFFEECUL) = (u8)(REG8(0xFFFEECUL) & 0x3F);
    if (b & 0x80) REG8(0xFFFEF5UL) |=        0x04;
    else          REG8(0xFFFEF5UL) &= (u8)~0x04;

    REG8(0xFFFEFBUL) = REG8(e + 0x05);
    REG8(0xFFFEFCUL) = REG8(e + 0x06);

    b = REG8(e + 0x07);
    {
        u8 v = (u8)((u8)(REG8(0xFFFEF5UL) & 0xFC) | (u8)(b & 0x03));

        REG8(0xFFFEF5UL) = v;
        if (b & 0x08) v = (u8)(v | 0x10);
        else          v = (u8)(v & ~0x10);
        REG8(0xFFFEF5UL) = v;
    }

    REG8(0xFFFEF9UL) =
        (u8)((u8)(REG8(0xFFFEF9UL) & 0x0F) | (u8)(b & 0xF0));
    REG8(0xFFFEEBUL) = 0x01;
}

/* The pattern an entry names, with the per-entry offset at byte H'0A added.
 * Every accessor call in this layer goes through this. */
static u16 queue_pattern(u16 i)
{
    return (u16)((u16)(queue_entry_ref(i) & 0x03FF) +
                 (u16)REG8(queue_entry(i) + 0x0A));
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere, and H'203564 is V2's: V1 does not call that
 * address and the byte it would read comes through pattern_byte, which is
 * V2's as well.
 *
 * Bit 2 of the pattern's byte 6. */
u8 pattern_is_group(u16 n)
{
    return (u8)(pattern_byte(n, 0x0006) & 0x04);
}

/* H'2018CC. Four bits, and the third of them is bit 5 of H'FFFEC4.
 *
 * V2's three routines here -- H'20348C, H'20345A and H'203502 -- all touch
 * bit 1 of H'114D81 in that slot, and the port read that as H'110D07 bit 1
 * because that is where H'114D81 lands everywhere else. H'2018EA, H'2018B8
 * and H'201980 are all BCLR/BSET #5 on H'FFFEC4. */
void queue_flags_reset(void)
{
    REG8(0x00110D08UL) &= (u8)~0x08;
    REG8(0x00110D0AUL) &= (u8)~0x10;
    REG8(0xFFFEC4UL) &= (u8)~0x20;
    REG8(0x00110D0AUL) |=        0x20;
}

/* H'201ABC. Walks back from the current position to the start of its group
 * and records it. The entry that stops the walk is the group marker, or the
 * very first position, and what is recorded is the position AFTER it --
 * H'201AEC is an INC.W before the store. The C recorded the position itself
 * and asked the question twice, once before the loop and again inside it,
 * which is one queue_entry_ref more than the original makes. */
void queue_group_start(void)
{
    u16 i = QUEUE_POS;

    while (i >= QUEUE_FIRST) {
        if ((queue_entry_ref(i) & 0x03FF) == QUEUE_END || i == QUEUE_FIRST) {
            QUEUE_GROUP = (u16)(i + 1);
            return;
        }
        i = (u16)(i - 1);
    }
}

/* H'201994. Once every H'65 passes, walks the queue from the start of the
 * current group and decides bit 7 of H'110D0C.
 *
 * Each entry's pattern number is its first word masked with H'03FF plus its
 * byte H'0A, and what is asked of it depends on bytes H'08 and H'09: when
 * both are nought, the catalogue's byte H'17 for that pattern deciding
 * (H'14 raises the bit), and otherwise the number itself, H'0226..H'0248
 * raising it. Either way the bit going up ends the walk and the bit coming
 * down carries on to the next entry.
 *
 * V2's H'203580 starts at the entry AFTER the group start, clears the bit
 * and sets H'FFFEEB to H'01 before the walk, asks pattern_is_group and
 * stitch_run_head rather than reading the bytes, and writes H'28 into
 * H'FFFEEB for a group. V1 writes H'FFFEEB nowhere and has no pre-clear.
 *
 * The test that ends the walk is the CURRENT position's entry, not the one
 * being looked at: H'2019D6 reads H'FFFEFE inside the loop. So the walk
 * either runs to H'1158D2 or does not start.
 */
void queue_scan_service(void)
{
    u16 i;

    if (REG8(0x00119DB5UL) < 0x64) {
        REG8(0x00119DB5UL)++;
        return;
    }

    REG8(0x00119DB5UL) = 0;

    for (i = QUEUE_GROUP; i <= QUEUE_LAST; i++) {
        const u32 e = queue_entry(i);
        u16 n;

        if ((queue_entry_ref(QUEUE_POS) & 0x03FF) == QUEUE_END) return;

        n = (u16)((u16)(queue_entry_ref(i) & 0x03FF) + (u16)REG8(e + 0x0A));

        if ((u16)((u16)REG8(e + 0x08) + (u16)REG8(e + 0x09)) != 0) {
            if (n >= 0x0226 && n <= 0x0248) {
                REG8(0x00110D0CUL) |= 0x80;
                return;
            }
        } else {
            if (REG8(stitch_record(n) + 0x17) == 0x14) {
                REG8(0x00110D0CUL) |= 0x80;
                return;
            }
        }
        REG8(0x00110D0CUL) &= (u8)~0x80;
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it, H'206966 is V2's and
 * lands mid-routine in V1, and the job itself is V2's. V1 sets H'115D97 in
 * exactly one place -- H'200DE4, inside pattern_defaults_load -- and takes
 * it out of the pattern's ten-byte FLASH record, not out of the catalogue.
 * The three `x = x' self-assignments below are halftrans.py's signature for
 * a store the port could not place, and H'11A3AD is V2's RAM: V1 names it
 * nowhere.
 *
 * It is the last live caller the stitch_param readers had; with it gone the
 * whole family below pattern_byte is unreachable too.
 *
 * The pattern's parameters into the live set, three of them fetched from
 * the catalogue rather than the queue. */
void sew_params_from_pattern(void)
{
    u16 n;

    REG8(0xFFFEEAUL) = REG8(0x00FFFEEAUL);
    REG8(0x00115C84UL) = REG8(0x00115C84UL);
    sew_param_a_set(REG8(0x00115C84UL));

    n = queue_pattern(QUEUE_POS);
    REG8(0x00115D97UL) = stitch_param_1(n, 0);
    REG8(0x00115D97UL) = REG8(0x00115D97UL);

    REG8(0xFFFEE6UL) = REG8(0x00115D98UL);
    REG8(0x00FFFEE7UL) = REG8(0x00115DA1UL);
    sew_param_b_set(REG8(0x00115DA1UL));

    n = queue_pattern(QUEUE_POS);
    REG8(0x00115D99UL) = stitch_param_2(n, 0);
    REG8(0x0011A3ADUL) = REG8(0x00115D99UL);

    REG8(0xFFFEE9UL) = REG8(0x00115C86UL);
    REG8(0xFFFEECUL) = REG8(0x00FFFEECUL);

    n = queue_pattern(QUEUE_POS);
    REG8(0x00115D9DUL) = stitch_param_5(n, 0);
}

/* H'20426C. Bit 5 of H'FFFEC1 is a lamp. Depending on the pattern it is
 * held on, blinked, or left off, and H'115CC1 counts the blink. */
void sew_lamp_service(void)
{
    u8 v;

    /* Two ways to be held on, and they share their tail: the current stitch
     * asking for it, or the pattern asking for it while nothing else has a
     * claim. Everything below is the blinking.
     *
     * V2 asks bit 4 of H'114D82 on both ways in -- H'206286 and H'2062AE --
     * and V1 asks it on neither: H'204278 is a BNE straight to the tail. */
    if ((REG8(0x00115DA0UL) & 0x40) ||
        ((REG8(0x00115D96UL) & 0x80) && (REG8(0x00FFFEF5UL) & 0x10) &&
         !(REG8(0x00110D07UL) & 0x20))) {
        REG8(0xFFFEC1UL) |= 0x20;
        REG8(0x00115CC1UL) = 0;
        return;
    }

    if ((REG8(0x00FFFEF5UL) & 0x10) && (REG8(0x00110CEDUL) & 0x01)) {
        v = REG8(0xFFFEC1UL);
        if (v & 0x20) {
            REG8(0xFFFEC1UL) = (u8)(v & ~0x20);
        } else {
            REG8(0xFFFEC1UL) = (u8)(v | 0x20);
            REG8(0x00115CC1UL) = 0;
        }
        return;
    }

    if (REG8(0x00FFFEF5UL) & 0x20) {
        v = REG8(0xFFFEC1UL);
        if (v & 0x20) {
            v = (u8)(REG8(0x00115CC1UL) + 1);
            REG8(0x00115CC1UL) = v;
            if ((u8)(v - 1) >= 0x03) REG8(0xFFFEC1UL) &= (u8)~0x20;
        } else {
            REG8(0xFFFEC1UL) = (u8)(v | 0x20);
            REG8(0x00115CC1UL) = 0;
        }
    } else {
        REG8(0xFFFEC1UL) &= (u8)~0x20;
    }
}

/* H'203D96. Bit 6 of H'FFFEF5 is the request to move on to the next
 * position. Granted only while the queue is live; otherwise it just asks
 * for a redraw. */
void queue_advance(void)
{
    if (!(REG8(0x00FFFEF5UL) & 0x40)) return;

    REG8(0x00110CF8UL) = 0;
    REG8(0xFFFEF5UL) &= (u8)~0x40;

    if (!(REG8(0x00110D08UL) & 0x02)) {
        REG8(0x00115C82UL) |= 0x02;
        return;
    }

    /* H'203DC4 is MOV.W, not MOV.W/INC.W: V1 goes back to the group start
     * itself, where V2 goes to the position after it. And there is one
     * store of the pattern number, not two -- V2's second is H'11A37A. */
    QUEUE_POS = QUEUE_GROUP;
    queue_flags_reset();

    REG16(0x00115CB2UL) = queue_pattern(QUEUE_POS);

    REG8(0x00115C82UL) |= 0x01;
    REG8(0x00110D0BUL) &= (u8)~0x08;
    REG8(0x00110D08UL) |= 0x80;
}

/* H'204138. The speed ceiling, scaled by the pattern's own class: full,
 * three quarters, a half or a quarter. Below H'19 nothing is written -- the
 * ceiling is already as low as it goes. */
/* H'204138, whose first instruction past the three pushes is H'20413E.
 * The class is the low two bits of H'FFFEF5, not the byte at
 * H'11A4EC -- which is V2's RAM, named nowhere in V1 -- and the scaling is
 * BYTE arithmetic, not floating point: three quarters is (v / 4) * 3 with
 * the divide first, and the halves and quarters are plain divides. V2 does
 * all three in float. */
void sew_speed_limit_scale(void)
{
    u8 v = REG8(0x00115CC2UL);

    if (v < 0x19) return;

    switch ((u8)(REG8(0x00FFFEF5UL) & 0x03)) {
    case 0x00: break;
    case 0x01: v = (u8)((u8)(v / 4) * 3); break;
    case 0x02: v = (u8)(v / 2);           break;
    case 0x03: v = (u8)(v / 4);           break;
    default: break;
    }
    REG8(0xFFFECBUL) = v;
}

/* H'2041C0. Everything that has to be looked at once a pass.
 *
 * NINE calls. V2's H'2061D6 makes ten: it has both of the H'FFFEF9 latch
 * routines, H'20189E and H'201864, and V1 has only the one slot, which
 * holds the single routine sew_latch_7D4_7 below. */
void sew_service(void)
{
    u8 v;

    sew_repeat_service();
    queue_advance();
    sew_latch_7D4_7();
    sew_needle_stop_pin();
    sew_set_67D_5();
    sew_mode_bit_service();
    sew_watch_7E1();
    sew_speed_limit_scale();
    sew_watch_7DE();

    /* H'2041E8. Not in V2, which goes straight from the ten calls to the
     * H'115D95 block below. */
    if ((REG8(0x00110D09UL) & 0x04) && !(REG8(0x00110D04UL) & 0x80)) {
        REG8(0x00110D09UL) &= (u8)~0x04;
    }

    /* H'20420C. Three tests and TWO ways out: bit 3 down, bit 2 up or bit 1
     * up all branch to the same BCLR at H'204224, and only bit 3 alone sets
     * the bit. The port had no else on the second test, so bit 3 with bit 2
     * or bit 1 left H'FFFEFA as it stood instead of clearing it. */
    v = REG8(0x00115D95UL);
    if ((v & 0x08) && !(v & 0x04) && !(v & 0x02)) {
        REG8(0xFFFEFAUL) |= 0x08;
    } else {
        REG8(0xFFFEFAUL) &= (u8)~0x08;
    }

    /* H'204236 and H'204240 both go to the same clear at H'20424E: the bit
     * goes up only when both are set and comes down otherwise, so the second
     * test needs an else of its own. */
    if (!(REG8(0xFFFEE3UL) & 0x02)) {
        REG8(0x00110D0BUL) &= (u8)~0x04;
    } else if (REG8(0x00110D04UL) & 0x80) {
        REG8(0x00110D0BUL) |= 0x04;
    } else {
        REG8(0x00110D0BUL) &= (u8)~0x04;
    }

    /* H'204258 asks H'110D04 alone. V2's H'206266 asks H'114D82 bit 1
     * first -- H'110D08 here -- and the port kept it, which stopped the
     * queue walk from ever running. */
    if (!(REG8(0x00110D04UL) & 0x80)) queue_scan_service();
}

/* H'203280 and the two handlers its table selects between, H'2033DC and
 * H'2033E8. Seventy-eight screens, and all of them resolve to one of two
 * things: either the machine is held from sewing outright, or it is held
 * only while the queue is somewhere it should not start from.
 *
 * The two handlers share this routine's epilogue and cannot be entered on
 * their own, so they are written inline.
 */
/* H'203280 sew_mode_dispatch is not in V1.
 *
 * V2's is 195 instructions behind a 78-entry table of screens that hold the
 * machine, and its one caller is sew_running_flags. V1's sew_running_flags
 * calls H'201BFE in that slot instead -- also one caller, the same caller --
 * and H'201BFE is six instructions whose body is V2's pedal_restart_check
 * (H'2037DC) with the test dropped. So the whole table and everything it
 * decides is V2's, and what V1 does there is restart the group.
 *
 * It was worth finding. sew_mode_dispatch raises bit 5 of H'FFFEC4, the C
 * called it on every pass of sew_running_flags, and sew_running_flags runs
 * from service_tick -- which plot_pixel and mem_fill call. So the rebuild
 * set that bit before drawing anything, everywhere.
 */

/* H'201C16. Whether the machine counts as running, and whether the panel is
 * to be told. */
void sew_running_flags(void)
{
    u8 v = REG8(0xFFFEC6UL);

    if (v == 0x00 || v == 0x04 || v == 0x05) {
        REG8(0x00110D04UL) &= (u8)~0x80;
        REG8(0x00110D0DUL) &= (u8)~0x20;
    } else {
        REG8(0x00110D04UL) |= 0x80;
        /* H'201C54. The call is in here, not after the arms: only the pass
         * that first raises the bit makes it. */
        if (!(REG8(0x00110D0DUL) & 0x20)) {
            REG8(0x00110D0DUL) |= 0x20;
            pedal_restart_check();
        }
    }

    v = REG8(0xFFFEC0UL);
    if (v == 0x01 || v == 0x00) REG8(0x00115C82UL) |=        0x80;
    else                        REG8(0x00115C82UL) &= (u8)~0x80;
}

/* H'219E92. Which screen the panel is showing. Everything that has to
 * behave differently depending on where the operator is reads this. */
u16 mode_code(void)
{
    return (u16)REG8(0x00115883UL);
}

/* H'202E7A. The two parameters halved for display, and clamped at H'64.
 *
 * V2 decides whether to halve at all from a table of modes -- mode_code and
 * a dozen range tests, and the C had the whole thing. V1 has none of it:
 * H'202E7E tests STITCH_SET and H'FFFEF8 bit 4 and then branches to the next
 * instruction either way, an empty then-arm the compiler left behind, and
 * from H'202E94 it halves unconditionally.
 *
 * It also has no sew_param_a_set/sew_param_b_set on the clamped path, and
 * the second clamp writes H'115C86 alongside H'FFFEE7 -- both arms of it, at
 * H'202EC8 and H'202EDE. V2 writes H'11A3E2 at the end instead, and the port
 * put that on H'119DB3 as a self-assignment, which is what the C had:
 *
 *     REG8(0x00119DB3UL) = REG8(0x00119DB3UL);
 *     REG8(0x00119DB4UL) = REG8(0x0011A3E2UL);
 *
 * That is the signature halftrans.py looks for, in a routine that runs from
 * service_tick on every pass.
 *
 * THE NAME IS A LEFTOVER: in V1 the mode makes no difference. H'202E7E
 * reads H'57FF80, compares it with H'B4, and on a match reads bit 4 of
 * H'FFFEF8 -- and all three ways out of that, the BNE at H'202E86, the BNE
 * at H'202E90 and the BRA at H'202E92, land on H'202E94, the same
 * instruction. The test is five instructions that do nothing, which the
 * compiler left behind, so the C has none of it. That is why
 * tools/constaudit.py reports H'B4 and H'10 as missing here.
 */
void sew_params_scale_for_mode(void)
{
    u8 v;

    v = REG8(0x00119DB3UL);
    if (v > 0xC8) REG8(0x00115C84UL) = 0x64;
    else          REG8(0x00115C84UL) = (u8)(v / 2);

    v = REG8(0x00119DB4UL);
    if (v > 0xC8) {
        REG8(0x00FFFEE7UL) = 0x64;
        REG8(0x00115C86UL) = 0x64;
    } else {
        REG8(0x00FFFEE7UL) = (u8)(v / 2);
        REG8(0x00115C86UL) = (u8)(v / 2);
    }
}

/* H'201D60. The counters, and their two lifetime totals written back into
 * the settings block when the service counter has rolled. Bit 5 of
 * H'110D05 is held up around each flash write -- the same bit
 * config_block_check uses -- so nothing else touches the device while it is
 * being programmed. */
void sew_counters_service(void)
{
    sew_counters_tick();

    if (REG8(0x00110D04UL) & 0x80) return;
    if (!(REG8(0x00110D06UL) & 0x10)) return;

    REG8(0x00110D06UL) &= (u8)~0x10;

    if (REG32(0x57FF82UL) != REG32(0x00110D16UL)) {
        REG8(0x00110D05UL) |= 0x20;
        rom_flash_write((const void *)0x00110D16UL, 0x57FF82UL, 4);
        REG8(0x00110D05UL) &= (u8)~0x20;
    }
    if (REG32(0x57FF86UL) != REG32(0x00110D1AUL)) {
        REG8(0x00110D05UL) |= 0x20;
        rom_flash_write((const void *)0x00110D1AUL, 0x57FF86UL, 4);
        REG8(0x00110D05UL) &= (u8)~0x20;
    }
}

/* NOT PLACED -- H'202E7A is sew_params_scale_for_mode. The two limits the
 * variant handling worked out, put back into
 * the pattern's copy, and the live values clamped down to them. */
void sew_limits_apply(void)
{
    REG8(0x00115D98UL) = REG8(0x0011A37CUL);
    if (REG8(0x00115C84UL) > REG8(0x00115D98UL)) {
        REG8(0x00115C84UL) = REG8(0x00115D98UL);
    }

    REG8(0x00115C86UL) = REG8(0x0011A37DUL);
    if (REG8(0x00115DA1UL) > REG8(0x00115C86UL)) {
        REG8(0x00115DA1UL) = REG8(0x00115C86UL);
    }
}

/* H'20433E. The pattern's variants unpacked into the buffer.
 *
 * A pattern is not one shape but a set of them -- the same stitch at
 * different widths, or the same letter in different sizes -- and the chunk
 * loader brings the lot into H'0E0000 as one block. This walks that block:
 * byte 7 bit 7 says there is a variant table at all, byte 8 says how many
 * there are (capped at H'30), and from H'0E0014 there is a pointer per
 * variant into the block.
 *
 * Each variant is then copied up above the pointer array, packed end to
 * end, and its pointer rewritten to where it landed. The length comes out
 * of the variant's own header: a big-endian count at +H'10, two or three
 * bytes a stitch depending on bit 2 of its byte 6, plus H'13 of header.
 * H'115CC4 ends up holding the same pointers, which is the table
 * sew_variant_load reads.
 *
 * With no variant table the count is forced to one and all H'30 slots point
 * at the start of the block.
 */
void stitch_variants_build(void)
{
    u8  i;
    u32 dst, src;
    u16 len;
    u8  count;

    REG8(0x00115D84UL) = 0;

    if (!(REG8(0x0E0007UL) & 0x80)) {
        REG8(0x00115D86UL) = 0x01;
        for (i = 0; i < 0x30; i++) {
            REG32(0x00115CC4UL + (u32)(short)(u16)(i << 2)) = 0x000E0000UL;
        }
        return;
    }

    REG8(0x00119DB0UL) = REG8(0x00119DB1UL);

    /* H'204384 stores the count and nothing else; V2's H'2063AE puts the
     * block's byte H'12 into H'11A4B7 beside it. */
    REG8(0x00115D86UL) = REG8(0x0E0008UL);
    if (REG8(0x0E0008UL) > 0x30) REG8(0x00115D86UL) = 0x30;

    if (REG8(0x00115D94UL) & 0x08) return;

    i   = 0;
    src = REG32(0x0E0014UL);
    dst = 0x000E0000UL + (u32)(u16)(REG8(0x00115D86UL) << 2) + 0x14UL;

    len = (u16)((u16)((u16)REG8(src + 0x10) << 8) + (u16)REG8(src + 0x11));
    if (REG8(src + 6) & 0x04) len = (u16)((u16)(0x0003 * len) + 0x0013);
    else                      len = (u16)((u16)(len << 1)      + 0x0013);

    mem_copy((u8 *)dst, (const u8 *)src, len);
    /* H'0E0014 spelled out for i == 0 and computed in the loop below, which
     * is the same slot either way. V1 computes it both times -- ADD.L
     * #H'000E0000,ER6 then ADD.L #H'00000014,ER6 at H'2043C2 -- so its
     * listing never names the address, and tools/storeaudit.py reports
     * "the C stores to H'0E0014" that nothing in V1 appears to. It is the
     * first of the four false reports storeaudit's own header describes,
     * and the header uses this very address as its example. */
    REG32(0x0E0014UL) = dst;
    REG32(0x00115CC4UL + (u32)(short)(u16)(i << 2)) = dst;
    i++;

    count = REG8(0x00115D86UL);
    while (i < count) {
        src = REG32(0x000E0000UL + (u32)(u16)(i << 2) + 0x14UL);
        dst += (u32)len;

        len = (u16)((u16)((u16)REG8(src + 0x10) << 8) + (u16)REG8(src + 0x11));
        if (REG8(src + 6) & 0x04) len = (u16)((u16)(0x0003 * len) + 0x0013);
        else                      len = (u16)((u16)(len << 1)      + 0x0013);

        mem_copy((u8 *)dst, (const u8 *)src, len);
        REG32(0x000E0000UL + (u32)(u16)(i << 2) + 0x14UL) = dst;
        REG32(0x00115CC4UL + (u32)(short)(u16)(i << 2)) = dst;
        i++;
        count = REG8(0x00115D86UL);
    }
}

/* V2's home_state_b (H'208198) and home_state_c (H'20820C) are not in this
 * build. V1's sew_mechanism_service and sew_params_writeback both call
 * H'204FBE in home_state_b's slot, and H'204FBE is display_refresh_tick --
 * the body there counts H'110D28 and sets bit 7 on three panel numbers, not
 * a stepper state machine. home_state_c has no slot at all. So the two
 * three-step waits on H'FFFED4/H'FFFED6, the limits at H'115CA1 and
 * H'115CA2/H'115CA3, and the state bytes H'11A384/H'11A385 that went with
 * them are all V2's; their four cases named H'204FBE and were running the
 * refresh tick.
 */

/* H'205DD4. Two calls and a bit.
 *
 * V2's H'20828C calls home_state_b and home_state_c and writes H'1B into
 * H'115CA0 between them and sew_limit_6BB. V1 calls display_refresh_tick
 * and sew_limit_6BB and writes H'115CA0 nowhere -- that store was reaching
 * every service tick through stitch_state_init. */
void sew_mechanism_service(void)
{
    display_refresh_tick();
    sew_limit_6BB();
    if (!(REG8(0x00110D04UL) & 0x80)) REG8(0xFFFEC7UL) &= (u8)~0x40;
}

/* H'2057CC, H'2057E4, H'2057FC and H'20581C are the four things the panel
 * can be asked to do, and the bits in H'115C82 say which. These two have no
 * dependants and are written here; the other two need the redraw itself. */
void redraw_partial(void)
{
    REG8(0x00115C82UL) |=        0x04;
    REG8(0x00115C82UL) &= (u8)~0x08;
}

/* H'2057E4. Two bits, and six instructions. V2's H'207718 adds bit 7 of
 * H'114D82 when bit 1 of it is up; V1 does not read that byte at all. */
void redraw_pattern(void)
{
    REG8(0x00115C82UL) |=        0x01;
    REG8(0x00115C82UL) &= (u8)~0x04;
}

/* H'204618. Where in the pattern's stitch list the next stitch is, given a
 * step from the start of the group. H'115CC0 is the bytes a stitch takes --
 * two or three -- and H'110CF0 the base; a mirrored pattern counts back from
 * the base instead of forward from it. */
void needle_position_set(u8 step)
{
    u16 off;
    u8 kind = REG8(0x00119DB2UL);

    REG16(0x00110CECUL) = (u16)step;

    off = (u16)((u16)REG8(0x00115CC0UL) * (u16)step);
    if (kind == 0x02 || kind == 0x03) {
        REG16(0x00110CF2UL) = (u16)(REG16(0x00110CF0UL) - off);
    } else {
        REG16(0x00110CF2UL) = (u16)(off + REG16(0x00110CF0UL));
    }

    REG8(0x00110D07UL) |= 0x20;

    if (!((REG8(0x00110D04UL) & 0x10) && !(REG8(0x00110D08UL) & 0x02))) {
        if (!(REG8(0x00110D08UL) & 0x40)) {
            if (!(REG8(0x00110D04UL) & 0x10)) return;
            if (!(REG8(0x00110D08UL) & 0x02)) return;
            /* H'2046A4. The two are compared as they stand: MOV.W of
             * H'FFFEFE and H'115CBA and a CMP.W. V2's H'206652 takes the
             * group start plus one, and the port had that. */
            if (REG16(0x00115CBAUL) != REG16(0xFFFEFEUL)) return;
        }
    }

    REG8(0x00110D07UL) |= 0x08;
    REG8(0x00110D05UL) |= 0x08;
}

/* H'202348. A byte that belongs to the pattern as a whole rather than to
 * one variant. Bit 7 of the descriptor's kind says it comes from a table in
 * flash; otherwise the variants are searched and the last one whose byte 7
 * has bit 6 set gives it up. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'202348: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

u8 pattern_variant_flag(u16 n)
{
    u8 out = 0;
    u8 i;
    u32 p;

    if (REG8(stitch_record(n) + 0x16) & 0x80) {
        return REG8(0x57B6D8UL + (u32)(u16)(n << 2));
    }

    for (i = 1; i < REG8(0x00115D86UL); i++) {
        p = REG32(0x00115CC4UL + (u32)(short)(u16)(i << 2));
        if (REG8(p + 7) & 0x40) out = REG8(p + 0x0B);
    }
    return out;
}

/* H'2022B4. Steps the variant on by itself as the counter runs. 254
 * instructions, not yet reconstructed; it is reached only when a pattern has
 * more than one variant and bit 0 of H'115D94 is clear. */

/* Defined below, with the rest of the variant handling. */
void variant_advance(void);

/* One byte out of the current variant's stitch data. */
static u8 stitch_data_byte(u16 idx)
{
    u32 base = REG32(0x00115CC4UL +
                     (u32)(short)(u16)(REG8(0x00115D84UL) << 2));

    return REG8(base + (u32)idx);
}

/* H'202502. Reads the next four stitches out of the variant's data into
 * H'115DA0..H'115DAB, which is where the motor handlers pick them up.
 *
 * Four ways round, because a stitch is two bytes or three depending on bit 2
 * of H'115D94, and because a mirrored pattern -- H'119DB2 of 2 or 3 -- is
 * walked backwards. The index runs from H'110CF2 and wraps between stitches:
 * H'110CF4 is the far end and H'110CF0 the near one. In the three-byte
 * mirrored form the middle two bytes of each stitch come out swapped, which
 * is the mirroring itself rather than an accident of the loop.
 *
 * Ahead of all that, bit 3 of H'110D05 means "do not advance": a fixed
 * stitch is put in instead, and which one depends on how far a stop
 * sequence has got.
 *
 * The codes H'38 to H'3F in the second byte are not stitches but marks
 * against the free-running counter at H'FFFF00, and the tail turns them
 * into the four limits at H'115D8A to H'115D8D that sew_limit_overshoot
 * measures against.
 */
void stitch_fetch_next(void)
{
    u8  code = 0;
    u16 i = REG16(0x00110CF2UL);
    u8  c;
    u8  b;

    REG8(0x00115C9BUL) = REG8(0x00115DA0UL);
    REG8(0x00115C9CUL) = REG8(0x00115DA1UL);
    REG8(0x00115C9DUL) = REG8(0x00115DA2UL);

    if (REG8(0x00110D05UL) & 0x08) {
        u8 n;

        if (REG8(0x00115D94UL) & 0x80) code = REG8(0x00115C9FUL);
        else                         code = REG8(0x00115C9EUL);

        if (REG8(0x00110D08UL) & 0x10) {
            REG8(0x00115DA0UL) = code;
            REG8(0x00115DA1UL) = 0x33;
            REG8(0x00115DA2UL) = 0x00;
        } else if (REG8(0x00110D07UL) & 0x10) {
            n = REG8(0x00115C93UL);
            if (n != 0x02 && n <= 0x04) {
                REG8(0x00115DA0UL) = code;
                REG8(0x00115DA1UL) = 0x33;
                REG8(0x00115DA2UL) = 0x00;
            } else if (n == 0x02) {
                REG8(0x00115DA0UL) = code;
                REG8(0x00115DA1UL) = 0x34;   /* V2 has H'B4 here */
                REG8(0x00115DA2UL) = 0x00;
            }
        } else if (REG8(0x00110D07UL) & 0x08) {
            n = REG8(0x00115C93UL);
            if (n != 0x02 && n <= 0x04) {
                REG8(0x00115DA0UL) = REG8(0x00115C9EUL);
                REG8(0x00115DA1UL) = 0x33;
                REG8(0x00115DA2UL) = 0x00;
            } else if (n == 0x02) {
                REG8(0x00115DA0UL) = REG8(0x00115C9EUL);
                REG8(0x00115DA1UL) = 0x34;   /* V2 has H'B4 here */
                REG8(0x00115DA2UL) = 0x00;
            }
        }
        REG8(0x00110D05UL) &= (u8)~0x08;

    } else if (!(REG8(0x00115D94UL) & 0x04)) {
        /* Two bytes a stitch. */
        c = REG8(0x00119DB2UL);
        if (c == 0x02 || c == 0x03) {
            REG8(0x00115DA0UL) = stitch_data_byte(i--);
            REG8(0x00115DA1UL) = stitch_data_byte(i--);
            if (i < REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA3UL) = stitch_data_byte(i--);
            REG8(0x00115DA4UL) = stitch_data_byte(i--);
            if (i < REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA6UL) = stitch_data_byte(i--);
            REG8(0x00115DA7UL) = stitch_data_byte(i--);
            if (i < REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA9UL) = stitch_data_byte(i--);
            REG8(0x00115DAAUL) = stitch_data_byte(i--);
            REG16(0x00110CF2UL) = (u16)(REG16(0x00110CF2UL) - 2);
        } else {
            REG8(0x00115DA0UL) = stitch_data_byte(i++);
            REG8(0x00115DA1UL) = stitch_data_byte(i++);
            if (i > REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA3UL) = stitch_data_byte(i++);
            REG8(0x00115DA4UL) = stitch_data_byte(i++);
            if (i > REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA6UL) = stitch_data_byte(i++);
            REG8(0x00115DA7UL) = stitch_data_byte(i++);
            if (i > REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA9UL) = stitch_data_byte(i++);
            REG8(0x00115DAAUL) = stitch_data_byte(i++);
            REG16(0x00110CF2UL) = (u16)(REG16(0x00110CF2UL) + 2);
        }

    } else {
        /* Three bytes a stitch. */
        c = REG8(0x00119DB2UL);
        if (c == 0x02 || c == 0x03) {
            REG8(0x00115DA0UL) = stitch_data_byte(i--);
            REG8(0x00115DA2UL) = stitch_data_byte(i--);
            REG8(0x00115DA1UL) = stitch_data_byte(i--);
            if (i < REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA3UL) = stitch_data_byte(i--);
            REG8(0x00115DA5UL) = stitch_data_byte(i--);
            REG8(0x00115DA4UL) = stitch_data_byte(i--);
            if (i < REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA6UL) = stitch_data_byte(i--);
            REG8(0x00115DA8UL) = stitch_data_byte(i--);
            REG8(0x00115DA7UL) = stitch_data_byte(i--);
            if (i < REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA9UL) = stitch_data_byte(i--);
            REG8(0x00115DABUL) = stitch_data_byte(i--);
            REG8(0x00115DAAUL) = stitch_data_byte(i--);
            REG16(0x00110CF2UL) = (u16)(REG16(0x00110CF2UL) + 0xFFFD);
        } else {
            REG8(0x00115DA0UL) = stitch_data_byte(i++);
            REG8(0x00115DA1UL) = stitch_data_byte(i++);
            REG8(0x00115DA2UL) = stitch_data_byte(i++);
            if (i > REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA3UL) = stitch_data_byte(i++);
            REG8(0x00115DA4UL) = stitch_data_byte(i++);
            REG8(0x00115DA5UL) = stitch_data_byte(i++);
            if (i > REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA6UL) = stitch_data_byte(i++);
            REG8(0x00115DA7UL) = stitch_data_byte(i++);
            REG8(0x00115DA8UL) = stitch_data_byte(i++);
            if (i > REG16(0x00110CF4UL)) i = REG16(0x00110CF0UL);
            REG8(0x00115DA9UL) = stitch_data_byte(i++);
            REG8(0x00115DAAUL) = stitch_data_byte(i++);
            REG8(0x00115DABUL) = stitch_data_byte(i++);
            REG16(0x00110CF2UL) = (u16)(REG16(0x00110CF2UL) + 3);
        }
    }

    /* H'202D60. Eighteen instructions V2 has no counterpart for. A pending
     * reset at H'110D09 bit 0 puts the length back to H'33, and H'110D07
     * bit 0 halves it -- the top two bits kept, the low six shifted down.
     * V1 stores H'115DA1 twice there, masked and then or-ed, and both
     * stores are kept because the harness compares every byte written. */
    if (REG8(0x00110D09UL) & 0x01) {
        REG8(0x00110D09UL) &= (u8)~0x01;
        REG8(0x00115DA1UL) = 0x33;
    }
    if (REG8(0x00110D07UL) & 0x01) {
        const u8 half = (u8)((u8)(REG8(0x00115DA1UL) & 0x3F) >> 1);

        REG8(0x00115DA1UL) = (u8)(REG8(0x00115DA1UL) & 0xC0);
        REG8(0x00115DA1UL) = (u8)(REG8(0x00115DA1UL) | half);
    }

    /* H'202DA4. The four limits are bytes at H'115D8A to H'115D8D, counted
     * from the byte at H'FFFEF2. V2 keeps them as words at H'11A4BA to
     * H'11A4C0 counted from the word at H'FFFF00, and adds H'115D88's
     * counterpart with an ADD.B plus ADDX; V1's add is plain 8-bit and
     * wraps. H'FFFF00 is a live register in both builds -- the handwheel
     * ISR uses it here too -- so only these sites move to H'FFFEF2. */
    c = REG8(0x00115DA1UL);
    if (c == 0x3C) {
        b = (u8)(REG8(0x00FFFEF2UL) + 1);
        REG8(0x00115D8AUL) = b;
        REG8(0x00115D8BUL) = (u8)(b + REG8(0x00115D88UL));
    } else if (c == 0x3D) {
        REG8(0x00115D8BUL) = (u8)(REG8(0x00FFFEF2UL) - 1);
    } else if (c == 0x3E) {
        REG8(0x00115D8CUL) = (u8)(REG8(0x00FFFEF2UL) + 1);
    } else if (c == 0x3F) {
        REG8(0x00115D8DUL) = (u8)(REG8(0x00FFFEF2UL) - 1);
    } else if (c == 0x38) {
        b = (u8)(REG8(0x00FFFEF2UL) + 1);
        REG8(0x00115D8CUL) = b;
        REG8(0x00115D8AUL) = b;
        b = (u8)(b + REG8(0x00115D88UL));
        REG8(0x00115D8DUL) = b;
        REG8(0x00115D8BUL) = b;
    } else if (c == 0x39) {
        b = REG8(0x00FFFEF2UL);
        REG8(0x00115D8DUL) = b;
        REG8(0x00115D8BUL) = b;
    }

    if (REG8(0x00115D86UL) > 0x01 && !(REG8(0x00115D94UL) & 0x01)) {
        variant_advance();
    }
}

/* H'2046D2. The stitch window set up for the variant that is current, and
 * the first stitch fetched.
 *
 * Reached from one place only, pattern_make_current's H'204EE6, and it is
 * the routine functions.txt had paired with V1's H'203C52 -- the two were
 * the wrong way round, and the port's stitch_begin was the queue unpack
 * that belongs in queue_entry_unpack.
 *
 * The three bytes the motor handlers are reading are published first, then
 * the variant's parameters are loaded, and H'115CC0 becomes the bytes a
 * stitch takes: three when bit 2 of H'115D94 is up, two otherwise.
 * H'115D9E and H'115D9F are the stitch count as a big-endian pair.
 *
 * H'110CF0 and H'110CF4 are the two ends the fetch walks between, and
 * which way round they go is the mirror: H'119DB2 of 2 or 3 walks
 * backwards, so the near end is the far one. The data itself starts H'12
 * into the row. The bytes at the two ends go to H'115C9E and H'115C9F,
 * which are the fixed stitches a stop sequence puts in.
 */
void stitch_begin(void)
{
    u32 row;
    u16 step;

    REG8(0x00115C9BUL) = REG8(0x00115DA0UL);
    REG8(0x00115C9CUL) = REG8(0x00115DA1UL);
    REG8(0x00115C9DUL) = REG8(0x00115DA2UL);

    sew_variant_load();

    REG8(0x00115CC0UL) = (u8)((REG8(0x00115D94UL) & 0x04) ? 0x03 : 0x02);

    REG16(0x00110CEAUL) = (u16)((u16)((u16)REG8(0x00115D9EUL) << 8) +
                                (u16)REG8(0x00115D9FUL));

    step = (u16)REG8(0x00115CC0UL);
    if (REG8(0x00119DB2UL) == 0x02 || REG8(0x00119DB2UL) == 0x03) {
        const u16 far = (u16)(step + 0x0012);

        REG16(0x00110CF4UL) = far;
        REG16(0x00110CF0UL) =
            (u16)((u16)((u16)(REG16(0x00110CEAUL) - 1) * step) + far);
    } else {
        REG16(0x00110CF0UL) = 0x0012;
        REG16(0x00110CF4UL) =
            (u16)((u16)((u16)(REG16(0x00110CEAUL) - 1) * step) + 0x0012);
    }

    row = REG32(0x00115CC4UL +
                (u32)(long)(short)(u16)(REG8(0x00115D84UL) << 2));
    REG8(0x00115C9EUL) = REG8(row + (u32)REG16(0x00110CF0UL));
    REG8(0x00115C9FUL) = REG8(row + (u32)REG16(0x00110CF4UL));

    needle_position_set(0x00);
    REG16(0x00110CECUL) = 0x0000;
    stitch_fetch_next();
    sew_params_publish();
}

/* H'20507C. Back to the first stitch and fetch. */
void stitch_restart(void)
{
    needle_position_set(0);
    stitch_fetch_next();
}

/* ---- stepping through the queue ------------------------------------------
 * H'110D08 bit 3, H'110D0A bits 4 and 5 and H'110D07 bits 1 and 2 between
 * them say where in the queue the machine is -- first position of a group,
 * last one, or somewhere in between -- and these four set them. */
/* H'2018FE. FOUR bits, not three: bit 5 of H'FFFEC4 goes down between the
 * two H'110D0A bits, which is the third of the four BCLRs at H'201908,
 * H'201912, H'20191C and H'201926. The port had only the three H'1xxxxx
 * ones, and no case caught it because the boot leaves that bit down and a
 * BCLR on a bit already down changes no byte. */
void queue_step_flags_clear(void)
{
    REG8(0x00110D08UL) &= (u8)~0x08;
    REG8(0x00110D0AUL) &= (u8)~0x10;
    REG8(0xFFFEC4UL)   &= (u8)~0x20;
    REG8(0x00110D0AUL) &= (u8)~0x20;
}

/* H'201930. The same four, with H'110D08 bit 3 going up instead of down. */
void queue_step_flags_last(void)
{
    REG8(0x00110D08UL) |=        0x08;
    REG8(0x00110D0AUL) &= (u8)~0x10;
    REG8(0xFFFEC4UL)   &= (u8)~0x20;
    REG8(0x00110D0AUL) &= (u8)~0x20;
}

/* H'201962. */
/* H'201962. Four bits, like the two above.
 *
 * ELEVEN instructions. V2's H'203502 is twenty-five: it asks whether the
 * next position is the group marker or the last, and raises bit 3 of
 * H'114D82 rather than clearing it when it is. V1 clears it either way and
 * asks nothing, and its third bit is H'FFFEC4 bit 5 going UP -- where the
 * other two put it down -- not H'110D07 bit 2. */
void queue_step_flags_first(void)
{
    REG8(0x00110D08UL) &= (u8)~0x08;
    REG8(0x00110D0AUL) |=        0x10;
    REG8(0xFFFEC4UL) |=          0x20;
    REG8(0x00110D0AUL) &= (u8)~0x20;
}

/* H'20187C. Bit 5 of H'FFFEC4 and bit 4 of H'110D0A, both down. The C had
 * only the second of the two. */
void queue_flag_clear_cc4(void)
{
    REG8(0xFFFEC4UL) &= (u8)~0x20;
    REG8(0x00110D0AUL) &= (u8)~0x10;
}

/* H'20189A. */
void queue_flags_group_end(void)
{
    REG8(0x00110D08UL) |=        0x08;
    REG8(0x00110D0AUL) &= (u8)~0x10;
    REG8(0xFFFEC4UL) &= (u8)~0x20;
    REG8(0x00110D0AUL) |=        0x20;
}

/* NOT PLACED -- H'201846 is queue_entry_ref, as the note in
 * analysis/overrides.json records. How many positions are left in the
 * group. */
u16 queue_group_count(void)
{
    u16 count = 0;
    u16 i = (u16)(QUEUE_GROUP + 1);

    while (i <= QUEUE_LAST) {
        if ((queue_entry_ref(i) & 0x03FF) == QUEUE_END) break;
        count++;
        i++;
    }
    return count;
}

/* H'201B34. On to the next position, wrapping back to the start of the
 * group at the end of it, and the step flags set to match. */
void queue_step_next(void)
{
    QUEUE_POS = (u16)(QUEUE_POS + 1);

    if ((queue_entry_ref(QUEUE_POS) & 0x03FF) == QUEUE_END ||
        (u16)(QUEUE_POS - 1) == QUEUE_LAST) {
        /* H'201B6E: no INC.W, the same as queue_advance above. */
        QUEUE_POS = QUEUE_GROUP;
        queue_step_flags_first();
    } else if ((queue_entry_ref((u16)(QUEUE_POS + 1)) & 0x03FF) == QUEUE_END ||
               QUEUE_POS == QUEUE_LAST) {
        queue_step_flags_last();
    } else {
        queue_step_flags_clear();
    }

    REG16(0x00115CB2UL) = queue_pattern(QUEUE_POS);
    REG8(0x00115C82UL) |= 0x01;
    REG8(0x00110D0BUL) &= (u8)~0x08;
    REG8(0x00110D08UL) |= 0x80;
}

/* NOT PLACED -- H'202260 is variant_step. The same, but only when there
 * is more than one position, and
 * with the needle-stop pin raised on the way if the pattern says so. */
void queue_step_or_stop(void)
{
    if (QUEUE_POS == 0) return;
    if (QUEUE_FIRST == QUEUE_LAST) return;

    if (!(REG8(0xFFFEF8UL) & 0x20) && !(REG8(0x00115D95UL) & 0x20)) {
        if (!(REG8(0x00110D08UL) & 0x08)) { queue_step_next(); return; }
        if (!(REG8(0x00110D04UL) & 0x40)) { queue_step_next(); return; }
        /* H'110CF8 compared with ITSELF, so this test never fires. It is
         * the same conjunction needle_stop_service's queue arm has, where
         * V1 compares H'110CF8 with H'110CFB at H'20202E -- and where the
         * same self-comparison was a real difference. Left as it stands
         * because nothing reaches this routine: it has no caller, and
         * H'202260 is variant_step. */
        if (REG8(0x00110CF8UL) < REG8(0x00110CF8UL)) { queue_step_next(); return; }
    }

    REG8(0xFFFEC7UL) |= 0x40;
    REG8(0x00110CF8UL) = 0;
    queue_step_next();
}

/* H'202260. On to the next variant of the same pattern, or back to the
 * first and on to the next position. */
/* H'202260. The variant stepped on, and wrapped back to nought at the
 * last one.
 *
 * Eleven instructions shorter than V2's: no H'115C82, nothing asked of
 * H'FFFEF8 or H'FFFEC7, and no queue_step_or_stop. The test is BNE, not a
 * comparison -- only the exact last variant wraps -- and the handwheel
 * position put back is the BYTE at H'FFFEF2, as everywhere else in V1. */
void variant_step(void)
{
    const short last = (short)(u16)((u16)REG8(0x00115D86UL) - 1);

    if (last != (short)(u16)REG8(0x00115D84UL)) {
        REG8(0x00115D84UL) = (u8)(REG8(0x00115D84UL) + 1);
        return;
    }

    REG8(0x00115D84UL) = 0;
    if (REG8(0x00110D04UL) & 0x08) {
        REG8(0x00115D89UL) = 0x01;
        REG8(0xFFFEF2UL) = 0x18;
        REG16(0x00110CFEUL) = 0;
    }
}

/* H'200DC2. The seven parameters a pattern has no working copy for, taken
 * from the default table in flash.
 *
 * TEN bytes a pattern at H'57D000, and the pattern is H'115CB2, read here --
 * the routine takes no arguments at all. V2's H'20195C takes the number and
 * a mark, works from FOUR-byte records at H'57B6D6, writes three parameters
 * and not seven, keeps copies at H'11A3AB and H'11A3AD, and on the mark
 * raises H'114D7E bit 3 with H'FFFEF7 bit 3 and clears H'FFFEFA bit 7. V1
 * has none of that tail: H'200E88 is the first pop.
 *
 *   +0     H'115D97          +4     H'115D9D
 *   +1/+2  H'115D99, which of the two decided by bit 6 of H'115D95
 *   +3     the low nibble of H'115D9B
 *   +5     H'115D88
 *   +6..7  the word at H'110D00
 *   +8..9  the word at H'110D02
 */
void pattern_defaults_load(void)
{
    const u32 off = (u32)(u16)((u16)0x000A * REG16(0x00115CB2UL));

    REG8(0x00115D97UL) = REG8(0x0057D000UL + off);

    if (REG8(0x00115D95UL) & 0x40) REG8(0x00115D99UL) = REG8(0x57D002UL + off);
    else                           REG8(0x00115D99UL) = REG8(0x57D001UL + off);

    REG8(0x00115D9BUL) = (u8)(REG8(0x00115D9BUL) & 0xF0);
    REG8(0x00115D9BUL) = (u8)(REG8(0x00115D9BUL) | REG8(0x57D003UL + off));

    REG8(0x00115D9DUL) = REG8(0x57D004UL + off);
    REG8(0x00115D88UL) = REG8(0x57D005UL + off);
    REG16(0x00110D00UL) = REG16(0x57D006UL + off);
    REG16(0x00110D02UL) = REG16(0x57D008UL + off);
}

/* H'2023DC. The companion of pattern_variant_flag: the same search, but for
 * the variants whose bit 6 is clear, and a different default table. */
/* NOT PLACED. H'2023DC is the address applicationv2's comment for this routine
 * claims, which means the port's model never translated it -- and the two
 * images put almost nothing in the same place, so it is V2's. In V1 it is
 * a bare BRA into H'2024F8. tools/v2addr.py is what finds these. */

u8 pattern_variant_flag_b(u16 n)
{
    u8 out = 0;
    u8 i;
    u32 p;

    if (REG8(stitch_record(n) + 0x16) & 0x80) {
        return REG8(0x57B6D7UL + (u32)(u16)(n << 2));
    }

    for (i = 1; i < REG8(0x00115D86UL); i++) {
        p = REG32(0x00115CC4UL + (u32)(short)(u16)(i << 2));
        if (!(REG8(p + 7) & 0x40)) out = REG8(p + 0x0B);
    }
    return out;
}

/* H'20508C. The end of a stitch when the pattern has finished: either the
 * queue moves on, the pattern's variants step, or the same pattern starts
 * again -- and in every case the needle may be asked to stop first.
 *
 * The three stop blocks are the same five or seven stores each: H'FFFEC7
 * bit 6 up, H'110D09 bit 6 down and H'110CF8 cleared, with two of the three
 * also clearing H'FFFEF6 bit 5 and raising H'110D0D bit 2 when the pattern
 * is one the operator asked to be stopped at.
 *
 * H'20509E raises bit 0 of H'110D05 before any of it, which V2 has not got;
 * that was the last difference in stitch_advance.
 */
static void stitch_stop_ask(void)
{
    REG8(0xFFFEC7UL) |= 0x40;
    REG8(0x00110D09UL) &= (u8)~0x40;
    REG8(0x00110CF8UL) = 0x00;
}

static void stitch_stop_ask_full(void)
{
    stitch_stop_ask();

    if ((REG8(0x00115D95UL) & 0x20) && (REG8(0xFFFEC7UL) & 0x02)) {
        REG8(0xFFFEF6UL) &= (u8)~0x20;
        REG8(0x00110D0DUL) |= 0x04;
    }
}

void stitch_next_or_variant(void)
{
    u8 f;

    if (!(REG8(0x00110D07UL) & 0x80)) {
        stitch_fetch_next();
        return;
    }

    REG8(0x00110D05UL) |= 0x01;

    /* H'2050A8. A live queue with more than one position in it steps on. */
    if ((REG8(0x00110D08UL) & 0x02) && QUEUE_POS != 0 &&
        QUEUE_FIRST != QUEUE_LAST) {
        if ((REG8(0xFFFEF8UL) & 0x20) ||
            ((REG8(0x00110D08UL) & 0x08) && (REG8(0x00110D04UL) & 0x40) &&
             REG8(0x00110CF8UL) >= REG8(0x00110CFBUL))) {
            stitch_stop_ask();
        }
        queue_step_next();
        return;
    }

    /* H'20511C. More than one variant: step it, or start the pattern over. */
    f = REG8(0x00115D94UL);
    if (REG8(0x00115D86UL) > 0x01) {
        if (!(f & 0x01)) {
            stitch_restart();
            return;
        }
        if ((f & 0x10) || (REG8(0x00115D95UL) & 0x20) ||
            ((REG8(0x00115D95UL) & 0x08) && REG8(0xFFFEFDUL) == 0x02)) {
            stitch_stop_ask_full();
        }
        variant_step();
        return;
    }

    /* H'20519E. One variant: the same stitch again. */
    needle_position_set(0);
    stitch_fetch_next();

    if (((REG8(0x00110D04UL) & 0x40) &&
         REG8(0x00110CF8UL) >= REG8(0x00110CFBUL)) ||
        (REG8(0x00115D94UL) & 0x10) || (REG8(0x00115D95UL) & 0x20) ||
        (REG8(0xFFFEF8UL) & 0x20)) {
        stitch_stop_ask_full();
    }
}

/* H'205232. One stitch done. Counts the position on, notices the end of the
 * pattern in two places -- one stitch before it and at it -- and either
 * fetches the same stitch again or asks for the next thing. */
void stitch_advance(void)
{
    u16 pos = (u16)(REG16(0x00110CECUL) + 1);
    u8 v, f;

    REG16(0x00110CECUL) = pos;

    /* H'20525C shifts the total and compares it with the position as it now
     * stands. V2's H'207092 takes one off the position and compares that
     * with the shifted total, which is the half-way point one stitch early. */
    if (REG8(0x00FFFEF5UL) & 0x80) {
        if (REG16(0x00110CEAUL) >= 0x0002) {
            if ((u16)(REG16(0x00110CEAUL) >> 1) == pos) {
                REG8(0xFFFEC7UL) |= 0x40;
            }
        }
    }

    v = REG8(0x00110D07UL);
    if (v & 0x20) {
        REG8(0x00110D07UL) = (u8)(v & ~0x20);
        /* H'20528A. Not in V2. */
        REG8(0x00110D05UL) &= (u8)~0x01;
        /* H'205296 reads H'110D08 straight off; V2's H'2070C4 asks bit 6 of
         * H'114D7E first. */
        if (REG8(0x00115D84UL) == 0) {
            f = REG8(0x00110D08UL);
            if (f & 0x02) {
                if (f & 0x08) REG8(0x00110CF8UL) = (u8)(REG8(0x00110CF8UL) + 1);
            } else {
                REG8(0x00110CF8UL) = (u8)(REG8(0x00110CF8UL) + 1);
            }
        }
    }

    if ((u16)(REG16(0x00110CEAUL) - 1) == REG16(0x00110CECUL)) {
        REG8(0x00110D07UL) |= 0x40;
        if (REG8(0x00115D94UL) & 0x80) {
            f = REG8(0x00110D08UL);
            if (f & 0x02) {
                if ((f & 0x08) && (REG8(0x00110D04UL) & 0x10)) {
                    REG8(0x00110D07UL) |= 0x10;
                }
            } else {
                if (REG8(0x00110D04UL) & 0x10) REG8(0x00110D07UL) |= 0x10;
            }
        }
    } else {
        REG8(0x00110D07UL) &= (u8)~0x40;
    }

    if (REG16(0x00110CECUL) == REG16(0x00110CEAUL)) {
        REG8(0x00110D07UL) |= 0x80;
        if (!(REG8(0x00115D94UL) & 0x80)) {
            f = REG8(0x00110D08UL);
            if (f & 0x02) {
                if (f & 0x08) {
                    if (REG8(0x00110D04UL) & 0x10) REG8(0x00110D07UL) |= 0x10;
                    else                         REG8(0x00110D08UL) |= 0x10;
                } else {
                    REG8(0x00110D08UL) |= 0x10;
                }
            } else {
                if (REG8(0x00110D04UL) & 0x10) REG8(0x00110D07UL) |= 0x10;
            }
        }
    } else {
        REG8(0x00110D07UL) &= (u8)~0x80;
    }

    /* H'2053B8 has no H'FFFEC1 store after the fetch; V2's H'207206 has. */
    if ((REG8(0x00110D08UL) & 0x10) || (REG8(0x00110D07UL) & 0x10)) {
        REG8(0x00110D05UL) |= 0x08;
        stitch_fetch_next();
    } else {
        stitch_next_or_variant();
        sew_lamp_service();
    }
}

/* H'2053CE, H'20540C. Two stop sequences, counted in H'115C93. */
void stop_step_a(void)
{
    u8 n;

    REG8(0xFFFEC1UL) &= (u8)~0x20;
    n = (u8)(REG8(0x00115C93UL) + 1);
    REG8(0x00115C93UL) = n;

    if (n >= 0x03) {
        sew_clear_busy_3();
        stitch_fetch_next();
    } else {
        REG8(0x00110D05UL) |= 0x08;
        stitch_fetch_next();
    }
}

/* H'2054A2. */
void redraw_after_edit(void)
{
    REG8(0x00110D08UL) &= (u8)~0x10;
    stitch_next_or_variant();
}

void stop_step_b(void)
{
    u8 n;

    REG8(0xFFFEC1UL) &= (u8)~0x20;
    n = (u8)(REG8(0x00115C93UL) + 1);
    REG8(0x00115C93UL) = n;

    if (n >= 0x04) {
        sew_clear_busy_4();
        if (REG8(0x00115D94UL) & 0x80) {
            stitch_advance();
        } else {
            stitch_next_or_variant();
            sew_lamp_service();
        }
        return;
    }

    if (n == 0x03 && (REG8(0x00115D94UL) & 0x80)) {
        REG8(0x00110D05UL) &= (u8)~0x08;
    } else if (n != 0x03) {
        REG8(0x00110D05UL) |= 0x08;
    }
    stitch_fetch_next();
}

/* H'2054BA. One stitch's worth of time gone by. H'110CFA is how many
 * repeats the operator asked for; H'110CF9 counts them. */
void stitch_tick(void)
{
    u8 want, done;

    REG16(0x00110CFEUL) = (u16)(REG16(0x00110CFEUL) + 1);

    want = REG8(0x00110CFAUL);
    if (want == 0) {
        stitch_advance();
        return;
    }

    REG8(0x00110CF9UL) = (u8)(REG8(0x00110CF9UL) + 1);
    done = REG8(0x00110CF9UL);

    if (REG8(0x00110D0BUL) & 0x10) {
        if ((short)(u16)((u16)want << 1) <= (short)(u16)done) {
            REG8(0x00110CF9UL) = 0;
            stitch_advance();
        } else if (done == 0x01) {
            stitch_advance();
        }
    } else {
        if (done >= want) {
            REG8(0x00110CF9UL) = 0;
            stitch_advance();
        }
    }
}

/* H'2049C4. The live parameters taken from the pattern's working copy --
 * what the operator has set -- rather than from the catalogue. Bit 7 of the
 * descriptor's kind is copied into the working copy's kind on the way, so
 * the two agree about where the pattern came from.
 *
 * The kind that chooses the arm is read from the CURRENT pattern's record,
 * at H'115DAE + (H'115CB2 << 4), not from the argument's. Kinds 1 and H'81
 * keep one set; 2 and H'82 keep the pair that bit 6 of H'115D95 selects
 * between. **Kind H'80, and anything else, does nothing at all** -- V1's
 * third arm at H'204C5E is two branches that both fall straight to the
 * epilogue.
 *
 * V2's H'202470 is the same routine and the port was built from it, so what
 * was here before had V2's shape throughout:
 *
 *  - the third arm was a full block -- H'115C84 from H'115D97, a variant
 *    flag written back into the working copy, H'FFFEE7 from H'115D99 and
 *    four more stores. V1 has none of it.
 *  - the field offsets were V2's: H'FFFEFB from +6, H'FFFEFC from +7 and
 *    H'115D88 from +9, where V1 reads +9, +10 and +11.
 *  - the two word stores that end each arm, H'110D00 and H'110D02 from the
 *    words at +12 and +14, were missing.
 *  - kind 1's inner test had an else arm (H'FFFEE7 from H'115D99 and
 *    H'FFFEFC cleared) that V1 has not got: when bit 6 is up it simply
 *    skips the group.
 *  - and the routine ended with six stores, of which one was stale
 *    (H'11A4E8), three were a collapsed address written to itself, and one
 *    -- H'115DA1 from H'FFFEE7 -- was the byte module_park and
 *    pattern_make_current were failing on. V1 has no tail at all: the arms
 *    branch to the pops.
 *
 * The alignment never found this routine (0%). It was placed from its
 * caller: V2 has exactly one call to H'202470, inside sew_params_for_pattern,
 * and V1 has exactly one call to H'2049C4, inside pattern_make_current --
 * so V1 calls the inner routine directly and skips V2's wrapper. The bodies
 * then agree instruction for instruction at the head: the same four pushes,
 * n << 4 into the working block, BCLR #7, store back, then H'18 * n off the
 * table pointer and bit 7 of byte H'16. V2's H'0E4010 is V1's H'115DAE,
 * which analysis/ram_0E.md had already worked out by a different route.
 */
void sew_params_from_working(u16 n)
{
    const u32 w = stitch_work(n);
    u8 kind, v;

    REG8(w) = (u8)(REG8(w) & ~0x80);
    REG8(w) = (u8)(REG8(w) | (u8)(REG8(stitch_record(n) + 0x16) & 0x80));

    kind = REG8(stitch_work(REG16(0x00115CB2UL)));

    if (kind == 0x01 || kind == 0x81) {
        v = REG8(w + 1);
        REG8(0x00115C84UL) = v;
        REG8(0x00119DB3UL) = (u8)(v << 1);

        if (!(REG8(0x00115D95UL) & 0x40)) {
            v = REG8(w + 2);
            REG8(0x00FFFEE7UL) = v;
            REG8(0x00115C86UL) = v;
            REG8(0x00119DB4UL) = (u8)(v << 1);
        }

        REG8(0x00FFFEEAUL) = REG8(w + 4);
        REG8(0x00FFFEECUL) = REG8(w + 5);
        REG8(0x00FFFEFBUL) = REG8(w + 9);
        REG8(0x00FFFEFCUL) = REG8(w + 10);
        REG8(0x00115D88UL) = REG8(w + 11);
        REG16(0x00110D00UL) = REG16(w + 12);
        REG16(0x00110D02UL) = REG16(w + 14);

    } else if (kind == 0x02 || kind == 0x82) {
        v = REG8(w + 1);
        REG8(0x00115C84UL) = v;
        REG8(0x00119DB3UL) = (u8)(v << 1);

        if (REG8(0x00115D95UL) & 0x40) v = REG8(w + 3);
        else                           v = REG8(w + 2);
        REG8(0x00115C86UL) = v;
        REG8(0x00FFFEE7UL) = v;
        REG8(0x00119DB4UL) = (u8)(v << 1);

        REG8(0x00FFFEEAUL) = REG8(w + 4);
        REG8(0x00FFFEECUL) = REG8(w + 5);
        REG8(0x00FFFEFBUL) = REG8(w + 9);
        REG8(0x00FFFEFCUL) = REG8(w + 10);
        REG8(0x00115D88UL) = REG8(w + 11);
        REG16(0x00110D00UL) = REG16(w + 12);
        REG16(0x00110D02UL) = REG16(w + 14);
    }
}

/* H'204860. The six parameters the operator is working with written back
 * into one pattern's sixteen-byte copy -- the exact inverse of
 * sew_params_from_working above, field for field.
 *
 * Byte 0 of the copy is the kind. What goes back into it is the kind that
 * was already there, with bit 7 kept and nothing else, unless the low six
 * bits read as nought -- then H'01 -- or bit 6 of H'115D95 is up, which
 * makes it H'02 and sends H'115C86 to byte 3 instead of byte 2.
 *
 * Not reached from V2's build at all: V2's stitch_state_init does this work
 * inline through H'203632.
 */
void sew_params_to_working(u16 n)
{
    const u32 w = stitch_work(n);
    u8 kind = (u8)(REG8(w) & 0x3F);

    if (kind == 0) kind = 0x01;

    REG8(w + 1) = REG8(0x00115C84UL);

    if (STITCH_ALT_MODE) {
        REG8(w + 3) = REG8(0x00115C86UL);
        kind = 0x02;
    } else {
        REG8(w + 2) = REG8(0x00115C86UL);
    }

    REG8(w + 4) = REG8(0x00FFFEEAUL);
    REG8(w + 5) = REG8(0x00FFFEECUL);
    REG8(w + 9) = REG8(0x00FFFEFBUL);
    REG8(w + 10) = REG8(0x00FFFEFCUL);
    REG8(w + 11) = REG8(0x00115D88UL);
    REG16(w + 12) = REG16(0x00110D00UL);
    REG16(w + 14) = REG16(0x00110D02UL);

    REG8(w) = (u8)(REG8(w) & 0x80);
    REG8(w) = (u8)(REG8(w) | kind);
}

/* H'205DFA. The working copies brought up to date, called from
 * stitch_state_init whenever H'115CB2 is not nought.
 *
 * It walks back from H'115CB2 through the catalogue while byte H'17 -- the
 * category -- reads H'01, which is how an unlisted run is followed to the
 * entry that owns it. Then that entry's category decides the shape: H'0F
 * means a run of sixteen, and the copies from there forward are all
 * written; anything else means the one entry at H'115CB2 and no more.
 *
 * V1-only, like sew_params_to_working: V2 reaches neither.
 */
void stitch_working_refresh(void)
{
    u16 at = REG16(0x00115CB2UL);
    u8 cat;

    for (;;) {
        cat = REG8(stitch_record(at) + 0x17);
        if (cat != 0x01) break;
        at = (u16)(at - 1);
    }

    if (cat == 0x0F) {
        u8 n;

        for (n = 0; n <= 0x0F; n++) {
            sew_params_to_working(at);
            at = (u16)(at + 1);
        }
    } else {
        sew_params_to_working(REG16(0x00115CB2UL));
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is pattern_take_up, which is
 * itself unreachable.
 *
 * H'2027B8 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2027B8. */
void sew_params_for_pattern(u16 n)
{
    if (REG8(stitch_record(n) + 0x16) & 0x80) pattern_defaults_load();
    if (n != 0) sew_params_from_working(n);
}

/* H'204C74. Makes the pattern at H'115CB2 the one the machine is sewing.
 *
 * The first half only runs when H'110D0B bit 3 is clear, and it is the
 * expensive part: the pattern's data is streamed in, its variants unpacked,
 * three byte counters set to H'18 and the stitch time worked out from one
 * byte on the bus at H'0E0013.
 *
 * The second half clears fifteen flag bits, decides whether this position
 * ends the group, begins the stitch, and then takes the parameters either
 * from the queue entry or from the pattern itself. It finishes by filing
 * four things away for next time: the pattern number, the sew mode, the
 * queue position and H'1158D2.
 *
 * This was V2's routine with V1's addresses dropped into it, and almost
 * every line of the second half was V2's rather than this build's. What it
 * had wrong, all of it found by reading H'204C74 against the C:
 *
 *  - V2 zeroes H'11A374 and H'11A375 on the way in. V1 has no entry stores
 *    at all -- H'204C74 pushes twice and goes straight to the H'110D0B
 *    test. Worse, V2's H'11A374 had been mapped onto H'115C82, which is
 *    where V2's H'11A3BA goes, so two different variables had been folded
 *    onto one address and the routine began by clearing a flag it then
 *    tested.
 *  - V2 resets four counter limits to H'1000 (H'11A4C0, H'11A4BE,
 *    H'11A4BC, H'11A4BA) and writes H'FFFF00. V1 writes H'18 to three
 *    bytes: H'115D8C, H'115D8A and H'FFFEF2. Nothing corresponds.
 *  - the stitch time: V2 works it from stitch_length_limit() less
 *    bus_byte_10(), V1 reads one byte at H'0E0013.
 *  - V2 clears bit 4 of H'FFFEFA and then masks with H'98; V1 masks with
 *    H'9F and clears bit 4 later, at H'204DB0.
 *  - the run of flag clears is fifteen bits in V1 and the C had seven. The
 *    missing ones are H'110D04 bit 2, H'110D06 bit 2, H'110D07 bits 0 and
 *    1, H'110D05 bits 1 and 4, and H'110D08 bit 6; and H'110D0B bit 3 is
 *    cleared here, at the head of the second half, not after the queue
 *    work.
 *  - the four bit clears that end the first half were inside the
 *    "if (!(H'115C82 & 2))" guard; in V1 they are unconditional.
 *  - the group-end test had lost a whole arm: V1 also sets the two bits
 *    when H'110D06 bit 2 is up, whatever the rest says. And it compares
 *    QUEUE_POS with QUEUE_GROUP as they stand, where V2 compares against
 *    QUEUE_GROUP + 1.
 *  - V2 writes H'110CF8 beside the two sew_clear_busy calls; V1 does not.
 *  - the parameter choice was a four-way V2 construction. V1 calls
 *    stitch_begin unconditionally and then branches once.
 *  - the H'115CC2 figure had a clamp to H'96 and the H'110D0D work had a
 *    second bit and two H'115D96 tests. V1 has none of them.
 *  - the four stores that end the routine were a single one to H'11A3D2,
 *    an address this build does not use. H'115CB4 holds the pattern
 *    number, which is what module_park's case was failing on.
 *
 * Two callees had to be identified before this could be written, because
 * functions.txt had them wrong and said so -- it scored both pairings at
 * 1%. V1's H'2046D2 is stitch_begin: it has the same four pushes as V2's
 * H'205B68, in the same order, then three byte copies and a BSR, where V2
 * has four copies. V1's H'203C52 is queue_entry_unpack: V1 carries one
 * extra PUSH.L ER3, which is why the alignment reported H'203C56. Both
 * bodies are now where they belong; the port had them swapped, which left
 * H'110CEA, H'110CF0 and H'110CF4 unwritten for the whole of boot and
 * every case that read a stitch after it.
 *
 * And the test before the group bookkeeping is NOT V2's. V2 calls
 * queue_group_count at H'200ECC; V1 calls H'201846, which strides 13 bytes
 * through H'11B7B6 and returns two bytes as a word -- that is
 * queue_entry_ref, the routine V2's own queue_group_count calls inside
 * itself at H'200E96. So V1 asks for entry nought's reference where V2
 * asks how many positions are left. (queue_group_count's comment still
 * claims H'201846; it is queue_entry_ref that lives there.)
 */
void pattern_make_current(void)
{
    u8 v;

    if (!(REG8(0x00110D0BUL) & 0x08)) {
        if (REG16(0x00115CB2UL) <= 0x0001) {
            if (REG16(0x00115CB2UL) == 0) REG16(0x00115CB2UL) = 0x0001;
            REG8(0x00115D94UL) = REG8(0x000E0006UL);
            REG8(0x00115D95UL) = REG8(0x000E0007UL);
            if (!(REG8(0x00115D94UL) & 0x08)) {
                if (!(REG8(0x00115C82UL) & 0x02)) stitch_chunk_first();
            } else {
                REG8(0x00FFFEF5UL) |= 0x04;
                REG8(0x00115DBEUL) = (u8)(REG8(0x00115DBEUL) & 0x80);
            }
        } else {
            if (!(REG8(0x00115C82UL) & 0x02)) stitch_chunk_first();
        }

        stitch_variants_build();

        REG8(0x00FFFEFAUL) = (u8)(REG8(0x00FFFEFAUL) & 0x9F);
        if (REG8(0x00115D86UL) <= 0x05) REG8(0x00FFFEFAUL) |= 0x20;
        if (REG8(0x00115D86UL) >= 0x06)
            REG8(0x00FFFEFAUL) = (u8)(REG8(0x00FFFEFAUL) | 0x60);

        /* H'204D4A. One byte off the bus, kept raw and then turned into the
         * time a stitch takes. The raw value is stored first and read back
         * by nothing -- the second store lands on top of it.
         *
         * This and the H'0E0006 and H'0E0007 reads above are the reason
         * tools/staleaddr.py has a "neither" class: V1 builds the address
         * in a register -- SUB.L ER6,ER6; MOV.B #H'13,R6L; MOV.L
         * #H'000E0000,ER5; ADD.L ER5,ER6; MOV.B @ER6 at H'204D4A, and the
         * same shape at H'204CA2 and H'204CB6 -- so the listing never
         * spells the address and a reference count of nought says nothing
         * about it. All three are V1's, read off those three sites. */
        v = REG8(0x000E0013UL);
        REG8(0x00115D88UL) = v;
        REG8(0x00115D88UL) =
            (u8)((short)((short)(u16)((u16)((u16)0x64 * (u16)v) + 7)
                         / (short)15));
        REG8(0x00115D89UL) = 0x01;

        REG8(0x00115D8CUL) = 0x18;
        REG8(0x00115D8AUL) = 0x18;
        REG8(0x00FFFEF2UL) = 0x18;

        REG16(0x00110CFEUL) = 0x0000;
        REG8(0x00110D04UL) &= (u8)~0x08;
        REG8(0x00FFFEFAUL) &= (u8)~0x80;
        REG8(0x00FFFEFAUL) &= (u8)~0x10;
        REG8(0x00110D0CUL) &= (u8)~0x40;
    }

    REG8(0x00110D0BUL) &= (u8)~0x08;

    REG8(0x00115DACUL) = 0x00;
    REG8(0x00110CF9UL) = 0x00;
    REG8(0x00110D05UL) &= (u8)~0x80;
    REG8(0x00110D0DUL) &= (u8)~0x08;
    REG8(0x00115C82UL) &= (u8)~0x02;
    REG8(0x00110D04UL) &= (u8)~0x04;
    REG8(0x00110D06UL) &= (u8)~0x04;
    REG8(0x00110D07UL) &= (u8)~0x02;
    REG8(0x00110D09UL) &= (u8)~0x20;
    REG8(0x00110D08UL) &= (u8)~0x40;
    REG8(0x00110D07UL) &= (u8)~0x01;
    REG8(0x00110D05UL) &= (u8)~0x02;
    REG8(0x00110D08UL) &= (u8)~0x10;
    REG8(0x00110D05UL) &= (u8)~0x10;

    if (STITCH_SET == 0xB4) REG8(0x00FFFEF8UL) |= 0x10;
    REG8(0x00FFFEF8UL) &= (u8)~0x20;

    if (!(REG8(0x00110D08UL) & 0x02)) {
        sew_clear_busy_3();
        sew_clear_busy_4();
    }

    if (((REG8(0x00110D04UL) & 0x10) && !(REG8(0x00110D08UL) & 0x02)) ||
        (REG8(0x00110D06UL) & 0x04) ||
        ((REG8(0x00110D04UL) & 0x10) && (REG8(0x00110D08UL) & 0x02) &&
         QUEUE_POS == QUEUE_GROUP)) {
        REG8(0x00110D07UL) |= 0x08;
        REG8(0x00110D05UL) |= 0x08;
    }

    stitch_begin();

    if ((REG8(0x00110D08UL) & 0x02) && (REG8(0x00110D08UL) & 0x80)) {
        if (QUEUE_POS != 0) {
            REG8(0x00110D08UL) &= (u8)~0x80;
            queue_entry_unpack();
            if (queue_entry_ref(0x0000) <= 0x0001) queue_flags_group_end();
            else                                   queue_flag_clear_cc4();
        }
    } else {
        /* H'204F2E. V1 calls sew_params_from_working here; V2 goes through
         * sew_params_for_pattern, which this build's pattern_make_current
         * does not use. */
        if (REG16(0x00115CB2UL) != 0)
            sew_params_from_working(REG16(0x00115CB2UL));
    }

    REG8(0x00115CC2UL) =
        (u8)((short)((short)(u16)((u16)0xDC *
                                  (u16)(u8)((REG8(0x00115D9BUL) & 0xF0) >> 4))
                     / (short)15));

    if ((REG8(0x00115D94UL) & 0x04) && !(REG8(0x00115D95UL) & 0x10))
        REG8(0x00110D0DUL) |= 0x40;
    else
        REG8(0x00110D0DUL) &= (u8)~0x40;

    sew_lamp_service();

    REG16(0x00115CB4UL) = REG16(0x00115CB2UL);
    REG8(0x00115D85UL) = REG8(0x00115D84UL);
    REG16(0x00115CB8UL) = QUEUE_POS;
    REG16(0x00115CBCUL) = REG16(0x001158D2UL);
}

/* H'2055EC and H'20579A, the same six instructions twice over: the group
 * start is the position after the first when the position is the first or
 * the one after it, and otherwise queue_group_start walks back for it. */
/* ADDRESS IS RIGHT, and neither of the two is an entry: H'2055EC is 170
 * bytes into H'205542 and H'20579A is the second copy. "The same six
 * instructions twice over" is what the C factored into one routine. */
static void selection_group_start(void)
{
    if (QUEUE_POS == QUEUE_FIRST || (u16)(QUEUE_FIRST + 1) == QUEUE_POS) {
        REG16(0x00115CBAUL) = (u16)(QUEUE_FIRST + 1);
    } else {
        queue_group_start();
    }
}

/* H'20563A and H'2056EA, also twice over: the current pattern taken from
 * the entry at the position -- its first word masked with H'03FF plus its
 * byte H'0A -- with the panel told and bit 7 of H'110D08 raised to say so. */
/* ADDRESS IS RIGHT, and not an entry either: H'20563A is 30 bytes into
 * H'20561C, with H'2056EA the second copy. */
static void selection_take_position(void)
{
    const u8 off = REG8(queue_entry(QUEUE_POS) + 0x0A);

    REG16(0x00115CB2UL) =
        (u16)((u16)(queue_entry_ref(QUEUE_POS) & 0x03FF) + (u16)off);
    REG8(0x00115C82UL) |= 0x01;
    REG8(0x00110D0BUL) &= (u8)~0x08;
    REG8(0x00110D08UL) |= 0x80;
}

/* H'205542. Has the operator changed what is selected?
 *
 * Three cases. H'FFFEFE of H'FFFF means there is no queue at all and the
 * pattern comes from H'FFFEE0 plus H'FFFEFD, the number keyed in. A queue
 * that has just appeared is taken up: bit 1 of H'110D08 up, the group start
 * noted and the pattern at the position loaded. And a queue already running
 * is looked at three times over -- the variant, the position, and the
 * keyed-in number against the end of the queue -- with the group start
 * found again whatever the answer.
 *
 * The queue half was two stores before this, against V1's eighty-odd
 * instructions. V2's H'207494 arm has an H'110D08 bit-1 branch, H'11A3D2,
 * H'110D07, H'114D7A and a second store to H'115CB2 that V1 has not got;
 * H'110D07 bit 1 was the one the stub raised, and V1 raises it nowhere here.
 */
void panel_selection_check(void)
{
    /* H'205556. With no queue showing the whole of it is six stores: the
     * two bits of H'110D08 come down, and then either the variant has moved
     * -- H'115D84 against H'115D85 -- and the panel is told, or the pattern
     * has, and H'115CB6 and H'115CB2 take the new number. The routine
     * returns there. */
    if (QUEUE_POS == 0xFFFF) {
        const u16 t = (u16)(REG16(0xFFFEE0UL) + (u16)REG8(0xFFFEFDUL));

        REG8(0x00110D08UL) &= (u8)~0x02;
        REG8(0x00110D08UL) &= (u8)~0x80;

        if (REG8(0x00115D84UL) != REG8(0x00115D85UL)) {
            REG8(0x00110D0BUL) |= 0x08;
            REG8(0x00115C82UL) |= 0x01;
            return;
        }

        if (t == REG16(0x00115CB6UL)) return;

        REG16(0x00115CB6UL) = t;
        REG16(0x00115CB2UL) = t;
        REG8(0x00115C82UL) |= 0x01;
        REG8(0x00110D0BUL) &= (u8)~0x08;
        return;
    }

    /* H'2055D8. A queue that has just appeared -- bit 1 of H'110D08 still
     * down -- is taken up: the bit goes up, the group start is noted, and
     * the pattern at the position becomes the current one. The routine ends
     * there; the tail below is only for a queue already running. */
    if (!(REG8(0x00110D08UL) & 0x02)) {
        REG8(0x00110D08UL) |= 0x02;
        selection_group_start();

        if ((queue_entry_ref(QUEUE_POS) & 0x03FF) != QUEUE_END &&
            QUEUE_FIRST != QUEUE_LAST) {
            selection_take_position();
        }
        return;
    }

    /* H'20568A. The variant moving is the panel's business and nothing
     * else's: it is told, and bit 7 of H'110D08 comes down to say the
     * position is no longer what H'115CB2 was taken from. */
    if (REG8(0x00115D84UL) != REG8(0x00115D85UL)) {
        REG8(0x00110D0BUL) |= 0x08;
        REG8(0x00115C82UL) |= 0x01;
        REG8(0x00110D08UL) &= (u8)~0x80;
        return;
    }

    /* H'2056BC. The position having moved since H'115CB8 was filed takes
     * the pattern from the queue. */
    if (QUEUE_POS != REG16(0x00115CB8UL) &&
        (queue_entry_ref(QUEUE_POS) & 0x03FF) != QUEUE_END &&
        QUEUE_FIRST != QUEUE_LAST) {
        selection_take_position();
    }

    /* H'205736. And the keyed-in number having moved, or the end of the
     * queue having moved, takes it from the number instead -- which is the
     * one arm that puts bit 7 of H'110D08 down rather than up. */
    {
        const u16 t = (u16)(REG16(0xFFFEE0UL) + (u16)REG8(0xFFFEFDUL));

        if (t != REG16(0x00115CB6UL) || QUEUE_LAST != REG16(0x00115CBCUL)) {
            REG16(0x00115CB6UL) = t;
            REG16(0x00115CB2UL) = t;
            REG8(0x00115C82UL) |= 0x01;
            REG8(0x00110D0BUL) &= (u8)~0x08;
            REG8(0x00110D08UL) &= (u8)~0x80;
        }
    }

    /* H'20579A, reached either way. */
    selection_group_start();
}

/* H'2057FC, H'20581C. The other two of the four things the panel can be
 * asked for: a full rebuild, and one stitch's worth of running. */
void redraw_full(void)
{
    REG8(0x00115C82UL) &= (u8)~0x01;
    REG8(0x00115C82UL) &= (u8)~0x04;
    REG8(0x00115C82UL) |=        0x08;
    pattern_make_current();
}

void redraw_running(void)
{
    u8 v;

    REG8(0x00115C82UL) |= 0x04;
    REG8(0x00115C82UL) |= 0x08;

    v = REG8(0x00115DACUL);
    if (v != 0) {
        v = (u8)(v - 1);
        REG8(0x00115DACUL) = v;
        if (v <= 0x03) REG8(0x00110D05UL) |= 0x80;
    }

    if (REG8(0x00110D08UL) & 0x10)      redraw_after_edit();
    else if (REG8(0x00110D07UL) & 0x10) stop_step_b();
    else if (REG8(0x00110D07UL) & 0x08) stop_step_a();
    else                              stitch_tick();
}

/* H'205880, H'205954. The panel's own little state machine, at H'115C8B.
 * A pass picks one of the four things to do from the bits in H'115C82, does
 * it, and parks at H'63 so the next pass starts again. The two differ in
 * which bits take precedence -- H'205954 is the one used while the machine
 * is running, and it puts the stitch work first. */
void panel_service_idle(void)
{
    u8 what, bits;

    if (REG8(0x00115C8BUL) == 0) {
        panel_selection_check();

        bits = REG8(0x00115C82UL);
        if (!(bits & 0x80) && !(bits & 0x01)) REG8(0x00115C8BUL) = 0x01;

        bits = REG8(0x00115C82UL);
        if ((bits & 0x80) && !(bits & 0x08) && (bits & 0x04) && !(bits & 0x01)) {
            REG8(0x00115C8BUL) = 0x04;
        }

        bits = REG8(0x00115C82UL);
        if (bits & 0x01) REG8(0x00115C8BUL) = 0x03;

        bits = REG8(0x00115C82UL);
        if ((bits & 0x80) && (bits & 0x02)) REG8(0x00115C8BUL) = 0x02;
    }

    what = REG8(0x00115C8BUL);
    if (what == 0x01) {
        redraw_partial();
        if (REG8(0x00115C82UL) & 0x02) { what = 0x02; REG8(0x00115C8BUL) = 0x02; }
        else                         { what = 0x63; REG8(0x00115C8BUL) = 0x63; }
    }
    if (what == 0x02) {
        redraw_pattern();
        what = 0x63; REG8(0x00115C8BUL) = 0x63;
    }
    if (what == 0x03) {
        redraw_full();
        what = 0x63; REG8(0x00115C8BUL) = 0x63;
    }
    if (what == 0x04) {
        redraw_running();
        what = 0x63; REG8(0x00115C8BUL) = 0x63;
    }
    if (what == 0x63) REG8(0x00115C8BUL) = 0x00;
}

void panel_service_running(void)
{
    u8 what, bits;

    if (REG8(0x00115C8BUL) == 0) {
        panel_selection_check();

        if (!(REG8(0x00115C82UL) & 0x80)) REG8(0x00115C8BUL) = 0x01;

        bits = REG8(0x00115C82UL);
        if ((bits & 0x80) && !(bits & 0x08) && (bits & 0x04) && !(bits & 0x01)) {
            REG8(0x00115C8BUL) = 0x04;
        }

        bits = REG8(0x00115C82UL);
        if ((bits & 0x80) && !(bits & 0x01) && (bits & 0x02)) {
            REG8(0x00115C8BUL) = 0x02;
        }

        bits = REG8(0x00115C82UL);
        if ((bits & 0x80) && (bits & 0x01)) REG8(0x00115C8BUL) = 0x03;
    }

    what = REG8(0x00115C8BUL);
    if (what == 0x01) {
        redraw_partial();
        bits = REG8(0x00115C82UL);
        if (!(bits & 0x01) && (bits & 0x02)) {
            what = 0x02; REG8(0x00115C8BUL) = 0x02;
        } else {
            what = 0x63; REG8(0x00115C8BUL) = 0x63;
        }
    }
    if (what == 0x02) {
        redraw_pattern();
        if (REG8(0x00115C82UL) & 0x80) redraw_full();
        what = 0x63; REG8(0x00115C8BUL) = 0x63;
    }
    if (what == 0x03) {
        redraw_full();
        what = 0x63; REG8(0x00115C8BUL) = 0x63;
    }
    if (what == 0x04) {
        redraw_running();
        if (REG8(0x00115C82UL) & 0x01) redraw_full();
        what = 0x63; REG8(0x00115C8BUL) = 0x63;
    }
    if (what == 0x63) REG8(0x00115C8BUL) = 0x00;
}

/* H'205A4C. One pass of the panel, with the chunk loader kept fed: if the
 * pattern's data has not all arrived yet, another chunk comes in first. */
void panel_service(void)
{
    if (REG8(0x00119DB0UL) < REG8(0x00119DB1UL)) stitch_chunk_load();

    if (REG8(0x00110D04UL) & 0x80) panel_service_running();
    else                         panel_service_idle();
}

/* ---- stopping in the right place ----------------------------------------
 * The needle is not stopped the moment it is asked to be: it has to finish
 * the stitch, and on some patterns the half-way point counts as a place to
 * stop as well as the end. H'115DAC is a countdown of stitches still to go
 * before the stop takes.
 */

/* H'201E26. How many stitches that is. H'110CFA is the repeat count, three
 * stitches each and one over; four when there is no repeat. Four more when
 * the machine is in the mode at H'110D04 bit 4 and the stop was asked for at
 * the end rather than the half-way point.
 *
 * The two comparisons the original makes after that have empty bodies and
 * are left out. */
/* H'201E26. The countdown set from the number of repeats, then held down
 * to what is left of the pattern -- half of it when bit 7 of H'FFFEF5 says
 * the half-way point counts -- and four added when H'110D04 bit 4 is up.
 * A countdown of three or less with three or less left raises bit 7 of
 * H'110D05.
 *
 * The argument is not read: H'201E4C asks H'FFFEF5 itself, and V2's whole
 * body is the first two lines plus the four, conditional on the argument.
 */
void stop_countdown_set(u8 at_half)
{
    const u8 v = REG8(0x00110CFAUL);

    (void)at_half;

    if (v == 0) REG8(0x00115DACUL) = 0x04;
    else        REG8(0x00115DACUL) = (u8)((u8)((u16)v * (u16)3) + 1);

    if (REG8(0x00FFFEF5UL) & 0x80) {
        if ((u16)(REG16(0x00110CEAUL) >> 1) < (u16)REG8(0x00115DACUL)) {
            REG8(0x00115DACUL) = (u8)(REG16(0x00110CEAUL) >> 1);
        }
    } else {
        if ((u16)REG8(0x00115DACUL) > REG16(0x00110CEAUL)) {
            REG8(0x00115DACUL) = (u8)REG16(0x00110CEAUL);
        }
    }

    if (REG8(0x00110D04UL) & 0x10) {
        REG8(0x00115DACUL) = (u8)(REG8(0x00115DACUL) + 4);
    }

    if (REG8(0x00115DACUL) <= 0x03 && REG16(0x00110CEAUL) <= 0x0003) {
        REG8(0x00110D05UL) |= 0x80;
    }
}

/* H'201ED2. Whether this stitch is one the machine may stop on.
 *
 * A stop that has come due clears itself and lets the presser foot back
 * down. Then, if the position has reached the last few stitches of the
 * pattern -- or of its first half, when H'FFFEF5 bit 7 says the half-way
 * point counts -- the countdown is armed. What arms it differs between a
 * queue and a single pattern, and a pattern with more than one variant only
 * stops between variants when it is marked to.
 */
void needle_stop_service(void)
{
    u16 limit = 0;
    u8  at_half;
    u8  v;

    if (!(REG8(0x00110D04UL) & 0x80)) {
        v = REG8(0xFFFEC7UL);
        if (v & 0x40) {
            REG8(0xFFFEC7UL) = (u8)(v & ~0x40);
            REG8(0xFFFEF8UL) &= (u8)~0x20;
            v = REG8(0x00110D0DUL);
            if (v & 0x04) {
                REG8(0x00110D0DUL) = (u8)(v & ~0x04);
                REG8(0xFFFEF6UL) |= 0x20;
            }
            REG8(0x00110D05UL) &= (u8)~0x80;
            REG8(0x00115DACUL) = 0;
        }
    }

    if ((REG8(0x00FFFEF5UL) & 0x80) &&
        (u16)(REG16(0x00110CEAUL) >> 1) > REG16(0x00110CECUL)) {
        at_half = 1;
        if ((u16)(REG16(0x00110CEAUL) >> 1) > 0x0003) {
            limit = (u16)((u16)(REG16(0x00110CEAUL) >> 1) + 0xFFFD);
        }
    } else {
        at_half = 0;
        if (REG16(0x00110CEAUL) > 0x0003) {
            limit = (u16)(REG16(0x00110CEAUL) + 0xFFFD);
        }
    }

    if (REG16(0x00110CECUL) < limit) return;
    if (REG8(0x00115DACUL) != 0) return;

    /* H'201F86. The two arms are reached straight from the H'110D08 bit 1
     * test: neither has a half-way test in front of it, and the port had
     * one at the top of both -- which returned, so most of each arm was
     * unreachable whenever the half-way point counted. */
    if (!(REG8(0x00110D08UL) & 0x02)) {
        /* H'201F8A. Three bits, any one of which is enough, and then the
         * gate on H'110D04 bit 6. The port asked H'110D04 bit 3 as a
         * second way to turn the call off; V1 asks it nowhere here. */
        if ((REG8(0x00115D94UL) & 0x10) || (REG8(0x00115D95UL) & 0x20) ||
            (REG8(0xFFFEF8UL) & 0x20)) {
            if (!(REG8(0x00110D04UL) & 0x40)) stop_countdown_set(at_half);
        }

        /* H'201FB6. The half-way test comes HERE, after that block, and it
         * falls through to the H'110D04 bit 6 block rather than leaving. */
        if (at_half != 0) stop_countdown_set(at_half);

        /* H'201FE0 compares H'110CF8 with H'110CFB. The port compared
         * H'110CF8 with ITSELF, which is always true, so the gate let
         * everything through. */
        if (REG8(0x00110D04UL) & 0x40) {
            if (REG8(0x00110CF8UL) >= REG8(0x00110CFBUL)) {
                if (REG8(0x00115D86UL) > 0x01) {
                    if (REG8(0x00115D94UL) & 0x10) stop_countdown_set(at_half);
                } else {
                    stop_countdown_set(at_half);
                }
            }
        }
        return;
    }

    /* H'202010. The queue: bit 5 of H'FFFEF8 is enough on its own, and
     * failing that all three of H'110D08 bit 3, H'110D04 bit 6 and
     * H'110CF8 at or past H'110CFB. H'115D95 is not read here, and the
     * same self-comparison was in this arm too. */
    if (!(REG8(0xFFFEF8UL) & 0x20)) {
        if (!(REG8(0x00110D08UL) & 0x08)) return;
        if (!(REG8(0x00110D04UL) & 0x40)) return;
        if (REG8(0x00110CF8UL) < REG8(0x00110CFBUL)) return;
    }

    if (REG8(0x00115D86UL) > 0x01) {
        if (REG8(0x00115D94UL) & 0x10) stop_countdown_set(at_half);
    } else {
        stop_countdown_set(at_half);
    }
}

/* H'2028F4, H'2028FC and H'202904. Three of the machine's live settings,
 * read back one byte each. The routines that *set* them are H'202F82,
 * H'202F8E and H'202F7A next door; these are the readers, and they are
 * written out twice in the ROM -- H'202F62, H'202F6A and H'202F72 are the
 * same three again. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'2028F4: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

u8 sew_param_a_get(void)
{
    return REG8(0x00115C84UL);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
u8 sew_param_b_get(void)
{
    return REG8(0x00FFFEE7UL);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
u8 stitch_width_get(void)
{
    return REG8(0x00FFFEEAUL);
}

/* H'201384, H'201420 and H'2014F0. Three of the four "put this default
 * back" routines, the fourth being pattern_default_restore at H'20158E --
 * which is the one the port got right, and which these three are built the
 * same way as.
 *
 * The port had them as H'203032, H'20306C and H'2030A6, which are V2's and
 * in V1 land in the middle of the stitch-position arithmetic. V2's three
 * take the byte out of the row and write it into RAM through the knob
 * setters; V1's write it into FLASH, into the pattern's own ten-byte record
 * at H'57D000, and then load the variants again -- so the setting sticks
 * across a power cycle, where V2's does not.
 *
 * All four are the same eleven steps: the byte out of the row that H'115D84
 * picks, the working copy at H'115DAE cut back to bit 7, H'110D05 bit 5 up
 * while the flash is written, one byte out, the bit down again, and
 * sew_variant_load. The pattern is H'115CB2, not an argument.
 *
 * Only the destination byte differs:
 *
 *   H'201384  row +H'09 -> +0 of the record
 *   H'201420  row +H'0B -> +2 when bit 6 of H'115D95 is up, else +1
 *   H'2014F0  row +H'0D, low nibble -> +3
 *   H'20158E  row +H'0F -> +4            (pattern_default_restore)
 */
static u32 sew_row(void)
{
    return REG32(0x00115CC4UL +
        (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115D84UL) << 2)));
}

static void sew_default_restore(u8 v, u32 at)
{
    const u16 n    = REG16(0x00115CB2UL);
    const u32 copy = 0x00115DAEUL + (u32)((u16)(n << 4));

    REG8(copy) = (u8)(REG8(copy) & 0x80);

    FLASH_BUSY |= 0x20;
    rom_flash_write(&v, at + (u32)((u16)((u16)0x000A * n)), 1);
    FLASH_BUSY &= (u8)~0x20;

    sew_variant_load();
}

void sew_param_a_default_restore(void)
{
    sew_default_restore(REG8(sew_row() + 0x09), 0x0057D000UL);
}

void sew_param_b_default_restore(void)
{
    const u8 v = REG8(sew_row() + 0x0B);
    const u16 n = REG16(0x00115CB2UL);
    const u32 copy = 0x00115DAEUL + (u32)((u16)(n << 4));

    /* H'20147A. The branch is INSIDE the flash window here, so the copy and
     * the bit go down whichever byte is written. */
    REG8(copy) = (u8)(REG8(copy) & 0x80);

    FLASH_BUSY |= 0x20;
    if (REG8(0x00115D95UL) & 0x40) {
        rom_flash_write(&v, 0x0057D002UL + (u32)((u16)((u16)0x000A * n)), 1);
    } else {
        rom_flash_write(&v, 0x0057D001UL + (u32)((u16)((u16)0x000A * n)), 1);
    }
    FLASH_BUSY &= (u8)~0x20;

    sew_variant_load();
}

void stitch_width_default_restore(void)
{
    sew_default_restore((u8)(REG8(sew_row() + 0x0D) & 0x0F), 0x0057D003UL);
}

/* H'202F62, H'202F6A and H'202F72. The same three readers again -- the ROM
 * has two copies of each -- and H'202F7A, H'202F82 and H'202F8E, the writers
 * that pair with them. The first two writers put the value through the knob
 * setters as well as the byte. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'202F62: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

u8 stitch_width_get2(void)
{
    return REG8(0x00FFFEEAUL);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
u8 sew_param_a_get2(void)
{
    return REG8(0x00115C84UL);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
u8 sew_param_b_get2(void)
{
    return REG8(0x00FFFEE7UL);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
void stitch_width_put(u8 v)
{
    REG8(0x00FFFEEAUL) = v;
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
void sew_param_a_put(u8 v)
{
    REG8(0x00115C84UL) = v;
    (void)sew_param_a_set(v);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
void sew_param_b_put(u8 v)
{
    REG8(0x00FFFEE7UL) = v;
    (void)sew_param_b_set(v);
}

/* H'201094. One pattern's working copy written back into flash.
 *
 * The catalogue's own byte at H'16 gets bit 7 raised -- "this one has been
 * changed" -- in the copy at H'115DAE and in flash, and then NINE bytes go
 * out to the pattern's ten-byte record at H'57D000, in the same shape
 * pattern_defaults_load reads them back in:
 *
 *   +0     H'115C84          +4     H'FFFEEC
 *   +1/+2  H'115C86, bit 6 of H'115D95 picking which
 *   +3     H'FFFEEA          +5     H'115D88
 *   +6..7  the word at H'110D00
 *   +8..9  the word at H'110D02
 *
 * The low nibble of H'115D9B is cleared in RAM on the way through -- the
 * byte is not written to flash at all -- and the defaults are read back at
 * the end, which is what makes the change take.
 *
 * V2's H'2012EC writes FOUR bytes into four-byte records at H'57B6D6.
 */
void pattern_settings_write(u16 n)
{
    const u32 rec  = stitch_record(n);
    const u32 copy = 0x00115DAEUL + (u32)((u16)(n << 4));
    const u32 dst  = 0x0057D000UL + (u32)((u16)((u16)0x000A * n));
    u8 mark = REG8(rec + 0x16);

    FLASH_BUSY |= 0x20;

    REG8(copy) = (u8)(REG8(copy) | 0x80);
    mark = (u8)(mark | 0x80);
    rom_flash_write(&mark, rec + 0x16, 1);

    rom_flash_write((const void *)0x00115C84UL, dst + 0, 1);
    if (REG8(0x00115D95UL) & 0x40) {
        rom_flash_write((const void *)0x00115C86UL, dst + 2, 1);
    } else {
        rom_flash_write((const void *)0x00115C86UL, dst + 1, 1);
    }

    REG8(0x00115D9BUL) = (u8)(REG8(0x00115D9BUL) & 0xF0);

    rom_flash_write((const void *)0x00FFFEEAUL, dst + 3, 1);
    rom_flash_write((const void *)0x00FFFEECUL, dst + 4, 1);
    rom_flash_write((const void *)0x00115D88UL, dst + 5, 1);
    rom_flash_write((const void *)0x00110D00UL, dst + 6, 2);
    rom_flash_write((const void *)0x00110D02UL, dst + 8, 2);

    FLASH_BUSY &= (u8)~0x20;
    pattern_defaults_load();
}

/* H'20158E. One default put back: byte H'0F of the current variant's row
 * becomes the pattern's own byte +4 in flash, the working copy's kind is cut
 * back to bit 7, and the variants are loaded again.
 *
 * Nothing in V2 corresponds; it was one of the two stubs the foot-pressure
 * screen carried. */
void pattern_default_restore(void)
{
    const u16 n = REG16(0x00115CB2UL);
    const u32 row =
        REG32(0x00115CC4UL + (u32)(long)(short)(u16)(REG8(0x00115D84UL) << 2));
    const u32 copy = 0x00115DAEUL + (u32)((u16)(n << 4));
    u8 v = REG8(row + 0x0F);

    REG8(copy) = (u8)(REG8(copy) & 0x80);

    FLASH_BUSY |= 0x20;
    rom_flash_write(&v, 0x0057D004UL + (u32)((u16)((u16)0x000A * n)), 1);
    FLASH_BUSY &= (u8)~0x20;

    sew_variant_load();
}

/* H'20127C. The pattern at H'115CB2 written back -- and with it the whole
 * run, when the run is one.
 *
 * The walk back is the same six instructions as stitch_working_refresh's:
 * while the record's byte H'17 reads H'01 the entry is a continuation, so
 * one step back and ask again. A head of H'0F means a run of sixteen and
 * all of them are written; anything else means the one at H'115CB2.
 *
 * V2's H'2022A0 starts from H'FFFEE0 plus H'FFFEFD, walks forward and then
 * back counting, and takes a head of H'10 for the run -- none of which is
 * here.
 */
void pattern_settings_store(void)
{
    u16 at = REG16(0x00115CB2UL);
    u8 cat;

    for (;;) {
        cat = REG8(stitch_record(at) + 0x17);
        if (cat != 0x01) break;
        at = (u16)(at - 1);
    }

    if (cat == 0x0F) {
        u8 n;

        for (n = 0; n <= 0x0F; n++) {
            pattern_settings_write(at);
            at = (u16)(at + 1);
        }
        return;
    }

    pattern_settings_write(REG16(0x00115CB2UL));
}
