# Embroidery module application, rewritten in C — work in progress

Reconstruction of the Bernina embroidery module's application firmware
(SRMV03.01) as C, built with the same `h8300-elf` GCC toolchain as the boot
ROM beside it.

    make            # -> app_low.bin, app_code.bin, app.sym, mergeapp

Where `../bootrom` owns `H'000000`–`H'007FFF` and the CPU's real vector
table, this covers what the boot ROM hands over to: the handler table at
`H'200000`, the identity block, and the code above it.

## Where the rebuilt code lives, and why it is not where the original's is

Two images, not one:

| | address | what |
| --- | --- | --- |
| `app_low.bin` | `H'200000`–`H'2004B7` | the entry table and the verbatim prologue |
| — | `H'2004B8`–`H'22FFFF` | **the original's code, left exactly as the dump has it** |
| `app_code.bin` | `H'231000`– | the reconstructed C |

The reconstruction used to be linked at `H'2004B8`, right where the original's
own code starts, and it grew upwards from there. That quietly broke every
native call it grew past: an unrebuilt routine is reached by its *original*
address, and once the image covered that address the call landed in the
reconstruction's own code instead. It kept working syntactically and ran the
wrong routine.

Eight calls in `main_dispatch` were doing exactly that, unnoticed — nothing
catches it, because `main_dispatch` never returns and no comparison case can
run it. A ninth, `H'20068C`, cost a long session: the card sizing's "call the
divide" was running `_interrupt_controller_init` for 176,532 steps and coming
back with a leftover register.

Reconstructing the overrun routines does not fix this. The image grows again
and reaches the next ones — reconstructing the eight would have landed the
frontier about 80 bytes short of `H'20545A`.

So the code is linked into the erased flash above the application instead:

    H'230000-H'2303BC   substitution tables (block_scramble's) -- live data
    H'2303BD-H'24FFFF   erased, H'FF throughout

`H'231000` clears the tables and leaves `H'1F000` — about ten times the
current image. Nothing up there is code, so there is nothing to overrun, and
`H'2004B8`–`H'22FFFF` stays original: **a native call always reaches the
original, whatever has been rebuilt.**

The entry point moves with it and needs no trampoline. Slot 0 of the table at
`H'200000` is a symbol reference to `_start`, so it follows the link; it now
reads `H'00231000`, whose top byte is zero — which is what the boot ROM checks
before handing over.

`check_native.py` still runs on every build and should now stay quiet forever.
It is kept because "should" is doing a lot of work in that sentence.

One caveat for hardware, not for the simulator: `H'231000` is free *in the
dump*. Whether the physical flash device extends that far has not been
confirmed against the part, and it would need to be before burning a module.

## The dump

`../MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin` —
the full 16 MB address space. Identity block at `H'200100`: "SRMV03.01",
"Fritz Gegauf AG". `tool/analyze_dump.dart --apptable 200000` finds **751
functions / 50,887 instructions** reachable in `H'200000`–`H'22FFFF` and
writes `../emb_app.sym`, `../emb_app.json`, `../emb_app_ghidra_import.py`
and `../emb_app_annotated.txt`.

Entry table slots in use: 0 (entry), 36 and 40 (ITU timers), 52/53/54 (SCI0
ERI/RXI/TXI). There is no `'G'` alt-entry — slot 1 is zero — unlike the
sewing machine.

## Scale, and where this has got to

**751 functions is the job; about two hundred and seventy of them are rebuilt.** This is an
early-stage reconstruction of a large program, not a finished one, and the
files below say plainly which routines are real and which are not. A routine
that has not been reconstructed is left at its original address and called
there through the thunks below, so the original runs underneath rather than
something pretending to.

**There are no stubs left**, and every slot of the entry table at `H'200000`
points at real code: the entry point, the two ITU stepper interrupts and the
three SCI0 interrupts. A merged image now has working motor timing and a
working serial link, which it did not before.

| file | what it covers | state |
| --- | --- | --- |
| `app_boot.c` | the entry sequence at `H'2004B8`, `cold_start`, `app_init` | done |
| `app_bringup.c` | five of the six routines `app_init` works through | done |
| `app_settings.c` | `settings_bringup` (`H'20B5BA`) and the card loader | done |
| `app_dispatch.c` | `main_dispatch` (`H'20112A`), the main loop | done, delegates |
| `app_handlers.c` | seven handlers the main loop delegates to | done |
| `app_stitch.c` | `stitch_step` (`H'202D7A`), the stitch stepper | done |
| `app_sci.c` | the SCI0 interrupt handlers -- the serial link | done |
| `app_motor.c` | the two ITU stepper interrupts and the motion engine | done |
| `app_screen.c` | the screen and session cluster | 4 of ~156 |
| `app_float.c` | the single-precision floating-point runtime | 9 routines, done |
| `app_double.c` | the double-precision runtime | 11 routines, done |
| `app_transform.c` | `design_transform` (`H'2072DE`), design scaling | done |
| `app_preview.c` | the preview rasterisers, their clears and the row copy | done |
| `app_measure.c` | `design_prepare` (`H'209EEE`), the design fit-up | done |
| `app_session.c` | seven session and slot leaves | done |
| `app_card.c` | the eight card sequencers | done |
| `app_panel.c` | the ten arms `H'20F250` dispatches to | done |
| `app_leaves.c` | the fourteen leaves those arms call | done |
| `app_geometry.c` | the session and geometry block those stand on | done |
| `app_stream.c` | the block movers and stream readers under that | done |
| `app_flash.c` | the nine leaves below those | done |
| `app_cardleaf.c` | the leaves the card sequencers call | done |
| `app_ports.c` | per-pass leaves the main loop runs every turn | 36 routines, done |
| `app_scramble.c` | `crc16`, `block_scramble` and its round | done |

`prologue.S` keeps the original bytes of the low block live at their own
addresses, because firmware that has not been rebuilt still calls into it by
absolute address with the original's register arguments.

### Reaching what is not rebuilt

`app_native.h` holds the thunks. The module's own convention is not the
compiler's — the first argument goes in `ER6`, a byte result comes back in
`R6L` — so a reconstructed routine reaches an unrebuilt one through
`nat0`/`nat_a`/`nat_r` and the original runs underneath at its own address.
Both sides of a comparison therefore run the same callee.

Because the rebuild is linked clear of the original's code (see above), a
native call always reaches the original. `check_native.py` enforces that on
every build.

## The main loop's handlers (`app_handlers.c`, `app_stitch.c`)

The eight routines `main_dispatch` delegates a pass's work to. They were the
last calls landing in the reconstruction's own code before the layout change,
and are now rebuilt as well as correctly reached.

Most are step-at-a-time state machines on a phase byte, run once per pass and
gated on the axes being idle — `H'FFFED2` and `H'FFFED3` are the two busy
counts and "at most 1" is the machine's idle test.

* **`link_teardown` (`H'2018F2`)** — clears the session down once the link
  mode word `H'FFFEE8` goes back to zero.
* **`item_defaults_reset` (`H'2023D2`)** — lays the same defaults
  `interrupt_controller_init` seeds the item records with back over the
  current item. Read as ASCII the three constants spell out what
  `item_record_valid` (`app_ports.c`) later looks for: `H'32` is `'2'`,
  `H'5F` is `'_'` and `H'24` is `'$'`. `H'02042F` sits inside the range and
  is deliberately left alone, which both its cases check.
* **`phase5_enter` (`H'20192E`)** — waits for the machine to be quiet, then
  moves to phase 5 step 6.
* **`session_end_sequence` (`H'2017F6`)** — a three-step end-of-design
  sequence in the low two bits of `H'FFFEDA`.
* **`move_to_origin` (`H'20251A`)** and **`park_and_restore` (`H'202612`)** —
  four- and three-step moves; `park_and_restore` saves the live position into
  a shadow and puts it back, and its two halves are asymmetric in which
  registers they copy. Reproduced as found.
* **`ready_sequence` (`H'202790`)** — eight steps through a jump table at
  `H'2027B6`, bounds-checked at 7. Step 6 picks hoop bounds from `H'FFFED6`,
  which an attachment on `H'FFFED9` bit 4 overrides entirely.

  Its shared gate reads like it has four outcomes and has three: a missing
  request and a set `H'FFFDBA` latch both **skip** the step, branching to the
  same advance (`H'202818` and `H'202820` both to `H'202868`). Getting that
  wrong is what seven cases caught.
* **`stitch_step` (`H'202D7A`)** — the stitch stepper, and the largest at 244
  instructions plus seven blocks behind two computed jumps, so it has its own
  file. It walks the design data at `H'028F48` forwards or backwards
  accumulating the frame position, with `H'80` as an escape introducing a
  command byte. The two direction bits of `H'0203DA` decide both which way it
  walks and whether ordinary stitches count against the request's count,
  which is how "step one stitch" and "run to the next command" share a loop.

  The closing block appears twice with a real difference: entering the
  backward loop already at the start of the design puts the frame home, while
  reaching the start inside the loop does not.

## The bring-up chain (`app_bringup.c`, `app_settings.c`)

The six routines `app_init` calls in order, before it falls into the main
loop and never returns. All six are reconstructed; the sixth is large enough
to have its own file.

* **`interrupt_controller_init` (`H'201C16`)** — 348 instructions, and
  misnamed by its opening. It sets `SYSCR`, `IPRA`/`IPRB` and `ISCR`, then
  goes on to the external bus, every I/O port, ITU channels 1/3/4, DMAC
  channels 1 and 2 and SCI0, then clears and seeds the work RAM, enables
  interrupts with `ANDC #H'3F,CCR`, and calls three routines that are not yet
  rebuilt.

  `P7DR` bit 0 is a **board-variant strap**, read once at the top and
  consulted four times after: it picks the bus width (`ABWCR` `H'FF` or
  `H'BD`) and wait states, whether `H'21CD00` runs, the port C direction, and
  which way the `H'FFFED9` bit-1 flag goes at the end.

  Two details the disassembly settles and a reading would get wrong: the
  store to `H'020422` writes **zero**, not the `H'14` above it, because the
  original stores `R6L` and `R6L` is the low byte of the longword
  `H'40600000` just written; and `H'020422` is read for the item offset
  *before* it is itself zeroed.

* **`startup_phase_init` (`H'201998`)** — the first start-up phase. It
  delays, sets the phase byte at `H'020889` and raises bit 6 of `H'FFFED8`,
  then waits. It goes forward only when **both** `H'020886` and `H'02089E`
  are clear — so the spins are "while either is set", not the other way
  about — servicing the ITU channel 1 tick and `H'20022A` each turn. The
  second wait's tick path branches back to the **first** wait (`H'201A3E` →
  `H'2019B6`), not to the top, so the entry delay does not run again; the
  reconstruction uses a label rather than an outer loop to keep that exact.

* **`slot_table_init` (`H'2115C6`)** — compares the stored ten-byte identity
  at `H'028E7C` against the image's at `H'200100` and, if it has changed,
  rewrites it, sets the magic `H'2ACD` at `H'028E88`, waits, and runs
  `H'211700`. A missing magic clears the twenty bytes at `H'028E7A` first.

  `H'2116BA`, called at the top, **copies `H'270000`–`H'270013` over
  `H'028E7A`–`H'028E8D` before anything is compared** — so the stored
  identity really lives at `H'270000`, and a test that seeds the copy is
  seeding something about to be overwritten.

  The compare is asymmetric in the original: the stored byte is zero-extended
  and the wanted one sign-extended, so a stored byte of `H'80` or above can
  never match. Reproduced.

* **`work_pointer_table_init` (`H'201B10`)** — eighteen longwords at
  `H'024000`, pointers to the work areas the rest of the firmware reaches its
  state through. Nothing but stores.

* **`settings_bringup` (`H'20B5BA`)** — the card bring-up, and much the
  largest of the six: 852 instructions in 257 basic blocks, so it has a file
  of its own. It walks the card directory at `H'280000` — three chained
  big-endian reads through `H'20C038`, a divide by `H'FC`, then a search for
  the bytes `80 81` — and then scans the design area for two four-byte
  markers, `80 80 80 8A` (a design header) and `80 81 80 89` (an entry, whose
  following two bytes are a big-endian size). A third matcher counts
  `80`-followed-by-`(81|04|01)` runs; eight in one `H'10000` block means the
  block is full, and two such blocks in a row gives up.

  `H'0206A7` bit 0 picks one of two halves the original writes out twice —
  the card's own region with an `H'18`-slot table at `H'0206F4`, or
  `H'C00000`–`H'E00000` with an `H'20`-slot table at `H'020724`. They differ
  only in their parameters and in an "armed" flag the second carries, so the
  rebuild has one scanner with a config struct, the way `app_scramble.c`
  writes its two round variants as one helper.

  Despite the `NoPCCard` in the dump's filename there is a real card image at
  `H'280000` — "BERNINA EMBROIDERY 01.01.1", `H'2A` designs — so the
  directory walk has something to read.

  `H'20068C`, the 32-by-16 divide the sizing needs, is called natively
  through `nat_a2l`. It briefly had to be reconstructed instead, back when
  the rebuild was linked over it; that is no longer so.

* **`item_state_init` (`H'210E64`)** — marks the current item's record live,
  then lays down three parallel `H'022E`-byte arrays (a repeating 1..9 ramp
  at `H'02452E`, `H'F0` at `H'02475C`, `H'AA` at `H'02498A`) and clears
  `H'0BB8` bytes of frame buffer at `H'05F000`.

## The interrupt handlers (`app_sci.c`, `app_motor.c`)

Five, all reconstructed, all named by the entry table at `H'200000`.

Each is a thin `interrupt_handler` wrapper round an ordinary function,
because they end in **RTE** and the comparison harness cannot call something
that returns that way -- the body is what gets compared.

That shape was forced twice over on the serial side: the command handlers
those two dispatch to **do not return either**. Each branches into the
interrupt's own tail, which pops the handler's registers and RTEs, so there is
no way to call one as a subroutine. Rebuilding a serial handler meant
rebuilding all fifteen of its commands, and for command 5 the fourteen
sub-commands under it. The stepper handlers were easier: everything they call
is an ordinary `BSR` subroutine that returns.

* **`H'21543C` receive, `H'215328` receive-error, `H'213C1A` transmit** --
  the serial link. See `../embroidery_module_serial.md`, which is written
  from these.
* **`H'211894` and `H'2119B4`** -- the ITU channel 3 and 4 compare matches,
  port A and port B, the X and Y stepper phases. Each puts the next phase
  pattern on its port *first*, from a shadow byte the per-pass routines left
  behind, which is what keeps the phase timing even.

  Below them is the rest of the motion engine, also rebuilt: the phase
  generation, the acceleration profile, the home switches and the hoop
  identification. Two things in `prologue.S` turned out to be mislabelled and
  are now named for what they are -- the thirty words at `H'200150` are the
  **speed curve** the profile indexes, and the sixteen bytes at `H'20021A`
  are the two **stepper phase tables**, forward and reverse, not "descriptor
  words".

  **The acceleration profile** (`H'212960`, `H'212ACE`) is why the machine
  does not lose steps. An axis's busy count doubles as a phase: 2 accelerate,
  3 cruise, 4 decelerate. The phase walks an index along the speed curve, the
  entry is turned into a float, scaled by the axis rate, clamped to 65535.0
  and truncated into the timer's compare register -- so the table *is* the
  ramp. That arithmetic goes through the reconstructed floating-point runtime
  in `app_float.c`, and the profile cases check it agrees with the original's
  in situ.

  **The hoop is identified by driving the Y axis** (`H'213AB6`). During a
  homing move the same switch is sampled at three fixed points -- steps
  `H'5A`, `H'10E` and `H'1C2` -- and each reading becomes a bit of
  `H'FFFED6`. That is the hoop code `ready_sequence`'s step 6 turns into
  bounds, so the machine works out which hoop is fitted by moving it and
  watching a tab go past a switch.

  `H'028E8E` is the motion control byte -- the same one receive command E
  writes -- and its two low bits are read every interrupt. **Bit 0 is stop
  now**: both axes are forced idle and both timers stopped, from whichever
  handler sees it first, which is how command E halts the machine on the
  spot. **Bit 1 is the ramp**: while an axis is in state 3 the step interval
  walks down, by `H'C8` above `H'CA` and by `H'14` above `H'16`, and at
  `H'16` the bit clears itself. A handler watches its own axis's interval but
  steps both, so the two stay together however the ramp is entered.

## The double-precision runtime (`app_double.c`)

`H'2009AE`-`H'2010AC` is a complete IEEE-754 binary64 library: multiply,
divide, add, subtract, the two stack-copy wrappers around the last two, and
five conversions. `H'2072DE`, the design scaling and rotation maths, is built
on it, and so is a good deal of the rest of `H'203000`-`H'22FFFF` -- 99 calls
of the float-to-double conversion alone.

A double is eight bytes in memory, never a register. An operation takes two
**addresses** in `ER6` and `ER5` and **returns the address it wrote in `ER6`**,
which is what makes the whole library comparable: the result is a change to
seeded memory.

That return address is not always `&a`. `H'200BB8` compares the two magnitudes
as 63-bit integers and makes `ER6` the **larger** operand before it unpacks,
so `a + b` with `|b| > |a|` is written over `b` and leaves `a` alone; adding
to a zero hands back the other operand's address untouched. The stack-copy
wrappers `H'200B30` and `H'200AF6` exist to hide that, and every call in the
firmware goes through them: a scan of `H'200000`-`H'22FFFF` finds exactly one
call each of `H'200BB0` and `H'200BA8`, and both are inside the wrappers.

### The shared prologue, and why it is folded in

`H'200E5E` is not a subroutine. It unpacks both operands into `ER0:ER1` and
`ER2:ER3`, puts the exclusive-or of the signs in bit 15 of `E4` and the two
exponents in `R4`/`R5`, and then tail-jumps back through a return address it
digs out of the stack at `@(H'001C,ER7)`, deliberately leaving seven registers
pushed for whichever epilogue the operation eventually reaches. Nothing can
call it and no case can compare it. It is folded into each operation here,
which is the only shape C allows; the three epilogues (`H'200DE8` pack,
`H'200DAA` saturate, `H'200E46` zero) are ordinary helpers.

### What it does that a modern library would not

* **No NaNs, no infinities, no denormals.** The implicit bit goes back
  unconditionally, so a biased exponent of zero reads as `2^-1023` with a
  leading one. Only an all-zero **top word** is special -- it is tested as a
  word, so a value whose sign, exponent and top mantissa nibble are all clear
  counts as zero even when its low longword is not.
* **Overflow saturates to `H'7FFFFFFF FFFFFFFF`, unsigned.** `H'200DAA` never
  consults the sign, so a negative product that overflows comes back positive.
* **`x / 0` saturates** rather than trapping, and because the divisor is
  tested first, `0 / 0` saturates too.
* **Underflow disagrees between routines.** Multiply gives up when the summed
  exponent is `< 0` (`H'2009F4`, on the carry); divide gives up at `<= 0`
  (`H'200D0C`/`H'200D0E`, on N and Z). They are not the same code.
* **Double-to-float rounds half *up*, not half to even.** `H'200F60` and the
  mask below it look like they are testing for a tie, but `AND.W #H'1FFF,R3`
  still covers the guard bit itself, which is set by the time the test is
  reached -- so the fallback can never send it down. The arithmetic
  operations *do* round half to even (`H'200D8C`).
* **`H'201036` is asymmetric out of range**: a double at or above `2^32`
  converts to `H'7FFFFFFF` if positive and to zero if negative.

### One dead bit, and the argument that it stays dead

The divide accumulates its quotient in `ER0:ER1`, which still holds the
*numerator's* mantissa when the loop starts. Fifty-two left shifts leave the
numerator's bottom twelve bits above the quotient; `H'200D7E` masks them off
with `AND.W #H'001F,E0`, which clears bits 53 and up but **keeps bit 52** --
and bit 52 there is the complement of the numerator's bit 0, not the leading
one the quotient is entitled to.

It never reaches an answer. The packer's `AND.W #H'000F,E0` discards bit 52,
so the only route through is rounding carrying out of bit 51 and stopping on
it instead of reaching the exponent. That needs all fifty-two fraction bits
set *and* a round up, so a quotient of at least `2 - 2^-52`; with both
mantissas in `[2^52, 2^53)` that forces the divisor's mantissa to be exactly
`2^52`, which `H'200D16` has already taken away as the divide-by-one
shortcut. Checked as well as argued: a sweep of the whole neighbourhood of
that boundary and 300,000 random mantissa pairs find no divergence. The bit
is reproduced anyway, because it costs one line.

### What the cases cover

`double_routines.json` is 216 cases. Each lays operand `a` at `H'02E000` and
`b` at `H'02E010`, poisons the eight bytes after each with `H'5A` so a write
past the end shows up, and compares the changed memory **and** the returned
address. `add/shift-NN` walks the alignment barrel shifter one stage at a
time -- 32, 16, 8 and then single bits -- with an alternating-bit mantissa so
every dropped bit is visible in the sticky word, once with like signs and
once unlike. The `sub/*` cases also pin the in-memory sign flip, since `b` is
part of what is compared.

The spec is generated -- `python3 gen_double_cases.py` -- because each case
carries thirty-two byte seeds and the operands are worth naming as ordinary
floats rather than transcribing as hex by hand.

### What is left in the block

Two routines, and both for the same reason: **their entire answer is the
CCR**. `H'2010AC` subtracts two doubles purely to set N, Z and C and hands
the flags back with `STC`/`LDC`; `H'2009AE` is its single-precision twin, 235
call sites, taking its floats in the registers rather than by address. A C
function cannot leave a flag behind -- its own epilogue overwrites the CCR --
so neither is rebuilt, and callers reach both at their original addresses.
The same limit applies to everything above: the arithmetic operations *also*
answer in Z (`H'200E46` sets it, the other two epilogues clear it), and that
part of their contract is not reproduced. The memory result is, exactly.

## Design scaling (`app_transform.c`)

`H'2072DE`, 527 instructions, run from the main loop whenever `H'0203DB`
holds 1, 2 or 3 -- `main_dispatch` used to reach it natively and now calls it
as a function. Anything else and it does nothing -- the three tests fall
through to the epilogue, which is what `req0` and `req4` check.

| request | what it does |
| --- | --- |
| 1 | scale by the item's own percentage settings, `H'32` (50) meaning 100% |
| 2 | scale to 100%, then fit the larger side to 150 |
| 3 | fit to the screen: `min(72/width, 62/height)` |

**This is what the double-precision library exists for.** The scale in
request 1 is `setting x 2 / 100 x 0.076`, and 0.076 is not representable in
binary. The percentage part is done in single precision -- exact, since both
the doubling and the division by 100 are exact for a byte -- and then the
result is converted to a double (`H'200ECE`), multiplied by the 64-bit
constant `H'3FB374BC 6A7EF9DB`, which is 0.076 to seventeen digits, and
converted back (`H'200F26`). Request 2 needs no percentage first, so it uses
the float `H'3D9BA5E3` directly and never leaves 32 bits. One multiply is the
whole reason the runtime is there.

Request 3's two axes are in different units and it is deliberate: the X
result is multiplied by 8 and the Y result is not, and `H'21A948` is handed
`72 x 8 = 576` for X against a plain 62 for Y.

`H'2009AE`, the float comparison both fitting branches use to pick the
smaller of two scales, answers only in the CCR. There is no return value to
rebuild, so what is rebuilt is the test the call sites make of it -- `BLE` --
written out as `fp_le`. Its three-way shape is kept: the bit patterns compare
as signed integers unless *both* are negative, and then the magnitudes
compare the other way round.

### Arguments that carry a byte nobody meant to send

`H'21999A` and `H'21A948` take seven arguments each, six of them pushed, and
several are built with a `MOV.B` into the low half of a register over
whatever was in the high half. It is not random. `H'2075A4`, `H'2075AC` and
`H'2075C0` (and the same three in request 2) send ROT, MIRROR and REQ with
the high byte of the scaled Y that `H'20092C` has just left in R6;
`H'207A52` sends REQ with the high byte of the float scale, still in R5 from
`H'207A24`. Neither callee reads any of them -- all four are picked up with
`MOV.B` at the odd offset -- but the reconstruction sends the same bytes,
because it costs nothing and it is what the original sends.

Getting this right was not a guess: the first version pushed a clean zero,
three `req3` cases failed on exactly that byte, and the value came from a
`trace_case.dart` run against the original.

### What the cases can and cannot decide

`H'2072DE` calls seven routines. The two big ones, `H'21999A` and `H'21A948`,
are now rebuilt as well (see below) and both sides run them, so
`transform_routines.json` compares the preview bitmap they draw along with
everything else. What it still arranges around:

* **`H'20022A`**, which request 1 reaches a thousand times through the delay
  at `H'213BA0` and which the rasterisers poll once per stitch, is made to
  return by clearing TDRE in both SSRs. That is not a stub: the boot ROM's
  `serial_service` does nothing on a pass where the transmitter is busy, so a
  busy transmitter is a real machine state that lets the delay run.

* **`H'21BE3A`**, which request 1 reaches when the item's attribute bit is
  set, gives up early and raises `H'FFFED4` bit 12 when the count at
  `H'028244` is above `H'15`. The cases stay on that side of it; below it the
  routine goes into the card and does not come back.

* **`H'21B414`**, which the row copy's request-2 arm hands off to, waits for
  `H'020886` and `H'02089E` to go clear; the cases seed both clear. The
  design is seeded as nothing but the `H'80 H'81` terminator, because these
  cases are about the arithmetic in front of the drawing and the drawing has
  its own spec.

`H'21B72A` runs for real, and it turns out to zero the design's stored size
words in every state the harness can set up -- which is why requests 1 and 2
otherwise always finish with a scaled size below `H'0100` and never exercise
the high byte described above. The four `wide/*` cases replace it with an
`RTS`, on both images, purely so the seeded sizes survive to be scaled. With
the stale bytes deliberately zeroed, six cases fail; that is the negative
control for this whole section.

## The preview rasterisers (`app_preview.c`)

What `design_transform` hands its scaled sizes to. Both walk the design data
at `H'028F48` exactly as `stitch_step` does -- signed byte pairs, `H'80`
introducing a command -- but instead of driving the frame they draw the
stitches as lines into a one-bit-per-pixel bitmap at `H'04D2D0`, which is
what the machine shows on screen.

| | | |
| --- | --- | --- |
| `H'21999A` | `preview_draw` | scale, rotate and mirror; requests 1 and 2 |
| `H'21A948` | `preview_draw_fit` | scale only; request 3 |
| `H'21A918` | `bitmap_clear` | all 72,000 bytes |
| `H'21A8E2` | `bitmap_clear_tail` | 6,000 more at `H'05D2AC` |
| `H'21B284` | `row_copy` | get the drawn bitmap out of the drawing buffer |
| `H'21B6BA` | `session_notify` | stamp the phase bytes and reset the session |
| `H'21B414` | `preview_pack` | crop to the bounding box and append the record |
| `H'21B0FA` | `preview_downscale` | reduce the eight-times drawing to the screen |

They are near-identical below the transform, so the line rasteriser and the
plot are written once and shared. The original repeats them register for
register. Both call both clears, which means one of the two is always
redundant: `preview_draw` plots into the `H'FFDC` window the second clear
covers, `preview_draw_fit` plots from `H'04D2D0` itself and pages by whole
bitmaps. Reproduced as found.

### cos and sin from scratch, in single precision

`H'219C88`-`H'219E76` is a five-term Taylor series for each:

    cos x = 1 - x²/2 + x⁴/24 - x⁶/720 + x⁸/40320
    sin x = x - x³/6 + x⁵/120 - x⁷/5040 + x⁹/362880

with the factorials appearing as the float constants `H'40000000`,
`H'41C00000`, `H'44340000`, `H'471D8000`, `H'40C00000`, `H'42F00000`,
`H'459D8000` and `H'48B13000`. The terms are added in the original's order,
because floating-point addition is not associative and the result is compared
byte for byte. Both are then multiplied by ten twice and truncated, so the
rotation goes through the stitch loop as a pair of integers scaled by 100.

**The rotation byte is in five-degree steps**, `H'24` (36) being upright:
the angle is `(rot - 36) × 5` degrees. Degrees become radians through the
*double* constant `H'3F91DF45 A50DE270`, which is **not** π/180 but
**3.14159/180** -- π truncated to six digits. That multiply is the second
place in the firmware that needs `app_double.c`, and the reason it is done in
64 bits is that the single-precision product would round differently.

### The three width bands

The preview's own width decides how much work goes into it, and the
thresholds are bare comparisons on the pixel width:

* **25 and under** -- only every second stitch is drawn at all (`H'21A104`).
* **26 to 129** -- the step the line loops walk by alternates between half a
  pixel and a whole one, stitch by stitch (`H'21A128`). What drives it is
  `H'2010AC`, the double comparison, against a stack-built `H'3FE00000
  00000000`: the float at `H'FFFDF8` is widened and compared with 0.5. It
  answers only in the CCR, so what is rebuilt is the equality its `BNE`
  tests, not the routine.
* **130 and over** -- neither; the step stays at half a pixel.

Coordinates are carried at a hundred times pixel scale throughout, which is
why the step is 50 or 100 and every plot divides by 100 before it starts.
Neither line half is Bresenham: each step multiplies the distance travelled
by the other axis's delta and divides, a whole signed 32-bit multiply and
divide per pixel.

### The cases

`preview_routines.json` is 66. The `draw/*` and `fit/*` cases each seed the
same small design
`stitch_routines.json` uses -- one of each escape kind, ending in the `H'80
H'81` terminator -- and **fills the whole 72,000-byte bitmap with `H'5A`**,
so both clears and every plotted bit are compared; the working state at
`H'FFFDE6`-`H'FFFE5F` is poisoned the same way. The rotation cases walk the
byte in five-degree steps around `H'24` including both ends of its range, and
the width cases walk the three bands above and both sides of the stride
rounding.

The seven arguments are placed twice, once in the module's convention (`ER6`
and six words above the return address) and once in GCC's (the first three in
`ER0`/`ER1`/`ER2`, the rest as four-byte stack slots with the sixteen-bit
value in the low half).

The `pack/*` cases lay down a definite drawing in the `H'FFDC` window -- named
byte positions set, everything else cleared -- so the bounding box has
something exact to find: a single pixel, the full width, the full height, both
corners, a full bitmap, an empty one, a single row, a single column, and a
zero stride and zero height either side of those. Two more append a second and
an eighth record to check the running total. With `>` changed to `>=` in the
height test and the header's `+ 8` made `+ 7`, all fourteen fail, along with
the four request-2 cases above them.

The `copy/*` and `notify/*` cases lay down three different patterns instead
of the bitmap fill -- the fill is applied *after* a case's own seeds and would
flatten them -- with four guard bytes either end of each window, so a store,
an OR and an XOR all differ and a copy that runs long shows up. They compare
the returned byte as well as memory: with the request-0 and request-4 arms
made to answer 1 instead of 0, those two cases fail on the return value alone
and nothing else changes, which is the negative control for it.

### What made these testable at all

They used to be the reason `transform_routines.json` needed stubs: the two of
them poll `H'20022A` once per stitch, and nine hundred million steps was not
enough. The fix was not a stub. **`H'20022A` returns immediately when the
transmitter is busy** -- the boot ROM's `serial_service` does nothing on such
a pass -- so seeding both SSRs with TDRE clear lets the real routines run to
completion in one to seven million steps. `transform_routines.json` no longer
stubs anything but the row copy, and both sides of it now run the real
rasterisers.

**Nothing in this family is stubbed any more.** `H'21B414` was the last one,
and the reason it would not return turned out to be seedable rather than
structural -- see below. One case, `fit/req1`, needs an explicit budget of
two hundred million steps; why is under the row copy.

### The row copy, `H'21B284`

Called at every colour change and once at the terminator. Three arguments:
the bitmap size in `ER6`, and two pushed words of which only the low bytes
are read -- the colour index and the request byte. The request picks between
three jobs and anything else answers zero having done none of them:

| request | |
| --- | --- |
| 1 | copy the `H'FFDC` drawing window out to `H'0282C1`, then notify |
| 2 | hand the colour to `H'21B414`, record it at `H'02089C`, then notify |
| 3 | fold the second bitmap page down onto the first |

**The colour index picks the operator, not the source or the destination.**
Colour 0 stores, colour 1 ORs, anything else XORs. So the first thread of a
design lays the bitmap down and every thread after it is merged into the same
place -- which is why the preview accumulates rather than being redrawn per
colour, and why an odd number of passes over the same pixel with a third or
later thread clears it again. Request 3 makes the same three-way choice while
folding page two onto page one, and skips the work entirely for colour 0.

`H'21B6BA`, which requests 1 and 2 finish through, is a gate and two nearly
identical arms: nothing happens while either `H'020886` or `H'02089E` is set
-- the first is the flag `link_session_reset` itself raises, so a second call
in the same session is a no-op -- and otherwise it stamps a pair of phase
bytes, copies the busy word out to `H'0282C0` and resets the session. The
only difference between the two requests is the second phase byte, `H'05`
against `H'04`.

### The bounding-box pack, `H'21B414`

The other half of getting a preview out, and what request 2 wants. It scans
the drawing window for the smallest rectangle holding every set pixel, writes
an eight-byte header describing it -- four big-endian words: width in bytes,
height in rows, then the left and top of the box -- and copies just that
rectangle's bytes after it.

**Records accumulate over the bitmap they came from.** Colour 0 resets the
write pointer to `H'04D2D0` and every colour after it appends, so the packed
form is built on top of the very bytes it is packing. That works only because
a cropped copy is always shorter than what it was cropped from. `H'021EF2`
carries the record's own length (width × height plus the eight header bytes)
and `H'021EF0` the running total of the ones before it.

The scan's row and column counters are **one-based**, and the accumulators
start crossed -- the minimum column at the stride, the minimum row at the
height -- so an empty drawing leaves both tests taking their else arm and
yields a 1×1 box at the bottom right corner. That is the whole of what
happens for a blank bitmap, and it is reproduced rather than special-cased;
`pack/empty` is that case.

### Why `H'21B414` would not return, and why it does now

Three turns of this file described it as a routine that "does not come back
inside three hundred million steps" and stubbed it. That was the observation,
not the cause. The cause is `H'21B66A`: a wait loop that polls `H'20022A`
until **both `H'020886` and `H'02089E` are clear** -- the same pair
`H'21B6BA` gates on. They are ordinary work-RAM bytes, so seeding them clear
is all it takes, and no stub is needed anywhere in this family.

It can still only run **once** per comparison, and that is real behaviour
rather than a harness artefact: the call ends in `session_notify`, which
raises `H'020886` again, and nothing inside a single routine's run lowers it.
So `draw/req2` and `fit/req2` use a design that is nothing but the
terminator, which is why those two draw nothing.

### Reducing the drawing to the screen, `H'21B0FA`

This is why `preview_draw_fit`'s X axis carries a factor of eight that its Y
axis does not. The fitting rasteriser draws 576 pixels wide -- 72 bytes a
row, 62 rows -- and `H'21B0FA` walks that back down to 72 wide by taking each
source **byte** as one destination **bit**, set when three or more of the
byte's eight pixels are. So the horizontal axis is drawn at eight times the
resolution it will be shown at and then averaged down, with a threshold
rather than an OR, which is what stops a nearly-empty run of eight lighting a
pixel. The vertical axis is 62 either way and is untouched. The result is 558
bytes (`H'22E`) at `H'02452E`, and the routine takes no arguments at all --
every bound is a constant it writes into its own frame first.

**Two of its five loops are degenerate**, in a way that reads like a general
routine later fixed to one case: `H'21B188` sets a counter to zero and leaves
at one, so its body runs once with the counter at zero and the `× 72` it
computes from it is always zero; `H'21B204` sets a counter to one and leaves
at one, so its body -- which would have summed neighbouring counts together
-- never runs. Both are written out flat, since that is what they do.

`down/three-bits` and `down/bit-order` pin the threshold and the bit order
inside an output byte: with the threshold moved to four, eight cases fail;
with the mask shifted the other way, nineteen.

### Where `fit/req1`'s eighty million steps go

Not where an earlier version of this file said. Measured with
`trace_case.dart`: `fit/req1` makes **56,831** calls of `H'20022A` and
216,256 signed divides against **six** and 124 for `fit/screen`, and it never
reaches the design's terminator at all.

The cause is in the row copy. **Request 1's destination, `H'0282C1`, is 3,207
bytes below the design data at `H'028F48`**, so a bitmap bigger than that
overruns into it -- which the fitting rasteriser's 72 × 62 = 4,464 always
does, and the rotating one's largest, 19 × 150 = 2,850, never does. `fit/req1`
therefore has its own seeded design overwritten by the bitmap it just copied,
and walks on through the copy for another 56,000 stitch positions before it
happens on an `H'80 H'81` pair. Both sides do the same thing, so the case
still decides something. Whether the machine cares is not visible from here:
the design may well be reloaded from the card before it is walked again.

### A test in the row copy that cannot fire

`H'21B352` raises bit 5 of `H'FFFED4` when the copy has run past `H'05EC10`,
which is exactly the end of the 72,000-byte bitmap -- so the bound is the
right one. But the address it compares is `size + H'04D2D0`, **without the
`H'FFDC` that every source address in the loop above carries**, and a size
arriving as a word cannot exceed `H'FFFF`: the value tops out at `H'05D2CF`
and the branch is never taken. With the bias included it would fire for any
size above `H'1964` (6,500), which is about the 6,000 bytes `H'21A8E2`
clears, so that is very likely the limit it was meant to police. Reproduced
as written, and it has no case, because no input reaches it.

### The delay, `H'213BA0`

A busy-wait, `units` long, that polls the boot ROM's serial service once per
unit so the link does not go quiet while it waits. Six places ask for one:
`design_transform` for `H'3E8` at the end of a scale, `preview_draw` for
`H'64` at a time while it winds up, and four in the bring-up chain.

**The inner count is board-variant compensation, and it settles an error in
this file.** `H'FFFED9` bit 1 -- the flag `interrupt_controller_init` derives
from the P7DR strap -- picks 875 iterations against 425, a ratio of 2.06. The
same strap picks the external bus width, and in `ABWCR` **a set bit means
8-bit access**, so the strapped path (`H'FF`) is the *narrow* one and fetches
every instruction in two bus cycles where the unstrapped `H'BD` leaves areas
1 and 6 in 16-bit access. The larger count goes with the wider bus, which is
exactly what it would take for one unit to be the same length of time on
either board -- about a millisecond, at 875 iterations of a twelve-state loop
against 11.0592 MHz. `app_bringup.c` used to describe the strapped path as
"a wider, faster bus", which is backwards; it now says so and cites this.

**The spin is written in assembly**, and it is the one place in this
reconstruction where that is about the instructions rather than the result. A
C loop with nothing in it either disappears at `-Os` or comes back with a
different cycle count, and the whole point of the routine is how long it
takes. The four instructions emitted are the original's, byte for byte, so
the wait is the same length.

The harness cannot check a delay: it changes no memory. What it *can* check
is how many times the routine polls, and the cases make that visible.
`H'20022A` is `JMP @@H'04:8`, an indirect jump through the boot ROM's own
vector, so pointing the vector at `H'000004` at the tick counter (`H'21878C`,
which increments `H'0208EC` and returns) turns the poll count into a byte.
The redirect goes on both images. With the loop made to run `units - 1`
times, ten of the eleven cases fail.

### Loading a design off the card, `H'20C7DA`

Six callers, `design_transform`'s reopen path among them. Given a slot it
finds the design's stitch data on the card and copies it into `H'028F48`,
where `stitch_step` and the preview rasterisers read it. It answers 1 when
the design arrived and 0 for every one of the six ways it can decline, which
is what the caller stores at `H'020776` before falling back:

| | |
| --- | --- |
| `H'FFFED9` bit 1 clear | no card on this board variant -- and this one alone also raises `H'0206A4` bit 4 |
| `H'02445F` set | something else is using the card |
| the item's kind byte | `H'0201DF` of the current item's record must be zero |
| `H'0206A3` zero | no designs counted on the card |
| the slot is past the end, or lands before the first design |
| the copy hit the length limit without finding a terminator |

The middle two and the last raise `H'0206A4` bit 5, which the routine sets on
the way in and clears again only on success -- so that bit reads as "the last
attempt did not produce a design". The overrun case additionally sets bit 2.

**`H'0206A7` bit 0 picks between two card windows**, the same selector
`settings_bringup`'s two passes use: bit set reads `H'C00000` and takes its
per-slot bank byte from `H'0206CF`, bit clear reads `H'280000` and takes it
from `H'0206B7`. Either way the address is `window + (bank << 16) + 4`, so
the bank byte is a 64K page number and the four bytes at the top of a page
are a header the copy steps over. The copy stops at the same `H'80 H'81`
terminator everything else in this firmware stops at, and counts every byte
against the limit at `H'020768` so a card full of rubbish cannot run away
with it -- the terminating `H'81` is copied but not counted.

`H'20B56C`, the gate every card-touching routine goes through first (nine of
them), is a one-shot: it does nothing while the strap is clear or once
`H'0206A6` bit 2 is latched, and otherwise the **third** call is the one that
runs `settings_bringup`, latches the bit and records which caller asked. The
counter at `H'0206A8` goes up on every call either way.

**One detail no case decides**, and it is worth being plain about: on success
the slot's attribute byte at `H'0240B8` is written four times, building
`H'00`, `H'02`, `H'06` and finally `H'86`. Only the last survives, so a
comparison that looks at memory afterwards cannot see the first three. They
are reproduced because that is what the original does, not because anything
checks them.

The card is seeded at **both** windows and at both of the banks the two
per-slot tables name, with the first byte of each page encoding which page it
is -- so reading the wrong window or the wrong table copies a different byte
into `H'028F48`. An earlier version of the spec seeded the same bytes at both
and the window cases decided nothing at all: inverting the selector passed
30 of 30. With the pages distinguishable it fails 13.

## The design fit-up (`app_measure.c`)

`H'209EEE`, 792 instructions, run straight after a design comes off the card
and again whenever the item's settings change. It reads the design once from
end to end, works out how big it is and where its middle sits, records both,
and then **edits the design in place** so that stitching starts from the
middle rather than from wherever the first stitch happens to be.

What it leaves behind:

| | |
| --- | --- |
| `H'028ECE[design]`, `H'028F06[design]` | half the width and half the height, which `design_transform` scales |
| `H'020582`, `H'020584` | the same two, unindexed |
| `H'02409C[design]` | how many colours it counted |
| `H'0205AA[colour]` | the byte offset each colour ends at |
| `H'028F40` | the design's length in bytes |
| `H'FFFDC4`, `H'FFFDC6` | the centre, less `H'FFFDC0`/`C2` |
| `H'FFFED4` bit 15 | the design is too far off centre to place |
| `H'FFFEDD` bits 1-2, `H'FFFED9` bit 5, `H'FFFED4` bit 5 | it is longer than one of the three limits at `H'020764`/`68`/`6C` |

**The argument picks between two ways of running.** 0 and 2 turn on a flag
the routine keeps in its own frame, and that flag does three things: it
writes the two per-design size words, it clears `H'FFFDB0`, and it mirrors
every move command it inserts into the four parallel tables at `H'FFFD70`,
`H'FFFD80`, `H'FFFD90` and `H'FFFDA0`. Anything else and only the unindexed
pair and the design edit happen. `design_transform` asks with 1.

**The edit is the interesting half.** A design whose middle is not at the
origin has to be moved there first, and a single stitch byte only reaches
±127 -- so the offset becomes a whole number of full steps plus a remainder:
`-(half / 254)` full ones and `-(half % 254) / 2` left over. The design is
shifted up in memory by four bytes per step and the gap filled with `H'80
H'04` move commands carrying `H'7F` or `H'81` a time. A design already
starting with `H'80` and needing no move is left alone; one that does not
gets four bytes of null move inserted in front regardless.

Past `H'14` either way on either axis and it gives up on placing the design
at all, raising `H'FFFED4` bit 15 instead of moving it.

### The end offset the caller left in ER1

The end offset the shift counts down from is set **only** by the `H'81`
handler, so a design that runs to the length limit without a terminator
reaches the shift with whatever the *caller* left in `ER1`: the original
saves ER1 at entry, writes it nowhere but that handler, and reads it in
both shifts. It is an input, and the C takes it as one -- `end_in`, the
second argument. For a long time this section said the path could not be
reproduced and the reconstruction started the offset at zero; what each
caller leaves there, and the case that reaches it, are in "The end offset
in ER1" near the end of this file. `tight-scan` still gives both sides
zero; `tight-scan-end-8/14/60/64k`, `no-terminator-end-10` and
`colour-eats-end` give them the same non-zero value, the last with its
high word set, and the shift copies 65,540 bytes up on both.

Three negative controls: swapping the X minimum and maximum fails 26 of the
31 cases, halving the shift count fails 26, and dropping the colour-offset
table write or widening the `H'14` window fails 6 each.

## Session and slot leaves (`app_session.c`)

Six routines with nothing in common but being among the last things
`H'2072DE` and `main_dispatch` still reached at their original addresses.

* **`H'21BE3A` `colour_sequence_apply`** — the last of `H'2072DE`'s callees.
  Guarded twice: a clear attribute bit, or a colour count above `H'15`, both
  raise `H'FFFED4` bit 12 and give up. `H'028243` is a one-shot latch -- at
  zero it does the whole job and steps the latch, at one it skips to the
  tail, at anything else it does nothing at all.
* **`H'21BF82` `colour_table_sync`** — walks the item's colour list at
  `H'028246` against the copy it keeps at `H'021F74`, counting matches and
  refreshing the copy as it goes, so the answer is about the state *before*
  the call. It answers 0 only when everything agrees.
* **`H'211814` / `H'2117A2`** — two latches of the same shape over
  `H'FFFEF5` and `H'FFFEF6`, differing only in what they carry across the
  slot-table rewrite: an identity pair that is restored, or a longword at
  `H'028E8A` that is **added** back rather than restored, because
  `H'2116BA` leaves a delta there.
* **`H'20DBBA` `request_de_dispatch`** — ten arms on `H'0203DE`, eight of
  them a single call. A set `H'FFFED4` bit 5 on the way out clears the
  request whatever ran.
* **`H'20F250` `request_dd_dispatch`** — the bigger of `main_dispatch`'s two
  request dispatchers, and the one carrying the panel's commands.
  Twenty-four arms; see below.
* **`H'210F08` `home_sequence`** — `H'FFFEF0` selects between parking at the
  origin in three steps, each gated on both axis busy counts, and a
  buffer-exercise pass that writes `H'FF H'AA H'55 H'00` over sixty bytes,
  caps it with the terminator, and then blanks a thousand.

**A seeding bug the negative control found.** `colour_table_sync`'s
`all-match` case did not match: `H'021F89` and `H'021F8A` sit just above the
copy table and the loop that filled the table overwrote them, so no case
reached the "nothing changed" answer. Both sides agreed, so it passed while
deciding nothing. With the loop shortened, `all-match` writes **zero bytes**
-- the right shape for that answer -- and inverting the match test fails
three cases.

### Planning a move (`H'211AD4`, `app_motor.c`)

The last thing the motion engine reached at its own address, and the routine
`motion_reset` exists to call. It turns "the frame is at X,Y and wants to be
at U,V" into a direction, a step count and a speed profile per axis, then
hands both to `motor_next_x` and `motor_next_y`.

**Direction and distance.** `H'FFFD50`/`52` are where the frame wants to be
and `H'FFFD54`/`56` where it is; the difference goes to `H'FFFD58`/`5A` as an
unsigned count and the sign to two bits of `H'FFFF00` -- the X bit set for a
**positive** move and the Y bit for a **negative** one, the same axis
asymmetry `stitch_step` shows. The "where it is" pair is then overwritten, so
the routine is destructive and can only be run once per move.

**The two ratios** at `H'FFFDD0` and `H'FFFDD4` are the axes' relative
speeds as floats: the longer axis gets 1.0 and the shorter one gets
`long / short`, so the two finish together. Three things force it back to
1.0 -- a clear `H'FFFD42`, a ratio above the float ceiling at `H'0205AA`, or
a ratio above 3.0 on a move longer than 256 steps either way. A stitch-mode
move with `H'FFFEE4` at 4 forces both to 2.0 instead.

**The profile is a 140-entry jump table per axis** -- one entry per step
count, bounded at `H'8B` -- and it collapses to **sixteen distinct rows**
that are a plain acceleration table. The longer the move, the more ramp steps
it gets (`H'FFFDDC`), the earlier it starts slowing (`H'FFFDD8`, the count
less a bias that grows from 8 to 31), and the shorter its top interval
(`H'FFFDCE`, counting **down** from `H'17` to `H'08`). The two ends are
special: one or two steps do not ramp at all, and two to seven steps take
their interval from `H'FFFD59` rather than a constant. The X and Y tables are
identical in shape, so the reconstruction has one table read twice where the
original writes the two axes out arm for arm -- about 560 instructions of
near-duplicate code replaced by sixteen rows of data.

`motor_routines.json` gains 79 cases: one step count either side of every row
boundary on each axis, the direction bits, and the three ratio clamps.
Shifting one row boundary by one fails 2 cases, changing one bias fails 8,
dropping the `H'FFFD59` term fails 5, and flipping the X direction bit fails 5.

### The panel's request dispatcher (`H'20F250`)

Twenty-four arms on `H'0203DD`. It drives two port bytes high, clears
`H'FFFED4` bit 14, runs one arm, and clears the request on the way out -- so
an arm that wants the request to survive cannot have it.

**`H'FFFED4` bit 14 is "that was refused".** Almost every arm is gated on a
bit of `H'FFFEDB` -- bit 1 for most, bit 2 for the first and the
twenty-third -- and a shut gate makes the arm do nothing except set that bit
back. Since the routine clears it first, afterwards it reads as "the request
I just made was not allowed".

**Arms 13 to 21 are one arm nine times**: fetch, store the arm number less
twelve into `H'021CC0`, hand zero on, and raise `H'FFFDB5`. Arm 12 is the
same with a zero instead of a number and without the `H'FFFDB5`. They are a
loop over the number here, which is the only place in `app_session.c` that
departs from the original's shape -- offsetting that number by one fails ten
cases, which is the check on it.

Ten of the twenty-four are a single call to one of the arms below, which are
now rebuilt too. Three cases stub `H'20D77C`, two levels down: arm 1 reaches
it through `card_slot_scan`, and it does not return under the harness.

That stub used to sit at `H'20D6DE` and be a bare `RTS`. **It stopped working
the moment `H'20D6DE` became C** -- the original still hit the stub and the
rebuild called `card_slot_scan` instead, and three cases failed. The stub now
sits at `H'20D77C`, which both images reach, and it records rather than
merely returning; see below.

## The panel arms (`app_panel.c`)

The ten arms `request_dd_dispatch` hands a panel request to. They are the
panel's own state work: what the display shows about the card, which item is
being edited, and what the machine will do next.

| | | |
| --- | --- | --- |
| `H'20FF48` | `panel_card_status` | the card's slot count and its warning bit |
| `H'2101B8` | `panel_refresh` | redraw the item, keeping a rollback copy |
| `H'21006C` | `panel_progress` | the two progress bytes at `H'0282AE` |
| `H'20FD70` | `panel_ready_status` | whether the machine is ready to sew |
| `H'20FA4C` | `panel_enter_edit` | start editing, and pick the item's kind |
| `H'20FCAA` | `panel_restore_kind` | put a saved kind back and re-enter |
| `H'20D6DE` | `card_slot_scan` | walk the card's occupied-slot bitmap |
| `H'20CD84` | `card_thumbnails` | read up to fifteen slot thumbnails |
| `H'21042C` | `panel_state_update` | the panel switch, and what changed |
| `H'20809C` | `design_scan_flags` | walk the design and summarise it |

`H'0201DF`, the current item's kind byte, is the thread through all of them.
Four write it and most of the rest branch on it; `panel_state_update` is the
one that notices it has changed and acts, which is why five of the others
call it straight after writing it.

### `panel_state_update` reads the panel switch off two port pins

`H'FFFFD7` is P7DR, and its top two bits are the switch. Both high is "no
panel" and clears `H'FFFDB2`; both low is "panel present" and sets it;
**in between it leaves `H'FFFDB2` alone**, which is why the two half-set
cases are there. `H'020878` remembers the switch and `H'020879` the kind, and
the routine acts only on a change -- a switch that moved takes one path, a
kind that moved takes another, and neither moving returns at once.

Four separate quiet-machine tests can each raise `H'0205A7`, and all four are
also gated on `H'02087A` being non-zero, so the four have a case each and a
fifth says what happens when `H'02087A` is clear.

### `design_scan_flags` summarises a design into one byte

`H'FFFEDC` gets a bit per thing found: bit 0 a proper end, bit 1 a colour
change, bit 2 a jump, bit 3 an `H'80` escape, bit 4 a command it does not
recognise, bit 5 an `H'80` whose second byte is not `H'07`, bit 6 running
past the length limit at `H'02076C`.

**Bit 7 is "there was a short run"**: it goes up whenever ten or fewer
ordinary stitches passed since the last command. The counter is reset by some
arms of the escape table and not by others, and that is the only difference
between the `H'01` and `H'04` arms and between `H'02` and `H'03` -- `H'01`
falls into `H'04`'s code after testing and resetting, `H'04` is the entry
that skips both.

**A command is four bytes**, `H'80`, the code, and two more: each arm
advances three from the code byte and the `H'80` that got it there advanced
one. The first version of the cases wrote five-byte commands, which walked
the reader off the pairs -- every later flag was then decided by the
misalignment instead of by the command, and the `H'01`-versus-`H'04`
distinction was not decided at all.

The bound is `at > end`, not `>=`, and **that only decides anything when the
byte at the bound is the terminator**: the out-of-range exit ignores the run
counter, so a walk that runs off the end sets the same bits either way. The
case that decides it puts `H'80 H'81` exactly at `H'02076C + H'028F48`.

### A live card slot cannot be run at all

`card_slot_scan` calls `H'20D77C` for every set bit of the slot bitmap, and
`H'20D77C` clears 64K at `H'04D2D0` and then **flash-programs those 64K into
the slot's card page**. The per-word status poll in the RAM driver at
`H'021E6C` waits for a bit 7 the dump's card window never raises. Sixty
million steps is not enough; it is a hang, not a slow case.

A bare `RTS` in its place would make the calls invisible again and leave the
32-entry bound undecided, so the stub the cases seed **records**: twenty-two
bytes that add the slot number into `H'0204F1` and leave the last one in
`H'0204F0`. Which slots were visited, and how many, is then two bytes of
ordinary work RAM the comparison checks like any other, and inverting the
bound to 24 fails seven cases.

### A 64K blob of stack, programmed into flash

Two `panel_refresh` cases and every live `card_slot_scan` case set `H'0206A6`
bit 2, the card-already-looked-at latch tested at `H'20B5F6`. Without it the
path reaches the card-detect probe at `H'20D876`, which writes `H'1234AC`
into a **four-byte stack temporary** and then programs 64K starting at that
temporary's address into the flash window at `H'DF0000` -- 65,532 bytes of
whatever the stack happened to hold, read back four bytes later to decide
whether a card is there.

The probe's own answer is unaffected by the other 65,532 bytes, but they are
compared, and the original's stack history and a C reconstruction's cannot
agree. Finding this took a full write-by-write diff: **every byte of work RAM
and of on-chip RAM matched**, and the only divergence was in the flash
window, from a source that turned out to be the stack.

### One stub, in one place

`casestub.py` holds the recording stub now. Six generators had their own
copy of the bytes, which is how the page-and-source split had to be made
six times to be made once; a seventh copy in `gen_dispatch_cases.py` was
missed on the first pass and quietly kept seeding the old stub, which is
exactly the failure the duplication invites. The module carries the
disassembly of the eighty-two bytes and the reason each address is what it
is.

### Where the seeding was wrong twice

`H'0206B7` and `H'0206CF` are the two per-slot bank tables addressed **from
one**; the tables themselves start at `H'0206B8` and `H'0206D0`. Seeding from
the base-1 addresses writes `H'0206B7` as well, and that byte is the low byte
of the 32-bit slot bitmap at `H'0206B4` -- so `card_slot_scan`'s cases walked
a bitmap they had not asked for, and a slot the seed never set was scanned.

The two windows also have **separate start indices**, `H'0206AC` for the
`H'C00000` half and `H'0206A0` for the `H'280000` half. Seeding them equal
left "which index does this half skip by" undecided; three cases now seed
them apart.

## The leaves the panel arms call (`app_leaves.c`)

Between them these fourteen are the whole of what a panel request does to
the card and to the session.

| | | |
| --- | --- | --- |
| `H'20C094` | `card_design_store` | write the working design onto the card |
| `H'20D77C` | `card_slot_erase` | blank one slot and program it |
| `H'20D94A` | `card_used_percent` | how full the card is, or `H'64` for "no" |
| `H'20F8A6` | `design_tail_shift` | save the bytes past the end, or put back |
| `H'20F9FC` | `work_block_save` | stash the 168-byte working block |
| `H'20FA08` | `work_block_restore` | put it back, clear the design length |
| `H'210776` | `session_flags_set` | rewrite `H'FFFEDB` from the item's kind |
| `H'219230` | `session_reopen` | re-open the session over the card |
| `H'21930A` | `card_region_open` | point the region at the `H'280000` window |
| `H'21966A` | `session_close` | close it again |
| `H'2193D4` | `card_present_get` | `H'021CC4` |
| `H'2193DC` | `region_ready_get` | `H'021CC8` |
| `H'2193E4` | `design_fits` | does the design fit the hoop? |
| `H'219432` | `design_fill_percent` | how much of the hoop it fills, 0..100 |
| `H'2194AC` | `design_prepare_sew` | everything the sew needs, in order |

### A routine that answers with its caller's register

`H'2186AC` picks one of three arms on `H'024481` and sets ER4 in each. Its
FALL-THROUGH -- anything but `H'00`, `H'10` or `H'20` -- **assigns ER4
nowhere**, and the routine still ends `ADD.L #7,ER4 / MOV.L ER4,ER6`. It
therefore answers with whatever its caller happened to be holding in ER4,
plus seven.

Its caller is `design_fits`, and ER4 there is the hoop's capacity. So on
that arm the design's demand comes out as *the capacity plus seven* and
nothing ever fits -- which is presumably not what anyone intended, but it is
what the machine does. Reproducing it needed a new thunk (`nat_a_r4`) that
sets ER4 as well as ER6; without it the reconstruction answered "fits" where
the original answered "does not". Only `H'024481` = `H'00` was seeded until a
case was built for the fall-through, and the error sat there unnoticed.

The overhead in the same routine reads `H'10E` in the disassembly and is
`H'20E`: `H'2193F6` has already put `H'01` into **R5H**, the high byte of the
low word, before the `ADD.L`. The case that catches that is the one at which
capacity and demand are exactly equal.

### Writing the card means erasing a page

`card_slot_erase` and `card_design_store` both hand a 64K page to `H'21CC1C`,
which copies a driver into RAM at `H'021DD8` and runs it there -- the chip
cannot be read while it is being written, so the driver cannot live in it.
Neither can run under the harness: the driver's per-word status poll waits on
a bit the dump's card window never raises.

Their cases seed a **recording stub** over `H'21CC1C`: fifty-eight bytes that
keep a running sum of every (page + source) in `H'0204F4` and a call count in
`H'0204F1`, and restore ER5 and ER6 (both callers use them across the call).
A running sum rather than the last pair, because the two-page write hands it
two pages one after the other and a stub that remembered only the last could
not tell them apart.

**That stub has now moved three times for the same reason.** It began as a
bare `RTS` at `H'20D6DE`; when `H'20D6DE` became C the original kept hitting
the stub while the rebuild ran its own code, and three cases failed. It moved
to `H'20D77C`, and when that became C twelve more failed the same way. It
moved to `H'21CC1C`, and when THAT became C -- it is in the geometry block
below -- the same thing happened again.

It now sits at `H'21CA22`, which is the flash driver itself rather than
anything that calls it: `H'21CC1C` copies those `H'100` bytes down to
`H'021DD8` and jumps to the copy, and it is the copy's per-word status poll
that waits for a bit the dump's card window never raises. Both images reach
it however `H'21CC1C` is built, and there is nothing below it to rebuild. **A
stub belongs at the code that cannot run, not at the nearest caller** -- each
of the three earlier addresses was a caller, and each rotted the moment it
was reconstructed.

`card_design_store` shifts the whole design UP four bytes in place to make
room for an `H'80 H'80 H'80 H'8A` header, appends the `H'22E` thumbnail from
`H'02452E`, `H'80 H'81 H'80 H'89`, and a two-byte design number one past the
highest in the slot table -- then shifts it all back down, so `H'028F48`
reads the same before and after. A design over 64K needs **two consecutive
free slots**, and the free-run counter is used nowhere else.

### Seeding a 64K design without seeding 64K

The two-page arms need a design whose walk runs past `H'10000`, and writing
that many bytes into a case would be absurd. Instead one `H'80 H'81` is
seeded at a chosen offset and the walk crosses whatever the dump already
holds to reach it -- identical on both images. The offsets used were checked
against the walk first: **a lone `H'80` costs two bytes**, so not every
offset is one the walk actually steps on.

### Where the seeds were not deciding anything

Four groups had to be rebuilt after a negative control found nothing:

- **Every `design_tail_shift` case took the overrun arm.** The bound is
  `H'02076C` less `H'140`; with a limit of twenty that sits *below* the
  design itself, so all fourteen cases refused before doing anything.
- **`H'02445F` is overwritten before it is read.** `session_close`, which
  `session_flags_set` runs first, copies `H'021DD7` into it -- so seeding
  `H'02445F` put every kind-1 case in the same arm.
- **`H'024080` is overwritten too**, from `H'0208EC`, inside that same
  `session_close`. It is the tick byte that has to move to reach either side
  of the `H'0F` the arm compares against.
- **P7DR was never seeded**, so every `session_reopen` case ran the
  card-in path.

### What the cases still cannot decide

`design_fill_percent` has an arm that answers ZERO when the percentage comes
out over a hundred, and **nothing reaches it**. The percentage is
`(H'217274 - H'217298) * 100 / H'217274`, and both terms are derived from the
same two bytes at `H'0208E0` and `H'0208F2`; `H'217298` is never the larger.
Nine hoop shapes were tried, from ten units to four million, and the answer
was 100 or below every time. Exactly 100 IS reached, so the `>` in that test
is decided -- it is only the arm beyond it that is not.

Three calls of `H'217274` in the same routine have their results dropped on
the floor. Deleting one fails no case, and cannot: `H'217274` reads two bytes
and writes nothing, so how many times it is called is not observable. They
are transcribed because they are there.

### What `app_panel.c`'s cases cannot decide

`panel_refresh` saves six values on the way in -- the three size words at
`H'028ED0`, `H'028F08` and `H'028E98` and the three status bytes at
`H'024486`, `H'02409D` and `H'0240B9` -- and **writes them all back
verbatim** at the end, so the redraw is undone whatever it did. Restoring
them in the wrong order fails nine cases.

That makes the four-times stamp it lays into `H'0240B9` (`H'00`, then bits 1,
2 and 7) unobservable: the byte is restored before the routine returns, and
none of the natives on the path reads it. Dropping bit 7 from it fails
nothing. It is transcribed from the disassembly, and **the identical stamp in
`card_thumbnails`, where the byte is not restored, is verified** -- dropping
bit 7 there fails seven cases.

Two gates also needed a case built for them rather than found: `H'210776`,
which runs first in `panel_ready_status`, **rewrites `H'FFFEDB` from the
item's kind**, and only kind 4 leaves bit 2 set -- so until kind-4 cases were
added the ready answer was never read and the `H'64` stand-in never written.
And `H'2193E4` measures the design against the hoop with `H'028F44` as one of
its terms, so with that seeded large it always answers no; one case seeds it
clear to get a yes.


## The card sequencers (`app_card.c`)

All eight arms `request_de_dispatch` dispatches to. They copy design
blocks between the card image at `H'250000` and the working buffer at
`H'028F48`, and format a fresh card.

| | | |
| --- | --- | --- |
| `H'20DC74` | `card_store_step` | write a design back, three steps or five |
| `H'20DDF4` | `card_load_one` | read one block into the buffer |
| `H'20DF10` | `card_load_range` | read a range, five steps |
| `H'20E122` | `card_load_capped` | read up to a cap, then cap the buffer |
| `H'20E30E` | `card_measure` | find the design's end and check it fits |
| `H'20E87C` | `card_format` | blank two 64K pages and write them out |
| `H'20EDC2` | `card_finish` | mark the slot done and end the session |
| `H'20E97E` | `card_merge` | merge every item's design into one |

**They all step the same sub-state.** `H'0203FF` counts the step within a
request and `H'0203DE` holds the request; a handler either advances `H'0203FF`
and returns, so the main loop comes back next pass, or clears both and is
finished. Nothing here waits -- the waiting is the main loop's, one step per
turn.

**The block table is one-based.** Four of them start by asking `H'20E4BA` to
walk the card (or the buffer) for `H'80 H'88` and `H'80 H'81` markers, filling
a table of up to 28 longword pointers with a count just above it. Entry zero
is the start of the area and each marker adds one, so block *k* runs from
`table[k-1]` to `table[k]`. That indexing is the easiest thing here to get
wrong.

### Two negative controls that found nothing, and why

Four controls were run and **two of them passed** -- which meant those parts
of the reconstruction were not being decided at all:

* **The block-table off-by-one.** The dump is a no-card image, so `H'20E4BA`
  returned a degenerate table and every copy loop moved zero bytes either
  way. Fixed by seeding a card at `H'250000` with three markers and a
  three-block design in the buffer, so a selection below the count reaches
  the copy instead of the equal-to-count branch. It now fails 3 cases.
* **The `H'64` bias on `card_measure`'s guard.** The guard's *outcome* is the
  same whenever it fires, so shifting where it fires changes no memory. It is
  only decidable where one side of the bias reaches the terminator and the
  other does not -- forty-eight bytes of guard-checking pairs and then
  `H'80 H'81`, with the limit set either side. It now fails 1 case.

The other two controls worked first time: inverting `card_store_step`'s
long-sequence step 2 fails 2 cases and reordering `card_finish`'s attribute
bits fails 3.

### The merge, `H'20E97E`

The largest of the eight at 315 instructions. It walks `H'020422` from zero
to the block count **as a loop variable** -- the same byte the rest of the
firmware treats as "which item is selected" -- and for each one either copies
that item's block into the growing buffer or hands it to `H'22D228` to be
laid out, building one design out of all of them.

**Its frame is the interface.** Three callees are handed a pointer into it
instead of arguments: `H'20E4BA` fills the block table at `+H'16` with the
count at `+H'86`, and `H'20EF18` and `H'20F044` are both handed `+H'0A`,
where the two placement offsets sit followed by the two placed coordinates
and the write pointer -- `H'20F044` reads that pointer out of `+H'12`
through its own pointer, which is why it is stored there first. The frame is
reproduced as a flat `H'88`-byte buffer with the offsets written out rather
than as a struct, because the offsets are what matters and a struct's padding
is the compiler's business.

**The table indexing here is zero-based**, unlike the four sequencers above:
the loop variable starts at zero, so block *k* runs from `table[k]` to
`table[k+1]`. Getting that wrong was the first thing the cases caught --
shifting it fails 8.

Between items, when more remain and the machine is quiet, it asks for phase 7
and resets the session, so a long merge is broken into sessions rather than
done in one go. `H'028E8E` bit 2 set at the end of a pass stops the loop
early and is the one exit that does **not** raise `H'FFFED9` bit 6.

### Three wrong assumptions, all the same root cause

Working through this file I twice wrote a limitation into a spec comment that
turned out not to exist, and once seeded a card that could not work:

* "`H'20E4BA` and the rest do not return under the harness" -- they all do.
  That belief made the first version of this spec 16 gate-only cases; it is
  now 84 with the working steps compared, block table and all.
* "`H'20EF18` does not return, so multi-pass merges need it stubbed" -- it
  returns fine. **Both were the same omission: this spec was not seeding the
  SSRs with TDRE clear**, so `H'20022A` blocked and everything above it
  looked unreachable. Every other spec in this directory already did it.
* The custom card images ended with `H'80 H'81`. `H'20E4BA` **stops** on
  `H'80 H'88` and merely records on `H'80 H'81`, so a card without an
  `H'80 H'88` runs the scan to its length bound, answers zero, and makes
  every caller give up -- three cases were passing while doing nothing.

The remaining real gap is small: `card_format` reaches `H'21CC1C` and
`H'21CBD8`, the two card writers, which genuinely do not return, so its two
cases replace them with a bare `RTS` on both images. `card_measure`'s reload
path with the attribute bit set reaches `colour_sequence_apply`, whose own
callees do not return, so only the clear side of that branch has a case.

Four negative controls on the merge: shifting the table index fails 8 cases,
writing the cap forwards instead of backwards fails 2, dropping the
between-items gap fails 12, and changing the scale multiplier from five to
four fails 12.

## Verification

Every reconstructed routine that returns is checked against the original
bytes, one routine at a time, with `tool/compare_routines.dart`: it runs the
original at its address and the rebuild by symbol, from the same seeded
memory, and compares **every byte each side changed**.

    cd EmbroideryModule/application && make
    ./mergeapp -a app_low.bin -c app_code.bin \
        -m ../MemoryDump-EmbroideryModule-*.bin -o /tmp/emb_merged.bin
    cd ../..                       # bernina_artista180
    dart run ../tool/compare_routines.dart \
        EmbroideryModule/application/bringup_routines.json

| spec | cases |
| --- | --- |
| `app_float_routines.json` | 115 |
| `double_routines.json` | 216 |
| `transform_routines.json` | 33 |
| `preview_routines.json` | 93 |
| `measure_routines.json` | 31 |
| `session_routines.json` | 66 |
| `card_routines.json` | 84 |
| `panel_routines.json` | 151 |
| `leaves_routines.json` | 153 |
| `geometry_routines.json` | 136 |
| `stream_routines.json` | 91 |
| `flash_routines.json` | 55 |
| `cardleaf_routines.json` | 81 |
| `move_routines.json` | 103 |
| `frame_routines.json` | 1,369 |
| `dispatch_routines.json` | 83 |
| `ports_routines.json` | 97 |
| `ready_routines.json` | 48 |
| `sci_routines.json` | 170 |
| `motor_routines.json` | 165 |
| `screen_routines.json` | 21 |
| `handlers_routines.json` | 34 |
| `stitch_routines.json` | 29 |
| `bringup_routines.json` | 9 |
| `settings_routines.json` | 30 |
| `scramble_routines.json` | 8 |

`frame_routines.json` is the one spec not in the repository: at 88 MB of
generated cases it outgrew GitHub's file limit, so `make` writes it from
`gen_frame_cases.py` (a second's work) whenever the generator or a stub it
seeds changes, and a fresh checkout has it after the first build. The
other specs are small and stay committed.

**3,471 cases, all passing**, plus `harness_selftest.json`'s 10 and the boot
ROM's 9 slot cases and its 19-of-19 protocol replay next door.

`stitch_routines.json` seeds a whole small design — ordinary pairs and one of
each escape kind — and walks it in all four directions from every interesting
offset; `ready_routines.json` covers each of the eight steps in each of its
gate outcomes, every hoop size, and the signed compare in step 6.

Most of these routines rewrite what the dump already holds, so a bare call
would change nothing and a comparison of what changed would pass even if
neither side had done anything. The cases therefore **fill the target ranges
with a poison value first**, and the comparison is then of real stores.

### What the harness cannot decide

`startup_phase_init` has no cases, `slot_table_init`'s update branch has
none, and neither has `settings_bringup`'s scan loop. All of them wait on, or
poll through, `H'20022A` — which reaches the boot ROM's `serial_service` and
blocks — and the harness masks interrupts and stops the timers deliberately,
so that the window either side runs in is deterministic. Under those
conditions **the original does not return either** — a traced call of
`H'201998` with both wait bytes clear runs 632,969 calls of `H'20022A` and is
still going — so there is nothing for a call-and-compare to decide.

What makes `settings_bringup` testable anyway is that on this card the first
pass's scan range comes out empty (`H'C50000` start against an `H'400000`
end), so everything around the scan is compared without the scan running:
135,541 steps against the rebuild's 119,243, 63 bytes, byte for byte.

One further path is left out: a case with `H'0206A6` bit 2 clear calls
`H'20D876` first, which builds a structure on the stack and writes a record
at `H'DF0000`. Where that record lands depends on the caller's frame, and the
frames cannot match — the original's is a hand-written `H'28`-byte frame, the
rebuild's is whatever GCC chose. Both sides run it and complete; only that
record differs.

Those two paths were checked instead by reading the compiled bodies against
the original disassembly, instruction for instruction: the shared `JSR @ER0`
GCC emits serves both the one-time `H'2167F2` call and the per-turn
`H'20022A`; the tick path branches back to the first wait; and the closing
block writes `H'FFFED4`, sets bit 7 of `H'FFFED9` and clears bit 6 of
`H'FFFED8` in that order, as the original does.

## The session and geometry block (`app_geometry.c`)

Thirty-three routines: the hoop measurements the sew-ready test compares,
the `H'020D0x` descriptor a design is written through, the card's flash
identification, and the block moves that carry a slot between the card and
`H'02452E`.

### `H'020904` is a bitmap of taken hoop slots

`H'217298` counts the CLEAR bits in it, and spends 291 instructions doing
so: a sixteen-way jump table, one arm per bit position, each arm seventeen
instructions of identical shifting to reach the same byte and a `BLD` of a
different bit. That is what a compiler produces from a switch over
`index & 15` when the bit number has to be an immediate, which on this part
it does. Here it is one shift. The range guard in front of it -- `index & 15`
compared against 15 -- can never fire and is left out.

### The card is identified by a JEDEC autoselect

`H'21798E` writes `H'AA` to `H'5555`, `H'55` to `H'2AAA` and `H'90` to
`H'5555` in the window at `H'400000`, which puts a flash chip into
autoselect, where offset 0 reads the manufacturer and offset 1 the device;
`H'F0` puts it back.

Two families are recognised, and the interesting one is family **2**: a part
whose first two bytes are UNCHANGED by autoselect, and whose `H'5555` and
`H'2AAA` read back the command bytes just written. For that part the two
saved bytes are written back afterwards, because there they are data rather
than an ID. Family **1** is a part reading `H'1F H'A4` at offset 1 and again
at `H'10001`. Anything reading `H'33` first answers 0 without being probed
further.

### The block moves go through the DMAC

`H'216C0C` and `H'216ADC` are the two movers, and `H'021DD6` picks how:
**2** programs the DMA controller at `H'FFFF20`, waits for `H'FFFF27` bit 7,
and lets the hardware do it; **1** copies in software through a
256-byte-page-bounded loop; anything else does nothing at all.

That matters for the cases as much as for the machine. On the software path
none of `slot_write`, `slot_header_write` or `page_read` changes a byte the
harness can see, so where a block was aimed decided nothing -- the shift by
six that turns a slot number into an offset could be a shift by five and
every case still passed. With the DMAC selected the destination lands in
`H'FFFF28` and the length in `H'FFFF24`, and it is decided.

### A second routine that answers with a caller's register

`H'218BFE` has the same defect as `H'2186AC`, one level worse. Its three mode
arms each set ER3 to the byte count; the fall-through -- `H'024481` anything
but `H'00`, `H'10` or `H'20` -- sets it nowhere, and the copy loop that
follows runs ER3 times. There ER3 is whatever the routine's OWN CALLER left
in it.

`H'2186AC`'s leak could be reproduced, because the register it read was one
its C caller also held. This one cannot: a C function has no caller's ER3.
The count is taken as zero, the fall-through has no case, and it is the one
arm in the file written from the disassembly and not checked against it.

### Where the seeds were wrong, again

Five groups had to be rebuilt after a control found nothing, and four of
those were the same mistake -- a poison fill laid down after the value it
was meant to leave alone:

- **`H'200600` is code, not a table.** `palette_reset` takes its eight
  default bytes from there, so the cases seeded a palette over it -- and
  `H'20060C`, twelve bytes along, is the 32-by-32 multiply `H'217298` ends
  with. Every `hoop_usable` case stopped returning.
- **`H'021DD7` is the low byte of the `H'021DD6` word.** `H'21966A` reads it
  as a byte and `H'216C0C` reads the pair as a word; seeding the byte after
  the word left every case on `H'021DD6` = 0, which is the path that moves
  nothing, so the DMAC was unreachable.
- **`H'02445F` sits inside the `H'024455` poison range**, and it is the
  card-busy byte `card_thumbnails_page` refuses on. Every one of its eleven
  cases refused three instructions in.
- **`H'024481`, `H'024482` and `H'024483` sit in that range too**, so every
  mode arm below picked the same one.
- **`H'021B8A` is copied in from the card before it is read**, so seeding it
  decided nothing; and `H'2169F6` accepts a pointer only at or below
  `H'DFFFFF`, so the twenty bytes at the page address have to be five
  pointers that all pass before the two behind flags are ever reached.

### What the cases cannot decide

Four mutants survive, and two of them provably must:

- `hoop_usable`'s loop ends on `!=`, not `<`. From zero counting up they are
  the same loop.
- `card_thumbnails_page` refuses when `H'0206A2` less the page offset
  reaches `H'1B`. Falling through instead computes a count of zero and
  copies nothing, so at exactly `H'1B` the two are the same routine.

The other two are gaps, not equivalences:

- `descriptor_size` hands `H'218764` a word one greater than its argument,
  and `H'218764` reads neither that word nor ER6 -- it calls `H'217CE8` with
  two constants. The increment goes nowhere.
- `card_directory_load`'s slot loop stops after ONE slot under the harness.
  The mode byte it acts on is not the seeded `H'024481` but the seventh byte
  `H'217590` pulls off the card stream, and that is not one of the three it
  accepts. The clamp to twenty-seven slots and the `H'3D08` bound on the
  thumbnail store are therefore untested.

## The block movers and stream readers (`app_stream.c`)

Nineteen routines, and two ideas run through all of them: the card is
written a 256-byte page at a time through a RAM staging buffer, and a design
is read as a byte STREAM that follows a chain of pages.

### A page holds `H'FC` bytes and a four-byte link

`stream_get` walks that. Below offset `H'FC` it hands back the byte and steps
on; at `H'FC` it reads the longword there, adds the card base, and carries on
in the next page. A link that fails `pointer_ok` -- anything above
`H'DFFFFF` -- poisons `H'021CAC` with `H'FFFFFFFF`, and every later read
answers `H'FF` for ever.

`stream_seek` skips whole pages by following that chain and the remainder by
reading and dropping bytes, which is why seeking is cheap by the page and
linear within one.

### `H'021DD6` picks how a block moves

**2** hands it to the DMA controller at `H'FFFF20` and returns without
waiting; **1** stages each page through `H'021DD8`, fills the part the run
covers, and programs it back; anything else does nothing at all. A run that
starts mid-page is cut at the boundary, so the first chunk is short and the
rest are whole pages.

`H'216ADC` and `H'21C9DC` are the SAME TWENTY INSTRUCTIONS, byte for byte, at
two addresses. Only the flash-driver loader uses the second copy --
presumably because it is reached from code that has to keep working while the
flash the first copy lives in is being written.

### A guard that is dead everywhere except once

Four routines here and in the geometry block unroll a sixteen-way switch over
`index & 15`, one arm per bit of the slot bitmap at `H'020904`, because the
bit number has to be an immediate. Each carries the same range check, a
four-bit value compared against fifteen, and in three of them it cannot fire.

**In `hoop_chain_free` it can.** That one reaches the bit through a SIGNED
divide by sixteen rather than a shift, and `DIVXS` leaves a negative
remainder for a negative slot index -- which reads as far above fifteen
unsigned. A chain whose head sits below `H'0208F2` therefore erases its pages
and clears no bits at all. The reconstruction had the guard dropped as dead
until a case with a negative index was built; the case that decides it now is
a slot index of exactly minus sixteen, where the divide gives group −1 and
remainder 0, so the guard passes and the byte cleared is `H'020902` -- one
word BELOW the bitmap.

### A routine that writes back its own leftovers

`H'200380` clocks eight longwords out to the panel, eight times forward and
then three rounds in reverse. It reads two longwords from its argument into
ER2 and ER3 on the way in and stores them back from ER2 and ER3 on the way
out -- and neither register survives thirty-two calls. What lands there is
whatever `H'200340` last left in them.

A C compiler would spill the real values and restore them, and be wrong.
Reproducing it needed a thunk (`nat_a_r23`) that carries ER2 and ER3 THROUGH
each call rather than around it. This is the third register leak in the
reconstruction, after `H'2186AC` and `H'218BFE`, and the first where the
leaked registers are the routine's own.

### `H'20022C` is not a routine

It is `JMP @@H'08:8`, one slot of the entry table, dispatching through the
boot ROM's vector at `H'000008` -- the delay the flash sequences wait with.
It is already in the rebuilt image verbatim and there is nothing to
reconstruct.

### Stacked arguments, and one more fill in the wrong place

Six of these take arguments on the stack that the reconstruction takes in
registers. The harness has a `stack` field for exactly this: it puts the
value at an offset from SP on the original's side while `regs` puts it in
`ER0`/`ER1`/`ER2` on the rebuilt one. At entry the layout is [return address,
4][first argument, 4][second, 2 or 4], so the offsets are 4 and 8. Before
that field was used, routines with stacked arguments simply had no cases --
`descriptor_page_set` still has none for that reason.

And the same seeding mistake as the last two turns, once more: the `H'021CCE`
page buffer is filled for `H'120` bytes, which reaches `H'021DED` -- over
`H'021DD6`, the byte that says how a block moves. Seeded before the fill it
read back `H'5A5A`, which is neither 1 nor 2, and **every `block_write` case
did nothing at all**. The fills now go down first and the scalars after them.

## The leaves below the movers (`app_flash.c`)

Nine routines, and one of them corrects a reading from the turn before.

### `H'200300` and `H'200340` are not a panel clock

Reading `H'200380` on its own, the pair looked like the two halves of one:
eight words handed to them alternately, then three more rounds in reverse,
and a write-back at the end that stored clobbered registers over the two
longwords it had read. That last part is true -- ER2 and ER3 do not survive
thirty-two calls -- and the routine was reconstructed with a thunk
(`nat_a_r23`) that carried those registers through each call so the leftovers
would land correctly.

Reading the two callees shows what the leftovers are. Each takes a word, adds
the OTHER accumulator to it, indexes four 256-byte tables at `H'22FF62`,
`H'230062`, `H'230162` and `H'230262` with the four bytes of the sum, rotates
the result left three, and XORs it in. **It is a checksum**, seeded from the
pair at the caller's pointer and written back there, and `H'200380` is
renamed `region_checksum`. Once the two steps were rebuilt the accumulators
became ordinary C values and the thunk was no longer needed at all.

The reconstruction was right; the description was wrong. Nothing about the
first reading was contradicted by its cases, because the cases only ever saw
the bytes that changed.

### `H'22F1CE` really is `strcpy`

`ADDS` does not touch the flags on this part, so the `BNE` after it still
sees the byte the `MOV.B` moved. The loop ends on the NUL and copies it, and
the answer is the destination it was given.

### The card is an AMD-command flash

`flash_chip_erase` writes `H'AA` to `H'5555`, `H'55` to `H'2AAA` and `H'80`
to `H'5555` to arm, then the same three with `H'10` to commit -- the chip
erase -- and waits `H'64` through the boot ROM's delay vector. It is the
mirror of the autoselect probe in `card_flash_id`.

### The flash write is three commands and a poll

`flash_write_arm` is the AMD byte-program command -- `H'AA` to `H'5555`,
`H'55` to `H'2AAA`, `H'A0` to `H'5555` -- in the chip that `H'FF0000` of the
address selects. The mask is the CHIP, not the page, so every page of a chip
arms it the same way.

`flash_write_wait` is the data poll that follows. While an AMD part is
programming, bit 6 of the byte being written flips on every read; when it is
done, two reads in a row agree. It reads the byte twice, waits one delay unit
if they differ, and gives up after seventeen tries.

**Nothing in a stopped machine changes between two reads of the same
address**, so under the harness the two always agree, the count is always
zero and the answer is always 1. Six addresses were tried -- RAM, the card,
the flash window, and the timer, serial and DMA registers -- and every one
took the same twenty-two steps. The poll, the delay, the answer of 0 and
which bit is masked all have no case, and cannot have one.

### The comparison sees what changed, not the order

`flash_page_program` arms the command, hands the staged page to the DMAC and
waits. Swapping the first two fails nothing, and never could: they write
disjoint addresses -- `H'5555` and `H'2AAA` of the chip against the DMAC's
registers -- and a comparison of final memory cannot distinguish two orders
of disjoint writes. This is the first place in the reconstruction where that
limit has actually bitten; it is worth knowing it is there.

### A page's link starts at `H'FC`

`stream_put` puts the byte in the `H'021CCE` buffer at the offset in
`H'021DCE` and counts every byte ever written in `H'021DD2`. When the offset
reaches `H'FC` -- where the four-byte link begins -- a new slot is taken, its
offset becomes the link, the buffer is flushed to the page it belongs to and
the next page starts empty. The test is on the LOW BYTE of the offset, so it
fires every `H'100` and not only the first time.

### What the record reader actually reads

`stream_read_record` pulls seven header bytes over `H'020D42` and then the
bitmap whose size the mode in the seventh implies. A bitmap of `H'0E40` bytes
or less is stored at `H'020D49`; a bigger one is read and thrown away.

**The compare against `H'0E40` is signed**, so a count with its top bit set
reads as negative and takes the STORING arm -- thirty-three thousand bytes of
it -- where an unsigned compare would have dropped them. `H'FF` times `H'81`
is the case that shows it.

Its cases needed the mode and size seeded into bytes four, five and six of
the card page the stream is on, not into the descriptor: the descriptor's
copies are gone before the routine looks at them. Seeded the wrong way every
case read a mode of `H'46` and refused, and both of the `H'0E40` mutants
survived.

This is also the answer to something left open two turns ago:
`card_directory_load`'s slot loop stops after one slot under the harness
because the mode byte it acts on comes off the card stream through here, and
the dump's card window does not hold one of the three it accepts.

## The card sequencers' leaves (`app_cardleaf.c`)

Eleven routines, and one distinction runs through nearly all of them.

### `H'80 H'81` and `H'80 H'88` are not the same terminator

`H'88` ends a DESIGN. `H'81` ends a BLOCK, and a design too big for one card
page has one at every join. Which of the two a walker stops on is most of
what separates these:

| | |
| --- | --- |
| `design_save_copy`, `design_restore_copy` | stop on either |
| `card_page_load`, `card_block_scan` | stop only on `H'88` |
| `card_block_scan` | and RECORDS every `H'81` it passes |
| `design_mark_end` | stops on either and overwrites it |

`design_append_saved` is where it matters most: it swaps the two. The `H'81`
that ended the design being appended to becomes the join, and the `H'88`
that ended the design being appended becomes the new end.

`card_block_scan` builds the block table the rest of them index -- `H'71`
bytes, a longword per block start and the count at offset `H'70` -- and each
entry points just PAST its terminator, not at it. An escape that is neither
terminator costs four bytes there, the same arithmetic `design_scan_flags`
walks with.

### `move_split` cuts a long move into `H'7F` steps

The record holds a delta pair and an output pointer. While `H'22F8CC` says a
delta is too big to send as one byte, the move is emitted as `H'80 H'04 dx
dy` records of at most `H'7F` -- or `H'81`, which is minus `H'7F` -- until
what is left will fit.

### The stub has now rotted four times

The card spec's writers were stubbed with a bare `RTS` at `H'21CC1C` and
`H'21CBD8`. Both became C this turn and last, and `card_format` stopped
returning: the original hit the stub while the rebuild went round it through
`H'21C9DC` and `H'200240`.

The stubs are now on the two flash DRIVERS at `H'21CA22` and `H'21CAEC` --
the `H'100` bytes each loader copies down to `H'021DD8` -- so a stub there
runs whichever loader ran, and there is nothing below them left to rebuild.
That is the fourth address the same stub has occupied, and the first that is
not a caller of the thing that hangs.

**They also had to stop being a bare `RTS`.** The page each loader writes
arrives on the stack, and an `RTS` throws it away: with one in place,
swapping `H'250000` for `H'260000` in `card_write_design` failed nothing.
The recording stub makes the choice visible, and the same fix went into the
card spec, where `card_format`'s two pages had the same hole.

### Stack offsets are from SP, not from inside the routine

`H'20E4BA` reads its stacked argument at `H'14` because it has sixteen bytes
of pushes in front of it; the harness's `stack` field wants `H'04`, which is
where the argument sits when the call is made. Seeding `H'14` puts the value
four words past where the routine looks, and the first run of these cases
had every one of them scanning from address zero.

### Reaching the second card page

`card_write_design` writes a second page only when the block table's last
entry runs past `H'038F48` -- 64K of design. Seeding 64K into a case is
absurd, so one `H'80 H'88` goes at a chosen offset and the walk crosses
whatever the dump already holds to reach it, identically on both images.
`H'FFFE` is the offset that puts the last entry exactly on `H'038F48`, which
is the one value the greater-than in that test decides.

## The move planner (`app_move.c`)

`screen_frame_update` (`H'22D228`) ends every frame by asking whether the two
screen coordinates have moved, and hands them to this block when they have.
Five routines:

| | | |
| --- | --- | --- |
| `H'22DE26` | `fp_round_to_int` | round half away from zero |
| `H'2296C4` | `screen_rotate_pair` | mirror and rotate a pair in place |
| `H'22A4E0` | `move_run_steps` | walk from here to there, one step at a time |
| `H'22A29A` | `move_to_target` | take a new target in millimetres |
| `H'22A706` | `move_scale_table_init` | the frame's float constants |

Everything here is IEEE single precision carried in a longword and worked on
through the `H'2006xx`-`H'2009xx` library in `app_float.c`. There is no
hardware float on an H8/3003, so `float` never appears in the C either --
the patterns are `u32` and the library is called by name.

Two routines below the block are still the original's, reached natively:
`H'228CEC` decides how many steps a delta takes, and `H'228A9C` takes one.

### The rounding error is carried forward

`move_run_steps` divides the delta into `count` equal float steps, but the
motion side only takes integers. Each step is rounded, and then the
accumulator is corrected by (ideal step - integer step taken) before the
next one:

    x_acc = fp_add_sub(x_acc,
                       fp_subtract(REG32(0x0005EDDEUL),
                                   fp_from_int((u32)(s32)dx)));

`H'05EDDE` and `H'05EDE2` hold the ideal step, so the run lands exactly on
the target instead of drifting by up to half a unit per step. The cases that
find this are the ones where the division does NOT come out whole -- 3.5 over
three steps is 1.1667 each -- and the first version of the spec had almost
none: every case used round numbers, and dropping the correction from the C
failed two cases out of eighty. With uneven divisions in the spec it fails
six on the x axis and sixteen on the y.

### A sixth register leak, and it is an argument this time

`H'22A4E0` hands `H'228A9C` its x step in R6 -- the LOW word of ER6 -- and
never writes E6. What is in E6 is whatever rounding the y step left there:

      H'22A632  JSR @H'22DE26          ; ER6 = the y step as an integer
      H'22A636  MOV.W R6,E3            ; only the low half is kept
      H'22A638  MOV.W @H'05EDD4:24,R6  ; only the low half is written
      H'22A64E  MOV.W R3,R6            ; and again
      H'22A650  JSR @H'228A9C

So the argument is `(round(y) & H'FFFF0000) | (u16)round(x)` -- for a
negative y step that high half is `H'FFFF`, not zero. The abort arm at
`H'22A6E4` has the same shape with ER6 never written at all, so what goes
there is the high half of the routine's own first argument. Both are
reproduced explicitly; clearing the high half instead fails nine cases and
two respectively.

### The mirror spares more than zero

`screen_rotate_pair`'s mirror flips the sign bit rather than subtracting, and
skips the flip when the top sixteen bits of the value are zero:

      H'2296F4  MOV.W E6,E6
      H'2296F6  BEQ H'2296FC
      H'2296F8  XOR.W #H'8000,E6

That spares `+0.0`, which is presumably what it was for. It also spares every
denormal below 2^-110, which is what the test actually says -- a case seeded
with `H'00004000` goes through unmirrored. Dropping the guard fails two cases.

### `H'20022A` stops coming back on the fourth step

`H'228A9C` reaches `H'21D7A0`, the design-buffer writer, which calls the boot
ROM's serial service. Seeding both SSRs clear -- the trick that has worked
everywhere else -- gets the first three calls through it, and then the link's
state has moved on and `H'20022A` never returns. Eight hundred million steps
later neither side has come back. That is the ORIGINAL doing it: both sides
hang at the same instruction.

So the spec seeds a recording stub over `H'228A9C` on both images, keeping a
call count, a sum and the last value for each of its three arguments. Eleven
`live-` cases -- the runs short enough to finish before the link stalls --
keep the real driver, so the stub is not the only thing the block has been
checked against.

The stub goes at `H'228A9C` itself, not at a caller. That is the fifth place
this project has put a stub and the lesson from the four before it: a stub
belongs at the code that cannot run.

### What the cases cannot decide

- **The ORDER of a run of steps.** The stub records sums, a count and the
  last value. A reconstruction that emitted the same multiset of steps in a
  different order would pass. Every value, how many there were and which was
  last are pinned; the permutation is not.
- **`H'228CEC` reads its count out-parameter before writing it** and compares
  it against `H'03E7`, so an uninitialised local in the caller decides one
  flag. The two sides put that local at different stack offsets. Both read
  zero out of untouched RAM, which is why the cases agree -- it is a real
  dependence on stack garbage, not something the reconstruction invented, and
  nothing here decides what the machine does when that word happens to be 999.
- **`move_to_target` converts each coordinate twice** -- once for the upper
  bound and once for the lower -- and the second conversion cannot be
  observed, since `fp_round_to_int` writes nothing outside its own frame.
  Reproduced as written rather than kept in a variable, but no case would
  know.

### Twenty-three negative controls

Every one of them fails cases:

| mutant | cases failed |
| --- | --- |
| the step not added to `H'05EDF0` | 39 |
| the last-step flag never cleared | 36 |
| `H'04E6A6` not raised | 24 |
| rounding always up | 21 |
| the x10 scale dropped | 20 |
| the scaled pair stored instead of the arguments | 20 |
| the y carry-forward dropped | 16 |
| `count == 1` becomes `count == 0` | 15 |
| ER6's leftover high half cleared | 10 |
| the rotated pair written back swapped | 8 |
| the rotation adds where it subtracts | 6 |
| the x carry-forward dropped | 6 |
| `H'05EE90` taking the whole constant, not its low word | 6 |
| the refusal bound unsigned | 5 |
| the table's 60 as 65 | 5 |
| the upper bound off by one | 3 |
| the lower bound off by one | 3 |
| the mirror without its zero guard | 2 |
| the abort arm's high half cleared | 2 |
| only the x coordinate range-tested | 2 |
| `H'05EDD4` ignored | 1 |
| the hold-off counter's `>= 1` as `> 1` | 1 |
| four command bytes cleared instead of five | 1 |

Three of them are the reason the spec grew twice. Dropping the x
carry-forward failed **two** cases against the first eighty, because every
case divided evenly; six uneven-division cases took it to six and the y one
to sixteen. The two bound mutants failed **nothing** at all until the spec
grew cases either side of 3400 -- the first "at the bound" case used 340,
which is nowhere near it.

## The frame (`app_frame.c`)

The four routines `screen_frame_update` calls directly, in the order it
calls them:

| | | |
| --- | --- | --- |
| `H'220028` | `frame_state_reset` | put the whole engine back to zero |
| `H'21DC4E` | `frame_transform_load` | the item's scale, rotation and mirror |
| `H'228E20` | `frame_path_plan` | turn the design into a path |
| `H'22DE5C` | `frame_command_run` | walk the path, driving the carriage |

They read as four halves of one program rather than four functions, because
they share one working set:

    H'04E68B[5]  the commands the motion side is being given now
    H'04E690[5]  the commands this step produced
    H'04E695[5]  the commands held over to the next step
    H'04E69A     how many steps the plan came to
    H'04E75A     stop        H'04E75C  restart from the top
    H'04E786     how far along the design the planner has got
    H'05EDCA     the step the runner is on
    H'05EDEE/F0  where the carriage is, in integer units
    H'05EEB4/B8  the x and y scales
    H'05EEBC/C0  the rotation's cosine and sine

Still original, reached natively: `H'227394` (read one design record),
`H'22A9A2` and `H'22AA50` (the step cursor), `H'22D3F8` (the hub),
`H'227294`, `H'22F8E0` and `H'22F258` (cosine and sine), `H'21CD9A` and
`H'21D58C`.

### One field is doubled and its neighbour is not

Every setting in the sixteen-byte item record at `H'02001C` is a byte, and
nine of them are turned into a float the same way: convert, double, and
divide by a hundred in DOUBLE precision. Two are not:

- **the stitch length** (`+4`) is converted and divided by TEN, with no
  doubling -- so a stored 92 is 9.2 mm;
- **the outline width** (`+A`) is doubled AND divided by ten -- a stored 12
  is 2.4, not 1.2.

The first version of this file had the outline on the stitch length's shape,
and three cases caught it. Dropping the doubling now fails three; adding it
to the stitch length fails one.

### `H'04E7DA` is a constant and an array at the same time

`frame_state_reset` writes `H'3C8EFA03` -- 1/57.295, radians per degree --
to `H'04E7DA`, and `frame_transform_load` reads it there to scale the
rotation. `frame_path_plan` ALSO treats `H'04E7DA` as the base of an array of
four-byte bounds indexed by the colour block at `H'04EB04`, and the
companion array at `H'04E96A` is indexed the same way. The constant is entry
zero; the planner only ever indexes from entry one, so the two uses never
collide. It is the same four bytes all the same.

A bound whose top byte is set is skipped, and `H'FFFFFFFF` is what the
planner writes into a bound it has used up.

### Out of the band goes to 1.0, not to the band's edge

Seven fields are clamped, and none of them is clamped to its bound:

      if (v < 0.01) v = 1.0;
      if (v > 3.0)  v = 1.0;

so a design scaled to 4.0 comes out at 1.0 rather than at 3.0. The two tests
are applied in SEQUENCE to the same register, which means a value that fails
the first is tested again as 1.0 and passes the second -- the second test
cannot fire on a value the first has already replaced. The four density
fields use a `BLT` on the upper bound rather than a `BGT`, so exactly 4.0 is
out of band where exactly 3.0 is in.

A field is only ever "in band and not 1.0" if the record holds something
between the bounds, which is what raises `H'04E754` and `H'04EB00`. The first
version of the spec had no such case -- every off-nominal density it seeded
was clamped straight back to 1.0 -- and a mutant that raised `H'04E754` for
one field too many failed nothing. Five cases with in-band values fixed it.

### `H'228A9C` is the only stub left

`frame_command_run`'s cases began with five recorders standing in for
routines that could not be run: `H'22D3F8`, `H'227394`, `H'22A9A2`,
`H'22AA50` and `H'228A9C`. Four of them have gone, and every one went
because the routine underneath was rebuilt -- at which point the stub stops
covering anything, since a stub seeded over the original's address is
invisible to the rebuild's own copy. That is stubs five and six of this
project's seven rots, and the first two to rot from being finished rather
than from moving.

What the stubs used to supply, seeding now supplies better:

- the cursor reads the path out of `H'044E08`, `H'047CF4` and `H'04ABE3`,
  which a case lays down directly;
- the reader takes its step from `H'04E75E`, `H'04E760` and `H'04E762`
  whenever `H'04E752` is clear, which keeps `H'21CF70` out of the picture;
- and the pass ends on a `H'63` in the path rather than on a countdown,
  because that is what raises `H'04E75A` in the real hub.

That last one is the sharpest change. The stub raised `H'04E75A` itself, so
every case ended whatever the path said. The real hub CLEARS `H'04E75A` on
the way in and only raises it again on a `H'63`, so a seeded stop flag ends
nothing and a path without a stop in it runs for ever -- in the original as
much as in the rebuild. Every `frame_command_run` case now carries a stop.

### The first pass never moves

`frame_command_run` sets a flag on the way in and clears it at the bottom of
the pass, and stage two turns round at once while it is set. A frame that
arrives, finds work and ends there has done its bookkeeping and nothing else;
the carriage is only driven on the SECOND pass. Twelve `second-` cases send
the first pass back to the top through `H'04E75C`, and they are the only ones
in which `move_run_steps` is reached at all -- 69,000 steps against 1,000.

### What the cases cannot decide

- **`H'22D3F8`'s own behaviour.** The hub is a recorder in every
  `frame_command_run` case. What it does with the three words, and what it
  would put in `H'04E756` / `H'04E780` / `H'04E75A`, is not decided here --
  only what it is handed and what the runner does with what comes back.
- **`H'04E786` is set to ONE whenever `H'04E78A` is set**, which is above
  every bound a case would seed, so the planner's two bound arms are skipped
  on a first pass. They are reached through resumed passes instead.
- **The planner's dead stack writes.** `H'228E20` zeroes two longwords at
  frame offsets `H'1E` and `H'22` and a word at `H'26` and never reads them
  again. They are not reproduced, and no case could tell.

### Thirty-six negative controls

Every one of them fails cases. Re-measured against the spec as it stands --
the three stubs coming out and the step cursor becoming real moved most of
these numbers up:

| mutant | cases failed |
| --- | --- |
| the planner's last step is not counted back | 56 |
| the compaction base is H'04E690 | 55 |
| the planner's lane stride | 49 |
| the planner's grow command is H'61 | 44 |
| the mean scale is a sum, not a mean | 36 |
| cos and sin the other way round | 36 |
| the x scale not doubled | 35 |
| the stitch length over a hundred | 34 |
| the rotation offset dropped | 34 |
| five degrees a count becomes ten | 32 |
| the runner's held commands are not copied | 27 |
| the planner's record stride | 21 |
| the runner's first-pass gate dropped | 21 |
| the runner keeps the old cursor as H'05EDE6 | 21 |
| the planner's step is divided by a hundred | 19 |
| the clamp keeps the bound instead of 1.0 | 5 |
| the runner does not give the cursor back a step | 4 |
| the outline width not doubled | 3 |
| the unscaled-outline nudge dropped | 3 |
| the angle bound tested the other way round | 3 |
| the planner leaves the used-up bound alone | 3 |
| the runner's grow flag is cleared, not set | 3 |
| the stitch length falls back to its bound | 2 |
| the reset's step table is 999 entries | 2 |
| the reset's bound constant | 2 |
| the reset's stride is four not eight | 2 |
| H'05EE90 takes the whole constant | 2 |
| the runner's H'0B is not treated as a move | 2 |
| the runner moves even when the point has not changed | 2 |
| the stitch length doubled too | 1 |
| the scale band's top is 4.0 not 3.0 | 1 |
| the density band's top test is a > not a >= | 1 |
| the density flag raises H'04E754 as well | 1 |
| the reset's record table is 2999 entries | 1 |
| the planner's 30000 bound rounds instead of truncating | 1 |
| the runner scales x by the y scale | 1 |

Six of them failed NOTHING against the first version of the spec, and each
one said something about what the spec was missing rather than about the
reconstruction:

- **the record stride** and **the step divided by a hundred** -- `H'227394`
  was live and the dump's design is empty, so every step came back zero and
  neither mutant changed a byte. Steering the reader through `H'04E752`
  fixed both.
- **the 30000 bound rounding instead of truncating** -- no case had a step
  between 29999.5 and 30000, which is the only range where the two
  conversions disagree at the bound. 29999.6 fixed it.
- **the used-up bound left alone** -- the bound arms are skipped whenever
  `H'04E786` is one, which is what `H'04E78A` sets it to. Six cases on
  resumed passes reached them.
- **the extra `H'04E754`** -- every off-nominal density was outside its band
  and clamped straight back to 1.0, so the flag never fired. Five in-band
  cases fixed it.
- **x scaled by the y scale** -- the two scales were equal in every case.
  Three cases with them different fixed it.

## The step cursor (`app_step.c`)

The three routines the frame's two halves share, and the three the frame's
own cases used to have to stub:

| | | |
| --- | --- | --- |
| `H'227394` | `design_step_read` | read one step out of the design |
| `H'22A9A2` | `step_cursor_read` | read the step the cursor is on |
| `H'22AA50` | `step_cursor_rewind` | shift what is left of the path to the front |

The path lives in three parallel arrays, one entry per step:

    H'044E08[n]                    the step's first coordinate, a float
    H'047CF4[n]                    its second
    H'04ABE3 + H'0BBB*lane + n     its commands, five lanes of one byte

and they are indexed from ONE, which is why the bases the writers use
(`H'044E0C`, `H'047CF8`, `H'04ABE4`) are one entry past the bases the readers
use. `H'04E69A` says how many steps the path came to.

### The cursor is the caller's, and both routines move it

Neither cursor routine owns anything: they take a POINTER to a longword the
caller keeps -- `frame_command_run` passes `H'0005EDCA` -- and move it
themselves. `step_cursor_read` advances it on every call, INCLUDING the call
where the cursor is zero or negative and nothing is read, which is what makes
a pass that would otherwise spin run off the end of the path instead.

`step_cursor_rewind` reads the count out of **the cursor's own low word**,
as a word two bytes past the pointer, rather than from a separate field. A
mutant that reads the high word instead fails one case; one that reads the
whole longword and truncates fails none, because that is the same thing.

### Two index shapes, and they are not the same

`step_cursor_read` computes its two indexes differently and both are
reproduced as written:

      MOV.L @ER2,ER5 / SHLL.L ER5 / SHLL.L ER5     the coordinate index:
                                                   a 32-bit shift of the
                                                   whole cursor
      MULXU.W R1,ER5 / EXTS.L ER5 / ADD.L ER4,ER5  the command index: a
                                                   16-bit lane offset,
                                                   sign-extended, plus the
                                                   cursor as a longword

The planner's own lane index (`app_frame.c`) is a third shape again -- the
add happens BEFORE the sign-extend there. Nothing in the module gets near
the wrap, but the three are written out separately rather than shared.

### The reader carries the position, not the step

`H'21CF70` hands back two INTEGERS, how far this step moves on each axis.
`design_step_read` adds them to the running position at `H'04E776` and
`H'04E77A` and hands the caller where the step ENDS UP. `H'04E752` set means
the first record has already been read, so the reader runs at the bottom of
the pass instead of the top and the record read last time is the one turned
into a step this time.

### One store that is dead, and provably

    REG8(0x0004E690UL) = REG8(0x0004E763UL);

`H'04E763` is the low byte of the word at `H'04E762`. When that word is
non-zero the packing loop just below writes the same byte to the same place;
when it is zero, this writes zero over the zero the clear at the top of the
routine left. There is no state in which it does anything, and taking it out
fails none of the 166 cases -- not because the spec is thin but because the
store cannot be observed. It is reproduced because the original does it.

### Reaching the end of the design

Two arms only run when `H'21CF70` says there is nothing left, and for a
while no case reached either: a probe planted in them fired on nothing. The
reader answers zero when the design BUFFER has run past `H'0444C8`, so six
cases push `H'021FB2` past `H'01B580` and get there. Before that, both the
"jump and stop" mutant and the "spare command words" mutant failed nothing;
after it they fail three each.

### One path the reconstruction pins and the original does not

`design_step_read` jumps straight to its end-of-design test when `H'04E752`
is set and `H'21CF70` answers zero -- and at that point the two locals the
test reads have not been written. What the original tests there is stack
garbage. The reconstruction pins them to zero, which is what a fresh stack
gives and what the cases that reach it see; nothing here decides what the
machine does when they are not.

### Twenty-seven negative controls

Twenty-six of them fail cases:

| mutant | cases failed |
| --- | --- |
| the cursor does not move on | 42 |
| the reader's end marker is H'0B, not H'0A | 41 |
| the reader keeps empty command slots | 40 |
| the reader's two axes swapped | 38 |
| the cursor's lane stride | 35 |
| the reader packs from H'04E690, not H'04E68F | 34 |
| the reader does not update the position | 32 |
| the cursor's two arrays swapped | 29 |
| the cursor's coordinate stride is one entry out | 29 |
| the rewind does not step the cursor back | 26 |
| the rewind's new cursor loses its plus one | 26 |
| the rewind's lane copy loses the cursor | 24 |
| the rewind copies from the wrong place | 9 |
| the reader does not advance H'04E786 | 9 |
| the reader does not carry the position forward | 7 |
| the rewind clears the tail from the reader's base | 5 |
| the reader's step is unsigned | 3 |
| the reader's jump and stop swapped | 3 |
| the reader does not clear H'04E752 | 3 |
| the reader's spare command words go one slot late | 3 |
| the empty read does not move the cursor on | 2 |
| the cursor reads four lanes, not five | 2 |
| the rewind's past-the-end test is off by one | 2 |
| the rewind does not clear the tail | 2 |
| the cursor's zero test is unsigned | 1 |
| the rewind's span comes from the cursor's HIGH word | 1 |
| the reader's first command slot is skipped | 0 |

The twenty-seventh is the dead store above, and it fails nothing because
nothing can. Three more failed nothing until the spec grew: the two
end-of-design mutants, until six cases pushed the design buffer past
`H'0444C8`; and the cursor's signed zero test, until the path picked up a
marker at the entry BELOW the one a case starts on, so a cursor reading from
a wild index has something to read.

Two mutants were withdrawn rather than counted: "the cursor advances before
the read" and "the span comes from the whole cursor" were both rewrites of
the original that computed exactly the same thing. The second is worth
keeping in mind -- `REG16(cursor_at + 2)` IS the low half of the longword at
`cursor_at`, so reading the word and truncating the longword are the same
operation on this machine. Reading the HIGH word instead does fail a case.

## The hub (`app_hub.c`)

`H'22D3F8`, the one routine `frame_command_run` calls per pass, and where
the frame's work actually happens: it walks the step cursor forward, turns
each step into drawing coordinates, hands them to whichever of four arms the
mode words select, and decides whether the pass is finished.

The three words the caller points it at are its only argument and its only
answer. It clears the first on the way in, and the arms below write a
NEGATIVE value there to say the pass has to stop.

Two loops, and neither of them is a `for`:

| | | |
| --- | --- | --- |
| outer | `H'22D472` | one colour block |
| inner | `H'22D5D8` | one step |

The outer one is re-entered while the pass is not finished or the block
still had commands in it, and left through `H'04E75A`. The inner one runs
until the cursor overtakes where the pass started, runs past `H'04E69A`, or
the block index at `H'05BE04` goes past a thousand.

### One index, fourteen times

    (H'05BE04 << 3) + (H'05BE02 << 2)   in SIXTEEN bits, then sign-extended

-- eight bytes per colour block and four per pass within it. It indexes six
parallel tables: `H'04EAFA` and `H'050A3A` (the drawing coordinates),
`H'059EB6` and `H'05297A` (what the two geometry arms compute), and
`H'0548BA` (the turn between one step and the next). The original
recomputes it before every single use, which is what the reconstruction
does too -- and it has to, because `H'2276EE` is handed the ADDRESSES of
`H'05BE02` and `H'05BE04` and moves them on.

### A step with a command in it is not drawn

The inner loop reads a step, copies its commands to `H'04E695`, and then:

- a `H'63` anywhere raises `H'04E75A` and ends the pass;
- ANY other command at all sends it straight round for the next step.

Only a step with five empty command bytes reaches the geometry. That single
fact defeated the first three versions of these cases: every path they fed
put a command on every step, so the drawing path, the turn and all four arms
were reached by nothing at all. Probes planted in each of them fired on zero
cases. Paths of empty steps ending in one stop fixed it -- the four-arm
dispatch went from zero cases to thirteen.

Two more conditions sit in front of the geometry, and each of them cost a
version of the spec as well: `H'04E73A` has to have reached `H'04E72C`
before `H'220A14` is called at all, and the step it computes has to be at
least `H'3DB851EC` -- 0.09 -- long, or the pass gives up with one of two
flags depending on whether it has run past its own limit.

### The turn, and the one place a sign is thrown away

`H'0548BA[idx]` is the angle between the last step and this one. A negative
turn has a full circle added to it (`H'04E7D2` is 2*pi), and then

    REG32(0x0004E700UL) = REG32(0x000548BAUL + blk_ix()) & 0x7FFFFFFFUL;

keeps its size without the sign -- `AND.W #H'7FFF,E6` on the high word,
which is the module's usual way of taking the absolute value of a float.

### Which arm takes the step

Four, and the first that matches wins: `H'2225FE` when `H'04E6A2` or
`H'04E70A` is set, `H'2259D6` on `H'04E69C`, `H'225F4A` on `H'04E69E`, and
`H'223DD4` when none of them is. All four are skipped when `H'04E6A4` is
set or the block's own word is already non-zero.

A second, larger set of gates decides what to do at the END of a pass, and
it is mostly a test for "nothing about this design is actually transformed":
five separate conditions each fall back to `H'22952A`, the plain arm, when
the scales are exactly 1.0 and the mirror, rotation and outline are all off.

### Two register leaks, and neither of them is an argument

`H'2237BC` and `H'22952A` are both handed an ER6 whose HIGH half is left
over -- from the frame pointer in one case and from `H'2237BC`'s own return
in the other. Neither is an argument: both routines push E6 as a
callee-save and read only `R6`, which the disassembly settles rather than
the cases (`@(H'0016:16,ER7)` in `H'22952A` and `@(H'0014:16,ER7)` in
`H'2237BC` -- the slots the saved E6 lands in -- are read nowhere in
either). The reconstruction passes the word alone and says so.

### What the cases cannot decide

- **The twelve routines below it.** `H'223B32`, `H'2276EE`,
  `H'220A14`, `H'21E404`, `H'2225FE`, `H'2259D6`, `H'225F4A`, `H'223DD4`,
  `H'2237BC`, `H'22952A`, `H'22AC02` and `H'220BB0` were all still native
  when this was written; what they do was not decided here, only what they
  were handed and what the hub did with what came back. (Most are C now --
  `step_place`, `step_classify`, `pass_mode`, `step_plot`, `stitch_place`,
  `plan_arm` and the geometry -- but `frame_hub`'s own controls have not been
  re-measured against that, so this remains the honest account of them.)
- **The dead store at `H'22D552`.** The block index is written to a frame
  slot and never read again. It is not reproduced, and no case could see it.

### Forty negative controls, and sixteen of them decide nothing

| mutant | cases failed |
| --- | --- |
| the pass limit is three, not two | 58 |
| the overtake test is >= | 57 |
| the held commands are not copied | 57 |
| the stop command is H'62, not H'63 | 57 |
| the block index's colour stride is four, not eight | 47 |
| the block index drops the pass | 47 |
| the block counter is not advanced | 47 |
| one drawn step is enough to go on | 47 |
| a step with commands is drawn anyway | 25 |
| the cursor is not put back to H'05EDEA | 22 |
| the limit test is <= | 21 |
| the step counter is not backed off by one | 17 |
| the running angle is not carried on | 17 |
| the step's two coordinates swapped | 16 |
| the three-deep shuffle loses a step | 16 |
| the turn is subtracted the other way round | 16 |
| the running angle is kept the wrong way round | 16 |
| the point is not carried on | 16 |
| the short-step arm raises the other flag | 4 |
| the outer loop runs once and stops | 4 |
| the pass ends one step early | 2 |
| H'04E780 is raised where it is cleared | 2 |
| the short-step bound is a tenth larger | 1 |
| the within-limit arm does not save the point | 1 |
| the nowhere-to-draw bound is unsigned | **0** |
| the two drawing scales swapped | **0** |
| the drawing coordinates are multiplied, not divided | **0** |
| the overtake test is not signed | **0** |
| a negative turn is not brought back into range | **0** |
| the turn's size keeps its sign | **0** |
| the drawing gate ignores H'04EB00 | **0** |
| the four arms are tried in the other order | **0** |
| the block's answer is tested unsigned | **0** |
| the block bound is a hundred, not a thousand | **0** |
| the two-step arm does not clear its flags | **0** |
| the mode floor is one, not two | **0** |
| the stop does not add H'04E6F6 to the mode | **0** |
| the plain arm's scale test is dropped | **0** |
| the half-plan test uses the whole plan | **0** |
| the outer loop ignores the commands-left flag | **0** |

Twenty-four fail cases. The sixteen that do not are not slack in the spec --
three rounds of cases went at them, and the last round took the spec from
176 to 196 -- but a limit of running the hub with thirteen native routines
underneath it. Probes settle which:

- **Only `H'223DD4` is ever taken.** Replacing the whole four-arm chain with
  that one call fails NOTHING. The mode words are set when the hub starts --
  a marker on `H'04E6A2` and `H'04E69C` at the top of the pass fires on six
  cases -- and gone by the time the dispatch reads them, so something in
  `H'224398`, `H'223B32` or the geometry arms clears them each block. Which
  arm goes with which mode is therefore undecided, and so is their order.
- **`H'04EB00` is never zero at the drawing gate**: forcing the gate the
  other way fails nothing, so the branch past it is untested.
- **The turn is never negative**: the fixup and the sign mask on `H'04E700`
  both sit behind `H'0548BA[idx] < 0`, and `H'21E404`'s answers never get
  there. Widening the test to `< H'7F000000` fails 34 cases, so the block
  IS reached -- it is the sign that never happens.
- **`H'05ECEC` is never negative and never past 30000**, so the refusal
  bound's signedness, the two scales' pairing and divide-versus-multiply are
  all undecided. It is non-zero in two cases, which is what makes the block
  visible at all; `H'224398` decides the rest.
- The remainder -- the mode floor, `H'04E6F6`'s contribution, the two-step
  arm, the half-plan test and the block bound -- turn on values `H'2237BC`,
  `H'22952A` and `H'227394` produce.

Every one of these is written down rather than papered over: they are the
argument for doing `H'224398` and `H'22AC02` next, not for calling this
block finished.

### Which arm a new run starts in

| | | |
| --- | --- | --- |
| `H'223DD4` | `step_classify` | which arm a new run starts in |

The last of the hub's four arms to be rebuilt, taken when no run is under
way: it decides which of the other three the next step belongs to by
raising one of their flags. It has no frame at all -- only the caller's
answer word, saved on the way in -- so there are no frame offsets in it to
misread.

| flag | arm | when |
| --- | --- | --- |
| `H'04E69E` | satin | the turn is within `H'05EDFA` of pi, and this step's span is within a ratio (`H'05EE2E`) and a difference (`H'05EE2A`) of the last |
| `H'04E6A2` | outline | a reversal that is not satin, and within `H'05EE12` of pi |
| `H'04E70A` | too sharp | from the offset `offset_from_step` measures, against `H'05EE16` and `H'05EE1A` |
| `H'04E69C` | stitch-place | the turn is NOT near pi, and the span is within `H'05EDFE` of the last |

A reversal also shifts the point history down by one before anything is
measured. On the way out a run started in outline or too-sharp takes its
step count from `H'04E72C`; one started in satin or stitch-place with
`H'04E6A0` already set is REFUSED -- its flags go back down, `H'04E6F6`
gets reason two and the answer word `H'FFFF`; and one that started nowhere
sets `H'04E6A0`.

The original writes the two span tests of the reversal branch out twice,
once for a span above the last and once below, differing only in which way
round the ratio is taken. They are one test here; the calls are the same,
in the same order, either way.

Its cases seed EVERY input explicitly rather than leaving any to the base
seeder, and poison every word it writes, so a correct store of the value
already there still shows -- the lesson of four earlier rounds in this
block.

### Fifty-four negative controls, and one withdrawn

Against the 1,293-case suite, over two rounds of cases:

| mutant | cases failed |
| --- | --- |
| the answer word is not cleared | 32 |
| the middle turns are not skipped | 27 |
| the high-turn edge is not folded | 26 |
| the reversal is measured from 2*pi | 23 |
| the history count is not shifted | 20 |
| the last length is not remembered | 20 |
| the middle angle is not shifted | 20 |
| the middle count is the whole count | 20 |
| the middle point is not shifted | 20 |
| the oldest angle is not shifted | 20 |
| the oldest point is not shifted | 20 |
| the reversal offset goes to the other word | 20 |
| the reversal offset is from the wrong point | 20 |
| the run start is not remembered | 20 |
| the reversal turn is not made absolute | 17 |
| the mark goes to the other table | 15 |
| the refusal test is inverted | 14 |
| the step count is not carried | 12 |
| nothing-started does not arm the refusal | 10 |
| the tail ignores the outline flag | 9 |
| outline does not count the run | 8 |
| outline does not mark the start | 8 |
| the sharp offset is from the wrong point | 8 |
| the tail ignores satin | 8 |
| satin does not count the run | 7 |
| satin does not mark the start | 7 |
| satin raises the outline flag | 7 |
| the reversal test is > | 6 |
| the sharp tests are ORed | 6 |
| the tail ignores stitch-place | 6 |
| the outline test uses the reversal bound | 5 |
| stitch-place does not keep the length | 4 |
| stitch-place keeps the span, not the length | 4 |
| the refusal answers one | 4 |
| the refusal's reason is one | 4 |
| stitch-place raises satin | 3 |
| the tail ignores the sharp flag | 3 |
| the lower ratio is inverted | 2 |
| the refusal keeps satin up | 2 |
| the refusal keeps stitch-place up | 2 |
| the high-turn test is > | 1 |
| the low-turn test is <= | 1 |
| the mark's index has its pair swapped | 1 |
| the outline test is <= | 1 |
| the ratio test is >= | 1 |
| the sharp offset test is <= | 1 |
| the sharp span test is dropped | 1 |
| the span difference is not made absolute | 1 |
| the span difference test is <= | 1 |
| the span index has its pair swapped | 1 |
| the steady span is not made absolute | 1 |
| the steady-span test is <= | 1 |
| the upper ratio is inverted | 1 |
| the span test is >= | **0** |

**Fifty-three of the fifty-four fail cases, and the fifty-fourth is
withdrawn as equivalent:**

- *the span test is >=* -- the two sides disagree only when this step's
  span equals the last one's, and `fp_cmp` answers "equal" only for
  identical bit patterns. Then the "above" branch divides the last span by
  this one and the "below" branch divides this one by the last -- the same
  division of the same two operands -- so which branch runs cannot change
  the quotient.

The first round left nine at zero, and eight of them wanted an input on a
bound or a pair of inputs that separated the two sides of a mutation --
spans that fail a ratio one way round and pass it the other, a ratio and a
difference exactly on their bounds, a flat step so the too-sharp offset is
exactly 3.0. One is worth writing down: the first attempt at the upper
turn edge used 2*pi less a quarter, which is exact on paper -- and the case
took the same path as a turn well past the edge, so in the module's
arithmetic it was not on it. The edge that was used instead is 2*pi with
nothing taken off, where there is nothing to round.

### The stitch-place arm

| | | |
| --- | --- | --- |
| `H'2259D6` | `step_place` | continue, convert, or break a place run |

The arm the hub takes when a place run is under way (`H'04E69C` set), and
the last of the four step arms to be rebuilt -- with it, `outline_step`,
`satin_step`, `step_classify` and this are all C. Like `step_classify` it
has almost no frame: one scratch float and the caller's answer word, saved
on entry and written `H'FFFF` on the break.

Three bands guard the front, all the same shape -- a value made absolute
and asked whether it is near the 0/2*pi wrap, outside a band E either side:

| value | band | on failure |
| --- | --- | --- |
| the placed length off the last (`H'04E720`) | `H'05EE06` | `decide` |
| the turn `H'04E700` | `H'05EDF6` | `decide` |
| the turn against a per-step angle | `H'05EE0E` if `H'04E6A8`, else 5 * `H'04E7DA` | counts a far step in `H'04E704` |

Past the bands, unless `H'04E6A8` marks a command step, the span at
`H'059EB6` is checked against the last (`H'04E6E2`): within `H'05EDFE` AND
within a factor of two keeps the run going with the answer word still zero.
Otherwise it drops to `decide`, which also catches a run that has already
gone too far (`H'04E704 >= 1` breaks at once). `decide` shifts the history,
measures the closing angle, and either ACCEPTS as an outline run when that
angle is within `H'05EE12` of pi and at least the double `0.001` off it,
raises the too-sharp flag `H'04E70A`, or breaks with reason one in
`H'04E6F6`.

Everything it calls -- `step_angle`, `step_length`, `offset_from_step`,
the double compare -- is C.

### Four transcription slips, and a seeder that hid two paths

`step_place` is close enough to `step_classify` in shape that I built it by
analogy, and the analogy is where the mistakes were:

- **the sharp arm's anchor.** `step_classify` measures its offset from
  `H'04E6BE`/`H'04E6CA`; `step_place` measures from `H'04EB06`/`H'050A46`.
  The comparison caught it on the first span that reached the arm.
- **the sharp arm's exit.** `step_classify` falls through to its tail after
  the sharp test; `step_place` BREAKS when it does not flag. Half the cases
  failed on the missing break.
- **the accept step_angle's far point.** It takes `H'04E6DA`/`H'04E6DE`,
  not the shifted `H'04E6C6`/`H'04E6BA` I copied from the accept block's own
  history shift.

None of these is subtle; all three were found in minutes because the
comparison points at the first byte that differs and `tool/write_diff.dart`
names the instruction that wrote it.

The fourth was in the CASES, not the code, and is the more instructive.
`step_place` reads `H'05EDF6` and `H'04E7DA`, and its seeder -- grown from
`step_classify`'s -- had NEITHER in its address map. Every case that passed
`edf6=` or `e7da=` had it silently dropped, so `H'05EDF6` stayed zero and
the second band always failed straight to `decide`: the far-counter
increment and the span factor test were never reached, and a probe said so.
Adding the two addresses to the map is all it took. **That is the fifth
time in this block a case looked right and measured nothing** -- and the
first where the cause was a missing seeder entry rather than a value that
happened to collapse a path.

### Forty-six negative controls, twelve undecided

Against the 1,343-case suite:

| mutant | cases failed |
| --- | --- |
| the placed length is not remembered | 50 |
| the break answers one, not H'FFFF | 46 |
| the break's reason is two | 46 |
| the closing angle is measured from the wrong start | 45 |
| the closing angle subtracts the other way | 45 |
| the closing angle's step is measured backwards | 45 |
| the closing angle's wrap is not corrected | 45 |
| the off-pi test is < | 45 |
| the step count is not carried | 45 |
| the step count keeps the whole count | 45 |
| the sharp offset is from the wrong anchor | 43 |
| the unflagged sharp keeps instead of breaking | 42 |
| the sharp tests are ORed | 41 |
| the off-pi test is not made absolute | 37 |
| the far counter increments when near the wrap | 25 |
| the below-last ratio is inverted | 14 |
| the placed length is not made absolute | 5 |
| the answer word is not cleared | 4 |
| the too-far gate is > | 4 |
| the command test is inverted | 3 |
| the far counter is not incremented | 3 |
| the second band uses EE06 | 3 |
| the accept does not count the run | 2 |
| the accept does not shift the middle count | 2 |
| the accept floor is a ceiling | 2 |
| the accept marks the wrong table | 2 |
| the accept plants nothing | 2 |
| the accept raises satin, not outline | 2 |
| the accept's turn index is the flag index | 2 |
| a command step does not skip the span test | 1 |
| the per-step angle is E7DA times ten | 1 |
| the too-far gate is unsigned | 1 |
| the above-last ratio bound is 0.25 | **0** |
| the above-last ratio is inverted | **0** |
| the above-last ratio test is > | **0** |
| the accept floor is not applied | **0** |
| the below-last ratio bound is 0.25 | **0** |
| the closing angle's wrap test is signed on the float | **0** |
| the first band's edge is E700's | **0** |
| the first band's index is swapped | **0** |
| the placed length subtracts the other way | **0** |
| the span comparison is >= | **0** |
| the span difference is not made absolute | **0** |
| the span difference test is < | **0** |

**Thirty-two of the forty-four fail cases.** Two are withdrawn as equivalent, both in the accept block:

- *the accept's closing step_angle x2/y2 are the shifted point* -- the two
  points it could measure from, `H'04E6DA`/`H'04E6DE` and
  `H'04E6BE`/`H'04E6CA`, are set equal three lines earlier (the accept
  block shifts `H'04E6DA` into `H'04E6BE`), so the mutant reads the same
  bytes.
- *the accept's length is measured forwards* -- `step_length` is the
  distance between two points, symmetric in them, so swapping start and end
  cannot change it.

The twelve undecided are the block's weakest new coverage, and they cluster
in one place: the span tests of block E, and the first band above them.
Every seed I could build reaches `decide` and breaks -- the `keep` exit,
where a step continues the run with the answer word left at zero, is what
those twelve would need to be told apart from a break, and I did not find a
seed that takes it through the `E6A8`-clear span path. A command step
(`E6A8` set) reaches `keep` directly and is measured; the span-and-ratio
`keep` is not, so the ratio and span-difference boundaries below it are
carried on trust in the byte-exact comparison rather than pinned by a
control.


### Plotting a design straight

| | | |
| --- | --- | --- |
| `H'22952A` | `step_plot` | walk the plan and aim at each point |

The routine both the hub and `plan_arm` reach for a colour block drawn
straight, with no smoothing at all: it walks the plan one step at a time
and aims the machine at each point. It is the last routine the hub reaches
at the step level that was still native, and it is small -- a single loop.

For each step 1..count it decodes the (block, pass) pair through
`plan_index`, reads the point from `H'04EAFA`/`H'050A3A`, STOPS the moment
the x coordinate reaches the 7000.0 "no point" marker, scales the pair by
the block's two axis factors, copies the step's span into `H'04E73A`,
measures the distance from the previous point, and walks to it with
`move_to_target`. `plan_index`, `step_length` and `move_to_target` are all
C, so the whole call tree runs on both sides of the comparison.

One thing is worth writing down: **the distance, and the previous point it
runs from, are DEAD.** `H'220A14` (`step_length`) is called each pass and
its answer goes to a frame slot nothing ever reads; `step_length` is a pure
function, so the call has no other effect. The two previous-point words
feed only that dead call. Reproduced faithfully -- the loop keeps the
previous point and measures the distance exactly as the original does --
but with the distance in a local the compiler may discard. FIVE of the
controls below turn only on that dead machinery and are withdrawn as
equivalent, which is itself the finding: this whole strand of the routine
computes nothing the machine uses.

The frame is small but has no uninitialised reads: the two previous-point
words start from `H'05ECEC`/`H'05ECF0`, and the SP-tracker confirmed the
offsets across the `step_length` and `move_to_target` pushes -- the
stack-pointer-shift trap that bit `plan_sweep` is not repeated here.

### Eighteen negative controls, five withdrawn

Against the 1,357-case suite:

| mutant | cases failed |
| --- | --- |
| the loop starts at zero | 54 |
| the stop test is inverted | 53 |
| the loop test is >= | 51 |
| the point index is swapped | 50 |
| the span is stored at the full index | 47 |
| the span store is indexed by the block | 46 |
| the target is aimed at the previous point | 46 |
| the span source is the x table | 45 |
| the target's x and y are swapped | 42 |
| the x scale is applied to the y table | 42 |
| the two axis scales are swapped | 5 |
| the y scale is dropped | 4 |
| the stop keeps walking, not returns | 2 |
| the stop test is <= | 2 |
| the stop test is on the y table | 2 |
| the command-arm flag is not cleared | 1 |
| the loop count is unsigned | 1 |
| the stop test is unsigned | 1 |

**All eighteen fail cases.** The five withdrawn as equivalent are the ones
that touch only the dead distance: measuring it from the current point
instead of the previous, swapping its two coordinates, swapping or dropping
the previous-point carry. None of them changes a byte the machine reads,
because `step_length`'s answer is never read -- so the walk this routine
performs, and the picture it draws, are exactly the same with or without
them.


## The straight-run segment fitter (`app_fit.c`)

| | | |
| --- | --- | --- |
| `H'22180A` | `curve_fit` | fit a smoothed segment across a run of the plan |

The largest routine under the screen block -- 1,023 instructions, a
212-byte frame -- and the main thing `plan_sweep` still drove natively.
`plan_sweep` hands it a run of the plan and it walks that run, fitting a
smoothed segment through an iterative refinement, leaning on six routines
that were still the original's at the time: `H'226C12` (the fitter
proper, ~306 instructions), `H'228248`, `H'22703E`, `H'22EA74`, `H'22A3E6`
and `H'220C3A`, each reached through a bespoke `fit_*` thunk in
`app_native.h` -- all six C since, with everything beneath them; see "The
fitter's subtree, sixteen routines".
The float ops, `step_angle`, `offset_from_line`, `plan_index` and
`plan_step` it also calls are C.

### Transliterated over a byte frame, not re-interpreted

The reconstruction is deliberately literal. The original threads several
five-entry tables through one region of its frame, interleaving them at
eight-byte stride with different bases, in a way that resists a clean
"this array means X" reading. Rather than guess the semantics, `curve_fit`
models the whole 212-byte frame as a byte buffer and translates every
`@(disp,ER7)` access by the offset the SP-tracker computed for it, so the
indexing is reproduced exactly. That is sound because the frame is inside
the window the comparison excludes: what is checked is the globals the
routine writes and the words it leaves at its three out-parameters. The
six callees' argument layouts -- each an eight- or nine-slot mix of
longwords and words -- were extracted push-by-push from the call sites and
are recorded next to their thunks; the full dossier is in
`../H22180A_reconstruction_notes.md`.

It is verified the way everything else here is: byte-for-byte against the
original. Beyond its own thirteen direct cases, the substitution is
exercised by the whole `plan_sweep` / `plan_arm` / `plan_blocks` suite --
190 cases that drive it with real runs -- and neutering its refinement
core fails sixteen of them, so the interior is genuinely reached. The whole
tree is 3,481 passing, 0 failing.

### Thirty-seven negative controls, sixteen undecided

| mutant | cases failed |
| --- | --- |
| the emit gate is inverted | 39 |
| the flag guard is > | 39 |
| the R2==2 arm is R2==1 | 36 |
| the fitter ring index is zero | 18 |
| plan_step's pass and block are swapped | 16 |
| the offset max test is > | 16 |
| the pass loop runs three | 16 |
| the plan_step flag test is > | 16 |
| the restart gate is inverted | 16 |
| step_angle's x2/y2 are swapped | 11 |
| the advance point index is swapped | 11 |
| the copy-back into the ring uses the wrong table | 11 |
| the fitter's two tables are swapped | 11 |
| the max test against f+2A is <= | 11 |
| the pass cursor words are swapped | 11 |
| the prev point is not advanced | 11 |
| the prev point is not saved | 11 |
| the run-length guard answers one | 10 |
| the f+2A sign gate is >= | 5 |
| the run-length guard is >= | 5 |
| the seed slot source drops the ring | 3 |
| the 22EA74 gate uses > not < | **0** |
| the EDF2 test is >= | **0** |
| the advance NOWHERE test is >= | **0** |
| the commit slot 02 comes from the wrong place | **0** |
| the first offset uses the second point | **0** |
| the init loop runs four | **0** |
| the interpolation is inverted | **0** |
| the interpolation numerator uses the wrong span | **0** |
| the max-pick is a min-pick | **0** |
| the mode gate is inverted | **0** |
| the refine loop-back bound is 0.5 | **0** |
| the refine loop-back drops the f+46 check | **0** |
| the ring wrap tests four | **0** |
| the spare word is not cleared | **0** |
| the two axis scales are swapped in advance | **0** |
| the two offsets write the same slot | **0** |

**Twenty-one of the thirty-seven fail cases** -- the weakest coverage in
the block, and the reasons are structural rather than a matter of missing a
boundary:

- **the `mode` arm had no C caller** -- until `group_commit` (`H'21E7EA`,
  below) was rebuilt. All four `plan_sweep` call sites pass the mode word as
  zero, so when this section was written the `mode != 0` path -- and the
  running mean it keeps in `H'05EEC4` -- was unreachable from the tree, and
  *the mode gate is inverted* sat undecided in it. `group_commit` is the one
  caller that passes `mode == 1`, and reaching that arm immediately caught a
  real bug in it: the running-mean sum was being overwritten with its own
  quotient, so `H'05EEC4` drifted from the second iteration on. That is
  fixed, and two controls in the arm now fail cases (see `group_commit`).
  The rest of the mode arm's undecided controls were not re-measured.
- **the refinement writes only local frame slots.** The offset measures,
  the interpolation, the ring blend and the max-picks all land in the
  excluded frame; their only escape to comparable memory is through
  `H'220C3A` (the emit) and `H'22A3E6`, both native. A control that changes
  the refined value is invisible unless the geometry makes those two callees
  emit something different, and the runs the plan suite produces do not turn
  sharply enough to move them. Reaching those arms from a cold seed needs
  `H'226C12` to return a live flag, which needs its own ~306-instruction
  input surface set up -- the direct cases all take its early exit.

These are honest gaps in the CONTROLS, not doubts about the code: the
routine reproduces the original byte-for-byte on every one of the 3,481
cases, including the sixteen that reach its interior.


## The narrow arm's curl classifier (`app_curl.c`)

| | | |
| --- | --- | --- |
| `H'22C32C` | `narrow_fit` | classify a narrow run's curvature and place its steps |

The second routine the hub's fourth arm drove natively, and the biggest
single routine that was left under the screen block once `H'22180A` became
`curve_fit` -- ~900 instructions to its first `RTS`, a 0x3A-byte frame.
`plan_sweep`'s narrow arm hands it two ratios, a run length and a handful of
out-parameters; it walks the plan cursor `H'05BE04` over the ratio table
`H'059EB6` and the point tables `H'04EAFA` / `H'050A3A`, fills the scale
table `H'058F1A` and the flag table `H'05874C`, sets the curl-direction
flags `H'059EBE` / `H'059EC0`, and returns a reason word (3/2/1/`FFFF`) and a
step index through its two out-pointers. Its one remaining native callee is
`H'22E4AE` (the run hand-off, ~222 instructions), reached through the
`fit_22E4AE` thunk in `app_native.h`; `step_length`, `step_angle` and the
float ops are C.

### A literal goto-translation

Like `curve_fit` it models the frame as a byte buffer, but the risk here was
different: the routine is a dense thicket of `fp_cmp` branches, and the first
draft got several of them backwards -- `fp_cmp(a, b)` with the operands
swapped reads as the opposite inequality. So the body is written as a literal
goto-translation of the disassembly, one C statement per instruction group,
with every comparison kept in the operand order the `JSR` saw and the branch
condition transcribed as written (`BGE` after `fp_cmp(x, y)` becomes
`if (fp_cmp(x, y) >= 0) goto ...`). The labels are the original's addresses.
The frame's two caller-argument words above it (the run length at `f+5A`, the
saved `&w10` at `f+3A`) live outside the buffer as ordinary locals, since
they are parameters, not frame.

### Verified past a real coverage trap

The substitution passes the whole tree byte-for-byte -- 1,422 cases, 0
failing -- but the `plan_sweep` suite alone is **not** enough to trust it.
Those cases reach `narrow_fit` with the cursor-indexed ratio and point
tables cleared, so the first-pass divergence scan never fires and the entire
classifier -- the second pass, the accept logic, the averaging and the
back-scan -- is skipped; only the curl-direction flag at the tail is
exercised. Eight of the nine controls below survive the plan suite untouched.

The routine is therefore given twenty direct cases plus fourteen more built
specifically to drive the paths the plan suite cannot reach: ratio profiles
that **dip** on one rail (the shape the scan actually looks for -- a value
below 0.95x the running one and below the block after it), both rails
dipping at a shared block (the role swap), the `e1` rail pinned to one point
so the anchor distance stays zero (reason 2), a gently-declining rail against
a sharp dip on the other (the role swap reached with `e1 == 1`), and a run
started far enough in that the reason-2 write clears its minimum-run guard.
With those, **every one of the nine controls fails at least two cases** --
including the swap, reason 2 and reason 3, the three hardest paths, each
caught by exactly the case built for it. Unlike `curve_fit`, there is no
surviving control here: the classification is genuinely reached.

| mutant | cases failed |
| --- | --- |
| the curl-direction flag is inverted | 45 |
| reason 1 (ran off end) suppressed | 35 |
| the angle-band lower test is flipped | 27 |
| the accepted-ratio average uses 1.0 not 2.0 | 22 |
| the FFFF bail is turned into reason 1 | 14 |
| the reason-2 minimum-run guard is disabled | 4 |
| reason 3 (behind-divergence) suppressed | 2 |
| reason 2 (anchor shrank) suppressed | 2 |
| the ratio-role swap is neutered | 2 |

The `H'22E4AE` hand-off is still native and runs the same bytes on both
sides; its argument layout -- `ER6 = *w10`, then `&f+38`, `*count`, `E1` and
the step count stacked deepest-first -- was read push-by-push from the call
site at `H'22CFE8` and is recorded next to its thunk.


## The design-list group committer (`app_group.c`)

| | | |
| --- | --- | --- |
| `H'21E7EA` | `group_commit` | commit one group of designs to the plan |

The last of the two big routines the hub's fourth arm drove natively -- ~423
instructions, a 0x24-byte frame. `plan_blocks` groups neighbouring designs
that are both short and close and hands each group here. It walks the
design-index cursor `H'05BE08` over the design table at `H'05DD44` (three
words a record, indexed by `4*index`), decides where the group's join goes
-- two consecutive long designs (state `H'05ED24 == 1`), a curvature turn,
or the far end -- accumulates a join ratio into `H'05ED08` / `H'05ED0C`, and
hands the whole run to `curve_fit` twice, once in each mode. `plan_index`,
`step_angle`, `curve_fit` and the float ops are C, and its two emit leaves
`H'2278B4` (`join_offsets`) and `H'227FA2` (`rail_emit`) are `app_join.c`
(below) -- so nothing it reaches is native any more. It is a literal
goto-translation over a byte frame, like its neighbours.

### It is what finally exercised curve_fit's `mode` arm

`curve_fit`'s `mode != 0` running-mean arm had no C caller and sat untested;
`group_commit` calls it with `mode == 1`, and the very first tree run put a
divergence at `H'05EEC4`. The bug was in `curve_fit`, not here: it stored the
running sum and then **overwrote it with the sum-over-count quotient**, so
every iteration after the first accumulated onto the wrong value. Reading the
original one more time settled it -- the sum is written once and the quotient
only goes to `H'05EEC4`. This is the whole point of rebuilding the callers of
a routine whose arms the direct cases could not reach.

### Verified past the same coverage trap

1,448 tree cases pass, 0 failing. As with `narrow_fit`, the `plan_blocks`
suite is not enough on its own: it only ever reaches `group_commit` with the
state word `H'05ED24` at 0, so the two-consecutive-long-designs arm and the
argmax tie-break never fire. So the routine gets thirty-four direct cases
that seed a hand-built design table and vary that state -- including a design
whose second rail is exactly two (which separates the `>= 2` boundary from a
`>= 3` one) and a pair of tied maxima whose boundaries map, through
`plan_index`, to point-table slots seeded with opposite curvature (so the
argmax's first-vs-last choice flips the join and shows).

| mutant | cases failed |
| --- | --- |
| ED62 is not set | 59 |
| the first curve_fit runs mode 0 | 34 |
| the join-ratio swap test is flipped | 27 |
| the ED24 == 1 path gate is inverted | 17 |
| EEC4 divides the running t not the stored sum (curve_fit) | 12 |
| the emit-skip condition is ORed | 11 |
| the two-long-designs test wants 3 | 2 |
| the running sum drops the prior (curve_fit) | 2 |
| the argmax test keeps ties | 1 |

The one control withdrawn as **equivalent** is *the turn state is 2 not 3*:
`H'05ED24` is set to 2 or 3, but nothing between there and the unconditional
`H'05ED24 = 0` at the routine's end reads it -- not the emit, not `curve_fit`
(which never touches `H'05ED24`) -- so the intermediate value is a dead write
and the two are indistinguishable.


## The two emit leaves (`app_join.c`)

| | | |
| --- | --- | --- |
| `H'2278B4` | `join_offsets` | measure each rail's bow and store the two join ratios |
| `H'227FA2` | `rail_emit` | store one point's forward-minus-backward spacing |

`group_commit`'s two emit leaves, and the last two routines its arm drove
natively -- so with them **the hub's fourth arm reaches nothing native at
all.** Both walk the plan cursor out from a rail point with `cursor_advance`,
measure with `step_length`, and flush their result to zero when it comes out
under a tiny epsilon -- the one place either widens to double, through
`d_from_float` and the `H'2010AC` compare, exactly as the originals do.
Everything they call -- `cursor_advance`, `offset_from_step`, `step_length`,
`fp_sqrt`, `d_from_float` and the float ops -- is C.

### `join_offsets` (`H'2278B4`)

The larger of the two, and the largest routine that was still native under
the screen block -- ~465 instructions, a 0x28-byte frame. It is handed a run
(its length in `ER6`) and the two rails' end `(pass, block)` pairs, and it
measures how far each rail bows from the straight chord across the run: it
walks the plan cursor out from each end, takes a perpendicular offset with
`offset_from_step` and a chord with `step_length`, and combines them
(`sqrt(chord^2 - offset^2)`) into an along-track distance. The two results
become the join ratios in `*ED08` (the `DD46` rail) and `*ED0C` (the `DD48`
rail), each flushed to zero under the epsilon.

### Its outputs are overwritten by its caller, so it needs direct cases

`group_commit` reaches it, but then its own tail replaces `*ED08` / `*ED0C`
with `0.25` / `0.75` of a base before they are compared, so from the block
suite only rail 1's ratio (through the swap) is ever exercised -- never
rail 2, never the failure flag, never the flush. So `join_offsets` gets
fifteen direct cases that put the two ratio pointers and the flag in scratch
where all three are compared, and drive the paths the caller cannot: a
straight run whose offsets flush to zero, bowed rails of each sign, and --
leaning on `cursor_advance` failing when a rail's block index walks down to
zero -- three runs that raise the failure flag. Every one of the six
controls fails at least one case.

| mutant | cases failed |
| --- | --- |
| the rail-1 offset drops the along term | 20 |
| the flush-to-zero test is inverted | 11 |
| the rail-2 offset drops the along term | 7 |
| the failure flag is not raised | 4 |
| the span threshold loses its 0.9 | 2 |
| the flush epsilon is zeroed | 1 |

One ABI note worth keeping: two of its stacked arguments are word-sized in
the original, but the rebuilt C takes them as longwords, because the
compiler pads a stacked `u16` to a full slot -- passing them as `u16` put the
pointer arguments an offset out and the first run wrote to address zero.

### `rail_emit` (`H'227FA2`)

The small one -- ~155 instructions, a 0x16-byte frame -- and the last native
leaf under the whole fourth arm. For one rail point it leaves in `*acc` how
much further the run reaches on one side than the other: it takes the
neighbours `n` steps back and `n` steps forward with `cursor_advance`
(skipping the backward step at pass 1 or block 1, so the point stands as its
own neighbour there), measures the two chords with `step_length`, and stores
forward minus backward, flushed to zero under the same epsilon. It shares
`join_offsets`' file and its `flush_tiny` helper.

Its `*acc` is overwritten by `group_commit`'s tail the same way, so it too
gets direct cases -- thirteen, with the accumulator and flag in scratch:
bowed points of each sign, several step counts, the pass-1 / block-1 skip,
an asymmetric point, and one whose two neighbour distances differ by only
~0.0003 so the difference is flushed to a clean zero rather than left as a
tiny non-zero float. All four controls fail cases.

| mutant | cases failed |
| --- | --- |
| the offset difference is reversed | 25 |
| the backward-skip guard uses OR | 22 |
| the backward step is not negated | 10 |
| the offset is not flushed to zero | 1 |


## The pass-mode decider (`app_pass.c`)

| | | |
| --- | --- | --- |
| `H'2237BC` | `pass_mode` | settle a pass's mode from the run state |

`frame_hub` calls this once per pass to settle its mode. From the run state
in the `H'04E6xx` block -- the pass flag `H'04E6A2`, the two-pass counts
`H'04E6D2/D4/D6/D8`, the edge flags `H'04E70A/70E` and `H'04E6A8/A0/9C/9E` --
it works out the mode word `H'04E6F6`, clamps it under the pass length
`H'04E6D8`, and writes `H'04E6D8 - H'04E6F6` through the caller's frame
pointer. It then winds the plan cursor back over the run with
`step_cursor_read` until the per-step flags at `H'04E690` clear, and stores
two plan points. `fp_cmp`, `plan_index` and `step_cursor_read` are C;
nothing here is native. With it, `frame_hub` reaches nothing native at all.

### The mode calculation only shows under direct cases

The frame suite reaches `pass_mode` -- the point stores and the `r3` gate
fail cases from there -- but it always arrives with a run state that leaves
`H'04E6F6` at 0, so the mode word comes out as the pass length either way
and the whole calculation (the even/odd base, the edge-flag arms, the
pass-length clamp) is invisible. So the routine gets seventeen direct cases
that hand-seed the `H'04E6xx` state, with the mode-out word in scratch where
it is compared: even and odd counts, the two `H'04E6A2 == 0` exits, each
`H'04E70E` edge, the `H'04E6D6` and `H'04E69C/9E` arms, and a length that
overruns the clamp. Every one of the six controls fails cases.

| mutant | cases failed |
| --- | --- |
| the r3 gate is inverted | 52 |
| the first point stores Y as X | 48 |
| the mode word is written raw | 15 |
| the even branch uses the odd base | 5 |
| the pass-length clamp is dropped | 2 |
| the E70E > 1 edge test is > 0 | 1 |


## The sine and cosine (`app_trig.c`)

| | | |
| --- | --- | --- |
| `H'22F258` | `fp_sin` | sine |
| `H'22F8E0` | `fp_cos` | cosine |
| `H'22FB94` | `trig_core` | the shared reduce-and-evaluate core |

The frame transform's sine and cosine, and the last routine of any size that
was native under the screen block -- the core is ~256 instructions. `fp_sin`
and `fp_cos` are thin wrappers: sine passes the angle through with its sign,
cosine passes `|angle|`, and each hands the core a flag (0 or 1) that becomes
the starting quadrant. The core reduces the angle to a fraction of a quarter
turn -- `x * 2/pi`, split into an integer quadrant count and a fraction --
folds the quadrant into the fraction's reflection and sign, and evaluates a
five-term odd polynomial. Everything but the polynomial's final narrowing
runs in **double precision** through the `app_double.c` helpers (`d_from_float`,
`d_mul`, `d_add_copy`, `d_to_float`, the `H'2010AC` compare), exactly as the
original does. Nothing it reaches is native.

The reduction has two arms: for `|x|*2/pi <= 65535` the quadrant count fits a
single float; above that a Cody-Waite split holds the precision. The
machine's headings never reach the second arm, but it is reconstructed too.
Being a pure function of the angle, the core is written as ordinary C over
local doubles rather than a byte-frame transliteration -- what the original
fixes is the ORDER of the double operations, and that is preserved call for
call.

### Verified over the angle line, both arms

`frame_transform_load` calls sine and cosine, but only at the one heading
`H'05EE92` holds, so the reduction and the quadrants are exercised by
seventy-six direct cases instead -- thirty-eight angles each, from zero out
past `1e10`, covering all four quadrants, both signs, and a dozen values
above `102943` that take the Cody-Waite arm. All compare the returned float
against the original. Every one of the six controls fails cases.

| mutant | cases failed |
| --- | --- |
| the pi/2 coefficient is dropped | 98 |
| the high-quadrant negate is inverted | 98 |
| the reduction uses 0.25 not 2/pi | 70 |
| cosine does not set its quadrant flag | 69 |
| the odd-quadrant reflect is dropped | 68 |
| the negative-angle quadrant fold is dropped | 6 |

(One ABI note: the rebuilt C returns in ER0, the module in ER6 -- the direct
cases name `er0` on the rebuilt side and `er6` on the original's, the way
every other reconstructed function is compared.)


## The path smoother (`app_smooth.c`)

`H'224398`, at 1,423 instructions the largest single routine in the module,
and the first thing the hub does in every colour block. It looks ahead along
the plan, compares each step's direction and length against its neighbours'
in DOUBLE precision, and decides whether a corner is gentle enough to run
through, tight enough to round off, or so tight the plan has to be cut and
restarted there. Its answer is the hub's own three-word block -- `H'FFFF` in
the first word means "cut here" -- plus the pass flags at `H'04E6A4`,
`H'04E7B8` and `H'04E6F6`.

    frame       118 bytes, thirty-seven live slots
    argument    ER6 = the cursor the hub started the pass on
                +4  = the hub's three-word block
    stack       the saved ER6 is @(H'76) and the stacked argument @(H'96);
                the epilogue pops six registers and absorbs the seventh in
                its +H'7A, which is why those two do not line up

The frame is addressed through one array rather than as thirty-seven locals,
because `H'2281F6` and the two geometry arms are handed POINTERS into it: the
layout has to be the original's, not the compiler's.

### One index, four pairs of offsets

`H'2281F6` turns a plan index into the (block, pass) pair everything is
addressed by -- pass is `n mod 2`, or 2 when that comes out zero, and block
is `(n+1)/2` -- and it writes the two halves through SEPARATE pointers, which
need not be adjacent. The main call writes `@(H'04)` and `@(H'06)`; the two
look-ahead calls write `@(H'4C)`/`@(H'50)` and `@(H'4A)`/`@(H'4E)`. So the
familiar `(block << 3) + (pass << 2)` appears against four different pairs,
and `ix_at` takes the two addresses rather than one.

### `H'2010AC` answers only in the CCR

`app_double.c` does not rebuild it for that reason -- a C function's epilogue
overwrites the flags -- so a C caller has to capture the branch inside the
same asm block that makes the call. `nat_dcmp_ge` and `nat_dcmp_le` do that.
ER6 carries the left operand in AND the answer out, because with ER0, ER5 and
ER6 spoken for and ER1-ER4 clobbered there is no register left over for a
separate output; GCC says so plainly if you try.

The eleven comparisons are all the same shape -- widen `|x|` to a double,
compare against a constant, branch -- against 1.0, 0.05 and 0.001.

### The tables are not static, which is what the cases got wrong twice

The first version of these cases seeded `H'04EAFA`, `H'050A3A`, `H'059EB6`
and `H'05297A` with a hand-built plan and expected the look-ahead to walk
it. It does not: **`H'2276EE` moves `H'05BE02` and `H'05BE04` on after every
step, and the smoother writes the step it has just read into the tables at
the new index**, so what the look-ahead reads back is the PATH, not what was
seeded. Steering it means steering the path. A carefully built table that
made the corner arithmetic come out exactly right changed nothing at all.

### What the cases reach, and what they do not

Probes planted at each label say exactly where the 253 cases get to:

| | |
| --- | --- |
| `look_ahead_init` | 24 cases |
| `look_ahead` | 24 |
| `carry_on` | reached |
| `corner_found` | 2 |
| `measure_corner` | **none** |
| `walk_out` | **none** |
| `finish_corner` | **none** |
| `step_on` | **none** |

The last four are the corner measurement and everything after it, and they
are not reached. Two separate gates stand in the way, and both are decided
by routines that are still the original's:

- **`H'223B32` clears `H'04E6A4` on the way in.** A case can seed it, and the
  probe fires at the top of the routine, but by the time the answer word is
  written it is zero again -- so `finish_corner`, whose only entry is
  `H'04E6A4` being set, can only be reached by the smoother setting it
  ITSELF at the end of a successful corner measurement. That routine is
  rebuilt now (`block_reset`, `app_geom.c`) and the clearing is there in
  plain C, which settles WHY but not the reachability.
- **`corner_found`'s last gate is a length comparison** against `H'05EE66`,
  and the lengths come from `H'220A14`. Getting through it needs two
  consecutive steps of near-equal length at exactly the point the look-ahead
  has climbed to E1 = 5, and the same constant has to be SMALL earlier for
  E1 to climb at all. Five hand-built paths -- straight, cornered, zig-zag,
  and two with spacing that varies and then settles -- got as far as the
  sign test and no further.

So the reconstruction of the corner measurement, the walk-out and the cut is
**written from the disassembly and not exercised**. That is stated here
rather than buried: the forty negative controls below cover the two thirds
of the routine the cases do reach, and say nothing about the third they do
not.

### Forty negative controls, and sixteen of them decide nothing

| mutant | cases failed |
| --- | --- |
| the cursor is not saved on the way in | 135 |
| give_up does not put the cursor back | 133 |
| the block index's colour stride is four, not eight | 124 |
| the block index drops the pass | 124 |
| the block counter is not advanced | 56 |
| the step's two coordinates swapped | 56 |
| the geometry limit test is <= | 55 |
| the point is not carried on | 55 |
| the first look-ahead point is not kept | 54 |
| the length tolerance is tested the other way | 43 |
| six steps becomes five | 32 |
| the x tolerance uses the y table | 30 |
| the restart flag is set at three, not four | 29 |
| carry_on keeps the wrong pair | 29 |
| the entry test is < not <= | 24 |
| the held commands are not copied | 11 |
| the restart does not reload the accumulators | 4 |
| a step with commands is taken anyway | 3 |
| the restart counter stops at four | 3 |
| the stop command is H'62, not H'63 | 2 |
| the two drawing scales swapped | 1 |
| the drawing coordinates are multiplied | 1 |
| the plan-length test is > | 1 |
| the tolerances are not made absolute | 1 |
| the nowhere-to-draw bound is unsigned | **0** |
| the entry test is not signed | **0** |
| the mid-corner entry test is dropped | **0** |
| the block bound is a hundred | **0** |
| the answer word is not cleared | **0** |
| twelve steps becomes thirteen | **0** |
| the four accumulators are not cleared | **0** |
| the accumulators are seeded the other way round | **0** |
| the look-ahead bound is < | **0** |
| the look-ahead's two pairs swapped | **0** |
| the thousandth test is an OR, not an AND | **0** |
| the direction comes from the wrong table | **0** |
| the wrap subtracts where it adds | **0** |
| the wrap's bound is 3.14, not 4.71 | **0** |
| carry_on does not remember the length | **0** |
| give_up leaves the mid-corner flag set | **0** |

Twenty-four fail cases -- the prologue, the entry tests, the step handling,
the geometry hand-off, the look-ahead's own arithmetic and the give-up path
are all pinned. The sixteen at zero are the price of the two gates above:
either they sit past `corner_found` and nothing reaches them, or they turn
on a value one of the seven native routines produces. `H'223B32` clears
`H'04E6A4`; `H'220A14` and `H'21E404` decide every length and angle;
`H'2276EE` moves the block index and with it every table entry.

That is not a comfortable result and it is not dressed up as one. The
routine is complete and the two thirds of it the cases reach are checked as
hard as anything else in this tree. The other third is a transcription of
the disassembly that nothing has yet contradicted.

## The smoothed-corner emitter (`app_curve.c`)

`H'229790`, the leaf the smoother calls when it decides to CUT the plan at a
corner. It was the last routine of any size still native under the whole
screen block. path_smooth loads a cubic's four control points into the eight
globals at `H'04E78C`..`H'04E7A8` -- `P0`..`P3`, each an `(x,y)` float pair,
the x's at `H'04E78C`/`90`/`94`/`98` and the y's at `H'04E79C`/`A0`/`A4`/`A8`
-- and hands over. Everything it calls is C already: `step_length`,
`step_angle`, `move_to_target`, the float and double leaves and `fp_sin` /
`fp_cos`; only the double COMPARE `H'2010AC` stays native, reached through
`nat_dcmp_ge` exactly as everywhere else. So the reconstruction needed no new
thunk at all.

What it does, in order:

- **scales** the four x's by `H'05EEB4` and the four y's by `H'05EEB8`;
- unless `H'05EE9A` is zero, **bows the polygon out** (the 22998C loop): for
  the four points in turn it pushes each x away from the opposite endpoint's
  x by a distance-scaled amount, and each y likewise, the direction taken
  from the sign of the difference -- computed the original's way, by widening
  the float difference to a double and comparing it against a zero double
  through `H'2010AC`;
- **measures the control polygon** -- two chord lengths, the turn at `P1`
  graded against quarter, half and three-quarter turns of `H'04E7CA`, and
  from them a per-step advance and a step count;
- **walks the curve** in that many steps, and at each step hands four points
  to `move_to_target`: the centreline, one rail, the centreline again, the
  other rail -- a satin rail;
- **closes** on the polygon's own corners: `P1` always, `P2` and `P1` again
  while the short-segment flag is still set, `P3` unless `H'04E7B8` says
  otherwise.

The `0x8C`-byte frame is a byte buffer, and offsets are the ones the SP
annotator resolved rather than the raw displacements -- the reads and writes
that happen while a scratch double sits on the stack land where the
original's did. One store is faithfully dead: the `*0.8` into `L(0x04)` at
`229B52` is overwritten unconditionally at `229B66`, reproduced because the
original computes it.

### Verified where the loop coordinates reach memory

path_smooth reaches this at ONE geometry, so it is driven directly by sixteen
cases over straight, gently curved, cornered and sharply turned polygons,
with and without the perturbation, with and without the final `P3`. The
per-step coordinates the loop computes only reach comparable memory when the
motor actually WALKS -- `move_to_target` throws away a point outside its
`+-3400` range -- so every point is kept in range, and each case leaves 200
to 1,800 bytes of motor state that the two sides must match to the byte.

| mutant | cases failed |
| --- | --- |
| the far rail uses the P2-P0 cosine not the P2-P3 | 16 |
| the step count takes the smaller chord | 16 |
| the short-segment tail emits are gated the wrong way | 16 |
| the final P3 corner test is inverted | 16 |
| the P1-P2 chord never clears the short-segment flag | 15 |
| the centreline x offset adds Y2 not X2 | 14 |
| the step count drops the 0.8 bias | 11 |
| the half-turn band test is not negated | 7 |
| the perturbation direction is reversed | 4 |
| the perturbation loop stops one point short | 4 |
| the x perturbation uses the P0-P1 chord not the P0-P2 | 3 |
| the x's are scaled by the y factor | 1 |

All twelve fail cases. The last cost a second look: it survived until a case
gave `P0` a non-zero x, because `fp_multiply(0, k)` is zero whichever scale
`k` the mutation picks -- the earlier `P0 = (0,0)` could not tell the two
scale factors apart.

## The design's transformed extent (`app_extent.c`)

`H'20398C`, the largest routine in the module, is reached from
`main_dispatch`: it scales the design record, rotates the four corners of the
design box, works out where the box sits in the hoop, and starts the motion
that sews it. It is being taken apart from the bottom up -- its four helper
subroutines first, then the routine itself.

### The extent edges (`H'207B3E`, `H'207BAC`)

`outer_max` and `outer_min` are the far and near edge of four floats -- the
four rotated corner coordinates on one axis -- pushed out by ten units of
margin. `outer_max` keeps the larger at each of three comparisons and adds
`10.0`; `outer_min` keeps the smaller and subtracts it.

The module hands them the four values its own way: the first in `ER6`, the
other three stacked, the one nearest the return address read as `@(H'0C,ER7)`
once the two-slot prologue is down. The rebuild takes four ordinary
arguments, so the comparison marshals each side its own way -- `ER6` plus
three stacked slots for the original, `ER0`/`ER1`/`ER2` plus one for the
rebuild -- and compares the returned float. Fourteen vectors put the edge at
each of the four positions, tie it, cross zero and mix the signs; all six
controls fail cases.

### Locking a pair to the smaller side (`H'205388`)

`pair_min_mag` sets both of a pair of floats to the smaller of their two
magnitudes, each keeping its own sign -- what squares the design's box to
whichever side is shorter. The sign is taken the original's way, from a
signed compare of the bit pattern, so a negative zero reads as negative; the
magnitude is the pattern with its top bit cleared. The module passes the
addresses as `ER6` and one stacked slot, the rebuild as two pointer
arguments; twelve vectors seed the pair in scratch RAM and compare the two
words written back. Five controls, all caught.

### Does the box clear the edge? (`H'208BDE` / `H'208F9A`)

`fits_x` and `fits_y` ask whether the design's rotated box, at the position
it holds and a rotation the `mode` argument tweaks, still sits inside the
region on one axis -- 1 while it clears, 0 when a corner would cross. The
shared `axis_fits_body` does the geometry (the box's half-diagonal and corner
angle, the rotation to radians, two cos projections that must BOTH clear
`edge - |pos|*10 - 22`); the two wrappers hold only their own edge
short-circuits, whose state bands differ (`fits_y`'s below-zero set is the
scattered `{1, 2, 8}`).

Thirty-two cases put the box inside and across the edge on each axis, in both
modes, mirrored, and on the short-circuits; the boundary cases are placed so
the fit turns on the projection -- rotation field 66 swings branch 1 onto the
binding edge, which is what makes the first-projection and mode-1-offset
controls fail. Ten controls, all caught.

### Nudging the design towards fitting (`H'203380`)

`hoop_nudge` is `H'203380`, the sibling positioner and another of
`main_dispatch`'s arms. Where hoop_place computes the box extent and clamps,
this steps one unit at a time: ten directional cases each move the position
(`H'020028` / `H'02002A`) and the motor-display registers a unit -- ten on
the display -- but only after `fits_x` / `fits_y` confirm the move stays
inside the region and `travel_room` confirms the motor has room; a blocked
move raises `H'FFFED4` bit 8 instead. `H'FFFEEA` sequences it, and the
stepping phase re-runs the positioning rather than a second machine. The
head's width and height go to frame slots nothing reads, so that dead
computation is left out.

Twenty-one cases drive every direction, the block and no-room refusals, the
motion hand-off, the re-run and finish -- a small design in a roomy region so
the nudges move; twelve controls, all caught, one after the motor was placed
so the down step's display update runs. It is the last of the cluster: with
it, `H'203380`, its three helpers and hoop_place's are all C.

### Is there travel room this way? (`H'2082DE`)

`travel_room` is the check the design positioner makes before a nudge: is the
motor still short of the region bound it heads for? `mode` picks the axis
(the `H'FFFD54` / `H'FFFD56` registers), `which` the direction, and it
answers 1 while there is room. The bounds are the four the positioner clamps
against. Thirteen cases put the motor above, below and exactly on each bound
on both axes and pass invalid modes; six controls, all caught. It is the
first of `H'203380`'s helpers, `main_dispatch`'s next arm.

### Does the box fit? (`H'208388`)

`extent_fits` is the gate `H'20398C` passes before it starts a sew. It
rebuilds the design's box the way the routine proper does -- scale the
record's fields, turn the rotation field into radians through the double
helpers, put the four corners at plus-or-minus the corner angle and the half
diagonal about the centre -- and asks whether all four land inside the
region `[0, H'0203E8] x [0, H'0203EA]`. It answers 1 when they do and 0 the
moment one does not.

Eighteen cases seed the record, the two design dimensions the `H'0201DC`
index reaches, and the region, over straight, rotated, mirrored, scaled and
off-centre designs that both fit and overflow -- two of them placed on the
deciding edge so that which field scales x, and corner A's lower-x bound,
change the answer. Eight controls fail cases.

**The mirror flag is invisible to this routine.** Mirroring reflects the box
about its own centre, which is a rectangle mapped to the same four corners
relabelled, so the fit test over all four gives the identical answer. A
mutant that mirrors on the wrong flag therefore changes nothing the routine
returns; it is left out rather than counted as a miss. `H'20398C` proper,
which lays the mirrored corners down as coordinates, will pin it.

### Laying the design out and starting the sew (`H'20398C`)

`hoop_place` is the module's largest routine and one of `main_dispatch`'s
arms. Two counters drive it: `H'FFFEEA` sequences the operation -- 0
positions the design, 1 starts the motion, 2 steps it -- and `H'0203D7`
selects the case. It gates on `extent_fits`, rebuilds the same rotated box
(the transform is now the shared `rotate_box`, so it is written once and both
routines call it), works out where the box sits in the region, writes the
result to the motor-position registers `H'FFFD50`..`H'FFFD56` and the
`H'020028` / `H'02002A` position tables, and hands off to `motion_reset`,
`motion_start` and `link_session_reset`. Everything it reaches is C, so it
needed no thunks.

Its two computed jumps -- a ten-way on the positioning state and an eight-way
in the stepping tail -- become switches; each of the eighteen cases finds a
box edge with the helpers above, thresholds the shift at ten units, and
accumulates it into the display registers and the position tables, some with
diagonal carry loops that clamp against the region bounds. Twenty-seven cases
drive every phase, every state and the entry and motion gates over a small
design that fits a large, rectangular region so the shifts clear the
threshold and the case bodies run; sixteen controls, all caught -- three of
them only after the region was made non-square, the travel asymmetric, and
one case seeded near a bound so its carry loop fires.

**The reconstruction now fills the erased flash.** With `hoop_place` in, the
image ends at `H'24FFE5`, twenty-six bytes below the `H'250000` where the
erased region runs out and live data begins. The eight-corner transform was
folded into `rotate_box` to make it fit at all; the next routine of any size
will need the code relocated -- there is a free window at `H'260000` -- or
another block shared down.

## The design-record change poll (`app_poll.c`)

`settings_poll` is `H'2096B0`, one of `main_dispatch`'s arms. It holds a
shadow copy of eleven of the current item's record bytes at `H'020426` and,
each turn, walks the live record against it. The first byte that differs is
written into the shadow; if `item_record_valid` then reports the record not
yet valid, the settings are reloaded (`item_settings_load`) and the poll
answers 1. A differing byte on an already-valid record is absorbed and the
scan continues; no change, or an item the `H'0201DF` table marks unpollable,
answers 0. The shadow addresses are not in record order, so the pairing is
spelled out. Both callees were already C.

Thirteen cases drive the unpollable skip, the one-shot reload on a valid and
an invalid record, no change, and a change at the first, middle and last
fields -- two of them shaped so the table guard and the first field's record
offset decide the answer. Eight controls, all caught. With it, `main_dispatch`
reaches two native arms.

## The link-session command processor (`app_link.c`)

`H'20A934` is one of `main_dispatch`'s arms: the host-link command processor.
It takes a command byte and drives the card and design machinery in two
stages -- a validation pass that checks the command against the session
state, then an execution pass that carries it out through the card, design
and session leaves. It is being taken apart from the bottom up, its native
helpers first.

### The finalise trio (`H'2020C4`, `H'202152`, `H'2021E4`)

Run one after another when a transfer finishes, to put the card-work RAM back
to a clean slate: `record_reset` restores item 0's record metadata (and marks
it type 2 when the pending command is `H'08`), `card_bufs_clear` clears the
card slot's design buffers, and `card_header_init` lays down the transfer
header and its three tables. Each takes no arguments and writes fixed values,
so the comparison is the block of memory left behind. Five cases over both of
`record_reset`'s arms and two slot numbers; seven controls, all caught.

## The small geometry the whole block leans on (`app_geom.c`)

| | | |
| --- | --- | --- |
| `H'223B32` | `block_reset` | a colour block's working set back to its defaults |
| `H'220A14` | `step_length` | the distance between two points |
| `H'2281F6` | `plan_index` | a step number becomes a (block, pass) pair |
| `H'22F268` | `fp_sqrt` | the square root |
| `H'2276EE` | `cursor_advance` | the (block, pass) pair moves on
| `H'22F48C` | `fp_tan` | the tangent |
| `H'220A8A` | `offset_from_line` | how far a point lies off a line |
| `H'220B20` | `offset_from_step` | the same, with the line taken from a step |

`block_reset` takes no arguments and calls nothing: three dozen scalars, and
two per-step tables cleared as far as `H'04E6D8` halved plus five, capped at
a thousand. It reads NOTHING but `H'04E6D8`, which makes it the simplest
routine in the block to write cases for and the most consequential to have
in C -- **it is what clears `H'04E6A4`**, and that single store is why the
hub's four-arm dispatch and the smoother's `finish_corner` are reachable by
nothing a case can seed. That was inferred twice from probes; it is now
three lines of C anyone can read.

One detail worth keeping: the word at `H'056806` is cleared inside the loop
along with every other entry and then put back to one AFTER it, on its own.
It is the only entry that gets that treatment.

`step_length` is `sqrt((y0-y1)^2 + (x0-x1)^2)`, with the sum made absolute
before the root and the Y square as the LEFT operand of the add.

### The index everything is addressed by

`plan_index` is twenty-eight instructions and the reason the whole block's
`(block << 3) + (pass << 2)` works: the pass is the step number's PARITY,
with zero written out as two so the pair stays one-based, and the block is
the number plus one, halved. Both halves go out through separate pointers,
which is why callers hold them at frame offsets that need not be adjacent
-- the smoother has three such pairs and they are all laid out differently.

### The cursor everything else has to keep re-reading

`plan_index` builds a pair; `cursor_advance` MOVES one, and it is why
nothing above may cache an index. It is handed the two halves as addresses
again -- always `H'05BE02` and `H'05BE04`, in all six call sites -- so
`blk_ix()` has to be recomputed at every use and the smoother's tables are
not static. Two rounds of hand-seeded plans were defeated by exactly this
before it was understood.

Two passes to a block, so a move of n steps is n/2 blocks and a flip of the
pass when n is odd. The magnitude goes through `H'22F8CC`, a sixteen-bit
absolute value, and the halving is a `DIVXS.W`, so the remainder is 0 or 1
and never -1 -- which is what lets the parity test be a comparison against
one. A third pointer is an out-of-range flag: cleared on the way in, set to
`H'FFFF` if the move leaves the block at or below zero. That word is
`frame_hub`'s own argument.

**One asymmetry is reproduced as it stands.** Reading the pair as the index
`2*block + pass`, the block should move by `n/2` from pass 1 and by
`n/2 + 1` from pass 2 going forward, and the mirror of that going back. The
original applies the `+1` to the pass-2 arm forward and to the PASS-1 arm
backward, unconditionally in both -- right for an odd n, off by one block
for an even one. Every call site in the image passes 1, so it has never
shown. It is transcribed, not corrected, and the two negative controls that
move it to the other arm fail 132 and 97 cases, which is what pins the
shape as the original has it.

### The square root

`fp_sqrt` is Newton's method, and almost all of it is in DOUBLE precision
even though what goes in and comes out is a float:

1. anything at or below zero answers zero, and anything BELOW zero also
   leaves `H'21` at `H'021FDE` on the way out -- which is the only trace
   that arm leaves;
2. `H'22F82C` splits the value into a mantissa in 0.5..1 and an exponent;
3. a straight-line first guess in the mantissa, `(m + 0.7568) * 0.5715`;
4. one Newton step, `g + m/g` -- which lands near TWICE the root, and the
   halving is folded into the last line rather than done here;
5. an odd exponent is corrected by `sqrt(1/2)`, and the exponent's half is
   then put back by ADDING it to the double's exponent field directly, four
   bits up, rather than by multiplying;
6. a second Newton step against the original value, `v/e + e/4`.

Step five is eight-bit arithmetic -- `DIVXS.B` on the exponent's LOW BYTE --
which is why the reconstruction halves it through `(s8)` rather than as an
int. Doing it in sixteen bits fails a case.

### The split the root stands on

`d_split` is the other half of the square root, and nothing under the root
is native any more. It takes the double BY VALUE on the stack, the
exponent's home as a third stacked longword, and the mantissa's home in
ER6, and it splits the value into a mantissa in `[0.5, 1)` and the power of
two that goes with it:

- the mantissa is built by REPLACING the exponent field with `H'3FE` --
  biased 1022, which is exactly what puts the value in `[0.5, 1)`;
- the exponent answers `((top & H'7FFF) >> 4) - 1022` as a sixteen-bit
  word, which is why `fp_sqrt` can halve it in eight-bit arithmetic;
- **the zero test looks at the double's TOP SIXTEEN BITS only.** A value
  with a zero sign, a zero exponent and zero top four mantissa bits answers
  zero and zero however much is left in the low longword. Two cases pin
  that -- `zero-with-low` and `top-word-zero` -- and widening the test to
  the whole high longword or to the low one fails one and two cases;
- **the SIGN stays in the mantissa.** Nothing above cares, because
  `fp_sqrt` has already refused anything at or below zero, but a negative
  double comes back with a negative mantissa rather than a magnitude.
  Dropping it fails five cases.

One thing it does is NOT reproduced, and is written down rather than left
in the disassembly: the original uses its own incoming argument slots as
the scratch it builds the adjusted double in, and reads the answer back out
of them. Those bytes are inside the frame window the comparison ignores,
and nothing reads them after the call, so the reconstruction uses a local.
That write is therefore unchecked -- the only unchecked thing in the
routine.

### Twenty more negative controls

For `d_split`:

| mutant | cases failed |
| --- | --- |
| the zero test is the other way round | 349 |
| the mantissa's two halves are swapped | 346 |
| the exponent's bias is 1021 | 343 |
| the exponent's bias is 1023 | 343 |
| the mantissa's exponent field is 3FD | 343 |
| the mantissa's exponent field is 3FF | 343 |
| the exponent's shift is three | 340 |
| the exponent's shift is five | 333 |
| the mantissa's exponent field is replaced by an or alone | 333 |
| the mantissa keeps five bits, not four | 279 |
| the mantissa keeps the original's low sixteen bits of the high word | 176 |
| the mantissa's low half comes from the high longword | 23 |
| the mantissa's low half is not written | 23 |
| the exponent keeps the sign bit | 5 |
| the mantissa drops the sign | 5 |
| the zero path clears only the high half | 3 |
| the zero path leaves the exponent alone | 3 |
| the zero test looks at the low longword too | 2 |
| the zero test looks at the whole high longword | 1 |
| the exponent's mask keeps only the exponent field | **0** |

Nineteen fail cases, re-measured against the 755-case suite. The
twentieth is withdrawn rather than counted: making
the exponent's mask `H'7FF0` instead of `H'7FFF` keeps four bits that the
`>> 4` immediately after it discards, so the two are the same expression
written differently. That is an equivalent mutant, not a missing case.

### The offset from a step

| | | |
| --- | --- | --- |
| `H'220A8A` | `offset_from_line` | how far a point lies off a line |
| `H'220B20` | `offset_from_step` | the same, with the line taken from a step |

This is the pair the outline step and the satin step put every curvature
through, and until now the last thing in either of them that was not C.
It produces BOTH of the numbers those two routines argue about:
`H'04E728`, the offset the too-sharp bound is compared against, and
`H'04E736`, the newest entry of the history `curve_check` keeps.

`offset_from_step` is a wrapper and nothing else. It asks `step_angle` for
the heading of the step from `(x1,y1)` to `(x2,y2)`, drops the answer in a
longword on its own frame, and hands that to `offset_from_line` along with
the point being measured and the step's START. Six of its seven arguments
are stacked -- **the only call in the tree that runs out of registers** --
which is why the harness needed a six-longword thunk before this could be
reached at all.

`offset_from_line` is the ordinary point-to-line distance,

    | m * (x0 - x1) - y0 + y1 | / sqrt(m * m + 1)

with `m` the tangent of the heading, taken from `fp_tan` below. Three things
about it are worth writing down:

- **the line is infinite, and anchored at the step's start.** It is not a
  distance to the segment. A point a hundred units past the end of a ten
  unit step, but level with it, measures as three -- the same as a point
  sitting beside the step's middle. Two cases pin that, `beyond-the-end`
  and `behind-the-start`;
- **the numerator is three separately rounded steps**, in the original's
  order: the multiply, then `y0` subtracted, then `y1` added. Folding the
  two y terms into one difference fails cases, and so does doing the
  multiply last;
- **the answer is made absolute by clearing the sign bit**, not by a
  comparison -- so a negative zero comes back as a positive one, and a
  saturated negative comes back saturated positive rather than as anything
  a sign test would have caught.

### Thirty-one negative controls, and one withdrawn

For `offset_from_line`, against the 1,028-case suite:

| mutant | cases failed |
| --- | --- |
| the sign is forced negative | 322 |
| the division is the other way round | 322 |
| the scale subtracts the one | 313 |
| the x difference is not scaled by the slope | 292 |
| the scale drops the one | 107 |
| the y terms are folded before the multiply | 85 |
| the sign is not cleared | 83 |
| y0 is not taken off at all | 72 |
| the slope is taken of nothing | 67 |
| the slope is not asked for | 66 |
| the answer is not divided | 56 |
| the scale multiplies rather than divides | 56 |
| the scale is not rooted | 56 |
| the scale uses the slope, not its square | 56 |
| y1 is not put back | 39 |
| y0 is subtracted the other way | 38 |
| y1 is subtracted, not added | 38 |
| the x difference is the other way round | 37 |
| the two y terms are swapped | 37 |
| y0 is added, not subtracted | 21 |
| the multiply's operands are swapped | 2 |
| the y difference is taken in one step | 2 |
| the scale's operands are the other way round | **0** |

Twenty-two of the twenty-three fail cases. The twenty-third is withdrawn
rather than counted as a gap: writing the scale as `1 + m*m` instead of
`m*m + 1` fails nothing, and it cannot -- `fp_add_sub` begins by swapping
its two arguments so the larger MAGNITUDE is in ER6, so the only order it
can be sensitive to is a tie, and the two magnitudes here can only tie when
`m*m` is exactly 1.0, where both operands are positive and the outcome is
the same either way. That is an equivalent mutant.

Two more are worth a word because they nearly are and are not:

- **`fp_multiply`'s operands swapped fails two cases.** The multiply is
  NOT commutative everywhere the add is -- the two saturating cases catch
  it -- so it stays in as a real control.
- **the two y terms folded into one difference fails two.** Three roundings
  become two, and it takes coordinates far enough apart for the middle
  rounding to matter before it shows.

For `offset_from_step`:

| mutant | cases failed |
| --- | --- |
| the heading comes from the run-up, not the step | 286 |
| the heading's x and y are swapped | 283 |
| the measured point's x and y are swapped | 275 |
| the step is taken backwards | 273 |
| the line is anchored at the point being measured | 86 |
| the heading is never taken | 42 |
| the line is anchored at the step's end | 30 |
| the point and the anchor are swapped | 1 |

All eight fail cases. `the point and the anchor are swapped` fails only
one, and that one is the arc: for every other case the two points are
placed so that swapping them leaves the same perpendicular distance.

### The tangent

| | | |
| --- | --- | --- |
| `H'22F48C` | `fp_tan` | the tangent |

The last native routine under the outline and satin arms, and the only
transcendental in the block that is not an arctan. A float in, a float out,
and everything between the two in double precision -- which is why it could
not be done until `app_double.c` was finished.

It is Cody and Waite's `TAN`, with the coefficients already scaled for an
argument measured in EIGHTHS OF A TURN rather than in radians:

| | | |
| --- | --- | --- |
| `H'3FF45F30_6DC9C882` | 1.2732395447351625 | 4/pi |
| `H'C051DA87_ACC20270` | -71.4145309347748 | q1 |
| `H'4070DBC2_9D1E6989` | 269.7350131214121 | q0 |
| `H'C0290ECA_80DAA207` | -12.5288887278448 | p1 |
| `H'406A7B2E_094A33A8` | 211.849369664121 | p0 |

`p0/q0` is exactly pi/4, which is what makes `r * P/Q` come out in radians
when `r` does not. The shape is: take the magnitude, multiply by 4/pi,
split off the integer part `n`, and evaluate

    tan = r * (p1*r^2 + p0) / ((r^2 + q1)*r^2 + q0)

on the fraction, putting the octant back afterwards from `n & 3`. Two
one-bit flags carry it: `R3H` says take the reciprocal, `R3L` says negate,
and between them the four cases of `n & 3` are covered --

| `n & 3` | `r` becomes | reciprocal | sign |
| --- | --- | --- | --- |
| 0 | `r` | -- | as the argument |
| 1 | `1 - r` | yes | as the argument |
| 2 | `r` | yes | flipped |
| 3 | `1 - r` | -- | flipped |

Called at its own address it answers `H'3F800000` for pi/4, `H'BF800000`
for 3*pi/4, `H'3ED413CD` (0.41421357) for pi/8 and `H'3FC75923`
(1.5574077) for 1.0 -- so it really is the tangent, quite apart from the
comparison agreeing byte for byte.

### The range reduction is one multiply, and what happens past it

**There is no two-part subtraction of pi/4 in extended precision.** That is
what Cody and Waite's own reduction does and it is what keeps the argument
accurate for large inputs; this one just multiplies by a double's worth of
4/pi and truncates, so the fraction it works on is only as good as that
product. What guards it is a plain range check: `|float(x * 4/pi)|` against
1e7 (`H'416312D0_00000000`).

**Past that bound it does not report an error -- it answers the tangent of
the wrong thing.** The fraction is set to ZERO and the octant is taken from
the unreduced count, so what comes back is one of four fixed values
depending on where that count lands:

| `n & 3` | answer past 1e7 |
| --- | --- |
| 0 | `H'00000000` |
| 1 | 1.0 |
| 2 | the library's saturated `H'7FFFFFFF`, or `H'FFFFFFFF` |
| 3 | -1.0 |

Octant 2 is the interesting one: `r` is zero, the polynomial gives zero,
and the reciprocal step then divides 1.0 by it -- which in this library is
not an infinity but `H'7FFFFFFF_FFFFFFFF`, and `d_to_float` turns that into
the largest finite float with the sign it was given. Measured, not
inferred: `H'4F000000` (2^31) answers `H'FFFFFFFF`, `H'7F000000` answers
-1.0, and `H'4AEFAF3C` -- one float above the bound -- answers zero where
`H'4AEFAF3A`, one float below it, still answers a real tangent.

Nothing above `fp_tan` checks the bound, and nothing needs to: its only
caller in this block is `offset_from_line`, whose heading comes from
`step_angle` and is therefore in `[0, 2*pi)`. The other four call sites are
in `H'2288xx`, under `frame_path_plan`, and are still the original's.

**The integer part is TRUNCATED, not rounded to nearest**, so `r` is always
in `[0, 1)` and never in `[-0.5, 0.5)`. That is what makes the octant table
above the plain `n & 3` it is rather than a signed one.

One more thing is written down rather than left in the listing: the sign
question is asked TWICE against the same zero, once for the flag and once
for the branch that takes the magnitude. `H'2010AC` answers only in the CCR
and writes nothing, so the two calls cannot disagree; both are kept so a
trace of the reconstruction lines up with a trace of the original call for
call. And one instruction at `H'22F6BA` is dead -- the octant-0 arm
compares the octant count with the flip flag and branches to the
instruction it would have fallen through to anyway.

### Forty-four negative controls, and four withdrawn

Against the 1,081-case suite:

| mutant | cases failed |
| --- | --- |
| the quotient is not multiplied by the argument | 341 |
| the reciprocal is always taken | 305 |
| the denominator drops q0 | 114 |
| the numerator drops p0 | 113 |
| the reduction multiplies by pi/4 | 112 |
| the reduction divides rather than multiplies | 112 |
| the reduction is not done at all | 111 |
| the numerator adds p1 rather than multiplying | 106 |
| the range test is the other way round | 99 |
| the fraction is not taken off | 86 |
| the denominator drops q1 | 86 |
| the denominator's q1 is positive | 86 |
| the numerator's p1 is positive | 86 |
| the octant is taken from the fraction | 84 |
| the quotient is the other way up | 80 |
| the denominator drops the second multiply | 79 |
| the fraction is taken the other way round | 78 |
| the magnitude is taken unconditionally | 72 |
| the octant mask is one | 55 |
| the square is not squared | 51 |
| the reciprocal is never taken | 49 |
| the reciprocal is the other way up | 49 |
| the sign is never put back | 46 |
| the octant mask is seven | 42 |
| the sign is always put back | 41 |
| octant one does not fold | 31 |
| octant three does not toggle the sign | 30 |
| octant one does not take the reciprocal | 28 |
| octant two does not take the reciprocal | 23 |
| octant one toggles the sign as well | 22 |
| octant three takes the reciprocal too | 19 |
| octant two does not toggle the sign | 16 |
| the fold is the other way round | 15 |
| the sign flag is never set | 14 |
| the magnitude is not taken | 14 |
| out of range keeps the fraction | 14 |
| out of range zeroes the octant instead | 14 |
| the range limit is 1e6 | 2 |
| the range test is <= | 2 |
| the range test looks at the double, not the float | 1 |
| the sign test is > rather than >= | **0** |
| the magnitude's zero guard is dropped | **0** |
| the range test is not made absolute | **0** |
| the final negation's zero guard is dropped | **0** |

**Forty of the forty-four fail cases.** The four that do not are all
withdrawn as equivalent, and they are worth listing individually because
each one is a test THE ORIGINAL MAKES THAT CANNOT FIRE -- three redundant
guards and one comparison whose tie is unobservable:

- *the sign test is > rather than >=* -- the two differ only when the
  double is exactly +0.0, and the only floats that produce that are the
  ones whose top word is zero, which `d_from_float` sends straight to a
  true zero. From there every step below stays at zero, and the final
  negation is guarded, so the flag cannot reach the answer.
- *the magnitude's zero guard is dropped* -- that guard sits inside the
  branch taken only when the value is NEGATIVE, so its high longword has
  the sign bit set and is never zero.
- *the range test is not made absolute* -- what it tests is the magnitude
  multiplied by a positive constant, so the sign bit is already clear.
- *the final negation's zero guard is dropped* -- this one is redundant for
  a subtler reason. Without it a zero answer would be negated to
  `H'80000000_00000000`, and `d_to_float` reads that as exponent zero,
  underflows, and returns a plain `+0` -- the same answer the guard
  produces by not negating at all.

Three of the weakest survivors are worth a word, because they fail one or
two cases and would fail none without a case placed deliberately:

- *the range test looks at the double, not the float* fails ONE. The
  original rounds the reduced value to a float and widens it again before
  comparing, and the only place that round trip changes the answer is a
  value within one float ulp of 1e7 -- which is what `range-on-it` is.
- *the range limit is 1e6* and *the range test is <=* fail two each, and
  both are the boundary triple `range-just-under` / `range-on-it` /
  `range-just-over`.

### A bug in the float library, found by a saturating distance

`step_length`'s cases include one where the two x coordinates are
`H'7F000000` and `H'FF000000`, so the difference saturates. It failed --
and the fault was not in `step_length` at all:

    fp_multiply(H'7F800000, H'7F800000)
        original  H'3F800000
        rebuild   H'3FFFFFFF

`app_float.c` had the exponent test written as `expb >= 127`. The original's
is EIGHT-BIT and branches on bit 7 of `expb + H'81`:

      H'2006F2  ADD.B #H'81,R3H
      H'2006F4  BPL   H'2006FE        ; 127..254: add the exponents
      H'2006F6  NEG.B R3H             ; 255 lands here, as H'80
      H'2006F8  SUB.B R3H,R4H         ; and SUBTRACTS 128 instead

For `expb` in 127..254 the two readings agree. At `expb` = 255 they do not:
the original wraps to an exponent of 127 and keeps the mantissa, and the
reconstruction saturated. `fp_divide` had the identical mistake in mirror
image. Both are fixed, and fifteen cases covering the boundary and its
neighbours are now in `app_float_routines.json`, which had a hundred cases
and had never multiplied two exponent-255 values.

Nothing above this had ever produced such a value either -- it takes a
coordinate difference that overflows, and the design coordinates are bounded
to +-3400 long before they get here. It took a deliberately saturating case
in a routine two thousand instructions further up to reach it.

### Twenty-seven negative controls

| mutant | cases failed |
| --- | --- |
| the outer loop runs once | 145 |
| the inner loop bound is < | 145 |
| the eight-byte stride is four | 145 |
| the four-byte stride drops the pass | 145 |
| the far-off constant is not 7000 | 145 |
| the flag table is cleared, not set | 145 |
| the thirteen constant is wrong | 145 |
| the per-block one becomes zero | 145 |
| the second loop runs twice | 145 |
| the second loop's three extents | 145 |
| H'04E6D4 is cleared, not set | 145 |
| the block index starts at zero | 145 |
| the last word is not put back to one | 145 |
| H'04E728 is thirteen too | 145 |
| the cap is applied the other way | 144 |
| the span's plus five becomes plus four | 143 |
| the step count is not cleared | 133 |
| the span is not halved | 130 |
| the distance squares only one axis | 99 |
| the distance's x and y swapped | 92 |
| the per-block tail uses the step stride | 10 |
| H'04E6A4 is left alone | 5 |
| the cap is a hundred, not a thousand | 3 |
| the span's count is unsigned | 1 |
| the distance subtracts the other way | **0** |
| the distance's add is the other way round | **0** |
| the distance keeps the sign | **0** |

Twenty-four fail cases. Of the three that do not, two are equivalent
rather than uncovered -- subtracting the other way round is squared
immediately after, and the two squares are added in the other order, which
is commutative in this library including on its saturation path (the
saturating case exercises exactly that). The third, dropping the absolute
value before the root, needs a sum of two squares that saturates NEGATIVE,
and the one saturating case there is comes out positive.

### Twenty-seven more negative controls

For the index and the root, on top of the twenty-seven above:

| mutant | cases failed |
| --- | --- |
| the first guess's constants swapped | 129 |
| the first guess adds where it multiplies | 129 |
| the Newton step divides the guess | 129 |
| the Newton step subtracts | 129 |
| the odd correction is applied to even exponents | 129 |
| the exponent replaces rather than adds | 129 |
| the last step's quarter is a half | 129 |
| the last step divides the estimate by the value | 129 |
| the last step drops the quarter term | 129 |
| the last step adds the estimate whole | 129 |
| the mantissa is used where the value is | 126 |
| the exponent goes in three bits up | 122 |
| the block is not halved | 67 |
| the pass's zero is left alone | 62 |
| the pass's zero is written as one | 59 |
| the two halves swapped | 47 |
| the root's zero test is >= | 41 |
| the error code is set for zero too | 40 |
| the pass is the parity plus one | 25 |
| the block loses its plus one | 10 |
| the odd arm does not take one off the exponent | 8 |
| the root's error code is not set | 5 |
| the root's error code is H'20 | 5 |
| the parity is unsigned | 1 |
| the odd correction is sqrt(2), not sqrt(1/2) | 1 |
| the exponent half is done in sixteen bits | 1 |
| the first guess's offset is wrong | **0** |

Twenty-six fail cases. The one that does not changes the first guess's
double constant by a single unit in the last place -- and two Newton steps
and a narrowing to float later, nothing observable is left of it. That is a
property of the algorithm, not a hole in the cases.

## The direction of a step (`app_angle.c`)

| | | |
| --- | --- | --- |
| `H'21E404` | `step_angle` | the angle from one point to the next |
| `H'22F1FC` | `fp_atan_signed` | arctan with the sign put back on |
| `H'22F8F4` | `fp_atan` | the arctan itself |

`step_angle` is to the block what `step_length` is: every "still going the
same way" test, every turn written into `H'0548BA` and the corner
measurement itself come from here. It is atan2 into `[0, 2*pi)`, with the
quadrant worked out by hand and the three constants read from RAM --
`H'04E7CA` is pi, `H'04E7CE` is pi/2, `H'04E7D2` is 2*pi, all three put
there by `frame_transform_load`.

The three axis-aligned cases are settled before any arithmetic happens:
straight up is pi/2, straight down is pi + pi/2, straight right is 0,
straight left is pi, and a step that goes nowhere is 0. Everything else
divides and takes the arctan and then adds pi or 2*pi.

Two details are worth the space:

- **the quadrant turns on the slope's own sign, read as a signed LONG.**
  The original does `CMP.L #H'00000000` on the float's bit pattern rather
  than comparing it as a float, which works because a float's sign is its
  top bit. The reconstruction keeps that shape.
- **`H'22F1FC` decides ITS sign by widening to a double.** `fp_atan`, the
  arctan proper, masks the sign off its argument at its first instruction
  and only ever answers for `|v|`; the wrapper puts the sign back, and it
  decides whether to by converting v to a double through `H'200ECE` and
  comparing that against 0.0 with `H'2010AC` -- so `nat_dcmp_lt` joins the
  double comparisons already in `app_native.h`. The flip is guarded on the
  answer's HIGH WORD being non-zero, so an arctan that comes back at or
  below `H'0000FFFF` keeps a positive sign. That guard is not decoration:
  the case that catches it is a negative denormal.

### The arctan itself

`fp_atan` is a minimax rational in `x*x`, evaluated in DOUBLE precision,
with the argument folded into `[0, 1]` first:

| | |
| --- | --- |
| `abs(v) > 1` | `x = (abs(v) - 1) / (abs(v) + 1)`, and pi/4 is added at the end |
| `abs(v) == 1` | the answer IS pi/4, and none of the polynomial runs |
| `abs(v) < 1` | `x = abs(v)`, nothing added |

    atan(x) = x * ((((C1*x2 + C2)*x2 + C3)*x2 + C4) / ((x2 + C5)*x2 + C6))

    C1  -0.010498    C3   2.996099    C5   4.209584
    C2   0.324742    C4   3.6404852   C6   3.6404853

C4 and C6 differ only in their last six hex digits, which is what makes
`atan(x)/x` tend to 1 as x goes to zero.

Two shapes are kept exactly as the original has them:

- **the fold's ratio is narrowed to a FLOAT before the polynomial starts**,
  so the whole double-precision evaluation runs on a value that has already
  lost its low bits. Leaving it a double fails 35 cases.
- **`x*x` is a FLOAT multiply, not a double one.** This looked like it
  could not matter -- for a 24-bit x the square is exact in a double, so
  both routes round the same exact product once. It matters. Squaring in
  double and narrowing afterwards fails one case, and the case is
  `fp_atan/tie-half`: `v = H'3F000800`, whose square lands exactly halfway
  between two floats. The two roundings break that tie in opposite
  directions. Four more tie cases were added with it, and they are the only
  thing in 457 cases that can tell the two apart.

### `H'2009AE` is now a three-way answer

The single-precision comparison answers only in the CCR, and until now the
reconstruction rebuilt just the `BLE` its callers took, as `fp_le`.
`step_angle` needs the `BEQ`, the `BGT` and the `BLT` off the same
comparison, so `fp_cmp` now returns -1, 0 or 1 and `fp_le` is one line on
top of it. Nothing else changed shape.

**That immediately found a gap in the existing cases.** Making `fp_cmp`
compare two negative floats the WRONG way round -- dropping the
magnitude reversal that makes it a float comparison rather than an integer
one -- failed **zero** of the 406 cases. Not one case anywhere in this
spec had ever compared two negative floats through it. Eight `step_angle`
cases with both coordinates negative now do, and both mutants fail eight.

### Seventy-one negative controls, and two withdrawn

| mutant | cases failed |
| --- | --- |
| the parity test is against zero | 149 |
| straight left is tested the other way | 146 |
| the horizontal arm answers pi/2 | 142 |
| the ratio is not multiplied by x | 138 |
| the forward arms are picked by pass two | 137 |
| the ratio is upside down | 136 |
| the tail is subtracted, not added | 136 |
| the numerator's last term is multiplied in | 135 |
| the forward pass-1 arm gets the extra block too | 132 |
| the block moves by the whole count | 129 |
| the denominator's leading term is multiplied, not added | 129 |
| the numerator loses a term | 129 |
| the two tail constants are swapped | 128 |
| the forward pass flips to one, not two | 127 |
| the denominator misses its square | 125 |
| the last multiply uses the square | 125 |
| the fold's test is the other way round | 124 |
| the numerator's third and fourth constants are swapped | 123 |
| the arctan's sign test is >= | 122 |
| the square is not squared | 121 |
| the first two numerator constants are swapped | 115 |
| pi/4 is added on the small arm too | 112 |
| the y difference is taken the other way round | 103 |
| the forward pass-2 arm loses its extra block | 97 |
| the third quadrant turns on the slope being positive | 88 |
| the slope is inverted | 86 |
| the second quadrant is not corrected | 42 |
| the second quadrant adds 2*pi | 41 |
| pi/4 is not added after the fold | 37 |
| the fold's result is not narrowed to a float | 37 |
| the tail adds pi/2 rather than pi/4 | 37 |
| the arctan does not mask the sign off | 35 |
| the vertical zero test is dropped | 35 |
| the arctan flips the whole answer's low bit | 31 |
| the arctan's sign is never put back | 31 |
| the fold is inverted | 27 |
| the fold's denominator subtracts where it adds | 27 |
| the fold's numerator adds where it subtracts | 27 |
| one answers pi/2 | 26 |
| one answers zero instead of pi/4 | 26 |
| the equal test is dropped | 22 |
| the out-of-range flag is not cleared | 21 |
| the two axis tests are the other way round | 20 |
| straight down is tested the other way | 18 |
| the fourth quadrant adds pi | 18 |
| the fourth quadrant is not corrected | 17 |
| the slope's sign is read unsigned | 17 |
| the vertical test compares x2 with y1 | 16 |
| the vertical arm answers pi | 15 |
| the numerator's and denominator's constant terms are swapped | 14 |
| the direction is read from the whole longword | 10 |
| the two backward arms are swapped | 10 |
| the magnitude is not made absolute | 9 |
| the comparison is a plain signed integer one | 8 |
| the comparison's both-negative arm is not reversed | 8 |
| the backward pass-1 arm loses its extra block | 6 |
| the horizontal arm answers 2*pi for the left | 5 |
| the third quadrant is not corrected | 5 |
| the arctan's sign is put back unconditionally | 4 |
| the backward pass flips to one, not two | 4 |
| the backward pass-2 arm gets an extra block | 4 |
| the out-of-range flag is one, not H'FFFF | 4 |
| straight down subtracts instead of adding | 3 |
| the out-of-range test is >= | 2 |
| the out-of-range test is unsigned | 2 |
| the arctan's guard looks at the low word | 1 |
| the halving is unsigned | 1 |
| the square is a double multiply | 1 |
| the two differences are taken the other way round | 1 |
| the fold's test is >= | **0** |
| the tail's two operands are the other way round | **0** |

**All sixty-nine fail cases**, from one to 149 each. Two are withdrawn
rather than counted, because they are equivalent and not uncovered:

- *the fold's test is >=.* At exactly `abs(v) == 1` the original takes the
  small arm and answers pi/4 outright; the mutant takes the fold instead,
  where `x = (1-1)/(1+1)` is zero, the polynomial contributes nothing and
  pi/4 is added at the end. Both roads arrive at the same bit pattern.
- *the tail's two operands are the other way round.* The last step is a
  float add, and this library's add is commutative -- the same argument
  already made for `step_length`'s two squares.

Two more were withdrawn in the previous round on the same grounds and are
not re-run: passing `v & H'7FFFFFFF` to an arctan that masks the sign off
itself, and `fp_cmp(x, 0)`, which takes the signed-integer arm for every x
and so IS the `CMP.L #H'00000000` it replaced.

## The stitch placer (`app_place.c`)

| | | |
| --- | --- | --- |
| `H'22AC02` | `stitch_place` | the plan becomes needle penetrations |

This is the arm `frame_hub` takes when a block wants its stitches placed at
a SPACING rather than drawn as they come -- `H'04E69C` set, and neither of
the two flags above it. It is 919 instructions, the second largest routine
in the screen block, and everything it calls was already C: `plan_index`
and `step_length` (`app_geom.c`), `move_to_target` (`app_move.c`) and the
float library.

It walks the plan the smoother left behind and drops a penetration every
`len * H'05EE80` along it, interpolating between plan points when the
spacing lands between two of them. Three things are worth knowing:

- **it keeps a RING of five recent points**, filled with 30000.0 to mean
  "nothing here yet" -- the same value the plan's own coordinates are
  refused at. The ring exists because the tail walks BACKWARDS through what
  it just laid down.
- **the tail spreads the leftover.** Whatever is left of the last gap is
  divided four ways and each of the last few stitches is slid along the leg
  it sits on to take up the slack. That backward pass is a third of the
  routine, and it has two arms -- slide along the near leg or along the far
  one -- picked by comparing the wanted distance against the near leg.
- **the step's length is written to `H'04E73A + 4*pass`** as well as used,
  which puts two longwords either side of the word the smoother counts its
  steps in.

### A dead branch, reproduced as it stands

There is a second flag in the frame and a whole branch that turns on it:
the one that puts the last point back into the ring and gives up on the
step. **Nothing in the routine ever sets it.** It is cleared in the
prologue, tested twice, and cleared again inside the branch it guards. The
branch cannot run. It is kept in the reconstruction, as the original has
it, rather than quietly dropped -- and it is named here so nobody has to
rediscover that from the disassembly.

### The cases were wrong the first time, and the mutants said so

The first set of 31 cases passed on the first run, and that meant nothing:
every point in the plan had the SAME coordinates, so the distance from the
ring to the current point was always zero, the inner loop never placed a
stitch and the backward pass never ran at all. Twenty-eight of 63 negative
controls failed nothing.

The plans now carry real geometry -- straight runs, diagonals, an arc, a
right-angle turn, legs that shrink -- at eighteen different spacings, and
the cases run hundreds of thousands of instructions each instead of
fourteen thousand. That took the zero-failing mutants from 28 to 9.

**Three of those nine needed a turn, not just a longer path.** The two
slide arms are algebraically THE SAME POINT when the three stitches
involved are collinear and evenly spaced -- which is what a straight run
produces, because the ring holds stitches placed at a uniform spacing
rather than the plan's own points. Forcing either arm failed zero of 561
cases while probes showed both arms running in 37 and 1 of them. It took a
path that turns a right angle near its end for the choice to become
visible; it now fails nine.

### Sixty-three negative controls, and five withdrawn

| mutant | cases failed |
| --- | --- |
| the spacing test is the other way round | 153 |
| the first point is seeded every step | 152 |
| the length store's stride is eight | 152 |
| the mean divides by four | 152 |
| the step count test is >= | 152 |
| the zero-length test is on the spacing | 152 |
| the interpolation runs from the current point | 151 |
| the mean's test is >= | 150 |
| the ring advances before the distance is taken | 149 |
| the flush walks the ring backwards | 148 |
| the y interpolation uses the x difference | 148 |
| the length store is indexed by the block | 143 |
| the empty-slot test is inverted | 137 |
| the interpolation's denominator uses the spacing | 128 |
| the interpolation's numerator uses the distance | 128 |
| carry remembers the interpolated point | 121 |
| carry does not remember the distance | 119 |
| the spacing is the raw length | 119 |
| the interpolation drops the carried distance | 116 |
| the tail does not put the last point back | 108 |
| found's neighbour test is inverted | 105 |
| the flush blanks on a negative sign | 105 |
| the gap's share is subtracted | 105 |
| the ring holds four | 105 |
| the scan starts where the walk stopped | 105 |
| the sign is the other way round | 105 |
| the leftover is split three ways | 104 |
| the far arm's ratio drops the near leg | 103 |
| the far arm's difference is the other way round | 101 |
| the far arm replaces rather than adds | 95 |
| the first point is never seeded | 73 |
| carry does not remember the length | 72 |
| the two-step mean is not taken | 72 |
| the flush does not blank the marked slot | 55 |
| the marked slot is the far one | 55 |
| the adjusted leftover subtracts the other way | 50 |
| the gap's sign is not applied | 50 |
| the carried distance is not cleared | 48 |
| the two slide arms are swapped | 40 |
| the half is a quarter | 29 |
| the pull-back guard is dropped | 14 |
| the spacing test is <= | 14 |
| the far guard is dropped | 7 |
| the half test is > | 3 |
| the near arm's base is the sliding point | 3 |
| the near arm's ratio uses the far leg | 3 |
| the two axis scales are swapped | 3 |
| the flush skips the empty test | 2 |
| the plan's bound test is >= | 2 |
| the corner scaling's gate is dropped | 1 |
| the nearly-full-turn test is dropped | 1 |
| the ring's empty marker is 7000 | 1 |
| the small-turn test is >= | 1 |
| the turn is not made absolute | 1 |
| the corner scaling's gate is >= | **0** |
| the far guard is not made absolute | **0** |
| the flush blanks only the x | **0** |
| the leftover starts from the distance | **0** |
| the leftover test is >= | **0** |
| the leftover test is not made absolute | **0** |
| the pull-back guard runs for both signs | **0** |
| the scan needs only one live slot | **0** |
| the step count is read unsigned | **0** |

**Fifty-four fail cases**, re-measured against the 755-case suite -- the
placer's numbers came back identical, since the cases added since do not
reach it. Five more were run and are withdrawn rather than
counted, because they are equivalent and not uncovered:

- *the step count is read unsigned.* The count is already a `u16`, so
  `(s16)n` and `(s16)(u16)n` are the same expression.
- *the corner scaling's gate is >= rather than >.* The two differ only when
  `H'05EDF2` is exactly 1.0, and there the scaling multiplies by one.
- *the leftover test is not made absolute.* The leftover comes from
  `step_length`, which is a square root, so it is never negative.
- *the leftover starts from the distance.* Every path to the tail goes
  through `carry`, which sets the one from the other; on the single path
  that does not, both are still zero.
- *the flush blanks only the x.* The flush's own test looks only at the x,
  and the y is never read again.

### Four the cases cannot decide

| mutant | what it would take |
| --- | --- |
| the leftover test is >= | a leftover of exactly 0.1 |
| the scan needs only one live slot | the backward scan reached with an adjacent ring slot still empty |
| the pull-back guard runs for both signs | a forward-sign case where the near leg and the wanted distance differ by no more than a quarter of the leftover |
| the far guard is not made absolute | the far leg SHORTER than the wanted distance |

The last three all want the same thing -- a ring whose legs are badly
uneven at the moment the backward pass runs -- and the ring resists it,
because its entries are stitches placed at a uniform spacing. Fifty-one
cases sweeping the spacing from 0.55 to 1.42 over an arc, a right-angle
turn and a shrinking run did not produce one. That is stated here rather
than left to be inferred from a table of numbers: the guards themselves are
transcribed from the disassembly and only their "does not fire" side is
exercised.

## The outline step (`app_outline.c`)

| | | |
| --- | --- | --- |
| `H'2225FE` | `outline_step` | does this step continue the run, or break it? |

The first of the four arms `frame_hub` dispatches a step to, and the one it
takes when a run is already under way -- `H'04E6A2` or `H'04E70A` set. It
decides whether the step in hand CONTINUES the run, and says so by leaving
zero or `H'FFFF` in the word its caller points it at; the hub stops the pass
on `H'FFFF`. At 909 instructions and 68 labels it is the largest thing in
the screen block after the smoother.

Almost all of it is angles. It keeps a three-deep history of points
(`H'04E6B6`..`H'04E6CA`), of their angles (`H'04E710`/`H'04E714` and
`H'04E6AA`/`H'04E6AE`) and of their step counts (`H'04E6CE`/`H'04E6D0`);
shifts that history down by one every time a step is accepted; and compares
the new step against what came before at four different tolerances. The two
windows it works in are built from `H'04E7DA` -- one radian per degree --
multiplied by 45 and by 20.

Three things are worth having written down:

- **there are three ways out and they are not symmetric.** Returning with
  the word at zero means "carried on"; `H'FFFF` means "broken", and every
  break also leaves a step-count SHORTFALL in `H'04E6F6`. Two different
  pairs of counters produce that shortfall -- `H'04E6D8 - H'04E6D2` on most
  paths and `H'04E6D8 - H'04E6CE` on the two that come out of the curl
  test -- and getting them the wrong way round is a real difference.
- **the "too sharp" arm calls `offset_from_step` with SEVEN arguments**,
  six of which are stacked -- more than there are registers to marshal them
  in. While that routine was native it was reached through `nat_stk6l`,
  which takes them as an array for exactly that reason and is the only
  thunk in the tree that does. It is C now, so the call is an ordinary one
  and the thunk is unused; it is left in `app_native.h` because it is the
  only worked example of that shape.
- **one frame slot is written on both arms of a test and never read.** The
  short-step tolerance at `H'48` is computed, stored twice, and dropped.
  The store is dead; it is reproduced with a `(void)` and a note rather
  than left to be puzzled over.

### A transcription error the trace caught

The first run failed four cases, all with the same shape: the rebuild wrote
an angle into `H'04E724` that the original did not, and the original wrote
`H'04E732`/`H'04E736` that the rebuild did not. `tool/trace_case.dart`
lined the two call sequences up and showed both sides calling `H'21E404` at
the same point with DIFFERENT stacked arguments -- the rebuild passing
`H'04E6EA`/`H'04E6EE` where the original passed `H'04E6DA`/`H'04E6DE`. The
give-up path's `step_angle` measures to the CURRENT point; the outside
path's, twenty lines earlier in the listing and otherwise identical,
measures to the NEXT one. One line, and the trace found it in a minute.

### A bug in the mutation harness, and what it cost

The first run of these mutants said that inverting the routine's very
first window test failed ZERO of 116 cases. Applying the same mutation by
hand and running the same spec failed ONE HUNDRED of them. The harness was
lying, and it is worth writing down why, because the failure mode is silent
and it is not specific to this project.

The parallel mutation runner copies the source tree into a worker directory
with `cp -R`, which gives every copied file the same mtime **to the
second**. It then rewrites one `.c` and runs `make`. Make compares mtimes at
one-second granularity -- so a source rewritten in the same second as its
own object file is NOT newer, `make` reports it up to date, and the run
measures the PREVIOUS binary. Nothing fails; the numbers are simply wrong,
and wrong in the direction that flatters the reconstruction, because an
unrebuilt mutant looks exactly like a mutant nothing can detect.

The fix is to delete the object files rather than trust the timestamps.
`tool/mutate_one.sh` had always done that; the parallel runner written for
this block did not.

**Every mutant table in this file was re-measured afterwards.** Nothing in
the conclusions changed: no mutant that had been reported as killed turned
out to fail nothing, no reported gap turned out to be killed, and not one
number went DOWN. The magnitudes moved up, because the suite has grown from
457 cases to 755 since the earlier tables were taken.

### Seventy-five negative controls

| mutant | cases failed |
| --- | --- |
| the window's two ends are swapped | 156 |
| the closing table's stride is wrong | 123 |
| the sharpness test is the other way round | 112 |
| the history shift runs once | 86 |
| the history shifts the wrong way | 86 |
| the flag table's stride is wrong | 85 |
| the history's word stride is four | 79 |
| the last length is not remembered | 68 |
| the answer is one, not H'FFFF | 64 |
| the answer word is not cleared on the way in | 61 |
| the straightness test is > | 59 |
| the accept does not raise E6A2 | 58 |
| the run counter is not advanced | 58 |
| the point is not carried forward | 54 |
| the step counter keeps its own value | 54 |
| the curl's two arms are swapped | 49 |
| the curl fold adds where it subtracts | 48 |
| the sharpness is measured from the wrong angle | 39 |
| the give-up shortfall uses the other counter | 39 |
| the sharpness is measured against 2*pi | 37 |
| the give-up does not call H'2269AA | 25 |
| the give-up angle is the next step's | 22 |
| the too-sharp arms are swapped | 18 |
| the restart does not raise E6A2 | 15 |
| the restart leaves EE76 clear | 15 |
| the restart does not raise E70C | 14 |
| the folded pair is compared the other way | 7 |
| the sharpness is not wrapped | 6 |
| the closing angle is not made absolute | 6 |
| the answer word is not tested | 5 |
| the narrow window is 45, not 20 | 4 |
| the length ratio test is > | 4 |
| the ninety-degree bound is forty-five | 4 |
| the window's high test is dropped | 3 |
| the run-of-one arms are swapped | 3 |
| the curl decision is inverted | 3 |
| the E70E counter is not raised | 3 |
| E70C is not cleared on the accept | 3 |
| the too-sharp arm does not raise E70A | 3 |
| the wide window is 20, not 45 | 2 |
| the outside angle is not wrapped | 2 |
| EE76 is not cleared | 2 |
| the length ratio is taken the wrong way | 2 |
| the second length test is not made absolute | 2 |
| the curl test is >= | 2 |
| the curl break uses the other shortfall | 2 |
| the too-sharp arm ignores E70A | 2 |
| the folded angles use the same history entry | 2 |
| the give-up run test is >= | 2 |
| the window's low test is > | 1 |
| the outside give-up needs only one flag | 1 |
| the outside run test is >= | 1 |
| the held angle is not remembered | 1 |
| the check's run test is > | 1 |
| the run-of-one test is against two | 1 |
| the first point's bound test is >= | 1 |
| the plan length test is > | 1 |
| the second arm's length is the plan's | 1 |
| the EE76 arm is not taken | **0** |
| the sharpness test is >= | **0** |
| the short-step bound is 3, not 4 | **0** |
| the curvature bound is 1.0 | **0** |
| the closing tolerance is 0.01 | **0** |
| the curl fold uses 2*pi | **0** |
| the angle is not carried forward | **0** |
| the closing angle's bound test is >= | **0** |
| the too-sharp bound is 4, not 3 | **0** |
| the first arm's run test is two | **0** |
| the second arm's run test is three | **0** |
| the ninety-degree test is > | **0** |
| the folded pair's retry does not clear E70A | **0** |
| the fold's first test is >= | **0** |
| the fold's second test subtracts from pi | **0** |
| the fold's second operand is the other way | **0** |
| minus pi is not guarded | **0** |

**Fifty-eight of the seventy-five fail cases**, re-measured against the
1,028-case suite. A seventy-sixth is withdrawn as equivalent rather than
counted here: *the EE76 arm is not taken* -- the call it guards writes only
to frame slot `H'58`, which nothing reads, in the original either. It is a
dead call, and skipping it is not observable.

### Seventeen the cases still cannot decide

Named rather than summarised, because they are what somebody continuing
should attack:

`minus pi is not guarded`, `the angle is not carried forward`, `the answer
word is not tested`, `the closing angle's bound test is >=`, `the closing
tolerance is 0.01`, `the curl fold uses 2*pi`, `the curvature bound is
1.0`, `the first arm's run test is two`, `the fold's first test is >=`,
`the fold's second operand is the other way`, `the fold's second test
subtracts from pi`, `the folded pair's retry does not clear E70A`, `the
ninety-degree test is >`, `the second arm's run test is three`, `the
sharpness test is >=`, `the short-step bound is 3, not 4`, `the too-sharp
bound is 4, not 3`.

Three things stand behind almost all of them:

- **`H'2269AA` writes `H'04E736` immediately before the curvature test
  reads it**, so what that test sees is not what the case seeded. The same
  routine's answer word gates the path below it. Two mutants turn on this
  and neither can move until `H'2269AA` is rebuilt.
- **`offset_from_step` decides `H'04E728`**, which is what the too-sharp
  bound is compared against. Seeding it is pointless; the call overwrites
  it. Rebuilding that routine does not change this -- the value is still
  computed rather than seeded -- but it does make it PREDICTABLE, which is
  what the flat-step cases below turn into band edges.
- **pi is used twice on the way in.** Making `H'04E7CA` odd enough to
  exercise the `minus_pi` guard also changes the sharpness test that
  decides whether the fold is reached at all, so the two cannot be varied
  independently from outside.

The rest are boundary tests wanting an exact-equality case in a quantity
three float operations downstream of anything a case can set.


## The satin step (`app_outline.c`)

| | | |
| --- | --- | --- |
| `H'225F4A` | `satin_step` | frame_hub's arm for `H'04E69E` |

`outline_step`'s sibling, and it lives in the same file because they share
three things exactly: the three-deep history shift, the two table indices,
and the closing-angle measurement at the end of the accept path. What
differs is what they test on the way. The outline arm compares ANGLES
against two windows; this one compares the step's LENGTH against the last
one's -- as a ratio and as a difference, both taken smaller-over-larger --
and it leaves a REASON CODE in `H'04E6F6` rather than only a shortfall: 1
for a break the length tests found, 2 for one the fallback at the bottom
found.

Three details are worth having down:

- **there are two length tables and they are not interchangeable.**
  `H'059EB6` is the plan's own length for the step; `H'059EAE` is what the
  wide arm compares against when it decides how far back to rewind. Using
  one where the original uses the other fails 22 cases in one place and
  none at all in another, which is the sort of asymmetry that makes a
  transcription error survive.
- **the turn has to be near pi, but not TOO near.** The arm only runs at
  all when `|turn - pi|` is inside `H'05EDFA`, and then it breaks the run
  if that same quantity is under a hundredth. A step that doubles back
  exactly is not a satin step.
- **the rewind is one step or two.** `H'04E6D6` starts at the step count
  less one and drops to less two if the length changed by more than 2.0 or
  by more than a factor of 0.6 -- and that 0.6 is compared as a SIGNED LONG
  against the float's bit pattern, not through the float comparison.

### The cases were seeding the cursor to zero

The first thirty-nine cases passed and measured almost nothing: probes put
the accept path at ZERO cases reached. Two seeding faults were behind it,
and the second is worth knowing about.

The first was ordinary: `H'04E6E2` defaulted to 1.0 against a plan length
of 10, so the length ratio came out at a tenth and broke the run before
anything interesting.

The second was not. The cases clear sixteen bytes of the turn table at
`H'05BDF6` -- and **the turn table's entry for block 1, pass 1 IS the
cursor**. `turn_ix()` is `(block << 3) + (pass << 2)`, which for (1, 1) is
twelve, and `H'05BDF6 + 12` is `H'05BE02`: the pass word itself. Clearing
the table after setting the cursor left the cursor at zero, so `blk_ix()`
was zero in every case and every table read pointed at entry 0. The seeder
now sets the cursor LAST and says why.

That overlap is in the firmware's own layout, not in the reconstruction --
both sides write it identically, so the comparison never saw it -- but it
means a real run of this arm on block 1 pass 1 scribbles its closing angle
over the cursor it is about to advance. It is written down here rather than
left as a surprise.

With both fixed, the accept path is reached by 24 cases, its closing block
by 22, the wide arm by 20, `offset_from_step` by 17 and the reason-2
fallback by 9.

### Fifty-six negative controls

| mutant | cases failed |
| --- | --- |
| the wide gate is the other way round | 100 |
| the curl's two arms are swapped | 65 |
| the running curl folds the wrong way | 64 |
| the wide gate measures from 2*pi | 63 |
| the curl's second arm tests the other sign | 55 |
| the wide length is measured to the wrong point | 49 |
| the wide turn window is inverted | 49 |
| the satin answer word is not cleared | 44 |
| the rewind starts two back | 43 |
| the E70A gate does not raise the flag | 41 |
| the wide gate is not made absolute | 36 |
| the hundredth test is inverted | 36 |
| the hundredth is a tenth | 32 |
| the run counter is not advanced | 32 |
| the history is not shifted | 32 |
| the point is not carried forward | 32 |
| the step counter keeps its own value | 32 |
| the flag table is not set | 32 |
| the satin answer is one, not H'FFFF | 28 |
| the running curl uses the plan angle the other way | 11 |
| the curl decision is inverted | 9 |
| the curl flag is not cleared | 9 |
| the curl's first arm tests the other sign | 9 |
| the curl seed's two angles are swapped | 8 |
| the previous index is not one back | 6 |
| the H'220B20 coordinates are swapped | 6 |
| the rewind uses the plan table | 5 |
| the two E70A gates are ORed | 5 |
| the wide shortfall uses the step counter | 5 |
| the length ratio is taken the wrong way | 4 |
| the length ratio uses the rewind table | 4 |
| the fallback's ratio is the other way | 4 |
| the wide closing angle is not made absolute | 3 |
| the curl seed folds by 2*pi | 2 |
| the length ratio test is > | 2 |
| the length difference test is >= | 2 |
| the answer word is not tested | 2 |
| the satin closing test is > | 2 |
| the rewind's bound is a tenth | 2 |
| the wide flag table is set, not cleared | 2 |
| the fallback reason is one, not two | 2 |
| the wide gate is >= | 1 |
| the length difference is not made absolute | 1 |
| the angle window's second end is dropped | 1 |
| the angle window's angle is not wrapped | 1 |
| the carried angle comes from E724 | 1 |
| the wide closing test is >= | 1 |
| the wide turn window's low end is > | 1 |
| the previous index's two halves are swapped | 1 |
| the hundredth test is > | **0** |
| the angle window's two angles are swapped | **0** |
| the rewind is one step, never two | **0** |
| the rewind ratio bound is 0.5 | **0** |
| the rewind ratio is compared as a float | **0** |
| the wide closing angle's ends are swapped | **0** |
| the fallback compares the plan table | **0** |

**Forty-nine of the fifty-six fail cases**, re-measured against the
1,028-case suite. Four of the seven zeros are withdrawn rather than counted
as gaps, because they are equivalent and not uncovered:

- *the angle window's two angles are swapped* -- the window `(K, 2*pi-K)`
  is symmetric about pi, and swapping the operands gives `2*pi-f04` once
  the wrap has run, which is inside the window exactly when `f04` is.
- *the hundredth test is >* -- equality would need a widened FLOAT to equal
  the double `H'3F847AE1_47AE147B` exactly. A float widened to a double has
  twenty-nine zero bits at the bottom and that constant does not.
- *the rewind ratio is compared as a float* -- the right-hand operand is
  0.6, whose sign bit is clear, so `fp_cmp` takes its signed-integer arm
  for every left operand. It IS the `(s32)` comparison the original makes.
- *the wide closing angle's ends are swapped* -- the difference is masked
  to its magnitude on the next line, and float subtraction is antisymmetric.

### Three the cases still cannot decide

| mutant | what it would take |
| --- | --- |
| the fallback compares the plan table | the reason-2 fallback reached with the two length tables holding different values |
| the rewind is one step, never two | `H'04E6D6` observable, which needs the wide arm to reach its shortfall AND the rewind to have taken the two-step branch |
| the rewind ratio bound is 0.5 | a rewind ratio between 0.5 and 0.6 |

A fourth, `the answer word is not tested`, was settled by rebuilding
`H'2269AA`. The three left turn on `H'04E6D6`, which is read on exactly one
path out of the wide arm, or on the reason-2 fallback.


## The curvature check (`app_outline.c`)

| | | |
| --- | --- | --- |
| `H'2269AA` | `curve_check` | is the curvature still in band? |

Both arms above call this immediately before the test that reads
`H'04E736` -- **and it writes `H'04E736` on the way past**. That is why no
case could control that test while this was native, and it is the whole
reason for doing it: 115 instructions unblocked one gap in each of the two
routines above.

It keeps a three-deep curvature history in `H'04E72E`, `H'04E732` and
`H'04E736`, shifts it down by one on the way out, and answers `H'FFFF` when
the newest value falls outside the band `H'05EE4A` and `H'05EE4E` scale out
of the one before it. The two arms are NOT symmetric: with `H'04E6A2` set
it measures BACKWARDS through the two points behind and flags outright;
with it clear it measures FORWARDS through the next point and flags only if
the turn at `H'04E700` is ALSO more than `H'05EE5E` from pi -- with two
further bounds, `H'05EE56` and `H'05EE5A`, that can send an out-of-band
value into an AVERAGING step instead.

Both out-of-band exits return WITHOUT shifting the history; the averaging
step and every early bail shift it. The two comparisons against 7000.0 are
exact equality on the bit pattern -- `BEQ` after `CMP.L` -- not the
signed-magnitude test the rest of this block uses for that constant.

### The first cases gave it nothing to measure

Twenty-nine cases passed and eleven mutants failed nothing, because every
one handed `offset_from_step` three COLLINEAR points: `H'04E736` came back at zero
and every band test below it compared zero with zero. An arc through
(0,0), (10,5), (20,0) took the gaps from eleven to five. **That is the
third time in this block that a reasonable-looking default measured
nothing** -- after `stitch_place`'s identical points and `outline_step`'s
turning next step.

### Thirty-six negative controls, and none left undecided

Against the 1,028-case suite:

| mutant | cases failed |
| --- | --- |
| the two arms are swapped | 163 |
| the history shift goes the wrong way | 141 |
| the history shift skips the middle | 138 |
| the answer word is not cleared | 36 |
| the forward history test is >= | 23 |
| the backward break also shifts | 20 |
| the backward arm's two tests are ANDed | 20 |
| the backward band's high test is < | 16 |
| the forward arms are ANDed | 16 |
| the out-of-band forward exit shifts | 16 |
| the turn is measured from 2*pi | 14 |
| the H'220B20 arguments are the forward arm's | 13 |
| the backward call's ER6 is the next point | 9 |
| the backward band's low test is > | 8 |
| the newest curvature is not cleared | 6 |
| the average is not halved | 5 |
| the average subtracts | 5 |
| the two forward guards are swapped | 4 |
| the backward band's two settings are swapped | 3 |
| the average uses the older history | 3 |
| the run gate is three | 2 |
| the backward history is read unsigned | 2 |
| the forward arm ignores E70A | 2 |
| the EE5A guard is dropped | 2 |
| the turn test is not made absolute | 2 |
| the run gate is unsigned | 1 |
| the backward arm's far test is signed | 1 |
| the backward arm reads the other point | 1 |
| the backward history test is >= | 1 |
| the backward band scales the wrong history | 1 |
| the forward arm's far test reads the other point | 1 |
| the forward band's low test is >= | 1 |
| the EE5A guard is >= | 1 |
| the EE56 guard is dropped | 1 |
| the EE56 guard is > | 1 |
| the turn test is >= | 1 |

**All thirty-six fail cases.** This is the only routine in the block
with no undecided mutant and nothing withdrawn.

### And the band edges wanted a flat step, not a rebuild

The five that were left all wanted a curvature exactly ON a band edge, and
the arc geometry above cannot produce one: it measures 8.9442719, and no
seedable setting multiplies the history to exactly that.

**The answer was not to rebuild anything. It was to pick a step along the
x axis.** The heading of such a step is zero, the tangent of zero is zero,
the scale is `sqrt(0*0 + 1)` = 1, and the offset is the measured point's y
EXACTLY. With `H'04E736` pinned at 4.0 every one of the band tests can be
put on its edge, and seven cases do it: four on the backward arm -- one of
them splitting the two history slots so the arm that scales the wrong one
can be seen doing it -- and three on the forward arm.

That is worth being blunt about, because the previous entry in this file
said those five were blocked on `H'220B20` being native. **They were not.**
They were blocked on nobody having noticed that one heading makes the whole
measurement exact, and they could have been closed at any point in the last
four rounds. Rebuilding `H'220B20` is worth doing on its own merits -- it
is 33 instructions with 31 negative controls of its own, above -- but it
did not close these.



## The hub's fourth arm (`app_arm.c`)

| | | |
| --- | --- | --- |
| `H'220BB0` | `plan_arm` | which of the two below runs |
| `H'22B854` | `plan_sweep` | walk one design's plan, watching the angles |
| `H'21EE46` | `plan_blocks` | walk the DESIGN LIST, grouping what is close |

The last of the four arms `frame_hub` dispatches a step to, and the largest
single thing rebuilt in this project: 853 instructions across the two
bodies, plus the forty-three that choose between them.

`plan_arm` does nothing but choose. With `H'04E69E` set it calls the sweep
and then, if `H'04E6A6` came back clear, raises `H'05ECF6` and hands the
step count to `H'22952A`; with `H'04E69E` clear it calls `plan_blocks`
instead. Both arms get the same three things -- the caller's step count, a
scratch word of `plan_arm`'s own, and the caller's answer word -- but they
take them differently: the sweep gets the scratch word's ADDRESS and the
other word's VALUE, and `plan_blocks` gets the other word's ADDRESS.

`plan_sweep` walks the plan cursor one step at a time from `H'05BE02` and
`H'05BE04`, copying each step's span into `H'04E73A` as it goes, counting
the curled steps per pass, and stopping when the closing angle at
`H'05BDFE` falls inside the band `H'05EE3E` sets either side of pi. It
hands each run it settles on to `H'22180A` and then picks up where that run
ended. Two ratios decided before it starts -- each pass's entry in
`H'058748` over the step count -- send it down one of three roads: too wide
for either and it gives up at once, too narrow for either and it goes to
`H'22C32C` instead, and anything else walks.

`plan_blocks` works one level up. `H'05BE08` is the design index and
`H'05ECEA` the last one; the table at `H'05DD44` holds two words per
design. It groups neighbouring designs that are both short -- no more than
one step in either pass -- and far enough apart to be worth joining, hands
each group to `H'21E7EA`, and drops into `plan_sweep` for a group that runs
past two designs.

`H'22180A` is `curve_fit`, `H'22C32C` is `narrow_fit` and `H'21E7EA` is
`group_commit` -- see their sections above. `H'21F682`, which builds the
design list, is `plan_list` -- see the section below.

### The stack pointer moves under the frame reads

Two of the frame accesses in `plan_sweep` happen with a PUSH still in
flight, so the same `@(disp,ER7)` means a different local:

    H'22B8AE  MOV.W R5,@(H'002A:16,ER7)    SP at the frame base -> H'2A
    H'22B9A8  MOV.W R5,@(H'002A:16,ER7)    SP four bytes lower  -> H'26

The first is the block cursor saved on the way in; the second is the pass
table's word, kept for the "is there anything to sweep at all" test four
instructions later. **Reading both as H'2A gives a routine that overwrites
the saved cursor with a table word and then reads an uninitialised frame
slot** -- which is exactly what the first draft of this file did, and it
went in with a paragraph calling the uninitialised read a firmware bug.
The comparison caught it on the first run: the rebuild put a 1 into
`H'05BE04` where the original left it alone.

The same trap is in the `H'22C32C` call, where six pushes shift five reads
by up to 34 bytes, and in all four `H'22180A` calls.

### A missing clobber, and the tool that found it

`H'22180A` takes four stacked longwords and a word; `H'22C32C` takes a word
and five longwords. Both needed new thunks, and both thunks use ER2 to
carry each argument from the array to the stack -- **and the first version
did not declare ER2 clobbered.** (`H'22C32C`'s thunk has since been retired:
that routine is now `narrow_fit` and `plan_sweep` calls it directly.)

GCC had put `&REG16(H'05BE04)` in ER2 across the call, so the store that
restores the block cursor after each run went to the argument array
instead. Twenty-six cases: six passed. The symptom said nothing useful --
the two sides agreed on every call and every argument, and diverged only
inside 600 instructions of `H'22180A` -- so `tool/write_diff.dart` came out
of it: it runs both images and prints the first memory write where the two
disagree, with the PC that made it. It pointed straight at

      > 130  orig pc=H'22BCE4 H'05BE04=00    rebuild pc=H'24836A H'05BE02=00

-- the original restoring the block cursor, the rebuild already two
instructions past it. `nat_stk6l` had had ER2 in its clobber list all
along; the two new thunks did not.

### The cases measured almost nothing, twice

`plan_blocks` passed eighteen cases at the first attempt and four probes
said the routine was barely running:

| probe | cases failed |
| --- | --- |
| the design loop never runs | 15 |
| the group walk never runs | **0** |
| the second plan_index is skipped | **0** |
| plan_sweep is never reached | **0** |

Two things were wrong, and both are the same mistake in different clothes:

- **the tables the routine copies were all zero**, so copying them was
  invisible. `H'059EB6` and `H'04E73A` now get distinct values.
- **`H'21F682` BUILDS the design list.** Seeding `H'05DD44` and `H'05ECEA`
  is pointless -- the call at the top of `plan_blocks` overwrites both. It
  builds them from the length table at `H'0548BA` and the flag table at
  `H'056800`, and those are what a case has to vary. With the flag table
  set the widest case goes from 32,000 steps to 1.5 million and writes
  3,659 bytes instead of 46.

**That is the fifth time in this block that a reasonable-looking default
measured nothing**, after `stitch_place`'s identical points,
`outline_step`'s turning next step, `curve_check`'s collinear points and
its arc that could not land on a band edge.

### A hundred and eight negative controls, over two rounds

Against the 1,232-case suite -- re-measured after `plan_list` went in, and
not one control changed sides. The first round killed seventy; a second
round of cases aimed at what it left closed eight more and reopened
nothing.

For `plan_sweep`:

| mutant | cases failed |
| --- | --- |
| the cursors are not put back | 48 |
| the ratio divides the other way | 48 |
| the loop back test is >= | 45 |
| the curl test is inverted | 42 |
| the scale loop runs five times | 42 |
| the scales are set to zero | 42 |
| the six scales are not set | 42 |
| the run gate is two | 41 |
| the run's end is its start | 38 |
| the next run starts where the last ended | 37 |
| an odd run gives a step back too | 36 |
| the finish does not raise the flag | 18 |
| the E73A store is indexed by the block | 15 |
| the cursor goes backwards | 15 |
| the sweep starts on block one | 15 |
| the sweep starts on the first pass | 15 |
| the loop back does not put the cursors back | 12 |
| the E73A source drops the block | 11 |
| the cursor snapshots are swapped | 11 |
| the step test is > | 11 |
| the run gate is four | 9 |
| the narrow test uses the wide setting | 8 |
| the clamp is not applied | 6 |
| the cursors go back whatever H'04E6A6 says | 5 |
| the band's high edge is not folded | 2 |
| the band's low test is <= | 2 |
| the empty test is ORed | 2 |
| the finish hands over the run, not the count | 2 |
| the narrow test is ANDed | 2 |
| the second ratio uses the first pass | 2 |
| an even run keeps its last step | 1 |
| the angle is not made absolute | 1 |
| the band's high test is > | 1 |
| the empty test looks at one pass | 1 |
| the give-back does not step the count down | 1 |
| the kept table word is the second pass's | 1 |
| the parity test is against three | 1 |
| the wide test is >= | 1 |
| the wide test is ORed | 1 |
| the clamp flag is raised either way | **0** |
| the counters are not cleared | **0** |
| the curl counter is not advanced | **0** |
| the cursors are not saved | **0** |
| the empty exit's phase is four | **0** |
| the half count is not halved | **0** |
| the half count rounds up | **0** |
| the narrow arm's answer is not tested for negative | **0** |
| the retry arm is not taken | **0** |
| the retry does not halve | **0** |
| the retry flag is set on three | **0** |
| the retry is dropped | **0** |
| the saved cursors are swapped | **0** |
| the two-pi test is >= | **0** |

For `plan_arm`:

| mutant | cases failed |
| --- | --- |
| the two arms are swapped | 11 |
| the follow-up test is inverted | 6 |
| the sweep starts at zero | 6 |
| the sweep gets the other word | 3 |
| H'22952A gets the pointer, not the count | 1 |
| H'22952A is not called | 1 |
| the answer word is not cleared | **0** |

For `plan_blocks`:

| mutant | cases failed |
| --- | --- |
| the pass flag starts clear | 39 |
| the tail flag is raised either way | 37 |
| the E73A store is indexed by the block | 32 |
| the first index's two outputs are swapped | 32 |
| the list end test is >= | 31 |
| the design index starts one higher | 25 |
| the first index uses the second table | 25 |
| the half-count test is >= | 18 |
| the two gap points are the same | 17 |
| the group's end is where it stopped | 12 |
| the drop into the sweep does not mark it | 11 |
| the group length gate is three | 11 |
| the mark is not cleared after the sweep | 11 |
| the next design does not move on | 11 |
| the sweep's count is the group's start | 11 |
| the sweep's spare word is the answer word | 11 |
| the sweep's start is the count | 11 |
| the pass flag is never cleared | 8 |
| the pass-flag test is >= | 8 |
| the pass-flag test is on the wrong table | 8 |
| the short test does not gate the group | 6 |
| the short test is ORed | 6 |
| the group walk starts one later | 4 |
| the group's start is always reset | 4 |
| the hand-over does not move on | 4 |
| the hand-over picks the wrong table | 4 |
| the short bound is two | 4 |
| the hand-over does not raise H'05ED00 | 3 |
| the group walk's two tests are swapped | 2 |
| the group length gate is >= | 1 |
| the group walk's bound is two | 1 |
| the group's start is never reset | 1 |
| the tail flag is not raised | 1 |
| the first design's span is measured too | **0** |
| the gap's high bound is dropped | **0** |
| the gap's high test is < | **0** |
| the gap's low test is >= | **0** |
| the gap's x and y are swapped | **0** |
| the group walk ignores the pass flag | **0** |
| the hand-over's fallback is dropped | **0** |
| the hand-over's guard is >= | **0** |
| the next design's step does not move on | **0** |
| the not-grouped counter is ANDed | **0** |
| the not-grouped counter never moves | **0** |
| the outer end test is > | **0** |
| the pass-flag test runs every design | **0** |
| the second span is measured either way | **0** |
| the upper gap bound is four, not eight | **0** |

**Seventy-eight of the hundred and eight fail cases.**

Three of the zeros are withdrawn as equivalent rather than counted, and two
of them are things THE ORIGINAL COMPUTES AND NEVER USES:

- *the counters are not cleared* and *the curl counter is not advanced* --
  the per-pass counters at frame `H'00` and `H'02` are cleared, incremented
  for every curled step, cleared again after every run, and **never read**.
  Neither offset appears as a load anywhere in `H'22B854`; the only read
  of either is the one the increment makes of itself. It is a dead
  computation in the firmware, and no case can see it.
- *the empty exit's phase is four* -- the phase is set and then `finish`
  and `done` both run without reading it; `H'22BE9C` clears it, and the
  register it lives in is popped back on the way out.
- *the gap's x and y are swapped* -- `step_length` squares the two
  differences and adds them, and `fp_add_sub` puts the larger magnitude
  first before it does anything, so swapping which difference is which
  gives the same sum.

### Twenty-six the cases cannot decide

That is the thinnest coverage in the tree, and it is worth being plain
about why rather than listing it: **almost all of it sits behind the four
routines this arm drives.** A case can seed what goes INTO `H'22180A`,
`H'22C32C`, `H'21F682` and `H'21E7EA`; it cannot choose what comes back.
(All four are C now -- `curve_fit`, `narrow_fit`, `plan_list` and
`group_commit` -- but these controls were measured while they were native
and have not been re-run; rebuilding the callees is what let their own
sections close the analogous gaps, so several of these may now be
decidable.)

- *the cursors are not saved*, *the saved cursors are swapped* -- the
  restore only runs when `H'04E6A6` is clear on the way out, and every
  case that reaches it has had `H'22180A` set it. Forcing the restore DOES
  fail cases, which is how that is known.
- *the half count is not halved*, *rounds up*, and the four *retry*
  mutants -- the half count goes only to `H'22C32C`, and the retry turns on
  that routine answering two or three. No case has made it do either.
- *the narrow arm's answer is not tested for negative* -- the same, for a
  negative answer.
- *the clamp flag is raised either way* -- the flag is read inside
  `H'22180A` (at `H'221E5A`), and no case has made that read matter.
- *the two-pi test is >=* -- a case puts an angle of exactly the seeded
  2*pi where the test should read it, and it decides nothing. **Why is not
  established**; it may be that the run gate stops the sweep before that
  step, but that has not been checked.
- the fourteen `plan_blocks` gaps -- the design list is built from the
  length and flag tables, so the spans, the gap and the pass flag are all
  whatever those tables make. The gap bounds want a gap of exactly 1.0 and
  8.0, and the lists the cases build do not land there.
- *the answer word is not cleared* -- every path writes that word again
  before anything reads it, but not provably so: two of the writers are
  native.

~~That is the argument for doing `H'21F682` next rather than
`H'223DD4`.~~ **That argument was wrong.** `H'21F682` is rebuilt now, as
`plan_list`, and not one of these twenty-six changed sides: the whole arm
set was re-run against the final cases to check. The list is built from
the length and flag tables whichever image builds it, so making it C did
not let a case set it -- which is what the argument assumed. It is the
same mistake as the one corrected under `curve_check`: a gap put down to a
routine being native, when what it wanted was a case nobody had written.

### The design list

| | | |
| --- | --- | --- |
| `H'21F682` | `plan_list` | builds the list `plan_blocks` walks |

The routine the arm above could not be tested past while it was native:
it BUILDS the design list, so no case could set the list `plan_blocks`
walks. It clears the two-pass table at `H'05DD44` -- a thousand entries of
two words -- and then asks `H'2277C8` for the plan one step at a time until
that routine answers a negative word. Each MARKED step (a non-zero word in
the flag table at `H'056800`) closes a design: the list cursor at
`H'05BE06`/`H'05BE08` moves on and the step count so far goes into the
table. On the way out the index it reached becomes `H'05ECEA`, the last
design.

It also produces `H'05ED04`, the gap bound `plan_blocks` groups against:
the mean span of the steps in the last long design that were more than
half the largest span seen -- or that largest span itself if no design was
long enough -- capped at a tenth of `H'05EEAC` and scaled by `H'05EE88`.
`H'2277C8`, which produces each step, is still the original's.

Two things are reproduced as they stand:

- **the span table is read the other way round.** At `H'21F996` it is
  `H'059EB6` + 8 * `H'05BE02` + 4 * `H'05BE04` -- pass and block swapped
  from every other reader in the tree, including this routine's own loop
  at `H'21FAD8`.
- **two frame words are read before anything writes them.** `H'1E` and
  `H'20` hold the previous step's cursor, and `H'21F902` reads them on the
  first step, when there is no previous step. This time the claim is not
  made by eye: every frame access was put through a script that tracks the
  stack pointer (the mistake in `plan_sweep` was exactly that kind), the
  only stores to either word are at `H'21F988` and `H'21F992`, and a probe
  that starts them at one instead of zero fails two cases -- so the read is
  reached, and under the harness the original finds zero there. What it
  finds on the machine is whatever `H'21EE46`'s frame left eighty bytes
  down; that is not something a case can show.

### What the first cases could not see

Three things, and none was a wrong answer:

- **the clear was invisible.** Two thousand words of zero written over
  zero change nothing, so the first cases wrote fourteen bytes each and a
  clear that ran one entry short or long would have passed. The table's
  head, a slice of its middle, its tail and the words just past it are now
  poisoned, and each case writes ninety.
- **the reversed index decided nothing** -- not because it does not
  matter, but because the running maximum SATURATES. The first span tables
  repeated every four entries, so whichever way round the table was read,
  the maximum came out at the table's peak. A ramp with no repeats and a
  cap too high to bite separates the two.
- **the second round made the arm above WORSE, and it was the seeder.**
  The two settings `plan_list` scales the gap bound by, `H'05EEAC` and
  `H'05EE88`, were added to the seeder every `plan_blocks` case shares, so
  every one of those cases moved its gap bound and took different paths.
  `plan_blocks` went from thirty-three controls failing cases to
  twenty-eight before a whole run showed it. The two now default to
  unseeded and only the `plan_list` cases set them; a diff of the
  generated cases confirmed that only the forty-seven `plan_blocks` cases
  moved, back to what they were.

### Sixty-one negative controls

Against the 1,232-case suite, over three rounds of cases -- the third put
every bound it has on an exact value, by seeding `H'04E7DA` at 0.0625 so
that ten and forty-five times it, and 2*pi less either, are all exact:

| mutant | cases failed |
| --- | --- |
| the list cursor starts at one | 97 |
| the list cursor starts on pass one | 97 |
| the marked test is inverted | 96 |
| the cap is a floor | 93 |
| the clear starts at entry zero | 92 |
| the end test is on zero | 92 |
| the step count goes in as the start | 87 &dagger; |
| the maximum is a minimum | 83 |
| the maximum is not kept | 83 |
| the finish's gate is >= | 81 |
| the cap is a tenth of ten | 74 |
| the cap is not applied | 74 |
| the last design is the list cursor's pass | 73 |
| the close-out does not advance | 71 |
| the list is not cleared | 71 |
| the clear runs one pass | 68 |
| the previous cursor is not remembered | 66 |
| a marked step does not advance the list | 55 |
| a marked step records the start, not the count | 55 |
| the remembered cursor is swapped | 55 |
| the w00 test is two | 55 |
| the short-turn arm ignores the flag | 50 |
| the clear runs 1001 entries | 45 |
| the clear runs 999 entries | 45 |
| the design start does not move on | 43 |
| the marked test reads the list cursor | 40 |
| the short-turn arm does not mark | 40 |
| the short-turn arm writes one, not two | 40 |
| the short-turn high edge is not folded | 39 |
| the close-out is unconditional | 26 |
| the start is not stepped back | 26 |
| the measuring starts one step earlier | 21 |
| the loop runs one long | 19 |
| the look-ahead flag starts clear | 18 |
| the long-design keep gate is one | 15 |
| the look-ahead scale is 45, not 10 | 8 |
| the mean is not divided | 8 |
| the sum is not accumulated | 8 |
| pass zero is not written as two | 6 |
| the count is not kept | 6 |
| the loop stops one early | 6 |
| the measured block rounds down | 5 |
| the measured pass is the block's parity | 5 |
| the measured span uses the other order | 5 |
| the short-turn scale is 10, not 45 | 4 |
| the gap bound is not scaled | 3 |
| the long-design keep gate is three | 3 |
| the kept count is the step count | 2 |
| the half-max test is >= | 1 |
| the look-ahead high test is <= | 1 |
| the look-ahead low test is >= | 1 |
| the short-turn low test is <= | 1 |
| the threshold is the whole maximum | 1 |
| the cursor starts from the start, not the step before | **0** |
| the gap bound is not cleared on the way in | **0** |
| the long-design gate is four | **0** |
| the long-design gate is two | **0** |
| the look-ahead test is >= | **0** |
| the look-ahead uses the real cursor | **0** |
| the look-ahead's cursor is swapped | **0** |
| the maximum test is > | **0** |

&dagger; Re-anchored when the call it mutates became `plan_step` instead of
a native call, and re-measured on the new anchor.

**Fifty-three of the sixty-one fail cases.** Three are withdrawn as equivalent, with the argument rather than the
count:

- *the long-design gate is two* and *the long-design gate is four* --
  the gate decides whether the measuring loop runs, but what the loop
  finds is KEPT only if it went round more than twice, which needs a
  design of at least five steps. At the lengths where the two gates
  disagree with the original -- two steps and three -- the loop goes
  round once, keeps nothing, and everything it touched is reset on the
  very next step.
- *the maximum test is >* -- `fp_cmp` answers "equal" only for identical
  bit patterns (both-positive compares the words, both-negative the
  magnitudes, mixed signs are never equal), so on a tie the original
  replaces the running maximum with a value that is bit-for-bit the one
  already there.

Five the cases cannot decide:

- *the cursor starts from the start, not the step before* and *the gap
  bound is not cleared on the way in* -- both values are overwritten
  before anything in `plan_list` reads them. What would decide either is
  whether `H'2277C8` reads them in between, and it is native.
- *the look-ahead test is >=*, *the look-ahead uses the real cursor* and
  *the look-ahead's cursor is swapped* -- the look-ahead's only effect is
  to clear `H'05ED24`, and once any step in the whole plan clears it, it
  stays clear. Cases with one in-band step in two and in four were meant
  to make WHICH step the look-ahead reads matter, and they did not. Why is
  not established.

### The next plan step

| | | |
| --- | --- | --- |
| `H'2277C8` | `plan_step` | the next plan step |

Seventy-seven instructions, and the last thing under `plan_list` that was
native. It produces the next step number one of two ways: STRAIGHT ON,
adding one, when `H'04E69E` is set, when its mode is one, or when
`H'05ED26` is set; otherwise FROM THE LIST at `H'05DD44`, through a pair of
words that act as a pass-and-design cursor into it. A step outside
1..count, or a design past `H'05ECEA`, ends the plan -- the answer word
goes to `H'FFFF` -- and a step that survives sets the plan cursor.

Three things, two of them mine:

- **I had the list test the wrong way round.** `H'22781C` is a `BEQ` to
  the list arm, so it is a CLEAR `H'05ED26` that sends the step to the
  list. Fourteen of the first twenty cases failed, and which fourteen said
  which test.
- **Then the cases were hollow.** The seeder had left `H'05ED26` set, so
  once the test was fixed every case named "list" went straight on -- the
  same fifty-one steps as the straight cases -- and measured nothing about
  the list. The seeder defaults it clear now.
- **From `plan_list` it always goes straight on.** `plan_list` passes mode
  one, so the two list-cursor pointers it hands over -- which are the SAME
  word, two frame offsets from two stack pointers landing on one slot --
  are never read. The list arm is for the routine's other two callers,
  `H'221C0E` under `H'22180A` and `H'226F66`, both still native.

### Twenty-five negative controls

Against the 1,293-case suite:

| mutant | cases failed |
| --- | --- |
| straight on does not step | 102 |
| mode is ignored | 92 |
| the cursor is never set | 87 |
| the cursor's halves are swapped | 83 |
| straight on steps two | 77 |
| a bad step still sets the cursor | 55 |
| the count test is >= | 46 |
| the list test is inverted (as first written) | 16 |
| the answer word is not cleared | 14 |
| the list is read one design on | 13 |
| the design half does not move on | 10 |
| the pass half goes back to two, not one | 10 |
| the pass half's test is two | 10 |
| the list entry's halves are swapped | 9 |
| H'04E69E is ignored | 7 |
| the pass half goes to one, not two | 5 |
| the zero test is dropped | 4 |
| the zero test is >= | 3 |
| the count test is unsigned | 2 |
| H'05ED26 is ignored | 1 |
| mode two goes straight on | 1 |
| the list end carries on | 1 |
| the list end does not answer | 1 |
| the list end test is >= | 1 |
| the list end test is unsigned | 1 |

**All twenty-five fail cases, nothing withdrawn, nothing undecided.** One
of them is the routine's first draft -- *the list test is inverted (as
first written)* -- kept in the set on purpose, so the mistake is a control
now rather than only a paragraph. *The count test is unsigned* failed
nothing until two cases put the step count at `H'8000` and `H'FFFF`, where
a signed test and an unsigned one disagree.

## Next

Re-measured after the card leaves went in, with `tool/_reach.dart` -- which
needed two fixes first, both worth knowing about:

- **its source path was stale.** It looked in `bernina_artista180/application`,
  which has not existed since the tree was split, so it crashed rather than
  reporting anything.
- **it counts an address as done if the source MENTIONS it**, which counts a
  native call site as done. The numbers below separate the two.

### Where it stands

From `main_dispatch`, following `BSR` and `JSR` only:

| | |
| --- | --- |
| routines reached | 139 |
| reached and never mentioned in the reconstruction | 59 |
| mentioned only as the target of a `nat*` call | 54 |
| of those, also in the 59 | 14 |
| **distinct routines still running as the original** | **99** |

And the caveat that has held all along: a routine reached only through a
jump table is not an edge in the call tree, so 139 is an UNDER-count.
`H'20545A` shows it plainly -- the closure walker says it reaches two
routines, because everything it does goes through a table.

### 1. Call sites into already-rebuilt code -- DONE, with two left on purpose

Nineteen call sites across fifteen routines, not the sixteen first counted:
the grep that found them required a `UL` suffix on the address, and
`app_dispatch.c` writes three of its calls without one. **Seventeen are
switched over**; the native call targets in the image went from 70 to 56.

A second pass, once every arm of `main_dispatch` and the whole link-command
subtree were C, found sixteen more routines still reached through thunks
though they had been rebuilt -- `link_command`, `sew_command`, `hoop_place`,
`hoop_nudge`, `settings_poll`, `slot_cmd_open` at five sites, the seven card
leaves under `slot_cmd_open`, and three small session helpers -- across
`app_dispatch.c`, `app_bringup.c`, `app_session.c`, `app_card.c`,
`app_transform.c` and `app_link.c`. Switching them took the count from 65 to
**48**; `descriptor_flush` had to become `u16` on the way, because the
original `H'218284` returns `stream_read_block`'s answer and `slot_cmd_open`
tests it. Seven of the 48 are the boot-ROM callback thunks in the prologue
(`H'20022A`..`H'200240`, `JMP @@H'04:8` and friends) and stay by design;
the two at `H'2013A4` stay by the register-leak argument above. That leaves
thirty-nine genuinely native routines, listed with sizes in the census the
pass was made from.

**And it found a red the frame suite could not see.** The `dispatch` spec
fails two cases, `mode-1` and `kind-1`, and had done so since the code
region was extended past `H'250000`: 1,077 bytes differ from `H'0208BC`,
which is `card_header_read`'s `dma_move(base, H'0208BC, H'448)` -- a copy
FROM the card window, and in those cases the window `H'021CB4` is
`H'250000`. `app_card.c`'s `CARD` and `app_cardleaf.c`'s `CARD0` are that
address: a firmware-fixed DATA window, 99.6% real card data on this dump,
read by `card_block_scan` and `flash_load_and_run`. The rebuilt code now
ends at `H'252795`, so 10,133 bytes of compiled C sit where the original
reads a card image, and the copy brings back machine code where it brought
back stitches. The extension's "the full suite stays green" was true of the
frame suite only; nothing in it reads `H'250000` as data. Above `H'250000`
on this dump there is no erased flash to move to -- `CARD1` at `H'260000`
is erased but is the second card window, and `H'270000` onward holds data
-- so the code-safe span is `H'231000`-`H'24FFFF`, 126,976 bytes, against
137,109 of code. Resolving that is a memory-map decision, recorded here
rather than made here.

**The decision, and the collision's footprint.** The decision taken was to
finish the C first and fit it to the board's real flash afterwards, once
that flash has been surveyed; so the code keeps growing past `H'250000`
for now, and the collision has a known footprint that a full run of all
twenty-six specs must be read against. Forty-eight cases in five specs
fail from it, all of them either seeding the window `H'021CB4` at
`H'250000` or scanning `CARD` directly: `dispatch` 2 (`mode-1`, `kind-1`),
`cardleaf` 10 (`card_page_load/block-end-carries-on` and the nine
`screen_frame_update` cases, which do not return), `geometry` 31
(`slot_read`, `slot_write`, `slot_header_write`, `session_prepare`,
`card_header_read` and their kin), `stream` 3 (`dma_move/zero`,
`dma_move_copy/zero`, `region_clear/dmac`), and `card` 2
(`card_merge/card-empty` and `card-one-marker`). The last two are the
layout-dependent kind: `card_merge` scans `CARD` with `card_block_scan`,
and whether a scan of machine code happens to look like an empty card
depends on which bytes the linker put at `H'250000` that day -- they
passed at commit 78e978a and fail now with nothing about `card_merge`
changed. A worktree build of 78e978a run against the same five specs gives
the same counts for the other four, which is how the footprint was
separated from the batch that surfaced it. Every other spec is green.

The footprint moved once more with the six-routine batch after it: `stream`
went to 4 with `hoop_chain_free/high-slot`, whose window is `H'250000`
and whose erase lands on `H'25114A`-`H'2511A8`, inside the rebuilt code --
the same layout-dependent kind as `card_merge`. So the footprint to read a
full run against is forty-nine: `dispatch` 2, `cardleaf` 10, `geometry`
31, `stream` 4, `card` 2. That same run also showed `dispatch` at 4, and
those two were NOT the collision: the H'12 and H'13 passes stub the
original's `motion_reset` by address and the freshly rebuilt `calibrate_x`
/ `calibrate_y` went round the stub -- see the six-routine section for
the symbol-addressed seed that fixed it. The rule stands: a failure
outside the footprint is a regression until shown otherwise.

With the step cursor's reader the layout-dependent members moved again:
`stream` at 6, the two `stream_put_design` cases joining -- both are
handed `H'250010`, a pointer into the window, and copy code bytes where
they copied a design. So the `stream` count is between 3 and 6 by layout
(`dma_move/zero`, `dma_move_copy/zero`, `region_clear/dmac` always;
`hoop_chain_free/high-slot`, `stream_put_design/plain` and
`terminator-first` as the bytes fall), `card` 0 or 2, `geometry` 31 or
32 (a thirty-second window case joined with the link-position batch;
every one of the thirty-two seeds `H'021CB4` at `H'250000`), and the
fixed core is `dispatch` 2, `cardleaf` 10. Every name in that list is a
routine handed the window or the card as an address; nothing else belongs
in it.

Two were kept native long after both were C, and both are `app_dispatch.c`
at `H'2013A4`: `H'209EEE` (`design_prepare`) and `H'209C02`
(`screen_needs_redraw`). **`H'209C02` answers in R6L and never touches
R6H** on the path that leaves first, so the WORD in ER6 after it is half
its answer and half whatever the previous call left there -- `H'209EEE`'s
leftover -- and it was thought the caller stored that word into
`H'028E96`. It does not: the main-loop cases showed (below, "the word
stored at `H'2013CA`") that what lands there is `H'212F68`'s answer, and
the caller reads no more than R6L of `H'209C02`'s. So the leak between the
two never reaches memory, and the pair is called as C like everything
else. The two `req-d9` cases of the main-loop spec run the switched site;
inverting the redraw test or answering zero fails both. (Handing
`design_prepare` a 1 instead of the 0 the original loads does not: under
those seeds the scan finds nothing for the mode to size. `design_prepare`'s
own cases cover its argument.) This was the fourth register leak found and
the first that ran BETWEEN two routines rather than inside one.

### What the switch found

**`panel_state_update` was written as `void` and is not.** It answers 1 when
the panel switch moved and 0 otherwise, and `main_dispatch` uses that to
raise `H'FFFDB3`. It went four turns unchecked, because the comparison sees
the bytes a routine changed and a spec that names no result register never
looks at one. It now returns `u8`, its cases name `r6l`, and making it
answer 0 always fails thirteen of them.

That is the general lesson: **a rebuilt routine's answer is only verified if
its spec asks for it.** Worth a sweep of the other specs for routines whose
declaration returns a value but whose cases name no result.

### What the switch did not prove -- and the spec that now does

No stub rotted when the call sites were switched -- the first turn in six --
and the tree stayed green. But green was weaker than it looked: a marker
planted at the top of each switched callee, run against the CALLER's spec,
showed that of four checked only `app_sci.c` reached its switched line.
`app_dispatch.c`, where most of these call sites live, **had no spec at
all**.

## One pass of the main loop (`dispatch_routines.json`)

`H'20112A` never returns -- `H'2017F2` is `BRA` to its own top -- so a
call-and-compare of it never comes back on either side. The reconstruction
now has `main_dispatch_pass` for one pass with the loop in `main_dispatch`
above it, which is the same program, and every case seeds `RTS` over those
four bytes so the original does one pass too. A pass costs about four
million steps.

Eighty-three cases: the link/download mode word, the stitch arms, each
one-shot request flag, the eleven keys of the `H'0203DC` table, the
fourteen-entry `H'FFFEE6` table, the closing block and the `H'2016CA` chain.

### It found a real bug in the first run

**The word stored at `H'2013CA` is not what `H'209C02` answered.** Only R6L
is tested, and `H'212F68` runs BETWEEN that test and the two stores -- so
what lands in `H'028E96` and `H'0205A4` is whatever `H'212F68` left in R6.
The transcription had `res` there, which is what reading the source
suggests, and the pass stored the redraw flag instead. This is the fifth
register leak in the reconstruction and the first found by a caller's cases
rather than by reading.

### And it found the spec's own gap first

The first version of these cases left `H'FFFEE5` clear. `H'2011D0` tests it
before anything else and jumps clear over every request flag -- so not one
of the `req-*` or `dc-*` cases reached its handler. A marker in `stitch_step`
showed the pass never got there. Every one of them sets it now, and the
`H'0203D9` case is what caught the bug above.

### What it cannot reach

- ~~`H'0203DC` = `H'12` and `H'13`~~ **-- done, with a stub and a cost.**
  Both handlers are three rounds of "set a distance, plan the move, start
  it, wait for the motor to stop", and the wait spins until `H'FFFED2` and
  `H'FFFED3` are both at or below one. What puts them at 2 is
  `motion_reset`'s `plan_axis`, and only the ITU interrupt brings them down.
  Seeding the counters clear does not help -- the handler sets its own
  distance and plans the move before it waits.

  So `motion_reset` gets an `RTS` for those two cases. Both images reach it
  natively, because `H'210CFA` is not rebuilt, so the stub covers both.

  **What that costs:** the three moves plan nothing, so the two cases check
  that the `H'0203DC` key reaches the right handler and that the rest of the
  pass matches -- not what the moves do. `motor_routines.json` is where
  `motion_reset` is checked, in 165 cases of its own. Sending `H'12` to
  `H'13`'s handler fails a case, and so does dropping `H'13`'s flag clear.

  There is no case with the counters already set: the stub stops
  `motion_reset` raising them, but a seeded 2 stays 2 and the wait still
  cannot end. And the stub will rot if `H'210CFA` is ever rebuilt -- the C
  would call the C `motion_reset` and go round it. That has now happened
  four times with other stubs, and here there is no address below to move it
  to, because what cannot happen is an interrupt.
- ~~`H'0203DB`~~ **-- found and fixed. The missing byte is `H'028244`.**
  `design_transform` reaches `H'21BE3A` when the design's attribute byte is
  set, and `H'21BE3A` gives up early -- raising `H'FFFED4` bit 12 -- only
  when that count is above `H'15`. At or below it goes on into the card and
  does not come back, on either side. The loop's baseline never seeded it,
  so it was whatever the dump held. Eight cases now: requests 1 to 3, two
  that are out of range, the count at `H'16` and at `H'40`, and one with the
  attribute byte clear, which is the arm that never reaches `H'21BE3A`.

  **Request 2 needed one thing more.** It is the request that draws, and
  with the fourteen-byte design the other cases use it runs past three
  hundred million steps on BOTH sides -- so it is the design's content, not
  the reconstruction. Nothing writes over the design while it runs, so it is
  not the drawing buffer overrunning into it, which was the first guess;
  what the real cause is has not been established. A design that is only its
  terminator, which `transform_routines.json` uses for the same reason,
  completes in five million, and that is what its case seeds.

  A marker in `design_transform` shows six of these cases now reach its body
  through the loop. Before them, nothing did.
- ~~`H'0206AE` = 4~~ **-- done, by splitting what the stub records.**
  The card-detect probe at `H'20D876` writes `H'1234AC` into a four-byte
  STACK temporary, hands the flash driver that temporary's address as a 64K
  source, and reads the first longword back from `H'DF0000` to decide
  whether a card is there. The source is a stack address and two stacks
  never agree, which is why it had no case anywhere.

  The recording stub used to sum the page and the source into one longword,
  so excluding the unusable half meant excluding both. It now keeps them
  apart -- `H'0204F4` for the pages, `H'0204F8` for the sources -- and the
  case excludes only `H'0204F8`. **Which page the probe wrote is still
  compared**; only the address it read from is not. Removing the exclusion
  fails the case, and widening it to cover the page as well gains nothing,
  so it is both needed and minimal.

### 2. The `H'22D228` screen block -- 35 of the 59

`screen_frame_update` is rebuilt, and so are the move planner under it
(`app_move.c`), all four of its direct callees (`app_frame.c`), the step
cursor they share (`app_step.c`), the hub (`app_hub.c`: `H'22D3F8`), the
path smoother (`app_smooth.c`: `H'224398`), the small geometry everything
above leans on (`app_geom.c`: `H'223B32`, `H'220A14`, `H'2281F6`,
`H'22F268`, `H'2276EE`, `H'22F82C`, `H'22F48C`, `H'220A8A`, `H'220B20`) and the whole
of the step's direction (`app_angle.c`: `H'21E404`, `H'22F1FC`,
`H'22F8F4`) and the stitch placer (`app_place.c`: `H'22AC02`) and the
outline step, the satin step and the curvature check (`app_outline.c`:
`H'2225FE`, `H'225F4A`, `H'2269AA`) and the hub's fourth arm
(`app_arm.c`: `H'220BB0`, `H'22B854`, `H'21EE46`, `H'21F682`,
`H'2277C8`), and the hub's own arm choosers (`app_hub.c`: `H'223DD4`,
`H'2259D6`). See the caveats in those sections:
`outline_step` and `satin_step` still have the thinnest negative controls
in the tree.

The instruction total that used to stand here -- "about 9,875 of the
block's 9,950" -- has been dropped rather than updated. Nothing in this
file records how it was derived, and it does not reconcile with the table
below it, which lists well over two thousand instructions still native.
The table is the honest measure; the total was not.

**Nothing under the whole screen block is native any more**, down to the
double compare `H'2010AC` -- which stays original on purpose, because its
answer is only in the CCR.

**The hub's fourth arm now drives NOTHING natively at all -- not one
instruction** -- its three big routines are `curve_fit`, `narrow_fit` and
`group_commit` and its two emit leaves are `join_offsets` and `rail_emit`;
`frame_hub` itself reaches nothing native (`pass_mode`); and with the sine
and cosine `H'22F258` / `H'22F8E0` and their shared core `H'22FB94` rebuilt
as `fp_sin` / `fp_cos` (`app_trig.c`), the frame transform reaches nothing
native either. The path smoother's own leaf `H'229790` is `curve_emit`
(`app_curve.c`) now, the last routine of any size that was native under the
screen block. Nothing under `plan_list`, `plan_blocks`, the hub, the frame
transform or the smoother is native any more.

~~Fix the mutation harness~~ **-- done.** The object-deletion fix is in
`tool/run_mutants` and every table in this file has been re-measured with
it; nothing in the conclusions changed. `app_outline.c`'s table is no
longer withheld, and its twenty-six undecided mutants are the thinnest
coverage in the tree.

~~`H'2269AA`~~ **-- done**, as `curve_check`. It settled one gap in each
of the two arms above.

~~`H'220B20`~~ **-- done**, as `offset_from_step`, together with
`H'220A8A` under it as `offset_from_line`. Thirty-one negative controls
between them, thirty of which fail cases. It did NOT close the
`curve_check` gaps it was billed as closing -- a flat step did that, and
could have done it four rounds ago; see that section.

~~`H'22F48C`~~ **-- done**, as `fp_tan`. **Nothing under the outline arm,
the satin arm or the curvature check is native any more.** Forty-four
negative controls, and it turned out to stand entirely on `app_double.c`,
which was already finished -- so the 267 instructions came out as ninety
lines of C that call nothing new.

~~`H'22B854` and `H'21EE46`~~ **-- done**, as `plan_sweep` and
`plan_blocks`, together with `H'220BB0` above them as `plan_arm`. That is
the last of the hub's four arms. See that section for what it cost: a
stack-pointer misreading, a missing clobber and two rounds of cases that
measured nothing.

~~`H'21F682`~~ **-- done**, as `plan_list`. See that section.

~~`H'2277C8` and `H'223DD4`~~ **-- done**, as `plan_step` and
`step_classify`. `H'223DD4` was the last of the three from the original
list. `H'2277C8` was recommended above on the grounds that it decides
whether `w00` ever reaches three; it does, but from `plan_list` it always
takes its straight-on arm, so rebuilding it could not have changed what
`plan_list`'s cases reach -- and it did not. See its section.

~~`H'2259D6`~~ **-- done**, as `step_place`. With it, ALL four of the
hub's step arms are C -- `outline_step`, `satin_step`, `step_classify` and
`step_place`. See that section for the twelve controls it could not pin.

~~`H'22952A`~~ **-- done**, as `step_plot`: the straight-plot walk both
the hub and `plan_arm` reach. Its previous-point and distance strand is
dead in the original, which is why five of its controls are equivalent.

With it, **the hub reaches nothing at the step level that is still
native** -- all four arms and both straight-plot entries are C. The hub's
fourth arm drives nothing native, `frame_hub` reaches nothing native
(`pass_mode`), and the frame transform's sine and cosine are C
(`fp_sin` / `fp_cos` over `app_trig.c`). And with the path smoother's leaf
`H'229790` rebuilt as `curve_emit` (`app_curve.c`), nothing of any size is
native under the screen block at all.

Across nine rounds the gaps went from forty-five to **four** over a
mutant set that grew from 131 to 1330, with fifty shown to be
equivalent rather than missing. The catchable ones are in
`EmbroideryModule/application/mutants.json`. The hub's fourth arm
brought twenty-six new undecided ones, and they are mostly behind its four
native callees -- see that section.

| file | mutants | fail cases | withdrawn | undecided |
| --- | --- | --- | --- | --- |
| `outline_step` | 75 | 72 | 3 | -- |
| `satin_step` | 56 | 52 | 4 | -- |
| `curve_check` | 36 | 36 | -- | -- |
| `fp_tan` | 44 | 40 | 4 | -- |
| `offset_from_line` | 23 | 22 | 1 | -- |
| `offset_from_step` | 8 | 8 | -- | -- |
| `plan_sweep` | 53 | 48 | 5 | -- |
| `plan_arm` | 7 | 6 | 1 | -- |
| `plan_blocks` | 48 | 44 | 4 | -- |
| `plan_list` | 61 | 57 | 4 | -- |
| `plan_step` | 25 | 25 | -- | -- |
| `step_classify` | 54 | 53 | 1 | -- |
| `step_place` | 46 | 41 | 5 | -- |
| `step_plot` | 18 | 18 | 5 | -- |
| `curve_fit` | 40 | 37 | 3 | -- |
| `narrow_fit` | 9 | 9 | -- | -- |
| `group_commit` | 7 | 7 | 1 | -- |
| `join_offsets` | 6 | 6 | -- | -- |
| `rail_emit` | 4 | 4 | -- | -- |
| `pass_mode` | 6 | 6 | -- | -- |
| `fp_sin`/`fp_cos` | 6 | 6 | -- | -- |
| `curve_emit` | 12 | 12 | -- | -- |
| `outer_max`/`outer_min` | 6 | 6 | -- | -- |
| `pair_min_mag` | 5 | 5 | -- | -- |
| `extent_fits` | 8 | 8 | -- | -- |
| `hoop_place` | 16 | 16 | -- | -- |
| `fits_x`/`fits_y` | 10 | 10 | -- | -- |
| `hoop_nudge` | 12 | 12 | -- | -- |
| `travel_room` | 6 | 6 | -- | -- |
| `settings_poll` | 8 | 8 | -- | -- |
| finalise trio | 7 | 7 | -- | -- |
| session-slot layer | 13 | 11 | 2 | -- |
| slot-command handlers | 14 | 14 | -- | -- |
| `slot_cmd_open` | 14 | 14 | -- | -- |
| `slot_load_seek` | 4 | 4 | -- | -- |
| `slot_cmd_remove` + alias arms | 9 | 9 | -- | -- |
| `link_command` | 30 | 30 | -- | -- |
| `card_design_extract` | 18 | 18 | -- | -- |
| `sew_command` | 39 | 38 | 1 | -- |
| `sew_command`'s three leaves | 26 | 25 | 1 | -- |
| `slot_cmd_open`'s four card leaves | 17 | 17 | -- | -- |
| the fifteen small leaves | 58 | 58 | -- | -- |
| the six under seventy-five instructions | 32 | 30 | 2 | -- |
| the 78-102 tier, nine routines | 53 | 53 | -- | -- |
| `card_page_locate` and the frame's two sources | 28 | 27 | 1 | -- |
| the step cursor's reader | 20 | 20 | -- | -- |
| `sew_time_estimate` | 15 | 14 | 1 | -- |
| `link_position_request` | 17 | 17 | -- | -- |
| `stitch_direction_classify` | 15 | 15 | -- | -- |
| the output writer, three routines | 23 | 22 | 1 | -- |
| `stitch_plan` | 27 | 26 | 1 | -- |
| `block_table_order` | 18 | 18 | -- | -- |
| `design_extent` | 27 | 27 | -- | -- |
| the `H'209EEE`/`H'209C02` call site | 3 | 3 | -- | -- |
| `settings_bringup`'s header count | 1 | 1 | -- | -- |
| the fitter's subtree, sixteen routines | 87 | 86 | 1 | -- |
| `design_prepare`'s end offset and its copy caller | 4 | 4 | -- | -- |
| | **1334** | **1288** | **52** | **0** |

The first three rows and the last two were measured against 1,028 cases
and `fp_tan`'s against 1,081. The difference does not move them: the
fifty-three cases added since call `fp_tan` and nothing else, and a case
that never enters a routine cannot be failed by a mutation confined to
it.

That table covers `app_outline.c` and the two routines in `app_geom.c`
this round added; `stitch_place` (63, four undecided) and the angle block
(71, two withdrawn) have their own tables in their own sections and were
not re-run. `outline_step`'s seventeen are the bulk of what is left and
are listed by name above.

The session-slot layer (`app_link.c`) is the five leaves `H'20A934`'s
slot helpers stand on -- `region_defaults` (`H'2191F4`),
`slot_load_valid` (`H'217E78`), `stream_load` (`H'218968`),
`slot_header_load` (`H'218D12`) and `slot_pointers_check` (`H'2180A8`).
Two of the thirteen mutants are withdrawn as equivalent, both on
`slot_header_load`'s body-length scaling: the `H'10` and `H'20` arms of
its three-way mode switch are dead here. `slot_header_load` reads the
mode byte at `H'020D48` only after `stream_sync_mode(0)`, and that loop
can leave `H'020D48` at `H'00` (it found a plain record) or at a mode
`stream_read_record` does not recognise (it gave up) -- never `H'10` or
`H'20`, because a record in either of those modes reads cleanly and the
loop simply reads on. So no input reaches the doubling or the times-twelve
arm, and a mutation of either fails nothing. The faithful transcription
keeps the full switch, because the original does; the mutants do not,
because nothing can catch them.

Two of H'20A934's own slot-command arms sit on that layer and are C now:
`slot_load_header` (`H'219844`) loads a slot's record, checks its pointer
block and reads its header; `slot_load_stream` (`H'2198D0`) loads the
record and, when the H'020D14/H'020D13 flags ask, reads the matching
stitch block off the stream. Both turn the one-based slot number in the
first argument into a record index the same way -- minus one, then plus
the card window's H'1B-byte stride -- so that fold is the shared
`design_count`/`slot_index` pair, and both stand only on the already-C
record and stream helpers. Fourteen controls cover the range test, the
stride, the pointer mode, the header index, and the stream flags and
answer; all are caught.

`slot_cmd_open` (`H'219746`) is the fullest arm and the first to lean on
leaves that are still native. It validates the record like its siblings,
then -- if the slot may be run (`slot_run_ok`, `H'219712`, off the
selected flag and the region state) -- walks seven card leaves reached at
their addresses, clearing the H'021CC8 status at each that fails and
stamping the H'80 H'81 "not ready" marker into H'028F48 when any did. The
gate hides that whole body behind a loadable design: `H'218944` answers 1
only once `H'2181E4` finds an even-length H'80 H'81 terminator in the
stream, so a case reaches the body only by seeding a design the card
loader accepts -- a pointer block whose third entry points at an
`AA BB 80 81` in the window. With that, both H'020D12 leaf-pair branches,
both gate-shut reasons, every guarded sub-call, and the marker are all
reached: eleven controls on the arm and three on `slot_run_ok`, all
caught, none left undecided.

`slot_load_seek` (`H'219888`) is the same validate-and-check prologue
followed by a single leaf, `H'2181C2`, which is one line over `stream_seek`
-- so it comes across as C too (`stream_seek_ptr`), and the arm drives
nothing native at all. It seeks the stream to the design pointer
`slot_pointers_check` filled at `H'021B92`; the cases poison the stream
position at `H'021CAC` so the seek shows even though the arm throws its
answer away. Four controls -- the pointer read, the range test, the
pointer mode, and the seek itself -- all caught.

### The dispatcher itself (`link_command`, `H'20A934`)

With every arm across, `H'20A934` came over too -- the ~831-instruction
command processor the whole subtree hangs off. It is a state machine run
once per tick over the host-link command RAM at `H'FFFExx`. On the tick a
command arrives it reads the code out of `H'FFFED1`'s top five bits,
VALIDATES it against the session state through one of four arms (each
records an error code in `H'FFFED0` and drops the command, or clears the
busy bit to let it run), and sets the phase to 2. Every later tick falls
straight through to a pivot that either aborts on an error or EXECUTES the
command one phase-step at a time through one of ten arms, until it
finishes. Two computed jump tables map the ten codes -- 08, 10, 20, 30,
40, 50, 60, 80, A0, C0 -- onto the arms; the codes share arms, so the
tables are indexed in reverse of the code list, which the first cases got
wrong until the jump math was read off byte for byte.

Only one leaf it drives is still native, `H'20D006`, reached at its
address; every other -- the finalise trio, the slot arms above,
`session_close`, `session_reopen`, `design_load`, `design_prepare`,
`card_design_store`, `card_slot_scan`, `card_slot_erase`,
`store_word_21CC0`, `panel_state_update` -- is C. The cases seed a safe
session (nothing selected, no card in the slot, the region idle) so the
execution arms' sub-calls run their short paths, then drive all ten codes
through validation and phase 2, every validation reject branch and error
code, the abort, an unknown code, and phase-3 continuation ticks into the
heavy store/load/erase paths -- 43 in all. The page divisor wanted a slot
exactly at the page boundary to show, and the card-scan branch a region to
clear so the two sides' writes diverged; with those, all thirty controls
are caught, none undecided.

And with `card_design_extract` (`H'20D006`) across, `link_command` drives
nothing native at all -- it was the last leaf under the whole subtree. It
copies the item's design off the card: it positions the item across the
card's H'1B-record pages, picks a page from the H'0206CF or H'0206B7 table
by card window, scans that page for the H'80 H'81 that ends the design
before this one, and copies the design that follows -- up to H'22E bytes,
terminator included -- into the stitch buffer at H'02452E, arming the card
work buffers. The scan/copy body is identical for either window, so it is
one helper parameterised by table and card base. Its third range reject,
`0206A3 < e0`, is faithful dead code: passing the earlier `sum >= pos`
already forces `0206A3 >= e0`, so no input reaches it and it carries no
control. Eighteen controls -- the four gate checks, the position stride,
the two reachable range rejects, the window branch, the scan and copy
terminators, the scan-fail, and the armed buffers -- all caught.

### The sewing arm (`sew_command`, `H'20545A`)

The last arm of `main_dispatch`, and the largest routine rebuilt: ~1,426
instructions with a 0x2E-byte float frame, one exit, and one jump table.
It turns the current design record into motion, as a state machine over a
mode byte `H'0203D6` and a phase `H'FFFEEA` run once per tick. Mode 1
places the design in four phases, each working the record's scale,
position and angle through the float library -- `atan` of the scale
ratio, a hypotenuse, `cos`/`sin` of the rotation, the angle byte turned to
radians through the double runtime with a pi/180 constant -- into a hoop
target at `H'FFFD50/52`, then starting the motion engine; phases 1..3 wait
a delay first and check the placement fits. Mode 2 returns to the record's
position. Mode 3 sews: it walks the stitch buffer at `H'028F48`, where an
`H'80` byte opens a command whose code the table at `H'2068AC` dispatches
(fifteen codes onto four handlers, indexed in reverse like `link_command`'s)
and anything else is a stitch delta, until the end at `H'02076C`. Every
phase is gated on both motion flags being at most 1. Three leaves stay
native for now -- the fit check `H'208B28`, the sew confirm `H'209AB6` and
its follow-up `H'206ADE` -- all no-arg, reached at their addresses.

Two things the harness caught that the decompiler could not. Its frame
labels are relative to the *current* SP, so two slots read or written
while SP was displaced were mislabelled: the second operand of the
hypotenuse is slot 0 (so it is sqrt(a^2 + b^2), not sqrt(b^2 + b^2)), and
the radians result -- stored while SP sat sixteen lower for the double
temporaries -- lands in slot 0x0C, the angle, not 0x1C. The first cases
showed both at once, as `dx = 100.0, dy = 80.0`: the original's unrotated
scale, exactly. And in the stitch loop the command code was being
overwritten by the delta's second byte before deciding whether to keep the
run going, which only showed once a case led with a keep-running code --
a plain delta closes the pass after one pair, so the first buffers never
reached the table at all.

Forty-one cases cover the early returns, all four placement phases with
and without mirror, both modes' phases, the stitch run with its end
tripping exactly, one byte short, and on a stopping code, a code not in
the table, and the fit block -- which `H'208B28` closes whenever the angle
byte is `H'24`, extent_seed's default, so it needed its own angle. Thirty-
nine controls; thirty-eight caught. The one undecided is the phase-1 delay
constant: `delay_service` is a busy-wait that writes nothing, so halving it
changes the step count and not a byte of memory -- invisible to this
comparison by construction, and recorded as such rather than as caught.

### `sew_command`'s three leaves

The three routines it reached natively came across next, and it drives
nothing native now. `rotation_oblique` (`H'208B28`) answers whether the
angle byte is off one of five cardinal values -- only an oblique design
needs the fit check. `record_changed` (`H'209AB6`) answers whether the
record has moved off what was sewn: against the defaults when the one-shot
`H'FFFEFB` is up, otherwise against the shadow `settings_poll` keeps at
`H'020426..29`, field for field. `replace_design` (`H'206ADE`, ~506
instructions, a 0x50-byte float frame) re-places the design after a record
edit: the hoop position's offset from the record's origin is rescaled by
new/old scale, rotated by the change in angle and -- when the mirror sense
changed -- by the angle the rescaled offset makes after being turned
through the old angle, quadrant-corrected through the double runtime as
(pi/2 - atan) times plus or minus two; the result is written back, or the
sewing start restored if it leaves the hoop. Its frame offsets were read
off the SP annotator, not the decompiler: the quadrant-fixed angle lands in
slot 0, and the push-bracketed cos/sin reads hit slots 0x00/0x10/0x14, not
the 0x04/0x14/0x18 the labels say.

Thirty-five cases; twenty-six controls, twenty-five caught. The one
withdrawn is a true equivalent: `fnegative`'s `< 0` against `> 0`. The sign
test is used symmetrically -- flipping it negates both operands of the atan
(the same ratio) and relabels the four quadrants consistently (the same
scale) -- so the two are indistinguishable on any input, save a negative
zero, which the arithmetic before it does not produce. One seed gap along
the way: with the sewing start at sew_seed's (H'1234, H'2345), itself
outside the hoop, an x-restore made the y-test fire and re-restore both,
masking which start slot the first restore read; a start inside the hoop
let it stand alone.

The rest of the family closes out the arms. Three are one line each: two
read the next stream byte (`stream_pop` at `H'2181DE`, and `stream_pop_arm`
at `H'2198CA`, which reaches it one call further out), and one reloads the
card defaults (`region_defaults_arm` at `H'219994`) -- each over a leaf
that is C already, so each comes across as a wrapper. `slot_cmd_remove`
(`H'21993E`) deletes a slot: with something selected over a live region
and the one-based number in range and valid, it frees the design's hoop
chain (`hoop_chain_free`) and shifts the slots below it down
(`slots_shift_down`), which drops the count at `H'0208EC`. Its index is the
bare number minus one, with no window stride -- unlike the load arms.
Every leaf it drives is C, so it too is native-free. Nine controls across
the four -- both gates, the range test, the record check, and each of the
two side effects -- all caught.

There is no small one left: `H'220BB0` was the last, and it is
`plan_arm` now.

`H'21CF70` -- outside this list, under `design_step_read` -- is the last
thing between the reconstruction and the design data itself.

### `slot_cmd_open`'s four card leaves

The four routines `slot_cmd_open` still reached at their addresses are C
now, and so is everything under it. `design_pull` (`H'2181E4`) seeks the
stream to the slot's data pointer -- without looking at the seek's answer
-- and copies bytes into a buffer until the `H'80 H'81` terminator lands
on an even length, which is the design's length; an odd-length `80 81` is
a coincidence inside a word and is passed over, and more than `H'23A50`
bytes without one answers 0 with the buffer filled that far.
`design_fetch` (`H'218944`) pulls into `H'028F48`, records the length at
`H'028F40` and answers whether there was one. `design_crc_ok` (`H'21845A`)
is the sibling of `pos_reached_target`: the design's CRC-16 (`crc16`,
`app_scramble.c`, polynomial `H'8005`) over its bytes less the terminator,
stored at `H'021EEA` and compared with the header's `H'021EE2`.
`page_crc_ok` (`H'21849A`) is its `H'020D12` bit-3 counterpart: one
`H'FC`-byte page read into `H'021CCE` through `stream_read_block`, then
the same CRC and compare, a failed read answering 0 without a store.

Twenty cases, seeded through the `H'028800` window at record base 0 so
the slot pointer is a plain offset: even and odd terminators, the pair's
order, lone `80` and `81` bytes, a design with no terminator (read round
the window to the limit, 145,992 bytes written), matching and mismatching
CRCs, a CRC that wrongly includes the terminator, a length whose high word
is set, a page that wraps through the window's zero link, and a seek that
fails `pointer_ok`. Seventeen controls, seventeen caught -- among them the
limit made inclusive, which shows as one byte in the buffer, and the
terminator's parity test removed, which the odd-skip case decides. The
`slot_cmd_open` control that dropped the `H'218944` guard was re-anchored
on the C call and still catches.

### The fifteen small leaves

Everything native of under about a hundred instructions came across in one
pass, and `check_native` counts thirty-one targets where it counted
forty-eight. Twelve are in `app_ports.c`: `link_slots_clear` (`H'216908`),
`bit_delay` (`H'216972`), `serial_tick_service` (`H'21689E`, the ITU
channel 1 tick), `session_housekeeping` (`H'20823A`), `link_advance`
(`H'210A30`, the link handshake's ten-state machine, a jump table indexed
straight rather than in the reverse order the panel arms use),
`link_restart_wait` (`H'21C91A`), `colour_table_load` (`H'21CC60`),
`card_ports_init` (`H'2193AE`), `identity_copy` (`H'2116BA`),
`design_buffer_clear` (`H'21C9AA`) and the pair `terminator_stamp` /
`terminator_restore` (`H'21C748` / `H'21C7AC`). Two are the slot layer's:
`design_blocks_expand` (`H'218846`), which appends each block's bitmap to
the `H'04D2D0` image, and `slot_sew_check` (`H'219354`) over it. One is
the compiler's unsigned divide, `int_udiv` (`H'20068C`), which is `a / b`
-- libgcc has been linked all along for the signed wrappers -- and its two
callers use it instead of the register thunk. And `H'216938` turned out to
be `delay_service` (`H'213BA0`) again at another address, thirty bytes the
same; its callers call `delay_service`, and three cases compare the
original at `H'216938` against the C to say so.

Two things the cases decided that the decompiler had wrong or hidden. In
`session_housekeeping` the decompiler nested the two busy-byte tests and
hung the "raise the flag again" store on the first alone; the
`idle-rx-busy` case failed, the raw bytes show both `BNE`s reaching the
same store, and the flag comes back up when either byte is busy. In
`link_advance` the first cases seeded the ready sequence's step byte at 9,
which runs its closing block, and that block clears the two link slots --
so two controls on the slots survived until the seed moved to step 5, the
one step that neither starts the motors nor clears anything.

Seventy cases; fifty-eight controls, fifty-eight caught. One of them, the
`int_udiv` signed-divide control, first reported as surviving because the
scratch runner had left a stale object file in place; run by hand it fails
three cases, and the runner now removes every object it can dirty.

Three things are not measured, and are said so in the code:

- `link_restart_wait` never returns in a comparison run for real:
  `link_session_reset` raises `H'020886` whenever it is clear and only the
  serial interrupt handler drops it, so its two spins wait for an interrupt
  the harness never delivers. It shipped transcribed and unrun; the next
  section's stubbing (an RTS over `link_session_reset` on both images) has
  since given it a case and three controls, two caught -- the third changes
  the kind byte only the stubbed reset would have read.
  `terminator_stamp`'s argument is the register-leak kind:
  `H'21BF30` calls it with `H'21C3DC`'s answer still in R6L, and the C
  passes that answer explicitly.
- `bit_delay` has no control. It writes nothing, so a comparison can only
  show that it writes nothing; the count and the loop shape are the
  original's.
- `design_blocks_expand`'s `H'10` and `H'20` arms and its `H'11940` bound
  are transcribed but unreached: the sync that precedes each block leaves a
  mode-0 record, so the other two kinds can only arrive with a mode the
  reader rejects, and the bound wants seventy kilobytes of image.

### The six under seventy-five instructions

The next tier by size, and `check_native` counts twenty-five targets
after it. `record_shadow_take` (`H'209DE4`, `app_screen.c`) is the
redraw's shadow: seven record bytes, the colour and the length copied for
`screen_needs_redraw` to compare against. `bus_state_check` (`H'21CD00`,
`app_bringup.c`) clears ASTCR bit 0 by which boot ROM it finds at
`H'000100` -- compared against the application's copy at `H'230382` with
the original's zero-extended-against-sign-extended bytes -- and a probe
byte for each answer. `identity_write` (`H'211700`) programs the identity
block to `H'270000` through the strap's flash driver once the link is
quiet, raising `H'FFFEF7` -- the dispatcher's own request byte for it --
for the duration; the prologue thunks it calls turned out to be the
interrupt disable and enable stubs at `H'20023C` / `H'200238`, not
callbacks. `settings_request_run` (`H'20D876`, `app_settings.c`) runs the
`H'0206AE` request byte's four arms and clears it. `calibrate_x` and
`calibrate_y` (`H'210CFA` / `H'210DB0`, `app_ports.c`) are the main loop's
requests H'12 and H'13: two hoop moves each with a wait for the motors
between.

Twenty-three cases; thirty-two controls, thirty caught, two withdrawn.
Three of the six could not be run for real, and getting them measured
took two things that are worth recording:

**The flash drivers are stubbed here too.** Run for real, the strap's
driver programs nothing the comparison can see over the dump's own
identity and never returns over an erased home; the no-strap driver
(`flash_load_alt`) never returns at all; and `settings_request_run`'s arm
8 never comes back from its transfer. Every other spec had already met
this and seeds `casestub.py`'s recording stub over both drivers -- it sums
the page and the source it is handed and counts its calls -- and the frame
spec now does the same for these cases. With it, `identity_write`'s two
paths and all of `settings_request_run`'s arms but the first run, and a
wrong source address shows in the source sum. The probe arm hands the
driver a four-byte stack temp as its source, so that one case excludes the
source sum (`H'0204F8`); the page sum and the answer are compared. Arm 1
scans `CARD` and sits in the collision footprint.

**Routines that wait on an interrupt are compared with the arming routine
stubbed.** `calibrate_x` and `calibrate_y` wait for the motor handlers and
`link_restart_wait` for the serial one; the harness stops the timers and
delivers no interrupt, so run for real neither side returns (tried, 200
million steps each). `dispatch_routines.json` had met the first two long
ago: its H'12 and H'13 passes seed an RTS over the original's
`motion_reset` at `H'21187C` -- and its own comment warned that the stub
would rot the day `H'210CFA` was rebuilt, because the C would call the C
`motion_reset` and go round it. It did, this batch: `dc-12` and `dc-13`
hung. The fix is in the harness: a seed key that starts with an underscore
(`"_motion_reset"`, `"_motion_reset+H'01"`) is resolved through `app.sym`,
so a stub can name the rebuilt routine by symbol and follow it wherever
the linker puts it. The dispatch generator stubs both images that way now,
and the frame spec's three cases do the same -- `motion_reset` for the
calibrations, `link_session_reset` for the link restart -- so what they
compare is the glue around the wait: targets, request bytes, kinds,
clears and polls. The two withdrawn controls are the cost of the stub:
`calibrate_x`'s first target and `link_restart_wait`'s first kind are
values only the stubbed routine would have consumed, and both are
overwritten before the routine returns.

### The 78-102 tier: nine routines

Six natives of 78 to 102 instructions, and the three helpers one of them
needed; `check_native` counts nineteen targets after them, ten of which
are real routines. `frame_codes_handover` (`H'227294`, `app_frame.c`)
hands the frame's five pending codes over as words, skipping six of them.
`move_step_count` (`H'228CEC`, `app_move.c`) is the float leaf
`move_run_steps` was calling through a three-longword thunk: the larger
delta magnitude against a threshold, then divided by the step size and
rounded up. In `app_session.c`, `design_blocks_measure` (`H'21C05E`)
walks the working design measuring each colour block -- its command
codes dispatch through a fifteen-key jump table indexed in reverse, the
idiom the panel arms use -- `design_blocks_fit` (`H'21C3DC`) counts how
many of those blocks the hoop takes, and `design_copy_prepare`
(`H'21C80A`) copies the design to the sewing buffer and prepares it. And
`slot_open_sew` (`H'219540`, `app_link.c`), the arm the colour sequence
runs once per colour, with `design_stream_copy` (`H'2182AA`, one colour
block out of the stream, dropping `80 82` on odd lengths and ending on
`80 01` on even ones), `design_put_marker` (`H'2187E0`) and
`design_append` (`H'218E20`).

Sixty-four cases; fifty-three controls, fifty-three caught -- four of them
only after the cases were sharpened: a `drop-82` stream whose `82` sat on
an even length and so dropped nothing, an even code whose following pair
had to start with `80` to differ from a plain delta, a span past ninety to
tell a tenth from a ninth, and a second case on the append path so the
skip count mattered.

Two things worth keeping from the way here. `design_copy_prepare`'s first
odd-81 case put a colour code straight before the terminator, and
`design_prepare` -- which it calls -- then ate the terminator as the code's
step and scanned to its bound: the path `app_measure.c` marked at the time
as irreproducible, because the shift then counts down from whatever the
caller left in ER1, and `H'21C80A` happens to load a table word into R1
before the call. The comparison showed the original shifting the design
by that word's worth of moves; the case avoided the pattern until the
offset became an argument -- see "The end offset in ER1" -- and it is
`colour-eats-end` now. And GCC takes a fourth argument from the stack in a four-byte slot,
the word in its low half -- the `marker-b` case seeded a two-byte word
there and read back zero until it was told so.

### `card_page_locate` and the frame's two sources

`frame_source_select` (`H'21CD9A`) and `frame_scale_setup` (`H'21D58C`)
are the two the frame's set-up ran natively at its end, and both lean on
`card_page_locate` (`H'20C62C`, `app_cardleaf.c`), which came across with
them. The locator asks the card-pass gate, then finds a slot's page on the
card by the `H'1B` stride and the two block tables, leaving the page's
byte pointer at `H'020874` in mode 0 and reading one byte through it in
mode `H'0A`. The two frame routines build the same three-way selector at
`H'021FAC` -- the item's attribute bit, its kind, the card -- and turn it
into a source pointer and offset each; `frame_scale_setup` does not reset
the selector, so a stale value comes through when nothing chooses, and
the cases say so.

Thirty-one cases; twenty-eight controls, twenty-six caught, two
withdrawn. The decompiler misread `frame_source_select`'s opening test as
letting only kind 1 go on; the kind-0 case showed kinds 0 and 3 choose as
well, and the card path is live from kind 0, not dead as first written.
Of the two withdrawn: `scale_factor`'s threshold is a true equivalent,
because the boundary value `H'32` is 50 x 2 / 100 = 1.0 exactly, the same
as the constant the other branch returns. The locator's gate kind is
unobservable here: the card-pass gate records the kind only on its third
call, and that call runs the whole settings bring-up. A case for it was
tried -- empty card header, driver stubbed, probe source excluded -- and
**the two sides parted inside `settings_bringup` itself** (`H'0206A0`,
`H'0206A3`, `H'0206A7`: the block and design counts) under that empty
header. That is an open lead on `settings_bringup`, whose own thirty cases
all carry a populated header; it is not this batch's to settle, and it is
recorded here so it is not lost.

### The step cursor's reader

`step_next` (`H'21CF70`, `app_step.c`) is what the step cursor called
twice through a two-longword thunk: the next stitch pair from the source
the frame chose, into the caller's two delta words, with the design cut
and `H'FFFED4` flagged when the second source runs past `H'0444C8`. Its
command reader `step_command_decode` (`H'21D214`) came with it -- a
fifteen-key jump table indexed in reverse, whose arms turned out to be
three copies of the same "next pair" reader that `step_next` carries
inline, so both are written over one `next_pair`: the pending-move tables
while `H'021FC3` counts, the source pointer for selectors 1 and 2, two
bytes through the card page pointer for 3, two popped from the stream
otherwise.

Thirty-four cases; twenty controls, twenty caught. Two of the copies'
differences only the cases found: the command reader counts a pending
move down and the stitch reader does NOT -- it takes the same move again
-- and of the command reader's three copies only the odd-code one stores
the source position before it looks at the selector. Both were written
as one path first, and the `moves` and `odd-stream` cases put them right.
One more lesson, about the method rather than the code: the scratch
mutant runner rebuilds the image for every control and puts the sources
back but not the merged image, so a comparison run straight after it
compares the LAST MUTANT. Two phantom failures here (`rec+8` unzeroed,
an offset advanced by one) were exactly the two controls that had just
run. Re-merge before believing a run that follows the runner.

### `sew_time_estimate`

`H'212F68` (`app_measure.c`) is what both `main_dispatch` and the card
path called for the screen's sewing time: a walk of the sewing buffer
summing a per-stitch time from a speed curve (the prologue's 70 words at
`H'20018C`, then a line above `H'46`), slewed against the previous
stitch's speed, scaled and offset, and the total turned into minutes. Its
callers thunked it as `nat_rl` and `nat_rw`; both now call
`sew_time_estimate(0)`.

**The 0 is a register leak.** The slew's "previous speed" lives in R0 and
the routine never initialises it, so the first stitch's floor is whatever
the caller left there -- and both callers call `screen_needs_redraw`
(`H'209C02`) straight before, the routine at the centre of the register
leak section 1 describes. The C takes it as a parameter, and cases pass 0
and nonzero values to both sides alike.

**The answer is the only thing it writes, and its unit is about 55,000
tenths.** Twenty-two cases, and the first sixteen all answered 0: a
short design's whole time is a rounding error. What made the routine
measurable was designs long enough that a per-stitch difference becomes
whole units -- 600 of the largest stitch, a sawtooth 400 periods long for
the slew, a negative-dy run for the absolute value -- and, for the
per-stitch constant `H'38`, a stitch count chosen in float32 so that 56 a
stitch rounds down to one answer and 57 rounds up to the next (14,540
zero stitches, seeded as a fill). Fifteen controls, fourteen caught, one
withdrawn as a true equivalent: the curve's last entry, `table[H'46]`, is
10888, the same as the line's constant at `H'200218`, so at the edge both
branches give the same speed and `<=` against `<` cannot differ.

### `link_position_request`

`H'207C1A` (`app_sew.c`) is the `H'0203DC` = 1 arm of `main_dispatch`,
the last of that table's arms still native: a three-phase handler that
works out where the design's box lands in the hoop and reports it at
`H'0203F8/FA`. Phase 0 is the geometry -- the hoop centre less the
record's offsets in tens and the `H'FFFDC4/C6` corrections, less the
current position, turned through the record's angle the other way,
mirrored, divided by the two scales, added to the design's width and taken
from its height, floored and halved -- and it is written over the helpers
`replace_design` already had in that file: `angle_radians` for the
`(5a - 180)` degrees through the double runtime, `fneg` for the sign flip,
the `REC` accessors. Phases 0 and 1 then ask for link kind `H'0B` and a
session reset once the link is quiet; phase 2 waits for quiet and clears
the request.

Seventeen cases (every phase, angle, mirror, scales, offsets and
corrections, a position far enough to floor both answers, the link busy
at each stage); seventeen controls, seventeen caught -- the last, the
`H'24` "no angle" test, only after a case with the angle byte `H'36`,
because `H'24` is exactly zero radians and the shortcut it takes cannot be
told from computing it.

### `stitch_direction_classify`

`H'212C74` (`app_motor.c`) is the one of `motion_plan`'s two stitch-mode
calls that classifies a move's direction: atan(dy / dx) as a float, put in
its quadrant by the two direction bits at `H'FFFF00` through the double
runtime (less pi, plus pi, or negated, with a flag bit for each quadrant
in `H'020423`), then compared as a double against four constants --
between -15 and -45 degrees one pair of counters steps and flags at its
limits, between 135 and 165 the other pair -- and neither band clears all
four. The double compares are the `nat_dcmp_lt` / `nat_dcmp_gt` thunks
over `H'2010AC` that `app_angle.c` and `app_curve.c` already use.

Twenty cases; fifteen controls, fifteen caught, the last two after edge
cases at 45.6 and 133 degrees. **One path is transcribed, not measured:**
with no x steps the original never takes the atan, and the slot the angle
would have gone into is an uninitialised stack local, so a pure-y move
classifies whatever the caller's frame left there. The C uses zero for
that angle; no case has dx = 0, because the two sides cannot agree on
one.

### The output writer, three routines

`move_run_steps` handed every rounded step to `H'228A9C` through a
two-word thunk, and that was the last native thing under the move block.
It came across as `move_output` (`app_move.c`), with the two routines
under it: `sew_output_step` (`H'21D7A0`), which writes the step into the
sewing output at `H'044E04` + `H'021FB2` -- a plain pair, or an `H'80`
command with the pair after it, or the `H'80 H'80 H'07 H'00` end marker
-- after sending a changed progress byte down the link and cutting the
design past the output's end; and `item_defaults_if_invalid`
(`H'2094E4`), which puts the item's working copy back to its defaults when
the record no longer checks out (the same eleven bytes
`item_defaults_reset` writes, so it calls that). `move_output` itself
gathers the frame's five codes into a kind word and five code words, has
the previous step written, and records the new one.

Thirty-four cases; twenty-three controls, twenty-two caught, one withdrawn
as a true equivalent: how many code words the reset flag clears cannot
show, because every one of them is written again at the end. The
decompiler read the "fill the empty code words with 1" loop as filling
every empty one; the original fills the first, and the `last-fills` case
said so.

Rebuilding it broke the move spec (56 of 103) and the frame spec's
`frame_command_run` cases, and the fault was not in the C. The move and
frame generators replace the one-step driver on both images with a
recording stub (`movestub.py`) because the real one ends in the serial
service and never comes back -- and that stub went over `H'228A9C` by
address, which stopped covering the rebuild the moment its caller called
`move_output` instead. The seventh stub in this project to rot that way.
`movestub.seed_into` now lays two: the original's over `H'228A9C`, reading
the module ABI, and the rebuild's over the `_move_output` symbol, reading
GCC's, both recording the same layout. One thing was given up with it: the
old stub summed the whole of ER6, whose high half was the y step's rounding
leftover that the C caller had reproduced on purpose. With both sides C
that leak is internal and is not reproduced, so the stubs zero-extend the
x step first; the y step is recorded on its own two words along, so no
decision of the planner's is unchecked for it.

### `stitch_plan`

`H'2131DA`, the largest of the three routines left, is the stitch-mode
planner `motion_plan` runs before it works out the step counts:
`stitch_plan` (`app_motor.c`). It looks ahead in the sewing buffer from
`H'FFFD64` -- up to four pairs -- to choose a speed for the move about to
start, then takes one pair (or one command and what belongs to it) off the
buffer into the target `H'FFFD50/52`, two steps per unit. Plain pairs
contribute the larger of |dx| and |dy| to a running maximum; an `H'80`
command goes through the first of the two sixteen-key jump tables, where
an odd code (a colour change), `H'80`, `H'81` and any code the table does
not know set the state byte `H'FFFEE4` -- only on the first pair -- and pin
the speed at `H'1FF`; an even code (a jump) runs the inner look-ahead,
summing its pair, the jump pairs after it and the first plain pair after
them, and judges the sum against the two limits at `H'FFFD4B/4C` times
ten: short raises the maximum, middling asks for state 5 and clears or sets
`H'020882`, long asks for state 4 and doubles the maximum. Three or more
jumps are always long; a run met by another command floors the maximum at
the lower limit; a jump anywhere but the first pair ends the look-ahead.
The speed, unless pinned, is the curve `sew_time_estimate` uses -- the
seventy words at `H'20018C` over 100, then a line -- slewed by at most 20
against the last speed `H'020880`, which is then clamped to 100. The take
goes through the second table: `H'81` backs the position onto itself,
`H'80` skips a pair, an odd code takes the pair after it, an even code takes
its pair and -- unless the look-ahead asked for state 5 -- every following
jump pair and the first plain pair after them as one move.

Forty-four cases; twenty-seven controls, twenty-six caught and one
withdrawn as the same true equivalent `sew_time_estimate` met -- the
curve's last word `H'20018C[H'46]` is 10888 and the line starts from that
same word, so the edge test cannot show which side of it a component of
seventy takes. Five of the twenty-six were caught only after the cases were
fixed, and the fault is worth writing down. THE
END MARKER PINS THE SPEED: a look-ahead that reaches `H'80 H'81` with a
pair already seen sets `H'1FF`, so every case that ended straight in the
end marker was checking the state byte and the flags and nothing about the
speed. The negation of a negative byte, the curve's edge at `H'46`, a
second jump run, a short run's raise of the maximum and the slew all
survived for it. Twelve cases that run the four pairs out on plain
stitches first caught all five.

### `block_table_order`

`H'20D2D6`, the settings block's ranking of the card's block table, is
`block_table_order` (`app_settings.c`), called from `settings_bringup` in
place of its last thunk. There are two tables, one per pass -- `H'0206F4`
with `H'18` slots from the block count `H'0206A0`, ranked into `H'0206B8`;
`H'020724` with `H'20` slots from `H'0206AC`, ranked into `H'0206D0` -- and
the slot count in R6L picks the pass; any other count does nothing. An
entry of `H'8000` or more, or zero, is no design and is passed over
throughout. Three passes over the chosen table: the largest size is found
and one added; every later slot that repeats an earlier slot's size is
given that running value instead, so sizes are unique, and `H'0206A4` bit 1
records that it happened; then, for each design counted at `H'0206A3`, the
smallest size still above the last one taken is found and its slot number
written to the rank table -- less one when the slot before it held
`H'8000`, a page boundary marker.

THE SECOND TABLE'S REPEATS ARE WRITTEN INTO THE FIRST TABLE. Both copies of
the repeat pass store through `H'0206F4`, so for the `H'020724` table a
repeat at slot l lands at `H'0206F4` + 2l -- in the first table for
l < `H'18`, and for l at or past it inside `H'020724` itself, two slots
down from where it was meant. The `second-duplicate` and
`second-duplicate-high` cases reproduce both; it is what the machine does,
and the C does it on purpose (`block_table_rank` takes the table but stores
repeats through the constant).

Sixteen cases; eighteen controls, all caught -- one only after the
`neither` case (a count of `H'19`) was given the other pass's count and a
poisoned rank table to show against, since with the dump's own block count
the pass it wrongly ran had nothing to do.

### `design_extent`

`H'21B72A`, the last routine of any size, is the transform block's measure
of the design under rotation and mirror: `design_extent`
(`app_transform.c`), called by both request arms with the mirror byte
stacked and the rotation in R6L. It walks the whole sewing buffer at
`H'028F48` -- every pair until the terminator or the buffer's end at
`H'23A50` -- scaling each stitch by the item's two scale bytes, mirroring x
when the byte is exactly 1, rotating it, accumulating the position and
keeping the signed extremes of both axes; then divides each extreme by a
hundred times its axis's scale, writes the width and height into the size
tables `H'028ECE` / `H'028F06` at the record's design index, and the
midpoints into `H'FFFDE4/5`. The angle is five times the byte less 180
degrees (`H'24` is zero) to radians through the double runtime, and the
cosine and sine are single-precision Taylor series -- cos to the eighth
power, sin to the ninth -- times a hundred, truncated to a word. The
arithmetic past the trig is integer: an unsigned 16 x 16 multiply for the
scale of which the low word is kept, four signed 16 x 16 multiplies to 32
bits for the rotation, and the signed long divide at the end. `H'80 H'81`
ends the walk; an `H'80` with a code of 1 to `H'0F` other than 8 and `H'0B`
takes the pair after it as a stitch; `H'80 H'80` skips the pair after it;
every other code does nothing.

Thirty-six cases; twenty-seven controls, all caught -- four of them only
after the cases were made to tell a code that does nothing from one that
takes the pair after it, which they cannot when that pair is a plain
stitch (either way it is measured once): the `code-xx-then-end` cases put
`H'80 H'81` after the code, which taken is a stitch of -128 and left ends
the walk. Two cases failed the first build, both on
`H'80 H'80`: the decompiler had put its test under "code below 1" and made
it dead, when it is the common target of all four skips -- code 0, 8,
`H'0B` and above `H'0F` all reach it. The `code-80-80` case said so, and
`no-terminator` (the whole buffer, which has such pairs in it) with it.

With this the transform spec's `wide/*` cases, which lay a bare RTS over
`H'21B72A` so a seeded size survives to be scaled, lay it over the
`_design_extent` symbol as well -- the stub would otherwise have been the
eighth to rot.

### A random-seed search, and what it found

The eighty-one controls the ledger carries as undecided were re-measured
against today's suite (most were measured while their callees were
native): four of `curve_fit`'s fell at once, to the `plan_blocks` and
`group_commit` suites that now drive it. For the rest a search was built
-- `fuzz_gen.py` in the session's scratch, working from the generator's
own seeders, three hundred random seeds per routine, each spec first run
on the unmutated build so a case that fails there is a finding and not a
control. Two findings came before any control did.

**The `curve_fit` cases handed the C a mode of zero, always.** A
sixteen-bit argument on GCC's stack sits in the LOW HALF of a four-byte
slot (section 1 says so), and the direct cases wrote the mode word as a
two-byte slot -- two bytes short of where the C reads it. Every direct
case ran the rebuild with `mode` zero whatever the original was given,
which is why "the mode gate is inverted" could only ever be caught through
`group_commit`. The slot is four bytes now, and the twelve direct cases
still pass with the mode arm actually reached.

**`curve_fit`'s interpolation read two frame slots four bytes high.** With
`H'04E69E` set -- which is how `plan_arm`'s sweep arm really reaches the
fitter, and which sends `plan_step` straight on instead of into the
two-pass table that ended every direct case at its first step -- the
refinement ran on real geometry, and the rebuild emitted one stitch more
than the original. The frame the comparison excludes was made visible with
a `--frame A:B:LEN` option added to `trace_case.dart`, which snapshots each
side's frame before every call and prints where they differ; the two
frames parted at the interpolation. At `H'2223AA` and `H'222412` the
original pushes the ring-slot pointer and only THEN forms the operand
address from ER7, so `@(H'26,ER5)` and `@(H'1E,ER5)` name `L(0x22)` and
`L(0x1A)` -- the working point -- and not `L(0x26)` and `L(0x1E)`. The C
had the latter, and interpolated the x against the y and the y against the
threshold. Fixed; eight new cases (`straight-*`, and `plan_blocks`'s
`sweep-drop-live`, where the same fault showed as a stitch count one short
at `H'05ED5C`) hold it, and the four hundred random seeds pass on both
families.

### The eighty-one undecided, taken one by one

That is what the search was for, and the rest of the ledger's undecided
column went the same way: re-measured, searched, then each survivor either
given the case that decides it or shown to be equivalent. Sixty-four of
the eighty-one now fail cases and seventeen are withdrawn with the
argument; the three that were left at the end of this round, and the one
new at the switched site, went in "The last four" below.

**Where the cases came from.** Eighteen are the search's own seeds, kept
verbatim under `fz-*` names (four of them the sweep's narrow arm on random
ratio tables, `nz-*`, through a `narrow_seed` that carries the tables the
search drew). The rest were built by hand against the C, mostly exact
boundary values -- the sharpness gate needs t = ||E720| - pi| == E7DA*20,
so a horizontal step makes E724 zero and E6E6 = pi - 1.25 does it; the
closing angle's 2*pi has to go in `H'04E6AE`, since the history shift
puts that into `H'04E6AA` before the test; the fold's second test needs
the other history angle between its two answers; the plan_blocks
controls need lists with two groups, a long tail, or a stale second span,
which `marks_for` builds by step number. Two of the searches' findings
were seeder faults that had hidden whole arms:

- **`step_place`'s cases ran with a garbage cursor for four rounds.** The
  turn table's entry (1, 1) is `H'05BDF6` + 12 = `H'05BE02`, the cursor's
  own pass word -- the trap `outline_seed` names -- and the seeder poisoned
  that entry after writing the cursor, so every span and length was read
  from index `H'5A5A` x 12. And `H'04E6F8`, the placed length the first
  band measures against, was poisoned as an output, which put 1.5e16 there
  and made the band read "near the wrap" whatever the length was. Eleven
  of the arm's twelve undecided controls were undecided for those two
  lines; with the cursor written last and E6F8 left as seeded, nine fell to
  the existing cases and three new ones.
- **`settings_bringup` took the header count less one as a byte.** The
  lead recorded under `card_page_locate` -- the two sides parting inside
  the bring-up under an empty card header -- was chased and turned out to
  be real: `H'20B652` clears ER5, loads the count into R5L and subtracts
  one from the LONGWORD, so a count of zero steps the directory walk back
  `H'40`, where `(u8)(count - 1) << 6` stepped it forward `H'3FC0`. Fixed;
  `settings_bringup/empty-header` holds it, its control fails that case,
  and the locator's gate kind -- recorded only by the gate's third call,
  which runs the bring-up -- is decided by `card_page_locate/third-call-
  bringup` on that same empty header.

**The fifteen withdrawn as equivalent**, each with the reason:

- `outline_step`: *the EE76 arm is not taken* (a dead call, as recorded
  before); *the short-step bound is 3, not 4* -- it chooses the value of
  frame slot `H'48`, which nothing reads; *the fold's second operand is
  the other way* -- `2*pi - a` against `a - 2*pi` differ only in sign, and
  the fold's answer is used through its magnitude.
- `plan_sweep`: *the clamp flag is raised either way* -- `H'05ED62` is read
  by nothing but `curve_fit`'s own clear of it, and every exit of the sweep
  sets it to one (none of the six native callees reference it); *the
  narrow arm's answer is not tested for negative* -- the control's only
  effect is the phase word, which `H'22BE9C` clears unread.
- `plan_arm`: *the answer word is not cleared* -- every route through the
  sweep writes that word again before it returns (`cursor_advance` at
  `H'227806`/`H'227874`, the fitter at `H'226C5A`, `curve_fit`'s early
  exit), and the other arm's `plan_step` clears it on entry; `whowrote`
  over the seeded-flag cases shows the clear at `H'220BC4` overwritten on
  every path.
- `plan_blocks`: *the group walk ignores the pass flag* -- the flag is
  cleared only at the last design, whose group walk steps past the end
  before it could test it; *the pass-flag test runs every design* -- only
  the last design can have an empty second pass, so the test decides the
  same at every other; *the hand-over's fallback is dropped* -- the entry
  the fallback guards is a design before the last, whose second-pass end
  is always written, or the last's first-pass end when the flag is clear.
- `plan_list`: *the gap bound is not cleared on the way in* -- it is
  written at `finish` and nothing between reads it (its two readers,
  `plan_step` and `cursor_advance`, are C and do not).
- `step_place`: *the closing angle's wrap test is signed on the float* --
  `fp_cmp(x, 0) < 0` takes the signed-integer arm for every x, which is
  the sign test; *the placed length subtracts the other way* -- masked to
  its magnitude on the next line; *the span comparison is >=* -- at
  equality both branches divide 1.0 by itself and keep.
- `curve_fit`: *the EDF2 test is >=* -- `H'22EA74` repeats the test at its
  own entry (`H'22EAD4`: `CMP.L #3F800000; BLE` to its exit), so calling it
  with the scale exactly one does nothing.
- `sew_command`: *the phase-1 delay constant* -- `delay_service` writes
  nothing, as recorded when it was written.

**The three left** at the end of this round, with what had been tried:
`plan_blocks`'s *the next design's step does not move on* (sixty random
lists, nine with the run's neighbours thrown across the plane, and three
two-group shapes all fit the same); `curve_fit`'s *the init loop runs
four* (the runs that reach the fifth ring slot fit the same) and *the
refine loop-back drops the f+46 check* (constant-amplitude zigzags at four
amplitudes and 140 random walks); and one new, at the switched `H'2013A0`
site, handing the fit-up a 1 instead of the 0 the original loads (`SUB.L
ER6,ER6`, verified), not reached by the main-loop cases. All four are
decided below.

### The last four

The four controls the ledger carried as undecided after the fitter's
subtree came across, each taken to a decision -- two with the case that
had been missing, two with the argument.

**`plan_blocks`: *the next design's step does not move on* -- fails a
case.** The word `next` sets is read only through the fitter, and a list
built to reach `next` twice (`two-groups-long-between`: four one-step
designs, a two-pass design of two steps each, four one-step designs, on
the zigzag points) showed, under `trace_case`, exactly how it hid. The
tail's `plan_sweep` never sees it: the group path assigns `w06 = w00 + 1`
again before the drop, so `plan_sweep` got 13 on both builds. The long
design's commit is the one call that does get it, and there the control
changes only `plan_index`'s argument at the top of `curve_fit`: with
`H'04E69E` clear, `plan_step` walks the design table rather than the step
word, and `fit_open`'s `plan_index` branch resets the cursor from the
table before the first pass. Both turn on that flag. On a satin run
`plan_step` walks from the step word and `fit_open` keeps the cursor, so
`two-groups-long-between-satin` -- the same list with the flag set -- fits
the long design from one step earlier under the control, and the sewing
buffer differs from `H'028FBE` on. (No earlier `plan_blocks` case took
the tail twice: watching the tail's flag `H'05ED26` across all
fifty-eight showed one drop at most, in two of them.)

**`curve_fit`: *the init loop runs four* -- withdrawn.** `fit_open`
(`H'226C12`), the first call after that loop, writes NOWHERE into all
five slots of both ring tables before anything reads them: the loop's
fifth iteration is repeated a few instructions later.

**`curve_fit`: *the refine loop-back drops the f+46 check* --
withdrawn.** By the refine's own structure. At the check, `f+46` is
`(gap - previous) / (current - previous)`, `previous` the larger of the
last pair of offsets (frame `H'02`/`H'06`, kept in `H'42`) and `current`
the larger of the new (`H'52`). The refine is entered only with `current
>= gap`; and `previous` is below `gap` whenever `gap` is positive, because
the moment it reaches the gap the ring is advanced and the two offsets
zeroed (and after a loop-back they are zero already). So with `gap > 0`
the fraction is in (0, 1], and the check's first term, `gap > 0.09`,
already fails everywhere its second could. A 160-case search on runs
whose curvature decays along the run -- the shape that makes the gap
shrink from pass to pass, with `H'04E6A2` clear so the gap comes from
`gap_scales` rather than the running mean -- found nothing, as it must.

**`main_dispatch`: *the fit-up is handed a 1* -- fails a case.** The
block at `H'201320` wants the item record valid (the dump's is), `H'FFFDB7`
at one, the item's attribute byte without bit 3 -- and the `H'5A` the
main-loop seeds fill the attribute table with has it, which is what kept
the block shut -- and the machine ready. `req-d9-fitup` seeds those
(`fdb7=1`, `a240b8=0x52`) with the size tables poisoned as
`req-d9-sizes-poisoned` does: `design_load` finds no card and returns 0,
`slot_cmd_open` runs and returns, and the fit-up runs in mode 1, where a 1
would run it in mode 0 and skip the size stores.

The ledger's undecided column is empty: 1,330 controls, 1,284 that fail a
case, 52 withdrawn with the argument -- 1,334 and 1,288 with the end-offset
section's four.

### The end offset in ER1

The one path `design_prepare` (`H'209EEE`) had left unreproduced: a scan
that never sees `H'80 H'81` reaches the design edit's shift with the end
offset as the caller left it in ER1. The routine saves ER1 at entry,
writes it in the `H'81` handler and nowhere else, and reads it in both
shifts (`H'20A602`, `H'20A83C`), so it is an input like any other, and the
C now takes it as its second argument, `end_in`.

**What the callers leave there.** The original calls `H'209EEE` from ten
places: four `JSR`s and six relative `BSR`s the earlier count of four had
missed. Nine of them chase back to the main loop -- three are in it, and
the routines holding the other six (`H'2072DE`, `H'20A934`, `H'20E30E`
via `H'20DBBA`, `H'20EDC2` via `H'20DBBA`, `H'20F250`) neither write ER1
before the call nor are reached from anywhere but main; the one
`SUBX #H'7C,R1H` the search turned up in `H'20A934` is the jump table at
`H'20ADD2` decoded as code. Main itself never writes ER1, and every
callee saves what it uses -- checked routine by routine below -- so at
those nine ER1 is what the boot left when it entered main: the memory init at `H'2004D8`
ends with `MOV.L #H'002303BE,ER1` for a copy whose two bounds are equal
and which returns without touching it, then the stub at `H'2004D0` calls
main. That is `PREPARE_END_MAIN` in `app.h`, and the nine C callers pass
it. Reached from there, the shift would copy 2.3 Mbytes of memory up over
the code -- which is the firmware's behaviour on a path it cannot take,
since every design `design_load` produces ends in `H'80 H'81`; no case
runs it, on purpose.

The tenth caller is `design_copy_prepare` (`H'21C80A`), and its ER1 is
made of two things the routine has in hand: the copy loop counts the
bytes copied in E1, and the item's size-Y table word is loaded into R1 to
be stored back after the call. `end_in` there is `pos << 16 | w1`, and
that path *is* reachable: a colour code straight before the terminator
makes the colour arm take `H'80 H'81` as its step, the scan runs to its
bound, and the shift copies `6 << 16 | H'5678` bytes up from `H'028F48`
-- the `colour-eats-end` case, which the frame spec used to refuse.

**What the case found.** Its first run failed on three bytes of the move
mirror tables -- and only those; the 415-kilobyte shift matched. The
tables at `H'FFFD70/80/90/A0` are sixteen bytes apart and the count at
`H'FFFDB0` is read back before every store, so the seventeenth inserted
move's entry lands on the next table each, its y byte on the count, and
the count becomes that byte plus one. The C's loop had zeroed x and y
through `mirror()` before storing them, and with the index at sixteen the
zero reached the count first. Each mirror byte is written once now, in
the original's order; `far-seventeen` and `far-seventeen-y` in the
measure spec (thirty-four full-scale stitches, seventeen full steps) hold
the aliasing on its own, without the ER1 path. Four controls -- the end
offset zeroed, the pre-zeroing put back, the copy site handing over the
size-X word, and the count not shifted into the high word -- all fail
cases.

**The callee-save convention, checked.** The nine main-loop values rest
on every routine that writes ER1 giving it back, so that was checked
rather than assumed. `check_callee_save.py` splits the application's code
(`H'2004B8`-`H'22FFFF`) into routines at every call target and, for each
write to ER1 or a half of it, wants a covering PUSH earlier and a POP
later in the routine: 356 routines, 260 never write it, 89 save and
restore around every write, 7 it cannot pair. Those seven are the boot's
memory-init trio (`H'2004D8` and its two fill loops), which run once
before main and are what set the value, and four fragments of the double
runtime, whose shared prologue `H'200E5E` pushes ER1 at `H'200E62` and
whose shared exits pop it at `H'200DBE` and `H'200E3C`, with the add and
subtract entries pushing at `H'200BB8` and returning through an epilogue
laid out *before* the entry -- a per-routine pass cannot pair either.
The five interrupt handlers, found by their RTEs, never touch ER1. Four
sets of writes the disassembler reported were the jump tables at
`H'2027C4`, `H'211DFA` and `H'216D5C` and the constants past `H'22FF40`
decoded as instructions, and are dropped as data.

The two things the static pass could not settle were settled by running
the original. `tool/trace_case.dart` now prints the original's ER1 at
every call. Over all 85 main-loop cases with ER1 seeded `H'2303BE`, every
one of the 456 calls main makes carries it, and so does the one fit-up
call those cases reach (`req-d9-fitup`). And 25 cases of routines that
call the double runtime many times and never write ER1 themselves --
`fp_tan`, `fp_sqrt`, `fp_atan`, `frame_transform_load`, `extent_fits`,
`step_place`, `stitch_direction_classify`, `line_intersect` -- show ER1
still the marker at every one of their 587 calls, so the runtime hands
it back on every path those take. The convention is not an assumption
any more; it is what the firmware does.

The checker was run for ER0 and R6 as well. ER0 pairs everywhere but the
same boot trio and the same runtime fragments (its pushes at `H'200E5E`,
`H'200AF6` and pops at `H'200DC2`/`H'200E40`), plus one more table
decoded as code -- the `JMP @ER6` at `H'216D58` jumps through longwords
whose `H'0021` high bytes read as `MOV @(H'0021:16,ERn)`. R6 is the
module's argument and result register, so there the numbers describe the
calling convention rather than test it: 219 routines write R6, R6L or
R6H unsaved, which is how a result is returned, and 20 write the upper
half E6 unsaved -- the float, integer and double routines that return a
longword or an address in ER6 (`H'2006D0`, `H'2009CC`, `H'22F8E0` and
their kin), and a handful of void routines (`step_length`,
`offset_from_line`, `step_classify`, `line_intersect`, `move_output`)
that use E6 as scratch, which no caller of theirs keeps live. The
interrupt handlers save ER6 and write it hundreds of times each, and
never touch ER0 or ER1.

And for ER2 through ER5. In the application proper every routine that
writes one of them saves and restores it: the only flags outside the
runtimes are main itself, which writes ER3, ER4 and ER5 as the top level
that never returns, and two more tables decoded as code -- the `JMP @ER4`
tables at `H'202EAC` (`stitch_step`) and `H'21A538` (`design_place`),
whose longwords read as `ADD.W R0,E2`. The single-precision float
runtime has the double runtime's shape: `fp_multiply`, `fp_divide` and
`fp_add_sub` push ER2-ER5 at entry and return through the multiply's
shared tail at `H'200764`/`H'200776`, which pops them (the add/subtract
tail reaches it by `BRA H'20073A` and `JMP @H'200786`), so a per-routine
pass sees the push and not the pop. What the runtime does *not* give
back is ER5 in the routines that take their second operand there --
`int_sdiv`, `int_udiv`, `fp_cmp` (which clears the sign bit of E5),
`d_from_float`, `d_from_long` and the double compare `H'2010AC`: ER5 is
the runtime's argument register, consumed like ER6, and every compiled
caller loads it afresh before each call. The interrupt handlers save
every one of ER2-ER5 that they write. Nothing in any of the six runs
touches the ER1 conclusion.

The check runs on every build: `make` disassembles the dump once into
`orig_disasm.txt` (not committed) and runs `check_callee_save.py` for
ER0-ER5 against `check_callee_save.baseline`, the list of routines known
to write each register unsaved -- every one of them named and explained
above. A routine that is not in the baseline fails the build; one that
drops out of it is reported, not failed.

### The fitter's subtree, sixteen routines

The six routines under `curve_fit` that the previous section left as the
original's -- reached by the `fit_*` inline-assembly thunks that
`check_native` could not see -- are C now, and so is everything beneath
them: `app_fitter.c` holds the whole closure, sixteen routines and 3,131
instructions, rebuilt bottom-up against the annotated listings and each
checked at its own address before the one above it was written.

The leaves first. `ring_step` (`H'22D064`) walks the six curvature scales
at `H'05ED28` (`H'05ED24` indexed one-based by `H'05ED42`) from the
per-step table `H'058F1A` under the two cursors `H'05ED5C`/`5E`, and steps
the output cursor `H'05ED40` round the six. `side_point` (`H'22EC58`) puts
a point a distance off a segment on the side away from a third point;
`line_intersect` (`H'228794`) meets two lines given by point and heading,
vertical within a hundredth of the literal pi/2 and 3pi/2 (not the seeded
constants), parallel within a thousandth as doubles; `foot_point`
(`H'2286AE`) is the perpendicular's foot through them; `rail_walk`
(`H'21FC9E`) lays points along a segment every `H'05ED04` from a phase
`H'05ED10`, and `emit_point` (`H'22EF06`) fills a long step with points
every `H'021FC4` or so, offset by one of six phases at `H'020004`;
`link_pair` (`H'21E59A`) pulls two points together or apart by a scaled
distance, to the midpoint when they would cross (as a double).

Then the layer above. `outline_emit` (`H'21F3E8`) is the outline arm's
pair out, rails from the last pair's midpoints; `pair_emit` (`H'22BEDC`)
the satin arm's, each point blended toward the last pair by `1 - scale`;
`slot_emit` (`H'22A3E6`) chooses between them on `H'04E69E`/`H'05ED26`/
`H'04E6A2` after stepping the ring; `closing_pair` (`H'22703E`) places the
run's last pair by the ratio of the two scales, capped at two as a double;
`spread_pair` (`H'22EA74`) pushes the working pair apart by half the
excess of `H'05EDF2` over one; `narrow_tail` (`H'22E4AE`) interpolates the
point tables at `H'04EAFA`/`H'050A3A` across runs of rows flagged zero at
`H'05874C`; `gap_scales` (`H'228248`) takes the two offsets against those
tables and scales them; `fit_open` (`H'226C12`) opens the ring with
NOWHERE in every slot and one of three cursor moves; and `ring_settle`
(`H'220C3A`, 613 instructions) walks back round the ring pulling each
slot toward the one before it or pushing it toward the one behind until
the offsets agree within a quarter of the error, then sends the ring out.

Two facts of the original's ABI had to be found the hard way. `pair_emit`
takes R4 as an input it never sets: the slot number handed to
`emit_point` starts as the caller left it, and its only caller
`slot_emit` leaves the kind there -- the direct cases seed R4 to the
kind, and the C takes it from `kind`. And the C `side_point` takes its
six point arguments by value where the original takes eight pointers, so
every C caller derefs; the cases build the two stacks differently. The
routines that end in `move_to_target` get `movetgt_stub.py`'s recorder
over it on both images (the original's ABI over `H'22A29A`, the
rebuild's over the `_move_to_target` symbol), since past a few steps the
real planner ends in the boot ROM's serial service on either.

`fitter_routines.json` (`gen_fitter_cases.py`, run from the application
directory) has 193 cases, pointer targets in scratch at `H'05EF40`..
and the two ring tables at `H'05EFA0`/`H'05EFC8`. The first run of the
nine upper routines passed 181 of 184; the three failures were
`pair_emit` with the `emit_point` path and a non-zero kind -- the R4
input above -- and were a gap in the cases, not the code. With that, the
`fit_*` thunks are deleted from `app_native.h`, `curve_fit` and
`narrow_fit` call the C directly, and the frame spec's 2,449 cases --
`curve_fit` and `narrow_fit` among them, now running through the C
subtree -- pass as before, with the footprint unchanged.

Eighty-seven controls, eighty-six caught, one withdrawn. Nine survived
the first run and each said something about the cases rather than the
code: the `narrow_tail` seeds were linear in the row, so an interpolation
reproduced them exactly and two controls on it were invisible (the seeds
are quadratic now, and the "run at the end" cases had their run before
the end); the `ring_step` case helper seeded eight longwords from
`H'05ED24`, the last of which landed on the output cursor `H'05ED40` and
the scale cursor `H'05ED42` and overwrote what the cases meant to set
(seven now, and two controls on those cursors are caught); a
`ring_settle` seed had scale slot one already at 1.0, which is what a
kind-0 `ring_step` resets it to; and four wanted a boundary case each --
a rest under a hundredth with a gap smaller still, a shortfall phase
brought up from below zero, a ring slot whose two columns lie on opposite
sides of the working pair, the output cursor landing on six with a
fraction there. The one withdrawn: "a fresh start leaves slot zero" in
`pair_emit` sets the slot to 1 where the C could set 0, but that slot is
only ever handed to `emit_point` on the kind-3 tail, and `emit_point` on
a fresh start (`H'021FCE` just raised) records the point without reading
it; the slot dies with the call.

### 3. The arms `main_dispatch` still reaches natively

Rough sizes, counting to the first `RTS`. `H'20398C`, the largest, is
`hoop_place` (`app_extent.c`) now, `H'203380` is `hoop_nudge` with the same
helpers, `H'2096B0` is `settings_poll`, `H'20A934` is `link_command`
(`app_link.c`), and `H'20545A` -- the last and largest, at ~1,426
instructions -- is `sew_command` (`app_sew.c`). **No arm of
`main_dispatch` runs as the original any more.** `sew_command`'s three
leaves came across after it, so what the arms drive that is still native
is down to the small remainders below.

### 4. What is still native

Seven call targets, as `check_native` counts them, and all seven stay on
purpose: the prologue thunks (`H'20022A`-`H'200236` are `JMP @@` through
the RAM vectors at `H'04`-`H'18` and `H'58`; `H'200238` and `H'20023C` are
the interrupt enable and disable stubs; `H'200240` jumps into the flash
driver copied to RAM). The `H'209EEE` / `H'209C02` pair kept native for a
register leak is C now -- see section 1 for why the leak never mattered.

`check_native` sees the `nat_*` calls with a literal address, and for a
while that was not everything: six `fit_*` thunks in `app_native.h`
reached the original by an inline-assembly `JSR` it could not see, and
an earlier version of this section that said nothing was native was
wrong for them and the five originals beneath them. Those thunks are
gone -- the eleven are C in `app_fitter.c`, see "The fitter's subtree,
sixteen routines" -- so nothing under the segment fitter runs as the
original's bytes any more. One literal address of that kind is left in
`app_native.h`: `H'2010AC`, the double-precision comparison, which the
`nat_dcmp_*` helpers reach by an inline-assembly `JSR` because it answers
only in the CCR. It is the original's, below the image, `check_native`
does not count it, and it is the whole of what runs natively beyond the
seven targets above.
