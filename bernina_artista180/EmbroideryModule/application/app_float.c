/* The embroidery module's software floating-point runtime, rebuilt in C.
 *
 * The application does its coordinate maths in a 32-bit float the H8 has no
 * hardware for, so the firmware carries its own library for it. The format is
 * IEEE-754 single precision -- a sign bit, an eight-bit exponent biased by
 * H'96 (127 with the binary point taken at bit 23), and a 23-bit mantissa
 * with the leading one hidden:
 *
 *     bit 31        sign
 *     bits 30..23   exponent + H'7F
 *     bits 22..0    mantissa (an implied 1 above bit 22)
 *
 * The routines pass their first argument in ER6 and their second in ER5 and
 * return in ER6, the same register ABI the rest of the module uses; the
 * comparison harness places the arguments GCC's way when it calls these
 * rebuilds by symbol. They are pure -- no memory, no I/O -- so
 * tool/compare_routines.dart can check each against the original directly.
 *
 * Reconstructed here (all verified byte-identical to the original):
 *   fp_int_mul   H'20060C  32x32 -> low 32 integer multiply
 *   fp_from_uint H'200970  pack an unsigned integer into a float (truncating)
 *   fp_from_int  H'200964  pack a signed integer into a float (truncating)
 *   fp_to_int    H'20092C  truncate a float back to a signed integer
 *
 * Still original, reconstructed next: the shared-tail trio fp_multiply
 * (H'2006D0), fp_add_sub (H'20086C) and fp_divide (H'200794), which jump into
 * one another's rounding/packing tail, the compare (H'2009AE), and the signed
 * integer divide/modulo wrappers (H'20063E and neighbours over H'20068C).
 */
#include "app.h"

/* H'200976 onward -- the tail both normalize entries share. Shift the integer
 * magnitude until its leading one sits at bit 23, tracking the exponent, then
 * drop the hidden bit and fold in the exponent and sign. It truncates: bits
 * shifted off the bottom of an oversized magnitude are simply lost. */
static u32 fp_norm_pack(u32 mag, u8 sign)
{
    u8 exp = 0x96;

    while ((u16)(mag >> 16) < 0x0080) { exp = (u8)(exp - 1); mag <<= 1; }
    while ((u16)(mag >> 16) >= 0x0100) { mag >>= 1; exp = (u8)(exp + 1); }

    mag &= 0xFF7FFFFFUL;
    mag += (u32)(u16)(((unsigned)sign << 15) | ((unsigned)exp << 7)) << 16;
    return mag;
}

/* H'20060C. The 32x32 -> 32 integer multiply the H8 has no instruction for,
 * built from four 16x16 partial products; only the low 32 bits are kept, so
 * it is exactly the product taken modulo 2^32. */
u32 fp_int_mul(u32 a, u32 b)
{
    return a * b;
}

/* H'200970. Pack an unsigned integer into a float. */
u32 fp_from_uint(u32 v)
{
    if (v == 0) return 0;
    return fp_norm_pack(v, 0);
}

/* H'200964. Pack a signed integer into a float: take the magnitude, remember
 * the sign, and pack. */
u32 fp_from_int(u32 v)
{
    u8 sign = 0;

    if ((int)v < 0) { v = (u32)(0u - v); sign = 1; }
    if (v == 0) return 0;
    return fp_norm_pack(v, sign);
}

/* H'20092C. Truncate a float to a signed integer. Magnitudes below one give
 * zero; magnitudes that will not fit saturate to H'7FFFFFFF (then take the
 * sign). Otherwise the mantissa, with its hidden one restored, is shifted to
 * line the binary point up with bit zero. */
u32 fp_to_int(u32 v)
{
    u8  exp  = (u8)(v >> 23);
    u8  sign = (u8)(v >> 31);
    u32 sig  = (v & 0x007FFFFFUL) | 0x00800000UL;

    if (exp < 0x7F) return 0;

    if (exp > 0x9E) {
        sig = 0x7FFFFFFFUL;
    } else {
        exp = (u8)(exp + 0x6A);
        if ((signed char)exp < 0) {
            do { sig >>= 1; exp = (u8)(exp + 1); } while (exp != 0);
        } else if (exp != 0) {
            do { sig <<= 1; exp = (u8)(exp - 1); } while (exp != 0);
        }
    }

    if (sign & 1) sig = (u32)(0u - sig);
    return sig;
}

/* ------------------------------------------------------------------------- *
 *  The three arithmetic operations -- multiply, divide, add/subtract --      *
 *  share one rounding-and-packing tail (H'20073A-H'200774) which each jumps  *
 *  into. It is reconstructed once, here, and reached at the same four points *
 *  the original's cross-jumps use.                                           *
 * ------------------------------------------------------------------------- */

typedef unsigned long long u64;

/* Where a caller enters the shared tail:
 *   TAIL_GUARD  H'20073A -- test the round bit first, then round to nearest
 *   TAIL_ROUND  H'20073E -- round bit known set, decide the tie
 *   TAIL_PACK   H'20075C -- no rounding, just assemble the result
 *   TAIL_SAT    H'200756 -- overflow: force H'7FFFFFFF, then assemble
 */
enum { TAIL_GUARD, TAIL_ROUND, TAIL_PACK, TAIL_SAT };

/* sig holds the 24-bit significand with the hidden one at bit 23; guard holds
 * the bits below it (bit 15 is the round bit, bits 14..0 the sticky trail);
 * exp and sign are the packed fields. Rounding is to nearest, ties to even. */
static u32 fp_tail(u32 sig, u16 guard, u8 exp, u8 sign, int entry)
{
    if (entry == TAIL_SAT) {
        sig = 0x7FFFFFFFUL;
    } else if (entry <= TAIL_ROUND) {
        if (!(entry == TAIL_GUARD && (guard & 0x8000) == 0)) {
            if ((sig & 1) || (guard & 0x7FFF)) {
                sig = (sig & 0x00FFFFFFUL) + 1;
                if ((sig >> 16) >= 0x0100) {   /* carried out of the mantissa */
                    exp++;
                    if (exp == 0) sig = 0x7FFFFFFFUL;   /* exponent overflowed */
                }
            }
        }
    }
    sig &= 0x007FFFFFUL;
    sig |= (u32)(u16)(((unsigned)sign << 15) | ((unsigned)exp << 7)) << 16;
    return sig;
}

/* H'2006D0. IEEE-754 single-precision multiply, ER6 * ER5.
 *
 * The exponent is the sum less the bias; the significands multiply to a 48-bit
 * product whose top 24 bits become the result, rounded to nearest-even on the
 * 24 bits that fall off the bottom. The two byte-arithmetic exponent paths of
 * the original are kept so under- and overflow trip at exactly the same edge. */
u32 fp_multiply(u32 a, u32 b)
{
    u8  signa, signb, expa, expb, sign, exp;
    u32 siga, sigb, hi, sig;
    u64 prod;
    u16 low, guard;
    int e;

    if (a == 0 || b == 0) return 0;

    expa = (u8)(a >> 23); signa = (u8)(a >> 31); siga = (a & 0x7FFFFFUL) | 0x800000UL;
    expb = (u8)(b >> 23); signb = (u8)(b >> 31); sigb = (b & 0x7FFFFFUL) | 0x800000UL;
    sign = (u8)(signa ^ signb);

    /* THE EXPONENT ARITHMETIC IS EIGHT-BIT, and the branch is on bit 7 of
     * `expb + H'81` rather than on expb against 127 -- which matters at
     * exactly one input. H'2006F2 adds H'81 and takes BPL: for expb in
     * 127..254 that leaves 0..127 with bit 7 clear and the exponents are
     * ADDED, but for expb = 255 it leaves H'80, bit 7 SET, so the original
     * negates it and SUBTRACTS 128 instead. Written as `expb >= 127` the
     * reconstruction saturated there where the module wraps: 0x7F800000
     * squared is H'3F800000 on the machine and came out H'3FFFFFFF here.
     * Neither the hundred float cases nor anything above them had ever
     * multiplied two exponent-255 values until the path smoother's
     * saturating case did. */
    {
        const u8 t = (u8)(expb + 0x81);

        if ((t & 0x80) == 0) {                  /* BPL: add the exponents */
            e = (int)expa + (int)t;
            if (e > 0xFF) return fp_tail(0, 0, (u8)e, sign, TAIL_SAT);
        } else {                                /* NEG.B then SUB.B */
            const u8 d = (u8)(0u - (unsigned)t);

            if (expa < d) return 0;             /* BCC not taken: underflow */
            e = (int)expa - (int)d;
        }
    }
    exp = (u8)e;

    prod = (u64)siga * (u64)sigb;
    hi   = (u32)(prod >> 16);
    low  = (u16)prod;

    if (hi & 0x80000000UL) {                    /* 48-bit product: already normalised */
        exp++;
        if (exp == 0) return fp_tail(0, 0, exp, sign, TAIL_SAT);
    } else {                                    /* 47-bit product: shift up one */
        u16 c;
        if (exp == 0) return 0;                 /* underflow */
        c   = (u16)(low >> 15);
        low = (u16)(low << 1);
        hi  = (hi << 1) | c;
    }

    sig   = hi >> 8;
    guard = (u16)(((hi & 0xFF) << 8) | ((low >> 8) | (low & 0xFF)));
    return fp_tail(sig, guard, exp, sign, TAIL_GUARD);
}

/* H'200794. IEEE-754 single-precision divide, ER6 / ER5.
 *
 * A transliteration of the original: the exponent is the difference plus the
 * bias, and the significand is produced by the same two dividers the firmware
 * uses -- a shift-and-subtract restoring loop for a general divisor, and a
 * pair of DIVXU steps when the divisor's low byte is zero -- with the leftover
 * remainder feeding the round-to-nearest tail. Carries are tracked by hand so
 * the ROTXL/SHLL/NOT sequence matches bit for bit. */
u32 fp_divide(u32 a, u32 b)
{
    u8  signa, signb, expa, expb, sign, exp;
    u32 er6, er5, er2;
    u32 c;
    int e, i;

    if (a == 0) return 0;
    if (b == 0) return 0x7FFFFFFFUL;            /* H'200800 */

    expa = (u8)(a >> 23); signa = (u8)(a >> 31); er6 = (a & 0x7FFFFFUL) | 0x800000UL;
    expb = (u8)(b >> 23); signb = (u8)(b >> 31); er5 = (b & 0x7FFFFFUL) | 0x800000UL;
    sign = (u8)(signa ^ signb);

    /* The same eight-bit shape as the multiply, and the same one input it
     * gets wrong when written as `expb >= 127`: H'2007B2 adds H'81 and
     * branches on bit 7, so expb = 255 leaves H'80 and takes the NEGATE
     * and ADD arm rather than the subtract. */
    {
        const u8 t = (u8)(expb + 0x81);

        if ((t & 0x80) != 0) {                  /* BPL not taken */
            const u8 d = (u8)(0u - (unsigned)t);

            e = (int)expa + (int)d;
            if (e > 0xFF) return fp_tail(0, 0, (u8)e, sign, TAIL_SAT);
        } else {
            e = (int)expa - (int)t;
            if (e <= 0) return 0;               /* BLS: borrow or zero */
        }
    }
    exp = (u8)e;

    if ((er5 & 0xFF) != 0) {
        /* general restoring division, H'2007C6-H'2007FE */
        er2 = er6;
        c = (er2 < er5); er2 -= er5;            /* SUB.L ER5,ER2 */
        if (c) {
            exp--;                              /* DEC.B R4H */
            if (exp == 0) return 0;             /* underflow */
            c = er2 >> 31; er2 <<= 1;           /* SHLL.L ER2 */
            { u64 t = (u64)er2 + er5; er2 = (u32)t; c = (u32)(t >> 32); }
        }
        c = er2 >> 31; er2 <<= 1;               /* SHLL.L ER2 */
        for (i = 0; i < 0x17; i++) {
            c = (er2 < er5); er2 -= er5;        /* SUB.L ER5,ER2 */
            if (c) { u64 t = (u64)er2 + er5; er2 = (u32)t; c = (u32)(t >> 32); }
            { u32 nc = er6 >> 31; er6 = (er6 << 1) | (c & 1); c = nc; }  /* ROTXL.L ER6 */
            c = er2 >> 31; er2 <<= 1;           /* SHLL.L ER2 */
        }
        er6 = ~er6;                             /* NOT.L ER6 */
        c = (er2 < er5); er2 -= er5;            /* SUB.L ER5,ER2 */
        if (c) return fp_tail(er6, 0, exp, sign, TAIL_PACK);   /* BCS 20075C */
        er5 = er2;                              /* remainder */
        {
            u16 r5;
            if ((u16)er5 != 0) r5 = (u16)((er5 >> 16) | 0x0001);
            else               r5 = (u16)(er5 >> 16);
            return fp_tail(er6, r5, exp, sign, TAIL_ROUND);    /* JMP 20073E */
        }
    } else {
        /* divisor's low byte is zero -- two DIVXU steps, H'200808-H'20083A */
        u16 r3 = (u16)((er5 >> 8) & 0xFFFF);
        u16 q1   = (u16)(er6 / r3);
        u16 rem1 = (u16)(er6 % r3);
        u32 er6b = (u32)rem1 << 16;
        u16 q2   = (u16)(er6b / r3);
        u16 rem2 = (u16)(er6b % r3);
        er6 = ((u32)q1 << 16) | q2;
        if (q1 >= 0x0100) {                     /* CMP.W #0100,E6; BCC 200834 */
            u32 carry = er6 & 1;
            er6 >>= 1;                          /* SHLR.L ER6 */
            if (carry == 0) return fp_tail(er6, 0, exp, sign, TAIL_PACK);
            return fp_tail(er6, rem2, exp, sign, TAIL_ROUND);
        } else {
            u16 e5v, r5v, r5final;
            u32 add;
            exp--;                              /* DEC.B R4H */
            if (exp == 0) return 0;
            e5v     = rem2;                     /* MOV.W R5,E5 */
            r5v     = (u16)(rem2 - r3);         /* SUB.W R3,R5 */
            add     = (u32)r5v + (u32)e5v;      /* ADD.W E5,R5 */
            r5final = (u16)add;
            if (((add >> 16) & 1) == 0) return fp_tail(er6, 0, exp, sign, TAIL_PACK);
            return fp_tail(er6, r5final, exp, sign, TAIL_ROUND);
        }
    }
}

/* H'20086C. IEEE-754 single-precision add, ER6 + ER5 (respecting both signs).
 *
 * A transliteration of the original. The operand of larger magnitude is placed
 * in ER6; the smaller significand is aligned down by the exponent difference
 * with the original's byte/word/bit barrel shifter, the shifted-out bits kept
 * as a round byte and a sticky trail; then like signs add and unlike signs
 * subtract, the result is renormalised (a carry out for add, cancellation for
 * subtract), and the round-to-nearest tail finishes it. */
u32 fp_add_sub(u32 a, u32 b)
{
    u32 er6 = a, er5 = b, er2;
    u32 ma = a & 0x7FFFFFFFUL, mb = b & 0x7FFFFFFFUL;
    u8  exp5, exp6, sign5, sign6, r3h;
    u16 r5;

    if (mb > ma) { u32 t = er6; er6 = er5; er5 = t; }   /* keep larger in ER6 */

    exp5 = (u8)(er5 >> 23); sign5 = (u8)(er5 >> 31); er5 = (er5 & 0x7FFFFFUL) | 0x800000UL;
    exp6 = (u8)(er6 >> 23); sign6 = (u8)(er6 >> 31); er6 = (er6 & 0x7FFFFFUL) | 0x800000UL;

    if (exp5 == 0) return fp_tail(er6, 0, exp6, sign6, TAIL_PACK);   /* smaller is zero */

    er2 = er5;
    r5  = 0;
    r3h = (u8)(exp6 - exp5);                 /* alignment shift count */

    if (r3h != 0) {
        if (r3h > 0x18) return fp_tail(er6, 0, exp6, sign6, TAIL_PACK);
        if (r3h == 0x18) {
            u8 hi = (u8)(er2 >> 16);
            u8 st = (u8)er2 | (u8)(er2 >> 8);
            r5 = (u16)((hi << 8) | st);
            er2 = 0;
        } else {
            if (r3h & 0x08) {                /* shift down one byte */
                u8 so = (u8)er2;
                er2 >>= 8;
                r5 = (u16)((so << 8) | (r5 & 0xFF));
                r3h &= (u8)~0x08;
            }
            if (r3h & 0x10) {                /* shift down one word */
                r5 = (u16)er2;
                er2 >>= 16;
                r3h &= (u8)~0x10;
            }
            for (;;) {                       /* shift down the remaining 0..7 bits */
                r3h = (u8)(r3h - 1);
                if (r3h & 0x80) break;
                {
                    u32 cin  = er2 & 1;
                    u32 cout = r5 & 1;
                    er2 >>= 1;
                    r5 = (u16)((cin << 15) | (r5 >> 1));
                    if (cout) r5 |= 0x0001;
                }
            }
        }
    }

    if ((u8)(sign5 ^ sign6) == 0) {
        /* like signs: add */
        er6 += er2;
        if (((er6 >> 24) & 1) == 0) return fp_tail(er6, r5, exp6, sign6, TAIL_GUARD);
        exp6 = (u8)(exp6 + 1);
        if (exp6 == 0) return fp_tail(0, 0, exp6, sign6, TAIL_SAT);
        {
            u32 cin  = er6 & 1;
            u32 cout = r5 & 1;
            er6 >>= 1;
            r5 = (u16)((cin << 15) | (r5 >> 1));
            if (cout) r5 |= 0x0001;
        }
        return fp_tail(er6, r5, exp6, sign6, TAIL_GUARD);
    } else {
        /* unlike signs: subtract, then renormalise after any cancellation */
        er6 -= er2;
        r5 = (u16)(0u - r5);
        if (r5 != 0) er6 -= 1;
        if (er6 == 0 && r5 == 0) return 0;
        for (;;) {
            if ((u8)(er6 >> 16) & 0x80) return fp_tail(er6, r5, exp6, sign6, TAIL_GUARD);
            exp6 = (u8)(exp6 - 1);
            if (exp6 == 0) return 0;
            {
                u32 cin = (r5 >> 15) & 1;
                r5 = (u16)(r5 << 1);
                er6 = (er6 << 1) | cin;
            }
        }
    }
}

/* H'200862. Subtract, ER6 - ER5: flip the second operand's sign (unless it is
 * zero) and add. */
u32 fp_subtract(u32 a, u32 b)
{
    if (b != 0) b ^= 0x80000000UL;
    return fp_add_sub(a, b);
}

/* ------------------------------------------------------------------------- *
 *  Signed 32-bit integer divide and remainder (H'20063E and H'200658), the   *
 *  wrappers the compiler emitted over the unsigned divide helper at          *
 *  H'20068C. Each takes the sign off its operands, divides, and puts a sign   *
 *  back; both truncate toward zero. int_smod swaps its operands before        *
 *  dividing, so with ER6=a and ER5=b it returns b % a (the sign of b).        *
 * ------------------------------------------------------------------------- */

/* H'20063E. Signed ER6 / ER5. */
u32 int_sdiv(u32 a, u32 b) { return (u32)((int)a / (int)b); }

/* H'200658. Signed remainder, operands swapped: returns b % a. */
u32 int_smod(u32 a, u32 b) { return (u32)((int)b % (int)a); }

/* H'20068C. The unsigned 32-bit divide itself: ER6 / ER5, the quotient back
 * in ER6 (and the remainder in ER5, which no C caller reads -- int_smod was
 * the one that did). The original takes a short cut when the divisor fits
 * sixteen bits, two DIVXU.W in a row, and otherwise a sixteen-step
 * restoring shift-subtract, since a divisor of H'10000 or more leaves a
 * quotient that fits sixteen bits; the compiler's helper gives the same
 * quotient either way. A zero divisor is not reproduced: the original's
 * DIVXU by zero is undefined, and nothing divides by zero. */
u32 int_udiv(u32 a, u32 b) { return a / b; }


/* H'2009AE: the single-precision comparison, as a three-way answer.
 *
 * The routine itself answers only in the CCR -- it is a pair of CMP.L and an
 * RTS -- so there is no return value to rebuild and it stays at its own
 * address for anything that still calls it. What IS rebuilt is the flags it
 * leaves, as -1, 0 or 1, and callers take the branch they take: `fp_le` is
 * the BLE that most of them use, and step_angle (app_angle.c) needs the
 * BEQ, the BGT and the BLT from the same comparison.
 *
 * The bit patterns compare as signed integers unless BOTH are negative, and
 * then the magnitudes compare the other way round, which is what makes it a
 * float comparison rather than an integer one.
 */
int fp_cmp(u32 a, u32 b)
{
    s32 l, r;

    if ((a & 0x80000000UL) == 0 || (b & 0x80000000UL) == 0) {
        l = (s32)a;
        r = (s32)b;
    } else {
        /* Both negative: the original masks the sign off BOTH and then
         * compares them the other way round, which is the same three-way
         * answer with the operands reversed. */
        l = (s32)(b & 0x7FFFFFFFUL);
        r = (s32)(a & 0x7FFFFFFFUL);
    }
    return l < r ? -1 : (l > r ? 1 : 0);
}

int fp_le(u32 a, u32 b) { return fp_cmp(a, b) <= 0; }
