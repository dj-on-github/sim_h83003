/* Per-pass leaves the embroidery main loop runs every turn, rebuilt in C.
 *
 * main_dispatch (app_dispatch.c) once delegated almost everything to routines
 * at their original addresses. The ones here return, so each is checked
 * byte-for-byte against the original with tool/compare_routines.dart
 * (ports_routines.json for the first four, frame_routines.json for the
 * rest). The file grew as the per-pass glue came across; the last batch --
 * the link handshake, the session housekeeping, the ITU tick and eight small
 * leaves -- is at the end.
 */

#include "app_native.h"

/* H'210716.  Poll two panel inputs and mirror them into the status byte.
 *
 * P8DR bit0 and bit1 drive H'FFFED9 bits 2 and 3 (a set input clears the
 * flag); PCDR bit0 drives bit 4 (a set input sets the flag).  The value last
 * read -- PCDR bit0 -- is copied to H'FFFDB9 whenever it changes. */
void panel_switch_poll(void)
{
    u8 v;

    if ((P8DR & 0x01) == 0x01)
        REG8(0xFFFED9UL) &= (u8)~0x04;
    else
        REG8(0xFFFED9UL) |= 0x04;

    if ((P8DR & 0x02) == 0x02)
        REG8(0xFFFED9UL) &= (u8)~0x08;
    else
        REG8(0xFFFED9UL) |= 0x08;

    v = (u8)(PCDR & 0x01);
    if (v == 0x01)
        REG8(0xFFFED9UL) |= 0x10;
    else
        REG8(0xFFFED9UL) &= (u8)~0x10;

    if (REG8(0xFFFDB9UL) != v)
        REG8(0xFFFDB9UL) = v;
}

/* H'210A1C.  Clear the two link-acknowledge bytes. */
void link_flags_clear(void)
{
    REG8(0xFFFDBFUL) = 0;
    REG8(0xFFFEF4UL) = 0;
}

/* H'2109B0.  One-shot request byte H'0203DF: when it reads H'C0, run its
 * handler (request_c0_action); the byte is cleared either way. */
void request_c0_dispatch(void)
{
    if (REG8(0x0203DFUL) == 0xC0)
        request_c0_action();
    REG8(0x0203DFUL) = 0;
}

/* H'2109D0.  Advance the link handshake.  When H'FFFDBD holds H'10 and the
 * acknowledge byte H'FFFEF4 holds H'BB, the transfer is complete: clear the
 * three state bytes and finish through H'210A1C.  Any other pending state
 * goes to H'210A30; if H'FFFDBD is not H'10, just clear the state bytes. */
void link_handshake_step(void)
{
    if (REG8(0xFFFDBDUL) == 0x10) {
        if (REG8(0xFFFEF4UL) == 0xBB) {
            REG8(0xFFFDBEUL) = 0;
            REG8(0xFFFDBDUL) = 0;
            REG8(0xFFFEF4UL) = 0;
            link_flags_clear();
        } else {
            link_advance();
        }
    } else {
        REG8(0xFFFDBEUL) = 0;
        REG8(0xFFFDBDUL) = 0;
        REG8(0xFFFEF4UL) = 0;
    }
}

/* H'20F11E.  A ready test: 0 while the busy bit (H'FFFED9 bit 6) is set,
 * 1 once it is clear. */
u8 status_ready_query(void)
{
    return (u8)((REG8(0xFFFED9UL) & 0x40) ? 0 : 1);
}

/* H'21BF4E.  Read the current item's record byte (H'0201DC, indexed by the
 * H'12-byte item stride) and use it to index the attribute table at
 * H'0240B8; return 1 when that entry has bit 3 set, 0 otherwise. */
u8 item_attr3_query(void)
{
    u8 idx = REG8(0x0201DCUL + item_base());
    return (u8)((REG8(0x0240B8UL + idx) & 0x08) ? 1 : 0);
}

/* H'21688E.  Close the serial-0 transmit gate: clear SCR0 bit 7 (TIE) and
 * drive P9DR bits 0 and 1 high. */
void serial0_tx_gate(void)
{
    SCR0 &= (u8)~0x80;
    P9DR |= 0x03;
}

/* H'20935A.  Validate the current item's 16-byte record at H'02001C (indexed
 * by item << 4): every field must hold its expected constant, in the
 * original's exact order, or the record is rejected with 0. */
u8 item_record_valid(void)
{
    u32 rec = (u32)REG8(0x020422UL) << 4;

    if (REG8(0x02001CUL + rec) != 0x32) return 0;
    if (REG8(0x02001DUL + rec) != 0x32) return 0;
    if (REG8(0x02001EUL + rec) != 0x32) return 0;
    if (REG8(0x02001FUL + rec) != 0x32) return 0;
    if (REG8(0x020020UL + rec) != 0x5F) return 0;
    if (REG8(0x020021UL + rec) != 0x00) return 0;
    if (REG8(0x020022UL + rec) != 0x24) return 0;
    if (REG8(0x020023UL + rec) != 0x32) return 0;
    if (REG8(0x020024UL + rec) != 0x32) return 0;
    if (REG8(0x020027UL + rec) != 0x00) return 0;
    if (REG8(0x020026UL + rec) != 0x00) return 0;
    return 1;
}

/* H'2167F2.  Reset the link-session counters and, when a session is not
 * already open (H'020886 == 0), arm it: mark it open, clear its state, and
 * from the session type at H'020889 set the matching mode bit in H'FFFED8.
 * Either way, enable the serial-0 transmitter (SCR0 bits 5 and 7). */
void link_session_reset(void)
{
    REG8(0x02088CUL) = 0;
    REG16(0x02088EUL) = 0;
    REG8(0x020888UL) = 0;

    if (REG8(0x020886UL) == 0) {
        u8 kind;

        REG8(0x020886UL) = 1;
        REG16(0x020890UL) = 0;
        REG8(0x020887UL) = 0;

        kind = REG8(0x020889UL);
        if (kind == 0x03) {
            if (REG8(0x0203D8UL) == 0)
                REG8(0xFFFED8UL) |= 0x01;
        } else if (kind == 0x04) {
            REG8(0xFFFED8UL) |= 0x02;
        } else if (kind == 0x01) {
            REG8(0xFFFED8UL) |= 0x02;
        } else if (kind == 0x0D) {
            if (REG8(0x02088AUL) != 0)
                REG8(0xFFFED8UL) |= 0x20;
        }
    }

    SCR0 |= 0x20;
    SCR0 |= 0x80;
}

/* ---- H'213BA0: wait, while keeping the serial link serviced -----------
 *
 * A busy-wait, `units` long, that polls the boot ROM's serial service once
 * per unit so the link does not go quiet while it waits. design_transform
 * asks for H'3E8 of them at the end of a scale, and preview_draw for H'64 at
 * a time while it winds up.
 *
 * THE INNER COUNT IS BOARD-VARIANT COMPENSATION. H'FFFED9 bit 1 is the flag
 * interrupt_controller_init derives from the P7DR strap, and it picks 875
 * iterations against 425 -- a ratio of 2.06. The same strap picks the
 * external bus width: strap clear gives ABWCR H'BD, which leaves areas 1 and
 * 6 in 16-bit access, and strap set gives H'FF, which is 8-bit everywhere
 * and so fetches every instruction in two bus cycles instead of one. The
 * larger count goes with the wider bus, which is what it would take for one
 * unit to be the same length of time on either board -- about a millisecond,
 * at 875 iterations of a twelve-state loop against a 11.0592 MHz clock.
 * That reading is not certain, but the factor of two lines up on both sides.
 *
 * THE SPIN IS WRITTEN IN ASSEMBLY, and it is the one place in this
 * reconstruction where that is about the instructions rather than the
 * result. A C loop with nothing in it either disappears at -Os or comes back
 * as something with a different cycle count, and the whole point of the
 * routine is how long it takes. The four instructions here are the
 * original's, so the wait is the same length; the harness cannot check that,
 * because a delay changes no memory.
 *
 * What the harness CAN check is how many times it polls, and the cases make
 * that visible: H'20022A is `JMP @@H'04:8`, an indirect jump through the
 * vector at H'000004, so pointing that vector at the tick counter turns the
 * poll count into a byte at H'0208EC.
 */
static void spin(u16 n)
{
    __asm__ volatile("1:\n\t"
                     "mov.w %0,%0\n\t"
                     "beq 2f\n\t"
                     "dec.w #1,%0\n\t"
                     "bra 1b\n"
                     "2:"
                     : "+r"(n)
                     :
                     : "cc");
}

void delay_service(u16 units)
{
    const u16 inner = (REG8(0xFFFED9UL) & 0x02) ? 0x036B : 0x01A9;

    while (units != 0) {                        /* H'213BBC */
        units--;
        spin(inner);
        nat0(0x20022AUL);                       /* H'213BCC */
    }
}

/* H'2018F2.  When the machine is idle (mode word H'FFFEE8 == 0), reset the
 * running stream position and its pending-move flags; otherwise do nothing. */
void stream_position_reset(void)
{
    if (REG8(0xFFFEE8UL) != 0)
        return;

    REG32(0xFFFD64UL) = 0;
    REG32(0x028F44UL) = 0;
    REG8(0x020439UL) = 0;
    REG8(0xFFFDB6UL) = 0;
    REG8(0xFFFED7UL) &= (u8)~0x10;
}

/* H'20F130.  Locate the current stream position (H'FFFD64) within the block
 * table and record the surrounding geometry.  Walks block indices 0..0x3B,
 * advancing while the block's end offset (table H'0205AE, minus 4) still lies
 * at or before the position AND the item's per-block limit (H'02409C, indexed
 * by the item record byte at H'0201DC, minus 1) has not been reached.  Stores
 * the block span at H'02041A and the position's offset past the block start at
 * H'02041E; index 0 keeps the raw values (no preceding block to subtract). */
void block_index_locate(void)
{
    u8 idx;

    REG32(0x020412UL) = REG32(0x028F40UL);
    REG32(0x020416UL) = REG32(0xFFFD64UL);

    idx = 0;
    while (idx < 0x3C) {
        u32 end = REG32(0x0205AEUL + (u32)idx * 4) - 4;
        if (end <= REG32(0xFFFD64UL)) {
            u8    rec   = REG8(0x0201DCUL + item_base());
            short limit = (short)(u16)REG8(0x02409CUL + rec) - 1;
            if (limit > (short)(u16)idx) {
                idx++;
                continue;
            }
        }
        break;
    }

    if (idx != 0)
        REG32(0x02041AUL) = REG32(0x0205AEUL + (u32)idx * 4)
                          - REG32(0x0205AAUL + (u32)idx * 4);
    else
        REG32(0x02041AUL) = REG32(0x0205AEUL);

    if (idx != 0)
        REG32(0x02041EUL) = REG32(0xFFFD64UL)
                          - REG32(0x0205AAUL + (u32)idx * 4);
    else
        REG32(0x02041EUL) = REG32(0xFFFD64UL);
}

/* H'201A6A.  Handler for the H'C0 request (request_c0_dispatch).  Bails out
 * unless the machine is fully idle: no active mode bits (H'FFFED8 & 0x21,
 * then & 0x22), no open session (H'020886), and no pending flag (H'02089E) --
 * the original re-tests the session/pending pair a second time.  When clear,
 * it commits two work blocks (H'00250000 and H'00260000) from the buffer at
 * H'00028F48, choosing the writer by H'FFFED9 bit 1: set -> sub_21CC1C,
 * clear -> sub_21CBD8.  Those two writers are still original code (above the
 * overlay), reached through the native-ABI stack thunk. */
void request_c0_action(void)
{
    if (REG8(0xFFFED8UL) & 0x21) return;
    if (REG8(0x020886UL) != 0)   return;
    if (REG8(0x02089EUL) != 0)   return;
    if (REG8(0xFFFED8UL) & 0x22) return;
    if (REG8(0x020886UL) != 0)   return;
    if (REG8(0x02089EUL) != 0)   return;

    if (REG8(0xFFFED9UL) & 0x02) {
        flash_load_and_run(0x00250000UL, 0x00028F48UL);
        flash_load_and_run(0x00260000UL, 0x00028F48UL);
    } else {
        flash_load_alt(0x00250000UL, 0x00028F48UL);
        flash_load_alt(0x00260000UL, 0x00028F48UL);
    }
}

/* H'213B94.  Drive both output ports A and B to all-ones. */
void port_ab_all_high(void)
{
    PADR = 0xFF;
    PBDR = 0xFF;
}

/* H'2169F6.  Range test: 1 if the address argument is at or below H'00DFFFFF
 * (the top of the addressable work region), 0 above it. */
u16 addr_in_range(u32 v)
{
    return (v <= 0x00DFFFFFUL) ? 1 : 0;
}

/* H'21878C.  Bump the per-pass tick counter at H'0208EC. */
void tick_counter_inc(void)
{
    REG8(0x0208ECUL)++;
}

/* H'216CEA.  Reset the tick counter (H'0208EC = 0) and arm the reload marker
 * (H'0208BE = 0xFF). */
void tick_counter_reset(void)
{
    REG8(0x0208ECUL) = 0;
    REG8(0x0208BEUL) = 0xFF;
}

/* H'212C3C.  When none of bits 1..4 of the port-A shadow (H'FFFDC8) are set,
 * drive port A with that shadow OR H'0C. */
void porta_update_from_dc8(void)
{
    if ((REG8(0xFFFDC8UL) & 0x1E) == 0)
        PADR = (u8)(REG8(0xFFFDC8UL) | 0x0C);
}

/* H'212C58.  Port-B counterpart of porta_update_from_dc8: shadow at H'FFFDC9,
 * output port B. */
void portb_update_from_dc9(void)
{
    if ((REG8(0xFFFDC9UL) & 0x1E) == 0)
        PBDR = (u8)(REG8(0xFFFDC9UL) | 0x0C);
}

/* H'22F8CC.  Absolute value of a signed 16-bit argument. */
u16 abs_word(u16 v)
{
    short s = (short)v;
    return (u16)(s < 0 ? -s : s);
}

/* H'21921A.  Read the per-pass tick counter at H'0208EC. */
u8 tick_counter_get(void)
{
    return REG8(0x0208ECUL);
}

/* H'219224.  Store a word into H'021CC0 and report success (always 1). */
u16 store_word_21CC0(u16 v)
{
    REG16(0x021CC0UL) = v;
    return 1;
}

/* H'219656.  Clear the longword at H'021CBC. */
void clear_long_21CBC(void)
{
    REG32(0x021CBCUL) = 0;
}

/* H'2192D4.  Seed the work-region bounds: end H'00400000, base H'00200000,
 * and mark both region slots (H'021CCA, H'021CC8) valid. */
void region_bounds_init(void)
{
    REG32(0x021CB4UL) = 0x00400000UL;
    REG32(0x021CB8UL) = 0x00200000UL;
    REG16(0x021CCAUL) = 1;
    REG16(0x021CC8UL) = 1;
}

/* H'213A36.  When P8DR bit 0 is low, latch input flag H'FFFED2 = 0x04 and
 * clear H'FFFD43. */
void p8_bit0_latch(void)
{
    if ((P8DR & 0x01) == 0) {
        REG8(0xFFFED2UL) = 0x04;
        REG8(0xFFFD43UL) = 0x00;
    }
}

/* H'217274.  Bytes still to process: (page byte H'0208E0 << 16) minus the
 * current position longword at H'0208F2. */
u32 stream_remaining(void)
{
    return ((u32)REG8(0x0208E0UL) << 16) - REG32(0x0208F2UL);
}

/* H'218548.  Copy the target position (H'028F42) to H'021EE8 and report
 * whether it equals the reference position at H'021EE0. */
u16 pos_reached_target(void)
{
    u16 v = REG16(0x028F42UL);
    REG16(0x021EE8UL) = v;
    return (v == REG16(0x021EE0UL)) ? 1 : 0;
}

/* H'213A54.  When P8DR bit 0 is low, advance the 16-bit counter at H'FFFD60. */
void p8_bit0_counter(void)
{
    if ((P8DR & 0x01) == 0)
        REG16(0xFFFD60UL) = (u16)(REG16(0xFFFD60UL) + 1);
}

/* H'20E956.  Item kind test: 0 when the item's record byte at H'0201DF holds
 * kind 3, otherwise 1. */
u8 item_kind_not3(void)
{
    u8 v = REG8(0x0201DFUL + item_base());
    return (u8)((v == 0x03) ? 0 : 1);
}

/* H'2185BC.  Walk a big-endian word list until the H'8081 terminator and
 * return its length in bytes, the terminator word included. */
u32 word_scan_len(const u16 *p)
{
    u32 n = 0;
    while (*p != 0x8081) {
        n += 2;
        p++;
    }
    return n + 2;
}

/* H'2187A0.  Store a longword into one of three matrix slots selected by idx
 * (0 -> H'020D06, 1 -> H'020D0A, 2 -> H'020D0E); other indices do nothing. */
void store_matrix_slot(u16 idx, u32 val)
{
    if (idx == 0)
        REG32(0x020D06UL) = val;
    else if (idx == 1)
        REG32(0x020D0AUL) = val;
    else if (idx == 2)
        REG32(0x020D0EUL) = val;
}

/* H'22F1CE.  Byte copy of a NUL-terminated string, terminator included,
 * returning the destination pointer. */
char *str_copy(char *dest, const char *src)
{
    char *d = dest;
    char c;
    do {
        c = *src++;
        *d++ = c;
    } while (c != 0);
    return dest;
}

/* H'219712.  Report whether stitching is ready: 0 while H'021CCA is clear;
 * otherwise from the mode at H'021DD6 (0 -> 1, 1 or 2 -> 0, else 1). */
u16 stitch_ready_flag(void)
{
    if (REG16(0x021CCAUL) == 0)
        return 0;
    u16 v = REG16(0x021DD6UL);
    if (v == 0)
        return 1;
    if (v == 2)
        return 0;
    if (v == 1)
        return 0;
    return 1;
}

/* H'213A74.  Debounce P8DR bit 1: while it is low, count up at H'FFFED6,
 * otherwise reset that counter; on reaching 0xB4 raise H'FFFED3 = 0x04 and
 * clear H'FFFD44. */
void p8_bit1_debounce(void)
{
    if ((P8DR & 0x02) == 0)
        REG8(0xFFFED6UL) = (u8)(REG8(0xFFFED6UL) + 1);
    else
        REG8(0xFFFED6UL) = 0;
    if (REG8(0xFFFED6UL) == 0xB4) {
        REG8(0xFFFED3UL) = 0x04;
        REG8(0xFFFD44UL) = 0x00;
    }
}

/* H'218500.  Low word of the span (H'021B96 minus H'021B92) is stored at
 * H'021EE8; return whether it equals the reference position at H'021EE0. */
u16 span_reached_target(void)
{
    u16 lo = (u16)(REG32(0x021B96UL) - REG32(0x021B92UL));
    REG16(0x021EE8UL) = lo;
    return (lo == REG16(0x021EE0UL)) ? 1 : 0;
}

/* H'21C96C.  Clear the 21-entry word tables at H'021EF4 and H'021F1E. */
void clear_pos_tables(void)
{
    for (u8 i = 0; i < 0x15; i++) {
        REG16(0x021EF4UL + (u32)i * 2) = 0;
        REG16(0x021F1EUL + (u32)i * 2) = 0;
    }
}

/* ---- The small leaves the loop and the session still reached natively --
 *
 * Twelve more, none over anything native but the boot ROM's per-turn
 * service (through delay_service). They are the last of the per-pass and
 * setup glue: the link handshake's state machine, the once-a-pass session
 * housekeeping, the ITU channel 1 tick, the link restart, and eight leaves
 * of a few lines each.
 */

/* H'216908.  Clear the twelve link-slot bytes at H'0203D4. */
void link_slots_clear(void)
{
    u8 i;

    for (i = 0; i < 0x0C; i++)
        REG8(0x0203D4UL + i) = 0;
}

/* H'216972.  A bit-time's busy wait before the serial reply byte goes out:
 * H'F5 turns, or H'64 when H'FFFED9 bit 1 is clear. It touches no memory,
 * so a comparison can only show that it touches none; the count is
 * transcribed from the original and the loop is the same shape as its
 * DEC/BNE (spin, above). */
void bit_delay(void)
{
    spin((REG8(0xFFFED9UL) & 0x02) ? 0x00F5 : 0x0064);
}

/* H'21689E.  The ITU channel 1 tick, run when TSR1 bit 0 is up: stop and
 * zero the channel, drop the two link-busy bytes, gate the transmitter,
 * raise H'FFFED4 bit 6, drop H'FFFED8 bits 0 and 1 and the H'FFFEE5/6
 * flags, clear the link slots, clear the channel's status flags, and --
 * unless the link kind is already 9 -- make it 7 and reset the session. */
void serial_tick_service(void)
{
    TSTR &= (u8)~0x02;
    TCNT1 = 0;
    REG8(0x02089EUL) = 0;
    REG8(0x020886UL) = 0;
    serial0_tx_gate();
    REG16(0xFFFED4UL) |= 0x0040;
    REG8(0xFFFED8UL) &= (u8)~0x01;
    REG8(0xFFFED8UL) &= (u8)~0x02;
    REG8(0xFFFEE5UL) = 0;
    REG8(0xFFFEE6UL) = 0;
    link_slots_clear();
    TSR1 &= 0xF8;
    if (REG8(0x020889UL) != 0x09) {
        REG8(0x020889UL) = 0x07;
        link_session_reset();
    }
}

/* H'20823A.  Session housekeeping, once a pass. The busy byte H'0205A8 is
 * raised, the panel state updated, and the link-activity flag H'FFFEE5
 * cleared when the motion is idle and then OR-ed with every link slot. If
 * nothing is active: H'FFFED8 bit 0 drops; with the link idle too (both
 * busy bytes clear) the busy byte drops, the kind becomes 7 and the
 * session is reset -- and either busy byte still up raises the flag
 * again. (The decompiler nested the two tests and hung the else on the
 * first alone; the raw bytes branch from both to the same store, and the
 * idle-rx-busy case showed the difference.) */
void session_housekeeping(void)
{
    u8 i;

    REG8(0x0205A8UL) = 1;
    (void)panel_state_update();
    if (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01)
        REG8(0xFFFEE5UL) = 0;
    for (i = 0; i < 0x0C; i++)
        REG8(0xFFFEE5UL) |= REG8(0x0203D4UL + i);
    if (REG8(0xFFFEE5UL) == 0) {
        REG8(0xFFFED8UL) &= (u8)~0x01;
        if (REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0) {
            REG8(0x0205A8UL) = 0;
            REG8(0x020889UL) = 0x07;
            link_session_reset();
        } else {
            REG8(0xFFFEE5UL) = 1;
        }
    }
}

/* One hoop move of the link handshake: a target, then the motion engine. */
static void link_hoop_move(u16 x, u16 y)
{
    REG16(0xFFFD50UL) = x;
    REG16(0xFFFD52UL) = y;
    motion_reset();
    motion_start();
}

/* H'210A30.  Advance the link handshake's state machine, H'FFFDBE. A new
 * request byte (H'FFFDBD off its latched copy H'FFFDBF) restarts it and
 * acknowledges with H'FFFEF4 = 1. State 0 raises the first two link slots
 * and runs the ready sequence; state 1 runs it again and, when the first
 * slot has dropped, advances after a 1.5 s wait. States 2 to 9 each drive
 * the hoop to a corner or the centre once the motion is idle -- the same
 * two coordinates in eight orders -- and state 9 wraps to 2. Anything
 * above 9 does nothing. */
void link_advance(void)
{
    u8 st;

    if (REG8(0xFFFDBFUL) != REG8(0xFFFDBDUL)) {
        link_flags_clear();
        REG8(0xFFFDBFUL) = REG8(0xFFFDBDUL);
        REG8(0xFFFDBEUL) = 0;
        REG8(0xFFFEF4UL) = 0x01;
    }
    st = REG8(0xFFFDBEUL);
    if (st > 0x09)
        return;
    if (st == 0x00) {
        REG8(0x0203D4UL) = 0x01;
        REG8(0x0203D5UL) = 0x01;
        ready_sequence();
        REG8(0xFFFDBEUL)++;
        return;
    }
    if (st == 0x01) {
        ready_sequence();
        if (REG8(0x0203D4UL) == 0) {
            REG8(0xFFFDBEUL)++;
            delay_service(0x05DC);
        }
        return;
    }
    if (REG8(0xFFFED2UL) > 0x01 || REG8(0xFFFED3UL) > 0x01)
        return;
    switch (st) {
    case 0x02: link_hoop_move(0x0064, 0x0064); break;
    case 0x03: link_hoop_move(0x0B54, 0x0ED8); break;
    case 0x04: link_hoop_move(0x0064, 0x0064); break;
    case 0x05: link_hoop_move(0x0B54, 0x0064); break;
    case 0x06: link_hoop_move(0x0064, 0x0ED8); break;
    case 0x07: link_hoop_move(0x0B54, 0x0064); break;
    case 0x08: link_hoop_move(0x0B54, 0x0ED8); break;
    default:   link_hoop_move(0x0064, 0x0ED8); break;      /* 9 */
    }
    if (st == 0x09)
        REG8(0xFFFDBEUL) = 0x02;
    else
        REG8(0xFFFDBEUL)++;
}

/* H'21C91A.  Restart the link and wait for it: kind H'0C, a session reset,
 * and a spin until both busy bytes clear; then a 100-unit wait, kind 5 with
 * parameter 2, another reset and another spin.
 *
 * COMPARED WITH link_session_reset STUBBED. That routine raises H'020886
 * whenever it is clear, and only the serial interrupt handler drops it
 * again, so run for real neither side of a comparison returns (tried, 200
 * million steps). The case puts an RTS over link_session_reset on both
 * images, so the busy byte stays down and the spins fall through; the
 * kinds, the parameter and the wait are what is compared. */
void link_restart_wait(void)
{
    REG8(0x020889UL) = 0x0C;
    link_session_reset();
    while (REG8(0x020886UL) != 0 || REG8(0x02089EUL) != 0)
        ;
    delay_service(0x0064);
    REG8(0x020889UL) = 0x05;
    REG8(0x02088AUL) = 0x02;
    link_session_reset();
    while (REG8(0x020886UL) != 0 || REG8(0x02089EUL) != 0)
        ;
}

/* H'21CC60.  Copy the eight-by-four byte table at H'230362 to H'021F8C. */
void colour_table_load(void)
{
    u8 i;

    for (i = 0; i < 0x20; i++)
        REG8(0x021F8CUL + i) = REG8(0x230362UL + i);
}

/* H'2193AE.  Bring the card ports up at start: port 6 bits 0 and 2 as
 * outputs, bit 2 pulsed high around region_bounds_init, port 4 bit 0 high,
 * the stride count H'021CC0 cleared and the colour table loaded. Always 1. */
u16 card_ports_init(void)
{
    P6DDR = 0x05;
    P6DR |= 0x04;
    region_bounds_init();
    P6DR &= (u8)~0x04;
    P4DR |= 0x01;
    REG16(0x021CC0UL) = 0;
    colour_table_load();
    return 1;
}

/* H'2116BA.  Copy the twenty identity bytes at H'270000 to H'028E7A. */
void identity_copy(void)
{
    u8 i;

    for (i = 0; i < 0x14; i++)
        REG8(0x028E7AUL + i) = REG8(0x270000UL + i);
}

/* H'21C9AA.  Clear the H'7D00-byte design buffer at H'028F48. */
void design_buffer_clear(void)
{
    u16 i;

    for (i = 0; i < 0x7D00; i++)
        REG8(0x028F48UL + i) = 0;
}

/* H'21C748.  Stamp the H'80 H'81 terminator into the design at the offset
 * the word table H'021EF2 gives for index, from H'03C7C8, saving the two
 * bytes it covers at H'021F72/73 for terminator_restore. */
void terminator_stamp(u8 index)
{
    const u32 at = 0x0003C7C8UL + REG16(0x021EF2UL + (u32)index * 2);

    REG8(0x021F72UL) = REG8(at);
    REG8(at) = 0x80;
    REG8(0x021F73UL) = REG8(at + 1);
    REG8(at + 1) = 0x81;
}

/* H'21C7AC.  Put the two saved bytes back at the index's offset; index 0
 * does nothing. Answers the second byte put back -- the low byte of R6 as
 * the original leaves it -- or 0 for index 0. */
u8 terminator_restore(u8 index)
{
    u32 at;

    if (index == 0)
        return 0;
    at = 0x0003C7C8UL + REG16(0x021EF2UL + (u32)index * 2);
    REG8(at) = REG8(0x021F72UL);
    REG8(at + 1) = REG8(0x021F73UL);
    return REG8(0x021F73UL);
}

/* Wait for the motion engine: both axis states at or below 1. */
static void motion_wait(void)
{
    while (REG8(0xFFFED2UL) > 0x01 || REG8(0xFFFED3UL) > 0x01)
        ;
}

/* H'210CFA.  Calibrate the X axis, request H'12 of the main loop: the link
 * acknowledges are cleared, and once the motion is idle the carriage is
 * sent to x = H'18 with the home request H'FFFD47 up, waited for, then to
 * x = H'DAC with H'FFFD47 down and H'FFFD43 up, waited for again, and the
 * panel inputs re-read. The waits are for the motor interrupt handlers to
 * run the moves down.
 *
 * COMPARED WITH motion_reset STUBBED, as is calibrate_y: the harness stops
 * the timers, so no motor interrupt ever ends a move and run for real
 * neither side returns (tried, 200 million steps). The cases put an RTS
 * over motion_reset on both images -- the original's by address, this
 * file's by symbol -- so the moves plan nothing and the waits fall
 * through; what is compared is the targets, the request bytes and the
 * polls around them. motion_reset has 165 cases of its own. */
void calibrate_x(void)
{
    link_flags_clear();
    motion_wait();
    REG16(0xFFFD50UL) = 0x0000;
    REG16(0xFFFD52UL) = 0x0000;
    REG16(0xFFFD54UL) = 0x0018;
    REG16(0xFFFD56UL) = 0x0000;
    REG8(0xFFFD47UL) = 0x01;
    motion_reset();
    motion_start();
    motion_wait();
    REG16(0xFFFD50UL) = 0x0000;
    REG16(0xFFFD52UL) = 0x0000;
    REG16(0xFFFD54UL) = 0x0DAC;
    REG16(0xFFFD56UL) = 0x0000;
    REG8(0xFFFD47UL) = 0x00;
    REG8(0xFFFD43UL) = 0x01;
    motion_reset();
    motion_start();
    motion_wait();
    panel_switch_poll();
}

/* H'210DB0.  Calibrate the Y axis, request H'13: the same shape as
 * calibrate_x with y = H'18 and then y = H'1068, and H'FFFD44 raised for
 * the second leg. */
void calibrate_y(void)
{
    link_flags_clear();
    motion_wait();
    REG16(0xFFFD50UL) = 0x0000;
    REG16(0xFFFD52UL) = 0x0000;
    REG16(0xFFFD54UL) = 0x0000;
    REG16(0xFFFD56UL) = 0x0018;
    REG8(0xFFFD47UL) = 0x01;
    motion_reset();
    motion_start();
    motion_wait();
    REG16(0xFFFD50UL) = 0x0000;
    REG16(0xFFFD52UL) = 0x0000;
    REG16(0xFFFD54UL) = 0x0000;
    REG16(0xFFFD56UL) = 0x1068;
    REG8(0xFFFD47UL) = 0x00;
    REG8(0xFFFD44UL) = 0x01;
    motion_reset();
    motion_start();
    motion_wait();
    panel_switch_poll();
}
