# Embroidery module boot ROM, rewritten in C — work in progress

Reconstruction of the Bernina embroidery module's boot ROM (BOSV01.43) as C,
built with the same `h8300-elf` GCC toolchain as the sewing machine.

    make            # -> bootrom.bin, and the mergebootrom host tool

The module runs the same H8/3003 as the sewing machine, and its boot ROM
follows the same scheme, so this mirrors `../../bernina_artista180/bootrom`.

## The dump

`../MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin` —
the full 16 MB (24-bit) address space. Identity block at `H'000100`:
"BOSV01.43", "BOS", "BERNINA Electronic AG", "BiosVersion: 1.43", "Sep 00".
(SRMV03.01 in the filename is the application/module firmware; BOSV01.43 is
this boot ROM.) `tool/analyze_dump.dart` finds 229 functions / 8191
instructions reachable in the boot region and writes:

* `../emb_boot.sym`             — symbol table for the disassembler/simulator
* `../emb_boot.json`            — the same for the simulator
* `../emb_ghidra_import.py`     — Ghidra import (labels + functions)
* `../emb_boot_annotated.txt`   — annotated disassembly of the reached code

## What matches the sewing machine, confirmed from the disassembly

* **Reset** at `H'000448`: set SP to `H'00FFFDF4`, then `JSR boot_main`.
* **Vector table / trampolines**: same scheme. Trampolines fetch the real
  handler from the application table at `H'200000`, build a `JMP @aa:24` in
  on-chip RAM at `H'FFFD18` and jump to it. Boot-ABI slots 1–6 and 22 hold
  boot ROM routines the application calls through `JSR @@aa:8`. Reserved gaps
  at vectors 23, 27, 31, 35, 39, 43 — identical to the sewing machine.
* **delay loop** `H'00046E`: `H'0144` inner iterations per unit.
* **serial primitives** `H'000494` / `H'0004BA`: `CHAN_SELECTION` (`H'FFFD1C`)
  bit 1 picks the channel — set → SCI0, clear → SCI1. Flags cleared with
  `BCLR`, so the reconstruction clears them by writing a constant.
* **boot decision** `H'002984`: run two init routines, two application-present
  checks, then either announce `'N'` and hand over to the application (via
  slot 0 of the table at `H'200000`, `H'00045A`), or announce `'M'` and run
  the download service (`serial_service`, slot 1 → `H'0017CA`) forever.

Boot-ABI slot targets in the original: 1→`H'0017CA`, 2→`H'00046E`,
3→`H'000EC0`, 4→`H'002A00`, 5→`H'002BDC`, 6→`H'002BF0`, 22→`H'002C06`.

## Status

**Part 1, scaffold — done.** Reset, stack, vector table, trampolines and the
boot-ABI slots are in place; the built vector table matches the original's
layout longword for longword.

**Part 2, bring-up and the boot decision — done.** All of `boot_main`
(`H'002984`) and everything it reaches on the way to the handover is
reconstructed:

* `boot_init_2942` (`H'002942`) and its subtree — the pointer init
  (`H'00292A`), the external-bus/port-8 init (`H'00290C`), and both SCI
  channels (`H'000760`/`H'000744`). The rebuilt register-write sequence is
  byte-for-byte the original's: ABWCR=`H'FD`, ASTCR=`H'FF`, WCR=`H'F1`,
  P8DDR=`H'1E`; each SCI `SCR=0/SMR=0/BRR=H'11/`delay`/SCR=H'30`; and the
  four CHAN_SELECTION masks `&H'FD, &H'FB, &H'C7, &H'3F`.
* `boot_init_06D6` (`H'0006D6`) / `send_string` (`H'0006A4`) — the "BOS"
  sign-on banner.
* `app_check_16F0` (`H'0016F0`) — the host handshake: up to `H'01F4` passes
  waiting for "EB" on either SCI, the SCI1 branch echoing matches and
  answering a mismatch with `'Q'`.
* `app_check_28FA` (`H'0028FA`) — the "top byte of the app entry is zero"
  test. In this dump slot 0 is `H'002004B8` (top byte zero), so the module
  reports its application (SRMV03.01, Fritz Gegauf AG) present and, absent a
  host handshake, announces `'N'` and hands over.

The delay loop and the serial primitives (`sci_getchar`/`sci_putchar`) are
reconstructed. It builds warning-free to a 2,400-byte ROM.

**Part 3, the download service — done (bar the flash driver).** The serial
download path is a byte-driven state machine: `BOOT_STATE_1E` holds the state,
and `serial_service` (`H'0017CA`) is polled in a loop, dispatching through a
247-entry table at `H'00180C` to one of 53 handlers (states run 0–`H'F6`).
Reconstructed:

* `serial_service` (`H'0017CA`) — the dispatcher, with the full 247-state
  table transcribed into a switch and the two framing gates it runs first:
  `tx_ready` (`H'0005D8`, TDRE of the selected channel) and `sci_status`
  (`H'0004E2`, the receive-error gate that answers `'!'` and resets state).
* state 0, `state0_cmd` (`H'001BE8`) — the command-letter parser. The command
  set is `G H I J K L M N P R S T V W X Y Z r w`; each letter moves to that
  command's starting state, `'K'` just acks `'O'`, an unknown letter is NAKed
  with `'Q'`, and `'S'` starts the loaded application immediately. Verified
  against the disassembly: every state constant, the ack letters, and the
  `'S'` app-entry path match.

The 52 per-command handlers are reconstructed as faithful state machines,
each a `static void h_XXXX(void)` keeping its original ROM address in its name
so the dispatch table stays faithful. They cover: hex address/data entry
(`hex_read` `H'0005F2`, `hex_digit_or` `H'000638`), memory read/write and the
streaming `'W'` write, the `'O'`/`'N'`/`'V'` acks, the baud change
(`sci_set_bitrate` `H'0006E8`, with the fall-back to divisor `H'11`), the
version and identify replies, reset (`H'000448`), the `'TrME'` escape that
hands the link to SCI1, the confirm bit, the 32-bit checksum
(`byte_sum` `H'0016B8`, emitting eight hex nibbles), `go`/`halt`, the 256-byte
dump, and the flash bank/sector download and byte/page modify paths.

The embroidery module's flash driver is a **larger subsystem than the sewing
machine's**: `flash_identify` (`H'0007CA`) recognises more device families
(codes `H'01`, `H'02`, `H'06`–`H'09`, `H'0B`, `H'0C`, `H'0D`, and `H'0A` =
not-flash/RAM), each with its own download and page-program path, and the
modify command carries a second data-entry track (states `H'97`–`H'9A`) for
the `H'0C` part. The flash-touching handlers are complete and call the driver.

`flash_identify` (`H'0007CA`) is now **reconstructed**: it forces the target
bank's external-bus area to 16-bit access, then probes with the Intel read-
identifier command (`H'90`, checking the `B0`/`D0` signature), a writable-
memory test (returns `H'0A`), and the AMD/Fujitsu autoselect unlock in both
the `H'5555`/`H'2AAA` and small-sector `H'555`/`H'2AA` addressing forms,
returning the family code. Its branch structure — including the fall-through
device-code chain and the ROM's inconsistent `ABWCR` restore on the early Intel
and RAM exits — mirrors the original.

The **page driver** is now reconstructed too: `dma_block_transfer` (`H'000786`,
a DMAC short-address block copy — `MAR0A`=source, `MAR0B`=destination,
`ETCR0A`=count), `flash_page_load` (`H'000A88`, reads a 256-byte flash page
into the RAM page buffer at `H'FFFD10`), `flash_page_program` (`H'000E18`, the
Atmel/AMD page-load-mode write: unlock + `A0`, DMA the page in, DQ6-toggle
poll), and `flash_page_program_c` (`H'000E50`, the `H'0C` byte-by-byte path:
dummy-read unlock, block erase `20`/`D0`, per-byte `10`+data with a DQ6 poll
after each). Their shared flash primitives — the AMD program unlock
(`H'000C22`), the short/indefinite DQ6 toggle polls (`H'000D5A` / `H'000DA6`),
the dummy-read sequences (`H'000C5A` / `H'000CB4`) and the block erase
(`H'000DC6`) — are reconstructed and inlined by `-Os`.

The **per-device serial-download paths** are now reconstructed too. Each
streams bytes in through the blocking serial read (`sci_read_wait`, `H'000584`)
and programs them with the device's own command set, framed by the
`O`/`E`/`Y`/`N`/`V` handshake: `download_stream_a4` (`H'0010AC`, code `H'01`,
Atmel A4 — receive into the RAM buffer, unlock + DMA-program, pipelined DQ6
poll), `download_stream_amd` (`H'00120E`, codes `H'06..09` — large-sector erase
+ per-byte AMD program), `download_stream_02` (`H'0015F6`, code `H'02`, Atmel —
chip-erase then per-byte program; the ROM writes every byte to the page base,
reproduced faithfully), `download_stream_0c` (`H'00116C`, code `H'0C`, SST —
per-page erase + `10`+data byte program with a DQ6 wait), `download_stream_0b`
(`H'0012E2`, code `H'0B`, Intel/Sharp — block erase + `40`/word/`70`-status/`FF`
word program), `download_stream_0d` (`H'0013C0`, code `H'0D`, Macronix —
small-sector erase + per-byte program), plus the three single-page variants
`download_page_0c` (`H'00157A`), `download_page_a4` (`H'0014EA`) and
`download_ram` (`H'001494`, straight RAM load). Their erase/poll primitives —
the blocking read (`H'000584`), the DQ7 and long DQ6 polls (`H'000ABE` /
`H'000D0E`), the chip erase (`H'00105C`) and the large-sector / small-sector /
Intel erases (`H'000B00` / `H'000B80` / `H'000BE2`) — are reconstructed and
inlined by `-Os`.

It builds warning-free to an 8,604-byte ROM.

**Part 4, the remaining boot-ABI slots — done.** The last five callable slots
are reconstructed:

* Slots 5 (`H'2BDC`), 6 (`H'2BF0`) and 22 (`H'2C06`) — the `CHAN_SELECTION`
  (`H'FFFD1C`) accessors: `sel_sci0` sets the SCI0 bit and returns 1;
  `sci0_selected` and `bridge_requested` return bits 1 and 2 as 0/1. Their
  shims translate the word result the ROM returns in `R6` from GCC's `R0`.
* Slot 4 (`H'002A00`), the **serial bridge** — the bidirectional SCI0↔SCI1
  relay that ferries bytes between the two ports until it sees the `TrME`
  terminator, armed by the match count passed in the high word of `ER6`.
* Slot 3 (`H'000EC0`), the **flash region-program** dispatcher — picks a
  program method for the region an address falls in (reusing the one recorded
  in `CHAN_SELECTION`, or probing with `flash_identify` and recording it),
  then walks the run a 256-byte page at a time (`flash_page_load`, DMA the new
  bytes over the page, `flash_page_program`/`_c`). Its shim moves the ROM's
  `ER6`/stack argument shape into GCC's registers.

## Verification

* **All 19 protocol commands answer byte for byte**, with and without the
  simulator's flash devices attached — `tool/protocol_probe.dart`, fixture in
  `protocol_emb.json`. Capture once from the dump, then compare the rebuilt
  ROM against it:

      dart run tool/protocol_probe.dart \
          ../MemoryDump-EmbroideryModule-*.bin \
          --capture embroidery_module/bootrom/protocol_emb.json
      ./mergebootrom -b bootrom.bin -m ../MemoryDump-EmbroideryModule-*.bin \
          -o /tmp/emb_boot_merged.bin
      dart run tool/protocol_probe.dart /tmp/emb_boot_merged.bin \
          --compare embroidery_module/bootrom/protocol_emb.json
      # add --flash machine to run with the flash devices attached

* The `CHAN_SELECTION` flag slots are checked per-routine against the original
  with `tool/compare_routines.dart` (`boot_slots_routines.json`, 9 of 9).
* Slot 3, slot 4 and the flash-touching download paths program and erase real
  hardware the per-routine harness cannot exercise directly; they are checked
  through the end-to-end protocol replay above, and their compiled bodies were
  read back against the original disassembly instruction for instruction.

Nothing in the boot ROM is stubbed.
