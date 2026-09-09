#!/usr/bin/env python3
"""Build cardleaf_routines.json: the leaves the card sequencers call.

    cd EmbroideryModule/application && python3 gen_cardleaf_cases.py

H'80 H'81 AND H'80 H'88 ARE DIFFERENT TERMINATORS -- H'88 ends a design and
H'81 ends a block -- so the designs here come in both shapes, and in a
two-block shape with an H'81 join in the middle, or every walker would look
the same.

The two flash-driver sources at H'21CA22 and H'21CAEC are stubbed, not the
loaders that copy them: the loaders are C now. The stub RECORDS -- a bare
RTS leaves the page each loader was handed invisible.

STACK OFFSETS ARE FROM SP AT THE CALL, not from inside the routine. At entry
[SP] is the return address and [SP+4] the first stacked argument, whatever
the routine pushes afterwards -- H'20E4BA reads its own at H'14 because it
has sixteen bytes of pushes in front of it, and seeding H'14 puts the value
four words past where it looks.
"""
import json

import casestub

# One block, ended as a design.
ONE = [0x05, 0x03, 0xFB, 0xFE,
       0x80, 0x01, 0x11, 0x12,
       0x02, 0x02, 0x04, 0x04,
       0x80, 0x88]
# One block, ended as a block.
BLOCK = ONE[:-1] + [0x81]
# Two blocks: a join, then more, then the end.
TWO = [0x05, 0x03, 0xFB, 0xFE,
       0x80, 0x81,
       0x06, 0x07, 0x08, 0x09,
       0x80, 0x03, 0x21, 0x22,
       0x80, 0x88]
# Three, to give block_extent an inner one to measure.
THREE = [0x01, 0x02, 0x03, 0x04,
         0x80, 0x81,
         0x05, 0x06, 0x07, 0x08,
         0x80, 0x81,
         0x09, 0x0A,
         0x80, 0x88]
NO_END = [0x33] * 0x40
# An escape whose operands hide an H'80 H'81. Costing three bytes instead of
# four lands ON that pair and records a block that is not there.
MISALIGN = [0x05, 0x03,
            0x80, 0x01, 0x11, 0x80, 0x81,
            0x02, 0x02,
            0x80, 0x88]
# A design whose end is further out than the short bound reaches.
FAR = [0x11, 0x22] * 0x80 + [0x80, 0x88]
# An H'08 command whose operands are themselves an H'80 H'88: counting them
# as a delta walks straight past the end.
CMD08 = [0x01, 0x02,
         0x80, 0x08, 0x80, 0x88,
         0x03, 0x04,
         0x80, 0x88]

def seeds(design=None, saved=None, card=None, limit=0x0080, ed9=0x02,
          term=None,
          attr=0x00, blocks=0x03, dx=0x0000, dy=0x0000, out=0x00020440,
          stub=True, edd=0x00, e8e=0x00, fac=0x00, fb2=0x00000010,
          edd2=0x0000, e782=0x0011, edee=0x0011, e784=0x0022, edf0=0x0022):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00); b(0xFFFFD2, 0x00); b(0xFFFFD7, 0x00)
    b(0xFFFF27, 0x00); b(0xFFFF2F, 0x00)
    for i in range(0x10):
        b(0xFFFF20 + i, 0x5A)
    b(0xFFFED9, ed9); b(0xFFFEDD, edd)
    w(0xFFFED4, 0x0000)

    # The fills first, the scalars after -- see gen_stream_cases.py.
    for i in range(0x60):
        b(0x028F48 + i, 0x5A)
        b(0x04D2D0 + i, 0x5A)
        b(0x250000 + i, 0x5A)
        b(0x260000 + i, 0x5A)
    for i in range(0x20):
        b(0x020440 + i, 0x5A)
    for i in range(0x10):
        b(0x04E68B + i, 0x5A)

    l(0x020764, limit)
    b(0x020402, blocks)
    b(0x0240B8 + 0x05, attr)            # item_attr3_query
    b(0x020422, 0x02)
    b(0x0201DC + 0x24, 0x05)
    w(0x021DD6, 0x0002)                 # the DMAC, for anything that moves
    l(0x021CB4, 0x00250000)

    for i, v in enumerate(design if design is not None else ONE):
        b(0x028F48 + i, v)
    # A DESIGN LONGER THAN 64K, without seeding 64K. `term` puts the H'80
    # H'88 at one chosen offset and the walk crosses whatever the dump
    # already holds to reach it -- identical on both images. The offset was
    # checked against the walk first, since an escape costs four bytes and
    # not every offset is one the walk steps on. It is what makes the second
    # block of card_write_design, the one at H'038F48, reachable at all.
    if term is not None:
        for i in range(0x40):
            b(0x028F48 + i, 0x33)
        b(0x028F48 + term, 0x80)
        b(0x028F48 + term + 1, 0x88)
    for i, v in enumerate(saved if saved is not None else ONE):
        b(0x04D2D0 + i, v)
    for i, v in enumerate(card if card is not None else ONE):
        b(0x250000 + i, v)

    # The record move_split reads and writes through.
    w(out + 4, dx); w(out + 6, dy); l(out + 8, out + 0x10)
    for i in range(0x40):
        b(out + 0x10 + i, 0x5A)

    # What screen_frame_update touches.
    b(0x028E8E, e8e); b(0x021FAC, fac); l(0x021FB2, fb2)
    w(0x05EDD2, edd2); w(0x04E782, e782); w(0x05EDEE, edee)
    w(0x04E784, e784); w(0x05EDF0, edf0)
    l(0x044E04, 0x00028F48); l(0x044E08, 0x5A5A5A5A)
    l(0x02040A, 0x5A5A5A5A); w(0x04E752, 0x5A5A)
    l(0x05EDD6, 0x00000010); l(0x05EDDA, 0x00000020)
    l(0x05EEB4, 0x00000002); l(0x05EEB8, 0x00000003)
    w(0x05ECF6, 0x5A5A); w(0x05EDD4, 0x5A5A)

    # A RECORDING stub over each driver, not a bare RTS: the loaders take
    # the page they write on the stack, and an RTS makes that invisible --
    # swapping H'250000 for H'260000 in card_write_design then fails
    # nothing. These fifty-eight bytes keep a running sum of (page + source)
    # in H'0204F4 and a call count in H'0204F1; see gen_leaves_cases.py.
    if stub:
        casestub.seed_into(b)
    return s

cases = []

def add(routine, addr, sym, names, result=None, stack=None, regs=None):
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
        if stack:
            st = {}
            for off, (size, key) in stack.items():
                st["H'%04X" % off] = "%d:H'%08X" % (size, args[key])
            c["original"]["stack"] = st
        order = list(regs or []) or (["er6"] if "er6" in args else [])
        for i, key in enumerate(order):
            r_regs["er%d" % i] = "H'%08X" % args[key]
        if o_regs: c["original"]["regs"] = o_regs
        if r_regs: c["rebuilt"]["regs"] = r_regs
        if result:
            c["original"]["result"] = result
            c["rebuilt"]["result"] = {"er6": "er0", "r6": "r0",
                                      "r6l": "r0l"}[result]
        if steps:
            c["steps"] = steps
        cases.append(c)

# ---- H'21CBD8: the second loader --------------------------------------
add("flash_load_alt", "H'21CBD8", "_flash_load_alt",
    [("page-25", dict(a_er6=0x00028F48, a_page=0x00250000)),
     ("page-26", dict(a_er6=0x00028F48, a_page=0x00260000)),
     ("other-source", dict(a_er6=0x0004D2D0, a_page=0x00250000))],
    stack={0x04: (4, "page")}, regs=["page", "er6"])

# ---- H'20E4BA: the block table ----------------------------------------
add("card_block_scan", "H'20E4BA", "_card_block_scan",
    [("one-block",   dict(a_er6=0x00020440, a_at=0x00028F48)),
     ("block-end",   dict(a_er6=0x00020440, a_at=0x00028F48,
                          design=BLOCK, limit=0x0100)),
     ("two-blocks",  dict(a_er6=0x00020440, a_at=0x00028F48, design=TWO)),
     ("three-blocks", dict(a_er6=0x00020440, a_at=0x00028F48,
                           design=THREE)),
     ("from-the-card", dict(a_er6=0x00020440, a_at=0x00250000)),
     ("no-end",      dict(a_er6=0x00020440, a_at=0x00028F48,
                          design=NO_END, limit=0x0020)),
     ("tight-limit", dict(a_er6=0x00020440, a_at=0x00028F48, limit=0x000C)),
     ("limit-exact", dict(a_er6=0x00020440, a_at=0x00028F48, limit=0x000D)),
     ("misaligning-escape",
                     dict(a_er6=0x00020440, a_at=0x00028F48,
                          design=MISALIGN))],
    result="r6l", stack={0x04: (4, "at")}, regs=["er6", "at"])

# ---- the three copies ---------------------------------------------------
add("design_save_copy", "H'20E586", "_design_save_copy",
    [("design-end", dict(design=ONE)),
     ("block-end",  dict(design=BLOCK)),
     ("two-blocks", dict(design=TWO)),
     ("no-end",     dict(design=NO_END, steps=40000000))], result="r6l")
add("design_restore_copy", "H'20E616", "_design_restore_copy",
    [("design-end", dict(saved=ONE)),
     ("block-end",  dict(saved=BLOCK)),
     ("two-blocks", dict(saved=TWO)),
     ("no-end",     dict(saved=NO_END, steps=40000000))], result="r6l")
add("card_page_load", "H'20E762", "_card_page_load",
    [("design-end", dict(card=ONE)),
     ("block-end-carries-on", dict(card=BLOCK, limit=0x0018)),
     ("two-blocks", dict(card=TWO)),
     ("tight-limit", dict(card=ONE, limit=0x0008)),
     ("limit-exact", dict(card=ONE, limit=0x000D))], result="r6l")

# ---- H'20E7F4: overwrite a terminator ---------------------------------
add("design_mark_end", "H'20E7F4", "_design_mark_end",
    [("to-88",      dict(a_er6=0x00028F48, a_mark=0x0088)),
     ("to-81",      dict(a_er6=0x00028F48, a_mark=0x0081)),
     ("block-to-88", dict(a_er6=0x00028F48, a_mark=0x0088, design=BLOCK)),
     ("two-blocks", dict(a_er6=0x00028F48, a_mark=0x0088, design=TWO)),
     ("attr-set",   dict(a_er6=0x00028F48, a_mark=0x0088, attr=0x01)),
     ("attr-set-no-end", dict(a_er6=0x00028F48, a_mark=0x0088, attr=0x01,
                              design=NO_END, steps=60000000)),
     ("no-end",     dict(a_er6=0x00028F48, a_mark=0x0088, design=NO_END,
                         limit=0x0020)),
     ("from-the-card", dict(a_er6=0x00250000, a_mark=0x0081)),
     # The end further out than H'020764 reaches: with the attribute set
     # the bound is H'13880 and it is found, without it the walk overruns
     ("far-end-attr",   dict(a_er6=0x00028F48, a_mark=0x0088, attr=0x01,
                             design=FAR, limit=0x0080, steps=40000000)),
     ("far-end-no-attr", dict(a_er6=0x00028F48, a_mark=0x0088, attr=0x00,
                              design=FAR, limit=0x0080))],
    result="r6l", stack={0x04: (2, "mark")}, regs=["er6", "mark"])

# ---- the two that use the block table ---------------------------------
add("card_write_design", "H'20E6A2", "_card_write_design",
    [("one-block",   dict()),
     ("two-blocks",  dict(design=TWO)),
     ("unstrapped",  dict(ed9=0x00)),
     ("unstrapped-two", dict(ed9=0x00, design=TWO)),
     ("no-end",      dict(design=NO_END, limit=0x0020)),
     # a design that runs past H'038F48, so the second page is written too
     ("two-pages",   dict(term=0x10001, limit=0x11000, steps=40000000)),
     ("two-pages-unstrapped",
                     dict(term=0x10001, limit=0x11000, ed9=0x00,
                          steps=40000000)),
     ("just-under-two-pages",
                     dict(term=0x0FFF1, limit=0x11000, steps=40000000)),
     # the last entry EXACTLY H'038F48, which is the one value the
     # greater-than in that test decides
     ("second-page-exact",
                     dict(term=0x0FFFE, limit=0x11000, steps=40000000)),
     ("second-page-one-over",
                     dict(term=0x0FFFF, limit=0x11000, steps=40000000))],
    result="r6l")
add("design_append_saved", "H'20E22A", "_design_append_saved",
    [("design-plus-design", dict()),
     ("design-plus-block",  dict(saved=BLOCK)),
     ("block-base",         dict(design=BLOCK)),
     ("two-block-base",     dict(design=TWO)),
     ("saved-no-end",       dict(saved=NO_END, limit=0x0040)),
     ("base-no-end",        dict(design=NO_END, limit=0x0020))],
    result="r6l")

# ---- H'20EF18: one block's extent -------------------------------------
add("block_extent", "H'20EF18", "_block_extent",
    [("block-1",     dict(a_er6=0x00020440, a_index=0x0001, card=THREE)),
     ("block-2",     dict(a_er6=0x00020440, a_index=0x0002, card=THREE)),
     ("block-3",     dict(a_er6=0x00020440, a_index=0x0003, card=THREE)),
     ("index-0",     dict(a_er6=0x00020440, a_index=0x0000, card=THREE)),
     ("past-blocks", dict(a_er6=0x00020440, a_index=0x0004, card=THREE)),
     ("no-blocks",   dict(a_er6=0x00020440, a_index=0x0001, card=THREE,
                          blocks=0x00)),
     ("one-block",   dict(a_er6=0x00020440, a_index=0x0001, card=ONE)),
     ("command-08-hides-the-end",
                     dict(a_er6=0x00020440, a_index=0x0001, card=CMD08)),
     ("with-commands",
                     dict(a_er6=0x00020440, a_index=0x0001,
                          card=[0x01, 0x02,
                                0x80, 0x03, 0x0A, 0x0B,
                                0x04, 0x05,
                                0x80, 0x08, 0x0C, 0x0D,
                                0x80, 0x80, 0x11, 0x12,
                                0x80, 0x88]))],
    result="r6l", stack={0x04: (2, "index")}, regs=["er6", "index"])

# ---- H'20F044: split a long move --------------------------------------
add("move_split", "H'20F044", "_move_split",
    [("zero",        dict(a_er6=0x00020440, dx=0x0000, dy=0x0000)),
     ("small",       dict(a_er6=0x00020440, dx=0x0010, dy=0x0020)),
     ("x-just-over", dict(a_er6=0x00020440, dx=0x0080, dy=0x0000)),
     ("x-at-7F",     dict(a_er6=0x00020440, dx=0x007F, dy=0x0000)),
     ("x-long",      dict(a_er6=0x00020440, dx=0x0200, dy=0x0000)),
     ("y-long",      dict(a_er6=0x00020440, dx=0x0000, dy=0x0200)),
     ("both-long",   dict(a_er6=0x00020440, dx=0x0180, dy=0x0140)),
     ("negative",    dict(a_er6=0x00020440, dx=0xFF00, dy=0xFF00)),
     ("negative-at-81", dict(a_er6=0x00020440, dx=0xFF81, dy=0x0000)),
     ("negative-just-over", dict(a_er6=0x00020440, dx=0xFF80, dy=0x0000)),
     ("mixed",       dict(a_er6=0x00020440, dx=0x0100, dy=0xFF00))],
    result="r6l")

# ---- H'22D228: the screen's per-frame work ----------------------------
add("screen_frame_update", "H'22D228", "_screen_frame_update",
    [("gated-off",   dict(edd=0x02)),
     ("plain",       dict(edd=0x00)),
     ("e8e-set",     dict(edd=0x00, e8e=0x04)),
     ("edd2-set",    dict(edd=0x00, edd2=0x0001)),
     ("moved",       dict(edd=0x00, e782=0x0011, edee=0x0022)),
     ("moved-y",     dict(edd=0x00, e784=0x0033, edf0=0x0044)),
     ("both",        dict(edd=0x00, edd2=0x0001, e782=0x0011, edee=0x0022)),
     ("mode-1",      dict(edd=0x00, fac=0x01)),
     ("mode-2",      dict(edd=0x00, fac=0x02)),
     ("mode-3",      dict(edd=0x00, fac=0x03))])

spec = {
    "_comment": [
        "The leaves the card sequencers call. Generated by",
        "gen_cardleaf_cases.py; edit that, not this.",
        "",
        "H'80 H'88 ends a design and H'80 H'81 ends a BLOCK, and which of",
        "the two a walker stops on is most of what separates these. The",
        "designs come in both shapes and in a two-block shape with a join",
        "in the middle.",
        "",
        "The stubs are on the two flash DRIVERS at H'21CA22 and H'21CAEC,",
        "not on the loaders that copy them: the loaders are C now.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('cardleaf_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
