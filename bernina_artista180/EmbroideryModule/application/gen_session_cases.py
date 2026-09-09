#!/usr/bin/env python3
"""Write session_routines.json, the cases for app_session.c."""
import json

ITEM  = 2
REC18 = 0x0201DC + 0x12 * ITEM

def base(index=0x05, count=0x03, latch=0x00, attr=0x08, live=None, kept=None,
         kept_index=0x05, kept_count=0x03, fed4=0x0000):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0x020422, ITEM)
    b(REC18, index)
    b(0x0240B8 + index, attr)           # item_attr3_query reads this
    b(0x028243, latch)
    b(0x028244, count)
    b(0x028245, 0x5A)
    b(0x021F72, 0x5A); b(0x021F73, 0x5A)
    l(0x028F44, 0x5A5A5A5A)
    for i in range(0x15):               # H'021F74..H'021F88, clear of the two
        b(0x028246 + i, (live[i] if live and i < len(live) else 0x11 + i))
        b(0x021F74 + i, (kept[i] if kept and i < len(kept) else 0x11 + i))
    # after the loop: H'021F89 and H'021F8A sit just above the copy and an
    # earlier version of this file had the loop overwrite them, so no case
    # actually reached the "nothing changed" answer.
    b(0x021F89, kept_count)
    b(0x021F8A, kept_index)
    w(0xFFFED4, fed4)
    b(0xFFFED9, 0x00)
    b(0xFFFEDD, 0xFF)
    return s

def sync(name, **kw):
    return {"name": "colour_table_sync/" + name, "seed": base(**kw),
            "original": {"addr": "H'21BF82", "result": "er6l"},
            "rebuilt": {"symbol": "_colour_table_sync", "result": "er0l"}}

def latch(name, addr, symbol, seed):
    return {"name": name, "seed": seed,
            "original": {"addr": addr}, "rebuilt": {"symbol": symbol}}

def slot(which, state, fed8=0x00, ident=(0x11, 0x22), off=0x00001234):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)
    b(0xFFFEF5, state if which == 'ident' else 0x00)
    b(0xFFFEF6, state if which == 'offset' else 0x00)
    b(0xFFFED8, fed8)
    b(0x028E7A, ident[0]); b(0x028E7B, ident[1])
    l(0x028E8A, off)
    b(0x020889, 0x5A)
    for i in range(0x20):
        b(0x028E7C + i, 0x5A)
    b(0x02088C, 0x5A); b(0x020886, 0x00); b(0x020887, 0x5A); b(0x020888, 0x5A)
    for i in range(6):
        b(0x02088E + i, 0x5A)
    return s

def de(name, req, fed4=0x0000):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    b(0x0203DE, req)
    b(0x0203FF, 0x5A)
    w(0xFFFED4, fed4)
    b(0xFFFDB7, 0x00)
    return {"name": "request_de_dispatch/" + name, "seed": s,
            "original": {"addr": "H'20DBBA"},
            "rebuilt": {"symbol": "_request_de_dispatch"}}

def home(name, sel, step=0x00, busy_x=0x00, busy_y=0x00):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    b(0xFFFEF0, sel)
    b(0xFFFEE7, step)
    b(0xFFFED2, busy_x)
    b(0xFFFED3, busy_y)
    for a in (0xFFFD50, 0xFFFD51, 0xFFFD52, 0xFFFD53, 0xFFFD54, 0xFFFD55,
              0xFFFD56, 0xFFFD57, 0xFFFD43, 0xFFFD44, 0xFFFD47):
        b(a, 0x5A)
    return {"name": "home_sequence/" + name, "seed": s,
            "original": {"addr": "H'210F08"},
            "rebuilt": {"symbol": "_home_sequence"}}

cases = [
    sync("all-match"),
    sync("one-differs",   live=[0x11, 0x99, 0x13]),
    sync("index-differs", kept_index=0x07),
    sync("count-differs", kept_count=0x02),
    sync("count-zero",    count=0x00),
    sync("count-zero-index-differs", count=0x00, kept_index=0x09),
    sync("long-list",     count=0x14),
    sync("long-list-differs", count=0x14, live=[0x11] * 0x14),
    sync("kept-stale",    kept=[0x99] * 0x15),

    latch("slot_ident_step/idle",   "H'211814", "_slot_ident_step",
                       slot('ident', 0x00)),
    latch("slot_ident_step/state-2-busy",  "H'211814", "_slot_ident_step",
          slot('ident', 0x02, fed8=0x20)),
    latch("slot_ident_step/state-2-idle",  "H'211814", "_slot_ident_step",
          slot('ident', 0x02, fed8=0x00)),
    latch("slot_ident_step/state-3",       "H'211814", "_slot_ident_step",
          slot('ident', 0x03)),
    latch("slot_offset_step/idle",         "H'2117A2", "_slot_offset_step",
          slot('offset', 0x00)),
    latch("slot_offset_step/state-2-busy", "H'2117A2", "_slot_offset_step",
          slot('offset', 0x02, fed8=0x20)),
    latch("slot_offset_step/state-2-idle", "H'2117A2", "_slot_offset_step",
          slot('offset', 0x02, fed8=0x00)),
    latch("slot_offset_step/state-3",      "H'2117A2", "_slot_offset_step",
          slot('offset', 0x03)),

    de("zero",        0x00),
    de("nine",        0x09),
    de("ten",         0x0A),
    de("eleven",      0x0B),
    de("ff",          0xFF),
    de("nine-error",  0x09, fed4=0x0020),
    de("zero-error",  0x00, fed4=0x0020),

    home("idle",            0x00),
    home("sel1-step0-busy", 0x01, step=0x00, busy_x=0x05),
    home("sel1-step1-busy", 0x01, step=0x01, busy_y=0x05),
    home("sel1-step2-busy", 0x01, step=0x02, busy_x=0x02),
    home("sel1-step3-busy", 0x01, step=0x03, busy_x=0x02),
    home("sel1-step3-idle", 0x01, step=0x03),
    home("sel1-step9",      0x01, step=0x09),
    home("sel3",            0x03),
]

spec = {
  "_comment": [
    "Checks the session and slot leaves in app_session.c against the",
    "originals with tool/compare_routines.dart.",
    "",
    "colour_table_sync answers in R6L and is the one with a return value;",
    "the rest change memory only. The two slot latches share a shape and",
    "differ only in what they carry across H'2116BA, so both get the same",
    "four states.",
    "",
    "Cases that would run the state-1 arm of either latch, or the arms of",
    "home_sequence and request_de_dispatch that call out, are left out where",
    "the callee does not return under the harness -- see the file's comment.",
    "",
    "  dart run ../tool/compare_routines.dart \\",
    "    EmbroideryModule/application/session_routines.json"
  ],
  "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
  "rebuiltImage": "/tmp/emb_merged.bin",
  "symbols": "EmbroideryModule/application/app.sym",
  "cases": cases,
}
open('session_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
