# Taking a V1 embroidery module as well as a V3 one

V5.01 is the first application built to meet either generation of
embroidery module. The V1.47 machine shipped with a V1 module and the V3.01
machine with a V3 one, so neither original had to ask which was on the
link: each compared the module's version against its own and refused
anything else.

This build asks, and then speaks whichever protocol the answer calls for.

Everything below is sourced from three places and nothing else:

* **`../applicationv1`** — the C reconstruction of the V1.47 application,
  which is what a V1 module was actually spoken to by;
* **`../applicationv3`** — the same for V3.01, which this tree is a copy of;
* **`../EmbroideryModule/module_firmware_versions.md`** — the two module
  firmwares lined up instruction by instruction, which says what each one's
  own handlers expect.

The first two are the machine's side and the third is the module's. Where
they agree, a difference is settled. Where only one of them speaks, it says
so below.

---

## 1. How the generation is decided

`module_generation()` in `app_press.c`.

The module's seven identity bytes land in the reply buffer at `H'104C90`
from **message 5, sub-code `H'0D`** — and that is the whole reason this
works. Sub-code `H'0D` is seven bytes in both generations, at the same
sub-code, differing only in the module's own address for them (`H'028E90` in
a V3 module, `H'04440E` in a V1 one). So the one question that has to be
asked before anything version-specific is sent is a question both modules
answer the same way.

The bytes are the version string with the maker prefix off: `"V01.48"` from
a V1 module, `"V03.01"` from a V3 one. Byte 2 is the generation digit.

```
module_generation()  ->  1  the module said V01
                         3  the module said V03
                         0  nothing shaped like a version is there yet
module_link_v1()     ->  1  only for a V1 module
```

Nothing is cached and no RAM byte was allocated for a flag. The buffer is
inside the region `cold_start` clears, and the only thing that ever writes
it is `rx_msg_05`'s sub-code `H'0D` arm, so re-reading it is both cheap and
always current. **A module that has not spoken yet reads as "not V1", which
is the V3 path** — the original behaviour, which is the right default for an
unknown module and makes the whole of section 3 a no-op until a V1 module
has identified itself.

`.bss` could not have held a flag in any case: `app.ld` places it in the
`code` region, which is flash.

### `module_identify` had to change regardless

`module_identify()` compared five bytes of the reply against five at
`H'200103` — inside the application's *own* identity block. On a V3.01
machine that is `"V03.0"`, so a V3 module matched and nothing else did.

That test cannot survive the version bump on its own merits, never mind V1
support: this application calls itself **V05.05** and there is no V5 module,
so the self-comparison would have refused a **V3** module too. All three
callers answer a refusal with `link_claim(H'0B)` — give up on the module —
so the embroidery screens were unreachable the moment `vectors.S` said
`NMMV05.01`. The test is now "has the module named itself with a generation
this build knows", which is strictly more permissive: every module the
original accepted is still accepted, and the wait is the same `H'9C4` tries,
so a module that never answers still times out as before.

---

## 2. What is the same, and therefore left alone

The frame format did not change between the generations: a header byte with
the command in its high nibble and the parameter in its low one, `H'00`,
`H'FF` and `H'AA` refused as headers, no length field, a running 8-bit sum
as the checksum, `H'AA`/`H'FF` as acknowledge and refusal, ITU channel 1 as
the inter-byte timeout, the four receive states, the bit-count link probe,
and 512-byte blocks with a block index for the bulk transfers.

These messages are the same length in both and are untouched:

| message | length | |
| --- | --- | --- |
| 1 | `H'12` | the pattern's second record, stride `H'12` in both |
| 3 | `H'0C` | the request block |
| 4, 6 | header only | |
| 8 | 3 | |
| `H'0B` | 4 | |
| `H'0D` | `H'14` | |
| `H'0E` | header only | |

And these sub-codes of message 5:

| sub | | |
| --- | --- | --- |
| 1 | `H'400` | |
| 3 | computed, limit `H'3DB6` | |
| 5 | computed, limit `H'BBD` | |
| 6 | the status block | follows message 7, section 3 |
| 7 | the stitch data | |
| 8 | limit `H'7D00`, clamp 1 | |
| 9 | `H'0C` | |
| `H'0A` | header only | |
| `H'0D` | 7 | the identity, section 1 |

Where the module puts what it receives *does* differ for most of these —
its directory block moved by `H'80`, its transfer block by `H'D0`, its
settings block to a different area altogether — but that is the module's own
bookkeeping and never crosses the wire.

**Two app-side differences were considered and deliberately not switched**,
because neither is visible to a module.

* `tx_blk_sub7` works its last address out from a length in `H'11F53A`,
  where V1 has no such variable and compares against a fixed `H'100C69`.
  That changes which byte this machine decides to stop at, not what the
  frame looks like.
* **The PC bridge.** When a host is relayed through to the module, the
  V1.47 machine runs the relay loop itself — `link_bridge_pass` and
  `link_bridge_run` in `../applicationv1/app_sci.c`, which have no
  counterpart here — while V3 hands the line to the boot ROM through
  `rom_select_sci0()` in the transmit interrupt's message-6 answer. Both
  are started by **message 6**, which is header-only and identical on the
  wire, so the module sees the same thing either way. Which side does the
  relaying afterwards is the machine's business.

  The host functions themselves are a different matter, and there the V1
  module genuinely has less: see section 4.

---

## 3. What changes for a V1 module

Fourteen differences, over twenty-four places in the source — most have a
transmit half and a receive half — all of them in `app_sci.c` unless
stated. Each is marked `V5:` in the source with the evidence beside it, and
`grep -n 'module_link_v1()' *.c` lists every one.

### 3.1 The two dispatch tables are one entry shorter

V1's transmit type table (module `H'20B758`) has fourteen entries against
V3's fifteen (`H'213E1A`), and its receive command table (`H'20CC56`)
fourteen against `H'2155B4`'s fifteen. **Message `H'0F` is V3's addition.**
The bound follows: `(msg - 1) <= H'0D` instead of `H'0E`, in both
`isr_sci0_txi_body` and `isr_sci0_rxi_body`.

### 3.2 Message 2 — the slot record, and the only payload *relayout*

This is the difference the whole mode turns on, and the only one where
fields move rather than a length changing.

The record is sixteen bytes on a stride of sixteen here and **eleven bytes
on a stride of twelve** in the V1.47 machine (`H'1158FE + slot * H'0C`,
which is a `MULXU` by `H'0C` in V1's image and not a shift — 181 of the 218
indexed accesses into that block are preceded by `MOV.B #H'0C`/`MULXU.B`
and not one by a shift). The module keeps what it receives verbatim in its
second item table, so the wire layout *is* the module's layout and the
fields have to line up.

(The module's own address for that table — `H'02001C + idx * 16` in a V3
module against `H'020002 + idx * 12` in a V1 one — has a single agreeing
vote in the alignment and is a guess. The **record size** does not depend
on it: it is attested from this side twice over, by the frame length and
by the stride.)

| wire byte | V1 record | this build | what it is |
| --- | --- | --- | --- |
| 2 | `+0` | `+0` | scale across, `* 2 / 100` |
| 3 | `+1` | `+1` | scale down |
| 4 | `+2` | `+2` | — |
| 5 | `+3` | `+3` | — |
| 6 | `+4` | `+4` | default `H'5C` in V1, `H'5F` here |
| 7 | `+5` | `+5` | mirrored |
| 8 | `+6` | `+6` | turned, `* 5 - 180` degrees |
| 9 | `+7` | `+7` | — |
| 10 | `+8` | `+8` | — |
| 11 | `+9` | `+H'0C..0D` | **placement across** |
| 12 | `+H'0A` | `+H'0E..0F` | **placement down** |
| — | — | `+9, +H'0A, +H'0B` | no V1 counterpart — dropped |

**The placement pair is the find.** Both generations add it to half the hoop
and test the pattern's four corners against the hoop's own width and height,
so the quantity and its units are the same on both sides — but

* V1 (`module_hoop_fits`, `H'232F72` and `H'232F94`) reads it as two
  **signed bytes** at record `+9` and `+H'0A` and multiplies by **ten**;
* V3 (`H'244F14`) reads it as two **signed words** at record `+H'0C` and
  `+H'0E` and multiplies by **five**.

Same quantity, half the step. So converting is a halving one way
(`slot_place_to_v1`) and a doubling the other (`slot_place_from_v1`), and
the range narrows to what a signed byte can say: `±127 * 10`. A placement
past that is **clamped**, which is the most a V1 module can be told — the
alternative is to send a wrapped byte and have it move the frame somewhere
else entirely.

None of that rests on one reading. V1's offsets are attested by
`module_hoop_fits` and `module_design_draw` wanting the same pair, by
`stitch_reset_current` clearing `+9` and `+H'0A` as **bytes** where this
build clears `+H'0C` and `+H'0E` as **words**, and by `H'119F72`/`H'119F74`
— V3's own addresses for the pair — appearing nowhere in V1's image.

### 3.3 Message 7 — the status block is always eight

The twelve-byte form is V3's: its handler adds four more while bit 5 of
`H'114D51` is up. A V1 module's command 7 stores a flat eight bytes and
reads no such flag, so the four extra would run past its status block and
the next one would be taken as the checksum. Eight always.

### 3.4 Message `H'0C` — fifteen bytes, not twenty-one

The module's command C takes 21 bytes into `H'028244` in V3 and 15 into
`H'0281F0` in V1. The two named bytes that go in front of the block are the
same two on both sides (module `H'028244`/`H'028245` in V3,
`H'028201`/`H'028202` in V1, named by the same instructions in both images).

**This is the one inferred mapping in the file.** The six bytes V3 added are
taken to be at the **end** of the block, so a V1 module gets the first
fifteen. That follows from the block having been lengthened rather than
rearranged — but no reading of either image pairs the fields inside it, and
the V1 module's own two named bytes sit *above* its block where V3's sit
below, so what V1 keeps at `H'028201`/`H'028202` is not known. If this
message is the one that misbehaves with a V1 module, this is where to look.

### 3.5 Message 5, sub-code 2 — `H'AA` bytes, not `H'AC`

Module `H'028E98` against `H'028DC8`: two bytes shorter in V1.

### 3.6 Message 5, sub-code `H'0C` — three bytes, not four

Module `H'0282AE` against `H'028204`.

### 3.7 Message 5, sub-code `H'0E` — not sent at all

V1's sub-command table (module `H'20D0A8`) has thirteen entries against
V3's fourteen (`H'215A4E`). Sub-code `H'0E` is V3's addition, so a frame
carrying it would fall past a V1 module's bound and be taken for something
else. It is suppressed on transmit and dropped on receive.

### 3.8 Message 5, sub-code 4 — a six-byte header, not eight

The other structural difference, and unlike message 2's it is an
*insertion*. V1's six header bytes are V3's eight with bytes 4 and 5 taken
out:

| wire | this build | V1 | |
| --- | --- | --- | --- |
| 1 | length high | length high | |
| 2 | length low | length low | |
| 3 | `H'11F2B4` | `H'11EED6` | the plane |
| 4 | `H'11F2CE` high | **absent** | the 16-bit total V3 added |
| 5 | `H'11F2CF` low | **absent** | (module `H'0208B6`) |
| 6 | `H'1040BE` | `H'0FFFFC` | width |
| 7 | `H'1040BF` | `H'0FFFFD` | height |
| 8 | `H'1040C0` | `H'0FFFFE` | also the panel's busy byte |

The length and the payload offset follow from it. V1 has no 16-bit total,
so it `MULXU`s the two size bytes and takes the block offset off that, and
addresses the payload at that product **times the plane byte** — one
plane's worth per plane. V3 generalised the pair into a running total:
`rx_blk_sub4_arrived` adds `H'11F2CE` to the accumulator `H'11F2CC` after
every block and the offset comes from the accumulator. With one plane per
block the two are the same sum, which is what makes the mapping
believable. The accumulator is left alone in V1 mode, since nothing feeds
it. The index bias follows the header length: nine here, seven in V1.

> **Settled, and it was a bug in `../applicationv1`, not here — now
> fixed there too.** That tree's `rx_blk_sub4` biased the offset by
> **nine** while its end test used **six**, so its first payload byte
> landed two bytes below the block; its own transmit side used seven and
> was self-consistent. H'22AE54 in the ROM is `ADD.L #H'FFFFFFF9`, which
> is minus **seven**, against V3's `ADD.L #H'FFFFFFF7` at H'234764 — and
> the measurement agrees: section 6's sweep fits
> `base + width x height x plane + (index - 7)` exactly. So this build had
> it right. `applicationv1` now reads `off -= 7`, its comment records the
> immediate and how the 9 survived a re-read, and the kind of mistake — a
> **constant** carried over from V2, which no tool in that tree can see —
> is written up as section 9 of its `analysis/inherited_from_v2.md`.
> Nothing here changed.

### 3.9 Message 5, sub-code `H'0B` — the ceiling is V1's *larger* one

`H'13880` (80,000 bytes) against V3's `H'11940` (72,000), cut down to the
low word either way. This is the size of the module's bulk area B, and it
is the one limit that is bigger in the older module. Using V3's on a V1
module would only truncate early — but it would truncate a design the
module could have taken.

> **Neither ceiling can actually be reached.** The length is
> `H'AF * (n + 1)` and `n` is a single byte, so the most it can be is
> `H'AF * H'100` = 44,800 — below V3's 72,000 and V1's 80,000 alike. The
> difference is real in the code and correct as written, and it is dead in
> both builds. Said here so that nobody later reads a passing test over it
> as evidence of anything.

### 3.10 Message 9's parameter means nothing

V3 added it: a non-zero parameter sets bit 0 of the module's `H'FFFED9`,
and this machine mirrors that into bit 0 of `H'114D51`. A V1 module's
command 9 handler is three instructions and a branch and never looks past
the first byte, so whatever arrives there means nothing and the bit is not
raised.

### 3.11 Message 3's "the frame moved" flag, both ways

The only place a byte's **meaning** changes rather than its length.

* V3 ORs bit 3 into the parameter nibble and clears it with an AND, leaving
  the other bits as whatever the message before set; its module takes bit 3
  and bit 0 out separately.
* V1 **assigns the whole nibble**: `H'0C` for moved, nought for not. Every
  one of its eight direction handlers does `MOV.B #H'0C` and a store
  (`H'23682E` and its siblings), and its module compares the whole byte
  against `H'0C`.

`H'0C` has bit 3 set and nought has it clear, so either module would read
the *move* correctly from V1's values — but V1's assignment flattens bits 0
to 2, which a V3 module reads as meaning of its own. So each generation
gets its own form, through `link_param_move_set()` and
`link_param_move_clear()`, which replace all seven sites (two in
`app_panel.c`, five in `app_module.c`).

The receive half is `rx_frame_done`'s case 3. V1 (`H'22B424`) compares the
**whole byte** against `H'0C` and writes its answer on **every** path:
`H'22B432` branches to the "answer one" store when the direction byte is
nought, and `H'22B43C` branches to the same store when the parameter is
`H'0C`, so only a direction that came back with something other than `H'0C`
puts it down. V3 looks only when a direction was asked for, and has a
second half — bit 0 into `H'114D76` — whose V1 counterpart is V2 RAM named
nowhere in V1's image, so it is not done for a V1 module.

### 3.12 Two sequence steps are skipped

* `module_stop_sequence` (`app_press.c`) step three sends **message
  `H'0F`**. A V1 module has no handler for it, so the step is skipped and
  the sequence moves on — which is what that step already does when the
  link is busy, by design. The V1.47 machine has no counterpart of this
  step at all: `applicationv1` carries the routine as transcription with no
  V1 address.
* `module_ask_time` (`app_module.c`) sends **message 4 with parameter
  `H'0E`** to ask how long the design will take. The frame itself would be
  legal — message 4 is header-only in both and both modules file the
  parameter away — but the V1.47 machine never sends it (its counterpart is
  likewise unplaced transcription), and what a V1 module does with `H'0E`
  in its completed-command-4 byte is not known. The frame is not sent; the
  second half of the routine works the estimate out locally and advances
  the caller either way.

### 3.13 Sub-code 4 ends an empty block five bytes earlier

Both ways, and found by the differential test in section 6 rather than by
reading.

Sub-code 4 is the bulk transfer, and a block of nothing is a thing that
happens. V1 tests for it in the header, at **wire index 2** — the arm that
carries the length's low byte:

* transmitting, V1 ends the frame there (`state := 2`, send the checksum)
  when the length it just assembled is zero — `applicationv1`'s
  `tx_blk_sub4` case 2, which is one arm of a jump table and so has no
  address of its own to cite;
* receiving, V1's index 2 is `rx_length_low`, which is the OR **with the
  zero test behind it** — `rstate := 4`, the frame is over.

V3 has neither. Its index 2 is the OR alone and the bare length byte, and
it catches a zero length at the **first payload byte** instead — index 9 in
its own header. Written that way, a V1 module with nothing to send would
get five more bytes than V1.47 would have sent it, and a V1 module sending
nothing would have its frame run five bytes past where it ended. Five,
because V1's header is seven long and V3's is nine, so the payload arm V3
tests in is five indices further on than V1's index 2.

So both arms now carry V1's test under `v1`, and the V3 arms are untouched.
The receive side simply calls `rx_length_low`, which this build already has
for the other sub-codes and which is V1's routine exactly.

> The index **bias** is a separate thing and does follow the header: seven
> transmitting and receiving in V1, nine in V3. Section 3.8, and the
> `applicationv1` note under it.

### 3.14 The colour pictures -- planes, not records

Found on a real machine: with a V1.48 module the design area of screen
`H'23` stayed blank. The pictures were arriving complete, at the right
address; what they *are* differs, and section 3.8 stopped at the header.

* A V3 module sends a run of **records** at `H'104D4A`, each four words
  (width in bytes, height, and the picture's own place) and then its bytes.
* A V1 module sends **bare planes**, one a colour, each the size of the
  whole picture: `H'1040BE` bytes by `H'1040BF` rows, the two out of
  sub-code 4's header. V1.47 (`H'22E77A`, `H'22E510`) multiplies the two by
  the colour's index and centres the result, with no place of its own.

Read as a record, the first eight bytes of plane nought are the top left
corner of the picture, which is blank in most designs -- so every colour
came out nought by nought and nothing was drawn. `module_colour_record`
(`app_module.c`) now answers for both, which covers its two callers,
`module_colour_bitmap` and `module_colour_overlay`.

Checked against the V1.47 ROM, both driving the same V1.48 module image in
the simulator: designs 1, 5 and 8 (6, 14 and 2 colours) come out the same
to the pixel over the design area, the blinking crosshair apart.

### 3.15 The minutes do not count down

`module_minutes_left` divides by the stitch totals at `H'11A650` and
`H'11A658`, which only arrive in answer to message 4 with `H'0E` -- the one
section 3.12 does not send. With a V1 module they stand at nought and the
label said "1min" from the first stitch. V1.47 does not count down at all,
so with a V1 module the whole design's estimate is left where it is.

---

## 4. What a V1 module will not do

These are V3 features with nothing behind them on a V1 module. No code
change makes them work; they are listed so nobody looks for the bug.

* **Message `H'0F`** and its reply — the eight values about the pattern
  being stitched.
* **Sub-code `H'0E`** — the sixteen bytes into the module's `H'020411`.
* **The twelve-byte status block.**
* **Request-block bytes `+A` and `+B`.** A V1 module receives all twelve
  bytes of message 3 and stores them; nothing in its code reads the last
  two.
* **Action codes `H'20`, `H'21`, `H'30` and `H'40`** in request byte `+8`.
  A V1 module clears the byte and does nothing. It handles the other seven.
* **Host functions `H'50`, `H'A0` and `H'C0`** — select the PC card, select
  module memory, directory page 3. A V1 module has no storage selection at
  all, every function but `H'08` is refused without a card, and a function
  it does not have is never completed: the handler strips the code and
  leaves bit 0 set, so a host polling the register reads `H'0001`
  indefinitely.
* **Finer placement than ten units.** Section 3.2: a V1 module's placement
  step is twice this build's, and the value is clamped to a signed byte.

---

## 5. Verifying it

`../../tool/compare_routines.dart` runs the whole spec against the original
V3.01 ROM. Because **nothing in section 3 does anything until a V1 module
has identified itself**, the V3 path is testable exactly as before:

```
make
./mergeapp -a app.bin -m ../Bernina180_20260816.bin -o /tmp/appv5.bin
cd ../.. && dart run tool/compare_routines.dart \
    bernina_artista180/applicationv5/routines.json \
    --symbols bernina_artista180/applicationv5/app.sym \
    --rebuilt /tmp/appv5.bin
```

Give each parallel run its own `--rebuilt` image: the harness re-reads it
for every case.

**Ten cases were added** to `hand_cases.json`,
`isr_sci0_{txi,rxi} msg=05 sub=04 i=04` through `i=08`. Sub-code 4's
dispatch had to be restructured for V1's shorter header (section 3.8), and
the suite covered that sub-code only at indices 0 to 3 and 9 — so the five
header bytes whose dispatch moved were the one piece of the V3 path with no
case over it. They pass, which is what says the restructuring is
byte-for-byte what the original did.

Two existing fills were also corrected rather than marked as expected to
differ. `f249` and `f658` seeded the reply buffer and the identity block
with five synthetic bytes that merely matched each other, which exercised
the old exact-compare rule and nothing real. They now carry `"V03.0"`, a
version string a module could actually send, so both the original and this
build accept it for the same reason — and the two negative cases, a wrong
first byte and a wrong fourth, still fail on both sides. `f190`, which
`module_kind_screen`'s cases use, already did it this way.

### The V1 path is not covered by this spec

Every case runs against the V3.01 ROM, which has no V1 mode to compare
against, so **no case in the suite exercises a single line of section 3**.
What the suite does prove is the other half: that the V3 path is unchanged.

`tools/v1mode.sh` covers the switch points instead. It drives the two link
interrupts in the simulator with the reply buffer seeded `"V01.48"`, then
`"V03.01"`, then left empty, and checks the length or the destination each
one decides on — 28 checks over every length in section 3, message `H'0F`'s
bound, sub-code `H'0E`'s suppression, and both directions of the placement
conversion including its two clamps, the colour picture and the minutes.

```
tools/v1mode.sh                     # builds and merges if it has to
```

That is a smoke test for the switch, not a proof that a V1 module would be
happy with what it receives. Two things it cannot reach:

* **The field mappings it cannot judge** — it checks that message `H'0C`
  sends fifteen bytes, not that they are the right fifteen (section 3.4).
* **The module's own reaction.** Settling that needs either a real V1
  module on the link, or a model of one driven from
  `../EmbroideryModule/application` — which is a reconstruction of the
  **V3** module, so a V1 model is not a small job either.

The middle course is section 6, which has now been done — and against the
V1.47 ROM itself rather than against `applicationv1`.

### The failures the version bump used to cause, and the stamp

`applicationv5` failed **163 of its 6,813 cases before any of this work**,
and none of it was about the module. It was the version bump.

`config_block_check` asks the flash one question: was the settings block
down there written by a firmware that laid it out the way this one expects?
The original answered it by comparing the identity block at `H'200100`
against the copy at `H'57FFB0` — and `H'200100` is also the string the
configuration screen displays. One field doing two jobs. So `NMMV05.01`
changed the answer: the strings differed, `settings_save(1)` ran, and the
settings block **and the whole pattern queue behind it** were erased and
reprogrammed on every start-up. `vectors.S`'s own comment warned about
exactly this.

The two jobs are separated now. `config_stamp` in `app_flash.c` is a
constant of its own and the only thing the check compares; `H'200100` is
left to the screen. Its value is the string the original wrote, because
that is what is in the field on every machine that has run V03.01 — so
coming to this build from there the stamp already matches and the settings
survive the upgrade. **It is not a version, it is a layout number** that
happens to be spelled as the version which first wrote this layout, and it
changes only when the settings block's layout does. That cost 151 of the
163 failures.

Three more were hand-written cases that used the identity block as data
rather than as a version: `str_compare (identical strings)` compared
`H'57FFB0` against `H'200100` and was "identical" only because those were
once the same string, and `mem_copy`/`mem_copy_long` copied eight bytes out
of `H'200100` because it is a handy run of non-zero bytes. The first now
compares a string against itself and the other two read `H'57FFB0`, which
is outside the window `mergeapp` splices and so reads the same in both
images. All three are version-independent now, which is what they should
always have been.

That leaves **three**, and they are correct: `screen_body_4B` and
`screen_body_1E` draw the version on the screen, so one digit of one glyph
differs and the pixel rows it covers differ with it. They are pinned rather
than excluded, in `expect_differ.json` — 45 addresses with the original's
value at each, which `compare_routines` reads as a strict requirement: an
extra difference or a changed one still fails. `build_routines.py` folds
that file in, and errors if it names a case that no longer exists.

The pin is not taken on trust. Rebuilding with the displayed version set
back to `NMMV03.01` makes all three report "expected a difference and found
none" — all 45 addresses agree exactly — and the two images differ at
**one byte**, `H'200105`, `'3'` against `'5'`. So the whole remaining delta
of this build against the original V3.01 is that one character.

**6,823 cases, 6,823 pass, 0 fail**, three of the passes pinned.

---

## 6. The differential test: this build against the V1.47 ROM

`tools/v1mode.sh` asks whether the V1 switch takes effect.
`tools/v1_differential.dart` asks whether what it switches to is **right**:
it runs the real V1.47 application ROM's own link interrupts and this
build's side by side on the same inputs and compares the bytes that reach
the wire.

```
dart run bernina_artista180/applicationv5/tools/v1_differential.dart
```

from the repository root. Exit status is zero only if every row agrees.
`--also-v1` adds `applicationv1`'s reconstruction as a third side, which is
worth doing when that tree has changed; the default two sides are this
build and `artista180_v1_flat.bin`, because the ROM is the authority and
the reconstruction is a stand-in for it. It reads that tree's merged image
from `/tmp/appv1_merged.bin`, so build it first —
`cd ../applicationv1 && make && ./mergeapp -a app.bin -m ../artista180_v1_flat.bin -o /tmp/appv1_merged.bin`
— and do not do that while a `tools/check.sh` run of that tree is in
flight, because it is the same path.

### Why the comparison is possible at all

**The whole link state block is a single constant shift of `H'3DE`.**
`H'11EEC0` in V1.47 is `H'11F29E` here, and every field of both the
transmit and the receive block follows: the message, the sub-code, the byte
out, the checksum, the index, the announced length, the recorded address,
the base pointer, the plane. Twenty-one fields, one offset. So a case can
pour the same logical state into both machines and read the same fields
back out.

What did **not** move by a constant is the data the messages are read
*from* — the slot record, the slot index, the pattern record, the module's
geometry bytes, message 8's own sub-code byte, and the four separate pairs
the various sub-code lengths are computed from. Each of those is named on
both sides at the top of the tool. **Those mappings are section 3's
evidence, so this is a test of the logic given the mapping, not a test of
the mapping.** An unseeded one is worse than useless: it reads whatever the
two images happen to hold and manufactures a difference that means nothing,
which is what all five of the first run's "failures" were.

Where a build reads through a base *pointer* the case supplies — sub-code
4's bulk block, both directions — the case points both sides at one
absolute address and seeds the block there. Then nothing needs mapping and
even the computed destination addresses are directly comparable.

### What it covers

169 rows:

* **every message, 1 to `H'0F`**: the header byte it puts on the wire at
  index 0, and the length it announces — transmitting and receiving.
* **every sub-code of message 5, 1 to `H'0E`**: the same two.
* **message 2's whole frame, byte for byte** — the relayout of section 3.2,
  with each build's own record seeded to the same quantities, the placement
  pair as a signed byte on one side and a signed word on the other. All
  thirteen wire bytes agree and the frame ends at the same index.
* **sub-code 4's whole frame**, both directions, including the destination
  each side computes for every payload byte and the block read back
  afterwards.
* **sub-code 4 with nothing to send**, which is where section 3.13 is.
* **message 2 driven as a received frame**, the wire bytes fed into RDR0 on
  both sides and the records read back as quantities afterwards.

Driving a received byte needs the simulator's SCI channel rather than
memory: `RDR` is read-only to the CPU and a `--poke` of `H'FFFFB5` has no
effect, which is why this is a Dart tool and not another shell script
around `call_at.dart`.

### What it found

Two real differences, both in section 3.13, both now fixed, and each
confirmed load-bearing by taking the fix out again and watching the row
fail. And one thing settled: the bias question under section 3.8. A sweep
of the ROM over index, plane and both geometry bytes fits
`base + width x height x plane + (index - 7)` exactly, so the bias is
seven on both sides of a V1 frame, this build is right, and
`applicationv1`'s `off -= 9` was wrong.

**And it found a third difference, in another tree.** Run with
`--also-v1` the test reported ten rows where `applicationv1` disagreed
with the ROM and this build agreed with it — four payload destinations
and six bytes of the block itself. That is the bias above, caught as a
measurement rather than as a reading. `applicationv1` reads `off -= 7`
now and all three sides agree on all **169** rows.

### What it still does not cover

* The **field mappings**, as above, and for the same reason
  `tools/v1mode.sh` cannot: agreeing on fifteen bytes is not agreeing on
  *which* fifteen (section 3.4 is still the one inferred mapping).
* The twelfth difference, **section 3.12**, which is in
  `module_stop_sequence` and `module_ask_time` rather than in a frame.
* **The module's own reaction**, which needs a real V1 module on the link
  or a model of one.
