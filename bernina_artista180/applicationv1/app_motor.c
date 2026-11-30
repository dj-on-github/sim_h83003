/* The artista 180 application, rebuilt in C: the ports, the timers, the
 * motors, the foot control and the panel keys.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* ---- the timers and the stepper motors ----------------------------------
 * H'20DD52, thirteen calls in a row and no depth below them. Three of the
 * five ITU channels, the four stepper motors, and the pins and latches that
 * hold their drivers awake.
 *
 * Each motor has a phase table in the code region and a small block of
 * state in RAM at H'11A83x. Three of them drive their phases through the
 * timing pattern controller, which shifts a byte from NDRA or NDRB onto the
 * port pins on a timer compare match rather than under the program's foot;
 * the fourth has its phases wired to one of the external latches instead
 * and is stepped by writing that latch.
 */

/* H'2094B6, H'2094E2, H'20950E. ITU channels 0, 1 and 2: neither
 * synchronised nor in PWM, counting at the system clock and cleared by a
 * compare match on GRA. GRA is H'2AF8 on the first two, which at this
 * machine's clock is a tick a millisecond, and H'044C on the third, which
 * is about a tenth of that. GRB is parked at H'FFFF so it never matches. */
void itu0_init(void)
{
    TSNC &= (u8)~0x01;
    TMDR &= (u8)~0x01;
    TCR0  = 0x20;
    TIOR0 = 0x00;
    TCNT0 = 0x0000;
    GRB0  = 0xFFFF;
    GRA0  = 0x2AF8;
}

void itu1_init(void)
{
    TSNC &= (u8)~0x02;
    TMDR &= (u8)~0x02;
    TCR1  = 0x20;
    TIOR1 = 0x00;
    TCNT1 = 0x0000;
    GRB1  = 0xFFFF;
    GRA1  = 0x2AF8;
}

void itu2_init(void)
{
    TSNC &= (u8)~0x04;
    TMDR &= (u8)~0x04;
    TCR2  = 0x20;
    TIOR2 = 0x00;
    TCNT2 = 0x0000;
    GRB2  = 0xFFFF;
    GRA2  = 0x044C;
}

/* H'20953A. Port A whole and the top half of port B become outputs and go
 * high, and the pattern controller is told which of those pins it owns:
 * all eight of port A, the top four of port B. */
void tpc_ports_init(void)
{
    u8 v;

    PADDR = 0xFF;
    PADDR_SHADOW = 0xFF;

    v = (u8)(PBDDR_SHADOW | 0xF0);
    PBDDR = v;
    PBDDR_SHADOW = v;

    PADR = 0xFF;
    PBDR = (u8)(PBDR | 0xF0);

    NDERA = 0xFF;
    NDERB = 0xF0;
    TPCR  = 0x40;
    TPMR  = 0xF0;
}

/* H'2095D2. Motor A: phases on the top half of port A, enable on bits 5
 * and 6 of the latch at H'0A0000. */
void motor_a_init(void)
{
    REG8(0xFFFED3UL) = 0;
    REG8(0x00119DEEUL) = 0;
    REG8(0x00119DEDUL) = 0;
    REG8(0x00119DECUL) = 0;
    REG8(0x00119DE7UL) = 0;
    REG8(0xFFFED2UL) = 0x01;
    REG8(0x00119DEBUL) = 0x01;

    NDRA = (u8)(NDRA & 0x0F);
    MOTOR_A_PHASE = 0;
    NDRA = (u8)(NDRA | MOTOR_A_TABLE[0]);

    {
        u8 v = (u8)(LATCH_A_SHADOW | 0x20); LATCH_A = v;
        v = (u8)(v | 0x40);                 LATCH_A = v;
        LATCH_A_SHADOW = v;
    }
}

/* H'209648. Motor B: phases on the bottom half of port A, enable on bits 3
 * and 4 of the same latch. */
void motor_b_init(void)
{
    REG8(0xFFFED5UL) = 0;
    REG8(0x00119DF4UL) = 0;
    REG8(0x00119DF3UL) = 0;
    REG8(0x00119DF2UL) = 0;
    REG8(0x00119DE7UL) = 0;
    REG8(0xFFFED4UL) = 0x01;
    REG8(0x00119DF1UL) = 0x01;

    NDRA = (u8)(NDRA & 0xF0);
    MOTOR_B_PHASE = 0;
    NDRA = (u8)(NDRA | MOTOR_B_TABLE[0]);

    {
        u8 v = (u8)(LATCH_A_SHADOW | 0x08); LATCH_A = v;
        v = (u8)(v | 0x10);                 LATCH_A = v;
        LATCH_A_SHADOW = v;
    }
}

/* H'2096BE. Motor C: phases on the top half of port B, enable on bits 6 and
 * 7 of the latch at H'0C0000. NDRB takes the table byte whole -- the four
 * bits the controller does not own are masked off by NDERB. */
void motor_c_init(void)
{
    REG8(0xFFFED7UL) = 0;
    REG8(0x00119DFAUL) = 0;
    REG8(0x00119DF9UL) = 0;
    REG8(0x00119DF8UL) = 0;
    REG8(0x00119DE8UL) = 0;
    REG8(0xFFFED6UL) = 0x01;
    REG8(0x00119DF7UL) = 0x01;

    MOTOR_C_PHASE = 0;
    NDRB = MOTOR_C_TABLE[0];

    {
        u8 v = (u8)(LATCH_B_SHADOW | 0x40); LATCH_B = v;
        v = (u8)(v | 0x80);                 LATCH_B = v;
        LATCH_B_SHADOW = v;
    }
}

/* H'20972A. Motor D is the odd one out: its phases are not on a port the
 * pattern controller drives but in the low bits of the H'0C0000 latch, so
 * the phase and the two enable bits go out together. */
void motor_d_init(void)
{
    u8 v;

    REG8(0xFFFED1UL) = 0;
    REG8(0x00119DFFUL) = 0;
    REG8(0x00119DFEUL) = 0;
    REG8(0x00119DFDUL) = 0;
    REG8(0x00119DE8UL) = 0;
    REG8(0xFFFED0UL) = 0x01;
    REG8(0x00119DFCUL) = 0x01;

    MOTOR_D_PHASE = 0;

    v = (u8)(LATCH_B_SHADOW | MOTOR_D_TABLE[0]); LATCH_B = v;
    v = (u8)(v | 0x10);                          LATCH_B = v;
    v = (u8)(v | 0x20);                          LATCH_B = v;
    LATCH_B_SHADOW = v;
}

/* H'209574. Every motor enable up, one bit at a time. */
void motor_enables_on(void)
{
    u8 v;

    v = (u8)(LATCH_A_SHADOW | 0x08); LATCH_A = v;
    v = (u8)(v | 0x10);              LATCH_A = v;
    v = (u8)(v | 0x20);              LATCH_A = v;
    v = (u8)(v | 0x40);              LATCH_A = v;
    LATCH_A_SHADOW = v;

    v = (u8)(LATCH_B_SHADOW | 0x40); LATCH_B = v;
    v = (u8)(v | 0x80);              LATCH_B = v;
    v = (u8)(v | 0x10);              LATCH_B = v;
    v = (u8)(v | 0x20);              LATCH_B = v;
    LATCH_B_SHADOW = v;
}

/* H'20949C. P9 bit 5 out and high. */
void p9_bit5_high(void)
{
    u8 v = (u8)(P9DDR_SHADOW | 0x20);

    P9DDR = v;
    P9DDR_SHADOW = v;
    P9DR |= 0x20;
}

/* H'20979C, H'2097D6, H'2097FE. Compare-match A interrupt on, counter
 * running. Once these are on the motors step from interrupt level and
 * nothing in the foreground touches their phases again. */
void itu0_start(void)
{
    REG8(0xFFFED4UL) = 0x04;
    REG8(0xFFFED2UL) = 0x04;
    TIER0 = 0x01;
    TSTR |= 0x01;
}

void itu1_start(void)
{
    REG8(0xFFFED6UL) = 0x01;
    TIER1 = 0x01;
    TSTR |= 0x02;
}

void itu2_start(void)
{
    REG8(0xFFFED0UL) = 0x04;
    TIER2 = 0x01;
    TSTR |= 0x04;
}

void motors_and_timers_init(void)
{
    itu0_init();
    itu1_init();
    itu2_init();
    tpc_ports_init();
    motor_a_init();
    motor_b_init();
    motor_c_init();
    motor_d_init();
    motor_enables_on();
    p9_bit5_high();
    itu0_start();
    itu1_start();
    itu2_start();
}

/* H'20AF3E. The driver's enable and direction pins, and the state block
 * that goes with them. Each pin is set in the data register before its
 * direction register makes it an output, and set again afterwards. */
void main_motor_pins_init(void)
{
    u8 v;

    P4DR |= 0x01;
    v = (u8)(P4DDR_SHADOW | 0x01);
    P4DDR = v;
    P4DDR_SHADOW = v;
    P4DR |= 0x01;

    v = (u8)(P6DDR_SHADOW | 0x04);
    P6DDR = v;
    P6DDR_SHADOW = v;

    PCDR |= 0x80;
    P6DR |= 0x04;
    v = (u8)(PCDDR_SHADOW | 0x80);
    PCDDR = v;
    PCDDR_SHADOW = v;
    P6DR |= 0x04;

    PBDR &= (u8)~0x08;
    v = (u8)(PBDDR_SHADOW | 0x08);
    PBDDR = v;
    PBDDR_SHADOW = v;
    PBDR &= (u8)~0x08;

    REG8(0x00119E04UL)  = 0;
    REG16(0x00119E02UL) = 0;
    REG8(0x00119E00UL)  = 0;
    REG8(0xFFFEC6UL)  = 0x04;
    REG16(0xFFFECEUL) = 0;
}

/* H'20B3F8. ITU channel 4 into PWM, unsynchronised, its buffer registers
 * turned off, its output enabled at the pin, and the counter started. */
void pwm4_init(void)
{
    TSNC &= (u8)~0x10;
    TMDR |= 0x10;
    TFCR &= 0xC3;

    TOER  = 0x02;
    TCR4  = 0x40;           /* count at the clock, clear on a GRB match */
    TIOR4 = 0x00;
    GRA4  = 0x2B98;         /* the mark -- longer than the period, so off */
    GRB4  = 0x2B34;         /* the period, a kilohertz */
    TIER4 = 0x00;

    TSTR |= 0x10;
}

/* H'20AD96. The period interrupt on. Masked while it happens, because the
 * handler it arms reads the state byte cleared on the line above. */
void pwm4_interrupt_enable(void)
{
    REG8(0x00119E05UL) = 0;
    __asm__ volatile("orc #0xc0,ccr" ::: "cc", "memory");
    TIER4 |= 0x02;
    __asm__ volatile("andc #0x3f,ccr" ::: "cc", "memory");
}

void main_motor_init(void)
{
    main_motor_pins_init();
    pwm4_init();
    pwm4_interrupt_enable();
}

/* H'201B00. Defined with the queue, below. */
void queue_group_restart(void);

/* H'206DFE. Defined with the queue, below. */
void speed_target_service(void);

/* H'201BFE. A recognised pedal movement. The name this had in part 3q --
 * a click -- was a guess from the setting bit it tests; what it actually
 * does, once H'201B00 was reconstructed, is send a running queue back to the
 * start of its group. */
void pedal_restart_check(void)
{
    /* H'201BFE. No test: V2 asks H'114D82 bit 1 first and V1 does not. */
    REG8(0xFFFEFAUL) &= (u8)~0x10;
    queue_group_restart();
}

/* H'200904. Hands the beeper a pattern: how long on, how long off, and how
 * many times. The first word is the period, which is the two added. */
void beep(u16 on, u16 off, u8 count)
{
    REG16(0x001158EEUL) = (u16)(off + on);
    REG16(0x001158F0UL) = on;
    REG16(0x001158F2UL) = off;
    REG8(0x001158F4UL)  = count;
    MACHINE_FLAGS |= 0x80;
    P4DR |= 0x10;
}

/* H'206C20. The zone the pedal is in, with hysteresis.
 *
 * The six zones are H'00-H'23 stopped, H'24-H'41, H'42-H'56, H'57-H'63,
 * H'64-H'D1 and H'D2 up. Three of them mean one thing when every stepper is
 * idle and another when one is still moving, which is what the flag built
 * at the top stands for. Bit 0 of H'110D23 is the hold: a zone that wants
 * to act sets it, and only acts on the reading after that.
 */
void pedal_scan(void)
{
    u8 mode = PEDAL_MODE;
    u8 reading;
    u8 idle = 1;
    u8 v;

    if (!((REG8(0x00110D04UL) & 0x01) && REG8(0xFFFED2UL) &&
          (REG8(0x00110D04UL) & 0x02) && REG8(0xFFFED4UL) &&
          (REG8(0x00110D04UL) & 0x20) && REG8(0xFFFED6UL))) {
        idle = 0;
    }

    /* The original pushes a second argument, H'0A, which H'2007B6 never
     * looks at. Dropped here. */
    reading = adc_get_result(2);

    if (reading < 0x24) {
        mode = 0;
        SPEED_STATE &= (u8)~0x01;
    }
    if (reading >= 0x24 && reading < 0x42 && (PEDAL_FLAGS & 0x10)) {
        v = SPEED_STATE;
        if (v & 0x01) { mode = 1; SPEED_STATE = (u8)(v & ~0x01); }
        else          {           SPEED_STATE = (u8)(v |  0x01); }
    }
    if (reading >= 0x42 && reading < 0x57 && (PEDAL_FLAGS & 0x10)) {
        mode = 2;
        SPEED_STATE &= (u8)~0x01;
    }
    if (reading >= 0x57 && reading < 0x64 && (PEDAL_FLAGS & 0x10)) {
        if (idle == 0) {
            v = SPEED_STATE;
            if (v & 0x01) { mode = 1; SPEED_STATE = (u8)(v & ~0x01); }
            else          {           SPEED_STATE = (u8)(v |  0x01); }
        } else {
            mode = 3;
            SPEED_STATE &= (u8)~0x01;
        }
    }
    if (reading >= 0x64 && reading < 0xD2 && (PEDAL_FLAGS & 0x10)) {
        if (idle == 0) {
            v = SPEED_STATE;
            if (v & 0x01) { mode = 1; SPEED_STATE = (u8)(v & ~0x01); }
            else          {           SPEED_STATE = (u8)(v |  0x01); }
        } else {
            mode = 4;
            SPEED_STATE &= (u8)~0x01;
        }
    }
    if (reading >= 0xD2 && (PEDAL_FLAGS & 0x10)) {
        if (idle == 0) {
            v = SPEED_STATE;
            if (v & 0x01) { mode = 1; SPEED_STATE = (u8)(v & ~0x01); }
            else          {           SPEED_STATE = (u8)(v |  0x01); }
        } else {
            mode = 5;
            SPEED_STATE &= (u8)~0x01;
        }
    }

    /* H'206D9C. The reading goes straight into H'FFFEC2: there is no "one
     * click a movement" byte. V2 keeps one at H'11A52D and calls
     * pedal_restart_check when it goes up; V1 names H'11A52D nowhere, and
     * the port had the whole block. */
    PEDAL_LAST = reading;

    /* H'206DA2. The gate writes a flag either way: bit 6 of H'110D0A goes
     * UP on the way out at H'206DC0 and DOWN at H'206DCC when the zone is
     * going to be published. The port had neither store, and no case caught
     * it because no case reached the gate with that bit in the other state.
     * V1 reads only bit 7 of that byte, at H'205AE6, so nothing in the
     * build acts on bit 6 -- but it is a byte the original writes. */
    if ((PEDAL_FLAGS & 0x20) && mode != 0 && MOTOR_MODE != 0x05) {
        REG8(0x00110D0AUL) |= 0x40;
        return;
    }
    REG8(0x00110D0AUL) &= (u8)~0x40;

    /* H'206DD0. Two arms, and the second is one store. The port had an
     * H'FFFEC4 bit 0 test in front of it that turned a zone of 1 into 3;
     * V1 has nothing between H'206DEE and the store, and no test of that
     * bit anywhere in the routine. */
    v = SPEED_STATE;
    if (v & 0x02) {
        if (mode != 0) {
            SPEED_STATE = (u8)(v & ~0x02);
            PEDAL_MODE = mode;
        }
    } else {
        PEDAL_MODE = mode;
    }
}

/* H'20717A. The pedal held back.
 *
 * While the machine is running and the pedal is held, H'110D26 counts. Past
 * about half a second it beeps three times to say it has been noticed, and
 * past a second it forces the mode to 5 and latches bit 1 so the release is
 * what takes effect rather than the hold. Letting go clears the count.
 */
void pedal_hold_service(void)
{
    u8 flags = PEDAL_FLAGS;
    u8 v;

    /* V3 has a fourth way in here -- bit 3 of H'FFFEC1 down -- and then reads
     * H'FFFEC4 a second time and returns without clearing when the pedal is
     * still down. This build has neither: three tests, and the clearing is
     * unconditional once one of them fires. */
    if (!(flags & 0x01) || (flags & 0x20) || (SPEED_FLAGS & 0x01)) {
        SPEED_STATE &= (u8)~0x02;
        SPEED_STATE &= (u8)~0x04;
        return;
    }

    if (!(MACHINE_FLAGS & 0x02) || !(PEDAL_FLAGS & 0x10)) {
        HOLD_COUNT = 0;
        SPEED_STATE &= (u8)~0x04;
        return;
    }

    v = SPEED_STATE;
    if (v & 0x04) return;
    SPEED_STATE = (u8)(v | 0x04);

    if (PEDAL_MODE != 0) {
        PEDAL_MODE = 0;
        SPEED_STATE &= (u8)~0x02;
        return;
    }

    if (HOLD_COUNT > 0x01F4 && HOLD_COUNT < 0x0258) beep(0x0064, 0x00C8, 3);

    if (HOLD_COUNT >= 0x03E8) {
        PEDAL_MODE = 0x05;
        SPEED_STATE |= 0x02;
    } else {
        SPEED_STATE &= (u8)~0x04;
    }
}

/* H'206EAC. The speed the zone asks for, before the settings are applied.
 * H'DC is full and H'19 is the slowest that turns the motor at all; bit 5 of
 * H'110D06 is the setting that says every zone runs flat out. */
void speed_target_set(void)
{
    u8 mode;

    if (SPEED_STATE & 0x02) { SPEED_TARGET = 0xDC; return; }

    if (PEDAL_FLAGS & 0x01) {
        if (SPEED_LIMIT == 0) SPEED_TARGET = 0;
        return;
    }

    mode = PEDAL_MODE;
    if (mode == 0x00) {
        SPEED_TARGET = 0;
    } else if (mode == 0x01) {
        SPEED_TARGET = (REG8(0x00110D06UL) & 0x20) ? 0xDC : 0x19;
    } else if (mode == 0x02) {
        SPEED_TARGET = (REG8(0x00110D06UL) & 0x20) ? 0xDC : 0x00;
    } else if (mode == 0x03) {
        SPEED_TARGET = (REG8(0x00110D06UL) & 0x20) ? 0xDC : 0x19;
    } else if (mode == 0x04) {
        if (REG8(0x00110D06UL) & 0x20) {
            SPEED_TARGET = 0xDC;
        } else {
            /* The fourth zone is the one that follows the pedal rather than
             * standing at a step: the reading is stretched from H'64..H'D2
             * onto H'19..H'DC. */
            /* The multiply is unsigned and the divide is signed, and
             * between them the product is cut down to its low word and
             * sign-extended -- so a reading below H'64, which makes the
             * difference look like a large unsigned number, comes out
             * negative here rather than enormous. */
            const u16 t = (u16)(PEDAL_LAST - 0x64);
            const short p = (short)(u16)((u16)t * 0xC3);

            SPEED_TARGET = (u8)((u8)(short)((long)p / (short)0x6E) + 0x19);
        }
    } else if (mode == 0x05) {
        SPEED_TARGET = 0xDC;
    } else {
        SPEED_TARGET = 0;
    }
}

/* H'206FC2. The target scaled by the settings, and out to the PWM.
 *
 * Two ratios come out of the settings block: H'57FF8D is the machine's top
 * speed and H'57FF94 its limit, both against H'DC. Everything is worked out
 * as a fraction of full and multiplied back at the end, which is why the
 * original reached for floating point over a range that never leaves a
 * byte.
 */
void speed_scale(void)
{
    u8 target = SPEED_TARGET;
    float full  = (float)(u32)SPEED_TOP / 220.0f;
    float limit = (float)(u32)(u16)(SETTING_LIMIT >> 2) / 220.0f;
    float factor;

    if (target >= 0x19) {
        if (SPEED_FLAGS & 0x80) {
            factor = 1.0f;
        } else if (SPEED_STATE & 0x02) {
            factor = (float)(u32)SPEED_LIMIT / (float)(u32)220;
            target = (u8)(int)((float)(u32)target * factor);
        } else {
            factor = ((float)(u32)SPEED_LIMIT + -25.0f) / (float)(u32)195;
            if (!(REG8(0x00110D05UL) & 0x80) && SPEED_LIMIT < 0x19) {
                factor = 0.0f;
            } else {
                factor = factor * limit;
            }
            target = (u8)(int)((float)(u32)(u8)(target - 0x19) * factor);
            target = (u8)(target + 0x19);
            /* H'207108 caps at H'7D and H'207118 at H'96: the two are
             * NOT the same number. The port had H'96 in both, so the
             * first cap let through H'19 more than V1 does. */
            if (REG8(0x00110D0DUL) & 0x08) { if (target > 0x7D) target = 0x7D; }
            if (REG8(0x00110D0BUL) & 0x01) { if (target > 0x96) target = 0x96; }
        }
    } else {
        target = 0;
    }

    SPEED_OUT = (u8)(int)((float)(u32)target * full);
}

/* H'207150. */
void speed_service(void)
{
    if (MOTOR_MODE == 0x05) {
        speed_target_service();
        SPEED_OUT = SPEED_TARGET;
    } else {
        speed_target_set();
        speed_scale();
    }
}

/* H'20725C. The whole pedal path, skipped while bit 7 of H'FFFEF7 says
 * something else owns the motor. */
void pedal_service(void)
{
    if (!(REG8(0xFFFEF7UL) & 0x80)) {
        pedal_scan();
        pedal_hold_service();
        speed_service();
    }
}

/* H'207700. The starting state, and one pass through the pedal path so that
 * nothing downstream sees an uninitialised speed. */
void speed_control_init(void)
{
    u8 top;

    SPEED_LIMIT = 0xDC;

    top = SETTING_SPEED;
    SPEED_TOP = top;
    if (!(top >= 0x32 && top <= 0xFA)) {
        top = 0x8C;
        SPEED_TOP = top;
    }
    SPEED_BOTTOM = (u8)((short)((u16)(0x19 * top) / 0x00DC));

    SPEED_OUT   = 0x00;
    SPEED_FLAGS = 0x02;
    PEDAL_MODE  = 0x05;
    SPEED_STATE &= (u8)~0x02;

    pedal_service();
}

/* H'23C978 and H'23C974: the interrupt mask up and down. Both are two
 * instructions in the code region, called rather than inlined. */
void interrupts_off(void)
{
    __asm__ volatile("orc #0x80,ccr" ::: "cc", "memory");
}

void interrupts_on(void)
{
    __asm__ volatile("andc #0x7f,ccr" ::: "cc", "memory");
}

/* H'20DBF0. Defined with the display, below. */
void message_beep(u16 msg);

/* H'206A06, H'206A2A. One of the two sensors has read low for long enough
 * to mean something. Whether that is reported is a setting, in flash. */
void sensor_a_alarm(void)
{
    if (REG8(0x0057B0FCUL) != 0) {
        REG8(0xFFFEF7UL) |= 0x02;
        /* H'206A1C pushes FOUR, not nought: message_beep indexes the
         * settings pair at H'57B0F4 by the message, so a message of nought
         * reads a different pair and the port's call made no noise at all
         * where V1's makes one. H'206A40 is the other one, with five. */
        message_beep(0x0004);
    }
}

void sensor_b_alarm(void)
{
    if (REG8(0x0057B0FEUL) != 0) {
        REG8(0xFFFEF7UL) |= 0x04;
        message_beep(0x0005);
    }
}

/* H'206994. The reading each sensor starts from, and its counters cleared.
 * The second argument the original passes adc_get_result is ignored there,
 * so it is not passed here. */
void analog_baseline(void)
{
    SPEED_STATE |= 0x08;
    REG8(0xFFFEF7UL) &= (u8)~0x02;
    SENSOR_A = adc_get_result(4);
    REG8(0x00119DC8UL) = 0;
    REG8(0x00119DC9UL) = 0;

    SPEED_STATE |= 0x10;
    REG8(0xFFFEF7UL) &= (u8)~0x04;
    SENSOR_B = adc_get_result(6);
    REG8(0x00119DCAUL) = 0;
    REG8(0x00119DCBUL) = 0;
}

/* H'207464. One step of the round robin: collect what the channel named in
 * H'119DCC has finished and start the next one. The order is 0, 2, 3, 1, 5,
 * 7 and round again, and bit 1 of the H'0A0000 latch -- which selects what
 * is wired to the front of the converter -- is moved with it. The latch is
 * shared with the motor enables, so it is changed with interrupts off.
 */
void adc_sequence_step(void)
{
    u8 channel = ADC_STATE;
    u8 result;

    if (channel == 0x00) {
        result = adc_start_channel(0x00, 0x04);
        REG8(ADC_RESULTS + 0x00) = result;
        ADC_NEXT = 0x02;
        interrupts_off();
        LATCH_A_SHADOW |= 0x02;
        LATCH_A = LATCH_A_SHADOW;
        interrupts_on();
    } else if (channel == 0x02) {
        result = adc_start_channel(0x02, 0x04);
        REG8(ADC_RESULTS + 0x02) = result;
        ADC_NEXT = 0x03;
    } else if (channel == 0x03) {
        result = adc_start_channel(0x03, 0x04);
        REG8(ADC_RESULTS + 0x03) = result;
        ADC_NEXT = 0x01;
    } else if (channel == 0x01) {
        result = adc_start_channel(0x01, 0x04);
        REG8(ADC_RESULTS + 0x01) = result;
        ADC_NEXT = 0x05;
        interrupts_off();
        LATCH_A_SHADOW &= (u8)~0x02;
        LATCH_A = LATCH_A_SHADOW;
        interrupts_on();
    } else if (channel == 0x05) {
        result = adc_start_channel(0x05, 0x04);
        REG8(ADC_RESULTS + 0x05) = result;
        ADC_NEXT = 0x07;
    } else if (channel == 0x07) {
        result = adc_start_channel(0x07, 0x04);
        REG8(ADC_RESULTS + 0x07) = result;
        ADC_NEXT = 0x00;
    }
}

/* H'207384. Channel 4, and the count of how long it has read high. */
void adc_read_sensor_a(void)
{
    u8 result;

    ADC_STATE = 0x04;
    result = adc_start_channel(0x04, 0x06);
    REG8(ADC_RESULTS + 0x04) = result;
    ADC_STATE = 0x06;
    SENSOR_A = result;

    if (result >= 0x4C && REG8(0x00119DC8UL) < 0xC8) REG8(0x00119DC8UL)++;
}

/* H'2073E0. Whatever the round robin left in flight, collected, and the
 * next one started. Bit 7 of H'110D04 is the setting that says the second
 * sensor is fitted; without it the count is held at zero. */
void adc_read_sensor_b(void)
{
    u8 channel = ADC_STATE;
    u8 result;

    result = adc_start_channel(channel, ADC_NEXT);
    REG8(ADC_RESULTS + channel) = result;
    SENSOR_B = result;
    ADC_STATE = ADC_NEXT;

    if (REG8(0x00110D04UL) & 0x80) {
        if (SENSOR_B >= 0x4C && SENSOR_B <= 0x96 &&
            REG8(0x00119DCAUL) < 0xC8) {
            REG8(0x00119DCAUL)++;
        }
    } else {
        REG8(0x00119DCAUL) = 0;
    }
}

/* H'206A4E, H'206ACA. The two sensors turned into an alarm. Each acts once
 * a pass, held off by its own bit in H'110D23, and only while H'FFFEC0 says
 * the machine is running. The first needs eight passes in a row before it
 * says anything; the second says it the first time. */
void sensor_a_service(void)
{
    u8 v;

    if (REG8(0xFFFEC0UL) != 0x01) {
        SPEED_STATE &= (u8)~0x08;
        return;
    }
    if (MACHINE_FLAGS & 0x20) return;

    v = SPEED_STATE;
    if (v & 0x08) return;
    SPEED_STATE = (u8)(v | 0x08);

    if (REG8(0x00119DC8UL) >= 0x01) {
        REG8(0x00119DC8UL) = 0;
        REG8(0x00119DC9UL) = 0;
    } else {
        REG8(0x00119DC8UL) = 0;
        REG8(0x00119DC9UL)++;
        if (REG8(0x00119DC9UL) >= 0x08) {
            sensor_a_alarm();
            REG8(0x00119DC9UL) = 0;
        }
    }
}

void sensor_b_service(void)
{
    u8 v;

    if (REG8(0xFFFEC0UL) != 0x01) {
        SPEED_STATE &= (u8)~0x10;
        return;
    }

    v = SPEED_STATE;
    if (v & 0x10) return;
    SPEED_STATE = (u8)(v | 0x10);

    if (REG8(0x00119DCAUL) >= 0x01) {
        REG8(0x00119DCAUL) = 0;
        REG8(0x00119DCBUL)++;
        if (REG8(0x00119DCBUL) >= 0x01) {
            sensor_b_alarm();
            REG8(0x00119DCBUL) = 0;
        }
    } else {
        REG8(0x00119DCAUL) = 0;
        REG8(0x00119DCBUL) = 0;
    }
}

/* H'206BF6. One switch straight through to a flag. */
void presser_switch_read(void)
{
    if (!(INPUT_LATCH & 0x08)) SPEED_FLAGS |= 0x01;
    else                       SPEED_FLAGS &= (u8)~0x01;
}

/* H'2072C2. The two trim bytes written out when they have moved.
 *
 * Each one goes to the EEPROM over the bit-banged bus AND into the settings
 * block in flash, with bit 5 of H'110D05 up across the flash write; the
 * copy at H'119DC6/H'119DC7 is what says whether it has moved. Nothing is
 * written when both still agree, because the EEPROM only takes so many.
 *
 * V2's H'209FFA offsets both bytes by H'28 -- nought when bit 1 of H'FFFEE3
 * is up -- saturates them at H'FF, writes only the EEPROM, and leaves flash
 * alone. V1 has no offset, no saturation, no H'FFFEE3 read, and the two
 * flash writes. That offset was reaching every reading of the handwheel
 * through H'119DC5. */
void trim_to_eeprom(void)
{
    const u8 a = REG8(0xFFFEF3UL);
    const u8 b = REG8(0xFFFEF4UL);

    if (a != REG8(0x00119DC6UL)) {
        eeprom_write_verify(0xA9, a);
        REG8(0x00119DC6UL) = REG8(0xFFFEF3UL);
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x00FFFEF3UL, 0x0057FF90UL, 1);
        FLASH_BUSY &= (u8)~0x20;
    }
    if (b != REG8(0x00119DC7UL)) {
        eeprom_write_verify(0xAA, b);
        REG8(0x00119DC7UL) = REG8(0xFFFEF4UL);
        FLASH_BUSY |= 0x20;
        rom_flash_write((const void *)0x00FFFEF4UL, 0x0057FF91UL, 1);
        FLASH_BUSY &= (u8)~0x20;
    }
}

/* H'207592. One pass over everything analog.
 *
 * The handwheel on channel 7 comes first, and the number it turns into --
 * H'E1 minus the reading, scaled by H'AA/H'FF, offset by the trim and
 * scaled again by H'32/H'FF -- is the position the rest of the machine
 * works from. H'2075B6 holds H'AA where V2's H'20A310 holds H'A0, which is
 * two counts out of the position at every reading. The original does that in
 * 16-bit arithmetic and the middle product overflows: H'E1 * H'AA is 37730,
 * which the sign extension before the divide then reads as negative. It is
 * written the same way here.
 *
 * Then the round robin, the sensors, and finally the switch latch on the
 * bus and four port pins copied bit for bit into the flag bytes.
 */
void analog_scan(void)
{
    u8 reading = adc_get_result(7);
    u16 p;
    u8 a, sum;
    u8 v;

    REG8(0xFFFEDEUL) = reading;

    p = (u16)((u16)(0x00E1 - reading) * (u16)0x00AA);
    a = (u8)((short)p / (short)0x00FF);
    sum = (u8)(INPUT_TRIM + a);
    p = (u16)((u16)0x32 * sum);
    REG8(0x00119DC5UL) = (u8)((short)p / (short)0x00FF);

    adc_sequence_step();
    adc_read_sensor_a();
    adc_read_sensor_b();
    sensor_a_service();
    sensor_b_service();
    presser_switch_read();

    if (INPUT_LATCH & 0x10) REG8(0xFFFEF8UL) &= (u8)~0x04;
    else                    REG8(0xFFFEF8UL) |=        0x04;

    if (PBDR & 0x02)        REG8(0xFFFEF8UL) &= (u8)~0x08;
    else                    REG8(0xFFFEF8UL) |=        0x08;

    if (INPUT_LATCH & 0x01) MACHINE_FLAGS |=        0x01;
    else                    MACHINE_FLAGS &= (u8)~0x01;

    if (P8DR & 0x02)        MACHINE_FLAGS |=        0x02;
    else                    MACHINE_FLAGS &= (u8)~0x02;

    if (INPUT_LATCH & 0x40) MACHINE_FLAGS |=        0x04;
    else                    MACHINE_FLAGS &= (u8)~0x04;

    if (INPUT_LATCH & 0x80) MACHINE_FLAGS |=        0x08;
    else                    MACHINE_FLAGS &= (u8)~0x08;

    if (P4DR & 0x20)        PEDAL_FLAGS |=        0x10;
    else                    PEDAL_FLAGS &= (u8)~0x10;

    /* H'2076B4 is a plain BSR. V2 asks H'FFFEC5 for H'0F first and skips
     * the call when it reads it; V1 has no test and no read. */
    trim_to_eeprom();

    v = MACHINE_FLAGS;
    if (v & 0x10) P4DR &= (u8)~0x08; else P4DR |=        0x08;
    if (v & 0x20) P4DR |=        0x02; else P4DR &= (u8)~0x02;
    if (v & 0x40) P4DR |=        0x04; else P4DR &= (u8)~0x04;
    if (v & 0x80) P4DR |=        0x10; else P4DR &= (u8)~0x10;
}

/* H'200C22. Four P4 pins to outputs, the trim taken from the settings
 * block, the outputs to a known state, and seven passes of the scan so that
 * every channel has a real reading before anything reads one. */
/* H'207770. The four analogue inputs made outputs, three port-4 data bits
 * set the way the readings want them, and the baseline taken.
 *
 * V2 copies H'57FF92 into H'FFFEDF first and ends by scanning seven times;
 * H'2077AA goes straight from the last bit-clear to the baseline and
 * returns. V2's H'20A4D4 was the routine the C had, and its address --
 * H'200C22 -- was i2c_init's: the case named it and so was running the
 * wrong routine. */
void analog_input_init(void)
{
    u8 v = P4DDR_SHADOW;

    v = (u8)(v | 0x02); P4DDR = v;
    v = (u8)(v | 0x04); P4DDR = v;
    v = (u8)(v | 0x08); P4DDR = v;
    v = (u8)(v | 0x10); P4DDR = v;
    P4DDR_SHADOW = v;

    P4DR &= (u8)~0x08;
    P4DR |=        0x04;
    P4DR &= (u8)~0x02;
    MACHINE_FLAGS &= (u8)~0x80;
    P4DR &= (u8)~0x10;

    analog_baseline();
}

/* H'206B3C and H'206BA2. The presser-foot demand put aside and given back.
 *
 * H'FFFED0, H'FFFED2, H'FFFED4 and H'FFFED6 are the four things the machine
 * can be part-way through; when any of them says it is busy -- the last one
 * counting H'05 as busy too -- the demand byte at H'FFFEC1 is copied to
 * H'119DC4, three of its bits are taken down, and bit 7 of H'FFFEF7 is
 * raised to say that it has been put aside. The second routine puts it back
 * and lowers the flag.
 *
 * Nothing happens while the motor is running: bit 7 of H'110D04.
 */
/* H'206B3C. All four motors asked for the same thing, and the demand held.
 *
 * The four tests are a conjunction, each one of them "is it H'01", and the
 * H'110D04 test comes FIRST: V2 works out an "idle" flag with the four
 * tests inverted, lets H'FFFED6 answer H'05 as well, and asks H'110D04
 * afterwards. */
void foot_demand_hold(void)
{
    if (REG8(0x00110D04UL) & 0x80) return;
    if (REG8(0x00FFFED0UL) != 0x01) return;
    if (REG8(0x00FFFED2UL) != 0x01) return;
    if (REG8(0x00FFFED4UL) != 0x01) return;
    if (REG8(0x00FFFED6UL) != 0x01) return;

    REG8(0x00119DC4UL) = REG8(0x00FFFEC1UL);
    REG8(0x00FFFEF7UL) |= 0x80;
    REG8(0x00FFFEC1UL) &= (u8)~0x20;
    REG8(0x00FFFEC1UL) &= (u8)~0x10;
    REG8(0x00FFFEC1UL) &= (u8)~0x40;
}

/* H'206BA2. Twenty-three instructions, where V2's H'2098DC is seven: V1
 * gives the demand back only with the motor stopped and all four step
 * machines reporting H'01 -- the same four bytes the routine above asks
 * about -- and V2 gives it back unconditionally. */
void foot_demand_restore(void)
{
    if (REG8(0x00110D04UL) & 0x80) return;
    if (REG8(0xFFFED0UL) != 0x01) return;
    if (REG8(0xFFFED2UL) != 0x01) return;
    if (REG8(0xFFFED4UL) != 0x01) return;
    if (REG8(0xFFFED6UL) != 0x01) return;

    REG8(0x00FFFEC1UL) = REG8(0x00119DC4UL);
    REG8(0x00FFFEF7UL) &= (u8)~0x80;
}
