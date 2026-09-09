#!/usr/bin/env python3
"""Build leaves_routines.json: the leaves the panel arms call.

    cd EmbroideryModule/application && python3 gen_leaves_cases.py

TWO OF THESE WRITE FLASH AND SO CANNOT RUN. card_slot_erase (H'20D77C) and
card_design_store (H'20C094) hand a 64K page to H'21CC1C, which copies a
driver into RAM at H'021DD8 and runs it there; the driver's per-word status
poll waits for a bit the dump's card window never raises. Their cases
therefore seed a RECORDING STUB over H'21CC1C -- fifty-four bytes that save
the destination page in H'0204F4, the source in H'0204F8 and bump a call
count in H'0204F1, then return with ER5 and ER6 intact (the callers use both
across the call, so a stub that clobbered them would be worse than useless).

Which page was written, from where, and how many times is then ordinary work
RAM the comparison checks like any other -- a bare RTS would have left every
page choice undecided.
"""
import json

ITEM  = 2
REC18 = 0x0201DC + 0x12 * ITEM          # H'020200
KIND  = REC18 + 3

import casestub

DESIGN = [0x05, 0x03, 0xFB, 0xFE,
          0x80, 0x01, 0x11, 0x12,
          0x02, 0x02, 0x04, 0x04,
          0x80, 0x81,
          0x21, 0x22, 0x23, 0x24, 0x25, 0x26]     # the colour tail

def seeds(kind=0x00, ed9=0x02, edb=0x00, a6=0x00, a7=0x01, a0=0x02, a1=0x10,
          a2=0x03, a3=0x05, aab=0x04, ac=0x02, mask_c=0x00000000,
          mask_2=0x00000000, limit=len(DESIGN), tail=0x06, design=None,
          busy=0x00, cc4=0x0001, cc8=0x0001, cca=0x0001, ccc=0x0001,
          dd6=0x0001, dd7=0x03, tick=0x20, stub=False, hoop=0x00002000,
          slot_hi=0x0007, slot_hi2=0x000B, e0=0x08, f2=0x00000010,
          count=0x0A, p7=0x00, term=None, poison=False, mode481=0x00):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)        # the transmitter idle
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00)
    b(0xFFFFD7, p7)                             # P7DR: 0 = a card in the slot

    b(0xFFFED9, ed9); b(0xFFFEDB, edb)
    w(0xFFFED4, 0x0000)
    b(0xFFFEDE, 0x5A); b(0xFFFDB5, 0x5A)

    b(0x020422, ITEM)
    b(REC18 + 0, 0x05); b(REC18 + 1, 0x07); b(KIND, kind); b(REC18 + 5, 0x09)
    b(0x0208EC, tick)

    b(0x0206A0, a0); b(0x0206A1, a1); b(0x0206A2, a2); b(0x0206A3, a3)
    b(0x0206A4, 0x00); b(0x0206A6, a6); b(0x0206A7, a7)
    b(0x0206A8, 0x00); b(0x0206AB, aab); b(0x0206AC, ac)
    l(0x0206B0, mask_2); l(0x0206B4, mask_c)
    for i in range(0x20):                       # the two per-slot bank tables
        b(0x0206D0 + i, 0x03)
        b(0x0206B8 + i, 0x04)

    # The two design-number tables the store scans for its highest entry,
    # holding DIFFERENT values so reading the wrong one is visible.
    for i in range(0x20):
        w(0x020724 + 2 * i, slot_hi if i == 5 else 0x0001)
    for i in range(0x18):
        w(0x0206F4 + 2 * i, slot_hi2 if i == 4 else 0x0002)

    b(0x02445F, busy); b(0x024080, count); b(0x024081, 0x5A)
    b(0x024482, 0x09); b(0x024483, 0x3E); b(0x024481, mode481)
    w(0x021CC4, cc4); w(0x021CC8, cc8); w(0x021CCA, cca); w(0x021CCC, ccc)
    w(0x021DD6, dd6); b(0x021DD7, dd7)
    l(0x021CB4, 0x00400000); l(0x021CB8, 0x00200000)
    b(0x0208E0, e0)                             # what H'217274/H'217298 read
    l(0x0208F2, f2)
    l(0x020D06, 0x00028F48)
    b(0x020D42, 0x5A)

    l(0x02076C, limit); l(0x020768, limit)
    l(0x028F44, tail)
    l(0x02057E, 0x5A5A5A5A)
    for i in range(0x20):                       # where the tail is parked
        b(0x02043A + i, 0x5A)
    for i in range(0x40):                       # the 168-byte working block
        b(0x028E98 + i, 0x60 + i)
        b(0x020777 + i, 0xC0 + i)
    for i in range(0x40):                       # the thumbnail the store adds
        b(0x02452E + i, 0x30 + i)

    data = DESIGN if design is None else design
    for i in range(len(data)):
        b(0x028F48 + i, data[i])
    for i in range(len(data), len(data) + 0x20):
        b(0x028F48 + i, 0x5A)
    # A LONG DESIGN WITHOUT SEEDING SIXTY-FOUR THOUSAND BYTES. `term` puts
    # the H'80 H'81 at one chosen offset and lets the walk cross whatever
    # the dump already holds to reach it -- identical on both images, and
    # the offsets used here were checked to be ones the walk actually steps
    # on (a lone H'80 costs two bytes, so not every offset is visited).
    if term is not None:
        for i in range(0x60):
            b(0x028F48 + i, 0x33)       # NO terminator in the seeded head
        b(0x028F48 + term, 0x80)
        b(0x028F48 + term + 1, 0x81)

    # card_slot_erase clears 64K at H'04D2D0 before it programs it, and the
    # dump already holds zeros for most of that, so a clear that stopped
    # short would write nothing different. These four bytes -- one just past
    # a half-length clear, and three more up to the very last -- are what
    # makes the length decide anything.
    if poison:
        for a in (0x04D2D0 + 0x8000, 0x04D2D0 + 0x8001, 0x04D2D0 + 0xC000,
                  0x04D2D0 + 0xFFFF):
            b(a, 0x5A)

    # Where the stub leaves what it was asked to do.
    if stub:
        casestub.seed_into(b)
    return s

def case(name, addr, sym, result=False, arg=None, steps=None, **kw):
    c = {"name": name, "seed": seeds(**kw),
         "original": {"addr": addr}, "rebuilt": {"symbol": sym}}
    if arg is not None:
        c["original"]["regs"] = {"er6": "H'%08X" % arg}
        c["rebuilt"]["regs"] = {"er0": "H'%08X" % arg}
    if result:
        c["original"]["result"] = "er6l"
        c["rebuilt"]["result"] = "er0l"
    if steps:
        c["steps"] = steps
    return c

cases = []
def add(routine, addr, sym, names, result=False, argof=None):
    for nm, kw in names:
        a = None
        if argof is not None:
            a = kw.pop("arg")
        st = kw.pop("steps", None)
        cases.append(case(routine + "/" + nm, addr, sym, result, a, st, **kw))

# ---- the two one-line reads ------------------------------------------
add("card_present_get", "H'2193D4", "_card_present_get",
    [("set", dict(cc4=0x0001)), ("clear", dict(cc4=0x0000)),
     ("other", dict(cc4=0x1234))], result=True)
add("region_ready_get", "H'2193DC", "_region_ready_get",
    [("set", dict(cc8=0x0001)), ("clear", dict(cc8=0x0000))], result=True)

# ---- the working block ------------------------------------------------
add("work_block_save", "H'20F9FC", "_work_block_save",
    [("plain", dict()), ("other-item", dict())])
add("work_block_restore", "H'20FA08", "_work_block_restore",
    [("plain", dict()), ("tail-set", dict(tail=0x40))])

# ---- the region and the session ---------------------------------------
add("card_region_open", "H'21930A", "_card_region_open",
    [("plain", dict()), ("no-card", dict(cc4=0x0000)),
     ("slot-invalid", dict(cca=0x0000))], result=True)
add("session_close", "H'21966A", "_session_close",
    [("open", dict(ccc=0x0001, arg=0x0000)),
     ("open-arg", dict(ccc=0x0001, arg=0x0003)),
     ("closed", dict(ccc=0x0000, arg=0x0000)),
     ("closed-arg", dict(ccc=0x0002, arg=0x0007))], result=True, argof=1)
add("session_reopen", "H'219230", "_session_reopen",
    [("card-in", dict(p7=0x00)),
     ("no-card-bit6", dict(p7=0x40)),
     ("no-card-bit7", dict(p7=0x80)),
     ("no-card-both", dict(p7=0xC0)),
     ("other-pins", dict(p7=0x3F)),
     ("slot-invalid", dict(cca=0x0000)),
     ("slot-other", dict(cca=0x0002)),
     ("tick-0", dict(tick=0x00)),
     ("tick-1", dict(tick=0x01))])

# ---- the flags rewrite -------------------------------------------------
add("session_flags_set", "H'210776", "_session_flags_set",
    [("kind-4", dict(kind=0x04, edb=0xFF)),
     ("kind-4-mode8", dict(kind=0x04, edb=0xFF, a6=0x08)),
     ("kind-0", dict(kind=0x00, edb=0xFF)),
     ("kind-3", dict(kind=0x03, edb=0x00)),
     ("kind-2", dict(kind=0x02, edb=0xFF)),
     ("kind-5", dict(kind=0x05, edb=0xFF)),
     ("kind-1-no-strap", dict(kind=0x01, edb=0xFF, ed9=0x02)),
     ("kind-4-no-card", dict(kind=0x04, edb=0xFF, p7=0xC0)),
     ("kind-1-no-card", dict(kind=0x01, edb=0xFF, ed9=0x03, cc4=0x0000)),
     # H'02445F IS OVERWRITTEN BEFORE IT IS READ. session_close, which runs
     # first, copies H'021DD7 into it, so it is H'021DD7 -- not the seeded
     # H'02445F -- that picks which of the three arms runs. Seeding only
     # H'02445F, which an earlier version did, put every one of these cases
     # in the same arm.
     ("kind-1-busy-1", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x01)),
     # H'024080 either side of the H'0F that arm compares against. It is
     # H'0208EC that has to move, not H'024080: H'218F8C, inside the
     # session_close that runs first, copies H'0208EC over it.
     ("kind-1-count-14", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x01,
                              tick=0x0E)),
     ("kind-1-count-15", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x01,
                              tick=0x0F)),
     ("kind-1-count-16", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x01,
                              tick=0x10)),
     ("kind-1-busy-0-ready", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x00,
                                  cc8=0x0001)),
     ("kind-1-busy-0-unready", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x00,
                                    cc8=0x0000)),
     ("kind-1-busy-2", dict(kind=0x01, edb=0x00, ed9=0x03, dd7=0x02)),
     ("kind-1-busy-2-set", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x02)),
     ("kind-1-session-open", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x01,
                                  ccc=0x0001)),
     ("kind-1-session-shut", dict(kind=0x01, edb=0xFF, ed9=0x03, dd7=0x01,
                                  ccc=0x0000)),
     ("kind-1-busy-7", dict(kind=0x01, edb=0xFF, ed9=0x03, busy=0x07))],
    result=True)

# ---- the hoop measurements --------------------------------------------
# The hoop answers H'26B2 and the design asks for H'451 plus the tail, so
# H'2261 is the tail at which they are exactly equal -- the one value that
# decides "greater than" against "greater or equal", and the only one that
# decides the overhead constant. It found a real error the first time it
# ran: the overhead is H'20E, not the H'10E the ADD.L names, because
# H'2193F6 has already put H'01 into R5H.
add("design_fits", "H'2193E4", "_design_fits",
    [("plain", dict()), ("tail-large", dict(tail=0x4000)),
     # H'024481 PICKS AN ARM OF H'2186AC, and its fall-through -- anything
     # but H'00, H'10 or H'20 -- never assigns ER4, so it answers with the
     # CALLER'S ER4 plus seven. H'2193E4 is holding the hoop capacity there,
     # so on that arm the demand comes out as the capacity plus seven and
     # nothing ever fits. Only H'00 was seeded until these were added, and
     # the reconstruction had the leak wrong without them.
     ("mode-10", dict(mode481=0x10)),
     ("mode-20", dict(mode481=0x20)),
     ("mode-5A-leaks-er4", dict(mode481=0x5A)),
     ("mode-01-leaks-er4", dict(mode481=0x01)),
     ("mode-5A-tail", dict(mode481=0x5A, tail=0x4000)),
     ("tail-one-under", dict(tail=0x2260)),
     ("tail-exact", dict(tail=0x2261)),
     ("tail-one-over", dict(tail=0x2262)),
     ("tail-zero", dict(tail=0x0000)),
     ("long-design", dict(design=[0x01, 0x02] * 0x40 + [0x80, 0x81],
                          limit=0x82))], result=True)
# H'217274 answers (H'0208E0 << 16) - H'0208F2, so those two bytes are the
# hoop this measures against, and shrinking it below what H'217298 answers
# is what drives the percentage over a hundred -- the only way to reach the
# arm that answers ZERO for "more than full".
add("design_fill_percent", "H'219432", "_design_fill_percent",
    [("plain", dict()), ("tail-large", dict(tail=0x4000)),
     ("hoop-100", dict(e0=0x01, f2=0x0000FF00)),
     ("hoop-200", dict(e0=0x02, f2=0x0001FE00)),
     ("hoop-10", dict(e0=0x01, f2=0x0000FFF0)),
     ("hoop-half", dict(e0=0x04, f2=0x00000010)),
     ("hoop-large", dict(e0=0x40, f2=0x00000010)),
     ("session-closed", dict(ccc=0x0000)),
     ("session-closed-small", dict(ccc=0x0000, e0=0x01, f2=0x0000FF00))],
    result=True)
add("design_prepare_sew", "H'2194AC", "_design_prepare_sew",
    [("slot-invalid", dict(cca=0x0000)),
     ("no-window", dict(dd6=0x0000)),
     ("session-closed", dict(ccc=0x0000)),
     ("plain", dict()),
     ("tail-large", dict(tail=0x4000))], result=True)
add("colour_block_select", "H'21993E", "_colour_block_select",
    [("block-1", dict(arg=0x0001)),
     ("block-3", dict(arg=0x0003)),
     ("block-0", dict(arg=0x0000)),
     ("past-tick", dict(arg=0x0040)),
     ("slot-invalid", dict(arg=0x0001, cca=0x0000)),
     ("no-window", dict(arg=0x0001, dd6=0x0000))], result=True, argof=1)

# ---- the two flash writers --------------------------------------------
#
# Both end by calling settings_bringup (H'20B5BA), which unless H'0206A6
# bit 2 is set runs the card-detect probe at H'20D876 -- and that hands
# H'21CC1C the address of a four-byte STACK temporary as a 64K source. The
# stub records that source, so the case would compare two stack addresses
# that cannot agree. Setting the latch is what keeps the probe out of the
# way; the page these two choose for themselves is still recorded.
add("card_slot_erase", "H'20D77C", "_card_slot_erase",
    [("no-strap", dict(arg=0x05, ed9=0x00, stub=True, a6=0x04)),
     ("a0-zero", dict(arg=0x05, a0=0x00, stub=True, a6=0x04)),
     ("below-ac", dict(arg=0x01, ac=0x02, stub=True, a6=0x04)),
     ("at-ac", dict(arg=0x02, ac=0x02, stub=True, a6=0x04)),
     ("at-ac-poisoned", dict(arg=0x02, ac=0x02, stub=True, a6=0x04,
                             poison=True)),
     ("window-280000-poisoned", dict(arg=0x05, a7=0x00, stub=True, a6=0x04,
                                     poison=True)),
     ("slot-31", dict(arg=0x1F, ac=0x02, stub=True, a6=0x04)),
     ("slot-32-out", dict(arg=0x20, ac=0x02, stub=True, a6=0x04)),
     ("window-280000", dict(arg=0x05, a7=0x00, stub=True, a6=0x04)),
     ("window-280000-23", dict(arg=0x17, a7=0x00, stub=True, a6=0x04)),
     ("window-280000-24-out", dict(arg=0x18, a7=0x00, stub=True, a6=0x04))],
    argof=1)

add("card_design_store", "H'20C094", "_card_design_store",
    [("no-strap", dict(ed9=0x00, stub=True, a6=0x04)),
     ("no-terminator", dict(design=[0x33] * 0x20, limit=0x20, stub=True, a6=0x04)),
     ("count-at-cap", dict(a3=0x0F, stub=True, a6=0x04)),
     # total either side of the 64K that decides one page against two
     ("one-page-exact", dict(term=0xFFFE, limit=0x11000, stub=True,
                             a6=0x04, steps=40000000)),
     ("two-page-just", dict(term=0xFFFF, limit=0x11000, stub=True,
                            a6=0x04, steps=40000000)),
     ("two-page-free", dict(term=0x10001, limit=0x11000, stub=True,
                            a6=0x04, mask_c=0x00000000, steps=40000000)),
     ("two-page-none-free", dict(term=0x10001, limit=0x11000, stub=True,
                                 a6=0x04, mask_c=0xAAAAAAAA,
                                 steps=40000000)),
     ("two-page-280000", dict(term=0x10001, limit=0x11000, stub=True,
                              a6=0x04, a7=0x00, mask_2=0x00000000,
                              steps=40000000)),
     ("two-page-280000-start", dict(term=0x10001, limit=0x11000, stub=True,
                                    a6=0x04, a7=0x00, a0=0x05,
                                    mask_2=0x00000000, steps=40000000)),
     ("two-page-280000-run", dict(term=0x10001, limit=0x11000, stub=True,
                                  a6=0x04, a7=0x00, mask_2=0xB6DB6DB6,
                                  steps=40000000)),
     ("count-over-cap", dict(a3=0x20, stub=True, a6=0x04)),
     ("free-slot-0", dict(mask_c=0x00000000, stub=True, a6=0x04)),
     ("first-two-taken", dict(mask_c=0xC0000000, ac=0x00, stub=True, a6=0x04)),
     ("all-taken", dict(mask_c=0xFFFFFFFF, stub=True, a6=0x04)),
     ("window-280000", dict(a7=0x00, mask_2=0x00000000, stub=True, a6=0x04)),
     ("window-280000-taken", dict(a7=0x00, mask_2=0xF0000000, stub=True, a6=0x04)),
     ("start-6", dict(ac=0x06, mask_c=0x0F000000, stub=True, a6=0x04)),
     ("start-6-280000", dict(a0=0x06, a7=0x00, mask_2=0x0F000000,
                             stub=True, a6=0x04)),
     ("numbers-high", dict(slot_hi=0x0040, slot_hi2=0x0050, stub=True, a6=0x04)),
     ("numbers-negative", dict(slot_hi=0x9000, slot_hi2=0xA000, stub=True, a6=0x04))],
    result=True)

# ---- how full the card is ---------------------------------------------
#
# Every refusal answers H'64 -- a hundred -- and so does a full card, so
# "full" and "cannot tell" are the same number. H'0206A6 bit 2 keeps the
# card-detect probe out of card_pass_gate's way, as above.
add("card_used_percent", "H'20D94A", "_card_used_percent",
    [("no-strap",       dict(ed9=0x00, a6=0x04)),
     ("no-terminator",  dict(design=[0x33] * 0x20, limit=0x20, a6=0x04)),
     ("a1-zero",        dict(a1=0x00, a6=0x04)),
     ("aab-at-a1",      dict(a1=0x10, aab=0x10, a6=0x04)),
     ("aab-just-under", dict(a1=0x10, aab=0x0F, a6=0x04)),
     ("half-full",      dict(a1=0x10, aab=0x08, a6=0x04)),
     ("quarter-full",   dict(a1=0x10, aab=0x04, a6=0x04)),
     ("empty",          dict(a1=0x10, aab=0x00, a6=0x04)),
     ("odd-divide",     dict(a1=0x07, aab=0x03, a6=0x04)),
     ("window-280000",  dict(a7=0x00, a6=0x04)),
     ("bit1-set", dict(a6=0x06)),
     ("bit1-set-long", dict(a6=0x06, term=0x10001, limit=0x11000,
                            steps=40000000)),
     ("mask-alternating", dict(mask_c=0xAAAAAAAA, a6=0x04)),
     ("mask-full",      dict(mask_c=0xFFFFFFFF, a6=0x04)),
     ("mask-280000",    dict(a7=0x00, mask_2=0xAAAAAAAA, a6=0x04)),
     # H'0206A2 plus H'0206A3 either side of the H'1B slot bound
     ("slots-26",       dict(a2=0x0D, a3=0x0D, a6=0x04)),
     ("slots-27",       dict(a2=0x0D, a3=0x0E, a6=0x04)),
     ("slots-28",       dict(a2=0x0D, a3=0x0F, a6=0x04)),
     ("slots-latched",  dict(a2=0x0D, a3=0x0F, a6=0x0C)),
     # span either side of the 64K that decides one page against two: the
     # walk's own length plus the H'23E of header it will add.
     ("span-just-under", dict(term=0xFDBF, limit=0x11000, a6=0x04,
                              steps=40000000)),
     ("span-exactly-64k", dict(term=0xFDC0, limit=0x11000, a6=0x04,
                               steps=40000000)),
     ("span-over-64k",   dict(term=0x10001, limit=0x11000, a6=0x04,
                              steps=40000000)),
     ("span-over-64k-run", dict(term=0x10001, limit=0x11000, a6=0x04,
                                mask_c=0xAAAAAAAA, steps=40000000)),
     # two pages wanted and exactly one slot spare: the only shape in which
     # the "minus two_page" in the free-slot test changes the answer
     ("span-over-64k-one-spare", dict(term=0x10001, limit=0x11000, a6=0x04,
                                      a1=0x10, aab=0x0F, steps=40000000)),
     ("span-over-64k-two-spare", dict(term=0x10001, limit=0x11000, a6=0x04,
                                      a1=0x10, aab=0x0E, steps=40000000)),
     ("span-over-64k-no-run", dict(term=0x10001, limit=0x11000, a6=0x04,
                                   a1=0x10, aab=0x0E, mask_c=0xAAAAAAAA,
                                   steps=40000000)),
     ("span-over-64k-one-run", dict(term=0x10001, limit=0x11000, a6=0x04,
                                    a1=0x10, aab=0x0E, mask_c=0xB6DB6DB6,
                                    steps=40000000))],
    result=True)

# ---- the colour tail ---------------------------------------------------
#
# H'02057E is the length, capped at H'140; mode 1 parks the tail at
# H'02043A and mode 2 puts it back.
add("design_tail_shift", "H'20F8A6", "_design_tail_shift",
    # THE BOUND IS H'02076C LESS H'140, so a limit under H'14E puts it
    # below the design itself and every case takes the overrun arm --
    # which is what the first version of these did, and why they decided
    # nothing at all. H'14E is the limit at which the walk ends exactly on
    # the bound.
    [("save",            dict(arg=0x01, limit=0x0200)),
     ("restore",         dict(arg=0x02, limit=0x0200)),
     ("mode-0",          dict(arg=0x00, limit=0x0200)),
     ("mode-3",          dict(arg=0x03, limit=0x0200)),
     ("save-tail-0",     dict(arg=0x01, limit=0x0200, tail=0x0000)),
     ("save-tail-13F",   dict(arg=0x01, limit=0x0200, tail=0x013F)),
     ("save-tail-140",   dict(arg=0x01, limit=0x0200, tail=0x0140)),
     ("save-tail-141",   dict(arg=0x01, limit=0x0200, tail=0x0141)),
     ("restore-tail-140", dict(arg=0x02, limit=0x0200, tail=0x0140)),
     ("restore-tail-141", dict(arg=0x02, limit=0x0200, tail=0x0141)),
     ("restore-tail-13F", dict(arg=0x02, limit=0x0200, tail=0x013F)),
     ("no-terminator",   dict(arg=0x01, design=[0x33] * 0x20, limit=0x200)),
     ("escape-not-end",  dict(arg=0x01, limit=0x0200,
                              design=[0x80, 0x02, 0x11, 0x12, 0x80, 0x81,
                                      0x21, 0x22, 0x23, 0x24])),
     # An H'80 that is not the terminator costs THREE, and this design is
     # laid out so that costing two instead lands on an H'80 H'81 the real
     # walk steps straight over.
     ("escape-realigns", dict(arg=0x01, limit=0x0200, tail=0x08,
                              design=[0x80, 0x02, 0x11, 0x80, 0x81,
                                      0x22, 0x33, 0x44, 0x80, 0x81,
                                      0x55, 0x66, 0x77, 0x88])),
     ("bound-exact",     dict(arg=0x01, limit=0x014E)),
     ("bound-one-short", dict(arg=0x01, limit=0x014D)),
     ("bound-one-over",  dict(arg=0x01, limit=0x014F)),
     ("overrun",         dict(arg=0x01, limit=0x0020))],
    argof=1)

spec = {
    "_comment": [
        "The leaves the panel arms call. Generated by gen_leaves_cases.py;",
        "edit that, not this.",
        "",
        "Every case seeds H'FFFFB4 and H'FFFFBC clear, and P7DR (H'FFFFD7)",
        "with both card-switch bits low, which is 'a card is in the slot'.",
        "",
        "card_slot_erase and card_design_store seed a RECORDING STUB over",
        "H'21CA22, the flash driver itself: the real one waits on a status",
        "bit the dump's card window never raises. The stub leaves the page it",
        "was asked to write, plus the source it was given, summed into",
        "H'0204F4, and a call count in H'0204F1 -- so which page was chosen,",
        "and both pages of a two-page write, are still compared.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('leaves_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
