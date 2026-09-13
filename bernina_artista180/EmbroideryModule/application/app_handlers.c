/* Handlers the main loop delegates to, rebuilt in C.
 *
 * main_dispatch (app_dispatch.c) is a flat pass over a row of request flags
 * and two computed jumps, and almost every arm of it ends in a call to a
 * routine that does the work. These are those routines.
 *
 * They were the last things in the application still being called at an
 * address the rebuild had grown over -- eight calls that had stopped
 * reaching the original and were running the reconstruction's own code
 * instead. The layout change (app.ld) fixed the calls; this file replaces
 * the originals with reconstructions.
 *
 * WHAT THEY HAVE IN COMMON
 * Most are step-at-a-time state machines driven by a phase byte, run once
 * per pass of the main loop and gated on the motors being idle -- H'FFFED2
 * and H'FFFED3 are the two axis busy counts, and "at most 1" is the
 * machine's idle test. A phase advances only when the gate is open, so a
 * handler that finds the machine busy does nothing and is called again next
 * pass. Every byte they test is written by an interrupt, so all of them are
 * read fresh through REG8.
 */

#include "app_native.h"

/* The two axis busy counts. Everything that moves the frame waits on them. */
#define AXES_IDLE  (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01)

/* ---- H'2018F2: link_teardown ------------------------------------------
 *
 * Run from the main loop's closing block whenever H'FFFDB6 is set. If the
 * download/link mode word at H'FFFEE8 has gone back to zero the session is
 * over, so the stitch pointer, the design pointer and the two flags are
 * cleared and H'FFFED7 bit 4 is dropped. A mode still set means the link is
 * live and nothing happens.
 */
void link_teardown(void)
{
    if (REG8(0xFFFEE8UL) == 0) {
        REG32(0xFFFD64UL) = 0;
        REG32(0x028F44UL) = 0;
        REG8(0x020439UL)  = 0;
        REG8(0xFFFDB6UL)  = 0;
        REG8(0xFFFED7UL) &= (u8)~0x10;
    }
}

/* ---- H'2023D2: item_defaults_reset -------------------------------------
 *
 * Lays the default settings back over the current item's working copy at
 * H'020426, in the original's exact write order -- which is not the order of
 * the fields. The constants are the same ones interrupt_controller_init
 * seeds the twenty-eight item records with -- H'32 for the five that are
 * counts, H'5F and H'24 for the two that are not, zero for the rest -- so
 * this is "put this item back to how a fresh one starts".
 *
 * The same three constants are what item_record_valid (app_ports.c) tests a
 * record against, and read as ASCII they spell out what it is checking:
 * H'32 is '2', H'5F is '_' and H'24 is '$'. Between them this routine writes
 * the signature and that one looks for it.
 *
 * H'02042F sits inside the range and is deliberately NOT written; both
 * cases poison it along with the rest to make sure it stays untouched.
 */
void item_defaults_reset(void)
{
    REG8(0x020426UL) = 0x32;
    REG8(0x020427UL) = 0x32;
    REG8(0x02042AUL) = 0x32;
    REG8(0x02042BUL) = 0x32;
    REG8(0x02042CUL) = 0x5F;
    REG8(0x020428UL) = 0x00;
    REG8(0x020429UL) = 0x24;
    REG8(0x02042DUL) = 0x32;
    REG8(0x02042EUL) = 0x32;
    REG8(0x020430UL) = 0x00;
    REG8(0x020431UL) = 0x00;
}

/* ---- H'20192E: phase5_enter -------------------------------------------
 *
 * Run when H'FFFED7 bit 2 asks for it. It waits for the machine to be quiet
 * -- neither H'FFFED8 gate set, neither abort byte set, tested in the same
 * doubled order startup_phase_init and slot_table_init use -- and only then
 * moves to phase 5 step 6, drops the two low H'FFFED8 bits, runs the settle
 * routine and clears its own request bit. A single set flag anywhere and it
 * does nothing this pass.
 */
void phase5_enter(void)
{
    if ((REG8(0xFFFED8UL) & 0x21) == 0 &&
        REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0 &&
        (REG8(0xFFFED8UL) & 0x22) == 0 &&
        REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0) {
        REG8(0x020889UL)  = 0x05;
        REG8(0x02088AUL)  = 0x06;
        REG8(0xFFFED8UL) &= (u8)~0x02;
        REG8(0xFFFED8UL) &= (u8)~0x01;
        link_session_reset();
        REG8(0xFFFED7UL) &= (u8)~0x04;
    }
}

/* ---- H'2017F6: session_end_sequence ------------------------------------
 *
 * A three-step sequence in the low two bits of H'FFFEDA, one step per pass.
 *
 *   1  End the design: delay, mark the current item live and set its state
 *      byte to 2, clear the stitch pointer and the design pointer, and hand
 *      over to H'209EEE with zero. A link still up (H'FFFEE8 non-zero)
 *      abandons the whole thing without advancing.
 *   2  Move to phase 5 step 6 and set H'FFFED7 bit 3, once the abort bytes
 *      are clear.
 *   3  Clear H'FFFEDA, ending the sequence.
 *
 * Steps 2 and 3 only advance when both abort bytes are clear, so the
 * sequence stalls rather than running through a stop.
 */
void session_end_sequence(void)
{
    const u8 step = (u8)(REG8(0xFFFEDAUL) & 0x03);

    if (step == 0x01) {
        if (REG8(0xFFFEE8UL) != 0)
            return;                         /* the link is still up */

        delay_service(0x01F4);              /* H'213BA0 */
        REG8(0x000201DCUL + item_base()) = 0x01;
        REG8(0x000201DFUL + item_base()) = 0x02;
        REG8(0xFFFDB7UL)  = 0x00;
        REG8(0x024080UL)  = 0x01;
        design_prepare(0, PREPARE_END_MAIN);
        REG32(0xFFFD64UL) = 0;
        REG32(0x028F44UL) = 0;
        REG8(0x020439UL)  = 0;
        REG8(0xFFFEDAUL)++;
    } else if (step == 0x02) {
        if (REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0) {
            REG8(0x020889UL)  = 0x05;
            REG8(0x02088AUL)  = 0x06;
            REG8(0xFFFED7UL) |= 0x08;
            link_session_reset();
            REG8(0xFFFEDAUL)++;
        }
    } else if (step == 0x03) {
        if (REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0)
            REG8(0xFFFEDAUL) = 0x00;
    }
}

/* ---- H'20251A: move_to_origin ------------------------------------------
 *
 * Request H'30. A four-step move driven by the phase byte at H'020857, one
 * step per pass, each waiting for the axes to be idle:
 *
 *   0  If H'FFFED9 bit 2 is set the move is refused -- the request is
 *      cleared and nothing moves. Otherwise advance.
 *   1  Target X = 0, Y = H'0018, set the H'FFFD47 flag, start the move.
 *   2  Target X = 0, Y = H'0DAC, clear H'FFFD47 and set H'FFFD43 instead.
 *   3  Clear the phase and the request: the move is done.
 *
 * H'21187C loads the move into the timers and H'212836 starts it; both are
 * still the originals.
 */
void move_to_origin(void)
{
    const u8 phase = REG8(0x020857UL);

    if (phase == 0x00) {
        if (REG8(0xFFFED9UL) & 0x04) {
            REG8(0x0203DCUL) = 0x00;        /* refused */
            return;
        }
        REG8(0x020857UL)++;
    } else if (phase == 0x01) {
        if (AXES_IDLE) {
            REG16(0xFFFD50UL) = 0x0000;
            REG16(0xFFFD54UL) = 0x0018;
            REG8(0xFFFD47UL)  = 0x01;
            motion_reset();
            motion_start();
            REG8(0x020857UL)++;
        }
    } else if (phase == 0x02) {
        if (AXES_IDLE) {
            REG16(0xFFFD50UL) = 0x0000;
            REG16(0xFFFD54UL) = 0x0DAC;
            REG8(0xFFFD47UL)  = 0x00;
            REG8(0xFFFD43UL)  = 0x01;
            motion_reset();
            motion_start();
            REG8(0x020857UL)++;
        }
    } else {
        if (AXES_IDLE) {
            REG8(0x020857UL) = 0x00;
            REG8(0x0203DCUL) = 0x00;
        }
    }
}

/* ---- H'202612: park_and_restore ----------------------------------------
 *
 * Requests H'20 and H'21, the two halves of "park the frame" and "put it
 * back". Both are three-step machines on the phase byte at H'020861, and
 * both end by setting the request to 1 rather than clearing it -- the main
 * loop's own arm for 1 finishes the job.
 *
 *   H'20  step 0 saves the live position (H'FFFD64 pointer, H'FFFD54/56
 *         targets) into the shadow at H'020858 and loads the parked target
 *         from H'0203E0; H'020860 is set. Steps 1 and 2 run the move and
 *         then hand back.
 *   H'21  the mirror image: step 0 restores the shadow into the live
 *         registers and clears H'020860.
 *
 * Note the asymmetry, which is the original's: parking copies H'FFFD54 and
 * H'FFFD56 into H'02085C/H'02085E and loads only H'FFFD50, while restoring
 * writes H'FFFD50 and H'FFFD52. Reproduced as found.
 *
 * A request that is neither H'20 nor H'21 clears the phase and the request.
 */
void park_and_restore(void)
{
    const u8 req = REG8(0x0203DCUL);

    if (req == 0x20) {
        const u8 phase = REG8(0x020861UL);

        if (phase == 0x00) {
            REG8(0x020860UL)  = 0x01;
            REG32(0x020858UL) = REG32(0xFFFD64UL);
            REG16(0x02085CUL) = REG16(0xFFFD54UL);
            REG16(0x02085EUL) = REG16(0xFFFD56UL);
            REG16(0xFFFD50UL) = REG16(0x0203E0UL);
            REG8(0x020861UL)++;
        } else if (phase == 0x01) {
            if (AXES_IDLE) {
                motion_reset();
                motion_start();
                REG8(0x020861UL)++;
            }
        } else {
            if (AXES_IDLE) {
                REG8(0x020861UL) = 0x00;
                REG8(0x0203DCUL) = 0x01;
            }
        }
    } else if (req == 0x21) {
        const u8 phase = REG8(0x020861UL);

        if (phase == 0x00) {
            REG8(0x020860UL)  = 0x00;
            REG32(0xFFFD64UL) = REG32(0x020858UL);
            REG16(0xFFFD50UL) = REG16(0x02085CUL);
            REG16(0xFFFD52UL) = REG16(0x02085EUL);
            REG8(0x020861UL)++;
        } else if (phase == 0x01) {
            if (AXES_IDLE) {
                motion_reset();
                motion_start();
                REG8(0x020861UL)++;
            }
        } else {
            if (AXES_IDLE) {
                REG8(0x020861UL) = 0x00;
                REG8(0x0203DCUL) = 0x01;
            }
        }
    } else {
        REG8(0x020861UL) = 0x00;
        REG8(0x0203DCUL) = 0x00;
    }
}

/* ---- H'202790: ready_sequence ------------------------------------------
 *
 * Request H'0203D4/H'0203D5, and the longest of the handlers: an
 * eight-step sequence that brings the frame up ready to embroider, one step
 * per pass, dispatched through a jump table at H'2027B6 on the step byte at
 * H'FFFEE7. A step byte above 7 is bounds-checked to the closing block.
 *
 * Steps 0 to 5 share one gate:
 *
 *   axes busy                           do nothing, retry next pass
 *   axes idle, no request pending       skip the step: advance, no move
 *   axes idle, request, H'FFFDBA set    skip it as well
 *   axes idle, request, H'FFFDBA clear  run the step's move and advance
 *
 * H'FFFDBA is the "a move was refused" latch. Note that it SKIPS the step
 * rather than stalling on it: the original branches to the same advance for
 * a missing request and for a set latch (H'202818 and H'202820 both to
 * H'202868), which reads at a glance like two different outcomes and is
 * one. Each step's move is a different target; the gate and the
 * H'21187C / H'212836 pair that start the motors are the same.
 *
 * Step 0 advances the step byte on the way in as well as inside the gate,
 * so it can move two steps in one pass -- the original's own shape, from
 * H'2027D6 falling into H'2027FE's body.
 */

enum { STEP_WAIT, STEP_SKIP, STEP_RUN };

/* H'2027FE and its four copies. */
static u8 step_gate(void)
{
    if (REG8(0xFFFED2UL) > 0x01 || REG8(0xFFFED3UL) > 0x01)
        return STEP_WAIT;
    if (REG8(0x0203D4UL) == 0 || REG8(0xFFFDBAUL) != 0)
        return STEP_SKIP;
    return STEP_RUN;
}

/* The six hoop sizes at H'FFFED6, each six words at H'0203E0. */
static void hoop_bounds(u16 e0, u16 e2, u16 e4, u16 e6, u16 e8, u16 ea)
{
    REG16(0x0203E0UL) = e0;
    REG16(0x0203E2UL) = e2;
    REG16(0x0203E4UL) = e4;
    REG16(0x0203E6UL) = e6;
    REG16(0x0203E8UL) = e8;
    REG16(0x0203EAUL) = ea;
}

void ready_sequence(void)
{
    const u8 step = REG8(0xFFFEE7UL);
    u8 gate;

    if (step <= 0x07) {
        switch (step) {
        case 0x00:                              /* H'2027D6 */
            REG8(0xFFFEE7UL)++;
            if (REG8(0xFFFED9UL) & 0x10) {
                if (REG8(0xFFFDBBUL) != 0)
                    REG8(0xFFFDBAUL) = 0x01;
            }
            /* falls into step 1's body, as the original does */
            /* FALLTHROUGH */
        case 0x01:                              /* H'2027FE */
            gate = step_gate();
            if (gate == STEP_SKIP) {
                REG8(0xFFFEE7UL)++;
            } else if (gate == STEP_RUN) {
                REG8(0xFFFDBBUL) = 0x01;
                REG16(0xFFFD50UL) = 0x0000;
                REG16(0xFFFD52UL) = 0x0000;
                REG16(0xFFFD54UL) = 0x0018;
                REG16(0xFFFD56UL) = 0x0018;
                REG8(0xFFFD47UL)  = 0x01;
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();
            }
            return;

        case 0x02:                              /* H'20287A */
            gate = step_gate();
            if (gate == STEP_SKIP) {
                REG8(0xFFFEE7UL)++;
            } else if (gate == STEP_RUN) {
                REG16(0xFFFD50UL) = 0x0000;
                REG16(0xFFFD52UL) = 0x0000;
                REG16(0xFFFD54UL) = 0x0DAC;
                REG16(0xFFFD56UL) = 0x1194;
                REG8(0xFFFD47UL)  = 0x00;
                REG8(0xFFFD43UL)  = 0x01;
                REG8(0xFFFD44UL)  = 0x01;
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();
            }
            return;

        case 0x03:                              /* H'202900 -- a nudge */
            gate = step_gate();
            if (gate == STEP_SKIP) {
                REG8(0xFFFEE7UL)++;
            } else if (gate == STEP_RUN) {
                REG16(0xFFFD50UL) += 0x0008;
                REG16(0xFFFD52UL) += 0x0008;
                REG8(0xFFFD47UL)   = 0x01;
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();
            }
            return;

        case 0x04:                              /* H'202976 */
            gate = step_gate();
            if (gate == STEP_SKIP) {
                REG8(0xFFFEE7UL)++;
            } else if (gate == STEP_RUN) {
                REG16(0xFFFD50UL) = 0x0064;
                REG16(0xFFFD52UL) = 0x02EE;
                REG16(0xFFFD54UL) = 0x0000;
                REG16(0xFFFD56UL) = 0x0000;
                REG16(0xFFFD60UL) = 0x0000;
                REG16(0xFFFD62UL) = 0x0000;
                REG8(0xFFFD45UL)  = 0x01;
                REG8(0xFFFD46UL)  = 0x01;
                REG8(0xFFFD47UL)  = 0x00;
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();
            }
            return;

        case 0x05:                              /* H'202A0A */
            gate = step_gate();
            if (gate == STEP_SKIP) {
                REG8(0xFFFEE7UL)++;
            } else if (gate == STEP_RUN) {
                /* Takes the measured backlash off the target. This is the
                 * one step that does not start the motors. */
                REG16(0xFFFD54UL) -= REG16(0xFFFD60UL);
                REG16(0xFFFD56UL) -= REG16(0xFFFD62UL);
                REG8(0xFFFEE7UL)++;
            }
            return;

        case 0x06:                              /* H'202A78 -- the hoop */
            if (REG8(0xFFFED2UL) > 0x01 || REG8(0xFFFED3UL) > 0x01)
                return;

            switch (REG8(0xFFFED6UL)) {
            case 0x07: hoop_bounds(0x05EA, 0x0712, 0x0000, 0x0BB8, 0x060E, 0x07D0); break;
            case 0x05: hoop_bounds(0x0622, 0x097E, 0x0000, 0x0DAC, 0x060E, 0x0A28); break;
            case 0x03: hoop_bounds(0x0830, 0x0726, 0x0000, 0x0BB8, 0x03E8, 0x0514); break;
            case 0x01: hoop_bounds(0x0280, 0x0726, 0x0000, 0x0BB8, 0x0258, 0x0190); break;
            default:
                /* No hoop fitted. Only meaningful without the H'FFFED9
                 * bit-4 attachment, which overrides everything below. */
                if ((REG8(0xFFFED9UL) & 0x10) == 0) {
                    REG8(0x0203D5UL) = 0x02;
                    hoop_bounds(0x0000, 0x0BB8, 0x0000, 0x0BB8, 0x0000, 0x0000);
                }
                break;
            }

            if (REG8(0xFFFED9UL) & 0x10) {      /* H'202BF6 */
                REG8(0xFFFED6UL) = 0x01;
                hoop_bounds(0x099C, 0x0D66, 0x0190, 0x0D48, 0x0258, 0x0190);
            }

            /* H'202C34 */
            if (REG8(0x0203D5UL) == 0x01) {
                REG8(0xFFFEE7UL)++;
            } else if (REG8(0x0203D5UL) == 0x02) {
                const u16 home = REG16(0xFFFD54UL);

                REG16(0xFFFD50UL) = ((s16)home > (s16)0x00C8)
                                        ? REG16(0x0203E4UL) : home;
                if (REG8(0xFFFED9UL) & 0x10)
                    REG16(0xFFFD50UL) = REG16(0x0203E4UL);
                REG16(0xFFFD52UL) = REG16(0x0203E6UL);
                REG8(0xFFFEE7UL)++;
                motion_reset();
                motion_start();
            } else {
                REG8(0xFFFEE7UL)++;
            }
            return;

        case 0x07:                              /* H'202CC0 */
            if (REG8(0x020886UL) == 0 && REG8(0x02089EUL) == 0) {
                REG8(0x020889UL) = 0x05;
                REG8(0x02088AUL) = 0x09;
                link_session_reset();
                REG8(0xFFFEE7UL)++;
            }
            return;

        default:
            return;
        }
    }

    /* H'202CF4. Past the last step: fold the settings offset into the home
     * position -- signed, MULXS.B -- and clear the sequence down. */
    if (REG8(0xFFFED2UL) > 0x01 || REG8(0xFFFED3UL) > 0x01)
        return;
    if (REG8(0x020886UL) != 0 || REG8(0x02089EUL) != 0)
        return;

    if (REG8(0x0203D4UL) != 0 && REG8(0xFFFDBAUL) == 0) {
        REG16(0xFFFD54UL) += (u16)((s16)(s8)REG8(0x028E7AUL) * 10);
        REG16(0xFFFD56UL) += (u16)((s16)(s8)REG8(0x028E7BUL) * 10);
    }
    REG8(0xFFFEE7UL) = 0x00;
    REG8(0x0203D4UL) = 0x00;
    REG8(0x0203D5UL) = 0x00;
}
