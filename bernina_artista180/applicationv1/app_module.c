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

/* H'237186. Whether the module will take an order: idle, and the link quiet.
 * The link test is the same one written out twice that H'236360 waits on. */
u8 module_ready(void)
{
    if (REG16(0x0011A346UL) != 0) return 0x00;
    if (module_is_idle() == 0) return 0x00;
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
        REG8(0x0011AEE1UL) = 0x00;
        REG8(0x0011AEE0UL) = REG8(0x0011588EUL);
        return;
    }

    if (REG8(0x00110D04UL) & 0x80) return;
    if (REG8(0x0011588EUL) != REG8(0x0011AEE0UL)) return;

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
void stitch_reset_current(void)
{
    REG16(PAT_A(0x0C)) = 0x0000;
    REG16(PAT_A(0x0E)) = 0x0000;
    REG8(PAT_A(0x00)) = 0x32;
    REG8(PAT_A(0x01)) = 0x32;
    REG8(PAT_A(0x02)) = 0x32;
    REG8(PAT_A(0x03)) = 0x32;
    REG8(PAT_A(0x04)) = 0x5F;
    REG8(PAT_A(0x05)) = 0x00;
    REG8(PAT_A(0x06)) = 0x24;
    REG8(PAT_A(0x07)) = 0x32;
    REG8(PAT_A(0x08)) = 0x32;
    /* H'230772. V3 puts bytes H'0A and H'0B of the slot down here as well;
     * this build leaves them where they are. */
    REG8(0x0011EF29UL) = 0x32;
    REG8(0x0011EF2AUL) = 0x32;
    REG16(0x0011EEB0UL) = 0x0000;
    REG8(0x00110CC7UL) = pattern_attr_bit3() != 0 ? 0x01 : 0x00;
}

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

/* H'23F8D6. Fourteen words of module counters, H'11EF02 to H'11EF1E, and
 * the original clears them in an order of its own. */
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

/* H'232BE8. The pattern store, H'100C87 up to but not including H'1081B7,
 * zeroed a byte at a time. */
void pattern_store_clear(void)
{
    u32 p;

    for (p = 0x00100C87UL; p < 0x001081B7UL; p++) REG8(p) = 0x00;
}

/* H'23284A. The module's own state. This writes the same stitch defaults as
 * H'228834 and three more fields with them, then empties the second record
 * altogether and clears the pattern store. */
void module_state_clear(void)
{
    short i;

    for (i = 0; i < 0x000C; i++) REG8(0x00115C46UL + (u16)i) = 0x00;

    REG8(0x000FFFFAUL) = 0x14;
    REG8(0x000FFFFBUL) = 0x96;
    REG8(0x000FC1F2UL) = 0x09;
    REG8(0x000FC1F3UL) = 0x3E;
    REG8(0x000FC1F0UL) = 0x00;
    REG8(0x000FC1F1UL) = 0x00;
    REG16(0x0011EF20UL) = 0x0046;   /* H'2328EA; V3 writes H'7D */
    REG8(0x00110CCCUL) = 0x01;
    link_counters_clear();
    /* V3 calls a second routine here, H'23E462, which is one RTS. This build
     * has neither the call nor the routine. */
    REG16(0x0011EF0AUL) = 0x0024;

    REG16(PAT_A(0x0C)) = 0x0000;
    REG16(PAT_A(0x0E)) = 0x0000;
    REG8(PAT_A(0x00)) = 0x32;
    REG8(PAT_A(0x01)) = 0x32;
    REG8(PAT_A(0x02)) = 0x32;
    REG8(PAT_A(0x03)) = 0x32;
    REG8(PAT_A(0x04)) = 0x5F;
    REG8(PAT_A(0x05)) = 0x00;
    REG8(PAT_A(0x06)) = 0x24;
    REG8(PAT_A(0x07)) = 0x32;
    REG8(PAT_A(0x08)) = 0x32;
    /* H'24278A, H'2427A6, H'2427C2. V3 leaves these three at nought. */
    REG8(PAT_A(0x09)) = 0x01;
    REG8(PAT_A(0x0A)) = 0x5A;
    REG8(PAT_A(0x0B)) = 0x02;

    REG8(PAT_B(0x00)) = 0x00;
    REG8(PAT_B(0x01)) = 0x00;
    REG8(PAT_B(0x02)) = 0x00;
    REG8(PAT_B(0x03)) = 0x00;
    REG8(PAT_B(0x04)) = 0x00;
    REG8(PAT_B(0x05)) = 0x00;

    REG32(0x0011EEE8UL) = 0x00100C87UL;
    REG8(0x0011EF29UL) = 0x32;
    REG8(0x0011EF2AUL) = 0x32;
    pattern_store_clear();

    REG16(0x0011EF2CUL) = 0x0000;
    REG16(0x0011EF2EUL) = 0x0000;
    REG8(0x00110CA9UL) = 0x00;
    REG8(0x0011EF36UL) = 0x00;
    REG8(0x0011EF36UL) = 0x00;
    REG8(0x0011EF22UL) = 0x00;
    REG8(0x0011EF23UL) = 0x00;
    REG8(0x0011EF24UL) = 0x00;
    REG8(0x0011EF25UL) = 0x00;
    REG16(0x00115C5EUL) = 0x0000;
    REG16(0x00115C60UL) = 0x0000;
    REG8(0x0011F10CUL) = 0x00;
    REG8(0x00110CBCUL) = 0x00;
    REG8(0x0011F102UL) = 0x00;
    REG8(0x00110C9CUL) = 0x00;
    REG8(0x00110C98UL) = 0x00;
    REG8(0x00110CC9UL) = 0x00;
    REG8(0x000FFFC0UL) = 0x00;
    REG16(0x00110C8AUL) = (u16)(REG16(0x00110C8AUL) & ~0x4000);
}

/* H'2327BA. The whole slate: the slot picked up, three buffers zeroed, and
 * the module's state cleared behind them. */
void module_buffers_clear(void)
{
    short i;

    pattern_slot_begin();
    /* H'24256A.  V3 clears H'3D bytes here; this build H'37. */
    for (i = 0; i < 0x0037; i++) REG8(0x00110CAEUL + (u16)i) = 0x00;
    for (i = 0; i < 0x00AC; i++) REG8(0x00100BB8UL + (u16)i) = 0x00;
    for (i = 0; i < 0x0400; i++) REG8(0x000FBDF0UL + (u16)i) = 0x00;
    module_state_clear();
    REG8(0x000FFFC0UL) = 0x00;
    REG8(0x00104075UL) = 0x00;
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

/* H'213896. The same shape as H'248186, one box lit or not.  V3 uses box
 * five here; this build's module panel carries an extra box on that row, so
 * every index along it is one higher and this one works box six.  The name
 * is kept to match the V3 source. */
void box5_draw(u8 lit)
{
    if (lit != 0) {
        if (hitbox_kind(0x0006) == 0x01) hitbox_set_state(0x0006, 0x0006, 0x00, 0);
        hitbox_set_state(0x0006, 0x0006, 0x01, 0);
        return;
    }
    hitbox_set_state(0x0006, 0x0006, 0x00, 0);
}

/* H'228BD2. A number with "min" after it, in the third left-hand label. The
 * string is built in the RAM buffer at H'11EEF4 and the word itself is
 * spelled out into H'11EEB2 a byte at a time. */
void label_minutes(short value)
{
    int_to_decimal(value, (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x6D;   /* 'm' */
    REG8(0x0011EEB3UL) = 0x69;   /* 'i' */
    REG8(0x0011EEB4UL) = 0x6E;   /* 'n' */
    REG8(0x0011EEB5UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    text_left_94((const char *)0x0011EEF4UL);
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
u8 stop_key_down(void)
{
    const u8 keys = REG8(0x00FFFEDBUL);

    if (keys & 0x04) return 0x01;
    if (keys & 0x40) return 0x01;
    return 0x00;
}

/* H'234452. The module's hardware state is one of the two that mean it is
 * running. */
u8 module_running(void)
{
    const u8 state = REG8(0x00FFFEC0UL);

    if (state == 0x04 || state == 0x06) return 0x01;
    return 0x00;
}

/* H'232C0E. Two edges left by the interrupt in H'FFFEF7, each handed to the
 * link as an owner and then cleared. H'01 means neither was waiting. */
u8 module_edge_service(void)
{
    const u8 edges = REG8(0x00FFFEF7UL);

    if (edges & 0x02) {
        link_claim(0x09);
        REG8(0x00FFFEF7UL) &= (u8)~0x02;
        return 0x00;
    }
    if (edges & 0x04) {
        link_claim(0x1C);
        REG8(0x00FFFEF7UL) &= (u8)~0x04;
        return 0x00;
    }
    return 0x01;
}

/* H'248186. The pause button in box seven drawn lit or not. Lit is two
 * calls, the first only when the box was already in kind one. */
void pause_button_draw(u8 lit)
{
    if (lit != 0) {
        if (hitbox_kind(0x0007) == 0x01) hitbox_set_state(0x0007, 0x0007, 0x00, 0);
        hitbox_set_state(0x0007, 0x0007, 0x01, 0);
        return;
    }
    hitbox_set_state(0x0007, 0x0007, 0x00, 0);
}

/* H'20E4D8. The pause button pressed: the module told to hold or to carry on,
 * depending on H'11F10C, and the button redrawn to match. Nothing happens
 * unless the hardware is at rest and the link is quiet. */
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
        REG8(0x0011F10CUL) = 0x00;
        pause_button_draw(0x00);
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x21;
        link_send_start();
        return;
    }

    REG8(0x0011F10CUL) = 0x00;
}

/* H'232CC0. The lid: bit 4 of H'FFFEC4 open. Opening it either releases the
 * pause or claims the link, and closing it sets H'110CC9. H'110CBA holding
 * anything at all stops the lot. */
u8 module_lid_check(void)
{
    if (REG8(0x00110CBAUL) == 0) {
        if (REG8(0x00FFFEC4UL) & 0x10) {
            REG8(0x00110CC9UL) = 0x00;
            if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return 0x01; }
            link_claim(0x01);
            return 0x01;
        }
        REG8(0x00110CC9UL) = 0x01;
    }
    return 0x00;
}

/* H'2482A0. The little picture box beside the module panel, in one of three
 * ways: cleared, drawn from H'34C148, or filled with colour two. Where it
 * goes depends on H'110CC2, and five of the twelve states have no box. */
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

/* H'2483E0 and H'24843E. A run of dots plotted from a table of offsets at
 * H'119EFC -- pairs of bytes, x then y, added to the origin given. The first
 * lays down twenty-six of them and the second forty-three, out of the same
 * table. */
static void module_dots(u16 x0, u16 y0, short n)
{
    short i;

    for (i = 0; i < n; i += 2)
        plot_pixel((u16)(x0 + REG8(0x00119EFCUL + (u32)(long)i)),
                   (u16)(y0 + REG8(0x00119EFDUL + (u32)(long)i)),
                   LCD_FRAME_A, 0x03);
}

void module_dots_small(u16 x0, u16 y0) { module_dots(x0, y0, 0x0034); }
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

/* H'2410FE. Message H'04/H'0E sent and then, on the next pass, the estimate
 * forgotten and the caller's step counter moved on. Both halves wait for the
 * link to be quiet. */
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
 * The module's pattern data at H'100C87 is a run of records, each two words
 * of size followed by that many bytes, and H'22E77A draws the one belonging
 * to a colour as a one-bit-per-pixel stencil.
 */

/* H'23726A. Walks [index] records forward from H'100C87 and reads the four
 * words at the head of the one it lands on, handing back the address just
 * past them. Every word is big-endian and put together a byte at a time.
 *
 * The record's length is its first two words multiplied together plus eight,
 * and the running offset is kept in sixteen bits, so a long enough list
 * wraps -- which is what the caller's limit check is there to catch. */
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
 * the record's bytes are walked bit by bit -- most significant first -- with
 * a pixel put down wherever a bit is set.
 *
 * Where it goes is the record's own two words, shifted by the hoop offset in
 * H'0FFFFC and H'0FFFFD: eight times the first less four times the hoop's x,
 * plus H'88, and the second less half the hoop's y, plus H'8B.
 *
 * Reading past H'110C86 sets bit H'2000 of H'110C8A and skips the byte. That
 * is the only guard: the record itself is trusted. */
void module_colour_bitmap(u8 index)
{
    const u16 vx = (u16)((short)(u16)((u16)REG8(0x000FFFFCUL) << 3) / (short)2);
    const u16 vy = (u16)((u16)REG8(0x000FFFFDUL) / 2);
    u16 w = 0, h = 0, px = 0, py = 0;
    const u8 *data;
    u16 x0, y0, row, col;

    REG16(0x0011EF2CUL) = 0x0000;
    REG16(0x0011EF2EUL) = 0x0000;

    data = module_colour_record(&w, &h, &px, &py, index);

    x0 = (u16)((u16)((u16)(px << 1) << 2) - vx + 0x0088);
    y0 = (u16)(py - vy + 0x008B);

    region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                0x000ED600UL, LCD_FRAME_A);

    for (row = 0; row < h; row++) {
        u16 xbit = 0;

        for (col = 0; col < w; col++) {
            const u32 at = (u32)data + (u32)(u16)((u16)(w * row) + col);
            u8 bits, mask;
            u16 k;

            if (at > 0x00110C86UL) {
                REG16(0x00110C8AUL) |= 0x2000;
                continue;
            }

            bits = REG8(at);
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

    if (REG8(0x00110CBDUL) > 0x3C) {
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

    if (n == 0x02) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0 ||
            REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) {
            if (REG8(0x00110CC2UL) != 0x07) module_panel_blink(0x01);
            return;
        }

        REG8(0x0011EF4FUL) = (u8)(REG8(0x0011EF4FUL) + 1);
        REG8(0x0011EF26UL) = REG8(PAT_A(0x00));
        REG8(0x0011EF27UL) = REG8(PAT_A(0x01));
        REG8(0x0011EF28UL) = REG8(PAT_A(0x06));
        REG8(0x00110CC1UL) = REG8(0x000FFFF2UL);

        if (REG8(0x000FFFC1UL) != REG8(0x00110CC1UL)) {
            REG8(0x000FFFC1UL) = REG8(0x00110CC1UL);
            REG8(0x00110CC4UL) = 0xFF;
        }

        if (REG8(0x00110CC2UL) != 0x07) module_panel_blink(0x00);
        return;
    }

    if (n == 0x03) {
        if (REG8(0x00110CC1UL) < REG8(0x000FFFF1UL)) {
            module_panel_blink(0x00);
            link_claim(0x19);
        }
        REG8(0x0011EF4FUL) = (u8)(REG8(0x0011EF4FUL) + 1);
        return;
    }

    if (REG8(0x00114D71UL) == 0) {
        REG8(0x0011EF4FUL) = 0x00;
        *step = (u8)(*step + 1);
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
        const u8 category = (u8)((want == KEY_BUTTONHOLE) ? 0x04 : 0x03);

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

    case KEY_MODULE:
        if (REG8(0x0011588EUL) != 0) {
            screen_back_out(REG8(0x00115883UL));
            screen_hand_over(0x12);
        } else {
            screen_switch(0x12, 0x01, 0x00);
        }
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

        if (REG8(0x00110D04UL) & 0x80) return;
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
        if (REG8(0x00115883UL) != 0x44) pattern_reset_current();
        return;

    case KEY_ECO:
        if (REG8(0x00FFFEF7UL) & 0x80) foot_demand_restore();
        else                           foot_demand_hold();
        return;

    /* The pattern parked by H'21DC12, asked for back -- but only when the
     * dialog is still the one that parked it, and never while sewing. */
    case KEY_SMART:
        if (REG8(0x00FFFEC4UL) & 0x01) return;
        if (REG8(0x0011AEE1UL) != 0 ||
            REG8(0x0011588EUL) != REG8(0x0011AEE0UL)) {
            screen_state_park();
            return;
        }
        if (REG8(0x00110D04UL) & 0x80) return;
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

    if (REG8(0x00110CD3UL) != 0) {
        REG8(0x00110CD3UL) = 0x00;
        REG8(0x0011EEC3UL) = 0x0E;
        REG8(0x0011EEC4UL) |= 0x01;
        link_send_start();
    } else {
        REG8(0x00110CD3UL) = 0x01;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x10;
        link_send_start();
        link_delay(0x1388);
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

    case 0x02:
    case 0x03:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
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
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00FFFEC6UL) == 0 && module_link_quiet() == 0) busy = 0x01;
        /* V3 also asks whether H'110C98 has reached H'0A. This build does
         * not, and screen four is the panel, so the check would hold the
         * whole of it busy. */
        break;

    case 0x05:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        REG8(0x00110CCBUL) = 0x00;
        REG8(0x00110CCAUL) = 0x00;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        break;

    case 0x06:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        REG8(0x00110CCAUL) = 0x00;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00110CB3UL) != 0)   busy = 0x01;
        break;

    case 0x07:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00110CA8UL) != 0)   busy = 0x01;
        if (REG8(0x000FFFF8UL) != 0)   busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (module_link_quiet() == 0)  busy = 0x01;
        break;

    case 0x08:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00104078UL) != 0)   busy = 0x01;
        if (REG8(0x0011A349UL) != 0)   busy = 0x01;
        if (REG8(0x00110CA8UL) != 0)   busy = 0x01;
        if (REG16(0x0011A346UL) != 0)  busy = 0x01;
        break;

    case 0x09:
        /* H'244670. Five tests, ending on H'114D71. V3 has six: it asks
         * H'119EE6, the word this build's H'11A346 stands for, and this one
         * does not. */
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00104078UL) != 0)   busy = 0x01;
        if (REG8(0x00110CA8UL) != 0)   busy = 0x01;
        if (REG8(0x0011A349UL) != 0)   busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        break;

    case 0x0A:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        if (REG8(0x00110CD3UL) != 0) {
            module_switches_show();
            busy = 0x01;
        }
        break;

    default:
        if (REG8(0x00110C8EUL) & 0x20) busy = 0x01;
        break;
    }

    return (u8)(busy != 0 ? 0x01 : 0x00);
}

/* H'247CF4. Whether the module screen may be left: anything but H'0D is
 * free to go, and H'0D only while the switches are not being reported. */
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

/* H'236486 and H'236588. The module's switch settings fetched and shown
 * twice over: the four lamps drawn from what H'110C8F holds now, then the
 * module asked to report -- message H'12 for the first, H'13 for the
 * second -- the link waited out, and the four lamps drawn again from the
 * answer.
 *
 * The two are the same routine with one number changed. Both are written
 * out in full in the ROM and both are reproduced.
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
    REG8(0x0011EEC4UL) &= (u8)~0x08;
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

    REG16(0x00119F72UL +
          (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4))) = 0;
    REG16(0x00119F74UL +
          (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4))) = 0;

    REG8(0x0011EEC3UL) = 0x02;
    link_send_start();
    (void)link_wait_idle();
}

/* H'2367C6. The eighth direction, which does not fit the row above: both
 * offsets down at once. */
void module_hoop_up_left(void)
{
    if (link_wait_idle() == 0) return;
    if (abs_short((short)(signed char)REG8(0x00100C6AUL)) > 0x0064) return;
    if (abs_short((short)(signed char)REG8(0x00100C6BUL)) > 0x0064) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = 0x08;
    REG8(0x0011EEC4UL) |= 0x08;
    link_send_start();

    REG8(0x00100C6AUL) = (u8)(REG8(0x00100C6AUL) - 1);
    REG8(0x00100C6BUL) = (u8)(REG8(0x00100C6BUL) - 1);
    hoop_offsets_draw();
}

/* H'246E5C. The hoop taken back to its own zero, in three steps with a
 * picture drawn for each: the offsets forgotten and the frame taken off,
 * the frame put back, and the module sent home. */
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
    REG8(0x0011EEC4UL) |= 0x08;
    link_send_start();
    module_step_picture(0x03, 0x01);
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return;

    hoop_offsets_draw();
}

/* H'227DDC. Screen H'4A's press: the hoop moved by hand.
 *
 * Eleven boxes -- the reset, the eight directions, and two ways out -- and
 * the module asked whether it is busy before any of them is acted on.
 * H'11EEBA remembers what the module was doing so that leaving can put it
 * back.
 */
u8 hoop_nudge_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000B, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (REG8(0x00110CC2UL) != 0x0B) REG8(0x0011EEBAUL) = REG8(0x00110CC2UL);
    REG8(0x00110CC2UL) = 0x0B;

    if (module_busy() != 0) return 0x00;
    if ((u16)(value - 1) > 0x000A) return 0x00;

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
        screen_stack_pop();
        module_hoop_leave();
        REG8(0x00110CC2UL) = REG8(0x0011EEBAUL);
        screen_switch(0x4A, 0x01, 0x00);
        break;

    default:
        screen_stack_pop();
        REG8(0x00110CC2UL) = REG8(0x0011EEBAUL);
        screen_switch(0x4A, 0x01, 0x00);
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

    if (screen_leave_check(&to, 0x00) == 0x03 && to == KEY_CLR) {
        if (module_screen_free() != 0) {
            module_switches_stop();
            screen_switch(0x17, 0x01, 0x00);
            REG8(0x00FFFEC5UL) = 0x00;
            return 0x00;
        }
        module_switches_show();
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
#define MOD_NUMBERS     0x000FFFF2UL         /* +1 for entry one */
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

/* H'236FA0, H'236FEC, H'237084 and H'237038. The four arrows, each with a
 * picture for lit and one for not. The first two page the thumbnails and the
 * other two walk the strip. */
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

    if (MOD_COUNT >= 0x14) { (void)link_claim(0x17); return; }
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
        REG8(0x00110CB2UL) = 0x01;
        if (REG8(0x00110CCCUL) == 0) REG8(0x00110CDFUL) = 0x01;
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

/* H'23F67C. The stitch stream cleared, the sibling of
 * H'232BE8's pattern store: H'1081B7 up to but not including H'10F6E7. */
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

/* H'242C84. True when bit 6 of H'110C8F is down -- the bit the sewing screen
 * puts up when the module has something to report. */
u8 module_nothing_to_report(void)
{
    if (REG8(0x00110C8FUL) & 0x40) return 0x00;
    return 0x01;
}

/* H'242C96. Whether the hoop that is on is one that can be sewn: the top
 * three bits of H'114D11 name it, and two of the eight are allowed -- H'40
 * with bit 4 up and word H'110C8A's bit H'4000 down, or H'60 with bit 1 of
 * H'110C8F up. */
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

/* H'244828. Whether the slot's own block says it is the one design the
 * machine treats specially: four of its sixteen bytes have to read H'32,
 * H'32, nought and H'24. */
u8 module_slot_is_plain(void)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4));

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
u8 module_colour_check(u8 asked)
{
    const u8 count = (REG8(0x00104071UL) == 0x01) ? REG8(0x000FFFF4UL)
                                                  : REG8(0x000FFFF5UL);
    const u16 n = (u16)((u16)asked - 4);

    REG8(0x000FFFF6UL) = (u8)(asked - 4);

    if ((short)n > 0x000F) return 0x01;
    if ((short)n > (short)((u16)count + 1)) return 0x01;
    return 0x00;
}

/* H'248096. One pixel in the back buffer. */
void plot_pixel_back(u16 x, u16 y, u8 colour)
{
    plot_pixel(x, y, LCD_FRAME_B, colour);
}

/* H'247E6E and H'247EAA. The whole of the module's own rectangle blacked,
 * in the front buffer and in the back one. */
void module_area_clear_front(void)
{
    draw_rect(0x0026, 0x0053, 0x00C1, 0x00EA, LCD_FRAME_A, 0x00, 0x01);
}

void module_area_clear_back(void)
{
    draw_rect(0x0026, 0x0053, 0x00C1, 0x00EA, LCD_FRAME_B, 0x00, 0x01);
}

/* H'248106 and H'248146. A rectangle blacked in the back buffer, and one
 * drawn as an outline in the front. */
void module_box_clear_back(u16 x0, u16 y0, u16 x1, u16 y1)
{
    draw_rect(x0, y0, x1, y1, LCD_FRAME_B, 0x00, 0x01);
}

void module_box_outline(u16 x0, u16 y0, u16 x1, u16 y1)
{
    draw_rect(x0, y0, x1, y1, LCD_FRAME_A, 0x03, 0x00);
}

/* H'2388F6. A box put back to plain and then pressed again, which is what
 * repaints one that is already lit. */
void hitbox_repress(u8 box)
{
    hitbox_set_state((u16)box, (u16)box, 0x00, 0);
    hitbox_set_state((u16)box, (u16)box, 0x01, 0);
}

/* H'232394. The same, for a box whose number is inside the strip: boxes H'05
 * to H'13 only, and through the routine that moves the lit one. */
void module_strip_press(u8 box)
{
    if (box <= 0x04) return;
    if (box >= 0x14) return;
    module_lit_box((u16)box);
}

/* H'230484 and H'2304A2. Two more ways out of the module's screens. */
void module_go_check(void)
{
    REG8(0x00110CC2UL) = 0x0C;
    screen_switch(0x4C, 0x01, 0x00);
}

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
 * in the kind that does not repaint. */
/* H'2138F2. V3 works box four; this build works box H'17, which is the same
 * box on a panel whose boxes are numbered differently -- the hoop screen's
 * run from five to H'6A here and from one to H'19 there. */
void module_box4_press(u8 on)
{
    if (on != 0) {
        if (hitbox_kind(0x0017) == 0x01) {
            hitbox_set_state(0x0017, 0x0017, 0x00, 0);
        }
        hitbox_set_state(0x0017, 0x0017, 0x01, 0);
    } else {
        hitbox_set_state(0x0017, 0x0017, 0x00, 0);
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

/* H'228118. The module's rectangle put away into the buffer it is kept in --
 * the mirror of H'228540, and it does nothing until that has been asked for
 * once. */
void module_area_save(void)
{
    /* H'228118. V3 does nothing unless H'11F4E6 is up; this build always
     * copies. */
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                LCD_FRAME_A, 0x000E8B00UL);
}

/* H'22867A. The way out to the settings menu. The module is told the screen
 * is going -- message H'07 -- but only while the link is quiet and only when
 * H'110C8F bit 6 says there is something to tell it, and then it waits for
 * the message to go out before it leaves. */
void module_go_settings(void)
{
    if (module_link_quiet() != 0 && (REG8(0x00110C8FUL) & 0x40)) {
        REG8(0x0011EEC3UL) = 0x07;
        REG8(0x00110C8FUL) = (u8)(REG8(0x00110C8FUL) & (u8)~0x40);
        link_send_start();
        while (module_link_quiet() == 0) rom_host_service();
    }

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
 * is on is left alone. Under it, the percentage done and the bar beside it,
 * which never go backwards -- H'114D14 is what the module last said and the
 * larger of the two is the one drawn. */
void module_colours_show(void)
{
    u8 count, pct;
    u16 box;

    if (REG8(0x00114D71UL) != 0) return;

    count = (REG8(0x00104071UL) == 0x01) ? REG8(0x000FFFF4UL)
                                         : REG8(0x000FFFF5UL);

    for (box = 0x0005; box <= 0x0013; box++) {
        if ((u16)(box - 4) == (u16)REG8(0x000FFFF6UL)) continue;
        if ((short)(u16)(box - 4) > (short)(u16)count) hitbox_paint(box, 0x00);
        else                                           hitbox_paint(box, 0x01);
    }

    if (count > 0x0F) pct = 0x64;
    else pct = (u8)((u16)((u16)(0x0064 * (u16)count) / 0x000F));

    if ((REG8(0x00110C8FUL) & 0x02) || (REG8(0x00110C8FUL) & 0x01)) {
        label_percent_left(REG8(0x00114D14UL) <= pct ? pct
                                                     : REG8(0x00114D14UL));
        module_progress_bar(REG8(0x00114D14UL) <= pct
                                ? (u16)pct : (u16)REG8(0x00114D14UL));
    } else {
        label_percent_left(0x00);
        module_progress_bar(0x0000);
    }
}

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

/* H'23F6AA. Every one of the twenty-eight slots put back to nothing: the
 * H'12-byte block at H'115A4E and the H'10-byte one at H'119F66, then the
 * dozen odds and ends that go with them and the stitch stream. */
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
        const u32 e = (u32)(long)(short)(u16)((u16)((u16)s << 4));

        REG16(0x00119F72UL + e) = 0x0000;
        REG16(0x00119F74UL + e) = 0x0000;
        REG8(0x001158FEUL + e) = 0x32;
        REG8(0x001158FFUL + e) = 0x32;
        REG8(0x00119F68UL + e) = 0x32;
        REG8(0x00119F69UL + e) = 0x32;
        REG8(0x00119F6AUL + e) = 0x5F;
        REG8(0x00115903UL + e) = 0x00;
        REG8(0x00115904UL + e) = 0x24;
        REG8(0x00119F6DUL + e) = 0x32;
        REG8(0x00119F6EUL + e) = 0x32;
        /* H'23F82C. The last three go to H'01, H'5A and H'02 here, where V3
         * leaves all three at nought -- the same three bytes
         * module_state_clear fills the same way. */
        REG8(0x00119F6FUL + e) = 0x01;
        REG8(0x00119F70UL + e) = 0x5A;
        REG8(0x00119F71UL + e) = 0x02;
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

/* H'247EE6 and H'247FBE. The hoop's own outline, drawn as four lines through
 * the corners at H'11EF02: x and y of A, then B, then C at H'11EF0C and D at
 * H'11EF0E. One draws into the front buffer and one into the back. */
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

/* H'23155E and H'2314EC. The two corners of the hoop measured.
 *
 * Both send a run of messages with a wait between each, which is why only
 * the ways they turn back are covered by cases: once a message has gone out,
 * only the link's own interrupt ends the wait.
 */
void module_measure_second(void)
{
    if (!(REG8(0x00110C8FUL) & 0x02)) return;
    if (REG8(0x00104071UL) == 0x04) return;

    while (module_link_quiet() == 0) rom_host_service();

    module_box34_pick(0x01);
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x18;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x06;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x09;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x000FFFF6UL) = 0x00;
    REG8(0x00104071UL) = 0x04;
    module_colours_show();
    /* V3 clears H'104077 and H'100039 here. This build has neither: the
     * store is not in its code and H'100039 is not one of its bytes. */
}

void module_measure_first(void)
{
    if (!(REG8(0x00110C8FUL) & 0x02)) return;
    if (REG8(0x00104071UL) == 0x01) return;
    if (!(REG8(0x00110C8FUL) & 0x01)) { (void)link_claim(0x18); return; }

    while (module_link_quiet() == 0) rom_host_service();

    module_box34_pick(0x00);
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x17;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    if ((u8)(REG8(0x00110CB8UL) & 0xE0) != 0x40) {
        REG8(0x00104071UL) = 0x01;
        module_measure_second();
        (void)link_claim(0x11);
        return;
    }

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x06;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x09;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x000FFFF6UL) = 0x00;
    REG8(0x00104071UL) = 0x01;
    module_colours_show();
    /* V3 clears H'104077 and H'100039 here. This build has neither: the
     * store is not in its code and H'100039 is not one of its bytes. */
}

/* H'229546 and H'22829C. The two ways the hoop's own numbers are shown.
 *
 * The first puts how big the design is -- the two bytes of the slot's block
 * added -- as a percentage in the top right and the weight underneath it,
 * both built in the scratch string at H'11EEF4 with their unit appended.
 *
 * The second is the four numbers of the scaling screen: the two sizes
 * doubled, and two more taken from two hundred, in the four places down the
 * middle and the right.
 */
void module_size_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4));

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
    module_area_save();
}

void module_scale_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4));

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

    int_to_decimal((short)(u16)(0x00C8 -
                       (u16)((u16)REG8(0x00119F6DUL + e) << 1)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_low((const char *)0x0011EEF4UL);

    int_to_decimal((short)(u16)(0x00C8 -
                       (u16)((u16)REG8(0x00119F68UL + e) << 1)),
                   (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    module_label_right_mid((const char *)0x0011EEF4UL);

    module_size_labels((short)across, (short)down);
    /* H'230108. V3 calls its two label routines here -- H'22A206, which
     * writes the speed, and H'22A204, which is one RTS -- and this build
     * calls neither. */
    module_area_save();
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
        (u16)((u16)REG8(0x00115C6EUL) << 4));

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

/* H'231636. The thirteen steps that fetch a run of patterns out of the
 * module and set the machine up to sew them. H'11A349 walks the steps and
 * [which] of one says it is the stitch screen asking rather than the
 * embroidery one.
 *
 * Step nought is the only one that can answer nought: it wants H'110C8F bit
 * 6 up and one of bits 2 and 3 of H'110CDB. Every step after it waits for
 * the link to be quiet and then sends one message; step eight is the one
 * that falls through into step nine rather than ending, which is in the
 * original and is reproduced.
 *
 * Step seven takes the design's number out of H'0FBDF0 and folds it into a
 * page and an offset -- H'1B designs to a page -- and step twelve puts the
 * machine into whichever of the two sewing states the answer to [which]
 * called for.
 */
u8 module_run_fetch(u16 which)
{
    const u8 st = REG8(0x0011A349UL);
    const u32 e12 = (u32)(long)(short)(u16)(
        0x0012 * (u16)REG8(0x00115C6EUL));

    if (st > 0x0C) {
        REG16(0x0011A346UL) = 0x0000;
        REG8(0x0011A349UL) = 0x00;
        return 0x01;
    }

    switch (st) {
    case 0x00:
        if (!(REG8(0x00110C8FUL) & 0x40)) return 0x00;
        if (!(REG8(0x00110CDBUL) & 0x04) &&
            !(REG8(0x00110CDBUL) & 0x08)) return 0x00;
        REG8(0x0011F378UL) = REG8(0x00110CDBUL);
        REG16(0x0011F376UL) = which;
        if (which == 0x0001) module_to_screen_15();
        else                 module_go_sewing();
        module_slots_clear();
        REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) | 0x0020);
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        return 0x01;

    case 0x01: {
        u32 keep[3];
        u8 n;

        if (REG8(0x00110C8FUL) & 0x02) {
            if (REG8(0x00104071UL) == 0x01) REG8(0x0011F379UL) = 0x01;
            else                            REG8(0x0011F379UL) = 0x00;
        } else {
            if (REG8(0x0011F378UL) & 0x04) REG8(0x0011F379UL) = 0x01;
            if (REG8(0x0011F378UL) & 0x08) REG8(0x0011F379UL) = 0x04;
        }

        for (n = 0; n < 3; n++) keep[n] = REG32(0x00115C52UL + 4u * n);
        module_buffers_clear();
        if (REG16(0x0011F376UL) == 0x0001) REG8(0x00110CC2UL) = 0x08;
        else                               REG8(0x00110CC2UL) = 0x04;
        for (n = 0; n < 3; n++) REG32(0x00115C52UL + 4u * n) = keep[n];

        REG8(0x00110CD1UL) = REG8(0x0011F379UL);
        REG8(0x00115A51UL + e12) = REG8(0x0011F379UL);
        REG8(0x00115A53UL + e12) = 0x00;
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;
    }

    case 0x02:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x07;
        REG8(0x00110C8FUL) = (u8)(REG8(0x00110C8FUL) & (u8)~0x40);
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x03:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x04:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x05:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x08;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x06:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x07:
        if (module_link_quiet() == 0) break;
        REG8(0x00115A4EUL + e12) = REG8(0x000FBDF0UL);
        REG8(0x00114D74UL) = (u8)(REG8(0x000FBDF0UL) - REG8(0x000FC1C5UL));
        REG8(0x00114D75UL) = REG8(0x000FBDF0UL);
        while (REG8(0x00115A4EUL + e12) >= 0x1C) {
            REG8(0x00115A4EUL + e12) = (u8)(REG8(0x00115A4EUL + e12) - 0x1B);
            REG8(0x00115A53UL + e12) = (u8)(REG8(0x00115A53UL + e12) + 1);
        }
        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x00110CA9UL) = 0x01;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x08:
        if (module_link_quiet() != 0) {
            REG8(0x0011EEC3UL) = 0x03;
            REG8(0x00115C4FUL) = 0x04;
            link_send_start();
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        /* and straight on into step nine, which is what the original does */
        /* fall through */
    case 0x09:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x02;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x0A:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x0B:
        if (module_link_quiet() == 0) break;
        REG8(0x00110CC1UL) =
            REG8(0x000FBE0CUL + (u32)REG8(0x00115A4EUL + e12));
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    default:
        if (module_link_quiet() == 0) break;
        if (REG16(0x0011F376UL) == 0x0001) {
            REG8(0x00110CC5UL) = 0x00;
            REG8(0x00110CC4UL) = 0xFF;
            REG8(0x0011EF36UL) = 0x01;
            REG8(0x00110CA8UL) = 0x04;   /* H'24108E; V3 writes H'01 */
        } else {
            REG8(0x00110CC5UL) = 0x01;
            REG8(0x00110CC4UL) = 0xFF;
            REG8(0x00110C9BUL) = 0x00;
            REG8(0x00110C9CUL) = 0x01;
        }
        REG16(0x0011A346UL) = 0x0000;
        REG8(0x0011A349UL) = 0x00;
        module_panel_blink(0x00);
        return 0x01;
    }

    module_panel_blink(0x01);
    return 0x01;
}

/* H'22CC56. The marks inside the hoop's rectangle: a dashed cross through
 * the middle, and for two of the hoops something more.
 *
 * The rectangle is worked out the same way H'22CC56 does it, and the middle
 * and the quarter are then plain integer division of the sides. Every dash
 * is a line two pixels long, five apart down the cross and eight apart on
 * the quarter lines.
 *
 * Hoop H'AC gets four more dashed lines, one a quarter in from each side.
 * Hoops H'07 and H'03 get a dashed circle instead, of the quarter's radius:
 * thirty-six chords of five degrees, ten degrees apart, which is why this is
 * the only drawing routine in the machine that needs a sine.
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

/* H'23E93A, and the first half of H'234FA2.
 *
 * The design's rectangle turned by the angle the slot is set to, and the
 * eight points it comes out as put in the twelve words at H'11EF02.
 *
 * The rectangle is the design's size out of the two tables at H'100BEE and
 * H'100C26, scaled by the slot's own two percentages, taken about its centre
 * and turned by *minus* the angle. The turned corners go on the screen at
 * H'73 across and H'9E down with the design's own offset added. Three more
 * points make the little arrow at the far corner that says which way up it
 * is, and H'119F6B mirrors it.
 *
 * Turning leaves corners a pixel out of square, so each pair is compared and
 * one snapped to the other when they differ by exactly one -- eight
 * comparisons in a fixed order, each seeing what the one before it changed.
 *
 * H'234FA2 works this out and then draws it; H'23E93A works it out and stops,
 * which is what the screens that only need to know where the design is call.
 */
void module_design_corners(void)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x00115C6EUL) << 4));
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

    ox = (float)(long)(short)REG16(0x00119F72UL + s16) * (5.0f * 0.0759999976f);
    oy = (float)(long)(short)REG16(0x00119F74UL + s16) * (5.0f * 0.0759999976f);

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
 * It does not run every pass: H'11EF6E counts H'47 of them, or three when
 * H'11EEC4 is down, and only then is there anything to draw. That count is
 * only kept while H'115890 is nought -- with it set the screen has just
 * changed and the outline is wanted at once.
 */
void module_design_outline(void)
{
    if (REG8(0x00115890UL) == 0) {
        if (link_idle3() == 0) { REG8(0x0011EF6EUL) = 0x00; return; }

        /* H'234FEA. There is one wait here, of H'46. V3 has a second and
         * much shorter one of two, chosen by a flag byte (H'114DB0 there,
         * which is H'11EEC4 here) that V2 never reads at all. */
        if (REG8(0x0011EF6EUL) <= 0x46) {
            REG8(0x0011EF6EUL) = (u8)(REG8(0x0011EF6EUL) + 1);
            return;
        }

        REG8(0x0011EF6EUL) = 0x00;
        if (REG8(0x00110CC2UL) == 0x0B) {
            /* H'235018. V3 clears H'10003B as well on the way out of here;
             * V2 branches to the exit straight after the BCLR. */
            REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) & (u8)~0x10);
            return;
        }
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

    REG8(0x00110C8EUL) = (u8)(REG8(0x00110C8EUL) & (u8)~0x10);
    REG8(0x0010003BUL) = 0x00;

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

    module_hoop_outline();
    module_hoop_marks();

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

/* H'23E59E. The whole stream drawn into the back buffer, and the design's
 * corners worked out to go with it. The slot's own block is the one left
 * out. */
void module_stitches_draw(void)
{
    if (REG8(0x0011A34CUL) == 0) return;

    module_area_clear_back();
    module_stitches_walk(0xFF, 0x02, 0x02, (u8)(REG8(0x00115C6EUL) + 1));
    module_design_corners();
}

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
void module_screen_tick(void)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x00115C6EUL) << 4));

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
        box5_draw(REG8(0x00110CC7UL));
        /* V3 draws the percentage here too; this build does not. */
        pause_button_draw(REG8(0x0011F10CUL));
        module_link_wake();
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
        module_area_save();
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

/* H'231560. The twelve steps that set a design going, walked by H'104078.
 *
 * Step nought is the one that decides whether it can start at all: it sends
 * message H'0B, works out from H'0FFFF7 which of five things to do, and only
 * H'08 goes on to the rest. Step one puts the machine on the screen the
 * answer to [which] calls for, and steps two to ten each send one message and
 * count on. Step eleven leaves the machine sewing.
 *
 * Every step but nought and one waits for the link before it sends, which is
 * why the cases only reach the ways this turns back.
 */
u8 module_sew_step(u8 which)
{
    if (REG8(0x00104078UL) > 0x0B) {
        if (module_link_quiet() != 0) REG8(0x00104078UL) = 0x00;
        return 0x01;
    }

    switch (REG8(0x00104078UL)) {
    case 0x00:
        REG8(0x00110CC2UL) = 0x00;
        REG8(0x00104075UL) = module_send_0B();

        if (REG8(0x00110C8FUL) & 0x40) {
            if (REG8(0x00100039UL) != 0) {
                while (module_link_quiet() == 0) rom_host_service();
                module_slots_clear();
                REG8(0x0011EEC3UL) = 0x07;
                REG8(0x00110C8FUL) = (u8)(REG8(0x00110C8FUL) & (u8)~0x40);
                link_send_start();
                while (module_link_quiet() == 0) rom_host_service();
            } else {
                if (REG8(0x00110CDBUL) & 0x04) {
                    if ((REG8(0x00110C8FUL) & 0x01) &&
                        (u8)(REG8(0x00110CB8UL) & 0xE0) == 0x40) {
                        return 0x00;
                    }
                    REG8(0x000FFFF7UL) = 0x10;
                }
                if (REG8(0x00110CDBUL) & 0x08) return 0x00;
            }
        }

        if (REG8(0x00100039UL) != 0) REG8(0x000FFFF7UL) = 0x08;
        if (REG8(0x00100039UL) == 0) {
            const u8 v = REG8(0x0010003AUL);

            if (v >= 0x01 && v <= 0x03) REG8(0x000FFFF7UL) = 0x10;
            if (REG8(0x00110CCFUL) != 0) REG8(0x000FFFF7UL) = 0x10;
        }

        if (REG8(0x000FFFF7UL) == 0x01) return 0x00;
        if (REG8(0x000FFFF7UL) == 0x02) return 0x00;
        if (REG8(0x000FFFF7UL) == 0x04) {
            module_buffers_clear();
            module_go_settings();
            return 0x01;
        }
        if (REG8(0x000FFFF7UL) == 0x08) {
            REG8(0x0011F352UL) = which;
            REG8(0x0011EF36UL) = 0x00;
            REG8(0x0010003BUL) = 0x01;
            REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
            return 0x01;
        }
        if (REG8(0x000FFFF7UL) == 0x10) {
            module_buffers_clear();
            module_go_settings();
            return 0x01;
        }
        break;

    case 0x01: {
        u32 keep[3];
        u8 n;

        for (n = 0; n < 3; n++) keep[n] = REG32(0x00115C52UL + 4u * n);
        module_buffers_clear();
        if (REG8(0x0011F352UL) == 0x01) module_to_screen_15();
        else                            module_go_sewing();
        for (n = 0; n < 3; n++) REG32(0x00115C52UL + 4u * n) = keep[n];

        if ((REG8(0x00110C8FUL) & 0x02) && REG8(0x00104071UL) != 0x01) {
            REG8(0x00110CD1UL) = 0x00;
            REG8(0x00115A51UL + module_slot12()) = 0x00;
        } else {
            REG8(0x00110CD1UL) = 0x01;
            REG8(0x00115A51UL + module_slot12()) = 0x01;
        }
        REG8(0x00115A53UL + module_slot12()) = 0x00;

        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;
    }

    case 0x02:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x03:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x04:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x08;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x05:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x06:
        if (module_link_quiet() == 0) break;
        REG8(0x00114D74UL) = (u8)(REG8(0x000FBDF0UL) - REG8(0x000FC1C5UL));
        REG8(0x00114D75UL) = REG8(0x000FBDF0UL);

        if (REG8(0x00100039UL) == 0) {
            REG8(0x00115A4EUL + module_slot12()) = REG8(0x000FBDF0UL);
        } else {
            REG8(0x00115A4EUL + module_slot12()) = REG8(0x00100039UL);
            if (REG8(0x00115A51UL + module_slot12()) == 0) {
                REG8(0x00115A4EUL + module_slot12()) =
                    (u8)(REG8(0x00115A4EUL + module_slot12()) + REG8(0x00114D74UL));
            }
        }

        while (REG8(0x00115A4EUL + module_slot12()) >= 0x1C) {
            REG8(0x00115A4EUL + module_slot12()) = (u8)(REG8(0x00115A4EUL + module_slot12()) - 0x1B);
            REG8(0x00115A53UL + module_slot12()) = (u8)(REG8(0x00115A53UL + module_slot12()) + 1);
        }

        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x00110CA9UL) = 0x01;
        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x07:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4FUL) = 0x04;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x08:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x02;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x09:
        if (module_link_quiet() == 0) break;
        REG8(0x0011EEC3UL) = 0x04;
        REG8(0x0011EEC4UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x0A:
        if (module_link_quiet() == 0) break;
        REG8(0x00110CC1UL) =
            REG8(0x000FBE0CUL + (u32)REG8(0x00115A4EUL + module_slot12()));
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    default:
        if (module_link_quiet() == 0) break;
        if (REG8(0x0011F352UL) == 0x01) {
            REG8(0x00110CC5UL) = 0x00;
            REG8(0x00110CC4UL) = 0xFF;
            /* H'23B14C. V3 asks H'100039 first -- a byte this build has not
             * got -- and puts H'01 in H'110CA8 rather than H'04. */
            REG8(0x0011EF36UL) = 0x01;
            REG8(0x00110CA8UL) = 0x04;
        } else {
            REG8(0x00110CC5UL) = 0x01;
            REG8(0x00110CC4UL) = 0xFF;
            REG8(0x00110C9BUL) = 0x00;
            REG8(0x00110C9CUL) = 0x01;
            /* H'23B17E. V3 greys box ten here; this build does not. */
        }
        REG8(0x00104078UL) = 0x00;
        module_panel_blink(0x00);
        return 0x01;
    }

    module_panel_blink(0x01);
    return 0x01;
}

/* H'231786. The run through one colour, seven steps of it.
 *
 * H'0FFFF8 says which step, and the whole walk is one call: each step ends
 * by servicing the host and blinking the panel, and then, while the step
 * number is still under seven, the walk goes round again. Only the eighth
 * step ends the call the ordinary way -- every other way out is a turn
 * back near the top, so those are the ways the cases can reach.
 *
 * Steps three to six carry a counter of their own, E3 in the original,
 * which step two puts to nought. It marks the hitbox for the colour in
 * hand at ten and unmarks it at twenty, so the box winks while the wait
 * goes on. A call that starts at step three or later finds the counter
 * holding whatever the caller left in the register; nothing reaches those
 * steps without going through step two first.
 *
 * Two things step six does cannot be seen from outside it. The bar and
 * the percentage are drawn and then painted over by the slots being
 * cleared and the colours shown again, so the sum that works the
 * percentage out is only pinned down where H'231A0A draws it last. And
 * the store into H'100039 is dead: the colour check on the next line
 * writes the same byte itself.
 */
void module_colour_run(void)
{
    u16 tick = 0;                    /* E3, put to nought by step two */

    if (REG8(0x00110C8FUL) & 0x02) {
        REG8(0x000FFFF4UL) = (REG8(0x00104071UL) == 0x01)
                                 ? REG8(0x000FFFF4UL)
                                 : REG8(0x000FFFF5UL);
    } else {
        REG8(0x000FFFF4UL) = REG8(0x000FFFF4UL);
        if (!(REG8(0x00110C8FUL) & 0x01)) return;
    }

    /* V3 has fifteen more instructions before the walk starts, none of them
     * here: it turns back when bit 2 of H'110C8D is up and H'104071 is 4,
     * claiming the link as it goes, and again when H'115A4E is nought. This
     * build goes straight to the step. */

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
                    module_panel_blink(0x00);
                    return;
                }
                if (REG8(0x00114D14UL) == 0x64 ||
                    REG8(0x000FFFF4UL) >= 0x0F) {
                    REG8(0x000FFFF8UL) = 0x00;
                    module_panel_blink(0x00);
                    (void)link_claim(
                        (u8)(REG8(0x00104071UL) == 0x01 ? 0x11 : 0x1F));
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
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                const u8 which = REG8(0x00104071UL);

                if (which == 0x01) {
                    REG8(0x00110CDBUL) |= 0x04;
                    REG8(0x00110CDBUL) &= (u8)~0x08;
                } else if (which == 0x04) {
                    REG8(0x00110CDBUL) &= (u8)~0x04;
                    REG8(0x00110CDBUL) |= 0x08;
                } else {
                    REG8(0x00110CDBUL) &= (u8)~0x08;
                    REG8(0x00110CDBUL) &= (u8)~0x04;
                }
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4FUL) = 0x07;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x04) {
            /* V3 puts H'11F534 down and clears bit 6 of H'110CC7 on the way
             * into this step. Neither is here. */
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                module_start_step(0x0A);
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x05) {
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            /* No wait on the link here: the colour's own walk is asked to
             * step on for as long as it has anywhere to go. */
            if (REG8(0x000FFFF8UL) != 0x00) module_start_step(0x05);
            else REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
        } else if (st == 0x06) {
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x000FFFF4UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                u8 pct;

                if (REG8(0x00110C8FUL) & 0x02) {
                    if (REG8(0x00104071UL) == 0x01)
                        REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) + 1);
                    else
                        REG8(0x000FFFF5UL) = (u8)(REG8(0x000FFFF5UL) + 1);
                } else {
                    REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) + 1);
                }
                REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) + 1);
                module_colours_show();

                /* Fifteen colours make the whole of it, so the count is
                 * turned into a percentage the same way the bar wants it.
                 * The multiply is a byte one and the divide a signed word
                 * one, which is why the product is read back as a word. */
                pct = (u8)(short)((long)(short)(u16)
                          ((u16)REG8(0x000FFFF4UL) * (u16)0x0064) /
                          (short)0x000F);

                module_progress_bar(
                    (u16)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                   : pct));
                label_percent_left(
                    (u8)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                  : pct));

                REG8(0x000FFFF6UL) = 0x00;
                /* V3 clears H'100035 here, then empties the slots, presses
                 * the strip back to the colour it keeps in H'100039 and
                 * shows the colours again -- eight instructions and five
                 * calls. This build reads the same byte instead of clearing
                 * it and only raises H'11F102 when it is set. */
                if (REG8(0x00104075UL) != 0x00) REG8(0x0011F102UL) = 0x01;
                REG8(0x0011F332UL) = 0x00;
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else {
            /* H'2319D6. V3 steps the walk on here; this build does not, so
             * a step past six stays where it is. */
            (void)st;
        }

        rom_host_service();
        module_panel_blink(0x01);
        if (REG8(0x000FFFF8UL) < 0x07) continue;

        if (REG8(0x000FFFF7UL) == 0x01) {
            if (module_slot_is_plain() == 0x00) REG8(0x000FFFF7UL) = 0x08;
        } else {
            REG8(0x000FFFF7UL) = 0x08;
        }
        module_panel_blink(0x00);
        REG8(0x000FFFF8UL) = 0x00;
        link_line_release();
        return;
    }
}

/* H'231A0A. The colour taken back again, and the two walks that do it.
 *
 * H'110CDD picks between them. With it up the whole run is given up: nine
 * steps that put the counts, the boxes and the bar back to nothing and then
 * drop the flag. With it down only the last colour is taken back, and that
 * is eleven steps -- the same opening, then a walk down the row of boxes
 * unlighting them one at a time, with a count of H'7530 turns of the loop
 * between one box and the next so the row unwinds at a pace the eye can
 * follow.
 *
 * The short walk is the one no case can run through: its own step sends a
 * message and the step after it waits for the reply, which only the link's
 * own interrupt brings. The steps that can be reached are the turns back
 * near the top and the runs that reach the last step without sending.
 *
 * The counter the walk unwinds on is ER3 in the original, put to nought by
 * the step before it; a call that starts at the walk itself finds whatever
 * the caller left there.
 */
void module_colour_back(void)
{
    u32 spin = 0;                    /* ER3, put to nought by step five */
    u8  box;                         /* R4L */
    u8  pct;                         /* R4H */

    if (REG8(0x00110C8FUL) & 0x02) {
        REG8(0x000FFFF4UL) = (REG8(0x00104071UL) == 0x01)
                                 ? REG8(0x000FFFF4UL)
                                 : REG8(0x000FFFF5UL);
    } else {
        REG8(0x000FFFF4UL) = REG8(0x000FFFF4UL);
        if (!(REG8(0x00110C8FUL) & 0x01)) return;
    }

    if (REG8(0x00110CDDUL) != 0x00) {
        /* The whole run given up. */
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
                if (module_fault_report(0x83) == 0x00) {
                    REG8(0x000FFFF8UL) = 0x00;
                    REG8(0x00110CB8UL) = 0x00;
                    REG8(0x00110CDDUL) = 0x00;
                    return;
                }
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            } else if (st == 0x03) {
                if (REG8(0x00110CC2UL) == 0x07 && REG8(0x00115890UL) == 0x00) {
                    if (REG8(0x0011F330UL) == 0x00) {
                        REG8(0x000FFFF8UL) = 0x00;
                        REG8(0x00110CB8UL) = 0x00;
                        REG8(0x00110CDDUL) = 0x00;
                        return;
                    }
                    REG8(0x0011F102UL) = 0x01;
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
                key_and_diag();
                screen_dispatch();
                service_tick();
            } else if (st == 0x04) {
                module_screen_tick();
                key_and_diag();
                screen_dispatch();
                service_tick();
                if (REG8(0x0011F102UL) == 0x00)
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            } else if (st == 0x05) {
                if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                    REG8(0x0011EEC3UL) = 0x03;
                    REG8(0x00115C4FUL) = 0x01;
                    link_send_start();
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
            } else if (st == 0x06) {
                if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                    REG8(0x00100039UL) = 0x00;
                    for (box = 0x05; box <= 0x13; box = (u8)(box + 1))
                        hitbox_paint((u16)box, 0x00);
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);

                    if (REG8(0x00110C8FUL) & 0x02) {
                        if (REG8(0x00104071UL) == 0x01)
                            REG8(0x000FFFF4UL) = 0x00;
                        else
                            REG8(0x000FFFF5UL) = 0x00;
                    } else {
                        REG8(0x000FFFF4UL) = 0x00;
                    }
                    REG8(0x000FFFF4UL) = 0x00;
                    REG8(0x000FFFF6UL) = 0x00;
                }
            } else if (st == 0x07) {
                if (module_link_quiet()) {
                    pct = (u8)(short)((long)(short)(u16)
                              ((u16)REG8(0x000FFFF4UL) * (u16)0x0064) /
                              (short)0x000F);
                    module_progress_bar((u16)pct);
                    label_percent_left(pct);
                    if (REG8(0x00104075UL) != 0x00) REG8(0x0011F102UL) = 0x01;
                    REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                }
            }

            module_panel_blink(0x01);
            rom_host_service();
            if (REG8(0x000FFFF8UL) < 0x08) continue;

            REG8(0x000FFFF8UL) = 0x00;
            module_panel_blink(0x00);
            REG8(0x00110CB8UL) = 0x00;
            REG8(0x00110CDDUL) = 0x00;
            link_line_release();
            REG8(0x000FFFF7UL) = 0x04;
            return;
        }
    }

    /* Only the last colour taken back. */
    if (REG8(0x000FFFF4UL) == 0x00) return;
    if (REG8(0x000FFFF6UL) == 0x00) return;
    if (REG8(0x000FFFF6UL) > REG8(0x000FFFF4UL)) return;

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
            if (module_fault_report(0x83) == 0x00) {
                REG8(0x000FFFF8UL) = 0x00;
                return;
            }
            REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
        } else if (st == 0x03) {
            if (REG8(0x00110CC2UL) == 0x07 && REG8(0x00115890UL) == 0x00) {
                if (REG8(0x0011F330UL) == 0x00) {
                    REG8(0x000FFFF8UL) = 0x00;
                    return;
                }
                REG8(0x0011F102UL) = 0x01;
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
            key_and_diag();
            screen_dispatch();
            service_tick();
        } else if (st == 0x04) {
            module_screen_tick();
            key_and_diag();
            screen_dispatch();
            service_tick();
            if (REG8(0x0011F102UL) == 0x00)
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
        } else if (st == 0x05) {
            if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                REG8(0x0011EEC3UL) = 0x05;
                REG8(0x0011EEC4UL) = 0x0C;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
                spin = 0;
            }
        } else if (st == 0x06) {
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
                if (REG8(0x00110C8FUL) & 0x02) {
                    if (REG8(0x00104071UL) == 0x01)
                        REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) - 1);
                    else
                        REG8(0x000FFFF5UL) = (u8)(REG8(0x000FFFF5UL) - 1);
                } else {
                    REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) - 1);
                }
                REG8(0x000FFFF4UL) = (u8)(REG8(0x000FFFF4UL) - 1);
                REG8(0x000FFFF6UL) = 0x00;
            }
        } else if (st == 0x07) {
            if (REG8(0x0011EEC0UL) == 0x00 && REG8(0x0011EED8UL) == 0x00) {
                REG8(0x0011EEC3UL) = 0x03;
                REG8(0x00115C4FUL) = 0x02;
                link_send_start();
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x08) {
            if (module_link_quiet()) {
                REG8(0x00100039UL) = 0x00;
                module_start_step(0x0A);
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        } else if (st == 0x09) {
            if (REG8(0x000FFFF8UL) != 0x00) module_start_step(0x05);
            else REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
        } else if (st == 0x0A) {
            if (module_link_quiet()) {
                pct = (u8)(short)((long)(short)(u16)
                          ((u16)REG8(0x000FFFF4UL) * (u16)0x0064) /
                          (short)0x000F);
                module_progress_bar(
                    (u16)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                   : pct));
                label_percent_left(
                    (u8)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                  : pct));
                REG8(0x000FFFF7UL) = 0x04;
                if (REG8(0x00104075UL) != 0x00) REG8(0x0011F102UL) = 0x01;
                REG8(0x000FFFF8UL) = (u8)(REG8(0x000FFFF8UL) + 1);
            }
        }

        rom_host_service();
        module_panel_blink(0x01);
        if (REG8(0x000FFFF8UL) < 0x0B) continue;

        REG8(0x000FFFF8UL) = 0x00;
        module_panel_blink(0x00);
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
        /* V3 puts H'08 in H'110D23 here, asks module_fault_report about H'80
         * and H'82, and puts the panel away before it goes. None of that is
         * in this build: H'22F60A goes straight to the two walks. */
        message_show_held(index);
        if (module_sew_step((u8)value) != 0) return;
        if (module_run_fetch(value) != 0) return;
        REG8(0x00110CA8UL) = 0x01;
        screen_switch(0x15, 0x01, 0x00);
        return;

    case 0x0002:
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
        message_show_held(index);
        module_colour_back();
        return;

    case 0x0015:
        /* The same three things missing here as in box one, and the panel is
         * not put away either -- H'22F6AE. */
        message_show_held(index);
        if (module_sew_step((u8)value) != 0) return;
        if (module_run_fetch(value) != 0) return;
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
        if (module_colour_check((u8)value) != 0) return;
        module_lit_box(index);
        module_colours_show();
        module_start_step(0x09);
        return;
    }
}


/* H'23443C. The bare half of H'242D46's question: whether the hardware state
 * at H'FFFEC0 is one of the two that will take a message. No claim on the
 * link and nothing else looked at -- the screens that only want to know
 * whether the machine is running call this one. */
u8 module_machine_running(void)
{
    const u8 state = REG8(0x00FFFEC0UL);

    if (state == 0x04 || state == 0x06) return 0x01;
    return 0x00;
}

/* H'2278FE. Screen H'24's press: the design turned and mirrored.
 *
 * Three boxes. H'01 and H'02 send the module the same message with one bit
 * of H'115C4C between them -- the turn is bit 7 -- and light the matching
 * arrow. H'19 is the way out, to screen H'23.
 *
 * H'114D6D counts the presses and H'114D6E says which of the two codes goes
 * into H'115C4C before the bit is put on it.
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
        if (module_machine_running() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x0011EEC3UL) = (u8)(REG8(0x0011EEC3UL) + 1);
        REG8(0x00115C4CUL) = (u8)(REG8(0x00114D6EUL) != 0 ? 0x0A : 0x01);
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C4EUL) = 0x01;
        REG8(0x00115C4CUL) = (u8)(REG8(0x00115C4CUL) & 0x3F);
        link_send_start();
        REG8(0x00110CC9UL) = 0x01;
        module_arrow_fwd_2(0x01);
        return;
    }

    if (value == 0x0002) {
        if (module_machine_running() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x0011EEC3UL) = (u8)(REG8(0x0011EEC3UL) + 1);
        REG8(0x00115C4CUL) = (u8)(REG8(0x00114D6EUL) != 0 ? 0x0A : 0x01);
        REG8(0x0011EEC3UL) = 0x03;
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
        if (REG8(0x00110CBDUL) < 0x3C) {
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

/* Screen H'23's own pause, which box seven is and nothing else reaches.
 * V3 has this shared as the tail of box six as well, for when the link is
 * busy; here box six has no such tail. */
static void module_panel_pause(void)
{
    REG8(0x00110CB1UL) = 0x00;
    REG8(0x00110CC5UL) = 0x01;
    if (module_home_request() != 0) return;
    module_pause_toggle();
}

/* H'227640, the key that starts the sewing. A routine of its own
 * because box one falls into it: with the link busy, the way out
 * runs this instead, which is the shared-tail trick the ROM uses
 * all over this cluster. V3 has the same trick here but the other
 * way up, its box six falling into box seven. */
static void module_panel_start(u16 index)
{                  /* H'227640, V3's box one */
        message_show_held(index);

        if (REG8(0x00110CDEUL) != 0) { module_link_lost(); return; }
        if (REG8(0x00110CCFUL) != 0 || REG8(0x00110CCDUL) != 0) {
            module_reset_walk();
            return;
        }

        REG8(0x00110CC5UL) = 0x00;
        (void)module_home_request();
        if (module_fault_report(0x81) != 0) return;
        if (module_fault_report(0x84) != 0) return;

        REG8(0x00110CC9UL) = 0x00;
        REG8(0x00115A51UL + module_slot12()) = REG8(0x00110CD1UL);
        REG8(0x00115A53UL + module_slot12()) =
            (u8)((u16)REG8(0x00110CC0UL) / 0x1B);
        REG8(0x0011F10CUL) = 0x00;

        if (REG8(0x00FFFEC6UL) == 0) {
            if (REG8(0x00110CD1UL) == 0x01) {
                REG8(0x00110CC2UL) = 0x03;
                screen_switch(0x14, 0x01, 0x00);
            } else {
                REG8(0x00110CC2UL) = 0x02;
                screen_switch(0x13, 0x01, 0x00);
            }
            REG8(0x00110CB2UL) = 0x01;
            if (REG8(0x00110CCCUL) == 0) REG8(0x00110CDFUL) = 0x01;
        } else {
            REG8(0x00110CBEUL) = 0x02;
        }
}

/* H'22EBCC. Screen H'23's press: the module's sewing panel, seven boxes.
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
 */
void module_panel_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0007, &value, &index) != 0x03) return;

    REG8(0x00110CC2UL) = 0x04;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0006) return;

    if (value == 0x0001) {                  /* H'22EC54, V3's box six */
        message_show_held(index);

        if (REG8(0x00110CDEUL) != 0) return;

        REG8(0x00110CC5UL) = 0x00;
        (void)module_home_request();
        REG8(0x00110CC9UL) = 0x00;
        REG8(0x00110CC2UL) = 0x00;
        REG8(0x0011F10CUL) = 0x00;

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
        return;
    }

    if (value == 0x0002) {                  /* H'227640, V3's box one */
        module_panel_start(index);
        return;
    }

    if (value == 0x0003) {                  /* H'22EE18, V3's box two */
        message_show_held(index);

        if (module_machine_running() == 0) return;
        REG8(0x00110CB1UL) = 0x00;
        if (module_hoop_fits() == 0) return;
        if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return; }

        module_colour_step_service();
        REG8(0x00110CC5UL) = 0x01;
        if (module_home_request() != 0) return;

        if (module_link_quiet()) {
            REG8(0x00115C4CUL) = 0x01;
            REG8(0x00115C4EUL) = 0x01;
            REG8(0x00115C4CUL) =
                (u8)((u8)(REG8(0x00115C4CUL) & 0x7F) | 0x40);
            link_send_start();
        }
        return;
    }

    if (value == 0x0004) {                  /* H'22EF04, V3's box three */
        message_show_held(index);

        if (module_machine_running() == 0) return;
        if (module_hoop_fits() == 0) return;
        if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return; }

        module_colour_step_service();
        REG8(0x00110CC5UL) = 0x01;
        if (module_home_request() != 0) return;

        if (module_link_quiet()) {
            REG8(0x00115C4CUL) = 0x01;
            REG8(0x00115C4EUL) = 0x01;
            REG8(0x00115C4CUL) = (u8)(REG8(0x00115C4CUL) | 0xC0);
            link_send_start();
        }
        return;
    }

    if (value == 0x0005) {                  /* H'22EFE6, V3's box four */
        message_show_held(index);

        REG8(0x00110CB1UL) = 0x00;
        if (module_hoop_fits() == 0) return;
        if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return; }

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
        box5_draw(REG8(0x00110CC7UL));
        return;
    }

    if (value == 0x0007) {                  /* H'2278F2 */
        module_panel_pause();
        return;
    }
}

/* V3 has a screen H'10 for the module at H'227DA8 -- twenty-five arms, all
 * of them stubs -- reached only from its screen H'4E. This build's screen
 * table has no H'4E, so the screen is not here.
 */


/* H'22F7F0. The size the hoop is being held to, brought down to the slot's
 * own when the slot is the smaller.
 *
 * H'11EF29 and H'11EF2A are the width and the height in hand, and the slot's
 * pair at H'119F66 sits beside them. Either of the slot's being under the one
 * in hand is enough; a slot whose word at H'119F72 is nought is not one that
 * can be measured and is left alone. What it sets is the module's own action
 * code H'0A, and it puts bit 3 of H'11EEC4 down -- the bit a hoop nudge puts
 * up, so this is the other half of that pair.
 */
void module_size_shrink(void)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4));

    if (REG8(0x001158FEUL + e) >= REG8(0x0011EF29UL) &&
        REG8(0x001158FFUL + e) >= REG8(0x0011EF2AUL)) {
        return;
    }
    if (REG16(0x00119F72UL + e) == 0x0000) return;

    REG8(0x00115C49UL) = 0x0A;
    REG8(0x0011EEC4UL) &= (u8)~0x08;
    REG8(0x0011EF29UL) = REG8(0x001158FEUL + e);
    REG8(0x0011EF2AUL) = REG8(0x001158FFUL + e);
}

/* The five bytes H'233E56 keeps its copy of, taken from the slot in hand. */
static void module_slot_snapshot(void)
{
    const u8  s = REG8(0x00115C6EUL);
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)s << 4));

    REG8(0x0011EF36UL) = REG8(0x001158FEUL + e);
    REG8(0x0011EF22UL) = REG8(0x001158FFUL + e);
    REG8(0x0011EF23UL) = REG8(0x00115903UL + e);
    REG8(0x0011EF24UL) = REG8(0x00115904UL + e);
    REG8(0x0011EF25UL) = s;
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

static u32 module_slot16(void)
{
    return (u32)(long)(short)(u16)((u16)((u16)REG8(0x00115C6EUL) << 4));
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
    if (module_home_request() != 0) return 0x00;
    if (module_fault_report(0x82) != 0) return 0x00;
    return 0x01;
}

/* H'226568. Screen H'16's press: the two percentages and the two pairs.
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

    case 0x0008:                            /* H'22E2AA, V3's H'0C */
        if (module_home_request() != 0) return;
        if (module_fault_report(0x82) != 0) return;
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
        REG8(0x00110CC8UL) = 0x01;
        pattern_mark_ready();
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

    case 0x0009: module_pair_down(0x00119F68UL, 0x00119F69UL, 0x02); break;
    case 0x000A: module_pair_middle(0x00119F68UL, 0x00119F69UL, 0x02); break;
    case 0x000B: module_pair_up(0x00119F68UL, 0x00119F69UL, 0x02); break;

    case 0x000C: module_pair_down(0x00119F6DUL, 0x00119F6EUL, 0x03); break;
    case 0x000D: module_pair_middle(0x00119F6DUL, 0x00119F6EUL, 0x03); break;
    case 0x000E: module_pair_up(0x00119F6DUL, 0x00119F6EUL, 0x03); break;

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
 * asked: four of its bytes and the slot number itself, against the copy at
 * H'11EF36.
 *
 * H'110CA9 up is an answer of yes whatever the bytes say, and it is put down
 * on the way past. Bit 0 of H'110CDB goes up every time, answer or no.
 *
 * The original writes the five-byte copy out six times over, once at the end
 * of each of the six ways to answer yes; here it is one helper called six
 * times, which is the same five stores in the same order.
 */
u8 module_slot_changed(void)
{
    const u8  s = REG8(0x00115C6EUL);
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)s << 4));

    REG8(0x00110CDBUL) |= 0x01;

    if (REG8(0x00110CA9UL) != 0) {
        REG8(0x00110CA9UL) = 0x00;
        module_slot_snapshot();
        return 0x01;
    }

    if (REG8(0x001158FEUL + e) != REG8(0x0011EF36UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x001158FFUL + e) != REG8(0x0011EF22UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00115903UL + e) != REG8(0x0011EF23UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00115904UL + e) != REG8(0x0011EF24UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x0011EF25UL) != s) {
        module_slot_snapshot();
        return 0x01;
    }
    return 0x00;
}


/* Every arm's way in: the module has to be home, and for most of them the
 * link has to be idle and nothing outstanding. */
static u8 module_sizes_ready(u8 claim_on_walk, u8 with_faults)
{
    if (module_home_request() != 0) return 0x00;

    if (claim_on_walk && REG8(0x00110CCFUL) != 0) {
        link_claim(0x07);
        return 0x00;
    }
    if (with_faults) {
        if (module_fault_report(0x80) != 0) return 0x00;
        if (module_fault_report(0x82) != 0) return 0x00;
        if (module_nothing_to_report() == 0) return 0x00;
    }
    return 0x01;
}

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

/* H'22C86C and H'22CBF6. One step down or up, both bytes together, with the
 * ends of the range tested on each byte before either moves. */
static void module_size_step(u8 up)
{
    const u32 slot = module_slot16();
    const u32 a = 0x001158FEUL + slot;
    const u32 b = 0x001158FFUL + slot;

    if (up) {
        if (REG8(a) >= 0x64 || REG8(b) >= 0x64) return;
    } else {
        if (REG8(a) <= 0x0A || REG8(b) <= 0x0A) return;
    }
    if (module_link_quiet() == 0) return;

    REG8(0x00110C8EUL) |= 0x10;
    REG8(a) = (u8)(REG8(a) + (up ? 1 : -1));
    REG8(b) = (u8)(REG8(b) + (up ? 1 : -1));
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

/* H'225D62 upwards, nine of them. The pad: the same message every time with
 * the direction in H'115C49, H'01 to H'08 round the compass. */
static void module_hoop_step(u8 direction)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = direction;
    REG8(0x0011EEC4UL) = (u8)(REG8(0x0011EEC4UL) + 1);
    if (REG8(0x00114D6BUL) != 0) REG8(0x0011EEC4UL) |= 0x01;
    REG8(0x0011EEC4UL) &= (u8)~0x08;
    REG8(0x00110C8EUL) |= 0x01;
    REG8(0x00110C8EUL) |= 0x10;
    link_send_start();
    if (REG8(0x00114D6BUL) != 0) REG8(0x00114D6CUL) = 0x01;
}

/* H'226240. The centre of the pad, direction H'09. Not module_hoop_home,
 * which is the ROM's own routine and something else entirely. It counts nothing and
 * sets nothing afterwards, which is the whole of how it differs. */
static void module_hoop_centre(void)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = 0x09;
    REG8(0x0011EEC4UL) &= (u8)~0x08;
    REG8(0x00110C8EUL) |= 0x01;
    REG8(0x00110C8EUL) |= 0x10;
    link_send_start();
}

/* H'22C6F2, H'22C75C and H'22C7E4. Three keys that each raise one bit of
 * H'11A346. The first does not ask about faults; the other two do. */
static void module_sizes_flag(u8 bit, u8 with_faults)
{
    if (module_home_request() != 0) return;
    if (REG8(0x00110CCFUL) != 0) { link_claim(0x07); return; }
    if (with_faults) {
        if (module_fault_report(0x80) != 0) return;
        if (module_nothing_to_report() == 0) return;
    }
    if (module_link_quiet() == 0) return;

    REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) | (u16)(1u << bit));
}

/* H'225BD8 and H'225C60. Two keys that hand the module a job number. */
static void module_sizes_job(u8 job)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;
    if (REG8(0x00110C9CUL) != 0) return;

    REG8(0x00110C93UL) = 0x01;
    REG8(0x00115C48UL) = job;
}

void module_hoop_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0019, &value, &index) != 0x03) return;

    /* V3 turns 5, 6 and 7 away here. This one only leaves the message out. */
    if (value != 0x0005) message_show_held(index);
    REG8(0x00110CC2UL) = 0x08;
    if (module_busy() != 0) return;

    if ((u16)(value - 0x0005) > 0x0065) return;

    switch (value) {
    case 0x0005:                            /* H'22D6FA */
        if (REG8(0x00110CCFUL) != 0) { link_claim(0x07); return; }
        if (module_sizes_ready(0x00, 0x01) == 0) return;
        if (module_link_quiet() == 0) return;
        {
            const u32 a = 0x00115903UL + module_slot16();

            REG8(a) = (u8)(REG8(a) == 0x01 ? 0x00 : 0x01);
            module_box4_press(REG8(a));
            module_size_touched();
            REG8(0x00110C8EUL) |= 0x10;
        }
        return;

    case 0x000E:                            /* H'22C7E4 */
        module_sizes_flag(2, 0x01);
        return;

    case 0x0010:                            /* H'225B58 */
        if (module_home_request() != 0) return;
        if (REG8(0x00110CCFUL) != 0) return;
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_link_quiet() == 0) return;

        embroidery_panel_save();
        REG8(0x00110CA8UL) = 0x06;
        screen_switch(0x37, 0x01, 0x00);
        pattern_mark_ready();
        return;

    case 0x0019:                            /* H'2264DE */
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_link_quiet() == 0) return;

        screen_switch(0x23, 0x01, 0x00);
        embroidery_panel_save();
        REG8(0x00110CA8UL) = 0x03;
        REG8(0x00110CBDUL) = 0x00;
        REG8(0x00110CC8UL) = 0x01;
        pattern_mark_ready();
        return;

    case 0x0056:                            /* H'2255CA */
        if (REG8(0x00110CA8UL) != 0) return;
        if (module_home_request() != 0) return;
        if (REG8(0x00110CCFUL) != 0) { link_claim(0x07); return; }
        if (module_fault_report(0x80) != 0) return;
        if (module_nothing_to_report() == 0) return;

        REG8(0x00110C8EUL) &= (u8)~0x01;
        REG8(0x00110C8EUL) &= (u8)~0x02;
        embroidery_panel_save();
        screen_switch(0x16, 0x01, 0x00);
        REG8(0x00110CA8UL) = 0x02;
        return;

    case 0x0057:                            /* H'225616, the one that sews */
        if (REG8(0x00110CCFUL) != 0) { module_reset_walk(); return; }
        if (module_home_request() != 0) return;
        /* V3 asks about H'84 as well; this build does not. */
        if (module_fault_report(0x81) != 0) return;

        pattern_slot_begin();
        REG8(0x00115A51UL + module_slot12()) = REG8(0x00110CD1UL);
        REG8(0x00115A53UL + module_slot12()) =
            (u8)((u16)REG8(0x00110CC0UL) / 0x1B);

        /* V3 sends message 1 here first, when the link is quiet and there is
         * something to send. This build goes straight on. */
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
        return;

    case 0x0058: module_sizes_flag(1, 0x00); return;   /* H'22C6F2 */
    case 0x0059: module_sizes_flag(0, 0x01); return;   /* H'22C75C */

    case 0x005A:                            /* H'22C86C */
        if (module_sizes_ready(0x01, 0x01) == 0) return;
        module_size_step(0x00);
        return;

    case 0x005B:                            /* H'225860 */
        if (module_sizes_ready(0x00, 0x01) == 0) return;
        module_size_middle();
        return;

    case 0x005C:                            /* H'22CBF6 */
        if (module_sizes_ready(0x01, 0x01) == 0) return;
        module_size_step(0x01);
        return;

    case 0x005D: module_sizes_job(0x03); return;       /* H'225BD8 */
    case 0x005E: module_sizes_job(0x02); return;       /* H'225C60 */

    case 0x005F:                            /* H'225CD6 */
        if (module_home_request() != 0) return;
        if (module_can_talk() == 0) return;
        if (REG8(0x00110CD0UL) == 0) module_talk_end();
        if (REG8(0x00110C9CUL) != 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00110CAAUL) = 0x01;
        REG8(0x00110C93UL) = 0x01;
        REG8(0x00115C46UL) = 0x01;
        REG8(0x00115C48UL) = 0x01;
        REG8(0x00110CB1UL) = 0x00;
        return;

    case 0x0060:                            /* H'225D62, V3's H'0C */
        if (module_home_request() != 0) return;
        if (module_fault_report(0x82) != 0) return;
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

    /* The pad, H'61 to H'69, in the order the ROM numbers the directions. */
    case 0x0062: module_hoop_step(0x01); return;       /* H'225E8A */
    case 0x0063: module_hoop_step(0x02); return;       /* H'225F12 */
    case 0x0066: module_hoop_step(0x03); return;       /* H'226022 */
    case 0x0069: module_hoop_step(0x04); return;       /* H'2261B8 */
    case 0x0068: module_hoop_step(0x05); return;       /* H'226130 */
    case 0x0067: module_hoop_step(0x06); return;       /* H'2260A8 */
    case 0x0064: module_hoop_step(0x07); return;       /* H'225F9A */
    case 0x0061: module_hoop_step(0x08); return;       /* H'225E02 */
    case 0x0065: module_hoop_centre();    return;      /* H'226240 */

    case 0x006A:                            /* H'22D820 */
        if (REG8(0x00110CCFUL) != 0) { link_claim(0x07); return; }
        if (module_sizes_ready(0x00, 0x01) == 0) return;
        if (module_link_quiet() == 0) return;
        if (module_turn_fits(0x01) == 0) return;
        {
            const u32 a = 0x00115904UL + module_slot16();
            short deg;

            REG8(a) = (u8)(REG8(a) - 0x06);
            if (REG8(a) == 0) REG8(a) = 0x48;

            deg = (short)(0x00B4 - (short)(u16)(REG8(a) * 5));
            REG16(0x0011EEB0UL) = (u16)deg;
            if (deg < 0) {
                REG16(0x0011EEB0UL) = (u16)(REG16(0x0011EEB0UL) + 0x0168);
            }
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

/* One axis of the fit test at H'245848. The corner reaches `reach' from the
 * design's own centre, that centre sits `pos' off the middle of the hoop in
 * tenths, and `lim' is how far the hoop goes. Two millimetres are kept in
 * hand at the edge. */
static u8 module_turn_clear(u32 pos, u32 lim, float reach)
{
    const short off  = (short)(u16)((u16)abs_short((short)REG16(pos))
                                    * (u16)0x000A);
    const short room = (short)(u16)((u16)((u16)REG16(lim)
                                          - (u16)(int)reach) - (u16)0x0016);

    if (room < off) return 0x00;
    return 0x01;
}

/* H'245848. Whether the design would still sit inside the hoop if it were
 * turned. One when it fits, nought when a corner would run out.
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
        (u16)((u16)REG8(0x00115C6EUL) << 4));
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

    if (module_turn_clear(0x00119F72UL + s16, 0x00115C5AUL, x) == 0) return 0x00;
    if (module_turn_clear(0x00119F74UL + s16, 0x00115C5CUL, y) == 0) return 0x00;

    t = ang - corner;
    x = float_cos(t) * diag;
    if ((long)f2u(x) < 0) x = float_flip(x);
    y = float_sin(t) * diag;
    if ((long)f2u(y) < 0) y = float_flip(y);

    if (module_turn_clear(0x00119F72UL + s16, 0x00115C5AUL, x) == 0) return 0x00;
    if (module_turn_clear(0x00119F74UL + s16, 0x00115C5CUL, y) == 0) return 0x00;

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

    for (k = 0; k < 0x15; k++) {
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

/* H'242ABC. The picked pattern handed over to the module: a code in
 * H'115C4F worked out from the slot's second record byte, then two messages
 * sent one after the other, each waited on until the link goes quiet again.
 *
 * The code is H'0C for a record byte of nought and one more for each step up
 * to eight; anything above that gets H'15. The ROM writes this as a jump
 * table of nine arms that each store one constant, which is a table of nine
 * constants with the arithmetic spelled out.
 *
 * The wait after the first message tests only three of the six things
 * H'242CCA does -- the ROM has the shorter form here and the longer one
 * either side of it. */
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
    const u8 gap = 0x06;
    u16 c;

    for (c = 0; c < 0x0003; c++) {
        const u16 x0 = (u16)((u16)(0x0008 + (u16)(0x004C * c))
                             + (c < 0x0002 ? 0x0000 : 0x0002));
        const u8 n = (u8)((u8)((u8)c + 0x01) + (u8)(0x03 * row)
                          + REG8(0x00110CBFUL));
        u8 shown = n;
        u16 mark = 0x0000;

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

        if (REG8(0x00110C8FUL) & 0x02) {
            const u8 extra = (u8)(REG8(0x000FBDF0UL) - REG8(0x000FC1C5UL));

            REG8(0x00114D74UL) = extra;
            REG8(0x00114D75UL) = REG8(0x000FBDF0UL);

            if ((short)(u16)((u16)REG8(0x000FBDF0UL)
                             - (u16)REG8(0x000FC1C5UL)) < (short)(u16)n &&
                REG8(0x00115A51UL + module_slot12()) == 0) {
                shown = (u8)(n - extra);
                mark = 0x0001;
            }
        }

        module_number_label((short)(u16)shown, (u16)(x0 - gap + 0x0044), y0,
                            (u16)(x0 + 0x0046), (u16)(y0 + gap), mark);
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
    u8 k;

    if (REG8(0x00110CBFUL) == 0) return;

    /* H'237BB4. Three turns of the loop here, nine in V3. */
    for (k = 0x01; k < 0x04; k++) {
        const u16 top   = (u16)((u16)0x001B * (u16)k);
        const u16 first = (u16)REG8(0x00110CBFUL);

        if ((short)top < (short)first) continue;
        if ((short)(u16)(top + 0xFFFA) > (short)first) continue;
        if ((u16)((u16)(k - 1) * (u16)0x001B) == (u16)REG8(0x00110CC0UL)) {
            continue;
        }

        REG8(0x00110CC0UL) = (u8)((u8)(k - 1) * (u8)0x1B);
        REG8(0x00110CBBUL) = 0x02;
        REG8(0x00115A53UL + module_slot12()) = (u8)(k - 1);
        REG8(0x00114D69UL) = 0x00;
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
    u8 k;

    /* H'237D06 and H'237D12. Eight bits again, and three turns of the loop. */
    if (!((signed char)(u8)((u8)REG8(0x000FBDF0UL)
                            - (u8)REG8(0x00110CBFUL)) > 0x09)) {
        return;
    }

    for (k = 0x01; k < 0x04; k++) {
        const u16 top   = (u16)((u16)0x001B * (u16)k);
        const u16 first = (u16)REG8(0x00110CBFUL);

        if ((short)(u16)(top + 0xFFF7) > (short)first) continue;
        if ((short)(u16)(top + 0xFFFD) < (short)first) continue;
        if (top == (u16)REG8(0x00110CC0UL)) continue;

        REG8(0x00110CC0UL) = (u8)((u8)0x1B * k);
        REG8(0x00110CBBUL) = 0x01;
        REG8(0x00115A53UL + module_slot12()) = k;
        REG8(0x00114D69UL) = 0x01;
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

    if (value == 0x0055) {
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

        if (module_pick_past_end(v) != 0) return;
        if (REG16(0x00110C8AUL) & 0x4000) return;
        if (module_link_quiet() == 0) return;
        if (!(REG8(0x00110C8FUL) & 0x01)) return;
        if (REG8(0x00110CA8UL) != 0) return;

        REG8(0x00110CC9UL) = 0x00;
        stitch_reset_current();

        REG8(0x00115A53UL + module_slot12()) =
            (u8)((u16)(u8)((u8)(REG8(0x00110CBFUL) + v) - 0x01) / 0x1B);
        REG8(0x00115A4EUL + module_slot12()) = (u8)(REG8(0x00110CBFUL) + v);
        REG8(0x00115A4EUL + module_slot12()) =
            (u8)(REG8(0x00115A4EUL + module_slot12())
                 - (u8)((u16)REG8(0x00115A53UL + module_slot12()) * 0x1B));

        REG16(0x0011A6BEUL) = value;
        REG8(0x0011EF36UL) = 0x00;
        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x00110CBDUL) = 0x00;
        REG16(0x0011EF2CUL) = 0x0000;
        REG16(0x0011EF2EUL) = 0x0000;

        module_pattern_send();

        if (pattern_attr_bit3() != 0) {
            screen_switch(0x38, 0x01, 0x00);
            module_stitch_marks_clear();
            REG8(0x00110CC2UL) = 0x06;
            REG8(0x00110CB3UL) = 0x01;
            REG8(0x00110CC7UL) = 0x01;
        } else {
            REG8(0x00110C9FUL) = 0x01;
            screen_switch(0x23, 0x01, 0x00);
            REG8(0x00110CA9UL) = 0x01;
            REG8(0x00110CA8UL) = 0x03;
            REG8(0x00110CC7UL) = 0x00;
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

    if (value == 0x0055) {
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

        REG8(0x00110CC9UL) = 0x00;
        stitch_reset_current();

        REG8(0x00115A53UL + module_slot12()) =
            (u8)((u16)(u8)((u8)(REG8(0x00110CBFUL) + v) - 0x01) / 0x1B);
        REG8(0x00115A4EUL + module_slot12()) = (u8)(REG8(0x00110CBFUL) + v);
        REG8(0x00115A4EUL + module_slot12()) =
            (u8)(REG8(0x00115A4EUL + module_slot12())
                 - (u8)((u16)REG8(0x00115A53UL + module_slot12()) * 0x1B));

        REG16(0x0011A6BEUL) = value;
        REG8(0x0011EF36UL) = 0x00;
        REG16(0x0011EEB0UL) = 0x0000;
        REG8(0x00110CBDUL) = 0x00;
        REG16(0x0011EF2CUL) = 0x0000;
        REG16(0x0011EF2EUL) = 0x0000;

        module_pattern_send();

        if (pattern_attr_bit3() != 0) {
            screen_switch(0x38, 0x01, 0x00);
            module_stitch_marks_clear();
            REG8(0x00110CC2UL) = 0x06;
            REG8(0x00110CB3UL) = 0x01;
            REG8(0x00110CC7UL) = 0x01;
        } else {
            REG8(0x00110C9FUL) = 0x01;
            screen_switch(0x23, 0x01, 0x00);
            REG8(0x00110CA9UL) = 0x01;
            REG8(0x00110CA8UL) = 0x03;
            REG8(0x00110CC7UL) = 0x00;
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
 * Both first ask the module to say what it is, and give up with a claim of
 * H'0B when it will not. Only the second also wants bit 0 of H'110C8F,
 * which is the module having answered how many patterns it holds. */
void module_kind_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return;

    message_show_held(index);
    REG8(0x00110CC2UL) = 0x01;
    if (module_busy() != 0) return;

    if (value == 0x0001) {
        if (module_identify() == 0) { (void)link_claim(0x0B); return; }

        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CDBUL) = 0x00;
        REG8(0x0011EF36UL) = 0x00;
        (void)link_claim(0x05);
        pattern_slot_begin();
        screen_switch(0x13, 0x01, 0x00);
        REG8(0x00110CD1UL) = 0x00;
        REG8(0x00115A51UL + module_slot12()) = 0x00;
        REG8(0x00115A53UL + module_slot12()) = 0x00;
        REG8(0x00110CC2UL) = 0x02;
        return;
    }

    if (value == 0x0002) {
        if (module_identify() == 0) { (void)link_claim(0x0B); return; }
        if (!(REG8(0x00110C8FUL) & 0x01)) return;

        REG8(0x00110CB2UL) = 0x01;
        REG8(0x00110CCCUL) = 0x01;
        REG8(0x00110CDBUL) = 0x00;
        REG8(0x0011EF36UL) = 0x00;
        (void)link_claim(0x05);
        pattern_slot_begin();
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
 * Only boxes nine and ten are live. Box ten's value H'1A goes back one
 * screen; box nine's H'19 looks the number up: the two digits at H'11A6B6
 * and H'11A6B7 make a number, that indexes the word table H'11B0B8 points
 * at, and the word there is the pattern. A nought there, or a pattern the
 * machine will not go to, and it gives up to screen H'0F.
 *
 * The two calls to H'206732 write the same field of the pattern's queue
 * record and differ only in the value -- nought when the second digit is
 * four, five when the pattern is number one -- and nothing else in the
 * record is touched, all fourteen other flags being nought.
 *
 * The test on H'57FF80 before the digits are read chooses between two arms
 * that are the same instructions, which is the compiler having duplicated
 * one; it is written once here.
 *
 * Both keys are refused outright while bit 7 of H'110D04 is up. */
void goto_number_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0009, 0x000A, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0019) {
        short typed;
        u16 pattern;

        if (REG8(0x00110D04UL) & 0x80) return;

        screen_stack_clear();

        typed = (short)(u16)((u16)((u16)0x000A * (u16)REG8(0x0011A6B6UL))
                             + (u16)REG8(0x0011A6B7UL));
        pattern = REG16(REG32(0x0011B0B8UL)
                        + (u32)(long)(short)(u16)((u16)typed << 1));

        if (pattern == 0x0000) {
            screen_switch(0x0F, 0x01, 0x00);
            return;
        }

        if (goto_pattern_number(pattern) == 0) {
            screen_switch(0x0F, 0x01, 0x00);
            return;
        }

        if (REG8(0x0011A6B7UL) == 0x04) {
            queue_record_set(0x01, REG16(0x00FFFEE0UL),
                             0x00, 0xFF, 0x00, 0xFF, 0x01, 0x00, 0x00, 0xFF,
                             0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF);
        } else if (pattern == 0x0001) {
            queue_record_set(0x01, REG16(0x00FFFEE0UL),
                             0x00, 0xFF, 0x00, 0xFF, 0x01, 0x05, 0x00, 0xFF,
                             0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF);
        }

        if (REG8(0x00FFFEC4UL) & 0x01) module_pedal_pass();
        return;
    }

    if (value == 0x001A) {
        if (REG8(0x00110D04UL) & 0x80) return;

        screen_stack_pop();
        screen_switch(0x10, 0x01, 0x00);
        return;
    }
}

/* H'230B8E. A number written centred in a box, in the font at H'115180.
 *
 * The plain sister of H'230BEC: no mark after it, centred rather than
 * right-aligned, and the other font. H'11EEF9 is cleared first so that a
 * shorter number cannot leave a digit of the last one behind it. Fourteen
 * places call this, which is more than call any other routine still without
 * a case. */
void module_number_centred(short n, u16 x0, u16 y0, u16 x1, u16 y1)
{
    REG8(0x0011EEF9UL) = 0x00;
    int_to_decimal(n, (char *)0x0011EEF4UL);
    text_draw((const char *)0x0011EEF4UL, x0, y0, x1, y1,
              0x0001, 0x02, (const u8 *)0x00115180UL);
}
