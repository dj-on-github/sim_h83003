/* The artista 180 application, rebuilt in C: the item preview, the two
 * bars, and the hit-box table.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"
#include "app_keys.h"

static u32 item_descriptor(u16 item)
{
    return ITEM_TABLE + (u32)(long)(short)(u16)(ITEM_STRIDE * item);
}

/* The item's number, drawn under the picture. */
static void item_preview_number(u16 item)
{
    char buf[8];

    int_to_decimal((short)REG16(item_descriptor(item) + 0x14), buf);
    text_draw(buf, 0x006C, 0x0007, 0x0084, 0x0010, 0x0001, 0x01,
              (const u8 *)0x00114E04UL);
}

static void item_preview_clear(void)
{
    draw_rect(PREVIEW_PANEL_X0, PREVIEW_PANEL_Y0,
              PREVIEW_PANEL_X1, PREVIEW_PANEL_Y1,
              LCD_FRAME_A, 0x00, 0x01);
}

/* H'20EF96, inlined in item_preview. A stitch: unpacked into the scratch
 * buffer and copied out turned a quarter turn, the source's x becoming the
 * screen's y and running the other way.
 *
 * H'20EFC4 goes straight from the unpack to the loops: the panel is NOT
 * cleared first, where the whole-pattern arm does clear it. V2 clears on
 * both. */
/* ADDRESS IS RIGHT, and not an entry: 96 bytes into item_preview, H'20EF36,
 * which is what "inlined in item_preview" above means. Nothing calls
 * H'20EF96; the arm is reached by a branch from the kind test. */
void item_preview_stitch(u16 item)
{
    short sy, dx, sx, dy;

    bitmap_draw(0x0000, 0x0000, 0x0027, 0x002F,
                (const u8 *)REG32(item_descriptor(item) + 0x08),
                PREVIEW_SCRATCH);

    for (sy = 0x0009, dx = 0x0083; sy <= 0x002D; sy++, dx++) {
        for (sx = 0x0005, dy = 0x0023; sx <= 0x0022; sx++, dy--) {
            plot_pixel((u16)dx, (u16)dy, LCD_FRAME_A,
                       read_pixel((u16)sx, (u16)sy, PREVIEW_SCRATCH));
        }
    }
    item_preview_number(item);
}

/* H'212960. A whole-pattern picture: the same scratch buffer, copied out the
 * right way up and put further to the right. */
/* NOT PLACED. H'212960 is the address applicationv2's comment for this routine
 * claims, which means the port's model never translated it -- and the two
 * images put almost nothing in the same place, so it is V2's. In V1 it is
 * the middle of a routine that loads H'119E40 and stores through it. tools/v2addr.py is what finds these. */

void item_preview_pattern(u16 item)
{
    short sy, dy, sx, dx;

    bitmap_draw(0x0000, 0x0000, 0x0022, 0x0022,
                (const u8 *)REG32(item_descriptor(item) + 0x08),
                PREVIEW_SCRATCH);
    item_preview_clear();

    for (sy = 0x0003, dy = 0x0006; sy <= 0x0020; sy++, dy++) {
        for (sx = 0x0002, dx = 0x0089; sx <= 0x0020; sx++, dx++) {
            plot_pixel((u16)dx, (u16)dy, LCD_FRAME_A,
                       read_pixel((u16)sx, (u16)sy, PREVIEW_SCRATCH));
        }
    }
}


/* H'20EF36. Which of the three, by category. Screen H'18 has no panel. */
void item_preview(u16 item)
{
    u8 cat;

    if (REG8(0x00115883UL) == 0x18) return;

    cat = REG8(item_descriptor(item) + 0x17);
    /* H'20EF90. CMP.B #H'11 and a BCC, and that is the whole test: two
     * styles here where V2 has three. V2 inserted the plain picture for
     * categories 5 to H'0F and moved the pattern threshold from H'11 to
     * H'12 along with its category numbering, which runs one higher than
     * this build's. There is no plain preview in V1 at all. */
    if (cat >= 0x11) item_preview_pattern(item);
    else             item_preview_stitch(item);
}

/* The width bar runs up from H'95, so a bigger number is a smaller y. */
static u16 bar_w_pixel(long v)
{
    return (u16)(BAR_W_BASE - (u16)(int)((float)v * 1.01f + 0.5f));
}

/* The length bar runs right from H'D3. */
static u16 bar_l_pixel(long v)
{
    return (u16)((u16)(int)((float)v + 0.5f) + BAR_L_LEFT);
}

/* H'20CE80. The width bar. [fresh] redraws the whole thing; without it only
 * the difference from last time is painted. */
void bar_width(u16 value, u8 fresh, u32 buffer, u8 colour)
{
    u16 y;
    u16 limit;

    if (fresh != 0) {
        y = bar_w_pixel((long)(short)value);
        draw_rect(BAR_W_X0, y, BAR_W_X1, BAR_W_BASE, buffer, colour, 0x01);
        if ((short)value < 0x0064) {
            draw_rect(BAR_W_X0, BAR_W_TOP, BAR_W_X1, (u16)(y - 1),
                      buffer, 0x00, 0x01);
        }
        REG16(0x00119E12UL) = y;
        REG16(0x00119E10UL) = value;
        REG16(0x00119E14UL) = 0xFFFF;
        REG16(0x00119E16UL) = 0xFFFF;
        REG16(0x00119E18UL) =
            bar_w_pixel((long)(u32)(u8)(REG8(0xFFFEE8UL) & 0x7F));
    } else if (value != REG16(0x00119E10UL)) {
        y = bar_w_pixel((long)(short)value);
        if ((short)value > (short)REG16(0x00119E10UL)) {
            draw_rect(BAR_W_X0, y, BAR_W_X1, (u16)(REG16(0x00119E12UL) - 1),
                      buffer, colour, 0x01);
        } else {
            draw_rect(BAR_W_X0, REG16(0x00119E12UL), BAR_W_X1, (u16)(y - 1),
                      buffer, 0x00, 0x01);
        }
        REG16(0x00119E12UL) = y;
        REG16(0x00119E10UL) = value;
    }

    /* The limit mark, moved when the limit has changed. */
    limit = (u16)(u8)(REG8(0xFFFEE8UL) & 0x7F);
    if (limit != REG16(0x00119E14UL)) {
        if ((short)REG16(0x00119E18UL) >= (short)REG16(0x00119E12UL)) {
            if (REG16(0x00119E16UL) == 0) {
                draw_hline(BAR_W_X0, BAR_W_X1, REG16(0x00119E18UL),
                           buffer, colour);
            }
        } else {
            if (REG16(0x00119E16UL) != 0) {
                draw_hline(BAR_W_X0, BAR_W_X1, REG16(0x00119E18UL),
                           buffer, 0x00);
            }
        }
        REG16(0x00119E18UL) = bar_w_pixel((long)(u32)limit);
        REG16(0x00119E14UL) = limit;
    }

    /* And taken off or put back when bit 7 of H'FFFEE5 changes. */
    {
        const u16 on = (u16)(u8)(REG8(0xFFFEE5UL) & 0x80);

        if (on != REG16(0x00119E16UL)) {
            draw_hline(BAR_W_X0, BAR_W_X1, REG16(0x00119E18UL), buffer,
                       (u8)((REG8(0xFFFEE5UL) & 0x80) ? colour : 0x00));
            REG16(0x00119E16UL) = on;
        }
    }
}

/* H'20D3FC. The length bar. Two pictures sit beside it -- H'34BAE7 and
 * H'34BA1B -- and which of them is shown follows bit 4 of H'FFFEF8. */
void bar_length(u16 value, u8 fresh, u32 buffer, u8 colour)
{
    u16 x;
    u16 limit;

    if (fresh != 0) REG16(0x00119E28UL) = 0xFFFF;

    {
        const u16 flag = (u16)(u8)(REG8(0xFFFEF8UL) & 0x10);

        if (flag != REG16(0x00119E28UL)) {
            bitmap_draw(0x00D2, 0x0006, 0x0139, 0x0013,
                        (const u8 *)((REG8(0xFFFEF8UL) & 0x10)
                                     ? 0x003A97D2UL : 0x003A9706UL),
                        LCD_FRAME_A);
            REG16(0x00119E28UL) = (u16)(u8)(REG8(0xFFFEF8UL) & 0x10);
        }
    }

    if (fresh != 0) {
        x = bar_l_pixel((long)(short)value);
        draw_rect(BAR_L_LEFT, BAR_L_Y0, x, BAR_L_Y1, buffer, colour, 0x01);
        if ((short)value < 0x0064) {
            draw_rect((u16)(x + 1), BAR_L_Y0, BAR_L_RIGHT, BAR_L_Y1,
                      buffer, 0x00, 0x01);
        }
        REG16(0x00119E24UL) = x;
        REG16(0x00119E26UL) = value;
        REG16(0x00119E2AUL) = 0xFFFF;
        REG16(0x00119E2CUL) = 0xFFFF;
        REG16(0x00119E2EUL) =
            bar_l_pixel((long)(u32)(u8)(REG8(0xFFFEE5UL) & 0x7F));
    } else if (value != REG16(0x00119E26UL)) {
        x = bar_l_pixel((long)(short)value);
        if ((short)value < (short)REG16(0x00119E26UL)) {
            draw_rect((u16)(x + 1), BAR_L_Y0, REG16(0x00119E24UL), BAR_L_Y1,
                      buffer, 0x00, 0x01);
        } else {
            draw_rect((u16)(REG16(0x00119E24UL) + 1), BAR_L_Y0, x, BAR_L_Y1,
                      buffer, colour, 0x01);
        }
        REG16(0x00119E24UL) = x;
        REG16(0x00119E26UL) = value;
    }

    limit = (u16)(u8)(REG8(0xFFFEE5UL) & 0x7F);
    if (limit != REG16(0x00119E2AUL)) {
        if ((short)REG16(0x00119E2EUL) <= (short)REG16(0x00119E24UL)) {
            if (REG16(0x00119E2CUL) == 0) {
                draw_vline(REG16(0x00119E2EUL), BAR_L_Y0, BAR_L_Y1,
                           buffer, colour);
            }
        } else {
            if (REG16(0x00119E2CUL) != 0) {
                draw_vline(REG16(0x00119E2EUL), BAR_L_Y0, BAR_L_Y1,
                           buffer, 0x00);
            }
        }
        REG16(0x00119E2EUL) = bar_l_pixel((long)(u32)limit);
        REG16(0x00119E2AUL) = limit;
    }

    {
        const u16 on = (u16)(u8)(REG8(0xFFFEE5UL) & 0x80);

        if (on != REG16(0x00119E2CUL)) {
            draw_vline(REG16(0x00119E2EUL), BAR_L_Y0, BAR_L_Y1, buffer,
                       (u8)((REG8(0xFFFEE5UL) & 0x80) ? colour : 0x00));
            REG16(0x00119E2CUL) = on;
        }
    }
}

static u32 hitbox_at(u16 index)
{
    return HITBOX_TABLE +
           (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)index);
}

/* H'20E514. What a box is. */
u8 hitbox_kind(u16 index)
{
    return REG8(hitbox_at(index) + 0x10);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is queue_panel_draw, which is
 * itself unreachable.
 *
 * H'2116B0 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2116B0 and H'2116E8. Two questions about a pattern's category.
 *
 * The first is true for categories H'12 to H'19 with H'16 left out; the
 * second is true for H'16 alone, which is the complement of what
 * `pattern_not_16` answers and is written out again here because the
 * original has both. */
u8 pattern_category_12_to_19(u16 n)
{
    const u8 cat = REG8(ITEM_TABLE +
        (u32)(long)(short)(u16)(ITEM_STRIDE * n) + ITEM_CATEGORY);

    if (cat < 0x12) return 0x00;
    if (cat == 0x16) return 0x00;
    if (cat > 0x19) return 0x00;
    return 0x01;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is queue_panel_draw, which is
 * itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
u8 pattern_is_16(u16 n)
{
    const u8 cat = REG8(ITEM_TABLE +
        (u32)(long)(short)(u16)(ITEM_STRIDE * n) + ITEM_CATEGORY);

    return (u8)((cat == 0x16) ? 0x01 : 0x00);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is panel_any_set, which is itself
 * unreachable.
 *
 * H'211D00 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'211D00. How a box is drawn. */
u8 hitbox_style(u16 index)
{
    return REG8(hitbox_at(index) + 0x11);
}

/* H'20DB96. Every box in the table back to "live, drawn plainly". The count
 * is entry zero's first word, and the walk starts at one. */
void hitbox_reset_all(void)
{
    const u16 count = REG16(HITBOX_TABLE);
    short i;

    for (i = 1; (short)count >= i; i++) {
        const u32 e = hitbox_at((u16)i);

        REG8(e + 0x10) = 0x00;
        REG8(e + 0x11) = 0x03;
    }
}

/* H'20E53A. Which box carries [value], searching indices [first] to [last].
 *
 * A box with no list of its own matches on the value itself. A box with a
 * list matches on what the list holds at that offset. Zero means nothing
 * matched.
 *
 * H'20E53A takes three arguments. V2's takes a fourth and has an arm for
 * screen H'44, where the two boxes of a pair are told apart by their flag
 * byte and matched against H'119E96 or H'119E98 instead; this build has no
 * such arm, and no call site passes a fourth word. */
u16 hitbox_find(u16 first, u16 last, u16 value)
{
    const u32 table = HITBOX_TABLE;
    short i;

    for (i = (short)first; i <= (short)last; i++) {
        const u32 e = table + (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);
        u32 list;

        if (REG8(e + 0x10) == 0x02) continue;

        list = REG32(e + 0x0C);
        if (list == 0) {
            if (REG16(e + 0x08) == value) return (u16)i;
            continue;
        }

        {
            const u32 at = list +
                (u32)(long)(short)(u16)(REG16(e + 0x08) << 1);

            if (REG16(at) == value) return (u16)i;
        }
    }
    return 0x0000;
}

/* H'20F48E and H'20F506. One box painted: the first blits a picture into it,
 * the second fills it. Both add the screen's origin to the box.
 *
 * The buffer comes before the picture in the argument list, which is the
 * other way round from bitmap_draw itself. */
void hitbox_blit(u16 index, u32 buffer, u32 src)
{
    const u32 e = hitbox_at(index);

    bitmap_draw((u16)(REG16(e + 0x00) + HITBOX_X0),
                (u16)(REG16(e + 0x02) + HITBOX_Y0),
                (u16)(REG16(e + 0x04) + HITBOX_X0),
                (u16)(REG16(e + 0x06) + HITBOX_Y0),
                (const u8 *)src, buffer);
}

void hitbox_fill(u16 index, u32 buffer)
{
    const u32 e = hitbox_at(index);

    draw_rect((u16)(REG16(e + 0x00) + HITBOX_X0),
              (u16)(REG16(e + 0x02) + HITBOX_Y0),
              (u16)(REG16(e + 0x04) + HITBOX_X0),
              (u16)(REG16(e + 0x06) + HITBOX_Y0),
              buffer, 0x00, 0x01);
}

/* H'213B50. Either of the two, into the second buffer, chosen by a flag. */
void hitbox_paint(u16 index, u8 with_picture)
{
    if (with_picture) hitbox_blit(index, LCD_FRAME_B, 0x003AA5BEUL);
    else              hitbox_fill(index, LCD_FRAME_B);
}

/* ---- the screen stack -------------------------------------------------
 * H'119E9B is a depth followed by that many screen numbers, so "back" has
 * somewhere to go. H'119E8C says whether there is anything on it.
 */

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
/* H'21D0FC. The current screen pushed, unless it is already on top. */
void screen_stack_push(void)
{
    const u16 depth = (u16)REG8(0x00119E9BUL);

    if (depth != 0 &&
        REG8(0x00119E9BUL + (u32)(long)(short)depth) == REG8(0x00115883UL)) {
        return;
    }

    REG8(0x00119E9BUL) = (u8)(depth + 1);
    REG8(0x00119E9BUL + (u32)(long)(short)(u16)(depth + 1)) =
        REG8(0x00115883UL);
    REG8(0x00119E8CUL) = 0x01;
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
/* H'21D178. One off the top, and the flag down when it empties. */
void screen_stack_pop(void)
{
    const u16 depth = (u16)REG8(0x00119E9BUL);

    if (depth == 0) return;

    REG8(0x00119E9BUL) = (u8)(depth - 1);
    if ((u16)(depth - 1) == 0) REG8(0x00119E8CUL) = 0x00;
}

/* H'21A15E. One of the four remembered screens made current. H'11A6B8 says
 * which of the four it was. */
void screen_from_slot(u8 slot)
{
    switch (slot) {
    case 0x01: REG8(0x00115883UL) = REG8(0x00115884UL); break;
    case 0x02: REG8(0x00115883UL) = REG8(0x00115885UL); break;
    case 0x03: REG8(0x00115883UL) = REG8(0x00115886UL); break;
    case 0x04: REG8(0x00115883UL) = REG8(0x00115887UL); break;
    default: return;
    }
    REG8(0x0011588DUL) = 0x01;
    REG8(0x0011A6B8UL) = slot;
}

/* ---- the touch hold-off -----------------------------------------------
 * H'115898 counts down H'19 passes after a touch, so one press is not read
 * as several.
 */

/* H'20DCA2. */
void touch_holdoff_start(void)
{
    REG16(0x00115898UL) = 0x0019;
}

/* H'20DCB2. True when the hold-off has run out. */
u8 touch_holdoff_done(void)
{
    if ((short)REG16(0x00115898UL) <= 0) return 0x01;

    REG16(0x00115898UL) = (u16)(REG16(0x00115898UL) - 1);
    return 0x00;
}

/* H'20DCD2. Whether a touch may be acted on while the machine is running.
 *
 * With the motor stopped, anything goes. With it running, the first touch
 * after H'115889 went up is swallowed, and after that only the twelve codes
 * from H'25 to H'30 -- the ones on the sewing screen itself -- are let
 * through. V2's pair is H'83 and H'8E; these two are the same twelve keys
 * under V1's numbering. */
u8 touch_allowed(u16 code)
{
    if (!(REG8(0x00110D04UL) & 0x80)) return 0x01;

    if (REG8(0x00115889UL) != 0) {
        REG8(0x00115889UL) = 0x00;
        return 0x00;
    }

    if ((short)code >= 0x0025 && (short)code <= 0x0030) return 0x00;
    return 0x01;
}

/* ---- three more that the screens share --------------------------------- */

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
/* H'21FA76. Whether leaving for screen H'11A6C6 means the one being left
 * should go on the stack. KEY_75 and KEY_ECO never do; on the sewing
 * screen and the two like it, a jump to one of the settings screens does
 * not; and KEY_A turns the display over on the way out.
 *
 * H'119E8C being zero -- nothing on the stack yet -- also means no. */
u8 screen_leave_stacks(void)
{
    const u16 to = REG16(0x0011A6C6UL);
    const u8  from = REG8(0x00115883UL);

    if (to == KEY_75 || to == KEY_ECO) return 0x00;
    if (REG8(0x00119E8CUL) == 0) return 0x00;

    if (REG8(0x00115891UL) != 0 && from != 0x46) {
        if ((short)to >= KEY_BUTTONHOLE) {
            if ((short)to < KEY_HELP || to == KEY_CLR || to == KEY_FRAME) {
                return 0x00;
            }
        }
        if (to == KEY_A) {
            message_show(0x000A);
            return 0x01;
        }
        return 0x01;
    }

    if (from == 0x2B) {
        if ((short)to >= KEY_LEFT && (short)to <= KEY_RIGHT) return 0x00;
        return 0x01;
    }

    if (from >= 0x0C && (from < 0x0E || from == 0x42)) {
        if ((short)to >= KEY_LEFT) {
            if ((short)to < KEY_BUTTONHOLE || to == KEY_CLR) return 0x00;
        }
        return 0x01;
    }
    return 0x01;
}

/* H'21A542. What to do about the screen the panel is asking for: 2 means
 * nothing, 3 means go there, and the number is left where the caller asked
 * for it.
 *
 * Being asked for the screen that is already up is refused -- except for
 * KEY_REVERSE, which is allowed round again, and except when the caller forces it.
 * Both of those jump straight to the write, which is why they skip the
 * "already there" test rather than answering 2. */
u8 screen_leave_check(u16 *out, u8 forced)
{
    const u16 to = REG16(0x0011A6C6UL);

    if (to == KEY_NONE) return 0x02;
    /* H'21A558. V2 asks screen_leave_stacks here and turns back on it; V1
     * goes straight to the forced test. */

    if (forced == 0 && to != KEY_REVERSE) {
        if (REG16(0x00115894UL) == to) return 0x02;
    }

    *out = REG16(0x0011A6C6UL);
    return 0x03;
}

/* V1 HAS NO SUCH ROUTINE, and H'114D71 is not one of its bytes. V2's is
 * H'2448D0, fourteen instructions; V1's code ends at H'23C940 and nothing
 * in H'200000..H'23C980 calls that address or any translation of it.
 *
 * What V1 has instead is the latch itself, written and read in the open:
 *
 *   H'110CDB   the owner. Seven stores -- H'224CB2 and H'224D2C in
 *              module_kind_screen, H'22870E and H'228754 in
 *              module_link_lost, H'234A06, H'234A1C and H'234B5C in
 *              module_owner_message -- and three reads: H'234116 and
 *              H'234144 in module_busy's states H'02 and H'03, and
 *              H'22BC0C, which turns H'2349EC over while it is up.
 *
 *              All ten are in the build now and each is at the address
 *              above: module_kind_screen's two, module_link_lost's two,
 *              module_owner_message's three, module_busy's read and
 *              embroidery_service's. Nothing here is outstanding.
 *   H'110CBA   where a refused owner goes. module_busy's states H'04,
 *              H'05, H'08 and H'09 read this one, not the latch.
 *   H'110CD5   the latch of module_running_gate (H'234452), raised by the
 *              ten key handlers that call the gate -- the nine pad
 *              directions and the two size jobs -- when it answers nought,
 *              where V2 calls link_claim(3). embroidery_service then turns
 *              the gate over every pass until it answers.
 *   H'110CD6   the same thing for module_ready_gate (H'234634), raised at
 *              H'225CEE by the one key that calls it inline.
 *
 * So there is no one mechanism to find: each site does its own thing, and
 * each of the twenty-odd the port carried had to be read against its V1
 * routine. That is finished. module_busy's five states, module_sizes_job
 * and module_hoop_step are the ten sites that raise H'110CD5 when
 * module_running_gate says no; H'225CEE's one raises H'110CD6; and the
 * rest went with the routines they sat in as those were read.
 *
 * The three V1 routines this was waiting on are placed too -- H'234CFA is
 * module_lid_sequence, H'234E36 is the message H'07 walk and H'2289BE is
 * module_reset_walk -- so the shape of V1's stopping sequence is in the
 * build rather than open. Section 8 of analysis/inherited_from_v2.md was
 * written before any of that and says otherwise; it is corrected there.
 *
 * UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere. Three calls are left in the build -- two in
 * module_can_talk and one in module_pause_toggle -- and both of those
 * routines are unreachable themselves, so no live path gets here. The two
 * sites in module_state_0D went when that arm was read against V1's state
 * H'0B at H'22C538; module_state_machine's state H'04 and
 * module_sizes_flag's successor lost theirs the same way.
 *
 * NO V1 ADDRESS either. The port gave this H'2448D0, which is V2's; there
 * is no V1 routine for it, and H'114D71 -- the byte it holds the owner in
 * -- does not occur once in V1's image.
 *
 * Kept as transcription of V2: one owner at a time for the module link,
 * the first caller gets it, and anyone else is refused and left in
 * H'110CBA -- which is what the body writes. The address this line gave
 * was H'11F334, V2's for the same byte, left behind when the body was
 * translated and the prose was not. */
u8 link_claim(u8 owner)
{
    if (REG8(0x00114D71UL) != 0 && REG8(0x00114D71UL) != owner) {
        REG8(0x00110CBAUL) = owner;
        return 0x00;
    }
    REG8(0x00114D71UL) = owner;
    return 0x01;
}

/* H'237202. The ROM's own strncpy: at most [n] bytes, and the rest of the
 * [n] filled with zeros once the terminator has been copied. The count is
 * tested before it is decremented, so [n] of zero copies nothing. */
char *str_copy_n(char *dst, const char *src, u32 n)
{
    char *p = dst;

    while (n-- != 0) {
        if ((*p++ = *src++) == 0) {
            while (n-- != 0) *p++ = 0;
            break;
        }
    }
    return dst;
}

/* H'2371D4. The ROM's own strcpy, and H'237292 below it its strcat. Both
 * copy loops end on the flags the store left, not on the increment -- ADDS
 * does not touch them -- so they stop on the terminator having copied it. */
char *str_copy(char *dst, const char *src)
{
    char *p = dst;

    while ((*p = *src++) != 0) p++;
    return dst;
}

char *str_append(char *dst, const char *src)
{
    char *p = dst;

    while (*p != 0) p++;
    while ((*p = *src++) != 0) p++;
    return dst;
}

static void hitbox_rect_inset(u32 e, u32 buffer, u8 colour)
{
    draw_rect((u16)(REG16(e + 0x00) + HITBOX_X0 + 2),
              (u16)(REG16(e + 0x02) + HITBOX_Y0 + 2),
              (u16)(REG16(e + 0x04) + HITBOX_X0 - 2),
              (u16)(REG16(e + 0x06) + HITBOX_Y0 - 2),
              buffer, colour, 0x01);
}

static void hitbox_rect_raw(u32 e, u32 buffer, u8 colour)
{
    draw_rect(REG16(e + 0x00), REG16(e + 0x02),
              REG16(e + 0x04), REG16(e + 0x06),
              buffer, colour, 0x01);
}

static void hitbox_blit_raw(u32 e, u32 src, u32 buffer)
{
    bitmap_draw(REG16(e + 0x00), REG16(e + 0x02),
                REG16(e + 0x04), REG16(e + 0x06),
                (const u8 *)src, buffer);
}

/* Either the picture the caller gave, or a plain fill in [colour]. */
static void hitbox_face(u32 e, u32 picture, u8 colour)
{
    if (picture == 0) hitbox_rect_inset(e, LCD_FRAME_B, colour);
    else              hitbox_blit_raw(e, picture, LCD_FRAME_B);
}

void hitbox_set_state(u16 first, u16 last, u8 what, u32 picture)
{
    short i;

    if ((short)first <= 0) return;
    if ((short)first > (short)last) return;

    for (i = (short)first; i <= (short)last; i++) {
        const u32 e = HITBOX_TABLE +
            (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);
        const u8 style = REG8(e + 0x11);

        switch (what) {
        case 0x05:
            /* Blanked with the background picture. */
            if (REG8(e + 0x10) == 0x05) break;
            if (style == 0x03) {
                hitbox_blit_raw(e, HITBOX_PICTURE, LCD_FRAME_B);
            }
            REG8(e + 0x10) = 0x05;
            break;

        case 0x01:
            /* Pressed. */
            if (REG8(e + 0x10) == 0x01) break;
            if (style == 0x03) hitbox_face(e, picture, 0x02);
            REG8(e + 0x10) = 0x01;
            break;

        case 0x00:
            /* Back to normal. Style 4 -- a box drawn by someone else -- is
             * left as it is. */
            if (REG8(e + 0x10) == 0x00) break;
            if (style != 0x04) hitbox_face(e, picture, 0x00);
            REG8(e + 0x10) = 0x00;
            break;

        case 0x02:
            /* Greyed out: drawn into the front buffer, and if it was
             * pressed, the press is taken off the back one. */
            if (REG8(e + 0x10) == 0x02) break;
            if (style == 0x03) {
                hitbox_rect_raw(e, LCD_FRAME_A, 0x02);
                if (REG8(e + 0x10) == 0x01) {
                    hitbox_rect_inset(e, LCD_FRAME_B, 0x00);
                }
            }
            REG8(e + 0x10) = 0x02;
            break;

        case 0x04:
            /* Handed over: the state stays, only the style changes.
             *
             * V2 has an arm here for a box that was blanked -- H'211B64,
             * eighteen instructions with nothing opposite them in V1 -- and
             * so did the C. A box at state H'05 is left alone. */
            if (style != 0x03) break;
            if (REG8(e + 0x10) == 0x01) hitbox_face(e, picture, 0x00);
            REG8(e + 0x11) = 0x04;
            break;

        case 0x03:
            /* Handed back: whatever state the box is in is drawn again. */
            if (style == 0x03) break;
            if (REG8(e + 0x10) == 0x01) {
                hitbox_face(e, picture, 0x02);
                REG8(e + 0x11) = 0x03;
            } else if (REG8(e + 0x10) == 0x00) {
                hitbox_face(e, picture, 0x00);
                REG8(e + 0x11) = 0x03;
            } else if (REG8(e + 0x10) == 0x02) {
                hitbox_rect_raw(e, LCD_FRAME_A, 0x02);
                REG8(e + 0x11) = 0x03;
            }
            /* And no arm for state H'05 here either. */
            break;

        default:
            break;
        }
    }
}

/* H'20E842. The same again, with a box drawn round each picture.
 *
 * H'20E5DE above blits the picture on its own; this one fills the box out
 * two pixels beyond the rectangle in colour 2 first, so the picture sits in
 * a panel. The two pattern lists take their picture out of the stitch
 * descriptor and everything else indexes the icon table, the same split as
 * H'20E5DE makes -- but with only two of the five lists counted as
 * patterns, not all five.
 *
 * A value of zero, and a run longer than the list, both leave the box in
 * state 2. There is no wrapping here.
 *
 * The origin is read once at the top rather than per box, which matters
 * only if something moved it half way through -- nothing does. */
u16 hitbox_fill_boxed_from_list(u16 first, u16 last, u16 value, u32 list)
{
    const u16 ox = HITBOX_X0;
    const u16 oy = HITBOX_Y0;
    const u16 length = REG16(list);
    short i = (short)first;
    short v = (short)value;

    for (; i <= (short)last; i++, v++) {
        const u32 e = HITBOX_TABLE +
            (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);
        u16 slot;

        REG32(e + 0x0C) = list;
        REG16(e + 0x08) = (u16)v;

        slot = REG16(list + (u32)(long)(short)(u16)((u16)v << 1));
        if (slot == 0 || v > (short)length) {
            hitbox_set_state((u16)i, (u16)i, 0x02, 0);
            continue;
        }

        if (REG8(e + 0x11) != 0x04) {
            u32 picture;

            draw_rect((u16)(REG16(e + 0x00) + ox - 2),
                      (u16)(REG16(e + 0x02) + oy - 2),
                      (u16)(REG16(e + 0x04) + ox + 2),
                      (u16)(REG16(e + 0x06) + oy + 2),
                      LCD_FRAME_A, 0x02, 0x01);

            slot = REG16(list + (u32)(long)(short)(u16)((u16)v << 1));
            if (list == 0x00119E48UL || list == REG32(0x0011A650UL)) {
                picture = REG32(ITEM_TABLE +
                    (u32)(long)(short)(u16)(ITEM_STRIDE * slot) + 0x08);
            } else {
                picture = REG32(0x001115CEUL +
                    (u32)(long)(short)(u16)((u16)(slot << 2)));
            }

            bitmap_draw((u16)(REG16(e + 0x00) + ox),
                        (u16)(REG16(e + 0x02) + oy),
                        (u16)(REG16(e + 0x04) + ox),
                        (u16)(REG16(e + 0x06) + oy),
                        (const u8 *)picture, LCD_FRAME_A);
        }
        hitbox_set_state((u16)i, (u16)i, 0x00, 0);
    }

    return (u16)(v + 1);
}

/* H'2108DA. The three controls along the edit panel watched, and each box
 * put right when its bit moves.
 *
 * Not in V2 at all, and the C had neither the routine nor the two calls
 * screen_body_42 makes to it. The three copies live in H'11AF10, H'11AF12
 * and H'11AF14, which nothing else in this build mentions, and [fresh] puts
 * all three to H'FFFF so the first pass redraws everything.
 *
 * The third is not a flag but the top nibble of H'FFFEF9, and its box takes
 * a picture out of the table at H'11138E rather than a state.
 */
void edit_panel_track(u8 fresh)
{
    u16 v;

    if (fresh != 0) {
        REG16(0x0011AF10UL) = 0xFFFF;
        REG16(0x0011AF12UL) = 0xFFFF;
        REG16(0x0011AF14UL) = 0xFFFF;
        hitbox_set_state(0x000A, 0x000F, 0x00, 0);
        return;
    }

    v = (u16)(u8)(REG8(0x00FFFEF6UL) & 0x40);
    if (v != REG16(0x0011AF10UL)) {
        hitbox_set_state(0x000A, 0x000A, (u8)(v != 0 ? 0x01 : 0x00), 0);
        REG16(0x0011AF10UL) = v;
    }

    v = (u16)(u8)(REG8(0x00FFFEF6UL) & 0x80);
    if (v != REG16(0x0011AF12UL)) {
        hitbox_set_state(0x000B, 0x000B, (u8)(v != 0 ? 0x01 : 0x00), 0);
        REG16(0x0011AF12UL) = v;
    }

    v = (u16)(u8)((REG8(0x00FFFEF9UL) >> 4) & 0x0F);
    if (v != REG16(0x0011AF14UL)) {
        hitbox_blit(0x000C, LCD_FRAME_A,
                    REG32(0x0011138EUL +
                          (u32)(long)(short)(u16)((u16)(v << 2))));
        REG16(0x0011AF14UL) = v;
    }
}

/* H'20E4D8. A message put up and held for H'96 ticks. */
void message_show_held(u16 msg)
{
    hitbox_set_state(msg, msg, 0x01, 0);
    REG16(0x00110D2AUL) = 0x0000;
    REG16(0x00115880UL) = 0x0096;
    REG16(0x00115896UL) = msg;
}

/* ---- a run of boxes filled from a list --------------------------------
 * H'20E5DE. The list is a count followed by that many values, and each box
 * in the run gets one of them. Which picture a value stands for depends on
 * which list it is: five of them -- the pattern lists -- take the picture
 * out of the stitch descriptor at H'110D1E, and everything else indexes the
 * icon table at H'1115CE.
 *
 * A run longer than the list has its tail put into state 2, so the buttons
 * past the end of a short list go grey. The value returned is one past the
 * last box that got something.
 */
static u32 hitbox_list_is_patterns(u32 list)
{
    /* H'20E612 to H'20E644: five comparisons, and the fourth is
     * H'11A654, not H'11A650 again. The port repeated the second one, so a
     * list whose address is the word at H'11A654 read as "not patterns" and
     * took the other branch of hitbox_fill_from_list entirely. */
    return (list == 0x00119E48UL || list == REG32(0x0011A650UL) ||
            list == 0x0011A6D2UL || list == REG32(0x0011A654UL) ||
            list == REG32(0x0011A658UL));
}

u16 hitbox_fill_from_list(u16 first, u16 last, u16 value, u32 list)
{
    const u16 length = REG16(list);
    const u32 ox = (u32)HITBOX_X0, oy = (u32)HITBOX_Y0;
    short i = (short)first;
    short v = (short)value;
    short local_len;
    u8 wraps = 0;

    if (hitbox_list_is_patterns(list)) {
        for (; i <= (short)last; i++, v++) {
            const u32 e = HITBOX_TABLE +
                (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);

            REG32(e + 0x0C) = list;
            REG16(e + 0x08) = (u16)v;

            if (REG16(list + (u32)(long)(short)(u16)((u16)v << 1)) == 0 ||
                v > (short)length) {
                hitbox_set_state((u16)i, (u16)i, 0x02, 0);
                continue;
            }

            if (REG8(e + 0x11) != 0x04) {
                const u16 pattern =
                    REG16(list + (u32)(long)(short)(u16)((u16)v << 1));
                const u32 rec = ITEM_TABLE +
                    (u32)(long)(short)(u16)(ITEM_STRIDE * pattern);

                bitmap_draw((u16)(REG16(e + 0x00) + ox),
                            (u16)(REG16(e + 0x02) + oy),
                            (u16)(REG16(e + 0x04) + ox),
                            (u16)(REG16(e + 0x06) + oy),
                            (const u8 *)REG32(rec + 0x08), LCD_FRAME_A);
            }
            hitbox_set_state((u16)i, (u16)i, 0x00, 0);
        }
        return (u16)(v + 1);
    }

    /* Not a pattern list. A run starting past the first value whose slot is
     * empty is pulled back to one, and one whose slot is not is marked as
     * wrapping: when it reaches the end of the list it starts again, so a
     * short list repeats across the row rather than leaving it half grey. */
    if ((short)value > 1) {
        if (REG16(list + (u32)(long)(short)(u16)((u16)value << 1)) != 0) {
            wraps = 1;
        } else {
            value = 0x0001;
            v = 1;
        }
    }
    local_len = (short)length;

    for (; i <= (short)last; i++, v++) {
        const u32 e = HITBOX_TABLE +
            (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);

        REG32(e + 0x0C) = list;
        REG16(e + 0x08) = (u16)v;

        if (REG16(list + (u32)(long)(short)(u16)((u16)v << 1)) == 0 ||
            v > local_len) {
            hitbox_set_state((u16)i, (u16)i, 0x02, 0);
            continue;
        }

        if (REG8(e + 0x11) != 0x04) {
            const u16 icon =
                REG16(list + (u32)(long)(short)(u16)((u16)v << 1));
            const u32 src = REG32(0x001115CEUL +
                (u32)(long)(short)(u16)((u16)icon << 2));

            bitmap_draw((u16)(REG16(e + 0x00) + ox),
                        (u16)(REG16(e + 0x02) + oy),
                        (u16)(REG16(e + 0x04) + ox),
                        (u16)(REG16(e + 0x06) + oy),
                        (const u8 *)src, LCD_FRAME_A);
        }
        hitbox_set_state((u16)i, (u16)i, 0x00, 0);

        /* The wrap is tested against the list's real length, not against the
         * one the wrap itself writes back. */
        if (v == (short)length && wraps) {
            local_len = (short)(value - 1);
            v = 0;
            wraps = 0;
        }
    }
    return (u16)(v + 1);
}

/* H'20F57C. A run of boxes drawn again from whatever list each one already
 * points at.
 *
 * H'20E5DE and H'20E842 above put a list *into* a run; this one takes each
 * box as it stands. It copies the whole H'12-byte entry into a local first
 * and works from the copy, which is why the fields below are read out of an
 * array rather than out of the table.
 *
 * A box in state 2 is left alone, and so is one not drawn in style 3. A
 * slot of zero puts the box into state 2; anything else is blitted at the
 * box's own coordinates with no origin added, from the stitch descriptor for
 * the five pattern lists and from the icon table for everything else. */
void hitbox_redraw_run(u16 first, u16 last)
{
    short i;

    for (i = (short)first; i <= (short)last; i++) {
        const u32 e = HITBOX_TABLE +
            (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);
        u16 box[9];
        u32 list;
        u16 slot;
        int n;

        for (n = 0; n < 9; n++) box[n] = REG16(e + (u32)(2 * n));

        list = ((u32)box[6] << 16) | (u32)box[7];

        if ((u8)(box[8] >> 8) == 0x02) continue;   /* +H'10, the state */
        if ((u8)box[8] != 0x03) continue;          /* +H'11, the style */

        slot = REG16(list + (u32)(long)(short)(u16)((u16)(box[4] << 1)));
        if (slot == 0) {
            hitbox_set_state((u16)i, (u16)i, 0x02, 0);
            continue;
        }

        slot = REG16(list + (u32)(long)(short)(u16)((u16)(box[4] << 1)));
        if (hitbox_list_is_patterns(list)) {
            bitmap_draw(box[0], box[1], box[2], box[3],
                        (const u8 *)REG32(ITEM_TABLE +
                            (u32)(long)(short)(u16)(ITEM_STRIDE * slot) + 0x08),
                        LCD_FRAME_A);
        } else {
            bitmap_draw(box[0], box[1], box[2], box[3],
                        (const u8 *)REG32(0x001115CEUL +
                            (u32)(long)(short)(u16)((u16)(slot << 2))),
                        LCD_FRAME_A);
        }
    }
}

/* ---- five that most of the screens lean on ----------------------------- */

void screen_store(u8 slot, u8 out);

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is queue_entry_reset, which is
 * itself unreachable.
 *
 * H'22A7B8 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'22A7B8. The six controls of the queue's editing panel, drawn from the
 * entry the cursor is on.
 *
 * With [which] zero all six are done; with anything else just that one, so
 * a control that has moved can be put right without repainting the panel.
 *
 * Zero also means "and check the queue is showing something": the same
 * three questions the picker answers before it will let the screen go. When
 * it will not -- no position, one position, or the cursor at the first --
 * the three flag boxes go plain, the two picture boxes get the first
 * picture of their list, and the last box is greyed, which is the panel
 * with nothing in it.
 *
 * The six, in order: the two mirror flags, the tie-off flag, the needle
 * position, the stitch length, and the box whose meaning depends on what
 * kind of pattern the entry holds -- H'44 for the ones between category
 * H'12 and H'19, H'46 for a category H'16, and greyed for anything else.
 * That box's own value is written as well as its picture, because it is the
 * message the box sends when it is pressed.
 */
void queue_panel_draw(u16 which)
{
    u16 first = 0x0001;
    u16 last = 0x0006;
    u16 i;

    if (which != 0) {
        first = which;
        last = which;
    } else if (!picker_may_leave()) {
        hitbox_set_state(0x0011, 0x0011, 0x00, 0);
        hitbox_set_state(0x0012, 0x0012, 0x00, 0);
        hitbox_set_state(0x0010, 0x0010, 0x00, 0);
        hitbox_blit(0x0013, LCD_FRAME_A, REG32(0x00111332UL));
        hitbox_blit(0x0014, LCD_FRAME_A, REG32(0x0011138EUL));
        hitbox_set_state(0x0015, 0x0015, 0x02, 0);
        return;
    }

    for (i = first; (short)i <= (short)last; i++) {
        switch (i) {
        case 0x0001: {
            const u8 lit = pattern_not_16(queue_entry_number(REG16(0x001158CCUL)))
                ? queue_get_bit7(REG16(0x001158CCUL))
                : queue_get_bit6(REG16(0x001158CCUL));

            hitbox_set_state(0x0011, 0x0011, 0x00, 0);
            if (lit != 0) hitbox_set_state(0x0011, 0x0011, 0x01, 0);
            break;
        }

        case 0x0002: {
            /* The same pair of flags the other way round: which of the two
             * is the one that mirrors depends on the pattern. */
            const u8 lit = pattern_not_16(queue_entry_number(REG16(0x001158CCUL)))
                ? queue_get_bit6(REG16(0x001158CCUL))
                : queue_get_bit7(REG16(0x001158CCUL));

            hitbox_set_state(0x0012, 0x0012, 0x00, 0);
            if (lit != 0) hitbox_set_state(0x0012, 0x0012, 0x01, 0);
            break;
        }

        case 0x0003:
            hitbox_set_state(0x0010, 0x0010, 0x00, 0);
            if (queue_get_bit3(REG16(0x001158CCUL)) != 0) {
                hitbox_set_state(0x0010, 0x0010, 0x01, 0);
            }
            break;

        case 0x0004:
            hitbox_blit(0x0013, LCD_FRAME_A,
                REG32(0x00111332UL + (u32)(long)(short)(u16)
                      ((u16)queue_get_low2(REG16(0x001158CCUL)) << 2)));
            break;

        case 0x0005:
            hitbox_blit(0x0014, LCD_FRAME_A,
                REG32(0x0011138EUL + (u32)(long)(short)(u16)
                      ((u16)queue_get_high4(REG16(0x001158CCUL)) << 2)));
            break;

        case 0x0006:
            if (pattern_category_12_to_19(
                    queue_entry_number(REG16(0x001158CCUL)))) {
                REG16(hitbox_at(0x0015) + 0x08) = 0x0044;
                hitbox_set_state(0x0015, 0x0015, 0x00, 0);
                hitbox_blit(0x0015, LCD_FRAME_A,
                    queue_get_top3(REG16(0x001158CCUL)) != 0
                        ? 0x003B0691UL
                        : 0x003B0722UL);
            } else if (pattern_is_16(
                    queue_entry_number(REG16(0x001158CCUL)))) {
                REG16(hitbox_at(0x0015) + 0x08) = 0x0046;
                hitbox_set_state(0x0015, 0x0015, 0x00, 0);
                hitbox_blit(0x0015, LCD_FRAME_A,
                    REG32(0x001113AEUL + (u32)(long)(short)(u16)
                          ((u16)queue_entry_offset(REG16(0x001158CCUL)) << 2)));
            } else {
                hitbox_set_state(0x0015, 0x0015, 0x02, 0);
            }
            break;

        default:
            break;
        }
    }
}

/* H'20E43C. Whether the message being held has been up long enough.
 *
 * H'115880 is how long, in the ticks H'110D2A counts; zero means nothing is
 * being held and the answer is yes. When the time is up the box the message
 * lit goes back to plain, and -- if H'11588B says the screen was covered --
 * all three buffers are wiped, which is what takes the message away.
 */
u8 message_hold_done(void)
{
    if (REG16(0x00115880UL) == 0) return 0x01;
    if (REG16(0x00110D2AUL) < REG16(0x00115880UL)) return 0x00;

    REG16(0x00115880UL) = 0x0000;

    if (REG16(0x00115896UL) != 0) {
        hitbox_set_state(REG16(0x00115896UL), REG16(0x00115896UL), 0x00, 0);
        REG16(0x00115896UL) = 0x0000;
    }

    if (REG8(0x0011588BUL) != 0) {
        REG8(0x0011588BUL) = 0x00;
        lcd_buffer_fill(LCD_FRAME_A, 0x00);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        lcd_buffer_fill(LCD_SCRATCH, 0x00);
    }
    return 0x01;
}

/* H'20F262. The menu list put into a run of boxes.
 *
 * H'20E5DE does the same for any list; this one is hard-wired to the menu
 * at H'119E48 and leaves out the state changes that one makes, so a box it
 * has drawn keeps whatever state it was in. Boxes drawn in a style other
 * than 3 are not drawn at all, and are greyed instead once the run goes
 * past the end of the list.
 *
 * The coordinates go to the blitter as the box holds them, with the screen
 * origin *not* added -- which is the same asymmetry H'20DFDA has.
 *
 * The answer is the value box one ended up with.
 */
u16 menu_list_fill(u16 first, u16 last, u16 value)
{
    const u16 length = REG16(MENU_LIST);
    short i = (short)first;
    short v = (short)value;

    for (; i <= (short)last; i++, v++) {
        const u32 e = HITBOX_TABLE +
            (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);

        REG32(e + 0x0C) = MENU_LIST;
        REG16(e + 0x08) = (u16)v;

        if (REG8(e + 0x11) != 0x03) {
            /* Not ours to draw. Past the end of the list it goes grey, and
             * the state byte is written straight rather than through
             * H'20DFDA, so nothing is repainted. */
            if (v > (short)length) REG8(e + 0x10) = 0x02;
            continue;
        }

        if (REG16(MENU_LIST + (u32)(long)(short)(u16)((u16)v << 1)) == 0 ||
            v > (short)length) {
            hitbox_set_state((u16)i, (u16)i, 0x02, 0);
            continue;
        }

        {
            const u16 pattern =
                REG16(MENU_LIST + (u32)(long)(short)(u16)((u16)v << 1));
            const u32 rec = ITEM_TABLE +
                (u32)(long)(short)(u16)(ITEM_STRIDE * pattern);

            bitmap_draw(REG16(e + 0x00), REG16(e + 0x02),
                        REG16(e + 0x04), REG16(e + 0x06),
                        (const u8 *)REG32(rec + 0x08), LCD_FRAME_A);
        }
    }

    return REG16(hitbox_at(0x0001) + 0x08);
}

/* H'20F364. The strip filled again after a menu key has asked for a
 * different category.
 *
 * H'11AED4 is the category the key left behind; the first item of it is
 * what the strip starts at. Nothing of that category means the request is
 * simply dropped. The two sewing screens both fill the same run of boxes;
 * H'07 also has the second run beside it, which is the same boxes copied
 * along and drawn again.
 *
 * H'11588A -- "a menu key is waiting" -- goes down whichever way it ends.
 */
void menu_repick(void)
{
    const u16 first = first_item_of_category(REG8(0x0011AED4UL), MENU_LIST);

    /* H'20F382 is MOV.W R5,R5 / BNE: the test is against NOUGHT, as here.
     * It cannot fire. first_item_of_category answers the index it found and
     * ONE when it found nothing -- never nought -- so the ten bytes below
     * are dead in the original too, and no case can reach them. Kept
     * because the original keeps them. */
    if (first == 0) {
        REG8(0x0011588AUL) = 0x00;
        return;
    }

    if (REG8(0x00115883UL) == 0x02) {
        hitbox_set_state(0x0001, 0x000F, 0x00, 0);
        REG16(0x0011A6C0UL) = menu_list_fill(0x0001, 0x000F, first);
        hitbox_select_current(0x0001, 0x000F);
    } else if (REG8(0x00115883UL) == 0x07) {
        hitbox_set_state(0x0001, 0x000F, 0x00, 0);
        REG16(0x0011A6C0UL) = menu_list_fill(0x0001, 0x000F, first);
        hitbox_run_shift(0x000B, 0x000F, 0x0021);
        hitbox_set_state(0x0020, 0x0024, 0x03, 0);
        hitbox_redraw_run(0x0021, 0x0025);
        hitbox_select_current(0x0001, 0x000F);
        hitbox_select_current(0x0021, 0x0025);
    }

    REG8(0x0011588AUL) = 0x00;
}

/* H'21168A. The flag byte of a box, at H'0A of its entry. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'21168A: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

u8 hitbox_flag(u16 index)
{
    return REG8(hitbox_at(index) + 0x0A);
}

/* H'212EA2. The same digits as int_to_decimal, from a longword and without
 * the sign: the divide is the unsigned one and the value can be four
 * thousand million. */
void long_to_decimal(u32 v, char *out)
{
    char *head = out;
    char *tail = out;

    do {
        *tail++ = (char)((u8)(u32)(v % 10) + 0x30);
        v = v / 10;
    } while (v != 0);

    *tail = 0;
    tail--;

    while (head < tail) {
        const char t = *tail;

        *tail = *head;
        *head = t;
        head++;
        tail--;
    }
}

/* H'20D13E. The third bar: the needle position, drawn across rather than up
 * and down. The same shape as the two above -- the whole thing on [fresh],
 * only the difference otherwise, then the limit mark moved and taken off or
 * put back -- with its own four remembered words at H'119E1A.
 *
 * A value of H'28 is the top of it, and the scale is 3.2 pixels a step.
 *
 * The address was H'210148, which is V2's and lands mid-instruction in V1.
 * Two differences come with the right one: the LIMIT IS NOT AN ARGUMENT --
 * H'20D1FA, H'20D2D4, H'20D352 and H'20D386 all read H'FFFEED and mask
 * H'7F, where V2 is passed it -- and the test that blacks the top of the
 * bar is H'20D1AC's `below H'28', not V2's H'27.
 */
#define BAR_N_X0    0x0094
#define BAR_N_X1    0x00A6
#define BAR_N_TOP   0x0021
#define BAR_N_BASE  0x00A1

static u16 bar_n_pixel(long v)
{
    return (u16)(BAR_N_BASE - (u16)(int)((float)v * 3.2f + 0.5f));
}

void bar_needle(u16 value, u8 fresh, u32 buffer, u8 colour)
{
    const u16 limit = (u16)(u8)(REG8(0x00FFFEEDUL) & 0x7F);
    u16 y;

    if (fresh != 0) {
        y = bar_n_pixel((long)(short)value);
        draw_rect(BAR_N_X0, y, BAR_N_X1, BAR_N_BASE, buffer, colour, 0x01);
        if ((short)value < 0x0028) {
            draw_rect(BAR_N_X0, BAR_N_TOP, BAR_N_X1, (u16)(y - 1),
                      buffer, 0x00, 0x01);
        }
        REG16(0x00119E1CUL) = y;
        REG16(0x00119E1AUL) = value;
        REG16(0x00119E1EUL) = 0xFFFF;
        REG16(0x00119E20UL) = 0xFFFF;
        REG16(0x00119E22UL) = bar_n_pixel((long)(short)limit);
    } else if (value != REG16(0x00119E1AUL)) {
        y = bar_n_pixel((long)(short)value);
        if ((short)value > (short)REG16(0x00119E1AUL)) {
            draw_rect(BAR_N_X0, y, BAR_N_X1, (u16)(REG16(0x00119E1CUL) - 1),
                      buffer, colour, 0x01);
        } else {
            draw_rect(BAR_N_X0, REG16(0x00119E1CUL), BAR_N_X1, (u16)(y - 1),
                      buffer, 0x00, 0x01);
        }
        REG16(0x00119E1CUL) = y;
        REG16(0x00119E1AUL) = value;
    }

    if (REG16(0x00119E1EUL) != limit) {
        if ((short)REG16(0x00119E22UL) >= (short)REG16(0x00119E1CUL)) {
            if (REG16(0x00119E20UL) == 0) {
                draw_hline(BAR_N_X0, BAR_N_X1, REG16(0x00119E22UL),
                           buffer, colour);
            }
        } else {
            if (REG16(0x00119E20UL) != 0) {
                draw_hline(BAR_N_X0, BAR_N_X1, REG16(0x00119E22UL),
                           buffer, 0x00);
            }
        }
        REG16(0x00119E22UL) = bar_n_pixel((long)(short)limit);
        REG16(0x00119E1EUL) = limit;
    }

    {
        const u16 on = (u16)(u8)(REG8(0x00FFFEE5UL) & 0x80);

        if (on != REG16(0x00119E20UL)) {
            draw_hline(BAR_N_X0, BAR_N_X1, REG16(0x00119E22UL), buffer,
                       (u8)((REG8(0x00FFFEE5UL) & 0x80) ? colour : 0x00));
            REG16(0x00119E20UL) = (u16)(u8)(REG8(0x00FFFEE5UL) & 0x80);
        }
    }
}
