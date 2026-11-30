/* The artista 180 application, rebuilt in C: the embroidery module's panel:
 * its slate, its labels and its numbers.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"
#include "app_keys.h"

/* ---- what the dispatcher does before it dispatches --------------------
 * Seven routines from the top of H'21DD14: the pending screen change, the
 * touch settling, the foot switch, whether the module will take an order,
 * the key scan, and the screen save and restore.
 */

/* H'242C44. Whether the module has nothing of its own going on: seven bytes
 * that all have to be clear. */
/* NOT PLACED. H'242C44 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_is_idle(void)
{
    if (REG8(0x00110CAFUL) != 0) return 0x00;
    if (REG8(0x00110CB2UL) != 0) return 0x00;
    if (REG8(0x000FFFF8UL) != 0) return 0x00;
    if (REG8(0x000FFFE0UL) != 0) return 0x00;
    if (REG8(0x00110CB3UL) != 0) return 0x00;
    if (REG8(0x00110C9FUL) != 0) return 0x00;
    if (REG8(0x00110CA8UL) != 0) return 0x00;
    return 0x01;
}

/* H'237186. Whether the link is quiet: the same test written out twice and
 * then a third time, which is what H'236360 waits on.
 *
 * TWENTY-THREE instructions, and the first of them reads H'110C8E. V2's
 * H'247C96 asks H'11A346 and module_is_idle first, so the C answered "not
 * ready" wherever the module was mid-order; V1 does not read either. */
u8 module_ready(void)
{
    if ((REG8(0x00110C8EUL) & 0x21) != 0) return 0x00;
    if (REG8(0x0011EEC0UL) != 0) return 0x00;
    if (REG8(0x0011EED8UL) != 0) return 0x00;
    if ((REG8(0x00110C8EUL) & 0x22) != 0) return 0x00;
    if (REG8(0x0011EEC0UL) != 0) return 0x00;
    if (REG8(0x0011EED8UL) != 0) return 0x00;
    if (REG8(0x00110C8EUL) & 0x20) return 0x00;
    if (REG8(0x00110CBAUL) != 0) return 0x00;
    return 0x01;
}

/* H'21DC12. The pattern the machine is on, put aside -- or asked for back.
 *
 * Which of the two depends on the screen. The screens that carry a pattern
 * -- H'02 to H'04, H'07, H'30, H'33 to H'36 and H'45 -- write the whole of
 * it into the H'11B29x block and put H'11AEE1 down to say "there is
 * something parked here". Every other screen takes the other path and asks
 * for it back, but only when the dialog state is still the one that parked
 * it, and never while the motor is running.
 *
 * Asking for it back is two bytes and a flag: H'11AEE2 is what the screen
 * dispatcher tests, and H'21DCBA below is what acts on it.
 */
void screen_state_park(void)
{
    const u8 s = REG8(0x00115883UL);
    u8 carries;

    if      (s < 0x02) carries = 0;
    else if (s < 0x05) carries = 1;
    else if (s == 0x07) carries = 1;
    else if (s == 0x30) carries = 1;
    else if (s < 0x33) carries = 0;
    else if (s < 0x37) carries = 1;
    else if (s == 0x45) carries = 1;
    else                carries = 0;

    if (carries) {
        REG16(0x0011AED6UL) = REG16(0x00FFFEE0UL);
        REG16(0x0011AED8UL) = (u16)REG8(0x00FFFEFDUL);   /* a byte, widened */
        REG8(0x0011AEDAUL) = REG8(0x00FFFEE4UL);
        REG8(0x0011AEDBUL) = REG8(0x00FFFEE7UL);
        REG8(0x0011AEDCUL) = REG8(0x00FFFEEAUL);
        REG16(0x0011AEDEUL) = REG16(0x0011A6C0UL);
        REG8(0x0011AEE0UL) = REG8(0x00115883UL);
        /* H'21DC8E ends the arm: V2 then puts H'11588E into H'11AEE0,
         * over the screen number it has just written there. */
        REG8(0x0011AEE1UL) = 0x00;
        return;
    }


    REG8(0x0011AEE2UL) = 0x01;
    REG16(0x00FFFEE0UL) = REG16(0x0011AED6UL);
    REG8(0x00FFFEFDUL) = REG8(0x0011AED9UL);
}

/* H'21DCBA. A screen change left waiting by something that could not do it
 * itself: three bytes put back where the hardware reads them, a word put
 * back, and then the move. H'11AEE2 is the flag the dispatcher tests and
 * this clears; H'11AEE1 says a return happened. */
void screen_restore_pending(void)
{
    REG8(0x00FFFEE4UL) = REG8(0x0011AEDAUL);
    REG8(0x00FFFEE7UL) = REG8(0x0011AEDBUL);
    REG8(0x00FFFEEAUL) = REG8(0x0011AEDCUL);
    REG16(0x0011A6C0UL) = REG16(0x0011AEDEUL);
    screen_switch(REG8(0x0011AEE0UL), 0x01, 0x00);
    REG8(0x0011AEE2UL) = 0x00;
    REG8(0x0011AEE1UL) = 0x01;
}

/* H'20DC2C. Whether the touch reading has settled. The two coordinate bytes
 * are remembered in H'11AEE4 and H'11AEE6 and a countdown in H'11589E is set
 * to ten whenever they move. Ten readings the same and the countdown reaches
 * zero -- but the routine only says "yes" on the very first call, when the
 * countdown was zero to begin with. */
u8 touch_settled(void)
{
    if (REG16(0x0011589EUL) == 0) {
        REG16(0x0011589EUL) = 0x000A;
        return 0x01;
    }

    if (REG8(0x00FFFED9UL) == REG16(0x0011AEE4UL) &&
        REG8(0x00FFFEDAUL) == REG16(0x0011AEE6UL)) {
        REG16(0x0011589EUL) = (u16)(REG16(0x0011589EUL) - 1);
        return 0x00;
    }

    REG16(0x0011AEE4UL) = REG8(0x00FFFED9UL);
    REG16(0x0011AEE6UL) = REG8(0x00FFFEDAUL);
    REG16(0x0011589EUL) = 0x000A;
    return 0x00;
}

/* H'2116E0. The foot switch, read from bit 7 of H'FFFEC4 with the position
 * in H'FFFEC5: nothing at all unless the switch is down, then screen H'17
 * for position zero and screen H'00 for position six. Any other position is
 * ignored. */
void foot_switch_screen(void)
{
    u8 where;

    if (!(REG8(0x00FFFEC4UL) & 0x80)) return;

    where = REG8(0x00FFFEC5UL);
    if (where == 0x00)      screen_switch(0x17, 0x01, 0x00);
    else if (where == 0x06) screen_switch(0x00, 0x01, 0x00);
}

/* H'21A380. The key scan: eighteen bits over four ports tested in a fixed
 * order and the first one down named in H'11A6C6, H'6D upwards. H'FFFF is
 * "nothing down".
 *
 * One key is special. H'75 is the one that starts the module, and if bit 0
 * of H'FFFEC4 says the module is there it is only accepted when the module
 * will take the order. When it will not, the key is not reported at all and
 * the scan carries on into the last two tests below it.
 *
 * The names are from pressing each button and watching H'11A6C6. The codes,
 * the panel as it is printed on the machine, and the two names that do not
 * yet agree with it, are all in app_keys.h.
 */  
void key_scan(void)
{
    /* H'21A382. Nineteen contacts tested in ascending key order, which is
     * the whole difference from V2: the same port and bit yields the same
     * key in both builds -- V1's code is V2's plus five throughout -- but
     * V2 tests them out of order. It puts KEY_SMART sixteenth and the start
     * key seventeenth, where V1 has the start key ninth, in its place, and
     * KEY_SMART last. "key_scan pair 16 and 17" was exactly that: the
     * original answering H'7A where the rebuild answered H'86.
     *
     * The start key carries no gate here either. V2 looks at H'FFFEC4 bit 0
     * and, when the module is fitted, asks whether it is ready before
     * reporting it. */
    if (REG8(0x00FFFEDCUL) & 0x04) { REG16(0x0011A6C6UL) = KEY_MEM; return; }
    if (REG8(0x00FFFEDDUL) & 0x08) { REG16(0x0011A6C6UL) = KEY_LEFT; return; }
    if (REG8(0x00FFFEDDUL) & 0x20) { REG16(0x0011A6C6UL) = KEY_RIGHT; return; }
    if (REG8(0x00FFFEDCUL) & 0x01) { REG16(0x0011A6C6UL) = KEY_BUTTONHOLE; return; }
    if (REG8(0x00FFFEDBUL) & 0x01) { REG16(0x0011A6C6UL) = KEY_STITCH_SEL; return; }
    if (REG8(0x00FFFEDDUL) & 0x01) { REG16(0x0011A6C6UL) = KEY_FANCY; return; }
    if (REG8(0x00FFFEDCUL) & 0x08) { REG16(0x0011A6C6UL) = KEY_HELP; return; }
    if (REG8(0x00FFFEDDUL) & 0x02) { REG16(0x0011A6C6UL) = KEY_MODULE; return; }

    if (REG8(0x00FFFEDBUL) & 0x08) {
        REG16(0x0011A6C6UL) = KEY_75;
        REG8(0x00115889UL) = 0x01;
        return;
    }

    if (REG8(0x00FFFEDDUL) & 0x04) { REG16(0x0011A6C6UL) = KEY_PEN_UPDOWN; return; }
    if (REG8(0x00FFFEDBUL) & 0x04) { REG16(0x0011A6C6UL) = KEY_CLR; return; }
    if (REG8(0x00FFFEDCUL) & 0x02) { REG16(0x0011A6C6UL) = KEY_A; return; }
    if (REG8(0x00FFFEDDUL) & 0x10) { REG16(0x0011A6C6UL) = KEY_SETUP; return; }
    if (REG8(0x00FFFEDBUL) & 0x40) { REG16(0x0011A6C6UL) = KEY_F; return; }
    if (REG8(0x00FFFEC1UL) & 0x02) { REG16(0x0011A6C6UL) = KEY_REVERSE; return; }
    if (REG8(0x00FFFEDBUL) & 0x80) { REG16(0x0011A6C6UL) = KEY_C_EQUALS; return; }
    if (REG8(0x00FFFEDBUL) & 0x02) { REG16(0x0011A6C6UL) = KEY_FRAME; return; }
    if (REG8(0x00FFFEDCUL) & 0x20) { REG16(0x0011A6C6UL) = KEY_ECO; return; }

    if (REG8(0x00FFFEDCUL) & 0x10) REG16(0x0011A6C6UL) = KEY_SMART;
    else                           REG16(0x0011A6C6UL) = KEY_NONE;
}

/* H'21A1BA. The screen picture and its state put away and fetched back.
 * H'11588C asks for the put-away and H'11588D for the fetch, and which of
 * four slots is in H'11A6B8. Sixteen bytes of state travel with the picture:
 * the live copy is at H'11A666 and each slot keeps its own at H'11A676 and
 * every sixteen bytes after that.
 *
 * A slot number outside one to four leaves through the back door: the ask is
 * not cleared and the fetch below it does not happen either. */
void screen_put_away(void)
{
    const u32 STATE = 0x0011A666UL;
    u8 slot;
    short i;

    if (REG8(0x0011588CUL) != 0) {
        slot = REG8(0x0011A6B8UL);
        if (slot < 0x01 || slot > 0x04) return;
        screen_store(slot, 0x01);
        for (i = 0; i < 4; i++)
            REG32(0x0011A676UL + (u32)(slot - 1) * 0x10 + (u32)i * 4) =
                REG32(STATE + (u32)i * 4);
        REG8(0x0011588CUL) = 0x00;
    }

    if (REG8(0x0011588DUL) != 0) {
        slot = REG8(0x0011A6B8UL);
        if (slot < 0x01 || slot > 0x04) return;
        screen_store(slot, 0x00);
        for (i = 0; i < 4; i++)
            REG32(STATE + (u32)i * 4) =
                REG32(0x0011A676UL + (u32)(slot - 1) * 0x10 + (u32)i * 4);
        REG8(0x0011588DUL) = 0x00;
    }
}

/* H'22F7BC. Bit 3 of the attribute byte belonging to the pattern the slot
 * holds. The attributes are one byte each at H'0FBE28. */
u8 pattern_attr_bit3(void)
{
    const u8 pattern = REG8(PAT_B(0x00));

    return (REG8(0x000FBE28UL + pattern) & 0x08) ? 0x01 : 0x00;
}

/* H'228834. The current slot's stitch settings back to their defaults.
 * H'119F6F is the one field it leaves alone, and it writes H'119F71 before
 * H'119F70 -- both differences from the fuller version in H'23284A. */
/* H'228834. The slot in hand put back to its defaults: eleven bytes, the
 * two bytes above them cleared first, and the pair at H'11EF29 along with
 * the last of them.
 *
 * Bytes H'09 and H'0A are cleared as BYTES, not as the two words V2 clears
 * at H'0C and H'0E; byte H'04 is H'5C, not V2's H'5F; and the word at
 * H'11EEB0 and the H'110CC7 answer that V2 finishes with are not here. */
void stitch_reset_current(void)
{
    REG8(PAT_A(0x09)) = 0x00;
    REG8(PAT_A(0x0A)) = 0x00;
    REG8(PAT_A(0x00)) = 0x32;
    REG8(PAT_A(0x01)) = 0x32;
    REG8(PAT_A(0x02)) = 0x32;
    REG8(PAT_A(0x03)) = 0x32;
    REG8(PAT_A(0x04)) = 0x5C;
    REG8(PAT_A(0x05)) = 0x00;
    REG8(PAT_A(0x06)) = 0x24;
    REG8(PAT_A(0x07)) = 0x32;
    REG8(PAT_A(0x08)) = 0x32;
    REG8(0x0011EF29UL) = 0x32;
    REG8(0x0011EF2AUL) = 0x32;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is module_menu_screen, which is
 * itself unreachable.
 *
 * H'23C8E6 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23C8E6. The slot number waiting in H'11A34C becomes the current one and
 * its second record is started off: the slot itself, whatever H'110CD1
 * holds, and H'110CC0 divided down by H'1B. Slot zero means nothing to
 * pick up and the routine does nothing at all. */
void pattern_slot_begin(void)
{
    const u8 slot = REG8(0x0011A34CUL);

    if (slot == 0x00) return;

    REG8(0x00115C6EUL) = slot;
    REG8(0x0011A34BUL) = slot;
    REG8(PAT_B(0x04)) = REG8(0x0011A34CUL);
    REG8(PAT_B(0x03)) = REG8(0x00110CD1UL);
    REG8(PAT_B(0x05)) = (u8)((u16)REG8(0x00110CC0UL) / 0x1B);
    stitch_reset_current();
}

/* NO V1 ADDRESS: inlined. The port gave this H'23F8D6, which is V2's.
 * module_state_clear at H'23284A writes the whole block out itself --
 * there is no call in its first H'96 bytes at all -- and
 * module_block_draw, its other caller, is unreachable. Kept as a
 * helper of the port's, with no address rather than a wrong one.
 */
void link_counters_clear(void)
{
    REG16(0x0011EF14UL) = 0x0000;
    REG16(0x0011EF16UL) = 0x0000;
    REG16(0x0011EF18UL) = 0x0000;
    REG16(0x0011EF1AUL) = 0x0000;
    REG16(0x0011EF1CUL) = 0x0000;
    REG16(0x0011EF1EUL) = 0x0000;
    REG16(0x0011EF02UL) = 0x0000;
    REG16(0x0011EF06UL) = 0x0000;
    REG16(0x0011EF04UL) = 0x0000;
    REG16(0x0011EF08UL) = 0x0000;
    REG16(0x0011EF0CUL) = 0x0000;
    REG16(0x0011EF10UL) = 0x0000;
    REG16(0x0011EF0EUL) = 0x0000;
    REG16(0x0011EF12UL) = 0x0000;
}

/* H'232BE8. The pattern store zeroed a byte at a time: H'10000 bytes from
 * H'100C87, which is H'100C87 up to but not including H'110C87. The index
 * is the long that is compared, not the address, and V2's limit is H'75B0
 * bytes where this one's is the whole H'10000. */
void pattern_store_clear(void)
{
    u32 i;

    for (i = 0; i < 0x00010000UL; i++) REG8(0x00100C87UL + i) = 0x00;
}

/* H'23284A. The module's own state. This writes the same stitch defaults as
 * H'228834 and three more fields with them, then empties the second record
 * altogether and clears the pattern store. */
void module_state_clear(void)
{
    short i;

    /* H'23285A. The whole of the second record block, all twenty-eight
     * slots of it, and then the twelve bytes at H'115C46 and the six words
     * above them. V2 clears only the six bytes of the slot in hand. */
    for (i = 0; i < 0x01F8; i++) REG8(0x00115A4EUL + (u16)i) = 0x00;
    for (i = 0; i < 0x000C; i++) REG8(0x00115C46UL + (u16)i) = 0x00;

    REG16(0x00115C52UL) = 0x0000;
    REG16(0x00115C54UL) = 0x0000;
    REG16(0x00115C56UL) = 0x0000;
    REG16(0x00115C58UL) = 0x0000;
    REG16(0x00115C5AUL) = 0x0000;
    REG16(0x00115C5CUL) = 0x0000;

    REG8(0x000FFFFAUL) = 0x14;
    REG8(0x000FFFFBUL) = 0x96;
    REG8(0x000FC1F2UL) = 0x09;
    REG8(0x000FC1F3UL) = 0x3E;
    REG8(0x000FC1F0UL) = 0x00;
    REG8(0x000FC1F1UL) = 0x00;
    REG8(0x00115C6EUL) = 0x00;      /* the slot in hand, which V2 keeps */
    REG16(0x0011EF20UL) = 0x0046;   /* H'2328EA; V3 writes H'7D */
    REG8(0x00110CCCUL) = 0x01;
    link_counters_clear();
    /* V3 calls a second routine here, H'23E462, which is one RTS. This build
     * has neither the call nor the routine. */
    REG16(0x0011EF0AUL) = 0x0024;

    /* H'23295E. EVERY slot put back to its defaults, not just the one in
     * hand: twenty-eight of them, eleven bytes each, with the two above
     * them cleared first. The same values stitch_reset_current writes. */
    for (i = 0; i < 0x001C; i++) {
        const u32 e = (u32)(u16)(0x000C * (u16)i);

        REG8(0x00115907UL + e) = 0x00;
        REG8(0x00115908UL + e) = 0x00;
        REG8(0x001158FEUL + e) = 0x32;
        REG8(0x001158FFUL + e) = 0x32;
        REG8(0x00115900UL + e) = 0x32;
        REG8(0x00115901UL + e) = 0x32;
        REG8(0x00115902UL + e) = 0x5C;
        REG8(0x00115903UL + e) = 0x00;
        REG8(0x00115904UL + e) = 0x24;
        REG8(0x00115905UL + e) = 0x32;
        REG8(0x00115906UL + e) = 0x32;
    }

    REG32(0x0011EEE8UL) = 0x00100C87UL;
    REG8(0x0011EF29UL) = 0x32;
    REG8(0x0011EF2AUL) = 0x32;
    pattern_store_clear();

    REG16(0x0011EF2CUL) = 0x0000;
    REG16(0x0011EF2EUL) = 0x0000;
    REG8(0x00110CA9UL) = 0x00;
    REG8(0x0011EF36UL) = 0x00;
    REG8(0x0011EF22UL) = 0x00;
    REG8(0x0011EF23UL) = 0x00;
    REG8(0x0011EF24UL) = 0x00;
    REG8(0x0011EF25UL) = 0x00;
    REG16(0x00115C5EUL) = 0x0000;
    REG16(0x00115C60UL) = 0x0000;
    /* H'232A36. V2 puts H'110CBC and H'11F102 down here as well. */
    REG8(0x00110C9CUL) = 0x00;
    REG8(0x00110C98UL) = 0x00;
    REG8(0x00110CC9UL) = 0x00;
    REG8(0x000FFFC0UL) = 0x00;
    REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) & ~0x4000);
}

/* H'2327BA. The whole slate: the slot picked up, three buffers zeroed, and
 * the module's state cleared behind them. */
/* H'2327BA. Four blocks cleared, the module's state with them.
 *
 * The lengths are H'33 and H'AA, not V2's H'37 and H'AC, and there is a
 * third block of H'12 bytes at H'115A4E between them that V2 has not got.
 * V2 also opens with pattern_slot_begin and ends by putting H'104075 down;
 * H'2327C4 goes straight to the first loop, and H'104075 is an address V1
 * never names. */
void module_buffers_clear(void)
{
    short i;

    for (i = 0; i < 0x0033; i++) REG8(0x00110CAEUL + (u16)i) = 0x00;
    for (i = 0; i < 0x00AA; i++) REG8(0x00100BB8UL + (u16)i) = 0x00;
    for (i = 0; i < 0x0012; i++) REG8(0x00115A4EUL + (u16)i) = 0x00;
    for (i = 0; i < 0x0400; i++) REG8(0x000FBDF0UL + (u16)i) = 0x00;
    module_state_clear();
    REG8(0x000FFFC0UL) = 0x00;
}

void link_send_start(void);

/* ---- the module panel's five labels ------------------------------------
 * Five routines, each drawing one string into one fixed little box, all
 * centred, all with a gap of one. Three run down the left edge and two sit
 * along the top. They are *not* in address order -- H'213768 is the topmost
 * of the three down the left and H'21346A the lowest:
 *
 *   H'213768  text_left_94    H'2137FE  text_top_CB
 *   H'2134B4  text_left_BC    H'21384A  text_top_102
 *   H'21346A  text_left_D9
 */
void text_left_94(const char *str)
{
    text_draw(str, 0x0000, 0x0094, 0x0023, 0x009C, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void text_left_BC(const char *str)
{
    text_draw(str, 0x0000, 0x00BC, 0x0023, 0x00C4, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void text_left_D9(const char *str)
{
    text_draw(str, 0x0000, 0x00D9, 0x0023, 0x00E1, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void text_top_CB(const char *str)
{
    text_draw(str, 0x00CB, 0x0012, 0x00E2, 0x0023, 0x0001, 0x02,
              (const u8 *)0x00114A88UL);
}

void text_top_102(const char *str)
{
    text_draw(str, 0x0102, 0x001A, 0x010D, 0x0023, 0x0001, 0x02,
              (const u8 *)0x00114E04UL);
}

/* H'21337C. The same three-way box as H'2482A0 but at a fixed place, the
 * one state four uses. */
void module_fixed_box(u8 mode)
{
    if (mode == 0x00)
        draw_rect(0x00F1, 0x002C, 0x0113, 0x004E, LCD_FRAME_A, 0x00, 0x01);
    else if (mode == 0x01)
        bitmap_draw(0x00F1, 0x002C, 0x0113, 0x004E,
                    (const u8 *)0x003A9E33UL, LCD_FRAME_A);
    else if (mode == 0x02)
        draw_rect(0x00F1, 0x002C, 0x0113, 0x004E, LCD_FRAME_A, 0x02, 0x01);
}

/* DELETED: box5_draw.
 *
 * It was module_box6_press under a second name: the same body, the same
 * address H'213896, and the ROM has one routine there. The four call sites
 * it had now call module_box6_press, which is what the box number in it
 * says it is -- H'2138A0 and the two blits after it all carry H'06. V2's
 * own copy is H'248186. The five cases it carried are renamed onto
 * module_box6_press, which brings that address to seven.
 */

/* H'228BD2. A number with "min" after it, in the third left-hand label. The
 * string is built in the RAM buffer at H'11EEF4 and the word itself is
 * spelled out into H'11EEB2 a byte at a time.
 *
 * Nothing is drawn for nought: H'228C1C re-reads the argument and skips the
 * draw when it is zero, so the string is built and left. V2's H'230A4C
 * draws whatever it was given. */
void label_minutes(short value)
{
    int_to_decimal(value, (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x6D;   /* 'm' */
    REG8(0x0011EEB3UL) = 0x69;   /* 'i' */
    REG8(0x0011EEB4UL) = 0x6E;   /* 'n' */
    REG8(0x0011EEB5UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    if (value != 0) text_left_94((const char *)0x0011EEF4UL);
}

/* H'22CBCC. The two numbers along the top: which colour is being sewn and
 * how many there are. Nothing is drawn unless H'110CC3 says so, and a colour
 * number past H'1B is not a number at all -- it sets bit H'0400 of H'110C8A
 * and leaves the labels alone.
 *
 * Both numbers are cut to two digits by dropping a nought over the third
 * byte of the buffer, which is four bytes of stack. */
void label_colours(void)
{
    char buf[4];

    if (REG8(0x00110CC3UL) == 0) return;

    if (REG8(0x00110CBDUL) > 0x1B) {
        REG16(0x00110C8AUL) |= 0x0400;
        return;
    }

    if (REG8(0x00110CBDUL) < REG8(0x00110CC1UL)) {
        int_to_decimal((short)(u16)(REG8(0x00110CBDUL) + 1), buf);
        buf[2] = 0x00;
        text_top_CB(buf);
    }

    if (REG8(0x00110CC1UL) != 0) {
        int_to_decimal((short)(u16)REG8(0x00110CC1UL), buf);
        buf[2] = 0x00;
        text_top_102(buf);
    }
}

/* ---- under the module's state machine ---------------------------------
 * H'22BEC4 is the module's own state machine, eighteen states deep, and it
 * is what H'22DD84 waits on. These are the routines beneath it: the panel it
 * draws, the arrows, the progress bar, and the small tests it asks.
 */

/* H'242CD8. Either of the two stop keys down: bit 2 or bit 6 of H'FFFEDB,
 * which H'21A380 knows as keys H'77 and H'7A. */
/* NOT PLACED. H'242CD8 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 stop_key_down(void)
{
    const u8 keys = REG8(0x00FFFEDBUL);

    if (keys & 0x04) return 0x01;
    if (keys & 0x40) return 0x01;
    return 0x00;
}

/* H'23443C. The module's hardware state is one of the two that mean it is
 * running.  Ten bytes, and nothing else: the state machine at H'234452 just
 * below it is module_running_gate, which is what most of the C's old
 * module_running call sites really wanted. */
u8 module_running(void)
{
    const u8 state = REG8(0x00FFFEC0UL);

    if (state == 0x04 || state == 0x06) return 0x01;
    return 0x00;
}

/* H'232C0E. Two edges left by the interrupt in H'FFFEF7, each handed to the
 * link as an owner and then cleared. H'01 means neither was waiting. */
/* H'232C0E. Either of the two edges in H'FFFEF7 stops the module: the
 * state goes to H'09, the motor is told to stop, the two "it is stopping"
 * bytes go up, the edge is cleared and the link is dropped.
 *
 * The same nine stores on each arm, written out twice in the original. V2
 * claims the link with owner H'09 or H'1C instead, through a routine; V1
 * does none of that. */
u8 module_edge_service(void)
{
    const u8 edges = REG8(0x00FFFEF7UL);
    u8 bit;

    if (edges & 0x02)      bit = 0x02;
    else if (edges & 0x04) bit = 0x04;
    else                   return 0x01;

    REG8(0x00110C98UL) = 0x09;
    REG8(0x00FFFEC7UL) |= 0x40;
    REG8(0x00FFFEC3UL) = 0x00;
    REG8(0x00110CDAUL) = 0x01;
    REG8(0x00110CBAUL) = 0x01;
    REG8(0x00FFFEF7UL) &= (u8)~bit;
    REG8(0x00FFFEC4UL) |= 0x20;
    REG8(0x00110C8EUL) &= (u8)~0x02;
    REG8(0x00110C8EUL) &= (u8)~0x01;
    return 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * V2's H'248186, which is past the end of V1's image: the pause button in
 * box seven drawn lit or not. Lit is two calls, the first only when the box
 * was already in kind one. Its two callers are module_pause_toggle, which
 * this build has not got, and screen tick's state H'04, whose V1 arm at
 * H'23611E draws box five and nothing else. */
void pause_button_draw(u8 lit)
{
    if (lit != 0) {
        if (hitbox_kind(0x0007) == 0x01) hitbox_set_state(0x0007, 0x0007, 0x00, 0);
        hitbox_set_state(0x0007, 0x0007, 0x01, 0);
        return;
    }
    hitbox_set_state(0x0007, 0x0007, 0x00, 0);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * V2's H'23C59C. The pause button pressed: the module told to hold or to
 * carry on, depending on H'11F10C, and the button redrawn to match.
 *
 * Proof that V1 has no such routine: both arms end by putting H'20 or H'21
 * into H'115C4E and starting the send. Every store of an immediate to
 * H'115C4E anywhere in V1's image writes one of H'01, H'02, H'04, H'10,
 * H'12, H'13 or H'14 -- never H'20 and never H'21 -- so V1 never sends the
 * message, and nothing can reach this. H'11F10C, which chooses between the
 * two arms, is an address V1 names nowhere at all.
 *
 * What V1 does at the sites that reach this in V2 is call module_reset_walk
 * on H'110CCF or H'110CCD instead, which module_panel_start already does.
 *
 * The cases that named H'20E4D8 for this were pointing at
 * message_show_held, which is the routine that really lives there, and
 * have been dropped.
 */
void module_pause_toggle(void)
{
    if (REG8(0x00FFFEC6UL) != 0) return;

    if (module_running() == 0) { link_claim(0x03); return; }

    if (REG8(0x00110CB1UL) != 0) return;

    if (REG8(0x0011F10CUL) == 0x00) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011F10CUL) = 0x01;
        pause_button_draw(0x01);
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x20;
        link_send_start();
        return;
    }

    if (REG8(0x0011F10CUL) == 0x01) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        pause_button_draw(0x00);
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x21;
        link_send_start();
        return;
    }

}

/* H'232CC0. The lid: bit 4 of H'FFFEC4 open. Opening it starts the lid
 * sequence, and closing it sets H'110CC9. H'110CBA holding anything at all
 * stops the lot.
 *
 * Fourteen instructions. V2 asks H'11F10C first and releases the pause
 * when it is up, and claims the link with owner one otherwise; V1 has
 * neither -- it runs H'234CFA and answers with whatever that answers,
 * which is always one. */
u8 module_lid_check(void)
{
    if (REG8(0x00110CBAUL) == 0) {
        if (REG8(0x00FFFEC4UL) & 0x10) {
            REG8(0x00110CC9UL) = 0x00;
            return module_lid_sequence();
        }
        REG8(0x00110CC9UL) = 0x01;
    }
    return 0x00;
}

/* H'234CFA. The lid opened: five steps on H'110CBA, which is also the byte
 * that stops module_lid_check from starting another one.
 *
 * Step nought puts the message state down and the lid flag H'110CD7 up and
 * starts a H'46 countdown; step one waits the countdown out, restarting it
 * while H'11A661 says a screen change is in hand, and then sets a longer
 * one of H'7D; step two shows message one and beeps message six; step
 * three waits for the message state to come back up; step four waits the
 * second countdown out, the same way, and then puts everything back and
 * redraws whichever box H'110CC2 says is showing.
 *
 * Always answers one. */
u8 module_lid_sequence(void)
{
    const u8 n = REG8(0x00110CBAUL);

    if (n == 0x00) {
        message_state_clear();
        REG8(0x00110CD7UL) = 0x01;
        REG16(0x0011EF6AUL) = 0x0046;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return 0x01;
    }

    if (n == 0x01) {
        if (REG16(0x0011EF6AUL) != 0) {
            REG16(0x0011EF6AUL) = (u16)(REG16(0x0011EF6AUL) - 1);
            return 0x01;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF6AUL) = 0x0046;
            return 0x01;
        }
        REG16(0x0011EF6AUL) = 0x007D;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return 0x01;
    }

    if (n == 0x02) {
        message_show(0x0001);
        message_beep(0x0006);
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return 0x01;
    }

    if (n == 0x03) {
        if (message_state_held() != 0) {
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        }
        return 0x01;
    }

    if (n == 0x04) {
        if (REG16(0x0011EF6AUL) != 0) {
            REG16(0x0011EF6AUL) = (u16)(REG16(0x0011EF6AUL) - 1);
            return 0x01;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF6AUL) = 0x0046;
            return 0x01;
        }

        message_state_clear();
        REG8(0x00110CBAUL) = 0x00;
        REG8(0x00110CD7UL) = 0x00;

        if (REG8(0x00110CC2UL) == 0x04) {
            module_box6_press(REG8(0x00110CC7UL));
        } else if (REG8(0x00110CC2UL) == 0x08) {
            module_box4_press(
                REG8(0x00115903UL + (u32)(long)(short)(u16)
                     ((u16)(0x0C * (u16)REG8(0x00115C6EUL)))));
        }
        return 0x01;
    }

    return 0x01;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_pattern_send, which nothing calls. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2482A0. The little picture box beside the module panel, in one of three
 * ways: cleared, drawn from H'34C148, or filled with colour two. Where it
 * goes depends on H'110CC2, and five of the twelve states have no box. */
/* NOT PLACED. H'2482A0 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_panel_box(u8 mode)
{
    u16 x, y;

    if (REG8(0x00114D71UL) != 0) return;
    if (REG8(0x0011A661UL) != 0) return;

    switch (REG8(0x00110CC2UL)) {
    case 0x07:                            x = 0x00F1; y = 0x00C8; break;
    case 0x02: case 0x03:                 x = 0x00F0; y = 0x0029; break;
    case 0x06:                            x = 0x00EF; y = 0x002C; break;
    case 0x04: case 0x05: case 0x08:
    case 0x09:                            x = 0x00F1; y = 0x002C; break;
    default:                              return;
    }

    if (mode == 0x00)
        draw_rect(x, y, (u16)(x + 0x22), (u16)(y + 0x22),
                  LCD_FRAME_A, 0x00, 0x01);
    else if (mode == 0x01)
        bitmap_draw(x, y, (u16)(x + 0x22), (u16)(y + 0x22),
                    (const u8 *)0x003A9E33UL, LCD_FRAME_A);
    else if (mode == 0x02)
        draw_rect(x, y, (u16)(x + 0x22), (u16)(y + 0x22),
                  LCD_FRAME_A, 0x02, 0x01);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its two callers are module_dots_large and module_dots_small, and the only caller either has is module_count_label, which nothing calls.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2483E0 and H'24843E. A run of dots plotted from a table of offsets at
 * H'119EFC -- pairs of bytes, x then y, added to the origin given. The first
 * lays down twenty-six of them and the second forty-three, out of the same
 * table. */
/* NOT PLACED. H'2483E0 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

static void module_dots(u16 x0, u16 y0, short n)
{
    short i;

    for (i = 0; i < n; i += 2)
        plot_pixel((u16)(x0 + REG8(0x00119EFCUL + (u32)(long)i)),
                   (u16)(y0 + REG8(0x00119EFDUL + (u32)(long)i)),
                   LCD_FRAME_A, 0x03);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it, the
 * same way module_dots has nothing calling it. */
void module_dots_small(u16 x0, u16 y0) { module_dots(x0, y0, 0x0034); }
/* NOT ENTERED BY ANY CASE. Its callers are both in
 * module_count_label, which is never entered. */
void module_dots_large(u16 x0, u16 y0) { module_dots(x0, y0, 0x0056); }

/* H'236DD8, H'236E24, H'236E70, H'236EBC. Four arrows, each a box and a
 * picture: the forward arrow in boxes four and two, the back arrow in boxes
 * three and one.  V3 has the first pair a box lower, at three and two -- the
 * same shift by one along the row that box5_draw shows.  The names are the V3
 * ones and no longer describe the box. */
void module_arrow_fwd_3(u8 lit)
{
    hitbox_blit(0x0004, LCD_FRAME_A, lit ? ARROW_FWD_LIT : ARROW_FWD_DIM);
}

void module_arrow_back_2(u8 lit)
{
    hitbox_blit(0x0003, LCD_FRAME_A, lit ? ARROW_BACK_LIT : ARROW_BACK_DIM);
}

void module_arrow_fwd_2(u8 lit)
{
    hitbox_blit(0x0002, LCD_FRAME_A, lit ? ARROW_FWD_LIT : ARROW_FWD_DIM);
}

void module_arrow_back_1(u8 lit)
{
    hitbox_blit(0x0001, LCD_FRAME_A, lit ? ARROW_BACK_LIT : ARROW_BACK_DIM);
}

/* H'2139B6. The progress bar across the module panel, drawn into frame B
 * between H'28 and H'BF at rows H'2E to H'4C. The scale is worked out in
 * floating point: a hundred and fifty-one pixels over ninety-nine steps, so
 * one per cent is H'1.5252526 and the zero point is H'28 less that.
 *
 * A value outside nought to a hundred draws nothing at all. */
void module_progress_bar(u16 percent)
{
    const float step = 1.5252526f;
    const float base = 40.0f - step;

    if ((short)percent < 0) return;
    if ((short)percent > 0x0064) return;

    if (percent == 0x0064) {
        draw_rect(0x0028, 0x002E, 0x00BF, 0x004C, LCD_FRAME_B, 0x02, 0x01);
        return;
    }
    if (percent == 0x0000) {
        draw_rect(0x0028, 0x002E, 0x00BF, 0x004C, LCD_FRAME_B, 0x00, 0x01);
        return;
    }

    {
        const u16 edge = (u16)(int)((float)(long)(short)percent * step
                                    + base + 0.5f);

        draw_rect(0x0028, 0x002E, edge, 0x004C, LCD_FRAME_B, 0x02, 0x01);
        draw_rect((u16)(edge + 1), 0x002E, 0x00BF, 0x004C,
                  LCD_FRAME_B, 0x00, 0x01);
    }
}

/* H'22D422. The box blinked while the module is working: on for ten
 * passes, off for ten more, and the counter reset when it runs past twenty.
 *
 * Three things here were V2's, and between them they were why states 0, 1
 * and 8 of the state machine failed -- every one of those calls this, and
 * the bytes they differed on were the ones the box draws.
 *
 *  - the counter. V1 keeps it at H'11EF3C, V2 at H'11F38C, and the counts
 *    agree: six sightings of H'11EF3C in V1's image and none in V2's, six
 *    of H'11F38C in V2's and none in V1's.
 *  - the box. V1 calls module_fixed_box, which pairs at 98%. V2 calls
 *    module_panel_box, which the alignment never placed in this build at
 *    all, and which is a different routine.
 *  - V2 freezes the blink while a stop key is held; V1 has no such test,
 *    and stop_key_down is another routine with no V1 counterpart (9%).
 *
 * The logic itself was right and is left as it was. */
void module_panel_blink(u8 on)
{
    const u16 period = 0x000A;

    if (on == 0) {
        module_fixed_box(0x02);
        REG16(0x0011EF3CUL) = 0x0000;
        return;
    }

    REG16(0x0011EF3CUL) = (u16)(REG16(0x0011EF3CUL) + 1);

    if (REG16(0x0011EF3CUL) != 0 && period > REG16(0x0011EF3CUL)) {
        module_fixed_box(0x01);
        return;
    }

    module_fixed_box(0x00);
    if ((u16)(period << 1) >= REG16(0x0011EF3CUL)) return;
    REG16(0x0011EF3CUL) = 0x0000;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: all seven of its call sites are inside module_fetch_step, which is unreachable and says so. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'247858. The progress bar kept up to date, but only in state seven and
 * only while the link is unclaimed. Anything over a hundred is pinned to a
 * hundred unless it is exactly H'C8, which means finished. H'11F38E holds
 * what was last drawn so a repeat costs nothing.
 *
 * The second argument is defaulted to H'0A and then never used again. The
 * original writes the default back into the caller's own stack slot, which
 * is a store the reconstruction has no way to make; the cases leave that
 * address out.
 */
/* NOT PLACED. H'247858 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_speed_show(u16 value, u16 hold)
{
    if (REG8(0x00114D71UL) != 0) return;
    if (REG8(0x00110CC2UL) != 0x07) return;

    if ((short)value > 0x0064 && value != 0x00C8) value = 0x0064;
    if (hold == 0) hold = 0x000A;
    (void)hold;

    if (value == 0x0000) {
        REG16(0x0011F38EUL) = 0x0000;
        module_progress_bar(0x0000);
        return;
    }
    if (value == 0x00C8) {
        REG16(0x0011F38EUL) = 0x0000;
        module_progress_bar(0x0064);
        return;
    }

    if (stop_key_down() != 0) return;

    if (REG16(0x0011F38EUL) != value) {
        module_progress_bar(value);
        REG16(0x0011F38EUL) = value;
    }
}

/* V1 has no module_flash_step.
 *
 * V2's H'23C3D6 is a seven-tick countdown in H'11F35C driving bit 0 of
 * H'114D16 -- the thing that flashes while the module is working -- and V2
 * calls it from eight places. **This build references none of H'11F35C,
 * H'114D16 or H'11F336**, the byte one caller put its answer in: nought
 * sightings each in V1's image against eight, five and four in V2's. So no
 * call to it could have been right, whatever the site.
 *
 * functions.txt pairs V2's H'23C3D6 with V1's H'232C0E and scores the
 * pairing at 1%, which is the tool saying it did not find it. H'232C0E is a
 * different routine: it tests bits 1 and 2 of H'FFFEF7, puts H'09 in
 * H'110C98, clears H'110C8E bits 0 and 1 and hands ITU1 back -- an abort
 * path, not a countdown. The C had taken the address from functions.txt.
 *
 * Two call sites were checked against V1 instruction by instruction and
 * neither has the call:
 *
 *   H'22C0C8  module_state_machine state 0 -- link_send_start, H'11EF38 =
 *             H'46, H'110CCA = 0, then H'110C98 + 1 and out.
 *   H'227780  module_panel_screen -- H'115C4C masked and or-ed,
 *             link_send_start, then SUB.B R6L,R6L and out.
 *
 * What V1 flashes with instead is module_panel_blink at H'22D422, which it
 * does call -- a word counter at H'11EF3C and a draw, and the C already
 * has it.
 */


/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: module_state_0E's two calls went when that arm
 * was read against V1's state H'0C at H'22C830, and module_ask_time,
 * its only other caller, is unreachable too. Four of the addresses it
 * works through -- H'11A35C, H'11A360, H'11F37C and the H'11EF39 that
 * chose the mode -- do not occur once in V1's image.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2411C2. How many minutes are left, worked out in floating point and
 * drawn in the third left-hand label only when the number changes.
 *
 * The pattern's own rate times what is left to do, plus one: the stitches
 * done are in H'11A360 and the total in H'11A35C, and the counter is stepped
 * by two on the way in.
 *
 * [mode] is only ever asked whether it is nought, and nought forgets the
 * last number and draws nothing. A number that comes out at nought is not
 * drawn either.
 *
 * V3's H'242FEA is more than twice the size. It steps a second counter at
 * H'119F08 as well, it has a second way round the sum for when H'110D28 is
 * one -- scaling by a further pair of counters first -- and its [mode] does
 * more: H'02 forces the answer to nought and H'01 refuses to say nought.
 * None of that is here; this build has one sum and one test.
 */
/* NOT PLACED. H'2411C2 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_minutes_left(u8 mode)
{
    float left;
    u16 rate;

    if (mode == 0) { REG16(0x0011F37CUL) = 0x0000; return; }

    REG32(0x0011A360UL) = REG32(0x0011A360UL) + 2;

    rate = REG16(0x00100BB6UL +
                 (u32)(long)(short)(u16)((u16)REG8(PAT_B(0x00)) << 1));

    left = (float)(u32)rate
         * (1.0f - (float)(u32)REG32(0x0011A360UL)
                 / (float)(u32)REG32(0x0011A35CUL))
         + 1.0f;

    REG16(0x0011EF34UL) = (u16)(int)left;

    if (REG16(0x0011EF34UL) == 0) return;
    if (REG16(0x0011EF34UL) == REG16(0x0011F37CUL)) return;

    label_minutes((short)REG16(0x0011EF34UL));
    REG16(0x0011F37CUL) = REG16(0x0011EF34UL);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2410FE. Message H'04/H'0E sent and then, on the next pass, the estimate
 * forgotten and the caller's step counter moved on. Both halves wait for the
 * link to be quiet. */
/* NOT PLACED. H'2410FE is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_ask_time(u8 *step)
{
    if (REG8(0x0011F37AUL) == 0x00) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;

        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x0E;
        link_send_start();
        REG8(0x0011F37AUL) = (u8)(REG8(0x0011F37AUL) + 1);
        return;
    }

    if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
    if (REG8(0x0011EEC0UL) != 0) return;
    if (REG8(0x0011EED8UL) != 0) return;
    if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
    if (REG8(0x0011EEC0UL) != 0) return;
    if (REG8(0x0011EED8UL) != 0) return;

    module_minutes_left(0x00);
    REG8(0x0011F37AUL) = 0x00;
    *step = (u8)(*step + 1);
}

/* ---- the colour picture ------------------------------------------------
 * The module's pattern data at H'100C87 is one flat bitmap per colour,
 * H'0FFFFC bytes across by H'0FFFFD rows, and H'22E77A draws the one
 * belonging to a colour as a one-bit-per-pixel stencil.
 */

/* NOT PLACED, and nothing in this build calls it. V2's H'23726A walks
 * [index] records forward from H'100C87 and reads the four words at the
 * head of the one it lands on, handing back the address just past them.
 * Every word is big-endian and put together a byte at a time.
 *
 * V2's data is a run of such records; V1's is the flat array above, and its
 * module_colour_bitmap multiplies the two sizes by the index instead of
 * walking anything. */
const u8 *module_colour_record(u16 *w, u16 *h, u16 *px, u16 *py, u8 index)
{
    const u8 *p = (const u8 *)0x00100C87UL;
    u16 offset = 0;
    u16 i;

    for (i = 0; (u16)index > i; i++) {
        const u16 a = (u16)(((u16)p[0] << 8) | (u16)p[1]);
        const u16 b = (u16)(((u16)p[2] << 8) | (u16)p[3]);

        offset = (u16)(offset + (u16)((u16)(b * a) + 8));
        p = (const u8 *)(0x00100C87UL + (u32)offset);
    }

    *w  = (u16)(((u16)p[0] << 8) | (u16)p[1]);
    *h  = (u16)(((u16)p[2] << 8) | (u16)p[3]);
    *px = (u16)(((u16)p[4] << 8) | (u16)p[5]);
    *py = (u16)(((u16)p[6] << 8) | (u16)p[7]);
    return p + 8;
}

/* H'22E77A. The colour's outline drawn over the panel. The panel is fetched
 * back from the third store first, so what was there is rubbed out, and then
 * the bytes are walked bit by bit -- most significant first -- with a pixel
 * put down wherever a bit is set.
 *
 * The bitmap is a FLAT array at H'100C87: H'0FFFFC bytes across by
 * H'0FFFFD rows, one of those for every colour, so the index multiplies
 * the two. V2 reads the shape out of a record of its own and offsets the
 * drawing by the record's two words; V1 has no such record and no such
 * offset -- where it goes is H'88 less four times the hoop's x and H'8B
 * less half its y, and nothing else.
 *
 * An offset past H'FFFF sets bit H'2000 of H'110C8A and skips the byte.
 * That is the only guard. */
void module_colour_bitmap(u8 index)
{
    const u16 w  = (u16)REG8(0x000FFFFCUL);
    const u16 h  = (u16)REG8(0x000FFFFDUL);
    const u16 vx = (u16)((short)(u16)((u16)w << 3) / (short)2);
    const u16 vy = (u16)(h / 2);
    const u16 x0 = (u16)(0x0088 - vx);
    const u16 y0 = (u16)(0x008B - vy);
    const u32 base = (u32)w * (u32)h * (u32)index;
    u16 row, col;

    REG16(0x0011EF2CUL) = 0x0000;
    REG16(0x0011EF2EUL) = 0x0000;

    region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                0x000ED600UL, LCD_FRAME_A);

    for (row = 0; row < h; row++) {
        u16 xbit = 0;

        for (col = 0; col < w; col++) {
            const u32 off = base + (u32)w * (u32)row + (u32)col;
            u8 bits, mask;
            u16 k;

            if (off > 0x0000FFFFUL) {
                REG16(0x00110C8AUL) |= 0x2000;
                continue;
            }

            bits = REG8(0x00100C87UL + off);
            mask = 0x80;
            for (k = 0; k < 8; k++) {
                if ((u8)(mask & bits) == mask)
                    plot_pixel((u16)(x0 + xbit), (u16)(y0 + row),
                               LCD_FRAME_A, 0x03);
                mask = (u8)(mask >> 1);
                xbit++;
            }
        }
    }
}

/* H'22E2BA. The same two numbers as H'22CBCC, with the colour's picture
 * drawn under them and the cursor forgotten. The limit here is H'3C rather
 * than H'1B, and the numbers are only drawn when H'110CC3 says so -- but the
 * picture is drawn either way, once, whichever of the two halves gets to it
 * first. */
void label_colours_picture(void)
{
    char buf[4];
    u8 drawn = 0;

    /* H'22E2C8. H'1B is the limit here; V2's is H'3C. */
    if (REG8(0x00110CBDUL) > 0x1B) {
        REG16(0x00110C8AUL) |= 0x0400;
        return;
    }

    REG16(0x0011EF2CUL) = 0x0000;
    REG16(0x0011EF2EUL) = 0x0000;

    if (REG8(0x00110CBDUL) < REG8(0x00110CC1UL)) {
        int_to_decimal((short)(u16)(REG8(0x00110CBDUL) + 1), buf);
        buf[2] = 0x00;
        if (REG8(0x00110CC3UL) != 0) text_top_CB(buf);
        module_colour_bitmap(REG8(0x00110CBDUL));
        drawn = 0x01;
    }

    if (REG8(0x00110CC1UL) != 0) {
        int_to_decimal((short)(u16)REG8(0x00110CC1UL), buf);
        buf[2] = 0x00;
        if (REG8(0x00110CC3UL) != 0) text_top_102(buf);
        if (drawn == 0) module_colour_bitmap(REG8(0x00110CBDUL));
    }
}

/* ---- the module panel's numbers ----------------------------------------
 * Three routines that put numbers on the embroidery panel. All of them
 * build their string in the RAM buffer at H'11EEF4 and spell the units out
 * into H'11EEB2 a byte at a time.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* UNREACHABLE in this build, and kept only as transcription.
 *
 * V2 calls this once, from the end of module_size_labels (H'230A38). The
 * two builds' module_size_labels agree call for call eighteen deep --
 * H'2006EC/H'20070C, H'2006E0/H'200700, two H'20044C/H'20046C, H'200510/
 * H'200530, the same five again, two H'2006A8/H'2006C8, then
 * int_to_decimal, str_append and a draw, twice over -- and then V2 makes a
 * nineteenth call that V1 does not. So nothing in this build reaches here.
 *
 * It is also wrong as written: the limit it takes off, H'114D74, is an
 * address V1's image never names (four sightings in V2's, none in V1's).
 *
 * That call was state 7 of module_state_machine's last fault. V1 leaves
 * the string module_size_labels built at H'11EEF4 alone -- "0m" and the
 * rest -- where the rebuild overwrote it with a stitch count and put a
 * terminator at H'11EEF9.
 *
 * Left in place rather than deleted, as module_fetch_step is: the argument
 * is that V1 cannot reach it, which is weaker than the one that removed
 * module_flash_step, where V1 referenced none of the addresses it wrote.
 * It has no cases.
 */
/* H'230CA4. How many stitches, drawn at one of two places depending on
 * H'110CC2, with a run of dots under it. The number is the pattern's own
 * count plus H'1B for every whole turn in the sixth byte of its record, and
 * when bit 1 of H'110C8F is set the count past H'114D74 is taken off and the
 * longer run of dots drawn instead.
 *
 * A record of kind three has no number at all. */
void module_count_label(void)
{
    u8 n, over = 0x00;
    u8 where;

    if (REG8(PAT_B(0x03)) == 0x03) return;

    REG8(0x0011EEF9UL) = 0x00;

    n = (u8)(REG8(PAT_B(0x00))
             + (u8)(u16)((u16)REG8(PAT_B(0x05)) * 0x1B));

    if (REG8(0x00110C8FUL) & 0x02) {
        if (REG8(PAT_B(0x03)) != 0x01) {
            const u8 limit = REG8(0x00114D74UL);

            if (n > limit) { n = (u8)(n - limit); over = 0x01; }
        }
    }

    int_to_decimal((short)(u16)n, (char *)0x0011EEF4UL);

    where = REG8(0x00110CC2UL);

    if (where >= 0x08 && where <= 0x09) {
        text_draw((const char *)0x0011EEF4UL, 0x000F, 0x0098, 0x001E, 0x00A0,
                  0x0001, 0x02, (const u8 *)0x00114E04UL);
        if (over == 0x01) module_dots_large(0x0002, 0x0098);
        else              module_dots_small(0x0008, 0x0098);
        return;
    }

    if (where >= 0x04 && where <= 0x05) {
        text_draw((const char *)0x0011EEF4UL, 0x000F, 0x004A, 0x001E, 0x0052,
                  0x0001, 0x02, (const u8 *)0x00114E04UL);
        if (over == 0x01) module_dots_large(0x0002, 0x004A);
        else              module_dots_small(0x0008, 0x004A);
    }
}

/* H'228A6C. How wide and how tall, in millimetres, in the first two
 * left-hand labels. The two numbers arrive in stitches and are scaled by the
 * first two bytes of the stitch record: twice the count times the byte, over
 * a hundred, in floating point and in that order. */
void module_size_labels(short across, short down)
{
    const int w = (int)((float)(long)across * 2.0f
                        * (float)(u32)REG8(PAT_A(0x00)) / 100.0f);
    const int h = (int)((float)(long)down * 2.0f
                        * (float)(u32)REG8(PAT_A(0x01)) / 100.0f);

    int_to_decimal((short)w, (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x6D;   /* 'm' */
    REG8(0x0011EEB3UL) = 0x6D;   /* 'm' */
    REG8(0x0011EEB4UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    text_left_D9((const char *)0x0011EEF4UL);

    int_to_decimal((short)h, (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x6D;
    REG8(0x0011EEB3UL) = 0x6D;
    REG8(0x0011EEB4UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    text_left_BC((const char *)0x0011EEF4UL);

    /* H'228B(end). V1's module_size_labels stops here. Its eighteen
     * calls pair one for one with V2's; V2 has a nineteenth, BSR
     * H'230CA4 at H'230A38, and V1 has nothing in its place. */
}

/* V3 has a routine at H'22A2DA that draws how far through as a percentage
 * with a "%" after it, low on the right. It is called from six places in V3
 * -- H'230086, H'2300F0, H'235EA8, H'246CE8, H'247FE4 and H'24821A -- and
 * this build has the call at none of them, so it is not here either.
 *
 * The map put it on H'213896, which is box5_draw: the two are next to each
 * other in V3 and only one of them survived.
 */


/* H'231084. The check before a pattern is sewn: the module is asked for its
 * hoop, and the answer compared against the three stitch-record bytes it was
 * last asked about. Nothing happens at all unless the pattern's attribute
 * bit says it needs one.
 *
 * H'11EF4F walks the four steps -- ask, wait, take the answer, done -- and
 * H'0FFFE1 is the once-only reset that starts it. Step nought short-circuits
 * the lot when the three bytes have not moved since last time.
 *
 * The blinking box is driven from here too: on while the link is busy, off
 * once the answer is in, and never in state seven.
 */
void module_hoop_check(u8 *step)
{
    u8 n;

    if (pattern_attr_bit3() == 0) { *step = (u8)(*step + 1); return; }

    if (REG8(0x000FFFE1UL) == 0) {
        REG8(0x0011EF26UL) = 0x00;
        REG8(0x0011EF27UL) = 0x00;
        REG8(0x0011EF28UL) = 0x00;
        REG8(0x0011EF4FUL) = 0x00;
        REG8(0x000FFFE1UL) = 0x01;
    }

    n = REG8(0x0011EF4FUL);

    if (n == 0x00 || n == 0x01) {
        if (n == 0x00) {
            if (REG8(PAT_A(0x00)) == REG8(0x0011EF26UL) &&
                REG8(PAT_A(0x01)) == REG8(0x0011EF27UL) &&
                REG8(PAT_A(0x06)) == REG8(0x0011EF28UL)) {
                *step = (u8)(*step + 1);
                return;
            }
            REG8(0x0011EF4FUL) = (u8)(REG8(0x0011EF4FUL) + 1);
        }

        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;

        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x05;
        link_send_start();
        REG8(0x0011EF4FUL) = (u8)(REG8(0x0011EF4FUL) + 1);
        return;
    }

    /* H'2311B0. The last step, not the third of five: it puts H'11EF4F back
     * to nought and moves the caller's step on itself. V2 answers two with
     * another increment and then has a step three that compares the hoop
     * against H'0FFFF1 and claims the link, and a fourth that waits for
     * H'114D71 to come free; neither is in this build. */
    if (n == 0x02) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            if (REG8(0x00110CC2UL) != 0x07) module_panel_blink(0x01);
            return;
        }

        REG8(0x0011EF4FUL) = 0x00;
        REG8(0x0011EF26UL) = REG8(PAT_A(0x00));
        REG8(0x0011EF27UL) = REG8(PAT_A(0x01));
        REG8(0x0011EF28UL) = REG8(PAT_A(0x06));
        *step = (u8)(*step + 1);
        REG8(0x00110CC1UL) = REG8(0x000FFFF2UL);

        if (REG8(0x000FFFC1UL) != REG8(0x00110CC1UL)) {
            REG8(0x000FFFC1UL) = REG8(0x00110CC1UL);
            REG8(0x00110CC4UL) = 0xFF;
        }

        if (REG8(0x00110CC2UL) != 0x07) module_panel_blink(0x00);
    }
}

/* H'21D1C4. The screen the panel is asking for, when it is one of the
 * eighteen the dispatcher deals with itself.
 *
 * Four things stop it before it starts: a screen change already under way
 * (H'11588B), one already settled on (H'11A661), the machine running with
 * bit 7 of H'FFFEC4, and -- when bit 0 says the embroidery module is there
 * -- the module not being ready. Then H'21A542 says whether the screen
 * being asked for may be gone to at all, and what it is; and the module's
 * own key handler gets it either way.
 *
 * Only H'70 to H'81 are handled here, and seven of those eighteen do
 * nothing. Two of the bodies run into the next one when the configuration
 * block matches neither of the two machines they know about, which is in
 * the original and is kept.
 */
void screen_request(void)
{
    u16 want = 0;

    /* H'21D1CA. Two things stop it, not V2's four: V2 also turns back on a
     * screen change already under way, H'11588B, and one already settled
     * on, H'11A661. */
    if (REG8(0x00FFFEC4UL) & 0x80) return;
    if ((REG8(0x00FFFEC4UL) & 0x01) && module_ready() == 0) return;

    if (screen_leave_check(&want, 0x00) != 0x03) return;
    module_key((u8)want);

    /* H'21D202. H'75 to H'86 -- KEY_BUTTONHOLE to KEY_SMART, the panel
     * codes being V2's plus five. V2 bounds H'70 to H'81. */
    if ((u16)(want + 0xFF8B) > 0x0011) return;

    switch (want) {
    /* The two menu keys: on the sewing screens they only mark what the
     * screen should show next time it is laid out; anywhere else they go
     * to the sewing screen with the first item of that category picked. */
    case KEY_BUTTONHOLE:
    case KEY_STITCH_SEL: {
        /* THREE and TWO, not V2's four and three: this is the one-lower
         * numbering the whole build uses, and the port had carried V2's
         * pair here. H'21D2E8 and H'21D310 are the H'75 arm's two H'03s,
         * H'21D28E and H'21D2B6 the H'76 arm's two H'02s. Both arms use
         * the same number twice, once for the item search and once for
         * H'11AED4, so the error showed in either place. */
        const u8 category = (u8)((want == KEY_BUTTONHOLE) ? 0x03 : 0x02);

        if (touch_allowed(want) == 0) return;
        if (REG8(0x00115883UL) == 0x02 || REG8(0x00115883UL) == 0x07) {
            REG8(0x0011588AUL) = 0x01;
            REG8(0x0011AED4UL) = category;
        } else {
            REG16(0x0011A6C0UL) = first_item_of_category(category, MENU_LIST);
            screen_switch(0x02, 0x01, 0x00);
        }
        return;
    }

    case KEY_FANCY:
        if (CONFIG_BLOCK == CONFIG_ALT_POINTER) {
            if (REG8(0x00115883UL) != 0x05) screen_switch(0x05, 0x01, 0x00);
            return;
        }
        if (CONFIG_BLOCK == CONFIG_NO_MODULE) {
            if (REG8(0x00115883UL) != 0x06) screen_switch(0x06, 0x01, 0x00);
            return;
        }
        /* falls through -- a machine that is neither gets H'74's body */

    /* H'21D366. Eleven instructions: the module screen, with nothing
     * looked at first. V2 reads H'11588E here and, when it is set, backs
     * out of the screen it is on and hands H'12 over instead; V1 has no
     * such test. V1 writes H'11588E in two places only, H'21C9D8 and
     * H'21C9F6, and both write a flag rather than a screen number, so
     * there is nothing here for screen_back_out to have been given. */
    case KEY_MODULE:
        screen_switch(0x12, 0x01, 0x00);
        return;

    case KEY_HELP:
        REG16(0x0011A6CCUL) = REG16(0x0011A6C0UL);
        REG8(0x0011A660UL) = REG8(0x00115883UL);
        screen_switch(0x0E, 0x01, 0x00);
        return;

    case KEY_A:
        if (CONFIG_BLOCK == CONFIG_ALT_POINTER) {
            if (REG8(0x00115883UL) != 0x25) screen_switch(0x25, 0x01, 0x00);
            return;
        }
        if (CONFIG_BLOCK == CONFIG_NO_MODULE) {
            if (REG8(0x00115883UL) != 0x26) screen_switch(0x26, 0x01, 0x00);
            return;
        }
        /* falls through -- and so does this one, into H'79 */

    case KEY_SETUP: {
        const u8 s = REG8(0x00115883UL);

        /* H'21D426 begins with the screen number: there is no H'110D04
         * gate in front of it, so V1 goes to the settings screen while the
         * machine is sewing and V2 does not. The port had V2's. */
        if (s == 0x01) return;
        if (s >= 0x27) {
            if (s != 0x2D && s != 0x30) {
                if (s < 0x32) return;
                if (s == 0x44) return;
            }
        }
        screen_remember(0x03);
        screen_switch(0x27, 0x01, 0x00);
        REG16(0x0011A6CEUL) = REG16(0x0011A6C0UL);
        return;
    }

    case KEY_FRAME:
        screen_switch(0x32, 0x01, 0x00);
        return;

    case KEY_CLR:
        /* H'21D516 -- pattern_state_reset, not pattern_reset_current, whose
         * V1 address is still open. */
        if (REG8(0x00115883UL) != 0x44) pattern_state_reset();
        return;

    case KEY_ECO:
        if (REG8(0x00FFFEF7UL) & 0x80) foot_demand_restore();
        else                           foot_demand_hold();
        return;

    /* The pattern parked by H'21DC12, asked for back.
     *
     * H'21D4A4 is TWELVE instructions: one test on H'11AEE1 and then the
     * three stores. The port had three more gates, all of them V2's -- bit
     * 0 of H'FFFEC4 in front of everything, H'11588E against H'11AEE0
     * beside the H'11AEE1 test, and bit 7 of H'110D04 before the stores.
     * V1 asks none of them: a download, a dialog that is not the one that
     * parked the pattern, and a machine in the middle of sewing all get
     * the pattern back. */
    case KEY_SMART:
        if (REG8(0x0011AEE1UL) != 0) {
            screen_state_park();
            return;
        }
        REG8(0x0011AEE2UL) = 0x01;
        REG16(0x00FFFEE0UL) = REG16(0x0011AED6UL);
        REG8(0x00FFFEFDUL) = REG8(0x0011AED9UL);
        return;

    default:                       /* H'75, H'76, H'7A to H'7C, H'7F, H'80 */
        return;
    }
}

/* H'236A74. The module's own version text, drawn from the block at
 * H'100C80 that the link fills in. */
void module_version_text_draw(void)
{
    version_text_draw((const char *)0x00100C80UL);
}

/* H'2280D6. Screen H'21's press: nothing but the way out.
 *
 * The first call draws the version; after that the only thing the screen
 * answers to is the panel asking for H'77, which takes it to H'1F.
 */
u8 module_version_press(u8 fresh)
{
    u16 out = 0;

    if (fresh != 0) module_version_text_draw();

    if (screen_leave_check(&out, 0x00) != 0x03) return 0x00;
    if (out == KEY_CLR) screen_switch(0x1F, 0x01, 0x00);

    return 0x00;
}

/* ---- the module's own busy test ---------------------------------------
 * H'23406A and what it leans on. H'110CC2 says which of twelve things the
 * module is in the middle of, and each of the twelve has its own list of
 * bytes that mean "not yet".
 */

/* H'23630C. The link brought up, once and once only: H'110CD2 remembers
 * that it has been. A machine that is downloading -- bit 0 of H'FFFEC4 --
 * is left alone, and so is one that has been here before. */
void module_link_wake(void)
{
    u8 n;

    if (REG8(0x00110CD2UL) != 0) return;
    REG8(0x00110CD2UL) = 0x01;

    if (REG8(0x00FFFEC4UL) & 0x01) return;

    for (n = 0; n < 3; n++) {
        sci0_module_init();
        link_delay(0x0032);
    }

    REG8(0x0011EEC3UL) = 0x04;
    REG8(0x0011EEC4UL) = 0x06;
    link_send_start();
}

/* H'217966, H'217A3A, H'217AAA and H'217B1A. Four little lamps in a row at
 * y H'22 to H'24, one for each of four bits of the module's switch byte.
 *
 * The first has two squares and lights whichever of them the bit picks; the
 * other three have one square each, filled with colour three when the bit
 * is up and blacked out when it is down.
 */
static void module_lamp_box(u16 x, u8 colour)
{
    draw_rect(x, 0x0022, (u16)(x + 0x0002), 0x0024, LCD_FRAME_A, colour, 0x01);
}

void module_lamp_pair(u8 on)
{
    if (on != 0) {
        module_lamp_box(0x000D, 0x00);
        module_lamp_box(0x001A, 0x03);
    } else {
        module_lamp_box(0x000D, 0x03);
        module_lamp_box(0x001A, 0x00);
    }
}

void module_lamp_b(u8 on)
{
    module_lamp_box(0x0042, (u8)(on != 0 ? 0x03 : 0x00));
}

void module_lamp_c(u8 on)
{
    module_lamp_box(0x0070, (u8)(on != 0 ? 0x03 : 0x00));
}

void module_lamp_d(u8 on)
{
    module_lamp_box(0x009C, (u8)(on != 0 ? 0x03 : 0x00));
}

/* H'2363D8. The module asked what its switches are set to, and the four
 * lamps drawn from the answer.
 *
 * H'110CD3 alternates: one visit turns the reporting on -- message H'03,
 * and five seconds given for the answer -- and the next turns it off again
 * with message H'0E. Either way the lamps are drawn from H'110C8F as it
 * stands, which on the first visit is what the five seconds fetched.
 */
void module_switches_show(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    /* H'2363F8. Both arms send message H'03 and differ only in the sub-code
     * -- H'14 to turn them off and H'10 to turn them on. V2's first arm
     * sends message H'0E with bit 0 of H'11EEC4 up instead, and its second
     * waits H'1388 afterwards; neither is here. */
    if (REG8(0x00110CD3UL) != 0) {
        REG8(0x00110CD3UL) = 0x00;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x14;
        link_send_start();
    } else {
        REG8(0x00110CD3UL) = 0x01;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x10;
        link_send_start();
    }

    module_lamp_pair((u8)((REG8(0x00110C8FUL) & 0x01) == 0x01 ? 0x01 : 0x00));
    module_lamp_b((u8)((REG8(0x00110C8FUL) & 0x10) == 0x10 ? 0x01 : 0x00));
    module_lamp_c((u8)((REG8(0x00110C8FUL) & 0x04) == 0x04 ? 0x01 : 0x00));
    module_lamp_d((u8)((REG8(0x00110C8FUL) & 0x08) == 0x08 ? 0x01 : 0x00));
}

/* H'23406A. Whether the module is still busy with what H'110CC2 says it is
 * doing. Twelve states through a jump table, each its own list of "not
 * yet"; anything past the twelfth is not busy.
 *
 * Three of the states clear a byte or two on the way past and one of them
 * -- the state that shows the switches -- does a piece of work of its own,
 * which is why this is not the pure question it looks like.
 */
u8 module_busy(void)
{
    u8 busy = 0x00;

    if (REG8(0x00110CC2UL) > 0x0B) return 0x00;

    switch (REG8(0x00110CC2UL)) {
    case 0x00:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        break;

    case 0x01:
        if (REG8(0x00110C8EUL) & 0x20)       busy = 0x01;
        if (!(REG8(0x00110C8FUL) & 0x80))    busy = 0x01;
        REG8(0x00110CBFUL) = 0x00;
        REG8(0x00110CC0UL) = 0x00;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x0011EF36UL) = 0x00;
        break;

    /* H'23410A and H'234138. The byte V2 reads here as H'114D71 is V1's
     * H'110CDB -- the link's owner latch, which V1 writes directly at
     * seven sites and reads at three instead of going through a
     * link_claim. H'234116 and H'234144 are two of the three. */
    case 0x02:
    case 0x03:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00110CDBUL) != 0)   busy = 0x01;
        if (REG8(0x00110CBBUL) != 0)   busy = 0x01;
        if (REG8(0x00110CB2UL) != 0)   busy = 0x01;
        break;

    case 0x04:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        REG8(0x00110CCBUL) = 0x00;
        REG8(0x00110CCAUL) = 0x00;
        if (REG8(0x00110CA8UL) != 0)   busy = 0x01;
        if (REG8(0x00110C8DUL) & 0x01) busy = 0x01;
        if (REG8(0x00110C8DUL) & 0x02) busy = 0x01;
        /* H'23419C reads H'110CBA, not the owner latch: the byte V2's
         * link_claim leaves the refused owner in. Cases H'08 and H'09 read
         * the same one. */
        if (REG8(0x00110CBAUL) != 0)   busy = 0x01;
        if (REG8(0x00FFFEC6UL) == 0 && module_link_quiet() == 0) busy = 0x01;
        /* V3 also asks whether H'110C98 has reached H'0A. This build does
         * not, and screen four is the panel, so the check would hold the
         * whole of it busy. */
        break;

    /* H'2341E8. H'110CBA again. */
    case 0x05:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        REG8(0x00110CCBUL) = 0x00;
        REG8(0x00110CCAUL) = 0x00;
        if (REG8(0x00110CBAUL) != 0)   busy = 0x01;
        break;

    /* H'234210. Three things, and H'110CCB is not one of them: bit 5,
     * H'110CCA down, H'110CB3. The owner test the port had here is V2's. */
    case 0x06:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        REG8(0x00110CCAUL) = 0x00;
        if (REG8(0x00110CB3UL) != 0)   busy = 0x01;
        break;

    /* H'234232. Three tests. V2's H'2445E0 asks H'104078 and H'114D71 as
     * well, and both of those are V2's own step machines. */
    case 0x07:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00110CA8UL) != 0)   busy = 0x01;
        if (module_link_quiet() == 0)  busy = 0x01;
        break;

    /* H'234280 and H'234298. Two tests each, and the same two. V2 asks six
     * and five -- H'114D0E bit 5, H'114D71, H'104078, H'11A349, H'114D30
     * and the word H'11A346 -- and the port kept all of them. Four of the
     * six are the two step machines V1 has not got (H'104078 is
     * module_sew_step's counter, H'11A349 module_run_fetch's, H'11A346 and
     * H'114D30 go with them), so this was asking whether a machine that
     * does not exist had finished, off bytes nothing in this build writes.
     *
     * This is also what proves H'11A349 is absent rather than untranslated:
     * module_busy exists in both builds, and where V2 reads the counter V1
     * reads nothing at all. */
    case 0x08:
    case 0x09:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00110CBAUL) != 0)   busy = 0x01;
        break;

    /* H'2342B0. One test. V2's H'2446B4 also asks H'114D66 and draws the
     * switches when it is up; V1 reads neither that byte nor anything else
     * here, and the state H'0B arm below is the same one test again. */
    case 0x0A:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        break;

    default:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        break;
    }

    return (u8)(busy != 0 ? 0x01 : 0x00);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller was module_settings_screen's
 * way out, and H'227F0A shows that V1 leaves unconditionally. Its
 * address is V2's, above the end of V1's code at H'23C940.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'247CF4. Whether the module screen may be left: anything but H'0D is
 * free to go, and H'0D only while the switches are not being reported. */
/* NOT PLACED. H'247CF4 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_screen_free(void)
{
    if (REG8(0x00FFFEC5UL) != 0x0D) return 0x01;
    if (REG8(0x00110CD3UL) == 0)    return 0x01;
    return 0x00;
}

/* H'236A88. The module told to stop reporting its switches. */
void module_switches_stop(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    REG8(0x00110CD3UL) = 0x00;
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4EUL) = 0x14;
    link_send_start();
}

/* H'236486 and H'236588 are module_switches_ask below, not this: the two
 * are the same routine with one number changed, both written out in full in
 * the ROM, and both reproduced. The module's switch settings fetched and
 * shown twice over -- the four lamps drawn from what H'110C8F holds now,
 * then the module asked to report (message H'12 for the first, H'13 for the
 * second), the link waited out, and the four lamps drawn again from the
 * answer.
 *
 * NO V1 ADDRESS for the four lamps on their own: inlined. The ROM writes
 * them out at H'2364A0 and again at H'23652C inside the first of the two,
 * and twice more inside the second. Neither place is a call target.
 *
 * Neither of the two can be run to the end in the harness: the wait after
 * link_send_start is `while the link is busy, rom_host_service', and the
 * boot ROM's host service never comes back with nothing on the other end.
 */
static void module_lamps_from_byte(void)
{
    module_lamp_pair((u8)((REG8(0x00110C8FUL) & 0x01) == 0x01 ? 0x01 : 0x00));
    module_lamp_b((u8)((REG8(0x00110C8FUL) & 0x10) == 0x10 ? 0x01 : 0x00));
    module_lamp_c((u8)((REG8(0x00110C8FUL) & 0x04) == 0x04 ? 0x01 : 0x00));
    module_lamp_d((u8)((REG8(0x00110C8FUL) & 0x08) == 0x08 ? 0x01 : 0x00));
}

static void module_switches_ask(u8 message)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    REG8(0x00110CD3UL) = 0x00;
    module_lamps_from_byte();

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4EUL) = message;
    link_send_start();

    while ((REG8(0x00110C8EUL) & 0x21) != 0 ||
           REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
        rom_host_service();
    }

    module_lamps_from_byte();
}

void module_switches_ask_12(void) { module_switches_ask(0x12); }
void module_switches_ask_13(void) { module_switches_ask(0x13); }

/* H'23668A. The switch reporting turned off, or -- when it was off already
 * -- the module told to stop and the link waited out. */
void module_switches_toggle(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    if (REG8(0x00110CD3UL) != 0) {
        REG8(0x00110CD3UL) = 0x00;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x14;
        link_send_start();
        return;
    }

    REG8(0x0011EEC3UL) = 0x04;
    REG8(0x0011EEC4UL) = 0x0D;
    link_send_start();

    while ((REG8(0x00110C8EUL) & 0x22) != 0 ||
           REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
        rom_host_service();
    }
}

/* ONCE A MESSAGE HAS GONE OUT, NO CASE GETS ANY FURTHER. link_send_start
 * puts H'01 in H'11EEC0 and only the SCI receive handler puts it back, so
 * the link_wait_idle after the first send spends its hundred passes and
 * answers nought whatever else is true. Everything past that point in the
 * four routines below -- about three hundred bytes between them -- is
 * verified by reading the original and by nothing else. The alternative
 * would be a harness that answers the link, which is a simulator feature
 * rather than a case.
 */
/* H'2366F8. The hoop sent home: the offsets forgotten, the module told to
 * take the frame off and then to find its own zero, with a second of grace
 * after each. Answers 1 only if the link stayed quiet the whole way. */
u8 module_hoop_home(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return 0x00;

    if (REG8(0x00110CD3UL) != 0) {
        REG8(0x00110CD3UL) = 0x00;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x14;
        link_send_start();
        if (link_wait_idle() == 0) return 0x00;
    }

    REG8(0x00100C6AUL) = 0x00;
    REG8(0x00100C6BUL) = 0x00;
    REG8(0x0011EEC3UL) = 0x0D;
    REG8(0x0011EEC4UL) = 0x00;
    link_send_start();
    if (link_wait_idle() == 0) return 0x00;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C46UL) = 0x01;
    link_send_start();
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return 0x00;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = 0x09;
    /* H'2367A2 is SUB.B R6L,R6L and H'2367A4 stores it: the byte goes to
     * NOUGHT, not down by a bit. V2's H'11F0A0 is cleared of bit 3 there
     * and the port kept that, which leaves the byte holding whatever the
     * message before it put in -- and link_send_start asks whether this
     * byte is zero on message H'0D, so the difference reaches the panel's
     * busy bits on the next send. */
    REG8(0x0011EEC4UL) = 0x00;
    link_send_start();
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return 0x00;

    return 0x01;
}

/* H'2369EC. Leaving the hoop screen: the module's state put back to nothing,
 * the frame's two words for the current hoop zeroed, and the module told
 * about it. */
void module_hoop_leave(void)
{
    REG8(0x00110CC2UL) = 0x00;
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x0D;
    REG8(0x0011EEC4UL) = 0x01;
    link_send_start();
    link_delay(0x07D0);
    if (link_wait_idle() == 0) return;

    /* H'236A2A. Two BYTES at a stride of H'0C from H'115907, not two words
     * at a stride of sixteen from H'119F72: H'119F72 and H'119F74 are V2's,
     * and the slot number is multiplied, not shifted. */
    REG8(0x00115907UL + (u32)(long)(short)(u16)
         (0x0C * (u16)REG8(0x00115C6EUL))) = 0x00;
    REG8(0x00115908UL + (u32)(long)(short)(u16)
         (0x0C * (u16)REG8(0x00115C6EUL))) = 0x00;

    REG8(0x0011EEC3UL) = 0x02;
    link_send_start();
    (void)link_wait_idle();
}

/* H'2367C6. The eighth direction, which does not fit the row above: both
 * offsets down at once. */
void module_hoop_up_left(void)
{
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = 0x08;
    REG8(0x0011EEC4UL) = 0x0C;
    link_send_start();

    REG8(0x00100C6AUL) = (u8)(REG8(0x00100C6AUL) - 1);
    REG8(0x00100C6BUL) = (u8)(REG8(0x00100C6BUL) - 1);
    hoop_offsets_draw();
}

/* H'236AB8. The hoop taken back to its own zero, in three steps with a
 * picture drawn for each: the offsets forgotten and the frame taken off,
 * the frame put back, and the module sent home.
 *
 * The address was H'246E5C, which is V2's. hoop_nudge_screen's own jump
 * table settles it: H'227E80 is box one and calls H'236AB8, with H'2367C6
 * and the six beside it on boxes two to nine. */
void module_hoop_reset(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    REG8(0x00100C6AUL) = 0x00;
    REG8(0x00100C6BUL) = 0x00;
    REG8(0x0011EEC3UL) = 0x0D;
    REG8(0x0011EEC4UL) = 0x00;
    link_send_start();
    module_step_picture(0x01, 0x01);
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C46UL) = 0x01;
    link_send_start();
    module_step_picture(0x02, 0x01);
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = 0x09;
    REG8(0x0011EEC4UL) = 0x0C;
    link_send_start();
    module_step_picture(0x03, 0x01);
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return;

    hoop_offsets_draw();
}

/* H'227DDC. Screen H'4A's press: the hoop moved by hand.
 *
 * TEN boxes -- the reset, the eight directions, and ONE way out -- and the
 * module asked whether it is busy before any of them is acted on. H'11EEBA
 * remembers what the module was doing so that leaving can put it back.
 *
 * The way out is box H'0A: it leaves the hoop, puts H'110CC2 back and goes
 * to screen H'27. V2 has an eleventh box, goes to H'4A either way and pops
 * the screen stack both times. */
u8 hoop_nudge_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000A, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (REG8(0x00110CC2UL) != 0x0B) REG8(0x0011EEBAUL) = REG8(0x00110CC2UL);
    REG8(0x00110CC2UL) = 0x0B;

    if (module_busy() != 0) return 0x00;
    if ((u16)(value - 1) > 0x0009) return 0x00;

    switch (value) {
    case 0x0001: module_hoop_reset();      break;
    case 0x0002: module_hoop_up_left();    break;
    case 0x0003: module_hoop_up();         break;
    case 0x0004: module_hoop_up_right();   break;
    case 0x0005: module_hoop_left();       break;
    case 0x0006: module_hoop_right();      break;
    case 0x0007: module_hoop_down_left();  break;
    case 0x0008: module_hoop_down();       break;
    case 0x0009: module_hoop_down_right(); break;

    case 0x000A:
        module_hoop_leave();
        REG8(0x00110CC2UL) = REG8(0x0011EEBAUL);
        screen_switch(0x27, 0x01, 0x00);
        break;

    default:
        break;
    }

    return 0x00;
}

/* H'227EF8. Screen H'1F's press: the module's own settings.
 *
 * The way out is asked for first, and taking it depends on whether the
 * switches are being reported -- if they are, the press only turns the
 * reporting off. Five boxes after that, and again nothing happens while the
 * module says it is busy.
 */
u8 module_settings_screen(void)
{
    u16 value = 0, index = 0;
    u16 to = 0;

    /* H'227F0A. The way out is not conditional: V1 stops the switches,
     * goes to screen H'17 and clears H'FFFEC5. The port asked
     * module_screen_free first and showed the switches when it said no --
     * both V2's, and module_screen_free's last call site. */
    if (screen_leave_check(&to, 0x00) == 0x03 && to == KEY_CLR) {
        module_switches_stop();
        screen_switch(0x17, 0x01, 0x00);
        REG8(0x00FFFEC5UL) = 0x00;
        return 0x00;
    }

    if (touch_hit(0x0001, 0x0005, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    REG8(0x00110CC2UL) = 0x0A;
    if (module_busy() != 0) return 0x00;

    if (value == 0x0001) {
        module_switches_show();
        return 0x00;
    }
    if (value == 0x0002) {
        if (module_hoop_home() == 0) return 0x00;
        screen_switch(0x20, 0x01, 0x00);
        return 0x00;
    }
    /* All four arms are now reached, and the "held" case input is what
     * made them reachable -- this said no case could, because
     * module_hoop_home answers 1 only if the link stays quiet through four
     * sends and module_switches_ask ends in a wait only an arriving frame
     * clears. Holding H'11EEC0, H'11EED8 and H'110C8E at nought is that
     * quiet link, so four cases now enter the H'02, H'03, H'04 and H'05
     * arms by setting box 1's value word and nothing else, and all four
     * agree on both sides. The H'02 one runs three and a half million
     * steps getting through the four sends.
     *
     * All four are verified by reading H'227EF8 against this instead, and
     * they agree: H'227FB8 and H'227FC6 are the two switch asks each
     * answering ONE, and H'227FD4 is screen H'21 and then the toggle, also
     * answering one. The eight other routines of the link family were read
     * the same way, and one of them -- module_hoop_home's H'2367A4 -- was
     * a real difference. */
    if (value == 0x0003) {
        module_switches_ask_12();
        return 0x01;
    }
    if (value == 0x0004) {
        module_switches_ask_13();
        return 0x01;
    }
    if (value == 0x0005) {
        screen_switch(0x21, 0x01, 0x00);
        module_switches_toggle();
        return 0x01;
    }
    return 0x00;
}

/* ---- the module's pattern list -----------------------------------------
 * Screen H'38 and the seven routines under it: a page of five-by-three
 * thumbnails to pick from, and a strip along the bottom holding the ones
 * picked, in order, ready to be sent to the module.
 *
 * The thumbnails are H'23 by H'23 one-bit bitmaps, H'AF bytes each -- five
 * bytes to a row, thirty-five rows -- kept in RAM from H'100C87 on, one per
 * pattern of the design the slot names. H'0FBE0C plus the design's own
 * number says how many there are.
 *
 * The strip is a window H'2F to H'EA across and H'9E to H'C1 down, scrolled
 * a pixel at a time by reading and writing the front buffer. H'0FFFB7 is how
 * far along it the cursor has got, H'0FFFB8 which entry the cursor is on and
 * H'0FFFF1 how many entries there are. The entries themselves are two byte
 * arrays: H'0FFFE2 the pattern numbers and H'0FFFA6 the widths, both indexed
 * from H'01.
 */
#define MOD_STRIP_X0    0x002F
#define MOD_STRIP_X1    0x00EA
#define MOD_STRIP_Y0    0x009E
#define MOD_STRIP_Y1    0x00C1
#define MOD_LINE_TOP    0x00A1
#define MOD_LINE_BASE   0x00BE
#define MOD_STRIP_SPAN  0x00BB
#define MOD_BITMAPS     0x00100C87UL
#define MOD_BITMAP_LEN  0x00AF
#define MOD_AT          REG8(0x000FFFB7UL)   /* how far along the strip */
#define MOD_POS         REG8(0x000FFFB8UL)   /* which entry the cursor is on */
#define MOD_COUNT       REG8(0x000FFFF1UL)   /* how many entries */
/* H'2309B6. The numbers table is at H'0FFFE1, not H'0FFFF2: the store is
 * MOV.B R3L,@(H'0FFFE2,ER6) with the position in ER6, and H'0FFFE2 is
 * entry one. V2's is H'0FFFF2 and the two are H'11 apart, which is exactly
 * the gap the failing cases showed. staleaddr.py cannot see this one: it
 * skips everything under H'100000 as hardware, and the H'0Fxxxx page is
 * RAM. */
#define MOD_NUMBERS     0x000FFFE1UL         /* +1 for entry one */
#define MOD_WIDTHS      0x000FFFA5UL
#define MOD_PAGE        REG8(0x00110CE2UL)   /* the first thumbnail shown */
#define MOD_SAVE        0x000ED600UL

/* How many patterns the design in the current slot has. */
static u8 module_thumb_total(void)
{
    const u32 e = (u32)(long)(short)(u16)(0x0012 * (u16)REG8(0x00115C6EUL));
    const u8  k = REG8(0x00115A4EUL + e);

    return REG8(0x000FBE0CUL + (u32)k);
}

/* H'228C84. A rectangle of the front buffer put back to black. */
void module_box_clear(u16 x0, u16 y0, u16 x1, u16 y1)
{
    draw_rect(x0, y0, x1, y1, LCD_FRAME_A, 0x00, 0x01);
}

/* H'236FA0, H'236FEC, H'237038 and H'237084. The four arrows, each with a
 * picture for lit and one for not. The first two page the thumbnails and the
 * other two walk the strip. The boxes are H'10, H'11, H'13 and H'12 in that
 * order, which is how the last two were told apart: H'237038 carries box
 * H'13 and H'237084 box H'12, not the other way about. */
void module_page_arrow_back(u8 on)
{
    if (on != 0) hitbox_blit(0x0010, LCD_FRAME_A, 0x003B0503UL);
    else         hitbox_blit(0x0010, LCD_FRAME_A, 0x003B053FUL);
}

void module_page_arrow_on(u8 on)
{
    if (on != 0) hitbox_blit(0x0011, LCD_FRAME_A, 0x003B057BUL);
    else         hitbox_blit(0x0011, LCD_FRAME_A, 0x003B05B7UL);
}

void module_list_arrow_on(u8 on)
{
    if (on != 0) hitbox_blit(0x0013, LCD_FRAME_A, ARROW_ON_ON);
    else         hitbox_blit(0x0013, LCD_FRAME_A, ARROW_ON_OFF);
}

void module_list_arrow_back(u8 on)
{
    if (on != 0) hitbox_blit(0x0012, LCD_FRAME_A, ARROW_BACK_ON);
    else         hitbox_blit(0x0012, LCD_FRAME_A, ARROW_BACK_OFF);
}

/* H'22FACE. One row of the picking grid: five cells of H'24 pixels, each
 * blacked and then given the bitmap of the pattern whose number begins at
 * [first]. [count] says how many of the five carry a pattern; the rest are
 * left black.
 *
 * The bitmap's first row is not picture: it is one set bit at the column the
 * pattern is wide. Finding it fixes two things for the rest of the cell --
 * the columns after it are not drawn, and half the distance from it to H'22
 * becomes the offset every pixel is drawn at, which is what centres a narrow
 * pattern in its cell.
 */
void module_thumb_row_draw(u8 row, u16 first, u8 count)
{
    const u32 base = MOD_BITMAPS + (u32)(u16)((u16)first * MOD_BITMAP_LEN);
    const u16 cy = (u16)((u16)(0x0027 * (u16)row) + 0x002A);
    u16 col;

    for (col = 0; col < 0x0005; col++) {
        const u16 cx = (u16)((u16)(col * 0x0027) + 0x0006);
        u16 limit = 0x0023;
        u16 shift = 0x0005;
        u8  first_bit = 0x01;
        u16 py;

        module_box_clear(cx, cy, (u16)(cx + 0x0023), (u16)(cy + 0x0023));

        if ((u16)count <= col) continue;

        for (py = 0; py < 0x0023; py++) {
            u16 bi;
            u16 px = 0;

            for (bi = 0; bi < 0x0005; bi++) {
                const u8 byte = REG8(base + (u32)(u16)(
                                    (u16)(0x0005 * py) +
                                    (u16)(col * MOD_BITMAP_LEN) + bi));
                u8  mask = 0x80;
                u16 k;

                for (k = 0; k < 0x0008; k++) {
                    if (px > limit) goto next_py;
                    if ((u8)(byte & mask) == mask) {
                        if (first_bit != 0) {
                            limit = (u16)(px - 1);
                            shift = (u16)((u16)(0x0022 - px) >> 1);
                            first_bit = 0x00;
                        } else {
                            plot_pixel((u16)((u16)(cx + px) + shift),
                                       (u16)(cy + py), LCD_FRAME_A, 0x03);
                        }
                    }
                    mask = (u8)(mask >> 1);
                    px = (u16)(px + 1);
                }
            }
        next_py:
            ;
        }
    }
}

/* H'230144. One bitmap drawn where it is asked for, read the same way.
 *
 * [wide] is what tells the preview at the top of the screen from the strip
 * along the bottom. Wide blacks the whole H'24 cell, writes the width it
 * found into H'0FFFB5 for the caller to insert with, and draws the pattern
 * centred; narrow blacks only as far as the pattern is wide and draws it
 * against the left edge.
 */
void module_thumb_draw(u16 x, u16 y, u16 wide, const u8 *bits)
{
    u16 limit = 0x0023;
    u16 shift = 0x0005;
    u8  first_bit = 0x01;
    u16 py;

    for (py = 0; py < 0x0023; py++) {
        u16 bi;
        u16 px = 0;

        for (bi = 0; bi < 0x0005; bi++) {
            const u8 byte = bits[(u16)((u16)(0x0005 * py) + bi)];
            u8  mask = 0x80;
            u16 k;

            for (k = 0; k < 0x0008; k++) {
                if (limit <= px) goto next_py;
                if ((u8)(byte & mask) == mask) {
                    if (first_bit != 0) {
                        limit = (u16)(px - 1);
                        shift = (u16)((u16)(0x0022 - px) >> 1);
                        first_bit = 0x00;
                        if (wide != 0) {
                            module_box_clear(x, (u16)(y + 0x0003),
                                             (u16)(x + 0x0023),
                                             (u16)(y + 0x0020));
                            REG8(0x000FFFB5UL) = (u8)(px - 1);
                        } else {
                            module_box_clear(x, (u16)(y + 0x0003),
                                             (u16)((u16)(px + x) - 1),
                                             (u16)(y + 0x0020));
                        }
                    } else if (wide != 0) {
                        plot_pixel((u16)((u16)(x + px) + (u16)(u8)shift),
                                   (u16)(y + py), LCD_FRAME_A, 0x03);
                    } else {
                        plot_pixel((u16)(x + px), (u16)(y + py),
                                   LCD_FRAME_A, 0x03);
                    }
                }
                mask = (u8)(mask >> 1);
                px = (u16)(px + 1);
            }
        }
    next_py:
        ;
    }
}

/* H'23056A and H'230642. The strip shifted sideways by [n] pixels, read and
 * written back a pixel at a time. [right] says which way.
 *
 * The two differ in one place only: shifting right, the first takes the left
 * edge as the constant H'2F and the second takes it as H'2F plus how far
 * along the strip the cursor has got. */
void module_strip_scroll(u8 n, u8 right)
{
    u8 x0 = (u8)MOD_STRIP_X0;
    u8 x1 = (u8)MOD_STRIP_X1;
    const u8 y0 = (u8)MOD_STRIP_Y0;
    const u8 y1 = (u8)MOD_STRIP_Y1;
    u8 at, y;

    if (right == 0) {
        for (at = (u8)(x0 + n); at <= x1; at++, x0++) {
            for (y = y0; y <= y1; y++) {
                plot_pixel(x0, y, LCD_FRAME_A,
                           read_pixel(at, y, LCD_FRAME_A));
            }
        }
    } else {
        for (at = (u8)(x1 - n); at >= x0; at--, x1--) {
            for (y = y0; y <= y1; y++) {
                plot_pixel(x1, y, LCD_FRAME_A,
                           read_pixel(at, y, LCD_FRAME_A));
            }
        }
    }
}

void module_strip_scroll_at(u8 n, u8 right)
{
    u8 x0;
    u8 x1 = (u8)MOD_STRIP_X1;
    const u8 y0 = (u8)MOD_STRIP_Y0;
    const u8 y1 = (u8)MOD_STRIP_Y1;
    u8 at, y;

    if (right == 0) {
        x0 = (u8)MOD_STRIP_X0;
        for (at = (u8)(x0 + n); at <= x1; at++, x0++) {
            for (y = y0; y <= y1; y++) {
                plot_pixel(x0, y, LCD_FRAME_A,
                           read_pixel(at, y, LCD_FRAME_A));
            }
        }
    } else {
        x0 = (u8)(MOD_AT + MOD_STRIP_X0);
        for (at = (u8)(x1 - n); at >= x0; at--, x1--) {
            for (y = y0; y <= y1; y++) {
                plot_pixel(x1, y, LCD_FRAME_A,
                           read_pixel(at, y, LCD_FRAME_A));
            }
        }
    }
}

/* H'230D98. The line under the strip that says where the next pattern will
 * go. Moving it takes it away from where it was; standing still it blinks,
 * off at H'64 of its own counter and on again at H'C8.
 *
 * [on] of nought does not draw at all: it only forgets where the line was,
 * so that the next call puts one down rather than taking one away. */
void module_cursor_line(u8 on)
{
    u16 tick;

    if (on == 0) { REG8(0x0011EF4EUL) = 0x00; return; }
    if (REG8(0x00110CCAUL) != 0) return;

    if (REG8(0x0011EF4EUL) != MOD_AT) {
        const u16 x = (u16)((u16)REG8(0x0011EF4EUL) + MOD_STRIP_X0);

        draw_line(x, MOD_LINE_TOP, x, MOD_LINE_BASE, LCD_FRAME_A, 0x00);
        REG8(0x0011EF4EUL) = MOD_AT;
        return;
    }

    tick = REG16(0x0011EF4CUL);
    if (tick == 0x0064 || tick == 0x00C8) {
        const u16 x = (u16)(u8)(MOD_AT + MOD_STRIP_X0);

        if (tick == 0x0064) {
            draw_line(x, MOD_LINE_TOP, x, MOD_LINE_BASE, LCD_FRAME_A, 0x00);
        }
        if (REG16(0x0011EF4CUL) == 0x00C8) {
            draw_line(x, MOD_LINE_TOP, x, MOD_LINE_BASE, LCD_FRAME_A, 0x03);
        }
    }

    tick = REG16(0x0011EF4CUL);
    if ((short)tick > 0x00C8) { tick = 0; REG16(0x0011EF4CUL) = 0; }
    REG16(0x0011EF4CUL) = (u16)(tick + 1);
}

/* H'230984. One pattern put into the list at the cursor. Past the end it is
 * appended; anywhere else everything above it is moved up one first. */
void module_list_insert(u8 width, u16 number)
{
    const u8 num = (u8)number;

    if (MOD_POS == MOD_COUNT) {
        REG8(MOD_WIDTHS + 0x01 + (u32)MOD_POS) = width;
        REG8(MOD_NUMBERS + 0x01 + (u32)MOD_POS) = num;
    } else {
        u8 k = MOD_COUNT;

        while (k > MOD_POS) {
            REG8(MOD_NUMBERS + 0x01 + (u32)k) = REG8(MOD_NUMBERS + (u32)k);
            REG8(MOD_WIDTHS + 0x01 + (u32)k) = REG8(MOD_WIDTHS + (u32)k);
            k--;
        }
        REG8(MOD_NUMBERS + 0x01 + (u32)MOD_POS) = num;
        REG8(MOD_WIDTHS + 0x01 + (u32)MOD_POS) = width;
    }
    MOD_POS = (u8)(MOD_POS + 1);
    MOD_COUNT = (u8)(MOD_COUNT + 1);
}

/* H'230A5A. One pattern taken out of the list at [from], and the strip
 * closed up behind it: everything to the right of the cursor moved [n]
 * pixels left, the tail that is left over blacked, and the patterns that
 * have come into view at the right-hand end drawn again. */
void module_list_remove_draw(u8 n, u8 from)
{
    const u8 top = (u8)MOD_LINE_TOP;
    const u8 right = (u8)MOD_STRIP_X1;
    const u8 base = (u8)MOD_LINE_BASE;
    u8 x = (u8)(MOD_AT + MOD_STRIP_X0);
    u8 k = from;
    u8 edge, at, y;

    while (k < MOD_COUNT) {
        REG8(MOD_NUMBERS + 0x01 + (u32)k) = REG8(MOD_NUMBERS + 0x02 + (u32)k);
        REG8(MOD_WIDTHS + 0x01 + (u32)k) = REG8(MOD_WIDTHS + 0x02 + (u32)k);
        k++;
    }
    MOD_COUNT = (u8)(MOD_COUNT - 1);
    MOD_POS = (u8)(MOD_POS - 1);

    if (n == 0) return;

    edge = (u8)(right - n);

    for (at = (u8)(n + x); at <= right; at++, x++) {
        for (y = top; y <= base; y++) {
            plot_pixel(x, y, LCD_FRAME_A, read_pixel(at, y, LCD_FRAME_A));
        }
    }

    for (at = edge; at <= right; at++) {
        for (y = top; y <= base; y++) {
            plot_pixel(at, y, LCD_FRAME_A, 0x00);
        }
    }

    x = (u8)(MOD_AT + MOD_STRIP_X0);
    for (k = from; k < MOD_COUNT; k++) {
        const u8 w = REG8(MOD_WIDTHS + 0x01 + (u32)k);
        const u16 num = (u16)((u16)REG8(MOD_NUMBERS + 0x01 + (u32)k) - 1);

        x = (u8)(x + w);
        if (x < edge) continue;
        if (x > right) break;

        module_thumb_draw((u16)((u16)x - (u16)w), (u16)(top - 0x03), 0x0000,
                          (const u8 *)(MOD_BITMAPS +
                              (u32)(long)(short)(u16)(num * MOD_BITMAP_LEN)));
    }
}

/* H'22FF12 and H'230010. The grid paged back and on by a row of five. Both
 * scroll the grid itself with a region copy and then draw the one row that
 * has come into view, and both put the two arrows in the state the new
 * position calls for. */
void module_thumb_page_back(void)
{
    u16 left;
    short room;

    if (MOD_PAGE == 0) return;
    MOD_PAGE = (u8)(MOD_PAGE - 5);

    region_copy(0x0006, 0x002A, 0x00C5, 0x0074, 0x0051,
                LCD_FRAME_A, LCD_FRAME_A);

    /* H'22FF90 and H'22FFEE. One more than the difference, both times; V3
     * takes the difference as it stands. */
    left = (u16)((u16)((u16)module_thumb_total() - (u16)MOD_PAGE) + 1);
    room = (short)left;
    if (room > 0x0005) room = 0x0005;
    if (room >= 0) module_thumb_row_draw(0x00, (u16)MOD_PAGE, (u8)room);

    if (MOD_PAGE != 0) module_page_arrow_back(0x01);
    else               module_page_arrow_back(0x00);

    if ((short)((u16)((u16)module_thumb_total() - (u16)MOD_PAGE) + 1)
        > 0x000F) {
        module_page_arrow_on(0x01);
    } else {
        module_page_arrow_on(0x00);
    }
}

void module_thumb_page_on(void)
{
    u16 left;
    short room;

    /* H'230046, H'2300BC and H'230120. Every one of the three differences is
     * a byte further on here than in V3, which takes them as they stand: the
     * middle one comes out as a subtraction of nine rather than ten. */
    if ((short)((u16)((u16)module_thumb_total() - (u16)MOD_PAGE) + 1)
        <= 0x000F) return;
    MOD_PAGE = (u8)(MOD_PAGE + 5);

    region_copy(0x0006, 0x0051, 0x00C5, 0x009B, 0x002A,
                LCD_FRAME_A, LCD_FRAME_A);

    left = (u16)((u16)module_thumb_total() - (u16)((u16)MOD_PAGE + 0x0009));
    room = (short)left;
    if (room > 0x0005) room = 0x0005;
    /* H'2300CE's BLT and H'2300E6's BEQ are both dead, in the original as
     * well as here, and the arithmetic above says why. The test at the top
     * only lets a page through when (total - page) + 1 is over H'0F, so the
     * page is at least fifteen short of the total; five is then added to it,
     * which leaves `left' at least one and the page at least five. So `room'
     * is never negative and the page is never nought by the time it is
     * asked about. Both arms are kept because the original keeps them. */
    if (room >= 0) {
        module_thumb_row_draw(0x02, (u16)((u16)MOD_PAGE + 0x000A), (u8)room);
    }

    if (MOD_PAGE != 0) module_page_arrow_back(0x01);
    else               module_page_arrow_back(0x00);

    if ((short)((u16)((u16)module_thumb_total() - (u16)MOD_PAGE) + 1)
        > 0x000F) {
        module_page_arrow_on(0x01);
    } else {
        module_page_arrow_on(0x00);
    }
}

/* The two arrows beside the strip, put in the state the cursor's position
 * calls for. Both of the routines that walk the strip end this way. */
static void module_list_arrows(void)
{
    if (MOD_POS != 0) module_list_arrow_back(0x01);
    else              module_list_arrow_back(0x00);

    if (MOD_POS >= MOD_COUNT) module_list_arrow_on(0x00);
    else                      module_list_arrow_on(0x01);
}

/* H'23071E and H'23084A. The cursor one entry back and one entry on.
 *
 * Both move the cursor first and then decide whether the strip has to move
 * with it: while the entry fits in what is already showing, only H'0FFFB7
 * changes, and when it does not the strip is scrolled by as much as is
 * needed and the entry that has come into view is drawn.
 */
void module_list_back(void)
{
    u16 width, over, num;

    if (MOD_POS == 0) return;

    width = (u16)REG8(MOD_WIDTHS + (u32)MOD_POS);
    REG16(0x000FFFBAUL) = (u16)(REG16(0x000FFFBAUL) - width);
    num = (u16)((u16)REG8(MOD_NUMBERS + (u32)MOD_POS) - 1);
    MOD_POS = (u8)(MOD_POS - 1);

    module_list_arrows();

    over = (u16)(width - (u16)MOD_AT);
    if ((short)over <= 0) {
        MOD_AT = (u8)(MOD_AT - (u8)width);
        module_cursor_line(0x01);
        return;
    }

    MOD_AT = 0x00;
    module_cursor_line(0x01);

    if ((short)over > (short)width) over = width;
    REG16(0x000FFFBEUL) = (u16)(REG16(0x000FFFBEUL) - over);
    module_strip_scroll((u8)over, 0x01);
    module_thumb_draw((u16)((u16)MOD_AT + MOD_STRIP_X0), MOD_STRIP_Y0, 0x0000,
                      (const u8 *)(MOD_BITMAPS +
                          (u32)(long)(short)(u16)(num * MOD_BITMAP_LEN)));
}

void module_list_forward(void)
{
    u16 width, over, num;

    if (MOD_POS >= MOD_COUNT) return;

    width = (u16)REG8(MOD_WIDTHS + 0x01 + (u32)MOD_POS);
    REG16(0x000FFFBAUL) = (u16)(REG16(0x000FFFBAUL) + width);
    num = (u16)((u16)REG8(MOD_NUMBERS + 0x01 + (u32)MOD_POS) - 1);
    MOD_POS = (u8)(MOD_POS + 1);

    module_list_arrows();

    over = (u16)((u16)(width + (u16)MOD_AT) - MOD_STRIP_SPAN);
    if ((short)over <= 0) {
        MOD_AT = (u8)(MOD_AT + (u8)width);
        module_cursor_line(0x01);
        return;
    }

    MOD_AT = (u8)MOD_STRIP_SPAN;
    module_cursor_line(0x01);

    if ((short)over > (short)width) over = width;
    REG16(0x000FFFBEUL) = (u16)(REG16(0x000FFFBEUL) + over);
    module_strip_scroll((u8)over, 0x00);
    module_thumb_draw((u16)((u16)((u16)MOD_AT - width) + MOD_STRIP_X0),
                      MOD_STRIP_Y0, 0x0000,
                      (const u8 *)(MOD_BITMAPS +
                          (u32)(long)(short)(u16)(num * MOD_BITMAP_LEN)));
}

/* H'230BF6. The entry the cursor is on taken out.
 *
 * The last entry of all is the easy one: the cursor comes back by its width
 * and the space it filled is blacked. Anywhere else the strip has to close
 * up behind it, which is what H'230A5A is for. Either way, when the entry is
 * wider than what is showing to the left of the cursor the strip is put back
 * to its start first.
 */
void module_list_delete(void)
{
    u16 width, over;

    if (MOD_POS == 0) return;

    width = (u16)REG8(MOD_WIDTHS + (u32)MOD_POS);
    REG16(0x000FFFBAUL) = (u16)(REG16(0x000FFFBAUL) - width);
    over = (u16)(width - (u16)MOD_AT);

    if (MOD_COUNT == MOD_POS) {
        u8 x;

        MOD_COUNT = (u8)(MOD_COUNT - 1);
        MOD_POS = (u8)(MOD_POS - 1);

        if ((short)over <= 0) {
            MOD_AT = (u8)(MOD_AT - (u8)width);
            module_cursor_line(0x01);
        } else {
            MOD_AT = 0x00;
            module_cursor_line(0x01);
            REG16(0x000FFFBEUL) = (u16)(REG16(0x000FFFBEUL) - over);
        }
        x = (u8)(MOD_AT + MOD_STRIP_X0);
        module_box_clear((u16)x, MOD_LINE_TOP, (u16)(u8)(x + (u8)width),
                         MOD_LINE_BASE);
    } else if ((short)over <= 0) {
        MOD_AT = (u8)(MOD_AT - (u8)width);
        module_cursor_line(0x01);
        module_list_remove_draw((u8)width, (u8)(MOD_POS - 1));
    } else {
        if (over == width) over = 0x0000;
        else               over = (u16)MOD_AT;
        MOD_AT = 0x00;
        module_cursor_line(0x01);
        REG16(0x000FFFBEUL) = (u16)(REG16(0x000FFFBEUL) - over);
        module_list_remove_draw((u8)over, (u8)(MOD_POS - 1));
    }

    module_list_arrows();
}

/* H'2302AC. One of the fifteen thumbnails pressed: the pattern it stands for
 * added to the list at the cursor.
 *
 * Twenty is the most the list holds, and asking for a twenty-first only
 * claims the link for message H'17. The first one added clears the two
 * counters at H'11EF48.
 *
 * The picture is drawn twice: once wide, into the preview at the top -- which
 * is what leaves the pattern's width in H'0FFFB5 for the insert to carry --
 * and once narrow, into the strip. Four ways to reach that second drawing,
 * turning on whether the cursor is at the end of the list and on whether the
 * new pattern still fits in what is showing. Whichever way it goes, the
 * strip is then copied to H'0F1610, which is where the panel takes it from.
 */
void module_pattern_add(u8 box)
{
    u16 num, width;
    short over;
    const u8 *bits;
    u16 x;

    /* H'2302D2. Fourteen entries, not twenty, and no link_claim on the way
     * back: V2 asks for H'17 first. */
    if (MOD_COUNT >= 0x0E) return;
    if (MOD_COUNT == 0) {
        REG16(0x0011EF48UL) = 0x0000;
        REG16(0x0011EF4AUL) = 0x0000;
    }

    num = (u16)((u16)((u16)MOD_PAGE + (u16)box) - 1);
    if ((short)((u16)module_thumb_total() - 1) < (short)num) return;

    bits = (const u8 *)(MOD_BITMAPS +
               (u32)(long)(short)(u16)(num * MOD_BITMAP_LEN));

    module_thumb_draw(0x008A, 0x0003, 0x0001, bits);
    module_list_insert(REG8(0x000FFFB5UL), (u16)(u8)(num + 1));

    width = (u16)REG8(MOD_WIDTHS + (u32)MOD_POS);
    REG16(0x000FFFBAUL) = (u16)(REG16(0x000FFFBAUL) + width);
    REG16(0x000FFFBCUL) = (u16)(REG16(0x000FFFBCUL) + width);
    over = (short)(u16)((u16)(width + (u16)MOD_AT) - MOD_STRIP_SPAN);

    if (MOD_COUNT == MOD_POS) {
        if (over <= 0) {
            x = (u16)((u16)MOD_AT + MOD_STRIP_X0);
            MOD_AT = (u8)(MOD_AT + (u8)width);
            module_cursor_line(0x01);
        } else {
            MOD_AT = (u8)MOD_STRIP_SPAN;
            module_cursor_line(0x01);
            x = (u16)((u16)((u16)MOD_AT - width) + MOD_STRIP_X0);
            if (over > (short)width) over = (short)width;
            REG16(0x000FFFBEUL) = (u16)(REG16(0x000FFFBEUL) + (u16)over);
            module_strip_scroll((u8)over, 0x00);
        }
    } else if (over <= 0) {
        module_strip_scroll_at((u8)width, 0x01);
        x = (u16)((u16)MOD_AT + MOD_STRIP_X0);
        MOD_AT = (u8)(MOD_AT + (u8)width);
        module_cursor_line(0x01);
    } else {
        MOD_AT = (u8)MOD_STRIP_SPAN;
        module_cursor_line(0x01);
        if (over > (short)width) over = (short)width;
        REG16(0x000FFFBEUL) = (u16)(REG16(0x000FFFBEUL) + (u16)over);
        module_strip_scroll_at((u8)over, 0x00);
        x = (u16)((u16)((u16)MOD_AT - width) + MOD_STRIP_X0);
    }

    module_thumb_draw(x, MOD_STRIP_Y0, 0x0000, bits);

    module_list_arrow_back(0x01);
    region_copy(MOD_STRIP_X0, MOD_STRIP_Y0, MOD_STRIP_X1, MOD_STRIP_Y1,
                MOD_STRIP_Y0, LCD_FRAME_A, MOD_SAVE);
}

/* H'228698, H'2286B6 and H'228CC4. Three ways out of the module's screens,
 * each saying what the module is doing next before it goes. */
void module_go_stitch(void)
{
    REG8(0x00110CC2UL) = 0x03;
    screen_switch(0x14, 0x01, 0x00);
}

void module_go_menu(void)
{
    REG8(0x00110CC2UL) = 0x02;
    screen_switch(0x13, 0x01, 0x00);
}

void module_go_sewing(void)
{
    REG8(0x00110CC2UL) = 0x04;
    screen_switch(0x23, 0x01, 0x00);
}

/* H'230EB4. The key that sends the list to the module, one step of it a
 * pass. H'0FFFE0 is which step; every step but the first waits for the link
 * to be quiet before it does anything and then counts on.
 *
 * Step nought is the one that decides: with nothing in the list it puts the
 * three counters of the current design back to nought and leaves for the
 * menu or the stitch screen, and with something in it, it goes to the sewing
 * screen and lets the rest of the steps run.
 */
void module_send_step(void)
{
    const u8 st = REG8(0x000FFFE0UL);

    if (st == 0x00) {
        const u32 e = (u32)(long)(short)(u16)(
                          (u16)(REG8(0x00115A4EUL + (u32)(long)(short)(u16)(
                              0x0012 * (u16)REG8(0x00115C6EUL))) << 1));

        REG8(0x00110CC9UL) = 0x00;
        REG8(0x000FFFC0UL) = 0x00;
        REG16(0x00100BEEUL + e) = 0x0000;
        REG16(0x00100C26UL + e) = 0x0000;
        REG16(0x00100BB6UL + e) = 0x0000;

        if (MOD_COUNT != 0) {
            module_go_sewing();
            REG8(0x00110CC1UL) = MOD_COUNT;
            REG8(0x000FFFC1UL) = 0xFF;
            REG8(0x000FFFE0UL) = (u8)(REG8(0x000FFFE0UL) + 1);
            return;
        }

        REG8(0x000FFFE0UL) = 0x00;
        REG8(0x00110CC2UL) = 0x00;
        REG8(0x00110CC5UL) = 0x00;
        if (REG8(0x00110CD1UL) == 0x01) module_go_stitch();
        else                            module_go_menu();
        /* H'230F7A is the last store in the arm: V2's H'239E92 goes on to
         * ask H'114D56 and raise H'114D59. */
        REG8(0x00110CB2UL) = 0x01;
        return;
    }

    if (st == 0x01) {
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x0C;
        link_send_start();
        REG8(0x000FFFE0UL) = (u8)(REG8(0x000FFFE0UL) + 1);
        return;
    }

    if (st == 0x02) {
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        link_delay(0x0064);
        REG8(0x000FFFE0UL) = (u8)(REG8(0x000FFFE0UL) + 1);
        return;
    }

    if (st == 0x03) {
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        stitch_reset_current();
        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x000FFFE0UL) = (u8)(REG8(0x000FFFE0UL) + 1);
        return;
    }

    if (st == 0x04) {
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        module_hoop_check((u8 *)0x000FFFE0UL);
        return;
    }

    if (st == 0x05) {
        REG8(0x00110CA9UL) = 0x01;
        REG8(0x00110CA8UL) = 0x03;
        REG8(0x000FFFE0UL) = 0x00;
    }
}

/* H'227CD4. Screen H'38's press: fifteen thumbnails, two arrows to page
 * them, two more to walk the strip, a key that takes an entry out and a key
 * that sends the lot. Nothing happens at all while the module is still busy
 * with whatever H'110CC2 says it is doing. */
void module_pattern_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0015, &value, &index) != 0x03) return;
    message_show_held(index);

    REG8(0x00110CC2UL) = 0x06;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0014) return;

    switch (value) {
    case 0x0010: module_thumb_page_back(); break;
    case 0x0011: module_thumb_page_on();   break;
    case 0x0012: module_list_back();       break;
    case 0x0013: module_list_forward();    break;
    case 0x0014: module_list_delete();     break;
    case 0x0015: module_send_step();       break;
    default:     module_pattern_add((u8)value); break;
    }
}

/* ---- the furniture the module screens share ----------------------------
 * Small routines the eleven module screens all reach: labels drawn in fixed
 * places, boxes put in and out of their states, and the rectangle of the
 * screen that is kept in a buffer of its own.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_slots_clear, which nothing calls. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23F67C. The stitch stream cleared, the sibling of
 * H'232BE8's pattern store: H'1081B7 up to but not including H'10F6E7. */
/* NOT PLACED. H'23F67C is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void stream_clear(void)
{
    u32 p;

    for (p = 0x001081B7UL; p < 0x0010F6E7UL; p++) REG8(p) = 0x00;
}

/* H'2131B4, H'2132E4, H'213330, H'213200, H'21324C and H'213298. Six labels
 * in six fixed places, all in the same font, all centred. */
void module_label_right_top(const char *str)
{
    text_draw(str, 0x00F1, 0x0010, 0x0113, 0x0019, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void module_label_right_mid(const char *str)
{
    text_draw(str, 0x00F1, 0x005E, 0x0113, 0x0067, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void module_label_right_low(const char *str)
{
    text_draw(str, 0x00F1, 0x0085, 0x0113, 0x008E, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void module_label_right_foot(const char *str)
{
    /* H'213222, H'21322E. The box is seven pixels further right than V3's,
     * which puts it at H'F8 to H'113 rather than H'F1 to H'10C. */
    text_draw(str, 0x00F8, 0x00D5, 0x0113, 0x00DE, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void module_label_mid_top(const char *str)
{
    text_draw(str, 0x0078, 0x0010, 0x009A, 0x0019, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

void module_label_mid_second(const char *str)
{
    text_draw(str, 0x0078, 0x0037, 0x009A, 0x0040, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_fault_report, which went unreachable in this pass. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'242C84. True when bit 6 of H'110C8F is down -- the bit the sewing screen
 * puts up when the module has something to report. */
/* NOT PLACED. H'242C84 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_nothing_to_report(void)
{
    if (REG8(0x00110C8FUL) & 0x40) return 0x00;
    return 0x01;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_start_step, which nothing calls.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'242C96. Whether the hoop that is on is one that can be sewn: the top
 * three bits of H'114D11 name it, and two of the eight are allowed -- H'40
 * with bit 4 up and word H'110C8A's bit H'4000 down, or H'60 with bit 1 of
 * H'110C8F up. */
/* NOT PLACED. H'242C96 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_hoop_sewable(void)
{
    if ((u8)(REG8(0x00110CB8UL) & 0xE0) == 0x40 &&
        (REG8(0x00110CB8UL) & 0x10) &&
        !(REG16(0x00110C8AUL) & 0x4000)) {
        return 0x01;
    }
    if ((REG8(0x00110C8FUL) & 0x02) &&
        (u8)(REG8(0x00110CB8UL) & 0xE0) == 0x60) {
        return 0x01;
    }
    return 0x00;
}

/* H'2343C2. Whether the slot's own block says it is the one design the
 * machine treats specially: four of its TWELVE bytes have to read H'32,
 * H'32, nought and H'24.
 *
 * The address was H'244828, which is V2's. The one caller settles it:
 * H'225C40, inside the key at H'225BD8, asks this and then writes H'03 to
 * H'115C48 when the answer is one and H'02 when it is nought. */
u8 module_slot_is_plain(void)
{
    const u32 e = (u32)(long)(short)(u16)(0x000C * (u16)REG8(0x00115C6EUL));

    if (REG8(0x001158FEUL + e) != 0x32) return 0x00;
    if (REG8(0x001158FFUL + e) != 0x32) return 0x00;
    if (REG8(0x00115903UL + e) != 0x00) return 0x00;
    if (REG8(0x00115904UL + e) != 0x24) return 0x00;
    return 0x01;
}

/* H'231560. The colour the module has asked for, checked against how many
 * the pattern has: H'104071 says which of the two counts is the live one.
 *
 * Four is taken off the number all the way through -- the first four
 * messages are not colours. H'0FFFF6 keeps the answer whatever happens.
 *
 * V3 keeps a second copy in H'100039, set only while the number is inside
 * the count, and thirteen instructions here do that. This build has no such
 * byte -- it is one of the three the shift model could not place, for the
 * good reason that it does not exist -- and no code for it. */
/* H'231560. The count is H'0FFFF4, always: V2 asks H'104071 first and
 * takes H'0FFFF5 instead when it is not one, and H'104071 is an address V1
 * never names. The first bound is 5, not H'0F. */
u8 module_colour_check(u8 asked)
{
    const short n = (short)(u16)((u16)asked - 4);

    REG8(0x000FFFF6UL) = (u8)(asked - 4);

    if (n > 0x0005) return 0x01;
    if (n > (short)(u16)((u16)REG8(0x000FFFF4UL) + 1)) return 0x01;
    return 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its two callers are module_block_draw and module_stitches_walk, and both are unreachable. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'248096. One pixel in the back buffer. */
/* NOT PLACED. H'248096 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void plot_pixel_back(u16 x, u16 y, u8 colour)
{
    plot_pixel(x, y, LCD_FRAME_B, colour);
}

/* NO V1 ADDRESS: inlined. The port gave this H'247E6E, which is V2's,
 * and V1 has no routine of its own here -- the code is written out at
 * H'235028, inside module_design_outline. It is kept as a helper of the port's
 * because two places want it, and it keeps no address rather than a
 * wrong one.
 */
void module_area_clear_front(void)
{
    draw_rect(0x0026, 0x0053, 0x00C1, 0x00EA, LCD_FRAME_A, 0x00, 0x01);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are module_stitches_draw and
 * module_stitches_walk, and every one of them is itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
void module_area_clear_back(void)
{
    draw_rect(0x0026, 0x0053, 0x00C1, 0x00EA, LCD_FRAME_B, 0x00, 0x01);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_colour_swatch, which only module_start_step calls.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'248106 and H'248146. A rectangle blacked in the back buffer, and one
 * drawn as an outline in the front. */
/* NOT PLACED. H'248106 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_box_clear_back(u16 x0, u16 y0, u16 x1, u16 y1)
{
    draw_rect(x0, y0, x1, y1, LCD_FRAME_B, 0x00, 0x01);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is module_colour_swatch, which is
 * itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
void module_box_outline(u16 x0, u16 y0, u16 x1, u16 y1)
{
    draw_rect(x0, y0, x1, y1, LCD_FRAME_A, 0x03, 0x00);
}

/* H'2388F6. A box put back to plain and then pressed again, which is what
 * repaints one that is already lit. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'2388F6: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void hitbox_repress(u8 box)
{
    hitbox_set_state((u16)box, (u16)box, 0x00, 0);
    hitbox_set_state((u16)box, (u16)box, 0x01, 0);
}

/* H'232394. The same, for a box whose number is inside the strip: boxes H'05
 * to H'13 only, and through the routine that moves the lit one. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'232394: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void module_strip_press(u8 box)
{
    if (box <= 0x04) return;
    if (box >= 0x14) return;
    module_lit_box((u16)box);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is module_fault_report, which is
 * itself unreachable.
 *
 * H'230484 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'230484 and H'2304A2. Two more ways out of the module's screens. */
void module_go_check(void)
{
    REG8(0x00110CC2UL) = 0x0C;
    screen_switch(0x4C, 0x01, 0x00);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is module_fault_report, which is
 * itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
void module_go_report(void)
{
    REG8(0x00110CC2UL) = 0x0E;
    screen_switch(0x49, 0x01, 0x00);
}

/* H'228540. The module's rectangle put back from the buffer it is kept in.
 * The first time through there is nothing kept yet: bit 4 of H'110C8E goes
 * up instead, which is what asks for it. */
void module_area_restore(void)
{
    /* H'228540. V3 has seven instructions in front of this: with H'11F4E6
     * down it raises bit 4 of H'110CC6, puts H'11F4E6 up and copies nothing.
     * This build copies whatever the byte says. */
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                0x000E8B00UL, LCD_FRAME_A);
}

/* H'2138F2. Box four lit or put back, and lit again from scratch when it was
 * in the kind that does not repaint.
 *
 * The box is H'16 -- H'2138F8, H'21390C, H'213924 and H'21393C all hold it
 * -- where V2's is H'17. Both builds number the hoop screen's boxes
 * differently from V3's four, and the two numberings are one apart. */
void module_box4_press(u8 on)
{
    if (on != 0) {
        if (hitbox_kind(0x0016) == 0x01) {
            hitbox_set_state(0x0016, 0x0016, 0x00, 0);
        }
        hitbox_set_state(0x0016, 0x0016, 0x01, 0);
    } else {
        hitbox_set_state(0x0016, 0x0016, 0x00, 0);
    }
}

/* H'213896. Box SIX lit or put back, the same shape as box four's above.
 *
 * It is called from one place, H'23611E, inside the pass the module's
 * screen settles with. V2 has no counterpart to that pass, which is why
 * panel_any_set's comment -- the routine V2 reaches H'2138A6 from -- said
 * nothing in V1 calls this: nothing V2 knows about does. */
void module_box6_press(u8 on)
{
    if (on != 0) {
        if (hitbox_kind(0x0006) == 0x01) {
            hitbox_set_state(0x0006, 0x0006, 0x00, 0);
        }
        hitbox_set_state(0x0006, 0x0006, 0x01, 0);
    } else {
        hitbox_set_state(0x0006, 0x0006, 0x00, 0);
    }
}

/* H'21394E. Boxes three and four as a pair: one lit is the other plain. */
void module_box34_pick(u8 three)
{
    if (three != 0) {
        hitbox_set_state(0x0003, 0x0003, 0x01, 0);
        hitbox_set_state(0x0004, 0x0004, 0x00, 0);
    } else {
        hitbox_set_state(0x0003, 0x0003, 0x00, 0);
        hitbox_set_state(0x0004, 0x0004, 0x01, 0);
    }
}

/* H'213AFE. The lit box moved: the one asked for is lit and the one H'11AF3C
 * remembers is put back. A box of the kind that is already lit is left
 * alone, and so is the memory. */
void module_lit_box(u16 box)
{
    if (hitbox_kind(box) == 0x01) return;

    hitbox_set_state(box, box, 0x01, 0);
    if (box == REG16(0x0011AF3CUL)) return;

    hitbox_set_state(REG16(0x0011AF3CUL), REG16(0x0011AF3CUL), 0x00, 0);
    REG16(0x0011AF3CUL) = box;
}

/* H'2323AA and H'236DD8. Box three and box H'0A greyed and then blanked --
 * two calls, because the two states draw different things -- unless the bit
 * that says they are wanted is up. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'2323AA: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void module_box3_grey(void)
{
    if (REG8(0x00110C8FUL) & 0x02) return;
    hitbox_set_state(0x0003, 0x0003, 0x02, 0);
    hitbox_set_state(0x0003, 0x0003, 0x04, 0);
}

/* V3 greys box ten at H'2323F0, behind bit 0 of H'11F538. All four of its
 * callers -- H'23CEE4, H'247F6A, H'247FF4 and H'2482B4 -- have no call in
 * this build, and H'11F538 is not a byte this build has (see
 * analysis/overrides.json), so neither the routine nor module_box10_live,
 * which reads the same bit, is here.
 */


/* H'22B6BC. Bit 2 of the byte at H'FFFD1C put down. What the bit drives is
 * not visible from here; it is cleared before a byte goes into the transmit
 * register and it has a routine of its own because two places do it. */
void link_line_release(void)
{
    REG8(0xFFFD1CUL) = (u8)(REG8(0xFFFD1CUL) & (u8)~0x04);
}

/* DELETED: module_area_save.
 *
 * It was embroidery_panel_save a third time -- the same region_copy, the
 * same address H'228118 -- and the ROM has the body twice, not three
 * times: H'228118 and H'22815C, which embroidery_panel_save and
 * embroidery_panel_save_b already stand for. Its two callers were
 * module_scale_show, whose V1 routine ends at the labels, and
 * module_screen_tick, which is unreachable. The two cases it carried are
 * dropped; embroidery_panel_save keeps five on the address.
 */

/* H'22867A. The way out to the settings menu: eleven instructions, the
 * screen switch and the box number, and nothing else.
 *
 * V2 tells the module the screen is going first -- message H'07 while the
 * link is quiet and H'110C8F bit 6 is up, then a wait for the send to
 * finish -- and the port carried that preamble over. V1 has none of it.
 * H'22867A is the first of three like it: H'228698 asks for screen H'14
 * with box 3 and H'2286B6 for screen H'13 with box 2, all three bare.
 *
 * Six callers, which are the six in this file: H'22BA18, H'22BC76,
 * H'23166C, H'231682, H'231698 and H'234344. */
void module_go_settings(void)
{
    screen_switch(0x12, 0x01, 0x00);
    REG8(0x00110CC2UL) = 0x01;
}

/* V3 writes the speed under the bar at H'22A206 -- H'119F70 over five, or
 * the word "off" when it is nought. Its one caller, module_scale_show, does
 * not call it here, no routine in the V2 image draws its box, and the "off"
 * string is not in the image either: H'250AE3 pairs with H'24E699 and
 * H'250AE8 with H'23C966, with nothing in between. So it is not here.
 */


/* H'2315A2. The colour strip: fifteen boxes, one for each colour the pattern
 * has, each painted for whether it is inside the count. The one the module
 * is on is left alone. Under it, the percentage done and the bar beside it.
 *
 * The count is H'0FFFF4, read straight. V2 picks between H'0FFFF4 and
 * H'0FFFF5 off H'104071 and turns back first when H'114D71 is set -- both
 * V2's, and H'114D71 and H'104071 are addresses V1 never mentions.
 *
 * The percentage is out of FIVE, not fifteen, and it is capped by asking
 * whether the count is over five rather than over H'0F. It is also an
 * UNSIGNED divide here (DIVXU at H'231616) where every other percentage in
 * this file is signed.
 *
 * Nothing compares it against H'114D14, and there is no arm on H'110C8F:
 * the two draws happen either way, label_percent_left first. */
void module_colours_show(void)
{
    u8 pct;
    u16 box;

    for (box = 0x0005; box <= 0x0013; box++) {
        if ((u16)(box - 4) == (u16)REG8(0x000FFFF6UL)) continue;
        if ((short)(u16)(box - 4) > (short)(u16)REG8(0x000FFFF4UL)) {
            hitbox_paint(box, 0x00);
        } else {
            hitbox_paint(box, 0x01);
        }
    }

    if (REG8(0x000FFFF4UL) > 0x05) {
        pct = 0x64;
    } else {
        pct = (u8)((u16)((u16)(0x0064 * (u16)REG8(0x000FFFF4UL)) / 0x0005));
    }

    label_percent_left(pct);
    module_progress_bar((u16)pct);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Nothing in the C calls it any more. Its five call sites were all read
 * against their V1 routines in this pass and none of them is there:
 * module_panel_start's two (H'81 and H'84), the hoop screen's value H'65
 * (H'82), and module_sizes_ready's three, which went with that routine.
 * The address, H'2448F8, is V2's -- above the end of V1's code at
 * H'23C940 -- so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2448F8. What to do about a fault, by the state in H'110CC2 and the code
 * handed over.
 *
 * States four, eight and nine take the three codes below; state seven takes
 * only H'83 and goes to the report screen; every other state, and every
 * other code, is nothing to do.
 *
 * V3's H'236432 is nineteen instructions longer. It has a fourth code, H'84,
 * which is H'82's arm with H'81's choice of H'11F331; it lets a state of
 * seven fall through into the code arms when the code is not H'83; and its
 * H'81 arm asks only whether there is something to report, where this one
 * also lets H'11F332 through.
 */
/* NOT PLACED. H'2448F8 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_fault_report(u8 code)
{
    const u8 state = REG8(0x00110CC2UL);

    if (!(state == 0x04 || (state >= 0x08 && state < 0x0A))) {
        /* H'2449C8. Nothing but state seven with code H'83 gets any further. */
        if (state != 0x07) return 0x00;
        if (code != 0x83) return 0x00;
        REG8(0x0011F330UL) = 0x07;
        REG8(0x0011F331UL) = 0x07;
        module_go_report();
        return 0x01;
    }

    if (code == 0x80) {
        if (module_nothing_to_report() != 0) return 0x00;
        REG8(0x0011F330UL) = REG8(0x00110CC2UL);
        REG8(0x0011F331UL) = REG8(0x00110CC2UL);
        module_go_check();
        return 0x01;
    }

    if (code == 0x81) {
        /* H'24494A. Either way through: nothing to report, or H'11F332 up. */
        if (module_nothing_to_report() != 0 && REG8(0x0011F332UL) == 0) {
            return 0x00;
        }
        REG8(0x0011F332UL) = 0x00;
        REG8(0x0011F330UL) = REG8(0x00110CC2UL);
        if (REG8(0x00110CD1UL) == 0x01) REG8(0x0011F331UL) = 0x03;
        else                            REG8(0x0011F331UL) = 0x02;
        module_go_check();
        return 0x01;
    }

    if (code == 0x82) {
        if (REG8(0x0011F332UL) == 0) return 0x00;
        REG8(0x00110CBCUL) = 0x01;
        REG8(0x0011F332UL) = 0x00;
        REG8(0x0011F330UL) = REG8(0x00110CC2UL);
        REG8(0x0011F331UL) = REG8(0x00110CC2UL);
        module_go_check();
        return 0x01;
    }

    return 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23F6AA. Every one of the twenty-eight slots put back to nothing: the
 * H'12-byte block at H'115A4E and the H'10-byte one at H'119F66, then the
 * dozen odds and ends that go with them and the stitch stream. */
/* NOT PLACED. H'23F6AA is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_slots_clear(void)
{
    u8 s, k;

    for (s = 0; s < 0x1C; s++) {
        const u32 e = (u32)(long)(short)(u16)(0x0012 * (u16)s);

        for (k = 0; k < 0x0C; k++) {
            REG8(0x00115A54UL +
                 (u32)(long)(short)(u16)((u16)(0x0012 * (u16)s) + (u16)k)) = 0x00;
        }
        REG8(0x00115A4EUL + e) = 0x00;
        REG8(0x00115A4FUL + e) = 0x00;
        REG8(0x00115A50UL + e) = 0x00;
        REG8(0x00115A51UL + e) = 0x00;
        REG8(0x00115A52UL + e) = 0x00;
        REG8(0x00115A53UL + e) = 0x00;
    }

    for (s = 0; s < 0x1C; s++) {
        const u32 e = (u32)(long)(short)(u16)(0x000C * (u16)s);

        REG16(0x00119F72UL + e) = 0x0000;
        REG16(0x00119F74UL + e) = 0x0000;
        REG8(0x001158FEUL + e) = 0x32;
        REG8(0x001158FFUL + e) = 0x32;
        REG8(0x00115900UL + e) = 0x32;
        REG8(0x00115901UL + e) = 0x32;
        REG8(0x00115902UL + e) = 0x5F;
        REG8(0x00115903UL + e) = 0x00;
        REG8(0x00115904UL + e) = 0x24;
        REG8(0x00115905UL + e) = 0x32;
        REG8(0x00115906UL + e) = 0x32;
        /* H'23F82C. The last three go to H'01, H'5A and H'02 here, where V3
         * leaves all three at nought -- the same three bytes
         * module_state_clear fills the same way. */
        REG8(0x00115907UL + e) = 0x01;
        REG8(0x00115908UL + e) = 0x5A;
        REG8(0x00115909UL + e) = 0x02;
    }

    REG8(0x0011A34CUL) = 0x00;
    REG8(0x0011A34BUL) = 0x00;
    REG16(0x0011A346UL) = 0x0000;
    REG8(0x00110CDBUL) = 0x00;
    REG8(0x0011A349UL) = 0x00;
    REG8(0x0011A34AUL) = 0x00;
    REG8(0x0011A34DUL) = 0x00;
    REG8(0x0011A34EUL) = 0x00;
    REG8(0x00115C6EUL) = 0x00;
    REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) & (u16)~0x0002);
    REG16(0x0011F2E6UL) = 0x7FFF;
    REG16(0x0011F2E8UL) = 0x7FFF;
    stream_clear();
}

/* The shorter of the two link-quiet tests: three reads rather than six. The
 * routines that wait between messages use this one. */
static u8 link_idle3(void)
{
    if ((REG8(0x00110C8EUL) & 0x21) != 0) return 0x00;
    if (REG8(0x0011EEC0UL) != 0) return 0x00;
    if (REG8(0x0011EED8UL) != 0) return 0x00;
    return 0x01;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_block_draw, which is itself unreachable. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'247EE6 and H'247FBE. The hoop's own outline, drawn as four lines through
 * the corners at H'11EF02: x and y of A, then B, then C at H'11EF0C and D at
 * H'11EF0E. One draws into the front buffer and one into the back. */
/* NOT PLACED. H'247EE6 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_frame_front(u8 colour)
{
    draw_line(REG16(0x0011EF02UL), REG16(0x0011EF06UL),
              REG16(0x0011EF04UL), REG16(0x0011EF08UL), LCD_FRAME_A, colour);
    draw_line(REG16(0x0011EF04UL), REG16(0x0011EF08UL),
              REG16(0x0011EF0CUL), REG16(0x0011EF10UL), LCD_FRAME_A, colour);
    draw_line(REG16(0x0011EF0CUL), REG16(0x0011EF10UL),
              REG16(0x0011EF0EUL), REG16(0x0011EF12UL), LCD_FRAME_A, colour);
    draw_line(REG16(0x0011EF0EUL), REG16(0x0011EF12UL),
              REG16(0x0011EF02UL), REG16(0x0011EF06UL), LCD_FRAME_A, colour);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is module_block_draw, which is
 * itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
void module_frame_back(u8 colour)
{
    draw_line(REG16(0x0011EF02UL), REG16(0x0011EF06UL),
              REG16(0x0011EF04UL), REG16(0x0011EF08UL), LCD_FRAME_B, colour);
    draw_line(REG16(0x0011EF04UL), REG16(0x0011EF08UL),
              REG16(0x0011EF0CUL), REG16(0x0011EF10UL), LCD_FRAME_B, colour);
    draw_line(REG16(0x0011EF0CUL), REG16(0x0011EF10UL),
              REG16(0x0011EF0EUL), REG16(0x0011EF12UL), LCD_FRAME_B, colour);
    draw_line(REG16(0x0011EF0EUL), REG16(0x0011EF12UL),
              REG16(0x0011EF02UL), REG16(0x0011EF06UL), LCD_FRAME_B, colour);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_start_step, which nothing calls.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23C25C. The colour the module is on, drawn big: a one-bit picture H'48
 * across and H'3E down out of the table at H'0FC29E, with a frame round it
 * three pixels out in the front buffer and two in the back. */
void module_colour_swatch(void)
{
    const u32 bits = 0x000FC29EUL +
        (u32)(long)(short)(u16)((u16)((u16)REG8(0x000FFFF6UL) - 1) * 0x022E);
    const u16 x = 0x003E;
    const u16 y = 0x005B;
    u16 row;

    module_box_clear((u16)(x - 3), (u16)(y - 3),
                     (u16)((u16)(x + 3) + 0x0048),
                     (u16)((u16)(y + 3) + 0x003E));
    module_box_clear_back((u16)(x - 3), (u16)(y - 3),
                          (u16)((u16)(x + 3) + 0x0048),
                          (u16)((u16)(y + 3) + 0x003E));
    module_box_outline((u16)(x - 2), (u16)(y - 2),
                       (u16)((u16)(x + 2) + 0x0048),
                       (u16)((u16)(y + 2) + 0x003E));

    for (row = 0; row < 0x003E; row++) {
        u16 bi;
        u16 px = 0;

        for (bi = 0; bi < 0x0009; bi++) {
            const u8 byte = REG8(bits + (u32)(u16)((u16)(0x0009 * row) + bi));
            u8 mask = 0x80;
            u16 k;

            for (k = 0; k < 0x0008; k++) {
                if ((u8)(mask & byte) == mask) {
                    plot_pixel((u16)(x + px), (u16)(y + row),
                               LCD_FRAME_A, 0x03);
                }
                mask = (u8)(mask >> 1);
                px = (u16)(px + 1);
            }
        }
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it -- the two places that name it are comments, not calls.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23C0C4. The four steps that start a colour off. H'104076 walks them.
 *
 * Step nought answers the module's own code: H'09 draws the colour when the
 * hoop can be sewn and there is a colour to draw, H'0A steps on, and
 * anything else puts the walk back to the start.
 */
void module_start_step(u8 code)
{
    const u8 st = REG8(0x000FFFF8UL);

    if (st == 0x00) {
        if (code == 0x09) {
            u8 count;

            if (module_hoop_sewable() == 0) return;
            /* H'104071 is NOT one of V1's bytes: V1's H'0FFFF6 is V2's
             * H'104070 and its H'0FFFF7 is V2's H'104072, so V2's H'104071
             * has no counterpart and nothing in V1 writes it. Left as it
             * stands because H'23C0C4, the address this routine claims, is
             * a run of NOPs in V1 -- the pairing wants settling before the
             * byte does. module_measure_first, which had the same gate, is
             * placed and does not. */
            count = (REG8(0x00104071UL) == 0x01) ? REG8(0x000FFFF4UL)
                                                 : REG8(0x000FFFF5UL);
            if (count == 0) return;
            if (REG8(0x000FFFF6UL) > count) return;
            module_colour_swatch();
            REG8(0x00104075UL) = 0x01;
            return;
        }
        if (code == 0x0A) {
            if (module_hoop_sewable() == 0) return;
            REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            return;
        }
        REG8(0x000FFFF8UL) = 0x00;
        REG8(0x0011F35BUL) = 0x00;
        return;
    }

    if (st == 0x01) {
        if (module_link_quiet() == 0) return;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x16;
        link_send_start();
        REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
        return;
    }

    if (st == 0x02) {
        if (module_link_quiet() == 0) return;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x03;
        link_send_start();
        REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
        return;
    }

    if (module_link_quiet() == 0) return;
    REG8(0x000FFFF8UL) = 0x00;
    REG8(0x0011F35BUL) = 0x00;
}

/* H'23155E, screen H'20's box three, and it is ONE INSTRUCTION: RTS.
 *
 * H'227BF0 is the JSR, so the pairing is not in doubt -- the arm that
 * V2 sends to its own measure-the-second-corner routine goes here, and here
 * is an empty stub -- H'23155E is a lone RTS, which is the claim this
 * comment makes and which claimedaddr.py reports as such. V1 does the whole
 * measurement in the box-four routine below and leaves box three doing
 * nothing. THE ADDRESS IS RIGHT and the routine is empty because the
 * original is: this is not a misplacement to chase.
 *
 * The port had V2's body: six waits on the link with three messages sent
 * between them, and a gate on H'104071, which is not one of V1's bytes at
 * all -- V1's H'0FFFF6 is V2's H'104070 and its H'0FFFF7 is V2's H'104072,
 * so V2's H'104071 has no counterpart. With the gate reading an address
 * nothing writes, the C fell into the first wait and stayed there: that is
 * the "already measured" case's hang, and the wait cannot end in a
 * comparison run because there is no module to answer. */
void module_measure_second(void)
{
}

/* H'2314EC, screen H'20's box four: the hoop measured.
 *
 * Which of the two corner boxes is picked is bit 0 of H'110C8F -- set means
 * box nought, clear means box one -- and then ONE message goes out, code
 * H'06, with a wait either side of it. The first wait is the two receive
 * flags; the second adds the H'21 mask on H'110C8E, which is link_idle3.
 * H'0FFFF6 is put down and the colours are shown.
 *
 * V2's is H'241B36 and is a different routine: a gate on bit 1 of H'110C8F,
 * a gate on H'104071, a link_claim of H'18, codes H'17, H'06 and H'09 with
 * a wait after each, a test of H'110CB8's top three bits that calls the
 * other half and claims H'11, and H'104071 left at H'01. The port had all
 * of it. None of it is here.
 *
 * Its three cases are "the original did not return": the original's second
 * wait cannot end without the link, so they cannot pass whatever the C
 * does.
 */
void module_measure_first(void)
{
    module_box34_pick((u8)((REG8(0x00110C8FUL) & 0x01) ? 0x00 : 0x01));

    while (REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
        rom_host_service();
    }

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x06;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x000FFFF6UL) = 0x00;
    module_colours_show();
}

/* H'228478 and H'22829C. The two ways the hoop's own numbers are shown.
 *
 * The first, H'228478, puts how big the design is -- the two bytes of the
 * slot's block added -- as a percentage in the top right and the weight
 * underneath it, both built in the scratch string at H'11EEF4 with their
 * unit appended. Its address was given as H'229546 and H'22829C, and the
 * second of those is module_scale_show below; H'2284A0 and H'2284A8, which
 * read the slot's two bytes and add them, settle it.
 *
 * The second is the four numbers of the scaling screen: the two sizes
 * doubled, and two more taken from two hundred, in the four places down the
 * middle and the right.
 */
void module_size_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)(0x000C * (u16)REG8(0x00115C6EUL));

    int_to_decimal((short)(u16)((u16)REG8(0x001158FFUL + e) +
                               (u16)REG8(0x001158FEUL + e)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_top((const char *)0x0011EEF4UL);

    int_to_decimal((short)REG16(0x0011EEB0UL), (char *)0x0011EEF4UL);
    /* H'230292. The weight's unit is H'B0 here and H'67 -- "g" -- in V3, and
     * nothing appends it: V3 calls str_append between these two lines and
     * this build does not, so the two bytes are written and never read. Left
     * as they stand, because the ROM writes them. */
    REG8(0x0011EEB2UL) = 0xB0;
    REG8(0x0011EEB3UL) = 0x00;
    module_label_right_foot((const char *)0x0011EEF4UL);

    module_size_labels((short)across, (short)down);
    /* H'22853E. V2 ends with module_area_save; V1's routine ends at the
     * labels, and H'2281A2 -- module_area_show, which is this routine with
     * a region_copy in front of it -- is the one that touches the store. */
}

/* H'2281A2. The same two numbers again, with two differences: the panel is
 * fetched back out of the second store before they are drawn, and nothing
 * is put away afterwards -- module_size_show ends with module_area_save and
 * this one does not. The H'B0 that nothing appends is here too. */
void module_area_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)(0x000C * (u16)REG8(0x00115C6EUL));

    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                0x000E8B00UL, LCD_FRAME_A);

    int_to_decimal((short)(u16)((u16)REG8(0x001158FFUL + e) +
                               (u16)REG8(0x001158FEUL + e)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_top((const char *)0x0011EEF4UL);

    int_to_decimal((short)REG16(0x0011EEB0UL), (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0xB0;
    REG8(0x0011EEB3UL) = 0x00;
    module_label_right_foot((const char *)0x0011EEF4UL);

    module_size_labels((short)across, (short)down);
}

void module_scale_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)(0x000C * (u16)REG8(0x00115C6EUL));

    /* H'2282A6. The design's own rectangle brought back from H'0E8B00
     * before any of the labels; V2 has nothing like it here. */
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                0x000E8B00UL, LCD_FRAME_A);

    int_to_decimal((short)(u16)((u16)REG8(0x001158FEUL + e) << 1),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_mid_top((const char *)0x0011EEF4UL);

    int_to_decimal((short)(u16)((u16)REG8(0x001158FFUL + e) << 1),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_mid_second((const char *)0x0011EEF4UL);

    /* H'2283A0 and H'228404 read H'115905 and H'115900, not V2's H'119F6D
     * and H'119F68: the pair analysis/unplaced_ram.md places at -H'4668. */
    int_to_decimal((short)(u16)(0x00C8 -
                       (u16)((u16)REG8(0x00115905UL + e) << 1)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_low((const char *)0x0011EEF4UL);

    int_to_decimal((short)(u16)(0x00C8 -
                       (u16)((u16)REG8(0x00115900UL + e) << 1)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_mid((const char *)0x0011EEF4UL);

    module_size_labels((short)across, (short)down);
    /* H'228466 is the last call and H'228476 the RTS. V3 calls its two
     * label routines here -- H'22A206, which writes the speed, and
     * H'22A204, which is one RTS -- and this build calls neither; the port
     * also had a module_area_save, and V1 has none, the same way
     * module_size_show had one. */
}

/* H'22FD32. The whole picking grid laid out: three rows of five, the four
 * arrows put in the state the position calls for, and the strip along the
 * bottom copied back from the buffer it is kept in.
 *
 * The three rows do not count what is left the same way -- the first takes
 * four off, the second adds one and the third takes nine off -- but all
 * three stop at five, so only the last page tells them apart. */
void module_grid_draw(void)
{
    short room;

    room = (short)((u16)module_thumb_total() - (u16)((u16)MOD_PAGE + 0x0004));
    if (room > 0x0005) room = 0x0005;
    if (room >= 0) module_thumb_row_draw(0x00, (u16)MOD_PAGE, (u8)room);

    room = (short)((u16)((u16)module_thumb_total() - (u16)MOD_PAGE) + 1);
    if (room > 0x0005) room = 0x0005;
    if (room >= 0) {
        module_thumb_row_draw(0x01, (u16)((u16)MOD_PAGE + 0x0005), (u8)room);
    }

    room = (short)((u16)module_thumb_total() - (u16)((u16)MOD_PAGE + 0x0009));
    if (room > 0x0005) room = 0x0005;
    if (room >= 0) {
        module_thumb_row_draw(0x02, (u16)((u16)MOD_PAGE + 0x000A), (u8)room);
    }

    if (MOD_PAGE != 0) module_page_arrow_back(0x01);
    else               module_page_arrow_back(0x00);

    if ((short)((u16)((u16)module_thumb_total() - (u16)MOD_PAGE) + 1) > 0x000F) {
        module_page_arrow_on(0x01);
    } else {
        module_page_arrow_on(0x00);
    }

    if (MOD_POS != 0) module_list_arrow_back(0x01);
    else              module_list_arrow_back(0x00);

    if (MOD_POS >= MOD_COUNT) module_list_arrow_on(0x00);
    else                      module_list_arrow_on(0x01);

    region_copy(MOD_STRIP_X0, MOD_STRIP_Y0,
                (u16)(MOD_STRIP_X0 + 0x00BB), (u16)(MOD_STRIP_Y0 + 0x0023),
                MOD_STRIP_Y0, MOD_SAVE, LCD_FRAME_A);
}

/* H'22CA3E. The three hoop pictures down the side, lit for the hoops the
 * design still fits in.
 *
 * The design's size comes out of two tables indexed by its own number --
 * H'100BEE across and H'100C26 down -- doubled and scaled by the slot's own
 * two percentages. Each picture has a pair of limits and goes out as soon as
 * either measurement is past its own.
 */
void module_hoop_pictures(void)
{
    const u32 i2 = (u32)(long)(short)(u16)((u16)(
        (u16)REG8(0x00115A4EUL + (u32)(long)(short)(u16)(
            0x0012 * (u16)REG8(0x00115C6EUL))) << 1));
    const u32 s16 = (u32)(long)(short)(u16)(
        0x000C * (u16)REG8(0x00115C6EUL));

    const float across = (float)(u32)REG16(0x00100BEEUL + i2) * 2.0f *
                         (float)(u32)REG8(0x001158FEUL + s16) / 100.0f;
    const float down   = (float)(u32)REG16(0x00100C26UL + i2) * 2.0f *
                         (float)(u32)REG8(0x001158FFUL + s16) / 100.0f;

    if ((short)(long)across > 0x060E || (short)(long)down > 0x07D0) {
        module_step_picture(0x01, 0x00);
    } else {
        module_step_picture(0x01, 0x01);
    }

    if ((short)(long)across > 0x03E8 || (short)(long)down > 0x0514) {
        module_step_picture(0x02, 0x00);
    } else {
        module_step_picture(0x02, 0x01);
    }

    if ((short)(long)across > 0x0258 || (short)(long)down > 0x0190) {
        module_step_picture(0x03, 0x00);
    } else {
        module_step_picture(0x03, 0x01);
    }
}

/* H'22CC56. The hoop drawn as a rectangle round the middle of the screen:
 * the two half-sizes at H'115C5A and H'115C5C scaled by H'0.076, taken out
 * from the centre at x H'73 and y H'9E.
 *
 * H'110C8C of seven is the hoop that gets a double outline -- eight lines
 * rather than four, one pair inside the other and two more across it. */
void module_hoop_outline(void)
{
    const float k = 0.0759999976f;
    const short w = (short)(long)((float)(u32)REG16(0x00115C5AUL) / 2.0f * k);
    const short h = (short)(long)((float)(u32)REG16(0x00115C5CUL) / 2.0f * k);
    const u16 left  = (u16)(0x0073 - w);
    const u16 right = (u16)(w + 0x0073);
    const u16 top   = (u16)(0x009E - h);
    const u16 base  = (u16)(h + 0x009E);

    if (REG8(0x00110C8CUL) == 0x07) {
        draw_line((u16)(left - 1), (u16)(top + 1),
                  (u16)(right + 1), (u16)(top + 1), LCD_FRAME_A, 0x02);
        draw_line((u16)(right + 1), (u16)(top + 1),
                  (u16)(right + 1), base, LCD_FRAME_A, 0x02);
        draw_line((u16)(right + 1), base,
                  (u16)(left - 1), base, LCD_FRAME_A, 0x02);
        draw_line((u16)(left - 1), base,
                  (u16)(left - 1), (u16)(top + 1), LCD_FRAME_A, 0x02);
        draw_line((u16)(left - 1), (u16)(top - 1),
                  (u16)(right + 1), (u16)(top - 1), LCD_FRAME_A, 0x02);
        draw_line((u16)(left - 1), (u16)(base + 1),
                  (u16)(right + 1), (u16)(base + 1), LCD_FRAME_A, 0x02);
        draw_line((u16)(left - 1), top,
                  (u16)(right + 1), top, LCD_FRAME_A, 0x02);
        draw_line((u16)(left - 1), base,
                  (u16)(right + 1), base, LCD_FRAME_A, 0x02);
        return;
    }

    draw_line((u16)(left - 1), (u16)(top - 1),
              (u16)(right + 1), (u16)(top - 1), LCD_FRAME_A, 0x02);
    draw_line((u16)(right + 1), (u16)(top - 1),
              (u16)(right + 1), (u16)(base + 1), LCD_FRAME_A, 0x02);
    draw_line((u16)(right + 1), (u16)(base + 1),
              (u16)(left - 1), (u16)(base + 1), LCD_FRAME_A, 0x02);
    draw_line((u16)(left - 1), (u16)(base + 1),
              (u16)(left - 1), (u16)(top - 1), LCD_FRAME_A, 0x02);
}

/* H'231636 is module_sew_step, not module_run_fetch -- see that routine.
 *
 * module_run_fetch is not in V1 at all. V2's is H'240A3E, 461 instructions
 * walked by H'11A349, and three things say V1 has no such machine:
 *
 *  1. H'11A349 is the worst stale address in the tree -- 53 places in the C
 *     and V1 refs 0. 30 of those 53 are in this routine and in
 *     module_fetch_step, the other step machine, which is already marked
 *     unreachable.
 *
 *  2. V2 calls it from three places. Two are in module_sew_screen, at
 *     H'22F620 and H'22F6C8, and at neither does V1 call anything: where V2
 *     runs sew_step and then run_fetch, V1 runs sew_step and goes on. The
 *     third is inside module_reply_buffer, which V1 has not placed.
 *
 *  3. The byte is not merely untranslated, which is the thing worth
 *     checking before deleting a routine. module_busy exists in both builds
 *     and is 63% aligned, and its states H'08 and H'09 are where the C asks
 *     about both step counters. V1's arms, at H'234280 and H'234298, are
 *     two tests each: H'110C8E bit 5, and H'110CBA. No H'104078, no
 *     H'11A349, no H'114D71, no H'110CA8, no H'11A346. There is nothing for
 *     H'11A349 to have been translated into.
 *
 * So module_sew_screen's two arms are, in V1: call sew_step, and if it says
 * nought carry on. Removed with its 29 cases, which were calling
 * module_sew_step.
 *
 * Still V2's in module_sew_screen itself, and left for its own pass:
 * case H'0001 calls message_show_held before sew_step where V1 calls it
 * after the H'110CA8 store; case H'0015 calls it at all, where V1's arm at
 * H'227C46 starts with the sew_step call; and case H'0014 has no test of
 * H'110C8F bit 0, which V1's arm at H'227C26 turns back on.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * The marks inside the hoop's rectangle: a dashed cross through the middle,
 * and for two of the hoops something more. The rectangle is worked out the
 * same way module_hoop_outline does it, and the middle and the quarter are
 * then plain integer division of the sides. Every dash is a line two pixels
 * long, five apart down the cross and eight apart on the quarter lines.
 *
 * Hoop H'AC gets four more dashed lines, one a quarter in from each side.
 * Hoops H'07 and H'03 get a dashed circle instead, of the quarter's radius:
 * thirty-six chords of five degrees, ten degrees apart, which is why this
 * would be the only drawing routine in the machine that needs a sine.
 *
 * It is not in V1. H'22CC56, which its eight cases named, is
 * module_hoop_outline -- the two shared an address, and the original there
 * tests H'110C8C against H'07 straight after working the rectangle out and
 * then draws the eight straight lines of the outline. Nor is the routine
 * anywhere else: CMP.B #H'AC does not occur once in V1's image, and the
 * only CMP.W #H'0168 is a rotation wrap in a screen handler. The one place
 * V2 calls it, the tail of module_design_outline, is H'235CE0 in V1, and
 * that goes straight from H'22CC56 to the H'110CC2 test.
 */
void module_hoop_marks(void)
{
    const float k = 0.0759999976f;
    short w, h, left, right, top, base, cx, cy, qw, qh, at;

    if (REG8(0x00110C8CUL) == 0) return;

    w = (short)(long)((float)(u32)REG16(0x00115C5AUL) / 2.0f * k);
    left  = (short)(0x0073 - w);
    right = (short)(w + 0x0073);
    h = (short)(long)((float)(u32)REG16(0x00115C5CUL) / 2.0f * k);
    top  = (short)(0x009E - h);
    base = (short)(h + 0x009E);

    cx = (short)((short)((short)(right - left) / (short)2) + left);
    cy = (short)((short)((short)(base - top) / (short)2) + top);
    qw = (short)((short)(right - left) / (short)4);
    qh = (short)((short)(base - top) / (short)4);

    for (at = cy; at < base; at = (short)(at + 5)) {
        draw_line((u16)cx, (u16)at, (u16)cx, (u16)(at + 2), LCD_FRAME_A, 0x02);
    }
    for (at = cy; at > top; at = (short)(at - 5)) {
        draw_line((u16)cx, (u16)at, (u16)cx, (u16)(at - 2), LCD_FRAME_A, 0x02);
    }
    for (at = cx; at < right; at = (short)(at + 5)) {
        draw_line((u16)at, (u16)cy, (u16)(at + 2), (u16)cy, LCD_FRAME_A, 0x02);
    }
    for (at = cx; at > left; at = (short)(at - 5)) {
        draw_line((u16)at, (u16)cy, (u16)(at - 2), (u16)cy, LCD_FRAME_A, 0x02);
    }

    if (REG8(0x00110C8CUL) == 0xAC) {
        for (at = cy; at < base; at = (short)(at + 8)) {
            draw_line((u16)(qw + cx), (u16)at, (u16)(qw + cx), (u16)(at + 2),
                      LCD_FRAME_A, 0x02);
            draw_line((u16)(cx - qw), (u16)at, (u16)(cx - qw), (u16)(at + 2),
                      LCD_FRAME_A, 0x02);
        }
        for (at = cy; at > top; at = (short)(at - 8)) {
            draw_line((u16)(qw + cx), (u16)at, (u16)(qw + cx), (u16)(at - 2),
                      LCD_FRAME_A, 0x02);
            draw_line((u16)(cx - qw), (u16)at, (u16)(cx - qw), (u16)(at - 2),
                      LCD_FRAME_A, 0x02);
        }
        for (at = cx; at < right; at = (short)(at + 8)) {
            draw_line((u16)at, (u16)(qh + cy), (u16)(at + 2), (u16)(qh + cy),
                      LCD_FRAME_A, 0x02);
            draw_line((u16)at, (u16)(cy - qh), (u16)(at + 2), (u16)(cy - qh),
                      LCD_FRAME_A, 0x02);
        }
        for (at = cx; at > left; at = (short)(at - 8)) {
            draw_line((u16)at, (u16)(qh + cy), (u16)(at - 2), (u16)(qh + cy),
                      LCD_FRAME_A, 0x02);
            draw_line((u16)at, (u16)(cy - qh), (u16)(at - 2), (u16)(cy - qh),
                      LCD_FRAME_A, 0x02);
        }
    }

    if (REG8(0x00110C8CUL) != 0x07 && REG8(0x00110C8CUL) != 0x03) return;

    for (at = 0; at < 0x0168; at = (short)(at + 10)) {
        const float a = (float)(long)at * 3.14159012f / 180.0f;
        const short ax = (short)(long)((float)(long)qw * float_cos(a));
        const short ay = (short)(long)((float)(long)qw * float_sin(a));
        const float b = (float)(long)(short)(at + 5) * 3.14159012f / 180.0f;
        const short bx = (short)(long)((float)(long)qw * float_cos(b));
        const short by = (short)(long)((float)(long)qw * float_sin(b));

        draw_line((u16)(ax + cx), (u16)(ay + cy),
                  (u16)(bx + cx), (u16)(by + cy), LCD_FRAME_A, 0x02);
    }
}

/* The ROM negates a float by flipping the sign bit and leaves one whose top
 * word is nought alone, so a zero stays positive. */
static float float_flip(float x)
{
    const u32 u = f2u(x);

    if ((u16)(u >> 16) != 0) return u2f(u ^ 0x80000000UL);
    return x;
}

/* One corner of the design turned by the angle and put where it belongs on
 * the screen: x out from H'73 and y up from H'9E, both with the design's own
 * offset added. */
static void module_turn_point(float px, float py, float cs, float sn,
                              float ox, float oy, short *x, short *y)
{
    *x = (short)((short)((short)(long)(px * cs - py * sn) +
                         (short)(long)ox) + 0x0073);
    *y = (short)((short)((short)(long)(py * cs + px * sn) -
                         (short)(long)oy) + 0x009E);
}

/* NO V1 ADDRESS: inlined. The port gave this H'23E93A, which is V2's,
 * and V1 has no routine of its own here -- the code is written out at
 * H'23505A, inside module_design_outline. It is kept as a helper of the port's
 * because two places want it, and it keeps no address rather than a
 * wrong one.
 */
void module_design_corners(void)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        0x000C * (u16)REG8(0x00115C6EUL));
    const u32 idx = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x00115A4EUL + (u32)(long)(short)(u16)(
            0x0012 * (u16)REG8(0x00115C6EUL))) << 1));
    float ang, cs, sn, sx, sy, ox, oy;
    short w, h, w2, h2;
    short x1, y1, x2, y2, x3, y3, x4, y4;
    short ax, ay, bx, by, cx2, cy2;

    ang = ((float)(u32)REG8(0x00115904UL + s16) * 5.0f + -180.0f) *
          0.0174532775f;
    cs = float_cos(float_flip(ang));
    sn = float_sin(float_flip(ang));

    sx = (float)(u32)REG8(0x001158FEUL + s16) * 2.0f / 100.0f * 0.0759999976f;
    sy = (float)(u32)REG8(0x001158FFUL + s16) * 2.0f / 100.0f * 0.0759999976f;
    w = (short)(long)(sx * (float)(u32)REG16(0x00100BEEUL + idx));
    h = (short)(long)(sy * (float)(u32)REG16(0x00100C26UL + idx));

    /* H'235342 and H'235362. The centre offsets are the SIGNED BYTE pair in
     * the H'0C-byte slot record, not V2's words at H'119F72 on a 16-byte
     * stride, and they carry TEN times the scale of V2's. */
    ox = (float)(long)(short)(signed char)REG8(0x00115907UL + s16)
         * (10.0f * 0.0759999976f);
    oy = (float)(long)(short)(signed char)REG8(0x00115908UL + s16)
         * (10.0f * 0.0759999976f);

    w2 = (short)((short)((short)-w / (short)2) + w);
    h2 = (short)((short)((short)-h / (short)2) + h);

    module_turn_point((float)(long)(short)((short)-w / (short)2),
                      (float)(long)(short)((short)-h / (short)2),
                      cs, sn, ox, oy, &x1, &y1);
    module_turn_point((float)(long)w2,
                      (float)(long)(short)((short)-h / (short)2),
                      cs, sn, ox, oy, &x2, &y2);
    module_turn_point((float)(long)w2, (float)(long)h2,
                      cs, sn, ox, oy, &x3, &y3);
    module_turn_point((float)(long)(short)((short)-w / (short)2),
                      (float)(long)h2, cs, sn, ox, oy, &x4, &y4);

    if (REG8(0x00115903UL + s16) == 0) {
        module_turn_point((float)(long)(short)(w2 + 2),
                          (float)(long)(short)(h2 - 2),
                          cs, sn, ox, oy, &ax, &ay);
        module_turn_point((float)(long)(short)(w2 + 2),
                          (float)(long)(short)(h2 + 2),
                          cs, sn, ox, oy, &bx, &by);
        module_turn_point((float)(long)(short)(w2 - 2),
                          (float)(long)(short)(h2 + 2),
                          cs, sn, ox, oy, &cx2, &cy2);
    } else {
        module_turn_point(float_flip((float)(long)(short)(w2 + 2)),
                          (float)(long)(short)(h2 - 2),
                          cs, sn, ox, oy, &ax, &ay);
        module_turn_point(float_flip((float)(long)(short)(w2 + 2)),
                          (float)(long)(short)(h2 + 2),
                          cs, sn, ox, oy, &bx, &by);
        module_turn_point(float_flip((float)(long)(short)(w2 - 2)),
                          (float)(long)(short)(h2 + 2),
                          cs, sn, ox, oy, &cx2, &cy2);
    }

    /* A corner a pixel out of square snapped back to its neighbour. */
    if (abs_short((short)(x1 - x2)) == 1) x1 = x2;
    if (abs_short((short)(x2 - x3)) == 1) x2 = x3;
    if (abs_short((short)(x3 - x4)) == 1) x3 = x4;
    if (abs_short((short)(x4 - x1)) == 1) x4 = x1;
    if (abs_short((short)(y1 - y2)) == 1) y1 = y2;
    if (abs_short((short)(y2 - y3)) == 1) y2 = y3;
    if (abs_short((short)(y3 - y4)) == 1) y3 = y4;
    if (abs_short((short)(y4 - y1)) == 1) y4 = y1;

    REG16(0x0011EF02UL) = (u16)x1;
    REG16(0x0011EF04UL) = (u16)x2;
    REG16(0x0011EF06UL) = (u16)y1;
    REG16(0x0011EF08UL) = (u16)y2;
    REG16(0x0011EF0CUL) = (u16)x3;
    REG16(0x0011EF10UL) = (u16)y3;
    REG16(0x0011EF0EUL) = (u16)x4;
    REG16(0x0011EF12UL) = (u16)y4;
    REG16(0x0011EF14UL) = (u16)ax;
    REG16(0x0011EF16UL) = (u16)ay;
    REG16(0x0011EF18UL) = (u16)bx;
    REG16(0x0011EF1AUL) = (u16)by;
    REG16(0x0011EF1CUL) = (u16)cx2;
    REG16(0x0011EF1EUL) = (u16)cy2;
    REG16(0x0011EF0AUL) = (u16)REG8(0x00115904UL + s16);
}

/* H'234FA2. The design's outline drawn where H'23E93A says it is.
 *
 * The corners of the last one drawn are still in the twelve words, and the
 * first thing this does with them is draw the same six lines again in black
 * -- which is the whole of how the old outline comes off without touching
 * anything else in the buffer. Then the new corners are worked out and the
 * six lines drawn again in colour three.
 *
 * It does not run every pass: H'11EF6E counts H'47 of them, and only then
 * is there anything to draw. The wait is unconditional here. V2 opens with
 * a test of H'119E87 (H'115890 in this build's map) and jumps straight to
 * the drawing when it is set -- the screen has just changed and the outline
 * is wanted at once -- and this build has no such bypass: H'115890 is not
 * read anywhere in the routine.
 */
void module_design_outline(void)
{
    if (link_idle3() == 0) { REG8(0x0011EF6EUL) = 0x00; return; }

    /* H'234FEA. There is one wait here, of H'46. V3 has a second and much
     * shorter one of two, chosen by a flag byte (H'114DB0 there, which is
     * H'11EEC4 here) that this build never reads at all. */
    if (REG8(0x0011EF6EUL) <= 0x46) {
        REG8(0x0011EF6EUL) = (u8)(REG8(0x0011EF6EUL) + 1);
        return;
    }

    REG8(0x0011EF6EUL) = 0x00;
    if (REG8(0x00110CC2UL) == 0x0B) {
        /* H'235018. V3 clears H'10003B as well on the way out of here;
         * this build branches to the exit straight after the BCLR. */
        REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) & (u8)~0x10);
        return;
    }

    if (REG16(0x0011EF02UL) == 0) module_area_clear_front();

    /* The last outline taken off, in black. */
    draw_line(REG16(0x0011EF02UL), REG16(0x0011EF06UL),
              REG16(0x0011EF04UL), REG16(0x0011EF08UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011EF04UL), REG16(0x0011EF08UL),
              REG16(0x0011EF0CUL), REG16(0x0011EF10UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011EF0CUL), REG16(0x0011EF10UL),
              REG16(0x0011EF0EUL), REG16(0x0011EF12UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011EF0EUL), REG16(0x0011EF12UL),
              REG16(0x0011EF02UL), REG16(0x0011EF06UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011EF14UL), REG16(0x0011EF16UL),
              REG16(0x0011EF18UL), REG16(0x0011EF1AUL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011EF18UL), REG16(0x0011EF1AUL),
              REG16(0x0011EF1CUL), REG16(0x0011EF1EUL), LCD_FRAME_A, 0x00);

    /* H'23524E. V2 puts a nought in H'10003B here as well; H'10003B is
     * not touched anywhere in V1's routine. */
    REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) & (u8)~0x10);

    module_design_corners();

    draw_line(REG16(0x0011EF02UL), REG16(0x0011EF06UL),
              REG16(0x0011EF04UL), REG16(0x0011EF08UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011EF04UL), REG16(0x0011EF08UL),
              REG16(0x0011EF0CUL), REG16(0x0011EF10UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011EF0CUL), REG16(0x0011EF10UL),
              REG16(0x0011EF0EUL), REG16(0x0011EF12UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011EF0EUL), REG16(0x0011EF12UL),
              REG16(0x0011EF02UL), REG16(0x0011EF06UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011EF14UL), REG16(0x0011EF16UL),
              REG16(0x0011EF18UL), REG16(0x0011EF1AUL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011EF18UL), REG16(0x0011EF1AUL),
              REG16(0x0011EF1CUL), REG16(0x0011EF1EUL), LCD_FRAME_A, 0x03);

    /* H'235CE0. V2 draws the marks inside the hoop here as well; this
     * build has no such routine. */
    module_hoop_outline();

    /* The two states that are sewing are the only ones that want the size
     * put up with it. */
    if (REG8(0x00110CC2UL) != 0x08 && REG8(0x00110CC2UL) != 0x09) return;

    {
        const u32 idx = (u32)(long)(short)(u16)(
            (u16)((u16)REG8(0x00115A4EUL + (u32)(long)(short)(u16)(
                0x0012 * (u16)REG8(0x00115C6EUL))) << 1));
        const u16 a = (u16)(REG16(0x00100BEEUL + idx) / 10);
        const u16 b = (u16)(REG16(0x00100C26UL + idx) / 10);

        REG16(0x0011EF32UL) = b;
        REG16(0x0011EF30UL) = a;
        module_size_labels((short)a, (short)b);
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_stitches_walk, which is itself unreachable. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23E6EC. One block of the stitch stream drawn.
 *
 * A block's record says which of two kinds it is. Kind one is a one-bit
 * picture -- [1] bytes to a row and [2] rows -- whose middle is put at the
 * offset in words 6 and 8 scaled the way everything else in here is scaled,
 * and drawn a bit at a time in [colour]. Kind two is not a picture at all:
 * eight bytes that are the hoop's four corners, which go into the same words
 * at H'11EF02 the design's outline uses and are then drawn as a frame.
 *
 * [mode] says which buffer: one the front, two the back.
 */
/* NOT PLACED. H'23E6EC is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_block_draw(const u8 *rec, u8 colour, u8 mode)
{
    u32 p = REG32((u32)(unsigned long)(rec + 0x10)) + (u32)rec[0x14];

    if (rec[0] == 0x01) {
        const float t = 5.0f * 0.0759999976f;
        const float fx =
            (float)(long)(short)REG16((u32)(unsigned long)(rec + 0x06)) * t;
        const float fy =
            (float)(long)(short)REG16((u32)(unsigned long)(rec + 0x08)) * t;
        const short half = (short)((short)(u16)((u16)rec[1] << 3) / (short)2);
        const u16 mid = (u16)((u16)rec[2] / 2);
        const short x0 = (short)((short)((short)(long)fx - half) + 0x0073);
        const short y0 = (short)((short)((short)-(short)(long)fy -
                                         (short)mid) + 0x009E);
        u16 row;

        for (row = 0; row < (u16)rec[2]; row++) {
            u16 bi;
            u16 px = 0;

            for (bi = 0; bi < (u16)rec[1]; bi++) {
                const u8 byte = REG8(p);
                u8 mask = 0x80;
                u16 k;

                for (k = 0; k < 0x0008; k++) {
                    if ((u8)(byte & mask) == mask) {
                        if (mode == 0x01) {
                            plot_pixel((u16)(x0 + px), (u16)(y0 + row),
                                       LCD_FRAME_A, colour);
                        } else if (mode == 0x02) {
                            plot_pixel_back((u16)(x0 + px), (u16)(y0 + row),
                                            colour);
                        }
                    }
                    mask = (u8)(mask >> 1);
                    px = (u16)(px + 1);
                }
                p++;
            }
        }
        return;
    }

    if (rec[0] != 0x02) return;

    link_counters_clear();
    REG16(0x0011EF02UL) = (u16)REG8(p); p++;
    REG16(0x0011EF06UL) = (u16)REG8(p); p++;
    REG16(0x0011EF04UL) = (u16)REG8(p); p++;
    REG16(0x0011EF08UL) = (u16)REG8(p); p++;
    REG16(0x0011EF0CUL) = (u16)REG8(p); p++;
    REG16(0x0011EF10UL) = (u16)REG8(p); p++;
    REG16(0x0011EF0EUL) = (u16)REG8(p); p++;
    REG16(0x0011EF12UL) = (u16)REG8(p);

    if (mode == 0x01)      module_frame_front(colour);
    else if (mode == 0x02) module_frame_back(colour);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_stitches_draw, which only module_screen_tick calls. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23E5CE. The stitch stream walked and drawn.
 *
 * [which] of H'FF is the whole of it: the buffer is blacked first, every
 * block but [skip] is drawn, and the area is then dithered over with black on
 * every other pixel -- which is what greys the part of the hoop the design
 * does not reach. Any other [which] is that one block on its own, with
 * nothing blacked and no dither.
 *
 * A record the stream cannot give up stops the walk rather than skipping it.
 */
/* NOT PLACED. H'23E5CE is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_stitches_walk(u8 which, u8 colour, u8 mode, u8 skip)
{
    u8 rec[0x18];
    u8 k;
    u16 y;
    u8 odd;

    if (which != 0xFF) {
        if (pattern_record_at(rec, which) == 0) return;
        module_block_draw(rec, colour, mode);
        return;
    }

    if (mode == 0x01)      module_area_clear_front();
    else if (mode == 0x02) module_area_clear_back();

    for (k = 1; k <= REG8(0x0011A34CUL); k++) {
        if (skip == k) continue;
        if (pattern_record_at(rec, k) == 0) return;
        module_block_draw(rec, colour, mode);
    }

    odd = 0x00;
    for (y = 0x0055; y < 0x00E8; y++) {
        u16 x;

        odd = (u8)(odd == 0x01 ? 0x00 : 0x01);
        for (x = 0x0028; x < 0x00BF; x = (u16)(x + 2)) {
            if (mode == 0x01) {
                plot_pixel((u16)(x + odd), y, LCD_FRAME_A, 0x00);
            } else if (mode == 0x02) {
                plot_pixel_back((u16)(x + odd), y, 0x00);
            }
        }
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_screen_tick, which nothing calls. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23E59E. The whole stream drawn into the back buffer, and the design's
 * corners worked out to go with it. The slot's own block is the one left
 * out. */
/* NOT PLACED. H'23E59E is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_stitches_draw(void)
{
    if (REG8(0x0011A34CUL) == 0) return;

    module_area_clear_back();
    module_stitches_walk(0xFF, 0x02, 0x02, (u8)(REG8(0x00115C6EUL) + 1));
    module_design_corners();
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'246102. What the module's screens do on a pass that is not a press.
 *
 * It is held off two ways. H'11EF6F counts H'7D passes down, and only when it
 * reaches nought is there anything to do -- unless H'115890 says the screen
 * has just changed with nothing else pending, which puts it through at once.
 * H'114D71, the module reporting, stops it altogether.
 *
 * Then H'110CC2 picks one of twelve. States nought, one, ten and eleven do
 * nothing; the rest all begin by looking at H'110CBA, which is the flag that
 * says a message is still going out, and leave the counters alone when it is
 * up so that the same pass is tried again.
 */
/* NOT PLACED. H'246102 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_screen_tick(void)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        0x000C * (u16)REG8(0x00115C6EUL));

    if (REG8(0x00114D71UL) != 0) {
        REG8(0x0011F102UL) = 0x00;
        REG8(0x00115890UL) = 0x00;
        REG8(0x00110CBCUL) = 0x00;
        return;
    }

    if (REG8(0x0011F102UL) == 0 && REG8(0x00115890UL) == 0) {
        REG8(0x0011EF6FUL) = 0x7D;
    }

    if (!(REG8(0x00115890UL) != 0 && REG8(0x0011A661UL) == 0)) {
        if (REG8(0x0011F102UL) == 0) return;
    }

    if (REG8(0x0011EF6FUL) != 0) {
        REG8(0x0011EF6FUL) = (u8)(REG8(0x0011EF6FUL) - 1);
        return;
    }

    if (REG8(0x00115890UL) != 0) REG8(0x0011F102UL) = 0x00;
    REG8(0x0011EF6FUL) = 0x7D;
    REG8(0x00104075UL) = 0x00;

    switch (REG8(0x00110CC2UL)) {
    case 0x02:
    case 0x03:
        if (REG8(0x00110CBAUL) != 0) return;
        if (REG8(0x00110CBCUL) != 0) {
            REG8(0x00110CB2UL) = 0x01;
            REG8(0x00110CDFUL) = 0x01;
        }
        break;

    case 0x04:
        if (REG8(0x00110CBAUL) != 0) return;
        /* H'23611E. V2 draws the percentage and the pause button here;
         * this build draws neither, and the call after box five is
         * module_busy with its answer thrown away, not module_link_wake. */
        module_box6_press(REG8(0x00110CC7UL));
        (void)module_busy();
        REG8(0x00110C98UL) = 0x09;
        REG8(0x00110C9CUL) = 0x01;
        REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) & (u8)~0x01);
        REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) & (u8)~0x02);
        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    MOD_SAVE, LCD_FRAME_A);
        module_colour_bitmap(REG8(0x00110CBDUL));
        label_colours();
        module_size_labels((short)REG16(0x0011EF30UL),
                           (short)REG16(0x0011EF32UL));
        label_minutes((short)REG16(0x0011EF34UL));
        REG8(0x0011EF36UL) = 0x00;
        /* and V3 greys box A here, which this build does not. */
        break;

    case 0x05:
        if (REG8(0x00110CBAUL) != 0) return;
        module_link_wake();
        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    MOD_SAVE, LCD_FRAME_A);
        module_colour_bitmap(REG8(0x00110CBDUL));
        module_size_labels((short)REG16(0x0011EF30UL),
                           (short)REG16(0x0011EF32UL));
        label_minutes((short)REG16(0x0011EF34UL));
        REG8(0x00110CC9UL) = 0x01;
        break;

    case 0x06:
        if (REG8(0x00110CBAUL) != 0) return;
        module_link_wake();
        if (REG8(0x00110CBCUL) != 0) module_grid_draw();
        break;

    case 0x07:
        if (REG8(0x00110CBAUL) != 0) return;
        module_colours_show();
        module_box34_pick(0x01);
        module_box34_pick(0x00);
        if (REG8(0x0011F102UL) != 0) module_area_restore();
        if (REG8(0x000FFFF6UL) != 0) {
            hitbox_paint((u16)((u16)REG8(0x000FFFF6UL) + 4), 0x01);
        }
        module_stitches_draw();
        if (REG8(0x00110CBCUL) != 0 && REG8(0x0011F102UL) == 0) {
            REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) | 0x10);
            module_design_outline();
        } else {
            module_hoop_outline();
        }
        /* module_area_save was a third copy of embroidery_panel_save;
         * this arm is unreachable anyway. */
        embroidery_panel_save();
        /* H'236250 is module_colours_show, box one picked, box nought
         * picked, and then bit 4 of H'110C8E when H'110CBC is up -- four
         * things. Everything else here is V2's, H'104071 included, and
         * H'104071 is not one of V1's bytes at all. Not corrected: the
         * whole arm wants reading against H'236276 and its neighbours
         * first, and no case covers it. */
        if (REG8(0x00110C8FUL) & 0x02) {
            if (REG8(0x00104071UL) == 0x01) module_box34_pick(0x00);
            else                            module_box34_pick(0x01);
        }
        /* V3 presses the colour strip back where H'100039 says it was and
         * then greys box three. This build has neither the byte nor any of
         * the twelve instructions that go with it -- H'236272 goes straight
         * to the tail. */
        break;

    case 0x08:
        if (REG8(0x00110CBAUL) != 0) return;
        module_box4_press(REG8(0x00115903UL + s16));
        module_hoop_pictures();
        module_stitches_draw();
        if (REG8(0x00110CBCUL) != 0) {
            REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) | 0x10);
            module_design_outline();
        } else {
            module_hoop_outline();
        }
        module_size_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        break;

    case 0x09:
        if (REG8(0x00110CBAUL) != 0) return;
        module_hoop_pictures();
        module_stitches_draw();
        if (REG8(0x00110CBCUL) != 0) {
            REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) | 0x10);
            module_design_outline();
        } else {
            module_hoop_outline();
        }
        module_scale_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        break;

    default:
        break;
    }

    REG8(0x0011F102UL) = 0x00;
    REG8(0x00115890UL) = 0x00;
    REG8(0x00110CBCUL) = 0x00;
}

/* The slot's own block index, re-read every time it is wanted: the routines
 * that clear the slate move H'115C6E on, so a copy taken at the top would be
 * the wrong block by the time it is used. */
static u32 module_slot12(void)
{
    return (u32)(long)(short)(u16)(0x0012 * (u16)REG8(0x00115C6EUL));
}

/* H'231636. Whether a design may start at all, and nothing else.
 *
 * V2 has a twelve-step machine here, 488 instructions walked by a step
 * counter in H'104078, which sends message H'0B, puts the machine on a
 * screen, sends nine more messages one per call and leaves it sewing. None
 * of that is in this build. V1's routine is thirty-five instructions: send
 * H'0B, ask three questions, and either bail to the settings screen or say
 * nothing is in the way.
 *
 * H'104078 is the proof, and it is the second worst stale address in the
 * tree -- 28 places in the C, and V1's code does not mention it once. Nor
 * H'104075, which V2 stores the answer to the message in and this build
 * discards, nor H'104071, nor H'11F352 that carried [which] from step
 * nought to step one. The step machine is V2's, and so is its argument:
 * V1's two call sites in module_sew_screen load no register before the JSR.
 *
 * What the three questions are:
 *
 *   the slot says one and H'110C8F bit 0 is clear   -- already sewn
 *   H'110C8A bit 14                                 -- something asked
 *   H'0FFFF7 is two                                 -- the module refused
 *
 * Any of them and it clears the buffers and goes to settings, answering
 * H'01 so the caller turns back. H'0FFFF7 is this build's H'104072: V2 tests
 * it for five values here, V1 for one.
 *
 * Nothing in it waits except module_send_0B, which waits twice and turns the
 * host service over while it does. With no module answering the link that
 * wait does not end, which is what the cases find.
 */
u8 module_sew_step(void)
{
    REG8(0x00110CC2UL) = 0x00;
    /* The answer is dropped: V2 keeps it in H'104075, a byte V1 has not. */
    module_send_0B();

    if (REG8(0x00115A51UL + module_slot12()) == 0x01 &&
        !(REG8(0x00110C8FUL) & 0x01)) {
        module_buffers_clear();
        module_go_settings();
        return 0x01;
    }

    /* A word load and a test of its top byte's bit 6 -- H'231674. */
    if (REG16(0x00110C8AUL) & 0x4000) {
        module_buffers_clear();
        module_go_settings();
        return 0x01;
    }

    if (REG8(0x000FFFF7UL) == 0x02) {
        module_buffers_clear();
        module_go_settings();
        return 0x01;
    }

    return 0x00;
}

/* H'231786. The run through one colour, five steps of it.
 *
 * H'0FFFF8 says which step, and the whole walk is one call: each step ends
 * by servicing the host, and then, while the step number is still under
 * five, the walk goes round again.
 *
 * V2 has seven steps in 343 instructions; V1 has five in 184, and 164 of
 * them line up. The two V2 has on top are its steps 4 and 5, both of them
 * module_start_step, so V2's step 6 is V1's step 4 and everything after the
 * insert was landing one or two steps out.
 *
 * The head is two tests: H'110C8F bit 0, and H'0FFFF4 under five. V2 asks
 * neither -- it copies one of H'0FFFF4/H'0FFFF5 over H'0FFFF4 off H'104071
 * first, which is where one of this file's `H'0FFFF4 = H'0FFFF4`
 * self-assignments came from.
 *
 * The box winks on a counter the original keeps in E3, and the thresholds
 * are H'0BB8 and H'1770 -- three thousand turns of the loop and six --
 * where V2 uses H'0A and H'14. At V2's numbers the box would flash far too
 * fast to see, which is a good check on having read the right constants.
 *
 * Step three sends message H'03 sub-code H'07 and nothing else: V2 also
 * writes H'110CDB from H'104071 beforehand, three arms of it. Step four
 * bumps H'0FFFF4 once, divides by five rather than by H'0F, and does not
 * take the larger of the answer and H'114D14. Neither step calls
 * module_panel_blink, and the walk's exit puts H'01 in H'110CCC instead of
 * V2's H'0FFFF7 work.
 *
 * Steps H'02 and H'03 cannot be entered by a case: both end in a walk that
 * polls the SCI for the module's answer, and with no module on the other
 * end neither side ever comes back. Cases that named them failed as "the
 * original did not return" on BOTH sides and were dropped; module_colour_back's
 * H'04 and H'05 do return and are kept. Those two steps are verified by
 * reading H'231786 onwards and by nothing else.
 */
void module_colour_run(void)
{
    u16 tick = 0;                    /* E3, put to nought by step two */

    if (!(REG8(0x00110C8FUL) & 0x01)) return;
    if (REG8(0x000FFFF4UL) >= 0x05) return;

    for (;;) {
        const u8 st = REG8(0x000FFFF8UL);

        if (st == 0x00) {
            if (module_link_quiet()) {
                REG16(0x00110C8AUL) =
                    (u16)(REG16(0x00110C8AUL) & (u16)~0x4000);
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4FUL) = 0x09;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x01) {
            if (module_link_quiet()) {
                link_delay(0x0032);
                if (REG16(0x00110C8AUL) & 0x4000) {
                    REG8(0x000FFFF8UL) = 0x00;
                    return;
                }
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x02) {
            if (module_link_quiet()) {
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4DUL) = 0x03;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                tick = 0x0000;
            }
        } else if (st == 0x03) {
            if (tick == 0x0BB8)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x01);
            if (tick == 0x1770)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x00);
            if (tick == 0x1770) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4FUL) = 0x07;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x04) {
            if (tick == 0x0BB8)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x01);
            if (tick == 0x1770)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x00);
            if (tick == 0x1770) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                u8 pct;

                REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) + 1);
                module_colours_show();

                pct = (u8)(short)((long)(short)(u16)
                          ((u16)REG8(0x000FFFF4UL) * (u16)0x0064) /
                          (short)0x0005);
                module_progress_bar((u16)pct);
                label_percent_left(pct);

                REG8(0x000FFFF6UL) = 0x00;
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        }

        rom_host_service();
        if (REG8(0x000FFFF8UL) < 0x05) continue;

        REG8(0x000FFFF8UL) = 0x00;
        link_line_release();
        REG8(0x00110CCCUL) = 0x01;
        return;
    }
}

/* H'231A0A. The colour taken back again, and the two walks that do it.
 *
 * H'110CDD picks between them: with it up the whole run is given up, with it
 * down only the last colour. V2's walks are nine steps and eleven; V1's are
 * SIX and SEVEN, and the three V2 inserts in the middle of each are the same
 * three both times:
 *
 *     module_fault_report(H'83)              -- a routine V1 has not got
 *     the H'110CC2/H'115890/H'11F330 arm     -- H'11F330 is V2's
 *     the module_screen_tick arm on H'11F102 -- H'11F102 is V2's
 *
 * So V2's steps 2, 3 and 4 do not exist here, and the steps after them
 * renumber: V2's 5, 6, 7 are V1's 2, 3, 4. Everything was landing on the
 * wrong step, which is why a routine 88% aligned on the V1 side failed
 * seventeen of its cases.
 *
 * The head is one test. V2 asks H'110C8F bit 1 first and copies one of
 * H'0FFFF4/H'0FFFF5 over H'0FFFF4 off H'104071 -- fifteen instructions with
 * nothing opposite them in V1, and where both of this file's
 * `H'0FFFF4 = H'0FFFF4` self-assignments came from.
 *
 * The percentage divides by five, not by H'0F, and neither walk takes the
 * larger of it and H'114D14. Neither calls module_panel_blink. The short
 * walk's last step does not put H'04 in H'0FFFF7 -- the long walk's exit
 * moves H'01 to H'02 there instead, and the short walk does that at the top.
 *
 * The counter the box walk unwinds on is ER3 in the original, put to nought
 * by the step before it; a call that starts at the walk itself finds
 * whatever the caller left there.
 */
void module_colour_back(void)
{
    u32 spin = 0;                    /* ER3, put to nought by step two */
    u8  box;                         /* R4L */
    u8  pct;                         /* R4H */

    if (!(REG8(0x00110C8FUL) & 0x01)) return;

    if (REG8(0x00110CDDUL) != 0x00) {
        /* The whole run given up: six steps. */
        for (;;) {
            const u8 st = REG8(0x000FFFF8UL);

            if (st == 0x00) {
                if (module_link_quiet()) {
                    REG16(0x00110C8AUL) =
                        (u16)(REG16(0x00110C8AUL) & (u16)~0x4000);
                    REG8(0x0011EEC3UL) = 0x03;
                    REG8(0x00115C4FUL) = 0x09;
                    link_send_start();
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
            } else if (st == 0x01) {
                if (module_link_quiet()) {
                    link_delay(0x0032);
                    if (REG16(0x00110C8AUL) & 0x4000) {
                        REG8(0x000FFFF8UL) = 0x00;
                        REG8(0x00110CB8UL) = 0x00;
                        REG8(0x00110CDDUL) = 0x00;
                        return;
                    }
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
            } else if (st == 0x02) {
                if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                    REG8(0x0011EEC3UL) = 0x03;
                    REG8(0x00115C4FUL) = 0x01;
                    link_send_start();
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
            } else if (st == 0x03) {
                if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                    for (box = 0x05; box <= 0x13; box = (u8)(box + 1))
                        hitbox_paint((u16)box, 0x00);
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                    REG8(0x000FFFF4UL) = 0x00;
                    REG8(0x000FFFF6UL) = 0x00;
                }
            } else if (st == 0x04) {
                if (module_link_quiet()) {
                    pct = (u8)(short)((long)(short)(u16)
                              ((u16)REG8(0x000FFFF4UL) * (u16)0x0064) /
                              (short)0x0005);
                    module_progress_bar((u16)pct);
                    label_percent_left(pct);
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
            }

            rom_host_service();
            if (REG8(0x000FFFF8UL) < 0x05) continue;

            REG8(0x000FFFF8UL) = 0x00;
            REG8(0x00110CB8UL) = 0x00;
            REG8(0x00110CDDUL) = 0x00;
            link_line_release();
            if (REG8(0x000FFFF7UL) == 0x01) REG8(0x000FFFF7UL) = 0x02;
            return;
        }
    }

    /* Only the last colour taken back: seven steps. */
    if (REG8(0x000FFFF4UL) == 0x00) return;
    if (REG8(0x000FFFF6UL) == 0x00) return;
    if (REG8(0x000FFFF6UL) > REG8(0x000FFFF4UL)) return;
    if (REG8(0x000FFFF7UL) == 0x01) REG8(0x000FFFF7UL) = 0x02;

    for (;;) {
        const u8 st = REG8(0x000FFFF8UL);

        if (st == 0x00) {
            if (module_link_quiet()) {
                REG16(0x00110C8AUL) =
                    (u16)(REG16(0x00110C8AUL) & (u16)~0x4000);
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4FUL) = 0x09;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x01) {
            if (module_link_quiet()) {
                link_delay(0x0032);
                if (REG16(0x00110C8AUL) & 0x4000) {
                    REG8(0x000FFFF8UL) = 0x00;
                    return;
                }
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x02) {
            if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                REG8(0x0011EEC3UL) = 0x05;
                REG8(0x0011EEC4UL) = 0x0C;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                spin = 0;
            }
        } else if (st == 0x03) {
            if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                box = (u8)(REG8(0x000FFFF6UL) + 0x04);
                for (;;) {
                    const u16 here = (u16)box;
                    const u16 want = (u16)(REG8(0x000FFFF4UL) + 0x0004);

                    if ((short)want < (short)here) break;
                    if (box > 0x13) {
                        hitbox_paint((u16)(here - 1), 0x01);
                        break;
                    }
                    if (spin == 0x00007530UL) {
                        if ((u16)(REG8(0x000FFFF6UL) + 0x0004) == here) {
                            hitbox_paint(here, 0x00);
                        } else {
                            hitbox_paint((u16)(here - 1), 0x01);
                            hitbox_paint(here, 0x00);
                        }
                        box = (u8)(box + 1);
                        spin = 0;
                    }
                    spin++;
                }

                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) - 1);
                REG8(0x000FFFF6UL) = 0x00;
            }
        } else if (st == 0x04) {
            if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4FUL) = 0x02;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x05) {
            if (module_link_quiet()) {
                pct = (u8)(short)((long)(short)(u16)
                          ((u16)REG8(0x000FFFF4UL) * (u16)0x0064) /
                          (short)0x0005);
                module_progress_bar((u16)pct);
                label_percent_left(pct);
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        }

        rom_host_service();
        if (REG8(0x000FFFF8UL) < 0x06) continue;

        REG8(0x000FFFF8UL) = 0x00;
        link_line_release();
        return;
    }
}

/* H'227AE0. Screen H'37's press: the sewing screen's own keys.
 *
 * H'110CC2 is put to seven before anything else, so that whatever the module
 * has to say about itself is said about this screen; nothing at all happens
 * while it is still busy.
 *
 * Keys H'01 and H'15 both take the whole run away -- one to the stitch
 * screen, one to the plain sewing screen -- and both stop first at the two
 * reports that can take the screen away themselves, then at the step that
 * starts the sewing and the one that fetches the run. Key H'02 runs a
 * colour and H'14 takes one back. H'03 and H'04 measure the two corners of
 * the hoop. Everything from H'05 to H'13 is one of the colour boxes along
 * the strip, and pressing one asks for that colour.
 */
void module_sew_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0015, &value, &index) != 0x03) return;

    REG8(0x00110CC2UL) = 0x07;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0014) return;

    switch (value) {
    case 0x0001:
        /* H'227B9A. The step comes FIRST, then H'110CA8, then the message,
         * then the switch -- V2 shows the message before the step. V2 also
         * puts H'08 in H'110D23 and asks module_fault_report about H'80 and
         * H'82, neither of which is here.
         *
         * H'227BC6 then calls H'22815C, which IS placed: it is
         * embroidery_panel_save, the same region_copy the comment above that
         * routine names at H'228118 and H'22815C both. This arm said the
         * address was unplaced and left the call out, and the four
         * module_sew_screen stitch-screen cases disagreed on 4,858 bytes of
         * frame buffer for it the moment a case could reach this far.
         *
         * So V1 does put the panel away here; it is only V2's H'110D23 and
         * its module_fault_report questions that are missing. */
        if (module_sew_step() != 0) return;
        REG8(0x00110CA8UL) = 0x01;
        message_show_held(index);
        screen_switch(0x15, 0x01, 0x00);
        embroidery_panel_save();
        return;

    case 0x0002:
        /* H'227BD6. Bit 0 of H'110C8F gates this arm and the H'14 one. */
        if (!(REG8(0x00110C8FUL) & 0x01)) return;
        message_show_held(index);
        module_colour_run();
        return;

    case 0x0003:
        module_measure_second();
        return;

    case 0x0004:
        module_measure_first();
        return;

    case 0x0014:
        if (!(REG8(0x00110C8FUL) & 0x01)) return;
        message_show_held(index);
        module_colour_back();
        return;

    case 0x0015:
        /* H'227C46 opens with the step: no message at all on this arm, and
         * the same three things missing as in box one. */
        if (module_sew_step() != 0) return;
        if (module_link_quiet() == 0) return;
        screen_switch(0x23, 0x01, 0x00);
        REG8(0x00110C9CUL) = 0x01;
        REG8(0x00110C98UL) = 0x00;
        REG8(0x00110C9BUL) = 0x00;
        REG8(0x00110CA8UL) = 0x03;
        REG8(0x00110CBDUL) = 0x00;
        REG8(0x00110CC8UL) = 0x01;
        return;

    default:
        /* H'227C20 returns after the strip: V2 steps the walk on with
         * module_start_step(H'09). */
        if (module_colour_check((u8)value) != 0) return;
        module_lit_box(index);
        module_colours_show();
        return;
    }
}


/* DELETED: module_running.
 *
 * It was the same ten bytes as module_running above -- H'FFFEC0 against
 * H'04 and H'06 -- under a second name, and BOTH claimed H'23443C, which
 * tools/dupaddr.py reports as two symbols' cases calling one address. Its
 * four call sites call module_running now, and its two cases went with
 * them. The bare half of H'242D46's question it described is what
 * module_running is.
 */

/* H'2278FE. Screen H'24's press: the design turned and mirrored.
 *
 * Three boxes. H'01 and H'02 send the module the same message with one bit
 * of H'115C4C between them -- the turn is bit 7 -- and light the matching
 * arrow. H'19 is the way out, to screen H'23.
 *
 * The code is H'01 flat. H'227994 and H'227A14 both put H'01 into H'115C4C
 * and H'115C4E out of the one register, and neither reads anything to
 * choose it: V2's H'22A0DE counts the presses in H'114D6D and picks H'0A or
 * H'01 out of H'114D6E, and the port had that and an increment of H'11EEC3
 * in front of it. H'114D6D and H'114D6E are named nowhere in V1's image.
 *
 * Both arms finish by masking H'115C4C -- with H'3F in one and H'BF in the
 * other -- and neither mask can do anything: the line above has just put
 * H'0A or H'01 into the byte, and neither has bit 6 or bit 7. The masks are
 * written out because the original writes them out.
 */
void module_turn_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return;
    message_show_held(index);

    REG8(0x00110CC2UL) = 0x05;
    if (module_busy() != 0) return;

    if (value == 0x0001) {
        if (module_running() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4CUL) = 0x01;
        REG8(0x00115C4EUL) = 0x01;
        REG8(0x00115C4CUL) = (u8)(REG8(0x00115C4CUL) & 0x3F);
        link_send_start();
        REG8(0x00110CC9UL) = 0x01;
        module_arrow_fwd_2(0x01);
        return;
    }

    if (value == 0x0002) {
        if (module_running() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4CUL) = 0x01;
        REG8(0x00115C4EUL) = 0x01;
        REG8(0x00115C4CUL) =
            (u8)((u8)(REG8(0x00115C4CUL) | 0x80) & 0xBF);
        link_send_start();
        REG8(0x00110CC9UL) = 0x01;
        module_arrow_back_1(0x01);
        return;
    }

    if (value == 0x0019) {
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00110CA8UL) = 0x05;
        REG8(0x00110C9CUL) = 0x01;
        REG8(0x00110C98UL) = 0x06;
        REG8(0x00110C9BUL) = 0x00;
        REG8(0x00110CC9UL) = 0x00;
        screen_switch(0x23, 0x01, 0x00);
        return;
    }
}



/* H'22F730. The colour picture rubbed out with a checkerboard: every other
 * pixel of the box from H'CB,H'12 to H'E1,H'22 put to black in the front
 * buffer, the offset moving one across from each row to the next. The first
 * row drawn is an odd one -- the toggle runs before the row does. */
void module_colours_dither(void)
{
    u16 y;
    u8  odd = 0x00;

    for (y = 0x0012; y < 0x0023; y = (u16)(y + 1)) {
        u16 x;

        odd = (u8)(odd == 0x01 ? 0x00 : 0x01);
        for (x = 0x00CB; x < 0x00E2; x = (u16)(x + 2)) {
            plot_pixel((u16)(x + odd), y, LCD_FRAME_A, 0x00);
        }
    }
}

/* H'22E206. The two colour-step asks, held in bits 0 and 1 of H'110C8D.
 *
 * Bit 0 steps the colour on, but only while the count is under H'3C and the
 * design has another colour to step to -- H'110CC1 holds how many there are,
 * and the last one is not a colour. Bit 1 steps back, and rubs the colour
 * picture out on the way. Either ask, with H'110CC2 at four, lights its own
 * arrow, and either bit is put down once it has been served whether or not
 * the step itself happened.
 */
void module_colour_step_service(void)
{
    if (REG8(0x00110C8DUL) & 0x01) {
        /* H'22E21C is CMP.B #H'1A: the ceiling on the colour counter is
         * H'1A, not V2's H'3C. */
        if (REG8(0x00110CBDUL) < 0x1A) {
            const short have = (short)(u16)((u16)REG8(0x00110CC1UL) - 1);
            const short at   = (short)(u16)REG8(0x00110CBDUL);

            if (have > at) {
                REG8(0x00110CBDUL) = (u8)(at + 1);
                label_colours_picture();
                REG16(0x0011EF2CUL) = 0x0000;
                REG16(0x0011EF2EUL) = 0x0000;
            }
        }
        if (REG8(0x00110CC2UL) == 0x04) module_arrow_back_2(0x01);
        REG8(0x00110C8DUL) &= (u8)~0x01;
    }

    if (REG8(0x00110C8DUL) & 0x02) {
        if (REG8(0x00110CBDUL) != 0) {
            REG8(0x00110CBDUL) = (u8)(REG8(0x00110CBDUL) - 1);
            label_colours_picture();
            module_colours_dither();
            REG16(0x0011EF2CUL) = 0x0000;
            REG16(0x0011EF2EUL) = 0x0000;
        }
        if (REG8(0x00110CC2UL) == 0x04) module_arrow_fwd_3(0x01);
        REG8(0x00110C8DUL) &= (u8)~0x02;
    }
}

/* DELETED: module_panel_pause.
 *
 * The port had it as screen H'23's box seven -- H'110CB1 down, H'110CC5 up,
 * module_home_request and module_pause_toggle. V1's screen has SIX boxes,
 * its if-chain ends at H'2278AC with box six, and H'2278F2 is a bare
 * "answer nought". There is no box seven to reach it and nothing else
 * called it. V3's box six falls into its box seven; V1's does not.
 */

/* H'227640. The start key, and the arm box one falls into when the link is
 * busy. A routine of its own because of that fall-through, which is the
 * shared-tail trick the ROM uses all over this cluster.
 *
 * The message is NOT put up on the way in: H'227648 shows it only when
 * H'110CDE says the module has gone, and H'22768E shows it on the way to
 * the screen change. The port had it at the top, which put it up on every
 * path including the two that turn straight back.
 *
 * Nor are there any fault reports: the port asked module_fault_report
 * twice, with H'81 and H'84, and wrote the slot's bytes H'03 and H'05 --
 * through the WRONG stride, H'0C where H'115A51 belongs to the H'12 byte
 * record. V1 goes straight from the H'110CCF/H'110CCD test to H'110CC5. */
/* ADDRESS IS RIGHT. H'227640 is 288 bytes into module_panel_screen,
 * H'227520, and is reached by the BRA at H'227630 rather than by a call --
 * which is why tools/claimedaddr.py has it in the "unreached" class. That
 * is what a shared tail looks like from a tool that only follows JSR, BSR
 * and table entries: real code at a real address with nothing naming it.
 * Verified against the listing instruction for instruction, from the
 * H'110CDE read at H'227640 to the H'110CC9 store at H'227680. */
static void module_panel_start(u16 index)
{
        if (REG8(0x00110CDEUL) != 0) {
            message_show_held(index);
            module_link_lost();
            return;
        }
        if (REG8(0x00110CCFUL) != 0 || REG8(0x00110CCDUL) != 0) {
            module_reset_walk();
            return;
        }

        REG8(0x00110CC5UL) = 0x00;
        (void)module_home_request();
        REG8(0x00110CC9UL) = 0x00;

        if (REG8(0x00FFFEC6UL) != 0) {
            REG8(0x00110CBEUL) = 0x02;
            return;
        }

        message_show_held(index);

        if (REG8(0x00110CD1UL) == 0x01) {
            REG8(0x00110CC2UL) = 0x03;
            screen_switch(0x14, 0x01, 0x00);
        } else {
            REG8(0x00110CC2UL) = 0x02;
            screen_switch(0x13, 0x01, 0x00);
        }
        REG8(0x00110CB2UL) = 0x01;
        if (REG8(0x00110CCCUL) == 0) REG8(0x00110CDFUL) = 0x01;
}

/* H'227520. Screen H'23's press: the module's sewing panel, seven boxes.
 *
 * V3's has eleven, and the four it has on top of these are a second way out,
 * the two keys that walk the three speed bytes at H'114DBE, and the one that
 * goes to screen H'4E. None of them is here, and neither is the H'114DBE
 * block they work on.
 *
 * The numbering moved by one. V3 counts from the key that starts the sewing;
 * this build counts from the way out, which V3 puts at box six:
 *
 *     this build   1   2   3 4   5   6   7
 *     V3           6   1   2 3   4   5   7
 *
 * Two smaller differences, both of them real:
 *
 *   - The held message goes out at the top of every arm here. V3 shows it
 *     only while the link is quiet, so an arm reached with a message going
 *     out draws nothing.
 *   - Box six lights box *six* through box5_draw, where V3's box five lights
 *     box five. The routine is the same one either side; the box number in
 *     it is not.
 *
 * V3 dispatches this screen with an if-chain and this build with a jump
 * table of seven, which is why so little of it lines up.
 *
 * H'227520, which is where the cases call it. The H'22EBCC this comment
 * used to open with is the address applicationv2's comment claims, so the
 * port never translated it; tools/v2addr.py is what noticed.
 */
void module_panel_screen(void)
{
    u16 value = 0, index = 0;

    /* H'227520, H'22753A. SIX boxes, not seven, and no range test at all: V1
     * dispatches with an if-chain and an unknown value falls out of the
     * bottom of it. */
    if (touch_hit(0x0001, 0x0006, &value, &index) != 0x03) return;

    REG8(0x00110CC2UL) = 0x04;
    if (module_busy() != 0) return;

    if (value == 0x0001) {                  /* H'227570, V3's box six */
        /* H'227580. The message only when the module has gone. */
        if (REG8(0x00110CDEUL) != 0) {
            message_show_held(index);
            return;
        }

        REG8(0x00110CC5UL) = 0x00;
        (void)module_home_request();
        REG8(0x00110CC9UL) = 0x00;
        REG8(0x00110CC2UL) = 0x00;

        if (REG8(0x00FFFEC6UL) != 0) { REG8(0x00110CBEUL) = 0x01; return; }

        /* The link busy: this box runs the start key's body instead. */
        if (module_link_quiet() == 0) { module_panel_start(index); return; }

        screen_switch(0x15, 0x01, 0x00);
        if (REG8(0x0011EF36UL) != 0) {
            REG8(0x00110CA8UL) = 0x01;
        } else {
            /* A call to H'2281A0, which is one RTS and nothing else. */
            REG8(0x00110CA8UL) = 0x04;
            REG8(0x0011EF36UL) = 0x01;
        }
        /* H'227610 and H'227624: the message goes up after the screen
         * change, on both halves. */
        message_show_held(index);
        return;
    }

    if (value == 0x0002) {                  /* H'227640, V3's box one */
        module_panel_start(index);
        return;
    }

    if (value == 0x0003) {                  /* H'2276F8, V3's box two */
        if (module_running() == 0) return;
        REG8(0x00110CB1UL) = 0x00;
        if (module_hoop_fits() == 0) return;

        module_colour_step_service();
        REG8(0x00110CC5UL) = 0x01;
        if (module_home_request() != 0) return;

        if (module_link_quiet()) {
            /* H'227772. Inside the gate, not at the top of the arm. */
            message_show_held(index);
            REG8(0x00115C4CUL) = 0x01;
            REG8(0x00115C4EUL) = 0x01;
            REG8(0x00115C4CUL) =
                (u8)((u8)(REG8(0x00115C4CUL) & 0x7F) | 0x40);
            link_send_start();
        }
        return;
    }

    if (value == 0x0004) {                  /* H'2277A0, V3's box three */
        if (module_running() == 0) return;
        if (module_hoop_fits() == 0) return;

        module_colour_step_service();
        REG8(0x00110CC5UL) = 0x01;
        if (module_home_request() != 0) return;

        if (module_link_quiet()) {
            /* H'227812. Inside the gate again. */
            message_show_held(index);
            REG8(0x00115C4CUL) = 0x01;
            REG8(0x00115C4EUL) = 0x01;
            REG8(0x00115C4CUL) = (u8)(REG8(0x00115C4CUL) | 0xC0);
            link_send_start();
        }
        return;
    }

    if (value == 0x0005) {                  /* H'22783E, V3's box four */
        REG8(0x00110CB1UL) = 0x00;
        if (module_hoop_fits() == 0) return;

        /* H'22785A. After the fit test, not before it. */
        message_show_held(index);
        REG8(0x00110CC5UL) = 0x00;
        (void)module_home_request();
        REG16(0x0011EF2CUL) = 0x0000;
        REG16(0x0011EF2EUL) = 0x0000;

        if (REG8(0x00FFFEC6UL) == 0) {
            /* A call to H'2281A0, which is one RTS and nothing else. It is
             * here because the ROM has it; V3 does not make the call. */
            REG8(0x00110CA8UL) = 0x2D;
            screen_switch(0x24, 0x01, 0x00);
        } else {
            REG8(0x00110CBEUL) = 0x05;
        }
        return;
    }

    if (value == 0x0006) {                  /* H'2278B2, V3's box five */
        REG8(0x00110CB1UL) = 0x00;
        REG8(0x00110CC5UL) = 0x01;
        if (module_home_request() != 0) return;

        if (REG8(0x00110CC7UL) == 0x01) REG8(0x00110CC7UL) = 0x00;
        else                            REG8(0x00110CC7UL) = 0x01;
        module_box6_press(REG8(0x00110CC7UL));
        return;
    }

    /* H'2278F2. V1 has no box seven: the if-chain ends at six and anything
     * else falls out of it. The port called module_panel_pause here, which
     * is V2's. */
}

/* V3 has a screen H'10 for the module at H'227DA8 -- twenty-five arms, all
 * of them stubs -- reached only from its screen H'4E. This build's screen
 * table has no H'4E, so the screen is not here.
 */


/* H'22F7F0. The size the hoop is being held to, brought down to the slot's
 * own when the slot is the smaller.
 *
 * H'11EF29 and H'11EF2A are the width and the height in hand, and the slot's
 * pair at H'1158FE sits beside them. Either of the slot's being under the one
 * in hand is enough; a slot whose centre offset is nought is not one that can
 * be measured and is left alone. What it sets is the module's own action code
 * H'0A, and it CLEARS H'11EEC4 outright.
 *
 * H'22F842: the gate is the SIGNED BYTE at H'115907 in the H'0C-byte slot
 * record, not V2's word at H'119F72; and H'22F856 is SUB.B R6L,R6L followed
 * by a store, so the whole byte goes down, not just V2's bit 3.
 */
void module_size_shrink(void)
{
    const u32 e = (u32)(long)(short)(u16)(0x000C * (u16)REG8(0x00115C6EUL));

    if (REG8(0x001158FEUL + e) >= REG8(0x0011EF29UL) &&
        REG8(0x001158FFUL + e) >= REG8(0x0011EF2AUL)) {
        return;
    }
    if (REG8(0x00115907UL + e) == 0x00) return;

    REG8(0x00115C49UL) = 0x0A;
    REG8(0x0011EEC4UL) = 0x00;
    REG8(0x0011EF29UL) = REG8(0x001158FEUL + e);
    REG8(0x0011EF2AUL) = REG8(0x001158FFUL + e);
}

/* The five bytes H'233E56 keeps its copy of, taken from the slot in hand. */
static void module_slot_snapshot(void)
{
    const u32 e = (u32)(long)(short)(u16)
        ((u16)(0x000C * (u16)REG8(0x00115C6EUL)));

    REG8(0x0011EF22UL) = REG8(0x001158FEUL + e);
    REG8(0x0011EF23UL) = REG8(0x001158FFUL + e);
    REG8(0x0011EF24UL) = REG8(0x00115903UL + e);
    REG8(0x0011EF25UL) = REG8(0x00115904UL + e);
}


/* V3's percentage, pair and speed helpers are not here.
 *
 * They were the arms of V3's version of this screen -- module_pct_down and
 * the eight beside it -- and nothing else called them. V2's screen has no
 * such keys, so the helpers have no callers and no counterpart in this
 * image; carrying them over would have left ten functions in the build that
 * the ROM they are meant to match does not contain.
 */

/* The number put into H'11EEF4 with a "%" after it, ready for a label. */
static void module_size_text(short shown)
{
    int_to_decimal(shown, (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;   /* '%' */
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
}

/* The two labels the percentage keys write into, and the two the paired
 * bytes write into. */
static void module_size_label(u8 which, short shown)
{
    module_size_text(shown);
    switch (which) {
    case 0x00: module_label_mid_top((const char *)0x0011EEF4UL);    break;
    case 0x01: module_label_mid_second((const char *)0x0011EEF4UL); break;
    case 0x02: module_label_right_mid((const char *)0x0011EEF4UL);  break;
    default:   module_label_right_low((const char *)0x0011EEF4UL);  break;
    }
}

/* H'0C, not H'10: see PAT_A in app.h. The name is kept because it is what
 * every call site reads, and because module_slot12 beside it is the other
 * record's H'12. */
static u32 module_slot16(void)
{
    return (u32)(long)(short)(u16)(0x000C * (u16)REG8(0x00115C6EUL));
}

/* One percentage, shown as twice the byte it is kept in: down to H'0A, back
 * to H'32, and up to H'64. Up and back both put the byte where they want it
 * and then ask whether the hoop still fits, undoing it when it does not. */
static void module_pct_down(u32 field, u8 which)
{
    const u32 a = field + module_slot16();

    if (REG8(a) <= 0x0A) return;
    if (module_link_quiet() == 0) return;

    REG8(0x00110C8EUL) |= 0x10;
    REG8(a) = (u8)(REG8(a) - 1);
    module_size_label(which, (short)(u16)((u16)REG8(a) << 1));
    REG8(0x00110C94UL) = 0x01;
    REG8(0x0011EEC3UL) = 0x02;
}

static void module_pct_middle(u32 field, u32 keep, u8 which)
{
    const u32 a = field + module_slot16();

    REG8(keep) = REG8(a);
    REG8(a) = 0x32;

    if (module_hoop_fits() == 0) { REG8(a) = REG8(keep); return; }

    module_size_label(which, (short)(u16)((u16)REG8(a) << 1));
    REG8(0x00110C94UL) = 0x01;
    REG8(0x0011EEC3UL) = 0x02;
    REG8(0x00110C8EUL) |= 0x10;
}

static void module_pct_up(u32 field, u8 which)
{
    const u32 a = field + module_slot16();

    if (REG8(a) >= 0x64) return;
    if (module_link_quiet() == 0) return;

    REG8(a) = (u8)(REG8(a) + 1);
    if (module_hoop_fits() == 0) { REG8(a) = (u8)(REG8(a) - 1); return; }

    module_size_label(which, (short)(u16)((u16)REG8(a) << 1));
    REG8(0x00110C94UL) = 0x01;
    REG8(0x0011EEC3UL) = 0x02;
    REG8(0x00110C8EUL) |= 0x10;
}

/* A pair of bytes that move together. The number beside them is H'C8 less
 * *twice* the first byte -- the doubling is the same one the percentages do,
 * and it happens before the subtraction, not after. The key that puts the
 * pair back to the middle shows twice the byte with nothing taken off it.
 *
 * Both bytes have to be inside their limits before either moves, and the
 * number has a bound of its own. These three send a message rather than
 * asking for one with H'110C94. */
static void module_pair_down(u32 first, u32 second, u8 which)
{
    const u32 e = module_slot16();
    const u8  v = REG8(first + e);
    short shown = (short)(u16)(0x00C8 - (u16)((u16)v << 1));

    if (v <= 0x01) return;
    if (REG8(second + e) <= 0x01) return;
    if (shown >= 0x00BE) return;
    if (module_link_quiet() == 0) return;

    REG8(first + e)  = (u8)(REG8(first + e) - 1);
    REG8(second + e) = (u8)(REG8(second + e) - 1);
    shown = (short)(u16)(0x00C8 - (u16)((u16)REG8(first + e) << 1));

    REG8(0x0011EEC3UL) = 0x02;
    link_send_start();
    module_size_label(which, shown);
}

static void module_pair_middle(u32 first, u32 second, u8 which)
{
    const u32 e = module_slot16();

    if (module_link_quiet() == 0) return;

    REG8(first + e)  = 0x32;
    REG8(second + e) = 0x32;

    REG8(0x0011EEC3UL) = 0x02;
    link_send_start();
    module_size_label(which, (short)(u16)((u16)REG8(first + e) << 1));
}

static void module_pair_up(u32 first, u32 second, u8 which)
{
    const u32 e = module_slot16();
    const u8  v = REG8(first + e);
    short shown = (short)(u16)(0x00C8 - (u16)((u16)v << 1));

    if (v >= 0x00C8) return;
    if (REG8(second + e) >= 0x00C8) return;
    if (shown <= 0x0003) return;
    if (module_link_quiet() == 0) return;

    REG8(first + e)  = (u8)(REG8(first + e) + 1);
    REG8(second + e) = (u8)(REG8(second + e) + 1);
    shown = (short)(u16)(0x00C8 - (u16)((u16)REG8(first + e) << 1));

    REG8(0x0011EEC3UL) = 0x02;
    link_send_start();
    module_size_label(which, shown);
}

/* The guard every number key on screen H'16 goes through. V3's equivalent
 * is module_size_key_ready, which also claims the link on a walk, looks at
 * two bits of H'110C8D and asks about fault H'80 and whether there is
 * anything to report. None of that is here. */
static u8 module_sizes_key_ready(void)
{
    /* One call. Every one of V1's twelve value arms opens with
     * BSR H'2287C6 and nothing else -- H'22668A, H'22678A, H'22689C and
     * the rest -- and module_fault_report is V2's H'2448F8, an address V1
     * has no code at. */
    return (u8)(module_home_request() != 0 ? 0x00 : 0x01);
}

/* H'226562. Screen H'16's press: the two percentages and the two pairs.
 *
 * The cases named H'226568, six bytes in, past PUSH.L ER2 and PUSH.W R3.
 * The epilogue popped six bytes too many, RTS returned into the frame and
 * all forty-nine read as "the original did not return".
 *
 * Fifteen boxes against V3's twenty-two, and the seven V3 has on top of
 * these are the ones it added: a key that starts the sewing, three values
 * the table has arms for and the routine turns away, and the speed. The
 * arms that are here line up with V3's one for one, and even keep the same
 * helpers -- the same two percentage bytes stepped the same way, the same
 * pairs, the same four label positions picked by the same `which'.
 *
 * The numbering is the only thing that moved. Where V3 counts the keys from
 * the start key it does not have here, this build counts from the way out:
 *
 *     this build   1   2 3 4   5 6 7   8   9 10 11   12 13 14   19
 *     V3           8   2 3 4   9 A B   C   D  E  F   10 11 12   19
 *
 * The held message goes out for every box, where V3 leaves it out for the
 * three it refuses.
 */
void module_sizes_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000F, &value, &index) != 0x03) return;

    message_show_held(index);
    REG8(0x00110CC2UL) = 0x09;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0018) return;

    switch (value) {
    case 0x0001:                            /* H'22663E, V3's H'08 */
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_home_request() != 0) return;

        REG8(0x00110C8EUL) &= (u8)~0x01;
        REG8(0x00110C8EUL) &= (u8)~0x02;
        screen_switch(0x15, 0x01, 0x00);
        embroidery_panel_save_b();
        REG8(0x00110CA8UL) = 0x01;
        return;

    case 0x0008:                            /* H'226CFE, V3's H'0C */
        if (module_home_request() != 0) return;
        if (REG8(0x00110C9CUL) != 0) return;
        if (module_link_quiet() == 0) return;

        if (module_slot_changed() != 0) {
            REG8(0x00110C93UL) = 0x01;
            REG8(0x00110C9DUL) = 0x01;
            REG8(0x00115C4DUL) = 0x01;
            if (pattern_attr_bit3() != 0) module_size_shrink();
            REG8(0x00110C8EUL) |= 0x08;
            REG8(0x00110C8EUL) &= (u8)~0x04;
        } else {
            REG8(0x00110C9DUL) = 0x01;
            REG8(0x00110C8EUL) &= (u8)~0x08;
            REG8(0x00110C8EUL) |= 0x04;
        }
        return;

    case 0x0019:                            /* H'227498, V3's H'19 */
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_link_quiet() == 0) return;

        screen_switch(0x23, 0x01, 0x00);
        embroidery_panel_save_b();
        REG8(0x00110CA8UL) = 0x03;
        REG8(0x00110CBDUL) = 0x00;
        /* H'2274FE is the last store: no pattern_mark_ready, which is
         * V2's H'2408C6, an address V1 has no code at. */
        REG8(0x00110CC8UL) = 0x01;
        return;

    default:
        break;
    }

    if (module_sizes_key_ready() == 0) return;

    switch (value) {
    case 0x0002: module_pct_down(0x001158FEUL, 0x00); break;
    case 0x0003: module_pct_middle(0x001158FEUL, 0x0011EEB7UL, 0x00); break;
    case 0x0004: module_pct_up(0x001158FEUL, 0x00); break;

    case 0x0005: module_pct_down(0x001158FFUL, 0x01); break;
    case 0x0006: module_pct_middle(0x001158FFUL, 0x0011EEB8UL, 0x01); break;
    case 0x0007: module_pct_up(0x001158FFUL, 0x01); break;

    case 0x0009: module_pair_down(0x00115900UL, 0x00115901UL, 0x02); break;
    case 0x000A: module_pair_middle(0x00115900UL, 0x00115901UL, 0x02); break;
    case 0x000B: module_pair_up(0x00115900UL, 0x00115901UL, 0x02); break;

    case 0x000C: module_pair_down(0x00115905UL, 0x00115906UL, 0x03); break;
    case 0x000D: module_pair_middle(0x00115905UL, 0x00115906UL, 0x03); break;
    case 0x000E: module_pair_up(0x00115905UL, 0x00115906UL, 0x03); break;

    default: break;
    }
}

/* H'22C392. Screen H'15's press: where the design sits in the hoop, how big
 * it is and which way round it faces.
 *
 * This is V3's module_hoop_screen, and it took a wrong turn to find that
 * out. The alignment paired this routine with V3's *sizes* screen -- the two
 * handlers look alike, and where one build has no counterpart the alignment
 * will pair the routine after it with whatever took its place. Reading the
 * arms is what settled it: both this and V3's hoop screen have 25 boxes and
 * both write 8 to H'110D22, where the sizes screens have 22 and 15 boxes and
 * write 9. The correction is in analysis/overrides.json.
 *
 * So the two builds agree about what this screen is for, and differ in the
 * detail:
 *
 *   - The values behind the boxes have nothing in common. V3 numbers them
 *     H'01-H'19; this build uses H'05, H'0E, H'10, H'19 and H'56-H'6A.
 *   - The size is kept as two bytes stepped together and added to make the
 *     number shown; V3 keeps one and doubles it. Same 2% step either way.
 *   - V3 leaves the held message out for box four; this build does it for
 *     value 5.
 *
 * The eight guards below are written out at nearly every arm in the ROM;
 * they are shared here, and where an arm leaves one out that is noted.
 */

/* H'233E56. Whether the slot in hand has moved since the last time anyone
 * asked: FOUR of its bytes against the four-byte copy at H'11EF22.
 *
 * H'110CA9 up is an answer of yes whatever the bytes say, and it is put down
 * on the way past.
 *
 * A slot is H'0C bytes long here, not H'10, and there are four tests, not
 * five: V2 keeps the slot number itself in the copy as a fifth byte at
 * H'11EF25 and compares that too, and its copy starts one byte earlier at
 * H'11EF36, so every one of its comparisons was against the wrong byte of
 * this build's. V2 also raises bit 0 of H'110CDB every time, answer or no;
 * H'233E5E goes straight to the H'110CA9 test.
 *
 * The original writes the four-byte copy out five times over, once at the
 * end of each of the five ways to answer yes; here it is one helper called
 * five times, which is the same four stores in the same order.
 */
u8 module_slot_changed(void)
{
    const u32 e = (u32)(long)(short)(u16)
        ((u16)(0x000C * (u16)REG8(0x00115C6EUL)));

    if (REG8(0x00110CA9UL) != 0) {
        REG8(0x00110CA9UL) = 0x00;
        module_slot_snapshot();
        return 0x01;
    }

    if (REG8(0x001158FEUL + e) != REG8(0x0011EF22UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x001158FFUL + e) != REG8(0x0011EF23UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00115903UL + e) != REG8(0x0011EF24UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00115904UL + e) != REG8(0x0011EF25UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    return 0x00;
}


/* DELETED: module_sizes_ready.
 *
 * It was V2's gate -- link_claim(H'07) on a walk, then module_fault_report
 * with H'80 and H'82, then module_nothing_to_report -- and five of
 * module_hoop_screen's arms went through it. What those arms really ask is
 * module_lid_message and then module_home_request, two calls, and they are
 * written out in each arm because the arms differ in what sits between
 * them: H'2255BC tests H'110CA8 in the middle, H'225860 asks only for home,
 * and H'225616 walks the reset instead.
 */


/* The number under the two size bytes, which is their sum: both start at
 * H'32 and are stepped together, so the label reads 100% and moves by two. */
static void module_size_percent_label(void)
{
    const u32 slot = module_slot16();

    int_to_decimal((short)(u16)((u16)REG8(0x001158FFUL + slot) +
                                (u16)REG8(0x001158FEUL + slot)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;              /* '%' */
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_top((const char *)0x0011EEF4UL);
}

static void module_size_touched(void)
{
    REG8(0x00110C94UL) = 0x01;
    REG8(0x0011EEC3UL) = 0x02;
}

/* H'22572A and H'2259DA, the bodies of module_hoop_screen's keys H'5F and
 * H'61. Both bytes move together and the end of the range is tested on each
 * one before either moves -- but THE TWO ARMS ARE NOT MIRROR IMAGES, and
 * the port had written them as one with `up' choosing the direction:
 *
 *   down, H'22572A   bit 4 of H'110C8E set at H'2257A4, BEFORE the two
 *                    DECs, and nothing asked afterwards.
 *   up,   H'2259DA   the two INCs first, THEN JSR H'232E20 --
 *                    module_hoop_fits -- and when that answers nought the
 *                    arm branches to H'225B16, which DECs both bytes back
 *                    and returns. The label, H'110C94, H'11EEC3 and bit 4
 *                    are all skipped on that path, and the BSET is last
 *                    instead of first, at H'225B10.
 *
 * So a step up that would carry the design outside the hoop leaves the
 * bytes and H'110C8E exactly as it found them. The merged version had set
 * bit 4 on the way in, kept the larger bytes, drew the label and asked for
 * the message -- four differences on one key.
 *
 * The addresses the comment carried, H'22C86C and H'22CBF6, are neither
 * arm: H'22C86C is a BNE inside a H'FFFEC0 wait loop and H'22CBF6 is a
 * BRA. tools/claimedaddr.py had them in its "unreached" class for that
 * reason, which is what sent me to the listing.
 *
 * ADDRESS IS RIGHT now, and it is not an entry: the two bodies are 28
 * bytes into the key arms H'22570E and H'2259BE, which the key table
 * holds, so nothing calls H'22572A itself. */
static void module_size_step(u8 up)
{
    const u32 slot = module_slot16();
    const u32 a = 0x001158FEUL + slot;
    const u32 b = 0x001158FFUL + slot;

    if (up) {
        if (REG8(a) >= 0x64 || REG8(b) >= 0x64) return;
        if (module_link_quiet() == 0) return;

        REG8(a) = (u8)(REG8(a) + 1);
        REG8(b) = (u8)(REG8(b) + 1);

        if (module_hoop_fits() == 0) {
            REG8(a) = (u8)(REG8(a) - 1);
            REG8(b) = (u8)(REG8(b) - 1);
            return;
        }

        module_size_percent_label();
        module_size_touched();
        REG8(0x00110C8EUL) |= 0x10;
        return;
    }

    if (REG8(a) <= 0x0A || REG8(b) <= 0x0A) return;
    if (module_link_quiet() == 0) return;

    REG8(0x00110C8EUL) |= 0x10;
    REG8(a) = (u8)(REG8(a) - 1);
    REG8(b) = (u8)(REG8(b) - 1);
    module_size_percent_label();
    module_size_touched();
}

/* H'225860. Back to the middle, and put back if the hoop will not take it.
 * This one does not claim the link on a walk; the two either side of it do. */
static void module_size_middle(void)
{
    const u32 slot = module_slot16();
    const u32 a = 0x001158FEUL + slot;
    const u32 b = 0x001158FFUL + slot;

    if (module_link_quiet() == 0) return;

    REG8(0x0011EEB7UL) = REG8(a);
    REG8(0x0011EEB8UL) = REG8(b);
    REG8(a) = 0x32;
    REG8(b) = 0x32;

    if (module_hoop_fits() == 0) {
        REG8(a) = REG8(0x0011EEB7UL);
        REG8(b) = REG8(0x0011EEB8UL);
        return;
    }
    module_size_percent_label();
    module_size_touched();
    REG8(0x00110C8EUL) |= 0x10;
}

/* H'225E02, H'225E8A, H'225F12, H'225F9A, H'226022, H'2260A8, H'226130,
 * H'2261B8 and H'226240: the pad, eight directions round the compass and
 * the centre, all nine the same fourteen instructions with the direction in
 * H'115C49.
 *
 * H'225D62 is NOT one of them -- that one asks H'110C9C and walks the slot,
 * and it is written out in full as case H'60 below.  What these nine ask is
 * module_running_gate, and a nought back raises H'110CD5 so the gate keeps
 * being called until it answers.  H'11EEC4 is cleared outright; V2's
 * increment, its H'114D6B bit and its tail store to H'114D6C are not
 * here. */
static void module_hoop_step(u8 direction)
{
    if (module_home_request() != 0) return;
    if (module_running_gate() == 0) { REG8(0x00110CD5UL) = 0x01; return; }
    if (module_link_quiet() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = direction;
    REG8(0x0011EEC4UL) = 0x00;
    REG8(0x00110C8EUL) |= 0x01;
    REG8(0x00110C8EUL) |= 0x10;
    link_send_start();
}


/* DELETED: module_sizes_flag.
 *
 * Three keys that each raised one bit of H'11A346, at V2's H'22C6F2,
 * H'22C75C and H'22C7E4. The hoop screen's own table has no arm that does
 * anything of the kind: the values the port had them on -- H'58, H'59 and
 * H'0E -- are H'5D, H'5E and nothing once the +5 is put back, and H'5D is
 * two instructions that answer nought while H'5E asks for home and stops.
 * H'11A346 is written nowhere else in this build.
 */


/* H'225BD8 and H'225C60. Two keys that hand the module a job number. */
static void module_sizes_job(u8 job)
{
    if (module_home_request() != 0) return;
    /* H'225BE6, the same pair the pad has. */
    if (module_running_gate() == 0) { REG8(0x00110CD5UL) = 0x01; return; }
    if (module_link_quiet() == 0) return;
    if (REG8(0x00110C9CUL) != 0) return;

    REG8(0x00110C93UL) = 0x01;
    REG8(0x00115C48UL) = job;
}

/* H'225394. Screen H'1D's press: the hoop, the pad and the sizes.
 *
 * H'2253B0. TWENTY-FOUR boxes, not twenty-five: the port had H'19 where the
 * ROM has H'18. */
void module_hoop_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0018, &value, &index) != 0x03) return;

    /* V3 turns 5, 6 and 7 away here. This one only leaves the message out. */
    if (value != 0x0005) message_show_held(index);
    REG8(0x00110CC2UL) = 0x08;
    if (module_busy() != 0) return;

    /* H'2253F2. The table at H'225410 is H'6B longwords indexed by
     * value - 5, so the values run H'05 to H'6F.  The port had H'65 for the
     * bound and, worse, had the whole H'5B..H'6F block of case labels five
     * too low: it is the same +5 shift the panel keys carry, and the
     * addresses in its own comments were already the right ones, which is
     * how it showed. */
    if ((u16)(value - 0x0005) > 0x006A) return;

    switch (value) {
    case 0x0005:                            /* H'2262C8 */
        if (module_lid_message() != 0) return;
        if (module_home_request() != 0) return;
        if (module_link_quiet() == 0) return;
        {
            const u32 a = 0x00115903UL + module_slot16();

            REG8(a) = (u8)(REG8(a) == 0x01 ? 0x00 : 0x01);
            module_box4_press(REG8(a));
            module_size_touched();
            REG8(0x00110C8EUL) |= 0x10;
        }
        return;

    case 0x0010:                            /* H'225B58 */
        if (module_home_request() != 0) return;
        if (REG8(0x00110CCFUL) != 0) return;
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_link_quiet() == 0) return;

        embroidery_panel_save();
        REG8(0x00110CA8UL) = 0x06;
        screen_switch(0x37, 0x01, 0x00);
        /* H'225BD0 ends the arm. The port called pattern_mark_ready here
         * and V1 does not. */
        return;

    case 0x0019:                            /* H'2264DE */
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_link_quiet() == 0) return;

        screen_switch(0x23, 0x01, 0x00);
        embroidery_panel_save();
        REG8(0x00110CA8UL) = 0x03;
        REG8(0x00110CBDUL) = 0x00;
        REG8(0x00110CC8UL) = 0x01;
        /* No pattern_mark_ready here either. */
        return;

    case 0x005B:                            /* H'2255BC */
        if (module_lid_message() != 0) return;
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_home_request() != 0) return;

        REG8(0x00110C8EUL) &= (u8)~0x01;
        REG8(0x00110C8EUL) &= (u8)~0x02;
        embroidery_panel_save();
        screen_switch(0x16, 0x01, 0x00);
        REG8(0x00110CA8UL) = 0x02;
        return;

    case 0x005C:                            /* H'225616, the one that sews */
        if (REG8(0x00110CCFUL) != 0) { module_reset_walk(); return; }
        if (module_home_request() != 0) return;
        if (module_link_quiet() == 0) return;

        module_buffers_clear();
        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CD1UL) = 0x00;
        REG8(PAT_B(0x03)) = 0x00;
        REG8(0x00110CBFUL) = 0x00;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CC2UL) = 0x02;
        screen_switch(0x13, 0x01, 0x00);
        return;

    case 0x005D:                            /* H'2256C0 */
        /* Two instructions: answer nought. The port had
         * module_sizes_flag(1, 0) here, which is V2's H'22C6F2. */
        return;

    case 0x005E:                            /* H'2256C6 */
        /* The home ask, and then module_link_quiet asked and the answer
         * thrown away -- every branch of it lands on the same "answer
         * nought". The port had module_sizes_flag(0, 1), V2's H'22C75C. */
        if (module_home_request() != 0) return;
        return;

    case 0x005F:                            /* H'22570E */
        if (module_lid_message() != 0) return;
        if (module_home_request() != 0) return;
        module_size_step(0x00);
        return;

    case 0x0060:                            /* H'225860 */
        if (module_home_request() != 0) return;
        module_size_middle();
        return;

    case 0x0061:                            /* H'2259BE */
        if (module_lid_message() != 0) return;
        if (module_home_request() != 0) return;
        module_size_step(0x01);
        return;

    /* H'225C40. The job is not a constant: this key asks
     * module_slot_is_plain and sends H'03 for a plain slot and H'02 for
     * anything else. The port had H'03 flat. */
    case 0x0062:
        module_sizes_job((u8)(module_slot_is_plain() != 0 ? 0x03 : 0x02));
        return;                                        /* H'225BD8 */
    case 0x0063: module_sizes_job(0x02); return;       /* H'225C60 */

    case 0x0064:                            /* H'225CD6 */
        /* H'225CE4. The one site that calls module_ready_gate inline, and
         * the only one that raises H'110CD6. Where the port had
         * module_can_talk. No H'110CB1 store at the end: V1 writes the
         * four bytes and stops. */
        if (module_home_request() != 0) return;
        if (module_ready_gate() == 0) { REG8(0x00110CD6UL) = 0x01; return; }
        if (REG8(0x00110CD0UL) == 0) module_talk_end();
        if (REG8(0x00110C9CUL) != 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00110CAAUL) = 0x01;
        REG8(0x00110C93UL) = 0x01;
        REG8(0x00115C46UL) = 0x01;
        REG8(0x00115C48UL) = 0x01;
        return;

    case 0x0065:                            /* H'225D62, V3's H'0C */
        /* H'225D70. One byte, and no fault report: the port asked
         * module_fault_report(H'82) here, which put a screen up. */
        if (module_home_request() != 0) return;
        if (REG8(0x00110C9CUL) != 0) return;
        if (module_link_quiet() == 0) return;

        if (module_slot_changed() != 0) {
            REG8(0x00110C93UL) = 0x01;
            REG8(0x00110C9DUL) = 0x01;
            REG8(0x00115C4DUL) = 0x01;
            if (pattern_attr_bit3() != 0) module_size_shrink();
            REG8(0x00110C8EUL) |= 0x08;
            REG8(0x00110C8EUL) &= (u8)~0x04;
        } else {
            REG8(0x00110C9DUL) = 0x01;
            REG8(0x00110C8EUL) &= (u8)~0x08;
            REG8(0x00110C8EUL) |= 0x04;
        }
        return;

    /* The pad, H'66 to H'6E, in the order the ROM numbers the directions,
     * with the centre at H'6A. */
    case 0x0067: module_hoop_step(0x01); return;       /* H'225E8A */
    case 0x0068: module_hoop_step(0x02); return;       /* H'225F12 */
    case 0x006B: module_hoop_step(0x03); return;       /* H'226022 */
    case 0x006E: module_hoop_step(0x04); return;       /* H'2261B8 */
    case 0x006D: module_hoop_step(0x05); return;       /* H'226130 */
    case 0x006C: module_hoop_step(0x06); return;       /* H'2260A8 */
    case 0x0069: module_hoop_step(0x07); return;       /* H'225F9A */
    case 0x0066: module_hoop_step(0x08); return;       /* H'225E02 */
    case 0x006A: module_hoop_step(0x09); return;       /* H'226240 */

    case 0x006F:                            /* H'2263A0 */
        /* The rotate key. The angle is NOT worked out from the slot byte:
         * H'11EEB0 carries it and goes up by H'1E a press, round at H'168,
         * and the byte it is drawn beside goes DOWN by six and wraps to
         * H'48 at nought. H'24 in that byte puts the angle back to nought
         * before the step. The port had deg = H'B4 - byte * 5, which is
         * V2's. */
        if (module_lid_message() != 0) return;
        if (module_home_request() != 0) return;
        if (module_link_quiet() == 0) return;
        if (module_turn_fits(0x01) == 0) return;
        {
            const u32 a = 0x00115904UL + module_slot16();

            if (REG8(a) == 0x24) REG16(0x0011EEB0UL) = 0x0000;

            REG8(a) = (u8)(REG8(a) - 0x06);
            REG16(0x0011EEB0UL) = (u16)(REG16(0x0011EEB0UL) + 0x001E);
            if (REG16(0x0011EEB0UL) == 0x0168) REG16(0x0011EEB0UL) = 0x0000;
            if (REG8(a) == 0x00) REG8(a) = 0x48;

            int_to_decimal((short)REG16(0x0011EEB0UL), (char *)0x0011EEF4UL);
            REG8(0x0011EEB2UL) = 0xB0;      /* the degree sign */
            REG8(0x0011EEB3UL) = 0x00;
            module_label_right_foot((const char *)0x0011EEF4UL);
            module_size_touched();
            REG8(0x00110C8EUL) |= 0x10;
        }
        return;

    default:
        return;
    }
}

/* One axis of the fit test at H'2336E8. The corner reaches `reach' from the
 * design's own centre, that centre sits `pos' off the middle of the hoop,
 * and `lim' is how far the hoop goes. Two millimetres are kept in hand at
 * the edge.
 *
 * H'233944 and H'23398A. `pos' is a SIGNED BYTE in the H'0C-byte slot record
 * -- H'115907 and H'115908 -- not V2's word at H'119F72 on a 16-byte stride,
 * and the whole breadth it stands for is TWENTY times it, since the offset
 * is counted from the centre and the design reaches both ways. */
static u8 module_turn_clear(u32 pos, u32 lim, float reach)
{
    const short off  = (short)(u16)((u16)abs_short(
                                        (short)(signed char)REG8(pos))
                                    * (u16)0x0014);
    const short room = (short)(u16)((u16)((u16)REG16(lim)
                                          - (u16)(int)reach) - (u16)0x0016);

    if (room < off) return 0x00;
    return 0x01;
}

/* H'2336E8. Whether the design would still sit inside the hoop if it were
 * turned. One when it fits, nought when a corner would run out.
 *
 * The address was H'245848, which is V2's. Its one caller settles it:
 * H'2263FE, the rotate key on the hoop screen, asks H'2336E8 with H'01, and
 * the body's first instructions are the H'0C slot stride, H'1158FE, and
 * 2.0 over 100.0 as H'40000000 and H'42C80000.
 *
 * The design's width and height come from H'100BEE and H'100C26, scaled by
 * the slot's two percentages (twice the byte, over a hundred). Those give a
 * diagonal and the angle to its corner.
 *
 * `turn' says which rotation to try: nought takes the one the slot already
 * holds at H'119F6C, one takes six degrees off it, and anything else uses
 * whatever the stack held. Five degrees a step, minus a hundred and eighty,
 * into radians; H'119F6B turns it back the other way.
 *
 * V3 generalises this into (turn, up, by) and calls it six times over; here
 * the step is fixed and the one caller is the rotate key on screen H'16.
 *
 * The corner is then swung to each side of the angle and both are asked, on
 * each axis, to keep clear of the hoop. The first that runs out gives up.
 *
 * With a nought-wide design the ROM never works out the corner angle, and
 * with a `turn' above one it never works out the rotation either; both use
 * whatever the stack held. These start at nought, as H'240350's does, and no
 * caller goes to either. */
u8 module_turn_fits(u8 turn)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        0x000C * (u16)REG8(0x00115C6EUL));
    const u32 idx = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x00115A4EUL + (u32)(long)(short)(u16)(
            0x0012 * (u16)REG8(0x00115C6EUL))) << 1));
    const float w = (float)(u32)REG8(0x001158FEUL + s16) * 2.0f / 100.0f
                    * (float)(u32)REG16(0x00100BEEUL + idx);
    const float h = (float)(u32)REG8(0x001158FFUL + s16) * 2.0f / 100.0f
                    * (float)(u32)REG16(0x00100C26UL + idx);
    const float diag = float_sqrt(h * h + w * w);
    float corner = 0.0f, ang = 0.0f, t, x, y;

    if (f2u(w) != 0) corner = float_atan(h / w);

    /* Six degrees down, and only down. V3 takes an `up' and a `by' here and
     * has six callers between them; this build has the step built in at
     * -6.0f and exactly one caller, the rotate key on screen H'16. */
    if (turn == 0x01) {
        ang = (float)(u32)REG8(0x00115904UL + s16) - 6.0f;
    } else if (turn == 0x00) {
        ang = (float)(u32)REG8(0x00115904UL + s16);
    }

    ang = (ang * 5.0f + -180.0f) * 0.017453277f;
    if (REG8(0x00115903UL + s16) == 0x01) ang = float_flip(ang);

    t = corner + ang;
    x = float_cos(t) * diag;
    if ((long)f2u(x) < 0) x = float_flip(x);
    y = float_sin(t) * diag;
    if ((long)f2u(y) < 0) y = float_flip(y);

    if (module_turn_clear(0x00115907UL + s16, 0x00115C5AUL, x) == 0) return 0x00;
    if (module_turn_clear(0x00115908UL + s16, 0x00115C5CUL, y) == 0) return 0x00;

    t = ang - corner;
    x = float_cos(t) * diag;
    if ((long)f2u(x) < 0) x = float_flip(x);
    y = float_sin(t) * diag;
    if ((long)f2u(y) < 0) y = float_flip(y);

    if (module_turn_clear(0x00115907UL + s16, 0x00115C5AUL, x) == 0) return 0x00;
    if (module_turn_clear(0x00115908UL + s16, 0x00115C5CUL, y) == 0) return 0x00;

    return 0x01;
}


/* H'22F798. Whether the box `n' of the picking grid would reach past the
 * last pattern there is. H'110CBF is the first pattern the page shows and
 * H'0FBDF0 how many there are altogether, so a box beyond the count is one
 * with nothing in it. */
u8 module_pick_past_end(u8 n)
{
    const u16 want = (u16)((u16)REG8(0x00110CBFUL) + (u16)n);
    const u16 have = (u16)REG8(0x000FBDF0UL);

    if ((short)want > (short)have) return 0x01;
    return 0x00;
}

/* H'236F08 and H'236F54. Two more arrows: box ten and box eleven, each with
 * a lit picture and a dim one. They share their pictures with the page
 * arrows below, which is why the addresses are written out here rather than
 * given names of their own. */
void module_arrow_10(u8 lit)
{
    if (lit != 0) hitbox_blit(0x000A, LCD_FRAME_A, 0x003B0503UL);
    else          hitbox_blit(0x000A, LCD_FRAME_A, 0x003B053FUL);
}

void module_arrow_11(u8 lit)
{
    if (lit != 0) hitbox_blit(0x000B, LCD_FRAME_A, 0x003B057BUL);
    else          hitbox_blit(0x000B, LCD_FRAME_A, 0x003B05B7UL);
}

/* H'22FC98. The stitch stream and the marks that go with it put back to
 * nothing: H'0A41 bytes of whatever H'11EEE8 points at, the two H'15-byte
 * tables at H'0FFFA6 and H'0FFFE2, and the dozen odds and ends around
 * H'0FFFB6 that say where the stream has got to. */
void module_stitch_marks_clear(void)
{
    u16 i;
    u8 k;

    for (i = 0; i < 0x0A41; i++) REG8(REG32(0x0011EEE8UL) + (u32)i) = 0x00;

    /* H'22FCC4 is CMP.B #H'0F; V2's H'238BC8 is H'15. */
    for (k = 0; k < 0x0F; k++) {
        REG8(0x000FFFA6UL + (u32)k) = 0x00;
        REG8(0x000FFFE2UL + (u32)k) = 0x00;
    }

    REG8(0x000FFFB6UL) = 0x00;
    REG8(0x000FFFF1UL) = 0x00;
    REG8(0x000FFFC0UL) = 0x00;
    REG16(0x000FFFBCUL) = 0x0000;
    REG8(0x000FFFB7UL) = 0x00;
    REG8(0x000FFFB8UL) = 0x00;
    REG16(0x000FFFBAUL) = 0x0000;
    REG16(0x000FFFBEUL) = 0x0000;
    REG8(0x000FFFE0UL) = 0x00;
    REG8(0x000FFFE1UL) = 0x00;
}

/* H'230BEC. A number written right-aligned into a box, and -- when `mark' is
 * anything but nought -- the character at H'6D in this font put in a second
 * box sixty-two pixels to its left. H'11EEF9 is cleared first so that a
 * shorter number cannot leave a digit of the last one behind it. */
/* NOT PLACED. H'230BEC is the address applicationv2's comment for this routine
 * claims, which means the port's model never translated it -- and the two
 * images put almost nothing in the same place, so it is V2's. In V1 it is
 * a run of POP.W instructions, so the tail of something else. tools/v2addr.py is what finds these. */

void module_number_label(short n, u16 x0, u16 y0, u16 x1, u16 y1, u16 mark)
{
    REG8(0x0011EEF9UL) = 0x00;
    int_to_decimal(n, (char *)0x0011EEF4UL);
    text_draw((const char *)0x0011EEF4UL, x0, y0, x1, y1,
              0x0001, 0x00, (const u8 *)0x00115500UL);

    if (mark != 0) {
        REG8(0x0011EEF4UL) = 0x6D;
        REG8(0x0011EEF5UL) = 0x00;
        text_draw((const char *)0x0011EEF4UL, (u16)(x0 + 0xFFC2), y0,
                  (u16)(x1 + 0xFFC2), y1, 0x0001, 0x00,
                  (const u8 *)0x00115500UL);
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'242ABC, and NOTHING IN V1 CALLS IT: no JSR anywhere in H'200000..
 * H'250000 names the address. V2's pick arms call it; V1's two -- H'225326
 * and H'224F7E -- go straight from the slot stores to the attribute test,
 * and the port had V2's call in both. It is kept as transcription.
 *
 * The call was also the hang: the wait loops here turn module_panel_blink
 * for as long as the link stays busy, and in a comparison run there is
 * nothing on the other end of the link to answer, so it never stops. Both
 * picking screens read as "the rebuild did not return" on the one case that
 * got this far.
 *
 * The picked pattern handed over to the module: a code in H'115C4F worked
 * out from the slot's second record byte, then two messages sent one after
 * the other, each waited on until the link goes quiet again.
 *
 * The code is H'0C for a record byte of nought and one more for each step up
 * to eight; anything above that gets H'15. The ROM writes this as a jump
 * table of nine arms that each store one constant, which is a table of nine
 * constants with the arithmetic spelled out.
 *
 * The wait after the first message tests only three of the six things
 * H'242CCA does -- the ROM has the shorter form here and the longer one
 * either side of it. */
/* NOT PLACED. H'242ABC is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_pattern_send(void)
{
    const u8 k = REG8(0x00115A53UL + module_slot12());

    REG8(0x00115C4FUL) = (u8)(0x0C + (k > 0x08 ? 0x09 : k));

    while (module_link_quiet() == 0) module_panel_blink(0x01);

    REG8(0x0011EEC3UL) = 0x03;
    link_send_start();

    while ((REG8(0x00110C8EUL) & 0x21) != 0 || REG8(0x0011EEC0UL) != 0 ||
           REG8(0x0011EED8UL) != 0) {
        module_panel_blink(0x01);
    }

    REG8(0x0011EEC3UL) = 0x04;
    REG8(0x0011EEC4UL) = 0x01;
    link_send_start();

    while (module_link_quiet() == 0) module_panel_blink(0x01);

    module_panel_box(0x01);
}

/* H'22EE24. One row of the picking grid: three cells across, each holding a
 * pattern's thumbnail and its number beside it.
 *
 * `row' picks the row and gives the cells their y; the loop runs the three
 * cells across and gives them their x, and the pattern each cell shows is
 * H'110CBF plus three for the row plus one for the cell. `count' is how many
 * of the three have a pattern at all -- a cell past it is cleared and left
 * empty.
 *
 * The thumbnails are H'022E bytes apart in a block that is either in RAM at
 * H'0E0200 or in the data at H'0FC29E, which `from_ram' chooses, and each is
 * H'3E rows of nine bytes with a bit to a pixel, drawn one pixel at a time.
 *
 * The number beside a cell is drawn with the mark after it only when the
 * module has more patterns than the machine knows about and this cell is one
 * of the extra ones -- bit 1 of H'110C8F says the module has been asked, and
 * H'0FC1C5 against H'0FBDF0 is how many more. The ROM writes the plain case
 * out twice, once for each way of reaching it. */
void module_pick_row(u8 row, u16 first, u16 count, u16 from_ram)
{
    const u32 src = ((from_ram & 0xFF) == 0x01 ? 0x000E0100UL : 0x000FC29EUL)
                  + (u32)(u16)((u16)first * (u16)0x022E);
    const u16 y0 = (u16)((u16)((u16)row << 2)
                         + (u16)((u16)0x003E * (u16)row) + 0x0029);
    u16 c;

    for (c = 0; c < 0x0003; c++) {
        const u16 x0 = (u16)((u16)(0x0008 + (u16)(0x004C * c))
                             + (c < 0x0002 ? 0x0000 : 0x0002));
        module_box_clear((u16)(x0 + 1), y0,
                         (u16)(x0 + 0x47), (u16)(y0 + 0x3D));

        if ((u16)(u8)count <= c) continue;

        {
            u16 i, j, b, at;

            for (i = 0; i < 0x003E; i++) {
                at = 0;
                for (j = 0; j < 0x0009; j++) {
                    const u8 byte = REG8(src + (u32)(u16)(
                        (u16)((u16)0x0009 * i) + (u16)((u16)0x022E * c) + j));
                    u8 m = 0x80;

                    for (b = 0; b < 0x0008; b++) {
                        if ((u8)(m & byte) == m) {
                            plot_pixel((u16)(x0 + at), (u16)(y0 + i),
                                       LCD_FRAME_A, 0x03);
                        }
                        m = (u8)(m >> 1);
                        at++;
                    }
                }
            }
        }

        /* H'22EF86. The cell ends with the pixels. V2 draws the pattern's
         * number beside it, and the mark after the number when the module
         * has more patterns than the machine knows about -- the H'110C8F
         * bit 1 arm, H'114D74 and H'114D75, and module_number_label. None
         * of that is in V1, and H'114D74 and H'114D75 are V2's. */
    }
}

/* H'22EFAE and H'22F0C0. The two keys that page the picking grid.
 *
 * Both start by looking for a colour boundary between where the page is now
 * and where the step would take it: the colours are H'1B patterns apart, and
 * if one falls inside the step the page does not move at all -- instead
 * H'110CC0 is put on the boundary, H'110CBB says which way it was reached
 * and the slot's record byte takes the colour's number. Only when no
 * boundary is in the way does the page itself move three along.
 *
 * When it does move, the three rows already on the screen are slid up or
 * down by a region copy and the one row that has come into view is drawn.
 * The two arrows are then lit or dimmed by where the page has ended up. */
void module_page_back(void)
{
    if (REG8(0x00110CBFUL) == 0) return;

    /* H'22EFC4. No loop: one range test, H'15 to H'1B, and then only when
     * H'110CC0 is not already nought. V2 walks three colour boundaries (and
     * V3 nine), puts H'110CC0 on whichever one it found, writes H'02 to
     * H'110CBB and the boundary's number to the slot, and clears H'114D69 --
     * which is V2's. V1 clears H'110CC0, writes H'01, and puts nought in
     * the slot. */
    if (REG8(0x00110CBFUL) >= 0x15 && REG8(0x00110CBFUL) <= 0x1B &&
        REG8(0x00110CC0UL) != 0) {
        REG8(0x00110CC0UL) = 0x00;
        REG8(0x00110CBBUL) = 0x01;
        REG8(0x00115A53UL + module_slot12()) = 0x00;
        return;
    }

    REG8(0x00110CBFUL) = (u8)(REG8(0x00110CBFUL) - 0x03);

    region_copy(0x0008, 0x0029, 0x00ED, 0x00A8, 0x006B,
                LCD_FRAME_A, LCD_FRAME_A);

    {
        /* H'237C70. The count of rows is worked out and tested in eight bits
         * here -- SUB.B into R4H, CMP.B against three -- where V3 widens both
         * bytes first and does it in sixteen. */
        signed char rows = (signed char)(u8)((u8)REG8(0x000FBDF0UL)
                                             - (u8)REG8(0x00110CBFUL));
        const u8 row = (u8)(REG8(0x00110CBFUL) - REG8(0x00110CC0UL));

        if (rows > 0x03) rows = 0x03;
        if (rows >= 0) module_pick_row(0x00, (u16)row, (u16)(u8)rows, 0x0000);
    }

    module_arrow_10(REG8(0x00110CBFUL) != 0 ? 0x01 : 0x00);
    module_arrow_11((short)(u16)((u16)REG8(0x000FBDF0UL)
                                 - (u16)REG8(0x00110CBFUL)) > 0x0009
                    ? 0x01 : 0x00);
}

void module_page_on(void)
{
    /* H'22F0D8. Eight bits again. */
    if (!((signed char)(u8)((u8)REG8(0x000FBDF0UL)
                            - (u8)REG8(0x00110CBFUL)) > 0x09)) {
        return;
    }

    /* H'22F0E2. One range test, H'12 to H'18, and then only when H'110CC0
     * is not already H'1B. V2 walks three boundaries and writes whichever
     * one it found; V1 writes H'1B, H'01 and H'01 and does not touch
     * H'114D69, which is V2's. See module_page_back. */
    if (REG8(0x00110CBFUL) >= 0x12 && REG8(0x00110CBFUL) <= 0x18 &&
        REG8(0x00110CC0UL) != 0x1B) {
        REG8(0x00110CC0UL) = 0x1B;
        REG8(0x00110CBBUL) = 0x01;
        REG8(0x00115A53UL + module_slot12()) = 0x01;
        return;
    }

    REG8(0x00110CBFUL) = (u8)(REG8(0x00110CBFUL) + 0x03);

    region_copy(0x0008, 0x006B, 0x00ED, 0x00EA, 0x0029,
                LCD_FRAME_A, LCD_FRAME_A);

    {
        /* H'22F166. Eight bits here too. */
        signed char rows = (signed char)(u8)((u8)REG8(0x000FBDF0UL)
                                - (u8)((u8)REG8(0x00110CBFUL) + 0x06));
        const u8 row = (u8)((u8)(REG8(0x00110CBFUL)
                                 - REG8(0x00110CC0UL)) + 0x06);

        if (rows > 0x03) rows = 0x03;
        if (rows >= 0) module_pick_row(0x02, (u16)row, (u16)(u8)rows, 0x0000);
    }

    module_arrow_10(REG8(0x00110CBFUL) != 0 ? 0x01 : 0x00);
    module_arrow_11((short)(u16)((u16)REG8(0x000FBDF0UL)
                                 - (u16)REG8(0x00110CBFUL)) > 0x0009
                    ? 0x01 : 0x00);
}

/* H'224FE8. Screen H'14's press: the grid of patterns to pick from.
 *
 * The hit test covers boxes one to H'0D, but it is the box's *value* that is
 * dispatched on and those run well past the box numbers -- H'17 and H'18
 * page the grid, H'55 and H'1A are the two ways out, and one to nine are the
 * nine cells. Unlike the other module screens this one is a run of
 * comparisons rather than a jump table.
 *
 * Picking a cell works out which colour the pattern belongs to -- H'1B
 * patterns to a colour -- and puts the colour in the slot's record and the
 * pattern's place within it beside it. Where it goes next depends on bit 3
 * of the pattern's attribute byte. */
void module_pick_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000D, &value, &index) != 0x03) return;

    message_show_held(index);
    REG8(0x00110CC2UL) = 0x03;
    if (module_busy() != 0) return;

    if (value == 0x0017) { module_page_back(); return; }
    if (value == 0x0018) { module_page_on();   return; }

    if (value == 0x005A) {
        module_buffers_clear();
        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CD1UL) = 0x00;
        REG8(0x00115A51UL + module_slot12()) = 0x00;
        REG8(0x00110CBFUL) = 0x00;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CC2UL) = 0x02;
        screen_switch(0x13, 0x01, 0x00);
        return;
    }

    if (value == 0x001A) {
        module_buffers_clear();
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CC2UL) = 0x01;
        screen_switch(0x12, 0x01, 0x00);
        return;
    }

    if ((short)value < 0x0001) return;
    if ((short)value > 0x0009) return;

    {
        const u8 v = (u8)value;
        const u16 reach = (u16)((u16)REG8(0x00110CBFUL) + value);

        if (module_pick_past_end(v) != 0) return;
        if (REG16(0x00110C8AUL) & 0x4000) return;
        if (module_link_quiet() == 0) return;
        if (!(REG8(0x00110C8FUL) & 0x01)) return;
        if (REG8(0x00110CA8UL) != 0) return;

        REG8(0x00110CC9UL) = 0x00;
        stitch_reset_current();

        /* H'225184. Four arms, not V2's one division. Which pair is taken
         * is whether H'110CC0 -- the patterns in the colour the grid is
         * showing -- is H'1B, the full colour; and within each pair it is
         * whether the page start plus the cell has passed H'1B. The port
         * had V2's single "divide by H'1B for the colour, take the
         * remainder for the place", which is only the H'1B arm's answer
         * and only when the page does not straddle. */
        if (REG8(0x00110CC0UL) == 0x1B) {
            if ((short)reach > 0x001B) {
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00110CBFUL) + v);
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00115A4EUL + module_slot12())
                         - REG8(0x00110CC0UL));
                REG8(0x00115A53UL + module_slot12()) = 0x01;
            } else {
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00110CBFUL) + v);
                REG8(0x00115A53UL + module_slot12()) = 0x00;
            }
        } else {
            if ((short)reach > 0x001B) {
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00110CBFUL) + v);
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00115A4EUL + module_slot12()) - 0x1B);
                REG8(0x00115A53UL + module_slot12()) = 0x01;
            } else {
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00110CBFUL) + v);
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00115A4EUL + module_slot12())
                         - REG8(0x00110CC0UL));
                REG8(0x00115A53UL + module_slot12()) = 0x00;
            }
        }

        REG16(0x0011A6BEUL) = value;
        REG8(0x0011EF36UL) = 0x00;
        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x00110CBDUL) = 0x00;
        REG16(0x0011EF2CUL) = 0x0000;
        REG16(0x0011EF2EUL) = 0x0000;

        /* H'225326 goes straight to the attribute test: no
         * module_pattern_send, which is V2's, and no H'110CC7 either way.
         * The send is what the C was hanging in -- module_panel_blink
         * draws for ever when the link has nothing on the other end. */
        if (pattern_attr_bit3() != 0) {
            screen_switch(0x38, 0x01, 0x00);
            module_stitch_marks_clear();
            REG8(0x00110CC2UL) = 0x06;
            REG8(0x00110CB3UL) = 0x01;
        } else {
            REG8(0x00110C9FUL) = 0x01;
            screen_switch(0x23, 0x01, 0x00);
            REG8(0x00110CA9UL) = 0x01;
            REG8(0x00110CA8UL) = 0x03;
        }
    }
}

/* H'224D9C. Screen H'13's press, which is screen H'14's over again with four
 * things changed:
 *
 *   - the state byte it leaves behind is H'02 rather than H'03;
 *   - the H'55 key is the one that wants the module answering, not the cell,
 *     so bit 0 of H'110C8F is tested there instead;
 *   - that key hands on the *other* kind, so H'110CD1 and the slot's H'115A51
 *     both take one rather than nought, and it goes to screen H'14;
 *   - the H'1A key writes its two bytes the other way round.
 *
 * Everything else -- the paging keys, the nine cells and the colour
 * arithmetic under them -- is the same, and the cell arm ends in the same
 * H'242ABC that cannot be reached in a comparison run. */
void module_pick_screen_b(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000D, &value, &index) != 0x03) return;

    message_show_held(index);
    REG8(0x00110CC2UL) = 0x02;
    if (module_busy() != 0) return;

    if (value == 0x0017) { module_page_back(); return; }
    if (value == 0x0018) { module_page_on();   return; }

    if (value == 0x005A) {
        if (!(REG8(0x00110C8FUL) & 0x01)) return;

        module_buffers_clear();
        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CD1UL) = 0x01;
        REG8(0x00115A51UL + module_slot12()) = 0x01;
        REG8(0x00110CBFUL) = 0x00;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CC2UL) = 0x03;
        screen_switch(0x14, 0x01, 0x00);
        return;
    }

    if (value == 0x001A) {
        module_buffers_clear();
        REG8(0x00110CC2UL) = 0x01;
        REG8(0x00110CCCUL) = 0x01;
        screen_switch(0x12, 0x01, 0x00);
        return;
    }

    if ((short)value < 0x0001) return;
    if ((short)value > 0x0009) return;

    {
        const u8 v = (u8)value;

        if (module_pick_past_end(v) != 0) return;
        if (REG16(0x00110C8AUL) & 0x4000) return;
        if (module_link_quiet() == 0) return;
        if (REG8(0x00110CA8UL) != 0) return;

        /* H'224F28. The reset comes first and there is no colour
         * arithmetic at all: one store of the page start plus the cell,
         * and H'115A53 is left alone. H'110CC9 goes down with the other
         * five, not before the reset. */
        stitch_reset_current();
        REG8(0x00115A4EUL + module_slot12()) = (u8)(REG8(0x00110CBFUL) + v);

        REG16(0x0011A6BEUL) = value;
        REG8(0x00110CC9UL) = 0x00;
        REG8(0x0011EF36UL) = 0x00;
        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x00110CBDUL) = 0x00;
        REG16(0x0011EF2CUL) = 0x0000;
        REG16(0x0011EF2EUL) = 0x0000;

        if (pattern_attr_bit3() != 0) {
            screen_switch(0x38, 0x01, 0x00);
            module_stitch_marks_clear();
            REG8(0x00110CC2UL) = 0x06;
            REG8(0x00110CB3UL) = 0x01;
        } else {
            REG8(0x00110C9FUL) = 0x01;
            screen_switch(0x23, 0x01, 0x00);
            REG8(0x00110CA9UL) = 0x01;
            REG8(0x00110CA8UL) = 0x03;
        }
    }
}

/* H'224C4C. Screen H'12's press: which of the two kinds of pattern to pick.
 *
 * Three boxes, and the third does nothing at all. The first two do the same
 * eight things in the same order and differ only in what they hand on: key
 * one leaves H'110CD1 and the slot's H'115A51 at nought and goes to screen
 * H'13, key two puts one in both and goes to H'14 -- which is the pair of
 * picking screens the other way round from where they send each other.
 *
 * Neither asks the module to say what it is first: V2 calls module_identify
 * and gives up with a claim of H'0B when it will not, and the C had that in
 * both arms. V2 also clears H'11EF36, claims H'05 and calls
 * pattern_slot_begin; none of that is here. Only the second arm wants bit 0
 * of H'110C8F, which is the module having answered how many patterns it
 * holds.
 *
 * H'110CDB is set to ONE in both arms -- H'224CB2 and H'224D2C store the
 * same register that just put H'01 in H'110CB2 -- where V2 clears it. */
void module_kind_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return;

    message_show_held(index);
    REG8(0x00110CC2UL) = 0x01;
    if (module_busy() != 0) return;

    if (value == 0x0001) {
        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CDBUL) = 0x01;
        screen_switch(0x13, 0x01, 0x00);
        REG8(0x00110CD1UL) = 0x00;
        REG8(0x00115A51UL + module_slot12()) = 0x00;
        REG8(0x00115A53UL + module_slot12()) = 0x00;
        REG8(0x00110CC2UL) = 0x02;
        return;
    }

    if (value == 0x0002) {
        if (!(REG8(0x00110C8FUL) & 0x01)) return;

        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CDBUL) = 0x01;
        screen_switch(0x14, 0x01, 0x00);
        REG8(0x00110CD1UL) = 0x01;
        REG8(0x00115A51UL + module_slot12()) = 0x01;
        REG8(0x00115A53UL + module_slot12()) = 0x00;
        REG8(0x00110CC2UL) = 0x03;
        return;
    }
}

/* H'22DF4E. The pedal seen for the first time: H'110CAC is H'EE while there
 * is nothing to notice and H'FF once it has been, so the pass only happens
 * on the edge. Bit 0 of H'FFFEC4 is the pedal itself. */
void module_pedal_pass(void)
{
    if (REG8(0x00110CACUL) == 0xEE) return;
    if (!(REG8(0x00FFFEC4UL) & 0x01)) return;

    REG8(0x00110CACUL) = 0xFF;
    module_wait_pass();
}

/* H'215E06. Screen H'11's press: the two digits typed on the number pad
 * taken as a pattern number.
 *
 * Only boxes nine and ten are live. Box ten's value H'1A goes back to
 * screen H'0E; box nine's H'19 looks the number up: the two digits at
 * H'11A6B6 and H'11A6B7 make a number, that indexes the word table at
 * H'3ED016, and the word there is the pattern. A nought there, or a pattern
 * the machine will not go to, and it gives up to screen H'0E as well.
 *
 * Ninety-one instructions against V2's hundred and seventy-six, and almost
 * everything V2 does besides the lookup is absent: no H'110D04 gate on
 * either key, no screen_stack_clear, no screen_stack_pop, and neither of
 * V2's two queue_record_set calls -- the pair that write one field of the
 * pattern's record with nought when the second digit is four and five when
 * the pattern is number one. The table is an immediate address here, not
 * the pointer at H'11B0B8, and the screen switched to is H'0E in all three
 * places where V2 uses H'0F and H'10.
 *
 * The test on H'57FF80 before the digits are read chooses between two arms
 * that are the same instructions, which is the compiler having duplicated
 * one; it is written once here.
 */
void goto_number_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0009, 0x000A, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0019) {
        const short typed =
            (short)(u16)((u16)((u16)0x000A * (u16)REG8(0x0011A6B6UL))
                         + (u16)REG8(0x0011A6B7UL));
        const u16 pattern =
            REG16(0x003ED016UL + (u32)(long)(short)(u16)((u16)typed << 1));

        if (pattern == 0x0000) {
            screen_switch(0x0E, 0x01, 0x00);
            return;
        }

        if (goto_pattern_number(pattern) == 0) {
            screen_switch(0x0E, 0x01, 0x00);
            return;
        }

        if (REG8(0x00FFFEC4UL) & 0x01) module_pedal_pass();
        return;
    }

    if (value == 0x001A) {
        screen_switch(0x0E, 0x01, 0x00);
        return;
    }
}

/* H'230B8E. A number written centred in a box, in the font at H'115180.
 *
 * The plain sister of H'230BEC: no mark after it, centred rather than
 * right-aligned, and the other font. H'11EEF9 is cleared first so that a
 * shorter number cannot leave a digit of the last one behind it. */
/* NOT PLACED. H'230B8E is the address applicationv2's comment for this
 * routine claims, word for word, so the port's model never translated it --
 * and V1 has a BHI at H'230B8E, in the middle of a loop that draws into
 * H'100C87, not the head of a routine. The sentence about fourteen callers
 * came over with the rest of the comment and is V2's count: no JSR or BSR in
 * V1 names H'230B8E at all.
 *
 * Its sister H'230BEC carries the same note for the same reason. H'11EEF9,
 * the translation of V2's H'11F0D9, occurs nowhere in V1's image either --
 * tools/staleaddr.py has it in the "neither" class -- which is what one
 * expects of a routine that was never placed.
 *
 * tools/v2addr.py is what finds these, and this one it did not: its rule
 * skipped any comment naming a second code address, and the second address
 * here is the sister's. The rule is gone. */
/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
void module_number_centred(short n, u16 x0, u16 y0, u16 x1, u16 y1)
{
    REG8(0x0011EEF9UL) = 0x00;
    int_to_decimal(n, (char *)0x0011EEF4UL);
    text_draw((const char *)0x0011EEF4UL, x0, y0, x1, y1,
              0x0001, 0x02, (const u8 *)0x00115180UL);
}

/* ---- the module's own service pass --------------------------------------
 * H'22B8C0, reached from H'206020 as main_loop_normal's first call, and
 * until now the last stub in the application.
 *
 * Twenty-three of the forty-nine addresses it calls are not reconstructed.
 * They are stubbed below rather than left out: a stub that does nothing is
 * visible in a diff, and the paths that do not need one are then right.
 * analysis/embroidery_service.md lists them with their sizes and the order
 * to take them in.
 *
 * The names are the addresses, because what they do is not known yet.
 */

/* H'23275E. Two blocks wiped -- H'AA bytes at H'100BB8 and H'400 at
 * H'0FBDF0 -- and bit H'4000 of H'110C8A down behind them. */
static void module_pattern_clear(void)
{
    u16 i;

    for (i = 0; i < 0x00AA; i++) REG8(0x00100BB8UL + (u32)i) = 0x00;
    for (i = 0; i < 0x0400; i++) REG8(0x000FBDF0UL + (u32)i) = 0x00;
    REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) & ~0x4000);
}

/* H'236D5C. Four bytes of the module's name at H'0FC1D0 copied into a local
 * buffer, anything that is not a digit becoming '0', and the fifth byte the
 * terminator. The buffer is a local and the routine ends there: nothing
 * reads what it built. It runs only when byte H'03 of the H'12 byte record
 * is H'01.
 *
 * Kept because the ROM has it and embroidery_service's seventh step calls
 * it. V2 draws the string it builds; this build does not. */
static void module_name_digits(void)
{
    /* volatile so the stores stay: nothing reads the buffer and gcc would
     * drop the whole loop otherwise, which the original does not. */
    volatile char buf[12];
    u8 i;

    if (REG8(PAT_B(0x03)) != 0x01) return;

    for (i = 0; i < 0x04; i++) {
        const u8 c = REG8(0x000FC1D0UL + (u32)i);

        if (c >= 0x30 && c <= 0x39) buf[i] = (char)REG8(0x000FC1D0UL + (u32)i);
        else                        buf[i] = '0';
    }
    buf[i] = '\0';
    (void)buf[0];
}

/* H'22D598. Two steps of H'110CB9, and the step it is given is raised when
 * they are done: message H'04 with H'11EEC4 H'06 goes out on the first, and
 * the second waits for it and then steps the caller's counter on. */
static void module_speed_step(u8 *step)
{
    if (REG8(0x00110CB9UL) == 0x00) {
        if (module_link_quiet() == 0) return;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x06;
        link_send_start();
        REG8(0x00110CB9UL) = (u8)(REG8(0x00110CB9UL) + 1);
        return;
    }

    if (REG8(0x00110CB9UL) != 0x01) return;
    if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
    if (REG8(0x0011EEC0UL) != 0) return;
    if (REG8(0x0011EED8UL) != 0) return;

    *step = (u8)(*step + 1);
    REG8(0x00110CB9UL) = 0x00;
}

/* One row of the grid: how many cells carry a pattern is H'0FBDF0 less
 * where the row starts, clamped to three, and a negative count draws
 * nothing at all. The original pushes the whole of R4 for the count --
 * the pattern number is in its top half -- and module_pick_row reads only
 * the low byte, so the byte is what is passed here. */
static void module_grid_row(u8 row, u8 first, u8 base, u8 from_ram)
{
    signed char count = (signed char)(u8)(REG8(0x000FBDF0UL) - base);

    if (count > 3) count = 3;
    if (count < 0) return;
    module_pick_row(row, (u16)first, (u16)(u8)count, (u16)from_ram);
}

/* NO V1 ADDRESS: inlined. The ROM writes it out twice, at H'22EDD4 and
 * H'22F6EC, and has no routine for it; it is kept as a helper of the
 * port's because two places want it.
 *
 * The two page arrows set from where the page is: box ten lit while the
 * page is off its start, box eleven lit while there is more than nine
 * patterns' worth left. */
static void module_grid_arrows(void)
{
    if (REG8(0x00110CBFUL) != 0) module_arrow_10(0x01);
    else                         module_arrow_10(0x00);

    if ((short)(u16)((u16)REG8(0x000FBDF0UL) - (u16)REG8(0x00110CBFUL))
        > (short)0x0009) {
        module_arrow_11(0x01);
    } else {
        module_arrow_11(0x00);
    }
}

/* H'22F408. The grid redrawn after a colour boundary moved, and the only
 * routine that draws a row out of the RAM copy at H'0E0100 rather than the
 * ROM at H'0FC29E -- which is what module_pick_row's last argument picks.
 *
 * H'110CDF is the one-shot that asks for it, and it is taken down on the
 * way in. Which of the three rows come from RAM depends on the pair
 * H'110CC0 and H'110CBF: H'1B with H'15 takes the first two from RAM, H'1B
 * with H'18 only the first, anything else with H'18 the last two, and
 * anything else with H'15 only the last. Any other H'110CBF answers nought
 * without drawing.
 *
 * It answers H'01 when it drew and H'00 when it did not. */
static u8 module_grid_redraw(void)
{
    const u8 page = REG8(0x00110CBFUL);
    const u8 off  = (u8)(page - REG8(0x00110CC0UL));

    if (REG8(0x00110CDFUL) == 0) return 0x00;
    REG8(0x00110CDFUL) = 0x00;

    if (REG8(0x00110CC0UL) == 0x1B) {
        if (page == 0x15) {
            module_grid_row(0x00, 0x00, page, 0x01);
            module_grid_row(0x01, 0x03, (u8)(page + 3), 0x01);
            module_grid_row(0x02, (u8)(off + 6), (u8)(page + 6), 0x00);
        } else if (page == 0x18) {
            module_grid_row(0x00, 0x03, page, 0x01);
            module_grid_row(0x01, (u8)(off + 3), (u8)(page + 3), 0x00);
            module_grid_row(0x02, (u8)(off + 6), (u8)(page + 6), 0x00);
        } else {
            return 0x00;
        }
    } else {
        if (page == 0x18) {
            module_grid_row(0x00, off, page, 0x00);
            module_grid_row(0x01, 0x00, (u8)(page + 3), 0x01);
            module_grid_row(0x02, 0x03, (u8)(page + 6), 0x01);
        } else if (page == 0x15) {
            module_grid_row(0x00, off, page, 0x00);
            module_grid_row(0x01, (u8)(off + 3), (u8)(page + 3), 0x00);
            module_grid_row(0x02, 0x00, (u8)(page + 6), 0x01);
        } else {
            return 0x00;
        }
    }

    module_grid_arrows();
    return 0x01;
}

/* H'22E8FE. The picking grid filled in, nine steps of H'110CB2 off a jump
 * table at H'22E928 indexed by the counter minus one. A counter of nought,
 * or one past nine, touches nothing.
 *
 *   H'01  H'110CC7 down, the H'46 pass gap armed at H'11EF45 and the row
 *         counter H'11EF46 put down
 *   H'02  the gap counted out -- H'11A661 up reloads it -- then both page
 *         arrows put out
 *   H'03  H'110CDF up short-circuits the lot: the counter goes to H'09 and
 *         module_grid_redraw is asked, and an answer of one puts the
 *         counter down instead. Otherwise message H'01 goes out
 *   H'04  module_speed_step, which steps H'110CB2 itself when it is done
 *   H'05  message H'03 with H'115C4F H'08
 *   H'06  message H'04 with H'11EEC4 H'01
 *   H'07  with H'110CCC up, module_name_digits and message H'04 with
 *         H'11EEC4 H'03, and H'110CCC down; otherwise just the step
 *   H'08  the rows drawn one per pass as the module reports them --
 *         H'11EED9 says which third has arrived and H'11EF46 which row is
 *         next -- and the step is left once the link is quiet or all three
 *         rows are in
 *   H'09  whatever rows H'11EF46 did not reach drawn in one go, the arrows
 *         set, and the counter down
 */
void module_grid_service(void)
{
    const u8 st = (u8)(REG8(0x00110CB2UL) - 1);

    if (st > 0x08) return;

    switch (st) {
    case 0x00:
        REG8(0x00110CC7UL) = 0x00;
        REG8(0x0011EF45UL) = 0x46;
        REG8(0x0011EF46UL) = 0x00;
        REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        return;

    case 0x01:
        if (REG8(0x0011EF45UL) != 0) {
            REG8(0x0011EF45UL) = (u8)(REG8(0x0011EF45UL) - 1);
            return;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG8(0x0011EF45UL) = 0x46;
            return;
        }
        module_arrow_10(0x00);
        module_arrow_11(0x00);
        REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        return;

    case 0x02:
        if (REG8(0x00110CDFUL) != 0) {
            REG8(0x00110CB2UL) = 0x09;
            if (module_grid_redraw() != 0) REG8(0x00110CB2UL) = 0x00;
            return;
        }
        if (module_link_quiet() == 0) return;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        return;

    case 0x03:
        module_speed_step((u8 *)0x00110CB2UL);
        return;

    case 0x04:
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x08;
        link_send_start();
        REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        return;

    case 0x05:
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        return;

    case 0x06:
        if (REG8(0x00110CCCUL) == 0) {
            REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
            return;
        }
        if (module_link_quiet() == 0) return;
        module_name_digits();
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x03;
        link_send_start();
        REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        REG8(0x00110CCCUL) = 0x00;
        return;

    case 0x07: {
        const u8 got = REG8(0x0011EED9UL);
        const u8 page = REG8(0x00110CBFUL);
        const u8 off = (u8)(page - REG8(0x00110CC0UL));

        if (REG16(0x00110C8AUL) & 0x4000) module_pattern_clear();

        if (got >= 0x01 && got <= 0x07) {
            if (REG8(0x0011EF46UL) == 0x00) {
                module_grid_row(0x00, off, page, 0x00);
                REG8(0x0011EF46UL) = (u8)(REG8(0x0011EF46UL) + 1);
            }
        } else if (got >= 0x08 && got <= 0x0B) {
            if (REG8(0x0011EF46UL) == 0x01) {
                module_grid_row(0x01, (u8)(off + 3), (u8)(page + 3), 0x00);
                REG8(0x0011EF46UL) = (u8)(REG8(0x0011EF46UL) + 1);
            }
        } else if (got >= 0x0C && got <= 0x0F) {
            if (REG8(0x0011EF46UL) == 0x02) {
                module_grid_row(0x02, (u8)(off + 6), (u8)(page + 6), 0x00);
                REG8(0x0011EF46UL) = (u8)(REG8(0x0011EF46UL) + 1);
            }
        }

        if (module_link_quiet() != 0 || REG8(0x0011EF46UL) >= 0x03) {
            REG8(0x00110CB2UL) = (u8)(REG8(0x00110CB2UL) + 1);
        }
        return;
    }

    default: {
        const u8 page = REG8(0x00110CBFUL);
        const u8 off = (u8)(page - REG8(0x00110CC0UL));

        if (module_link_quiet() == 0) return;

        if (REG8(0x0011EF46UL) < 0x01) {
            module_grid_row(0x00, off, page, 0x00);
        }
        if (REG8(0x0011EF46UL) < 0x02) {
            module_grid_row(0x01, (u8)(off + 3), (u8)(page + 3), 0x00);
        }
        if (REG8(0x0011EF46UL) < 0x03) {
            module_grid_row(0x02, (u8)(off + 6), (u8)(page + 6), 0x00);
        }

        module_grid_arrows();
        REG8(0x00110CB2UL) = 0x00;
        return;
    }
    }
}

static u8 module_slot_byte5(void);

/* H'235D66. The screen the module is about to need, laid out one pass at a
 * time: H'110CA8 says which, and H'11EF20 is the H'46 pass gap that every
 * arm leaves behind it. H'11A661 up -- a screen still to lay out -- reloads
 * the gap and gives this pass away.
 *
 * Six states and a seventh at H'2D, and the two words H'11EF30 and H'11EF32
 * are the size every one of them hands on:
 *
 *   H'01  the design screen: module_area_show, box four, the hoops
 *   H'02  the scale screen: module_scale_show and the hoops
 *   H'03  back to the sewing screen, but only once H'110C9F is down --
 *         while it is up the gap is set to ONE pass, not H'46, so it comes
 *         straight back
 *   H'04  module_size_show and the hoops, with bit 4 of H'110C8E up
 *   H'05  the colour screen: the labels, label_colours_picture, the minutes
 *         when H'11EF34 has any, box six and the two arrows in boxes three
 *         and four
 *   H'06  the sew: the panel put back and module_sew_run, which does not
 *         come back until the sew is over, then H'0FFFF7 from H'110CD1
 *   H'2D  the colour list: the labels, the minutes, bit 5 of H'FFFEC4, the
 *         two arrows in boxes one and two, and the colour's own bitmap
 */
void module_screen_service(void)
{
    const u8 st = REG8(0x00110CA8UL);

    if (st == 0x00) return;

    if (REG16(0x0011EF20UL) != 0) {
        REG16(0x0011EF20UL) = (u16)(REG16(0x0011EF20UL) - 1);
        return;
    }
    if (REG8(0x0011A661UL) != 0) {
        REG16(0x0011EF20UL) = 0x0046;
        return;
    }

    if (st == 0x01) {
        REG8(0x00110CC5UL) = 0x00;
        REG8(0x00110CC2UL) = 0x08;
        module_area_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        module_box4_press(module_slot_byte5());
        module_hoop_pictures();
        REG8(0x00110CA8UL) = 0x00;
        REG16(0x0011EF20UL) = 0x0046;
        return;
    }

    if (st == 0x02) {
        REG8(0x00110CC5UL) = 0x00;
        REG8(0x00110CC2UL) = 0x09;
        module_scale_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        module_hoop_pictures();
        REG8(0x00110CA8UL) = 0x00;
        REG16(0x0011EF20UL) = 0x0046;
        return;
    }

    if (st == 0x03) {
        if (REG8(0x00110C9FUL) != 0) {
            REG16(0x0011EF20UL) = 0x0001;
            return;
        }
        REG8(0x00110CC5UL) = 0x01;
        REG8(0x00110CC2UL) = 0x04;
        REG8(0x00110C9CUL) = 0x01;
        REG8(0x00110C98UL) = 0x00;
        REG8(0x00110C9BUL) = 0x00;
        REG8(0x00110CA8UL) = 0x00;
        REG16(0x0011EF20UL) = 0x0046;
        return;
    }

    if (st == 0x04) {
        module_size_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        REG8(0x00110CC5UL) = 0x00;
        REG8(0x00110CC2UL) = 0x08;
        module_hoop_pictures();
        REG8(0x00110C8EUL) |= 0x10;
        REG8(0x00110CA8UL) = 0x00;
        REG16(0x0011EF20UL) = 0x0046;
        return;
    }

    if (st == 0x05) {
        module_size_labels((short)REG16(0x0011EF30UL),
                           (short)REG16(0x0011EF32UL));
        REG8(0x00110CC3UL) = 0x01;
        REG8(0x00110CC5UL) = 0x01;
        label_colours_picture();
        if (REG16(0x0011EF34UL) != 0) {
            label_minutes((short)REG16(0x0011EF34UL));
        }
        REG8(0x00110CA8UL) = 0x00;
        REG16(0x0011EF20UL) = 0x0046;
        REG8(0x00110CC9UL) = 0x01;
        REG8(0x00110CC2UL) = 0x04;
        module_box6_press(REG8(0x00110CC7UL));
        module_arrow_back_2(0x01);
        module_arrow_fwd_3(0x01);
        return;
    }

    if (st == 0x06) {
        REG8(0x00110CC5UL) = 0x00;
        module_area_restore();
        module_sew_run();
        REG8(0x000FFFF7UL) = (u8)(REG8(0x00110CD1UL) == 0x01 ? 0x01 : 0x00);
        REG8(0x00110CC2UL) = 0x07;
        REG8(0x00110CA8UL) = 0x00;
        REG16(0x0011EF20UL) = 0x0046;
        return;
    }

    if (st != 0x2D) return;

    REG8(0x00110CC5UL) = 0x01;
    REG8(0x00110CC2UL) = 0x05;
    module_size_labels((short)REG16(0x0011EF30UL),
                       (short)REG16(0x0011EF32UL));
    if (REG16(0x0011EF34UL) != 0) {
        label_minutes((short)REG16(0x0011EF34UL));
    }
    REG8(0x00110CC3UL) = 0x00;
    REG8(0x00110CA8UL) = 0x00;
    REG16(0x0011EF20UL) = 0x0046;
    REG8(0xFFFEC4UL) |= 0x20;
    module_arrow_fwd_2(0x01);
    module_arrow_back_1(0x01);
    module_colour_bitmap(REG8(0x00110CBDUL));
}

/* H'231280. The module told to stop, with a wait on either side.
 *
 * Both waits turn the boot ROM's host service over rather than returning,
 * so neither has a timeout: the first wants the whole of module_link_quiet,
 * the second only the H'21 half and the two receive bytes. Between them,
 * message H'03 with H'115C4F H'0A goes out, and byte H'03 of the H'12 byte
 * record raises H'110CCC when it is H'01. */
static void module_stop_send(void)
{
    while (module_link_quiet() == 0) rom_host_service();

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x0A;
    link_send_start();

    if (REG8(PAT_B(0x03)) == 0x01) REG8(0x00110CCCUL) = 0x01;

    for (;;) {
        if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
            break;
        }
        rom_host_service();
    }
}

/* H'23131C. The sew itself: six states of H'0FFFF8, run round and round in
 * the one call until the counter reaches five, and then put down.
 *
 * Nothing about it returns to the caller in the middle, so there is no
 * state to carry: the two counters are locals -- E4, which counts passes up
 * to H'1770 and drives the progress bar, and R4L, which is the percentage.
 *
 *   H'00  the screen set to H'07 and module_hoop_check turned over on
 *         H'0FFFF8 itself, so the check's own four steps share the counter
 *   H'01  the link waited out, message H'03 with H'115C4B H'01 sent, bit 5
 *         of H'110C8D up and bit 6 of H'110C8B down
 *   H'02  the long one: the bar redrawn at H'0BB8 and blanked at H'1770,
 *         the percentage stepped once for every time bit 5 of H'110C8D
 *         comes back up, and the state left only once the link is quiet --
 *         and if the percentage is already past H'32 it is run up to H'64
 *         first, a label and a bar for every step
 *   H'03  module_stop_send, then module_measure_first
 *   H'04  the percentage worked out from H'0FFFF4 -- a hundred times it
 *         over five, or H'64 flat when it is over five -- and drawn
 *   H'05  one turn of the host service, and the loop ends
 */
void module_sew_run(void)
{
    u16 passes = 0;
    u8 pct = 0;

    do {
        const u8 st = REG8(0x000FFFF8UL);

        if (st == 0x00) {
            REG8(0x00110CC2UL) = 0x07;
            module_hoop_check((u8 *)0x000FFFF8UL);
            rom_host_service();

        } else if (st == 0x01) {
            passes = 0;
            while (module_link_quiet() == 0) rom_host_service();

            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C4BUL) = 0x01;
            link_send_start();
            pct = 0;
            REG8(0x00110C8DUL) |= 0x20;
            REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) & ~0x4000);
            REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);

        } else if (st == 0x02) {
            passes++;
            if (passes == 0x1770) module_progress_bar(0x0000);
            if (passes == 0x0BB8) module_progress_bar((u16)pct);
            if (passes == 0x1770) passes = 0;

            if (REG8(0x00110C8DUL) & 0x20) {
                REG8(0x00110C8DUL) &= (u8)~0x20;
                if (pct < 0x64) pct = (u8)(pct + 1);
                label_percent_left(pct);
            }

            if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
                REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
                if (pct > 0x32) {
                    while (pct <= 0x64) {
                        label_percent_left(pct);
                        module_progress_bar((u16)pct);
                        pct = (u8)(pct + 1);
                    }
                }
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
            rom_host_service();

        } else if (st == 0x03) {
            module_stop_send();
            module_measure_first();
            REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);

        } else if (st == 0x04) {
            if (REG8(0x000FFFF4UL) > 0x05) {
                pct = 0x64;
            } else {
                pct = (u8)((u16)((u16)(0x0064 * (u16)REG8(0x000FFFF4UL))
                                 / 5u));
            }
            label_percent_left(pct);
            module_progress_bar((u16)pct);
            REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);

        } else if (st == 0x05) {
            rom_host_service();
        }
    } while (REG8(0x000FFFF8UL) < 0x05);

    REG8(0x000FFFF8UL) = 0x00;
}

/* H'232328. What happens before a pattern is sewn, and it is two state
 * machines sharing one counter at H'110CB8, picked apart by H'110CC2.
 *
 * With H'110CC2 H'07 there are three steps: step one wants bits 6 and 4 of
 * H'110C91 both up and gives the whole thing up if they are not, step two
 * flashes the colour strip -- every box painted at count nought, every box
 * emptied at count H'64, round again at H'C8 -- until the second counter
 * H'11EF58 is past five, and step three draws the strip properly and stops.
 *
 * With H'110CC2 H'08 or H'09 there are eight, off a jump table at H'23248A
 * indexed by H'110CB8 minus one: the slot reset and message H'02, the hoop
 * check, message H'04 twice over, the two sizes worked out and the panel
 * put away and drawn, the H'03 that asks for the colours, the centring
 * message behind module_running_gate, and then nought. A counter of nought,
 * or one past eight, falls through and touches nothing.
 *
 * Anything else in H'110CC2 puts both H'110CB8 and H'110CDD down. */
void module_sew_sequence(void)
{
    u8 st;
    u16 i;

    if (REG8(0x00110CC2UL) == 0x07) {
        st = REG8(0x00110CB8UL);

        if (st == 0x01) {
            if (!(REG8(0x00110C91UL) & 0x40) ||
                !(REG8(0x00110C91UL) & 0x10)) {
                REG8(0x00110CB8UL) = 0x00;
                REG8(0x00110CDDUL) = 0x00;
                return;
            }
            REG8(0x00110CDDUL) = 0x01;
            REG16(0x0011EF56UL) = 0x0000;
            REG16(0x0011EF58UL) = 0x0000;
            REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
            return;
        }

        if (st == 0x02) {
            const u16 n = REG16(0x0011EF56UL);

            if (n == 0x0000) {
                for (i = 0x0005; i <= 0x0013; i++) hitbox_paint(i, 0x01);
                REG16(0x0011EF56UL) = (u16)(REG16(0x0011EF56UL) + 1);
                REG16(0x0011EF58UL) = (u16)(REG16(0x0011EF58UL) + 1);
            } else if (n == 0x0064) {
                for (i = 0x0005; i <= 0x0013; i++) hitbox_paint(i, 0x00);
                REG16(0x0011EF56UL) = (u16)(REG16(0x0011EF56UL) + 1);
            } else if (n == 0x00C8) {
                REG16(0x0011EF56UL) = 0x0000;
            } else {
                REG16(0x0011EF56UL) = (u16)(n + 1);
            }

            if (REG16(0x0011EF58UL) > 0x0005) {
                REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
            }
            return;
        }

        if (st == 0x03) {
            module_colours_show();
            REG8(0x00110CB8UL) = 0x00;
            REG8(0x00110CDDUL) = 0x00;
        }
        return;
    }

    if (REG8(0x00110CC2UL) < 0x08 || REG8(0x00110CC2UL) > 0x09) {
        REG8(0x00110CB8UL) = 0x00;
        REG8(0x00110CDDUL) = 0x00;
        return;
    }

    st = (u8)(REG8(0x00110CB8UL) - 1);
    if (st > 0x07) return;

    switch (st) {
    case 0x00:
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        stitch_reset_current();
        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x000FFFE1UL) = 0x00;
        REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
        return;

    case 0x01:
        module_hoop_check((u8 *)0x00110CB8UL);
        return;

    case 0x02:
        if (module_link_quiet() == 0) return;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x02;
        link_send_start();
        REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
        return;

    case 0x03:
        if (module_link_quiet() == 0) return;
        REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
        return;

    case 0x04: {
        const u32 pat = (u32)(long)(short)(u16)
            ((u16)REG8(PAT_B(0x00)) << 1);

        /* H'2325C4, H'2325D6. Both divides are unsigned. */
        REG16(0x0011EF56UL) =
            (u16)((u32)REG16(0x00100BEEUL + pat) / 10u);
        REG16(0x0011EF58UL) =
            (u16)((u32)REG16(0x00100C26UL + pat) / 10u);

        if (REG8(0x00110CC2UL) == 0x08) {
            embroidery_panel_save();
            link_delay(0x0064);
            module_area_show(REG16(0x0011EF56UL), REG16(0x0011EF58UL));
            module_box4_press(module_slot_byte5());
        } else if (REG8(0x00110CC2UL) == 0x09) {
            embroidery_panel_save_b();
            link_delay(0x0064);
            module_scale_show(REG16(0x0011EF56UL), REG16(0x0011EF58UL));
        }
        REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
        return;
    }

    case 0x05:
        if (pattern_attr_bit3() != 0) {
            REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
            REG8(0x00110CA9UL) = 0x01;
            return;
        }
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x04;
        link_send_start();
        return;

    case 0x06:
        if (module_running_gate() == 0) return;
        if (module_link_quiet() == 0) return;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C49UL) = 0x09;
        REG8(0x0011EEC4UL) = 0x00;
        link_send_start();
        REG8(0x00110C8EUL) |= 0x10;
        REG8(0x00110CB8UL) = (u8)(REG8(0x00110CB8UL) + 1);
        return;

    default:
        REG8(0x00110CB8UL) = 0x00;
        REG8(0x00110CDDUL) = 0x00;
        return;
    }
}

/* H'22CFA6. The cursor over the design, blinked off the counter at
 * H'11EF3A: colour nought on pass H'64 and colour H'03 on pass H'C8, the
 * counter running from one to H'C9 and then round again. Nothing at all
 * happens while H'110CCA is up or bit 5 of H'110C8E is.
 *
 * Where the cursor goes is the design's own bounding box, which
 * module_colour_track left in the four words at H'115C62, mapped through
 * the two scales at H'115C6A and H'115C6C and the pattern's own size:
 *
 *   H'115C5E = (maxx - minx) * H'115C6A / H'100BEE[pattern]
 *   H'115C60 = (maxy - miny) * H'115C6C / H'100C26[pattern]
 *
 * all in float, and added to the bitmap's own origin plus the box's centre
 * offset -- (maxx + minx - H'110) / 2 + 5 across and
 * (maxy + miny - H'116) / 2 + 3 down. The result is clamped to the bitmap's
 * own rectangle.
 *
 * The H'19 by H'19 square the cursor sits in is kept in the buffer at
 * H'0F2100: when the cursor moves, the old square is put back from there
 * and the new one taken, and when it has not moved neither happens.
 *
 * ONE DIFFERENCE, and it is the original's own bug. The first of those
 * saves -- H'22D19C -- takes its coordinates from R2 and E2, which this
 * routine has not written yet: ER2 was pushed on entry and nothing has
 * touched it since, so what is saved is a square at whatever position the
 * CALLER happened to leave in ER2. The C uses the position it is about to
 * draw at, which is what the save is for, and which is also what the
 * second save at H'22D29A writes over the first with on every pass where
 * the cursor moved. The two part company only on a pass where the cursor
 * did not move, and then only in the contents of H'0F2100.
 * failure_kinds.md has the measurement. */
void module_cursor_blink(void)
{
    const u32 pat = (u32)(long)(short)(u16)((u16)REG8(PAT_B(0x00)) << 1);
    u16 halfw, halfh, x0, y0, cx, cy, edge;

    if (REG8(0x00110CCAUL) != 0) return;
    if (REG8(0x00110C8EUL) & 0x20) return;

    if (REG16(0x0011EF3AUL) != 0x0064 && REG16(0x0011EF3AUL) != 0x00C8) {
        goto tail;
    }

    halfw = (u16)(short)((short)(u16)((u16)REG8(0x000FFFFCUL) << 3) / 2);
    halfh = (u16)(REG8(0x000FFFFDUL) / 2);
    x0 = (u16)(0x0088 - halfw);
    y0 = (u16)(0x008B - halfh);

    x0 = (u16)(x0 + (u16)((short)(u16)((u16)(REG16(0x00115C66UL)
                                             + REG16(0x00115C62UL))
                                       - 0x0110) / 2) + 0x0005);
    y0 = (u16)(y0 + (u16)((short)(u16)((u16)(REG16(0x00115C68UL)
                                             + REG16(0x00115C64UL))
                                       - 0x0116) / 2) + 0x0003);

    REG16(0x00115C5EUL) = (u16)(int)
        ((float)(u32)(u16)(REG16(0x00115C66UL) - REG16(0x00115C62UL))
         * (float)(u32)REG16(0x00115C6AUL)
         / (float)(u32)REG16(0x00100BEEUL + pat));
    REG16(0x00115C60UL) = (u16)(int)
        ((float)(u32)(u16)(REG16(0x00115C68UL) - REG16(0x00115C64UL))
         * (float)(u32)REG16(0x00115C6CUL)
         / (float)(u32)REG16(0x00100C26UL + pat));

    cx = (u16)(REG16(0x00115C5EUL) + x0);
    cy = (u16)(REG16(0x00115C60UL) + y0);

    if ((short)cx < (short)x0) cx = x0;
    edge = (u16)((u16)(halfw << 1) + x0);
    if ((short)edge < (short)cx) cx = edge;
    if ((short)cy < (short)y0) cy = y0;
    edge = (u16)((u16)(halfh << 1) + y0);
    if ((short)edge < (short)cy) cy = edge;

    /* H'22D19C, with the position the original reads out of ER2. */
    region_copy((u16)(cx - 0x0C), (u16)(cy - 0x0C),
                (u16)(cx + 0x0C), (u16)(cy + 0x0C), (u16)(cy - 0x0C),
                LCD_FRAME_A, 0x000F2100UL);

    if (REG16(0x0011EF2CUL) != cx || REG16(0x0011EF2EUL) != cy) {
        if (REG16(0x0011EF2CUL) != 0 && REG16(0x0011EF2EUL) != 0) {
            region_copy((u16)(REG16(0x0011EF2CUL) - 0x0C),
                        (u16)(REG16(0x0011EF2EUL) - 0x0C),
                        (u16)(REG16(0x0011EF2CUL) + 0x0C),
                        (u16)(REG16(0x0011EF2EUL) + 0x0C),
                        (u16)(REG16(0x0011EF2EUL) - 0x0C),
                        0x000F2100UL, LCD_FRAME_A);
        }
        region_copy((u16)(cx - 0x0C), (u16)(cy - 0x0C),
                    (u16)(cx + 0x0C), (u16)(cy + 0x0C), (u16)(cy - 0x0C),
                    LCD_FRAME_A, 0x000F2100UL);
    }

    /* H'22D2DE. Both ways in come here, the shortcut included. */
    if (REG16(0x0011EF3AUL) == 0x0064) {
        draw_line((u16)(cx - 0x0C), cy, (u16)(cx + 0x0C), cy,
                  LCD_FRAME_A, 0x00);
        draw_line(cx, (u16)(cy - 0x0C), cx, (u16)(cy + 0x0C),
                  LCD_FRAME_A, 0x00);
    }
    if (REG16(0x0011EF3AUL) == 0x00C8) {
        draw_line((u16)(cx - 0x0C), cy, (u16)(cx + 0x0C), cy,
                  LCD_FRAME_A, 0x03);
        draw_line(cx, (u16)(cy - 0x0C), cx, (u16)(cy + 0x0C),
                  LCD_FRAME_A, 0x03);
    }
    REG16(0x0011EF2CUL) = cx;
    REG16(0x0011EF2EUL) = cy;

tail:
    if (REG8(0x00110CCBUL) != 0 &&
        REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x01;
        REG8(0x00110CCBUL) = 0x00;
        link_send_start();
    }

    {
        u16 n = REG16(0x0011EF3AUL);

        if ((short)n > (short)0x00C8) {
            REG16(0x0011EF3AUL) = 0x0000;
            n = 0x0000;
        }
        REG16(0x0011EF3AUL) = (u16)(n + 1);
    }
}

/* H'22D9A8. The design fetched from the module, seven steps of H'110C9F.
 *
 * Nothing happens at all while bit 3 of the pattern's attribute byte is up:
 * the step counter goes straight back to nought. Otherwise six messages go
 * out in turn -- H'01, H'03 with H'115C4F H'04, H'04 with H'11EEC4 H'02,
 * H'04 with H'11EEC4 H'01, H'02, and H'03 with H'115C4E H'01 -- and step
 * seven is the sanity check: a width over H'060E or a height over H'07D0
 * in the pattern's own two words is thrown away as nought.
 *
 * Step one clears those two words and the third at H'100BB6 before it asks,
 * and step two gives up quietly when bit 3 of H'110C8D is up, having
 * already raised the counter -- so the H'03 is skipped and the sequence
 * carries on regardless.
 *
 * The gates alternate: steps one and four ask module_link_quiet's six
 * tests, steps two and three three of them, and steps five, six and seven
 * ask all six in the other order. */
void module_fetch_sequence(void)
{
    const u32 pat = (u32)(long)(short)(u16)((u16)REG8(PAT_B(0x00)) << 1);
    u8 st;

    if (pattern_attr_bit3() != 0) {
        REG8(0x00110C9FUL) = 0x00;
        return;
    }

    st = REG8(0x00110C9FUL);

    if (st == 0x01) {
        if (module_link_quiet() == 0) return;
        REG8(0x00110C9FUL) = (u8)(REG8(0x00110C9FUL) + 1);
        REG8(0x00110CC9UL) = 0x00;
        REG8(0x000FFFC0UL) = 0x00;
        REG16(0x00100BEEUL + pat) = 0x0000;
        REG16(0x00100C26UL + pat) = 0x0000;
        REG16(0x00100BB6UL + pat) = 0x0000;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        return;
    }

    if (st == 0x02) {
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x00110C9FUL) = (u8)(REG8(0x00110C9FUL) + 1);
        if (REG8(0x00110C8DUL) & 0x08) return;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x04;
        link_send_start();
        return;
    }

    if (st == 0x03) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x00110C9FUL) = (u8)(REG8(0x00110C9FUL) + 1);
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x02;
        REG8(0x00110C8EUL) |= 0x02;
        link_send_start();
        return;
    }

    if (st == 0x04) {
        if (module_link_quiet() == 0) return;
        REG8(0x00110C9FUL) = (u8)(REG8(0x00110C9FUL) + 1);
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        REG8(0x00110C8EUL) |= 0x02;
        link_send_start();
        return;
    }

    if (st == 0x05) {
        if (module_link_quiet() == 0) return;
        REG8(0x00110CC1UL) = REG8(0x000FBE0CUL + (u32)REG8(PAT_B(0x00)));
        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x00110C9FUL) = (u8)(REG8(0x00110C9FUL) + 1);
        return;
    }

    if (st == 0x06) {
        if (module_link_quiet() == 0) return;
        REG8(0x00110CC9UL) = 0x00;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x01;
        link_send_start();
        REG8(0x00110C9FUL) = (u8)(REG8(0x00110C9FUL) + 1);
        return;
    }

    if (st != 0x07) return;
    if (module_link_quiet() == 0) return;

    if (REG16(0x00100BEEUL + pat) > 0x060E) REG16(0x00100BEEUL + pat) = 0x0000;
    if (REG16(0x00100C26UL + pat) > 0x07D0) REG16(0x00100C26UL + pat) = 0x0000;
    REG8(0x00110C9FUL) = 0x00;
}

/* H'22E510. The same bitmap as module_colour_bitmap, drawn differently and
 * measured as it goes.
 *
 * Three things it does that its sibling does not: it writes the colour's
 * number -- one more than the index -- across the top first; it asks what
 * is already at each pixel before it draws, so a pixel that is empty takes
 * colour H'02 and a pixel that is not takes colour H'00, except for the
 * first two colours, which take H'02 either way; and it keeps the bounding
 * box of everything it has drawn in the four words at H'115C62, which index
 * nought resets to the centre so the box accumulates across the colours.
 *
 * The geometry is its sibling's: H'88 less half the width in pixels, H'8B
 * less half the height, and an offset past H'FFFF raises bit H'2000 of
 * H'110C8A and skips the byte. */
void module_colour_track(u8 index)
{
    const u16 w  = (u16)REG8(0x000FFFFCUL);
    const u16 h  = (u16)REG8(0x000FFFFDUL);
    const u16 vx = (u16)((short)(u16)((u16)w << 3) / (short)2);
    const u16 vy = (u16)(h / 2);
    const u32 base = (u32)w * (u32)h * (u32)index;
    char buf[4];
    u16 x0, y0, row, col;

    int_to_decimal((short)(u16)((u16)index + 1), buf);
    buf[2] = '\0';
    text_top_CB(buf);

    x0 = (u16)(0x0088 - vx);
    y0 = (u16)(0x008B - vy);

    if (index == 0x00) {
        REG16(0x00115C62UL) = 0x0088;
        REG16(0x00115C64UL) = 0x008B;
        REG16(0x00115C66UL) = 0x0088;
        REG16(0x00115C68UL) = 0x008B;
    }

    for (row = 0; row < h; row++) {
        u16 xbit = 0;

        for (col = 0; col < w; col++) {
            const u32 off = base + (u32)w * (u32)row + (u32)col;
            u8 bits, mask;
            u16 k;

            if (off > 0x0000FFFFUL) {
                REG16(0x00110C8AUL) |= 0x2000;
                continue;
            }

            bits = REG8(0x00100C87UL + off);
            mask = 0x80;
            for (k = 0; k < 8; k++) {
                if ((u8)(mask & bits) == mask) {
                    const u16 x = (u16)(x0 + xbit);
                    const u16 y = (u16)(y0 + row);

                    if (read_pixel(x, y, LCD_FRAME_A) == 0) {
                        plot_pixel(x, y, LCD_FRAME_A, 0x02);
                    } else if (index > 0x01) {
                        plot_pixel(x, y, LCD_FRAME_A, 0x00);
                    } else {
                        plot_pixel(x, y, LCD_FRAME_A, 0x02);
                    }

                    if (x < REG16(0x00115C62UL)) REG16(0x00115C62UL) = x;
                    if (y < REG16(0x00115C64UL)) REG16(0x00115C64UL) = y;
                    if (x > REG16(0x00115C66UL)) REG16(0x00115C66UL) = x;
                    if (y > REG16(0x00115C68UL)) REG16(0x00115C68UL) = y;
                }
                mask = (u8)(mask >> 1);
                xbit++;
            }
        }
    }
}

/* H'22DF78. The colour preview built up, five steps of H'110CAF -- H'01 to
 * H'04 and then H'14, which is a way in of its own rather than a fifth
 * step.
 *
 * Step one arms a one-pass countdown at H'11EF42 and puts the colour index
 * H'11EF44 down. Step two blinks the box and counts the countdown out. Step
 * three blanks the picture area, swaps bit 3 of H'110C8E for bit 2 and asks
 * the module for the colours. Step four is the loop: bit 2 up means draw
 * the next colour and raise the index, bit 3 up means the module has more
 * to say and the step is left alone, and the step ends when the index has
 * caught up with H'110CC1 -- the colour count. Then the whole area is dotted
 * out in colour nought, every other pixel on alternate rows, put away in
 * the buffer at H'0ED600, and the current colour drawn over it.
 *
 * Step H'14 is the other way round: the picture fetched back out of H'0ED600
 * and the current colour drawn on it, with nothing asked of the module. */
void module_colours_sequence(void)
{
    const u8 st = REG8(0x00110CAFUL);
    char buf[4];

    if (st == 0x01) {
        REG16(0x0011EF42UL) = 0x0001;
        REG8(0x0011EF44UL) = 0x00;
        REG8(0x00110CAFUL) = (u8)(REG8(0x00110CAFUL) + 1);
        return;
    }

    if (st == 0x02) {
        module_panel_blink(0x01);
        REG16(0x0011EF42UL) = (u16)(REG16(0x0011EF42UL) - 1);
        if (REG16(0x0011EF42UL) == 0) {
            REG8(0x00110CAFUL) = (u8)(REG8(0x00110CAFUL) + 1);
        }
        return;
    }

    if (st == 0x03) {
        module_panel_blink(0x01);
        if (module_link_quiet() == 0) return;

        draw_rect(0x0026, 0x002C, 0x00EA, 0x00EA, LCD_FRAME_A, 0x00, 0x01);
        REG8(0x00110C8EUL) |= 0x08;
        REG8(0x00110C8EUL) &= (u8)~0x04;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4DUL) = 0x02;
        link_send_start();
        REG8(0x00110CAFUL) = (u8)(REG8(0x00110CAFUL) + 1);
        return;
    }

    if (st == 0x04) {
        u16 y, x;

        module_panel_blink(0x01);

        if (REG8(0x00110C8EUL) & 0x04) {
            module_fixed_box(0x01);
            module_colour_track(REG8(0x0011EF44UL));
            REG8(0x0011EF44UL) = (u8)(REG8(0x0011EF44UL) + 1);
            REG8(0x00110C8EUL) &= (u8)~0x04;
        }

        if (REG8(0x00110C8EUL) & 0x08) return;

        if (REG8(0x0011EF44UL) < REG8(0x00110CC1UL)) {
            REG8(0x00110C8EUL) |= 0x04;
            return;
        }

        /* H'22E0F2. Every other pixel on alternate rows, which is what
         * greys the picture out rather than clearing it. */
        {
            u8 odd = 0x00;

            for (y = 0x0030; (short)y < (short)0x00E6; y++) {
                odd = (u8)(odd == 0x01 ? 0x00 : 0x01);
                for (x = 0x002A; (short)x < (short)0x00E6; x += 2) {
                    plot_pixel((u16)(x + odd), y, LCD_FRAME_A, 0x00);
                }
            }
        }

        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    LCD_FRAME_A, 0x000ED600UL);

        int_to_decimal(0x0001, buf);
        buf[2] = '\0';
        text_top_CB(buf);

        module_colour_bitmap(REG8(0x00110CBDUL));
        module_panel_blink(0x00);
        REG8(0x00110CAFUL) = 0x00;
        return;
    }

    if (st != 0x14) return;

    region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                0x000ED600UL, LCD_FRAME_A);
    module_colour_bitmap(REG8(0x00110CBDUL));
    REG8(0x00110CAFUL) = 0x00;
}

/* H'22FAB0. The three arrows that are not the page-on one put out, and the
 * page-on one lit. */
static void module_pick_arrows(void)
{
    module_list_arrow_back(0x00);
    module_list_arrow_on(0x00);
    module_page_arrow_back(0x00);
    module_page_arrow_on(0x01);
}

/* H'22FC38. The thumbnail grid drawn: three rows of five from H'110CE2,
 * which is put down first, with a gap of H'1E before the drawing starts. */
static void module_thumbs_draw(void)
{
    REG8(0x00110CE2UL) = 0x00;
    link_delay(0x001E);
    module_thumb_row_draw(0x00, (u16)REG8(0x00110CE2UL), 0x05);
    module_thumb_row_draw(0x01, (u16)(REG8(0x00110CE2UL) + 0x0005), 0x05);
    module_thumb_row_draw(0x02, (u16)(REG8(0x00110CE2UL) + 0x000A), 0x05);
}

/* H'22F892. The picking screen brought up, six steps of H'110CB3.
 *
 * Five messages go out in turn -- H'01, then H'03 with H'115C4F H'08, then
 * H'04 with H'11EEC4 H'01, then H'03 with H'115C4F H'03, then H'04 with
 * H'11EEC4 H'0B -- and the drawing is hung off the last two: step four puts
 * all four arrows out, step five draws the thumbnail grid, and step six
 * puts the counter down, raises H'0FFFC0, lights the page-on arrow and puts
 * the finished rectangle away in the buffer at H'0ED600.
 *
 * The gate differs step by step, and none of the six is the whole of
 * module_link_quiet except the first: steps three and five ask the H'21
 * half and the two link bytes, steps two, four and six the H'22 half and
 * the same two. */
void module_pick_sequence(void)
{
    const u8 st = REG8(0x00110CB3UL);

    if (st == 0x01) {
        if (module_link_quiet() == 0) return;
        REG8(0x00110CC4UL) = 0xFF;
        REG8(0x00110CC7UL) = 0x01;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x00110CB3UL) = (u8)(REG8(0x00110CB3UL) + 1);
        return;
    }

    if (st == 0x02) {
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x08;
        link_send_start();
        REG8(0x00110CB3UL) = (u8)(REG8(0x00110CB3UL) + 1);
        return;
    }

    if (st == 0x03) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        REG8(0x00110CB3UL) = (u8)(REG8(0x00110CB3UL) + 1);
        return;
    }

    if (st == 0x04) {
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x03;
        link_send_start();
        REG8(0x00110CB3UL) = (u8)(REG8(0x00110CB3UL) + 1);
        module_list_arrow_back(0x00);
        module_list_arrow_on(0x00);
        module_page_arrow_back(0x00);
        module_page_arrow_on(0x00);
        return;
    }

    if (st == 0x05) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x0B;
        link_send_start();
        REG8(0x00110CB3UL) = (u8)(REG8(0x00110CB3UL) + 1);
        module_thumbs_draw();
        return;
    }

    if (st != 0x06) return;

    if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
    if (REG8(0x0011EEC0UL) != 0) return;
    if (REG8(0x0011EED8UL) != 0) return;

    REG8(0x00110CB3UL) = 0x00;
    REG8(0x000FFFC0UL) = 0x01;
    module_pick_arrows();
    region_copy(0x002F, 0x009E, 0x00EA, 0x00C1, 0x009E,
                LCD_FRAME_A, 0x000ED600UL);
}

/* H'22F36A. The picking grid's page copied into the drawing buffer:
 * H'0D14 bytes to H'0E0100, from H'0FC29E, or from H'2DC6 further on when
 * H'110CC0 says the page is the far colour.
 *
 * The length is a constant and the test above it -- H'0D14 against H'16F8,
 * with bit 5 of H'110C8B raised when it is the bigger -- can never fire.
 * Transcribed as it stands; the original carries the arm too. */
static void module_pick_page_copy(void)
{
    u16 len = 0x0D14;
    u32 i;

    if (len > 0x16F8) {
        len = 0x16F8;
        REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0020);
    }

    if (REG8(0x00110CC0UL) == 0x1B) {
        for (i = 0; (u32)len > i; i++) {
            REG8(0x000E0100UL + i) = REG8(0x000FC29EUL + 0x2DC6UL + i);
        }
    } else {
        for (i = 0; (u32)len > i; i++) {
            REG8(0x000E0100UL + i) = REG8(0x000FC29EUL + i);
        }
    }
}

/* H'22D4C8. An arrow blinked off the counter at H'11EF40: lit for the
 * first nine passes after nought, dim from the tenth, and the counter put
 * back once it is past H'14. H'03 is box ten's arrow, H'04 box eleven's,
 * H'06 the page-on arrow -- and H'01 is not a blink at all, it lights both
 * of the first two and leaves the counter where the increment put it. */
void module_arrow_blink(u8 which)
{
    const u16 n = (u16)(REG16(0x0011EF40UL) + 1);

    REG16(0x0011EF40UL) = n;

    if (which == 0x03) {
        if (n != 0 && REG16(0x0011EF40UL) < 0x000A) {
            module_arrow_10(0x01);
        } else {
            module_arrow_10(0x00);
            if (REG16(0x0011EF40UL) > 0x0014) REG16(0x0011EF40UL) = 0x0000;
        }
        return;
    }

    if (which == 0x04) {
        if (n != 0 && REG16(0x0011EF40UL) < 0x000A) {
            module_arrow_11(0x01);
        } else {
            module_arrow_11(0x00);
            if (REG16(0x0011EF40UL) > 0x0014) REG16(0x0011EF40UL) = 0x0000;
        }
        return;
    }

    if (which == 0x06) {
        if (n != 0 && REG16(0x0011EF40UL) < 0x000A) {
            module_page_arrow_on(0x01);
        } else {
            module_page_arrow_on(0x00);
            if (REG16(0x0011EF40UL) > 0x0014) REG16(0x0011EF40UL) = 0x0000;
        }
        return;
    }

    if (which == 0x01) {
        module_arrow_11(0x01);
        module_arrow_10(0x01);
    }
}

/* H'22F1EA. The colour change the picking grid needs before it can page,
 * four steps of H'110CBB.
 *
 * module_page_back and module_page_on raise H'110CBB when a colour
 * boundary falls inside the step they were asked to take: the page does not
 * move, and this sequence tells the module about the colour first and then
 * moves it. H'110CC0 is H'1B for the far colour and anything else for the
 * near one, and it picks the message byte, the arrow to blink and which of
 * the two paging routines finishes the job.
 *
 * H'110CBB may be H'01 or H'02 on the way in -- H'01 runs the grid copy
 * first and falls into H'02 in the same call. Step two asks three of
 * module_link_quiet's six tests; steps three and four ask all six. Every
 * step but the last blinks the arrow whether or not it got anywhere, and a
 * state the dispatch does not know puts H'110CBB down. */
void module_colour_sequence(void)
{
    const u8 st = REG8(0x00110CBBUL);
    const u8 far = (u8)(REG8(0x00110CC0UL) == 0x1B ? 0x01 : 0x00);

    if (st == 0x01) {
        module_pick_page_copy();
        REG8(0x00115C4FUL) = (u8)(far ? 0x0D : 0x0C);
        REG8(0x00110CBBUL) = (u8)(REG8(0x00110CBBUL) + 1);
        goto step2;
    }
    if (st == 0x02) goto step2;

    if (st == 0x03) {
        if (module_link_quiet() != 0) {
            REG8(0x0011EEC3UL) = 0x04;
            REG8(0x0011EEC4UL) = 0x03;
            link_send_start();
            REG8(0x00110CBBUL) = (u8)(REG8(0x00110CBBUL) + 1);
        }
        module_arrow_blink((u8)(REG8(0x00110CC0UL) == 0x1B ? 0x04 : 0x03));
        return;
    }

    if (st == 0x04) {
        if (module_link_quiet() != 0) {
            if (REG8(0x00110CC0UL) == 0x1B) module_page_on();
            else                            module_page_back();
            REG8(0x00110CBBUL) = 0x00;
            return;
        }
        module_arrow_blink((u8)(REG8(0x00110CC0UL) == 0x1B ? 0x04 : 0x03));
        return;
    }

    REG8(0x00110CBBUL) = 0x00;
    return;

step2:
    /* H'22F228. Three tests, and the H'22 half is not among them. */
    if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
        REG8(0x0011EEC0UL) == 0 &&
        REG8(0x0011EED8UL) == 0) {
        REG8(0x0011EEC3UL) = 0x03;
        link_send_start();
        REG8(0x00110CBBUL) = (u8)(REG8(0x00110CBBUL) + 1);
    }
    module_arrow_blink((u8)(REG8(0x00110CC0UL) == 0x1B ? 0x04 : 0x03));
}

/* H'22D642. The way into the service bridge, two steps of H'110CCE.
 *
 * embroidery_service reaches it when the boot ROM's own "confirmed" thunk
 * at H'23C972 answers one. Step nought wants the link quiet and both of
 * H'110CB4 and H'110CBA down; anything else puts the line back and gives
 * up, and H'110CCE goes back to nought with it. With all three clear it
 * falls straight into step one in the same call.
 *
 * Step one sends message H'06 and then waits -- no timeout at all -- for
 * the interrupt to leave H'FD in H'110C96, turning the boot ROM's host
 * service over while it waits. Then the bridge runs. */
void module_bridge_sequence(void)
{
    const u8 st = REG8(0x00110CCEUL);

    if (st != 0x01) {
        if (st != 0x00) return;

        if (module_link_quiet() == 0) { link_line_release(); return; }
        REG8(0x00110CCEUL) = (u8)(REG8(0x00110CCEUL) + 1);

        if (REG8(0x00110CB4UL) != 0) {
            link_line_release();
            REG8(0x00110CCEUL) = 0x00;
            return;
        }
        if (REG8(0x00110CBAUL) != 0) {
            link_line_release();
            REG8(0x00110CCEUL) = 0x00;
            return;
        }
        /* falls through into step one */
    }

    link_delay(0x0064);
    REG8(0x0011EEC3UL) = 0x06;
    REG8(0x00110CB4UL) = 0x00;
    REG8(0x00110C96UL) = 0x00;
    link_send_start();

    while (REG8(0x00110C96UL) != 0xFD) {
        rom_host_service();
    }

    REG8(0x00110CCEUL) = 0x00;
    link_bridge_run();
}

/* H'22D70C. A new design put on the module, eight steps of H'110CB4 off a
 * jump table at H'22D734. A state above H'07 does nothing at all -- the
 * BHI turns back before the table is reached -- and step seven puts the
 * counter down, so the sequence runs once and stops.
 *
 * embroidery_service starts it on bit 3 of H'110C8D and keeps it going
 * while H'110CB4 is up; step five is the one that clears that bit.
 *
 * The record it writes is the H'12 byte one at H'115A4E, not the H'0C byte
 * one at H'1158FE: byte H'03 takes H'02 and byte H'00 takes H'01, and byte
 * H'00 is then the index into the pattern table at H'0FBE0C that step four
 * reads the module's own number out of. */
void module_load_sequence(void)
{
    const u8 st = REG8(0x00110CB4UL);
    const u32 slot18 = 0x00115A4EUL +
        (u32)(long)(short)(u16)(0x12 * (u16)REG8(0x00115C6EUL));

    if (st > 0x07) return;

    switch (st) {
    case 0x00:
        module_buffers_clear();
        REG8(0x00110CCFUL) = 0x01;
        module_go_sewing();
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        return;

    case 0x01:
        if (REG8(0x00110C9CUL) != 0) return;
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        return;

    case 0x02:
        REG8(slot18 + 0x03) = 0x02;
        REG8(slot18 + 0x00) = 0x01;
        REG8(0x00110CA9UL) = 0x01;
        REG8(0x0011EF36UL) = 0x00;
        REG16(0x0011EEB0UL) = 0x0000;
        REG16(0x0011EF2CUL) = 0x0000;
        REG16(0x0011EF2EUL) = 0x0000;
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        return;

    case 0x03:
        if (module_link_quiet() == 0) return;
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        return;

    case 0x04:
        /* H'22D84A. Three of module_link_quiet's six tests, and the H'21
         * half is not among them. */
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        REG8(0x00110CC1UL) = REG8(0x000FBE0CUL + (u32)REG8(slot18));
        stitch_reset_current();
        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        return;

    case 0x05:
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        link_delay(0x0032);
        REG8(0x00110C8DUL) &= (u8)~0x08;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x04;
        link_send_start();
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        return;

    case 0x06:
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        link_delay(0x0032);
        REG8(0x00110CA8UL) = 0x03;
        REG8(0x00110CB4UL) = (u8)(REG8(0x00110CB4UL) + 1);
        return;

    default:
        REG8(0x00110CB4UL) = 0x00;
        return;
    }
}

/* H'228DCA, four times over: one of the link's state bytes as decimal,
 * centred in a cleared box at the right-hand edge. */
/* ADDRESS IS RIGHT. H'228DCA is 232 bytes into the readout at H'228CE2 and
 * the ROM inlines this body there four times over, so nothing calls the
 * address and tools/claimedaddr.py reports it "unreached". The first copy
 * reads H'110C8A at H'228DCA, goes through int_to_decimal at H'228DDA and
 * str_append at H'228DF4, and ends in text_draw with the H'115180 font and
 * mode H'02 pushed at H'228DFA..H'228E0C -- this routine, argument for
 * argument. */
static void module_readout_line(u8 value, u16 y0, u16 y1)
{
    char text[8];
    char tail[2];

    int_to_decimal((short)(u16)value, text);
    tail[0] = '\0';
    (void)str_append(text, tail);
    text_draw(text, 0x00FA, y0, 0x0118, y1, 0x0001, 0x02,
              (const u8 *)0x00115180UL);
}

/* H'228CE2. The service readout: H'110C8A, H'110C8B, H'110C8D and H'110C8E
 * as four decimal numbers down the right-hand edge, H'14 pixels apart.
 *
 * Two ways in. Bits 6 and 7 of H'FFFEDB held together latch H'110CE8 and
 * draw at once, every pass, for as long as they are held. Otherwise the
 * latch has to be up already AND the link has to have something to say:
 * any bit of the word at H'110C8A except bit 8 -- which is bit 0 of
 * H'110C8A, the only one the chain of BTSTs leaves out. Then the word is
 * watched: a change reloads H'11EEBE with H'14 and a pass with no change
 * counts it down, so the numbers stay up for twenty passes after the last
 * one and then stop being redrawn. */
void module_state_readout(void)
{
    if ((REG8(0xFFFEDBUL) & 0x40) && (REG8(0xFFFEDBUL) & 0x80)) {
        REG8(0x00110CE8UL) = 0x01;
    } else {
        const u16 w = REG16(0x00110C8AUL);

        if (REG8(0x00110CE8UL) == 0) return;
        if ((w & 0xFEFF) == 0) return;
        if (REG16(0x0011EEBCUL) != w) {
            REG8(0x0011EEBEUL) = 0x14;
            REG16(0x0011EEBCUL) = w;
        } else if (REG8(0x0011EEBEUL) != 0) {
            REG8(0x0011EEBEUL) = (u8)(REG8(0x0011EEBEUL) - 1);
        }
        if (REG8(0x0011EEBEUL) == 0) return;
    }

    module_readout_line(REG8(0x00110C8AUL), 0x0082, 0x008C);
    module_readout_line(REG8(0x00110C8BUL), 0x0096, 0x00A0);
    module_readout_line(REG8(0x00110C8DUL), 0x00AA, 0x00B4);
    module_readout_line(REG8(0x00110C8EUL), 0x00BE, 0x00C8);
}

/* H'22E37C. The design the module sent, drawn a pixel at a time inside the
 * hoop outline.
 *
 * The bitmap is the one the link leaves in low RAM: H'0FFFFA bytes across,
 * H'0FFFFB rows down, one bit a pixel, the data from H'0FFFFF up.  (That is
 * the same pair tx_blk_sub5 multiplies together and adds five to for its
 * length, so the five bytes H'0FFFFA..H'0FFFFE are the header.)
 *
 * Where it goes is the slot's own position: bytes H'07 and H'08 of the H'0C
 * byte record, each a signed count, scaled by 0.76 and taken off a fixed
 * centre -- H'73 across and H'9E down -- with half the bitmap's own size
 * taken off again so it lands centred.  The y runs the other way, hence the
 * negate.
 *
 * Every bit is plotted, the noughts as well as the ones: a nought is
 * colour 0, which is how the previous design is rubbed out in the same
 * pass.  The row offset is formed in sixteen bits and kept there -- MULXU.W
 * then EXTU.L, which throws the top half away -- so a bitmap big enough to
 * overrun wraps instead, as everywhere else in this ROM. */
void module_design_draw(void)
{
    const u32 slot = (u32)(long)(short)(u16)
        ((u16)(0x000C * (u16)REG8(0x00115C6EUL)));
    u16 halfw, halfh, ox, oy, y, xb, xp;
    short bit;

    /* H'22E400. (bytes across * 8) / 2, signed divide, and the height
     * halved with an unsigned one. */
    halfw = (u16)(short)((short)(u16)((u16)REG8(0x000FFFFAUL) << 3) / 2);
    halfh = (u16)(REG8(0x000FFFFBUL) / 2);

    ox = (u16)((u16)(int)((float)(long)(short)(signed char)
                          REG8(0x00115907UL + slot) * 0.76f)
               - halfw + 0x0073);
    oy = (u16)((u16)(-(int)((float)(long)(short)(signed char)
                            REG8(0x00115908UL + slot) * 0.76f))
               - halfh + 0x009E);

    /* H'22E454. Both bounds are re-read from RAM on every pass round. */
    for (y = 0; (u16)REG8(0x000FFFFBUL) > y; y++) {
        xp = 0;
        for (xb = 0; (u16)REG8(0x000FFFFAUL) > xb; xb++) {
            const u32 at = 0x000FFFFFUL +
                (u32)(u16)((u16)((u16)REG8(0x000FFFFAUL) * y) + xb);
            const u8 byte = REG8(at);
            u8 mask = 0x80;

            for (bit = 0; bit < 8; bit++) {
                plot_pixel((u16)(ox + xp), (u16)(oy + y), LCD_FRAME_A,
                           (u8)((mask & byte) == mask ? 0x03 : 0x00));
                mask = (u8)(mask >> 1);
                xp++;
            }
        }
    }
}

/* The slot's byte H'05, which both of the message services below put the
 * box back from. A slot is H'0C bytes and the index is H'115C6E. */
static u8 module_slot_byte5(void)
{
    return REG8(0x00115903UL +
        (u32)(long)(short)(u16)((u16)(0x000C * (u16)REG8(0x00115C6EUL))));
}

/* H'234452 and H'234634, the two gates.
 *
 * Neither is a plain test.  Each is a four-state nag: the key handler calls
 * it, and a nought back means "not yet, and I have put a message up", at
 * which point the handler raises the gate's latch (H'110CD5 for the first,
 * H'110CD6 for the second) so embroidery_service keeps calling it every
 * pass until it answers.  A one back means the way is clear -- or that the
 * nag has run its course, in which case the box the press came from is put
 * back before the one is returned.
 *
 * With the machine running and nothing in the way, state H'00 runs straight
 * through H'01 and H'02 in the one call: the "message held" byte is set on
 * the way past, so the H'02 arm sees it held, sees the "we have been here"
 * flag still down, and answers one.  That is why the port's plain
 * module_running() passed for as long as it did.  It is only when the gate
 * does NOT clear that the two part company.
 *
 * H'234452 is the lighter of the two: countdown H'11EF5C, flag H'11EF5E,
 * messages H'03 and H'04.  module_running itself -- the 04-or-06 test -- is
 * H'23443C, the ten bytes just above it. */
u8 module_running_gate(void)
{
    const u8 st = REG8(0x00110CBAUL);

    if (st == 0x00) {
        REG8(0x0011EF5EUL) = 0x00;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        message_state_set();
        goto state1;
    }
    if (st == 0x01) goto state1;
    if (st == 0x02) goto state2;
    if (st == 0x03) goto state3;

    if (st == 0x05) goto state5;

    if (st == 0x04) {
        if (module_running() == 0) {
            message_show(0x0003);
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
            goto not_yet;
        }
        if (REG8(0x00110CD8UL) == 0) goto state5;
        message_show(0x0004);
        REG8(0x00110CD8UL) = 0x00;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        goto not_yet;
    }

    if (st != 0x0A) goto not_yet;

    if (REG16(0x0011EF5CUL) != 0) {
        REG16(0x0011EF5CUL) = (u16)(REG16(0x0011EF5CUL) - 1);
        goto not_yet;
    }
    if (REG8(0x0011A661UL) != 0) {
        REG16(0x0011EF5CUL) = 0x0046;
        goto not_yet;
    }
    REG8(0x00110CBAUL) = 0x00;
    REG8(0x00110CD5UL) = 0x00;
    if (REG8(0x00110CC2UL) == 0x04) {
        module_box6_press(REG8(0x00110CC7UL));
    } else if (REG8(0x00110CC2UL) == 0x08) {
        module_box4_press(module_slot_byte5());
    }
    return 0x01;

state1:
    REG16(0x0011EF5CUL) = 0x007D;
    REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
    /* fall through */
state2:
    if (module_running() == 0) goto step_on;
    if (REG8(0x00110CD8UL) != 0) goto step_on;
    if (message_state_held() == 0) goto step_on;
    if (REG8(0x0011EF5EUL) != 0) {
        REG8(0x00110CBAUL) = 0x0A;
        REG16(0x0011EF5CUL) = 0x007D;
        goto not_yet;
    }
    REG8(0x00110CBAUL) = 0x00;
    REG8(0x00110CD5UL) = 0x00;
    return 0x01;
step_on:
    REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
    /* fall through */
state3:
    if (REG16(0x0011EF5CUL) != 0) {
        REG16(0x0011EF5CUL) = (u16)(REG16(0x0011EF5CUL) - 1);
        REG8(0x00110CBAUL) = 0x02;
        goto not_yet;
    }
    if (REG8(0x0011A661UL) != 0) {
        REG16(0x0011EF5CUL) = 0x0046;
        goto not_yet;
    }
    message_state_clear();
    REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
    goto not_yet;

state5:
    if (message_state_held() != 0) REG8(0x00110CBAUL) = 0x01;
    /* fall through */
not_yet:
    REG8(0x0011EF5EUL) = 0x01;
    return 0x00;
}

/* H'234634, the second gate: countdown H'11EF60, flag H'11EF62, latch
 * H'110CD6, and one condition more than H'234452's.  Bit 3 of H'FFFEC1 --
 * a panel bit -- blocks it on top of the running test, and that is the one
 * case that beeps: message H'02 with noise H'06.  Called inline from the
 * key at H'225CD6 as well as from embroidery_service. */
u8 module_ready_gate(void)
{
    const u8 st = REG8(0x00110CBAUL);

    if (st == 0x00) {
        REG8(0x0011EF62UL) = 0x00;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        message_state_set();
        goto state1;
    }
    if (st == 0x01) goto state1;
    if (st == 0x02) goto state2;
    if (st == 0x03) goto state3;

    if (st == 0x05) goto state5;

    if (st == 0x04) {
        if (REG8(0xFFFEC1UL) & 0x08) {
            message_show(0x0002);
            message_beep(0x0006);
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
            goto not_yet;
        }
        if (module_running() == 0) {
            message_show(0x0003);
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
            goto not_yet;
        }
        if (REG8(0x00110CD8UL) == 0) goto state5;
        message_show(0x0004);
        REG8(0x00110CD8UL) = 0x00;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        goto not_yet;
    }

    if (st != 0x0A) goto not_yet;

    if (REG16(0x0011EF60UL) != 0) {
        REG16(0x0011EF60UL) = (u16)(REG16(0x0011EF60UL) - 1);
        goto not_yet;
    }
    if (REG8(0x0011A661UL) != 0) {
        REG16(0x0011EF60UL) = 0x0046;
        goto not_yet;
    }
    REG8(0x00110CBAUL) = 0x00;
    REG8(0x00110CD6UL) = 0x00;
    if (REG8(0x00110CC2UL) == 0x04) {
        module_box6_press(REG8(0x00110CC7UL));
    } else if (REG8(0x00110CC2UL) == 0x08) {
        module_box4_press(module_slot_byte5());
    }
    return 0x01;

state1:
    REG16(0x0011EF60UL) = 0x007D;
    REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
    /* fall through */
state2:
    if (module_running() == 0) goto step_on;
    if (REG8(0xFFFEC1UL) & 0x08) goto step_on;
    if (REG8(0x00110CD8UL) != 0) goto step_on;
    if (message_state_held() == 0) goto step_on;
    if (REG8(0x0011EF62UL) != 0) {
        REG8(0x00110CBAUL) = 0x0A;
        REG16(0x0011EF60UL) = 0x007D;
        goto not_yet;
    }
    REG8(0x00110CBAUL) = 0x00;
    REG8(0x00110CD6UL) = 0x00;
    return 0x01;
step_on:
    REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
    /* fall through */
state3:
    if (REG16(0x0011EF60UL) != 0) {
        REG16(0x0011EF60UL) = (u16)(REG16(0x0011EF60UL) - 1);
        REG8(0x00110CBAUL) = 0x02;
        goto not_yet;
    }
    if (REG8(0x0011A661UL) != 0) {
        REG16(0x0011EF60UL) = 0x0046;
        goto not_yet;
    }
    message_state_clear();
    REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
    goto not_yet;

state5:
    if (message_state_held() != 0) REG8(0x00110CBAUL) = 0x01;
    /* fall through */
not_yet:
    REG8(0x0011EF62UL) = 0x01;
    return 0x00;
}

/* H'234850. Message H'08, the same six steps again with H'11EF64 for the
 * countdown. Every step but the first puts H'110CC9 down.
 *
 * Reached from embroidery_service when bit 5 of H'110C8B is up, and the
 * last step clears that bit -- through the WORD at H'110C8A, as H'234994
 * does -- and sends a H'07. Step four does NOT reload the countdown with
 * H'7D, which the other three services do. */
void module_stop_message(void)
{
    const u8 st = REG8(0x00110CBAUL);

    if (st == 0x00) {
        message_state_clear();
        REG16(0x0011EF64UL) = 0x0046;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        REG8(0x00110CC9UL) = 0x00;
        return;
    }

    REG8(0x00110CC9UL) = 0x00;

    if (st == 0x01) {
        if (REG16(0x0011EF64UL) != 0) {
            REG16(0x0011EF64UL) = (u16)(REG16(0x0011EF64UL) - 1);
            return;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF64UL) = 0x0046;
            return;
        }
        REG16(0x0011EF64UL) = 0x007D;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st == 0x02) {
        message_show(0x0008);
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st == 0x03) {
        if (message_state_held() != 0) {
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        }
        return;
    }

    if (st == 0x04) {
        if (REG16(0x0011EF64UL) != 0) {
            REG16(0x0011EF64UL) = (u16)(REG16(0x0011EF64UL) - 1);
            return;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF64UL) = 0x0046;
            return;
        }
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st != 0x05) return;

    if (REG8(0x0011EEC0UL) != 0) return;
    if (REG8(0x0011EED8UL) != 0) return;

    message_state_clear();
    REG8(0x00110CBAUL) = 0x00;
    REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) & ~0x0020);
    REG8(0x0011EEC3UL) = 0x07;
    link_send_start();

    if (REG8(0x00110CC2UL) == 0x04) {
        module_box6_press(REG8(0x00110CC7UL));
    } else if (REG8(0x00110CC2UL) == 0x08) {
        module_box4_press(module_slot_byte5());
    }
}

/* H'2349EC. Message H'05, the fourth of the four, with a countdown of
 * THREE passes rather than H'46 and a beep when the message goes up.
 *
 * This is the one embroidery_service reaches while H'110CDB -- the link's
 * owner latch -- is up, and the gate is three deep: H'11EF37 down, or bit
 * 2 of H'FFFEC1 down, puts the latch down and does nothing, and H'110CB2 up
 * holds everything. The last step clears the latch and H'11EF37 with it,
 * and arms H'110CDE when the slot is the second kind and the module has not
 * answered. */
void module_owner_message(void)
{
    const u8 st = REG8(0x00110CBAUL);

    if (st == 0x00) {
        if (REG8(0x0011EF37UL) == 0) {
            REG8(0x00110CDBUL) = 0x00;
            return;
        }
        if (!(REG8(0xFFFEC1UL) & 0x04)) {
            REG8(0x00110CDBUL) = 0x00;
            return;
        }
        if (REG8(0x00110CB2UL) != 0) return;

        message_state_clear();
        REG16(0x0011EF66UL) = 0x0003;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        REG8(0x00110CC9UL) = 0x00;
        return;
    }

    REG8(0x00110CC9UL) = 0x00;

    if (st == 0x01) {
        if (REG16(0x0011EF66UL) != 0) {
            REG16(0x0011EF66UL) = (u16)(REG16(0x0011EF66UL) - 1);
            return;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF66UL) = 0x0003;
            return;
        }
        REG16(0x0011EF66UL) = 0x0003;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st == 0x02) {
        message_show(0x0005);
        message_beep(0x0003);
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st == 0x03) {
        if (message_state_held() != 0) {
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        }
        return;
    }

    if (st == 0x04) {
        if (REG16(0x0011EF66UL) != 0) {
            REG16(0x0011EF66UL) = (u16)(REG16(0x0011EF66UL) - 1);
            return;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF66UL) = 0x0003;
            return;
        }
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st != 0x05) return;

    message_state_clear();
    REG8(0x00110CBAUL) = 0x00;
    REG8(0x00110CDBUL) = 0x00;
    REG8(0x0011EF37UL) = 0x00;

    if (REG8(0x00110CD1UL) == 0x01 && !(REG8(0x00110C8FUL) & 0x01)) {
        REG8(0x00110CDEUL) = 0x01;
    }

    if (REG8(0x00110CC2UL) == 0x04) {
        module_box6_press(REG8(0x00110CC7UL));
    } else if (REG8(0x00110CC2UL) == 0x08) {
        module_box4_press(module_slot_byte5());
    }
}

/* H'234BC2. Message H'09 put up and taken down again, over six steps of
 * H'110CBA with a countdown in H'11EF68.
 *
 * H'110CBA is the link's refused-owner byte, and this is what a refusal
 * looks like to the operator: the message state is cleared, H'110CDA is
 * raised so embroidery_service keeps coming back, and H'46 passes go by
 * before the message is put up. H'11A661 -- a screen waiting to be laid
 * out -- restarts the countdown rather than letting it finish. Taking the
 * message down puts the state box back: box six on state H'04, box four on
 * state H'08. */
void module_busy_message(void)
{
    const u8 st = REG8(0x00110CBAUL);

    if (st <= 0x01) {
        message_state_clear();
        REG8(0x00110CDAUL) = 0x01;
        REG16(0x0011EF68UL) = 0x0046;
        REG8(0x00110CBAUL) = 0x02;
        REG8(0x00110CC9UL) = 0x00;
        return;
    }

    if (st == 0x02) {
        if (REG16(0x0011EF68UL) != 0) {
            REG16(0x0011EF68UL) = (u16)(REG16(0x0011EF68UL) - 1);
            return;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF68UL) = 0x0046;
            return;
        }
        REG16(0x0011EF68UL) = 0x007D;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st == 0x03) {
        message_show(0x0009);
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        return;
    }

    if (st == 0x04) {
        if (message_state_held() != 0) {
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        }
        return;
    }

    if (st != 0x05) return;

    if (REG16(0x0011EF68UL) != 0) {
        REG16(0x0011EF68UL) = (u16)(REG16(0x0011EF68UL) - 1);
        return;
    }
    if (REG8(0x0011A661UL) != 0) {
        REG16(0x0011EF68UL) = 0x0046;
        return;
    }

    message_state_clear();
    REG8(0x00110CBAUL) = 0x00;
    REG8(0x00110CDAUL) = 0x00;

    if (REG8(0x00110CC2UL) == 0x04) {
        module_box6_press(REG8(0x00110CC7UL));
    } else if (REG8(0x00110CC2UL) == 0x08) {
        module_box4_press(module_slot_byte5());
    }
}

/* H'234E36. Message H'07, the same six steps over again with H'11EF6C for
 * the countdown and H'110CD9 for the request.
 *
 * Nothing happens at all unless H'110CCF is up, and the answer says whether
 * anything did -- nought when H'110CCF is down, one otherwise. The step
 * numbering is one lower than H'234BC2's: it starts at nought rather than
 * folding nought and one together. */
u8 module_lid_message(void)
{
    if (REG8(0x00110CCFUL) == 0) return 0x00;

    switch (REG8(0x00110CBAUL)) {
    case 0x00:
        message_state_clear();
        REG8(0x00110CD9UL) = 0x01;
        REG16(0x0011EF6CUL) = 0x0046;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        break;

    case 0x01:
        if (REG16(0x0011EF6CUL) != 0) {
            REG16(0x0011EF6CUL) = (u16)(REG16(0x0011EF6CUL) - 1);
            break;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF6CUL) = 0x0046;
            break;
        }
        REG16(0x0011EF6CUL) = 0x007D;
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        break;

    case 0x02:
        message_show(0x0007);
        REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        break;

    case 0x03:
        if (message_state_held() != 0) {
            REG8(0x00110CBAUL) = (u8)(REG8(0x00110CBAUL) + 1);
        }
        break;

    case 0x04:
        if (REG16(0x0011EF6CUL) != 0) {
            REG16(0x0011EF6CUL) = (u16)(REG16(0x0011EF6CUL) - 1);
            break;
        }
        if (REG8(0x0011A661UL) != 0) {
            REG16(0x0011EF6CUL) = 0x0046;
            break;
        }
        message_state_clear();
        REG8(0x00110CBAUL) = 0x00;
        REG8(0x00110CD9UL) = 0x00;
        if (REG8(0x00110CC2UL) == 0x04) {
            module_box6_press(REG8(0x00110CC7UL));
        } else if (REG8(0x00110CC2UL) == 0x08) {
            module_box4_press(module_slot_byte5());
        }
        break;

    default:
        break;
    }
    return 0x01;
}

/* H'22D478. The box blinked while bit 5 of H'110C8E is up, and put back
 * once it is down. H'11EF3E remembers that it was blinking, so the box is
 * only redrawn on the edge; H'110CE0 is the request and goes down with it. */
void module_blink_service(void)
{
    if (REG8(0x00110CE0UL) == 0) return;

    if (REG8(0x00110C8EUL) & 0x20) {
        module_panel_blink(0x01);
        REG8(0x0011EF3EUL) = 0x01;
        return;
    }

    if (REG8(0x0011EF3EUL) != 0) {
        module_panel_blink(0x00);
        REG8(0xFFFEC4UL) &= (u8)~0x20;
    }
    REG8(0x0011EF3EUL) = 0x00;
    REG8(0x00110CE0UL) = 0x00;
}

/* H'22B584. The link torn down: the timer stopped, the two receive flags
 * cleared, the transmitter stopped and the line handed back, bit 6 of
 * H'110C8B raised and the two send bits cleared, the twelve bytes at
 * H'115C46 wiped and the three low bits of H'FFFF71 with them. Unless the
 * message number is already H'09, a H'07 goes out on the way.
 *
 * H'22B574 -- link_send_stop -- is the four instructions above it, and this
 * calls that. */
void link_shut_down(void)
{
    REG8(0xFFFF60UL) &= (u8)~0x02;
    REG16(0xFFFF72UL) = 0x0000;
    REG8(0x0011EED8UL) = 0x00;
    REG8(0x0011EEC0UL) = 0x00;
    link_send_stop();

    /* H'22B5A0 reads the WORD at H'110C8A, sets bit 6 of its low half and
     * writes the word back. */
    REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) | 0x0040);

    REG8(0x00110C8EUL) &= (u8)~0x01;
    REG8(0x00110C8EUL) &= (u8)~0x02;
    REG8(0x00110C93UL) = 0x00;
    REG8(0x00110C94UL) = 0x00;
    link_clear_11A612();
    REG8(0xFFFF71UL) = (u8)(REG8(0xFFFF71UL) & 0xF8);

    if (REG8(0x0011EEC3UL) != 0x09) {
        REG8(0x0011EEC3UL) = 0x07;
        link_send_start();
    }
}

/* H'2370D0. The two arrows put back and what they stood over rubbed out,
 * when H'110C8D says one of them has been pressed.
 *
 * Which pair of arrows depends on the state: H'04 is the colour list, where
 * the back arrow also writes the colour's number along the top, and H'05 is
 * the page pair with nothing written. The bits are cleared as they are
 * taken. */
void module_arrows_service(void)
{
    char shown[4];

    if (REG8(0x00110CC2UL) == 0x04) {
        if (REG8(0x00110C8DUL) & 0x80) {
            module_arrow_back_2(0x00);
            int_to_decimal((short)(u16)((u16)REG8(0x00110CBDUL) + 1), shown);
            shown[2] = 0x00;
            if (REG8(0x00110CC3UL) != 0) text_top_CB(shown);
            REG8(0x00110C8DUL) &= (u8)~0x80;
        }
        if (REG8(0x00110C8DUL) & 0x40) {
            module_arrow_fwd_3(0x00);
            module_colours_dither();
            REG8(0x00110C8DUL) &= (u8)~0x40;
        }
        return;
    }

    if (REG8(0x00110CC2UL) != 0x05) return;

    if (REG8(0x00110C8DUL) & 0x80) {
        module_arrow_back_1(0x00);
        REG8(0x00110C8DUL) &= (u8)~0x80;
    }
    if (REG8(0x00110C8DUL) & 0x40) {
        module_arrow_fwd_2(0x00);
        REG8(0x00110C8DUL) &= (u8)~0x40;
    }
}

/* H'236C82. The stitch count reported to the module: message H'0D sub-code
 * 2 with the long at H'110D12 copied into H'100C7A for the sender, and then
 * the counter put back to nought.
 *
 * Eight things have to be true first -- the link quiet in both directions,
 * H'110CB0 and H'110CA8 down, at least five stitches counted, state H'04,
 * the machine running or stopping, nothing on H'FFFEC6 and the module's own
 * state at H'0A -- and H'110CE0 is left up so the blink above runs. */
void module_count_report(void)
{
    if (module_link_quiet() == 0) return;
    if (REG8(0x00110CB0UL) != 0) return;
    if (REG8(0x00110CA8UL) != 0) return;
    if (REG32(0x00110D12UL) < 0x00000005UL) return;
    if (REG8(0x00110CC2UL) != 0x04) return;
    if (REG8(0xFFFEC0UL) != 0x04 && REG8(0xFFFEC0UL) != 0x06) return;
    if (REG8(0xFFFEC6UL) != 0) return;
    if (REG8(0x00110C98UL) != 0x0A) return;

    REG8(0xFFFEC4UL) |= 0x20;
    REG32(0x00100C7AUL) = REG32(0x00110D12UL);
    REG8(0x0011EEC3UL) = 0x0D;
    REG8(0x0011EEC4UL) = 0x02;
    link_send_start();
    REG32(0x00110D12UL) = 0x00000000UL;
    REG8(0x00110CE0UL) = 0x01;
}

/* H'2316A8. The colour pair blinked while the state is H'07.
 *
 * H'11EF50 counts to H'C8 and round again, lighting box three at H'64 and
 * putting it back at H'C8. H'11EF52 is the step: nought is the blink, one
 * stops it and two holds it stopped, and it goes back to nought when the
 * two bits of H'110C91 and bit 6 of H'110C8A stop saying "hold".
 *
 * Any state but H'07 puts both of them down and does nothing else. */
void module_colour_blink(void)
{
    u16 n;

    if (REG8(0x00110CC2UL) != 0x07) {
        REG8(0x0011EF52UL) = 0x00;
        REG16(0x0011EF50UL) = 0x0000;
        return;
    }

    if (REG8(0x0011EF52UL) == 0x00) {
        if ((REG8(0x00110C91UL) & 0x40) && (REG8(0x00110C91UL) & 0x10) &&
            !(REG8(0x00110C8AUL) & 0x40)) {
            REG8(0x0011EF52UL) = (u8)(REG8(0x0011EF52UL) + 1);
            return;
        }

        if (REG16(0x0011EF50UL) == 0x0064) module_box34_pick(0x01);
        if (REG16(0x0011EF50UL) == 0x00C8) module_box34_pick(0x00);

        n = REG16(0x0011EF50UL);
        if (n == 0x00C8) {
            n = 0x0000;
            REG16(0x0011EF50UL) = n;
        }
        REG16(0x0011EF50UL) = (u16)(n + 1);
        return;
    }

    if (REG8(0x0011EF52UL) == 0x01) {
        module_box34_pick(0x00);
        REG16(0x0011EF50UL) = 0x0000;
        REG8(0x0011EF52UL) = (u8)(REG8(0x0011EF52UL) + 1);
        return;
    }

    if (!(REG8(0x00110C91UL) & 0x40) || !(REG8(0x00110C91UL) & 0x10) ||
        (REG8(0x00110C8AUL) & 0x40)) {
        REG8(0x0011EF52UL) = 0x00;
    }
}

/* H'2342DE. Bit 0 of H'110C8F -- the module having answered -- watched for
 * a change, with H'11EF5A remembering what it was last pass.
 *
 * State H'07 measures the hoop again on either edge, and turns H'0FFFF7
 * from one to two when the measurement says so. States H'04 and H'05 only
 * arm H'110CDE. Every other state acts on the armed edge: the buffers are
 * cleared, the hoop sent home and the settings screen asked for.
 */
void module_present_edge(void)
{
    const u8 st = REG8(0x00110CC2UL);

    if (st == 0x07) {
        if ((REG8(0x00110C8FUL) & 0x01) && REG8(0x0011EF5AUL) == 0) {
            module_measure_first();
            if (REG8(0x000FFFF7UL) == 0x01) REG8(0x000FFFF7UL) = 0x02;
        }
        if (!(REG8(0x00110C8FUL) & 0x01) && REG8(0x0011EF5AUL) != 0) {
            module_measure_first();
            if (REG8(0x000FFFF7UL) == 0x01) REG8(0x000FFFF7UL) = 0x02;
        }
    } else if (st == 0x04 || st == 0x05) {
        if (REG8(0x00110CBAUL) == 0 && REG8(0x00110CD1UL) == 0x01 &&
            !(REG8(0x00110C8FUL) & 0x01)) {
            REG8(0x00110CDEUL) = 0x01;
        }
    } else {
        if (REG8(0x00110CD1UL) == 0x01 && REG8(0x00110CBAUL) == 0) {
            if (!(REG8(0x00110C8FUL) & 0x01) ||
                REG8(0x00110CDEUL) != 0) {
                module_buffers_clear();
                (void)module_home_request();
                module_go_settings();
            }
        }
        REG8(0x00110CDEUL) = 0x00;
    }

    if (REG8(0x00110C8FUL) & 0x01) REG8(0x0011EF5AUL) = 0x01;
    else                           REG8(0x0011EF5AUL) = 0x00;
}

/* H'236018. The pass the module's screen settles with: H'11EF6F counts down
 * from H'7D while H'115890 is up, and when it reaches nought the screen is
 * redrawn for whichever of twelve states H'110CC2 is in.
 *
 * H'236020 writes H'7D whenever H'115890 is DOWN, so a screen that has not
 * asked for anything keeps the counter loaded; the countdown only runs once
 * something has asked and the screen has been laid out (H'11A661 nought).
 *
 * The twelve arms are the table at H'236088. States nought, one, H'0A and
 * H'0B do nothing, and the other eight all begin by turning back if
 * H'110CBA -- the link's refused-owner byte -- is up.
 */
void module_redraw_service(void)
{
    if (REG8(0x00115890UL) == 0) {
        REG8(0x0011EF6FUL) = 0x7D;
        return;
    }
    if (REG8(0x0011A661UL) != 0) return;

    if (REG8(0x0011EF6FUL) != 0) {
        REG8(0x0011EF6FUL) = (u8)(REG8(0x0011EF6FUL) - 1);
        return;
    }

    REG8(0x00115890UL) = 0x00;
    REG8(0x0011EF6FUL) = 0x7D;

    if (REG8(0x00110CC2UL) > 0x0B) return;

    switch (REG8(0x00110CC2UL)) {
    case 0x00:
    case 0x01:
        return;

    /* H'2360C0 and H'2360E6, the same five instructions twice. */
    case 0x02:
    case 0x03:
        if (REG8(0x00110CBAUL) != 0) return;
        if (REG8(0x00110CBCUL) != 0) {
            REG8(0x00110CB2UL) = 0x01;
            REG8(0x00110CDFUL) = 0x01;
        }
        return;

    /* H'23610C. The grid handed over: box six lit from H'110CC7, the state
     * put to H'09, and the design redrawn out of the third buffer. */
    case 0x04:
        if (REG8(0x00110CBAUL) != 0) return;
        module_box6_press(REG8(0x00110CC7UL));
        (void)module_busy();
        REG8(0x00110C98UL) = 0x09;
        REG8(0x00110C9CUL) = 0x01;
        REG8(0x00110C8EUL) &= (u8)~0x01;
        REG8(0x00110C8EUL) &= (u8)~0x02;
        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    0x000ED600UL, LCD_FRAME_A);
        module_colour_bitmap(REG8(0x00110CBDUL));
        label_colours();
        module_size_labels((short)REG16(0x0011EF30UL),
                           (short)REG16(0x0011EF32UL));
        label_minutes((short)REG16(0x0011EF34UL));
        return;

    /* H'2361AA. The same redraw, and the cursor asked for afterwards. */
    case 0x05:
        if (REG8(0x00110CBAUL) != 0) return;
        (void)module_busy();
        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    0x000ED600UL, LCD_FRAME_A);
        module_colour_bitmap(REG8(0x00110CBDUL));
        module_size_labels((short)REG16(0x0011EF30UL),
                           (short)REG16(0x0011EF32UL));
        label_minutes((short)REG16(0x0011EF34UL));
        REG8(0x00110CC9UL) = 0x01;
        return;

    /* H'236224. */
    case 0x06:
        if (REG8(0x00110CBAUL) != 0) return;
        (void)module_busy();
        if (REG8(0x00110CBCUL) != 0) module_grid_draw();
        return;

    /* H'236244. */
    case 0x07:
        if (REG8(0x00110CBAUL) != 0) return;
        module_colours_show();
        module_box34_pick(0x01);
        module_box34_pick(0x00);
        if (REG8(0x00110CBCUL) != 0) REG8(0x00110C8EUL) |= 0x10;
        return;

    /* H'236276. */
    case 0x08:
        if (REG8(0x00110CBAUL) != 0) return;
        module_box4_press(REG8(0x00115903UL +
            (u32)(long)(short)(u16)((u16)(0x000C * (u16)REG8(0x00115C6EUL)))));
        module_hoop_pictures();
        module_size_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        if (REG8(0x00110CBCUL) != 0) REG8(0x00110C8EUL) |= 0x10;
        return;

    /* H'2362C6. */
    case 0x09:
        if (REG8(0x00110CBAUL) != 0) return;
        module_hoop_pictures();
        module_scale_show(REG16(0x0011EF30UL), REG16(0x0011EF32UL));
        if (REG8(0x00110CBCUL) != 0) REG8(0x00110C8EUL) |= 0x10;
        return;

    case 0x0A:
    case 0x0B:
    default:
        return;
    }
}

/* The nine bytes of module state the shadow registers carry, published at
 * the head of every pass and zeroed again when the link is started. */
static void module_shadow_publish(void)
{
    REG8(0xFFFD3AUL) = REG8(0x00110C8AUL);
    REG8(0xFFFD3BUL) = REG8(0x00110C8BUL);
    REG8(0xFFFD3CUL) = REG8(0x00110C8DUL);
    REG8(0xFFFD3DUL) = REG8(0x00110D15UL);
    REG8(0xFFFD3EUL) = REG8(0x00110C8EUL);
    REG8(0xFFFD3FUL) = REG8(0x00110C8FUL);
    REG8(0xFFFD40UL) = REG8(0x00110C90UL);
    REG8(0xFFFD41UL) = REG8(0x00110C91UL);
    REG8(0xFFFD45UL) = REG8(0x000FFFFCUL);
    REG8(0xFFFD46UL) = REG8(0x000FFFFDUL);
}

/* H'22B950. The link started: the three timings put down, the shadows
 * cleared with H'CD in two of them, and the state moved to one. */
/* ADDRESS IS RIGHT, and it is not an entry. V1 has one routine here --
 * embroidery_service, H'22B8C0 to the RTS at H'22BEC2 -- and every static
 * helper below is a block inside it, reached by a branch from the state
 * dispatch. tools/claimedaddr.py reports all five "unreached" for that
 * reason, and its own header says so; this is the per-routine half of the
 * same statement, so the report reads without the header.
 *
 * This one is 144 bytes in and matches to the instruction: BSR H'232A6C at
 * H'22B950, then H'1C, H'3C and H'96 into H'110CE4..H'110CE6, ten zero
 * stores from H'FFFD3A, H'CD at H'FFFD44, two more zeros, H'CD at
 * H'FFFD47, and H'01 into H'110CAC at H'22B9CA. */
static void module_link_start(void)
{
    sci0_module_init();

    REG8(0x00110CE4UL) = 0x1C;
    REG8(0x00110CE5UL) = 0x3C;
    REG8(0x00110CE6UL) = 0x96;

    REG8(0xFFFD3AUL) = 0x00;
    REG8(0xFFFD3BUL) = 0x00;
    REG8(0xFFFD3CUL) = 0x00;
    REG8(0xFFFD3DUL) = 0x00;
    REG8(0xFFFD3EUL) = 0x00;
    REG8(0xFFFD3FUL) = 0x00;
    REG8(0xFFFD40UL) = 0x00;
    REG8(0xFFFD41UL) = 0x00;
    REG8(0xFFFD42UL) = 0x00;
    REG8(0xFFFD43UL) = 0x00;
    REG8(0xFFFD44UL) = 0xCD;
    REG8(0xFFFD45UL) = 0x00;
    REG8(0xFFFD46UL) = 0x00;
    REG8(0xFFFD47UL) = 0xCD;

    REG8(0x00110CACUL) = 0x01;
}

/* H'22BD50. The hoop's fourteen corner words put back to nought. */
/* ADDRESS IS RIGHT, and not an entry: 1168 bytes into embroidery_service.
 * V1 spells the fourteen stores out one at a time, H'22BD52 to H'22BD9A,
 * where the C writes the first four and loops the other ten; the addresses
 * are the same fourteen either way. */
static void module_corners_clear(void)
{
    u32 a;

    REG16(0x0011EF02UL) = 0x0000;
    REG16(0x0011EF04UL) = 0x0000;
    REG16(0x0011EF06UL) = 0x0000;
    REG16(0x0011EF08UL) = 0x0000;
    for (a = 0x0011EF0CUL; a <= 0x0011EF1EUL; a += 2) {
        REG16(a) = 0x0000;
    }
}

/* H'22BE98. The three things every pass ends with, whatever state it was
 * in -- except the three states that return before reaching them. */
/* ADDRESS IS RIGHT, and not an entry: 1496 bytes into embroidery_service,
 * and the three paths that skip it -- H'22B946, H'22B9FA and H'22BA1C --
 * branch past it to the pop at H'22BEBE. The three calls are the BTST on
 * H'FFFF71 and JSR H'22B584 at H'22BE98, JSR H'23C972 with CMP.W #H'0001
 * at H'22BEA2, and the BTST #4 of H'110C8E with JSR H'234FA2 at
 * H'22BEB0. */
static void module_service_tail(void)
{
    /* H'22BE9E is JSR H'22B584, the tear-down, not H'22B574's
     * four-instruction link_send_stop.
     *
     * NO CASE CAN REACH THE link_shut_down. H'FFFF71 is ITU1's status
     * register and its flags are set by the timer, not by a store: a write
     * can only CLEAR them, so a fill naming that byte sets nothing at all
     * -- tool/deadseed.dart lists it. The arm needs a real compare-match on
     * channel one, which the comparison harness masks the timers to avoid.
     * Verified by reading H'219DC2 instead.
     *
     * "held" would seem to answer this -- it overrides READS, so H'FFFF71
     * reading H'01 is exactly what a write cannot do -- and it was tried on
     * all 43 embroidery_service cases and moved nothing. The conclusion
     * drawn then -- that this arm was not the four dead bytes -- was wrong
     * twice over.
     *
     * The four dead bytes ARE this arm: --map puts the unreached run at
     * H'219DC4..H'219DC8, which is the JSR to link_shut_down and nothing
     * else. And the hold moved nothing because it was never consulted:
     * H'FFFF71 is ITU1's status register, and readB asks the ITU model
     * before it looks at externalInputs, so the hold was ignored without a
     * word. CaseInputs refuses such a hold outright now rather than letting
     * it look like an answer.
     *
     * The arm needs a real compare-match on channel one, and held is not a
     * way round it -- but the ITU model is. CaseInputs grew an "itu" key
     * for the purpose, the same shape as "ssr": `"itu": {"1": "01"}` raises
     * IMFA on channel one, which is the bit this tests. One
     * embroidery_service case with it -- the running state, nothing asked
     * for -- takes this routine to ten of ten, and link_shut_down is
     * entered from its real caller at last. */
    if (REG8(0xFFFF71UL) & 0x01) link_shut_down();
    if (rom_host_confirmed() == 0x0001) module_bridge_sequence();
    if (REG8(0x00110C8EUL) & 0x10) module_design_outline();
}

/* H'22BA82. The fourteen request bytes state 4 asks about in turn, and
 * whatever each one wants done. */
/* ADDRESS IS RIGHT, and not an entry: 450 bytes into embroidery_service.
 * The state-4 test above it, CMP.B #H'0D with BCS at H'22BA7A, is what
 * selects it, and anything else branches straight to the tail at
 * H'22BE98. The first of the fourteen is the H'110C93 read at H'22BA82. */
static void module_requests_service(void)
{
    if (REG8(0x00110C93UL) != 0 && link_idle3() != 0) {
        REG8(0x0011EEC3UL) = 0x03;
        link_send_start();
        REG8(0x00110C93UL) = 0x00;
    }

    if (REG8(0x00110CAAUL) != 0 && link_idle3() != 0) {
        draw_rect(0x0026, 0x0053, 0x00C1, 0x00EA, LCD_FRAME_A, 0x00, 0x01);
        module_hoop_outline();
        module_hoop_pictures();
        REG8(0x00110C8EUL) |= 0x10;
        REG8(0x00110CAAUL) = 0x00;
    }

    if (REG8(0x00110C94UL) != 0 && module_link_quiet() != 0) {
        link_send_start();
        REG8(0x00110C94UL) = 0x00;
    }

    if (REG8(0x00110CCDUL) != 0) module_reset_wait();
    if (REG8(0x00110C9FUL) != 0) module_fetch_sequence();
    if (REG8(0x00110CAFUL) != 0) module_colours_sequence();
    if (REG8(0x00110CC9UL) != 0) module_cursor_blink();
    if (REG8(0x00110CB2UL) != 0) module_grid_service();
    if (REG8(0x00110CB8UL) != 0) module_sew_sequence();
    if (REG8(0x00110CBBUL) != 0) module_colour_sequence();
    if (REG8(0x00110CBEUL) > 0x05) module_screen_step();
    if (REG8(0x00110CD5UL) != 0) (void)module_running_gate();
    if (REG8(0x00110CD6UL) != 0) (void)module_ready_gate();
    if (REG8(0x00110CD9UL) != 0) (void)module_lid_message();
    /* H'22BBFC calls H'234CFA, which is module_lid_sequence, NOT the lid
     * check at H'232CC0: the flag H'110CD7 is the sequence's own "in
     * hand" byte, which the sequence's step nought puts up, so the
     * service drives the sequence straight on once it has started. */
    if (REG8(0x00110CD7UL) != 0) (void)module_lid_sequence();
    if (REG8(0x00110CDAUL) != 0) module_busy_message();
    if (REG8(0x00110CDBUL) != 0) module_owner_message();

    module_state_readout();
    module_count_report();

    /* H'22BC20 reads the WORD at H'110C8A and tests bit 5 of its low half,
     * which is bit 5 of the byte at H'110C8B. */
    if (REG8(0x00110C8BUL) & 0x20) module_stop_message();

    if ((REG8(0x00110C8DUL) & 0x08) || REG8(0x00110CB4UL) != 0) {
        module_load_sequence();
    }
    if (REG8(0x00110CE0UL) != 0) module_blink_service();

    if (REG8(0x00110C8DUL) & 0x10) {
        if (REG8(0x00110CC2UL) != 0x01) {
            module_buffers_clear();
            REG8(0x00110C9CUL) = 0x00;
            REG8(0x00110C98UL) = 0x00;
            module_go_settings();
        }
        REG8(0x00110C8DUL) &= (u8)~0x10;
    }

    module_present_edge();
    module_redraw_service();
    module_arrows_service();
    module_colour_blink();

    if (REG8(0x00110CB3UL) != 0) module_pick_sequence();

    module_cursor_line(REG8(0x000FFFC0UL));
    if (REG8(0x000FFFE0UL) != 0) module_send_step();
    module_colour_step_service();

    if (REG8(0x00110C9DUL) == 0) return;

    module_panel_blink(0x01);

    if (REG8(0x00110C9DUL) == 0x01) {
        draw_rect(0x0026, 0x0053, 0x00C1, 0x00EA, LCD_FRAME_A, 0x00, 0x01);
        module_hoop_outline();
        REG8(0x00110C9DUL) = (u8)(REG8(0x00110C9DUL) + 1);
    }

    if (REG8(0x00110C8EUL) & 0x04) {
        REG8(0x00110C8EUL) &= (u8)~0x04;
        module_fixed_box(0x01);
        module_design_draw();
        module_hoop_outline();
    }

    if (!(REG8(0x00110C8EUL) & 0x08)) {
        REG8(0x00110C9DUL) = 0x00;
        module_panel_blink(0x00);
        module_corners_clear();
    }
}

/* H'22BDB0. State H'FF: the link told to stop, then let go of.
 *
 * ADDRESS IS RIGHT, and not an entry: 1264 bytes into embroidery_service.
 * The address this carried, H'22BDAA, is the CMP.B #H'FF that SELECTS the
 * state, not the body -- six bytes early, the way a case address six bytes
 * into module_sizes_screen once was. The body starts at H'22BDB0 with
 * H'110CB5 copied to H'FFFD42; nothing here has a case, so nothing was
 * mis-entered by it, but the two sister arms above name their bodies and
 * this one should too. */
static void module_shutdown_service(void)
{
    REG8(0xFFFD42UL) = REG8(0x00110CB5UL);
    REG8(0xFFFD47UL) = (u8)(REG8(0xFFFD47UL) + 1);

    if (REG8(0x00110CB5UL) == 0x00) {
        if (module_link_quiet() == 0) return;

        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x02;
        link_send_start();
        REG8(0x00110CB5UL) = (u8)(REG8(0x00110CB5UL) + 1);
        return;
    }

    if (REG8(0x00110CB5UL) != 0x01) return;
    if (link_idle3() == 0) return;

    REG8(0x00110C8EUL) &= (u8)~0x02;
    REG8(0x00110C8EUL) &= (u8)~0x01;
    itu1_return();
    REG8(0x00110CACUL) = 0xEE;
    REG8(0x00110C8FUL) &= (u8)~0x80;
    REG8(0xFFFEC4UL) &= (u8)~0x20;
    REG8(0xFFFEC4UL) &= (u8)~0x01;
    /* H'205FA0 is module_unpark -- the saved motor positions copied back
     * and bits 1 and 5 of H'110D04 cleared -- not module_park, whose
     * comment claims the same address and whose wait on H'110D28 never
     * ends with the timers masked. */
    module_unpark();
    REG8(0x00110CB5UL) = 0x00;
    REG8(0x00110CD0UL) = 0x00;
    REG8(0x00110CC9UL) = 0x00;
}

/* H'22B8C0. One pass of the embroidery module's own service.
 *
 * H'110CAC is the state: H'EE is "gone and staying gone" and returns at
 * once, nought starts the link up, 1 waits for the module to answer, 2 and
 * 3 hand the link over, 4 is the long running state, and H'FF is the
 * shutdown. Anything else falls through to the tail.
 *
 * Three of the paths return WITHOUT the tail -- H'22B946, H'22B9FA and
 * H'22BA1C all branch to H'22BEBE, which is the pop and the RTS.
 */
void embroidery_service(void)
{
    u8 state;

    module_shadow_publish();

    if (REG8(0x00110CACUL) == 0xEE) return;

    if (REG8(0x00110CACUL) == 0x00) module_link_start();

    /* H'22B9D0. Until bit 0 of H'FFFEC4 is up the link is not open: the
     * module is given H'C8 passes to answer, each one re-initialising the
     * port, and when bit 7 of H'110C8F says it has, the link is claimed
     * and the settings screen asked for. */
    if (!(REG8(0xFFFEC4UL) & 0x01)) {
        if (!(REG8(0x00110C8FUL) & 0x80)) {
            if (REG8(0x00110CAEUL) < 0xC8) {
                REG8(0x00110CAEUL) = (u8)(REG8(0x00110CAEUL) + 1);
                sci0_module_init();
            }
            return;
        }

        REG8(0xFFFEC4UL) |= 0x01;
        REG8(0xFFFEC4UL) |= 0x20;
        REG8(0x00110CACUL) = 0x02;
        module_talk_end();
        module_go_settings();
        return;
    }

    state = REG8(0x00110CACUL);

    if (state >= 0x02 && state <= 0x03) {
        link_line_release();
        itu1_borrow();
        module_state_clear();
        REG8(0x00110CACUL) = 0x04;
        REG8(0x0011EF37UL) = 0x01;
        module_service_tail();
        return;
    }

    if (state == 0x04) {
        module_screen_service();

        if (REG8(0x00110C9CUL) != 0) {
            module_state_machine();
            if (REG8(0xFFFEC6UL) != 0x00 && REG8(0xFFFEC6UL) != 0x05) {
                module_service_tail();
                return;
            }
            if (REG8(0x00110C98UL) >= 0x0D) {
                module_service_tail();
                return;
            }
        }

        module_requests_service();
        module_service_tail();
        return;
    }

    if (state == 0xFF) module_shutdown_service();

    module_service_tail();
}
