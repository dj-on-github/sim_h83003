/* The embroidery-module application's entry table and identity block.
 *
 * The boot ROM keeps the CPU's real vector table at address 0. Most of its
 * slots are trampolines that read the handler's address out of this table
 * (at H'200000) and jump to it, so an entry here is what makes the
 * application see an interrupt at all. Slots left as H'FFFFFFFF are ones the
 * application does not handle.
 *
 * Slot 0 is the entry point, and the boot ROM checks that its top byte is
 * zero before handing over -- that is how it decides an application is
 * present. This firmware populates only slot 0, the two ITU timer slots
 * (36, 40) and the three SCI0 slots (52/53/54); there is no 'G' alt-entry.
 */
    .h8300h

    .section .apptable, "a"
    .long   _start              /*  0  entry; the boot ROM checks this  */
    .long   0                   /*  1  (no 'G' alt-entry on this build) */
    .long   0                   /*  2  */
    .long   0                   /*  3  */
    .rept   32
    .long   0xFFFFFFFF          /*  4-35 not handled                    */
    .endr
    .long   _isr_36             /* 36  ITU  H'211894                    */
    .rept   3
    .long   0xFFFFFFFF          /* 37-39                                */
    .endr
    .long   _isr_40             /* 40  ITU  H'2119B4                    */
    .rept   11
    .long   0xFFFFFFFF          /* 41-51                                */
    .endr
    .long   _isr_sci0_eri       /* 52  SCI0 ERI  H'215328               */
    .long   _isr_sci0_rxi       /* 53  SCI0 RXI  H'21543C               */
    .long   _isr_sci0_txi       /* 54  SCI0 TXI  H'213C1A               */
    .rept   9
    .long   0xFFFFFFFF          /* 55-63                                */
    .endr

/* The identity block (H'200100) and the rest of the low region -- the two
 * lookup tables, the descriptor words, the boot-callback thunks, and the
 * helper routines that sit just below the entry point -- live in prologue.S,
 * reproduced byte for byte from the dump. The reconstructed C picks up at the
 * entry point, H'2004B8, immediately below.
 */

/* ---- entry ----
 * H'2004B8. A temporary on-chip stack, the memory check, then the real stack
 * in external RAM before anything else. The stack has to exist before any C
 * runs, so this much cannot be C. memory_check reports whether to cold-start
 * (it always does); app_init never returns, and if it did app_main is the
 * self-branch trap the original falls into.
 */
    .section .text.start, "ax"
    .global _start
_start:
    mov.l   #0xFFFFFF00, er7        /* temporary stack, on-chip RAM     */
    jsr     @_memory_check
    mov.l   #0x00060000, er7        /* the real stack, external RAM     */
    mov.b   r0l, r0l
    beq     1f
    jsr     @_cold_start            /* only when the check says so      */
1:  jsr     @_app_init
    jmp     @_app_main
