/* The artista 180 application, rebuilt in C: the screens, the hoop, the
 * panel's fields and switches, and its strip.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"
#include "app_keys.h"

/* ---- all ten interrupt slots are now real ------------------------------ */
void isr_sci0_eri(void) __attribute__((interrupt_handler));
/* NOT ENTERED BY ANY CASE, and no case can enter it. The harness turns
 * interrupts off before a routine runs -- the two images are never at the
 * same point in the boot, so one would have its timers going while the
 * other did not -- so no handler is ever taken. The body this hands to is
 * compared directly instead, which is what the _body split is for. */
void isr_sci0_eri(void) { isr_sci0_eri_body(); }

void isr_sci0_txi(void) __attribute__((interrupt_handler));
/* NOT ENTERED BY ANY CASE: interrupts are off, as above. */
void isr_sci0_txi(void) { isr_sci0_txi_body(); }

void isr_sci0_rxi(void) __attribute__((interrupt_handler));
/* NOT ENTERED BY ANY CASE: interrupts are off, as above. */
void isr_sci0_rxi(void) { isr_sci0_rxi_body(); }

/* H'216734. One box, and it goes to screen H'39.
 *
 * THIRTY-FOUR instructions. V2's H'21AE56 asks bit 7 of H'114D7E, pops the
 * screen stack, and switches to whatever the stack then has on top through
 * three more routines. V1 does none of that: H'216774 is MOV.B #H'39 and
 * the switch is unconditional, so the stack is not touched and the machine
 * is not asked whether it is running. */
u8 screen_back_one(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0001, &value, &index) != 0x03) return 0x00;
    message_show_held(index);
    if (value != 0x0001) return 0x00;

    screen_switch(0x0039, 0x01, 0x00);
    return 0x00;
}

/* H'212DBE. A message that goes away when the operator presses its one box.
 *
 * ONE way out, not two. V2 opens with a test of bit 0 of H'FFFEC4 and of
 * whether the thing that put the message up has stopped waiting, and does
 * the same work without a press when both hold; H'212DC2 goes straight to
 * the hit test and has no such arm.
 *
 * Within the one path the differences from V2 are the order -- H'115892
 * goes up before slot four is made current, not after -- that the stack is
 * not popped at all, and that H'115890 goes up on bit 0 of H'FFFEC4 alone,
 * with nothing asked about the stack flag at H'119E8C. */
u8 message_wait_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0001, &value, &index) != 0x03) return 0x00;
    if (value != 0x001A) return 0x00;

    message_show_held(index);
    REG8(0x00115892UL) = 0x01;
    screen_from_slot(0x04);
    REG8(0x0011A662UL) = 0x01;
    message_state_set();
    if (REG8(0x00FFFEC4UL) & 0x01) REG8(0x00115890UL) = 0x01;
    return 0x00;
}

/* H'21850C. The presser-foot pressure, H'00 to H'27, in the byte at
 * H'FFFEEC, with a copy in H'11AF94 for the key that puts it back.
 *
 * Four boxes, not five: H'17 puts one on as far as H'27, H'18 takes one off
 * as far as zero, H'84 puts the copy back, and H'19 leaves. V2 keeps the
 * value in a word at H'11B180, draws it on the balance bar at every change,
 * takes it from and writes it back to flash at H'57B0F3, and has a fifth
 * box H'1A to cancel. None of that is here.
 *
 * The two calls the H'84 and H'19 arms make are H'20158E, which is
 * pattern_default_restore, and H'20127C, which is pattern_settings_store;
 * both are in app_queue.c. */

u8 foot_pressure_screen(u8 first_pass)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) REG8(0x0011AF94UL) = REG8(0x00FFFEECUL);

    if (touch_hit(0x0001, 0x0004, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if (value == 0x0017) {
        if (REG8(0x00FFFEECUL) < 0x28) {
            REG8(0x00FFFEECUL) = (u8)(REG8(0x00FFFEECUL) + 1);
        }
        return 0x00;
    }
    if (value == 0x0018) {
        if (REG8(0x00FFFEECUL) != 0) {
            REG8(0x00FFFEECUL) = (u8)(REG8(0x00FFFEECUL) - 1);
        }
        return 0x00;
    }
    if (value == 0x0084) {
        pattern_default_restore();
        REG8(0x00FFFEECUL) = REG8(0x0011AF94UL);
        return 0x00;
    }
    if (value == 0x0019) {
        pattern_settings_store();
        screen_switch(0x27, 0x01, 0x00);
    }
    return 0x00;
}

/* H'214624. The two boxes at H'1C and H'1D put up or greyed.
 *
 * It draws NOTHING. V2 calls preview_stroke_draw from in here -- once on the
 * press and twice on the release, with H'FFFEFD cleared between them -- and
 * the C had all of that. V1's 180 instructions are four calls to
 * hitbox_set_state and nothing else; the drawing belongs to
 * stroke_pick_screen, which does it on its first pass.
 *
 * The category the pattern has to be in is H'10 for the first table and
 * H'0F for the second, one lower than V2's H'11 and H'10.
 *
 * The routine is written out twice in the original, once per table, and the
 * two halves are the same but for that constant. The record index is widened
 * without sign, unlike every other use of the stitch descriptor table.
 */
void stitch_stroke_toggle(u8 variant, u8 pressed)
{
    const u8 want = (u8)(variant != 0 ? 0x10 : 0x0F);
    const u32 rec = ITEM_TABLE +
        (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL));

    if (REG8(rec + 0x17) != want) {
        if (!(hitbox_kind(0x001C) == 0x05 && pressed == 0)) {
            hitbox_set_state(0x001C, 0x001D, 0x00, 0);
            hitbox_set_state(0x001C, 0x001D, 0x05, 0);
            return;
        }
    }

    if (REG8(rec + 0x17) != want) return;
    if (hitbox_kind(0x001C) != 0x05 && pressed == 0) return;

    hitbox_set_state(0x001C, 0x001D, 0x00, 0);
}

/* H'2158E0. A list of twelve boxes with arrows either side, and a choice
 * that is remembered in H'11AF42.
 *
 * The two arrows scroll the list three at a time, and each is only live
 * when its flag -- H'11A663 up, H'11A664 down -- says there is more list
 * that way. Scrolling puts the lit box out and lights whichever box the
 * choice has moved to afterwards, found by value rather than by index
 * because the boxes have shifted underneath it.
 *
 * Box H'19 goes on to screen H'10 in slot two and H'1A comes back off the
 * stack to H'0E; both forget the choice and both are refused while sewing.
 * Anything else is a choice: the old lit box goes out, the pressed one comes
 * on, and the value less H'25 goes into H'11A6B6. */
u8 pattern_list_screen(void)
{
    u16 value = 0, index = 0;
    u16 box;

    if (touch_hit(0x0001, 0x0010, &value, &index) != 0x03) return 0x00;

    if (value == 0x0017) {
        if (REG8(0x0011A663UL) != 0) {
            message_show_held(index);
            box = hitbox_find(0x0001, 0x000C, REG16(0x0011AF42UL));
            hitbox_set_state(box, box, 0x00, 0);
            REG16(0x0011A6C0UL) =
                hitbox_list_scroll_back(0x0001, 0x000C, 0x0003);
            box = hitbox_find(0x0001, 0x000C, REG16(0x0011AF42UL));
            hitbox_set_state(box, box, 0x01, 0);
        }
        return 0x00;
    }

    if (value == 0x0018) {
        if (REG8(0x0011A664UL) != 0) {
            message_show_held(index);
            box = hitbox_find(0x0001, 0x000C, REG16(0x0011AF42UL));
            hitbox_set_state(box, box, 0x00, 0);
            REG16(0x0011A6C0UL) =
                hitbox_list_scroll_on(0x0001, 0x000C, 0x0003);
            box = hitbox_find(0x0001, 0x000C, REG16(0x0011AF42UL));
            hitbox_set_state(box, box, 0x01, 0);
        }
        return 0x00;
    }

    /* Neither way out asks whether the machine is running, and the second
     * does not pop the stack: H'215A54 and H'215A7E go straight from the
     * message to the switch. */
    if (value == 0x0019) {
        if (REG16(0x0011AF42UL) != 0) {
            message_show_held(index);
            screen_switch(0x10, 0x02, 0x00);
            REG16(0x0011AF42UL) = 0x0000;
        }
        return 0x00;
    }

    if (value == 0x001A) {
        message_show_held(index);
        screen_switch(0x0E, 0x01, 0x00);
        REG16(0x0011AF42UL) = 0x0000;
        return 0x00;
    }

    if (value != REG16(0x0011AF42UL)) {
        if (REG16(0x0011AF42UL) != 0) {
            box = hitbox_find(0x0001, 0x000C, REG16(0x0011AF42UL));
            hitbox_set_state(box, box, 0x00, 0);
        }
        hitbox_set_state(index, index, 0x01, 0);
        REG16(0x0011AF42UL) = value;
        /* H'215AFC is ADD.B #H'CF; V2's H'219ED8 is H'DB. */
        REG8(0x0011A6B6UL) = (u8)((u8)value + 0xCF);
    }
    return 0x00;
}

/* H'215C0A. The help page for whatever H'11A6B6 and H'11A6B7 name, drawn
 * out of one of the two picture tables.
 *
 * Which table, and how long a page is, both follow the configuration byte:
 * the machine with the module reads H'3EB516 with nine parts to a page and
 * the one without reads H'3E9716 with ten, even though the records in both
 * are H'20 bytes of eight longwords. The record number is the page times
 * that stride plus the part, added as a byte with the carry taken into the
 * top half, and then shifted by five to make the offset.
 *
 * A page whose first part is the particular picture at H'35EF9A is one
 * picture for the whole page: it goes into the scratch buffer and is copied
 * across from there, which is what stops it appearing a strip at a time.
 * Otherwise the EIGHT parts go into the eight boxes through H'20F48E.
 *
 * V2 reaches the tables through a lookup routine rather than indexing them,
 * asks whether part one is absent rather than comparing part nought against
 * one picture, and has a ninth part placed by its own width and height so
 * that its bottom right corner lands at H'0112, H'00EA. None of that is in
 * this build. The two halves are written out in full in the original, one
 * per table.
 */
void help_page_draw(void)
{
    const u8  module = (u8)(CONFIG_BLOCK == 0xAA);
    const u32 table  = module ? 0x003EB516UL : 0x003E9716UL;
    const u16 rec = (u16)((u16)((u16)(module ? 9 : 10) * (u16)REG8(0x0011A6B6UL))
                          + (u16)REG8(0x0011A6B7UL));
    const u16 off = (u16)((u16)rec << 5);
    short i;

    if (REG32(table + (u32)(long)(short)off) == 0x0035EF9AUL) {
        const u32 p = REG32(table + (u32)(long)(short)off);

        bitmap_draw(0x0004, 0x0027, 0x0114, 0x00EC,
                    (const u8 *)p, LCD_SCRATCH);
        region_copy(0x0004, 0x0027, 0x0114, 0x00EC, 0x0027,
                    LCD_SCRATCH, LCD_FRAME_A);
        return;
    }

    for (i = 0; i <= 0x0007; i++) {
        const u32 p =
            REG32(table + (u32)(long)(short)(u16)(off + (u16)(i << 2)));

        if (p == 0) continue;
        hitbox_blit((u16)(i + 1), LCD_FRAME_A, p);
    }
}

/* H'217F5C. The beep settings, each a pair of bytes -- on or off, and which
 * of three patterns -- copied out of flash into H'11AF82 to be edited and
 * written back on accept.
 *
 * SEVEN settings, not V2's eight, and every box above them is one lower:
 * boxes 8 and 9 show and set the on/off state where V2 uses 9 and H'0A,
 * box H'0A steps the pattern round where V2 uses H'0B, and the run and the
 * touch range end at H'0B rather than H'0D. The block is H'10 bytes, not
 * H'12.
 *
 * Boxes 1 to 7 pick a setting: the pressed one lights, the last one goes
 * out, and H'1158B6 is pointed at its pair. Box H'0A steps the pattern
 * round 1-2-3 and does not check H'1158B6 first, unlike boxes 8 and 9,
 * which do. H'19 writes the block to flash.
 *
 * There is no screen stack work -- V2 pushes on the way in and pops on both
 * ways out -- and no H'1A box to throw the edit away. On the way in box 5
 * is greyed on the machine with the module, that setting meaning nothing
 * there, and the whole run is put back to state 0 first.
 */
u8 beep_settings_screen(u8 first_pass)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) {
        hitbox_set_state(0x0001, 0x000B, 0x00, 0);
        if (CONFIG_BLOCK == 0xAA) hitbox_set_state(0x0005, 0x0005, 0x02, 0);
        REG16(0x0011AF80UL) = 0x0000;
        mem_copy((u8 *)0x0011AF82UL, (const u8 *)0x0057B0F4UL, 0x0010);
        return 0x00;
    }

    if (touch_hit(0x0001, 0x000B, &value, &index) != 0x03) return 0x00;

    if ((short)index <= 0x0007 && REG16(0x0011AF80UL) != index) {
        const u16 was = REG16(0x0011AF80UL);
        u32 p;

        hitbox_set_state(index, index, 0x01, 0);
        hitbox_set_state(was, was, 0x00, 0);

        p = 0x0011AF82UL + (u32)(long)(short)(u16)((u16)(index << 1));
        REG32(0x001158B6UL) = p;

        if (REG8(p) != 0) {
            hitbox_set_state(0x0008, 0x0008, 0x01, 0);
            hitbox_set_state(0x0009, 0x0009, 0x00, 0);
        } else {
            hitbox_set_state(0x0008, 0x0008, 0x00, 0);
            hitbox_set_state(0x0009, 0x0009, 0x01, 0);
        }

        hitbox_third_mark(0x000A, REG8(REG32(0x001158B6UL) + 1));
        REG16(0x0011AF80UL) = index;
    }

    if (value == 0x0008) {
        const u32 p = REG32(0x001158B6UL);

        if (p != 0) {
            REG8(p) = 0x01;
            hitbox_set_state(0x0008, 0x0008, 0x01, 0);
            hitbox_set_state(0x0009, 0x0009, 0x00, 0);
        }
        return 0x00;
    }

    if (value == 0x0009) {
        const u32 p = REG32(0x001158B6UL);

        if (p != 0) {
            REG8(p) = 0x00;
            hitbox_set_state(0x0008, 0x0008, 0x00, 0);
            hitbox_set_state(0x0009, 0x0009, 0x01, 0);
        }
        return 0x00;
    }

    if (value == 0x000A) {
        REG8(REG32(0x001158B6UL) + 1) =
            (u8)(REG8(REG32(0x001158B6UL) + 1) + 1);
        if (REG8(REG32(0x001158B6UL) + 1) > 0x03) {
            REG8(REG32(0x001158B6UL) + 1) = 0x01;
        }
        hitbox_third_mark(0x000A, REG8(REG32(0x001158B6UL) + 1));
        return 0x00;
    }

    if (value == 0x0019) {
        message_show_held(index);
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x0011AF82UL, 0x0057B0F4UL, 0x10);
        FLASH_BUSY &= (u8)~0x20;
        screen_switch(0x27, 0x01, 0x00);
    }

    return 0x00;
}

/* H'21C488. The pattern strip put back on the screen when one of seven
 * screens is returned to.
 *
 * Four shapes between them, and all four end the same way: the cursor put
 * out, the screen made current, its leave hook run with force, and the two
 * "settling" bytes raised. Anything but those seven screens does nothing at
 * all -- not even the tail.
 *
 * The strip itself is the same four rectangles every time, only the width of
 * the top one moving; what changes is which run of boxes carries the list,
 * which run is handed over with state 4, and where the two arrows are. The
 * H'07 and H'34 shapes also slide a run of boxes along first, which is what
 * makes room for the wider strip. */
void pattern_strip_restore(u8 screen)
{
    if (screen == 0x07 || screen == 0x45) {
        hitbox_set_state(0x001F, 0x0020, 0x00, 0);
        hitbox_set_state(0x000B, 0x000F, 0x04, 0);
        hitbox_run_shift(0x000B, 0x000F, 0x0021);
        hitbox_set_state(0x0021, 0x0025, 0x03, 0);
        draw_rect(0x0006, 0x009D, 0x00DD, 0x009E, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x0029, 0x009F, 0x002C, 0x00C1, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 0x00, 0x01);
        draw_rect(0x0115, 0x009D, 0x013B, 0x00C3, LCD_FRAME_A, 0x02, 0x01);
        hitbox_fill_from_list(0x001A, 0x0020, 0x0001, 0x00111724UL);
        hitbox_set_state(0x0012, 0x0015, 0x04, 0);
        picker_arrows(0x001E, 0x001F, 0x01);
    } else if (screen == 0x34 || screen == 0x36) {
        hitbox_set_state(0x001A, 0x001B, 0x00, 0);
        hitbox_set_state(0x0007, 0x0008, 0x04, 0);
        hitbox_run_shift(0x0007, 0x0008, 0x0013);
        hitbox_set_state(0x0013, 0x0014, 0x03, 0);
        draw_rect(0x0006, 0x009D, 0x00E8, 0x009E, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x0029, 0x009F, 0x002C, 0x00C1, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 0x00, 0x01);
        draw_rect(0x0115, 0x009D, 0x013B, 0x00C3, LCD_FRAME_A, 0x02, 0x01);
        hitbox_fill_from_list(0x0015, 0x001B, 0x0001, 0x00111724UL);
        hitbox_set_state(0x000F, 0x0012, 0x04, 0);
        picker_arrows(0x0019, 0x001A, 0x01);
    } else if (screen == 0x04) {
        hitbox_set_state(0x0024, 0x0025, 0x00, 0);
        hitbox_set_state(0x0010, 0x0014, 0x04, 0);
        draw_rect(0x0006, 0x009D, 0x00E8, 0x009E, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x0029, 0x009F, 0x002C, 0x00C1, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 0x00, 0x01);
        draw_rect(0x0115, 0x009D, 0x013B, 0x00C3, LCD_FRAME_A, 0x02, 0x01);
        hitbox_fill_from_list(0x001F, 0x0025, 0x0001, 0x00111724UL);
        hitbox_set_state(0x001B, 0x001E, 0x04, 0);
        picker_arrows(0x0023, 0x0024, 0x01);
    } else if (screen == 0x47) {
        draw_rect(0x0004, 0x009D, 0x0114, 0x00C3, LCD_FRAME_A, 0x02, 0x01);
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 0x00, 0x01);
        draw_rect(0x0004, 0x00C6, 0x013B, 0x00EC, LCD_FRAME_A, 0x02, 0x01);
        hitbox_fill_from_list(0x000E, 0x0012, 0x0001, 0x00114A7CUL);
    } else {
        return;
    }

    /* H'21C9D6. V2 calls screen_leave here and then stores H'119E84; this
     * build does neither, and the port put that second store on H'11588E,
     * which already had one -- the doubled-store signature. */
    picker_cursor(0x01);
    REG8(0x00115883UL) = screen;
    REG8(0x0011588EUL) = 0x01;
}

/* H'2147A8 and H'2148EE. The two screens that step the stroke number in
 * H'FFFEFD, one per stroke table: H'2147A8 draws from the first and wraps
 * at three, H'2148EE from the second and wraps at H'0F.
 *
 * Entering either puts H'FFFEFD back to nought and draws stroke nought;
 * every pass then calls stitch_stroke_toggle as a release. V2 calls the
 * toggle twice instead, once as a press and once as a release, and the C
 * had that -- H'2147B6 is where V1 clears the byte and H'2147C4 where it
 * draws.
 *
 * Box H'71 steps up and H'70 steps down -- V2's H'6C and H'6B plus five,
 * the same panel-key shift the rest of this build carries. Each rubs the old
 * stroke out before drawing the new one. A press on a greyed box is dropped
 * before the message, so a screen whose pattern is in the wrong category
 * says nothing at all. */
static u8 stroke_pick_screen(u8 first_pass, u8 variant, u8 top)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) {
        REG8(0x00FFFEFDUL) = 0x00;
        preview_stroke_draw(0x0000, variant, 0x01);
    }
    stitch_stroke_toggle(variant, 0x00);

    if (touch_hit(0x001C, 0x001D, &value, &index) != 0x03) return 0x00;
    if (hitbox_kind(index) == 0x05) return 0x00;
    message_show_held(index);

    if (value == 0x0071) {
        preview_stroke_draw((u16)REG8(0x00FFFEFDUL), variant, 0x00);
        if (REG8(0x00FFFEFDUL) < top) {
            const u8 v = (u8)(REG8(0x00FFFEFDUL) + 1);

            REG8(0x00FFFEFDUL) = v;
            preview_stroke_draw((u16)v, variant, 0x01);
        } else {
            REG8(0x00FFFEFDUL) = 0x00;
            preview_stroke_draw(0x0000, variant, 0x01);
        }
        return 0x00;
    }

    if (value == 0x0070) {
        preview_stroke_draw((u16)REG8(0x00FFFEFDUL), variant, 0x00);
        if (REG8(0x00FFFEFDUL) != 0) {
            const u8 v = (u8)(REG8(0x00FFFEFDUL) - 1);

            REG8(0x00FFFEFDUL) = v;
            preview_stroke_draw((u16)v, variant, 0x01);
        } else {
            REG8(0x00FFFEFDUL) = top;
            preview_stroke_draw((u16)top, variant, 0x01);
        }
    }
    return 0x00;
}

u8 stroke_pick_screen_a(u8 first_pass)
{
    return stroke_pick_screen(first_pass, 0x01, 0x03);
}

u8 stroke_pick_screen_b(u8 first_pass)
{
    return stroke_pick_screen(first_pass, 0x00, 0x0F);
}

/* ---- the hoop offsets ---------------------------------------------------
 * H'236B70 and the nine handlers behind H'227FF8. The screen shows how far
 * the hoop has been moved from where the module thinks it is, in millimetres
 * each way, and lets it be nudged.
 *
 * H'100C6A and H'100C6B are the two offsets, kept as signed bytes. H'236B70
 * draws them: the sign is thrown away, the number turned into decimal and
 * given "mm", and the two strings go into the two labels down the left edge.
 *
 * They are NOT halved. V2 divides each by two first -- DIVXS.B #02 in both
 * arms, H'246F4A and H'246F8C -- and reads them from H'104CEA, which is
 * V2's. The C had the halving, and that is what every hoop handler's case
 * was failing on: the right pixels in the wrong place.
 *
 * The original writes the two halves of that out twice over, once for a
 * negative reading and once for a non-negative one, and the negative half
 * runs the quotient through H'2374EE to take the sign off. Both are
 * reproduced: for a non-negative reading the two agree anyway, so the
 * duplication costs nothing but the instructions it is made of.
 */
static void hoop_offset_label(signed char raw, void (*draw)(const char *))
{
    char text[6];
    char suffix[3];

    suffix[0] = 0x6D;   /* "mm" */
    suffix[1] = 0x6D;
    suffix[2] = 0x00;

    if (raw < 0) {
        int_to_decimal((short)(signed char)abs_short((short)raw), text);
    } else {
        int_to_decimal((short)(signed char)raw, text);
    }

    str_append(text, suffix);
    draw(text);
}

void hoop_offsets_draw(void)
{
    hoop_offset_label((signed char)REG8(0x00100C6AUL), text_left_D9);
    hoop_offset_label((signed char)REG8(0x00100C6BUL), text_left_BC);
}

/* H'2367C6 and the seven below it: one nudge of the hoop, one per direction.
 *
 * All eight are the same routine with two constants changed -- the direction
 * code the module is sent in H'115C49, and which of the two offsets moves --
 * and all eight refuse the same one way: the link never went quiet.
 *
 * This said they also refuse when either offset is already further than
 * H'64 from home, with a note on which side of the step the limit is
 * tested. That is V2's, as the comment inside the body says in as many
 * words and as the second copy of this family at H'2367C6 further down says
 * too -- "There is no limit test". Three places describe these eight
 * routines in this tree and this was the one that disagreed with the code.
 *
 * The two copies are ONE body. hoop_nudge here and module_hoop_nudge below
 * both come out at H'22873C in app.sym: identical-code folding collapsed
 * them, so the difference tools/missedcall.py reports on hoop_move_screen
 * -- V1 JSRs the eight named handlers, the C calls this instead -- cannot
 * be observed. Same instructions, same arguments, one address.
 *
 * The direction codes run clockwise from north: 1 N, 2 NE, 3 E, 4 SE, 5 S,
 * 6 SW, 7 W, 8 NW. North is H'100C6B going down, so the second offset counts
 * away from the operator.
 */
static void hoop_nudge(u8 code, signed char dx, signed char dy)
{
    /* H'2367CC. The wait and then straight on: V2 also refuses the nudge
     * when either offset is already further than H'64 from home, and the C
     * had both tests. H'11EEC4 is ASSIGNED H'0C here -- every one of the
     * eight handlers does MOV.B #H'0C then the store -- where V2 ors H'08
     * into whatever is already there. */
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = code;
    REG8(0x0011EEC4UL) = 0x0C;
    link_send_start();

    if (dx != 0) REG8(0x00100C6AUL) = (u8)(REG8(0x00100C6AUL) + dx);
    if (dy != 0) REG8(0x00100C6BUL) = (u8)(REG8(0x00100C6BUL) + dy);

    hoop_offsets_draw();
}

/* H'2369EC. The hoop sent home: message H'0D, two seconds to let it get
 * there, the slot's two stored positions zeroed and then message H'02. Each
 * step waits for the link to go quiet first, and the last wait's answer is
 * thrown away -- there is nothing left to do with it either way. */
static void hoop_reset(void)
{
    REG8(0x00110CC2UL) = 0x00;
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x0D;
    REG8(0x0011EEC4UL) = 0x01;
    link_send_start();
    link_delay(0x07D0);
    if (link_wait_idle() == 0) return;

    /* H'236A2A. Two bytes at a stride of H'0C from H'115907 -- see
     * module_hoop_leave, which is the same routine written twice. */
    REG8(0x00115907UL + (u32)(long)(short)(u16)
         (0x0C * (u16)REG8(0x00115C6EUL))) = 0x00;
    REG8(0x00115908UL + (u32)(long)(short)(u16)
         (0x0C * (u16)REG8(0x00115C6EUL))) = 0x00;
    REG8(0x0011EEC3UL) = 0x02;
    link_send_start();
    (void)link_wait_idle();
}

/* H'227FF8. The nine boxes that move the hoop: eight directions and home.
 *
 * The eight nudges return 0 for the two that only move north and 1 for the
 * rest, which is in the original and looks like nothing more than the order
 * the handlers were written in. Home also leaves for screen H'1F. */
u8 hoop_move_screen(void)
{
    u16 value = 0, index = 0;

    if (touch_hit(0x0001, 0x0009, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    switch ((u16)(value - 1)) {
    case 0x0000: hoop_nudge(0x08, -1, -1); return 0x00;
    case 0x0001: hoop_nudge(0x01,  0, -1); return 0x00;
    case 0x0002: hoop_nudge(0x02,  1, -1); return 0x01;
    case 0x0003: hoop_nudge(0x07, -1,  0); return 0x01;
    case 0x0004: hoop_nudge(0x03,  1,  0); return 0x01;
    case 0x0005: hoop_nudge(0x06, -1,  1); return 0x01;
    case 0x0006: hoop_nudge(0x05,  0,  1); return 0x01;
    case 0x0007: hoop_nudge(0x04,  1,  1); return 0x01;
    case 0x0008:
        hoop_reset();
        screen_switch(0x1F, 0x01, 0x00);
        return 0x01;
    default:
        break;
    }
    return 0x00;
}

/* H'213DD0. Ten categories down one menu, and an eleventh box that only
 * takes the screen change.
 *
 * The same shape as H'213CAC further up, but with the ten handlers written
 * out one per box behind a jump table rather than as a chain of compares.
 * Each is the same four instructions with one constant changed, and the
 * constants are the categories H'04 to H'0D in box order -- one lower than
 * V2's H'05 to H'0E -- so the arithmetic would collapse to "value plus
 * three". It is left as the table it is,
 * because that is what the original holds and a category out of place should
 * be a difference rather than an off-by-one nobody notices.
 *
 * The message and the screen change both happen before the table is reached,
 * so a value the table does not cover still leaves for screen H'02. */
u8 menu_ten_categories(void)
{
    u16 value = 0, index = 0;
    u8  wanted;

    if (touch_hit(0x0001, 0x000A, &value, &index) != 0x03) return 0x00;

    message_show_held(index);
    screen_switch(0x02, 0x01, 0x00);

    switch (value) {
    case 0x0001: wanted = 0x04; break;
    case 0x0002: wanted = 0x05; break;
    case 0x0003: wanted = 0x06; break;
    case 0x0004: wanted = 0x07; break;
    case 0x0005: wanted = 0x08; break;
    case 0x0006: wanted = 0x09; break;
    case 0x0007: wanted = 0x0A; break;
    case 0x0008: wanted = 0x0B; break;
    case 0x0009: wanted = 0x0C; break;
    case 0x000A: wanted = 0x0D; break;
    case 0x000B: return 0x01;   /* nothing to pick: the screen change is all */
    default:     return 0x00;
    }

    REG16(0x0011A6C0UL) = first_item_of_category(wanted, 0x00119E48UL);
    return 0x01;
}

/* ---- the four "pick one of a list" screens ------------------------------
 * H'215FAA, H'21A794, H'21AA1E and H'21AC6A. Four screens with the same
 * skeleton and different handlers hanging off it: on the first pass the
 * screen is pushed and the remembered box cleared, and every pass runs the
 * hit test, lights the box that was pressed, puts the last one out, and then
 * jumps into a table on the box value.
 *
 * The remembered box lives at H'11AF44, H'11AF4A, H'11AF50 and H'11AF56 --
 * six bytes apart, one per screen, in the same order as the routines.
 *
 * They differ in more than their handlers: which values are left out of the
 * lighting (two of them name H'04 and their last box, one takes everything
 * below H'0B), and what the table is indexed by (three by value less one,
 * H'215FAA by value less two). Each is written out with its own guard rather
 * than folded into one parameterised routine, because those differences are
 * exactly the sort a shared skeleton would hide.
 */
static void pick_box_light(u32 state, u16 value)
{
    const u16 was = REG16(state);

    hitbox_set_state(was, was, 0x00, 0);
    hitbox_set_state(value, value, 0x01, 0);
    REG16(state) = value;
}

/* DELETED: pick_take.
 *
 * The port had the four pickers taking their pointer out of the table at
 * H'11B0A8 plus a per-box offset. All four really store an immediate long:
 * H'216276 and the eight beside it, H'21648C and the eight beside it, and
 * H'216660 and the five beside it. H'11B0A8 is read nowhere else in this
 * build.
 */

/* H'216598. The fourth picker: eight boxes, six immediate pointers. */
u8 pick_screen_4(u8 first_pass)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) REG16(PICK4_STATE) = 0x0000;

    if (touch_hit(0x0001, 0x0008, &value, &index) != 0x03) return 0x00;

    if (value != 0x0004 && value != 0x0008 && hitbox_kind(value) != 0x01) {
        pick_box_light(PICK4_STATE, value);
    }

    if ((u16)(value - 1) > 0x0007) return 0x00;

    switch (value) {
    case 0x0001: REG32(PICK4_HELD) = 0x003D62D8UL; break;
    case 0x0002: REG32(PICK4_HELD) = 0x003D771AUL; break;
    case 0x0003: REG32(PICK4_HELD) = 0x003D8310UL; break;
    case 0x0005: REG32(PICK4_HELD) = 0x003D8EC0UL; break;
    case 0x0006: REG32(PICK4_HELD) = 0x003D9C23UL; break;
    case 0x0007: REG32(PICK4_HELD) = 0x003DA70AUL; break;

    case 0x0004:
        if (REG16(PICK4_STATE) == 0) break;
        message_show_held(index);
        REG32(0x00111DD4UL) = REG32(PICK4_HELD);
        screen_remember(0x01);
        screen_switch(0x3A, 0x01, 0x00);
        break;

    case 0x0008:
        message_show_held(index);
        screen_switch(0x39, 0x01, 0x00);
        break;

    default:
        break;
    }
    return 0x00;
}

/* H'2163B8. The third picker: the same shape again, nine immediate
 * pointers, box four the way on and box H'0B the way out. */
u8 pick_screen_3(u8 first_pass)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) REG16(PICK3_STATE) = 0x0000;

    if (touch_hit(0x0001, 0x000B, &value, &index) != 0x03) return 0x00;

    if (value != 0x0004 && value != 0x000B && hitbox_kind(value) != 0x01) {
        pick_box_light(PICK3_STATE, value);
    }

    if ((u16)(value - 1) > 0x000A) return 0x00;

    switch (value) {
    case 0x0001: REG32(PICK3_HELD) = 0x003C9C22UL; break;
    case 0x0002: REG32(PICK3_HELD) = 0x003CAEE1UL; break;
    case 0x0003: REG32(PICK3_HELD) = 0x003CC4AFUL; break;
    case 0x0005: REG32(PICK3_HELD) = 0x003CD526UL; break;
    case 0x0006: REG32(PICK3_HELD) = 0x003CE523UL; break;
    case 0x0007: REG32(PICK3_HELD) = 0x003CF870UL; break;
    case 0x0008: REG32(PICK3_HELD) = 0x003D05C8UL; break;
    case 0x0009: REG32(PICK3_HELD) = 0x003D181FUL; break;
    case 0x000A: REG32(PICK3_HELD) = 0x003D271AUL; break;

    case 0x0004:
        if (REG16(PICK3_STATE) == 0) break;
        message_show_held(index);
        REG32(0x00111DD4UL) = REG32(PICK3_HELD);
        screen_remember(0x01);
        screen_switch(0x3A, 0x01, 0x00);
        break;

    case 0x000B:
        message_show_held(index);
        screen_switch(0x39, 0x01, 0x00);
        break;

    default:
        break;
    }
    return 0x00;
}

/* H'2161A4. The second picker. No screen_stack_push on the first pass --
 * none of the four has one -- and the nine boxes that take a pointer store
 * an IMMEDIATE long rather than reading one out of the table at H'11B0A8,
 * which is what the port had. Box H'0A is the one that looks at the
 * configuration block. Box H'0C, the way out, has no H'110D04 test and no
 * screen_stack_pop. */
u8 pick_screen_2(u8 first_pass)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) REG16(PICK2_STATE) = 0x0000;

    if (touch_hit(0x0001, 0x000C, &value, &index) != 0x03) return 0x00;

    if ((short)value < 0x000B && hitbox_kind(value) != 0x01) {
        pick_box_light(PICK2_STATE, value);
    }

    if ((u16)(value - 1) > 0x000B) return 0x00;

    switch (value) {
    case 0x0001: REG32(PICK2_HELD) = 0x003B6F2CUL; break;
    case 0x0002: REG32(PICK2_HELD) = 0x003B8584UL; break;
    case 0x0003: REG32(PICK2_HELD) = 0x003B9CCDUL; break;
    case 0x0004: REG32(PICK2_HELD) = 0x003BB6B0UL; break;
    case 0x0005: REG32(PICK2_HELD) = 0x003BCF37UL; break;
    case 0x0006: REG32(PICK2_HELD) = 0x003BE187UL; break;
    case 0x0007: REG32(PICK2_HELD) = 0x003BF7C0UL; break;
    case 0x0008: REG32(PICK2_HELD) = 0x003C0CA9UL; break;
    case 0x0009: REG32(PICK2_HELD) = 0x003C1B9EUL; break;

    case 0x000A:
        if (CONFIG_BLOCK == 0xAA) REG32(PICK2_HELD) = 0x003C4683UL;
        else                      REG32(PICK2_HELD) = 0x003C2ED8UL;
        break;

    case 0x000B:
        if (REG16(PICK2_STATE) == 0) break;
        message_show_held(index);
        REG32(0x00111DD4UL) = REG32(PICK2_HELD);
        screen_remember(0x01);
        screen_switch(0x3A, 0x01, 0x00);
        break;

    case 0x000C:
        message_show_held(index);
        screen_switch(0x39, 0x01, 0x00);
        break;

    default:
        break;
    }
    return 0x00;
}

u8 pick_screen_1(u8 first_pass)
{
    u16 value = 0, index = 0;

    /* H'215FB2. No screen_stack_push here, unlike its three siblings.
     * Values 5 and 7 are in the table and do nothing. */
    if (first_pass != 0) REG16(PICK1_STATE) = 0x0000;

    if (touch_hit(0x0001, 0x000B, &value, &index) != 0x03) return 0x00;

    if (value != 0x0004 && value != 0x000B && hitbox_kind(value) != 0x01) {
        pick_box_light(PICK1_STATE, value);
    }

    if ((u16)(value - 2) > 0x0009) return 0x00;

    /* H'21607A and the five beside it store IMMEDIATE longs rather than
     * reading them through the table at H'11B0A8, which is what its three
     * siblings do and what the C had here. The six constants are the
     * screen's own. */
    switch (value) {
    case 0x0002: REG32(PICK1_HELD) = 0x003C5C9FUL; break;
    case 0x0003: REG32(PICK1_HELD) = 0x003C6CC3UL; break;
    case 0x0006: REG32(PICK1_HELD) = 0x003D36F3UL; break;
    case 0x0008: REG32(PICK1_HELD) = 0x003DB764UL; break;
    case 0x0009: REG32(PICK1_HELD) = 0x003DC809UL; break;
    case 0x000A: REG32(PICK1_HELD) = 0x003DD9D0UL; break;

    case 0x0005:                /* in the table, and doing nothing */
    case 0x0007:
        break;

    case 0x0004: {
        const u16 held = REG16(PICK1_STATE);

        message_show_held(index);
        if      (held == 0x0001) screen_switch(0x3B, 0x01, 0x00);
        else if (held == 0x0005) screen_switch(0x3C, 0x01, 0x00);
        else if (held == 0x0007) screen_switch(0x3D, 0x01, 0x00);
        else if (held != 0x0000) {
            REG32(0x00111DD4UL) = REG32(PICK1_HELD);
            screen_switch(0x3A, 0x01, 0x00);
        }
        break;
    }

    case 0x000B:
        /* H'21617C. No H'110D04 test and no screen_stack_pop: the message
         * and the switch, and that is all. */
        message_show_held(index);
        screen_switch(0x0E, 0x01, 0x00);
        break;

    default:
        break;
    }
    return 0x00;
}

/* H'216ECC. The main menu: fifteen boxes, most of them a screen change.
 *
 * Three things happen before the hit test. Two keys held together with a
 * leaving for KEY_CLR clears the panel code, and that runs on every pass.
 * V2 also has a three-input combination that clears the pattern queue out
 * to flash; V1 has nothing of the sort.
 *
 * The panel code is set from the low byte of the box value before the table
 * is reached, so it is set even for a value the table does not cover.
 *
 * Most handlers are the same three instructions -- put the message up, go to
 * a screen -- but the two that lead to H'1F and H'22 pass 0 for "remember"
 * where the rest pass 1, and boxes 3, 4, 9 and 15 put the message up and do
 * nothing else. Box H'0C is the odd one: no message at all, and it toggles
 * bit 7 of H'FFFEC1 with the box's own light.
 *
 * The H'02 return from the hit test -- a release -- is what puts box H'0C
 * back down again. */
static void main_menu_goto(u16 index, u8 screen, u8 remember)
{
    message_show_held(index);
    screen_switch(screen, 0x01, remember);
}

u8 main_menu_screen(void)
{
    u16 value = 0, index = 0;
    u8  hit;

    /* H'216ED0 is the screen_leave_check's own argument setup: the three
     * inputs V2 asks about at H'21B60A -- H'FFFEDB, H'FFFEDC and H'FFFEDD,
     * which clear the pattern queue out to flash and say so -- are not read
     * anywhere in V1's routine. */
    if (screen_leave_check(&value, 0x00) == 0x03 && value == KEY_CLR) {
        REG8(0x00FFFEC5UL) = 0x00;
    }

    hit = touch_hit(0x0001, 0x000F, &value, &index);

    if (hit != 0x03) {
        if (hit == 0x02 && hitbox_kind(0x000C) == 0x01) {
            hitbox_set_state(0x000C, 0x000C, 0x00, 0);
            MACHINE_FLAGS &= (u8)~0x80;
        }
        return 0x00;
    }

    REG8(0x00FFFEC5UL) = (u8)value;

    if ((u16)(value - 1) > 0x000E) return 0x00;

    switch (value) {
    case 0x0001: main_menu_goto(index, 0x18, 0x01); break;
    case 0x0002: main_menu_goto(index, 0x19, 0x01); break;
    case 0x0005: main_menu_goto(index, 0x1D, 0x01); break;
    case 0x0006: main_menu_goto(index, 0x00, 0x01); break;
    case 0x0007: main_menu_goto(index, 0x1C, 0x01); break;
    case 0x0008: main_menu_goto(index, 0x1A, 0x01); break;
    case 0x000A: main_menu_goto(index, 0x1B, 0x01); break;
    case 0x000B: main_menu_goto(index, 0x1E, 0x01); break;

    /* these two do not remember the screen they are leaving */
    case 0x000D: main_menu_goto(index, 0x1F, 0x00); break;
    case 0x000E: main_menu_goto(index, 0x22, 0x00); break;

    case 0x0003:
    case 0x0004:
    case 0x0009:
    case 0x000F:
        message_show_held(index);
        break;

    case 0x000C:
        if (hitbox_kind(0x000C) != 0) break;
        hitbox_set_state(0x000C, 0x000C, 0x01, 0);
        /* bit 7 cleared and set again, which is what the original does */
        MACHINE_FLAGS = (u8)((MACHINE_FLAGS & 0x7F) | 0x80);
        break;

    default:
        break;
    }
    return 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * The three dialogs put up by number: H'48 and H'49 remember the screen
 * first and H'4D does not. Four things have to be clear before any of them
 * will go up.
 *
 * V1 has none of the three screens. Its dispatch stops at H'47 -- see
 * screen_dispatch, where the six V2 added are H'48 to H'4D -- and
 * screen_switch is never called with H'48, H'49 or H'4D anywhere in the
 * image. Nor is the test chain here: H'11588D is named in three places in
 * V1, all of them in the H'21A1xx block, and none of them next to H'115892
 * or H'11A661.
 *
 * Its nine cases named H'218DC0, which it shared with settings_save and
 * which is that routine -- the original there clears the item flags, holds
 * the flash busy and writes the seven strip lists out. They are dropped,
 * and the two calls to this go with it: box eight of the settings menu
 * does nothing in this build, and the other caller, screen_hand_over, is
 * not placed either.
 */
void dialog_show(u16 which)
{
    (void)which;
}

/* H'217BD6. The settings menu: thirteen boxes, ten of them a screen change.
 *
 * Box H'0C is the odd one -- it has no screen number of its own, so the one
 * left in the register from the slot argument is used, which is screen 1.
 * That is in the original and is reproduced; it looks like an omission
 * rather than a choice, but it is what the machine does.
 *
 * Three things the port carried that V1 has not got. The first pass is one
 * store, H'11A662, and no screen_stack_push: H'217BDE is the whole arm.
 * There is no H'119E8A block at all -- V2 writes the settings block out to
 * flash on the way in when that flag is set and says so; H'217BE6 goes
 * straight to the hit test. And box H'0D does not pop the stack: H'217D5A
 * begins with screen_mark_repaint.
 *
 * Box H'08 is settings_save, not V2's dialog; dialog_show is not in this
 * build. */
static void settings_menu_goto(u8 screen)
{
    screen_switch(screen, 0x01, 0x00);
}

u8 settings_menu_screen(u8 first_pass)
{
    u16 value = 0, index = 0;

    if (first_pass != 0) REG8(0x0011A662UL) = 0x01;

    if (touch_hit(0x0001, 0x000D, &value, &index) != 0x03) return 0x00;
    message_show_held(index);

    if ((u16)(value - 1) > 0x000C) return 0x00;

    switch (value) {
    case 0x0001:
        settings_menu_goto(0x44);
        REG8(0x00115891UL) = 0x01;
        REG8(0x001158B4UL) = 0x01;
        break;

    case 0x0002: settings_menu_goto(0x2E); break;
    case 0x0003: settings_menu_goto(0x2B); break;
    case 0x0004: settings_menu_goto(0x29); break;
    case 0x0005: settings_menu_goto(0x2A); break;
    case 0x0006: settings_menu_goto(0x2C); break;
    case 0x0007: settings_menu_goto(0x2F); break;
    case 0x0009: settings_menu_goto(0x28); break;
    case 0x000A: settings_menu_goto(0x31); break;   /* H'217D3C; V2's is H'4A */
    case 0x000C: settings_menu_goto(0x01); break;   /* see above */

    case 0x0008: settings_save(0x00); break;   /* H'217D14 */

    case 0x000B: break;             /* in the table, and doing nothing */

    case 0x000D:
        screen_mark_repaint(REG8(0x00115886UL));
        if (REG8(0x001158B4UL) != 0) {
            screen_switch(REG8(0x00115886UL), 0x01, 0x00);
            REG16(0x0011A6C0UL) = REG16(0x0011A6CEUL);
            REG16(0x0011A6C2UL) = list_page_start();
            REG8(0x001158B4UL) = 0x00;
        } else {
            screen_from_slot(0x03);
        }
        break;

    default:
        break;
    }
    return 0x00;
}

/* H'211152. The little picture at the top left of the screen, and the "F"
 * beside it.
 *
 * A null picture means the box is cleared instead of blitted. The letter is
 * a one-character string in the application's own image at H'23C95F, drawn
 * right-aligned through the small font at H'115500 -- one of the few places
 * anything reads a string constant out of the code region. */
void module_letter_box(u32 picture)
{
    if (picture == 0) {
        draw_rect(0x0048, 0x0002, 0x006A, 0x0024, LCD_FRAME_A, 0x00, 0x01);
    } else {
        bitmap_draw(0x0048, 0x0002, 0x006A, 0x0024,
                    (const u8 *)picture, LCD_FRAME_A);
    }

    text_draw((const char *)0x0023C95FUL, 0x0049, 0x001E, 0x004C, 0x0023,
              0x0001, 0x00, (const u8 *)0x00115500UL);
}

/* ---- the panel fields ---------------------------------------------------
 * H'210DBE. Fourteen little readouts along the top of the screen, each one
 * a few bits of a port latched into its own word at H'11AF20 upwards. A
 * field is only redrawn when its bits have changed since last time, which is
 * what the fourteen words are for.
 *
 * Ten of them keep the value and draw nothing -- the drawing is somebody
 * else's job and the word is only there to be compared against. The other
 * four put a picture in the box at the top left: three index a table of
 * their own by the value, and the fourth picks between two fixed pictures by
 * whether the bit is set at all.
 *
 * Called with [fresh] set, it puts all fourteen words to H'FFFF so that the
 * next pass redraws everything, and draws the picture for [which] out of the
 * icon table instead of doing any of the above.
 */
static void panel_field_plain(u16 v, u32 slot)
{
    if (REG16(slot) != v) REG16(slot) = v;
}

static void panel_field_pic(u16 v, u32 slot, u32 table)
{
    if (REG16(slot) == v) return;
    module_letter_box(REG32(table + (u32)(long)(short)(u16)((u16)(v << 2))));
    REG16(slot) = v;
}

void panel_field_update(u16 which, u8 fresh)
{
    if (fresh != 0) {
        REG16(0x0011AF20UL) = 0xFFFF;
        REG16(0x0011AF22UL) = 0xFFFF;
        REG16(0x0011AF24UL) = 0xFFFF;
        REG16(0x0011AF26UL) = 0xFFFF;
        REG16(0x0011AF28UL) = 0xFFFF;
        REG16(0x0011AF2AUL) = 0xFFFF;
        REG16(0x0011AF2CUL) = 0xFFFF;
        REG16(0x0011AF2EUL) = 0xFFFF;
        REG16(0x0011AF30UL) = 0xFFFF;
        REG16(0x0011AF32UL) = 0xFFFF;
        REG16(0x0011AF34UL) = 0xFFFF;
        REG16(0x0011AF36UL) = 0xFFFF;
        REG16(0x0011AF38UL) = 0xFFFF;
        REG16(0x0011AF3AUL) = 0xFFFF;

        if (which != 0) {
            module_letter_box(REG32(0x001115CEUL +
                (u32)(long)(short)(u16)((u16)(which << 2))));
        } else {
            module_letter_box(0);
        }
        return;
    }

    if (which == 0) return;

    switch (which) {
    case 0x0001:
        panel_field_plain((u16)(REG8(0x00FFFEF5UL) & 0x40), 0x0011AF28UL);
        break;
    case 0x0002:
        panel_field_plain((u16)(REG8(0x00FFFEF6UL) & 0x10), 0x0011AF2AUL);
        break;
    case 0x0003:
        panel_field_plain((u16)(REG8(0x00FFFEF5UL) & 0x10), 0x0011AF2CUL);
        break;
    case 0x0004:
        panel_field_pic((u16)(REG8(0x00FFFEF9UL) & 0x0F),
                        0x0011AF26UL, 0x00111366UL);
        break;
    case 0x0005:
        panel_field_plain((u16)(REG8(0x00FFFEF6UL) & 0x40), 0x0011AF24UL);
        break;
    case 0x0006:
        panel_field_plain((u16)(REG8(0x00FFFEF6UL) & 0x80), 0x0011AF2EUL);
        break;
    case 0x0007:
        panel_field_pic((u16)((u8)(REG8(0x00FFFEF9UL) >> 4) & 0x0F),
                        0x0011AF30UL, 0x0011138EUL);
        break;
    case 0x0008:
        panel_field_pic((u16)(REG8(0x00FFFEF6UL) & 0x0F),
                        0x0011AF22UL, 0x00111342UL);
        break;
    case 0x0009:
        panel_field_plain((u16)(REG8(0x00FFFEF5UL) & 0x08), 0x0011AF32UL);
        break;
    case 0x000A:
        panel_field_plain((u16)(REG8(0x00FFFEF5UL) & 0x80), 0x0011AF34UL);
        break;
    case 0x000C:
        panel_field_pic((u16)(REG8(0x00FFFEF5UL) & 0x03),
                        0x0011AF20UL, 0x00111332UL);
        break;

    /* H'210E7E's key list is 1..H'0A, H'0C, H'4D, H'4F, H'50. V2's last
     * three are H'44, H'46 and H'47; these three are the same fields nine
     * higher, which is how V1 numbers them. */
    case 0x004D: {
        const u16 v = (u16)(REG8(0x00FFFEF5UL) & 0x04);

        if (REG16(0x0011AF36UL) != v) {
            module_letter_box(v != 0 ? 0x003B0691UL : 0x003B0722UL);
            REG16(0x0011AF36UL) = v;
        }
        break;
    }

    case 0x004F:
        panel_field_pic((u16)REG8(0x00FFFEFDUL),
                        0x0011AF38UL, 0x001113AEUL);
        break;
    case 0x0050:
        panel_field_plain((u16)(REG8(0x00FFFEF8UL) & 0x01), 0x0011AF3AUL);
        break;

    default:
        break;
    }
}

/* ---- the panel switches -------------------------------------------------
 * H'211202. Twenty fields of the machine's own state, reached by key, and
 * three things that can be done to each: cleared, stepped on, or read.
 *
 * [clear] wins over [step], and with neither the current value comes back --
 * so the same call reads the field or changes it depending on two flags. A
 * key the table does not know answers H'FFFF, and so does key H'14: its
 * table entry points straight at the "not found" tail, which is how a key
 * that exists is made to look like one that does not.
 *
 * Six of the twenty are a single bit toggled in place. The rest each have
 * their own arithmetic -- a count that wraps at nine, one that wraps at
 * three, one that runs 2,3,4,5 and back to 0 with the configuration byte
 * deciding where it wraps, and so on -- and those are written out one by
 * one because that is what they are.
 *
 * [box] is the second argument: a message number to most of them and a box
 * index to key H'47, which asks whether the box is greyed before it does
 * anything.
 */
/* H'211202, and this block heads the panel-switch family rather than the
 * routine right below it: what it describes is panel_switch, further down,
 * which is what the forty cases naming H'211202 enter. panel_bit and
 * panel_nibble sit in between because the C factored them out; V1 has
 * neither.
 *
 * H'211202 is the prologue -- six pushes -- and H'211212 is where the
 * arguments are read, which is the address this block used to carry.
 *
 * The panel's twenty switch keys, read or stepped.
 *
 * V1 takes three arguments where V2 takes four: both read the box at
 * @(H'0014,ER7) and the step flag at @(H'0017,ER7), and V2 reads a fourth,
 * a clear flag, at @(H'0019,ER7). V1 never reads it, and none of the arms
 * has a clear path -- so a caller that wanted one is doing something else
 * here. Three of them did: see the note at the call sites.
 *
 * The key set differs too. Twenty each, and only H'01 to H'0A agree:
 *
 *     V2  01 02 03 04 05 06 07 08 09 0A    0C 14 44 46 47 49 6E 6F 76 7B
 *     V1  01 02 03 04 05 06 07 08 09 0A 0B 0C 14 4D 50 52 73 74 7B 80
 *
 * V1 has an H'0B V2 has not; the high four moved up by five (V2's 6E, 6F,
 * 76, 7B are V1's 73, 74, 7B, 80, by the code map); and V2's H'44, H'46,
 * H'47, H'49 became H'4D, H'50, H'52. H'7B is in both lists and means
 * different things. analysis/panel_switch.md has the tables.
 */
/* NO V1 ADDRESS. A helper the C made because twelve of panel_switch's arms
 * want the same four instructions; V1 writes each arm out inline behind the
 * jump table at H'211250. The block above is panel_switch's, not this
 * routine's, and reading it as this routine's is how H'211212 came to be
 * claimed here at all -- the group-heading trap tools/missedcall.py's
 * header describes.
 *
 * It follows that tools/constaudit.py's report on this routine is false in
 * both directions: it compares V1's dispatcher at H'211202 against these
 * four instructions, so V1's H'28 -- the H'14 table entries at H'211240,
 * counted in bytes -- reads as missing. */
static u16 panel_bit(u32 port, u8 mask, u8 step)
{
    if (step != 0) {
        REG8(port) ^= mask;
        hold_start(0x0064);
        return 0x0000;
    }
    return (u16)(REG8(port) & mask);
}

/* A nibble that steps round a ring and is read back on its own. The three
 * arms built this way differ only in which nibble, where it wraps, and what
 * it wraps to. */
static u16 panel_nibble(u32 port, u8 high, u16 top, u16 wrap, u16 box, u8 step)
{
    const u8 keep = (u8)(high ? 0x0F : 0xF0);
    u16 v;

    if (step == 0) {
        v = (u16)REG8(port);
        return (u16)(high ? ((u16)(v >> 4) & 0x0F) : (v & 0x0F));
    }
    message_show_held(box);
    v = (u16)REG8(port);
    v = (u16)(high ? ((u16)(v >> 4) & 0x0F) : (v & 0x0F));
    if      (v == top)  v = 0x0000;
    else if (v < wrap)  v = wrap;
    else                v = (u16)(v + 1);
    REG8(port) = (u8)((u8)(REG8(port) & keep) |
                      (u8)(high ? (u8)(v << 4) : (u8)v));
    return 0x0000;
}

u16 panel_switch(u8 key, u16 box, u8 step)
{
    switch (key) {
    /* H'2112A4. V2 singles this one out -- it xors the bit, starts the
     * hold and returns nought rather than the bit. V1 treats it like every
     * other bit key, which is what "key 01 read" wanting H'0040 back
     * was saying. */
    case 0x01: return panel_bit(0x00FFFEF5UL, 0x40, step);
    case 0x02: return panel_bit(0x00FFFEF6UL, 0x10, step);
    case 0x03: return panel_bit(0x00FFFEF5UL, 0x10, step);
    case 0x05: return panel_bit(0x00FFFEF6UL, 0x40, step);
    case 0x06: return panel_bit(0x00FFFEF6UL, 0x80, step);
    case 0x09: return panel_bit(0x00FFFEF5UL, 0x08, step);
    case 0x0A: return panel_bit(0x00FFFEF5UL, 0x80, step);
    case 0x4D: return panel_bit(0x00FFFEF5UL, 0x04, step);

    /* H'2112CE. Nought to nine and round again, no floor. */
    case 0x04: return panel_nibble(0x00FFFEF9UL, 0, 0x0009, 0x0000, box, step);
    /* H'211402. Five wraps to nought, and nought steps to two. */
    case 0x07: return panel_nibble(0x00FFFEF9UL, 1, 0x0005, 0x0002, box, step);
    /* H'21146C. Eight wraps to nought, anything under two becomes two. */
    case 0x08: return panel_nibble(0x00FFFEF6UL, 0, 0x0008, 0x0002, box, step);

    /* H'2115B0. Only the message. */
    case 0x0B:
        message_show_held(box);
        return 0x0000;

    /* H'211392. The bottom two bits of H'FFFEF5, nought to three. */
    case 0x0C:
        if (step == 0) return (u16)(REG8(0x00FFFEF5UL) & 0x03);
        message_show_held(box);
        {
            u16 v = (u16)(REG8(0x00FFFEF5UL) & 0x03);

            v = (u16)((v == 0x0003) ? 0x0000 : (u16)(v + 1));
            REG8(0x00FFFEF5UL) =
                (u8)((u8)(REG8(0x00FFFEF5UL) & 0xFC) | (u8)v);
        }
        return 0x0000;

    /* H'21153E. Held off entirely while the box is kind five, and the bit
     * it toggles is mirrored into H'FFFEFD. */
    case 0x50:
        if (hitbox_kind(box) == 0x05) return 0x0000;
        if (step == 0) return (u16)(REG8(0x00FFFEF8UL) & 0x01);
        REG8(0x00FFFEF8UL) ^= 0x01;
        REG8(0x00FFFEFDUL) = (u8)(REG8(0x00FFFEF8UL) & 0x01);
        hold_start(0x0064);
        return 0x0000;

    /* H'2114BE. A nibble used as a flag: one or nought, and read back as
     * one or nought rather than as the nibble. */
    case 0x52:
        if (step == 0) {
            return (u16)(((REG8(0x00FFFEF6UL) & 0x0F) == 0x01) ? 0x0001
                                                               : 0x0000);
        }
        if ((REG8(0x00FFFEF6UL) & 0x0F) == 0x01) {
            REG8(0x00FFFEF6UL) &= 0xF0;
        } else {
            REG8(0x00FFFEF6UL) = (u8)((REG8(0x00FFFEF6UL) & 0xF0) | 0x01);
        }
        hold_start(0x0064);
        return 0x0000;

    /* H'2115E6 and H'21160C. A counter in H'FFFEEA, down and up, floored at
     * nought and capped at H'0A. */
    case 0x73:
        if (step == 0) return (u16)REG8(0x00FFFEEAUL);
        if (REG8(0x00FFFEEAUL) != 0) {
            REG8(0x00FFFEEAUL) = (u8)(REG8(0x00FFFEEAUL) - 1);
        }
        return 0x0000;

    case 0x74:
        if (step == 0) return (u16)REG8(0x00FFFEEAUL);
        if (REG8(0x00FFFEEAUL) < 0x0A) {
            REG8(0x00FFFEEAUL) = (u8)(REG8(0x00FFFEEAUL) + 1);
        }
        return 0x0000;

    /* H'211634. Bit 5 of H'FFFEF6, and on every screen but H'18 a picture
     * goes with it, chosen from the table at H'1113A6 by the bit. */
    case 0x7B:
        if (step == 0) return (u16)(REG8(0x00FFFEF6UL) & 0x20);
        REG8(0x00FFFEF6UL) ^= 0x20;
        if (REG8(0x00115883UL) != 0x18) {
            const u16 i =
                (u16)((u8)(((u8)(REG8(0x00FFFEF6UL) & 0x20) << 3) |
                           (u8)((REG8(0x00FFFEF6UL) & 0x20) >> 5)) & 0x07);

            bitmap_draw(0x002C, 0x000B, 0x0030, 0x0019,
                        (const u8 *)REG32(0x001113A6UL +
                                          (u32)(long)(short)(u16)(i << 2)),
                        LCD_FRAME_A);
        }
        hold_start(0x0064);
        return 0x0000;

    /* H'2116B4. Raised once and never lowered, and it does not read. */
    case 0x80:
        if (!(REG8(0x00FFFEF8UL) & 0x80)) REG8(0x00FFFEF8UL) |= 0x80;
        return 0x0000;

    /* H'2116CA. H'14 lands on the same H'FFFF the no-match path returns. */
    case 0x14:
    default:
        return 0xFFFF;
    }
}

/* NOT PLACED. Whether anything in a box's list is away from its default,
 * and the little indicator box lit or put out to say so.
 *
 * H'2138A6 is V2's H'217C1A translated, and the translation is wrong: the
 * V1 address holds a BNE in the middle of a four-instruction lamp setter at
 * H'213896. Nothing in V1 calls this -- panel_strip_draw, V2's only caller,
 * ends without it -- and H'1158A4, the byte it carries its answer in, is
 * written in V1 only by the run of eleven MOV.L at H'214A7A..H'214C94,
 * which belongs to another routine. Kept for the reading of V2 it records.
 *
 * The box at [box] carries a list at +H'0C -- a count and then that many
 * words, the low byte of each a panel key. Every key is read through
 * H'211202 and a positive answer means that field has been changed.
 *
 * Which box is the indicator depends on the screen: H'17 on five of them,
 * H'16 on two more and H'0A on four, and on any other screen the routine
 * does nothing at all.
 *
 * The walk happens only when H'11588E says the screen has just been set up.
 * It has two halves. The first runs round the list from one past the last
 * box's value, wrapping at the count, and stops when it comes back to this
 * box's own value -- so a value outside 1..count never stops it. The second
 * walks the boxes from [box] to [last] and asks the same question of each,
 * but only counts an answer when the box has been handed over (style 4).
 *
 * H'1158A4 carries the answer between the walk and the drawing, which is
 * why the drawing can run on a pass that did no walking. Bit 7 of H'FFFEE5
 * decides whether "something changed" lights the box or leaves it alone. */
void panel_any_set(u16 box, u16 last)
{
    const u32 entry = HITBOX_TABLE +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * box);
    const u32 list  = REG32(entry + 0x0C);
    const u16 count = REG16(list);
    const u16 mine  = REG16(entry + 0x08);
    const u16 from  = REG16(HITBOX_TABLE +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * last) + 0x08);
    const u8  screen = REG8(0x00115883UL);
    u16 mark;
    short i;

    if (screen == 0x02 || screen == 0x07 || screen == 0x18 ||
        screen == 0x30 || screen == 0x45) {
        mark = 0x0017;
    } else if (screen >= 0x03 && screen <= 0x04) {
        mark = 0x0016;
    } else if (screen >= 0x33 && screen <= 0x36) {
        mark = 0x000A;
    } else {
        return;
    }

    if (REG8(0x0011588EUL) != 0) {
        REG8(0x0011588EUL) = 0x00;

        for (i = (short)(from + 1); ; i++) {
            if (i > (short)count) i = 0x0001;
            if ((u16)i == mine) break;
            if ((short)panel_switch(REG8(list + (u32)(long)(short)
                    (u16)((u16)i << 1) + 1), 0x0000, 0x00) > 0) {
                REG8(0x001158A4UL) = 0x01;
                goto done;
            }
        }

        for (i = (short)box; i <= (short)last; i++) {
            const u16 v = REG16(HITBOX_TABLE +
                (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i) + 0x08);

            if ((short)panel_switch(REG8(list + (u32)(long)(short)
                    (u16)((u16)(v << 1)) + 1), 0x0000, 0x00) > 0) {
                if (hitbox_style((u16)i) == 0x04) {
                    REG8(0x001158A4UL) = 0x01;
                    goto done;
                }
            }
        }
        REG8(0x001158A4UL) = 0x00;
    }

done:
    if (REG8(0x001158A4UL) != 0 && (REG8(0x00FFFEE5UL) & 0x80)) {
        if (hitbox_kind(mark) == 0x00) hitbox_set_state(mark, mark, 0x01, 0);
    } else {
        if (hitbox_kind(mark) == 0x01) hitbox_set_state(mark, mark, 0x00, 0);
    }
}

/* H'201A74. The first byte of one of the ten-byte records at H'57C6D6, the
 * block settings_save copies out to flash. The index is worked out in
 * sixteen bits and then zero-extended, so a record number past H'1999 wraps
 * rather than running off the end. */
/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere, and H'57C6D6 is V2's record base: V1 keeps the
 * pattern records at H'57D000, ten bytes each.
 */
u8 stitch_record_kind(u16 n)
{
    return REG8(0x0057C6D6UL + (u32)(u16)(10 * n));
}

/* ---- the panel strip ----------------------------------------------------
 * H'21003C. The drawing counterpart of H'211202: one box of the strip along
 * the top of the screen brought up to date from the field it stands for.
 *
 * Four shapes between the twenty handlers. Six are a lamp -- the box lit or
 * put out by whether a bit is set. Five patch a picture into the icon table
 * at the slot the box's own list entry names and then redraw the box, which
 * is how a box with one entry shows one of several pictures. Five grey the
 * box out or bring it back. The last two are one of each with an extra test.
 *
 * Each remembers what it last drew in its own word at H'11AEEC upwards and
 * does nothing when nothing has changed. Entering with [fresh] set puts all
 * fifteen words to H'FFFF and does no drawing at all.
 *
 * H'11A661 and four screen numbers keep the fields underneath from being
 * updated while a screen change is settling.
 *
 * The three flags the stitch descriptor sets -- taken from its word at +H'14
 * -- decide which boxes are greyed: H'16 and H'17 raise one, H'3C to H'3E
 * raise all three, and anything else lowers them.
 */
static void strip_light(u16 box, u32 slot, u16 v)
{
    if (REG16(slot) == v) return;
    hitbox_set_state(box, box, (u8)(v != 0 ? 0x01 : 0x00), 0);
    REG16(slot) = v;
}

/* The box's list entry names a slot in the icon table; the picture is put
 * there and the box drawn again from it. */
static void strip_patch(u16 box, u32 entry, u32 picture)
{
    const u32 at = REG32(entry + 0x0C) +
        (u32)(long)(short)(u16)((u16)(REG16(entry + 0x08) << 1));

    REG32(0x001115CEUL +
          (u32)(long)(short)(u16)((u16)(REG16(at) << 2))) = picture;
    hitbox_redraw_run(box, box);
}

static void strip_picture(u16 box, u32 entry, u32 slot, u16 v, u32 table)
{
    if (REG16(slot) == v) return;
    strip_patch(box, entry,
                REG32(table + (u32)(long)(short)(u16)((u16)(v << 2))));
    REG16(slot) = v;
}

/* H'210782, H'2107DE, H'210838. The same question asked against a
 * remembered word rather than the box's current kind: V1 keeps what it last
 * asked for in [memo] and touches the box only when the answer changes,
 * where V2 re-reads hitbox_kind every time and remembers nothing. */
static void strip_grey_memo(u16 box, u8 want, u32 memo)
{
    const u16 v = (u16)(want ? 0x0001 : 0x0000);

    if (REG16(memo) == v) return;
    hitbox_set_state(box, box, (u8)(v ? 0x05 : 0x00), 0);
    REG16(memo) = v;
}


void panel_strip_box(u8 key, u16 box, u8 fresh)
{
    const u32 entry = HITBOX_TABLE +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * box);
    const u8  screen = REG8(0x00115883UL);
    u16 kind;
    u8  a, b, c;

    /* H'210076. Two screens stand this down; V2 tests H'0C and H'0D too. */
    if (screen != 0x42 && screen != 0x18 && REG8(0x0011A661UL) == 0) {
        panel_field_update(REG16(0x0057B0F0UL), fresh);
    }

    if (fresh != 0) {
        REG16(0x0011AEECUL) = 0xFFFF;
        REG16(0x0011AEEEUL) = 0xFFFF;
        REG16(0x0011AF08UL) = 0xFFFF;
        REG16(0x0011AEF0UL) = 0xFFFF;
        REG16(0x0011AEF2UL) = 0xFFFF;
        REG16(0x0011AEF4UL) = 0xFFFF;
        REG16(0x0011AEF6UL) = 0xFFFF;
        REG16(0x0011AEF8UL) = 0xFFFF;
        REG16(0x0011AEFAUL) = 0xFFFF;
        REG16(0x0011AEFCUL) = 0xFFFF;
        REG16(0x0011AEFEUL) = 0xFFFF;
        REG16(0x0011AF00UL) = 0xFFFF;
        REG16(0x0011AF02UL) = 0xFFFF;
        REG16(0x0011AF04UL) = 0xFFFF;
        REG16(0x0011AF06UL) = 0xFFFF;
        REG16(0x0011AF0AUL) = 0xFFFF;
        REG16(0x0011AF0CUL) = 0xFFFF;
        REG16(0x0011AF0EUL) = 0xFFFF;
        return;            /* the fresh path branches past the tail below */
    }

    kind = REG16(ITEM_TABLE +
        (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL)) + 0x14);

    if (kind == 0x0016) {
        a = 0x01; b = 0x00; c = 0x00;
    } else if (kind == 0x0017) {
        c = 0x01; a = 0x01; b = 0x00;
        REG8(0x00FFFEFDUL) = 0x00;
    } else if ((short)kind >= 0x003C && (short)kind <= 0x003E) {
        b = 0x01; c = 0x01; a = 0x01;
        REG8(0x00FFFEFDUL) = 0x00;
    } else {
        b = 0x00; c = 0x00; a = 0x00;
    }

    switch (key) {
    case 0x01: strip_light(box, 0x0011AEF4UL,
                   (u16)(REG8(0x00FFFEF5UL) & 0x40)); break;
    case 0x02: strip_light(box, 0x0011AEF6UL,
                   (u16)(REG8(0x00FFFEF6UL) & 0x10)); break;
    case 0x03: strip_light(box, 0x0011AEF8UL,
                   (u16)(REG8(0x00FFFEF5UL) & 0x10)); break;
    case 0x05: strip_light(box, 0x0011AEF0UL,
                   (u16)(REG8(0x00FFFEF6UL) & 0x40)); break;
    case 0x06: strip_light(box, 0x0011AEFAUL,
                   (u16)(REG8(0x00FFFEF6UL) & 0x80)); break;
    case 0x09: strip_light(box, 0x0011AEFEUL,
                   (u16)(REG8(0x00FFFEF5UL) & 0x08)); break;
    case 0x0A: strip_light(box, 0x0011AF00UL,
                   (u16)(REG8(0x00FFFEF5UL) & 0x80)); break;

    case 0x04: strip_picture(box, entry, 0x0011AEF2UL,
                   (u16)(REG8(0x00FFFEF9UL) & 0x0F), 0x00111366UL); break;
    case 0x07: strip_picture(box, entry, 0x0011AEFCUL,
                   (u16)((u8)(REG8(0x00FFFEF9UL) >> 4) & 0x0F),
                   0x0011138EUL); break;
    case 0x08: strip_picture(box, entry, 0x0011AEEEUL,
                   (u16)(REG8(0x00FFFEF6UL) & 0x0F), 0x00111342UL); break;
    case 0x0C: strip_picture(box, entry, 0x0011AEECUL,
                   (u16)(REG8(0x00FFFEF5UL) & 0x03), 0x00111332UL); break;
    case 0x4F: strip_picture(box, entry, 0x0011AF04UL,
                   (u16)REG8(0x00FFFEFDUL), 0x001113AEUL); break;

    case 0x4D: {
        const u16 v = (u16)(REG8(0x00FFFEF5UL) & 0x04);

        if (REG16(0x0011AF02UL) != v) {
            strip_patch(box, entry, v != 0 ? 0x003B0691UL : 0x003B0722UL);
            REG16(0x0011AF02UL) = v;
        }
        break;
    }

    case 0x52: {
        const u16 v = (u16)(REG8(0x00FFFEF6UL) & 0x0F);

        if (REG16(0x0011AF08UL) != v) {
            hitbox_set_state(box, box, (u8)(v == 0x0001 ? 0x01 : 0x00), 0);
            REG16(0x0011AF08UL) = v;
        }
        break;
    }

    case 0x12:
        strip_grey_memo(box, (u8)((REG8(0x00FFFEF8UL) & 0x01) || b),
                        0x0011AF0AUL);
        break;
    case 0x13:
        strip_grey_memo(box, (u8)((REG8(0x00FFFEF8UL) & 0x01) || a),
                        0x0011AF0CUL);
        break;
    case 0x14:
        strip_grey_memo(box, (u8)((REG8(0x00FFFEF8UL) & 0x01) || a),
                        0x0011AF0EUL);
        break;

    /* V2's table holds twenty keys and V1's eighteen. V2's H'4C and H'4D
     * are the two it has that this build has not, and their arms go with
     * them. Of the rest, H'01 to H'14 agree by number and four moved:
     * V2's H'44, H'46, H'47 and H'49 are V1's H'4D, H'4F, H'50 and H'52.
     * Every one of the eighteen owns a distinct word in H'11AEEC-H'11AF0E,
     * which is exactly the block the fresh path above sets to H'FFFF. */
    case 0x50:
        if (c != 0) {
            if (hitbox_kind(box) != 0x05) {
                hitbox_set_state(box, box, 0x05, 0);
                REG8(0x00FFFEF8UL) &= (u8)~0x01;
            }
        } else {
            if (hitbox_kind(box) == 0x05) {
                hitbox_set_state(box, box, 0x00, 0);
            }
        }
        if (hitbox_kind(box) == 0x05) goto tail;
        strip_light(box, 0x0011AF06UL, (u16)(REG8(0x00FFFEF8UL) & 0x01));
        break;

    default:
        break;
    }

tail:
    if (REG8(0x00FFFEE2UL) & 0x04) {
        if ((u8)((u8)(REG8(0x00FFFEF9UL) >> 4) & 0x0F) != 0) {
            REG8(0x00FFFEF9UL) &= 0x0F;
        }
    }
}

/* H'20FD16. The whole panel strip brought up to date.
 *
 * With [fresh] set it makes one call with everything zeroed, which is what
 * puts the fifteen remembered words to H'FFFF, and raises H'11588E so that
 * H'2138A6 walks the list next time. Otherwise it runs the boxes from
 * [first] to [last], and for each one works out which panel key that box
 * stands for: the box's own value indexes its list, and the low byte of the
 * word found there is the key.
 *
 * The original copies the whole H'12-byte hitbox entry into a local frame
 * first and reads the value and the list pointer out of the copy. Nothing
 * changes the entry in between, so the copy makes no difference -- but it is
 * what the original does and the fields are read from the copy here too.
 *
 * H'20FD92 is the stack unwound and nothing else: V1 does NOT finish by
 * asking panel_any_set whether anything in the run is away from its
 * default. V2 does, and the port had the call -- which cleared H'11588E
 * behind the queue screen's back, so the pattern strip was never put
 * back. */
void panel_strip_draw(u16 first, u16 last, u8 fresh)
{
    if (fresh != 0) {
        /* H'20FD84. The call and nothing else: V2 raises H'11588E after it
         * and V1 does not. */
        panel_strip_box(0x00, 0x0000, 0x01);
    } else {
        short i;

        for (i = (short)first; i <= (short)last; i++) {
            const u32 e = HITBOX_TABLE +
                (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);
            u16 copy[9];
            u32 list;
            u16 value;
            int n;

            for (n = 0; n < 9; n++) copy[n] = REG16(e + (u32)(2 * n));

            value = copy[4];                              /* the +H'08 field */
            list  = ((u32)copy[6] << 16) | (u32)copy[7];  /* the +H'0C field */

            panel_strip_box(REG8(list +
                (u32)(long)(short)(u16)((u16)(value << 1)) + 1),
                (u16)i, 0x00);
        }
    }
}

/* ---- which strip the screen wears ---------------------------------------
 * H'21A58A. The pattern's category decides which of six lists the panel
 * strip is filled from, and H'11589A remembers which one is up so the work
 * is done once per change rather than once per pass.
 *
 * The category less three indexes a table of twenty-three entries covering
 * seven bodies, so most categories share a strip. Each body is the same
 * four steps -- fill the run from the list, draw it fresh, remember the
 * list, and say the screen wants laying out again -- with its own list, its
 * own run of boxes, and its own idea of which panel bits to put back.
 *
 * The first two bodies are the odd ones. H'21A61A looks at the pattern's
 * own kind first and picks between two lists on that; H'21FE22 is its
 * second half on its own. Both finish by clearing H'FFFEFD when the pedal
 * bit is down, which none of the others do.
 */
static u16 strip_pattern_kind(void)
{
    return REG16(ITEM_TABLE +
        (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL)) + 0x14);
}

static void strip_switch(u16 first, u16 last, u32 list)
{
    hitbox_fill_from_list(first, last, 0x0001, list);
    panel_strip_draw(first, last, 0x01);
    REG32(0x0011589AUL) = list;
    REG8(0x00FFFEFDUL) = 0x00;
    REG8(0x00FFFEF8UL) &= (u8)~0x01;
    REG16(0x0011A6C4UL) = 0x0001;
}

/* H'21A790. This list wants TWO panel bits put back, not six: H'21A7FA and
 * H'21A7FE clear bits 7 and 6 of H'FFFEF6 and that is all. V2 clears four
 * more -- three of them in H'FFFEF5, which V1 does not write here at all --
 * and the C had all six, which is what category H'03 was failing on.
 *
 * It also zeroes the whole of H'FFFEF9, written in the original as "and with
 * H'0F, then and with H'F0", which can only give nothing. */
static void strip_switch_eef8(void)
{
    hitbox_fill_from_list(0x0010, 0x0015, 0x0001, 0x0057B024UL);
    panel_strip_draw(0x0010, 0x0015, 0x01);
    REG32(0x0011589AUL) = 0x0057B024UL;
    REG8(0x00FFFEF9UL) = (u8)((u8)(REG8(0x00FFFEF9UL) & 0x0F) & 0xF0);
    REG8(0x00FFFEF6UL) &= (u8)~0x80;
    REG8(0x00FFFEF6UL) &= (u8)~0x40;
    REG16(0x0011A6C4UL) = 0x0001;
}

static void strip_pedal_settle(void)
{
    if (REG8(0x00FFFEFDUL) != 0 && !(REG8(0x00FFFEF8UL) & 0x01)) {
        REG8(0x00FFFEFDUL) = 0x00;
    }
}

/* H'21A58A. Which strip the panel shows, chosen by the item's category.
 *
 * The category is taken two off, not three, and the table has twenty entries
 * rather than twenty-three: H'21A5AE is ADD.B #H'FE and CMP.B #H'13 where V2
 * has ADD.B #H'FD and CMP.B #H'16. So the whole dispatch was one category
 * out, and categories H'02 and H'15 fell off opposite ends.
 *
 * The groupings themselves came across correctly -- V1's twenty entries land
 * on seven handlers in exactly the pattern the switch below has -- which is
 * why this reads as a working routine that answers every question about the
 * wrong item. */
void panel_strip_choose(void)
{
    const u8 idx = (u8)(REG8(ITEM_TABLE +
        (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL)) + 0x17) + 0xFE);

    if (idx > 0x13) return;

    switch (idx) {
    case 0x00:
        if (strip_pattern_kind() != 0x0016 &&
            strip_pattern_kind() != 0x0017) {
            if (REG32(0x0011589AUL) != 0x0057B002UL) {
                strip_switch(0x0010, 0x0015, 0x0057B002UL);
            }
        }
        if (strip_pattern_kind() == 0x0016 ||
            strip_pattern_kind() == 0x0017) {
            if (REG32(0x0011589AUL) != 0x0057B024UL) strip_switch_eef8();
            strip_pedal_settle();
        }
        break;

    case 0x01:
        if (REG32(0x0011589AUL) != 0x0057B024UL) strip_switch_eef8();
        strip_pedal_settle();
        break;

    case 0x02: case 0x04: case 0x05: case 0x07:
    case 0x08: case 0x0A: case 0x0C:
        if (REG32(0x0011589AUL) != 0x0057B046UL) {
            strip_switch(0x0010, 0x0015, 0x0057B046UL);
        }
        break;

    case 0x03: case 0x06: case 0x09: case 0x0B:
        if (REG32(0x0011589AUL) != 0x0057B0ACUL) {
            strip_switch(0x0010, 0x0015, 0x0057B0ACUL);
        }
        break;

    case 0x0D: case 0x0E:
        if (REG32(0x0011589AUL) != 0x0057B08AUL) {
            hitbox_fill_from_list(0x000D, 0x0012, 0x0001, 0x0057B08AUL);
            panel_strip_draw(0x000D, 0x0012, 0x01);
            REG32(0x0011589AUL) = 0x0057B08AUL;
            REG8(0x00FFFEFDUL) = 0x00;
            REG8(0x00FFFEF9UL) &= 0x0F;
            REG8(0x00FFFEF8UL) &= (u8)~0x01;
            REG16(0x0011A6C4UL) = 0x0001;
        }
        break;

    case 0x0F: case 0x10: case 0x11: case 0x12:
        if (REG32(0x0011589AUL) != 0x0057B068UL) {
            strip_switch(0x0019, 0x001E, 0x0057B068UL);
        }
        break;

    case 0x13:
        if (REG32(0x0011589AUL) != 0x0057B0CEUL) {
            /* this one puts the two bits back before it fills, not after */
            REG8(0x00FFFEFDUL) = 0x01;   /* H'21AA16; V3 writes nought */
            REG8(0x00FFFEF8UL) &= (u8)~0x01;
            hitbox_fill_from_list(0x0019, 0x001E, 0x0001, 0x0057B0CEUL);
            panel_strip_draw(0x0019, 0x001E, 0x01);
            REG32(0x0011589AUL) = 0x0057B0CEUL;
            REG16(0x0011A6C4UL) = 0x0001;
        }
        break;

    default:
        break;
    }
}

/* H'21528C. Seven pictures to choose between, and four keys that are not
 * pictures at all.
 *
 * The screen answers a press or, failing that, a screen change asked for
 * elsewhere -- H'21A542 writes its answer into the same local the hit test
 * uses, so one key search covers both. The keys are searched rather than
 * indexed, and the handlers are stored back to front behind H'21531A, the
 * same reversed-table idiom the service dispatcher uses.
 *
 * TWELVE keys here, not thirteen, and not the same twelve: the pictures are
 * H'2A to H'30 where V2 has H'88 to H'8E, the two further panel keys are
 * H'73 and H'74 where V2 has H'6E and H'6F, and V2's H'0B -- which
 * remembers this screen and goes to H'3F -- is not in V1's table at all.
 * The hit test runs to box H'0A, not H'0B.
 *
 * Each picture arm draws TWO bitmaps, not one: its own into the box on the
 * left and a second into a box on the right, and then paints a small
 * rectangle out between them. H'30, the last, is the odd one -- its second
 * bitmap starts two pixels further left and it paints no rectangle. Each
 * leaves its own number in the bottom three bits of H'FFFEFA; the first ands
 * those bits away and ors nothing back, which is the only reason it reads as
 * a separate case rather than as "or with zero".
 *
 * Four keys hand straight to the panel as a step, and the low byte of the
 * box value is the panel key -- so the same word is both the box's value
 * here and a key over there.
 */
/* NO V1 ADDRESS: a helper the C made for six arms V1 writes out inline, so
 * the addresses below are citations of those arms and not a claim about
 * where this routine is.
 *
 * The store to H'FFFEFA is V1's, written out once per arm rather than
 * factored: H'215018 masks with H'F8 and stores with no OR at all, which is
 * the code-nought arm, H'2150A2 masks and ORs H'01, and so on through the
 * six. tools/storeaudit.py reports this as a store the C makes and V1 does
 * not, which is its second kind of false report -- the store is in the
 * CALLER in V1 because V1 has no such helper. */
static void picture_choice(u16 index, u32 picture, u32 second, u8 code)
{
    message_show_held(index);
    bitmap_draw(0x0045, 0x0057, 0x0086, 0x0098,
                (const u8 *)picture, LCD_FRAME_A);
    bitmap_draw(0x00E3, 0x0057, 0x00F7, 0x0093,
                (const u8 *)second, LCD_FRAME_A);
    draw_rect(0x00E1, 0x0088, 0x00E2, 0x008E, LCD_FRAME_A, 0, 0);
    REG8(0x00FFFEFAUL) = (u8)((u8)(REG8(0x00FFFEFAUL) & 0xF8) | code);
}

u8 picture_choice_screen(void)
{
    u16 value = 0, index;
    u8  hit = touch_hit(0x0001, 0x000A, &value, &index);

    if (hit != 0x03) hit = screen_leave_check(&value, 0x00);
    if (hit != 0x03) return 0x00;

    switch (value) {
    case 0x0008:
    case 0x000C:
    case 0x0073:
    case 0x0074:
        (void)panel_switch((u8)value, index, 0x01);
        break;

    case 0x001A:
        /* H'21534E. No H'110D04 gate, no pop, and slot one is made current
         * rather than a screen switched to: V2 does all three. */
        message_show_held(index);
        screen_from_slot(0x01);
        REG8(0x0011A662UL) = 0x01;
        break;

    case 0x002A: picture_choice(index, 0x003B1ECAUL, 0x003B26BEUL, 0); break;
    case 0x002B: picture_choice(index, 0x003B1FFEUL, 0x003B272DUL, 1); break;
    case 0x002C: picture_choice(index, 0x003B2125UL, 0x003B27CEUL, 2); break;
    case 0x002D: picture_choice(index, 0x003B2232UL, 0x003B2873UL, 3); break;
    case 0x002E: picture_choice(index, 0x003B235EUL, 0x003B28E2UL, 4); break;
    case 0x002F: picture_choice(index, 0x003B248AUL, 0x003B2983UL, 5); break;

    case 0x0030:
        /* H'21579E. The second bitmap starts at H'E1, and nothing is
         * painted out afterwards. */
        message_show_held(index);
        bitmap_draw(0x0045, 0x0057, 0x0086, 0x0098,
                    (const u8 *)0x003B2597UL, LCD_FRAME_A);
        bitmap_draw(0x00E1, 0x0057, 0x00F7, 0x0093,
                    (const u8 *)0x003B29F2UL, LCD_FRAME_A);
        REG8(0x00FFFEFAUL) = (u8)((u8)(REG8(0x00FFFEFAUL) & 0xF8) | 0x06);
        break;

    default:
        break;
    }
    return 0x00;
}

/* H'214F38. The needle-position screen's press, H'0C.
 *
 * Eight boxes, and if none of them was pressed the screen change the panel
 * is asking for is taken instead -- both answers land in the same pair of
 * locals, which is why the two are tested against the same H'03.
 *
 * H'25 to H'29 are the five positions, where V2's are H'83 to H'87, and
 * each draws TWO bitmaps rather than one -- its own into the box on the
 * left and a second into a box on the right -- before writing its number
 * into the bottom three bits of H'FFFEFA. H'1A makes slot one current
 * again; V2 asks H'110D04 first, pops the stack and switches to the screen
 * H'11ADB5 remembers. H'08 and H'0C are handed to the panel, and V2's H'0B
 * -- which remembers this screen and goes to H'3F -- is not here.
 */
u8 needle_choice_screen(void)
{
    u16 index, value = 0;
    u8 answer;

    answer = touch_hit(0x0001, 0x0008, &value, &index);

    if (answer != 0x03) answer = screen_leave_check(&value, 0x00);
    if (answer != 0x03) return 0x00;

    if (value == 0x001A) {
        message_show_held(index);
        screen_from_slot(0x01);
        REG8(0x0011A662UL) = 0x01;
        return 0x00;
    }

    if (value >= 0x0025 && value <= 0x0029) {
        static const u32 left[5] = {
            0x003B0FA5UL, 0x003B10D9UL, 0x003B11FFUL,
            0x003B1326UL, 0x003B144DUL
        };
        static const u32 right[5] = {
            0x003B1573UL, 0x003B16A4UL, 0x003B17CEUL,
            0x003B18F8UL, 0x003B1A22UL
        };
        const u16 i = (u16)(value - 0x0025);

        message_show_held(index);
        bitmap_draw(0x0046, 0x0057, 0x0087, 0x0098,
                    (const u8 *)left[i], LCD_FRAME_A);
        bitmap_draw(0x00DF, 0x004D, 0x00FB, 0x009D,
                    (const u8 *)right[i], LCD_FRAME_A);
        REG8(0x00FFFEFAUL) =
            (u8)((u8)(REG8(0x00FFFEFAUL) & 0xF8) | (u8)i);
        return 0x00;
    }

    if (value == 0x0008 || value == 0x000C) {
        panel_switch((u8)value, index, 0x01);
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
/* H'21C7BA. Screen H'4D's press: two boxes, both of which pop the screen
 * stack, and then the screen H'11AE28 names.
 *
 * Box one saves the queue's ranges on the way out and box two does not;
 * either way H'1158DE goes down. The screen it leaves for is H'11AE28, and
 * two of the three ways there reset the drawing first -- H'41 does not.
 */
void screen_slot_two_screen(void)
{
    u16 index = 0, value = 0;

    if (touch_hit(0x0001, 0x0002, &value, &index) != 0x03) return;

    message_show_held(index);

    if (value == 0x0001) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        queue_save_ranges();
        REG8(0x001158DEUL) = 0x00;
    } else if (value == 0x0002) {
        /* V1 has no screen stack: screen_stack_pop was V2's. */
        REG8(0x001158DEUL) = 0x00;
    } else {
        return;
    }

    /* Three arms in the original, and two of them the same: only H'41 goes
     * without the drawing being reset first. */
    if (REG8(0x0011588EUL) != 0x41) drawing_reset();
    screen_switch(REG8(0x0011588EUL), 0x01, 0x00);
    REG8(0x00115892UL) = 0x01;
}

/* ---- the stitch-size screen -------------------------------------------
 * H'2186A8, H'2189D6 and the body at H'2217E6. Screen H'3F is where the
 * length and the width of one stitch are trimmed, either for the queue
 * position the machine is on or for the machine's own two bytes.
 */

/* H'2186A8. One of the two numbers drawn, in one of two places.
 *
 * Each of the three sets of boxes has a left-hand place and a right-hand
 * one, and the sign says which: a negative number goes on the left with the
 * right-hand box cleared, a positive one the other way round. The original
 * writes all six pairs out longhand; the coordinates are the only thing
 * that differs between them, so they are a table here.
 *
 * The number itself is drawn without its sign -- a negative one is negated
 * first -- because which side it is on is what says which way it goes.
 */
void offset_number_draw(u8 value, u8 which)
{
    /* The three pairs, left first. Every box is H'14 wide and sits between
     * y = H'B8 and y = H'C1. */
    static const u16 left[3]  = { 0x0019, 0x00C0, 0x0027 };
    static const u16 right[3] = { 0x0092, 0x00FE, 0x00DC };

    char buf[4];
    u16 here, there;

    if ((short)(signed char)value < 0) int_to_decimal((short)-(short)(signed char)value, buf);
    else                        int_to_decimal((short)(signed char)value, buf);

    if (which < 0x01 || which > 0x03) return;

    if ((short)(signed char)value < 0) {
        here  = left[which - 1];
        there = right[which - 1];
    } else {
        here  = right[which - 1];
        there = left[which - 1];
    }

    text_draw(buf, here, 0x00B8, (u16)(here + 0x14), 0x00C1,
              0x0001, 0x02, (const u8 *)0x00115180UL);
    text_draw((const char *)0, there, 0x00B8, (u16)(there + 0x14), 0x00C1,
              0x0001, 0x02, (const u8 *)0x00115180UL);
}

/* H'2189D6. Screen H'3F's press, and its lay-out.
 *
 * Called once with H'01 on the way in and once with H'00 every pass, like
 * the "pick one" screens. The first call takes the two numbers from
 * H'FFFEFB and H'FFFEFC and keeps a second copy in H'11AF96 and H'11AF97
 * so that the cancel key has something to put back.
 *
 * The queue is never consulted. V2 reads bytes 5 and 6 of the queue record
 * while H'FFFEE2 says the queue is being edited and writes them back there
 * on every change, through a helper that was in the C; V1 reads and writes
 * the two bytes and nothing else, so the helper is gone with it.
 *
 * H'1158BA says whether the pattern is a group: a group has both numbers
 * and six boxes, one number and four otherwise.
 *
 * The four arrow keys each move their number by one and stop at a limit;
 * H'84 puts both back to the copies; H'19 is the only way out.
 */

void stitch_size_screen(u8 fresh)
{
    u16 index = 0, value = 0;
    u8 answer;

    /* H'2189E4. V1 asks bit 2 of H'FFFEE2, SETS H'1158BA from the answer,
     * and keeps its copies in H'11AF96 and H'11AF97. The C asked whether
     * H'FFFEE2 was non-zero, read H'1158BA as if something else had set it,
     * and stored to H'11B184 and H'11B185, which are V2's -- the port put
     * each of those on the line above its own source, which is the doubled
     * store halftrans.py reports. There is no screen_stack_push and neither
     * arm reads the queue: both take H'FFFEFC and H'FFFEFB as they stand. */
    if (fresh != 0) {
        if (REG8(0x00FFFEE2UL) & 0x04) {
            REG8(0x001158BAUL) = 0x01;
            REG8(0x0011AF96UL) = REG8(0x00FFFEFCUL);
            REG8(0x0011AF97UL) = REG8(0x00FFFEFBUL);
            offset_number_draw(REG8(0x00FFFEFCUL), 0x01);
            offset_number_draw(REG8(0x00FFFEFBUL), 0x02);
        } else {
            REG8(0x001158BAUL) = 0x00;
            REG8(0x0011AF96UL) = REG8(0x00FFFEFCUL);
            offset_number_draw(REG8(0x00FFFEFCUL), 0x03);
        }
    }

    /* H'218A54. Both paths arrive here, fresh or not, and the clear key
     * redraws the numbers that are already on the screen -- no write to
     * H'FFFEFC or H'FFFEFB in front of it, just the same two or one
     * offset_number_draw calls the fresh block above makes. That reads
     * oddly and it is what H'218A6E..H'218AA6 does.
     *
     * This block was missing altogether. tools/missedcall.py found it: V1
     * calls H'21A542 at H'218A5C and nothing in the C body named
     * screen_leave_check. */
    {
        u16 code = 0;

        if (screen_leave_check(&code, 0x00) == 0x03 && code == KEY_CLR) {
            if (REG8(0x001158BAUL) != 0) {
                offset_number_draw(REG8(0x00FFFEFCUL), 0x01);
                offset_number_draw(REG8(0x00FFFEFBUL), 0x02);
            } else {
                offset_number_draw(REG8(0x00FFFEFCUL), 0x03);
            }
        }
    }

    /* H'218AC0. Six boxes with the second number, four without; V2 has
     * seven and five. */
    if (REG8(0x001158BAUL) != 0) answer = touch_hit(0x0001, 0x0006, &value, &index);
    else                         answer = touch_hit(0x0001, 0x0004, &value, &index);

    if (answer != 0x03) return;

    message_show_held(index);

    /* H'218B2C onwards. Each arm writes H'FFFEFC or H'FFFEFB and nothing
     * else: V2 hands the new value to the queue record through H'222B40
     * when H'FFFEE2 is up, and this build never asks. */
    if (value == 0x0018) {
        if ((signed char)REG8(0x00FFFEFCUL) >= (signed char)0xCF) {
            REG8(0x00FFFEFCUL) = (u8)(REG8(0x00FFFEFCUL) - 1);
            offset_number_draw(REG8(0x00FFFEFCUL),
                               (u8)(REG8(0x001158BAUL) != 0 ? 0x01 : 0x03));
        }
        return;
    }

    if (value == 0x0017) {
        if ((signed char)REG8(0x00FFFEFCUL) <= (signed char)0x31) {
            REG8(0x00FFFEFCUL) = (u8)(REG8(0x00FFFEFCUL) + 1);
            offset_number_draw(REG8(0x00FFFEFCUL),
                               (u8)(REG8(0x001158BAUL) != 0 ? 0x01 : 0x03));
        }
        return;
    }

    if (value == 0x0015) {
        if ((signed char)REG8(0x00FFFEFBUL) >= (signed char)0xED) {
            REG8(0x00FFFEFBUL) = (u8)(REG8(0x00FFFEFBUL) - 1);
            offset_number_draw(REG8(0x00FFFEFBUL), 0x02);
        }
        return;
    }

    if (value == 0x0016) {
        if ((signed char)REG8(0x00FFFEFBUL) <= (signed char)0x13) {
            REG8(0x00FFFEFBUL) = (u8)(REG8(0x00FFFEFBUL) + 1);
            offset_number_draw(REG8(0x00FFFEFBUL), 0x02);
        }
        return;
    }

    /* H'218C00. Key H'84, not V2's H'7F, and it puts the two numbers back
     * to the copies the lay-out took rather than to nought. */
    if (value == 0x0084) {
        if (REG8(0x001158BAUL) != 0) {
            REG8(0x00FFFEFCUL) = REG8(0x0011AF96UL);
            REG8(0x00FFFEFBUL) = REG8(0x0011AF97UL);
            offset_number_draw(REG8(0x00FFFEFCUL), 0x01);
            offset_number_draw(REG8(0x00FFFEFBUL), 0x02);
        } else {
            REG8(0x00FFFEFCUL) = REG8(0x0011AF96UL);
            offset_number_draw(REG8(0x00FFFEFCUL), 0x03);
        }
        return;
    }

    /* H'218C5A. One way out, and it pops nothing: V2 has two -- H'19 pops
     * the stack and raises H'1158DE while the queue is showing, and H'1A
     * pops and puts both numbers back from its own copies first. */
    if (value == 0x0019) {
        screen_from_slot(0x01);
        REG8(0x0011A662UL) = 0x01;
    }
}

/* H'214CC2. Screen H'0A: the stitch length, with a wedge that grows and
 * shrinks beside the number.
 *
 * Called once with H'01 on the way in and once with H'00 every pass. The
 * first call works out how far up the wedge the current length is and
 * nothing else; the pass draws the length itself and moves the wedge to
 * match, one step at a time, erasing on the way up and drawing on the way
 * down.
 *
 * V2 also draws the limit on the way in -- the longest stitch the machine
 * will make, two less than the block byte at H'0E0011 -- pushes the screen
 * stack, and works the wedge position out in floating point. V1 does it in
 * eight bits: H'214CFE is two SHLLs and an ADD of H'F8, so it is
 * (length - 2) * 4 - 8. Only ONE of the two string buffers is copied in,
 * the one at H'23C5F6, because the other was only there for the limit.
 *
 * H'11AF3E remembers the number last drawn and H'11AF40 how far the wedge
 * had got, so that neither is redrawn when nothing has moved.
 */
u8 stitch_length_screen(u8 fresh)
{
    char shown[6];
    u16 index = 0, value = 0;
    short at;
    short step;
    short i;
    u8 n;

    /* The buffer starts as the empty string in the copied data. */
    for (n = 0; n < 6; n++) shown[n] = (char)REG8(0x0023C5F6UL + (u32)n);

    if (fresh != 0) {
        REG8(0x0011A6B9UL) =
            (u8)((u8)((u8)((u16)stitch_length_shown() - 2) << 2) - 8);
        REG16(0x0011AF40UL) = 0x0000;
        REG16(0x0011AF3EUL) = 0xFFFF;
    }

    /* H'214D22. The cap is applied to the value in hand, not stored back:
     * H'214D26 puts H'64 in a register and H'214D2C takes the byte as it
     * stands. V2 writes the byte down. */
    {
        const u16 raw = REG8(0x0011A6B9UL) > 0x64
                            ? 0x0064 : (u16)REG8(0x0011A6B9UL);

        /* H'214D3A. The multiplier is H'3E800000 -- a quarter -- not V2's
         * H'3E8A3D71. */
        at = (short)(int)((float)(long)(short)raw *
                          u2f(0x3E800000UL) + u2f(0x40200000UL));
    }

    /* H'214D5A compares and nothing else. V2 clamps [at] to H'11AF3E first
     * and writes a byte in both arms of that test; the port put both of
     * those stores on H'11A6B9, their own source, which is the
     * self-assignment signature. */
    if ((u16)at != REG16(0x0011AF3EUL)) {
        int_to_decimal(at, shown);
        str_append(shown, (const char *)0x0023C962UL);
        text_draw(shown, 0x00BB, 0x008E, 0x00E0, 0x0096,
                  0x0001, 0x02, (const u8 *)0x00115180UL);

        step = (short)((short)(int)(((float)(long)at + u2f(0xC0000000UL)) /
                                    u2f(0x3E99999AUL) + u2f(0x3F000000UL)) - 1);
        /* H'214DEA goes straight to the comparison: V2 floors [step] at
         * nought first. */

        if (step > (short)REG16(0x0011AF40UL)) {
            for (i = (short)REG16(0x0011AF40UL); i <= step; i++) {
                draw_line(0x0000, (u16)(0x00EF - i), (u16)i,
                          (u16)(0x00EF - i), LCD_FRAME_A, 0x00);
                draw_line((u16)i, (u16)(0x00EF - i), (u16)i, 0x00EF,
                          LCD_FRAME_A, 0x00);
            }
        } else {
            for (i = (short)REG16(0x0011AF40UL); i >= step; i--) {
                draw_line(0x0000, (u16)(0x00EF - i), (u16)i,
                          (u16)(0x00EF - i), LCD_FRAME_A, 0x02);
                draw_line((u16)i, (u16)(0x00EF - i), (u16)i, 0x00EF,
                          LCD_FRAME_A, 0x02);
            }
        }

        REG16(0x0011AF40UL) = (u16)step;
        REG16(0x0011AF3EUL) = (u16)at;
    }

    /* ONE box: H'214ED4 asks touch_hit for H'01 to H'01. V2 has two, the
     * second a cancel at H'1A that goes back without choosing, and both of
     * its arms pop the screen stack. */
    if (touch_hit(0x0001, 0x0001, &value, &index) != 0x03) return 0x00;

    message_show_held(index);

    if (value == 0x0019) {
        stitch_length_choose((u8)(REG8(0x0011AF3FUL) + 0x02));
        screen_from_slot(0x01);
        REG8(0x0011A662UL) = 0x01;
        return 0x01;
    }

    return 0x00;
}

/* H'218C7E. Two counted lists of panel keys compared.
 *
 * Every box in [shown] whose key also appears in [wanted] is put into state
 * 5 -- blanked with the background -- and every box whose key does not is
 * put back to plain.
 *
 * Both lists are a count followed by that many words, and the boxes are
 * numbered from one to match.
 *
 * Two arguments: V2's takes a third, [tell], and hands the keys that are
 * not wanted to the panel with the clear flag up. H'218C7E has no such
 * tail, and neither of V1's two call sites pushes a third word.
 */
void panel_marks_match(const u16 *shown, const u16 *wanted)
{
    short i;

    for (i = 1; (short)shown[0] >= i; i++) {
        short j;
        u8 found = 0;

        for (j = 1; (short)wanted[0] >= j; j++) {
            if (wanted[j] != shown[i]) continue;
            hitbox_set_state((u16)i, (u16)i, 0x05, 0);
            found = 1;
            break;
        }

        if (found != 0) continue;

        hitbox_set_state((u16)i, (u16)i, 0x00, 0);
    }
}

/* ---- the panel strip, and screen H'2E ---------------------------------
 * Seven strips of marks live in flash at H'57EED6 and every H'22 bytes
 * after it, each a counted list of the keys that strip shows. H'11589A
 * says which of the seven is being edited.
 */

/* H'219CF0. Where [value] is in a counted list, counting from one, or zero
 * when it is not there. */
u16 list_position(const u16 *list, u16 value)
{
    short i;

    for (i = 1; (short)list[0] >= i; i++) {
        if (list[i] == value) return (u16)i;
    }

    return 0x0000;
}

#define STRIP_LIST_0    0x0057B002UL
#define STRIP_LIST_STEP 0x0022

/* The list of keys to choose from that goes with each strip, and where the
 * strip is shown.
 *
 * ONE list, not one per data set: H'21907C writes H'11AFA0 and nothing asks
 * STITCH_SET first. V2 keeps two tables in H'115Axx and H'115Bxx and picks
 * between them, and the C had both; V1's seven are all in H'1118xx, next
 * door to the shown table. */
static const u32 strip_keys[7] = {
    0x00111822UL, 0x00111840UL, 0x00111856UL, 0x00111874UL,
    0x00111892UL, 0x001118A6UL, 0x001118BAUL };
static const u32 strip_shown[7] = {
    0x00111734UL, 0x00111756UL, 0x00111778UL, 0x0011179AUL,
    0x001117BCUL, 0x001117DEUL, 0x00111800UL };

/* H'219888 and H'219AA8. Key H'4E put into, or taken out of, every one of
 * the seven strips at once -- V2's key here is H'45. The original writes
 * the seven out one after another with the flash held busy for the whole
 * run. */
void panel_strips_add_4e(void)
{
    u8 buf[0x22];
    u8 k;

    FLASH_BUSY |= 0x20;

    for (k = 0; k < 7; k++) {
        const u32 list = STRIP_LIST_0 + (u32)(STRIP_LIST_STEP * k);

        mem_copy(buf, (const u8 *)list, 0x0022);
        list_insert((u16 *)buf, 0x0001, 0x004E);
        rom_flash_write(buf, list, 0x22);
    }

    FLASH_BUSY &= (u8)~0x20;
}

void panel_strips_drop_4e(void)
{
    u8 buf[0x22];
    u8 k;

    FLASH_BUSY |= 0x20;

    for (k = 0; k < 7; k++) {
        const u32 list = STRIP_LIST_0 + (u32)(STRIP_LIST_STEP * k);

        mem_copy(buf, (const u8 *)list, 0x0022);
        list_delete((u16 *)buf, list_position((const u16 *)buf, 0x004E));
        rom_flash_write(buf, list, 0x22);
    }

    FLASH_BUSY &= (u8)~0x20;
}

/* H'219058. Screen H'2E's lay-out and its press.
 *
 * The lay-out picks, from the strip H'11589A names, the list of keys to
 * choose from (which of the two data sets is in use decides which), takes a
 * working copy of the strip into H'11AFA4 and fills both runs of boxes from
 * it: H'01 to H'10 are the keys on offer, H'16 to H'25 the strip as it
 * stands. The four boxes between them are the field the panel shows, move
 * across, take out, accept and cancel.
 *
 * The press is dispatched on the *box* rather than on the key it carries,
 * through a thirty-seven entry table at H'2192BA with seven bodies behind
 * it.
 *
 * H'11AF98 and H'11AF9A are which box of each run is lit and H'11AFCD what
 * the lit key box was before it was; H'11AFC8 and H'11AFC9 say which run
 * was touched last; H'11AFCC says the field is being edited; and H'11AFCA
 * and H'11AFCB remember that key H'45 has been added to or taken out of
 * every strip, which is only written to flash once the screen is accepted.
 */
u8 panel_marks_screen(u8 fresh)
{
    u16 index = 0, value = 0;
    u16 at;
    u16 key;

    if (fresh != 0) {
        u8 k;

        /* H'219066 goes straight to the strip: no screen_stack_push. */
        for (k = 0; k < 7; k++) {
            if (REG32(0x0011589AUL) !=
                STRIP_LIST_0 + (u32)(STRIP_LIST_STEP * k)) {
                continue;
            }

            REG32(0x0011AFA0UL) = strip_keys[k];
            REG32(0x0011AF9CUL) = strip_shown[k];
        }

        /* H'2191A2. Four, not five: H'11AFCB is not put down here. */
        REG8(0x0011AFC8UL) = 0x00;
        REG8(0x0011AFC9UL) = 0x00;
        REG8(0x0011AFCAUL) = 0x00;
        REG8(0x0011AFCCUL) = 0x00;
        REG16(0x0011AFC6UL) = REG16(0x0057B0F0UL);
        REG16(0x0011AF98UL) = 0x0000;
        REG16(0x0011AF9AUL) = 0x0000;
        REG8(0x0011AFCDUL) = 0x00;

        mem_copy((u8 *)0x0011AFA4UL, (const u8 *)REG32(0x0011589AUL), 0x0022);
        (void)hitbox_fill_from_list(0x0001, 0x0010, 0x0001,
                                    REG32(0x0011AFA0UL));
        (void)hitbox_fill_from_list(0x0015, 0x0024, 0x0001, 0x0011AFA4UL);
        panel_marks_match((const u16 *)REG32(0x0011AFA0UL),
                          (const u16 *)0x0011AFA4UL);
        panel_field_update(REG16(0x0057B0F0UL), 0x01);
    }

    if (REG8(0x00FFFEDBUL) & 0x40) REG8(0x0011AFCCUL) = 0x01;

    /* H'219280. The screen is one box smaller than V2's: H'24 boxes, a
     * thirty-six entry table, and the strip starts at H'15. */
    if (touch_hit(0x0001, 0x0024, &value, &index) != 0x03) return 0x00;
    if ((u16)(index - 1) > 0x0023) return 0x00;

    if (index <= 0x0010) {
        /* One of the keys on offer. The one that was lit goes back to
         * whatever it was and this one is remembered in its place. */
        REG8(0x0011AFC9UL) = 0x01;
        if (hitbox_kind(index) == 0x01) return 0x00;

        hitbox_set_state(REG16(0x0011AF98UL), REG16(0x0011AF98UL),
                         REG8(0x0011AFCDUL), 0);
        REG8(0x0011AFCDUL) = hitbox_kind(index);
        REG16(0x0011AF98UL) = index;
        hitbox_set_state(index, index, 0x01, 0);
        return 0x00;
    }

    if (index >= 0x0015) {
        /* One of the strip as it stands. */
        REG8(0x0011AFC8UL) = 0x01;
        if (hitbox_kind(index) == 0x01) return 0x00;

        hitbox_set_state(REG16(0x0011AF9AUL), REG16(0x0011AF9AUL), 0x00, 0);
        hitbox_set_state(index, index, 0x01, 0);
        REG16(0x0011AF9AUL) = index;
        return 0x00;
    }

    switch (index) {
    case 0x0011:
        /* H'21934A. Two quite separate things behind one box, and which
         * one happens is H'11AFCC: with the field being edited the field
         * goes back to key 1 and the editing stops, and otherwise the
         * strip starts again from what flash still holds.
         *
         * V2 does both at once, and before the copy it asks whether key
         * H'45 is in the working copy and toggles the two remembering
         * flags; this build just puts them both down. It also has no
         * panel_switch on the way out. */
        message_show_held(index);

        if (REG8(0x0011AFCCUL) != 0) {
            REG16(0x0011AFC6UL) = 0x0001;
            REG8(0x0011AFCCUL) = 0x00;
            panel_field_update(REG16(0x0011AFC6UL), 0x01);
            break;
        }

        REG8(0x0011AFCAUL) = 0x00;
        REG8(0x0011AFCBUL) = 0x00;

        /* The longer of the two -- what is shown and the working copy --
         * says how many boxes have to be put back. */
        at = ((short)REG16(REG32(0x0011AF9CUL)) >= (short)REG16(0x0011AFA4UL))
                 ? REG16(REG32(0x0011AF9CUL))
                 : REG16(0x0011AFA4UL);

        mem_copy((u8 *)0x0011AFA4UL, (const u8 *)REG32(0x0011AF9CUL), 0x0022);
        hitbox_set_state(0x0015, (u16)(at + 0x0014), 0x00, 0);
        hitbox_redraw_run(0x0015, (u16)(at + 0x0014));
        panel_marks_match((const u16 *)REG32(0x0011AFA0UL),
                          (const u16 *)0x0011AFA4UL);
        break;

    case 0x0012:
        /* Move the key that is lit across into the strip -- or, when the
         * field is being edited, make that key the field's value instead. */
        if (REG8(0x0011AFC9UL) == 0) break;

        if (REG8(0x0011AFCCUL) != 0) {
            message_show_held(index);
            REG16(0x0011AFC6UL) = REG16(REG32(0x0011AFA0UL) +
                (u32)(long)(short)(u16)((u16)(REG16(0x0011AF98UL) << 1)));
            REG8(0x0011AFCCUL) = 0x00;
            hitbox_set_state(REG16(0x0011AF98UL), REG16(0x0011AF98UL),
                             REG8(0x0011AFCDUL), 0);
            REG16(0x0011AF98UL) = 0x0000;
            REG8(0x0011AFC9UL) = 0x00;
            panel_field_update(REG16(0x0011AFC6UL), 0x01);
            break;
        }

        if (REG8(0x0011AFCDUL) == 0x05) break;

        message_show_held(index);
        hitbox_set_state(REG16(0x0011AF98UL), REG16(0x0011AF98UL), 0x05, 0);

        key = REG16(REG32(0x0011AFA0UL) +
                    (u32)(long)(short)(u16)((u16)(REG16(0x0011AF98UL) << 1)));

        /* H'4E is not a mark of its own: it is the one that goes into every
         * strip at once, so it is only remembered here. V2's key is H'45,
         * and V2 toggles the pair of flags where this build only puts
         * H'11AFCA up. */
        if (key == 0x004E) {
            REG8(0x0011AFCAUL) = 0x01;
            hitbox_set_state(REG16(0x0011AF9AUL), REG16(0x0011AF9AUL),
                             0x00, 0);
        }

        if (REG8(0x0011AFC8UL) != 0 && key != 0x004E) {
            /* A box of the strip is lit, so it goes in front of that one.
             * The box numbers run from H'15 here, not H'16, so the offsets
             * are one lower than V2's throughout. */
            list_insert((u16 *)0x0011AFA4UL,
                        (u16)(REG16(0x0011AF9AUL) + 0xFFEC), key);
            hitbox_set_state(REG16(0x0011AF9AUL), REG16(0x0011AF9AUL),
                             0x00, 0);
            hitbox_set_state((u16)(REG16(0x0011AFA4UL) + 0x0014),
                             (u16)(REG16(0x0011AFA4UL) + 0x0014), 0x00, 0);
            hitbox_redraw_run(REG16(0x0011AF9AUL),
                              (u16)(REG16(0x0011AFA4UL) + 0x0014));
            REG8(0x0011AFC8UL) = 0x00;
        } else {
            /* Otherwise at the front of the strip. */
            list_insert((u16 *)0x0011AFA4UL, 0x0001, key);
            hitbox_set_state((u16)(REG16(0x0011AFA4UL) + 0x0014),
                             (u16)(REG16(0x0011AFA4UL) + 0x0014), 0x00, 0);
            hitbox_redraw_run(0x0015, (u16)(REG16(0x0011AFA4UL) + 0x0014));
        }

        REG16(0x0011AF98UL) = 0x0000;
        REG8(0x0011AFC9UL) = 0x00;
        break;

    case 0x0013:
        /* H'219628. Take the lit box out of the strip -- or, when the field
         * is being edited, empty the field instead. V2 follows the field
         * arm with a panel_switch and tells the panel about the key it has
         * taken out; this build does neither. */
        if (REG8(0x0011AFCCUL) != 0) {
            message_show_held(index);
            REG16(0x0011AFC6UL) = 0x0000;
            REG8(0x0011AFCCUL) = 0x00;
            panel_field_update(REG16(0x0011AFC6UL), 0x01);
            break;
        }

        if (REG8(0x0011AFC8UL) == 0) break;

        message_show_held(index);

        key = REG16(0x0011AF7CUL +
                    (u32)(long)(short)(u16)((u16)(REG16(0x0011AF9AUL) << 1)));

        /* Only remembered, as in box H'12: V2 toggles the pair. */
        if (key == 0x004E) REG8(0x0011AFCBUL) = 0x01;

        /* The key goes back on offer. */
        at = hitbox_find(0x0001, 0x0010, key);
        if (hitbox_kind(at) == 0x01) REG8(0x0011AFCDUL) = 0x00;

        hitbox_set_state(at, at, 0x00, 0);
        list_delete((u16 *)0x0011AFA4UL,
                    (u16)(REG16(0x0011AF9AUL) + 0xFFEC));
        hitbox_set_state(REG16(0x0011AF9AUL), REG16(0x0011AF9AUL), 0x00, 0);
        hitbox_redraw_run(REG16(0x0011AF9AUL),
                          (u16)(REG16(0x0011AFA4UL) + 0x0015));
        REG8(0x0011AFC8UL) = 0x00;
        break;

    case 0x0014:
        /* Accept: the working copy and the field written back to flash, and
         * H'45 put into or taken out of every strip if that is what the two
         * flags have been remembering. H'21972A does not pop the screen
         * stack first. */
        message_show_held(index);

        if (REG8(0x0011AFCAUL) != 0) {
            panel_strips_add_4e();
            REG8(0x0011AFCAUL) = 0x00;
        }
        if (REG8(0x0011AFCBUL) != 0) {
            panel_strips_drop_4e();
            REG8(0x0011AFCBUL) = 0x00;
        }

        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x0011AFA4UL, REG32(0x0011589AUL), 0x22);
        rom_flash_write((const void *)0x0011AFC6UL, 0x0057B0F0UL, 0x02);
        FLASH_BUSY &= (u8)~0x20;

        screen_switch(0x27, 0x01, 0x00);
        break;

    /* V2 has a cancel box at H'15 that forgets the two flags and writes
     * nothing. V1's table has thirty-six entries and H'15 is the first box
     * of the strip, so there is no such box here. */

    default:
        break;
    }

    return 0x00;
}

/* H'2367C6, H'236812, H'236850, H'23689C, H'2368DA, H'236916, H'236962 and
 * H'2369A0. The hoop nudged one step, one routine per direction. They do not
 * sit in direction order: the address on each wrapper below says which is
 * which, and the direction number it passes is the message's own.
 *
 *
 * All seven are the same: the link waited for, the module told which way to
 * go through H'115C49, and the offsets moved to match. The direction number
 * is the message's own, and the two offsets move by nothing, one, or minus
 * one each.
 *
 * There is no limit test. V2 refuses the nudge when either offset is already
 * further than a hundred half-millimetres from home, and the C had both
 * tests. H'11EEC4 is ASSIGNED H'0C -- H'23682E in every one of the seven --
 * where V2 ors H'08 into what is there.
 */
static void module_hoop_nudge(u8 dir, signed char dx, signed char dy)
{
    if (link_wait_idle() == 0) return;

    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C49UL) = dir;
    REG8(0x0011EEC4UL) = 0x0C;
    link_send_start();

    if (dx != 0) REG8(0x00100C6AUL) = (u8)(REG8(0x00100C6AUL) + dx);
    if (dy != 0) REG8(0x00100C6BUL) = (u8)(REG8(0x00100C6BUL) + dy);
    hoop_offsets_draw();
}

/* H'236812 */ void module_hoop_up(void)         { module_hoop_nudge(0x01,  0, -1); }
/* H'236850 */ void module_hoop_up_right(void)   { module_hoop_nudge(0x02,  1, -1); }
/* H'2368DA */ void module_hoop_right(void)      { module_hoop_nudge(0x03,  1,  0); }
/* H'2369A0 */ void module_hoop_down_right(void) { module_hoop_nudge(0x04,  1,  1); }
/* H'236962 */ void module_hoop_down(void)       { module_hoop_nudge(0x05,  0,  1); }
/* H'236916 */ void module_hoop_down_left(void)  { module_hoop_nudge(0x06, -1,  1); }
/* H'23689C */ void module_hoop_left(void)       { module_hoop_nudge(0x07, -1,  0); }

/* H'2135FA. One of three pictures down the left edge, in its "on" or "off"
 * form. */
void module_step_picture(u8 which, u8 on)
{
    if (which == 0x01) {
        bitmap_draw(0x0004, 0x002D, 0x0020, 0x0050,
                    (const u8 *)(on != 0 ? 0x003A9EE8UL : 0x003A9FFDUL),
                    LCD_FRAME_A);
    } else if (which == 0x02) {
        bitmap_draw(0x0004, 0x005B, 0x001C, 0x0074,
                    (const u8 *)(on != 0 ? 0x003AA112UL : 0x003AA1D7UL),
                    LCD_FRAME_A);
    } else if (which == 0x03) {
        bitmap_draw(0x0004, 0x007E, 0x001B, 0x008C,
                    (const u8 *)(on != 0 ? 0x003AA29CUL : 0x003AA317UL),
                    LCD_FRAME_A);
    }
}
