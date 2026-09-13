#!/usr/bin/env python3
"""Write fitter_routines.json: the cases for app_fitter.c, the segment
fitter's subtree, each routine against its original address.

    cd EmbroideryModule/application && python3 gen_fitter_cases.py

The routines take pointers into their caller's frame; the cases put those
targets in scratch at H'05EF80.. (compared RAM, poisoned where the routine
writes), and pass the addresses the original's way -- ER6 plus stacked
longwords, words in the low half of four-byte slots on the rebuilt side.
The routines that end in move_to_target get movetgt_stub's recorder over it
on both images, since past a few steps the real planner never returns.
"""
import json, struct, math
from movetgt_stub import seed_into as stub_move

ORIG = "EmbroideryModule/MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin"


def fb(x):
    return struct.unpack('>I', struct.pack('>f', float(x)))[0]


PI_S, TWO_PI_S, HALF_PI_S = 0x40490FDC, 0x40C90FDA, 0x3FC90FD8   # what seeds() puts
SCR = 0x05EF80          # scratch: pointer targets, eight longwords
cases = []


def base_seed(move=False, **kw):
    s = {}
    def b(a, v): s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def w(a, v): b(a, v >> 8); b(a + 1, v)
    def l(a, v): b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)
    l(0x04E7CA, PI_S); l(0x04E7D2, TWO_PI_S); l(0x04E7CE, HALF_PI_S)
    if move:
        # move_to_target replaced by the recorder on both images: past a
        # few steps the real planner never comes back on either
        stub_move(b, s)
    return s, b, w, l


def case(nm, addr, sym, seed, oregs, ostack, rregs, rstack, steps=4000000):
    c = {"name": nm, "seed": seed,
         "original": {"addr": addr, "regs": oregs},
         "rebuilt": {"symbol": sym, "regs": rregs}, "steps": steps}
    if ostack: c["original"]["stack"] = ostack
    if rstack: c["rebuilt"]["stack"] = rstack
    cases.append(c)


def L4(vals, start=4):
    """stacked longwords in order, starting at H'0004"""
    return {"H'%04X" % (start + 4 * i): "4:H'%08X" % (v & 0xFFFFFFFF) for i, v in enumerate(vals)}


# ---- ring_step (H'22D064) -----------------------------------------------
def _ring(nm, kind, be04=5, ed5c=2, ed5e=1, ed42=3, ed40=4, table=(), scales=None):
    s, b, w, l = base_seed()
    w(0x05BE04, be04); w(0x05ED5C, ed5c); w(0x05ED5E, ed5e); w(0x05ED42, ed42); w(0x05ED40, ed40)
    # H'05ED24 and the six slots after it, and no further: H'05ED40 is the
    # output cursor and H'05ED42 the scale cursor, seeded above
    for k in range(7):
        l(0x05ED24 + 4 * k, 0x5A5A5A00 + k if scales is None else fb(scales[k % len(scales)]))
    for k in range(12):
        l(0x058F1A + 4 * k, fb(table[k]) if k < len(table) else fb(0.5))
    case("ring_step/" + nm, "H'22D064", "_ring_step", s,
         {"er6": "H'%08X" % kind}, None, {"er0": "H'%08X" % kind}, None)


_ring("kind1-room", 1, be04=5, ed5c=2, ed5e=1)            # 5 + 1 > 2: straight to the step
_ring("kind1-no-room", 1, be04=5, ed5c=9, ed5e=1)         # falls into the walk test
_ring("walk", 0, be04=5, ed5c=2, ed5e=1, table=(0.5, 0.7, 0.9, 1.5, 0.2))
_ring("walk-from-zero", 0, be04=5, ed5c=0, ed5e=1, table=(0.5, 0.7, 0.9))
_ring("walk-negative-scale", 0, be04=5, ed5c=2, ed5e=1, table=(0.5, -0.5, 0.9))
_ring("walk-zero-scale", 0, be04=5, ed5c=2, ed5e=1, table=(0.5, 0.0, 0.9))
_ring("walk-over-one", 0, be04=6, ed5c=1, ed5e=1, table=(1.0, 2.0, 0.5, 0.5, 0.5))
_ring("walk-clamps-six", 0, be04=9, ed5c=1, ed5e=0, ed42=5, table=(0.3,) * 12)
_ring("walk-ed42-low", 0, be04=5, ed5c=2, ed5e=1, ed42=0, table=(0.5, 0.7))
_ring("wrap-only", 0, be04=2, ed5c=5, ed5e=1, ed40=6)     # ED5C >= BE04: only the output cursor
_ring("wrap-on-one", 0, be04=2, ed5c=5, ed5e=1, ed40=2, scales=(0.5, 1.0, 1.0, 0.5, 0.5, 0.5, 0.5, 0.5))
_ring("wrap-not-one", 0, be04=2, ed5c=5, ed5e=1, ed40=2, scales=(0.5, 0.5, 0.7, 0.5, 0.5, 0.5, 0.5, 0.5))
_ring("wrap-past-six", 0, be04=2, ed5c=5, ed5e=1, ed40=7)
_ring("wrap-to-six-fraction", 0, be04=2, ed5c=5, ed5e=1, ed40=5, scales=(0.5,) * 8)   # lands on six, and stays

# ---- side_point (H'22EC58) ------------------------------------------------
def _side(nm, dist, a, bpt, p):
    s, b, w, l = base_seed()
    l(SCR + 0, fb(a[0])); l(SCR + 4, fb(a[1])); l(SCR + 8, fb(bpt[0])); l(SCR + 12, fb(bpt[1]))
    l(SCR + 16, fb(p[0])); l(SCR + 20, fb(p[1])); l(SCR + 24, 0x5A5A5A5A); l(SCR + 28, 0x5A5A5A5A)
    case("side_point/" + nm, "H'22EC58", "_side_point", s,
         {"er6": "H'%08X" % fb(dist)}, L4([SCR, SCR + 4, SCR + 8, SCR + 12, SCR + 16, SCR + 20, SCR + 24, SCR + 28]),
         {"er0": "H'%08X" % fb(dist), "er1": "H'%08X" % fb(a[0]), "er2": "H'%08X" % fb(a[1])},
         L4([fb(bpt[0]), fb(bpt[1]), fb(p[0]), fb(p[1]), SCR + 24, SCR + 28]))


_side("right-p-above", 2.0, (0, 0), (10, 0), (5, 5))
_side("right-p-below", 2.0, (0, 0), (10, 0), (5, -5))
_side("up", 3.0, (1, 1), (1, 9), (-4, 5))
_side("left", 1.5, (10, 2), (0, 2), (5, 10))
_side("diagonal", 2.5, (0, 0), (6, 8), (10, 0))
_side("diagonal-other", 2.5, (0, 0), (6, 8), (-10, 0))
_side("down-left", 1.0, (5, 5), (-3, -1), (0, 0))
_side("zero-dist", 0.0, (0, 0), (10, 0), (5, 5))
_side("far-p", 2.0, (0, 0), (10, 0), (5, 1000))
_side("p-on-line", 2.0, (0, 0), (10, 0), (5, 0))

# ---- line_intersect (H'228794) ----------------------------------------
def _lx(nm, x1, y1, ang1, x2, y2, ang2):
    s, b, w, l = base_seed()
    l(SCR + 24, 0x5A5A5A5A); l(SCR + 28, 0x5A5A5A5A)
    case("line_intersect/" + nm, "H'228794", "_line_intersect", s,
         {"er6": "H'%08X" % fb(x1)}, L4([fb(y1), fb(ang1), fb(x2), fb(y2), fb(ang2), SCR + 24, SCR + 28]),
         {"er0": "H'%08X" % fb(x1), "er1": "H'%08X" % fb(y1), "er2": "H'%08X" % fb(ang1)},
         L4([fb(x2), fb(y2), fb(ang2), SCR + 24, SCR + 28]))


_lx("cross", 0, 0, 0.5, 10, 0, 2.0)
_lx("cross-steep", 1, 2, 1.2, 8, 3, -0.3)
_lx("first-vertical", 3, 0, math.pi / 2, 0, 5, 0.4)
_lx("first-vertical-3pi2", 3, 0, 3 * math.pi / 2, 0, 5, 0.4)
_lx("first-near-vertical", 3, 0, math.pi / 2 - 0.009, 0, 5, 0.4)
_lx("first-just-not-vertical", 3, 0, math.pi / 2 - 0.02, 0, 5, 0.4)
_lx("second-vertical", 0, 5, 0.4, 3, 0, math.pi / 2)
_lx("second-vertical-3pi2", 0, 5, 0.4, 3, 0, 3 * math.pi / 2)
_lx("both-vertical", 3, 0, math.pi / 2, 5, 0, 3 * math.pi / 2)
_lx("parallel", 0, 0, 0.5, 0, 5, 0.5)
_lx("almost-parallel", 0, 0, 0.5, 0, 5, 0.5005)
_lx("just-not-parallel", 0, 0, 0.5, 0, 5, 0.502)
_lx("same-point", 2, 2, 0.3, 2, 2, 1.0)
_lx("opposite-headings", 0, 0, 0.3, 10, 10, math.pi + 0.3)

# ---- foot_point (H'2286AE) ------------------------------------------------
def _foot(nm, p, a, bpt):
    s, b, w, l = base_seed()
    l(SCR + 24, 0x5A5A5A5A); l(SCR + 28, 0x5A5A5A5A)
    case("foot_point/" + nm, "H'2286AE", "_foot_point", s,
         {"er6": "H'%08X" % fb(p[0])}, L4([fb(p[1]), fb(a[0]), fb(a[1]), fb(bpt[0]), fb(bpt[1]), SCR + 24, SCR + 28]),
         {"er0": "H'%08X" % fb(p[0]), "er1": "H'%08X" % fb(p[1]), "er2": "H'%08X" % fb(a[0])},
         L4([fb(a[1]), fb(bpt[0]), fb(bpt[1]), SCR + 24, SCR + 28]))


_foot("above-horizontal", (4, 3), (0, 0), (10, 0))
_foot("beside-vertical", (3, 4), (0, 0), (0, 10))     # B->A heading straight down: vertical line 2
_foot("diagonal", (0, 5), (0, 0), (10, 10))
_foot("reverse", (4, 3), (10, 0), (0, 0))
_foot("steep", (5, 0), (0, 0), (1, 10))
_foot("beyond-end", (20, 3), (0, 0), (10, 0))
_foot("on-line", (5, 0), (0, 0), (10, 0))
_foot("negative", (-4, -3), (0, 0), (-10, 2))

# ---- rail_walk (H'21FC9E) -------------------------------------------------
def _rail(nm, p, a, bpt, offset, gap=1.0, phase=0.0, steps=8000000):
    s, b, w, l = base_seed(move=True)
    l(SCR + 0, fb(p[0])); l(SCR + 4, fb(p[1])); l(SCR + 8, fb(a[0])); l(SCR + 12, fb(a[1]))
    l(SCR + 16, fb(bpt[0])); l(SCR + 20, fb(bpt[1]))
    l(0x05ED04, fb(gap)); l(0x05ED10, fb(phase))
    case("rail_walk/" + nm, "H'21FC9E", "_rail_walk", s,
         {"er6": "H'%08X" % SCR}, L4([SCR + 4, SCR + 8, SCR + 12, SCR + 16, SCR + 20, fb(offset)]),
         {"er0": "H'%08X" % SCR, "er1": "H'%08X" % (SCR + 4), "er2": "H'%08X" % (SCR + 8)},
         L4([SCR + 12, SCR + 16, SCR + 20, fb(offset)]), steps=steps)


_rail("plain", (5, 3), (0, 0), (10, 0), 0.0)
_rail("with-phase", (5, 3), (0, 0), (10, 0), 0.0, phase=0.4)
_rail("with-offset", (5, 3), (0, 0), (10, 0), 0.3)
_rail("gap-two", (5, 3), (0, 0), (10, 0), 0.0, gap=2.0)
_rail("gap-larger-than-run", (2, 3), (0, 0), (3, 0), 0.0, gap=5.0)     # one point, at 2 of 3
_rail("shortfall", (2, 3), (0, 0), (3, 0), 0.0, gap=5.0, phase=2.0)   # 4 past a 3: the phase is the shortfall, brought up
_rail("gap-under-hundredth", (0.01, 0.5), (0, 0), (0.02, 0), 0.0, gap=0.004)
_rail("short-segment", (1, 1), (0, 0), (0.5, 0), 0.0, gap=1.0)
_rail("diagonal", (0, 4), (0, 0), (6, 8), 0.2, gap=1.5)
_rail("negative-offset", (5, 3), (0, 0), (10, 0), -2.5)
_rail("phase-over-gap", (5, 3), (0, 0), (10, 0), 0.0, phase=3.7)
_rail("exact-multiple", (5, 3), (0, 0), (4, 0), 0.0, gap=1.0)

# ---- emit_point (H'22EF06) ------------------------------------------------
def _emit(nm, x, y, slot=1, fdc=1, fce=0, fc4=1.0, fc8=0.1, fd0=1, fd2=0, last=(0.0, 0.0),
          table=(0.0, 0.2, 0.4, 0.6, 0.8, 0.5), steps=8000000):
    s, b, w, l = base_seed(move=True)
    w(0x021FDC, fdc); w(0x021FCE, fce); l(0x021FC4, fb(fc4)); l(0x021FC8, fb(fc8))
    w(0x021FD0, fd0); w(0x021FD2, fd2); l(0x021FD4, fb(last[0])); l(0x021FD8, fb(last[1]))
    for k in range(6):
        l(0x020004 + 4 * k, fb(table[k]))
    case("emit_point/" + nm, "H'22EF06", "_emit_point", s,
         {"er6": "H'%08X" % fb(x)}, {"H'0004": "4:H'%08X" % fb(y), "H'0008": "2:H'%04X" % slot},
         {"er0": "H'%08X" % fb(x), "er1": "H'%08X" % fb(y), "er2": "H'%08X" % slot}, None, steps=steps)


_emit("fdc-clear", 3.0, 4.0, fdc=0)
_emit("fresh-start", 3.0, 4.0, fce=1)
_emit("short-step", 0.5, 0.0)
_emit("on-the-edge", 0.95, 0.0)
_emit("long-step", 5.0, 0.0)
_emit("long-step-slot-change", 5.0, 0.0, slot=2)
_emit("long-step-slot-wrap", 5.0, 0.0, slot=2, fd2=5)
_emit("diagonal", 4.0, 3.0, fc4=1.5)
_emit("fill-bound", 5.0, 0.0, fc8=0.6)
_emit("dx-zero", 0.0, 5.0)
_emit("negative", -5.0, -2.0, last=(1.0, 1.0))
_emit("phase-half", 5.0, 0.0, fd2=5, table=(0.0, 0.2, 0.4, 0.6, 0.8, 0.5), fd0=1)
_emit("just-over-edge", 1.0, 0.0)                       # between 1 - 0.05 and 1 + 0.05

# ---- link_pair (H'21E59A) -------------------------------------------------
def _link(nm, p1, p2, scale, w1=1, w2=1, ee98=0):
    s, b, w, l = base_seed()
    l(SCR + 0, fb(p1[0])); l(SCR + 4, fb(p1[1])); l(SCR + 8, fb(p2[0])); l(SCR + 12, fb(p2[1]))
    w(0x05EE98, ee98)
    case("link_pair/" + nm, "H'21E59A", "_link_pair", s,
         {"er6": "H'%08X" % SCR},
         dict(L4([SCR + 4, SCR + 8, SCR + 12, fb(scale)]), **{"H'0014": "2:H'%04X" % w1, "H'0016": "2:H'%04X" % w2}),
         {"er0": "H'%08X" % SCR, "er1": "H'%08X" % (SCR + 4), "er2": "H'%08X" % (SCR + 8)},
         dict(L4([SCR + 12, fb(scale)]), **{"H'000C": "4:H'0000%04X" % w1, "H'0010": "4:H'0000%04X" % w2}))


_link("apart", (0, 0), (10, 0), 0.2)
_link("apart-first-only", (0, 0), (10, 0), 0.2, w1=1, w2=0)
_link("apart-second-only", (0, 0), (10, 0), 0.2, w1=0, w2=1)
_link("apart-neither", (0, 0), (10, 0), 0.2, w1=0, w2=0)
_link("towards", (0, 0), (10, 0), -0.2)
_link("cross", (0, 0), (10, 0), -0.7)                  # 2*(-7) + 10 < 0: the midpoint
_link("cross-edge", (0, 0), (10, 0), -0.5)             # 2*(-5) + 10 = 0: not below
_link("fixed-pull", (0, 0), (10, 0), 3.0, ee98=1)      # the scale is the pull itself
_link("fixed-cross", (0, 0), (10, 0), -6.0, ee98=1)
_link("diagonal", (1, 2), (4, 6), 0.5)
_link("negative-words", (1, 2), (4, 6), 0.5, w1=0xFFFF, w2=0x8000)


# =========================================================================
# The layer above the leaves. Pointer targets: the small ones in SCR, the
# two ring tables (five slots by two longwords) at TX/TY, the two-longword
# pairs at P22/P1A/P0A/P12/P02, the word structures at W36/W3C.
# =========================================================================
TX, TY = 0x05EFA0, 0x05EFC8          # a caller's ring tables, 40 bytes each
P22, P1A, P0A, P12, P02 = 0x05EF40, 0x05EF48, 0x05EF50, 0x05EF58, 0x05EF60
W36, W3C = 0x05EF68, 0x05EF70        # three words each
NOWHERE = 0x46EA6000


def OS(items, start=4):
    """original-ABI stack: (size, value) in push order from the return
    address up -- words two bytes, longwords four"""
    d, off = {}, start
    for sz, v in items:
        d["H'%04X" % off] = "%d:H'%0*X" % (sz, sz * 2, v & ((1 << (8 * sz)) - 1))
        off += sz
    return d


def W(v):
    return (2, v)


def Lg(v):
    return (4, v)


def ring(l, tab, rows):
    """rows: list of (x0, x1) per slot (None = NOWHERE), slot 1 first"""
    for k in range(5):
        r = rows[k] if k < len(rows) else None
        for c in range(2):
            v = NOWHERE if r is None or r[c] is None else fb(r[c])
            l(tab + 8 * k + 4 * c, v)


def pair(l, at, a, b):
    l(at, fb(a)); l(at + 4, fb(b))


def outline_seed(w, l, last=(0.0, 0.0, 1.0, 0.0), ed02=1, ecf6=0, ecf4=0, gap=1.0,
                 phase=0.0, off08=0.0, off0c=0.0):
    w(0x05ED02, ed02); w(0x05ECF6, ecf6); w(0x05ECF4, ecf4)
    l(0x05ED14, fb(last[0])); l(0x05ED18, fb(last[1])); l(0x05ED1C, fb(last[2])); l(0x05ED20, fb(last[3]))
    l(0x05ED04, fb(gap)); l(0x05ED10, fb(phase)); l(0x05ED08, fb(off08)); l(0x05ED0C, fb(off0c))
    w(0x04E6A8, 0x5A5A)


def pair_seed(w, l, last=(0.0, 0.0, 1.0, 0.0), sc54=0.5, sc58=0.25, ebe=1, ec0=1, ecf4=0,
              fdc=0, ed40=2, scales=(1.0, 0.5, 0.75, 1.0, 1.0, 1.0), fce=0):
    l(0x05ED44, fb(last[0]) if last[0] is not None else NOWHERE)
    l(0x05ED48, fb(last[1])); l(0x05ED4C, fb(last[2])); l(0x05ED50, fb(last[3]))
    l(0x05ED54, fb(sc54)); l(0x05ED58, fb(sc58))
    w(0x059EBE, ebe); w(0x059EC0, ec0); w(0x05ECF4, ecf4); w(0x021FDC, fdc); w(0x05ED40, ed40)
    for k in range(6):
        l(0x05ED28 + 4 * k, fb(scales[k]))
    w(0x04E6A8, 0x5A5A); w(0x021FCE, fce)
    # emit_point's inputs, for the fdc=1 cases
    l(0x021FC4, fb(1.0)); l(0x021FC8, fb(0.1)); w(0x021FD0, 1); w(0x021FD2, 0)
    l(0x021FD4, 0); l(0x021FD8, 0)
    for k in range(6):
        l(0x020004 + 4 * k, fb((0.0, 0.2, 0.4, 0.6, 0.8, 0.5)[k]))


# ---- outline_emit (H'21F3E8) ----------------------------------------------
def _outline(nm, kind, p1, p2, **kw):
    s, b, w, l = base_seed(move=True)
    outline_seed(w, l, **kw)
    l(SCR + 0, fb(p1[0])); l(SCR + 4, fb(p1[1])); l(SCR + 8, fb(p2[0])); l(SCR + 12, fb(p2[1]))
    case("outline_emit/" + nm, "H'21F3E8", "_outline_emit", s,
         {"er6": "H'%08X" % kind}, L4([SCR, SCR + 4, SCR + 8, SCR + 12]),
         {"er0": "H'%08X" % kind, "er1": "H'%08X" % SCR, "er2": "H'%08X" % (SCR + 4)},
         L4([SCR + 8, SCR + 12]), steps=8000000)


_outline("plain", 0, (2, 0), (3, 0))
_outline("plain-long", 0, (4, 0), (4, 3), gap=0.5)
_outline("kind-3", 3, (2, 0), (3, 0))
_outline("ecf6-two", 0, (2, 0), (3, 0), ecf6=2)
_outline("fresh", 0, (2, 0), (3, 0), ecf4=1)
_outline("fresh-kind-3", 3, (2, 0), (3, 0), ecf4=1)
_outline("ed02-clear", 0, (2, 0), (3, 0), ed02=0)
_outline("ed02-clear-ecf6", 0, (2, 0), (3, 0), ed02=0, ecf6=2)
_outline("phase-offsets", 1, (2, 1), (5, 1), phase=0.3, off08=0.2, off0c=0.4)
_outline("diagonal", 2, (-1, -1), (2, 2), last=(1, 0, 0, 1))
_outline("fresh-phase", 0, (2, 0), (3, 0), ecf4=1, phase=0.3)

# ---- pair_emit (H'22BEDC) -------------------------------------------------
def _pair(nm, kind, p, u, **kw):
    s, b, w, l = base_seed(move=True)
    pair_seed(w, l, **kw)
    l(SCR + 0, fb(p[0])); l(SCR + 4, fb(p[1]))
    # R4 is an input the original never sets: the slot number for
    # emit_point starts as the caller left it, and its only caller
    # (H'22A3E6) leaves the kind there; the C takes it from `kind`.
    case("pair_emit/" + nm, "H'22BEDC", "_pair_emit", s,
         {"er6": "H'%08X" % kind, "er4": "H'%08X" % kind}, L4([SCR, SCR + 4, fb(u[0]), fb(u[1])]),
         {"er0": "H'%08X" % kind, "er1": "H'%08X" % SCR, "er2": "H'%08X" % (SCR + 4)},
         L4([fb(u[0]), fb(u[1])]), steps=8000000)


_pair("fresh", 0, (2, 0), (3, 0), last=(None, 0, 1, 0))
_pair("fresh-kind-3", 3, (2, 0), (3, 0), last=(None, 0, 1, 0))
_pair("plain", 0, (2, 0), (3, 0))
_pair("plain-no-blend", 0, (2, 0), (3, 0), ebe=0, ec0=0)
_pair("plain-first-blend", 0, (2, 0), (3, 0), ebe=1, ec0=0)
_pair("plain-second-blend", 0, (2, 0), (3, 0), ebe=0, ec0=1)
_pair("ecf4-set", 0, (2, 0), (3, 0), ecf4=1)
_pair("kind-2", 2, (2, 0), (3, 0))
_pair("kind-2-no-blend", 2, (2, 0), (3, 0), ebe=0)
_pair("kind-2-ring-5", 2, (2, 0), (3, 0), ed40=5)
_pair("kind-3", 3, (2, 0), (3, 0))
_pair("kind-1", 1, (2, 1), (3, 1), last=(0, 1, 1, 1))
_pair("emit-kind-0", 0, (2, 0), (5, 0), fdc=1)
_pair("emit-kind-1", 1, (2, 0), (5, 0), fdc=1)
_pair("emit-kind-2", 2, (2, 0), (5, 0), fdc=1)
_pair("emit-kind-3", 3, (2, 0), (5, 0), fdc=1)
_pair("emit-fresh", 0, (2, 0), (5, 0), fdc=1, last=(None, 0, 1, 0))
_pair("emit-fresh-fce", 0, (2, 0), (5, 0), fdc=1, fce=1)
_pair("emit-fresh-kind-3", 3, (2, 0), (5, 0), fdc=1, last=(None, 0, 1, 0))
_pair("diagonal", 0, (-1, 2), (4, -3), last=(1, 1, 2, 2), sc54=0.1, sc58=0.9)

# ---- slot_emit (H'22A3E6) -------------------------------------------------
def _slot(nm, kind, p1, p2, e69e=0, ed26=0, ee9a=0.0, ee9e=1, eea0=1, e6a2=0,
          be04=5, ed5c=2, ed5e=1, ed42=3, ee98=0, **kw):
    s, b, w, l = base_seed(move=True)
    pair_seed(w, l, **kw)
    outline_seed(w, l)
    w(0x04E69E, e69e); w(0x05ED26, ed26); l(0x05EE9A, fb(ee9a)); w(0x05EE9E, ee9e); w(0x05EEA0, eea0)
    w(0x04E6A2, e6a2); w(0x05EE98, ee98)
    w(0x05BE04, be04); w(0x05ED5C, ed5c); w(0x05ED5E, ed5e); w(0x05ED42, ed42)
    for k in range(8):
        l(0x058F1A + 4 * k, fb((0.5, 0.75, 0.25, 1.0, 0.6, 0.9, 0.3, 0.8)[k]))
    l(SCR + 0, fb(p1[0])); l(SCR + 4, fb(p1[1])); l(SCR + 8, fb(p2[0])); l(SCR + 12, fb(p2[1]))
    case("slot_emit/" + nm, "H'22A3E6", "_slot_emit", s,
         {"er6": "H'%08X" % kind}, L4([SCR, SCR + 4, SCR + 8, SCR + 12]),
         {"er0": "H'%08X" % kind, "er1": "H'%08X" % SCR, "er2": "H'%08X" % (SCR + 4)},
         L4([SCR + 8, SCR + 12]), steps=8000000)


_slot("nothing", 0, (2, 0), (3, 0))
_slot("nothing-kind-3", 3, (2, 0), (3, 0))
_slot("satin", 0, (2, 0), (3, 0), e69e=1)
_slot("satin-linked", 0, (2, 0), (3, 0), e69e=1, ee9a=0.2)
_slot("satin-linked-first", 0, (2, 0), (3, 0), e69e=1, ee9a=0.2, eea0=0)
_slot("satin-linked-fixed", 0, (2, 0), (3, 0), e69e=1, ee9a=0.5, ee98=1)
_slot("satin-kind-2", 2, (2, 0), (3, 0), e69e=1, ee9a=-0.2)
_slot("satin-kind-3", 3, (2, 0), (3, 0), e69e=1)
_slot("drop", 1, (2, 0), (3, 0), ed26=1)
_slot("drop-fresh", 1, (2, 0), (3, 0), ed26=1, last=(None, 0, 1, 0))
_slot("outline", 0, (2, 0), (3, 0), e6a2=1)
_slot("outline-kind-3", 3, (2, 0), (3, 0), e6a2=1)
_slot("outline-kind-1-ring-wrap", 1, (2, 0), (3, 0), e6a2=1, ed5c=0)
_slot("satin-emit", 0, (2, 0), (5, 0), e69e=1, fdc=1)
_slot("satin-emit-kind-2", 2, (2, 0), (5, 0), e69e=1, fdc=1, ee9a=0.1)

# ---- closing_pair (H'22703E) ------------------------------------------------
def _closing(nm, o1, o2, i=2, e1=1, edf2=1.5, p22=(1, 2), p1a=(0, 0), p0a=(0.5, 3), p12=(0.2, -1),
             rows=((0, 0), (2, 2), (4, 3), (6, 5), (8, 8)), ty=None):
    s, b, w, l = base_seed()
    l(SCR, fb(o1)); l(SCR + 4, fb(o2)); l(0x05EDF2, fb(edf2))
    ring(l, TX, rows); ring(l, TY, [(r[1] * 0.5, r[0] * 0.25) for r in rows] if ty is None else ty)
    pair(l, P22, *p22); pair(l, P1A, *p1a); pair(l, P0A, *p0a); pair(l, P12, *p12)
    case("closing_pair/" + nm, "H'22703E", "_closing_pair", s,
         {"er6": "H'%08X" % SCR},
         OS([Lg(SCR + 4), W(i), W(e1), Lg(TX), Lg(TY), Lg(P22), Lg(P1A), Lg(P0A), Lg(P12)]),
         {"er0": "H'%08X" % SCR, "er1": "H'%08X" % (SCR + 4), "er2": "H'%08X" % i},
         L4([e1, TX, TY, P22, P1A, P0A, P12]))


_closing("first-larger", 2.0, 1.0)
_closing("second-larger", 1.0, 1.5)
_closing("second-much-larger", 1.0, 3.0)          # the ratio capped at two
_closing("second-twice", 1.0, 2.0)                # exactly two: not over
_closing("zero-first", 0.0, 1.0)
_closing("zero-second", 1.0, 0.0)
_closing("both-zero", 0.0, 0.0)
_closing("spread-cap", 2.0, 1.0, edf2=0.1, p0a=(5, 3))
_closing("slot-1", 1.0, 1.2, i=1, e1=2)
_closing("slot-5", 1.5, 1.0, i=5, e1=5)
_closing("vertical", 1.0, 1.0, p22=(1, 2), p1a=(0, 5))
# the working pair on y = 0; ring slot 2 has its two columns on opposite sides
_closing("side-by-column", 1.0, 1.5, e1=2, p22=(1, 2), p1a=(0, 0), ty=((0, 0), (5, -5), (0, 0), (0, 0), (0, 0)))

# ---- spread_pair (H'22EA74) ------------------------------------------------
def _spread(nm, k, v4a, v64, v68, i=2, edf2=1.5, p0a=(1, 4), p12=(0, 2),
            rows=((0, 0), (2, 2), (4, 3), (6, 5), (8, 8))):
    s, b, w, l = base_seed()
    l(0x05EDF2, fb(edf2))
    ring(l, TX, rows); ring(l, TY, [(r[1] * 0.5, r[0] * 0.25) for r in rows])
    pair(l, P0A, *p0a); pair(l, P12, *p12)
    case("spread_pair/" + nm, "H'22EA74", "_spread_pair", s,
         {"er6": "H'%08X" % fb(k)},
         OS([Lg(fb(v4a)), Lg(fb(v64)), Lg(fb(v68)), Lg(TX), Lg(TY), W(i), Lg(P0A), Lg(P12)]),
         {"er0": "H'%08X" % fb(k), "er1": "H'%08X" % fb(v4a), "er2": "H'%08X" % fb(v64)},
         L4([fb(v68), TX, TY, i, P0A, P12]))


_spread("plain", 1.0, 2.0, 0.5, 0.9)
_spread("no-spread", 1.0, 2.0, 0.5, 0.9, edf2=1.0)
_spread("spread-just-over", 1.0, 2.0, 0.5, 0.9, edf2=1.0000001)
_spread("v64-not-under", 1.0, 2.0, 0.9, 0.9)
_spread("v64-over", 1.0, 2.0, 1.0, 0.9)
_spread("slot-1", 0.5, 1.0, 0.5, 0.9, i=1)
_spread("slot-5-wide", 3.0, 0.2, 0.1, 0.9, i=5, edf2=3.0)
_spread("negative-scales", -1.0, -2.0, 0.5, 0.9)

# ---- narrow_tail (H'22E4AE) ------------------------------------------------
def _narrow(nm, w10, uw0c, e1, count, flags, rows=None):
    s, b, w, l = base_seed()
    for k in range(12):
        w(0x05874C + 2 * k, flags[k] if k < len(flags) else 1)
        for c in range(2):
            # not linear in k, or an interpolation would reproduce the seed
            v = (k * k * 0.37 + c * 0.5 + 1.0) if rows is None else rows[k][c]
            l(0x04EAFA + 8 * k + 4 * c, fb(v)); l(0x050A3A + 8 * k + 4 * c, fb(-v * 3.0))
    w(0x05BE04, 0x5A5A); w(SCR, 0x5A5A)
    case("narrow_tail/" + nm, "H'22E4AE", "_narrow_tail", s,
         {"er6": "H'%08X" % w10}, OS([W(uw0c), W(e1), W(count), Lg(SCR)]),
         {"er0": "H'%08X" % w10, "er1": "H'%08X" % uw0c, "er2": "H'%08X" % e1},
         L4([count, SCR]))


_narrow("no-zeros", 1, 5, 0, 10, (1, 1, 1, 1, 1, 1))
_narrow("run-inside", 1, 6, 0, 12, (1, 1, 0, 0, 1, 1, 1))
_narrow("run-inside-col-1", 1, 6, 1, 12, (1, 1, 0, 0, 1, 1, 1))
_narrow("two-runs", 1, 8, 0, 16, (1, 0, 1, 0, 0, 0, 1, 1, 1))
_narrow("run-before-end", 1, 6, 0, 12, (1, 1, 1, 1, 0, 0, 1))
_narrow("run-at-end-matched", 1, 6, 0, 12, (1, 1, 1, 1, 1, 0, 0))     # rows 5 and 6 zero, past the walk
_narrow("run-at-end-mismatch", 1, 6, 0, 13, (1, 1, 1, 1, 1, 0, 0))
_narrow("all-zero-mismatch", 2, 5, 1, 0, (1, 1, 0, 0, 0, 0, 1))
_narrow("start-past-end", 6, 5, 0, 10, (1, 1, 1, 1, 1, 1))
_narrow("single-row", 3, 3, 0, 6, (1, 1, 1, 1, 1, 1))

# ---- gap_scales (H'228248) --------------------------------------------------
def _gap(nm, rows3, cols3, be=(3, 1), e69e=1, ed26=0, eea2=0, eea4=0.5, ee84=1.5, ee8c=0.8,
         eeb4=2.0, eeb8=4.0, v84=3.0, vac=1.0, o64=0.0):
    s, b, w, l = base_seed()
    for k in range(6):
        for c in range(2):
            l(0x04EAFA + 8 * k + 4 * c, fb(k * 1.5 + c * 0.7)); l(0x050A3A + 8 * k + 4 * c, fb(k * -0.4 + c * 2.1))
    for k in range(3):
        w(W36 + 2 * k, rows3[k]); w(W3C + 2 * k, cols3[k])
    w(0x05BE04, be[0]); w(0x05BE02, be[1]); w(0x04E69E, e69e); w(0x05ED26, ed26)
    w(0x05EEA2, eea2); l(0x05EEA4, fb(eea4)); l(0x05EE84, fb(ee84)); l(0x05EE8C, fb(ee8c))
    l(0x05EEB4, fb(eeb4)); l(0x05EEB8, fb(eeb8))
    l(SCR + 0, 0x5A5A5A5A)                      # ang
    l(SCR + 4, fb(v84)); l(SCR + 8, fb(vac))
    l(SCR + 12, 0x5A5A5A5A); l(SCR + 16, 0x5A5A5A5A); l(SCR + 20, 0x5A5A5A5A)   # 4E, 4A, 2A
    l(SCR + 24, fb(o64)); l(0x04E7B4, 0x5A5A5A5A)
    case("gap_scales/" + nm, "H'228248", "_gap_scales", s,
         {"er6": "H'%08X" % W3C},
         L4([W36, SCR, SCR + 4, SCR + 8, SCR + 12, SCR + 16, SCR + 20, SCR + 24]),
         {"er0": "H'%08X" % W3C, "er1": "H'%08X" % W36, "er2": "H'%08X" % SCR},
         L4([SCR + 4, SCR + 8, SCR + 12, SCR + 16, SCR + 20, SCR + 24]))


_gap("satin", (2, 4, 5), (0, 1, 0))
_gap("satin-row-zero", (0, 4, 5), (0, 1, 0))
_gap("satin-row-negative", (0xFFFF, 4, 5), (0, 1, 0), be=(1, 0))
_gap("satin-scaled", (2, 4, 5), (0, 1, 0), eea2=1)
_gap("satin-scaled-zero-frac", (2, 4, 5), (0, 1, 0), eea2=1, eea4=0.0)
_gap("satin-scaled-neg-frac", (2, 4, 5), (0, 1, 0), eea2=1, eea4=-0.5)
_gap("drop", (2, 4, 5), (1, 0, 1), e69e=0, ed26=1)
_gap("drop-scaled-ignored", (2, 4, 5), (1, 0, 1), e69e=0, ed26=1, eea2=1)
_gap("neither", (2, 4, 5), (1, 0, 1), e69e=0)
_gap("neither-row-zero", (0, 4, 5), (1, 1, 1), e69e=0, v84=0.5, vac=8.0)
_gap("running-max", (2, 4, 5), (0, 1, 0), o64=100.0)
_gap("same-rows", (3, 3, 3), (1, 1, 1))

# ---- fit_open (H'226C12) ----------------------------------------------------
def _open(nm, i, be04, e69e=0, be08=1, be02=0, w1a=3, dd46=(2, 3, 4, 5, 6, 7, 8, 9),
          steps=8000000):
    s, b, w, l = base_seed()
    for k in range(8):
        for c in range(2):
            l(0x04EAFA + 8 * k + 4 * c, fb(k * 1.5 + c * 0.7)); l(0x050A3A + 8 * k + 4 * c, fb(k * -0.4 + c * 2.1))
    for k in range(8):
        w(0x05DD46 + 2 * k, dd46[k])
    w(0x05BE04, be04); w(0x05BE02, be02); w(0x05BE06, 0); w(0x05BE08, be08); w(0x04E69E, e69e)
    l(0x05ECF8, fb(11.0)); l(0x05ECFC, fb(12.0)); l(0x05ECEC, fb(13.0)); l(0x05ECF0, fb(14.0))
    l(0x05EDCE, 100); l(0x05EEB4, fb(2.0)); l(0x05EEB8, fb(0.5)); w(0x05ECF6, 0x5A5A)
    ring(l, TX, [(1, 1)] * 5); ring(l, TY, [(2, 2)] * 5)
    w(SCR, w1a); w(SCR + 4, 0x5A5A)                 # w1a, o5c
    for k in range(3):
        w(W36 + 2 * k, 0x5A5A); w(W3C + 2 * k, 0x5A5A)
    w(SCR + 8, 0x5A5A); w(SCR + 12, 7)              # flag, step
    case("fit_open/" + nm, "H'226C12", "_fit_open", s,
         {"er6": "H'%08X" % (SCR + 12)},
         OS([Lg(SCR), Lg(TX), Lg(TY), W(i), Lg(SCR + 4), Lg(W3C), Lg(W36), Lg(SCR + 8)]),
         {"er0": "H'%08X" % (SCR + 12), "er1": "H'%08X" % SCR, "er2": "H'%08X" % TX},
         L4([TY, i, SCR + 4, W3C, W36, SCR + 8]), steps=steps)


_open("later-block-satin", 2, 3, e69e=1)
_open("later-block-be08-zero", 3, 4, be08=0)
_open("later-block-plan", 2, 3, be08=1)
_open("later-block-plan-be08-2", 4, 2, be08=2, be02=1)
_open("first-block", 1, 1)
_open("first-block-zero", 1, 0)

# ---- ring_settle (H'220C3A) ----------------------------------------------
def _settle(nm, mode, cur, gap, new, offs, rows, be04=5, ed5c=2, ed5e=1, ed42=3,
            e6a2=0, e69e=0, steps=12000000):
    s, b, w, l = base_seed(move=True)
    pair_seed(w, l, scales=(0.4, 0.5, 0.75, 1.0, 1.0, 1.0))   # slot one not 1.0: a kind-0 ring_step resets it
    outline_seed(w, l)
    w(0x04E69E, e69e); w(0x05ED26, 0); w(0x04E6A2, e6a2); l(0x05EE9A, 0)
    w(0x05BE04, be04); w(0x05ED5C, ed5c); w(0x05ED5E, ed5e); w(0x05ED42, ed42)
    for k in range(8):
        l(0x058F1A + 4 * k, fb((0.5, 0.75, 0.25, 1.0, 0.6, 0.9, 0.3, 0.8)[k]))
    ring(l, TX, [None if r is None else (r[0], r[2]) for r in rows])
    ring(l, TY, [None if r is None else (r[1], r[3]) for r in rows])
    w(SCR, cur); l(SCR + 4, fb(gap))
    pair(l, P22, new[0], new[2]); pair(l, P1A, new[1], new[3]); pair(l, P02, *offs)
    case("ring_settle/" + nm, "H'220C3A", "_ring_settle", s,
         {"er6": "H'%08X" % mode},
         L4([SCR, SCR + 4, P22, P1A, P02, TX, TY]),
         {"er0": "H'%08X" % mode, "er1": "H'%08X" % SCR, "er2": "H'%08X" % (SCR + 4)},
         L4([P22, P1A, P02, TX, TY]), steps=steps)


FULL = ((0, 0, 0, 1), (1, 0, 1, 1), (2, 0.1, 2, 1.2), (3, 0, 3, 1), (4, 0.2, 4, 0.8))
_settle("small-offsets", 0, 2, 1.0, (5, 0, 5, 1), (0.01, 0.02), FULL)
_settle("small-offsets-mode", 1, 2, 1.0, (5, 0, 5, 1), (0.01, 0.02), FULL)
_settle("offsets-point-15", 0, 2, 1.0, (5, 0, 5, 1), (0.15, 0.1), FULL)
_settle("plain", 0, 2, 1.0, (5, 0, 5, 1), (0.3, 0.2), FULL)
_settle("plain-mode", 1, 2, 1.0, (5, 0, 5, 1), (0.3, 0.2), FULL)
_settle("plain-outline", 0, 2, 1.0, (5, 0, 5, 1), (0.3, 0.2), FULL, e6a2=1)
_settle("plain-satin", 0, 2, 1.0, (5, 0, 5, 1), (0.3, 0.2), FULL, e69e=1)
_settle("gap-under-half", 0, 2, 0.4, (5, 0, 5, 1), (0.3, 0.2), FULL)
_settle("error-negative", 0, 2, 1.0, (5, 0, 5, 1), (0.3, 0.2), FULL, ed42=1)
_settle("wrap-cursor", 0, 5, 1.0, (5, 0, 5, 1), (0.3, 0.2), FULL)
_settle("empty-slots", 0, 2, 1.0, (5, 0, 5, 1), (0.3, 0.2), (None, (1, 0, 1, 1), None, (3, 0, 3, 1), None))
_settle("one-slot", 0, 1, 1.0, (5, 0, 5, 1), (0.3, 0.2), (None, None, None, None, None))
_settle("big-gap", 0, 3, 5.0, (5, 0, 5, 1), (0.3, 0.2), FULL)
_settle("tiny-gap", 0, 3, 0.05, (5, 0, 5, 1), (0.6, 0.2), FULL)
_settle("far-pair", 0, 3, 1.0, (50, 20, 50, 21), (2.0, 0.2), FULL)
_settle("far-pair-mode", 1, 3, 1.0, (50, 20, 50, 21), (2.0, 0.2), FULL)
_settle("skewed-ring", 0, 4, 0.7, (3, 3, 4, 4), (0.5, 0.5),
        ((0, 0, 0, 2), (1, 1, 1, 3), (2, 0, 2, 2), (3, 1, 3, 3), (4, 0, 4, 2)))

spec = {
    "_comment": [
        "app_fitter.c: the segment fitter's subtree, each routine against its",
        "original address. Generated by gen_fitter_cases.py; edit that, not this.",
        "Pointer arguments point into scratch at H'05EF80.",
    ],
    "originalImage": ORIG,
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('fitter_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
