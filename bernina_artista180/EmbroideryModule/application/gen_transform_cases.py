#!/usr/bin/env python3
"""Write transform_routines.json, the cases for H'2072DE (app_transform.c).

Item H'02 is used throughout, so the H'12-byte record is at H'020200 and the
H'10-byte settings at H'02003C. The design index in the record picks the row
of the three size tables; H'0240B8 + that index is the attribute byte
item_attr3_query reads, and it decides the reopen path.

    cd EmbroideryModule/application && python3 gen_transform_cases.py
"""
import json

ITEM   = 2
REC18  = 0x0201DC + 0x12 * ITEM      # H'020200
REC16  = 0x02001C + 0x10 * ITEM      # H'02003C

def base(design=5, xs=100, ys=80, attr=0x00, kind=0x01,
         pct_x=0x32, pct_y=0x32, rot=0x24, mirror=0x00,
         reload=0x00, fed9=0x00, w582=200, w584=160, count=0x20,
         stub_rotmirror=False):
    s = {}
    def b(a, v):  s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v):  b(a, v >> 8); b(a + 1, v)

    b(0x020422, ITEM)
    b(REC18 + 0, design)
    b(REC18 + 1, 0x07)
    b(REC18 + 3, kind)                       # H'0201DF + stride
    b(0x0240B8 + design, attr)
    w(0x028ECE + 2 * design, xs)
    w(0x028F06 + 2 * design, ys)
    w(0x028E96 + 2 * design, 0x1234)
    b(REC16 + 0, pct_x)
    b(REC16 + 1, pct_y)
    b(REC16 + 5, mirror)
    b(REC16 + 6, rot)
    b(0xFFFDB7, reload)
    b(0xFFFDB5, 0x00)
    b(0xFFFED9, fed9)
    b(0xFFFED8, 0x00)
    # H'21BE3A, which request 1 reaches when the attribute bit is set,
    # gives up early and raises H'FFFED4 bit 12 when this count is above
    # H'15. Below that it goes on into the card and does not come back
    # under the harness, so the cases stay on the short side of it.
    b(0x028244, count)
    w(0xFFFED4, 0x0000)
    b(0xFFFEFB, 0x00)
    w(0x020582, w582)
    w(0x020584, w584)
    # everything the routine writes, poisoned so a missing store shows up
    for a in range(0x020586, 0x02059C):  b(a, 0x5A)
    for a in range(0x02086C, 0x020872):  b(a, 0x5A)
    for a in range(0x028F44, 0x028F48):  b(a, 0x5A)
    b(0x020776, 0x5A)
    # The two preview rasterisers H'2072DE hands its sizes to are rebuilt
    # (app_preview.c) and checked by preview_routines.json, so both sides run
    # them for real here. A design that is nothing but the H'80 H'81
    # terminator keeps that cheap -- these cases are about the arithmetic in
    # front of the drawing, not the drawing.
    b(0x028F48, 0x80); b(0x028F49, 0x81)
    b(0xFFFDE4, 0x00); b(0xFFFDE5, 0x00); b(0xFFFE59, 0x03)
    # Nothing below H'2072DE is stubbed any more. The row copy's request-2
    # arm reaches H'21B414, which waits for these two work-RAM bytes to go
    # clear before it will return; seeding them clear is all it takes.
    b(0x020886, 0x00)
    b(0x02089E, 0x00)
    # Request 1 ends with a delay loop, H'213BA0, that polls the boot ROM's
    # serial service a thousand times. Clearing TDRE in both SSRs is what
    # makes that service return: its first test is "is the transmitter free",
    # and a busy transmitter means there is nothing for it to do this pass.
    # That is a real state the machine is in, not a stub, and it lets the
    # delay run to completion in about six million steps.
    b(0xFFFFB4, 0x00)
    b(0xFFFFBC, 0x00)
    # H'21B72A recomputes the design's stored size from the rotation and
    # mirror it is given, and in every state the harness can set up it leaves
    # both words zero -- so requests 1 and 2 always end with a scaled size
    # below H'0100 and never exercise the high byte their ROT, MIRROR and REQ
    # arguments carry. The wide/* cases replace it with a bare RTS, on both
    # images, purely so that the seeded sizes survive to be scaled.
    # H'21B72A is design_extent (app_transform.c) now, so the RTS goes over
    # the symbol too -- a stub over the address alone covers only the
    # original once the caller is rebuilt.
    if stub_rotmirror:
        b(0x21B72A, 0x54); b(0x21B72B, 0x70)
        s["_design_extent"] = "H'54"; s["_design_extent+H'01"] = "H'70"
    return s

def case(name, req, **kw):
    s = base(**kw)
    s["H'0203DB"] = "H'%02X" % req
    return {"name": name, "seed": s,
            "original": {"addr": "H'2072DE"},
            "rebuilt": {"symbol": "_design_transform"}}

cases = [
    case("req0/no-op",            0x00),
    case("req4/no-op",            0x04),

    case("req1/default-50",       0x01),
    case("req1/quarter",          0x01, pct_x=0x19, pct_y=0x19),
    case("req1/double",           0x01, pct_x=0x64, pct_y=0x64),
    case("req1/uneven",           0x01, pct_x=0x0A, pct_y=0x7F),
    case("req1/zero-percent",     0x01, pct_x=0x00, pct_y=0x00),
    case("req1/max-percent",      0x01, pct_x=0xFF, pct_y=0xFF),
    case("req1/rot-mirror",       0x01, rot=0x12, mirror=0x03),
    case("req1/big-design",       0x01, xs=0x2000, ys=0x1800),
    case("req1/zero-size",        0x01, xs=0, ys=0),
    # H'FFFED9 bit 1 doubles H'213BA0's inner delay, so this one needs a
    # bigger budget than the default eight million.
    dict(case("req1/fed9-bit1", 0x01, fed9=0x02), steps=20000000),
    case("req1/attr3-set",        0x01, attr=0x08),
    case("req1/reload-attr3",     0x01, attr=0x08, reload=0x01),
    case("req1/reload-kind3",     0x01, reload=0x01, kind=0x03),

    case("req2/default",          0x02),
    case("req2/x-larger",         0x02, xs=400, ys=50),
    case("req2/y-larger",         0x02, xs=50, ys=400),
    case("req2/equal",            0x02, xs=120, ys=120),
    case("req2/zero-size",        0x02, xs=0, ys=0),
    case("req2/reload-attr3",     0x02, attr=0x08, reload=0x01),
    case("req2/reload-notready",  0x02, reload=0x01, fed9=0x40),
    case("req2/big-design",       0x02, xs=0x2000, ys=0x1800),

    # See stub_rotmirror: the only way to reach a scaled size of H'0100 or
    # more, which is what puts a nonzero high byte on three of H'21999A's
    # arguments.
    case("wide/req1-high-byte",   0x01, xs=0x2000, ys=0x1800, stub_rotmirror=True),
    case("wide/req1-wider",       0x01, xs=0x7000, ys=0x6000, stub_rotmirror=True),
    case("wide/req1-uneven",      0x01, xs=0x4000, ys=0x1000, pct_x=0x64,
         stub_rotmirror=True),
    case("wide/req2-high-byte",   0x02, xs=0x2000, ys=0x1800, stub_rotmirror=True),

    case("req3/x-limits",         0x03, w582=400, w584=100),
    case("req3/y-limits",         0x03, w582=100, w584=400),
    case("req3/equal",            0x03, w582=72,  w584=62),
    case("req3/small",            0x03, w582=1,   w584=1),
    case("req3/large",            0x03, w582=0x4000, w584=0x3000),
    case("req3/other-design",     0x03, design=0x11),
]

spec = {
  "_comment": [
    "Checks the rebuilt H'2072DE in app_transform.c against the original with",
    "tool/compare_routines.dart.",
    "",
    "The routine calls out to seven routines that are not rebuilt -- H'21999A",
    "and H'21A948 (the two that take six pushed words), H'21B72A, H'20C7DA,",
    "H'209EEE, H'213BA0 and H'21BE3A -- and both sides reach the originals at",
    "their own addresses, so what these cases really decide is whether the",
    "arithmetic and the register set-up in front of them agree.",
    "",
    "Item H'02 throughout: the H'12-byte record is at H'020200 and the",
    "H'10-byte settings at H'02003C. Everything the routine writes is seeded",
    "with H'5A first, so a store the rebuild misses shows up as a difference",
    "rather than as two zeroes that were already there.",
    "",
    "req1/* walks the percentage arithmetic, which is the part that goes",
    "through the double-precision library; req2/* walks the fit-to-150 branch",
    "in both directions of its comparison; req3/* the fit-to-screen one.",
    "req0 and req4 check that a request outside 1-3 does nothing at all.",
    "",
    "Everything below H'2072DE is rebuilt now -- the two preview rasterisers,",
    "the row copy and the bounding-box pack -- and both sides run all of it,",
    "so",
    "what these cases compare includes the bitmap they draw. The three byte",
    "arguments H'2072DE builds carry a high byte it never meant to send, and",
    "the reconstruction sends the same bytes; nothing reads them, which is",
    "what draw/high-bytes and fit/high-bytes in preview_routines.json check.",
    "",
    "  dart run ../tool/compare_routines.dart \\",
    "    EmbroideryModule/application/transform_routines.json"
  ],
  "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
  "rebuiltImage": "/tmp/emb_merged.bin",
  "symbols": "EmbroideryModule/application/app.sym",
  "cases": cases,
}
open('transform_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
