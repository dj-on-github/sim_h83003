/* The link-session command processor and the helpers it leans on.
 *
 * H'20A934 is one of main_dispatch's arms: it takes a command from the host
 * link and drives the card and design machinery in two stages -- a
 * validation pass that checks the command against the session state, then an
 * execution pass that carries it out. It is being taken apart from the
 * bottom up, its native helpers first.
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

/* H'219746 -- the fullest slot-open arm. It loads and checks the record
 * the way its siblings do, then -- if the slot may be run -- walks the
 * card's native leaves to bring the design in, clearing the H'021CC8
 * status word at each leaf that fails and, when any did, stamping the
 * H'028F48 buffer with the H'80 H'81 "not ready" marker. The leaves it
 * drives are still native and reached at their addresses; their answers it
 * reads, but its own answer is 1 once the record is in range and valid. */
u16 slot_cmd_open(u16 arg, u16 mode)
{
    const u16 idx = (u16)(arg - 1);

    if (!((s16)design_count() > (s16)idx))
        return 0;
    if (slot_load_valid(slot_index(arg)) == 0)
        return 0;
    if (slot_pointers_check(mode) == 0)
        return 0;
    if (nat_rw(0x00218284UL) == 0)              /* H'218284 */
        return 0;
    if (nat_rw(0x00218944UL) == 0)              /* H'218944 */
        return 0;
    nat0(0x0021CCAEUL);                          /* H'21CCAE */
    if (slot_run_ok() == 1) {
        nat0(0x00218398UL);                      /* H'218398 */
        if (nat_rw(0x0021856CUL) == 0)           /* H'21856C */
            REG16(0x00021CC8UL) = 0;
        if ((REG8(0x00020D12UL) & 0x08) != 0) {
            if (nat_rw(0x00218500UL) == 0)       /* H'218500 */
                REG16(0x00021CC8UL) = 0;
            if (nat_rw(0x0021849AUL) == 0)       /* H'21849A */
                REG16(0x00021CC8UL) = 0;
        } else {
            if (nat_rw(0x00218548UL) == 0)       /* H'218548 */
                REG16(0x00021CC8UL) = 0;
            if (nat_rw(0x0021845AUL) == 0)       /* H'21845A */
                REG16(0x00021CC8UL) = 0;
        }
        nat0(0x002183F4UL);                      /* H'2183F4 */
        if (REG16(0x00021CC8UL) == 0) {
            REG8(0x00028F48UL) = 0x80;
            REG8(0x00028F49UL) = 0x81;
        }
    }
    nat0(0x0021CCAEUL);                          /* H'21CCAE */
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
