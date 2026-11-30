/* The front panel: the key matrix, and the touch panel read on the same
 * pass. See app_keys.h for how the two fit together.
 *
 * These were in app_motor.c and app_flash.c, which is where reading the ROM
 * in address order first put them; neither is what they are for.
 */
#include "app.h"
#include "app_keys.h"

/* H'206610. The three port C strobes driven high. Called by `port_c_init`
 * below and three times by `key_banks_read`, in both cases straight after
 * those same pins are turned round to inputs -- on this part writing the
 * data register of an input pin sets what the pin will read as the moment
 * it becomes an output again.
 *
 * The comment here used to say "called only from the routine below", which
 * was true of where it sat in app_flash.c and not of the code. */
void port_c_bits_high(void)
{
    PCDR |= 0x01;
    PCDR |= 0x02;
    PCDR |= 0x40;
}
/* H'20678C, not V2's H'209332, which in V1 is in the middle of
 * service_hall_trim. Port C bits 0, 1 and 6 to inputs, P4 bit 5 to an
 * input, then the three data bits above. */
void port_c_init(void)
{
    u8 v;

    v = (u8)(PCDDR_SHADOW & (u8)~0x01); PCDDR = v;
    v = (u8)(v            & (u8)~0x02); PCDDR = v;
    v = (u8)(v            & (u8)~0x40); PCDDR = v;
    PCDDR_SHADOW = v;

    v = (u8)(P4DDR_SHADOW & (u8)~0x20);
    P4DDR = v;
    P4DDR_SHADOW = v;

    port_c_bits_high();
}
/* H'2065CE. The touch panel's two axes, off analog channels 0 and 1. Below
 * H'05 is not a real reading, so it becomes H'02 -- which is also what the
 * debounce writes when the reading moves, and what H'20DD0C later treats as
 * the screen not being touched at all.
 *
 * Not the knobs, despite the name the first reading of this gave it: those
 * are the quadrature pairs on port C that H'20782E and H'2078BC follow.
 * Everything this leaves ends up in H'FFFED9 and H'FFFEDA, the raw touch
 * coordinates H'20DD0C scales by the calibration at H'119E30. */
void touch_read(void)
{
    u8 v;

    v = adc_get_result(0);
    REG8(0x00119DBFUL) = v;
    if (v < 0x05) REG8(0x00119DBFUL) = 0x02;

    v = adc_get_result(1);
    REG8(0x00119DBEUL) = v;
    if (v < 0x05) REG8(0x00119DBEUL) = 0x02;
}
/* H'20661E. One pass over the three strobes. Each is made an output and
 * driven low on its own, the latch read, and the three put back high
 * together. The knobs are read on the odd passes. */
void key_banks_read(void)
{
    u8 v;

    v = (u8)(PCDDR_SHADOW | 0x01); PCDDR = v;
    PCDR &= (u8)~0x01;
    REG8(0x00119DB8UL) = (u8)~KEY_LATCH;
    PCDDR_SHADOW = v;
    port_c_bits_high();

    v = (u8)(PCDDR_SHADOW & (u8)~0x01); PCDDR = v;
    v = (u8)(v | 0x02);                 PCDDR = v;
    PCDR &= (u8)~0x02;
    REG8(0x00119DB9UL) = (u8)~KEY_LATCH;
    PCDDR_SHADOW = v;
    port_c_bits_high();

    v = (u8)(PCDDR_SHADOW & (u8)~0x02); PCDDR = v;
    v = (u8)(v | 0x40);                 PCDDR = v;
    PCDR &= (u8)~0x40;
    REG8(0x00119DBAUL) = (u8)~KEY_LATCH;
    PCDDR_SHADOW = v;
    port_c_bits_high();

    v = (u8)(PCDDR_SHADOW & (u8)~0x40); PCDDR = v;
    PCDDR_SHADOW = v;

    if (KEY_PASS & 0x01) touch_read();
}
/* H'2066BC. What survives the pass: a bank that has changed is thrown away
 * rather than kept, and a touch reading that has moved by more than two is
 * put back to H'02, which cannot pass the test at the end. */
void key_scan_compare(void)
{
    short a, b;

    if (REG8(0x00119DBBUL) != REG8(0x00119DB8UL)) REG8(0x00119DBBUL) = 0;
    if (REG8(0x00119DBCUL) != REG8(0x00119DB9UL)) REG8(0x00119DBCUL) = 0;
    if (REG8(0x00119DBDUL) != REG8(0x00119DBAUL)) REG8(0x00119DBDUL) = 0;

    a = (short)REG8(0x00119DBEUL);
    b = (short)REG8(0x00119DC0UL);
    if (!((short)(a - 2) <= b && (short)(a + 2) >= b)) REG8(0x00119DC0UL) = 0x02;

    a = (short)REG8(0x00119DBFUL);
    b = (short)REG8(0x00119DC1UL);
    if (!((short)(a - 2) <= b && (short)(a + 2) >= b)) REG8(0x00119DC1UL) = 0x02;
}
/* H'206816. The first pass: read, and keep what was read as the reference
 * every later pass is measured against.
 *
 * NOT A CALLABLE ENTRY. H'206816 is the first arm of key_scan_step's jump
 * table at H'2067EE, and key_scan_step opens with PUSH.W R5 and PUSH.L ER6;
 * every arm leaves by BRA H'20698C, which pops both and returns. Entering
 * H'206816 with only a return address on the stack unbalances it -- the run
 * reaches the end of key_banks_read and then goes to H'00000F -- so no case
 * can call it directly. It is covered through key_scan_step instead. */
void key_scan_first(void)
{
    KEY_PASS++;
    key_banks_read();
    REG8(0x00119DBBUL) = REG8(0x00119DB8UL);
    REG8(0x00119DBCUL) = REG8(0x00119DB9UL);
    REG8(0x00119DBDUL) = REG8(0x00119DBAUL);
    REG8(0x00119DC0UL) = REG8(0x00119DBEUL);
    REG8(0x00119DC1UL) = REG8(0x00119DBFUL);
}
/* H'206770, and H'206868 to H'2068A0, which are eight entries that do
 * nothing but reach it. */
void key_scan_again(void)
{
    KEY_PASS++;
    key_banks_read();
    key_scan_compare();
}
/* H'2068A8. The tenth pass, which publishes.
 *
 * NOT A CALLABLE ENTRY, for the same reason as key_scan_first: it is the
 * last arm of key_scan_step's table and it leaves by BRA H'20698C, which
 * pops what H'2067BE pushed. Covered through key_scan_step.
 *
 * The three banks go to H'FFFEDB..H'FFFEDD. If any key came through, a
 * hold-off of H'96 goes into H'119DB6 and no further scan starts until an
 * interrupt has counted it down -- that is the auto-repeat rate. The touch
 * coordinates go to H'FFFED9 and H'FFFEDA, only when both axes are above
 * H'05, and only once, latched by bit 1 of H'119DC2 so that a finger held
 * still does not keep re-sending it. Bit 7 of H'FFFEF7 is something else owning the panel: then everything
 * published this pass is taken back, unless a key in the second bank asked
 * for it.
 */
void key_scan_finish(void)
{
    u8 bank0, bank2;

    KEY_PASS = 0;
    key_banks_read();
    key_scan_compare();

    bank0 = REG8(0x00119DBBUL);
    REG8(0xFFFEDCUL) = REG8(0x00119DBCUL);
    bank2 = REG8(0x00119DBDUL);
    REG8(0xFFFEDDUL) = bank2;
    REG8(0xFFFEDBUL) = bank0;

    if (bank0 == 0 && REG8(0xFFFEDCUL) == 0 && bank2 == 0) KEY_HOLDOFF = 0;
    else                                                   KEY_HOLDOFF = 0x96;

    if (REG8(0x00119DC0UL) <= 0x05 || REG8(0x00119DC1UL) <= 0x05) {
        REG8(0x00119DC2UL) &= (u8)~0x02;
        REG8(0xFFFEDAUL) = 0;
        REG8(0xFFFED9UL) = 0;
    } else if (!(REG8(0x00119DC2UL) & 0x02)) {
        REG8(0x00119DC2UL) |= 0x02;
        REG8(0xFFFED9UL) = REG8(0x00119DC0UL);
        REG8(0xFFFEDAUL) = REG8(0x00119DC1UL);
    }

    if ((REG8(0xFFFEF7UL) & 0x80) && !(REG8(0xFFFEDCUL) & 0x20)) {
        REG8(0xFFFEDAUL) = 0;
        REG8(0xFFFED9UL) = 0;
        REG8(0xFFFEDDUL) = 0;
        REG8(0xFFFEDCUL) = 0;
        REG8(0xFFFEDBUL) = 0;
    }
}
/* H'2067BE. One pass, or nothing while the hold-off is running. */
void key_scan_step(void)
{
    if (KEY_HOLDOFF != 0) return;

    switch (KEY_PASS) {
    case 0x00: key_scan_first(); break;
    case 0x01: case 0x02: case 0x03: case 0x04:
    case 0x05: case 0x06: case 0x07: case 0x08: key_scan_again(); break;
    case 0x09: key_scan_finish(); break;
    default: break;
    }
}
/* H'2083AA, not V2's H'20B16C. A whole settled scan, then what the machine
 * makes of it.
 *
 * Bit 2 of the first bank is the one that matters here: it says the
 * embroidery module is attached, and its absence is what decides whether
 * H'FFFEC5 -- which analog_scan reads before it will write the trim back to
 * the settings store -- is left at zero or set to 6.
 *
 * H'2083E0 and H'2083E4 are two BEQs to the SAME place, H'2083FA, so a
 * second bank with bit 3 up and bit 5 down takes the clearing arm just as a
 * bank with bit 3 down does. The port's else-if had no else, so that case
 * left H'FFFEC4 and H'FFFEC5 as they stood.
 */
void keys_scan_settled(void)
{
    do {
        key_scan_step();
    } while (KEY_PASS != 0);

    if (REG8(0xFFFEDBUL) & 0x04) {
        PEDAL_FLAGS |= 0x80;
        REG8(0xFFFEC5UL) = 0;
    } else {
        const u8 v = REG8(0xFFFEDDUL);

        if ((v & 0x08) && (v & 0x20)) {
            PEDAL_FLAGS |= 0x80;
            REG8(0xFFFEC5UL) = 0x06;
        } else {
            PEDAL_FLAGS &= (u8)~0x80;
            REG8(0xFFFEC5UL) = 0;
        }
    }
}
