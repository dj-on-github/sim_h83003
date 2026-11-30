# The forty-one routines whose address is not V1 code

Every routine's doc comment names the V1 address it stands for. Until now
nothing checked that the address *is* code: a comparison case runs the C
against whatever happens to be at the address, and a routine with no cases
is not run at all. `tools/claimedaddr.py` reads the first H'xxxxxx out of
each function's comment and asks what the V1 image holds there.

V1's application ends at H'23C940. Every 64-byte block from H'23D000 to
H'260000 is H'FF, H'1658 or nought -- V2's is bigger, and forty-one of the
C's routines carry an address V1 has no code at:

  * **11 filler** -- the address is inside V1's padding: H'FFFF, the H'1658
    the image is filled with, or a run of NOPs.
  * **2 rts** -- the address holds a single RTS. One of these,
    module_measure_second at H'23155E, turned out to be right: V1 really
    does stub screen H'20's box three, and H'227BF0 is the JSR that proves
    it. The other, stitch_params_reload at H'208A46, is the tail RTS of the
    routine before it, nothing in V1 calls it and nothing in the C calls it
    either.
  * **28 v2code** -- the address is H'240000 or above, which is past the end
    of V1's code. These are V2's own addresses, carried over untranslated.

None of the forty-one has a comparison case except module_measure_second,
so none of the rest is covered by anything. That is the point: the suite
says 5,0xx of 5,203 and these routines are not in the count at all.

Three outcomes are possible for each, and only reading V1 can say which:

  1. V1 has the routine somewhere else and the address wants finding, as
     module_measure_first's did (V2's H'241B36 is V1's H'2314EC, and the
     bodies are not the same routine).
  2. V1 has no such routine and its callers do not call it, as
     module_pattern_send's turned out -- no JSR anywhere in V1 names
     H'242ABC, and both of V2's call sites go straight past it in V1.
  3. V1 stubs it, as box three is stubbed.

The module layer is where almost all of them are: 38 of the 41 are in
app_module.c, app_modmath.c or app_press.c. That matches what the link
protocol work already found -- V1 talks to the embroidery module with a
smaller set of routines than V2 does -- and it is where the remaining
"the original did not return" cases live too, because a routine that waits
on the link cannot be tested without a module to answer.

## The list

```
  filler   H'23F424  pattern_record_at            app_modmath.c:175  H'FFFF repeated
  filler   H'23F8D6  link_counters_clear          app_module.c:296  H'FFFF repeated
  filler   H'23C3D6  module_minutes_left          app_module.c:999  NOPs
  filler   H'23F67C  stream_clear                 app_module.c:2837  H'FFFF repeated
  filler   H'23F6AA  module_slots_clear           app_module.c:3229  H'FFFF repeated
  filler   H'23C0C4  module_start_step            app_module.c:3370  NOPs
  filler   H'23E93A  module_design_corners        app_module.c:3867  H'FFFF repeated
  filler   H'23E6EC  module_block_draw            app_module.c:4057  H'FFFF repeated
  filler   H'23E5CE  module_stitches_walk         app_module.c:4128  H'FFFF repeated
  filler   H'23E59E  module_stitches_draw         app_module.c:4168  H'FFFF repeated
  filler   H'23C732  module_stop_sequence         app_press.c:55  H'1658 repeated
  rts      H'23155E  module_measure_second        app_module.c:3441  RTS and nothing else
  rts      H'208A46  stitch_params_reload         app_stitch.c:203  RTS and nothing else
  v2code   H'2481E2  link_owner_waiting           app_body.c:1381  above V1's code, so V2's own address
  v2code   H'2448D0  link_claim                   app_hitbox.c:543  above V1's code, so V2's own address  (comment says so)
  v2code   H'240350  pattern_half_extent          app_modmath.c:235  above V1's code, so V2's own address
  v2code   H'240176  pattern_run_extent           app_modmath.c:295  above V1's code, so V2's own address
  v2code   H'2412C8  module_run_step              app_modmath.c:648  above V1's code, so V2's own address
  v2code   H'248186  pause_button_draw            app_module.c:604  above V1's code, so V2's own address  (comment says so)
  v2code   H'2482A0  module_panel_box             app_module.c:774  above V1's code, so V2's own address
  v2code   H'2483E0  module_dots                  app_module.c:805  above V1's code, so V2's own address
  v2code   H'247858  module_speed_show            app_module.c:925  above V1's code, so V2's own address
  v2code   H'2410FE  module_ask_time              app_module.c:1028  above V1's code, so V2's own address
  v2code   H'247CF4  module_screen_free           app_module.c:1751  above V1's code, so V2's own address
  v2code   H'246E5C  module_hoop_reset            app_module.c:1920  above V1's code, so V2's own address
  v2code   H'242C84  module_nothing_to_report     app_module.c:2886  above V1's code, so V2's own address
  v2code   H'242C96  module_hoop_sewable          app_module.c:2896  above V1's code, so V2's own address
  v2code   H'244828  module_slot_is_plain         app_module.c:2913  above V1's code, so V2's own address
  v2code   H'248096  plot_pixel_back              app_module.c:2949  above V1's code, so V2's own address
  v2code   H'247E6E  module_area_clear_front      app_module.c:2956  above V1's code, so V2's own address
  v2code   H'248106  module_box_clear_back        app_module.c:2968  above V1's code, so V2's own address
  v2code   H'2448F8  module_fault_report          app_module.c:3178  above V1's code, so V2's own address
  v2code   H'247EE6  module_frame_front           app_module.c:3298  above V1's code, so V2's own address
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
or flash address before any code address.
