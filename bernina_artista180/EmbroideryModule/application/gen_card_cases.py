#!/usr/bin/env python3
"""Append the card_pass_gate and design_load cases to settings_routines.json.

Both take their argument in R6L and answer in R6L, and both are gated by a
row of work-RAM bytes the cases seed one at a time, so each of design_load's
six refusals gets a case of its own.

    cd EmbroideryModule/application && python3 gen_card_cases.py
"""
import json

ITEM  = 2
KIND  = 0x0201DF + 0x12 * ITEM          # H'020203, the item's kind byte
DEST  = 0x028F48                        # where a design is copied to

# A short design: two ordinary pairs, an H'80 that is not a terminator, and
# then the H'80 H'81 that is.
DESIGN = [0x05, 0x03, 0xFB, 0xFE, 0x80, 0x02, 0x11, 0x12, 0x80, 0x81]
NO_END = [0x33] * 0x40                  # no terminator anywhere

def seeds(slot=0x08, strap=0x02, busy=0x00, kind=0x00, count=0x10, first=0x05,
          pages=0x0000, window=0x01, bank_c=0x03, bank_2=0x05, limit=0x20,
          gate=0x00, pass_count=0x00, source=None):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFED9, strap)
    b(0x02445F, busy)
    b(0x020422, ITEM)
    b(KIND, kind)
    b(0x0206A2, first)
    b(0x0206A3, count)
    b(0x0206A4, 0x5A)                   # the status bits, poisoned
    b(0x0206A6, gate)
    b(0x0206A7, window)
    b(0x0206A8, pass_count)
    b(0x0206A9, 0x5A)
    b(0x0206AD, 0x5A)
    w(0x021CC0, pages)
    l(0x020768, limit)
    # The two per-slot bank tables, deliberately holding DIFFERENT banks, so
    # a reconstruction that read the wrong table lands on a different page.
    for i in range(0x10):
        b(0x0206CF + i, bank_c)
        b(0x0206B7 + i, bank_2)
    for i in range(0x20):               # the slot attribute table
        b(0x0240B8 + i, 0x5A)
    for i in range(0x60):               # where a design lands
        b(DEST + i, 0x5A)
    # Both windows, and every bank either table could name, each laid down
    # with a design whose FIRST BYTE encodes which page it is. Reading the
    # wrong window or the wrong table therefore copies a different byte into
    # H'028F48, which is what makes window-c00000 and window-280000 decide
    # anything at all -- with the same bytes at both, they would not.
    data = DESIGN if source is None else source
    for tag, base in ((0x10, 0x00C00000), (0x50, 0x00280000)):
        for page in set((bank_c, bank_2)):
            for i in range(0x60):
                v = data[i] if i < len(data) else 0x77
                if i == 0:
                    v = tag + page
                b(base + (page << 16) + 4 + i, v)
    return s

def gate_case(name, kind, **kw):
    return {"name": "card_pass_gate/" + name, "seed": seeds(**kw),
            "original": {"addr": "H'20B56C", "regs": {"er6": "H'%08X" % kind}},
            "rebuilt": {"symbol": "_card_pass_gate",
                        "regs": {"er0": "H'%08X" % kind}}}

def load_case(name, slot=0x08, **kw):
    return {"name": "design_load/" + name, "seed": seeds(slot=slot, **kw),
            "original": {"addr": "H'20C7DA", "regs": {"er6": "H'%08X" % slot},
                         "result": "er6l"},
            "rebuilt": {"symbol": "_design_load",
                        "regs": {"er0": "H'%08X" % slot}, "result": "er0l"}}

cases = [
    # The gate. Only the third call runs the scan, and that one is left out:
    # settings_bringup has its own cases above and is not cheap.
    gate_case("strap-clear",   0x03, strap=0x00),
    gate_case("latched",       0x03, gate=0x04),
    gate_case("count-0",       0x03, pass_count=0x00),
    gate_case("count-1",       0x05, pass_count=0x01),
    gate_case("count-3",       0x07, pass_count=0x03),
    gate_case("count-wraps",   0x09, pass_count=0xFF),

    # The six refusals, in the order the routine tests them.
    load_case("no-card",                 strap=0x00),
    load_case("card-busy",               busy=0x01),
    load_case("wrong-kind",              kind=0x03),
    load_case("no-designs",              count=0x00),
    load_case("slot-past-end", slot=0x40),
    load_case("slot-before-first", slot=0x02),
    load_case("slot-at-first",   slot=0x05),
    load_case("no-terminator",           source=NO_END),

    # And the two windows H'0206A7 bit 0 picks between.
    load_case("window-c00000",           window=0x01),
    load_case("window-280000",           window=0x00),
    load_case("banked",                  window=0x01, bank_c=0x07),
    load_case("banked-280000",           window=0x00, bank_2=0x02),
    load_case("banks-equal",             window=0x01, bank_c=0x04, bank_2=0x04),
    load_case("terminator-first",        source=[0x80, 0x81] + [0x77] * 0x40),
    load_case("escape-not-terminator",
              source=[0x80, 0x02, 0x80, 0x7F, 0x01, 0x02, 0x80, 0x81]),
    load_case("limit-1",                 limit=0x01, source=NO_END),
    load_case("limit-tight",             limit=0x09),
    load_case("limit-just-enough",       limit=0x0A),
    load_case("last-slot",     slot=0x14),
    load_case("pages-turned",  slot=0x02, pages=0x0001, count=0x40, first=0x05),
]

p = 'settings_routines.json'
s = json.load(open(p))
s['cases'] = [c for c in s['cases']
              if not c['name'].startswith(('card_pass_gate/', 'design_load/'))]
s['cases'] += cases
mark = "card_pass_gate (H'20B56C) and design_load (H'20C7DA) are appended by"
s['_comment'] = [c for c in s['_comment'] if not c.startswith(mark)]
s['_comment'] = s['_comment'][:-1] + [
    "",
    mark,
    "gen_card_cases.py. design_load copies one design off the card into",
    "H'028F48 and answers 1, or answers 0 in six different ways; each refusal",
    "gets a case, and the two card windows H'0206A7 bit 0 picks between get",
    "one each. The card is seeded at both windows AND at both of the banks",
    "the two per-slot tables name, with the first byte of each page encoding",
    "which page it is -- reading the wrong window or the wrong table then",
    "copies a different byte into H'028F48. Seeding the same bytes at both,",
    "which is what an earlier version did, made those cases decide nothing.",
] + s['_comment'][-1:]
open(p, 'w').write(json.dumps(s, indent=2) + "\n")
print(len(s['cases']), "cases")
