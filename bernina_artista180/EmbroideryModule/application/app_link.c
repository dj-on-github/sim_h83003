/* The link-session command processor and the helpers it leans on.
 *
 * H'20A934 is one of main_dispatch's arms: it takes a command from the host
 * link and drives the card and design machinery in two stages -- a
 * validation pass that checks the command against the session state, then an
 * execution pass that carries it out. It was taken apart from the bottom up,
 * its helpers first and the dispatcher (link_command) last; the whole
 * subtree is C now, and drives nothing native.
 *
 * THE FINALISE TRIO
 * H'2020C4, H'202152 and H'2021E4 run one after another when a transfer
 * finishes, to put the card-work RAM back to a clean slate. They take no
 * arguments and write fixed values, so each is a straight transcription and
 * the comparison is the block of memory it leaves behind.
 */
#include "app_native.h"

/* H'2020C4 -- reset item 0's record metadata. Item H'020422 is forced to 0
 * and the per-item tables at H'0201DC.. are set to their defaults; when the
 * pending command is H'08 the item is also marked type 2. */
void record_reset(void)
{
    unsigned i;

    REG8(0x00020422UL) = 0;                     /* item 0, and every index
                                                 * below is item 0 * 0x12 */
    REG8(0x000201DCUL) = 0x01;
    REG8(0x000201DDUL) = 0x00;
    REG8(0x000201DEUL) = 0xFF;
    if (REG8(0x00FFFEECUL) == 0x08)
        REG8(0x000201DFUL) = 0x02;
    for (i = 0; i < 0x0C; i++)
        REG8(0x000201E2UL + i) = 0x00;
}

/* H'202152 -- clear the card slot's design buffers. The slot number is the
 * current item's H'0201DC byte; H'024080 is armed, the slot's entry there
 * and in H'0240B8 are set, and two run-length tables are cleared. */
void card_bufs_clear(void)
{
    unsigned i;
    u32 slot;

    REG8(0x00024080UL) = 0x01;
    slot = REG8(0x000201DCUL + item_base());
    REG8(0x00024080UL + slot) = 0x00;
    slot = REG8(0x000201DCUL + item_base());
    REG8(0x000240B8UL + slot) = 0x84;
    for (i = 0; i < 0x0A; i++)
        REG8(0x00024455UL + i) = 0x00;
    for (i = 0; i < 0x20; i++)
        REG8(0x00024460UL + i) = 0x00;
}

/* H'2021E4 -- lay down the card transfer header and clear its three
 * twenty-eight-byte tables. */
void card_header_init(void)
{
    unsigned i;

    REG8(0x00024480UL) = 0x01;
    REG8(0x00024481UL) = 0x00;
    REG8(0x00024482UL) = 0x09;
    REG8(0x00024483UL) = 0x3E;
    REG8(0x00024484UL) = 0xFF;
    REG8(0x00024485UL) = 0x00;
    for (i = 0; i < 0x1C; i++) {
        REG8(0x00024486UL + i) = 0x00;
        REG8(0x000244A2UL + i) = 0x00;
        REG8(0x000244BEUL + i) = 0x00;
    }
}

/* THE SESSION-SLOT LAYER
 * Five routines that read a design slot's record off the card stream and
 * check it over. They stand on the stream and card leaves that are C
 * already (dma_move, pointer_ok, stream_seek, stream_sync_mode,
 * stream_read_block, region_clear, card_defaults), so each is an ordinary
 * transcription. H'20A934's slot helpers stand on these in turn.
 */

/* H'2191F4 -- clear the region and reload the card defaults, 1 on success. */
u16 region_defaults(void)
{
    if (region_clear() == 1 && card_defaults() != 0)
        return 1;
    return 0;
}

/* H'217E78 -- copy slot `idx`'s 64-byte record into the work buffer at
 * H'020D04 and answer whether its pointer checks out. The record sits at
 * `idx * 64` past the slot base H'0208EE plus the card window H'021CB4. */
u16 slot_load_valid(u16 idx)
{
    const u32 src = (u32)(s32)(s16)(u16)(idx << 6)
                    + REG32(0x000208EEUL) + REG32(0x00021CB4UL);

    dma_move(src, 0x00020D04UL, 0x40);
    return pointer_ok(REG32(0x00020D06UL));
}

/* H'218968 -- read one or two stitch blocks off the stream into the buffer
 * at H'028F48, guarding against overrun past H'023B90. `mode` says which
 * block(s); H'028F44 records how far the read reached. */
u16 stream_load(u16 mode)
{
    if (mode == 1) {
        if ((u32)(0x00023B90UL - REG32(0x00028F40UL)) < REG32(0x00020D1AUL))
            return 0;
        if (stream_read_block(0x00028F48UL + REG32(0x00028F40UL),
                              REG32(0x00020D1AUL), REG32(0x00021B96UL)) == 0)
            return 0;
        REG32(0x00028F44UL) = REG32(0x00020D1AUL);
    }
    if (mode == 2) {
        if ((u32)(0x00023B90UL - REG32(0x00028F40UL)) < REG32(0x00020D1EUL))
            return 0;
        if (stream_read_block(0x00028F48UL + REG32(0x00028F40UL),
                              REG32(0x00020D1EUL), REG32(0x00021B9AUL)) == 0)
            return 0;
        REG32(0x00028F44UL) = REG32(0x00020D1EUL);
    }
    return 1;
}

/* H'218D12 -- read the slot header off the stream, copy its fields into the
 * card tables, and expand its packed body into H'02452E. The body length
 * comes from the width-by-height product, scaled by the H'020D48 mode. */
u16 slot_header_load(u16 idx)
{
    const u32 e2 = (u32)(s32)(s16)(u16)(idx * 3);
    u32 wh, count, i;
    u8  m;

    /* stream_sync_mode rewrites the H'020D4x header bytes, so width, height
     * and mode are read only after it, the way the original does. */
    stream_seek(REG32(0x00021B8AUL));
    stream_sync_mode(0);
    REG8(0x00020D42UL) = 0xFF;
    REG8(0x00024482UL) = REG8(0x00020D46UL);
    REG8(0x00024483UL) = REG8(0x00020D47UL);
    REG8(0x00024481UL) = REG8(0x00020D48UL);
    REG8(0x000244DAUL + e2) = REG8(0x00020D43UL);
    REG8(0x000244DBUL + e2) = REG8(0x00020D44UL);
    REG8(0x000244DCUL + e2) = REG8(0x00020D45UL);

    wh = (u32)REG8(0x00020D46UL) * REG8(0x00020D47UL);
    m  = REG8(0x00020D48UL);
    if (m == 0x00)      count = wh;
    else if (m == 0x10) count = wh << 1;
    else if (m == 0x20) count = wh * 0x0C;
    else                count = 0;  /* the original leaves it unset; unreached */

    for (i = 0; i != count; i++)
        REG8(0x0002452EUL + i) = REG8(0x00020D49UL + i);
    return 1;
}

/* H'2180A8 -- copy the slot's pointer block for `mode` into H'021B8A and
 * check every pointer in it (and two conditional ones) is valid. */
u16 slot_pointers_check(u16 mode)
{
    if (mode == 0)
        dma_move(REG32(0x00020D06UL) + REG32(0x00021CB4UL), 0x00021B8AUL, 0x14);
    else if (mode == 1)
        dma_move(REG32(0x00020D0AUL) + REG32(0x00021CB4UL), 0x00021B8AUL, 0x14);
    else if (mode == 2)
        dma_move(REG32(0x00020D0EUL) + REG32(0x00021CB4UL), 0x00021B8AUL, 0x14);

    if (pointer_ok(REG32(0x00021B8AUL)) == 0) return 0;
    if (pointer_ok(REG32(0x00021B8EUL)) == 0) return 0;
    if (pointer_ok(REG32(0x00021B92UL)) == 0) return 0;
    if (REG8(0x00020D14UL) != 0 && pointer_ok(REG32(0x00021B96UL)) == 0) return 0;
    if (REG8(0x00020D13UL) != 0 && pointer_ok(REG32(0x00021B9AUL)) == 0) return 0;
    return 1;
}

/* THE SLOT-COMMAND HANDLERS
 * A family of H'20A934 arms that prepare one design slot for work. Each
 * takes the slot's one-based number in the first argument and a mode word
 * in the second; each turns the number into a zero-based index, checks it
 * against the live design count, and folds in the card window's slot stride
 * (H'021CC0 records of H'1B bytes) to reach the record. From there they
 * differ only in what they load. They share the H'218D12/H'218968 stream
 * helpers and the H'217E78/H'2180A8 record helpers, all C already.
 */

/* H'21921A -- the live design count, the byte at H'0208EC widened to a
 * word. The slot handlers measure their index against it. */
u16 design_count(void)
{
    return REG8(0x000208ECUL);
}

/* the shared index: slot number `arg` is one-based, and the record sits
 * `count-of-records * H'1B` past the window's slot base. Returns 0xFFFF-wide
 * nonsense for arg 0, exactly as the original's DEC leaves it. */
static u16 slot_index(u16 arg)
{
    u16 idx = arg - 1;
    return (u16)(idx + (u16)(REG16(0x00021CC0UL) * 0x1B));
}

/* H'219844 -- load the slot's record, validate its pointer block, and read
 * its header into table entry 0. The three loads' answers are not tested:
 * the handler always reports 1 once the index is in range. */
u16 slot_load_header(u16 arg, u16 mode)
{
    const u16 idx = (u16)(arg - 1);

    if (!((s16)design_count() > (s16)idx))
        return 0;
    (void)slot_load_valid(slot_index(arg));
    (void)slot_pointers_check(mode);
    (void)slot_header_load(0);
    return 1;
}

/* H'2198D0 -- load the slot's record and, when the H'020D14/H'020D13 flags
 * ask for it, read the matching stitch block off the stream. The pointer
 * block is checked in mode 0; the second argument is not read. Answers the
 * stream read's result, or 1 when no block is wanted. */
u16 slot_load_stream(u16 arg, u16 mode)
{
    const u16 idx = (u16)(arg - 1);

    (void)mode;
    if (!((s16)design_count() > (s16)idx))
        return 0;
    (void)slot_load_valid(slot_index(arg));
    (void)slot_pointers_check(0);
    if (REG8(0x00020D14UL) == 0x01)
        return stream_load(1);
    if (REG8(0x00020D13UL) == 0x01)
        return stream_load(2);
    return 1;
}

/* H'219712 -- may the loaded slot be run? No if nothing is selected
 * (H'021CCA is zero) or the region is mid-change (H'021DD6 is 1 or 2);
 * yes otherwise. */
u16 slot_run_ok(void)
{
    u16 region;

    if (REG16(0x00021CCAUL) == 0)
        return 0;
    region = REG16(0x00021DD6UL);
    if (region == 0)
        return 1;
    if (region == 2)
        return 0;
    if (region == 1)
        return 0;
    return 1;
}

/* H'218846 -- expand the slot's design blocks into the H'04D2D0 image.
 * The stream is seeked to the slot's first pointer (H'021B8A) and synced to
 * a kind-0 record; then, for each of the H'020D05 + 1 blocks, the next
 * kind-0 record's byte dimensions at H'020D46/47 give a length by the
 * block kind at H'020D48 -- their product for kind 0, doubled for H'10,
 * twelve times for H'20 -- and that many bytes from H'020D49 are appended
 * to the image. The length is the product's low word, sign-extended, and
 * the append offset is checked against H'11940 before each byte, both as
 * the original does them: a product past H'7FFF is a negative length whose
 * copy runs to the H'8000th byte and fails the bound there. Any other kind,
 * a failed seek or an overrun answers 0; the full expansion answers 1. */
u16 design_blocks_expand(void)
{
    u32 out = 0;
    u16 i;

    if (stream_seek(REG32(0x00021B8AUL)) == 0)
        return 0;
    (void)stream_sync_mode(0);
    for (i = 0; i != (u16)(REG8(0x00020D05UL) + 1); i++) {
        u16 prod;
        s32 len;
        u16 k;

        (void)stream_sync_mode(0);
        prod = (u16)((u16)REG8(0x00020D46UL) * (u16)REG8(0x00020D47UL));
        switch (REG8(0x00020D48UL)) {
        case 0x00: len = (s32)(s16)prod;                       break;
        case 0x10: len = (s32)(s16)(u16)(prod << 1);           break;
        case 0x20: len = (s32)(s16)(u16)(prod * 0x000C);       break;
        default:   return 0;
        }
        for (k = 0; (s32)(s16)k != len; k++) {
            const u32 off = (u32)((s32)(s16)k);

            if (off + out >= 0x00011940UL)
                return 0;
            REG8(0x0004D2D0UL + out + off) = REG8(0x00020D49UL + off);
        }
        out += (u32)len;
    }
    return 1;
}

/* H'219354 -- may this slot be sewn? The range, record and pointer checks
 * of the slot-open arms (the mode-0 pointer source), then -- only for a
 * record with H'020D12 bit 3 -- the design expanded into the image, whose
 * answer is the answer. A record without the bit answers 0. */
u16 slot_sew_check(u16 arg)
{
    const u16 idx = (u16)(arg - 1);

    if (!((s16)design_count() > (s16)idx))
        return 0;
    if (slot_load_valid(slot_index(arg)) == 0)
        return 0;
    if (slot_pointers_check(0) == 0)
        return 0;
    if ((REG8(0x00020D12UL) & 0x08) != 0)
        return design_blocks_expand();
    return 0;
}

/* H'2181E4 -- pull the slot's design out of the stream into a buffer.
 * The stream is positioned at the slot's data pointer (H'021B92; the seek's
 * answer is not looked at), then copied byte by byte until the H'80 H'81
 * terminator lands on an even length, which is the design's length in
 * bytes, terminator included. An odd-length 80 81 is a coincidence inside
 * a word and is passed over. More than H'23A50 bytes without one answers 0
 * -- and the buffer has by then been filled that far, as the original
 * does. */
u32 design_pull(u32 dst)
{
    u32 count = 0;
    u8 prev = 0, cur = 0;

    (void)stream_seek(REG32(0x00021B92UL));
    for (;;) {
        prev = cur;
        cur = stream_get();
        REG8(dst) = cur;
        dst++;
        count++;
        if (count > 0x00023A50UL)
            return 0;
        if (prev == 0x80 && cur == 0x81 && (count & 1) == 0)
            return count;
    }
}

/* H'218944 -- bring the design into the H'028F48 buffer, record its length
 * at H'028F40, and answer whether there was one. */
u16 design_fetch(void)
{
    const u32 n = design_pull(0x00028F48UL);

    REG32(0x00028F40UL) = n;
    return n != 0 ? 1 : 0;
}

/* H'21845A -- the design's CRC-16 over its bytes less the two-byte
 * terminator (the length's low word at H'028F42), stored at H'021EEA and
 * compared with the header's value at H'021EE2. The sibling of
 * pos_reached_target, which does the same for the length itself. */
u16 design_crc_ok(void)
{
    const u16 crc = crc16((const u8 *)0x00028F48UL,
                          (u16)(REG16(0x00028F42UL) - 2));

    REG16(0x00021EEAUL) = crc;
    return crc == REG16(0x00021EE2UL) ? 1 : 0;
}

/* H'21849A -- the H'020D12 bit-3 counterpart of design_crc_ok: one H'FC
 * byte page of the stream, from the slot's data pointer, is read into
 * H'021CCE and its CRC-16 checked the same way. A failed read answers 0
 * without touching H'021EEA. */
u16 page_crc_ok(void)
{
    u16 crc;

    if (stream_read_block(0x00021CCEUL, 0xFC, REG32(0x00021B92UL)) == 0)
        return 0;
    crc = crc16((const u8 *)0x00021CCEUL, 0xFC);
    REG16(0x00021EEAUL) = crc;
    return crc == REG16(0x00021EE2UL) ? 1 : 0;
}

/* H'219746 -- the fullest slot-open arm. It loads and checks the record
 * the way its siblings do, then -- if the slot may be run -- walks the
 * card leaves to bring the design in, clearing the H'021CC8 status word at
 * each leaf that fails and, when any did, stamping the H'028F48 buffer with
 * the H'80 H'81 "not ready" marker. Every leaf is C now; its own answer is
 * 1 once the record is in range and valid. */
u16 slot_cmd_open(u16 arg, u16 mode)
{
    const u16 idx = (u16)(arg - 1);

    if (!((s16)design_count() > (s16)idx))
        return 0;
    if (slot_load_valid(slot_index(arg)) == 0)
        return 0;
    if (slot_pointers_check(mode) == 0)
        return 0;
    if (descriptor_flush() == 0)              /* H'218284 */
        return 0;
    if (design_fetch() == 0)                  /* H'218944 */
        return 0;
    region_slots_swap();                          /* H'21CCAE */
    if (slot_run_ok() == 1) {
        palette_apply();                      /* H'218398 */
        if (palette_changed() == 0)           /* H'21856C */
            REG16(0x00021CC8UL) = 0;
        if ((REG8(0x00020D12UL) & 0x08) != 0) {
            if (span_reached_target() == 0)       /* H'218500 */
                REG16(0x00021CC8UL) = 0;
            if (page_crc_ok() == 0)           /* H'21849A */
                REG16(0x00021CC8UL) = 0;
        } else {
            if (pos_reached_target() == 0)       /* H'218548 */
                REG16(0x00021CC8UL) = 0;
            if (design_crc_ok() == 0)         /* H'21845A */
                REG16(0x00021CC8UL) = 0;
        }
        palette_reset();                      /* H'2183F4 */
        if (REG16(0x00021CC8UL) == 0) {
            REG8(0x00028F48UL) = 0x80;
            REG8(0x00028F49UL) = 0x81;
        }
    }
    region_slots_swap();                          /* H'21CCAE */
    return 1;
}

/* H'2181C2 -- seek the stream to the slot's data pointer, the long at
 * H'021B92 slot_pointers_check filled. A one-line wrapper over stream_seek,
 * which is C, so it comes across too. */
u16 stream_seek_ptr(void)
{
    return stream_seek(REG32(0x00021B92UL));
}

/* H'219888 -- load the slot's record, check its pointer block, and position
 * the stream at the design's data. Like its siblings the three answers are
 * not tested; the arm reports 1 once the index is in range. */
u16 slot_load_seek(u16 arg, u16 mode)
{
    const u16 idx = (u16)(arg - 1);

    if (!((s16)design_count() > (s16)idx))
        return 0;
    (void)slot_load_valid(slot_index(arg));
    (void)slot_pointers_check(mode);
    (void)stream_seek_ptr();
    return 1;
}

/* THE ALIAS ARMS
 * Three of H'20A934's arms are one line each -- a single leaf, already C,
 * reached and its answer returned. They come across as one-line wrappers.
 */

/* H'2181DE -- the next stream byte. */
u8 stream_pop(void)
{
    return stream_get();
}

/* H'2198CA -- the same, one call further out. */
u8 stream_pop_arm(void)
{
    return stream_pop();
}

/* H'219994 -- reload the card defaults. */
u16 region_defaults_arm(void)
{
    return region_defaults();
}

/* H'21993E -- remove a slot. With something selected (H'021CCA) over a live
 * region (H'021DD6), and the one-based slot number in range, it loads the
 * record, frees the design's hoop chain, and shifts the slots below it down.
 * The index is the bare number minus one -- no window stride, unlike the
 * load arms. */
u16 slot_cmd_remove(u16 arg)
{
    const u16 idx = (u16)(arg - 1);

    if (REG16(0x00021CCAUL) == 0)
        return 0;
    if (REG16(0x00021DD6UL) == 0)
        return 0;
    if (!((s16)design_count() > (s16)idx))
        return 0;
    if (slot_load_valid(idx) == 0)
        return 0;
    (void)hoop_chain_free(REG32(0x00020D06UL));
    (void)slots_shift_down(idx);
    return 1;
}

/* H'20D006 -- copy the item's design off the card into the stitch buffer.
 * The scan/copy body is the same for either card window, so it is factored
 * out: `table` is the page table (H'0206CF or H'0206B7) and `window` the
 * card base (H'C00000 or H'280000). The item's position across the card
 * (index `e0`) picks a page byte from the table; that page is scanned for
 * the H'80 H'81 that ends the design before this one, and the design that
 * follows is copied -- up to H'22E bytes, terminator included -- into
 * H'02452E, after which the card work buffers are armed. */
static u16 card_extract(u8 slot, s16 e0, u32 table, u32 window)
{
    const u32 limit = REG32(0x00020768UL);
    const u32 page = REG8(table + (u32)(s32)e0);
    u32 src = window + ((u32)page << 16) + 4;
    u32 dst = 0x0002452EUL;
    u32 i = 0;

    while (i < limit) {                     /* find the design boundary */
        if (REG8(src) == 0x80) {
            i++; src++;
            if (REG8(src) == 0x81) { i++; src++; break; }
            i++; src++;
        } else {
            i++; src++;
        }
    }
    if (i >= limit) {                       /* no boundary within the limit */
        REG8(0x000206A4UL) |= 0x04;
        return 0;
    }
    for (i = 0; i < 0x0000022EUL; ) {        /* copy the design that follows */
        u8 b = REG8(src);
        REG8(dst) = b;
        if (b == 0x80) {
            i++; dst++; src++;
            b = REG8(src);
            REG8(dst) = b;
            if (b == 0x81) break;
            i++; dst++; src++;
        } else {
            i++; dst++; src++;
        }
    }
    REG8(0x000240B8UL + slot) = 0x00;       /* arm the slot's work buffer */
    REG8(0x000240B8UL + slot) = 0x02;
    REG8(0x000240B8UL + slot) = 0x06;
    REG8(0x000240B8UL + slot) = 0x86;
    REG8(0x00024482UL) = 0x09;
    REG8(0x00024483UL) = 0x3E;
    REG8(0x00024481UL) = 0x00;
    REG8(0x000206A4UL) &= (u8)~0x20;
    return 1;
}

u16 card_design_extract(u8 slot)
{
    u16 pos;
    s16 e0;

    card_pass_gate(0x09);                        /* H'20B56C */
    REG8(0x000206A4UL) |= 0x20;
    if (!(REG8(0x00FFFED9UL) & 0x02)) {
        REG8(0x000206A4UL) |= 0x10;
        return 0;
    }
    if (REG8(0x0002445FUL) != 0)                 return 0;
    if (REG8(0x000201DFUL + item_base()) != 0)   return 0;
    if (REG8(0x000206A3UL) == 0)                 return 0;

    pos = (u16)(REG16(0x00021CC0UL) * 0x1B + slot);
    REG8(0x000206ADUL) = (u8)pos;
    if ((s16)(u16)(u8)(REG8(0x000206A2UL) + REG8(0x000206A3UL)) < (s16)pos) {
        REG8(0x000206A4UL) |= 0x20;
        return 0;
    }
    e0 = (s16)(u16)(pos - REG8(0x000206A2UL));
    if (e0 <= 0) {
        REG8(0x000206A4UL) |= 0x20;
        return 0;
    }
    if ((s16)(u16)REG8(0x000206A3UL) < e0) {
        REG8(0x000206A4UL) |= 0x20;
        return 0;
    }

    if (REG8(0x000206A7UL) & 0x01)
        return card_extract(slot, e0, 0x000206CFUL, 0x00C00000UL);
    return card_extract(slot, e0, 0x000206B7UL, 0x00280000UL);
}

/* THE DISPATCHER ITSELF -- H'20A934
 *
 * One of main_dispatch's arms, run once per tick. It is a state machine over
 * a host-link command: on the tick a command arrives (H'FFFED0 bit 0 set) it
 * reads the code out of H'FFFED1's top five bits into H'FFFEEC, sets the
 * phase H'FFFEE8 to 2, and VALIDATES the command against the session state --
 * each validation arm either records an error code in H'FFFED0 and drops the
 * command (H'FFFEEC := 0) or clears the busy bit to let it run. Every later
 * tick finds bit 0 clear and falls straight through to the pivot, where the
 * command in H'FFFEEC is EXECUTED one phase-step at a time until it finishes.
 * Two dispatch tables -- validation and execution -- map the ten command
 * codes onto the handlers below; the codes repeat, so several share a handler.
 *
 * The H'FFFED0 flags, as a word: bit 0 the busy/new bit, bit 1 the
 * step-complete bit, bit 2 the error-present flag, bits 4..7 (high byte 4..7,
 * i.e. word bits 12..15) an error code, and high-byte bits 0..3 (word bits
 * 8..11) the per-step gates the execution phase walks.
 */

/* record error code `errbit` (a H'FFFED0 word mask) and drop the command */
static void link_reject(u16 errbit)
{
    REG16(0x00FFFED0UL) |= (u16)(errbit | 0x0004);
    REG8(0x00FFFEECUL) = 0;
}

/* validation passed: clear the busy bit so the command may execute */
static void link_accept(void)
{
    REG16(0x00FFFED0UL) &= (u16)~0x0001;
}

/* --- the four validation arms --- */

/* H'20AA4C -- load/select (codes 08, 50, A0): nothing to check. */
static void validate_load(void)
{
    link_accept();
}

/* H'20AA5E -- write (code 10). */
static void validate_write(void)
{
    if (REG8(0x000206A7UL) & 0x04) {
        if (!(REG8(0x000206A6UL) & 0x04)) { link_reject(0x4000); return; }
        if (REG8(0x000206A3UL) >= 0x0F)   { link_reject(0x8000); return; }
        if ((s16)(u16)(REG8(0x000206A1UL) + 0xFFFD)
                < (s16)(u16)REG8(0x000206ABUL)) { link_reject(0x8000); return; }
        link_accept();
    } else {
        if (!(REG8(0x00FFFED9UL) & 0x01))        { link_reject(0x1000); return; }
        if ((REG8(0x00FFFEDBUL) & 0xE0) != 0x40) { link_reject(0x4000); return; }
        if (!(REG8(0x00FFFEDBUL) & 0x04))        { link_reject(0x8000); return; }
        if ((s16)design_count() >= 0x0F)         { link_reject(0x8000); return; }
        link_accept();
    }
}

/* H'20ABA8 -- slot ops (codes 20, 30, 60, C0). */
static void validate_slot(void)
{
    if (REG8(0x000206A7UL) & 0x04) {
        if (!(REG8(0x000206A6UL) & 0x04)) { link_reject(0x4000); return; }
        if ((u16)(REG8(0x000206A2UL) + REG8(0x000206A3UL)) == 0) {
            link_reject(0x1000); return;
        }
        link_accept();
    } else {
        if (!(REG8(0x00FFFED9UL) & 0x01)) { link_reject(0x1000); return; }
        if (!(REG8(0x00FFFEDBUL) & 0x02)) { link_reject(0x2000); return; }
        link_accept();
    }
}

/* H'20AC78 -- erase (codes 40, 80). */
static void validate_erase(void)
{
    if (REG8(0x000206A7UL) & 0x04) {
        if (!(REG8(0x000206A6UL) & 0x04)) { link_reject(0x4000); return; }
        if (REG8(0x000206A3UL) == 0)      { link_reject(0x1000); return; }
        link_accept();
    } else {
        if (!(REG8(0x00FFFED9UL) & 0x01))        { link_reject(0x1000); return; }
        if ((REG8(0x00FFFEDBUL) & 0xE0) != 0x40) { link_reject(0x4000); return; }
        if (!(REG8(0x00FFFEDBUL) & 0x04))        { link_reject(0x4000); return; }
        link_accept();
    }
}

/* --- the execution arms, and the pieces they share --- */

static void finalise_trio(void)
{
    record_reset();
    card_bufs_clear();
    card_header_init();
}

/* one step done: raise the step-complete bit and advance the phase */
static void link_step_done(void)
{
    REG16(0x00FFFED0UL) |= 0x0002;
    REG8(0x00FFFEE8UL)++;
}

/* the current item's slot number and its H'0201DD flag byte */
static void slot_open_trio(void)
{
    slot_cmd_open(REG8(0x000201DCUL + item_base()),
                  REG8(0x000201DDUL + item_base()));
    slot_load_stream(REG8(0x000201DCUL + item_base()),
                     REG8(0x000201DDUL + item_base()));
    slot_load_header(REG8(0x000201DCUL + item_base()),
                     REG8(0x000201DDUL + item_base()));
}

/* H'20ADEC -- code 08: one step, the finalise trio, then arm the panel. */
static void exec_load(void)
{
    if (REG8(0x00FFFEE8UL) == 0x02) {
        finalise_trio();
        REG16(0x00FFFED0UL) |= 0x0002;
        REG8(0x00FFFEE8UL)++;
        REG8(0x00FFFEDAUL) = 0x01;
        REG8(0x00FFFDB5UL) = 0x00;
    }
}

/* H'20AE36 -- code 10: finalise, then (next tick, if the gate is up) store
 * the design and flag failure. */
static void exec_write(void)
{
    const u8 ph = REG8(0x00FFFEE8UL);

    if (ph == 0x02) {
        finalise_trio();
        link_step_done();
    } else if (ph == 0x03) {
        const u16 f = REG16(0x00FFFED0UL);
        if ((f & 0x0001) && (f & 0x0200)) {
            u16 ok;
            REG16(0x00FFFED0UL) &= (u16)~(0x0001 | 0x0200);
            REG8(0x00FFFDB6UL) = 0x01;
            REG8(0x00FFFDB5UL) = 0x01;
            if (REG8(0x000206A7UL) & 0x04) ok = card_design_store();
            else                           ok = design_prepare_sew();
            if (ok == 0)
                REG16(0x00FFFED0UL) |= 0x8004;
            link_step_done();
        }
    }
}

/* H'20AEE6 -- code 20: the fullest arm. Phase 2 closes the session; phase 3,
 * once its gate is up, rebases the item onto the right card page and either
 * loads a stored design or opens the slot's design from the card. */
static void exec_slot_open(void)
{
    const u8 ph = REG8(0x00FFFEE8UL);

    if (ph == 0x02) {
        finalise_trio();
        REG8(0x00FFFDB6UL) = 0x01;
        REG8(0x00FFFDB5UL) = 0x01;
        (void)session_close(0);
        if (!(REG8(0x000206A7UL) & 0x04)) {
            if (REG8(0x00020873UL) == 0 && REG8(0x00024080UL) > 0x1B)
                REG8(0x00024080UL) = 0x1B;
        }
        link_step_done();
    } else if (ph == 0x03) {
        const u16 f = REG16(0x00FFFED0UL);
        if ((f & 0x0001) && (f & 0x0400)) {
            const u8 q = (u8)((u8)(REG8(0x000201DCUL + item_base()) - 1) / 0x1B);
            REG16(0x00FFFED0UL) &= (u16)~(0x0001 | 0x0400);
            if (REG8(0x00020872UL) != q) {
                session_reopen();
                (void)store_word_21CC0(q);
                (void)session_close(0);
                REG8(0x00020872UL) = q;
            }
            if (REG8(0x00020873UL) != 0) {
                while (REG8(0x000201DCUL + item_base()) > 0x1B)
                    REG8(0x000201DCUL + item_base()) =
                        (u8)(REG8(0x000201DCUL + item_base()) - 0x1B);
            }
            if (REG8(0x000206A7UL) & 0x04) {
                if (design_load(REG8(0x000201DCUL + item_base())) != 0) {
                    (void)card_design_extract(REG8(0x000201DCUL + item_base()));
                    design_prepare(0x01, PREPARE_END_MAIN);
                } else {
                    slot_open_trio();
                }
            } else {
                slot_open_trio();
            }
            link_step_done();
        }
    }
}

/* H'20B17C -- code 40: phase 2 closes the session; phase 3 erases the card
 * slot the link named, or removes the item's slot. */
static void exec_erase(void)
{
    const u8 ph = REG8(0x00FFFEE8UL);

    if (ph == 0x02) {
        finalise_trio();
        REG8(0x00FFFDB6UL) = 0x01;
        REG8(0x00FFFDB5UL) = 0x01;
        (void)session_close(0);
        link_step_done();
    } else if (ph == 0x03) {
        const u16 f = REG16(0x00FFFED0UL);
        if ((f & 0x0001) && (f & 0x0800)) {
            REG16(0x00FFFED0UL) &= (u16)~(0x0001 | 0x0800);
            if (REG8(0x000206A7UL) & 0x04) {
                const u8 k = (u8)(REG8(0x000201DCUL + item_base())
                                  - REG8(0x000206A2UL));
                if (REG8(0x000206A7UL) & 0x01)
                    card_slot_erase(REG8(0x000206CFUL + k));
                else
                    card_slot_erase(REG8(0x000206B7UL + k));
            } else {
                (void)slot_cmd_remove(REG8(0x000201DCUL + item_base()));
            }
            link_step_done();
        }
    }
}

/* H'20B27C -- code 80: one step, scan the card or reload the defaults. */
static void exec_scan(void)
{
    if (REG8(0x00FFFEE8UL) == 0x02) {
        REG8(0x00FFFDB6UL) = 0x01;
        if (REG8(0x000206A7UL) & 0x04) card_slot_scan();
        else                           (void)region_defaults_arm();
        REG8(0x00FFFDB5UL) = 0x01;
        link_step_done();
    }
}

/* H'20B2CE -- code 30: reopen the session at page 0. */
static void exec_home(void)
{
    REG8(0x00020873UL) = 0x01;
    if (REG8(0x00FFFEE8UL) == 0x02) {
        REG8(0x00FFFDB6UL) = 0x01;
        session_reopen();
        (void)store_word_21CC0(0);
        (void)session_close(0);
        REG8(0x00020872UL) = 0x00;
        link_step_done();
    }
}

/* H'20B324 -- code 60: reopen at page 1 when the design overflows a page. */
static void exec_page(void)
{
    REG8(0x00020873UL) = 0x01;
    if (REG8(0x00FFFEE8UL) == 0x02) {
        REG8(0x00FFFDB6UL) = 0x01;
        session_reopen();
        if ((s16)design_count() > 0x1B) {
            (void)store_word_21CC0(0x0001);
            REG8(0x00020872UL) = 0x01;
        } else {
            (void)store_word_21CC0(0x0000);
            REG8(0x00020872UL) = 0x00;
        }
        (void)session_close(0);
        link_step_done();
    }
}

/* H'20B396 -- code C0: reopen at the page the item's H'0201E1 byte names. */
static void exec_seek(void)
{
    REG8(0x00020873UL) = 0x01;
    if (REG8(0x00FFFEE8UL) == 0x02) {
        REG8(0x00FFFDB6UL) = 0x01;
        session_reopen();
        (void)store_word_21CC0(REG8(0x000201E1UL + item_base()));
        REG8(0x00020872UL) = REG8(0x000201E1UL + item_base());
        (void)session_close(0);
        link_step_done();
    }
}

/* H'20B414 -- code 50: mark the item local and refresh the panel. */
static void exec_local(void)
{
    REG8(0x00020873UL) = 0x01;
    if (REG8(0x00FFFEE8UL) == 0x02) {
        REG8(0x00FFFDB6UL) = 0x01;
        REG8(0x000206A7UL) &= (u8)~0x04;
        REG8(0x000201DFUL + item_base()) = 0x01;
        REG8(0x00020000UL) = 0x01;
        (void)panel_state_update();
        (void)session_close(0);
        link_step_done();
    }
}

/* H'20B480 -- code A0: mark the item card-bound and refresh the panel. */
static void exec_card(void)
{
    REG8(0x00020873UL) = 0x01;
    if (REG8(0x00FFFEE8UL) == 0x02) {
        REG8(0x00FFFDB6UL) = 0x01;
        REG8(0x000206A7UL) |= 0x04;
        REG8(0x000201DFUL + item_base()) = 0x00;
        REG8(0x00020000UL) = 0x00;
        (void)panel_state_update();
        (void)session_close(0);
        link_step_done();
    }
}

/* H'20A934 -- the arm itself. */
void link_command(void)
{
    u16 f;

    REG8(0x00020774UL) = REG8(0x00020872UL);
    REG8(0x00020775UL) = REG8(0x00020873UL);

    f = REG16(0x00FFFED0UL);
    if ((f & 0x0001) && (f & 0x00F8)) {         /* a fresh command this tick */
        REG8(0x00FFFEECUL) = (u8)(REG8(0x00FFFED1UL) & 0xF8);
        REG8(0x00FFFEE8UL) = 0x02;
        f = REG16(0x00FFFED0UL);
        f = (u16)(f & 0xFF07);
        f = (u16)(f & 0x0FFB);
        REG16(0x00FFFED0UL) = f;
        REG32(0x00FFFD64UL) = 0;
        if (REG8(0x00020872UL) > 0x01)
            REG8(0x00020872UL) = 0x00;
        if (REG8(0x00FFFEDBUL) & 0x04) {
            if ((s16)design_count() >= 0x0F) REG8(0x00FFFEDBUL) &= (u8)~0x08;
            else                             REG8(0x00FFFEDBUL) |= 0x08;
        }
        switch (REG8(0x00FFFEECUL)) {
        case 0x08: case 0x50: case 0xA0: validate_load();  break;
        case 0x10:                       validate_write(); break;
        case 0x20: case 0x30:
        case 0x60: case 0xC0:            validate_slot();  break;
        case 0x40: case 0x80:            validate_erase(); break;
        default:                         goto pivot;
        }
    }

pivot:                                          /* H'20AD5A */
    f = REG16(0x00FFFED0UL);
    if ((f & 0x0001) && (f & 0x0100)) {         /* busy over an error: abort */
        REG8(0x00FFFEE8UL) = 0xFF;
        REG8(0x00FFFEECUL) = 0x00;
        REG16(0x00FFFED0UL) &= (u16)~0x0001;
        return;
    }
    switch (REG8(0x00FFFEECUL)) {               /* H'20ADBA execution table */
    case 0x08: exec_load();      break;
    case 0x10: exec_write();     break;
    case 0x20: exec_slot_open(); break;
    case 0x30: exec_home();      break;
    case 0x40: exec_erase();     break;
    case 0x50: exec_local();     break;
    case 0x60: exec_page();      break;
    case 0x80: exec_scan();      break;
    case 0xA0: exec_card();      break;
    case 0xC0: exec_seek();      break;
    default:                     break;         /* 0 or unknown: nothing */
    }
}

/* ---- The colour-sequence slot opener and its three helpers -----------
 * H'219540 is the arm colour_sequence_apply runs once per colour: the
 * slot-open checks, then one colour block of the design appended to the
 * working design at H'03C7C8 through H'218E20 / H'2182AA, with a marker
 * pair ahead of it from H'2187E0. */

/* H'2182AA -- copy one colour block of the slot's design out of the stream
 * to `dst`, and answer its length in bytes. The stream is seeked to the
 * slot's data pointer; a failed seek answers 0. `skip` blocks are passed
 * over first -- a block ends at an H'80 H'01 or H'80 H'81 pair, and an
 * H'80 with any other second byte drops the pair after it -- and the pair
 * that follows the last skipped block is carried into the copy as its
 * first two bytes (zeros when nothing was skipped). The copy then runs a
 * byte at a time: an H'80 H'82 landing on an odd length is dropped along
 * with the byte before it and the four after; it ends on an H'80 H'01
 * landing on an even length, and two zero bytes are appended. */
u32 design_stream_copy(u32 dst, u16 skip)
{
    u32 len;
    u8 prev = 0, keep0 = 0, keep1 = 0;

    if (stream_seek(REG32(0x00021B92UL)) == 0)
        return 0;
    while (skip != 0) {
        u8 done = 0;

        skip--;
        do {
            u8 b0 = stream_get(), b1 = stream_get();

            if (b0 == 0x80) {
                if (b1 == 0x01 || b1 == 0x81) {
                    done = 1;
                } else {
                    b0 = stream_get();
                    b1 = stream_get();
                }
            }
            prev = b1;
        } while (!done);
        keep0 = stream_get();
        keep1 = stream_get();
    }
    REG8(dst) = keep0;
    REG8(dst + 1) = keep1;
    dst += 2;
    len = 2;
    for (;;) {
        const u8 p = prev;
        const u8 cur = stream_get();

        prev = cur;
        if (p == 0x80 && cur == 0x82 && (len & 1) != 0) {
            (void)stream_get(); (void)stream_get();
            (void)stream_get(); (void)stream_get();
            dst -= 2;
            len -= 2;
        } else {
            REG8(dst) = cur;
        }
        dst++;
        len++;
        if (p == 0x80 && cur == 0x01 && (len & 1) == 0)
            break;
    }
    REG8(dst) = 0;
    REG8(dst + 1) = 0;
    return len + 2;
}

/* H'2187E0 -- put an H'80 H'04 a b marker at the working design's fill
 * position H'021CBC and move it on four. */
void design_put_marker(u8 a, u8 b)
{
    const u32 at = 0x0003C7C8UL + REG32(0x00021CBCUL);

    REG8(at)     = 0x80;
    REG8(at + 1) = 0x04;
    REG8(at + 2) = a;
    REG8(at + 3) = b;
    REG32(0x00021CBCUL) = REG32(0x00021CBCUL) + 4;
}

/* H'218E20 -- append one colour block (after `skip` others) to the working
 * design at its fill position, move the position on by its length, and
 * answer whether anything came. */
u16 design_append(u16 skip)
{
    const u32 len = design_stream_copy(0x0003C7C8UL + REG32(0x00021CBCUL),
                                       skip);

    REG32(0x00021CBCUL) = REG32(0x00021CBCUL) + len;
    return len != 0 ? 1 : 0;
}

/* H'219540 -- open a slot for the colour sequence and append one colour
 * block of it. The range and record checks of the other slot-open arms
 * (the record check's answer is not looked at), the region swapped in,
 * the mode-0 pointers checked; a nonzero H'020D15 replaces the marker's
 * first byte with its complement. Only a record with H'020D12 bit 3 goes
 * on: the same palette and position leaves as slot_cmd_open clear the
 * H'021CC8 status where they fail, an item of kind 0 forces it to 1, and
 * then -- a marker first when either byte is nonzero -- the block is
 * appended if the status is 1, or the working design cut with H'80 H'81
 * if not. The region is swapped back and the answer is 1; a record without
 * the bit swaps back and answers 0; out of range answers 0 at once. */
u16 slot_open_sew(u16 arg, u16 skip, u16 mark_a, u16 mark_b)
{
    const u16 idx = (u16)(arg - 1);
    u8 a = (u8)mark_a;
    const u8 b = (u8)mark_b;

    if (!((s16)design_count() > (s16)idx))
        return 0;
    (void)slot_load_valid(slot_index(arg));
    region_slots_swap();
    (void)slot_pointers_check(0);
    if (REG8(0x00020D15UL) != 0)
        a = (u8)~REG8(0x00020D15UL);
    if ((REG8(0x00020D12UL) & 0x08) != 0) {
        (void)descriptor_flush();
        palette_apply();
        if (palette_changed() == 0)
            REG16(0x00021CC8UL) = 0;
        if (span_reached_target() == 0)
            REG16(0x00021CC8UL) = 0;
        if (page_crc_ok() == 0)
            REG16(0x00021CC8UL) = 0;
        palette_reset();
        if (REG8(0x000201DFUL + item_base()) == 0)
            REG16(0x00021CC8UL) = 1;
    }
    if ((REG8(0x00020D12UL) & 0x08) == 0) {
        region_slots_swap();
        return 0;
    }
    if (a != 0 || b != 0)
        design_put_marker(a, b);
    if (REG16(0x00021CC8UL) == 1) {
        (void)design_append(skip);
    } else {
        REG8(0x0003C7C8UL) = 0x80;
        REG8(0x0003C7C9UL) = 0x81;
    }
    region_slots_swap();
    return 1;
}
