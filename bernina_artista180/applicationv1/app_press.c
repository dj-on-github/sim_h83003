/* The artista 180 application, rebuilt in C: the module's state machines,
 * the touch hit test, and what a press does.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* ---- the module's state machines, and what they call --------------------
 * H'22BEC4 is the module's own eighteen-state machine, H'23F9D4 the nine
 * states that fetch a pattern, and H'2412C8 the twelve that start and stop
 * the sewing. They call each other and call back into H'22BEC4 through
 * H'232CEC, so the whole cluster is written together and declared here.
 */
void module_state_machine(void);
void module_wait_pass(void);
void module_link_lost(void);
void module_screen_step(void);
void module_fetch_step(u8 *step);
void module_run_step(u8 *step);

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Nothing in the C calls it any more. Its five call sites were all in
 * module_run_step, which is now written against H'231F46; what V1 asks
 * where the port asked this is module_ready_gate (H'234634) in states H'0A
 * and H'0D and module_running_gate (H'234452) in states H'02 and H'0E.
 * There is no fifth site: the port's state H'0F has no V1 counterpart.
 *
 * The address, H'242D46, is V2's, and H'114D71 -- the byte it turns back on
 * first -- is one V1's image never names.
 */
/* H'242D46. Whether the module is in a state that will take a message. The
 * two states that will are H'04 and H'06, and in H'04 bit 3 of H'FFFEC1
 * takes it away again. Refusals hand the link to an owner first. */
/* NOT PLACED. H'242D46 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_can_talk(void)
{
    u8 state;

    if (REG8(0x00114D71UL) != 0) return 0x00;

    state = REG8(0x00FFFEC0UL);
    if (state != 0x04 && state != 0x06) { link_claim(0x03); return 0x00; }
    if (REG8(0x00FFFEC1UL) & 0x08) { link_claim(0x02); return 0x00; }
    return 0x01;
}

/* H'228C30. A percentage with a "%" after it in the first left-hand label,
 * the same shape as H'228BD2's minutes. */
void label_percent_left(u8 value)
{
    int_to_decimal((short)(u16)value, (char *)0x0011EEF4UL);
    REG8(0x0011EEB2UL) = 0x25;   /* '%' */
    REG8(0x0011EEB3UL) = 0x00;
    str_append((char *)0x0011EEF4UL, (const char *)0x0011EEB2UL);
    text_left_94((const char *)0x0011EEF4UL);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_fetch_step, which is unreachable and says so. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'23C732. Stopping the module: four messages sent one after another, with
 * H'11A34A walking the steps and bit H'8000 of H'11A346 held up for the
 * whole run. The caller's step counter moves on at the end.
 *
 * Step three is the odd one: when the link is busy on the H'21 mask it does
 * not wait, it moves on regardless. */
void module_stop_sequence(u8 *step)
{
    const u8 n = REG8(0x0011A34AUL);

    if (n == 0x00) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;

        REG16(0x0011A346UL) |= 0x8000;
        REG8(0x0011EEC3UL) = 0x03;
        REG8(0x00115C50UL) = 0x09;
        link_send_start();
        REG8(0x0011A34AUL) = (u8)(REG8(0x0011A34AUL) + 1);
        return;
    }

    if (n == 0x01) {
        if ((REG8(0x00110C8EUL) & 0x21) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;

        REG8(0x0011EEC3UL) = 0x01;
        link_send_start();
        REG8(0x0011A34AUL) = (u8)(REG8(0x0011A34AUL) + 1);
        return;
    }

    if (n == 0x02) {
        if ((REG8(0x00110C8EUL) & 0x22) != 0) return;
        if (REG8(0x0011EEC0UL) != 0) return;
        if (REG8(0x0011EED8UL) != 0) return;

        REG8(0x0011EEC3UL) = 0x02;
        link_send_start();
        REG8(0x0011A34AUL) = (u8)(REG8(0x0011A34AUL) + 1);
        return;
    }

    if (n == 0x03) {
        if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0 &&
            (REG8(0x00110C8EUL) & 0x22) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) {
            REG8(0x0011EEC3UL) = 0x0F;
            REG8(0x0011EEC4UL) = 0x01;
            link_send_start();
            REG8(0x0011A34AUL) = (u8)(REG8(0x0011A34AUL) + 1);
            return;
        }
        /* every refusal here still moves on -- step three never waits */
        REG8(0x0011A34AUL) = (u8)(n + 1);
        return;
    }

    if (REG8(0x0011EEC0UL) != 0) return;
    if (REG8(0x0011EED8UL) != 0) return;

    *step = (u8)(*step + 1);
    REG8(0x0011A34AUL) = 0x00;
    REG16(0x0011A346UL) = (u16)(REG16(0x0011A346UL) & ~0x8000);
}

/* H'230466. Back to screen H'15 with the panel state set to eight. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'230466: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void module_to_screen_15(void)
{
    REG8(0x00110CC2UL) = 0x08;
    screen_switch(0x15, 0x01, 0x00);
}

/* H'231E98. Message H'03/H'0B sent, waiting for the link both before and
 * after -- a real wait, turning the host service over until it is quiet. The
 * answer handed back is whatever H'11EED8 held at the end, which is always
 * nought, and the caller stores it anyway. */
u8 module_send_0B(void)
{
    for (;;) {
        if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0 &&
            (REG8(0x00110C8EUL) & 0x22) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) break;
        rom_host_service();
    }

    /* H'231ED4. V2 puts H'110CC0 and H'110CBF down here first; this build
     * goes straight to the send. */
    REG8(0x0011EEC3UL) = 0x03;
    REG8(0x00115C4FUL) = 0x0B;
    link_send_start();

    for (;;) {
        if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0) break;
        rom_host_service();
    }

    return 0x00;
}

void link_send_start(void);

/* H'2314EC was never module_run_control. That address is
 * module_measure_first: 32 of its 94 instructions line up there against 24
 * of module_run_control's 235, the opening PUSH.W R6 among them, and what
 * the code does is send message H'03 sub-code H'06, wait for the link,
 * clear H'0FFFF6 and call module_colours_show. A measure command, not a
 * run controller.
 *
 * module_run_control is not in V1 at all. Its whole state is V2's:
 *
 *     H'11F32B  the sub-machine step      18 places in the C, V1 refs 0
 *     H'11F32C                             5 places,          V1 refs 0
 *     H'11F32D  why it stopped            10 places,          V1 refs 0
 *     H'11A349                            53 places,          V1 refs 0
 *     H'11F10C                            15 places,          V1 refs 0
 *
 * V2 calls it from one routine, module_run_step, four times -- H'2413FC,
 * H'241480, H'2417EC, H'241840 -- and the aligned V1 side has no
 * instruction at any of the four. What V1 does instead, at each:
 *
 *   case H'01  H'231FBC  sends, clears H'11EF53 and H'11EF54, SETS bit 5
 *                        of H'110C8D and bumps H'110CB1. V2 clears that bit
 *                        and puts H'110CB1 to one.
 *   case H'02  H'232002  clears bit 5 of H'110C8D inline, if it was set,
 *                        then bumps H'11EF53 and draws the percentage.
 *   case H'0C  H'2321AA  sends and bumps H'110CB1. Nothing else.
 *   case H'0D  H'232212  no trace of it.
 *
 * So the one piece of it V1 keeps -- the bit 5 clear -- is written at the
 * site, under a condition of its own, and the H'110CB1 = 1 that V2's arm
 * does is a bump in V1. The C was doing both: the call set H'110CB1 to one
 * and the line after it incremented that to two.
 *
 * It did no harm in practice, which is why module_state_machine's fifty
 * cases pass over it: module_run_control(H'00) returns at once unless
 * H'11F32D is under H'0A, and module_run_control(H'01) returns at once
 * unless H'110CB1 is nought, which at states H'0C and H'0D it is not. A
 * routine that cannot exist, reached only to turn straight back.
 *
 * module_run_step's own cases H'02 and H'0D need a pass of their own: V1
 * tests bit 5 where the C tests bit 3, and writes H'11EF53 where the C
 * writes H'11F332. It has no cases at all, so nothing will report it.
 */

/* ---- the module key, and what it reaches -------------------------------
 * H'22DD84 is the handler for a key press when the embroidery module is
 * attached, and it is a jump table of twelve: the key codes H'6D, H'70-H'75,
 * H'77-H'79, H'7D and H'81 that H'21A380 names. Nine routines under it are
 * written here.
 *
 * A sentence here used to have the handler waiting on the module's own
 * state machine at H'22BEC4, and call that address missing from the build.
 * Both halves were wrong. H'22BEC4 is module_state_machine in
 * app_modmath.c, which claims the address in its own comment; and V1's
 * H'22DD84 does not reach it at all -- H'22BEC4 appears nowhere between
 * H'22DD84 and its first RTS at H'22DF4C. It was describing V2's shape.
 * The only calls to module_state_machine in this build are
 * module_reset_wait's and app_module.c's, and the handler's own comment at
 * H'22DD84 sets out in detail what it does and does not do.
 */

void link_delay(u16 units);
void link_send_start(void);

/* NO V1 ADDRESS: inlined. V1 has no accessor for this -- H'100C80 is
 * written out as a constant where it is wanted, which in V1 is H'236A78
 * inside module_version_text and the two places the C calls this from. The
 * H'23C690 it carried is V2's, and in V1 it is in the middle of the ROM's
 * own tail. It is kept as a helper of the port's because two places want
 * it, and it keeps no address rather than a wrong one.
 *
 * Where the module's replies land. */
u32 module_reply_buffer(void)
{
    return 0x00100C80UL;
}

/* V3 empties the first screen store at H'230E6E -- H'2580 words at
 * H'0ECB10 -- from one place, its module_key's H'74 arm. This build's H'74
 * arm does not call it, and nothing in the V2 image walks that many words
 * anywhere, so the routine is not here.
 */


/* H'228118 and H'22815C. The embroidery panel put away into the first store:
 * a box from H'26,H'53 to H'C1,H'EA, and only when H'11EF36 says there is
 * one. The ROM has it twice, byte for byte, the same way it has H'22B642 and
 * H'22B642 -- so it is written twice here as well. */
void embroidery_panel_save(void)
{
    /* No test on H'11EF36 here, where V3 has one. */
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                LCD_FRAME_A, 0x000E8B00UL);
}

void embroidery_panel_save_b(void)
{
    /* Nor here. */
    region_copy(0x0026, 0x0053, 0x00C1, 0x00EA, 0x0053,
                LCD_FRAME_A, 0x000E8B00UL);
}

/* H'22CF0C. The module's cursor rubbed out: a twenty-five pixel box around
 * H'11EF2C, H'11EF2E fetched back from the third store, and the position
 * forgotten. H'110CCA is set on the way in whatever else happens. */
void module_cursor_erase(void)
{
    REG8(0x00110CCAUL) = 0x01;

    if (REG8(0x00110CC9UL) != 0x01) return;

    REG8(0x00110CC9UL) = 0x00;

    if (REG16(0x0011EF2CUL) != 0 && REG16(0x0011EF2EUL) != 0)
        region_copy((u16)(REG16(0x0011EF2CUL) - 0x0C),
                    (u16)(REG16(0x0011EF2EUL) - 0x0C),
                    (u16)(REG16(0x0011EF2CUL) + 0x0C),
                    (u16)(REG16(0x0011EF2EUL) + 0x0C),
                    (u16)(REG16(0x0011EF2EUL) - 0x0C),
                    0x000F2100UL, LCD_FRAME_A);

    REG16(0x0011EF2CUL) = 0x0000;
    REG16(0x0011EF2EUL) = 0x0000;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is module_menu_screen, which has no V1 address and which nothing calls. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2408C6. Bit 1 of H'110CDB set when there is a pattern to be going on
 * with: either one waiting in H'11A34C, or the current slot's record says
 * kind three. */
/* NOT PLACED. H'2408C6 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void pattern_mark_ready(void)
{
    if (REG8(0x0011A34CUL) == 0 && REG8(PAT_B(0x03)) != 0x03) return;

    REG8(0x00110CDBUL) |= 0x02;
}

/* H'2287C6. Asks the module to go home, and says whether it was already on
 * its way. H'110CC5 is the ask; H'FFFEC6 has to be at rest, and at rest here
 * means nought ALONE -- H'2287D6 is a bare BNE where V2's H'2305E0 lets H'05
 * through too. When there is no ask, a module already homing has its step
 * counter put back to one and the answer is H'01.
 *
 * The two branches share their tail, so a module that is asked while
 * H'FFFEC6 is busy falls into the second test rather than leaving. */
u8 module_home_request(void)
{
    if (REG8(0x00110CC5UL) != 0) {
        const u8 state = REG8(0x00FFFEC6UL);

        if (state == 0x00) {
            REG8(0x00FFFEC4UL) |= 0x20;
            REG8(0x00110C9CUL) = 0x01;
            REG8(0x00110C98UL) = 0x07;
            REG8(0x00110C9BUL) = 0x00;
            /* V3 clears H'110D26 here. The shift model had put that byte on
             * top of this one, so the store landed here and undid the H'08
             * two lines up. There is no such byte in this build. */
            if (REG8(0x00110CC6UL) != 0) {
                REG8(0x00110CC6UL) = 0x00;
                REG8(0x00110C8EUL) &= (u8)~0x01;
                REG8(0x00110C8EUL) &= (u8)~0x02;
            }
            return 0x00;
        }
    }

    if (REG8(0x00110C9CUL) != 0) {
        REG8(0x00110C9BUL) = 0x01;
        return 0x01;
    }
    return 0x00;
}

/* H'231F0C. The end of a talk to the module, but only from three of the
 * hardware's states. ITU1 is handed back, the machine parked, and ITU1
 * borrowed again -- in that order, which is the order the ROM has. */
void module_talk_end(void)
{
    const u8 state = REG8(0x00FFFEC0UL);

    if (state != 0x04 && state != 0x06 && state != 0x07) return;

    REG8(0x00110CD0UL) = 0x01;
    itu1_return();
    /* H'231F2C. A counter bumped between handing ITU1 back and parking. */
    REG8(0x00FFFD44UL) = (u8)(REG8(0x00FFFD44UL) + 1);
    module_park();
    itu1_borrow();
}

/* H'232B76. The module started again from nothing: the link brought up, a
 * message H'04/H'06 sent, and a quarter-second wait for the answer. Bit 7 of
 * H'110C8F is the answer having arrived.
 *
 * V2 raises H'114D72 and clears H'114D73 between H'110CD0 and the call to
 * module_talk_end; V1 has neither store -- H'232BD4 goes straight to the
 * BSR. The same pair is missing from module_press's H'241E24 arm, which is
 * noted there, so dropping it looks like one decision rather than two. */
void module_restart(void)
{
    if (REG8(0x0011EEC0UL) != 0 || REG8(0x0011EED8UL) != 0) return;

    sci0_module_init();
    link_delay(0x000A);
    REG8(0x0011EEC3UL) = 0x04;
    REG8(0x0011EEC4UL) = 0x06;
    link_send_start();
    link_delay(0x00FA);

    if (!(REG8(0x00110C8FUL) & 0x80)) return;

    REG8(0x00FFFEC4UL) |= 0x01;
    REG8(0x00FFFEC4UL) |= 0x20;
    REG8(0x00110CACUL) = 0x03;
    REG8(0x00110CD0UL) = 0x00;
    module_talk_end();
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'247D12. Waits for the module to name itself: five bytes at the head of
 * the reply buffer against five in the machine's own identity block at
 * H'200103, tried up to H'9C4 times with a delay between. Returns H'01 when
 * they matched and H'00 when the tries ran out.
 *
 * The two sides are compared as words, and the ROM's byte is sign extended
 * while the module's is not, so any expected byte of H'80 or over could
 * never match. None of the five is.
 */
/* NOT PLACED. H'247D12 is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

u8 module_identify(void)
{
    short n;

    for (n = 0; n <= 0x09C4; n++) {
        const u32 buf = module_reply_buffer();
        u8 i, same = 0;

        for (i = 0; i <= 0x04; i++) {
            if ((u16)REG8(buf + i) ==
                (u16)(short)(signed char)REG8(0x00200103UL + i)) same++;
        }
        if (same >= 0x05) break;
        link_delay(0x0001);
    }

    return n >= 0x09C4 ? 0x00 : 0x01;
}

/* H'237516. The ROM's memmove, and it is a proper one: an overlap where the
 * source is below the destination is copied backwards so it does not eat its
 * own tail. The loop count is tested before the decrement, so a length of
 * zero copies nothing. */
void *mem_move(void *dst, const void *src, u32 len)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    u32 n = len;

    if ((u32)s <= (u32)d && (u32)s + len >= (u32)d) {
        d += len;
        s += len;
        while (n != 0) { n--; *--d = *--s; }
        return dst;
    }
    while (n != 0) { n--; *d++ = *s++; }
    return dst;
}

/* H'21A062. One of four stored screens copied to or from the front buffer.
 * They sit at H'0ECB10 and every H'4B00 after it -- one whole screen each --
 * and [out] says which way the copy goes. */
void screen_store(u8 slot, u8 out)
{
    u32 at;

    switch (slot) {
    case 0x01: at = 0x000E8B00UL; break;
    case 0x02: at = 0x000ED600UL; break;
    case 0x03: at = 0x000F2100UL; break;
    case 0x04: at = 0x000F6C00UL; break;
    default: return;
    }

    if (out != 0) region_copy(0x0000, 0x0000, 0x013F, 0x00EF, 0x0000,
                              LCD_FRAME_A, at);
    else          region_copy(0x0000, 0x0000, 0x013F, 0x00EF, 0x0000,
                              at, LCD_FRAME_A);
}

void link_delay(u16 units);

/* H'236360. Waits for the link to go quiet, giving up after a hundred turns
 * of H'0A units each. Returns 1 when it went quiet and 0 when it did not.
 *
 * The test is written out twice in the original, the same three conditions
 * each time, and then a fourth on bit 5 of H'110C8E. Reproduced as it is. */
/* H'236360. The link waited on, up to H'64 passes.
 *
 * The busy arm is five instructions longer than V2's: the two bytes the
 * host watches -- H'110C8E into H'FFFD3E and H'110D15 into H'FFFD3D -- are
 * published, the host link is turned over, and the wait is H'32 rather than
 * V2's H'0A. */
u8 link_wait_idle(void)
{
    u8 n;

    for (n = 0; n < 0x64; n++) {
        if ((REG8(0x00110C8EUL) & 0x21) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0 &&
            (REG8(0x00110C8EUL) & 0x22) == 0 &&
            REG8(0x0011EEC0UL) == 0 && REG8(0x0011EED8UL) == 0 &&
            !(REG8(0x00110C8EUL) & 0x20)) {
            return 0x01;
        }
        REG8(0xFFFD3EUL) = REG8(0x00110C8EUL);
        REG8(0xFFFD3DUL) = REG8(0x00110D15UL);
        rom_host_service();
        link_delay(0x0032);
    }
    return 0x00;
}

void picker_arrows(u16 back_box, u16 on_box, u8 fresh)
{
    if (fresh != 0) {
        if ((short)PICK_POS > (short)PICK_FIRST) {
            REG8(0x0011AFE2UL) = 0x01;
            hitbox_blit(back_box, LCD_FRAME_A, ARROW_BACK_ON);
        } else {
            REG8(0x0011AFE2UL) = 0x00;
            hitbox_blit(back_box, LCD_FRAME_A, ARROW_BACK_OFF);
        }
        if ((short)PICK_POS < (short)PICK_LAST) {
            REG8(0x0011AFE3UL) = 0x01;
            hitbox_blit(on_box, LCD_FRAME_A, ARROW_ON_ON);
        } else {
            REG8(0x0011AFE3UL) = 0x00;
            hitbox_blit(on_box, LCD_FRAME_A, ARROW_ON_OFF);
        }
        return;
    }

    if (PICK_POS == PICK_FIRST) {
        if (REG8(0x0011AFE2UL) != 0) {
            REG8(0x0011AFE2UL) = 0x00;
            hitbox_blit(back_box, LCD_FRAME_A, ARROW_BACK_OFF);
        }
    } else if ((short)PICK_POS > (short)PICK_FIRST) {
        if (REG8(0x0011AFE2UL) == 0) {
            REG8(0x0011AFE2UL) = 0x01;
            hitbox_blit(back_box, LCD_FRAME_A, ARROW_BACK_ON);
        }
    }

    if (PICK_POS == PICK_LAST) {
        if (REG8(0x0011AFE3UL) != 0) {
            REG8(0x0011AFE3UL) = 0x00;
            hitbox_blit(on_box, LCD_FRAME_A, ARROW_ON_OFF);
        }
    } else if ((short)PICK_POS < (short)PICK_LAST) {
        if (REG8(0x0011AFE3UL) == 0) {
            REG8(0x0011AFE3UL) = 0x01;
            hitbox_blit(on_box, LCD_FRAME_A, ARROW_ON_ON);
        }
    }
}

/* H'20FB3C. The box carrying the current speed found, lit, and its item
 * drawn in the preview panel. */
void hitbox_select_current(u16 first, u16 last)
{
    const u16 box = hitbox_find(first, last, REG16(0xFFFEE0UL));

    if (hitbox_kind(box) == 0x01) hitbox_set_state(box, box, 0x00, 0);
    hitbox_set_state(box, box, 0x01, 0);
    item_preview(REG16(0xFFFEE0UL));
}

/* ---- the touch hit test -----------------------------------------------
 * H'20DD0C, and H'211252 beside it. Which box the operator pressed.
 *
 * The panel leaves a raw reading in H'FFFED9 and H'FFFEDA and the two are
 * turned into screen coordinates by a straight line each -- gain at H'119E30
 * and H'119E34, offset at H'119E38 and H'119E3C, all four single-precision
 * floats. Below 5 on either axis means nothing is being touched.
 *
 * The answer is one of three codes: 2 for "nothing to do", 3 for "this box,
 * act on it". The value the box stands for and its index go back through
 * two pointers.
 *
 * H'211252 is the same thing for a press that arrives down the serial link
 * rather than off the glass: H'11F547 and H'11F548 holding H'CA say a host
 * is driving, and then the box number comes from H'11F549.
 */
static float float_at(u32 a)
{
    union { u32 u; float f; } v;

    v.u = REG32(a);
    return v.f;
}

/* H'211722. What a press actually does. Written out below the two hit
 * tests, once everything it calls exists. */
void screen_action(u16 value, u16 index, u8 second);

/* The value a box stands for, and the two halves of a range on the screens
 * that edit one. */
static u16 hitbox_value_of(u32 e, u16 *out_value)
{
    const u32 list = REG32(e + 0x0C);

    if (list == 0) {
        *out_value = REG16(e + 0x08);
        return *out_value;
    }

    *out_value = REG16(list +
        (u32)(long)(short)(u16)(REG16(e + 0x08) << 1));

    /* H'20DEF4 goes straight on to touch_allowed. V2's H'2115A4 arrives
     * there through a screen test -- H'44, H'30 or H'45 -- that pushes the
     * old H'11A6C0 down into H'119E98 and takes H'11A6C0 for the box, and
     * clears both for a flagged box on any other screen. V1 reads H'115883
     * once in the whole routine, at H'20DD56, and writes neither byte: the
     * pair of them is V2's. */
    return *out_value;
}

/* What both of them do once a box has been picked: the beep, the action if
 * one is due, and the hold-off that keeps one press from reading as many.
 * [seen] is where the last value is remembered -- the two have one each. */
static u8 hitbox_press(u32 e, u16 value, u16 index, u32 seen)
{
    if (touch_allowed(value) == 0) return 0x02;

    message_beep((u16)((REG8(e + 0x0A) == 0x01) ? 0x0001 : 0x0002));

    if (REG8(0x00115889UL) != 0) {
        screen_action(value, index,
                      (u8)((REG8(e + 0x0A) == 0x01) ? 0x00 : 0x01));
        REG16(seen) = 0xFFFF;
        return 0x02;
    }

    if (value != REG16(seen)) {
        REG16(seen) = value;
        touch_holdoff_start();
        return 0x03;
    }

    if (touch_holdoff_done() != 0) return 0x03;
    return 0x02;
}

/* remote_hit is not in this build.
 *
 * V3 has a second way into the hit test: two bytes at H'11F547 and H'11F548
 * both holding H'CA mean a press is being supplied from somewhere other than
 * the panel, and the box number comes from H'11F549 rather than from
 * coordinates. V2 has none of it -- there is no routine at the address the
 * V3 one maps to, nothing calls it, and the three bytes it works through do
 * not exist in this build's RAM. That is why they are three of the addresses
 * the shift model could not place.
 *
 * Three cases called "touch_hit remote host=CA box=00/02/09" were carried
 * with it, and since there are no bytes to set they were the same run as
 * the no-touch case three times over. Dropped; the one that remains is
 * "touch_hit (no touch at all)".
 */

/* H'20DD0C. */
u8 touch_hit(u16 first, u16 last, u16 *out_value, u16 *out_index)
{
    u16 ox, oy;
    u32 table;
    short i;

    if (REG8(0xFFFED9UL) < 0x05 || REG8(0xFFFEDAUL) < 0x05) {
        REG16(0x001158A2UL) = 0xFFFF;
        REG8(0x001158A1UL) = 0x00;
        return 0x02;
    }

    if (REG8(0x001158A0UL) != REG8(0x00115883UL)) {
        REG8(0x001158A0UL) = REG8(0x00115883UL);
        REG8(0x0011AEE8UL) = 0x01;
    }

    /* A screen that has just changed swallows the press that is still down
     * from the last one. */
    if (REG8(0x001158A1UL) != 0 && REG8(0x0011AEE8UL) != 0) return 0x02;
    if (REG8(0x001158A1UL) == 0 && REG8(0x0011AEE8UL) != 0) REG8(0x0011AEE8UL) = 0x00;
    REG8(0x001158A1UL) = 0x01;

    REG16(0x0011A6BAUL) = (u16)(int)
        ((float)(u32)REG8(0xFFFED9UL) * float_at(0x00119E30UL) +
         float_at(0x00119E38UL));
    REG16(0x0011A6BCUL) = (u16)(int)
        ((float)(u32)REG8(0xFFFEDAUL) * float_at(0x00119E34UL) +
         float_at(0x00119E3CUL));

    ox = HITBOX_X0;
    oy = HITBOX_Y0;
    table = HITBOX_TABLE;

    for (i = (short)first; i <= (short)last; i++) {
        const u32 e = table +
            (u32)(long)(short)(u16)(HITBOX_STRIDE * (u16)i);

        if (REG8(e + 0x10) == 0x02) continue;
        if ((short)(REG16(e + 0x00) + ox) > (short)REG16(0x0011A6BAUL)) continue;
        if ((short)(REG16(e + 0x04) + ox) < (short)REG16(0x0011A6BAUL)) continue;
        if ((short)(REG16(e + 0x02) + oy) > (short)REG16(0x0011A6BCUL)) continue;
        if ((short)(REG16(e + 0x06) + oy) < (short)REG16(0x0011A6BCUL)) continue;

        *out_index = (u16)i;
        hitbox_value_of(e, out_value);

        return hitbox_press(e, *out_value, (u16)i, 0x001158A2UL);
    }
    return 0x02;
}

/* Every one of these is a leaf of the dispatch above, and every one of them
 * is four instructions that pick a record and branch out. They are the table
 * entries, not routines, so they are written above as numbers:
 *
 * H'2118B2  H'211910  H'211B4C  H'211B88  H'211BA2  H'211BBC  H'211BD6  H'211BF0
 * H'211C0A  H'211C24  H'211C3E  H'211C58  H'211C72  H'211C8C  H'215C30  H'215C6C
 * H'211CC0  H'211CDA  H'211D16  H'211D30  H'211D4A  H'211D64  H'211D7E  H'211D98
 * H'211DB2  H'211DCC  H'211DE6  H'211E00  H'211E1A  H'211E34  H'211E4E  H'211E68
 * H'211E82  H'215E62  H'211E9C  H'211EB6  H'211ED0  H'211EEA  H'211F04  H'215EFE
 * H'215F18  H'215F32  H'215F4C  H'211F1E  H'211F36  H'21601E  H'211FAE  H'212086
 * H'21626C  H'212124  H'21214A  H'21216A  H'21218A  H'21632A  H'21613A  H'216154
 * H'21616E  H'216188  H'2121A4  H'2121BC  H'2123A2  H'2120EA  H'2123BC  H'2123D6
 * H'2123F0  H'21240A  H'212424  H'21243E  H'212458  H'212472  H'216618  H'21248C
 * H'2124C0  H'2124DA  H'2163C2  H'212512  H'212538  H'21647A  H'21255E  H'21257E
 * H'2125A4  H'2125CA  H'2164FC  H'216516  H'216530  H'2125EA  H'212604  H'21261C
 * H'2126B4  H'2126CC  H'212856  H'212892  H'2128C4  H'2128DE  H'2128F8  H'212912
 * H'21292C  H'212946  H'212960  H'21297A  H'212994  H'2129AE  H'2129C8  H'2129E2
 * H'2129FC  H'212A16  H'212A30  H'212A4A  H'212A64  H'216C4C  H'216C66  H'212A7E
 * H'212A98  H'212AB2  H'212ACC  H'212AE6  H'212B00  H'212B1A  H'212B34  H'212B4E
 * H'212B68  H'212B82  H'212B9C  H'212BB6  H'212BD0  H'212BEA  H'212C04  H'212C1E
 * H'212C38  H'212C52  H'212C6C  H'216E88  H'212CA0  H'216CFA  H'212D16  H'212D2E
 * H'212D46
 */

/* The value on the box, 1 to H'87, on the fifteen screens that share one
 * table. H'211930.
 *
 * V2's is 130 entries where this is 135, and the five extra are not on the
 * end: three runs have slid down by five and by nine. H'011C and H'0120 sit
 * at H'49 and H'4A here and at H'40 and H'41 there; the five records from
 * H'4E to H'51 here are at H'45 to H'48 there; the pair of screen-H'35
 * entries are at H'70 and H'71 here and at H'6B and H'6C there; and the
 * last two are at H'85 and H'87 instead of H'80 and H'82. Entry 8 is a
 * plain H'C8 here, not the with-the-module test, and H'4D's test is the
 * H'D4/H'D0 one rather than H'1CC/H'1C8.
 */
static const u16 help_by_value[] = {
    /*  1 */ 0x00A8, 0x00B4, 0x00A4, 0x00B0, 0x00BC, 0x00C0, 0x00C4, 0x00C8,
    /*  9 */ 0x00A0, 0x00AC, 0x00CC, 0x009C, 0x00E8, 0x00DC, 0x00E0, 0x00E4,
    /* 11 */ 0x0108, 0x00F4, 0x00F8, 0x00FC, 0x00F0, HELP_NONE, 0x0124,
             0x0128,
    /* 19 */ 0x00EC, 0x0110, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE,
    /* 21 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 29 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 31 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 39 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 41 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 49 */ 0x011C, 0x0120, HELP_NONE, HELP_NONE, HELP_MODULE_0D4, 0x0104,
             0x00D8, 0x0100,
    /* 51 */ 0x010C, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE,
    /* 59 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 61 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 69 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_SCREEN35,
    /* 71 */ HELP_SCREEN35, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 79 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 81 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, 0x01B0, HELP_NONE,
             0x00B8,
};

/* H'2120FE. Six boxes, written out as a chain of comparisons. V2's arm has
 * a seventh (H'01D8) that this build has not got. */
static const u16 help_menu_35[] = {
    0x0164, 0x0168, 0x012C, 0x012C, 0x0170, 0x016C,
};

/* H'2121DC. A hundred and seven boxes, numbered from five -- the arm takes
 * H'05 off the value and lets through H'00 to H'6A. V2's table is this one
 * five entries earlier: its H'0174 is at H'56 and this one's is at H'5B.
 * Written out from one so help_from can index it the way it indexes the
 * others, with the first four not there.
 */
static const u16 help_menu_21[] = {
    /*  1 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, 0x0148, HELP_NONE,
             HELP_NONE, HELP_NONE,
    /*  9 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, 0x0180,
    /* 17 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 25 */ 0x0150, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE,
    /* 33 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 41 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 49 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 57 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 65 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 73 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 81 */ HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE, HELP_NONE,
             HELP_NONE, HELP_NONE, HELP_NONE,
    /* 89 */ HELP_NONE, HELP_NONE, 0x0174, 0x0168, 0x0178, 0x017C, 0x013C,
             0x013C,
    /* 97 */ 0x013C, 0x0130, 0x0134, 0x0138, 0x0140, 0x0144, 0x0144,
             0x0144,
    /*105 */ 0x0144, 0x0144, 0x0144, 0x0144, 0x0144, 0x0144, 0x014C,
};

/* H'21250C. Written out as a chain of comparisons here rather than as a
 * table, and the topics sit at different box numbers from V3's H'2163E2:
 * H'0158 at five to seven instead of nine to eleven, H'0140 at eight
 * instead of twelve, and the three H'01F0 boxes are not here at all. */
static const u16 help_menu_22[] = {
    0x0174, 0x0154, 0x0154, 0x0154, 0x0158, 0x0158, 0x0158, 0x0140,
    0x015C, 0x015C, 0x015C, 0x0160, 0x0160, 0x0160, 0xFFFF, 0xFFFF,
    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
    0x0150,
};

/* The kinds of pattern, and a record for each. The keys are at H'212732
 * and the handlers at H'21278C, counting down as the search counts up --
 * the same reversed-table idiom the service dispatcher uses.
 *
 * Forty-seven of them against V2's fifty-four: V2 has kinds H'27 and H'28
 * between H'19 and H'29, and five more (H'015A to H'015E) on the end. Kinds
 * H'01 and H'02 are tests here rather than plain records, and H'0148 is a
 * plain H'7C where V2 tests for the module.
 */
static const u16 help_kind_key[] = {
    0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008,
    0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F, 0x0010,
    0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018,
    0x0019, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039,
    0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x0146, 0x0148,
};
static const u16 help_kind_value[] = {
    HELP_KIND_01, HELP_KIND_02, 0x000C, 0x0010, 0x0014, 0x0018, 0x0018,
    0x001C,
    0x0020, 0x0024, 0x0028, 0x002C, 0x0030, 0x0034, 0x0038, 0x003C,
    0x0040, 0x0028, 0x0030, 0x0024, 0x0044, 0x0048, 0x0048, 0x004C,
    0x004C, 0x0190, 0x0194, 0x0198, 0x019C, 0x01A0, 0x01A4, 0x01A8,
    0x01AC, 0x0050, 0x0054, 0x0058, 0x005C, 0x0060, 0x0064, 0x0068,
    0x006C, 0x0070, 0x0074, 0x0078, 0x0078, 0x018C, 0x007C,
};

/* And if the kind is not in that table, the pattern's category,
 * H'04 to H'0E. H'212CD2. The same eleven records as V2 has, one category
 * number lower: the arm here takes H'04 off the value, not H'05. */
static const u16 help_by_category[] = {
    0x0088, 0x0090, 0x0088, 0x0088, 0x0090, 0x0088, 0x0088, 0x0090,
    0x0088, 0x0090, 0x008C,
};

/* One record chosen. The five values above H'FF00 are the ones the original
 * spells out with a test rather than a table entry. */
static void help_pick(u16 code)
{
    u16 offset = code;

    switch (code) {
    case HELP_NONE:
        return;
    case HELP_SCREEN35:
        offset = (u16)((REG8(0x00115887UL) == 0x35) ? 0x0094 : 0x0098);
        break;
    /* ONE of V2's four module tests survives. No table in this build
     * names HELP_MODULE_1E0, HELP_MODULE_1CC or HELP_MODULE_1D4: the three
     * values V2 tests the configuration for are plain records here --
     * H'C8 at value 8, H'1C8's place taken by the H'D4/H'D0 test below,
     * and H'7C at kind H'0148 -- which is what the two notes above the
     * tables say. The three arms could not run and are gone. V1's picker
     * has exactly two configuration tests besides this one, at H'21284C
     * and H'212888, and they are the two HELP_KIND arms. */
    case HELP_MODULE_0D4:
        offset = (u16)((REG8(0x57FF80UL) == 0xAA) ? 0x00D4 : 0x00D0);
        break;
    case HELP_KIND_01:
        offset = (u16)((REG8(0x57FF80UL) == 0xB4) ? 0x0004 : 0x0184);
        break;
    case HELP_KIND_02:
        offset = (u16)((REG8(0x57FF80UL) == 0xB4) ? 0x0008 : 0x0188);
        break;
    default:
        break;
    }
    REG32(0x00111940UL) = REG32(TABLE_SLOT(0) + (u32)offset);
}

/* No record: the screen the press was on is put back, and on most of the
 * paths the picker cursor is set going again. */
static void help_give_up(int cursor)
{
    screen_switch(REG8(0x00115887UL), 0x04, 0x00);
    if (cursor) picker_cursor(0x03);
}

/* The eleven screens that do not share the big table. */
static void help_from(const u16 *table, u16 n, u16 v, int cursor)
{
    if ((u16)(v - 1) > (u16)(n - 1)) {
        help_give_up(cursor);
        return;
    }
    if (table[v - 1] == HELP_NONE) {
        help_give_up(cursor);
        return;
    }
    help_pick(table[v - 1]);
}

/* H'2118B2. Screens H'25 and H'26: values 1 to 4 share one record, and
 * value 5 has its own. */
static void help_screen_25(u16 v)
{
    if ((short)v >= 0x0001 && (short)v <= 0x0004) {
        help_pick(0x0084);                 /* V2 tests for the module */
        return;
    }
    if (v == 0x0005) {
        help_pick(0x0080);
        return;
    }
    help_give_up(0);
}

/* H'211F36, H'21601E, H'211FAE, H'212086, H'21261C. Five screens with a
 * handful of values each, written out as tests rather than as a table. */
static void help_screen_13(u16 v)
{
    if (v == 0x0017)      help_pick(0x0124);
    else if (v == 0x0018) help_pick(0x0128);
    else if (v == 0x001A) help_pick(0x0110);
    else                  help_give_up(0);
}

static void help_screen_38(u16 v)
{
    if (v == 0x0010)      help_pick(0x0124);
    else if (v == 0x0011) help_pick(0x0128);
    else if (v == 0x0012) help_pick(0x011C);
    else if (v == 0x0013) help_pick(0x0120);
    else if (v == 0x0014) help_pick(0x00DC);
    else if (v == 0x0015) help_pick(0x0150);
    else                  help_give_up(0);
}

static void help_screen_24(u16 v)
{
    if (v == 0x0001)      help_pick(0x0170);
    else if (v == 0x0002) help_pick(0x0170);
    else if (v == 0x0019) help_pick(0x0150);
    else                  help_give_up(0);
}

static void help_screen_37(u16 v)
{
    /* H'21261C. V2 has H'01E4 at value 3 and H'01E8 at value 4; this
     * build has neither, and its first record is H'0174, not H'0164. */
    if (v == 0x0001)      help_pick(0x0174);
    else if (v == 0x0002) help_pick(0x0180);
    else if (v == 0x0014) help_pick(0x00DC);
    else if (v == 0x0015) help_pick(0x0150);
    else                  help_give_up(0);
}

/* ---- the other half: a press on the second box of a pair ---------------
 * H'2126CC. Here the record comes from what kind of pattern the value names
 * rather than from the value itself. Field H'14 of the descriptor is the
 * kind and field H'17 the category, and the category is the fallback.
 */
/* ADDRESS IS RIGHT, and not an entry: H'2126CC is 24 bytes into H'2126B4
 * and is reached by the branch out of the kind test, the arm before it
 * ending in BRA H'212D5A. Nothing calls it. */
static void help_by_pattern(u16 v)
{
    const u32 rec = ITEM_TABLE +
        (u32)(long)(short)(u16)(ITEM_STRIDE * v);
    const u16 kind = REG16(rec + 0x14);
    u16 k;

    for (k = 0; k < 47; k++) {
        if (help_kind_key[k] == kind) {
            help_pick(help_kind_value[k]);
            return;
        }
    }

    {
        const u8 cat = REG8(rec + 0x17);

        if ((u8)(cat - 4) > 0x0A) {
            help_give_up(0);
            return;
        }
        help_pick(help_by_category[cat - 4]);
    }
}

static void help_no_flag(u16 v)
{
    const u8 screen = REG8(0x00115887UL);

    /* H'2126CC. Three screens are the whole of it: V2 has a fourth arm for
     * screen H'41 that switches and puts H'01 in H'11A662, and this build
     * goes straight on to the pattern's kind. */
    if (screen == 0x13 || screen == 0x14 || screen == 0x38) {
        screen_switch(screen, 0x04, 0x00);
        return;
    }
    help_by_pattern(v);
}

/* H'211722. */
void screen_action(u16 value, u16 index, u8 second)
{
    const u8 from = REG8(0x00115883UL);

    REG8(0x00115889UL) = 0x00;

    /* The two screens that are themselves the help are not remembered, and
     * a press on one of them does nothing at all. */
    if (from != 0x08 && from != 0x3E) screen_remember(0x04);

    if (hitbox_kind(index) == 0) message_show_held(index);

    if (REG8(0x00115883UL) == 0x08 || REG8(0x00115883UL) == 0x3E) return;

    screen_switch(0x08, 0x04, 0x00);

    if (second == 0) {
        help_no_flag(value);
        return;
    }

    switch (REG8(0x00115887UL)) {
    case 0x25: case 0x26:
        help_screen_25(value);
        break;
    case 0x13: case 0x14:
        help_screen_13(value);
        break;
    case 0x38:
        help_screen_38(value);
        break;
    case 0x24:
        help_screen_24(value);
        break;
    case 0x23:
        help_from(help_menu_35, 6, value, 0);
        break;
    case 0x15:
        help_from(help_menu_21, 0x6F, value, 0);
        break;
    case 0x16:
        help_from(help_menu_22, 0x19, value, 0);
        break;
    case 0x37:
        help_screen_37(value);
        break;
    /* H'211910. Fifteen screens, where V2 has twenty: H'30, H'3F, H'45,
     * H'46 and H'47 are not among them -- and the last three could not be,
     * because V1's dispatch stops at H'42 where V2's stops at H'47. The
     * give-up here moves no cursor; V2's does. */
    case 0x02: case 0x03: case 0x04: case 0x07: case 0x09:
    case 0x0A: case 0x0C: case 0x0D: case 0x2C: case 0x2D:
    case 0x33: case 0x34: case 0x35: case 0x36: case 0x42:
        if ((u16)(value - 1) > 0x0086) {
            help_give_up(0);
            break;
        }
        if (help_by_value[value - 1] == HELP_NONE) {
            help_give_up(0);
            break;
        }
        help_pick(help_by_value[value - 1]);
        break;
    default:
        /* Everything else, and anything outside H'02 to H'42. Screen H'41
         * lands here: V2 has an arm of its own for it. */
        screen_switch(REG8(0x00115887UL), 0x04, 0x00);
        break;
    }
}
