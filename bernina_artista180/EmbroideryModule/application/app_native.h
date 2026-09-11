#ifndef APP_NATIVE_H
#define APP_NATIVE_H

#include "app.h"

/* ---- reaching the routines that are not reconstructed yet ---------------
 * The module's own convention, not the compiler's: the first argument goes
 * in ER6 and any result comes back in R6L, and a routine is free to leave
 * ER1..ER5 as it likes. The address is loaded into ER0 and reached with
 * JSR @ERn, so a plain function address works without a name.
 *
 * These live in a header so every reconstructed span -- the main loop and
 * the per-pass leaves below it -- reaches an unrebuilt routine the same way.
 */

/* No argument, result ignored. */
static inline void nat0(u32 addr)
{
    register u32 a __asm__("er0") = addr;
    __asm__ volatile("jsr @%0"
                     : "+r"(a)
                     :
                     : "er1", "er2", "er3", "er4", "er5", "er6", "cc", "memory");
}

/* No argument, byte result from R6L. */
static inline u8 nat_r(u32 addr)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6");
    __asm__ volatile("jsr @%1"
                     : "=r"(r6)
                     : "r"(a)
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
    return (u8)r6;
}

/* No argument, word result from R6. */
static inline u16 nat_rw(u32 addr)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6");
    __asm__ volatile("jsr @%1"
                     : "=r"(r6)
                     : "r"(a)
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
    return (u16)r6;
}

/* Argument in ER6, result ignored. */
static inline void nat_a(u32 addr, u32 arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = arg;
    __asm__ volatile("jsr @%0"
                     : "+r"(a), "+r"(r6)
                     :
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
}

/* Argument in R6L, byte result from R6L. */
static inline u8 nat_ar(u32 addr, u32 arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = arg;
    __asm__ volatile("jsr @%1"
                     : "+r"(r6)
                     : "r"(a)
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
    return (u8)r6;
}

/* Argument in ER6, word result from R6. H'217E78, which both the session
 * re-open and the colour-block select ask before going on, answers this
 * way. */
static inline u16 nat_arw(u32 addr, u32 arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = arg;
    __asm__ volatile("jsr @%1"
                     : "+r"(r6), "+r"(a)
                     :
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
    return (u16)r6;
}

/* Two stacked longwords and ER6: H'218246 reads a length, a destination and
 * a source that way. `first` is the one nearest the return address. */
static inline void nat_stkll(u32 addr, u32 first, u32 second, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 l1 __asm__("er1") = first;
    register u32 l2 __asm__("er2") = second;

    __asm__ volatile("mov.l er2,@-er7\n\t"
                     "mov.l er1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #4,er7\n\t"
                     "adds #4,er7"
                     : "+r"(a), "+r"(r6), "+r"(l1), "+r"(l2)
                     :
                     : "er3", "er4", "er5", "cc", "memory");
}

/* A stacked longword, a stacked word above it, and ER6 -- the shape three of
 * the block-move leaves take (H'216C0C, H'216ADC and H'21C9DC all read a
 * destination, a source and a length this way). The callee does not pop. */
static inline void nat_stklw(u32 addr, u32 lword, u16 word, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 w1 __asm__("er1") = lword;
    register u32 w2 __asm__("er2") = word;

    __asm__ volatile("mov.w r2,@-er7\n\t"
                     "mov.l er1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #4,er7\n\t"
                     "adds #2,er7"
                     : "+r"(a), "+r"(r6), "+r"(w1), "+r"(w2)
                     :
                     : "er3", "er4", "er5", "cc", "memory");
}

/* Argument in ER6 AND a value in ER4, longword result in ER6.
 *
 * H'2186AC needs this. Its three arms all set ER4 from the sizes at
 * H'020D46/47, but the fall-through -- taken whenever H'024481 is not H'00,
 * H'10 or H'20 -- SETS ER4 NOWHERE, and the routine still ends `ADD.L #7,ER4
 * / MOV.L ER4,ER6`. It therefore answers with the CALLER'S ER4 plus seven.
 * H'2193E4 is holding the hoop capacity in ER4 across that call, so on the
 * fall-through the design's demand comes out as the capacity plus seven and
 * the design never fits. Reproducing that needs ER4 set on the way in.
 */
static inline u32 nat_a_r4(u32 addr, u32 arg6, u32 arg4)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = arg6;
    register u32 r4 __asm__("er4") = arg4;
    __asm__ volatile("jsr @%1"
                     : "+r"(r6), "+r"(a), "+r"(r4)
                     :
                     : "er1", "er2", "er3", "er5", "cc", "memory");
    return r6;
}

/* No argument, longword result in ER6. H'217274 and H'217298, the two hoop
 * measurements the sew-ready test compares, both zero ER6 before reading
 * anything, so there is nothing to hand them. */
static inline u32 nat_rl(u32 addr)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6");
    __asm__ volatile("jsr @%1"
                     : "=r"(r6)
                     : "r"(a)
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
    return r6;
}

/* Argument in ER6, longword result in ER6. The card routines take and
 * return addresses and sizes this way (H'20C038). */
static inline u32 nat_al(u32 addr, u32 arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = arg;
    __asm__ volatile("jsr @%1"
                     : "+r"(r6), "+r"(a)
                     :
                     : "er1", "er2", "er3", "er4", "er5", "cc", "memory");
    return r6;
}

/* Two arguments -- the first in ER6, the second in ER5 -- and a longword
 * result in ER6. Used for H'20068C, the 32-by-16 divide the card sizing
 * needs (app_settings.c), and verified through settings_routines.json.
 *
 * ER5 is read-write rather than a plain input: it carries the second
 * argument in and the callee leaves its remainder there. It is callee-saved
 * in the compiler's ABI but not in the module's, so as a plain input GCC
 * would be entitled to keep a live value of its own in it across the call.
 */
static inline u32 nat_a2l(u32 addr, u32 arg6, u32 arg5)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = arg6;
    register u32 r5 __asm__("er5") = arg5;
    /* ER5 carries the second argument IN and is destroyed by the callee, so
     * it has to be read-write: as a plain input GCC is entitled to keep a
     * live value of its own there across the call -- ER5 is callee-saved in
     * the compiler's ABI, but not in the module's. */
    __asm__ volatile("jsr @%2"
                     : "+r"(r6), "+r"(r5), "+r"(a)
                     :
                     : "er1", "er2", "er3", "er4", "cc", "memory");
    return r6;
}

/* A word pushed as a second argument, the first in R6L (H'201386 only). */
static inline void nat_stkw(u32 addr, u16 word, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 w  __asm__("er1") = word;
    __asm__ volatile("mov.w r1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #2,er7"
                     :
                     : "r"(a), "r"(r6), "r"(w)
                     : "er2", "er3", "er4", "er5", "cc", "memory");
}

/* A longword pushed as a second argument, the first in ER6 (H'201A6A's calls
 * into sub_21CC1C / sub_21CBD8). */
static inline void nat_stkl(u32 addr, u32 lword, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 l  __asm__("er1") = lword;
    __asm__ volatile("mov.l er1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #4,er7"
                     :
                     : "r"(a), "r"(r6), "r"(l)
                     : "er2", "er3", "er4", "er5", "cc", "memory");
}

/* A word pushed as a second argument, the first in ER6, and a byte result
 * from R6L -- H'20EF18, the placement calculation. */
static inline u8 nat_stkw_r(u32 addr, u16 word, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 w  __asm__("er1") = word;

    __asm__ volatile("mov.w r1,@-er7\n\t"
                     "jsr @%1\n\t"
                     "adds #2,er7"
                     : "+r"(r6), "+r"(a), "+r"(w)
                     :
                     : "er2", "er3", "er4", "er5", "cc", "memory");
    return (u8)r6;
}

/* A longword pushed as a second argument, the first in ER6, and a byte
 * result from R6L -- H'20E4BA, the card block-table read. */
static inline u8 nat_stkl_r(u32 addr, u32 lword, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 l  __asm__("er1") = lword;

    __asm__ volatile("mov.l er1,@-er7\n\t"
                     "jsr @%1\n\t"
                     "adds #4,er7"
                     : "+r"(r6), "+r"(a), "+r"(l)
                     :
                     : "er2", "er3", "er4", "er5", "cc", "memory");
    return (u8)r6;
}

/* Three words pushed and the first argument in ER6 (H'219540 only).
 * `first` is pushed last and so is the one the callee reads lowest. */
static inline void nat_stkw3(u32 addr, u16 first, u16 second, u16 third,
                             u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 w1 __asm__("er1") = first;
    register u32 w2 __asm__("er2") = second;
    register u32 w3 __asm__("er3") = third;

    __asm__ volatile("mov.w r3,@-er7\n\t"
                     "mov.w r2,@-er7\n\t"
                     "mov.w r1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #2,er7\n\t"
                     "adds #4,er7"
                     : "+r"(a), "+r"(r6), "+r"(w1), "+r"(w2), "+r"(w3)
                     :
                     : "er4", "er5", "cc", "memory");
}

/* Two stacked longwords, ER6, and a WORD result -- H'21CF70, the design
 * record reader, is handed three pointers that way and answers with how
 * much is left. */
static inline u16 nat_stkll_rw(u32 addr, u32 first, u32 second, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 l1 __asm__("er1") = first;
    register u32 l2 __asm__("er2") = second;

    __asm__ volatile("mov.l er2,@-er7\n\t"
                     "mov.l er1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #4,er7\n\t"
                     "adds #4,er7"
                     : "+r"(a), "+r"(r6), "+r"(l1), "+r"(l2)
                     :
                     : "er3", "er4", "er5", "cc", "memory");
    return (u16)r6;
}

/* H'2010AC, the double-precision comparison, ANSWERS ONLY IN THE CCR: it
 * subtracts the two doubles to set N, Z and C and hands the flags back with
 * LDC. app_double.c does not rebuild it for exactly that reason -- a C
 * function's epilogue overwrites the CCR -- so callers reach the original,
 * and a caller written in C has to capture the branch inside the same asm
 * block that makes the call.
 *
 * Both take the two doubles BY ADDRESS: ER6 the left, ER5 the right.
 * nat_dcmp_ge answers the BGE the original takes, nat_dcmp_le the BLE.
 */
static inline int nat_dcmp_gt(u32 left, u32 right)
{
    register u32 a  __asm__("er0") = 0x002010ACUL;
    register u32 r6 __asm__("er6") = left;
    register u32 r5 __asm__("er5") = right;

    __asm__ volatile("jsr @%1\n\t"
                     "bgt 1f\n\t"
                     "sub.l %0,%0\n\t"
                     "bra 2f\n"
                     "1:\tsub.l %0,%0\n\t"
                     "adds #1,%0\n"
                     "2:"
                     : "+r"(r6), "+r"(a), "+r"(r5)
                     :
                     : "er1", "er2", "er3", "er4", "cc", "memory");
    return (int)r6;
}

static inline int nat_dcmp_ge(u32 left, u32 right)
{
    register u32 a  __asm__("er0") = 0x002010ACUL;
    register u32 r6 __asm__("er6") = left;
    register u32 r5 __asm__("er5") = right;

    /* ER6 carries the left operand IN and the answer OUT: there is no
     * register left over for a separate output once ER0, ER5 and ER6 are
     * spoken for and ER1..ER4 are clobbered. */
    __asm__ volatile("jsr @%1\n\t"
                     "bge 1f\n\t"
                     "sub.l %0,%0\n\t"
                     "bra 2f\n"
                     "1:\tsub.l %0,%0\n\t"
                     "adds #1,%0\n"
                     "2:"
                     : "+r"(r6), "+r"(a), "+r"(r5)
                     :
                     : "er1", "er2", "er3", "er4", "cc", "memory");
    return (int)r6;
}

static inline int nat_dcmp_eq(u32 left, u32 right)
{
    register u32 a  __asm__("er0") = 0x002010ACUL;
    register u32 r6 __asm__("er6") = left;
    register u32 r5 __asm__("er5") = right;

    __asm__ volatile("jsr @%1\n\t"
                     "beq 1f\n\t"
                     "sub.l %0,%0\n\t"
                     "bra 2f\n"
                     "1:\tsub.l %0,%0\n\t"
                     "adds #1,%0\n"
                     "2:"
                     : "+r"(r6), "+r"(a), "+r"(r5)
                     :
                     : "er1", "er2", "er3", "er4", "cc", "memory");
    return (int)r6;
}

static inline int nat_dcmp_lt(u32 left, u32 right)
{
    register u32 a  __asm__("er0") = 0x002010ACUL;
    register u32 r6 __asm__("er6") = left;
    register u32 r5 __asm__("er5") = right;

    __asm__ volatile("jsr @%1\n\t"
                     "blt 1f\n\t"
                     "sub.l %0,%0\n\t"
                     "bra 2f\n"
                     "1:\tsub.l %0,%0\n\t"
                     "adds #1,%0\n"
                     "2:"
                     : "+r"(r6), "+r"(a), "+r"(r5)
                     :
                     : "er1", "er2", "er3", "er4", "cc", "memory");
    return (int)r6;
}

static inline int nat_dcmp_le(u32 left, u32 right)
{
    register u32 a  __asm__("er0") = 0x002010ACUL;
    register u32 r6 __asm__("er6") = left;
    register u32 r5 __asm__("er5") = right;

    /* ER6 carries the left operand IN and the answer OUT: there is no
     * register left over for a separate output once ER0, ER5 and ER6 are
     * spoken for and ER1..ER4 are clobbered. */
    __asm__ volatile("jsr @%1\n\t"
                     "ble 1f\n\t"
                     "sub.l %0,%0\n\t"
                     "bra 2f\n"
                     "1:\tsub.l %0,%0\n\t"
                     "adds #1,%0\n"
                     "2:"
                     : "+r"(r6), "+r"(a), "+r"(r5)
                     :
                     : "er1", "er2", "er3", "er4", "cc", "memory");
    return (int)r6;
}

/* (The four-stacked-longwords thunk H'21E7EA once needed is gone: that
 * routine is now `group_commit` in app_group.c and calls curve_fit and its
 * two emit leaves as ordinary functions, so no thunk stands between them.) */

/* FOUR stacked longwords then a WORD, and ER6 -- H'22180A's shape. The
 * word is pushed FIRST, so it sits furthest from the return address; the
 * four longwords follow it downwards and `args[0]` is the one nearest the
 * return address. Eighteen bytes of arguments in all.
 */
static inline __attribute__((always_inline)) void
nat_stk4lw(u32 addr, const u32 *args, u16 word, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register const u32 *p __asm__("er1") = args;
    register u32 w  __asm__("er3") = (u32)word;

    __asm__ volatile("mov.w r3,@-er7\n\t"
                     "mov.l @(12:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(8:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(4:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @er1,er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "jsr @%0\n\t"
                     "add.l #18,er7"
                     : "+r"(a), "+r"(r6), "+r"(p), "+r"(w)
                     :
                     : "er2", "er4", "er5", "cc", "memory");
}

/* (The WORD-then-five-longwords thunk that H'22C32C's shape once needed is
 * gone: that routine is now `narrow_fit` in app_curl.c and plan_sweep calls
 * it as an ordinary C function, so no thunk stands between them.) */

/* A WORD then SIX stacked longwords, and ER6 -- H'2277C8's shape. The
 * word is pushed last, so it is nearest the return address; `args[0]` is
 * the first longword above it. Twenty-six bytes in all. ER2 carries each
 * longword across and IS DECLARED CLOBBERED: the first thunks of this kind
 * did not declare it, and GCC kept a live address there across the call.
 */
static inline __attribute__((always_inline)) void
nat_stkw6l(u32 addr, u16 word, const u32 *args, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register const u32 *p __asm__("er1") = args;
    register u32 w  __asm__("er3") = (u32)word;

    __asm__ volatile("mov.l @(20:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(16:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(12:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(8:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(4:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @er1,er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.w r3,@-er7\n\t"
                     "jsr @%0\n\t"
                     "add.l #26,er7"
                     : "+r"(a), "+r"(r6), "+r"(p), "+r"(w)
                     :
                     : "er2", "er4", "er5", "cc", "memory");
}

/* SIX stacked longwords and ER6 -- H'220B20's shape, and the only call in
 * the tree that needs more arguments than there are registers to hold them.
 * They are handed over as an ARRAY rather than as six parameters for that
 * reason: `args[0]` is the one nearest the return address, so it is pushed
 * last, and the rest follow it upwards.
 *
 * NOTHING CALLS THIS ANY MORE: H'220B20 is `offset_from_step` in
 * app_geom.c, so its call sites are ordinary C. It is kept because it is
 * the tree's only worked example of that shape, and the next routine that
 * runs out of registers will want it.
 */
static inline __attribute__((always_inline)) void
nat_stk6l(u32 addr, const u32 *args, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register const u32 *p __asm__("er1") = args;

    __asm__ volatile("mov.l @(20:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(16:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(12:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(8:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @(4:16,er1),er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l @er1,er2\n\t"
                     "mov.l er2,@-er7\n\t"
                     "jsr @%0\n\t"
                     "add.l #24,er7"
                     : "+r"(a), "+r"(r6), "+r"(p)
                     :
                     : "er2", "er3", "er4", "er5", "cc", "memory");
}

/* A stacked WORD and a stacked longword above it, with ER6 -- H'2237BC's
 * shape. The word is nearest the return address. */
static inline void nat_stkwl(u32 addr, u16 word, u32 lword, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 w1 __asm__("er1") = word;
    register u32 l2 __asm__("er2") = lword;

    __asm__ volatile("mov.l er2,@-er7\n\t"
                     "mov.w r1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #2,er7\n\t"
                     "adds #4,er7"
                     : "+r"(a), "+r"(r6), "+r"(w1), "+r"(l2)
                     :
                     : "er3", "er4", "er5", "cc", "memory");
}

/* Three stacked longwords and ER6 -- H'228CEC, the step-count solver the
 * move planner calls, reads a pair of deltas and two out-parameters that
 * way. `first` is the one nearest the return address, so it is pushed last.
 */
static inline void nat_stklll(u32 addr, u32 first, u32 second, u32 third,
                              u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 l1 __asm__("er1") = first;
    register u32 l2 __asm__("er2") = second;
    register u32 l3 __asm__("er3") = third;

    __asm__ volatile("mov.l er3,@-er7\n\t"
                     "mov.l er2,@-er7\n\t"
                     "mov.l er1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "add.l #12,er7"
                     : "+r"(a), "+r"(r6), "+r"(l1), "+r"(l2), "+r"(l3)
                     :
                     : "er4", "er5", "cc", "memory");
}

/* Two stacked words and ER6 -- H'228A9C, the one step the move planner
 * hands to the motion side. `first` is pushed last. */
static inline void nat_stkww(u32 addr, u16 first, u16 second, u32 r6arg)
{
    register u32 a  __asm__("er0") = addr;
    register u32 r6 __asm__("er6") = r6arg;
    register u32 w1 __asm__("er1") = first;
    register u32 w2 __asm__("er2") = second;

    __asm__ volatile("mov.w r2,@-er7\n\t"
                     "mov.w r1,@-er7\n\t"
                     "jsr @%0\n\t"
                     "adds #4,er7"
                     : "+r"(a), "+r"(r6), "+r"(w1), "+r"(w2)
                     :
                     : "er3", "er4", "er5", "cc", "memory");
}

/* H'020422 selects one H'12-byte item record; this is its base offset, the
 * MULXU.B #H'12 / EXTS.L pair the original uses before every such lookup. */
static inline u32 item_base(void)
{
    return (u32)(u16)(0x12 * (unsigned)REG8(0x020422UL));
}


/* ---- H'22180A's six native callees ------------------------------------
 * Each takes its arguments the module's way -- ER6 plus a run of stacked
 * longwords and words -- in the exact order H'22180A pushes them, which is
 * recorded next to each thunk. `a[]` holds the stacked arguments with a[0]
 * NEAREST the return address (pushed last); words are the low half of their
 * slot. These marshal only; the callees stay at their own addresses.
 */
static inline __attribute__((always_inline)) void
fit_226C12(u32 r6, const u32 *a)   /* a: w1a,&84,&AC,(w)i,&5C,&3C,&36,flag */
{
    register u32 ad __asm__("er0") = 0x00226C12UL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(28:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* flag  */
        "mov.l @(24:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &36   */
        "mov.l @(20:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &3C   */
        "mov.l @(16:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &5C   */
        "mov.w @(14:16,er1),r2\n\t"  "mov.w r2,@-er7\n\t"    /* word i*/
        "mov.l @(8:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &AC   */
        "mov.l @(4:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &84   */
        "mov.l @er1,er2\n\t"         "mov.l er2,@-er7\n\t"   /* w1a   */
        "jsr @%0\n\t" "add.l #30,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

static inline __attribute__((always_inline)) void
fit_22703E(u32 r6, const u32 *a)  /* a: &4A,(w)i,(w)E1,&84,&AC,&22,&1A,&0A,&12 */
{
    register u32 ad __asm__("er0") = 0x0022703EUL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(32:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &12 */
        "mov.l @(28:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &0A */
        "mov.l @(24:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &1A */
        "mov.l @(20:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &22 */
        "mov.l @(16:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &AC */
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &84 */
        "mov.w @(10:16,er1),r2\n\t"  "mov.w r2,@-er7\n\t"    /* E1  */
        "mov.w @(6:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* i   */
        "mov.l @er1,er2\n\t"         "mov.l er2,@-er7\n\t"   /* &4A */
        "jsr @%0\n\t" "add.l #32,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

static inline __attribute__((always_inline)) void
fit_22EA74(u32 r6, const u32 *a)  /* a: 4Aval,64val,68val,&84,&AC,(w)i,&0A,&12 */
{
    register u32 ad __asm__("er0") = 0x0022EA74UL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(28:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &12 */
        "mov.l @(24:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &0A */
        "mov.w @(22:16,er1),r2\n\t"  "mov.w r2,@-er7\n\t"    /* i   */
        "mov.l @(16:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &AC */
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &84 */
        "mov.l @(8:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* 68v */
        "mov.l @(4:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* 64v */
        "mov.l @er1,er2\n\t"         "mov.l er2,@-er7\n\t"   /* 4Av */
        "jsr @%0\n\t" "add.l #30,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

static inline __attribute__((always_inline)) void
fit_228248(u32 r6, const u32 *a)  /* a: &36,&56,&84,&AC,&4E,&4A,&2A,&64 */
{
    register u32 ad __asm__("er0") = 0x00228248UL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(28:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &64 */
        "mov.l @(24:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &2A */
        "mov.l @(20:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &4A */
        "mov.l @(16:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &4E */
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &AC */
        "mov.l @(8:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &84 */
        "mov.l @(4:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &56 */
        "mov.l @er1,er2\n\t"         "mov.l er2,@-er7\n\t"   /* &36 */
        "jsr @%0\n\t" "add.l #32,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

static inline __attribute__((always_inline)) void
fit_22A3E6(const u32 *a)          /* a: &7Ci,&A4i,&80i,&A8i ; ER6=0 */
{
    register u32 ad __asm__("er0") = 0x0022A3E6UL;
    register u32 r  __asm__("er6") = 0;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &A8i */
        "mov.l @(8:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &80i */
        "mov.l @(4:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &A4i */
        "mov.l @er1,er2\n\t"         "mov.l er2,@-er7\n\t"   /* &7Ci */
        "jsr @%0\n\t" "add.l #16,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

static inline __attribute__((always_inline)) void
fit_220C3A(u32 r6, const u32 *a)  /* a: &00,&2A,&22,&1A,&02,&84,&AC ; ER6=(w)05ED60 */
{
    register u32 ad __asm__("er0") = 0x00220C3AUL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(24:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &AC */
        "mov.l @(20:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &84 */
        "mov.l @(16:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &02 */
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &1A */
        "mov.l @(8:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &22 */
        "mov.l @(4:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* &2A */
        "mov.l @er1,er2\n\t"         "mov.l er2,@-er7\n\t"   /* &00 */
        "jsr @%0\n\t" "add.l #28,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

/* H'22E4AE -- narrow_fit's tail hand-off. ER6 = *w10 (a word); stacked
 * deepest-first: &f+38 (longword out-buffer), *count (word), E1 (word),
 * UW0C (word) nearest the return address. Ten bytes of arguments.
 * a: (w)UW0C, (w)E1, (w)*count, &f+38  -- the three words in the low half
 * of their slots. */
static inline __attribute__((always_inline)) void
fit_22E4AE(u32 r6, const u32 *a)
{
    register u32 ad __asm__("er0") = 0x0022E4AEUL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* &f+38  */
        "mov.w @(10:16,er1),r2\n\t"  "mov.w r2,@-er7\n\t"    /* *count */
        "mov.w @(6:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* E1     */
        "mov.w @(2:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* UW0C   */
        "jsr @%0\n\t" "add.l #10,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

/* H'227FA2 -- group_commit's per-rail emit. ER6 = word (1); stacked
 * deepest-first: flag (longword), accumulator ptr (longword), block (word),
 * pass (word) nearest the return address. Twelve bytes of arguments.
 * a: (w)pass, (w)block, acc_ptr, flag_ptr  -- the two words in the low half
 * of their slots. */
static inline __attribute__((always_inline)) void
hlp_227FA2(u32 r6, const u32 *a)
{
    register u32 ad __asm__("er0") = 0x00227FA2UL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(12:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* flag  */
        "mov.l @(8:16,er1),er2\n\t"  "mov.l er2,@-er7\n\t"   /* acc   */
        "mov.w @(6:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* block */
        "mov.w @(2:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* pass  */
        "jsr @%0\n\t" "add.l #12,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

/* H'2278B4 -- group_commit's long-run emit. ER6 = word (the run length);
 * stacked deepest-first: flag, ED0C, ED08 (longwords), then f00, f04, f02,
 * f06 (words) with f06 nearest the return address. Twenty bytes.
 * a: (w)f06, (w)f02, (w)f04, (w)f00, ED08_ptr, ED0C_ptr, flag_ptr. */
static inline __attribute__((always_inline)) void
hlp_2278B4(u32 r6, const u32 *a)
{
    register u32 ad __asm__("er0") = 0x002278B4UL;
    register u32 r  __asm__("er6") = r6;
    register const u32 *p __asm__("er1") = a;
    __asm__ volatile(
        "mov.l @(24:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* flag */
        "mov.l @(20:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* ED0C */
        "mov.l @(16:16,er1),er2\n\t" "mov.l er2,@-er7\n\t"   /* ED08 */
        "mov.w @(14:16,er1),r2\n\t"  "mov.w r2,@-er7\n\t"    /* f00  */
        "mov.w @(10:16,er1),r2\n\t"  "mov.w r2,@-er7\n\t"    /* f04  */
        "mov.w @(6:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* f02  */
        "mov.w @(2:16,er1),r2\n\t"   "mov.w r2,@-er7\n\t"    /* f06  */
        "jsr @%0\n\t" "add.l #20,er7"
        : "+r"(ad), "+r"(r), "+r"(p) : : "er2","er3","er4","er5","cc","memory");
}

#endif /* APP_NATIVE_H */
