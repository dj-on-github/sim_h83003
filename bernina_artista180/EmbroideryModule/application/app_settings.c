/* H'20B5BA, the settings/card bring-up, rebuilt in C.
 *
 * The last of the six routines app_init works through, and by a long way the
 * largest: 852 instructions in 257 basic blocks. It lives in its own file
 * rather than beside the other five in app_bringup.c because of that size.
 *
 * WHAT IT IS
 * The module reads its designs from a memory card, and this is the routine
 * that works out what is on one. It walks the card's directory, counts the
 * designs, and records for each block whether a design starts there.
 *
 * The card is mapped at H'280000. Its header gives a design count (H'+30)
 * and an expected count (H'+24), and H'20C038 reads a big-endian longword
 * out of it -- so the opening is three chained header reads that arrive at
 * the start of the design area.
 *
 * The area is then scanned a byte at a time for two four-byte markers, each
 * matched by its own little state machine running over the same byte:
 *
 *   80 80 80 8A   a design header. Sets the "seen" flag, and if the block
 *                 counter has already wrapped, raises bit 6 of H'0206A4.
 *   80 81 80 89   a design entry, and only after a header has been seen.
 *                 The two bytes after it are a big-endian size, stored into
 *                 the per-block table; the block's bit goes into the bitmap.
 *
 * A third matcher counts 80-followed-by-(81|04|01) runs; eight or more of
 * them in one H'10000 block is what "this block is full" means, and two
 * blocks of that in a row raises bit 0 of H'0206A4 and gives up.
 *
 * TWO PASSES, ONE SCANNER
 * H'0206A7 bit 0 picks which of two halves runs, and the original writes
 * them out twice. They are the same scan with different parameters:
 *
 *                    first (bit 0 clear)   second (bit 0 set)
 *   region           card + count*H'10000  H'C00000 + count*H'10000
 *                    .. card + H'180000    .. H'E00000
 *   size table       H'0206F4              H'020724
 *   block bitmap     H'0206B0              H'0206B4
 *   block count      H'0206A0              H'0206AC
 *   slots            H'18                  H'20
 *   index cap        H'17                  H'1F
 *
 * The second pass also carries an "armed" flag the first does not: its
 * header matcher only runs while the flag is set, a mismatch on the first
 * byte skips the rest of the block, and the flag is re-armed at each block
 * boundary. That is the only behavioural difference, and it is the `second`
 * field below -- everything else is a parameter, so the scan is written
 * once, the way app_scramble.c writes its two round variants as one helper.
 *
 * Reached from app_bringup.c. Of the routines this once reached natively
 * only H'20D2D6 and the per-turn boot callback H'20022A still are, called
 * through the app_native.h thunks so the originals run underneath; the
 * settings request runner H'20D876 is at the end of this file.
 */

#include "app_native.h"

#define CARD_BASE   0x00280000UL

/* Flag bytes the scan reports through. */
#define F_A4        0x000206A4UL   /* bit 0 two full blocks, 1 size, 6 wrap */
#define F_A5        0x000206A5UL   /* bit 0 second region, 1 marker not found */
#define F_A7        0x000206A7UL   /* bit 0 picks the pass, 1 high region */
#define ENTRY_COUNT 0x000206A3UL   /* designs found, both passes */

/* What separates the two passes. */
struct scan_cfg {
    u32 tbl;      /* per-block size table */
    u32 bitmap;   /* per-block "has a design" bitmap */
    u32 count;    /* block count byte */
    u8  slots;    /* table entries */
    u8  cap;      /* highest index the block counter may reach */
    u8  second;   /* the H'C00000 pass, with its armed flag */
};

static const struct scan_cfg cfg_first = {
    0x000206F4UL, 0x000206B0UL, 0x000206A0UL, 0x18, 0x17, 0
};
static const struct scan_cfg cfg_second = {
    0x00020724UL, 0x000206B4UL, 0x000206ACUL, 0x20, 0x1F, 1
};

/* H'20B6E2 and H'20B742. Walk forward looking for the two bytes H'80 H'81,
 * giving up after H'20000. On a H'80 that is not followed by H'81 the
 * original re-tests from the byte it has already stepped onto rather than
 * stepping again, so the scan can restart inside its own match; reproduced.
 * Returns the number of bytes stepped, which the caller compares against
 * H'20000 to tell "found" from "ran out". */
static u32 find_8081(u32 *cursor)
{
    u32 cur = *cursor;
    u32 i = 0;

    while (i < 0x00020000UL) {
        if (REG8(cur) == 0x80) {
            cur++;
            i++;
            if (REG8(cur) == 0x81) {
                cur++;
                break;
            }
        } else {
            cur++;
            i++;
        }
    }
    *cursor = cur;
    return i;
}

/* H'20B882 (first pass) and H'20BD2E (second). The scan proper.
 *
 * `bit` is the bitmap mask for the block the cursor starts in -- the caller
 * has already shifted it down once per block below the count -- and it moves
 * down one place at every H'10000 boundary.
 *
 * Every byte the matchers test is read fresh through REG8: the card is
 * external memory and the compiler must not hoist a read out of the loop.
 */
static void card_scan(const struct scan_cfg *c, u32 cur, u32 end, u32 bit)
{
    u8  m_hdr   = 0;                    /* R0L: 80 80 80 8A */
    u8  m_entry = 0;                    /* R0H: 80 81 80 89 */
    u8  m_run   = 0;                    /* local 1: 80 (81|04|01) */
    u8  idx     = REG8(c->count);       /* local 2: block index */
    u8  seen    = 0;                    /* local 3: a header has been seen */
    u8  armed   = (u8)(c->second ? 1 : 0);  /* local 4 */
    u8  full    = 0;                    /* local 0: consecutive full blocks */
    u32 run     = 0;                    /* local 8: 80-run count this block */
    u32 i       = 0;                    /* bytes into the current block */

    while (cur < end) {
        /* The header matcher. In the second pass it only runs while armed,
         * and every mismatch disarms it -- a mismatch on the very first byte
         * abandons the rest of the block as well. */
        if (!c->second) {
            if (m_hdr == 0)      m_hdr = (REG8(cur) == 0x80) ? 1 : 0;
            else if (m_hdr == 1) m_hdr = (REG8(cur) == 0x80) ? 2 : 0;
            else if (m_hdr == 2) m_hdr = (REG8(cur) == 0x80) ? 3 : 0;
            else if (m_hdr == 3) m_hdr = (REG8(cur) == 0x8A) ? 4 : 0;
            else                 m_hdr = 0;
        } else if (armed == 1) {
            if (m_hdr == 0) {
                if (REG8(cur) == 0x80) {
                    m_hdr = 1;
                } else {
                    m_hdr = 0;
                    armed = 0;
                    cur += 0x0000FFFFUL;   /* skip to the block's end */
                    i    = 0x0000FFFFUL;
                }
            } else if (m_hdr == 1) {
                if (REG8(cur) == 0x80) { m_hdr = 2; } else { m_hdr = 0; armed = 0; }
            } else if (m_hdr == 2) {
                if (REG8(cur) == 0x80) { m_hdr = 3; } else { m_hdr = 0; armed = 0; }
            } else if (m_hdr == 3) {
                if (REG8(cur) == 0x8A) { m_hdr = 4; } else { m_hdr = 0; armed = 0; }
            } else {
                m_hdr = 0;
                armed = 0;
            }
        }

        if (m_hdr == 4) {
            seen = 1;
            if (full != 0)
                REG8(F_A4) |= 0x40;
            m_hdr = 0;
            armed = 0;
        }

        /* The entry matcher. Its first byte is gated on a header having been
         * seen, so an entry before any header is ignored. */
        if (m_entry == 0) {
            if (REG8(cur) == 0x80) {
                if (seen == 1)
                    m_entry = 1;
            } else {
                m_entry = 0;
            }
        } else if (m_entry == 1) {
            m_entry = (REG8(cur) == 0x81) ? 2 : 0;
        } else if (m_entry == 2) {
            m_entry = (REG8(cur) == 0x80) ? 3 : 0;
        } else if (m_entry == 3) {
            m_entry = (REG8(cur) == 0x89) ? 4 : 0;
        }
        /* m_entry == 4 falls through to the block below, unchanged. */

        if (m_entry == 4) {
            u16 sz;

            REG32(c->bitmap) |= bit;
            m_entry = 0;
            REG8(ENTRY_COUNT)++;

            /* The two bytes after the marker are a big-endian size. */
            i++; cur++;
            REG16(c->tbl + (u32)idx * 2) = (u16)((u16)REG8(cur) << 8);
            i++; cur++;
            REG16(c->tbl + (u32)idx * 2) |= (u16)REG8(cur);

            sz = REG16(c->tbl + (u32)idx * 2);
            if (sz > 0x8000)
                REG8(F_A4) |= 0x02;

            /* A design that starts in a block already known to be full
             * claims the next block down as well. */
            if (run >= 8 && full != 0) {
                REG32(c->bitmap) |= (bit << 1);
                if (idx != 0)
                    REG16(c->tbl - 2 + (u32)idx * 2) = 0x8000;
            }

            /* Skip the rest of the block: one design per block. */
            while (i < 0x0000FFFEUL) {
                cur++;
                i++;
            }
            run  = 0;
            full = 0;
            seen = 0;
        }

        /* The run matcher, which is what "this block is full" is counted
         * from. Both of its steps are gated on the block not already being
         * counted full. */
        if (m_run == 0) {
            if (REG8(cur) == 0x80) {
                if (full == 0 && seen == 1)
                    m_run = 1;
            } else {
                m_run = 0;
            }
        } else if (m_run == 1) {
            const u8 v = REG8(cur);
            if (v == 0x81 || v == 0x04 || v == 0x01) {
                if (full == 0)
                    m_run = 2;
            } else {
                m_run = 0;
            }
        }

        if (m_run == 2) {
            run++;
            m_run = 0;
        }

        cur++;
        i++;

        if (i >= 0x00010000UL) {         /* block boundary */
            bit >>= 1;
            if (idx < c->cap)
                idx++;

            if (run >= 8) {
                full++;
            } else {
                run = 0;
                if (c->second)
                    armed = 1;
            }

            if (full >= 2) {
                REG8(F_A4) |= 0x01;
                full = 0;
                run  = 0;
                if (c->second)
                    armed = 1;
                seen = 0;
            }

            i = 0;
            nat0(0x20022AUL);            /* one turn of the serial service */
        }
    }

    /* H'20BB20 / H'20BFC0. Hand the table over, then count the blocks at or
     * above the block count that carry a design. */
    block_table_order(c->slots);
    REG8(0x0206ABUL) = 0x00;
    {
        u32 j;
        u32 m = 0x80000000UL;
        for (j = 0; j < (u32)c->slots; j++) {
            if ((u32)REG8(c->count) <= j) {
                if ((REG32(c->bitmap) & m) == m)
                    REG8(0x0206ABUL)++;
            }
            m >>= 1;
        }
    }
}

/* Build the bitmap for the blocks below the count and leave the mask sitting
 * on the first block above it -- H'20B7F0, H'20BC2C and H'20BC6E. The shift
 * is inside the test in the original, so the mask stops moving once the
 * count is reached, and that resting value is what the scan starts from.
 *
 * `clear` is not decoration: the first pass zeroes H'0206B0 before seeding
 * it, and so does the second before H'0206B4 -- but the second pass's pass
 * over H'0206B0 does NOT, so whatever the first left there is added to. */
static u32 seed_bitmap(u32 bitmap, u32 count_addr, u32 slots, int clear)
{
    u32 j;
    u32 m = 0x80000000UL;

    if (clear)
        REG32(bitmap) = 0;
    for (j = 0; j < slots; j++) {
        if ((u32)REG8(count_addr) > j) {
            REG32(bitmap) |= m;
            m >>= 1;
        }
    }
    return m;
}

void settings_bringup(void)
{
    u32 cur, v, sz, bit;
    u8  a7, hdr_count, want_count;

    /* Bit 1 of H'FFFED9 is the "a card reader is fitted" strap the rest of
     * the bring-up sets. Without it there is nothing to read. */
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {
        REG8(F_A4) |= 0x10;
        return;
    }

    if ((REG8(0x0206A6UL) & 0x04) == 0) {
        REG8(0x0206AEUL) = 0x04;
        settings_request_run();
    }
    REG8(ENTRY_COUNT) = 0x00;

    /* The card header: a design count and the count it ought to be. */
    hdr_count  = REG8(CARD_BASE + 0x30);
    want_count = REG8(CARD_BASE + 0x24);
    REG8(0x0206A2UL) = hdr_count;

    /* Three chained big-endian reads walk the directory to the design area.
     * The first entry is H'40 bytes in and each is H'40 long, hence the
     * (count - 1) << 6. */
    v   = read_be32(CARD_BASE + 0x32);
    /* The count less one as a LONGWORD (H'20B652: SUB.L ER5,ER5; MOV.B
     * R5L; SUBS #1,ER5): a header count of zero gives -1 and steps the
     * directory back H'40, where a byte would have stepped it forward
     * H'3FC0. The first version had the byte, and an empty header --
     * the state the locator's gate lead was chased with -- parted the
     * two sides on it. */
    cur = CARD_BASE + (((u32)hdr_count - 1) << 6) + v + 2;
    v   = read_be32(cur);
    cur = CARD_BASE + v;

    if (cur >= 0x00C00000UL)
        REG8(F_A7) |= 0x02;
    else
        REG8(F_A7) &= (u8)~0x02;

    v   = read_be32(cur + 8);
    sz  = v;
    v   = int_udiv(v << 2, 0x000000FCUL);
    cur += v + sz;

    REG8(F_A5) &= (u8)~0x01;
    REG8(F_A5) &= (u8)~0x02;

    if (find_8081(&cur) >= 0x00020000UL)
        REG8(F_A5) |= 0x02;

    /* A card whose directory runs past H'3FFFFF, on a machine set up for the
     * high region, is re-scanned from H'C00000. */
    a7 = REG8(F_A7);
    if ((a7 & 0x01) && !(a7 & 0x02) && cur >= 0x003FFFFFUL) {
        REG8(F_A5) |= 0x01;
        REG8(F_A5) &= (u8)~0x02;
        cur = 0x00C00000UL;
        if (find_8081(&cur) >= 0x00020000UL)
            REG8(F_A5) |= 0x02;
    }

    if ((REG8(F_A7) & 0x01) == 0) {
        /* ---- first pass, the card's own region ---------------------- */
        u32 j;

        REG32(0x0206F0UL) = cur;
        /* The size in blocks: the high word of the span, plus the H'36E
         * header the designs are offset by. */
        sz = ((cur - CARD_BASE + 0x0000036EUL) >> 16) & 0xFFFFUL;
        REG8(0x0206A0UL) = (u8)((u8)sz + 1);
        REG8(0x0206A1UL) = (u8)(0x18 - REG8(0x0206A0UL));

        if (REG8(0x0206A0UL) == want_count)
            REG8(0x0206A6UL) |= 0x80;
        else
            REG8(0x0206A6UL) &= (u8)~0x80;

        bit = seed_bitmap(0x000206B0UL, 0x000206A0UL, 0x18, 1);

        for (j = 0; j < 0x18UL; j++)
            REG16(0x000206F4UL + j * 2) = 0x0000;

        card_scan(&cfg_first,
                  CARD_BASE + ((u32)REG8(0x0206A0UL) << 16),
                  CARD_BASE + 0x00180000UL,
                  bit);
    } else {
        /* ---- second pass, the high region --------------------------- */
        u32 j;

        REG32(0x0206F0UL) = cur;
        sz = cur - CARD_BASE + 0x0000036EUL;
        if (cur > 0x00C00000UL)
            sz -= 0x00800000UL;
        sz = (sz >> 16) & 0xFFFFUL;

        REG8(0x0206A0UL) = (u8)((u8)sz + 1);
        /* Past H'18 blocks the overflow goes to a second counter, and the
         * H'E8 the original adds is -H'18 in a byte. */
        if (REG8(0x0206A0UL) > 0x18)
            REG8(0x0206ACUL) = (u8)(REG8(0x0206A0UL) + 0xE8);
        else
            REG8(0x0206ACUL) = 0x00;
        REG8(0x0206A1UL) = (u8)(0x20 - REG8(0x0206ACUL));

        if (REG8(0x0206A0UL) == want_count)
            REG8(0x0206A6UL) |= 0x80;
        else
            REG8(0x0206A6UL) &= (u8)~0x80;

        (void)seed_bitmap(0x000206B0UL, 0x000206A0UL, 0x18, 0);
        bit = seed_bitmap(0x000206B4UL, 0x000206ACUL, 0x20, 1);

        for (j = 0; j < 0x20UL; j++)
            REG16(0x00020724UL + j * 2) = 0x0000;

        card_scan(&cfg_second,
                  0x00C00000UL + ((u32)REG8(0x0206ACUL) << 16),
                  0x00E00000UL,
                  bit);
    }

    REG8(0x0206A6UL) |= 0x04;
}

/* ---- H'20B56C: run the card bring-up once, and count the calls ---------
 *
 * A one-shot gate in front of settings_bringup, and every routine that is
 * about to touch the card goes through it first -- nine of them. It does
 * nothing at all on a board whose H'FFFED9 bit 1 strap is clear, or once
 * H'0206A6 bit 2 has been latched; otherwise the THIRD call (H'0206A8
 * reaching 2) is the one that runs the scan, latches the bit and records
 * which caller asked. The counter goes up on every call either way.
 *
 * The caller's kind byte is pushed at the top and read back off the stack at
 * H'20B59C, because running the scan destroys R6L.
 */
void card_pass_gate(u8 kind)
{
    if ((REG8(0xFFFED9UL) & 0x02) == 0)
        return;
    if ((REG8(0x000206A6UL) & 0x04) != 0)
        return;

    if (REG8(0x000206A8UL) == 0x02) {
        settings_bringup();                     /* H'20B5BA */
        REG8(0x000206A6UL) |= 0x04;
        REG8(0x000206A9UL) = kind;
    }
    REG8(0x000206A8UL)++;
}

/* ---- H'20C7DA: copy one design off the card into the working buffer ----
 *
 * Six callers, design_transform's reopen path among them. Given a slot it
 * finds the design's stitch data on the card and copies it into H'028F48,
 * where stitch_step and the preview rasterisers read it. It answers 1 when
 * the design arrived and 0 for every one of the six ways it can decline,
 * which is what the caller stores at H'020776 before falling back.
 *
 * THE SIX WAYS IT SAYS NO, in the order it tests them:
 *
 *   H'FFFED9 bit 1 clear   no card on this board variant; also raises
 *                          H'0206A4 bit 4, which none of the others do
 *   H'02445F set           something else is using the card
 *   the item's kind byte   H'0201DF of the current item's record must be 0
 *   H'0206A3 zero          no designs counted on the card
 *   the slot is past the end, or lands before the first design
 *   the copy ran to the length limit without finding a terminator
 *
 * The middle two of those and the last raise H'0206A4 bit 5, which the
 * routine sets on the way in and clears again only on success -- so the bit
 * is "the last attempt did not produce a design", and the copy-overran case
 * additionally sets bit 2.
 *
 * WHERE THE DESIGN COMES FROM. H'0206A7 bit 0 picks between two card
 * windows, the same selector settings_bringup's two passes use: bit set
 * reads H'C00000 and takes its per-slot bank byte from H'0206CF, bit clear
 * reads H'280000 and takes it from H'0206B7. Either way the address is
 * `window + (bank << 16) + 4`, so the bank byte is a 64K page number and the
 * four bytes at the top of a page are a header the copy steps over.
 *
 * The copy runs to the H'80 H'81 terminator, the same one stitch_step and
 * the preview rasterisers stop at, and it counts every byte against the
 * limit at H'020768 so a card full of rubbish cannot run away with it. The
 * terminating H'81 is copied but not counted.
 *
 * ON SUCCESS it writes the slot's attribute byte at H'0240B8 FOUR TIMES,
 * building H'00, H'02, H'06 and finally H'86 -- a BSET into a register and a
 * store after each. Only the last value survives, so the first three are
 * invisible to a comparison that looks at memory afterwards, and no case
 * here decides them. Reproduced because it is what the original does, not
 * because anything checks it.
 */
u8 design_load(u8 slot)
{
    u16 t, e0;
    u32 src, limit, at, dst;
    u8  attr;

    card_pass_gate(0x03);                       /* H'20C7FA */
    REG8(0x000206A4UL) |= 0x20;

    if ((REG8(0xFFFED9UL) & 0x02) == 0) {       /* H'20C808 */
        REG8(0x000206A4UL) |= 0x10;
        return 0;
    }
    if (REG8(0x0002445FUL) != 0)                        return 0;
    if (REG8(0x000201DFUL + item_base()) != 0)          return 0;
    if (REG8(0x000206A3UL) == 0)                        return 0;

    /* H'20C85A. H'021CC0 counts the pages already turned, H'1B slots to a
     * page, and the slot is the offset into this one. */
    t = (u16)((u16)(REG16(0x00021CC0UL) * 0x001B) + slot);
    REG8(0x000206ADUL) = (u8)t;

    /* H'20C872. The first design plus the count, added as BYTES so the sum
     * wraps at 256, against the slot as a word. */
    if ((s16)(u16)(u8)(REG8(0x000206A2UL) + REG8(0x000206A3UL)) < (s16)t) {
        REG8(0x000206A4UL) |= 0x20;
        return 0;
    }
    e0 = (u16)(t - (u16)REG8(0x000206A2UL));    /* H'20C89A */
    if ((s16)e0 <= 0 || (s16)(u16)REG8(0x000206A3UL) < (s16)e0) {
        REG8(0x000206A4UL) |= 0x20;
        return 0;
    }

    if ((REG8(0x000206A7UL) & 0x01) != 0) {     /* H'20C8CE */
        src = 0x00C00000UL
            + ((u32)REG8(0x000206CFUL + (u32)(s32)(s16)e0) << 16) + 4;
    } else {                                    /* H'20C970 */
        src = 0x00280000UL
            + ((u32)REG8(0x000206B7UL + (u32)(s32)(s16)e0) << 16) + 4;
    }

    limit = REG32(0x00020768UL);
    dst   = 0x00028F48UL;
    at    = 0;
    while (at < limit) {                        /* H'20C8FC / H'20C99E */
        u8 b = REG8(src);

        REG8(dst) = b;
        if (b == 0x80) {
            at++; dst++; src++;
            b = REG8(src);
            REG8(dst) = b;
            if (b == 0x81)
                break;                          /* the H'81 is not counted */
        }
        dst++; src++; at++;
    }
    if (at >= limit) {                          /* H'20C920 / H'20C9C2 */
        REG8(0x000206A4UL) |= 0x04;
        return 0;
    }

    attr = 0x00;                                /* H'20C934 / H'20C9D4 */
    REG8(0x000240B8UL + slot) = attr;
    attr = (u8)(attr | 0x02);
    REG8(0x000240B8UL + slot) = attr;
    attr = (u8)(attr | 0x04);
    REG8(0x000240B8UL + slot) = attr;
    attr = (u8)(attr | 0x80);
    REG8(0x000240B8UL + slot) = attr;

    REG8(0x000206A4UL) = (u8)(REG8(0x000206A4UL) & (u8)~0x20);
    return 1;
}

/* H'20D876.  Run the settings request byte H'0206AE and clear it: 1 scans
 * the card's slots, 2 erases the slot H'0206A9 names, 4 probes the
 * settings flash -- the long H'1234AC programmed at H'DF0000 through the
 * flash driver and read back, H'0206A7 bit 0 saying whether it took --
 * and 8 clears H'13880 bytes of the design buffer and programs those there.
 * Any other value only clears the request. */
void settings_request_run(void)
{
    const u8 req = REG8(0x000206AEUL);

    if (req == 0x01) {
        card_slot_scan();
    } else if (req == 0x02) {
        card_slot_erase(REG8(0x000206A9UL));
    } else if (req == 0x04) {
        volatile u32 probe = 0x001234ACUL;

        flash_load_and_run(0x00DF0000UL, (u32)&probe);
        if (REG32(0x00DF0000UL) == 0x001234ACUL)
            REG8(0x000206A7UL) |= 0x01;
        else
            REG8(0x000206A7UL) &= (u8)~0x01;
    } else if (req == 0x08) {
        u32 i;

        for (i = 0; i < 0x00013880UL; i++)
            REG8(0x00028F48UL + i) = 0;
        flash_load_and_run(0x00DF0000UL, 0x00028F48UL);
    }
    REG8(0x000206AEUL) = 0;
}

/* ---- H'20D2D6: order the card's block table ----------------------------
 *
 * settings_bringup hands over its per-block size table when the scan is
 * done, and this ranks the blocks. There are two tables, one per pass --
 * H'0206F4 with H'18 slots from the block count H'0206A0, ranked into
 * H'0206B8; H'020724 with H'20 slots from H'0206AC, ranked into H'0206D0
 * -- and the slot count in R6L says which. An entry of H'8000 or more, or
 * zero, is no design and is passed over throughout.
 *
 * Three passes. The largest size is found and one added. Then every later
 * slot that repeats an earlier slot's size is given that running value
 * instead, so sizes are unique, and H'0206A4 bit 1 records that it
 * happened -- and THE SECOND TABLE'S REPEATS ARE WRITTEN INTO THE FIRST
 * TABLE: both copies of the pass store through H'0206F4, so for the
 * H'020724 table a repeat at slot l lands at H'0206F4 + 2l, which for
 * l >= H'18 is inside H'020724 itself, two slots down from where it was
 * meant. Reproduced; it is what the machine does. Then, for each design
 * counted at H'0206A3, the smallest size still above the last one taken is
 * found and its slot number written to the rank table -- less one when the
 * slot before it held H'8000 (a page boundary marker), the byte R1L that
 * each slot's test leaves behind for the next. */
static void block_table_rank(u32 table, u8 first, u8 slots, u32 order)
{
    u16 max = 0, last = 0, pick;
    u8 h, l, k, after_marker = 0;

    for (h = first; h < slots; h++) {
        const u16 v = REG16(table + (u32)h * 2);

        if (v < 0x8000 && v != 0 && v > max)
            max = v;
    }
    max++;
    for (h = first; h < slots; h++)
        for (l = first; l < slots; l++) {
            if (l <= h)
                continue;
            if (REG16(table + (u32)h * 2) < 0x8000 && REG16(table + (u32)h * 2) != 0
                && REG16(table + (u32)l * 2) < 0x8000 && REG16(table + (u32)l * 2) != 0
                && REG16(table + (u32)l * 2) == REG16(table + (u32)h * 2)) {
                REG8(0x000206A4UL) |= 0x02;
                REG16(0x000206F4UL + (u32)l * 2) = max;     /* both passes: the FIRST table */
                max++;
            }
        }
    for (l = 0; l < slots; l++)
        REG8(order + l) = 0;
    for (k = 0; k < REG8(0x000206A3UL); k++) {
        pick = 0x8000;
        for (h = first; h < slots; h++) {
            const u16 v = REG16(table + (u32)h * 2);

            if (v < 0x8000 && v != 0 && v < pick && v > last) {
                pick = v;
                REG8(order + k) = (u8)(h - after_marker);
            }
            after_marker = (REG16(table + (u32)h * 2) == 0x8000) ? 1 : 0;
        }
        last = pick;
    }
}

void block_table_order(u8 slots)
{
    if (slots == 0x18)
        block_table_rank(0x000206F4UL, REG8(0x000206A0UL), 0x18, 0x000206B8UL);
    else if (slots == 0x20)
        block_table_rank(0x00020724UL, REG8(0x000206ACUL), 0x20, 0x000206D0UL);
}
