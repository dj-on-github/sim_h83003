# What `artista_180_flash_v1.bin` actually is

The other two builds are reconstructed against full 16 MiB memory dumps of a
running machine. V1 came as a flash image instead, and it is not a flat
picture of the address space: read it as one and nothing is where the code
says it should be. `artista180_v1_flat.bin` is built from it, and this is the
derivation.

## The file

    0x000000 - 0x008000   boot ROM          ->  H'000000
    0x008000 - 0x308000   the 3 MiB flash   ->  H'200000 - H'500000
    0x308000 - 0x308100   trailer, discarded

0x8000 + 0x300000 + 0x100 is the file's length exactly.

The first 0x8000 bytes are byte for byte the first 0x8000 of
`host/embroidery_rom_SRMV01.48.bin`, which is a full dump of the embroidery
module and has its boot ROM at address nought. The sewing machine's V1.47 and
the module's V1.48 ship the same boot block; both are dated Februar 98.

Everything after it is the flash, at `address = offset + H'1F8000`. Three
things settle that base, and they agree:

  * the identity block. H'200100 in both other builds; file 0x008100 here,
    and it reads `NMMV01.47`, `English`, `Bernina Electronic AG`,
    `Februar 98`.
  * the application's entry table at H'200000. File 0x008000 holds
    `00 20 02 00  00 20 03 84`, two pointers into H'2002xx -- so the V1
    application is linked at H'200000 like the others. V2's is
    `00 20 02 00  00 20 03 A4`.
  * the pattern data ends at H'3EE000, which is `mergeapp`'s `DATA_TOP` for
    the other two builds as well.

## The part that is not a straight window

The upper flash is a 1 MiB device and it is **at H'400000 in V1, where V2 and
V3 have it at H'500000**. The item catalogue is at H'400000: 0x18-byte
descriptors, `000E0000 000E0000 ...` in entry nought exactly as in V2, and
the code references H'400000 seventeen times.

But the code reads the *settings* out of H'57FF80, H'57B0F0 and their
neighbours -- the same addresses V2 uses, forty-odd references -- and the
file stops at H'500000. The content is there at H'47FF80 and H'47B0F0:

    H'47FF80  b4 a5 00 00 03 be 00 04   V2's H'57FF80  b4 a5 00 00 1a 89 00 20
    H'47B0F0  00 01 01 01 00 01 00 01   V2's H'57EFC4  00 01 01 01 00 01 00 01

So the device answers at H'400000 and again at H'500000: a 1 MiB part behind
a chip select that covers two. The flat image mirrors H'400000-H'500000 into
H'500000-H'600000 for that reason. If the mirror were wrong the settings
reads would come back H'FF and `config_block_check` would reflash on every
boot, which is loud and has not happened.

Note which half moved and which did not. The catalogue moved with the device,
to H'400000. The settings did not move at all, because the code reaches them
through the alias. A reconstruction that shifted the whole region by
H'100000 would get the catalogue right and the settings wrong.

## What the image does not have

A flash image has no RAM, which costs nothing here: every case boots from
reset and the ROM fills RAM itself. What is genuinely absent is the user
flash. V2's dump has H'57B000-H'596000 populated; V1's device has only
H'47A800-H'480000, and most of that is erased. The pages V2 reads for the
user items (H'57EExx) and the saved queue (H'57Cxxx) are H'FF here. That is
a property of the machine the flash came off, not of the firmware.

## Checks

    dart run tool/trace_run.dart bernina_artista180/artista180_v1_flat.bin --steps 2000000

reaches H'20C57A, paints H'040000 upward and writes H'0E0000 and H'11FF00 --
the same shape as a V2 or V3 boot.
