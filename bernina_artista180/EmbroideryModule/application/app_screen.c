/* Screen and session routines the main loop delegates to, rebuilt in C.
 *
 * The first few of the H'209xxx-H'20Fxxx cluster -- the group main_dispatch
 * reaches for its display and session work. The cluster is large: 156
 * routines and about 14,000 instructions reachable from its twenty-one entry
 * points, roughly 28% of the whole application region. These are the ones
 * that stand on their own.
 *
 * The item settings live in two places at once, which is what most of this
 * file is about:
 *
 *   H'02001C + item×16   the stored record, one per item
 *   H'020426             the working copy the screen edits
 *
 * item_settings_load copies the record into the working copy,
 * item_defaults_reset (app_handlers.c) puts the factory values there, and
 * item_is_default asks whether a record still holds those values. The three
 * agree on the same eleven fields and the same constants.
 */

#include "app_native.h"

/* The current item's sixteen-byte record. H'020422 selects it, and the
 * original recomputes this from scratch before every single field access --
 * eight shifts and a sign-extend each time -- rather than keeping it in a
 * register. Reproduced as one helper because the address it lands on is the
 * same either way. */
static u32 item_rec(void)
{
    return 0x0002001CUL + (u32)(u16)((u16)REG8(0x00020422UL) << 4);
}

/* H'209542. Load the current item's stored settings into the working copy.
 * The eleven fields are not in order -- the record's layout and the working
 * copy's are different -- so the pairing is listed out. */
void item_settings_load(void)
{
    const u32 r = item_rec();

    REG8(0x00020426UL) = REG8(r + 0x00);
    REG8(0x00020427UL) = REG8(r + 0x01);
    REG8(0x00020428UL) = REG8(r + 0x05);
    REG8(0x00020429UL) = REG8(r + 0x06);
    REG8(0x0002042AUL) = REG8(r + 0x02);
    REG8(0x0002042BUL) = REG8(r + 0x03);
    REG8(0x0002042CUL) = REG8(r + 0x04);
    REG8(0x0002042DUL) = REG8(r + 0x07);
    REG8(0x0002042EUL) = REG8(r + 0x08);
    REG8(0x00020430UL) = REG8(r + 0x0B);
    REG8(0x00020431UL) = REG8(r + 0x0A);
}

/* H'20C038. Read a big-endian longword. The card's directory is stored this
 * way and the whole of settings_bringup's opening walks it through here.
 * The original builds the value with four shift loops rather than a word
 * load, because the address it is given need not be even. */
u32 read_be32(u32 at)
{
    return ((u32)REG8(at) << 24) | ((u32)REG8(at + 1) << 16)
         | ((u32)REG8(at + 2) << 8) | (u32)REG8(at + 3);
}

/* H'209C02. Has anything the screen is showing changed?
 *
 * It compares the live state against a snapshot taken when the screen was
 * last drawn -- the item's state byte against H'020439, the stitch position
 * against H'028F40, the colour against H'02042F, and seven of the item's
 * settings against the copies at H'020432. The first difference wins: it
 * runs the redraw at H'209DE4 and answers 1. All the same, it answers 0.
 *
 * The position test has a dead band of H'32 either side, so the screen is
 * not redrawn for every stitch -- only when the frame has moved far enough
 * to be worth it. Both halves of that comparison are unsigned.
 */
u8 screen_needs_redraw(void)
{
    const u32 rec  = 0x000201DCUL
                   + (u32)(u16)(0x12 * (u16)REG8(0x00020422UL));
    const u32 r    = item_rec();
    const u32 here = REG32(0x00028F40UL);

    if (REG8(rec) != REG8(0x00020439UL)) {
        REG8(0x00020439UL) = REG8(rec);
        record_shadow_take();
        return 1;
    }
    if (REG32(0x0002057AUL) + 0x32 < here)      { record_shadow_take(); return 1; }
    if (REG32(0x0002057AUL) - 0x32 > here)      { record_shadow_take(); return 1; }
    if (REG8(0x00028245UL) != REG8(0x0002042FUL)) { record_shadow_take(); return 1; }

    if (REG8(r + 0x00) != REG8(0x00020432UL))   { record_shadow_take(); return 1; }
    if (REG8(r + 0x01) != REG8(0x00020433UL))   { record_shadow_take(); return 1; }
    if (REG8(r + 0x02) != REG8(0x00020434UL))   { record_shadow_take(); return 1; }
    if (REG8(r + 0x03) != REG8(0x00020435UL))   { record_shadow_take(); return 1; }
    if (REG8(r + 0x04) != REG8(0x00020436UL))   { record_shadow_take(); return 1; }
    if (REG8(r + 0x07) != REG8(0x00020437UL))   { record_shadow_take(); return 1; }
    if (REG8(r + 0x08) != REG8(0x00020438UL))   { record_shadow_take(); return 1; }

    return 0;
}

/* H'20B50C. Close the link down, or refuse to.
 *
 * H'200234 is one of the boot-callback thunks in the prologue and answers
 * whether the module may go quiet. A zero answer means yes: the transmitter
 * is dropped, the receive register drained, the mode words cleared, every
 * SSR0 error bit and the frame timeout cleared, the status word zeroed and
 * receive interrupts re-enabled -- then interrupts are unmasked (ANDC
 * H'3F) and H'200238 runs.
 *
 * A non-zero answer means no, and it takes the other path: the UI bit is
 * raised and the mask lowered (ORC H'40 then ANDC H'7F) before H'20023C.
 * Those two are the prologue's own enable and disable thunks.
 *
 * H'FFFEEB is cleared alongside H'FFFEE8, which is what tells the transmit
 * handler's state 8 that the session really has gone.
 */
void link_close(void)
{
    if (nat_rw(0x200234UL) == 0) {
        serial0_tx_gate();
        link_slots_clear();
        (void)RDR0;                             /* drain the receiver */
        REG8(0xFFFEE8UL) = 0x00;
        REG8(0xFFFEEBUL) = 0x00;
        SSR0 = (u8)(SSR0 & (u8)~0x80);
        SSR0 = (u8)(SSR0 & (u8)~0x40);
        SSR0 = (u8)(SSR0 & (u8)~0x20);
        SSR0 = (u8)(SSR0 & (u8)~0x10);
        SSR0 = (u8)(SSR0 & (u8)~0x08);
        TSR1 = (u8)(TSR1 & 0xF8);
        REG16(0xFFFED4UL) = 0x0000;
        SCR0 |= 0x40;                           /* receive interrupt on */
        __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
        nat0(0x200238UL);
    } else {
        __asm__ volatile("orc  #0x40,ccr" ::: "cc", "memory");
        __asm__ volatile("andc #0x7f,ccr" ::: "cc", "memory");
        nat0(0x20023CUL);
    }
}

/* H'209DE4.  Take the shadow screen_needs_redraw compares against: seven
 * of the current item's sixteen record bytes (offsets 0-4, 7 and 8) to
 * H'020432.., the colour H'028245 to H'02042F and the design length
 * H'028F40 to H'02057A. */
void record_shadow_take(void)
{
    const u32 rec = 0x0002001CUL + ((u32)REG8(0x00020422UL) << 4);

    REG8(0x00020432UL) = REG8(rec + 0x00);
    REG8(0x00020433UL) = REG8(rec + 0x01);
    REG8(0x00020434UL) = REG8(rec + 0x02);
    REG8(0x00020435UL) = REG8(rec + 0x03);
    REG8(0x00020436UL) = REG8(rec + 0x04);
    REG8(0x00020437UL) = REG8(rec + 0x07);
    REG8(0x00020438UL) = REG8(rec + 0x08);
    REG8(0x0002042FUL) = REG8(0x00028245UL);
    REG32(0x0002057AUL) = REG32(0x00028F40UL);
}
