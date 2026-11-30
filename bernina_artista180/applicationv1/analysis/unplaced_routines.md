# The forty-one routines whose address is not V1 code

Every routine's doc comment names the V1 address it stands for. Until now
nothing checked that the address *is* code: a comparison case runs the C
against whatever happens to be at the address, and a routine with no cases
is not run at all. `tools/claimedaddr.py` reads the first H'xxxxxx out of
each function's comment and asks what the V1 image holds there.

V1's application ends at H'23C940. Every 64-byte block from there to
H'260000 is H'FF, H'1658 or nought -- V2's is bigger, and forty-one of the
C's routines carry an address V1 has no code at:

  * **3 filler** -- the address is inside V1's padding: H'FFFF, the H'1658
    the image is filled with, or a run of NOPs.
  * **2 rts** -- the address holds a single RTS. One of these,
    module_measure_second at H'23155E, turned out to be right: V1 really
    does stub screen H'20's box three, and H'227BF0 is the JSR that proves
    it. The other, stitch_params_reload at H'208A46, is the tail RTS of the
    routine before it, nothing in V1 calls it and nothing in the C calls it
    either.
  * **36 v2code** -- the address is H'23C980 or above, past the end of V1's
    code. These are V2's own addresses, carried over untranslated.

Only module_measure_second has a comparison case. The other forty are not
covered by anything the suite measures: it says 5,092 of 5,203 and they are
not in the count.

## What the call graph says

`tools/placecall.py` takes the other end. For each unplaced routine it finds
the C routines that call it, keeps those whose own V1 address is real -- it
must be an address V1 actually calls, because the dead regions disassemble
into plausible instructions; H'23C25C reads as CMP.B #H'71,R6L -- and lists
the calls that V1 routine makes which no other C routine has claimed.

    10  no caller in the C at all
    21  every caller is itself unplaced
     9  at least one caller is placed

Of the nine, five have NOTHING unclaimed in their caller's call list:
link_counters_clear, module_fault_report, module_measure_second,
module_screen_free and module_start_step. V1's caller calls twelve or
thirteen routines and every one of them belongs to some other routine in
this build -- so V1's caller does not call these at all. That is the same
evidence that settled module_pattern_send, where no JSR in V1 names
H'242ABC.

The four that do have something unclaimed:

    link_claim               module_state_0D  H'22BEC4 -> H'231F46
    module_area_clear_front  module_design_outline -> H'2005E8
    module_design_corners    module_design_outline -> H'2005E8
    module_hoop_reset        hoop_nudge_screen -> seven in H'2368xx..H'236AB8

H'2005E8 is one of the floating-point helpers, which this build does not
name in a comment, so those two are noise. H'231F46 is a sixty-instruction
state machine on H'110CB1, not the fourteen-instruction owner latch
link_claim is -- so module_state_0D does not call link_claim either, and
one of its twenty-odd sites is now accounted for. The seven in the nudge
region are hoop_nudge_screen's eight direction handlers, of which the C
names one address for all of them.

So the weight of the evidence is that these forty are V2-only: V1's
application is smaller and its callers go straight past them. Each still
wants a reading of its caller to be certain, and three outcomes remain
possible for any one of them:

  1. V1 has the routine somewhere else and the address wants finding, as
     module_measure_first's did (V2's H'241B36 is V1's H'2314EC, and the
     bodies are not the same routine).
  2. V1 has no such routine and its callers do not call it.
  3. V1 stubs it, as box three is stubbed.

Thirty-eight of the forty-one are in app_module.c, app_modmath.c or
app_press.c. That matches what the link-protocol work already found -- V1
talks to the embroidery module with a smaller set of routines than V2 does
-- and it is where the remaining "the original did not return" cases live
too, because a routine that waits on the link cannot be tested without a
module to answer.

## The list

```
  filler   H'23C3D6  module_minutes_left          app_module.c:999  NOPs
  filler   H'23C0C4  module_start_step            app_module.c:3370  NOPs
  filler   H'23C732  module_stop_sequence         app_press.c:55  H'1658 repeated
  rts      H'23155E  module_measure_second        app_module.c:3441  RTS and nothing else
  rts      H'208A46  stitch_params_reload         app_stitch.c:207  RTS and nothing else  (comment says so)
  v2code   H'2481E2  link_owner_waiting           app_body.c:1381  above V1's code, so V2's own address
  v2code   H'2448D0  link_claim                   app_hitbox.c:543  above V1's code, so V2's own address  (comment says so)
  v2code   H'23F424  pattern_record_at            app_modmath.c:175  above V1's code, so V2's own address
  v2code   H'240350  pattern_half_extent          app_modmath.c:235  above V1's code, so V2's own address
  v2code   H'240176  pattern_run_extent           app_modmath.c:295  above V1's code, so V2's own address
  v2code   H'2412C8  module_run_step              app_modmath.c:648  above V1's code, so V2's own address
  v2code   H'23F8D6  link_counters_clear          app_module.c:296  above V1's code, so V2's own address
  v2code   H'248186  pause_button_draw            app_module.c:604  above V1's code, so V2's own address  (comment says so)
  v2code   H'2482A0  module_panel_box             app_module.c:774  above V1's code, so V2's own address
  v2code   H'2483E0  module_dots                  app_module.c:805  above V1's code, so V2's own address
  v2code   H'247858  module_speed_show            app_module.c:925  above V1's code, so V2's own address
  v2code   H'2410FE  module_ask_time              app_module.c:1028  above V1's code, so V2's own address
  v2code   H'247CF4  module_screen_free           app_module.c:1751  above V1's code, so V2's own address
  v2code   H'246E5C  module_hoop_reset            app_module.c:1920  above V1's code, so V2's own address
  v2code   H'23F67C  stream_clear                 app_module.c:2837  above V1's code, so V2's own address
  v2code   H'242C84  module_nothing_to_report     app_module.c:2886  above V1's code, so V2's own address
  v2code   H'242C96  module_hoop_sewable          app_module.c:2896  above V1's code, so V2's own address
  v2code   H'244828  module_slot_is_plain         app_module.c:2913  above V1's code, so V2's own address
  v2code   H'248096  plot_pixel_back              app_module.c:2949  above V1's code, so V2's own address
  v2code   H'247E6E  module_area_clear_front      app_module.c:2956  above V1's code, so V2's own address
  v2code   H'248106  module_box_clear_back        app_module.c:2968  above V1's code, so V2's own address
  v2code   H'2448F8  module_fault_report          app_module.c:3178  above V1's code, so V2's own address
  v2code   H'23F6AA  module_slots_clear           app_module.c:3229  above V1's code, so V2's own address
  v2code   H'247EE6  module_frame_front           app_module.c:3298  above V1's code, so V2's own address
  v2code   H'23E93A  module_design_corners        app_module.c:3867  above V1's code, so V2's own address
  v2code   H'23E6EC  module_block_draw            app_module.c:4057  above V1's code, so V2's own address
  v2code   H'23E5CE  module_stitches_walk         app_module.c:4128  above V1's code, so V2's own address
  v2code   H'23E59E  module_stitches_draw         app_module.c:4168  above V1's code, so V2's own address
  v2code   H'246102  module_screen_tick           app_module.c:4189  above V1's code, so V2's own address
  v2code   H'245848  module_turn_clear            app_module.c:5858  above V1's code, so V2's own address
  v2code   H'245848  module_turn_fits             app_module.c:5891  above V1's code, so V2's own address
  v2code   H'242ABC  module_pattern_send          app_module.c:6042  above V1's code, so V2's own address
  v2code   H'242D46  module_can_talk              app_press.c:26  above V1's code, so V2's own address
  v2code   H'2408C6  pattern_mark_ready           app_press.c:273  above V1's code, so V2's own address
  v2code   H'247D12  module_identify              app_press.c:371  above V1's code, so V2's own address
  v2code   H'2464DA  module_link_once             app_service.c:430  above V1's code, so V2's own address
```

Run `python3 tools/claimedaddr.py --all` for every routine, including the
716 whose address does look like code and the 56 whose comment names a RAM
or flash address before any code address. Run
`python3 tools/placecall.py --all` for the call-graph evidence on each.

## Every V1 screen handler is accounted for

A routine that calls touch_hit (H'20DD0C) is a screen's press handler and
nothing else. V1's image has exactly fifty-five of them, and as of this pass
every one is claimed by a routine of this port's that has cases of its own.
The tool is six lines:

    for each instruction in V1's code:
        if it calls H'20DD0C:
            walk back to the preceding RTS -- that is the routine's entry
            report the entry, and whether any .c file names that address

The two it reported unclaimed are now placed:

    H'227520   module_panel_screen   six boxes, an if-chain, no box seven
    H'21D042   trim_screen           three boxes, values H'53, H'54, H'19

That closes the set, and it settles seven of the port's screen handlers the
other way. These have no V1 address and nothing in the C calls them --
the dispatcher routes to no such handler and no table holds the address:

    choice_screen_17A        choice_screen_1E3
    menu_embroidery          menu_four_ways
    module_menu_screen       module_version_screen
    screen_slot_two_screen

Each now carries the UNREACHABLE note, with both halves of the argument in
it. They are V2's screens, carried over by the port and reachable in
neither build.

stroke_pick_screen is not one of them: it is the shared body of
stroke_pick_screen_a and stroke_pick_screen_b, which both have cases.

## Thirty-five V2 addresses down to ten

tools/claimedaddr.py's "v2code" class is a routine whose comment names an
address at or above H'23C980 -- past the end of V1's code at H'23C940 -- so
the address is V2's, untranslated. There were thirty-five. Ten are left.

Seven were placed by reading the one caller that settles them:

    module_hoop_reset      H'246E5C -> H'236AB8
    module_slot_is_plain   H'244828 -> H'2343C2
    module_turn_fits       H'245848 -> H'2336E8
    module_run_step        H'2412C8 -> H'231F46
    module_hoop_screen     (none)   -> H'225394
    module_panel_screen    (none)   -> H'227520
    trim_screen            H'2229E2 -> H'21D042

Eighteen more went the other way. A routine whose every caller is
unreachable is unreachable, and that closes transitively: module_fetch_step
and module_screen_tick are each the head of a chain, and module_menu_screen,
module_slots_clear, module_pattern_send, module_pause_toggle and
module_ask_time have no caller at all. Each now carries the UNREACHABLE note
with its own chain written into it:

    module_screen_tick   module_stitches_draw   module_stitches_walk
    module_block_draw    pattern_record_at      plot_pixel_back
    module_frame_front   pattern_half_extent    pattern_run_extent
    module_stop_sequence pattern_mark_ready     stream_clear
    module_slots_clear   module_panel_box       module_pattern_send
    module_speed_show    module_ask_time        module_identify
    module_link_once     link_owner_waiting     module_nothing_to_report

module_fault_report and module_can_talk joined them from the other
direction: the hoop-screen, panel-screen and module_run_step passes took
away every one of their call sites.

The ten that are left all have a live caller, so each has a V1 routine to
find:

    link_claim              six sites, and analysis/inherited_from_v2.md
                            section 8 is about this one
    link_counters_clear     module_state_clear, module_block_draw
    module_area_clear_front module_design_outline
    module_box_clear_back   module_colour_swatch
    module_design_corners   module_design_outline
    module_dots             module_dots_large, module_dots_small
    module_hoop_sewable     module_start_step
    module_minutes_left     module_state_0E
    module_screen_free      module_settings_screen
    module_start_step       module_sew_screen

## The v2code class is closed

Every entry claimedaddr.py reports as filler, rts or v2code now carries its
reason in the routine's own comment, and the tool tags them "(comment says
so)". Four phrases do it: NOT PLACED, UNREACHABLE, NO V1 ADDRESS and
ADDRESS IS RIGHT.

The last five were settled by reading the caller rather than searching for
a routine, and four of the five turned out not to be routines at all:

    module_area_clear_front  inlined at H'235028, inside module_design_outline
    module_design_corners    inlined at H'23505A, inside the same routine
    link_counters_clear      inlined in module_state_clear at H'23284A, which
                             has no call at all in its first H'96 bytes
    module_minutes_left      UNREACHABLE. module_state_0E's two calls went
                             when that arm was read against V1's state H'0C
                             at H'22C830, and four of the addresses the
                             routine works through -- H'11A35C, H'11A360,
                             H'11F37C and the H'11EF39 that chose the mode --
                             do not occur once in V1's image
    link_claim               NO V1 ADDRESS. H'114D71, the byte it holds the
                             owner in, does not occur once either. Three of
                             its six call sites went in this pass; the three
                             left each want their own V1 arm read

A helper the port made because two places want it is not a fault, and it is
not a V1 routine either. Those keep no address rather than a wrong one, so
the report stays usable.
