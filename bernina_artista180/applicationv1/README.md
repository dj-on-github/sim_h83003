# Application, V1 — the NMMV01.47 build

The same job as `../application` and `../applicationv2`, against the oldest of
the three images. `../application` rebuilds **V3.01** from
`Bernina180_20260816.bin`; `../applicationv2` rebuilds **V2.08** from
`MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin`; this rebuilds
**V1.47**, dated Februar 98, from `host/artista_180_flash_v1.bin` by way of
`../artista180_v1_flat.bin`.

    make                         # -> app.bin, app.sym, mergeapp
    tools/check.sh               # build, splice, run every case
    tools/check.sh touch_hit     # one routine, in full

**Read `analysis/image_layout.md` first.** The V1 image is a flash image, not
a memory dump: 0x8000 of boot ROM, then 3 MiB of flash at `H'200000`, then a
trailer. Read flat, nothing is where the code says it is.

## Status

The mechanical port is done and the hand pass is well advanced. What the
port left behind was V2's logic on V1's addresses; what is here now is
routine after routine read against V1's own disassembly and corrected.
The figures that say how far that has got:

| | |
| --- | --- |
| comparison cases | 8,007 |
| of those, passing | see `tools/check.sh`; the last full run was **8,007 of 8,007** |
| cases whose difference is PINNED | 3, all of them screen_body_2B's, and explained below. `"expectDiffer"` names the four addresses that must differ and the value the ORIGINAL leaves at each, so the case passes only on exactly that difference and fails on a fifth address or a changed value |
| cases that wait for ever and say so | 36, marked `"neitherReturns": true`. Both sides hang in them, which is agreement rather than disagreement, so they PASS now and fail if either side ever returns. Most also have a twin that uses `held` to satisfy the wait and compare the code beyond it |
| routines a case enters | 933 of the 1,138 in the symbol file |
| of those, covered to the byte | 922 of the 933 |
| bytes no case runs, in the 11 that are short | 46. Eighteen are inside libgcc; the other twenty-eight are seven arms, and every one has a checked argument for why nothing can reach it |

No case enters 205 of the symbols at all. Thirty-six of those are not
routines -- switch tables, constant pools, gcc clones, libgcc -- and all
169 that are say in their own comment why: UNREACHABLE, NOT AN ENTRY, NOT
PLACED, NOT ENTERED BY ANY CASE. `tools/unentered.py` is what checks that,
so the figure here can be re-measured rather than believed.

Twenty-nine of them were found by `tools/claimedaddr.py` only after its
comment scanner was fixed to read the block above the routine rather than
the section header above that. Their doc comments were naming a V2
address: H'242C44 for module_is_idle, H'242CD8 for stop_key_down, and
twenty-seven more, all of them past H'23C940 where V1's code ends.

The 68 bytes are spread over seventeen routines and no routine has more
than ten: menu_repick 10 and module_thumb_page_on 8 are arms already
annotated as dead by arithmetic, 18 are inside libgcc's own helpers, and
the rest are fours and twos each with a note of its own --
service_motor_home's loop_tick, module_service_tail's timer arm,
module_switches_ask, module_switches_toggle, module_present_edge.

It was 464 bytes over nine routines in the module link family when this
section was written, then 250 over twenty-one. What shrank it is the `held`
input: `link_send_start` puts H'01 in H'11EEC0
and only the receive interrupt puts it back, so the `link_wait_idle` after
it spends its hundred passes and answers nought whatever else is true, and
everything past it was out of reach of any case. An address whose READS
answer a fixed byte for the whole run reaches it where a seed cannot,
because the routine sets the byte itself after the seed. Cases now enter
these routines with the wait already satisfied, and module_hoop_reset,
module_hoop_home, module_hoop_leave, module_settings_screen,
module_sew_step, module_park and service_foot_calibrate are all off the
list altogether -- module_settings_screen's own comment had said NO CASE
REACHES THE THREE ARMS BELOW, and all four of them are reached now. `analysis/failure_kinds.md` has the mechanism, what it cost and
the four cases that mark where it stops being honest.

The rest is still read instruction by instruction in the original instead,
which is how module_hoop_home's one real difference was found.

### Three calls the C was getting wrong

The reason for reaching past those waits is that code no case can enter is
code nothing checks. Three real differences came out of it, two of them
calls the C simply did not make and one a call to the wrong routine:

* `module_sew_screen`'s box H'01 arm never called `embroidery_panel_save`.
  Its own comment said H'22815C "is not placed, so it is not written", and
  that sentence was stale -- H'22815C is `embroidery_panel_save` in
  app_press.c, whose comment names it alongside H'228118. The four
  stitch-screen cases disagreed on 4,858 bytes of frame buffer the moment a
  case could reach that far.
* `stitch_size_screen` was missing its whole clear-key block. V1 runs
  `screen_leave_check` at H'218A5C on both paths through the routine and
  redraws the offset numbers when the code is H'7C; the C went straight
  from the fresh block to the touch test.
* `screen_touch`'s H'72 arm called the wrong routine. V1 calls H'21421C,
  `preview_stroke_draw`, on each of its two screen arms; the C called
  `stitch_stroke_toggle`, which is H'214624 and draws nothing at all.
  V1 does not reach H'214624 anywhere between H'21C308 and the
  `hold_start`.

Each has cases that reach it and that fail against a build with the fix
taken out again; that was checked both ways before any of them went in.

The last two were found statically, by `tools/missedcall.py`, which reads V1's
instructions at every claimed address and asks whether the C body names
the routines V1 calls from there. It reports 2 routines of 680 now, both written up as false. The
same pass also merged `buffer_fill`, a second C name for H'20B5A6, into
`lcd_buffer_fill`, and corrected `config_to_eeprom`'s comment, which opened
with V2's H'209FB0 while its own last line gave the right answer.

The three pinned differences are one routine and one cause, and they are
the only place in the tree where the two builds behave differently at
all.
`sew_settings_screen` reaches `message_show_held` with an UNINITIALISED
local, which is what H'218458 does -- H'21847C leaves the index slot as
the caller's frame left it, and only a hit writes it. V1's frame holds
H'403C there and gcc's H'5888, so the two latch different values into
H'115896 and paint different boxes. The routine itself has twelve cases of
its own, all passing, because a case that enters it directly finds H'FFFF
in the slot on both sides.

Four bytes differ in each of the three. Two of them are the index word
itself: H'115896 and H'115897 are where `message_show_held` stores its
argument. The other two, H'10C41A and H'117972, are the box state bytes the two
indices pick, and the derivation closes exactly. `message_show_held` calls
`hitbox_set_state(msg, msg, 1, 0)`, which computes
`HITBOX_TABLE + (short)(u16)(H'12 * index)` and stores at +H'10. Working
backwards from each observed address:

    original  index H'403C   H'12*H'403C mod H'10000 = H'8438 = -31688
                             H'10C41A - H'10 + 31688 = H'113FD2
    rebuild   index H'5888   H'12*H'5888 mod H'10000 = H'3990 = +14736
                             H'117972 - H'10 - 14736 = H'113FD2

Two different garbage indices, two different addresses, and both give the
SAME table pointer -- H'113FD2, which is what the screen body's own
descriptor block leaves in H'11A672, not the H'0E5000 the case's fill
starts it at. That agreement is the check: nothing else would make the two
sums meet.

It is worth saying that this was doubted and written up as unexplained
first, because the sums were done with the fill's table pointer instead of
the run-time one and so missed by H'31FD2. The lesson is the same one the
dead-byte claims taught: the arithmetic has to use the value the machine
has at that moment.

Nothing is EXCLUDED to make them pass. Instead the three cases pin the
difference: `"expectDiffer"` names those four addresses and the value the
ORIGINAL leaves at each, and a case passes only when the differing set is
exactly those four with exactly those values on V1's side. So the other
29,883 bytes each of those cases writes are asserted as they always should
have been, the four are recorded in the spec rather than re-derived from a
failure every run, and a fifth address -- or a change in V1's side --
fails. The rebuild's values are printed but not pinned, because gcc's frame
garbage moves with codegen while V1's cannot move at all.

The garbage also cannot be equalised, which was tested rather than
assumed: filling the whole frame region with H'00, and again with H'5A,
leaves both values exactly as they were, so what each side reads is written
during the routine by its own drawing and not left lying in the stack
beforehand.

### Reading the figures

`analysis/failure_kinds.md` is the guide to how a case can mislead, and it
is worth reading before trusting any number here. The three outcomes a
case can have are not interchangeable -- a mismatch tells you which byte
is wrong, a hang tells you nothing -- and a passing case can still be
measuring nothing at all. Ten ways that happens are written up there, each
one found the hard way:

  * a case that sets a byte the routine derives from another one first
    (178 screen_action cases drove one arm of a sixteen-way dispatch)
  * a case with no `boot`, reading a table through a pointer that is still
    H'FFFFFFFF
  * a case whose fill names a V2 address, so it sets a byte nothing reads
  * a case comparing a result register wider than the routine answers in
  * the step cap, which makes an unfinished case look like an untested arm
  * a wait for a module that is not on the other end of the link
  * a countdown only the millisecond handler moves
  * a fill the bus throws away: 111 cases named H'FFFFB5 to say which byte
    had arrived, and that register is read-only to the CPU, so between
    them they tested one value instead of twelve
  * a key the base already has, which `composeFill` keeps in the BASE's
    place -- so a case repeating a blanket zero lands in front of the
    per-byte set-up that follows it and changes nothing
  * a degenerate hitbox: a box of (0,0,0,0) makes hitbox_rect_inset ask
    for draw_rect(2, 2, H'FFFE, H'FFFE), which is what sixty-six screen
    body cases were spending their whole budget on

## How far V1 is from V2

Much further than V2 was from V3. That port was a relayout: 87.9% of
instructions aligned and the RAM moved by under a kilobyte. This one is a
different program — 22% smaller, and the RAM moved by 16,000 to 39,000 bytes
in a hundred-odd blocks.

Of V2's 781 named routines, by how much of each lines up (`analysis/functions.txt`):

| | |
| --- | --- |
| identical, modulo addresses | 268 |
| near — 90% or more | 112 |
| part — half or more | 167 |
| mostly new | 121 |
| new or absent entirely | 113 |
| (of all of them, no V1 entry found at all) | 180 |

So roughly 380 routines come almost free, and 400 need real work, of which
230-odd have to be read out of the V1 disassembly from scratch.

## Differences already known

  * **The upper flash moved and the settings did not.** The 1 MiB device is at
    `H'400000` in V1 against `H'500000` in V2, so the item catalogue is at
    `H'400000`; but the code reads the settings through an `H'5xxxxx` alias of
    the same part, at the same `H'57FF80` V2 uses. See
    `analysis/image_layout.md`.
  * **Item categories are numbered one lower.** V1 category 2 is V2 category
    3, so V2 inserted one. `item_preview` picks its three styles by category
    band, so those bands move -- and so do four other places the shift was
    missed in and has now been corrected: `screen_request`'s two menu keys
    (H'03 and H'02, not H'04 and H'03), `menu_category`'s three boxes
    (H'11, H'12, H'13), `category_wanted`'s four list thresholds, and
    `help_by_category`'s eleven records.
  * **The version string is `NMMV01.47`,** `Februar 98`. Two pieces of code
    compare against it -- `config_block_check` against the flash copy at
    `H'57FFB0`, and `module_identify` against the module's reply -- so it has
    to be the original's. `vectors.S` says so at length.
  * **`screen_dispatch` is bigger in V1,** not smaller, and does not line up
    from its first instruction. The tables themselves are now settled --
    seventy-two screens against V2's seventy-eight, and every arm checked
    against the C -- so what is left is the shape of the routine around
    them, not which screen goes where. See `analysis/screens.md`.

## The tools

### Running the cases

    tools/check.sh                      build, splice, run every case
    tools/check.sh touch_hit            one routine, in full
    CAP=0 tools/check.sh                no step cap, over two hours
    IMG=/tmp/mine.bin tools/check.sh X  its own merged image, so a
                                        one-routine check can run beside
                                        a full one

`tools/tally.py` does the counting and its header explains why the three
kinds of failure must not be added together.
`dart run tool/hang_profile.dart <spec> <case> --side original` says where
a case that does not return is spending its steps, and whether it would
return at all with a bigger budget -- sixteen cases this session turned out
to be only short of steps.

### Finding what the cases do NOT test

    tools/armgaps.py module_state_machine     the runs of bytes inside one
                                              routine that no case executes
    dart run tool/coverage.dart <spec> --rebuilt IMG --partial FILE
                                              every routine, ranked
    dart run tool/coverage.dart <spec> --rebuilt IMG --map NAME,NAME
                                              the same, by routine

This is the half of the question "which cases fail" leaves out, and it is
where most of this session's corrections came from: an arm no case enters
is exactly where V2's logic survives, because nothing ever disagrees with
it. Read `tools/armgaps.py`'s header before trusting a gap -- three of the
ways it misleads are written down there.

Pass `--rebuilt`. Without it coverage reads the `/tmp/appv1_merged.bin` the
spec names, which `tools/check.sh` rewrites, while `app.sym` beside it is
current -- a stale image measured against fresh symbols, and nothing says
so. And `--steps` is the CAP, not the limit: it follows the three rules
`compare_routines` uses, so a case's own `"steps"` is honoured under it and
`"uncapped": true` is exempt. It used to be applied flat, which made the
`--partial` figures move with the flag: at `--steps 10000000` the same tree
read hoop_nudge_screen at 186 of 210 bytes and module_switches_ask at 88 of
94, and nothing was wrong with either -- their cases carry
`"steps": 400000000` and the flat cap stopped them inside a module-link
delay.

### Checking the claims the comments make

    python3 tools/claimedaddr.py        is the address V1 code at all
    python3 tools/v2addr.py             is it the address applicationv2
                                        claims, so never translated
    python3 tools/notplaced.py          does one comment write off an
                                        address another claims
    python3 tools/reach.py              is a routine the comments call
                                        UNREACHABLE reachable after all
    python3 tools/unentered.py FILE     does every never-entered routine
                                        say why

All five report nothing outstanding, which is the point: each was written
after a claim made in prose turned out to be stale, and between them they
mean a wrong address has to survive five mechanical checks rather than one
reading. `reach.py` is the newest -- it builds the call graph out of the
sources and walks it from the firmware's real entries, so "UNREACHABLE in
this build" is checked rather than believed.

### Finding differences without running anything

    tools/storeaudit.py --class both    the absolute addresses each routine
                                        WRITES, V1's code against the C's
    tools/staleaddr.py                  addresses the C uses that V1's image
                                        never names, live code separated
                                        from transcription
    tools/staleaddr.py --cases          the same sweep over the SPEC: a fill
                                        that names a V2 address sets a byte
                                        nothing reads
    tools/constaudit.py                 the byte CONSTANTS each routine uses,
                                        V1's against the C's

Each of the three has a header listing the kinds of false report it makes,
and each list was written by working through them. They answer for the
paths no case reaches, which is most of them.

### The port's own tools

`tools/` came from `../applicationv2` and still names its two sides "V3" and
"V2". In this tree the reference side is the **V2** build and the target side
is **V1**; every tool says so in a note at the top. Three were retuned:

  * `shiftmap.py` — `MAX_SHIFT` was 4096, which is right for V3-to-V2 and
    throws away every real mapping here. At `0xA000` the model keeps 730 of
    1,007 rather than 347.
  * `remap_cases.py`, `translate.py` — both consulted only the shift model.
    They now prefer a direct sighting from `map.json` and fall back to the
    model, which matters far more here than it did there: the gaps between
    105 blocks are many, and for an address inside one the alignment has
    already said where it went. Dropped fill keys fell from 604,503 to
    91,500 of 1,869,157.
