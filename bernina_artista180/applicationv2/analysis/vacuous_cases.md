# Twenty cases that were drawing a picture that is not there (fixed)

These twenty used to fail with "the original did not return" *and* "the
rebuild did not return": the V2 ROM itself ran past eight million steps
without coming back, so there was nothing for the comparison to compare.

The reason was not the item numbers. Every one of these cases builds its own
descriptor table in RAM -- at H'0E5000 for the item_preview family, at
H'0E9000 and H'115876 for the rest -- and fills the picture pointers in it
with literal addresses. Those addresses were carried over from the V3 spec
untouched: the remapping put the H'11xxxx and H'0Exxxx working store right
and left the ROM pointers alone. Five of them appear, between them 187,728
times across 401 fills:

    V3        V2        w x h
    H'34C6CD  H'349881  98 x 70
    H'34C8D3  H'349A87  34 x 34
    H'34BA1B  H'348BCF  103 x 13
    H'34BAE7  H'348C9B  103 x 13
    H'343D40  H'340EF4  (not a picture: a block of stitch data)

The V2 addresses were found by content: the bytes at the V3 address, taken
long enough to be unique, appear once in the V2 image. All five land in one
run of identical data -- V3 H'325CB5 to H'34D127 is byte for byte the same
as V2 H'322E69 to H'34A2DB -- so all five move by the same H'2E4C, which is
what makes the answer believable rather than a coincidence of five separate
searches.

Read through V2 the old pointers were not pictures at all. H'34C8D3 in V2
holds H'1204, H'4E2F where the header should be, so item_preview_plain's

    y0 = 0x14 - h / 2

wrapped -- y0 is unsigned -- and bitmap_draw walked sixty-five thousand
rows. The machine would hang the same way if anything ever pointed it there;
nothing does.

The twentieth case, screen_body_37 (a press on a colour box), needed one
thing more. With the pictures right it still did not return, and neither did
the ROM: the press reaches module_colour_run, which is a for(;;) waiting on
the module over the link, and no module ever answers in the harness. V3's
copy of that routine has fifteen instructions V2's has not, two of which
turn back before the wait starts, and one of those fires on the seeded state
-- which is why the V3 spec's version of this case returns in 213,696 steps
and V2's did not return in four hundred million.

That is a real difference between the builds and is written down in the C.
The case now seeds H'114D0F to nought so that V2's own first test -- the one
before the loop -- sends it back. It exercises screen body H'37, touch_hit,
module_busy and message_show_held as it was meant to, and comes back in
213,640 steps against V3's 213,696.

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
