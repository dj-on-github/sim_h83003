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

## Where it lives

The H8/3003 has **512 bytes** of on-chip RAM, H'FFFD10 to H'FFFF0F in the
16-Mbyte modes. That is section 15 of the hardware manual. It is not the 2K
at H'FFF710 that this reconstruction's `boot.ld` assumes, and the boot ROM
has nearly all of what there is: the state block at H'FFFD10, the flash page
buffer at H'FFFE10, and the stack starting at H'FFFDF4 and growing down
between the two. Nothing of this loader fits there.

So it goes in **external** RAM, with a kilobyte laid out from the address it
is installed at:

| offset | what |
| --- | --- |
| H'000 | the 194 bytes of code |
| H'100 | the 256-byte page buffer |
| H'200 | the loader's own stack, growing down from H'400 |

The loader is told where the page buffer is -- the three bytes it asks for
first -- and works the stack out from that. It is never told where it is
itself, because every branch in it is relative and every call is an absolute
address in the boot ROM.

It cannot stand on the ROM's stack. There are about 230 bytes between
H'FFFDF4 and the page buffer above it, and a 256-byte buffer under the stack
pointer would run off the bottom of the chip's RAM before the first page
arrived. What it does instead is keep the ROM's stack pointer in ER4, switch
ER7 to its own stack for the whole download, and put ER4 back before the
`RTS`. Interrupts are masked throughout, because `H` masked them before any
of this.

Where the external RAM actually is, this reconstruction does not say, which
is why `bernina180flashtool ramprobe` exists: it writes two complementary
patterns a byte at a time and puts each byte back as it found it, so the map
comes from the machine rather than from an argument about it.

On one artista 180 it answered **H'100000 to H'11FFFF** -- 128K at the
bottom of area 1, measured a byte per 4K. Two independent things agree on
that: it is exactly one SRAM device's worth, and it contains every one of
the 57 addresses between H'114DC7 and H'11BBAA that the original
application stores to.

The loader goes to H'101000, which is inside that and 78K clear of the
application's variables, so a half-finished loader left behind by a failed
run is not sitting in anything the application reads when it next starts.
What the 4K sweep does not establish is that every byte between the probes
takes a write; it does not have to, because `w` reads each byte back inside
the machine as the loader goes in, and the workspace is probed at its
corners and middle before any of that.

## How it gets in

Nothing in the ROM jumps to an address the host names. The one door is `G`,
which reads the longword at H'200004 and `JSR`s through it. So:

1. **The workspace is tried first**, at its corners and in the middle, with
   the same write-and-read-back `ramprobe` uses. The page buffer and the
   stack are the part the loader cannot report on -- it is standing on the
   stack by the time it can say anything at all -- so they are checked from
   this end, before a single byte of code goes anywhere.

2. **The loader goes into RAM** a byte at a time with `w`. `w` stores a byte
   and reads it straight back out of the address it stored it at, answering
   `O` when the two agree. In RAM that is a complete check, and it is why
   194 bytes of echoed commands are worth more here than a download path
   that would have to be trusted. A byte that will not stay says which
   address it was and what the address reads as instead.

3. **H'200004 is made to point at it.** Which costs what depends on the
   part, and the two cases are genuinely different:

   On the Atmel H'1F/H'A4, `M` writes four bytes -- the only command in this
   ROM that writes fewer than a whole page. It does it the way the part
   allows, by programming the whole 256-byte page back from the ROM's
   buffer. H'200000, the longword the machine actually boots from, is in
   that page, so the tool reads the page before, reads it again after, and
   stops everything if anything moved but the four bytes it asked for. It
   is put back at the end, whether the write succeeded or not.

   On anything else `M` refuses the bank, and then the four bytes cost a
   64K sector -- see below. `openentry` pays that once and leaves the
   longword pointing into RAM, after which this step writes no flash at
   all: the tool reads H'200004, finds it already naming the loader
   address, and goes straight to the jump.

   Nothing else in the machine reads H'200004. Normal boot and `S` both use
   H'200000, which is why pointing it at RAM cannot stop the machine
   starting -- and why leaving it pointed there is safe.

4. **`G`.** `cmd_go` only sets the state; the jump happens on the next pass
   through the service routine, and that pass needs no character of its own,
   so the echo of the `G` is the last thing the ROM says before the loader
   starts talking. The jump is a `JSR`, so the `RTS` at the end of the
   loader lands back in the service routine with the link still up: `L` and
   `M` and `X` all work afterwards without a reset in between.

## The protocol

The loader's first `O` means it is running. The host answers with three
bytes, high first, saying where the page buffer goes; until it has those it
has nowhere to stand, which is why they come before anything else.

From there it is `PB`'s idiom, so that a trace of the two reads the same
way. The loader asks with `E`; the host answers `Y` to send a record or
anything else to stop; the loader echoes the `Y`; the host sends three
address bytes, high first, and then 256 bytes of data.

What is not the same is the status byte. `PB` overlaps programming one page
with taking in the next, so its byte belongs to a page already gone by and
the last page is never reported on at all. Here the loader programs the
page, reads it back out of the flash and compares it before answering: `O`
means that page is in and `N` means it is not, and an `N` ends the download
where it stands. A byte the ROM dropped on a line error is caught by the
same compare.

## Building it

    make            # loader.bin and loader.lst
    make blob       # the literal to paste over LOADER in ../bernina180flashtool
    make check      # whether the tool carries what this source builds

The loader is position independent, so the link address is only there to
satisfy the linker and `--loader-addr` can put it anywhere that answers a
write -- the code and its workspace move together.
`bernina180flashtool` carries the bytes as a literal rather than reading the
file beside it, because it runs on whatever is plugged into the machine and
that is not necessarily a computer with a cross compiler on it.

## The part, as the machine answered it

`flashid` on the bench:

| bank | reads | after autoselect | the ROM makes it |
| --- | --- | --- | --- |
| H'20, application flash | H'00 H'20 | H'04 H'AD | H'08, device H'AD -- `PB` only, a byte at a time with its own unlock |
| H'50, data flash | H'00 H'0E | H'00 H'0E (unchanged) | H'0A, not flash |

Bank H'50 is the premise of this whole thing, confirmed: the unlock bytes
were not stored anywhere, so it is not memory or an open bus pretending to
be flash -- it is a flash device whose autoselect does not answer. Exactly
the case `flash_write_block` programs and every download command refuses.

Bank H'20 is code H'08, and `state_download_bank` sends 6 to 9 to
`download_stream_amd`. So `PB` will write it, with the two properties that
path has: it erases a 64K sector at a bank boundary, and it writes each
byte as it arrives with no poll in between.

## The door, and why it costs a sector

A bench run got further than any before it. The workspace probe passed, all
194 bytes went into RAM at H'101000 and read back byte for byte -- so that
address is measured RAM, not an inference -- and then the entry patch was
refused: bank H'20 is not the Atmel H'1F/H'A4 part that `M`'s page
programmer is written for.

That was already known about this machine. `M` was ruled out for the
application region days earlier, which is why `burnapp` uses `PB`. The
staged loader reached for `M` anyway, because `M` is the only command in
this ROM that writes fewer bytes than a whole page.

There is no other door. The boot ROM has exactly five indirect jumps:

| at | through |
| --- | --- |
| H'000106 | the reset vector at H'000000 |
| H'00041A | H'200000, which is normal boot and `S` |
| H'000424 | H'200004, which is `G` |
| H'0010D2 | a jump table inside the ROM |
| H'0014F4 | a jump table inside the ROM |

Not one of them reads an address out of RAM. So reaching code in RAM means
writing application flash, and there is no way around that.

`PB` will write bank H'20 if the part is one of the five it has a programmer
for -- but not four bytes of it. `PB` takes a bank number rather than an
address, and `download_stream_amd` does

    if ((addr & 0xFFFF) == 0) flash_erase_sector(addr);

on every page, which the first page of a download always satisfies. So a
`PB` download into bank H'20 erases H'200000 to H'20FFFF before it programs
anything, and four bytes cost the whole sector.

## Paying it once

`bernina180flashtool openentry` is that payment, and it is its own command
rather than something a burn does on the way past, because what it erases is
the sector the machine boots from.

It is paid **once**. Only `G` reads the longword at H'200004 -- booting and
`S` both go through H'200000 -- so it can be left pointing into RAM for
good. The machine starts and sews exactly as before, and every `burndata`
afterwards writes no flash at all to reach the loader: it puts the 194
bytes back into RAM, which a power cycle takes, and jumps.

    openentry

**No file.** This took a bench run to get right. The command first took a
dump of the machine and programmed the sector back from it, and the first
real attempt was refused by its own sum check: the machine's H'200000 to
H'20FFFF summed to H'005BCACA and `v1machineimage.bin` to H'0058B782. The
dump was taken before the machine had been written to, so it was no longer
what the machine held, and the guard was right to stop.

What that showed is that the dump was the wrong thing to be holding at all.
The sector that has to go back is *this machine's own sector with four bytes
changed*, and the machine can be read: 256 `N` commands and it is in hand.
A dump was only ever a proxy for it, and a proxy that can be stale or
another machine's. So the sector is read off the machine, and no file can be
the wrong one because no file is involved.

Reading it over a serial line raises its own question -- a byte that arrives
wrong arrives silently, and would then be programmed back over the
application. So the ROM is asked for its own sum of the same range with `L`,
computed inside the machine, and the two have to agree before anything is
written. They disagree and nothing is: the read is simply done again.

`FILE` is still there for two cases, both below: a sector too damaged to
read back, and the way back from a write that stopped part way.

It stays at 19200, which is `DEFAULT_RATE`, the rate the boot ROM comes up
at -- so there is no `J` exchange and no rate change to go wrong.
`download_stream_amd` writes each byte as it arrives and polls the device
nothing in between, so at 115200 a byte lands every 87us on a part that may
still be programming the last one. At 19200 it is every 520us. The whole
64K costs about 34 seconds that way, once.

A byte lost to that would show up only in the sum afterwards, which is why
there is a sum afterwards. If it does not match, the machine is halted with
its boot sector part written and the thing to do is write it again rather
than switch it off.

Which needs a copy of the sector, and this is the one place where reading it
off the machine is no use: a sector that is part written reads back with its
holes in it, and putting that back would keep them. So before the erase, the
sector as the machine then held it is written to a file in the working
directory:

    bank20-before-openentry-20261202-174233.bin

64K, named after what it is and when, and the run says so as it goes. Between
the erase and the last page that file is the only copy of this machine's
application that exists anywhere, which is the whole reason it is written
before the erase rather than after the read.

The way back is that file:

    openentry bank20-before-openentry-20261202-174233.bin --retry --usebaud=19

`--retry` is what gets past the pre-flight check, which would otherwise
refuse on exactly the thing that has gone wrong -- the machine no longer
matching the file. That is the only thing `--retry` is for. `FILE` takes
either that 64K sector or a full 16 MiB dump, so the file it writes is a
file it will take.

What it does, in order: identifies bank H'20 and refuses a part `PB` cannot
write or the H'1F/H'13 whose only path never worked; reads H'200000 to
H'20FFFF off the machine, 256 pages, and checks what arrived against the
ROM's own `L` sum over the same range; stops there if they differ, since
nothing should be programmed over the application on the strength of a read
only the link agrees about; sees whether H'200004 already names the loader,
in which case there is nothing to do and it says so; asks; writes the sector
it is about to erase to a file; erases and programs all 256 pages; sums again
and reads the first page back to check H'200004 and that H'200000 did not
move.

Both sums matter and they are not the same check. The one before says the
sector in hand is really the machine's; the one after says all 256 pages of
it went back.

It has been paid. On 2 December 2026 the machine's H'200000 to H'20FFFF read
back summing to **H'005BCACA**, which is what the earlier refusal had said
the machine summed to, and H'200004 held H'2003A4. Afterwards the sector
summed to **H'005BCA23**, and

    H'005BCACA - H'005BCA23 = H'A7

is exactly the four bytes that changed: H'00 H'20 H'03 H'A4 sums to H'C7,
H'00 H'10 H'10 H'00 to H'20. Nothing else in the 64K moved, and the first
page read back byte for byte. The door is open on this machine and stays
open.

What `flashid` answers for bank H'20 decides whether even this is open. A
part `PB` has no programmer for, or one that answers nothing, leaves the
data flash with no path into it on this ROM at all.

## Rehearsing it

`openentry` would be the first `PB` download this machine has taken, and it
goes into the sector it boots from. The documented way back from a failure
is `burnapp`, which is also `PB` -- so a machine where `PB` does not work
would reveal that on the boot sector, with the same mechanism as the only
recovery.

`--bank` is what avoids that. It writes one 64K bank of a region, which is
the smallest thing `PB` can be pointed at anyway, and on
`download_stream_amd` it is also the unit erased.

**Rehearse with the bank's own content, read off the machine first.** This
was got wrong here, and it cost something that cannot be got back:

    bernina180flashtool downloadimage app-before.bin --region app
    bernina180flashtool burnapp app-before.bin --bank=XX --usebaud=19

Writing a bank's own bytes back over themselves exercises every part of the
path -- the erase, all 256 pages, the unpolled byte-at-a-time program, the
sum afterwards -- and if it fails, what is in the bank afterwards is what
should be there anyway, with the file on the disk to write again.

What was actually done was `burnapp v1machineimage.bin --bank=3E`, chosen
while that dump was believed to be this machine's. It is not. The machine
says it is **NMMV03.01, July 98**; `v1machineimage.bin` says NMMV01.47,
Februar 98, and against the machine's own application -- read off it
afterwards -- it agrees on about 5% of the bytes of every bank with content
in it, which is noise. So bank H'3E of this machine holds that image's bank
H'3E now.

It is recoverable, and `../Bernina180_20260816.bin` is what recovers it:
a full dump of this machine taken in August, whose application region
matches what came off the machine in all 2031616 bytes outside bank H'3E.
The three that differ are H'200005, H'200006 and H'200007 -- the file has
H'2003A4 where the machine now has H'101000, which is the door. Its bank
H'3E is 55654 non-FF bytes ending H'3EDAB2, sum H'0069618E, and
`../v5merged.bin` holds an identical copy.

    bernina180flashtool burnapp ../Bernina180_20260816.bin --bank=3E --usebaud=19

put it back, on 3 December 2026. Before it ran the machine's bank H'3E
summed to H'0059A096 -- which is exactly the checksum the rehearsal had
reported when it wrote the wrong image in, so the bank was still holding
it. Afterwards: `checksum H'0069618E matches`, 65536 bytes in 42s.

A sum is enough here, where it was not enough before, and the difference is
worth keeping straight. What the rehearsal's matching sum could not tell
anyone was *whose* bytes had landed, because the file had not been checked
against the machine. Here the file is known to be this machine's, byte for
byte over 2 MiB bar the door, so the only open question was whether all 256
pages arrived -- and that is exactly what the machine's own `L` over the
64K answers.

So the lesson is not what was lost, since it can be put back. It is that
the rehearsal was done with a file chosen for being to hand rather
than for being this machine's, when a file that *was* this machine's had
been in the same directory the whole time -- it is the one the boot ROM in
this write-up was disassembled from. One `L` over the bank beforehand would
have said so in a second, which is why the advice above is to write a
bank's own content back over itself.

`openentry`'s sum check caught the same wrong belief a few hours later, on
the sector that mattered, and refused. What was not done then was to look
back at the bank already written on the strength of it.

A blank bank is refused rather than written, because programming H'FF over
an erased sector proves nothing.

### What the rehearsal settled

    burnapp v1machineimage.bin --bank=3E --usebaud=19

    the flash in bank H'3E answers H'04 H'AD -- device H'AD
    one character costs 15.9 ms on this link; at three round trips and 256
    raw bytes a page, 65536 bytes is about 46s
    sending 65536 bytes to H'3E0000, 256 pages
      100.0%  65536/65536 bytes written  42s elapsed
    sent in 42s
    checksum H'0059A096 matches

Four things out of that. Three were assumptions until then; the fourth is
what it cost.

**`PB` works on this machine.** The sector erase, all 256 pages, and the
byte-at-a-time program with no poll between bytes -- and the machine's own
`L` sum over the 64K afterwards equals the image's. That is the whole of
`openentry`'s path, exercised on a bank that was not the boot sector.

**19200 is fast enough and slow enough.** Nothing was lost to the unpolled
write at that rate: 42 seconds for 64K, against the 46 the estimate gave.

**The application flash is one device across the region.** Bank H'3E
answered H'04 H'AD, the same as bank H'20. That is why the ROM can issue
its unlock at bank+H'5555 and why `PB` takes a bank number at all: the part
decodes only the low address lines for commands, so every bank of it is
reachable the same way.

**And bank H'3E of this machine was left holding another machine's.** See
above, including what puts it back. The sum matching was taken as the
rehearsal succeeding, which it was; what a sum cannot tell you is whether
the bytes it matches are the ones that belong there.

## What the application holds

Read off the machine, 2 MiB, after all of the above:

| banks | what |
| --- | --- |
| H'20 to H'24 | code, full to the last byte of H'24 |
| H'25 | code, ending H'250AFD |
| H'26 to H'27 | erased |
| H'28 to H'2F | pattern data the index in data flash bank H'50 points into -- 4894 pointers, none above bank H'2F |
| H'30 to H'3E | more data, nothing in that index referring to it |
| H'3F | erased |

The index is worth the care. Records are 24 bytes -- four longwords, then
an eight-byte trailer of `00 28 00 00` and two 16-bit fields -- and reading
the trailers as addresses is what first suggested that something pointed
into bank H'3E. `00 3e 00 03` is record 62, field 3. The real pointers run
from H'2E3932 up and stop inside bank H'2F.

So whatever addressed bank H'30 to H'3E did not do it from there, and what
bank H'3E is for is still unknown -- but its contents are known, from the
August dump, and that is what matters.

Bank H'20 read back as the `openentry` rescue file with three bytes
different -- H'200005, H'200006 and H'200007, the longword going H'2003A4
to H'101000 -- and summing to H'005BCA23. Several power cycles later, the
door is as it was left.

## It works

2 December 2026, on the machine it was written for. The whole of it, in one
run:

    the flash in bank H'5F answers H'FF H'FF -- not flash
    writing it through the staged loader instead
    checking the workspace at H'101100 to H'1013FF
    H'200004 already points at H'101000 -- the door `openentry` left open,
      and no flash is written to reach the loader
    writing the 194-byte loader into RAM at H'101000
      100.0%  194/194 loader bytes  28s elapsed
    the loader is in, and reads back out of RAM as it went in
    jumping to it, and sending 256 bytes to H'5F0000, 1 pages
      100.0%  256/256 bytes written  0s elapsed
    checksum H'00008AC6 matches

One page, into bank H'5F, which held nothing. The sum the ROM computed over
H'5F0000 to H'5F00FF by itself afterwards is the sum of the page that was
sent, and the bank had been H'FF throughout, so the bytes were programmed
rather than merely agreed about: 256 bytes of H'FF do not sum to H'00008AC6.

That is the data flash written at an address every download command in the
ROM refuses, through the entry point that identifies nothing. The 28 seconds
are the install, ten round trips a byte at 14.3 ms each; the page itself was
under a second.

And the region read back afterwards differs from the copy taken before it in
those 255 bytes and in nothing else -- see the end of this file.

## The first thing to write with it

Not new data, and not the whole region.

`burndata` on its own writes all 1 MiB, which means writing over bank H'50's
pointer table and bank H'57's journal on the strength of a loader nothing had
run. Instead the first write was one page into one of the thirteen banks that
hold nothing, with `--bank=5F --trim` cutting it down to that:

    bernina180flashtool downloadimage data-before.bin --region data
    # a copy of what the machine holds, since there is no other
    bernina180flashtool burndata loadertest-bank5F.bin --bank=5F --trim

where `loadertest-bank5F.bin` is that copy with a page put into H'5F0000 --
a line of text saying what it is, then every byte value from H'3E up, which
is also a stuck-bit check. `--region` reads 1 MiB rather than 16, the
difference between a quarter of an hour and four of them, and `burndata`
takes that file as readily as a full dump.

Had the loader done nothing, or hung, or written somewhere else, what was at
risk was a bank that held H'FF.

## What the data flash holds

Measured, on this machine, 1 MiB read off it a page at a time:

| bank | | |
| --- | --- | --- |
| H'50 | H'500000 to H'505FFF | longwords pointing into the application's pattern data -- H'2E3932, H'2A70DC, H'29BBA5 are all inside H'28 to H'3E -- in records headed `00 28 00 00 00 nn 00 02` |
| H'51 to H'55 | | erased |
| H'56 | H'568000 to H'56B6D5 | fixed-size records, eighteen distinct byte values in the whole bank |
| H'57 | H'578000 to H'57FFCE | what the machine writes as it is used |
| H'58 to H'5F | | erased |

95% of the region is H'FF and thirteen of the sixteen banks are empty, which
is why there was somewhere harmless to write.

Against `v1machineimage.bin`, a dump of the same machine taken earlier, bank
H'56 is identical byte for byte and bank H'50 differs in one byte out of
24556 -- so those two are as good as static, and bank H'57 is the one that
moves: 13106 bytes changed, including forty pages at H'578000 that were H'FF
and are now H'00.

That one byte in bank H'50 is worth its own line. H'500015 was H'00 and is
now H'01: a bit that went from 0 to 1, which no NOR flash does without an
erase. The erase is the device's own, not one the ROM asks for -- see below
-- and it is a page of it, which is what makes `flash_write_block` usable
for settings in the first place, and means a page written into a blank bank
can be put back to H'FF afterwards.

## Writing it reliably

Three things make a write here safe to repeat, and the first is in the ROM
rather than in anything on this side of the wire.

**`flash_write_block` issues no erase command at all.** It is
`flash_page_load`, a patch of the RAM buffer, and `flash_page_program`, and
that last one is `flash_command(addr, H'A0)`, a DMA of 256 bytes to
`addr & H'FFFF00`, and a bounded poll -- H'000AA0, in `../bootrom/boot.c`.
`flash_erase_sector` sits in the same ROM and only `download_stream_amd`
calls it, at every 64K boundary. So the sector erase that makes `PB`
dangerous is not on this path: the device erases the page inside itself as
the page is written, which is why H'500015 could go from H'00 to H'01, and
no byte outside the 256 the loader was handed can move.

**The eight pages in bank H'5E say how far that internal erase reaches.**
They went in from 0 to 7 and all eight read back afterwards. Had the
device's own page been 512 bytes, writing page 1 would have taken page 0
with it and the read-back would have shown H'FF there; pages 4 and 6 were
written either side of the blank page 5 and neither disturbed the other.
The unit is 256 bytes and aligned, which is the unit the host sends.

**And the loader reads each page back out of the flash and compares it**
before answering `O`, so an `N` means that page is not in -- unlike `PB`,
whose status byte belongs to a page already gone by and never reports the
last one at all. Then `L` over the whole range.

What is left is on this side, and both of the gaps were in the host.

### The write is as wide as the change

A page is the unit, so there is no reason for the smallest write the host
can ask for to be a 64K bank. `--first` and `--last` name a range of pages:

    burndata data-before.bin --first 500300 --last 5003FF

Both ends fall on page boundaries, because that is what a page program
erases. A range that does not is refused, and named back as the smallest
range of pages that holds it rather than rounded to it: the bytes either
side would be written as well, and they have to be in the file as the
machine has them. `--trim` and a range are refused together -- `--trim`
cuts the H'FF off the end of what is to be written, so it would stop the
write short of the address asked for without saying so.

What this buys is not speed. The pages a write does not name are the pages
it cannot spoil, and every page it does name has to be right in the file,
so naming fewer of them is naming less that can be wrong.

It is the data flash's to have, and only because of the loader. `PB` is
told a bank and starts at its base -- there is nowhere in the command to
say a page -- so a range inside an application bank is refused with that
reason, rather than written from H'xx0000 whatever it was meant for.
`--digits` streams to any address with `M`, at two echoed round trips a
byte. The loader is the only thing here that takes an address with every
page, which is why the narrow write exists at all.

### Whose dump it is

Before `burnapp` or `burndata` writes anything it asks the machine for
H'200000 to H'20FFFF -- the vector table and the identity block -- and sets
the ROM's own sum of it against the file's. One command.

That is the question nothing here was asking when a bank of this machine
was written out of `v1machineimage.bin`, and the sum afterwards matched,
because a sum says the write landed and not that the bytes were the right
ones. The three images this repository has, summed over that sector:

| | sum of H'200000 to H'20FFFF | |
| --- | --- | --- |
| the machine, before `openentry` | H'005BCACA | as `openentry` reported it |
| the machine now | H'005BCA23 | and `app-before.bin` agrees, byte for byte |
| `Bernina180_20260816.bin` | H'005BCACA | the door shut: a match, by the four bytes |
| `v1machineimage.bin` | H'0058B782 | another generation: refused |

A dump taken before `openentry` ran counts as a match. The door is four
bytes, and H'005BCACA - H'A7 is exactly H'005BCA23 -- H'200004 held
H'2003A4 and now holds H'101000, and H'200005, H'200006, H'200007 are the
only addresses in the whole sector where the August dump and the copy taken
afterwards differ. Refusing that would refuse every dump anyone already
has, so the sum with the door patched to `--loader-addr` is accepted
alongside the sum without it.

What a match proves is bounded, and the bound is worth writing down because
the name invites more. Every artista 180 of a firmware generation holds the
same application, so a match says the file carries this generation's
application unaltered -- not that it was read off this machine. Nothing the
boot ROM can reach tells two machines of one generation apart: the serial
number and the counters are in the EEPROM on port 4, which only the
application reads. The mistake it does catch is the one that happened.

`--other-machine` writes it regardless, and says so while it does. That is
what `burnapp` wants when the point is to install a different firmware.

### Which processor is answering

Both of the checks above compare a file with a device, and a run came
through that passed them both while being wrong about something neither of
them looks at:

    burndata Bernina180-FullMemoryDump.bin

    the machine and this file both say they are SRMV03.01, Fritz Gegauf AG, Oct  00
    checking the application the machine holds against this file: H'200000 to H'20FFFF
    it matches: H'004F8DC6

`SRMV` is the embroidery module's identity block. The sewing machine's says
`NMMV03.01, English, Bernina E`, and its bank H'20 sums to H'005BCA23, not
H'004F8DC6. That file is a dump of the module -- 4.8% of its application
bytes agree with this machine's, the same proportion as the other
generation's image -- and the link was in the module's space, so the file
and the device agreed with each other perfectly. They were the same wrong
processor. The run went on to name the module's own boot sector as the
thing to erase to open a door.

H'57FF80 is the one thing in this protocol that says which of the two is
answering: H'B4 H'A5 in the sewing machine's own space, something else
through the bridge. In the module's dump it reads H'00 H'CE. `probe`,
`flashid` and `downloadimage` have always looked -- `downloadimage` closes
a session on its way past -- and the two commands that erase did not look
at all. They do now, before the array is identified, and they refuse rather
than close anything: the way back out is the application's business and
this is a halted boot ROM with a programmer in its hand.

`openentry` is the worse of the two for this. It reads the sector off
whatever is answering and writes it back patched, so in the wrong space it
would erase 64K of the embroidery module's boot sector and succeed.

## What is not proven here

The fake machine in `../test_bernina180flashtool.py` cannot run H8 code.
What it checks before it answers the `G` is that the bytes at the address in
H'200004 are the loader the tool carries, which is the one thing a host can
get wrong; from there it speaks the protocol and writes through a model of
`flash_write_block`.

So what the tests cover is the host's half. The loader's own instructions run
on the machine, and its multi-page loop does too: eight pages into bank
H'5E, H'5E0000 to H'5E07FF, in one second after the 28-second install, with
`checksum H'000413D8 matches` at the end. One of the eight was left erased
on purpose, so a page of H'FF passes the read-back compare the loader does
before it answers `O`.

A sum could not have established that the pages were where they were told
to go: it is order-blind, and the same eight pages permuted inside the same
2K would sum the same. So each page carried its own destination as text, and
the 2K was read back afterwards with

    downloadimage bank5E-after.bin --first 5E0000 --last 5E07FF

which took two seconds and says:

    page 0 at H'5E0000: page 0 of 8 -> H'5E0000
    page 1 at H'5E0100: page 1 of 8 -> H'5E0100
    page 2 at H'5E0200: page 2 of 8 -> H'5E0200
    page 3 at H'5E0300: page 3 of 8 -> H'5E0300
    page 4 at H'5E0400: page 4 of 8 -> H'5E0400
    page 5 at H'5E0500: erased
    page 6 at H'5E0600: page 6 of 8 -> H'5E0600
    page 7 at H'5E0700: page 7 of 8 -> H'5E0700

Every page where it was addressed, the erased one still erased, and all
2048 bytes identical to what was sent. The loader's address handling is
right, and not merely consistent with a matching sum.

Two other paths through it never will, from here. `Link.stream_loader`
refuses an image that is not a whole number of pages -- the loader takes
whole pages and the host pads nothing -- and `burn_region` always starts at
a region or bank base, so the length it asks for is always 256 and the
destination is always H'xx0000 plus a multiple of H'100. A part-page length
and an unaligned destination are therefore not expressible by this tool at
all, whatever the loader itself would do with them. They are unreachable
rather than untested, and nothing here should be read as saying the machine
has tried them.

It has been read back wider than the page, though, which is the check `L`
cannot give: the whole megabyte off the machine again afterwards, diffed
against the copy taken before. **255 bytes differ, in one run, at H'5F0000
to H'5F00FE.** Not 256, because the last byte of the page sent is itself
H'FF and the bank was already H'FF there. Every other byte of H'500000 to
H'5FFFFF is unchanged, bank H'57's journal included, so the loader wrote
where it was told and nowhere else.

(The journal not moving over two restarts says something in passing: bank
H'57 is written when the machine is used, not when it is switched on.)

The application region is the part still without a reference. Bank H'20 has
one, the file `openentry` saved; the other 31 banks have none, and nothing
has read them back since the loader ran.

What has been checked, against the ROM image rather than against the symbol
table's prose, is which registers survive a call into it. `send_serial_data_byte`
writes R6H and R6L and nothing else. `get_rx_data_full_bit` pushes R5 at entry
and pops it at exit, and in between touches only R5L and R6L -- it never writes
E5, which is what lets the workspace address be assembled a byte at a time with
a receive between each one, and would be a quiet corruption if it were not so.
The line-error service inside it costs R6 and leaves the rest alone.
`flash_write_block` saves ER0, ER1, ER2, ER4 and ER5 itself, so ER3 and ER6 are
the only registers the loader rebuilds after the call.

H'FFF000 and H'FFF800 have both been measured, one bench run each, and
neither is RAM: the ROM took the first byte and read back something else.
The first came from a wrong figure of 4K and the second from `boot.ld`'s 2K,
and between them they cost two runs to establish what section 15 of the
manual says in a sentence. That is what `ramprobe` is a reaction to, and
H'100000 to H'11FFFF is the first thing here that came from the machine
rather than from an argument -- on one machine, a byte per 4K.

The question the loader rests on -- that the data flash programs through
the ordinary H'AA/H'55/H'A0 unlock with no separate erase -- is settled from
the ROM rather than from the part. `flash_write_block` reaches
`flash_page_program` and nothing else, and `flash_page_program` sends H'A0
and 256 bytes and polls; the only caller of `flash_erase_sector` in the
whole ROM is `download_stream_amd`. That is the behaviour of an Atmel
AT29C-style part, where a page write erases the page it is writing, and the
H'00 to H'01 at H'500015 is the part doing it. What has not been read off
the part is its own identification, because it answers no autoselect at
all: the page size is 256 bytes by the eight-page read-back above, not by
anything the device said.

## Something found on the way

`'W'` is `'w'` with a count of H'FF, and that count is streaming mode:
`cmd_write(0xFF)` leaves `state_write_put` in the data states instead of
acknowledging, so the host sends one address and then two hex digits a byte
with the address walking on by itself, until a non-hex character stops it.
It is `'M'` without the flash commands and without the identify, and it
would put the loader in RAM in a fifth of the characters.

The tool uses `'w'` anyway. `'W'` reports nothing per byte, so a failure
would surface only in the read-back at the end and would not say where --
and the byte that refuses is the thing worth knowing. The two bench runs are
the argument: `'w'` named the address and the value it read back, which is
what identified the wrong RAM figure both times.
