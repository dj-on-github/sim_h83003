/* The leaves the panel arms call, rebuilt in C.
 *
 * app_panel.c's ten arms reach these fourteen, and between them they are
 * the whole of what a panel request actually does to the card and to the
 * session:
 *
 *   H'20C094  card_design_store   write the working design onto the card
 *   H'20D77C  card_slot_erase     blank one slot and program it
 *   H'20D94A  card_used_percent   how full the card is, or H'64 for "no"
 *   H'20F8A6  design_tail_shift   save the bytes past the end, or put back
 *   H'20F9FC  work_block_save     stash the 168-byte working block
 *   H'20FA08  work_block_restore  put it back, and clear the design length
 *   H'210776  session_flags_set   rewrite H'FFFEDB from the item's kind
 *   H'219230  session_reopen      re-open the session over the card
 *   H'21930A  card_region_open    point the region at the H'280000 window
 *   H'21966A  session_close       close it again
 *   H'2193D4  card_present_get    H'021CC4
 *   H'2193DC  region_ready_get    H'021CC8
 *   H'2193E4  design_fits         does the design fit the hoop?
 *   H'219432  design_fill_percent how much of the hoop it fills, 0..100
 *   H'2194AC  design_prepare_sew  everything the sew needs, in order
 *
 * H'FFFEDB IS REWRITTEN, NOT UPDATED. session_flags_set masks it down to
 * its bottom five bits and then sets the top ones from scratch, so the
 * caller's idea of what is ready never survives the call -- which is why
 * panel_ready_status appears to ignore the H'FFFEDB it was handed, and why
 * only an item of kind 4 ever leaves bit 2 set.
 *
 * THE CARD IS A FLASH CHIP AND WRITING IT MEANS ERASING A 64K PAGE. Both
 * card_slot_erase and card_design_store hand a page to H'21CC1C, which
 * copies a driver into RAM at H'021DD8 and runs it there -- the chip cannot
 * be read while it is being written, so the driver cannot live in it. That
 * is also why neither can be run under the harness: the driver waits on a
 * status bit the dump's card window never raises.
 */

#include "app_native.h"

#define DESIGN      0x00028F48UL            /* the working design */
#define CARD_C      0x00C00000UL            /* the two card windows */
#define CARD_2      0x00280000UL

/* H'21CC1C(dest_page, src): copy the flash driver into RAM and run it. The
 * destination is a stacked longword and the source arrives in ER6. */
static void flash_program(u32 dest, u32 src)
{
    flash_load_and_run(dest, src);
}

/* ---- H'2193D4 / H'2193DC: two one-line reads ------------------------- */
u16 card_present_get(void)
{
    return REG16(0x00021CC4UL);
}

u16 region_ready_get(void)
{
    return REG16(0x00021CC8UL);
}

/* ---- H'20F9FC / H'20FA08: the 168-byte working block ------------------
 *
 * H'202426 takes 1 to copy H'028E98 out to H'020777 and 2 to copy it back.
 * The restore also clears the design's own slot byte and its length.
 */
void work_block_save(void)
{
    work_block_copy(0x01);
}

void work_block_restore(void)
{
    u8 design;

    work_block_copy(0x02);
    design = REG8(0x000201DCUL + item_base());
    REG8(0x00024080UL + design) = 0x00;
    REG32(0x00028F44UL) = 0;
}

/* ---- H'21930A: point the region at the card window -------------------
 *
 * The same four words region_bounds_init (H'2192D4) writes, but aimed at
 * the H'280000 card window with an H'080000 span, and with the first slot
 * marked INVALID rather than valid -- the card is not the work area.
 */
u16 card_region_open(void)
{
    REG16(0x00021DD6UL) = 0;
    REG32(0x00021CB4UL) = CARD_2;
    REG32(0x00021CB8UL) = 0x00080000UL;
    REG16(0x00021CCAUL) = 0;
    REG16(0x00021CC8UL) = 1;
    return card_header_read() != 0 ? 1 : 0;
}

/* ---- H'21966A: close the session ------------------------------------- */
u16 session_close(u16 arg)
{
    if (REG16(0x00021CCCUL) == 0x0001) {
        (void)card_directory_load(arg);
        REG8(0x0002445FUL) = REG8(0x00021DD7UL);
        card_thumbnails_page();
        return 1;
    }
    REG8(0x00024080UL) = 0x00;
    REG8(0x0002445FUL) = REG8(0x00021DD7UL);
    return 1;
}

/* ---- H'219230: re-open the session over the card ---------------------
 *
 * The two port pins P7DR bits 6 and 7 are the card-in-slot switch: EITHER
 * one high means no card, and the whole body is skipped. It answers zero
 * whatever happens, and both of its exits do -- the difference between them
 * is only whether H'21CCAE runs on the way out.
 */
void session_reopen(void)
{
    region_slots_swap();
    REG16(0x00021CC8UL) = 1;
    if (REG16(0x00021CCAUL) != 0x0001)
        goto out;
    if ((REG8(0xFFFFD7UL) & 0xC0) != 0)
        goto out;

    REG16(0x00021CC4UL) = card_line_probe();
    REG16(0x00021DD6UL) = card_flash_id();
    if (card_header_read() != 0x0001) {         /* H'2192C0 */
        tick_reset();
        REG16(0x00021CCCUL) = 0;
        goto out;
    }
    if ((s16)(u16)tick_counter_get() <= 0)      /* H'219284, BLE */
        goto out;
    if (slot_read(0x0000) == 0) {
        tick_reset();
        region_slots_swap();
        return;                                 /* H'21929A, skips H'21CCAE */
    }
    (void)page_verify(0x0000);
    descriptor_flush();
    palette_apply();
    if (palette_changed() == 0)
        REG16(0x00021CC8UL) = 0;
    palette_reset();
out:
    region_slots_swap();
}

/* ---- H'210776: rewrite H'FFFEDB from the item's kind ------------------
 *
 * Four arms on the kind byte. Each starts by masking H'FFFEDB down to its
 * bottom five bits -- twice, in the three arms that then OR a constant back
 * in, which is the same byte written three times.
 */
u8 session_flags_set(void)
{
    const u8 kind = REG8(0x000201DFUL + item_base());
    u8 v;

    if (kind == 0x04) {                         /* H'210794 */
        REG8(0xFFFEDBUL) &= 0x1F;
        v = (u8)(REG8(0xFFFEDBUL) & 0x1F);
        REG8(0xFFFEDBUL) = v;
        REG8(0xFFFEDBUL) = (u8)(v | 0x60);
        if ((REG8(0x000206A6UL) & 0x08) == 0)
            REG8(0xFFFEDBUL) &= 0x1F;
        REG8(0xFFFEDBUL) |= 0x40;
        REG8(0xFFFEDBUL) |= 0x10;
        REG8(0xFFFEDBUL) |= 0x08;
        REG8(0xFFFEDBUL) |= 0x04;
        REG8(0xFFFEDBUL) |= 0x02;
        REG8(0xFFFEDBUL) |= 0x01;
        return 1;
    }

    if (kind == 0x00 || kind == 0x03) {         /* H'2107F6 */
        REG8(0xFFFEDBUL) &= 0x1F;
        v = (u8)(REG8(0xFFFEDBUL) & 0x1F);
        REG8(0xFFFEDBUL) = v;
        REG8(0xFFFEDBUL) = (u8)(v | 0x60);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x10);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x04);
        REG8(0xFFFEDBUL) |= 0x02;
        REG8(0xFFFEDBUL) |= 0x01;
        return 1;
    }

    if (kind != 0x01) {                         /* H'21096A, kind 2 and up */
        /* H'21096C tests for kind 2 and branches to the next instruction:
         * the test decides nothing and every kind lands here. */
        REG8(0xFFFEDBUL) &= 0x1F;
        v = (u8)(REG8(0xFFFEDBUL) & 0x1F);
        REG8(0xFFFEDBUL) = v;
        REG8(0xFFFEDBUL) = (u8)(v | 0xC0);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x10);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x04);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x02);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x01);
        return 1;
    }

    /* kind 1: the long arm, and the only one that can answer zero. */
    REG8(0xFFFEDBUL) &= 0x1F;
    if ((REG8(0xFFFED9UL) & 0x01) == 0 || card_present_get() == 0)
        goto refuse;                            /* H'21094C */

    REG8(0xFFFEDBUL) |= 0x10;
    (void)session_close(0x0000);

    if (REG8(0x0002445FUL) == 0x01) {           /* H'210878 */
        REG8(0xFFFEDBUL) &= 0x1F;
        REG8(0xFFFEDBUL) |= 0x40;
        if (REG8(0x00024080UL) < 0x0F)
            REG8(0xFFFEDBUL) |= 0x08;
        else
            REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
        REG8(0xFFFEDBUL) |= 0x04;
        REG8(0xFFFEDBUL) |= 0x02;
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x01);
        return 1;
    }

    if (REG8(0x0002445FUL) == 0x00) {           /* H'2108C6 */
        REG8(0xFFFEDBUL) &= 0x1F;
        REG8(0xFFFEDBUL) |= 0x20;
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x04);
        if (region_ready_get() != 0) {
            REG8(0xFFFEDBUL) |= 0x02;
            REG8(0xFFFEDBUL) |= 0x01;
            return 1;
        }
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x02);
        REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x01);
        return 0;
    }

    if (REG8(0x0002445FUL) == 0x02) {           /* H'21091A */
        REG8(0xFFFEDBUL) &= 0x1F;
        REG8(0xFFFEDBUL) |= 0x80;
    }
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x04);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x02);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x01);
    return 0;

refuse:
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x10);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x08);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x04);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x02);
    REG8(0xFFFEDBUL) = (u8)(REG8(0xFFFEDBUL) & (u8)~0x01);
    return 0;
}

/* ---- H'2193E4: does the design fit the hoop? -------------------------
 *
 * H'217298 is the hoop's capacity. The design's demand is H'10E of overhead
 * plus its own length (H'2185BC counts to the H'80 H'81), plus the tail
 * length at H'028F44, plus whatever H'2186AC adds for the colour block.
 */
u16 design_fits(void)
{
    u32 have = hoop_usable();
    /* H'2193F6 puts H'01 in R5H -- the HIGH BYTE OF THE LOW WORD -- before
     * the H'10E is added, so the overhead is H'20E. */
    u32 want = 0x0000020EUL;

    want += design_length(DESIGN);
    want += REG32(0x00028F44UL);
    /* ER4 still holds `have` here, and H'2186AC reads it -- see nat_a_r4. */
    want += design_bitmap_bytes(have);
    return have > want ? 1 : 0;
}

/* ---- H'219432: how much of the hoop the design fills, 0..100 ---------
 *
 * (a - b) * 100 / c, where a and b are two readings of H'217274 and
 * H'217298 and c is a third of H'217274 -- and anything over 100 answers
 * zero rather than clamping.
 */
u16 design_fill_percent(void)
{
    u32 num, den, pct;

    (void)hoop_capacity();                   /* H'219440, its result is */
    (void)hoop_usable();                   /* subtracted and dropped */
    (void)hoop_capacity();                   /* H'219458, also dropped */

    num = hoop_capacity();
    num -= hoop_usable();
    num = fp_int_mul(num, 0x64);                /* the long multiply */
    den = hoop_capacity();
    pct = int_udiv(num, den);                   /* and the long divide */
    if (pct > 0x64)
        pct = 0;
    return (u16)pct;
}

/* ---- H'2194AC: everything the sew needs, in order -------------------- */
u16 design_prepare_sew(void)
{
    if (REG16(0x00021CCAUL) == 0)
        return 0;
    if (REG16(0x00021DD6UL) == 0)
        return 0;
    if (REG16(0x00021CCCUL) == 0)
        (void)session_prepare();
    if (design_fits() == 0)
        return 0;

    descriptor_reset();
    descriptor_page_set(region_begin(), 0x0000);
    (void)descriptor_seed();
    descriptor_size(0x0000);
    (void)descriptor_bounds();
    (void)descriptor_tail(0x0001);
    descriptor_thumbnail(0x0000);
    (void)region_scan_reset();
    (void)page_read(0x0000);
    tick_counter_inc();
    (void)slot_header_write();
    (void)slot_write((u16)(REG8(0x000208ECUL) - 1));
    return 1;
}

/* ---- H'21993E: pick a colour block ----------------------------------- */
u16 colour_block_select(u16 which)
{
    const u16 n = (u16)(which - 1);

    if (REG16(0x00021CCAUL) == 0)
        return 0;
    if (REG16(0x00021DD6UL) == 0)
        return 0;
    if ((s16)(u16)tick_counter_get() <= (s16)n)
        return 0;
    if (slot_read(n) == 0)
        return 0;
    (void)hoop_chain_free(REG32(0x00020D06UL));
    (void)slots_shift_down(n);
    return 1;
}

/* ---- H'20D77C: blank one slot and program it ------------------------- */
void card_slot_erase(u8 slot)
{
    u32 at;
    u32 n;

    card_pass_gate(0x07);
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {
        REG8(0x000206A4UL) |= 0x10;
        return;
    }
    if (REG8(0x000206A0UL) == 0)
        return;

    if ((REG8(0x000206A7UL) & 0x01) != 0) {     /* H'20D7C2 */
        if (slot < REG8(0x000206ACUL) || slot >= 0x20)
            return;
        at = 0x0004D2D0UL;
        for (n = 0; n < 0x00010000UL; n++)
            REG8(at++) = 0x00;
        flash_program(CARD_C + ((u32)slot << 16), 0x0004D2D0UL);
    } else {                                    /* H'20D814 */
        if (slot < REG8(0x000206A0UL) || slot >= 0x18)
            return;
        at = 0x0004D2D0UL;
        for (n = 0; n < 0x00010000UL; n++)
            REG8(at++) = 0x00;
        flash_program(CARD_2 + ((u32)slot << 16), 0x0004D2D0UL);
    }
    settings_bringup();                         /* H'20B5BA */
}

/* Walk the working design to its H'80 H'81, counting the bytes it covers
 * against `limit` and the bytes it consumed in `*span`. Shared by
 * card_used_percent and card_design_store, which walk it identically --
 * note an H'80 that is not the terminator costs TWO of each. */
static u32 design_walk(u32 limit, u32 *span)
{
    u32 at = DESIGN;
    u32 n  = 0;

    *span = 0;
    for (;;) {
        if (n >= limit)
            break;
        if (REG8(at) == 0x80) {
            n++; at++; (*span)++;
            if (REG8(at) == 0x81) {
                at++; (*span)++;
                break;
            }
        }
        n++; at++; (*span)++;
    }
    return n;
}

/* ---- H'20D94A: how full the card is ----------------------------------
 *
 * The answer is H'0206AB of H'0206A1 as a percentage, and H'64 -- a hundred
 * -- is also what every refusal answers, so "full" and "cannot tell" are
 * the same number. Six separate things make it refuse.
 */
u8 card_used_percent(void)
{
    u32 limit, span, n;
    u16 two_page, i;
    u8  seen = 0, run;
    u32 bit;

    card_pass_gate(0x08);
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {
        REG8(0x000206A4UL) |= 0x10;
        return 0x64;
    }
    REG8(0x000206A6UL) = (u8)(REG8(0x000206A6UL) & (u8)~0x02);

    limit = REG32(0x00020768UL);
    n = design_walk(limit, &span);
    if (n >= limit)
        return 0x64;

    span += 0x0000023EUL;                       /* the header it will add */
    two_page = (span >= 0x00010000UL) ? 1 : 0;
    if (two_page == 1)
        REG8(0x000206A6UL) |= 0x02;

    if (REG8(0x000206A1UL) == 0)
        return 0x64;
    if ((u16)(REG8(0x000206A1UL) - two_page) <= (u16)REG8(0x000206ABUL))
        return 0x64;

    bit = 0x80000000UL;
    if ((REG8(0x000206A7UL) & 0x01) != 0) {
        for (i = 0; i < REG8(0x000206ACUL); i++)
            bit >>= 1;
        run = 0;
        for (i = 0; i < REG8(0x000206A1UL); i++) {
            if ((REG32(0x000206B4UL) & bit) == 0) {
                if (run != 0)
                    seen = 1;
                run++;
            } else {
                run = 0;
            }
            bit >>= 1;
        }
    } else {
        for (i = 0; i < REG8(0x000206A0UL); i++)
            bit >>= 1;
        run = 0;
        for (i = 0; i < REG8(0x000206A1UL); i++) {
            if ((REG32(0x000206B0UL) & bit) == 0) {
                if (run != 0)
                    seen = 1;
                run++;
            } else {
                run = 0;
            }
            bit >>= 1;
        }
    }

    if (two_page == 1 && seen == 0)             /* nowhere to put two pages */
        return 0x64;
    if ((REG8(0x000206A6UL) & 0x08) == 0) {
        u16 t = (u16)((u16)REG8(0x000206A2UL) + (u16)REG8(0x000206A3UL));
        if ((s16)t >= 0x001B)
            return 0x64;
    }
    return (u8)(u16)(((u32)(u16)(REG8(0x000206ABUL) * 0x64))
                     / (u16)REG8(0x000206A1UL));
}

/* ---- H'20F8A6: save the bytes past the design's end, or put them back -
 *
 * The design ends H'80 H'81 and whatever follows is the colour tail, up to
 * H'140 bytes of it, parked at H'02043A. Mode 1 saves it, mode 2 restores.
 *
 * The scan is byte-wise, not pair-wise: an H'80 whose second byte is not
 * H'81 costs three bytes, everything else one. Running past H'02076C less
 * H'140 raises H'FFFED4 bit 5 and zeroes the tail length.
 */
void design_tail_shift(u8 mode)
{
    u32 at    = DESIGN;
    u32 bound = DESIGN + REG32(0x0002076CUL) - 0x140;
    u32 store = 0x0002043AUL;
    u32 n;

    for (;;) {                                  /* H'20F8E8 */
        if (REG8(at) == 0x80) {
            at++;
            if (REG8(at) == 0x81) {
                at++;
                break;
            }
            at += 2;
            if (at > bound)
                goto overrun;
        }
        at++;
    }
    if (at > bound)                             /* H'20F922 */
        goto overrun;
    /* H'20F942 makes the same test against a second copy of the same
     * bound, so this arm -- which would zero the tail without raising the
     * flag -- can never be taken. */
    if (at > bound) {
        REG32(0x00028F44UL) = 0;
        return;
    }

    if (mode == 0x01) {                         /* H'20F954, save */
        REG32(0x0002057EUL) = REG32(0x00028F44UL);
        if (REG32(0x00028F44UL) > 0x140)
            REG32(0x0002057EUL) = 0;
        for (n = 0; n < REG32(0x0002057EUL); n++)
            REG8(store++) = REG8(at++);
        return;
    }
    if (mode == 0x02) {                         /* H'20F99A, restore */
        u32 v = REG32(0x0002057EUL);
        if (v > 0x140) {
            v = 0;
            REG32(0x0002057EUL) = 0;
        }
        REG32(0x00028F44UL) = v;
        for (n = 0; n < REG32(0x0002057EUL); n++)
            REG8(at++) = REG8(store++);
    }
    return;

overrun:
    REG16(0xFFFED4UL) |= 0x0020;
    REG32(0x00028F44UL) = 0;
}

/* ---- H'20C094: write the working design onto the card ----------------
 *
 * The design gets a four-byte H'80 H'80 H'80 H'8A header, then the H'22E
 * thumbnail from H'02452E, then H'80 H'81 H'80 H'89, then a two-byte design
 * number one past the highest the slot table holds. To make room the whole
 * design is SHIFTED UP FOUR BYTES in place and shifted back down again at
 * the end, so H'028F48 reads the same before and after.
 *
 * A design bigger than 64K needs two CONSECUTIVE free slots, and the search
 * for them is the only place the free-run counter is used.
 */
u8 card_design_store(void)
{
    u32 limit, total, n, at, p, q;
    u16 highest, i;
    u32 bit;
    u8  free_run;

    card_pass_gate(0x01);
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {
        REG8(0x000206A4UL) |= 0x10;
        return 0;
    }

    limit = REG32(0x00020768UL);
    n = design_walk(limit, &total);
    (void)n;
    if (total >= limit) {                       /* H'20C132 */
        REG8(0x000206A4UL) |= 0x04;
        return 0;
    }
    at = DESIGN + total;

    for (p = at, q = at + 4; p >= DESIGN; p--, q--)     /* H'20C168 */
        REG8(q) = REG8(p);

    REG8(DESIGN + 0) = 0x80;                    /* H'20C18E */
    REG8(DESIGN + 1) = 0x80;
    REG8(DESIGN + 2) = 0x80;
    REG8(DESIGN + 3) = 0x8A;
    at += 4; total += 4;

    q = 0x0002452EUL;
    for (n = 0; n < 0x0000022EUL; n++) {
        REG8(at++) = REG8(q++);
        total++;
    }
    REG8(at++) = 0x80;
    REG8(at++) = 0x81;
    REG8(at++) = 0x80;
    REG8(at++) = 0x89;
    total += 4;

    highest = 0;
    if ((REG8(0x000206A7UL) & 0x01) != 0) {
        for (i = REG8(0x000206ACUL); i < 0x0020; i++) {
            const u16 v = REG16(0x00020724UL + (u32)(u16)(i * 2));
            if (v > highest && v < 0x8000)
                highest = v;
        }
    } else {                                    /* H'20C414 */
        for (i = REG8(0x000206A0UL); i < 0x0018; i++) {
            const u16 v = REG16(0x000206F4UL + (u32)(u16)(i * 2));
            if (v > highest && v < 0x8000)
                highest = v;
        }
    }
    highest++;
    REG8(at++) = (u8)(highest >> 8);
    REG8(at++) = (u8)highest;
    total += 2;

    REG8(0x000206A4UL) |= 0x08;                 /* "it did not get written" */
    if (REG8(0x000206A3UL) >= 0x0F)
        return 0;

    bit = 0x80000000UL;
    if ((REG8(0x000206A7UL) & 0x01) != 0) {
        for (i = 0; i < REG8(0x000206ACUL); i++)
            bit >>= 1;
        if (total > 0x00010000UL) {             /* H'20C2C8, two pages */
            free_run = 0;
            for (i = 0; i < REG8(0x000206A1UL); i++) {
                if ((REG32(0x000206B4UL) & bit) != 0) {
                    free_run = 0;
                } else if (free_run != 0) {
                    u32 page = (u32)REG8(0x000206ACUL) + i - 1;
                    flash_program(CARD_C + (page << 16), DESIGN);
                    page = (u32)REG8(0x000206ACUL) + i;
                    flash_program(CARD_C + (page << 16), DESIGN + 0x10000);
                    REG8(0x000206A4UL) =
                        (u8)(REG8(0x000206A4UL) & (u8)~0x08);
                    break;
                } else {
                    free_run++;
                }
                bit >>= 1;
            }
        } else {                                /* H'20C376, one page */
            for (i = 0; i < REG8(0x000206A1UL); i++) {
                if ((REG32(0x000206B4UL) & bit) == 0) {
                    const u32 page = (u32)REG8(0x000206ACUL) + i;
                    flash_program(CARD_C + (page << 16), DESIGN);
                    REG8(0x000206A4UL) =
                        (u8)(REG8(0x000206A4UL) & (u8)~0x08);
                    break;
                }
                bit >>= 1;
            }
        }
    } else {
        for (i = 0; i < REG8(0x000206A0UL); i++)
            bit >>= 1;
        if (total > 0x00010000UL) {             /* H'20C4AE */
            free_run = 0;
            for (i = 0; i < REG8(0x000206A1UL); i++) {
                if ((REG32(0x000206B0UL) & bit) != 0) {
                    free_run = 0;
                } else if (free_run != 0) {
                    u32 page = (u32)REG8(0x000206A0UL) + i - 1;
                    flash_program(CARD_2 + (page << 16), DESIGN);
                    page = (u32)REG8(0x000206A0UL) + i;
                    flash_program(CARD_2 + (page << 16), DESIGN + 0x10000);
                    REG8(0x000206A4UL) =
                        (u8)(REG8(0x000206A4UL) & (u8)~0x08);
                    break;
                } else {
                    free_run++;
                }
                bit >>= 1;
            }
        } else {                                /* H'20C55C */
            for (i = 0; i < REG8(0x000206A1UL); i++) {
                if ((REG32(0x000206B0UL) & bit) == 0) {
                    const u32 page = (u32)REG8(0x000206A0UL) + i;
                    flash_program(CARD_2 + (page << 16), DESIGN);
                    REG8(0x000206A4UL) =
                        (u8)(REG8(0x000206A4UL) & (u8)~0x08);
                    break;
                }
                bit >>= 1;
            }
        }
    }

    for (p = DESIGN, q = DESIGN + 4; p <= at; p++, q++)  /* shift back down */
        REG8(p) = REG8(q);

    settings_bringup();                         /* H'20B5BA */
    return (REG8(0x000206A4UL) & 0x08) != 0 ? 0 : 1;
}
