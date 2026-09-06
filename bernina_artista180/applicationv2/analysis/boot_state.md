# What still differs between the two boots

After the two images are booted -- the original 1,900,000 steps, the rebuild
2,384,000 (see "bootRebuilt" in routines.json) -- the application's RAM,
H'100000 to H'11FF7F, differs in 138 bytes. It used to differ in 6,963. What
fixed the bulk of it was cold_start: the initialised-data copy took its
source start from V3, and so did every address in the clear list.

What is left falls into three groups.

  * H'114D81, H'114D93-H'114D9D. Small, and not looked at.

  * H'11A38B to H'11A55F, the live parameter block, and H'11AE2A to H'11B08B
    with it. The original has values there and the rebuild mostly noughts.

  * H'11FF6D to H'11FF7F, which is the application's own stack. Nothing
    reaches those addresses by name; they are what the boot left on it.

The second group is one difference, and this is as far as it has been
followed.

H'11A4B6 is written twice in the original boot, once by the clear and once at
H'206526, which is inside stitch_variants_build. The rebuild writes it once.
stitch_variants_build is only reached through pattern_make_current, and
pattern_make_current is only reached through panel_service, which picks what
to redraw from the bits in H'11A3BA. After the boot that byte holds H'A8 in
the original and H'A3 in the rebuild: bit 0 up in the rebuild and bit 3 up in
the original, so the original ran redraw_full and the rebuild ran
redraw_pattern instead.

Bit 0 is set at H'207486 in the original, which is in panel_selection_check,
on the arm that runs when there is no queue position, H'114D82 has not got
bit 1, and H'11A4B4 and H'11A4B5 agree. panel_selection_check itself is
identical in the two images -- 214 instructions, all of them lining up -- so
it is being handed different inputs, and the difference is further back
again.

Watching H'11A3BA through both boots gives the routines that write it:

    original   ?        ?        sew_watch_67D  sew_set_67D_5
               ?        panel_selection_check   redraw_full x3
    rebuild    item_flags_clear  sew_watch_67D  sew_set_67D_5
               sew_running_flags redraw_pattern x2
               panel_selection_check             feed_position_set

The two middle pairs match. The ends do not, and the rebuild draws the
pattern where the original draws the whole panel. That is where to pick this
up.

Note that the step counts cannot be compared: the two images run different
code for the same work and are out of phase from the first application call,
so "the first step at which memory differs" reports the stack and nothing
else. The way in is by which routine wrote a byte, not by when.
