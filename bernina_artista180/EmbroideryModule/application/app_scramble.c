/* The helper block at H'200300-H'2004B7, rebuilt in C.
 *
 * Four leaf routines sit in the low region, below the entry point, wedged
 * between the identity strings and the reconstructed C. Read out of the
 * disassembly they are:
 *
 *   H'200488  crc16          -- a CRC-16 (polynomial H'8005) over a buffer.
 *   H'200380  block_scramble -- a 32-round transform over a 64-bit block,
 *                               driven by eight round words in RAM and four
 *                               256-entry substitution tables.
 *   H'200300  scramble_step  -- one round: it walks an index through the
 *   H'200340                    tables and folds the result into a half.
 *                               The two addresses are the same round with
 *                               the two halves swapped; here they are one
 *                               static helper the driver calls both ways.
 *
 * WHY THIS FILE DOES NOT REPLACE THE ORIGINAL BYTES YET
 * The original H'200380 and H'200488 are still called by absolute address
 * from firmware that has not been reconstructed -- H'2183DF calls the
 * scramble, H'218471 and H'2184D7 call the CRC -- and those callers pass
 * their arguments in the original's registers (a pointer in ER6, a count on
 * the stack). So the verbatim bytes stay live at their addresses, kept by
 * prologue.S, until those callers are themselves rebuilt. What is here is
 * the reconstruction, checked against the original one routine at a time by
 * tool/compare_routines.dart (spec: embroidery_module/application/
 * scramble_routines.json); it becomes the live path when nothing reaches the
 * old addresses any more.
 */

#include "app.h"

/* Four 256-entry substitution tables, laid end to end from H'22FF62: one per
 * byte of the index. They are original data, left where the dump has them --
 * above the rebuilt image, so mergeapp does not touch them. */
static const u8 *const SBOX = (const u8 *)0x0022FF62UL;

/* Eight round words in RAM, set up before the transform runs. */
static const volatile u32 *const ROUND_KEY = (const volatile u32 *)0x00021F8CUL;

/* H'200300 / H'200340. One round: form a 32-bit index, look its four bytes up
 * -- one in each table -- assemble the results into a word, rotate it left by
 * three, and hand it back to be folded into a half. */
static u32 scramble_step(u32 index)
{
    u8 b0 = index & 0xFF;
    u8 b1 = (index >> 8) & 0xFF;
    u8 b2 = (index >> 16) & 0xFF;
    u8 b3 = (index >> 24) & 0xFF;

    u32 v = ((u32)SBOX[0x100 + b2] << 24)
          | ((u32)SBOX[0x200 + b1] << 16)
          | ((u32)SBOX[0x300 + b0] << 8)
          |  (u32)SBOX[0x000 + b3];

    return (v << 3) | (v >> 29);   /* ROTL.L x3 */
}

/* H'200380. The transform. It reads a 64-bit block as two halves, runs the
 * round eight times forward through the round words and then three times back
 * through them -- 32 rounds -- each round adding a round word to the other
 * half, scrambling it, and folding the result in, then writes the halves
 * back. block[0] is the low longword at the pointer, block[1] the next. */
void block_scramble(u32 *block)
{
    u32 x = block[0];   /* @ER6      */
    u32 y = block[1];   /* @(4,ER6)  */

    /* forward: round words 0..7, alternating which half is folded */
    x ^= scramble_step(ROUND_KEY[0] + y);
    y ^= scramble_step(ROUND_KEY[1] + x);
    x ^= scramble_step(ROUND_KEY[2] + y);
    y ^= scramble_step(ROUND_KEY[3] + x);
    x ^= scramble_step(ROUND_KEY[4] + y);
    y ^= scramble_step(ROUND_KEY[5] + x);
    x ^= scramble_step(ROUND_KEY[6] + y);
    y ^= scramble_step(ROUND_KEY[7] + x);

    /* then three passes back through the round words, 7..0 */
    for (int r = 0; r < 3; r++) {
        x ^= scramble_step(ROUND_KEY[7] + y);
        y ^= scramble_step(ROUND_KEY[6] + x);
        x ^= scramble_step(ROUND_KEY[5] + y);
        y ^= scramble_step(ROUND_KEY[4] + x);
        x ^= scramble_step(ROUND_KEY[3] + y);
        y ^= scramble_step(ROUND_KEY[2] + x);
        x ^= scramble_step(ROUND_KEY[1] + y);
        y ^= scramble_step(ROUND_KEY[0] + x);
    }

    block[0] = x;
    block[1] = y;
}

/* H'200488. CRC-16 with polynomial H'8005, most-significant bit first, no
 * reflection and no final xor. The count comes in on the stack in the
 * original; here it is a plain argument. Returns the 16-bit remainder.
 *
 * The loop reads a byte before it tests the count, so it runs the body once
 * before the first check: a count of zero is not "no bytes" but 65536 of
 * them, the 16-bit counter wrapping past zero. That is reproduced here with
 * a do-while over a 16-bit counter, not a while, so the two agree on that
 * edge as well. */
u16 crc16(const u8 *buf, u16 count)
{
    u16 crc = 0;

    do {
        crc ^= (u16)(*buf++) << 8;
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 0x8000)
                crc = (u16)((crc << 1) ^ 0x8005);
            else
                crc = (u16)(crc << 1);
        }
    } while (--count != 0);

    return crc;
}
