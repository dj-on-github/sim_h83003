/* The double-precision floating-point runtime, rebuilt in C.
 *
 * app_float.c holds the single-precision leaves. This is the 64-bit library
 * that sits above them, and the module needs it for the coordinate maths at
 * H'2072DE -- design scaling and rotation are done in doubles.
 *
 * THE CALLING CONVENTION, WHICH IS NOT GCC'S
 * A double never lives in registers. It is eight bytes in memory, big-endian,
 * an ordinary IEEE-754 binary64, and an operation is handed two ADDRESSES --
 * ER6 and ER5 -- and writes its answer OVER THE FIRST OPERAND:
 *
 *     JSR @H'2009CC   with ER6 = &a, ER5 = &b        a = a * b
 *
 * Being memory-in and memory-out is what lets tool/compare_routines.dart
 * check these at all: the whole result is a change to seeded memory.
 *
 * THE RESULT ADDRESS COMES BACK IN ER6, AND IT IS NOT ALWAYS &a. Multiply
 * and divide always answer over a. Add and subtract do not: H'200BB8
 * compares the two magnitudes and makes ER6 the LARGER operand before it
 * unpacks, so `a + b` with |b| > |a| is written over b and leaves a alone.
 * Adding to a zero gives back the other operand's address untouched. Every
 * one of them therefore returns the address it wrote, and the rebuilds
 * return a pointer so the harness can compare that too.
 *
 * THE ENTRY POINTS
 *     H'2009CC  d_mul   a = a * b
 *     H'200CF6  d_div   a = a / b
 *     H'200BB0  d_add   a = a + b
 *     H'200BA8  d_sub   a = a - b, BY FLIPPING b's SIGN BIT IN MEMORY
 *     H'200B30  d_add_copy / H'200AF6 d_sub_copy -- stack-copy wrappers
 *     H'200ECE  d_from_float, H'200F26 d_to_float
 *     H'200FD4  d_from_long,  H'200FE4 d_from_ulong, H'201036 d_to_long
 *     H'2010AC  compare -- NOT rebuilt, see below
 *
 * d_sub really does write to its second operand: H'200BAC is
 * `BNOT #7,@ER5`, and nothing puts the bit back. Callers that must not have
 * b damaged go through H'200AF6, which copies both operands onto the stack
 * first -- and in this firmware every one of them does. A scan of the whole
 * of H'200000-H'22FFFF for JSR and BSR finds exactly one call of H'200BB0
 * and one of H'200BA8, and both are the ones inside the wrappers; the
 * application reaches addition and subtraction only through H'200B30 (22
 * sites) and H'200AF6 (8 sites). So the sign flip never actually escapes.
 * It is still reproduced, because the routine is what is being rebuilt.
 *
 * Call counts for the rest, from the same scan: H'2009CC 46, H'200CF6 14,
 * H'200ECE 99, H'200F26 43, H'201036 3, H'200FD4 1, and H'200FE4 -- the
 * unsigned long conversion -- none at all.
 *
 * WHY THE OPERATIONS DO NOT SHARE A PROLOGUE HERE
 * The original shares one, H'200E5E, but it is not a subroutine. It unpacks
 * both operands and then tail-jumps back through a return address it digs
 * out of the stack at @(H'001C,ER7), deliberately leaving seven registers
 * pushed for whichever epilogue the operation eventually reaches. Nothing
 * can call it and the harness cannot compare it alone. It is `unpack` below,
 * folded into each operation, which is the only shape C allows.
 *
 * The three epilogues are shared the same way:
 *
 *     H'200DE8  normal    pack sign, exponent and mantissa, clear Z
 *     H'200DAA  overflow  write H'7FFFFFFF FFFFFFFF, clear Z
 *     H'200E46  zero      write H'00000000 00000000, SET Z
 *
 * ONE PART OF THE CONTRACT IS NOT REPRODUCIBLE. Each of them also answers in
 * the Z flag -- set when the result went to zero, clear otherwise -- and a C
 * function cannot leave a flag behind, because its own epilogue overwrites
 * the CCR. The memory result is identical and that is what the cases compare.
 * H'2010AC is worse: the flags are its ONLY answer -- it subtracts the two
 * doubles purely to set N, Z and C, and hands the CCR back with LDC -- so it
 * is not rebuilt at all and callers still reach it at its own address. Its
 * single-precision twin H'2009AE, immediately below this library and called
 * from 235 places, is the same shape and is left alone for the same reason;
 * it takes its two floats in the registers rather than by address, so it
 * belongs with app_float.c rather than here.
 *
 * THE SATURATION IS THE ORIGINAL'S, ODD AS IT LOOKS. On overflow it writes
 * H'7FFFFFFF FFFFFFFF: not an infinity, and not signed -- a negative product
 * that overflows comes back positive, because H'200DAA never consults E4.
 * Reproduced, because it is what the module does.
 *
 * THERE ARE NO NaNs AND NO INFINITIES anywhere in this library, and no
 * denormals either: the implicit bit is put back unconditionally, so a
 * biased exponent of zero is read as 2^-1023 with a leading one rather than
 * as a subnormal. Only the all-zero top word is special, and it is tested as
 * a WORD -- H'2009CE is `MOV.W @ER6,R0` -- so a value whose sign, exponent
 * and top mantissa nibble are all zero counts as zero even when its low
 * longword is not.
 */

#include "app_native.h"

typedef unsigned long long u64;
typedef long long          s64;

#define ONE_POINT_O  0x0010000000000000ULL   /* the mantissa of 1.0 */

/* ---- the pieces the three operations share ----------------------------- */

/* H'200E5E, the unpack. The mantissa comes back with the implicit bit
 * restored at position 52, which is where `OR.W #H'0010,E0` puts it. */
static u64 unpack_mant(const u32 *p)
{
    return ((u64)((p[0] & 0x000FFFFFUL) | 0x00100000UL) << 32) | p[1];
}

static u16 unpack_exp(const u32 *p)
{
    return (u16)((p[0] >> 20) & 0x07FFU);
}

/* The sign as the original carries it: bit 15 of E4, and nothing else in
 * that word is ever looked at. */
static u16 unpack_sign(const u32 *p)
{
    return (u16)((p[0] >> 16) & 0x8000UL);
}

/* H'200DE8. R4 is shifted left five and then right one with the sign
 * rotated in from the top of E4, which both places the exponent at bit 4
 * of the top word and masks it to eleven bits. */
static void pack(u32 *dst, u16 sign, u16 exp, u64 mant)
{
    const u16 top = (u16)(((u16)(exp << 5) >> 1) | sign) | (u16)((mant >> 48) & 0x000FU);

    dst[0] = ((u32)top << 16) | (u32)((mant >> 32) & 0xFFFFUL);
    dst[1] = (u32)(mant & 0xFFFFFFFFUL);
}

static void saturate(u32 *dst)      /* H'200DAA */
{
    dst[0] = 0x7FFFFFFFUL;
    dst[1] = 0xFFFFFFFFUL;
}

static void to_zero(u32 *dst)       /* H'200E46, and H'200E28 which falls in */
{
    dst[0] = 0;
    dst[1] = 0;
}

static int is_zero(const u32 *p)    /* the word test, see the header */
{
    return (u16)(p[0] >> 16) == 0;
}

/* H'200D8C, round half to even, then pack. `r6` is the bits below the
 * mantissa: bit 15 is the guard, the other fifteen are the sticky, which is
 * exactly what `SHLL.W R6` leaves in C and Z.
 *
 * Rounding up can carry into bit 53. The original does NOT shift the
 * mantissa back down when that happens -- it only steps the exponent, and
 * lets H'200DE8's `AND.W #H'000F,E0` drop the bit that moved out. 2^53 with
 * exponent e and 2^52 with exponent e+1 are the same number, so the packed
 * bytes agree either way. */
static void round_pack_at(u32 *dst, u16 sign, u16 exp, u64 mant, u16 r6,
                          int guard)
{
    if (guard) {
        if (r6 != 0 || (mant & 1) != 0) {
            mant++;
            if ((u16)(mant >> 48) >= 0x0020U) {
                exp++;
                if (exp >= 0x0800U) {
                    saturate(dst);
                    return;
                }
            }
        }
    }
    pack(dst, sign, exp, mant);
}

/* The ordinary entrance, H'200D8C: `SHLL.W R6` puts the guard bit in C and
 * leaves Z saying whether the fifteen sticky bits below it are all clear.
 * Divide comes in one instruction later instead, at H'200D90, having
 * already decided its guard bit and folded its own sticky word. */
static void round_pack(u32 *dst, u16 sign, u16 exp, u64 mant, u16 r6)
{
    round_pack_at(dst, sign, exp, mant, (u16)(r6 << 1), (r6 & 0x8000U) != 0);
}

/* The full 128-bit product of two 64-bit values, out of four 32x32 pieces.
 * The original spends sixteen MULXU.W on the same thing a word at a time. */
static void mul64(u64 a, u64 b, u64 *hi, u64 *lo)
{
    const u64 al = a & 0xFFFFFFFFUL, ah = a >> 32;
    const u64 bl = b & 0xFFFFFFFFUL, bh = b >> 32;
    const u64 ll = al * bl;
    const u64 lh = al * bh;
    const u64 hl = ah * bl;
    const u64 mid = (ll >> 32) + (lh & 0xFFFFFFFFUL) + (hl & 0xFFFFFFFFUL);

    *lo = (ll & 0xFFFFFFFFUL) | (mid << 32);
    *hi = (ah * bh) + (lh >> 32) + (hl >> 32) + (mid >> 32);
}

/* ---- H'2009CC: a = a * b ------------------------------------------------
 *
 * The exponents add and one bias comes off, and the original splits that in
 * two so it can tell overflow from underflow before doing any work:
 *
 *     exp_b >= H'3FF   the sum can only be too big -- test against H'800
 *     exp_b <  H'3FF   the sum can only be too small -- test the carry out
 *
 * Then the sixteen partial products. Both mantissas are in [2^52, 2^53), so
 * the product is in [2^104, 2^106) and the answer is either bit 104 or bit
 * 105 aligned -- one conditional shift, which is the `CMP.W #H'0020,E0`.
 *
 * The original never keeps the bottom 48 bits of the product. It ORs the
 * three low words together into E6 as it goes and folds that into the
 * guard-and-sticky word at the end, so all fifteen sticky bits below the
 * guard say only "something was lost". Reproduced word for word, because
 * `SHLL.W R6` reads Z from all of them at once.
 */
u32 *d_mul(u32 *a, const u32 *b)
{
    u16 exp_a, exp_b, exp, sign, sticky, r6;
    u64 ma, mb, hi, lo, q, mant;
    int s;

    if (is_zero(a) || is_zero(b)) {             /* H'2009CE, H'2009D2 */
        to_zero(a);
        return a;
    }

    exp_a = unpack_exp(a);
    exp_b = unpack_exp(b);
    sign  = (u16)(unpack_sign(a) ^ unpack_sign(b));
    ma    = unpack_mant(a);
    mb    = unpack_mant(b);

    if (exp_b >= 0x03FFU) {                     /* H'2009DC, no borrow */
        exp = (u16)(exp_a + exp_b - 0x03FFU);
        if (exp >= 0x0800U) {
            saturate(a);
            return a;
        }
    } else {                                    /* H'2009F2, carry decides */
        if ((long)exp_a + (long)exp_b < 0x03FFL) {
            to_zero(a);
            return a;
        }
        exp = (u16)(exp_a + exp_b - 0x03FFU);
    }

    /* H'2009F6 and H'200A0A. Either operand being exactly 1.0 hands the
     * other one straight to the packer -- exact, so no rounding to do. */
    if (ma == ONE_POINT_O) {
        pack(a, sign, exp, mb);
        return a;
    }
    if (mb == ONE_POINT_O) {
        pack(a, sign, exp, ma);
        return a;
    }

    mul64(ma, mb, &hi, &lo);

    /* What ER0:ER1 holds when the multiply block finishes: product bits
     * 48 and up. E6 is the OR of the three words below it. */
    q      = (hi << 16) | (lo >> 48);
    sticky = (u16)lo | (u16)(lo >> 16) | (u16)(lo >> 32);

    s = 4;                                      /* H'200ABC, four shifts */
    if ((q >> 52) >= 0x0020U) {                 /* H'200AD4, bit 105 set */
        exp++;
        if ((exp & 0x0800U) != 0) {             /* H'200ADC, BTST #3,R4H */
            saturate(a);
            return a;
        }
        s = 5;
    }
    mant = q >> s;
    r6   = (u16)((q & (((u64)1 << s) - 1)) << (16 - s));
    r6  |= (u16)(sticky >> 1) | (u16)(sticky & 1);   /* H'200AE6 */

    round_pack(a, sign, exp, mant, r6);
    return a;
}

/* ---- H'200CF6: a = a / b ------------------------------------------------
 *
 * Restoring division, one bit at a time, fifty-two times round H'200D4A.
 * The quotient bits are shifted in INVERTED -- a successful subtraction
 * leaves C clear and a failed one is forced to set it with `ORC #H'01,CCR`
 * -- and the two NOTs at H'200D6A put them right at the end.
 *
 * The quotient accumulates in ER0:ER1, which still holds the numerator's
 * mantissa when the loop starts, so fifty-two left shifts leave the
 * numerator's bottom twelve bits sitting above the quotient. H'200D7E masks
 * that down with `AND.W #H'001F,E0`, which clears bits 53 and up but KEEPS
 * BIT 52 -- and bit 52 there is the complement of the numerator mantissa's
 * bit 0, not the leading one the quotient is entitled to.
 *
 * It never matters, and the reason is worth writing down rather than
 * trusting. The packer's own `AND.W #H'000F,E0` throws bit 52 away, so the
 * only route by which it could reach the answer is rounding carrying out of
 * bit 51 and stopping on it instead of reaching the exponent. That needs all
 * fifty-two fraction bits set and a round up, which means a quotient of at
 * least 2 - 2^-52; with both mantissas in [2^52, 2^53) that forces the
 * divisor's mantissa to be exactly 2^52, and H'200D16 has already taken that
 * away as the divide-by-one shortcut. A search over the whole neighbourhood
 * of that boundary, and 300,000 random pairs besides, finds no case where
 * the junk bit changes the result. It is reproduced anyway, because it costs
 * one line and the argument above is the only thing standing behind it.
 *
 * Divide by zero saturates rather than trapping -- H'200CFA jumps into the
 * overflow epilogue past its register pops, because nothing is pushed yet --
 * and zero divided by anything, zero included, is zero only if the divisor
 * is tested second, which it is not. So 0/0 saturates.
 *
 * Underflow is `<= 0` here (H'200D0C BMI, H'200D0E BEQ) where multiply's is
 * `< 0`. The two are not the same routine and do not agree.
 */
u32 *d_div(u32 *a, const u32 *b)
{
    u16 exp, sign, r6;
    u64 ma, mb, q;
    s64 rem;
    int i;

    if (is_zero(b)) {                           /* H'200CF8, tested FIRST */
        saturate(a);
        return a;
    }
    if (is_zero(a)) {                           /* H'200CFC */
        to_zero(a);
        return a;
    }

    sign = (u16)(unpack_sign(a) ^ unpack_sign(b));
    ma   = unpack_mant(a);
    mb   = unpack_mant(b);
    exp  = (u16)(unpack_exp(a) - unpack_exp(b) + 0x03FFU);

    if ((s16)exp <= 0) {                        /* H'200D0C, H'200D0E */
        to_zero(a);
        return a;
    }
    if (exp >= 0x0800U) {                       /* H'200D10 */
        saturate(a);
        return a;
    }
    if (mb == ONE_POINT_O) {                    /* H'200D16 */
        pack(a, sign, exp, ma);
        return a;
    }

    /* H'200D26. One trial subtraction settles the leading bit, which is
     * never stored: the quotient is in [1,2) after it, or the exponent
     * comes down by one and it is in [1,2) after that. */
    rem = (s64)(ma - mb);
    if (rem < 0) {
        exp--;
        if (exp == 0) {                         /* H'200D32 */
            to_zero(a);
            return a;
        }
        rem = rem * 2 + (s64)mb;
    }
    rem <<= 1;                                  /* H'200D40 */

    q = 0;
    for (i = 0; i < 0x34; i++) {                /* H'200D48, fifty-two */
        rem -= (s64)mb;
        if (rem < 0) {
            rem += (s64)mb;
            q <<= 1;
        } else {
            q = (q << 1) | 1;
        }
        rem <<= 1;
    }

    /* H'200D72. One more trial subtraction, purely to find the guard bit. */
    rem -= (s64)mb;
    if (rem < 0) {                              /* H'200D7A, guard clear */
        pack(a, sign, exp, q);
        return a;
    }

    /* H'200D7E. Bit 52 as the original leaves it -- see the note above. */
    q |= (u64)((~ma) & 1) << 52;
    {
        const u32 folded = (u32)rem | (u32)((u64)rem >> 32);   /* OR.L ER5,ER6 */
        r6 = (u16)(folded | (folded >> 16));                   /* OR.W E6,R6  */
    }
    round_pack_at(a, sign, exp, q, r6, 1);      /* enters at H'200D90 */
    return a;
}

/* ---- H'200BB0: a = a + b, and H'200BA8: a = a - b -----------------------
 *
 * These two are one routine with two doors. H'200BA8 flips the sign bit of
 * the second operand IN MEMORY and falls straight through into the adder,
 * and nothing ever puts the bit back -- a caller's b really is left negated.
 * H'200AF6 exists precisely so that a caller who cannot have that happen can
 * ask for a subtraction of stack copies instead.
 *
 * The adder makes ER6 the larger magnitude before unpacking, so it writes
 * its answer over whichever operand that turns out to be. The sign it packs
 * is bit 14 of E4 rather than bit 15 -- the exclusive-or the unpack left at
 * the top is the "the signs differ, so subtract" flag, and `SHLL.W E4`
 * consumes it and promotes the larger operand's own sign into its place.
 *
 * Aligning the smaller mantissa is a four-stage barrel shift, by 32, 16 and
 * 8 and then one bit at a time, and each stage folds what it drops into a
 * sixteen-bit word below the mantissa. That word is the guard and sticky
 * the rounder reads, so the stages are reproduced exactly as written rather
 * than as a shift with a sticky flag: the top of it is real quotient bits,
 * not just an indication that something was lost.
 */
u32 *d_add(u32 *a, u32 *b)
{
    u32 *big, *small;
    u16 exp, sign, d, s, r6;
    u64 ma, mb, mant;
    int differ;

    if (is_zero(a)) return b;                   /* H'200BB2 -> H'200BA2 */
    if (is_zero(b)) return a;                   /* H'200BB6 -> H'200BA4 */

    /* H'200BC8. The two magnitudes as 63-bit integers, sign bits cleared.
     * A borrow out means |a| < |b|, and the pointers change places. */
    {
        const u64 mag_a = ((u64)(a[0] & 0x7FFFFFFFUL) << 32) | a[1];
        const u64 mag_b = ((u64)(b[0] & 0x7FFFFFFFUL) << 32) | b[1];

        if (mag_a < mag_b) { big = b; small = a; }
        else               { big = a; small = b; }
    }

    ma     = unpack_mant(big);
    mb     = unpack_mant(small);
    exp    = unpack_exp(big);
    sign   = unpack_sign(big);                  /* bit 14 of E4, promoted */
    differ = unpack_sign(big) != unpack_sign(small);

    s = 0;                                      /* E6, the bits below */
    d = (u16)(exp - unpack_exp(small));         /* H'200BF6 */

    if (d != 0) {
        if (d >= 0x0036U) {                     /* H'200C00 -> H'200B9C */
            pack(big, sign, exp, ma);
            return big;
        }
        if (d & 0x20) {                         /* H'200C02, by 32 */
            const u32 lo = (u32)mb;

            if (lo != 0) {
                s = (u16)(lo >> 16);
                if ((u16)lo != 0) s |= 1;
            }
            mb >>= 32;
        }
        if (d & 0x10) {                         /* H'200C18, by 16 */
            if (s != 0) s = 1;
            s = (u16)(s | (u16)mb);
            mb >>= 16;
        }
        if (d & 0x08) {                         /* H'200C2E, by 8 */
            const u16 keep = (u16)((s >> 8) | (((s & 0xFF) != 0) ? 1U : 0U));

            s = (u16)(((u16)(mb & 0xFF) << 8) | keep);
            mb >>= 8;
        }
        {
            u16 n = (u16)(d & 0x07);            /* H'200C58, one at a time */

            while (n-- != 0) {
                const u16 out = (u16)(s & 1);

                s = (u16)((s >> 1) | ((u16)(mb & 1) << 15));
                mb >>= 1;
                if (out) s |= 1;
            }
        }
    }

    if (differ) {                               /* H'200C72, the subtract */
        const int borrow = (s != 0);

        r6   = (u16)(0 - s);
        mant = ma - mb - (u64)borrow;

        if (mant == 0) {                        /* H'200C92 */
            to_zero(big);
            return big;
        }
        while ((u16)(mant >> 48) < 0x0010U) {   /* H'200C9A, normalise */
            exp--;
            if (exp == 0) {                     /* H'200CAA */
                to_zero(big);
                return big;
            }
            mant = (mant << 1) | (u64)(r6 >> 15);
            r6   = (u16)(r6 << 1);
        }
    } else {                                    /* H'200CB4, the add */
        r6   = s;
        mant = ma + mb;

        while ((u16)(mant >> 48) >= 0x0020U) {  /* H'200CC2 */
            const u16 lost = (u16)(r6 & 1);

            r6   = (u16)((r6 >> 1) | ((u16)(mant & 1) << 15));
            mant >>= 1;
            if (lost) r6 |= 1;
            exp++;
            if (exp >= 0x0800U) {               /* H'200CD4 */
                saturate(big);
                return big;
            }
        }
    }

    round_pack(big, sign, exp, mant, r6);
    return big;
}

/* H'200BA8. The sign flip really does reach memory; only a zero b escapes
 * it, because H'200BAA leaves before the BNOT. */
u32 *d_sub(u32 *a, u32 *b)
{
    if (is_zero(b))
        return a;
    b[0] ^= 0x80000000UL;
    return d_add(a, b);
}

/* H'200B30 and H'200AF6. Both copy the two operands onto the stack, run the
 * shared code over the copies so the caller's b survives, and then move the
 * eight result bytes into a whatever address the operation chose. Note the
 * order: H'200B30 pushes b last, so the adder sees b first and computes
 * b + a, which is the same sum. */
u32 *d_add_copy(u32 *a, const u32 *b)
{
    u32 ac[2], bc[2], *r;

    ac[0] = a[0]; ac[1] = a[1];
    bc[0] = b[0]; bc[1] = b[1];
    r = d_add(bc, ac);
    a[0] = r[0]; a[1] = r[1];
    return a;
}

u32 *d_sub_copy(u32 *a, const u32 *b)
{
    u32 ac[2], bc[2], *r;

    ac[0] = a[0]; ac[1] = a[1];
    bc[0] = b[0]; bc[1] = b[1];
    r = d_sub(ac, bc);
    a[0] = r[0]; a[1] = r[1];
    return a;
}

/* ---- the conversions ----------------------------------------------------
 *
 * These five have nothing to do with the arithmetic above and share none of
 * it -- no unpack, no shared epilogue except the zero writer -- so they are
 * ordinary routines with ordinary returns.
 */

/* H'200ECE. A single-precision float in ER5 becomes a double at ER6.
 *
 * The whole thing is one 64-bit shift: the float sits in the top longword
 * with an empty one below it, and shifting the pair right by three moves the
 * 23 mantissa bits from 0..22 up to 29..51, which is where a double wants
 * them. The exponent is rebiased by adding H'380, which is 1023 - 127.
 *
 * The original shifts ARITHMETICALLY, so a negative float drags ones down
 * into bits 61..63. They never survive: `AND.W #H'000F,E5` clears everything
 * above bit 51 before the sign is put back from R4. A logical shift here is
 * the same thing.
 *
 * Nothing is special-cased but a zero top word, so a float infinity becomes
 * a finite double with exponent H'47F, and a denormal too small to show in
 * its top word becomes a true zero while a larger one becomes 2^-895. */
void d_from_float(u32 *dst, u32 f)
{
    u64 c;
    u16 top;

    if ((u16)(f >> 16) == 0) {                  /* H'200ED0 */
        to_zero(dst);
        return;
    }

    c   = ((u64)f << 32) >> 3;
    top = (u16)((u16)(((f >> 23) & 0xFFUL) + 0x0380U) << 4);
    top = (u16)(top | (u16)((f >> 16) & 0x8000UL));
    top = (u16)(top | (u16)((c >> 48) & 0x000FU));

    dst[0] = ((u32)top << 16) | (u32)((c >> 32) & 0xFFFFUL);
    dst[1] = (u32)c;
}

/* H'200F26. The double at ER6 becomes a float in ER6.
 *
 * Out of range downwards it answers a plain zero -- H'200FBA is
 * `SUB.L ER6,ER6`, so even a negative underflows to +0. Out of range upwards
 * it answers the largest finite float with the double's sign, built by
 * OR-ing H'7FFFFFFF over the top word.
 *
 * The rounding is half-up, not half-to-even. H'200F5C tests the guard bit at
 * 28 and H'200F60 the bit above it, and only if that is clear does it go on
 * to look for anything else below -- but the mask it uses to look,
 * `AND.W #H'1FFF,R3`, still covers bit 28 itself, which is set by the time
 * that test is reached. So the second and third tests can never send it
 * down, and every value with the guard bit set rounds up. Reproduced as the
 * single test it amounts to. */
u32 d_to_float(const u32 *src)
{
    const u32 big = (src[0] & 0x80000000UL) | 0x7FFFFFFFUL;
    u16 exp = (u16)(((u16)(src[0] >> 16) >> 4) & 0x07FFU);
    u64 m, w;

    exp = (u16)(exp - 0x0380U);
    if ((s16)exp < 0) return 0;                 /* H'200F42 */
    if ((exp & 0xFF00U) != 0) return big;       /* H'200F48 */

    m = ((u64)(src[0] & 0x000FFFFFUL) << 32) | src[1];

    if ((src[1] & 0x10000000UL) != 0) {         /* H'200F5C, the guard bit */
        m += (u64)1 << 29;
        if ((u16)(m >> 48) >= 0x0010U) {        /* H'200F74, carried out */
            m &= 0x000FFFFFFFFFFFFFULL;
            exp = (u16)((exp & 0xFF00U) | (u8)(exp + 1));
            if ((u8)exp == 0) return big;       /* H'200F80 */
        }
    }
    if ((u8)exp == 0) return 0;                 /* H'200F84 */

    /* H'200F86 onwards: shift down four, then roll the whole
     * exponent-and-mantissa string right one more with the sign coming in at
     * the top, which is what lands the float in E6:R6. */
    m >>= 4;
    w  = ((u64)(u8)exp << 48) | (m & 0x0000FFFFFFFFFFFFULL);
    w  = (w >> 1) | ((u64)((src[0] >> 31) & 1UL) << 55);
    return (u32)(w >> 24);
}

/* H'200FD4 and H'200FE4, which are the same routine with and without the
 * sign test. Thirty-two bits always fit in fifty-two, so there is nothing to
 * round: shift the value up by sixteen and then left until the implicit bit
 * appears, counting down from H'423 -- 1023 + 36 -- as it goes. */
static void from_u32(u32 *dst, u32 v, u16 sign)
{
    u64 c;
    u16 e4 = 0x0423;

    if (v == 0) {                               /* H'200FEC */
        to_zero(dst);
        return;
    }
    c = (u64)v << 16;
    do {                                        /* H'200FFE */
        c <<= 1;
        e4--;
    } while ((u16)(c >> 48) < 0x0010U);

    {
        const u16 top = (u16)(((u16)(c >> 48) & 0x000FU) | (u16)(e4 << 4) | sign);

        dst[0] = ((u32)top << 16) | (u32)((c >> 32) & 0xFFFFUL);
        dst[1] = (u32)c;
    }
}

void d_from_long(u32 *dst, s32 v)
{
    const u16 sign = (u16)(((u32)v & 0x80000000UL) ? 0x8000U : 0U);

    from_u32(dst, sign ? (u32)(0UL - (u32)v) : (u32)v, sign);
}

void d_from_ulong(u32 *dst, u32 v)
{
    from_u32(dst, v, 0);
}

/* H'201036. The double at ER6 becomes a signed long in ER6, truncated
 * towards zero. Below 1 it answers zero; at 2^32 and above it answers
 * H'7FFFFFFF if the double was positive and zero if it was negative, which
 * is not symmetric but is what H'20109C does.
 *
 * The shift is assembled from a 16, a run of single bits and a final 16, so
 * that the count in R4L can be walked up to zero a byte at a time. It comes
 * to H'433 - exponent every time, which is 1075 - exponent: the mantissa's
 * binary point is 52 places up and the bias is 1023. */
s32 d_to_long(const u32 *src)
{
    const u16 top = (u16)(src[0] >> 16);
    const u16 exp = (u16)((top >> 4) & 0x07FFU);
    u64 m;
    u32 r;

    if (exp < 0x03FFU) return 0;                        /* H'201058 */
    if (exp >= 0x041FU)                                 /* H'20105E */
        return (top & 0x8000U) ? 0L : (s32)0x7FFFFFFFUL;

    m = ((u64)((src[0] & 0x000FFFFFUL) | 0x00100000UL) << 32) | src[1];
    r = (u32)(m >> (0x0433U - exp));

    return (top & 0x8000U) ? (s32)(0UL - r) : (s32)r;   /* H'20108C, NEG.L */
}
