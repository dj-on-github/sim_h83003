# The three ways a case fails, and the week one of them spent hidden

`compare_routines` boots both images, calls the routine on each, and
compares the return register and every changed byte. A case that does not
pass did not necessarily disagree. There are three outcomes, and for a week
this tree's tally added two of them together and got the work list wrong.

## mismatch -- 1362 cases

Both images returned and the bytes differ. The ordinary failure, and the
only one worth reading a diff for.

## "the rebuild did not return" -- 70 cases, 29 routines

The C hangs where the original returned. It never reaches its `rts`, so the
case has no verdict at all, only a step budget spent. This is the worst kind
of failure in the tree: a mismatch tells you which byte is wrong, a hang
tells you nothing except that control never came back.

Where they are:

      22  module_sew_step          every case, all of them
       5  screen_body_03
       4  module_colour_run
       3  first_item_of_category, screen_body_10
       2  demo_screen_step, help_page_draw, screen_body_0E, screen_body_19,
          screen_body_33, screen_body_35, screen_body_39, screen_body_42,
          screen_body_46
       1  module_colour_back, module_measure_second, module_pick_screen,
          module_pick_screen_b, module_sew_screen, pattern_reset_current,
          screen_body_09, screen_body_11, screen_body_17, screen_body_18,
          screen_body_29, screen_body_2E, screen_body_34, screen_body_36,
          screen_body_3D

`module_sew_step` is the whole of it: 22 cases, no passes, no mismatches,
nothing but hangs. It was being quoted as one of the four worst-looking
routines in the tree *and* excluded from the work list, both for the same
wrong reason.

A further 19 cases hang in BOTH images -- module_sew_screen 10,
screen_body_30 4, module_colour_run 2, screen_body_41 2, display_init 1.
Those are counted with the group below, because a C that loops where the
original loops may well be right; there is no way to tell from a case whose
original never returns either.

## "the original did not return" -- 166 cases, 14 routines of their own

The ORIGINAL image's routine does not come back inside the case's own step
budget. The case cannot pass whatever the C does, so it is not work. 131 of
the 166 are in fourteen routines that fail this way and no other, which are
the ones to leave off the list:

      49  module_sizes_screen
      32  module_run_control
      29  module_run_fetch
       5  link_wait_idle
       3  sew_mode_arbitrate, module_measure_first
       2  display_refresh_tick, queue_items_renumber
       1  display_init, queue_entry_unpack, module_switches_toggle,
          module_switches_stop, module_switches_ask_12, module_switches_ask_13

The other 35 are scattered through routines that have real failures too --
module_sew_screen 13, hoop_move_screen 3, module_colour_back 2,
module_colour_run 2 and so on -- and those routines stay on the list for
their mismatches.

These are screen and run loops that only leave through a touch or a link
reply the case never supplies. Fixing them means fixing the case setup --
giving the loop its exit -- not the C. Until then those three large ones,
110 cases between them, are measuring nothing.

## Why an original stops coming back: there is no module on the link

For one group of these the cause is now exact rather than "a loop with no
exit". `module_send_0B` (H'231E98) waits twice: once for the link to be
quiet, sends message H'0B, and waits again. The second wait needs
H'110C8E bit 0 clear, and `link_send_start` sets that bit for a message H'03
and only an arriving frame clears it. The harness boots one machine; nothing
answers the link. So every case whose routine reaches that send stops there,
in both images, for ever.

That is all 29 `module_run_fetch` cases (they call V1's real
`module_sew_step`, which sends H'0B first thing) and all 5 of
`module_sew_step`'s own. Both images hang at the same instruction, which is
the strongest agreement the harness can report about this routine and still
counts as a failure.

Making these runnable means answering the link -- a module stub in the
simulator -- not changing the C. Until there is one, a routine that sends a
message cannot be tested here, and that is a property of the harness worth
knowing before reading the next hang as a bug.

## How they got confused

The two "did not return" messages differ by one word. The tally matched the
shared tail, `did not return`, and filed both under "the step cap", a label
that says there is nothing to fix. So 70 hanging-C cases were reported as
cap artefacts, and `module_sew_step` was kept off the work list for a week.
`tools/tally.py` now matches each message whole.

## And the cap was never the cause

The cap had its own story, which was also wrong. It was described as costing
159 cases across eighteen routines. Measured against an uncapped run:

                            CAP=10M      no cap
      pass                     3742        3745
      original never returned   169         166

Three cases in 5343. The 348 cases carrying 400,000,000 steps from the V2
spec do not need them; the ones that run out of budget run out of the
*spec's* budget, not the cap's. The cap stays on because it is nearly free
and saves two hours, but nothing in this tree is cap-blocked.

Both mistakes have the same shape: a figure restated from memory often
enough to sound measured. The arithmetic was never done until it was.

## A fourth kind: the two images differ before the case starts

Added once `tool/case_state_diff.dart` existed. It boots both images, lays
the case's own `seed` and `fill` over them, and reports the bytes that are
already different -- which no other tool in the tree could see, because
they all start their trace at the routine under test.

Two sources, and only one of them is work.

### Boot drift -- was 97 bytes, now nought

The two boots left different values in application RAM. Every one of them
traced back to `stitch_begin` and `queue_entry_unpack` being swapped: the
routine that sets the stitch window up was not in the build, so the rebuild
reached `sew_variant_load` before `stitch_variants_build` and copied a
variant row that had not been written yet. Outside the boot stack
(H'11FF90..H'11FFFF, which is scratch either way) the drift is now nought.

`tool/boot_writes.dart` is what names the routine: it runs the boot itself
and reports every write into a range with the program counter that made it.

### A fixture pointer into the application's own code -- not work

`panel_marks_screen (the first pass, strip 2)` and `(strip 3)` fail because
the strip list the case hands them carries a picture pointer of H'210031.
That is inside the application, which is the one region of the two images
that is *supposed* to be different -- 503 of the 512 bytes at H'210000
differ. Both sides decode the bitmap correctly and draw different pixels,
and no change to the C can make them agree. The other five strips carry
real pointers and pass.

The same shape, read the other way, was real: `pattern_strip_restore`'s
seven cases hand the picker a catalogue pointer of nought, so the thumbnail
header gives a negative top edge, so `bitmap_draw_mirrored` writes rows past
H'333 and reads them back. That found `read_pixel` truncating its row offset
where `plot_pixel` did not. A degenerate fixture is not by itself a reason
to stop reading.

### A buffer the original overruns -- not work

Six cases: `panel_strips_drop_4e`'s two, and `panel_marks_screen`'s
"accepted, H'45 dropped", "accepted, H'45 both ways" and "take out, a key no
box on offer carries".

The buffer is the `u8 buf[0x22]` these routines copy a strip list into.
`list_delete` shifts the list down by one word with `mem_copy`, and the
length comes from the list's own count word -- which on these inputs is
garbage, so the length is H'FFFE. `trace_stack` catches it on both sides at
once: `mem_copy(H'11AFAC, H'11AFAE, H'FFFE)`. SIXTY-FIVE KILOBYTES move,
out of the buffer and across everything above it.

Both builds overrun by the same amount, and the overrun is faithful. What
differs is what it copies and where it lands:

  * H'11FF00..H'11FFFF is the boot's own stack, and the two images leave 69
    of its last 128 bytes different -- that is the only region outside the
    application where boot drift remains, and it is not application state.
  * the frame the buffer sits in is at H'FFF5D4 in the original and six
    bytes along in the rebuild, because gcc's frame layout is not the
    original's.

Nothing in the C decides either. The `exclude` mechanism could hide them --
seventeen cases already exclude H'11FF00:H'0100 for the first reason -- but
an exclude over live stack would hide real differences too, so they are left
failing and counted here instead.

### A local the original reads before it writes -- not work

`sew_settings_screen` hands `message_show_held` its second local on the path
where `touch_hit` answers H'02 and `screen_leave_check` then answers H'03.
Nothing on that path has written it. H'218490 reads @(H'0002,ER7) and the
original does the same thing with the same slot, so the C leaves the local
uninitialised on purpose -- the comment on the routine says so, and
`variant_screen` and `picture_choice_screen` carry the same note.

What lands in that slot is whatever the frame held, and gcc's frame is not
the original's: the original hands over H'403C where the rebuild hands over
H'5888. `message_show_held` then writes H'115896 and lights a box at that
index, so each case shows four differences -- the word, and one state byte
in each build at a different wild address.

Three of `screen_body_2B`'s cases are in this class: the three that lay the
screen out. Their two siblings were brought out of it by giving the fill a
panel with no key down, which makes `key_scan` leave H'11A6C6 at KEY_NONE
and `screen_leave_check` answer H'02 -- that closes the path rather than
hiding it. The three that remain reach it through the laying-out arm and are
left failing and counted here.

### What this section used to say about scan_items -- WRONG

It said scan_items' one case could not pass because the original stores an
offset from H'119E48 in H'11A650 and the C stores an absolute address. Both
halves were wrong. The original stores an absolute address, and the junk in
its top half is an OVERRUN: the second list is long enough to write an item
index over H'11A650, its own pointer, and V1's stores re-read the base from
that pointer every time, so from then on they land somewhere else. The C
held the base in a local and did not follow. One `list_base(slot)` later the
case passes, and so does display_init, which calls it.

A degenerate-looking case is not a reason to stop reading.

### The step cap, not a hang -- "uncapped": true

Six cases wait out the module link's one-second delays: `module_hoop_home`'s
three, `module_hoop_leave`'s three, and three of `hoop_nudge_screen`'s. They
take about 8.8 million steps on the original side and about 11.0 million on
the rebuilt one -- gcc's code for the same waiting loop is some twenty-four
per cent longer -- and the default cap of ten million lands between the two.
So the original returns, the rebuild is stopped mid-delay, and the tally
calls it a hang in the C.

They were read as a regression once, and bisecting four commits backwards
found them failing at every one of them, because nothing about them had
changed: the last full run before them had simply been made with a larger
cap. The measurement that settles it is `CAP=0 tools/check.sh <name>`, which
passes all nine in about a minute.

`compare_routines` now takes `"uncapped": true` on a case, which exempts it
from `--cap-steps` and nothing else, and those nine carry it. The rule for
putting it on a case is the same rule check.sh's own header gives: measure
with CAP=0 first. A case that fails uncapped is a bug, and the flag would
hide it behind a long run rather than a short one.

### A case whose own fill makes the original run away -- WRONG, and fixed

This section used to say that `module_pick_sequence`'s steps H'04 and H'06
could not have whole-arm cases: both failed with neither side returning, the
original burning 21 million steps inside bitmap_draw and then 376 million in
the boot ROM, and the diagnosis was that the transmit interrupt interleaved
with the drawing and the two ISRs walked over what bitmap_draw was reading.
The two cases were dropped.

The diagnosis was wrong and the cases are back. What was missing was a
`fillBase`. A case with no fillBase starts from the booted state, where the
hitbox table pointer at H'11A672 holds whatever the boot left -- so the four
arrow blits read their rectangles out of whatever is at that address, and
the original's bitmap_draw runs away on the RLE stream it finds. Giving the
two cases `"fillBase": "f154"`, which is the base `module_colours_show`'s
own cases use and which sets the table up, makes both pass: 12,918 steps and
51,223.

The same thing had `module_sew_sequence`'s three colour-strip arms hanging on
both sides, and the same one-line fix settled all three.

The lesson, and it cost a wrong entry in this file: a case that reaches
hitbox_blit, hitbox_fill or hitbox_paint needs a fillBase that sets up
H'11A672. "Neither side returns" in a drawing routine is a reason to look at
the case's own setup before it is a reason to look at the port.

### An uninitialised register in the original -- excluded, and measured

`module_cursor_blink` (H'22CFA6) saves the H'19 by H'19 square under the
cursor into the buffer at H'0F2100 before it draws, and the first of its two
saves -- H'22D19C -- takes its coordinates from R2 and E2, which the routine
has not written yet. ER2 is pushed on entry and nothing touches it before
that call, so what the original saves is a square at whatever position the
CALLER left in ER2. R2 and E2 are written four instructions later, at
H'22D1E0.

The C uses the position it is about to draw at, which is what the save is
for, and which is what the second save at H'22D29A writes over the first
with on every pass where the cursor moved.

Measured: with the harness entering the routine directly, the original's
garbage save lands in H'0F1E6A..H'0F20EE -- forty-five bytes, all of them
just BELOW the buffer -- and nothing else differs. The real save, which goes
to H'0F2100 plus about H'2900, matches byte for byte. So the fourteen cases
carry `"exclude": ["0F1C00:600"]`, which covers the garbage and nothing
that is meant to be written. Everything the routine is for -- the cursor
lines in H'40000, the two offsets at H'115C5E, the remembered position at
H'11EF2C and the counter at H'11EF3A -- is compared as usual.

This is not the overrun class above: there both builds overrun by the same
amount and the exclude would have hidden live stack. Here the original
writes somewhere the C cannot be made to write, because where it writes is
not a function of anything the C has.

## A fill of "ADDR:2" repeats one BYTE -- it does not write a word

composeFill turns `"ADDR:LEN": "VAL"` into LEN byte writes of hex(VAL), so
`"11EE8E:2": "0005"` puts H'05 in both bytes and the word reads H'0505, not
H'0005. A case written that way does not set up what its name says.

It showed up on queue_settings_track, whose twelve "something moved" arms
compare a live byte against a saved word at H'11EE8E..H'11EEA4. Eight cases
all ran in thirty-eight steps and the four new per-field ones did too: with
the saved words holding H'0505 and H'0000, the first comparison always
differed and the first arm always fired, so eleven of the twelve arms had
never run. Writing the two bytes separately -- `"11EE8E:1": "00"` and
`"11EE8F:1": "05"` -- gave each arm its own step count and left "nothing
moved at all" writing nothing, which is what it should do.

The same slip was in bar_needle's five mark cases (H'119E1A onwards); fixed
the same way, and "bar_needle 20->20" now writes nothing.

One is left on purpose: `"11A6C0:2": "1234"` in eighty-seven of the fill
bases, which 2078 cases use. The byte there is a marker a routine is not
supposed to overwrite, and H'3434 serves that as well as H'1234 would, so
it is not worth re-running 2078 cases to change it.

## A case that cannot reach the arm it is named after

Most of what was left to find was not wrong code: it was code no case had
ever run. Four ways a case silently tests nothing, each of which hid a real
difference until it was closed:

**The box is outside the range the screen scans.** touch_hit(first, last)
walks box `i` at table + H'12 i, and the value's low byte is at H'12 i + 9.
Forty of queue_edit_screen's forty-eight cases set H'0E50CF, which is box
H'0B, where the screen scans H'0E to H'11 -- so every one of them stopped at
the hit test. Checking each screen's touch_hit range against the boxes its
cases write finds these.

**The value is V2's.** The panel keys, the screen numbers, the message
numbers and the box values all carry a shift from V2 (+5 almost everywhere,
+9 for messages H'40 to H'49). A case that presses V2's number lands on the
default arm and passes, because both sides do nothing. needle_choice_screen
pressed H'83..H'87 where V1's positions are H'25..H'29; panel_switch had
seven V2 keys with cases and six V1 keys without; ten routines had cases on
H'77, V2's clear key, and none on V1's H'7C. The signature is mechanical:
the case's value is not one the routine's switch claims, and value+5 or
value+9 is.

**The selector is not the byte the routine reads.** pedal_scan reads the
ADC MIRROR at H'1158F7, not the converter; isr_motor_4_body's state-1 arm
compares H'119DFD, not H'119DFE. A case that sets the wrong byte takes one
path for every value it tries, and the step counts give it away: if twelve
cases named after twelve arms all run in the same number of steps, none of
them reached its arm.

**The gate in front of the arm is shut.** stitch_next_or_variant's four
cases left bit 7 of H'110D07 down, so all four took the "fetch the next
stitch" way out; module_hoop_screen's fifty pressed every box with the
module not homed, so most arms turned back at module_home_request. Opening
the gate is usually one more fill key.

The three measures that find all four: compare each routine's switch
constants against the values its cases produce; look for cases whose value
is V2's by the +5/+9 test; and read the step counts a passing run prints --
coverage.dart --partial puts the same question as "how much of this routine
has never run".

## Each side writing its own frame, six bytes apart

RoutineComparer already leaves out the H'2000 below the stack pointer, and
says why: the two sides push different things in different orders. Two
routines wrote ABOVE it instead -- panel_strips_drop_4e at H'FFF66E and
H'FFF672 against the rebuild's H'FFF674 and H'FFF678, four zeros either way,
and panel_marks_screen's "accepted, H'45 dropped" the same six bytes apart
at H'FFF65A. Both run rom_flash_write, which is the ROM's own routine and
uses the space above the caller's frame; the C's frame sits six bytes higher
than V1's, so each side zeroes its own copy of the same buffer.

They carry a per-case "exclude" for the range now. That is the harness
saying what it already says about the frame below: a difference in where a
routine's own locals live is not a difference in what it does. The exclude
is written narrow -- H'30 bytes, or H'80 for the one that lands in the
machine's own stack at H'11FF80 -- so a write anywhere else in that region
would still be caught.

screen_body_2B is not of this kind and keeps no exclude: sew_settings_screen
reaches message_show_held with an uninitialised [index], which is what the
original does, and the value that index happens to hold goes into H'115896
and picks the box hitbox_set_state paints. V1's frame holds H'403C there and
gcc's holds H'5888, so the two write different latches and paint different
boxes. There is nothing to exclude, because the addresses the garbage picks
out are real ones.

## What the two images store, compared without running anything

tools/storeaudit.py reads V1's code and the C's text and compares the set of
absolute addresses each routine writes to. It is the static complement of
the harness: the harness answers for the paths its cases reach, and this
answers for the paths they do not, which is most of them.

It found two differences, both in live routines and neither reachable by any
case at the time: module_turn_screen reading H'114D6E to choose between H'0A
and H'01 where V1 writes H'01 flat, and config_block_check writing H'08 to
H'57B0F3 where V1's arm goes straight from H'57FF8E to H'57FF90.

Re-run after this session's edits it found two more, both of them a line the
port dropped rather than a line it carried:

  * `queue_step_flags_clear` and `queue_step_flags_last` are FOUR bit
    operations each in V1, not three -- bit 5 of H'FFFEC4 comes down between
    the two H'110D0A bits, which is the third of the four BCLRs at
    H'201908, H'201912, H'20191C and H'201926. The other two routines of
    the family, queue_step_flags_first and queue_flags_group_end, already
    had it. No case caught it because the boot leaves that bit down and a
    BCLR on a bit already down changes no byte -- which is the general
    shape of what this tool finds and the harness cannot.
  * `pedal_scan`'s gate writes a flag either way: bit 6 of H'110D0A goes up
    at H'206DC0 when the zone is held back and down at H'206DCC when it is
    going to be published. The port had neither store. Reading the arm for
    that also settled a second difference: the C turned a zone of 1 into 3
    when bit 0 of H'FFFEC4 was up, and V1 has no such test -- H'206DEE is
    the one store and nothing in front of it.

Two improvements to the tool came out of reading its false reports, because
twenty of twenty-six were the same two shapes:

  * A **static helper** is nearly always a false report, and for one reason:
    its header comment names the address, or the two addresses, it was
    factored OUT of, so the walk compares V1's whole caller against the
    piece of it the helper holds, and every store the caller makes outside
    the helper reads as dropped. knob_track, picture_choice,
    main_menu_goto, module_wait_reset, stitch_stop_ask, tick_settle_FA and
    the five i2c routines were all this. They are now listed last and
    marked rather than mixed in with the rest.
  * A **macro that is a bare address**, used as REG16(PICK4_STATE), read as
    no store at all: the name sits inside the REG16 parentheses rather than
    on the left of the assignment. That alone accounted for six reports
    across the three pickers. The tool now resolves that form too.

What is left is six, of which the four that are not static are each a
documented factoring -- module_slot_changed's five-times-called snapshot,
panel_selection_check's selection_group_start, link_bridge_pass's
link_line_release, and stitch_variants_build's register-built H'0E0014,
which is the example in the tool's own header. It is worth re-running after
any change that moves a store, and worth reading line by line when it is.

## The arm no case runs, and the figure that hid it

A case that passes says the C agrees with V1 on the path that case took. It
says nothing at all about an arm no case enters, and an arm no case enters
is exactly where a V2 leftover lives on: nothing executes it, so nothing
ever disagrees with it. The whole of this tree's work list has been "which
cases fail"; the other half of the question is "which code has never run",
and until now the tool that answered it was lying.

`tool/coverage.dart` marked the byte the program counter sat on and nothing
else. An H8 instruction is two to ten bytes, so a routine whose every arm
ran still read as a fifth covered, and `--partial`'s ratios ranked the tree
by average instruction length rather than by anything to do with coverage.
module_state_machine's "309 of 1728 bytes" was 309 instructions in a
1728-byte span. It now marks the whole extent of each instruction, taken
from the disassembler, and the same routine reads 1054 of 1728 -- which is
a figure you can act on.

`--map NAME` then lists the runs of addresses inside one routine that no
case executed, longest first, and `tools/armgaps.py` wraps it so that only
that routine's own cases run: seconds rather than the hour a whole-spec
coverage run costs. Two things to know about reading its output:

  * A run's address is the first byte no case reached, which is an
    instruction boundary only when the run starts where a branch landed.
    Disassemble it before believing you know which arm it is.
  * The step cap is part of the answer. Marking stops when the budget
    does, so a case that has not finished leaves every address after its
    last call reading as never run, which looks exactly like an untested
    arm. screen_body_3A read 266 of 336 bytes under a four-million cap
    and 336 of 336 under twenty million: its one case costs seven
    million steps drawing a whole screen. tools/armgaps.py now asks for
    twenty million by default; the whole-spec runs are cheaper per case
    and ask for less, so their figures are a floor rather than a
    measurement.
  * A case belongs to a routine in two ways: it calls it by symbol, or it
    is NAMED after it and enters through something else. Every screen body
    is in the second group -- gcc inlines the body into screen_dispatch --
    so armgaps matches on both.

Four routines taken through it so far, and what each gap turned out to be:

      module_state_machine   1054 -> 1268 of 1728.  Three arms: state H'09's
                             four H'110CB0 sub-steps and the eight ways out
                             of its second half, state H'0A itself, and
                             state H'07's minutes label.  The seven cases
                             called "state A" left H'110C98 at nought and
                             had been running state 0 all along.
      status_bar_refresh      914 -> 982 of 982.  The "nothing has changed"
                             chain: every case differed at the first of the
                             four cached values, so the other three had
                             never been compared.
      stitch_fetch_next      1274 -> 1354 of 1354.  Five of the eight limit
                             marks H'38..H'3F, the two-in-the-run tail, and
                             four of the twelve window wraps -- a wrap only
                             fires for one window length, so each needed its
                             own H'110CF4.
      main_motor_service      792 of 792 already.  Nothing to do.

Every one of the thirty-two cases added for those gaps passed first time,
which is the expected result and not a reason to skip the exercise: the
thirty-two arms were unverified before and are verified now. What the
exercise cannot reach is an arm behind a wait for the module -- state H'0B's
tail past the H'115C70 sentinel is 458 bytes that no case can enter, because
only the SCI reply handler writes that word and a case runs with interrupts
masked. Those are read against the original instead, and the C says so at
the line where the cases stop.

## "The original did not return" is sometimes just the budget

Of the 84 cases whose original did not come back in the last full run, 16
were not loops at all. `link_wait_idle` gives up after H'64 passes of
link_delay(H'32), which is 8.8 million steps on the original and 11.0
million on the rebuild; the default limit is 8 million and `--cap-steps`
only lowers it. So every case that waits the link out was being counted as
"measuring nothing" when it measures fine.

`tool/hang_profile.dart --side original --steps 60000000` answers it one
case at a time: either a step count or "still running". Sixteen cases
returned -- the five link_wait_idle ones, the eight pad directions,
hoop_move_screen's three and the four module_switches_* -- and now carry
`"steps": 20000000` with `"uncapped": true`, which is the mechanism that
was already there for six cases of the same kind. The rest are real: nine
screen bodies, module_sew_step, module_colour_run, module_colour_back,
module_measure_first and module_sew_screen are still running at sixty
million, and those are the loops that need a touch or a link reply the
harness does not supply.

Worth doing again after any change to a delay: "did not return" and "will
never return" look identical in the tally and want opposite work.

## A case that sets a byte the routine writes before it reads it

screen_action carried 178 cases, and not one of them had ever reached the
help dispatch. Every one set H'115887, the screen the help is being asked
about -- and screen_action's fourth statement is

    if (from != 0x08 && from != 0x3E) screen_remember(0x04);

which copies H'115883 into H'115887. So the switch always saw H'115883's
value, the cases' H'115887 was gone before it was read, and 178 cases
measured one arm of a sixteen-way dispatch between them.

Nothing about that shows up in a run. The cases pass, because the C does
the same pointless thing as the original; coverage is what says so, and it
said screen_action ran 449 of its 464 bytes with every help arm among the
missing. Rewritten against H'115883, the same sixty-two cases take it to
464 of 464 and help_pick to 142 of 142.

The general shape is worth watching for, because it is invisible from the
case file: a case sets the byte the routine's own name is about, the
routine derives that byte from another one first, and the case is a
different test from the one it is called. Two ways to notice it --

  * coverage. An arm no case reaches is the symptom; the cause is often
    this.
  * the step count. A case that turns back early is cheap, and a screen's
    press handler that costs the same forty steps for sixteen different
    values is not reaching sixteen different arms.

## A byte compared with itself

`if (REG8(0x00110CF8UL) >= REG8(0x00110CF8UL))` in needle_stop_service, in
both of its arms. The test is always true, so the gate let everything
through; V1 compares H'110CF8 with H'110CFB, at H'201FE0 and H'20202E.

It is the comparison counterpart of the `x = x` self-assignment
halftrans.py already looks for, and it has the same cause: the port
mapped two different V2 addresses onto the same V1 one. Worth a grep after
any address work, because neither the compiler nor a passing case will say
anything about it:

    REG(8|16|32)\(\s*(0x[0-9A-Fa-f]+UL)\s*\)\s*(==|!=|<=|>=|<|>)\s*REG\1\(\s*\2\s*\)

Across the tree that finds two: the two in needle_stop_service, now fixed,
and one in queue_step_or_stop -- which is the same conjunction, has no
caller, and whose claimed address is variant_step's. The self-ASSIGNMENT
form finds three more, all in routines already marked unreachable, where
the note above each one says so.

## Two peripheral inputs the coverage tool was not setting

tool/compare_routines.dart puts a case's `analog` into the ADC model and
its `serial` into the SCI model, because seeding either result register
through memory is no good -- the models hold those registers and overwrite
them. tool/coverage.dart did neither, so any case that asks for a reading
or a received byte ran a different path under the coverage tool than under
the comparison, and its arm read as never covered. Both are set now.

And a third, which neither tool had: `reading`, a conversion that has
already FINISHED. The whole adc_read_sensor_* family starts the next
channel and returns the PREVIOUS channel's answer, so setting the pin with
`analog` does nothing for it -- the result register was filled before the
pin moved. `"reading": {"2": "60"}` puts H'60 into channel 2's result
register through the model, which is the only way to give those routines a
value. adc_read_sensor_b goes from 94 to 120 of 120 bytes with it, and its
H'4C-to-H'96 window is tested at both ends for the first time.

## A countdown only the millisecond handler moves

foot_zero sets H'110D2E to H'01F4 and spins until it goes negative. The
millisecond handler is what decrements it, a case runs with interrupts
masked, and so the routine never comes back -- on either side. The same
shape stops service_motor_home and, through foot_zero,
service_foot_calibrate, which reads 4 of its 48 bytes because its first
call never returns.

There is no case-level fix for this one: the harness would have to run the
timer handler while the routine spins, which is a simulator feature rather
than a case. It is the third of the three shapes that cost a routine its
coverage without costing it a failing case -- the other two being the wait
for a module that is not there and the arm behind an uninitialised local.

## A case with no boot, and a pointer that has not been filled in yet

Four cases on display_init, two of them failing on the same two bytes:

    H'11A6C1: original 01, rebuild 3D
    H'11AEDF: original 01, rebuild 3D

which is `first_item_of_category(0x02, MENU_LIST)` -- the original
answering 1, which is what that routine returns when it finds nothing,
and the rebuild answering H'3D. Nine cases on first_item_of_category with
a hand-built list, and three on scan_items running the whole four-list
walk, all under H'AA, H'B4 and a configuration that is neither, agree;
tool/case_state_diff says the two sides are level over the list, over
H'110D1E and over H'57FF80. The two routines agree in isolation and the
inputs agree.

The cause is the case, and it is one worth knowing: `"boot"` defaults to
NOUGHT, and display_init's cases had no `boot` key. So the machine is at
reset, H'110D1E -- the item table's pointer -- is H'FFFFFFFF as it stands
in the image, and the walk reads records at H'FFFFFFFF plus H'18 times the
index. That wraps into the on-chip registers and RAM, where the two sides
genuinely differ, and the categories it finds there are whatever each
build left behind.

With `"boot": 1900000`, the same value every other case in the file uses,
all four pass.

The general shape: a case whose routine reads a table through a POINTER
needs the boot that fills the pointer in, and nothing says so when it does
not have one. It is not enough for the two sides to start level -- they
did, at H'FFFFFFFF -- because what the pointer reaches may be the code
region, where they differ for good reason. Two things to check when a case
disagrees on a value that comes out of a table:

  * does the case have a `boot`, and is it the file's usual one?
  * where does the pointer actually point? tool/peek on both images at
    the pointer's address, after the case's own boot count, answers it in
    one line.

## A fill the bus throws away: 111 cases setting one byte between them

The receive interrupt had a hundred and eight cases, every one of them
naming the byte that had arrived:

    "FFFFB5:1": "5A"

H'FFFFB5 is SCI0's receive data register, and it is READ-ONLY to the CPU.
The write goes to the serial model, which drops it and then puts its own
value back into memory, so the fill sets nothing at all: the handler reads
whatever the boot left there, which is H'00. Three more cases on the error
interrupt named it with H'0F, H'1F and H'07 -- the three bit counts whose
whole point is to be told apart -- and all three tested H'00.

Nothing in tools/check.sh can see this. BOTH sides read the same wrong
byte, so the case passes, and it passes for the same reason every time: it
is a real comparison of a path neither side was supposed to be on. What
gave it away was tool/coverage.dart: the arm that answers H'AA to a right
checksum read as never run, with a case named "state 2, the checksum
right" sitting in the file. The checksum could not be right, because the
byte the case put in was not the byte the handler read.

The same goes for H'FFFFB4, the status register, whose flags a CPU write
can only CLEAR. One case asked for a framing error with `"FFFFB4:1": "30"`
and got no error.

tool/deadseed.dart is the general check. It boots a machine the way a case
does and, for every address any case names, writes all-noughts and then
all-ones through the CPU's own write:

    dart run tool/deadseed.dart bernina_artista180/applicationv1/routines.json

Where the two reads agree, nothing a case writes there sticks. Six
addresses in this tree are in that state and sixteen more take only part
of a write -- the timer's reserved bits, mostly, which is not a fault.

The four keys that DO reach a device are in `CaseInputs` in
lib/routine_compare.dart, which is now the one copy of the rule, read by
the comparer, the coverage tool and the five trace tools alike:

    "analog":  {"0": "VV"}   the voltage on an A/D pin
    "reading": {"0": "VV"}   a conversion that has already finished
    "serial":  {"0": "VV"}   the byte that has arrived
    "ssr":     {"0": "VV"}   the serial status flags, errors included

They are applied twice: once when the machine is prepared and again after
the seeds, because a seed is a write and a blanket one undoes them -- the
fill that zeroes the whole serial register block ends at H'FFFFB4, so an
"ssr" asking for a framing error would have had it cleared a moment later.

What it was hiding, once the 111 cases were telling the truth: nothing in
the handler itself, which passed every one of them unchanged. The arms it
opened up were another matter. rx_msg_07 and rx_blk_sub6 carried V2's test
of bit 5 of H'110C8F, which raises the length from eight to twelve; V1 has
no such test, and H'22A8BA and H'22B0C2 are the same five instructions
with the store straight after. Two new cases found it in a minute. Forty
more cases took the three interrupt bodies and the six block helpers from
44-of-62 and 12-of-30 to every byte.

The general shape: a case that names a device register may be setting
nothing, and it will not fail. Run tool/deadseed.dart over a spec before
believing a figure that came out of a case family which drives a
peripheral.

## The nine "just arrived" screen bodies, and what they are really doing

Nine screen bodies have their whole lay-out block -- the arm behind
`H'11A661 != 0`, which is the pass that draws the screen from scratch --
reading as never run, and their cases fail as "the original did not return"
on both sides. screen_body_30 is the biggest at a hundred and ninety-four
bytes, screen_body_18 a hundred and forty-eight, screen_body_03 and
screen_body_02 eighty-four and sixty-four.

They do NOT hang. tool/hang_profile.dart on screen_body_30's case, with
--side both and a budget of four hundred million steps, has both images
still running and both of them in the drawing primitives:

    rebuilt   96.3%  _service_hook    2.7% _mem_fill   0.6% _plot_pixel
    original  94.4%  H'20C500..       4.9% H'20D900..

with the stack

    _screen_body_30 _hitbox_fill_from_list _hitbox_set_state
    _hitbox_face _draw_rect _draw_hline _mem_fill _service_hook

and on screen_body_18's, with the three box lists zeroed,

    70.1% _bitmap_draw   24.4% _rle_step   3.2% _service_hook

under _hitbox_fill_from_list. So the cost is a run-length picture being
unpacked over an area far larger than any box, which is what a bitmap
pointer that has not been set up looks like: the case leaves whichever
longword the drawing reaches as whatever the boot left, and both sides
then unpack the same rubbish for as long as the budget lasts.

Two attempts at making the lay-out cheap did not work, and both are worth
knowing about:

  * zeroing the three box lists (H'119E48, H'111734, H'11171A) and the
    icon table at H'1115CE. An empty list ought to put every box into the
    grey arm and draw nothing, and the figures came down -- service_hook
    stopped dominating -- but bitmap_draw still ran away.
  * putting every box into style H'04, which is the one
    hitbox_fill_from_list does not draw a bitmap for. hitbox_reset_all
    runs first and puts the styles back, so this sets nothing.

### What unlocked one of them, and why the first try failed

screen_body_18 now runs all 502 of its bytes and its lay-out case passes.
The sink was the pattern branch of hitbox_fill_from_list, which takes the
bitmap from ITEM_TABLE + H'18 * pattern + 8 -- a longword nobody had set
up -- so an EMPTY list, where every box falls into the grey arm and
nothing is drawn, makes the whole block cheap.

The first attempt at that did nothing, and the reason is a property of the
fills worth knowing: every base sets its lists up BYTE BY BYTE after its
own blanket zero. f427 has

    119E48:40  00        <- the blanket
    ...
    119E49:1   14        <- the length, twenty
    119E4A:1   00
    119E4B:1   02        <- the entries
    ...

and composeFill keeps a key the base already has IN ITS PLACE. So adding
`119E48:40` again to a case replaces the blanket where it stands, near the
front, and the per-byte set-up after it puts the list straight back. The
key has to be one the base does NOT have, so that it lands at the END:

    "119E48:2A": "00"

A width the base never uses is enough, and the case is self-explaining.

### All of them, in the end: the descriptor block's fourth longword

Every lay-out begins by copying FOUR longwords from a fixed address into
H'11A666, and the fourth of them lands on H'11A672 -- the hitbox table
pointer. The bases zero the source block, so the pointer went to address
NOUGHT; every box then read its geometry out of the vector table, and
hitbox_rect_inset turned a box of (0,0,0,0) into

    draw_rect(0 + 2, 0 + 2, 0 - 2, 0 - 2, LCD_FRAME_A, colour, 1)

which is draw_rect(2, 2, H'FFFE, H'FFFE) with the fill flag up: sixty-five
thousand rows of sixteen thousand bytes. Both images do it, so the case
fails as "neither returned" and says nothing about either.

The recipe, and it is now applied to every "just arrived" case in the file:

  * the pointer at the SOURCE: four `:01` keys at src + H'0C putting
    H'000E2000 there;
  * a count and a small valid geometry for every box of that table --
    (0, 0, 8, 8) is enough, and NOT (0,0,0,0), which is the degenerate
    box the inset underflows on;
  * the box lists emptied, so nothing is drawn through a bitmap pointer
    nobody set up.

Sixty-six cases went from failing to passing, and sixty-four of the
sixty-five screen bodies now run every byte they have from their own
cases. The three that remain failing are screen_body_2B's, which are the
tree's one real disagreement and nothing to do with this.

### The same box, found seven more times

The recipe is not only for screen bodies. Any case whose routine paints a
box is at risk, because a box of (0,0,0,0) is what the boot leaves and
hitbox_rect_inset turns it into draw_rect(2, 2, H'FFFE, H'FFFE).

  * module_busy_message, module_lid_message, module_owner_message and
    module_stop_message each had a "taken down on state 08" case that
    neither side returned from. State H'08 lights box H'16 through
    module_box4_press and state H'04 box six; box six's geometry happens
    to be sane in the boot image and box H'16's is nought, which is the
    whole difference between the twin that passed and the twin that did
    not.
  * module_redraw_service's two, through hitbox_paint.
  * edit_panel_track's, through hitbox_face -- and with it returning, its
    three "has this moved since the last pass" arms are reachable and it
    runs 228 of 228.

Seven cases, four bytes of fill each in principle -- the table pointer and
a geometry for every box -- and seven routines go from a budget burnt to
every byte run.

The test to apply when a case does not return: profile it. A stack ending
in draw_hline or mem_fill under hitbox_set_state, hitbox_face or
hitbox_paint is this, and it is a case bug. A stack ending in
rom_host_service is the link, and nothing in the harness can fix it.

### What the unlock then found

Two real differences, both in code no case had ever reached:

  * H'21E4D4 pushes H'0027 as the last box of the run that draws the queue
    panel's two boxed icons. The port had H'28, so the rebuild wrote a
    third box's list pointer and state.
  * the "queue is full" message. V2 puts it up here, testing H'119E9A
    after zeroing H'11ADB7 -- two different bytes -- and the port
    translated both to H'11A662, which made the test ask about the byte
    the line above had just cleared. V1 has no such block at all.

The second is the useful shape to remember: a mistranslation that makes a
block UNREACHABLE hides itself twice over, once from the comparison and
once from the coverage figure, because an arm no case enters cannot
disagree and an arm that cannot be entered reads the same as one that
merely has not been.

### An older note, kept: the first two attempts

The same three keys on the other eight move the sink rather than removing
it. screen_body_30's goes from

    _screen_body_30 _hitbox_fill_from_list _bitmap_draw

to

    _screen_body_30 _panel_strip_choose _hitbox_fill_from_list
    _hitbox_set_state _hitbox_face _draw_rect _draw_hline

with mem_fill at 51% -- a rectangle being filled over an area no box has.
The geometry is already zero in those cases (the base's own blanket covers
it and the per-byte set-up only names a few boxes), and zeroing it again
changes the run not at all: the profile comes back identical to the step.
So the area comes from somewhere else -- draw_rect with x1 below x0, most
likely, which would underflow its loop -- and that is where the next
attempt should start.

Until then these eight are a known population and their lay-out arms are
unverified. Do NOT raise their budgets: four hundred million steps on both
sides is twenty minutes of a full run for one case, and it does not
finish.

## Eight hundred cases that are the same run under another name

tools/dupcase.py groups the cases by everything that decides what actually
happens -- the composed fill, the seed, the arguments, the boot, the
excludes, and the four peripheral-input keys -- and prints the groups with
more than one member. When it was first written it came back with

    7,949 cases, 806 of them in 256 groups that are the same run

550 of those redundant: 294 in screen_touch, 41 in screen_action, 18 in
module_busy, 11 in module_sizes_screen, and a long tail of twos and threes
across 92 routines. Every one of them had a name claiming a distinction the
fill did not make.

screen_touch's 284 are fixed. Every "(SS, msg MM, list NN)" and
"(SS, msg MM, pair NN)" case now puts the touch inside box one and box
one's VALUE word to the NN its name has always claimed, with that box's
kind at nought, which is what lets the arm store the value at all. Before
that the touch in both bases -- (H'4C, H'60) and (H'AC, H'74) -- was below
every box in the table, so all 284 were the no-hit path. They all pass.

Four more families have had the state they are named for put in:
module_slot_changed's five (the base left all four slot bytes at nought
against a snapshot, so every one took the FIRST test), queue_strip_arrows'
four (the two arrow flags and nothing else, so the cursor was always at
nought), module_hoop_fits' eight, and screen_action's three "cfg=AA",
which the base already was -- they are cfg=B4 now, which is the other
machine.

And seventeen cases have been dropped, because the byte each was named for
is not in this build: fourteen module_busy ones for H'114DB9, H'1040B8,
H'11A63D and H'114D62, whose fill bases turned out to be byte-for-byte
copies of f114 since the port's model had nothing to translate those
addresses to; and three "touch_hit remote host=CA" ones, for a V3
mechanism app_press.c already says is absent.

With all of that and the peripheral keys in the grouping, the count is

    7,932 cases, 420 of them in 199 groups, so 221 redundant

and what is left is mostly screen_action's 38, which are two truthful
names for one case rather than a claim that is false.

The clearest were module_hoop_fits's eight. "centred, fits", "centred,
flipped", "turned, fits", "pushed right", "pushed left", "pushed down",
"pushed just inside" and "pushed nearer the edge" all had an empty fill, so
all eight were the same geometry -- and the three later cases in the same
family DO set H'115907 and H'115908 for the offsets and H'11590F and
H'115910 for the flip and the turn, which is what the eight were named
for. They set them now.

The rest are harder and are left standing for the moment, with the count
written down so nobody mistakes the case total for the number of distinct
runs. The two shapes they come in:

  * a name claiming an index nothing sets. screen_touch's seventeen
    "(44, msg 17, pair 01)" to "pair 10" differ in name only; what a pair
    would be is the value word of the box the touch lands on, which means
    working out which box that is from the base's coordinates first.
  * a name carrying a V2 ADDRESS. module_busy's cases are named for
    H'114D50, H'114D51, H'114DB9, H'114D87, H'114D7E, H'114D72 and
    H'114D4F -- every one of them V2's RAM -- while their fill bases set
    the translated bytes. Two bases that translate to the same thing then
    give two cases with one run and two names.

Neither costs coverage: screen_touch, screen_action and module_busy all run
every byte they have. What it costs is the meaning of the figures, which is
why the tool exists.

## Seven addresses the translation never touched

This tree was made by copying ../applicationv2 and translating the
addresses. A doc comment that still names the SAME address as V2's comment
for the same routine is one the translation missed -- and since the two
images put almost nothing in the same place, such an address is V2's.
tools/v2addr.py compares the two trees' claims directly.

tools/claimedaddr.py already catches the ones that land outside V1's code
or on filler. These are the ones that land on real V1 code, so nothing else
sees them:

    item_preview_pattern   H'212960   the middle of a routine that loads
                                      H'119E40 and stores through it
    module_number_label    H'230BEC   a run of POP.W, so somebody's tail
    pattern_variant_flag_b H'2023DC   a bare BRA into H'2024F8
    queue_record_set       H'206732   two stores into H'119DC0 and H'119DBF
    stitch_params_set      H'206732   the same address, claimed twice
    picker_pos_low         H'22B38C   a word store into H'110C8A, in the
                                      link code
    module_panel_screen    H'22EBCC   corrected to H'227520, which is
                                      where its own cases call it

Three cases named picker_pos_low's address and none of them returned, which
is how that one was noticed by hand; six queue getters went the same way
earlier. The tool finds them in a second instead.

Two things the tool needed before it was worth reading, and both are the
same mistake read twice:

  * the address has to come out of the comment block IMMEDIATELY above the
    routine, not the first one since the last line of code. A section
    header -- "Seven routines from the top of H'21DD14" -- was otherwise
    read as a claim about every routine under it, which is how
    module_is_idle's own H'242C44 stayed hidden.
  * the "comment says so" test has to read EVERY block, because the
    UNREACHABLE note is nearly always a paragraph of its own above the
    address line. Without that, 46 routines that say exactly what is wrong
    with their address were reported as saying nothing.

A comment naming a SECOND code address is left alone: "H'207278, not V2's
H'209FB0" is config_to_eeprom's, where the V2 address is in the text only
to say what it is not.

The other half of the same question
-----------------------------------

v2addr.py asks whether a routine's claimed ADDRESS is still V2's. The
complementary question is whether its BODY is: whether the routine reads
and writes the same application RAM in both trees. The two images agree on
almost no RAM -- the blocks differ by sixteen to thirty-nine thousand bytes
-- so a routine whose H'0Exxxx..H'11xxxx addresses are identical to
applicationv2's is one the translation never touched. The on-chip
registers, H'FFFFxx and H'FFFExx, are the same in both and are left out.

tools/untranslated.py does the comparison, and the answer is eleven
routines, all eleven already accounted for:

    screen_stack_pop     H'119E8C H'119E9B   V1 has no screen stack
    screen_stack_clear   H'119E8C H'119E9B   the same two addresses
    screen_stack_depth   H'119E9B            one of the same two
    screen_stack_at      H'119E9B            one of the same two
    queue_run_length     H'11AE2A H'11B08A   reached from nowhere
    module_dots          H'119EFC H'119EFD   NOT PLACED, V2's H'2483E0
    cursor_blink         H'11B118 H'11B11A   H'218E42 is not an entry
    stitch_length_limit  H'0E0013            H'20666E is not an entry
    module_stitches_walk H'11A34C            NOT PLACED, V2's H'23E5CE
    module_link_once     H'11F38B            NOT PLACED, V2's H'2464DA
    module_can_talk      H'114D71            NOT PLACED, V2's H'242D46

Every routine that a case can enter has had its RAM moved. The eleven that
have not are the eleven there is nothing to move them to: four name RAM V1
does not have anywhere in its image, one is unreachable behind two
unreachable callers, four are NOT PLACED at V2 addresses above H'23C940,
and two sit at addresses V1 never enters. That is the same list the address
check leaves behind, arrived at from the opposite direction, and the
agreement is the useful part -- an untranslated body under a correctly
translated address, or the reverse, would have shown up in one tool and not
the other.

Six of the eleven have exactly ONE shared address, and the tool's first
default of --min 2 hid all six. Two addresses in common looked like the
safer threshold because one could be a coincidence; it cannot, when the
blocks moved by tens of thousands of bytes, and the six it hid included the
only four that were not already in the screen-stack family. The default is
1 now.

Why 206 bodies can be byte-identical and still be right
-------------------------------------------------------

Comparing the two trees' bodies as TEXT rather than as addresses reports
206 routines, which sounds alarming and is not. The port carries the whole
+5/+9 shift in the macros, not in the bodies: 96 macros differ in value
between the trees, 52 of the 206 use one, and those 52 are identical text
that compiles to different numbers. screen_only_77 is the clearest case --
the same nine lines in both, and V1 at H'217478 really does compare against
#H'007C where V2 compares against #H'0077, because KEY_CLR is 0x007C in one
app_keys.h and 0x0077 in the other.

That leaves 154 that use no differing macro at all. Classifying every hex
literal in those 154: 658 constants and masks, 37 on-chip registers, 47
floating-point and port-shadow words, 3 ROM data addresses, and 20
application-RAM addresses -- and the routines holding those 20 are in the
eleven above. So the text comparison adds nothing the address comparison
missed, and the reason to write this down is the opposite one: a reader who
runs the text diff and finds 206 names should know that 52 are the shift
working as designed and 154 have nothing in them that could have shifted.

The wait only an interrupt can end
----------------------------------

Thirty-six cases failed because the ORIGINAL never returned, and nine
routines account for all of them: module_sew_screen 13, service_dispatch 8,
module_sew_step 5, module_measure_first 3, module_colour_run 2,
module_colour_back 2, and one each of service_motor_home, module_send_0B and
foot_zero.

Six of the nine wait on the same thing. `link_send_start` puts H'01 in
H'11EEC0, and only the receive interrupt puts it back, so the
`link_wait_idle` after it reads

    (REG8(0x110C8E) & 0x21) == 0 && REG8(0x11EEC0) == 0 &&
    REG8(0x11EED8) == 0 && ...

a hundred times, answers nought, and everything past it is out of reach.
foot_zero is the same shape with a different clock: it sets H'110D2E to 500
and loops until the word goes negative, which only the timer interrupt can
do.

A seed cannot reach either, because the routine sets the address ITSELF,
after the seed. What was needed is an address whose READS answer a fixed
byte for the whole run whatever the routine writes to it, and the CPU
already had the hook: `externalInputs` is consulted in `readB` before
memory, and `readW` is two `readB` calls, so a sixteen-bit countdown is
reachable as two bytes. `CaseInputs` grew a fifth key for it:

    "held": { "11EEC0": "00", "11EED8": "00", "110C8E": "00" }
    "held": { "110D2E": "FF", "110D2F": "FF" }     foot_zero's countdown

It is applied to BOTH sides, so the comparison is still a comparison: the
code it unlocks is reached with the same values on each, and a difference
in that code still shows. What it costs is that the arm taken is the one
chosen here rather than one the case argued its way into, which is the same
concession `serial`, `ssr` and `reading` already make. A case using it says
so in its name.

What it bought, measured: module_hoop_reset's case wrote 2 bytes before and
731 after. module_sew_step, module_send_0B and foot_zero returned on
NEITHER side before and now return and agree on both. The partial-coverage
list went from 37 routines to 26.

The leak that a cached machine makes
------------------------------------

The first version of this appended to `cpu.externalInputs` and was wrong,
for a reason nothing in the case itself shows: the booted machine is CACHED
and handed to case after case, and `_restoreBooted` puts memory, registers
and the peripheral models back but knows nothing about that list. One
case's held address therefore went on answering for every case after it, in
file order, silently.

`applyTo` now removes its own entries before adding, so every case gets
exactly its own. Two cases in the suite hold the invariant down:

    A: link_wait_idle, HELD BUSY        H'11EEC0 held at 01
    B: link_wait_idle, plain            must stay at 25 steps

A spins its hundred passes, 8,807,407 steps. B is the next case and reads
the same address. Run with the fix, B is 25 steps, exactly as it is alone;
run without it, B does not merely slow down -- it FAILS, because the two
sides diverge once both are spinning. The pair was checked both ways before
it was added, because a regression test that would pass either way records
nothing.

The four stitch-screen cases, and the call the C was missing
------------------------------------------------------------

Twenty-two twins of never-returning cases pass. Four do not, and they are
all module_sew_screen's stitch-screen arm:

    module_sew_screen (the stitch screen, something to report)
    module_sew_screen (the stitch screen, a stop asked for)
    module_sew_screen (the stitch screen, the sewing walk past its last step)
    module_sew_screen (the stitch screen, the run walk past its last step)

Each differs in about 4,858 bytes of the frame buffer, always "original
wrote, rebuild unchanged", and `whowrote` says the extra writes come from
`copy_forward` at H'20D8D6 and two pixels from plot_pixel's two colour arms
at H'20B752 and H'20B776. `trace_case --watch` puts the parting at call 0,
`touch_hit`: the original goes on to make 1,399 calls and the rebuild 41.
So the original found a box under the finger and painted a message where
the rebuild found none.

They are NOT in the suite, and the reason is the isolation run. Holding
only the two send flags --

    "held": { "11EEC0": "00", "11EED8": "00" }

-- leaves the case never-returning on both sides, so H'110C8E really is
needed to satisfy `link_wait_idle`. Holding all three makes it return and
disagree. And H'110C8E is not the same kind of byte as the other two:
H'11EEC0 and H'11EED8 are set by `link_send_start` and cleared only by the
receive interrupt, so holding them at nought is a state the machine really
reaches, whereas H'110C8E is written in 65 places and read in 142 -- a
working flag byte whose own writes the hold throws away. Nought for a whole
run is a state it cannot be in.

That reasoning was wrong, and what proved it wrong was building the
narrower hold rather than arguing about it. H'110C8E's own writes in the
link code are `|= 0x01`, `|= 0x02` and `|= 0x20` -- PRECISELY the bits
link_wait_idle tests -- so holding just those three down and letting the
other five through discards nothing the hold had any business keeping.
`held` grew that form:

    "held": { "110C8E": { "clear": "23" } }

The four cases disagreed on the same 4,858 bytes under it. So the hold was
never the cause.

What the cause is, found with `trace_case --depth 2 --all`: the original
makes 21 calls and the rebuild 20, the sequences agree the whole way
through, and the original's extra call is H'22815C. module_sew_screen's own
comment had already named it --

    H'227BC6 then calls H'22815C, which is not placed, so it is not written.

-- and that sentence was stale. H'22815C IS placed: it is
`embroidery_panel_save` in app_press.c, whose own comment names H'228118
and H'22815C together, and it is one `region_copy(H'26, H'53, H'C1, H'EA,
H'53, LCD_FRAME_A, H'0E8B00)` -- which matches V1's seventeen instructions
at that address argument for argument, LCD_FRAME_A being the H'00040000 the
disassembly pushes. The two facts were never joined up, so the arm left the
call out.

Adding `embroidery_panel_save();` after the `screen_switch` makes all four
pass, both sides writing 4,875 bytes. That is a real functional difference
in the C -- the only one this session found -- and the suite could not see
it until `held` let a case reach that far. The comment above the arm is
corrected too: it said V2 "puts the panel away; none of that is here", and
V1 puts it away as well.

The other three callers of H'22815C were checked and are fine:
app_module.c:5859 and 5887 call embroidery_panel_save_b and 7772 calls
embroidery_panel_save, the two names standing for the ROM's two
byte-identical copies.

The lesson to keep is about the shape of the mistake, not the routine. The
hold was the new thing in the picture, so the hold got the blame, and the
stale comment two lines above the missing call read as an explanation
instead of as the clue it was. The narrower hold cost twenty minutes and
settled it; the argument would not have.

The service waits, and the one of them that has a second door
-------------------------------------------------------------

The other eight never-returning cases are service_dispatch, one for each
of the panel codes 01, 02, 03, 04, 08, 09, 0A and 0F. Every one of them has
the same shape, and it is a shape a constant cannot open:

    switch (REG8(0xFFFEC5UL)) {          the dispatch needs the code HERE
    case 0x0F: service_foot_calibrate();
    ...
    } while (REG8(0xFFFEC5UL) == 0x0F && ...);   the handler needs it GONE

One byte, read twice, wanted different both times. Holding H'FFFEC5 at the
code leaves the handler spinning; holding it at nought sends the switch to
its default and no handler runs at all. A held value consumed one per read
would do it and is not worth having: the original and gcc do not read an
address the same number of times, so a sequence indexed by read-count would
diverge the two sides by construction and report differences that are the
harness's own.

Code 0F is the exception, and the reason is one operator:

    service_foot_calibrate   while (REG8(0xFFFEC5) == 0x0F && !(REG8(0x110D0C) & 0x20))
    service_sew_slow         while (REG8(0xFFFEC5) == 0x01 || (REG8(0x110D04) & 0x80))
    service_hall_watch       while (REG8(0xFFFEC5) == 0x0A || (REG8(0x110D04) & 0x80))
    service_hall_trim        while (REG8(0xFFFEC5) == 0x08)
    service_analog_show      while (REG8(0xFFFEC5) == 0x09)
    service_motor_cycle      while (REG8(0xFFFEC5) == 0x03)
    service_motor_home       while (REG8(0xFFFEC5) == 0x04)

foot_calibrate's is `&&`, so the foot being found ends the loop with the
code still in place. Holding H'110D0C bit 5 up, and foot_zero's countdown
out with it, the case returns and the two sides agree on 36 bytes -- which
is service_foot_calibrate's body, the 44 dead bytes the coverage list has
been carrying. The two `||` arms cannot be opened that way: looping while
EITHER is true means both have to go false, and one of them is the code.

Two things were nearly written down here wrongly, and both were measured
instead:

  * that `held` does not reach H'FFFExx at all, because holding H'FFFEC5
    left service_motor_home still hanging. It reaches it perfectly well --
    a five-line program that installs the entry and calls readB answers
    H'5A on every one of H'FFFEC5, H'FFFED9, H'FFFEDA and H'FFFEF3. The
    routine hangs EARLIER, in the four motor_N_wait_ready loops, and the
    panel wait at the end was never what blocked it.
  * that holding those four motors ready was therefore worth a case. It is
    not: `service_motor_home (every motor ready)` already seeds them and
    writes 36 bytes where the held version writes 17, and neither enters
    the four-byte loop_tick. The case was added, measured against the one
    already there, and dropped again.

module_park, and the seed a block fill eats
-------------------------------------------

module_park carried this note, and the note was right about the symptom
and wrong about the remedy:

    The twenty-four bytes below are out of reach, and a case cannot have
    it both ways: the spin waits on H'110D28, which only the millisecond
    handler moves, so a case that leaves H'FFFED3 away from H'1B never
    returns and one that sets it to H'1B never enters.

Both halves give way to `held`. H'110D28 held at H'FFFF is past the
H'0032 the spin waits for, so the loop runs its test once and leaves; and
H'FFFED3 held at nought takes the branch that reaches the spin at all.
With both, module_park is FULLY COVERED -- the twenty-four bytes are gone
and the two sides agree on 443 bytes.

The part worth keeping is why a seed on H'FFFED3 does not work, because
the first guess was wrong twice over. It is not that writes to H'FFFED3 do
not stick: `deadseed.dart` writes H'00 and H'FF through the bus and both
read back, so the address takes a write perfectly well. And it is not that
a peripheral answers for it. `whowrote` gives the answer in one line --
H'FFFED3 is written three times during the routine, all three from
H'20D988, which is `mem_fill`. `pattern_make_current` fills a range that
runs over it, and the fill happens AFTER the seed and BEFORE the test.

So this is the same shape as `link_send_start` and a different mechanism
for it: not a flag an interrupt owns, but a byte a block fill walks over.
The rule that covers both is the one in CaseInputs' comment -- a seed is no
good for an address the routine sets itself after the seed -- and the thing
to reach for when a seed mysteriously does not take is `whowrote` on that
address, not `deadseed`, which answers a different question.

Eight other cases were written at the same time, for the arms still dead in
module_switches_toggle, module_sew_step and module_present_edge. All eight
pass and all eight were dropped: coverage measured over just those nine
cases puts module_present_edge at 40 dead bytes of 50 where the suite
already has it at 28, and leaves the other two exactly where they were. A
case that passes and covers nothing the suite does not already cover is
redundancy with a new name on it. The step counts had looked encouraging
and said nothing; the coverage run is what settled it.

The call V1 makes and the C does not
------------------------------------

module_sew_screen's missing `embroidery_panel_save` took a new case input,
a day's work on the harness and four failing cases to find. The same class
is checkable statically, and `tools/missedcall.py` does it: for every C
routine whose comment claims a V1 address, read V1's instructions there,
collect the BSR and JSR targets, map each back to whichever C routine
claims IT, and ask whether this body names that routine at all.

It found a second real one within the hour. `stitch_size_screen` was
missing its whole clear-key block -- V1 runs `screen_leave_check` at
H'218A5C on both paths through the routine and redraws the offset numbers
when the code is H'7C, and the C went straight from the fresh block to the
touch test. Two cases now hold it: 238 bytes written on the two-number arm
and 119 on the one, agreeing on both sides, and both FAIL with the block
taken out again.

It also found that `buffer_fill` was a second C name for H'20B5A6, byte for
byte the same `mem_fill` as `lcd_buffer_fill`, so two symbols owned one
address and display_init's three calls were naming the copy nothing else
used. Merged.

Getting from 210 reporting routines to 14 was seven passes, and the thing
worth recording is that every one of the seven was found by reading a
report rather than by thinking about the code:

    joining all comment blocks        a section header's address read as
                                      the routine's
    searching the whole opening       choice_screen_1E3 took touch_hit's
                                      H'20DD0C out of its own prose; 75
                                      reports from one comment
    first address only                embroidery_panel_save opens "H'228118
                                      and H'22815C" and the SECOND is the
                                      one that matters
    first routine under a comment     a comment heading a BLOCK belongs to
                                      the first NON-static routine; the
                                      static ones are the port's helpers
    endswith('*/')                    "/* H'236812 */ void f(void) { ... }"
                                      left the comment open and swallowed
                                      seven routines
    no delegation                     module_hoop_up is one call to
                                      module_hoop_nudge, and the helper
                                      makes the calls
    [a-z0-9_] in the name pattern     stopped at the capital in
                                      motors_pos_FC, so service_dispatch
                                      reported eight calls it plainly makes

And the worst of them, because it fails silently in the direction of good
news: the CALL pattern did not allow for disasm.dart's raw-byte column,
matched nothing in a 4 MB listing, and printed a tree with no calls in it.
The guard against all of this is one check, re-run after every change --
take `embroidery_panel_save()` out of module_sew_screen and the tool must
print it, put it back and it must not.

Where the triage ended: ONE report left, of 680 routines with a usable
claim, and it is false.

Three of the reports were real and all three are fixed:

    stitch_size_screen      its whole clear-key block was missing. Two
                            cases hold it now; both fail with the block
                            taken out again.
    screen_touch            its H'72 arm called stitch_stroke_toggle,
                            which is H'214624 and draws nothing, where V1
                            calls H'21421C, preview_stroke_draw. Two cases
                            hold it; the trick to reaching the arm was
                            making touch_hit MISS, because only the
                            screen_leave_check path turns a panel key into
                            the value the inner switch reads.
    config_to_eeprom        a documentation bug, not a code one: the
                            comment OPENED with V2's H'209FB0 while its own
                            last line gave H'207278. Every tool reads the
                            opening.

Two more real things came out of it that the tool was not looking for:
buffer_fill was a second C name for H'20B5A6 and is merged into
lcd_buffer_fill, and queue_edit_press wrote display_init_223010's one
mem_copy out by hand where V1 calls it.

The one left is hoop_move_screen, and it is false for a reason worth
keeping: this tree describes the eight hoop-nudge routines in THREE places
-- hoop_nudge in app_panel.c claiming "H'2367C6 and the seven below it",
the eight one-line wrappers further down claiming the same eight
addresses, and module_hoop_up_left in app_module.c claiming H'2367C6 on
its own. hoop_move_screen calls the first, so the call is there; the tool
names the second because two symbols own one address. Chasing it would
mean picking one of the three representations over the other two, which is
a bigger decision than a false report justifies.

One of those three also contradicted the code -- hoop_nudge's comment had
all eight refusing on an H'64 limit that only V2 has, where its own body
comment and the second copy both say there is no limit test. Corrected.
four-arrows class properly: it took the count from 14 to 4 and lost the
module_sew_screen find with them, because H'22815C then belonged to
embroidery_panel_save_b and no caller uses that name. It was withdrawn.
Unowned addresses cost recall, not precision, and the check that the tool
still finds the one difference it is known to find outranks a lower count.

But the reason it failed is worth having, because it was NOT the idea. A
diagnostic put owner[H'22815C] at None afterwards: the pending-address
plumbing never assigned anything, so the call had no owner at all and was
skipped rather than reported. The twin check that would have rescued the
ROM-duplicate form -- embroidery_panel_save and its _b copy normalise to
the same body -- was in place by then and never got the chance to fire. So
in-order assignment PLUS the twin check is probably right, and would take
the four arrows, picker_forward, picker_back and probably more with it;
what it needs is the plumbing written carefully rather than the idea
rethought.

It was then written carefully, as TWO PASSES -- the first walking each file
into groups of (addresses a comment opens with, routines following it), the
second resolving each group -- and it worked: the four arrows, both
pickers, panel_strips_add_4e, queue_strip_forward, redraw_full,
stop_step_a and module_sew_sequence all went, and both known finds stayed
sensitive and specific. The running list failed because there was nowhere
to hold a group until it could be resolved; two passes gives it somewhere.

The two-addresses-over-one-routine special case went with it, which was the
last wrong rule. "H'228478 and H'22829C. The two ways the hoop's own
numbers are shown" has one routine under it and the second address belongs
to module_scale_show further down, so in-order with the extras left unowned
is right everywhere -- the ROM-duplicate form does not need the special
case, because embroidery_panel_save and its _b copy are BOTH under their
comment and the twin check lets a call to either satisfy both.

module_present_edge's state H'07 arm: reachable, and the case is the problem
---------------------------------------------------------------------------

The 28 of 50 bytes the coverage list gives module_present_edge are its
state-H'07 arm, and both of its inner tests were dead for one reason: every
one of the ten cases leaves H'110C8F at nought and H'11EF5A unset, so

    if ((REG8(0x110C8F) & 0x01) && REG8(0x11EF5A) == 0) ...
    if (!(REG8(0x110C8F) & 0x01) && REG8(0x11EF5A) != 0) ...

takes neither. Two cases with H'110CC2 at H'07 and the pair set the two
ways round -- through the FILL with the ":01" width, since fillBase f-whatever
sets them and the fill is applied after the seed -- do reach it. That much
is proved: before, the cases skipped the arm and returned; now they do not
return at all, which only happens if the arm runs.

What they hang on is NOT a link wait, and `held` on the three link bytes in
either form does not help. `hang_profile` says where the time goes:

    47.4%  H'20D900..    mem_fill / copy_forward
    31.5%  H'20C500..    bitmap_draw / region_copy
    16.5%  H'20B500..    the draw primitives under them

which by the test in "the degenerate box" above is a CASE bug, not a
difference. The link is not the blocker -- rom_host_service does not
appear at all.

And it is not the frame buffer either, which is the part worth knowing
before anybody starts on it: `whowrote` over the whole of H'0E0000..H'120000
counts 4,747 writes, the SAME number from corresponding places on both
sides. So mem_fill is not filling the display; it is spinning on an
enormous COUNT and writing somewhere outside RAM altogether. The size
handed to one of those calls is what to find -- a count, not a rectangle --
and both sides agree on it, which is why this is the case's fault and not
the C's.

And that is exactly what it was. module_measure_first's two link waits
both pass under the hold -- link_idle3 reads the same two bytes -- so it
reaches module_colours_show, which paints boxes H'05 to H'13 one after
another through hitbox_paint. The case sets no hitbox geometry at all and
has no fillBase, so all fifteen boxes are whatever the boot left, and a
zeroed box is the degenerate one: fifteen draw_rects of sixty-five
thousand rows each.

The remedy is the documented one. H'11A672 pointed at H'0E5000 and boxes
H'05 to H'13 given (0, 0, 8, 8) -- 124 fill keys, which is what it takes --
and both cases return in 65,089 steps writing 43 bytes, agreeing on both
sides. Coverage over just those two puts module_present_edge at 46 of 50
where the whole suite had it at 22, so they close 24 of the 28. Added.

The lesson is the one the degenerate-box section already draws, and it
caught me anyway: a case that reaches new code through a routine that
PAINTS needs the geometry set, and "no geometry" is not neutral -- it is
the worst possible geometry.

The 46 bytes that are left, all of them
--------------------------------------

Measured on all 8,007 cases: 933 routines entered of 1,138, 922 covered to
the byte, 46 bytes no case runs over eleven routines. Eighteen of the 46
are inside libgcc's own helpers -- ___clzsi2 8, ___mulsi3 4, ___gtsf2 4,
___unpack_f 2 -- and the other twenty-eight are seven arms of the port's
own code: menu_repick 10, module_thumb_page_on 8, and two each in
adc_convert_polled, build_item_list, draw_hline, isr_motors_12_body and
alphabet_pair_b. All seven are checked above, and nothing on the list is a
difference between the two builds.

What follows is the list as it stood at 68 bytes, before the twenty-two
that this session closed -- service_motor_home's four,
module_switches_ask's four, module_switches_toggle's four,
module_present_edge's four, module_size_step's two and
module_service_tail's four. It is kept because the reasons it gives for
each are still the reasons, and because three of them turned out to be
wrong in ways worth remembering.

The 68 as they were
-------------------

Coverage over all 7,986 cases: 933 routines entered of 1,138, 916 covered
to the byte, 68 bytes no case runs over seventeen routines. It was 594 over
twenty-six before the `held` cases and 250 after them. No routine has more
than ten. The whole list, with what each is:

    10  menu_repick            the `first == 0` arm, annotated dead by
                               arithmetic
     8  module_thumb_page_on   two arms, annotated dead by arithmetic
     8  ___clzsi2              libgcc
     4  ___gtsf2               libgcc
     4  ___mulsi3              libgcc
     2  ___unpack_f            libgcc
     4  service_motor_home     the loop_tick inside `while (REG8(FFFEC5) ==
                               0x04)`. Held cannot open it: the dispatch
                               switches on that byte and the handler waits
                               on it, so one byte is wanted different on
                               two reads.
     4  module_switches_ask    the rom_host_service inside its closing
                               wait, and
     4  module_switches_toggle the same in its own -- both the same shape as
                               service_motor_home's. Held at nought makes
                               the condition false on the first test so the
                               body never runs; busy in memory makes it
                               never exit. A sequence would do it and is
                               deliberately not available.
     4  module_service_tail    the link_shut_down arm behind ITU1's status
                               register. Held on H'FFFF71 was tried on all
                               43 embroidery_service cases and moved
                               nothing.
     4  module_present_edge    twenty-four of its twenty-eight closed by
                               the two state-H'07 cases; a thirteenth case
                               aimed at the short-circuited half of the
                               else arm's `||` covered ten bytes on its own
                               and added NOTHING to the union, so it was
                               not kept and these four are unlocated.
     2  adc_convert_polled     the spin budget, annotated
     2  build_item_list        the both-ones path, annotated
     2  draw_hline             the colour-1 else, annotated
     2  isr_motors_12_body     the signed-divide rounding, annotated
     2  module_size_step       two bytes the suite leaves, where the two
                               asymmetric cases cover it on their own --
                               the symbol span moved between builds and
                               these two have not been re-located
     2  alphabet_pair_b        annotated

So: 18 bytes of libgcc, 18 of arms annotated dead by arithmetic, 16 in
three closing waits that need a value to change between two reads, 4
behind a timer flag, and 12 in four routines where two bytes here and four
there have not been chased. Nothing in the list is a difference between the
two builds; every one of them is either code that cannot run or code the
harness cannot reach.

screen_touch's scroll arms, and what the cases named for them were testing
-------------------------------------------------------------------------

V1 scrolls the pattern strip from twelve separate call sites inside
screen_touch -- six to H'20F992 (`hitbox_list_scroll_on`) and six to
H'20FA74 (`hitbox_list_scroll_back`) -- and they carry only THREE distinct
argument triples, each used twice per direction:

    (1, H'0F, 5)   (1, H'14, 5)   (1, H'08, 2)

and two more sites outside screen_touch, at H'21596C and H'215A04, with
(1, H'0C, 3) -- which is what app_panel.c calls with.

The C collapses the twelve into ONE arm, `case 0x17: case 0x18:`, with
`forward = (value == 0x18)` and a switch on the screen giving [last] and
[step] plus five strip parameters:

    02 18 30 44   H'0F  5
    07 45         H'0F  5  + shift H'0B..H'0F to H'21, redraw H'21..H'25
    03 04         H'14  5
    33 35         H'08  2
    34 36         H'08  2  + shift H'07..H'08 to H'13, redraw H'13..H'14

Five rows standing for twelve V1 sites, and the only thing that can check
them is a case per screen that actually reaches the arm. Two things were
wrong with what was there.

**Screen H'18 had no case at all.** Twelve screens had one and H'18 was not
among them, though the C's first row names it; the twelve included H'42,
which the C sends to `default: return 0` and V1 likewise does nothing for.
Added, and it passes.

**Five screens' cases never reached the arm.** The case drives the pending
key to H'17 or H'18 and relies on `screen_leave_check` turning that into
the value the arm switches on -- but that only happens when `touch_hit`
MISSES, and on screens H'03, H'07, H'34, H'36 and H'45 the press was
landing on a box, so the box's own value took the arm instead. They ran
2,200 to 2,600 steps and wrote 8 bytes where screen H'02's wrote 2,849.
H'FFFED9 and H'FFFEDA at nought put touch_hit back at its first guard, and
then all five reach it: 3,802 bytes on H'03, H'07 and H'45, 1,899 on H'34
and H'36.

That matters because of what it was hiding. Inverting `forward` in the C --
`value != 0x18` -- and running all 988 screen_touch cases failed only 14,
on screens H'02, H'04, H'18, H'30, H'33, H'35 and H'44: rows one, three and
four, and row three only through H'04. The two rows carrying the strip
parameters, where a wrong constant does the most damage, had nothing
holding them. With the ten new cases the same inversion fails all ten, so
every row is now pinned by a case that can tell the two directions apart.

Direction is one thing and the CONSTANTS are another, so both rows were
perturbed to see whether anything would notice:

    row 1  last H'0F -> H'0E   8 fail   02 18 30 44, existing cases
    row 2  sd   H'21 -> H'22   4 fail   07 45, ALL FOUR NEW
    row 3  last H'14 -> H'0F   4 fail   03 04, two of them new
    row 4  step    2 -> 3      4 fail   33 35, existing cases
    row 5  sd   H'13 -> H'14   4 fail   34 36, ALL FOUR NEW

Every row is pinned, and the failures are always the perturbed row's own
screens -- 990 or 994 of the 998 screen_touch cases pass in each run, so
nothing else is disturbed. That is what pinning a constant looks like:
change it and a named, small set of cases fails.

The two rows carrying the strip parameters are the ones that needed the new
cases, and they are the rows where a wrong constant does the most damage:
a wrong shift destination moves a run of boxes to the wrong place. Before
this, nothing in the suite would have noticed either of them.

The other two of V1's fourteen sites, H'21596C and H'215A04 with
(1, H'0C, 3), are pattern_list_screen's, and the C writes them out
separately rather than through strip_page -- value H'17 calls
hitbox_list_scroll_back and H'18 calls hitbox_list_scroll_on, each behind
its own guard byte. Swapping the two calls fails three cases: "scroll
back", "scroll on" and "scroll back, paired screen". So that pair is pinned
as well, and all fourteen of V1's scroll sites are now accounted for -- the
twelve through the five-row switch and these two directly.

The "list NN" family on screen H'02 is worth a note of its own: seven list
values times two directions, all fourteen byte for byte identical at
168,866 steps and 37 bytes. They vary box one's slot value, which the
scroll's answer is read from, and on that screen's data it changes nothing.
They are not wrong, but they are not testing what their names suggest.

The thirty-six waits, turned into assertions
--------------------------------------------

Thirty-six cases sat in the FAIL column asserting nothing at all. In every
one of them BOTH sides hang -- the original and the C alike sit in a wait
for a link reply or a panel key the harness does not supply -- so they are
agreement, not disagreement, and `passed` could never be true for them
because it wants both sides returned.

    "neitherReturns": true

PASS when neither side came back, FAIL when either does. It deliberately
does NOT compare what they wrote: a side that does not return has its write
log thrown away in `_run`, so both write-sets are empty by construction and
`differences.isEmpty` is true whatever happened. Checking it would read
like a second assertion and be worth nothing. What it DOES assert is worth
having -- if a change lets one side out of a wait the other still sits in,
that fails now, and it did not before.

With the thirty-six marked, the full run reads

    pass 7997   FAIL 3   of 8000
        3 disagree, 0 hang in the C, 0 the original never returns
        36 of the passes are cases that wait for ever, as they say they will

and the three are the screen_body_2B disagreements. tally.py echoes that
last line on purpose: these cases pass, so they never reach its failure
classification, and a run where the number of expected waits had changed
would otherwise look identical to one where it had not.

Their cost was measured rather than assumed, because the obvious guess was
wrong. At the run's 10,000,000-step cap the thirty-six take 58 seconds of a
fifty-minute run -- 1.7 per cent, not the half I had estimated from the
step budgets in the file. At a 1,000,000-step cap they take 8.5 seconds and
all thirty-six still hang, so the budget could be cut; it is not worth
cutting for 50 seconds, and a smaller budget is weaker evidence that a wait
is really endless.

A sequence, and what makes it safe
----------------------------------

service_dispatch switches on H'FFFEC5 and the handler then waits on the
SAME byte, so it is wanted different on two reads. No constant and no mask
can do that, and seven cases sat in the never-return column for it. This
was written up earlier as deliberately not worth having, on the grounds
that the original and gcc need not read an address the same number of
times. That is the right worry and the wrong conclusion.

    "held": { "FFFEC5": ["08", "08", "00"] }

answers each entry in turn, the last repeating -- and an unsound use of it
is LOUD. The index advances on reads, so two sides that read the byte a
different number of times see different values, take different paths, and
the case fails. So it can be tried and the answer read off instead of
argued about.

The evidence that it is in step, for code H'08 with one, two and three
leading entries:

    9,024 / 13,034 / 17,020 steps on the original
      396 /     397 /     744 bytes written

rising monotonically on both sides, each extra entry buying one more pass of
the handler's loop. All seven codes returned and agreed, and the seven
cases went in -- and then the next full run failed one of them.

That is the part worth keeping. `service_dispatch (code 08)` passes alone,
passes after twenty other service_dispatch cases, and FAILS in a run of
eight thousand, where the two sides part on H'110D22, H'FFFEC3, H'FFFEC6
and H'FFFFC7. The cause shows in the step counts: in the full run codes
01, 02 and 03 wrote 409, 874 and 39 bytes where alone they wrote 397, 862
and 30. Every one of them does slightly MORE work in a long run, because
the booted machine is cached and handed from case to case and its
peripheral state drifts a little. service_dispatch calls loop_tick() and
service_readings() before the switch, and how many times those read
H'FFFEC5 depends on that state -- so the sequence index arrives at the
switch off by one, and the two sides, which drift differently, take
different paths.

So a read-counted sequence is sound only where NOTHING reads the byte
between the routine's entry and the loop that waits on it. The seven cases
were backed out. What they had closed -- service_motor_home's four dead
bytes -- is closed instead by a case on service_motor_home DIRECTLY, where
the only reads of H'FFFEC5 are the closing loop's own: it gives 749 steps
and 53 bytes written alone and after sixty preceding cases alike, and puts
the routine at 94 of 94. service_dispatch is 234 of 234 from its own
forty-seven cases without any of them.

Where the lead has to be counted
--------------------------------

These two survive the same test the service_dispatch seven failed: both
give byte-for-byte identical figures in a run of eight thousand and alone
-- 138/134 steps and 5 bytes, 10,716/9,973 and 26 -- because
`link_wait_idle`'s reads of H'11EEC0 are its own logic's and do not depend
on drifting peripheral state the way loop_tick's do.

Getting there took four attempts, and the reason is worth keeping: `link_wait_idle` sits between
the entry and the closing wait and reads H'11EEC0 TWICE per pass, so it
eats the front of the sequence. Three leading quiet reads put the busy
entry on the closing loop's own first test; two or four do not, and the
coverage figure says so plainly -- 84, 88, 84 bytes of 94 for leads of two,
three and four.

module_switches_toggle needed one thing more: its 'already idle' twin has
H'110CD3 set and so takes the stop-message arm and never reaches the
closing loop at all. With that byte cleared and the three-deep sequence it
reaches the `rom_host_service` body, and the twin covers the arm it skips,
so between them the routine is fully covered. module_switches_ask is 94 of
94 the same way.

Four attempts and each one measured, rather than one argument. The step
counts were misleading throughout -- 62, 75, 75, 138 steps for sequences
that differ only in their lead -- and only `--map`, which names the runs of
addresses no case executed, showed which of them had actually reached the
body.

A correction: module_size_step's two bytes were never covered
-------------------------------------------------------------

Commit "module_size_step's last two bytes, covered" claimed that two
module_sizes_screen cases with H'115916 and H'115917 set asymmetrically
put the routine at fully covered. They do not. They never enter it at all.

The mistake was reading `--partial`'s silence as good news. A routine
appears in the partial list only when some case ENTERS it and some of its
bytes do not run; a routine no case enters is in the never-entered list
instead, and is equally absent from the partial one. So "grep found nothing
in the partial file" means EITHER fully covered OR never entered, and the
two have to be told apart by looking at the other list -- which is exactly
the check that settled module_service_tail's four bytes a few hours
earlier, and which I did not repeat here.

Run with `--out` as well, the two cases put _module_size_step squarely in
the never-entered list. The full suite does enter it, from somewhere else,
and leaves 2 of its 94 bytes unrun -- which is what the coverage table said
all along.

The two cases are kept: they pass, they exercise module_sizes_screen's
asymmetric-floor arms, and nothing about them is wrong except the claim
made for them.

The "dead by arithmetic" claims, checked
----------------------------------------

Two of those claims turned out wrong today -- module_service_tail's arm
really is its four dead bytes, and module_size_step's guard really was
reachable -- so the remaining ones were checked rather than trusted. The
method is the one that found those two: `--map` names the unreached run,
`disasm` says what the bytes are, and then the annotation either accounts
for them or does not.

    menu_repick           10 bytes, H'20E8A0..H'20E8AA, which disassemble
                          to a store of `first' to H'11588A and a branch
                          to the end -- the `first == 0' arm. The claim
                          holds: first_item_of_category starts its loop at
                          n = 1 and returns 1 when it finds nothing, so it
                          never answers nought and the arm cannot fire.

    module_thumb_page_on   8 bytes in two runs, H'211D86..H'211D8C and
                          H'211D60..H'211D62. The claim is an arithmetic
                          argument and it holds: the guard at the top only
                          lets a page through when (total - page) + 1 is
                          over H'0F, so total - page is at least H'0F;
                          five is then added to the page, which leaves
                          `left' at least one and the page at least five.
                          So `room' is never negative and the page is never
                          nought by the time either is asked about.

    draw_hline             2 bytes, and the honest answer is that they
                          cannot be matched rather than that they are
                          dead: colour 1 has no case in the original's
                          switch, so it leaves the fill byte holding
                          whatever the caller's register did. The C
                          reproduces it with a fresh local at zero. A
                          colour-1 line long enough to reach the byte fill
                          would show the difference, and it is a fault in
                          the original.

    adc_convert_polled     2 bytes, H'200808..H'20080A, one BRA: the exit
                          from the spin loop when the conversion has not
                          finished in H'3E7 turns. It is unreachable for a
                          reason worth separating from the others -- not
                          arithmetic, and not nobody-tried, but because
                          the A/D model always finishes. A conversion
                          takes 266 system states and sets ADF
                          unconditionally, and 266 states is some seventy
                          or eighty turns of a loop whose budget is 999.
                          Reaching it would mean modelling a converter
                          that never completes, which is a broken machine
                          rather than a state a working one reaches, and
                          that is a different kind of gap from the rest.

    isr_motors_12_body     2 bytes, and the claim holds: gcc's signed
                          divide adds one before the shift when the
                          numerator is negative, and both arms subtract
                          the smaller from the larger, so the INC cannot
                          fire. Only the ADDRESS was wrong -- the comment
                          said H'20BA22 and --map puts the run at
                          H'20BA1E, the build having moved many times
                          since. Named by instruction now.

    build_item_list        2 bytes, and the claim holds: gcc asks the two
                          questions separately, so the dead path is the one
                          where the category and the previous category are
                          BOTH H'01 -- which the `category == previous'
                          test above has already taken.

    alphabet_pair_b        2 bytes, and the claim holds: it is only asked
                          after alphabet_pair_a has answered no, and the
                          four screens reaching screen_body_33 are H'33 to
                          H'36, so the byte is H'33 or H'34 by then and the
                          "no" path cannot run.

Seven checked, seven sound -- and with module_service_tail's four closed by
the ITU input, every one of the remaining 46 bytes is now either libgcc's
own code or an arm with a verified argument for why nothing can reach it.
Nothing is left to chase in the port's own code.

The point of writing this down is that the two claims that were WRONG
looked exactly as convincing as these seven, and the only thing that told
them apart was `--map` and a disassembly.

A merged pair of arms: module_size_step
---------------------------------------

`module_size_step(u8 up)` was one function with a flag, and V1's two arms
are not mirror images. The down arm, H'22572A, sets bit 4 of H'110C8E
before it moves the two bytes and asks nothing afterwards. The up arm,
H'2259DA, moves them first, then calls module_hoop_fits -- JSR H'232E20 --
and on a nought branches to H'225B16, which puts both bytes back and
returns, skipping the label, H'110C94, H'11EEC3 and the BSET alike. The
BSET is last there, at H'225B10, not first.

Four differences on one key, and all four only on the path where the design
would not fit the hoop. The merged version set bit 4 on the way in, kept
the larger bytes, drew the label and asked for the message.

The case that catches it puts the hoop at one in both dimensions -- a fill
of H'0001 at H'115C5A and H'115C5C -- so module_hoop_fits cannot answer
anything but nought, and its twin uses H'0FA0 for the path that does fit.
Against the merged version the first fails on 91 addresses; with the two
arms written out, 86 of 86 module_hoop_screen cases pass.

**The sister arms were already right, which is what made this findable.**
module_size_middle, H'225860, has the same shape -- save both bytes, set
both to H'32, ask module_hoop_fits, put them back on a nought -- and the C
had it, undo and all, with the BSET at the end. So did module_pct_up, which
is the single-byte version on the other screen. One arm of a family of four
behaving differently from the other three is worth a listing read on its
own.

What sent me there was not a failing case, because there was none: it was
tools/claimedaddr.py. The comment claimed H'22C86C and H'22CBF6, and both
are in its "unreached" class -- real V1 code that nothing calls. Reading
them showed why: H'22C86C is a BNE inside a H'FFFEC0 wait loop and H'22CBF6
is a BRA. Neither is a routine, so the comment had never been checked
against V1 at all, and the body had not either.

The general lesson is the one the dead-byte work kept teaching from the
other direction. A class of report that is "probably fine" gets a blanket
explanation in a tool's header -- here, "these are static helpers V1 writes
out inline" -- and the blanket then stands in for reading the entries. Nine
module routines were in that class. Eight were the blanket; one was this.
Every entry now carries its own note with the enclosing V1 routine and the
byte offset into it, so a new entry is visibly new.

The address classes, and why counting cannot finish the job
-----------------------------------------------------------

`tools/staleaddr.py` asks the cheapest useful question about an absolute
address in the C: how many times does each image's code name it? An address
V1 never names and V2 names often is V2's, whatever the data map says, and
that one question sorted 1,146 addresses into four classes and found most of
what the port had left behind.

It cannot finish, and the reason is worth stating precisely. The two
machines' RAM pages overlap. H'115CBA is 11 references in V1 and 150 in V2;
H'115C86 is 19 in V1 and 1 in V2; they are four bytes apart. No count and no
range rule can say which build a given SITE in the C came from, so 102
places in 43 addresses had no verdict at all -- and the header could only
say "read the routine".

`tools/bothsites.py` is that reading done mechanically, and the question it
asks has a yes-or-no answer: **does V1's own listing name the address inside
the V1 routine this C routine stands for?** The routine's V1 address comes
out of its doc comment, the span runs to the routine's own end, and because
the C factors helpers out of code V1 writes inline the search is retried in
the callers, two deep.

    83 of the 102   confirmed in the routine itself
    11              in routines nothing reaches -- transcription
     8              at file scope, where there is no routine to look inside
     0              left

The eight were read by hand and one of them was worth the whole exercise.
`ITEM_LIST_DISPLAY` is H'11AEF6, and all four `ITEM_*` macros carry V2's
addresses: H'11AE2A, H'11AE2C and H'11B08A do not occur once in V1's image.
H'11AEF6 is in the "both" class only because V1 uses it for something else
-- panel_strip_box's memo word for key 2, stored at H'2100C2 and read and
written at H'2102AE and H'2102E8, one word of the run H'11AEEC..H'11AF0E
whose every other word is V1-only. Nothing live reads the macros, so the
collision is harmless today; a store through ITEM_LIST_DISPLAY lands on a
word panel_strip_box depends on, so the day one of its five unreachable
users becomes reachable it corrupts a strip light rather than failing.

### Three span rules, two of them wrong

The yes-or-no question is only as good as the span, and the span rule was
wrong twice before it was right:

  * **to the next address V1 calls.** A routine's own branch targets are in
    the entry set, and so is any longword that happens to point inside it,
    so the span stopped a few instructions in. needle_position_set came out
    as H'204618..H'204692 when the H'115CBA it was being asked about is at
    H'2046AA. Fifty-two sites read as not-found from this alone.
  * **the first inline comment address, for a routine with no comment of
    its own.** That put isr_motors_12_body at H'209FBE -- a mid-routine arm
    -- and its span began past five of the table reads in question.
  * **the group heading above it**, the other obvious fallback, put
    panel_strip_box at H'210782, which is the routine AFTER it in V1.

The rule that works is the minimum of the last two, because a routine
starts no later than the earliest address any comment of its own or of its
group names. Each candidate on its own gets a real case wrong; neither wins
by argument.

### Two bugs that made the counting quieter

Both would have stayed invisible, because both reduce the number of things
reported:

  * **a definition on one line matched no span.** `live_spans` wanted a
    definition line ending in `)` or `{`, so `u8 picker_pos_low(void) {
    return REG8(0x001158CDUL); }` fell outside every span and the liveness
    test answered True by its own default. Every one-line routine in the
    tree counted as live however its comment described it, and
    picker_pos_low is NOT PLACED.
  * **a quoted code sample counted as a use.** sew_params_clamp's comment
    shows the two lines the C used to have, H'11A3E2 among them. That is
    the one thing in a file that is certainly not a use of the address, and
    it was the sixth of the six live V2-only sites the header called false.

The habit worth keeping from this: when a tool's header explains a whole
class in one sentence, the sentence is doing the work the tool was built to
do. Three of this session's findings -- module_size_step's missing
hoop-fits, ITEM_LIST_DISPLAY's collision, and the one-line-definition hole
-- were all inside a class that had a sentence like that over it.

Covered is not the same as aimed at
-----------------------------------

`coverage.dart --partial` answers "did ANY case execute this byte", and by
the end of the address work the answer was 46 bytes over eleven routines,
every one argued. That looked like the end of the coverage question. It is
not, because it is the wrong question for finding a V2 leftover.

`tools/armgaps.py` asks the right one of a single routine: did a case
BELONGING TO THIS ROUTINE execute the byte? An arm reached only through
some caller's case is compared -- the harness compares every write either
way -- but nothing is aimed at it. Nobody chose the state that takes it,
nobody will notice when it stops being taken, and a case whose name says it
tests the routine may be testing one side of every test in it.

`--own` asks that of all of them in one pass, and the answer was **38
routines of the 748 that have cases of their own**. Fifteen are closed, and
the shape of what was in them is worth recording, because it is the same
shape over and over: a two-sided test with cases on one side only.

    message_beep          18 of 38.  "message_beep" and "message_beep
                          (silent)" are two names for the same path: both
                          had a message that makes no noise, so the one
                          branch the routine exists for was reached by
                          neither.
    image_load            62 of 96.  The one case had a run count of one,
                          so the loop never ran: nineteen steps and not a
                          byte written. A case that asserts nothing.
    hitbox_redraw_run    186 of 324. Seven cases, every one stopping at the
                          `slot == 0' arm, so both blit branches -- the
                          pattern list's and the icon table's -- had
                          nothing aimed at them.
    screen_body_33       428 of 488. The body exists to tell two PAIRS of
                          alphabet screens apart and no case of its own
                          entered with H'35 or H'36. Its comment names a
                          V1-versus-V2 correction inside that very arm.
    stitch_size_screen    44 of 88.  Thirty-one cases, all with bit 2 of
                          H'FFFEE2 clear.
    adc_sequence_step    142 of 194. Three cases for a six-channel round
                          robin.
    screen_remember       46 of 86.  Four slots, two cases, and one of the
                          two out of range.

### Two traps in the spec, found by writing cases rather than reading them

**`"ADDR:N"` is a repeat count, not a width.** `seedFill` writes the same
byte N times, so `"115C5A:2": "0FA0"` writes H'A0 twice and the word reads
H'A0A0. The case still passes, because both sides see the same memory, so
nothing in `check.sh` could see it and the spec carried numbers nobody
meant. Four were in the tree, two of them written the same day the check
was. `tools/check.sh` refuses such a key now. The fill bases' own style is
the right one: `"0E2012:1": "00"` then `"0E2013:1": "10"`.

**A fill on a byte the routine recomputes sets nothing.** The first attempt
at `stitch_begin`'s missing arm filled H'115D94 and changed neither the
path nor the step count, because `sew_variant_load` copies H'12 bytes over
H'115D8E before the test and H'115D94 is byte 6 of them. The byte that
decides it is H'0E0106, in the variant row the copy reads. `tool/deadseed.dart`
catches the neighbouring fault -- a write the BUS throws away -- and this
one it cannot: the write sticks, and the routine overwrites it. An existing
case has a fill of the same ineffective kind and passes for an unrelated
reason.

Both are the same failure as a tool's header explaining a class away: a
case that looks like an assertion and is not. The step and write counts are
what tell them apart, which is why every case added here was checked
against the one it was modelled on for a DIFFERENT count.

### What --own gets wrong

Two false reports, and both belong to --own alone.

The first is a bare RTS after a tail-call JMP. gcc emits the epilogue and
the tail call makes it unreachable, so a routine whose last statement is a
call ends in two bytes nothing can run. Four of the 38 are that and nothing
else -- motor_1_cycle, motor_2_cycle, motors_cycle_all and
sew_variant_service -- and the shape to look for is a two-byte run at the
very end of the span with a JMP in front of it.

The second is a thunk.
`_isr_sci0_eri` and `_isr_sci0_txi` come out at nought of 38 bytes with 8
and 129 cases to their names, and nothing is wrong with either -- every one
of those cases is named after the thunk and enters the `_body` directly,
which is what a case should do.

### The whole list, settled

All 38 are accounted for, and every one that can be aimed at has been.
A fresh --own pass over all 8,053 cases MEASURES eleven, which is the
figure below rather than an argument for it:

    38      0/    38     8 cases  _isr_sci0_eri          thunk
    38      0/    38   129 cases  _isr_sci0_txi          thunk
    12    428/   440    11 cases  _draw_hline            argued dead
    10    234/   244     6 cases  _menu_repick           argued dead
     8    216/   224     9 cases  _module_thumb_page_on  argued dead
     2    140/   142     3 cases  _adc_convert_polled    argued dead
     2     28/    30     2 cases  _sew_variant_service   tail-call RTS
     2     48/    50     2 cases  _motor_1_cycle         tail-call RTS
     2     46/    48     2 cases  _motor_2_cycle         tail-call RTS
     2    102/   104     6 cases  _motors_cycle_all      tail-call RTS
     2   1936/  1938    85 cases  _isr_motors_12_body    argued dead

    27  closed, each verified at N of N by tools/armgaps.py
     5  already argued dead, and they are the same five that --partial
        reports: draw_hline's colour 1, menu_repick's `first == 0',
        module_thumb_page_on's two arms, adc_convert_polled's spin and
        isr_motors_12_body's INC
     4  a bare RTS after a tail-call JMP (motor_1_cycle, motor_2_cycle,
        motors_cycle_all, sew_variant_service)
     2  a thunk (isr_sci0_eri, isr_sci0_txi)

### bitmap_draw, and guessing against reading

bitmap_draw was the last of the 27 and the only one that resisted. Its two
gaps are H'207B22 and H'207CA2, and FIVE sets of arguments missed them:
both ends ragged inside one byte, the whole width, one pixel, ragged left
over several bytes, and the negative top that was already there. Each guess
came from reading the C and reasoning about which arm it was -- and the C
reads as four cases on (sh0, sh1), so the reasoning felt sound every time.

What settled it in one go was reading the BRANCH MAP off the listing and
matching each gap address to its arm:

    sh0 == 0, sh1 == 3   H'207AF0   covered
    sh0 == 0, sh1 != 3   H'207B22   NOT covered  -> x0 = 0, x1 = 1
    sh0 != 0, sh1 == 3   H'207B32   covered
    sh0 != 0, sh1 != 3   H'207B02   and mid decides: nought at H'207B0C
                                    (covered), otherwise H'207B16, where a
                                    mid of ONE is decremented to nought and
                                    H'207CA2 is that case -> x0 = 1, x1 = 5

The shift is x & 3 and nothing else, because H'140 * y is a multiple of
four -- which is why these are aimable at all, and the sort of fact that
has to come off pixel_address rather than out of the head.

The guess that is worth keeping as a warning is x0 = 1, x1 = 2. It looks
exactly like "both ends ragged inside one byte" and it is the H'207B0C arm,
which was already covered. A plausible description of an arm is not the
same as the arm.

### What the closing cost, and what it caught

Fifty-odd new cases for 26 routines, all passing, and not one of them
turned up a difference in the C. That is worth saying plainly: the arms
were unaimed, not wrong. What the exercise DID catch is three faults in the
spec and in the tools, every one of which made a case weaker than it looked
-- the repeat-count fill, the overwritten fill, and the one below.

**A fill can name the wrong slot.** module_hoop_fits reads the hoop centre
at a16 + 9 where a16 is H'1158FE + H'0C * H'115C6E, and H'115C6E is ONE in
its fill base -- so the offsets are H'115913 and H'115914. Two of its cases
fill H'115907 and H'115908, which are slot NOUGHT's and which the routine
never reads. They pass because the bytes they do set are the right ones for
the rest of the state.

And three attempts at that one routine, each wrong for its own reason, are
the clearest illustration of why a step count is the thing to watch:

  * a hoop of one does not make a design miss it. With a zero pattern
    extent every corner lands on hoopx/2 and the tests still pass.
  * the wrong slot's bytes changed nothing, and the step count said so.
  * H'FF for the offset is -1 scaled by ten, which moves the centre by ten
    against a hoop H'3E8 wide. H'80 is -128 and moves it by 1,280.

And the trap that fooled me before I had the full answer: `--every` makes a
SAMPLE, and a sample is not a smaller version of the answer. At
`--every 40` module_state_machine read as 64 of 854 bytes with two cases;
it is 854 of 854 with all 104. Every figure a sample prints is a floor, and
for a routine whose cases are many and similar the floor is nowhere near
the answer.
