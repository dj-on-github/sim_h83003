/* The session and geometry block, rebuilt in C.
 *
 * These are what the panel arms' own leaves stand on: the hoop measurements
 * the sew-ready test compares, the H'020D0x descriptor a design is written
 * through, the card's flash identification, and the block moves that carry
 * a slot between the card and H'02452E.
 *
 *   H'202426  work_block_copy       the 168-byte working block, both ways
 *   H'20CA2A  card_thumbnails_page  fill H'02452E from the card's slots
 *   H'216A74  card_line_probe       is the card line answering?
 *   H'216CEA  tick_reset            H'0208EC = 0, H'0208BE = H'FF
 *   H'217274  hoop_capacity         the hoop's bounding size
 *   H'217298  hoop_usable           how much of it is free, times H'FE
 *   H'21798E  card_flash_id         the JEDEC autoselect probe
 *   H'217B52  region_begin          start a region at H'021CB4
 *   H'217C2E  region_scan_reset     clear H'021DCA and reload H'021CCE
 *   H'217D28  slot_header_write     the H'0208BC header back to the card
 *   H'217D54  slot_write            one 64-byte slot out
 *   H'217D9C  card_header_read      read it in, and validate H'0448
 *   H'217E78  slot_read             one 64-byte slot in
 *   H'217ED0  page_read             one of the three pages, by index
 *   H'217F76  slots_shift_down      close a gap in the slot list
 *   H'2180A8  page_verify           read a page and check five pointers
 *   H'218284  descriptor_flush      the descriptor out to H'021B9E
 *   H'218398  palette_apply         eight bytes into two tables, then draw
 *   H'2183F4  palette_reset         eight ROM bytes into three tables
 *   H'21856C  palette_changed       did the first four bytes move?
 *   H'2185BC  design_length         bytes to the H'80 H'81
 *   H'2186AC  design_bitmap_bytes   how many bytes the bitmap needs
 *   H'21873E  descriptor_seed       H'021B8A, twenty bytes
 *   H'218B00  descriptor_bounds     H'021B92 and the design's extent
 *   H'218B24  descriptor_tail       the colour tail, into slot 1 or 2
 *   H'218BB4  descriptor_size       the item's size words into H'021BA8
 *   H'218BFE  descriptor_thumbnail  a slot's thumbnail into H'020D49
 *   H'218E6E  descriptor_reset      clear the whole H'020D0x descriptor
 *   H'218F10  card_directory_load   walk the card's slots into H'024xxx
 *   H'2191F4  session_prepare       H'217C62 then H'219130
 *   H'21CC1C  flash_load_and_run    copy the flash driver to RAM, run it
 *   H'21CCAE  region_slots_swap     exchange H'021F8C and H'021F90
 *
 * H'020904 IS A BITMAP OF TAKEN HOOP SLOTS and H'217298 counts the clear
 * bits in it. The original spends 291 instructions on that count: a
 * sixteen-way jump table, one arm per bit position, each arm seventeen
 * instructions of identical shifting to reach the same byte and a `BLD` of
 * a different bit. Sixteen arms is what a compiler produces from a switch
 * over `index & 15` when the bit number has to be an immediate, which on
 * this part it does.
 */

#include "app_native.h"

#define DESIGN  0x00028F48UL
#define CARD_C  0x00C00000UL
#define CARD_2  0x00280000UL

/* ---- H'216CEA: back to the start ------------------------------------- */
void tick_reset(void)
{
    REG8(0x000208ECUL) = 0x00;
    REG8(0x000208BEUL) = 0xFF;
}

/* ---- H'21CCAE: exchange the two region slot tables -------------------- */
void region_slots_swap(void)
{
    u16 i;

    for (i = 0; i < 4; i++) {
        const u8 a = REG8(0x00021F8CUL + i);
        const u8 b = REG8(0x00021F90UL + i);
        REG8(0x00021F8CUL + i) = b;
        REG8(0x00021F90UL + i) = a;
    }
}

/* ---- H'2185BC: how long the design is -------------------------------- */
u32 design_length(u32 at)
{
    u32 n = 0;

    while (REG16(at) != 0x8081) {
        n  += 2;
        at += 2;
    }
    return n + 2;
}

/* ---- H'217274: the hoop's bounding size ------------------------------ */
u32 hoop_capacity(void)
{
    return ((u32)REG8(0x000208E0UL) << 16) - REG32(0x000208F2UL);
}

/* ---- H'217298: how much of the hoop is free --------------------------
 *
 * With no session open it answers for the whole hoop; otherwise it counts
 * the CLEAR bits of the bitmap at H'020904 -- one bit per slot, sixteen to
 * a word -- and multiplies by H'FE either way.
 *
 * The original's sixteen jump-table arms differ only in which bit they test
 * and whether they reach H'020904 or H'020905, so the whole thing is one
 * shift here. Its range guard (`index & 15` compared against 15) can never
 * fire, and is left out.
 */
u32 hoop_usable(void)
{
    const u32 total = hoop_capacity() >> 8;
    u32 free = 0;
    u32 i;

    if (REG16(0x00021CCCUL) == 0)
        return fp_int_mul(total, 0x00FE);

    for (i = 0; i != total; i++) {
        const u32 at = ((i >> 4) << 1) + ((i & 0x0F) < 8 ? 0x00020904UL
                                                         : 0x00020905UL);
        if (((REG8(at) >> (i & 0x07)) & 1) == 0)
            free++;
    }
    return fp_int_mul(free, 0x00FE);
}

/* ---- H'2186AC: how many bytes the bitmap needs -----------------------
 *
 * ONE BYTE PER PIXEL, TWO, OR TWENTY-FOUR, chosen by H'024481 -- and the
 * fall-through assigns ER4 nowhere, so for any other value it answers with
 * its CALLER'S ER4 plus seven. See nat_a_r4 in app_native.h; app_leaves.c's
 * design_fits is the caller that notices.
 */
u32 design_bitmap_bytes(u32 caller_er4)
{
    u32 n = caller_er4;

    REG8(0x00020D42UL) = 0xFF;
    REG8(0x00020D46UL) = REG8(0x00024482UL);
    REG8(0x00020D47UL) = REG8(0x00024483UL);
    REG8(0x00020D48UL) = REG8(0x00024481UL);

    if (REG8(0x00020D48UL) == 0x00)
        n = (u32)(s32)(s16)(u16)(REG8(0x00020D46UL) * REG8(0x00020D47UL));
    else if (REG8(0x00020D48UL) == 0x10)
        n = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                       * REG8(0x00020D47UL)) << 1);
    else if (REG8(0x00020D48UL) == 0x20)
        n = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                       * REG8(0x00020D47UL)) * 0x000C);
    return n + 7;
}

/* ---- H'202426: the 168-byte working block, both ways ------------------
 *
 * Three ranges, saved with 1 and restored with 2: the sizes at H'028E98,
 * the colour bytes at H'02409D and the attribute bytes at H'0240B9.
 */
void work_block_copy(u8 mode)
{
    static const u32 from[3] = { 0x00028E98UL, 0x0002409DUL, 0x000240B9UL };
    static const u32 to[3]   = { 0x00020777UL, 0x0002081FUL, 0x0002083BUL };
    static const u16 len[3]  = { 0x00A8, 0x001C, 0x001C };
    u16 i, n;

    if (mode == 0x01) {
        for (i = 0; i < 3; i++)
            for (n = 0; n < len[i]; n++)
                REG8(to[i] + n) = REG8(from[i] + n);
    } else if (mode == 0x02) {
        for (i = 0; i < 3; i++)
            for (n = 0; n < len[i]; n++)
                REG8(from[i] + n) = REG8(to[i] + n);
    }
}

/* ---- H'21CC1C: copy the flash driver into RAM and run it -------------
 *
 * The card is flash, and a flash chip cannot be read while it is being
 * written -- so the driver that writes it cannot live in it. H'21C9DC
 * copies H'100 bytes from H'21CA22 down to H'021DD8, and H'200240 is a bare
 * `JMP @H'021DD8` that hands control to the copy. The page to write is
 * stacked and the source arrives in ER6.
 *
 * It does not restore ER6: the two `ADDS #4` at the end pop the pushed page
 * and the saved ER6 together.
 */
void flash_load_and_run(u32 page, u32 src)
{
    dma_move_copy(0x0021CA22UL, 0x00021DD8UL, 0x0100);
    nat_stkl(0x200240UL, page, src);
}

/* ---- H'216A74: is the card line answering? ---------------------------
 *
 * Two boards, chosen by the strap: one drives P4 bit 4 and watches bit 5,
 * the other drives P6 bit 0 and watches bit 1. Either way the line has to
 * follow what was driven three times over before it answers 1.
 */
u16 card_line_probe(void)
{
    if ((REG8(0xFFFED9UL) & 0x02) != 0) {
        REG8(0xFFFFD2UL) |= 0x10;
        if ((REG8(0xFFFFD2UL) & 0x20) == 0)
            return 0;
        REG8(0xFFFFD2UL) = (u8)(REG8(0xFFFFD2UL) & (u8)~0x10);
        if ((REG8(0xFFFFD2UL) & 0x20) != 0)
            return 0;
        REG8(0xFFFFD2UL) |= 0x10;
        if ((REG8(0xFFFFD2UL) & 0x20) == 0)
            return 0;
        return 1;
    }
    REG8(0xFFFFC7UL) |= 0x01;
    if ((REG8(0xFFFFC7UL) & 0x02) == 0)
        return 0;
    REG8(0xFFFFC7UL) = (u8)(REG8(0xFFFFC7UL) & (u8)~0x01);
    if ((REG8(0xFFFFC7UL) & 0x02) == 0x02)
        return 0;
    REG8(0xFFFFC7UL) |= 0x01;
    if ((REG8(0xFFFFC7UL) & 0x02) == 0)
        return 0;
    return 1;
}

/* ---- H'21798E: which flash is on the card ----------------------------
 *
 * The JEDEC autoselect sequence, written to the card window at H'400000:
 * H'AA to H'5555, H'55 to H'2AAA, H'90 to H'5555 puts the chip into
 * autoselect, where offset 0 reads the manufacturer and offset 1 the
 * device. H'F0 puts it back.
 *
 * Two families are recognised. A part whose first two bytes are UNCHANGED
 * by autoselect, and whose H'5555 and H'2AAA read back H'90 and H'55, answers
 * 2 -- and has its two original bytes written back afterwards, because for
 * that part they are data rather than an ID. A part reading H'1F H'A4 at
 * both offset 1 and offset H'10001 answers 1. Anything reading H'33 first,
 * or matching neither, answers 0.
 */
u16 card_flash_id(void)
{
    const u32 base = 0x00400000UL;
    u16 kind = 0;
    u8  save5555, save2AAA, first, second;

    nat_a(0x20022CUL, 0x006E);

    save5555 = REG8(base + 0x5555);
    save2AAA = REG8(base + 0x2AAA);
    first    = REG8(base);
    second   = REG8(base + 1);

    REG8(base + 0x5555) = 0xAA;
    REG8(base + 0x2AAA) = 0x55;
    REG8(base + 0x5555) = 0x90;
    nat_a(0x20022CUL, 0x000B);

    if (REG8(base) == first
        && REG8(base + 1) == second
        && REG8(base + 0x5555) == 0x90
        && REG8(base + 0x2AAA) == 0x55) {
        kind = 2;
    } else if (REG8(base) != 0x33 && REG8(base) == 0x1F
               && REG8(base + 1) == 0xA4
               && REG8(base + 0x00010001UL) == 0xA4) {
        kind = 1;
    }

    REG8(base + 0x5555) = 0xAA;
    REG8(base + 0x2AAA) = 0x55;
    REG8(base + 0x5555) = 0xF0;
    if (kind == 2) {
        REG8(base + 0x5555) = save5555;
        REG8(base + 0x2AAA) = save2AAA;
    }
    nat_a(0x20022CUL, 0x000B);
    return kind;
}

/* ---- H'217B52: start a region ---------------------------------------- */
u32 region_begin(void)
{
    REG32(0x00021DD2UL) = 0;
    REG16(0x00021DCEUL) = 0;
    (void)hoop_slot_alloc();
    REG32(0x00021CACUL) = REG32(0x00021CB0UL) + REG32(0x00021CB4UL);
    return REG32(0x00021CB0UL);
}

/* ---- H'217C2E: clear the scan and reload the window ------------------- */
u16 region_scan_reset(void)
{
    REG32(0x00021DCAUL) = 0;
    block_write(0x00021CCEUL, REG32(0x00021CACUL), 0x0100);
    return 1;
}

/* ---- H'217D28 / H'217D54: the card header and one slot out ----------- */
u16 slot_header_write(void)
{
    block_write(0x000208BCUL, REG32(0x00021CB4UL), REG16(0x000208BCUL));
    return 1;
}

u16 slot_write(u16 slot)
{
    const u32 at = (u32)(s32)(s16)(u16)(slot << 6)
                 + REG32(0x00021CB4UL) + REG32(0x000208EEUL);

    block_write(0x00020D04UL, at, 0x0040);
    return 1;
}

/* ---- H'217E78: one slot in --------------------------------------------
 *
 * It answers with H'2169F6's verdict on the page pointer it just read, and
 * two callers test that -- so this is not the void it looks like.
 */
u16 slot_read(u16 slot)
{
    const u32 at = (u32)(s32)(s16)(u16)(slot << 6)
                 + REG32(0x000208EEUL) + REG32(0x00021CB4UL);

    dma_move(at, 0x00020D04UL, 0x0040);
    return pointer_ok(REG32(0x00020D06UL));
}

/* ---- H'217D9C: read the card header, and check it ---------------------
 *
 * H'0448 is the header's length. A card claiming more than that gets H'0448
 * read anyway; a card claiming zero is refused outright. H'021CCC ends up 1
 * only if both pointers in the header are ones H'2169F6 accepts.
 */
u16 card_header_read(void)
{
    const u32 base = REG32(0x00021CB4UL);
    const u16 len  = REG16(base);

    if (len <= 0x0448) {
        if (len == 0)
            return 0;
        dma_move(base, 0x000208BCUL, REG16(base));
    } else {
        if (len == 0)
            return 0;
        dma_move(base, 0x000208BCUL, 0x0448);
    }
    REG16(0x00021CCCUL) = 0;
    if (pointer_ok(REG32(0x000208EEUL)) == 0)
        return 0;
    if (pointer_ok(REG32(0x000208F2UL)) == 0)
        return 0;
    REG16(0x00021CCCUL) = 1;
    return 1;
}

/* ---- H'217ED0 / H'2180A8: one of the three pages ----------------------
 *
 * H'020D06, H'020D0A and H'020D0E are the three page pointers, and both of
 * these pick between them on a word argument. The compare is against E4,
 * the HIGH half of an ER4 that has just been loaded with H'14 -- so it is
 * really a compare against zero, and the H'14 is only ever the length that
 * gets pushed.
 */
static u32 page_slot(u16 which)
{
    if (which == 0x0000) return 0x00020D06UL;
    if (which == 0x0001) return 0x00020D0AUL;
    return 0x00020D0EUL;
}

u16 page_read(u16 which)
{
    if (which == 0x0000 || which == 0x0001 || which == 0x0002)
        block_write(0x00021B8AUL,
                    REG32(page_slot(which)) + REG32(0x00021CB4UL), 0x0014);
    return 1;
}

u16 page_verify(u16 which)
{
    if (which == 0x0000 || which == 0x0001 || which == 0x0002)
        dma_move(REG32(page_slot(which)) + REG32(0x00021CB4UL),
                 0x00021B8AUL, 0x0014);

    if (pointer_ok(REG32(0x00021B8AUL)) == 0)
        return 0;
    if (pointer_ok(REG32(0x00021B8EUL)) == 0)
        return 0;
    if (pointer_ok(REG32(0x00021B92UL)) == 0)
        return 0;
    if (REG8(0x00020D14UL) != 0
        && pointer_ok(REG32(0x00021B96UL)) == 0)
        return 0;
    if (REG8(0x00020D13UL) != 0
        && pointer_ok(REG32(0x00021B9AUL)) == 0)
        return 0;
    return 1;
}

/* ---- H'217F76: close a gap in the slot list ---------------------------
 *
 * Every slot above `slot` moves down one, and the count at H'0208EC drops.
 */
u16 slots_shift_down(u16 slot)
{
    while ((s16)((u16)REG8(0x000208ECUL) - slot) >= 1) {
        (void)slot_read((u16)(slot + 1));
        (void)slot_write(slot);
        slot++;
    }
    REG8(0x000208ECUL) = (u8)(REG8(0x000208ECUL) + 0xFF);
    (void)slot_header_write();
    return 1;
}

/* ---- the descriptor at H'020D0x --------------------------------------- */

/* H'21873E */
u16 descriptor_seed(void)
{
    (void)stream_put_block(0x00021B8AUL, 0x00000014UL);
    return 1;
}

/* H'218284 */
u16 descriptor_flush(void)
{
    return stream_read_block(0x00021B9EUL, 0x00000014UL,
                             REG32(0x00021B8EUL));
}

/* H'218B00 */
u16 descriptor_bounds(void)
{
    REG32(0x00021B92UL) = REG32(0x00021DD2UL);
    (void)stream_put_design(DESIGN);
    return 1;
}

/* H'218BB4 */
/* The word this stacks and the ER6 it sets are both DEAD: H'218764 reads
 * neither, and calls H'217CE8 with two constants. They are reproduced
 * because they are there. */
void descriptor_size(u16 n)
{
    REG8(0x00021B9EUL)  = REG8(0x00028E99UL);
    REG16(0x00021BA8UL) = REG16(0x00028ED0UL);
    REG16(0x00021BAAUL) = REG16(0x00028F08UL);
    REG32(0x00021B8EUL) = REG32(0x00021DD2UL);
    (void)n;
    (void)stream_put_10E();
}

/* H'2187A0 */
void descriptor_page_set(u32 value, u16 which)
{
    if (which == 0x0000)
        REG32(0x00020D06UL) = value;
    else if (which == 0x0001)
        REG32(0x00020D0AUL) = value;
    else if (which == 0x0002)
        REG32(0x00020D0EUL) = value;
}

/* H'218B24 */
u16 descriptor_tail(u16 which)
{
    const u32 tail = REG32(0x00028F44UL);

    if (tail != 0) {
        if (which == 0x0001) {
            REG32(0x00021B96UL) = REG32(0x00021DD2UL);
            REG32(0x00020D1AUL) = tail;
            REG8(0x00020D14UL)  = 0x01;
        }
        if (which == 0x0002) {
            REG32(0x00021B9AUL) = REG32(0x00021DD2UL);
            REG32(0x00020D1EUL) = tail;
            REG8(0x00020D13UL)  = 0x01;
        }
    }
    (void)stream_put_stacked(tail, DESIGN + REG32(0x00028F40UL));
    return 1;
}

/* H'218E6E */
void descriptor_reset(void)
{
    u16 i;

    REG8(0x00020D04UL)  = 0x01;
    REG8(0x00020D05UL)  = REG8(0x0002409DUL);
    REG32(0x00020D06UL) = 0;
    REG32(0x00020D0AUL) = 0;
    REG32(0x00020D0EUL) = 0;
    REG8(0x00020D12UL)  = REG8(0x000240B9UL);
    REG32(0x00020D16UL) = 0;
    REG8(0x00020D14UL)  = 0x00;
    REG32(0x00020D1AUL) = 0;
    REG8(0x00020D13UL)  = 0x00;
    REG32(0x00020D1EUL) = 0;
    for (i = 0; i < 0x20; i++)
        REG8(0x00020D22UL + i) = REG8(0x000240D5UL + i);
}

/* ---- H'218BFE: a slot's thumbnail into the descriptor -----------------
 *
 * THE SAME DEFECT AS H'2186AC, one level worse. The three mode arms each
 * set ER3 to the byte count; the fall-through -- H'024481 anything but
 * H'00, H'10 or H'20 -- sets it nowhere, and the copy loop that follows
 * runs ER3 times. There ER3 is whatever the routine's OWN CALLER left in
 * it, so the number of bytes copied is not a function of anything this
 * routine can see.
 *
 * H'2186AC's leak could be reproduced, because the register it read was one
 * its C caller also held (see nat_a_r4). This one cannot: a C function has
 * no caller's ER3. The count is taken as zero here, and the fall-through
 * has no case -- it is the one arm in this file that is written from the
 * disassembly and not checked against it.
 */
void descriptor_thumbnail(u16 slot)
{
    u32 n;
    u32 bytes = 0;

    REG8(0x00020D42UL) = 0xFF;
    REG8(0x00020D46UL) = REG8(0x00024482UL);
    REG8(0x00020D47UL) = REG8(0x00024483UL);
    REG8(0x00020D48UL) = REG8(0x00024481UL);

    {   /* three bytes of per-slot header, three apart */
        const u32 at = (u32)(s32)(s16)(u16)(slot * 3);
        REG8(0x00020D43UL) = REG8(0x000244DAUL + at);
        REG8(0x00020D44UL) = REG8(0x000244DBUL + at);
        REG8(0x00020D45UL) = REG8(0x000244DCUL + at);
    }

    /* The first arm compares the mode byte against R6H, which the MOV.W
     * #H'0003 two instructions earlier left at zero -- so it is the same
     * H'00 / H'10 / H'20 choice H'2186AC makes. */
    if (REG8(0x00020D48UL) == 0x00)
        bytes = (u32)(s32)(s16)(u16)(REG8(0x00020D46UL) * REG8(0x00020D47UL));
    else if (REG8(0x00020D48UL) == 0x10)
        bytes = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                           * REG8(0x00020D47UL)) << 1);
    else if (REG8(0x00020D48UL) == 0x20)
        bytes = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                           * REG8(0x00020D47UL)) * 0x000C);

    for (n = 0; n != bytes; n++)
        REG8(0x00020D49UL + n) = REG8(0x0002452EUL + n);

    if (slot == 0)
        REG32(0x00021B8AUL) = REG32(0x00021DD2UL);
    (void)stream_put_descriptor(bytes);
}

/* ---- the palette ------------------------------------------------------ */

/* H'218398 */
void palette_apply(void)
{
    u16 i;

    for (i = 0; i < 8; i++) {
        const u8 v = REG8(0x00021BA0UL + i);
        REG8(0x00021EE0UL + i) = v;
        REG8(0x00021ED8UL + i) = v;
    }
    region_checksum(0x00021EE0UL);
}

/* H'2183F4 -- the eight bytes come from ROM at H'200600. */
void palette_reset(void)
{
    u16 i;

    for (i = 0; i < 8; i++) {
        const u8 v = REG8(0x00200600UL + i);
        REG8(0x00021EE8UL + i) = v;
        REG8(0x00021EE0UL + i) = v;
        REG8(0x00021ED8UL + i) = v;
    }
}

/* H'21856C -- only the first FOUR bytes are compared, though eight were
 * copied one at a time to get them there. */
u16 palette_changed(void)
{
    u16 i;

    for (i = 0; i < 4; i++)
        REG8(0x00021EECUL + i) = REG8(0x00020D22UL + i);
    return REG32(0x00021EECUL) == REG32(0x00021EE4UL) ? 1 : 0;
}

/* ---- H'2191F4: get the session ready ---------------------------------- */
u16 session_prepare(void)
{
    if (region_clear() != 0x0001)
        return 0;
    return card_defaults() != 0 ? 1 : 0;
}

/* ---- H'218F10: walk the card's slots into the working tables ----------
 *
 * The name at H'0208F6 is copied to H'024455 up to ten bytes or the first
 * NUL, whichever comes first; the H'20 slot bytes at H'0208BF go to
 * H'024460 whole. Then every slot of the current page is read in, verified
 * and unpacked, and its thumbnail appended to H'02452E until H'3D08 bytes
 * are used.
 */
u16 card_directory_load(u16 keep)
{
    u32 used = 0;
    u16 i, n;
    u16 last;
    u32 bytes;

    for (i = 0; i < 0x000A; i++) {
        const u8 v = REG8(0x000208F6UL + i);
        REG8(0x00024455UL + i) = v;
        if (v == 0)
            break;
    }
    for (i = 0; i < 0x0020; i++)
        REG8(0x00024460UL + i) = REG8(0x000208BFUL + i);

    REG8(0x0002445FUL) = REG8(0x000208DFUL);
    REG8(0x00024080UL) = REG8(0x000208ECUL);

    last = (u16)((u16)REG8(0x000208ECUL)
                 - (u16)(REG16(0x00021CC0UL) * 0x001B));
    if ((s16)last > (s16)0x001B)
        last = 0x001B;

    if (REG8(0x000208ECUL) == 0)
        return 1;

    for (i = 0; i != last; i++) {
        (void)slot_read((u16)(REG16(0x00021CC0UL) * 0x001B + i));
        (void)page_verify(0x0000);
        descriptor_flush();

        REG8(0x000240B9UL + i) = REG8(0x00020D12UL);
        if ((REG8(0x000240B9UL + i) & 0x08) != 0)
            REG8(0x0002409DUL + i) = REG8(0x00020D05UL);
        else if (keep != 0)
            REG8(0x0002409DUL + i) = REG8(0x00020D05UL);

        for (n = 0; n < 0x0020; n++)
            REG8(0x000240D5UL + (u32)(u16)(i << 5) + n)
                = REG8(0x00020D22UL + n);

        (void)stream_seek(REG32(0x00021B8AUL));
        (void)stream_sync_mode(0x0000);

        REG8(0x00024482UL) = REG8(0x00020D46UL);
        REG8(0x00024483UL) = REG8(0x00020D47UL);
        REG8(0x00024481UL) = REG8(0x00020D48UL);

        if (REG8(0x00024481UL) == 0x00)
            bytes = (u32)(s32)(s16)(u16)(REG8(0x00020D46UL)
                                         * REG8(0x00020D47UL));
        else if (REG8(0x00024481UL) == 0x10)
            bytes = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                               * REG8(0x00020D47UL)) << 1);
        else if (REG8(0x00024481UL) == 0x20)
            bytes = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                               * REG8(0x00020D47UL)) * 0x000C);
        else
            return 0;

        {
            u32 k;
            for (k = 0; k != bytes; k++) {
                if (used + k >= 0x00003D08UL)
                    return 0;
                REG8(0x0002452EUL + used + k) = REG8(0x00020D49UL + k);
            }
            used += bytes;
        }
    }
    return 1;
}

/* ---- H'20CA2A: fill H'02452E from the card's slots --------------------
 *
 * Which slots, and where they land, depends on whether the page the panel
 * is showing (H'021CC0, twenty-seven slots to a page) starts before or
 * after the card's first slot. Two arms, and the arithmetic in each is what
 * the six stack words are for.
 */
void card_thumbnails_page(void)
{
    u16 pages, page, count, slotidx;
    u8  total, dstslot, capped;
    s16 rem;
    u32 dst, end, at, i, n;

    REG8(0x00024455UL) = 0x00;
    card_pass_gate(0x04);
    if ((REG8(0xFFFED9UL) & 0x02) == 0) {
        REG8(0x000206A4UL) |= 0x10;
        return;
    }
    REG8(0x000206A4UL) |= 0x80;
    if (REG8(0x0002445FUL) != 0)
        return;
    if (REG8(0x000201DFUL + item_base()) != 0)
        return;
    if (REG8(0x000206A3UL) == 0)
        return;

    total = (u8)(REG8(0x000206A3UL) + REG8(0x000206A2UL));
    pages = (u16)(REG16(0x00021CC0UL) * 0x001B);
    rem   = (s16)(u16)((u16)REG8(0x000206A2UL) - pages);
    if (rem >= 0x001B)
        goto done;

    page = 0;
    while (rem <= 0) {                          /* H'20CAE4 */
        rem = (s16)(rem + 0x001B);
        page++;
    }

    if (page == 0) {                            /* H'20CB0A */
        count   = (u16)(0x001B - (u16)rem);
        dstslot = (u8)(0x1B - (u8)count);
        dst     = 0x0002452EUL
                + (u32)(u16)(0x022E * (u16)(0x001B - count));
        if ((u16)REG8(0x000206A3UL) < count)
            count = REG8(0x000206A3UL);
        if (count > 0x000F)
            count = 0x000F;
        end     = dst + (u32)(u16)(0x022E * count);
        slotidx = 0;
    } else {                                    /* H'20CB72 */
        capped = REG8(0x000206A3UL);
        if (capped > 0x0F)
            capped = 0x0F;
        count = (u16)((u16)capped
                      - (u16)((u16)(page * 0x001B) - (u16)rem));
        if (count > 0x001B)
            count = 0x001B;
        dstslot = 0;
        dst     = 0x0002452EUL;
        end     = 0x0002452EUL + 0x00003D08UL;
        slotidx = (u16)((u16)(page * 0x001B) - (u16)rem);
    }

    for (i = 0; (u32)count > i; i++) {          /* H'20CBE6 */
        const u8 bank = ((REG8(0x000206A7UL) & 0x01) != 0)
                      ? REG8(0x000206D0UL + slotidx + i)
                      : REG8(0x000206B8UL + slotidx + i);
        const u8 slot = (u8)(dstslot + i);

        at = (((REG8(0x000206A7UL) & 0x01) != 0) ? CARD_C : CARD_2)
           + ((u32)bank << 16);

        n = 0;
        while (n < 0x00020000UL) {              /* H'20CC40 */
            if (REG8(at) == 0x80) {
                n++; at++;
                if (REG8(at) == 0x81) { n++; at++; break; }
            }
            at++; n++;
        }
        if (n >= 0x00020000UL) {
            REG8(0x000206A4UL) |= 0x01;
            return;
        }

        REG8(0x00024486UL + slot) = 0x00;
        REG8(0x00024482UL) = 0x09;
        REG8(0x00024483UL) = 0x3E;
        REG8(0x00024481UL) = 0x00;
        REG8(0x000240B9UL + slot) = 0x00;
        REG8(0x000240B9UL + slot) |= 0x02;
        REG8(0x000240B9UL + slot) |= 0x04;
        REG8(0x000240B9UL + slot) |= 0x80;

        for (n = 0; n < 0x0000022EUL; n++)
            REG8(dst++) = REG8(at++);
        if (dst > end)
            break;
    }

done:
    REG8(0x00024080UL) = total;
    if ((REG8(0x000206A6UL) & 0x08) == 0 && REG8(0x00024080UL) >= 0x1C)
        REG8(0x00024080UL) = 0x1B;
    REG8(0x00024455UL) = REG8(0x000206A3UL);
    REG8(0x000206A4UL) = (u8)(REG8(0x000206A4UL) & (u8)~0x80);
}
