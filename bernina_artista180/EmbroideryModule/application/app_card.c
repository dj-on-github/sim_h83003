/* The eight handlers H'20DBBA dispatches to, rebuilt in C.
 *
 * request_de_dispatch (app_session.c) is a jump table on H'0203DE with ten
 * arms, and eight of them are a single call to one of these. They are the
 * card's read and write sequencers: between them they copy design blocks
 * between the card image at H'250000 and the working buffer at H'028F48,
 * and format a fresh card.
 *
 *   H'20DC74  card_store_step     write a design back, H'0203FF stepped
 *   H'20DDF4  card_load_one       read one block into the buffer
 *   H'20DF10  card_load_range     read a range of blocks, five steps
 *   H'20E122  card_load_capped    read up to a cap, then cap the buffer
 *   H'20E30E  card_measure        find the design's end and check it fits
 *   H'20E87C  card_format         blank two 64K pages and write them out
 *   H'20EDC2  card_finish         mark the slot done and end the session
 *
 * THEY ALL STEP THE SAME SUB-STATE. H'0203FF counts the step within a
 * request and H'0203DE holds the request; a handler either advances
 * H'0203FF and returns, so the main loop comes back to it next pass, or
 * clears both and is finished. Nothing here loops waiting -- the waiting is
 * the main loop's, one step per turn.
 *
 * THE BLOCK TABLE. Four of them start by asking H'20E4BA to fill a table of
 * up to 28 longword pointers with a count byte just above it, describing
 * where each block of the card image begins. Block k then runs from
 * `table[k - 1]` to `table[k]`, so the table is one-based and entry zero is
 * the start of the whole area. That indexing is the easiest thing here to
 * get wrong and it is what the load cases check.
 *
 * H'20E97E, the eighth arm, is NOT here: it is 315 instructions of
 * multi-item merge that walks H'020422 as a loop variable and rewrites the
 * buffer in place as it goes, and it wants a session of its own.
 */

#include "app_native.h"

#define REQUEST     0x000203DEUL   /* which handler the main loop chose */
#define STEP        0x000203FFUL   /* how far into it we are */
#define BUFFER      0x00028F48UL
#define CARD        0x00250000UL
#define LIMIT_A     0x00020764UL
#define BLOCK_N     0x00020402UL   /* how many blocks the buffer holds */
#define BLOCK_SEL   0x00020404UL   /* which one is wanted */

/* H'20E4BA's output: 28 longwords and a count byte right above them. */
struct block_table {
    u32 at[28];
    u8  count;
    u8  pad;
};

/* Clear both status words and give up on the request. */
static void give_up(void)
{
    REG8(STEP)    = 0x00;
    REG8(REQUEST) = 0x00;
}

/* ---- H'20E87C: blank the card image and write it out -------------------
 *
 * Clears a whole 64K page at H'04D2D0, tags its first and last bytes, and
 * writes it to the card twice -- at H'250000 with the tags H'01/H'02 and at
 * H'260000 with H'11/H'12. Which of the two writers does it is the board
 * strap again: H'21CC1C when H'FFFED9 bit 1 is set, H'21CBD8 when it is not.
 */
void card_format(void)
{
    u32 i;

    for (i = 0; i < 0x00010000UL; i++)
        REG8(0x0004D2D0UL + i) = 0x00;

    REG8(0x0004D2D0UL) = 0x01;
    REG8(0x0005D2CFUL) = 0x02;
    if ((REG8(0xFFFED9UL) & 0x02) != 0)
        flash_load_and_run(0x00250000UL, 0x0004D2D0UL);
    else
        flash_load_alt(0x00250000UL, 0x0004D2D0UL);

    REG8(0x0004D2D0UL) = 0x11;
    REG8(0x0005D2CFUL) = 0x12;
    if ((REG8(0xFFFED9UL) & 0x02) != 0)
        flash_load_and_run(0x00260000UL, 0x0004D2D0UL);
    else
        flash_load_alt(0x00260000UL, 0x0004D2D0UL);

    give_up();
}

/* ---- H'20EDC2: the slot is finished ------------------------------------
 *
 * Re-measures the design, stamps the slot's attribute byte the same four
 * times design_load does -- H'00, then bits 1, 2 and 7 one at a time -- and
 * then either takes a fresh third size word from H'212F68 or puts the one at
 * H'0205A4 back, depending on whether the screen needs redrawing and on
 * H'028E8E bit 2. It ends by waiting for the machine to go quiet and asking
 * for phase H'0F.
 */
void card_finish(void)
{
    const u32 rec = 0x000201DCUL + item_base();
    u32 attr;

    design_prepare(0x00, PREPARE_END_MAIN);                       /* H'209EEE with R6L = 0 */

    attr = 0x000240B8UL + REG8(rec);
    REG8(attr) = 0x00;
    REG8(0x000240B8UL + REG8(rec)) =
        (u8)(REG8(0x000240B8UL + REG8(rec)) | 0x02);
    REG8(0x000240B8UL + REG8(rec)) =
        (u8)(REG8(0x000240B8UL + REG8(rec)) | 0x04);
    REG8(0x000240B8UL + REG8(rec)) =
        (u8)(REG8(0x000240B8UL + REG8(rec)) | 0x80);

    if (screen_needs_redraw() != 0) {           /* H'209C02 */
        if ((REG8(0x00028E8EUL) & 0x04) == 0) {
            const u16 v = sew_time_estimate(0);   /* H'212F68 */

            REG16(0x00028E96UL + (u32)(u16)((u16)REG8(rec) << 1)) = v;
            REG16(0x000205A4UL) = v;
        }
    } else {
        REG16(0x00028E96UL + (u32)(u16)((u16)REG8(rec) << 1)) =
            REG16(0x000205A4UL);
    }

    while (REG8(0x00020886UL) != 0 || REG8(0x0002089EUL) != 0)
        nat0(0x20022AUL);                       /* H'20EEDA */

    REG8(0x00020889UL) = 0x0F;
    REG8(0x0002088AUL) = 0x01;
    link_session_reset();                       /* H'2167F2 */
    REG8(REQUEST) = 0x00;
}

/* ---- H'20DC74: write a design back to the card -------------------------
 *
 * Two sequences in one, picked by H'020402: a single-block design takes
 * three steps and a multi-block one takes five. A pending reload
 * (H'FFFDB7) refuses the whole thing and raises H'FFFED4 bit 1.
 */
void card_store_step(void)
{
    if (REG8(0xFFFDB7UL) != 0) {                /* H'20DC7C */
        REG16(0xFFFED4UL) |= 0x0002;
        REG8(REQUEST) = 0x00;
        return;
    }
    if (REG8(BLOCK_N) == 0x00) {
        REG8(REQUEST) = 0x00;
        return;
    }

    if (REG8(BLOCK_N) == 0x01) {                /* H'20DCB4, the short one */
        switch (REG8(STEP)) {
        case 0x00:
            (void)design_mark_end(BUFFER, 0x88);
            REG8(STEP)++;
            break;
        case 0x01:
            (void)card_write_design();
            REG8(STEP)++;
            break;
        case 0x02:
            (void)design_mark_end(BUFFER, 0x81);
            REG8(STEP)++;
            break;
        default:
            give_up();
            break;
        }
        return;
    }

    switch (REG8(STEP)) {                       /* H'20DD36, the long one */
    case 0x00:
        (void)design_save_copy();
        REG8(STEP)++;
        break;
    case 0x01:
        (void)card_page_load();
        REG8(STEP)++;
        break;
    case 0x02:
        if (design_append_saved() == 0) {           /* H'20DD72 */
            if ((REG16(0xFFFED4UL) & 0x0002) != 0)
                (void)design_restore_copy();
            give_up();
        } else {
            REG8(STEP)++;
        }
        break;
    case 0x03:
        (void)card_write_design();
        REG8(STEP)++;
        break;
    case 0x04:
        (void)design_restore_copy();
        REG8(STEP)++;
        break;
    default:
        give_up();
        break;
    }
}

/* ---- H'20DDF4: read one block ------------------------------------------
 *
 * Step 0 reads the block table, checks the wanted block is within the count,
 * and copies block H'020404 into the buffer; step 1 caps the buffer with the
 * terminator. A block number past the count refuses with H'FFFED4 bit 1.
 */
void card_load_one(void)
{
    struct block_table t;

    if (REG8(STEP) == 0x00) {
        u32 from, to;

        if (REG8(BLOCK_N) == 0x00) {
            REG8(REQUEST) = 0x00;
            return;
        }
        if (card_block_scan((u32)&t, CARD) == 0) {
            REG8(REQUEST) = 0x00;
            return;
        }
        if (t.count < REG8(BLOCK_SEL)) {        /* H'20DE58, BCC continues */
            REG8(REQUEST) = 0x00;
            REG16(0xFFFED4UL) |= 0x0002;
            return;
        }
        from = t.at[REG8(BLOCK_SEL) - 1];
        to   = t.at[REG8(BLOCK_SEL)];
        {
            u32 d = BUFFER;

            while (to > from)                   /* H'20DE90, re-read each turn */
                REG8(d++) = REG8(from++);
        }
        REG8(STEP)++;
        return;
    }
    if (REG8(STEP) == 0x01) {
        (void)design_mark_end(BUFFER, 0x81);
        REG8(STEP)++;
        return;
    }
    give_up();
}

/* ---- H'20DF10: read a range of blocks ----------------------------------
 *
 * Five steps. The interesting one is step 1: it reads the table, refuses a
 * selection past the count, and then either marks the block before the
 * selection with H'88 (when the selection IS the count and is above one) or
 * copies everything from block H'020404 to the end of the table into the
 * buffer. H'020402 comes out as the count less one.
 */
void card_load_range(void)
{
    struct block_table t;

    if (REG8(BLOCK_SEL) == 0x00) {
        REG8(REQUEST) = 0x00;
        return;
    }

    switch (REG8(STEP)) {
    case 0x00:
        (void)card_page_load();
        REG8(STEP)++;
        break;

    case 0x01:
        (void)card_block_scan((u32)&t, BUFFER);
        if (REG8(BLOCK_SEL) > t.count) {        /* H'20DF84, BLS continues */
            REG8(REQUEST) = 0x00;
            REG16(0xFFFED4UL) |= 0x0002;
            break;
        }
        if (REG8(BLOCK_SEL) == t.count) {       /* H'20DFA4 */
            if (t.count > 0x01)
                REG8(t.at[REG8(BLOCK_SEL) - 1] - 1) = 0x88;
        } else {
            u32 d = t.at[REG8(BLOCK_SEL) - 1];
            u32 s = t.at[REG8(BLOCK_SEL)];

            while (t.at[t.count] > s)           /* H'20DFE8 */
                REG8(d++) = REG8(s++);
        }
        REG8(BLOCK_N) = (u8)(t.count - 1);      /* H'20E008 */
        REG8(STEP)++;
        break;

    case 0x02:
        (void)card_write_design();
        REG8(STEP)++;
        break;

    case 0x03: {
        u32 s, d = BUFFER;

        if (REG8(BLOCK_SEL) > REG8(BLOCK_N)) {  /* H'20E052 */
            REG8(BLOCK_SEL) = REG8(BLOCK_N);
            if (REG8(BLOCK_SEL) == 0x00)
                REG8(BLOCK_SEL) = 0x01;
        }
        (void)card_block_scan((u32)&t, CARD);
        s = t.at[REG8(BLOCK_SEL) - 1];
        while (t.at[REG8(BLOCK_SEL)] > s)       /* H'20E09C */
            REG8(d++) = REG8(s++);
        REG8(STEP)++;
        break;
    }

    case 0x04:
        (void)design_mark_end(BUFFER, 0x81);
        REG8(STEP)++;
        break;

    default:
        give_up();
        break;
    }
}

/* ---- H'20E122: read up to a cap ----------------------------------------
 *
 * Two steps. The second copies blocks 1 to H'020404 out of the buffer's own
 * table into the buffer's start, overwrites the last byte with H'88, runs
 * H'20E6A2 and then puts H'81 there instead -- so the H'88 is only ever seen
 * by whatever H'20E6A2 does with it.
 */
void card_load_capped(void)
{
    struct block_table t;

    if (REG8(BLOCK_SEL) == 0x00) {
        REG8(REQUEST) = 0x00;
        return;
    }

    if (REG8(STEP) == 0x00) {
        (void)card_page_load();
        REG8(STEP)++;
        return;
    }
    if (REG8(STEP) == 0x01) {
        u32 d = BUFFER, s;

        (void)card_block_scan((u32)&t, BUFFER);
        if (REG8(BLOCK_SEL) > t.count) {        /* H'20E192, BLS continues */
            REG8(REQUEST) = 0x00;
            REG16(0xFFFED4UL) |= 0x0002;
            return;
        }
        s = t.at[REG8(BLOCK_SEL) - 1];
        while (t.at[REG8(BLOCK_SEL)] > s)       /* H'20E1C0 */
            REG8(d++) = REG8(s++);
        d--;
        REG8(d) = 0x88;
        (void)card_write_design();
        REG8(d) = 0x81;
        REG8(STEP)++;
        return;
    }
    give_up();
}

/* ---- H'20E30E: find the design's end and check it fits -----------------
 *
 * One pass, no steps. It first does what design_transform's reopen path
 * does -- reload the design if H'FFFDB7 asks -- and then walks the buffer
 * for the first H'80 followed by H'88 or H'81, which is where the design
 * stops. Running past H'020764 bytes without finding one raises H'FFFED4
 * bit 5 and gives up.
 *
 * With the end found it works out what the design would occupy on the card
 * and compares that against the same limit, raising bit 1 if it would not
 * fit. Either way the request is cleared: this handler never asks for
 * another pass.
 */
void card_measure(void)
{
    struct block_table t;
    u32 at, end, used;

    if (REG8(0xFFFDB7UL) != 0) {                /* H'20E334 */
        if (item_attr3_query() != 0) {
            colour_sequence_apply();            /* H'21BE3A */
        } else {
            const u32 ib = item_base();
            const u8  v  = design_load(REG8(0x000201DCUL + ib));

            REG8(0x00020776UL) = v;
            if (v == 0)
                (void)slot_cmd_open(REG8(0x000201DCUL + ib),
                                    (u16)REG8(0x000201DDUL + ib));
            item_defaults_reset();              /* H'2023D2 */
            design_prepare(0x01, PREPARE_END_MAIN);               /* H'209EEE with R6L = 1 */
        }
        REG8(0xFFFDB7UL) = 0x00;
    }

    if (REG8(BLOCK_N) == 0x00) {                /* H'20E3AA */
        t.count = 0x00;
        REG8(REQUEST) = 0x00;
        return;
    }
    if (card_block_scan((u32)&t, CARD) == 0) {
        REG8(REQUEST) = 0x00;
        return;
    }

    at  = BUFFER;                               /* H'20E3EC */
    end = REG32(LIMIT_A) - 0x64 + BUFFER;       /* R2 is H'64 throughout */
    for (;;) {
        if (REG8(at) == 0x80) {
            at++;
            if (REG8(at) == 0x88 || REG8(at) == 0x81)
                break;
            at += 2;
            if (at > end) {                     /* H'20E41E, BLS continues */
                REG16(0xFFFED4UL) |= 0x0020;
                REG8(REQUEST) = 0x00;
                return;
            }
        } else {
            at++;
        }
    }

    used = (at - BUFFER)                        /* H'20E43E */
         + (t.at[t.count] - t.at[0]);
    if (used >= REG32(LIMIT_A))                 /* H'20E47C, BLT skips */
        REG16(0xFFFED4UL) |= 0x0002;
    REG8(REQUEST) = 0x00;
}

/* ---- H'20E97E: merge every item's design into one --------------------
 *
 * The eighth arm, and the largest: it walks H'020422 from zero to the block
 * count as a LOOP VARIABLE -- the same byte the rest of the firmware treats
 * as "which item is selected" -- and for each one either copies that item's
 * block into the growing buffer or hands it to the placement code to be
 * laid out, building a single design out of all of them.
 *
 * THE FRAME IS THE INTERFACE. Three of its callees are given a pointer into
 * it rather than arguments: H'20E4BA fills the block table at +H'16 with the
 * count at +H'86 -- and unlike the four sequencers above, its indexing here
 * is ZERO-based, block k running from `table[k]` to `table[k+1]`, because
 * the loop variable starts at zero rather than one -- and H'20EF18 and H'20F044 are both handed +H'0A, where the
 * two placement offsets sit followed by the two placed coordinates and the
 * write pointer. H'20F044 reads the write pointer out of +H'12 through its
 * own pointer, which is why it is stored there first. The frame is
 * reproduced as a flat H'88-byte buffer with the offsets written out, rather
 * than a struct, because the offsets are what matters and a struct's padding
 * is the compiler's business.
 *
 * ONE ITEM AT A TIME, and each pass polls H'20022A once. An item other than
 * zero gets four scale words out of its H'10-byte settings record, each
 * multiplied by five, and a placement offset pair that either comes from
 * H'02040E/H'020410 -- left there by the previous pass -- or from H'20EF18.
 * The placed position is then `scale - (offset + scale)`, which reads oddly
 * until you notice the two scales are different fields.
 *
 * ITEM RECORD VALID OR NOT is the fork. Valid (H'20935A) means the block is
 * copied verbatim and capped with H'80 H'81, the cap being backed over the
 * last two bytes rather than appended. Invalid means the block's bounds go
 * to H'020406/H'02040A, its length to H'028F40, and H'22D228 does the work;
 * if that raises H'FFFED4 bit 1 the whole merge stops.
 *
 * RUNNING OUT OF BUFFER stops it too: past H'020764 bytes the last two bytes
 * are overwritten with a terminator, H'FFFED4 bit 1 goes up and H'FFFED9 bit
 * 6 with it.
 *
 * BETWEEN ITEMS, when there are more to come and the machine is quiet, it
 * asks for phase 7 and resets the session -- so a long merge is broken into
 * sessions rather than done in one go. H'028E8E bit 2 set at the end of a
 * pass stops the loop early and is the one exit that does NOT raise
 * H'FFFED9 bit 6.
 */
void card_merge(void)
{
    u8  fr[0x88];
    const u32 f = (u32)fr;
    u32 wr, cap;

    if (REG8(BLOCK_N) == 0x00                           /* H'20E9A0 */
        && REG8(0x000201DFUL + item_base()) != 0x03) {
        REG8(REQUEST) = 0x00;
        return;
    }
    if (REG8(BLOCK_N) == 0x00)
        REG8(BLOCK_N) = 0x01;

    wr = BUFFER;
    REG32(f + 0x06) = REG32(LIMIT_A) + BUFFER;
    if (card_block_scan(f + 0x16, CARD) == 0) {
        REG8(REQUEST) = 0x00;
        return;
    }

    REG16(0x0002040EUL) = 0;
    REG16(0x00020410UL) = 0;
    REG8(0x00028E8EUL) = (u8)(REG8(0x00028E8EUL) & (u8)~0x04);
    REG8(0x00020422UL) = 0x00;

    cap = 0;
    for (;;) {                                          /* H'20EA42 */
        const u8 count = REG8(f + 0x86);
        u8 item;

        if (REG8(0x00020422UL) >= count)                /* BCC leaves */
            break;
        nat0(0x20022AUL);
        item = REG8(0x00020422UL);

        if (item != 0) {                                /* H'20EA5E */
            REG16(f + 0x04) = (u16)(REG16(0x00020018UL + ((u32)item << 4)) * 5);
            REG16(f + 0x02) = (u16)(REG16(0x0002001AUL + ((u32)item << 4)) * 5);
        }
        REG16(f + 0x00) = (u16)(REG16(0x00020028UL + ((u32)item << 4)) * 5);
        {
            const u16 e0 = (u16)(REG16(0x0002002AUL + ((u32)item << 4)) * 5);

            if (item != 0) {                            /* H'20EAD2 */
                if (REG16(0x0002040EUL) != 0 || REG16(0x00020410UL) != 0) {
                    REG16(f + 0x0A) = REG16(0x0002040EUL);
                    REG16(f + 0x0C) = REG16(0x00020410UL);
                    REG16(0x0002040EUL) = 0;
                    REG16(0x00020410UL) = 0;
                } else if (block_extent(f + 0x0A, (u8)item) == 0) {
                    REG8(REQUEST) = 0x00;
                    return;
                }
                REG16(f + 0x0E) = (u16)(REG16(f + 0x00)
                                        - (u16)(REG16(f + 0x04) + REG16(f + 0x0A)));
                REG16(f + 0x10) = (u16)(e0
                                        - (u16)(REG16(f + 0x0C) + REG16(f + 0x02)));
            } else {                                    /* H'20EB62 */
                REG16(f + 0x0E) = 0;
                REG16(f + 0x10) = 0;
            }
        }

        REG32(f + 0x12) = wr;                           /* H'20EB6C */
        (void)move_split(f + 0x0A);
        wr = REG32(f + 0x12);

        if (item_record_valid() != 0) {                 /* H'20935A */
            u32 rd = REG32(f + 0x16 + ((u32)item << 2));

            while (REG32(f + 0x1A + ((u32)item << 2)) > rd) {   /* H'20EBA4 */
                if (wr > REG32(f + 0x06)) {             /* H'20EBC4 */
                    REG16(0xFFFED4UL) |= 0x0002;
                    REG8(cap)     = 0x80;
                    REG8(cap + 1) = 0x81;
                    REG8(REQUEST) = 0x00;
                    REG8(0xFFFED9UL) |= 0x40;
                    return;
                }
                REG8(wr++) = REG8(rd++);
            }
            wr--;  REG8(wr) = 0x81;                     /* H'20EC06 */
            wr--;  REG8(wr) = 0x80;
            cap = wr;
            if ((s16)(u16)(count - 1) > (s16)(u16)item
                && REG8(0x00020886UL) == 0 && REG8(0x0002089EUL) == 0) {
                REG8(0xFFFEDAUL)   = 0x04;
                REG8(0x00020889UL) = 0x07;
                link_session_reset();
            }
        } else {                                        /* H'20EC50 */
            REG32(0x00020406UL) = REG32(f + 0x16 + ((u32)item << 2));
            REG32(0x0002040AUL) = wr;
            REG16(0x0002040EUL) = 0;
            REG16(0x00020410UL) = 0;
            REG32(0x00028F40UL) = REG32(f + 0x1A + ((u32)item << 2))
                                - REG32(f + 0x16 + ((u32)item << 2));
            screen_frame_update();
            if ((REG16(0xFFFED4UL) & 0x0002) != 0) {    /* H'20ECC2 */
                REG8(cap)     = 0x80;
                REG8(cap + 1) = 0x81;
                REG8(REQUEST) = 0x00;
                REG8(0xFFFED9UL) |= 0x40;
                return;
            }
            wr  = REG32(0x0002040AUL) - 2;              /* H'20ECEC */
            cap = wr;
            if ((s16)(u16)(count - 1) > (s16)(u16)item
                && REG8(0x00020886UL) == 0 && REG8(0x0002089EUL) == 0) {
                delay_service(0x0064);
                REG8(0xFFFEDAUL)   = 0x04;
                REG8(0x00020889UL) = 0x07;
                link_session_reset();
            }
        }

        if ((REG8(0x00028E8EUL) & 0x04) != 0)           /* H'20ED38 */
            break;
        if (count > 0x01                                /* H'20ED44 */
            && (s16)(u16)(count - 1) > (s16)(u16)REG8(0x00020422UL)) {
            REG8(wr++) = 0x80;
            REG8(wr++) = 0x01;
            REG8(wr++) = 0x00;
            REG8(wr++) = 0x00;
        }
        REG8(0x00020422UL)++;
    }

    if ((REG8(0x00028E8EUL) & 0x04) == 0)               /* H'20ED82 */
        REG8(0xFFFED9UL) |= 0x40;
    REG8(REQUEST) = 0x00;
}
