/* The block movers and stream readers, rebuilt in C.
 *
 * Everything the geometry block stands on. Two ideas run through it: the
 * card is written a 256-byte page at a time through a RAM staging buffer,
 * and a design is read as a BYTE STREAM that follows a chain of pages.
 *
 *   H'2169F6  pointer_ok            is this address inside the card?
 *   H'216ADC  dma_move              set the DMAC going and leave
 *   H'21C9DC  dma_move_copy         the same twenty instructions again
 *   H'216B22  page_stage_read       one flash page into H'021DD8
 *   H'216C0C  block_write           a run of bytes out, page by page
 *   H'216D00  hoop_slot_alloc       take the first free slot of H'020904
 *   H'217590  stream_get            the next byte, following the chain
 *   H'217630  hoop_chain_free       give a chain of slots back
 *   H'217AA8  stream_seek           position the stream
 *   H'217C62  region_clear          blank the whole H'80000 region
 *   H'217CE8  stream_put_block      a run of bytes into the stream
 *   H'2185E4  stream_put_stacked    the same, arguments the other way up
 *   H'218602  stream_put_design     a design, as far as its H'80 H'81
 *   H'21862A  stream_put_descriptor the H'020D42 descriptor
 *   H'218764  stream_put_10E        H'10E bytes from H'021B9E
 *   H'218080  stream_sync_mode      read on until the mode byte matches
 *   H'218246  stream_read_block     seek, then a run of bytes in
 *   H'217630  hoop_chain_free       give a chain of slots back
 *   H'219130  card_defaults         a blank card's header
 *   H'200380  region_checksum       a checksum over the eight region words
 *
 * H'20022C IS NOT A ROUTINE. It is `JMP @@H'08:8`, one slot of the entry
 * table, dispatching through the boot ROM's vector at H'000008 -- the delay
 * the flash sequences wait with. It is already in the rebuilt image
 * verbatim and there is nothing to reconstruct.
 *
 * A PAGE HOLDS H'FC BYTES OF DATA AND A FOUR-BYTE LINK. stream_get walks
 * that: below offset H'FC it hands back the byte and steps on, and at H'FC
 * it reads the longword there, adds the card base, and carries on in the
 * next page. A link that does not survive pointer_ok poisons H'021CAC with
 * H'FFFFFFFF, and every later read answers H'FF.
 *
 * H'020904 IS THE SLOT BITMAP, and three more of the sixteen-arm jump
 * tables live here -- hoop_slot_alloc has two of them, one to find a clear
 * bit and one to set it, and hoop_chain_free has a third to clear one.
 * With H'217298's that is four in this reconstruction, all the same shape:
 * a switch on `index & 15` unrolled because the bit number has to be an
 * immediate. Each carries the same dead guard, comparing a four-bit value
 * against fifteen.
 */

#include "app_native.h"

#define BITMAP  0x00020904UL
#define STAGE   0x00021DD8UL            /* the 256-byte page buffer */
#define STREAM  0x00021CACUL            /* where the stream is up to */

/* The byte and bit one slot index names in the bitmap. Indices 8 to 15 of
 * each group live in the second byte, which is why the original needs
 * sixteen arms and not eight. */
static u32 bitmap_byte(u32 index)
{
    return ((index >> 4) << 1) + ((index & 0x0F) < 8 ? BITMAP : BITMAP + 1);
}

/* ---- H'2169F6: is this address inside the card? ---------------------- */
u16 pointer_ok(u32 at)
{
    return at <= 0x00DFFFFFUL ? 1 : 0;
}

/* ---- H'216ADC and H'21C9DC: set the DMAC going -----------------------
 *
 * Source in ER6, destination stacked, length stacked above it. It waits for
 * H'FFFF27 bit 7 to clear, programs MAR/ETCR, enables, and returns without
 * waiting for the transfer -- the four bit-twiddles at the end are the
 * enable being toggled off and on again.
 *
 * H'21C9DC is the SAME TWENTY INSTRUCTIONS, byte for byte, at another
 * address. Only the flash-driver loader uses that copy, presumably because
 * it is reached from code that has to keep working while the flash it would
 * otherwise call into is being written.
 */
static void dma_start(u32 src, u32 dst, u16 len)
{
    while ((REG8(0xFFFF27UL) & 0x80) != 0)
        ;
    REG32(0xFFFF20UL) = src;
    REG32(0xFFFF28UL) = dst;
    REG16(0xFFFF24UL) = len;
    REG8(0xFFFF2FUL) = 0x10;
    REG8(0xFFFF27UL) = 0x16;
    REG8(0xFFFF2FUL) = (u8)(REG8(0xFFFF2FUL) & (u8)~0x80);
    REG8(0xFFFF2FUL) |= 0x80;
    REG8(0xFFFF27UL) = (u8)(REG8(0xFFFF27UL) & (u8)~0x80);
    REG8(0xFFFF27UL) |= 0x80;
}

void dma_move(u32 src, u32 dst, u16 len)      { dma_start(src, dst, len); }
void dma_move_copy(u32 src, u32 dst, u16 len) { dma_start(src, dst, len); }

/* ---- H'216B22: one flash page into the staging buffer ---------------- */
void page_stage_read(u32 at)
{
    dma_move(at & 0x00FFFF00UL, STAGE, 0x0100);
}

/* ---- H'216C0C: a run of bytes out, page by page ---------------------
 *
 * H'021DD6 picks how: 2 hands the whole run to the DMAC and returns, 1
 * stages each 256-byte page, fills the part of it this run covers, and
 * programs it back, and anything else does nothing at all.
 *
 * The run is cut at page boundaries, so a write that starts mid-page does a
 * short first chunk and full pages after it.
 */
void block_write(u32 src, u32 dst, u16 len)
{
    u8 last = 0;

    if (REG16(0x00021DD6UL) == 0x0002)
        dma_start(src, dst, len);
    if (REG16(0x00021DD6UL) != 0x0001)
        return;

    do {
        u16 chunk;

        page_stage_read(dst);
        if ((dst & 0xFF) + (u32)len > 0x100) {
            chunk = (u16)(0x0100 - (u16)(dst & 0x00FF));
        } else {
            chunk = len;
            last = 1;
        }
        dma_move(src, STAGE + (dst & 0xFF), chunk);
        flash_page_program(dst);                /* program the staged page */
        src += chunk;
        dst += chunk;
        len = (u16)(len - chunk);
    } while (last == 0);
}

/* ---- H'216D00: take the first free slot ------------------------------
 *
 * Two sixteen-arm tables: the first walks the bitmap for a clear bit, the
 * second sets the one it stopped on. The answer is 0 when every slot of the
 * region is taken, and otherwise 1 with the slot's byte offset left in
 * H'021CB0.
 */
u16 hoop_slot_alloc(void)
{
    const u32 total = (((u32)REG8(0x000208E0UL) << 16)
                       - REG32(0x000208F2UL)) >> 8;
    u32 i = 0;

    while (i != total) {
        const u32 at = bitmap_byte(i);
        if (((REG8(at) >> (i & 0x07)) & 1) == 0)
            break;
        i++;
    }
    if (total == i)
        return 0;

    {
        const u32 at = bitmap_byte(i);
        REG8(at) |= (u8)(1u << (i & 0x07));
    }
    REG32(0x00021CB0UL) = (i << 8) + REG32(0x000208F2UL);
    return 1;
}

/* ---- H'217630: give a chain of slots back ---------------------------
 *
 * Every page of the chain is erased -- H'021CCE filled with H'FF and
 * written over it -- and its slot's bit cleared, following the link at
 * offset H'FC until it is zero.
 *
 * THE INDEX ARITHMETIC IS A SIGNED DIVIDE, not the shift H'216D00 uses for
 * the same thing, and that makes the range guard REAL here. Everywhere else
 * the guard compares a value masked to four bits against fifteen and cannot
 * fire; here it compares DIVXS's remainder, which for a negative slot index
 * is negative and reads as far above fifteen unsigned. A chain whose head
 * sits below H'0208F2 therefore erases its pages and clears no bits at all.
 */
u16 hoop_chain_free(u32 head)
{
    u32 at = head;
    u16 i;

    for (i = 0; i < 0x0100; i++)
        REG8(0x00021CCEUL + i) = 0xFF;

    do {
        const u32 page = (at & 0x00FFFF00UL) + REG32(0x00021CB4UL);
        const u32 next = REG32(page + 0xFC);
        const s16 slot = (s16)(u16)((at - REG32(0x000208F2UL)) >> 8);
        const s16 group = (s16)(slot / 16);
        const s16 bit   = (s16)(slot % 16);

        block_write(0x00021CCEUL, page, 0x0100);
        if ((u16)bit <= 0x000F) {
            const u32 byte = ((u32)(s32)(s16)(u16)(group << 1))
                           + (bit < 8 ? BITMAP : BITMAP + 1);
            REG8(byte) = (u8)(REG8(byte) & (u8)~(1u << (bit & 7)));
        }
        at = next;
    } while (at != 0);
    return 1;
}

/* ---- H'217590: the next byte of the stream --------------------------- */
u8 stream_get(void)
{
    u32 at = REG32(STREAM);
    u32 next;

    if (at == 0xFFFFFFFFUL)
        return 0xFF;
    if ((at & 0xFF) < 0xFC) {
        REG32(STREAM) = at + 1;
        return REG8(at);
    }

    next = REG32((at & 0x00FFFF00UL) + 0xFC) + REG32(0x00021CB4UL);
    REG32(STREAM) = next;
    if (pointer_ok(next - REG32(0x00021CB4UL)) == 0) {
        REG32(STREAM) = 0xFFFFFFFFUL;
        return 0xFF;
    }
    REG32(STREAM) = next + 1;
    return REG8(next);
}

/* ---- H'217AA8: position the stream ----------------------------------
 *
 * Whole pages are skipped by following the chain, H'FC bytes at a time, and
 * the remainder by reading and dropping bytes. A link that fails
 * pointer_ok poisons the stream and answers 0.
 */
u16 stream_seek(u32 n)
{
    u32 left = n;

    REG32(0x00021DD2UL) = 0;
    REG32(STREAM) = REG32(0x00020D06UL) + REG32(0x00021CB4UL);

    while (left >= 0xFC) {
        u32 next;

        left -= 0xFC;
        next = REG32((REG32(STREAM) & 0x00FFFF00UL) + 0xFC)
             + REG32(0x00021CB4UL);
        REG32(STREAM) = next;
        if (pointer_ok(next - REG32(0x00021CB4UL)) == 0) {
            REG32(STREAM) = 0xFFFFFFFFUL;
            return 0;
        }
    }
    while (left != 0) {
        left--;
        (void)stream_get();
    }
    return 1;
}

/* ---- H'217C62: blank the whole region --------------------------------
 *
 * H'80000 bytes of H'FF, two hundred and fifty-six at a time, but only when
 * H'021DD6 is 2 -- the DMAC path. On 1 it runs H'216A08 instead, which is
 * the chip's own erase sequence.
 */
u16 region_clear(void)
{
    if (REG16(0x00021DD6UL) == 0x0002) {
        u32 i;

        for (i = 0; i != 0x0100; i++)
            REG8(0x00021CCEUL + i) = 0xFF;
        for (i = 0; i != 0x00080000UL; i += 0x100)
            block_write(0x00021CCEUL, REG32(0x00021CB4UL) + i, 0x0100);
    }
    if (REG16(0x00021DD6UL) == 0x0001)
        flash_chip_erase();
    return REG16(0x00021DD6UL) != 0 ? 1 : 0;
}

/* ---- H'217CE8: a run of bytes into the stream ------------------------ */
u32 stream_put_block(u32 src, u32 len)
{
    u32 i = 0;

    while (len != 0) {
        len--;
        (void)stream_put(REG8(src + i));
        i++;
    }
    return REG32(0x00021DD2UL);
}

/* H'2185E4 -- the same, with the length stacked and the source in ER6. */
u16 stream_put_stacked(u32 len, u32 src)
{
    (void)stream_put_block(src, len);
    return 1;
}

/* H'218602 -- a design, as far as its H'80 H'81. */
u16 stream_put_design(u32 src)
{
    (void)stream_put_block(src, design_length(src));
    return 1;
}

/* H'218764 -- H'10E bytes from H'021B9E, and nothing else: it reads
 * neither the word its callers stack nor ER6. */
u16 stream_put_10E(void)
{
    (void)stream_put_block(0x00021B9EUL, 0x0000010EUL);
    return 1;
}

/* H'21862A -- the descriptor at H'020D42. THE SAME LEAK AS H'2186AC: the
 * fall-through, for a mode byte that is not H'00, H'10 or H'20, sets ER4
 * nowhere and the length comes out as the caller's ER4 plus seven. */
u16 stream_put_descriptor(u32 caller_er4)
{
    u32 n = caller_er4;

    if (REG8(0x00020D48UL) == 0x00)
        n = (u32)(s32)(s16)(u16)(REG8(0x00020D46UL) * REG8(0x00020D47UL));
    else if (REG8(0x00020D48UL) == 0x10)
        n = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                       * REG8(0x00020D47UL)) << 1);
    else if (REG8(0x00020D48UL) == 0x20)
        n = (u32)(s32)(s16)(u16)((u16)(REG8(0x00020D46UL)
                                       * REG8(0x00020D47UL)) * 0x000C);
    (void)stream_put_block(0x00020D42UL, n + 7);
    return 1;
}

/* ---- H'218080: read on until the mode byte matches -------------------- */
u16 stream_sync_mode(u16 want)
{
    for (;;) {
        if (stream_read_record() == 0)
            return 0;
        if ((u16)REG8(0x00020D48UL) == want)
            return 1;
    }
}

/* ---- H'218246: seek, then a run of bytes in --------------------------- */
u16 stream_read_block(u32 dst, u32 len, u32 seek)
{
    if (stream_seek(seek) == 0)
        return 0;
    while (len != 0) {
        REG8(dst) = stream_get();
        dst++;
        len--;
    }
    return 1;
}

/* ---- H'219130: a blank card's header ---------------------------------
 *
 * The three strings come out of H'2303xx through H'22F1CE, and the bitmap
 * is cleared H'FC slots at a time -- H'FC, not H'100, because the last four
 * bytes of the page are the chain link.
 */
u16 card_defaults(void)
{
    u16 i;

    REG16(0x000208BCUL) = 0x0143;
    REG8(0x000208BEUL)  = 0x00;
    (void)string_copy(0x000208BFUL, 0x00230388UL);
    REG8(0x000208DFUL)  = REG8(0x00021DD7UL);
    REG8(0x000208E0UL)  = 0x08;
    (void)string_copy(0x000208E1UL, 0x002303A6UL);
    REG8(0x000208ECUL)  = 0x00;
    REG32(0x000208EEUL) = 0x00001000UL;
    REG32(0x000208F2UL) = 0x00002000UL;
    REG8(0x000208EDUL)  = 0x00;
    (void)string_copy(0x000208F6UL, 0x002303B1UL);
    REG16(0x00020902UL) = 0x00FC;
    for (i = 0; i < 0x00FC; i++)
        REG8(BITMAP + i) = 0x00;
    (void)slot_header_write();
    return 1;
}

/* ---- H'200380: a checksum over the eight region words ----------------
 *
 * Eight longwords at H'021F8C handed alternately to H'200300 and H'200340,
 * then the same eight in REVERSE three more times. Those two are one step
 * each of a table-driven 32-bit mix (app_flash.c), and they accumulate into
 * ER2 and ER3 -- so this is a checksum, seeded from the pair of longwords
 * at the caller's pointer and written back there.
 *
 * IT LOOKED LIKE A CLOCK. Reading it before its two callees, the pattern of
 * eight-then-reverse read as bit-banging and the write-back at the end as a
 * routine that reads two words and stores its own clobbered registers over
 * them. That second part is true as far as it goes -- ER2 and ER3 do not
 * survive thirty-two calls -- but the leftovers ARE the answer, and once
 * H'200300 and H'200340 were rebuilt the accumulators became ordinary C
 * values and the nat_a_r23 thunk written for the misreading was no longer
 * needed.
 */
void region_checksum(u32 at)
{
    u32 e2 = REG32(at);
    u32 e3 = REG32(at + 4);
    u16 round;

    e2 = mix_er2(REG32(0x00021F8CUL), e2, e3);
    e3 = mix_er3(REG32(0x00021F90UL), e2, e3);
    e2 = mix_er2(REG32(0x00021F94UL), e2, e3);
    e3 = mix_er3(REG32(0x00021F98UL), e2, e3);
    e2 = mix_er2(REG32(0x00021F9CUL), e2, e3);
    e3 = mix_er3(REG32(0x00021FA0UL), e2, e3);
    e2 = mix_er2(REG32(0x00021FA4UL), e2, e3);
    e3 = mix_er3(REG32(0x00021FA8UL), e2, e3);

    for (round = 3; round != 0; round--) {
        e2 = mix_er2(REG32(0x00021FA8UL), e2, e3);
        e3 = mix_er3(REG32(0x00021FA4UL), e2, e3);
        e2 = mix_er2(REG32(0x00021FA0UL), e2, e3);
        e3 = mix_er3(REG32(0x00021F9CUL), e2, e3);
        e2 = mix_er2(REG32(0x00021F98UL), e2, e3);
        e3 = mix_er3(REG32(0x00021F94UL), e2, e3);
        e2 = mix_er2(REG32(0x00021F90UL), e2, e3);
        e3 = mix_er3(REG32(0x00021F8CUL), e2, e3);
    }
    REG32(at + 4) = e3;
    REG32(at)     = e2;
}
