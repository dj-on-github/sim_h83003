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
 * Seven routines from the top of H'223A26: the pending screen change, the
 * touch settling, the foot switch, whether the module will take an order,
 * the key scan, and the screen save and restore.
 */

/* H'242C44. Whether the module has nothing of its own going on: seven bytes
 * that all have to be clear. */
u8 module_is_idle(void)
{
    if (REG8(0x00114D39UL) != 0) return 0x00;
    if (REG8(0x00114D3CUL) != 0) return 0x00;
    if (REG8(0x00104074UL) != 0) return 0x00;
    if (REG8(0x00104002UL) != 0) return 0x00;
    if (REG8(0x00114D3DUL) != 0) return 0x00;
    if (REG8(0x00114D27UL) != 0) return 0x00;
    if (REG8(0x00114D30UL) != 0) return 0x00;
    return 0x01;
}

/* H'247C96. Whether the module will take an order: idle, and the link quiet.
 * The link test is the same one written out twice that H'246592 waits on. */
u8 module_ready(void)
{
    if (REG16(0x0011A346UL) != 0) return 0x00;
    if (module_is_idle() == 0) return 0x00;
    if ((REG8(0x00114D0EUL) & 0x21) != 0) return 0x00;
    if (REG8(0x0011F09CUL) != 0) return 0x00;
    if (REG8(0x0011F0B4UL) != 0) return 0x00;
    if ((REG8(0x00114D0EUL) & 0x22) != 0) return 0x00;
    if (REG8(0x0011F09CUL) != 0) return 0x00;
    if (REG8(0x0011F0B4UL) != 0) return 0x00;
    if (REG8(0x00114D0EUL) & 0x20) return 0x00;
    if (REG8(0x00114D44UL) != 0) return 0x00;
    return 0x01;
}

/* H'2238F4. The pattern the machine is on, put aside -- or asked for back.
 *
 * Which of the two depends on the screen. The screens that carry a pattern
 * -- H'02 to H'04, H'07, H'30, H'33 to H'36 and H'45 -- write the whole of
 * it into the H'11B29x block and put H'11B099 down to say "there is
 * something parked here". Every other screen takes the other path and asks
 * for it back, but only when the dialog state is still the one that parked
 * it, and never while the motor is running.
 *
 * Asking for it back is two bytes and a flag: H'11B09A is what the screen
 * dispatcher tests, and H'2239CC below is what acts on it.
 */
void screen_state_park(void)
{
    const u8 s = REG8(0x00119E79UL);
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
        REG16(0x0011B08EUL) = REG16(0x00FFFEE0UL);
        REG16(0x0011B090UL) = (u16)REG8(0x00FFFEFDUL);   /* a byte, widened */
        REG8(0x0011B092UL) = REG8(0x00FFFEE4UL);
        REG8(0x0011B093UL) = REG8(0x00FFFEE7UL);
        REG8(0x0011B094UL) = REG8(0x00FFFEEAUL);
        REG16(0x0011B096UL) = REG16(0x0011AE16UL);
        REG8(0x0011B098UL) = REG8(0x00119E79UL);
        REG8(0x0011B099UL) = 0x00;
        REG8(0x0011B09BUL) = REG8(0x00119E84UL);
        return;
    }

    if (REG8(0x00114D7EUL) & 0x80) return;
    if (REG8(0x00119E84UL) != REG8(0x0011B09BUL)) return;

    REG8(0x0011B09AUL) = 0x01;
    REG16(0x00FFFEE0UL) = REG16(0x0011B08EUL);
    REG8(0x00FFFEFDUL) = REG8(0x0011B091UL);
}

/* H'2239CC. A screen change left waiting by something that could not do it
 * itself: three bytes put back where the hardware reads them, a word put
 * back, and then the move. H'11B09A is the flag the dispatcher tests and
 * this clears; H'11B099 says a return happened. */
void screen_restore_pending(void)
{
    REG8(0x00FFFEE4UL) = REG8(0x0011B092UL);
    REG8(0x00FFFEE7UL) = REG8(0x0011B093UL);
    REG8(0x00FFFEEAUL) = REG8(0x0011B094UL);
    REG16(0x0011AE16UL) = REG16(0x0011B096UL);
    screen_switch(REG8(0x0011B098UL), 0x01, 0x00);
    REG8(0x0011B09AUL) = 0x00;
    REG8(0x0011B099UL) = 0x01;
}

/* H'211274. Whether the touch reading has settled. The two coordinate bytes
 * are remembered in H'11B0C8 and H'11B0CA and a countdown in H'119EAA is set
 * to ten whenever they move. Ten readings the same and the countdown reaches
 * zero -- but the routine only says "yes" on the very first call, when the
 * countdown was zero to begin with. */
u8 touch_settled(void)
{
    if (REG16(0x00119EAAUL) == 0) {
        REG16(0x00119EAAUL) = 0x000A;
        return 0x01;
    }

    if (REG8(0x00FFFED9UL) == REG16(0x0011B0C8UL) &&
        REG8(0x00FFFEDAUL) == REG16(0x0011B0CAUL)) {
        REG16(0x00119EAAUL) = (u16)(REG16(0x00119EAAUL) - 1);
        return 0x00;
    }

    REG16(0x0011B0C8UL) = REG8(0x00FFFED9UL);
    REG16(0x0011B0CAUL) = REG8(0x00FFFEDAUL);
    REG16(0x00119EAAUL) = 0x000A;
    return 0x00;
}

/* H'215648. The foot switch, read from bit 7 of H'FFFEC4 with the position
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

/* H'21F8B4. The key scan: eighteen bits over four ports tested in a fixed
 * order and the first one down named in H'11AE1C, H'6D upwards. H'FFFF is
 * "nothing down".
 *
 * One key is special. H'75 is the one that starts the module, and if bit 0
 * of H'FFFEC4 says the module is there it is only accepted when the module
 * will take the order. When it will not, the key is not reported at all and
 * the scan carries on into the last two tests below it.
 *
 * The names are from pressing each button and watching H'11AE1C. The codes,
 * the panel as it is printed on the machine, and the two names that do not
 * yet agree with it, are all in app_keys.h.
 */  
void key_scan(void)
{
    if (REG8(0x00FFFEDCUL) & 0x04) { REG16(0x0011AE1CUL) = KEY_MEM; return; }
    if (REG8(0x00FFFEDDUL) & 0x08) { REG16(0x0011AE1CUL) = KEY_LEFT; return; }
    if (REG8(0x00FFFEDDUL) & 0x20) { REG16(0x0011AE1CUL) = KEY_RIGHT; return; }
    if (REG8(0x00FFFEDCUL) & 0x01) { REG16(0x0011AE1CUL) = KEY_BUTTONHOLE; return; }
    if (REG8(0x00FFFEDBUL) & 0x01) { REG16(0x0011AE1CUL) = KEY_STITCH_SEL; return; }
    if (REG8(0x00FFFEDDUL) & 0x01) { REG16(0x0011AE1CUL) = KEY_FANCY; return; }
    if (REG8(0x00FFFEDCUL) & 0x08) { REG16(0x0011AE1CUL) = KEY_HELP; return; }
    if (REG8(0x00FFFEDDUL) & 0x02) { REG16(0x0011AE1CUL) = KEY_MODULE; return; }
    if (REG8(0x00FFFEDDUL) & 0x04) { REG16(0x0011AE1CUL) = KEY_PEN_UPDOWN; return; }
    if (REG8(0x00FFFEDBUL) & 0x04) { REG16(0x0011AE1CUL) = KEY_CLR; return; }
    if (REG8(0x00FFFEDCUL) & 0x02) { REG16(0x0011AE1CUL) = KEY_A; return; }
    if (REG8(0x00FFFEDDUL) & 0x10) { REG16(0x0011AE1CUL) = KEY_SETUP; return; }
    if (REG8(0x00FFFEDBUL) & 0x40) { REG16(0x0011AE1CUL) = KEY_F; return; }
    if (REG8(0x00FFFEC1UL) & 0x02) { REG16(0x0011AE1CUL) = KEY_REVERSE; return; }
    if (REG8(0x00FFFEDBUL) & 0x80) { REG16(0x0011AE1CUL) = KEY_C_EQUALS; return; }
    if (REG8(0x00FFFEDBUL) & 0x02) { REG16(0x0011AE1CUL) = KEY_FRAME; return; }
    if (REG8(0x00FFFEDCUL) & 0x10) { REG16(0x0011AE1CUL) = KEY_SMART; return; }

    if (REG8(0x00FFFEDBUL) & 0x08 &&
        (!(REG8(0x00FFFEC4UL) & 0x01) || module_ready() != 0)) {
        REG16(0x0011AE1CUL) = KEY_75;
        REG8(0x00119E7FUL) = 0x01;
        return;
    }

    if (REG8(0x00FFFEDCUL) & 0x20) REG16(0x0011AE1CUL) = KEY_ECO;
    else                           REG16(0x0011AE1CUL) = KEY_NONE;
}

/* H'21F6EE. The screen picture and its state put away and fetched back.
 * H'119E82 asks for the put-away and H'119E83 for the fetch, and which of
 * four slots is in H'11AE0E. Sixteen bytes of state travel with the picture:
 * the live copy is at H'11ADBC and each slot keeps its own at H'11ADCC and
 * every sixteen bytes after that.
 *
 * A slot number outside one to four leaves through the back door: the ask is
 * not cleared and the fetch below it does not happen either. */
void screen_put_away(void)
{
    const u32 STATE = 0x0011ADBCUL;
    u8 slot;
    short i;

    if (REG8(0x00119E82UL) != 0) {
        slot = REG8(0x0011AE0EUL);
        if (slot < 0x01 || slot > 0x04) return;
        screen_store(slot, 0x01);
        for (i = 0; i < 4; i++)
            REG32(0x0011ADCCUL + (u32)(slot - 1) * 0x10 + (u32)i * 4) =
                REG32(STATE + (u32)i * 4);
        REG8(0x00119E82UL) = 0x00;
    }

    if (REG8(0x00119E83UL) != 0) {
        slot = REG8(0x0011AE0EUL);
        if (slot < 0x01 || slot > 0x04) return;
        screen_store(slot, 0x00);
        for (i = 0; i < 4; i++)
            REG32(STATE + (u32)i * 4) =
                REG32(0x0011ADCCUL + (u32)(slot - 1) * 0x10 + (u32)i * 4);
        REG8(0x00119E83UL) = 0x00;
    }
}

/* H'2384BC. Bit 3 of the attribute byte belonging to the pattern the slot
 * holds. The attributes are one byte each at H'0FFE78. */
u8 pattern_attr_bit3(void)
{
    const u8 pattern = REG8(PAT_B(0x00));

    return (REG8(0x000FFE78UL + pattern) & 0x08) ? 0x01 : 0x00;
}

/* H'230642. The current slot's stitch settings back to their defaults.
 * H'119F6F is the one field it leaves alone, and it writes H'119F71 before
 * H'119F70 -- both differences from the fuller version in H'2425D8. */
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
    REG8(PAT_A(0x0B)) = 0x00;
    REG8(PAT_A(0x0A)) = 0x00;
    REG8(0x0011F2D7UL) = 0x32;
    REG8(0x0011F2D8UL) = 0x32;
    REG16(0x0011F090UL) = 0x0000;
    REG8(0x00114D51UL) = pattern_attr_bit3() != 0 ? 0x01 : 0x00;
}

/* H'23C8E6. The slot number waiting in H'11A34C becomes the current one and
 * its second record is started off: the slot itself, whatever H'114D5B
 * holds, and H'114D4A divided down by H'1B. Slot zero means nothing to
 * pick up and the routine does nothing at all. */
void pattern_slot_begin(void)
{
    const u8 slot = REG8(0x0011A34CUL);

    if (slot == 0x00) return;

    REG8(0x0011A36CUL) = slot;
    REG8(0x0011A34BUL) = slot;
    REG8(PAT_B(0x04)) = REG8(0x0011A34CUL);
    REG8(PAT_B(0x03)) = REG8(0x00114D5BUL);
    REG8(PAT_B(0x05)) = (u8)((u16)REG8(0x00114D4AUL) / 0x1B);
    stitch_reset_current();
}

/* H'23F8D6. Fourteen words of module counters, H'11F0E2 to H'11F0FE, and
 * the original clears them in an order of its own. */
void link_counters_clear(void)
{
    REG16(0x0011F0F4UL) = 0x0000;
    REG16(0x0011F0F6UL) = 0x0000;
    REG16(0x0011F0F8UL) = 0x0000;
    REG16(0x0011F0FAUL) = 0x0000;
    REG16(0x0011F0FCUL) = 0x0000;
    REG16(0x0011F0FEUL) = 0x0000;
    REG16(0x0011F0E2UL) = 0x0000;
    REG16(0x0011F0E6UL) = 0x0000;
    REG16(0x0011F0E4UL) = 0x0000;
    REG16(0x0011F0E8UL) = 0x0000;
    REG16(0x0011F0ECUL) = 0x0000;
    REG16(0x0011F0F0UL) = 0x0000;
    REG16(0x0011F0EEUL) = 0x0000;
    REG16(0x0011F0F2UL) = 0x0000;
}

/* H'23F8D6. A single RTS. Something used to happen here. */
void module_reset_hook(void)
{
}

/* H'242A8E. The pattern store, H'104D07 up to but not including H'10C237,
 * zeroed a byte at a time. */
void pattern_store_clear(void)
{
    u32 p;

    for (p = 0x00104D07UL; p < 0x0010C237UL; p++) REG8(p) = 0x00;
}

/* H'2425D8. The module's own state. This writes the same stitch defaults as
 * H'230642 and three more fields with them, then empties the second record
 * altogether and clears the pattern store. */
void module_state_clear(void)
{
    short i;

    for (i = 0; i < 0x000C; i++) REG8(0x0011A31EUL + (u16)i) = 0x00;

    REG8(0x0010407AUL) = 0x14;
    REG8(0x0010407BUL) = 0x96;
    REG8(0x00100242UL) = 0x09;
    REG8(0x00100243UL) = 0x3E;
    REG8(0x00100240UL) = 0x00;
    REG8(0x00100241UL) = 0x00;
    REG16(0x0011F100UL) = 0x007D;
    REG8(0x00114D56UL) = 0x01;
    link_counters_clear();
    module_reset_hook();
    REG16(0x0011F0EAUL) = 0x0024;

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
    REG8(PAT_A(0x09)) = 0x00;
    REG8(PAT_A(0x0A)) = 0x00;
    REG8(PAT_A(0x0B)) = 0x00;

    REG8(PAT_B(0x00)) = 0x00;
    REG8(PAT_B(0x01)) = 0x00;
    REG8(PAT_B(0x02)) = 0x00;
    REG8(PAT_B(0x03)) = 0x00;
    REG8(PAT_B(0x04)) = 0x00;
    REG8(PAT_B(0x05)) = 0x00;

    REG32(0x0011F0C4UL) = 0x00104D07UL;
    REG8(0x0011F2D7UL) = 0x32;
    REG8(0x0011F2D8UL) = 0x32;
    pattern_store_clear();

    REG16(0x0011F2DAUL) = 0x0000;
    REG16(0x0011F2DCUL) = 0x0000;
    REG8(0x00114D31UL) = 0x00;
    REG8(0x0011F2E4UL) = 0x00;
    REG8(0x0011F10EUL) = 0x00;
    REG8(0x0011F10FUL) = 0x00;
    REG8(0x0011F110UL) = 0x00;
    REG8(0x0011F111UL) = 0x00;
    REG8(0x0011F112UL) = 0x00;
    REG16(0x0011A336UL) = 0x0000;
    REG16(0x0011A338UL) = 0x0000;
    REG8(0x0011F10CUL) = 0x00;
    REG8(0x0011F103UL) = 0x00;
    REG8(0x0011F102UL) = 0x00;
    REG8(0x00114D24UL) = 0x00;
    REG8(0x00114D20UL) = 0x00;
    REG8(0x00114D53UL) = 0x00;
    REG8(0x00104000UL) = 0x00;
    REG16(0x00114D0AUL) = (u16)(REG16(0x00114D0AUL) & ~0x4000);
}

/* H'24255A. The whole slate: the slot picked up, three buffers zeroed, and
 * the module's state cleared behind them. */
void module_buffers_clear(void)
{
    short i;

    pattern_slot_begin();
    for (i = 0; i < 0x003D; i++) REG8(0x00114D38UL + (u16)i) = 0x00;
    for (i = 0; i < 0x00AC; i++) REG8(0x00104C38UL + (u16)i) = 0x00;
    for (i = 0; i < 0x0400; i++) REG8(0x000FFE40UL + (u16)i) = 0x00;
    module_state_clear();
    REG8(0x00104000UL) = 0x00;
    REG8(0x00104075UL) = 0x00;
}

void link_send_start(void);

/* ---- the module panel's five labels ------------------------------------
 * Five routines, each drawing one string into one fixed little box, all
 * centred, all with a gap of one. Three run down the left edge and two sit
 * along the top. They are *not* in address order -- H'217AC4 is the topmost
 * of the three down the left and H'2177C6 the lowest:
 *
 *   H'217AC4  text_left_94    H'217B5A  text_top_CB
 *   H'217810  text_left_BC    H'217BA6  text_top_102
 *   H'2177C6  text_left_D9
 */
void text_left_94(const char *str)
{
    text_draw(str, 0x0000, 0x0094, 0x0023, 0x009C, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void text_left_BC(const char *str)
{
    text_draw(str, 0x0000, 0x00BC, 0x0023, 0x00C4, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void text_left_D9(const char *str)
{
    text_draw(str, 0x0000, 0x00D9, 0x0023, 0x00E1, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void text_top_CB(const char *str)
{
    text_draw(str, 0x00CB, 0x0012, 0x00E2, 0x0023, 0x0001, 0x02,
              (const u8 *)0x0011907EUL);
}

void text_top_102(const char *str)
{
    text_draw(str, 0x0102, 0x001A, 0x010D, 0x0023, 0x0001, 0x02,
              (const u8 *)0x001193FAUL);
}

/* H'2176A6. The same three-way box as H'2482A0 but at a fixed place, the
 * one state four uses. */
void module_fixed_box(u8 mode)
{
    if (mode == 0x00)
        draw_rect(0x00F1, 0x002C, 0x0113, 0x004E, LCD_FRAME_A, 0x00, 0x01);
    else if (mode == 0x01)
        bitmap_draw(0x00F1, 0x002C, 0x0113, 0x004E,
                    (const u8 *)0x0034C148UL, LCD_FRAME_A);
    else if (mode == 0x02)
        draw_rect(0x00F1, 0x002C, 0x0113, 0x004E, LCD_FRAME_A, 0x02, 0x01);
}

/* H'217BF2. Box five lit or not, the same shape as H'248186. */
void box5_draw(u8 lit)
{
    if (lit != 0) {
        if (hitbox_kind(0x0005) == 0x01) hitbox_set_state(0x0005, 0x0005, 0x00, 0);
        hitbox_set_state(0x0005, 0x0005, 0x01, 0);
        return;
    }
    hitbox_set_state(0x0005, 0x0005, 0x00, 0);
}

/* H'230A4C. A number with "min" after it, in the third left-hand label. The
 * string is built in the RAM buffer at H'11F0D4 and the word itself is
 * spelled out into H'11F092 a byte at a time. */
void label_minutes(short value)
{
    int_to_decimal(value, (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x6D;   /* 'm' */
    REG8(0x0011F093UL) = 0x69;   /* 'i' */
    REG8(0x0011F094UL) = 0x6E;   /* 'n' */
    REG8(0x0011F095UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    text_left_94((const char *)0x0011F0D4UL);
}

/* H'235388. The two numbers along the top: which colour is being sewn and
 * how many there are. Nothing is drawn unless H'114D4D says so, and a colour
 * number past H'1B is not a number at all -- it sets bit H'0400 of H'114D0A
 * and leaves the labels alone.
 *
 * Both numbers are cut to two digits by dropping a nought over the third
 * byte of the buffer, which is four bytes of stack. */
void label_colours(void)
{
    char buf[4];

    if (REG8(0x00114D4DUL) == 0) return;

    if (REG8(0x00114D47UL) > 0x1B) {
        REG16(0x00114D0AUL) |= 0x0400;
        return;
    }

    if (REG8(0x00114D47UL) < REG8(0x00114D4BUL)) {
        int_to_decimal((short)(u16)(REG8(0x00114D47UL) + 1), buf);
        buf[2] = 0x00;
        text_top_CB(buf);
    }

    if (REG8(0x00114D4BUL) != 0) {
        int_to_decimal((short)(u16)REG8(0x00114D4BUL), buf);
        buf[2] = 0x00;
        text_top_102(buf);
    }
}

/* ---- under the module's state machine ---------------------------------
 * H'23442A is the module's own state machine, eighteen states deep, and it
 * is what H'23666A waits on. These are the routines beneath it: the panel it
 * draws, the arrows, the progress bar, and the small tests it asks.
 */

/* H'242CD8. Either of the two stop keys down: bit 2 or bit 6 of H'FFFEDB,
 * which H'21F8B4 knows as keys H'77 and H'7A. */
u8 stop_key_down(void)
{
    const u8 keys = REG8(0x00FFFEDBUL);

    if (keys & 0x04) return 0x01;
    if (keys & 0x40) return 0x01;
    return 0x00;
}

/* H'242D30. The module's hardware state is one of the two that mean it is
 * running. */
u8 module_running(void)
{
    const u8 state = REG8(0x00FFFEC0UL);

    if (state == 0x04 || state == 0x06) return 0x01;
    return 0x00;
}

/* H'242CF2. Two edges left by the interrupt in H'FFFEF7, each handed to the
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

/* H'23C59C. The pause button pressed: the module told to hold or to carry on,
 * depending on H'11F10C, and the button redrawn to match. Nothing happens
 * unless the hardware is at rest and the link is quiet. */
void module_pause_toggle(void)
{
    if (REG8(0x00FFFEC6UL) != 0) return;

    if (module_running() == 0) { link_claim(0x03); return; }

    if (REG8(0x00114D72UL) != 0) return;

    if (REG8(0x0011F10CUL) == 0x00) {
        if ((REG8(0x00114D0EUL) & 0x21) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        if ((REG8(0x00114D0EUL) & 0x22) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        REG8(0x0011F10CUL) = 0x01;
        pause_button_draw(0x01);
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x20;
        link_send_start();
        return;
    }

    if (REG8(0x0011F10CUL) == 0x01) {
        if ((REG8(0x00114D0EUL) & 0x21) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        if ((REG8(0x00114D0EUL) & 0x22) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        REG8(0x0011F10CUL) = 0x00;
        pause_button_draw(0x00);
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x21;
        link_send_start();
        return;
    }

    REG8(0x0011F10CUL) = 0x00;
}

/* H'242D82. The lid: bit 4 of H'FFFEC4 open. Opening it either releases the
 * pause or claims the link, and closing it sets H'114D53. H'114D44 holding
 * anything at all stops the lot. */
u8 module_lid_check(void)
{
    if (REG8(0x00114D44UL) == 0) {
        if (REG8(0x00FFFEC4UL) & 0x10) {
            REG8(0x00114D53UL) = 0x00;
            if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return 0x01; }
            link_claim(0x01);
            return 0x01;
        }
        REG8(0x00114D53UL) = 0x01;
    }
    return 0x00;
}

/* H'2482A0. The little picture box beside the module panel, in one of three
 * ways: cleared, drawn from H'34C148, or filled with colour two. Where it
 * goes depends on H'114D4C, and five of the twelve states have no box. */
void module_panel_box(u8 mode)
{
    u16 x, y;

    if (REG8(0x00114D71UL) != 0) return;
    if (REG8(0x0011ADB6UL) != 0) return;

    switch (REG8(0x00114D4CUL)) {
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
                    (const u8 *)0x0034C148UL, LCD_FRAME_A);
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

/* H'2478E8, H'247934, H'247980, H'2479CC. Four arrows, each a box and a
 * picture: the forward arrow in boxes three and two, the back arrow in boxes
 * two and one. */
void module_arrow_fwd_3(u8 lit)
{
    hitbox_blit(0x0003, LCD_FRAME_A, lit ? ARROW_FWD_LIT : ARROW_FWD_DIM);
}

void module_arrow_back_2(u8 lit)
{
    hitbox_blit(0x0002, LCD_FRAME_A, lit ? ARROW_BACK_LIT : ARROW_BACK_DIM);
}

void module_arrow_fwd_2(u8 lit)
{
    hitbox_blit(0x0002, LCD_FRAME_A, lit ? ARROW_FWD_LIT : ARROW_FWD_DIM);
}

void module_arrow_back_1(u8 lit)
{
    hitbox_blit(0x0001, LCD_FRAME_A, lit ? ARROW_BACK_LIT : ARROW_BACK_DIM);
}

/* H'217D12. The progress bar across the module panel, drawn into frame B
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

/* H'2477E8. The panel box blinked while the module is working: on for ten
 * passes, off for ten more, and the counter reset when it runs past twenty.
 * A stop key held freezes it wherever it is. */
void module_panel_blink(u8 on)
{
    const u16 period = 0x000A;

    if (on == 0) {
        module_panel_box(0x02);
        REG16(0x0011F38CUL) = 0x0000;
        return;
    }

    if (stop_key_down() != 0) return;

    REG16(0x0011F38CUL) = (u16)(REG16(0x0011F38CUL) + 1);

    if (REG16(0x0011F38CUL) != 0 && period > REG16(0x0011F38CUL)) {
        module_panel_box(0x01);
        return;
    }

    module_panel_box(0x00);
    if ((u16)(period << 1) >= REG16(0x0011F38CUL)) return;
    REG16(0x0011F38CUL) = 0x0000;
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
    if (REG8(0x00114D4CUL) != 0x07) return;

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

/* H'23C3D6. A countdown in H'11F35C driving bit 0 of H'114D16 -- the thing
 * that flashes while the module is doing something. What arrives says what
 * to do: H'00 is a tick, H'01 starts it, H'02 stops it, H'03 stops it only
 * when the hardware is at rest, and H'04 starts it unless H'114D51 says not.
 *
 * A tick answers H'01 on the last one and H'05 on the one before, which is
 * how the caller knows the run is ending. */
u8 module_flash_step(u8 what)
{
    if (what == 0x00) {
        const u8 n = REG8(0x0011F35CUL);

        if (n != 0) {
            if (n == 0x01) {
                REG8(0x0011F35CUL) = 0x00;
                REG8(0x00114D16UL) &= (u8)~0x01;
                return 0x01;
            }
            if (n == 0x02) {
                REG8(0x0011F35CUL) = (u8)(n - 1);
                return 0x05;
            }
            REG8(0x0011F35CUL) = (u8)(n - 1);
        }
        return 0x00;
    }

    if (what == 0x01) {
        REG8(0x00114D16UL) |= 0x01;
        REG8(0x0011F35CUL) = 0x07;
    } else if (what == 0x04) {
        if (REG8(0x00114D51UL) == 0) {
            REG8(0x00114D16UL) |= 0x01;
            REG8(0x0011F35CUL) = 0x07;
        }
    } else if (what == 0x02) {
        REG8(0x00114D16UL) &= (u8)~0x01;
        REG8(0x0011F35CUL) = 0x00;
    } else if (what == 0x03) {
        const u8 state = REG8(0x00FFFEC6UL);

        if (state == 0x00 || state == 0x05) REG8(0x0011F35CUL) = 0x00;
    }
    return 0x00;
}

/* H'2411C2. How many minutes are left, worked out in floating point and
 * drawn in the third left-hand label only when the number changes.
 *
 * Two ways round, by H'114D51. One divides the stitches done by the total;
 * the other scales by a second pair of counters first. Either way the answer
 * is the pattern's own rate times what is left to do, plus one.
 *
 * [mode] H'00 forgets the last number and draws nothing, H'01 refuses to say
 * nought, H'02 always says nought.
 *
 * The ROM leaves its working slot alone when H'114D51 is neither nought nor
 * one, and converts whatever the stack happened to hold. That cannot be
 * written down, so this starts the slot at nought; no case goes there.
 */
void module_minutes_left(u8 mode)
{
    float left = 0.0f;
    u16 rate;

    if (mode == 0) { REG16(0x0011F37CUL) = 0x0000; return; }

    REG32(0x0011A360UL) = REG32(0x0011A360UL) + 2;
    REG32(0x0011A368UL) = REG32(0x0011A368UL) + 2;

    rate = REG16(0x00104C36UL +
                 (u32)(long)(short)(u16)((u16)REG8(PAT_B(0x00)) << 1));

    if (REG8(0x00114D51UL) == 0x01) {
        left = (float)(u32)rate
             * (1.0f - (float)(u32)REG32(0x0011A360UL)
                     / (float)(u32)REG32(0x0011A35CUL))
             + 1.0f;
    } else if (REG8(0x00114D51UL) == 0x00) {
        const float part = (float)(u32)rate
                         * (float)(u32)REG32(0x0011A364UL)
                         / (float)(u32)REG32(0x0011A35CUL);

        left = part * (1.0f - (float)(u32)REG32(0x0011A368UL)
                            / (float)(u32)REG32(0x0011A364UL))
             + 1.0f;
    }

    REG16(0x0011F2E2UL) = (u16)(int)left;

    if (mode == 0x02) REG16(0x0011F2E2UL) = 0x0000;
    else if (mode == 0x01) {
        if (REG16(0x0011F2E2UL) == 0) REG16(0x0011F2E2UL) = 0x0001;
    }

    if (REG16(0x0011F2E2UL) != REG16(0x0011F37CUL)) {
        label_minutes((short)REG16(0x0011F2E2UL));
        REG16(0x0011F37CUL) = REG16(0x0011F2E2UL);
    }
}

/* H'2410FE. Message H'04/H'0E sent and then, on the next pass, the estimate
 * forgotten and the caller's step counter moved on. Both halves wait for the
 * link to be quiet. */
void module_ask_time(u8 *step)
{
    if (REG8(0x0011F37AUL) == 0x00) {
        if ((REG8(0x00114D0EUL) & 0x21) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        if ((REG8(0x00114D0EUL) & 0x22) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;

        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x0E;
        link_send_start();
        REG8(0x0011F37AUL) = (u8)(REG8(0x0011F37AUL) + 1);
        return;
    }

    if ((REG8(0x00114D0EUL) & 0x21) != 0) return;
    if (REG8(0x0011F09CUL) != 0) return;
    if (REG8(0x0011F0B4UL) != 0) return;
    if ((REG8(0x00114D0EUL) & 0x22) != 0) return;
    if (REG8(0x0011F09CUL) != 0) return;
    if (REG8(0x0011F0B4UL) != 0) return;

    module_minutes_left(0x00);
    REG8(0x0011F37AUL) = 0x00;
    *step = (u8)(*step + 1);
}

/* ---- the colour picture ------------------------------------------------
 * The module's pattern data at H'104D07 is a run of records, each two words
 * of size followed by that many bytes, and H'2370C6 draws the one belonging
 * to a colour as a one-bit-per-pixel stencil.
 */

/* H'23726A. Walks [index] records forward from H'104D07 and reads the four
 * words at the head of the one it lands on, handing back the address just
 * past them. Every word is big-endian and put together a byte at a time.
 *
 * The record's length is its first two words multiplied together plus eight,
 * and the running offset is kept in sixteen bits, so a long enough list
 * wraps -- which is what the caller's limit check is there to catch. */
const u8 *module_colour_record(u16 *w, u16 *h, u16 *px, u16 *py, u8 index)
{
    const u8 *p = (const u8 *)0x00104D07UL;
    u16 offset = 0;
    u16 i;

    for (i = 0; (u16)index > i; i++) {
        const u16 a = (u16)(((u16)p[0] << 8) | (u16)p[1]);
        const u16 b = (u16)(((u16)p[2] << 8) | (u16)p[3]);

        offset = (u16)(offset + (u16)((u16)(b * a) + 8));
        p = (const u8 *)(0x00104D07UL + (u32)offset);
    }

    *w  = (u16)(((u16)p[0] << 8) | (u16)p[1]);
    *h  = (u16)(((u16)p[2] << 8) | (u16)p[3]);
    *px = (u16)(((u16)p[4] << 8) | (u16)p[5]);
    *py = (u16)(((u16)p[6] << 8) | (u16)p[7]);
    return p + 8;
}

/* H'2370C6. The colour's outline drawn over the panel. The panel is fetched
 * back from the third store first, so what was there is rubbed out, and then
 * the record's bytes are walked bit by bit -- most significant first -- with
 * a pixel put down wherever a bit is set.
 *
 * Where it goes is the record's own two words, shifted by the hoop offset in
 * H'10407C and H'10407D: eight times the first less four times the hoop's x,
 * plus H'88, and the second less half the hoop's y, plus H'8B.
 *
 * Reading past H'114D06 sets bit H'2000 of H'114D0A and skips the byte. That
 * is the only guard: the record itself is trusted. */
void module_colour_bitmap(u8 index)
{
    const u16 vx = (u16)((short)(u16)((u16)REG8(0x0010407CUL) << 3) / (short)2);
    const u16 vy = (u16)((u16)REG8(0x0010407DUL) / 2);
    u16 w = 0, h = 0, px = 0, py = 0;
    const u8 *data;
    u16 x0, y0, row, col;

    REG16(0x0011F2DAUL) = 0x0000;
    REG16(0x0011F2DCUL) = 0x0000;

    data = module_colour_record(&w, &h, &px, &py, index);

    x0 = (u16)((u16)((u16)(px << 1) << 2) - vx + 0x0088);
    y0 = (u16)(py - vy + 0x008B);

    region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                0x000F1610UL, LCD_FRAME_A);

    for (row = 0; row < h; row++) {
        u16 xbit = 0;

        for (col = 0; col < w; col++) {
            const u32 at = (u32)data + (u32)(u16)((u16)(w * row) + col);
            u8 bits, mask;
            u16 k;

            if (at > 0x00114D06UL) {
                REG16(0x00114D0AUL) |= 0x2000;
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

/* H'236BBE. The same two numbers as H'235388, with the colour's picture
 * drawn under them and the cursor forgotten. The limit here is H'3C rather
 * than H'1B, and the numbers are only drawn when H'114D4D says so -- but the
 * picture is drawn either way, once, whichever of the two halves gets to it
 * first. */
void label_colours_picture(void)
{
    char buf[4];
    u8 drawn = 0;

    if (REG8(0x00114D47UL) > 0x3C) {
        REG16(0x00114D0AUL) |= 0x0400;
        return;
    }

    REG16(0x0011F2DAUL) = 0x0000;
    REG16(0x0011F2DCUL) = 0x0000;

    if (REG8(0x00114D47UL) < REG8(0x00114D4BUL)) {
        int_to_decimal((short)(u16)(REG8(0x00114D47UL) + 1), buf);
        buf[2] = 0x00;
        if (REG8(0x00114D4DUL) != 0) text_top_CB(buf);
        module_colour_bitmap(REG8(0x00114D47UL));
        drawn = 0x01;
    }

    if (REG8(0x00114D4BUL) != 0) {
        int_to_decimal((short)(u16)REG8(0x00114D4BUL), buf);
        buf[2] = 0x00;
        if (REG8(0x00114D4DUL) != 0) text_top_102(buf);
        if (drawn == 0) module_colour_bitmap(REG8(0x00114D47UL));
    }
}

/* ---- the module panel's numbers ----------------------------------------
 * Three routines that put numbers on the embroidery panel. All of them
 * build their string in the RAM buffer at H'11F0D4 and spell the units out
 * into H'11F092 a byte at a time.
 */

/* H'230CA4. How many stitches, drawn at one of two places depending on
 * H'114D4C, with a run of dots under it. The number is the pattern's own
 * count plus H'1B for every whole turn in the sixth byte of its record, and
 * when bit 1 of H'114D0F is set the count past H'114D74 is taken off and the
 * longer run of dots drawn instead.
 *
 * A record of kind three has no number at all. */
void module_count_label(void)
{
    u8 n, over = 0x00;
    u8 where;

    if (REG8(PAT_B(0x03)) == 0x03) return;

    REG8(0x0011F0D9UL) = 0x00;

    n = (u8)(REG8(PAT_B(0x00))
             + (u8)(u16)((u16)REG8(PAT_B(0x05)) * 0x1B));

    if (REG8(0x00114D0FUL) & 0x02) {
        if (REG8(PAT_B(0x03)) != 0x01) {
            const u8 limit = REG8(0x00114D74UL);

            if (n > limit) { n = (u8)(n - limit); over = 0x01; }
        }
    }

    int_to_decimal((short)(u16)n, (char *)0x0011F0D4UL);

    where = REG8(0x00114D4CUL);

    if (where >= 0x08 && where <= 0x09) {
        text_draw((const char *)0x0011F0D4UL, 0x000F, 0x0098, 0x001E, 0x00A0,
                  0x0001, 0x02, (const u8 *)0x001193FAUL);
        if (over == 0x01) module_dots_large(0x0002, 0x0098);
        else              module_dots_small(0x0008, 0x0098);
        return;
    }

    if (where >= 0x04 && where <= 0x05) {
        text_draw((const char *)0x0011F0D4UL, 0x000F, 0x004A, 0x001E, 0x0052,
                  0x0001, 0x02, (const u8 *)0x001193FAUL);
        if (over == 0x01) module_dots_large(0x0002, 0x004A);
        else              module_dots_small(0x0008, 0x004A);
    }
}

/* H'2308D8. How wide and how tall, in millimetres, in the first two
 * left-hand labels. The two numbers arrive in stitches and are scaled by the
 * first two bytes of the stitch record: twice the count times the byte, over
 * a hundred, in floating point and in that order. */
void module_size_labels(short across, short down)
{
    const int w = (int)((float)(long)across * 2.0f
                        * (float)(u32)REG8(PAT_A(0x00)) / 100.0f);
    const int h = (int)((float)(long)down * 2.0f
                        * (float)(u32)REG8(PAT_A(0x01)) / 100.0f);

    int_to_decimal((short)w, (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x6D;   /* 'm' */
    REG8(0x0011F093UL) = 0x6D;   /* 'm' */
    REG8(0x0011F094UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    text_left_D9((const char *)0x0011F0D4UL);

    int_to_decimal((short)h, (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x6D;
    REG8(0x0011F093UL) = 0x6D;
    REG8(0x0011F094UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    text_left_BC((const char *)0x0011F0D4UL);

    module_count_label();
}

/* H'217BF2. How far through, as a percentage with a "%" after it, drawn low
 * on the right. The sum is H'114D76 tenths plus H'114D77, and the answer is
 * five thousand seven hundred and eighty over that -- H'57.8 times a hundred,
 * multiplied out at run time rather than folded.
 *
 * Six bytes are copied out of H'24E332 into the buffer first and then
 * written straight over by the number. Reproduced because it is there. */
void label_percent(void)
{
    char buf[18];
    float sum;

    REG16((u32)(unsigned long)&buf[0]) = REG16(0x0025077CUL);
    REG16((u32)(unsigned long)&buf[2]) = REG16(0x0025077EUL);
    REG16((u32)(unsigned long)&buf[4]) = REG16(0x00250780UL);

    sum = (float)(u32)REG8(0x00114D76UL) / 10.0f
        + (float)(u32)REG8(0x00114D77UL);

    int_to_decimal((short)(int)(57.8f * 100.0f / sum), buf);

    REG8(0x0011F092UL) = 0x25;   /* '%' */
    REG8(0x0011F093UL) = 0x00;
    str_append(buf, (const char *)0x0011F092UL);

    text_draw(buf, 0x00F2, 0x00A3, 0x0112, 0x00AE, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

/* H'239F9E. The check before a pattern is sewn: the module is asked for its
 * hoop, and the answer compared against the three stitch-record bytes it was
 * last asked about. Nothing happens at all unless the pattern's attribute
 * bit says it needs one.
 *
 * H'11F34F walks the four steps -- ask, wait, take the answer, done -- and
 * H'104003 is the once-only reset that starts it. Step nought short-circuits
 * the lot when the three bytes have not moved since last time.
 *
 * The blinking box is driven from here too: on while the link is busy, off
 * once the answer is in, and never in state seven.
 */
void module_hoop_check(u8 *step)
{
    u8 n;

    if (pattern_attr_bit3() == 0) { *step = (u8)(*step + 1); return; }

    if (REG8(0x00104003UL) == 0) {
        REG8(0x0011F2D4UL) = 0x00;
        REG8(0x0011F2D5UL) = 0x00;
        REG8(0x0011F2D6UL) = 0x00;
        REG8(0x0011F34FUL) = 0x00;
        REG8(0x00104003UL) = 0x01;
    }

    n = REG8(0x0011F34FUL);

    if (n == 0x00 || n == 0x01) {
        if (n == 0x00) {
            if (REG8(PAT_A(0x00)) == REG8(0x0011F2D4UL) &&
                REG8(PAT_A(0x01)) == REG8(0x0011F2D5UL) &&
                REG8(PAT_A(0x06)) == REG8(0x0011F2D6UL)) {
                *step = (u8)(*step + 1);
                return;
            }
            REG8(0x0011F34FUL) = (u8)(REG8(0x0011F34FUL) + 1);
        }

        if ((REG8(0x00114D0EUL) & 0x21) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        if ((REG8(0x00114D0EUL) & 0x22) != 0) return;
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;

        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A327UL) = 0x05;
        link_send_start();
        REG8(0x0011F34FUL) = (u8)(REG8(0x0011F34FUL) + 1);
        return;
    }

    if (n == 0x02) {
        if ((REG8(0x00114D0EUL) & 0x21) != 0 ||
            REG8(0x0011F09CUL) != 0 || REG8(0x0011F0B4UL) != 0) {
            if (REG8(0x00114D4CUL) != 0x07) module_panel_blink(0x01);
            return;
        }

        REG8(0x0011F34FUL) = (u8)(REG8(0x0011F34FUL) + 1);
        REG8(0x0011F2D4UL) = REG8(PAT_A(0x00));
        REG8(0x0011F2D5UL) = REG8(PAT_A(0x01));
        REG8(0x0011F2D6UL) = REG8(PAT_A(0x06));
        REG8(0x00114D4BUL) = REG8(0x00104005UL);

        if (REG8(0x00104001UL) != REG8(0x00114D4BUL)) {
            REG8(0x00104001UL) = REG8(0x00114D4BUL);
            REG8(0x00114D4EUL) = 0xFF;
        }

        if (REG8(0x00114D4CUL) != 0x07) module_panel_blink(0x00);
        return;
    }

    if (n == 0x03) {
        if (REG8(0x00114D4BUL) < REG8(0x00104004UL)) {
            module_panel_blink(0x00);
            link_claim(0x19);
        }
        REG8(0x0011F34FUL) = (u8)(REG8(0x0011F34FUL) + 1);
        return;
    }

    if (REG8(0x00114D71UL) == 0) {
        REG8(0x0011F34FUL) = 0x00;
        *step = (u8)(*step + 1);
    }
}

/* H'222CA8. The screen the panel is asking for, when it is one of the
 * eighteen the dispatcher deals with itself.
 *
 * Four things stop it before it starts: a screen change already under way
 * (H'119E81), one already settled on (H'11ADB6), the machine running with
 * bit 7 of H'FFFEC4, and -- when bit 0 says the embroidery module is there
 * -- the module not being ready. Then H'21FB3C says whether the screen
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

    if (REG8(0x00119E81UL) != 0) return;
    if (REG8(0x0011ADB6UL) != 0) return;
    if (REG8(0x00FFFEC4UL) & 0x80) return;
    if ((REG8(0x00FFFEC4UL) & 0x01) && module_ready() == 0) return;

    if (screen_leave_check(&want, 0x00) != 0x03) return;
    module_key((u8)want);

    if ((u16)(want + 0xFF90) > 0x0011) return;   /* H'70 to H'81 only */

    switch (want) {
    /* The two menu keys: on the sewing screens they only mark what the
     * screen should show next time it is laid out; anywhere else they go
     * to the sewing screen with the first item of that category picked. */
    case KEY_BUTTONHOLE:
    case KEY_STITCH_SEL: {
        const u8 category = (u8)((want == KEY_BUTTONHOLE) ? 0x04 : 0x03);

        if (touch_allowed(want) == 0) return;
        if (REG8(0x00119E79UL) == 0x02 || REG8(0x00119E79UL) == 0x07) {
            REG8(0x00119E80UL) = 0x01;
            REG8(0x0011B08CUL) = category;
        } else {
            REG16(0x0011AE16UL) = first_item_of_category(category, MENU_LIST);
            screen_switch(0x02, 0x01, 0x00);
        }
        return;
    }

    case KEY_FANCY:
        if (CONFIG_BLOCK == CONFIG_ALT_POINTER) {
            if (REG8(0x00119E79UL) != 0x05) screen_switch(0x05, 0x01, 0x00);
            return;
        }
        if (CONFIG_BLOCK == CONFIG_NO_MODULE) {
            if (REG8(0x00119E79UL) != 0x06) screen_switch(0x06, 0x01, 0x00);
            return;
        }
        /* falls through -- a machine that is neither gets H'74's body */

    case KEY_MODULE:
        if (REG8(0x00119E84UL) != 0) {
            screen_back_out(REG8(0x00119E79UL));
            screen_hand_over(0x12);
        } else {
            screen_switch(0x12, 0x01, 0x00);
        }
        return;

    case KEY_HELP:
        REG16(0x0011AE22UL) = REG16(0x0011AE16UL);
        REG8(0x0011ADB4UL) = REG8(0x00119E79UL);
        screen_switch(0x0E, 0x01, 0x00);
        return;

    case KEY_A:
        if (CONFIG_BLOCK == CONFIG_ALT_POINTER) {
            if (REG8(0x00119E79UL) != 0x25) screen_switch(0x25, 0x01, 0x00);
            return;
        }
        if (CONFIG_BLOCK == CONFIG_NO_MODULE) {
            if (REG8(0x00119E79UL) != 0x26) screen_switch(0x26, 0x01, 0x00);
            return;
        }
        /* falls through -- and so does this one, into H'79 */

    case KEY_SETUP: {
        const u8 s = REG8(0x00119E79UL);

        if (REG8(0x00114D7EUL) & 0x80) return;
        if (s == 0x01) return;
        if (s >= 0x27) {
            if (s != 0x2D && s != 0x30) {
                if (s < 0x32) return;
                if (s == 0x44) return;
            }
        }
        screen_remember(0x03);
        screen_switch(0x27, 0x01, 0x00);
        REG16(0x0011AE24UL) = REG16(0x0011AE16UL);
        return;
    }

    case KEY_FRAME:
        screen_switch(0x32, 0x01, 0x00);
        return;

    case KEY_CLR:
        if (REG8(0x00119E79UL) != 0x44) pattern_reset_current();
        return;

    case KEY_ECO:
        if (REG8(0x00FFFEF7UL) & 0x80) foot_demand_restore();
        else                           foot_demand_hold();
        return;

    /* The pattern parked by H'2238F4, asked for back -- but only when the
     * dialog is still the one that parked it, and never while sewing. */
    case KEY_SMART:
        if (REG8(0x00FFFEC4UL) & 0x01) return;
        if (REG8(0x0011B099UL) != 0 ||
            REG8(0x00119E84UL) != REG8(0x0011B09BUL)) {
            screen_state_park();
            return;
        }
        if (REG8(0x00114D7EUL) & 0x80) return;
        REG8(0x0011B09AUL) = 0x01;
        REG16(0x00FFFEE0UL) = REG16(0x0011B08EUL);
        REG8(0x00FFFEFDUL) = REG8(0x0011B091UL);
        return;

    default:                       /* H'75, H'76, H'7A to H'7C, H'7F, H'80 */
        return;
    }
}

/* H'246E18. The module's own version text, drawn from the block at
 * H'104D00 that the link fills in. */
void module_version_text_draw(void)
{
    version_text_draw((const char *)0x00104D00UL);
}

/* H'22FB96. Screen H'21's press: nothing but the way out.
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
 * H'2443FA and what it leans on. H'114D4C says which of twelve things the
 * module is in the middle of, and each of the twelve has its own list of
 * bytes that mean "not yet".
 */

/* H'24653E. The link brought up, once and once only: H'114D5C remembers
 * that it has been. A machine that is downloading -- bit 0 of H'FFFEC4 --
 * is left alone, and so is one that has been here before. */
void module_link_wake(void)
{
    u8 n;

    if (REG8(0x00114D5CUL) != 0) return;
    REG8(0x00114D5CUL) = 0x01;

    if (REG8(0x00FFFEC4UL) & 0x01) return;

    for (n = 0; n < 3; n++) {
        sci0_module_init();
        link_delay(0x0032);
    }

    REG8(0x0011F09FUL) = 0x04;
    REG8(0x0011F0A0UL) = 0x06;
    link_send_start();
}

/* H'21C154, H'21C228, H'21C298 and H'21C308. Four little lamps in a row at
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

/* H'2465EE. The module asked what its switches are set to, and the four
 * lamps drawn from the answer.
 *
 * H'114D5D alternates: one visit turns the reporting on -- message H'03,
 * and five seconds given for the answer -- and the next turns it off again
 * with message H'0E. Either way the lamps are drawn from H'114D0F as it
 * stands, which on the first visit is what the five seconds fetched.
 */
void module_switches_show(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    if (REG8(0x00114D5DUL) != 0) {
        REG8(0x00114D5DUL) = 0x00;
        REG8(0x0011F09FUL) = 0x0E;
        REG8(0x0011F0A0UL) |= 0x01;
        link_send_start();
    } else {
        REG8(0x00114D5DUL) = 0x01;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x10;
        link_send_start();
        link_delay(0x1388);
    }

    module_lamp_pair((u8)((REG8(0x00114D0FUL) & 0x01) == 0x01 ? 0x01 : 0x00));
    module_lamp_b((u8)((REG8(0x00114D0FUL) & 0x10) == 0x10 ? 0x01 : 0x00));
    module_lamp_c((u8)((REG8(0x00114D0FUL) & 0x04) == 0x04 ? 0x01 : 0x00));
    module_lamp_d((u8)((REG8(0x00114D0FUL) & 0x08) == 0x08 ? 0x01 : 0x00));
}

/* H'2443FA. Whether the module is still busy with what H'114D4C says it is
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

    if (REG8(0x00114D4CUL) > 0x0B) return 0x00;

    switch (REG8(0x00114D4CUL)) {
    case 0x00:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        break;

    case 0x01:
        if (REG8(0x00114D0EUL) & 0x20)       busy = 0x01;
        if (!(REG8(0x00114D0FUL) & 0x80))    busy = 0x01;
        REG8(0x00114D49UL) = 0x00;
        REG8(0x00114D4AUL) = 0x00;
        REG8(0x00114D56UL) = 0x01;
        REG8(0x0011F2E4UL) = 0x00;
        break;

    case 0x02:
    case 0x03:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00114D45UL) != 0)   busy = 0x01;
        if (REG8(0x00114D3CUL) != 0)   busy = 0x01;
        break;

    case 0x04:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        REG8(0x00114D55UL) = 0x00;
        REG8(0x00114D54UL) = 0x00;
        if (REG8(0x00114D30UL) != 0)   busy = 0x01;
        if (REG8(0x00114D0DUL) & 0x01) busy = 0x01;
        if (REG8(0x00114D0DUL) & 0x02) busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00FFFEC6UL) == 0 && module_link_quiet() == 0) busy = 0x01;
        if (REG8(0x00114D20UL) < 0x0A) busy = 0x01;
        break;

    case 0x05:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        REG8(0x00114D55UL) = 0x00;
        REG8(0x00114D54UL) = 0x00;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        break;

    case 0x06:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        REG8(0x00114D54UL) = 0x00;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00114D3DUL) != 0)   busy = 0x01;
        break;

    case 0x07:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        if (REG8(0x00114D30UL) != 0)   busy = 0x01;
        if (REG8(0x00104074UL) != 0)   busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (module_link_quiet() == 0)  busy = 0x01;
        break;

    case 0x08:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG8(0x00104078UL) != 0)   busy = 0x01;
        if (REG8(0x0011A349UL) != 0)   busy = 0x01;
        if (REG8(0x00114D30UL) != 0)   busy = 0x01;
        if (REG16(0x0011A346UL) != 0)  busy = 0x01;
        break;

    case 0x09:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        if (REG8(0x00104078UL) != 0)   busy = 0x01;
        if (REG8(0x00114D30UL) != 0)   busy = 0x01;
        if (REG8(0x0011A349UL) != 0)   busy = 0x01;
        if (REG8(0x00114D71UL) != 0)   busy = 0x01;
        if (REG16(0x0011A346UL) != 0)  busy = 0x01;
        break;

    case 0x0A:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        if (REG8(0x00114D5DUL) != 0) {
            module_switches_show();
            busy = 0x01;
        }
        break;

    default:
        if (REG8(0x00114D0EUL) & 0x20) busy = 0x01;
        break;
    }

    return (u8)(busy != 0 ? 0x01 : 0x00);
}

/* H'247CF4. Whether the module screen may be left: anything but H'0D is
 * free to go, and H'0D only while the switches are not being reported. */
u8 module_screen_free(void)
{
    if (REG8(0x00FFFEC5UL) != 0x0D) return 0x01;
    if (REG8(0x00114D5DUL) == 0)    return 0x01;
    return 0x00;
}

/* H'246E2C. The module told to stop reporting its switches. */
void module_switches_stop(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    REG8(0x00114D5DUL) = 0x00;
    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A326UL) = 0x14;
    link_send_start();
}

/* H'2466AA and H'2467AC. The module's switch settings fetched and shown
 * twice over: the four lamps drawn from what H'114D0F holds now, then the
 * module asked to report -- message H'12 for the first, H'13 for the
 * second -- the link waited out, and the four lamps drawn again from the
 * answer.
 *
 * The two are the same routine with one number changed. Both are written
 * out in full in the ROM and both are reproduced.
 */
static void module_lamps_from_byte(void)
{
    module_lamp_pair((u8)((REG8(0x00114D0FUL) & 0x01) == 0x01 ? 0x01 : 0x00));
    module_lamp_b((u8)((REG8(0x00114D0FUL) & 0x10) == 0x10 ? 0x01 : 0x00));
    module_lamp_c((u8)((REG8(0x00114D0FUL) & 0x04) == 0x04 ? 0x01 : 0x00));
    module_lamp_d((u8)((REG8(0x00114D0FUL) & 0x08) == 0x08 ? 0x01 : 0x00));
}

static void module_switches_ask(u8 message)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    REG8(0x00114D5DUL) = 0x00;
    module_lamps_from_byte();

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A326UL) = message;
    link_send_start();

    while ((REG8(0x00114D0EUL) & 0x21) != 0 ||
           REG8(0x0011F09CUL) != 0 || REG8(0x0011F0B4UL) != 0) {
        rom_host_service();
    }

    module_lamps_from_byte();
}

void module_switches_ask_12(void) { module_switches_ask(0x12); }
void module_switches_ask_13(void) { module_switches_ask(0x13); }

/* H'2468AE. The switch reporting turned off, or -- when it was off already
 * -- the module told to stop and the link waited out. */
void module_switches_toggle(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    if (REG8(0x00114D5DUL) != 0) {
        REG8(0x00114D5DUL) = 0x00;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x14;
        link_send_start();
        return;
    }

    REG8(0x0011F09FUL) = 0x04;
    REG8(0x0011F0A0UL) = 0x0D;
    link_send_start();

    while ((REG8(0x00114D0EUL) & 0x22) != 0 ||
           REG8(0x0011F09CUL) != 0 || REG8(0x0011F0B4UL) != 0) {
        rom_host_service();
    }
}

/* H'24691C. The hoop sent home: the offsets forgotten, the module told to
 * take the frame off and then to find its own zero, with a second of grace
 * after each. Answers 1 only if the link stayed quiet the whole way. */
u8 module_hoop_home(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return 0x00;

    if (REG8(0x00114D5DUL) != 0) {
        REG8(0x00114D5DUL) = 0x00;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x14;
        link_send_start();
        if (link_wait_idle() == 0) return 0x00;
    }

    REG8(0x00104CEAUL) = 0x00;
    REG8(0x00104CEBUL) = 0x00;
    REG8(0x0011F09FUL) = 0x0D;
    REG8(0x0011F0A0UL) = 0x00;
    link_send_start();
    if (link_wait_idle() == 0) return 0x00;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A31EUL) = 0x01;
    link_send_start();
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return 0x00;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A321UL) = 0x09;
    REG8(0x0011F0A0UL) &= (u8)~0x08;
    link_send_start();
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return 0x00;

    return 0x01;
}

/* H'246D86. Leaving the hoop screen: the module's state put back to nothing,
 * the frame's two words for the current hoop zeroed, and the module told
 * about it. */
void module_hoop_leave(void)
{
    REG8(0x00114D4CUL) = 0x00;
    if (link_wait_idle() == 0) return;

    REG8(0x0011F09FUL) = 0x0D;
    REG8(0x0011F0A0UL) = 0x01;
    link_send_start();
    link_delay(0x07D0);
    if (link_wait_idle() == 0) return;

    REG16(0x00119F72UL +
          (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4))) = 0;
    REG16(0x00119F74UL +
          (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4))) = 0;

    REG8(0x0011F09FUL) = 0x02;
    link_send_start();
    (void)link_wait_idle();
}

/* H'2469F0. The eighth direction, which does not fit the row above: both
 * offsets down at once. */
void module_hoop_up_left(void)
{
    if (link_wait_idle() == 0) return;
    if (abs_short((short)(signed char)REG8(0x00104CEAUL)) > 0x0064) return;
    if (abs_short((short)(signed char)REG8(0x00104CEBUL)) > 0x0064) return;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A321UL) = 0x08;
    REG8(0x0011F0A0UL) |= 0x08;
    link_send_start();

    REG8(0x00104CEAUL) = (u8)(REG8(0x00104CEAUL) - 1);
    REG8(0x00104CEBUL) = (u8)(REG8(0x00104CEBUL) - 1);
    hoop_offsets_draw();
}

/* H'246E5C. The hoop taken back to its own zero, in three steps with a
 * picture drawn for each: the offsets forgotten and the frame taken off,
 * the frame put back, and the module sent home. */
void module_hoop_reset(void)
{
    module_link_wake();
    if (link_wait_idle() == 0) return;

    REG8(0x00104CEAUL) = 0x00;
    REG8(0x00104CEBUL) = 0x00;
    REG8(0x0011F09FUL) = 0x0D;
    REG8(0x0011F0A0UL) = 0x00;
    link_send_start();
    module_step_picture(0x01, 0x01);
    if (link_wait_idle() == 0) return;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A31EUL) = 0x01;
    link_send_start();
    module_step_picture(0x02, 0x01);
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A321UL) = 0x09;
    REG8(0x0011F0A0UL) |= 0x08;
    link_send_start();
    module_step_picture(0x03, 0x01);
    link_delay(0x03E8);
    if (link_wait_idle() == 0) return;

    hoop_offsets_draw();
}

/* H'22F85E. Screen H'4A's press: the hoop moved by hand.
 *
 * Eleven boxes -- the reset, the eight directions, and two ways out -- and
 * the module asked whether it is busy before any of them is acted on.
 * H'11F09A remembers what the module was doing so that leaving can put it
 * back.
 */
u8 hoop_nudge_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000B, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (REG8(0x00114D4CUL) != 0x0B) REG8(0x0011F09AUL) = REG8(0x00114D4CUL);
    REG8(0x00114D4CUL) = 0x0B;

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
        REG8(0x00114D4CUL) = REG8(0x0011F09AUL);
        screen_switch(0x4A, 0x01, 0x00);
        break;

    default:
        screen_stack_pop();
        REG8(0x00114D4CUL) = REG8(0x0011F09AUL);
        screen_switch(0x4A, 0x01, 0x00);
        break;
    }

    return 0x00;
}

/* H'22F9AC. Screen H'1F's press: the module's own settings.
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

    REG8(0x00114D4CUL) = 0x0A;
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
 * bytes to a row, thirty-five rows -- kept in RAM from H'104D07 on, one per
 * pattern of the design the slot names. H'0FFE5C plus the design's own
 * number says how many there are.
 *
 * The strip is a window H'2F to H'EA across and H'9E to H'C1 down, scrolled
 * a pixel at a time by reading and writing the front buffer. H'103FF8 is how
 * far along it the cursor has got, H'103FF9 which entry the cursor is on and
 * H'104004 how many entries there are. The entries themselves are two byte
 * arrays: H'104006 the pattern numbers and H'10401B the widths, both indexed
 * from H'01.
 */
#define MOD_STRIP_X0    0x002F
#define MOD_STRIP_X1    0x00EA
#define MOD_STRIP_Y0    0x009E
#define MOD_STRIP_Y1    0x00C1
#define MOD_LINE_TOP    0x00A1
#define MOD_LINE_BASE   0x00BE
#define MOD_STRIP_SPAN  0x00BB
#define MOD_BITMAPS     0x00104D07UL
#define MOD_BITMAP_LEN  0x00AF
#define MOD_AT          REG8(0x00103FF8UL)   /* how far along the strip */
#define MOD_POS         REG8(0x00103FF9UL)   /* which entry the cursor is on */
#define MOD_COUNT       REG8(0x00104004UL)   /* how many entries */
#define MOD_NUMBERS     0x00104005UL         /* +1 for entry one */
#define MOD_WIDTHS      0x0010401AUL
#define MOD_PAGE        REG8(0x00114D70UL)   /* the first thumbnail shown */
#define MOD_SAVE        0x000F1610UL

/* How many patterns the design in the current slot has. */
static u8 module_thumb_total(void)
{
    const u32 e = (u32)(long)(short)(u16)(0x0012 * (u16)REG8(0x0011A36CUL));
    const u8  k = REG8(0x0011A126UL + e);

    return REG8(0x000FFE5CUL + (u32)k);
}

/* H'2480C6. A rectangle of the front buffer put back to black. */
void module_box_clear(u16 x0, u16 y0, u16 x1, u16 y1)
{
    draw_rect(x0, y0, x1, y1, LCD_FRAME_A, 0x00, 0x01);
}

/* H'247AB0, H'247AFC, H'247B94 and H'247B48. The four arrows, each with a
 * picture for lit and one for not. The first two page the thumbnails and the
 * other two walk the strip. */
void module_page_arrow_back(u8 on)
{
    if (on != 0) hitbox_blit(0x0010, LCD_FRAME_A, 0x0034E46CUL);
    else         hitbox_blit(0x0010, LCD_FRAME_A, 0x0034E4A8UL);
}

void module_page_arrow_on(u8 on)
{
    if (on != 0) hitbox_blit(0x0011, LCD_FRAME_A, 0x0034E4E4UL);
    else         hitbox_blit(0x0011, LCD_FRAME_A, 0x0034E520UL);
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

/* H'2387BC. One row of the picking grid: five cells of H'24 pixels, each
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

/* H'239048. One bitmap drawn where it is asked for, read the same way.
 *
 * [wide] is what tells the preview at the top of the screen from the strip
 * along the bottom. Wide blacks the whole H'24 cell, writes the width it
 * found into H'103FF6 for the caller to insert with, and draws the pattern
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
                            REG8(0x00103FF6UL) = (u8)(px - 1);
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

/* H'239474 and H'23954C. The strip shifted sideways by [n] pixels, read and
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

/* H'239CA2. The line under the strip that says where the next pattern will
 * go. Moving it takes it away from where it was; standing still it blinks,
 * off at H'64 of its own counter and on again at H'C8.
 *
 * [on] of nought does not draw at all: it only forgets where the line was,
 * so that the next call puts one down rather than taking one away. */
void module_cursor_line(u8 on)
{
    u16 tick;

    if (on == 0) { REG8(0x0011F34EUL) = 0x00; return; }
    if (REG8(0x00114D54UL) != 0) return;

    if (REG8(0x0011F34EUL) != MOD_AT) {
        const u16 x = (u16)((u16)REG8(0x0011F34EUL) + MOD_STRIP_X0);

        draw_line(x, MOD_LINE_TOP, x, MOD_LINE_BASE, LCD_FRAME_A, 0x00);
        REG8(0x0011F34EUL) = MOD_AT;
        return;
    }

    tick = REG16(0x0011F34CUL);
    if (tick == 0x0064 || tick == 0x00C8) {
        const u16 x = (u16)(u8)(MOD_AT + MOD_STRIP_X0);

        if (tick == 0x0064) {
            draw_line(x, MOD_LINE_TOP, x, MOD_LINE_BASE, LCD_FRAME_A, 0x00);
        }
        if (REG16(0x0011F34CUL) == 0x00C8) {
            draw_line(x, MOD_LINE_TOP, x, MOD_LINE_BASE, LCD_FRAME_A, 0x03);
        }
    }

    tick = REG16(0x0011F34CUL);
    if ((short)tick > 0x00C8) { tick = 0; REG16(0x0011F34CUL) = 0; }
    REG16(0x0011F34CUL) = (u16)(tick + 1);
}

/* H'23988E. One pattern put into the list at the cursor. Past the end it is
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

/* H'239964. One pattern taken out of the list at [from], and the strip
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

/* H'238E16 and H'238F14. The grid paged back and on by a row of five. Both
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

    left = (u16)((u16)module_thumb_total() - (u16)MOD_PAGE);
    room = (short)left;
    if (room > 0x0005) room = 0x0005;
    if (room >= 0) module_thumb_row_draw(0x00, (u16)MOD_PAGE, (u8)room);

    if (MOD_PAGE != 0) module_page_arrow_back(0x01);
    else               module_page_arrow_back(0x00);

    if ((short)((u16)module_thumb_total() - (u16)MOD_PAGE) > 0x000F) {
        module_page_arrow_on(0x01);
    } else {
        module_page_arrow_on(0x00);
    }
}

void module_thumb_page_on(void)
{
    u16 left;
    short room;

    if ((short)((u16)module_thumb_total() - (u16)MOD_PAGE) <= 0x000F) return;
    MOD_PAGE = (u8)(MOD_PAGE + 5);

    region_copy(0x0006, 0x0051, 0x00C5, 0x009B, 0x002A,
                LCD_FRAME_A, LCD_FRAME_A);

    left = (u16)((u16)module_thumb_total() - (u16)((u16)MOD_PAGE + 0x000A));
    room = (short)left;
    if (room > 0x0005) room = 0x0005;
    if (room >= 0) {
        module_thumb_row_draw(0x02, (u16)((u16)MOD_PAGE + 0x000A), (u8)room);
    }

    if (MOD_PAGE != 0) module_page_arrow_back(0x01);
    else               module_page_arrow_back(0x00);

    if ((short)((u16)module_thumb_total() - (u16)MOD_PAGE) > 0x000F) {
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

/* H'239628 and H'239754. The cursor one entry back and one entry on.
 *
 * Both move the cursor first and then decide whether the strip has to move
 * with it: while the entry fits in what is already showing, only H'103FF8
 * changes, and when it does not the strip is scrolled by as much as is
 * needed and the entry that has come into view is drawn.
 */
void module_list_back(void)
{
    u16 width, over, num;

    if (MOD_POS == 0) return;

    width = (u16)REG8(MOD_WIDTHS + (u32)MOD_POS);
    REG16(0x00103FFAUL) = (u16)(REG16(0x00103FFAUL) - width);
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
    REG16(0x00103FFEUL) = (u16)(REG16(0x00103FFEUL) - over);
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
    REG16(0x00103FFAUL) = (u16)(REG16(0x00103FFAUL) + width);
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
    REG16(0x00103FFEUL) = (u16)(REG16(0x00103FFEUL) + over);
    module_strip_scroll((u8)over, 0x00);
    module_thumb_draw((u16)((u16)((u16)MOD_AT - width) + MOD_STRIP_X0),
                      MOD_STRIP_Y0, 0x0000,
                      (const u8 *)(MOD_BITMAPS +
                          (u32)(long)(short)(u16)(num * MOD_BITMAP_LEN)));
}

/* H'239B00. The entry the cursor is on taken out.
 *
 * The last entry of all is the easy one: the cursor comes back by its width
 * and the space it filled is blacked. Anywhere else the strip has to close
 * up behind it, which is what H'239964 is for. Either way, when the entry is
 * wider than what is showing to the left of the cursor the strip is put back
 * to its start first.
 */
void module_list_delete(void)
{
    u16 width, over;

    if (MOD_POS == 0) return;

    width = (u16)REG8(MOD_WIDTHS + (u32)MOD_POS);
    REG16(0x00103FFAUL) = (u16)(REG16(0x00103FFAUL) - width);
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
            REG16(0x00103FFEUL) = (u16)(REG16(0x00103FFEUL) - over);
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
        REG16(0x00103FFEUL) = (u16)(REG16(0x00103FFEUL) - over);
        module_list_remove_draw((u8)over, (u8)(MOD_POS - 1));
    }

    module_list_arrows();
}

/* H'2391B0. One of the fifteen thumbnails pressed: the pattern it stands for
 * added to the list at the cursor.
 *
 * Twenty is the most the list holds, and asking for a twenty-first only
 * claims the link for message H'17. The first one added clears the two
 * counters at H'11F348.
 *
 * The picture is drawn twice: once wide, into the preview at the top -- which
 * is what leaves the pattern's width in H'103FF6 for the insert to carry --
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
        REG16(0x0011F348UL) = 0x0000;
        REG16(0x0011F34AUL) = 0x0000;
    }

    num = (u16)((u16)((u16)MOD_PAGE + (u16)box) - 1);
    if ((short)((u16)module_thumb_total() - 1) < (short)num) return;

    bits = (const u8 *)(MOD_BITMAPS +
               (u32)(long)(short)(u16)(num * MOD_BITMAP_LEN));

    module_thumb_draw(0x008A, 0x0003, 0x0001, bits);
    module_list_insert(REG8(0x00103FF6UL), (u16)(u8)(num + 1));

    width = (u16)REG8(MOD_WIDTHS + (u32)MOD_POS);
    REG16(0x00103FFAUL) = (u16)(REG16(0x00103FFAUL) + width);
    REG16(0x00103FFCUL) = (u16)(REG16(0x00103FFCUL) + width);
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
            REG16(0x00103FFEUL) = (u16)(REG16(0x00103FFEUL) + (u16)over);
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
        REG16(0x00103FFEUL) = (u16)(REG16(0x00103FFEUL) + (u16)over);
        module_strip_scroll_at((u8)over, 0x00);
        x = (u16)((u16)((u16)MOD_AT - width) + MOD_STRIP_X0);
    }

    module_thumb_draw(x, MOD_STRIP_Y0, 0x0000, bits);

    module_list_arrow_back(0x01);
    region_copy(MOD_STRIP_X0, MOD_STRIP_Y0, MOD_STRIP_X1, MOD_STRIP_Y1,
                MOD_STRIP_Y0, LCD_FRAME_A, MOD_SAVE);
}

/* H'23042A, H'230448 and H'2304C0. Three ways out of the module's screens,
 * each saying what the module is doing next before it goes. */
void module_go_stitch(void)
{
    REG8(0x00114D4CUL) = 0x03;
    screen_switch(0x14, 0x01, 0x00);
}

void module_go_menu(void)
{
    REG8(0x00114D4CUL) = 0x02;
    screen_switch(0x13, 0x01, 0x00);
}

void module_go_sewing(void)
{
    REG8(0x00114D4CUL) = 0x04;
    screen_switch(0x23, 0x01, 0x00);
}

/* H'239DBE. The key that sends the list to the module, one step of it a
 * pass. H'104002 is which step; every step but the first waits for the link
 * to be quiet before it does anything and then counts on.
 *
 * Step nought is the one that decides: with nothing in the list it puts the
 * three counters of the current design back to nought and leaves for the
 * menu or the stitch screen, and with something in it, it goes to the sewing
 * screen and lets the rest of the steps run.
 */
void module_send_step(void)
{
    const u8 st = REG8(0x00104002UL);

    if (st == 0x00) {
        const u32 e = (u32)(long)(short)(u16)(
                          (u16)(REG8(0x0011A126UL + (u32)(long)(short)(u16)(
                              0x0012 * (u16)REG8(0x0011A36CUL))) << 1));

        REG8(0x00114D53UL) = 0x00;
        REG8(0x00104000UL) = 0x00;
        REG16(0x00104C6EUL + e) = 0x0000;
        REG16(0x00104CA6UL + e) = 0x0000;
        REG16(0x00104C36UL + e) = 0x0000;

        if (MOD_COUNT != 0) {
            module_go_sewing();
            REG8(0x00114D4BUL) = MOD_COUNT;
            REG8(0x00104001UL) = 0xFF;
            REG8(0x00104002UL) = (u8)(REG8(0x00104002UL) + 1);
            return;
        }

        REG8(0x00104002UL) = 0x00;
        REG8(0x00114D4CUL) = 0x00;
        REG8(0x00114D4FUL) = 0x00;
        if (REG8(0x00114D5BUL) == 0x01) module_go_stitch();
        else                            module_go_menu();
        REG8(0x00114D3CUL) = 0x01;
        if (REG8(0x00114D56UL) == 0) REG8(0x00114D67UL) = 0x01;
        return;
    }

    if (st == 0x01) {
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        REG8(0x0011F09FUL) = 0x0C;
        link_send_start();
        REG8(0x00104002UL) = (u8)(REG8(0x00104002UL) + 1);
        return;
    }

    if (st == 0x02) {
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        link_delay(0x0064);
        REG8(0x00104002UL) = (u8)(REG8(0x00104002UL) + 1);
        return;
    }

    if (st == 0x03) {
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        stitch_reset_current();
        REG8(0x0011F09FUL) = 0x02;
        link_send_start();
        REG8(0x00104002UL) = (u8)(REG8(0x00104002UL) + 1);
        return;
    }

    if (st == 0x04) {
        if (REG8(0x0011F09CUL) != 0) return;
        if (REG8(0x0011F0B4UL) != 0) return;
        module_hoop_check((u8 *)0x00104002UL);
        return;
    }

    if (st == 0x05) {
        REG8(0x00114D31UL) = 0x01;
        REG8(0x00114D30UL) = 0x03;
        REG8(0x00104002UL) = 0x00;
    }
}

/* H'22F756. Screen H'38's press: fifteen thumbnails, two arrows to page
 * them, two more to walk the strip, a key that takes an entry out and a key
 * that sends the lot. Nothing happens at all while the module is still busy
 * with whatever H'114D4C says it is doing. */
void module_pattern_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0015, &value, &index) != 0x03) return;
    message_show_held(index);

    REG8(0x00114D4CUL) = 0x06;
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
 * H'242A8E's pattern store: H'10C237 up to but not including H'113767. */
void stream_clear(void)
{
    u32 p;

    for (p = 0x0010C237UL; p < 0x00113767UL; p++) REG8(p) = 0x00;
}

/* H'2174DE, H'21760E, H'21765A, H'21752A, H'217576 and H'2175C2. Six labels
 * in six fixed places, all in the same font, all centred. */
void module_label_right_top(const char *str)
{
    text_draw(str, 0x00F1, 0x0010, 0x0113, 0x0019, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void module_label_right_mid(const char *str)
{
    text_draw(str, 0x00F1, 0x005E, 0x0113, 0x0067, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void module_label_right_low(const char *str)
{
    text_draw(str, 0x00F1, 0x0085, 0x0113, 0x008E, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void module_label_right_foot(const char *str)
{
    text_draw(str, 0x00F1, 0x00D5, 0x010C, 0x00DE, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void module_label_mid_top(const char *str)
{
    text_draw(str, 0x0078, 0x0010, 0x009A, 0x0019, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

void module_label_mid_second(const char *str)
{
    text_draw(str, 0x0078, 0x0037, 0x009A, 0x0040, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

/* H'242C84. True when bit 6 of H'114D0F is down -- the bit the sewing screen
 * puts up when the module has something to report. */
u8 module_nothing_to_report(void)
{
    if (REG8(0x00114D0FUL) & 0x40) return 0x00;
    return 0x01;
}

/* H'242C96. Whether the hoop that is on is one that can be sewn: the top
 * three bits of H'114D11 name it, and two of the eight are allowed -- H'40
 * with bit 4 up and word H'114D0A's bit H'4000 down, or H'60 with bit 1 of
 * H'114D0F up. */
u8 module_hoop_sewable(void)
{
    if ((u8)(REG8(0x00114D11UL) & 0xE0) == 0x40 &&
        (REG8(0x00114D11UL) & 0x10) &&
        !(REG16(0x00114D0AUL) & 0x4000)) {
        return 0x01;
    }
    if ((REG8(0x00114D0FUL) & 0x02) &&
        (u8)(REG8(0x00114D11UL) & 0xE0) == 0x60) {
        return 0x01;
    }
    return 0x00;
}

/* H'244828. Whether the slot's own block says it is the one design the
 * machine treats specially: four of its sixteen bytes have to read H'32,
 * H'32, nought and H'24. */
u8 module_slot_is_plain(void)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4));

    if (REG8(0x00119F66UL + e) != 0x32) return 0x00;
    if (REG8(0x00119F67UL + e) != 0x32) return 0x00;
    if (REG8(0x00119F6BUL + e) != 0x00) return 0x00;
    if (REG8(0x00119F6CUL + e) != 0x24) return 0x00;
    return 0x01;
}

/* H'23A980. The colour the module has asked for, checked against how many
 * the pattern has: H'104071 says which of the two counts is the live one.
 *
 * Four is taken off the number all the way through -- the first four
 * messages are not colours. H'104070 keeps the answer whatever happens and
 * H'1040B9 keeps it only while it is inside the count. */
u8 module_colour_check(u8 asked)
{
    const u8 count = (REG8(0x00104071UL) == 0x01) ? REG8(0x0010406EUL)
                                                  : REG8(0x0010406FUL);
    const u16 n = (u16)((u16)asked - 4);

    REG8(0x00104070UL) = (u8)(asked - 4);

    if ((short)n > 0x000F) return 0x01;
    if ((short)n > (short)((u16)count + 1)) return 0x01;

    if ((short)n > (short)(u16)count) REG8(0x001040B9UL) = 0x00;
    else                              REG8(0x001040B9UL) = (u8)(asked - 4);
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

/* H'24A336. A box put back to plain and then pressed again, which is what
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
    REG8(0x00114D4CUL) = 0x0C;
    screen_switch(0x4C, 0x01, 0x00);
}

void module_go_report(void)
{
    REG8(0x00114D4CUL) = 0x0E;
    screen_switch(0x49, 0x01, 0x00);
}

/* H'2302D0. The module's rectangle put back from the buffer it is kept in.
 * The first time through there is nothing kept yet: bit 4 of H'114D0E goes
 * up instead, which is what asks for it. */
void module_area_restore(void)
{
    if (REG8(0x0011F2E4UL) == 0) {
        REG8(0x00114D0EUL) |= 0x10;
        REG8(0x0011F2E4UL) = 0x01;
        return;
    }
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                0x000ECB10UL, LCD_FRAME_A);
}

/* H'217C4E. Box four lit or put back, and lit again from scratch when it was
 * in the kind that does not repaint. */
void module_box4_press(u8 on)
{
    if (on != 0) {
        if (hitbox_kind(0x0004) == 0x01) {
            hitbox_set_state(0x0004, 0x0004, 0x00, 0);
        }
        hitbox_set_state(0x0004, 0x0004, 0x01, 0);
    } else {
        hitbox_set_state(0x0004, 0x0004, 0x00, 0);
    }
}

/* H'217CAA. Boxes three and four as a pair: one lit is the other plain. */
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

/* H'217E5A. The lit box moved: the one asked for is lit and the one H'11B116
 * remembers is put back. A box of the kind that is already lit is left
 * alone, and so is the memory. */
void module_lit_box(u16 box)
{
    if (hitbox_kind(box) == 0x01) return;

    hitbox_set_state(box, box, 0x01, 0);
    if (box == REG16(0x0011B116UL)) return;

    hitbox_set_state(REG16(0x0011B116UL), REG16(0x0011B116UL), 0x00, 0);
    REG16(0x0011B116UL) = box;
}

/* H'2323AA and H'2478E8. Box three and box H'0A greyed and then blanked --
 * two calls, because the two states draw different things -- unless the bit
 * that says they are wanted is up. */
void module_box3_grey(void)
{
    if (REG8(0x00114D0FUL) & 0x02) return;
    hitbox_set_state(0x0003, 0x0003, 0x02, 0);
    hitbox_set_state(0x0003, 0x0003, 0x04, 0);
}

void module_boxA_grey(void)
{
    if (REG8(0x0011F538UL) & 0x01) return;
    hitbox_set_state(0x000A, 0x000A, 0x02, 0);
    hitbox_set_state(0x000A, 0x000A, 0x04, 0);
}

/* H'233BF4. Bit 2 of the byte at H'FFFD1C put down. What the bit drives is
 * not visible from here; it is cleared before a byte goes into the transmit
 * register and it has a routine of its own because two places do it. */
void link_line_release(void)
{
    REG8(0xFFFD1CUL) = (u8)(REG8(0xFFFD1CUL) & (u8)~0x04);
}

/* H'22FBD8. The module's rectangle put away into the buffer it is kept in --
 * the mirror of H'2302D0, and it does nothing until that has been asked for
 * once. */
void module_area_save(void)
{
    if (REG8(0x0011F2E4UL) == 0) return;
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                LCD_FRAME_A, 0x000ECB10UL);
}

/* H'23040C. The way out to the settings menu. The module is told the screen
 * is going -- message H'07 -- but only while the link is quiet and only when
 * H'114D0F bit 6 says there is something to tell it, and then it waits for
 * the message to go out before it leaves. */
void module_go_settings(void)
{
    if (module_link_quiet() != 0 && (REG8(0x00114D0FUL) & 0x40)) {
        REG8(0x0011F09FUL) = 0x07;
        REG8(0x00114D0FUL) = (u8)(REG8(0x00114D0FUL) & (u8)~0x40);
        link_send_start();
        while (module_link_quiet() == 0) rom_host_service();
    }

    screen_switch(0x12, 0x01, 0x00);
    REG8(0x00114D4CUL) = 0x01;
}

/* H'2321B6. The label under the speed bar: the slot's own byte at H'119F70
 * divided by five, or the word "off" when it is nought. The buffer starts as
 * six bytes copied out of H'24E32C, which are all nought. */
void module_label_speed(void)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4));
    char text[6];
    u8 k;

    for (k = 0; k < 3; k++) {
        REG16((u32)(text) + 2u * k) = REG16(0x00250776UL + 2u * k);
    }

    if (REG8(0x00119F70UL + e) != 0) {
        int_to_decimal((short)(u16)(REG8(0x00119F70UL + e) / 5), text);
    } else {
        str_copy(text, (const char *)0x00250AE4UL);
    }

    text_draw(text, 0x00F3, 0x00A8, 0x0111, 0x00B4, 0x0001, 0x02,
              (const u8 *)0x00119776UL);
}

/* H'23A9D6. The colour strip: fifteen boxes, one for each colour the pattern
 * has, each painted for whether it is inside the count. The one the module
 * is on is left alone. Under it, the percentage done and the bar beside it,
 * which never go backwards -- H'114D14 is what the module last said and the
 * larger of the two is the one drawn. */
void module_colours_show(void)
{
    u8 count, pct;
    u16 box;

    if (REG8(0x00114D71UL) != 0) return;

    count = (REG8(0x00104071UL) == 0x01) ? REG8(0x0010406EUL)
                                         : REG8(0x0010406FUL);

    for (box = 0x0005; box <= 0x0013; box++) {
        if ((u16)(box - 4) == (u16)REG8(0x00104070UL)) continue;
        if ((short)(u16)(box - 4) > (short)(u16)count) hitbox_paint(box, 0x00);
        else                                           hitbox_paint(box, 0x01);
    }

    if (count > 0x0F) pct = 0x64;
    else pct = (u8)((u16)((u16)(0x0064 * (u16)count) / 0x000F));

    if ((REG8(0x00114D0FUL) & 0x02) || (REG8(0x00114D0FUL) & 0x01)) {
        label_percent_left(REG8(0x00114D14UL) <= pct ? pct
                                                     : REG8(0x00114D14UL));
        module_progress_bar(REG8(0x00114D14UL) <= pct
                                ? (u16)pct : (u16)REG8(0x00114D14UL));
    } else {
        label_percent_left(0x00);
        module_progress_bar(0x0000);
    }
}

/* H'2448F8. A message from the module that takes the screen away.
 *
 * Only four of the twelve states listen at all, and H'07 listens to one code
 * only. H'80 and H'81 want something to report; H'82 and H'84 want H'11F332
 * up, which is what says a stop has been asked for. The two numbers left in
 * H'11F330 and H'11F331 are what the screen that follows draws.
 */
u8 module_fault_report(u8 code)
{
    const u8 state = REG8(0x00114D4CUL);

    if (!(state == 0x04 || (state >= 0x08 && state < 0x0A))) {
        if (state != 0x07) return 0x00;
        if (code == 0x83) {
            REG8(0x0011F330UL) = 0x07;
            REG8(0x0011F331UL) = 0x07;
            module_go_report();
            return 0x01;
        }
    }

    if (code == 0x80) {
        if (module_nothing_to_report() != 0) return 0x00;
        REG8(0x0011F330UL) = REG8(0x00114D4CUL);
        REG8(0x0011F331UL) = REG8(0x00114D4CUL);
        module_go_check();
        return 0x01;
    }

    if (code == 0x81) {
        if (module_nothing_to_report() != 0) return 0x00;
        REG8(0x0011F332UL) = 0x00;
        REG8(0x0011F330UL) = REG8(0x00114D4CUL);
        if (REG8(0x00114D5BUL) == 0x01) REG8(0x0011F331UL) = 0x03;
        else                            REG8(0x0011F331UL) = 0x02;
        module_go_check();
        return 0x01;
    }

    if (code == 0x82) {
        if (REG8(0x0011F332UL) == 0) return 0x00;
        REG8(0x00114D46UL) = 0x01;
        REG8(0x0011F332UL) = 0x00;
        REG8(0x0011F330UL) = REG8(0x00114D4CUL);
        REG8(0x0011F331UL) = REG8(0x00114D4CUL);
        module_go_check();
        return 0x01;
    }

    if (code == 0x84) {
        if (REG8(0x0011F332UL) == 0) return 0x00;
        REG8(0x00114D46UL) = 0x01;
        REG8(0x0011F332UL) = 0x00;
        REG8(0x0011F330UL) = REG8(0x00114D4CUL);
        if (REG8(0x00114D5BUL) == 0x01) REG8(0x0011F331UL) = 0x03;
        else                            REG8(0x0011F331UL) = 0x02;
        module_go_check();
        return 0x01;
    }

    return 0x00;
}

/* H'23F6AA. Every one of the twenty-eight slots put back to nothing: the
 * H'12-byte block at H'11A126 and the H'10-byte one at H'119F66, then the
 * dozen odds and ends that go with them and the stitch stream. */
void module_slots_clear(void)
{
    u8 s, k;

    for (s = 0; s < 0x1C; s++) {
        const u32 e = (u32)(long)(short)(u16)(0x0012 * (u16)s);

        for (k = 0; k < 0x0C; k++) {
            REG8(0x0011A12CUL +
                 (u32)(long)(short)(u16)((u16)(0x0012 * (u16)s) + (u16)k)) = 0x00;
        }
        REG8(0x0011A126UL + e) = 0x00;
        REG8(0x0011A127UL + e) = 0x00;
        REG8(0x0011A128UL + e) = 0x00;
        REG8(0x0011A129UL + e) = 0x00;
        REG8(0x0011A12AUL + e) = 0x00;
        REG8(0x0011A12BUL + e) = 0x00;
    }

    for (s = 0; s < 0x1C; s++) {
        const u32 e = (u32)(long)(short)(u16)((u16)((u16)s << 4));

        REG16(0x00119F72UL + e) = 0x0000;
        REG16(0x00119F74UL + e) = 0x0000;
        REG8(0x00119F66UL + e) = 0x32;
        REG8(0x00119F67UL + e) = 0x32;
        REG8(0x00119F68UL + e) = 0x32;
        REG8(0x00119F69UL + e) = 0x32;
        REG8(0x00119F6AUL + e) = 0x5F;
        REG8(0x00119F6BUL + e) = 0x00;
        REG8(0x00119F6CUL + e) = 0x24;
        REG8(0x00119F6DUL + e) = 0x32;
        REG8(0x00119F6EUL + e) = 0x32;
        REG8(0x00119F6FUL + e) = 0x00;
        REG8(0x00119F70UL + e) = 0x00;
        REG8(0x00119F71UL + e) = 0x00;
    }

    REG8(0x0011A34CUL) = 0x00;
    REG8(0x0011A34BUL) = 0x00;
    REG16(0x0011A346UL) = 0x0000;
    REG8(0x0011A348UL) = 0x00;
    REG8(0x0011A349UL) = 0x00;
    REG8(0x0011A34AUL) = 0x00;
    REG8(0x0011A34DUL) = 0x00;
    REG8(0x0011A34EUL) = 0x00;
    REG8(0x0011A36CUL) = 0x00;
    REG16(0x00114D0AUL) = (u16)(REG16(0x00114D0AUL) & (u16)~0x0002);
    REG16(0x0011F2E6UL) = 0x7FFF;
    REG16(0x0011F2E8UL) = 0x7FFF;
    stream_clear();
}

/* The shorter of the two link-quiet tests: three reads rather than six. The
 * routines that wait between messages use this one. */
static u8 link_idle3(void)
{
    if ((REG8(0x00114D0EUL) & 0x21) != 0) return 0x00;
    if (REG8(0x0011F09CUL) != 0) return 0x00;
    if (REG8(0x0011F0B4UL) != 0) return 0x00;
    return 0x01;
}

/* H'247EE6 and H'247FBE. The hoop's own outline, drawn as four lines through
 * the corners at H'11F0E2: x and y of A, then B, then C at H'11F0EC and D at
 * H'11F0EE. One draws into the front buffer and one into the back. */
void module_frame_front(u8 colour)
{
    draw_line(REG16(0x0011F0E2UL), REG16(0x0011F0E6UL),
              REG16(0x0011F0E4UL), REG16(0x0011F0E8UL), LCD_FRAME_A, colour);
    draw_line(REG16(0x0011F0E4UL), REG16(0x0011F0E8UL),
              REG16(0x0011F0ECUL), REG16(0x0011F0F0UL), LCD_FRAME_A, colour);
    draw_line(REG16(0x0011F0ECUL), REG16(0x0011F0F0UL),
              REG16(0x0011F0EEUL), REG16(0x0011F0F2UL), LCD_FRAME_A, colour);
    draw_line(REG16(0x0011F0EEUL), REG16(0x0011F0F2UL),
              REG16(0x0011F0E2UL), REG16(0x0011F0E6UL), LCD_FRAME_A, colour);
}

void module_frame_back(u8 colour)
{
    draw_line(REG16(0x0011F0E2UL), REG16(0x0011F0E6UL),
              REG16(0x0011F0E4UL), REG16(0x0011F0E8UL), LCD_FRAME_B, colour);
    draw_line(REG16(0x0011F0E4UL), REG16(0x0011F0E8UL),
              REG16(0x0011F0ECUL), REG16(0x0011F0F0UL), LCD_FRAME_B, colour);
    draw_line(REG16(0x0011F0ECUL), REG16(0x0011F0F0UL),
              REG16(0x0011F0EEUL), REG16(0x0011F0F2UL), LCD_FRAME_B, colour);
    draw_line(REG16(0x0011F0EEUL), REG16(0x0011F0F2UL),
              REG16(0x0011F0E2UL), REG16(0x0011F0E6UL), LCD_FRAME_B, colour);
}

/* H'23C25C. The colour the module is on, drawn big: a one-bit picture H'48
 * across and H'3E down out of the table at H'1002EE, with a frame round it
 * three pixels out in the front buffer and two in the back. */
void module_colour_swatch(void)
{
    const u32 bits = 0x001002EEUL +
        (u32)(long)(short)(u16)((u16)((u16)REG8(0x00104070UL) - 1) * 0x022E);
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
    const u8 st = REG8(0x00104076UL);

    if (st == 0x00) {
        if (code == 0x09) {
            u8 count;

            if (module_hoop_sewable() == 0) return;
            count = (REG8(0x00104071UL) == 0x01) ? REG8(0x0010406EUL)
                                                 : REG8(0x0010406FUL);
            if (count == 0) return;
            if (REG8(0x00104070UL) > count) return;
            module_colour_swatch();
            REG8(0x00104075UL) = 0x01;
            return;
        }
        if (code == 0x0A) {
            if (module_hoop_sewable() == 0) return;
            REG8(0x00104076UL) = (u8)(REG8(0x00104076UL) + 1);
            return;
        }
        REG8(0x00104076UL) = 0x00;
        REG8(0x0011F35BUL) = 0x00;
        return;
    }

    if (st == 0x01) {
        if (module_link_quiet() == 0) return;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A327UL) = 0x16;
        link_send_start();
        REG8(0x00104076UL) = (u8)(REG8(0x00104076UL) + 1);
        return;
    }

    if (st == 0x02) {
        if (module_link_quiet() == 0) return;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x03;
        link_send_start();
        REG8(0x00104076UL) = (u8)(REG8(0x00104076UL) + 1);
        return;
    }

    if (module_link_quiet() == 0) return;
    REG8(0x00104076UL) = 0x00;
    REG8(0x0011F35BUL) = 0x00;
}

/* H'23A868 and H'23A718. The two corners of the hoop measured.
 *
 * Both send a run of messages with a wait between each, which is why only
 * the ways they turn back are covered by cases: once a message has gone out,
 * only the link's own interrupt ends the wait.
 */
void module_measure_second(void)
{
    if (!(REG8(0x00114D0FUL) & 0x02)) return;
    if (REG8(0x00104071UL) == 0x04) return;

    while (module_link_quiet() == 0) rom_host_service();

    module_box34_pick(0x01);
    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A327UL) = 0x18;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A327UL) = 0x06;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A327UL) = 0x09;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x00104070UL) = 0x00;
    REG8(0x00104071UL) = 0x04;
    module_colours_show();
    REG8(0x00104077UL) = 0x00;
    REG8(0x001040B9UL) = 0x00;
}

void module_measure_first(void)
{
    if (!(REG8(0x00114D0FUL) & 0x02)) return;
    if (REG8(0x00104071UL) == 0x01) return;
    if (!(REG8(0x00114D0FUL) & 0x01)) { (void)link_claim(0x18); return; }

    while (module_link_quiet() == 0) rom_host_service();

    module_box34_pick(0x00);
    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A327UL) = 0x17;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    if ((u8)(REG8(0x00114D11UL) & 0xE0) != 0x40) {
        REG8(0x00104071UL) = 0x01;
        module_measure_second();
        (void)link_claim(0x11);
        return;
    }

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A327UL) = 0x06;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A327UL) = 0x09;
    link_send_start();
    while (link_idle3() == 0) rom_host_service();

    REG8(0x00104070UL) = 0x00;
    REG8(0x00104071UL) = 0x01;
    module_colours_show();
    REG8(0x00104077UL) = 0x00;
    REG8(0x001040B9UL) = 0x00;
}

/* H'2321B4. Another single RTS, between the two label routines. */
void module_label_hook(void)
{
}

/* H'231450 and H'22FF5C. The two ways the hoop's own numbers are shown.
 *
 * The first puts how big the design is -- the two bytes of the slot's block
 * added -- as a percentage in the top right and the weight underneath it,
 * both built in the scratch string at H'11F0D4 with their unit appended.
 *
 * The second is the four numbers of the scaling screen: the two sizes
 * doubled, and two more taken from two hundred, in the four places down the
 * middle and the right.
 */
void module_size_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4));

    int_to_decimal((short)(u16)((u16)REG8(0x00119F67UL + e) +
                               (u16)REG8(0x00119F66UL + e)),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_right_top((const char *)0x0011F0D4UL);

    int_to_decimal((short)REG16(0x0011F090UL), (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x67;
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_right_foot((const char *)0x0011F0D4UL);

    module_size_labels((short)across, (short)down);
    module_area_save();
}

void module_scale_show(u16 across, u16 down)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4));

    int_to_decimal((short)(u16)((u16)REG8(0x00119F66UL + e) << 1),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_mid_top((const char *)0x0011F0D4UL);

    int_to_decimal((short)(u16)((u16)REG8(0x00119F67UL + e) << 1),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_mid_second((const char *)0x0011F0D4UL);

    int_to_decimal((short)(u16)(0x00C8 -
                       (u16)((u16)REG8(0x00119F6DUL + e) << 1)),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_right_low((const char *)0x0011F0D4UL);

    int_to_decimal((short)(u16)(0x00C8 -
                       (u16)((u16)REG8(0x00119F68UL + e) << 1)),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_right_mid((const char *)0x0011F0D4UL);

    module_size_labels((short)across, (short)down);
    module_label_speed();
    module_label_hook();
    module_area_save();
}

/* H'238C36. The whole picking grid laid out: three rows of five, the four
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

/* H'2351F2. The three hoop pictures down the side, lit for the hoops the
 * design still fits in.
 *
 * The design's size comes out of two tables indexed by its own number --
 * H'104C6E across and H'104CA6 down -- doubled and scaled by the slot's own
 * two percentages. Each picture has a pair of limits and goes out as soon as
 * either measurement is past its own.
 */
void module_hoop_pictures(void)
{
    const u32 i2 = (u32)(long)(short)(u16)((u16)(
        (u16)REG8(0x0011A126UL + (u32)(long)(short)(u16)(
            0x0012 * (u16)REG8(0x0011A36CUL))) << 1));
    const u32 s16 = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x0011A36CUL) << 4));

    const float across = (float)(u32)REG16(0x00104C6EUL + i2) * 2.0f *
                         (float)(u32)REG8(0x00119F66UL + s16) / 100.0f;
    const float down   = (float)(u32)REG16(0x00104CA6UL + i2) * 2.0f *
                         (float)(u32)REG8(0x00119F67UL + s16) / 100.0f;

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

/* H'235412. The hoop drawn as a rectangle round the middle of the screen:
 * the two half-sizes at H'11A332 and H'11A334 scaled by H'0.076, taken out
 * from the centre at x H'73 and y H'9E.
 *
 * H'114D0C of seven is the hoop that gets a double outline -- eight lines
 * rather than four, one pair inside the other and two more across it. */
void module_hoop_outline(void)
{
    const float k = 0.0759999976f;
    const short w = (short)(long)((float)(u32)REG16(0x0011A332UL) / 2.0f * k);
    const short h = (short)(long)((float)(u32)REG16(0x0011A334UL) / 2.0f * k);
    const u16 left  = (u16)(0x0073 - w);
    const u16 right = (u16)(w + 0x0073);
    const u16 top   = (u16)(0x009E - h);
    const u16 base  = (u16)(h + 0x009E);

    if (REG8(0x00114D0CUL) == 0x07) {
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

/* H'240A3E. The thirteen steps that fetch a run of patterns out of the
 * module and set the machine up to sew them. H'11A349 walks the steps and
 * [which] of one says it is the stitch screen asking rather than the
 * embroidery one.
 *
 * Step nought is the only one that can answer nought: it wants H'114D0F bit
 * 6 up and one of bits 2 and 3 of H'11A348. Every step after it waits for
 * the link to be quiet and then sends one message; step eight is the one
 * that falls through into step nine rather than ending, which is in the
 * original and is reproduced.
 *
 * Step seven takes the design's number out of H'0FFE40 and folds it into a
 * page and an offset -- H'1B designs to a page -- and step twelve puts the
 * machine into whichever of the two sewing states the answer to [which]
 * called for.
 */
u8 module_run_fetch(u16 which)
{
    const u8 st = REG8(0x0011A349UL);
    const u32 e12 = (u32)(long)(short)(u16)(
        0x0012 * (u16)REG8(0x0011A36CUL));

    if (st > 0x0C) {
        REG16(0x0011A346UL) = 0x0000;
        REG8(0x0011A349UL) = 0x00;
        return 0x01;
    }

    switch (st) {
    case 0x00:
        if (!(REG8(0x00114D0FUL) & 0x40)) return 0x00;
        if (!(REG8(0x0011A348UL) & 0x04) &&
            !(REG8(0x0011A348UL) & 0x08)) return 0x00;
        REG8(0x0011F378UL) = REG8(0x0011A348UL);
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

        if (REG8(0x00114D0FUL) & 0x02) {
            if (REG8(0x00104071UL) == 0x01) REG8(0x0011F379UL) = 0x01;
            else                            REG8(0x0011F379UL) = 0x00;
        } else {
            if (REG8(0x0011F378UL) & 0x04) REG8(0x0011F379UL) = 0x01;
            if (REG8(0x0011F378UL) & 0x08) REG8(0x0011F379UL) = 0x04;
        }

        for (n = 0; n < 3; n++) keep[n] = REG32(0x0011A32AUL + 4u * n);
        module_buffers_clear();
        if (REG16(0x0011F376UL) == 0x0001) REG8(0x00114D4CUL) = 0x08;
        else                               REG8(0x00114D4CUL) = 0x04;
        for (n = 0; n < 3; n++) REG32(0x0011A32AUL + 4u * n) = keep[n];

        REG8(0x00114D5BUL) = REG8(0x0011F379UL);
        REG8(0x0011A129UL + e12) = REG8(0x0011F379UL);
        REG8(0x0011A12BUL + e12) = 0x00;
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;
    }

    case 0x02:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x07;
        REG8(0x00114D0FUL) = (u8)(REG8(0x00114D0FUL) & (u8)~0x40);
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x03:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x04:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x02;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x05:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A327UL) = 0x08;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x06:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x07:
        if (module_link_quiet() == 0) break;
        REG8(0x0011A126UL + e12) = REG8(0x000FFE40UL);
        REG8(0x00114D74UL) = (u8)(REG8(0x000FFE40UL) - REG8(0x00100215UL));
        REG8(0x00114D75UL) = REG8(0x000FFE40UL);
        while (REG8(0x0011A126UL + e12) >= 0x1C) {
            REG8(0x0011A126UL + e12) = (u8)(REG8(0x0011A126UL + e12) - 0x1B);
            REG8(0x0011A12BUL + e12) = (u8)(REG8(0x0011A12BUL + e12) + 1);
        }
        REG16(0x0011F090UL) = 0x0000;
        REG8(0x00114D31UL) = 0x01;
        REG8(0x0011F09FUL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x08:
        if (module_link_quiet() != 0) {
            REG8(0x0011F09FUL) = 0x03;
            REG8(0x0011A327UL) = 0x04;
            link_send_start();
            REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        }
        /* and straight on into step nine, which is what the original does */
        /* fall through */
    case 0x09:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x02;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x0A:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    case 0x0B:
        if (module_link_quiet() == 0) break;
        REG8(0x00114D4BUL) =
            REG8(0x000FFE5CUL + (u32)REG8(0x0011A126UL + e12));
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x01;
        link_send_start();
        REG8(0x0011A349UL) = (u8)(REG8(0x0011A349UL) + 1);
        break;

    default:
        if (module_link_quiet() == 0) break;
        if (REG16(0x0011F376UL) == 0x0001) {
            REG8(0x00114D4FUL) = 0x00;
            REG8(0x00114D4EUL) = 0xFF;
            REG8(0x0011F2E4UL) = 0x01;
            REG8(0x00114D30UL) = 0x01;
        } else {
            REG8(0x00114D4FUL) = 0x01;
            REG8(0x00114D4EUL) = 0xFF;
            REG8(0x00114D23UL) = 0x00;
            REG8(0x00114D24UL) = 0x01;
        }
        REG16(0x0011A346UL) = 0x0000;
        REG8(0x0011A349UL) = 0x00;
        module_panel_blink(0x00);
        return 0x01;
    }

    module_panel_blink(0x01);
    return 0x01;
}

/* H'24849C. The marks inside the hoop's rectangle: a dashed cross through
 * the middle, and for two of the hoops something more.
 *
 * The rectangle is worked out the same way H'235412 does it, and the middle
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

    if (REG8(0x00114D0CUL) == 0) return;

    w = (short)(long)((float)(u32)REG16(0x0011A332UL) / 2.0f * k);
    left  = (short)(0x0073 - w);
    right = (short)(w + 0x0073);
    h = (short)(long)((float)(u32)REG16(0x0011A334UL) / 2.0f * k);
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

    if (REG8(0x00114D0CUL) == 0xAC) {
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

    if (REG8(0x00114D0CUL) != 0x07 && REG8(0x00114D0CUL) != 0x03) return;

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

/* H'23E93A, and the first half of H'244FC2.
 *
 * The design's rectangle turned by the angle the slot is set to, and the
 * eight points it comes out as put in the twelve words at H'11F0E2.
 *
 * The rectangle is the design's size out of the two tables at H'104C6E and
 * H'104CA6, scaled by the slot's own two percentages, taken about its centre
 * and turned by *minus* the angle. The turned corners go on the screen at
 * H'73 across and H'9E down with the design's own offset added. Three more
 * points make the little arrow at the far corner that says which way up it
 * is, and H'119F6B mirrors it.
 *
 * Turning leaves corners a pixel out of square, so each pair is compared and
 * one snapped to the other when they differ by exactly one -- eight
 * comparisons in a fixed order, each seeing what the one before it changed.
 *
 * H'244FC2 works this out and then draws it; H'23E93A works it out and stops,
 * which is what the screens that only need to know where the design is call.
 */
void module_design_corners(void)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x0011A36CUL) << 4));
    const u32 idx = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x0011A126UL + (u32)(long)(short)(u16)(
            0x0012 * (u16)REG8(0x0011A36CUL))) << 1));
    float ang, cs, sn, sx, sy, ox, oy;
    short w, h, w2, h2;
    short x1, y1, x2, y2, x3, y3, x4, y4;
    short ax, ay, bx, by, cx2, cy2;

    ang = ((float)(u32)REG8(0x00119F6CUL + s16) * 5.0f + -180.0f) *
          0.0174532775f;
    cs = float_cos(float_flip(ang));
    sn = float_sin(float_flip(ang));

    sx = (float)(u32)REG8(0x00119F66UL + s16) * 2.0f / 100.0f * 0.0759999976f;
    sy = (float)(u32)REG8(0x00119F67UL + s16) * 2.0f / 100.0f * 0.0759999976f;
    w = (short)(long)(sx * (float)(u32)REG16(0x00104C6EUL + idx));
    h = (short)(long)(sy * (float)(u32)REG16(0x00104CA6UL + idx));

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

    if (REG8(0x00119F6BUL + s16) == 0) {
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

    REG16(0x0011F0E2UL) = (u16)x1;
    REG16(0x0011F0E4UL) = (u16)x2;
    REG16(0x0011F0E6UL) = (u16)y1;
    REG16(0x0011F0E8UL) = (u16)y2;
    REG16(0x0011F0ECUL) = (u16)x3;
    REG16(0x0011F0F0UL) = (u16)y3;
    REG16(0x0011F0EEUL) = (u16)x4;
    REG16(0x0011F0F2UL) = (u16)y4;
    REG16(0x0011F0F4UL) = (u16)ax;
    REG16(0x0011F0F6UL) = (u16)ay;
    REG16(0x0011F0F8UL) = (u16)bx;
    REG16(0x0011F0FAUL) = (u16)by;
    REG16(0x0011F0FCUL) = (u16)cx2;
    REG16(0x0011F0FEUL) = (u16)cy2;
    REG16(0x0011F0EAUL) = (u16)REG8(0x00119F6CUL + s16);
}

/* H'244FC2. The design's outline drawn where H'23E93A says it is.
 *
 * The corners of the last one drawn are still in the twelve words, and the
 * first thing this does with them is draw the same six lines again in black
 * -- which is the whole of how the old outline comes off without touching
 * anything else in the buffer. Then the new corners are worked out and the
 * six lines drawn again in colour three.
 *
 * It does not run every pass: H'11F389 counts H'47 of them, or three when
 * H'114D6A is down, and only then is there anything to draw. That count is
 * only kept while H'119E87 is nought -- with it set the screen has just
 * changed and the outline is wanted at once.
 */
void module_design_outline(void)
{
    if (REG8(0x00119E87UL) == 0) {
        if (link_idle3() == 0) { REG8(0x0011F389UL) = 0x00; return; }

        if (REG8(0x00114D6AUL) != 0) {
            if (REG8(0x0011F389UL) <= 0x46) {
                REG8(0x0011F389UL) = (u8)(REG8(0x0011F389UL) + 1);
                return;
            }
        } else {
            if (REG8(0x0011F389UL) <= 0x02) {
                REG8(0x0011F389UL) = (u8)(REG8(0x0011F389UL) + 1);
                return;
            }
        }

        REG8(0x0011F389UL) = 0x00;
        if (REG8(0x00114D4CUL) == 0x0B) {
            REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) & (u8)~0x10);
            REG8(0x001040BBUL) = 0x00;
            return;
        }
    }

    if (REG16(0x0011F0E2UL) == 0) module_area_clear_front();

    /* The last outline taken off, in black. */
    draw_line(REG16(0x0011F0E2UL), REG16(0x0011F0E6UL),
              REG16(0x0011F0E4UL), REG16(0x0011F0E8UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011F0E4UL), REG16(0x0011F0E8UL),
              REG16(0x0011F0ECUL), REG16(0x0011F0F0UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011F0ECUL), REG16(0x0011F0F0UL),
              REG16(0x0011F0EEUL), REG16(0x0011F0F2UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011F0EEUL), REG16(0x0011F0F2UL),
              REG16(0x0011F0E2UL), REG16(0x0011F0E6UL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011F0F4UL), REG16(0x0011F0F6UL),
              REG16(0x0011F0F8UL), REG16(0x0011F0FAUL), LCD_FRAME_A, 0x00);
    draw_line(REG16(0x0011F0F8UL), REG16(0x0011F0FAUL),
              REG16(0x0011F0FCUL), REG16(0x0011F0FEUL), LCD_FRAME_A, 0x00);

    REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) & (u8)~0x10);
    REG8(0x001040BBUL) = 0x00;

    module_design_corners();

    draw_line(REG16(0x0011F0E2UL), REG16(0x0011F0E6UL),
              REG16(0x0011F0E4UL), REG16(0x0011F0E8UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011F0E4UL), REG16(0x0011F0E8UL),
              REG16(0x0011F0ECUL), REG16(0x0011F0F0UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011F0ECUL), REG16(0x0011F0F0UL),
              REG16(0x0011F0EEUL), REG16(0x0011F0F2UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011F0EEUL), REG16(0x0011F0F2UL),
              REG16(0x0011F0E2UL), REG16(0x0011F0E6UL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011F0F4UL), REG16(0x0011F0F6UL),
              REG16(0x0011F0F8UL), REG16(0x0011F0FAUL), LCD_FRAME_A, 0x03);
    draw_line(REG16(0x0011F0F8UL), REG16(0x0011F0FAUL),
              REG16(0x0011F0FCUL), REG16(0x0011F0FEUL), LCD_FRAME_A, 0x03);

    module_hoop_outline();
    module_hoop_marks();

    /* The two states that are sewing are the only ones that want the size
     * put up with it. */
    if (REG8(0x00114D4CUL) != 0x08 && REG8(0x00114D4CUL) != 0x09) return;

    {
        const u32 idx = (u32)(long)(short)(u16)(
            (u16)((u16)REG8(0x0011A126UL + (u32)(long)(short)(u16)(
                0x0012 * (u16)REG8(0x0011A36CUL))) << 1));
        const u16 a = (u16)(REG16(0x00104C6EUL + idx) / 10);
        const u16 b = (u16)(REG16(0x00104CA6UL + idx) / 10);

        REG16(0x0011F2E0UL) = b;
        REG16(0x0011F2DEUL) = a;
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
 * at H'11F0E2 the design's outline uses and are then drawn as a frame.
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
    REG16(0x0011F0E2UL) = (u16)REG8(p); p++;
    REG16(0x0011F0E6UL) = (u16)REG8(p); p++;
    REG16(0x0011F0E4UL) = (u16)REG8(p); p++;
    REG16(0x0011F0E8UL) = (u16)REG8(p); p++;
    REG16(0x0011F0ECUL) = (u16)REG8(p); p++;
    REG16(0x0011F0F0UL) = (u16)REG8(p); p++;
    REG16(0x0011F0EEUL) = (u16)REG8(p); p++;
    REG16(0x0011F0F2UL) = (u16)REG8(p);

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
    module_stitches_walk(0xFF, 0x02, 0x02, (u8)(REG8(0x0011A36CUL) + 1));
    module_design_corners();
}

/* H'246102. What the module's screens do on a pass that is not a press.
 *
 * It is held off two ways. H'11F38A counts H'7D passes down, and only when it
 * reaches nought is there anything to do -- unless H'119E87 says the screen
 * has just changed with nothing else pending, which puts it through at once.
 * H'114D71, the module reporting, stops it altogether.
 *
 * Then H'114D4C picks one of twelve. States nought, one, ten and eleven do
 * nothing; the rest all begin by looking at H'114D44, which is the flag that
 * says a message is still going out, and leave the counters alone when it is
 * up so that the same pass is tried again.
 */
void module_screen_tick(void)
{
    const u32 s16 = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x0011A36CUL) << 4));

    if (REG8(0x00114D71UL) != 0) {
        REG8(0x0011F102UL) = 0x00;
        REG8(0x00119E87UL) = 0x00;
        REG8(0x0011F103UL) = 0x00;
        return;
    }

    if (REG8(0x0011F102UL) == 0 && REG8(0x00119E87UL) == 0) {
        REG8(0x0011F38AUL) = 0x7D;
    }

    if (!(REG8(0x00119E87UL) != 0 && REG8(0x0011ADB6UL) == 0)) {
        if (REG8(0x0011F102UL) == 0) return;
    }

    if (REG8(0x0011F38AUL) != 0) {
        REG8(0x0011F38AUL) = (u8)(REG8(0x0011F38AUL) - 1);
        return;
    }

    if (REG8(0x00119E87UL) != 0) REG8(0x0011F102UL) = 0x00;
    REG8(0x0011F38AUL) = 0x7D;
    REG8(0x00104075UL) = 0x00;

    switch (REG8(0x00114D4CUL)) {
    case 0x02:
    case 0x03:
        if (REG8(0x00114D44UL) != 0) return;
        if (REG8(0x00114D46UL) != 0) {
            REG8(0x00114D3CUL) = 0x01;
            REG8(0x00114D67UL) = 0x01;
        }
        break;

    case 0x04:
        if (REG8(0x00114D44UL) != 0) return;
        box5_draw(REG8(0x00114D51UL));
        label_percent();
        pause_button_draw(REG8(0x0011F10CUL));
        module_link_wake();
        REG8(0x00114D20UL) = 0x0A;
        REG8(0x00114D24UL) = 0x01;
        REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) & (u8)~0x01);
        REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) & (u8)~0x02);
        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    MOD_SAVE, LCD_FRAME_A);
        module_colour_bitmap(REG8(0x00114D47UL));
        label_colours();
        module_size_labels((short)REG16(0x0011F2DEUL),
                           (short)REG16(0x0011F2E0UL));
        label_minutes((short)REG16(0x0011F2E2UL));
        REG8(0x0011F2E4UL) = 0x00;
        module_boxA_grey();
        break;

    case 0x05:
        if (REG8(0x00114D44UL) != 0) return;
        module_link_wake();
        region_copy(0x0026, 0x002C, 0x00EA, 0x00EA, 0x002C,
                    MOD_SAVE, LCD_FRAME_A);
        module_colour_bitmap(REG8(0x00114D47UL));
        module_size_labels((short)REG16(0x0011F2DEUL),
                           (short)REG16(0x0011F2E0UL));
        label_minutes((short)REG16(0x0011F2E2UL));
        REG8(0x00114D53UL) = 0x01;
        break;

    case 0x06:
        if (REG8(0x00114D44UL) != 0) return;
        module_link_wake();
        if (REG8(0x00114D46UL) != 0) module_grid_draw();
        break;

    case 0x07:
        if (REG8(0x00114D44UL) != 0) return;
        module_colours_show();
        module_box34_pick(0x01);
        module_box34_pick(0x00);
        if (REG8(0x0011F102UL) != 0) module_area_restore();
        if (REG8(0x00104070UL) != 0) {
            hitbox_paint((u16)((u16)REG8(0x00104070UL) + 4), 0x01);
        }
        module_stitches_draw();
        if (REG8(0x00114D46UL) != 0 && REG8(0x0011F102UL) == 0) {
            REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) | 0x10);
            module_design_outline();
        } else {
            module_hoop_outline();
        }
        module_area_save();
        if (REG8(0x00114D0FUL) & 0x02) {
            if (REG8(0x00104071UL) == 0x01) module_box34_pick(0x00);
            else                            module_box34_pick(0x01);
        }
        if (REG8(0x001040B9UL) != 0) {
            hitbox_repress((u8)(REG8(0x001040B9UL) + 4));
            module_strip_press((u8)(REG8(0x001040B9UL) + 4));
            module_colours_show();
            module_start_step(0x09);
        }
        module_box3_grey();
        break;

    case 0x08:
        if (REG8(0x00114D44UL) != 0) return;
        module_box4_press(REG8(0x00119F6BUL + s16));
        module_hoop_pictures();
        module_stitches_draw();
        if (REG8(0x00114D46UL) != 0) {
            REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) | 0x10);
            module_design_outline();
        } else {
            module_hoop_outline();
        }
        module_size_show(REG16(0x0011F2DEUL), REG16(0x0011F2E0UL));
        break;

    case 0x09:
        if (REG8(0x00114D44UL) != 0) return;
        module_hoop_pictures();
        module_stitches_draw();
        if (REG8(0x00114D46UL) != 0) {
            REG8(0x00114D0EUL) = (u8)(REG8(0x00114D0EUL) | 0x10);
            module_design_outline();
        } else {
            module_hoop_outline();
        }
        module_scale_show(REG16(0x0011F2DEUL), REG16(0x0011F2E0UL));
        break;

    default:
        break;
    }

    REG8(0x0011F102UL) = 0x00;
    REG8(0x00119E87UL) = 0x00;
    REG8(0x0011F103UL) = 0x00;
}

/* The slot's own block index, re-read every time it is wanted: the routines
 * that clear the slate move H'11A36C on, so a copy taken at the top would be
 * the wrong block by the time it is used. */
static u32 module_slot12(void)
{
    return (u32)(long)(short)(u16)(0x0012 * (u16)REG8(0x0011A36CUL));
}

/* H'23AAEA. The twelve steps that set a design going, walked by H'104078.
 *
 * Step nought is the one that decides whether it can start at all: it sends
 * message H'0B, works out from H'104072 which of five things to do, and only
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
        REG8(0x00114D4CUL) = 0x00;
        REG8(0x00104075UL) = module_send_0B();

        if (REG8(0x00114D0FUL) & 0x40) {
            if (REG8(0x001040B9UL) != 0) {
                while (module_link_quiet() == 0) rom_host_service();
                module_slots_clear();
                REG8(0x0011F09FUL) = 0x07;
                REG8(0x00114D0FUL) = (u8)(REG8(0x00114D0FUL) & (u8)~0x40);
                link_send_start();
                while (module_link_quiet() == 0) rom_host_service();
            } else {
                if (REG8(0x0011A348UL) & 0x04) {
                    if ((REG8(0x00114D0FUL) & 0x01) &&
                        (u8)(REG8(0x00114D11UL) & 0xE0) == 0x40) {
                        return 0x00;
                    }
                    REG8(0x00104072UL) = 0x10;
                }
                if (REG8(0x0011A348UL) & 0x08) return 0x00;
            }
        }

        if (REG8(0x001040B9UL) != 0) REG8(0x00104072UL) = 0x08;
        if (REG8(0x001040B9UL) == 0) {
            const u8 v = REG8(0x001040BAUL);

            if (v >= 0x01 && v <= 0x03) REG8(0x00104072UL) = 0x10;
            if (REG8(0x00114D59UL) != 0) REG8(0x00104072UL) = 0x10;
        }

        if (REG8(0x00104072UL) == 0x01) return 0x00;
        if (REG8(0x00104072UL) == 0x02) return 0x00;
        if (REG8(0x00104072UL) == 0x04) {
            module_buffers_clear();
            module_go_settings();
            return 0x01;
        }
        if (REG8(0x00104072UL) == 0x08) {
            REG8(0x0011F352UL) = which;
            REG8(0x0011F2E4UL) = 0x00;
            REG8(0x001040BBUL) = 0x01;
            REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
            return 0x01;
        }
        if (REG8(0x00104072UL) == 0x10) {
            module_buffers_clear();
            module_go_settings();
            return 0x01;
        }
        break;

    case 0x01: {
        u32 keep[3];
        u8 n;

        for (n = 0; n < 3; n++) keep[n] = REG32(0x0011A32AUL + 4u * n);
        module_buffers_clear();
        if (REG8(0x0011F352UL) == 0x01) module_to_screen_15();
        else                            module_go_sewing();
        for (n = 0; n < 3; n++) REG32(0x0011A32AUL + 4u * n) = keep[n];

        if ((REG8(0x00114D0FUL) & 0x02) && REG8(0x00104071UL) != 0x01) {
            REG8(0x00114D5BUL) = 0x00;
            REG8(0x0011A129UL + module_slot12()) = 0x00;
        } else {
            REG8(0x00114D5BUL) = 0x01;
            REG8(0x0011A129UL + module_slot12()) = 0x01;
        }
        REG8(0x0011A12BUL + module_slot12()) = 0x00;

        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;
    }

    case 0x02:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x03:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x02;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x04:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A327UL) = 0x08;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x05:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x06:
        if (module_link_quiet() == 0) break;
        REG8(0x00114D74UL) = (u8)(REG8(0x000FFE40UL) - REG8(0x00100215UL));
        REG8(0x00114D75UL) = REG8(0x000FFE40UL);

        if (REG8(0x001040B9UL) == 0) {
            REG8(0x0011A126UL + module_slot12()) = REG8(0x000FFE40UL);
        } else {
            REG8(0x0011A126UL + module_slot12()) = REG8(0x001040B9UL);
            if (REG8(0x0011A129UL + module_slot12()) == 0) {
                REG8(0x0011A126UL + module_slot12()) =
                    (u8)(REG8(0x0011A126UL + module_slot12()) + REG8(0x00114D74UL));
            }
        }

        while (REG8(0x0011A126UL + module_slot12()) >= 0x1C) {
            REG8(0x0011A126UL + module_slot12()) = (u8)(REG8(0x0011A126UL + module_slot12()) - 0x1B);
            REG8(0x0011A12BUL + module_slot12()) = (u8)(REG8(0x0011A12BUL + module_slot12()) + 1);
        }

        REG16(0x0011F090UL) = 0x0000;
        REG8(0x00114D31UL) = 0x01;
        REG8(0x0011F09FUL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x07:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A327UL) = 0x04;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x08:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x02;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x09:
        if (module_link_quiet() == 0) break;
        REG8(0x0011F09FUL) = 0x04;
        REG8(0x0011F0A0UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    case 0x0A:
        if (module_link_quiet() == 0) break;
        REG8(0x00114D4BUL) =
            REG8(0x000FFE5CUL + (u32)REG8(0x0011A126UL + module_slot12()));
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x01;
        link_send_start();
        REG8(0x00104078UL) = (u8)(REG8(0x00104078UL) + 1);
        break;

    default:
        if (module_link_quiet() == 0) break;
        if (REG8(0x0011F352UL) == 0x01) {
            REG8(0x00114D4FUL) = 0x00;
            REG8(0x00114D4EUL) = 0xFF;
            if (REG8(0x001040B9UL) == 0) REG8(0x0011F2E4UL) = 0x01;
            REG8(0x00114D30UL) = 0x01;
        } else {
            REG8(0x00114D4FUL) = 0x01;
            REG8(0x00114D4EUL) = 0xFF;
            REG8(0x00114D23UL) = 0x00;
            REG8(0x00114D24UL) = 0x01;
            module_boxA_grey();
        }
        REG8(0x00104078UL) = 0x00;
        module_panel_blink(0x00);
        return 0x01;
    }

    module_panel_blink(0x01);
    return 0x01;
}

/* H'23B3E6. The run through one colour, seven steps of it.
 *
 * H'104073 says which step, and the whole walk is one call: each step ends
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
 * percentage out is only pinned down where H'23B89A draws it last. And
 * the store into H'1040B9 is dead: the colour check on the next line
 * writes the same byte itself.
 */
void module_colour_run(void)
{
    u16 tick = 0;                    /* E3, put to nought by step two */

    if (REG8(0x00114D0FUL) & 0x02) {
        REG8(0x0011F359UL) = (REG8(0x00104071UL) == 0x01)
                                 ? REG8(0x0010406EUL)
                                 : REG8(0x0010406FUL);
    } else {
        REG8(0x0011F359UL) = REG8(0x0010406EUL);
        if (!(REG8(0x00114D0FUL) & 0x01)) return;
    }

    if ((REG8(0x00114D13UL) & 0x04) && REG8(0x00104071UL) == 0x04) {
        (void)link_claim(0x21);
        return;
    }
    if (REG8(0x0011A126UL) == 0x00) return;

    for (;;) {
        const u8 st = REG8(0x00104073UL);

        if (st == 0x00) {
            if (module_link_quiet()) {
                REG16(0x00114D0AUL) =
                    (u16)(REG16(0x00114D0AUL) & (u16)~0x4000);
                REG8(0x0011F09FUL) = 0x03;
                REG8(0x0011A327UL) = 0x09;
                link_send_start();
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x01) {
            if (module_link_quiet()) {
                link_delay(0x0032);
                if (REG16(0x00114D0AUL) & 0x4000) {
                    REG8(0x00104073UL) = 0x00;
                    module_panel_blink(0x00);
                    return;
                }
                if (REG8(0x00114D14UL) == 0x64 ||
                    REG8(0x0011F359UL) >= 0x0F) {
                    REG8(0x00104073UL) = 0x00;
                    module_panel_blink(0x00);
                    (void)link_claim(
                        (u8)(REG8(0x00104071UL) == 0x01 ? 0x11 : 0x1F));
                    return;
                }
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x02) {
            if (module_link_quiet()) {
                REG8(0x0011F09FUL) = 0x03;
                REG8(0x0011A325UL) = 0x03;
                link_send_start();
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                tick = 0x0000;
            }
        } else if (st == 0x03) {
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                const u8 which = REG8(0x00104071UL);

                if (which == 0x01) {
                    REG8(0x0011A348UL) |= 0x04;
                    REG8(0x0011A348UL) &= (u8)~0x08;
                } else if (which == 0x04) {
                    REG8(0x0011A348UL) &= (u8)~0x04;
                    REG8(0x0011A348UL) |= 0x08;
                } else {
                    REG8(0x0011A348UL) &= (u8)~0x08;
                    REG8(0x0011A348UL) &= (u8)~0x04;
                }
                REG8(0x0011F09FUL) = 0x03;
                REG8(0x0011A327UL) = 0x07;
                link_send_start();
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x04) {
            REG8(0x0011F332UL) = 0x00;
            REG8(0x00114D0FUL) &= (u8)~0x40;

            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                module_start_step(0x0A);
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x05) {
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            /* No wait on the link here: the colour's own walk is asked to
             * step on for as long as it has anywhere to go. */
            if (REG8(0x00104076UL) != 0x00) module_start_step(0x05);
            else REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
        } else if (st == 0x06) {
            if (tick == 0x000A)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x01);
            if (tick == 0x0014)
                hitbox_paint((u16)(REG8(0x0011F359UL) + 0x0005), 0x00);
            if (tick == 0x0014) tick = 0x0000;
            tick = (u16)(tick + 1);

            if (module_link_quiet()) {
                u8 pct;

                if (REG8(0x00114D0FUL) & 0x02) {
                    if (REG8(0x00104071UL) == 0x01)
                        REG8(0x0010406EUL) = (u8)(REG8(0x0010406EUL) + 1);
                    else
                        REG8(0x0010406FUL) = (u8)(REG8(0x0010406FUL) + 1);
                } else {
                    REG8(0x0010406EUL) = (u8)(REG8(0x0010406EUL) + 1);
                }
                REG8(0x0011F359UL) = (u8)(REG8(0x0011F359UL) + 1);
                module_colours_show();

                /* Fifteen colours make the whole of it, so the count is
                 * turned into a percentage the same way the bar wants it.
                 * The multiply is a byte one and the divide a signed word
                 * one, which is why the product is read back as a word. */
                pct = (u8)(short)((long)(short)(u16)
                          ((u16)REG8(0x0011F359UL) * (u16)0x0064) /
                          (short)0x000F);

                module_progress_bar(
                    (u16)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                   : pct));
                label_percent_left(
                    (u8)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                  : pct));

                REG8(0x00104070UL) = 0x00;
                REG8(0x00104075UL) = 0x00;
                REG8(0x0011F332UL) = 0x00;
                module_slots_clear();

                REG8(0x001040B9UL) = REG8(0x0011F359UL);
                (void)module_colour_check((u8)(REG8(0x0011F359UL) + 0x04));
                module_strip_press((u8)(REG8(0x001040B9UL) + 0x04));
                module_colours_show();
                module_start_step(0x09);
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else {
            REG8(0x00104073UL) = (u8)(st + 1);
        }

        rom_host_service();
        module_panel_blink(0x01);
        if (REG8(0x00104073UL) < 0x07) continue;

        if (REG8(0x00104072UL) == 0x01) {
            if (module_slot_is_plain() == 0x00) REG8(0x00104072UL) = 0x08;
        } else {
            REG8(0x00104072UL) = 0x08;
        }
        module_panel_blink(0x00);
        REG8(0x00104073UL) = 0x00;
        link_line_release();
        return;
    }
}

/* H'23B89A. The colour taken back again, and the two walks that do it.
 *
 * H'114D65 picks between them. With it up the whole run is given up: nine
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

    if (REG8(0x00114D0FUL) & 0x02) {
        REG8(0x0011F35AUL) = (REG8(0x00104071UL) == 0x01)
                                 ? REG8(0x0010406EUL)
                                 : REG8(0x0010406FUL);
    } else {
        REG8(0x0011F35AUL) = REG8(0x0010406EUL);
        if (!(REG8(0x00114D0FUL) & 0x01)) return;
    }

    if (REG8(0x00114D65UL) != 0x00) {
        /* The whole run given up. */
        for (;;) {
            const u8 st = REG8(0x00104073UL);

            if (st == 0x00) {
                if (module_link_quiet()) {
                    REG16(0x00114D0AUL) =
                        (u16)(REG16(0x00114D0AUL) & (u16)~0x4000);
                    REG8(0x0011F09FUL) = 0x03;
                    REG8(0x0011A327UL) = 0x09;
                    link_send_start();
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                }
            } else if (st == 0x01) {
                if (module_link_quiet()) {
                    link_delay(0x0032);
                    if (REG16(0x00114D0AUL) & 0x4000) {
                        REG8(0x00104073UL) = 0x00;
                        REG8(0x00114D42UL) = 0x00;
                        REG8(0x00114D65UL) = 0x00;
                        return;
                    }
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                }
            } else if (st == 0x02) {
                if (module_fault_report(0x83) == 0x00) {
                    REG8(0x00104073UL) = 0x00;
                    REG8(0x00114D42UL) = 0x00;
                    REG8(0x00114D65UL) = 0x00;
                    return;
                }
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            } else if (st == 0x03) {
                if (REG8(0x00114D4CUL) == 0x07 && REG8(0x00119E87UL) == 0x00) {
                    if (REG8(0x0011F330UL) == 0x00) {
                        REG8(0x00104073UL) = 0x00;
                        REG8(0x00114D42UL) = 0x00;
                        REG8(0x00114D65UL) = 0x00;
                        return;
                    }
                    REG8(0x0011F102UL) = 0x01;
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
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
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            } else if (st == 0x05) {
                if (REG8(0x0011F09CUL) == 0x00 && REG8(0x0011F0B4UL) == 0x00) {
                    REG8(0x0011F09FUL) = 0x03;
                    REG8(0x0011A327UL) = 0x01;
                    link_send_start();
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                }
            } else if (st == 0x06) {
                if (REG8(0x0011F09CUL) == 0x00 && REG8(0x0011F0B4UL) == 0x00) {
                    REG8(0x001040B9UL) = 0x00;
                    for (box = 0x05; box <= 0x13; box = (u8)(box + 1))
                        hitbox_paint((u16)box, 0x00);
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);

                    if (REG8(0x00114D0FUL) & 0x02) {
                        if (REG8(0x00104071UL) == 0x01)
                            REG8(0x0010406EUL) = 0x00;
                        else
                            REG8(0x0010406FUL) = 0x00;
                    } else {
                        REG8(0x0010406EUL) = 0x00;
                    }
                    REG8(0x0011F35AUL) = 0x00;
                    REG8(0x00104070UL) = 0x00;
                }
            } else if (st == 0x07) {
                if (module_link_quiet()) {
                    pct = (u8)(short)((long)(short)(u16)
                              ((u16)REG8(0x0011F35AUL) * (u16)0x0064) /
                              (short)0x000F);
                    module_progress_bar((u16)pct);
                    label_percent_left(pct);
                    if (REG8(0x00104075UL) != 0x00) REG8(0x0011F102UL) = 0x01;
                    REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                }
            }

            module_panel_blink(0x01);
            rom_host_service();
            if (REG8(0x00104073UL) < 0x08) continue;

            REG8(0x00104073UL) = 0x00;
            module_panel_blink(0x00);
            REG8(0x00114D42UL) = 0x00;
            REG8(0x00114D65UL) = 0x00;
            link_line_release();
            REG8(0x00104072UL) = 0x04;
            return;
        }
    }

    /* Only the last colour taken back. */
    if (REG8(0x0011F35AUL) == 0x00) return;
    if (REG8(0x00104070UL) == 0x00) return;
    if (REG8(0x00104070UL) > REG8(0x0010406EUL)) return;

    for (;;) {
        const u8 st = REG8(0x00104073UL);

        if (st == 0x00) {
            if (module_link_quiet()) {
                REG16(0x00114D0AUL) =
                    (u16)(REG16(0x00114D0AUL) & (u16)~0x4000);
                REG8(0x0011F09FUL) = 0x03;
                REG8(0x0011A327UL) = 0x09;
                link_send_start();
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x01) {
            if (module_link_quiet()) {
                link_delay(0x0032);
                if (REG16(0x00114D0AUL) & 0x4000) {
                    REG8(0x00104073UL) = 0x00;
                    return;
                }
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x02) {
            if (module_fault_report(0x83) == 0x00) {
                REG8(0x00104073UL) = 0x00;
                return;
            }
            REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
        } else if (st == 0x03) {
            if (REG8(0x00114D4CUL) == 0x07 && REG8(0x00119E87UL) == 0x00) {
                if (REG8(0x0011F330UL) == 0x00) {
                    REG8(0x00104073UL) = 0x00;
                    return;
                }
                REG8(0x0011F102UL) = 0x01;
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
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
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
        } else if (st == 0x05) {
            if (REG8(0x0011F09CUL) == 0x00 && REG8(0x0011F0B4UL) == 0x00) {
                REG8(0x0011F09FUL) = 0x05;
                REG8(0x0011F0A0UL) = 0x0C;
                link_send_start();
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                spin = 0;
            }
        } else if (st == 0x06) {
            if (REG8(0x0011F09CUL) == 0x00 && REG8(0x0011F0B4UL) == 0x00) {
                box = (u8)(REG8(0x00104070UL) + 0x04);
                for (;;) {
                    const u16 here = (u16)box;
                    const u16 want = (u16)(REG8(0x0011F35AUL) + 0x0004);

                    if ((short)want < (short)here) break;
                    if (box > 0x13) {
                        hitbox_paint((u16)(here - 1), 0x01);
                        break;
                    }
                    if (spin == 0x00007530UL) {
                        if ((u16)(REG8(0x00104070UL) + 0x0004) == here) {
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

                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
                if (REG8(0x00114D0FUL) & 0x02) {
                    if (REG8(0x00104071UL) == 0x01)
                        REG8(0x0010406EUL) = (u8)(REG8(0x0010406EUL) - 1);
                    else
                        REG8(0x0010406FUL) = (u8)(REG8(0x0010406FUL) - 1);
                } else {
                    REG8(0x0010406EUL) = (u8)(REG8(0x0010406EUL) - 1);
                }
                REG8(0x0011F35AUL) = (u8)(REG8(0x0011F35AUL) - 1);
                REG8(0x00104070UL) = 0x00;
            }
        } else if (st == 0x07) {
            if (REG8(0x0011F09CUL) == 0x00 && REG8(0x0011F0B4UL) == 0x00) {
                REG8(0x0011F09FUL) = 0x03;
                REG8(0x0011A327UL) = 0x02;
                link_send_start();
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x08) {
            if (module_link_quiet()) {
                REG8(0x001040B9UL) = 0x00;
                module_start_step(0x0A);
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        } else if (st == 0x09) {
            if (REG8(0x00104076UL) != 0x00) module_start_step(0x05);
            else REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
        } else if (st == 0x0A) {
            if (module_link_quiet()) {
                pct = (u8)(short)((long)(short)(u16)
                          ((u16)REG8(0x0011F35AUL) * (u16)0x0064) /
                          (short)0x000F);
                module_progress_bar(
                    (u16)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                   : pct));
                label_percent_left(
                    (u8)(REG8(0x00114D14UL) > pct ? REG8(0x00114D14UL)
                                                  : pct));
                REG8(0x00104072UL) = 0x04;
                if (REG8(0x00104075UL) != 0x00) REG8(0x0011F102UL) = 0x01;
                REG8(0x00104073UL) = (u8)(REG8(0x00104073UL) + 1);
            }
        }

        rom_host_service();
        module_panel_blink(0x01);
        if (REG8(0x00104073UL) < 0x0B) continue;

        REG8(0x00104073UL) = 0x00;
        module_panel_blink(0x00);
        link_line_release();
        return;
    }
}

/* H'22F54E. Screen H'37's press: the sewing screen's own keys.
 *
 * H'114D4C is put to seven before anything else, so that whatever the module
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

    REG8(0x00114D4CUL) = 0x07;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0014) return;

    switch (value) {
    case 0x0001:
        message_show_held(index);
        REG8(0x00114D65UL) = 0x08;
        if (module_fault_report(0x80) != 0) return;
        if (module_fault_report(0x82) != 0) return;
        if (module_sew_step((u8)value) != 0) return;
        if (module_run_fetch(value) != 0) return;
        embroidery_panel_save();
        REG8(0x00114D30UL) = 0x01;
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
        message_show_held(index);
        REG8(0x00114D65UL) = 0x04;
        if (module_fault_report(0x80) != 0) return;
        if (module_fault_report(0x82) != 0) return;
        if (module_sew_step((u8)value) != 0) return;
        if (module_run_fetch(value) != 0) return;
        if (module_link_quiet() == 0) return;
        embroidery_panel_save();
        screen_switch(0x23, 0x01, 0x00);
        REG8(0x00114D24UL) = 0x01;
        REG8(0x00114D20UL) = 0x00;
        REG8(0x00114D23UL) = 0x00;
        REG8(0x00114D30UL) = 0x03;
        REG8(0x00114D47UL) = 0x00;
        REG8(0x00114D52UL) = 0x01;
        return;

    default:
        if (module_colour_check((u8)value) != 0) return;
        module_lit_box(index);
        module_colours_show();
        module_start_step(0x09);
        return;
    }
}


/* H'2448BA. The bare half of H'242D46's question: whether the hardware state
 * at H'FFFEC0 is one of the two that will take a message. No claim on the
 * link and nothing else looked at -- the screens that only want to know
 * whether the machine is running call this one. */
u8 module_machine_running(void)
{
    const u8 state = REG8(0x00FFFEC0UL);

    if (state == 0x04 || state == 0x06) return 0x01;
    return 0x00;
}

/* H'22F0DC. Screen H'24's press: the design turned and mirrored.
 *
 * Three boxes. H'01 and H'02 send the module the same message with one bit
 * of H'11A324 between them -- the turn is bit 7 -- and light the matching
 * arrow. H'19 is the way out, to screen H'23.
 *
 * H'114D6D counts the presses and H'114D6E says which of the two codes goes
 * into H'11A324 before the bit is put on it.
 *
 * Both arms finish by masking H'11A324 -- with H'3F in one and H'BF in the
 * other -- and neither mask can do anything: the line above has just put
 * H'0A or H'01 into the byte, and neither has bit 6 or bit 7. The masks are
 * written out because the original writes them out.
 */
void module_turn_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return;
    message_show_held(index);

    REG8(0x00114D4CUL) = 0x05;
    if (module_busy() != 0) return;

    if (value == 0x0001) {
        if (module_machine_running() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00114D6DUL) = (u8)(REG8(0x00114D6DUL) + 1);
        REG8(0x0011A324UL) = (u8)(REG8(0x00114D6EUL) != 0 ? 0x0A : 0x01);
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x01;
        REG8(0x0011A324UL) = (u8)(REG8(0x0011A324UL) & 0x3F);
        link_send_start();
        REG8(0x00114D53UL) = 0x01;
        module_arrow_fwd_2(0x01);
        return;
    }

    if (value == 0x0002) {
        if (module_machine_running() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00114D6DUL) = (u8)(REG8(0x00114D6DUL) + 1);
        REG8(0x0011A324UL) = (u8)(REG8(0x00114D6EUL) != 0 ? 0x0A : 0x01);
        REG8(0x0011F09FUL) = 0x03;
        REG8(0x0011A326UL) = 0x01;
        REG8(0x0011A324UL) =
            (u8)((u8)(REG8(0x0011A324UL) | 0x80) & 0xBF);
        link_send_start();
        REG8(0x00114D53UL) = 0x01;
        module_arrow_back_1(0x01);
        return;
    }

    if (value == 0x0019) {
        if (REG8(0x00114D30UL) != 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00114D30UL) = 0x05;
        REG8(0x00114D24UL) = 0x01;
        REG8(0x00114D20UL) = 0x07;
        REG8(0x00114D23UL) = 0x00;
        REG8(0x00114D53UL) = 0x00;
        screen_switch(0x23, 0x01, 0x00);
        return;
    }
}


/* H'23E464. Whether box ten is one the panel offers: bit 0 of H'11F538, the
 * same bit H'2478E8 reads before it greys the box. */
u8 module_box10_live(void)
{
    if (REG8(0x0011F538UL) & 0x01) return 0x01;
    return 0x00;
}

/* H'238430. The colour picture rubbed out with a checkerboard: every other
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

/* H'236B0A. The two colour-step asks, held in bits 0 and 1 of H'114D0D.
 *
 * Bit 0 steps the colour on, but only while the count is under H'3C and the
 * design has another colour to step to -- H'114D4B holds how many there are,
 * and the last one is not a colour. Bit 1 steps back, and rubs the colour
 * picture out on the way. Either ask, with H'114D4C at four, lights its own
 * arrow, and either bit is put down once it has been served whether or not
 * the step itself happened.
 */
void module_colour_step_service(void)
{
    if (REG8(0x00114D0DUL) & 0x01) {
        if (REG8(0x00114D47UL) < 0x3C) {
            const short have = (short)(u16)((u16)REG8(0x00114D4BUL) - 1);
            const short at   = (short)(u16)REG8(0x00114D47UL);

            if (have > at) {
                REG8(0x00114D47UL) = (u8)(at + 1);
                label_colours_picture();
                REG16(0x0011F2DAUL) = 0x0000;
                REG16(0x0011F2DCUL) = 0x0000;
            }
        }
        if (REG8(0x00114D4CUL) == 0x04) module_arrow_back_2(0x01);
        REG8(0x00114D0DUL) &= (u8)~0x01;
    }

    if (REG8(0x00114D0DUL) & 0x02) {
        if (REG8(0x00114D47UL) != 0) {
            REG8(0x00114D47UL) = (u8)(REG8(0x00114D47UL) - 1);
            label_colours_picture();
            module_colours_dither();
            REG16(0x0011F2DAUL) = 0x0000;
            REG16(0x0011F2DCUL) = 0x0000;
        }
        if (REG8(0x00114D4CUL) == 0x04) module_arrow_fwd_3(0x01);
        REG8(0x00114D0DUL) &= (u8)~0x02;
    }
}

/* Two of screen H'23's arms are also the tails of two others: box six falls
 * into box seven's body when the link is busy, and box eight into box ten's,
 * which is the same shared-tail trick the jump table itself uses. */
static void module_panel_pause(void)
{
    REG8(0x00114D3BUL) = 0x00;
    REG8(0x00114D4FUL) = 0x01;
    if (module_home_request() != 0) return;
    module_pause_toggle();
}

static void module_panel_box10(u16 index)
{
    REG8(0x00114D4FUL) = 0x01;
    if (module_home_request() != 0) return;
    if (module_box10_live() != 0) screen_switch(0x4E, 0x01, 0x00);
    message_show_held(index);
}

/* H'22EBCC. Screen H'23's press: the module's sewing panel, eleven boxes.
 *
 * H'01 starts the sewing, and is the only arm that asks the two reports
 * whether the screen should be taken away instead. H'02 and H'03 step the
 * colour on and back -- the same message with bit 6 of H'11A324 between
 * them. H'04 goes to the turning screen, H'05 toggles the needle, H'06 and
 * H'08 are the two ways out, H'07 pauses, H'0A goes to screen H'4E, and
 * H'09 and H'0B walk the three speed bytes at H'114D76 down and up.
 *
 * Unlike the other presses in this cluster the held message is shown inside
 * each arm and only while the link is quiet, so an arm reached with a
 * message going out draws nothing.
 *
 * Two of the eleven arms have tails no press can reach. Box six falls into
 * box seven's body, and box eight into box ten's, when H'FFFEC6 is nought
 * and the link is busy -- but that is one of the things H'2443FA calls busy
 * on screen four, so the routine has already turned back before the arm is
 * entered. Both tails are here because the original has them.
 *
 * The three clamps on the speed bytes are written the way the original
 * writes them: H'114D77 is put to H'38 when it is under H'38 and H'114D78 to
 * H'C8 when it is over H'C8, so at the boundary itself the clamp writes the
 * value that is already there. Widening either test by one is a mutation no
 * case can see.
 */
void module_panel_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000B, &value, &index) != 0x03) return;

    REG8(0x00114D4CUL) = 0x04;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x000A) return;

    if (value == 0x0001) {
        if (module_link_quiet()) message_show_held(index);

        if (REG8(0x00114D66UL) != 0) { module_link_lost(); return; }
        if (REG8(0x00114D59UL) != 0 || REG8(0x00114D57UL) != 0) {
            module_reset_walk();
            return;
        }

        REG8(0x00114D4FUL) = 0x00;
        (void)module_home_request();
        if (module_fault_report(0x81) != 0) return;
        if (module_fault_report(0x84) != 0) return;

        REG8(0x00114D53UL) = 0x00;
        REG8(0x0011A129UL + module_slot12()) = REG8(0x00114D5BUL);
        REG8(0x0011A12BUL + module_slot12()) =
            (u8)((u16)REG8(0x00114D4AUL) / 0x1B);
        REG8(0x0011F10CUL) = 0x00;

        if (REG8(0x00FFFEC6UL) == 0) {
            if (REG8(0x00114D5BUL) == 0x01) {
                REG8(0x00114D4CUL) = 0x03;
                screen_switch(0x14, 0x01, 0x00);
            } else {
                REG8(0x00114D4CUL) = 0x02;
                screen_switch(0x13, 0x01, 0x00);
            }
            REG8(0x00114D3CUL) = 0x01;
            if (REG8(0x00114D56UL) == 0) REG8(0x00114D67UL) = 0x01;
        } else {
            REG8(0x00114D48UL) = 0x02;
        }
        return;
    }

    if (value == 0x0002) {
        if (module_link_quiet()) message_show_held(index);

        if (module_machine_running() == 0) return;
        REG8(0x00114D3BUL) = 0x00;
        if (module_hoop_fits() == 0) return;
        if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return; }

        module_colour_step_service();
        REG8(0x00114D4FUL) = 0x01;
        if (module_home_request() != 0) return;

        if (module_link_quiet()) {
            REG8(0x0011A324UL) = 0x01;
            REG8(0x0011A326UL) = 0x01;
            REG8(0x0011A324UL) =
                (u8)((u8)(REG8(0x0011A324UL) & 0x7F) | 0x40);
            link_send_start();
            (void)module_flash_step(0x04);
        }
        return;
    }

    if (value == 0x0003) {
        if (module_link_quiet()) message_show_held(index);

        if (module_machine_running() == 0) return;
        if (module_hoop_fits() == 0) return;
        if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return; }

        module_colour_step_service();
        REG8(0x00114D4FUL) = 0x01;
        if (module_home_request() != 0) return;

        if (module_link_quiet()) {
            REG8(0x0011A324UL) = 0x01;
            REG8(0x0011A326UL) = 0x01;
            REG8(0x0011A324UL) = (u8)(REG8(0x0011A324UL) | 0xC0);
            link_send_start();
            (void)module_flash_step(0x04);
        }
        return;
    }

    if (value == 0x0004) {
        if (module_link_quiet()) message_show_held(index);

        REG8(0x00114D3BUL) = 0x00;
        if (module_hoop_fits() == 0) return;
        if (REG8(0x0011F10CUL) != 0) { module_pause_toggle(); return; }

        REG8(0x00114D4FUL) = 0x00;
        (void)module_home_request();
        (void)module_flash_step(0x04);
        REG16(0x0011F2DAUL) = 0x0000;
        REG16(0x0011F2DCUL) = 0x0000;

        if (REG8(0x00FFFEC6UL) == 0) {
            REG8(0x00114D30UL) = 0x2D;
            screen_switch(0x24, 0x01, 0x00);
        } else {
            REG8(0x00114D48UL) = 0x05;
        }
        return;
    }

    if (value == 0x0005) {
        REG8(0x00114D3BUL) = 0x00;
        REG8(0x00114D4FUL) = 0x01;
        if (module_home_request() != 0) return;

        if (REG8(0x00114D51UL) == 0x01) REG8(0x00114D51UL) = 0x00;
        else                            REG8(0x00114D51UL) = 0x01;
        box5_draw(REG8(0x00114D51UL));
        return;
    }

    if (value == 0x0006) {
        if (module_link_quiet()) message_show_held(index);

        if (REG8(0x00114D66UL) != 0) return;

        REG8(0x00114D4FUL) = 0x00;
        (void)module_home_request();
        REG8(0x00114D53UL) = 0x00;
        REG8(0x00114D4CUL) = 0x00;
        REG8(0x0011F10CUL) = 0x00;

        if (REG8(0x00FFFEC6UL) != 0) { REG8(0x00114D48UL) = 0x01; return; }
        if (module_link_quiet()) {
            screen_switch(0x15, 0x01, 0x00);
            REG8(0x00114D30UL) = 0x01;
            return;
        }
        module_panel_pause();          /* the link busy: box seven's body */
        return;
    }

    if (value == 0x0007) {
        module_panel_pause();
        return;
    }

    if (value == 0x0008) {
        if (module_link_quiet()) message_show_held(index);

        if (REG8(0x00114D66UL) != 0) return;

        REG8(0x00114D4FUL) = 0x00;
        (void)module_home_request();
        REG8(0x00114D53UL) = 0x00;
        REG8(0x00114D4CUL) = 0x00;
        REG8(0x0011F10CUL) = 0x00;

        if (REG8(0x00FFFEC6UL) != 0) { REG8(0x00114D48UL) = 0x03; return; }
        if (module_link_quiet()) {
            screen_switch(0x16, 0x01, 0x00);
            REG8(0x00114D30UL) = 0x02;
            return;
        }
        module_panel_box10(index);     /* the link busy: box ten's body */
        return;
    }

    if (value == 0x0009) {
        REG8(0x00114D4FUL) = 0x01;
        if (module_home_request() != 0) return;

        if (REG8(0x00114D76UL) > 0x12) {
            REG8(0x00114D76UL) = (u8)(REG8(0x00114D76UL) + 0xF6);
            REG8(0x00114D77UL) = (u8)(REG8(0x00114D77UL) + 0xFB);
            REG8(0x00114D78UL) = (u8)(REG8(0x00114D78UL) + 0x19);
        }
        if (REG8(0x00114D76UL) < 0x12) REG8(0x00114D76UL) = 0x12;
        if (REG8(0x00114D77UL) < 0x38) REG8(0x00114D77UL) = 0x38;
        if (REG8(0x00114D78UL) > 0xC8) REG8(0x00114D78UL) = 0xC8;

        label_percent();
        message_show_held(index);
        return;
    }

    if (value == 0x000A) {
        module_panel_box10(index);
        return;
    }

    if (value == 0x000B) {
        REG8(0x00114D4FUL) = 0x01;
        if (module_home_request() != 0) return;

        if (REG8(0x00114D76UL) < 0x3E && REG8(0x00114D77UL) < 0xFA &&
            REG8(0x00114D78UL) > 0x19) {
            REG8(0x00114D76UL) = (u8)(REG8(0x00114D76UL) + 0x0A);
            REG8(0x00114D77UL) = (u8)(REG8(0x00114D77UL) + 0x05);
            REG8(0x00114D78UL) = (u8)(REG8(0x00114D78UL) + 0xE7);
        }

        label_percent();
        message_show_held(index);
        return;
    }
}

/* H'22DA2A. Screen H'4E's press, and there is nothing under it.
 *
 * The hit test covers boxes one to H'17 and the jump table twenty-five
 * values, and every one of the twenty-five arms is the same two
 * instructions: the answer put to nought and a branch to the return. So the
 * whole of what this routine does is mark the screen state, show the held
 * message and ask whether the module is busy -- and even that question is
 * dead, because H'2443FA answers "not busy" for every state past H'0B and
 * this one is H'10.
 *
 * It is written out because the table is really there: twenty-five entries
 * pointing at twenty-five distinct stubs, which is a screen someone laid out
 * and never filled in.
 *
 * Nothing after the busy question can be seen from outside, and mutation
 * testing says so: inverting that question, and widening the range test by
 * one, are the two mutations of seven that no case kills. Both of them only
 * gate arms that do nothing, so there is nothing for a case to see.
 */
void module_extra_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0017, &value, &index) != 0x03) return;

    REG8(0x00114D4CUL) = 0x10;
    message_show_held(index);
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0018) return;

    /* Every arm of the table returns without doing anything. */
}

/* H'2384F0. The size the hoop is being held to, brought down to the slot's
 * own when the slot is the smaller.
 *
 * H'11F2D7 and H'11F2D8 are the width and the height in hand, and the slot's
 * pair at H'119F66 sits beside them. Either of the slot's being under the one
 * in hand is enough; a slot whose word at H'119F72 is nought is not one that
 * can be measured and is left alone. What it sets is the module's own action
 * code H'0A, and it puts bit 3 of H'11F0A0 down -- the bit a hoop nudge puts
 * up, so this is the other half of that pair.
 */
void module_size_shrink(void)
{
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4));

    if (REG8(0x00119F66UL + e) >= REG8(0x0011F2D7UL) &&
        REG8(0x00119F67UL + e) >= REG8(0x0011F2D8UL)) {
        return;
    }
    if (REG16(0x00119F72UL + e) == 0x0000) return;

    REG8(0x0011A321UL) = 0x0A;
    REG8(0x0011F0A0UL) &= (u8)~0x08;
    REG8(0x0011F2D7UL) = REG8(0x00119F66UL + e);
    REG8(0x0011F2D8UL) = REG8(0x00119F67UL + e);
}

/* The five bytes H'243FD6 keeps its copy of, taken from the slot in hand. */
static void module_slot_snapshot(void)
{
    const u8  s = REG8(0x0011A36CUL);
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)s << 4));

    REG8(0x0011F10EUL) = REG8(0x00119F66UL + e);
    REG8(0x0011F10FUL) = REG8(0x00119F67UL + e);
    REG8(0x0011F110UL) = REG8(0x00119F6BUL + e);
    REG8(0x0011F111UL) = REG8(0x00119F6CUL + e);
    REG8(0x0011F112UL) = s;
}


/* V3's percentage, pair and speed helpers are not here.
 *
 * They were the arms of V3's version of this screen -- module_pct_down and
 * the eight beside it -- and nothing else called them. V2's screen has no
 * such keys, so the helpers have no callers and no counterpart in this
 * image; carrying them over would have left ten functions in the build that
 * the ROM they are meant to match does not contain.
 */

/* H'22C392. Screen H'16's press: the module's hoop, size and start keys.
 *
 * This is not the V3 routine with the addresses moved. The two builds
 * disagree about the screen itself, and the whole of what follows was read
 * out of the V2 image rather than carried over:
 *
 *   - 25 touch boxes here, 22 in V3.
 *   - The values behind them have nothing in common. V3 renumbered this
 *     screen to a local H'01-H'15; V2 uses what look like the machine's own
 *     key codes, H'05, H'0E, H'10, H'19 and H'56-H'6A.
 *   - V3's screen adjusts two percentages, two pairs and the speed. V2's
 *     drives the hoop about on an eight-way pad and adjusts one size.
 *   - The percentage is kept as two bytes that are stepped together and
 *     added to make the number shown; V3 keeps one byte and doubles it.
 *     Same 2% step, different arithmetic.
 *   - V3 refuses values 5 to 7 outright before doing anything; V2 only
 *     leaves out the held message for value 5.
 *   - The screen number in H'114D4C is 8 here and 9 in V3.
 *
 * The eight guards below are written out at nearly every arm in the ROM;
 * they are shared here, and where an arm leaves one out that is noted.
 */

/* H'243FD6. Whether the slot in hand has moved since the last time anyone
 * asked: four of its bytes and the slot number itself, against the copy at
 * H'11F10E.
 *
 * H'114D31 up is an answer of yes whatever the bytes say, and it is put down
 * on the way past. Bit 0 of H'11A348 goes up every time, answer or no.
 *
 * The original writes the five-byte copy out six times over, once at the end
 * of each of the six ways to answer yes; here it is one helper called six
 * times, which is the same five stores in the same order.
 */
u8 module_slot_changed(void)
{
    const u8  s = REG8(0x0011A36CUL);
    const u32 e = (u32)(long)(short)(u16)((u16)((u16)s << 4));

    REG8(0x0011A348UL) |= 0x01;

    if (REG8(0x00114D31UL) != 0) {
        REG8(0x00114D31UL) = 0x00;
        module_slot_snapshot();
        return 0x01;
    }

    if (REG8(0x00119F66UL + e) != REG8(0x0011F10EUL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00119F67UL + e) != REG8(0x0011F10FUL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00119F6BUL + e) != REG8(0x0011F110UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x00119F6CUL + e) != REG8(0x0011F111UL)) {
        module_slot_snapshot();
        return 0x01;
    }
    if (REG8(0x0011F112UL) != s) {
        module_slot_snapshot();
        return 0x01;
    }
    return 0x00;
}

static u32 module_slot16(void)
{
    return (u32)(long)(short)(u16)((u16)((u16)REG8(0x0011A36CUL) << 4));
}

/* The guard the hoop keys go through. The ones that put a number back to
 * the middle do not look at H'114D13; the ones that move it up or down do. */
static u8 module_size_key_ready(u8 look_at_state)
{
    if (REG8(0x00114D59UL) != 0) { (void)link_claim(0x07); return 0x00; }
    if (module_home_request() != 0) return 0x00;

    if (look_at_state != 0 &&
        ((REG8(0x00114D13UL) & 0x02) || (REG8(0x00114D13UL) & 0x04))) {
        (void)link_claim(0x21);
        return 0x00;
    }

    if (module_fault_report(0x80) != 0) return 0x00;
    if (module_fault_report(0x82) != 0) return 0x00;
    if (module_nothing_to_report() == 0) return 0x00;
    return 0x01;
}

/* Every arm's way in: the module has to be home, and for most of them the
 * link has to be idle and nothing outstanding. */
static u8 module_sizes_ready(u8 claim_on_walk, u8 with_faults)
{
    if (module_home_request() != 0) return 0x00;

    if (claim_on_walk && REG8(0x00114D59UL) != 0) {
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

    int_to_decimal((short)(u16)((u16)REG8(0x00119F67UL + slot) +
                                (u16)REG8(0x00119F66UL + slot)),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;              /* '%' */
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_right_top((const char *)0x0011F0D4UL);
}

static void module_size_touched(void)
{
    REG8(0x00114D1CUL) = 0x01;
    REG8(0x0011F09FUL) = 0x02;
}

/* H'22C86C and H'22CBF6. One step down or up, both bytes together, with the
 * ends of the range tested on each byte before either moves. */
static void module_size_step(u8 up)
{
    const u32 slot = module_slot16();
    const u32 a = 0x00119F66UL + slot;
    const u32 b = 0x00119F67UL + slot;

    if (up) {
        if (REG8(a) >= 0x64 || REG8(b) >= 0x64) return;
    } else {
        if (REG8(a) <= 0x0A || REG8(b) <= 0x0A) return;
    }
    if (module_link_quiet() == 0) return;

    REG8(0x00114D0EUL) |= 0x10;
    REG8(a) = (u8)(REG8(a) + (up ? 1 : -1));
    REG8(b) = (u8)(REG8(b) + (up ? 1 : -1));
    module_size_percent_label();
    module_size_touched();
}

/* H'22CA1E. Back to the middle, and put back if the hoop will not take it.
 * This one does not claim the link on a walk; the two either side of it do. */
static void module_size_middle(void)
{
    const u32 slot = module_slot16();
    const u32 a = 0x00119F66UL + slot;
    const u32 b = 0x00119F67UL + slot;

    if (module_link_quiet() == 0) return;

    REG8(0x0011F097UL) = REG8(a);
    REG8(0x0011F098UL) = REG8(b);
    REG8(a) = 0x32;
    REG8(b) = 0x32;

    if (module_hoop_fits() == 0) {
        REG8(a) = REG8(0x0011F097UL);
        REG8(b) = REG8(0x0011F098UL);
        return;
    }
    module_size_percent_label();
    module_size_touched();
    REG8(0x00114D0EUL) |= 0x10;
}

/* H'22CFF4 upwards, nine of them. The pad: the same message every time with
 * the direction in H'11A321, H'01 to H'08 round the compass. */
static void module_hoop_step(u8 direction)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A321UL) = direction;
    REG8(0x00114D6AUL) = (u8)(REG8(0x00114D6AUL) + 1);
    if (REG8(0x00114D6BUL) != 0) REG8(0x0011F0A0UL) |= 0x01;
    REG8(0x0011F0A0UL) &= (u8)~0x08;
    REG8(0x00114D0EUL) |= 0x01;
    REG8(0x00114D0EUL) |= 0x10;
    link_send_start();
    if (REG8(0x00114D6BUL) != 0) REG8(0x00114D6CUL) = 0x01;
}

/* H'22D672. The centre of the pad, direction H'09. Not module_hoop_home,
 * which is the ROM's own routine and something else entirely. It counts nothing and
 * sets nothing afterwards, which is the whole of how it differs. */
static void module_hoop_centre(void)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A321UL) = 0x09;
    REG8(0x0011F0A0UL) &= (u8)~0x08;
    REG8(0x00114D0EUL) |= 0x01;
    REG8(0x00114D0EUL) |= 0x10;
    link_send_start();
}

/* H'22C6F2, H'22C75C and H'22C7E4. Three keys that each raise one bit of
 * H'11A346. The first does not ask about faults; the other two do. */
static void module_sizes_flag(u8 bit, u8 with_faults)
{
    if (module_home_request() != 0) return;
    if (REG8(0x00114D59UL) != 0) { link_claim(0x07); return; }
    if (with_faults) {
        if (module_fault_report(0x80) != 0) return;
        if (module_nothing_to_report() == 0) return;
    }
    if (module_link_quiet() == 0) return;

    REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) | (u16)(1u << bit));
}

/* H'22CE80 and H'22CEF4. Two keys that hand the module a job number. */
static void module_sizes_job(u8 job)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;
    if (REG8(0x00114D24UL) != 0) return;

    REG8(0x00114D1BUL) = 0x01;
    REG8(0x0011A320UL) = job;
}

void module_sizes_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0019, &value, &index) != 0x03) return;

    /* V3 turns 5, 6 and 7 away here. This one only leaves the message out. */
    if (value != 0x0005) message_show_held(index);
    REG8(0x00114D4CUL) = 0x08;
    if (module_busy() != 0) return;

    if ((u16)(value - 0x0005) > 0x0065) return;

    switch (value) {
    case 0x0005:                            /* H'22D6FA */
        if (REG8(0x00114D59UL) != 0) { link_claim(0x07); return; }
        if (module_sizes_ready(0x00, 0x01) == 0) return;
        if (module_link_quiet() == 0) return;
        {
            const u32 a = 0x00119F6BUL + module_slot16();

            REG8(a) = (u8)(REG8(a) == 0x01 ? 0x00 : 0x01);
            module_box4_press(REG8(a));
            module_size_touched();
            REG8(0x00114D0EUL) |= 0x10;
        }
        return;

    case 0x000E:                            /* H'22C7E4 */
        module_sizes_flag(2, 0x01);
        return;

    case 0x0010:                            /* H'22CDFC */
        if (module_home_request() != 0) return;
        if (REG8(0x00114D59UL) != 0) return;
        if (REG8(0x00114D30UL) != 0) return;
        if (module_link_quiet() == 0) return;

        embroidery_panel_save();
        REG8(0x00114D30UL) = 0x06;
        screen_switch(0x37, 0x01, 0x00);
        pattern_mark_ready();
        return;

    case 0x0019:                            /* H'22D9A4 */
        if (REG8(0x00114D30UL) != 0) return;
        if (module_link_quiet() == 0) return;

        screen_switch(0x23, 0x01, 0x00);
        embroidery_panel_save();
        REG8(0x00114D30UL) = 0x03;
        REG8(0x00114D47UL) = 0x00;
        REG8(0x00114D52UL) = 0x01;
        pattern_mark_ready();
        return;

    case 0x0056:                            /* H'22C5A6 */
        if (REG8(0x00114D30UL) != 0) return;
        if (module_home_request() != 0) return;
        if (REG8(0x00114D59UL) != 0) { link_claim(0x07); return; }
        if (module_fault_report(0x80) != 0) return;
        if (module_nothing_to_report() == 0) return;

        REG8(0x00114D0EUL) &= (u8)~0x01;
        REG8(0x00114D0EUL) &= (u8)~0x02;
        embroidery_panel_save();
        screen_switch(0x16, 0x01, 0x00);
        REG8(0x00114D30UL) = 0x02;
        return;

    case 0x0057:                            /* H'22C624, the one that sews */
        if (REG8(0x00114D59UL) != 0) { module_reset_walk(); return; }
        if (module_home_request() != 0) return;
        /* V3 asks about H'84 as well; this build does not. */
        if (module_fault_report(0x81) != 0) return;

        pattern_slot_begin();
        REG8(0x0011A129UL + module_slot12()) = REG8(0x00114D5BUL);
        REG8(0x0011A12BUL + module_slot12()) =
            (u8)((u16)REG8(0x00114D4AUL) / 0x1B);

        /* V3 sends message 1 here first, when the link is quiet and there is
         * something to send. This build goes straight on. */
        message_show_held(index);
        if (REG8(0x00114D5BUL) == 0x01) {
            REG8(0x00114D4CUL) = 0x03;
            screen_switch(0x14, 0x01, 0x00);
        } else {
            REG8(0x00114D4CUL) = 0x02;
            screen_switch(0x13, 0x01, 0x00);
        }
        REG8(0x00114D3CUL) = 0x01;
        if (REG8(0x00114D56UL) == 0) REG8(0x00114D67UL) = 0x01;
        return;

    case 0x0058: module_sizes_flag(1, 0x00); return;   /* H'22C6F2 */
    case 0x0059: module_sizes_flag(0, 0x01); return;   /* H'22C75C */

    case 0x005A:                            /* H'22C86C */
        if (module_sizes_ready(0x01, 0x01) == 0) return;
        module_size_step(0x00);
        return;

    case 0x005B:                            /* H'22CA1E */
        if (module_sizes_ready(0x00, 0x01) == 0) return;
        module_size_middle();
        return;

    case 0x005C:                            /* H'22CBF6 */
        if (module_sizes_ready(0x01, 0x01) == 0) return;
        module_size_step(0x01);
        return;

    case 0x005D: module_sizes_job(0x03); return;       /* H'22CE80 */
    case 0x005E: module_sizes_job(0x02); return;       /* H'22CEF4 */

    case 0x005F:                            /* H'22CF68 */
        if (module_home_request() != 0) return;
        if (module_can_talk() == 0) return;
        if (REG8(0x00114D5AUL) == 0) module_talk_end();
        if (REG8(0x00114D24UL) != 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00114D32UL) = 0x01;
        REG8(0x00114D1BUL) = 0x01;
        REG8(0x0011A31EUL) = 0x01;
        REG8(0x0011A320UL) = 0x01;
        REG8(0x00114D72UL) = 0x00;
        return;

    case 0x0060:                            /* H'22CFF4, V3's H'0C */
        if (module_home_request() != 0) return;
        if (module_fault_report(0x82) != 0) return;
        if (REG8(0x00114D24UL) != 0) return;
        if (module_link_quiet() == 0) return;

        if (module_slot_changed() != 0) {
            REG8(0x00114D1BUL) = 0x01;
            REG8(0x00114D25UL) = 0x01;
            REG8(0x0011A325UL) = 0x01;
            if (pattern_attr_bit3() != 0) module_size_shrink();
            REG8(0x00114D0EUL) |= 0x08;
            REG8(0x00114D0EUL) &= (u8)~0x04;
        } else {
            REG8(0x00114D25UL) = 0x01;
            REG8(0x00114D0EUL) &= (u8)~0x08;
            REG8(0x00114D0EUL) |= 0x04;
        }
        return;

    /* The pad, H'61 to H'69, in the order the ROM numbers the directions. */
    case 0x0062: module_hoop_step(0x01); return;       /* H'22D15E */
    case 0x0063: module_hoop_step(0x02); return;       /* H'22D218 */
    case 0x0066: module_hoop_step(0x03); return;       /* H'22D38C */
    case 0x0069: module_hoop_step(0x04); return;       /* H'22D5B8 */
    case 0x0068: module_hoop_step(0x05); return;       /* H'22D4FE */
    case 0x0067: module_hoop_step(0x06); return;       /* H'22D444 */
    case 0x0064: module_hoop_step(0x07); return;       /* H'22D2D2 */
    case 0x0061: module_hoop_step(0x08); return;       /* H'22D0A4 */
    case 0x0065: module_hoop_centre();    return;      /* H'22D672 */

    case 0x006A:                            /* H'22D820 */
        if (REG8(0x00114D59UL) != 0) { link_claim(0x07); return; }
        if (module_sizes_ready(0x00, 0x01) == 0) return;
        if (module_link_quiet() == 0) return;
        if (module_turn_fits(0x01) == 0) return;
        {
            const u32 a = 0x00119F6CUL + module_slot16();
            short deg;

            REG8(a) = (u8)(REG8(a) - 0x06);
            if (REG8(a) == 0) REG8(a) = 0x48;

            deg = (short)(0x00B4 - (short)(u16)(REG8(a) * 5));
            REG16(0x0011F090UL) = (u16)deg;
            if (deg < 0) {
                REG16(0x0011F090UL) = (u16)(REG16(0x0011F090UL) + 0x0168);
            }
            int_to_decimal((short)REG16(0x0011F090UL), (char *)0x0011F0D4UL);
            REG8(0x0011F092UL) = 0xB0;      /* the degree sign */
            REG8(0x0011F093UL) = 0x00;
            module_label_right_foot((const char *)0x0011F0D4UL);
            module_size_touched();
            REG8(0x00114D0EUL) |= 0x10;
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
 * The design's width and height come from H'104C6E and H'104CA6, scaled by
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
        (u16)((u16)REG8(0x0011A36CUL) << 4));
    const u32 idx = (u32)(long)(short)(u16)(
        (u16)((u16)REG8(0x0011A126UL + (u32)(long)(short)(u16)(
            0x0012 * (u16)REG8(0x0011A36CUL))) << 1));
    const float w = (float)(u32)REG8(0x00119F66UL + s16) * 2.0f / 100.0f
                    * (float)(u32)REG16(0x00104C6EUL + idx);
    const float h = (float)(u32)REG8(0x00119F67UL + s16) * 2.0f / 100.0f
                    * (float)(u32)REG16(0x00104CA6UL + idx);
    const float diag = float_sqrt(h * h + w * w);
    float corner = 0.0f, ang = 0.0f, t, x, y;

    if (f2u(w) != 0) corner = float_atan(h / w);

    /* Six degrees down, and only down. V3 takes an `up' and a `by' here and
     * has six callers between them; this build has the step built in at
     * -6.0f and exactly one caller, the rotate key on screen H'16. */
    if (turn == 0x01) {
        ang = (float)(u32)REG8(0x00119F6CUL + s16) - 6.0f;
    } else if (turn == 0x00) {
        ang = (float)(u32)REG8(0x00119F6CUL + s16);
    }

    ang = (ang * 5.0f + -180.0f) * 0.017453277f;
    if (REG8(0x00119F6BUL + s16) == 0x01) ang = float_flip(ang);

    t = corner + ang;
    x = float_cos(t) * diag;
    if ((long)f2u(x) < 0) x = float_flip(x);
    y = float_sin(t) * diag;
    if ((long)f2u(y) < 0) y = float_flip(y);

    if (module_turn_clear(0x00119F72UL + s16, 0x0011A332UL, x) == 0) return 0x00;
    if (module_turn_clear(0x00119F74UL + s16, 0x0011A334UL, y) == 0) return 0x00;

    t = ang - corner;
    x = float_cos(t) * diag;
    if ((long)f2u(x) < 0) x = float_flip(x);
    y = float_sin(t) * diag;
    if ((long)f2u(y) < 0) y = float_flip(y);

    if (module_turn_clear(0x00119F72UL + s16, 0x0011A332UL, x) == 0) return 0x00;
    if (module_turn_clear(0x00119F74UL + s16, 0x0011A334UL, y) == 0) return 0x00;

    return 0x01;
}

/* The guard three of screen H'15's keys share. Home first, then the two
 * state bits, then the module's own busy byte; the two that go on to set a
 * bit in H'11A346 also want a clean fault report and something to report,
 * and the one in the middle does not. */
static u8 module_hoop_key_ready(u8 look_at_faults)
{
    if (module_home_request() != 0) return 0x00;
    if ((REG8(0x00114D13UL) & 0x02) || (REG8(0x00114D13UL) & 0x04)) {
        (void)link_claim(0x21);
        return 0x00;
    }
    if (REG8(0x00114D59UL) != 0) { (void)link_claim(0x07); return 0x00; }
    if (look_at_faults != 0) {
        if (module_fault_report(0x80) != 0) return 0x00;
        if (module_nothing_to_report() == 0) return 0x00;
    }
    return 0x01;
}

/* The number the three size keys put in the top right. The two percentages
 * always move together on this screen, so their sum is twice either one --
 * the same doubled figure screen H'16 shows, worked out the other way. */
static void module_hoop_pct_text(void)
{
    const u32 e = module_slot16();

    int_to_decimal((short)(u16)((u16)REG8(0x00119F67UL + e)
                                + (u16)REG8(0x00119F66UL + e)),
                   (char *)0x0011F0D4UL);
    REG8(0x0011F092UL) = 0x25;   /* '%' */
    REG8(0x0011F093UL) = 0x00;
    str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
    module_label_right_top((const char *)0x0011F0D4UL);
    REG8(0x00114D1CUL) = 0x01;
    REG8(0x0011F09FUL) = 0x02;
}

/* One of the nine keys that move the hoop. H'11A321 carries the direction
 * and the message goes straight out; the middle key, which puts the hoop
 * back where it started, is the one that does not count the step. */
static void module_hoop_nudge_key(u8 dir, u8 counted)
{
    if (module_home_request() != 0) return;
    if (module_running() == 0) { (void)link_claim(0x03); return; }
    if (module_link_quiet() == 0) return;

    REG8(0x0011F09FUL) = 0x03;
    REG8(0x0011A321UL) = dir;
    if (counted != 0) {
        REG8(0x00114D6AUL) = (u8)(REG8(0x00114D6AUL) + 1);
        if (REG8(0x00114D6BUL) != 0) REG8(0x0011F0A0UL) |= 0x01;
    }
    REG8(0x0011F0A0UL) &= (u8)~0x08;
    REG8(0x00114D0EUL) |= 0x01;
    REG8(0x00114D0EUL) |= 0x10;
    link_send_start();
    if (counted != 0 && REG8(0x00114D6BUL) != 0) REG8(0x00114D6CUL) = 0x01;
}

/* The two keys that turn the design. H'119F6C counts five degrees a step
 * from one to H'48, and H'114D6E says whether the key is being held down --
 * held takes six steps at a time and falls back to one when six would not
 * fit. The label counts the other way round, a hundred and eighty less five
 * degrees a step, brought back into range by a whole turn. */
static void module_hoop_turn_key(u8 up)
{
    const u32 e = module_slot16();
    u8 ok;

    if (module_size_key_ready(0x01) == 0) return;
    if (module_link_quiet() == 0) return;

    /* These three calls are V3's, and they cannot be right here: this
     * build's module_turn_fits takes only a `turn', always steps six
     * degrees down, and has exactly one caller in the whole image -- the
     * rotate key on screen H'16, not this. Whatever V2 does on this key it
     * does some other way. The calls are cut down to what the routine now
     * takes so the build stands; module_hoop_screen, which this belongs to,
     * is the next thing on the list and will settle it. */
    (void)up;
    if (REG8(0x00114D6EUL) != 0) {
        ok = module_turn_fits(0x01);
        if (ok == 0) {
            REG8(0x00114D6EUL) = 0x00;
            ok = module_turn_fits(0x01);
        }
    } else {
        ok = module_turn_fits(0x01);
    }
    if (ok == 0) return;

    REG8(0x00114D6DUL) = (u8)(REG8(0x00114D6DUL) + 1);

    if (up == 0x00) {
        if (REG8(0x00114D6EUL) != 0) {
            if (REG8(0x00119F6CUL + e) >= 0x06) {
                REG8(0x00119F6CUL + e) = (u8)(REG8(0x00119F6CUL + e) - 0x06);
            } else {
                REG8(0x00119F6CUL + e) = 0x00;
            }
        } else {
            if (REG8(0x00119F6CUL + e) >= 0x01) {
                REG8(0x00119F6CUL + e) = (u8)(REG8(0x00119F6CUL + e) - 0x01);
            } else {
                REG8(0x00119F6CUL + e) = 0x00;
            }
        }
        if (REG8(0x00119F6CUL + e) == 0x00) REG8(0x00119F6CUL + e) = 0x48;
    } else {
        if (REG8(0x00114D6EUL) != 0) {
            if (REG8(0x00119F6CUL + e) <= 0x42) {
                REG8(0x00119F6CUL + e) = (u8)(REG8(0x00119F6CUL + e) + 0x06);
            } else {
                REG8(0x00119F6CUL + e) = 0x48;
            }
        } else {
            if (REG8(0x00119F6CUL + e) <= 0x47) {
                REG8(0x00119F6CUL + e) = (u8)(REG8(0x00119F6CUL + e) + 0x01);
            } else {
                REG8(0x00119F6CUL + e) = 0x48;
            }
        }
        if (REG8(0x00119F6CUL + e) == 0x48) REG8(0x00119F6CUL + e) = 0x00;
    }

    {
        const short shown = (short)(u16)(0x00B4
            - (u16)((u16)REG8(0x00119F6CUL + e) * (u16)0x0005));

        REG16(0x0011F090UL) = (u16)shown;
        if (shown < 0) {
            REG16(0x0011F090UL) = (u16)(REG16(0x0011F090UL) + 0x0168);
        }
        int_to_decimal((short)REG16(0x0011F090UL), (char *)0x0011F0D4UL);
        REG8(0x0011F092UL) = 0x67;   /* the degree mark in this font */
        REG8(0x0011F093UL) = 0x00;
        str_append((char *)0x0011F0D4UL, (const char *)0x0011F092UL);
        module_label_right_foot((const char *)0x0011F0D4UL);
        REG8(0x00114D1CUL) = 0x01;
        REG8(0x0011F09FUL) = 0x02;
        REG8(0x00114D0EUL) |= 0x10;
    }
}

/* H'22C24C. Screen H'15's press: where the design sits in the hoop, how big
 * it is and which way round it faces.
 *
 * The hit test covers boxes one to H'19 and the table twenty-five values,
 * every one of which has an arm of its own.
 *
 * H'01 starts the sewing, H'08 and H'19 are the two ways out and H'0C
 * redraws. H'02, H'03 and H'0D each set a bit in H'11A346. H'04 mirrors the
 * design. H'05 to H'07 are the size, which moves both percentages together.
 * H'09 to H'0B talk to the module. H'0E to H'16 are the nine keys that move
 * the hoop, H'17 and H'18 the two that turn the design.
 *
 * Box four is the only one whose press is not shown as held. */
void module_hoop_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0019, &value, &index) != 0x03) return;

    if (value != 0x0004) message_show_held(index);
    REG8(0x00114D4CUL) = 0x08;
    if (module_busy() != 0) return;

    if ((u16)(value - 1) > 0x0018) return;

    if (value == 0x0001) {
        if (REG8(0x00114D59UL) != 0) { module_reset_walk(); return; }
        if (module_home_request() != 0) return;
        if (module_fault_report(0x81) != 0) return;
        if (module_fault_report(0x84) != 0) return;

        pattern_slot_begin();
        REG8(0x0011A129UL + module_slot12()) = REG8(0x00114D5BUL);
        REG8(0x0011A12BUL + module_slot12()) =
            (u8)((u16)REG8(0x00114D4AUL) / 0x1B);

        /* The message only goes out when the link is quiet and there is
         * something to send; the screen changes either way. */
        if (module_link_quiet() && REG8(0x0011A34CUL) != 0) {
            REG8(0x0011F09FUL) = 0x01;
            link_send_start();
            while (module_link_quiet() == 0) rom_host_service();
        }

        message_show_held(index);
        if (REG8(0x00114D5BUL) == 0x01) {
            REG8(0x00114D4CUL) = 0x03;
            screen_switch(0x14, 0x01, 0x00);
        } else {
            REG8(0x00114D4CUL) = 0x02;
            screen_switch(0x13, 0x01, 0x00);
        }
        REG8(0x00114D3CUL) = 0x01;
        if (REG8(0x00114D56UL) == 0) REG8(0x00114D67UL) = 0x01;
        return;
    }

    if (value == 0x0002) {
        if (module_hoop_key_ready(0x01) == 0) return;
        if (module_link_quiet() == 0) return;
        REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) | 0x0001);
        return;
    }

    if (value == 0x0003) {
        if (module_hoop_key_ready(0x00) == 0) return;
        if (module_link_quiet() == 0) return;
        REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) | 0x0002);
        return;
    }

    if (value == 0x000D) {
        if (module_hoop_key_ready(0x01) == 0) return;
        if (module_link_quiet() == 0) return;
        REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) | 0x0004);
        return;
    }

    if (value == 0x0004) {
        const u32 e = module_slot16();

        if (module_size_key_ready(0x01) == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00119F6BUL + e) =
            (REG8(0x00119F6BUL + e) == 0x01) ? 0x00 : 0x01;
        module_box4_press(REG8(0x00119F6BUL + e));
        REG8(0x00114D1CUL) = 0x01;
        REG8(0x0011F09FUL) = 0x02;
        REG8(0x00114D0EUL) |= 0x10;
        return;
    }

    if (value == 0x0005) {
        const u32 e = module_slot16();

        if (module_size_key_ready(0x01) == 0) return;
        if (REG8(0x00119F66UL + e) <= 0x0A) return;
        if (REG8(0x00119F67UL + e) <= 0x0A) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00114D0EUL) |= 0x10;
        REG8(0x00119F66UL + e) = (u8)(REG8(0x00119F66UL + e) - 1);
        REG8(0x00119F67UL + e) = (u8)(REG8(0x00119F67UL + e) - 1);
        module_hoop_pct_text();
        return;
    }

    if (value == 0x0006) {
        const u32 e = module_slot16();

        /* This one asks neither the module's busy byte nor the two state
         * bits: it only puts the size back to a hundred per cent. */
        if (module_home_request() != 0) return;
        if (module_fault_report(0x80) != 0) return;
        if (module_fault_report(0x82) != 0) return;
        if (module_nothing_to_report() == 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x0011F097UL) = REG8(0x00119F66UL + e);
        REG8(0x0011F098UL) = REG8(0x00119F67UL + e);
        REG8(0x00119F66UL + e) = 0x32;
        REG8(0x00119F67UL + e) = 0x32;
        if (module_hoop_fits() != 0) {
            module_hoop_pct_text();
            REG8(0x00114D0EUL) |= 0x10;
        } else {
            REG8(0x00119F66UL + e) = REG8(0x0011F097UL);
            REG8(0x00119F67UL + e) = REG8(0x0011F098UL);
        }
        return;
    }

    if (value == 0x0007) {
        const u32 e = module_slot16();

        if (module_size_key_ready(0x01) == 0) return;
        if (REG8(0x00119F66UL + e) >= 0x64) return;
        if (REG8(0x00119F67UL + e) >= 0x64) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00119F66UL + e) = (u8)(REG8(0x00119F66UL + e) + 1);
        REG8(0x00119F67UL + e) = (u8)(REG8(0x00119F67UL + e) + 1);
        if (module_hoop_fits() != 0) {
            module_hoop_pct_text();
            REG8(0x00114D0EUL) |= 0x10;
        } else {
            REG8(0x00119F66UL + e) = (u8)(REG8(0x00119F66UL + e) - 1);
            REG8(0x00119F67UL + e) = (u8)(REG8(0x00119F67UL + e) - 1);
        }
        return;
    }

    if (value == 0x0008) {
        if (REG8(0x00114D30UL) != 0) return;
        if (module_home_request() != 0) return;

        REG8(0x00114D0EUL) &= (u8)~0x01;
        REG8(0x00114D0EUL) &= (u8)~0x02;
        embroidery_panel_save();
        screen_switch(0x16, 0x01, 0x00);
        REG8(0x00114D30UL) = 0x02;
        return;
    }

    if (value == 0x0009 || value == 0x000A) {
        if (module_home_request() != 0) return;
        if (module_running() == 0) { (void)link_claim(0x03); return; }
        if (module_link_quiet() == 0) return;
        if (REG8(0x00114D24UL) != 0) return;

        REG8(0x00114D1BUL) = 0x01;
        REG8(0x0011A320UL) = (value == 0x0009) ? 0x03 : 0x02;
        return;
    }

    if (value == 0x000B) {
        if (module_home_request() != 0) return;
        if (module_can_talk() == 0) return;
        if (REG8(0x00114D5AUL) == 0) module_talk_end();
        if (REG8(0x00114D24UL) != 0) return;
        if (module_link_quiet() == 0) return;

        REG8(0x00114D32UL) = 0x01;
        REG8(0x00114D1BUL) = 0x01;
        REG8(0x0011A31EUL) = 0x01;
        REG8(0x0011A320UL) = 0x01;
        REG8(0x00114D72UL) = 0x00;
        return;
    }

    if (value == 0x000C) {
        if (module_home_request() != 0) return;
        if (module_fault_report(0x82) != 0) return;
        if (REG8(0x00114D24UL) != 0) return;
        if (module_link_quiet() == 0) return;

        if (module_slot_changed() != 0) {
            REG8(0x00114D1BUL) = 0x01;
            REG8(0x00114D25UL) = 0x01;
            REG8(0x0011A325UL) = 0x01;
            if (pattern_attr_bit3() != 0) module_size_shrink();
            REG8(0x00114D0EUL) |= 0x08;
            REG8(0x00114D0EUL) &= (u8)~0x04;
        } else {
            REG8(0x00114D25UL) = 0x01;
            REG8(0x00114D0EUL) &= (u8)~0x08;
            REG8(0x00114D0EUL) |= 0x04;
        }
        return;
    }

    /* The nine that move the hoop. H'12 is the one in the middle. */
    if (value >= 0x000E && value <= 0x0016) {
        static const u8 way[9] = { 0x08, 0x01, 0x02, 0x07, 0x09,
                                   0x03, 0x06, 0x05, 0x04 };
        const u8 dir = way[value - 0x000E];

        module_hoop_nudge_key(dir, (u8)(value != 0x0012));
        return;
    }

    if (value == 0x0017) { module_hoop_turn_key(0x00); return; }
    if (value == 0x0018) { module_hoop_turn_key(0x01); return; }

    if (value == 0x0019) {
        if (REG8(0x00114D30UL) != 0) return;
        if (module_link_quiet() == 0) return;

        screen_switch(0x23, 0x01, 0x00);
        embroidery_panel_save();
        REG8(0x00114D30UL) = 0x03;
        REG8(0x00114D47UL) = 0x00;
        REG8(0x00114D52UL) = 0x01;
        pattern_mark_ready();
        return;
    }
}

/* H'238498. Whether the box `n' of the picking grid would reach past the
 * last pattern there is. H'114D49 is the first pattern the page shows and
 * H'0FFE40 how many there are altogether, so a box beyond the count is one
 * with nothing in it. */
u8 module_pick_past_end(u8 n)
{
    const u16 want = (u16)((u16)REG8(0x00114D49UL) + (u16)n);
    const u16 have = (u16)REG8(0x000FFE40UL);

    if ((short)want > (short)have) return 0x01;
    return 0x00;
}

/* H'247A18 and H'247A64. Two more arrows: box ten and box eleven, each with
 * a lit picture and a dim one. They share their pictures with the page
 * arrows below, which is why the addresses are written out here rather than
 * given names of their own. */
void module_arrow_10(u8 lit)
{
    if (lit != 0) hitbox_blit(0x000A, LCD_FRAME_A, 0x0034E46CUL);
    else          hitbox_blit(0x000A, LCD_FRAME_A, 0x0034E4A8UL);
}

void module_arrow_11(u8 lit)
{
    if (lit != 0) hitbox_blit(0x000B, LCD_FRAME_A, 0x0034E4E4UL);
    else          hitbox_blit(0x000B, LCD_FRAME_A, 0x0034E520UL);
}

/* H'238B9C. The stitch stream and the marks that go with it put back to
 * nothing: H'0A41 bytes of whatever H'11F0C4 points at, the two H'15-byte
 * tables at H'10401B and H'104006, and the dozen odds and ends around
 * H'103FF7 that say where the stream has got to. */
void module_stitch_marks_clear(void)
{
    u16 i;
    u8 k;

    for (i = 0; i < 0x0A41; i++) REG8(REG32(0x0011F0C4UL) + (u32)i) = 0x00;

    for (k = 0; k < 0x15; k++) {
        REG8(0x0010401BUL + (u32)k) = 0x00;
        REG8(0x00104006UL + (u32)k) = 0x00;
    }

    REG8(0x00103FF7UL) = 0x00;
    REG8(0x00104004UL) = 0x00;
    REG8(0x00104000UL) = 0x00;
    REG16(0x00103FFCUL) = 0x0000;
    REG8(0x00103FF8UL) = 0x00;
    REG8(0x00103FF9UL) = 0x00;
    REG16(0x00103FFAUL) = 0x0000;
    REG16(0x00103FFEUL) = 0x0000;
    REG8(0x00104002UL) = 0x00;
    REG8(0x00104003UL) = 0x00;
}

/* H'230BEC. A number written right-aligned into a box, and -- when `mark' is
 * anything but nought -- the character at H'6D in this font put in a second
 * box sixty-two pixels to its left. H'11F0D9 is cleared first so that a
 * shorter number cannot leave a digit of the last one behind it. */
void module_number_label(short n, u16 x0, u16 y0, u16 x1, u16 y1, u16 mark)
{
    REG8(0x0011F0D9UL) = 0x00;
    int_to_decimal(n, (char *)0x0011F0D4UL);
    text_draw((const char *)0x0011F0D4UL, x0, y0, x1, y1,
              0x0001, 0x00, (const u8 *)0x00119AF6UL);

    if (mark != 0) {
        REG8(0x0011F0D4UL) = 0x6D;
        REG8(0x0011F0D5UL) = 0x00;
        text_draw((const char *)0x0011F0D4UL, (u16)(x0 + 0xFFC2), y0,
                  (u16)(x1 + 0xFFC2), y1, 0x0001, 0x00,
                  (const u8 *)0x00119AF6UL);
    }
}

/* H'242ABC. The picked pattern handed over to the module: a code in
 * H'11A327 worked out from the slot's second record byte, then two messages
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
    const u8 k = REG8(0x0011A12BUL + module_slot12());

    REG8(0x0011A327UL) = (u8)(0x0C + (k > 0x08 ? 0x09 : k));

    while (module_link_quiet() == 0) module_panel_blink(0x01);

    REG8(0x0011F09FUL) = 0x03;
    link_send_start();

    while ((REG8(0x00114D0EUL) & 0x21) != 0 || REG8(0x0011F09CUL) != 0 ||
           REG8(0x0011F0B4UL) != 0) {
        module_panel_blink(0x01);
    }

    REG8(0x0011F09FUL) = 0x04;
    REG8(0x0011F0A0UL) = 0x01;
    link_send_start();

    while (module_link_quiet() == 0) module_panel_blink(0x01);

    module_panel_box(0x01);
}

/* H'2378B2. One row of the picking grid: three cells across, each holding a
 * pattern's thumbnail and its number beside it.
 *
 * `row' picks the row and gives the cells their y; the loop runs the three
 * cells across and gives them their x, and the pattern each cell shows is
 * H'114D49 plus three for the row plus one for the cell. `count' is how many
 * of the three have a pattern at all -- a cell past it is cleared and left
 * empty.
 *
 * The thumbnails are H'022E bytes apart in a block that is either in RAM at
 * H'0E0200 or in the data at H'1002EE, which `from_ram' chooses, and each is
 * H'3E rows of nine bytes with a bit to a pixel, drawn one pixel at a time.
 *
 * The number beside a cell is drawn with the mark after it only when the
 * module has more patterns than the machine knows about and this cell is one
 * of the extra ones -- bit 1 of H'114D0F says the module has been asked, and
 * H'100215 against H'0FFE40 is how many more. The ROM writes the plain case
 * out twice, once for each way of reaching it. */
void module_pick_row(u8 row, u16 first, u16 count, u16 from_ram)
{
    const u32 src = ((from_ram & 0xFF) == 0x01 ? 0x000E0200UL : 0x001002EEUL)
                  + (u32)(u16)((u16)first * (u16)0x022E);
    const u16 y0 = (u16)((u16)((u16)row << 2)
                         + (u16)((u16)0x003E * (u16)row) + 0x0029);
    const u8 gap = 0x06;
    u16 c;

    for (c = 0; c < 0x0003; c++) {
        const u16 x0 = (u16)((u16)(0x0008 + (u16)(0x004C * c))
                             + (c < 0x0002 ? 0x0000 : 0x0002));
        const u8 n = (u8)((u8)((u8)c + 0x01) + (u8)(0x03 * row)
                          + REG8(0x00114D49UL));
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

        if (REG8(0x00114D0FUL) & 0x02) {
            const u8 extra = (u8)(REG8(0x000FFE40UL) - REG8(0x00100215UL));

            REG8(0x00114D74UL) = extra;
            REG8(0x00114D75UL) = REG8(0x000FFE40UL);

            if ((short)(u16)((u16)REG8(0x000FFE40UL)
                             - (u16)REG8(0x00100215UL)) < (short)(u16)n &&
                REG8(0x0011A129UL + module_slot12()) == 0) {
                shown = (u8)(n - extra);
                mark = 0x0001;
            }
        }

        module_number_label((short)(u16)shown, (u16)(x0 - gap + 0x0044), y0,
                            (u16)(x0 + 0x0046), (u16)(y0 + gap), mark);
    }
}

/* H'237B9A and H'237CEE. The two keys that page the picking grid.
 *
 * Both start by looking for a colour boundary between where the page is now
 * and where the step would take it: the colours are H'1B patterns apart, and
 * if one falls inside the step the page does not move at all -- instead
 * H'114D4A is put on the boundary, H'114D45 says which way it was reached
 * and the slot's record byte takes the colour's number. Only when no
 * boundary is in the way does the page itself move three along.
 *
 * When it does move, the three rows already on the screen are slid up or
 * down by a region copy and the one row that has come into view is drawn.
 * The two arrows are then lit or dimmed by where the page has ended up. */
void module_page_back(void)
{
    u8 k;

    if (REG8(0x00114D49UL) == 0) return;

    for (k = 0x01; k < 0x0A; k++) {
        const u16 top   = (u16)((u16)0x001B * (u16)k);
        const u16 first = (u16)REG8(0x00114D49UL);

        if ((short)top < (short)first) continue;
        if ((short)(u16)(top + 0xFFFA) > (short)first) continue;
        if ((u16)((u16)(k - 1) * (u16)0x001B) == (u16)REG8(0x00114D4AUL)) {
            continue;
        }

        REG8(0x00114D4AUL) = (u8)((u8)(k - 1) * (u8)0x1B);
        REG8(0x00114D45UL) = 0x02;
        REG8(0x0011A12BUL + module_slot12()) = (u8)(k - 1);
        REG8(0x00114D69UL) = 0x00;
        return;
    }

    REG8(0x00114D49UL) = (u8)(REG8(0x00114D49UL) - 0x03);

    region_copy(0x0008, 0x0029, 0x00ED, 0x00A8, 0x006B,
                LCD_FRAME_A, LCD_FRAME_A);

    {
        short rows = (short)(u16)((u16)REG8(0x000FFE40UL)
                                  - (u16)REG8(0x00114D49UL));
        const u8 row = (u8)(REG8(0x00114D49UL) - REG8(0x00114D4AUL));

        if (rows > 0x0003) rows = 0x0003;
        if (rows >= 0) module_pick_row(0x00, (u16)row, (u16)rows, 0x0000);
    }

    module_arrow_10(REG8(0x00114D49UL) != 0 ? 0x01 : 0x00);
    module_arrow_11((short)(u16)((u16)REG8(0x000FFE40UL)
                                 - (u16)REG8(0x00114D49UL)) > 0x0009
                    ? 0x01 : 0x00);
}

void module_page_on(void)
{
    u8 k;

    if (!((short)(u16)((u16)REG8(0x000FFE40UL)
                       - (u16)REG8(0x00114D49UL)) > 0x0009)) {
        return;
    }

    for (k = 0x01; k < 0x0A; k++) {
        const u16 top   = (u16)((u16)0x001B * (u16)k);
        const u16 first = (u16)REG8(0x00114D49UL);

        if ((short)(u16)(top + 0xFFF7) > (short)first) continue;
        if ((short)(u16)(top + 0xFFFD) < (short)first) continue;
        if (top == (u16)REG8(0x00114D4AUL)) continue;

        REG8(0x00114D4AUL) = (u8)((u8)0x1B * k);
        REG8(0x00114D45UL) = 0x01;
        REG8(0x0011A12BUL + module_slot12()) = k;
        REG8(0x00114D69UL) = 0x01;
        return;
    }

    REG8(0x00114D49UL) = (u8)(REG8(0x00114D49UL) + 0x03);

    region_copy(0x0008, 0x006B, 0x00ED, 0x00EA, 0x0029,
                LCD_FRAME_A, LCD_FRAME_A);

    {
        short rows = (short)(u16)((u16)REG8(0x000FFE40UL)
                                  - (u16)((u16)REG8(0x00114D49UL) + 0x0006));
        const u8 row = (u8)((u8)(REG8(0x00114D49UL)
                                 - REG8(0x00114D4AUL)) + 0x06);

        if (rows > 0x0003) rows = 0x0003;
        if (rows >= 0) module_pick_row(0x02, (u16)row, (u16)rows, 0x0000);
    }

    module_arrow_10(REG8(0x00114D49UL) != 0 ? 0x01 : 0x00);
    module_arrow_11((short)(u16)((u16)REG8(0x000FFE40UL)
                                 - (u16)REG8(0x00114D49UL)) > 0x0009
                    ? 0x01 : 0x00);
}

/* H'22C0D2. Screen H'14's press: the grid of patterns to pick from.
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
    REG8(0x00114D4CUL) = 0x03;
    if (module_busy() != 0) return;

    if (value == 0x0017) { module_page_back(); return; }
    if (value == 0x0018) { module_page_on();   return; }

    if (value == 0x0055) {
        module_buffers_clear();
        REG8(0x00114D3CUL) = 0x01;
        REG8(0x00114D5BUL) = 0x00;
        REG8(0x0011A129UL + module_slot12()) = 0x00;
        REG8(0x00114D49UL) = 0x00;
        REG8(0x00114D56UL) = 0x01;
        REG8(0x00114D4CUL) = 0x02;
        screen_switch(0x13, 0x01, 0x00);
        return;
    }

    if (value == 0x001A) {
        module_buffers_clear();
        REG8(0x00114D56UL) = 0x01;
        REG8(0x00114D4CUL) = 0x01;
        screen_switch(0x12, 0x01, 0x00);
        return;
    }

    if ((short)value < 0x0001) return;
    if ((short)value > 0x0009) return;

    {
        const u8 v = (u8)value;

        if (module_pick_past_end(v) != 0) return;
        if (REG16(0x00114D0AUL) & 0x4000) return;
        if (module_link_quiet() == 0) return;
        if (!(REG8(0x00114D0FUL) & 0x01)) return;
        if (REG8(0x00114D30UL) != 0) return;

        REG8(0x00114D53UL) = 0x00;
        stitch_reset_current();

        REG8(0x0011A12BUL + module_slot12()) =
            (u8)((u16)(u8)((u8)(REG8(0x00114D49UL) + v) - 0x01) / 0x1B);
        REG8(0x0011A126UL + module_slot12()) = (u8)(REG8(0x00114D49UL) + v);
        REG8(0x0011A126UL + module_slot12()) =
            (u8)(REG8(0x0011A126UL + module_slot12())
                 - (u8)((u16)REG8(0x0011A12BUL + module_slot12()) * 0x1B));

        REG16(0x0011AE14UL) = value;
        REG8(0x0011F2E4UL) = 0x00;
        REG16(0x0011F090UL) = 0x0000;
        REG8(0x00114D47UL) = 0x00;
        REG16(0x0011F2DAUL) = 0x0000;
        REG16(0x0011F2DCUL) = 0x0000;

        module_pattern_send();

        if (pattern_attr_bit3() != 0) {
            screen_switch(0x38, 0x01, 0x00);
            module_stitch_marks_clear();
            REG8(0x00114D4CUL) = 0x06;
            REG8(0x00114D3DUL) = 0x01;
            REG8(0x00114D51UL) = 0x01;
        } else {
            REG8(0x00114D27UL) = 0x01;
            screen_switch(0x23, 0x01, 0x00);
            REG8(0x00114D31UL) = 0x01;
            REG8(0x00114D30UL) = 0x03;
            REG8(0x00114D51UL) = 0x00;
        }
    }
}

/* H'22BE12. Screen H'13's press, which is screen H'14's over again with four
 * things changed:
 *
 *   - the state byte it leaves behind is H'02 rather than H'03;
 *   - the H'55 key is the one that wants the module answering, not the cell,
 *     so bit 0 of H'114D0F is tested there instead;
 *   - that key hands on the *other* kind, so H'114D5B and the slot's H'11A129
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
    REG8(0x00114D4CUL) = 0x02;
    if (module_busy() != 0) return;

    if (value == 0x0017) { module_page_back(); return; }
    if (value == 0x0018) { module_page_on();   return; }

    if (value == 0x0055) {
        if (!(REG8(0x00114D0FUL) & 0x01)) return;

        module_buffers_clear();
        REG8(0x00114D3CUL) = 0x01;
        REG8(0x00114D5BUL) = 0x01;
        REG8(0x0011A129UL + module_slot12()) = 0x01;
        REG8(0x00114D49UL) = 0x00;
        REG8(0x00114D56UL) = 0x01;
        REG8(0x00114D4CUL) = 0x03;
        screen_switch(0x14, 0x01, 0x00);
        return;
    }

    if (value == 0x001A) {
        module_buffers_clear();
        REG8(0x00114D4CUL) = 0x01;
        REG8(0x00114D56UL) = 0x01;
        screen_switch(0x12, 0x01, 0x00);
        return;
    }

    if ((short)value < 0x0001) return;
    if ((short)value > 0x0009) return;

    {
        const u8 v = (u8)value;

        if (module_pick_past_end(v) != 0) return;
        if (REG16(0x00114D0AUL) & 0x4000) return;
        if (module_link_quiet() == 0) return;
        if (REG8(0x00114D30UL) != 0) return;

        REG8(0x00114D53UL) = 0x00;
        stitch_reset_current();

        REG8(0x0011A12BUL + module_slot12()) =
            (u8)((u16)(u8)((u8)(REG8(0x00114D49UL) + v) - 0x01) / 0x1B);
        REG8(0x0011A126UL + module_slot12()) = (u8)(REG8(0x00114D49UL) + v);
        REG8(0x0011A126UL + module_slot12()) =
            (u8)(REG8(0x0011A126UL + module_slot12())
                 - (u8)((u16)REG8(0x0011A12BUL + module_slot12()) * 0x1B));

        REG16(0x0011AE14UL) = value;
        REG8(0x0011F2E4UL) = 0x00;
        REG16(0x0011F090UL) = 0x0000;
        REG8(0x00114D47UL) = 0x00;
        REG16(0x0011F2DAUL) = 0x0000;
        REG16(0x0011F2DCUL) = 0x0000;

        module_pattern_send();

        if (pattern_attr_bit3() != 0) {
            screen_switch(0x38, 0x01, 0x00);
            module_stitch_marks_clear();
            REG8(0x00114D4CUL) = 0x06;
            REG8(0x00114D3DUL) = 0x01;
            REG8(0x00114D51UL) = 0x01;
        } else {
            REG8(0x00114D27UL) = 0x01;
            screen_switch(0x23, 0x01, 0x00);
            REG8(0x00114D31UL) = 0x01;
            REG8(0x00114D30UL) = 0x03;
            REG8(0x00114D51UL) = 0x00;
        }
    }
}

/* H'22BC7C. Screen H'12's press: which of the two kinds of pattern to pick.
 *
 * Three boxes, and the third does nothing at all. The first two do the same
 * eight things in the same order and differ only in what they hand on: key
 * one leaves H'114D5B and the slot's H'11A129 at nought and goes to screen
 * H'13, key two puts one in both and goes to H'14 -- which is the pair of
 * picking screens the other way round from where they send each other.
 *
 * Both first ask the module to say what it is, and give up with a claim of
 * H'0B when it will not. Only the second also wants bit 0 of H'114D0F,
 * which is the module having answered how many patterns it holds. */
void module_kind_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return;

    message_show_held(index);
    REG8(0x00114D4CUL) = 0x01;
    if (module_busy() != 0) return;

    if (value == 0x0001) {
        if (module_identify() == 0) { (void)link_claim(0x0B); return; }

        REG8(0x00114D3CUL) = 0x01;
        REG8(0x00114D56UL) = 0x01;
        REG8(0x0011A348UL) = 0x00;
        REG8(0x0011F2E4UL) = 0x00;
        (void)link_claim(0x05);
        pattern_slot_begin();
        screen_switch(0x13, 0x01, 0x00);
        REG8(0x00114D5BUL) = 0x00;
        REG8(0x0011A129UL + module_slot12()) = 0x00;
        REG8(0x0011A12BUL + module_slot12()) = 0x00;
        REG8(0x00114D4CUL) = 0x02;
        return;
    }

    if (value == 0x0002) {
        if (module_identify() == 0) { (void)link_claim(0x0B); return; }
        if (!(REG8(0x00114D0FUL) & 0x01)) return;

        REG8(0x00114D3CUL) = 0x01;
        REG8(0x00114D56UL) = 0x01;
        REG8(0x0011A348UL) = 0x00;
        REG8(0x0011F2E4UL) = 0x00;
        (void)link_claim(0x05);
        pattern_slot_begin();
        screen_switch(0x14, 0x01, 0x00);
        REG8(0x00114D5BUL) = 0x01;
        REG8(0x0011A129UL + module_slot12()) = 0x01;
        REG8(0x0011A12BUL + module_slot12()) = 0x00;
        REG8(0x00114D4CUL) = 0x03;
        return;
    }
}

/* H'236852. The pedal seen for the first time: H'114D36 is H'EE while there
 * is nothing to notice and H'FF once it has been, so the pass only happens
 * on the edge. Bit 0 of H'FFFEC4 is the pedal itself. */
void module_pedal_pass(void)
{
    if (REG8(0x00114D36UL) == 0xEE) return;
    if (!(REG8(0x00FFFEC4UL) & 0x01)) return;

    REG8(0x00114D36UL) = 0xFF;
    module_wait_pass();
}

/* H'21A298. Screen H'11's press: the two digits typed on the number pad
 * taken as a pattern number.
 *
 * Only boxes nine and ten are live. Box ten's value H'1A goes back one
 * screen; box nine's H'19 looks the number up: the two digits at H'11AE0C
 * and H'11AE0D make a number, that indexes the word table H'11B0B8 points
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
 * Both keys are refused outright while bit 7 of H'114D7E is up. */
void goto_number_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0009, 0x000A, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0019) {
        short typed;
        u16 pattern;

        if (REG8(0x00114D7EUL) & 0x80) return;

        screen_stack_clear();

        typed = (short)(u16)((u16)((u16)0x000A * (u16)REG8(0x0011AE0CUL))
                             + (u16)REG8(0x0011AE0DUL));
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

        if (REG8(0x0011AE0DUL) == 0x04) {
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
        if (REG8(0x00114D7EUL) & 0x80) return;

        screen_stack_pop();
        screen_switch(0x10, 0x01, 0x00);
        return;
    }
}

/* H'230B8E. A number written centred in a box, in the font at H'119776.
 *
 * The plain sister of H'230BEC: no mark after it, centred rather than
 * right-aligned, and the other font. H'11F0D9 is cleared first so that a
 * shorter number cannot leave a digit of the last one behind it. Fourteen
 * places call this, which is more than call any other routine still without
 * a case. */
void module_number_centred(short n, u16 x0, u16 y0, u16 x1, u16 y1)
{
    REG8(0x0011F0D9UL) = 0x00;
    int_to_decimal(n, (char *)0x0011F0D4UL);
    text_draw((const char *)0x0011F0D4UL, x0, y0, x1, y1,
              0x0001, 0x02, (const u8 *)0x00119776UL);
}
