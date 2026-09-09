#!/usr/bin/env python3
"""Build panel_routines.json: the ten arms H'20F250 dispatches to.

Every one of them is gated, and the gates are the same three bytes over and
over -- H'FFFED9 (the board strap), H'FFFEDB (the session's ready bits) and
H'0206A6 (the card's mode bits) -- so a case is mostly a choice of those
three plus the item's kind at H'0201DF.

THE TDRE SEED IS NOT OPTIONAL. H'21006C waits on H'020886 / H'02089E while
polling H'20022A, which is a JMP into the boot ROM's serial service; that
returns at once only when SSR0 and SSR1 say the transmitter is free. Without
H'FFFFB4 and H'FFFFBC seeded clear the case simply never returns, which on
three previous occasions was misread as "the original does not return".

    cd EmbroideryModule/application && python3 gen_panel_cases.py
"""
import json

import casestub

ITEM  = 2
REC18 = 0x0201DC + 0x12 * ITEM          # H'020200
KIND  = REC18 + 3                       # H'020203

# A design at H'028F48 for design_scan_flags to walk. Two ordinary stitch
# pairs, a colour change (H'80 H'01), two more, a jump (H'80 H'03), an H'80
# H'80 escape whose second byte is H'07, and the H'80 H'81 end.
# A COMMAND IS FOUR BYTES: H'80, the code, and two more. Every arm of the
# escape table advances three from the code byte, and the H'80 that got it
# there advanced one -- so a design whose commands are five bytes long walks
# off the pairs and every later flag is decided by the misalignment instead
# of by the command. That is what an earlier version of this file did, and
# it left the H'01-versus-H'04 distinction undecided.
DESIGN = [0x05, 0x03, 0xFB, 0xFE,
          0x80, 0x01, 0x11, 0x12,
          0x02, 0x02, 0x04, 0x04, 0x06, 0x06,
          0x80, 0x03, 0x21, 0x22,
          0x80, 0x80, 0x07, 0x31,
          0x0A, 0x0A, 0x0C, 0x0C,
          0x80, 0x81]

def seeds(ed9=0x00, edb=0x00, a6=0x00, kind=0x00, tick=0x20, a1=0x00, a3=0x00,
          a7=0x01, aa=0x00, attr=0x00, ed4=0x0000, ed8=0x00, ed2=0x00,
          ed3=0x00, p7=0xC0, sw=0x00, last=0x00, seen=0x00, a5a7=0x00,
          a5a8=0x00, busy=0x00, mask=0x00000000, start=0x00, start2=None,
          banks=0x03,
          limit=len(DESIGN), design=None, design_at=None, thumbs=0,
          pages=0x0000, stub_ca22=False, f44=0x5A5A5A5A, ab=0x02):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    # The transmitter idle, so H'20022A returns instead of spinning forever.
    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00)

    b(0xFFFED9, ed9); b(0xFFFEDB, edb); b(0xFFFED8, ed8)
    b(0xFFFED2, ed2); b(0xFFFED3, ed3)
    w(0xFFFED4, ed4)
    b(0xFFFEDC, 0x5A); b(0xFFFEDE, 0x5A)
    b(0xFFFDB2, 0x5A); b(0xFFFDB3, 0x5A); b(0xFFFDB5, 0x5A)
    b(0xFFFDB8, 0x5A); b(0xFFFDBC, 0x5A)
    b(0xFFFFD7, p7)                     # the panel switch, P7DR

    b(0x020422, ITEM)
    b(REC18 + 0, 0x05)                  # the design index
    b(REC18 + 1, 0x07)
    b(KIND,      kind)
    b(REC18 + 5, 0x09)
    b(0x0208EC, tick)                   # tick_counter_get answers this
    w(0x021CC0, 0x5A5A)                 # store_word_21CC0 writes here

    # The two windows have SEPARATE start indices -- H'0206AC for the
    # c00000 half and H'0206A0 for the 280000 half -- so they are seeded
    # apart. Seeding them equal, which an earlier version did, left "which
    # index does this half skip by" undecided.
    b(0x0206AC, start); b(0x0206A0, start if start2 is None else start2)
    b(0x0206A1, a1); b(0x0206A2, 0x05); b(0x0206A3, a3)
    b(0x0206A4, 0x5A); b(0x0206A6, a6); b(0x0206A7, a7)
    b(0x0206A8, 0x00); b(0x0206AA, aa); b(0x0206AB, ab)
    # The two bitmaps hold DIFFERENT masks -- H'0206B0 the given one and
    # H'0206B4 its complement -- so which one H'0206A7 bit 0 selects is
    # decided by the slots the stub records. With the same mask in both,
    # reading the wrong one would look identical.
    # The bitmap THIS CASE'S WINDOW reads gets the mask it asked for, and
    # the other holds the complement, so which one H'0206A7 bit 0 selects is
    # still decided. Handing the complement to the window in use, which an
    # earlier version did, turned a one-slot mask into thirty-one slots of
    # 64K erase apiece.
    if a7 & 1:
        l(0x0206B4, mask); l(0x0206B0, mask ^ 0xFFFFFFFF)
    else:
        l(0x0206B0, mask); l(0x0206B4, mask ^ 0xFFFFFFFF)

    b(0x020878, sw); b(0x020879, last); b(0x02087A, seen)
    b(0x020886, busy); b(0x02089E, 0x00)
    b(0x020889, 0x5A); b(0x02088A, 0x5A)
    b(0x0205A7, a5a7); b(0x0205A8, a5a8)
    b(0x020439, 0x5A)
    b(0x02445F, 0x00)                   # card_pass_gate's busy byte
    w(0x020582, 0x1234); w(0x020584, 0x5678)
    b(0x028245, 0x3C)
    for i in range(0x20):
        b(0x02409C + i, 0xA0 + i)       # the per-slot colour table
        b(0x028E96 + i, 0x60 + i)       # the size table panel_refresh reads
    for i in range(0x08):
        b(0x0240B8 + i, attr if i == 0x05 else 0x5A)
    b(0x024080, 0x5A); b(0x024081, 0x5A)
    b(0x024481, 0x5A); b(0x024482, 0x5A); b(0x024483, 0x5A)
    for i in range(0x14):
        b(0x024486 + i, 0x5A)
    w(0x028ED0, 0x1111); w(0x028F08, 0x2222); w(0x028E98, 0x3333)
    b(0x0282AE, 0x5A); b(0x0282AF, 0x5A)
    b(0x0282B0, 0x03)                   # the slot panel_card_status reads
    l(0x028F44, f44)
    l(0x02076C, limit)
    l(0x020768, 0x40)

    # Two per-slot bank tables holding DIFFERENT banks, so a reconstruction
    # that reads the wrong one lands on a different page of the card.
    #
    # THE TABLES START AT H'0206B8 AND H'0206D0. H'20FF48 reads them as
    # H'0206B7 and H'0206CF indexed from one, which is the same bytes; but
    # seeding from those base-1 addresses writes H'0206B7 as well, and that
    # byte is the LOW BYTE OF THE 32-BIT SLOT BITMAP at H'0206B4. An earlier
    # version did exactly that, and card_slot_scan's cases then walked a
    # bitmap they had not asked for.
    for i in range(0x20):
        b(0x0206D0 + i, banks)
        b(0x0206B8 + i, banks + 1)

    data = DESIGN if design is None else design
    at = 0x028F48 if design_at is None else design_at
    for i in range(len(data)):
        b(at + i, data[i])

    # Thumbnails for card_thumbnails to find: each page ends H'80 H'81 a few
    # bytes in, and the byte after encodes the page, so copying from the
    # wrong bank shows up in H'02452E.
    if thumbs:
        for base in (0x00C00000, 0x00280000):
            for page in (banks, banks + 1):
                a = base + (page << 16)
                for i in range(0x40):
                    b(a + i, 0x11 if i < 4 else (0x80 + page))
                b(a + 4, 0x80); b(a + 5, 0x81)
        for i in range(0x300):
            b(0x02452E + i, 0x5A)
    w(0x021CC0, pages)

    # H'20D77C, the routine card_slot_scan calls for every set bit, CANNOT
    # RUN UNDER THE HARNESS: it clears 64K at H'04D2D0 and then flash-
    # programs those 64K into the slot's card page, and the per-word status
    # poll in the RAM driver at H'021E6C waits for a bit 7 the dump's card
    # window never raises. Sixty million steps is not enough; it is a hang,
    # not a slow case.
    #
    # THE STUB USED TO SIT AT H'20D77C ITSELF. That stopped working the
    # moment H'20D77C became C: the original kept hitting the stub while the
    # rebuild called its own code -- the same trap that had already broken
    # the stub at H'20D6DE one level up. It now sits at H'21CC1C, the flash
    # driver's loader, which is native in both images and is where the hang
    # actually is, so it will not rot again the same way.
    #
    # It keeps a running sum of (page + source) in H'0204F4 and a call count
    # in H'0204F1 -- the same fifty-eight bytes gen_leaves_cases.py sets out
    # -- so which slots were written is still compared, and inverting the
    # 32-entry bound still fails cases.
    if stub_ca22:
        casestub.seed_into(b)
    return s

ARMS = [
    ("panel_card_status",  "H'20FF48", "_panel_card_status"),
    ("panel_refresh",      "H'2101B8", "_panel_refresh"),
    ("panel_progress",     "H'21006C", "_panel_progress"),
    ("panel_ready_status", "H'20FD70", "_panel_ready_status"),
    ("panel_enter_edit",   "H'20FA4C", "_panel_enter_edit"),
    ("panel_restore_kind", "H'20FCAA", "_panel_restore_kind"),
    ("card_slot_scan",     "H'20D6DE", "_card_slot_scan"),
    ("panel_state_update", "H'21042C", "_panel_state_update"),
]
ADDR = dict((n, (a, s)) for n, a, s in ARMS)

# panel_state_update ANSWERS 1 WHEN THE SWITCH MOVED, and main_dispatch uses
# that to raise H'FFFDB3. Its cases named no result register until the call
# site was switched over, so the answer went unchecked for four turns.
RESULT = {"panel_state_update": "r6l"}

def case(routine, name, steps=None, **kw):
    addr, sym = ADDR[routine]
    c = {"name": routine + "/" + name, "seed": seeds(**kw),
         "original": {"addr": addr},
         "rebuilt":  {"symbol": sym}}
    if routine in RESULT:
        c["original"]["result"] = RESULT[routine]
        c["rebuilt"]["result"] = "r0l"
    if steps:
        c["steps"] = steps
    return c

def rcase(routine, addr, sym, name, **kw):
    """For the two that answer in R6L."""
    return {"name": routine + "/" + name, "seed": seeds(**kw),
            "original": {"addr": addr, "result": "er6l"},
            "rebuilt":  {"symbol": sym, "result": "er0l"}}

cases = []

# ---- H'21042C: the panel switch, and what changed ---------------------
# P7DR's top two bits are the switch. H'C0 is "no panel" and H'00 "panel
# present"; anything between leaves H'FFFDB2 alone, which is why the
# half-set cases matter.
for nm, p7 in (("switch-off", 0xC0), ("switch-on", 0x00),
               ("switch-half-40", 0x40), ("switch-half-80", 0x80)):
    cases.append(case("panel_state_update", nm, p7=p7, sw=0x5A))
cases += [
    case("panel_state_update", "switch-unchanged-off", p7=0xC0, sw=0x00),
    case("panel_state_update", "switch-unchanged-on",  p7=0x00, sw=0x01),
    # The switch settled: now the item's kind is what may have moved.
    case("panel_state_update", "kind-same",     p7=0x00, sw=0x01, kind=0x01,
         last=0x01),
    case("panel_state_update", "kind-to-1",     p7=0x00, sw=0x01, kind=0x01,
         last=0x00),
    case("panel_state_update", "kind-to-0",     p7=0x00, sw=0x01, kind=0x00,
         last=0x03),
    case("panel_state_update", "kind-to-4",     p7=0x00, sw=0x01, kind=0x04,
         last=0x00),
    # Kind 1 with the strap set walks the H'0206A6 tests: bit 3 clear and
    # bit 6 set is the branch that either clears the edit bits or, with too
    # few passes, drops the kind back to zero.
    case("panel_state_update", "kind1-settle-passes", p7=0x00, sw=0x01,
         kind=0x01, last=0x00, ed9=0x02, a6=0x40, aa=0x02),
    case("panel_state_update", "kind1-settle-editing", p7=0x00, sw=0x01,
         kind=0x01, last=0x00, ed9=0x02, a6=0x50, aa=0x00),
    case("panel_state_update", "kind1-unsettled",  p7=0x00, sw=0x01,
         kind=0x01, last=0x00, ed9=0x02, a6=0x40, aa=0x00),
    # The switch-moved tail: four separate quiet-machine tests, each of which
    # can set H'0205A7, and all of which need H'02087A non-zero.
    case("panel_state_update", "quiet-bit0",  p7=0x00, sw=0x5A, ed8=0x01,
         seen=0x01),
    case("panel_state_update", "quiet-bit1",  p7=0x00, sw=0x5A, ed8=0x02,
         seen=0x01),
    case("panel_state_update", "quiet-bit5",  p7=0x00, sw=0x5A, ed8=0x20,
         seen=0x01),
    case("panel_state_update", "quiet-busy",  p7=0x00, sw=0x5A, busy=0x01,
         seen=0x01),
    case("panel_state_update", "quiet-ed2",   p7=0x00, sw=0x5A, ed2=0x05,
         seen=0x01),
    case("panel_state_update", "quiet-ed3",   p7=0x00, sw=0x5A, ed3=0x05,
         seen=0x01),
    case("panel_state_update", "quiet-a5a8",  p7=0x00, sw=0x5A, a5a8=0x01,
         seen=0x01),
    case("panel_state_update", "quiet-unseen", p7=0x00, sw=0x5A, ed8=0x21,
         seen=0x00),
    case("panel_state_update", "kind1-switch-moved", p7=0x00, sw=0x5A,
         kind=0x01, ed9=0x01, edb=0x04),
    case("panel_state_update", "off-strapped-mode8", p7=0xC0, sw=0x5A,
         ed9=0x02, a6=0x08),
    case("panel_state_update", "off-strapped-edit",  p7=0xC0, sw=0x5A,
         ed9=0x02, a6=0x10),
    case("panel_state_update", "off-strapped-idle",  p7=0xC0, sw=0x5A,
         ed9=0x02, a6=0x00),
]

# ---- H'20D6DE: walk the card's occupied-slot bitmap -------------------
for nm, kw in (("empty",        dict(mask=0x00000000)),
               ("all-set",      dict(mask=0xFFFFFFFF)),
               ("top-bit",      dict(mask=0x80000000)),
               ("bottom-bit",   dict(mask=0x00000001)),
               ("alternating",  dict(mask=0xAAAAAAAA)),
               ("start-4",      dict(mask=0xFFFFFFFF, start=0x04)),
               ("start-past",   dict(mask=0xFFFFFFFF, start=0x30)),
               ("window-280000", dict(mask=0xAAAAAAAA, a7=0x00)),
               ("window-280000-start", dict(mask=0xFFFFFFFF, a7=0x00,
                                            start=0x06)),
               # H'0206A6 bit 2 keeps the card-detect probe out of the
               # way, as two panel_refresh cases do -- H'20D77C ends by
               # calling settings_bringup, which would otherwise hand
               # H'21CC1C a stack address and put it in the same sum.
               #
               # With H'21CC1C stubbed (see seeds) a taken slot is
               # cheap, and these decide the 32-entry bound, the 24-entry
               # bound of the other window, which of the two bitmaps is
               # read, and where H'0206AC / H'0206A0 start it.
               ("live-all",     dict(mask=0xFFFFFFFF, ed9=0x02, start=0x01,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-slot-31", dict(mask=0x00000001, ed9=0x02, start=0x01,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-slot-24", dict(mask=0x00000080, ed9=0x02, start=0x01,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-slot-23", dict(mask=0x00000100, ed9=0x02, start=0x01,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-slot-8",  dict(mask=0x00800000, ed9=0x02, start=0x01,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-slot-0",  dict(mask=0x80000000, ed9=0x02, start=0x00,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-start-4", dict(mask=0xFFFFFFFF, ed9=0x02, start=0x04,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-start-16", dict(mask=0xFFFFFFFF, ed9=0x02, start=0x10,
                                      stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-skipped-by-start",
                                dict(mask=0x80000000, ed9=0x02, start=0x04,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-280000-all",
                                dict(mask=0xFFFFFFFF, ed9=0x02, start=0x01,
                                     a7=0x00, stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-280000-slot-23",
                                dict(mask=0x00000100, ed9=0x02, start=0x01,
                                     a7=0x00, stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-280000-slot-31-out",
                                dict(mask=0x00000001, ed9=0x02, start=0x01,
                                     a7=0x00, stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-starts-differ",
                                dict(mask=0xFFFFFFFF, ed9=0x02, start=0x02,
                                     start2=0x09, stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-starts-differ-280000",
                                dict(mask=0xFFFFFFFF, ed9=0x02, start=0x02,
                                     start2=0x09, a7=0x00, stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-starts-differ-swapped",
                                dict(mask=0xAAAAAAAA, ed9=0x02, start=0x0B,
                                     start2=0x01, stub_ca22=True, a6=0x04,
                                     steps=60000000)),
               ("live-different-bitmaps",
                                dict(mask=0xF0F0F0F0, ed9=0x02, start=0x01,
                                     stub_ca22=True, a6=0x04,
                                     steps=60000000))):
    cases.append(case("card_slot_scan", nm, **kw))

# ---- H'20809C: walk the design and summarise it -----------------------
def dcase(name, design, limit=None, **kw):
    n = len(design) if limit is None else limit
    return rcase("design_scan_flags", "H'20809C", "_design_scan_flags", name,
                 design=design, limit=n, **kw)

STITCH = [0x01, 0x02]
cases += [
    dcase("full",            DESIGN),
    dcase("end-at-once",     [0x80, 0x81]),
    dcase("long-run",        STITCH * 20 + [0x80, 0x81]),
    dcase("short-run",       STITCH * 3 + [0x80, 0x81]),
    dcase("run-exactly-10",  STITCH * 10 + [0x80, 0x81]),
    dcase("run-exactly-11",  STITCH * 11 + [0x80, 0x81]),
    dcase("colour-01",       STITCH * 12 + [0x80, 0x01, 1, 2] +
                             STITCH * 3 + [0x80, 0x81]),
    dcase("colour-04-no-reset", STITCH * 12 + [0x80, 0x04, 1, 2] +
                             STITCH * 3 + [0x80, 0x81]),
    dcase("jump-03",         STITCH * 12 + [0x80, 0x03, 1, 2] +
                             STITCH * 3 + [0x80, 0x81]),
    dcase("jump-02-no-reset", STITCH * 12 + [0x80, 0x02, 1, 2] +
                             STITCH * 3 + [0x80, 0x81]),
    dcase("jump-0f",         [0x80, 0x0F, 1, 2, 0x80, 0x81]),
    dcase("jump-0e",         [0x80, 0x0E, 1, 2, 0x80, 0x81]),
    dcase("escape-07",       [0x80, 0x80, 0x07, 1, 0x80, 0x81]),
    dcase("escape-not-07",   [0x80, 0x80, 0x09, 1, 0x80, 0x81]),
    dcase("unknown-command", [0x80, 0x40, 1, 2, 0x80, 0x81]),
    dcase("unknown-83",      [0x80, 0x83, 1, 2, 0x80, 0x81]),
    dcase("runs-past-limit", STITCH * 20,           limit=0x30),
    # The bound is "at > end", not ">=", so a walk that lands exactly on
    # H'02076C + H'028F48 takes one more pair. Stitches step by two, so an
    # even limit lands on it and an odd one does not.
    # -- and it only decides anything when the byte AT the bound is the
    # terminator, because the out-of-range exit ignores the run counter:
    # with ">" the walk reads that H'80 H'81 and answers 1, with ">=" it
    # gives up one pair early and answers 0.
    dcase("bound-terminator-at", STITCH * 8 + [0x80, 0x81],  limit=0x10),
    dcase("bound-terminator-past", STITCH * 8 + [0x80, 0x81], limit=0x0F),
    dcase("bound-exact",     STITCH * 20,           limit=0x10),
    dcase("bound-one-over",  STITCH * 20,           limit=0x11),
    dcase("limit-zero",      DESIGN,                limit=0),
    dcase("limit-2",         DESIGN,                limit=2),
    dcase("every-flag",      STITCH * 3 + [0x80, 0x01, 1, 2] +
                             [0x80, 0x03, 1, 2] +
                             [0x80, 0x80, 0x09, 1] + [0x80, 0x81]),
]

# ---- H'21006C: the two progress bytes ---------------------------------
for nm, kw in (("plain",          dict(ed9=0x00)),
               ("strap0-ready",   dict(ed9=0x01, edb=0x02)),
               ("strap0-not-ready", dict(ed9=0x01, edb=0x00)),
               ("strap1-mode8-kind1", dict(ed9=0x02, a6=0x08, kind=0x01,
                                           edb=0x04)),
               ("strap1-mode8-other", dict(ed9=0x02, a6=0x08, kind=0x03,
                                           edb=0x04, a3=0x07)),
               ("strap1-idle-kind1", dict(ed9=0x02, a6=0x00, kind=0x01,
                                          edb=0x04)),
               ("strap1-idle-other", dict(ed9=0x02, a6=0x00, kind=0x03,
                                          a3=0x09)),
               ("both-straps",    dict(ed9=0x03, a6=0x08, kind=0x01,
                                       edb=0x04)),
               ("tick-0",         dict(ed9=0x01, edb=0x02, tick=0x00)),
               ("tick-ff",        dict(ed9=0x01, edb=0x02, tick=0xFF))):
    cases.append(case("panel_progress", nm, **kw))

# ---- H'20FF48: the card's slot count and its warning bit ---------------
for nm, kw in (("no-strap",       dict(ed9=0x00)),
               ("gate-shut",      dict(ed9=0x01, edb=0x00)),
               ("kind1",          dict(ed9=0x01, edb=0x04, kind=0x01)),
               ("kind1-tick-late", dict(ed9=0x01, edb=0x04, kind=0x01,
                                        tick=0x40)),
               ("kind1-tick-early", dict(ed9=0x01, edb=0x04, kind=0x01,
                                         tick=0x02)),
               ("other-window-c", dict(ed9=0x02, edb=0x04, kind=0x03,
                                       a7=0x01, a1=0x09, a3=0x05)),
               ("other-window-2", dict(ed9=0x02, edb=0x04, kind=0x03,
                                       a7=0x00, a1=0x09, a3=0x05)),
               ("count-at-cap",   dict(ed9=0x02, edb=0x04, kind=0x03,
                                       a1=0x09, a3=0x0F)),
               ("count-low",      dict(ed9=0x02, edb=0x04, kind=0x03,
                                       a1=0x09, a3=0x00)),
               ("a1-below-ab",    dict(ed9=0x02, edb=0x04, kind=0x03,
                                       a1=0x00, a3=0x05)),
               # equal, which is the case the strict test decides
               ("a1-equals-ab",   dict(ed9=0x02, edb=0x04, kind=0x03,
                                       a1=0x02, ab=0x02, a3=0x05)),
               ("a1-one-above-ab", dict(ed9=0x02, edb=0x04, kind=0x03,
                                        a1=0x03, ab=0x02, a3=0x05))):
    cases.append(case("panel_card_status", nm, **kw))

# ---- H'20FD70: is the machine ready to sew? ---------------------------
for nm, kw in (("strap0-ready",   dict(ed9=0x00, edb=0x04)),
               ("strap0-refused", dict(ed9=0x00, edb=0x00)),
               ("strap1-mode8-kind1", dict(ed9=0x02, a6=0x08, kind=0x01,
                                           edb=0x04)),
               ("strap1-mode8-other", dict(ed9=0x02, a6=0x08, kind=0x03,
                                           edb=0x04)),
               ("strap1-mode8-shut",  dict(ed9=0x02, a6=0x08, kind=0x01,
                                           edb=0x00)),
               ("strap1-idle-kind1", dict(ed9=0x02, a6=0x00, kind=0x01,
                                          edb=0x04)),
               ("strap1-idle-other", dict(ed9=0x02, a6=0x00, kind=0x03,
                                          edb=0x04)),
               # H'210776, which runs first, REWRITES H'FFFEDB from the
               # item's kind, and only kind 4 leaves bit 2 set. Without
               # these the ready answer was never read at all and the H'64
               # stand-in was never written.
               ("kind4-strap0",  dict(ed9=0x00, kind=0x04)),
               ("kind4-strap1",  dict(ed9=0x02, kind=0x04, a6=0x08)),
               ("kind4-idle",    dict(ed9=0x02, kind=0x04, a6=0x00)),
               # H'2193E4 measures the design against the hoop, and
               # H'028F44 is one of the terms: seeded large it always
               # answers no, so one case seeds it clear to get a yes.
               ("kind4-fits",    dict(ed9=0x00, kind=0x04, f44=0x00000000)),
               ("kind4-fits-strap1",
                                 dict(ed9=0x02, kind=0x04, a6=0x08,
                                      f44=0x00000000))):
    cases.append(case("panel_ready_status", nm, **kw))

# ---- H'20FA4C: start editing ------------------------------------------
for nm, kw in (("strap0-kind1",    dict(ed9=0x00, kind=0x01, edb=0x04)),
               ("strap0-kind1-shut", dict(ed9=0x00, kind=0x01, edb=0x00)),
               ("strap0-other",    dict(ed9=0x00, kind=0x03, edb=0x04,
                                        p7=0x00)),
               ("strap0-other-shut", dict(ed9=0x00, kind=0x03, edb=0x00,
                                          p7=0x00)),
               ("strap1-mode8-kind1", dict(ed9=0x02, a6=0x08, kind=0x01,
                                           edb=0x04)),
               ("strap1-mode8-other", dict(ed9=0x02, a6=0x08, kind=0x03,
                                           edb=0x04, a3=0x05, p7=0x00)),
               ("strap1-mode8-count-cap", dict(ed9=0x02, a6=0x08, kind=0x03,
                                               edb=0x04, a3=0x20, p7=0x00)),
               # H'0206A3 either side of the H'0F the gate compares against
               ("strap1-mode8-count-14", dict(ed9=0x02, a6=0x08, kind=0x03,
                                              edb=0x04, a3=0x0E, p7=0x00)),
               ("strap1-mode8-count-15", dict(ed9=0x02, a6=0x08, kind=0x03,
                                              edb=0x04, a3=0x0F, p7=0x00)),
               ("strap1-idle-hold", dict(ed9=0x02, a6=0x00, kind=0x03,
                                         edb=0x44, p7=0x00)),
               # bit 6 set on entry, so the clear at the top is visible.
               ("bit6-set",       dict(ed9=0x00, a6=0x40, kind=0x01,
                                       edb=0x04)),
               ("bit6-set-strap1", dict(ed9=0x02, a6=0x48, kind=0x01,
                                        edb=0x04)),
               ("strap1-idle-fall", dict(ed9=0x02, a6=0x00, kind=0x03,
                                         edb=0x04, p7=0x00, a3=0x03,
                                         thumbs=1))):
    cases.append(case("panel_enter_edit", nm, **kw))

# ---- H'20FCAA: put a saved kind back ----------------------------------
# H'FFFDBC is what it restores, and the routine branches on it after the
# write, so it is seeded through the item's kind byte's own value.
for nm, kw in (("restore-0",  dict(kind=0x00, edb=0x02, p7=0x00)),
               ("restore-0-shut", dict(kind=0x00, edb=0x00, p7=0x00)),
               ("restore-1",  dict(kind=0x01, edb=0x02, ed9=0x02, p7=0x00)),
               ("restore-1-shut", dict(kind=0x01, edb=0x00, ed9=0x02,
                                       p7=0x00)),
               ("restore-1-strap0", dict(kind=0x01, edb=0x02, ed9=0x00,
                                         p7=0x00)),
               ("restore-4",  dict(kind=0x04, edb=0x02, ed9=0x02, p7=0x00))):
    cases.append(case("panel_restore_kind", nm, **kw))

# ---- H'2101B8: redraw the item, keeping a rollback copy ----------------
for nm, kw in (("no-strap",      dict(ed9=0x00)),
               ("gate-shut",     dict(ed9=0x01, edb=0x00)),
               ("strap0-open",   dict(ed9=0x01, edb=0x08)),
               ("strap0-attr",   dict(ed9=0x01, edb=0x08, attr=0x01)),
               ("strap1-kind1",  dict(ed9=0x02, edb=0x0C, kind=0x01)),
               # H'0206A6 bit 2 is the "the card has already been looked
               # at" latch, and H'20B5F6 tests it before running the
               # card-detect probe. Without it these two reach H'20D876,
               # which writes H'1234AC into a four-byte STACK
               # temporary and then programs 64K starting at that
               # temporary's address into the flash window at H'DF0000 --
               # 65532 bytes of whatever the stack happened to hold. The
               # original's stack history and a C reconstruction's cannot
               # agree, and the probe's own answer (the read-back at
               # H'20D8CE) is unaffected, so the two cases that reach it
               # latch it instead. Everything else on the path is compared.
               ("strap1-other",  dict(ed9=0x02, edb=0x08, kind=0x03,
                                      a1=0x09, a3=0x05, a6=0x04)),
               ("strap1-other-count", dict(ed9=0x02, edb=0x08, kind=0x03,
                                           a1=0x09, a3=0x20)),
               ("strap1-other-ab", dict(ed9=0x02, edb=0x08, kind=0x03,
                                        a1=0x00, a3=0x05, a6=0x04)),
               ("tick-late",     dict(ed9=0x01, edb=0x08, tick=0x40)),
               ("redraw-flag",   dict(ed9=0x41, edb=0x08))):
    cases.append(case("panel_refresh", nm, **kw))

# ---- H'20CD84: read up to fifteen slot thumbnails ----------------------
def tcase(name, **kw):
    kw.setdefault("thumbs", 1)
    kw.setdefault("kind", 0x04)
    kw.setdefault("ed9", 0x02)
    return rcase("card_thumbnails", "H'20CD84", "_card_thumbnails", name, **kw)

cases += [
    tcase("no-strap",     ed9=0x00),
    tcase("wrong-kind",   kind=0x01),
    tcase("count-0-idle", a3=0x00, a6=0x10),
    tcase("count-0-mode8", a3=0x00, a6=0x18),
    tcase("count-0-neither", a3=0x00, a6=0x00),
    tcase("count-1",      a3=0x01),
    tcase("count-3",      a3=0x03),
    tcase("count-15",     a3=0x0F),
    tcase("count-16-caps", a3=0x10),
    tcase("count-26",     a3=0x1A),
    tcase("count-27-refused", a3=0x1B),
    tcase("count-40-refused", a3=0x28),
    tcase("window-280000", a3=0x03, a7=0x00),
    tcase("banked",       a3=0x02, banks=0x07),
]

spec = {
    "_comment": [
        "The ten arms request_dd_dispatch (H'20F250) hands a panel request to.",
        "Generated by gen_panel_cases.py; edit that, not this.",
        "",
        "Eight of them answer nothing and are compared on the bytes they",
        "changed alone; card_thumbnails (H'20CD84) and design_scan_flags",
        "(H'20809C) answer in R6L and have that compared too.",
        "",
        "Every case seeds H'FFFFB4 and H'FFFFBC clear. H'21006C polls",
        "H'20022A -- a JMP into the boot ROM's serial service -- while it",
        "waits for H'020886 and H'02089E, and that service only returns when",
        "the two SSRs say the transmitter is free.",
        "",
        "The two per-slot bank tables (H'0206CF and H'0206B7) are seeded with",
        "DIFFERENT banks and every page the pair can name is laid down with",
        "its own page number in its bytes, so a reconstruction that reads the",
        "wrong table copies different bytes and the window cases decide",
        "something.",
        "",
        "H'0206A6 bit 2 is the card-already-looked-at latch, tested at",
        "H'20B5F6. Two panel_refresh cases set it, because the card-detect",
        "probe behind it programs 64K of STACK into the flash window at",
        "H'DF0000 from a four-byte temporary's address -- the rest of that",
        "path is still compared. See gen_panel_cases.py.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('panel_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
