#!/usr/bin/env python3
"""Write double_routines.json.

The doubles cases are generated rather than typed because each one carries
thirty-two byte seeds -- two eight-byte operands and sixteen bytes of poison
after them -- and the operands are named here as ordinary Python floats, so
that "0.1" in the case list means the bit pattern the machine would actually
see rather than something transcribed by hand. A raw int in place of a float
is used verbatim as the bit pattern, which is how the NaN and infinity cases
feed in values Python cannot spell as a literal.

    cd EmbroideryModule/application && python3 gen_double_cases.py
"""

import json, struct

A, B = 0x02E000, 0x02E010

def bits(x):
    return struct.pack('>d', x) if isinstance(x, float) else struct.pack('>Q', x)

def seed(a, b):
    s = {}
    for base, v in ((A, a), (B, b)):
        for i, byte in enumerate(bits(v)):
            s["H'%06X" % (base + i)] = "H'%02X" % byte
    for base in (A + 8, B + 8):                 # poison, see the comment
        for i in range(8):
            s["H'%06X" % (base + i)] = "H'5A"
    return s

def conv(name, addr, sym, val, arg_is_double, result):
    """A conversion: the operand lives at H'02E000 either as a double in
    memory or as a plain longword handed over in the register."""
    if arg_is_double:
        sd = seed(val, 0.0)
        oregs = {"er6": "H'%08X" % A}
        rregs = {"er0": "H'%08X" % A}
    else:
        sd = seed(0.0, 0.0)
        oregs = {"er6": "H'%08X" % A, "er5": "H'%08X" % (val & 0xFFFFFFFF)}
        rregs = {"er0": "H'%08X" % A, "er1": "H'%08X" % (val & 0xFFFFFFFF)}
    c = {"name": name, "seed": sd,
         "original": {"addr": "H'%06X" % addr, "regs": oregs},
         "rebuilt": {"symbol": sym, "regs": rregs}}
    if result:
        c["original"]["result"] = "er6"
        c["rebuilt"]["result"] = "er0"
    return c

def case(name, addr, sym, a, b):
    return {
        "name": name,
        "seed": seed(a, b),
        "original": {"addr": "H'%06X" % addr,
                     "regs": {"er6": "H'%08X" % A, "er5": "H'%08X" % B},
                     "result": "er6"},
        "rebuilt": {"symbol": sym,
                    "regs": {"er0": "H'%08X" % A, "er1": "H'%08X" % B},
                    "result": "er0"},
    }

hx = float.fromhex
MUL, DIV, ADD, SUB, ADDC, SUBC = 0x2009CC, 0x200CF6, 0x200BB0, 0x200BA8, 0x200B30, 0x200AF6

mul = [
    ("one-times-one",        1.0, 1.0),
    ("one-times-x",          1.0, 3.5),
    ("x-times-one",          3.5, 1.0),
    ("3x7",                  3.0, 7.0),
    ("exact-1.5x3",          1.5, 3.0),
    ("tenth-squared",        0.1, 0.1),
    ("pi-times-e",           3.141592653589793, 2.718281828459045),
    ("neg-times-pos",       -2.5, 4.0),
    ("pos-times-neg",        2.5, -4.0),
    ("neg-times-neg",       -2.5, -4.0),
    ("half-times-half",      0.5, 0.5),
    ("small-b-exponent",     1024.0, 0.001953125),
    ("both-below-bias",      0.25, 0.125),
    ("overflow",             1e300, 1e300),
    ("overflow-signed",     -1e300, 1e300),
    ("underflow",            1e-300, 1e-300),
    ("underflow-exact-zero", hx('0x1p-1000'), hx('0x1p-23')),
    ("zero-a",               0.0, 3.0),
    ("zero-b",               3.0, 0.0),
    ("zero-both",            0.0, 0.0),
    ("neg-zero-a",          -0.0, 3.0),
    ("tie-to-even-down",     float(2**26 + 1), float(2**27 + 1)),
    ("tie-to-even-up",       float(2**26 + 1), float(2**27 + 3)),
    ("sticky-round-up",      1.0000000000000002, 1.0000000000000002),
    ("max-mantissas",        hx('0x1.fffffffffffffp+0'), hx('0x1.fffffffffffffp+0')),
    ("carry-into-exponent",  hx('0x1.fffffffffffffp+0'), hx('0x1.0000000000001p+0')),
    ("denormal-as-normal",   5e-324, 4.0),
    ("big-times-small",      1e300, 1e-300),
    ("nan-bits",             0x7FF8000000000000, 2.0),
    ("inf-bits",             0x7FF0000000000000, 2.0),
]

div = [
    ("one-by-one",           1.0, 1.0),
    ("by-one",               3.5, 1.0),
    ("6-by-3",               6.0, 3.0),
    ("1-by-3",               1.0, 3.0),
    ("3-by-7",               3.0, 7.0),
    ("tenth-by-third",       0.1, 1.0 / 3.0),
    ("pi-by-e",              3.141592653589793, 2.718281828459045),
    ("numerator-smaller",    1.0, 3.0),
    ("numerator-just-under", hx('0x1.0000000000000p+0'), hx('0x1.0000000000001p+0')),
    ("neg-by-pos",          -7.0, 2.0),
    ("pos-by-neg",           7.0, -2.0),
    ("neg-by-neg",          -7.0, -2.0),
    ("by-zero",              3.0, 0.0),
    ("zero-by-x",            0.0, 3.0),
    ("zero-by-zero",         0.0, 0.0),
    ("overflow",             1e300, 1e-300),
    ("underflow",            1e-300, 1e300),
    ("exponent-hits-zero",   hx('0x1p-1000'), hx('0x1p+23')),
    ("odd-numerator",        hx('0x1.0000000000001p+0'), 3.0),
    ("odd-numerator-2",      hx('0x1.fffffffffffffp+0'), hx('0x1.5555555555555p+0')),
    ("odd-both",             hx('0x1.0000000000003p+0'), hx('0x1.0000000000007p+0')),
    ("exact-power-of-two",   1024.0, 4.0),
    ("half-by-quarter",      0.5, 0.25),
    ("nan-bits",             0x7FF8000000000000, 2.0),
]

# One case per barrel-shift stage, and each of them twice: like signs (the
# H'200CB4 add) and unlike (the H'200C72 subtract, which then renormalises).
shifts = [1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 40, 48, 52, 53, 54, 60]
add = [("same-exponent", 1.0, 1.0), ("2-plus-3", 2.0, 3.0),
       ("swap-larger-b", 1.0, 1e300), ("swap-larger-a", 1e300, 1.0),
       ("zero-a", 0.0, 3.0), ("zero-b", 3.0, 0.0), ("zero-both", 0.0, 0.0),
       ("neg-zero-b", 3.0, -0.0),
       ("cancel-exact", 1.0, -1.0), ("cancel-near", 1.0, -hx('0x1.fffffffffffffp-1')),
       ("cancel-deep", hx('0x1.0000000000001p+0'), -1.0),
       ("overflow", hx('0x1.fffffffffffffp+1023'), hx('0x1.fffffffffffffp+1023')),
       ("carry-out", hx('0x1.fffffffffffffp+0'), hx('0x1.fffffffffffffp+0')),
       ("tenth-plus-third", 0.1, 1.0 / 3.0),
       ("pi-plus-e", 3.141592653589793, 2.718281828459045)]
for n in shifts:
    add.append(("shift-%02d" % n, 1.0, hx('0x1.5555555555555p-%d' % n)))
    add.append(("shift-%02d-unlike" % n, 1.0, -hx('0x1.5555555555555p-%d' % n)))

sub = [("x-minus-x", 1.0, 1.0), ("3-minus-2", 3.0, 2.0),
       ("smaller-minus-larger", 2.0, 3.0), ("minus-zero", 3.0, 0.0),
       ("zero-minus-x", 0.0, 3.0), ("minus-negative", 3.0, -2.0),
       ("deep-cancel", hx('0x1.0000000000001p+0'), 1.0),
       ("pi-minus-e", 3.141592653589793, 2.718281828459045)]


def f32(x):
    return struct.unpack('>L', struct.pack('>f', x))[0]

fromf = [("one", f32(1.0)), ("neg-one", f32(-1.0)), ("pi", f32(3.14159265)),
         ("tenth", f32(0.1)), ("zero", 0), ("neg-zero", 0x80000000),
         ("tiny", f32(1e-38)), ("huge", f32(3.4e38)), ("inf", 0x7F800000),
         ("nan", 0x7FC00000), ("denormal-visible", 0x007FFFFF),
         ("denormal-hidden", 0x0000FFFF), ("exp-zero-sign", 0x80400000),
         ("two", f32(2.0)), ("mant-all-ones", 0x3FFFFFFF),
         ("neg-mant-all-ones", 0xBFFFFFFF), ("smallest-normal", 0x00800000)]

tof = [("one", 1.0), ("neg-one", -1.0), ("pi", 3.141592653589793),
       ("tenth", 0.1), ("zero", 0.0), ("neg-zero", -0.0),
       ("round-up", hx('0x1.0000010000000p+0')),
       ("guard-set-exact", hx('0x1.0000011000000p+0')),
       ("guard-clear", hx('0x1.0000010ffffffp+0')),
       ("carry-into-exponent", hx('0x1.fffffffffffffp+0')),
       ("overflow", 1e300), ("overflow-neg", -1e300),
       ("underflow", 1e-300), ("underflow-neg", -1e-300),
       ("just-under-top", hx('0x1.fffffep+127')),
       ("just-over-top", hx('0x1.ffffffp+127')),
       ("smallest-float", hx('0x1p-126')),
       ("one-below-smallest", hx('0x1p-127')),
       ("nan-bits", 0x7FF8000000000000), ("inf-bits", 0x7FF0000000000000)]

froml = [("zero", 0), ("one", 1), ("neg-one", -1), ("two", 2),
         ("small", 1000), ("neg-small", -1000),
         ("int-max", 0x7FFFFFFF), ("int-min", -0x80000000),
         ("all-ones", 0xFFFFFFFF), ("high-bit-only", 0x80000000),
         ("mid", 0x12345678), ("neg-mid", -0x12345678),
         ("power-of-two", 0x00010000), ("odd-big", 0x7FFFFFFD)]

tol = [("zero", 0.0), ("one", 1.0), ("neg-one", -1.0),
       ("half", 0.5), ("neg-half", -0.5),
       ("truncate-up", 3.9), ("truncate-down", -3.9),
       ("pi", 3.141592653589793), ("thousand", 1000.0),
       ("int-max", 2147483647.0), ("neg-int-max", -2147483647.0),
       ("two-31", 2147483648.0), ("neg-two-31", -2147483648.0),
       ("two-32", 4294967296.0), ("neg-two-32", -4294967296.0),
       ("just-under-one", hx('0x1.fffffffffffffp-1')),
       ("huge", 1e300), ("neg-huge", -1e300),
       ("tiny", 1e-300), ("uint-top", 4294967295.0)]

spec = {
  "_comment": [
    "Checks the rebuilt double-precision library in app_double.c against the",
    "originals with tool/compare_routines.dart.",
    "",
    "Each case lays operand a at H'02E000 and operand b at H'02E010 and hands",
    "the routine their addresses -- ER6 and ER5 in the module's convention,",
    "ER0 and ER1 in GCC's. The answer is written back over one of the two",
    "operands, so the whole result is a change to seeded memory; the result",
    "register is compared as well, because these return the address they",
    "wrote and for add and subtract that is not always a.",
    "",
    "The eight bytes after each operand are poisoned with H'5A so that a",
    "write past the end of the result shows up instead of landing on zeroes",
    "that were already there.",
    "",
    "The sub/* cases also prove the sign flip: H'200BAC negates b IN MEMORY",
    "and never restores it, so b's top byte is part of what is compared.",
    "The subc/* and addc/* cases run the stack-copy wrappers, where it is",
    "not, and a must come back holding the answer either way.",
    "",
    "add/shift-NN walks the alignment barrel shifter one stage at a time --",
    "32, 16, 8 and then single bits -- with a mantissa of alternating ones",
    "so that every dropped bit is visible in the sticky word. Each appears",
    "twice, once with like signs for the H'200CB4 add and once unlike for",
    "the H'200C72 subtract and its renormalising loop.",
    "",
    "What the harness cannot decide here: every one of these also answers in",
    "the Z flag -- H'200E46 sets it, H'200DE8 and H'200DAA clear it -- and a",
    "C function's epilogue overwrites the CCR, so the flag is not compared.",
    "H'2010AC, whose flags are its only answer, is not rebuilt at all.",
    "",
    "There are no NaNs or infinities in this library. The cases named for",
    "them feed those bit patterns in to show what it actually does, which is",
    "to treat them as ordinary finite numbers.",
    "",
    "  dart run ../tool/compare_routines.dart \\",
    "    EmbroideryModule/application/double_routines.json"
  ],
  "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
  "rebuiltImage": "/tmp/emb_merged.bin",
  "symbols": "EmbroideryModule/application/app.sym",
  "cases":
      [case("mul/"  + n, MUL,  "_d_mul",      a, b) for n, a, b in mul] +
      [case("div/"  + n, DIV,  "_d_div",      a, b) for n, a, b in div] +
      [case("add/"  + n, ADD,  "_d_add",      a, b) for n, a, b in add] +
      [case("sub/"  + n, SUB,  "_d_sub",      a, b) for n, a, b in sub] +
      [case("addc/" + n, ADDC, "_d_add_copy", a, b) for n, a, b in add[:8]] +
      [case("subc/" + n, SUBC, "_d_sub_copy", a, b) for n, a, b in sub] +
      [conv("fromf/" + n, 0x200ECE, "_d_from_float", v, False, False)
       for n, v in fromf] +
      [conv("tof/" + n, 0x200F26, "_d_to_float", v, True, True)
       for n, v in tof] +
      [conv("froml/" + n, 0x200FD4, "_d_from_long", v, False, False)
       for n, v in froml] +
      [conv("fromul/" + n, 0x200FE4, "_d_from_ulong", v, False, False)
       for n, v in froml] +
      [conv("tol/" + n, 0x201036, "_d_to_long", v, True, True)
       for n, v in tol],
}

open('double_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(spec['cases']), "cases")
