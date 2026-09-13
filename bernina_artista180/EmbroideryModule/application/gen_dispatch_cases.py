#!/usr/bin/env python3
"""Build dispatch_routines.json: one pass of the main loop.

    cd EmbroideryModule/application && python3 gen_dispatch_cases.py

H'20112A NEVER RETURNS -- H'2017F2 is `BRA H'20112A`, its own top -- so a
call-and-compare of it never comes back on either side. Every case here
seeds `RTS` over those four bytes, which turns the original into exactly one
pass; the reconstruction's pass is main_dispatch_pass, with the loop in
main_dispatch above it.

A pass is worth four million steps, so these are slow and there are not many
of them. They exist because app_dispatch.c had no spec at all: it is where
most of the calls into reconstructed code live, and none of those call sites
was covered by anything.

The two flash drivers are stubbed as everywhere else, and both SSRs are
seeded clear so H'20022A -- which every pass ends with -- returns.
"""
import json

import casestub

DESIGN = [0x05, 0x03, 0xFB, 0xFE,
          0x80, 0x01, 0x11, 0x12,
          0x02, 0x02, 0x04, 0x04,
          0x80, 0x81]

def seeds(ee8=0x00, ed0=0x0000, ee5=0x00, ee6=0x00, eea=0x00, eeb=0x00,
          eee=0x00, d4=0x00, d5=0x00, d6=0x00, d7=0x00, d8=0x00, d9=0x00,
          da=0x00, db=0x00, dc=0x00, dd=0x00, de=0x00, df=0x00,
          ed7=0x00, ed8=0x00, ed9=0x02, eda=0x00, edb=0x00, edd=0x00,
          fdb3=0x00, fdb6=0x00, fdb7=0x00, ef5=0x00, ef6=0x00, ef7=0x00,
          efe=0x00, a5a7=0x00, a58e=0x0000, a6ae=0x00, e8e=0x00, kind=0x00,
          a6a6=0x04, busy=0x00, a886=0x00, a89e=0x00, tick=0x04, cc0=0x0000,
          mask=0x00000000, ed2=0x00, ed3=0x00, count=0x20, a240b8=0x5A,
          poison_sizes=False,
          design=None, stub_motion=False):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    # ONE PASS, not for ever.
    b(0x2017F2, 0x54); b(0x2017F3, 0x70)

    # The transmitter idle, so the H'20022A every pass ends with returns.
    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00)
    b(0xFFFFD2, 0x00); b(0xFFFFD7, 0x00); b(0xFFFF71, 0x00)
    b(0xFFFF27, 0x00); b(0xFFFF2F, 0x00)
    for i in range(0x10):
        b(0xFFFF20 + i, 0x5A)

    # The fills first, the scalars after them.
    for i in range(0x60):
        b(0x028F48 + i, 0x5A)
        b(0x04D2D0 + i, 0x5A)
    for i in range(0x40):
        b(0x020440 + i, 0x5A)
        b(0x0240B8 + i, a240b8)
        b(0x02452E + i, 0x5A)
    for i in range(0x20):
        b(0x0206D0 + i, 0x03); b(0x0206B8 + i, 0x04)
    d = DESIGN if design is None else design
    for i in range(len(d)):
        b(0x028F48 + i, d[i])

    b(0xFFFEE8, ee8); w(0xFFFED0, ed0)
    b(0xFFFEE5, ee5); b(0xFFFEE6, ee6); b(0xFFFEEA, eea); b(0xFFFEEB, eeb)
    b(0xFFFEEC, 0x00); b(0xFFFEEE, eee); b(0xFFFEFE, efe)
    # H'FFFED2 and H'FFFED3 are the motor-busy counters the ITU
    # interrupts run down, and the harness masks interrupts -- H'210CFA
    # and H'210DB0 spin on them until both are at or below one, so
    # unseeded neither side ever comes back.
    b(0xFFFED2, ed2); b(0xFFFED3, ed3)
    b(0xFFFED7, ed7); b(0xFFFED8, ed8); b(0xFFFED9, ed9)
    b(0xFFFEDA, eda); b(0xFFFEDB, edb); b(0xFFFEDD, edd)
    w(0xFFFED4, 0x0000)
    b(0xFFFDB3, fdb3); b(0xFFFDB5, 0x5A); b(0xFFFDB6, fdb6)
    b(0xFFFDB7, fdb7); b(0xFFFDBA, 0x5A); b(0xFFFDBB, 0x5A)
    b(0xFFFDBD, 0x5A); b(0xFFFDB2, 0x5A); b(0xFFFDB8, 0x5A)
    b(0xFFFEF5, ef5); b(0xFFFEF6, ef6); b(0xFFFEF7, ef7)

    b(0x0203D4, d4); b(0x0203D5, d5); b(0x0203D6, d6); b(0x0203D7, d7)
    b(0x0203D8, d8); b(0x0203D9, d9); b(0x0203DA, da); b(0x0203DB, db)
    b(0x0203DC, dc); b(0x0203DD, dd); b(0x0203DE, de); b(0x0203DF, df)

    b(0x020422, 0x02)
    b(0x0201DC + 0x24, 0x05); b(0x0201DD + 0x24, 0x07)
    if poison_sizes:
        # the size tables the design fit-up writes for design 5: poisoned,
        # so the fit-up being handed a 1 instead of the 0 the original loads
        # -- which skips those stores -- shows
        w(0x028ECE + 2 * 5, 0x5A5A); w(0x028F06 + 2 * 5, 0x5A5A)
    b(0x0201DF + 0x24, kind)
    b(0x020402, 0x03); b(0x020439, 0x5A)
    b(0x020886, a886); b(0x02089E, a89e)
    b(0x020889, 0x5A); b(0x02088A, 0x5A)
    b(0x0205A7, a5a7); b(0x0205A8, 0x5A); w(0x02058E, a58e)
    w(0x0205A4, 0x5A5A)
    b(0x0206A0, 0x01); b(0x0206A1, 0x10); b(0x0206A2, 0x00)
    b(0x0206A3, 0x03); b(0x0206A4, 0x00); b(0x0206A6, a6a6)
    b(0x0206A7, 0x01); b(0x0206A8, 0x00); b(0x0206AA, 0x5A)
    b(0x0206AB, 0x04); b(0x0206AC, 0x01); b(0x0206AE, a6ae)
    # The slot bitmaps. Left as the dump has them, H'0206AE = 1 sends
    # the pass into card_slot_scan and one 64K erase per set bit.
    l(0x0206B0, mask); l(0x0206B4, mask)
    b(0x02445F, busy); b(0x024080, 0x0A)
    b(0x028E8E, e8e); b(0x028245, 0x3C)
    # H'028244 IS WHAT LETS H'0203DB RUN. design_transform reaches
    # H'21BE3A when the design's attribute byte is set, and H'21BE3A
    # gives up early -- raising H'FFFED4 bit 12 -- only when this count
    # is above H'15. At or below it goes on into the card and does not
    # come back under the harness, on either side. Unseeded it is
    # whatever the dump holds, which is why the request-DB cases hung.
    b(0x028244, count)
    l(0x020764, 0x00000080); l(0x020768, 0x00000080); l(0x02076C, 0x00000080)
    l(0x028F40, 0x00000010); l(0x028F44, 0x00000000)
    b(0x0208EC, tick); w(0x021CC0, cc0)
    w(0x021CC4, 0x0001); w(0x021CC8, 0x0001); w(0x021CCA, 0x0001)
    w(0x021CCC, 0x0001); w(0x021DD6, 0x0001)
    l(0x021CB4, 0x00250000)
    b(0x0208E0, 0x00); l(0x0208F2, 0xFFFFFC00)

    # H'210CFA and H'210DB0 are three rounds of "set a distance, plan the
    # move, start it, wait for the motor to stop". The wait spins until
    # H'FFFED2 and H'FFFED3 are both at or below one, and motion_reset's
    # plan_axis is what puts them at 2 -- only the ITU interrupt brings them
    # down, and the harness masks interrupts by design. Seeding the counters
    # clear does not help: the handler sets the distance itself and plans the
    # move before it waits.
    #
    # So motion_reset gets an RTS for those two cases. Both images reach it
    # natively here -- H'210CFA is not rebuilt -- so the stub covers both.
    # WHAT IT COSTS: the three moves plan nothing, so these two cases check
    # that the H'0203DC key reaches the right handler and that the rest of
    # the pass matches, not what the moves do. motor_routines.json is where
    # motion_reset is checked, in 165 cases of its own.
    #
    # It rotted when H'210CFA and H'210DB0 were rebuilt (calibrate_x and
    # calibrate_y, app_ports.c): the C calls the C motion_reset and went
    # round the stub, and the two cases hung. So the stub now covers both
    # images: the original's H'21187C by address, and the rebuild's
    # motion_reset by SYMBOL -- a seed key that starts with an underscore is
    # looked up in app.sym by the harness, so the stub follows the routine
    # wherever the linker puts it.
    if stub_motion:
        b(0x21187C, 0x54); b(0x21187D, 0x70)
        s["_motion_reset"] = "H'54"; s["_motion_reset+H'01"] = "H'70"

    casestub.seed_into(b)
    return s

cases = []
def add(name, **kw):
    steps = kw.pop("steps", None)
    exclude = kw.pop("exclude", None)
    c = {"name": "main_dispatch_pass/" + name, "seed": seeds(**kw),
         "original": {"addr": "H'20112A"},
         "rebuilt": {"symbol": "_main_dispatch_pass"}}
    if steps:
        c["steps"] = steps
    if exclude:
        c["exclude"] = exclude
    cases.append(c)

# ---- the link/download mode word at H'FFFEE8 --------------------------
add("quiet")
add("mode-0-idle",        ee8=0x00, ed0=0x0000)
add("mode-0-command",     ee8=0x00, ed0=0x0F00)
add("mode-0-other-word",  ee8=0x00, ed0=0x1234)
add("mode-1",             ee8=0x01, ed0=0x1234)
add("mode-2",             ee8=0x02)
add("mode-FF",            ee8=0xFF, ed0=0x1234)
add("mode-other",         ee8=0x55)
add("link-closing",       ee8=0x02, eeb=0x01)

# ---- H'FFFEE5 GATES THE WHOLE REQUEST BLOCK -------------------------
#
# H'2011D0 tests it first and jumps clear over every flag to the
# housekeeping when it is zero. Leaving it zero, which the first version of
# these cases did, meant not one of the req-* or dc-* cases reached its
# handler -- a marker planted in stitch_step showed the pass never got
# there. Everything below sets it.
add("stitch-d8-1-mode-0",  ee5=0x01, d8=0x01, eea=0x00)
add("stitch-d8-1-mode-1",  ee5=0x01, d8=0x01, eea=0x01)
add("stitch-d8-1-mode-2",  ee5=0x01, d8=0x01, eea=0x02)
add("stitch-d8-1-busy",    ee5=0x01, d8=0x01, eea=0x01, a886=0x01)
add("stitch-d8-2",         ee5=0x01, d8=0x02)
add("stitch-d8-4",         ee5=0x01, d8=0x04)
add("stitch-d8-3",         ee5=0x01, d8=0x03)
add("ee5-set-no-request",  ee5=0x01, d8=0x00)

# ---- the one-shot request flags, one at a time -------------------------
add("req-d4", ee5=0x01, d4=0x01)
add("req-d5", ee5=0x01, d5=0x01)
add("req-d6", ee5=0x01, d6=0x01)
add("req-d7", ee5=0x01, d7=0x01)
add("req-d7-fe-set", ee5=0x01, d7=0x01, efe=0x01)
add("req-d9", ee5=0x01, d9=0x01)
add("req-d9-e8e", ee5=0x01, d9=0x01, e8e=0x04)
add("req-d9-sizes-poisoned", ee5=0x01, d9=0x01, poison_sizes=True)
# The four-condition block at H'201320: the record valid (the dump's is),
# H'FFFDB7 at one, the item's attribute byte without bit 3 (H'5A has it),
# the machine ready. design_load has no card and returns 0; the fit-up runs
# with the sizes poisoned so its mode shows.
add("req-d9-fitup", ee5=0x01, d9=0x01, fdb7=0x01, a240b8=0x52, poison_sizes=True)
add("req-da", ee5=0x01, da=0x01)
# H'0203DB = 1 to 3 runs design_transform; anything else only clears the
# flag. A pass through it costs eleven million steps.
add("req-db-1",  ee5=0x01, db=0x01, steps=60000000)
# REQUEST 2 NEEDS A SMALLER DESIGN. It is the one that draws, and with the
# fourteen-byte design the other cases use it runs past three hundred
# million steps on BOTH sides -- so it is the design's content, not the
# reconstruction. Nothing writes over the design while it runs, so it is not
# the drawing buffer overrunning into it; what the real cause is has not
# been established. A design that is only its terminator, which is what
# transform_routines.json uses for the same reason, completes in five
# million.
add("req-db-2",  ee5=0x01, db=0x02, design=[0x80, 0x81], steps=60000000)
add("req-db-3",  ee5=0x01, db=0x03, steps=60000000)
add("req-db-4",  ee5=0x01, db=0x04, steps=60000000)
add("req-db-FF", ee5=0x01, db=0xFF, steps=60000000)
# H'16 is the first count that lets H'21BE3A give up; H'15 and below hang.
add("req-db-count-16", ee5=0x01, db=0x01, count=0x16, steps=60000000)
add("req-db-count-40", ee5=0x01, db=0x01, count=0x40, steps=60000000)
# and with the design's attribute byte clear, which is the arm that does not
# reach H'21BE3A at all
add("req-db-attr-clear", ee5=0x01, db=0x01, a240b8=0x00, steps=60000000)
add("req-dd", ee5=0x01, dd=0x01)
add("req-de", ee5=0x01, de=0x01)
add("req-df", ee5=0x01, df=0x01)

# ---- H'0203DC: the eleven-key computed jump ---------------------------
for code in (0x01, 0x02, 0x04, 0x10, 0x14,
             0x20, 0x21, 0x30, 0x40, 0x03, 0xFF):
    add("dc-%02X" % code, ee5=0x01, dc=code, steps=40000000)
# H'12 and H'13 are the two move-and-wait handlers; see stub_motion above.
add("dc-12", ee5=0x01, dc=0x12, stub_motion=True, steps=60000000)
add("dc-13", ee5=0x01, dc=0x13, stub_motion=True, steps=60000000)
# There is no case with the busy counters already set: the stub stops
# motion_reset raising them, but a seeded 2 stays 2 and the wait cannot end.

# ---- H'FFFEE6: the fourteen-entry table -------------------------------
for n in (0x01, 0x02, 0x07, 0x0D, 0x0E, 0x0F):
    add("ee6-%02X" % n, ee6=n)
add("ee6-1-a6a6-set", ee6=0x01, a6a6=0x44)
add("ee6-busy",       ee6=0x01, a886=0x01)

# ---- the closing block -------------------------------------------------
add("close-ed8-80",  ed8=0x80)
add("close-ed7-04",  ed7=0x04)
add("close-eda-01",  eda=0x01)
add("close-eda-02",  eda=0x02)
add("close-fdb6",    fdb6=0x01)
add("close-ef5",     ef5=0x01)
add("close-ef6",     ef6=0x01)
add("close-ef7",     ef7=0x01)
add("close-ed9-10",  ed9=0x12)

# ---- the H'2016CA chain ------------------------------------------------
add("chain-fdb3",       fdb3=0x01)
add("chain-a5a7",       a5a7=0x01)
add("chain-58e",        fdb3=0x01, a58e=0x0005)
add("chain-ed8-21",     fdb3=0x01, ed8=0x21)
add("chain-ed8-22",     fdb3=0x01, ed8=0x22)
add("chain-886",        fdb3=0x01, a886=0x01)
add("chain-89e",        fdb3=0x01, a89e=0x01)
add("chain-a5a7-deep",  fdb3=0x01, a5a7=0x01)
add("chain-quiet",      fdb3=0x01, ed8=0x00)

# ---- odds and ends -----------------------------------------------------
add("card-detect", a6ae=0x01, steps=40000000)
add("card-detect-one-slot", a6ae=0x01, mask=0x00000001, steps=60000000)
# H'0206AE = 4 is the card-detect probe at H'20D876: it writes H'1234AC into
# a four-byte STACK temporary, hands the flash driver that temporary's
# address as a 64K source, and reads the first longword back from H'DF0000
# to decide whether a card is there.
#
# The source is a stack address and the two stacks never agree, which is why
# this had no case. It has one now because the stub records the page and the
# source SEPARATELY (casestub.py): the case excludes H'0204F8, where the
# source sum lands, and still compares H'0204F4 -- so which page the probe
# wrote is checked, and only the address it read from is not.
#
# H'DF0000 itself is excluded too. That is the 64K the driver would have
# written, and the stub does not write it, but the probe reads a longword
# back from it and both sides read the same dump bytes there.
add("card-detect-probe", a6ae=0x04, steps=40000000,
    exclude=["H'0204F8:4"])
add("card-detect-probe-latched", a6ae=0x04, a6a6=0x0C, steps=40000000,
    exclude=["H'0204F8:4"])
add("card-detect-erase", a6ae=0x08, steps=40000000)
add("strap-clear", ed9=0x00)
add("kind-1",      kind=0x01)
add("kind-4",      kind=0x04)

spec = {
    "_comment": [
        "One pass of main_dispatch (H'20112A). Generated by",
        "gen_dispatch_cases.py; edit that, not this.",
        "",
        "The original never returns -- H'2017F2 is a BRA to its own top --",
        "so every case seeds RTS over those four bytes, which makes it do",
        "exactly one pass. The reconstruction's pass is a function of its",
        "own, main_dispatch_pass, with the loop in main_dispatch above it.",
        "",
        "A pass costs about four million steps. These are the only cases",
        "that exercise app_dispatch.c at all, and with it most of the call",
        "sites from the loop into reconstructed code.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('dispatch_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
