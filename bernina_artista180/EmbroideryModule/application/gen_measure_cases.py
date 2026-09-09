#!/usr/bin/env python3
"""Write measure_routines.json, the cases for design_prepare (H'209EEE).

The routine reads the design at H'028F48 once, records how big it is, and
then edits it in place so stitching starts from the middle. Each case seeds a
whole small design and poisons everything the routine writes.

    cd EmbroideryModule/application && python3 gen_measure_cases.py
"""
import json

ITEM   = 2
REC18  = 0x0201DC + 0x12 * ITEM         # H'020200
REC16  = 0x02001C + 0x10 * ITEM         # H'02003C
DESIGN = 0x028F48

END = [0x80, 0x81]

def case(name, design, how=0x01, index=0x05, rot=0x24, limit=0x60,
         lim_a=0x1000, lim_b=0x1000, ref_x=0x0000, ref_y=0x0000, fed4=0x0000):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0x020422, ITEM)
    b(REC18, index)
    b(REC16 + 6, rot)                   # H'020022 + 16*item, the rotation
    l(0x02076C, limit)
    l(0x020764, lim_a)
    l(0x020768, lim_b)
    w(0xFFFDC0, ref_x)
    w(0xFFFDC2, ref_y)
    w(0xFFFED4, fed4)
    b(0xFFFED7, 0xFF)
    b(0xFFFED9, 0x00)
    b(0xFFFEDD, 0xFF)
    b(0xFFFDB0, 0x5A)
    l(0x028F40, 0x5A5A5A5A)
    # everything the routine writes, poisoned
    for a in range(0x0205AA, 0x0205AA + 0xF8):  b(a, 0x5A)
    for a in range(0x028ECE, 0x028ECE + 0x40):  b(a, 0x5A)
    for a in range(0x028F06, 0x028F06 + 0x40):  b(a, 0x5A)
    for a in range(0x020582, 0x020586):         b(a, 0x5A)
    for a in range(0x02409C, 0x02409C + 0x20):  b(a, 0x5A)
    for a in range(0xFFFDC4, 0xFFFDC8):         b(a, 0x5A)
    for a in range(0xFFFD70, 0xFFFDB0):         b(a, 0x5A)
    # the design, and room after it for the shift to be visible
    for i in range(0x60):
        b(DESIGN + i, design[i] if i < len(design) else 0x5A)
    return {"name": name, "seed": s,
            # ER1 is named explicitly because the routine reads it on one
            # path: see the comment block. Zero is what the harness would
            # leave there anyway, but the dependency should be visible.
            "original": {"addr": "H'209EEE",
                         "regs": {"er6": "H'%08X" % how,
                                  "er1": "H'00000000"}},
            "rebuilt": {"symbol": "_design_prepare",
                        "regs": {"er0": "H'%08X" % how}}}

flat     = [0x00, 0x00] + END
right    = [0x05, 0x00] + END           # x -> +10,  sum +10
left     = [0xFB, 0x00] + END           # x -> -10,  sum -10
up       = [0x00, 0x05] + END
down     = [0x00, 0xFB] + END
edge_ok  = [0x0A, 0x0A] + END           # sum +20 exactly, not over
edge_out = [0x0B, 0x0B] + END           # sum +22, over
far      = [0x7F, 0x7F] * 8 + END       # eight full-scale stitches each way
far_neg  = [0x81, 0x81] * 8 + END
starts80 = [0x80, 0x02, 0x03, 0x04] + END
colours  = [0x01, 0x02, 0x80, 0x01, 0x03, 0x04,
            0x80, 0x03, 0x05, 0x06] + END
skip     = [0x01, 0x02, 0x80, 0x80, 0x77, 0x77] + END
unknown  = [0x80, 0x77, 0x01, 0x02] + END
mixed    = [0x03, 0xFD, 0x80, 0x05, 0x02, 0x02, 0x80, 0x80,
            0x11, 0x22, 0x80, 0x0A, 0xFE, 0x01, 0x04, 0x04] + END

cases = [
    case("no-design",        flat, index=0x00),

    # The argument: 0 and 2 turn the flag on, anything else leaves it off.
    case("how-0",            right, how=0x00),
    case("how-1",            right, how=0x01),
    case("how-2",            right, how=0x02),
    case("how-3",            right, how=0x03),
    case("how-ff",           right, how=0xFF),

    # The bounding box, one direction at a time.
    case("flat",             flat),
    case("right",            right),
    case("left",             left),
    case("up",               up),
    case("down",             down),
    case("mixed",            mixed),
    case("far",              far),
    case("far-negative",     far_neg),

    # The H'14 window either side, on both axes.
    case("edge-inside",      edge_ok),
    case("edge-outside",     edge_out),
    case("edge-outside-neg", [0xF5, 0xF5] + END),
    case("flag-already-set", edge_ok, fed4=0x8000),

    # The design edit: a design already starting with H'80 is left where it
    # is, one that does not gets four bytes inserted in front.
    case("starts-with-80",   starts80),
    case("does-not-start-80", flat),

    # Colours, skips and an escape the table does not list.
    case("colours",          colours),
    case("skip-escape",      skip),
    case("unknown-escape",   unknown),

    # The rotation byte and the centre reference.
    case("rot-default",      right, rot=0x24),
    case("rot-turned",       right, rot=0x30),
    case("rot-turned-how2",  right, rot=0x30, how=0x02),
    case("centre-ref",       right, rot=0x30, ref_x=0x0007, ref_y=0xFFF9),

    # The three length limits.
    case("over-limit-a",     mixed, lim_a=0x0004),
    case("over-limit-b",     mixed, lim_b=0x0004),
    case("over-limit-c",     mixed, limit=0x0010),
    case("tight-scan",       mixed, limit=0x0008),
]

spec = {
  "_comment": [
    "Checks design_prepare (H'209EEE) in app_measure.c against the original",
    "with tool/compare_routines.dart.",
    "",
    "The routine reads the design at H'028F48 from end to end, records how",
    "big it is and where its middle sits, and then edits the design in place",
    "so that stitching starts from the middle. Each case seeds a whole small",
    "design -- H'80 H'81 terminated, as design_load always leaves one -- with",
    "room after it, and poisons every byte the routine writes: the two size",
    "tables, the colour-offset table at H'0205AA, the four move tables at",
    "H'FFFD70 and the status bytes.",
    "",
    "The argument is the only register in: 0 and 2 turn on the flag that",
    "writes the per-design sizes and mirrors inserted moves into the move",
    "tables, anything else leaves it off. design_transform asks with 1.",
    "",
    "far/* push the design far enough off centre that the offset needs whole",
    "H'7F steps rather than a single remainder byte, which is the branch that",
    "shifts the design up in memory and fills the gap with move commands.",
    "",
    "tight-scan cuts the length limit short so the scan never reaches the",
    "terminator, which is the one path where the original reads a register",
    "its caller left behind (ER1, the end offset). Both sides are given zero",
    "for it, which is what the reconstruction starts it at; the case decides",
    "nothing about a caller that left something else there, and nothing in",
    "the firmware calls it that way -- every design design_load produces ends",
    "in H'80 H'81.",
    "",
    "  dart run ../tool/compare_routines.dart \\",
    "    EmbroideryModule/application/measure_routines.json"
  ],
  "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
  "rebuiltImage": "/tmp/emb_merged.bin",
  "symbols": "EmbroideryModule/application/app.sym",
  "cases": cases,
}
open('measure_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
