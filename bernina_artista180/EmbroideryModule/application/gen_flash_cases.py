#!/usr/bin/env python3
"""Build flash_routines.json: the leaves below the block movers.

    cd EmbroideryModule/application && python3 gen_flash_cases.py

THE MIX TABLES ARE NOT SEEDED. H'22FF62, H'230062, H'230162 and H'230262 are
four 256-byte tables in the original's own code region, which mergeapp leaves
alone, so both images read the same bytes and a case decides which table an
index went to without anyone having to lay one down.

H'021DCE's low byte reaching H'FC is what makes stream_put take a new slot,
so its cases walk the offset up to that boundary and one either side of it.
"""
import json

def seeds(dd6=0x0002, cb4=0x00250000, cac=0x00250100, cb0=0x00000300,
          e0=0x00, f2=0xFFFFFC00, bitmap=0x00, off=0x0010, count=0x00001234,
          mode=0x00, w=0x06, h=0x05, src=0x00230388, text=None, at=0x00250100,
          link=0x00000200):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w16(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00); b(0xFFFFD2, 0x00); b(0xFFFFD7, 0x00)
    b(0xFFFED9, 0x02)
    b(0xFFFF27, 0x00); b(0xFFFF2F, 0x00)
    for i in range(0x10):
        b(0xFFFF20 + i, 0x5A)

    # The fills first, the scalars after them -- see gen_stream_cases.py.
    for i in range(0x100):
        b(0x021CCE + i, 0x5A)
    for i in range(0x120):
        b(0x021DD8 + i, 0xA0 + (i & 0x1F))
    for i in range(0x80):
        b(0x020D42 + i, 0xC0 + (i & 0x1F))
    for i in range(0x100):
        b(0x020904 + i, bitmap)
    for i in range(0x40):
        b(0x0208BF + i, 0x70 + i)
    for i in range(0x30):
        b(0x021F8C + i, 0x11 + i)
    for i in range(0x40):
        b(0x0208E1 + i, 0x5A)
    for i in range(0x20):
        b(0x0208F6 + i, 0x5A)

    w16(0x021DD6, dd6)
    l(0x021CB4, cb4); l(0x021CAC, cac); l(0x021CB0, cb0)
    l(0x021DCA, 0x5A5A5A5A); w16(0x021DCE, off); l(0x021DD2, count)
    b(0x0208E0, e0); l(0x0208F2, f2); l(0x0208EE, 0x00000080)
    b(0x0208EC, 0x04); b(0x0208DF, 0x00)
    w16(0x0208BC, 0x0143); b(0x0208BE, 0x5A)
    b(0x020D46, w); b(0x020D47, h); b(0x020D48, mode)
    l(0x020D06, 0x00000100)

    # The card: a page of data with a link at H'FC and a second after it.
    for i in range(0x400):
        b(cb4 + i, 0x30 + (i & 0x3F))
    l(cb4 + 0x0FC, link)
    l(cb4 + 0x1FC, 0x00000000)
    l(cb4 + 0x2FC, 0x00000000)
    l(cb4 + 0x3FC, 0x00000000)

    # The flash window the erase writes into.
    for i in range(0x10):
        b(0x400000 + i, 0x5A)
    b(0x405555, 0x5A); b(0x402AAA, 0x5A)

    # THE RECORD READER TAKES ITS MODE AND SIZE OFF THE STREAM. Its first
    # act is to read seven bytes over H'020D42, so H'020D46, H'020D47 and
    # H'020D48 are gone before it looks at them -- what decides the arm is
    # bytes four, five and six of the page the stream is on. Seeding only
    # the descriptor, which an earlier version did, left every case on a
    # mode of H'46 and every one of them refused.
    b(cac + 4, w); b(cac + 5, h); b(cac + 6, mode)

    # A string for the copy, where an unseeded one would be the dump's.
    if text is not None:
        for i, c in enumerate(text):
            b(src + i, c)
    return s

cases = []

def add(routine, addr, sym, names, result=None, regs=None):
    for nm, kw0 in names:
        kw = dict(kw0)
        args = {}
        for k in list(kw):
            if k.startswith("a_"):
                args[k[2:]] = kw.pop(k)
        steps = kw.pop("steps", None)
        c = {"name": routine + "/" + nm, "seed": seeds(**kw),
             "original": {"addr": addr}, "rebuilt": {"symbol": sym}}
        o_regs, r_regs = {}, {}
        if "er6" in args:
            o_regs["er6"] = "H'%08X" % args["er6"]
        for reg, key in (regs or {}).items():
            o_regs[reg] = "H'%08X" % args[key]
        for i, key in enumerate(["er6"] + list((regs or {}).keys())):
            pass
        # The reconstruction takes its arguments in ER0, ER1, ER2 in the
        # order they are named here.
        order = kw0.pop("order", None) or (["er6"] + list((regs or {}).keys()))
        for i, key in enumerate(order):
            if key in args:
                r_regs["er%d" % i] = "H'%08X" % args[key]
        if o_regs: c["original"]["regs"] = o_regs
        if r_regs: c["rebuilt"]["regs"] = r_regs
        if result:
            c["original"]["result"] = result
            c["rebuilt"]["result"] = {"er6": "er0", "r6": "r0",
                                      "r6l": "r0l", "er2": "er0",
                                      "er3": "er0"}[result]
        if steps:
            c["steps"] = steps
        cases.append(c)

# ---- strcpy -----------------------------------------------------------
# H'22F1CE takes the destination in ER6 and the source stacked; the harness
# hands the reconstruction both in registers.
for nm, kw in (("short",    dict(text=b"AB\x00")),
               ("empty",    dict(text=b"\x00")),
               ("long",     dict(text=b"BERNINA ARTISTA\x00")),
               ("embedded", dict(text=b"A\x00B\x00"))):
    cases.append({
        "name": "string_copy/" + nm, "seed": seeds(**kw),
        "original": {"addr": "H'22F1CE", "result": "er6",
                     "regs": {"er6": "H'000208F6"},
                     "stack": {"H'0004": "4:H'00230388"}},
        "rebuilt": {"symbol": "_string_copy", "result": "er0",
                    "regs": {"er0": "H'000208F6", "er1": "H'00230388"}}})

# ---- the two mixing steps ---------------------------------------------
MIX = [("zero",      dict(a_er6=0x00000000, a_er2=0x00000000,
                          a_er3=0x00000000)),
       ("ones",      dict(a_er6=0xFFFFFFFF, a_er2=0xFFFFFFFF,
                          a_er3=0xFFFFFFFF)),
       ("carry",     dict(a_er6=0x000000FF, a_er2=0x12345678,
                          a_er3=0x00000001)),
       ("mixed",     dict(a_er6=0x89ABCDEF, a_er2=0x01020304,
                          a_er3=0x05060708)),
       ("high-byte", dict(a_er6=0xFF000000, a_er2=0x00000000,
                          a_er3=0x00000000)),
       ("rotates",   dict(a_er6=0x00000001, a_er2=0xE0000000,
                          a_er3=0x00000000))]
add("mix_er2", "H'200300", "_mix_er2", MIX, result="er2",
    regs={"er2": "er2", "er3": "er3"})
add("mix_er3", "H'200340", "_mix_er3", MIX, result="er3",
    regs={"er2": "er2", "er3": "er3"})

# ---- the flash commands ------------------------------------------------
add("flash_chip_erase", "H'216A08", "_flash_chip_erase",
    [("plain", dict())])
add("flash_write_arm", "H'216B54", "_flash_write_arm",
    [("chip-25",   dict(a_er6=0x00250000)),
     ("chip-25-offset", dict(a_er6=0x002500C3)),
     ("chip-26",   dict(a_er6=0x00261234)),
     ("chip-40",   dict(a_er6=0x00400000)),
     ("chip-c0",   dict(a_er6=0x00C0FFFF))])

# H'216B8C polls the same byte twice and loops while they differ. NOTHING IN
# A STOPPED MACHINE CHANGES BETWEEN TWO READS, so the two always agree, the
# count is always zero and the answer is always 1 -- the poll, the delay and
# the answer of 0 have no case. The timer and serial registers are tried
# here as well as ordinary RAM, in case one of them moved; none does.
add("flash_write_wait", "H'216B8C", "_flash_write_wait",
    [("ram",        dict(a_er6=0x00021DD8)),
     ("card",       dict(a_er6=0x00250040)),
     ("flash",      dict(a_er6=0x00400000)),
     ("timer-tcnt", dict(a_er6=0x00FFFF6A)),
     ("serial-ssr", dict(a_er6=0x00FFFFB4)),
     ("dma-status", dict(a_er6=0x00FFFF27))], result="r6")

add("flash_page_program", "H'216BD8", "_flash_page_program",
    [("aligned",   dict(a_er6=0x00250000)),
     ("mid-page",  dict(a_er6=0x002500C3)),
     ("next-page", dict(a_er6=0x00250100)),
     ("software",  dict(a_er6=0x00250000, dd6=0x0001)),
     ("idle",      dict(a_er6=0x00250000, dd6=0x0000))])

# ---- the stream writer -------------------------------------------------
add("stream_put", "H'217B92", "_stream_put",
    [("plain",        dict(a_er6=0x00000041, off=0x0010)),
     ("zero-byte",    dict(a_er6=0x00000000, off=0x0010)),
     ("at-zero",      dict(a_er6=0x00000041, off=0x0000)),
     # H'FB steps to H'FC, which is the boundary that takes a new slot
     ("one-short",    dict(a_er6=0x00000041, off=0x00FA)),
     ("at-the-boundary", dict(a_er6=0x00000041, off=0x00FB)),
     ("one-past",     dict(a_er6=0x00000041, off=0x00FC)),
     # and it fires on the LOW byte, so again at H'1FB
     ("second-page",  dict(a_er6=0x00000041, off=0x01FB)),
     ("boundary-full-bitmap",
                      dict(a_er6=0x00000041, off=0x00FB, bitmap=0xFF)),
     ("boundary-software",
                      dict(a_er6=0x00000041, off=0x00FB, dd6=0x0001)),
     ("boundary-idle",
                      dict(a_er6=0x00000041, off=0x00FB, dd6=0x0000))],
    result="r6")

# ---- the record reader -------------------------------------------------
add("stream_read_record", "H'217FB6", "_stream_read_record",
    [("mode-00",  dict(mode=0x00, cac=0x00250010)),
     ("mode-10",  dict(mode=0x10, cac=0x00250010)),
     ("mode-20",  dict(mode=0x20, cac=0x00250010)),
     ("mode-5A-refused", dict(mode=0x5A, cac=0x00250010)),
     # H'0E40 is where it stops STORING the bitmap and only drops it
     ("under-the-cap", dict(mode=0x00, w=0x3C, h=0x3C, cac=0x00250010,
                            steps=40000000)),
     ("over-the-cap",  dict(mode=0x00, w=0x3D, h=0x3D, cac=0x00250010,
                            steps=40000000)),
     # H'0E40 exactly is still stored; H'0E41 is the first that is dropped,
     # and H'29 times H'59 is the only pair of bytes that reaches it
     ("cap-exact",     dict(mode=0x00, w=0x40, h=0x39, cac=0x00250010,
                            steps=40000000)),
     ("cap-one-over",  dict(mode=0x00, w=0x29, h=0x59, cac=0x00250010,
                            steps=40000000)),
     ("at-the-cap",    dict(mode=0x20, w=0x10, h=0x13, cac=0x00250010,
                            steps=40000000)),
     ("empty-bitmap",  dict(mode=0x00, w=0x00, h=0x00, cac=0x00250010)),
     # A count with its top bit set. The compare against H'0E40 is SIGNED,
     # so H'FF times H'81 reads as negative and takes the STORING arm --
     # thirty-three thousand bytes of it -- where an unsigned compare would
     # have dropped them.
     ("count-negative", dict(mode=0x00, w=0xFF, h=0x81, cac=0x00250010,
                             steps=60000000)),
     ("across-a-page", dict(mode=0x00, cac=0x002500F0))], result="r6")

spec = {
    "_comment": [
        "The leaves below the block movers. Generated by",
        "gen_flash_cases.py; edit that, not this.",
        "",
        "The four 256-byte tables the mixing steps index -- H'22FF62,",
        "H'230062, H'230162 and H'230262 -- are in the original's own code",
        "region, which mergeapp leaves alone, so both images read the same",
        "bytes and no case has to seed them.",
        "",
        "The mode byte the record reader acts on is H'020D48, and the seven",
        "header bytes it reads over it come from the stream -- so the mode",
        "and size a case wants have to be seeded into bytes four, five and",
        "six of the card page the stream is on, not into the descriptor.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('flash_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
