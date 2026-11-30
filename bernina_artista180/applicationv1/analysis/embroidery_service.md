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

    H'22B584    106 bytes
    H'22D478     80 bytes
    H'2316A8    222 bytes
    H'2342DE    228 bytes
    H'234BC2    312 bytes
    H'234E36    320 bytes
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

## All of them are written

Nothing in embroidery_service is a stub any more, and nothing in the whole
of applicationv1 is: `grep -n "^STUB(" app_*.c` finds nothing. The
twenty-three this note started with, and the twenty or so they pulled in
behind them, are all placed.

## The order they were taken in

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

H'22D9A8 is `module_fetch_sequence` and H'22CFA6 is `module_cursor_blink`
-- see the commits; failure_kinds.md has H'22CFA6's uninitialised ER2.

H'22E8FE is `module_grid_service`: the picking grid filled in, nine steps
of H'110CB2 off a jump table at H'22E928, with step H'03 short-circuiting
the whole thing when H'110CDF asks for a redraw. It brought four more:

    H'22F408  module_grid_redraw   the grid redrawn after a colour
                                   boundary moved, and the only caller that
                                   asks module_pick_row for a row out of
                                   the RAM copy at H'0E0100
    H'23275E  module_pattern_clear H'AA bytes at H'100BB8 and H'400 at
                                   H'0FBDF0 wiped
    H'22D598  module_speed_step    two steps of H'110CB9 that step the
                                   caller's own counter when they are done
    H'236D5C  module_name_digits   four bytes of the module's name made
                                   into digits in a local buffer that
                                   nothing reads

Thirty-two cases.

H'235D66 is `module_screen_service`: the screen the module is about to
need, laid out one pass at a time off H'110CA8, with H'11EF20 as the H'46
pass gap every arm leaves behind it and H'11A661 giving a pass away. Six
states and a seventh at H'2D. State H'03 is the odd one: while H'110C9F is
up the gap is set to ONE pass, not H'46, so it comes straight back.

It brought two blocking routines. H'23131C is `module_sew_run`: six states
of H'0FFFF8 run round and round in the one call until the counter reaches
five, with the progress bar on a H'1770 pass cycle and the percentage
stepped once for every time bit 5 of H'110C8D comes back up -- and if the
percentage is already past H'32 when the link goes quiet it is run up to
H'64 first, a label and a bar for every step. H'231280 is
`module_stop_send`: message H'03 with H'115C4F H'0A between two waits that
turn the boot ROM's host service over rather than returning. Neither can
have cases, for the same reason module_bridge_sequence's step one cannot.

Reading state H'04 turned up a real fault in the port: the C's
module_size_show ended with module_area_save, which is V2's. H'228478 ends
at the labels. The call wrote the whole H'4B00 panel store on every pass,
which is what made the case fail -- 4,846 addresses the original never
touched -- and it is gone. H'2281A2 (module_area_show) is the one that
touches the store, and only at its head.

H'232328 is `module_sew_sequence`: two state machines sharing the counter at
H'110CB8, picked apart by H'110CC2. H'07 gives three steps that flash the
colour strip; H'08 and H'09 give eight off a jump table at H'23248A indexed
by H'110CB8 minus one, and a counter of nought or one past eight touches
nothing. It brought H'2281A2, `module_area_show`: module_size_show's third
sibling, with the panel fetched back out of H'0E8B00 first and no
module_area_save at the end. Thirty-four cases between them.

H'22F892 is `module_pick_sequence`: the picking screen brought up in six
steps of H'110CB3, five messages going out in turn with the drawing hung
off the last two. Two helpers came with it -- H'22FAB0
(`module_pick_arrows`) and H'22FC38 (`module_thumbs_draw`, three rows of
five thumbnails from H'110CE2). Reading it also settled two addresses the
C had the wrong way round: H'237038 is module_list_arrow_on, box H'13, and
H'237084 is module_list_arrow_back, box H'12. Sixteen cases, steps H'04 and H'06 included -- they
needed a fillBase that sets the hitbox table up, which is what
failure_kinds.md's corrected entry is about.

H'22DF78 is `module_colours_sequence`: the colour preview built up in five
steps of H'110CAF -- H'01 to H'04, and H'14 as a way in of its own that
fetches the picture back out of H'0ED600 instead. Step four is the loop:
bit 2 of H'110C8E means draw the next colour, bit 3 means the module has
more to say, and it ends when H'11EF44 has caught up with the colour count
in H'110CC1, after which the whole area is dotted out in colour nought --
every other pixel on alternate rows -- put away, and the current colour
drawn over it. It brought H'22E510, `module_colour_track`: the same bitmap
as module_colour_bitmap, but with the colour's number across the top, a
read_pixel before every plot (empty takes colour H'02, occupied takes H'00,
except for the first two colours which take H'02 either way) and the
bounding box kept in the four words at H'115C62, which index nought resets
so the box accumulates across the colours. Twenty cases between them.

H'22D642 is `module_bridge_sequence`, and it brought two more with it:
H'22D936 is `link_bridge_run` and H'22B6D0 is `link_bridge_pass`, both in
app_sci.c because what they are is serial. The bridge wires the two SCI
ports to each other -- a byte off SCI0 goes into SCI1's transmit ring at
H'0FBC0A, a byte off SCI1 into SCI0's at H'0FBC7D -- and does not come back
until it has seen "TrME" go out on both. What it counts is what went OUT,
not what came in, and the byte it expects next is set only when a byte
arrives, from the count the other direction has reached. Two oddities are
faithful: a receive error on either port writes H'21 to SCI1's transmit
register, and the "count is nought" test is a register compare against E6,
which is nought there only because the EXTU.L four instructions above
cleared it.

H'22D642 itself is two steps of H'110CCE off the boot ROM's "confirmed"
thunk at H'23C972. Seven cases cover the arms that return; the two that
reach step one cannot be tested, because step one waits for H'FD in
H'110C96 with no timeout at all.

H'22F1EA is `module_colour_sequence`: the colour change the picking grid
needs before it can page, four steps of H'110CBB, which module_page_back
and module_page_on raise when a colour boundary falls inside the step they
were asked to take. H'110CC0 is H'1B for the far colour and picks the
message byte, the arrow blinked and which of the two paging routines
finishes. It brought two more: H'22F36A is `module_pick_page_copy` (H'0D14
bytes from H'0FC29E, or H'2DC6 further on, to H'0E0100 -- the length is a
constant and the overflow arm above it can never fire) and H'22D4C8 is
`module_arrow_blink` (lit for nine passes of H'11EF40, dim from the tenth,
the counter put back past H'14; H'01 is not a blink but both arrows lit).
Fifteen cases.

H'22D70C is `module_load_sequence`: a new design put on the module in
eight steps of H'110CB4 off a jump table at H'22D734, started on bit 3 of
H'110C8D and kept going while H'110CB4 is up. Step five clears that bit;
step seven puts the counter down, so it runs once. A state above H'07 does
nothing -- the BHI turns back before the table. The record it writes is the
H'12 byte one at H'115A4E, not the H'0C byte one at H'1158FE, and byte H'00
of it is then the index into H'0FBE0C that step four reads the module's own
number out of. Step three asks the whole of module_link_quiet; step four
asks three of its six tests and not the H'21 half. Seventeen cases.

H'22E37C is `module_design_draw`: the bitmap the link left in low RAM --
H'0FFFFA across, H'0FFFFB down, data from H'0FFFFF -- plotted a bit at a
time, centred on the slot's own position (bytes H'07 and H'08 of the H'0C
byte record, scaled by 0.76 and taken off H'73 across and H'9E down).
Noughts are plotted as colour 0, which is how the previous design is rubbed
out in the same pass. Twelve cases, the float arithmetic included.

H'228CE2 is `module_state_readout`: H'110C8A, H'110C8B, H'110C8D and
H'110C8E as four decimal numbers down the right-hand edge, H'14 apart. Bits
6 and 7 of H'FFFEDB held together latch H'110CE8 and draw every pass;
otherwise the latch has to be up and the word at H'110C8A has to have a bit
in it other than bit 8 -- the one bit the chain of BTSTs leaves out -- and
H'11EEBE counts twenty passes from the last change. Fourteen cases.

H'234634 is `module_ready_gate`, and reading it turned up its twin: see
below.

## The two gates, and what module_running is not

H'234452 is not module_running. module_running is H'23443C, the ten bytes
above it -- `H'FFFEC0 is H'04 or H'06`, nothing else, and four routines in
H'2277xx-H'2279xx are all that call it.

H'234452 and H'234634 are four-state nags, and between them they are what
twelve of the C's old `module_running()` and `module_can_talk()` call sites
really wanted. A key handler calls one; a nought back means "not yet, and I
have put a message up", and the handler raises the gate's latch --
H'110CD5 for H'234452, H'110CD6 for H'234634 -- so embroidery_service keeps
turning it over until it answers. A one back means the way is clear, or
that the nag has run its course, in which case the box the press came from
is put back first.

With the machine running and nothing in the way, state H'00 runs straight
through H'01 and H'02 in the one call and answers one. That is why the
port's plain module_running() passed for as long as it did: the two part
company only when the gate does not clear.

H'234452 is the lighter: countdown H'11EF5C, flag H'11EF5E, messages H'03
and H'04. H'234634 adds bit 3 of H'FFFEC1 as a third condition and is the
only one that beeps -- message H'02 with noise H'06 -- with countdown
H'11EF60 and flag H'11EF62.

The ten sites that raise H'110CD5 are module_sizes_job's two keys and the
nine pad directions, which are one routine: H'225E02, H'225E8A, H'225F12,
H'225F9A, H'226022, H'2260A8, H'226130, H'2261B8 and H'226240 are the same
fourteen instructions with the direction in H'115C49, the centre included.
The port had the centre written out separately as module_hoop_centre, with
V2's H'11EEC4 increment and its H'114D6B bit; V1 clears H'11EEC4 outright
and has neither. H'225D62 looks like a tenth and is not -- that one asks
H'110C9C and walks the slot.

The one site that raises H'110CD6 is the key at H'225CD6, where the port
had module_can_talk.
