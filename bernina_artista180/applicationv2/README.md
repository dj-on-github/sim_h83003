# Application, V2 — the NMMV02.08 build

The same job as `../application`, against the other dump. `../application`
rebuilds the **V3.01** firmware from `Bernina180_20260816.bin`; this rebuilds
the **V2.08** firmware from
`MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin`.

    make            # -> app.bin, and the mergeapp host tool
    ./mergeapp -a app.bin -m ../MemoryDump-SewingMachine-NMMV02.08-*.bin -o merged.bin
    dart run tool/compare_routines.dart bernina_artista180/applicationv2/routines.json \
        --rebuilt merged.bin

## Status — read this first

**The mechanical part is done and the hand part is not.** This tree builds,
and about seven eighths of it is right by construction. The rest is
identified, listed, and still carries V3 logic. It is a starting point with
a map of what is left, not a finished reconstruction.

| | |
| --- | --- |
| instructions the two builds share, modulo addresses | 90,393 of 102,890 — **87.9%** |
| RAM addresses moved automatically | 7,959 |
| addresses that could not be placed | 13 (listed in `analysis/unplaceable.txt`) |
| **functions whose code genuinely differs** | **108** (listed in `analysis/functions.txt`) |
| of those, failing their cases too | **61** — the actual work order, in `analysis/worklist.txt` |
| of those, done | 6 — `touch_hit`, `module_hoop_screen`, `module_sizes_screen`,
`module_turn_fits`, `module_panel_screen`, `module_busy` |
| test cases carried over from V3 | 6,751 of 6,811 |
| **cases this tree passes against the V2 image** | **5,910 of 6,751 — 87.5%** |
| distinct routines with a failing case | 325 (`analysis/failing_routines.txt`) |

The 325 is larger than the 108 for the reason it should be: a routine whose
own code is identical still fails if something it calls is not, and a routine
that reads one of the tables the two builds lay out differently fails without
any code being wrong at all. `analysis/functions.txt` is the list to work
from; `analysis/failing_routines.txt` is how progress gets measured.

`analysis/worklist.txt` crosses the two and is the list to actually work:
**61 routines whose own code differs and whose cases fail**, ordered by how
many cases each one is costing. 512 of the 1,490 failures are theirs; the
other 978 belong to routines that match perfectly and fail through something
they call, so they should come right on their own.

Working `functions.txt` top-down by size is the wrong order, and `touch_hit`
is why. Its code genuinely differs -- V3 has a whole remote-press path that
V2 has not got -- and removing it was right, but the pass count did not move,
because no case ever sets the two bytes that would have taken the removed
path. Size of difference is not size of consequence.

The functions in `analysis/functions.txt` are the work that remains. Each
needs its V2 disassembly read and its C rewritten, the same way
`../application` was built in the first place. `tools/show.py <name>` puts
the two disassemblies side by side and says where the difference actually
starts; `tools/check.sh <name>` rebuilds and runs that routine's cases.

**The list is a starting point, not a work order.** Three things get onto it
that are not work, and each was found by going through the first few:

*The difference is after the routine, not in it.* A stretch is attributed to
the routine that precedes it, and a routine that ends where a table begins
gets blamed for the table. `str_to_long` looked like 2,296 instructions of
difference and is in fact identical. The classifier now works out where each
routine really ends -- the first RTS that nothing inside it jumps past -- and
drops these.

*The code moved rather than changed.* The alignment walks both images
forwards, so a routine V2 puts somewhere else entirely cannot be matched in
place: it reads as missing here and appearing there. `item_records_copy`
looked like 712 instructions gone and is byte-for-byte the same code
relocated by H'BD0. The classifier now looks each stretch up by its shape
anywhere in V2 before believing it.

*The code was never reconstructed.* `message_state_clear` is followed by 106
instructions V2 does not have, and no C function implements them -- the V3
reconstruction did not cover that routine either, so there is nothing here to
change.

## What is actually different between V2.08 and V3.01

Measured, not guessed. `tools/align.py` produces all of it.

**They are the same program, built twice.** A byte comparison of
`H'200000`-`H'250FFF` says 89.6% of it differs, which tells you nothing: the
builds put things in different places. Compare the instructions with their
addresses blanked and 87.9% of them line up exactly.

**V3 is the bigger build**: 330,494 bytes of content against V2's 321,200,
and 102,890 instructions against 100,028. The 9,294 bytes V3 adds are not
spread evenly -- they are the routines in the table below.

**RAM moved in 26 blocks.** Not by one offset — by a different amount in
each block, as things were inserted and removed. The blocks are in
`analysis/shifts.json`; the largest move is 756 bytes. Nothing at
`H'FFD000` or above moved at all, which is the on-chip RAM and the register
file, and is exactly what should happen. All 73 mappings there came out as
identities on their own, without being told to, which is the strongest single
check that the alignment is real.

**Three buffers are 80 bytes bigger in V2.** `H'11B11E`, `H'11B198` and
`H'11B212` in V3 sit 122 bytes apart; the three they correspond to in V2 sit
202 apart. They are not an array — the code loads each base separately — they
are three buffers of the same kind, and V2 gives each one more room. Both
builds read a count word from the base and hand the base to the same routine,
so the fronts are laid out the same way and an offset into one is the same
offset into the other.

**No constant changed inside an instruction that otherwise matched.** Zero,
across all 90,393 aligned instructions. Whatever the differences between the
two versions are, they are not tuning: they are whole routines written
differently.

**The biggest single differences**, by how much code did not line up:

| function | at (V3) | V3 instrs | V2 instrs |
| --- | --- | --- | --- |
| `item_records_copy` | `H'200D44` | 712 | 0 |
| `module_sizes_screen` | `H'22DBFA` | 707 | 53 |
| `pattern_variant_flag` | `H'20258A` | 0 | 498 |
| `module_count_label` | `H'23202A` | 264 | 0 |
| `module_turn_fits` | `H'245848` | 56 | 260 |
| `sew_limits_apply` | `H'207DAA` | 0 | 236 |
| `module_key` | `H'237E3C` | 236 | 71 |
| `module_hoop_screen` | `H'22C24C` | 209 | 85 |
| `touch_hit` | `H'210EE2` | 202 | 8 |

A zero on one side means that stretch has no counterpart in the other build
at all. The embroidery module's screens dominate the list, which fits: that is
where the two versions of the machine differ in what they can do.

## How this tree was made

`tools/` holds it, and it is worth keeping rather than being scaffolding:
pointed at any two builds it does the same job again.

| | |
| --- | --- |
| `align.py` | lines the two disassemblies up instruction by instruction, patience-style, and writes the address map and the stretches that did not line up |
| `classify.py` | turns those stretches into a list of functions, using the V3 `routines.json` to say what owns what |
| `shiftmap.py` | boils the address map down to blocks of constant shift, so an address the map never saw can still be placed |
| `translate.py` | rewrites the V3 C for the V2 layout |
| `remap_cases.py` | moves the 6,811 V3 test cases onto the V2 build |

Nothing here guesses. An address the shift model cannot place is left where
it was and reported, because a variable put somewhere plausible and wrong is
the one outcome worth avoiding: the code would build, run, and quietly
corrupt something.

## What is not done

- **The 112 functions in `analysis/functions.txt`.** They currently hold V3
  logic with V2 addresses, which is wrong in whatever way the two versions
  differ. This is the bulk of the remaining work.
- **13 addresses in `analysis/unplaceable.txt`**, each sitting in a narrow gap
  between two blocks that moved by different amounts. They are left at their
  V3 values and need reading out of the V2 disassembly by hand.
- **101 addresses in the test fills** are dropped for the same reason, which
  makes those cases seed slightly less of memory than the V3 ones did.
- **102 of the 108 differing functions.** Six are done. The work is
  clustered: the embroidery module's screens are most of the top of the list.
  `analysis/module_screens.md` covers the two that are finished --
  `module_hoop_screen` (124 of 131 cases) and `module_sizes_screen` (46 of
  49) -- along with `module_turn_fits`, which this build gives one argument
  where V3 gives three.

- **A pairing in the map was wrong, and one may still be.** The alignment had
  V3's sizes screen paired with V2's hoop screen, and the mistake survived
  its own tests: the harness compared the rewritten code against the routine
  the map named, so a consistent mis-pairing passes. It was caught by the
  screen number each handler writes to `H'114D8E` and by the box counts,
  which disagreed. `analysis/overrides.json` carries the corrections and
  `remap_cases.py` applies them over the map.

  Nothing has checked the other pairings the same way. Two handlers that
  resemble each other are exactly where this goes wrong, and the map is not
  evidence about itself -- so before rewriting anything, confirm the pairing
  against something the alignment did not produce.

- **Pointers into the flash data are paired now, and that was worth more
  than any single function.** `align.py` pairs code addresses and RAM
  addresses and nothing else, so a constant like `H'34C8D3` -- a bitmap in
  the graphics data above the code -- fell through as an unexplained
  difference and the C kept V3's value. Pointed at the V2 image that lands in
  the wrong bitmap, which shows up as the wrong pixels and nothing else: no
  crash, no wrong branch, just a picture that is not the one the ROM draws.

  They pair easily once you look in the right place. A routine that is
  otherwise identical differs in one instruction, the two instructions have
  the same shape, and the only thing between them is the constant.
  `datamap.py` collects those and `applydata.py` puts them into the C. 54
  pointers, 78 uses, and the graphics turn out to have moved in two blocks of
  about 12 KB.

  It took the pass count from 5,336 to 5,708 on its own -- more than the six
  hand-written functions put together.

  The 45 in `analysis/unpaired_data.txt` are left alone. They fall outside
  every block, and most are in the `H'57xxxx` data flash, which is the
  machine's own storage rather than the build's: they appear the same number
  of times in both images, so they did not move.

- **Two more tools, and a lead worth following.** `tools/callees.py <name>`
  walks down from a routine and says which of the things it reaches differ or
  are failing, so the search stops at the routine that has to change rather
  than at the one whose cases happen to fail. `tools/checkaddr.py <name>
  <file>` reads the addresses out of a C function and out of the V2 routine
  it stands for and says which appear in one and not the other -- a
  translation can be wrong in one place and right everywhere else, and the
  result builds, runs, and quietly reads the wrong variable.

  Run over the whole tree, `checkaddr` finds **31 functions using an address
  their V2 routine never mentions**. Some are the thirteen in
  `unplaceable.txt`, which are known to be wrong and were left at their V3
  values on purpose; the rest have not been looked at. That list is the next
  systematic thing to work through, and it is likely worth more than any
  single function on the worklist -- the flash-pointer fix was found the same
  way.

- **A byte V3 added, mapped on top of one V2 uses.** The shift model pairs
  what it can, and a single sighting is enough. V3's `H'114D94` has no V2
  counterpart at all -- V3 names it eight times, V2 names nothing -- but the
  model put it on `H'114D20`, which is where V3's `H'114D62` really goes. So
  four stores in the C went to a live variable, and in `app_press.c` one of
  them undid the store two lines above it.

  `overrides.json` now carries a `noCounterpart` list. Anything on it is a
  byte to take the code out for, not one to translate, and nothing should map
  onto it. The eleven there are the three `H'1040Bx`, `H'104077`, `H'114D94`,
  the three remote-press bytes and the three `H'11A1Ax`.

  This is the third boundary the model has got wrong, after the flash data
  and the string tail. The pattern is the same each time: a rule that is
  right almost everywhere, applied where there was no evidence.

- **Strings live inside what the aligner calls code, and were missed twice.**
  The application's strings and small tables sit at `H'24E000`-`H'251000`,
  above the code and below the pattern data. `align.py` calls that range code,
  so `translate.py` left it alone; `datamap.py`'s floor was `H'251000`, so it
  never looked either. Fifteen such pointers kept their V3 values, and one of
  them -- `H'250ADD` in `module_letter_box` -- was the whole of the drawing
  difference under `panel_strip_box`.

  Nine are pinned down by an aligned instruction that references them, and
  those are applied. The six in `analysis/unpaired_tail.txt` are referenced
  only from code that itself differs, so there is no aligned pair to read the
  answer off, and they are left alone.

  The shifts here are not all the same -- -9278 for one group and -9290 and
  -9294 for another -- which is what strings of changed length do.

- **Data tables have not been looked at.** `mergeapp` splices the built code
  over the V2 image and leaves everything above it alone, so the tables above
  `H'2310EB` are V2's own; the ones the C carries are still V3's. At least one
  table is known to differ -- `H'24B92C` in V3 against `H'24978A` in V2 -- and
  nothing has been done about it.
