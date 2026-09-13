/* The leaves the card sequencers call, rebuilt in C.
 *
 *   H'20E4BA  card_block_scan      build the block table for a design
 *   H'20E586  design_save_copy     H'028F48 out to H'04D2D0
 *   H'20E616  design_restore_copy  H'04D2D0 back to H'028F48
 *   H'20E762  card_page_load       H'250000 into H'028F48
 *   H'20E7F4  design_mark_end      overwrite a design's terminator byte
 *   H'20E6A2  card_write_design    the working design out to the card
 *   H'20E22A  design_append_saved  append H'04D2D0 to the working design
 *   H'20EF18  block_extent         sum one block's stitch deltas
 *   H'20F044  move_split           split a long move into H'7F steps
 *   H'21CBD8  flash_load_alt       the second flash-driver loader
 *   H'22D228  screen_frame_update  the screen's per-frame work
 *
 * H'80 H'81 AND H'80 H'88 ARE NOT THE SAME TERMINATOR. H'88 ends a design
 * outright; H'81 ends a BLOCK, and a design that has been split across two
 * card pages has one of those at every join. Which of the two a routine
 * stops on is the difference between most of the walkers here:
 * design_save_copy and design_restore_copy stop on either, card_page_load
 * and card_block_scan stop only on H'88, and card_block_scan records every H'81 it
 * passes in the block table on the way.
 *
 * design_append_saved swaps the two: the H'81 that ended the design being
 * appended to becomes the join, and the H'88 that ended the design being
 * appended becomes the new end.
 */

#include "app_native.h"

#define DESIGN  0x00028F48UL
#define SAVED   0x0004D2D0UL            /* where a design is parked */
#define CARD0   0x00250000UL
#define CARD1   0x00260000UL

/* Every walker here raises the same bit when it runs past its bound. */
static u8 overrun(void)
{
    REG16(0xFFFED4UL) |= 0x0020;
    return 0;
}

/* ---- H'21CBD8: the second flash-driver loader ------------------------
 *
 * H'21CC1C with one constant changed: the driver it copies down to
 * H'021DD8 comes from H'21CAEC rather than H'21CA22. The strap picks
 * between them -- two card interfaces, two drivers.
 */
void flash_load_alt(u32 page, u32 src)
{
    dma_move_copy(0x0021CAECUL, 0x00021DD8UL, 0x0100);
    nat_stkl(0x200240UL, page, src);
}

/* ---- H'20E4BA: build the block table ---------------------------------
 *
 * The table is H'71 bytes: a longword per block start, and the count in the
 * byte at offset H'70. Entry zero is where the design begins; every H'80
 * H'81 adds the address just past it, and so does the H'80 H'88 that ends
 * the walk.
 *
 * An H'80 that is neither costs FOUR bytes and an ordinary pair costs one
 * at a time, which is the same arithmetic design_scan_flags walks with.
 */
u8 card_block_scan(u32 table, u32 at)
{
    const u32 bound = REG32(0x00020764UL) + at;

    REG8(table + 0x70) = 0x00;
    REG32(table) = at;

    for (;;) {
        if (REG8(at) == 0x80) {
            at++;
            if (REG8(at) == 0x88) {
                const u8 n = (u8)(REG8(table + 0x70) + 1);
                REG8(table + 0x70) = n;
                REG32(table + ((u32)(s32)(s16)(u16)(n << 2))) = at + 1;
                return at > bound ? overrun() : 1;
            }
            if (REG8(at) == 0x81) {
                const u8 n = (u8)(REG8(table + 0x70) + 1);
                REG8(table + 0x70) = n;
                REG32(table + ((u32)(s32)(s16)(u16)(n << 2))) = at + 1;
            } else {
                at += 2;
            }
            if (at > bound)
                return overrun();
        }
        at++;
    }
}

/* ---- H'20E586 and H'20E616: park a design and bring it back ----------
 *
 * The same walk in both directions, and both stop on either terminator.
 * The bound is H'05C500, which is where the parked copy has to end.
 */
u8 design_save_copy(void)
{
    u32 src = DESIGN;
    u32 dst = SAVED;

    for (;;) {
        REG8(dst) = REG8(src);
        if (REG8(src) == 0x80) {
            src++; dst++;
            REG8(dst) = REG8(src);
            if (REG8(src) == 0x81 || REG8(src) == 0x88)
                break;
            src++; dst++;
            REG8(dst) = REG8(src);
            src++; dst++;
            REG8(dst) = REG8(src);
            if (dst > 0x0005C500UL)
                return overrun();
        }
        src++; dst++;
    }
    return dst > 0x0005C500UL ? overrun() : 1;
}

u8 design_restore_copy(void)
{
    u32 src = SAVED;
    u32 dst = DESIGN;

    for (;;) {
        REG8(dst) = REG8(src);
        if (REG8(src) == 0x80) {
            dst++; src++;
            REG8(dst) = REG8(src);
            if (REG8(src) == 0x81 || REG8(src) == 0x88)
                break;
            dst++; src++;
            REG8(dst) = REG8(src);
            dst++; src++;
            REG8(dst) = REG8(src);
            if (src > 0x0005C500UL)
                return overrun();
        }
        dst++; src++;
    }
    return src > 0x0005C500UL ? overrun() : 1;
}

/* ---- H'20E762: one card page into the working design ------------------
 *
 * ONLY H'80 H'88 STOPS IT. An H'80 H'81 is copied and the walk goes on,
 * because a design that spans two pages has one at the join. The bound is
 * on the DESTINATION, not the source.
 */
u8 card_page_load(void)
{
    const u32 bound = REG32(0x00020764UL) + DESIGN;
    u32 src = CARD0;
    u32 dst = DESIGN;

    for (;;) {
        REG8(dst) = REG8(src);
        if (REG8(src) == 0x80) {
            dst++; src++;
            REG8(dst) = REG8(src);
            if (REG8(src) == 0x88)
                return dst > bound ? overrun() : 1;
            if (REG8(src) != 0x81) {
                dst++; src++;
                REG8(dst) = REG8(src);
                dst++; src++;
                REG8(dst) = REG8(src);
            }
            if (dst > bound)
                return overrun();
        }
        dst++; src++;
    }
}

/* ---- H'20E7F4: overwrite a design's terminator ----------------------
 *
 * Walks to the first H'80 H'88 or H'80 H'81 and puts `mark` in place of the
 * second byte -- which is how a block join becomes an end, or the other way
 * about. The bound is H'13880 past the design when item_attr3_query answers
 * yes and H'020764 past it when it does not.
 */
u8 design_mark_end(u32 at, u8 mark)
{
    u32 bound;

    if (item_attr3_query() != 0)
        bound = at + 0x00013880UL;
    else
        bound = REG32(0x00020764UL) + at;

    for (;;) {
        if (REG8(at) == 0x80) {
            at++;
            if (REG8(at) == 0x88 || REG8(at) == 0x81) {
                REG8(at) = mark;
                return at > bound ? overrun() : 1;
            }
            at += 2;
            if (at > bound)
                return overrun();
        }
        at++;
    }
}

/* ---- H'20E6A2: the working design out to the card --------------------
 *
 * One block goes to H'250000 and, if the table says there is a second past
 * H'038F48, that one goes to H'260000. Which loader writes it is the strap
 * again: H'21CC1C on one board and H'21CBD8 on the other.
 */
u8 card_write_design(void)
{
    u8 table[0x72];
    const u32 t = (u32)table;

    if (card_block_scan(t, DESIGN) == 0)
        return 0;

    if ((REG8(0xFFFED9UL) & 0x02) != 0)
        flash_load_and_run(CARD0, DESIGN);
    else
        flash_load_alt(CARD0, DESIGN);

    if (REG32(t + ((u32)(s32)(s16)(u16)(REG8(t + 0x70) << 2)))
        > 0x00038F48UL) {
        if ((REG8(0xFFFED9UL) & 0x02) != 0)
            flash_load_and_run(CARD1, 0x00038F48UL);
        else
            flash_load_alt(CARD1, 0x00038F48UL);
    }
    return 1;
}

/* ---- H'20E22A: append the parked design to the working one -----------
 *
 * The working design's last terminator is overwritten with H'81 -- it is a
 * join now, not an end -- and the parked design is copied on after it, with
 * ITS terminator turned into H'88. If the parked design ends H'88 already,
 * the H'88 is written back over the source's own byte instead.
 *
 * Running past H'020764 raises H'FFFED4 bit ONE here, not bit five, and
 * puts H'88 back where the join was.
 */
u8 design_append_saved(void)
{
    u8 table[0x72];
    const u32 t = (u32)table;
    const u32 bound = REG32(0x00020764UL) + DESIGN;
    u32 dst, src;

    if (card_block_scan(t, DESIGN) == 0)
        return 0;

    dst = REG32(t + ((u32)(s32)(s16)(u16)(REG8(t + 0x70) << 2))) - 1;
    REG8(dst) = 0x81;
    dst++;
    src = SAVED;

    for (;;) {
        REG8(dst) = REG8(src);
        if (REG8(src) == 0x80) {
            dst++; src++;
            REG8(dst) = REG8(src);
            if (REG8(src) == 0x81) {
                REG8(dst) = 0x88;
                return 1;
            }
            if (REG8(src) == 0x88) {
                REG8(src) = 0x81;
                return 1;
            }
            dst++; src++;
            REG8(dst) = REG8(src);
            dst++; src++;
            REG8(dst) = REG8(src);
        }
        dst++; src++;
        if (dst > bound) {
            REG16(0xFFFED4UL) |= 0x0002;
            REG8(REG32(t + ((u32)(s32)(s16)(u16)(REG8(t + 0x70) << 2))) - 1)
                = 0x88;
            return 0;
        }
    }
}

/* ---- H'20EF18: how far one block moves ------------------------------
 *
 * Sums the stitch deltas of block `index` of the card's design into the two
 * words at `out`. Commands H'01 to H'0F other than H'08 carry a delta pair
 * of their own and are counted; H'80 skips two more; a terminator ends the
 * block by jumping the cursor to its end.
 */
u8 block_extent(u32 out, u8 index)
{
    u8 table[0x72];
    const u32 t = (u32)table;
    u32 at, end;

    if (REG8(0x00020402UL) == 0)
        return 0;
    if (index == 0)
        return 0;
    if (index > REG8(0x00020402UL))
        return 0;
    if (card_block_scan(t, CARD0) == 0)
        return 0;
    if (REG8(t + 0x70) < index)
        return 0;

    at  = REG32(t + ((u32)(s32)(s16)(u16)(index << 2)) - 4);
    end = REG32(t + ((u32)(s32)(s16)(u16)(index << 2)));
    REG16(out)     = 0;
    REG16(out + 2) = 0;

    while (at < end) {
        u8 a = REG8(at); at++;
        u8 b = REG8(at); at++;

        if (a != 0x80) {
            REG16(out)     = (u16)(REG16(out) + (u16)(s16)(s8)a);
            REG16(out + 2) = (u16)(REG16(out + 2) + (u16)(s16)(s8)b);
            continue;
        }
        if (b == 0x81 || b == 0x88) {
            at = end;
            continue;
        }
        if (b >= 0x01 && b != 0x08 && b <= 0x0F) {
            a = REG8(at); at++;
            b = REG8(at); at++;
            REG16(out)     = (u16)(REG16(out) + (u16)(s16)(s8)a);
            REG16(out + 2) = (u16)(REG16(out + 2) + (u16)(s16)(s8)b);
            continue;
        }
        if (b == 0x80)
            at += 2;
    }
    return 1;
}

/* ---- H'20F044: split a long move ------------------------------------
 *
 * The record holds a delta pair at +4 and +6 and an output pointer at +8.
 * H'22F8CC says whether a delta is too big to send as one byte; while
 * either is, the move is emitted as `H'80 H'04 dx dy` records of at most
 * H'7F -- or H'81, which is minus H'7F -- until what is left will fit.
 */
u8 move_split(u32 rec)
{
    u32 out = REG32(rec + 8);
    s16 dx  = (s16)REG16(rec + 4);
    s16 dy  = (s16)REG16(rec + 6);

    for (;;) {
        u8 sx, sy;

        if (abs_word((u16)dx) != 0) {
            if (dx > 0) {
                if (dx > 0x007F) {
                    dx = (s16)(dx + (s16)0xFF81);
                    sx = 0x7F;
                } else {
                    sx = (u8)dx;
                    dx = 0;
                }
            } else if (dx < 0) {
                if (dx < (s16)0xFF81) {
                    dx = (s16)(dx + 0x007F);
                    sx = 0x81;
                } else {
                    sx = (u8)dx;
                    dx = 0;
                }
            } else {
                sx = 0;
            }
        } else {
            sx = 0;
        }

        if (abs_word((u16)dy) != 0) {
            if (dy > 0) {
                if (dy > 0x007F) {
                    dy = (s16)(dy + (s16)0xFF81);
                    sy = 0x7F;
                } else {
                    sy = (u8)dy;
                    dy = 0;
                }
            } else if (dy < 0) {
                if (dy < (s16)0xFF81) {
                    dy = (s16)(dy + 0x007F);
                    sy = 0x81;
                } else {
                    sy = (u8)dy;
                    dy = 0;
                }
            } else {
                sy = 0;
            }
        } else {
            sy = 0;
        }

        if (sx == 0 && sy == 0)
            break;
        REG8(out) = 0x80; out++;
        REG8(out) = 0x04; out++;
        REG8(out) = sx;   out++;
        REG8(out) = sy;   out++;
    }
    REG32(rec + 8) = out;
    return 1;
}

/* ---- H'22D228: the screen's per-frame work ---------------------------
 *
 * Gated on H'FFFEDD bit 1 and on H'21DC4E's answer. It runs the frame's
 * three stages, rescales the two coordinates when they have moved since
 * last time, and then writes an H'80 at the end of the buffer and an H'81
 * one byte on -- so what it leaves is a design terminated in the ordinary
 * way with its length in H'021FB2.
 */
void screen_frame_update(void)
{
    u32 a, b;

    if ((REG8(0xFFFEDDUL) & 0x02) != 0)
        return;

    REG16(0x0004E752UL) = 0x0001;
    frame_state_reset();
    move_scale_table_init();
    if (frame_transform_load() == 0)
        return;
    frame_path_plan();
    frame_command_run();

    if ((REG8(0x00028E8EUL) & 0x04) == 0) {
        if (REG16(0x0005EDD2UL) != 0) {
            REG16(0x0005ECF6UL) = 0;
            REG16(0x0005EDD4UL) = 0x0001;
            REG32(0x0005EDD6UL) = fp_multiply(REG32(0x0005EDD6UL),
                                              REG32(0x0005EEB4UL));
            b = fp_multiply(REG32(0x0005EDDAUL), REG32(0x0005EEB8UL));
            REG32(0x0005EDDAUL) = b;
            move_to_target(REG32(0x0005EDD6UL), b);
        }
        if (REG16(0x0004E782UL) != REG16(0x0005EDEEUL)
            || REG16(0x0004E784UL) != REG16(0x0005EDF0UL)) {
            u16 i;

            REG16(0x0005EDD4UL) = 0x0001;
            a = fp_from_int((u32)(s32)(s16)REG16(0x0004E782UL));
            b = fp_from_int((u32)(s32)(s16)REG16(0x0004E784UL));
            for (i = 1; (s16)i <= 5; i++)
                REG8(0x0004E68BUL + (u32)(s32)(s16)(u16)(i - 1)) = 0x00;
            move_run_steps(a, b);
        }
    }

    REG32(0x00044E08UL) = REG32(0x00044E04UL) + REG32(0x00021FB2UL);
    REG8(REG32(0x00044E08UL)) = 0x80;
    REG32(0x00044E08UL) = REG32(0x00021FB2UL) + 1 + REG32(0x00044E04UL);
    REG8(REG32(0x00044E08UL)) = 0x81;
    REG32(0x00021FB2UL) = REG32(0x00021FB2UL) + 2;

    if (REG8(0x00021FACUL) == 0x01)
        return;
    if (REG8(0x00021FACUL) == 0x02)
        REG32(0x0002040AUL) = REG32(0x00044E04UL) + REG32(0x00021FB2UL);
}

/* ---- H'20C62C: find a slot's page on the card ---------------------------
 *
 * `mode` is the stacked byte: 0 or 9 locates, and 0 also leaves the page's
 * first-byte pointer at H'020874 (H'280000- or H'C00000-based by H'0206A7
 * bit 0, plus the block byte from the H'0206B7 / H'0206CF table, plus 4);
 * H'0A reads one byte through that pointer and moves it on; anything else
 * answers 0. The card-pass gate is asked for kind 2 first, whatever the
 * mode. A locate answers 0 without the strap (raising H'0206A4 bit 4),
 * with H'02445F set, with an item of a nonzero kind, with no designs
 * counted at H'0206A3, or with the slot -- folded by the H'1B stride --
 * outside the counted range; otherwise H'0206A6 bit 0 is raised and it
 * answers 1. */
u8 card_page_locate(u8 slot, u8 mode)
{
    u16 folded, past;
    s16 within;
    u32 table, base;

    card_pass_gate(0x02);
    if (mode != 0x00 && mode != 0x09) {
        if (mode == 0x0A) {
            const u8 v = REG8(REG32(0x00020874UL));

            REG32(0x00020874UL) = REG32(0x00020874UL) + 1;
            return v;
        }
        return 0;
    }
    REG8(0x000206A6UL) &= (u8)~0x01;
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {
        REG8(0x000206A4UL) |= 0x10;
        return 0;
    }
    if (REG8(0x0002445FUL) != 0)
        return 0;
    if (REG8(0x000201DFUL + item_base()) != 0)
        return 0;
    if (REG8(0x000206A3UL) == 0)
        return 0;
    folded = (u16)((u16)(REG16(0x00021CC0UL) * 0x1B) + slot);
    if (REG8(0x000206A7UL) & 0x01) {
        table = 0x000206CFUL;
        base  = 0x00C00000UL;
    } else {
        table = 0x000206B7UL;
        base  = 0x00280000UL;
    }
    past = (u16)(u8)(REG8(0x000206A2UL) + REG8(0x000206A3UL));
    if ((s16)past < (s16)folded)
        return 0;
    within = (s16)(folded - (u16)REG8(0x000206A2UL));
    if (!(within > 0))
        return 0;
    if (!((s16)(u16)REG8(0x000206A3UL) >= within))
        return 0;
    if (mode == 0x00)
        REG32(0x00020874UL) = base + ((u32)REG8(table + (u32)(s32)within) << 16)
                            + 4;
    REG8(0x000206A6UL) |= 0x01;
    return 1;
}
