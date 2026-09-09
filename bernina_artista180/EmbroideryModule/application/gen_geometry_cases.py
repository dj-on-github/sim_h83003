#!/usr/bin/env python3
"""Build geometry_routines.json: the session and geometry block.

    cd EmbroideryModule/application && python3 gen_geometry_cases.py

H'0208E0 and H'0208F2 ARE THE HOOP. Everything here sizes itself from those
two -- H'217274 answers (H'0208E0 << 16) - H'0208F2 and H'217298 walks
(that >> 8) slots -- so a case that leaves them as the dump has them asks
for a walk of half a million slots. They are seeded small in every case.

The stub over H'21CA22 is the flash driver itself; see gen_leaves_cases.py.
"""
import json

import casestub

ITEM  = 2
REC18 = 0x0201DC + 0x12 * ITEM
KIND  = REC18 + 3

STUB = [0x01, 0x00, 0x6D, 0xF5,
        0x01, 0x00, 0x6D, 0xF6,
        0x01, 0x00, 0x6F, 0x75, 0x00, 0x0C,
        0x0A, 0xE5,
        0x01, 0x00, 0x6B, 0x26, 0x00, 0x02, 0x04, 0xF4,
        0x0A, 0xD6,
        0x01, 0x00, 0x6B, 0xA6, 0x00, 0x02, 0x04, 0xF4,
        0x6A, 0x26, 0x00, 0x02, 0x04, 0xF1,
        0x0A, 0x06,
        0x6A, 0xA6, 0x00, 0x02, 0x04, 0xF1,
        0x01, 0x00, 0x6D, 0x76,
        0x01, 0x00, 0x6D, 0x75,
        0x54, 0x70]

DESIGN = [0x05, 0x03, 0xFB, 0xFE,
          0x80, 0x01, 0x11, 0x12,
          0x02, 0x02, 0x04, 0x04,
          0x80, 0x81,
          0x21, 0x22, 0x23, 0x24, 0x25, 0x26]

def seeds(e0=0x00, f2=0xFFFFFC00, ccc=0x0000, bitmap=0x5555, cc0=0x0000,
          ticks=0x04, mode=0x00, w=0x06, h=0x05, kind=0x00, a3=0x03,
          a2=0x00, a6=0x04, a7=0x01, busy=0x00, ed9=0x02, hdrlen=0x0040,
          cb4=0x00250000, cb0=0x00000100, ee=0x00000080, f2b=None,
          tail=0x0006, dd2=0x00001234, name=b"CARD\x00", pal=0x11,
          pal2=0x11, keep=0x00, stub=False, design=None, term=None,
          dd6=0x0001, d14=0x00, d13=0x00, b96=None, cardpg=True):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w16(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)        # the transmitter idle
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00)
    b(0xFFFFD2, 0x00); b(0xFFFFD7, 0x00)
    b(0xFFFED9, ed9); b(0xFFFEDB, 0x00)
    w16(0xFFFED4, 0x0000)

    # The hoop. H'217274 is (e0 << 16) - f2 and H'217298 walks that >> 8
    # slots, so these decide how much work every case here does.
    b(0x0208E0, e0); l(0x0208F2, f2)
    l(0x020904, (bitmap << 16) | bitmap)
    l(0x020908, (bitmap << 16) | bitmap)
    w16(0x021CCC, ccc)
    w16(0x021CC0, cc0)
    b(0x0208EC, ticks); b(0x0208BE, 0x5A); b(0x0208DF, busy)
    l(0x0208EE, ee)

    b(0x020422, ITEM)
    b(REC18 + 0, 0x05); b(REC18 + 1, 0x07); b(KIND, kind); b(REC18 + 5, 0x09)

    b(0x0206A0, 0x01); b(0x0206A1, 0x10); b(0x0206A2, a2); b(0x0206A3, a3)
    b(0x0206A4, 0x00); b(0x0206A6, a6); b(0x0206A7, a7); b(0x0206A8, 0x00)
    b(0x0206AB, 0x04); b(0x0206AC, 0x01)
    for i in range(0x20):
        b(0x0206D0 + i, 0x03)
        b(0x0206B8 + i, 0x04)

    l(0x021CB4, cb4); l(0x021CB0, cb0); l(0x021CAC, 0x5A5A5A5A)
    l(0x021CB8, 0x00200000)
    w16(0x021CC4, 0x0001); w16(0x021CC8, 0x0001); w16(0x021CCA, 0x0001)
    # H'021DD7 IS THE LOW BYTE OF THE H'021DD6 WORD -- H'21966A reads it
    # as a byte and H'216C0C reads the pair as a word. Seeding the byte
    # after the word, which an earlier version did, left every case on
    # H'021DD6 == 0 and the DMAC path unreachable.
    w16(0x021DD6, dd6)
    # The DMAC. H'216C0C programs it when H'021DD6 is 2, and waits for
    # H'FFFF27 bit 7 first -- clear, so it goes straight through. The
    # H'021DD6 == 1 path writes nothing the harness can see, so it is
    # the DMAC address registers that decide where a block was aimed.
    b(0xFFFF27, 0x00); b(0xFFFF2F, 0x00)
    for i in range(0x10):
        b(0xFFFF20 + i, 0x5A)
    l(0x021DD2, dd2); l(0x021DCA, 0x5A5A5A5A); w16(0x021DCE, 0x5A5A)

    # The card header the reader validates, at the card window.
    w16(cb4, hdrlen)
    for i in range(0x40):
        b(cb4 + 2 + i, 0x40 + i)
    for i in range(0x0448 + 0x10):
        pass
    w16(0x0208BC, hdrlen)
    for i in range(0x30):
        b(0x0208BF + i, 0x70 + i)
    for i in range(0x0C):
        b(0x0208F6 + i, name[i] if i < len(name) else 0xEE)

    # The descriptor, and the two tables the palette moves between.
    for i in range(0x60):
        b(0x020D04 + i, 0x5A)
    l(0x020D06, 0x00000010); l(0x020D0A, 0x00000020); l(0x020D0E, 0x00000030)
    b(0x020D12, 0x08); b(0x020D13, d13); b(0x020D14, d14)
    b(0x020D46, w); b(0x020D47, h); b(0x020D48, mode)
    for i in range(0x20):
        b(0x020D22 + i, pal + i)
    for i in range(0x28):
        b(0x021B8A + i, 0x90 + i)
    # page_verify and page_read COPY H'021B8A IN FROM THE CARD before they
    # look at it, so seeding H'021B8A decides nothing -- the twenty bytes at
    # the page address are what it reads. H'021B96 is twelve bytes in.
    # H'2169F6 accepts a pointer only at or below H'DFFFFF, so the twenty
    # bytes there are laid down as five pointers that all pass -- with
    # 0x90 + i they all failed on the FIRST one and page_verify never
    # reached the two the flags guard.
    for i in range(0x20):
        b(cb4 + 0x10 + i, (0x10 * (i & 3) + (i >> 2)) if (i & 3) else 0x00)
    if b96 is not None:
        l(cb4 + 0x10 + 12, b96)
        l(0x021B96, b96)
    for i in range(0x10):
        b(0x021BA0 + i, pal2 + i)
    for i in range(0x20):
        b(0x021ED8 + i, 0x5A)
    l(0x021EE4, 0x11121314)
    l(0x021EE8, 0x21222324)         # distinct, so an eight-byte compare shows
    # H'200600, where palette_reset takes its eight default bytes, IS CODE:
    # H'20060C, twelve bytes along, is the 32-by-32 multiply H'217298 ends
    # with. Seeding a palette over it stopped every hoop_usable case
    # returning. Left as the dump has it, which is the same on both images.

    # H'024455 runs up to H'024484, so the poison goes down FIRST and the
    # three mode bytes after it -- the other way round they are 0x5A and
    # every mode arm below picks the same one.
    for i in range(0x30):
        b(0x024455 + i, 0x5A)
    # H'02445F is inside that poison range too, and it is the card-busy byte
    # card_thumbnails_page refuses on -- seeded before the fill, every one of
    # its cases refused three instructions in.
    b(0x02445F, busy)
    b(0x024481, mode); b(0x024482, w); b(0x024483, h)
    for i in range(0x20):
        b(0x024486 + i, 0x5A)
        b(0x0240B9 + i, 0x5A)
        b(0x02409D + i, 0x5A)
    for i in range(0x80):
        b(0x0240D5 + i, 0x5A)
    for i in range(0x60):
        b(0x0244DA + i, 0xB0 + (i & 0x3F))
    for i in range(0x200):
        b(0x02452E + i, 0x30 + (i & 0x7F))
    b(0x024080, 0x5A)

    # The three blocks work_block_copy moves to, poisoned so both directions
    # are visible -- and so is one byte too many at the end of the first.
    for i in range(0x100):
        b(0x020777 + i, 0xE0 + (i & 0x1F))
    l(0x028F40, 0x00000010); l(0x028F44, tail)
    w16(0x028ED0, 0x1234); w16(0x028F08, 0x5678); b(0x028E99, 0x77)

    data = DESIGN if design is None else design
    for i in range(len(data)):
        b(0x028F48 + i, data[i])
    for i in range(len(data), len(data) + 0x20):
        b(0x028F48 + i, 0x5A)
    if term is not None:
        for i in range(0x60):
            b(0x028F48 + i, 0x33)
        b(0x028F48 + term, 0x80); b(0x028F48 + term + 1, 0x81)

    # The two card windows, with an H'80 H'81 a few bytes in. Without them
    # every card_thumbnails_page case overran its H'20000 scan and took the
    # refusal exit, and the whole tail of the routine went untested.
    if cardpg:
        for base in (0x00C00000 + (0x03 << 16), 0x00280000 + (0x04 << 16)):
            for i in range(0x300):
                b(base + i, 0x80 + (i & 0x3F) if i > 6 else 0x11)
            b(base + 4, 0x80); b(base + 5, 0x81)

    if stub:
        casestub.seed_into(b)
    return s

cases = []

def add(routine, addr, sym, names, result=None, argreg="er6"):
    for nm, kw in names:
        arg = kw.pop("arg", None)
        steps = kw.pop("steps", None)
        c = {"name": routine + "/" + nm, "seed": seeds(**kw),
             "original": {"addr": addr}, "rebuilt": {"symbol": sym}}
        if arg is not None:
            c["original"]["regs"] = {argreg: "H'%08X" % arg}
            c["rebuilt"]["regs"] = {"er0": "H'%08X" % arg}
        # The module answers in ER6 (or R6, or R6L); the reconstruction
        # answers in GCC's ER0. Without this the comparison sees only the
        # memory a routine changed -- and half of these change none, so
        # every mutant of them passed until the results were named.
        if result:
            c["original"]["result"] = result
            c["rebuilt"]["result"] = {"er6": "er0", "r6": "r0",
                                      "er6l": "er0l"}[result]
        if steps:
            c["steps"] = steps
        cases.append(c)

# ---- the two that are pure arithmetic ---------------------------------
add("hoop_capacity", "H'217274", "_hoop_capacity",
    [("small", dict(e0=0x00, f2=0xFFFFFC00)),
     ("one-page", dict(e0=0x01, f2=0x00000000)),
     ("offset", dict(e0=0x02, f2=0x00000123)),
     ("wraps", dict(e0=0x00, f2=0x00000100))], result="er6")
add("hoop_usable", "H'217298", "_hoop_usable",
    [("no-session", dict(ccc=0x0000)),
     ("session-empty", dict(ccc=0x0001, bitmap=0x0000)),
     ("session-full", dict(ccc=0x0001, bitmap=0xFFFF)),
     ("session-alternating", dict(ccc=0x0001, bitmap=0x5555)),
     ("session-alternating-2", dict(ccc=0x0001, bitmap=0xAAAA)),
     ("session-one-word", dict(ccc=0x0001, bitmap=0x0001,
                               e0=0x00, f2=0xFFFFF000)),
     ("session-large", dict(ccc=0x0001, bitmap=0x1234,
                            e0=0x00, f2=0xFFFFF000))], result="er6")

# ---- the small ones ----------------------------------------------------
add("tick_reset", "H'216CEA", "_tick_reset", [("plain", dict())])
add("region_slots_swap", "H'21CCAE", "_region_slots_swap",
    [("plain", dict())])
add("design_length", "H'2185BC", "_design_length",
    [("plain", dict(arg=0x00028F48)),
     ("terminator-first", dict(arg=0x00028F48,
                               design=[0x80, 0x81] + [0x33] * 0x10)),
     ("offset-start", dict(arg=0x00028F4C))], result="er6")
add("work_block_copy", "H'202426", "_work_block_copy",
    [("save", dict(arg=0x01)), ("restore", dict(arg=0x02)),
     ("mode-0", dict(arg=0x00)), ("mode-3", dict(arg=0x03))])
add("region_begin", "H'217B52", "_region_begin",
    [("plain", dict()), ("other-base", dict(cb4=0x00C00000, cb0=0x00001234))], result="er6")
add("region_scan_reset", "H'217C2E", "_region_scan_reset",
    [("plain", dict()), ("dmac", dict(dd6=0x0002))], result="r6")
add("session_prepare", "H'2191F4", "_session_prepare", [("plain", dict())], result="r6")
add("palette_apply", "H'218398", "_palette_apply",
    [("plain", dict()), ("other", dict(pal2=0x40))])
add("palette_reset", "H'2183F4", "_palette_reset", [("plain", dict())])
add("palette_changed", "H'21856C", "_palette_changed",
    [("differs", dict(pal=0x11)),
     ("matches", dict(pal=0x11)),
     ("first-byte", dict(pal=0x12))], result="r6")
add("descriptor_reset", "H'218E6E", "_descriptor_reset",
    [("plain", dict()), ("other-colours", dict(pal=0x60))])
add("descriptor_page_set", "H'2187A0", "_descriptor_page_set", [])
add("descriptor_seed", "H'21873E", "_descriptor_seed", [("plain", dict())], result="r6")
add("descriptor_flush", "H'218284", "_descriptor_flush", [("plain", dict())])
add("descriptor_bounds", "H'218B00", "_descriptor_bounds", [("plain", dict())], result="r6")
add("descriptor_size", "H'218BB4", "_descriptor_size",
    [("zero", dict(arg=0x0000)), ("one", dict(arg=0x0001)),
     ("two", dict(arg=0x0002))])
add("descriptor_tail", "H'218B24", "_descriptor_tail",
    [("slot-1", dict(arg=0x0001)), ("slot-2", dict(arg=0x0002)),
     ("slot-0", dict(arg=0x0000)),
     ("tail-zero-1", dict(arg=0x0001, tail=0x0000)),
     ("tail-zero-2", dict(arg=0x0002, tail=0x0000))], result="r6")
# H'2186AC's argument is ER4, not ER6: it reads nothing from ER6, and its
# fall-through answers with whatever ER4 held. See app_leaves.c's
# design_fits, which is the caller that hands it the hoop capacity there.
add("design_bitmap_bytes", "H'2186AC", "_design_bitmap_bytes",
    [("mode-00", dict(arg=0x00001111, mode=0x00)),
     ("mode-10", dict(arg=0x00001111, mode=0x10)),
     ("mode-20", dict(arg=0x00001111, mode=0x20)),
     ("mode-5A-leaks", dict(arg=0x00001111, mode=0x5A)),
     ("mode-01-leaks", dict(arg=0x00002222, mode=0x01)),
     ("mode-00-big", dict(arg=0x00001111, mode=0x00, w=0xF0, h=0xF0)),
     ("mode-20-big", dict(arg=0x00001111, mode=0x20, w=0xF0, h=0xF0))],
    result="er6", argreg="er4")
add("card_line_probe", "H'216A74", "_card_line_probe",
    [("strapped", dict(ed9=0x02)), ("not-strapped", dict(ed9=0x00))], result="r6")
add("card_flash_id", "H'21798E", "_card_flash_id", [("plain", dict())], result="r6")
add("descriptor_thumbnail", "H'218BFE", "_descriptor_thumbnail",
    [("slot-0", dict(arg=0x0000)), ("slot-1", dict(arg=0x0001)),
     ("slot-3", dict(arg=0x0003)),
     ("mode-10", dict(arg=0x0001, mode=0x10)),
     ("mode-20", dict(arg=0x0001, mode=0x20)),
     ("mode-00-big", dict(arg=0x0001, mode=0x00, w=0x20, h=0x18)),
     ("mode-10-slot-2", dict(arg=0x0002, mode=0x10))])
# There is deliberately no case for a mode byte outside H'00/H'10/H'20:
# H'218BFE's fall-through copies its CALLER'S ER3 bytes, which nothing in C
# can reproduce. See the comment on descriptor_thumbnail in app_geometry.c.

# ---- the block moves ---------------------------------------------------
add("slot_header_write", "H'217D28", "_slot_header_write",
    [("plain", dict()), ("long-header", dict(hdrlen=0x0100)),
     ("dmac", dict(dd6=0x0002)),
     ("dmac-long", dict(dd6=0x0002, hdrlen=0x0100)),
     ("dmac-base", dict(dd6=0x0002, cb4=0x00C00000))], result="r6")
add("slot_write", "H'217D54", "_slot_write",
    [("slot-0", dict(arg=0x0000)), ("slot-1", dict(arg=0x0001)),
     ("slot-7", dict(arg=0x0007)),
     ("offset", dict(arg=0x0002, ee=0x00000200)),
     # The H'021DD6 == 1 path writes nothing the harness can see. With the
     # DMAC selected the destination lands in H'FFFF28 and the length in
     # H'FFFF24, so where a slot was aimed is compared.
     ("dmac-slot-0", dict(arg=0x0000, dd6=0x0002)),
     ("dmac-slot-1", dict(arg=0x0001, dd6=0x0002)),
     ("dmac-slot-7", dict(arg=0x0007, dd6=0x0002)),
     ("dmac-offset", dict(arg=0x0002, dd6=0x0002, ee=0x00000200))],
    result="r6")
add("slot_read", "H'217E78", "_slot_read",
    [("slot-0", dict(arg=0x0000)), ("slot-1", dict(arg=0x0001)),
     ("slot-7", dict(arg=0x0007))], result="r6")
add("card_header_read", "H'217D9C", "_card_header_read",
    [("short", dict(hdrlen=0x0040)),
     ("exactly-448", dict(hdrlen=0x0448)),
     ("too-long", dict(hdrlen=0x0449)),
     ("zero", dict(hdrlen=0x0000)),
     ("long-zero", dict(hdrlen=0x0000))], result="r6")
add("page_read", "H'217ED0", "_page_read",
    [("page-0", dict(arg=0x0000)), ("page-1", dict(arg=0x0001)),
     ("page-2", dict(arg=0x0002)), ("page-3", dict(arg=0x0003)),
     ("dmac-page-0", dict(arg=0x0000, dd6=0x0002)),
     ("dmac-page-1", dict(arg=0x0001, dd6=0x0002)),
     ("dmac-page-2", dict(arg=0x0002, dd6=0x0002))], result="r6")
add("page_verify", "H'2180A8", "_page_verify",
    [("page-0", dict(arg=0x0000)), ("page-1", dict(arg=0x0001)),
     ("page-2", dict(arg=0x0002)), ("page-3", dict(arg=0x0003)),
     # the two extra pointers only get checked when their flags are set
     ("d14-set", dict(arg=0x0000, d14=0x01)),
     ("d13-set", dict(arg=0x0000, d13=0x01)),
     ("both-set", dict(arg=0x0000, d14=0x01, d13=0x01)),
     # a pointer H'2169F6 refuses, with the flag that guards it clear: the
     # only shape in which skipping the guard changes the answer
     ("d14-clear-bad", dict(arg=0x0000, d14=0x00, b96=0xFFFFFFFF)),
     ("d14-set-bad", dict(arg=0x0000, d14=0x01, b96=0xFFFFFFFF)),
     ("dmac", dict(arg=0x0000, dd6=0x0002))], result="r6")
add("slots_shift_down", "H'217F76", "_slots_shift_down",
    [("from-0", dict(arg=0x0000, ticks=0x04)),
     ("from-3", dict(arg=0x0003, ticks=0x04)),
     ("past-end", dict(arg=0x0008, ticks=0x04)),
     ("empty", dict(arg=0x0000, ticks=0x00))], result="r6")

# ---- the two big ones --------------------------------------------------
add("card_directory_load", "H'218F10", "_card_directory_load",
    [("keep-0", dict(arg=0x0000)),
     ("keep-1", dict(arg=0x0001)),
     ("no-ticks", dict(arg=0x0000, ticks=0x00)),
     ("mode-10", dict(arg=0x0000, mode=0x10)),
     ("mode-5A-refused", dict(arg=0x0000, mode=0x5A)),
     ("page-1", dict(arg=0x0000, cc0=0x0001, ticks=0x30)),
     ("short-name", dict(arg=0x0000, name=b"A\x00")),
     ("long-name", dict(arg=0x0000, name=b"ABCDEFGHIJKL")),
     # more slots than a page holds, so the clamp to twenty-seven fires
     ("clamped", dict(arg=0x0000, ticks=0x40, steps=40000000)),
     ("just-under", dict(arg=0x0000, ticks=0x1B, steps=40000000)),
     # a bitmap big enough to run into the H'3D08 the store holds
     ("fills-the-store", dict(arg=0x0000, w=0xF0, h=0xF0,
                              steps=40000000)),
     ("fills-the-store-10", dict(arg=0x0000, w=0xF0, h=0xF0, mode=0x10,
                                 steps=40000000))], result="r6")
add("card_thumbnails_page", "H'20CA2A", "_card_thumbnails_page",
    [("no-strap", dict(ed9=0x00, stub=True)),
     ("busy", dict(busy=0x01, stub=True)),
     ("wrong-kind", dict(kind=0x03, stub=True)),
     ("no-designs", dict(a3=0x00, stub=True)),
     ("first-page", dict(a3=0x03, a2=0x00, cc0=0x0000, stub=True)),
     ("first-page-more", dict(a3=0x08, a2=0x00, cc0=0x0000, stub=True)),
     ("second-page", dict(a3=0x08, a2=0x00, cc0=0x0001, stub=True)),
     ("offset-first", dict(a3=0x08, a2=0x10, cc0=0x0000, stub=True)),
     ("offset-past", dict(a3=0x08, a2=0x40, cc0=0x0000, stub=True)),
     ("window-280000", dict(a3=0x03, a7=0x00, stub=True)),
     ("mode8", dict(a3=0x03, a6=0x0C, stub=True)),
     # H'0206A2 either side of the H'1B the first test compares against,
     # and a count either side of the H'0F cap
     ("rem-1A", dict(a3=0x08, a2=0x1A, stub=True)),
     ("rem-1B", dict(a3=0x08, a2=0x1B, stub=True)),
     ("rem-1C", dict(a3=0x08, a2=0x1C, stub=True)),
     ("count-15", dict(a3=0x10, a2=0x0C, stub=True)),
     ("count-16-caps", dict(a3=0x10, a2=0x0B, stub=True)),
     ("count-17-caps", dict(a3=0x10, a2=0x0A, stub=True)),
     # H'024080 either side of the H'1C the tail clamps at
     ("total-1B", dict(a3=0x0B, a2=0x10, stub=True)),
     ("total-1C", dict(a3=0x0C, a2=0x10, stub=True)),
     ("total-1D", dict(a3=0x0D, a2=0x10, stub=True)),
     ("total-1C-mode8", dict(a3=0x0C, a2=0x10, a6=0x0C, stub=True))])

spec = {
    "_comment": [
        "The session and geometry block. Generated by",
        "gen_geometry_cases.py; edit that, not this.",
        "",
        "H'0208E0 and H'0208F2 are the hoop, and H'217298 walks one slot per",
        "H'100 of it -- left as the dump has them that is half a million",
        "slots, so every case seeds them small.",
        "",
        "The stub over H'21CA22 is the flash driver itself, not its loader:",
        "H'21CC1C is rebuilt now, and a stub at the loader would no longer",
        "be under both images. See gen_leaves_cases.py.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('geometry_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
