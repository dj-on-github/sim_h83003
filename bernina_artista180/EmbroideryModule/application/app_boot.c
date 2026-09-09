/* The embroidery-module application, rebuilt in C: the entry sequence.
 *
 * The boot ROM jumps to slot 0 of the table at H'200000, which is H'2004B8.
 * vectors.S holds the few instructions that must be assembly (the two
 * stacks); everything the entry does after that is here.
 *
 * Part of the reconstruction. app.h holds the addresses these routines work
 * through and the declaration of every one another file calls.
 */
#include "app.h"

/* H'201104. The memory check is two instructions -- load 1, return. There is
 * no test; every start is a cold start. Reproduced exactly. */
u8 memory_check(void)
{
    return 1;
}

/* ---- the clear/copy primitives cold_start works through ----------------
 * Four leaves the original's startup calls with immediate address arguments.
 * Several of cold_start's calls pass matching endpoints and so do nothing;
 * they are reproduced anyway, because the point of this file is to match the
 * original's effect on memory byte for byte.
 */

/* H'2005F6. Zero bytes below `end`, descending, until its low 16 bits reach
 * `stop`. Compares only the low word, as the original does (CMP.W). */
static void fill_word_desc(u16 stop, u32 end)
{
    while ((u16)end != stop) {
        end--;
        *(volatile u8 *)end = 0;
    }
}

/* H'200602. Zero [lo, hi), descending (CMP.L / MOV.B #0,@-ERn). */
static void fill_range(u32 lo, u32 hi)
{
    while (hi != lo) {
        hi--;
        *(volatile u8 *)hi = 0;
    }
}

/* H'2005DE. Copy from `src` to `dst`, ascending, until the source pointer's
 * low 16 bits reach `count` (CMP.W). */
static void copy_wordcount(u32 src, u16 count, u32 dst)
{
    while ((u16)src != count) {
        *(volatile u8 *)dst = *(volatile u8 *)src;
        src++;
        dst++;
    }
}

/* H'2005EA. Copy [src, end) to `dst`, ascending (CMP.L). */
static void copy_range(u32 src, u32 end, u32 dst)
{
    while (src != end) {
        *(volatile u8 *)dst = *(volatile u8 *)src;
        src++;
        dst++;
    }
}

/* H'2004D8. Clear the application's work RAM and lay down its initialised
 * data. The clears cover the external-RAM scratch areas and the on-chip RAM
 * variables; the copy at the end brings a small initialised block down from
 * flash (H'22FF42) into external RAM. The degenerate calls (matching
 * endpoints) are the original's own -- kept so this matches instruction for
 * instruction in intent and byte for byte in effect. */
void cold_start(void)
{
    fill_word_desc(0x0000, 0x00020000);
    fill_word_desc(0x0000, 0x00020000);

    fill_range(0x00020000, 0x00020000);
    fill_range(0x0002001C, 0x00021FE0);
    fill_range(0x00024000, 0x000444C8);
    fill_range(0x00044E00, 0x0005EEC8);
    fill_range(0x00FFFED0, 0x00FFFF31);
    fill_range(0x00FFFD24, 0x00FFFE92);

    copy_wordcount(0x00200300, 0x0300, 0x00020000);
    copy_wordcount(0x002004B8, 0x04B8, 0x00020000);

    copy_range(0x0022FF42, 0x0022FF42, 0x00020000);
    copy_range(0x0022FF42, 0x0022FF5E, 0x00020000);

    /* A descriptor-driven fill: pairs of (lo, hi) longwords at H'22FF5E, run
     * until the cursor reaches the end. The table is empty on this build. */
    {
        u32 cur = 0x0022FF5E;
        u32 end = 0x0022FF5E;
        while (cur != end) {
            u32 lo = *(volatile u32 *)cur; cur += 4;
            u32 hi = *(volatile u32 *)cur; cur += 4;
            fill_range(lo, hi);
        }
    }

    copy_range(0x002303BE, 0x002303BE, 0x00021FE0);
}

/* ---- the bring-up chain app_init works through -------------------------
 * The six routines it calls in order before entering the main dispatcher
 * live in app_bringup.c, each named for what its opening does and carrying
 * its address; their bodies are stubs until reconstructed. They are kept in
 * their own file so the calls survive as calls -- an empty routine in the
 * same file as app_init would be inlined to nothing and the structure lost.
 *
 * H'20110A. The real main. It brings the peripherals up through the six
 * routines, clears the pass counter at H'02058E, then runs the dispatcher,
 * which loops and does not return. Reproduced call for call; the bodies of
 * the routines it calls are filled in one at a time. */
void app_init(void)
{
    interrupt_controller_init();   /* H'20110A  BSR sub_201C16 */
    startup_phase_init();          /* H'20110E  BSR sub_201998 */
    slot_table_init();             /* H'201112  JSR sub_2115C6 */
    work_pointer_table_init();     /* H'201116  BSR sub_201B10 */
    settings_bringup();            /* H'20111A  JSR sub_20B5BA */
    item_state_init();             /* H'20111E  JSR sub_210E64 */

    REG16(0x0002058EUL) = 0;       /* H'201122  SUB.W R6,R6; MOV.W R6,@H'02058E */

    main_dispatch();               /* H'20112A  the state machine */
}

/* H'201108. Not the main loop -- app_init is. This is the trap the entry
 * jumps to if app_init ever returns, a single instruction branching to
 * itself in the original. Reproduced exactly. */
void app_main(void)
{
    for (;;) {
    }
}

/* The interrupt handlers the entry table vectors -- the two ITU stepper
 * handlers and the three SCI0 handlers -- now live in app_motor.c and
 * app_sci.c. There are no stubs left. */

