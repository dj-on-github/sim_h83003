# Twenty cases where the original does not return either

These twenty fail with "the original did not return" *and* "the rebuild did
not return". They are not evidence about the C: the V2 ROM itself runs past
eight million steps without coming back, so there is nothing for the
comparison to compare.

    item_preview_plain
    item_preview cat=05 (plain)
    item_preview cat=0F (plain)
    queue_entry_reset                       (and seven more of its family)
    pattern_reset_current (the dialog is up)
    screen_body_10 (just arrived)           (and the other stitch set)
    screen_body_17 (just arrived)           (and a plain pass)
    screen_body_18 (just arrived)           (and two more)
    screen_body_37 (a press on a colour box)

All twenty reach item_preview_plain, which is 99 instructions and lines up
with V3's exactly:

    const u32 src = REG32(item_descriptor(item) + 0x0C);
    const u16 w = header_word_0(src), h = header_word_1(src);
    const u16 x0 = 0x009A - w / 2, y0 = 0x0014 - h / 2;
    bitmap_draw(x0, y0, w + x0, h + y0, src, LCD_FRAME_A);

y0 is unsigned. A picture more than H'28 pixels tall makes it wrap to near
H'FFFF, and bitmap_draw then walks sixty-five thousand rows. The machine
would hang the same way; nothing here is wrong with the reconstruction.

What is wrong is the case. The item number each one seeds was chosen against
V3's pattern data, and in this image the descriptor at that number points at
a picture of a different size. Putting them right means picking item numbers
out of the V2 catalogue rather than translating V3's, which is a data job
rather than a code one and has not been done.

They are left in the spec, and counted as failures, rather than removed:
removing them would flatter the score for a reason that has nothing to do
with the C being right.

# Twelve cases that were comparing the top of the stack

queue_edit_press (eight) and queue_entry_delete (four) failed on H'11FF7C and
above and nowhere else. Below that they agree byte for byte -- 4,585 and
4,778 addresses each, every one the same.

What puts anything up there is list_delete:

    n = (REG16(base) - at) << 1;
    mem_copy(slot, slot + 2, n);

When `at` is past the count -- which queue_entry_delete arranges, because it
calls list_delete `run` times with the same position and the count comes down
each time -- the subtraction wraps and `n` is most of a sixty-four kilobyte
copy. It runs off the end of the list at H'11AFC0 and up through RAM to the
top of it. The V2 ROM does it too: both sides make exactly 320 writes into
H'11FF60-H'11FFFF, from their own copy loops.

What lands there is therefore whatever the source held, and above H'11FF7C
the source is the application's own stack, which the two boots leave
differently: they run different code to do the same work, so they push
different things. That is the last of the 124 bytes of H'110000-H'11FFFF the
two boots still disagree about, and it cannot be made to agree.

So those twelve cases now carry `"exclude": ["11FF00:0100"]` -- the top
two hundred and fifty-six bytes of RAM, which is stack and nothing else.
Nothing in the V2 image names an address in H'11FFxx at all; anything that
reaches there is a runaway pointer, in both builds equally.

# Ten cases that were comparing a copy of a running timer

itu1_borrow (H'24296A) puts ITU1's counter away before it takes the timer
over:

    H'2429A2  MOV.W @H'FFFF72:16,R6
    H'2429A6  MOV.W R6,@H'11F0E0:24

H'FFFF72 is TCNT1. The harness already leaves the five timer counters out of
every comparison, for the reason written down beside that list: what a
free-running counter holds depends on how many instructions have gone by, and
the two sides never execute the same number. The copy in RAM is the same
value and just as unknowable, but it was not excluded, so ten cases failed on
H'11F0E0 and H'11F0E1 and nothing else -- itu1_borrow itself, and the three
routines that reach it: module_talk_end, module_restart and module_run_step.

Those four families now carry `"exclude": ["11F0E0:0002"]`. It is not put in
the tool's global list beside H'FFFF71-H'FFFF74 because the RAM word is at a
different address in each build, and that list is shared with the V3 spec.

# Two cases that were comparing a millisecond counter

module_key (73, moving) and (79, moving) failed on H'114D94 and nothing else.
ms_counters_tick, the millisecond interrupt's counter routine at H'20AF84,
steps six words there -- H'11A3E4, H'114D92, H'114D96, H'114D98, H'114D9A,
H'114D9C down, and H'114D94 up by two -- so what any of them holds is a count
of how many interrupts have fired, which is a count of cycles. The two boots
never agree on that: H'114D93 is written ten times in the original's boot and
two hundred and forty-five times in the rebuild's.

pedal_hold_service puts H'114D94 back to nought, correctly and in both, but
the original's high byte was already nought and the rebuild's was not, so
only one of them counts as a change. The module_key family excludes
H'114D94:0002 for it.

That is the last of the boot difference worth naming. H'110000-H'11FF7F is
down to twenty-eight bytes and every one of them is a counter of this kind:
H'114D92-H'114D9D, H'11A3E5 and H'11A55F are the millisecond words, and the
H'11A52E-H'11A55B block is the readings taken with them.
