/* The artista 180 application, rebuilt in C: the two main loops, the
 * timebase, and the five interrupt handlers.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* H'209492. */
void main_loop_service(void)
{
    loop_tick();
    service_dispatch();
}

/* H'206020. */
void main_loop_normal(void)
{
    embroidery_service();
    key_and_diag();
    screen_dispatch();
    service_tick();          /* H'206000 */
}

/* NOT ENTERED BY ANY CASE. One of the three entry points; nothing in
 * the C calls it. */
void app_init(void)
{
    machine_init();

    if (SERVICE_MODE_FLAG & 0x80) {
        for (;;) {
            main_loop_service();
        }
    }
    for (;;) {
        main_loop_normal();
    }
}

/* H'200790. Not the main loop -- that is app_init, which never returns.
 * This is the trap the entry jumps to if it ever does, and in the original
 * it is a single instruction branching to itself. Reproduced exactly. */
/* NOT ENTERED BY ANY CASE. Its one caller is alt_entry, which is an
 * entry point and is never entered either. */
/* ADDRESS IS RIGHT. V1 at H'200790 is `BRA H'200790', the one instruction
 * the comment above describes, and it sits immediately after memory_check's
 * RTS at H'20078E. alt_entry JUMPS here rather than calling, so no JSR, BSR
 * or table entry names it and tools/claimedaddr.py can only report it
 * "unreached". */
void app_main(void)
{
    for (;;) {
    }
}

/* The 'G' command's target, H'200384. The original sends an 'O' and carries
 * on, which is how the download protocol's caller knows the handover
 * happened. Kept, because the boot ROM's tests check for it. */
/* NOT ENTERED BY ANY CASE. This is where the program starts, not a
 * routine a case calls: nothing in the C names it, and app_main below is
 * reached only from here. */
void alt_entry(void)
{
    while (!(SSR1 & SSR_TDRE)) { }
    TDR1 = 'O';
    SSR1 = (u8)~SSR_TDRE;
    app_main();
}

/* The two output latches. Both are write-only and both carry more than one
 * thing, so every change is made on the shadow. The pair of writes is not a
 * mistake: the coil enables come up one bit at a time, and the intermediate
 * value goes out to the latch as well. */
static void latch_a_on(u8 first, u8 second)
{
    u8 v = (u8)(REG8(0xFFFD38UL) | first);
    REG8(0x0A0000UL) = v;
    v = (u8)(v | second);
    REG8(0x0A0000UL) = v;
    REG8(0xFFFD38UL) = v;
}

static void latch_a_off(u8 first, u8 second)
{
    u8 v = (u8)(REG8(0xFFFD38UL) & ~first);
    REG8(0x0A0000UL) = v;
    v = (u8)(v & ~second);
    REG8(0x0A0000UL) = v;
    REG8(0xFFFD38UL) = v;
}

static void latch_a_bit(u8 mask, int on)
{
    const u8 v = on ? (u8)(REG8(0xFFFD38UL) | mask)
                    : (u8)(REG8(0xFFFD38UL) & ~mask);
    REG8(0x0A0000UL) = v;
    REG8(0xFFFD38UL) = v;
}

static void latch_b_on(u8 first, u8 second)
{
    u8 v = (u8)(REG8(0xFFFD39UL) | first);
    REG8(0x0C0000UL) = v;
    v = (u8)(v | second);
    REG8(0x0C0000UL) = v;
    REG8(0xFFFD39UL) = v;
}

static void latch_b_off(u8 first, u8 second)
{
    u8 v = (u8)(REG8(0xFFFD39UL) & ~first);
    REG8(0x0C0000UL) = v;
    v = (u8)(v & ~second);
    REG8(0x0C0000UL) = v;
    REG8(0xFFFD39UL) = v;
}

/* ---- the machine's timebase and its steppers ---------------------------
 * Seven timer interrupt handlers, and the forty routines under them. Nothing
 * in the application waits on anything without these: H'110D24, H'110D28,
 * H'110D2A, H'110D2C and H'110D2E are all counted here, and so is every step
 * of every stepper motor.
 *
 * The phase patterns live as data in the code region, from H'23C684 to
 * H'23C922, and are read where they lie -- like the pattern data, they are
 * above the rebuilt image and mergeapp leaves them alone.
 *
 * Two output latches carry the coil drives: H'0A0000, shadowed at H'FFFD38,
 * and H'0C0000 at H'FFFD39. Both are write-only, so a change is always made
 * on the shadow and then written out.
 */

/* ---- the four steppers, one phase at a time ---------------------------
 * Each motor has a phase index counted 0..7 (0..3 for the fourth), a
 * position counter, and a table of coil patterns. The "_back" form steps the
 * index down and the "_on" form steps it up; which one runs is a direction
 * bit in the motor's flag byte.
 */

/* H'2098F8. Motor 1 -- the needle position -- in the high nibble of the
 * TPC output at H'FFFFA5. */
void motor_1_step(void)
{
    u8 phase;

    if (REG8(0x00119DE7UL) & 0x01) {
        REG8(0x00119DECUL) = (u8)(REG8(0x00119DECUL) + 1);
        phase = REG8(0x00119DEAUL);
        REG8(0x00119DEAUL) = (u8)((phase == 0) ? 0x07 : (phase - 1));
        REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0x0F);
        REG8(0xFFFFA5UL) =
            (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C68CUL + REG8(0x00119DEAUL)));
    } else {
        REG8(0x00119DECUL) = (u8)(REG8(0x00119DECUL) - 1);
        phase = REG8(0x00119DEAUL);
        REG8(0x00119DEAUL) = (u8)((phase >= 0x07) ? 0x00 : (phase + 1));
        REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0x0F);
        REG8(0xFFFFA5UL) =
            (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C684UL + REG8(0x00119DEAUL)));
    }
}

/* H'209B80. Motor 1 forward only, from the third table. */
void motor_1_step_home(void)
{
    const u8 phase = REG8(0x00119DEAUL);

    REG8(0x00119DEAUL) = (u8)((phase >= 0x07) ? 0x00 : (phase + 1));
    REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0x0F);
    REG8(0xFFFFA5UL) =
        (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C694UL + REG8(0x00119DEAUL)));
}

/* H'20999C. Motor 2 -- the feed -- in the low nibble of the same latch. Its
 * position counter moves by two, not one. */
void motor_2_step(void)
{
    u8 phase;

    if (REG8(0x00119DE7UL) & 0x08) {
        REG8(0x00119DF2UL) = (u8)(REG8(0x00119DF2UL) + 2);
        phase = REG8(0x00119DF0UL);
        REG8(0x00119DF0UL) = (u8)((phase == 0) ? 0x07 : (phase - 1));
        REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0xF0);
        REG8(0xFFFFA5UL) =
            (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C7A4UL + REG8(0x00119DF0UL)));
    } else {
        REG8(0x00119DF2UL) = (u8)(REG8(0x00119DF2UL) - 2);
        phase = REG8(0x00119DF0UL);
        REG8(0x00119DF0UL) = (u8)((phase >= 0x07) ? 0x00 : (phase + 1));
        REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0xF0);
        REG8(0xFFFFA5UL) =
            (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C79CUL + REG8(0x00119DF0UL)));
    }
}

/* H'209BC6. Motor 2 forward only. */
void motor_2_step_home(void)
{
    const u8 phase = REG8(0x00119DF0UL);

    REG8(0x00119DF0UL) = (u8)((phase >= 0x07) ? 0x00 : (phase + 1));
    REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0xF0);
    REG8(0xFFFFA5UL) =
        (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C7ACUL + REG8(0x00119DF0UL)));
}

/* H'209A40. Motor 3 -- the hook width -- has the whole of H'FFFFA4. */
void motor_3_step(void)
{
    u8 phase;

    if (REG8(0x00119DE8UL) & 0x01) {
        REG8(0x00119DF8UL) = (u8)(REG8(0x00119DF8UL) + 1);
        phase = REG8(0x00119DF6UL);
        phase = (u8)((phase == 0) ? 0x07 : (phase - 1));
        REG8(0x00119DF6UL) = phase;
        REG8(0xFFFFA4UL) = REG8(0x0023C8A6UL + phase);
    } else {
        REG8(0x00119DF8UL) = (u8)(REG8(0x00119DF8UL) - 1);
        phase = REG8(0x00119DF6UL);
        phase = (u8)((phase >= 0x07) ? 0x00 : (phase + 1));
        REG8(0x00119DF6UL) = phase;
        REG8(0xFFFFA4UL) = REG8(0x0023C89EUL + phase);
    }
}

/* H'209C0C. */
void motor_3_step_home(void)
{
    u8 phase = REG8(0x00119DF6UL);

    phase = (u8)((phase >= 0x07) ? 0x00 : (phase + 1));
    REG8(0x00119DF6UL) = phase;
    REG8(0xFFFFA4UL) = REG8(0x0023C8AEUL + phase);
}

/* H'209AC8. Motor 4 -- the hook position -- is four phases, not eight, and
 * its drive is the low six bits of the H'0C0000 latch. */
void motor_4_step(void)
{
    u8 phase, v;

    if (REG8(0x00119DE8UL) & 0x08) {
        REG8(0x00119DFDUL) = (u8)(REG8(0x00119DFDUL) + 1);
        phase = REG8(0x00119DFBUL);
        REG8(0x00119DFBUL) = (u8)((phase == 0) ? 0x03 : (phase - 1));
        v = (u8)(REG8(0xFFFD39UL) & 0xC0);
        v = (u8)(v | REG8(0x0023C912UL + REG8(0x00119DFBUL)));
    } else {
        REG8(0x00119DFDUL) = (u8)(REG8(0x00119DFDUL) - 1);
        phase = REG8(0x00119DFBUL);
        REG8(0x00119DFBUL) = (u8)((phase >= 0x03) ? 0x00 : (phase + 1));
        v = (u8)(REG8(0xFFFD39UL) & 0xC0);
        v = (u8)(v | REG8(0x0023C90EUL + REG8(0x00119DFBUL)));
    }
    REG8(0x0C0000UL) = v;
    REG8(0xFFFD39UL) = v;
}

/* H'209C44. */
void motor_4_step_home(void)
{
    const u8 phase = REG8(0x00119DFBUL);
    u8 v;

    REG8(0x00119DFBUL) = (u8)((phase >= 0x03) ? 0x00 : (phase + 1));
    v = (u8)(REG8(0xFFFD39UL) & 0xC0);
    v = (u8)(v | REG8(0x0023C916UL + REG8(0x00119DFBUL)));
    REG8(0x0C0000UL) = v;
    REG8(0xFFFD39UL) = v;
}

/* ---- ITU0: motors 1 and 2 ---------------------------------------------
 * H'209C94. One timer, two motors, taken in turn: while bit 7 of H'119DE7 is
 * clear the interrupt belongs to the needle-position motor, and once that
 * has reached its target the bit goes up and the same interrupt drives the
 * feed motor instead.
 *
 * Both run the same shape. A move is split in half -- H'119DED/H'119DEE for
 * one, H'119DF3/H'119DF4 for the other -- and the phase index walks up
 * through an acceleration table for the first half and back down through a
 * deceleration table for the second, so the motor ramps up and down inside
 * one move. A move shorter than the ramp sets a flag that holds the index
 * still. GRB0 at H'FFFF6A is the interval to the next step.
 *
 * Targets H'FC to H'FF are not positions but park commands: hold, coast,
 * and two fixed patterns.
 */
static u16 phase_word(u32 table, u8 phase)
{
    return REG16(table + (u32)(long)(short)(u16)((u16)phase << 1));
}

void isr_motors_12_body(void)
{
    u8 pos, tgt, d, n, v;

    REG8(0xFFFF67UL) &= (u8)~0x01;

    if (!(REG8(0x00119DE7UL) & 0x80)) {
        /* ---- the needle-position motor ---- */
        switch (REG8(0xFFFED2UL)) {
        case 0x01:
            pos = REG8(0x00119DECUL);
            tgt = REG8(0xFFFED3UL);
            if (pos == tgt) {
                REG8(0x00119DE7UL) |= 0x80;
                REG16(0xFFFF6AUL) = 0x2AF8;
            } else if (tgt == 0xFF) {
                REG8(0x00119DE7UL) |= 0x80;
                latch_a_on(0x20, 0x40);
                REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0x0F);
                REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C69EUL));
            } else if (tgt == 0xFE) {
                /* coast */
            } else if (tgt == 0xFD) {
                REG8(0x00119DE7UL) |= 0x80;
                latch_a_off(0x20, 0x40);
                REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0x0F);
                REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C69DUL));
            } else if (tgt == 0xFC) {
                REG8(0x00119DE7UL) |= 0x80;
                latch_a_off(0x20, 0x40);
                REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0x0F);
                REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C69CUL));
            } else {
                if (pos > tgt) {
                    REG8(0x00119DE7UL) &= (u8)~0x01;
                    REG8(0x00119DE9UL) = (u8)(REG8(0x00119DECUL) - tgt);
                } else {
                    REG8(0x00119DE7UL) |= 0x01;
                    REG8(0x00119DE9UL) = (u8)(tgt - REG8(0x00119DECUL));
                }

                d = REG8(0x00119DE9UL);
                if (d < 0x0E) {
                    REG8(0x00119DE7UL) |= 0x04;
                } else if (d <= 0x20) {
                    REG8(0x00119DEFUL) = 0x01;
                }

                d = REG8(0x00119DE9UL);
                if (d == 0x01)      REG8(0xFFFED2UL) = 0x03;
                else if (d == 0x02) REG8(0xFFFED2UL) = 0x02;
                else                REG8(0xFFFED2UL) = 0x02;

                d = REG8(0x00119DE9UL);
                REG8(0x00119DEDUL) = (u8)(d >> 1);
                REG8(0x00119DEEUL) = (u8)(REG8(0x00119DE9UL) - (u8)(d >> 1));
                REG8(0x00119DEBUL) = 0x01;
                motor_1_step();
                REG16(0xFFFF6AUL) = (u16)(REG16(0xFFFF68UL) + 0x0CF6);
                latch_a_off(0x20, 0x40);
            }
            break;

        case 0x02:
            REG16(0xFFFF6AUL) = phase_word(
                (REG8(0x00119DEFUL) == 0) ? 0x0023C6A0UL : 0x0023C720UL,
                REG8(0x00119DEBUL));
            motor_1_step();
            REG8(0x00119DEDUL) = (u8)(REG8(0x00119DEDUL) - 1);
            if (REG8(0x00119DEDUL) != 0) {
                if (!(REG8(0x00119DE7UL) & 0x04)) {
                    REG8(0x00119DEBUL) = (u8)(REG8(0x00119DEBUL) + 1);
                }
            } else {
                REG8(0xFFFED2UL) = 0x03;
            }
            break;

        case 0x03:
            REG8(0x00119DEEUL) = (u8)(REG8(0x00119DEEUL) - 1);
            if (REG8(0x00119DEEUL) != 0) {
                REG16(0xFFFF6AUL) = phase_word(
                    (REG8(0x00119DEFUL) == 0) ? 0x0023C6DEUL : 0x0023C75EUL,
                    REG8(0x00119DEBUL));
                motor_1_step();
                if (!(REG8(0x00119DE7UL) & 0x04)) {
                    REG8(0x00119DEBUL) = (u8)(REG8(0x00119DEBUL) - 1);
                }
            } else {
                REG16(0xFFFF6AUL) = REG16(0x0023C6E0UL);
                REG8(0xFFFED2UL) = 0x04;
            }
            break;

        case 0x04:
            REG16(0xFFFF6AUL) = REG16(0x0023C6DEUL);
            REG8(0x00119DEFUL) = 0x00;
            REG8(0x00119DE7UL) &= (u8)~0x04;
            latch_a_on(0x20, 0x40);
            REG8(0xFFFED2UL) = 0x01;
            break;

        case 0x05:
            /* H'209FBE. Three instructions and a call: V1 reaches
             * motor_a_init for the clearing rather than repeating it, and
             * motor_a_init puts H'FFFED2 at H'01, which this then takes to
             * nought. The port had the body inlined, and inlined without
             * motor_a_init's H'FFFED3 store. */
            REG16(0xFFFF6AUL) = 0x2AF8;
            motor_a_init();
            REG8(0xFFFED2UL) = 0x00;
            break;

        case 0x06:
            REG16(0xFFFF6AUL) = REG16(0x0023C6A0UL);
            if (REG8(0x00119DEDUL) < 0x0A) {
                REG8(0x00119DEDUL) = (u8)(REG8(0x00119DEDUL) + 1);
            } else {
                REG8(0x00119DEDUL) = 0x00;
                REG8(0xFFFED2UL) = 0x01;
                REG8(0x00119DEBUL) = 0x01;
            }
            break;

        case 0x00:
            /* Homing: eight phases at a time until the counter runs out. */
            latch_a_on(0x20, 0x40);
            if (REG8(0x00119DEDUL) < 0x07) {
                if (REG8(0x00119DEEUL) < 0x08) {
                    motor_1_step_home();
                    REG8(0x00119DEEUL) = (u8)(REG8(0x00119DEEUL) + 1);
                    REG8(0x00119DEBUL) = 0x00;
                } else {
                    REG8(0x00119DEBUL) = (u8)(REG8(0x00119DEBUL) + 1);
                    if (REG8(0x00119DEBUL) >= 0x08) {
                        REG8(0x00119DEEUL) = 0x00;
                        REG8(0x00119DEDUL) = (u8)(REG8(0x00119DEDUL) + 1);
                    }
                }
                REG16(0xFFFF6AUL) = REG16(0x0023C6A0UL);
            } else {
                REG8(0x00119DEEUL) = 0x00;
                REG8(0x00119DEDUL) = 0x00;
                REG8(0x00119DECUL) = 0x00;
                REG8(0xFFFED2UL) = 0x06;
                REG8(0x00119DEBUL) = 0x01;
            }
            break;

        default:
            REG8(0xFFFED2UL) = 0x01;
            break;
        }
        return;
    }

    /* ---- the feed motor ----
     * H'20A0CE goes straight to the first test: V2's H'20CF9E asks for more
     * than H'09 first and parks the state at H'01, which is what the
     * default arm below does anyway. V1 has no states H'08 or H'09 either,
     * so both of those fall to the default too. */
    switch (REG8(0xFFFED4UL)) {
    case 0x01:
        pos = REG8(0x00119DF2UL);
        tgt = REG8(0xFFFED5UL);
        if (pos == tgt) {
            REG8(0x00119DE7UL) &= (u8)~0x80;
            REG16(0xFFFF6AUL) = 0x2AF8;
        } else if (tgt == 0xFF) {
            REG8(0x00119DE7UL) &= (u8)~0x80;
            latch_a_off(0x08, 0x10);
            REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0xF0);
            REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C7B6UL));
        } else if (tgt == 0xFE) {
            /* coast */
        } else if (tgt == 0xFD) {
            REG8(0x00119DE7UL) &= (u8)~0x80;
            latch_a_off(0x08, 0x10);
            REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0xF0);
            REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C7B5UL));
        } else if (tgt == 0xFC) {
            REG8(0x00119DE7UL) &= (u8)~0x80;
            latch_a_off(0x08, 0x10);
            REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) & 0xF0);
            REG8(0xFFFFA5UL) = (u8)(REG8(0xFFFFA5UL) | REG8(0x0023C7B4UL));
        } else {
            /* An odd position is snapped onto an even one first: the low
             * nibble of where the motor *is*, not of where it is going. */
            n = (u8)(pos & 0x0F);
            if (n == 0x01 || n == 0x05 || n == 0x09 || n == 0x0D) {
                REG8(0x00119DF2UL) = (u8)(REG8(0x00119DF2UL) - 1);
            } else if (n == 0x03 || n == 0x07 || n == 0x0B || n == 0x0F) {
                REG8(0x00119DF2UL) = (u8)(REG8(0x00119DF2UL) + 1);
            }

            latch_a_off(0x08, 0x10);

            /* Half the distance, because the feed steps by two.
             *
             * Two bytes of the rebuild are dead here and cannot be
             * otherwise: gcc's signed divide adds one before the shift when
             * the numerator is negative, and both arms have already made
             * sure it is not, each subtracting the smaller from the larger.
             * The dead pair is the INC.W #1 immediately before the SHAR.W
             * -- named by instruction rather than address, because the
             * address moves with every build: it was given as H'20BA22
             * here and `coverage.dart --map` now puts it at H'20BA1E. */
            if (REG8(0x00119DF2UL) > tgt) {
                REG8(0x00119DE7UL) &= (u8)~0x08;
                REG8(0x00119DE9UL) =
                    (u8)((short)((short)(u16)REG8(0x00119DF2UL) -
                                 (short)(u16)tgt) / 2);
            } else {
                REG8(0x00119DE7UL) |= 0x08;
                REG8(0x00119DE9UL) =
                    (u8)((short)((short)(u16)tgt -
                                 (short)(u16)REG8(0x00119DF2UL)) / 2);
            }

            d = REG8(0x00119DE9UL);
            if (d < 0x1E) {
                REG8(0x00119DE7UL) |= 0x10;
            } else if (d <= 0x3C) {
                REG8(0x00119DF5UL) = 0x01;
            }

            if (REG8(0xFFFED5UL) & 0x01) {
                REG8(0x00119DE7UL) |= 0x20;
                if (REG8(0xFFFED5UL) & 0x02) {
                    if (REG8(0x00119DE7UL) & 0x08) {
                        REG8(0x00119DE9UL) = (u8)(REG8(0x00119DE9UL) + 1);
                    }
                } else {
                    if (!(REG8(0x00119DE7UL) & 0x08)) {
                        REG8(0x00119DE9UL) = (u8)(REG8(0x00119DE9UL) + 1);
                    }
                }
            } else {
                REG8(0x00119DE7UL) &= (u8)~0x20;
            }

            /* R5 is H'0002 from the divide, so this tests against 0 and
             * then against 2, and the last two arms are the same. */
            d = REG8(0x00119DE9UL);
            if (d == 0x00)      REG8(0xFFFED4UL) = 0x04;
            else if (d == 0x01) REG8(0xFFFED4UL) = 0x03;
            else if (d == 0x02) REG8(0xFFFED4UL) = 0x02;
            else                REG8(0xFFFED4UL) = 0x02;

            d = REG8(0x00119DE9UL);
            REG8(0x00119DF3UL) = (u8)(d >> 1);
            REG8(0x00119DF4UL) = (u8)(REG8(0x00119DE9UL) - (u8)(d >> 1));
            REG8(0x00119DF1UL) = 0x01;
            if (REG8(0x00119DE9UL) != 0) motor_2_step();
            REG16(0xFFFF6AUL) = (u16)(REG16(0xFFFF68UL) + 0x0CF6);
        }
        break;

    case 0x02:
        REG16(0xFFFF6AUL) = phase_word(
            (REG8(0x00119DF5UL) == 0) ? 0x0023C7B8UL : 0x0023C836UL,
            REG8(0x00119DF1UL));
        motor_2_step();
        REG8(0x00119DF3UL) = (u8)(REG8(0x00119DF3UL) - 1);
        if (REG8(0x00119DF3UL) != 0) {
            if (!(REG8(0x00119DE7UL) & 0x10)) {
                REG8(0x00119DF1UL) = (u8)(REG8(0x00119DF1UL) + 1);
            }
        } else {
            REG8(0xFFFED4UL) = 0x03;
        }
        break;

    case 0x03:
        REG16(0xFFFF6AUL) = phase_word(
            (REG8(0x00119DF5UL) == 0) ? 0x0023C7B8UL : 0x0023C836UL,
            REG8(0x00119DF1UL));
        REG8(0x00119DF4UL) = (u8)(REG8(0x00119DF4UL) - 1);
        if (REG8(0x00119DF4UL) != 0) {
            motor_2_step();
            if (!(REG8(0x00119DE7UL) & 0x10)) {
                REG8(0x00119DF1UL) = (u8)(REG8(0x00119DF1UL) - 1);
            }
        } else {
            /* H'20A456. V2 asks whether H'FFFED5 is over H'04 and goes to
             * state H'08 if it is, which is a two-step detour through
             * H'23C7BA and a flip of bit 3 of H'119DE7 before it reaches
             * H'04. V1 goes straight to H'04 and has neither state. */
            REG8(0xFFFED4UL) = 0x04;
        }
        break;

    case 0x04:
        REG16(0xFFFF6AUL) = 0x2AF8;
        v = REG8(0xFFFED5UL);
        if (!(v & 0x01)) {
            if (v & 0x02) latch_a_on(0x08, 0x10);
        } else {
            n = (u8)(v & 0x0F);
            if (n == 0x01 || n == 0x07) {
                v = (u8)(REG8(0xFFFFD3UL) | 0x01);
                REG8(0xFFFFD3UL) = v; REG8(0xFFFFA5UL) = v;
            } else if (n == 0x09 || n == 0x0F) {
                v = (u8)(REG8(0xFFFFD3UL) & ~0x01);
                REG8(0xFFFFD3UL) = v; REG8(0xFFFFA5UL) = v;
            } else if (n == 0x03 || n == 0x0D) {
                v = (u8)(REG8(0xFFFFD3UL) & ~0x04);
                REG8(0xFFFFD3UL) = v; REG8(0xFFFFA5UL) = v;
            } else if (n == 0x05 || n == 0x0B) {
                v = (u8)(REG8(0xFFFFD3UL) | 0x04);
                REG8(0xFFFFD3UL) = v; REG8(0xFFFFA5UL) = v;
            }

            n = (u8)(REG8(0xFFFED5UL) & 0x0F);
            if (n == 0x01 || n == 0x05 || n == 0x09 || n == 0x0D) {
                REG8(0x00119DF2UL) = (u8)(REG8(0x00119DF2UL) + 1);
            } else if (n == 0x03 || n == 0x07 || n == 0x0B || n == 0x0F) {
                REG8(0x00119DF2UL) = (u8)(REG8(0x00119DF2UL) - 1);
            }
            latch_a_on(0x08, 0x10);
        }
        REG8(0xFFFED4UL) = 0x01;
        REG8(0x00119DF1UL) = 0x01;
        REG8(0x00119DF5UL) = 0x00;
        REG8(0x00119DE7UL) &= (u8)~0x10;
        REG8(0x00119DE7UL) &= (u8)~0x20;
        break;

    case 0x05:
        /* H'20A576. Seven stores, and unlike the needle's arm this one does
         * the clearing itself rather than calling motor_b_init -- so there
         * is no port write and no latch here, which the port had. */
        REG16(0xFFFF6AUL) = 0x2AF8;
        REG8(0x00119DF4UL) = 0x00;
        REG8(0x00119DF3UL) = 0x00;
        REG8(0x00119DF2UL) = 0x00;
        REG8(0x00119DE7UL) = 0x00;
        REG8(0x00119DF0UL) = 0x00;
        REG8(0x00119DF1UL) = 0x00;
        REG8(0xFFFED4UL) = 0x00;
        break;

    case 0x06:
        REG16(0xFFFF6AUL) = REG16(0x0023C7B8UL);
        if (REG8(0x00119DF3UL) < 0x32) {
            REG8(0x00119DF3UL) = (u8)(REG8(0x00119DF3UL) + 1);
        } else {
            REG8(0x00119DF3UL) = 0x00;
            REG8(0x00119DF1UL) = 0x01;
            REG8(0xFFFED4UL) = 0x04;
        }
        break;

    case 0x00:
        if (REG8(0x00119DF3UL) < 0x0F) {
            if (REG8(0x00119DF4UL) < 0x08) {
                motor_2_step_home();
                REG8(0x00119DF4UL) = (u8)(REG8(0x00119DF4UL) + 1);
                REG8(0x00119DF1UL) = 0x00;
            } else {
                REG8(0x00119DF1UL) = (u8)(REG8(0x00119DF1UL) + 1);
                if (REG8(0x00119DF1UL) >= 0x08) {
                    REG8(0x00119DF4UL) = 0x00;
                    REG8(0x00119DF3UL) = (u8)(REG8(0x00119DF3UL) + 1);
                }
            }
            REG16(0xFFFF6AUL) = REG16(0x0023C7B8UL);
        } else {
            REG8(0x00119DF4UL) = 0x00;
            REG8(0x00119DF3UL) = 0x00;
            REG8(0x00119DF2UL) = 0x00;
            REG8(0x00119DF1UL) = 0x01;
            REG8(0xFFFED4UL) = 0x06;
        }
        break;

    default:
        REG8(0xFFFED4UL) = 0x01;
        break;
    }
}

/* ---- ITU1: motor 3, the hook width -------------------------------------
 * H'20A692, not V2's H'20D61E. The same shape as the two above, with one
 * motor to itself. Its drive is the whole of H'FFFFA4 and its enables are
 * bits 6 and 7 of the H'0C0000 latch. */
void isr_motor_3_body(void)
{
    u8 pos, tgt, d;

    REG8(0xFFFF71UL) &= (u8)~0x01;

    switch (REG8(0xFFFED6UL)) {
    case 0x01:
        pos = REG8(0x00119DF8UL);
        tgt = REG8(0xFFFED7UL);
        if (pos == tgt) {
            REG16(0xFFFF74UL) = 0x2AF8;
        } else if (tgt == 0xFF) {
            latch_b_on(0x40, 0x80);
            REG8(0xFFFFA4UL) = REG8(0x0023C8B8UL);
        } else if (tgt == 0xFE) {
            /* coast */
        } else if (tgt == 0xFD) {
            latch_b_off(0x40, 0x80);
            REG8(0xFFFFA4UL) = REG8(0x0023C8B7UL);
        } else if (tgt == 0xFC) {
            latch_b_off(0x40, 0x80);
            REG8(0xFFFFA4UL) = REG8(0x0023C8B6UL);
        } else {
            if (pos > tgt) {
                REG8(0x00119DE8UL) &= (u8)~0x01;
                REG8(0x00119DE9UL) = (u8)(REG8(0x00119DF8UL) - tgt);
            } else {
                REG8(0x00119DE8UL) |= 0x01;
                REG8(0x00119DE9UL) = (u8)(tgt - REG8(0x00119DF8UL));
            }

            if (REG8(0x00119DE9UL) < 0x14) REG8(0x00119DE8UL) |= 0x04;

            d = REG8(0x00119DE9UL);
            if (d == 0x01)      REG8(0xFFFED6UL) = 0x03;
            else if (d == 0x02) REG8(0xFFFED6UL) = 0x02;
            else                REG8(0xFFFED6UL) = 0x02;

            d = REG8(0x00119DE9UL);
            REG8(0x00119DF9UL) = (u8)(d >> 1);
            REG8(0x00119DFAUL) = (u8)(REG8(0x00119DE9UL) - (u8)(d >> 1));
            REG8(0x00119DF7UL) = 0x01;
            motor_3_step();
            REG16(0xFFFF74UL) = (u16)(REG16(0xFFFF72UL) + 0x0CF6);
            latch_b_off(0x40, 0x80);
        }
        break;

    case 0x02:
        REG16(0xFFFF74UL) = phase_word(0x0023C8BAUL, REG8(0x00119DF7UL));
        motor_3_step();
        REG8(0x00119DF9UL) = (u8)(REG8(0x00119DF9UL) - 1);
        if (REG8(0x00119DF9UL) != 0) {
            REG8(0x00119DF7UL) = (u8)(REG8(0x00119DF7UL) + 1);
        } else {
            REG8(0xFFFED6UL) = 0x03;
        }
        break;

    case 0x03:
        REG16(0xFFFF74UL) = phase_word(0x0023C8BAUL, REG8(0x00119DF7UL));
        REG8(0x00119DFAUL) = (u8)(REG8(0x00119DFAUL) - 1);
        if (REG8(0x00119DFAUL) != 0) {
            motor_3_step();
            REG8(0x00119DF7UL) = (u8)(REG8(0x00119DF7UL) - 1);
        } else {
            REG8(0xFFFED6UL) = 0x04;
        }
        break;

    case 0x04:
        REG16(0xFFFF74UL) = 0x2AF8;
        REG8(0x00119DE8UL) &= (u8)~0x04;
        latch_b_on(0x40, 0x80);
        REG8(0xFFFED6UL) = 0x01;
        break;

    case 0x05:
        /* H'20A8EE. Eight stores and no more: the port write and the latch
         * the port had here are V2's, the same difference as the feed
         * motor's own state H'05. */
        REG16(0xFFFF74UL) = 0x2AF8;
        REG8(0x00119DFAUL) = 0x00;
        REG8(0x00119DF9UL) = 0x00;
        REG8(0x00119DF8UL) = 0x00;
        REG8(0x00119DE8UL) = 0x00;
        REG8(0x00119DF6UL) = 0x00;
        REG8(0x00119DF7UL) = 0x00;
        REG8(0xFFFED6UL) = 0x00;
        break;

    case 0x06:
        REG16(0xFFFF74UL) = REG16(0x0023C8BAUL);
        if (REG8(0x00119DF9UL) < 0x0A) {
            REG8(0x00119DF9UL) = (u8)(REG8(0x00119DF9UL) + 1);
        } else {
            REG8(0x00119DF9UL) = 0x00;
            REG8(0xFFFED6UL) = 0x01;
            REG8(0x00119DF7UL) = 0x01;
        }
        break;

    case 0x00:
        latch_b_on(0x40, 0x80);
        if (REG8(0x00119DF9UL) < 0x08) {
            if (REG8(0x00119DFAUL) < 0x08) {
                motor_3_step_home();
                REG8(0x00119DFAUL) = (u8)(REG8(0x00119DFAUL) + 1);
                REG8(0x00119DF7UL) = 0x00;
            } else {
                REG8(0x00119DF7UL) = (u8)(REG8(0x00119DF7UL) + 1);
                if (REG8(0x00119DF7UL) >= 0x04) {
                    REG8(0x00119DFAUL) = 0x00;
                    REG8(0x00119DF9UL) = (u8)(REG8(0x00119DF9UL) + 1);
                }
            }
            REG16(0xFFFF74UL) = REG16(0x0023C8BAUL);
        } else {
            REG8(0x00119DFAUL) = 0x00;
            REG8(0x00119DF9UL) = 0x00;
            REG8(0x00119DF8UL) = 0x00;
            REG8(0xFFFED6UL) = 0x06;
            REG8(0x00119DF7UL) = 0x01;
        }
        break;

    default:
        REG8(0xFFFED6UL) = 0x01;
        break;
    }
}

/* ---- ITU2: motor 4, the hook position ----------------------------------
 * H'20AA22, not V2's H'20D9DE, which in V1 is in the middle of a JSR in
 * display_init. Four phases rather than eight, drive in the low six bits of
 * the H'0C0000 latch, and an idle interval of H'EA60 rather than H'2AF8.
 * The park patterns here are OR'd into the latch rather than replacing
 * it. */
void isr_motor_4_body(void)
{
    u8 pos, tgt, d, v;

    REG8(0xFFFF7BUL) &= (u8)~0x01;

    switch (REG8(0xFFFED0UL)) {
    case 0x01:
        pos = REG8(0x00119DFDUL);
        tgt = REG8(0xFFFED1UL);
        if (pos == tgt) {
            REG16(0xFFFF7EUL) = 0xEA60;
        } else if (tgt == 0xFF || tgt == 0xFD || tgt == 0xFC) {
            const u32 park = (tgt == 0xFF) ? 0x0023C91CUL
                           : (tgt == 0xFD) ? 0x0023C91BUL : 0x0023C91AUL;
            v = (u8)(REG8(0xFFFD39UL) | REG8(park));
            REG8(0x0C0000UL) = v;
            REG8(0xFFFD39UL) = v;
        } else if (tgt == 0xFE) {
            /* coast */
        } else {
            if (pos > tgt) {
                REG8(0x00119DE8UL) &= (u8)~0x08;
                REG8(0x00119DE9UL) = (u8)(REG8(0x00119DFDUL) - tgt);
            } else {
                REG8(0x00119DE8UL) |= 0x08;
                REG8(0x00119DE9UL) = (u8)(tgt - REG8(0x00119DFDUL));
            }

            if (REG8(0x00119DE9UL) < 0x14) REG8(0x00119DE8UL) |= 0x20;

            d = REG8(0x00119DE9UL);
            if (d == 0x01)      REG8(0xFFFED0UL) = 0x04;
            else if (d == 0x02) REG8(0xFFFED0UL) = 0x03;
            else                REG8(0xFFFED0UL) = 0x02;

            d = REG8(0x00119DE9UL);
            REG8(0x00119DFEUL) = (u8)(d >> 1);
            REG8(0x00119DFFUL) = (u8)(REG8(0x00119DE9UL) - (u8)(d >> 1));
            REG8(0x00119DFCUL) = 0x01;
            motor_4_step();
            REG16(0xFFFF7EUL) =
                (u16)(REG16(0xFFFF7CUL) + REG16(0x0023C91EUL));
        }
        break;

    case 0x02:
        REG16(0xFFFF7EUL) = phase_word(0x0023C91EUL, REG8(0x00119DFCUL));
        motor_4_step();
        REG8(0x00119DFEUL) = (u8)(REG8(0x00119DFEUL) - 1);
        if (REG8(0x00119DFEUL) != 0) {
            REG8(0x00119DFCUL) = (u8)(REG8(0x00119DFCUL) + 1);
        } else {
            REG8(0xFFFED0UL) = 0x03;
        }
        break;

    case 0x03:
        REG16(0xFFFF7EUL) = phase_word(0x0023C91EUL, REG8(0x00119DFCUL));
        REG8(0x00119DFFUL) = (u8)(REG8(0x00119DFFUL) - 1);
        if (REG8(0x00119DFFUL) != 0) {
            motor_4_step();
            REG8(0x00119DFCUL) = (u8)(REG8(0x00119DFCUL) - 1);
        } else {
            REG8(0xFFFED0UL) = 0x04;
        }
        break;

    case 0x04:
        REG16(0xFFFF7EUL) = 0xEA60;
        REG8(0x00119DE8UL) &= (u8)~0x20;
        latch_b_on(0x10, 0x20);
        REG8(0xFFFED0UL) = 0x01;
        break;

    case 0x05:
        /* H'20AC48. Eight stores, like the other three: no latch work. */
        REG16(0xFFFF7EUL) = 0xEA60;
        REG8(0x00119DFFUL) = 0x00;
        REG8(0x00119DFEUL) = 0x00;
        REG8(0x00119DFDUL) = 0x00;
        REG8(0x00119DE8UL) = 0x00;
        REG8(0x00119DFBUL) = 0x00;
        REG8(0x00119DFCUL) = 0x00;
        REG8(0xFFFED0UL) = 0x00;
        break;

    case 0x06:
        REG16(0xFFFF7EUL) = REG16(0x0023C91EUL);
        if (REG8(0x00119DFEUL) < 0x0A) {
            REG8(0x00119DFEUL) = (u8)(REG8(0x00119DFEUL) + 1);
        } else {
            REG8(0x00119DFEUL) = 0x00;
            REG8(0xFFFED0UL) = 0x01;
            REG8(0x00119DFCUL) = 0x01;
        }
        break;

    case 0x00:
        if (REG8(0x00119DFEUL) < 0x0E) {
            if (REG8(0x00119DFFUL) < 0x04) {
                motor_4_step_home();
                REG8(0x00119DFFUL) = (u8)(REG8(0x00119DFFUL) + 1);
                REG8(0x00119DFCUL) = 0x00;
            } else {
                REG8(0x00119DFCUL) = (u8)(REG8(0x00119DFCUL) + 1);
                if (REG8(0x00119DFCUL) >= 0x08) {
                    REG8(0x00119DFFUL) = 0x00;
                    REG8(0x00119DFEUL) = (u8)(REG8(0x00119DFEUL) + 1);
                }
            }
            REG16(0xFFFF7EUL) = REG16(0x0023C91EUL);
        } else {
            REG8(0x00119DFFUL) = 0x00;
            REG8(0x00119DFEUL) = 0x00;
            REG8(0x00119DFDUL) = 0x00;
            REG8(0xFFFED0UL) = 0x06;
            REG8(0x00119DFCUL) = 0x01;
        }
        break;

    default:
        REG8(0xFFFED0UL) = 0x01;
        break;
    }
}

/* ---- ITU3: the sewing speed -------------------------------------------
 * The main motor's tacho drives ITU3's input capture. H'20AE4C is the
 * overflow, counting how many whole counter periods have passed, and
 * H'20AE7E is the capture, which turns the two together into the speed at
 * H'FFFECE.
 *
 * The number is H'27B0F0 divided by (overflows << 8) + the top byte of the
 * capture -- so 2,600,176 over the time between two tacho edges. An overflow
 * with no capture behind it leaves bit 4 of H'119E04 up, and the capture
 * that follows skips the division and reports nothing rather than dividing
 * by whatever is there.
 */
void isr_tacho_overflow_body(void)
{
    REG8(0xFFFF85UL) &= (u8)~0x04;

    REG8(0x00119E01UL) = (u8)(REG8(0x00119E01UL) + 1);
    if (REG8(0x00119E01UL) == 0) {
        REG8(0x00119E04UL) |= 0x10;
        REG16(0xFFFECEUL) = 0x0000;
    }
}

void isr_tacho_capture_body(void)
{
    REG8(0xFFFF85UL) &= (u8)~0x01;

    if (!(REG8(0x00119E04UL) & 0x10)) {
        const u16 ticks = (u16)(((u16)REG8(0x00119E01UL) << 8) +
                                (u16)(u8)(REG16(0xFFFF88UL) >> 8));

        REG16(0xFFFECEUL) = ticks;
        REG16(0xFFFECEUL) = (u16)(0x0027B0F0L / (long)(u32)ticks);
    } else {
        REG8(0x00119E04UL) &= (u8)~0x10;
    }

    REG8(0x00119E01UL) = 0x00;
}

/* H'20B4CA. ITU4's compare A: one pin raised and nothing else. */
void isr_itu4_a_body(void)
{
    REG8(0xFFFF95UL) &= (u8)~0x01;
    REG8(0xFFFFD6UL) |= 0x08;
}

/* ---- the five motor demands ------------------------------------------
 * H'115CA0 to H'115CA4 are where the rest of the application leaves what it
 * wants the steppers to do; H'119DD5 to H'119DD8 are what was last sent, and
 * only a change is written through to H'FFFED1/3/5/7. Each has a ceiling,
 * and the first time round each takes the motor out of its parked state.
 */
/* H'207C4C. ADDRESS IS RIGHT, and the H'207C6A below is a citation rather
 * than a claim: H'207C4C is the entry -- PUSH.W R5, PUSH.L ER6, then the
 * BTST #0 of H'110D04 that is this routine's first line -- and H'207C6A is
 * the BRA H'207C9A inside the waking arm. tools/claimedaddr.py reads the
 * first code address out of the block and so had H'207C6A, 30 bytes in.
 *
 * Three things the port had wrong in all five of these. The waking arm
 * RETURNS -- H'207C6A, H'207CCA, H'207D6C and H'207DCE all branch to the
 * epilogue -- where V2 falls through to the clamp; none of them clears the
 * "last sent" byte, which V2 does; and three of the five give up outright on
 * bit 0 of H'FFFEC4, which V2 does not read at all. */
void needle_demand_apply(void)
{
    if (!(REG8(0x00110D04UL) & 0x01)) {
        motor_1_wait_ready();
        REG8(0x00110D04UL) |= 0x01;
        return;
    }
    if (REG8(0x00115CA0UL) > 0x34) REG8(0x00115CA0UL) = 0x34;
    if (REG8(0x00119DD5UL) != REG8(0x00115CA0UL)) {
        REG8(0x00119DD5UL) = REG8(0x00115CA0UL);
        REG8(0xFFFED3UL) = REG8(0x00115CA0UL);
    }
}

void feed_demand_apply(void)
{
    if (REG8(0xFFFEC4UL) & 0x01) return;

    if (!(REG8(0x00110D04UL) & 0x02)) {
        motor_2_wait_ready();
        REG8(0x00110D04UL) |= 0x02;
        return;
    }
    if (REG8(0x00115CA1UL) > 0xDA) REG8(0x00115CA1UL) = 0xDA;
    if (REG8(0x00119DD6UL) != REG8(0x00115CA1UL)) {
        REG8(0x00119DD6UL) = REG8(0x00115CA1UL);
        REG8(0xFFFED5UL) = REG8(0x00115CA1UL);
    }
}

/* H'207D02. The hook width from the copy at H'119DD4 rather than from
 * H'115CA2 -- H'207D44 is what puts one into the other. */
void hook_width_apply(void)
{
    if (REG8(0xFFFEC4UL) & 0x01) return;

    if (REG8(0x00119DD4UL) > 0x31) REG8(0x00119DD4UL) = 0x31;
    if (REG8(0x00119DD7UL) != REG8(0x00119DD4UL)) {
        REG8(0x00119DD7UL) = REG8(0x00119DD4UL);
        REG8(0xFFFED7UL) = REG8(0x00119DD4UL);
    }
}

void hook_pos_apply(void)
{
    if (REG8(0xFFFEC4UL) & 0x01) return;

    if (!(REG8(0x00110D04UL) & 0x20)) {
        motor_3_wait_ready();
        REG8(0x00110D04UL) |= 0x20;
        return;
    }
    if (REG8(0x00115CA3UL) > 0x31) REG8(0x00115CA3UL) = 0x31;
    if (REG8(0x00119DD7UL) != REG8(0x00115CA3UL)) {
        REG8(0x00119DD7UL) = REG8(0x00115CA3UL);
        REG8(0xFFFED7UL) = REG8(0x00115CA3UL);
    }
    REG8(0x00119DD4UL) = REG8(0x00115CA2UL);
}

void thread_demand_apply(void)
{
    if (!(REG8(0x00110D0BUL) & 0x02)) {
        motor_4_wait_ready();
        REG8(0x00110D0BUL) |= 0x02;
        return;
    }
    /* H'207DD6 is H'28; V2's H'20AB8A is H'29. */
    if (REG8(0x00115CA4UL) > 0x28) REG8(0x00115CA4UL) = 0x28;
    if (REG8(0x00119DD8UL) != REG8(0x00115CA4UL)) {
        REG8(0x00119DD8UL) = REG8(0x00115CA4UL);
        REG8(0xFFFED1UL) = REG8(0x00115CA4UL);
    }
}

/* ---- the sewing phase -------------------------------------------------
 * H'FFFEC0 is where the machine is in the stitch, read off the three
 * position sensors, and H'119DDF remembers which of the four motors have
 * already been let go for this phase so that none is moved twice.
 *
 * H'207E06 is what runs when a phase has lasted H'C8 ticks without the
 * sensors changing -- the machine has stopped somewhere -- and H'207F74 is
 * what runs on the phases that mean it is turning.
 */
void sew_phase_settle(void)
{
    REG8(0x00119DDFUL) &= (u8)~0x01;
    REG8(0x00119DDFUL) &= (u8)~0x02;

    switch (REG8(0xFFFEC0UL)) {
    case 0x00:
    case 0x01:
    case 0x02:
        REG8(0x00119DDFUL) &= (u8)~0x04;
        if (!(REG8(0x00119DDFUL) & 0x08)) {
            REG8(0x00119DDFUL) |= 0x08;
            hook_pos_apply();
        }
        feed_demand_apply();
        thread_demand_apply();
        break;

    case 0x03:
    case 0x05:
        REG8(0x00119DDFUL) &= (u8)~0x04;
        REG8(0x00119DDFUL) &= (u8)~0x08;
        thread_demand_apply();
        break;

    case 0x04:
    case 0x06:
        REG8(0x00119DDFUL) &= (u8)~0x08;
        if (!(REG8(0x00119DDFUL) & 0x04)) {
            REG8(0x00119DDFUL) |= 0x04;
            hook_width_apply();
        }
        needle_demand_apply();
        thread_demand_apply();
        break;

    case 0x07:
        REG8(0x00119DDFUL) &= (u8)~0x04;
        needle_demand_apply();
        thread_demand_apply();
        break;

    default:
        break;
    }
}

void sew_phase_step(void)
{
    switch (REG8(0xFFFEC0UL)) {
    case 0x00:
        REG8(0x00119DDFUL) &= (u8)~0x04;
        REG8(0x00119DDFUL) &= (u8)~0x01;
        thread_demand_apply();
        if (!(REG8(0x00119DDFUL) & 0x02)) {
            REG8(0x00119DDFUL) |= 0x02;
            feed_demand_apply();
        }
        if (!(REG8(0x00119DDFUL) & 0x08)) {
            REG8(0x00119DDFUL) |= 0x08;
            hook_pos_apply();
        }
        /* Phase zero calls the thread motor a second time; phases 1 and 2,
         * which are otherwise the same code, do not. */
        thread_demand_apply();
        break;

    case 0x01:
    case 0x02:
        REG8(0x00119DDFUL) &= (u8)~0x04;
        REG8(0x00119DDFUL) &= (u8)~0x01;
        thread_demand_apply();
        if (!(REG8(0x00119DDFUL) & 0x02)) {
            REG8(0x00119DDFUL) |= 0x02;
            feed_demand_apply();
        }
        if (!(REG8(0x00119DDFUL) & 0x08)) {
            REG8(0x00119DDFUL) |= 0x08;
            hook_pos_apply();
        }
        break;

    case 0x03:
    case 0x05:
        REG8(0x00119DDFUL) &= (u8)~0x01;
        REG8(0x00119DDFUL) &= (u8)~0x02;
        REG8(0x00119DDFUL) &= (u8)~0x04;
        REG8(0x00119DDFUL) &= (u8)~0x08;
        thread_demand_apply();
        break;

    case 0x04:
    case 0x06:
        REG8(0x00119DDFUL) &= (u8)~0x08;
        REG8(0x00119DDFUL) &= (u8)~0x02;
        thread_demand_apply();
        if (!(REG8(0x00119DDFUL) & 0x01)) {
            REG8(0x00119DDFUL) |= 0x01;
            needle_demand_apply();
        }
        if (!(REG8(0x00119DDFUL) & 0x04)) {
            REG8(0x00119DDFUL) |= 0x04;
            hook_width_apply();
        }
        break;

    case 0x07:
        REG8(0x00119DDFUL) &= (u8)~0x04;
        REG8(0x00119DDFUL) &= (u8)~0x08;
        REG8(0x00119DDFUL) &= (u8)~0x02;
        thread_demand_apply();
        if (!(REG8(0x00119DDFUL) & 0x01)) {
            REG8(0x00119DDFUL) |= 0x01;
            needle_demand_apply();
        }
        break;

    default:
        break;
    }
}

/* H'208172. Whichever of the two runs, and how often. Modes 0, 4 and 5 are
 * the stopped ones and get the H'C8-tick settle; 1, 2, 3 and 6 are turning
 * and get a step every tick. */
void sew_phase_tick(void)
{
    const u8 mode = REG8(0xFFFEC6UL);

    if (REG8(0xFFFEF7UL) & 0x80) return;

    if (mode == 0x00 || (mode >= 0x04 && mode <= 0x05)) {
        const u8 n = (u8)(REG8(0x00119DD9UL) + 1);

        REG8(0x00119DD9UL) = n;
        if (n >= 0xC8) {
            sew_phase_settle();
            REG8(0x00119DD9UL) = 0x00;
        }
        return;
    }

    if (mode < 0x01) return;
    if (mode < 0x04 || mode == 0x06) {
        REG8(0x00119DD9UL) = 0x00;
        sew_phase_step();
    }
}

/* H'2081D0. The counters. H'110D0E, H'110D28, H'110D2A, H'110D24 count up;
 * H'110D26 counts up by two; H'110D2E counts down, which is what the hall
 * trim and the module wait on; and the key hold-off runs out here. */
void ms_counters_tick(void)
{
    REG16(0x00110D0EUL) = (u16)(REG16(0x00110D0EUL) + 1);
    REG16(0x00110D28UL) = (u16)(REG16(0x00110D28UL) + 1);
    REG16(0x00110D2AUL) = (u16)(REG16(0x00110D2AUL) + 1);
    REG16(0x00110D2CUL) = (u16)(REG16(0x00110D2CUL) + 1);
    REG16(0x00110D24UL) = (u16)(REG16(0x00110D24UL) + 1);
    REG16(0x00110D26UL) = (u16)(REG16(0x00110D26UL) + 1);   /* V2: +2 */
    REG16(0x00110D2EUL) = (u16)(REG16(0x00110D2EUL) - 1);

    if (REG8(0x00119DB6UL) != 0) {
        REG8(0x00119DB6UL) = (u8)(REG8(0x00119DB6UL) - 1);
    }
}

/* H'2077B4. The main motor's chopper. H'119DDA counts to H'119DDB and the
 * enable bit follows, so the ratio of the two is the duty; past H'32 the
 * count restarts and the on-time is reloaded from H'119DC5. The latch is
 * shared with the stepper enables, which is why the mask goes up around it.
 */
void motor_pwm_tick(void)
{
    const u8 n = (u8)(REG8(0x00119DDAUL) + 1);

    REG8(0x00119DDAUL) = n;
    if (n <= REG8(0x00119DDBUL)) {
        interrupts_off();
        latch_a_bit(0x80, 1);
        interrupts_on();
    } else {
        interrupts_off();
        latch_a_bit(0x80, 0);
        interrupts_on();
        if (REG8(0x00119DDAUL) > 0x32) {
            REG8(0x00119DDAUL) = 0x00;
            REG8(0x00119DDBUL) = REG8(0x00119DC5UL);
        }
    }
}

/* H'20782E and H'2078BC. The two knobs. Each is a quadrature pair on port C
 * -- bits 2 and 3 for one, 4 and 5 for the other -- and each turn moves the
 * count by one. Wrapping below zero reads as H'FE or above and is clamped
 * back to nothing; the ceiling comes in as an argument. */
static u8 knob_track(u8 count, u8 limit, u32 state, u8 shift)
{
    const u8 now  = (u8)((REG8(0xFFFFD7UL) >> shift) & 0x03);
    const u8 was  = REG8(state);
    u8 v = count;

    if (was != now) {
        switch (was) {
        case 0x00:
            if (now == 0x01) v++;
            if (now == 0x02) v--;
            break;
        case 0x01:
            if (now == 0x03) v++;
            if (now == 0x00) v--;
            break;
        case 0x03:
            if (now == 0x02) v++;
            if (now == 0x01) v--;
            break;
        case 0x02:
            if (now == 0x00) v++;
            if (now == 0x03) v--;
            break;
        default:
            break;
        }
    }

    if (v >= 0xFE)  v = 0x00;
    if (v >= limit) v = limit;

    REG8(state) = now;
    return v;
}

u8 knob_a_track(u8 count, u16 limit)
{
    return knob_track(count, (u8)limit, 0x00119DDCUL, 2);
}

u8 knob_b_track(u8 count, u16 limit)
{
    return knob_track(count, (u8)limit, 0x00119DDDUL, 4);
}

/* H'20794E. The handwheel. Two sensors -- bit 1 of port C's input register
 * and bit 4 of the H'080000 latch -- read as a two-bit code, and every
 * change moves the position by one. A jump of two, where a step was missed,
 * is taken in whichever direction the wheel was last going: H'119DDF bit 7
 * is that memory. A change on either sensor also raises a bit in H'110D0C,
 * which is what the foot-lift calibration watches.
 *
 * A BYTE in and a byte out, and the position lives in the byte at
 * H'FFFEF2: H'207956 takes R6L into R5H and works on R5H with INC.B and
 * ADD.B, and every call site reads and writes H'FFFEF2 with MOV.B. V2
 * keeps the position in a word (R4, INC.W) at H'119EF2, and the C had
 * V2's width and a sixteen-bit H'FFFF00. */
u8 handwheel_track(u8 position)
{
    u8 now = 0;
    const u8 was = REG8(0x00119DDEUL);
    u8 p = position;

    if (REG8(0xFFFFD6UL) & 0x02) now |= 0x01; else now &= (u8)~0x01;
    if (REG8(0x080000UL) & 0x10) now |= 0x02; else now &= (u8)~0x02;

    if ((was & 0x01) != (now & 0x01)) REG8(0x00110D0CUL) |= 0x02;
    if ((was & 0x02) != (now & 0x02)) REG8(0x00110D0CUL) |= 0x01;

    if (was != now) {
        u8 fwd = 0, back = 0, jump = 0;

        switch (was) {
        case 0x00: fwd = 0x01; back = 0x02; jump = 0x03; break;
        case 0x01: fwd = 0x03; back = 0x00; jump = 0x02; break;
        case 0x03: fwd = 0x02; back = 0x01; jump = 0x00; break;
        case 0x02: fwd = 0x00; back = 0x03; jump = 0x01; break;
        default:   break;
        }

        if (was <= 0x03) {
            if (now == fwd) {
                p = (u8)(p + 1);
                REG8(0x00119DDFUL) |= 0x80;
            } else if (now == back) {
                p = (u8)(p - 1);
                REG8(0x00119DDFUL) &= (u8)~0x80;
            } else if (now == jump) {
                if (REG8(0x00119DDFUL) & 0x80) p = (u8)(p + 2);
                else                           p = (u8)(p - 2);
            }
        }
    }

    REG8(0x00119DDEUL) = now;
    return p;
}

/* H'207B2C. The beeper, a millisecond at a time. H'1158EE counts the period
 * down and H'1158F2 is how much of it is silence, so the pin follows the
 * two; when the period runs out and there are repeats left, it is reloaded
 * from on-time plus off-time. */
void beep_tick(void)
{
    u16 left = REG16(0x001158EEUL);

    if (left != 0) {
        const u16 off = REG16(0x001158F2UL);

        left = (u16)(left - 1);
        REG16(0x001158EEUL) = left;
        if (left >= off) {
            REG8(0xFFFEC1UL) |=        0x80;
            REG8(0xFFFFC7UL) |=        0x10;
        } else {
            REG8(0xFFFEC1UL) &= (u8)~0x80;
            REG8(0xFFFFC7UL) &= (u8)~0x10;
        }
    } else if (REG8(0x001158F4UL) > 0x01) {
        REG8(0x001158F4UL) = (u8)(REG8(0x001158F4UL) - 1);
        REG16(0x001158EEUL) = (u16)(REG16(0x001158F0UL) + REG16(0x001158F2UL));
    }
}

/* H'207B9E. Where the needle is, off three sensors: bit 0 of port C's input
 * register and bits 1 and 2 of the H'080000 latch, packed into H'FFFEC0.
 * That is the whole routine. */
void sew_position_sense(void)
{
    u8 code = 0;

    if (REG8(0xFFFFD6UL) & 0x01) code |= 0x04;
    if (REG8(0x080000UL) & 0x02) code |= 0x02;
    if (REG8(0x080000UL) & 0x04) code |= 0x01;

    /* H'207BC2. The code and nothing else: V2 counts the ticks spent in
     * each phase while bit 7 of its H'114D7E is up and leaves the count at
     * the moment phase 5 arrives from phase 1 in H'114D90. V1's routine is
     * thirteen instructions and has no such block. */
    REG8(0xFFFEC0UL) = code;
}

/* ---- ITU4: the millisecond, in three slices ---------------------------
 * H'20B430. When bit 2 of H'110D0B is up the machine is in the foot-lift
 * calibration and the work is split across three interrupts at H'0E67 apiece
 * rather than done in one at H'2B34; H'119E05 says which slice is next.
 * H'119E02 counts the whole ones.
 */
void tick_slice_1(void)
{
    REG8(0xFFFEF2UL) = handwheel_track(REG8(0xFFFEF2UL));
    sew_position_sense();
    ms_counters_tick();
    motor_pwm_tick();
}

void tick_slice_2(void)
{
    REG8(0xFFFEF2UL) = handwheel_track(REG8(0xFFFEF2UL));
    beep_tick();

    if (mode_code() == 0x000A) {
        REG8(0x0011A6B9UL) = knob_a_track(REG8(0x0011A6B9UL), 0x00FF);
    } else if (!(REG8(0x00110D0DUL) & 0x40)) {
        REG8(0x00119DB3UL) = knob_a_track(REG8(0x00119DB3UL), 0x00C8);
    }
}

void tick_slice_3(void)
{
    REG8(0xFFFEF2UL) = handwheel_track(REG8(0xFFFEF2UL));
    sew_phase_tick();

    if (mode_code() != 0x000A && !(REG8(0x00110D0DUL) & 0x80)) {
        REG8(0x00119DB4UL) = knob_b_track(REG8(0x00119DB4UL), 0x00C8);
    }
}

/* H'20830A. All of it in one go, which is what happens when the calibration
 * is not running. The knobs and the handwheel are skipped while bit 0 of
 * H'FFFEC4 says service mode or bit 7 of H'FFFEF7 says the sewing side is
 * held off. */
void tick_all(void)
{
    sew_position_sense();
    ms_counters_tick();
    motor_pwm_tick();
    beep_tick();
    sew_phase_tick();

    /* H'208320. THREE things stop the knobs and the handwheel, not two:
     * bit 6 of H'110D0D is asked here, once, where V2 asks it and bit 7
     * separately at each knob. So V1 either does both knobs or neither.
     * And the H'0A arm falls through to the handwheel rather than
     * returning. */
    if (REG8(0xFFFEC4UL) & 0x01) return;
    if (REG8(0x00110D0DUL) & 0x40) return;
    if (REG8(0xFFFEF7UL) & 0x80) return;

    if (mode_code() == 0x000A) {
        REG8(0x0011A6B9UL) = knob_a_track(REG8(0x0011A6B9UL), 0x00FF);
    } else {
        REG8(0x00119DB3UL) = knob_a_track(REG8(0x00119DB3UL), 0x00C8);
        REG8(0x00119DB4UL) = knob_b_track(REG8(0x00119DB4UL), 0x00C8);
    }

    if (REG8(0x00110D0BUL) & 0x04) {
        REG8(0xFFFEF2UL) = handwheel_track(REG8(0xFFFEF2UL));
    }
}

void isr_millisecond_body(void)
{
    REG8(0xFFFF95UL) &= (u8)~0x02;

    if (REG8(0x00110D0BUL) & 0x04) {
        const u8 slice = (u8)(REG8(0x00119E05UL) + 1);

        REG16(0xFFFF9AUL) = 0x0E67;
        REG8(0x00119E05UL) = slice;

        if (slice == 0x01) {
            tick_slice_1();
        } else if (slice == 0x02) {
            tick_slice_2();
        } else if (slice == 0x03) {
            REG8(0xFFFFD7UL) &= (u8)~0x80;
            REG8(0xFFFFD6UL) &= (u8)~0x08;
            REG16(0x00119E02UL) = (u16)(REG16(0x00119E02UL) + 1);
            tick_slice_3();
            REG8(0xFFFFD7UL) |= 0x80;
            REG8(0x00119E05UL) = 0x00;
        }
    } else {
        REG16(0xFFFF9AUL) = 0x2B34;
        REG8(0xFFFFD7UL) &= (u8)~0x80;
        REG8(0xFFFFD6UL) &= (u8)~0x08;
        /* ANDC #H'3F: both mask bits down, not just the one. */
        __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
        REG16(0x00119E02UL) = (u16)(REG16(0x00119E02UL) + 1);
        tick_all();
        REG8(0xFFFFD7UL) |= 0x80;
    }
}

/* ---- the vector entries -----------------------------------------------
 * Each is the interrupt-handler wrapper for the body above it. The bodies
 * are ordinary functions so that the comparison harness can call them; the
 * originals are entered and left the same way, so a case can also be put on
 * the vector address itself.
 */
void isr_24(void) __attribute__((interrupt_handler));
void isr_24(void) { isr_motors_12_body(); }

void isr_28(void) __attribute__((interrupt_handler));
void isr_28(void) { isr_motor_3_body(); }

void isr_32(void) __attribute__((interrupt_handler));
void isr_32(void) { isr_motor_4_body(); }

void isr_36(void) __attribute__((interrupt_handler));
void isr_36(void) { isr_tacho_capture_body(); }

void isr_38(void) __attribute__((interrupt_handler));
/* NOT ENTERED BY ANY CASE, and no case can enter it. The harness turns
 * interrupts off before a routine runs -- the two images are never at the
 * same point in the boot, so one would have its timers going while the
 * other did not -- so no handler is ever taken. The body this hands to is
 * compared directly instead, which is what the _body split is for.
 * The three SCI handlers in app_panel.c carry the same note. */
void isr_38(void) { isr_tacho_overflow_body(); }

void isr_40(void) __attribute__((interrupt_handler));
void isr_40(void) { isr_itu4_a_body(); }

void isr_41(void) __attribute__((interrupt_handler));
void isr_41(void) { isr_millisecond_body(); }
