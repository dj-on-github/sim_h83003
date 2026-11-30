# The last stub: embroidery_service, H'22B8C0

This is the only routine in the application that is still a stub. The
comment at app_service.c put it at 420 instructions of sequencing over "a
further 150 routines in H'23xxxx-H'24xxxx", and its claimed address was
V2's H'2354AE. The V1 address is **H'22B8C0**, settled by H'206020:
main_loop_normal's first call, with key_and_diag, screen_dispatch and
service_tick after it -- all three of which are placed.

It runs from H'22B8C0 to the RTS at H'22BEC2, 398 lines of disassembly, and
makes calls to 49 distinct addresses.

## What it does, in outline

  * publishes nine bytes of module state into the shadow registers at
    H'FFFD3A..H'FFFD47, plus H'0FFFFC and H'0FFFFD;
  * dispatches on H'110CAC, the module's own state: H'EE is "gone", nought
    starts the link up, 2 and 3 hand over to the state machine, 4 is the
    long running state and H'FF is the shutdown;
  * in state 4, asks about fourteen separate request bytes in turn --
    H'110C93, H'110CAA, H'110C94, H'110CCD, H'110C9F, H'110CAF, H'110CC9,
    H'110CB2, H'110CB8, H'110CBB, H'110CBE, H'110CD5, H'110CD6, H'110CD9,
    H'110CD7, H'110CDA, H'110CDB -- and calls whatever each one wants;
  * ends with three unconditional passes (H'228CE2, H'236C82, H'2342DE and
    friends) and a tail on H'FFFF71 bit 0 and H'110C8E bit 4.

## The twenty-six callees that are already here

    H'205FA0  module_unpark                a case names it
    H'20BCA6  draw_rect                    a case names it
    H'21337C  module_fixed_box             a case names it
    H'228584  module_screen_step           a case names it
    H'22867A  module_go_settings           a case names it
    H'228940  module_reset_wait            a case names it
    H'22B4D8  link_send_start              a case names it
    H'22B6BC  link_line_release            a case names it
    H'22BEC4  module_state_machine         a case names it
    H'22CA3E  module_hoop_pictures         a case names it
    H'22CC56  module_hoop_outline          a case names it
    H'22D422  module_panel_blink           a comment names it
    H'22E206  module_colour_step_service   a case names it
    H'230D98  module_cursor_line           a case names it
    H'230EB4  module_send_step             a case names it
    H'231F0C  module_talk_end              a case names it
    H'2327BA  module_buffers_clear         a case names it
    H'23284A  module_state_clear           a case names it
    H'232A6C  sci0_module_init             a case names it
    H'232AD4  itu1_borrow                  a case names it
    H'232B2E  itu1_return                  a case names it
    H'234452  module_running               a comment names it
    H'234CFA  module_lid_check             a comment names it
    H'234FA2  module_design_outline        a case names it
    H'23C972  queue_items_renumber         a comment names it

Three of those claims are wrong and want checking before they are used:
H'23C972 is claimed by queue_items_renumber, and it is a ROM thunk --
JMP @@H'58 -- not an application routine; and H'23284A is claimed by
stitch_reset_current in a comment and by module_state_clear in a case, which
cannot both be right.

## The twenty-three that are not, with how big they are

Nothing in the C mentions any of these addresses. The byte count is to the
first RTS, so it is a floor rather than a measure -- several of them have
early returns.

    H'228CE2    672 bytes
    H'22B584    106 bytes
    H'22CFA6   1148 bytes
    H'22D478     80 bytes
    H'22D642    202 bytes
    H'22D70C    554 bytes
    H'22D9A8    988 bytes
    H'22DF78    654 bytes
    H'22E37C    404 bytes
    H'22E8FE   1318 bytes
    H'22F1EA    384 bytes
    H'22F892    542 bytes
    H'2316A8    222 bytes
    H'232328   1078 bytes
    H'2342DE    228 bytes
    H'234634    540 bytes
    H'234BC2    312 bytes
    H'234E36    320 bytes
    H'235D66    690 bytes
    H'236018    756 bytes
    H'236C82    218 bytes
    H'2370D0    182 bytes

About twelve kilobytes between them, and each will call further routines in
the same region. That is the "150 routines" the old comment meant.

### Eight of the twenty-three are now placed

    H'213896  module_box6_press      box six lit or put back
    H'2316A8  module_colour_blink    the colour pair blinked in state H'07
    H'22B584  link_shut_down         the link torn down
    H'22D478  module_blink_service   the box blinked while H'110C8E bit 5
    H'2342DE  module_present_edge    bit 0 of H'110C8F watched for a change
    H'236018  module_redraw_service  the screen settled, twelve states
    H'236C82  module_count_report    the stitch count sent as message H'0D
    H'2370D0  module_arrows_service  the two arrows put back

Each has cases of its own: 27 between the six that are routines in their own
right, plus 16 on module_redraw_service and 2 on module_box6_press. All pass
except module_redraw_service's states 07 and 08, whose arms wait on the link
and do not return on either side.

Fifteen are left: H'228CE2, H'22CFA6, H'22D642, H'22D70C, H'22D9A8,
H'22DF78, H'22E37C, H'22E8FE, H'22F1EA, H'22F892, H'232328, H'234634,
Seventeen, counting the two arms separately.

## The order to take them in

Smallest first, because each one can have a case of its own the moment it is
placed, and a routine with a case is a routine that stays right:

    H'22D478    80
    H'22B584   106
    H'2370D0   182
    H'236C82   218
    H'2316A8   222
    H'2342DE   228

Those six are the ones under 250 bytes. After them come H'22D642 (202 --
also small), H'2370D0's neighbours, and then the four-hundred-and-up ones.

embroidery_service itself should come LAST: it is the assembly of the parts,
and with every part verified by its own case the driver's own case has one
thing left to be wrong about.

## How it is measured now

Two cases fail on account of the stub, and both are new:

    main_loop_normal          H'206020, four calls, the first is this one
    embroidery_service        H'22B8C0 itself

main_loop_normal's diff is four bytes -- H'110CAC, H'110CAE, H'110CE4,
H'110CE5 -- because the original gets as far as starting the link up and the
stub does not. That is the first state, and it is where the work starts.

## Written since this note was made

H'234850 is `module_stop_message` -- the third of the four message
services, message H'08 with the countdown in H'11EF64.  Its last step
clears bit 5 of H'110C8A, the word the gate in embroidery_service reads
the low half of, and sends a H'07.  Step four does not reload the
countdown, which is the one way it differs from H'234BC2 and H'234E36.

H'2349EC is `module_owner_message` -- message H'05 with a beep, reached
while the owner latch H'110CDB is up.  The countdown is three passes, not
H'46, and the gate is three deep: H'11EF37 down or bit 2 of H'FFFEC1 down
puts the latch down and does nothing; H'110CB2 up holds everything.  The
last step puts the latch and H'11EF37 down together and arms H'110CDE
when H'110CD1 is the second kind of slot and the module has not answered.
