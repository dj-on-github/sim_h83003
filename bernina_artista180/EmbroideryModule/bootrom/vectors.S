/* Vector table and interrupt trampolines -- embroidery module (BOSV01.43).
 *
 * The same scheme as the sewing machine's boot ROM. The table is not just
 * interrupt vectors: slots 1-6 and 22 hold pointers to boot ROM routines the
 * application calls through JSR @@aa:8, a memory-indirect call that takes its
 * target from the low 256 bytes. Leaving those at zero sends the application
 * to address 0 the first time it uses one.
 *
 * The trampolines cannot be C. Each fetches the real handler's address from
 * the application's table at H'200000, writes it to on-chip RAM at H'FFFD18,
 * then overwrites that longword's top byte with H'5A -- the opcode for
 * JMP @aa:24 -- so the four bytes become a jump instruction, which it then
 * jumps to. ER0 must be restored before the handler runs, so the target
 * cannot live in a register. This is byte-for-byte the original's trick; the
 * trampoline block sits at H'000150 in the dump.
 *
 * Boot-ABI slot targets in the original (from the vector table at 0):
 *   1  -> H'0017CA  the serial service / download protocol
 *   2  -> H'00046E  the delay loop
 *   3  -> H'000EC0
 *   4  -> H'002A00  serial bridge
 *   5  -> H'002BDC
 *   6  -> H'002BF0
 *   22 -> H'002C06  utility (not a trampoline)
 */

    .h8300h

    .equ APP_TABLE, 0x200000
    .equ SCRATCH,   0xFFFD18
    .equ JMP_ABS24, 0x5A

/* One trampoline. \v is the vector number. */
    .macro TRAMP v
    .global tramp_\v
tramp_\v:
    .set slot, APP_TABLE + \v * 4
    push.l  er0
    mov.l   @slot:32, er0
    bra     _dispatch:16
    .endm

/* ---- vector table, at address 0 ---- */
    .section .vectors, "a"
    .long   _start              /*  0 RESET  */
    .long   _serial_service     /*  1 -> H'0017CA */
    .long   vec2_delay          /*  2 -> H'00046E, the delay loop */
    .long   vec3_slot           /*  3 -> H'000EC0 */
    .long   vec4_bridge         /*  4 -> H'002A00 */
    .long   vec5_slot           /*  5 -> H'002BDC */
    .long   vec6_slot           /*  6 -> H'002BF0 */
    .irp v, 7,8,9,10,11,12,13,14,15,16,17,18,19,20,21
    .long   tramp_\v
    .endr
    .long   vec22_util          /* 22 -> H'002C06 */
    .long   0                   /* 23 reserved */
    .irp v, 24,25,26
    .long   tramp_\v
    .endr
    .long   0                   /* 27 */
    .irp v, 28,29,30
    .long   tramp_\v
    .endr
    .long   0                   /* 31 */
    .irp v, 32,33,34
    .long   tramp_\v
    .endr
    .long   0                   /* 35 */
    .irp v, 36,37,38
    .long   tramp_\v
    .endr
    .long   0                   /* 39 */
    .irp v, 40,41,42
    .long   tramp_\v
    .endr
    .long   0                   /* 43 */
    .irp v, 44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60
    .long   tramp_\v
    .endr
    .long   0, 0, 0             /* 61-63 */

/* ---- the trampolines ---- */
    .section .trampolines, "ax"
    .irp v, 7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,24,25,26,28,29,30,32,33,34,36,37,38,40,41,42,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60
    TRAMP \v
    .endr

    .global _dispatch
_dispatch:
    mov.l   er0, @SCRATCH:32        /* the handler address, 4 bytes */
    mov.b   #JMP_ABS24, r0h
    mov.b   r0h, @SCRATCH:32        /* top byte becomes the opcode */
    pop.l   er0                     /* the handler must see it untouched */
    jmp     @SCRATCH:24             /* run the instruction just built */

/* ---- vector-slot entry shims ----
 * The application (untouched original binary) calls these the original ROM's
 * way: first argument in ER6, others on the stack, result in R6. GCC passes
 * arguments in ER0/ER1/ER2 and returns in R0. These shims translate. Slots 5,
 * 6 and 22 take nothing and return a word, so their shims call the C body and
 * move R0 into R6. Slot 3 takes three arguments -- a pointer in ER6 and two
 * longwords already on the caller's stack -- which its shim moves into ER0/
 * ER1/ER2, preserving the caller's ER0-ER3 the way the ROM did.
 *
 * Slot 1 needs no shim: the serial service takes nothing and returns nothing.
 */
    .section .text.shims, "ax"

    .global vec2_delay
vec2_delay:                         /* void delay(u16 units) */
    mov.w   r6, r0
    jmp     @_delay

    .global vec3_slot
vec3_slot:                          /* void boot_slot3(u32 src, addr, len) */
    push.l  er3                     /* preserve the caller's ER0-ER3 */
    push.l  er2
    push.l  er1
    push.l  er0
    mov.l   er6, er0                /* ER0 = source pointer            */
    mov.l   @(0x14,er7), er1        /* ER1 = flash address (stack arg) */
    mov.l   @(0x18,er7), er2        /* ER2 = length        (stack arg) */
    jsr     @_boot_slot3
    pop.l   er0
    pop.l   er1
    pop.l   er2
    pop.l   er3
    rts

    .global vec4_bridge
vec4_bridge:                        /* int serial_bridge(u16 term_seed) */
    mov.w   e6, r0
    jsr     @_serial_bridge
    mov.w   r0, r6
    rts

    .global vec5_slot
vec5_slot:                          /* int sel_sci0(void) */
    jsr     @_sel_sci0
    mov.w   r0, r6
    rts

    .global vec6_slot
vec6_slot:                          /* int sci0_selected(void) */
    jsr     @_sci0_selected
    mov.w   r0, r6
    rts

    .global vec22_util
vec22_util:                         /* int bridge_requested(void) */
    jsr     @_bridge_requested
    mov.w   r0, r6
    rts

/* ---- reset ----
 * The stack pointer must exist before any C runs. H'FFFDF4 is where the
 * original puts it (boot_reset at H'000448), near the top of on-chip RAM,
 * below the state block the boot ROM and application share.
 */
    .section .text.start, "ax"
    .global _start
_start:
    mov.l   #0xFFFDF4, er7
    jsr     @_boot_main
1:  bra     1b
