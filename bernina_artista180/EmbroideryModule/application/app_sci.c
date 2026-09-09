/* The SCI0 interrupt handlers, rebuilt in C -- the module's end of the
 * serial link to the sewing machine.
 *
 * See ../embroidery_module_serial.md for the protocol these implement. In
 * short: 57600 baud 8N1, frames that begin with a header byte carrying a
 * command in its high nibble and a parameter in its low nibble, and an
 * inter-byte timeout on ITU channel 1.
 *
 * THESE ARE REAL INTERRUPT HANDLERS
 * The boot ROM's vector trampolines fetch each one's address out of the
 * entry table at H'200000 and jump to it, and the handler itself ends in
 * RTE -- so they are entered as interrupts, not called. GCC's
 * interrupt_handler attribute produces the same shape.
 *
 * The bodies are separate ordinary functions so the comparison harness can
 * call them: tool/compare_routines.dart runs a routine and compares every
 * byte of memory each side changed, and it cannot do that with something
 * that returns by RTE. The handler is the thin wrapper; the body is what is
 * checked against the original.
 *
 * All three are here, and all three are verified -- 170 cases in
 * sci_routines.json. Two paths are not covered because the harness cannot
 * decide them: transmit state 5 and the receive collision path both delay
 * through H'216938, which polls H'20022A -- the boot ROM's serial_service,
 * which blocks in this dump's protocol state -- so the ORIGINAL does not
 * return under the harness either.
 *
 * A note on why the command handlers live here rather than being called at
 * their own addresses: they do not return. Each one branches to the
 * interrupt's own tail, which pops the handler's registers and RTEs, so
 * there is no way to call one as a subroutine. Rebuilding a handler means
 * rebuilding everything it dispatches to.
 */

#include "app_native.h"

/* ---- the frame state, shared by all three handlers ---------------------
 * Named here once rather than spelled out at every use. See the protocol
 * document for what each one is for.
 */
#define RX_STATE    0x0002089EUL        /* 0 idle, 1 in frame, 2 more, 4 done */
#define RX_BYTE     0x000208A3UL        /* the byte just received */
#define RX_CMD      0x000208A1UL        /* header >> 4 */
#define RX_PARAM    0x000208A2UL        /* header & H'0F */
#define RX_COUNT    0x000208A6UL        /* byte counter within the frame */
#define RX_LEN      0x000208A8UL        /* expected payload length */
#define RX_SUM      0x000208A4UL        /* checksum accumulator */
#define RX_BLOCK    0x0002089FUL        /* block index for bulk transfers */

#define TX_STATE    0x00020886UL        /* the transmit state machine */
#define TX_TYPE     0x00020889UL        /* outgoing message type */
#define TX_PARAM    0x0002088AUL        /* outgoing message parameter */
#define TX_REPLY    0x0002089BUL        /* the byte a short reply carries */

#define STATUS_W    0xFFFED4UL          /* the 16-bit status / error word */

/* SSR0 bits the handlers test and clear. */
#define SSR_RDRF    0x40
#define SSR_ORER    0x20
#define SSR_FER     0x10
#define SSR_PER     0x08

/* ---- H'215328: the receive-error handler -------------------------------
 *
 * Entered on a framing, parity or overrun error, and it does three separate
 * jobs before it clears the error bits:
 *
 *  1. If a frame was in progress, it counts the lost byte -- the counter
 *     goes up and the checksum comes DOWN by one, which is the original's
 *     way of leaving the running sum as though the byte had never arrived --
 *     and restarts the inter-byte timeout.
 *
 *  2. If a frame had finished (state 2 or 4) the error means the other end
 *     is talking over the top of it, so the whole frame is thrown away, the
 *     receiver is restarted mid-frame (state 1) and the module answers with
 *     transmit state 8 carrying H'FF.
 *
 *  3. THE LINK PROBE. If the transmitter is in state 4 -- waiting -- and no
 *     frame is in progress, the byte that arrived with the error is read and
 *     its SET BITS ARE COUNTED. More than four means state 5, four or fewer
 *     means state 6. A byte received at the wrong bit rate, or a line break,
 *     arrives mangled in a way whose bit count is characteristic, so this is
 *     how the module works out what is on the other end. The count loop
 *     shifts H'0208A3 right in place, so the received byte is destroyed by
 *     being counted -- reproduced, because the byte is left in memory.
 *
 * Finally FER raises bit 2 of the status word and ORER raises bit 0, and
 * ORER, FER and PER are cleared. The status word is a 16-bit read-modify-
 * write with the bit OR'd into the LOW half, so it lands in H'FFFED5.
 */
void isr_eri0_body(void)
{
    if (REG8(RX_STATE) == 0x01) {
        REG16(RX_COUNT)++;
        REG8(RX_SUM) += 0xFF;               /* i.e. -= 1 */
        TCNT1 = 0;
    }

    if (REG8(RX_STATE) == 0x02 || REG8(RX_STATE) == 0x04) {
        REG16(RX_COUNT) = 0;
        REG8(RX_STATE)  = 0x01;
        REG8(RX_SUM)    = 0x00;
        TCNT1 = 0;
        REG8(TX_STATE)  = 0x08;
        REG8(TX_REPLY)  = 0xFF;
        SSR0 = (u8)(SSR0 & (u8)~SSR_RDRF);
        link_session_reset();                   /* queue the reply */
    }

    /* H'21539C -- the link probe. */
    if (REG8(TX_STATE) == 0x04 && REG8(RX_STATE) == 0x00) {
        u8 bits = 0;
        u8 i;

        TSTR = (u8)(TSTR & (u8)~0x02);
        TCNT1 = 0;
        SSR0 = (u8)(SSR0 & (u8)~SSR_RDRF);
        REG8(RX_BYTE) = RDR0;

        for (i = 0; i < 8; i++) {
            if (REG8(RX_BYTE) & 0x01)
                bits++;
            REG8(RX_BYTE) = (u8)(REG8(RX_BYTE) >> 1);
        }

        REG8(TX_STATE) = (u8)(bits > 0x04 ? 0x05 : 0x06);
        link_session_reset();
    }

    if (SSR0 & SSR_FER)
        REG16(STATUS_W) |= 0x0004;
    if (SSR0 & SSR_ORER)
        REG16(STATUS_W) |= 0x0001;

    SSR0 = (u8)(SSR0 & (u8)~SSR_ORER);
    SSR0 = (u8)(SSR0 & (u8)~SSR_FER);
    SSR0 = (u8)(SSR0 & (u8)~SSR_PER);
}

void isr_sci0_eri(void) __attribute__((interrupt_handler));
void isr_sci0_eri(void) { isr_eri0_body(); }

/* ======================================================================
 * H'21543C -- the receive handler
 * ====================================================================== */

/* H'216620. The per-byte tail every command handler branches to: advance the
 * byte counter and add the byte into the running checksum. */
static void rx_tail(void)
{
    REG16(RX_COUNT)++;
    REG8(RX_SUM) += REG8(RX_BYTE);
}

/* The shape most commands share: byte 0 fixes the payload length, and each
 * byte after it is stored at `base + counter`. The frame ends when the
 * counter reaches the length. `base` is the address byte 1 lands on, minus
 * one -- the original adds the counter, which is 1 for the first payload
 * byte, so the constants below are the original's own. */
static void rx_store(u32 base, u16 len)
{
    const u16 n = REG16(RX_COUNT);

    if (n == 0) {
        REG16(RX_LEN) = len;
    } else {
        REG32(0x000208AAUL) = base + n;
        REG8(base + n) = REG8(RX_BYTE);
        if (REG16(RX_LEN) == n)
            REG8(RX_STATE) = 0x04;
    }
    rx_tail();
}

/* The bulk shape, used by command 5's block sub-commands: bytes 1-2 are a
 * big-endian length, everything after goes to `base + block×H'200 + n - 3`.
 * A length of zero ends the frame at once. On the last byte of a block the
 * state becomes 4 if the length was below H'200 -- the final block -- and 2
 * if more blocks follow. */
static void rx_bulk(u32 base)
{
    const u16 n = REG16(RX_COUNT);

    if (n == 0) {
        /* nothing: the header carried the sub-command */
    } else if (n == 1) {
        REG16(RX_LEN) = (u16)((u16)REG8(RX_BYTE) << 8);
    } else if (n == 2) {
        REG16(RX_LEN) |= (u16)REG8(RX_BYTE);
        if (REG16(RX_LEN) == 0)
            REG8(RX_STATE) = 0x04;
    } else {
        const u32 at = base
                     + (u32)(u16)(((u16)REG8(RX_BLOCK) << 9) + n - 3);

        REG32(0x000208AAUL) = at;
        REG8(at) = REG8(RX_BYTE);
        if ((u16)(n - 2) == REG16(RX_LEN))
            REG8(RX_STATE) = (u8)(REG16(RX_LEN) < 0x0200 ? 0x04 : 0x02);
    }
    rx_tail();
}

/* H'2156F0 and H'215776. An item record: byte 1 is the item index, clamped
 * to H'1B, and the rest is the record itself. The two commands differ only
 * in the table and the record size. */
static void rx_item(u32 table, u16 stride, u16 len)
{
    const u16 n = REG16(RX_COUNT);

    if (n == 0) {
        REG16(RX_LEN) = len;
    } else if (n == 1) {
        REG8(0x00020422UL) = REG8(RX_BYTE);
        if (REG8(RX_BYTE) >= 0x1C)
            REG8(0x00020422UL) = 0x1B;
    } else {
        const u32 at = table + (u32)(u16)(stride * (u16)REG8(0x00020422UL))
                     + (u32)(u16)(n - 2);

        REG32(0x000208AAUL) = at;
        REG8(at) = REG8(RX_BYTE);
        if ((u16)(n - 1) == REG16(RX_LEN))
            REG8(RX_STATE) = 0x04;
    }
    rx_tail();
}

/* The status / control block, H'FFFED4 onward. Eight bytes, or twelve when
 * H'FFFED9 bit 5 is set -- and the bit is consumed by the lengthening, so it
 * only stretches one frame. Shared by command 7 and command 5 sub 6. */
static void rx_status_block(void)
{
    const u16 n = REG16(RX_COUNT);

    if (n == 0) {
        REG16(RX_LEN) = 0x0008;
    } else {
        if (REG8(0xFFFED9UL) & 0x20) {
            REG16(RX_LEN) += 0x0004;
            REG8(0xFFFED9UL) &= (u8)~0x20;
        }
        REG32(0x000208AAUL) = 0x00FFFED3UL + n;
        REG8(0x00FFFED3UL + n) = REG8(RX_BYTE);
        if (REG16(RX_LEN) == REG16(RX_COUNT))
            REG8(RX_STATE) = 0x04;
    }
    rx_tail();
}

/* H'215802 / H'21581C. A header on its own: the frame is complete at once. */
static void rx_header_only(void)
{
    if (REG16(RX_COUNT) == 0)
        REG8(RX_STATE) = 0x04;
    rx_tail();
}

/* H'2163C0. Command F: a per-item parameter update, and only with parameter
 * H'01. Every byte from 3 on is stored only if the current item's first byte
 * is H'1C -- otherwise the byte is read into a register and dropped, which
 * is the original's way of discarding it. The store index is that same item
 * byte, so H'1C selects both the gate and the slot. */
static void rx_cmd_F(void)
{
    const u16 n = REG16(RX_COUNT);
    const u32 rec = 0x000201DCUL
                  + (u32)(u16)(0x12 * (u16)REG8(0x00020422UL));
    const u8  v = REG8(rec);
    const u8  b = REG8(RX_BYTE);

    if (REG8(RX_PARAM) != 0x01) {
        rx_tail();
        return;
    }

    if (n == 0) {
        /* nothing */
    } else if (n == 1) {
        REG8(0x00020404UL) = b;
    } else if (n == 2) {
        REG8(0x00020402UL) = b;
    } else if (n == 3) {
        if (v == 0x1C) REG8(0x0002409CUL + v) = b;
    } else if (n == 4) {
        if (v == 0x1C) REG8(0x000240B8UL + v) = b;
    } else if (n == 5) {
        if (v == 0x1C) REG16(0x00028ECEUL + (u32)v * 2) = (u16)((u16)b << 8);
    } else if (n == 6) {
        if (v == 0x1C) REG16(0x00028ECEUL + (u32)v * 2) |= (u16)b;
    } else if (n == 7) {
        if (v == 0x1C) REG16(0x00028F06UL + (u32)v * 2) = (u16)((u16)b << 8);
    } else {
        /* H'2165BE -- the last byte, and the frame ends whether or not the
         * item gate let the value through. */
        if (v == 0x1C)
            REG16(0x00028F06UL + (u32)v * 2) |= (u16)b;
        REG8(RX_STATE) = 0x04;
    }
    rx_tail();
}

/* H'215D6A. Command 5 sub-command 4: a paged write to an address the other
 * end chooses. Bytes 1-8 are a header -- a 16-bit length, a mode byte, a
 * 16-bit stride and three bytes that end up in H'0282BE..H'0282C0 -- and
 * everything after byte 8 is payload written at
 *
 *     H'0208AE (a base the machine set earlier)
 *       + H'0208B4 (a running offset)
 *       + (block << 9) + counter - 9
 *
 * The target is CLAMPED to a 64K window above the base: if it would run past
 * base + H'10000 the write is redirected to base + H'FFFF and status bit 5
 * is raised. That bound is the only thing standing between this command and
 * an arbitrary write anywhere in the module's address space.
 *
 * A zero length completes the frame immediately; otherwise the frame ends
 * when the counter reaches it, with state 4 for a last block (length below
 * H'200) and state 2 for more to come -- the same convention rx_bulk uses.
 */
static void rx_sub4(void)
{
    const u16 n = REG16(RX_COUNT);
    const u8  b = REG8(RX_BYTE);

    if (n <= 8) {
        switch (n) {
        case 0: break;
        case 1: REG16(RX_LEN) = (u16)((u16)b << 8); break;
        case 2: REG16(RX_LEN) |= (u16)b; break;
        case 3:
            REG8(0x000208B3UL) = b;
            if (b == 0)
                REG16(0x000208B4UL) = 0;
            break;
        case 4: REG16(0x000208B6UL) = (u16)((u16)b << 8); break;
        case 5: REG16(0x000208B6UL) |= (u16)b; break;
        case 6: REG8(0x000282BEUL) = b; break;
        case 7: REG8(0x000282BFUL) = b; break;
        default: REG8(0x000282C0UL) = b; break;      /* byte 8 */
        }
        rx_tail();
        return;
    }

    /* Byte 9 onwards. */
    if (REG16(RX_LEN) == 0) {
        REG8(RX_STATE)  = 0x04;
        REG8(0xFFFED8UL) = REG8(0x000282C0UL);
        REG16(0x000208B4UL) += REG16(0x000208B6UL);
    }

    {
        const u32 base   = REG32(0x000208AEUL);
        const u32 off    = ((u32)REG8(RX_BLOCK) << 9) + (u32)n - 9;
        const u32 target = off + (u32)REG16(0x000208B4UL) + base;
        const u32 limit  = base + 0x00010000UL;

        REG32(0x000208B8UL) = off;
        REG32(0x000208AAUL) = target;
        if (limit < target) {
            REG16(STATUS_W) |= 0x0020;
            REG32(0x000208AAUL) = base + 0x0000FFFFUL;
        }
        REG8(REG32(0x000208AAUL)) = b;
    }

    if ((u16)(n - 8) == REG16(RX_LEN)) {
        if (REG16(RX_LEN) < 0x0200) {
            REG8(RX_STATE)   = 0x04;
            REG8(0xFFFED8UL) = REG8(0x000282C0UL);
            REG16(0x000208B4UL) += REG16(0x000208B6UL);
        } else {
            REG8(RX_STATE) = 0x02;
        }
    }
    rx_tail();
}

/* H'215A2C. Command 5 dispatches on its parameter nibble through the table
 * at H'215A4E. Sub-command A has no entry and falls through to the tail. */
static void rx_cmd_5(void)
{
    switch (REG8(RX_PARAM)) {
    case 0x01: rx_bulk(0x00024080UL); break;   /* H'215B18 */
    case 0x02: rx_bulk(0x00028E98UL); break;   /* H'215BD2 */
    case 0x03:                                 /* H'215C8C */
        rx_bulk(0x00024480UL);
        if (REG16(RX_COUNT) == 3 && REG16(RX_LEN) > 0x3DB6)
            REG16(STATUS_W) |= 0x0080;
        break;
    case 0x04: rx_sub4(); break;               /* H'215D6A */
    case 0x05:                                 /* H'215F60 */
        if (REG16(RX_COUNT) == 3) {
            REG8(0x000282C0UL) = REG8(RX_BYTE);
            REG8(0xFFFED8UL)   = REG8(RX_BYTE);
        }
        rx_bulk(0x000282BCUL);
        break;
    case 0x06: rx_status_block(); break;       /* H'216128 */
    case 0x07: rx_bulk(0x00028F48UL); break;   /* the design stitch data */
    case 0x08: rx_bulk(0x0003C7C8UL); break;   /* H'21625A */
    case 0x09: rx_store(0x000203DFUL, 0x000C); break;
    case 0x0B: rx_bulk(0x00011940UL); break;   /* H'216036 */
    case 0x0C: rx_store(0x000282ADUL, 0x0004); break;
    case 0x0D:                                 /* H'215AD0 -- the identity */
        if (REG16(RX_COUNT) == 0) {
            REG16(RX_LEN) = 0x0007;
        } else {
            REG8(0x00028E90UL + (u32)(u16)(REG16(RX_COUNT) - 1)) = REG8(RX_BYTE);
            if (REG16(RX_LEN) == REG16(RX_COUNT))
                REG8(RX_STATE) = 0x04;
        }
        rx_tail();
        break;
    case 0x0E: rx_store(0x00020411UL, 0x0010); break;
    default:   rx_tail(); break;               /* sub A and anything above E */
    }
}

/* H'2155B4. The receive command set. A command outside 1..F is bounds-checked
 * straight to the tail. */
static void rx_dispatch(void)
{
    const u16 n = REG16(RX_COUNT);
    const u8  b = REG8(RX_BYTE);

    switch (REG8(RX_CMD)) {
    case 0x01: rx_item(0x000201DCUL, 0x12, 0x0012); break;
    case 0x02: rx_item(0x0002001CUL, 0x10, 0x0010); break;
    case 0x03: rx_store(0x000203D3UL, 0x000C); break;
    case 0x04: rx_header_only(); break;
    case 0x05: rx_cmd_5(); break;
    case 0x06: rx_header_only(); break;
    case 0x07: rx_status_block(); break;

    case 0x08:                                  /* H'2158AE */
        if (n == 0)      REG8(0xFFFEE4UL)  = REG8(RX_PARAM);
        else if (n == 1) REG8(0x00020423UL) = b;
        else if (n == 2) REG16(0x00020424UL) = (u16)((u16)b << 8);
        else if (n == 3) {
            REG16(0x00020424UL) |= (u16)b;
            REG8(RX_STATE) = 0x04;
        }
        rx_tail();
        break;

    case 0x09:                                  /* H'21563A */
        if (n == 0) {
            if (REG8(RX_PARAM) != 0)
                REG8(0xFFFED9UL) |= 0x01;
            REG8(RX_STATE) = 0x04;
        }
        rx_tail();
        break;

    case 0x0B:                                  /* H'215666 */
        if (n == 1)      REG16(0x000203F8UL) = (u16)((u16)b << 8);
        else if (n == 2) REG16(0x000203F8UL) |= (u16)b;
        else if (n == 3) REG16(0x000203FAUL) = (u16)((u16)b << 8);
        else if (n == 4) {
            REG16(0x000203FAUL) |= (u16)b;
            REG8(RX_STATE) = 0x04;
        }
        rx_tail();
        break;

    case 0x0C:                                  /* H'215920 */
        if (n == 0)      REG16(RX_LEN) = 0x0015;
        else if (n == 1) REG8(0x00028244UL) = b;
        else if (n == 2) REG8(0x00028245UL) = b;
        else {
            REG32(0x000208AAUL) = 0x00028243UL + n;
            REG8(0x00028243UL + n) = b;
            if ((u16)(n - 2) == REG16(RX_LEN))
                REG8(RX_STATE) = 0x04;
        }
        rx_tail();
        break;

    case 0x0D: rx_store(0x00028E79UL, 0x0014); break;

    case 0x0E:                                  /* H'2159DE -- stop / abort */
        if (n == 0) {
            REG8(0x00028E8EUL) = REG8(RX_PARAM);
            REG16(RX_COUNT) = 0;
            REG8(RX_SUM)    = 0x00;
            REG8(RX_STATE)  = 0x00;
            TSTR = (u8)(TSTR & (u8)~0x02);
            TCNT1 = 0;
            if (REG8(0xFFFEF4UL) != 0)
                REG8(0xFFFEF4UL) = 0xBB;
            return;                             /* no tail on this path */
        }
        rx_tail();
        break;

    case 0x0F: rx_cmd_F(); break;

    default:   rx_tail(); break;                /* 0, A, and above F */
    }
}

/* H'21670A. What a completed frame actually does, run once the acknowledge
 * byte has confirmed the checksum. Each command raises the flag the main
 * loop polls for it. */
static void rx_frame_action(void)
{
    const u8 param = REG8(RX_PARAM);

    switch (REG8(RX_CMD)) {
    case 0x01:
        REG8(0xFFFED7UL) |= 0x04;               /* asks for phase5_enter */
        break;
    case 0x03:
        REG8(0xFFFEE5UL) = 0x01;
        if (REG8(0x000203D7UL) != 0) {
            REG8(0xFFFEF8UL) = (u8)((param & 0x08) ? 0x01 : 0x00);
            if (param & 0x01)
                REG8(0xFFFEFEUL) |= 0x01;
            else
                REG8(0xFFFEFEUL) &= (u8)~0x01;
        }
        break;
    case 0x04:
        REG8(0xFFFEE6UL) = param;
        break;
    case 0x05:
        REG8(0xFFFED8UL) &= (u8)~0x02;
        break;
    case 0x09:
        REG8(0xFFFED9UL) |= 0x80;
        break;
    case 0x0D:
        if (param == 0x01)      REG8(0xFFFEF5UL) = 0x01;
        else if (param == 0x02) REG8(0xFFFEF6UL) = 0x01;
        break;
    default:
        break;
    }
}

/* H'216646. A byte arriving when the frame is already complete is the
 * ACKNOWLEDGE byte: it carries the sender's checksum, and the module
 * compares it against its own running sum.
 *
 *     match     -> reply H'AA, and for state 4 act on the frame
 *     mismatch  -> reply H'FF, raise status bit 3, restart the receiver
 *
 * State 2 -- more blocks to come -- advances the block index on a match and
 * stays in the frame. State 4 ends it.
 */
static void rx_acknowledge(void)
{
    const u8 state = REG8(RX_STATE);
    const int good = (REG8(RX_BYTE) == REG8(RX_SUM));

    if (state == 0x02) {
        REG8(RX_STATE)  = 0x01;
        REG16(RX_COUNT) = 0;
        REG8(TX_STATE)  = 0x08;
        if (!good) {
            REG8(TX_REPLY) = 0xFF;
            REG16(STATUS_W) |= 0x0008;
        } else {
            REG8(TX_REPLY) = 0xAA;
            REG8(RX_BLOCK)++;
        }
        link_session_reset();
        REG8(RX_SUM) = 0x00;
        return;
    }

    if (state != 0x04)
        return;

    REG16(RX_COUNT) = 0;
    REG8(TX_STATE)  = 0x08;

    if (!good) {
        REG8(TX_REPLY)   = 0xFF;
        REG8(RX_STATE)   = 0x01;
        REG16(STATUS_W) |= 0x0008;
    } else {
        REG8(TX_REPLY) = 0xAA;
        TSTR = (u8)(TSTR & (u8)~0x02);
        TCNT1 = 0;
        rx_frame_action();
        REG8(RX_STATE) = 0x00;
    }
    link_session_reset();
    REG8(RX_SUM) = 0x00;
}

/* ---- H'21543C: the receive handler ------------------------------------- */
void isr_rxi0_body(void)
{
    u8 state;

    REG8(RX_BYTE) = RDR0;
    SSR0 = (u8)(SSR0 & (u8)~SSR_RDRF);
    TCNT1 = 0;

    state = REG8(RX_STATE);

    if (state != 0x01) {
        if (state != 0x00) {                    /* 2 or 4: the ack byte */
            rx_acknowledge();
            return;
        }

        /* A header. */
        REG8(RX_STATE) = 0x01;

        if (REG8(TX_STATE) != 0x04) {
            const u8 b = REG8(RX_BYTE);

            /* H'00, H'FF and H'AA are link bytes, not commands. */
            if (b == 0xFF || b == 0x00 || b == 0xAA) {
                REG8(RX_STATE) = 0x00;
                return;
            }
        }

        if (REG8(TX_STATE) == 0x04) {
            /* The link probe, the same population count the error handler
             * does -- and it destroys the byte by shifting it in place. */
            u8 bits = 0;
            u8 i;

            TSTR = (u8)(TSTR & (u8)~0x02);
            TCNT1 = 0;
            for (i = 0; i < 8; i++) {
                if (REG8(RX_BYTE) & 0x01)
                    bits++;
                REG8(RX_BYTE) = (u8)(REG8(RX_BYTE) >> 1);
            }
            REG8(TX_STATE) = (u8)((bits >= 0x03 && bits <= 0x05) ? 0x06 : 0x05);
            link_session_reset();
            REG8(RX_STATE) = 0x00;
            return;
        }

        if (REG8(TX_STATE) != 0x00) {
            /* The other end started talking while this one was mid-message:
             * drop the transmitter, wait, and start again. */
            serial0_tx_gate();
            nat_a(0x216938UL, 0x000AUL);
            link_session_reset();
            REG16(STATUS_W) |= 0x0010;
            REG8(RX_STATE) = 0x00;
            return;
        }

        /* Accept the header. */
        REG8(RX_BLOCK)      = 0x00;
        REG8(0x000208A0UL)  = 0x00;
        REG8(RX_SUM)        = 0x00;
        REG16(RX_COUNT)     = 0;
        REG8(0x000208B2UL)  = 0x00;
        REG8(RX_CMD)        = (u8)(REG8(RX_BYTE) >> 4);
        REG8(RX_PARAM)      = (u8)(REG8(RX_BYTE) & 0x0F);
        REG8(RX_STATE)      = 0x01;
        TSTR |= 0x02;                           /* start the byte timeout */
    }

    rx_dispatch();
}

void isr_sci0_rxi(void) __attribute__((interrupt_handler));
void isr_sci0_rxi(void) { isr_rxi0_body(); }

/* ======================================================================
 * H'213C1A -- the transmit handler
 * ====================================================================== */

#define TX_COUNT    0x0002088EUL        /* byte counter within the message */
#define TX_LEN      0x00020890UL        /* payload length, 16-bit */
#define TX_BYTE     0x0002088BUL        /* the byte about to go out */
#define TX_BLOCK    0x00020887UL        /* block index for bulk sends */
#define TX_SUM      0x0002088CUL        /* the outgoing checksum */
#define TX_RETRY    0x0002089DUL        /* consecutive retries; five gives up */
#define TX_PTR      0x00020892UL        /* address the last byte came from */

/* Every builder starts the same way: the type and parameter recombined into
 * the header byte the receive side splits apart again. */
static void tx_header(void)
{
    REG8(TX_BYTE) = (u8)((u8)(REG8(TX_TYPE) << 4) | REG8(TX_PARAM));
}

/* The fixed-length shape: byte 0 is the header and fixes the length, and
 * byte n sends `first[n-1]`. `first` is the address byte 1 comes from. */
static void tx_fixed(u32 first, u16 len, int keep_ptr)
{
    const u16 n = REG16(TX_COUNT);

    if (n == 0) {
        tx_header();
        REG16(TX_LEN) = len;
    } else {
        const u32 at = first + (u32)(u16)(n - 1);

        if (keep_ptr)                       /* sub D is the one that does not */
            REG32(TX_PTR) = at;
        REG8(TX_BYTE) = REG8(at);
        if (REG16(TX_LEN) == n)
            REG8(TX_STATE) = 0x02;
    }
}

/* The bulk shape, the send counterpart of rx_bulk. Bytes 1-2 carry a 16-bit
 * length -- what is left of `total` after the blocks already sent, capped at
 * H'200 -- and the payload follows from `base + block×H'200`. The whole
 * message ends with transmit state 2, which is what makes the handler stop
 * asking the builder for bytes. */
static void tx_bulk(u32 base, u16 total, u16 bias)
{
    const u16 n = REG16(TX_COUNT);

    if (n == 0) {
        tx_header();
    } else if (n == 1) {
        u16 len = (u16)(total - (u16)((u16)REG8(TX_BLOCK) << 9));

        REG16(TX_LEN) = len;
        if (len > 0x0200)
            REG16(TX_LEN) = 0x0200;
        REG8(TX_BYTE) = REG8(TX_LEN);           /* the high half */
    } else if (n == 2) {
        REG8(TX_BYTE) = REG8(TX_LEN + 1);       /* the low half */
        if (REG16(TX_LEN) == 0)
            REG8(TX_STATE) = 0x02;
    } else {
        const u32 at = base
                     + (u32)(u16)(((u16)REG8(TX_BLOCK) << 9) + n - bias);

        REG32(TX_PTR) = at;
        REG8(TX_BYTE) = REG8(at);
        if ((u16)(n - 2) == REG16(TX_LEN))
            REG8(TX_STATE) = 0x02;
    }
}

/* H'213F30 / H'213FD2. An item record read back: byte 1 is the index the
 * module currently has selected, then the record itself. */
static void tx_item(u32 table, u16 stride, u16 len)
{
    const u16 n = REG16(TX_COUNT);

    if (n == 0) {
        tx_header();
        REG16(TX_LEN) = len;
    } else if (n == 1) {
        REG8(TX_BYTE) = REG8(0x00020422UL);
    } else {
        const u32 at = table + (u32)(u16)(stride * (u16)REG8(0x00020422UL))
                     + (u32)(u16)(n - 2);

        REG32(TX_PTR) = at;
        REG8(TX_BYTE) = REG8(at);
        if ((u16)(n - 1) == REG16(TX_LEN))
            REG8(TX_STATE) = 0x02;
    }
}

/* H'214880. The send counterpart of receive sub-command 4: a nine-byte
 * header and then a read from wherever H'020896 points.
 *
 * The bound here is NOT the receive side's. Both raise status bit 5 when the
 * address runs past base + H'10000, but the receive side then redirects the
 * write to base + H'FFFF and this one does not -- it flags the overrun and
 * reads out of range anyway. Reproduced, because it is what the module does.
 */
static void tx_sub4(void)
{
    const u16 n = REG16(TX_COUNT);

    if (n <= 8) {
        switch (n) {
        case 0: tx_header(); break;
        case 1: {
            u16 len = (u16)(REG16(0x000208B6UL)
                          - (u16)((u16)REG8(TX_BLOCK) << 9));
            REG16(TX_LEN) = len;
            if (len > 0x0200)
                REG16(TX_LEN) = 0x0200;
            REG8(TX_BYTE) = REG8(TX_LEN);
            break;
        }
        case 2: REG8(TX_BYTE) = REG8(TX_LEN + 1); break;
        case 3: REG8(TX_BYTE) = REG8(0x0002089CUL); break;
        case 4: REG8(TX_BYTE) = REG8(0x000208B6UL); break;
        case 5: REG8(TX_BYTE) = REG8(0x000208B7UL); break;
        case 6: REG8(TX_BYTE) = REG8(0x000282BEUL); break;
        case 7: REG8(TX_BYTE) = REG8(0x000282BFUL); break;
        default: REG8(TX_BYTE) = REG8(0x000282C0UL); break;
        }
        return;
    }

    if (REG16(TX_LEN) == 0) {
        REG8(TX_STATE) = 0x02;
        return;
    }

    {
        const u32 base   = REG32(0x00020896UL);
        const u32 off    = ((u32)REG8(TX_BLOCK) << 9) + (u32)n - 9;
        const u32 at     = off + (u32)REG16(0x000208B4UL) + base;
        const u32 limit  = base + 0x00010000UL;

        REG32(0x000208B8UL) = off;
        REG32(TX_PTR) = at;
        if (limit < at)
            REG16(STATUS_W) |= 0x0020;
        REG8(TX_BYTE) = REG8(at);
    }

    if ((u16)(n - 8) == REG16(TX_LEN))
        REG8(TX_STATE) = 0x02;
}

/* H'215138. Type F, the read-back of the per-item parameters receive command
 * F writes. Only with parameter H'01, and unlike the receive side it has no
 * H'1C gate -- it reads whatever the item byte indexes. */
static void tx_type_F(void)
{
    const u16 n = REG16(TX_COUNT);
    const u32 rec = 0x000201DCUL
                  + (u32)(u16)(0x12 * (u16)REG8(0x00020422UL));
    const u8  v = REG8(rec);

    if (REG8(TX_PARAM) != 0x01)
        return;
    if (n > 7)
        return;

    switch (n) {
    case 0: tx_header(); break;
    case 1: REG8(TX_BYTE) = REG8(0x00020404UL); break;
    case 2: REG8(TX_BYTE) = REG8(0x00020402UL); break;
    case 3: REG8(TX_BYTE) = REG8(0x0002409CUL + v); break;
    case 4: REG8(TX_BYTE) = REG8(0x000240B8UL + v); break;
    case 5: REG8(TX_BYTE) = REG8(0x00028ECEUL + v); break;
    case 6: REG8(TX_BYTE) = REG8(0x00028ECFUL + v); break;
    default: REG8(TX_BYTE) = REG8(0x00028F06UL + v); break;
    }
}

/* H'21441A. Type 5's own sub-dispatcher, thirteen builders at H'21443C.
 * Most are tx_bulk with a different base and a different rule for working
 * out the total length. */
static void tx_type_5(void)
{
    const u16 n = REG16(TX_COUNT);

    switch (REG8(TX_PARAM)) {
    case 0x01: tx_bulk(0x00024080UL, 0x0400, 3); break;
    case 0x02: tx_bulk(0x00028E98UL, 0x00AC, 3); break;

    case 0x03: {                                /* H'214732 */
        u16 items = REG8(0x00024080UL);
        u16 total;

        if (items > 0x1B)
            items = 0x1B;
        total = (u16)((u16)((u16)REG8(0x00024482UL)
                          * (u16)REG8(0x00024483UL)) * items) + 0x00AE;
        if (total > 0x3DB6) {
            total = 0x3DB6;
            if (n == 1)
                REG16(STATUS_W) |= 0x0020;
        }
        tx_bulk(0x00024480UL, total, 3);
        break;
    }

    case 0x04: tx_sub4(); break;

    case 0x05: {                                /* H'214A4E */
        u16 total = (u16)((u16)REG8(0x000282BCUL)
                        * (u16)REG8(0x000282BDUL)) + 0x0005;

        if (total > 0x0BBD) {
            total = 0x0BBD;
            if (n == 1)
                REG16(STATUS_W) |= 0x0020;
        }
        tx_bulk(0x000282BCUL, total, 4);        /* note the bias */
        break;
    }

    case 0x06:                                  /* H'214CDC */
        if (n == 0) {
            tx_header();
            REG16(TX_LEN) = 0x0008;
            if (REG8(0xFFFED9UL) & 0x20)
                REG16(TX_LEN) += 0x0004;
        } else {
            tx_fixed(0x00FFFED4UL, 0, 1);
        }
        break;

    case 0x07:                                  /* H'214D6C -- the design */
        if (n == 0) {
            tx_header();
        } else if (n == 1) {
            /* The block's length is not a constant: the design is walked in
             * pairs until the H'80 H'81 end marker or H'200 bytes, whichever
             * comes first. Reaching H'200 exactly sets H'02089A, and the
             * next call sends a zero length on the strength of it. */
            REG16(TX_LEN) = 0;
            if (REG8(0x0002089AUL) == 0x01) {
                REG8(0x0002089AUL) = 0x00;
            } else {
                u16 i;
                for (i = 0; i < 0x0200; i += 2) {
                    const u32 at = 0x00028F48UL
                                 + (u32)(u16)(((u16)REG8(TX_BLOCK) << 9) + i);

                    REG32(TX_PTR) = at;
                    REG8(TX_BYTE) = REG8(at);
                    if (REG8(at) == 0x80) {
                        const u32 at2 = at + 1;

                        REG32(TX_PTR) = at2;
                        REG8(TX_BYTE) = REG8(at2);
                        if (REG8(at2) == 0x81) {
                            REG16(TX_LEN) += 2;
                            if (REG16(TX_LEN) == 0x0200)
                                REG8(0x0002089AUL) = 0x01;
                            break;
                        }
                    }
                    REG16(TX_LEN) += 2;
                }
            }
            {
                const u32 here = 0x00028F48UL
                               + (u32)(u16)((u16)REG8(TX_BLOCK) << 9);
                const u32 last = REG32(0x00020764UL) + 0x00028F48UL;

                REG32(TX_PTR) = here;
                if (last < here) {
                    REG16(STATUS_W) |= 0x0020;
                    REG16(TX_LEN) = 0;
                }
            }
            REG8(TX_BYTE) = REG8(TX_LEN);
        } else if (n == 2) {
            REG8(TX_BYTE) = REG8(TX_LEN + 1);
            if (REG16(TX_LEN) == 0)
                REG8(TX_STATE) = 0x02;
        } else {
            const u32 at = 0x00028F48UL
                         + (u32)(u16)(((u16)REG8(TX_BLOCK) << 9) + n - 3);

            REG32(TX_PTR) = at;
            REG8(TX_BYTE) = REG8(at);
            if ((u16)(n - 2) == REG16(TX_LEN))
                REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x08: {                                /* H'214F2E */
        u16 total = REG16(0x00028F46UL);

        if (total > 0x7D00) {
            total = 0x7D00;
            if (n == 1)
                REG16(STATUS_W) |= 0x0020;
        }
        tx_bulk(0x0003C7C8UL, total, 3);
        break;
    }

    case 0x09: tx_fixed(0x000203E0UL, 0x000C, 1); break;

    case 0x0B: {                                /* H'214B94 */
        const u32 rec = 0x000201DCUL
                      + (u32)(u16)(0x12 * (u16)REG8(0x00020422UL));
        const u32 prod = 0x00AFUL
                       * (u32)(u16)((u16)REG8(0x0002409CUL + REG8(rec)) + 1);
        u16 total = (u16)prod;

        if ((s32)prod > (s32)0x00011940UL) {
            total = 0x1940;
            if (n == 1)
                REG16(STATUS_W) |= 0x0020;
        }
        tx_bulk(0x0004D2D0UL, total, 3);
        break;
    }

    case 0x0C: tx_fixed(0x000282AEUL, 0x0004, 1); break;
    case 0x0D: tx_fixed(0x00028E90UL, 0x0007, 0); break;
    default: break;                             /* sub A: nothing */
    }
}

/* H'213E1A. The outgoing message set. */
static int tx_dispatch(void)
{
    const u16 n = REG16(TX_COUNT);

    switch (REG8(TX_TYPE)) {
    case 0x01: tx_item(0x000201DCUL, 0x12, 0x0012); break;
    case 0x02: tx_item(0x0002001CUL, 0x10, 0x0010); break;

    case 0x03:                                  /* H'21407A */
        if (n == 0) {
            tx_header();
            REG16(TX_LEN) = 0x000C;
            REG8(0xFFFED8UL) |= 0x01;
        } else {
            const u32 at = 0x000203D3UL + (u32)n;
            REG32(TX_PTR) = at;
            REG8(TX_BYTE) = REG8(at);
            if (REG16(TX_LEN) == n)
                REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x04:                                  /* H'21412E */
    case 0x06:                                  /* H'214168 */
        if (n == 0) {
            tx_header();
            REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x05: tx_type_5(); break;

    case 0x07:                                  /* H'2141A2 */
        if (n == 0) {
            tx_header();
            REG16(TX_LEN) = 0x0008;
            if (REG8(0xFFFED9UL) & 0x20)
                REG16(TX_LEN) += 0x0004;
        } else {
            const u32 at = 0x00FFFED3UL + (u32)n;
            REG32(TX_PTR) = at;
            REG8(TX_BYTE) = REG8(at);
            if (REG16(TX_LEN) == n)
                REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x08:                                  /* H'21422A */
        if (n == 0) {
            const u8 p = (u8)(REG8(0xFFFEE4UL) & 0x0F);
            REG8(TX_PARAM) = p;
            REG8(TX_BYTE)  = (u8)((u8)(REG8(TX_TYPE) << 4) | p);
        } else if (n == 1) {
            REG8(TX_BYTE) = REG8(0x00020423UL);
        } else if (n == 2) {
            REG8(TX_BYTE) = REG8(0x00020424UL);
        } else if (n == 3) {
            REG8(TX_BYTE) = REG8(0x00020425UL);
            REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x09:                                  /* H'213E56 */
        if (n == 0) {
            tx_header();
            REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x0B:                                  /* H'213E8C */
        if (n == 0) {
            tx_header();
            REG16(TX_LEN) = 0x0002;
        } else if (n == 1) {
            REG8(TX_BYTE) = REG8(0x000203F8UL);
        } else if (n == 2) {
            REG8(TX_BYTE) = REG8(0x000203F9UL);
        } else if (n == 3) {
            REG8(TX_BYTE) = REG8(0x000203FAUL);
        } else if (n == 4) {
            REG8(TX_BYTE) = REG8(0x000203FBUL);
            REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x0C:                                  /* H'2142B4 */
        if (n == 0) {
            tx_header();
            REG16(TX_LEN) = 0x0015;
        } else if (n == 1) {
            REG8(TX_BYTE) = REG8(0x00028244UL);
        } else if (n == 2) {
            REG8(TX_BYTE) = REG8(0x00028245UL);
        } else {
            const u32 at = 0x00028243UL + (u32)n;
            REG32(TX_PTR) = at;
            REG8(TX_BYTE) = REG8(at);
            if ((u16)(n - 2) == REG16(TX_LEN))
                REG8(TX_STATE) = 0x02;
        }
        break;

    case 0x0D: tx_fixed(0x00028E7AUL, 0x0014, 1); break;

    case 0x0E:                                  /* H'2143C2 */
        if (n == 0) {
            tx_header();
        } else {
            REG16(TX_COUNT)  = 0;
            REG8(TX_BLOCK)   = 0x00;
            REG8(TX_PARAM)   = 0x00;
            serial0_tx_gate();
            REG8(TX_STATE)   = 0x00;
            return 0;                           /* H'21531A -- no byte */
        }
        break;

    case 0x0F: tx_type_F(); break;
    default: break;
    }
    return 1;
}

/* ---- H'213C1A: the transmit handler ------------------------------------
 *
 * Entered when the transmit register goes empty. It is a state machine on
 * H'020886, and only state 1 actually asks a builder for a byte; the others
 * are the ends of messages, the retry counter and the link probe's answers.
 *
 * A byte is sent by the tail: TDR0 takes it, the outgoing checksum at
 * H'02088C takes it too, TDRE is cleared and the counter moves on. So the
 * checksum the other end verifies is accumulated here, one byte at a time,
 * exactly the way the receive side accumulates the one it checks.
 */
void isr_txi0_body(void)
{
    const u8 state = REG8(TX_STATE);

    if (state == 0x05) {
        /* The probe said "many bits". Count a retry, wait, and try again --
         * five in a row and the transmitter is shut down. */
        REG8(TX_STATE)  = 0x01;
        REG16(TX_COUNT) = 0;
        REG8(TX_RETRY)++;
        nat_a(0x216938UL, 0x000AUL);
        if (REG8(TX_RETRY) == 0x05) {
            serial0_tx_gate();
            REG8(TX_RETRY) = 0x00;
            return;                             /* no byte goes out */
        }
    } else if (state == 0x06) {
        /* The probe said "few bits". Advance the block; when the last block
         * has gone, finish the message and act on what it was. */
        REG8(TX_BLOCK)++;
        REG16(TX_COUNT) = 0;

        if (REG16(TX_LEN) < 0x0200) {
            REG8(TX_BLOCK) = 0x00;
            REG8(TX_PARAM) = 0x00;
            (void)panel_state_update();
            serial0_tx_gate();

            if (REG8(TX_TYPE) == 0x03) {
                nat0(0x216908UL);
            } else if (REG8(TX_TYPE) == 0x06) {
                REG8(0xFFFEE8UL) = 0xFD;
            } else if (REG8(TX_TYPE) == 0x07) {
                REG8(0xFFFEDDUL) &= (u8)~0x01;
                REG8(0xFFFED7UL) &= (u8)~0x01;
                REG8(0xFFFED7UL) &= (u8)~0x02;
                REG8(0xFFFED7UL) &= (u8)~0x40;
                REG8(0xFFFED7UL) &= (u8)~0x80;
                REG16(STATUS_W) &= (u16)~0x0002;
                REG8(0xFFFEDAUL) &= 0x03;
                REG8(0xFFFED9UL) &= (u8)~0x20;
            }
            REG8(TX_STATE) = 0x00;
            return;
        }
        REG8(TX_STATE) = 0x01;
    } else if (state == 0x07) {
        /* Abort. */
        REG16(TX_COUNT) = 0;
        REG8(TX_BLOCK)  = 0x00;
        REG8(TX_STATE)  = 0x00;
        serial0_tx_gate();
        return;
    } else if (state == 0x02) {
        /* The payload is done: the next byte out is the checksum. */
        REG8(TX_BYTE)  = REG8(TX_SUM);
        REG8(TX_STATE) = 0x03;
    } else if (state == 0x03) {
        /* The checksum has gone. Wait for the answer, with the timeout
         * running. */
        REG8(TX_STATE) = 0x04;
        serial0_tx_gate();
        TCNT1 = 0;
        TSTR |= 0x02;
        return;
    } else if (state == 0x08) {
        /* A short reply -- the H'AA or H'FF the receive side asked for. */
        if (REG16(TX_COUNT) == 0) {
            REG8(TX_BYTE) = REG8(TX_REPLY);
            nat0(0x216972UL);
        } else if (REG16(TX_COUNT) == 1) {
            if (REG8(RX_CMD) == 0x06) {
                REG8(0xFFFEE8UL) = 0x01;
                REG8(0xFFFEEBUL) = 0x01;
                SCR0 = (u8)(SCR0 & (u8)~0x40);
                nat0(0x200232UL);
            }
            serial0_tx_gate();
            REG8(TX_STATE) = 0x00;
            return;
        }
    }

    if (REG8(TX_STATE) == 0x01) {
        const u8 type = REG8(TX_TYPE);

        if (type >= 0x01 && type <= 0x0F) {
            if (!tx_dispatch())
                return;
        }
    }

    /* H'2152F2 -- the send step. */
    TDR0 = REG8(TX_BYTE);
    REG8(TX_SUM) += REG8(TX_BYTE);
    SSR0 = (u8)(SSR0 & (u8)~0x80);              /* clear TDRE */
    REG16(TX_COUNT)++;
}

void isr_sci0_txi(void) __attribute__((interrupt_handler));
void isr_sci0_txi(void) { isr_txi0_body(); }
