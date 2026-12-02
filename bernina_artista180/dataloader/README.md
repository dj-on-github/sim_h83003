# A page loader for the banks the boot ROM will not download to

The data flash at H'500000 answers nothing to the flash array's autoselect
command. `flash_identify` at H'000782 reads the two cells back unchanged and
calls that H'0A, not flash, and every download command in the ROM checks the
identify before it takes a byte:

| command | what it accepts |
| --- | --- |
| `M`, `Z` | the Atmel H'1F/H'A4 only |
| `PB` | one of the five codes it has a programmer for |
| `PS` | does not refuse H'0A -- and writes the page straight at the address with no flash command at all, which a protected array ignores. It would answer `O` to every page and change nothing. |

So the region is out of reach of the protocol, and `bernina180flashtool
burndata` used to stop there and say why.

The machine writes that region all the same. The application saves its
settings into it through boot ROM vector slot 3, `flash_write_block` at
H'000ADC, which loads the page into the RAM buffer at H'FFFE10, copies the
block over it, programs it back and polls the device -- and never asks what
the device is. `loader.S` is that routine driven from the serial link
instead of from the application.

## How it gets in

Nothing in the ROM jumps to an address the host names. The one door is `G`,
which reads the longword at H'200004 and `JSR`s through it. So:

1. **The loader goes into RAM** at H'FFF000, a byte at a time with `w`.
   `w` stores a byte and reads it straight back out of the address it stored
   it at, answering `O` when the two agree -- in RAM that is a complete
   check, and it is why 208 bytes of echoed commands are worth more here
   than a download path that would have to be trusted. H'FFF000 is in the
   headroom of the H8/3003's own 4K of on-chip RAM: the ROM's stack starts
   at H'FFFDF4 and grows down, its flash page buffer sits above that at
   H'FFFE10, and the service loop's nesting never comes near H'FFF000. The
   loader's own 256-byte page buffer goes under the stack pointer rather
   than at a fixed address, which puts it around H'FFFCD0 when `G` arrives:
   three thousand bytes clear of the code at H'FFF000, and clear of
   anything an interrupt could push, since `H` masked interrupts before
   any of this.

2. **H'200004 is programmed to point at it**, with `M`. Bank H'20 is the
   Atmel part `M`'s page programmer is written for, so those four bytes can
   be rewritten -- but only the way the part allows, by programming the
   whole 256-byte page back. H'200000, the longword the machine actually
   boots from, is in that page, so the tool reads the page before, reads it
   again after, and stops everything if anything moved but the four bytes
   it asked for.

   Nothing else in the machine reads H'200004. Normal boot and `S` both use
   H'200000, which is why pointing it at RAM cannot stop the machine
   starting.

3. **`G`.** `cmd_go` only sets the state; the jump happens on the next pass
   through the service routine, and that pass needs no character of its own,
   so the echo of the `G` is the last thing the ROM says before the loader
   starts talking. The jump is a `JSR`, so the `RTS` at the end of the
   loader lands back in the service routine with the link still up: `L` and
   `M` and `X` all work afterwards without a reset in between.

4. **H'200004 is put back**, whether the write succeeded or not.

## The protocol

`PB`'s idiom, so that a trace of the two reads the same way. The loader asks
with `E`; the host answers `Y` to send a record or anything else to stop;
the loader echoes the `Y`; the host sends three address bytes, high first,
and then 256 bytes of data.

What is not the same is the status byte. `PB` overlaps programming one page
with taking in the next, so its byte belongs to a page already gone by and
the last page is never reported on at all. Here the loader programs the
page, reads it back out of the flash and compares it before answering: `O`
means that page is in and `N` means it is not, and an `N` ends the download
where it stands.

## Building it

    make            # loader.bin and loader.lst
    make blob       # the literal to paste over LOADER in ../bernina180flashtool
    make check      # whether the tool carries what this source builds

The loader is position independent -- every branch in it is relative and
every call is an absolute address in the boot ROM -- so the link address is
only there to satisfy the linker, and `--loader-addr` can put it anywhere in
RAM. `bernina180flashtool` carries the bytes as a literal rather than
reading the file beside it, because it runs on whatever is plugged into the
machine and that is not necessarily a computer with a cross compiler on it.

## What is not proven here

The fake machine in `../test_bernina180flashtool.py` cannot run H8 code.
What it checks before it answers the `G` is that the bytes at the address in
H'200004 are the loader the tool carries, which is the one thing a host can
get wrong; from there it speaks the protocol and writes through a model of
`flash_write_block`. The loader's own instructions have not been executed by
anything.

Nor has the question the loader rests on been settled by measurement: that
the data flash programs through the ordinary H'AA/H'55/H'A0 unlock with no
separate erase. The evidence is that `flash_write_block` is how the
application saves its settings, that it does nothing else, and that settings
survive a power cycle -- which is the behaviour of an Atmel AT29C-style
part, where a page write erases the page it is writing.

## Something found on the way

`'W'` is `'w'` with a count of H'FF, and that count is streaming mode:
`cmd_write(0xFF)` leaves `state_write_put` in the data states instead of
acknowledging, so the host sends one address and then two hex digits a byte
with the address walking on by itself, until a non-hex character stops it.
It is `'M'` without the flash commands and without the identify, and it
would put the loader in RAM in a fifth of the characters.

The tool uses `'w'` anyway. `'W'` reports nothing per byte, so a failure
would surface only in the read-back at the end and would not say where --
and while H'FFF000 being RAM is an assumption rather than a measurement,
the byte that refuses is the thing worth knowing.
