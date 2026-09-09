# The sewing machine ↔ embroidery module serial protocol
## The embroidery module's side

Read out of the module's own firmware (SRMV03.01) in
`MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin`.

**Status.** All three SCI0 handlers -- the receive-error handler
(`H'215328`), the receive handler (`H'21543C`) and the transmit handler
(`H'213C1A`) -- are now reconstructed in C and verified byte-for-byte against
the original: **170 cases** in `application/sci_routines.json`, covering both
command sets, every sub-command, the link probe on both paths and the
checksum in both directions. Doing that corrected several things in this
document that had been read wrongly from the disassembly; they are marked
**[corrected]** below.

**How much to trust this.** Both directions have been rebuilt in C and run
against the original in a simulator, comparing every byte of memory each side
changed (`application/*_routines.json`, 488 passing cases in all). What the
handlers *do* is therefore established, not inferred. What remains inference
is what the protocol is *for* -- the names given to message types, the
reading of the bit-count probe as speed detection -- and those are still
marked **(unverified)**. Several statements in the first draft of this
document were wrong until the reconstruction caught them, which is a fair
measure of how much weight disassembly alone deserves.

This document covers the module end only. The sewing machine's side is a
separate dump and is not described here, though the protocol is close to
symmetric and the module's transmit table is a good guide to what the machine
must accept.

---

## 1. The physical link

The module talks to the machine on **SCI channel 0**. `H'201C16`, the chip
bring-up (reconstructed and verified), sets it up:

| register | value | meaning |
| --- | --- | --- |
| `SMR0` | `H'00` | asynchronous, 8 data bits, no parity, 1 stop bit, φ clock |
| `BRR0` | `H'05` | see below |
| `SCR0` | `H'50` then `\|= H'10` | receive enable, receive interrupt enable, transmit enable |

With the machine's **φ = 11.0592 MHz**, the H8/3003's asynchronous bit rate
is `φ / (32 × (BRR + 1))`:

```
BRR = H'05   ->  11059200 / (32 × 6)  =  57600 baud
```

So the application link runs at **57,600 baud, 8N1**. This is worth noting
against the boot ROM, which uses `BRR = H'11` on the same channel — 19,200
baud — for its download protocol. **The two protocols are different and run
at different speeds**: the boot ROM's is a flash-loader command set (single
letters, hex digits), the application's is the binary frame protocol
described here.

The bring-up also points DMAC channel 1 at the SCI:

```
IOAR1A = H'B3   (the low byte of TDR0, H'FFFFB3)   DTCR1A = H'04
IOAR1B = H'B5   (the low byte of RDR0, H'FFFFB5)   DTCR1B = H'05
```

so the hardware is wired for DMA transmit and receive — but the interrupt
handlers move every byte themselves, one at a time, and nothing observed so
far enables those channels. The DMA path looks vestigial. **(unverified)**

`H'21688E`, called whenever the module finishes or abandons a transmission,
clears `SCR0` bit 7 (transmit-empty interrupt) and drives `P9DR` bits 0–1
high. Those two port pins are set high in the bring-up as well and no code
was found that ever clears them, so their role is **unclear** — they may be a
line-direction or enable control, but that is a guess and is not asserted
here.

---

## 2. Frame format

Every frame in both directions begins with a single **header byte** that
carries two nibbles:

```
    bit 7            4 3            0
       +--------------+--------------+
       |   command    |  parameter   |
       +--------------+--------------+
```

The receive handler splits it (`H'21543C`):

```
    H'0208A1  =  header >> 4      the command,   1..F
    H'0208A2  =  header & H'0F    the parameter, 0..F
```

and the transmit builders reassemble it the same way — every one of the
fifteen builders starts with the identical four shifts and an OR:

```
    H'02088B  =  (H'020889 << 4) | H'02088A
```

The payload that follows is command-specific. There is **no length field in
the frame**: each command handler knows, or works out from its first payload
bytes, how many bytes to expect, and stores that in `H'0208A8`. Frames are
therefore self-delimiting only if both ends agree on the command set.

A running **byte sum** is kept at `H'0208A4`. The common per-byte tail
(`H'216620`) does, for every byte received:

```
    H'0208A6 += 1            the byte counter within the frame
    H'0208A4 += the byte     the checksum accumulator
```

The accumulator is a plain 8-bit sum of the received bytes. Where it is
*checked* has not been located — the receive path only ever adds to it, and
the error handler decrements it by one when it drops a byte. **(unverified)**

### Multi-byte numbers

16-bit values are **big-endian**: the high byte arrives first. The pattern
appears throughout, e.g. command 8:

```
    byte 2:  H'020424  = received << 8
    byte 3:  H'020424 |= received
```

---

## 3. Framing, timing and timeouts

**ITU channel 1 is the inter-byte timeout.** The bring-up sets
`TCR1 = H'A3` (count at φ/8, clear on GRA compare) and `GRA1 = H'FFFF`, and
leaves the channel stopped. Then:

* the first byte of a frame **starts** the timer (`TSTR` bit 1 set) and zeroes
  `TCNT1`;
* every subsequent byte **zeroes `TCNT1`** again, in the receive handler,
  before anything else;
* the end of a frame **stops** the timer.

At φ/8 from 11.0592 MHz, a full count of `H'10000` is

```
    65536 × 8 / 11059200  ≈  47.4 ms
```

so **a gap of about 47 ms inside a frame is a timeout**.

The compare match is *not* vectored — `TIER1` is never enabled, only `TIER3`
and `TIER4` are. Instead the main loop **polls** `TSR1` bit 0 and calls
`H'21689E` when it is set. That polling is visible in the reconstructed and
verified code (`startup_phase_init`, `phase5_enter`).

`H'21689E`, the timeout handler, does:

```
    stop ITU1, zero TCNT1
    H'02089E = 0          abandon the receive frame
    H'020886 = 0          abandon the transmit state
    H'21688E()            drop TIE, raise P9DR bits 0-1
    H'FFFED4 |= H'40      raise the timeout flag in the status word
    H'FFFED8 &= ~H'03
    H'FFFEE5 = 0, H'FFFEE6 = 0
    clear TSR1
    if H'020889 != 9:  H'020889 = 7 and queue a transmission
```

So a timeout aborts both directions, records itself, and — unless the module
was already sending message type 9 — **answers with message type 7**, the
status block. That makes type 7 the module's "here is where I am" recovery
message.

---

## 4. The receive state machine

`H'02089E` holds the receive state:

| value | meaning |
| --- | --- |
| `0` | idle — the next byte is a header |
| `1` | receiving a frame body |
| `2` | a block finished but more blocks follow (bulk transfers only) |
| `4` | frame complete -- the next byte is the checksum |

Working registers:

| address | role |
| --- | --- |
| `H'0208A3` | the byte just received (a copy of `RDR0`) |
| `H'0208A1` | command nibble |
| `H'0208A2` | parameter nibble |
| `H'0208A6` | byte counter within the frame (0 = header) |
| `H'0208A8` | expected payload length, set by the command handler |
| `H'0208A4` | checksum accumulator |
| `H'0208AA` | address the last payload byte was stored at |
| `H'02089F` | block index for bulk transfers (× `H'200` = 512) |

On each received byte the handler reads `RDR0` into `H'0208A3`, clears
`RDRF`, zeroes `TCNT1`, and then:

* **if idle**, splits the header into `H'0208A1` / `H'0208A2`, clears the
  counters, sets state 1, and starts the timeout timer;
* dispatches through the table at **`H'2155B4`** on `H'0208A1 - 1`, bounds
  checked: a command outside 1..F goes straight to the tail.

**[corrected] `H'00`, `H'FF` and `H'AA` are rejected as headers**, not
accepted. This document previously had the test the wrong way round. They are
the link bytes -- idle, NAK and the sync pattern -- and a frame that starts
with one is abandoned on the spot. Any other byte is a valid header.

**What a completed frame does** (`H'21670A`), run once the checksum has been
confirmed. This is the consumer this document previously could not find; each
command raises the flag `main_dispatch` polls for it:

| cmd | action on a good frame |
| --- | --- |
| `1` | `H'FFFED7` bit 2 -- which is what asks for `phase5_enter` |
| `3` | `H'FFFEE5` = 1; and if `H'0203D7` is set, parameter bit 3 goes to `H'FFFEF8` and bit 0 to `H'FFFEFE` bit 0 |
| `4` | `H'FFFEE6` = the parameter |
| `5` | `H'FFFED8` bit 1 cleared |
| `9` | `H'FFFED9` bit 7 set |
| `D` | parameter 1 sets `H'FFFEF5`, parameter 2 sets `H'FFFEF6` |

A command handler is entered once per byte, and uses `H'0208A6` to decide
what this byte means. Setting `H'02089E = 4` ends the frame.

---

## 5. The receive command set

Fifteen commands, dispatched from `H'2155B4`. "Length" is what the handler
puts in `H'0208A8`; the header is byte 0.

| cmd | handler | payload | destination | what it is |
| --- | --- | --- | --- | --- |
| `1` | `H'2156F0` | `H'12` (18) | `H'0201DC + idx×H'12` | write an **item record**; byte 1 is the item index, clamped to `H'1B` |
| `2` | `H'215776` | `H'10` (16) | `H'02001C + idx×16` | write the **second item table**; byte 1 is the index, same clamp |
| `3` | `H'2155F0` | `H'0C` (12) | `H'0203D4`… | write the **request block** — see §8 |
| `4` | `H'215802` | none | — | header only; completes immediately |
| `5` | `H'215A2C` | varies | varies | **sub-dispatcher** — see §6 |
| `6` | `H'21581C` | none | — | header only; completes immediately |
| `7` | `H'215836` | 8, or 12 if `H'FFFED9` bit 5 | `H'FFFED4`… | write the **status / control block** — see §8 |
| `8` | `H'2158AE` | 3 | `H'FFFEE4`, `H'020423`, `H'020424` (16-bit) | mode byte (from the parameter nibble) plus a 16-bit value |
| `9` | `H'21563A` | none | `H'FFFED9` bit 0 | a non-zero parameter nibble **sets `H'FFFED9` bit 0** |
| `A` | — | — | — | no handler; falls to the common tail |
| `B` | `H'215666` | 4 | `H'0203F8`, `H'0203FA` | two 16-bit values |
| `C` | `H'215920` | `H'15` (21) | `H'028244`… | a 21-byte block |
| `D` | `H'215994` | `H'14` (20) | `H'028E7A`… | a 20-byte block — the **settings block** `slot_table_init` reads |
| `E` | `H'2159DE` | none | `H'028E8E` | **stop / abort**: the parameter nibble is written to `H'028E8E`, the frame state is reset and the timer stopped |
| `F` | `H'2163C0` | 8 | structured | only valid with parameter `1`; dispatches per byte through `H'2163EC` |

**Command E is the emergency stop.** `H'028E8E` bit 0 is tested at the top of
both stepper interrupt handlers (`H'211894` for X, `H'2119B4` for Y): when
set, they clear it, force both axis busy counts to 1, stop ITU channels 3 and
4 and clear their status flags — the motors halt on the spot. Command E is
also the only receive command that resets the frame machinery itself, so it
works even mid-frame. It additionally writes `H'BB` to `H'FFFEF4` if that
byte was non-zero. **(unverified — read from disassembly)**

---

## 6. Command 5: the bulk sub-commands

Command 5 uses its parameter nibble as a **sub-command**, dispatched from
`H'215A4E` on `H'0208A2 - 1`.

The bulk ones share a shape: bytes 1–2 are a big-endian **length**, the rest
is payload written to `base + (H'02089F × H'200) + counter - 3`. A length of
zero completes the frame at once. When a block finishes, the handler sets
state **4** if the length was below `H'200` (the last block) and state **2**
otherwise (more blocks follow) — so a transfer longer than 512 bytes is sent
as a sequence of blocks with `H'02089F` as the block index.

| sub | handler | destination | what it is |
| --- | --- | --- | --- |
| `1` | `H'215B18` | `H'024080` | bulk block — the work area `H'FFFD2A` points at |
| `2` | `H'215BD2` | `H'028E98` | bulk block — the area `H'FFFD36` points at |
| `3` | `H'215C8C` | `H'024480` | bulk block; a length above `H'3DB6` raises a bit in the status word |
| `4` | `H'215D6A` | structured | a 9-byte parameter frame — see below |
| `5` | `H'215F60` | `H'0282BC` | bulk block; byte 3 also goes to `H'0282C0` and `H'FFFED8` |
| `6` | `H'216128` | `H'FFFED4`… | the status / control block again, 8 or 12 bytes |
| `7` | `H'2161A0` | **`H'028F48`** | **the design stitch data** |
| `8` | `H'21625A` | `H'03C7C8` | bulk block |
| `9` | `H'21632C` | `H'0203DF`… | `H'0C` (12) bytes |
| `A` | — | — | no handler |
| `B` | `H'216036` | `H'011940` | bulk block |
| `C` | `H'216374` | `H'0282AD`… | 4 bytes |
| `D` | `H'215AD0` | `H'028E90` | 7 bytes — the **identity** bytes `slot_table_init` compares |
| `E` | `H'215A86` | `H'020411`… | `H'10` (16) bytes |

**Sub-command 7 is how a design is loaded.** `H'028F48` is exactly the base
the stitch stepper walks — `stitch_step` (`H'202D7A`, reconstructed and
verified against 29 cases) reads its X/Y pairs and escape commands from
`H'028F48 + H'FFFD64`. So the machine pushes stitch data into the module with
command 5 sub 7, and then drives the module through it with the request block.

### Sub-command 4's parameter frame

Dispatched per byte through `H'215D8A`:

| byte | destination |
| --- | --- |
| 1–2 | `H'0208A8`, a 16-bit count |
| 3 | `H'0208B3`; if zero, also clears `H'0208B4` |
| 4–5 | `H'0208B6`, 16-bit |
| 6 | `H'0282BE` |
| 7 | `H'0282BF` |
| 8 | `H'0282C0` |

On completion, if the count is zero the frame ends, `H'0282C0` is copied into
`H'FFFED8`, and `H'0208B4` / `H'0208B8` are advanced by a block offset built
from `H'02089F << 9`. This looks like the header of a paged transfer — a
start address, a length and a mode. **(unverified)**

---

## 7. The transmit side

The module's outgoing messages mirror the incoming ones. `H'020889` holds the
**message type** and `H'02088A` the parameter; `H'2167F2` queues a
transmission, and the transmit-empty handler (`H'213C1A`) builds the bytes.

`H'2167F2` (called from reconstructed code, so its callers are verified):

```
    H'02088C = 0, H'02088E = 0, H'020888 = 0
    if H'020886 == 0:            (transmitter idle)
        H'020886 = 1
        H'020890 = 0             (length)
        H'020887 = 0
        note the message type in H'FFFED8's bits
    SCR0 |= H'20   (TE)
    SCR0 |= H'80   (TIE)
```

`H'020886` is the transmit state:

| value | meaning |
| --- | --- |
| `0` | idle |
| `1` | build the next byte (dispatch on the message type) |
| `2` | last byte handed over |
| `3` | draining |
| `4` | **waiting** — this is the state the link probe runs in |
| `5` | probe answered "many bits" |
| `6` | sending a block; retries until `H'020890 < H'200` |
| `7` | abort |
| `8` | sending a short reply |

`H'02089D` counts retries; **five** consecutive retries give up.

**The outgoing checksum** is accumulated by the send step at `H'2152F2`, one
byte at a time, into `H'02088C` -- and transmit state 2 is what puts it on
the wire. So both ends compute the same running sum over the same bytes, and
each checks the other's. The module's own acknowledge byte comes out of state
8 instead, carrying whatever `H'02089B` holds: `H'AA` or `H'FF`.

### Type 5's sub-commands

Type 5 mirrors receive command 5 and has its own sub-dispatcher at
`H'21443C`. The bulk ones share the shape of `tx_bulk` -- a 16-bit length
capped at `H'200` per block, then the payload -- but **each works out its
total length differently**, which is the part that cannot be guessed:

| sub | source | total length |
| --- | --- | --- |
| `1` | `H'024080` | `H'0400`, a constant |
| `2` | `H'028E98` | `H'00AC`, a constant |
| `3` | `H'024480` | `H'024482 × H'024483 × min(H'024080, H'1B) + H'AE`, capped at `H'3DB6` |
| `5` | `H'0282BC` | `H'0282BC × H'0282BD + 5`, capped at `H'0BBD`. Its payload offset is one lower than every other sub-command's |
| `7` | `H'028F48` | **scanned, not computed** -- see below |
| `8` | `H'03C7C8` | the word at `H'028F46`, capped at `H'7D00` |
| `B` | `H'04D2D0` | `H'AF × (H'02409C[item] + 1)`, capped at `H'1940` |

Every cap raises status word bit 5.

**Sub-command 7 sizes its block by walking the design.** It steps through the
stitch data in pairs looking for the `80 81` end-of-design marker, counting as
it goes, and stops at the marker or at `H'200` bytes. Landing exactly on
`H'200` sets `H'02089A`, and the next call sends a zero length on the
strength of it -- which is how a design that ends flush with a block boundary
is terminated. It then compares the block's start against the design's last
byte, recorded at `H'020764`, and zeroes the length if it has run past.

**Sub-command 4 is the read counterpart of the receive side's bounded
write**, from a base at `H'020896`. **[corrected]** The two are not
symmetric: both raise status bit 5 when the address runs past
`base + H'10000`, but the receive side then redirects its write to
`base + H'FFFF` while this one **flags the overrun and reads out of range
anyway**.

Message builders are dispatched from **`H'213E1A`** on `H'020889 - 1`:

| type | builder | length | source | mirrors |
| --- | --- | --- | --- | --- |
| `1` | `H'213F30` | `H'12` | `H'0201DC + idx×H'12` | receive command 1 |
| `2` | `H'213FD2` | `H'10` | `H'02001C + idx×16` | receive command 2 |
| `3` | `H'21407A` | `H'0C` | `H'0203D4`… | receive command 3 |
| `4` | `H'21412E` | header only | — | receive command 4 |
| `5` | `H'21441A` | header only | — | — |
| `6` | `H'214168` | header only | — | receive command 6 |
| `7` | `H'2141A2` | 8 or 12 | `H'FFFED4`… | receive command 7 — **the status block** |
| `8` | `H'21422A` | 3 | `H'020423`..`H'020425` | receive command 8. **Its parameter comes from `H'FFFEE4 & H'0F`, not `H'02088A`** -- the only builder that overrides it |
| `9` | `H'213E56` | header only | — | — |
| `A` | — | — | — | none |
| `B` | `H'213E8C` | 4 | `H'0203F8`..`H'0203FB` | receive command B. Its length field says 2 -- a count of 16-bit values, not bytes |
| `C` | `H'2142B4` | `H'15` | `H'028243`… | receive command C |
| `D` | `H'214354` | `H'14` | `H'028E7A`… | receive command D |
| `E` | `H'2143C2` | header only | — | after the header it resets the transmitter and sends nothing more |
| `F` | `H'215138` | 8 | per-item tables | receive command F read back -- and **without** that command's `H'1C` gate |

The message types the **reconstructed, verified** code actually sends are:

| where | type | param | meaning |
| --- | --- | --- | --- |
| `startup_phase_init` (`H'201998`) | `9` | — | start-up phase announcement |
| `phase5_enter` (`H'20192E`) | `5` | `6` | entered phase 5 |
| `session_end_sequence` (`H'2017F6`) step 2 | `5` | `6` | design ended |
| `ready_sequence` (`H'202790`) step 7 | `5` | `9` | ready sequence complete |
| timeout handler (`H'21689E`) | `7` | — | status block after a timeout |
| receive error handler (`H'215328`) | — | — | sets state 8 and sends `H'FF` |

---

## 8. Motion and hoop control

This is the part of the protocol that moves the frame, and it works by
**shipping two blocks of state across the link** rather than by discrete
"move to X,Y" commands.

### The request block — machine → module

**Receive command 3** delivers twelve bytes to `H'0203D4`…`H'0203DF`. The
main loop (`main_dispatch`, `H'20112A`) tests them in order, and each one
selects exactly one handler. This mapping is from the reconstructed
`app_dispatch.c`:

| byte | when non-zero | handler |
| --- | --- | --- |
| `H'0203D4` / `H'0203D5` | either set | `ready_sequence` (`H'202790`) — the eight-step bring-the-frame-up sequence |
| `H'0203D6` | | `H'20545A` |
| `H'0203D7` | | `H'203380`, or `H'20398C` if `H'FFFEFE` bit 0 |
| `H'0203D8` | `1`, `2` or `4` | motor load / start / `H'213B94` |
| `H'0203D9` | | a display/pattern path |
| `H'0203DA` | | **`stitch_step`** — see below |
| `H'0203DB` | | a key code |
| `H'0203DC` | | **an action code** — see the table below |
| `H'0203DD` | | `H'20F250` |
| `H'0203DE` | | `H'20DBBA` |
| `H'0203DF` | | `H'2109B0` |

Each handler clears its own byte when it finishes, so the block is a set of
one-shot requests, not a level-triggered state.

### `H'0203DC`: the action codes

| code | what it does |
| --- | --- |
| `H'01` | `H'207C1A` |
| `H'02` | `H'213B94`, then clears `H'FFFDBB` and `H'FFFDBA` |
| `H'04` | clears `H'FFFED8` bits 0–1 and `H'FFFED7` bit 3 |
| `H'10` | `H'210A30` |
| `H'12` | `H'210CFA` |
| `H'13` | `H'210DB0` |
| `H'14` | `H'210A1C`, whose return value becomes the next code |
| `H'20` | **park the frame** — `park_and_restore` saves the live position and moves to the parked target at `H'0203E0` |
| `H'21` | **restore the frame** — the mirror image |
| `H'30` | **move to origin** — `move_to_origin`, a four-step move via `X=0,Y=H'0018` then `X=0,Y=H'0DAC` |
| `H'40` | sets `H'0206A6` bit 3 — a **card** request; see §9 |

`H'20`, `H'21` and `H'30` are reconstructed and verified (34 cases in
`handlers_routines.json`), so those three are solid.

### `H'0203DA`: stepping the design

The byte is split:

```
    bits 7-6   direction     bits 5-0   count
```

| direction | meaning |
| --- | --- |
| `H'C0` | forward, counting only escape commands |
| `H'80` | forward, counting every stitch |
| `H'40` | backward, counting only escape commands |
| `H'00` | backward, counting every stitch |

`stitch_step` walks that many units of design data from `H'028F48 + H'FFFD64`,
accumulating the frame position at `H'FFFD50` (X) and `H'FFFD52` (Y). Each
stitch is a signed X byte and a signed Y byte, **doubled** before they are
applied, with opposite sign conventions on the two axes:

```
    forward    X -= a×2    Y += b×2
    backward   X += a×2    Y -= b×2
```

An X byte of `H'80` is an escape and the next byte is a command. This is all
reconstructed and verified (29 cases).

### The status block — both directions

**Receive command 7** (and command 5 sub 6) writes eight bytes — twelve if
`H'FFFED9` bit 5 is set — starting at `H'FFFED4`. **Transmit type 7** sends
the same range back. The bytes in it:

| address | role |
| --- | --- |
| `H'FFFED4`–`5` | a 16-bit **status / error word** |
| `H'FFFED6` | **hoop size selector** |
| `H'FFFED7` | motion status bits (end of design, at start, etc.) |
| `H'FFFED8` | phase gates |
| `H'FFFED9` | configuration straps: bit 1 = a clock/speed variant, bit 2 refuses `H'30`, bit 4 an attachment, bit 5 extends this block to 12 bytes |
| `H'FFFEDA` | the end-of-session sequence step, low two bits |

Status word bits the serial code itself sets:

| bit | set by | meaning |
| --- | --- | --- |
| 0 | `H'215328` | SCI **overrun** (`ORER`) |
| 2 | `H'215328` | SCI **framing error** (`FER`) |
| 4 | `H'21543C` | set on one receive path |
| 5 | `stitch_step` | ran past the end of the design |
| 6 | `H'21689E` | **frame timeout** |

### Hoop sizes

`ready_sequence` step 6 turns `H'FFFED6` into six 16-bit bounds at
`H'0203E0`…`H'0203EA` (reconstructed, verified):

| `H'FFFED6` | bounds written to `H'0203E0`…`H'0203EA` |
| --- | --- |
| `H'07` | `05EA 0712 0000 0BB8 060E 07D0` |
| `H'05` | `0622 097E 0000 0DAC 060E 0A28` |
| `H'03` | `0830 0726 0000 0BB8 03E8 0514` |
| `H'01` | `0280 0726 0000 0BB8 0258 0190` |
| anything else | `0000 0BB8 0000 0BB8 0000 0000`, and `H'0203D5` = 2 |

If `H'FFFED9` bit 4 is set, all of that is overridden: `H'FFFED6` is forced to
`H'01` and the bounds become `099C 0D66 0190 0D48 0258 0190`.

---

## 9. Link establishment and status detection

The module does not detect the link by handshake bytes. It uses a **bit
count**, in two places, and both look like a break/sync probe rather than a
protocol exchange.

**In the error handler** (`H'215328`), when the transmit state is 4 (waiting)
and no frame is in progress: the timer is stopped, `RDR0` is read, and the
number of **set bits** in the byte is counted:

```
    more than 4 bits set  ->  H'020886 = 5,  queue a transmission
    4 or fewer            ->  H'020886 = 6,  queue a transmission
```

**In the receive handler** (`H'21543C`), when the transmit state is 4: the
same eight-bit population count, but with a genuinely different rule -- it
brackets rather than thresholds:

```
    3 to 5 bits set   ->  H'020886 = 6
    otherwise         ->  H'020886 = 5
```

Both are reconstructed and verified. The asymmetry is real: a byte of two set
bits gives state 5 here and state 6 in the error handler.

A byte arriving at the wrong baud rate, or a line break, produces a framing
error and a garbled byte whose bit count is characteristic — so this is very
likely **speed or presence detection**: the module works out from how many
bits survived whether the other end is there and running at the rate it
expects. It is described here as what the code does; the intent is inferred.
**(unverified)**

`H'00`, `H'FF` and `H'AA` arriving as a header, while the transmit state is
not 4, abandon the frame -- see §5. `H'AA` is the classic alternating sync
pattern and is also the protocol's ACK; `H'FF` is its NAK.

A header arriving while the transmitter is mid-message (state neither 0 nor
4) is a **collision**: the module drops its transmitter, waits about ten
delay units, restarts, and raises status word bit 4.

`H'FFFEE8` is the **link mode word**. It is set to `H'FD` and to `H'01` on
different completion paths in the transmit handler, and the reconstructed
`link_teardown` (`H'2018F2`) treats **zero as "the session is over"** — when
it goes to zero, the design pointer, the stitch pointer and two flags are all
cleared and `H'FFFED7` bit 4 is dropped. `main_dispatch` reads it at the top
of every pass.

The retry limit is **five**: `H'02089D` counts transmit retries, and on the
fifth the module stops the transmitter and gives up on the message.

---

## 10. The PCMCIA card

**There is no serial command that reads the card.** This is worth stating
plainly, because it is the opposite of what one might expect.

The card lives in the module's own address space — the design card is mapped
at `H'280000`, with a second region at `H'C00000`–`H'E00000` — and the module
reads it itself. `settings_bringup` (`H'20B5BA`, reconstructed and verified)
walks the card directory locally: three chained big-endian reads through
`H'20C038` get to the design area, then it scans for two four-byte markers
(`80 80 80 8A` for a design header, `80 81 80 89` for an entry) and fills a
per-block size table (`H'0206F4` or `H'020724`) and a bitmap (`H'0206B0` or
`H'0206B4`) with what it found.

None of that state appears in any transmit builder. Searching all fifteen
builders for the card tables, block counts and bitmaps returns nothing.

So the division of labour is:

* **the module owns the card** — it detects it, reads its directory and
  counts the designs, entirely on its own;
* **the machine drives it indirectly**, through the request block: action
  code `H'40` sets `H'0206A6` bit 3, and `settings_bringup` is gated on bit 2
  of the same byte;
* **stitch data reaches the module over the link**, via command 5 sub 7 into
  `H'028F48` — the same buffer `stitch_step` walks.

Whether the module copies a selected card design into `H'028F48` locally, or
the machine reads the card through some other path and sends it back down as
sub-command 7, is **not established**. The `H'0206A6` gating is the thread to
pull; `H'20D876`, the card-detect routine, and `H'20C038`, the directory
reader, are both still unreconstructed.

---

## 11. What is not established

* **Transmit state 5**, the retry path. It delays through `H'216938`, which
  calls `H'20022A` -- the boot ROM's `serial_service`, which blocks in this
  dump's protocol state -- so neither the original nor the rebuild returns
  under the harness. The same is true of the receive handler's collision
  path. Both are reconstructed; neither is covered by a case.
* **The FER and ORER arms** of the error handler. The SCI model owns `SSR`,
  so a framing or overrun error cannot be presented through the harness.
* **`P9DR` bits 0–1.** Set in three places, cleared nowhere found.
* **The DMA path.** Configured for SCI0 transmit and receive, apparently
  unused.
* **The machine's side.** Everything here is the module's view. The machine's
  firmware is a separate dump.

The most productive next step for the protocol specifically is to reconstruct
the three SCI0 handlers (`H'21543C`, `H'215328`, `H'213C1A` — 324
instructions between them). They are currently `RTE` stubs in the rebuild, so
nothing in this document has been executed and compared against the original;
reconstructing them would put the whole frame layer under the same
byte-for-byte harness as the rest.
