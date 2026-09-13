/* The session and slot routines the main loop and the card path reach,
 * rebuilt in C.
 *
 * Six routines that had nothing in common but being the last few things
 * H'2072DE and main_dispatch still reached at their original addresses.
 * They are grouped here rather than scattered because none is big enough
 * to want a file.
 *
 *   H'21BE3A  colour_sequence_apply   rebuild the colour order for an item
 *   H'21BF82  colour_table_sync       has the colour list changed?
 *   H'211814  slot_ident_step         a two-step latch over the identity
 *   H'2117A2  slot_offset_step        the same shape over the offset
 *   H'20DBBA  request_de_dispatch     H'0203DE, ten arms
 *   H'210F08  home_sequence           H'FFFEF0, the go-home state machine
 */

#include "app_native.h"

/* ---- H'21BF82: has the colour list changed since last time? ------------
 *
 * H'028246 is the item's colour list and H'021F74 the copy this routine
 * keeps. It walks both, counts how many entries match, and copies the live
 * one over the copy as it goes -- so the answer is about the state BEFORE
 * the call and the copy is up to date after it.
 *
 * It answers 0 only when everything agrees: every entry matched, the design
 * index is the one at H'021F8A, and the count is the one at H'021F89.
 * Otherwise it records those two, clears the sequence's working state and
 * answers 1.
 */
u8 colour_table_sync(void)
{
    u8 i, same = 0;

    for (i = 0; i < REG8(0x00028244UL); i++) {
        if (REG8(0x00021F74UL + i) == REG8(0x00028246UL + i))
            same++;
        REG8(0x00021F74UL + i) = REG8(0x00028246UL + i);
    }

    if (i == same                                       /* H'21BFCC */
        && REG8(0x000201DCUL + item_base()) == REG8(0x00021F8AUL)
        && REG8(0x00028244UL) == REG8(0x00021F89UL))
        return 0;

    REG8(0x00021F8AUL) = REG8(0x000201DCUL + item_base());
    REG8(0x00021F89UL) = REG8(0x00028244UL);
    REG32(0x00028F44UL) = 0;
    REG8(0x00021F72UL) = 0;
    REG8(0x00021F73UL) = 0;
    REG8(0x00028245UL) = 0;
    REG8(0x00028243UL) = 0;
    return 1;
}

/* ---- H'21BE3A: rebuild the colour order --------------------------------
 *
 * The last routine H'2072DE still reached at its own address. It runs when
 * the item's attribute bit says the design has colours to sequence, and it
 * is guarded twice: a clear attribute bit and a colour count above H'15
 * both raise H'FFFED4 bit 12 and give up without touching anything else.
 *
 * H'028243 is a one-shot latch. At zero it does the whole job -- delay,
 * clear the working tables, hand every colour in the list to H'219540 one
 * at a time, and step the latch. At one it skips straight to the tail. At
 * anything else it does nothing at all, not even the tail.
 *
 * The tail is five calls in a row, of which the middle two pass a byte
 * through: H'028245 goes into H'21C7AC, its answer into H'21C3DC, and that
 * answer back into H'028245.
 */
void colour_sequence_apply(void)
{
    if (item_attr3_query() == 0) {                      /* H'21BE46 */
        REG16(0xFFFED4UL) |= 0x1000;
        return;
    }
    REG8(0xFFFEDDUL) = (u8)(REG8(0xFFFEDDUL) & (u8)~0x02);
    REG8(0xFFFEDDUL) = (u8)(REG8(0xFFFEDDUL) & (u8)~0x04);
    REG8(0xFFFED9UL) |= 0x20;

    if (REG8(0x00028244UL) > 0x15) {                    /* H'21BE7E */
        REG16(0xFFFED4UL) |= 0x1000;
        return;
    }
    (void)colour_table_sync();                          /* H'21BE94 */

    if (REG8(0x00028243UL) != 0x01) {
        u8 i;

        if (REG8(0x00028243UL) != 0x00)                 /* H'21BEA6 */
            return;

        delay_service(0x0064);
        design_buffer_clear();
        clear_long_21CBC();
        delay_service(0x0064);

        for (i = 0; i < REG8(0x00028244UL); i++)        /* H'21BEC6 */
            (void)slot_open_sew(REG8(0x000201DCUL + item_base()),
                                (u16)(REG8(0x00028246UL + i) - 1), 0x001E,
                                0x0000);

        design_blocks_measure();
        REG8(0x00028243UL)++;
    }

    (void)terminator_restore(REG8(0x00028245UL));       /* H'21BF1C: its
                                                         * answer went to
                                                         * H'21C3DC's R6,
                                                         * which is unread */
    REG8(0x00028245UL) = design_blocks_fit();
    terminator_stamp(REG8(0x00028245UL));      /* H'21C748 takes H'21C3DC's
                                                * answer, still in R6L */
    design_copy_prepare();
    link_restart_wait();
}

/* ---- H'211814 and H'2117A2: two latches of the same shape --------------
 *
 * A byte at H'FFFEF5 (or H'FFFEF6) with three states. At 1 the routine
 * saves a value, runs the pair H'2116BA / H'211700 that rewrites the slot
 * table under it, puts the value back and steps to 2. At 2 it waits for
 * H'FFFED8 bit 5 to clear and then resets, asking for phase 7 and a session
 * reset. Anything else and it does nothing.
 *
 * The two differ only in what they carry across: the identity pair at
 * H'028E7A, or the longword at H'028E8A, which is ADDED back rather than
 * restored -- H'2116BA leaves a delta there and this accumulates it.
 */
void slot_ident_step(void)
{
    if (REG8(0xFFFEF5UL) == 0x01) {
        const u8 a = REG8(0x00028E7AUL);
        const u8 b = REG8(0x00028E7BUL);

        identity_copy();
        REG8(0x00028E7AUL) = a;
        REG8(0x00028E7BUL) = b;
        identity_write();
        REG8(0xFFFEF5UL)++;
    } else if (REG8(0xFFFEF5UL) == 0x02) {
        if ((REG8(0xFFFED8UL) & 0x20) == 0) {
            REG8(0xFFFEF5UL)      = 0x00;
            REG8(0x00020889UL)    = 0x07;
            link_session_reset();                       /* H'2167F2 */
        }
    }
}

void slot_offset_step(void)
{
    if (REG8(0xFFFEF6UL) == 0x01) {
        const u32 was = REG32(0x00028E8AUL);

        identity_copy();
        REG32(0x00028E8AUL) = REG32(0x00028E8AUL) + was;
        identity_write();
        REG8(0xFFFEF6UL)++;
    } else if (REG8(0xFFFEF6UL) == 0x02) {
        if ((REG8(0xFFFED8UL) & 0x20) == 0) {
            REG8(0xFFFEF6UL)   = 0x00;
            REG8(0x00020889UL) = 0x07;
            link_session_reset();
        }
    }
}

/* ---- H'20DBBA: the H'0203DE request, ten arms -------------------------
 *
 * A jump table on H'0203DE - 1, bounded at 9, and eight of the ten arms are
 * a single call. The last two ask H'202426 for a mode and clear the request
 * themselves; the other eight leave it alone, so whatever they call is
 * responsible for clearing it.
 *
 * Whichever arm ran, a set H'FFFED4 bit 5 on the way out clears both
 * H'0203DE and H'0203FF -- the error bit wins over any of them.
 */
void request_de_dispatch(void)
{
    switch (REG8(0x000203DEUL)) {
    case 0x01: card_store_step(); break;
    case 0x02: card_load_one(); break;
    case 0x03: card_load_range(); break;
    case 0x04: card_load_capped(); break;
    case 0x05: card_format(); break;
    case 0x06: card_measure(); break;
    case 0x07: card_merge(); break;
    case 0x08: card_finish(); break;
    case 0x09:                                          /* H'20DC36 */
        work_block_copy(0x01);
        REG8(0x000203DEUL) = 0x00;
        break;
    case 0x0A:                                          /* H'20DC46 */
        work_block_copy(0x02);
        REG8(0x000203DEUL) = 0x00;
        break;
    default:                                            /* H'20DBC8 */
        break;
    }

    if ((REG16(0xFFFED4UL) & 0x0020) != 0) {            /* H'20DC56 */
        REG8(0x000203DEUL) = 0x00;
        REG8(0x000203FFUL) = 0x00;
    }
}

/* ---- H'210F08: the go-home sequence -----------------------------------
 *
 * H'FFFEF0 selects between two jobs and H'FFFEE7 walks the first one's three
 * steps. Every step waits for both axis busy counts to come back to 1 or
 * less before it does anything, which is the module's idle test throughout.
 *
 *   step 0/1  park at the origin with the home position at H'0018
 *   step 2    park at the origin with the home position at H'FFFF, and set
 *             the two axis flags so the next move re-homes
 *   step 3    idle again, and the sequence clears itself
 *
 * H'FFFEF0 at 2 is the other job: fill the design buffer with the pattern
 * H'FF H'AA H'55 H'00 for sixty bytes, cap it with H'80 H'81, run three
 * routines over it, then blank a thousand bytes and ask H'219746 for entry
 * 1. It polls H'20022A once per four bytes and once per byte, so it is the
 * long way round the same buffer twice.
 */
void home_sequence(void)
{
    u16 i;

    if (REG8(0xFFFEF0UL) == 0x01) {
        u8 step = REG8(0xFFFEE7UL);

        if (step == 0x00) {
            REG8(0xFFFEE7UL) = 0x01;                    /* H'210F2C */
            step = 0x01;
        }
        if (step == 0x01) {
            if (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01) {
                REG16(0xFFFD50UL) = 0x0000;
                REG16(0xFFFD52UL) = 0x0000;
                REG16(0xFFFD54UL) = 0x0018;
                REG16(0xFFFD56UL) = 0x0018;
                REG8(0xFFFD47UL)  = 0x01;
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();                         /* H'212836 */
            }
        } else if (step == 0x02) {
            if (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01) {
                REG16(0xFFFD50UL) = 0x0000;
                REG16(0xFFFD52UL) = 0x0000;
                REG16(0xFFFD54UL) = 0xFFFF;
                REG16(0xFFFD56UL) = 0xFFFF;
                REG8(0xFFFD47UL)  = 0x00;
                REG8(0xFFFD43UL)  = 0x01;
                REG8(0xFFFD44UL)  = 0x01;
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();
            }
        } else {                                        /* H'210FEC */
            if (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01) {
                REG8(0xFFFEE7UL) = 0x00;
                REG8(0xFFFEF0UL) = 0x00;
            }
        }
        return;
    }

    if (REG8(0xFFFEF0UL) != 0x02)                       /* H'211014 */
        return;

    REG8(0xFFFFC5UL) = 0x21;
    REG8(0xFFFFC7UL) = 0x21;
    for (i = 0; i < 0x003C; i += 4) {                   /* H'211022 */
        REG8(0x00028F48UL + i) = 0xFF;
        REG8(0x00028F49UL + i) = 0xAA;
        REG8(0x00028F4AUL + i) = 0x55;
        REG8(0x00028F4BUL + i) = 0x00;
        nat0(0x20022AUL);
    }
    REG8(0x00028F48UL + i) = 0x80;
    REG8(0x00028F49UL + i) = 0x81;
    (void)region_defaults_arm();
    delay_service(0x0064);
    (void)design_prepare_sew();
    for (i = 0; i < 0x03E8; i++) {                      /* H'2110A4 */
        REG8(0x00028F48UL + i) = 0x00;
        nat0(0x20022AUL);
    }
    (void)slot_cmd_open(0x0001, 0x0000);
    REG8(0xFFFEE7UL) = 0x00;
    REG8(0xFFFEF0UL) = 0x00;
}

/* ---- H'20F250: the H'0203DD request, twenty-four arms ------------------
 *
 * The bigger of main_dispatch's two request dispatchers, and the one that
 * carries the panel's commands. It drives two port bytes high, clears
 * H'FFFED4 bit 14, runs one arm, and clears the request on the way out --
 * so an arm that wants the request to survive cannot have it.
 *
 * H'FFFED4 BIT 14 IS "THAT WAS REFUSED". Almost every arm is gated on a bit
 * of H'FFFEDB -- bit 1 for most, bit 2 for the first and the twenty-third --
 * and when the gate is shut the arm does nothing except set that bit back.
 * Since the routine clears it first, the bit reads afterwards as "the
 * request I just made was not allowed".
 *
 * ARMS 13 TO 21 ARE ONE ARM NINE TIMES: fetch, store the arm number less
 * twelve into H'021CC0 through H'219224, hand zero to H'21966A, and raise
 * H'FFFDB5. Arm 12 is the same with a zero instead of a number and without
 * the H'FFFDB5. They are written out here as a loop over the number, which
 * is the only place in this file that departs from the original's shape.
 *
 * Ten of the twenty-four are a single call to something that is not rebuilt.
 */
void request_dd_dispatch(void)
{
    const u8 req = REG8(0x000203DDUL);

    REG8(0xFFFFC5UL) = 0x21;
    REG8(0xFFFFC7UL) = 0x21;
    REG16(0xFFFED4UL) = (u16)(REG16(0xFFFED4UL) & (u16)~0x4000);

    if (req >= 0x01 && req <= 0x18) {
        switch (req) {
        case 0x01:                                      /* H'20F2F4 */
            if ((REG8(0xFFFEDBUL) & 0x04) == 0) {
                REG16(0xFFFED4UL) |= 0x4000;
                break;
            }
            if ((REG8(0xFFFED9UL) & 0x02) != 0
                && (REG8(0xFFFEDBUL) & 0x04) != 0
                && REG8(0x000201DFUL + item_base()) == 0x01) {
                (void)region_defaults_arm();
                if ((s16)(u16)tick_counter_get() < 0x000F)
                    REG8(0xFFFEDBUL) |= 0x08;
            } else if ((REG8(0xFFFED9UL) & 0x02) != 0) {
                card_slot_scan();                       /* H'20F346 */
                if (REG8(0x000206A1UL) != 0 && REG8(0x000206A3UL) == 0)
                    REG8(0xFFFEDBUL) |= 0x08;
            } else {
                (void)region_defaults_arm();                       /* H'20F366 */
                if ((s16)(u16)tick_counter_get() < 0x000F)
                    REG8(0xFFFEDBUL) |= 0x08;
            }
            REG8(0xFFFEDEUL) = 0x00;
            REG8(0xFFFED9UL) |= 0x20;
            REG8(0xFFFDB5UL) = 0x01;
            break;

        case 0x02: panel_card_status(); break;
        case 0x07: panel_refresh(); break;
        case 0x06: panel_progress(); break;
        case 0x09: panel_ready_status(); break;
        case 0x0A: panel_enter_edit(); break;
        case 0x0B: panel_restore_kind(); break;

        case 0x03:                                      /* H'20F3B4 */
            if ((REG8(0xFFFEDBUL) & 0x02) != 0)
                (void)slot_sew_check((u16)REG8(0x000201DCUL + item_base()));
            else
                REG16(0xFFFED4UL) |= 0x4000;
            break;

        case 0x04:                                      /* H'20F3EE */
            if ((REG8(0xFFFEDBUL) & 0x02) == 0 || status_ready_query() == 0) {
                REG16(0xFFFED4UL) |= 0x4000;
                break;
            }
            {
                const u32 ib = item_base();
                u8 ok;

                session_reopen();
                (void)store_word_21CC0((u16)REG8(0x000201E1UL + ib));
                ok = design_load(REG8(0x000201DCUL + ib));
                if (ok == 0)
                    (void)slot_cmd_open(REG8(0x000201DCUL + ib),
                                        (u16)REG8(0x000201DDUL + ib));
                (void)design_scan_flags();
                if (ok == 0) {
                    (void)slot_load_stream(REG8(0x000201DCUL + ib),
                                           (u16)REG8(0x000201DDUL + ib));
                    design_tail_shift(0x01);
                }
                item_defaults_reset();                  /* H'2023D2 */
                REG8(0xFFFDB7UL) = 0x00;
                design_prepare(0x00, PREPARE_END_MAIN);                   /* H'209EEE, R6L = 0 */
                REG8(0x000206A6UL) =
                    (u8)(REG8(0x000206A6UL) & (u8)~0x40);
            }
            break;

        case 0x05:                                      /* H'20F5C0 */
            if ((REG8(0xFFFEDBUL) & 0x02) != 0) {
                colour_sequence_apply();                /* H'21BE3A */
                delay_service(0x0064);
            } else {
                REG16(0xFFFED4UL) |= 0x4000;
            }
            break;

        case 0x08:                                      /* H'20F4D6 */
            if ((REG8(0xFFFEDBUL) & 0x02) == 0) {
                REG16(0xFFFED4UL) |= 0x4000;
                break;
            }
            if (item_attr3_query() != 0)
                REG8(0xFFFDB5UL) = 0x01;
            if (REG8(0xFFFDB5UL) != 0 && status_ready_query() != 0) {
                session_reopen();
                (void)store_word_21CC0(0x0000);
                (void)session_close(0x0001);
                REG8(0xFFFDB5UL) = 0x00;
            }
            break;

        case 0x16:                                      /* H'20F52E, arm 22 */
            if ((REG8(0xFFFED9UL) & 0x02) == 0) {
                if ((REG8(0xFFFEDBUL) & 0x02) != 0) {
                    REG8(0xFFFDB5UL) = 0x01;
                    session_reopen();
                    (void)store_word_21CC0(0x0000);
                    (void)session_close(0x0000);
                } else {
                    REG16(0xFFFED4UL) |= 0x4000;
                }
            }
            if ((REG8(0xFFFED9UL) & 0x02) != 0) {       /* H'20F56A */
                if ((REG8(0xFFFEDBUL) & 0x04) != 0
                    && REG8(0x000201DFUL + item_base()) == 0x01) {
                    REG8(0xFFFDB5UL) = 0x01;
                    session_reopen();
                    (void)store_word_21CC0(0x0000);
                    (void)session_close(0x0000);
                } else {
                    REG8(0xFFFDB5UL) = 0x01;            /* H'20F5B0 */
                    card_thumbnails();
                }
            }
            break;

        case 0x17:                                      /* H'20F82E, arm 23 */
            REG8(0x000201DFUL + item_base()) = 0x01;
            panel_state_update();
            if ((REG8(0xFFFEDBUL) & 0x04) != 0)
                REG16(0xFFFED4UL) = (u16)(REG16(0xFFFED4UL) & (u16)~0x4000);
            else
                REG16(0xFFFED4UL) |= 0x4000;
            break;

        case 0x18:                                      /* H'20F872, arm 24 */
            REG8(0x000201DFUL + item_base()) = 0x04;
            panel_state_update();
            break;

        default:                                        /* arms 12 to 21 */
            if ((REG8(0xFFFEDBUL) & 0x02) != 0) {
                session_reopen();
                (void)store_word_21CC0((u16)(req - 0x0C));
                (void)session_close(0x0000);
                if (req != 0x0C)                        /* arm 12 has none */
                    REG8(0xFFFDB5UL) = 0x01;
            } else {
                REG16(0xFFFED4UL) |= 0x4000;
            }
            break;
        }
    }

    REG8(0x000203DDUL) = 0x00;                          /* H'20F88E */
}

/* ---- The design measurers the session runs before a sew ---------------
 * H'21C05E walks the working design at H'03C7C8 and measures each colour
 * block; H'21C3DC works out how many of those blocks fit the hoop; H'21C80A
 * copies the design to the sewing buffer and prepares it. */

#define WORK    0x0003C7C8UL

/* The block index's word slot in the two per-item tables. */
static u32 item_word(void)
{
    return (u32)REG8(0x000201DCUL + item_base()) * 2;
}

/* One colour block closed at position `pos` (just past its 80 xx pair):
 * its spans, their tenths, and where it ended. */
static void block_close(u8 blk, u16 pos, s16 amin, s16 amax, s16 bmin,
                        s16 bmax)
{
    const u32 w = (u32)blk * 2;

    REG16(0x00021F1EUL + w) = (u16)(amax - amin);
    REG16(0x00021F48UL + w) = (u16)(bmax - bmin);
    REG8(0x00028270UL + blk) = (u8)((s16)(amax - amin) / 10);
    REG8(0x00028285UL + blk) = (u8)((s16)(bmax - bmin) / 10);
    REG16(0x00021EF4UL + w) = (u16)(pos - 2);
}

/* H'21C05E.  Measure the design's colour blocks. Pairs are read from
 * H'03C7C8; a plain pair is a delta and moves the two running sums, whose
 * extremes are kept. An H'80 pair is a command, dispatched on its second
 * byte: H'81 closes the last block and stops; H'80 skips the pair after
 * it; the odd codes H'01, 03, 05, 07, 09, 0D, 0F close a block and start
 * the next -- and when that was the last block, overwrite the command's
 * second byte with H'81 and stop; the even codes H'02, 04, 06, 0A, 0C, 0E
 * take the pair after them as one more delta. Past H'7CF6 the design is
 * cut with H'80 H'81 and H'FFFED4 bit 12 raised. The per-block tables are
 * cleared first.
 *
 * After a block boundary that is not the last the original reads the
 * following pair, accumulates it, and then zeroes every accumulator -- so
 * the pair is skipped and nothing of it survives; written as the skip. */
void design_blocks_measure(void)
{
    u8  blk = 0;
    s16 amin = 0, amax = 0, bmin = 0, bmax = 0, a = 0, b = 0;
    u16 pos = 0;

    clear_pos_tables();
    while (pos < 0x7D00) {
        u8 b0, b1;

        if (pos > 0x7CF6) {
            REG16(0xFFFED4UL) |= 0x1000;
            REG8(WORK + pos) = 0x80; pos++;
            REG8(WORK + pos) = 0x81; pos++;
        }
        b0 = REG8(WORK + pos); pos++;
        b1 = REG8(WORK + pos); pos++;
        if (b0 != 0x80) {
            a = (s16)(a + (s8)b0);
            b = (s16)(b + (s8)b1);
            if (a < amin) amin = a;
            if (a > amax) amax = a;
            if (b > bmax) bmax = b;
            if (b < bmin) bmin = b;
            continue;
        }
        switch (b1) {
        case 0x81:
            block_close(blk, pos, amin, amax, bmin, bmax);
            pos = 0x7D00;
            break;
        case 0x80:
            pos += 2;
            break;
        case 0x01: case 0x03: case 0x05: case 0x07: case 0x09: case 0x0D:
        case 0x0F:
            block_close(blk, pos, amin, amax, bmin, bmax);
            blk++;
            if (blk == REG8(0x00028244UL)) {
                REG8(WORK + pos - 1) = 0x81;
                pos = 0x7D00;
                REG16(0x00021EF4UL + (u32)blk * 2) = pos;
            } else {
                pos += 2;
                amin = amax = bmin = bmax = a = b = 0;
            }
            break;
        case 0x02: case 0x04: case 0x06: case 0x0A: case 0x0C: case 0x0E:
            b0 = REG8(WORK + pos); pos++;
            b1 = REG8(WORK + pos); pos++;
            a = (s16)(a + (s8)b0);
            b = (s16)(b + (s8)b1);
            if (a < amin) amin = a;
            if (a > amax) amax = a;
            if (b > bmax) bmax = b;
            if (b < bmin) bmin = b;
            break;
        default:
            break;
        }
    }
}

/* H'21C3DC.  How many colour blocks fit the hoop. The hoop's two bounds
 * H'0203E8/EA are clamped to H'60E and H'7D0 (a zero or a larger value
 * takes the clamp). Then block by block the first spans are summed and
 * the largest second span kept, both written to the item's slot in the
 * H'028ECE / H'028F06 tables, and extent_fits asked; the first block that
 * does not fit is backed out of both tables and stops the count. Answers
 * the number that fit. Its R6 argument is not read. */
u8 design_blocks_fit(void)
{
    u16 sum = 0, max = 0;
    u8 n = 0, i = 0;

    if (REG16(0x000203E8UL) > 0x060E || REG16(0x000203E8UL) == 0)
        REG16(0x000203E8UL) = 0x060E;
    if (REG16(0x000203EAUL) > 0x07D0 || REG16(0x000203EAUL) == 0)
        REG16(0x000203EAUL) = 0x07D0;
    while (i < REG8(0x00028244UL)) {
        sum = (u16)(sum + REG16(0x00021F1EUL + (u32)i * 2));
        if (REG16(0x00021F48UL + (u32)i * 2) > max)
            max = REG16(0x00021F48UL + (u32)i * 2);
        n++;
        REG16(0x00028ECEUL + item_word()) = sum;
        REG16(0x00028F06UL + item_word()) = max;
        if (extent_fits() == 0) {
            n--;
            sum = (u16)(sum - REG16(0x00021F1EUL + (u32)i * 2));
            REG16(0x00028ECEUL + item_word()) = sum;
            REG16(0x00028F06UL + item_word()) = max;
            break;
        }
        i++;
    }
    return n;
}

/* H'21C80A.  Copy the working design to the sewing buffer H'028F48, pair
 * by pair up to and including the H'80 H'81 terminator (or H'7D00 bytes),
 * then prepare it with design_prepare(2), and clear H'028F44. The
 * original loads the item's two table words into R0/R1 around the call and
 * stores them back after: design_prepare saves and restores both, so the
 * store puts back what was read -- and if design_prepare wrote those
 * slots, the old values win. Reproduced. ER1 at that call is the copy
 * count (E1, bytes copied, counted in the loop) over the size-Y word (R1):
 * the end offset design_prepare's shift starts from when the design's
 * terminator was eaten by a colour code before it -- see app_measure.c. */
void design_copy_prepare(void)
{
    u16 pos = 0;
    u16 w0, w1;

    while (pos < 0x7D00) {
        const u8 b0 = REG8(WORK + pos);
        const u8 b1 = REG8(WORK + pos + 1);

        REG8(0x00028F48UL + pos) = b0;
        REG8(0x00028F49UL + pos) = b1;
        pos += 2;
        if (b0 == 0x80 && b1 == 0x81)
            break;
    }
    w0 = REG16(0x00028ECEUL + item_word());
    w1 = REG16(0x00028F06UL + item_word());
    design_prepare(2, ((u32)pos << 16) | w1);
    REG16(0x00028ECEUL + item_word()) = w0;
    REG16(0x00028F06UL + item_word()) = w1;
    REG32(0x00028F44UL) = 0;
}
