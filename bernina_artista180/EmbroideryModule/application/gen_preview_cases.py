#!/usr/bin/env python3
"""Write preview_routines.json, the cases for app_preview.c.

Both rasterisers take seven arguments, six of them pushed, so each case
places them twice: the module's way for the original (ER6 and six words at
H'4..H'E above the return address) and GCC's for the rebuild (the first three
in ER0/ER1/ER2 and the rest as four-byte stack slots, the sixteen-bit value
in the low half of each).

    cd EmbroideryModule/application && python3 gen_preview_cases.py
"""
import json

# The same small design stitch_routines.json uses -- ordinary pairs and one
# of each escape kind, ending in the H'80 H'81 terminator at offset H'10.
DESIGN = [0x05, 0x03, 0xFB, 0xFE, 0x80, 0x01, 0x0A, 0x0B,
          0x80, 0x02, 0x0C, 0x0D, 0x80, 0x80, 0x11, 0x12,
          0x80, 0x81, 0x13, 0x14, 0x07, 0xF9, 0x80, 0x77]

def base(centre_x=0x00, centre_y=0x00, one_record=False):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    for i, v in enumerate(DESIGN):
        b(0x028F48 + i, v)
    if one_record:
        # Request 2 gets a design that is nothing but the terminator, so the
        # row copy runs once. It cannot run twice: the first call ends in
        # session_notify, which raises H'020886, and the second would then sit
        # in H'21B414's wait loop for a byte only the rest of the machine
        # clears. That is real behaviour, not a harness artefact -- and it is
        # why draw/req2 and fit/req2 draw nothing.
        b(0x028F48, 0x80); b(0x028F49, 0x81)
    b(0xFFFDE4, centre_x)
    b(0xFFFDE5, centre_y)
    b(0xFFFE59, 0x03)                   # read straight through to H'0282BC
    # Every byte of the working state, poisoned, so a store either side
    # misses shows up rather than landing on what was already there.
    for a in range(0xFFFDE6, 0xFFFE00):
        b(a, 0x5A)
    for a in range(0xFFFE00, 0xFFFE60):
        b(a, 0x5A)
    for a in range(0x0282BC, 0x0282C0):
        b(a, 0x5A)
    # H'20022A is polled once per stitch and reaches the boot ROM's serial
    # service, which returns at once while the transmitter is busy. Clearing
    # TDRE in both SSRs is what makes these routines terminate at all.
    b(0xFFFFB4, 0x00)
    b(0xFFFFBC, 0x00)
    return s

# The bitmap is 72,000 bytes and both routines clear all of it, so the fill
# is the only practical way to poison it.
BITMAP_FILL = {"H'04D2D0:H'11940": "H'5A"}

# H'21B414, which request 2 hands off to, used to be stubbed here: it waits
# for H'020886 and H'02089E to go clear and neither moves on its own inside a
# comparison run. They are ordinary work-RAM bytes, so seeding them clear is
# all it takes and nothing is stubbed any more.
def gates_clear(s):
    s["H'020886"] = "H'00"
    s["H'02089E"] = "H'00"
    return s

def draw(name, out_x, out_y, raw_x, raw_y, rot, mirror, req, **kw):
    s = base(**kw)
    gates_clear(s)
    return {
        "name": "draw/" + name,
        "seed": s,
        "fill": dict(BITMAP_FILL),
        "original": {
            "addr": "H'21999A",
            "regs": {"er6": "H'%08X" % out_x},
            "stack": {"H'4": "2:H'%04X" % out_y, "H'6": "2:H'%04X" % raw_x,
                      "H'8": "2:H'%04X" % raw_y, "H'A": "2:H'%04X" % rot,
                      "H'C": "2:H'%04X" % mirror, "H'E": "2:H'%04X" % req},
        },
        "rebuilt": {
            "symbol": "_preview_draw",
            "regs": {"er0": "H'%08X" % out_x, "er1": "H'%08X" % out_y,
                     "er2": "H'%08X" % raw_x},
            "stack": {"H'4": "4:H'%08X" % raw_y, "H'8": "4:H'%08X" % rot,
                      "H'C": "4:H'%08X" % mirror, "H'10": "4:H'%08X" % req},
        },
    }

def fit(name, wpix, hpix, out_x, out_y, raw_x, raw_y, req, **kw):
    s = base(**kw)
    gates_clear(s)
    return {
        "name": "fit/" + name,
        "seed": s,
        "fill": dict(BITMAP_FILL),
        "original": {
            "addr": "H'21A948",
            "regs": {"er6": "H'%08X" % wpix},
            "stack": {"H'4": "2:H'%04X" % hpix, "H'6": "2:H'%04X" % out_x,
                      "H'8": "2:H'%04X" % out_y, "H'A": "2:H'%04X" % raw_x,
                      "H'C": "2:H'%04X" % raw_y, "H'E": "2:H'%04X" % req},
        },
        "rebuilt": {
            "symbol": "_preview_draw_fit",
            "regs": {"er0": "H'%08X" % wpix, "er1": "H'%08X" % hpix,
                     "er2": "H'%08X" % out_x},
            "stack": {"H'4": "4:H'%08X" % out_y, "H'8": "4:H'%08X" % raw_x,
                      "H'C": "4:H'%08X" % raw_y, "H'10": "4:H'%08X" % req},
        },
    }

# ---- H'21B284 and H'21B6BA -------------------------------------------
#
# These two get their own seeds rather than the bitmap fill: the fill is
# applied AFTER the case's own seeds and would flatten the patterns the copy
# is supposed to move. Only the windows the copy touches are laid down, which
# also keeps the cases fast.
COPY_SIZE = 0x30
TAIL      = 0x04D2D0 + 0xFFDC       # H'05D2AC, where preview_draw plots
OUT       = 0x0282C1                # where the row copy puts it

def copy_seed(gate886=0x00, gate89E=0x00, fed8=0xC3):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    # Three different patterns, so a store, an OR and an XOR all differ, with
    # four bytes of guard either end to catch a copy that runs long.
    for i in range(COPY_SIZE + 8):
        b(TAIL - 4 + i,        (i * 7 + 0x11) & 0xFF)
        b(OUT - 4 + i,         (i * 13 + 0x80) & 0xFF)
    for i in range(2 * COPY_SIZE + 8):
        b(0x04D2D0 + i,        (i * 5 + 0x63) & 0xFF)
    b(0x020886, gate886)
    b(0x02089E, gate89E)
    b(0xFFFED8, fed8)
    for a in range(0x020880, 0x0208C0):
        if a not in (0x020886, 0x02089E):
            b(a, 0x5A)
    for a in range(0x0203D0, 0x0203E0):
        b(a, 0x5A)
    for a in range(0x0282BC, 0x0282D0):
        b(a, 0x5A)
    b(0xFFFED4, 0x00); b(0xFFFED5, 0x00)
    b(0x02089C, 0x5A)
    # Where the packed records go, and the two counters that track them.
    b(0xFFFE7A, 0x00); b(0xFFFE7B, 0x04); b(0xFFFE7C, 0xD2); b(0xFFFE7D, 0xD0)
    for a in (0x020896, 0x020897, 0x020898, 0x020899,
              0x021EF0, 0x021EF1, 0x021EF2, 0x021EF3,
              0x0208B4, 0x0208B5, 0x0208B6, 0x0208B7):
        b(a, 0x5A)
    return s

def drawing(stride, rows, cells):
    """A bitmap in the H'FFDC window: `cells` are (row, col) byte positions,
    one-based, that hold a non-zero byte. Everything else is cleared, so the
    bounding-box scan has something definite to find."""
    s = {"H'0282BE": "H'%02X" % stride, "H'0282BF": "H'%02X" % rows}
    for r in range(1, rows + 1):
        for c in range(1, stride + 1):
            v = 0xC3 if (r, c) in cells else 0x00
            s["H'%06X" % (TAIL + (r - 1) * stride + (c - 1))] = "H'%02X" % v
    return s

def copy(name, size, colour, req, box=None, **kw):
    s = copy_seed(**kw)
    gates_clear(s)
    if box is not None:
        s.update(box)
    return {
        "name": "copy/" + name,
        "seed": s,
        "original": {"addr": "H'21B284", "regs": {"er6": "H'%08X" % size},
                     "stack": {"H'4": "2:H'%04X" % colour,
                               "H'6": "2:H'%04X" % req},
                     "result": "er6l"},
        "rebuilt": {"symbol": "_row_copy",
                    "regs": {"er0": "H'%08X" % size, "er1": "H'%08X" % colour,
                             "er2": "H'%08X" % req},
                    "result": "er0l"},
    }

def pack(name, colour, stride, rows, cells, **kw):
    s = copy_seed(**kw)
    s.update(drawing(stride, rows, cells))
    return {
        "name": "pack/" + name,
        "seed": s,
        "original": {"addr": "H'21B414", "regs": {"er6": "H'%08X" % colour}},
        "rebuilt": {"symbol": "_preview_pack",
                    "regs": {"er0": "H'%08X" % colour}},
    }

# The reducer takes no arguments: 62 rows of 72 source bytes at H'04D2D0
# become 62 rows of 9 bytes at H'02452E. The source is laid down with fill
# ranges rather than seeds -- the fill is applied in order, so a broad base
# followed by narrower ranges builds a pattern in a handful of entries.
SRC_LEN = 0x3E * 0x48           # 62 x 72 = 4,464 bytes
DST_LEN = 0x3E * 0x09           # 62 x 9   =   558 bytes

def down(name, *ranges):
    """`ranges` are (offset, length, value) laid over the source in order."""
    f = {"H'02452E:H'%X" % DST_LEN: "H'5A"}      # poison the destination
    f["H'04D2D0:H'%X" % SRC_LEN] = "H'00"        # then the source, in order
    for off, length, value in ranges:
        f["H'%06X:H'%X" % (0x04D2D0 + off, length)] = "H'%02X" % value
    return {"name": "down/" + name, "seed": copy_seed(), "fill": f,
            "original": {"addr": "H'21B0FA"},
            "rebuilt": {"symbol": "_preview_downscale"}}

def notify(name, req, **kw):
    return {
        "name": "notify/" + name,
        "seed": copy_seed(**kw),
        "original": {"addr": "H'21B6BA", "regs": {"er6": "H'%08X" % req},
                     "result": "er6l"},
        "rebuilt": {"symbol": "_session_notify",
                    "regs": {"er0": "H'%08X" % req}, "result": "er0l"},
    }

def clear(name, addr, symbol):
    return {"name": "clear/" + name, "seed": base(), "fill": dict(BITMAP_FILL),
            "original": {"addr": addr}, "rebuilt": {"symbol": symbol}}

cases = [
    clear("all",  "H'21A918", "_bitmap_clear"),
    clear("tail", "H'21A8E2", "_bitmap_clear_tail"),

    # H'24 is upright; one step is five degrees either way.
    draw("upright",        0x96, 0x96, 0x64, 0x50, 0x24, 0, 1),
    draw("rot-plus-5",     0x96, 0x96, 0x64, 0x50, 0x25, 0, 1),
    draw("rot-minus-5",    0x96, 0x96, 0x64, 0x50, 0x23, 0, 1),
    draw("rot-45",         0x96, 0x96, 0x64, 0x50, 0x2D, 0, 1),
    draw("rot-minus-45",   0x96, 0x96, 0x64, 0x50, 0x1B, 0, 1),
    draw("rot-90",         0x96, 0x96, 0x64, 0x50, 0x36, 0, 1),
    draw("rot-180",        0x96, 0x96, 0x64, 0x50, 0x48, 0, 1),
    draw("rot-zero-byte",  0x96, 0x96, 0x64, 0x50, 0x00, 0, 1),
    draw("rot-max-byte",   0x96, 0x96, 0x64, 0x50, 0xFF, 0, 1),
    draw("mirror",         0x96, 0x96, 0x64, 0x50, 0x24, 1, 1),
    draw("mirror-rot",     0x96, 0x96, 0x64, 0x50, 0x30, 1, 1),
    draw("mirror-high",    0x96, 0x96, 0x64, 0x50, 0x24, 0x80, 1),

    # The three width bands: 25 and under draws every second stitch, 26 to
    # 129 alternates the step, 130 and over does neither.
    draw("narrow",         0x18, 0x18, 0x64, 0x50, 0x24, 0, 1),
    draw("narrow-edge",    0x19, 0x19, 0x64, 0x50, 0x24, 0, 1),
    draw("mid-band",       0x40, 0x40, 0x64, 0x50, 0x24, 0, 1),
    draw("mid-band-rot",   0x40, 0x40, 0x64, 0x50, 0x2A, 0, 1),
    draw("band-edge-129",  0x81, 0x81, 0x64, 0x50, 0x24, 0, 1),
    draw("band-edge-130",  0x82, 0x82, 0x64, 0x50, 0x24, 0, 3),

    # The stride rounding: a width that is not a multiple of eight pads by
    # one byte and shifts the origin by three.
    draw("stride-exact",   0x40, 0x30, 0x64, 0x50, 0x24, 0, 3),
    draw("stride-rounded", 0x41, 0x30, 0x64, 0x50, 0x24, 0, 3),

    draw("req2",           0x96, 0x96, 0x64, 0x50, 0x24, 0, 2, one_record=True),
    draw("req3-unclamped", 0xC0, 0x60, 0x64, 0x50, 0x24, 0, 3),
    draw("req1-clamped",   0xC0, 0xC0, 0x64, 0x50, 0x24, 0, 1),
    draw("req0",           0x96, 0x96, 0x64, 0x50, 0x24, 0, 0),
    # The three byte arguments arrive as words with a high byte the caller
    # never meant to send (see app_transform.c). Both sides must ignore it:
    # the original reads them with MOV.B at the odd offset, H'2199B8 and its
    # two neighbours, and H'21A95E.
    draw("high-bytes",     0x96, 0x96, 0x64, 0x50, 0x0124, 0x0100, 0x0101),
    draw("centre-offset",  0x96, 0x96, 0x64, 0x50, 0x24, 0, 1,
         centre_x=0x0A, centre_y=0xF6),
    draw("tall-narrow",    0x20, 0x90, 0x64, 0x50, 0x24, 0, 3),
    draw("small-design",   0x96, 0x96, 0x08, 0x06, 0x24, 0, 1),
    draw("big-design",     0x96, 0x96, 0x400, 0x300, 0x24, 0, 1),

    fit("screen",          0x240, 0x3E, 0x240, 0x3E, 0x64, 0x50, 3),
    fit("half-size",       0x240, 0x3E, 0x120, 0x20, 0x64, 0x50, 3),
    fit("wide",            0x240, 0x3E, 0x240, 0x10, 0x64, 0x50, 3),
    fit("tall",            0x240, 0x3E, 0x40,  0x3E, 0x64, 0x50, 3),
    fit("small-design",    0x240, 0x3E, 0x240, 0x3E, 0x08, 0x06, 3),
    fit("big-design",      0x240, 0x3E, 0x240, 0x3E, 0x400, 0x300, 3),
    dict(fit("req1", 0x240, 0x3E, 0x240, 0x3E, 0x64, 0x50, 1),
         steps=200000000),   # H'21B0FA is expensive on this path
    fit("req2",            0x240, 0x3E, 0x240, 0x3E, 0x64, 0x50, 2, one_record=True),
    fit("req0",            0x240, 0x3E, 0x240, 0x3E, 0x64, 0x50, 0),
    fit("high-bytes",      0x240, 0x3E, 0x240, 0x3E, 0x64, 0x50, 0x0103),
    fit("narrow-box",      0x40,  0x20, 0x40,  0x20, 0x64, 0x50, 3),

    # The row copy. The COLOUR index picks the operator, not the source or
    # the destination: 0 stores, 1 ORs, anything else XORs.
    copy("req1-store",     COPY_SIZE, 0x00, 1),
    copy("req1-or",        COPY_SIZE, 0x01, 1),
    copy("req1-xor",       COPY_SIZE, 0x02, 1),
    copy("req1-xor-high",  COPY_SIZE, 0xFF, 1),
    copy("req1-size-0",    0x0000,    0x00, 1),
    copy("req1-size-1",    0x0001,    0x01, 1),
    copy("req1-gate-886",  COPY_SIZE, 0x00, 1, gate886=0x01),
    copy("req1-gate-89E",  COPY_SIZE, 0x00, 1, gate89E=0x01),
    copy("req2",           COPY_SIZE, 0x03, 2, box=drawing(6, 5, {(2, 3), (4, 5)})),
    copy("req2-colour0",   COPY_SIZE, 0x00, 2, box=drawing(6, 5, {(2, 3), (4, 5)})),
    copy("req3-skip",      COPY_SIZE, 0x00, 3),
    copy("req3-or",        COPY_SIZE, 0x01, 3),
    copy("req3-xor",       COPY_SIZE, 0x02, 3),
    copy("req3-size-0",    0x0000,    0x01, 3),
    copy("req0",           COPY_SIZE, 0x01, 0),
    copy("req4",           COPY_SIZE, 0x01, 4),
    # Both byte arguments arrive as words; only the low bytes are read.
    copy("high-bytes",     COPY_SIZE, 0x7F01, 0x7F01),

    # The bounding-box scan. One-based rows and columns, and the accumulators
    # start crossed, so an empty drawing gives a 1x1 box at the bottom right.
    pack("single-pixel",   0x00, 6, 5, {(3, 4)}),
    pack("full-width",     0x00, 6, 5, {(3, 1), (3, 6)}),
    pack("full-height",    0x00, 6, 5, {(1, 4), (5, 4)}),
    pack("corners",        0x00, 6, 5, {(1, 1), (5, 6)}),
    pack("whole",          0x00, 8, 8, {(r, c) for r in range(1, 9)
                                        for c in range(1, 9)}),
    pack("empty",          0x00, 6, 5, set()),
    pack("top-left",       0x00, 6, 5, {(1, 1)}),
    pack("bottom-right",   0x00, 6, 5, {(5, 6)}),
    pack("one-row",        0x00, 6, 1, {(1, 2), (1, 5)}),
    pack("one-column",     0x00, 1, 5, {(2, 1), (4, 1)}),
    pack("zero-stride",    0x00, 0, 5, set()),
    pack("zero-rows",      0x00, 6, 0, set()),
    # Colour 0 resets the write pointer; every colour after it appends, and
    # H'021EF0 takes the running total of the records before it.
    pack("append-1",       0x01, 6, 5, {(2, 3), (4, 5)}),
    pack("append-7",       0x07, 6, 5, {(2, 3), (4, 5)}),

    # The reducer. Three bits of eight is the threshold, so H'03 (two bits)
    # must give nothing and H'07 (three) must give everything.
    down("zero"),
    down("full",           (0, SRC_LEN, 0xFF)),
    down("two-bits",       (0, SRC_LEN, 0x03)),
    down("three-bits",     (0, SRC_LEN, 0x07)),
    down("four-bits",      (0, SRC_LEN, 0x55)),
    down("one-bit",        (0, SRC_LEN, 0x80)),
    down("seven-bits",     (0, SRC_LEN, 0xFE)),
    # Bit order within an output byte: source bytes 0..7 of row 0 carry
    # popcounts 0,1,2,3,4,5,6,7, so the first output byte must be H'1F.
    down("bit-order",      (0, 1, 0x00), (1, 1, 0x80), (2, 1, 0xC0),
                           (3, 1, 0xE0), (4, 1, 0xF0), (5, 1, 0xF8),
                           (6, 1, 0xFC), (7, 1, 0xFE)),
    # Row and byte indexing at both ends of the source.
    down("first-byte",     (0, 1, 0xFF)),
    down("last-byte",      (SRC_LEN - 1, 1, 0xFF)),
    down("last-row",       (0x3D * 0x48, 0x48, 0xFF)),
    down("row-stripes",    (0x48, 0x48, 0xFF), (3 * 0x48, 0x48, 0x07),
                           (5 * 0x48, 0x48, 0x03)),
    # The 72 source bytes of a row are 9 output bytes; this sets the last
    # eight of a row and nothing else, so only the ninth output byte moves.
    down("row-tail",       (0x48 - 8, 8, 0xFF)),

    notify("req1",         0x01),
    notify("req2",         0x02),
    notify("req3",         0x03),
    notify("req0",         0x00),
    notify("gate-886",     0x01, gate886=0x01),
    notify("gate-89E",     0x01, gate89E=0x01),
    notify("req2-gate",    0x02, gate89E=0xFF),
]

spec = {
  "_comment": [
    "Checks the two design preview rasterisers in app_preview.c against the",
    "originals with tool/compare_routines.dart.",
    "",
    "  H'21999A  preview_draw      scale, rotate and mirror",
    "  H'21A948  preview_draw_fit  scale only",
    "  H'21A918  bitmap_clear      and H'21A8E2 bitmap_clear_tail",
    "",
    "Each case seeds the same small design stitch_routines.json uses -- one",
    "of each escape kind, ending in the H'80 H'81 terminator -- and fills the",
    "whole 72,000-byte bitmap at H'04D2D0 with H'5A, so both the clears and",
    "every plotted bit are compared. The working state at H'FFFDE6-H'FFFE5F",
    "is poisoned the same way.",
    "",
    "The seven arguments are placed twice, once in the module's convention",
    "and once in GCC's: see the generator. The stack offsets are from the",
    "return address, so H'4 is the first pushed argument on the original's",
    "side and the fourth parameter on the rebuild's.",
    "",
    "The rotation cases walk the byte in five-degree steps around H'24, which",
    "is upright, including the two ends of its range; the width cases walk",
    "the three bands the drawing changes behaviour in (25 and under draws",
    "every second stitch, 26 to 129 alternates the line step between a half",
    "pixel and a whole one, 130 and over does neither).",
    "",
    "Nothing is stubbed. H'21B414, which request 2 hands off to, waits for",
    "H'020886 and H'02089E to go clear, and both are ordinary work-RAM bytes",
    "the cases seed clear. It can only run once per case, though: the call",
    "ends in session_notify, which raises H'020886 again, so draw/req2 and",
    "fit/req2 use a design that is nothing but the terminator.",
    "",
    "H'20022A is polled once per stitch. It returns at once here because both",
    "SSRs are seeded with TDRE clear -- the boot ROM's serial service does",
    "nothing on a pass where the transmitter is busy -- which is what makes",
    "these two routines terminate under the harness at all.",
    "",
    "  dart run ../tool/compare_routines.dart \\",
    "    EmbroideryModule/application/preview_routines.json"
  ],
  "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
  "rebuiltImage": "/tmp/emb_merged.bin",
  "symbols": "EmbroideryModule/application/app.sym",
  "cases": cases,
}
open('preview_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
