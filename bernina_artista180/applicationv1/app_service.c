/* The artista 180 application, rebuilt in C: bringing the machine up, the
 * diagnostics screen and service mode.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"
#include "app_keys.h"

/* ---- bringing the machine up -------------------------------------------
 * H'2064EA, the spine of the whole start-up: nineteen calls in order, with
 * the settings copy written out in the middle of them.
 *
 * The order is V1's, read off H'2064EA, and it is not V2's. The two the C
 * had early -- the I2C bus and the configuration copy to the EEPROM -- are
 * third and second from last here; pattern_flags_clear_all and the clear
 * of bit 4 of H'FFFEF8 are in the middle and the C had neither; and the
 * last call is keys_scan_settled, not display_init.
 *
 * Four of the nineteen had been reading V2's addresses, which is what made
 * them look absent from V1's map:
 *
 *   H'20678C  port_c_init
 *   H'207770  analog_input_init     (its case had named i2c_init's H'200C22)
 *   H'20D99E  display_init
 *   H'2083AA  keys_scan_settled     (the C's display_init claimed this)
 *   H'20B4D4  main_motor_init
 *   H'20AD60  motors_and_timers_init
 *   H'207278  config_to_eeprom
 *   H'20501C  stitch_database_open  (its case had named H'2017EA)
 *
 * V1 also writes the settings index back to flash when it is out of range,
 * which the C did not.
 */

void machine_init(void)
{
    set_flash_page_buffer();    /* H'200792 */
    port_shadows_init();        /* H'206484 */
    adc_start_conversion();     /* H'2007AA */
    input_state_init();         /* H'206298 */
    sci0_module_init();         /* H'232A6C */
    config_block_check();       /* H'206032 */

    ACTIVE_SETTING = SETTING_INDEX;
    if (ACTIVE_SETTING > 0x10) {
        ACTIVE_SETTING = 0x08;
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0xFFFED8UL, 0x57FF8EUL, 1);
        FLASH_BUSY &= (u8)~0x20;
    }
    SETTING_COPY_A = SETTING_WORD_A;
    SETTING_COPY_B = SETTING_WORD_B;

    pattern_flags_clear_all();  /* H'2017EA */
    REG8(0xFFFEF8UL) &= (u8)~0x10;

    stitch_database_open();     /* H'20501C */
    port_c_init();              /* H'20678C */
    speed_control_init();       /* H'207700 */
    pins_to_input_2061A0();     /* H'20419A */
    analog_input_init();        /* H'207770 */
    port_b_init();              /* H'207AAE */
    display_init();             /* H'20D99E */
    main_motor_init();          /* H'20B4D4 */
    motors_and_timers_init();   /* H'20AD60 */
    i2c_init();                 /* H'200C22 */
    config_to_eeprom();         /* H'207278 */
    keys_scan_settled();        /* H'2083AA */
}

/* The screen dispatcher at H'21DD14 and the module's service pass at
 * H'22B8C0 were the two stubs this file used to carry. Both are now
 * written: the dispatcher is screen_dispatch in app_screen.c, and
 * embroidery_service is at the end of app_module.c, where the module code
 * and the link_idle3 helper it needs already are.
 *
 * The service pass still calls twenty-three routines that are not
 * reconstructed, and those are stubbed one by one beside it rather than as
 * one stub over the whole thing -- see analysis/embroidery_service.md. */

/* ---- the diagnostics screen -------------------------------------------
 * UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: V1's key_and_diag is three instructions and has no
 * arm for it, and the service dispatch's own table at H'2092C4 -- 43 codes,
 * every one accounted for -- has no entry that reaches it either. H'200F00
 * is V2's address; in V1 it is the middle of a speed clamp.
 *
 * Forty-seven numbers put on the screen in four columns, and one
 * temperature worked out in floating point. Nothing here changes the
 * machine: it is the page a technician turns on with the key combination
 * H'205DCA watches for, and after that it redraws itself once every 256
 * passes -- H'11A4F5 counts them and only the pass that finds it at zero
 * draws.
 *
 * Its three arguments are put on the screen and nothing else is done with
 * them: the word at H'11A380 and the two bytes after it, which is whatever
 * the caller wanted to look at.
 */
void diag_screen(u16 a, u8 b, u8 c)
{
    const float raw = (float)(u32)REG8(0xFFFEDEUL) * 0.0196f;
    u32 slot;
    u8  d9, d1, d2, dA, d7C, dC7;
    u8  n;

    /* A parameter that has moved since the pattern was made current bumps
     * a counter, and the counter is one of the numbers below. */
    if (REG8(0x00FFFEE2UL) == 0x01) {
        if (!(REG8(0x00115C84UL) == REG8(0xFFFEE4UL) &&
              REG8(0x00FFFEE7UL) == REG8(0xFFFEE7UL))) {
            REG8(0xFFFECCUL) = (u8)(REG8(0xFFFECCUL) + 1);
        }
    }

    d9  = (u8)((REG8(0x00110D07UL) & 0x04) ? 1 : 0);
    d1  = (u8)((REG8(0x00110D07UL) & 0x01) ? 1 : 0);
    d2  = (u8)((REG8(0x00110D07UL) & 0x02) ? 1 : 0);
    dA  = (u8)((REG8(0x00110D08UL) & 0x08) ? 1 : 0);
    d7C = (u8)((REG8(0x00115D94UL) & 0x80) ? 1 : 0);
    dC7 = (u8)((REG8(0x00110D05UL) & 0x80) ? 1 : 0);

    n = REG8(0x0011A4F5UL);
    REG8(0x0011A4F5UL) = (u8)(n + 1);
    if (n != 0) return;

    number_draw(d7C,                       0x0064, 0x0014);
    number_draw(REG8(0xFFFEECUL),          0x0064, 0x001E);

    number_draw(REG16(0xFFFEE0UL),         0x00DF, 0x0028);
    number_draw(REG16(0x00115CB2UL),         0x00DF, 0x0032);
    number_draw(REG8(0x00110CF8UL),          0x00DF, 0x003C);
    number_draw(queue_group_count(),       0x00DF, 0x0049);
    number_draw((REG16(0xFFFEFEUL) > 0x0400) ? 0x0400 : REG16(0xFFFEFEUL),
                                           0x00DF, 0x0056);
    number_draw(REG16(0x00115CBAUL),         0x00DF, 0x0060);
    number_draw(REG16(0x001158D0UL),         0x00DF, 0x006A);
    number_draw(REG16(0x001158D2UL),         0x00DF, 0x0074);
    number_draw(REG8(0x00FFFEE2UL),          0x00DF, 0x0082);

    number_draw(REG8(0xFFFECCUL),          0x00F0, 0x0028);
    number_draw(mode_code(),               0x00F0, 0x0032);
    number_draw(REG8(0x00115DACUL),          0x00F0, 0x003C);
    number_draw(dC7,                       0x00F0, 0x0046);

    /* Four bytes out of the H'10-byte record the current speed indexes. */
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DB3UL + slot), 0x00F0, 0x0053);
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DC3UL + slot), 0x00F0, 0x005D);
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DD3UL + slot), 0x00F0, 0x0067);
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DE3UL + slot), 0x00F0, 0x0071);

    number_draw(d9,                        0x00F0, 0x0082);
    number_draw(d1,                        0x00F0, 0x008C);
    number_draw(d2,                        0x00F0, 0x0096);
    number_draw(dA,                        0x00F0, 0x00A0);
    number_draw(REG8(0x00110CF8UL),          0x00F0, 0x00AA);

    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DAFUL + slot), 0x0100, 0x0053);
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DBFUL + slot), 0x0100, 0x005D);
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DCFUL + slot), 0x0100, 0x0067);
    slot = (u32)(u16)(REG16(0xFFFEE0UL) << 4);
    number_draw(REG8(0x00115DDFUL + slot), 0x0100, 0x0071);

    number_draw(REG8(0xFFFED1UL),          0x0114, 0x0028);
    number_draw(REG8(0xFFFED3UL),          0x0114, 0x0032);
    number_draw(REG8(0xFFFED5UL),          0x0114, 0x003C);
    number_draw(REG8(0xFFFED7UL),          0x0114, 0x0046);
    number_draw(REG8(0x00115C84UL),          0x0114, 0x0056);
    number_draw(REG8(0x00115C84UL),          0x0114, 0x0060);
    number_draw(REG8(0x00115D98UL),          0x0114, 0x006A);
    number_draw(REG8(0x00FFFEE7UL),          0x0114, 0x0078);
    number_draw(REG8(0x00115DA1UL),          0x0114, 0x0082);
    number_draw(REG8(0x00115C86UL),          0x0114, 0x008C);
    number_draw(REG16(0xFFFEE0UL),         0x0114, 0x0099);
    number_draw(REG8(0xFFFEFDUL),          0x0114, 0x00A3);
    number_draw(mode_code(),               0x0114, 0x00AD);
    number_draw(REG16(0x0011A37EUL),         0x0114, 0x00B7);
    number_draw(a,                         0x0114, 0x00C1);
    number_draw((REG8(0x00115D95UL) & 0x40) ? 0x0001 : 0x0000,
                                           0x0114, 0x00CB);
    number_draw(b,                         0x0114, 0x00D5);
    number_draw(c,                         0x0114, 0x00DF);

    number_draw((u8)(int)((4.4833002f - raw) / 0.04422f), 0x00DF, 0x00BE);
}

/* H'205DCA. The keys, then the host link. THREE instructions.
 *
 * V2's H'208146 is twenty-four: the way into its diagnostics screen is a key
 * combination -- bit 1 of H'FFFEC1 with bit 5 of H'FFFEDC -- which raises
 * H'11A377, and from then on the screen is drawn on every pass. V1 has no
 * such arm and does not read or write H'11A377 anywhere in this routine;
 * diag_screen above is reached from the service dispatch instead. */
void key_and_diag(void)
{
    key_scan_step();
    rom_host_service();
}

/* H'2084A4. The three things every loop in the machine does between one
 * piece of work and the next: the keys and the host link, the screen, and
 * the analog round robin. Not to be confused with service_tick, which is
 * H'206000 -- the sewing side's pass. */
void loop_tick(void)
{
    key_and_diag();
    screen_dispatch();
    analog_scan();
}

/* ---- service mode -------------------------------------------------------
 * H'209492 and the forty-odd routines under it. Holding a key at power-on
 * brings the machine up here instead of into the sewing screen, and what it
 * offers is a bench: each of the four steppers driven to fixed positions,
 * the main motor run at a fixed speed, the hall sensor trimmed against the
 * value in the settings block, and the foot lift calibrated into the EEPROM.
 *
 * The whole thing is one dispatch on H'FFFEC5, the code the panel leaves
 * there, through a pair of tables at H'209299 (44 keys) and H'208F6E (their
 * handlers, in reverse). Every handler is a loop that runs until the code
 * changes under it, so the panel is what ends a test, and every one of them
 * finishes by calling service_exit to put the machine back as it was.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: diag_screen below is V2-only and
 * service_foot_calibrate's two calls are V2's as well. H'2007CA is V2's
 * address; in V1 it is the RTS of the routine at H'2007B6, and the font at
 * H'115500 is named in only three places in V1, all of them inline.
 *
 * A number drawn into a 16 x 8 box at (x, y), in the middle of the box,
 * from the font at H'115500. */
void number_draw(u16 value, u16 x, u16 y)
{
    char buf[8];

    int_to_decimal((short)value, buf);
    text_draw(buf, x, y, (u16)(x + 0x0F), (u16)(y + 0x07),
              0x0001, 0x02, (const u8 *)0x00115500UL);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller was service_foot_calibrate, which in
 * V1 calls trim_to_eeprom instead. H'20A080 is V2's address.
 *
 * The two foot-lift end stops written into the settings block. */
void foot_calibration_save(void)
{
    FLASH_BUSY |= 0x20;
    rom_flash_write((const void *)0x00FFFEF3UL, 0x0057FF90UL, 1);
    rom_flash_write((const void *)0x00FFFEF4UL, 0x0057FF91UL, 1);
    FLASH_BUSY &= (u8)~0x20;
}

/* H'2085D0. One pass of the machine while a test is running: the selection,
 * the pedal, and the main motor. H'FFFEC3 going to zero drops bit 7 of
 * H'110D06, which is what the loops watch to know the pedal has been let go;
 * while it is up, H'FFFEC8 is held at zero. */
void service_pass(void)
{
    stitch_state_init();
    pedal_service();

    if (REG8(0xFFFEC3UL) == 0) {
        REG8(0x00110D06UL) &= (u8)~0x80;
    } else if (REG8(0x00110D06UL) & 0x80) {
        REG8(0xFFFEC8UL) = 0x00;
    }

    main_motor_service();
}

/* H'208412. The way out of every test: motors released, speed back to the
 * idle 4, and the dispatch code cleared so the loop that called it stops. */
void service_exit(void)
{
    REG8(0xFFFEC4UL) &= (u8)~0x04;
    REG8(0xFFFEC4UL) &= (u8)~0x08;
    REG8(0x00110D0BUL) &= (u8)~0x04;
    REG8(0xFFFEF9UL) = 0x00;
    REG8(0xFFFEC7UL) &= (u8)~0x80;
    REG8(0x00110D06UL) &= (u8)~0x40;
    /* H'20844A. Not in V2, which goes straight on to bit 7. */
    REG8(0x00115C82UL) |= 0x02;
    REG8(0x00110D06UL) |=        0x80;
    REG8(0xFFFEC8UL) = 0x00;
    REG8(0x00119DE1UL) = 0x00;

    main_motor_service();

    REG8(0x00110D04UL) &= (u8)~0x01;
    REG8(0x00110D04UL) &= (u8)~0x02;
    REG8(0x00110D04UL) &= (u8)~0x20;
    REG8(0x00110D0BUL) &= (u8)~0x02;

    /* H'20848C is H'0001, not V2's H'0004, and H'20849E returns: the
     * H'FFFEC5 store and the service_pass after it are V2's. */
    REG16(0xFFFEE0UL) = 0x0001;
    REG8(0xFFFEFDUL) = 0x00;
}

/* H'205EEC and H'205FA0. The pair that brackets talking to the embroidery
 * module: the first parks the machine and remembers where the steppers were,
 * the second puts them back. module_park below is H'205EEC and
 * module_unpark is H'205FA0 -- worth saying in order, because
 * embroidery_service's H'22BE7C calls the second and a reader taking the
 * first address of this comment as module_park's gets a routine whose wait
 * on H'110D28 never ends with the timers masked.
 *
 * The wait in the middle is a real one -- BHI, so it runs until the tick
 * counter passes H'32 -- unlike the ones in the motor tests, which test the
 * other way round and leave at once. V2 waits for H'C8, four times as long.
 *
 * Both halves were half translated: the save slots had been given V1's
 * source addresses, H'115CA0 upwards, but kept V2's destinations, H'11A3C8
 * upwards, so park wrote the state into a block nothing in this build reads
 * and unpark read it back from there. Six slots, not four -- V1 also keeps
 * H'FFFEEC and H'FFFECB.
 *
 * The call in the middle is NOT V2's sew_pass. V1 calls
 * pattern_make_current, which the code map pairs with V2's H'206B0E (both
 * its entry and its second push, V1 having one PUSH fewer). Three things
 * agree: the two routines have the same shape at the head, a BTST #3 on a
 * flag byte then a word load; H'115CB2, which park sets to H'03FD two
 * instructions before the call, is what pattern_make_current reads at
 * H'204C88; and V2's sew_pass is a chain of seven BSRs that looks nothing
 * like it. V2's module_park has no store to H'11A4F2, the counterpart of
 * H'115CB2, so passing the value through is V1's own arrangement.
 *
 * The two tail calls, H'207BEC and H'207C0C, are two members of a family of
 * write-through setters -- compare a shadow byte, and on a change write both
 * it and the port. The same idiom is spelled out inline in app_isr.c around
 * H'119DD6 and H'119DD7, so it is kept inline here too. V2 has neither
 * call; it clears a bit where V1 sets two. */
void module_park(void)
{
    REG8(0x00115CA6UL) = REG8(0x00115CA0UL);
    REG8(0x00115CA7UL) = REG8(0x00115CA1UL);
    REG8(0x00115CA8UL) = REG8(0x00115CA2UL);
    REG8(0x00115CA9UL) = REG8(0x00115CA3UL);
    REG8(0x00115CAAUL) = REG8(0x00FFFEECUL);
    REG8(0x00115CABUL) = REG8(0x00FFFECBUL);

    REG16(0x00FFFEE0UL) = 0x03FD;
    REG8(0x00FFFEFDUL) = 0x00;
    REG16(0x00115CB2UL) = 0x03FD;

    pattern_make_current();

    /* The twenty-four bytes below are out of reach, and a case cannot have
     * it both ways: the spin waits on H'110D28, which only the millisecond
     * handler moves, so a case that leaves H'FFFED3 away from H'1B never
     * returns and one that sets it to H'1B never enters.  module_run_step's
     * case sets it, which is what lets that routine run every byte. */
    if (REG8(0x00FFFED3UL) != 0x1B) {
        REG8(0x00115CA0UL) = 0x1B;
        REG16(0x00110D28UL) = 0x0000;
        while (REG16(0x00110D28UL) <= 0x0032) { }
    }

    REG8(0x00110D04UL) |= 0x02;
    REG8(0x00110D04UL) |= 0x20;

    if (REG8(0x00119DD6UL) != 0xFF) {
        REG8(0x00119DD6UL) = 0xFF;
        REG8(0x00FFFED5UL) = 0xFF;
    }
    if (REG8(0x00119DD7UL) != 0xFF) {
        REG8(0x00119DD7UL) = 0xFF;
        REG8(0x00FFFED7UL) = 0xFF;
    }
}

/* H'21FBA2. Idle speed, and the settings pointer back to the top of the
 * block. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'21FBA2: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void module_speed_idle(void)
{
    REG16(0xFFFEE0UL) = 0x0001;
    REG8(0xFFFEFDUL) = 0x00;
    REG32(0x0011589AUL) = 0x0057B002UL;
}

/* H'205FA0. */
void module_unpark(void)
{
    REG8(0x00115CA0UL) = REG8(0x00115CA6UL);
    REG8(0x00115CA1UL) = REG8(0x00115CA7UL);
    REG8(0x00115CA2UL) = REG8(0x00115CA8UL);
    REG8(0x00115CA3UL) = REG8(0x00115CA9UL);
    REG8(0x00FFFEECUL) = REG8(0x00115CAAUL);
    REG8(0x00FFFECBUL) = REG8(0x00115CABUL);

    REG8(0x00110D04UL) &= (u8)~0x02;
    REG8(0x00110D04UL) &= (u8)~0x20;
}

/* H'232AD4 and H'232B2E. ITU1 borrowed and given back.
 *
 * While the embroidery module is being talked to, ITU1 is retimed -- TCR1 to
 * H'F8, GRB1 to H'FFFF, TIER1 to H'A3, GRA1 to zero, and its start bit
 * cleared -- and what was there is kept at H'11EEF2. H'110CE1 says which of
 * the two states it is in, so neither can happen twice. */
void itu1_borrow(void)
{
    if (REG8(0x00110CE1UL) != 0) return;

    REG8(0xFFFF60UL) &= (u8)~0x02;

    REG8(0x0011EEF2UL) = REG8(0xFFFF70UL);
    REG8(0xFFFF70UL) = 0xF8;
    REG16(0x0011EEFEUL) = REG16(0xFFFF74UL);
    REG16(0xFFFF74UL) = 0xFFFF;
    REG8(0x0011EEF3UL) = REG8(0xFFFF6EUL);
    REG8(0xFFFF6EUL) = 0xA3;
    REG16(0x0011EF00UL) = REG16(0xFFFF72UL);
    REG16(0xFFFF72UL) = 0x0000;
    REG8(0xFFFF71UL) = (u8)(REG8(0xFFFF71UL) & 0xF8);

    REG8(0x00110CE1UL) = 0x01;
}

void itu1_return(void)
{
    if (REG8(0x00110CE1UL) == 0) return;

    REG8(0xFFFF60UL) &= (u8)~0x02;

    REG8(0xFFFF71UL) = (u8)(REG8(0xFFFF71UL) & 0xF8);
    REG16(0xFFFF72UL) = REG16(0x0011EF00UL);
    REG8(0xFFFF6EUL) = REG8(0x0011EEF3UL);
    REG16(0xFFFF74UL) = REG16(0x0011EEFEUL);
    REG8(0xFFFF70UL) = REG8(0x0011EEF2UL);

    REG8(0xFFFF60UL) |= 0x02;

    REG8(0x00110CE1UL) = 0x00;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it. Its address is V2's, above the end of V1's
 * code at H'23C940, so there is nothing to point it at either.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2464DA. The module link brought up once, the first time anything asks
 * for it. H'11F38B is the "has been" flag. */
/* NOT PLACED. H'2464DA is V2's own address: it is above H'23C940, where V1's
 * code ends, so the port never found this routine in V1 and no case can
 * enter it. What is below is V2's logic on translated addresses, kept as
 * transcription until the V1 entry is found. */

void module_link_once(void)
{
    if (REG8(0x0011F38BUL) != 0) return;

    REG8(0x0011F38BUL) = 0x01;

    sci0_module_init();
    itu1_return();
    module_park();
    itu1_borrow();
    REG8(0xFFFFB2UL) = 0x00;
    module_unpark();
    itu1_return();
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * The address was H'20725C, which is pedal_service. Its one caller is
 * service_module_test, which code H'0D never reaches. V1's own "one pass
 * while a test runs" is service_pass at H'2085D0, and it is a different
 * routine entirely: the selection, the pedal and the main motor. */
void service_module_pass(void)
{
    sci0_module_init();
    itu1_return();
    module_park();
    itu1_borrow();

    while (REG8(0xFFFEC5UL) == 0x0D) loop_tick();

    REG8(0xFFFFB2UL) = 0x00;
    module_unpark();
    itu1_return();
}

/* H'2084B2. The readings the service screen starts from.
 *
 * The first is the machine's temperature or supply, whichever H'FFFEDE is:
 * a byte turned into (H'4.4833 - x * H'0.0196) / H'0.04422, which is the
 * shape of a divider around a sensor. The second is analog channel 2 scaled
 * by H'64 / H'100. The five bytes after that are the parked positions the
 * four steppers are driven from. */
void service_readings(void)
{
    float t;

    t = 4.4833002f - (float)(u32)REG8(0xFFFEDEUL) * 0.0196f;
    REG8(0xFFFEE4UL) = (u8)(int)(t / 0.04422f);

    REG8(0xFFFEE7UL) = (u8)((u16)(0x64 * (u16)adc_get_result(2)) / 0x0100);

    REG8(0x00115CA0UL) = 0x1B;
    REG8(0x00115CA1UL) = 0x6E;
    REG8(0x00115CA2UL) = 0x19;
    REG8(0x00115CA3UL) = 0x19;
    /* H'208534 is H'14, and H'20853C returns. V2's H'20B332 is H'15 and
     * goes on to draw the two foot-lift end stops, run module_link_once and
     * count H'115CA4 on -- twenty-two instructions V1 has not got. */
    REG8(0x00115CA4UL) = 0x14;
}

/* ---- the steppers on the bench ----------------------------------------
 * H'FFFED3, H'FFFED5, H'FFFED7 and H'FFFED1 are the four command bytes --
 * needle, feed, hook width and hook position -- and H'115CA0 to H'115CA4
 * shadow them. Codes C0 to F5 in the dispatch drive one motor: C0 releases
 * it, C2 to C5 put it at H'FC, H'FD, H'FE or H'FF, and B1 to B5 do all four
 * at once.
 *
 * The FD and FE positions of the needle motor write only the shadow and not
 * the command byte -- H'2087D6 and H'208830 against H'208776 and H'20888A --
 * where all three of the other motors write both. Left as it is.
 */
/* H'20866A */
void motor_1_off(void)
{
    REG8(0x00110D04UL) &= (u8)~0x01;
    REG8(0xFFFED3UL) = 0x00;
    REG8(0x00115CA0UL) = 0x00;
    REG8(0x00110D06UL) |= 0x40;
}

/* H'208696 */
void motor_2_off(void)
{
    REG8(0x00110D04UL) &= (u8)~0x02;
    REG8(0xFFFED5UL) = 0x00;
    REG8(0x00115CA1UL) = 0x00;
    REG8(0x00110D06UL) |= 0x40;
}

/* H'2086C2 */
void motor_3_off(void)
{
    REG8(0x00110D04UL) &= (u8)~0x20;
    REG8(0xFFFED7UL) = 0x00;
    REG8(0x00115CA2UL) = 0x00;
    REG8(0x00115CA3UL) = 0x00;
    REG8(0x00110D06UL) |= 0x40;
}

/* H'2086F4 */
void motor_4_off(void)
{
    REG8(0x00110D0BUL) &= (u8)~0x02;
    REG8(0xFFFED1UL) = 0x00;
    REG8(0x00115CA4UL) = 0x00;
    REG8(0x00110D06UL) |= 0x40;
}

/* NO V1 ADDRESS: inlined. V1 writes the wait out three times inside
 * motors_off_stepped -- H'208726, H'208740 and H'20875A -- and has no
 * routine of its own for it. It is another of the settle loops that leave
 * at once: the counter is zeroed and the test is "below H'FA", which it is. */
static void tick_settle_FA(void)
{
    REG16(0x00110D24UL) = 0x0000;
    while (REG16(0x00110D24UL) >= 0x00FA) { }
}

/* H'208720. All four released, a quarter second apart. */
void motors_off_stepped(void)
{
    motor_1_off(); tick_settle_FA();
    motor_2_off(); tick_settle_FA();
    motor_3_off(); tick_settle_FA();
    motor_4_off();
}

/* H'208776 */ void motor_1_pos_FC(void) { REG8(0xFFFED3UL) = 0xFC; REG8(0x00115CA0UL) = 0xFC; }
/* H'20878A */ void motor_2_pos_FC(void) { REG8(0xFFFED5UL) = 0xFC; REG8(0x00115CA1UL) = 0xFC; }
/* H'20879E */ void motor_3_pos_FC(void) { REG8(0xFFFED7UL) = 0xFC; REG8(0x00115CA2UL) = 0xFC;
                            REG8(0x00115CA3UL) = 0xFC; }
/* H'2087B8 */ void motor_4_pos_FC(void) { REG8(0xFFFED1UL) = 0xFC; REG8(0x00115CA4UL) = 0xFC; }

/* H'2087CC */
void motors_pos_FC(void)
{
    motor_1_pos_FC(); motor_2_pos_FC(); motor_3_pos_FC(); motor_4_pos_FC();
}

/* H'2087D6 */ void motor_1_pos_FD(void) { REG8(0x00115CA0UL) = 0xFD; }
/* H'2087E4 */ void motor_2_pos_FD(void) { REG8(0xFFFED5UL) = 0xFD; REG8(0x00115CA1UL) = 0xFD; }
/* H'2087F8 */ void motor_3_pos_FD(void) { REG8(0xFFFED7UL) = 0xFD; REG8(0x00115CA2UL) = 0xFD;
                            REG8(0x00115CA3UL) = 0xFD; }
/* H'208812 */ void motor_4_pos_FD(void) { REG8(0xFFFED1UL) = 0xFD; REG8(0x00115CA4UL) = 0xFD; }

/* H'208826 */
void motors_pos_FD(void)
{
    motor_1_pos_FD(); motor_2_pos_FD(); motor_3_pos_FD(); motor_4_pos_FD();
}

/* H'208830 */ void motor_1_pos_FE(void) { REG8(0x00115CA0UL) = 0xFE; }
/* H'20883E */ void motor_2_pos_FE(void) { REG8(0xFFFED5UL) = 0xFE; REG8(0x00115CA1UL) = 0xFE; }
/* H'208852 */ void motor_3_pos_FE(void) { REG8(0xFFFED7UL) = 0xFE; REG8(0x00115CA2UL) = 0xFE;
                            REG8(0x00115CA3UL) = 0xFE; }
/* H'20886C */ void motor_4_pos_FE(void) { REG8(0xFFFED1UL) = 0xFE; REG8(0x00115CA4UL) = 0xFE; }

/* H'208880 */
void motors_pos_FE(void)
{
    motor_1_pos_FE(); motor_2_pos_FE(); motor_3_pos_FE(); motor_4_pos_FE();
}

/* H'20888A */ void motor_1_pos_FF(void) { REG8(0xFFFED3UL) = 0xFF; REG8(0x00115CA0UL) = 0xFF; }
/* H'20889E */ void motor_2_pos_FF(void) { REG8(0xFFFED5UL) = 0xFF; REG8(0x00115CA1UL) = 0xFF; }
/* H'2088B2 */ void motor_3_pos_FF(void) { REG8(0xFFFED7UL) = 0xFF; REG8(0x00115CA2UL) = 0xFF;
                            REG8(0x00115CA3UL) = 0xFF; }
/* H'2088CC */ void motor_4_pos_FF(void) { REG8(0xFFFED1UL) = 0xFF; REG8(0x00115CA4UL) = 0xFF; }

/* H'2088E0 */
void motors_pos_FF(void)
{
    motor_1_pos_FF(); motor_2_pos_FF(); motor_3_pos_FF(); motor_4_pos_FF();
}

/* ---- the hall sensor trim ---------------------------------------------
 * H'FFFECE is what the sensor reads, H'57FF8A the value it is supposed to
 * read, and H'FFFEC9 the drive that gets it there. The trim walks the drive
 * one step at a time until the reading sits in the ten-count band above the
 * target, and when it has stayed there for ten passes the drive is written
 * into the settings block.
 */

/* H'2088EA. The drive byte into H'57FF8D. */
void hall_target_save(void)
{
    FLASH_BUSY |= 0x20;
    rom_flash_write((const void *)0x00FFFEC9UL, 0x0057FF8DUL, 1);
    FLASH_BUSY &= (u8)~0x20;

    REG8(0xFFFEC7UL) &= (u8)~0x80;
    REG8(0x00110D06UL) |=        0x80;
}

/* H'20893C. Ten passes at an end stop and the trim gives up there. */
void hall_step_settle(void)
{
    const u8 n = REG8(0x00119DE1UL);

    REG8(0x00119DE1UL) = (u8)(n + 1);
    if (n < 0x0A) return;

    REG8(0xFFFEC9UL) = 0xFA;
    REG8(0xFFFEC4UL) |=        0x08;
    REG8(0xFFFEC4UL) &= (u8)~0x04;
    hall_target_save();
}

/* H'208974. One step of the trim, once every hundred ticks. */
void hall_trim(void)
{
    u16 target;
    u8  drive;

    if ((short)REG16(0x00110D2EUL) >= 0) return;

    target = REG16(0x57FF8AUL);
    REG16(0x00110D2EUL) = 0x0064;

    if (REG16(0xFFFECEUL) >= target &&
        (u16)(target + 0x000A) >= REG16(0xFFFECEUL)) {
        const u8 n = REG8(0x00119DE1UL);

        REG8(0x00119DE1UL) = (u8)(n + 1);
        if (n >= 0x0A) {
            REG8(0x00119DE1UL) = 0x00;
            REG8(0xFFFEC4UL) |=        0x04;
            REG8(0xFFFEC4UL) &= (u8)~0x08;
            hall_target_save();
        }
        return;
    }

    if (REG16(0xFFFECEUL) < target) {
        drive = REG8(0xFFFEC9UL);
        if (drive >= 0xFA) {
            hall_step_settle();
        } else {
            REG8(0xFFFEC9UL) = (u8)(drive + 1);
            REG8(0x00119DE1UL) = 0x00;
        }
        return;
    }

    if ((u16)(target + 0x000A) < REG16(0xFFFECEUL)) {
        drive = REG8(0xFFFEC9UL);
        if (drive <= 0x32) {
            hall_step_settle();
        } else {
            REG8(0xFFFEC9UL) = (u8)(drive - 1);
            REG8(0x00119DE1UL) = 0x00;
        }
    }
}

/* ---- the motor-cycle test ---------------------------------------------
 * H'119DE1 is the step of an eight-way sequence, and H'208A48 is what each
 * step means. Codes C0, D0, E0, F0 step one motor between its two positions
 * and code 03 walks the whole sequence.
 */
void motor_preset(u8 step)
{
    REG8(0x00110D04UL) |= 0x01;
    REG8(0x00110D04UL) |= 0x02;
    REG8(0x00110D04UL) |= 0x20;
    REG8(0x00110D0BUL) |= 0x02;
    REG16(0x00110D24UL) = 0x0000;

    switch (step) {
    case 0x00:
        REG8(0xFFFED3UL) = 0x02; REG8(0x00115CA0UL) = 0x02;
        REG8(0xFFFEE4UL) = 0x00;
        break;
    case 0x01:
        REG8(0xFFFED5UL) = 0x02; REG8(0x00115CA1UL) = 0x02;
        REG8(0xFFFEE7UL) = 0x00;
        break;
    case 0x02:
        REG8(0xFFFED3UL) = 0x34; REG8(0x00115CA0UL) = 0x34;
        REG8(0xFFFEE4UL) = 0x64;
        break;
    case 0x03:
        REG8(0xFFFED5UL) = 0xD8; REG8(0x00115CA1UL) = 0xD8;
        REG8(0xFFFEE7UL) = 0x64;
        break;
    case 0x04:
        REG8(0xFFFED7UL) = 0x01; REG8(0x00115CA2UL) = 0x01;
        REG8(0x00115CA3UL) = 0x01; REG8(0xFFFEE4UL) = 0x00;
        break;
    case 0x05:
        REG8(0xFFFED1UL) = 0x01; REG8(0x00115CA4UL) = 0x01;
        REG8(0xFFFEE4UL) = 0x00;
        break;
    case 0x06:
        REG8(0xFFFED7UL) = 0x31; REG8(0x00115CA2UL) = 0x31;
        REG8(0x00115CA3UL) = 0x31; REG8(0xFFFEE7UL) = 0x64;
        break;
    case 0x07:
        /* H'208B6A is H'27; V2's H'20B996 is H'28. */
        REG8(0xFFFED1UL) = 0x27; REG8(0x00115CA4UL) = 0x27;
        REG8(0xFFFEE7UL) = 0x64;
        break;
    default:
        break;
    }
}

/* H'208B90, H'208BCC, H'208C08 and H'208C44 -- the last two were V2's
 * H'20BA34 and H'20BA70. One motor between its pair of steps, a quarter
 * second at a time, and only while its ready byte reads 1. H'110D24 is the
 * tick counter and here too the test is inverted, so the quarter second is
 * not waited for. */
void motor_1_cycle(void)
{
    if (REG8(0xFFFED2UL) != 0x01) return;
    if (REG16(0x00110D24UL) < 0x00FA) return;

    REG8(0x00119DE1UL) = (u8)((REG8(0x00119DE1UL) >= 0x02) ? 0x00 : 0x02);
    motor_preset(REG8(0x00119DE1UL));
}

void motor_2_cycle(void)
{
    if (REG8(0xFFFED4UL) != 0x01) return;
    if (REG16(0x00110D24UL) < 0x00FA) return;

    REG8(0x00119DE1UL) = (u8)((REG8(0x00119DE1UL) >= 0x03) ? 0x01 : 0x03);
    motor_preset(REG8(0x00119DE1UL));
}

void motor_3_cycle(void)
{
    if (REG8(0xFFFED6UL) != 0x01) return;
    if (REG16(0x00110D24UL) < 0x00FA) return;

    REG8(0x00119DE1UL) = (u8)((REG8(0x00119DE1UL) >= 0x06) ? 0x04 : 0x06);
    motor_preset(REG8(0x00119DE1UL));
}

void motor_4_cycle(void)
{
    if (REG8(0xFFFED0UL) != 0x01) return;
    if (REG16(0x00110D24UL) < 0x00FA) return;

    REG8(0x00119DE1UL) = (u8)((REG8(0x00119DE1UL) >= 0x07) ? 0x05 : 0x07);
    motor_preset(REG8(0x00119DE1UL));
}

/* H'208C80. All four in turn, and only when all four are ready. A machine
 * with the embroidery module -- configuration byte H'B4 -- walks all eight
 * steps; without it, only the first four, which are the needle and feed. */
void motors_cycle_all(void)
{
    u8 step;

    if (REG8(0xFFFED2UL) != 0x01) return;
    if (REG8(0xFFFED4UL) != 0x01) return;
    if (REG8(0xFFFED6UL) != 0x01) return;
    if (REG8(0xFFFED0UL) != 0x01) return;
    if (REG16(0x00110D24UL) < 0x00FA) return;

    step = (u8)(REG8(0x00119DE1UL) + 1);
    REG8(0x00119DE1UL) = step;
    if (step >= ((REG8(0x57FF80UL) == 0xB4) ? 0x08 : 0x04)) {
        REG8(0x00119DE1UL) = 0x00;
    }

    motor_preset(REG8(0x00119DE1UL));
}

/* H'209828, H'20985C, H'209890 and H'2098C4. Wait for one motor to say it is
 * ready, then put it in state 5. Nothing bounds these: they spin until the
 * stepper interrupt writes the byte.
 *
 * H'20983E and the three like it: each then CLEARS FOUR of its motor's six
 * step-counter bytes -- +1, +0, +4 and +3 of the block at H'119DEA, and the
 * blocks are six apart. The port had the spin and the state byte and stopped
 * there, which left the counters standing. */
void motor_1_wait_ready(void)
{
    while (REG8(0xFFFED2UL) != 0x01) { }
    REG8(0xFFFED2UL) = 0x05;
    REG8(0x00119DEBUL) = 0x00;
    REG8(0x00119DEAUL) = 0x00;
    REG8(0x00119DEEUL) = 0x00;
    REG8(0x00119DEDUL) = 0x00;
}

void motor_2_wait_ready(void)
{
    while (REG8(0xFFFED4UL) != 0x01) { }
    REG8(0xFFFED4UL) = 0x05;
    REG8(0x00119DF1UL) = 0x00;
    REG8(0x00119DF0UL) = 0x00;
    REG8(0x00119DF4UL) = 0x00;
    REG8(0x00119DF3UL) = 0x00;
}

void motor_3_wait_ready(void)
{
    while (REG8(0xFFFED6UL) != 0x01) { }
    REG8(0xFFFED6UL) = 0x05;
    REG8(0x00119DF7UL) = 0x00;
    REG8(0x00119DF6UL) = 0x00;
    REG8(0x00119DFAUL) = 0x00;
    REG8(0x00119DF9UL) = 0x00;
}

void motor_4_wait_ready(void)
{
    while (REG8(0xFFFED0UL) != 0x01) { }
    REG8(0xFFFED0UL) = 0x05;
    REG8(0x00119DFCUL) = 0x00;
    REG8(0x00119DFBUL) = 0x00;
    REG8(0x00119DFFUL) = 0x00;
    REG8(0x00119DFEUL) = 0x00;
}

/* ---- the foot lift ----------------------------------------------------
 * H'FFFEF3 and H'FFFEF4 are the two end stops of the presser-foot lift, and
 * they live in the EEPROM at H'A9 and H'AA. The calibration drives the foot
 * up until each one stops moving, and writes down where that was.
 */

/* H'208CFE. Both stops zeroed, in RAM and in the EEPROM, and half a second
 * of settling with the six state bits held down. */
void foot_zero(void)
{
    REG8(0xFFFEF3UL) = 0x00;
    eeprom_write_verify(0xA9, 0x00);
    REG8(0xFFFEF4UL) = 0x00;
    eeprom_write_verify(0xAA, 0x00);

    REG8(0x00119DE3UL) = 0x00;
    REG8(0x00119DE4UL) = 0x00;
    REG16(0x00110D2EUL) = 0x01F4;

    do {
        REG8(0x00110D0CUL) &= (u8)~0x01;
        REG8(0x00110D0CUL) &= (u8)~0x02;
        REG8(0x00110D0CUL) &= (u8)~0x04;
        REG8(0x00110D0CUL) &= (u8)~0x08;
        REG8(0x00110D0CUL) &= (u8)~0x10;
        REG8(0x00110D0CUL) &= (u8)~0x20;
        REG8(0x00110D0BUL) |= 0x04;
    } while ((short)REG16(0x00110D2EUL) >= 0);
}

/* H'208D7A. Eight counts backed off each stop and written to the EEPROM.
 * A stop that reads H'FF is not a real end, and the beeper says so before
 * the numbers go down anyway.
 *
 * THIRTY-FIVE instructions. V2's H'20BBA6 is fifty-one: it also refuses a
 * stop below H'09 and clamps each number at nought on the way down. V1
 * takes eight off whatever is there and asks only about H'FF. */
void foot_offset_apply(void)
{
    u8 v;

    if (REG8(0xFFFEF3UL) >= 0xFF || REG8(0xFFFEF4UL) >= 0xFF) {
        beep(0x0064, 0x00C8, 0x03);
    }

    v = (u8)(REG8(0xFFFEF3UL) - 0x08);
    REG8(0xFFFEF3UL) = v;
    eeprom_write_verify(0xA9, v);

    v = (u8)(REG8(0xFFFEF4UL) - 0x08);
    REG8(0xFFFEF4UL) = v;
    eeprom_write_verify(0xAA, v);

    REG8(0x00110D0CUL) |= 0x20;
    REG8(0x00110D0CUL) |= 0x04;
    REG8(0x00110D0CUL) |= 0x01;
    REG8(0x00110D0CUL) |= 0x02;
}

/* H'208DF2. One step up on each of the two foot-lift stops.
 *
 * Each stop is three arms. Below H'09 it simply steps and its two flags come
 * down -- that arm is V1's own, and the whole routine hangs off it. Past
 * H'09 and not yet flagged, it steps, the step goes to the EEPROM and the
 * no-movement count is cleared. Flagged, or already at H'FF, the count goes
 * up instead, and three passes without movement raise bit 3 (bit 4 for the
 * second stop).
 *
 * V2's H'20BC4E has no H'09 arm, and it counts the steps for the screen in
 * H'FFFEEA at the end; H'208EF2 returns with nothing of the sort.
 */
static void foot_ramp_one(u32 pos, u32 count, u8 addr, u8 moving, u8 done)
{
    u8 v = REG8(pos);

    if (v < 0x09) {
        REG8(pos) = (u8)(v + 1);
        REG8(0x00110D0CUL) &= (u8)~moving;
        REG8(0x00110D0CUL) &= (u8)~done;
        return;
    }

    if (!(REG8(0x00110D0CUL) & moving) && REG8(pos) < 0xFF) {
        v = (u8)(REG8(pos) + 1);
        REG8(pos) = v;
        eeprom_write_verify(addr, v);
        REG8(count) = 0x00;
        return;
    }

    v = (u8)(REG8(count) + 1);
    REG8(count) = v;
    if (v >= 0x03) {
        REG8(0x00110D0CUL) |= done;
    } else {
        REG8(0x00110D0CUL) &= (u8)~moving;
        REG8(0x00110D0CUL) &= (u8)~done;
    }
}

void foot_ramp(void)
{
    foot_ramp_one(0xFFFEF3UL, 0x00119DE3UL, 0xA9, 0x01, 0x08);
    foot_ramp_one(0xFFFEF4UL, 0x00119DE4UL, 0xAA, 0x02, 0x10);
}

/* H'208FAA. The calibration's state: ramp while there is somewhere to go,
 * and once both stops are done, back them off and write them. */
void foot_test_step(void)
{
    const u8 s = REG8(0x00110D0CUL);

    /* Only all three together take the way out. One stop finished and the
     * other not falls through to the ramp, which is what keeps the second
     * one moving. */
    if ((s & 0x08) && (s & 0x10) && !(s & 0x20)) {
        foot_offset_apply();
        return;
    }

    if (REG8(0xFFFED4UL) != 0x01) {
        REG8(0x00110D0CUL) &= (u8)~0x04;
        return;
    }

    if (!(REG8(0x00110D0CUL) & 0x04) && !(REG8(0x00110D0CUL) & 0x20)) {
        foot_ramp();
        REG8(0x00110D0CUL) |= 0x04;
    }
}

/* ---- the tests themselves ---------------------------------------------- */

/* H'2090D4. Code 01: sew the pattern that is already chosen until the panel
 * changes.
 *
 * The cases named H'2090D6, two bytes past PUSH.W R5. And V2 sets H'FFFEE0
 * to one and the stroke to nought first -- "sew pattern 1 at speed 1" --
 * where V1 leaves both alone and makes current whatever they already say:
 * H'2090E8 is the pattern plus the stroke into H'115CB2, and H'2090EE is
 * pattern_make_current. */
void service_sew_slow(void)
{
    REG16(0x00115CB2UL) =
        (u16)((u16)REG16(0xFFFEE0UL) + (u16)REG8(0xFFFEFDUL));
    pattern_make_current();

    do {
        loop_tick();
        service_pass();
    } while (REG8(0xFFFEC5UL) == 0x01 || (REG8(0x00110D04UL) & 0x80));

    service_exit();
}

/* H'209036. Code 02: sew pattern H'3FC, and when it stops, the position the
 * needle came to rest at goes into the settings block -- but only if it is
 * H'10 or below, which is the range a correctly stopped needle lands in.
 *
 * H'209052 and H'209058 make the pattern current, which V2 does not. */
void service_sew_fast(void)
{
    REG16(0xFFFEE0UL) = 0x03FC;
    REG8(0xFFFEFDUL) = 0x00;
    REG16(0x00115CB2UL) = 0x03FC;
    pattern_make_current();

    if (REG8(0x57FF80UL) == 0xAA) REG8(0xFFFEF9UL) = 0x20;

    do {
        loop_tick();
        service_pass();
    } while (REG8(0xFFFEC5UL) == 0x02 || (REG8(0x00110D04UL) & 0x80));

    if (REG8(0xFFFED8UL) <= 0x10) {
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x00FFFED8UL, 0x0057FF8EUL, 1);
        FLASH_BUSY &= (u8)~0x20;
    }

    service_exit();
}

/* H'20923C. Code 03: the eight-step motor sequence. */
void service_motor_cycle(void)
{
    while (REG8(0xFFFEC5UL) == 0x03) {
        motors_cycle_all();
        loop_tick();
    }
    service_exit();
}

/* H'2091D6. Code 04: each motor waited for in turn and then parked at its
 * home position.
 *
 * H'2091D8, H'2091EA, H'2091FC and H'209214 are the four waits with nothing
 * at all between them: V2 has a register spin loop before each, and the
 * port had those. */
void service_motor_home(void)
{
    motor_1_wait_ready();
    REG8(0xFFFED3UL) = 0x1A; REG8(0x00115CA0UL) = 0x1A;

    motor_2_wait_ready();
    REG8(0xFFFED5UL) = 0x00; REG8(0x00115CA1UL) = 0x00;

    motor_3_wait_ready();
    REG8(0xFFFED7UL) = 0x19; REG8(0x00115CA2UL) = 0x19; REG8(0x00115CA3UL) = 0x19;

    motor_4_wait_ready();
    REG8(0xFFFED1UL) = 0x19; REG8(0x00115CA4UL) = 0x19;

    /* The wait no case can be inside: four bytes of the rebuild are the
     * loop_tick in it, and the only way out is the panel putting H'FFFEC5
     * to something else, which nothing in the harness does. A case that
     * sets the byte to H'04 never returns and one that does not never
     * enters. */
    while (REG8(0xFFFEC5UL) == 0x04) loop_tick();

    service_exit();
}

/* H'2085B4. The hall window out of the settings block.
 *
 * The byte goes into the high half of the word and is shifted there, so what
 * comes out is the byte times four times H'100 -- and the two bits that
 * shift off the top of the byte are lost, which for a setting above H'3F
 * makes the window wrap rather than grow. */
void hall_window_set(void)
{
    REG16(0x00110D2EUL) = (u16)((u16)(u8)(REG8(0x57FF8CUL) << 2) << 8);
}

/* H'209118. Code 08: the hall trim, running while the pedal is down.
 *
 * The address was H'20BFDA, which is V2's; H'209390 in the dispatch table
 * settles it. */
void service_hall_trim(void)
{
    REG8(0x00110D04UL) |= 0x01;
    REG8(0x00110D04UL) |= 0x02;
    REG8(0x00110D04UL) |= 0x20;
    REG8(0x00110D0BUL) |= 0x02;
    REG8(0x00110D04UL) &= (u8)~0x80;
    REG8(0xFFFEC7UL) |=        0x80;
    REG8(0x00110D06UL) |=        0x20;

    hall_window_set();

    do {
        loop_tick();

        if (REG8(0xFFFEC3UL) != 0) {
            if (!(REG8(0x00110D06UL) & 0x80) &&
                (short)REG16(0x00110D2EUL) <= 0x0064) {
                hall_trim();
            }
        } else {
            REG8(0x00110D06UL) &= (u8)~0x80;
            REG8(0x00119DE1UL) = 0x00;
            hall_window_set();
        }

        service_pass();
    } while (REG8(0xFFFEC5UL) == 0x08);

    REG8(0xFFFEC7UL) &= (u8)~0x80;
    REG8(0x00110D06UL) &= (u8)~0x20;
    REG8(0x00110D04UL) &= (u8)~0x80;

    speed_control_init();
    main_motor_service();
    service_exit();
}

/* H'208548, not V2's H'20B392. Code 09: analog channels 4 and 6 on the
 * screen, over and over.
 * Both are scaled by H'64 / H'100, and the raw byte is left in the two
 * foot-lift bytes -- which is what the screen draws from. */
void service_analog_show(void)
{
    do {
        u8 v;

        v = adc_get_result(4);
        REG8(0xFFFEF0UL) = v;
        REG8(0xFFFEE7UL) = (u8)((u16)(0x64 * (u16)v) / 0x0100);

        v = adc_get_result(6);
        REG8(0xFFFEF1UL) = v;
        REG8(0xFFFEE4UL) = (u8)((u16)(0x64 * (u16)v) / 0x0100);

        loop_tick();
    } while (REG8(0xFFFEC5UL) == 0x09);

    service_exit();
}

/* H'20860C. Code 0A: run and watch the hall reading, holding it inside the
 * window. H'110D2E counting past H'1D4C without the reading arriving is
 * what raises bit 7 of H'110D06.
 *
 * The address was H'20B436, which is unreached. H'20860C's thirteen
 * instructions are this routine's, loop condition included -- H'FFFEC5
 * still H'0A OR bit 7 of H'110D04 -- and service_module_test was claiming
 * it. */
void service_hall_watch(void)
{
    do {
        loop_tick();
        service_pass();

        if ((short)REG16(0x00110D2EUL) > 0) {
            if ((short)REG16(0x00110D2EUL) <= 0x1D4C) {
                REG8(0x00110D06UL) |= 0x80;
            }
        } else {
            REG16(0x00110D2EUL) = 0x3A98;
            REG8(0x00110D06UL) &= (u8)~0x80;
        }
    } while (REG8(0xFFFEC5UL) == 0x0A || (REG8(0x00110D04UL) & 0x80));

    service_exit();
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * The address was H'20860C, which is service_hall_watch above -- the body
 * there is that routine's, not this one's. And code H'0D is `break` in
 * V1's own service dispatcher at H'20A17E: the panel code this test would
 * run on does nothing in this build.
 *
 * service_module_pass, which only this calls, goes with it. */
void service_module_test(void)
{
    do {
        loop_tick();
        service_module_pass();
    } while (REG8(0xFFFEC5UL) == 0x0D);

    service_exit();
}

/* H'208FFE, not V2's H'20BE40. Code 0F: the foot-lift calibration.
 *
 * TWENTY instructions. The two stops are zeroed, the motor is cycled and
 * the foot driven up until the panel changes the code or bit 5 of H'110D0C
 * comes up, and then the two trim bytes go out through trim_to_eeprom --
 * H'209022 is a JSR to H'2072C2, which is the routine the handwheel trim
 * uses, not a flash-only writer of its own.
 *
 * V2's H'20BE40 scales the two stops into H'FFFEE4 and H'FFFEE7 on every
 * pass of the loop and again at the end, draws both of them on the screen,
 * and writes them to flash with a routine of its own. V1 has none of that:
 * no scaling, no number drawn, and the EEPROM written as well as the flash.
 * Those were the only live calls number_draw had, and the only one
 * foot_calibration_save had. */
void service_foot_calibrate(void)
{
    foot_zero();

    do {
        loop_tick();
        motor_2_cycle();
        foot_test_step();
    } while (REG8(0xFFFEC5UL) == 0x0F && !(REG8(0x00110D0CUL) & 0x20));

    trim_to_eeprom();
    REG8(0xFFFEC5UL) = 0x00;

    service_exit();
}

/* H'20925A. One pass of the service loop: a tick, the readings, and then
 * whichever test the panel is asking for. The two tables are laid out so
 * that the index into the handlers counts down as the key search counts up,
 * which is why the handler list is in the reverse order of the keys.
 *
 * Codes 80 to 84 are in the key table with handlers that do nothing at all,
 * and so is 0E, whose handler is a bare service_tick. */
void service_dispatch(void)
{
    loop_tick();
    service_readings();

    switch (REG8(0xFFFEC5UL)) {
    case 0x01: service_sew_slow();       break;
    case 0x02: service_sew_fast();       break;
    case 0x03: service_motor_cycle();    break;
    case 0x04: service_motor_home();     break;
    case 0x08: service_hall_trim();      break;
    case 0x09: service_analog_show();    break;
    case 0x0A: service_hall_watch();     break;
    /* H'2093A8 is one BRA: V1's code H'0D handler does nothing. V2's calls
     * its module test, and V2's key table has an H'0E as well, whose
     * handler is a bare service_tick. V1's forty-three keys are
     * 01 02 03 04 08 09 0A 0D 0F, 80..84, B1..B5 and C0..F5, and H'0E is
     * not among them. */
    case 0x0D: break;
    case 0x0F: service_foot_calibrate(); break;

    case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: break;

    case 0xB1: motors_off_stepped(); break;
    case 0xB2: motors_pos_FC();      break;
    case 0xB3: motors_pos_FD();      break;
    case 0xB4: motors_pos_FE();      break;
    case 0xB5: motors_pos_FF();      break;

    case 0xC0: motor_1_cycle();  break;
    case 0xC1: motor_1_off();    break;
    case 0xC2: motor_1_pos_FC(); break;
    case 0xC3: motor_1_pos_FD(); break;
    case 0xC4: motor_1_pos_FE(); break;
    case 0xC5: motor_1_pos_FF(); break;

    case 0xD0: motor_2_cycle();  break;
    case 0xD1: motor_2_off();    break;
    case 0xD2: motor_2_pos_FC(); break;
    case 0xD3: motor_2_pos_FD(); break;
    case 0xD4: motor_2_pos_FE(); break;
    case 0xD5: motor_2_pos_FF(); break;

    case 0xE0: motor_3_cycle();  break;
    case 0xE1: motor_3_off();    break;
    case 0xE2: motor_3_pos_FC(); break;
    case 0xE3: motor_3_pos_FD(); break;
    case 0xE4: motor_3_pos_FE(); break;
    case 0xE5: motor_3_pos_FF(); break;

    case 0xF0: motor_4_cycle();  break;
    case 0xF1: motor_4_off();    break;
    case 0xF2: motor_4_pos_FC(); break;
    case 0xF3: motor_4_pos_FD(); break;
    case 0xF4: motor_4_pos_FE(); break;
    case 0xF5: motor_4_pos_FF(); break;

    default: break;
    }
}
