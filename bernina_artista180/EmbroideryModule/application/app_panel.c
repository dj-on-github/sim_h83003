/* The ten arms H'20F250 dispatches to, rebuilt in C.
 *
 * request_dd_dispatch (app_session.c) is the panel's request dispatcher, and
 * ten of its twenty-four arms are a single call to one of these. They are
 * the panel's own state work: what the display shows about the card, which
 * item is being edited, and what the machine will do next.
 *
 *   H'20FF48  panel_card_status    the card's slot count and its warning bit
 *   H'2101B8  panel_refresh        redraw the item, keeping a rollback copy
 *   H'21006C  panel_progress       the two progress bytes at H'0282AE
 *   H'20FD70  panel_ready_status   whether the machine is ready to sew
 *   H'20FA4C  panel_enter_edit     start editing, and pick the item's kind
 *   H'20FCAA  panel_restore_kind   put a saved kind back and re-enter
 *   H'20D6DE  card_slot_scan       walk the card's occupied-slot bitmap
 *   H'20CD84  card_thumbnails      read up to fifteen slot thumbnails
 *   H'21042C  panel_state_update   the panel switch, and what changed
 *   H'20809C  design_scan_flags    walk the design and summarise it
 *
 * ONE FLAG RUNS THROUGH ALL OF THEM. H'FFFED4 bit 14 is the "that was
 * refused" bit request_dd_dispatch clears on the way in; every arm that
 * finds its own gate shut sets it back rather than doing anything. The gate
 * is usually H'FFFEDB bit 1 or 2, and H'FFFED9 bit 1 -- the board strap --
 * decides which half of an arm runs at all.
 *
 * H'0201DF, the current item's KIND byte, is the other thread. Four of these
 * write it and most of the rest branch on it; H'21042C is the one that
 * notices it has changed and acts, which is why five of the others call
 * H'21042C straight after writing it.
 */

#include "app_native.h"

#define KIND        (0x000201DFUL + item_base())
#define REFUSED     0x4000                  /* H'FFFED4 bit 14 */

static void refuse(void)
{
    REG16(0xFFFED4UL) |= REFUSED;
}

static void allow(void)
{
    REG16(0xFFFED4UL) = (u16)(REG16(0xFFFED4UL) & (u16)~REFUSED);
}

/* H'21921A answers in R6 with the high byte cleared, and five of these
 * compare it against H'0F as a word. Below H'0F sets H'FFFEDB bit 3, at or
 * above clears it -- "the tick counter has not run far enough yet". */
static void tick_gate(void)
{
    if ((s16)(u16)tick_counter_get() < 0x000F)
        REG8(0xFFFEDBUL) |= 0x08;
    else
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
}

/* H'219230, then H'219224 with a word, then H'21966A with another: the
 * three-call sequence eight arms of H'20F250 and four of these share. */
static void fetch_store_send(u16 store, u16 send)
{
    session_reopen();
    (void)store_word_21CC0(store);
    (void)session_close(send);
}

/* ---- H'20D6DE: walk the card's occupied-slot bitmap -------------------
 *
 * H'0206B4 (or H'0206B0) is a bitmap of which slots hold a design, walked
 * from the most significant bit down. H'0206AC (or H'0206A0) says how many
 * bits to skip first, and every set bit after that is handed to H'20D77C.
 * H'0206A7 bit 0 picks the pair, and the two halves stop at 32 bits and 24.
 */
void card_slot_scan(void)
{
    u32 bit = 0x80000000UL;
    u8  i;
    u16 n;

    card_pass_gate(0x06);                       /* H'20B56C */

    if ((REG8(0x000206A7UL) & 0x01) != 0) {
        for (i = 0; i < REG8(0x000206ACUL); i++)
            bit >>= 1;
        for (n = REG8(0x000206ACUL); n < 0x0020; n++) {
            if ((REG32(0x000206B4UL) & bit) == bit)
                card_slot_erase((u8)n);
            bit >>= 1;
        }
    } else {
        for (i = 0; i < REG8(0x000206A0UL); i++)
            bit >>= 1;
        for (n = REG8(0x000206A0UL); n < 0x0018; n++) {
            if ((REG32(0x000206B0UL) & bit) == bit)
                card_slot_erase((u8)n);
            bit >>= 1;
        }
    }
}

/* ---- H'20FF48: the card's slot count and its warning bit --------------- */
void panel_card_status(void)
{
    if ((REG8(0xFFFED9UL) & 0x03) == 0)         /* neither strap bit */
        return;

    REG8(0xFFFDB5UL) = 0x01;
    if ((REG8(0xFFFEDBUL) & 0x04) == 0) {       /* H'210054 */
        refuse();
        return;
    }

    if (REG8(KIND) == 0x01 && (REG8(0xFFFEDBUL) & 0x04) != 0) {
        (void)colour_block_select(REG8(0x000282B0UL));
        REG8(0xFFFEDEUL) = (u8)design_fill_percent();
        REG8(0xFFFED9UL) |= 0x20;
        tick_gate();
        return;
    }

    if ((REG8(0x000206A7UL) & 0x01) != 0)       /* H'20FFDA */
        card_slot_erase(REG8(0x000206CFUL + REG8(0x000282B0UL)));
    else
        card_slot_erase(REG8(0x000206B7UL + REG8(0x000282B0UL)));

    REG8(0xFFFEDEUL) = card_used_percent();
    REG8(0xFFFED9UL) |= 0x20;

    if (REG8(0x000206A1UL) > REG8(0x000206ABUL) /* H'210022, BLS skips */
        && REG8(0x000206A3UL) < 0x0F)
        REG8(0xFFFEDBUL) |= 0x08;
    else
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
}

/* ---- H'21006C: the two progress bytes --------------------------------- */
void panel_progress(void)
{
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {       /* H'21007C */
        if ((REG8(0xFFFED9UL) & 0x01) != 0) {
            if ((REG8(0xFFFEDBUL) & 0x02) != 0) {
                REG8(0x000282AEUL) = tick_counter_get();
                REG8(0x000282AFUL) = 0xFF;
            } else {
                REG8(0x000282AEUL) = 0x1C;
                REG8(0x000282AFUL) = 0xFF;
                refuse();
            }
        } else {
            REG8(0x000282AEUL) = 0x00;
            REG8(0x000282AFUL) = 0xFF;
        }
    }

    if ((REG8(0xFFFED9UL) & 0x02) != 0) {
        if ((REG8(0x000206A6UL) & 0x08) != 0) { /* H'2100DA */
            if (REG8(KIND) == 0x01 && (REG8(0xFFFEDBUL) & 0x04) != 0) {
                REG8(0x000282AEUL) = tick_counter_get();
                REG8(0x000282AFUL) = REG8(0x000206A3UL);
            } else {
                REG8(0x000282AEUL) = 0x1C;
                REG8(0x000282AFUL) = REG8(0x000206A3UL);
            }
        }
        if ((REG8(0x000206A6UL) & 0x08) == 0) { /* H'210132 */
            if (REG8(KIND) == 0x01 && (REG8(0xFFFEDBUL) & 0x04) != 0) {
                REG8(0x000282AEUL) = tick_counter_get();
                REG8(0x000282AFUL) = 0xFF;
            } else {
                REG8(0x000282AEUL) = REG8(0x000206A3UL);
                REG8(0x000282AFUL) = 0xFF;
            }
        }
    }

    while (REG8(0x00020886UL) != 0 || REG8(0x0002089EUL) != 0)
        nat0(0x20022AUL);                       /* H'210186 */

    REG8(0x00020889UL) = 0x05;
    REG8(0x0002088AUL) = 0x0C;
    link_session_reset();
}

/* The tail four of these share: read the sew-ready answer, or stand in H'64
 * for it, and clear the refusal either way. */
static void ready_answer(void)
{
    if (design_fits() == 0x0001)
        REG8(0xFFFEDEUL) = (u8)design_fill_percent();
    else
        REG8(0xFFFEDEUL) = 0x64;
    REG8(0xFFFED9UL) |= 0x20;
    allow();
}

/* ---- H'20FD70: is the machine ready to sew? --------------------------- */
void panel_ready_status(void)
{
    (void)session_flags_set();

    if ((REG8(0xFFFED9UL) & 0x02) == 0) {       /* H'20FD7C */
        if ((REG8(0xFFFEDBUL) & 0x04) != 0)
            ready_answer();
        else
            refuse();
    }

    if ((REG8(0xFFFED9UL) & 0x02) != 0) {
        if ((REG8(0x000206A6UL) & 0x08) != 0) { /* H'20FDFA */
            if ((REG8(0xFFFEDBUL) & 0x04) != 0 && REG8(KIND) == 0x01) {
                ready_answer();
            } else {                            /* H'20FE78 */
                REG8(0xFFFEDEUL) = card_used_percent();
                REG8(0xFFFED9UL) |= 0x20;
                allow();
            }
        } else {                                /* H'20FEA6 */
            if ((REG8(0xFFFEDBUL) & 0x04) != 0 && REG8(KIND) == 0x01) {
                ready_answer();
            } else {
                REG8(0xFFFEDEUL) = card_used_percent();
                REG8(0xFFFED9UL) |= 0x20;
                allow();
            }
        }
    }
    work_block_restore();
}

/* ---- H'20FA4C: start editing ------------------------------------------ */
void panel_enter_edit(void)
{
    REG8(0x000206A6UL) |= 0x10;
    REG8(0x000206A6UL) = (u8)(REG8(0x000206A6UL) & (u8)~0x40);
    REG8(0x000206AAUL) = 0x00;
    work_block_save();
    REG8(0xFFFDB5UL) = 0x01;
    REG8(0xFFFDBCUL) = REG8(KIND);

    if ((REG8(0xFFFED9UL) & 0x02) == 0) {       /* H'20FA9A */
        if (REG8(KIND) == 0x01) {
            if ((REG8(0xFFFEDBUL) & 0x04) != 0) allow(); else refuse();
        } else {
            REG8(KIND) = 0x01;
            panel_state_update();               /* H'21042C */
            if ((REG8(0xFFFEDBUL) & 0x04) != 0) allow(); else refuse();
        }
        if ((REG8(0xFFFEDBUL) & 0x04) != 0)     /* H'20FB1E */
            tick_gate();
    }

    if ((REG8(0xFFFED9UL) & 0x02) != 0) {
        if ((REG8(0x000206A6UL) & 0x08) != 0) { /* H'20FB60 */
            if (REG8(KIND) == 0x01 && (REG8(0xFFFEDBUL) & 0x04) != 0) {
                allow();
                tick_gate();
            } else {                            /* H'20FBB2 */
                REG8(KIND) = 0x04;
                panel_state_update();
                if (REG8(0x000206A3UL) < 0x0F)
                    REG8(0xFFFEDBUL) |= 0x08;
                else
                    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
            }
        } else {                                /* H'20FBF8 */
            REG8(KIND) = 0x01;
            panel_state_update();
            if ((REG8(0xFFFEDBUL) & 0xE0) == 0x40
                && (REG8(0xFFFEDBUL) & 0x04) != 0) {
                tick_gate();
            } else {                            /* H'20FC4A */
                REG8(KIND) = 0x04;
                panel_state_update();
                REG8(0xFFFED9UL) |= 0x01;
                session_reopen();
                (void)store_word_21CC0(0x0000);
                card_thumbnails();              /* H'20CD84 */
                if (REG8(0x000206A3UL) < 0x0F)
                    REG8(0xFFFEDBUL) |= 0x08;
                else
                    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
            }
        }
    }
    work_block_restore();
}

/* ---- H'20FCAA: put a saved kind back ---------------------------------- */
void panel_restore_kind(void)
{
    REG8(0x000206A6UL) = (u8)(REG8(0x000206A6UL) & (u8)~0x10);
    REG8(KIND) = REG8(0xFFFDBCUL);
    panel_state_update();                       /* H'21042C */
    work_block_restore();

    if (REG8(0xFFFDBCUL) == 0x00) {             /* H'20FCDE */
        (void)card_region_open();
        (void)session_flags_set();
        if ((REG8(0xFFFEDBUL) & 0x02) != 0)
            fetch_store_send(0x0000, 0x0000);
        else
            refuse();
    }
    if (REG8(0xFFFDBCUL) == 0x01                /* H'20FD18 */
        && (REG8(0xFFFED9UL) & 0x02) != 0) {
        region_bounds_init();
        (void)session_flags_set();
        if ((REG8(0xFFFEDBUL) & 0x02) != 0)
            fetch_store_send(0x0000, 0x0000);
        else
            refuse();
    }
    REG8(0xFFFDB5UL) = 0x01;
}

/* ---- H'2101B8: redraw the item, keeping a rollback copy ----------------
 *
 * Six values are read into registers first and written back verbatim at the
 * end, so the redraw is undone whatever it did: the three size words at
 * H'028ED0, H'028F08 and H'028E98 and the three status bytes at H'024486,
 * H'02409D and H'0240B9. Only H'FFFEDE, H'FFFEDB and the two H'FFFED9 bits
 * survive the call.
 */
void panel_refresh(void)
{
    u16 s0, s1, s2;
    u8  b0, b1, b2;

    if ((REG8(0xFFFED9UL) & 0x03) == 0)
        return;
    REG8(0xFFFDB5UL) = 0x01;
    REG32(0x00028F44UL) = 0;

    s0 = REG16(0x00028ED0UL);                   /* the rollback copy */
    s1 = REG16(0x00028F08UL);
    s2 = REG16(0x00028E98UL);
    b0 = REG8(0x00024486UL);
    b1 = REG8(0x0002409DUL);
    b2 = REG8(0x000240B9UL);

    REG16(0x00028E98UL) =
        REG16(0x00028E96UL
              + (u32)(u16)((u16)REG8(0x000201DCUL + item_base()) << 1));
    REG16(0x00028ED0UL) = REG16(0x00020582UL);
    REG16(0x00028F08UL) = REG16(0x00020584UL);
    REG8(0x00024481UL) = 0x00;
    REG8(0x00024482UL) = 0x09;
    REG8(0x00024483UL) = 0x3E;
    REG8(0x00024486UL) = 0x00;
    REG8(0x00024081UL) = 0x00;

    if (item_attr3_query() != 0)                /* H'210278 */
        REG8(0x0002409DUL) = REG8(0x00028245UL);
    else
        REG8(0x0002409DUL) =
            REG8(0x0002409CUL + REG8(0x000201DCUL + item_base()));

    REG8(0x000240B9UL) = 0x00;
    REG8(0x000240B9UL) |= 0x02;
    REG8(0x000240B9UL) |= 0x04;
    REG8(0x000240B9UL) |= 0x80;

    if ((REG8(0xFFFEDBUL) & 0x08) != 0) {       /* H'2102CE */
        design_tail_shift(0x02);
        if ((REG8(0xFFFED9UL) & 0x02) != 0) {
            if (REG8(KIND) == 0x01 && (REG8(0xFFFEDBUL) & 0x04) != 0) {
                (void)design_prepare_sew();
                REG8(0xFFFEDEUL) = (u8)design_fill_percent();
                tick_gate();
            } else {                            /* H'21033E */
                (void)card_design_store();
                REG8(0x000206A6UL) |= 0x40;
                REG8(0xFFFEDEUL) = card_used_percent();
                REG8(0xFFFEDBUL) |= 0x08;
                if (REG8(0x000206A3UL) >= 0x0F)
                    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
                if (REG8(0x000206ABUL) >= REG8(0x000206A1UL))
                    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
            }
        } else {                                /* H'210390 */
            (void)design_prepare_sew();
            REG8(0xFFFEDEUL) = (u8)design_fill_percent();
            tick_gate();
        }
        REG8(0xFFFED9UL) |= 0x20;
    } else {
        refuse();
    }

    if ((REG8(0xFFFED9UL) & 0x40) != 0)         /* H'2103D8 */
        REG8(0xFFFDB5UL) = 0x01;
    REG8(0xFFFED9UL) = (u8)(REG8(0xFFFED9UL) & (u8)~0x40);

    REG16(0x00028ED0UL) = s0;                   /* and put it all back */
    REG16(0x00028F08UL) = s1;
    REG16(0x00028E98UL) = s2;
    REG8(0x0002409DUL)  = b1;
    REG8(0x000240B9UL)  = b2;
    REG8(0x00024486UL)  = b0;
}

/* ---- H'20CD84: read up to fifteen slot thumbnails ---------------------
 *
 * Each occupied slot's thumbnail is H'22E bytes -- the same 558 the screen
 * reducer produces -- and they are read one after another into H'02452E.
 * Fifteen is the cap and twenty-seven the refusal: a card with that many
 * designs is passed over entirely.
 *
 * A slot is found by walking its 64K page for the H'80 H'81 terminator, and
 * a page without one inside H'20000 bytes raises H'0206A4 bit 0 and stops.
 */
u8 card_thumbnails(void)
{
    u32 dst, dst_end;
    u16 want, i;

    card_pass_gate(0x05);                       /* H'20B56C */

    if ((REG8(0xFFFED9UL) & 0x02) == 0) {       /* H'20CDAA */
        REG8(0x000206A4UL) |= 0x10;
        return 0;
    }
    REG8(0x000206A4UL) |= 0x80;
    if (REG8(KIND) != 0x04)
        return 0;

    if (REG8(0x000206A3UL) == 0) {              /* H'20CDEC */
        if ((REG8(0x000206A6UL) & 0x08) == 0
            && (REG8(0x000206A6UL) & 0x10) != 0) {
            REG8(0x00024080UL) = REG8(0x000206A3UL);
            REG8(0x00024486UL) = 0x00;
            REG8(0x00024482UL) = 0x09;
            REG8(0x00024483UL) = 0x3E;
            REG8(0x00024481UL) = 0x00;
            delay_service(0x01F4);
        }
        return 0;
    }

    if ((s16)(u16)REG8(0x000206A3UL) >= 0x001B) /* H'20CE48 */
        goto done;

    want = (u16)REG8(0x000206A3UL);
    if (want > 0x000F)
        want = 0x000F;
    dst     = 0x0002452EUL;
    dst_end = 0x0002452EUL + (u32)(u16)(0x022E * want);

    for (i = 0; i < want; i++) {                /* H'20CE94 */
        const u8 bank = ((REG8(0x000206A7UL) & 0x01) != 0)
                      ? REG8(0x000206D0UL + i)
                      : REG8(0x000206B8UL + i);
        u32 scan = (((REG8(0x000206A7UL) & 0x01) != 0)
                    ? 0x00C00000UL : 0x00280000UL) + ((u32)bank << 16);
        u32 n = 0;

        while (n < 0x00020000UL) {              /* H'20CEF0 */
            if (REG8(scan) == 0x80) {
                n++; scan++;
                if (REG8(scan) == 0x81) { n++; scan++; break; }
            }
            scan++; n++;
        }
        if (n >= 0x00020000UL) {                /* H'20CF10 */
            REG8(0x000206A4UL) |= 0x01;
            return 0;
        }

        REG8(0x00024486UL + i) = 0x00;          /* H'20CF24 */
        REG8(0x00024482UL) = 0x09;
        REG8(0x00024483UL) = 0x3E;
        REG8(0x00024481UL) = 0x00;
        REG8(0x000240B9UL + i) = 0x00;
        REG8(0x000240B9UL + i) |= 0x02;
        REG8(0x000240B9UL + i) |= 0x04;
        REG8(0x000240B9UL + i) |= 0x80;

        for (n = 0; n < 0x0000022EUL; n++)      /* H'20CFAA */
            REG8(dst++) = REG8(scan++);
        if (dst > dst_end)                      /* H'20CFBA, BLS continues */
            break;
    }

done:
    REG8(0x00024080UL) = REG8(0x000206A3UL);
    REG8(0x000206A4UL) = (u8)(REG8(0x000206A4UL) & (u8)~0x80);
    return 1;
}

/* ---- H'21042C: the panel switch, and what changed ---------------------
 *
 * IT ANSWERS 1 WHEN THE SWITCH MOVED and 0 otherwise, and main_dispatch
 * uses that to raise H'FFFDB3. This was written as `void` while its only
 * caller was still original, and nothing checked it: the comparison sees
 * the bytes a routine changed, and a spec that names no result register
 * never looks at one.
 *
 * The one arm the others call: it reads the panel switch off P7DR's top two
 * bits, works out whether the switch or the item's kind has moved since last
 * time, and acts only on a change. H'020878 remembers the switch and
 * H'020879 the kind.
 *
 * H'FFFDB2 is the switch as a flag: both bits high is "no panel" and clears
 * it, both low is "panel present" and sets it, and in between it is left
 * alone.
 */
u8 panel_state_update(void)
{
    u8 sw;

    REG8(0xFFFDB8UL) = REG8(KIND);
    sw = (u8)(REG8(0xFFFFD7UL) & 0xC0);

    if (sw == 0xC0) {                           /* H'210458 */
        if ((REG8(0xFFFED9UL) & 0x02) != 0) {
            if ((REG8(0x000206A6UL) & 0x08) != 0) {
                REG8(0xFFFED9UL) = (u8)(REG8(0xFFFED9UL) & (u8)~0x01);
                REG8(0x000206A6UL) = (u8)(REG8(0x000206A6UL) & (u8)~0x20);
                REG8(0xFFFDB2UL) = 0x00;
            }
            if ((REG8(0x000206A6UL) & 0x08) == 0) {
                if ((REG8(0x000206A6UL) & 0x10) != 0) {
                    REG8(0x000206A6UL) =
                        (u8)(REG8(0x000206A6UL) & (u8)~0x20);
                } else {
                    REG8(0xFFFED9UL) = (u8)(REG8(0xFFFED9UL) & (u8)~0x01);
                    REG8(0x000206A6UL) =
                        (u8)(REG8(0x000206A6UL) & (u8)~0x20);
                    REG8(0xFFFDB2UL) = 0x00;
                }
            }
        }
        if ((REG8(0xFFFED9UL) & 0x02) == 0) {   /* H'2104BE */
            REG8(0xFFFED9UL) = (u8)(REG8(0xFFFED9UL) & (u8)~0x01);
            REG8(0x000206A6UL) = (u8)(REG8(0x000206A6UL) & (u8)~0x20);
            REG8(0xFFFDB2UL) = 0x00;
        }
    }
    if (sw == 0x00) {                           /* H'2104E4 */
        REG8(0xFFFED9UL) |= 0x01;
        REG8(0x000206A6UL) |= 0x20;
        REG8(0xFFFDB2UL) = 0x01;
    }

    if (REG8(0x00020878UL) != REG8(0xFFFDB2UL)) {   /* the switch moved */
        if (REG8(KIND) == 0x01) {               /* H'210516 */
            work_block_save();
            session_reopen();
            (void)store_word_21CC0(0x0000);
            (void)session_flags_set();
            if ((REG8(0xFFFEDBUL) & 0x04) != 0
                && (REG8(0xFFFED9UL) & 0x01) != 0) {
                REG8(0xFFFEDEUL) = (u8)design_fill_percent();
                REG8(0xFFFED9UL) |= 0x20;
            }
            work_block_restore();
            REG8(0xFFFDB5UL) = 0x01;
        }
        allow();                                /* H'210574 */
        REG8(0x00020878UL) = REG8(0xFFFDB2UL);

        if (((REG8(0xFFFED8UL) & 0x21) != 0     /* H'21058E */
             || REG8(0x00020886UL) != 0 || REG8(0x0002089EUL) != 0)
            && REG8(0x0002087AUL) != 0)
            REG8(0x000205A7UL) = 0x01;
        if (((REG8(0xFFFED8UL) & 0x22) != 0
             || REG8(0x00020886UL) != 0 || REG8(0x0002089EUL) != 0)
            && REG8(0x0002087AUL) != 0)
            REG8(0x000205A7UL) = 0x01;
        if ((REG8(0xFFFED2UL) > 0x01 || REG8(0xFFFED3UL) > 0x01)
            && REG8(0x0002087AUL) != 0)
            REG8(0x000205A7UL) = 0x01;
        if (REG8(0x000205A8UL) != 0 && REG8(0x0002087AUL) != 0)
            REG8(0x000205A7UL) = 0x01;
        REG8(0x0002087AUL) = 0x01;
        return 1;                               /* H'210626, the only 1 */
    }

    if (REG8(0xFFFDB8UL) == REG8(0x00020879UL)) /* nothing moved at all */
        return 0;

    if (REG8(0xFFFDB8UL) == 0x01) {             /* H'21063C */
        int settled = 1;

        if ((REG8(0xFFFED9UL) & 0x02) != 0
            && (REG8(0x000206A6UL) & 0x08) == 0
            && (REG8(0x000206A6UL) & 0x40) != 0) {
            if (REG8(0x000206AAUL) >= 0x02
                || (REG8(0x000206A6UL) & 0x10) != 0) {
                REG8(0x000206A6UL) =
                    (u8)(REG8(0x000206A6UL) & (u8)~0x40);
                REG8(0x000206A6UL) =
                    (u8)(REG8(0x000206A6UL) & (u8)~0x10);
                REG8(0x000206AAUL) = 0x00;
            } else {                            /* H'210684 */
                REG8(KIND) = 0x00;
                settled = 0;
            }
        }
        if (settled) {                          /* H'21069C */
            region_bounds_init();
            session_reopen();
            (void)store_word_21CC0(0x0000);
            (void)session_flags_set();
        }
    } else if (REG8(0xFFFDB8UL) == 0x00) {      /* H'2106B0 */
        (void)card_region_open();
        session_reopen();
        (void)store_word_21CC0(0x0000);
        (void)session_flags_set();
    } else {                                    /* H'2106C8 */
        (void)session_flags_set();
    }

    REG8(0xFFFDB5UL) = 0x01;                    /* H'2106D6 */
    REG8(0x00020439UL) = 0xFF;
    REG8(0x00020879UL) = REG8(0xFFFDB8UL);
    if (REG8(0x0002087AUL) == 0)
        REG8(0xFFFDB3UL) = 0x01;
    REG8(0x0002087AUL) = 0x01;
    return 0;
}

/* ---- H'20809C: walk the design and summarise it ----------------------
 *
 * Sets bits of H'FFFEDC for what the design contains: bit 0 for a proper
 * end, bit 1 for a colour change, bit 2 for a jump, bit 3 for an H'80
 * escape, bit 4 for a command it does not recognise, bit 5 for an H'80 whose
 * second byte is not H'07, and bit 6 for running past the length limit.
 *
 * BIT 7 IS "THERE WAS A SHORT RUN": it goes up whenever ten or fewer
 * ordinary stitches passed since the last command. The counter is reset by
 * some arms of the escape table and not by others, which is the only
 * difference between the H'01 and H'04 arms and between H'02 and H'03.
 */
u8 design_scan_flags(void)
{
    u32 at  = 0x00028F48UL;
    u32 end = REG32(0x0002076CUL) + 0x00028F48UL;
    u32 run = 0;

    REG8(0xFFFEDCUL) = 0x00;
    REG8(0xFFFED9UL) |= 0x20;

    for (;;) {
        if (at > end) {                         /* H'2080DA, BLS continues */
            REG16(0xFFFED4UL) |= 0x0020;
            REG8(0xFFFEDCUL) |= 0x40;
            return 0;
        }
        if (REG8(at) != 0x80) {                 /* H'2080FC */
            at += 2;
            run++;
            continue;
        }
        at++;
        switch (REG8(at)) {
        case 0x81:                              /* H'208184 */
            if (run <= 0x0A)
                REG8(0xFFFEDCUL) |= 0x80;
            REG8(0xFFFEDCUL) |= 0x01;
            return 1;

        case 0x01:                              /* H'2081A4 */
            if (run <= 0x0A)
                REG8(0xFFFEDCUL) |= 0x80;
            run = 0;
            at += 3;
            REG8(0xFFFEDCUL) |= 0x02;
            break;

        case 0x04:                              /* H'2081B8, no run reset */
            at += 3;
            REG8(0xFFFEDCUL) |= 0x02;
            break;

        case 0x03: case 0x05: case 0x07: case 0x09:
        case 0x0B: case 0x0D: case 0x0F:        /* H'2081C8 */
            if (run <= 0x0A)
                REG8(0xFFFEDCUL) |= 0x80;
            run = 0;
            at += 3;
            REG8(0xFFFEDCUL) |= 0x04;
            break;

        case 0x02: case 0x06: case 0x0A:
        case 0x0C: case 0x0E:                   /* H'2081DC, no run reset */
            at += 3;
            REG8(0xFFFEDCUL) |= 0x04;
            break;

        case 0x80:                              /* H'2081EC */
            at++;
            if (REG8(at) == 0x07) {
                at += 2;
            } else {
                at += 2;
                REG8(0xFFFEDCUL) |= 0x20;
            }
            REG8(0xFFFEDCUL) |= 0x08;
            break;

        default:                                /* H'208212 */
            REG8(0xFFFEDCUL) |= 0x10;
            return 0;
        }
    }
}
