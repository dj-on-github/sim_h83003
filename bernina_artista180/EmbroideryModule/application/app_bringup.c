/* The bring-up chain app_init works through, rebuilt in C.
 *
 * These are the six routines app_init calls in order before it enters the
 * main dispatcher. Each is named for what it does -- read out of the
 * disassembly -- and carries the address it stands for. They are kept here,
 * apart from app_init, so the calls survive as calls: an empty routine beside
 * its caller would be inlined to nothing and the shape of the start-up
 * sequence would be lost.
 *
 * Companion to app_boot.c (the entry sequence and app_init) and app.h (the
 * declarations).
 *
 * The routines these still reach that are not themselves reconstructed are
 * called through the native-ABI thunks in app_native.h, so the original code
 * runs underneath at its own address and the bring-up's effect on memory is
 * the original's.
 */

#include "app_native.h"

/* ---- H'201C16: interrupt_controller_init -------------------------------
 *
 * The big one, and misnamed by its opening: it sets SYSCR, the interrupt
 * priorities and IRQ sense, then goes on to the whole of the chip's external
 * bus, every I/O port, three ITU channels, two DMAC channels and SCI0 --
 * and then clears and seeds the application's work RAM. It ends by enabling
 * interrupts (ANDC #H'3F,CCR) and calling three routines that are not yet
 * reconstructed.
 *
 * P7DR bit 0 is read once at the top and consulted four times after: it is a
 * board-variant strap, and it picks the external bus width and wait states,
 * the port C direction, and which way the H'FFFED9 bit-1 flag goes at the
 * end. The reconstruction reads it once, as the original does, rather than
 * re-reading the port -- the value must not change mid-routine.
 */
void interrupt_controller_init(void)
{
    const u8 strap = (u8)(P7DR & 0x01);
    u32 i;

    SYSCR = 0x0B;
    IPRA  = 0xC0;
    IPRB  = 0xC0;
    ISCR  = 0xF0;

    /* External bus. In ABWCR a set bit means 8-bit access for that area, so
     * the STRAPPED path is the NARROW one -- H'FF is 8-bit everywhere --
     * and the unstrapped H'BD leaves areas 1 and 6 in 16-bit access. The
     * H'21CD00 call on the strapped path is part of that set-up.
     *
     * The delay routine corroborates it: delay_service (app_ports.c) picks
     * 875 inner iterations when the strap is CLEAR against 425 when it is
     * set, and the wider bus is exactly where more iterations would be
     * needed for the same length of wait. */
    if (strap) {
        ABWCR = 0xFF;
        ASTCR = 0xBD;
        bus_state_check();
    } else {
        ABWCR = 0xBD;
        ASTCR = 0xBC;
    }
    WCR  = 0xF1;
    WCER = 0x01;

    /* I/O ports. P4 drives the EEPROM lines and takes its pull-ups from
     * P4PCR; ports A and B are the stepper phases, driven high. */
    P4DDR = 0x21;
    P4DR  = 0x21;
    P4PCR = 0x1E;
    P6DDR = 0x84;
    P6DR  = 0x84;
    P8DDR = 0xFC;
    P9DDR = 0xC3;
    PADDR = 0xFF;
    PADR  = 0xFF;
    PBDDR = 0xFF;
    PBDR  = 0xFF;
    PCDDR = strap ? 0x00 : 0x10;

    /* ITU. Channels 3 and 4 are the motor timers (TFCR H'C0 puts them in a
     * complementary PWM pair, TOER enables their outputs); channel 1 is the
     * millisecond tick. All three are left stopped -- the three BCLRs on
     * TSTR -- for whoever starts them. */
    GRA1 = 0xFFFF;
    TFCR = 0xC0;
    TMDR = 0x80;
    TOER = 0xC0;
    TCR3 = 0xA0;
    TCR4 = 0xA0;
    TCR1 = 0xA3;
    TSTR &= (u8)~0x08;
    TSTR &= (u8)~0x10;
    TSTR &= (u8)~0x02;

    /* DMAC channels 1 and 2, short address mode. IOAR1A/IOAR1B point at
     * H'FFFFB3 (TDR0) and H'FFFFB5 (RDR0) -- the low byte of the I/O address
     * -- so channel 1 is the SCI0 transmit and receive engine. */
    IOAR1A = 0xB3;
    DTCR1A = 0x04;
    IOAR1B = 0xB5;
    DTCR1B = 0x05;
    DTCR2A = 0x16;
    DTCR2B = 0x10;
    DTCR2B &= (u8)~0x02;

    /* SCI0: 8N1 at BRR H'05, receive and transmit enabled, RIE set. */
    SMR0  = 0x00;
    BRR0  = 0x05;
    P9DR |= 0x03;
    REG8(0x0205A7UL) = 0x00;
    TIER3 = 0xF9;
    TIER4 = 0xF9;
    SCR0  = 0x50;
    SCR0 |= 0x10;
    P9DR |= 0x03;

    /* Work RAM: the three motion constants at H'020764.. and the copies of
     * them the interrupt handlers read out of on-chip RAM. */
    REG8(0x02069EUL)  = 0x00;
    REG8(0x02069FUL)  = 0x00;
    REG8(0x020770UL)  = 0x3C;
    REG32(0x020764UL) = 0x0001B342UL;
    REG32(0x020768UL) = 0x0001FD7AUL;
    REG32(0x02076CUL) = 0x00023812UL;

    REG32(0xFFFD2AUL) = 0x00024080UL;
    REG32(0xFFFD2EUL) = 0x000201DCUL;
    REG32(0xFFFD32UL) = 0x00024480UL;
    REG32(0xFFFD36UL) = 0x00028E98UL;
    REG8(0xFFFD24UL)  = 0x1C;
    REG8(0xFFFD25UL)  = REG8(0x020770UL);
    REG32(0xFFFD26UL) = REG32(0x020764UL);
    REG32(0xFFFD3AUL) = REG32(0x020768UL);
    REG32(0xFFFD3EUL) = REG32(0x02076CUL);
    REG16(0xFFFED0UL) = 0x0000;
    REG32(0xFFFD10UL) = 0x0005EF00UL;

    /* The item state table, H'0201DC, H'01F8 bytes: cleared, then the
     * current item's second byte set. H'020422 still holds the item index
     * here -- it is zeroed a few lines below. */
    for (i = 0; i < 0x1F8UL; i++)
        REG8(0x000201DCUL + i) = 0x00;
    REG8(0x000201DFUL + item_base()) = 0x01;

    /* The twelve one-shot request flags the main loop polls. */
    for (i = 0; i < 0x0CUL; i++)
        REG8(0x000203D4UL + i) = 0x00;

    REG8(0xFFFD42UL)  = 0x01;
    REG8(0xFFFD4BUL)  = 0x0A;
    REG8(0xFFFD4CUL)  = 0x14;
    REG32(0x0205AAUL) = 0x40600000UL;   /* 3.5f -- a speed or scale default */

    /* The original stores R6L here, and R6L is the low byte of the longword
     * it has just written -- so this is a zero, not the H'14 above it. */
    REG8(0x020422UL)  = 0x00;
    REG16(0x020424UL) = 0x0000;
    REG8(0x020886UL)  = 0x00;
    REG8(0x02089EUL)  = 0x00;
    REG8(0x02089AUL)  = 0x00;
    REG8(0x0208B2UL)  = 0x00;
    REG8(0x02089BUL)  = 0x00;
    REG8(0x02089DUL)  = 0x00;

    REG16(0x0203E0UL) = 0x0000;
    REG16(0x0203E2UL) = 0x0000;
    REG16(0x0203E4UL) = 0x0000;
    REG16(0x0203E6UL) = 0x0000;
    REG16(0x0203E8UL) = 0x0000;
    REG16(0x0203EAUL) = 0x0000;

    REG8(0x0282BCUL) = 0x14;
    REG8(0x0282BDUL) = 0x96;
    REG8(0x024482UL) = 0x09;
    REG8(0x024483UL) = 0x3E;
    REG8(0x024480UL) = 0x00;
    REG8(0x024481UL) = 0x00;

    /* Six bytes of the identity block at H'200103 copied into the settings
     * area -- the module's own version string, kept where the settings
     * comparison at H'2115C6 can reach it. */
    for (i = 0; i < 6UL; i++)
        REG8(0x00028E90UL + i) = REG8(0x00200103UL + i);
    REG8(0x028E96UL) = 0x00;

    /* Twenty-eight sixteen-byte records from H'02001C up to H'0201DC, each
     * seeded with the same defaults. */
    for (i = 0; i < 0x1CUL; i++) {
        const u32 r = 0x0002001CUL + (i << 4);

        REG16(r + 0x0C) = 0x0000;
        REG16(r + 0x0E) = 0x0000;
        REG8(r + 0x00)  = 0x32;
        REG8(r + 0x01)  = 0x32;
        REG8(r + 0x02)  = 0x32;
        REG8(r + 0x03)  = 0x32;
        REG8(r + 0x04)  = 0x5F;
        REG8(r + 0x05)  = 0x00;
        REG8(r + 0x06)  = 0x24;
        REG8(r + 0x07)  = 0x32;
        REG8(r + 0x08)  = 0x32;
        REG8(r + 0x09)  = 0x00;
        REG8(r + 0x0A)  = 0x00;
        REG8(r + 0x0B)  = 0x00;
    }

    item_settings_load();

    for (i = 0; i < 8UL; i++)
        REG8(0x00020432UL + i) = 0x00;

    REG8(0xFFFEFBUL) = 0x01;
    REG8(0xFFFDB5UL) = 0x01;
    REG8(0xFFFDB7UL) = 0x01;

    (void)settings_poll();

    REG8(0x028F48UL) = 0x80;
    REG8(0x028F49UL) = 0x81;
    REG8(0xFFFD48UL) = 0x00;

    /* Interrupts on: clear I and UI. Everything above ran with them masked. */
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");

    (void)card_ports_init();
    session_reopen();
    (void)store_word_21CC0(0);

    P9DR |= 0x03;

    if (strap == 0) {
        REG8(0xFFFED9UL) |= 0x02;
        P9DDR = 0xD3;
    } else {
        REG8(0xFFFED9UL) &= (u8)~0x02;
    }
}

/* ---- H'201998: startup_phase_init --------------------------------------
 *
 * The first start-up phase. It delays, sets the phase byte at H'020889 to 9
 * and raises bit 6 of H'FFFED8 to say the phase is running, then waits.
 *
 * The two bytes it waits on -- H'020886 and H'02089E -- are set elsewhere and
 * cleared by the work H'20022A does, and the routine goes forward only when
 * BOTH are clear: a non-zero byte means it keeps servicing. So the spins are
 * "while either is set", not "while both are clear". While it spins it
 * services the ITU channel 1 tick (TSR1 bit 0 -> H'21689E) and calls H'20022A
 * once a turn; bit 6 of H'FFFED8 going away underneath it is the abandon
 * signal and it returns without running the closing block.
 *
 * The second wait has an extra exit: on a tick it delays H'0A and then either
 * returns (bit 6 gone) or goes back to the FIRST wait -- H'201A3E branches to
 * H'2019B6, not to the top, so the entry delay and the two stores above it do
 * not run again. That is why the loop below is written with a label rather
 * than as an outer for(;;).
 *
 * Every byte it tests is written by an interrupt, so all of them are read
 * fresh each turn through REG8 and no test is hoisted out of a loop.
 */
void startup_phase_init(void)
{
    delay_service(0x01F4);                  /* H'213BA0 */
    REG8(0x020889UL)  = 0x09;
    REG8(0xFFFED8UL) |= 0x40;

spin1:                                      /* H'2019B6 */
    while (REG8(0x020886UL) != 0 || REG8(0x02089EUL) != 0) {
        if ((REG8(0xFFFED8UL) & 0x40) == 0)
            return;                         /* H'2019D0 -> H'201A64 */
        if (TSR1 & 0x01)
            serial_tick_service();
        nat0(0x20022AUL);
    }

    /* H'2019E4 -- both clear, so the phase goes forward. */
    (void)panel_state_update();
    REG8(0x02088AUL) = (u8)((REG8(0xFFFED9UL) & 0x01) ? 0x01 : 0x00);
    REG8(0x020889UL) = 0x09;
    link_session_reset();

    for (;;) {                              /* H'201A10 */
        if (REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0)
            break;                          /* H'201A48 */
        if (TSR1 & 0x01) {
            serial_tick_service();
            delay_service(0x000A);
            if ((REG8(0xFFFED8UL) & 0x40) == 0)
                return;                     /* H'201A3C -> H'201A64 */
            goto spin1;                     /* H'201A3E */
        }
        nat0(0x20022AUL);
    }

    REG16(0xFFFED4UL) = 0x0000;
    REG8(0xFFFED9UL) |= 0x80;
    REG8(0xFFFED8UL) &= (u8)~0x40;
}

/* ---- H'2115C6: slot_table_init -----------------------------------------
 *
 * The settings block carries a ten-byte copy of the module's identity, at
 * H'028E7C, and H'028E88 holds the magic H'2ACD that says the block has ever
 * been written. This compares the stored copy against the identity in the
 * application image at H'200100.
 *
 * If the magic is absent the twenty bytes at H'028E7A are cleared first. If
 * the identity differs -- a new firmware version -- the new one is stored,
 * the magic is set, and it waits (with the same abort bytes startup_phase_init
 * watches, plus two H'FFFED8 masks) before running the H'211700 routine that
 * acts on the change.
 *
 * A matching identity means none of that happens: the common path is the
 * ten-byte compare and nothing else.
 */
void slot_table_init(void)
{
    u16 i;

    identity_copy();

    /* First index at which the stored identity differs; 10 means it does not.
     * The original compares a zero-extended byte against a sign-extended one,
     * so a stored byte of H'80 or above never matches -- reproduced. */
    for (i = 0; i < 10; i++) {
        const u16 stored = (u16)REG8(0x00028E7CUL + i);
        const u16 want   = (u16)(s16)(s8)REG8(0x00200100UL + i);  /* EXTS.W */
        if (stored != want)
            break;
    }

    if (REG16(0x028E88UL) != 0x2ACD) {
        u16 j;
        for (j = 0; j < 0x14; j++)
            REG8(0x00028E7AUL + j) = 0x00;
    }

    if (i < 10) {
        u16 j;
        for (j = 0; j < 10; j++)
            REG8(0x00028E7CUL + j) = REG8(0x00200100UL + j);
        REG16(0x028E88UL) = 0x2ACD;

        delay_service(0x07D0);              /* H'213BA0 */

        /* Wait for either abort byte, with the H'FFFED8 gates the original
         * checks in this order. */
        for (;;) {
            if ((REG8(0xFFFED8UL) & 0x21) == 0 &&
                REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0 &&
                (REG8(0xFFFED8UL) & 0x22) == 0 &&
                REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0)
                break;
        }

        identity_write();
    }
}

/* ---- H'201B10: work_pointer_table_init ---------------------------------
 *
 * Eighteen longwords at H'024000: a table of pointers to the work areas the
 * rest of the firmware reaches its state through. Nothing but stores.
 */
void work_pointer_table_init(void)
{
    REG32(0x024000UL) = 0x00FFFD42UL;
    REG32(0x024004UL) = 0x00FFFED4UL;
    REG32(0x024008UL) = 0x000203FCUL;
    REG32(0x02400CUL) = 0x000282AEUL;
    REG32(0x024010UL) = 0x00020422UL;
    REG32(0x024014UL) = 0x000201DCUL;
    REG32(0x024018UL) = 0x00024080UL;
    REG32(0x02401CUL) = 0x00FFFEE4UL;
    REG32(0x024020UL) = 0x00020424UL;
    REG32(0x024024UL) = 0x00FFFDB2UL;
    REG32(0x024028UL) = 0x0002001CUL;
    REG32(0x02402CUL) = 0x000203D4UL;
    REG32(0x024030UL) = 0x00028E7AUL;
    REG32(0x024034UL) = 0x00028236UL;
    REG32(0x024038UL) = 0x00028F48UL;
    REG32(0x02403CUL) = 0x0002069EUL;
    REG32(0x024040UL) = 0x000206A0UL;
    REG32(0x024044UL) = 0x00020764UL;
}

/* ---- H'210E64: item_state_init -----------------------------------------
 *
 * Marks the current item's record live and lays down three parallel H'022E
 * byte arrays -- a repeating 1..9 ramp at H'02452E, H'F0 at H'02475C and
 * H'AA at H'02498A -- then clears H'0BB8 bytes at H'05F000.
 *
 * The three arrays are one per stitch position; the ramp is a colour or
 * needle index cycling 1..9, and the two constants are the defaults beside
 * it. H'05F000 is the frame buffer area.
 */
void item_state_init(void)
{
    u32 i;
    u8  n = 0;

    REG8(0x000201DCUL + item_base()) = 0x01;

    for (i = 0; i < 0x22EUL; i++) {
        n++;
        REG8(0x0002452EUL + i) = n;
        if (n == 0x09)
            n = 0;
    }

    for (i = 0; i < 0x22EUL; i++)
        REG8(0x0002475CUL + i) = 0xF0;

    for (i = 0; i < 0x22EUL; i++)
        REG8(0x0002498AUL + i) = 0xAA;

    for (i = 0; i < 0xBB8UL; i++)
        REG8(0x0005F000UL + i) = 0x00;
}

/* H'21CD00.  Settle the bus access state from which boot ROM this is. The
 * four bytes at H'000100 are compared with the application's own copy at
 * H'230382 -- as the original does it, a zero-extended ROM byte against a
 * sign-extended copy byte, so a copy byte of H'80 or above never matches.
 * A matching ROM is then asked for H'46 at H'000108, a different one for
 * H'0C at H'002340; either answer clears ASTCR bit 0.
 *
 * The reads below H'000200 are the boot ROM's own bytes; GCC's bounds
 * checker takes an absolute address that small for a null-page access and
 * warns, so the warning is turned off for this routine alone. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
void bus_state_check(void)
{
    u8 same = 1, yes, i;

    for (i = 0; i < 4; i++)
        if (same && (u16)REG8(0x000100UL + i)
                    != (u16)(s16)(s8)REG8(0x230382UL + i))
            same = 0;
    if (same)
        yes = (REG8(0x000108UL) == 0x46) ? 1 : 0;
    else
        yes = (REG8(0x002340UL) == 0x0C) ? 1 : 0;
    if (yes)
        ASTCR &= (u8)~0x01;
}
#pragma GCC diagnostic pop

/* H'211700.  Write the module identity block at H'028E7A to its flash home
 * at H'270000, once the link is quiet: H'FFFED8 bits 0 and 5 clear and
 * both busy bytes clear, then bits 1 and 5 and the busy bytes again -- the
 * original asks twice. H'FFFEF7 is raised for the duration; it is the
 * dispatcher's request byte for this very routine, and a closed gate
 * leaves it up so the dispatcher asks again next pass. Around the write
 * the boot ROM is told through the H'20023C and H'200238 callbacks, the
 * CCR's UI bit is raised and I dropped, and both are dropped after; the
 * flash driver is the strap's, flash_load_and_run or flash_load_alt by
 * H'FFFED9 bit 1. */
void identity_write(void)
{
    REG8(0xFFFEF7UL) = 1;
    if ((REG8(0xFFFED8UL) & 0x21) != 0 || REG8(0x020886UL) != 0
        || REG8(0x02089EUL) != 0 || (REG8(0xFFFED8UL) & 0x22) != 0
        || REG8(0x020886UL) != 0 || REG8(0x02089EUL) != 0)
        return;
    nat0(0x20023CUL);
    __asm__ volatile("orc #0x40,ccr\n\tandc #0x7f,ccr" ::: "cc", "memory");
    if (REG8(0xFFFED9UL) & 0x02)
        flash_load_and_run(0x00270000UL, 0x00028E7AUL);
    else
        flash_load_alt(0x00270000UL, 0x00028E7AUL);
    nat0(0x200238UL);
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
    REG8(0xFFFEF7UL) = 0;
    REG8(0xFFFED8UL) &= (u8)~0x20;
}
