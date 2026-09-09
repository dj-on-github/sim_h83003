#!/usr/bin/env python3
"""Append the request_dd_dispatch (H'20F250) cases to session_routines.json."""
import json

import casestub

ITEM  = 2
REC18 = 0x0201DC + 0x12 * ITEM

def seeds(req, edb=0x00, ed9=0x00, kind=0x00, tick=0x20, a1=0x00, a3=0x00,
          attr=0x00, ed4=0xFFFF, stub_ca22=False):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    b(0x0203DD, req)
    b(0xFFFEDB, edb)
    b(0xFFFED9, ed9)
    w(0xFFFED4, ed4)
    b(0x020422, ITEM)
    b(REC18 + 0, 0x05)                  # H'0201DC, the design index
    b(REC18 + 1, 0x07)                  # H'0201DD
    b(REC18 + 3, kind)                  # H'0201DF, the item kind
    b(REC18 + 5, 0x09)                  # H'0201E1
    b(0x0240B8 + 0x05, attr)            # item_attr3_query
    b(0x0208EC, tick)                   # tick_counter_get
    b(0x0206A1, a1); b(0x0206A3, a3)
    b(0x0206A6, 0xFF)
    b(0xFFFDB5, 0x5A); b(0xFFFEDE, 0x5A)
    w(0x021CC0, 0x5A5A)
    b(0xFFFFC5, 0x00); b(0xFFFFC7, 0x00)
    # The two SSRs clear, so H'20022A -- the boot ROM's serial service --
    # returns instead of spinning. settings_bringup polls it, and arm 1
    # now reaches settings_bringup through card_slot_erase.
    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)
    # H'20D6DE, which arm 1 reaches when the strap is set and the item is
    # not kind 1, walks the card's slot bitmap and calls H'20D77C for every
    # set bit -- and H'20D77C clears 64K and flash-programs it into the
    # slot's card page, whose status the dump never raises. It hangs.
    #
    # THE STUB HAS MOVED TWICE, both times for the same reason: it was at
    # H'20D6DE until that became C, then at H'20D77C until that became C
    # too, and each time the original kept hitting the stub while the
    # rebuild ran its own code and three cases failed. It now sits at
    # H'21CA22, the flash driver itself -- native in both images, and
    # where the hang actually is.
    #
    # It records rather than merely returning: a running sum of
    # (page + source) in H'0204F4 and a call count in H'0204F1. See
    # gen_leaves_cases.py for the fifty-eight bytes.
    #
    # H'0206A6 bit 2 goes with it, to keep the card-detect probe -- which
    # would hand the same stub a stack address -- out of the sum.
    if stub_ca22:
        b(0x0206A6, 0x04)
        # One slot taken, so the scan makes exactly one call. The bitmaps are
        # otherwise whatever the dump holds, and a card with thirty-one slots
        # taken is thirty-one 64K erases -- neither side returns.
        b(0x0206A7, 0x01); b(0x0206A0, 0x01); b(0x0206AC, 0x01)
        for i, v in ((0, 0x00), (1, 0x00), (2, 0x00), (3, 0x01)):
            b(0x0206B0 + i, v); b(0x0206B4 + i, v)
        casestub.seed_into(b)
    return s

def case(name, req, **kw):
    return {"name": "request_dd_dispatch/" + name, "seed": seeds(req, **kw),
            "original": {"addr": "H'20F250"},
            "rebuilt": {"symbol": "_request_dd_dispatch"}}

cases = [
    case("request-0",        0x00),
    case("request-25",       0x19),
    case("request-ff",       0xFF),
    # Arm 1 refuses on H'FFFEDB bit 2; the other gated arms on bit 1.
    case("arm1-refused",     0x01, edb=0x00),
    case("arm3-refused",     0x03, edb=0x00),
    case("arm4-refused",     0x04, edb=0x00),
    case("arm5-refused",     0x05, edb=0x00),
    case("arm8-refused",     0x08, edb=0x00),
    case("arm22-refused",    0x16, edb=0x00, ed9=0x00),
    case("arm12-refused",    0x0C, edb=0x00),
    case("arm13-refused",    0x0D, edb=0x00),
    case("arm21-refused",    0x15, edb=0x00),
    # And with the gate open, where the arm only reaches rebuilt code.
    case("arm12-open",       0x0C, edb=0x02),
    case("arm13-open",       0x0D, edb=0x02),
    case("arm14-open",       0x0E, edb=0x02),
    case("arm15-open",       0x0F, edb=0x02),
    case("arm16-open",       0x10, edb=0x02),
    case("arm17-open",       0x11, edb=0x02),
    case("arm18-open",       0x12, edb=0x02),
    case("arm19-open",       0x13, edb=0x02),
    case("arm20-open",       0x14, edb=0x02),
    case("arm21-open",       0x15, edb=0x02),
    # Arm 1's three ways through, all of which touch a native routine.
    case("arm1-strapped-kind1", 0x01, edb=0x04, ed9=0x02, kind=0x01, tick=0x05),
    case("arm1-strapped-kind1-late", 0x01, edb=0x04, ed9=0x02, kind=0x01,
         tick=0x20),
    case("arm1-strapped-other", 0x01, edb=0x04, ed9=0x02, kind=0x03,
         a1=0x01, a3=0x00, stub_ca22=True),
    case("arm1-strapped-other-a3", 0x01, edb=0x04, ed9=0x02, kind=0x03,
         a1=0x01, a3=0x01, stub_ca22=True),
    case("arm1-strapped-other-a1", 0x01, edb=0x04, ed9=0x02, kind=0x03,
         a1=0x00, a3=0x00, stub_ca22=True),
    case("arm1-unstrapped",  0x01, edb=0x04, ed9=0x00, tick=0x05),
    # Arm 23 and 24 write the item's kind byte and call out.
    case("arm23-bit2-set",   0x17, edb=0x04),
    case("arm23-bit2-clear", 0x17, edb=0x00),
    case("arm24",            0x18),
    # Arm 8's two gates.
    case("arm8-attr-set",    0x08, edb=0x02, attr=0x08, ed9=0x00),
    case("arm8-attr-clear",  0x08, edb=0x02, attr=0x00, ed9=0x00),
    case("arm8-not-ready",   0x08, edb=0x02, attr=0x08, ed9=0x40),
]
p = 'session_routines.json'
s = json.load(open(p))
s['cases'] = [c for c in s['cases']
              if not c['name'].startswith('request_dd_dispatch/')]
s['cases'] += cases
mark = "request_dd_dispatch (H'20F250) is appended by gen_dd_cases.py."
s['_comment'] = [c for c in s['_comment'] if not c.startswith(mark)]
s['_comment'] = s['_comment'][:-1] + [
    "",
    mark,
    "Ten of its twenty-four arms are a single call to something that is not",
    "rebuilt and get no case; what the rest check is the gating -- H'FFFEDB",
    "bit 1 for most arms and bit 2 for the first and twenty-third -- and",
    "H'FFFED4 bit 14, which the routine clears on the way in and each refused",
    "arm sets back, so it reads afterwards as 'that request was not allowed'.",
] + s['_comment'][-1:]
open(p, 'w').write(json.dumps(s, indent=2) + "\n")
print(len(s['cases']), "cases")
