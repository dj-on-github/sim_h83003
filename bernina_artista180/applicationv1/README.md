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

## Status — this is groundwork, not a reconstruction

The mechanical port is done. The hand part has not started. Every routine in
this tree still carries V2's logic; what has been done is move it onto V1's
addresses and work out how far that gets.

| | |
| --- | --- |
| instructions the two builds share, modulo addresses | 59,688 of 100,029 — **59.7%** |
| V1 instructions in all | 77,701 (V2 has 100,029: V1 is 22% smaller) |
| unaligned stretches | 3,253 |
| RAM addresses placed | 730 of 1,007 seen, in 105 blocks of constant shift |
| data addresses rewritten in the C | 6,793 moved, 970 unplaceable (`analysis/unplaceable.txt`) |
| flash data pointers repaired | 136 of 231 |
| cases carried over from V2 | 5,341 of 6,731 (1,390 routines have no V1 counterpart) |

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
    band, so those bands move.
  * **The version string is `NMMV01.47`,** `Februar 98`. Two pieces of code
    compare against it -- `config_block_check` against the flash copy at
    `H'57FFB0`, and `module_identify` against the module's reply -- so it has
    to be the original's. `vectors.S` says so at length.
  * **`screen_dispatch` is bigger in V1,** not smaller, and does not line up
    from its first instruction. Not yet understood.

## The tools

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
