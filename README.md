# sim_h83003 — an H8/3003 Simulator

An interactive simulator for the Hitachi/Renesas **H8/3003** microcontroller
(H8/300H CPU core, advanced mode), built with Flutter for desktop, mobile and
web. It follows the same scheme as the companion `sim_6502` application: a
live register panel, a hex memory view, a disassembler, a profiler, and
Pause / Step / Run controls with breakpoints.

Reference: *Hitachi H8/3003 Hardware Manual* (REN_e602055_h83003), section 2
(CPU) and appendix A (instruction set).

The purpose is to try and reverse engineer the Bernina Artista 180 sewing
machine which uses the H8/3003 CPU. It is to the point where it can run
the Artista 180 firmware dumped directly from an Artista 180.

## Getting a checkout to the point where it can verify

The simulator needs Flutter and the standard desktop C++ toolchain:
Visual Studio C++ tools on Windows, Xcode/Clang on macOS, or GCC/Clang on
Linux. The native CPU library is built and bundled automatically by a Dart
build hook; desktop tests also need that compiler. Web and mobile retain
the Dart CPU path. The firmware
reconstructions under `bernina_artista180/` need two more things, because
they are not just built but CHECKED -- every rebuilt routine is run against
the original in the memory dump and compared byte for byte:

    tool/setup_toolchain.sh

builds binutils and gcc for `h8300-elf` (no distribution ships that target
any more) and fetches Flutter if `dart` is not already on PATH, then
resolves the package. It skips whatever is already installed, so re-running
it is cheap. `--install-deps` lets it install the host build prerequisites
with apt-get or brew; without that flag it reports what is missing and stops
rather than installing anything behind your back.

The gcc build is the slow part -- tens of minutes. The configure flags in
the script are the ones this tree was built with, and changing them changes
the code generation, which changes what the comparison sees.

## The simulated machine

- **CPU** — the full H8/300H instruction set in advanced mode (the only mode
  the H8/3003 supports): eight 32-bit general registers ER0–ER7 (each usable
  as E/R 16-bit halves and RH/RL 8-bit quarters; ER7 is the stack pointer),
  a 24-bit program counter, and the CCR (I UI H U N Z V C). All 62
  instruction types are implemented, including MOV in every addressing mode,
  8/16/32-bit arithmetic and logic, signed and unsigned multiply/divide,
  DAA/DAS, the full bit-manipulation set, shifts/rotates, Bcc/JMP/JSR/BSR/
  RTS, TRAPA/RTE, LDC/STC/ANDC/ORC/XORC, SLEEP and EEPMOV.
  MOVFPE/MOVTPE are treated as illegal, as on the real H8/3003.
- **Cycle counting** — per-instruction state counts from table A-1
  (advanced mode, on-chip two-state accesses).
- **Memory** — the 16-Mbyte (24-bit) address space is *sparse*: it is
  divided into 256 banks of 64 Kbytes, and a bank is only allocated the
  first time it is written. Unallocated memory reads as `H'00`. The memory
  view dims unallocated rows; the disassembly view sweeps only allocated
  regions and shows the gaps between them; the profiler's counters use the
  same banked scheme.
- **Exceptions** — the advanced-mode vector table at `H'000000` (32-bit
  entries): reset (vector 0), NMI (7), TRAPA #0–3 (8–11), IRQ0–7 (12–19).
  Exception entry pushes CCR:PC24 as one longword and sets the I bit; RTE
  restores it. The NMI and IRQ0 buttons on the control bar raise external
  interrupts; SLEEP halts the CPU until an interrupt wakes it.
- **On-chip RAM** — `H'FFFD10`–`H'FFFF0F` (512 bytes, pre-allocated), per
  the mode 3/4 memory map. The 8-bit absolute addressing mode (`@aa:8`)
  targets `H'FFFF00`–`H'FFFFFF` as on the real chip.
- **A/D converter** — simulated (manual section 14): registers at
  `H'FFFFE0`–`H'FFFFE9`, eight inputs AN0–AN7 multiplexed into the four
  result registers (AN0/AN4 to ADDRA, AN1/AN5 to ADDRB, and so on), 10-bit
  results left-justified, single and scan modes, the 266/134-state
  conversion time selected by `CKS`, and the ADI interrupt. Each input's
  voltage is settable, which is how the touch panel is driven.
- **DMA (DMAC)** — all four channels are simulated (manual section 8):
  registers at `H'FFFF20`–`H'FFFF5F`, short address mode (I/O and repeat
  modes, increment or decrement, byte or word) and full address mode
  (memory to memory, auto-request burst or per-trigger, with independent
  source and destination address control). Transfers fire on the programmed
  activation source — an ITU compare match, or an SCI transmit-empty or
  receive-full — and clear that source as the hardware does, so an
  SCI channel driven by DMA really moves bytes. `DEND` is raised when the
  count runs out and `DTIE` is set. Transfers happen between instructions
  rather than by stealing exact bus cycles.
- **Timers (ITU)** — all five channels are simulated (manual section 10):
  registers at `H'FFFF60`–`H'FFFF9F`, counters clocked at φ, φ/2, φ/4 or φ/8
  per `TCR`, compare match against `GRA`/`GRB` with the counter-clear modes,
  overflow, and the three interrupts per channel. External clock inputs
  (TCLKA–TCLKD) are not modelled, so a channel selecting one stays still.
- **Serial EEPROM** — the artista 180 keeps its settings in a small 24Cxx-
  style part hung off two port pins, and the firmware bit-bangs I2C at it:
  SDA on P4 bit 7, SCL on bit 6. There is no I2C controller in the chip, so
  every edge is a write to the port's data or direction register, and the
  model answers from the bus side: start and stop conditions, the control
  byte, the word address, page-buffered writes committed on the stop,
  current-address and sequential reads, and the acknowledge -- which it
  gives by pulling SDA down through the same external-pin layer a switch
  would use, since SDA is open-drain and the CPU's own pull-up holds it up
  otherwise. Off by default; see the EEPROM view below.
- **Serial (SCI)** — both channels are simulated (manual section 13):
  registers at `H'FFFFB0`–`H'FFFFB5` and `H'FFFFB8`–`H'FFFFBD`, transmit
  timing derived from `BRR` and the clock select, clear-only status flags,
  and the four interrupts per channel. Register values are mirrored into
  memory so the memory view and disassembler show what the CPU reads. The
  remaining on-chip peripheral registers are still plain memory.

## Using it

- **Memory view** — tap a byte to edit it or set a data breakpoint
  (pauses Run on any read/write of that address). The Go to button jumps
  anywhere in the 16-Mbyte space.
- **Disassembly view** — tap a row to set/clear an instruction breakpoint.
  A JSON symbol table (`{"label": address}`) can be loaded to show labels;
  a `<name>_sym.json` next to a loaded hex file is picked up automatically.
- **Screen view** — the machine's LCD: 320×240 pixels at 2 bits each, four
  grey levels, four pixels per byte with the most significant bits leftmost,
  80 bytes per scan line, 19200 (`H'4B00`) bytes in all. The panel is
  positive-mode, as the real machine is: a stored 0 leaves the cell undriven
  and shows as the light background, 3 is full black, so a blank buffer
  renders as a blank screen. The Invert button renders it the other way up.
  The frame buffer defaults to `H'040000` and can be pointed elsewhere from
  the header, since the SED1351's start-address registers can move it. The
  panel repaints on display updates, independently of the throttled memory
  and disassembly views.

  **Clicking the panel presses the touch screen.** The artista 180 reads a
  4-wire resistive panel through the A/D converter. By default the simulator
  drives X on AN5 and AN1 (ADDRB), and Y on AN4 and AN0 (ADDRA), using the
  top eight bits of each conversion. Driving both inputs of each pair keeps
  readings stable as the firmware scans channels. Dragging moves the touch;
  releasing drives these inputs to zero. **Run must be active** for the
  firmware to process input; while paused, pressing only changes the input
  voltages. Hold briefly to allow the firmware's debounce scans to settle.
  Readings close to zero can mean no touch, but there is no general `H'4C`
  cutoff or top-third dead zone: the bundled firmware accepts lower Y values.
  The strip under the panel shows the readings being injected, and
  **Calibrate** adjusts channels, paired inputs and the endpoints of the
  linear pixel-to-reading map. Loading a program, flash image or snapshot
  initializes these endpoints by inverting the four calibration floats at
  `H'57FFA0` when valid. This matters across firmware dumps: V2's Y range is
  roughly `H'60-H'F7`, not `H'00-H'F0`. Without that adjustment a centre press
  can land near the top of the firmware's hit-test area. Missing or invalid
  calibration leaves the manual `H'00-H'F0` defaults, reported in **Calibrate**.
- **SCI view** — the two serial channels. Shows `SMR`, `BRR`, `SCR`, `TDR`,
  `SSR` and `RDR` with their addresses and values, the `SCR` and `SSR` bits
  as labelled flags, the framing and bit rate the registers currently
  describe, and a hex dump of every byte the program has put on the wire.
  The SCI is simulated rather than faked: `TDRE` and `TEND` follow a real
  character time computed from `BRR` and the clock select, the status flags
  are clear-only as the hardware makes them, and the channel raises
  ERI/RXI/TXI/TEI when its interrupt enables are set — so a polled transmit
  loop completes instead of spinning, and the bytes show up here.
- **ITU view** — the 16-bit integrated timer unit. Shows the shared registers
  (`TSTR`, `TSNC`, `TMDR`, `TFCR`, `TOER`, `TOCR`) with the per-channel start
  bits, then a card for each of the five channels: whether it is running, its
  clock source and counter-clear source, the live `TCNT` with its `GRA`/`GRB`
  targets (and `BRA`/`BRB` on channels 3 and 4), a progress bar towards the
  GRA compare match, the raw `TCR`/`TIOR`/`TIER`/`TSR`, and the status and
  enable flags. The timers really count: `TCNT` advances at the prescaler
  rate selected in `TCR`, compare matches set `IMFA`/`IMFB` and can clear the
  counter, overflow sets `OVF`, and each channel raises its IMIA/IMIB/OVI
  interrupts when `TIER` enables them.
- **DMA view** — the four DMA controller channels. Each card shows the mode
  (short or full address), whether it is enabled, and the live state: in full
  address mode the source and destination addresses with a progress bar over
  the transfer count; in short address mode each half's memory address, its
  fixed I/O address and the direction, its activation source and mode, and
  the DTE/DTIE flags. The header counts transfers performed.
- **IO view** — a graphical picture of the GPIO ports (4–9, A–C, plus the
  input-only port 7): one row of abutting bit boxes per port, bit numbers
  above. Bits configured as outputs in the port's DDR are red with the
  driven DR value (0/1) inside; input bits are green; positions without a
  pin are dimmed. Register values are read live from the on-chip register
  addresses (`H'FFFFC5`…`H'FFFFD7`), which a reset initializes to the
  manual's mode 3/4 values.
- **EEPROM view** — the serial EEPROM on port 4. Switch the model on and the
  device answers; leave it off and both pins are ordinary port bits, which
  is how the simulator behaved before this existed.

  The array is kept in a **JSON file**, `eeprom.json` by default, chosen with
  Browse. It is written back whenever the machine commits a write, so what
  one session put in is there in the next; it is meant to be read and edited
  by hand, sixteen bytes to a row in hex, and a flat `{"bytes": {"A9": "3C"}}`
  map is accepted as well for when only an address or two matters. A file
  that is not there yet is not an error — the part starts blank and the file
  appears on the first write — but a file that is there and cannot be parsed
  stops the model coming on, rather than being overwritten with a blank
  array.

  The view shows the contents as a hex dump, the addresses the firmware is
  known to use with what they mean and their values decoded, the live bus
  state and address counter, and a log of what has gone past. Booting the
  artista 180 firmware fills it in: `H'A9` and `H'AA` are the two end stops
  of the presser-foot lift, written from the configuration block in flash at
  start-up and again by the handwheel trim, which adds `H'28` before storing.

  One thing the log makes plain: each write is followed by a read of the
  address *after* the one written. The firmware's write-and-verify reads back
  through the device's own address counter, and a real part leaves that one
  past the byte just written — so the check compares the wrong byte and says
  no, which is why none of its twelve callers looks at the answer. There is a
  tick-box to leave the counter where the verify expects it, for when that
  matters more than matching the datasheet.
- **Profile view** — switch the profiler on (top bar), Run, and see the
  hottest data addresses and instructions.
- **Watch view** — two questions a breakpoint cannot answer. A breakpoint
  says "stop here"; these say **stop when this is true** and **who wrote
  that**. Between them they replace most of what `tool/` used to be: a
  program written again with a different test compiled into it.

  **Stop when** takes a condition and pauses Run the moment it holds,
  *before* the instruction it holds at, so "stopped" means "about to execute
  this". Numbers are hex, because that is how every address in this machine
  is written everywhere else; a leading `#` makes one decimal.

  ```
  [11B10E].w == 77            the panel is asking for clr
  pc >= 208E7A && pc < 208F00 execution has entered key_scan
  [FFFFC7] & 4                the sewing light has come on
  er0 != 0 && [200004].l == 3F0000
  cycles > #25000000          a fixed distance into the boot
  ```

  `[addr]` reads a byte, `.w` a word and `.l` a long, big-endian as the H8
  is; the address can be worked out (`[11B10E + 1]`). Registers are read by
  name — `pc`, `ccr`, `cycles`, `sp`, `er0`-`er7`, `r0`-`r7`, `e0`-`e7` and
  the flag letters. `&&` and `||` short-circuit, so a condition can guard
  its own reads. A condition that will not parse says why under the field
  rather than in a snack that has gone by the time you look back at it, and
  one that cannot be evaluated at run time stops rather than throwing out of
  the run loop. Resuming runs the instruction it stopped on before asking
  again, so Run does not sit on the same instruction for ever.

  **Record writes to** takes an address or a range (`11B10E-11B10F`) and
  logs every write that lands in it: the cycle count, the address of the
  instruction that did it — its own address, not wherever the fetch had
  reached — the address written, and what was displaced. A write that
  changed nothing is marked as such, because the firmware rewrites the same
  value constantly and a log that does not say so is mostly noise. The log
  is capped and shows newest first. Both the condition and the watch list
  are saved to `~/.h8simrc` with the rest of the session.
- **Responsiveness while running** — Run executes in short batches inside a
  16 ms frame timer with a time budget, so the window stays interactive and
  Pause takes effect immediately. The disassembly is only re-swept when the
  contents of memory actually change (an edit, a file load, the demo), not on
  every repaint: sweeping a loaded firmware image is a ~400 ms job over
  roughly two million instructions, and doing that each frame is what makes
  an emulator feel hung. If a program writes code at run time, the
  Disassembly pane's **Re-scan** button forces a fresh sweep.
- **Files** — loads **Intel HEX** (with type 02/04 extended addressing),
  **Motorola S-records** (S1/S2/S3, with S7/S8/S9 entry points) and **flat
  binaries** such as raw memory dumps. The format is detected from the file's
  contents, so there is nothing to select. A binary carries no address of its
  own, so the app asks where to put it — a file exactly the size of the
  address space is recognised as a full dump and offered at 0. All-zero 64K
  blocks are skipped rather than allocated, which keeps a 16-Mbyte dump from
  reserving every bank. Saves allocated memory as Intel HEX. On desktop, a
  file named on the command line is loaded at startup (binaries at 0):

  ```bash
  flutter run -d macos --args dump.bin
  ```
- **Back — stepping backwards.** Switch on *Keep history* in Settings and
  the **Back** button walks the machine backwards an instruction at a time.
  It is enabled while the CPU is halted, unlike Step: sitting on a fault and
  wanting to see what led to it is the reason it exists.

  Most H8 instructions change one register and the flags and touch no memory
  at all, so a record is small. It is kept as flat words rather than an object
  per instruction, which works out at about **25 bytes an instruction** —
  a million steps of history in 24 MB, where an object apiece would be six
  times that. The depth is chosen in Settings, which also shows how many
  instructions are held and what they are costing.

  The journal alone cannot put back a *peripheral*: a timer counts into its
  own counter rather than working it out from the clock, so winding the clock
  back leaves the timer where it was — and a machine that looks right and
  then takes an interrupt that never happened is worse than no rewind at all.
  So the machine's state outside memory, which is small, is also kept every
  128 instructions. A step back winds memory and the registers to the last
  kept point, puts that state back, and replays the few instructions in
  between. What comes out is the machine as it actually was, peripherals
  included, and stepping forward again retraces the same run exactly.

  When the history has been trimmed past the last kept state, a step back
  over a peripheral write says so rather than quietly being approximate.

  Recording makes the machine run about **1.4× slower** (measured over five
  million instructions of the artista 180 boot), so it is off unless asked
  for — in Settings, or `"history": {"enabled": true}` in `~/.h8simrc`.
- **Registers** — tap any register or CCR flag to edit it.

## Running the pair: machine and embroidery module

The embroidery module has an H8/3003, firmware and hoop of its own,
simulated in the sibling checkout `sim_embroiderymodule`. The two are joined
at SCI0 and the pair is the whole test rig for anything that crosses that
link -- a frame leaves one, arrives at the other, and the hoop moves or it
does not.

There are two ways to run it, and they are not interchangeable.

### Both processors in one window

```bash
cd ../sim_embroiderymodule
flutter run -t lib/pair_main.dart
```

One window, one process, no socket: the machine's image in the CPU the
window owns and the module's in a second one beside it, their SCI0s wired
together, and the run loop bringing the second up to the first's cycle count
after every batch of instructions. The window is the machine's -- its screen,
its buttons, its debugger -- with a **Hoop** pane showing what the module did
and a **Pair** pane reporting the module's state and how far apart the two
clocks are.

It picks a machine image and a module image whose versions agree, because an
unmatched pair opens the module screen and then silently refuses the
embroidery screen behind it -- which looks exactly like a broken link. In
this checkout that is the NMMV03.01 machine dump with the SRMV03.01 module.
Name your own with a path and `--module`; a pair that does not agree is
loaded anyway with the mismatch spelt out beside the window title.

Measured on that pairing, against the socket arrangement below, with the
same walk through the UI to the progress page and the same 155M cycles of
held pedal:

| | two processes, clocks held | one process, cycle-coupled |
|---|---|---|
| effective clock | 0.6 to 0.72 MHz | **20.1 MHz** |
| worst clock skew | 24,316 states | **26 states** |
| shaft revolutions | 7, then the hourglass stop | **73, still sewing** |
| run-to-run variation | every run differed | **identical, byte for byte** |

Faster than the hardware it is simulating, three orders of magnitude tighter
on the clock, and repeatable -- which the socket pair never was. The
repeatability is not a bonus so much as the point: a bug that only happens
when the scheduler is unkind is a bug nobody can bisect.

The reason it is so much faster is not that anything was optimised. The
socket pair's speed is made of handshakes, and a handshake between two
operating-system processes costs what the scheduler charges -- about 240 a
second on this host, however the waiting is written. In one process the two
cycle counters are two fields in the same heap and there is nothing to
negotiate: what was a 4,096-cycle lead limit becomes the length of one
instruction, and it costs nothing to hold.

What it cannot do: every debugger pane belongs to the CPU the window owns,
which is the machine's. The module's code is not steppable there. The
mechanism is in [lib/cpu_pair.dart](lib/cpu_pair.dart) and knows nothing
about sewing machines -- a pair is two CPUs and the channel joining them --
which is what lets it live here with the chip while the machine-and-module
wiring lives in the package that has both images.

### Two windows over a socket

Still the only way to debug the module's own code, and the only way to run
one end on another machine. In the SCI tab of each window:

| | sim_h83003 | sim_embroiderymodule |
|---|---|---|
| Channel | SCI0 | SCI0 |
| Transport | TCP | TCP |
| Far end | *(empty -- it listens)* | `localhost` |
| Port | 5556 | 5556 |
| Hold clocks | on | on |
| Clock phi | 11059200 | 11059200 |

**Hold clocks is not optional in any real sense.** The firmware at each end
measures the other's answers in its own cycles: state H'0D of the machine's
module state machine allows the module about 88,000 of them to answer a
request for the next stitch, and the exchange takes up to 80,000, so the
worst-case margin is about 6,000 cycles and the typical one about 26,000.
Everything below is about keeping the delays inside that.

**Leave both windows at Max and nothing will work.** Each then advances at
whatever rate its own workload allows, the two rates are never the same, and
the faster end runs the slower one's timeouts out.

**Asking for a rate the host cannot deliver is the same mistake wearing a
number.** A host that cannot sustain 8 MHz *twice over* does not refuse the
setting. The short end just runs slow, and nothing used to say so. The SCI
tab now does, on every rebuild of the pane:

> Run speed is set to 8.000 MHz. This host is only managing 4.812 MHz of it.
> That is the drift: a rate the host cannot reach is a ceiling, both ends hit
> a different one, and the link fails with nothing to show for it.

So set a Run speed low enough that **both** windows report they are getting
it, and read that line rather than assume. But it is necessary and not
sufficient, and the temptation to treat it as a cure is worth resisting:
paced to a matched 2 MHz, with CPU to spare at both ends, the link is
visibly healthy -- 46,000 bytes exchanged, not one lost-home event, the walk
reaching the progress page and the pedal engaging -- and the shaft does not
turn once. Held, the same walk sews.

| | both asked 8 MHz, drifting | both holding 2 MHz, matched | clocks held |
|---|---|---|---|
| shaft revolutions | **0** | **0** | **7 to 55** |
| motor modes seen | 04, 00 -- braked, then idle | 04, 00 | 01, 02, 03, 04 |
| lost-home events | 0 | 0 | 1 |
| module to machine bytes | 406 | 46,456 | 5.4M, clock records included |

With Hold clocks on, each end's cycle counter goes down the bridge beside
the SCI's own bytes and neither end runs more than a lead limit ahead of the
other. The wall clock stops mattering -- the pair runs at the speed of its
slower half instead of failing, however slow or busy the host is.

It costs the tenth speed in the first table, for the reason given there, and
it buys two things besides correctness:

- **It works across a network**, because what the two ends agree about is
  cycles rather than time. `TcpLink` binds to loopback only and on purpose --
  it hands out control of the simulated machine -- so reach another host with
  an SSH tunnel (`ssh -L 5556:localhost:5556 there`) rather than by opening
  the socket up. Without the switch, a second host buys each simulator a
  whole machine to keep time with but puts the network's latency inside that
  26,000-cycle margin: about 3.2 ms of round trip at 8 MHz, which a LAN will
  fit and anything routed will not.
- **A breakpoint in one window stops the other**, within the lead limit,
  which is what makes one side of a conversation inspectable. The one-process
  pair does the same thing within one instruction.

#### Why the clock shares the bridge's socket

Not an economy. Two TCP connections have no order between them, so a reply
byte can still be sitting in the data socket while a clock record from after
it has already arrived on the other one -- and the near end, satisfied that
the two clocks are in step, runs its timeout out. On one socket TCP will not
reorder the stream, so when this end sees the far end at cycle N it already
holds every byte the far end sent before N. That is the guarantee the
firmware's timeouts actually need. The first version of this used two sockets
and lost about one step request in forty on a busy host.

The cost is that the bridge stops being a bare byte stream, so the far end
has to be another simulator with Hold clocks on too. It says hello in four
bytes and anything that does not answer in kind is reported in the pane
rather than guessed at -- but do not switch it on against a pty, socat, the
burner or a real machine. A pair joined by real serial ports cannot carry any
of it, and depends on both hosts genuinely keeping the modelled clock.

The reasoning, the measurements and the wire format are in
[lib/peer_clock.dart](lib/peer_clock.dart) and
[lib/link_frames.dart](lib/link_frames.dart).
## Execution off the UI thread

On desktop and mobile, **Run** executes the Dart CPU and its peripherals in
a persistent worker isolate instead of consuming the Flutter UI thread.
The worker yields between roughly 2 ms execution slices so it can process
Pause and live inputs. Touch, panel keys and knobs, needle, presser foot,
bobbin winder, pedal, external inputs, GPIO
and incoming serial bytes are forwarded to the running machine; serial
ports, relay connections and file persistence stay on the UI isolate.

The UI receives packed framebuffer/register updates about every 32 ms and
heavier memory, log and profiling updates about every 300 ms. Only one
ordinary display update can be awaiting acknowledgement, preventing a slow
UI from accumulating a queue of frames.

Pause waits for acknowledgement and returns the complete live machine,
including peripheral transactions and undo history. Step and Back still
execute locally while paused. Operations that edit or replace machine
state wait for this pause before proceeding; inputs crossing the pause
boundary are retained. Run/Pause transfers copy the model between isolates,
so large memory images, logs or history can still cause a brief delay at
these boundaries.

Web, cycle-coupled CPUs, host serial/network bridges, and embedded boards
using `onCpuReady` retain the UI-timer execution loop. This preserves paired
clock agreement, frequent serial pumping, and board-owned callbacks. Changing
a bridge while a worker is running first pauses it; resume Run to use the
linked execution loop. Thread isolation
alone does not increase single-core instruction throughput; desktop Run
also uses the native accelerator described below.

### Native desktop CPU acceleration

Windows, macOS and Linux Run mode uses a hybrid C++17/Dart CPU backend
inside the worker. Common arithmetic, logic, shifts, branches, calls,
register bit operations (including `BTST`) and byte/word/longword RAM moves
execute in native batches. Register status-bit polling can therefore stay
native without changing peripheral timing or interrupt checks. Unsupported
instructions, device accesses and peripheral event boundaries return to
the reference Dart interpreter at the exact next instruction, not through
per-byte FFI callbacks. SCI, ITU, ADC, DMA, flash, panel and EEPROM models
remain in Dart.

DMA transfers mirror only the active eight-byte register half (short mode)
or sixteen-byte channel (full mode), rather than all 64 DMA registers.
Register reads and debugger-visible memory retain the same values.

Allocated sparse-memory banks share native backing during Run, so CPU
writes and instruction fetches see the same bytes, including self-modifying
code. Unallocated reads still return zero without allocating; a first write
allocates through Dart. Dirty pages still feed the display. The complete
machine returns to ordinary Dart-owned memory before Pause/Stop transfers
it back; no native pointer is sent to the UI isolate. Native storage uses a
16 MiB address-space buffer plus execution metadata per active worker and
is released on stop, with a native finalizer as a shutdown safety net.

History recording, profiling, instruction/data breakpoints, stop conditions,
write watches, enabled DMA and active motor PWM use Dart execution rather
than approximating their behavior. The worker still owns execution while
the motor is active. Native batches include external-memory wait states,
keep stopped timers' clock baselines current and tick an idle motor.
Short device-heavy paths also tier back to Dart for the
current Run session when native batching would cost more than it saves.
Consequently this is not yet a complete native CPU/peripheral port, and
some workloads can be slightly slower. Step and Back remain Dart operations.

To force the original desktop execution backend:

```powershell
flutter run -d windows --dart-define=H8_NATIVE=false
```

Use the corresponding desktop device on macOS/Linux. Explicit SIMD is not
used: this interpreter executes a sequential instruction stream. Batching,
native dispatch and shared RAM are the acceleration mechanisms.

## CPU performance benchmarks

The headless benchmark runs the same fixed amount of work on a fresh machine
for every sample. Compile it to a native Dart AOT executable for comparisons;
`dart run` includes JIT effects and Flutter debug mode is not a useful speed
baseline. Benchmarks use the Dart backend unless `--native` is supplied.

On Windows, from the repository root:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
dart compile exe tool\cpu_benchmark.dart -o build\cpu_benchmark.exe
.\build\cpu_benchmark.exe --steps 5000000 --samples 5 --warmup 2 --output build\cpu_baseline.json
```

Add a full memory dump to include execution from the firmware's reset vector:

```powershell
.\build\cpu_benchmark.exe --image bernina_artista180\Bernina180_20260816.bin --steps 5000000 --samples 5 --warmup 2 --output build\cpu_firmware.json
```

Use `--workload alu|ram|peripherals|dma|firmware|sewing` to select one workload;
the default is all synthetic workloads, plus firmware when `--image` is
provided. The synthetic cases exercise arithmetic/branches, word RAM
accesses, five running timers with SCI register reads, and timer-triggered
repeat DMA. `--profile` enables address counters; `--history` enables the
same 200,000-step undo depth as the UI default. Both are off otherwise.

Image loading, CPU setup, warm-up runs and final-state checksums are excluded
from timing. Each warm-up starts from reset too: it warms execution code,
not the guest machine. The `firmware` workload loads binaries at address
zero with the existing core peripherals, without configuration files, scripted inputs, or
automatically attached keypad, EEPROM or flash devices. This measures a
repeatable boot segment, not a complete interactive-machine workload.

For active sewing rather than boot, use the NMMV03.01 machine image:

```powershell
dart build cli --target tool\cpu_benchmark.dart --output build\native_benchmark
.\build\native_benchmark\bundle\bin\cpu_benchmark.exe --native --workload sewing --image bernina_artista180\applicationv3\MemoryDump-SewingMachine-2026-08-16_13-07-11.bin --steps 10000000 --samples 3 --warmup 1 --output build\cpu_sewing.json
```

This attaches the keypad, EEPROM, needle shaft, presser foot, bobbin winder,
pedal and main motor, boots the firmware, and requests continuous sewing
with the reverse key as in the motor regression tests. Preparation runs
outside timing and fails if the firmware does not start sewing. It is
deliberately excluded from `--workload all`: booting each fresh machine
adds substantial setup time. Final-state JSON also includes motor phase,
stitch count, demand, duty, needle code and driven GPIO levels.

The motor caches PWM-derived duty/demand, tacho and shaft-period calculations
until their inputs change. PWM, winder and clock changes remain live, and
sensor/ADC callbacks still occur in the same order on every instruction.
Timer advancement and native-event deadline calculations compare GRA/GRB
directly instead of creating temporary target lists.

Local Windows AOT measurements with these motor/timer changes, comparing
the same native-hybrid backend before and after:

| Workload | Before Msteps/s | After Msteps/s | Speedup |
| --- | ---: | ---: | ---: |
| Continuous sewing (real firmware) | 1.899 | 2.268 | 1.19x |
| Five timers with SCI polling | 3.290 | 5.227 | 1.59x |

These are medians of four sewing and six timer samples, each measuring ten
million steps. Sewing uses fresh machines without a warm-up; timers use one
warm-up. Alternating before/after runs confirmed the gains. CPU/peripheral
states, cycle counts, memory checksums, motor state and GPIO snapshots
matched, including sewing through the worker. Absolute rates depend on host
load; this is not a GUI frame-rate measurement.

Output reports the median rate and every sample duration. **Msteps/s counts
calls to `step()`, including interrupt entries and sleeping ticks, not
necessarily retired instructions.** MHz is simulated cycles per wall-clock
second, without UI pacing. Illegal instructions or unexpected debugger stops
fail the run instead of reporting inflated throughput.

JSON includes runtime information, settings, steps, cycles, raw durations,
rates, saved CPU/peripheral state and an allocated-memory checksum. Repeated
samples must reach matching saved state and checksums. For a before/after
comparison, retain both executables, use identical inputs and settings,
alternate their runs, and compare the work counts and final states as well
as timings. Checksums are a regression signal, not a substitute for tests
or instruction-by-instruction differential validation.

### Worker responsiveness benchmark

Use the same executable with `--worker` to measure isolated execution:

```powershell
.\build\cpu_benchmark.exe --worker --image bernina_artista180\Bernina180_20260816.bin --steps 5000000 --samples 5 --warmup 2 --output build\cpu_worker.json
```

Worker sample timings include Run/Pause model transfers and application of
display updates to a parent-isolate mirror. Warm-up normally excludes lazy
worker startup from the measured samples. JSON additionally records
`workerCyclesPerSecond` (worker-side rates excluding inter-isolate model transfers),
`maxHeartbeatGapMicroseconds` (maximum gap between parent-isolate 4 ms
timer callbacks per sample), and `pauseMicroseconds` (one separate
request-to-acknowledgement probe, including the returned model).

Compare work counts and `final` states/checksums with a direct run before
interpreting rates. The heartbeat is not a Flutter rendering-latency
measurement, and the direct headless baseline has no GUI scheduling budget:
these numbers cannot establish a precise GUI speedup. Host load, enabled
peripherals, memory size and history all affect the result.

One local Windows AOT run (5 million firmware steps, three samples, one
warm-up) measured 4.677 Msteps/s through the worker versus 5.397 directly,
with identical final states, cycle counts and memory checksums. The pause
probe took 2.4 ms; maximum parent heartbeat gaps were 7.0-10.5 ms. These are
noisy local observations, not responsiveness or throughput guarantees.

### Native CPU benchmark

Native AOT execution needs a bundle containing the shared library, not just
`dart compile exe`. Build once, then compare the same executable with and
without `--native`:

```powershell
dart build cli --target tool\cpu_benchmark.dart --output build\native_benchmark
.\build\native_benchmark\bundle\bin\cpu_benchmark.exe --image bernina_artista180\Bernina180_20260816.bin --steps 5000000 --samples 3 --warmup 1 --output build\native_dart.json
.\build\native_benchmark\bundle\bin\cpu_benchmark.exe --native --image bernina_artista180\Bernina180_20260816.bin --steps 5000000 --samples 3 --warmup 1 --output build\native_cpp.json
```

On macOS/Linux the bundle executable has no `.exe` suffix. Keep the bundle's
`lib` directory with `bin`. `dart run tool/cpu_benchmark.dart --native` also
builds/loads native assets, but includes JIT effects. Add `--worker` to
measure the actual worker path. Benchmark backend selection is explicit:
`--worker` without `--native` still measures the Dart worker regardless of
the GUI default. JSON records `native` and `nativeSteps` per sample, so a
Dart fallback cannot masquerade as native work.
Direct native sample timings exclude allocation/setup but include detaching
RAM back to Dart-owned memory at completion.

Earlier Windows AOT medians, before register-bit acceleration and selective
DMA mirroring (5 million steps, three samples, one warm-up):

| Workload | Dart Msteps/s | Native hybrid Msteps/s | Ratio |
| --- | ---: | ---: | ---: |
| Arithmetic/branches | 12.540 | 67.194 | 5.36x |
| Word RAM accesses | 9.955 | 55.291 | 5.55x |
| Timers/SCI reads | 3.727 | 3.511 | 0.94x |
| Timer-triggered DMA | 3.824 | 3.566 | 0.93x |
| Firmware boot segment | 4.605 | 15.657 | 3.40x |
| Firmware through worker | 4.061 | 11.913 | 2.93x |

Final saved states, cycles and allocated-memory checksums matched for all
five workloads and both worker modes. About 89% of firmware benchmark steps
executed natively; timer/SCI polling and DMA mostly or entirely used Dart,
with some dispatch overhead. The native worker pause probe took 4.2 ms in
this run, including copying the returned 16 MiB image. Host load is variable:
these are local measurements, not cross-platform guarantees or a measured
Flutter rendering speedup. Firmware benchmarking still uses the bare core
configuration described above, not every attached board model.

#### Register-bit acceleration and selective DMA mirroring

A subsequent Windows AOT comparison used the same hybrid backend before
and after these optimizations, with five million steps, one warm-up, five
samples per direct workload and three per worker workload:

| Workload | Before Msteps/s | After Msteps/s | Ratio |
| --- | ---: | ---: | ---: |
| Arithmetic/branches | 69.415 | 67.527 | 0.97x |
| Word RAM accesses | 57.159 | 55.677 | 0.97x |
| Timers/SCI reads | 2.181 | 2.279 | 1.04x |
| Timer-triggered DMA | 2.056 | 3.899 | 1.90x |
| Firmware boot segment | 10.096 | 20.990 | 2.08x |
| Firmware through worker | 13.306 | 23.788 | 1.79x |

Final CPU/peripheral states, cycles and allocated-memory checksums matched
the original backend and the Dart reference. Firmware steps executed
natively increased from 89.5% to 98.9%. Alternating before/after runs also
confirmed the firmware and DMA improvements; absolute rates varied with
host load. Pure arithmetic/RAM microbenchmarks were about 3% slower in the
comparison above. These remain fixed-work boot measurements, not a GUI
rendering or active-motor performance guarantee.

The native differential tests exercise all 65,536 first instruction words,
RAM alignment/aliasing, sparse allocation, device/flash windows, peripheral
deadlines, interrupts and worker ownership. A firmware regression also
compares execution with flash, panel and EEPROM attached when the dump is
available. Windows builds were validated locally; macOS/Linux use the same
source and build hook but require validation on those hosts.

### First optimization measurements

The first changes skip pending-interrupt scans while CCR.I masks delivery
(devices still advance and DMA still runs), and service DMA channels in one
pass rather than pre-scanning the controller for enabled channels.

Windows Dart AOT measurements on the development machine, alternating
before/after executables, gave the following medians across nine samples
per executable. Synthetic cases used 2 million steps; firmware used the
first 5 million steps of `Bernina180_20260816.bin` from reset.

| Workload | Before, Msteps/s | After, Msteps/s | Ratio |
| --- | ---: | ---: | ---: |
| Arithmetic/branches | 12.154 | 15.140 | 1.246x |
| Word RAM accesses | 9.783 | 11.506 | 1.176x |
| Timers/SCI reads | 3.233 | 3.210 | 0.993x |
| Timer-triggered DMA | 2.693 | 3.645 | 1.354x |
| Firmware boot segment | 4.347 | 4.739 | 1.090x |

Saved machine states, cycle counts and memory checksums matched before and
after. This shared host showed substantial timing variation; treat these as
local observations, with the timer/SCI case effectively unchanged, not
portable performance guarantees. These earlier measurements use only the
Dart backend, providing a baseline for native acceleration.

## Comparing two images

`tool/lockstep.dart` runs two machines side by side and stops at the first
instruction where they part company. It is the whole-machine complement to
`compare_routines`, which does the same thing one routine at a time.

```bash
dart run tool/lockstep.dart old.bin new.bin --compare state
```

Three things can be compared, and which one to use depends on how alike the
two images are meant to be:

- **`state`** (the default) — the PC, the registers and the flags. A
  difference is caught at the instruction that *caused* it rather than at the
  branch that later revealed it.
- **`pc`** — the code only. Right when the two images genuinely differ
  somewhere you do not care about; `--settle N` and `--ignore FROM:TO` step
  over it.
- **`writes`** — not the code at all, only what each side writes to a
  `--watch` range, in order. Two implementations of the same routine make the
  same writes however they get there, so this is the comparison that survives
  a rewrite.

That last one is the answer to "does the C version behave the same". The
rebuilt application and the original paint the screen identically:

```bash
dart run tool/lockstep.dart original.bin mergedapp.bin \
    --compare writes --watch 040000:044AFF
```

```
In step for all 57600 writes compared.
Both sides then stopped writing, having agreed about everything either of
them wrote (6055990 and 5887647 instructions run).
```

Three full screen paints, byte for byte, through a different instruction
stream and about 3% fewer instructions.

Comparing an image against **itself** with a key held on one side is how to
ask what a button actually does — the answer is wherever the two runs first
disagree:

```bash
dart run tool/lockstep.dart dump.bin dump.bin --hold-b 77
```

```
Parted company at step 1902064, on er5
  002507FF against 002507FB

  H'208E8C  MOV.B @H'060000:24,R5L
  H'208E92  NOT.B R5L
```

which is the key-matrix return latch, read by the key scanner — found without
knowing where the scanner was.

A report says how it ended as well as what it found: a run that reached its
instruction limit has not proved anything past that limit, and it says so
rather than reading like agreement.

## The built-in demo

On startup (and via the reload button) a small program is assembled at
`H'000100` with its reset vector at `H'000000`. It initialises SP, sums
1..10 into R0L (= 55 = `H'37`), stores the result at the start of the
on-chip RAM (`H'FFFD10`, allocating that bank on the way), drives it out
on port 4 (watch the IO tab), and executes SLEEP:

```
000100  7A 07 00 FF FF 00   MOV.L  #H'00FFFF00,ER7   ; SP
000106  F8 00               MOV.B  #H'00,R0L         ; sum = 0
000108  F9 01               MOV.B  #H'01,R1L         ; i = 1
00010A  08 98        loop:  ADD.B  R1L,R0L
00010C  0A 09               INC.B  R1L
00010E  A9 0B               CMP.B  #H'0B,R1L
000110  46 F8               BNE    loop
000112  6A A8 00 FF FD 10   MOV.B  R0L,@H'FFFD10:24
000118  F1 FF               MOV.B  #H'FF,R1H
00011A  31 C5               MOV.B  R1H,@H'FFFFC5:8   ; P4DDR: all outputs
00011C  38 C7               MOV.B  R0L,@H'FFFFC7:8   ; P4DR: the sum
00011E  01 80        done:  SLEEP
000120  40 FC               BRA    done
```

## Building

```
flutter pub get
flutter test          # CPU core, disassembler and hex-file unit tests
flutter run -d macos  # or linux, windows, chrome, an Android/iOS device
```

On macOS the app sandbox is deliberately switched off in both
`macos/Runner/DebugProfile.entitlements` and `Release.entitlements`, with
the user-selected file entitlements granted — the same arrangement as
sim_6502. The file picker needs those entitlements to open at all, and two
other features need access beyond the single file the user picks: loading a
hex file named on the command line, and auto-loading the `<name>_sym.json`
symbol table sitting beside a loaded hex file. This rules out Mac App Store
distribution, which the app is not aimed at.

## Code layout

| File | Contents |
| --- | --- |
| `lib/h8300h.dart` | The H8/300H CPU core: registers, bus, decode/execute, exceptions, cycle counting |
| `lib/emulator_runner.dart` | Worker API, display updates and live-input commands |
| `lib/emulator_worker_io.dart` | Persistent desktop/mobile isolate, execution slices and ownership transfer |
| `lib/emulator_worker_stub.dart` | Web fallback selection |
| `lib/native_cpu.dart` | Platform-neutral native execution session and fallback contract |
| `lib/native_cpu_io.dart` | FFI ownership, shared RAM, device barriers and event-bounded batches |
| `native/h8_native.cpp` | Portable C++ CPU/RAM executor; unsupported operations return to Dart |
| `hook/build.dart` | Compiles and bundles the desktop native code asset |
| `lib/h8disasm.dart` | The disassembler (Renesas syntax; agrees with the core on lengths) |
| `lib/sparse_memory.dart` | The banked 16-Mbyte sparse memory and sparse profiling counters |
| `lib/hex_files.dart` | Intel HEX / S-record parsing and Intel HEX generation |
| `lib/lcd.dart` | Frame buffer decoding: 320×240, 2 bits per pixel, MSB first |
| `lib/sci.dart` | The serial channels: registers, character timing, interrupts |
| `lib/itu.dart` | The 16-bit timer unit: five channels, prescalers, compare match |
| `lib/dmac.dart` | The DMA controller: short and full address modes, activation sources |
| `lib/adc.dart` | The A/D converter: eight inputs, conversion timing, ADI |
| `lib/flash.dart` | JEDEC flash devices on the external bus: unlock sequences, program, erase |
| `lib/i2c_eeprom.dart` | The bit-banged serial EEPROM on port 4, and the JSON file it lives in |
| `lib/condition.dart` | The stop-condition language: lexer, parser and evaluator, with no CPU in it |
| `lib/sim_config.dart` | `~/.h8simrc`: the settings a session needs before it is any use |
| `lib/snapshot.dart` | Whole-machine save and restore, EEPROM included |
| `lib/main.dart` | The Flutter UI (register panel, memory/disassembly/screen/IO/profile views, controls) |
| `test/h8cpu_test.dart` | Unit tests with hand-assembled instruction encodings |
| `lib/lockstep.dart` | Two machines run side by side, stopped where they part company |
| `lib/undo.dart` | What each instruction changed, kept so it can be put back |
| `tool/lockstep.dart` | The whole-machine comparison: two images, the first instruction they disagree on |
| `tool/compare_routines.dart` | Runs every case in a spec: one routine on both images, results and memory compared |
| `tool/trace_case.dart` | One case's call sequence on both images, with arguments and a watched range, to find where two runs part company |
| `tool/make_icons.py` | Regenerates the app icon and every platform variant |

## The icon

The icon matches the sim_6502 one so the two simulators read as a family: a
black DIP package with silver pins, a top notch, a pin-1 dot and the part
number across the body in heavy sans (with the same dotted zeros). The
background is blue rather than green, matching this app's accent colour and
keeping the two easy to tell apart in a dock or launcher.

It is generated, not hand-drawn — `tool/make_icons.py` (Python + Pillow)
writes the 1024px master to `assets/icon/app_icon_1024.png` and every
platform variant: the macOS and iOS icon sets, the Android mipmaps, the web
favicon and PWA icons (including maskable versions with a safe margin), and
the multi-size Windows `.ico`. Rerun it after changing the artwork:

```bash
python3 tool/make_icons.py
```
