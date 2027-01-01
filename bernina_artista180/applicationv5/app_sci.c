/* The artista 180 application, rebuilt in C: SCI0: the embroidery module's
 * link, and its three interrupts.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* ---- SCI0, the embroidery module's link -------------------------------
 * Three interrupts -- receive error, receive full, transmit empty -- and
 * about 3,900 instructions of protocol behind them. The link is 57600 baud
 * on channel 0, half duplex, and everything about it lives in H'11F29E
 * upwards:
 *
 *   H'11F29E  the link state: 0 idle, 1 sending, 2 sending the checksum,
 *             3 and 4 turning the line round, 5 a retry, 6 a timeout,
 *             7 abandon, 8 the answer arrived
 *   H'11F29F  how many times round the loop this state has been
 *   H'11F2A1  which message is being sent, and the switch key for it
 *   H'11F2A2  its sub-code, which for message 5 is a second switch key
 *   H'11F2A3  the byte about to go out
 *   H'11F2A4  the running sum of everything sent, which is the checksum
 *   H'11F2A6  which byte of the message this is
 *   H'11F2A8  how many bytes the message has
 *   H'11F2B5  the retry count
 *   H'11F2B6  the receive state
 *   H'11F2B9  which message came back, and the switch key for it
 *   H'11F2BA  its sub-code, and a second switch key
 *   H'11F2BB  the byte that just arrived
 *
 * A frame is one byte of "message and sub-code" packed as (message << 4) |
 * sub-code, then the payload, then the sum. Every message is laid out the
 * same way, and what changes between them is only where the payload is read
 * from and how long it is.
 */

/* ---- message 3's "the frame moved" flag -------------------------------
 * NEW IN V5. The two generations put the same fact in the same nibble by
 * different means, and the module reads it by different means too.
 *
 *   V3  ORs bit 3 into the parameter and clears it with an AND, leaving
 *       the nibble's other bits as whatever the message before set. Its
 *       module takes bit 3 out and bit 0 separately.
 *   V1  ASSIGNS the whole nibble: H'0C to say the frame moved and nought
 *       to say it did not. Every one of its eight direction handlers does
 *       MOV.B #H'0C and a store (H'23682E and its seven siblings), and its
 *       module compares the whole byte against H'0C.
 *
 * H'0C has bit 3 set and nought has it clear, so a V1 module and a V3 one
 * would both read the move right from V1's values -- but V1's assignment
 * flattens bits 0 to 2, which a V3 module reads as meaning of their own.
 * So each generation gets its own form. rx_frame_done's case 3 is the
 * other half of this.
 */
void link_param_move_set(void)
{
    if (module_link_v1()) REG8(0x0011F2A2UL)  = 0x0C;
    else                  REG8(0x0011F2A2UL) |= 0x08;
}

void link_param_move_clear(void)
{
    if (module_link_v1()) REG8(0x0011F2A2UL)  = 0x00;
    else                  REG8(0x0011F2A2UL) &= (u8)~0x08;
}

/* H'2350AE. Start sending. The message is already in H'11F2A1; this clears
 * the running state, works out which of the panel's four "busy" bits to
 * raise for it, and turns the transmitter and its interrupt on. */
void link_send_start(void)
{
    REG8(0x11F2A4UL) = 0x00;
    REG16(0x11F2A6UL) = 0x0000;
    REG8(0x11F2A0UL) = 0x00;

    if (REG8(0x11F29EUL) == 0) {
        REG8(0x11F29EUL) = 0x01;
        REG16(0x11F2A8UL) = 0x0000;
        REG8(0x11F29FUL) = 0x00;   /* the register was just zeroed for A8 */

        switch (REG8(0x11F2A1UL)) {
        case 0x03:
            if (REG8(0x11A616UL) == 0) REG8(0x114D50UL) |= 0x01;
            break;
        case 0x04:
        case 0x01:
            REG8(0x114D50UL) |= 0x02;
            break;
        case 0x0D:
            if (REG8(0x11F2A2UL) != 0) REG8(0x114D50UL) |= 0x20;
            break;
        default:
            break;
        }
    }

    SCR0 |= 0x20;   /* transmit enable */
    SCR0 |= 0x80;   /* transmit interrupt enable */
}

/* H'23514A. Stop sending, and put the line back the way the receiver wants
 * it: bits 0 and 1 of P9DR are the direction control. */
void link_send_stop(void)
{
    SCR0 &= (u8)~0x80;
    P9DR = (u8)(P9DR | 0x03);
}

/* H'2351C4. The twelve bytes at H'11A612 cleared, one at a time. */
void link_clear_11A612(void)
{
    u8 i;

    for (i = 0; i < 0x0C; i++) REG8(0x0011A612UL + i) = 0x00;
}

/* H'2351F4. A wait of [units], each about H'1A9 turns of an empty loop, with
 * the host link serviced between them so a download is not starved. */
void link_delay(u16 units)
{
    volatile u16 outer = units;

    while (outer != 0) {
        volatile u16 inner = 0x01A9;

        outer--;
        while (inner != 0) inner--;
        rom_host_service();
    }
}

/* H'23521E, H'235230, H'235242, H'235254. Four byte-gap delays, counted in
 * a register and nothing else. The first two are the same hundred turns
 * written out twice.
 *
 * CORRECTED IN V5.02. The count has to be in a register: these are the
 * original's own four instructions. A volatile local is in external RAM,
 * which is eight bits wide and three states a byte, and that made a turn
 * more than twice as long. All of it is spent inside the transmit interrupt,
 * once a byte, so a long message kept the processor for twice the time --
 * see isr_41 for what that did. */
static void link_gap(u16 turns)
{
    __asm__ volatile("1:\n\t"
                     "mov.w %T0,%T0\n\t"
                     "beq   2f\n\t"
                     "dec.w #1,%T0\n\t"
                     "bra   1b\n"
                     "2:"
                     : "+r"(turns) :: "cc");
}

void link_gap_100(void)  { link_gap(0x0064); }
void link_gap_100b(void) { link_gap(0x0064); }
void link_gap_10(void)   { link_gap(0x000A); }
void link_gap_350(void)  { link_gap(0x015E); }

/* H'235282 and H'235296. Two pairs of bytes in the module's shared area. */
void link_clear_0FFC18(void)
{
    REG8(0x000FFC19UL) = 0x00;
    REG8(0x000FFC18UL) = 0x00;
}

void link_clear_0FFC16(void)
{
    REG8(0x000FFC17UL) = 0x00;
    REG8(0x000FFC16UL) = 0x00;
}

/* ---- the receive-error interrupt --------------------------------------
 * H'233BE4. Framing, parity and overrun all come here.
 *
 * While a message is on its way in, an error costs one byte: the count goes
 * up and the length comes down. In receive states 2 and 4 -- the module
 * answering -- the whole exchange is abandoned and restarted at state 8.
 *
 * The interesting part is the third block. When the link is in state 4 and
 * the receiver is idle, a framing error on an otherwise silent line is how
 * the machine works out whether a module is plugged in at all: it counts the
 * one bits in whatever RDR holds, and more than four of them means the line
 * is idling high with nothing on it.
 */
void isr_sci0_eri_body(void)
{
    u8 ones, i, v;

    if (REG8(0x11F2B6UL) == 0x01) {
        REG16(0x11F2BEUL) = (u16)(REG16(0x11F2BEUL) + 1);
        REG8(0x11F2BCUL) = (u8)(REG8(0x11F2BCUL) - 1);
        REG16(0xFFFF72UL) = 0x0000;
    }

    if (REG8(0x11F2B6UL) == 0x02 || REG8(0x11F2B6UL) == 0x04) {
        REG16(0x11F2BEUL) = 0x0000;
        REG8(0x11F2B6UL) = 0x01;
        REG8(0x11F2BCUL) = 0x00;
        REG16(0xFFFF72UL) = 0x0000;
        REG8(0x11F29EUL) = 0x08;
        REG8(0x11F2B3UL) = 0xFF;
        SSR0 &= (u8)~0x40;
        link_send_start();
    }

    if (REG8(0x11F29EUL) == 0x04 && REG8(0x11F2B6UL) == 0x00) {
        REG8(0xFFFF60UL) &= (u8)~0x02;
        REG16(0xFFFF72UL) = 0x0000;
        SSR0 &= (u8)~0x40;

        REG8(0x11F2BBUL) = RDR0;
        ones = 0;
        for (i = 0; i < 0x08; i++) {
            v = REG8(0x11F2BBUL);
            if (v & 0x01) ones++;
            REG8(0x11F2BBUL) = (u8)(v >> 1);
        }

        REG8(0x11F29EUL) = (u8)((ones > 0x04) ? 0x05 : 0x06);
        link_send_start();
    }

    if (SSR0 & 0x10) REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x04);
    if (SSR0 & 0x20) REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x01);

    SSR0 &= (u8)~0x20;
    SSR0 &= (u8)~0x10;
    SSR0 &= (u8)~0x08;
}

/* ---- the transmit interrupt -------------------------------------------
 * H'2324DA. One byte goes out per interrupt, and which byte it is comes out
 * of the message number in H'11F2A1 and the index in H'11F2A6.
 *
 * Every message starts with the same byte -- the number in the high nibble
 * and the sub-code in the low -- and ends by setting the state to 2, which
 * is how the head of the handler knows to send the checksum next. Between
 * them each message has its own payload, and that is all that differs.
 *
 * The long ones are block transfers: H'11F29F counts which 512-byte block
 * this is, the length that goes out is what is left of the whole thing, and
 * the payload is read straight out of the buffer the pattern lives in.
 */

/* The first byte of a frame. */
static void tx_head_byte(void)
{
    REG8(0x11F2A3UL) = (u8)((u8)(REG8(0x11F2A1UL) << 4) | REG8(0x11F2A2UL));
}

/* Where in the transfer this block starts: the block number doubled as a
 * byte and then put in the high half, so H'200 per block -- and a block
 * number of H'80 or more wraps rather than overflowing. */
static u16 tx_block_offset(void)
{
    return (u16)((u16)(u8)(REG8(0x11F29FUL) << 1) << 8);
}

/* Whatever is left of the transfer, capped at one block. */
static void tx_length_left(u16 total)
{
    u16 left = (u16)(total - tx_block_offset());

    REG16(0x11F2A8UL) = left;
    if (left > 0x0200) {
        left = 0x0200;
        REG16(0x11F2A8UL) = left;
    }
    REG8(0x11F2A3UL) = REG8(0x11F2A8UL);   /* the high byte */
}

/* H'233BAE, and its copy at H'2339F0. The byte out, into the checksum, TDRE
 * cleared, and on to the next index. */
static void tx_byte_out(void)
{
    const u8 b = REG8(0x11F2A3UL);

    TDR0 = b;
    REG8(0x11F2A4UL) = (u8)(REG8(0x11F2A4UL) + b);
    SSR0 &= (u8)~0x80;
    REG16(0x11F2A6UL) = (u16)(REG16(0x11F2A6UL) + 1);
}

/* Message 9. One byte and nothing else. */
static void tx_msg_09(void)
{
    if (REG16(0x11F2A6UL) == 0x0000) {
        tx_head_byte();
        REG8(0x11F29EUL) = 0x02;
    }
}

/* Message 11. Four bytes from H'11A636. */
static void tx_msg_0B(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x0002;
        link_gap_100();
    } else if (i <= 0x0004) {
        REG8(0x11F2A3UL) = REG8(0x0011A635UL + i);
        link_gap_100();
        if (i == 0x0004) REG8(0x11F29EUL) = 0x02;
    }
}

/* Message 1. A pattern's H'12-byte record, chosen by H'11A660. */
static void tx_msg_01(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x0012;
        link_gap_100();
    } else if (i == 0x0001) {
        REG8(0x11F2A3UL) = REG8(0x11A660UL);
        link_gap_100();
    } else {
        const u32 at = 0x0011A41AUL
                     + (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x11A660UL))
                     + (u32)(u16)(i - 2);

        REG32(0x11F2AAUL) = at;
        REG8(0x11F2A3UL) = REG8(at);
        if ((u16)(i - 1) == REG16(0x11F2A8UL)) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* ---- the slot record: V1's eleven bytes against V3's sixteen ----------
 * NEW IN V5. Message 2 carries the slot record -- the stitch settings for
 * the pattern in the slot H'11A660 names -- and it is the one message whose
 * PAYLOAD LAYOUT, not just its length, differs between the generations.
 * This is the table difference the whole V1 mode turns on.
 *
 * The record is sixteen bytes on a stride of sixteen here, and eleven bytes
 * on a stride of twelve in the V1.47 machine (H'1158FE + slot * H'0C, which
 * is a MULXU by H'0C in V1's image and not a shift). The module keeps it
 * verbatim in its second item table -- H'02001C + idx * 16 in a V3 module,
 * H'020002 + idx * 12 in a V1 one -- so the wire layout is the module's
 * layout and the fields have to line up.
 *
 *   wire   V1 record  this build       what it is
 *   ----   ---------  ---------------  ---------------------------------
 *    2       +0        +0              scale across, * 2 / 100
 *    3       +1        +1              scale down
 *    4       +2        +2              --
 *    5       +3        +3              --
 *    6       +4        +4              (its default is H'5C in V1,
 *                                       H'5F here -- a value, not a
 *                                       layout difference, and the slot
 *                                       is the machine's to set)
 *    7       +5        +5              mirrored
 *    8       +6        +6              turned, * 5 - 180 degrees
 *    9       +7        +7              --
 *   10       +8        +8              --
 *   11       +9        +H'0C..+H'0D    PLACEMENT ACROSS -- see below
 *   12       +H'0A     +H'0E..+H'0F    PLACEMENT DOWN
 *    --      --        +9, +H'0A, +H'0B   no V1 counterpart: dropped
 *
 * The placement pair is the find. Both generations add it to half the hoop
 * and test the pattern's four corners against the hoop's own width and
 * height, so the units are the same on both sides -- but
 *
 *   V1  (module_hoop_fits at H'232F72/H'232F94) reads it as two SIGNED
 *       BYTES at record +9 and +H'0A and multiplies by TEN;
 *   V3  (H'244F14) reads it as two SIGNED WORDS at record +H'0C and
 *       +H'0E and multiplies by FIVE.
 *
 * Same quantity, half the step, a quarter of the width. So converting is a
 * halving one way and a doubling the other, and the range narrows to the
 * +-127 * 10 a signed byte can say. A placement past that is clamped, which
 * is the most a V1 module can be told; the alternative is to send it a
 * wrapped byte and have it move the frame somewhere else entirely.
 *
 * Nothing above is guessed from one side: V1's offsets are attested by
 * module_hoop_fits and module_design_draw reading the same pair, by
 * stitch_reset_current clearing +9 and +H'0A as bytes where this build
 * clears +H'0C and +H'0E as words, and by H'119F72/H'119F74 -- V3's own
 * addresses for the pair -- appearing nowhere in V1's image.
 */
#define SLOT_PLACE_X  0x0CU     /* this build's placement words */
#define SLOT_PLACE_Y  0x0EU
#define V1_SLOT_LEN   0x000BU   /* eleven bytes on the wire */
#define V3_SLOT_LEN   0x0010U

static u32 slot_record(void)
{
    return 0x0011A25AUL
         + (u32)(long)(short)(u16)((u16)REG8(0x11A660UL) << 4);
}

/* This build's placement word as the signed byte a V1 module wants. */
static u8 slot_place_to_v1(u32 at)
{
    short v = (short)REG16(at);

    v = (short)(v / 2);                 /* step ten, not five */
    if (v >  127) v =  127;
    if (v < -128) v = -128;
    return (u8)v;
}

/* The way back, for a record a V1 module sends us. */
static u16 slot_place_from_v1(u8 b)
{
    return (u16)(short)((short)(signed char)b * 2);
}

/* Which byte of the record goes out as wire byte [i], in V1's layout.
 * [out_at] takes the address it came from, for the H'11F2AA bookkeeping
 * that every other message keeps. */
static u8 slot_byte_v1(u16 i, u32 *out_at)
{
    const u32 rec = slot_record();
    const u16 off = (u16)(i - 2);

    if (off <= 0x08) {
        *out_at = rec + (u32)off;
        return REG8(*out_at);
    }
    if (off == 0x09) {
        *out_at = rec + SLOT_PLACE_X;
        return slot_place_to_v1(*out_at);
    }
    *out_at = rec + SLOT_PLACE_Y;       /* off == H'0A, the last byte */
    return slot_place_to_v1(*out_at);
}

/* Message 2. A pattern's H'10-byte block at H'11A25A -- H'0B bytes in V1's
 * layout when a V1 module is on the link. */
static void tx_msg_02(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = module_link_v1() ? V1_SLOT_LEN : V3_SLOT_LEN;
        link_gap_100();
    } else if (i == 0x0001) {
        REG8(0x11F2A3UL) = REG8(0x11A660UL);
        link_gap_100();
    } else if (REG16(0x11F2A8UL) == V1_SLOT_LEN) {
        /* Which LAYOUT is decided by the length already announced, not by
         * asking again. The module's identity could in principle arrive
         * between index 0 and the last byte -- it cannot in practice, the
         * link being half duplex and every sender of this message sitting
         * behind module_identify -- and a frame whose length says eleven
         * and whose bytes are drawn from the sixteen-byte layout would be
         * worse than either. V3's length is never H'0B, so the test is
         * exact. */
        u32 at = 0;

        REG8(0x11F2A3UL) = slot_byte_v1(i, &at);
        REG32(0x11F2AAUL) = at;
        if ((u16)(i - 1) == REG16(0x11F2A8UL)) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    } else {
        const u32 at = slot_record() + (u32)(u16)(i - 2);

        REG32(0x11F2AAUL) = at;
        REG8(0x11F2A3UL) = REG8(at);
        if ((u16)(i - 1) == REG16(0x11F2A8UL)) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* Message 3. Twelve bytes from H'11A612, and the panel told the link is
 * busy. The gap after each byte is longer while H'11A61A is H'10 or more. */
static void tx_msg_03(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x000C;
        link_gap_100();
        REG8(0x114D50UL) |= 0x01;
    } else if (i == 0x0001) {
        REG32(0x11F2AAUL) = 0x0011A611UL + i;
        REG8(0x11F2A3UL) = REG8(0x0011A611UL + i);
        if (REG8(0x11A61AUL) >= 0x10) link_gap_350();
        else                          link_gap_100();
    } else {
        REG32(0x11F2AAUL) = 0x0011A611UL + i;
        REG8(0x11F2A3UL) = REG8(0x0011A611UL + i);
        if (REG16(0x11F2A8UL) == i) {
            REG8(0x11F29EUL) = 0x02;
            link_gap_100();
        } else {
            link_gap_10();
        }
    }
}

/* Messages 4 and 6. One byte each. */
static void tx_msg_04(void)
{
    if (REG16(0x11F2A6UL) == 0x0000) {
        tx_head_byte();
        REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* Message 7. Eight bytes of machine state from H'114D4C, or twelve when bit
 * 5 of H'114D51 is up. */
static void tx_msg_07(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x0008;
        /* V5: the twelve-byte form is V3's. A V1 module's command 7
         * handler stores a flat eight bytes and reads no flag, so the four
         * extra would run past its status block and be taken as the
         * checksum. Eight always, with a V1 module on the link. */
        if (!module_link_v1() && (REG8(0x114D51UL) & 0x20)) {
            REG16(0x11F2A8UL) = (u16)(REG16(0x11F2A8UL) + 0x0004);
        }
        link_gap_100();
    } else {
        REG32(0x11F2AAUL) = 0x00114D4BUL + i;
        REG8(0x11F2A3UL) = REG8(0x00114D4BUL + i);
        if (REG16(0x11F2A8UL) == i) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* Message 8. Three bytes from H'11A661, and its sub-code comes from the low
 * nibble of H'114D5C rather than from H'11F2A2. */
static void tx_msg_08(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        const u8 sub = (u8)(REG8(0x114D5CUL) & 0x0F);

        REG8(0x11F2A2UL) = sub;
        REG8(0x11F2A3UL) = (u8)((u8)(REG8(0x11F2A1UL) << 4) | sub);
        link_gap_100();
    } else if (i <= 0x0003) {
        REG8(0x11F2A3UL) = REG8(0x0011A660UL + i);
        if (i == 0x0003) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* Message 12. H'15 bytes from H'104043, with the first two named.
 *
 * V5: the block is H'0F bytes to a V1 module, not H'15. V3 lengthened it --
 * the module's command C handler takes 21 bytes into H'028244 where V1's
 * takes 15 into H'0281F0 -- and the two named bytes in front of it are the
 * same two on both sides (module H'028244/H'028245 in V3,
 * H'028201/H'028202 in V1, named by the same instructions in both images).
 *
 * INFERRED, and the one place in this file that is: the six bytes V3 added
 * are taken to be at the END of the block, so a V1 module gets the first
 * fifteen. That follows from the block having been lengthened rather than
 * rearranged, but no reading of either image pairs the fields inside it,
 * and the V1 module's own two named bytes sit ABOVE its block where V3's
 * sit below -- so what V1 keeps at H'028201/H'028202 is not known. If this
 * message turns out to be the one that misbehaves with a V1 module, this
 * assumption is where to look first. */
static void tx_msg_0C(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = module_link_v1() ? 0x000F : 0x0015;
        link_gap_100();
    } else if (i == 0x0001) {
        REG8(0x11F2A3UL) = REG8(0x00104044UL);
        link_gap_100();
    } else if (i == 0x0002) {
        REG8(0x11F2A3UL) = REG8(0x00104045UL);
        link_gap_100();
    } else {
        REG32(0x11F2AAUL) = 0x00104043UL + i;
        REG8(0x11F2A3UL) = REG8(0x00104043UL + i);
        if ((u16)(i - 2) == REG16(0x11F2A8UL)) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* Message 13. H'14 bytes from H'104C79. */
static void tx_msg_0D(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x0014;
        link_gap_100();
    } else {
        REG32(0x11F2AAUL) = 0x00104C79UL + i;
        REG8(0x11F2A3UL) = REG8(0x00104C79UL + i);
        if (REG16(0x11F2A8UL) == i) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
    }
}

/* Message 14. One byte, and then the whole exchange is dropped: the second
 * time round it clears everything and stops the transmitter without sending
 * anything at all. Returns 0 when nothing is to go out. */
static int tx_msg_0E(void)
{
    if (REG16(0x11F2A6UL) == 0x0000) {
        tx_head_byte();
        link_gap_100();
        return 1;
    }

    REG16(0x11F2A6UL) = 0x0000;
    REG8(0x11F29FUL) = 0x00;
    REG8(0x11F2A2UL) = 0x00;
    link_gap_100();
    link_send_stop();
    REG8(0x11F29EUL) = 0x00;
    return 0;
}

/* ---- message 5, the block transfers -----------------------------------
 * H'232CD6. Fourteen of them, chosen by the sub-code in H'11F2A2. They all
 * have the same three-byte preamble -- the header, then the length of this
 * block high byte and low -- and then up to H'200 bytes of payload.
 */

/* The common tail of a block: one byte out of [base], and the state moved on
 * when the last of the block has gone. [bias] is where the payload starts in
 * the index, which is 3 for most of them and 4 for the one with an extra
 * byte in front. */
static void tx_block_byte(u32 base, u16 bias)
{
    const u16 i  = REG16(0x11F2A6UL);
    const u32 at = base + (u32)(u16)(tx_block_offset() + i - bias);

    REG32(0x11F2AAUL) = at;
    REG8(0x11F2A3UL) = REG8(at);
    if ((u16)(i - (u16)(bias - 1)) == REG16(0x11F2A8UL)) {
        REG8(0x11F29EUL) = 0x02;
    }
}

/* The low byte of the length, and the end of a transfer that has none. */
static void tx_length_low(void)
{
    REG8(0x11F2A3UL) = REG8(0x11F2A9UL);
    if (REG16(0x11F2A8UL) == 0) REG8(0x11F29EUL) = 0x02;
}

/* Sub-codes 1 and 2: a fixed-length buffer. */
static void tx_blk_fixed(u16 total, u32 base)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
    } else if (i == 0x0001) {
        tx_length_left(total);
    } else if (i == 0x0002) {
        tx_length_low();
    } else {
        tx_block_byte(base, 3);
    }
    link_gap_100();
}

/* Sub-code 3. The length is a stitch count out of H'0FFE80, capped at H'1B,
 * multiplied by the two bytes at H'100282 and H'100283 and with H'AE of
 * header added -- and if that comes to more than H'3DB6 it is clamped and
 * the panel is told the pattern was too big. */
static void tx_blk_sub3(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
    } else if (i == 0x0001) {
        const u8 b = REG8(0x000FFE80UL);
        u16 n = (u16)((b > 0x1B) ? 0x001B : (u16)b);
        u32 prod;
        u16 total;

        REG16(0x11F2A8UL) = n;
        prod = (u32)(u16)((u16)REG8(0x00100282UL) *
                          (u16)REG8(0x00100283UL)) * (u32)n;
        total = (u16)((u16)prod + 0x00AE);
        REG16(0x11F2A8UL) = total;
        if (total > 0x3DB6) {
            total = 0x3DB6;
            REG16(0x11F2A8UL) = total;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        }
        tx_length_left(total);
        link_gap_100();
    } else if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
    } else {
        tx_block_byte(0x00100280UL, 3);
        link_gap_100b();
    }
}

/* ---- sub-code 4's header, eight bytes here and six in V1 --------------
 * NEW IN V5. This is the other structural difference, and unlike message
 * 2's it is an insertion rather than a relayout.
 *
 * V3 sends eight header bytes, V1 six, and V1's six are V3's with bytes 4
 * and 5 taken out:
 *
 *   wire  this build         V1 (H'22(9B0E)/H'229B0E table of SEVEN)
 *   ----  ----------------   ---------------------------------------
 *    1    length high        length high
 *    2    length low         length low
 *    3    H'11F2B4           H'11EED6   -- the plane, same field
 *    4    H'11F2CE  (high)   ABSENT     \  the 16-bit total V3 added;
 *    5    H'11F2CF  (low)    ABSENT     /  module H'0208B6
 *    6    H'1040BE           H'0FFFFC   -- width
 *    7    H'1040BF           H'0FFFFD   -- height
 *    8    H'1040C0           H'0FFFFE   -- the byte that also lands in
 *                                          the panel's busy byte
 *
 * The length and the payload offset are worked out differently because of
 * it. V1 has no 16-bit total, so it multiplies the two size bytes:
 * H'22(9B..) does MULXU on H'0FFFFC and H'0FFFFD and takes the block
 * offset off that, and addresses the payload at that product TIMES the
 * plane byte -- one plane's worth per plane. V3 generalised the pair into
 * a running total: rx_blk_sub4_arrived adds H'11F2CE to H'11F2CC after
 * every block and the offset comes from the accumulator. With one plane
 * per block the two are the same sum, which is what makes the mapping
 * believable.
 *
 * The index bias follows the header length: nine here, seven in V1, since
 * the payload starts one past the last header byte either way.
 *
 * (V1's own rx_blk_sub4 in applicationv1 still biases by NINE while its
 * end test uses six -- so its first payload byte lands two below the
 * block. Its transmit side uses seven and is self-consistent. That looks
 * like an unconverted leftover in that tree rather than something V1 does;
 * this build uses seven on both sides, which is the shape the frame has.)
 */
static void tx_blk_sub4(void)
{
    const u16 i = REG16(0x11F2A6UL);
    const u8  v1 = module_link_v1();
    const u16 bias = v1 ? 7 : 9;

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
        return;
    }

    if (i == 0x0001) {
        /* The total: V1's product of the two size bytes, or V3's own
         * 16-bit field. */
        const u16 total = v1
            ? (u16)((u16)REG8(0x001040BEUL) * (u16)REG8(0x001040BFUL))
            : REG16(0x11F2CEUL);
        u16 left = (u16)(total - tx_block_offset());

        REG16(0x11F2A8UL) = left;
        if (left > 0x0200) {
            left = 0x0200;
            REG16(0x11F2A8UL) = left;
        }
        REG8(0x11F2A3UL) = (u8)(left >> 8);
        link_gap_100();
        return;
    }

    if (i == 0x0002) {
        REG8(0x11F2A3UL) = REG8(0x11F2A9UL);
        /* V1 ends the frame here when there is nothing to send. V3 has no
         * test at this index: it catches a zero length at the first payload
         * byte instead, which in V1's shorter header is five bytes later --
         * five bytes a V1 module is not expecting. Found by
         * tools/v1_differential.dart; the V3 arm is untouched. */
        if (v1 && REG16(0x11F2A8UL) == 0) REG8(0x11F29EUL) = 0x02;
        link_gap_100();
        return;
    }
    if (i == 0x0003) {
        REG8(0x11F2A3UL) = REG8(0x11F2B4UL);
        link_gap_100();
        return;
    }

    if (!v1) {
        if (i == 0x0004) {
            REG8(0x11F2A3UL) = REG8(0x11F2CEUL);
            link_gap_100();
            return;
        }
        if (i == 0x0005) {
            REG8(0x11F2A3UL) = REG8(0x11F2CFUL);
            link_gap_100();
            return;
        }
    }

    /* Bytes 6, 7, 8 here; 4, 5, 6 in V1 -- the three that follow whatever
     * header came before them. */
    if (i == (u16)(bias - 3)) {
        REG8(0x11F2A3UL) = REG8(0x001040BEUL);
        link_gap_100();
        return;
    }
    if (i == (u16)(bias - 2)) {
        REG8(0x11F2A3UL) = REG8(0x001040BFUL);
        link_gap_100();
        return;
    }
    if (i == (u16)(bias - 1)) {
        REG8(0x11F2A3UL) = REG8(0x001040C0UL);
        link_gap_100();
        return;
    }

    if (REG16(0x11F2A8UL) == 0) {
        REG8(0x11F29EUL) = 0x02;
        link_gap_100();
        return;
    }

    {
        u32 off = (u32)REG8(0x11F29FUL);
        u32 at, end;
        int n;

        for (n = 0; n < 9; n++) off <<= 1;      /* the block, times H'200 */
        off += (u32)(u16)i;
        off -= (u32)bias;

        /* The base: V1's plane product, or V3's running accumulator. */
        at = v1
            ? (u32)((u32)(u16)((u16)REG8(0x001040BEUL)
                               * (u16)REG8(0x001040BFUL))
                    * (u32)REG8(0x11F2B4UL)) + off
            : (u32)REG16(0x11F2CCUL) + off;
        REG32(0x11F2D0UL) = off;
        end = REG32(0x11F2AEUL);
        at += end;
        end += 0x00010000UL;
        REG32(0x11F2AAUL) = at;
        if (end < at) REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);

        REG8(0x11F2A3UL) = REG8(at);
        if ((u16)(i - (u16)(bias - 1)) == REG16(0x11F2A8UL)) {
            REG8(0x11F29EUL) = 0x02;
        }
        link_gap_100b();
    }
}

/* Sub-code 5. Four named bytes, and a length that is the two bytes at
 * H'1040BC multiplied together plus five. */
static void tx_blk_sub5(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
    } else if (i == 0x0001) {
        u16 total = (u16)((u16)((u16)REG8(0x001040BCUL) *
                                (u16)REG8(0x001040BDUL)) + 0x0005);

        REG16(0x11F2A8UL) = total;
        if (total > 0x0BBD) {
            total = 0x0BBD;
            REG16(0x11F2A8UL) = total;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        }
        tx_length_left(total);
        link_gap_100();
    } else if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
    } else if (i == 0x0003) {
        REG8(0x11F2A3UL) = REG8(0x001040C0UL);
        link_gap_100();
    } else {
        tx_block_byte(0x001040BCUL, 4);
        link_gap_100b();
    }
}

/* Sub-code 6. The same eight-or-twelve bytes of machine state as message 7. */
static void tx_blk_sub6(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x0008;
        if (REG8(0x114D51UL) & 0x20) {
            REG16(0x11F2A8UL) = (u16)(REG16(0x11F2A8UL) + 0x0004);
        }
    } else {
        REG32(0x11F2AAUL) = 0x00114D4BUL + i;
        REG8(0x11F2A3UL) = REG8(0x00114D4BUL + i);
        if (REG16(0x11F2A8UL) == i) REG8(0x11F29EUL) = 0x02;
    }
    link_gap_100();
}

/* Sub-code 7. The length is not known in advance: the buffer at H'104D48 is
 * scanned two bytes at a time for the pair H'80 H'81, which is the end of
 * the pattern, and the length is however far that was -- or a whole block if
 * it is not in this one. H'11F2B2 remembers that the marker landed exactly
 * on a block boundary, so the next block does not scan again.
 *
 * H'11F53A is how much of the buffer is real; a block that starts past that
 * sends nothing and raises the "too big" bit. */
static void tx_blk_sub7(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
        return;
    }

    if (i == 0x0001) {
        u32 at, end;

        REG16(0x11F2A8UL) = 0x0000;

        if (REG8(0x11F2B2UL) == 0x01) {
            REG8(0x11F2B2UL) = 0x00;
        } else {
            u16 n = 0;

            while (n < 0x0200) {
                u32 a = 0x00104D48UL + (u32)(u16)(tx_block_offset() + n);
                u8  b;

                REG32(0x11F2AAUL) = a;
                b = REG8(a);
                REG8(0x11F2A3UL) = b;

                if (b == 0x80) {
                    a = 0x00104D48UL +
                        (u32)(u16)(tx_block_offset() + n + 1);
                    REG32(0x11F2AAUL) = a;
                    b = REG8(a);
                    REG8(0x11F2A3UL) = b;
                    if (b == 0x81) {
                        REG16(0x11F2A8UL) =
                            (u16)(REG16(0x11F2A8UL) + 2);
                        if (REG16(0x11F2A8UL) == 0x0200) {
                            REG8(0x11F2B2UL) = 0x01;
                        }
                        break;
                    }
                }
                REG16(0x11F2A8UL) = (u16)(REG16(0x11F2A8UL) + 2);
                n = (u16)(n + 2);
            }
        }

        at  = 0x00104D48UL + (u32)(long)(short)tx_block_offset();
        end = REG32(0x11F53AUL) + 0x00104D48UL;
        REG32(0x11F2AAUL) = at;
        if (end < at) {
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
            REG16(0x11F2A8UL) = 0x0000;
        }
        REG8(0x11F2A3UL) = REG8(0x11F2A8UL);
        return;
    }

    if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
        return;
    }

    tx_block_byte(0x00104D48UL, 3);
    link_gap_100();
}

/* Sub-code 8. A length that lives in the two bytes at H'104D46 and is capped
 * at one. */
static void tx_blk_sub8(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
    } else if (i == 0x0001) {
        u16 total = REG16(0x00104D46UL);

        REG16(0x11F2A8UL) = total;
        if (total > 0x0001) {
            total = 0x0001;
            REG16(0x11F2A8UL) = total;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        }
        tx_length_left(total);
    } else if (i == 0x0002) {
        tx_length_low();
    } else {
        tx_block_byte(0x00104D49UL, 3);
    }
    link_gap_100();
}

/* Sub-codes 9, 12, 13 and 14: four short fixed blocks. */
static void tx_blk_short(u16 total, u32 base, u16 bias)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = total;
    } else {
        const u32 at = base + (u32)(u16)(i - bias);

        REG32(0x11F2AAUL) = at;
        REG8(0x11F2A3UL) = REG8(at);
        if (REG16(0x11F2A8UL) == i) REG8(0x11F29EUL) = 0x02;
    }
    link_gap_100();
}

/* Sub-code 13, which is the one that does not keep the pointer. */
static void tx_blk_sub13(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x11F2A8UL) = 0x0007;
    } else {
        REG8(0x11F2A3UL) = REG8(0x00104C90UL + (u32)(u16)(i - 1));
        if (REG16(0x11F2A8UL) == i) REG8(0x11F29EUL) = 0x02;
    }
    link_gap_100();
}

/* Sub-code 11. The length is H'AF for each of a count that is looked up
 * twice: the pattern's record gives an index, and H'0FFE9C gives the count.
 * The clamp here is on the H'20-bit product, not on the word. */
static void tx_blk_sub11(void)
{
    const u16 i = REG16(0x11F2A6UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
    } else if (i == 0x0001) {
        const u32 rec = 0x0011A41AUL +
            (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x11A660UL));
        const u8  n   = REG8(0x000FFE9CUL + (u32)REG8(rec));
        const u32 prod = 0x00AFUL * (u32)(u16)(n + 1);
        u16 total = (u16)prod;

        REG16(0x11F2A8UL) = total;
        /* V5: the ceiling is the size of the module's bulk area B, and V1's
         * is the LARGER of the two -- H'13880 (80,000) against V3's H'11940
         * (72,000), cut down to the low word either way. V3's limit on a V1
         * module would only truncate early, but it would truncate a design
         * the module could have taken. */
        if (module_link_v1()) {
            if (prod > 0x00013880UL) {
                total = 0x3880;
                REG16(0x11F2A8UL) = total;
                REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
            }
        } else if (prod > 0x00011940UL) {
            total = 0x1940;
            REG16(0x11F2A8UL) = total;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        }
        tx_length_left(total);
        link_gap_100();
    } else if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
    } else {
        tx_block_byte(0x0004D2D0UL, 3);
        link_gap_100b();
    }
}

/* V5: three of the fourteen sub-codes differ, and one of them does not
 * exist in a V1 module at all.
 *
 *   sub 2   H'AC bytes here, H'AA to a V1 module (module H'028E98 against
 *           H'028DC8 -- two bytes shorter)
 *   sub C   four bytes here, three to a V1 module (module H'0282AE
 *           against H'028204)
 *   sub E   sixteen bytes here; a V1 module has NO sub-code E. Its
 *           sub-command table (module H'20D0A8) has thirteen entries
 *           against V3's fourteen, so H'0E falls past the bound and the
 *           frame would be taken as something else. It is not sent.
 *
 * sub 4 and sub B are handled in their own routines above. */
static void tx_msg_05(void)
{
    const u8 v1 = module_link_v1();

    switch (REG8(0x11F2A2UL)) {
    case 0x01: tx_blk_fixed(0x0400, 0x000FFE80UL); break;
    case 0x02: tx_blk_fixed(v1 ? 0x00AA : 0x00AC, 0x00104C98UL); break;
    case 0x03: tx_blk_sub3();  break;
    case 0x04: tx_blk_sub4();  break;
    case 0x05: tx_blk_sub5();  break;
    case 0x06: tx_blk_sub6();  break;
    case 0x07: tx_blk_sub7();  break;
    case 0x08: tx_blk_sub8();  break;
    case 0x09: tx_blk_short(0x000C, 0x0011A61EUL, 1); break;
    case 0x0B: tx_blk_sub11(); break;
    case 0x0C: tx_blk_short(v1 ? 0x0003 : 0x0004, 0x001040AEUL, 1); break;
    case 0x0D: tx_blk_sub13(); break;
    case 0x0E:
        if (!v1) tx_blk_short(0x0010, 0x0011A64FUL, 0);
        break;
    default:   break;   /* including H'0A, which sends the header only */
    }
}

/* ---- message 15 -------------------------------------------------------
 * H'2339F4. Eight bytes about the pattern being stitched, and only when the
 * sub-code is 1. Everything past index 7 sends the same last byte over and
 * over, which is what ends it. */
static u32 tx_pattern_record(void)
{
    return 0x0011A41AUL +
           (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x11A660UL));
}

static u8 tx_pattern_index(void)
{
    return REG8(tx_pattern_record());
}

static void tx_msg_0F(void)
{
    if (REG8(0x11F2A2UL) != 0x01) return;

    switch (REG16(0x11F2A6UL)) {
    case 0x0000: tx_head_byte(); break;
    case 0x0001: REG8(0x11F2A3UL) = REG8(0x11A642UL); break;
    case 0x0002: REG8(0x11F2A3UL) = REG8(0x11A640UL); break;
    case 0x0003:
        REG8(0x11F2A3UL) = REG8(0x000FFE9CUL + (u32)tx_pattern_index());
        break;
    case 0x0004:
        REG8(0x11F2A3UL) = REG8(0x000FFEB8UL + (u32)tx_pattern_index());
        break;
    case 0x0005:
        REG8(0x11F2A3UL) = REG8(0x00104CCEUL +
            (u32)(long)(short)(u16)((u16)tx_pattern_index() << 1));
        break;
    case 0x0006:
        REG8(0x11F2A3UL) = REG8(0x00104CCFUL +
            (u32)(long)(short)(u16)((u16)tx_pattern_index() << 1));
        break;
    case 0x0007:
        REG8(0x11F2A3UL) = REG8(0x00104D06UL +
            (u32)(long)(short)(u16)((u16)tx_pattern_index() << 1));
        break;
    default:
        REG8(0x11F2A3UL) = REG8(0x00104D07UL +
            (u32)(long)(short)(u16)((u16)tx_pattern_index() << 1));
        REG8(0x11F29EUL) = 0x02;
        break;
    }
    link_gap_100();
}

/* ---- the transmit interrupt itself ------------------------------------- */
void isr_sci0_txi_body(void)
{
    switch (REG8(0x11F29EUL)) {
    case 0x05:
        /* A retry: start the message again, and give up after five. */
        REG8(0x11F29EUL) = 0x01;
        REG16(0x11F2A6UL) = 0x0000;
        REG8(0x11F2B5UL) = (u8)(REG8(0x11F2B5UL) + 1);
        link_delay(0x000A);
        if (REG8(0x11F2B5UL) == 0x05) {
            link_send_stop();
            REG8(0x11F2B5UL) = 0x00;
            return;
        }
        break;

    case 0x06:
        /* A timeout: another block, unless H'200 of them have gone by, in
         * which case the message is abandoned and whatever it was for is
         * put back the way it was. */
        REG8(0x11F29FUL) = (u8)(REG8(0x11F29FUL) + 1);
        REG16(0x11F2A6UL) = 0x0000;
        if (REG16(0x11F2A8UL) >= 0x0200) {
            REG8(0x11F29EUL) = 0x01;
            break;
        }
        REG8(0x11F29FUL) = 0x00;
        REG8(0x11F2A2UL) = 0x00;
        link_send_stop();
        if (REG8(0x11F2A1UL) == 0x03) {
            link_clear_11A612();
        } else if (REG8(0x11F2A1UL) == 0x06) {
            REG8(0x114D60UL) = 0xFD;
        } else if (REG8(0x11F2A1UL) == 0x07) {
            REG8(0x114D55UL) &= (u8)~0x01;
            REG8(0x114D4FUL) &= (u8)~0x01;
            REG8(0x114D4FUL) &= (u8)~0x02;
            REG8(0x114D4FUL) &= (u8)~0x40;
            REG8(0x114D4FUL) &= (u8)~0x80;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) & ~0x0002);
            REG8(0x114D52UL) = (u8)(REG8(0x114D52UL) & 0x03);
            REG8(0x114D51UL) &= (u8)~0x20;
        }
        REG8(0x11F29EUL) = 0x00;
        return;

    case 0x07:
        REG16(0x11F2A6UL) = 0x0000;
        REG8(0x11F29FUL) = 0x00;
        REG8(0x11F29EUL) = 0x00;
        link_send_stop();
        return;

    case 0x02:
        /* The checksum. */
        REG8(0x11F2A3UL) = REG8(0x11F2A4UL);
        REG8(0x11F29EUL) = 0x03;
        break;

    case 0x03:
        /* Turn the line round and wait for the answer. */
        REG8(0x11F29EUL) = 0x04;
        link_send_stop();
        REG16(0xFFFF72UL) = 0x0000;
        REG8(0xFFFF60UL) |= 0x02;
        return;

    case 0x08:
        /* Answering something that came in. */
        if (REG16(0x11F2A6UL) == 0x0000) {
            REG8(0x11F2A3UL) = REG8(0x11F2B3UL);
            link_gap_100();
        } else if (REG16(0x11F2A6UL) == 0x0001) {
            if (REG8(0x11F2B9UL) == 0x06) {
                REG8(0x114D60UL) = 0x01;
                REG8(0x114D63UL) = 0x01;
                SCR0 &= (u8)~0x40;
                rom_select_sci0();
            }
            link_send_stop();
            REG8(0x11F29EUL) = 0x00;
            return;
        }
        break;

    default:
        break;
    }

    if (REG8(0x11F29EUL) == 0x01) {
        const u8 msg = REG8(0x11F2A1UL);

        /* V5: the table is one entry shorter against a V1 module. V1's
         * transmit type table (module H'20B758) has fourteen entries and
         * its bound is CMP.B #H'0D; V3's (H'213E1A) has fifteen and H'0E.
         * Message H'0F is V3's addition, so with a V1 module on the link
         * H'0F falls past the bound and out of the switch, exactly as it
         * does in the V1.47 machine -- which is what the one caller that
         * sends it is written to cope with. */
        if ((u8)(msg - 1) <= (module_link_v1() ? 0x0D : 0x0E)) {
            switch (msg) {
            case 0x01: tx_msg_01(); break;
            case 0x02: tx_msg_02(); break;
            case 0x03: tx_msg_03(); break;
            case 0x04: tx_msg_04(); break;
            case 0x05: tx_msg_05(); break;
            case 0x06: tx_msg_04(); break;   /* H'232A24, the same code */
            case 0x07: tx_msg_07(); break;
            case 0x08: tx_msg_08(); break;
            case 0x09: tx_msg_09(); break;
            case 0x0A: break;                /* straight to the byte out */
            case 0x0B: tx_msg_0B(); break;
            case 0x0C: tx_msg_0C(); break;
            case 0x0D: tx_msg_0D(); break;
            case 0x0E: if (!tx_msg_0E()) return; break;
            case 0x0F: tx_msg_0F(); break;
            default: break;
            }
        }
    }

    tx_byte_out();
}

/* ---- the receive interrupt --------------------------------------------
 * H'233CF8. The mirror image of the transmit side: one byte per interrupt,
 * put where the message says it goes.
 *
 * H'11F2B6 is the receive state -- 0 waiting for the first byte of a frame,
 * 1 taking its payload, 2 and 4 waiting for the checksum -- H'11F2BE is the
 * index, H'11F2C0 the length, and H'11F2BC the running sum, which is
 * compared with the byte that arrives at the end.
 */

/* Every message ends the same way: on to the next index, and the byte into
 * the sum. This is H'234EDC, and its copies at H'234C78 and inside several
 * of the handlers. */
static void rx_byte_done(void)
{
    REG16(0x11F2BEUL) = (u16)(REG16(0x11F2BEUL) + 1);
    REG8(0x11F2BCUL) = (u8)(REG8(0x11F2BCUL) + REG8(0x11F2BBUL));
}

/* One byte into a buffer, with the pointer kept where the protocol keeps
 * it, and the state moved on when the index has reached the length. */
static void rx_store(u32 at)
{
    REG32(0x11F2C2UL) = at;
    REG8(at) = REG8(0x11F2BBUL);
    if (REG16(0x11F2C0UL) == REG16(0x11F2BEUL)) REG8(0x11F2B6UL) = 0x04;
}

/* Where a block of a long transfer starts: H'11F2B7 counts them. */
static u16 rx_block_offset(void)
{
    return (u16)((u16)(u8)(REG8(0x11F2B7UL) << 1) << 8);
}

/* The end of a block: state 4 when the whole thing has arrived, state 2
 * when this was a full block and more is coming. */
static void rx_block_end(u16 reached)
{
    const u16 len = REG16(0x11F2C0UL);

    if (reached != len) return;
    REG8(0x11F2B6UL) = (u8)((len < 0x0200) ? 0x04 : 0x02);
}

/* The two length bytes of a block transfer, high then low. */
static void rx_length_high(void)
{
    REG16(0x11F2C0UL) = (u16)((u16)REG8(0x11F2BBUL) << 8);
}

static void rx_length_low(void)
{
    const u16 v = (u16)(REG16(0x11F2C0UL) | (u16)REG8(0x11F2BBUL));

    REG16(0x11F2C0UL) = v;
    if (v == 0) REG8(0x11F2B6UL) = 0x04;
}

/* A plain block transfer into [base]. */
static void rx_blk(u32 base)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        /* the header, already unpacked */
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
    } else {
        const u32 at = base + (u32)(u16)(rx_block_offset() + i - 3);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        rx_block_end((u16)(i - 2));
    }
}

/* Sub-code 3. The same, with the length capped at H'3DB6. */
static void rx_blk_sub3(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
        if (REG16(0x11F2C0UL) > 0x3DB6) {
            REG16(0x11F2C0UL) = 0x3DB6;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        }
    } else if (i != 0x0000) {
        const u32 at = 0x00100280UL + (u32)(u16)(rx_block_offset() + i - 3);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        rx_block_end((u16)(i - 2));
    }
}

/* Sub-code 4. Nine named bytes, then a payload addressed as a longword out
 * of H'11F2C6 -- and one that runs past H'10000 from there is clamped to the
 * last byte rather than being allowed to write outside the buffer. */
/* V5: the accumulator only advances in V3's scheme. A V1 module sends no
 * 16-bit total, so there is nothing to add -- its offset comes out of the
 * plane product instead, worked out below. */
static void rx_blk_sub4_arrived(void)
{
    REG8(0x11F2B6UL) = 0x04;
    REG8(0x114D50UL) = REG8(0x001040C0UL);
    if (!module_link_v1()) {
        REG16(0x11F2CCUL) = (u16)(REG16(0x11F2CCUL) + REG16(0x11F2CEUL));
    }
}

/* The mirror of tx_blk_sub4: six header bytes from a V1 module instead of
 * eight, V3's bytes 4 and 5 absent, and the payload offset taken from the
 * plane product rather than the accumulator. The table at the head of
 * tx_blk_sub4 is the mapping. */
static void rx_blk_sub4(void)
{
    const u16 i = REG16(0x11F2BEUL);
    const u8  v1 = module_link_v1();
    const u16 bias = v1 ? 7 : 9;
    u32 off, at, end;
    int n;

    if (i == 0x0000) return;
    if (i == 0x0001) { rx_length_high(); return; }
    if (i == 0x0002) {
        /* V1's arm is rx_length_low, the OR with the zero test behind it;
         * V3's is the OR alone, and it finds a zero length at the first
         * payload byte. Two bytes apart in V3's header, five in V1's.
         * Found by tools/v1_differential.dart. */
        if (v1) {
            rx_length_low();
        } else {
            REG16(0x11F2C0UL) =
                (u16)(REG16(0x11F2C0UL) | (u16)REG8(0x11F2BBUL));
        }
        return;
    }
    if (i == 0x0003) {
        REG8(0x11F2CBUL) = REG8(0x11F2BBUL);
        if (REG8(0x11F2BBUL) == 0) REG16(0x11F2CCUL) = 0x0000;
        return;
    }
    if (!v1) {
        if (i == 0x0004) {
            REG16(0x11F2CEUL) = (u16)((u16)REG8(0x11F2BBUL) << 8);
            return;
        }
        if (i == 0x0005) {
            REG16(0x11F2CEUL) =
                (u16)(REG16(0x11F2CEUL) | (u16)REG8(0x11F2BBUL));
            return;
        }
    }
    if (i == (u16)(bias - 3)) { REG8(0x001040BEUL) = REG8(0x11F2BBUL); return; }
    if (i == (u16)(bias - 2)) { REG8(0x001040BFUL) = REG8(0x11F2BBUL); return; }
    if (i == (u16)(bias - 1)) { REG8(0x001040C0UL) = REG8(0x11F2BBUL); return; }

    if (REG16(0x11F2C0UL) == 0) rx_blk_sub4_arrived();

    off = (u32)REG8(0x11F2B7UL);
    for (n = 0; n < 9; n++) off <<= 1;
    off += (u32)(u16)i;
    /* The bias, as on the transmit side: seven for V1's shorter header,
     * nine for V3's.
     *
     * H'22AE54 in the V1.47 ROM is ADD.L #H'FFFFFFF9, which is minus
     * SEVEN; V3's H'234764 is ADD.L #H'FFFFFFF7, minus nine. The
     * terminator test below is the same step: minus six against minus
     * eight.
     *
     * applicationv1 had a plain 9 here with V1's seven-byte header in front
     * of it, which landed every payload byte two low, and its comment said
     * nine as well -- the low nibble of H'FFFFFFF9 reads as a 9 unless it
     * is decoded as two's complement. tools/v1_differential.dart measured
     * it against the ROM (MODULE_V1_SUPPORT.md section 6) and that
     * reconstruction is corrected: see its
     * analysis/inherited_from_v2.md section 9, which is where the kind of
     * mistake is written down. All three sides now agree on every row. */
    off -= (u32)bias;

    at = v1
        ? (u32)((u32)(u16)((u16)REG8(0x001040BEUL)
                           * (u16)REG8(0x001040BFUL))
                * (u32)REG8(0x11F2CBUL)) + off
        : (u32)REG16(0x11F2CCUL) + off;
    REG32(0x11F2D0UL) = off;
    end = REG32(0x11F2C6UL);
    at += end;
    end += 0x00010000UL;
    REG32(0x11F2C2UL) = at;
    if (end < at) {
        REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        REG32(0x11F2C2UL) = REG32(0x11F2C6UL) + 0x0000FFFFUL;
    }

    REG8(REG32(0x11F2C2UL)) = REG8(0x11F2BBUL);

    if ((u16)(i - (u16)(bias - 1)) == REG16(0x11F2C0UL)) {
        if (REG16(0x11F2C0UL) < 0x0200) rx_blk_sub4_arrived();
        else                            REG8(0x11F2B6UL) = 0x02;
    }
}

/* Sub-code 5. One extra byte in front of the payload, which is also copied
 * into the panel's busy byte. */
static void rx_blk_sub5(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        return;
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
    } else if (i == 0x0003) {
        REG8(0x001040C0UL) = REG8(0x11F2BBUL);
        REG8(0x114D50UL) = REG8(0x11F2BBUL);
    } else {
        const u32 at = 0x001040BCUL + (u32)(u16)(rx_block_offset() + i - 4);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        rx_block_end((u16)(i - 3));
    }
}

/* Sub-code 6. The eight-or-twelve bytes of machine state. */
static void rx_blk_sub6(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        REG16(0x11F2C0UL) = 0x0008;
        return;
    }

    if (REG8(0x114D51UL) & 0x20) {
        REG16(0x11F2C0UL) = (u16)(REG16(0x11F2C0UL) + 0x0004);
        REG8(0x114D51UL) &= (u8)~0x20;
    }
    rx_store(0x00114D4BUL + i);
}

/* Sub-code 8. The one that remembers where the pattern ended. */
static void rx_blk_sub8(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        return;
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
    } else {
        const u32 at = 0x00104D49UL + (u32)(u16)(rx_block_offset() + i - 3);
        const u16 len = REG16(0x11F2C0UL);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        if ((u16)(i - 2) == len) {
            if (len < 0x0200) {
                REG8(0x11F2B6UL) = 0x04;
                REG32(0x00104D44UL) =
                    (u32)(u16)(rx_block_offset() + len);
            } else {
                REG8(0x11F2B6UL) = 0x02;
            }
        }
    }
}

/* Sub-code 11. The length is checked against H'11940 with the block number
 * folded in, so a transfer that would run past the buffer is cut to one. */
static void rx_blk_sub11(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        return;
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        u32 total;

        rx_length_low();
        total = (u32)(u16)(rx_block_offset() + REG16(0x11F2C0UL));
        /* V5: V1's bulk area B is the bigger one -- H'13880 against
         * H'11940. The mirror of tx_blk_sub11's ceiling. */
        if (total > (module_link_v1() ? 0x00013880UL : 0x00011940UL)) {
            REG16(0x11F2C0UL) = 0x0001;
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0020);
        }
    } else {
        const u32 at = REG32(0x11F2C6UL) +
                       (u32)(u16)(rx_block_offset() + i - 3);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        rx_block_end((u16)(i - 2));
    }
}

/* Message 5's fourteen sub-codes. H'2342E8. */
static void rx_msg_05(void)
{
    switch (REG8(0x11F2BAUL)) {
    case 0x01: rx_blk(0x000FFE80UL); break;
    case 0x02: rx_blk(0x00104C98UL); break;
    case 0x03: rx_blk_sub3();  break;
    case 0x04: rx_blk_sub4();  break;
    case 0x05: rx_blk_sub5();  break;
    case 0x06: rx_blk_sub6();  break;
    case 0x07: rx_blk(0x00104D48UL); break;
    case 0x08: rx_blk_sub8();  break;
    case 0x09:
        if (REG16(0x11F2BEUL) == 0x0000) REG16(0x11F2C0UL) = 0x000C;
        else rx_store(0x0011A61DUL + REG16(0x11F2BEUL));
        break;
    case 0x0B: rx_blk_sub11(); break;
    case 0x0C:
        /* V5: three bytes from a V1 module, not four. */
        if (REG16(0x11F2BEUL) == 0x0000) {
            REG16(0x11F2C0UL) = module_link_v1() ? 0x0003 : 0x0004;
        } else {
            rx_store(0x001040ADUL + REG16(0x11F2BEUL));
        }
        break;
    case 0x0D:
        if (REG16(0x11F2BEUL) == 0x0000) {
            REG16(0x11F2C0UL) = 0x0007;
        } else {
            REG8(0x00104C90UL + (u32)(u16)(REG16(0x11F2BEUL) - 1)) =
                REG8(0x11F2BBUL);
            if (REG16(0x11F2C0UL) == REG16(0x11F2BEUL)) {
                REG8(0x11F2B6UL) = 0x04;
            }
        }
        break;
    case 0x0E:
        /* V5: a V1 module has no sub-code E to send. If one arrives it is
         * not from a V1 module's sub-command table, so it is dropped
         * rather than stored. */
        if (module_link_v1()) break;
        if (REG16(0x11F2BEUL) == 0x0000) REG16(0x11F2C0UL) = 0x0010;
        else rx_store(0x0011A64FUL + REG16(0x11F2BEUL));
        break;
    default: break;   /* H'0A, which is the header alone */
    }
}

/* Message 15. H'234C7C. Eight values about the pattern, and every one of
 * them is only kept when the pattern's record says H'1C -- which is the one
 * kind of pattern the module can send back. */
static u8 rx_pattern_index(void)
{
    return REG8(0x0011A41AUL +
                (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x11A660UL)));
}

static void rx_msg_0F(void)
{
    if (REG8(0x11F2BAUL) != 0x01) return;

    switch (REG16(0x11F2BEUL)) {
    case 0x0000: break;
    case 0x0001: REG8(0x11A642UL) = REG8(0x11F2BBUL); break;
    case 0x0002: REG8(0x11A640UL) = REG8(0x11F2BBUL); break;
    case 0x0003:
        if (rx_pattern_index() == 0x1C) {
            REG8(0x000FFE9CUL + (u32)rx_pattern_index()) = REG8(0x11F2BBUL);
        }
        break;
    case 0x0004:
        if (rx_pattern_index() == 0x1C) {
            REG8(0x000FFEB8UL + (u32)rx_pattern_index()) = REG8(0x11F2BBUL);
        }
        break;
    case 0x0005:
        if (rx_pattern_index() == 0x1C) {
            REG16(0x00104CCEUL +
                  (u32)(long)(short)(u16)((u16)rx_pattern_index() << 1)) =
                (u16)((u16)REG8(0x11F2BBUL) << 8);
        }
        break;
    case 0x0006:
        if (rx_pattern_index() == 0x1C) {
            const u32 at = 0x00104CCEUL +
                (u32)(long)(short)(u16)((u16)rx_pattern_index() << 1);
            REG16(at) = (u16)(REG16(at) | (u16)REG8(0x11F2BBUL));
        }
        break;
    case 0x0007:
        if (rx_pattern_index() == 0x1C) {
            REG16(0x00104D06UL +
                  (u32)(long)(short)(u16)((u16)rx_pattern_index() << 1)) =
                (u16)((u16)REG8(0x11F2BBUL) << 8);
        }
        break;
    default:
        if (rx_pattern_index() == 0x1C) {
            const u32 at = 0x00104D06UL +
                (u32)(long)(short)(u16)((u16)rx_pattern_index() << 1);
            REG16(at) = (u16)(REG16(at) | (u16)REG8(0x11F2BBUL));
        }
        REG8(0x11F2B6UL) = 0x04;
        break;
    }
}

/* ---- what happens when the checksum arrives ---------------------------
 * Receive states 2 and 4. The byte that just came in is the module's sum;
 * if it matches ours the answer is H'AA and the message is acted on, and if
 * it does not the answer is H'FF and bit 3 of H'114D4C says so.
 */
static void rx_frame_done(void)
{
    REG8(0xFFFF60UL) &= (u8)~0x02;
    REG16(0xFFFF72UL) = 0x0000;

    switch (REG8(0x11F2B9UL)) {
    /* V5: the two generations read command 3's reply parameter
     * differently, and this is the one place on the receive side where the
     * MEANING of a byte changes rather than a length.
     *
     *   V3  takes two bits out of it: bit 3 says whether the frame moved,
     *       bit 0 goes to bit 0 of H'114D76. And it only looks at all when
     *       a direction was asked for.
     *   V1  (H'22B424) compares the WHOLE BYTE against H'0C, and writes
     *       its answer on every path -- H'22B432 branches to the
     *       "answer one" store when the direction byte is nought, and
     *       H'22B43C branches to the same store when the parameter is
     *       H'0C, so only a direction that came back with something other
     *       than H'0C puts it down. It has no counterpart for the bit 0
     *       half: V3's H'114D76 writes land on V2 RAM that is named
     *       nowhere in V1's image.
     *
     * The transmit side matches: a V1 module is sent the whole nibble,
     * H'0C or nought, where a V3 module has bit 3 set or cleared in place.
     * See the hoop direction family in app_module.c. */
    case 0x03:
        REG8(0x114D5DUL) = 0x01;
        if (module_link_v1()) {
            if (REG8(0x11A615UL) != 0 && REG8(0x11F2BAUL) != 0x0C) {
                REG8(0x114D70UL) = 0x00;
            } else {
                REG8(0x114D70UL) = 0x01;
            }
        } else if (REG8(0x11A615UL) != 0) {
            REG8(0x114D70UL) = (u8)((REG8(0x11F2BAUL) & 0x08) ? 0x01 : 0x00);
            if (REG8(0x11F2BAUL) & 0x01) REG8(0x114D76UL) |=        0x01;
            else                         REG8(0x114D76UL) &= (u8)~0x01;
        }
        break;
    case 0x04:
        REG8(0x114D5EUL) = REG8(0x11F2BAUL);
        break;
    case 0x0D:
        if (REG8(0x11F2BAUL) == 0x01)      REG8(0x114D6DUL) = 0x01;
        else if (REG8(0x11F2BAUL) == 0x02) REG8(0x114D6EUL) = 0x01;
        break;
    case 0x05:
        REG8(0x114D50UL) &= (u8)~0x02;
        break;
    case 0x09:
        REG8(0x114D51UL) |= 0x80;
        break;
    case 0x01:
        REG8(0x114D4FUL) |= 0x04;
        break;
    default:
        break;
    }
}

/* ---- the rest of the messages ----------------------------------------- */

/* Message 1: a pattern's H'12-byte record. Message 2: its H'10-byte block.
 * Both take the pattern number in the second byte, and both clamp it: a
 * number of H'1C or more is forced down to H'1B, which is as many as there
 * is room for. */
static void rx_msg_01(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        REG16(0x11F2C0UL) = 0x0012;
    } else if (i == 0x0001) {
        REG8(0x11A660UL) = REG8(0x11F2BBUL);
        if (REG8(0x11F2BBUL) >= 0x1C) REG8(0x11A660UL) = 0x1B;
    } else {
        const u32 at = 0x0011A41AUL +
            (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x11A660UL)) +
            (u32)(u16)(i - 2);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        if ((u16)(i - 1) == REG16(0x11F2C0UL)) REG8(0x11F2B6UL) = 0x04;
    }
}

/* V5: the mirror of tx_msg_02 -- H'0B bytes in V1's layout from a V1
 * module, with the placement pair doubled back out of its signed bytes
 * into this build's signed words. The table at the head of tx_msg_02 is
 * the whole of the mapping. */
static void rx_msg_02(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        REG16(0x11F2C0UL) = module_link_v1() ? V1_SLOT_LEN : V3_SLOT_LEN;
    } else if (i == 0x0001) {
        REG8(0x11A660UL) = REG8(0x11F2BBUL);
        if (REG8(0x11F2BBUL) >= 0x1C) REG8(0x11A660UL) = 0x1B;
    } else if (REG16(0x11F2C0UL) == V1_SLOT_LEN) {
        /* As on the transmit side: the layout follows the length this
         * frame started with. */
        const u32 rec = slot_record();
        const u16 off = (u16)(i - 2);
        u32 at;

        if (off <= 0x08) {
            at = rec + (u32)off;
            REG8(at) = REG8(0x11F2BBUL);
        } else {
            at = rec + (off == 0x09 ? SLOT_PLACE_X : SLOT_PLACE_Y);
            REG16(at) = slot_place_from_v1(REG8(0x11F2BBUL));
        }

        REG32(0x11F2C2UL) = at;
        if ((u16)(i - 1) == REG16(0x11F2C0UL)) REG8(0x11F2B6UL) = 0x04;
    } else {
        const u32 at = slot_record() + (u32)(u16)(i - 2);

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        if ((u16)(i - 1) == REG16(0x11F2C0UL)) REG8(0x11F2B6UL) = 0x04;
    }
}

/* Message 3. Twelve bytes into H'11A612. */
static void rx_msg_03(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) REG16(0x11F2C0UL) = 0x000C;
    else             rx_store(0x0011A611UL + i);
}

/* Messages 4 and 6. The header alone. */
static void rx_msg_04(void)
{
    if (REG16(0x11F2BEUL) == 0x0000) REG8(0x11F2B6UL) = 0x04;
}

/* Message 7. The eight-or-twelve bytes of machine state.
 *
 * V5: eight only from a V1 module, which has no twelve-byte form -- its
 * command 7 handler stores a flat eight and never reads the flag. The flag
 * is left alone rather than cleared, since nothing asked for the longer
 * block. */
static void rx_msg_07(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        REG16(0x11F2C0UL) = 0x0008;
        return;
    }
    if (!module_link_v1() && (REG8(0x114D51UL) & 0x20)) {
        REG16(0x11F2C0UL) = (u16)(REG16(0x11F2C0UL) + 0x0004);
        REG8(0x114D51UL) &= (u8)~0x20;
    }
    rx_store(0x00114D4BUL + i);
}

/* Message 8. Its sub-code goes straight into H'114D5C, and the three bytes
 * after it are a byte and a word. */
static void rx_msg_08(void)
{
    switch (REG16(0x11F2BEUL)) {
    case 0x0000: REG8(0x114D5CUL) = REG8(0x11F2BAUL); break;
    case 0x0001: REG8(0x11A661UL) = REG8(0x11F2BBUL); break;
    case 0x0002:
        REG16(0x11A662UL) = (u16)((u16)REG8(0x11F2BBUL) << 8);
        break;
    case 0x0003:
        REG16(0x11A662UL) =
            (u16)(REG16(0x11A662UL) | (u16)REG8(0x11F2BBUL));
        REG8(0x11F2B6UL) = 0x04;
        break;
    default: break;
    }
}

/* Message 9. Bit 0 of H'114D51 raised when the sub-code is not zero.
 *
 * V5: a V1 module does not carry a meaning on message 9's parameter -- its
 * handler is three instructions and a branch, and nothing but the first
 * byte is looked at (V3 added the parameter, and its module sets its own
 * card bit from it). The bit is not raised from a V1 module's message 9,
 * because whatever it sends there means nothing. */
static void rx_msg_09(void)
{
    if (REG16(0x11F2BEUL) != 0x0000) return;

    if (!module_link_v1() && REG8(0x11F2BAUL) != 0) {
        REG8(0x114D51UL) |= 0x01;
    }
    REG8(0x11F2B6UL) = 0x04;
}

/* Message 11. Two words, each a byte at a time. */
static void rx_msg_0B(void)
{
    switch (REG16(0x11F2BEUL)) {
    case 0x0000: break;
    case 0x0001:
        REG16(0x11A636UL) = (u16)((u16)REG8(0x11F2BBUL) << 8);
        break;
    case 0x0002:
        REG16(0x11A636UL) =
            (u16)(REG16(0x11A636UL) | (u16)REG8(0x11F2BBUL));
        break;
    case 0x0003:
        REG16(0x11A638UL) = (u16)((u16)REG8(0x11F2BBUL) << 8);
        break;
    case 0x0004:
        REG16(0x11A638UL) =
            (u16)(REG16(0x11A638UL) | (u16)REG8(0x11F2BBUL));
        REG8(0x11F2B6UL) = 0x04;
        break;
    default: break;
    }
}

/* Message 12. H'15 bytes into H'104043, with the first two named.
 *
 * V5: H'0F bytes from a V1 module, the mirror of tx_msg_0C -- and it
 * carries the same inferred assumption, that the six V3 added are at the
 * end of the block. */
static void rx_msg_0C(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) {
        REG16(0x11F2C0UL) = module_link_v1() ? 0x000F : 0x0015;
    } else if (i == 0x0001) {
        REG8(0x00104044UL) = REG8(0x11F2BBUL);
    } else if (i == 0x0002) {
        REG8(0x00104045UL) = REG8(0x11F2BBUL);
    } else {
        const u32 at = 0x00104043UL + (u32)(u16)i;

        REG32(0x11F2C2UL) = at;
        REG8(at) = REG8(0x11F2BBUL);
        if ((u16)(i - 2) == REG16(0x11F2C0UL)) REG8(0x11F2B6UL) = 0x04;
    }
}

/* Message 13. H'14 bytes into H'104C79. */
static void rx_msg_0D(void)
{
    const u16 i = REG16(0x11F2BEUL);

    if (i == 0x0000) REG16(0x11F2C0UL) = 0x0014;
    else             rx_store(0x00104C79UL + i);
}

/* Message 14. One byte, and the exchange ends there: the line is given back
 * and, if something was waiting on it, H'114D6C is answered. Returns 0 to
 * say that nothing else is to be done with this byte. */
static int rx_msg_0E(void)
{
    if (REG16(0x11F2BEUL) != 0x0000) return 1;

    REG8(0x00104C8EUL) = REG8(0x11F2BAUL);
    REG16(0x11F2BEUL) = 0x0000;
    REG8(0x11F2BCUL) = 0x00;
    REG8(0x11F2B6UL) = 0x00;
    REG8(0xFFFF60UL) &= (u8)~0x02;
    REG16(0xFFFF72UL) = 0x0000;
    if (REG8(0x114D6CUL) != 0) REG8(0x114D6CUL) = 0xBB;
    return 0;
}

/* NEW IN V5.12. The middle of a block of message 5, by a short way.
 *
 * A V3 module has its program on a sixteen-bit bus and sends these blocks
 * with no gap between the bytes, one every 1,920 states at 57600 baud. This
 * build's receive interrupt took 1,644 of them where the original's takes
 * 966, and with the tick's interrupts on top there was no time left: bytes
 * were overrun, a few to a block, and the ticks could not finish and piled up
 * on the stack until it ran down into the variables below. On a real machine
 * the pictures of the designs were cut into strips, and then it stopped. A V1
 * module, on its eight-bit bus, leaves gaps, and never showed it.
 *
 * Between the first byte of a block's data and the last, every byte goes one
 * further than the one before and nothing else changes. So once a byte of
 * the data has been through the handler below, rx_bulk_arm counts how many
 * more there are before the last one, in RX_BULK_LEFT, and _isr_sci0_rxi
 * puts those away by itself. The header, the last byte, the checksum and
 * every other message come here as they always did.
 *
 * Every byte that does come here puts the count to nought first, and so does
 * an error, which moves the index on without a byte: both from the wrappers
 * in app_panel.c, so that the two bodies still write what the original's do
 * and nothing more. The count is not looked at unless the state is 1, and
 * only the handler below makes it that, so what is in the memory at power-on
 * does not matter.
 *
 * H'11F2D0, which sub-code 4 keeps, is not moved on by the short way. Nothing
 * reads it, and the last byte sets it. */
#define RX_BULK_LEFT  REG16(0x000E3BFCUL)

void rx_bulk_disarm(void)
{
    RX_BULK_LEFT = 0x0000;
}

void rx_bulk_arm(void)
{
    u16 bias, done;
    const u16 len = REG16(0x11F2C0UL);

    if (REG8(0x11F2B9UL) != 0x05 || REG8(0x11F2B6UL) != 0x01) return;

    /* How far the index runs ahead of the count of data bytes. */
    switch (REG8(0x11F2BAUL)) {
    case 0x01: case 0x02: case 0x03: case 0x07: case 0x08: case 0x0B:
        bias = 2; break;
    case 0x05: bias = 3; break;
    case 0x04: bias = module_link_v1() ? 6 : 8; break;
    default:   return;
    }

    /* The index has been moved on already, past the byte just stored. */
    done = (u16)(REG16(0x11F2BEUL) - 1);
    if (done <= bias) return;
    done = (u16)(done - bias);
    if (done >= len) return;
    done = (u16)(len - done - 1);

    /* Sub-code 4 looks for the end of its buffer, so near that it is left to
     * do so. */
    if (REG8(0x11F2BAUL) == 0x04 &&
        REG32(0x11F2C2UL) + (u32)done >= REG32(0x11F2C6UL) + 0x0000FFFFUL) return;

    RX_BULK_LEFT = done;
}

__asm__(
    "\t.global _isr_sci0_rxi\n"
    "_isr_sci0_rxi:\n"
    "\tmov.l  er0,@-er7\n"
    "\tmov.b  @0x11f2b6:32,r0l\n"
    "\tcmp.b  #1,r0l\n"
    "\tbne    1f\n"
    "\tmov.w  @0xe3bfc:32,r0\n"
    "\tbeq    1f\n"
    "\tdec.w  #1,r0\n"
    "\tmov.w  r0,@0xe3bfc:32\n"
    "\tmov.l  er1,@-er7\n"
    "\tmov.b  @0xb5:8,r0l\n"                  /* RDR0 */
    "\tbclr   #6,@0xb4:8\n"                   /* SSR0: RDRF */
    "\tsub.w  r1,r1\n"
    "\tmov.w  r1,@0xff72:16\n"                /* TCNT1, the timeout */
    "\tmov.b  r0l,@0x11f2bb:32\n"
    "\tmov.l  @0x11f2c2:32,er1\n"
    "\tinc.l  #1,er1\n"
    "\tmov.l  er1,@0x11f2c2:32\n"
    "\tmov.b  r0l,@er1\n"
    "\tmov.w  @0x11f2be:32,r1\n"
    "\tinc.w  #1,r1\n"
    "\tmov.w  r1,@0x11f2be:32\n"
    "\tmov.b  @0x11f2bc:32,r1l\n"
    "\tadd.b  r0l,r1l\n"
    "\tmov.b  r1l,@0x11f2bc:32\n"
    "\tmov.l  @er7+,er1\n"
    "\tmov.l  @er7+,er0\n"
    "\trte\n"
    "1:\tmov.l  @er7+,er0\n"
    "\tjmp    @_isr_sci0_rxi_long\n");

/* ---- the receive interrupt itself -------------------------------------- */
void isr_sci0_rxi_body(void)
{
    u8 msg;

    REG8(0x11F2BBUL) = RDR0;
    SSR0 &= (u8)~0x40;
    REG16(0xFFFF72UL) = 0x0000;

    if (REG8(0x11F2B6UL) != 0x01) {
        if (REG8(0x11F2B6UL) != 0x00) {
            /* States 2 and 4 are the checksum; anything else is ignored. */
            if (REG8(0x11F2B6UL) == 0x02) {
                REG8(0x11F2B6UL) = 0x01;
                REG16(0x11F2BEUL) = 0x0000;
                REG8(0x11F29EUL) = 0x08;
                if (REG8(0x11F2BBUL) != REG8(0x11F2BCUL)) {
                    REG8(0x11F2B3UL) = 0xFF;
                    REG16(0x114D4CUL) =
                        (u16)(REG16(0x114D4CUL) | 0x0008);
                } else {
                    REG8(0x11F2B3UL) = 0xAA;
                    REG8(0x11F2B7UL) = (u8)(REG8(0x11F2B7UL) + 1);
                }
                link_send_start();
                REG8(0x11F2BCUL) = 0x00;
            } else if (REG8(0x11F2B6UL) == 0x04) {
                REG16(0x11F2BEUL) = 0x0000;
                REG8(0x11F29EUL) = 0x08;
                if (REG8(0x11F2BBUL) != REG8(0x11F2BCUL)) {
                    REG8(0x11F2B3UL) = 0xFF;
                    REG8(0x11F2B6UL) = 0x01;
                    REG16(0x114D4CUL) =
                        (u16)(REG16(0x114D4CUL) | 0x0008);
                } else {
                    REG8(0x11F2B3UL) = 0xAA;
                    rx_frame_done();
                    REG8(0x11F2B6UL) = 0x00;
                }
                link_send_start();
                REG8(0x11F2BCUL) = 0x00;
            }
            return;
        }

        /* State 0: the first byte of a frame. */
        REG8(0x11F2B6UL) = 0x01;

        if (REG8(0x11F29EUL) != 0x04) {
            const u8 b = REG8(0x11F2BBUL);

            if (b == 0xFF || b == 0x00 || b == 0xAA) {
                REG8(0x11F2B6UL) = 0x00;
                return;
            }
        }

        if (REG8(0x11F29EUL) == 0x04) {
            /* The answer to something we sent. Counting the one bits is how
             * a line with nothing on it is told from a real reply: between
             * three and five of them is a byte, anything else is noise. */
            u8 ones = 0, i;

            REG8(0xFFFF60UL) &= (u8)~0x02;
            REG16(0xFFFF72UL) = 0x0000;

            for (i = 0; i < 0x08; i++) {
                const u8 v = REG8(0x11F2BBUL);

                if (v & 0x01) ones++;
                REG8(0x11F2BBUL) = (u8)(v >> 1);
            }

            REG8(0x11F29EUL) =
                (u8)((ones <= 0x05 && ones >= 0x03) ? 0x06 : 0x05);
            link_send_start();
            REG8(0x11F2B6UL) = 0x00;
            return;
        }

        if (REG8(0x11F29EUL) != 0x00) {
            /* Something arrived in the middle of our own message. */
            link_send_stop();
            link_delay(0x000A);
            link_send_start();
            REG16(0x114D4CUL) = (u16)(REG16(0x114D4CUL) | 0x0010);
            REG8(0x11F2B6UL) = 0x00;
            return;
        }

        /* A fresh frame: unpack the message and its sub-code. */
        REG8(0x11F2B7UL) = 0x00;
        REG8(0x11F2B8UL) = 0x00;
        REG8(0x11F2BCUL) = 0x00;
        REG16(0x11F2BEUL) = 0x0000;
        REG8(0x11F2CAUL) = 0x00;
        REG8(0x11F2B9UL) = (u8)(REG8(0x11F2BBUL) >> 4);
        REG8(0x11F2BAUL) = (u8)(REG8(0x11F2BBUL) & 0x0F);
        REG8(0x11F2B6UL) = 0x01;
        REG8(0xFFFF60UL) |= 0x02;
    }

    msg = REG8(0x11F2B9UL);
    /* V5: as on the transmit side, one entry shorter against a V1 module.
     * V1's receive command table (module H'20CC56) has fourteen entries,
     * V3's (H'2155B4) fifteen. A V1 module never sends message H'0F, so
     * the bound is belt and braces -- but a V1 module that did send it
     * would reach rx_msg_0F, whose eight values would land in the pattern
     * record on a layout V1 does not have. */
    if (msg != 0x0F || !module_link_v1()) {     /* asked only when it matters */
        switch (msg) {
        case 0x01: rx_msg_01(); break;
        case 0x02: rx_msg_02(); break;
        case 0x03: rx_msg_03(); break;
        case 0x04: rx_msg_04(); break;
        case 0x05: rx_msg_05(); break;
        case 0x06: rx_msg_04(); break;   /* H'2340D8, the same code */
        case 0x07: rx_msg_07(); break;
        case 0x08: rx_msg_08(); break;
        case 0x09: rx_msg_09(); break;
        case 0x0A: break;
        case 0x0B: rx_msg_0B(); break;
        case 0x0C: rx_msg_0C(); break;
        case 0x0D: rx_msg_0D(); break;
        case 0x0E: if (!rx_msg_0E()) return; break;
        case 0x0F: rx_msg_0F(); break;
        default: break;
        }
    }

    rx_byte_done();
}

/* H'23515A. The borrowed frame timer ran out.
 *
 * ITU1 is started on a frame (bit 1 of TSTR, at H'FFFF60) and stopped again
 * by rx_frame_done; while it runs, a compare match means the module did not
 * finish what it was sending. The service loop tests IMFA -- bit 0 of ITU1's
 * TSR at H'FFFF71 -- at the end of every pass and comes here when it is up.
 *
 * What it does is put the link back to nothing: the timer stopped and its
 * count zeroed, both busy bytes cleared, the transmitter turned off and the
 * line handed back to the receiver, bit 6 of H'114D4C raised to say a frame
 * was lost, the two busy bits of H'114D50 down, the two pending-message
 * bytes cleared, the twelve bytes at H'11A612 cleared, and the three timer
 * flags cleared the way the hardware wants -- read, then write back with
 * them off, which is what the H'F8 is.
 *
 * Then it asks again, by sending message 7 -- unless message 9 is already
 * the one queued, which is left alone. Nine is the only message that
 * survives a timeout.
 */
void link_timeout(void)
{
    REG8(0xFFFF60UL) &= (u8)~0x02;
    REG16(0xFFFF72UL) = 0x0000;
    REG8(0x0011F2B6UL) = 0x00;
    REG8(0x0011F29EUL) = 0x00;

    link_send_stop();

    REG16(0x00114D4CUL) = (u16)(REG16(0x00114D4CUL) | 0x0040);
    REG8(0x00114D50UL) &= (u8)~0x01;
    REG8(0x00114D50UL) &= (u8)~0x02;
    REG8(0x00114D5DUL) = 0x00;
    REG8(0x00114D5EUL) = 0x00;

    link_clear_11A612();

    REG8(0xFFFF71UL) = (u8)(REG8(0xFFFF71UL) & 0xF8);

    if (REG8(0x0011F2A1UL) != 0x09) {
        REG8(0x0011F2A1UL) = 0x07;
        link_send_start();
    }
}

/* H'2352BE. The two serial channels bridged to each other, and watched.
 *
 * Both ring buffers are emptied, bit 2 of H'FFFD1C is dropped, and an 'O'
 * is put on channel 1 once its transmitter is free. Then an endless loop
 * with six blocks in it:
 *
 *   what arrives on channel 0 is pushed into the H'0FFC1A ring and sent out
 *   of channel 1; what arrives on channel 1 is pushed into the H'0FFC8D
 *   ring and sent out of channel 0. Each ring is H'6F bytes and its index
 *   wraps past H'6E. An error on either channel costs the byte and puts a
 *   '!' on channel 1.
 *
 * So it is a bridge, and the counting is the point of it: every byte it
 * forwards is compared against the one byte it expects next, and the
 * expected byte is picked from the running count -- nought wants 'T', one
 * wants 'r', two wants 'M', three wants 'E'. A match steps the count and
 * anything else puts it back to nought. The routine returns only when BOTH
 * directions have counted to four, which is to say both have carried 'T',
 * 'r', 'M', 'E' in order.
 *
 * Two things in it are not defensible and are written down rather than
 * tidied away:
 *
 *   - the expected byte is ONE register shared by both directions. Channel
 *     0's arrivals set it from one count and channel 1's from the other, so
 *     the two directions overwrite each other's expectation and which
 *     sequence is really being matched depends on how the traffic
 *     interleaves.
 *   - the test for "the count is nought" is made against a register the
 *     routine never loads. Its own compiler evidently believed nought was
 *     in it; written here as the comparison against nought that it means,
 *     because that is the only reading under which the sequence starts at
 *     all.
 *
 * There is also a two-byte local set to one and never read again.
 *
 * None of this can be reached by a case: the routine spins on serial status
 * bits that only real traffic moves. */
u8 link_host_sync(void)
{
    u16 n01 = 0x0000;   /* channel 0 into channel 1 */
    u16 n10 = 0x0000;   /* channel 1 into channel 0 */
    u8  want = 0x00;

    link_clear_0FFC18();
    link_clear_0FFC16();

    REG8(0x00FFFD1CUL) &= (u8)~0x04;

    while ((REG8(0xFFFFBCUL) & 0x80) == 0) { }
    REG8(0xFFFFBBUL) = 0x4F;                      /* 'O' */
    REG8(0xFFFFBCUL) &= (u8)~0x80;

    for (;;) {
        if (n01 == 0x0004 && n10 == 0x0004) return 0x01;

        if ((REG8(0xFFFFBCUL) & 0x80) != 0) {
            if (REG8(0x000FFC18UL) != REG8(0x000FFC19UL)) {
                const u8 at = REG8(0x000FFC19UL);
                u8 b;

                REG8(0x000FFC19UL) = (u8)(at + 1);
                b = REG8(0x000FFC1AUL + (u32)at);
                REG8(0xFFFFBBUL) = b;
                if (b == want) n01 = (u16)(n01 + 1);
                else           n01 = 0x0000;
                REG8(0xFFFFBCUL) &= (u8)~0x80;
                if (REG8(0x000FFC19UL) > 0x6E) REG8(0x000FFC19UL) = 0x00;
            }
        }

        if ((REG8(0xFFFFB4UL) & 0x80) != 0) {
            if (REG8(0x000FFC16UL) != REG8(0x000FFC17UL)) {
                const u8 at = REG8(0x000FFC17UL);
                u8 b;

                REG8(0x000FFC17UL) = (u8)(at + 1);
                b = REG8(0x000FFC8DUL + (u32)at);
                REG8(0xFFFFB3UL) = b;
                if (b == want) n10 = (u16)(n10 + 1);
                else           n10 = 0x0000;
                REG8(0xFFFFB4UL) &= (u8)~0x80;
                if (REG8(0x000FFC17UL) > 0x6E) REG8(0x000FFC17UL) = 0x00;
            }
        }

        if ((u8)(REG8(0xFFFFB4UL) & 0x38) != 0) {
            (void)REG8(0xFFFFB5UL);
            REG8(0xFFFFB4UL) = (u8)(REG8(0xFFFFB4UL) & 0xC7);
            REG8(0xFFFFBBUL) = 0x21;              /* '!' */
            REG8(0xFFFFBCUL) &= (u8)~0x80;
        }

        if ((REG8(0xFFFFB4UL) & 0x40) != 0) {
            const u8 at = REG8(0x000FFC18UL);

            REG8(0x000FFC18UL) = (u8)(at + 1);
            REG8(0x000FFC1AUL + (u32)at) = REG8(0xFFFFB5UL);
            if (REG8(0x000FFC18UL) > 0x6E) REG8(0x000FFC18UL) = 0x00;
            REG8(0xFFFFB4UL) &= (u8)~0x40;

            if      (n01 == 0x0000) want = 0x54;  /* 'T' */
            else if (n01 == 0x0001) want = 0x72;  /* 'r' */
            else if (n01 == 0x0002) want = 0x4D;  /* 'M' */
            else if (n01 == 0x0003) want = 0x45;  /* 'E' */
        }

        if ((u8)(REG8(0xFFFFBCUL) & 0x38) != 0) {
            (void)REG8(0xFFFFBDUL);
            REG8(0xFFFFBCUL) = (u8)(REG8(0xFFFFBCUL) & 0xC7);
            REG8(0xFFFFBBUL) = 0x21;              /* '!' */
            REG8(0xFFFFBCUL) &= (u8)~0x80;
        }

        if ((REG8(0xFFFFBCUL) & 0x40) != 0) {
            const u8 at = REG8(0x000FFC16UL);

            REG8(0x000FFC16UL) = (u8)(at + 1);
            REG8(0x000FFC8DUL + (u32)at) = REG8(0xFFFFBDUL);
            if (REG8(0x000FFC16UL) > 0x6E) REG8(0x000FFC16UL) = 0x00;
            REG8(0xFFFFBCUL) &= (u8)~0x40;

            if      (n10 == 0x0000) want = 0x54;  /* 'T' */
            else if (n10 == 0x0001) want = 0x72;  /* 'r' */
            else if (n10 == 0x0002) want = 0x4D;  /* 'M' */
            else if (n10 == 0x0003) want = 0x45;  /* 'E' */
        }
    }
}

/* H'2379EE. Channel 0's receiver put back to a known state, with the
 * interrupt mask up around the whole of it.
 *
 * The receive interrupt is disabled, the link's own bytes cleared, the
 * sender stopped and the bridge above run; then channel 0's five status
 * flags are cleared one at a time, its data register read to flush it, the
 * receive interrupt re-enabled and the sender stopped a second time. The
 * ITU1 flags and H'114D4C go with them, and bit 4 of H'114D4F is raised on
 * the way out, after the mask comes down.
 *
 * The read of the data register is for its effect and not its value, which
 * is why it is written as a cast to void. */
void link_receiver_reset(void)
{
    interrupts_off();

    REG8(0xFFFFB2UL) &= (u8)~0x40;
    REG8(0x00114D5DUL) = 0x00;
    REG8(0x00114D5EUL) = 0x00;

    link_clear_11A612();
    link_send_stop();
    (void)link_host_sync();

    (void)REG8(0xFFFFB5UL);
    REG8(0xFFFFB4UL) &= (u8)~0x80;
    REG8(0xFFFFB4UL) &= (u8)~0x40;
    REG8(0xFFFFB4UL) &= (u8)~0x20;
    REG8(0xFFFFB4UL) &= (u8)~0x10;
    REG8(0xFFFFB4UL) &= (u8)~0x08;
    REG8(0xFFFFB2UL) |= 0x40;

    link_send_stop();
    REG8(0x00114D60UL) = 0x00;
    REG8(0xFFFF71UL) = (u8)(REG8(0xFFFF71UL) & 0xF8);
    REG16(0x00114D4CUL) = 0x0000;

    interrupts_on();

    REG8(0x00114D4FUL) |= 0x10;
}
