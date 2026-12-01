# What this tree inherited from the V2 one, and where it is still wrong

`applicationv1` was started by copying `applicationv2` whole and then
translating it. Everything that did not get translated is still V2's, and
the failure it causes never looks like what it is: a routine whose logic
reads correctly, failing on bytes nobody wrote on purpose.

Six kinds have turned up. Three are fixed; the other three are the bulk of
the remaining work.

## 1. Key codes in the C -- fixed

Every panel key code is V2's plus five. See key_codes.md. Worth 120 cases.

## 2. Key codes in the spec -- fixed

`module_key`'s 39 cases carried V2's codes, so 24 of them asked V1 about
keys it has not got and passed vacuously. The routine read 39 of 39 while
most of it was untested. See key_codes.md.

## 3. Excludes in the spec -- fixed

An `exclude` naming an address that does not exist in this build masks
nothing, and the case fails on exactly the byte the exclude was written to
cover. Four were found by checking every address in every `seed`, `fill` and
`exclude` against the data map:

    exclude  H'11F2E2 -> H'11EF34   132 cases   6 votes
    exclude  H'114D94 -> H'110D26    46 cases   5 votes
    exclude  H'11F0E0 -> H'11EF00    14 cases   2 votes
    seed     H'115C86 -> H'11190C     3 cases   1 vote, NOT applied

The first three are applied. Two of them were each the whole reason a
routine was failing:

  * `itu1_borrow` failed on H'11EF00, its saved copy of the free-running
    ITU1 counter, which cannot agree between two runs that reach the
    instruction at different times. The exclude for it said H'11F0E0.
  * `module_key`'s three "moving" cases failed on H'110D27, where both sides
    make the same single write and only the value already there differs.
    The exclude for that pair said H'114D94.

H'115C86 is **not** applied. It is a seed, not an exclude, so moving it
changes what the case tests rather than what it ignores; it has one vote at
depth nought, the weakest the map produces; the neighbouring H'115C84 is
seeded in the same three cases and maps to itself, which makes a long move
for H'115C86 alone implausible; and the seeds there are a set of distinct
marker bytes planted to see where each one surfaces, so a wrong address
would quietly spoil the fingerprint. It wants a sighting in the
disassembly before it is believed.

**The check is cheap and should be re-run whenever the data map grows:**
every address in every seed, fill and exclude, against `map.json`'s `data`,
keeping only the entries where V2 and V1 differ. Four addresses, 192 cases
repaired, about a minute of work.

## 4. Addresses in the C -- the rest of the job

`tools/staleaddr.py` measures this, and should be the first thing run when a
routine fails on bytes that look unrelated to it. The data map cannot find
these -- that is why they were left -- but the two images can: an address
V1's code never mentions and V2's does is V2's, whatever the map says.

    addresses the C uses: 1052 in 7438 places
      V2 only  (stale, must change):  200 in   765 places
      both builds (per-site check) :   44 in    90 places
      V1 only  (fine)              :  785 in  6539 places
      neither (computed/offset)    :   23 in    44 places

**200 addresses in 765 places** are stale beyond argument. The worst are
H'11A349 (53 places), H'114D71 (28), H'104078 (28), H'104071 (18) and
H'11F32B (18); H'11A349 and H'11A34C together account for 69.

They do not announce themselves. A store to an address this build does not
use writes somewhere harmless and the routine's own cases may well pass; it
shows up as a *caller's* case failing on a byte the original never touched.
The tell is in `whowrote` output: **the original wrote 0 times to the range
and the rebuild wrote several, from several different code addresses.**

### The 44 that exist in both builds are the trap

Neither a range rule nor the map's vote count can decide these, and two of
them were nearly got wrong here:

  * **H'115CBA** -- V2 refs it 150 times, V1 11 times, and the map pairs
    V2's H'115CBA with V1's H'111940 on 125 votes, which is as strong as the
    map gets. All three facts are true at once: V2's H'115CBA is V1's
    H'111940 *and* V1 has its own H'115CBA. The C's three uses could be
    either. Read the routine.
  * **H'115C86** -- the map says V2's H'115C86 is V1's H'11190C, one vote.
    But V1 refs H'115C86 nineteen times and V2 refs it once, so the one vote
    rests on V2's single sighting and H'11190C has one V1 reference. The
    C's twelve uses are almost certainly V1's own. This is the seed from
    section 3 that was left alone; the reference counts are a better reason
    than the vote count was.

H'115CA0 to H'115CAB, which `module_park` saves the machine's state into,
are referenced 16 times by V1 and never by V2. So the H'115Cxx page holds
live variables in both builds at overlapping addresses, and that is why the
mechanical translation could not be trusted here and a half-translated
`module_park` went unnoticed.

Found this way so far:

  * `module_restart` raised H'110CB1 and cleared H'114D73 where V1 has
    neither store. H'114D73 has no V1 counterpart at all and is read in
    eight more places in `app_modmath.c`, all of them inside
    `module_state_machine`, which is among the worst-failing routines.
  * `module_park` and `module_unpark` were *half* translated, which is worse
    than neither: the save slots had V1's source addresses, H'115CA0
    upwards, and V2's destinations, H'11A3C8 upwards. Park wrote the
    machine's state into a block nothing in this build reads and unpark read
    it back from there. Both also had four slots where V1 has six.
  * `pattern_make_current` still writes H'11A3AD, H'11A3BD, H'11A3D2 and
    H'11A3D3 from four separate places. The original writes that range zero
    times. This is what `module_park`'s two cases now fail on, and it is the
    next thing to take.

### Placing one the map never saw: matching reference counts

Three of this round's addresses had no map entry at all, and were placed
without one. If V2 refers to X exactly n times and V1 refers to Y exactly n
times, and the two appear at corresponding positions in a pair of routines
that otherwise align, that is a pairing -- and n being equal on both sides
is a strong check, because a wrong guess almost never matches the count.

    V2 H'11A3D8  7 refs   ->  V1 H'115CC0  7 refs
    V2 H'11A3BD  3 refs   ->  V1 H'115C9C  3 refs

The counts have to match before the pairing is claimed, and the method
refuses as often as it decides. H'11A3E2 is still stale in four places of
app_queue.c and app_stitch.c, and the C pairs it with H'119DB4 -- but V2
refers to H'11A3E2 four times and V1 refers to H'119DB4 ten, so that
pairing is wrong or incomplete. The counts point instead at H'11A3DF (10)
for H'119DB4, which is not what the C does. V2 holds four related bytes
there, H'11A3DF to H'11A3E2, saved and restored in pairs at H'204C4C; V1
appears to keep two, H'119DB3 (13) and H'119DB4 (10). Nothing here is
decided, and it wants reading rather than counting.

H'115CC0 appeared nowhere in the C and V2 refers to H'11A3D8 nowhere in
V1's image: the counts matched at seven, both are written as H'02 or H'03
from the same test on H'115D94 bit 2 and read in the same two places of the
same stitch computation. H'11A3BD likewise matched at three, and the C gave
it away by containing the stale store and the translated one on consecutive
lines:

    REG8(0x0011A3BDUL) = REG8(0x00115DA1UL);   <- V2's destination
    REG8(0x00115C9CUL) = REG8(0x00115DA1UL);   <- V1's

Two of those side-by-side pairs existed, in stitch_begin and
stitch_fetch_next. **A duplicated store whose two destinations differ is the
signature of a half-applied translation**, and it is worth grepping for
directly.

This also settled one of the 44: H'115CBA is genuinely V1's at
pattern_make_current's two sites, because V1's own H'204E7C and H'204EC8
name it. The QUEUE_GROUP macro is right; what was wrong there was V2's
`QUEUE_GROUP + 1`, which V1 does not have.

### A self-assignment means two addresses collapsed onto one

`sew_params_publish` contained this line:

    REG8(0x00115D97UL) = REG8(0x00115D97UL);

V2 has `H'11A3AB = H'11A4CB` there. Both sides of it had been mapped to the
same V1 address, so the store became a no-op and the real destination --
three destinations, as it turned out: H'FFFEE5, H'115C84 and H'119DB3 -- was
lost. The same collapse happened in pattern_make_current, where V2's
H'11A374 and H'11A3BA both became H'115C82 and the routine opened by
clearing a flag it then tested.

So there are two greppable signatures of a half-applied translation.
`tools/halftrans.py` sweeps for both, and the tree currently holds
**24 collapsed stores and 4 doubled ones**. The first count was 19: the
check compared the literal text of the two addresses, so every pair like

    REG8(0x00FFFEEAUL) = REG8(0xFFFEEAUL);

-- the same address written two ways -- went unreported. It normalises to
the value now. The nine that were hidden are all in the tails of
sew_params_from_working and the routine above it in app_stitch.c, where six
consecutive stores are collapsed or stale:

    stores whose two sides are the same address
      app_body.c:4317,4328        FFFEEC
      app_module.c:4561,4759      0FFFF4
      app_panel.c:2320,2332,2334  11A6B9
      app_panel.c:2192            FFFEFB
      app_panel.c:2190            FFFEFC
      app_queue.c:128             115C84
      app_queue.c:212,976,1636    115CB2
      app_queue.c:133,1037        115D97
      app_queue.c:371,392         119DB3
      app_queue.c:127             FFFEEA
      app_queue.c:144             FFFEEC
      app_stitch.c:440            115C84
      app_stitch.c:439            FFFEEA
      app_stitch.c:442            FFFEEC
      app_stitch.c:438            FFFEF8
      app_stitch.c:444            FFFEFC

    consecutive stores from one source to different destinations
      app_module.c:3034  110CC2 -> 11F330 and 11F331   stale: 11F330 11F331
      app_module.c:3057  110CC2 -> 11F330 and 11F331   stale: 11F330 11F331
      app_panel.c:2190  FFFEFC -> FFFEFC and 11B184   stale: 11B184
      app_panel.c:2192  FFFEFB -> FFFEFB and 11B185   stale: 11B185

Each is a store this build does not make and should. They are not a
rename job, though: in sew_params_publish V2's single H'11A3AB destination
became three in V1 -- H'FFFEE5, H'115C84 and H'119DB3 -- so what belongs
there has to be read off the routine's own listing. The addresses that keep
recurring in the list (H'115C84, H'115D97, H'119DB3, H'115CB2) are the same
parameter family sew_params_publish writes, which suggests the collapse
happened once, in the map, and spread.

The first draft of the doubled-store check reported 13 and 9 of them were
ordinary code: an if/else chain or a switch writing different destinations
from one source is not a doubled store, because only one arm runs. It now
requires both statements to be unconditional and one destination to be an
address V1's image never names.

### Block pairing by constant offset

`sew_params_publish` also gave the cheapest kind of evidence there is. Its
twelve-byte source block pairs with V2's one byte at a time, at a constant
offset the whole way:

    V2  11A4C8 C9 .. CB CC CD CE .. D0 D1 D2 D3
    V1  115D94 95 .. 97 98 99 9A .. 9C 9D 9E 9F

Ten paired references, one offset, no exceptions. When a routine copies a
run of bytes, line the two runs up and the whole block is placed at once --
and the pairing can then be used to check every other sighting of those
addresses elsewhere.

### Callee names can be wrong too, and functions.txt says when

`pattern_make_current` could not be written until three callees were
re-identified; all three were wrong in functions.txt, which scored them at
1%, 1% and 6% and so flagged itself. They are now in overrides.json. The
third was not a naming error but a behavioural difference: V1 tests
`queue_entry_ref(0) <= 1` where V2 tests `queue_group_count() <= 1`.

**Read the aligned percentage before trusting a pairing.** Under about 50%
on a routine of any size means the tool did not find it, whatever name is
printed beside it.

## 5. Width: V1 is 8-bit where V2 is 16-bit

A whole family of counters is a byte in V1 and a word in V2, and the port
carried V2's width across along with V2's addresses:

    V2 (word)                      V1 (byte)
    H'FFFF00  free-running count   H'FFFEF2
    H'11A4BA  limit 0              H'115D8A
    H'11A4BC  limit 1              H'115D8B
    H'11A4BE  limit 2              H'115D8C
    H'11A4C0  limit 3              H'115D8D

Eight paired sightings in stitch_fetch_next and four more in
sew_limit_overshoot, in the same order both times, so the individual pairs
are placed and not merely the block. V2 adds with `ADD.B` plus `ADDX #H'00`
to carry into the high byte; V1's add is plain 8-bit and wraps. V2 resets
the four to H'1000; V1 writes H'18 to three of them.

`sew_limit_overshoot` also **returns** a byte -- the result accumulates in
R6H and leaves in R6L -- where V2 returns a word. Its C signature was u16
and is now u8.

**H'FFFF00 is not stale.** V1 refers to it six times: the handwheel ISR uses
that register. Only the stitch and sew sites move to H'FFFEF2, which is why
this could not be a blanket rename and why `staleaddr.py`, which skips the
H'FFxxxx page entirely, could not see it.

`variant_advance` is the third member of the family and is **left alone**:
it is 44% aligned and genuinely restructured in V1, with byte tests against
H'CC, H'22 and H'FA that V2 has not got. Converting its reads would be a
guess. It therefore still reads H'11A4BC and H'11A4C0 while
stitch_fetch_next now writes H'115D8B and H'115D8D -- a deliberate
inconsistency, recorded here so it is not mistaken for an oversight. It was
already broken (1 of 6) and needs its own rewrite.

## A case that changes verdict on its own is telling you something

`sew_limit_overshoot (past)` passed, then failed after a change to an
unrelated routine, then passed again. It was not flaky by bad luck. The old
C read `REG16(H'FFFF00)`, and **H'FFFF00 is one of the bytes the two booted
images disagree about**, so the case's result rested on a value the two
sides do not share; any change that shifted timing changed the verdict.
H'FFFEF2, the address V1 actually uses, agrees after boot.

So when a case flips verdict after a change that cannot have touched it,
check the addresses the routine reads against `bootdiff` before assuming
flakiness. A verdict that depends on a disagreeing address is not evidence
either way -- and here the fragility and the wrong address were the same
fault. Two of the three cases this tree has seen flip (this one, and
module_key's H'110D27 group) came back to a boot disagreement.

## Placing a routine the alignment never found: use its callers

`sew_params_from_working` scored 0% and had no V1 address at all. It was
placed without reading a single instruction of it first:

  * V2 has **exactly one** call to it, inside sew_params_for_pattern.
  * V1's pattern_make_current makes **exactly one** call that is still
    unaccounted for.
  * So that call's target is the routine -- and it was, instruction for
    instruction at the head.

A caller count is cheap and it is often decisive, because a routine called
from one place in each build has nowhere else to be. It also catches the
case this one turned out to be: V1 calls the inner routine **directly** and
has no use for V2's wrapper, which is why pattern_make_current appeared to
call `sew_params_for_pattern` and actually called `sew_params_from_working`.
The call site matched; the body did not. **Check the body even when the
caller agrees** -- an earlier pass here had the pairing backwards for
exactly that reason.

The same count settled sew_params_publish (two callers in V1, four in V2)
and it is worth running before any deeper reading: `grep` for
`BSR H'xxxxxx` and `JSR @H'xxxxxx` in both disassemblies.

## Routines with no cases at all

Three routines in the chain this closed had **zero** comparison cases:
sew_params_publish, sew_params_from_working and sew_params_for_pattern. Two
of them were badly wrong and nothing would ever have said so -- they
surfaced only as unaccountable bytes in a caller's diff, two and three
levels up.

A routine with no cases is invisible, and the tally does not show the hole:
`--only sew_params_publish` printed "0 passed, 0 failed", which reads like
success. Cases were added for the first two (2 and 5, all passing, with 17
and 12-15 bytes written so the coverage is real). sew_params_for_pattern
still has none, and this build may not even have the routine.

Sweeping the whole tree -- every function the C defines against every
symbol the spec names -- gives **447 of 996 with no case**. That number
wants reading carefully rather than treating as 447 holes: a good many are
one-line helpers (copy16, copy32, char_class), and some cannot be called
from a case at all (app_main, app_init, the ISRs). But the three in this
chain show the rest are not all harmless, and the two that were wrong were
wrong in ways their callers could not localise.

The sweep is worth repeating whenever a caller fails on bytes it cannot
account for: if a routine in the path has no cases, that is where to look
first.

## 6. Whole machines that are V2's -- the step counters

`module_flash_step` and `module_count_label` turned out not to exist in V1,
each proved by the bytes it is built around: V1's code never mentions them.
The same test, applied to the step counters, says the same thing about three
more routines, and this is the largest of the four kinds.

    H'11A349   53 places in the C   V1 refs 0   module_run_fetch's step
    H'104078   28 places            V1 refs 0   module_sew_step's step
    H'104071   18 places            V1 refs 0   which count is live
    H'104075    8 places            V1 refs 0   the answer to message H'0B
    H'11F352    3 places            V1 refs 0   [which], step 0 to step 1

These are the first and second worst stale addresses in the tree. A routine
whose state byte V1 never writes has no state machine in V1, and the two
that are built on these are V2's twelve- and thirteen-step walks:

  * `module_sew_step` -- V2 H'23AAEA, 488 instructions behind a jump table on
    H'104078. V1 H'231636 is **35 instructions**, takes no argument, has no
    counter and no table: send message H'0B, ask three questions, and either
    bail to the settings screen or say nothing is in the way. Done -- see
    the routine's own comment.

  * `module_run_fetch` -- V2 H'240A3E, 461 instructions on H'11A349, the
    worst stale address in the tree. V1's `module_sew_screen` does not call
    it at either of V2's two sites, and the third caller, inside
    `module_reply_buffer`, is a routine V1 has not placed. Removed with its
    29 cases, which were calling `module_sew_step`. Done.

  * `module_run_control` -- V2 H'241B36, 235 instructions on H'11F32B,
    H'11F32C and H'11F32D, none of which V1 mentions. Called from one
    routine, `module_run_step`, four times, and the aligned V1 side has no
    instruction at any of the four: V1 writes the one piece it keeps, a
    clear of bit 5 of H'110C8D, at the site instead. Removed, with its 32
    cases -- they were calling `module_measure_first`, which is what
    H'2314EC actually is. Done.

The alignment had both of these wrong, and wrong in a way worth recognising
again: it paired module_sew_screen's call cluster by position, and because
V1 swaps two calls and drops a third, everything after the swap came out one
slot off. module_sew_step got H'231560, which is `module_colour_check`;
module_run_fetch got H'231636, which is the real module_sew_step. Both sets
of cases went with the addresses, so 22 cases called colour_check and 29
called sew_step, under the names of routines they were not testing.

### A routine on everyone's path is worth more than a routine with many cases

The work list ranks by failing cases, and that is the wrong order for
anything shared. `plot_pixel` had ten cases and `service_hook` four, and
between them they were writing the framebuffer noise that turned up in 51
routines' diffs -- H'04320C and its eleven neighbours, 125 appearances.

The chain is plot_pixel and mem_fill -> service_hook -> service_tick ->
stitch_state_init, so every drawing operation in the application ran it. A
single stale test in service_hook, and a 195-instruction mode table in
sew_mode_dispatch that V1 does not have, were enough to set a flag and
scatter RAM before a pixel was drawn. See analysis/service_tick_chain.md.

Two tools found this where the case counts did not: `whowrote.dart`, which
names the routine that wrote a byte rather than the one whose case failed,
and the aggregate -- counting which addresses appear across all the failure
diffs, worst first. Both are cheap and neither was being used for triage.

### Absent, or merely untranslated? Ask a routine that exists in both

Deleting a routine on the strength of "V1 never mentions its state byte" has
a hole in it: the byte might be the right variable under V2's address, in
which case the routine exists and the port simply left the address behind --
which is kind 4, not kind 6, and the fix is a rename, not a deletion.

The way to tell them apart is to find a routine that exists in BOTH builds
and reads the byte in question, then read what V1 reads in its place.
`module_busy` is that routine for both step counters: 63% aligned, and its
states H'08 and H'09 are where V2 asks whether either machine has finished.
V1's arms are two tests each -- H'110C8E bit 5 and H'110CBA -- against V2's
six and five. No H'104078, no H'11A349, no H'11A346, no H'114D30. There is
nothing for either counter to have been translated into.

The same reading paired H'114D71, the third worst stale address, to
H'110CBA at four independent positions, and showed in the same breath why it
cannot be applied as a blanket rename: at states 02 and 03 V1 reads
H'110CDB there instead. See analysis/module_busy.md for the arm-by-arm
table and the four states still wrong in it.

### The rest of that cluster, read but not done

Reading module_sew_screen's calls end to end settled four more pairings and
turned up two routines that are nearly empty in V1:

    V2 H'23A718  module_measure_first   V1 H'2314EC   34 instructions
    V2 H'23A868  module_measure_second  V1 H'23155E   ONE instruction: RTS
    V2 H'23A980  module_colour_check    V1 H'231560   already right
    V2 H'23A9D6  module_colours_show    V1 H'2315A2   already right

`module_measure_second` is a bare `RTS` in V1 -- V1's module_sew_screen
calls H'23155E where V2 calls its 78-instruction routine, and H'23155E is
one instruction. The C has a body, and the routine has two cases, one
passing. Making it empty is a one-line change nobody has made yet.

`module_measure_first` writes H'114D71, which is V2's (27 places in the C,
V1 refs 0), so it is wrong as well as untestable: all three of its cases sit
in the link wait that module_send_0B and H'2314EC share.

`tools/dupaddr.py` is the check that would have caught both of these without
any judgement about what a low aligned% means: when two different symbols'
cases name one address in the original, at most one of them is right. It
finds 18 such addresses carrying 204 cases, and the two widest are both in
this same cluster:

    H'2314EC   module_run_control 32   module_measure_first 3
    H'231636   module_run_fetch   29   module_sew_step      5

H'2314EC settled as module_measure_first, and by content rather than by the
cluster's positions, because the two metrics in play disagreed and pointed
opposite ways:

                            functions.txt    fdiff
    module_run_control          41%          24 of 235   (10%)
    module_measure_first         1%          32 of  94   (34%)

functions.txt would have had module_run_control, and it is the file these
notes keep quoting. fdiff is the one to trust: it reports both counts, so a
small V1 routine standing in for a large V2 one reads as what it is instead
of as a percentage. H'2314EC is 34 instructions that send message H'03
sub-code H'06, wait for the link, clear H'0FFFF6 and call
module_colours_show -- a measure command, and nothing a run controller does.

So module_run_control's 32 cases, the largest single block of "the original
did not return" in the tree, were calling a routine they are not named
after. The other fifteen collisions are unexamined; some will be two C
functions that are genuinely one routine in V1, which is a finding of its
own.

Position pairing is cheap and it is how most of this tree was placed. When
the aligned% is low -- 7% for sew_step on 627 instructions, 0% for run_fetch
on 461 -- the number is not saying the routine is wrong. It is saying the
tool did not find it, and a neighbour's address has been handed over.

## The shape of all six

In each case the mechanical port produced something that compiles, runs, and
is wrong in a way that reads as correct. The useful habit is to distrust
anything that came across unchanged -- a constant, an address, a case, an
exclude -- rather than to read the logic again.

## 7. A stride, and two addresses that are not in this build

### The slot record is H'0C bytes, not H'10

PAT_A in app.h indexed the first pattern record at H'1158FE by `slot << 4`,
which is V2's stride. V1's is H'0C. The count settles it: of the 218 indexed
accesses into H'1158FE..H'1159FF in V1's image, 181 are preceded by
`MOV.B #H'0C` / `MULXU.B` and not one by a shift or by any other multiplier;
the remaining 37 reuse an index a register already holds.

It follows from the record itself. V1's slot is eleven bytes of data --
H'1158FE to H'115908 -- and nothing in the build reads a twelfth. V2's has
sixteen, with two words at H'0C and H'0E that V1 has no room for, which is
why stitch_reset_current cleared two words where V1 clears two bytes, and
why module_slot_changed compared four bytes against a copy that began one
byte too low.

The same H'10 had been written out by hand in nine more places (a local
`e`, a local `s16`, `module_slot16`, two in app_modmath and one in app_sci's
message 2), so the macro alone was not the whole of it. Message 2's length
goes with it: H'0B bytes, not H'10.

### H'11F10C and module_pause_toggle

H'11F10C chooses between the two arms of V2's pause toggle. V1 names the
address nowhere: it has no map entry and it does not appear once in the
disassembly. That is enough to doubt the routine, and H'115C4E settles it --
both arms of the toggle end by putting H'20 or H'21 there and starting the
send, and every store of an immediate to H'115C4E anywhere in V1's image
writes one of H'01, H'02, H'04, H'10, H'12, H'13 or H'14. V1 never sends the
message, so nothing reaches the routine.

Its cases named H'20E4D8, which is message_show_held -- another of the
sixteen collisions, and the reason eleven cases were calling a routine they
are not named after. They are dropped.

What V1 does at the sites that reach the toggle in V2 is call
module_reset_walk on H'110CCF or H'110CCD, which module_panel_start already
did. The three remaining tests in module_panel_screen, the H'11F10C stores,
pause_button_draw (V2's H'248186, past the end of V1's image) and the tail
of module_state_machine's state H'0A all went with it.

### H'119F72, and where V1 really keeps the hoop centre

H'119F72 and H'119F74, the hoop centre offsets, are in the same position:
no map entry, and not one appearance in V1's image. They are read in
module_design_corners, module_hoop_fits and pattern_bounds, all three with
V2's `slot << 4` on top. V1 keeps the offsets somewhere else and the
addresses are unfound; the three routines cannot be right until they are.

**Found, and the section is closed.** V1 keeps the pair as the two SIGNED
BYTES at offsets H'09 and H'0A of the H'0C-byte slot record -- H'115907 and
H'115908 -- taken through the signed long-to-float at H'2006E0 and scaled by
TEN, not five. H'232F72 and H'232F94 inside module_hoop_fits are where that
is written out, and module_design_draw plots the design at the same pair,
which is what settled it: two routines wanting the same offsets had to be
reading the same bytes.

All three of the routines named above have moved on. module_hoop_fits reads
the byte pair. module_design_corners reads the H'0C record. pattern_bounds
is not in the build at all. The five sites left on H'119F72 are in
pattern_run_extent and module_slots_clear, and tools/reach.py says both are
unreachable -- which is the only reason those two keep V2's addresses: they
are transcription with no V1 entry to translate against.

### module_running is module_machine_running

Two C functions, one V1 routine: both are `H'FFFEC0 is H'04 or H'06`, and
V1 has it once, at H'23443C. module_running's seven cases named H'234452,
which is the instruction after that routine's RTS and the start of a
H'110CBA state machine that has no name yet. Repointed.

## 8. H'114D71, and the link owner that is not there

link_claim takes an owner, refuses when H'114D71 already holds a different
one, and leaves the refused owner in H'110CBA. H'114D71 does not occur once
in V1's image. Nor does the mechanism: H'234E36, the address its three
cases name, is a sequence driver like module_lid_sequence -- gated on
H'110CCF, stepping H'110CBA, setting H'110CD9 and a H'46 countdown at
H'11EF6C -- and it takes no argument at all.

So V1 has no link owner. What it has is H'110CBA as a step counter and
H'110CCF as the gate, which is what module_reset_walk and
module_lid_sequence already work on, and H'234E36 is a third of the same
shape.

The C calls link_claim from twenty places and reads H'114D71 from nine
more. None of that can be right, and none of it can be fixed one site at
a time: the shape of V1's stopping sequence has to be read first, out of
H'234CFA, H'234E36 and H'2289BE together. Left as it stands, with this
note, rather than guessed at.

### Which it no longer is

All three of those are placed. H'234CFA is module_lid_sequence, H'234E36 is
the message H'07 walk and H'2289BE is module_reset_walk, and each was read
against its listing as its own cluster came up. The twenty call sites went
with them, one arm at a time, and three are left: two in module_can_talk
and one in module_pause_toggle.

Both of those routines are unreachable, and that is not a claim in prose --
the call graph says so. module_can_talk lost its five sites when
module_run_step was written against H'231F46, and module_pause_toggle has
no caller at all, for the reason in section 7: every store of an immediate
to H'115C4E in V1's image is one of seven values and neither of the two the
toggle sends is among them. So link_claim is reached from nowhere, and the
fourteen places that read H'114D71 are all inside routines in the same
position: link_owner_waiting, module_panel_box, module_speed_show,
module_screen_tick and the two above.

What V1 has instead is in link_claim's own comment in app_hitbox.c, and all
ten of its sites -- seven stores of H'110CDB and three reads -- are in the
build at the addresses listed there. The latch V1 does not have is the only
part of this that stays as transcription.

## V1 has no screen stack

The port had six routines for it -- screen_stack_push, screen_stack_pop,
screen_stack_clear, screen_stack_depth, screen_stack_at and
screen_leave_stacks -- and twenty-five call sites between the first two.
None of it is V1's, and there are two independent arguments.

H'119E8C and H'119E9B are the flag and the depth-and-slots block the whole
mechanism works through, and tools/staleaddr.py reports both as V2-only:
they do not occur once in V1's image. Thirteen of the C's uses were there.

And the call sites are not in V1. screen_body_00 is H'21DED4, and it goes
straight from the H'11A661 test to the four-longword copy out of H'11190C
with no call in front of it; the port had a screen_stack_push there.

The addresses the six carried -- H'21D0FC, H'21D178, H'21D1A4 and the rest
-- are all inside trim_screen, which is H'21D042. claimedaddr.py had them
in the "unreached" class for exactly that reason.

All twenty-five call sites are gone and the six routines carry the
UNREACHABLE note. No case moved: a case that reached a push would have
failed, because the C wrote H'119E9B where the original wrote nothing.

## 9. An immediate that came across: rx_blk_sub4's offset bias

Every kind above is an address, a case or a width. This one is a number,
and it is the only kind no tool in `tools/` can see.

`rx_blk_sub4` works out where a payload byte of the bulk block goes:

    off = block << 9;
    off += index;
    off -= BIAS;

and the C had `off -= 9` where the ROM has seven. H'22AE54 is

    7A 15 FF FF FF F9    ADD.L #H'FFFFFFF9,ER5

and **H'FFFFFFF9 is minus seven**, not minus nine. V2's and V3's are
H'FFFFFFF7, which is minus nine, and that is the right number for them:
their header is nine bytes where V1's is seven. The port brought V2's
constant over with everything else.

The correction is the same step as the terminator test two lines down,
which the hand pass **did** make: H'22AEC2 is `ADD.W #H'FFFA`, minus six,
against V2's and V3's `ADD.W #H'FFF8`, minus eight, and the C has `i - 6`
correctly. `tx_blk_sub4`'s own bias, in the same file, was already seven.
So the mistake was not a misreading of the protocol -- the protocol was
read right twice in the same routine -- but one line of the three the hand
pass had to touch, left behind. The low nibble of the immediate reading as
a 9 is the reason it survived a re-read.

Every payload byte of every bulk block landed two bytes low.

### Why 8,053 passing cases did not catch it

The suite says so itself, and this is the measurement rather than an
argument: the tree passed 8,053 of 8,053 with every bulk payload byte going
two bytes low. The harness compares every write both sides make, so a case
that executed this arm and compared what it wrote could not have passed. So
either no case executes it or every case that does excludes the bytes it
writes.

Reaching it takes a frame set up well past the header: a length, a plane,
three geometry bytes, a base pointer and a block number, carried far enough
that the index has got to seven. The seven table entries at H'22AD82 take
indices nought to six and the cases stop inside those.

**No per-routine figure isolates it.** `rx_blk_sub4` is static and gcc
inlines it: there is no `_rx_blk_sub4` in `app.sym`, only
`_isr_sci0_rxi_body`, so every coverage number for the arm is pooled with
the whole receive interrupt -- the entered list, the `--partial` bytes and
the `--own` figure alike. `tools/unentered.py` reports nothing because the
body *is* entered. A gap inside an inlined static is the blind spot of all
four tools at once, and `tool/coverage.dart --map _isr_sci0_rxi_body` is
the only one of them that would point at it.

### What found it

`../applicationv5/tools/v1_differential.dart` -- a test built for another
tree, which runs V1.47's own interrupt bodies out of `../artista180_v1_flat.bin`
alongside a rebuild's and compares the state block field by field. It drives
sub-code 4 as a received frame with the base pointer on both sides aimed at
one absolute address, so the destination each side computes is directly
comparable. At index seven, with a 3 x 2 block and plane 1, V1.47 wrote to
H'130006 and this tree wrote to H'130004.

**The lesson is the lesson of this whole document, one step further on.** A
constant that came across unchanged is as suspect as an address that did,
and there is no `staleaddr.py` for constants: an immediate is not in the
data map, does not appear in `functions.txt`, and `grep` cannot tell V2's
nine from a nine that belongs here. The only thing that catches one is
running the ROM.
