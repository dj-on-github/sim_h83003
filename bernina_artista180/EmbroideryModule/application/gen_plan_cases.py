#!/usr/bin/env python3
"""Append the motion_plan (H'211AD4) cases to motor_routines.json."""
import json

def seeds(x=0, y=0, xt=0, yt=0, run=0x01, mode=0x00, ee4=0x00,
          limit=0x40A00000, ratio_x=0x5A5A5A5A, ratio_y=0x5A5A5A5A):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(0xFFFD50, x);  w(0xFFFD52, y)             # where it wants to be
    w(0xFFFD54, xt); w(0xFFFD56, yt)            # where it is
    b(0xFFFD42, run)                            # 0 forces both ratios to 1.0
    b(0x0203D8, mode)                           # stitch mode: two native calls
    b(0xFFFEE4, ee4)
    l(0x0205AA, limit)                          # the float ceiling on a ratio
    l(0xFFFDD0, ratio_x); l(0xFFFDD4, ratio_y)
    w(0xFFFD58, 0x5A5A); w(0xFFFD5A, 0x5A5A)
    b(0xFFFF00, 0x00)
    b(0xFFFD4A, 0x5A); w(0xFFFD4E, 0x5A5A)
    w(0xFFFF86, 0x5A5A); w(0xFFFF96, 0x5A5A)
    w(0xFFFF88, 0x5A5A); w(0xFFFF98, 0x5A5A)
    for a in range(0xFFFDCC, 0xFFFDD0): b(a, 0x5A)
    for a in range(0xFFFDD8, 0xFFFDDE): b(a, 0x5A)
    b(0xFFFED2, 0x5A); b(0xFFFED3, 0x5A)
    b(0xFFFD59, 0x07); b(0xFFFD5B, 0x0B)        # the crawl arms read these
    # what motor_next_x / motor_next_y touch on the way out
    for a in range(0xFFFD43, 0xFFFD4A): b(a, 0x00)
    for a in range(0xFFFDC8, 0xFFFDCC): b(a, 0x00)
    b(0xFFFF85, 0x00); b(0xFFFF95, 0x00)
    b(0xFFFF60, 0x00)
    return s

def case(name, **kw):
    return {"name": "motion_plan/" + name, "seed": seeds(**kw),
            "original": {"addr": "H'211AD4"},
            "rebuilt": {"symbol": "_motion_plan"}}

# One count either side of every row boundary in the acceleration table.
edges = [0, 1, 2, 7, 8, 13, 14, 17, 18, 23, 24, 27, 28, 33, 34, 39,
         40, 47, 48, 55, 56, 67, 68, 79, 80, 95, 96, 115, 116, 139, 140, 500]

cases  = [case("x-%d" % d, x=d, y=0) for d in edges]
cases += [case("y-%d" % d, x=0, y=d) for d in edges]
cases += [
    case("both-equal",      x=50,  y=50),
    case("x-longer",        x=200, y=20),
    case("y-longer",        x=20,  y=200),
    case("x-negative",      x=0,   y=0,  xt=60, yt=0),
    case("y-negative",      x=0,   y=0,  xt=0,  yt=60),
    case("both-negative",   x=0,   y=0,  xt=60, yt=40),
    case("mixed-signs",     x=60,  y=0,  xt=0,  yt=40),
    case("not-running",     x=200, y=20, run=0x00),
    case("ratio-over-limit", x=900, y=20, limit=0x3F800000),
    case("ratio-under-limit", x=900, y=20, limit=0x461C4000),
    case("ratio-over-3-long", x=900, y=20, limit=0x461C4000),
    case("ratio-over-3-short", x=90, y=2, limit=0x461C4000),
    case("zero-y-keeps-ratio", x=200, y=0, ratio_y=0x42000000,
         limit=0x40A00000),
    case("zero-x-keeps-ratio", x=0, y=200, ratio_x=0x42000000,
         limit=0x40A00000),
    case("no-move",         x=0,   y=0),
]
p = 'motor_routines.json'
s = json.load(open(p))
s['cases'] = [c for c in s['cases'] if not c['name'].startswith('motion_plan/')]
s['cases'] += cases
mark = "motion_plan (H'211AD4) is appended by gen_plan_cases.py: one step count"
s['_comment'] = [c for c in s['_comment'] if not c.startswith(mark)]
s['_comment'] = s['_comment'][:-1] + [
    "",
    mark,
    "either side of every boundary in the sixteen-row acceleration table, on",
    "each axis, plus the direction bits and the three ways a speed ratio gets",
    "forced back to 1.0. H'0203D8 is left clear throughout: setting it calls",
    "H'2131DA and H'212C74, neither of which is rebuilt.",
] + s['_comment'][-1:]
open(p, 'w').write(json.dumps(s, indent=2) + "\n")
print(len(s['cases']), "cases")
