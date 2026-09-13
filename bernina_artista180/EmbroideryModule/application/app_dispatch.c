/* The embroidery module's main loop, rebuilt in C.
 *
 * H'20112A. This is the routine app_init falls into and never leaves: a
 * single flat span that ends in BRA to its own top (H'2017F2 -> H'20112A),
 * so it is an infinite loop, one pass of the machine per turn. app.h names
 * it main_dispatch.
 *
 * A pass is three things in order:
 *
 *   1. The download / link mode word at H'FFFEE8, and a row of one-shot
 *      request flags in H'0203D4..H'0203DF, each of which -- when set --
 *      selects exactly one handler and clears itself. The last of the flags,
 *      H'0203DC, is itself a small code dispatched through a computed jump
 *      (the eleven-key table at H'201496).
 *
 *   2. The screen/session housekeeping at H'20157C onward: a second computed
 *      jump (the fourteen-entry table at H'201604) keyed on H'FFFEE6, then a
 *      long chain of "if this byte is set, run its handler" tests.
 *
 *   3. A closing block of the same shape (H'20177A onward) and the per-pass
 *      tick at H'2017E4, and back to the top.
 *
 * Almost everything a pass does is delegated to routines that are not yet
 * reconstructed. Rather than stub each one -- which would make the loop do
 * nothing and lose the point of writing it -- every call here reaches the
 * real routine at its original address through the small native-ABI thunks
 * below. Spliced into the image, this loop runs the machine; read here, it
 * is the map of which routine each request reaches, which is the work list
 * for the rest of the module.
 *
 * The control flow is transcribed as it stands, labels and all, because the
 * original is a web of forward jumps into shared tails (H'20157C, H'2017E4,
 * H'201688, H'201766) that no structured rewrite reproduces exactly.
 */

#include "app_native.h"

/* ONE PASS, split out so it can be compared.
 *
 * The original is an infinite loop -- H'2017F2 is `BRA H'20112A`, its own
 * top -- so a call-and-compare of it never returns on either side. The pass
 * is a function here and the loop is the two lines below it, which is the
 * same program; and the cases seed `RTS` over those four bytes at H'2017F2
 * so the original does one pass and comes back too.
 *
 * Nothing else about the transcription changes: the labels, the forward
 * jumps into shared tails, and the native calls are all as they were.
 */
void main_dispatch_pass(void)
{
    u8 mode, d8, k, idx;
    u32 base, r;

    /* ---- H'20112A: the link/download mode word ---------------------- */
    if (REG8(0xFFFEE8UL) == 0) {
        if (REG16(0xFFFED0UL) == 0) goto L2011D0;
    }

    /* H'20113C */
    if (REG8(0xFFFEE8UL) != 0x00) goto L20116A;

    /* mode 0: a full command word in the low nibble pair means "start". */
    if ((REG16(0xFFFED0UL) & 0x0F00) != 0x0F00) goto L201160;
    REG8(0xFFFEE8UL) = 0x01;
    goto L2011C4;
L201160:
    REG16(0xFFFED0UL) = 0;
    goto L2011C4;

L20116A:
    if (REG8(0xFFFEE8UL) != 0x01) goto L2011B0;
    /* mode 1: arm a session. */
    REG8(0xFFFEE5UL) = 0;
    REG8(0xFFFEE6UL) = 0;
    REG8(0xFFFEECUL) = 0;
    REG16(0xFFFED0UL) = 0;
    P4DDR = 0x21;
    P4DR  = 0x21;
    REG8(0xFFFEE8UL) = 0x02;
    REG8(0x0201DFUL + item_base()) = 0x01;
    goto L2011C4;

L2011B0:
    if (REG8(0xFFFEE8UL) != 0xFF) goto L2011BE;
    REG16(0xFFFED0UL) = 0;
    goto L2011C4;
L2011BE:
    link_command();
    /* fall through */
L2011C4:
    if (REG8(0xFFFEEBUL) != 0) link_close();

L2011D0:
    if (REG8(0xFFFEE5UL) == 0) goto L201582;
    REG8(0x0205A8UL) = 0x01;
    REG8(0xFFFED8UL) |= 0x01;

    d8 = REG8(0x0203D8UL);
    if (d8 == 0) goto L20128E;
    if (d8 != 0x01) goto L201260;

    /* 0203D8 == 1 */
    mode = REG8(0xFFFEEAUL);
    if (mode == 0x01) goto L20122A;
    if (mode != 0x00) goto L20125C;
    REG8(0xFFFD42UL) = 0;
    motion_reset();
    REG8(0xFFFD42UL) = 1;
    REG8(0xFFFEEAUL) = (u8)(REG8(0xFFFEEAUL) + 1);
    /* fall through */
L20122A:
    if (REG8(0x020886UL) != 0) goto L20125C;
    if (REG8(0x02089EUL) != 0) goto L20125C;
    REG8(0x0203D8UL) = 0;
    REG8(0xFFFEE5UL) = 0;
    REG8(0x020889UL) = 0x08;
    link_session_reset();
    REG8(0xFFFEEAUL) = 0;
L20125C:
    goto L2017E4;

L201260:
    if (d8 != 0x02) goto L20127A;
    motion_start();
    REG8(0x0203D8UL) = 0;
    REG8(0xFFFEE5UL) = 0;
    goto L2017E4;
L20127A:
    if (d8 != 0x04) goto L20128E;
    port_ab_all_high();
    REG8(0x0203D8UL) = 0;
    goto L20157C;

L20128E:
    if (REG8(0x0203D4UL) != 0) goto L20129E;
    if (REG8(0x0203D5UL) == 0) goto L2012A6;
L20129E:
    ready_sequence();
    goto L20157C;

L2012A6:
    if (REG8(0x0203D7UL) == 0) goto L2012D0;
    REG8(0xFFFED8UL) |= 0x10;
    if (REG8(0xFFFEFEUL) & 0x01) {
        hoop_place();
    } else {
        hoop_nudge();
    }
    goto L20157C;

L2012D0:
    if (REG8(0x0203D6UL) != 0) {
        sew_command();
        goto L20157C;
    }

    /* H'2012E0: the display/pattern request flag. */
    if (REG8(0x0203D9UL) == 0) goto L20140E;

    if (settings_poll() != 0 && status_ready_query() != 0) {
        screen_frame_update();
        REG8(0xFFFEDAUL) |= 0x08;
        REG8(0xFFFDB7UL) = 0x01;
        if (!(REG8(0x028E8EUL) & 0x04)) design_prepare(0x01);
    }
    /* H'201320 */
    if (item_record_valid() != 0 &&
        REG8(0xFFFDB7UL) == 0x01 &&
        item_attr3_query() == 0 &&
        status_ready_query() != 0) {
        base = item_base();
        r = design_load(REG8(0x0201DCUL + base));
        REG8(0x020776UL) = (u8)r;
        if ((u8)r == 0) {
            base = item_base();
            (void)slot_cmd_open(REG8(0x0201DCUL + base),
                                (u16)REG8(0x0201DDUL + base));
        }
        item_defaults_reset();
        REG32(0x028F44UL) = 0;
        REG8(0xFFFDB7UL) = 0;
        /* THESE TWO STAY NATIVE, and both are rebuilt: design_prepare
         * is H'209EEE and screen_needs_redraw is H'209C02.
         *
         * H'209C02 answers in R6L and never touches R6H on the path
         * that leaves first -- so the WORD its caller stores below is
         * half its answer and half whatever the previous call left in
         * ER6, which here is H'209EEE's leftover. Calling either as C
         * breaks the chain: GCC has no reason to leave anything
         * particular in ER6, and the reconstruction would store a high
         * byte the machine does not.
         *
         * Switching them needs both routines to carry ER6 explicitly,
         * the way design_fits does for H'2186AC -- and cases for it,
         * which neither has today. */
        nat_a(0x209EEE, 0);
    }

    /* H'2013A4: the current item's screen slot.
     *
     * THE WORD STORED IS NOT H'209C02'S ANSWER. Only R6L is tested, and
     * H'212F68 runs between that test and the two stores -- so what lands
     * in H'028E96 and H'0205A4 is whatever H'212F68 left in R6. Written as
     * `res`, which is what reading the source suggests, the pass stored the
     * redraw flag instead; the main-loop cases caught it.
     */
    {
        u16 res = nat_rw(0x209C02);
        if ((u8)res != 0) {
            const u16 v = sew_time_estimate(0);   /* H'212F68; R0 leak, see it */
            base = (u32)(u16)(REG8(0x0201DCUL + item_base()) << 1);
            REG16(0x028E96UL + base) = v;
            REG16(0x0205A4UL) = v;
        } else {
            /* H'2013DA */
            base = (u32)(u16)(REG8(0x0201DCUL + item_base()) << 1);
            REG16(0x028E96UL + base) = REG16(0x0205A4UL);
        }
        /* H'201402 */
        REG8(0x0203D9UL) = 0;
    }
    goto L20157C;

L20140E:
    if (REG8(0x0203DAUL) != 0) { stitch_step(); goto L20157C; }
    if (REG8(0x0203DDUL) != 0) { request_dd_dispatch(); goto L20157C; }
    if (REG8(0x0203DEUL) != 0) { request_de_dispatch(); goto L20157C; }

    k = REG8(0x0203DBUL);
    if (k != 0) {
        if (k >= 0x01 && k <= 0x03) design_transform();
        REG8(0x0203DBUL) = 0;
        goto L20157C;
    }

    /* H'201460: the H'0203DC code, dispatched through the key table. */
    k = REG8(0x0203DCUL);
    if (k == 0) goto L20157C;
    REG8(0xFFFDBDUL) = k;
    switch (k) {
    case 0x01:  /* H'2014CE */
        link_position_request();
        break;
    case 0x02:  /* H'2014D6 */
        port_ab_all_high();
        REG8(0xFFFDBBUL) = 0;
        REG8(0xFFFDBAUL) = 0;
        REG8(0x0203DCUL) = 0;
        break;
    case 0x04:  /* H'2014F2 */
        REG8(0xFFFED8UL) &= (u8)~0x01;
        REG8(0xFFFED8UL) &= (u8)~0x02;
        REG8(0xFFFED7UL) &= (u8)~0x08;
        REG8(0x0203DCUL) = 0;
        break;
    case 0x10:  /* H'201514 */
        link_advance();
        REG8(0x0203DCUL) = 0;
        break;
    case 0x12:  /* H'201522 */
        calibrate_x();
        REG8(0x0203DCUL) = 0;
        break;
    case 0x13:  /* H'201530 */
        calibrate_y();
        REG8(0x0203DCUL) = 0;
        break;
    case 0x14:  /* H'20153E */
        REG8(0xFFFDBDUL) = 0;
        link_flags_clear();
        REG8(0x0203DCUL) = 0;
        break;
    case 0x20:  /* H'201552 */
    case 0x21:
        park_and_restore();
        break;
    case 0x30:  /* H'201558 */
        move_to_origin();
        break;
    case 0x40:  /* H'20155E */
        REG8(0x0206A6UL) |= 0x08;
        REG8(0x0203DCUL) = 0;
        break;
    default:    /* H'201572 */
        REG8(0x0203DCUL) = 0;
        break;
    }
    goto L20157C;

/* ---- H'20157C: screen and session housekeeping ---------------------- */
L20157C:
    session_housekeeping();
    goto L2015A6;

L201582:
    if ((REG8(0xFFFED8UL) & 0x21) == 0 &&
        REG8(0x020886UL) == 0 &&
        REG8(0x02089EUL) == 0) {
        REG8(0xFFFED8UL) &= (u8)~0x10;
    }
L2015A6:
    if (REG8(0xFFFEE6UL) == 0) goto L201688;
    REG8(0xFFFED8UL) |= 0x02;
    if (REG8(0x020886UL) != 0) goto L201688;
    if (REG8(0x02089EUL) != 0) goto L201688;
    REG8(0x02088AUL) = REG8(0xFFFEE6UL);
    REG8(0x020889UL) = 0x05;

    idx = (u8)(REG8(0xFFFEE6UL) - 1);
    if (idx > 0x0D) goto L201672;
    switch (idx) {
    case 0x00:  /* H'20163C, FFFEE6 == 1 */
        if (REG8(0x0206A6UL) & 0x40) REG8(0x0206AAUL) = (u8)(REG8(0x0206AAUL) + 1);
        break;
    case 0x0D:  /* H'20166C, FFFEE6 == 0x0E */
        block_index_locate();
        break;
    default:    /* H'201656..H'20166A: nothing but the merge */
        break;
    }
L201672:
    REG8(0xFFFED8UL) &= (u8)~0x02;
    link_session_reset();
    REG8(0xFFFEE6UL) = 0;

L201688:
    if (REG8(0x0206AEUL) != 0) settings_request_run();
    if (REG8(0x0203DFUL) != 0) request_c0_dispatch();
    panel_switch_poll();
    link_handshake_step();
    if (panel_state_update() != 0) REG8(0xFFFDB3UL) = 0x01;

    if (REG8(0xFFFDB3UL) != 0) goto L2016CA;
    if (REG8(0x0205A7UL) == 0) goto L20177A;

L2016CA:
    if (REG16(0x02058EUL) != 0) goto L201772;
    if ((REG8(0xFFFED8UL) & 0x21) != 0) goto L201766;
    if (REG8(0x020886UL) != 0) goto L201766;
    if (REG8(0x02089EUL) != 0) goto L201766;
    if ((REG8(0xFFFED8UL) & 0x22) != 0) goto L201766;
    if (REG8(0x020886UL) != 0) goto L201766;
    if (REG8(0x02089EUL) != 0) goto L201766;
    if (REG8(0x020886UL) != 0) goto L20175A;
    if (REG8(0x02089EUL) != 0) goto L20175A;
    if (REG8(0x0205A7UL) == 0) goto L20173A;
    REG8(0x0205A8UL) = 0;
    REG8(0xFFFEDAUL) = 0x10;
    REG8(0x0205A7UL) = 0;
L20173A:
    REG8(0x020889UL) = 0x07;
    REG8(0xFFFED9UL) |= 0x20;
    link_session_reset();
    REG8(0xFFFDB3UL) = 0;
    goto L201764;
L20175A:
    REG16(0x02058EUL) = 0x03E8;
    goto L201764;
L201764:
    goto L201770;
L201766:
    REG16(0x02058EUL) = 0x03E8;
    goto L201770;
L201770:
    goto L20177A;
L201772:
    REG16(0x02058EUL) = (u16)(REG16(0x02058EUL) - 1);
    /* fall through */

L20177A:
    if (REG8(0xFFFED8UL) & 0x80) home_sequence();
    if (REG8(0xFFFED7UL) & 0x04) phase5_enter();
    if (REG8(0xFFFEDAUL) & 0x03) session_end_sequence();
    if (REG8(0xFFFDB6UL) != 0)   link_teardown();
    if (REG8(0xFFFEF5UL) != 0)   slot_ident_step();
    if (REG8(0xFFFEF6UL) != 0)   slot_offset_step();
    if (REG8(0xFFFEF7UL) != 0)   identity_write();
    if (!(REG8(0xFFFED9UL) & 0x10)) REG8(0xFFFDBAUL) = 0;

L2017E4:
    nat0(0x20022A);
    if (REG8(0xFFFF71UL) & 0x01) serial_tick_service();   /* BTST #0,@TSR1:8 */
    /* H'2017F2: BRA back to the top -- the loop is in main_dispatch. */
}

void main_dispatch(void)
{
    for (;;)
        main_dispatch_pass();
}
