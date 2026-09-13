#!/usr/bin/env python3
"""Build move_routines.json: the move planner below screen_frame_update.

    cd EmbroideryModule/application && python3 gen_move_cases.py

Five routines, all of them working in IEEE single precision held in
longwords:

    fp_round_to_int        H'22DE26
    screen_rotate_pair     H'2296C4
    move_run_steps         H'22A4E0
    move_to_target         H'22A29A
    move_scale_table_init  H'22A706

H'228CEC (how many steps a delta takes) and H'228A9C (take one step) are
still the original's, reached natively, so both sides run the same bytes for
them -- but H'228CEC READS ITS COUNT OUT-PARAMETER BEFORE WRITING IT and
compares it against H'03E7, so the caller's uninitialised local decides one
flag. The two sides put that local at different stack offsets; both read
zero out of untouched RAM, which is why the cases agree. It is a real
dependence on stack garbage, not something the reconstruction invented.

The two scratch longwords screen_rotate_pair is pointed at live at H'05EF00
and H'05EF04, just above the constant table, so the pair being rotated is
ordinary compared RAM rather than a stack slot the harness ignores.
"""
import json

PA = 0x05EF00
PB = 0x05EF04

from movestub import STUB, seed_into as seed_step_stub


# The float patterns the cases use, named so a case reads as arithmetic.
F0     = 0x00000000
FNEG0  = 0x80000000
F1     = 0x3F800000
FHALF  = 0x3F000000
FNHALF = 0xBF000000
F2_5   = 0x40200000
F3_5   = 0x40600000
FN3_5  = 0xC0600000
F10    = 0x41200000
F100   = 0x42C80000
FN100  = 0xC2C80000
F340   = 0x43AA0000        # 340.0
F341   = 0x43AA8000        # 340.5
# The +-3400 bound the range test applies BEFORE the x10 scaling, and the
# two values either side of the half that decides which way it rounds.
FB_IN    = 0x45548000      #  3400.0
FB_IN4   = 0x45548666      #  3400.4 -- rounds to 3400, inside
FB_OUT6  = 0x4554899A      #  3400.6 -- rounds to 3401, outside
FB_OUT   = 0x45549000      #  3401.0
FB_NIN   = 0xC5548000      # -3400.0
FB_NIN4  = 0xC5548666      # -3400.4 -- rounds to -3400, inside
FB_NOUT6 = 0xC554899A      # -3400.6 -- rounds to -3401, outside
FB_NOUT  = 0xC5549000      # -3401.0
FCOARSE  = 0x461C4000      # 10000.0, so a bound case is three steps not 3400
F30000 = 0x46EA6000        # the outright refusal bound
F40000 = 0x471C4000
FTINY  = 0x00004000        # a denormal: top sixteen bits zero, so no mirror


def seeds(e68b=0x00, ecf6=0x0000, edd4=0x0000, edee=0x0000, edf0=0x0000,
          edde=F0, ede2=F0, ee90=0x0000, ee92=0x00000000,
          eebc=F1, eec0=F0, eeac=FHALF, eeb0=F10,
          e69e=0x0000, e6a2=0x0000, e6a6=0x0000, e7ba=0x0000,
          e7da=F1, pa=F0, pb=F0, stub=True):
    s = {}

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    # Both serial status registers clear, so H'20022A returns rather than
    # spinning on TDRE if anything below reaches it.
    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)

    # Fills first, scalars after -- a fill written later would run over the
    # value it was meant to spare.
    for i in range(0x10):                 # the five command bytes and slack
        b(0x04E68B + i, 0x00)
    for i in range(0x20):                 # H'228A9C's per-axis words
        b(0x04E7C0 + i, 0x00)
    for i in range(0x30):
        b(0x05EF00 + i, 0x00)

    # The step driver, replaced on both images by the recorder above.
    if stub:
        seed_step_stub(b, s)

    for i in range(5):
        b(0x04E68B + i, e68b)

    w(0x05ECF6, ecf6)
    l(0x05ECEC, 0x00000000); l(0x05ECF0, 0x00000000)
    w(0x05EDD4, edd4)
    l(0x05EDD6, F0); l(0x05EDDA, F0)
    l(0x05EDDE, edde); l(0x05EDE2, ede2)
    w(0x05EDEE, edee); w(0x05EDF0, edf0)
    w(0x05EE90, ee90); l(0x05EE92, ee92)
    l(0x05EEAC, eeac); l(0x05EEB0, eeb0)
    l(0x05EEBC, eebc); l(0x05EEC0, eec0)

    w(0x04E69E, e69e); w(0x04E6A2, e6a2); w(0x04E6A6, e6a6)
    w(0x04E7BA, e7ba); w(0x04E758, 0x0000)
    w(0x04E7BC, 0x0000); w(0x04E7BE, 0x0000)
    l(0x04E7DA, e7da)

    l(PA, pa); l(PB, pb)
    return s


cases = []


def add(name, addr, sym, kw, er6=None, stacked=None, result=None,
        steps=None):
    c = {"name": name, "seed": seeds(**kw),
         "original": {"addr": "H'%06X" % addr},
         "rebuilt": {"symbol": "_" + sym}}
    o_regs, r_regs = {}, {}
    if er6 is not None:
        o_regs["er6"] = "H'%08X" % er6
        r_regs["er0"] = "H'%08X" % er6
    if stacked is not None:
        c["original"]["stack"] = {"H'0004": "4:H'%08X" % stacked}
        r_regs["er1"] = "H'%08X" % stacked
    if o_regs:
        c["original"]["regs"] = o_regs
    if r_regs:
        c["rebuilt"]["regs"] = r_regs
    if result:
        c["original"]["result"] = result
        c["rebuilt"]["result"] = {"er6": "er0", "r6": "r0", "r6l": "r0l"}[result]
    if steps:
        c["steps"] = steps
    cases.append(c)


# ---- fp_round_to_int (H'22DE26) ---------------------------------------
# Add half of the argument's own sign, then truncate. The interesting
# values are the ones either side of a half.
for nm, v in (("zero", F0), ("negative-zero", FNEG0), ("one", F1),
              ("half", FHALF), ("minus-half", FNHALF),
              ("two-and-a-half", F2_5), ("three-and-a-half", F3_5),
              ("minus-three-and-a-half", FN3_5), ("ten", F10),
              ("hundred", F100), ("minus-hundred", FN100),
              ("three-forty", F340), ("thirty-thousand", F30000),
              ("denormal", FTINY)):
    add("fp_round_to_int/" + nm, 0x22DE26, "fp_round_to_int", {},
        er6=v, result="er6")

# ---- screen_rotate_pair (H'2296C4) ------------------------------------
# The mirror flag and the rotate flag are independent, and the mirror is
# skipped when the top sixteen bits are zero.
for nm, kw in (
        ("both-off",        dict(pa=F100, pb=F3_5)),
        ("mirror-only",     dict(ee90=0x0001, pa=F100, pb=F3_5)),
        ("mirror-negative", dict(ee90=0x0001, pa=FN100, pb=F3_5)),
        ("mirror-zero",     dict(ee90=0x0001, pa=F0, pb=F3_5)),
        ("mirror-neg-zero", dict(ee90=0x0001, pa=FNEG0, pb=F3_5)),
        ("mirror-denormal", dict(ee90=0x0001, pa=FTINY, pb=F3_5)),
        ("rotate-identity", dict(ee92=0x00000001, pa=F100, pb=F3_5)),
        ("rotate-quarter",  dict(ee92=0x00000001, eebc=F0, eec0=F1,
                                 pa=F100, pb=F3_5)),
        ("rotate-half-half", dict(ee92=0x00000001, eebc=FHALF, eec0=FHALF,
                                  pa=F100, pb=FN100)),
        ("rotate-negative", dict(ee92=0x00000001, eebc=FNHALF, eec0=FHALF,
                                 pa=F3_5, pb=FN3_5)),
        ("both-on",         dict(ee90=0x0001, ee92=0x00000001,
                                 eebc=FHALF, eec0=FHALF, pa=F100, pb=F3_5)),
        ("rotate-zeros",    dict(ee92=0x00000001, pa=F0, pb=F0)),
        ("mirror-flag-high", dict(ee90=0xFFFF, pa=F100, pb=F3_5)),
        ("rotate-flag-high", dict(ee92=0xFFFFFFFF, eebc=F1, eec0=F0,
                                  pa=F100, pb=F3_5))):
    add("screen_rotate_pair/" + nm, 0x2296C4, "screen_rotate_pair", kw,
        er6=PA, stacked=PB)

# ---- move_run_steps (H'22A4E0) ----------------------------------------
# H'04E68B non-zero aborts into a single null step; otherwise the delta
# from H'05EDEE/H'05EDF0 is divided into H'228CEC's step count.
for nm, kw, x, y in (
        ("abort",           dict(e68b=0x01), F100, F100),
        ("abort-command",   dict(e68b=0x0B), F100, F100),
        ("already-there",   dict(), F0, F0),
        ("one-step-x",      dict(), F10, F0),
        ("one-step-y",      dict(), F0, F10),
        ("both-axes",       dict(edee=0x0000, edf0=0x0000), F100, F3_5),
        ("from-offset",     dict(edee=0x0032, edf0=0xFFCE), F100, FN100),
        ("negative-target", dict(), FN100, FN3_5),
        ("forced-flag",     dict(edd4=0x0001), F100, F100),
        ("big-threshold",   dict(eeac=F100), F10, F10),
        ("coarse-step",     dict(eeb0=F100), F100, F100),
        ("fine-step",       dict(eeb0=F2_5), F10, F10),
        ("carry-in",        dict(edde=FHALF, ede2=FNHALF), F100, F100),
        ("axis-gate-on",    dict(e7ba=0x0001), F100, F3_5),
        ("half-step",       dict(), FHALF, FNHALF),
        # The carry-forward only shows when the division does not come out
        # whole: 3.5 over three steps is 1.1667 each, and each step is
        # rounded to 1 with the remainder pushed into the next one.
        ("uneven",          dict(eeb0=F1), F3_5, F0),
        ("uneven-both",     dict(eeb0=F1), F3_5, FN3_5),
        ("uneven-negative", dict(eeb0=F1), FN3_5, F3_5),
        ("uneven-long",     dict(eeb0=F1), F100, F3_5),
        ("uneven-long-y",   dict(eeb0=F1), F3_5, F100),
        ("uneven-x-only",   dict(eeb0=F1), F3_5, F10),
        ("uneven-mixed",    dict(eeb0=F2_5), F100, FN100),
        ("uneven-tenth",    dict(eeb0=F1, edee=0x0003, edf0=0xFFFD),
         F3_5, FN3_5)):
    add("move_run_steps/" + nm, 0x22A4E0, "move_run_steps", kw,
        er6=x, stacked=y, steps=40000000)

# ---- move_to_target (H'22A29A) ----------------------------------------
for nm, kw, x, y in (
        ("hold-off",        dict(ecf6=0x0003), F100, F3_5),
        ("hold-off-one",    dict(ecf6=0x0001), F100, F3_5),
        ("hold-off-negative", dict(ecf6=0xFFFF), F100, F3_5),
        ("plain",           dict(), F10, F3_5),
        ("refuse-x",        dict(), F30000, F3_5),
        ("refuse-y",        dict(), F10, F40000),
        ("refuse-x-just",   dict(), F40000, F3_5),
        ("out-of-range-x",  dict(), F341, F0),
        ("at-the-bound",    dict(), F340, F0),
        ("out-of-range-y",  dict(), F0, F341),
        ("negative-bound",  dict(), FN100, FN100),
        ("mirrored",        dict(ee90=0x0001), F10, F3_5),
        ("rotated",         dict(ee92=0x00000001, eebc=FHALF, eec0=FHALF),
         F10, F3_5),
        ("busy-x",          dict(e69e=0x0001), F10, F3_5),
        ("busy-y",          dict(e6a2=0x0001), F10, F3_5),
        ("busy-both",       dict(e69e=0x0001, e6a2=0x0001), F10, F3_5),
        ("aborting",        dict(e68b=0x0B), F10, F3_5),
        ("already-flagged", dict(e6a6=0x0001), F10, F3_5),
        ("zero-target",     dict(), F0, F0),
        ("from-offset",     dict(edee=0x000A, edf0=0xFFF6), F10, F3_5),
        ("uneven",          dict(eeb0=F1), F3_5, FN3_5),
        ("uneven-rotated",  dict(eeb0=F1, ee92=0x00000001, eebc=FHALF,
                                 eec0=FHALF), F10, FN3_5),
        ("uneven-mirrored", dict(eeb0=F1, ee90=0x0001), F3_5, FN3_5),
        # Either side of the +-3400 bound, on both axes and both signs. The
        # step size is coarse so a case that passes the test is three steps
        # rather than three thousand.
        ("bound-x-in",      dict(eeb0=FCOARSE), FB_IN, F0),
        ("bound-x-round-in", dict(eeb0=FCOARSE), FB_IN4, F0),
        ("bound-x-round-out", dict(eeb0=FCOARSE), FB_OUT6, F0),
        ("bound-x-out",     dict(eeb0=FCOARSE), FB_OUT, F0),
        ("bound-y-in",      dict(eeb0=FCOARSE), F0, FB_IN),
        ("bound-y-out",     dict(eeb0=FCOARSE), F0, FB_OUT),
        ("bound-x-neg-in",  dict(eeb0=FCOARSE), FB_NIN, F0),
        ("bound-x-neg-round-in", dict(eeb0=FCOARSE), FB_NIN4, F0),
        ("bound-x-neg-round-out", dict(eeb0=FCOARSE), FB_NOUT6, F0),
        ("bound-x-neg-out", dict(eeb0=FCOARSE), FB_NOUT, F0),
        ("bound-y-neg-in",  dict(eeb0=FCOARSE), F0, FB_NIN),
        ("bound-y-neg-out", dict(eeb0=FCOARSE), F0, FB_NOUT)):
    add("move_to_target/" + nm, 0x22A29A, "move_to_target", kw,
        er6=x, stacked=y, steps=40000000)

# ---- move_scale_table_init (H'22A706) ---------------------------------
for nm, kw in (("one", dict(e7da=F1)), ("zero", dict(e7da=F0)),
               ("ten", dict(e7da=F10)), ("half", dict(e7da=FHALF)),
               ("negative", dict(e7da=FN3_5)),
               ("tiny", dict(e7da=FTINY))):
    add("move_scale_table_init/" + nm, 0x22A706, "move_scale_table_init", kw)

# ---- the same routines with the REAL step driver ----------------------
#
# Every case above replaces H'228A9C. These few do not: they are the runs
# short enough to get through the real driver before H'20022A stops coming
# back, and they are here so the stub is not the only thing the block has
# ever been checked against.
for nm, kw, x, y in (
        ("abort",         dict(e68b=0x01, stub=False), F100, F100),
        ("already-there", dict(stub=False), F0, F0),
        ("one-step-x",    dict(stub=False), F10, F0),
        ("one-step-y",    dict(stub=False), F0, F10),
        ("big-threshold", dict(eeac=F100, stub=False), F10, F10),
        ("coarse-step",   dict(eeb0=F100, stub=False), F100, F100),
        ("half-step",     dict(stub=False), FHALF, FNHALF)):
    add("move_run_steps/live-" + nm, 0x22A4E0, "move_run_steps", kw,
        er6=x, stacked=y, steps=40000000)

for nm, kw, x, y in (
        ("hold-off",      dict(ecf6=0x0003, stub=False), F100, F3_5),
        ("refuse-x",      dict(stub=False), F30000, F3_5),
        ("refuse-y",      dict(stub=False), F10, F40000),
        ("zero-target",   dict(stub=False), F0, F0)):
    add("move_to_target/live-" + nm, 0x22A29A, "move_to_target", kw,
        er6=x, stacked=y, steps=40000000)

spec = {
    "_comment": [
        "The move planner below screen_frame_update. Generated by",
        "gen_move_cases.py; edit that, not this.",
        "",
        "H'228CEC and H'228A9C are still the original's and are reached",
        "natively, so both sides run the same bytes for them.",
        "",
        "screen_rotate_pair is pointed at H'05EF00/H'05EF04 rather than at",
        "stack slots, so the pair it rewrites is inside the compared RAM.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('move_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
