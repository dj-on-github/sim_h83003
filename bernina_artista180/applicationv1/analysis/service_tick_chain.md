# The service-tick chain, and why it mattered everywhere

`plot_pixel` and `mem_fill` both call `service_hook`, so every drawing
operation in the application runs this chain. While any of it diverged, the
rebuild scattered RAM before drawing a single pixel, and the failure showed
up as framebuffer noise in whichever routine happened to be under test --
H'04320C and its eleven neighbours appeared in 51 routines' diffs, and
H'115883 in 47.

    plot_pixel / mem_fill
      service_hook            H'20C570    done
        service_tick          H'206000    identical in both builds
          analog_scan         H'207592    97%, passing
          stitch_state_init   H'205E70    NOT DONE -- see below
          pedal_service       H'20725C    100%, passing
          main_motor_service  H'20AFD6    100%, passing

## Done

  * **service_hook** -- one test, not two. V2 asks H'110D04 bit 7 OR
    H'110D0D bit 4; V1 asks only the first.

  * **sew_running_flags** H'201C16 -- the call in the middle arm is nested
    inside `if (!(H'110D0D & H'20))`, not made on every pass, and it is
    `pedal_restart_check`, not `sew_mode_dispatch`.

  * **sew_mode_dispatch** -- not in V1. V2's is 195 instructions behind a
    78-entry table and has one caller, sew_running_flags; V1's slot there is
    H'201BFE, six instructions, one caller, the same caller. It raised bit 5
    of H'FFFEC4 on every pass, which is what plot_pixel's cases were failing
    on before anything was drawn.

  * **pedal_restart_check** H'201BFE -- no test of H'110D08; V2 asks
    H'114D82 bit 1 first. Its one caller is sew_running_flags, so V2's other
    call site (H'209AB8) is V2's.

  * **sew_params_scale_for_mode** H'202E7A -- no mode table at all. V2
    decides whether to halve from `mode_code` and a dozen range tests; V1
    tests STITCH_SET and H'FFFEF8 bit 4 and then branches to the next
    instruction either way, and halves unconditionally. Writes H'115C86
    beside H'FFFEE7; V2 writes H'11A3E2 at the end, and the port collapsed
    that onto H'119DB3 as a self-assignment.

  * **sew_display_scale** H'200E96 -- returns the scaled width and does not
    write H'FFFEE4. The C had it void, writing both bytes itself.

  * **display_params_publish** H'202EEA -- H'FFFEE4/H'FFFEE5 and
    H'115C84/H'115C86/H'115D97, where the C had H'FFFEE7/H'FFFEE8 and
    H'11A3AD.

## stitch_state_init: what is established, and what is not

V2 H'20855A is 243 instructions. V1 H'205E70 is **34**, and 31 of them line
up, so the pairing is right and the C is carrying 209 instructions V1 has
not got -- including `REG8(H'110D0A) = 0` and both of the big
`H'110D08 & H'02` blocks, which is what plot_pixel's remaining ten failures
are written by.

V1's whole body, read off the disassembly:

    sew_running_flags()                     H'205E74   done
    sew_params_scale_for_mode()             H'205E78   done
    if (H'FFFEC4 & 1) {
        sew_mechanism_service()             H'205E86
    } else {
        if ((H'FFFEF7 & 2) || (H'FFFEF7 & 4)) {
            if (H'110D04 & H'80)  H'FFFEC7 |= H'40
            else { message_show(9); H'FFFEF7 &= ~2; H'FFFEF7 &= ~4 }
        }
        <H'205AD2>()                        H'205EC6   NOT IDENTIFIED
        <H'2041C0>()                        H'205ECA   NOT IDENTIFIED
    }
    if (H'115CB2 != 0) <H'205DFA>()         H'205ED6   NOT IDENTIFIED
    sew_mode_arbitrate()                    H'205EDA   (H'205B30)
    sew_counters_service()                  H'205EDE   (H'201D60)
    display_params_publish()                H'205EE2   done

Note V1 asks the two H'FFFEF7 bits together and clears both in one arm; V2
and the C ask them separately and show a different message for each
(H'09 and H'1C).

The three unidentified routines are why this is not done. Caller counts do
not settle them, which is the method that settled sew_mode_dispatch:

    V1 H'205AD2  1 caller      V2 sew_pass          H'207A18  2 callers
    V1 H'2041C0  1 caller      V2 display_refresh_tick H'206ECC  1 caller
    V1 H'205DFA  1 caller      V2 sew_params_writeback H'2082BE  3 callers

All three V1 routines have exactly one caller and it is this routine, so
position cannot tell them apart and no V2 candidate has a matching count
except display_refresh_tick. What is known of their bodies:

  * H'205AD2 -- PUSH.W R6, five BSRs (one of them H'204FBE, which is where
    functions.txt puts display_refresh_tick, two bytes out), then a test of
    H'110D0A bit 7 and two more. An aggregator.
  * H'2041C0 -- PUSH.L ER6, nine BSRs, then a test of H'110D09 bit 2.
    A bigger aggregator. V2's sew_pass has the same shape at 23
    instructions, so this is the better candidate for it than H'205AD2.
  * H'205DFA -- reads H'115CB2, multiplies by H'18, indexes H'110D1E and
    reads +H'17: it looks up the *pattern record* for whatever H'115CB2
    holds. Called only when that word is non-zero.

Settle these by content before rewriting the routine. It is on every drawing
path, so a wrong guess here moves hundreds of cases the wrong way, and the
three of them between them reach most of app_sew.c.
