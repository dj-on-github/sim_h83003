#!/usr/bin/env python3
"""Build stream_routines.json: the block movers and stream readers.

    cd EmbroideryModule/application && python3 gen_stream_cases.py

SIX OF THESE TAKE THEIR ARGUMENTS ON THE STACK, which the reconstruction
takes in registers. The harness's "stack" field puts a value at an offset
from SP on the original's side while "regs" puts the same value in ER0/ER1/
ER2 on the rebuilt one; at entry the layout is [return address, 4][first
argument, 4][second, 2 or 4], so the offsets are 4 and 8.

H'021DD6 picks how a block moves: 2 hands it to the DMAC, 1 stages each page
through H'021DD8 and programs it back, anything else does nothing. Cases run
both, because on the H'021DD6 = 1 path most of these change no byte the
harness can see and would decide nothing.
"""
import json

def seeds(dd6=0x0002, cb4=0x00250000, cac=0x00250100, e0=0x00,
          f2=0xFFFFFC00, bitmap=0x00, mode=0x00, w=0x06, h=0x05,
          dd2=0x00001234, d06=0x00000100, ticks=0x04, at=0x00250100,
          link=0x00000200, hdr=0x0143, pal=0x11):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w16(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00); b(0xFFFFD2, 0x00); b(0xFFFFD7, 0x00)
    b(0xFFFED9, 0x02)
    # The DMAC, idle, and its four registers poisoned so what a mover
    # programmed into them is compared.
    b(0xFFFF27, 0x00); b(0xFFFF2F, 0x00)
    for i in range(0x10):
        b(0xFFFF20 + i, 0x5A)

    # THE FILLS GO FIRST. H'021CCE runs H'120 bytes, which reaches H'021DED
    # -- over H'021DD2 and over H'021DD6, the byte that says how a block
    # moves. Seeded before the fill it read back H'5A5A, which is neither 1
    # nor 2, and every block_write case did nothing at all.
    for i in range(0x100):
        b(0x021CCE + i, 0x5A)
    for i in range(0x120):
        b(0x021DD8 + i, 0xA0 + (i & 0x1F))
    for i in range(0x60):
        b(0x020D42 + i, 0xC0 + (i & 0x1F))
    for i in range(0x120):
        b(0x021B8A + i, 0x90 + (i & 0x1F))
    for i in range(0x100):
        b(0x020904 + i, bitmap)
    for i in range(0x40):
        b(0x0208BF + i, 0x70 + i)
    for i in range(0x30):
        b(0x021F8C + i, pal + i)

    w16(0x021DD6, dd6)
    l(0x021CB4, cb4); l(0x021CAC, cac); l(0x021CB0, 0x5A5A5A5A)
    l(0x021DD2, dd2); w16(0x021CCC, 0x0001); w16(0x021DCE, 0x5A5A)
    b(0x0208E0, e0); l(0x0208F2, f2); l(0x0208EE, 0x00000080)
    b(0x0208EC, ticks); b(0x0208DF, 0x00); b(0x0208ED, 0x5A)
    w16(0x0208BC, hdr); b(0x0208BE, 0x5A)
    w16(0x020902, 0xFFFF)

    b(0x020D46, w); b(0x020D47, h); b(0x020D48, mode)
    l(0x020D06, d06)

    # The card. A page of data with a link at H'FC, and a second page after
    # it, so the stream reader has a chain to follow.
    for i in range(0x400):
        b(cb4 + i, 0x30 + (i & 0x3F))
    l(cb4 + 0x0FC, link)
    l(cb4 + 0x1FC, 0x00000000)
    l(cb4 + 0x2FC, 0x00000000)
    # A chain head in a page the seeds do not otherwise cover still
    # needs its link, or the walk follows whatever the dump holds.
    l(cb4 + 0x10FC, 0x00000000)
    l(cb4 + 0x11FC, 0x00000000)
    for i in range(0x40):
        b(cb4 + 0x400 + i, 0x5A)

    return s

cases = []

def add(routine, addr, sym, names, result=None, stack=None, regs=None):
    """`stack` maps an offset to (size, key) and `regs` a rebuilt register to
    the same key -- the two ways the same argument reaches the two sides."""
    for nm, kw0 in names:
        kw = dict(kw0)          # the same list is used twice; do not eat it
        args = {}
        for k in list(kw):
            if k.startswith("a_"):
                args[k[2:]] = kw.pop(k)
        steps = kw.pop("steps", None)
        er6 = args.get("er6")
        c = {"name": routine + "/" + nm, "seed": seeds(**kw),
             "original": {"addr": addr}, "rebuilt": {"symbol": sym}}
        o_regs, r_regs = {}, {}
        if er6 is not None:
            o_regs["er6"] = "H'%08X" % er6
            if not regs or "er0" not in regs:
                r_regs["er0"] = "H'%08X" % er6
        if stack:
            st = {}
            for off, (size, key) in stack.items():
                st["H'%04X" % off] = "%d:H'%08X" % (size, args[key])
            c["original"]["stack"] = st
        if regs:
            for reg, key in regs.items():
                r_regs[reg] = "H'%08X" % args[key]
        if o_regs: c["original"]["regs"] = o_regs
        if r_regs: c["rebuilt"]["regs"] = r_regs
        if result:
            c["original"]["result"] = result
            c["rebuilt"]["result"] = {"er6": "er0", "r6": "r0", "r6l": "r0l",
                                      "er6l": "er0l"}[result]
        if steps:
            c["steps"] = steps
        cases.append(c)

# ---- the one-liner ----------------------------------------------------
add("pointer_ok", "H'2169F6", "_pointer_ok",
    [("zero",       dict(a_er6=0x00000000)),
     ("just-under", dict(a_er6=0x00DFFFFE)),
     ("at-bound",   dict(a_er6=0x00DFFFFF)),
     ("just-over",  dict(a_er6=0x00E00000)),
     ("high",       dict(a_er6=0xFFFFFFFF))], result="r6")

# ---- the two DMAC movers, which are the same twenty instructions -------
MOVER_STACK = {0x04: (4, "dst"), 0x08: (2, "len")}
MOVER_REGS  = {"er1": "dst", "er2": "len"}
MOVER = [("plain",     dict(a_er6=0x00250000, a_dst=0x00021DD8, a_len=0x0100)),
         ("short",     dict(a_er6=0x00250000, a_dst=0x00021DD8, a_len=0x0001)),
         ("zero",      dict(a_er6=0x00250000, a_dst=0x00021DD8, a_len=0x0000)),
         ("other-way", dict(a_er6=0x00021DD8, a_dst=0x00250000, a_len=0x0040)),
         ("busy-then-idle",
                       dict(a_er6=0x00250000, a_dst=0x00021DD8, a_len=0x0100))]
add("dma_move",      "H'216ADC", "_dma_move", MOVER,
    stack=MOVER_STACK, regs=MOVER_REGS)
add("dma_move_copy", "H'21C9DC", "_dma_move_copy", MOVER,
    stack=MOVER_STACK, regs=MOVER_REGS)

add("page_stage_read", "H'216B22", "_page_stage_read",
    [("aligned",   dict(a_er6=0x00250000)),
     ("mid-page",  dict(a_er6=0x002500C3)),
     ("next-page", dict(a_er6=0x00250100)),
     ("software",  dict(a_er6=0x00250000, dd6=0x0001))])

add("block_write", "H'216C0C", "_block_write",
    [("dmac",        dict(a_er6=0x00021CCE, a_dst=0x00250000, a_len=0x0100)),
     ("dmac-short",  dict(a_er6=0x00021CCE, a_dst=0x00250000, a_len=0x0010)),
     ("dmac-offset", dict(a_er6=0x00021CCE, a_dst=0x00250040, a_len=0x0100)),
     ("idle",        dict(a_er6=0x00021CCE, a_dst=0x00250000, a_len=0x0100,
                          dd6=0x0000)),
     ("software",    dict(a_er6=0x00021CCE, a_dst=0x00250000, a_len=0x0040,
                          dd6=0x0001)),
     # a run that starts mid-page, so the first chunk is short
     ("software-split", dict(a_er6=0x00021CCE, a_dst=0x002500C0,
                             a_len=0x0100, dd6=0x0001)),
     ("software-exact", dict(a_er6=0x00021CCE, a_dst=0x00250000,
                             a_len=0x0100, dd6=0x0001))],
    stack=MOVER_STACK, regs=MOVER_REGS)

# ---- the bitmap ---------------------------------------------------------
add("hoop_slot_alloc", "H'216D00", "_hoop_slot_alloc",
    [("all-free",   dict(bitmap=0x00)),
     ("all-taken",  dict(bitmap=0xFF)),
     ("alternating", dict(bitmap=0x55)),
     ("alternating-2", dict(bitmap=0xAA)),
     ("first-taken", dict(bitmap=0x01)),
     ("big-region", dict(bitmap=0x00, e0=0x00, f2=0xFFFFF000)),
     ("big-region-taken", dict(bitmap=0xFF, e0=0x00, f2=0xFFFFF000))],
    result="r6")

# THE CHAIN HEAD IS AN OFFSET, not an address: the page is
# (head & H'FFFF00) plus H'021CB4, so handing it H'250100 looked for a link
# at H'4A01FC and neither side came back.
add("hoop_chain_free", "H'217630", "_hoop_chain_free",
    [("one-page",   dict(a_er6=0x00000100)),
     ("two-pages",  dict(a_er6=0x00000000, link=0x00000200)),
     ("chain-ends-at-once", dict(a_er6=0x00000000, link=0x00000000)),
     ("software",   dict(a_er6=0x00000100, dd6=0x0001)),
     ("idle",       dict(a_er6=0x00000100, dd6=0x0000)),
     ("bitmap-set", dict(a_er6=0x00000100, bitmap=0xFF)),
     ("high-slot",  dict(a_er6=0x00001100, bitmap=0xFF)),
     ("other-region", dict(a_er6=0x00000100, bitmap=0xFF,
                           f2=0xFFFFF000)),
     # A slot index the sixteen-bit divide sees as NEGATIVE. The original
     # divides signed, so it rounds toward zero and the byte it reaches is
     # below the bitmap rather than far above it.
     ("negative-slot", dict(a_er6=0x00000100, bitmap=0xFF,
                            f2=0xFF800000)),
     # slot -16 exactly: the signed divide gives group -1 and remainder 0,
     # so the guard PASSES and the byte it clears is H'020902, one word
     # below the bitmap. An unsigned shift would reach H'022902 instead.
     ("slot-minus-16", dict(a_er6=0x00000100, bitmap=0xFF,
                            f2=0xFF001100)),
     # slots 8 to 15 of a group live in the SECOND byte of its word
     ("slot-9",  dict(a_er6=0x00000100, bitmap=0xFF, f2=0xFFFFF800)),
     ("slot-15", dict(a_er6=0x00000100, bitmap=0xFF, f2=0xFFFFF200)),
     ("slot-7",  dict(a_er6=0x00000100, bitmap=0xFF, f2=0xFFFFF900))],
    result="r6")

# ---- the stream ---------------------------------------------------------
add("stream_get", "H'217590", "_stream_get",
    [("plain",        dict(cac=0x00250010)),
     ("last-of-page", dict(cac=0x002500FB)),
     ("at-the-link",  dict(cac=0x002500FC)),
     ("past-the-link", dict(cac=0x002500FE)),
     ("chain-ends",   dict(cac=0x002500FC, link=0x00000000)),
     ("chain-bad",    dict(cac=0x002500FC, link=0x00F00000)),
     ("poisoned",     dict(cac=0xFFFFFFFF))], result="r6l")

add("stream_seek", "H'217AA8", "_stream_seek",
    [("zero",       dict(a_er6=0x00000000)),
     ("short",      dict(a_er6=0x00000010)),
     ("one-page",   dict(a_er6=0x000000FC)),
     ("page-and-a-bit", dict(a_er6=0x00000120)),
     ("two-pages",  dict(a_er6=0x000001F8)),
     ("off-the-end", dict(a_er6=0x000001F8, link=0x00F00000))], result="r6")

add("region_clear", "H'217C62", "_region_clear",
    [("dmac",     dict(dd6=0x0002, steps=40000000)),
     ("software", dict(dd6=0x0001)),
     ("idle",     dict(dd6=0x0000)),
     ("dmac-other-base", dict(dd6=0x0002, cb4=0x00C00000,
                              steps=40000000))], result="r6")

add("stream_put_block", "H'217CE8", "_stream_put_block",
    [("zero",   dict(a_er6=0x00020D42, a_len=0x00000000)),
     ("one",    dict(a_er6=0x00020D42, a_len=0x00000001)),
     ("twenty", dict(a_er6=0x00020D42, a_len=0x00000014)),
     ("other-source", dict(a_er6=0x00021B8A, a_len=0x00000010))],
    result="er6", stack={0x04: (4, "len")}, regs={"er1": "len"})

add("stream_put_stacked", "H'2185E4", "_stream_put_stacked",
    [("zero",   dict(a_er6=0x00020D42, a_len=0x00000000)),
     ("twenty", dict(a_er6=0x00020D42, a_len=0x00000014))],
    result="r6", stack={0x04: (4, "len")}, regs={"er0": "len", "er1": "er6"})

add("stream_put_design", "H'218602", "_stream_put_design",
    [("plain", dict(a_er6=0x00250010)),
     ("terminator-first", dict(a_er6=0x00250010))], result="r6")

add("stream_put_10E", "H'218764", "_stream_put_10E",
    [("plain", dict())], result="r6")

add("stream_put_descriptor", "H'21862A", "_stream_put_descriptor",
    [("mode-00", dict(mode=0x00)),
     ("mode-10", dict(mode=0x10)),
     ("mode-20", dict(mode=0x20)),
     ("mode-00-big", dict(mode=0x00, w=0x10, h=0x08))], result="r6")

add("stream_sync_mode", "H'218080", "_stream_sync_mode",
    [("matches",  dict(a_er6=0x0000, mode=0x00)),
     ("matches-10", dict(a_er6=0x0010, mode=0x10))], result="r6")

add("stream_read_block", "H'218246", "_stream_read_block",
    [("zero",   dict(a_er6=0x00000000, a_dst=0x00021B9E, a_len=0x00000000)),
     ("twenty", dict(a_er6=0x00000000, a_dst=0x00021B9E, a_len=0x00000014)),
     ("seeked", dict(a_er6=0x00000010, a_dst=0x00021B9E, a_len=0x00000014)),
     ("across-a-page",
                dict(a_er6=0x000000F0, a_dst=0x00021B9E, a_len=0x00000020)),
     ("seek-fails",
                dict(a_er6=0x000001F8, a_dst=0x00021B9E, a_len=0x00000014,
                     link=0x00F00000))],
    result="r6", stack={0x04: (4, "dst"), 0x08: (4, "len")},
    regs={"er0": "dst", "er1": "len", "er2": "er6"})

add("card_defaults", "H'219130", "_card_defaults",
    [("plain", dict()), ("dmac", dict(dd6=0x0002)),
     ("software", dict(dd6=0x0001)),
     ("bitmap-set", dict(bitmap=0xFF)),
     ("bitmap-set-software", dict(bitmap=0xFF, dd6=0x0001))], result="r6")

add("region_checksum", "H'200380", "_region_checksum",
    [("plain", dict(a_er6=0x00021EE0)),
     ("other-palette", dict(a_er6=0x00021EE0, pal=0x40)),
     ("elsewhere", dict(a_er6=0x00021F00))])

spec = {
    "_comment": [
        "The block movers and stream readers. Generated by",
        "gen_stream_cases.py; edit that, not this.",
        "",
        "The six with stacked arguments use the harness's \"stack\" field on",
        "the original's side and \"regs\" on the rebuilt one: at entry the",
        "layout is [return address][first argument][second], so the offsets",
        "are 4 and 8.",
        "",
        "H'20022C is not here because it is not a routine: it is one slot of",
        "the entry table, `JMP @@H'08:8`, dispatching through the boot ROM's",
        "vector at H'000008.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('stream_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
