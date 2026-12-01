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
 * on channel 0, half duplex, and everything about it lives in H'11EEC0
 * upwards:
 *
 *   H'11EEC0  the link state: 0 idle, 1 sending, 2 sending the checksum,
 *             3 and 4 turning the line round, 5 a retry, 6 a timeout,
 *             7 abandon, 8 the answer arrived
 *   H'11EEC1  how many times round the loop this state has been
 *   H'11EEC3  which message is being sent, and the switch key for it
 *   H'11EEC4  its sub-code, which for message 5 is a second switch key
 *   H'11EEC5  the byte about to go out
 *   H'11EEC6  the running sum of everything sent, which is the checksum
 *   H'11EEC8  which byte of the message this is
 *   H'11EECA  how many bytes the message has
 *   H'11EED7  the retry count
 *   H'11EED8  the receive state
 *   H'11EEDB  which message came back, and the switch key for it
 *   H'11EEDC  its sub-code, and a second switch key
 *   H'11EEDD  the byte that just arrived
 *
 * A frame is one byte of "message and sub-code" packed as (message << 4) |
 * sub-code, then the payload, then the sum. Every message is laid out the
 * same way, and what changes between them is only where the payload is read
 * from and how long it is.
 */

/* H'22B4D8. Start sending. The message is already in H'11EEC3; this clears
 * the running state, works out which of the panel's four "busy" bits to
 * raise for it, and turns the transmitter and its interrupt on. */
void link_send_start(void)
{
    REG8(0x0011EEC6UL) = 0x00;
    REG16(0x0011EEC8UL) = 0x0000;
    REG8(0x0011EEC2UL) = 0x00;

    if (REG8(0x0011EEC0UL) == 0) {
        REG8(0x0011EEC0UL) = 0x01;
        REG16(0x0011EECAUL) = 0x0000;
        REG8(0x0011EEC1UL) = 0x00;   /* the register was just zeroed for A8 */

        switch (REG8(0x0011EEC3UL)) {
        case 0x03:
            if (REG8(0x00115C4AUL) == 0) REG8(0x00110C8EUL) |= 0x01;
            break;
        case 0x04:
        case 0x01:
            REG8(0x00110C8EUL) |= 0x02;
            break;
        case 0x0D:
            if (REG8(0x0011EEC4UL) != 0) REG8(0x00110C8EUL) |= 0x20;
            break;
        default:
            break;
        }
    }

    SCR0 |= 0x20;   /* transmit enable */
    SCR0 |= 0x80;   /* transmit interrupt enable */
}

/* H'22B574. Stop sending, and put the line back the way the receiver wants
 * it: bits 0 and 1 of P9DR are the direction control. */
void link_send_stop(void)
{
    SCR0 &= (u8)~0x80;
    P9DR = (u8)(P9DR | 0x03);
}

/* H'22B5EE. The twelve bytes at H'115C46 cleared, one at a time. */
void link_clear_11A612(void)
{
    u8 i;

    for (i = 0; i < 0x0C; i++) REG8(0x00115C46UL + i) = 0x00;
}

/* DELETED: link_gap_100b.
 *
 * V1 has exactly three gap routines -- H'22B642 at H'64, H'22B654 at H'0A
 * and H'22B666 at H'15E -- and the port had a second copy of the H'64 one
 * with three call sites of its own. Those three now call link_gap_100,
 * which is H'22B642, and the one case the duplicate carried is dropped.
 */

/* H'22B61E. A wait of [units], each about H'1A9 turns of an empty loop, with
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

/* H'22B642, H'22B642, H'22B654, H'22B666. Four byte-gap delays, counted in
 * a register and nothing else. The first two are the same hundred turns
 * written out twice. */
static void link_gap(u16 turns)
{
    volatile u16 n = turns;

    while (n != 0) n--;
}

void link_gap_100(void)  { link_gap(0x0064); }
void link_gap_10(void)   { link_gap(0x000A); }
void link_gap_350(void)  { link_gap(0x015E); }

/* H'22B694 and H'22B6A8. Two pairs of bytes in the module's shared area. */
void link_clear_0FFC18(void)
{
    REG8(0x000FBC09UL) = 0x00;
    REG8(0x000FBC08UL) = 0x00;
}

void link_clear_0FFC16(void)
{
    REG8(0x000FBC07UL) = 0x00;
    REG8(0x000FBC06UL) = 0x00;
}

/* H'22B6D0. The two serial ports bridged to each other, and the loop does
 * not come back until it has seen "TrME" go out on both of them.
 *
 * Each port's receive goes into the OTHER port's transmit queue: a byte off
 * SCI0 lands in the ring at H'0FBC0A, which is SCI1's, and a byte off SCI1
 * lands in the ring at H'0FBC7D, which is SCI0's.  Both rings are H'6F
 * bytes with a write index and a read index -- H'0FBC08/H'0FBC09 for the
 * first, H'0FBC06/H'0FBC07 for the second -- and link_clear_0FFC18 and
 * link_clear_0FFC16 are what zero the two pairs.
 *
 * What is counted is not what came in but what went out: each time a byte
 * is handed to a transmit register it is compared with the byte expected
 * next, and four in a row spells H'54 H'72 H'4D H'45 -- "TrME".  A byte
 * that is not the expected one puts the count back to nought.  The byte
 * expected next is set only when a byte ARRIVES, from the count the other
 * direction has reached.
 *
 * Two oddities, both faithful.  A receive error on EITHER port writes H'21
 * to SCI1's transmit register, not to the port that erred.  And the "count
 * is nought" test is a register compare against E6 rather than an
 * immediate; E6 is nought there because the EXTU.L four instructions above
 * cleared it, and the only two paths that reach the test go through that
 * EXTU.L.
 *
 * It answers H'0001, and only ever that. */
/* NOT ENTERED BY ANY CASE. Its one caller is link_bridge_run,
 * which is never entered either. */
u16 link_bridge_pass(void)
{
    u16 sent1 = 0;          /* R3  -- the run of expected bytes out of SCI1 */
    u16 sent0 = 0;          /* E3  -- and out of SCI0 */
    u8 want = 0x00;         /* R5H -- the byte expected next */

    link_clear_0FFC18();
    link_clear_0FFC16();
    link_line_release();

    while (!(SSR1 & SSR_TDRE)) { }
    TDR1 = 0x4F;
    SSR1 &= (u8)~SSR_TDRE;

    for (;;) {
        if (sent1 == 0x0004 && sent0 == 0x0004) return 0x0001;

        if (SSR1 & SSR_TDRE) {
            if (REG8(0x000FBC08UL) != REG8(0x000FBC09UL)) {
                const u8 at = REG8(0x000FBC09UL);
                u8 b;

                REG8(0x000FBC09UL) = (u8)(at + 1);
                b = REG8(0x000FBC0AUL + (u32)at);
                TDR1 = b;
                if (b == want) sent1++; else sent1 = 0;
                SSR1 &= (u8)~SSR_TDRE;
                if (REG8(0x000FBC09UL) > 0x6E) REG8(0x000FBC09UL) = 0x00;
            }
        }

        if (SSR0 & SSR_TDRE) {
            if (REG8(0x000FBC06UL) != REG8(0x000FBC07UL)) {
                const u8 at = REG8(0x000FBC07UL);
                u8 b;

                REG8(0x000FBC07UL) = (u8)(at + 1);
                b = REG8(0x000FBC7DUL + (u32)at);
                TDR0 = b;
                if (b == want) sent0++; else sent0 = 0;
                SSR0 &= (u8)~SSR_TDRE;
                if (REG8(0x000FBC07UL) > 0x6E) REG8(0x000FBC07UL) = 0x00;
            }
        }

        if ((SSR0 & SSR_RX_ERRORS) != 0) {
            (void)RDR0;
            SSR0 = (u8)(SSR0 & 0xC7);
            TDR1 = 0x21;
            SSR1 &= (u8)~SSR_TDRE;
        }

        if (SSR0 & SSR_RDRF) {
            const u8 at = REG8(0x000FBC08UL);

            REG8(0x000FBC08UL) = (u8)(at + 1);
            REG8(0x000FBC0AUL + (u32)at) = RDR0;
            if (REG8(0x000FBC08UL) > 0x6E) REG8(0x000FBC08UL) = 0x00;
            SSR0 &= (u8)~SSR_RDRF;

            if (sent1 == 0x0000)      want = 0x54;
            else if (sent1 == 0x0001) want = 0x72;
            else if (sent1 == 0x0002) want = 0x4D;
            else if (sent1 == 0x0003) want = 0x45;
        }

        if ((SSR1 & SSR_RX_ERRORS) != 0) {
            (void)RDR1;
            SSR1 = (u8)(SSR1 & 0xC7);
            TDR1 = 0x21;
            SSR1 &= (u8)~SSR_TDRE;
        }

        if (SSR1 & SSR_RDRF) {
            const u8 at = REG8(0x000FBC06UL);

            REG8(0x000FBC06UL) = (u8)(at + 1);
            REG8(0x000FBC7DUL + (u32)at) = RDR1;
            if (REG8(0x000FBC06UL) > 0x6E) REG8(0x000FBC06UL) = 0x00;
            SSR1 &= (u8)~SSR_RDRF;

            if (sent0 == 0x0000)      want = 0x54;
            else if (sent0 == 0x0001) want = 0x72;
            else if (sent0 == 0x0002) want = 0x4D;
            else if (sent0 == 0x0003) want = 0x45;
        }
    }
}

/* H'22D936. The bridge run with interrupts off, and the link put back
 * afterwards: SCI0's receive interrupt off and on again either side, the
 * twelve bytes at H'115C46 wiped, the line stopped twice, SCI0's status
 * flags cleared by hand after the read that arms them, the three low bits
 * of H'FFFF71 taken down, the whole word at H'110C8A cleared, and bit 4 of
 * H'110C8D left up to say the screen wants laying out again. */
/* NOT ENTERED BY ANY CASE, and this one IS reached. Its single
 * caller, module_bridge_sequence, does run -- so what happened is
 * the inlining the coverage tool warns about: gcc puts the body at
 * the one call site and emits the out-of-line copy as well, and it
 * is that dead copy the list is naming. The code does run. */
void link_bridge_run(void)
{
    interrupts_off();
    SCR0 &= (u8)~0x40;

    REG8(0x00110C93UL) = 0x00;
    REG8(0x00110C94UL) = 0x00;
    link_clear_11A612();
    link_send_stop();

    (void)link_bridge_pass();

    (void)RDR0;
    SSR0 &= (u8)~0x80;
    SSR0 &= (u8)~0x40;
    SSR0 &= (u8)~0x20;
    SSR0 &= (u8)~0x10;
    SSR0 &= (u8)~0x08;
    SCR0 |= 0x40;
    link_send_stop();

    REG8(0x00110C96UL) = 0x00;
    REG8(0xFFFF71UL) = (u8)(REG8(0xFFFF71UL) & 0xF8);
    REG16(0x00110C8AUL) = 0x0000;
    interrupts_on();
    REG8(0x00110C8DUL) |= 0x10;
}

/* ---- the receive-error interrupt --------------------------------------
 * H'22A3C4. Framing, parity and overrun all come here.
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

    if (REG8(0x0011EED8UL) == 0x01) {
        REG16(0x0011EEE0UL) = (u16)(REG16(0x0011EEE0UL) + 1);
        REG8(0x0011EEDEUL) = (u8)(REG8(0x0011EEDEUL) - 1);
        REG16(0xFFFF72UL) = 0x0000;
    }

    if (REG8(0x0011EED8UL) == 0x02 || REG8(0x0011EED8UL) == 0x04) {
        REG16(0x0011EEE0UL) = 0x0000;
        REG8(0x0011EED8UL) = 0x01;
        REG8(0x0011EEDEUL) = 0x00;
        REG16(0xFFFF72UL) = 0x0000;
        REG8(0x0011EEC0UL) = 0x08;
        REG8(0x0011EED5UL) = 0xFF;
        SSR0 &= (u8)~0x40;
        link_send_start();
    }

    if (REG8(0x0011EEC0UL) == 0x04 && REG8(0x0011EED8UL) == 0x00) {
        REG8(0xFFFF60UL) &= (u8)~0x02;
        REG16(0xFFFF72UL) = 0x0000;
        SSR0 &= (u8)~0x40;

        REG8(0x0011EEDDUL) = RDR0;
        ones = 0;
        for (i = 0; i < 0x08; i++) {
            v = REG8(0x0011EEDDUL);
            if (v & 0x01) ones++;
            REG8(0x0011EEDDUL) = (u8)(v >> 1);
        }

        REG8(0x0011EEC0UL) = (u8)((ones > 0x04) ? 0x05 : 0x06);
        link_send_start();
    }

    if (SSR0 & 0x10) REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x04);
    if (SSR0 & 0x20) REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x01);

    SSR0 &= (u8)~0x20;
    SSR0 &= (u8)~0x10;
    SSR0 &= (u8)~0x08;
}

/* ---- the transmit interrupt -------------------------------------------
 * H'228F82. One byte goes out per interrupt, and which byte it is comes out
 * of the message number in H'11EEC3 and the index in H'11EEC8.
 *
 * Every message starts with the same byte -- the number in the high nibble
 * and the sub-code in the low -- and ends by setting the state to 2, which
 * is how the head of the handler knows to send the checksum next. Between
 * them each message has its own payload, and that is all that differs.
 *
 * The long ones are block transfers: H'11EEC1 counts which 512-byte block
 * this is, the length that goes out is what is left of the whole thing, and
 * the payload is read straight out of the buffer the pattern lives in.
 */

/* The first byte of a frame. */
static void tx_head_byte(void)
{
    REG8(0x0011EEC5UL) = (u8)((u8)(REG8(0x0011EEC3UL) << 4) | REG8(0x0011EEC4UL));
}

/* Where in the transfer this block starts: the block number doubled as a
 * byte and then put in the high half, so H'200 per block -- and a block
 * number of H'80 or more wraps rather than overflowing. */
static u16 tx_block_offset(void)
{
    return (u16)((u16)(u8)(REG8(0x0011EEC1UL) << 1) << 8);
}

/* Whatever is left of the transfer, capped at one block. */
static void tx_length_left(u16 total)
{
    u16 left = (u16)(total - tx_block_offset());

    REG16(0x0011EECAUL) = left;
    if (left > 0x0200) {
        left = 0x0200;
        REG16(0x0011EECAUL) = left;
    }
    REG8(0x0011EEC5UL) = REG8(0x0011EECAUL);   /* the high byte */
}

/* H'22A38C, and its copy at H'22A38A. The byte out, into the checksum, TDRE
 * cleared, and on to the next index. */
static void tx_byte_out(void)
{
    const u8 b = REG8(0x0011EEC5UL);

    TDR0 = b;
    REG8(0x0011EEC6UL) = (u8)(REG8(0x0011EEC6UL) + b);
    SSR0 &= (u8)~0x80;
    REG16(0x0011EEC8UL) = (u16)(REG16(0x0011EEC8UL) + 1);
}

/* Message 9. One byte and nothing else. */
static void tx_msg_09(void)
{
    if (REG16(0x0011EEC8UL) == 0x0000) {
        tx_head_byte();
        REG8(0x0011EEC0UL) = 0x02;
    }
}

/* Message 11. Four bytes from H'115C6A.
 *
 * NO V1 ADDRESS of its own: this is one arm of the transmit interrupt's
 * message table, which V1 writes out inline, so the addresses below are
 * citations of those instructions rather than a claim about where a routine
 * starts.
 *
 * H'115C69 below is a base MINUS ONE and neither build ever reads it: V1
 * writes the four cases out one at a time -- H'2291F0 reads H'115C6A for
 * i == 1, H'229208 reads H'115C6B for i == 2, and so on to H'115C6D -- and
 * the C folds the four arms into one index. tools/staleaddr.py has it in
 * the "neither" class for that reason, which is the class's own
 * explanation: an offset into a block rather than an address. Said here
 * because a reader who went looking for H'115C69 in V1's listing would not
 * find it and would be right not to. */
static void tx_msg_0B(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x0002;
        link_gap_100();
    } else if (i <= 0x0004) {
        REG8(0x0011EEC5UL) = REG8(0x00115C69UL + i);
        link_gap_100();
        if (i == 0x0004) REG8(0x0011EEC0UL) = 0x02;
    }
}

/* Message 1. A pattern's H'12-byte record, chosen by H'115C6E. */
static void tx_msg_01(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x0012;
        link_gap_100();
    } else if (i == 0x0001) {
        REG8(0x0011EEC5UL) = REG8(0x00115C6EUL);
        link_gap_100();
    } else {
        const u32 at = 0x00115A4EUL
                     + (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x00115C6EUL))
                     + (u32)(u16)(i - 2);

        REG32(0x0011EECCUL) = at;
        REG8(0x0011EEC5UL) = REG8(at);
        if ((u16)(i - 1) == REG16(0x0011EECAUL)) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 2. The slot's H'0B bytes at H'1158FE. V2 sends H'10 of them. */
static void tx_msg_02(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x000B;
        link_gap_100();
    } else if (i == 0x0001) {
        REG8(0x0011EEC5UL) = REG8(0x00115C6EUL);
        link_gap_100();
    } else {
        const u32 at = 0x001158FEUL
                     + (u32)(long)(short)(u16)(0x0C * (u16)REG8(0x00115C6EUL))
                     + (u32)(u16)(i - 2);

        REG32(0x0011EECCUL) = at;
        REG8(0x0011EEC5UL) = REG8(at);
        if ((u16)(i - 1) == REG16(0x0011EECAUL)) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 3. Twelve bytes from H'115C46, and the panel told the link is
 * busy. The gap after each byte is longer while H'115C4E is H'10 or more. */
static void tx_msg_03(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x000C;
        link_gap_100();
        REG8(0x00110C8EUL) |= 0x01;
    } else if (i == 0x0001) {
        REG32(0x0011EECCUL) = 0x00115C45UL + i;
        REG8(0x0011EEC5UL) = REG8(0x00115C45UL + i);
        if (REG8(0x00115C4EUL) >= 0x10) link_gap_350();
        else                          link_gap_100();
    } else {
        REG32(0x0011EECCUL) = 0x00115C45UL + i;
        REG8(0x0011EEC5UL) = REG8(0x00115C45UL + i);
        if (REG16(0x0011EECAUL) == i) {
            REG8(0x0011EEC0UL) = 0x02;
            link_gap_100();
        } else {
            link_gap_10();
        }
    }
}

/* Messages 4 and 6. One byte each. */
static void tx_msg_04(void)
{
    if (REG16(0x0011EEC8UL) == 0x0000) {
        tx_head_byte();
        REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 7. Eight bytes of machine state from H'110C8A, or twelve when bit
 * 5 of H'110C8F is up. */
static void tx_msg_07(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        /* H'2294EA. Eight, flat: V2 adds four more while bit 5 of
         * H'110C8F is up, and this build does not ask. */
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x0008;
        link_gap_100();
    } else {
        REG32(0x0011EECCUL) = 0x00110C89UL + i;
        REG8(0x0011EEC5UL) = REG8(0x00110C89UL + i);
        if (REG16(0x0011EECAUL) == i) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 8. Three bytes from H'115C6F, and its sub-code comes from the low
 * nibble of H'110C92 rather than from H'11EEC4. */
static void tx_msg_08(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        const u8 sub = (u8)(REG8(0x00110C92UL) & 0x0F);

        REG8(0x0011EEC4UL) = sub;
        REG8(0x0011EEC5UL) = (u8)((u8)(REG8(0x0011EEC3UL) << 4) | sub);
        link_gap_100();
    } else if (i <= 0x0003) {
        REG8(0x0011EEC5UL) = REG8(0x00115C6EUL + i);
        if (i == 0x0003) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 12. H'15 bytes from H'0FFFE1, with the first two named. */
static void tx_msg_0C(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x000F;   /* H'2295E2; V2 sends H'15 */
        link_gap_100();
    } else if (i == 0x0001) {
        REG8(0x0011EEC5UL) = REG8(0x000FFFF1UL);
        link_gap_100();
    } else if (i == 0x0002) {
        REG8(0x0011EEC5UL) = REG8(0x000FFFF2UL);
        link_gap_100();
    } else {
        /* H'229626. The block starts at H'0FFFDF, two bytes below V2's
         * H'0FFFE1. */
        REG32(0x0011EECCUL) = 0x000FFFDFUL + i;
        REG8(0x0011EEC5UL) = REG8(0x000FFFDFUL + i);
        if ((u16)(i - 2) == REG16(0x0011EECAUL)) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 13. H'14 bytes from H'100C69. */
static void tx_msg_0D(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x0014;
        link_gap_100();
    } else {
        REG32(0x0011EECCUL) = 0x00100C69UL + i;
        REG8(0x0011EEC5UL) = REG8(0x00100C69UL + i);
        if (REG16(0x0011EECAUL) == i) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Message 14. One byte, and then the whole exchange is dropped: the second
 * time round it clears everything and stops the transmitter without sending
 * anything at all. Returns 0 when nothing is to go out. */
static int tx_msg_0E(void)
{
    if (REG16(0x0011EEC8UL) == 0x0000) {
        tx_head_byte();
        link_gap_100();
        return 1;
    }

    /* H'2296F6. V2 puts H'11EEC4 down here as well; this build does not. */
    REG16(0x0011EEC8UL) = 0x0000;
    REG8(0x0011EEC1UL) = 0x00;
    link_gap_100();
    link_send_stop();
    REG8(0x0011EEC0UL) = 0x00;
    return 0;
}

/* ---- message 5, the block transfers -----------------------------------
 * H'22971A. Fourteen of them, chosen by the sub-code in H'11EEC4. They all
 * have the same three-byte preamble -- the header, then the length of this
 * block high byte and low -- and then up to H'200 bytes of payload.
 */

/* The common tail of a block: one byte out of [base], and the state moved on
 * when the last of the block has gone. [bias] is where the payload starts in
 * the index, which is 3 for most of them and 4 for the one with an extra
 * byte in front. */
static void tx_block_byte(u32 base, u16 bias)
{
    const u16 i  = REG16(0x0011EEC8UL);
    const u32 at = base + (u32)(u16)(tx_block_offset() + i - bias);

    REG32(0x0011EECCUL) = at;
    REG8(0x0011EEC5UL) = REG8(at);
    if ((u16)(i - (u16)(bias - 1)) == REG16(0x0011EECAUL)) {
        REG8(0x0011EEC0UL) = 0x02;
    }
}

/* The low byte of the length, and the end of a transfer that has none. */
static void tx_length_low(void)
{
    REG8(0x0011EEC5UL) = REG8(0x0011EECBUL);
    if (REG16(0x0011EECAUL) == 0) REG8(0x0011EEC0UL) = 0x02;
}

/* Sub-codes 1 and 2: a fixed-length buffer. */
static void tx_blk_fixed(u16 total, u32 base)
{
    const u16 i = REG16(0x0011EEC8UL);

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

/* Sub-code 3. The length is a stitch count out of H'0FBDF0, capped at H'1B,
 * multiplied by the two bytes at H'0FC1F2 and H'0FC1F3 and with H'AE of
 * header added -- and if that comes to more than H'3DB6 it is clamped and
 * the panel is told the pattern was too big. */
static void tx_blk_sub3(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
    } else if (i == 0x0001) {
        const u8 b = REG8(0x000FBDF0UL);
        u16 n = (u16)((b > 0x1B) ? 0x001B : (u16)b);
        u32 prod;
        u16 total;

        REG16(0x0011EECAUL) = n;
        prod = (u32)(u16)((u16)REG8(0x000FC1F2UL) *
                          (u16)REG8(0x000FC1F3UL)) * (u32)n;
        total = (u16)((u16)prod + 0x00AE);
        REG16(0x0011EECAUL) = total;
        if (total > 0x3DB6) {
            total = 0x3DB6;
            REG16(0x0011EECAUL) = total;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        }
        tx_length_left(total);
        link_gap_100();
    } else if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
    } else {
        tx_block_byte(0x000FC1F0UL, 3);
        link_gap_100();
    }
}

/* Sub-code 4. Nine named bytes and then the payload, which is addressed as a
 * longword: the block number times H'200 plus a base out of H'11F0CA and a
 * pointer out of H'11EED0, so this one can reach past 64K. Running past the
 * end of the buffer -- more than H'10000 from the pointer -- raises the same
 * "too big" bit. */
static void tx_blk_sub4(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    /* H'229B0E. Seven indexed arms and a default, against V2's nine and a
     * default: V2 sends H'11EEE2 and H'11F0CD where this build sends
     * H'0FFFFC, H'0FFFFD and H'0FFFFE, and its length comes from H'11EEE2
     * less the block offset where this one's is the product of the two
     * bytes at H'0FFFFC and H'0FFFFD less the block times H'200.
     *
     * The address in the default arm is that product again, times the byte
     * at H'11EED6, and the index is taken back by six, not by eight. */
    switch (i) {
    case 0x0000:
        tx_head_byte();
        link_gap_100();
        return;
    case 0x0001: {
        u16 left = (u16)((u16)((u16)REG8(0x000FFFFCUL)
                               * (u16)REG8(0x000FFFFDUL))
                         - (u16)((u16)REG8(0x0011EEC1UL) << 9));

        REG16(0x0011EECAUL) = left;
        if (left > 0x0200) {
            left = 0x0200;
            REG16(0x0011EECAUL) = left;
        }
        REG8(0x0011EEC5UL) = (u8)(left >> 8);
        link_gap_100();
        return;
    }
    case 0x0002:
        REG8(0x0011EEC5UL) = REG8(0x0011EECBUL);
        if (REG16(0x0011EECAUL) == 0) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
        return;
    case 0x0003: REG8(0x0011EEC5UL) = REG8(0x0011EED6UL); link_gap_100(); return;
    case 0x0004: REG8(0x0011EEC5UL) = REG8(0x000FFFFCUL); link_gap_100(); return;
    case 0x0005: REG8(0x0011EEC5UL) = REG8(0x000FFFFDUL); link_gap_100(); return;
    case 0x0006: REG8(0x0011EEC5UL) = REG8(0x000FFFFEUL); link_gap_100(); return;
    default:     break;
    }

    {
        const u32 cells = (u32)REG8(0x000FFFFCUL)
                        * (u32)REG8(0x000FFFFDUL)
                        * (u32)REG8(0x0011EED6UL);
        const u32 off = cells
                      + ((u32)REG8(0x0011EEC1UL) << 9)
                      + (u32)REG16(0x0011EEC8UL)
                      - 7;
        const u32 at  = REG32(0x0011EED0UL) + off;
        const u32 end = REG32(0x0011EED0UL) + 0x00010000UL;

        REG32(0x0011EEEEUL) = off;
        REG32(0x0011EECCUL) = at;
        if (end < at) REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);

        REG8(0x0011EEC5UL) = REG8(at);
        if ((u16)(i + 0xFFFA) == REG16(0x0011EECAUL)) REG8(0x0011EEC0UL) = 0x02;
        link_gap_100();
    }
}

/* Sub-code 5. Four named bytes, and a length that is the two bytes at
 * H'0FFFFA multiplied together plus five. */
static void tx_blk_sub5(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
    } else if (i == 0x0001) {
        u16 total = (u16)((u16)((u16)REG8(0x000FFFFAUL) *
                                (u16)REG8(0x000FFFFBUL)) + 0x0005);

        REG16(0x0011EECAUL) = total;
        if (total > 0x0BBD) {
            total = 0x0BBD;
            REG16(0x0011EECAUL) = total;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        }
        tx_length_left(total);
        link_gap_100();
    } else if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
    } else if (i == 0x0003) {
        REG8(0x0011EEC5UL) = REG8(0x000FFFFEUL);
        link_gap_100();
    } else {
        tx_block_byte(0x000FFFFAUL, 4);
        link_gap_100();
    }
}

/* Sub-code 6. The same eight-or-twelve bytes of machine state as message 7. */
static void tx_blk_sub6(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x0008;
        if (REG8(0x00110C8FUL) & 0x20) {
            REG16(0x0011EECAUL) = (u16)(REG16(0x0011EECAUL) + 0x0004);
        }
    } else {
        REG32(0x0011EECCUL) = 0x00110C89UL + i;
        REG8(0x0011EEC5UL) = REG8(0x00110C89UL + i);
        if (REG16(0x0011EECAUL) == i) REG8(0x0011EEC0UL) = 0x02;
    }
    link_gap_100();
}

/* Sub-code 7. The length is not known in advance: the buffer at H'100C68 is
 * scanned two bytes at a time for the pair H'80 H'81, which is the end of
 * the pattern, and the length is however far that was -- or a whole block if
 * it is not in this one. H'11EED4 remembers that the marker landed exactly
 * on a block boundary, so the next block does not scan again.
 *
 * H'11F53A is how much of the buffer is real; a block that starts past that
 * sends nothing and raises the "too big" bit. */
static void tx_blk_sub7(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
        return;
    }

    if (i == 0x0001) {
        u32 at;

        REG16(0x0011EECAUL) = 0x0000;

        if (REG8(0x0011EED4UL) == 0x01) {
            REG8(0x0011EED4UL) = 0x00;
        } else {
            u16 n = 0;

            while (n < 0x0200) {
                u32 a = 0x00100C68UL + (u32)(u16)(tx_block_offset() + n);
                u8  b;

                REG32(0x0011EECCUL) = a;
                b = REG8(a);
                REG8(0x0011EEC5UL) = b;

                if (b == 0x80) {
                    a = 0x00100C68UL +
                        (u32)(u16)(tx_block_offset() + n + 1);
                    REG32(0x0011EECCUL) = a;
                    b = REG8(a);
                    REG8(0x0011EEC5UL) = b;
                    if (b == 0x81) {
                        REG16(0x0011EECAUL) =
                            (u16)(REG16(0x0011EECAUL) + 2);
                        if (REG16(0x0011EECAUL) == 0x0200) {
                            REG8(0x0011EED4UL) = 0x01;
                        }
                        break;
                    }
                }
                REG16(0x0011EECAUL) = (u16)(REG16(0x0011EECAUL) + 2);
                n = (u16)(n + 2);
            }
        }

        /* H'22A0CA.  V3 works the last address out from a length it keeps
         * in H'11F53A; this build has no such variable and compares against
         * the fixed H'100C69 instead. */
        at  = 0x00100C68UL + (u32)(long)(short)tx_block_offset();
        REG32(0x0011EECCUL) = at;
        if (at > 0x00100C69UL) {
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
            REG16(0x0011EECAUL) = 0x0000;
        }
        REG8(0x0011EEC5UL) = REG8(0x0011EECAUL);
        return;
    }

    if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
        return;
    }

    tx_block_byte(0x00100C68UL, 3);
    link_gap_100();
}

/* Sub-code 8. A length that lives in the two bytes at H'100C66 and is capped
 * at one. */
static void tx_blk_sub8(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
    } else if (i == 0x0001) {
        u16 total = REG16(0x00100C66UL);

        REG16(0x0011EECAUL) = total;
        if (total > 0x0001) {
            total = 0x0001;
            REG16(0x0011EECAUL) = total;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        }
        tx_length_left(total);
    } else if (i == 0x0002) {
        tx_length_low();
    } else {
        tx_block_byte(0x00100C69UL, 3);
    }
    link_gap_100();
}

/* Sub-codes 9, 12, 13 and 14: four short fixed blocks. */
static void tx_blk_short(u16 total, u32 base, u16 bias)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = total;
    } else {
        const u32 at = base + (u32)(u16)(i - bias);

        REG32(0x0011EECCUL) = at;
        REG8(0x0011EEC5UL) = REG8(at);
        if (REG16(0x0011EECAUL) == i) REG8(0x0011EEC0UL) = 0x02;
    }
    link_gap_100();
}

/* Sub-code 13, which is the one that does not keep the pointer. */
static void tx_blk_sub13(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        REG16(0x0011EECAUL) = 0x0007;
    } else {
        REG8(0x0011EEC5UL) = REG8(0x00100C80UL + (u32)(u16)(i - 1));
        if (REG16(0x0011EECAUL) == i) REG8(0x0011EEC0UL) = 0x02;
    }
    link_gap_100();
}

/* Sub-code 11. The length is H'AF for each of a count that is looked up
 * twice: the pattern's record gives an index, and H'0FBE0C gives the count.
 * The clamp here is on the H'20-bit product, not on the word. */
static void tx_blk_sub11(void)
{
    const u16 i = REG16(0x0011EEC8UL);

    if (i == 0x0000) {
        tx_head_byte();
        link_gap_100();
    } else if (i == 0x0001) {
        const u32 rec = 0x00115A4EUL +
            (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x00115C6EUL));
        const u8  n   = REG8(0x000FBE0CUL + (u32)REG8(rec));
        const u32 prod = 0x00AFUL * (u32)(u16)(n + 1);
        u16 total = (u16)prod;

        REG16(0x0011EECAUL) = total;
        /* H'229E78. The ceiling is H'13880 here and the length it is cut
         * down to H'3880; V3 has H'11940 and H'1940. */
        if (prod > 0x00013880UL) {
            total = 0x3880;
            REG16(0x0011EECAUL) = total;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        }
        tx_length_left(total);
        link_gap_100();
    } else if (i == 0x0002) {
        tx_length_low();
        link_gap_100();
    } else {
        /* H'229F1A. The block is read from H'44E00, not V3's H'4D2D0. */
        tx_block_byte(0x00044E00UL, 3);
        link_gap_100();
    }
}

static void tx_msg_05(void)
{
    switch (REG8(0x0011EEC4UL)) {
    case 0x01: tx_blk_fixed(0x0400, 0x000FBDF0UL); break;
    case 0x02: tx_blk_fixed(0x00AA, 0x00100BB8UL); break;   /* V2: H'AC */
    case 0x03: tx_blk_sub3();  break;
    case 0x04: tx_blk_sub4();  break;
    case 0x05: tx_blk_sub5();  break;
    case 0x06: tx_blk_sub6();  break;
    case 0x07: tx_blk_sub7();  break;
    case 0x08: tx_blk_sub8();  break;
    case 0x09: tx_blk_short(0x000C, 0x00115C52UL, 1); break;
    case 0x0B: tx_blk_sub11(); break;
    case 0x0C: tx_blk_short(0x0003, 0x000FFFF4UL, 1); break;   /* V2: 4 */
    case 0x0D: tx_blk_sub13(); break;
    default:   break;   /* including H'0A, which sends the header only */
    }
}


/* ---- the transmit interrupt itself ------------------------------------- */
void isr_sci0_txi_body(void)
{
    switch (REG8(0x0011EEC0UL)) {
    case 0x05:
        /* A retry: start the message again, and give up after five. */
        REG8(0x0011EEC0UL) = 0x01;
        REG16(0x0011EEC8UL) = 0x0000;
        REG8(0x0011EED7UL) = (u8)(REG8(0x0011EED7UL) + 1);
        link_delay(0x000A);
        if (REG8(0x0011EED7UL) == 0x05) {
            link_send_stop();
            REG8(0x0011EED7UL) = 0x00;
            return;
        }
        break;

    case 0x06:
        /* A timeout: another block, unless H'200 of them have gone by, in
         * which case the message is abandoned and whatever it was for is
         * put back the way it was. */
        REG8(0x0011EEC1UL) = (u8)(REG8(0x0011EEC1UL) + 1);
        REG16(0x0011EEC8UL) = 0x0000;
        if (REG16(0x0011EECAUL) >= 0x0200) {
            REG8(0x0011EEC0UL) = 0x01;
            break;
        }
        /* H'229004. Two stores, not three: V2 puts H'11EEC4 down here as
         * well. And message seven's arm is FOUR bit-clears on H'110C8D and
         * nothing else -- V2 follows them with a mask on H'110C8A, a second
         * mask on H'110C8D and a bit of H'110C8F. */
        REG8(0x0011EEC1UL) = 0x00;
        link_send_stop();
        if (REG8(0x0011EEC3UL) == 0x03) {
            link_clear_11A612();
        } else if (REG8(0x0011EEC3UL) == 0x06) {
            REG8(0x00110C96UL) = 0xFD;
        } else if (REG8(0x0011EEC3UL) == 0x07) {
            REG8(0x00110C8DUL) &= (u8)~0x01;
            REG8(0x00110C8DUL) &= (u8)~0x02;
            REG8(0x00110C8DUL) &= (u8)~0x40;
            REG8(0x00110C8DUL) &= (u8)~0x80;
        }
        REG8(0x0011EEC0UL) = 0x00;
        return;

    case 0x07:
        REG16(0x0011EEC8UL) = 0x0000;
        REG8(0x0011EEC1UL) = 0x00;
        REG8(0x0011EEC0UL) = 0x00;
        link_send_stop();
        return;

    case 0x02:
        /* The checksum. */
        REG8(0x0011EEC5UL) = REG8(0x0011EEC6UL);
        REG8(0x0011EEC0UL) = 0x03;
        break;

    case 0x03:
        /* Turn the line round and wait for the answer. */
        REG8(0x0011EEC0UL) = 0x04;
        link_send_stop();
        REG16(0xFFFF72UL) = 0x0000;
        REG8(0xFFFF60UL) |= 0x02;
        return;

    case 0x08:
        /* Answering something that came in. */
        if (REG16(0x0011EEC8UL) == 0x0000) {
            REG8(0x0011EEC5UL) = REG8(0x0011EED5UL);
            link_gap_100();
        } else if (REG16(0x0011EEC8UL) == 0x0001) {
            if (REG8(0x0011EEDBUL) == 0x06) {
                REG8(0x00110C96UL) = 0x01;
                REG8(0x00110C99UL) = 0x01;
                SCR0 &= (u8)~0x40;
                rom_select_sci0();
            }
            link_send_stop();
            REG8(0x0011EEC0UL) = 0x00;
            return;
        }
        break;

    default:
        break;
    }

    if (REG8(0x0011EEC0UL) == 0x01) {
        const u8 msg = REG8(0x0011EEC3UL);

        if ((u8)(msg - 1) <= 0x0D) {
            switch (msg) {
            /* H'229128 and H'22A648. Fourteen messages here against V2's
             * fifteen: both dispatch tables bound the number at H'0D.
             * Message H'0F is V2's -- eight bytes about the pattern being
             * stitched -- and nothing in this build answers to it. Message
             * 5's sub-code H'0E goes the same way, for the same reason.
             * analysis/link_protocol.md has the tables. */
            case 0x01: tx_msg_01(); break;
            case 0x02: tx_msg_02(); break;
            case 0x03: tx_msg_03(); break;
            case 0x04: tx_msg_04(); break;
            case 0x05: tx_msg_05(); break;
            case 0x06: tx_msg_04(); break;   /* H'229488, the same code */
            case 0x07: tx_msg_07(); break;
            case 0x08: tx_msg_08(); break;
            case 0x09: tx_msg_09(); break;
            case 0x0A: break;                /* straight to the byte out */
            case 0x0B: tx_msg_0B(); break;
            case 0x0C: tx_msg_0C(); break;
            case 0x0D: tx_msg_0D(); break;
            case 0x0E: if (!tx_msg_0E()) return; break;
            default: break;
            }
        }
    }

    tx_byte_out();
}

/* ---- the receive interrupt --------------------------------------------
 * H'22A4EC, not the H'232642 this carried, which is in the middle of
 * module_run_step's own counting. H'22A4EC is the four pushes, the read of
 * RDR0 into H'11EEDD, SSR0 bit 6 down and H'FFFF72 zeroed, which is exactly
 * what the routine below opens with; the transmit body ends at H'22A3C2 and
 * the error body runs from H'22A3C4 to H'22A4EA.
 *
 * The mirror image of the transmit side: one byte per interrupt,
 * put where the message says it goes.
 *
 * H'11EED8 is the receive state -- 0 waiting for the first byte of a frame,
 * 1 taking its payload, 2 and 4 waiting for the checksum -- H'11EEE0 is the
 * index, H'11EEE2 the length, and H'11EEDE the running sum, which is
 * compared with the byte that arrives at the end.
 */

/* Every message ends the same way: on to the next index, and the byte into
 * the sum. This is H'22B32A, and its copies at H'22B328 and inside several
 * of the handlers. */
static void rx_byte_done(void)
{
    REG16(0x0011EEE0UL) = (u16)(REG16(0x0011EEE0UL) + 1);
    REG8(0x0011EEDEUL) = (u8)(REG8(0x0011EEDEUL) + REG8(0x0011EEDDUL));
}

/* One byte into a buffer, with the pointer kept where the protocol keeps
 * it, and the state moved on when the index has reached the length. */
static void rx_store(u32 at)
{
    REG32(0x0011EEE4UL) = at;
    REG8(at) = REG8(0x0011EEDDUL);
    if (REG16(0x0011EEE2UL) == REG16(0x0011EEE0UL)) REG8(0x0011EED8UL) = 0x04;
}

/* Where a block of a long transfer starts: H'11EED9 counts them. */
static u16 rx_block_offset(void)
{
    return (u16)((u16)(u8)(REG8(0x0011EED9UL) << 1) << 8);
}

/* The end of a block: state 4 when the whole thing has arrived, state 2
 * when this was a full block and more is coming. */
static void rx_block_end(u16 reached)
{
    const u16 len = REG16(0x0011EEE2UL);

    if (reached != len) return;
    REG8(0x0011EED8UL) = (u8)((len < 0x0200) ? 0x04 : 0x02);
}

/* The two length bytes of a block transfer, high then low. */
static void rx_length_high(void)
{
    REG16(0x0011EEE2UL) = (u16)((u16)REG8(0x0011EEDDUL) << 8);
}

static void rx_length_low(void)
{
    const u16 v = (u16)(REG16(0x0011EEE2UL) | (u16)REG8(0x0011EEDDUL));

    REG16(0x0011EEE2UL) = v;
    if (v == 0) REG8(0x0011EED8UL) = 0x04;
}

/* A plain block transfer into [base]. */
static void rx_blk(u32 base)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        /* the header, already unpacked */
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
    } else {
        const u32 at = base + (u32)(u16)(rx_block_offset() + i - 3);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        rx_block_end((u16)(i - 2));
    }
}

/* Sub-code 3. The same, with the length capped at H'3DB6. */
static void rx_blk_sub3(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
        if (REG16(0x0011EEE2UL) > 0x3DB6) {
            REG16(0x0011EEE2UL) = 0x3DB6;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        }
    } else if (i != 0x0000) {
        const u32 at = 0x000FC1F0UL + (u32)(u16)(rx_block_offset() + i - 3);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        rx_block_end((u16)(i - 2));
    }
}

/* Sub-code 4. Nine named bytes, then a payload addressed as a longword out
 * of H'11EEE8 -- and one that runs past H'10000 from there is clamped to the
 * last byte rather than being allowed to write outside the buffer. */
/* NO V1 ADDRESS: inlined, and two of its three lines are V2's. V1 writes
 * H'11EED8 and H'110C8E out at H'22AED6, in the one place that wants them,
 * and does not touch H'11F0CA at all -- that word is V2's RAM, named
 * nowhere in V1's image. Kept as a helper of the port's, with the H'11F0CA
 * line gone. */
static void rx_blk_sub4_arrived(void)
{
    REG8(0x0011EED8UL) = 0x04;
    REG8(0x00110C8EUL) = REG8(0x000FFFFEUL);
}

static void rx_blk_sub4(void)
{
    const u16 i = REG16(0x0011EEE0UL);
    u32 base, off, at, end;
    int n;

    /* H'22AD82 is a table of SEVEN longwords -- indices nought to six -- and
     * H'22AD68's bound is H'06. V2's is nine entries: it has a second
     * length pair at its 4 and 5, and its index 3 writes H'11F0C9 and
     * H'11F0CA, which are V2's RAM. V1's index 3 writes H'11EEED, and its
     * index 2 is rx_length_low -- the OR with the zero test -- where V2's
     * is the OR alone.
     *
     * The address the byte goes to is worked out differently as well.
     * H'22AE1E multiplies H'0FFFFC by H'0FFFFD, sign-extends that to a
     * longword and multiplies it by H'11EEED; V2 adds the word at H'11F0CA
     * instead. And H'22AEC2 compares the index less SIX with the length,
     * where V2 uses eight.
     *
     * The offset's bias is SEVEN, and that is the same six-or-eight
     * difference one step along: H'22AE54 is
     *
     *     7A 15 FF FF FF F9    ADD.L #H'FFFFFFF9,ER5
     *
     * and H'FFFFFFF9 is minus SEVEN. V2's and V3's are H'FFFFFFF7, minus
     * nine, which is their nine-byte header against V1's seven. This line
     * read 9 until it was measured -- the port carried V2's constant over,
     * the terminator above was corrected to six during the hand pass and
     * this was not, and the low nibble of the immediate reads as a 9 if it
     * is not decoded as two's complement. Every payload byte of every bulk
     * block landed two bytes low.
     *
     * The suite did not catch it: 8,053 of 8,053 passed with the offset
     * wrong, so no case both executes this arm and compares what it
     * writes. What caught it was running this beside the ROM --
     * ../applicationv5/tools/v1_differential.dart --also-v1, where the ROM
     * puts the first payload byte at
     * base + H'0FFFFC x H'0FFFFD x H'11EEED + 0 for index seven and this
     * put it two below. tx_blk_sub4's own bias, above, was already seven.
     * analysis/inherited_from_v2.md section 9 has the whole of it. */
    switch (i) {
    case 0x0000: return;
    case 0x0001: rx_length_high(); return;
    case 0x0002: rx_length_low();  return;
    case 0x0003: REG8(0x0011EEEDUL) = REG8(0x0011EEDDUL); return;
    case 0x0004: REG8(0x000FFFFCUL) = REG8(0x0011EEDDUL); return;
    case 0x0005: REG8(0x000FFFFDUL) = REG8(0x0011EEDDUL); return;
    case 0x0006: REG8(0x000FFFFEUL) = REG8(0x0011EEDDUL); return;
    default: break;
    }

    base = (u32)(long)(short)(u16)((u16)((u16)REG8(0x000FFFFCUL) *
                                         (u16)REG8(0x000FFFFDUL)));
    base = (u32)(base * (u32)REG8(0x0011EEEDUL));

    off = (u32)REG8(0x0011EED9UL);
    for (n = 0; n < 9; n++) off <<= 1;
    off += (u32)(u16)i;
    off -= 7;
    base += off;

    at  = REG32(0x0011EEE8UL) + base;
    REG32(0x0011EEEEUL) = base;
    end = REG32(0x0011EEE8UL) + 0x00010000UL;
    REG32(0x0011EEE4UL) = at;
    if (end < at) {
        REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        REG32(0x0011EEE4UL) = REG32(0x0011EEE8UL) + 0x0000FFFFUL;
    }

    REG8(REG32(0x0011EEE4UL)) = REG8(0x0011EEDDUL);

    if ((u16)(i - 6) == REG16(0x0011EEE2UL)) {
        if (REG16(0x0011EEE2UL) < 0x0200) rx_blk_sub4_arrived();
        else                              REG8(0x0011EED8UL) = 0x02;
    }
}

/* Sub-code 5. One extra byte in front of the payload, which is also copied
 * into the panel's busy byte. */
static void rx_blk_sub5(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        return;
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
    } else if (i == 0x0003) {
        REG8(0x000FFFFEUL) = REG8(0x0011EEDDUL);
        REG8(0x00110C8EUL) = REG8(0x0011EEDDUL);
    } else {
        const u32 at = 0x000FFFFAUL + (u32)(u16)(rx_block_offset() + i - 4);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        rx_block_end((u16)(i - 3));
    }
}

/* Sub-code 6. Eight bytes of machine state into H'110C89. H'22B0C2.
 *
 * EIGHT, never twelve. V2's handler raises the length by four when bit 5 of
 * its H'114D0F is up and puts the bit down again; the port translated that
 * byte to H'110C8F and kept the test. V1 has no such test: H'22B0C2 asks
 * whether the index is nought, sets the length to eight if it is, and
 * otherwise goes straight to the store at H'22B0DA. The same goes for
 * message 7 below, whose body is identical -- which is why the rebuild
 * gives the two of them one address. */
static void rx_blk_sub6(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        REG16(0x0011EEE2UL) = 0x0008;
        return;
    }
    rx_store(0x00110C89UL + i);
}

/* Sub-code 8. The one that remembers where the pattern ended. */
static void rx_blk_sub8(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        return;
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        rx_length_low();
    } else {
        const u32 at = 0x00100C69UL + (u32)(u16)(rx_block_offset() + i - 3);
        const u16 len = REG16(0x0011EEE2UL);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        if ((u16)(i - 2) == len) {
            if (len < 0x0200) {
                REG8(0x0011EED8UL) = 0x04;
                REG32(0x00100C64UL) =
                    (u32)(u16)(rx_block_offset() + len);
            } else {
                REG8(0x0011EED8UL) = 0x02;
            }
        }
    }
}

/* Sub-code 11. The length is checked against H'11940 with the block number
 * folded in, so a transfer that would run past the buffer is cut to one. */
static void rx_blk_sub11(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        return;
    } else if (i == 0x0001) {
        rx_length_high();
    } else if (i == 0x0002) {
        u32 total;

        rx_length_low();
        total = (u32)(u16)(rx_block_offset() + REG16(0x0011EEE2UL));
        /* H'22B03A. H'13880, as on the sending side; V3 has H'11940. */
        if (total > 0x00013880UL) {
            REG16(0x0011EEE2UL) = 0x0001;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
        }
    } else {
        const u32 at = REG32(0x0011EEE8UL) +
                       (u32)(u16)(rx_block_offset() + i - 3);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        rx_block_end((u16)(i - 2));
    }
}

/* Message 5's fourteen sub-codes. H'22AA72. */
static void rx_msg_05(void)
{
    switch (REG8(0x0011EEDCUL)) {
    case 0x01: rx_blk(0x000FBDF0UL); break;
    case 0x02: rx_blk(0x00100BB8UL); break;
    case 0x03: rx_blk_sub3();  break;
    case 0x04: rx_blk_sub4();  break;
    case 0x05: rx_blk_sub5();  break;
    case 0x06: rx_blk_sub6();  break;
    case 0x07: rx_blk(0x00100C68UL); break;
    case 0x08: rx_blk_sub8();  break;
    case 0x09:
        if (REG16(0x0011EEE0UL) == 0x0000) REG16(0x0011EEE2UL) = 0x000C;
        else rx_store(0x00115C51UL + REG16(0x0011EEE0UL));
        break;
    case 0x0B: rx_blk_sub11(); break;
    case 0x0C:
        /* H'22B2EC. The length is three, not V2's four. */
        if (REG16(0x0011EEE0UL) == 0x0000) REG16(0x0011EEE2UL) = 0x0003;
        else rx_store(0x000FFFF3UL + REG16(0x0011EEE0UL));
        break;
    case 0x0D:
        if (REG16(0x0011EEE0UL) == 0x0000) {
            REG16(0x0011EEE2UL) = 0x0007;
        } else {
            REG8(0x00100C80UL + (u32)(u16)(REG16(0x0011EEE0UL) - 1)) =
                REG8(0x0011EEDDUL);
            if (REG16(0x0011EEE2UL) == REG16(0x0011EEE0UL)) {
                REG8(0x0011EED8UL) = 0x04;
            }
        }
        break;
    default: break;   /* H'0A, which is the header alone */
    }
}


/* ---- what happens when the checksum arrives ---------------------------
 * Receive states 2 and 4. The byte that just came in is the module's sum;
 * if it matches ours the answer is H'AA and the message is acted on, and if
 * it does not the answer is H'FF and bit 3 of H'110C8A says so.
 */
static void rx_frame_done(void)
{
    REG8(0xFFFF60UL) &= (u8)~0x02;
    REG16(0xFFFF72UL) = 0x0000;

    switch (REG8(0x0011EEDBUL)) {
    /* H'22B424. H'110CA6 is written on every path, and the test is the whole
     * byte against H'0C, not a bit: H'22B432 branches to the "answer one"
     * store when H'115C49 is nought, and H'22B43C branches to the same
     * store when H'11EEDC is H'0C, so only a direction with something other
     * than H'0C in the reply puts it down. The port asked bit 3 instead,
     * did nothing at all when H'115C49 was nought, and carried two writes
     * to H'114D34 -- V2's RAM, named nowhere in V1's image. */
    case 0x03:
        REG8(0x00110C93UL) = 0x01;
        if (REG8(0x00115C49UL) != 0 && REG8(0x0011EEDCUL) != 0x0C) {
            REG8(0x00110CA6UL) = 0x00;
        } else {
            REG8(0x00110CA6UL) = 0x01;
        }
        break;
    case 0x04:
        REG8(0x00110C94UL) = REG8(0x0011EEDCUL);
        break;
    case 0x0D:
        if (REG8(0x0011EEDCUL) == 0x01)      REG8(0x00110CA3UL) = 0x01;
        else if (REG8(0x0011EEDCUL) == 0x02) REG8(0x00110CA4UL) = 0x01;
        break;
    case 0x05:
        REG8(0x00110C8EUL) &= (u8)~0x02;
        break;
    case 0x09:
        REG8(0x00110C8FUL) |= 0x80;
        break;
    case 0x01:
        REG8(0x00110C8DUL) |= 0x04;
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
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        REG16(0x0011EEE2UL) = 0x0012;
    } else if (i == 0x0001) {
        REG8(0x00115C6EUL) = REG8(0x0011EEDDUL);
        if (REG8(0x0011EEDDUL) >= 0x1C) REG8(0x00115C6EUL) = 0x1B;
    } else {
        const u32 at = 0x00115A4EUL +
            (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x00115C6EUL)) +
            (u32)(u16)(i - 2);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        if ((u16)(i - 1) == REG16(0x0011EEE2UL)) REG8(0x0011EED8UL) = 0x04;
    }
}

static void rx_msg_02(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    /* H'22A80C. The length is H'0B, not V2's H'10. */
    if (i == 0x0000) {
        REG16(0x0011EEE2UL) = 0x000B;
    } else if (i == 0x0001) {
        REG8(0x00115C6EUL) = REG8(0x0011EEDDUL);
        if (REG8(0x0011EEDDUL) >= 0x1C) REG8(0x00115C6EUL) = 0x1B;
    } else {
        const u32 at = 0x001158FEUL +
            (u32)(long)(short)(u16)(0x0C * (u16)REG8(0x00115C6EUL)) +
            (u32)(u16)(i - 2);

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        if ((u16)(i - 1) == REG16(0x0011EEE2UL)) REG8(0x0011EED8UL) = 0x04;
    }
}

/* Message 3. Twelve bytes into H'115C46. */
static void rx_msg_03(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) REG16(0x0011EEE2UL) = 0x000C;
    else             rx_store(0x00115C45UL + i);
}

/* Messages 4 and 6. The header alone. */
static void rx_msg_04(void)
{
    if (REG16(0x0011EEE0UL) == 0x0000) REG8(0x0011EED8UL) = 0x04;
}

/* Message 7. Eight bytes of machine state into H'110C89, exactly as
 * sub-code 6 above: H'22A8BA is the same five instructions as H'22B0C2 and
 * carries no test of H'110C8F either. */
static void rx_msg_07(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) {
        REG16(0x0011EEE2UL) = 0x0008;
        return;
    }
    rx_store(0x00110C89UL + i);
}

/* Message 8. Its sub-code goes straight into H'110C92, and the three bytes
 * after it are a byte and a word. */
static void rx_msg_08(void)
{
    switch (REG16(0x0011EEE0UL)) {
    case 0x0000: REG8(0x00110C92UL) = REG8(0x0011EEDCUL); break;
    case 0x0001: REG8(0x00115C6FUL) = REG8(0x0011EEDDUL); break;
    case 0x0002:
        REG16(0x00115C70UL) = (u16)((u16)REG8(0x0011EEDDUL) << 8);
        break;
    case 0x0003:
        REG16(0x00115C70UL) =
            (u16)(REG16(0x00115C70UL) | (u16)REG8(0x0011EEDDUL));
        REG8(0x0011EED8UL) = 0x04;
        break;
    default: break;
    }
}

/* Message 9. Bit 0 of H'110C8F raised when the sub-code is not zero. */
/* H'22A6D6. Three instructions and a branch: the first byte of the frame
 * ends it, and nothing else is looked at. V2 raises bit 0 of H'110C8F when
 * the sub-code is not nought, and the port had that test. */
static void rx_msg_09(void)
{
    if (REG16(0x0011EEE0UL) != 0x0000) return;

    REG8(0x0011EED8UL) = 0x04;
}

/* Message 11. Two words, each a byte at a time. */
static void rx_msg_0B(void)
{
    switch (REG16(0x0011EEE0UL)) {
    case 0x0000: break;
    case 0x0001:
        REG16(0x00115C6AUL) = (u16)((u16)REG8(0x0011EEDDUL) << 8);
        break;
    case 0x0002:
        REG16(0x00115C6AUL) =
            (u16)(REG16(0x00115C6AUL) | (u16)REG8(0x0011EEDDUL));
        break;
    case 0x0003:
        REG16(0x00115C6CUL) = (u16)((u16)REG8(0x0011EEDDUL) << 8);
        break;
    case 0x0004:
        REG16(0x00115C6CUL) =
            (u16)(REG16(0x00115C6CUL) | (u16)REG8(0x0011EEDDUL));
        REG8(0x0011EED8UL) = 0x04;
        break;
    default: break;
    }
}

/* Message 12. H'15 bytes into H'0FFFE1, with the first two named. */
static void rx_msg_0C(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    /* H'22A982 and H'22A9BA. The length is H'0F, not V2's H'15, and the
     * block starts at H'0FFFDF, not H'0FFFE1. */
    if (i == 0x0000) {
        REG16(0x0011EEE2UL) = 0x000F;
    } else if (i == 0x0001) {
        REG8(0x000FFFF1UL) = REG8(0x0011EEDDUL);
    } else if (i == 0x0002) {
        REG8(0x000FFFF2UL) = REG8(0x0011EEDDUL);
    } else {
        const u32 at = 0x000FFFDFUL + (u32)(u16)i;

        REG32(0x0011EEE4UL) = at;
        REG8(at) = REG8(0x0011EEDDUL);
        if ((u16)(i - 2) == REG16(0x0011EEE2UL)) REG8(0x0011EED8UL) = 0x04;
    }
}

/* Message 13. H'14 bytes into H'100C69. */
static void rx_msg_0D(void)
{
    const u16 i = REG16(0x0011EEE0UL);

    if (i == 0x0000) REG16(0x0011EEE2UL) = 0x0014;
    else             rx_store(0x00100C69UL + i);
}

/* Message 14. One byte, and the exchange ends there: the line is given back
 * and, if something was waiting on it, H'110CA2 is answered. Returns 0 to
 * say that nothing else is to be done with this byte. */
static int rx_msg_0E(void)
{
    if (REG16(0x0011EEE0UL) != 0x0000) return 1;

    REG8(0x00100C7EUL) = REG8(0x0011EEDCUL);
    REG16(0x0011EEE0UL) = 0x0000;
    REG8(0x0011EEDEUL) = 0x00;
    REG8(0x0011EED8UL) = 0x00;
    REG8(0xFFFF60UL) &= (u8)~0x02;
    REG16(0xFFFF72UL) = 0x0000;
    if (REG8(0x00110CA2UL) != 0) REG8(0x00110CA2UL) = 0xBB;
    return 0;
}

/* ---- the receive interrupt itself -------------------------------------- */
void isr_sci0_rxi_body(void)
{
    u8 msg;

    REG8(0x0011EEDDUL) = RDR0;
    SSR0 &= (u8)~0x40;
    REG16(0xFFFF72UL) = 0x0000;

    if (REG8(0x0011EED8UL) != 0x01) {
        if (REG8(0x0011EED8UL) != 0x00) {
            /* States 2 and 4 are the checksum; anything else is ignored. */
            if (REG8(0x0011EED8UL) == 0x02) {
                REG8(0x0011EED8UL) = 0x01;
                REG16(0x0011EEE0UL) = 0x0000;
                REG8(0x0011EEC0UL) = 0x08;
                if (REG8(0x0011EEDDUL) != REG8(0x0011EEDEUL)) {
                    REG8(0x0011EED5UL) = 0xFF;
                    REG16(0x00110C8AUL) =
                        (u16)(REG16(0x00110C8AUL) | 0x0008);
                } else {
                    REG8(0x0011EED5UL) = 0xAA;
                    REG8(0x0011EED9UL) = (u8)(REG8(0x0011EED9UL) + 1);
                }
                link_send_start();
                REG8(0x0011EEDEUL) = 0x00;
            } else if (REG8(0x0011EED8UL) == 0x04) {
                REG16(0x0011EEE0UL) = 0x0000;
                REG8(0x0011EEC0UL) = 0x08;
                if (REG8(0x0011EEDDUL) != REG8(0x0011EEDEUL)) {
                    REG8(0x0011EED5UL) = 0xFF;
                    REG8(0x0011EED8UL) = 0x01;
                    REG16(0x00110C8AUL) =
                        (u16)(REG16(0x00110C8AUL) | 0x0008);
                } else {
                    REG8(0x0011EED5UL) = 0xAA;
                    rx_frame_done();
                    REG8(0x0011EED8UL) = 0x00;
                }
                link_send_start();
                REG8(0x0011EEDEUL) = 0x00;
            }
            return;
        }

        /* State 0: the first byte of a frame. */
        REG8(0x0011EED8UL) = 0x01;

        if (REG8(0x0011EEC0UL) != 0x04) {
            const u8 b = REG8(0x0011EEDDUL);

            if (b == 0xFF || b == 0x00 || b == 0xAA) {
                REG8(0x0011EED8UL) = 0x00;
                return;
            }
        }

        if (REG8(0x0011EEC0UL) == 0x04) {
            /* The answer to something we sent. Counting the one bits is how
             * a line with nothing on it is told from a real reply: between
             * three and five of them is a byte, anything else is noise. */
            u8 ones = 0, i;

            REG8(0xFFFF60UL) &= (u8)~0x02;
            REG16(0xFFFF72UL) = 0x0000;

            for (i = 0; i < 0x08; i++) {
                const u8 v = REG8(0x0011EEDDUL);

                if (v & 0x01) ones++;
                REG8(0x0011EEDDUL) = (u8)(v >> 1);
            }

            REG8(0x0011EEC0UL) =
                (u8)((ones <= 0x05 && ones >= 0x03) ? 0x06 : 0x05);
            link_send_start();
            REG8(0x0011EED8UL) = 0x00;
            return;
        }

        if (REG8(0x0011EEC0UL) != 0x00) {
            /* Something arrived in the middle of our own message. */
            link_send_stop();
            link_delay(0x000A);
            link_send_start();
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0010);
            REG8(0x0011EED8UL) = 0x00;
            return;
        }

        /* A fresh frame: unpack the message and its sub-code. */
        REG8(0x0011EED9UL) = 0x00;
        REG8(0x0011EEDAUL) = 0x00;
        REG8(0x0011EEDEUL) = 0x00;
        REG16(0x0011EEE0UL) = 0x0000;
        REG8(0x0011EEECUL) = 0x00;
        REG8(0x0011EEDBUL) = (u8)(REG8(0x0011EEDDUL) >> 4);
        REG8(0x0011EEDCUL) = (u8)(REG8(0x0011EEDDUL) & 0x0F);
        REG8(0x0011EED8UL) = 0x01;
        REG8(0xFFFF60UL) |= 0x02;
    }

    msg = REG8(0x0011EEDBUL);
    if ((u8)(msg - 1) <= 0x0D) {
        switch (msg) {
        case 0x01: rx_msg_01(); break;
        case 0x02: rx_msg_02(); break;
        case 0x03: rx_msg_03(); break;
        case 0x04: rx_msg_04(); break;
        case 0x05: rx_msg_05(); break;
        case 0x06: rx_msg_04(); break;   /* H'22A8A0, the same code */
        case 0x07: rx_msg_07(); break;
        case 0x08: rx_msg_08(); break;
        case 0x09: rx_msg_09(); break;
        case 0x0A: break;
        case 0x0B: rx_msg_0B(); break;
        case 0x0C: rx_msg_0C(); break;
        case 0x0D: rx_msg_0D(); break;
        case 0x0E: if (!rx_msg_0E()) return; break;
        default: break;
        }
    }

    rx_byte_done();
}
