/* The artista 180 application, rebuilt in C: the screen bodies' helpers.

 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"
#include "app_keys.h"

/* ---- the screen bodies' helpers ---------------------------------------
 * H'21DD14's thirty-odd screen bodies are inline blocks behind a table of
 * seventy-nine entries at H'21DDB4, and they lean on a set of small drawing
 * helpers. These are the ones with the most callers.
 */

/* H'21342C. The box the sewing screen keeps its picture in: one bitmap into
 * frame A, and SIXTEEN instructions.
 *
 * V2's H'217756 is thirty-one: it fills the same rectangle black in frame B
 * first and then draws a different picture, H'349881, into frame A. V1 does
 * not touch frame B here. */
void sew_picture_box(void)
{
    bitmap_draw(0x006B, 0x0051, 0x00CD, 0x0097,
                (const u8 *)0x003AA3B8UL, LCD_FRAME_A);
}

/* H'20FFE2. The little needle-stop picture, one of two by bit 5 of
 * H'FFFEF6. The bit is rotated down to the bottom of the byte three times
 * rather than shifted, which comes to the same thing here. */
void needle_stop_picture(void)
{
    u8 k = (u8)(REG8(0x00FFFEF6UL) & 0x20);
    u8 i;

    for (i = 0; i < 3; i++) k = (u8)((u8)(k << 1) | (u8)(k >> 7));
    k = (u8)(k & 0x07);

    bitmap_draw(0x002C, 0x000B, 0x0030, 0x0019,
                (const u8 *)REG32(0x001113A6UL
                                  + (u32)(long)(short)(u16)((u16)k << 2)),
                LCD_FRAME_A);
}

/* H'216E3A. The number in H'FFFECD drawn top right, and only when it moves.
 * H'11AF78 remembers what was drawn; [fresh] forgets it. */
void speed_number_draw(u8 fresh)
{
    char buf[6];

    if (fresh != 0) REG16(0x0011AF78UL) = 0xFFFF;

    if ((u16)REG8(0x00FFFECDUL) != REG16(0x0011AF78UL)) {
        int_to_decimal((short)(u16)REG8(0x00FFFECDUL), buf);
        text_draw(buf, 0x00F3, 0x0087, 0x0100, 0x008D, 0x0002, 0x02,
                  (const u8 *)0x00115500UL);
        REG16(0x0011AF78UL) = (u16)REG8(0x00FFFECDUL);
    }
}

/* H'20FDA8. The eleven boxes of the stitch-width strip, from a table of
 * four words each at H'110D62, with the one H'FFFEEA names drawn from
 * H'34BD2D over the top.
 *
 * [fresh] redraws the lot; otherwise only a move repaints, and then only
 * the two boxes that changed. H'11AEEA remembers which was lit. */
void width_strip_draw(u8 fresh)
{
    const u32 tbl = 0x00110D62UL;
    short i;

    if (fresh != 0) {
        REG16(0x0011AEEAUL) = 0xFFFF;

        for (i = 0; i <= 0x000A; i++) {
            const u32 e = tbl + (u32)(long)(short)(u16)((u16)i << 3);

            draw_rect(REG16(e), REG16(e + 2), REG16(e + 4), REG16(e + 6),
                      LCD_FRAME_B, 0x00, 0x01);
        }
        {
            const u32 e = tbl + (u32)(long)(short)(u16)
                          ((u16)((u16)REG8(0x00FFFEEAUL)) << 3);

            bitmap_draw(REG16(e), REG16(e + 2), REG16(e + 4), REG16(e + 6),
                        (const u8 *)0x003A9A18UL, LCD_FRAME_B);
        }
        REG16(0x0011AEEAUL) = (u16)REG8(0x00FFFEEAUL);
    }

    if ((u16)REG8(0x00FFFEEAUL) != REG16(0x0011AEEAUL)) {
        {
            const u32 e = tbl + (u32)(long)(short)(u16)
                          ((u16)REG16(0x0011AEEAUL) << 3);

            draw_rect(REG16(e), REG16(e + 2), REG16(e + 4), REG16(e + 6),
                      LCD_FRAME_B, 0x00, 0x01);
        }
        {
            const u32 e = tbl + (u32)(long)(short)(u16)
                          ((u16)((u16)REG8(0x00FFFEEAUL)) << 3);

            bitmap_draw(REG16(e), REG16(e + 2), REG16(e + 4), REG16(e + 6),
                        (const u8 *)0x003A9A18UL, LCD_FRAME_B);
        }
        REG16(0x0011AEEAUL) = (u16)REG8(0x00FFFEEAUL);
    }
}

/* H'20FBA4. The two arrows beside a list, lit or dim by where the window
 * sits in it. H'11A663 remembers the back arrow's state and H'11A664 the
 * forward one, so each is only repainted when it changes; [fresh] sets both
 * flags and draws nothing, which leaves the next call to do the work.
 *
 * The end of the window is entry one's value plus [span], and the length of
 * the list is the first word the list points at. */
void list_arrows(u16 index, u16 span, u16 back_box, u16 fwd_box, u8 fresh)
{
    const u32 table = REG32(0x0011A672UL);
    const u32 entry = table + (u32)(long)(short)(u16)(0x12 * index);
    const short top = (short)REG16(REG32(entry + 0x0C));

    if (fresh != 0) {
        REG8(0x0011A664UL) = 0x01;
        REG8(0x0011A663UL) = 0x01;
        return;
    }

    {
        const u16 v = REG16(REG32(0x0011A672UL)
                            + (u32)(long)(short)(u16)(0x12 * index) + 0x08);

        if (v == 0x0001) {
            if (REG8(0x0011A663UL) != 0) {
                REG8(0x0011A663UL) = 0x00;
                hitbox_blit(back_box, LCD_FRAME_A, 0x003B053FUL);
            }
        } else if ((short)v > (short)0x0001) {
            if (REG8(0x0011A663UL) == 0) {
                REG8(0x0011A663UL) = 0x01;
                hitbox_blit(back_box, LCD_FRAME_A, 0x003B0503UL);
            }
        }
    }

    {
        const short end = (short)(REG16(REG32(0x0011A672UL) + 0x1A) + span);

        if (end > top) {
            if (REG8(0x0011A664UL) != 0) {
                REG8(0x0011A664UL) = 0x00;
                hitbox_blit(fwd_box, LCD_FRAME_A, 0x003B05B7UL);
            }
        } else {
            if (REG8(0x0011A664UL) == 0) {
                REG8(0x0011A664UL) = 0x01;
                hitbox_blit(fwd_box, LCD_FRAME_A, 0x003B057BUL);
            }
        }
    }
}

/* H'21CD8E. The pattern strip put back from the second store and its number
 * redrawn, and H'11588F asked for a repaint. */
void picker_strip_restore(void)
{
    region_copy(0x0030, 0x00A0, 0x00E7, 0x00C0, 0x00A0,
                0x000ED600UL, LCD_FRAME_A);
    dialog_number_draw(REG16(0x001158CEUL));
    REG8(0x0011588FUL) = 0x01;
}

/* H'217860. The demonstration screen: five pictures shown one after another,
 * a second each. H'11AF7C counts round them, and which set of five depends
 * on whether H'57FF80 says this is a H'B4 machine.
 *
 * [fresh] just puts the counter back to nought. A press of KEY_CLR leaves
 * for screen H'17 with the foot switch position cleared.
 *
 * Every picture comes out of the table: H'2178C2 and H'2178EA index it with
 * the counter whatever the counter is. V2's H'21C05C and H'21C0A8 take
 * picture nought out of the configuration block at H'11A666 instead, and
 * that pointer is not one in this build -- the decoder ran away on it, which
 * is why the two picture-nought cases hung. */
void demo_screen_step(u8 fresh)
{
    u16 code = 0;

    if (fresh != 0) { REG16(0x0011AF7CUL) = 0x0000; return; }

    /* H'21788E: a hit that is not KEY_CLR falls through to the picture
     * rather than returning, which V2's H'21C030 does not. */
    if (screen_leave_check(&code, 0x00) == 0x03 && code == KEY_CLR) {
        REG8(0x00FFFEC5UL) = 0x00;
        screen_switch(0x17, 0x01, 0x00);
        return;
    }

    if (REG8(0x0057FF80UL) == 0xB4) {
        image_load(REG32(0x001113CEUL
                         + (u32)(long)(short)(u16)
                           (REG16(0x0011AF7CUL) << 2)), LCD_SCRATCH);
    } else {
        image_load(REG32(0x001113BAUL
                         + (u32)(long)(short)(u16)
                           (REG16(0x0011AF7CUL) << 2)), LCD_SCRATCH);
    }

    region_copy(0x0000, 0x0000, 0x013F, 0x00EF, 0x0000,
                LCD_SCRATCH, LCD_FRAME_A);
    hold_start(0x03E8);
    REG16(0x0011AF7CUL) =
        (u16)((short)(u16)(REG16(0x0011AF7CUL) + 1) % (short)5);
}

/* H'219D2A and H'217DB6. Two settings screens of the same shape: one flash
 * byte, two boxes that are the yes and the no of it, and H'19 to save. The
 * first owns H'57B0F2 and the second H'57B0F3, and the second also drives
 * bit 6 of H'FFFEC1 from what it saved.
 *
 * The two boxes are H'4B and H'4C, not V2's H'42 and H'43, the touch range
 * ends at H'03 rather than H'04, and there is no H'1A box to leave without
 * saving. Neither screen touches the screen stack: V2 pushes on the way in
 * and pops on both ways out.
 *
 * The working copy lives in RAM -- H'11AFCE and H'11AF7E -- and is what the
 * single-byte flash write is given the address of. */
u8 setting_toggle_C6(u8 fresh)
{
    u16 value = 0, index = 0;

    if (fresh != 0) {
        REG8(0x0011AFCEUL) = REG8(0x0057B0F2UL);
        if (REG8(0x0011AFCEUL) != 0) hitbox_set_state(0x0001, 0x0001, 0x01, 0);
        else                         hitbox_set_state(0x0002, 0x0002, 0x01, 0);
    }

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return 0x00;

    if (value == 0x004B) {
        if (REG8(0x0011AFCEUL) == 0) {
            hitbox_set_state(0x0002, 0x0002, 0x00, 0);
            hitbox_set_state(0x0001, 0x0001, 0x01, 0);
            REG8(0x0011AFCEUL) = 0x01;
        }
        return 0x00;
    }

    if (value == 0x004C) {
        if (REG8(0x0011AFCEUL) != 0) {
            hitbox_set_state(0x0001, 0x0001, 0x00, 0);
            hitbox_set_state(0x0002, 0x0002, 0x01, 0);
            REG8(0x0011AFCEUL) = 0x00;
        }
        return 0x00;
    }

    if (value == 0x0019) {
        message_show_held(index);
        REG8(0x00110D05UL) |= 0x20;
        rom_flash_write((const void *)0x0011AFCEUL, 0x0057B0F2UL, 1);
        REG8(0x00110D05UL) &= (u8)~0x20;
        screen_switch(0x27, 0x01, 0x00);
    }
    return 0x00;
}

u8 setting_toggle_C7(u8 fresh)
{
    u16 value = 0, index = 0;

    if (fresh != 0) {
        hitbox_set_state(0x0001, 0x0002, 0x00, 0);
        if (REG8(0x0057B0F3UL) != 0) hitbox_set_state(0x0001, 0x0001, 0x01, 0);
        else                         hitbox_set_state(0x0002, 0x0002, 0x01, 0);
        REG8(0x0011AF7EUL) = REG8(0x0057B0F3UL);
    }

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return 0x00;

    if (value == 0x004B) {
        if (REG8(0x0011AF7EUL) == 0) {
            hitbox_set_state(0x0001, 0x0001, 0x01, 0);
            hitbox_set_state(0x0002, 0x0002, 0x00, 0);
            REG8(0x0011AF7EUL) = 0x01;
        }
        return 0x00;
    }

    if (value == 0x004C) {
        if (REG8(0x0011AF7EUL) != 0) {
            hitbox_set_state(0x0001, 0x0001, 0x00, 0);
            hitbox_set_state(0x0002, 0x0002, 0x01, 0);
            REG8(0x0011AF7EUL) = 0x00;
        }
        return 0x00;
    }

    if (value == 0x0019) {
        message_show_held(index);
        REG8(0x00110D05UL) |= 0x20;
        rom_flash_write((const void *)0x0011AF7EUL, 0x0057B0F3UL, 1);
        REG8(0x00110D05UL) &= (u8)~0x20;
        if (REG8(0x0057B0F3UL) != 0) REG8(0x00FFFEC1UL) |= 0x40;
        else                         REG8(0x00FFFEC1UL) &= (u8)~0x40;
        screen_switch(0x27, 0x01, 0x00);
    }
    return 0x00;
}

/* H'21D5A6. Where the page holding position H'11A6D2 starts. The first
 * fifteen are all one page; after that the pages are five long, and the
 * answer is the page's own start counted back from the walk. */
u16 list_page_start(void)
{
    const short at = (short)(REG16(0x0011A6D2UL) + 1);
    short e;

    if (at <= 0x000F) return 0x0001;

    for (e = 0x0010; ; e += 0x0005) {
        if (e == at) return (u16)(e - 10);
        if (e > at)  return (u16)(e - 15);
    }
}

/* H'217478. A screen with one way out of it: key H'77 for screen H'17, with
 * the foot switch position cleared on the way. */
u8 screen_only_77(void)
{
    u16 code = 0;

    if (screen_leave_check(&code, 0x00) == 0x03) {
        if (code == KEY_CLR) {
            REG8(0x00FFFEC5UL) = 0x00;
            screen_switch(0x17, 0x01, 0x00);
        }
    }
    return 0x00;
}

/* H'217170. The byte in H'FFFED8 drawn as a number, right-aligned in a box
 * halfway down the screen. */
void needle_number_draw(void)
{
    /* the ROM gives this two bytes of stack, which is one short of what
     * three digits need; the field never holds three */
    char buf[4];

    int_to_decimal((short)(u16)REG8(0x00FFFED8UL), buf);
    text_draw(buf, 0x0057, 0x00B5, 0x0064, 0x00BE, 0x0001, 0x00,
              (const u8 *)0x00114E04UL);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Two arguments, and they are independent. Nothing in the C calls it: the
 * screen dispatcher routes to no such handler and no table holds its
 * address. And V1 has no routine it could be: every one of the
 * fifty-five routines in V1's image that calls touch_hit (H'20DD0C) is now
 * claimed by a routine of this port's that has cases, so there is no V1
 * screen left for this one to be.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'21C68E and H'22A0D0. Two more of the yes-and-no screens, but these do
 * not save anything: box one and box two set a RAM byte and go straight back
 * to the slot-four screen. The second sets H'11A662 as well, and sets it on
 * both answers rather than only on the yes.
 *
 * Neither hands anything back. Both end POP.L ER6 / RTS, so whatever the
 * caller had in ER6 comes out in R6L, and both callers throw it away. They
 * are void here and their cases no longer compare a result. (The V3 build
 * has them returning u8 and its cases pass, but only because the byte the
 * boot happens to leave in ER6 is nought there and H'35 here.) */
void choice_screen_17A(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0001) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        REG8(0x00119E8AUL) = 0x01;
        screen_from_slot(0x04);
        REG8(0x00115892UL) = 0x01;
    } else if (value == 0x0002) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        REG8(0x00119E8AUL) = 0x00;
        screen_from_slot(0x04);
        REG8(0x00115892UL) = 0x01;
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Two arguments, and they are independent. Nothing in the C calls it: the
 * screen dispatcher routes to no such handler and no table holds its
 * address. And V1 has no routine it could be: every one of the
 * fifty-five routines in V1's image that calls touch_hit (H'20DD0C) is now
 * claimed by a routine of this port's that has cases, so there is no V1
 * screen left for this one to be.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
void choice_screen_1E3(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0001) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        REG8(0x00119EEFUL) = 0x01;
        REG8(0x0011A662UL) = 0x01;
        screen_from_slot(0x04);
        REG8(0x00115892UL) = 0x01;
    } else if (value == 0x0002) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        REG8(0x00119EEFUL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
        screen_from_slot(0x04);
        REG8(0x00115892UL) = 0x01;
    }
}

/* H'22F30A, H'213F94 and H'217DB6. Three menu screens of the same shape: a
 * press is read, the message it carries is held, and what the box stands for
 * says where to go. None of them does anything else.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Two arguments, and they are independent. Nothing in the C calls it: the
 * screen dispatcher routes to no such handler and no table holds its
 * address. And V1 has no routine it could be: every one of the
 * fifty-five routines in V1's image that calls touch_hit (H'20DD0C) is now
 * claimed by a routine of this port's that has cases, so there is no V1
 * screen left for this one to be.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'22F30A. The two ways into the embroidery panel, one with the module's
 * own set-up run and one without. */
void menu_embroidery(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0001) {
        REG8(0x00110CC2UL) = 0x07;
        REG8(0x0011F102UL) = 0x01;
        REG8(0x0011F330UL) = 0x07;
        REG8(0x0011F331UL) = 0x07;
        screen_switch(0x37, 0x01, 0x00);
        /* V1 has no screen stack: screen_stack_pop was V2's. */
    } else if (value == 0x0002) {
        REG8(0x00110CC2UL) = 0x07;
        REG8(0x0011F102UL) = 0x01;
        REG8(0x0011F330UL) = 0x00;
        REG8(0x0011F331UL) = 0x00;
        screen_switch(0x37, 0x01, 0x00);
        /* V1 has no screen stack: screen_stack_pop was V2's. */
    }
}

/* H'213F94. Three categories of pattern: whichever is pressed, the screen
 * moves to H'03 and H'11A6C0 is set to the first item of that category in
 * the list H'11A650 points at. */
void menu_category(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return;

    message_show_held(index);
    screen_switch(0x03, 0x01, 0x00);

    /* H'213FEE, H'214012 and H'214036 push H'11, H'12 and H'13: the three
     * categories are one lower than V2's, the same shift screen_request's
     * two menu keys carry. The port had H'12, H'13 and H'14.
     *
     * NO CASE PINS THIS, and one cannot: the screen_switch above rebuilds
     * H'11A650 for the screen it goes to, so a case cannot choose the list
     * the search runs over, and for the list the screen really has all
     * three numbers give the same answer. The evidence is the three
     * instructions. */
    if (value == 0x0001)
        REG16(0x0011A6C0UL) = first_item_of_category(0x11, REG32(0x0011A650UL));
    else if (value == 0x0002)
        REG16(0x0011A6C0UL) = first_item_of_category(0x12, REG32(0x0011A650UL));
    else if (value == 0x0003)
        REG16(0x0011A6C0UL) = first_item_of_category(0x13, REG32(0x0011A650UL));
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Two arguments, and they are independent. Nothing in the C calls it: the
 * screen dispatcher routes to no such handler and no table holds its
 * address. And V1 has no routine it could be: every one of the
 * fifty-five routines in V1's image that calls touch_hit (H'20DD0C) is now
 * claimed by a routine of this port's that has cases, so there is no V1
 * screen left for this one to be.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Four ways out: three screens by number and H'1A to come back off the
 * stack to H'27.
 *
 * Nothing in this build calls it, and its first box goes to screen H'4B --
 * a screen V1 has not got. V1's screen_switch is called with sixty-four
 * different screen numbers across the image and H'4B is not one of them;
 * the dispatch stops at H'42. Its seven cases named H'217DB6, which shared
 * the address with setting_toggle_C7 and is that routine: the original
 * there lays a two-box toggle out from H'57B0F3 before its hit test. The
 * cases are dropped. */
void menu_four_ways(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0004, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0001)      screen_switch(0x4B, 0x01, 0x00);
    else if (value == 0x0002) screen_switch(0x00, 0x01, 0x00);
    else if (value == 0x0003) screen_switch(0x31, 0x01, 0x00);
    else if (value == 0x001A) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        screen_switch(0x27, 0x01, 0x00);
    }
}

/* H'21415E, H'214054 and H'213CAC. Three more menu screens. The first two
 * take the operator to a list of one category; the third is the same again
 * with six categories and answers H'01 rather than H'00.
 *
 * H'21415E is the odd one: its second and third boxes are refused with
 * message H'0A while H'115891 says the machine is mid-something, and its
 * first box goes to a different screen from the other two. */
u8 menu_three_lists(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return 0x00;

    message_show_held(index);

    if (value == 0x0001) {
        screen_switch(0x02, 0x01, 0x00);
        REG16(0x0011A6C0UL) = first_item_of_category(0x0E, 0x00119E48UL);
        return 0x00;
    }
    /* H'2141CE. Neither box asks whether the machine is sewing; V2 shows
     * message H'0A and refuses when H'115891 is up. */
    if (value == 0x0002) {
        screen_switch(0x33, 0x01, 0x00);
        REG16(0x0011A6C0UL) = 0x0001;
        return 0x00;
    }
    if (value == 0x0003) {
        screen_switch(0x35, 0x01, 0x00);
        REG16(0x0011A6C0UL) = 0x0001;
    }
    return 0x00;
}

u8 menu_five_categories(void)
{
    u16 value = 0, index = 0;
    u8 wanted;

    if (touch_hit(0x0001, 0x0005, &value, &index) != 0x03) return 0x00;

    message_show_held(index);
    screen_switch(0x03, 0x01, 0x00);

    /* H'214078. One lower than V2's, as everywhere else. */
    if      (value == 0x0001) wanted = 0x11;
    else if (value == 0x0002) wanted = 0x12;
    else if (value == 0x0003) wanted = 0x13;
    else if (value == 0x0004) wanted = 0x14;
    else if (value == 0x0005) wanted = 0x15;
    else                      return 0x00;

    REG16(0x0011A6C0UL) = first_item_of_category(wanted, REG32(0x0011A650UL));
    return 0x00;
}

u8 menu_six_categories(void)
{
    u16 value = 0, index = 0;
    u8 wanted;

    if (touch_hit(0x0001, 0x0006, &value, &index) != 0x03) return 0x00;

    message_show_held(index);
    screen_switch(0x02, 0x01, 0x00);

    /* H'213D04. The six categories are one lower than V2's, as everywhere
     * else the two builds number them. */
    if      (value == 0x0001) wanted = 0x04;
    else if (value == 0x0002) wanted = 0x06;
    else if (value == 0x0003) wanted = 0x07;
    else if (value == 0x0004) wanted = 0x09;
    else if (value == 0x0005) wanted = 0x0A;
    else if (value == 0x0006) wanted = 0x0C;
    else                      return 0x00;

    REG16(0x0011A6C0UL) = first_item_of_category(wanted, 0x00119E48UL);
    return 0x01;
}

/* H'215B14. Twelve boxes, of which two are ways out and the rest a choice.
 *
 * The chosen box is remembered in H'1158AA so that the next press can put
 * the old one back to state 0 before lighting the new one, and the choice
 * itself is written to H'11A6B7 as the value plus H'9C.
 *
 * Box H'19 does nothing at all when nothing is chosen yet: the whole body,
 * message included, sits inside the test on H'1158AA.
 *
 * Neither exit asks whether the machine is running: H'215B60 and H'215B8C
 * go straight from the message to the switch, where V2's H'219F3C and
 * H'219F78 both test bit 7 of H'114D7E and give up. The second exit goes to
 * screen H'0E, not V2's H'0F, and does not pop the screen stack. */
u8 menu_twelve_choice(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x000C, &value, &index) != 0x03) return 0x00;

    if (value == 0x0019) {
        if (REG16(0x001158AAUL) != 0xFFFF) {
            message_show_held(index);
            screen_switch(0x11, 0x02, 0x00);
            REG16(0x001158AAUL) = 0xFFFF;
        }
        return 0x00;
    }

    if (value == 0x001A) {
        message_show_held(index);
        screen_switch(0x0E, 0x01, 0x00);
        REG16(0x001158AAUL) = 0xFFFF;
        return 0x00;
    }

    if (index != REG16(0x001158AAUL)) {
        const u16 held = REG16(0x001158AAUL);

        if (held != 0xFFFF) hitbox_set_state(held, held, 0x00, 0);
        hitbox_set_state(index, index, 0x01, 0);
        REG16(0x001158AAUL) = index;
        REG8(0x0011A6B7UL) = (u8)((u8)value + 0x9C);
    }
    return 0x00;
}

/* H'217670. The display test: three full-screen fills, one press apart.
 *
 * H'11AF7B counts them. Arriving with the count at 0 paints the screen in
 * colour 3 and puts the count at 1, and each press of the single box paints
 * the next colour. After the third the count goes back to 0, the panel code
 * at H'FFFEC5 is cleared and the screen leaves for H'17.
 *
 * The fills go straight into the visible buffer, not the back one -- there
 * is nothing here for the flip to bring over. */
u8 display_test(void)
{
    u16 value = 0, index = 0;

    if (REG8(0x0011AF7BUL) == 0x00) {
        draw_rect(0x0000, 0x0000, 0x013F, 0x00EF, LCD_FRAME_A, 0x03, 0x01);
        REG8(0x0011AF7BUL) = 0x01;
    }

    if (touch_hit(0x0001, 0x0001, &value, &index) != 0x03) return 0x00;
    if (value != 0x0001) return 0x00;

    if (REG8(0x0011AF7BUL) == 0x01) {
        draw_rect(0x0000, 0x0000, 0x013F, 0x00EF, LCD_FRAME_A, 0x00, 0x01);
        REG8(0x0011AF7BUL) = 0x02;
        hold_start(0x0064);
        return 0x00;
    }
    if (REG8(0x0011AF7BUL) == 0x02) {
        draw_rect(0x0000, 0x0000, 0x013F, 0x00EF, LCD_FRAME_A, 0x02, 0x01);
        REG8(0x0011AF7BUL) = 0x03;
        hold_start(0x0064);
        return 0x00;
    }
    if (REG8(0x0011AF7BUL) == 0x03) {
        REG8(0x0011AF7BUL) = 0x00;
        hold_start(0x0064);
        REG8(0xFFFEC5UL) = 0x00;
        screen_switch(0x17, 0x01, 0x00);
    }
    return 0x00;
}

/* H'21D042. The trim screen: two arrows that walk the byte at H'FFFEDF and
 * a box that writes it back to the settings block in flash with the
 * flash-busy bit up around it, then leaves for screen H'27.
 *
 * THREE boxes, not four, and its values are H'53, H'54 and H'19 -- the port
 * had H'4E, H'4F, H'19 and H'1A, so the two arrows were five too low and
 * the fourth box does not exist: V1 has no cancel. Its address was
 * H'2229E2, which is a routine that writes H'11B7BA and takes an argument.
 *
 * The two arrows ALWAYS write the byte: the step is taken and then clamped,
 * at nought going down and at H'FF going up, where the port tested the byte
 * first and wrote nothing at the end of the range. And the flash box does
 * not pop the screen stack.
 *
 * The H'02 return from the hit test -- a release -- is what puts the two
 * arrow boxes back to normal, and it is the only thing that does. */
u8 trim_screen(void)
{
    u16 value = 0, index = 0;
    const u8 hit = touch_hit(0x0001, 0x0003, &value, &index);
    short trim;

    if (hit != 0x03) {
        if (hit == 0x02) {
            if (hitbox_kind(0x0001) == 0x01) {
                hitbox_set_state(0x0001, 0x0001, 0x00, 0);
            }
            if (hitbox_kind(0x0002) == 0x01) {
                hitbox_set_state(0x0002, 0x0002, 0x00, 0);
            }
        }
        return 0x00;
    }

    trim = (short)(u16)INPUT_TRIM;

    if (value == 0x0053) {
        if (hitbox_kind(0x0001) != 0x01) {
            hitbox_set_state(0x0001, 0x0001, 0x01, 0);
        }
        trim--;
        INPUT_TRIM = (u8)(trim >= 0 ? (u8)trim : 0x00);
        hold_start(0x0032);
        return 0x00;
    }

    if (value == 0x0054) {
        if (hitbox_kind(0x0002) != 0x01) {
            hitbox_set_state(0x0002, 0x0002, 0x01, 0);
        }
        trim++;
        INPUT_TRIM = (u8)(trim < 0x00FF ? (u8)trim : 0xFF);
        hold_start(0x0032);
        return 0x00;
    }

    if (value == 0x0019) {
        message_show_held(index);
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0xFFFEDFUL, 0x57FF92UL, 1);
        FLASH_BUSY &= (u8)~0x20;
        screen_switch(0x27, 0x01, 0x00);
        return 0x00;
    }

    return 0x00;
}

/* H'217284. The pedal test: the reading and two lamps, redrawn only when
 * something has changed.
 *
 * H'FFFECE is the scaled pedal reading and H'1158AC the copy of it that is
 * already on the screen; bits 2 and 3 of H'FFFEC4 are the two switches and
 * H'1158AE and H'1158B0 their copies, kept as the masked byte widened to a
 * word rather than as a flag. A switch made is a black rectangle and a
 * switch broken a white one, both drawn into the back buffer.
 *
 * All three copies go to H'FFFF on the way out, so that the screen draws
 * itself in full the next time it is entered.
 *
 * The digits go into a six-byte local -- exactly enough for five and the
 * terminator, which is what a word taken as a signed number needs. */
u8 pedal_test_screen(void)
{
    char text[6];
    u16 to = 0;
    const u16 reading = REG16(0x00FFFECEUL);

    if (REG16(0x001158ACUL) != reading) {
        int_to_decimal((short)reading, text);
        text_draw(text, 0x0082, 0x00CB, 0x00CD, 0x00D5, 0x0001, 0x02,
                  (const u8 *)0x00114E04UL);
        REG16(0x001158ACUL) = REG16(0x00FFFECEUL);
    }

    if ((u16)(REG8(0x00FFFEC4UL) & 0x04) != REG16(0x001158AEUL)) {
        draw_rect(0x0083, 0x00A7, 0x0094, 0x00B0, LCD_FRAME_B,
                  (u8)((REG8(0x00FFFEC4UL) & 0x04) ? 0x00 : 0x03), 0x01);
        REG16(0x001158AEUL) = (u16)(REG8(0x00FFFEC4UL) & 0x04);
    }

    if ((u16)(REG8(0x00FFFEC4UL) & 0x08) != REG16(0x001158B0UL)) {
        draw_rect(0x00C6, 0x00A7, 0x00CE, 0x00B0, LCD_FRAME_B,
                  (u8)((REG8(0x00FFFEC4UL) & 0x08) ? 0x00 : 0x03), 0x01);
        REG16(0x001158B0UL) = (u16)(REG8(0x00FFFEC4UL) & 0x08);
    }

    if (screen_leave_check(&to, 0x00) != 0x03) return 0x00;
    if (to != KEY_CLR) return 0x00;

    REG16(0x001158ACUL) = 0xFFFF;
    REG16(0x001158AEUL) = 0xFFFF;
    REG16(0x001158B0UL) = 0xFFFF;
    REG8(0xFFFEC5UL) = 0x00;
    screen_switch(0x17, 0x01, 0x00);
    return 0x00;
}

/* H'2174B8. Which machine this is: box 1 says H'AA and box 2 says H'B4, the
 * two values the configuration byte at H'57FF80 takes.
 *
 * Pressing a box only moves the light and the pending value in H'11AF7A;
 * nothing is written until the screen is left for H'77, and then only if
 * the pending value differs from what is in flash. H'1158B2 is the "come
 * back and re-light" flag, set on the way out and acted on the next time
 * the screen is entered -- which is what puts the light back on the box
 * flash actually holds.
 *
 * The message number handed to H'20E4D8 on the way out is the second local,
 * and on that path nothing has written it: it is the box index the hit test
 * below leaves there, from whichever pass last went that way. That is in
 * the original and is reproduced, so the local is deliberately left
 * uninitialised here too. */
u8 variant_screen(void)
{
    u16 value = 0;
    u16 index;      /* read before it is written -- see above */

    if (REG8(0x001158B2UL) != 0) {
        hitbox_set_state(0x0001, 0x0001, 0x00, 0);
        hitbox_set_state(0x0002, 0x0002, 0x00, 0);
        REG8(0x0011AF7AUL) = CONFIG_BLOCK;
        if (REG8(0x0011AF7AUL) == 0xAA) {
            hitbox_set_state(0x0001, 0x0001, 0x01, 0);
        } else {
            hitbox_set_state(0x0002, 0x0002, 0x01, 0);
        }
        REG8(0x001158B2UL) = 0x00;
        return 0x00;
    }

    /* H'21753E. The write is NOT conditional: H'217558 goes straight from
     * the H'7C test to the BSET and the flash write. V2 asks whether the
     * pending value differs from flash first and draws the picture box and
     * saves the settings when it does, and the port had all three. */
    if (screen_leave_check(&value, 0x00) == 0x03 && value == KEY_CLR) {
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x0011AF7AUL, 0x0057FF80UL, 1);
        FLASH_BUSY &= (u8)~0x20;
        REG8(0x001158B2UL) = 0x01;
        message_show_held(index);
        REG8(0xFFFEC5UL) = 0x00;
        screen_switch(0x17, 0x01, 0x00);
        return 0x00;
    }

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return 0x00;

    if (value == 0x0001) {
        hitbox_set_state(0x0001, 0x0001, 0x01, 0);
        hitbox_set_state(0x0002, 0x0002, 0x00, 0);
        REG8(0x0011AF7AUL) = 0xAA;
        return 0x00;
    }
    if (value == 0x0002) {
        hitbox_set_state(0x0002, 0x0002, 0x01, 0);
        hitbox_set_state(0x0001, 0x0001, 0x00, 0);
        REG8(0x0011AF7AUL) = 0xB4;
    }
    return 0x00;
}

/* H'21CDE4. Calibrating the touch panel: two crosses, and the straight line
 * through them.
 *
 * Entering the screen with H'1158BE set puts the calibration back to unity,
 * so that the two readings taken here are raw panel counts rather than
 * counts already run through the old line. Box H'50 takes the first cross
 * and box H'51 the second, each once -- H'11AFD8 and H'11AFD9 say which
 * have been taken -- and each beeps.
 *
 * With both in hand the line is worked out and written to flash. The span
 * between the crosses is H'FD across and H'A2 down, and the first cross
 * sits at 31.5 across and 41.5 down -- the half pixel putting it on a pixel
 * centre. V2's crosses are 40.5 and 40.5 and its span H'F0 by H'A0.
 *
 * Afterwards the screen goes to H'17, always: V2 pops the stack first and
 * chooses between H'4A and H'17 on bit 7 of H'FFFEC4. And neither cross
 * beeps here. */
u8 touch_cal_screen(void)
{
    u16 value = 0, index = 0;

    if (REG8(0x001158BEUL) != 0) {
        TOUCH_CAL_X_SCALE  = f2u(1.0f);
        TOUCH_CAL_Y_SCALE  = f2u(1.0f);
        TOUCH_CAL_X_OFFSET = 0;
        TOUCH_CAL_Y_OFFSET = 0;
        REG8(0x001158BEUL) = 0x00;
    }

    if (REG8(0x0011AFD8UL) != 0 && REG8(0x0011AFD9UL) != 0) {
        float scale;

        scale = 253.0f / (float)(long)(short)(u16)
                    (REG16(0x0011AFD4UL) - REG16(0x0011AFD0UL));
        TOUCH_CAL_X_SCALE = f2u(scale);

        scale = 162.0f / (float)(long)(short)(u16)
                    (REG16(0x0011AFD6UL) - REG16(0x0011AFD2UL));
        TOUCH_CAL_Y_SCALE = f2u(scale);

        TOUCH_CAL_X_OFFSET = f2u(31.5f -
            (float)(long)(short)REG16(0x0011AFD0UL) * u2f(TOUCH_CAL_X_SCALE));
        TOUCH_CAL_Y_OFFSET = f2u(41.5f -
            (float)(long)(short)REG16(0x0011AFD2UL) * u2f(TOUCH_CAL_Y_SCALE));

        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x00119E30UL, 0x0057FFA0UL, 4);
        rom_flash_write((const void *)0x00119E34UL, 0x0057FFA4UL, 4);
        rom_flash_write((const void *)0x00119E38UL, 0x0057FFA8UL, 4);
        rom_flash_write((const void *)0x00119E3CUL, 0x0057FFACUL, 4);
        FLASH_BUSY &= (u8)~0x20;

        REG8(0x0011AFD8UL) = 0x00;
        REG8(0x0011AFD9UL) = 0x00;
        REG8(0x001158BEUL) = 0x01;
        REG8(0xFFFEC5UL) = 0x00;
        screen_switch(0x17, 0x01, 0x00);
        return 0x00;
    }

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return 0x00;

    /* H'21CFCE. Boxes H'55 and H'56, where V2's are H'50 and H'51 -- the
     * same five the panel codes have moved by -- and neither beeps. */
    if (value == 0x0055) {
        if (REG8(0x0011AFD8UL) == 0) {
            REG16(0x0011AFD0UL) = REG16(0x0011A6BAUL);
            REG16(0x0011AFD2UL) = REG16(0x0011A6BCUL);
            REG8(0x0011AFD8UL) = 0x01;
        }
        return 0x00;
    }
    if (value == 0x0056) {
        if (REG8(0x0011AFD9UL) == 0) {
            REG16(0x0011AFD4UL) = REG16(0x0011A6BAUL);
            REG16(0x0011AFD6UL) = REG16(0x0011A6BCUL);
            REG8(0x0011AFD9UL) = 0x01;
        }
    }
    return 0x00;
}

static void max_speed_draw(u16 v)
{
    char text[6];

    int_to_decimal((short)v, text);
    text_draw(text, 0x00A6, 0x0056, 0x00E7, 0x0060, 0x0001, 0x02,
              (const u8 *)0x00114E04UL);
}

u8 max_speed_screen(u8 first_pass)
{
    u16 value = 0, index = 0;

    /* H'218220. No screen_stack_push, and no pop on the way out either.
     * The two arrows step by ONE -- H'2182CA is DEC.W #1 and H'218338
     * INC.W #1 -- where V2 steps by ten and refuses below H'6E; V1's floor
     * is nought and its ceiling is SPEED_CEILING as it stands. The reset
     * box is H'03, not H'7F, and there is no H'1A box. The touch range is
     * H'01 to H'04. */
    if (first_pass != 0) {
        REG16(0x0011AF92UL) = SETTING_LIMIT;
        max_speed_draw(REG16(0x0011AF92UL));
    }

    if (touch_hit(0x0001, 0x0004, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (value == 0x0015) {
        const u16 now = REG16(0x0011AF92UL);

        if (now != 0) {
            REG16(0x0011AF92UL) = (u16)(now - 1);
            max_speed_draw((u16)(now - 1));
        }
        return 0x00;
    }

    if (value == 0x0016) {
        const u16 now = REG16(0x0011AF92UL);

        if (now < SPEED_CEILING) {
            REG16(0x0011AF92UL) = (u16)(now + 1);
            max_speed_draw((u16)(now + 1));
        }
        return 0x00;
    }

    if (value == 0x0003) {
        REG16(0x0011AF92UL) = SPEED_CEILING;
        max_speed_draw(REG16(0x0011AF92UL));
        return 0x00;
    }

    if (value == 0x0019) {
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x0011AF92UL, 0x0057FF94UL, 2);
        FLASH_BUSY &= (u8)~0x20;
        screen_switch(0x27, 0x01, 0x00);
    }

    return 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Two arguments, and they are independent. Nothing in the C calls it: the
 * screen dispatcher routes to no such handler and no table holds its
 * address. And V1 has no routine it could be: every one of the
 * fifty-five routines in V1's image that calls touch_hit (H'20DD0C) is now
 * claimed by a routine of this port's that has cases, so there is no V1
 * screen left for this one to be.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'22F3BE. The two boxes on the module's own menu.
 *
 * Box one always goes the same way: the machine is put in state H'07, H'3E
 * goes into H'110CA8, the screen changes to H'37 and the pattern is marked
 * ready.
 *
 * Box two is decided by H'11F331, what the module last said it was doing,
 * which is also copied into H'110CC2 on the way past. H'08 and H'09 are the
 * two hoop screens; H'02 and H'03 are a pattern being sewn, which takes the
 * waiting slot and puts two bytes into its second record; anything else is a
 * machine that has lost its place, so the buffers are cleared and the screen
 * goes back to H'12.
 *
 * V3's H'22865E is more than twice the size. It has a whole arm for H'07 --
 * a pattern in hand, with H'110CDD saying whether it came back H'08, H'04 or
 * something else -- it takes H'04 as a sewing state as well as H'02 and
 * H'03, it raises H'110CB8 when H'110CDD is H'0F, and after the sewing arm
 * it sends the module two messages and waits for the link to go quiet after
 * each. None of that is here. This build only picks a screen.
 */
void module_menu_screen(void)
{
    u16 value = 0, index = 0;
    u8  kind;

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return;
    message_show_held(index);

    if (value == 0x0001) {
        REG8(0x00110CC2UL) = 0x07;
        REG8(0x00110CA8UL) = 0x3E;
        screen_switch(0x37, 0x01, 0x00);
        pattern_mark_ready();
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        return;
    }

    if (value != 0x0002) return;

    kind = REG8(0x0011F331UL);
    REG8(0x00110CC2UL) = kind;

    if (kind == 0x08) {
        screen_switch(0x15, 0x01, 0x00);
        REG8(0x00115890UL) = 0x01;
    } else if (kind == 0x09) {
        screen_switch(0x16, 0x01, 0x00);
        REG8(0x00115890UL) = 0x01;
    } else if (kind >= 0x02 && kind <= 0x03) {
        pattern_slot_begin();
        REG8(PAT_B(0x03)) = REG8(0x00110CD1UL);
        REG8(PAT_B(0x05)) = (u8)(REG8(0x00110CC0UL) / 0x1B);

        if (REG8(0x00110CC2UL) == 0x03) screen_switch(0x14, 0x01, 0x00);
        else                            screen_switch(0x13, 0x01, 0x00);

        REG8(0x00110CB2UL) = 0x01;
        if (REG8(0x00110CCCUL) == 0) REG8(0x00110CDFUL) = 0x01;
    } else {
        module_buffers_clear();
        REG8(0x00110CC2UL) = 0x01;
        REG8(0x00110CCCUL) = 0x01;
        screen_switch(0x12, 0x01, 0x00);
    }

    /* V1 has no screen stack: screen_stack_pop was V2's. */
}

static u32 status_foot_record(u32 base)
{
    return REG32(base + (u32)(long)(short)(u16)
                     ((u16)(STATUS_FOOT + 0xFF80) << 3));
}

static void status_mark_clear(void)
{
    draw_rect(0x0032, 0x001E, 0x0046, 0x0025, LCD_FRAME_A, 0x00, 0x01);
}

void status_bar_refresh(u8 redraw_all)
{
    char text[6];

    if (redraw_all != 0) {
        /* H'210A18. Five, not six. V2 writes H'11B0F0 between H'11AF1A and
         * H'11AF1C and the port put that store on H'11AF1A as well, which
         * is the self-assignment signature halftrans.py looks for. */
        REG16(0x0011AF18UL) = 0xFFFF;
        REG16(0x0011AF16UL) = 0xFFFF;
        REG16(0x0011AF1AUL) = 0xFFFF;
        REG16(0x0011AF1CUL) = 0xFFFF;
        REG16(0x0011AF1EUL) = 0xFFFF;
    }

    if (STATUS_FOOT != REG16(0x0011AF18UL) ||
        STATUS_E2_2 != REG16(0x0011AF16UL) ||
        STATUS_FA_4 != REG16(0x0011AF1CUL) ||
        STATUS_FA_3 != REG16(0x0011AF1EUL)) {
        draw_rect(0x0036, 0x0004, 0x0046, 0x001C, LCD_FRAME_A, 0x00, 0x01);
    }

    if (STATUS_FOOT != REG16(0x0011AF18UL)) {
        if (REG8(0x00FFFEEBUL) < 0x80) {
            int_to_decimal((short)STATUS_FOOT, text);
            text_draw(text, 0x0011, 0x000D, 0x001F, 0x0016, 0x0001, 0x01,
                      (const u8 *)0x00114E04UL);
            REG16(0x0011AF16UL) = 0xFFFF;
            REG16(0x0011AF1CUL) = 0xFFFF;
        } else {
            const u32 picture = status_foot_record(0x00110F36UL);

            text_draw((const char *)status_foot_record(0x00110F32UL),
                      0x0011, 0x000D, 0x001F, 0x0016, 0x0001, 0x01,
                      (const u8 *)0x00114E04UL);

            if (picture != 0) {
                bitmap_draw(0x0038, 0x0004, 0x0041, 0x001C,
                            (const u8 *)picture, LCD_FRAME_A);
            }
        }
        REG16(0x0011AF18UL) = STATUS_FOOT;
    }

    if (STATUS_E2_2 != REG16(0x0011AF16UL)) {
        if (REG8(0x00FFFEE2UL) & 0x04) {
            bitmap_draw(0x0036, 0x000B, 0x0046, 0x001B,
                        (const u8 *)0x003A95D2UL, LCD_FRAME_A);
        }
        REG16(0x0011AF16UL) = STATUS_E2_2;
    }

    if (STATUS_FA_4 != REG16(0x0011AF1CUL)) {
        if (REG8(0x00FFFEFAUL) & 0x10) {
            bitmap_draw(0x0036, 0x0005, 0x0046, 0x001B,
                        (const u8 *)0x003A965AUL, LCD_FRAME_A);
        }
        REG16(0x0011AF1CUL) = STATUS_FA_4;
    }

    if (STATUS_FA_3 != REG16(0x0011AF1EUL)) {
        if (REG8(0x00FFFEFAUL) & 0x08) {
            bitmap_draw(0x0036, 0x0008, 0x0046, 0x0018,
                        (const u8 *)0x003A96A5UL, LCD_FRAME_A);
        }
        REG16(0x0011AF1EUL) = STATUS_FA_3;
    }

    /* H'210D32. One mark, not two, and it is simply drawn or rubbed out --
     * V2 clears the box first and then draws, asks H'FFFEF7 bit 3 before
     * clearing, and follows the whole thing with a second block of 59
     * instructions for that bit. None of that is here: there is no H'FFFEF7
     * arm in this routine at all, and the picture is H'3A9609 rather than
     * V2's H'348A83. */
    if (STATUS_FA_7 != REG16(0x0011AF1AUL)) {
        if (REG8(0x00FFFEFAUL) & 0x80) {
            bitmap_draw(0x0032, 0x001E, 0x0046, 0x0025,
                        (const u8 *)0x003A9609UL, LCD_FRAME_A);
        } else {
            status_mark_clear();
        }
        REG16(0x0011AF1AUL) = STATUS_FA_7;
    }
}

/* H'2171D0. The needle position, in steps of four.
 *
 * H'FFFED8 holds it and H'217170 draws it. Box 1 takes four off but not
 * below zero, box 2 puts four on but not above H'10, and neither redraws
 * unless it moved. The screen is left for H'17 the moment the panel asks
 * for H'77.
 *
 * The two locals share a slot: the screen number the leave check writes and
 * the box value the hit test writes are the same two bytes, which is why
 * the hit test's index goes in the *second* local here and the first in the
 * screens that have no leave check. */
u8 needle_pos_screen(void)
{
    u16 value = 0, index = 0;

    if (screen_leave_check(&value, 0x00) == 0x03 && value == KEY_CLR) {
        REG8(0xFFFEC5UL) = 0x00;
        screen_switch(0x17, 0x01, 0x00);
        return 0x00;
    }

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (value == 0x0001) {
        const u8 now = REG8(0x00FFFED8UL);

        if (now != 0) {
            REG8(0x00FFFED8UL) = (u8)(now - 4);
            needle_number_draw();
        }
        return 0x00;
    }
    if (value == 0x0002) {
        const u8 now = REG8(0x00FFFED8UL);

        if (now < 0x10) {
            REG8(0x00FFFED8UL) = (u8)(now + 4);
            needle_number_draw();
        }
    }
    return 0x00;
}

/* H'21D4DE. Three runs of screen numbers that want repainting when bit 0 of
 * H'FFFEC4 is up: H'13 to H'16, H'23 to H'24, and H'37 to H'38. Everything
 * else, and a clear bit, leaves H'115890 alone.
 *
 * The screen number comes back off the stack rather than out of R6L, which
 * is where it arrived -- the routine pushes the register and reads its own
 * low byte again. */
void screen_mark_repaint(u8 screen)
{
    if (!(REG8(0x00FFFEC4UL) & 0x01)) return;

    if (screen < 0x13) return;
    if (screen >= 0x17) {
        if (screen < 0x23) return;
        if (screen >= 0x25) {
            if (screen < 0x37) return;
            if (screen > 0x38) return;
        }
    }
    REG8(0x00115890UL) = 0x01;
}

/* H'2177A8. The application's version, drawn once and then left alone.
 *
 * H'1158B3 is the "not drawn yet" flag: it is cleared on the way in and set
 * again on the way out, so coming back to the screen draws it afresh. The
 * string is the identity block at H'200100 from its fourth byte -- past the
 * "NMM" -- which is six characters and the terminator, and the local it goes
 * into is eight bytes. */
u8 version_screen(void)
{
    char text[8];
    u16 to = 0;

    if (REG8(0x001158B3UL) != 0) {
        REG8(0x001158B3UL) = 0x00;
        str_copy(text, (const char *)(APP_IDENTITY + 3));
        text_draw(text, 0x0035, 0x0017, 0x005D, 0x001E, 0x0001, 0x01,
                  (const u8 *)0x00115180UL);
    }

    if (screen_leave_check(&to, 0x00) != 0x03) return 0x00;
    if (to != KEY_CLR) return 0x00;

    REG8(0x001158B3UL) = 0x01;
    REG8(0xFFFEC5UL) = 0x00;
    screen_switch(0x17, 0x01, 0x00);
    return 0x00;
}

/* H'215850. Four boxes: three that go somewhere and one that goes back.
 *
 * Only box H'52 answers 1; the other three answer 0. Going back reads the
 * screen to return to out of H'11A660, tells H'21D4DE about it, and puts
 * H'11A6CC into H'11A6C0 on the way. */
u8 menu_four_screens(void)
{
    u16 value = 0, index = 0;

    /* H'215864. Three boxes, not four, and the keys are H'57 to H'59 where
     * V2's are H'52 to H'54 -- the same five the panel codes have moved by.
     * V2 has a fourth arm on H'1A that pops the stack and goes back to the
     * screen H'11A660 remembers; H'2158D4 answers nought and returns. */
    if (touch_hit(0x0001, 0x0003, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (value == 0x0057) { screen_switch(0x2D, 0x01, 0x00); return 0x01; }
    if (value == 0x0058) { screen_switch(0x39, 0x01, 0x00); return 0x00; }
    if (value == 0x0059) { screen_switch(0x0F, 0x01, 0x00); return 0x00; }

    return 0x00;
}

u32 module_reply_buffer(void);

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Two arguments, and they are independent. Nothing in the C calls it: the
 * screen dispatcher routes to no such handler and no table holds its
 * address. And V1 has no routine it could be: every one of the
 * fifty-five routines in V1's image that calls touch_hit (H'20DD0C) is now
 * claimed by a routine of this port's that has cases, so there is no V1
 * screen left for this one to be.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'222B88. The version again, this time with the module's.
 *
 * The application's own comes from the identity block as in H'2177A8; the
 * module's is whatever H'23C690 points at, and it is only drawn if it is not
 * the empty string at H'23C961. One box, H'1A, goes back to screen H'4A. */
u8 module_version_screen(u8 first_pass)
{
    char text[8];
    u16 value = 0, index = 0;

    if (first_pass != 0) {
        const char *reply;

        str_copy(text, (const char *)(APP_IDENTITY + 3));
        text_draw(text, 0x007B, 0x004C, 0x00E8, 0x005E, 0x0001, 0x01,
                  (const u8 *)0x00114A88UL);

        reply = (const char *)module_reply_buffer();
        if (str_compare(reply, (const char *)0x0023C961UL) != 0) {
            text_draw(reply, 0x007B, 0x0099, 0x00E8, 0x00AB, 0x0001, 0x01,
                      (const u8 *)0x00114A88UL);
        }
    }

    if (touch_hit(0x0001, 0x0001, &value, &index) != 0x03) return 0x00;

    if (value == 0x001A) {
        message_show_held(index);
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        screen_switch(0x4A, 0x01, 0x00);
    }
    return 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * V1 HAS NO SCREEN STACK. Two arguments, and they are independent.
 * H'119E8C and H'119E9B -- the flag and the depth-and-slots block the whole
 * mechanism works through -- do not occur once in V1's image, which
 * tools/staleaddr.py reports. And the twenty-five call sites the port had
 * are not in V1 either: screen_body_00 at H'21DED4, to take the first of
 * them, goes straight from the H'11A661 test to the four-longword copy with
 * no call in front of it.
 *
 * The addresses these six carried -- H'21D0FC, H'21D178, H'21D1A4 and the
 * rest -- are all inside trim_screen, which is H'21D042.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'21D1A4 and H'21D1AE. How deep the screen stack is, and what is at a
 * given depth. Entry zero of the stack is the depth itself, which is why
 * both read from the same address. */
u16 screen_stack_depth(void)
{
    return (u16)REG8(0x00119E9BUL);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * V1 HAS NO SCREEN STACK. Two arguments, and they are independent.
 * H'119E8C and H'119E9B -- the flag and the depth-and-slots block the whole
 * mechanism works through -- do not occur once in V1's image, which
 * tools/staleaddr.py reports. And the twenty-five call sites the port had
 * are not in V1 either: screen_body_00 at H'21DED4, to take the first of
 * them, goes straight from the H'11A661 test to the four-longword copy with
 * no call in front of it.
 *
 * The addresses these six carried -- H'21D0FC, H'21D178, H'21D1A4 and the
 * rest -- are all inside trim_screen, which is H'21D042.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
u8 screen_stack_at(u16 n)
{
    return REG8(0x00119E9BUL + (u32)(long)(short)n);
}

/* NO V1 ADDRESS: inlined. V1 writes the pair out where it wants them --
 * H'21C9F0 is finish_22950C followed by H'11588E and H'FFFEFE in one run --
 * and has no routine for it. The H'2222D8 it carried is V2's, and in V1 it
 * is in the middle of a draw_rect's arguments. Kept as a helper of the
 * port's because three places want it.
 *
 * The drawing areas cleared and the queue position taken away. */
void drawing_reset(void)
{
    finish_22950C();
    QUEUE_POS = 0xFFFF;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls help_picture or
 * help_picture_module, and the two tables they index are V2's -- V1 names
 * neither H'3CBE7A nor H'3CE472 anywhere, where it does name every other
 * picture it draws. H'2109B6 is V2's as well and lands in the middle of
 * the routine at H'2109A0.
 *
 * The help pictures: two tables of H'24-byte records, nine longwords each,
 * one table per machine. V2's H'215C0A picks the second when the
 * configuration byte says H'AA -- the machine with the module -- so the
 * first is the one without.
 *
 * The record number is multiplied out as a longword and the field number
 * added to the *low half* of it, so the index is a signed word however far
 * the multiplication carried. */
static u32 help_picture_at(u32 table, u16 entry, u16 part)
{
    return REG32(table + (u32)(long)(short)(u16)
                     ((u16)(entry * 0x24) + (u16)(part << 2)));
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it; the one call
 * site the port had was in V2's foot-calibration screen, which V1 has
 * no number drawing in at all. */
u32 help_picture(u16 entry, u16 part)
{
    return help_picture_at(0x003CBE7AUL, entry, part);
}

/* NOT ENTERED BY ANY CASE. Nothing in the C calls it, the same
 * way help_picture above has nothing calling it. */
u32 help_picture_module(u16 entry, u16 part)
{
    return help_picture_at(0x003CE472UL, entry, part);
}

/* H'217B8A. The version string drawn where H'2177A8 draws it, and with the
 * same font. Like H'20B5A6 it takes its argument back off the stack rather
 * than out of the register it arrived in. */
void version_text_draw(const char *s)
{
    text_draw(s, 0x0035, 0x0017, 0x005D, 0x001E, 0x0001, 0x01,
              (const u8 *)0x00115180UL);
}

/* H'218E42. A cursor that blinks: one pass in ten flips it, and H'11B11A
 * says which way it is. The line is H'1B tall and drawn in the visible
 * buffer, so nothing has to be flipped over for it to show. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'218E42: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void cursor_blink(u16 x, u16 y)
{
    const u16 n = (u16)(REG16(0x0011B118UL) + 1);

    REG16(0x0011B118UL) = n;
    if (n != 0x000A) return;

    draw_line(x, y, x, (u16)(y + 0x1A), LCD_FRAME_A,
              (u8)(REG8(0x0011B11AUL) != 0 ? 0x00 : 0x03));

    REG8(0x0011B11AUL) = (u8)(REG8(0x0011B11AUL) == 0 ? 0x01 : 0x00);
    REG16(0x0011B118UL) = 0x0000;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it, and it was already marked NOT PLACED. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* NOT PLACED, and nothing in this build calls it. H'2481E2 is past the end
 * of V1's code at H'23C940, H'114D71 is not one of V1's bytes -- see
 * link_claim in app_hitbox.c for what V1 has instead -- and the routine has
 * no caller here. Kept as transcription of V2.
 *
 * Whether the thing that owns the link is still waiting for what
 * it asked for. Six owners have an answer; every other owner, an owner of
 * zero, a state at H'110CBA that is not three, and a clear bit 0 of
 * H'FFFEC4 all say no.
 *
 * H'114D71 is re-read before each of the six tests rather than kept, which
 * is in the original and makes no difference here. */
u8 link_owner_waiting(void)
{
    if (!(REG8(0x00FFFEC4UL) & 0x01)) return 0x00;
    if (REG8(0x00114D71UL) == 0) return 0x00;
    if (REG8(0x00110CBAUL) != 0x03) return 0x00;

    if (REG8(0x00114D71UL) == 0x01 && (MACHINE_FLAGS & 0x08)) return 0x01;
    if (REG8(0x00114D71UL) == 0x02 && !(MACHINE_FLAGS & 0x08)) return 0x01;
    if (REG8(0x00114D71UL) == 0x11 && !(REG8(0x00110C8FUL) & 0x01)) return 0x01;
    if (REG8(0x00114D71UL) == 0x18 && (REG8(0x00110C8FUL) & 0x01)) return 0x01;
    if (REG8(0x00114D71UL) == 0x10 && !(MACHINE_FLAGS & 0x08)) return 0x01;
    if (REG8(0x00114D71UL) == 0x1A && !(REG8(0x00FFFEC7UL) & 0x01)) return 0x01;

    return 0x00;
}

/* H'213B9A. One third of a box marked.
 *
 * The box is cleared in the back buffer and then a narrow rectangle drawn
 * inside it in colour 2: the first third at +2, the second at +H'0E, the
 * third at +H'1A, each six wide and running from two below the top to
 * H'20 below it. Any other third does nothing at all, not even the clear.
 *
 * Like H'20F57C the whole H'12-byte entry is copied into a local first and
 * the coordinates read out of the copy. */
void hitbox_third_mark(u16 box, u8 which)
{
    const u32 e = HITBOX_TABLE +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * box);
    u16 copy[9];
    u16 x0, y0, x1, y1;
    int n;

    for (n = 0; n < 9; n++) copy[n] = REG16(e + (u32)(2 * n));

    if      (which == 0x01) x0 = (u16)(copy[0] + 0x02);
    else if (which == 0x02) x0 = (u16)(copy[0] + 0x0E);
    else if (which == 0x03) x0 = (u16)(copy[0] + 0x1A);
    else                    return;

    y0 = (u16)(copy[1] + 0x02);
    x1 = (u16)(x0 + 0x06);
    y1 = (u16)(copy[1] + 0x20);

    draw_rect(copy[0], copy[1], copy[2], copy[3], LCD_FRAME_B, 0x00, 0x01);
    draw_rect(x0, y0, x1, y1, LCD_FRAME_B, 0x02, 0x01);
}

/* H'20F6F4. A run of boxes moved along: the value at +8 and the list at
 * +H'0C copied from one box to another, and the state carried over with
 * H'20DFDA whenever it differs so that the picture follows.
 *
 * Which way the copy runs depends on which way the run moves, so that a
 * source and destination that overlap do not eat themselves: moving down
 * copies from the first box forward, moving up copies from the last box
 * back. The two ends are the same distance apart either way, which is what
 * [last] - [first] + [dest] works out. */
void hitbox_run_shift(u16 first, u16 last, u16 dest)
{
    const u32 table = HITBOX_TABLE;
    short from, to;

    if ((short)first > (short)dest) {
        for (from = (short)first, to = (short)dest;
             from <= (short)last; from++, to++) {
            const u32 d = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)to);
            const u32 s = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)from);

            REG16(d + 0x08) = REG16(s + 0x08);
            REG32(d + 0x0C) = REG32(s + 0x0C);
            if (REG8(d + 0x10) != REG8(s + 0x10)) {
                hitbox_set_state((u16)to, (u16)to, REG8(s + 0x10), 0);
            }
        }
        return;
    }

    if ((short)first < (short)dest) {
        for (from = (short)last,
             to = (short)(u16)((u16)((u16)last - (u16)first) + (u16)dest);
             from >= (short)first; from--, to--) {
            const u32 d = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)to);
            const u32 s = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)from);

            REG16(d + 0x08) = REG16(s + 0x08);
            REG32(d + 0x0C) = REG32(s + 0x0C);
            if (REG8(d + 0x10) != REG8(s + 0x10)) {
                hitbox_set_state((u16)to, (u16)to, REG8(s + 0x10), 0);
            }
        }
    }
}

/* H'21D1D8. The bar beside the balance setting, drawn from the middle of
 * its track outwards.
 *
 * The track runs from H'38 to H'6A below the origin and the bar's far end
 * is the value put through a straight line -- times minus three and an
 * eighth, plus 106 and a half -- so a value of eight lands exactly on the
 * middle at H'51 and larger values go up. The bar itself is colour 2 and
 * whatever is left of the track is cleared, which takes two rectangles when
 * the bar is short and one when it fills its half. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'21D1D8: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void balance_bar_draw(u16 value)
{
    const u16 x0  = (u16)(HITBOX_X0 + 0x89);
    const u16 x1  = (u16)(HITBOX_X0 + 0x9B);
    const u16 top = (u16)(HITBOX_Y0 + 0x38);
    const u16 mid = (u16)(HITBOX_Y0 + 0x51);
    const u16 bot = (u16)(HITBOX_Y0 + 0x6A);
    const u16 end = (u16)(HITBOX_Y0 +
        (u16)(int)((float)(long)(short)value * -3.125f + 106.5f));

    draw_rect(x0, mid, x1, end, LCD_FRAME_A, 0x02, 0x01);

    if ((short)end <= (short)mid) {
        if ((short)end > (short)top) {
            draw_rect(x0, top, x1, (u16)(end - 1), LCD_FRAME_A, 0x00, 0x01);
        }
        draw_rect(x0, (u16)(mid + 1), x1, bot, LCD_FRAME_A, 0x00, 0x01);
    } else {
        draw_rect(x0, top, x1, (u16)(mid - 1), LCD_FRAME_A, 0x00, 0x01);
        if ((short)end < (short)bot) {
            draw_rect(x0, (u16)(end + 1), x1, bot, LCD_FRAME_A, 0x00, 0x01);
        }
    }
}

/* H'21421C. Two strokes of a preview drawn or rubbed out.
 *
 * There are two tables of H'10-byte entries in RAM, H'110DF2 and H'110E32,
 * four entries each: two line segments per entry, x0 y0 x1 y1 twice over.
 * The second argument picks the table and the third picks the colour -- 3
 * to draw, 0 to rub out -- and everything is offset by H'8C across and H'64
 * down, into the back buffer.
 *
 * The original spells all four branches out in full, sixteen table reads
 * apiece, each one recomputing the index. */
void preview_stroke_draw(u16 index, u8 alt, u8 on)
{
    const u32 e = (alt != 0 ? 0x00110DF2UL : 0x00110E32UL) +
        (u32)(long)(short)(u16)((u16)(index << 4));
    const u8 colour = (u8)(on != 0 ? 0x03 : 0x00);

    draw_line((u16)(REG16(e + 0x00) + 0x8C), (u16)(REG16(e + 0x02) + 0x64),
              (u16)(REG16(e + 0x04) + 0x8C), (u16)(REG16(e + 0x06) + 0x64),
              LCD_FRAME_B, colour);
    draw_line((u16)(REG16(e + 0x08) + 0x8C), (u16)(REG16(e + 0x0A) + 0x64),
              (u16)(REG16(e + 0x0C) + 0x8C), (u16)(REG16(e + 0x0E) + 0x64),
              LCD_FRAME_B, colour);
}

/* H'20F992 and H'20FA74. A run of boxes scrolled through its list, on and
 * back.
 *
 * Both move the run with H'20F6F4 first and then patch up the [step] boxes
 * left over at the far end: on, their slots go up by [step] and any that
 * lands past the end of the list is greyed; back, their slots come down and
 * any that was grey and is now inside the list is un-greyed. The un-greying
 * writes the state byte straight rather than going through H'20DFDA, but
 * the greying does not, so that the picture is drawn.
 *
 * The list's length comes out of whatever list the *first* box points at,
 * before anything has moved. Both answer with box one's slot. */
u16 hitbox_list_scroll_on(u16 first, u16 last, u16 step)
{
    const u32 table = HITBOX_TABLE;
    const u16 length = REG16(REG32(table +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * first) + 0x0C));
    short i;

    hitbox_run_shift((u16)(step + first), last, first);

    for (i = (short)(u16)((u16)last - (u16)(step - 1));
         i <= (short)last; i++) {
        const u32 e = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);

        if (REG8(e + 0x10) == 0x02) REG8(e + 0x10) = 0x00;
        REG16(e + 0x08) = (u16)(REG16(e + 0x08) + step);
        if ((short)REG16(e + 0x08) > (short)length) {
            hitbox_set_state((u16)i, (u16)i, 0x02, 0);
        }
    }

    hitbox_redraw_run(first, last);
    return REG16(table + 0x1A);
}

u16 hitbox_list_scroll_back(u16 first, u16 last, u16 step)
{
    const u32 table = HITBOX_TABLE;
    const u16 length = REG16(REG32(table +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * first) + 0x0C));
    short i;

    hitbox_run_shift(first, (u16)(last - step), (u16)(step + first));

    for (i = (short)first; (short)(u16)(step + first) > i; i++) {
        const u32 e = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);

        REG16(e + 0x08) = (u16)(REG16(e + 0x08) - step);
        if (REG8(e + 0x10) == 0x02 &&
            (short)REG16(e + 0x08) <= (short)length) {
            REG8(e + 0x10) = 0x00;
        }
    }

    hitbox_redraw_run(first, last);
    return REG16(table + 0x1A);
}

/* ---- the screen bodies -------------------------------------------------
 * H'21DD14 dispatches to one of seventy-one of them through a table of
 * seventy-nine, and each is the whole of what one screen does on every pass:
 * lay itself out the first time, then read the panel and keep itself up to
 * date. They are written here as they are reconstructed.
 */

/* H'21DF34. The sewing screen -- H'02, and H'07 which is the same screen
 * with the queue's strip beside it.
 *
 * Three parts, and the first two only run when something has asked for
 * them. H'11A661 means "just arrived": the four background pictures are
 * copied out of H'112636, every box is put back to plain, the second buffer
 * is wiped and the background is unpacked into the first, and then the
 * pattern strip, the four category boxes and the arrows beside them are
 * filled in. H'11A662 means "lay the panel out again", which is the two
 * bars, the width strip and the six boxes of whichever strip the pattern
 * calls for.
 *
 * The third part runs every pass: the two bars redrawn where they have
 * moved, the press read, and the four things that keep themselves up to
 * date given a chance to. A menu key waiting in H'11588A is dealt with
 * last, because it changes what the strip is showing.
 */
void screen_body_02(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00112636UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_FRAME_A);

        hitbox_fill_from_list(0x0001, 0x000F, REG16(0x0011A6C0UL), MENU_LIST);
        hitbox_fill_from_list(0x0016, 0x0019, 0x0001, 0x0011171AUL);
        list_arrows(0x0001, 0x0005, 0x0018, 0x0019, 0x01);
        status_bar_refresh(0x01);

        if (REG8(0x0011588EUL) != 0) {
            pattern_strip_restore(0x07);
            hitbox_select_current(0x0021, 0x0025);
        }
        needle_stop_picture();

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);
        hitbox_select_current(0x0001, 0x000F);

        panel_strip_choose();
        hitbox_fill_from_list(0x0010, 0x0015, REG16(0x0011A6C4UL),
                              REG32(0x0011589AUL));
        panel_strip_draw(0x0010, 0x0015, 0x01);

        if (REG8(0x0011588EUL) != 0) {
            picker_strip_restore();
            picker_cursor(0x03);
            picker_arrows(0x001E, 0x001F, 0x01);
        }
        REG8(0x0011A662UL) = 0x00;
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);

    screen_touch();

    panel_strip_draw(0x0010, 0x0015, 0x00);
    list_arrows(0x0001, 0x0005, 0x0018, 0x0019, 0x00);
    if (REG8(0x00115883UL) == 0x07) picker_arrows(0x001E, 0x001F, 0x00);
    width_strip_draw(0x00);
    status_bar_refresh(0x00);

    if (REG8(0x0011588AUL) != 0) menu_repick();
}

/* H'21E1AE. The two menu screens -- H'03, and H'04 which is the same screen
 * with the queue's strip beside it.
 *
 * The same three parts as H'21DF34 above, and the same order, but a
 * different screen: the background comes from H'112BD8, the strip is the
 * twenty boxes H'01 to H'14 filled from the second menu list rather than
 * fifteen from the first, the panel is the six boxes H'19 to H'1E, and the
 * queue's arrows are H'23 and H'24.
 *
 * The one thing it does not do is take up a waiting menu key: H'21DF34 ends
 * by calling H'20F364 when H'11588A is up, and this screen -- which *is* the
 * menu -- has no strip to re-pick.
 */
void screen_body_03(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00112BD8UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_FRAME_A);

        hitbox_fill_from_list(0x0001, 0x0014, REG16(0x0011A6C0UL),
                              REG32(0x0011A650UL));
        hitbox_fill_from_list(0x0015, 0x0018, 0x0001, 0x0011171AUL);
        list_arrows(0x0001, 0x0005, 0x0017, 0x0018, 0x01);
        status_bar_refresh(0x01);

        if (REG8(0x0011588EUL) != 0) pattern_strip_restore(0x04);
        needle_stop_picture();

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);
        hitbox_select_current(0x0001, 0x0014);

        panel_strip_choose();
        hitbox_fill_from_list(0x0019, 0x001E, REG16(0x0011A6C4UL),
                              REG32(0x0011589AUL));
        panel_strip_draw(0x0019, 0x001E, 0x01);

        if (REG8(0x0011588EUL) != 0) {
            picker_strip_restore();
            picker_cursor(0x03);
            picker_arrows(0x0023, 0x0024, 0x01);
        }
        REG8(0x0011A662UL) = 0x00;
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);

    screen_touch();

    panel_strip_draw(0x0019, 0x001E, 0x00);
    list_arrows(0x0001, 0x0005, 0x0017, 0x0018, 0x00);
    if (REG8(0x00115883UL) == 0x04) picker_arrows(0x0023, 0x0024, 0x00);
    width_strip_draw(0x00);
    status_bar_refresh(0x00);
}

/* ---- the plain screens -------------------------------------------------
 * The bodies from here down are shorter than the four above: most of them
 * are a background unpacked once and a press handler run every pass, with
 * nothing that keeps itself up to date in between.
 */

/* H'21DED4. Screen H'00, the touch calibration.
 *
 * It pushes the screen it came from -- the only way back is through the
 * calibration finishing -- and it is the one body that unpacks its
 * background straight into the front buffer and wipes the back one
 * afterwards, rather than the other way round. There is no lay-out pass:
 * H'21CDE4 does the whole screen itself.
 */
void screen_body_00(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011190CUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_FRAME_A);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);

        REG8(0x0011A661UL) = 0x00;
    }

    touch_cal_screen();
}

/* NO V1 ADDRESS: inlined. V1 writes this out inside each of the four
 * screen bodies that want it -- H'05, H'06, H'25 and H'26 -- and has no
 * routine for it; the H'21E6DE it carried is screen H'05's own block and
 * the H'2244E0 beside it is V2's. Kept as a helper of the port's because
 * four places want it, and it keeps no address rather than a wrong one.
 *
 * The two category menus, H'05 and H'06, and the two beside them. Their
 * four blocks are H'112C66, H'112D4E, H'112E12 and H'112E22 -- the port had
 * V2's H'1170EE, H'1171B2 and H'1171C2 on the last three, and V1 names none
 * of those three anywhere.
 *
 * All four are the same shape: the background is unpacked into the scratch
 * buffer and the piece of it the four words at H'11A66A describe is copied
 * into the front one, so that a picture larger than its place on the screen
 * can be cut down to it. The lay-out pass is one call -- the item preview --
 * and the press is the screen's own handler.
 */
static void menu_screen_lay_out(u32 block)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = block;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        item_preview(REG16(0x00FFFEE0UL));
        REG8(0x0011A662UL) = 0x00;
    }
}

/* H'21E6DE, screen H'05. */
void screen_body_05(void)
{
    menu_screen_lay_out(0x00112C66UL);
    (void)menu_six_categories();
}

/* H'21E7A6, screen H'06. */
void screen_body_06(void)
{
    menu_screen_lay_out(0x00112D4EUL);
    (void)menu_ten_categories();
}

/* H'21E86E and H'21E936, screens H'25 and H'26: the same again with their
 * own backgrounds and their own press handlers. */
void screen_body_25(void)
{
    menu_screen_lay_out(0x00112E12UL);
    menu_category();
}

/* H'21E936, screen H'26. */
void screen_body_26(void)
{
    menu_screen_lay_out(0x00112E22UL);
    (void)menu_five_categories();
}

/* H'21EAFE, screen H'3E: a message put up and waited on.
 *
 * The picture is blitted into the scratch buffer, the same rectangle is
 * blacked out in the back one, and the piece is copied into the front. It
 * lowers H'115892 -- "a message may go up" -- on the way in, so one message
 * cannot land on top of another, and the wait only runs while H'119E8D is
 * down.
 */
void screen_body_3E(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111940UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        /* H'21EB24 goes straight from hitbox_reset_all to the bitmap: there
         * is no sew_picture_box, no store to H'115892 at the end of the arm,
         * and the tail is one unconditional call. V2 has all three, and the
         * H'119E8D the port asked about is V2's screen-stack flag, which
         * V1 does not have. */
        hitbox_reset_all();
        bitmap_draw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                  REG16(0x0011A66EUL), REG16(0x0011A670UL),
                  LCD_FRAME_B, 0x00, 0x01);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x00115892UL) = 0x00;
    }

    (void)message_wait_screen();
}

/* H'21EF4C, screen H'0D: one picture chosen out of seven, with the two bars
 * beside it.
 *
 * The lay-out is the box blacked out first and the picture unpacked into
 * the scratch buffer afterwards -- the other way round from H'3E above --
 * and the panel's fresh call is the "everything zeroed" one, H'01 to H'01,
 * rather than the run the pass itself draws.
 */
void screen_body_0D(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111C60UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                  REG16(0x0011A66EUL), REG16(0x0011A670UL),
                  LCD_FRAME_B, 0x00, 0x01);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        /* H'21F00C to H'21F08A. The same shape as screen H'0C: no H'11A662
         * arm, no item_preview, and the five calls V2 keeps behind that flag
         * in this one. The boxes come from H'111C4A over H'01 to H'0A, not
         * V2's H'115EEC over H'09 to H'0A, and the panel strip is drawn
         * before the width strip here where H'0C draws them the other way
         * round. */
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        hitbox_fill_from_list(0x0001, 0x000A, 0x0001, 0x00111C4AUL);
        panel_strip_draw(0x0001, 0x0001, 0x01);
        width_strip_draw(0x01);

        REG8(0x0011A661UL) = 0x00;
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);
    /* H'21F0DE. Boxes H'08 and H'09 in the tail, not V2's H'09 and H'0A. */
    panel_strip_draw(0x0008, 0x0009, 0x00);
    width_strip_draw(0x00);
    picture_choice_screen();
}

/* H'21F0F6, screen H'0B: not a screen at all, but a fork.
 *
 * The two bits of H'FFFEFA that say which of the two needle-position
 * settings is in force pick between screens H'0C and H'0D, and the body
 * does nothing else -- it never draws, and the screen it chooses draws
 * itself on the next pass. The three rotations and two masks are the
 * original's own way of reaching bits 6 and 5.
 */
void screen_body_0B(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u8 which = REG8(0x00FFFEFAUL);
        u8 i;

        REG8(0x0011A661UL) = 0x00;

        for (i = 0; i < 3; i++) {
            which = (u8)((u8)(which << 1) | (u8)(which >> 7));
        }
        which = (u8)(which & 0x07);
        which = (u8)(which & 0x03);

        if (which == 0x01) screen_switch(0x0C, 0x01, 0x00);
        else               screen_switch(0x0D, 0x01, 0x00);
    }
}

/* H'21F140, screen H'0E: one of the four "which screen" menus.
 *
 * The picture is not in the block this time -- the block is only the
 * rectangle and the box table -- and comes from the sixth of the tables the
 * display bring-up filled in, at +H'04. The one thing it does besides
 * drawing is grey the first box out on a machine whose stitch data is the
 * H'AA set rather than the H'B4 one.
 */
void screen_body_0E(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111CB8UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        /* H'21F184 is MOV.L @H'11A666, one indirection. The port read the
         * longword four bytes past wherever that first longword points --
         * a second indirection and an offset, neither of which is there. */
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        if (STITCH_SET == 0xAA) hitbox_set_state(0x0001, 0x0001, 0x02, 0);

        REG8(0x0011A661UL) = 0x00;
    }

    (void)menu_four_screens();
}

/* H'21F208, screen H'0F: twelve boxes filled from the eighth table, with
 * arrows either side.
 *
 * The arrows are drawn fresh on the way in and again every pass, which is
 * the only reason the lay-out and the pass are not the same code.
 */
void screen_body_0F(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001121AAUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        /* H'21F4E4 and the five like it are MOV.L @H'11A666, one
         * indirection and no offset. The port had REG32(slot + n) on every
         * one of the six -- the longword n bytes past wherever the first
         * longword points -- which is V2's shape and drew whatever happened
         * to be there. */
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        /* H'21F29E. The list is the constant H'110D30. The port read it
         * through REG32(H'11B0BC) -- V2's RAM, and not a word V1 names
         * anywhere. */
        hitbox_fill_from_list(0x0001, 0x000C, 0x0001, 0x00110D30UL);
        list_arrows(0x0001, 0x0003, 0x000D, 0x000F, 0x01);

        REG8(0x0011A661UL) = 0x00;
    }

    list_arrows(0x0001, 0x0003, 0x000D, 0x000F, 0x00);
    (void)pattern_list_screen();
}

/* ---- the four "pick one" screens ---------------------------------------
 * Screens H'39, H'3B, H'3C and H'3D, whose blocks are H'21F4A0, H'21F652,
 * H'21F700 and H'21F7AE. The H'225562 and H'225616 named here were V2's.
 * The routine below is NO V1 ADDRESS: inlined -- V1 writes the shape out
 * four times, once in each body.
 *
 * The four blocks are H'111DA0, H'111ECE, H'111FB6 and H'112068; the port
 * had V2's H'116342 and H'1163F4 on the last two.
 *
 * One shape between them: the block, the picture taken from the table
 * at H'11A666 at an offset of its own, and a press handler of its own that
 * is called once with H'01 on the way in and once with H'00 every pass.
 *
 * H'39 is the one with something extra: two boxes greyed, and greyed again
 * on the H'AA stitch set -- the second call changes nothing, because the
 * first has already put them in that state, but it is what the original
 * does.
 */
static void pick_screen_lay_out(u32 block)
{
    u32 src = block;
    u32 dst = 0x0011A666UL;
    u8 n;

    for (n = 4; n != 0; n--) {
        REG32(dst) = REG32(src);
        src += 4;
        dst += 4;
    }

    hitbox_reset_all();
    lcd_buffer_fill(LCD_FRAME_B, 0x00);
    image_load(REG32(0x0011A666UL), LCD_SCRATCH);
    region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                REG16(0x0011A66EUL), REG16(0x0011A670UL),
                REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
}

/* H'21F4A0, screen H'39. */
void screen_body_39(void)
{
    if (REG8(0x0011A661UL) != 0) {
        pick_screen_lay_out(0x00111DA0UL);
        hitbox_set_state(0x0009, 0x000A, 0x02, 0);
        if (STITCH_SET == 0xAA) hitbox_set_state(0x0009, 0x000A, 0x02, 0);
        REG8(0x0011A661UL) = 0x00;
        (void)pick_screen_1(0x01);
    }
    (void)pick_screen_1(0x00);
}

/* H'21F652, screen H'3B. */
void screen_body_3B(void)
{
    if (REG8(0x0011A661UL) != 0) {
        pick_screen_lay_out(0x00111ECEUL);
        REG8(0x0011A661UL) = 0x00;
        (void)pick_screen_2(0x01);
    }
    (void)pick_screen_2(0x00);
}

/* H'21F700, screen H'3C. */
void screen_body_3C(void)
{
    if (REG8(0x0011A661UL) != 0) {
        pick_screen_lay_out(0x00111FB6UL);
        REG8(0x0011A661UL) = 0x00;
        (void)pick_screen_3(0x01);
    }
    (void)pick_screen_3(0x00);
}

/* H'21F7AE, screen H'3D. */
void screen_body_3D(void)
{
    if (REG8(0x0011A661UL) != 0) {
        pick_screen_lay_out(0x00112068UL);
        REG8(0x0011A661UL) = 0x00;
        (void)pick_screen_4(0x01);
    }
    (void)pick_screen_4(0x00);
}

/* H'2202FA, screen H'19: the needle-position setting.
 *
 * The only body that picks its own picture rather than taking one out of a
 * block: H'32B7D0 on the H'B4 machine and H'32CDA2 on the other. Both
 * buffers are wiped first, which none of the others do -- there is no
 * background to keep.
 */
void screen_body_19(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113BCCUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);

        /* H'22034E is MOV.L @H'11A666: the picture comes out of the block
         * like every other screen's. V2 asks the configuration byte and
         * picks between two constants, H'328984 and H'329F56, and the port
         * had both -- V1 names neither anywhere. */
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);

        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        speed_number_draw(0x01);
        needle_number_draw();

        REG8(0x0011A661UL) = 0x00;
    }

    speed_number_draw(0x00);
    (void)needle_pos_screen();
}

/* Screens H'1A and H'1B, whose blocks are H'2203C0 and H'22041A: the pedal
 * test and the one that only leaves for H'77. The routine below is NO V1
 * ADDRESS: inlined, written out once in each body.
 *
 * Neither has a block at all: the picture is a constant and goes straight
 * into the front buffer, with no rectangle copied out of the scratch one.
 */
static void plain_picture_lay_out(u32 picture)
{
    lcd_buffer_fill(LCD_FRAME_A, 0x00);
    lcd_buffer_fill(LCD_FRAME_B, 0x00);
    image_load(picture, LCD_FRAME_A);
    speed_number_draw(0x01);
}

/* H'2203C0, screen H'1A. */
void screen_body_1A(void)
{
    if (REG8(0x0011A661UL) != 0) {
        plain_picture_lay_out(0x0038F092UL);
        REG8(0x0011A661UL) = 0x00;
    }

    speed_number_draw(0x00);
    (void)pedal_test_screen();
}

/* H'22041A, screen H'1B. */
void screen_body_1B(void)
{
    if (REG8(0x0011A661UL) != 0) {
        plain_picture_lay_out(0x0038F5A2UL);
        REG8(0x0011A661UL) = 0x00;
    }

    speed_number_draw(0x00);
    (void)screen_only_77();
}

/* H'22051A, screen H'1D: the display test. Nothing but the back buffer
 * wiped and the block copied; H'217670 draws the whole thing itself. */
void screen_body_1D(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113B86UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        lcd_buffer_fill(LCD_FRAME_B, 0x00);

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        REG8(0x0011A661UL) = 0x00;
    }

    (void)display_test();
}

/* H'220562, screen H'1E: the version screen. Both buffers wiped and one
 * picture blitted at coordinates of its own -- there is no block. */
void screen_body_1E(void)
{
    if (REG8(0x0011A661UL) != 0) {
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        bitmap_draw(0x000B, 0x0011, 0x0027, 0x0026,
                    (const u8 *)0x003A9D77UL, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)version_screen();
}

/* H'220674, screen H'20: moving the hoop. The block's own picture, and the
 * back buffer wiped after it rather than before. */
void screen_body_20(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113D0CUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)hoop_move_screen();
}

/* H'22078E, screen H'22: the demonstration. Two wiped buffers and a step
 * called once on the way in and once every pass, the same shape as the four
 * "pick one" screens. */
void screen_body_22(void)
{
    if (REG8(0x0011A661UL) != 0) {
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        REG8(0x0011A661UL) = 0x00;
        (void)demo_screen_step(0x01);
    }

    (void)demo_screen_step(0x00);
}



/* H'21F314, screen H'10: twelve boxes and a picture chosen by H'11A6B6.
 *
 * The picture is the H'11A6B6'th pointer of the table at H'11B0C4, and its
 * own header gives its size: it is drawn from H'61, H'BE outwards. A null
 * pointer there simply leaves that part of the screen alone.
 */
void screen_body_10(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001122A4UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        hitbox_set_state(0x0001, 0x000C, 0x00, 0);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        /* H'21F3BE goes straight to the H'AA test. V2 draws a picture here
         * out of REG32(H'11B0C4 + (H'11A6B6 << 2)) first -- both of those
         * are V2's RAM, and the port had the whole block. */
        if (STITCH_SET == 0xAA) hitbox_set_state(0x000B, 0x000B, 0x02, 0);

        REG8(0x0011A661UL) = 0x00;
    }

    (void)menu_twelve_choice();
}




/* H'2208CE and H'2209B2, screens H'28 and H'29: two settings screens.
 *
 * Both wipe the two buffers *after* the picture has gone into the scratch
 * one rather than before, which is only visible if something else was
 * already there. H'28 takes a bitmap out of the table at H'11B0B0 and H'29
 * an unpacked picture out of the one at H'11A666.
 */
void screen_body_28(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113E70UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        bitmap_draw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        (void)setting_toggle_C7(0x01);
    }

    (void)setting_toggle_C7(0x00);
}

/* H'2209B2, screen H'29. */
void screen_body_29(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113F58UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        (void)beep_settings_screen(0x01);
    }

    (void)beep_settings_screen(0x00);
}

/* NO V1 ADDRESS: inlined. Four screens want it -- H'2A, H'2B, H'2C and
 * H'32, whose blocks are H'220A70, H'220B7A, H'220D1A and H'221274 -- and
 * V1 writes it out in each. The H'226DB6 it carried is V2's.
 *
 * The top speed and the foot pressure are the two that can be reached from
 * more than one place.
 *
 * Both take their bitmap out of the block itself and both stow the screen
 * they came from in store H'03 on the way in -- these are the two settings
 * that can be reached from more than one place.
 */
static void setting_screen_lay_out(u32 block)
{
    u32 src = block;
    u32 dst = 0x0011A666UL;
    u8 n;

    for (n = 4; n != 0; n--) {
        REG32(dst) = REG32(src);
        src += 4;
        dst += 4;
    }

    hitbox_reset_all();
    bitmap_draw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                REG16(0x0011A66EUL), REG16(0x0011A670UL),
                (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
    screen_store(0x03, 0x00);
    draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
              REG16(0x0011A66EUL), REG16(0x0011A670UL),
              LCD_FRAME_B, 0x00, 0x01);
    region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                REG16(0x0011A66EUL), REG16(0x0011A670UL),
                REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
}

/* H'220A70, screen H'2A. */
void screen_body_2A(void)
{
    if (REG8(0x0011A661UL) != 0) {
        setting_screen_lay_out(0x00113FC2UL);
        REG8(0x0011A661UL) = 0x00;
        (void)max_speed_screen(0x01);
    }

    (void)max_speed_screen(0x00);
}

/* H'220D1A, screen H'2C: the presser-foot pressure, on the needle bar.
 *
 * H'220E2E and H'220E5C: both passes draw the bar. The port had neither
 * call, because the bar_needle it would have called carried V2's address. */
void screen_body_2C(void)
{
    if (REG8(0x0011A661UL) != 0) {
        setting_screen_lay_out(0x00114096UL);
        REG8(0x0011A661UL) = 0x00;
        bar_needle((u16)REG8(0x00FFFEECUL), 0x01, LCD_FRAME_A, 0x02);
        (void)foot_pressure_screen(0x01);
    }

    (void)foot_pressure_screen(0x00);
    bar_needle((u16)REG8(0x00FFFEECUL), 0x00, LCD_FRAME_A, 0x02);
}

/* H'21E9FE, screen H'08: the big packed picture.
 *
 * The only screen that both remembers where it came from on the way in and
 * draws its background with the LZW decoder. The picture goes into the
 * scratch buffer, the same rectangle is filled black in the back one, and
 * then the rectangle is copied to the front.
 */
void screen_body_08(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111940UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* H'21EA24 is hitbox_reset_all and then sew_picture_box, and there
         * is no screen_stack_push before either: V2 pushes the screen it
         * came from, V1 does not. The picture goes through the LZW decoder
         * at H'20C944 -- the port had plain bitmap_draw here, which reads
         * the same bytes as run lengths and drew nothing where the original
         * filled eighteen hundred. */
        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        sew_picture_box();
        bitmap_draw_lzw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                        REG16(0x0011A66EUL), REG16(0x0011A670UL),
                        (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                  REG16(0x0011A66EUL), REG16(0x0011A670UL),
                  LCD_FRAME_B, 0x00, 0x01);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x00115892UL) = 0x00;
    }

    (void)message_wait_screen();
}

/* H'21F590, screen H'3A: the other packed picture, and the whole screen of
 * it -- H'0000 to H'013F across, which is the decoder's straight-run path. */
void screen_body_3A(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111DD4UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* H'21F5B6: no screen_stack_push here either. */
        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        sew_picture_box();
        bitmap_draw_lzw(0x0000, 0x0000, 0x013F, 0x00EF,
                        (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
    }

    (void)screen_back_one();
}

/* H'220FAA, screen H'2E: the panel strip chosen. The block's own picture
 * unpacked into the scratch buffer and the piece of it the four words at
 * H'11A66A describe copied into the front one, with H'219058 called once on
 * the way in and once every pass. */
void screen_body_2E(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00114340UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        (void)panel_marks_screen(0x01);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)panel_marks_screen(0x00);
}

/* H'21FF30 and H'2200C6, screens H'17 and H'18: the service screens.
 *
 * Both have the ordinary block-and-picture lay-out, both fill their boxes
 * from the same two lists, and both draw the two bars, the width strip, the
 * ten service marks and the speed number, all with the flag up; then every
 * pass draws the marks, the number, the strip and the two bars again.
 *
 * H'17 is the main menu underneath; H'18 has the pattern strip as well, and
 * its own press is the one that only answers H'77.
 */
void screen_body_17(void)
{
    if (REG8(0x0011A661UL) != 0) {
        /* H'21FF40. The block is H'113AFC, not V2's H'117EC0. */
        u32 src = 0x00113AFCUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        (void)hitbox_fill_from_list(0x0010, 0x0015, 0x0001, 0x00111734UL);
        (void)hitbox_fill_from_list(0x0016, 0x0017, 0x0001, 0x0011171AUL);

        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);
        service_marks_draw(0x01);
        speed_number_draw(0x01);

        REG8(0x0011A661UL) = 0x00;
    }

    service_marks_draw(0x00);
    speed_number_draw(0x00);
    width_strip_draw(0x00);
    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);
    (void)main_menu_screen();
}

/* H'2200C6, screen H'18. */
void screen_body_18(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113B0CUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);

        (void)hitbox_fill_from_list(0x0001, 0x000F, 0x0001, 0x00119E48UL);
        (void)hitbox_fill_from_list(0x0010, 0x0015, 0x0001, 0x00111734UL);
        (void)hitbox_fill_from_list(0x0016, 0x0019, 0x0001, 0x0011171AUL);

        list_arrows(0x0001, 0x0005, 0x0018, 0x0019, 0x01);
        hitbox_select_current(0x0001, 0x000F);
        panel_strip_draw(0x0010, 0x0015, 0x01);

        width_strip_draw(0x01);
        service_marks_draw(0x01);
        speed_number_draw(0x01);

        REG8(0x0011A661UL) = 0x00;
    }

    service_marks_draw(0x00);
    speed_number_draw(0x00);
    width_strip_draw(0x00);
    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);

    (void)module_busy_screen();
    panel_strip_draw(0x0010, 0x0015, 0x00);
    list_arrows(0x0001, 0x0005, 0x0018, 0x0019, 0x00);
}

/* H'221AA0, screen H'42: the queue's editing panel.
 *
 * The picture goes into the scratch buffer and the same rectangle -- the top
 * H'9F rows from x H'5B across -- is blacked out in the back one and copied
 * to the front. Then the two bars, the width strip, the arrows and the panel
 * itself, all with their "draw the lot" flag up.
 *
 * Every pass after that draws the two bars again without the flag, runs the
 * panel's press, and draws the arrows and the strip again.
 */
void screen_body_42(void)
{
    /* H'221AAA. No screen_stack_push, and queue_edit_screen's laying-out
     * call is in THIS arm rather than the H'11A662 one. */
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001148AEUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        draw_rect(0x005B, 0x0000, 0x013F, 0x009E, LCD_FRAME_B, 0x00, 0x01);
        bitmap_draw(0x005B, 0x0000, 0x013F, 0x009E,
                    (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(0x005B, 0x0000, 0x013F, 0x009E, 0x0000,
                    LCD_SCRATCH, LCD_FRAME_A);

        status_bar_refresh(0x01);
        needle_stop_picture();
        queue_edit_screen(0x01);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    /* H'221BD8. The panel's own strip is filled and drawn here, the three
     * edge controls are started, and the arrows are H'10 and H'11 rather
     * than V2's H'0C and H'0D. V2 puts the first seven boxes into state 0
     * and then state 5 instead; neither is here. */
    if (REG8(0x0011A662UL) != 0) {
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);
        (void)hitbox_fill_from_list(0x0006, 0x0007, REG16(0x0011A6C4UL),
                                    REG32(0x0011589AUL));
        panel_strip_draw(0x0006, 0x0007, 0x01);
        edit_panel_track(0x01);
        picker_arrows(0x0010, 0x0011, 0x01);
        picker_cursor(0x03);
        REG8(0x0011A662UL) = 0x00;
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);

    (void)screen_touch();

    queue_edit_screen(0x00);
    picker_arrows(0x0010, 0x0011, 0x00);
    panel_strip_draw(0x0006, 0x0007, 0x00);
    edit_panel_track(0x00);
    width_strip_draw(0x00);
    status_bar_refresh(0x00);
}

/* H'221CC6, screen H'43: the queue as a strip.
 *
 * The block's picture goes into the scratch buffer through the ordinary
 * run-length decoder, the same rectangle is blacked out in the back one so
 * the cursor has somewhere to be drawn, and the rectangle is copied to the
 * front. The corners are constants here rather than the block's own.
 */
void screen_body_43(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00114906UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        bitmap_draw(0x000B, 0x0010, 0x0134, 0x00DB,
                    (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        draw_rect(0x000B, 0x0010, 0x0134, 0x00DB, LCD_FRAME_B, 0x00, 0x01);
        region_copy(0x000B, 0x0010, 0x0134, 0x00DB, 0x0010,
                    LCD_SCRATCH, LCD_FRAME_A);

        picker_cursor(0x01);
        queue_strip_screen(0x01);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) REG8(0x0011A662UL) = 0x00;

    queue_strip_screen(0x00);
}

/* H'221DC8, screens H'46 and H'47: the number keypad.
 *
 * The lay-out is the ordinary block-and-picture one, and after it the
 * keypad's own routine is called once to set the field up. What is extra is
 * the second flag at H'11A662: on H'47, with a queue being built and no
 * queue edit in progress, the pattern strip is put back and its two arrows
 * drawn, and every pass after that the arrows are drawn again.
 */
void screen_body_46(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00114A6CUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        number_keypad_screen(0x01);

        if (REG8(0x0011588EUL) != 0 && REG8(0x00115891UL) == 0) {
            pattern_strip_restore(0x47);
        }

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        if (REG8(0x0011588EUL) != 0 && REG8(0x00115891UL) == 0) {
            picker_strip_restore();
            picker_cursor(0x03);
            picker_arrows(0x000E, 0x000F, 0x01);
        }
        REG8(0x0011A662UL) = 0x00;
    }

    (void)screen_touch();
    number_keypad_screen(0x00);

    if (REG8(0x00115883UL) == 0x47) picker_arrows(0x000E, 0x000F, 0x00);
}

/* H'221058, screen H'2F: another toggle, with one of two pictures depending
 * on the stitch set. */
void screen_body_2F(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00114398UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();

        /* H'221096 and H'2210D4. Both pictures are CONSTANTS -- H'3E759C
         * with the module's configuration byte and H'3E8661 without -- not
         * longwords out of the block. */
        if (STITCH_SET == 0xB4) {
            bitmap_draw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                        REG16(0x0011A66EUL), REG16(0x0011A670UL),
                        (const u8 *)0x003E759CUL, LCD_SCRATCH);
        } else {
            bitmap_draw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                        REG16(0x0011A66EUL), REG16(0x0011A670UL),
                        (const u8 *)0x003E8661UL, LCD_SCRATCH);
        }

        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        (void)setting_toggle_C6(0x01);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)setting_toggle_C6(0x00);
}

/* H'221172, screen H'01: the thread trimmer. The same lay-out as the two
 * settings screens above, with the screen it came from pushed as well. */
void screen_body_01(void)
{
    if (REG8(0x0011A661UL) != 0) {
        /* V1 has no screen stack: screen_stack_push was V2's. */
        setting_screen_lay_out(0x001143F0UL);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)trim_screen();
}

/* H'221274, screen H'32: three lists to choose between.
 *
 * The back buffer is wiped before the picture is unpacked rather than
 * after, which is the other way round from the other menus, and the second
 * and third boxes are greyed on the H'AA stitch set.
 */
void screen_body_32(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00112E7AUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        if (STITCH_SET == 0xAA) hitbox_set_state(0x0002, 0x0003, 0x02, 0);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        item_preview(REG16(0x00FFFEE0UL));
        REG8(0x0011A662UL) = 0x00;
    }

    (void)menu_three_lists();
}

/* H'221362, screens H'33, H'34, H'35 and H'36: the four alphabet screens.
 *
 * One body for four screens, and it tells them apart three times over: H'35
 * and H'36 take their list from H'11A650 and the picture at H'300782, H'33
 * and H'34 from H'11A658 and H'300A47; the pattern strip is put back with
 * H'36 for the first pair and H'34 for the second; and each pair has its own
 * "what has been typed" routine, run on the way in, again when the panel is
 * laid out, and once more every pass.
 *
 * H'34 and H'36 are the two with the queue's arrows in the tail.
 */
static u8 alphabet_pair_a(void)
{
    return (u8)(REG8(0x00115883UL) >= 0x35 && REG8(0x00115883UL) <= 0x36);
}

/* Two bytes of this one are dead and must be: it is only ever asked after
 * alphabet_pair_a has answered no, and the four screens that reach
 * screen_body_33 are H'33 to H'36, so by the time it is called the byte is
 * H'33 or H'34 and the "no" path cannot run. */
static u8 alphabet_pair_b(void)
{
    return (u8)(REG8(0x00115883UL) >= 0x33 && REG8(0x00115883UL) <= 0x34);
}

/* H'221362, screens H'33 and H'34 and H'35 and H'36. */
void screen_body_33(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001130A6UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_FRAME_A);

        /* H'2213C2. The first pair's list is the pointer at H'11A654, not
         * H'11A650. */
        if (REG8(0x00115883UL) == 0x35 || REG8(0x00115883UL) == 0x36) {
            hitbox_fill_from_list(0x0001, 0x0008, REG16(0x0011A6C0UL),
                                  REG32(0x0011A654UL));
            bitmap_draw(0x005E, 0x005E, 0x00E8, 0x00C1,
                        (const u8 *)0x0036E106UL, LCD_FRAME_A);
        } else {
            hitbox_fill_from_list(0x0001, 0x0008, REG16(0x0011A6C0UL),
                                  REG32(0x0011A658UL));
            bitmap_draw(0x005E, 0x005E, 0x00E8, 0x00C1,
                        (const u8 *)0x0036E3CBUL, LCD_FRAME_A);
        }

        hitbox_fill_from_list(0x0009, 0x000C, 0x0001, 0x0011171AUL);
        list_arrows(0x0001, 0x0002, 0x000B, 0x000C, 0x01);
        hitbox_select_current(0x0001, 0x0008);
        status_bar_refresh(0x01);

        if (REG8(0x0011588EUL) != 0) {
            if (REG8(0x00115883UL) == 0x35 || REG8(0x00115883UL) == 0x36) {
                pattern_strip_restore(0x36);
            }
            if (REG8(0x00115883UL) == 0x33 || REG8(0x00115883UL) == 0x34) {
                pattern_strip_restore(0x34);
            }
            hitbox_select_current(0x0013, 0x0014);
        }

        needle_stop_picture();

        if (alphabet_pair_a())      (void)stroke_pick_screen_a(0x01);
        else if (alphabet_pair_b()) (void)stroke_pick_screen_b(0x01);

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    /* H'221544. No panel_strip_choose, and the stroke pass is the two calls
     * written out rather than the press handler run with H'01: H'2215FE is
     * preview_stroke_draw and H'221608 stitch_stroke_toggle, both with the
     * variant the screen pair picks and the toggle's second argument ONE,
     * where the press handler's own first pass uses nought. */
    if (REG8(0x0011A662UL) != 0) {
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);

        hitbox_fill_from_list(0x000D, 0x0012, REG16(0x0011A6C4UL),
                              REG32(0x0011589AUL));
        panel_strip_draw(0x000D, 0x0012, 0x01);
        hitbox_select_current(0x0001, 0x0008);

        if (alphabet_pair_a()) {
            preview_stroke_draw((u16)REG8(0x00FFFEFDUL), 0x01, 0x01);
            stitch_stroke_toggle(0x01, 0x01);
        } else if (alphabet_pair_b()) {
            preview_stroke_draw((u16)REG8(0x00FFFEFDUL), 0x00, 0x01);
            stitch_stroke_toggle(0x00, 0x01);
        }

        if (REG8(0x0011588EUL) != 0) {
            picker_strip_restore();
            picker_cursor(0x03);
            picker_arrows(0x0019, 0x001A, 0x01);
        }

        REG8(0x0011A662UL) = 0x00;
    }

    /* H'22166A. The panel strip is redrawn FIRST in the tail, before the
     * list arrows; V2 does it after screen_touch. */
    panel_strip_draw(0x000D, 0x0012, 0x00);
    list_arrows(0x0001, 0x0002, 0x000B, 0x000C, 0x00);

    if (REG8(0x00115883UL) == 0x36 || REG8(0x00115883UL) == 0x34) {
        picker_arrows(0x0019, 0x001A, 0x00);
    }

    width_strip_draw(0x00);
    status_bar_refresh(0x00);
    screen_touch();

    if (alphabet_pair_a())      (void)stroke_pick_screen_a(0x00);
    else if (alphabet_pair_b()) (void)stroke_pick_screen_b(0x00);

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);
}

/* H'220474, screen H'1C: the motor test. The back buffer is wiped before
 * the picture is unpacked rather than after. */
void screen_body_1C(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113B52UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)variant_screen();
}

/* H'2207CE, screen H'27: the queue's own menu.
 *
 * Box H'0B is greyed either way; on the H'AA stitch set box H'06 goes with
 * it and H'0B is greyed a second time, which changes nothing.
 */
void screen_body_27(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113E18UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        hitbox_set_state(0x000B, 0x000B, 0x02, 0);
        if (STITCH_SET == 0xAA) {
            hitbox_set_state(0x0006, 0x0006, 0x02, 0);
            hitbox_set_state(0x000B, 0x000B, 0x02, 0);
        }

        REG8(0x0011A661UL) = 0x00;
        (void)settings_menu_screen(0x01);
    }

    (void)settings_menu_screen(0x00);
}

/* H'21EDA2, screen H'0C: the needle position, with the two bars beside it.
 *
 * Almost the same as H'0D above -- the box blacked out, the picture
 * unpacked into the scratch buffer, the piece copied across, and the item
 * preview drawn -- but its panel run is H'07 to H'08 rather than H'09 to
 * H'0A, and the fresh panel call is H'01 to H'01 as it is there.
 */
void screen_body_0C(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111B74UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                  REG16(0x0011A66EUL), REG16(0x0011A670UL),
                  LCD_FRAME_B, 0x00, 0x01);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        /* H'21EE62 to H'21EEE0. There is no H'11A662 arm and no
         * item_preview: the five calls V2 puts behind that flag are in
         * THIS arm, and H'11A662 is never written. The boxes come from
         * H'111B62 over the run H'01 to H'08, not from V2's H'115EEC over
         * H'07 to H'08. */
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        hitbox_fill_from_list(0x0001, 0x0008, 0x0001, 0x00111B62UL);
        width_strip_draw(0x01);
        panel_strip_draw(0x0001, 0x0001, 0x01);

        REG8(0x0011A661UL) = 0x00;
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);
    /* H'21EF34. Boxes H'06 and H'07 in the tail, not V2's H'07 and H'08. */
    panel_strip_draw(0x0006, 0x0007, 0x00);
    width_strip_draw(0x00);
    (void)needle_choice_screen();
}



/* H'2217E6, screen H'40: the length and width of one stitch.
 *
 * Two shapes, and bit 2 of H'FFFEE2 picks between them: with it up the
 * screen has both numbers and a picture H'BB wide beside them, and with it
 * down one number and a picture that runs the whole width. H'2189D6 asks
 * the same bit again for the number of boxes to hit-test.
 *
 * H'221800 is BTST #2 on H'FFFEE2 and nothing else. The port had V2's head
 * here: a pattern_is_group call, the answer kept in H'1158BA, and then four
 * arms chosen by H'1158BA and H'FFFEE2 between them. V1 writes H'1158BA
 * nowhere but inside stitch_size_screen -- H'2189F0 and H'218A32 are its
 * only two stores in the whole image -- and it has two arms, not four:
 *
 *   bit 2 up    block H'114554, the picture out of H'11A666, the item
 *               index H'FFFEE0 + H'FFFEFD, drawn H'04..H'BB
 *   bit 2 down  block H'1145BE, the picture the CONSTANT H'384E18, the
 *               item index H'FFFEE0 alone, drawn H'04..H'114
 *
 * Both multiplies are MULXU.W followed by EXTU.L, so the index is taken
 * modulo H'10000 and unsigned on both arms; V2's queue arm sign-extended
 * its own.
 *
 * pattern_is_group was this routine's only caller, and pattern_byte's only
 * caller through it; both are unreachable now and say so.
 */
void screen_body_3F(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src;
        u32 dst = 0x0011A666UL;
        u8 n;

        lcd_buffer_fill(LCD_FRAME_B, 0x00);

        if (REG8(0x00FFFEE2UL) & 0x04) {
            src = 0x00114554UL;
            for (n = 4; n != 0; n--) {
                REG32(dst) = REG32(src);
                src += 4;
                dst += 4;
            }

            image_load(REG32(0x0011A666UL), LCD_SCRATCH);
            bitmap_draw(0x0004, 0x0028, 0x00BB, 0x00C7,
                        (const u8 *)REG32(ITEM_TABLE +
                            (u32)(u16)(ITEM_STRIDE *
                                (u16)((u16)REG16(0x00FFFEE0UL) +
                                      (u16)REG8(0x00FFFEFDUL))) + 0x10),
                        LCD_SCRATCH);
        } else {
            src = 0x001145BEUL;
            for (n = 4; n != 0; n--) {
                REG32(dst) = REG32(src);
                src += 4;
                dst += 4;
            }

            image_load(0x00384E18UL, LCD_SCRATCH);
            bitmap_draw(0x0004, 0x0028, 0x0114, 0x00C7,
                        (const u8 *)REG32(ITEM_TABLE +
                            (u32)(u16)(ITEM_STRIDE *
                                REG16(0x00FFFEE0UL)) + 0x10),
                        LCD_SCRATCH);
        }

        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        hitbox_reset_all();
        REG8(0x0011A661UL) = 0x00;
        stitch_size_screen(0x01);
    }

    stitch_size_screen(0x00);
}

/* H'21ECF4, screen H'0A: the stitch length. The plain block-and-picture
 * shape, with H'214CC2 called once on the way in and once every pass. */
void screen_body_0A(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00111AB0UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        (void)stitch_length_screen(0x01);
    }

    (void)stitch_length_screen(0x00);
}

/* H'22071A, screen H'21: the module's version. Two wiped buffers, one
 * picture at coordinates of its own, and the press that draws the text and
 * waits for the way out. */
void screen_body_21(void)
{
    if (REG8(0x0011A661UL) != 0) {
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        bitmap_draw(0x0008, 0x0013, 0x0024, 0x0025,
                    (const u8 *)0x003A9DB4UL, LCD_FRAME_A);

        REG8(0x0011A661UL) = 0x00;
        (void)module_version_press(0x01);
    }

    (void)module_version_press(0x00);
}

/* H'21D6D2. What a press does on the queue's editing screen, H'44.
 *
 * Two presses in one. The strip of fifteen boxes the queue is shown in is
 * only looked at when the screen's leave check says H'03 and hands back
 * H'77, which is what that strip's press comes back as; anything else falls
 * through to the three keys beside it, H'26 to H'28.
 *
 * On the strip the box pressed is found by the item it carries, the
 * position the cursor is on is deleted, and the strip is filled again --
 * from the box pressed when it is past the first, from the page the walk is
 * on when the first box is a plain one, and from H'11A6C0 when the search
 * came back with nothing. The original writes the same six-call tail out
 * twice, once for each way in; it is written once here.
 *
 * There are TWO keys beside the strip, not three: H'21D7C4 asks touch_hit
 * for H'26 to H'27. H'19 is done -- the list read back out of flash and the
 * screen left for H'27, with H'115891 taken down -- and H'10 writes the
 * list to flash with the busy bit up. V2's H'22320C arm pops the stack,
 * calls display_init and works out H'11A6C0 from H'FFFEE0 and the base
 * index, its H'10 arm renumbers and redraws, and it has an H'0D arm for
 * screen H'46; V1 has none of that, and H'21D848 is the bare exit.
 */
void queue_edit_press(void)
{
    u16 hit[2];

    if (screen_leave_check(&hit[0], 0x00) == 0x03 && hit[0] == KEY_CLR) {
        const u16 box = hitbox_find(0x0001, 0x000F, REG16(0x00FFFEE0UL));
        u16 from;

        /* H'21D71A. The item itself is the guard, not the cursor: entry one
         * is the queue and cannot go. V2 asks queue_entry_delete, whose own
         * first line is a test on H'11A6C0. */
        if (REG16(0x00FFFEE0UL) == 0x0001) return;

        /* H'21D724 calls queue_list_drop, which takes the item out of the
         * one list at H'11A6D2 and answers where it was. V2's
         * queue_entry_delete measures the run, works on three lists and
         * renumbers what is left; none of that is in V1. */
        from = queue_list_drop(REG16(0x00FFFEE0UL));
        if (from == 0) return;

        if ((short)box < 0x0001) {
            hitbox_fill_from_list(0x0001, 0x000F, REG16(0x0011A6C0UL),
                                  ITEM_LIST_OUT);
        } else if ((short)box == 0x0001 && hitbox_kind(0x0002) == 0x02) {
            hitbox_fill_from_list(0x0001, 0x000F, list_page_start(),
                                  ITEM_LIST_OUT);
        } else {
            hitbox_fill_from_list(box, 0x000F, from, ITEM_LIST_OUT);
        }

        /* H'21D78A and H'21D7B0 both branch straight to the epilogue: there
         * is no tail. V2 brings H'11A6C0 down when it has run past the end,
         * rewrites H'FFFEE0 out of the list and lights the box it names. */
        return;
    }

    if (touch_hit(0x0026, 0x0027, &hit[0], &hit[1]) != 0x03) return;

    message_show_held(hit[1]);

    if (hit[0] == 0x0019) {
        /* H'21D61C, which V1 CALLS from here rather than doing inline.
         * The one mem_copy was written out by hand with the address in a
         * comment over it, and display_init_223010 is exactly that one
         * mem_copy, so calling it changes nothing and matches what the
         * original does. */
        display_init_223010();
        screen_switch(0x27, 0x01, 0x00);
        REG8(0x00115891UL) = 0x00;
    } else if (hit[0] == 0x0010) {
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x0011A6D2UL, 0x0057A800UL, 0x0802);
        FLASH_BUSY &= (u8)~0x20;
    }
}

/* H'21E40E. The queue's three screens -- H'30, H'44 and H'45.
 *
 * The same three parts again, over the queue's list at H'11A6D2 rather than
 * a menu. H'44 is the editing screen and the one that differs: it starts
 * the strip at the page the walk is on rather than wherever it was, it
 * pushes the screen it came from and puts up its own three keys, it has no
 * pattern strip beside it, and its press goes to H'21D6D2 above. H'45 is
 * the one with the queue's arrows in the tail.
 */
void screen_body_30(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00112916UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_FRAME_A);

        if (REG8(0x00115883UL) == 0x44) {
            REG16(0x0011A6C2UL) = list_page_start();
        }

        hitbox_fill_from_list(0x0001, 0x000F, REG16(0x0011A6C2UL),
                              ITEM_LIST_OUT);
        hitbox_fill_from_list(0x0016, 0x0019, 0x0001, 0x0011171AUL);

        if (REG8(0x00115883UL) == 0x44) {
            /* V1 has no screen stack: screen_stack_push was V2's.
             *
             * TWO boxes, H'26 and H'27. H'21E4D4 pushes H'0027 as the last
             * of the run; the port had H'28, so the rebuild wrote a third
             * box's list pointer and state that the original leaves alone.
             * The lay-out case could not reach this until the hitbox table
             * pointer in the screen's descriptor block was pinned. */
            hitbox_fill_boxed_from_list(0x0026, 0x0027, 0x0001, 0x00112926UL);
        }

        list_arrows(0x0001, 0x0005, 0x0018, 0x0019, 0x01);
        status_bar_refresh(0x01);

        if (REG8(0x0011588EUL) != 0 && REG8(0x00115883UL) != 0x44) {
            pattern_strip_restore(0x45);
            hitbox_select_current(0x0021, 0x0025);
        }
        needle_stop_picture();

        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);
        hitbox_select_current(0x0001, 0x000F);

        panel_strip_choose();
        hitbox_fill_from_list(0x0010, 0x0015, REG16(0x0011A6C4UL),
                              REG32(0x0011589AUL));
        panel_strip_draw(0x0010, 0x0015, 0x01);

        if (REG8(0x0011588EUL) != 0 && REG8(0x00115883UL) != 0x44) {
            picker_strip_restore();
            picker_cursor(0x03);
            picker_arrows(0x001E, 0x001F, 0x01);
        }
        REG8(0x0011A662UL) = 0x00;

        /* DELETED: the "queue is full" message. V2 puts it up here, testing
         * H'119E9A after zeroing H'11ADB7 -- two different bytes -- and the
         * port translated both to H'11A662, which made the test ask about
         * the byte the line above had just cleared and so could never fire.
         * V1 has no such block at all: H'21E61E zeroes H'11A662 and falls
         * straight through to the two bars at H'21E624, and nothing between
         * H'21E54A and H'21E624 calls message_show. */
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);

    screen_touch();
    if (REG8(0x00115883UL) == 0x44) queue_edit_press();

    panel_strip_draw(0x0010, 0x0015, 0x00);
    list_arrows(0x0001, 0x0005, 0x0018, 0x0019, 0x00);
    if (REG8(0x00115883UL) == 0x45) picker_arrows(0x001E, 0x001F, 0x00);
    width_strip_draw(0x00);
    status_bar_refresh(0x00);
}

/* H'2219BC, H'221740 and H'2205CE, screens H'41, H'31 and H'1F: the three
 * that lay their background out the plain way -- a run-length picture into
 * the scratch buffer, the back buffer wiped, and the rectangle the block
 * names copied forward.
 *
 * The block is four longs at a fixed address, copied into H'11A666 first:
 * the picture, then the three words of the rectangle.
 */
static void plain_screen_lay_out(u32 block)
{
    u32 src = block;
    u32 dst = 0x0011A666UL;
    u8 n;

    for (n = 4; n != 0; n--) {
        REG32(dst) = REG32(src);
        src += 4;
        dst += 4;
    }

    hitbox_reset_all();
    lcd_buffer_fill(LCD_FRAME_B, 0x00);
    image_load(REG32(0x0011A666UL), LCD_SCRATCH);
    region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                REG16(0x0011A66EUL), REG16(0x0011A670UL),
                REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
}

/* H'2219BC, screen H'41: the picker strip on its own.
 *
 * The arm lays the background out itself rather than through
 * plain_screen_lay_out: the four-long descriptor is copied out of H'11475A,
 * the back buffer is wiped before the picture is unpacked (the other way
 * round from H'1F), and the picker is sent to H'FFFF with the cursor shown
 * before the strip is drawn.
 *
 * There is no second flag here. The port carried V2's H'11A662 arm and its
 * picker_cursor(3) over, and gave the two plain passes mode H'03; V1 has
 * neither -- the tail is picker_strip_screen(0) and nothing else, so an
 * unchanged pass draws no strip at all. That is what put colour H'45 all
 * over frame A in every one of the seven cases.
 */
void screen_body_41(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011475AUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        picker_goto(0xFFFF);
        picker_cursor(0x01);
        REG8(0x0011A661UL) = 0x00;
        picker_arrows(0x0012, 0x0013, 0x01);
        picker_strip_screen(0x0001);
    }

    picker_strip_screen(0x0000);
    picker_arrows(0x0012, 0x0013, 0x00);
}

/* H'221740, screen H'31: the hoop moved by hand. The screen it came from is
 * pushed, because the way out is back to it. */
void screen_body_31(void)
{
    if (REG8(0x0011A661UL) != 0) {
        /* V1 has no screen stack: screen_stack_push was V2's. */
        plain_screen_lay_out(0x001144C6UL);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)hoop_nudge_screen();
}

/* H'2205CE, screen H'1F: the module's own settings. The picture is unpacked
 * before the back buffer is wiped, the other way round from H'41 and H'31 --
 * the two do not touch the same buffer, so it makes no difference, but it is
 * what the original does. */
void screen_body_1F(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113C48UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    (void)module_settings_screen();
}

/* H'220B7A, screen H'2B: the three sewing settings with both bars and the
 * width strip beside them.
 *
 * The background comes out of the block as a bitmap, not a run-length
 * picture, and the screen it came from goes into store H'03 -- the same
 * shape as H'2A and H'2C, but with the bars, the strip and the preview
 * drawn over the top, and the flag cleared last rather than first.
 */
void screen_body_2B(void)
{
    if (REG8(0x0011A661UL) != 0) {
        setting_screen_lay_out(0x0011402CUL);
        bar_width((u16)REG8(0x00FFFEE7UL), 0x01, LCD_FRAME_A, 0x03);
        bar_length((u16)REG8(0x00FFFEE4UL), 0x01, LCD_FRAME_A, 0x03);
        width_strip_draw(0x01);
        item_preview(REG16(0x00FFFEE0UL));
        /* H'220CC0. item_preview is the last call in the arm: there is no
         * laying-out pass of the press handler here, where V2 has one. */
        REG8(0x0011A661UL) = 0x00;
    }

    bar_width((u16)REG8(0x00FFFEE7UL), 0x00, LCD_FRAME_A, 0x03);
    bar_length((u16)REG8(0x00FFFEE4UL), 0x00, LCD_FRAME_A, 0x03);
    width_strip_draw(0x00);
    (void)sew_settings_screen(0x00);
}

/* H'220E68, screen H'2D: the needle stop position. The same bitmap
 * background as H'2B, without the store and without anything drawn over
 * it. */
void screen_body_2D(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00114096UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        bitmap_draw(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    (const u8 *)REG32(0x0011A666UL), LCD_SCRATCH);
        draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                  REG16(0x0011A66EUL), REG16(0x0011A670UL),
                  LCD_FRAME_B, 0x00, 0x01);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
        /* H'220F70 and H'220F9E: both passes draw the needle bar, the same
         * two calls screen H'2C makes. The port had neither. */
        bar_needle((u16)REG8(0x00FFFEECUL), 0x01, LCD_FRAME_A, 0x02);
        (void)needle_position_screen(0x01);
    }

    (void)needle_position_screen(0x00);
    bar_needle((u16)REG8(0x00FFFEECUL), 0x00, LCD_FRAME_A, 0x02);
}

/* H'21DD14. What the machine does with a pass: the screen it is on, run.
 *
 * The four things that come first are the same whichever screen it is --
 * the cursor blinked, a parked screen change taken up, a held message given
 * its time, and the panel read -- and then the screen number picks one of
 * seventy-one bodies out of a table of seventy-nine.
 *
 * Two of those four can end the pass early. A message still being held ends
 * it without remembering where the machine is; a settled touch with nothing
 * asked for ends it after remembering. So does a screen number above H'4E,
 * which the table does not cover.
 *
 * Fifty-three screens have their body written so far. The other eighteen fall
 * through the switch and reach the tail, which is not what
 * the original does -- it jumps to a body for every screen it knows -- but
 * is what a partly-written table can do. Each body added takes one more
 * screen out of the default.
 */
void screen_dispatch(void)
{
    picker_cursor(0x04);
    /* H'21DD28. Not in V2, and the C had neither the test nor the routine. */
    if (REG8(0x001158DEUL) != 0) queue_entry_commit();
    if (REG8(0x0011AEE2UL) != 0) screen_restore_pending();

    if (message_hold_done() == 0) return;

    key_scan();

    if (touch_settled() == 0 && REG16(0x0011A6C6UL) == 0xFFFF) {
        REG16(0x00115894UL) = REG16(0x0011A6C6UL);
        return;
    }

    /* H'21DD68. A screen waiting on a message gets its own pass and nothing
     * else: V2 has no such gate here. The exit does not write H'115894. */
    if (REG8(0x00115892UL) == 0) {
        message_wait_screen();
        return;
    }

    if (REG8(0x00115888UL) != 0) {
        foot_switch_screen();
        REG8(0x00115888UL) = 0x00;
    }

    screen_request();
    screen_put_away();

    /* H'21DD9A. Seventy-two screens here, against V2's seventy-eight: the
     * dispatch bounds the number at H'47, V2's at H'4D. The six V2 added are
     * H'48 to H'4D and nothing in this build answers to them, so their
     * bodies are gone with them. See analysis/screens.md. */
    if (REG8(0x00115883UL) <= 0x47) {
        switch (REG8(0x00115883UL)) {
        case 0x02:
        case 0x07:
            screen_body_02();
            break;
        case 0x03:
        case 0x04:
            screen_body_03();
            break;
        case 0x30:
        case 0x44:
        case 0x45:
            screen_body_30();
            break;
        case 0x00:
            screen_body_00();
            break;
        case 0x05:
            screen_body_05();
            break;
        case 0x06:
            screen_body_06();
            break;
        case 0x25:
            screen_body_25();
            break;
        case 0x26:
            screen_body_26();
            break;
        case 0x3E:
            screen_body_3E();
            break;
        case 0x0D:
            screen_body_0D();
            break;
        case 0x0B:
            screen_body_0B();
            break;
        case 0x0E:
            screen_body_0E();
            break;
        case 0x0F:
            screen_body_0F();
            break;
        case 0x39:
            screen_body_39();
            break;
        case 0x3B:
            screen_body_3B();
            break;
        case 0x3C:
            screen_body_3C();
            break;
        case 0x3D:
            screen_body_3D();
            break;
        case 0x19:
            screen_body_19();
            break;
        case 0x1A:
            screen_body_1A();
            break;
        case 0x1B:
            screen_body_1B();
            break;
        case 0x1D:
            screen_body_1D();
            break;
        case 0x1E:
            screen_body_1E();
            break;
        case 0x20:
            screen_body_20();
            break;
        case 0x22:
            screen_body_22();
            break;
        case 0x10:
            screen_body_10();
            break;
        case 0x28:
            screen_body_28();
            break;
        case 0x29:
            screen_body_29();
            break;
        case 0x2A:
            screen_body_2A();
            break;
        case 0x08:
            screen_body_08();
            break;
        case 0x2C:
            screen_body_2C();
            break;
        case 0x2B:
            screen_body_2B();
            break;
        case 0x2D:
            screen_body_2D();
            break;
        case 0x1F:
            screen_body_1F();
            break;
        case 0x31:
            screen_body_31();
            break;
        case 0x41:
            screen_body_41();
            break;
        case 0x38:
            screen_body_38();
            break;
        case 0x37:
            screen_body_37();
            break;
        case 0x24:
            screen_body_24();
            break;
        case 0x23:
            screen_body_23();
            break;
        case 0x09:
            screen_body_09();
            break;
        case 0x11:
            screen_body_11();
            break;
        case 0x12:
            screen_body_12();
            break;
        case 0x13:
            screen_body_13();
            break;
        case 0x14:
            screen_body_14();
            break;
        case 0x15:
            screen_body_15();
            break;
        case 0x16:
            screen_body_16();
            break;
        case 0x2E:
            screen_body_2E();
            break;
        case 0x3A:
            screen_body_3A();
            break;
        case 0x17:
            screen_body_17();
            break;
        case 0x18:
            screen_body_18();
            break;
        case 0x42:
            screen_body_42();
            break;
        case 0x43:
            screen_body_43();
            break;
        case 0x46:
        case 0x47:
            screen_body_46();
            break;
        case 0x2F:
            screen_body_2F();
            break;
        case 0x01:
            screen_body_01();
            break;
        case 0x32:
            screen_body_32();
            break;
        case 0x1C:
            screen_body_1C();
            break;
        case 0x27:
            screen_body_27();
            break;
        case 0x0C:
            screen_body_0C();
            break;
        /* The screen that does the work is H'40 here and H'3F in V2; the
         * slot that does nothing is the other one. The bodies are the same
         * routine -- the code map pairs them -- it is the screen number that
         * moved. analysis/screens.md has both tables. */
        case 0x40:
            screen_body_3F();
            break;
        case 0x0A:
            screen_body_0A();
            break;
        case 0x21:
            screen_body_21();
            break;
        case 0x33:
        case 0x34:
        case 0x35:
        case 0x36:
            screen_body_33();
            break;
        case 0x3F:
            break;              /* its table entry *is* the tail */
        default:
            break;              /* nothing else: the table stops at H'48 */
        }
    }

    REG16(0x00115894UL) = REG16(0x0011A6C6UL);
}

/* ---- going to a pattern by its number ---------------------------------
 * H'20F200, H'215F00, H'23782C and H'21D856. Screens H'46 and H'47 are the
 * keypad the operator types a pattern number into; these four are what turns
 * the typed number into a screen.
 */

/* H'20F200. Which of the three lists holds the pattern whose *number* --
 * the word at offset H'14 of its descriptor, not its position -- is
 * [number], and where in that list it is.
 *
 * The three are looked at in turn: the menu list at H'119E48 and then the
 * two the block pointers at H'11A650 and H'11A658 name. The list that had
 * it goes back through [which], and the position in it is the answer; zero
 * and a null pointer mean none of them did.
 */
/* H'20F200. One list, handed in. V2's takes a pointer instead and fills it
 * in, because V2 searches three lists in turn -- H'11A59C and the two the
 * pointers at H'11A650 and H'11A658 lead to -- and has to say which one it
 * found the number in. V1 searches only what it is given, and both of its
 * callers give it H'119E48. */
u16 list_holding(u16 number, u32 list)
{
    short i;

    for (i = 1; i <= (short)REG16(list); i++) {
        const u32 entry = ITEM_TABLE +
            (u32)(long)(short)(u16)((u16)(REG16(list +
                (u32)(long)(short)(u16)((u16)((u16)i << 1))) * ITEM_STRIDE));

        if (REG16(entry + 0x14) == number) return (u16)i;
    }
    return 0x0000;
}

/* H'215F00. The pattern with that number made current, and the screen that
 * shows its category gone to. Answers zero when no list has it.
 *
 * The address was H'21A46E, which is V2's and in V1 is a key-table arm in
 * the middle of queue_screen; H'215F92, the screen_switch below, is inside
 * this routine's own body and settles it.
 *
 * H'11A6C0 is which page of five the pattern sits on, counted from the
 * first of its own category: the difference rounded down to a multiple of
 * five and put back on. */
u8 goto_pattern_number(u16 number)
{
    const u32 list = 0x00119E48UL;
    u16 at = list_holding(number, list);
    u16 first;
    u8 category;

    if (at == 0) return 0x00;

    category = REG8(ITEM_TABLE +
        (u32)(long)(short)(u16)((u16)(REG16(list +
            (u32)(long)(short)(u16)((u16)(at << 1))) * ITEM_STRIDE)) +
        ITEM_CATEGORY);

    first = first_item_of_category(category, list);
    REG16(0x0011A6C0UL) =
        (u16)((u16)((short)((long)(short)(u16)(at - first) / 5) * 5) + first);
    REG16(0x00FFFEE0UL) =
        REG16(list + (u32)(long)(short)(u16)((u16)(at << 1)));

    /* H'215F92. Always screen H'02. V2 reads the category again and picks
     * H'35 for H'11 and H'33 for H'10, which is why the rebuild was writing
     * H'33 where the original wrote H'02. */
    screen_switch(0x02, 0x01, 0x00);

    return 0x01;
}

/* H'23782C. The ROM's own strtol, and the only place the character-class
 * table at H'23C603 is used from the application.
 *
 * Everything the C library asks of it is here: the leading space skipped,
 * an optional sign, base zero working the prefix out for itself, "0x"
 * allowed when the base is sixteen, and a value that would not fit clamped
 * with H'22 -- ERANGE -- left in H'11EF70.
 *
 * Two details are its own. The class table is indexed by the character
 * *signed*, so anything above H'7F reads below the table; and [endptr] is
 * set back to where the string began not only when no digit was found but
 * also when the value overflowed.
 */
#define CTYPE_TABLE   0x0023C603UL
#define CTYPE_UPPER   0x01
#define CTYPE_ALNUM   0x07
#define CTYPE_DIGIT   0x04
#define CTYPE_SPACE   0x08

static u8 char_class(u8 c)
{
    return REG8(CTYPE_TABLE + (u32)(long)(short)(signed char)c);
}

long str_to_long(const char *nptr, const char **endptr, short base)
{
    const char *p = nptr;
    const char *digits;
    u32 value = 0, acc = 0;
    char sign;

    while (char_class((u8)*p) & CTYPE_SPACE) p++;

    if (*p == '+' || *p == '-') sign = *p++;
    else                        sign = '+';

    if ((short)base < 0 || base == 1 || (short)base > 0x24) {
        if (endptr != 0) *endptr = nptr;
        return 0;
    }

    if (base == 0) {
        if (*p != '0') {
            base = 10;
        } else if (p[1] == 'x' || p[1] == 'X') {
            base = 16;
            p += 2;
        } else {
            base = 8;
        }
    } else if (*p == '0' && base == 16 && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
    }

    while (*p == '0') p++;
    digits = p;

    for (;;) {
        const u8 c = (u8)*p;
        short d;

        if ((char_class(c) & CTYPE_ALNUM) == 0) break;

        if (char_class(c) & CTYPE_DIGIT) {
            d = (short)((short)(signed char)c - 0x30);
        } else if (char_class(c) & CTYPE_UPPER) {
            d = (short)((short)(signed char)(u8)(c | 0x20) - 0x57);
        } else {
            d = (short)((short)(signed char)c - 0x57);
        }

        if (d >= (short)base) break;

        value = (u32)((long)(short)base * (long)acc) + (u32)(long)d;
        if (value < acc) { value = 0xFFFFFFFFUL; break; }
        acc = value;
        p++;
    }

    if (endptr != 0) *endptr = (digits == p) ? nptr : p;

    if (value > 0x7FFFFFFFUL) {
        REG16(0x0011EF70UL) = 0x0022;
        value = 0x7FFFFFFFUL;
        if (endptr != 0) *endptr = nptr;
        return (sign == '+') ? (long)value : (long)0x80000000UL;
    }

    return (sign == '+') ? (long)value : -(long)value;
}

/* The descriptor of a pattern, and the field the keypad draws into. */
static u32 item_entry(u16 pattern)
{
    return ITEM_TABLE +
        (u32)(long)(short)(u16)((u16)(pattern * ITEM_STRIDE));
}

static void number_field_draw(void)
{
    text_draw((const char *)0x001158C2UL, 0x0054, 0x0032, 0x00A1, 0x0043,
              0x0002, 0x00, (const u8 *)0x00114A88UL);
}

/* H'21D856. Screens H'46 and H'47: the keypad.
 *
 * Thirteen boxes. Nought to 9 are the digits -- the value carried is the
 * digit plus H'15, which is its ASCII code less H'15 again -- H'0E rubs one
 * out, H'1A leaves, and H'19 is what acts on what was typed. Four digits at
 * most, and a leading zero is refused because a zero can only be appended
 * to something that is already there.
 *
 * The two screens differ in what H'19 does. On H'47 the number is looked up
 * and, unless the pattern is one of the three kinds that cannot be queued,
 * added to the queue; anywhere else it either goes to the pattern's own
 * screen or, when a queue is being edited, makes room for it in the queue
 * and goes to H'44.
 */
void number_keypad_screen(u8 fresh)
{
    char scratch[6];
    const char *rest = 0;
    u16 value = 0, index = 0;
    u16 length;
    u16 number;
    u8 k;

    for (k = 0; k < 6; k++) scratch[k] = (char)REG8(0x0023C5FCUL + k);

    if (fresh != 0) {
        /* H'21D88C. V2 pushes the screen stack here -- BSR H'21D0FC -- and
         * V1 goes straight to the byte. V1 appears to have no screen stack
         * at all: screen_stack_push, _pop, _depth, _at, _clear and
         * screen_leave_stacks all have no counterpart in the code map, and
         * the two bytes they work through, H'119E9B and H'119E8C, are named
         * eleven and six times in V2 and never in V1. That is a bigger
         * change than this routine and is not made here; what is certain is
         * that this call is not in V1's version of it. */
        REG8(0x0011AFDAUL) = REG8(0x00FFFEFDUL);
        REG8(0x00FFFEFDUL) = 0x00;
        REG16(0x001158C0UL) = 0x0000;
        (void)str_copy((char *)0x001158C2UL, (const char *)0x0023C961UL);
        return;
    }

    /* H'21D8C4. V2 blinks a cursor here first; V1 goes straight to the hit
     * test, which is why every non-fresh case had the rebuild writing
     * H'11B119 and the original leaving it alone. */
    if (touch_hit(0x0001, 0x000D, &value, &index) != 0x03) return;
    message_show_held(index);

    length = (u16)str_length((const char *)0x001158C2UL);

    /* H'21D90C and H'21D972. The box values are V2's less H'1B: the zero key
     * is nought here against V2's H'1B, the digits are 1 to 9 against H'1C
     * to H'24, and the offset to ASCII is H'30 rather than H'15. The two
     * agree on the sum -- H'1B + H'15 is H'30 -- which is the whole of the
     * difference. */
    if (value == 0x0000) {
        /* A zero, which only goes on the end of something. */
        if (length == 0 || (short)length >= 4) return;
        scratch[0] = (char)(value + 0x30);
        scratch[1] = 0;
        (void)str_append((char *)0x001158C2UL, scratch);
        number_field_draw();
        return;
    }

    if ((short)value >= 0x0001 && (short)value <= 0x0009) {
        if ((short)length >= 4) return;
        scratch[0] = (char)(value + 0x30);
        scratch[1] = 0;
        (void)str_append((char *)0x001158C2UL, scratch);
        number_field_draw();
        return;
    }

    if (value == 0x000E) {
        /* One rubbed out: the front of the string copied over itself. */
        if (length == 0) return;
        (void)str_copy_n(scratch, (const char *)0x001158C2UL,
                         (u32)(long)(short)(u16)(length - 1));
        (void)str_copy((char *)0x001158C2UL, scratch);
        number_field_draw();
        return;
    }

    if (value == 0x001A) {
        /* The way out, which is not the same one on the two screens. */
        /* H'21DA64. Neither arm pops a screen stack -- V1 has none -- and
         * the second has no second thought about where to go: V2 tests
         * H'115891 and heads for screen H'44, and V1 always takes the
         * screen in H'11A65F. That test is what had the rebuild writing
         * H'44 where the original wrote H'02.
         *
         * The first arm differs too: V1 parses the typed string again
         * rather than reading a number someone else left in RAM. */
        if (REG8(0x00115883UL) == 0x47) {
            dialog_backdrop_save(0x01);
            if (REG16(0x001158C0UL) != 0) {
                const char *tail = 0;

                (void)goto_pattern_number((u16)str_to_long(
                    (const char *)0x001158C2UL, &tail, 0x000A));
            } else {
                screen_switch(REG8(0x0011A65FUL), 0x01, 0x00);
                REG16(0x0011A6C0UL) = REG16(0x0011A6D0UL);
            }
        } else {
            screen_switch(REG8(0x0011A65FUL), 0x01, 0x00);
            REG16(0x0011A6C0UL) = REG16(0x0011A6D0UL);
        }
        REG8(0x00FFFEFDUL) = REG8(0x0011AFDAUL);
        return;
    }

    if (value != 0x0019) return;
    if (length == 0) return;

    number = (u16)str_to_long((const char *)0x001158C2UL, &rest, 0x000A);

    if (REG8(0x00115883UL) == 0x47) {
        /* Adding to the queue: three kinds of pattern are refused. */
        u16 at = list_holding(number, 0x00119E48UL);
        u16 pattern;

        REG16(0x001158C0UL) = at;
        if (at == 0) return;

        /* V2 also remembers the number in H'119ECC and puts H'11AFDA down
         * here. V1 does neither -- both were showing up as writes the
         * original never made. */
        pattern = REG16(0x00119E48UL +
                         (u32)(long)(short)(u16)((u16)(at << 1)));
        REG16(0x00FFFEE0UL) = pattern;

        /* H'21DB80. Category three is the one refused here; V2 refuses
         * four. The two item numbers either side of it, H'16 and H'17, are
         * the same in both. */
        if (REG8(item_entry(pattern) + ITEM_CATEGORY) != 0x03 &&
            REG16(item_entry(pattern) + 0x14) != 0x0016 &&
            REG16(item_entry(pattern) + 0x14) != 0x0017) {
            (void)queue_add_entry(pattern, 0x0000);
        }
        return;
    }

    /* H'21DBEE. Every other screen goes straight to the pattern. V2 has a
     * whole second arm here, gated on H'115891 and the screen being neither
     * H'44 nor H'30, that sorts patterns by category first. */
    (void)goto_pattern_number(number);
}

/* H'21712C. Screen H'18's press, which is nothing of its own: the common
 * press handler, and then the one way out. */
u8 module_busy_screen(void)
{
    u16 to = 0;

    (void)screen_touch();

    if (screen_leave_check(&to, 0x00) != 0x03) return 0x00;
    if (to != KEY_CLR) return 0x00;

    REG8(0x00FFFEC5UL) = 0x00;
    screen_switch(0x17, 0x01, 0x00);
    return 0x00;
}

/* H'218458. The screen that edits the three live settings and can put them
 * back.
 *
 * There is no lay-out arm: H'218458 goes straight to the hit test, so
 * [fresh] is not read. V2 pushes the screen stack and takes copies of the
 * three into H'11B17A on the way in, and the C had that; V1 keeps no copies
 * and has no H'1A box to put them back from, so the copies would have had
 * nothing to do.
 *
 * The hit test is over TWO boxes, and when it says "nothing" the panel is
 * asked instead -- so the same keys reach it from the glass or from the
 * buttons. The message is shown once, before the box is looked at.
 *
 * Box H'01 is "put the three back", where V2 uses H'7F. Box H'19 stores the
 * pattern's settings and leaves, without popping the stack.
 *
 * The two keys handed straight to the panel are H'73 and H'74, which are
 * V2's H'6E and H'6F plus five -- the same shift every panel key in this
 * build carries. See app_keys.h.
 */
u8 sew_settings_screen(u8 fresh)
{
    u16 value = 0, index;
    u8 r;

    (void)fresh;

    /* [index] is deliberately left as it comes: touch_hit writes it only on
     * a hit, and the screen_leave_check path below reaches
     * message_show_held with whatever the frame held -- which is what
     * H'115896 ends up with, and what the original does. H'21849C loads
     * [ER7+2], the slot touch_hit was given for its out_index, and nothing
     * on this path has written it.
     *
     * It is worth being plain about what that costs on the machine, because
     * it is a fault in the ROM and not only an awkwardness for the
     * comparison. message_show_held hands the value to
     * hitbox_set_state(msg, msg, 1, 0), which indexes the box table by it
     * and stores a state byte at H'12 * msg past the table -- so an
     * uninitialised word becomes a WILD WRITE, far outside any box. With
     * the screen's own table pointer at H'113FD2, V1's H'403C lands on
     * H'10C41A and the rebuild's H'5888 on H'117972; the stride is taken
     * modulo H'10000 and sign-extended, so the first of those is thirty-one
     * thousand bytes BELOW the table. Both builds do it, to different
     * addresses, which is why those two bytes are among the four the three
     * screen_body_2B cases pin. */
    r = touch_hit(0x0001, 0x0002, &value, &index);
    if (r == 0x02) r = screen_leave_check(&value, 0x00);
    if (r != 0x03) return 0x00;

    message_show_held(index);

    if (value == 0x0001) {
        sew_param_b_default_restore();
        sew_param_a_default_restore();
        stitch_width_default_restore();
        return 0x00;
    }

    if (value == 0x0019) {
        pattern_settings_store();
        screen_switch(0x27, 0x01, 0x00);
        return 0x00;
    }

    if ((short)value >= 0x0073 && (short)value <= 0x0074) {
        (void)panel_switch((u8)value, index, 0x01);
    }

    return 0x00;
}

/* H'2185CC. The needle-position screen: a number from H'00 to H'28, four
 * boxes to set it with.
 *
 * SIXTY-NINE instructions against V2's 221, and 63 of them line up. There is
 * no bar: V1 draws nothing at all here, where V2 calls bar_needle twice and
 * works out the mark's limit from the pattern or from H'FFFEED first. There
 * is no queue arm either -- no H'FFFEE2 test anywhere in the routine -- so
 * H'FFFEEC is the only value it edits, and H'11AF95 keeps what it was on the
 * way in.
 *
 * The box numbers are not V2's: the restore is H'84 and it puts H'11AF95
 * back, where V2's H'7F sets the value to the limit. There is no H'1A arm at
 * all, and the H'19 arm does not ask H'110D04 or touch the screen stack --
 * it switches, copies H'11A6C8 into H'11A6C0 and raises H'115890 if the
 * pedal is down.
 *
 * The touch range is H'01 to H'04, not H'05.
 *
 * Both of the C's `H'FFFEEC = H'FFFEEC` self-assignments were in here: V2
 * writes the queue in those arms and the port put the store back on its own
 * source.
 */
u8 needle_position_screen(u8 fresh)
{
    u16 value = 0, index = 0;

    if (fresh != 0) REG8(0x0011AF95UL) = REG8(0x00FFFEECUL);

    if (touch_hit(0x0001, 0x0004, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (value == 0x0017) {
        if (REG8(0x00FFFEECUL) >= 0x28) return 0x00;
        REG8(0x00FFFEECUL) = (u8)(REG8(0x00FFFEECUL) + 1);
        return 0x00;
    }

    if (value == 0x0018) {
        if (REG8(0x00FFFEECUL) == 0) return 0x00;
        REG8(0x00FFFEECUL) = (u8)(REG8(0x00FFFEECUL) - 1);
        return 0x00;
    }

    if (value == 0x0084) {
        REG8(0x00FFFEECUL) = REG8(0x0011AF95UL);
        return 0x00;
    }

    if (value == 0x0019) {
        screen_switch(REG8(0x00115882UL), 0x01, 0x00);
        REG16(0x0011A6C0UL) = REG16(0x0011A6C8UL);
        if (REG8(0x00FFFEC4UL) & 0x01) REG8(0x00115890UL) = 0x01;
    }

    return 0x00;
}

/* H'21678C. The service screen's ten little marks and its two counters.
 *
 * Each mark is one bit of one input port: a three-by-three square filled in
 * colour three when the bit is up and blacked out when it is down, and only
 * drawn when it has changed. The ten remembered values are the words from
 * H'11AF5C up, and [fresh] puts them all to H'FFFF so that the whole lot is
 * drawn again.
 *
 * The tenth is only looked at while H'FFFEC5 is zero. The two counters below
 * are longwords in the settings window: the first shown in minutes, the
 * second as it stands, and each remembered one higher than it is so that the
 * first pass always draws them.
 */
static void service_mark(u32 seen, u16 now, u16 x0, u16 y0, u16 x1, u16 y1)
{
    if (REG16(seen) == now) return;

    draw_rect(x0, y0, x1, y1, LCD_FRAME_A,
              (u8)(now != 0 ? 0x03 : 0x00), 0x01);
    REG16(seen) = now;
}

void service_marks_draw(u8 fresh)
{
    char text[12];

    if (fresh != 0) {
        REG16(0x0011AF6EUL) = 0xFFFF;
        REG16(0x0011AF6CUL) = 0xFFFF;
        REG16(0x0011AF6AUL) = 0xFFFF;
        REG16(0x0011AF68UL) = 0xFFFF;
        REG16(0x0011AF66UL) = 0xFFFF;
        REG16(0x0011AF64UL) = 0xFFFF;
        REG16(0x0011AF62UL) = 0xFFFF;
        REG16(0x0011AF60UL) = 0xFFFF;
        REG16(0x0011AF5EUL) = 0xFFFF;
        REG16(0x0011AF5CUL) = 0xFFFF;
        REG32(0x0011AF70UL) = REG32(0x0057FF82UL) + 1;
        REG32(0x0011AF74UL) = REG32(0x0057FF86UL) + 1;
    }

    service_mark(0x0011AF5CUL, (u16)(u8)(REG8(0x00FFFEC0UL) & 0x04),
                 0x0005, 0x0018, 0x0007, 0x001A);
    service_mark(0x0011AF5EUL, (u16)(u8)(REG8(0x00FFFEC0UL) & 0x02),
                 0x0016, 0x0018, 0x0018, 0x001A);
    service_mark(0x0011AF60UL, (u16)(u8)(REG8(0x00FFFEC0UL) & 0x01),
                 0x0027, 0x0018, 0x0029, 0x001A);
    service_mark(0x0011AF62UL, (u16)(u8)(REG8(0x00FFFEF8UL) & 0x04),
                 0x0034, 0x0018, 0x0036, 0x001A);
    service_mark(0x0011AF64UL, (u16)(u8)(REG8(0x00FFFEF8UL) & 0x08),
                 0x0048, 0x0018, 0x004A, 0x001A);
    service_mark(0x0011AF66UL, (u16)(u8)(REG8(0x00FFFEC1UL) & 0x02),
                 0x0057, 0x0023, 0x0059, 0x0025);
    service_mark(0x0011AF68UL, (u16)(u8)(REG8(0x00FFFEC7UL) & 0x01),
                 0x006E, 0x0023, 0x0070, 0x0025);
    service_mark(0x0011AF6AUL, (u16)(u8)(REG8(0x00FFFEC1UL) & 0x08),
                 0x009B, 0x0023, 0x009D, 0x0025);
    service_mark(0x0011AF6CUL, (u16)(u8)(REG8(0x00FFFEC1UL) & 0x04),
                 0x00B0, 0x0023, 0x00B2, 0x0025);

    if (REG8(0x00FFFEC5UL) != 0) return;

    service_mark(0x0011AF6EUL, (u16)(u8)(REG8(0x00FFFEC4UL) & 0x10),
                 0x011E, 0x00A5, 0x0120, 0x00A7);

    if (REG32(0x0011AF70UL) != REG32(0x0057FF82UL)) {
        REG32(0x0011AF70UL) = REG32(0x0057FF82UL);
        long_to_decimal(REG32(0x0057FF82UL) / 0x3C, text);
        text_draw(text, 0x00F0, 0x009B, 0x0108, 0x00A3, 0x0001, 0x02,
                  (const u8 *)0x00115180UL);
    }

    if (REG32(0x0011AF74UL) != REG32(0x0057FF86UL)) {
        REG32(0x0011AF74UL) = REG32(0x0057FF86UL);
        long_to_decimal(REG32(0x0057FF86UL), text);
        text_draw(text, 0x0100, 0x00B9, 0x0130, 0x00C1, 0x0001, 0x02,
                  (const u8 *)0x00115180UL);
    }
}

/* H'21FE8A, screen H'38: the module's pattern list.
 *
 * The same plain lay-out as H'1F -- the picture unpacked before the back
 * buffer is wiped -- and then the whole of the screen is H'227CD4.
 */
void screen_body_38(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011393CUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    module_pattern_screen();
}

/* H'21FDE4, screen H'37: the module sewing screen.
 *
 * The same plain lay-out as H'1F and H'38, with the block at H'1137A0, and
 * then the whole of the screen is H'227AE0.
 */
void screen_body_37(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001137A0UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    module_sew_screen();
}


/* H'21FD3E, screen H'24: the design turned and mirrored.
 *
 * The same plain lay-out as H'1F, H'37 and H'38, with the block at
 * H'113604, and then the whole of the screen is H'2278FE.
 */
void screen_body_24(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x00113604UL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    module_turn_screen();
}

/* H'21FC98, screen H'23: the module's sewing panel.
 *
 * The same plain lay-out as H'1F, H'24, H'37 and H'38, with the block at
 * H'1135AC, and then the whole of the screen is H'22EBCC.
 */
void screen_body_23(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001135ACUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    module_panel_screen();
}

/* V3 has a screen H'4E as well, behind box ten of the sewing panel: the
 * same plain lay-out with the block at H'11351E and H'227DA8 after it. This
 * build's dispatch table stops at H'4D and has no such arm, so neither the
 * screen nor module_extra_screen is here.
 */


/* H'21FBF2, screen H'16: the module's size and speed settings.
 *
 * The same plain lay-out as the rest of the cluster, with the block at
 * H'11351E, and then the whole of the screen is H'226562.
 */
void screen_body_16(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011351EUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
    }

    module_sizes_screen();
}

/* H'21FB30, screen H'15: where the design sits in the hoop.
 *
 * The same plain lay-out as the rest of the cluster, with the block at
 * H'1133EE, and then the whole of the screen is H'22C392.
 */
void screen_body_15(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001133EEUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        /* H'21FBCC. Boxes three and four are greyed as the screen is laid
         * out; V2 has no such call here and the port had none. */
        hitbox_set_state(0x0003, 0x0004, 0x02, 0);
        REG8(0x0011A661UL) = 0x00;
    }

    module_hoop_screen();
}

/* H'21FA36, screen H'14: the grid of patterns to pick from.
 *
 * Not the plain lay-out the rest of the cluster has: after the picture is
 * loaded a bitmap goes into the corner of the scratch buffer, and once the
 * whole thing has been copied forward box H'0D takes a picture of its own.
 * The block is at H'11320A and the press is H'224FE8.
 */
void screen_body_14(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011320AUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        bitmap_draw(0x0007, 0x0002, 0x0027, 0x0025,
                    (const u8 *)0x003A9AF6UL, LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        hitbox_blit(0x000D, LCD_FRAME_A, 0x003A9CB2UL);
        REG8(0x0011A661UL) = 0x00;
    }

    module_pick_screen();
}

/* H'21F93C, screen H'13: the other grid of patterns to pick from.
 *
 * The same shape as screen H'14's body and the same block at H'11320A, with
 * its own corner bitmap and its own picture for box H'0D. The press is
 * H'224D9C.
 */
void screen_body_13(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011320AUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        bitmap_draw(0x0009, 0x0004, 0x004C, 0x0023,
                    (const u8 *)0x003A9A23UL, LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        hitbox_blit(0x000D, LCD_FRAME_A, 0x003A9BF3UL);
        REG8(0x0011A661UL) = 0x00;
    }

    module_pick_screen_b();
}

/* H'21F85C, screen H'12: which kind of pattern to pick.
 *
 * The plain lay-out with the block at H'1130FE, and then two things the rest
 * of the cluster does not do: box three is put into state H'02 as the screen
 * is laid out, and H'11A662 is raised so that the *next* pass through --
 * this one included -- draws the preview of whatever item H'FFFEE0 holds.
 * The press is H'224C4C.
 */
void screen_body_12(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x001130FEUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        hitbox_set_state(0x0003, 0x0003, 0x02, 0);
        REG8(0x0011A661UL) = 0x00;
        REG8(0x0011A662UL) = 0x01;
    }

    if (REG8(0x0011A662UL) != 0) {
        item_preview(REG16(0x00FFFEE0UL));
        REG8(0x0011A662UL) = 0x00;
    }

    module_kind_screen();
}

/* H'21F3F6, screen H'11: the number pad's own screen.
 *
 * Its lay-out block is at H'11237A, and the picture it loads is not a
 * constant -- it comes from the tenth word of whatever H'11A666 points at.
 * The screen is pushed on the stack as it arrives and the help page drawn
 * over it. The press is H'215E06.
 */
void screen_body_11(void)
{
    if (REG8(0x0011A661UL) != 0) {
        u32 src = 0x0011237AUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        /* V1 has no screen stack: screen_stack_push was V2's. */

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        REG8(0x0011A661UL) = 0x00;
        help_page_draw();
    }

    goto_number_screen();
}

/* H'214A38. Screen H'09's whole screen: a stitch length typed in as a
 * number. Called with one as the screen is laid out and with nought on
 * every pass after.
 *
 * The typed digits live as a string at H'1158A4. Box value H'0E rubs the
 * last one out, H'1A leaves without changing anything, H'19 takes what has
 * been typed, H'14 goes to screen H'0A and puts the string back to its
 * starting text, and everything else is a digit, which is the box value plus
 * H'15. A leading nought is refused and so is a third digit.
 *
 * The ceiling is the constant H'1D. V2 keeps it in H'11B11C, works it out
 * from bus_byte_11 as the screen is laid out and draws it beside the field;
 * none of that is here, and H'11B11C is V2's.
 *
 * The screen stack is not touched: V2 pushes on arrival and pops on both
 * ways out. The laid-out arm draws the length as it stands --
 * int_to_decimal of stitch_length_shown into H'1158A4 -- and that is all;
 * V2 draws the ceiling instead and only draws the length when H'FFFEF7 bit 3
 * is up. There is no cursor_blink.
 *
 * ONE buffer is copied out of H'23C5F0 at the top, not two, and it is the
 * compiler's: it is written over before it is read. The two bytes after it
 * are the one-character string a digit is appended through, which is why the
 * second is set to nought before anything else happens.
 *
 * The touch range is H'01 to H'0E.
 */
void stitch_number_screen(u8 arrived)
{
    char scratch[8];
    char one[2];
    u16 value = 0, index = 0;
    u16 len;
    u8 i;

    for (i = 0; i < 6; i++) scratch[i] = (char)REG8(0x0023C5F0UL + (u32)i);
    one[1] = 0;

    if (arrived != 0) {
        str_copy((char *)0x001158A4UL, (const char *)0x0023C961UL);
        int_to_decimal((short)(u16)stitch_length_shown(),
                       (char *)0x001158A4UL);
        text_draw((const char *)0x001158A4UL, 0x0063, 0x0033, 0x0099, 0x0043,
                  0x0002, 0x00, (const u8 *)0x00114A88UL);
    }

    if (touch_hit(0x0001, 0x000E, &value, &index) != 0x03) return;

    message_show_held(index);
    len = (u16)str_length((const char *)0x001158A4UL);

    if (value == 0x000E) {
        if (len != 0) {
            str_copy_n(scratch, (const char *)0x001158A4UL,
                       (u32)(long)(short)(len - 1));
            str_copy((char *)0x001158A4UL, scratch);
            text_draw((const char *)0x001158A4UL, 0x0063, 0x0033, 0x0099,
                      0x0043, 0x0002, 0x00, (const u8 *)0x00114A88UL);
        }
        return;
    }

    if (value == 0x001A) {
        screen_from_slot(0x01);
        REG8(0x0011A662UL) = 0x01;
        return;
    }

    if (value == 0x0019) {
        const char *end = 0;
        const short typed = (short)str_to_long((const char *)0x001158A4UL,
                                               &end, 0x000A);

        if (typed >= 0x0004 && typed <= 0x001D) {
            stitch_length_choose((u8)typed);
            screen_from_slot(0x01);
            REG8(0x0011A662UL) = 0x01;
        }
        return;
    }

    if (value == 0x0014) {
        screen_switch(0x0A, 0x01, 0x00);
        str_copy((char *)0x001158A4UL, (const char *)0x0023C961UL);
        return;
    }

    one[0] = (char)(u8)((u8)value + 0x15);

    if (len == 0 && (u8)one[0] == 0x30) return;   /* no leading nought */
    if ((short)len > 0x0001) return;              /* and no third digit */

    str_append((char *)0x001158A4UL, one);
    text_draw((const char *)0x001158A4UL, 0x0063, 0x0033, 0x0099, 0x0043,
              0x0002, 0x00, (const u8 *)0x00114A88UL);
}

/* H'21EBFA, screen H'09: the stitch length typed as a number.
 *
 * Its block is at H'115DE2, and unlike the rest of the cluster it clears the
 * back buffer with a filled rectangle rather than a whole-buffer fill before
 * the picture goes in. The box list at H'111A5E fills boxes one to H'0D.
 * H'214A38 is called with one as it lays out and with nought every pass.
 */
void screen_body_09(void)
{
    if (REG8(0x0011A661UL) != 0) {
        /* H'21EC0A: the block is H'111A7C, not V2's H'115DE2, which V1
         * names nowhere. H'21ECCA: the run of boxes filled from the list is
         * H'01 to H'0E, not V2's H'01 to H'0D. */
        u32 src = 0x00111A7CUL;
        u32 dst = 0x0011A666UL;
        u8 n;

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }

        hitbox_reset_all();
        draw_rect(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                  REG16(0x0011A66EUL), REG16(0x0011A670UL),
                  LCD_FRAME_B, 0x00, 0x01);
        image_load(REG32(0x0011A666UL), LCD_SCRATCH);
        region_copy(REG16(0x0011A66AUL), REG16(0x0011A66CUL),
                    REG16(0x0011A66EUL), REG16(0x0011A670UL),
                    REG16(0x0011A66CUL), LCD_SCRATCH, LCD_FRAME_A);
        hitbox_fill_from_list(0x0001, 0x000E, 0x0001, 0x00111A5EUL);
        REG8(0x0011A661UL) = 0x00;
        stitch_number_screen(0x01);
    }

    stitch_number_screen(0x00);
}
