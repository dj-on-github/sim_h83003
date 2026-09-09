#!/usr/bin/env python3
"""Write card_routines.json, the cases for app_card.c."""
import json

import casestub

ITEM  = 2
REC18 = 0x0201DC + 0x12 * ITEM

def base(step=0x00, req=0x01, blocks=0x01, sel=0x01, reload=0x00, ed4=0x0000,
         ed9=0x02, e8e=0x00, limit=0x400, attr=0x00, design=None,
         stub_write=False, card=None, kind=0x00,
         busy886=0x00, busy89E=0x00, valid=False):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0x0203DE, req); b(0x0203FF, step)
    b(0x020402, blocks); b(0x020404, sel)
    b(0xFFFDB7, reload)
    w(0xFFFED4, ed4)
    b(0xFFFED9, ed9)
    b(0x028E8E, e8e)
    l(0x020764, limit)
    b(0x020422, ITEM)
    b(REC18 + 0, 0x05); b(REC18 + 1, 0x07); b(REC18 + 3, kind)
    b(0x0240B8 + 0x05, attr)
    b(0x020776, 0x5A)
    b(0x020886, busy886); b(0x02089E, busy89E)
    # what the merge reads per item and writes as it goes
    for i in range(0x60):
        b(0x020018 + i, (i * 3 + 1) & 0xFF)
    for i in range(0x0C):
        b(0x020406 + i, 0x5A)
    b(0xFFFEDA, 0x5A)
    # H'20022A is polled once per merge pass. Clearing TDRE in both SSRs
    # makes the boot ROM's serial service return at once, which is what
    # lets a multi-pass merge finish at all.
    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    # item_record_valid reads the H'10-byte records at H'02001C, and the
    # merge forks on it: valid copies the block verbatim, invalid hands it to
    # H'22D228 to be laid out. Both sides run under the harness and both get
    # cases; `valid` picks which.
    for k in range(0x20):                       # a definite state either way
        r = 0x02001C + 0x10 * k
        for off in range(0x10):
            b(r + off, 0x5A)
    if valid:
        for k in range(0x20):
            r = 0x02001C + 0x10 * k
            for off, v in ((0, 0x32), (1, 0x32), (2, 0x32), (3, 0x32),
                           (4, 0x5F), (5, 0x00), (6, 0x24), (7, 0x32),
                           (8, 0x32), (10, 0x00), (11, 0x00)):
                b(r + off, v)
    b(0x020889, 0x5A); b(0x02088A, 0x5A)
    w(0x0205A4, 0x1234)
    for i in range(0x40):
        b(0x028E96 + i, 0x5A)
    # a small design in the buffer, and room after it
    d = design if design is not None else [0x05, 0x03, 0xFB, 0xFE, 0x80, 0x02,
                                           0x11, 0x12, 0x80, 0x81]
    for i in range(0x80):
        b(0x028F48 + i, d[i] if i < len(d) else 0x5A)
    for i in range(0x30):                       # the screen words card_finish
        b(0x020582 + i, 0x5A)                   # and design_prepare touch
    for i in range(0x20):
        b(0x02409C + i, 0x5A)
    for i in range(0xF8):
        b(0x0205AA + i, 0x5A)
    # The card image H'20E4BA walks for H'80 H'88 and H'80 H'81 markers. An
    # H'80 H'81 records a table entry and the scan goes on; an H'80 H'88
    # records one and STOPS. A card without an H'80 H'88 therefore runs the
    # scan to its length bound, which answers zero and makes every caller
    # give up -- so every card seeded here ends with one. Without this the table is degenerate and the block
    # indexing decides nothing -- which is exactly what an earlier version of
    # this file got wrong, and what the off-by-one control now catches.
    c = card if card is not None else [
        0x01, 0x02, 0x03, 0x04, 0x80, 0x81,
        0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x80, 0x81,
        0x21, 0x22, 0x80, 0x88,
    ]
    for i in range(0x40):
        b(0x250000 + i, c[i] if i < len(c) else 0x00)
    # The two card writers do not return under the harness: each copies a
    # flash driver into RAM at H'021DD8 and jumps to it, and the driver's
    # per-word status poll waits for a bit the dump's card window never
    # raises. card_format is the only handler that reaches them.
    #
    # THE STUB IS ON THE DRIVERS, NOT THE LOADERS. It used to be a bare RTS
    # at H'21CC1C and H'21CBD8, and that stopped working the moment those
    # became C -- the fourth time a stub has rotted the same way in this
    # reconstruction. H'21CA22 and H'21CAEC are the H'100 bytes each loader
    # copies down, so a stub there runs whichever loader ran, and there is
    # nothing below them left to rebuild.
    # And it RECORDS rather than merely returning: the loaders take the
    # page they write on the stack, so a bare RTS leaves which page went
    # where undecided. Fifty-eight bytes, summing (page + source) into
    # H'0204F4 with a call count in H'0204F1; see gen_leaves_cases.py.
    s["H'0204F4"] = "H'00"; s["H'0204F5"] = "H'00"
    s["H'0204F6"] = "H'00"; s["H'0204F7"] = "H'00"; s["H'0204F1"] = "H'00"
    if stub_write:
        casestub.seed_into(
            lambda addr, v: s.__setitem__("H'%06X" % addr,
                                          "H'%02X" % v))
    return s

def case(name, symbol, addr, **kw):
    return {"name": name, "seed": base(**kw),
            "original": {"addr": addr}, "rebuilt": {"symbol": symbol}}

def store(n, **kw):  return case("card_store_step/" + n,  "_card_store_step",  "H'20DC74", **kw)
def one(n, **kw):    return case("card_load_one/" + n,    "_card_load_one",    "H'20DDF4", **kw)
def rng(n, **kw):    return case("card_load_range/" + n,  "_card_load_range",  "H'20DF10", **kw)
def cap(n, **kw):    return case("card_load_capped/" + n, "_card_load_capped", "H'20E122", **kw)
def meas(n, **kw):   return case("card_measure/" + n,     "_card_measure",     "H'20E30E", **kw)
def fmt(n, **kw):    return case("card_format/" + n,      "_card_format",      "H'20E87C", stub_write=True, **kw)
def fin(n, **kw):    return case("card_finish/" + n,      "_card_finish",      "H'20EDC2", **kw)
def mrg(n, steps=None, **kw):
    c = case("card_merge/" + n, "_card_merge", "H'20E97E", **kw)
    if steps is not None:
        c["steps"] = steps          # the invalid fork lays out 42K a pass
    return c

NO_END = [0x11, 0x22] * 0x40
# H'80 followed by something that is neither H'88 nor H'81 advances the walk
# by three and checks the guard each time, which is what makes the guard's
# H'64 bias decidable.
NO_END_80 = [0x80, 0x02, 0x11] * 0x40
# Three blocks in the buffer as well, so a selection below the count reaches
# the copy rather than the equal-to-count branch.
# The guard's outcome is the same whenever it fires, so the H'64 bias is
# only decidable where one side of it reaches the terminator and the other
# does not: forty-eight bytes of guard-checking pairs and then H'80 H'81.
LATE_END = [0x80, 0x02, 0x11] * 16 + [0x80, 0x81]
MULTI = [0x01, 0x02, 0x80, 0x81,
         0x11, 0x12, 0x13, 0x14, 0x80, 0x81,
         0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x80, 0x81]

cases = [
    # The gates that refuse without calling anything.
    store("reload-pending", reload=0x01),
    store("no-blocks",      blocks=0x00),
    store("short-step-3",   blocks=0x01, step=0x03),
    store("short-step-ff",  blocks=0x01, step=0xFF),
    store("long-step-5",    blocks=0x02, step=0x05),
    store("long-step-ff",   blocks=0x02, step=0xFF),

    one("no-blocks",        blocks=0x00),
    one("step-2",           step=0x02),
    one("step-ff",          step=0xFF),

    rng("no-selection",     sel=0x00),
    rng("step-5",           sel=0x01, step=0x05),
    rng("step-ff",          sel=0x01, step=0xFF),

    cap("no-selection",     sel=0x00),
    cap("step-2",           sel=0x01, step=0x02),
    cap("step-ff",          sel=0x01, step=0xFF),

    meas("no-blocks",       blocks=0x00, reload=0x00),

    # The steps that do the work. The callees all return under the harness,
    # which an earlier version of this file assumed they did not.
    store("short-step-0",   blocks=0x01, step=0x00),
    store("short-step-1",   blocks=0x01, step=0x01),
    store("short-step-2",   blocks=0x01, step=0x02),
    store("long-step-0",    blocks=0x02, step=0x00),
    store("long-step-1",    blocks=0x02, step=0x01),
    store("long-step-2",    blocks=0x02, step=0x02),
    store("long-step-2-err", blocks=0x02, step=0x02, ed4=0x0002),
    store("long-step-3",    blocks=0x02, step=0x03),
    store("long-step-4",    blocks=0x02, step=0x04),

    one("step-0-sel-1",     step=0x00, sel=0x01),
    one("step-0-sel-2",     step=0x00, sel=0x02),
    one("step-0-sel-3",     step=0x00, sel=0x03),
    one("step-0-sel-8",     step=0x00, sel=0x08),
    one("step-0-sel-ff",    step=0x00, sel=0xFF),
    one("step-1",           step=0x01),

    rng("step-0",           step=0x00, sel=0x01),
    rng("step-1-sel-1",     step=0x01, sel=0x01),
    rng("step-1-sel-2",     step=0x01, sel=0x02),
    rng("step-1-multi-1",   step=0x01, sel=0x01, design=MULTI),
    rng("step-1-multi-2",   step=0x01, sel=0x02, design=MULTI),
    rng("step-1-multi-3",   step=0x01, sel=0x03, design=MULTI),
    rng("step-3-multi-2",   step=0x03, sel=0x02, blocks=0x04, design=MULTI),
    rng("step-1-sel-ff",    step=0x01, sel=0xFF),
    rng("step-2",           step=0x02, sel=0x01),
    rng("step-3-sel-1",     step=0x03, sel=0x01, blocks=0x04),
    rng("step-3-sel-high",  step=0x03, sel=0x08, blocks=0x02),
    rng("step-3-blocks-0",  step=0x03, sel=0x08, blocks=0x00),
    rng("step-4",           step=0x04, sel=0x01),

    cap("step-0",           step=0x00, sel=0x01),
    cap("step-1-sel-1",     step=0x01, sel=0x01),
    cap("step-1-sel-2",     step=0x01, sel=0x02),
    cap("step-1-multi-1",   step=0x01, sel=0x01, design=MULTI),
    cap("step-1-multi-2",   step=0x01, sel=0x02, design=MULTI),
    cap("step-1-sel-ff",    step=0x01, sel=0xFF),

    meas("plain",           blocks=0x01),
    meas("small-limit",     blocks=0x01, limit=0x70),
    meas("no-terminator",   blocks=0x01, design=NO_END, limit=0x80),
    meas("guard-bias",      blocks=0x01, design=NO_END_80, limit=0x70),
    meas("guard-bias-wide", blocks=0x01, design=NO_END_80, limit=0x100),
    meas("guard-just-fires", blocks=0x01, design=LATE_END, limit=0x80),
    meas("guard-just-misses", blocks=0x01, design=LATE_END, limit=0x100),
    meas("terminator-88",   blocks=0x01,
         design=[0x01, 0x02, 0x80, 0x88, 0x03, 0x04]),
    meas("terminator-first", blocks=0x01, design=[0x80, 0x81]),
    # The reload path with the attribute bit SET reaches
    # colour_sequence_apply, whose callees do not return; only the
    # clear side of it can be a case.
    meas("reload-attr-clear", blocks=0x01, reload=0x01, attr=0x00),

    fmt("strapped",         ed9=0x02),
    fmt("unstrapped",       ed9=0x00),

    fin("redraw-e8e-clear", e8e=0x00),
    fin("redraw-e8e-set",   e8e=0x04),
    fin("attr-preset",      attr=0xFF),

    # The merge. It walks H'020422 from zero to the block count as a loop
    # variable, so the count the seeded card produces is what decides how
    # many passes it makes.
    mrg("refused",          blocks=0x00, kind=0x00),
    mrg("kind-3",           blocks=0x00, kind=0x03, valid=True),
    mrg("blocks-0-forced",  blocks=0x00, kind=0x03, valid=True),
    mrg("one-block",        blocks=0x01, valid=True),
    mrg("two-blocks",       blocks=0x02, valid=True),
    mrg("e8e-set",          blocks=0x01, e8e=0x04, valid=True),
    mrg("small-limit",      blocks=0x01, limit=0x08, valid=True),
    mrg("busy-886",         blocks=0x01, busy886=0x01, valid=True),
    mrg("busy-89E",         blocks=0x01, busy89E=0x01, valid=True),
    mrg("two-markers",      blocks=0x01, valid=True,
        card=[0x01, 0x02, 0x80, 0x81, 0x11, 0x12, 0x13, 0x14, 0x80, 0x88]),
    # The other fork: an invalid record sends the block to H'22D228.
    mrg("invalid-one",      blocks=0x01, valid=False, steps=90000000,
        card=[0x01, 0x02, 0x03, 0x04, 0x80, 0x88]),
    mrg("invalid-three",    blocks=0x01, valid=False, steps=90000000),
    mrg("invalid-two",      blocks=0x01, valid=False, steps=90000000,
        card=[0x01, 0x02, 0x80, 0x81, 0x11, 0x12, 0x13, 0x14, 0x80, 0x88]),
    mrg("invalid-e8e-set",  blocks=0x01, valid=False, e8e=0x04,
        steps=90000000),
    mrg("invalid-busy",     blocks=0x01, valid=False, busy886=0x01,
        steps=90000000),
    mrg("tight-limit",      blocks=0x01, valid=True, limit=0x14),
    mrg("mid-limit",        blocks=0x01, valid=True, limit=0x30),
    mrg("card-one-marker",  blocks=0x01,
        card=[0x01, 0x02, 0x03, 0x04, 0x80, 0x81], valid=True),
    mrg("card-empty",       blocks=0x01, card=[0x00] * 8, valid=True),
]

spec = {
  "_comment": [
    "Checks the card sequencers in app_card.c against the originals with",
    "tool/compare_routines.dart.",
    "",
    "These eight arms of request_de_dispatch are step machines: each either",
    "advances H'0203FF and returns, so the main loop comes back next pass, or",
    "clears H'0203DE and is finished. What every case here decides is the",
    "stepping and the gates -- the steps that DO something all call out to",
    "H'20E4BA, H'20E7F4, H'20E6A2, H'20E586, H'20E762, H'20E22A or H'20E616,",
    "none of which is rebuilt and none of which returns under the harness, so",
    "The callees -- H'20E4BA, H'20E7F4, H'20E6A2, H'20E586, H'20E762,",
    "H'20E22A and H'20E616 -- all DO return under the harness, so the working",
    "steps are compared too, block table and all. Only H'21CC1C and H'21CBD8,",
    "the two card writers card_format reaches, do not; those two cases",
    "replace them with a bare RTS on both images.",
    "",
    "card_merge (H'20E97E) walks H'020422 from zero to the block count the",
    "seeded card produces. Two things it reaches do not return under the",
    "harness -- everything it reaches returns once both SSRs are seeded with",
    "TDRE clear, including H'20EF18 and the H'22D228 fork, so both sides of",
    "the item-record test get cases. An earlier version of this file stubbed",
    "H'20EF18 and forced every record valid; neither was necessary, and the",
    "missing TDRE seed was the whole of the problem.",
    "",
    "  dart run ../tool/compare_routines.dart \\",
    "    EmbroideryModule/application/card_routines.json"
  ],
  "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
  "rebuiltImage": "/tmp/emb_merged.bin",
  "symbols": "EmbroideryModule/application/app.sym",
  "cases": cases,
}
open('card_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
