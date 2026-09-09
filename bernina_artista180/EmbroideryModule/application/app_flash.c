/* The leaves below the movers, rebuilt in C.
 *
 *   H'200300  mix_er2             one step of the table-driven mix
 *   H'200340  mix_er3             the same, into the other accumulator
 *   H'216A08  flash_chip_erase    the AMD chip-erase command
 *   H'216BD8  flash_page_program  unlock, write the staged page, lock
 *   H'217B92  stream_put          one byte into the stream
 *   H'217FB6  stream_read_record  a record header and its bitmap
 *   H'216B54  flash_write_arm     the AMD byte-program command
 *   H'216B8C  flash_write_wait    poll DQ6 until it stops toggling
 *   H'22F1CE  string_copy         strcpy, and it really is one
 *
 * H'200300 AND H'200340 ARE NOT A PANEL CLOCK. Reading H'200380 alone, the
 * pair looked like the two halves of one -- eight words handed to them
 * alternately, then three more rounds in reverse. They are a table-driven
 * 32-bit MIX: each takes a word, adds the OTHER accumulator to it, indexes
 * four 256-byte tables at H'22FF62, H'230062, H'230162 and H'230262 with
 * the four bytes of the sum, rotates the result left three, and XORs it in.
 * H'200380 is therefore a checksum over the eight longwords at H'021F8C,
 * seeded from the pair at its argument and written back there -- which is
 * also why it "wrote back its own leftovers": those leftovers ARE the
 * answer. It is renamed region_checksum in app_stream.c.
 */

#include "app_native.h"

/* ---- H'22F1CE: strcpy ------------------------------------------------
 *
 * `ADDS` does not touch the flags on this part, so the `BNE` that follows
 * it still sees the byte the `MOV.B` moved: the loop ends on the NUL, and
 * copies it. The answer is the destination it was given.
 */
u32 string_copy(u32 dst, u32 src)
{
    u32 d = dst;

    for (;;) {
        const u8 c = REG8(src);
        src++;
        REG8(d) = c;
        d++;
        if (c == 0)
            break;
    }
    return dst;
}

/* ---- H'200300 and H'200340: one step of the mix ----------------------- */
static u32 mix_step(u32 word)
{
    u32 v = ((u32)REG8(0x00230062UL + ((word >> 16) & 0xFF)) << 24)
          | ((u32)REG8(0x00230162UL + ((word >>  8) & 0xFF)) << 16)
          | ((u32)REG8(0x00230262UL + (word         & 0xFF)) <<  8)
          |  (u32)REG8(0x0022FF62UL + ((word >> 24) & 0xFF));

    return (v << 3) | (v >> 29);            /* ROTL.L, three times */
}

u32 mix_er2(u32 word, u32 er2, u32 er3)
{
    return er2 ^ mix_step(word + er3);
}

u32 mix_er3(u32 word, u32 er2, u32 er3)
{
    return er3 ^ mix_step(word + er2);
}

/* ---- H'216A08: erase the whole chip ---------------------------------
 *
 * H'AA to H'5555, H'55 to H'2AAA, H'80 to H'5555 arms the erase and the
 * same three with H'10 in place of H'80 commits it -- the AMD chip-erase
 * sequence. The H'64 handed to H'20022C afterwards is the delay while the
 * part works.
 */
void flash_chip_erase(void)
{
    const u32 base = 0x00400000UL;

    REG8(base + 0x5555) = 0xAA;
    REG8(base + 0x2AAA) = 0x55;
    REG8(base + 0x5555) = 0x80;
    REG8(base + 0x5555) = 0xAA;
    REG8(base + 0x2AAA) = 0x55;
    REG8(base + 0x5555) = 0x10;
    nat_a(0x20022CUL, 0x0064);
}

/* ---- H'216B54: arm the byte-program command -------------------------
 *
 * H'AA to H'5555, H'55 to H'2AAA, H'A0 to H'5555 -- the AMD program
 * command, in the chip H'FF0000 of the address selects. Note the mask: the
 * CHIP, not the page, so every page of a chip arms it the same way.
 */
void flash_write_arm(u32 at)
{
    const u32 chip = at & 0x00FF0000UL;

    REG8(chip + 0x5555) = 0xAA;
    REG8(chip + 0x2AAA) = 0x55;
    REG8(chip + 0x5555) = 0xA0;
}

/* ---- H'216B8C: poll DQ6 until it stops toggling ---------------------
 *
 * While an AMD part is programming, bit 6 of the byte being written FLIPS
 * on every read; when it is done, two reads in a row agree. This reads the
 * byte twice, and if the two disagree waits one delay unit and tries again,
 * up to seventeen times. It answers 1 if the part settled inside that and 0
 * if it ran out of tries.
 *
 * THE HARNESS CANNOT REACH THE LOOP. Nothing in a stopped machine changes
 * between two reads of the same address, so the two always agree and the
 * count is always zero -- the poll, the delay and the answer of 0 have no
 * case. Six addresses were tried, RAM and card and flash and the timer,
 * serial and DMA registers, and every one of them took the same twenty-two
 * steps. Which bit is masked is undecidable for the same reason.
 */
u16 flash_write_wait(u32 at)
{
    s16 tries = 0;

    while ((u8)(REG8(at) & 0x40) != (u8)(REG8(at) & 0x40)) {
        const s16 n = tries;
        tries++;
        if (n >= 0x0011)
            break;
        nat_a(0x20022CUL, 0x0001);
    }
    return tries < 0x0011 ? 1 : 0;
}

/* ---- H'216BD8: write the staged page back ---------------------------
 *
 * Arm the command, hand the staged page to the DMAC, wait for the part.
 * The order of the first two cannot be checked: they write disjoint
 * addresses -- H'5555 and H'2AAA of the chip against the DMAC's registers
 * -- and the comparison is of WHAT changed, not of the order it changed in.
 */
void flash_page_program(u32 at)
{
    flash_write_arm(at);
    dma_move(0x00021DD8UL, at & 0x00FFFF00UL, 0x0100);
    (void)flash_write_wait(at);
}

/* ---- H'217B92: one byte into the stream -----------------------------
 *
 * The byte goes into the H'021CCE buffer at the offset in H'021DCE, and
 * H'021DD2 counts every byte ever written. WHEN THE OFFSET REACHES H'FC --
 * the point where a page's four-byte link begins -- a new slot is taken,
 * its offset is left in H'021DCA as the link, the buffer is flushed to the
 * page it belongs to, and the next page starts empty.
 *
 * The test is on the LOW BYTE of the offset, so it fires every H'100 and
 * not only the first time.
 */
u16 stream_put(u8 byte)
{
    u16 off = REG16(0x00021DCEUL);

    REG8(0x00021CCEUL + (u32)(s32)(s16)off) = byte;
    off = (u16)(off + 1);
    REG32(0x00021DD2UL) = REG32(0x00021DD2UL) + 1;
    REG16(0x00021DCEUL) = off;

    if ((u16)(off & 0x00FF) == 0x00FC) {
        (void)hoop_slot_alloc();
        REG32(0x00021DCAUL) = REG32(0x00021CB0UL);
        block_write(0x00021CCEUL, REG32(0x00021CACUL), 0x0100);
        REG32(0x00021CACUL) = REG32(0x00021CB0UL) + REG32(0x00021CB4UL);
        REG16(0x00021DCEUL) = 0;
    }
    return 1;
}

/* ---- H'217FB6: a record header and its bitmap ------------------------
 *
 * Seven bytes into H'020D42 -- the descriptor's header, of which the last
 * is the mode -- and then the bitmap the mode's size says follows. A bitmap
 * of H'0E40 bytes or less is STORED at H'020D49; a bigger one is read and
 * thrown away, because that is all the descriptor has room for.
 *
 * A mode outside H'00, H'10 and H'20 answers 0 without reading the bitmap
 * at all -- which is why card_directory_load stops after one slot whenever
 * the card holds something this does not recognise.
 */
u16 stream_read_record(void)
{
    s16 i;
    s16 n;

    for (i = 0; i != 7; i++)
        REG8(0x00020D42UL + (u32)(s32)i) = stream_get();

    if (REG8(0x00020D48UL) == 0x00)
        n = (s16)(u16)(REG8(0x00020D46UL) * REG8(0x00020D47UL));
    else if (REG8(0x00020D48UL) == 0x10)
        n = (s16)(u16)((u16)(REG8(0x00020D46UL)
                             * REG8(0x00020D47UL)) << 1);
    else if (REG8(0x00020D48UL) == 0x20)
        n = (s16)(u16)((u16)(REG8(0x00020D46UL)
                             * REG8(0x00020D47UL)) * 0x000C);
    else
        return 0;

    if (n > 0x0E40) {
        for (i = 0; i != n; i++)
            (void)stream_get();
    } else {
        for (i = 0; i != n; i++)
            REG8(0x00020D49UL + (u32)(s32)i) = stream_get();
    }
    return 1;
}
