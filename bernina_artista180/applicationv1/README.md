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
| comparison cases | 8,053 |
| of those, passing | see `tools/check.sh`; the last full run was **8,053 of 8,053** |
| cases whose difference is PINNED | 3, all of them screen_body_2B's, and explained below. `"expectDiffer"` names the four addresses that must differ and the value the ORIGINAL leaves at each, so the case passes only on exactly that difference and fails on a fifth address or a changed value |
| cases that wait for ever and say so | 36, marked `"neitherReturns": true`. Both sides hang in them, which is agreement rather than disagreement, so they PASS now and fail if either side ever returns. Most also have a twin that uses `held` to satisfy the wait and compare the code beyond it |
| routines a case enters | 932 of the 1,137 in the symbol file |
| of those, covered to the byte | 921 of the 932 |
| bytes no case runs, in the 11 that are short | 46. Eighteen are inside libgcc; the other twenty-eight are seven arms, and every one has a checked argument for why nothing can reach it. Re-measure with `--rebuilt` and watch the step cap -- see the coverage note below, because the figure used to move with the flag |
| addresses the comments claim, checked | `claimedaddr.py`, `v2addr.py`, `notplaced.py`, `reach.py` and `unentered.py` all report nothing outstanding |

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

The 46 bytes are spread over eleven routines and no routine has more than
ten. The whole list, which `coverage.dart --partial` prints:

    10  menu_repick              the `first == 0' arm, dead by arithmetic
     8  module_thumb_page_on     two arms, likewise
     8  __clzsi2                 libgcc
     4  __mulsi3                 libgcc
     4  __gtsf2                  libgcc
     2  __unpack_f               libgcc
     2  adc_convert_polled       the spin that runs out of budget
     2  build_item_list          both categories H'01 at once
     2  draw_hline               colour 1, which the original leaves to
                                 whatever the caller's register held
     2  isr_motors_12_body       gcc's signed divide, the INC that cannot
                                 fire
     2  alphabet_pair_b          only asked after pair_a has said no

Not one of them is a module or a link routine: that family is covered to
the byte.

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

### The module link family, as it stands

Everything above is measurement, and for this family the measurement is now
complete:

  * 337 routines match `^(module_|link_|rx_|tx_|itu1_|rom_host)`, 290 of
    them reachable from the firmware's entries, and `tools/reach.py`
    confirms every one of the other 47 against the call graph rather than
    against its comment.
  * not one of them is in `coverage.dart --partial`'s list, so each
    reachable one is covered to the byte.
  * all nine that `claimedaddr.py` had in its "unreached" class now name
    the V1 routine they are inside and the offset into it.
  * `link_claim` and the fourteen places that read H'114D71 are the last of
    V2's link-owner machinery, and all of them sit in routines nothing
    reaches. What V1 has instead -- H'110CDB, H'110CBA, H'110CD5 and
    H'110CD6, written and read in the open -- is in the build at every one
    of the ten addresses `link_claim`'s comment lists.

The one real difference the family still had was `module_size_step`, which
the port had written as a single function with an `up` flag where V1 has
two arms that are not mirror images: the up arm asks `module_hoop_fits`
after it moves the bytes and puts them back when the answer is no.
`analysis/failure_kinds.md` has it.

Since then one more has been found, and the way it was found is the point.
`rx_blk_sub4` biased the bulk payload's offset by **nine** where H'22AE54
is `ADD.L #H'FFFFFFF9` -- minus **seven** -- so every payload byte of every
bulk block landed two bytes low. V2's and V3's constant is minus nine and
the port brought it across; the terminator test two lines down was
corrected during the hand pass and this was not. It is now `off -= 7`.

Nothing above could see it. The second bullet's "covered to the byte"
covers the 337 routines that have symbols, and `rx_blk_sub4` is a static
gcc inlines, so its arm is pooled into `_isr_sci0_rxi_body` for every
coverage figure this tree takes; and a wrong **constant** is invisible to
`staleaddr.py`, `v2addr.py`, `claimedaddr.py` and the data map alike, since
none of them looks at anything but addresses. What found it was running the
ROM: `../applicationv5/tools/v1_differential.dart --also-v1`, which drives
V1.47's own interrupt bodies beside this build's and compares the
destination each one computes. `analysis/inherited_from_v2.md` section 9
has it, and it is the only one of the nine kinds there that is a number.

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

There are two coverage questions and they have very different answers.
`--partial` asks whether ANY case executed a byte; `--own` asks whether a
case BELONGING TO THAT ROUTINE did. An arm reached only through some
caller's case is compared -- the harness compares every write either way --
but nothing is aimed at it, and that is where a V2 leftover sits through a
clean run.

| | |
| --- | --- |
| `--partial`, any case | 11 routines short, 46 bytes, every one argued |
| `--own`, the routine's own cases | **11** of the 748 routines that have cases, measured. It was 38: 27 are closed, and the 11 that are left are the 5 `--partial` already argues dead, 4 a bare RTS after a tail-call JMP, and 2 a thunk. Nothing aimable is left |

`message_beep` is the shape of it: its two cases are called "message_beep"
and "message_beep (silent)" and both had a message that makes no noise, so
the one branch the routine exists for was reached by neither.
`analysis/failure_kinds.md` has the rest, and the two spec traps that came
out of writing the cases to close them.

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
    tools/staleaddr.py --class both --sites
                                        every PLACE rather than a count,
                                        with the routine each is in
    tools/staleaddr.py --cases          the same sweep over the SPEC: a fill
                                        that names a V2 address sets a byte
                                        nothing reads
    tools/bothsites.py                  for each of those places, does V1's
                                        own listing name the address inside
                                        the V1 routine the C routine stands
                                        for
    tools/constaudit.py                 the byte CONSTANTS each routine uses,
                                        V1's against the C's

Each of these has a header listing the kinds of false report it makes, and
each list was written by working through them. They answer for the paths no
case reaches, which is most of them.

#### All four of staleaddr's classes, as they stand

`staleaddr` sorts 1,146 addresses into four classes by counting references
in the two images, and three of the four are decided by the count. The
fourth is not -- H'115CBA is 11 references in V1 and 150 in V2, H'115C86 is
19 in V1 and 1 in V2, and they are four bytes apart in the same page -- so
for a long time its header could only say "read the routine", for 102
places.

| | |
| --- | --- |
| V2 only | 73 addresses, 256 places. 68 are in routines nothing reaches; of the five live sites, three are app.h macros at FILE SCOPE, where "live" is the absence of a finding rather than one, and two are help_picture's data pointers. `reach.py` confirms all five |
| both | 43 addresses, 102 places. `bothsites.py` confirms 83 in the routine itself, 11 are transcription, and the 8 file-scope macros were read by hand -- their verdicts are beside them in `app.h` |
| V1 only | 1,008 addresses, 7,573 places. Fine by construction |
| neither | 22 addresses, 31 places, four of them live and all four a computed base or an offset into a block, each recorded where it lives |
| the SPEC | `--cases` finds no fill or seed key naming a V2-only address |

Two of the counting bugs that turned up doing this are worth knowing about,
because both made the tool quieter rather than louder: a definition written
on ONE line matched no span, so every one-line routine counted as live
whatever its comment said; and a doc comment that QUOTES the code it is
correcting counted as a use of the address in it, which is the one thing in
a file that certainly is not one.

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
