/* Layout of the embroidery-module application image.
 *
 * The application does not own the CPU's vector table -- the boot ROM does,
 * at address 0. What it owns is the table at H'200000 that the boot ROM's
 * trampolines fetch handlers from, so this is both an entry table and, for
 * the interrupts the application takes, its vector table.
 *
 *   H'200000  the table: 64 longwords. Slot 0 is the entry point, and it is
 *             a symbol reference, so it follows the code wherever it is put.
 *   H'200100  the identity block, lookup tables, thunks and helper routines,
 *             reproduced byte for byte (prologue.S), ending at H'2004B7.
 *   H'231000  the reconstructed C.
 *
 * WHY THE CODE IS NOT AT H'2004B8, WHERE THE ORIGINAL'S IS
 * It used to be, and that was wrong. The reconstruction grows upwards, and
 * the original's own routines start at H'2004B8 -- so as it grew it covered
 * the addresses of routines it was still calling natively. Those calls kept
 * working syntactically and stopped reaching the original: they landed in
 * the reconstruction's own code. Eight of them were doing that in
 * main_dispatch, silently, and a ninth cost a long session to find.
 *
 * Reconstructing the overrun routines does not fix it -- the image grows
 * again and reaches the next ones. So the code is linked instead into the
 * erased flash above the application, where there is nothing to overrun:
 *
 *   H'230000-H'2303BC  substitution tables (block_scramble's) -- live data
 *   H'2303BD-H'24FFFF  erased, H'FF throughout
 *
 * H'231000 clears the tables with room to spare. On THIS dump the erased
 * flash runs out at H'250000, where built-in design tables begin; the
 * reconstruction filled it as of H'20398C. Later versions of the module
 * carry a larger flash, so a bigger binary fits there, and the region is
 * extended to H'270000 to match -- H'250000-H'25FFFF (a built-in table on
 * this dump) and the erased window at H'260000 are given over to code. When
 * the image grows past H'250000 the full comparison suite is what proves
 * nothing tested reads the overwritten span; a failure would name the
 * address. H'270000 stops short of the H'270000 table and the H'280000 card
 * region, both of which routines do read.
 *
 * The consequence, and it is a good one: everything from H'2004B8 to
 * H'22FFFF in a merged image is the ORIGINAL's code, untouched. A native
 * call always reaches the original, whatever has been rebuilt.
 */
OUTPUT_ARCH(h8300h)
ENTRY(_start)

MEMORY {
    apptable (r)  : ORIGIN = 0x200000, LENGTH = 0x100
    prologue (rx) : ORIGIN = 0x200100, LENGTH = 0x3B8
    code    (rx)  : ORIGIN = 0x231000, LENGTH = 0x3F000
}

SECTIONS {
    .apptable : { KEEP(*(.apptable)) } > apptable
    .prologue : { KEEP(*(.prologue)) } > prologue

    /* --gc-sections is here for libgcc's sake: it drops the arithmetic the
       application does not use. The application's own objects are KEEPt,
       because most of what they hold is reached from the original's jump
       tables rather than from anything the linker can see. */
    .text : {
        *(.text.start)
        KEEP(vectors.o(.text .text.*))
        KEEP(app_*.o(.text .text.*))
        KEEP(app_*.o(.rodata .rodata.*))
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > code

    /* Writable data lives in RAM. Nothing is copied there by the linker: the
       startup code clears and copies what it needs, as the original does. */
    .data : { *(.data .data.*) } > code
    .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) } > code

    /DISCARD/ : { *(.comment) *(.note*) }
}
