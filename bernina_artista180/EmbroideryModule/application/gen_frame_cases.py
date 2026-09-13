#!/usr/bin/env python3
"""Build frame_routines.json: the four routines screen_frame_update calls.

    cd EmbroideryModule/application && python3 gen_frame_cases.py

    frame_state_reset      H'220028
    frame_transform_load   H'21DC4E
    frame_path_plan        H'228E20
    frame_command_run      H'22DE5C

frame_state_reset reads NOTHING -- it is three hundred stores and five
counted loops -- so a case of it can only be made to say something by
poisoning what it is about to write. The poison is scattered rather than
solid: the tables it fills run from H'044E0C to H'05EF00, which is a
hundred kilobytes, and a seed of that is a seed nobody can read. Each
table gets its first entries, its last entries and a slice out of the
middle instead.
"""
import json
import struct

from movestub import seed_into as seed_step_stub

# ---- the one stub frame_command_run still needs ----------------------
#
# H'228A9C, the one-step driver, gets the recorder from movestub.py for the
# reason set out there.
#
# NOTHING ELSE IS STUBBED ANY MORE. H'22D3F8 was, because live it does not
# return with any state a case could seed; it is C now (app_hub.c), and a
# stub over the original's address would cover only the original side. That
# is the sixth stub in this project to rot and the second to rot because the
# thing under it was finished.
#
# What ends a pass instead is a H'63 command in the path: the hub raises
# H'04E75A when it finds one, and frame_command_run's outer loop leaves on
# that. A path with no H'63 in it runs the hub's own loops until the cursor
# passes H'04E69A, which is why the cases keep H'04E69A small.

# ---- float patterns ---------------------------------------------------
F0    = 0x00000000
F1    = 0x3F800000
F10   = 0x41200000
F100  = 0x42C80000
FN100 = 0xC2C80000
F2    = 0x40000000
F3_5  = 0x40600000
FN3_5 = 0xC0600000
FSTEP = 0x42C80000
FBIG  = 0x46F23000        # 31000.0, past every bound


def seeds(item=0x00, rec=None, e7da=0x3C8EFA03, e96a=0x7F7FFFFF,
          eafe=0x0000, eb00=0x0000, eb02=0x0003, eb04=0x0001,
          cmd=(0, 0, 0, 0, 0), held=(0, 0, 0, 0, 0),
          e69a=0x0064, e75a=0x0001, e75c=0x0000, e756=0x0000, e780=0x0000,
          e77e=0x0000, e78a=0x0000, e786=0x00000000,
          edca=0x00000001, edd2=0x0000, edd4=0x0000,
          edee=0x0000, edf0=0x0000, e782=0x0000, e784=0x0000,
          eeb4=F1, eeb8=F1, eebc=F1, eec0=F0, eeac=0x41133333,
          eeb0=F10, ee90=0x0000, ee92=F0, ee98=0x0000, ee9a=F0,
          ee80=F1, ee84=F1, ee88=F1, ee8c=F1,
          fdc=0x0000, fc4=F0, poison=False, e7dab=None,
          stub=False, path=None, e752=0x0000, e76c=0x0000,
          e75e=0x0000, e760=0x0000, ecmd=None,
          e776=F0, e77a=F0, buf=0x00028F48, fb2=0x00000000, fac=0x00,
          e72c=0x0002, be02=0x0000, be04=0x0000, ecec=F0, ecf0=F0,
          e6a4=0x0000, e69c=0x0000, e6a0=0x0000, e70a=0x0000,
          e754=0x0000, e6d8=0x0000, e73a=0x0000, e71c=F0,
          e7d2=0x40C90FDA, e7ca=0x40490FDC, e7ce=0x3FC90FD8,
          e69e=0x0000, e6a2=0x0000,
          edea=0x00000000, e6da=F0, e6de=F0, e6f6=0x0000,
          tbl=None, e78c=F0, e79c=F0, e7ac=F0, e7b0=F0,
          e790=F0, e7a0=F0, e798=F0, e7a8=F0, e7b8=0x0000,
          ee66=0x3DCCCCCD, ee6a=0x3F800000, poison_blk=False):
    s = {}

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    b(0xFFFFB4, 0x00); b(0xFFFFBC, 0x00)

    # ---- fills first, scalars after -------------------------------------
    if poison:
        # Every scalar block the reset writes, plus the head, a middle
        # slice and the tail of each of its five tables.
        for base, n in ((0x044E00, 0x20), (0x047CF0, 0x20), (0x04ABE0, 0x10),
                        (0x04E680, 0x180), (0x04EAF8, 0x40),
                        (0x0509F0, 0x20), (0x050A40, 0x20),
                        (0x052980, 0x20), (0x0548C0, 0x20),
                        (0x056800, 0x18), (0x0577A0, 0x18),
                        (0x058740, 0x18), (0x058F18, 0x18),
                        (0x059EBC, 0x18), (0x05BE00, 0x20),
                        (0x05DD44, 0x18), (0x05ECE0, 0x230),
                        # the far ends of the eight-byte tables
                        (0x0509F8, 0x18), (0x05298A + 7984, 0x18),
                        (0x0548CA + 7984, 0x18), (0x05BE0E + 7984, 0x18),
                        (0x059EC6 + 7984, 0x18),
                        # and of the four- and two-byte ones
                        (0x058F1E + 3992, 0x10), (0x05DD4C + 3992, 0x10),
                        (0x056808 + 3992, 0x10), (0x0577AC + 3992, 0x10),
                        (0x05874E + 1996, 0x0C),
                        # the per-step records the 3000-loop clears
                        (0x044E0C, 0x18), (0x044E0C + 11992, 0x18),
                        (0x047CF8, 0x18), (0x047CF8 + 11992, 0x18),
                        (0x04ABE4, 0x18)):
            for i in range(n):
                b(base + i, 0x5A)

    for i in range(0x80):
        b(0x05EF00 + i, 0x00)
    for i in range(0x48):
        b(0x044E00 + i, 0x00)
    for i in range(0x48):
        b(0x047CEC + i, 0x00)
    for k in range(5):
        for i in range(0x14):
            b(0x04ABDF + 0x0BBB * k + i, 0x00)
    for i in range(0x20):
        b(0x04E752 + i, 0x00)
    # block_reset's own targets, poisoned so its writes are visible -- both
    # ends of the two per-step tables, because the span it clears is
    # H'04E6D8 halved plus five and a case decides how far that reaches.
    if poison_blk:
        for base in (0x04EB06, 0x050A46, 0x052986, 0x0548C6, 0x05BE0A,
                     0x059EC2):
            for i in range(0x60):
                b(base + i, 0x5A)
            for i in range(0x20):
                b(base + 7984 + i, 0x5A)
        for base in (0x056806, 0x0577AA):
            for i in range(0x40):
                b(base + i, 0x5A)
            for i in range(0x10):
                b(base + 3992 + i, 0x5A)
        for base, n in ((0x05874A, 0x10), (0x04E72E, 0x10), (0x058F1E, 0x10),
                        (0x04E6AA, 0x10), (0x04E6B6, 0x10), (0x04E6C2, 0x10),
                        (0x04E710, 0x10), (0x04E6CE, 0x10), (0x04E69C, 0x10),
                        (0x04E704, 0x14), (0x04E720, 0x10), (0x04E6E2, 0x08),
                        (0x04E73A, 0x04), (0x0577A6, 0x04), (0x05ECF4, 0x02),
                        (0x05BE02, 0x04), (0x05EE0A, 0x04), (0x04E6F8, 0x04)):
            for i in range(n):
                b(base + i, 0x5A)
    for base in (0x04EAFA, 0x050A3A, 0x059EB6, 0x05297A, 0x0548BA):
        for i in range(0x40):
            b(base + i, 0x00)
    for i in range(0x40):
        b(0x04EB06 + i, 0x00)
    for i in range(0x40):
        b(0x050A46 + i, 0x00)
    if stub:
        seed_step_stub(b, s)

    for i in range(0x10):
        b(0x04E68B + i, 0x00)
    for i in range(0x20):
        b(0x04E7DA + i, 0x00)
    for i in range(0x20):
        b(0x04E96A + i, 0x00)
    for i in range(0x10):
        b(0x02001C + item * 16 + i, 0x00)

    # ---- scalars --------------------------------------------------------
    b(0x020422, item)
    if rec is not None:
        for i, v in enumerate(rec):
            b(0x02001C + item * 16 + i, v)

    l(0x04E7DA, e7da)
    if e7dab is not None:
        for i, v in enumerate(e7dab):
            l(0x04E7DA + 4 * i, v)
    for i in range(8):
        l(0x04E96A + 4 * i, e96a)

    w(0x04EAFE, eafe); w(0x04EB00, eb00); w(0x04EB02, eb02); w(0x04EB04, eb04)
    for i, v in enumerate(cmd):
        b(0x04E690 + i, v)
    for i, v in enumerate(held):
        b(0x04E695 + i, v)

    w(0x04E69A, e69a); w(0x04E75A, e75a); w(0x04E75C, e75c)
    w(0x04E756, e756); w(0x04E780, e780); w(0x04E77E, e77e); w(0x04E78A, e78a)
    l(0x04E786, e786)
    w(0x04E782, e782); w(0x04E784, e784); w(0x04E754, 0x0000)
    l(0x04E76E, 0); l(0x04E772, 0)

    l(0x05EDCA, edca); w(0x05EDD2, edd2); w(0x05EDD4, edd4)
    l(0x05EDD6, F0); l(0x05EDDA, F0); l(0x05EDDE, F0); l(0x05EDE2, F0)
    l(0x05EDE6, F0); l(0x05EDEA, edea)
    w(0x05EDEE, edee); w(0x05EDF0, edf0)
    l(0x05ECEC, ecec); l(0x05ECF0, ecf0); w(0x05ECF6, 0x0000)

    # The hub's own state: the block index, the per-pass limit and the
    # four mode words that pick which arm takes a step.
    w(0x05BE02, be02); w(0x05BE04, be04)
    w(0x04E72C, e72c); w(0x04E6D8, e6d8); w(0x04E73A, e73a)
    w(0x04E6A4, e6a4); w(0x04E69C, e69c); w(0x04E6A0, e6a0)
    w(0x04E70A, e70a); w(0x04E754, e754)
    w(0x04E69E, e69e); w(0x04E6A2, e6a2); w(0x04E6A6, 0x0000)
    l(0x04E71C, e71c); l(0x04E7D2, e7d2)
    l(0x04E7CA, e7ca); l(0x04E7CE, e7ce)

    # The path smoother's own working set: the four accumulators it walks
    # the look-ahead with, and the two tolerances the "still going the same
    # way" tests use.
    l(0x04E78C, e78c); l(0x04E79C, e79c)
    l(0x04E7AC, e7ac); l(0x04E7B0, e7b0)
    l(0x04E790, e790); l(0x04E7A0, e7a0)
    l(0x04E798, e798); l(0x04E7A8, e7a8)
    l(0x04E794, F0); l(0x04E7A4, F0)
    w(0x04E7B8, e7b8)
    l(0x05EE66, ee66); l(0x05EE6A, ee6a)

    # The four tables, addressed the way H'2281F6 addresses them: entry n
    # goes at ((n+1)/2 << 3) + ((n mod 2) or 2 << 2), which is the (block,
    # pass) decode the smoother indexes everything by.
    if tbl is not None:
        for n, (tx, ty, tlen, tang) in enumerate(tbl, start=1):
            ix = (((n + 1) // 2) << 3) + ((n % 2) if (n % 2) else 2) * 4
            l(0x04EAFA + ix, tx)
            l(0x050A3A + ix, ty)
            l(0x059EB6 + ix, tlen)
            l(0x05297A + ix, tang)
    l(0x04E6E6, F0); l(0x04E746, F0); l(0x04E74A, F0); l(0x04E74E, F0)
    l(0x04E6DA, e6da); l(0x04E6DE, e6de)
    l(0x04E6EA, F0); l(0x04E6EE, F0)
    w(0x04E6F6, e6f6); w(0x04E6D2, 0x0000); w(0x04E6F2, 0x0000)
    w(0x04E6F4, 0x0000); w(0x05ED02, 0x0000)

    l(0x05EEB4, eeb4); l(0x05EEB8, eeb8); l(0x05EEBC, eebc); l(0x05EEC0, eec0)
    l(0x05EEAC, eeac); l(0x05EEB0, eeb0)
    w(0x05EE90, ee90); l(0x05EE92, ee92); w(0x05EE98, ee98); l(0x05EE9A, ee9a)
    l(0x05EE80, ee80); l(0x05EE84, ee84); l(0x05EE88, ee88); l(0x05EE8C, ee8c)
    w(0x021FDC, fdc); l(0x021FC4, fc4); l(0x021FC8, F0)

    # The design reader's own state. H'04E752 CLEAR is what keeps H'21CF70
    # out of it: the step at H'04E75E / H'04E760 and the commands at
    # H'04E762 are taken as they stand.
    w(0x04E752, e752); w(0x04E76C, e76c)
    w(0x04E75E, e75e); w(0x04E760, e760)
    for i, v in enumerate(ecmd if ecmd is not None else (0, 0, 0, 0, 0)):
        w(0x04E762 + 2 * i, v)
    l(0x04E776, e776); l(0x04E77A, e77a)

    # H'21CF70 answers ZERO when the design buffer pointer has run past
    # H'0444C8, which is the only way to reach design_step_read's two
    # end-of-design arms. H'044E04 is the buffer's base and H'021FB2 how
    # far into it the writer has got.
    l(0x044E04, buf); l(0x021FB2, fb2); b(0x021FAC, fac)

    # The path the cursor walks: one entry per step from index ONE, because
    # that is where both cursor routines start. Nothing reads index zero.
    if path is not None:
        # Entry ZERO carries a marker nothing should ever read, so a cursor
        # that starts one entry early is visible.
        l(0x044E08, 0x5A5A5A5A); l(0x047CF4, 0xA5A5A5A5)
        l(0x044E04, 0x3C3C3C3C); l(0x047CF0, 0xC3C3C3C3)
        for k in range(5):
            b(0x04ABE3 + 0x0BBB * k, 0x5A + k)
            b(0x04ABE2 + 0x0BBB * k, 0x3C + k)
        for n, (x, y, cmds) in enumerate(path, start=1):
            l(0x044E08 + 4 * n, x)
            l(0x047CF4 + 4 * n, y)
            for k, c in enumerate(cmds):
                b(0x04ABE3 + 0x0BBB * k + n, c)
    return s


cases = []


def add(name, addr, sym, kw, result=None, steps=None):
    c = {"name": name, "seed": seeds(**kw),
         "original": {"addr": "H'%06X" % addr},
         "rebuilt": {"symbol": "_" + sym}}
    if result:
        c["original"]["result"] = result
        c["rebuilt"]["result"] = {"er6": "er0", "r6": "r0", "r6l": "r0l"}[result]
    if steps:
        c["steps"] = steps
    cases.append(c)


# ---- frame_state_reset (H'220028) -------------------------------------
add("frame_state_reset/poisoned", 0x220028, "frame_state_reset",
    dict(poison=True), steps=40000000)
add("frame_state_reset/clean", 0x220028, "frame_state_reset",
    dict(), steps=40000000)

# ---- frame_transform_load (H'21DC4E) ----------------------------------
# The sixteen-byte record, byte by byte:
#   0 x scale  1 y scale  2 density A  3 density B  4 stitch length
#   5 mirror   6 rotation 7 density C  8 density D  9 (written)
#   A outline  B thread
DEF = [50, 50, 50, 50, 92, 0, 36, 50, 50, 0, 0, 0, 0, 0, 0, 0]


def rec(**kw):
    r = list(DEF)
    for k, v in kw.items():
        r[int(k[1:], 16)] = v
    return r


for nm, kw in (
        ("defaults",        dict(rec=rec())),
        ("item-3",          dict(item=3, rec=rec())),
        ("item-15",         dict(item=15, rec=rec())),
        ("zero-record",     dict(rec=[0] * 16)),
        ("full-record",     dict(rec=[255] * 16)),
        ("scale-x-small",   dict(rec=rec(b0=1))),
        ("scale-x-large",   dict(rec=rec(b0=200))),
        ("scale-y-small",   dict(rec=rec(b1=1))),
        ("scale-y-large",   dict(rec=rec(b1=200))),
        ("both-scales-one", dict(rec=rec(b0=50, b1=50))),
        ("outline-on",      dict(rec=rec(bA=12))),
        ("outline-unscaled", dict(rec=rec(b0=50, b1=50, bA=12))),
        ("mirror-on",       dict(rec=rec(b5=1))),
        ("rotate-zero",     dict(rec=rec(b6=36))),
        ("rotate-min",      dict(rec=rec(b6=0))),
        ("rotate-max",      dict(rec=rec(b6=72))),
        ("rotate-past",     dict(rec=rec(b6=255))),
        ("stitch-short",    dict(rec=rec(b4=1))),
        ("stitch-long",     dict(rec=rec(b4=200))),
        ("stitch-at-127",   dict(rec=rec(b4=127))),
        ("stitch-at-128",   dict(rec=rec(b4=128))),
        ("thread-on",       dict(rec=rec(bB=25))),
        ("density-a-low",   dict(rec=rec(b2=1))),
        ("density-a-high",  dict(rec=rec(b2=250))),
        ("density-b-low",   dict(rec=rec(b3=1))),
        ("density-c-low",   dict(rec=rec(b7=1))),
        ("density-d-low",   dict(rec=rec(b8=1))),
        ("density-d-at-4",  dict(rec=rec(b8=200))),
        # In band and NOT 1.0 is the only state that raises the flags: a
        # field outside the band is clamped TO 1.0 and raises nothing.
        ("density-a-in-band", dict(rec=rec(b2=60))),
        ("density-b-in-band", dict(rec=rec(b3=60))),
        ("density-c-in-band", dict(rec=rec(b7=60))),
        ("density-d-in-band", dict(rec=rec(b8=60))),
        ("scales-in-band",   dict(rec=rec(b0=60, b1=70))),
        ("fc4-set",         dict(rec=rec(), fc4=F1)),
        ("fc4-negative",    dict(rec=rec(), fc4=FN100)),
        ("scale-const",     dict(rec=rec(), e7da=F1))):
    add("frame_transform_load/" + nm, 0x21DC4E, "frame_transform_load", kw,
        result="r6l", steps=40000000)

# ---- frame_path_plan (H'228E20) ---------------------------------------
for nm, kw in (
        ("first-pass",      dict(e78a=0x0001)),
        ("resume",          dict(e78a=0x0000, edca=0x00000005)),
        ("skip-records",    dict(eafe=0x0001, e78a=0x0001)),
        ("clear-position",  dict(e77e=0x0001, e78a=0x0001)),
        ("near-the-end",    dict(e78a=0x0000, edca=0x00000BB6)),
        ("past-the-end",    dict(e78a=0x0000, edca=0x00000BB8)),
        ("stop-pending",    dict(e78a=0x0001, cmd=(0x63, 0, 0, 0, 0))),
        ("jump-pending",    dict(e78a=0x0001, cmd=(0x0B, 0, 0, 0, 0))),
        ("end-pending",     dict(e78a=0x0001, cmd=(0x0A, 0, 0, 0, 0))),
        ("stitch-pending",  dict(e78a=0x0001, cmd=(0x01, 0, 0, 0, 0))),
        ("move-pending",    dict(e78a=0x0001, cmd=(0x02, 0, 0, 0, 0))),
        ("mixed-pending",   dict(e78a=0x0001, cmd=(0x0A, 0x01, 0x02, 0, 0))),
        ("bounds-reached",  dict(e78a=0x0001, e786=FBIG,
                                 e7dab=[0x3C8EFA03, F1, F1, F1, F1, F1, F1, F1])),
        ("bounds-used-up",  dict(e78a=0x0001, e786=FBIG, e96a=0xFFFFFFFF,
                                 e7dab=[0x3C8EFA03, 0xFFFFFFFF, 0xFFFFFFFF,
                                        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                                        0xFFFFFFFF, 0xFFFFFFFF])),
        ("bounds-shrink",   dict(e78a=0x0001, e786=FBIG, e96a=F1,
                                 e7dab=[0x3C8EFA03, 0xFFFFFFFF, 0xFFFFFFFF,
                                        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                                        0xFFFFFFFF, 0xFFFFFFFF])),
        ("bounds-last-block", dict(e78a=0x0001, e786=FBIG, e96a=F1, eb02=0x0001,
                                   e7dab=[0x3C8EFA03, 0xFFFFFFFF, 0xFFFFFFFF,
                                          0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                                          0xFFFFFFFF, 0xFFFFFFFF])),
        ("slots-full",      dict(e78a=0x0001, e786=FBIG, cmd=(1, 1, 1, 1, 1),
                                 e7dab=[0x3C8EFA03, F1, F1, F1, F1, F1, F1, F1])),
        # H'04E752 CLEAR takes the step straight out of H'04E75E,
        # H'04E760 and H'04E762 and never calls H'21CF70, so a case says
        # what the design's next record was. The record tables are poisoned
        # so the records the planner writes are visible.
        ("read-step",       dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-move",  dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 ecmd=(0x02, 0x63, 0, 0, 0))),
        ("read-step-stitch", dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                  ecmd=(0x01, 0x63, 0, 0, 0))),
        ("read-step-end",   dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 ecmd=(0x0A, 0x63, 0, 0, 0))),
        ("read-step-jump",  dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 ecmd=(0x0B, 0x63, 0, 0, 0))),
        ("read-step-other", dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 ecmd=(0x07, 0x63, 0, 0, 0))),
        ("read-step-gap",   dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 ecmd=(0x01, 0x00, 0x07, 0x63, 0))),
        ("read-step-zero",  dict(poison=True, e78a=0x0001, e75e=0, e760=0,
                                 ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-negative", dict(poison=True, e78a=0x0001, e75e=0xFF9C,
                                    e760=0xFFFD, ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-carried", dict(poison=True, e78a=0x0001, e75e=100,
                                   e760=3, e776=F100, e77a=F3_5,
                                   ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-big",   dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 e776=FBIG, ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-at-30000", dict(poison=True, e78a=0x0001, e75e=0, e760=3,
                                    e776=0x46EA6000,
                                    ecmd=(0x63, 0, 0, 0, 0))),
        # 29999.6 truncates to 29999 and rounds to 30000, which is the one
        # value that tells the planner's two conversions apart at the bound.
        ("read-step-just-under", dict(poison=True, e78a=0x0001, e75e=0,
                                      e760=3, e776=0x46EA5F33,
                                      ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-just-over", dict(poison=True, e78a=0x0001, e75e=0,
                                     e760=3, e776=0x46EA5ECD,
                                     ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-more",  dict(poison=True, e78a=0x0001, e75e=100, e760=3,
                                 e76c=0x0001, e752=0x0000,
                                 ecmd=(0x02, 0, 0, 0, 0))),
        ("read-step-two",   dict(poison=True, e78a=0x0000, edca=0x00000BB6,
                                 e75e=100, e760=3, ecmd=(0x02, 0, 0, 0, 0))),
        # H'04E78A SET puts H'04E786 -- how far along the design the planner
        # has got -- back to ONE, which is above every bound a case would
        # seed, so the two bound arms are skipped. Reaching them means
        # starting a resumed pass instead.
        ("read-step-grow",  dict(poison=True, e78a=0x0000, edca=0x00000001,
                                 e786=FBIG, e7dab=[F1] * 8, e75e=100,
                                 e760=3, ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-shrink-only",
         dict(poison=True, e78a=0x0000, edca=0x00000001, e786=FBIG, e96a=F1,
              e7dab=[0xFFFFFFFF] * 8, e75e=100, e760=3,
              ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-both-bounds",
         dict(poison=True, e78a=0x0000, edca=0x00000001, e786=FBIG, e96a=F1,
              e7dab=[F1] * 8, e75e=100, e760=3, ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-shrink-last",
         dict(poison=True, e78a=0x0000, edca=0x00000001, e786=FBIG, e96a=F1,
              eb02=0x0001, e7dab=[0xFFFFFFFF] * 8, e75e=100, e760=3,
              ecmd=(0x63, 0, 0, 0, 0))),
        ("read-step-slots-full",
         dict(poison=True, e78a=0x0000, edca=0x00000001, e786=FBIG, e96a=F1,
              e7dab=[F1] * 8, e75e=100, e760=3,
              ecmd=(0x01, 0x01, 0x01, 0x01, 0x63)))):
    add("frame_path_plan/" + nm, 0x228E20, "frame_path_plan", kw,
        steps=20000000)

# ---- frame_command_run (H'22DE5C) -------------------------------------
# Only the hub and the one-step driver are stubbed; the cursor is the real
# thing now, reading a path the case lays down at H'044E08 / H'047CF4 /
# H'04ABE3. H'04E69A is small so a pass that never reaches the hub runs off
# the end of the path within a few steps and reaches it that way.
MOVE = (0x02, 0, 0, 0, 0)
STOP = (0x63, 0, 0, 0, 0)
JUMP = (0x0B, 0, 0, 0, 0)
STITCH = (0x01, 0, 0, 0, 0)
NONE = (0, 0, 0, 0, 0)

# The hub CLEARS H'04E75A on the way in and only raises it again when it
# finds a H'63 in the step's commands, so a seeded H'04E75A no longer ends
# anything: every path here has to carry a stop, or frame_command_run's
# outer loop runs for ever. That is the original doing it -- both sides go
# round the same instructions -- and it is what the stub used to hide.
def path_of(*steps):
    """A path ending in a stop, with H'04E69A to match."""
    return list(steps) + [(F0, F0, STOP)]


HUBPATH = path_of((FSTEP, F3_5, NONE), (F100, F3_5, NONE),
                  (F10, FN3_5, NONE))
F20 = 0x41A00000
F30 = 0x41F00000
F0_095 = 0x3DC28F5C
# A path that turns back on itself: up-right, down-right, up-right again,
# so the turn between the second step and the third comes out NEGATIVE and
# the H'04E7D2 fixup has something to fix.
TURNPATH = path_of((F10, F10, NONE), (F20, F0, NONE), (F30, F10, NONE),
                   (F20, F0, NONE))
SHORTBOUND = path_of((F0_095, F0, NONE), (F0, F0, NONE), (F0_095, F0, NONE))
SHORTPATH = path_of((F0, F0, NONE), (F0, F0, NONE), (F0, F0, NONE))


for nm, kw in (
        ("bare-stop",       dict(path=path_of())),
        ("one-move",        dict(path=path_of((FSTEP, F3_5, MOVE)))),
        ("one-jump",        dict(path=path_of((FSTEP, FN3_5, JUMP)))),
        ("one-stitch",      dict(path=path_of((FSTEP, F3_5, STITCH)))),
        ("stitch-then-move", dict(path=path_of((FSTEP, F3_5, STITCH),
                                               (F100, F3_5, MOVE)))),
        ("end-of-design",   dict(path=path_of((FSTEP, F3_5,
                                               (0x0A, 0, 0, 0, 0))))),
        ("hand-over",       dict(path=path_of((FSTEP, F3_5,
                                               (0x62, 0, 0, 0, 0))))),
        ("grow",            dict(path=path_of((FSTEP, F3_5,
                                               (0x60, 0, 0, 0, 0))))),
        ("shrink",          dict(path=path_of((FSTEP, F3_5,
                                               (0x61, 0, 0, 0, 0))))),
        ("other-command",   dict(path=path_of((FSTEP, F3_5,
                                               (0x07, 0, 0, 0, 0))))),
        ("two-commands",    dict(path=path_of((FSTEP, F3_5,
                                               (0x01, 0x02, 0, 0, 0))))),
        ("empty-steps",     dict(path=path_of((F0, F0, NONE),
                                              (F0, F0, NONE)))),
        ("longer-path",     dict(path=path_of((FSTEP, F3_5, MOVE),
                                              (F100, F3_5, STITCH),
                                              (F10, F3_5, MOVE),
                                              (F0, F0, NONE)))),
        ("stop-already-set", dict(e75a=0x0001,
                                  path=path_of((FSTEP, F3_5, MOVE)))),
        ("cursor-zero",     dict(edca=0x00000000,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        # A NEGATIVE cursor cannot be run here: the hub puts the cursor
        # back to H'05EDEA (zero) and then finds it already past where the
        # pass started, so it returns having done nothing and
        # frame_command_run has nothing to end on. The original does the
        # same. step_cursor_read/cursor-negative covers the arithmetic.
        ("cursor-ahead",    dict(edca=0x00000003,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        ("restart-arm",     dict(e756=0x0001, e780=0x0001,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        ("restart-arm-stop", dict(e756=0x0001, e780=0x0001, e75c=0x0001,
                                  path=path_of((FSTEP, F3_5, MOVE)))),
        ("move-scaled",     dict(eeb4=F2, eeb8=F2,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        ("move-rotated",    dict(eebc=F0, eec0=F1,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        ("move-mirrored",   dict(ee90=0x0001,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        ("uneven-scales",   dict(eeb4=F2, eeb8=0x40A00000,
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        ("held-move",       dict(held=MOVE, e782=0x0064, e784=0x0032,
                                 path=path_of())),
        ("held-move-same",  dict(held=MOVE, e782=0x0064, e784=0x0032,
                                 edee=0x0064, edf0=0x0032, path=path_of())),
        ("held-frame",      dict(held=(0x62, 0, 0, 0, 0), path=path_of())),
        ("held-grow",       dict(held=(0x60, 0, 0, 0, 0), path=path_of())),
        ("held-shrink",     dict(held=(0x61, 0, 0, 0, 0), path=path_of())),
        ("held-stitch",     dict(held=STITCH, path=path_of())),
        ("held-end",        dict(held=(0x0A, 0, 0, 0, 0), path=path_of())),
        ("mark-pending",    dict(held=MOVE, edd2=0x0001, path=path_of())),
        ("held-move-forced", dict(held=MOVE, e782=0x0064, e784=0x0032,
                                  edd4=0x0001, path=path_of())),
        # THE FIRST PASS NEVER MOVES: R3 is set on the way in and cleared at
        # the bottom, so stage two turns round at once. These take two
        # passes -- H'04E75C sends the first one back to the top without
        # going through the planner -- and they are the only cases in which
        # the carriage is actually driven.
        ("second-move",     dict(e75c=0x0001,
                                 path=path_of((FSTEP, F3_5, MOVE),
                                              (FSTEP, F3_5, MOVE)))),
        ("second-jump",     dict(e75c=0x0001,
                                 path=path_of((FSTEP, F3_5, JUMP),
                                              (FSTEP, F3_5, JUMP)))),
        ("second-frame",    dict(e75c=0x0001,
                                 path=path_of((FSTEP, F3_5,
                                               (0x62, 0, 0, 0, 0)),
                                              (FSTEP, F3_5,
                                               (0x62, 0, 0, 0, 0))))),
        ("second-mark",     dict(e75c=0x0001,
                                 path=path_of((FSTEP, F3_5,
                                               (0x01, 0x02, 0, 0, 0)),
                                              (FSTEP, F3_5,
                                               (0x01, 0x02, 0, 0, 0))))),
        ("second-scaled",   dict(e75c=0x0001, eeb4=F2, eeb8=F2,
                                 path=path_of((FSTEP, F3_5, MOVE),
                                              (FSTEP, F3_5, MOVE)))),
        ("second-uneven",   dict(e75c=0x0001, eeb4=F2, eeb8=0x40A00000,
                                 path=path_of((FSTEP, F3_5, MOVE),
                                              (FSTEP, F3_5, MOVE)))),
        ("through-planner", dict(e75e=100, e760=3, ecmd=(0x63, 0, 0, 0, 0),
                                 path=path_of((FSTEP, F3_5, MOVE)))),
        # Three drawn steps and then a stop. One drawn step is not enough:
        # the turn is only computed once H'04E73A has gone past H'04E72C,
        # which takes more than a single step.
        #
        # The hub's own arms. A step with ANY command in it is not drawn
        # -- the hub goes straight round for the next one -- so every case
        # that wants to reach the drawing path has to feed it steps with no
        # commands at all, and only then a stop. The first version of these
        # put a command on every step and reached none of it.
        #
        # H'04E73A has to start at or above H'04E72C - 1 as well, or the
        # H'220A14 arm is skipped and the turn and the dispatch with it.
        ("hub-draw",        dict(edea=0x00000001, eb00=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-a",       dict(edea=0x00000001, eb00=0x0001, e6a2=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-a-flag",  dict(edea=0x00000001, eb00=0x0001, e70a=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-b",       dict(edea=0x00000001, eb00=0x0001, e69c=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-c",       dict(edea=0x00000001, eb00=0x0001, e69e=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-d",       dict(edea=0x00000001, eb00=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-blocked", dict(edea=0x00000001, eb00=0x0001, e6a4=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-arm-scaled",  dict(edea=0x00000001, eb00=0x0001, e6a2=0x0001, e754=0x0001,
                                 e73a=0x0002, eeb4=F2, eeb8=F2,
                                 path=HUBPATH)),
        ("hub-arm-outline", dict(edea=0x00000001, eb00=0x0001, e69c=0x0001, ee80=F2,
                                 e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-no-arm",      dict(edea=0x00000001, eb00=0x0000, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-short-step",  dict(edea=0x00000001, eb00=0x0001, e73a=0x0002,
                                 path=SHORTPATH)),
        ("hub-short-step-forced", dict(edea=0x00000001, eb00=0x0001, e73a=0x0002, e6a4=0x0001,
                                       path=SHORTPATH)),
        ("hub-past-limit",  dict(edea=0x00000001, eb00=0x0001, e73a=0x0004, e72c=0x0002,
                                 path=SHORTPATH)),
        ("hub-turn-negative", dict(edea=0x00000001, eb00=0x0001, e73a=0x0002, e71c=F100,
                                   path=HUBPATH)),
        ("hub-turn-large",  dict(edea=0x00000001, eb00=0x0001, e73a=0x0002, e71c=0xC2C80000,
                                 path=HUBPATH)),
        ("hub-within-limit", dict(edea=0x00000001, eb00=0x0001, e73a=0x0000, e72c=0x0002,
                                  path=HUBPATH)),
        ("hub-limit-two",   dict(edea=0x00000001, eb00=0x0001, e72c=0x0002, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-far-block",   dict(edea=0x00000001, be04=0x0002, be02=0x0001, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-no-draw",     dict(edea=0x00000001, ecec=0x46EA6000, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-draw-from",   dict(edea=0x00000001, ecec=F100, ecf0=F3_5,
                                 e73a=0x0002, path=HUBPATH)),
        # The block's own coordinates: NEGATIVE, so the refusal bound has
        # to be a signed compare, and with the two scales DIFFERENT, so
        # which one each axis is divided by is decided -- and so is the
        # divide, which a multiply matches whenever the scale is 1.0.
        ("hub-negative-draw", dict(edea=0x00000001, ecec=FN100, ecf0=F3_5,
                                   e73a=0x0002, path=HUBPATH)),
        ("hub-uneven-draw", dict(edea=0x00000001, ecec=F100, ecf0=F3_5,
                                 eeb4=F2, eeb8=0x40A00000, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-cursor-negative", dict(edea=0xFFFFFFFF, e73a=0x0002,
                                     path=HUBPATH)),
        # 0.095 is between the H'3DB851EC the original tests and the 0.1 a
        # slip would reach for.
        ("hub-short-bound", dict(edea=0x00000001, eb00=0x0001, e73a=0x0002,
                                 path=SHORTBOUND)),
        ("hub-turn-back",   dict(edea=0x00000001, eb00=0x0001, e73a=0x0002,
                                 path=TURNPATH)),
        ("hub-turn-no-draw", dict(edea=0x00000001, eb00=0x0000, e73a=0x0002,
                                  path=TURNPATH)),
        ("hub-arm-both",    dict(edea=0x00000001, eb00=0x0001, e6a2=0x0001,
                                 e69c=0x0001, e73a=0x0002, path=TURNPATH)),
        ("hub-arm-both-flag", dict(edea=0x00000001, eb00=0x0001,
                                   e70a=0x0001, e69c=0x0001, e73a=0x0002,
                                   path=TURNPATH)),
        ("hub-plain-uneven", dict(edea=0x00000001, eb00=0x0001,
                                  e6a4=0x0001, eeb8=F2, e73a=0x0002,
                                  path=TURNPATH)),
        ("hub-plain-uneven-x", dict(edea=0x00000001, eb00=0x0001,
                                    e6a4=0x0001, eeb4=F2, e73a=0x0002,
                                    path=TURNPATH)),
        ("hub-block-500",   dict(edea=0x00000001, be04=0x01F4, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-block-past",  dict(edea=0x00000001, be04=0x03E9, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-cursor-at-end", dict(edea=0x00000004, e73a=0x0002,
                                   path=HUBPATH)),
        ("hub-cursor-one-past", dict(edea=0x00000005, e73a=0x0002,
                                     path=HUBPATH)),
        ("hub-stop-adds",   dict(edea=0x00000001, e6f6=0x0003, e73a=0x0002,
                                 path=HUBPATH)),
        ("hub-half-plan",   dict(edea=0x00000003, e75c=0x0001, e73a=0x0002,
                                 path=path_of((FSTEP, F3_5, NONE),
                                              (F100, F3_5, NONE),
                                              (F10, FN3_5, NONE),
                                              (F20, F0, NONE),
                                              (F30, F10, NONE)))),
        ("hub-half-plan-set", dict(edea=0x00000003, e75c=0x0001,
                                   e780=0x0001, e73a=0x0002,
                                   path=path_of((FSTEP, F3_5, NONE),
                                                (F100, F3_5, NONE),
                                                (F10, FN3_5, NONE),
                                                (F20, F0, NONE),
                                                (F30, F10, NONE)))),
        ("hub-half-plan-756", dict(edea=0x00000003, e756=0x0001,
                                   e73a=0x0002,
                                   path=path_of((FSTEP, F3_5, NONE),
                                                (F100, F3_5, NONE),
                                                (F10, FN3_5, NONE),
                                                (F20, F0, NONE),
                                                (F30, F10, NONE)))),
        # A block that still has commands left in it when the cursor
        # overtakes: E3 set, which is what sends the outer loop round
        # again even after the pass has been called finished.
        ("hub-commands-left", dict(edea=0x00000002, e73a=0x0002,
                                   path=path_of((FSTEP, F3_5, NONE),
                                                (F100, F3_5, STITCH)))),
        ("hub-two-step",    dict(edea=0x00000002, e6d8=0x0001, e73a=0x0002,
                                 path=path_of((FSTEP, F3_5, NONE),
                                              (F100, F3_5, STITCH))))):
    kw = dict(kw)
    kw["stub"] = True
    kw.setdefault("e69a", len(kw["path"]))
    add("frame_command_run/" + nm, 0x22DE5C, "frame_command_run", kw,
        steps=20000000)

# ---- path_smooth (H'224398) -------------------------------------------
# Reached through frame_command_run it never gets past its first dozen
# lines -- probes planted at look_ahead_init, corner_found, measure_corner,
# walk_out, finish_corner and step_on fired on NONE of the 196 cases -- so
# it gets its own direct cases. What they have to arrange:
#
#   H'04E6D8 between 6 and 12 when the step is taken, or the look-ahead is
#            never entered at all (the pass has not seen enough steps yet)
#   H'05EDCA at or below the cursor the caller passes in ER6
#   H'04E69A at or above H'05EDCA, and H'05BE04 no more than a thousand
#   a step in the path with NO commands on it, so it counts as plain
#
# and then the four tables have to hold a plan for the look-ahead to walk.
# TBL entry n is written where H'2281F6's (block, pass) decode puts it.
FA = 0x3F800000     # 1.0
FB = 0x40000000     # 2.0
FQ = 0x3FC90FF9     # pi/2
FQN = 0xBFC90FF9    # -pi/2
FE = 0x3F490FF9     # pi/4
FEN = 0xBF490FF9    # -pi/4
FLEN = 0x3F800000   # a unit-length step
SMOOTH_BLK = 0x05EF00

# Paths whose coordinates actually move, which is what the look-ahead needs:
# its three "still going the same way" tests compare a step against the one
# TWO before it, so a path that stands still never gets past the first.
RUN_STRAIGHT = [(0x41200000, 0x00000000, NONE), (0x41A00000, 0x00000000, NONE), (0x41F00000, 0x00000000, NONE), (0x42200000, 0x00000000, NONE), (0x42480000, 0x00000000, NONE), (0x42700000, 0x00000000, NONE), (0x428C0000, 0x00000000, NONE), (0x42A00000, 0x00000000, NONE), (0x42B40000, 0x00000000, NONE), (F0, F0, STOP)]
RUN_CORNER = [(0x41200000, 0x00000000, NONE), (0x41A00000, 0x00000000, NONE), (0x41F00000, 0x00000000, NONE), (0x42200000, 0x00000000, NONE), (0x42480000, 0x00000000, NONE), (0x42480000, 0x41200000, NONE), (0x42480000, 0x41A00000, NONE), (0x42480000, 0x41F00000, NONE), (0x42480000, 0x42200000, NONE), (0x42480000, 0x42480000, NONE), (F0, F0, STOP)]
RUN_ZIGZAG = [(0x41200000, 0x41200000, NONE), (0x41A00000, 0xC1200000, NONE), (0x41F00000, 0x41200000, NONE), (0x42200000, 0xC1200000, NONE), (0x42480000, 0x41200000, NONE), (0x42700000, 0xC1200000, NONE), (0x428C0000, 0x41200000, NONE), (0x42A00000, 0xC1200000, NONE), (0x42B40000, 0x41200000, NONE), (0x42C80000, 0xC1200000, NONE), (F0, F0, STOP)]
# Spacing that VARIES at first and then settles. The early differences make
# the run's length test fail, which is what lets E1 climb to five; the
# settled ones make the same test pass again once the corner is in view,
# which is the only way through to the corner measurement.
RUN_TUNED = [(0x3F800000, 0x00000000, NONE), (0x40400000, 0x00000000, NONE), (0x40E00000, 0x00000000, NONE), (0x41880000, 0x00000000, NONE), (0x41D80000, 0x00000000, NONE), (0x42140000, 0x40000000, NONE), (0x423C0000, 0x00000000, NONE), (0x42640000, 0x00000000, NONE), (0x42860000, 0x00000000, NONE), (F0, F0, STOP)]
RUN_TUNED_NEG = [(0x3F800000, 0x00000000, NONE), (0x40400000, 0x00000000, NONE), (0x40E00000, 0x00000000, NONE), (0x41880000, 0x00000000, NONE), (0x41D80000, 0x00000000, NONE), (0x42140000, 0xC0000000, NONE), (0x423C0000, 0x00000000, NONE), (0x42640000, 0x00000000, NONE), (0x42860000, 0x00000000, NONE), (F0, F0, STOP)]
RUN_TUNED_BIG = [(0x3F800000, 0x00000000, NONE), (0x40400000, 0x00000000, NONE), (0x40E00000, 0x00000000, NONE), (0x41880000, 0x00000000, NONE), (0x41D80000, 0x00000000, NONE), (0x42140000, 0x40C00000, NONE), (0x423C0000, 0x00000000, NONE), (0x42640000, 0x00000000, NONE), (0x42860000, 0x00000000, NONE), (F0, F0, STOP)]
RUN_TUNED_FLAT = [(0x3F800000, 0x00000000, NONE), (0x40400000, 0x00000000, NONE), (0x40E00000, 0x00000000, NONE), (0x41880000, 0x00000000, NONE), (0x41D80000, 0x00000000, NONE), (0x42140000, 0x00000000, NONE), (0x423C0000, 0x00000000, NONE), (0x42640000, 0x00000000, NONE), (0x42860000, 0x00000000, NONE), (F0, F0, STOP)]

RUN_TINY = [(0x412051EC, 0x3CA3D70A, NONE), (0x4120A3D7, 0x3D23D70A, NONE), (0x4120F5C3, 0x3D75C28F, NONE), (0x412147AE, 0x3DA3D70A, NONE), (0x4121999A, 0x3DCCCCCD, NONE), (0x4121EB85, 0x3DF5C28F, NONE), (0x41223D71, 0x3E0F5C29, NONE), (0x41228F5C, 0x3E23D70A, NONE), (0x4122E148, 0x3E3851EC, NONE), (0x41233333, 0x3E4CCCCD, NONE), (F0, F0, STOP)]
RUN_WIDE = [(0x42C80000, 0x42480000, NONE), (0x43480000, 0x42C80000, NONE), (0x43960000, 0x43160000, NONE), (0x43C80000, 0x43480000, NONE), (0x43FA0000, 0x437A0000, NONE), (0x44160000, 0x43960000, NONE), (0x442F0000, 0x43AF0000, NONE), (0x44480000, 0x43C80000, NONE), (0x44610000, 0x43E10000, NONE), (0x447A0000, 0x43FA0000, NONE), (F0, F0, STOP)]

# A straight run: every step the same length and the same direction.
STRAIGHT = [(0x41200000, 0x00000000, FLEN, 0x00000000)] * 10
# A run that turns a right angle half way along -- the corner the smoother
# is looking for.
CORNER = ([(0x41200000, 0x00000000, FLEN, 0x00000000)] * 4
          + [(0x41200000, 0x41200000, FLEN, FQ)] * 6)
# The same corner the other way round, so the two turns have opposite signs.
ZIGZAG = [(0x41200000, 0x00000000, FLEN, FE if (n % 2) else FEN)
          for n in range(10)]

# A plan built to walk the look-ahead all the way to the corner test, which
# takes some arranging. The three "still going the same way" tests have to
# FAIL for three passes running -- that is what lets E1 climb to five -- and
# then pass on the fourth. Test two compares entry n-2's x against entry
# n's, so the x column goes 10, 10, 30, 10: n=2 against nothing (zero),
# n=3 against n=1, and n=4 against n=2, which finally matches.
#
# Then the two turns either side of the corner have to come out with
# OPPOSITE signs and both within a radian, which is what entry 3's +0.5 and
# entry 5's -0.5 against entry 2's zero give.
SHARP = [
    (0x41200000, 0x0, FLEN, 0x0),
    (0x41200000, 0x0, FLEN, 0x0),
    (0x41f00000, 0x0, FLEN, 0x3f000000),
    (0x41200000, 0x0, FLEN, 0x3f000000),
    (0x41200000, 0x41200000, FLEN, 0xbf000000),
] + [(0x41200000, 0x41200000, FLEN, 0xbf000000)] * 5


def sm(nm, kw):
    kw = dict(kw)
    kw.setdefault("e69a", 0x0014)
    kw.setdefault("edca", 0x00000001)
    kw.setdefault("e6d8", 0x0005)
    kw.setdefault("e72c", 0x0002)
    kw.setdefault("path", [(FSTEP, F3_5, NONE)] * 6 + [(F0, F0, STOP)])
    kw.setdefault("tbl", STRAIGHT)
    c = {"name": "path_smooth/" + nm, "seed": seeds(**kw),
         "original": {"addr": "H'224398",
                      "regs": {"er6": "H'0000000A"},
                      "stack": {"H'0004": "4:H'%08X" % SMOOTH_BLK}},
         "rebuilt": {"symbol": "_path_smooth",
                     "regs": {"er0": "H'0000000A",
                              "er1": "H'%08X" % SMOOTH_BLK}},
         "steps": 20000000}
    cases.append(c)


for nm, kw in (
        ("straight",        dict()),
        ("corner",          dict(tbl=CORNER)),
        ("zigzag",          dict(tbl=ZIGZAG)),
        ("too-few-steps",   dict(e6d8=0x0001)),
        ("too-many-steps",  dict(e6d8=0x000C)),
        ("just-enough",     dict(e6d8=0x0005)),
        ("at-the-top",      dict(e6d8=0x000B)),
        ("cursor-past",     dict(edca=0x0000000B)),
        ("plan-short",      dict(e69a=0x0002)),
        ("block-past-1000", dict(be04=0x03E9)),
        ("mid-corner",      dict(e6a4=0x0001, tbl=CORNER)),
        ("mid-corner-hit",  dict(e6a4=0x0001, tbl=CORNER, e790=0x41200000,
                                 e7a0=0x00000000)),
        ("mid-corner-shrink", dict(e6a4=0x0001, tbl=CORNER, e7b8=0x0001)),
        ("no-draw",         dict(ecec=0x46EA6000)),
        ("draw-from",       dict(ecec=F100, ecf0=F3_5)),
        ("draw-uneven",     dict(ecec=F100, ecf0=F3_5, eeb4=FB,
                                 eeb8=0x40A00000)),
        ("stitch-in-path",  dict(path=[(FSTEP, F3_5, NONE)] * 3
                                 + [(FSTEP, F3_5, STITCH)]
                                 + [(FSTEP, F3_5, NONE)] * 3
                                 + [(F0, F0, STOP)])),
        ("stop-in-path",    dict(path=[(FSTEP, F3_5, NONE)] * 3
                                 + [(FSTEP, F3_5, STOP)])),
        ("end-in-path",     dict(e6a4=0x0001,
                                 path=[(FSTEP, F3_5, NONE)] * 2
                                 + [(FSTEP, F3_5, (0x0A, 0, 0, 0, 0))]
                                 + [(FSTEP, F3_5, NONE)] * 3
                                 + [(F0, F0, STOP)])),
        ("tight-tolerance", dict(ee66=0x3CA3D70A, tbl=CORNER)),
        ("loose-tolerance", dict(ee66=0x3F800000, tbl=CORNER)),
        ("axis-tolerance",  dict(ee6a=0x3CA3D70A, tbl=CORNER)),
        ("accumulators",    dict(e7ac=0x41200000, e7b0=0x3F800000,
                                 tbl=CORNER)),
        ("limit-one",       dict(e72c=0x0001, tbl=CORNER)),
        ("limit-four",      dict(e72c=0x0004, tbl=CORNER)),
        ("far-block",       dict(be04=0x0002, be02=0x0001, tbl=CORNER)),
        ("turn-const",      dict(e7d2=0x40C90FD0, tbl=ZIGZAG)),
        # THE TABLES ARE NOT STATIC. H'2276EE moves H'05BE02 and H'05BE04
        # on after every step, and the smoother writes the step it has just
        # read into H'04EAFA and H'050A3A at the new index -- so what the
        # look-ahead reads back is the PATH, not what a case seeded into the
        # tables. Steering it means steering the path.
        ("run-straight",    dict(path=RUN_STRAIGHT)),
        ("run-corner",      dict(path=RUN_CORNER)),
        ("run-zigzag",      dict(path=RUN_ZIGZAG)),
        ("run-corner-long", dict(path=RUN_CORNER, e6d8=0x0007)),
        ("run-corner-early", dict(path=RUN_CORNER, e6d8=0x0004)),
        ("run-corner-tight", dict(path=RUN_CORNER, ee66=0x3CA3D70A)),
        ("run-corner-loose", dict(path=RUN_CORNER, ee66=0x3F800000)),
        ("run-corner-axis", dict(path=RUN_CORNER, ee6a=0x41200000)),
        ("run-corner-axis-tight", dict(path=RUN_CORNER, ee6a=0x3CA3D70A)),
        ("run-corner-scaled", dict(path=RUN_CORNER, eeb4=FB, eeb8=FB)),
        ("run-corner-uneven", dict(path=RUN_CORNER, eeb4=FB,
                                   eeb8=0x40A00000)),
        ("run-corner-from",  dict(path=RUN_CORNER, ecec=F100, ecf0=F3_5)),
        ("run-corner-acc",   dict(path=RUN_CORNER, e7ac=0x41200000,
                                  e7b0=0x41200000)),
        ("run-corner-limit4", dict(path=RUN_CORNER, e72c=0x0004)),
        ("run-tuned",       dict(path=RUN_TUNED)),
        ("run-tuned-neg",   dict(path=RUN_TUNED_NEG)),
        ("run-tuned-big",   dict(path=RUN_TUNED_BIG)),
        ("run-tuned-flat",  dict(path=RUN_TUNED_FLAT)),
        ("run-tuned-loose", dict(path=RUN_TUNED, ee66=0x3F000000)),
        ("run-tuned-axis",  dict(path=RUN_TUNED, ee6a=0x42C80000)),
        ("run-tuned-long",  dict(path=RUN_TUNED, e6d8=0x0008)),
        ("run-tuned-acc",   dict(path=RUN_TUNED, e7ac=0x3F800000,
                                 e7b0=0x00000000)),
        ("run-tiny",        dict(path=RUN_TINY)),
        ("run-wide",        dict(path=RUN_WIDE)),
        ("sharp",           dict(tbl=SHARP, e7ac=0x00000000,
                                 e7b0=0x00000000)),
        ("sharp-legs-even", dict(tbl=SHARP, e7ac=0x00000000,
                                 e7b0=0x00000000, e69a=0x0028)),
        ("sharp-tight",     dict(tbl=SHARP, e7ac=0x00000000,
                                 e7b0=0x00000000, ee66=0x3CA3D70A)),
        ("sharp-wide-axis", dict(tbl=SHARP, e7ac=0x00000000,
                                 e7b0=0x00000000, ee6a=0x41200000)),
        ("sharp-offset",    dict(tbl=SHARP, e7ac=0x41200000,
                                 e7b0=0x41200000)),
        ("sharp-long-run",  dict(tbl=SHARP, e7ac=0x00000000, e7b0=0x00000000,
                                 e6d8=0x0009))):
    sm(nm, kw)

# ---- block_reset (H'223B32) -------------------------------------------
# No arguments and no calls: three dozen scalars back to their defaults and
# two per-step tables cleared as far as H'04E6D8 halved plus five, capped at
# a thousand. It reads NOTHING but H'04E6D8, so that and the poison are the
# whole of a case.
for nm, kw in (
        ("empty",           dict(e6d8=0x0000)),
        ("one-step",        dict(e6d8=0x0001)),
        ("two-steps",       dict(e6d8=0x0002)),
        ("nine-steps",      dict(e6d8=0x0009)),
        ("hundred",         dict(e6d8=0x0064)),
        ("just-under-cap",  dict(e6d8=0x07C6)),
        ("at-the-cap",      dict(e6d8=0x07C8)),
        ("past-the-cap",    dict(e6d8=0x0BB8)),
        ("odd-count",       dict(e6d8=0x0007)),
        ("negative-count",  dict(e6d8=0xFFFF))):
    kw = dict(kw)
    kw["poison_blk"] = True
    cases.append({"name": "block_reset/" + nm, "seed": seeds(**kw),
                  "original": {"addr": "H'223B32"},
                  "rebuilt": {"symbol": "_block_reset"},
                  "steps": 20000000})

# ---- step_length (H'220A14) -------------------------------------------
# sqrt((y0-y1)^2 + (x0-x1)^2), with the sum made absolute before the root
# and the Y square as the LEFT operand of the add -- which is what decides
# the rounding. H'22F268, the root itself, is still the original's.
LEN_OUT = 0x05EF00
LN0 = 0x00000000
LN3 = 0x40400000     # 3.0
LN4 = 0x40800000     # 4.0
LN5 = 0x40A00000     # 5.0
LNN3 = 0xC0400000
LNN4 = 0xC0800000
LNBIG = 0x7F000000   # big enough that the square saturates

for nm, x0, y0, x1, y1 in (
        ("zero",            LN0, LN0, LN0, LN0),
        ("three-four-five", LN0, LN0, LN3, LN4),
        ("along-x",         LN0, LN0, LN5, LN0),
        ("along-y",         LN0, LN0, LN0, LN5),
        ("negative-x",      LN0, LN0, LNN3, LN4),
        ("negative-y",      LN0, LN0, LN3, LNN4),
        ("both-negative",   LNN3, LNN4, LN0, LN0),
        ("offset",          LN3, LN4, LN5, LN0),
        ("same-point",      LN5, LN3, LN5, LN3),
        ("unit-x",          0x3F800000, LN0, LN0, LN0),
        ("tiny",            0x3DCCCCCD, LN0, LN0, LN0),
        ("huge",            LNBIG, LN0, LN0, LN0),
        ("huge-both",       LNBIG, LNBIG, LN0, LN0),
        ("saturating",      LNBIG, LN0, 0xFF000000, LN0)):
    cases.append({
        "name": "step_length/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'220A14",
                     "regs": {"er6": "H'%08X" % x0},
                     "stack": {"H'0004": "4:H'%08X" % y0,
                               "H'0008": "4:H'%08X" % x1,
                               "H'000C": "4:H'%08X" % y1,
                               "H'0010": "4:H'%08X" % LEN_OUT}},
        "rebuilt": {"symbol": "_step_length",
                    "regs": {"er0": "H'%08X" % x0,
                             "er1": "H'%08X" % y0,
                             "er2": "H'%08X" % x1},
                    "stack": {"H'0004": "4:H'%08X" % y1,
                              "H'0008": "4:H'%08X" % LEN_OUT}}})

# ---- plan_index (H'2281F6) --------------------------------------------
# The (block, pass) decode everything in the screen block is addressed by.
# Pass is the step number's parity with ZERO written out as two; block is
# the number plus one, halved. Both go through separate pointers, which is
# why callers hold the two halves at offsets that need not be adjacent.
PIX_PASS = 0x05EF00
PIX_BLOCK = 0x05EF04

for nm, n in (("one", 1), ("two", 2), ("three", 3), ("four", 4),
              ("five", 5), ("six", 6), ("zero", 0), ("ninety-nine", 99),
              ("hundred", 100), ("thousand", 1000),
              ("negative-one", 0xFFFF), ("negative-two", 0xFFFE),
              ("big", 0x7FFF), ("past-signed", 0x8000)):
    cases.append({
        "name": "plan_index/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'2281F6",
                     "regs": {"er6": "H'%08X" % n},
                     "stack": {"H'0004": "4:H'%08X" % PIX_PASS,
                               "H'0008": "4:H'%08X" % PIX_BLOCK}},
        "rebuilt": {"symbol": "_plan_index",
                    "regs": {"er0": "H'%08X" % n,
                             "er1": "H'%08X" % PIX_PASS,
                             "er2": "H'%08X" % PIX_BLOCK}}})

# ---- fp_sqrt (H'22F268) -----------------------------------------------
# Newton's method in double precision. Zero answers zero; anything BELOW
# zero answers zero AND leaves H'21 at H'021FDE, which is the only trace
# that arm leaves behind.
for nm, w in (
        ("v0", 0x00000000),
        ("v1", 0x3F800000),
        ("v4", 0x40800000),
        ("v2", 0x40000000),
        ("v0p25", 0x3E800000),
        ("v100", 0x42C80000),
        ("v10000", 0x461C4000),
        ("v1em06", 0x358637BD),
        ("v1e20", 0x60AD78EC),
        ("v3p4e38", 0x7F7FC99E),
        ("v0p5", 0x3F000000),
        ("v0p75", 0x3F400000),
        ("v1p5", 0x3FC00000),
        ("v9", 0x41100000),
        ("v16", 0x41800000),
        ("v1024", 0x44800000),
        ("v1023", 0x447FC000),
        ("v1em30", 0x0DA24260),
        ("v7", 0x40E00000),
        ("v2p5", 0x40200000),
        ("v1em38", 0x006CE3EE),
        ("v123456", 0x47F12000),
        ("v0p001", 0x3A83126F),
        ("v65536", 0x47800000),
        ("v65535", 0x477FFF00),
        ("v8", 0x41000000),
        ("negative-one", 0xBF800000),
        ("negative-big", 0xE0AD78EC),
        ("negative-tiny", 0x8DA24260),
        ("negative-zero", 0x80000000),
        ("exp255", 0x7F800000),
        ("exp255-mant", 0x7FFFFFFF),
        ("denormal", 0x00000001),
        ("smallest-normal", 0x00800000),):
    cases.append({
        "name": "fp_sqrt/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'22F268", "regs": {"er6": "H'%08X" % w},
                     "result": "er6"},
        "rebuilt": {"symbol": "_fp_sqrt", "regs": {"er0": "H'%08X" % w},
                    "result": "er0"}})

# ---- cursor_advance (H'2276EE) ----------------------------------------
# The (pass, block) pair moves on by n steps -- two passes to a block, so
# n/2 blocks and a flip of the pass when n is odd. The third pointer is an
# out-of-range flag, cleared on the way in and set to H'FFFF if the block
# lands at or below zero.
CA_PASS = 0x05EF00
CA_BLOCK = 0x05EF04
CA_FLAG = 0x05EF08

for nm, n, pas, blk in (
        ("one-from-pass-1",     1, 1, 1),
        ("one-from-pass-2",     1, 2, 1),
        ("two-from-pass-1",     2, 1, 1),
        ("two-from-pass-2",     2, 2, 1),
        ("three-from-pass-1",   3, 1, 1),
        ("three-from-pass-2",   3, 2, 1),
        ("zero-from-pass-1",    0, 1, 5),
        ("zero-from-pass-2",    0, 2, 5),
        ("back-one-pass-1",     0xFFFF, 1, 5),
        ("back-one-pass-2",     0xFFFF, 2, 5),
        ("back-two-pass-1",     0xFFFE, 1, 5),
        ("back-two-pass-2",     0xFFFE, 2, 5),
        ("back-three-pass-1",   0xFFFD, 1, 5),
        ("back-three-pass-2",   0xFFFD, 2, 5),
        ("underflow",           0xFFFF, 1, 1),
        ("underflow-exact",     0xFFFF, 1, 2),
        ("already-zero",        0, 1, 0),
        ("already-negative",    0, 1, 0xFFFF),
        ("pass-out-of-range",   1, 3, 4),
        ("pass-zero",           1, 0, 4),
        ("big-forward",         1000, 1, 1),
        ("big-back",            0x10000 - 1000, 2, 600),
        ("most-negative",       0x8000, 1, 4),
        ("most-positive",       0x7FFF, 1, 1),
        ("block-at-top",        1, 2, 0x7FFF)):
    seed = seeds()
    seed["H'%06X" % CA_PASS] = "H'%02X" % (pas >> 8)
    seed["H'%06X" % (CA_PASS + 1)] = "H'%02X" % (pas & 0xFF)
    seed["H'%06X" % CA_BLOCK] = "H'%02X" % (blk >> 8)
    seed["H'%06X" % (CA_BLOCK + 1)] = "H'%02X" % (blk & 0xFF)
    seed["H'%06X" % CA_FLAG] = "H'5A"
    seed["H'%06X" % (CA_FLAG + 1)] = "H'5A"
    cases.append({
        "name": "cursor_advance/" + nm,
        "seed": seed,
        "original": {"addr": "H'2276EE",
                     "regs": {"er6": "H'%08X" % n},
                     "stack": {"H'0004": "4:H'%08X" % CA_PASS,
                               "H'0008": "4:H'%08X" % CA_BLOCK,
                               "H'000C": "4:H'%08X" % CA_FLAG}},
        "rebuilt": {"symbol": "_cursor_advance",
                    "regs": {"er0": "H'%08X" % n,
                             "er1": "H'%08X" % CA_PASS,
                             "er2": "H'%08X" % CA_BLOCK},
                    "stack": {"H'0004": "4:H'%08X" % CA_FLAG}}})

# ---- outline_step (H'2225FE) ------------------------------------------
# The first of frame_hub's four arms: it decides whether the step in hand
# continues the run or breaks it, and says so in the word its caller points
# it at. Almost everything it reads is an angle, and none of it is in the
# baseline seeds, so these cases carry their own.
OUT_W = 0x05EF00
PIF = 0x40490FDB
TWOPIF = 0x40C90FDB

OUT_DEFAULTS = dict(
    e7da=0x3C8EFA03,
    e700=PIF,
    e70a=0x0000, e70c=0x0000, e70e=0x0000, e6a2=0x0000, e6d4=0x0004,
    e6d2=0x0002, e6d8=0x0008, e6ce=0x0001, e6d0=0x0002,
    e6f2=0x0001, e6f4=0x0001, e73c=0x0000, e736=0x00000000,
    e706=0x40A00000,
    e718=0x00000000, e724=0x00000000, e728=0x00000000, e720=0x00000000,
    e6b2=0x00000000, e6e6=0x00000000, e6e2=0x3F800000,
    e6b6=0x00000000, e6ba=0x41200000, e6be=0x41A00000,
    e6c2=0x00000000, e6c6=0x00000000, e6ca=0x00000000,
    e6da=0x41F00000, e6de=0x00000000,
    e6ea=0x42200000, e6ee=0x00000000,
    e6aa=0x00000000, e6ae=0x00000000,
    e710=0x00000000, e714=0x00000000,
    ee16=0x42C80000, ee1e=0x3F800000, ee22=0x41200000, ee26=0x3F000000,
    ee42=0x3F800000, ee52=0x3F800000, ee76=0x0000, ee78=0x0000,
    ee7a=0x00000000, ee0a=0x00000000, s77a8=0x0000, e7ca=0x40490FDC,
    e72e=0x00000000, e732=0x3F800000, ee4a=0x40000000,
    ee4e=0x3F000000, ee56=0x40400000, ee5a=0x3F000000,
    ee5e=0x3DCCCCCD)

OUT_MAP = (
    ("e7da", 0x04E7DA, 4), ("e700", 0x04E700, 4),
    ("e70a", 0x04E70A, 2), ("e70c", 0x04E70C, 2),
    ("e70e", 0x04E70E, 2), ("e6a2", 0x04E6A2, 2),
    ("e6d4", 0x04E6D4, 2), ("e6d2", 0x04E6D2, 2),
    ("e6d8", 0x04E6D8, 2), ("e6ce", 0x04E6CE, 2),
    ("e6d0", 0x04E6D0, 2), ("e6f2", 0x04E6F2, 2),
    ("e6f4", 0x04E6F4, 2), ("e73c", 0x04E73C, 2),
    ("e736", 0x04E736, 4), ("e706", 0x04E706, 4),
    ("e718", 0x04E718, 4), ("e724", 0x04E724, 4),
    ("e728", 0x04E728, 4), ("e720", 0x04E720, 4),
    ("e6b2", 0x04E6B2, 4), ("e6e6", 0x04E6E6, 4),
    ("e6e2", 0x04E6E2, 4), ("e6b6", 0x04E6B6, 4),
    ("e6ba", 0x04E6BA, 4), ("e6be", 0x04E6BE, 4),
    ("e6c2", 0x04E6C2, 4), ("e6c6", 0x04E6C6, 4),
    ("e6ca", 0x04E6CA, 4), ("e6da", 0x04E6DA, 4),
    ("e6de", 0x04E6DE, 4), ("e6ea", 0x04E6EA, 4),
    ("e6ee", 0x04E6EE, 4), ("e6aa", 0x04E6AA, 4),
    ("e6ae", 0x04E6AE, 4), ("e710", 0x04E710, 4),
    ("e714", 0x04E714, 4), ("ee16", 0x05EE16, 4),
    ("ee1e", 0x05EE1E, 4), ("ee22", 0x05EE22, 4),
    ("ee26", 0x05EE26, 4), ("ee42", 0x05EE42, 4),
    ("ee52", 0x05EE52, 4), ("ee76", 0x05EE76, 2),
    ("ee78", 0x05EE78, 2), ("ee7a", 0x05EE7A, 4),
    ("ee0a", 0x05EE0A, 4), ("s77a8", 0x0577A8, 2),
    ("e7ca", 0x04E7CA, 4), ("e72e", 0x04E72E, 4),
    ("e732", 0x04E732, 4), ("ee4a", 0x05EE4A, 4),
    ("ee4e", 0x05EE4E, 4), ("ee56", 0x05EE56, 4),
    ("ee5a", 0x05EE5A, 4), ("ee5e", 0x05EE5E, 4))


def outline_seed(**kw):
    v = dict(OUT_DEFAULTS)
    v.update(kw)
    sd = seeds()

    def put(a, n, size):
        for k in range(size):
            sd["H'" + ("%06X" % (a + k))] = "H'" + (
                "%02X" % ((n >> (8 * (size - 1 - k))) & 0xFF))

    for name, addr, size in OUT_MAP:
        put(addr, v[name], size)

    put(0x059EB6 + ((1 << 3) + (1 << 2)), 0x41200000, 4)
    for k in range(16):
        sd["H'" + ("%06X" % (0x056800 + k))] = "H'00"
        sd["H'" + ("%06X" % (0x05BDF6 + k))] = "H'00"
    # LAST, and deliberately so: the turn table at H'05BDF6 is indexed by
    # (block << 3) + (pass << 2), so entry (1, 1) lands on H'05BE02 -- the
    # cursor's own pass word. Clearing the table first and setting the
    # cursor after is the only order that leaves both as intended, and the
    # first version of these cases had it the other way round, which left
    # the cursor at zero and every table read pointing at entry 0.
    put(0x05BE02, 0x0001, 2)
    put(0x05BE04, 0x0001, 2)
    put(OUT_W, 0x5A5A, 2)
    return sd


OUTLINE = [
    ("inside-accept",      {}),
    ("outside-start",      dict(e700=0x3C23D70A)),
    ("outside-both-flags", dict(e700=0x3C23D70A, e70a=0x0001, e70c=0x0001)),
    ("outside-e70c-only",  dict(e700=0x3C23D70A, e70c=0x0001)),
    ("outside-e70a-only",  dict(e700=0x3C23D70A, e70a=0x0001)),
    ("outside-short-run",  dict(e700=0x3C23D70A, e6d4=0x0002)),
    ("outside-turn-trips", dict(e700=0x3C23D70A, e714=PIF, ee42=0x3DCCCCCD)),
    ("outside-e70c-window", dict(e700=0x3C23D70A, e70c=0x0001, ee7a=PIF)),
    ("near-top-of-window", dict(e700=0x40490FDC)),
    ("above-window",       dict(e700=0x40C90FD0)),
    ("run-of-one",         dict(e6d4=0x0001)),
    ("run-of-two",         dict(e6d4=0x0002)),
    ("run-of-three",       dict(e6d4=0x0003)),
    ("run-of-five",        dict(e6d4=0x0005)),
    ("first-point-far",    dict(e6d4=0x0001, e6ba=0x46EA6000)),
    ("angle-window-trips", dict(e714=PIF, ee42=0x3DCCCCCD)),
    ("length-ratio-trips", dict(e706=0x42C80000)),
    ("length-ratio-other", dict(e706=0x3DCCCCCD)),
    ("length-gap-trips",   dict(e706=0x40A00000, ee22=0x3DCCCCCD)),
    ("no-last-length",     dict(e706=0x00000000)),
    ("curvature-high",     dict(e736=0x40000000)),
    ("curvature-at-bound", dict(e736=0x3FC00000)),
    ("straight-back",      dict(e718=0x00000000, e724=0x00000000)),
    ("curl-decided",       dict(s77a8=0x0001)),
    ("curl-decided-other", dict(s77a8=0x0001, e6b6=0x42480000,
                                e6c2=0x41200000)),
    ("curl-held-one",      dict(ee78=0x0001)),
    ("curl-held-zero",     dict(ee78=0x0000)),
    ("history-shift",      dict(e6d4=0x0004, e6ce=0x0003, e6d0=0x0004)),
    ("closing-angle",      dict(e6aa=0x3F800000, e6b2=0x40000000)),
    ("closing-angle-big",  dict(e6aa=TWOPIF, e6b2=0x40000000)),
    ("closing-trips",      dict(e6aa=0x00000000, e6b2=PIF, ee1e=0x3DCCCCCD)),
    ("sharp-turn",         dict(e6ea=0x40A00000, e6ee=0x41A00000)),
    ("sharp-turn-e70c",    dict(e70c=0x0001, e6ea=0x40A00000,
                                e6ee=0x41A00000)),
    ("sharp-turn-run-one", dict(e6d4=0x0001, e6ea=0x40A00000,
                                e6ee=0x41A00000)),
    ("sharp-turn-run-two", dict(e6d4=0x0002, e6ea=0x40A00000,
                                e6ee=0x41A00000)),
    ("sharp-plan-long",    dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                ee16=0x3DCCCCCD)),
    ("sharp-e728-big",     dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e728=0x42C80000)),
    ("angle-scale-large",  dict(e7da=0x3D8EFA03)),
    ("angle-scale-small",  dict(e7da=0x3B8EFA03)),
    ("turn-zero",          dict(e700=0x00000000)),
    ("turn-two-pi",        dict(e700=TWOPIF)),
    ("points-turning",     dict(e6c2=0x00000000, e6c6=0x41200000,
                                e6ca=0x41A00000, e6de=0x41200000,
                                e6ee=0x00000000)),
    ("counters-high",      dict(e6d2=0x0064, e6d8=0x00C8, e6ce=0x0032)),
    ("counters-equal",     dict(e6d2=0x0008, e6d8=0x0008)),
    ("e6a2-already-set",   dict(e6a2=0x0001)),
    ("e70e-counting",      dict(e70c=0x0001, e70e=0x0005)),
    # H'04E6E6 near pi is what puts the turn inside the narrow window and
    # lets the routine reach its ACCEPT path at all -- without it every
    # case stops at the "too sharp" arm.
    ("accept",             dict(e6e6=PIF)),
    ("accept-run-one",     dict(e6e6=PIF, e6d4=0x0001)),
    ("accept-run-two",     dict(e6e6=PIF, e6d4=0x0002)),
    ("accept-run-three",   dict(e6e6=PIF, e6d4=0x0003)),
    ("accept-run-five",    dict(e6e6=PIF, e6d4=0x0005)),
    ("accept-first-far",   dict(e6e6=PIF, e6d4=0x0001, e6ba=0x46EA6000)),
    ("accept-angle-trips", dict(e6e6=PIF, e714=PIF, ee42=0x3DCCCCCD)),
    ("accept-ratio-trips", dict(e6e6=PIF, e706=0x42C80000)),
    ("accept-ratio-other", dict(e6e6=PIF, e706=0x3DCCCCCD)),
    ("accept-gap-trips",   dict(e6e6=PIF, e706=0x40A00000, ee22=0x3DCCCCCD)),
    ("accept-no-length",   dict(e6e6=PIF, e706=0x00000000)),
    ("accept-curvature",   dict(e6e6=PIF, e736=0x40000000)),
    ("accept-short-step",  dict(e6e6=PIF, e6da=0x40000000)),
    ("accept-long-step",   dict(e6e6=PIF, e6da=0x42C80000)),
    ("accept-e718-turned", dict(e6e6=PIF, e718=PIF)),
    ("accept-curl-decide", dict(e6e6=PIF, s77a8=0x0001)),
    ("accept-curl-other",  dict(e6e6=PIF, s77a8=0x0001, e6b6=0x42480000,
                                e6c2=0x41200000)),
    ("accept-curl-one",    dict(e6e6=PIF, ee78=0x0001)),
    ("accept-curl-turn",   dict(e6e6=PIF, ee78=0x0001, e6c2=0x41200000,
                                e6c6=0x40A00000)),
    ("accept-closing",     dict(e6e6=PIF, e6aa=0x3F800000, e6b2=0x40000000)),
    ("accept-closing-big", dict(e6e6=PIF, e6aa=TWOPIF)),
    ("accept-closing-trip", dict(e6e6=PIF, e6aa=0x00000000, e6b2=PIF,
                                 ee1e=0x3DCCCCCD)),
    ("accept-e70c",        dict(e6e6=PIF, e70c=0x0001)),
    ("accept-e70c-count",  dict(e6e6=PIF, e70c=0x0001, e70e=0x0005)),
    ("accept-index",       dict(e6e6=PIF, e6f2=0x0002, e6f4=0x0003)),
    ("accept-history",     dict(e6e6=PIF, e6ce=0x0003, e6d0=0x0004,
                                e6b6=0x40000000, e6c2=0x40400000,
                                e710=0x3F800000, e6aa=0x3F000000)),
    ("accept-turning",     dict(e6e6=PIF, e6c2=0x00000000, e6c6=0x41200000,
                                e6ca=0x41A00000, e6de=0x41200000)),
    ("accept-ee76",        dict(e6e6=PIF, ee76=0x0001)),
    ("accept-near-window", dict(e6e6=0x40390FDC)),
    ("accept-far-window",  dict(e6e6=0x40590FDC)),
    # A round angle unit makes the two windows exact, so the boundary
    # cases can sit ON them: 0.0625 * 45 = 2.8125 and 0.0625 * 20 = 1.25.
    ("edge-window-low",    dict(e7da=0x3D800000, e700=0x40340000)),
    ("edge-window-just-under", dict(e7da=0x3D800000, e700=0x40333333)),
    ("edge-window-high",   dict(e7da=0x3D800000, e700=0x40A0A3D7)),
    ("edge-window-in",     dict(e7da=0x3D800000, e700=0x40490FDC)),
    ("edge-sharp-on",      dict(e7da=0x3D800000, e6e6=0x3FEC9E5C)),
    ("edge-sharp-just-in", dict(e7da=0x3D800000, e6e6=0x3FF00000)),
    ("edge-run-three-out", dict(e700=0x3C23D70A, e6d4=0x0003)),
    ("edge-run-four-out",  dict(e700=0x3C23D70A, e6d4=0x0004)),
    ("edge-run-three",     dict(e6e6=PIF, e6d4=0x0003)),
    ("edge-run-two",       dict(e6e6=PIF, e6d4=0x0002)),
    ("edge-far-exact",     dict(e6e6=PIF, e6d4=0x0001, e6ba=0x45DAC000)),
    ("edge-far-just-under", dict(e6e6=PIF, e6d4=0x0001, e6ba=0x45DABFFF)),
    ("edge-len-four",      dict(e6e6=PIF, e6be=0x41A00000, e6da=0x41E00000)),
    ("edge-len-just-under", dict(e6e6=PIF, e6be=0x41A00000, e6da=0x41DFFFFF)),
    ("edge-curv-exact",    dict(e6e6=PIF, e736=0x3FC00000)),
    ("edge-curv-one",      dict(e6e6=PIF, e736=0x3F800000)),
    ("edge-curv-between",  dict(e6e6=PIF, e736=0x3FA00000)),
    ("edge-closing-2pi",   dict(e6e6=PIF, e6aa=TWOPIF, e6b2=0x40000000)),
    ("edge-closing-over",  dict(e6e6=PIF, e6aa=0x40D90FDA, e6b2=0x40000000)),
    ("edge-ee42-tight",    dict(e6e6=PIF, e714=0x3F800000, ee42=0x3F000000)),
    ("edge-ee42-loose",    dict(e6e6=PIF, e714=0x3F800000, ee42=0x40490FDC)),
    ("edge-ee26-one",      dict(e6e6=PIF, ee26=0x3F800000)),
    ("edge-ee22-zero",     dict(e6e6=PIF, ee22=0x00000000)),
    ("edge-ee16-tiny",     dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                ee16=0x00000000)),
    ("edge-e728-three",    dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e728=0x40400000)),
    ("edge-sharp-e70c-two", dict(e70c=0x0001, e6d4=0x0002,
                                 e6ea=0x40A00000, e6ee=0x41A00000)),
    ("edge-sharp-e70c-three", dict(e70c=0x0001, e6d4=0x0003,
                                   e6ea=0x40A00000, e6ee=0x41A00000)),
    ("edge-sharp-else-one", dict(e6d4=0x0001, e6ea=0x40A00000,
                                 e6ee=0x41A00000)),
    ("edge-fold-negative", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6e6=0xC0490FDC, e6ae=0x40490FDC)),
    ("edge-fold-positive", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6e6=0x40C90FDC, e6ae=0x3F800000)),
    ("edge-fold-equal",    dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6e6=0x40490FDC, e6ae=0x40490FDC)),
    ("edge-fold-swap",     dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6e6=0x3F800000, e6ae=0x40C90FDC)),
    ("edge-ninety",        dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e7da=0x3D800000)),
    ("edge-ee76-restart",  dict(ee76=0x0001, e6e6=PIF)),
    ("edge-ee7a-held",     dict(e700=0x3C23D70A, e70c=0x0001,
                                ee7a=0x40490FDC, e6e6=0x00000000)),
    ("edge-e70a-set-out",  dict(e700=0x3C23D70A, e70a=0x0001,
                                e70c=0x0000)),
    ("edge-curl-flip",     dict(e6e6=PIF, s77a8=0x0001, ee78=0x0001,
                                e6b6=0x00000000, e6c2=0x41200000,
                                e6ba=0x41200000, e6c6=0x00000000)),
    ("edge-index-two",     dict(e6e6=PIF, e6f2=0x0002, e6f4=0x0001)),
    ("edge-index-zero",    dict(e6e6=PIF, e6f2=0x0000, e6f4=0x0000)),
    ("edge-answer-neg",    dict(e6e6=PIF, e736=0x3F000000, e6d2=0x0001)),
    # ---- now that curve_check is C, the two things it decides can be
    # driven from a case: the answer word it leaves, and H'04E736.
    ("curve-bound-between", dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                                 e6ba=0x41200000, e6c6=0x40A00000,
                                 e6be=0x41A00000, e6ca=0x00000000,
                                 e6da=0x00000000, e6de=0x00000000,
                                 ee4e=0x3C23D70A, ee4a=0x42C80000,
                                 e732=0x3F800000)),
    ("curve-bound-arc2",  dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                               e6ba=0x41200000, e6c6=0x41200000,
                               e6be=0x41A00000, e6ca=0x00000000,
                               e6da=0x00000000, e6de=0x00000000,
                               ee4e=0x3C23D70A, ee4a=0x42C80000,
                               e732=0x3F800000)),
    ("curve-bound-arc3",  dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                               e6ba=0x40A00000, e6c6=0x40A00000,
                               e6be=0x41200000, e6ca=0x00000000,
                               e6da=0x00000000, e6de=0x00000000,
                               ee4e=0x3C23D70A, ee4a=0x42C80000,
                               e732=0x3F800000)),
    ("curve-says-break",  dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                               e732=0x3F800000, ee4e=0x40800000,
                               ee4a=0x40800000)),
    ("curve-says-carry",  dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                               e732=0x3F800000, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
    ("curve-fwd-break",   dict(e6e6=PIF, e6a2=0x0000, e6d4=0x0004,
                               e72e=0x3F800000, ee4e=0x40800000,
                               ee5a=0x00000000, e700=0x3F800000,
                               ee5e=0x3DCCCCCD)),
    ("curve-history-low", dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                               e732=0x3DCCCCCD, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
    ("curve-history-high", dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0004,
                                e732=0x42C80000, ee4e=0x3C23D70A,
                                ee4a=0x42C80000)),
    ("curve-run-short",   dict(e6e6=PIF, e6d4=0x0001)),

    # ---- the folded block, which needs |f34| >= H'04E7DA * 90 -----------
    # The earlier sharp cases turned the NEXT step, which put the two
    # measured angles about 2.2 apart and returned at the ninety-degree
    # gate before the fold ever ran. Keeping the next step COLLINEAR makes
    # both angles zero, the difference pi, and the gate open.
    ("fold-reached",      dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x40490FDC, e6ae=0x3F000000)),
    ("fold-swap",         dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x3F000000, e6ae=0x40490FDC)),
    ("fold-both-above-pi", dict(e6ea=0x42200000, e6ee=0x00000000,
                                e6e6=0x40A00000, e6ae=0x40C00000)),
    ("fold-minus-pi",     dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x00000000, e6ae=0x3F000000)),
    ("fold-minus-pi-b",   dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x3F000000, e6ae=0x00000000)),
    ("fold-equal",        dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x40490FDC, e6ae=0x40490FDC)),
    ("fold-pi-odd",       dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x40490FDC, e6ae=0x3F000000,
                               e7ca=0x00001234)),
    ("fold-retry-breaks", dict(e6ea=0x42200000, e6ee=0x00000000,
                               e6e6=0x40490FDC, e6ae=0x3F000000,
                               e714=PIF, ee42=0x3DCCCCCD)),
    ("fold-retry-accepts", dict(e6ea=0x42200000, e6ee=0x00000000,
                                e6e6=0x40490FDC, e6ae=0x3F000000,
                                e714=0x00000000, ee42=0x40490FDC)),
    ("fold-e70c-arm",     dict(e6ea=0x42200000, e6ee=0x00000000,
                               e70c=0x0001, e6e6=0x40490FDC,
                               e6ae=0x3F000000)),
    ("fold-ninety-small", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e7da=0x3B8EFA03, e6e6=0x40490FDC,
                               e6ae=0x3F000000)),
    ("fold-ninety-exact", dict(e6ea=0x42200000, e6ee=0x00000000,
                               e7da=0x3D1A0EA1, e6e6=0x40490FDC,
                               e6ae=0x3F000000)),
    # the first arm of too_sharp, which reads the PLAN table
    ("sharp-if-plan-exact", dict(e6ea=0x42200000, e6ee=0x00000000,
                                 e70c=0x0001, ee16=0x41200000)),
    ("sharp-if-plan-under", dict(e6ea=0x42200000, e6ee=0x00000000,
                                 e70c=0x0001, ee16=0x41300000)),
    ("sharp-if-run-gate", dict(e6ea=0x42200000, e6ee=0x00000000,
                               e70c=0x0001, e6d4=0x0002)),
    ("sharp-else-run-gate", dict(e6ea=0x42200000, e6ee=0x00000000,
                                 e70c=0x0000, e6d4=0x0002)),
    ("sharp-else-e6e2",   dict(e6ea=0x42200000, e6ee=0x00000000,
                               e70c=0x0000, e6e2=0x3DCCCCCD,
                               ee16=0x3F800000)),
    # the sharpness gate exactly on its bound: t = ||E720| - pi| == f50
    ("sharp-gate-exact",  dict(e7da=0x3D800000, e6e6=0x3FA00000)),
    ("sharp-gate-under",  dict(e7da=0x3D800000, e6e6=0x3F99999A)),
    # the closing angle with a negative difference, and on its bound
    ("closing-negative",  dict(e6e6=PIF, e6aa=0x40490FDC,
                               e6b2=0x3F000000, ee1e=0x3DCCCCCD)),
    ("closing-2pi-exact", dict(e6e6=PIF, e6aa=0x40C90FDA)),
    # the straightness tolerance, and the curvature bound
    ("straight-mid",      dict(e6e6=PIF, e718=0x3C23D70A)),
    ("straight-just-over", dict(e6e6=PIF, e718=0x3B03126F)),

    # ---- aimed at the mutants the first two passes could not tell apart
    # H'04E7D2 is seeded as H'40C90FDA, so a case that wants "exactly 2*pi"
    # has to use that pattern and not the nearest float to 6.28318531.
    ("edge-closing-2pi-exact", dict(e6e6=PIF, e6aa=0x40C90FDA,
                                    e6b2=0x40000000)),
    ("edge-closing-just-under", dict(e6e6=PIF, e6aa=0x40C90FD9,
                                     e6b2=0x40000000)),
    ("edge-closing-negative", dict(e6e6=PIF, e6aa=0x40490FDC,
                                   e6b2=0x3F800000, ee1e=0x3DCCCCCD)),
    # a step that is not horizontal, so H'04E724 is not zero and carrying
    # it forward is visible
    ("accept-vertical",   dict(e6e6=0x3FC90FD8, e6be=0x41A00000,
                               e6ca=0x00000000, e6da=0x41A00000,
                               e6de=0x41200000)),
    ("accept-diagonal",   dict(e6e6=0x3F490FDB, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x41200000)),
    ("accept-e718-live",  dict(e6e6=0x3FC90FD8, e6be=0x41A00000,
                               e6ca=0x00000000, e6da=0x41A00000,
                               e6de=0x41200000, e718=0x3F800000)),
    # the run counter exactly on each gate
    ("check-run-exactly-three", dict(e6e6=PIF, e6d4=0x0003, e714=PIF,
                                     ee42=0x3DCCCCCD)),
    ("outside-run-exactly-three", dict(e700=0x3C23D70A, e6d4=0x0003,
                                       e714=PIF, ee42=0x3DCCCCCD)),
    ("outside-run-four",  dict(e700=0x3C23D70A, e6d4=0x0004, e714=PIF,
                               ee42=0x3DCCCCCD)),
    # the held angle, on the arm that remembers it
    ("held-angle-live",   dict(e700=0x3C23D70A, e70c=0x0000,
                               e6e6=0x40490FDC)),
    ("held-angle-zero",   dict(e700=0x3C23D70A, e70c=0x0000,
                               e6e6=0x00000000)),
    # the too-sharp arm with E70A already up
    ("sharp-e70a-set",    dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e70a=0x0001)),
    ("sharp-e70a-e70c",   dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e70a=0x0001, e70c=0x0001)),
    # the two run gates inside the too-sharp arms
    ("sharp-else-run-two", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6d4=0x0002, e70c=0x0000)),
    ("sharp-else-run-one", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6d4=0x0001, e70c=0x0000)),
    ("sharp-if-run-three", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6d4=0x0003, e70c=0x0001)),
    ("sharp-if-run-two",  dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e6d4=0x0002, e70c=0x0001)),
    # the plan-length gate, exactly on its bound
    ("sharp-plan-exact",  dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               ee16=0x41200000)),
    ("sharp-plan-under",  dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               ee16=0x41300000)),
    # the second arm reads H'04E6E2, not the plan table
    ("sharp-e6e2-differs", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6e2=0x3DCCCCCD, ee16=0x3F800000)),
    ("sharp-e6e2-large",  dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e6e2=0x42C80000, ee16=0x41A00000)),
    # the folded pair, with the two history angles genuinely different
    ("fold-angles-differ", dict(e6ea=0x40A00000, e6ee=0x41A00000,
                                e6e6=0x40490FDC, e6ae=0x3F000000)),
    ("fold-angles-swap",  dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e6e6=0x3F000000, e6ae=0x40490FDC)),
    ("fold-above-pi",     dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e6e6=0x40A00000, e6ae=0x40C00000)),
    ("fold-at-minus-pi",  dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e6e6=0x00000000, e6ae=0x40490FDC)),
    ("fold-pi-tiny",      dict(e6ea=0x40A00000, e6ee=0x41A00000,
                               e6e6=0x40490FDC, e6ae=0x3F000000,
                               e7ca=0x00001234)),
    # the short-step tolerance, between three and four
    ("step-len-three-half", dict(e6e6=PIF, e6be=0x00000000,
                                 e6ca=0x00000000, e6da=0x40600000,
                                 e6de=0x00000000)),
    ("step-len-four",     dict(e6e6=PIF, e6be=0x00000000, e6ca=0x00000000,
                               e6da=0x40800000, e6de=0x00000000)),
    # the straightness tolerance, between a thousandth and a hundredth
    ("straight-between",  dict(e6e6=PIF, e718=0x3BA3D70A)),
    ("straight-tiny",     dict(e6e6=PIF, e718=0x3A03126F)),
    # ---- from the random-seed search: named for the control each caught,
    # with the seed as the search drew it
    # catches: the folded pair's retry does not clear E70A
    ("fz-the-folded-pair-s-retry-does-not-clear-e", dict(e6a2=1, e6d4=4, e6e6=0x40490FDB, e710=0x3FC90FDB, e720=0x40490FDA, e7da=0)),
    # catches: the fold's first test is >=
    ("fz-the-fold-s-first-test-is", dict(e6e2=0x40800000, e6e6=0x40C90FDB, e6f4=0, e70c=0)),



    # ---- targeted at the controls the searches could not decide --------
    # The sharpness gate exactly on its bound: t = ||E720| - pi| == E7DA*20.
    # With a horizontal step E724 is exactly zero, so E720 is E6E6 itself,
    # and E6E6 = pi - 1.25 (pi the seeded H'40490FDC) makes t the 1.25 that
    # 0.0625 * 20 is.
    ("sharp-gate-on-bound", dict(e7da=0x3D800000, e6e6=0x3FF21FB8)),
    # curvature between 1.0 and 1.5 with curve_check NOT flagging: the
    # backward arm, heading 0, the point 1.25 off the line, a run of two so
    # the curl block is skipped, the last length 10 so the ratio passes, and
    # the band opened to 0.5..2.0
    ("curv-between-bounds", dict(e6e6=PIF, e6a2=0x0001, e6d4=0x0002, e6ba=0, e6c6=0,
                                 e6be=0x41200000, e6ca=0, e6da=0x41A00000,
                                 e6de=0x3FA00000, e706=0x41200000,
                                 ee4e=0x40000000, ee4a=0x3F000000)),
    # the straightness tolerance: E724 - E718 lands 0.005 off pi, between
    # the thousandth the original tests and the hundredth the control does
    ("straight-hundredth",  dict(e6e6=PIF, e718=0xC048BDF0)),
    # the curl fold with f28 - f40 BELOW -pi: the run turns 3.5 rad and the
    # next step stays collinear with it, so pi and 2*pi fold to different
    # signs
    ("curl-fold-far",       dict(e6e6=0x3EB78120, e6be=0x41A00000, e6ca=0,
                                 e6da=0x412A2ABC, e6de=0xC0608053,
                                 e6ea=0x3FA2ABBF, e6ee=0xC0E08053,
                                 e706=0x41200000, ee42=0x40800000)),
    # a vertical step accepted, so H'04E724 (pi/2) is carried into H'04E718:
    # the accept needs E6E6 = E724 + pi, which no earlier case had
    ("carry-forward-live",  dict(e6e6=0x4096CBE4, e6be=0x41A00000, e6ca=0,
                                 e6da=0x41A00000, e6de=0x41200000,
                                 e6ea=0x41A00000, e6ee=0x41A00000,
                                 e706=0x41200000, ee42=0x40000000, e6d4=0x0002)),
    # the closing angle's bound: the history shift puts H'04E6AE into
    # H'04E6AA before the test, so the exact 2*pi goes in E6AE
    ("closing-2pi-shifted", dict(e6e6=PIF, e6ae=0x40C90FDA)),
    # the too-sharp offset between 3 and 4 -- H'04E728 is what
    # offset_from_step computes, so it is the point that is placed
    ("sharp-e728-between",  dict(e6ea=0x40A00000, e6ee=0x40600000)),
    # the two run gates inside the too-sharp arms, with the fold reachable
    # and deciding differently from a return
    ("sharp-if-run-two-fold", dict(e70c=0x0001, e6d4=0x0002, e6ea=0x40A00000,
                                   e6ee=0x3F800000, e6e6=0x40000000)),
    ("sharp-else-run-two-fold", dict(e6d4=0x0002, e6ea=0x40A00000, e6ee=0x3F800000,
                                     e6e6=0x40000000, e7da=0)),
    # the ninety-degree test exactly on zero: the next step straight back,
    # so the two angles differ by exactly the seeded pi
    ("ninety-exact-zero",   dict(e6d4=0x0002, e6ea=0x40A00000, e6ee=0,
                                 e6e6=0x40000000, e7da=0)),
    # the fold's second test, with the other angle between the two answers
    ("fold-above-pi-live",  dict(e6d4=0x0002, e6ea=0x40A00000, e6ee=0,
                                 e6e6=0x40D00000, e6ae=0x40800000, e7da=0)),
    # a pi whose high word is zero, and two denormal angles either side of
    # it, which is the only state the minus-pi guard can be seen in
    ("fold-tiny-pi",        dict(e7ca=0x00001234, e6da=0x41200000, e6de=0,
                                 e6e6=0x00000800, e6ae=0x00001000, e6d4=0x0002,
                                 e6ea=0x40A00000, e6ee=0, e7da=0)),
]

for nm, kw in OUTLINE:
    cases.append({
        "name": "outline_step/" + nm,
        "seed": outline_seed(**kw),
        "original": {"addr": "H'2225FE",
                     "regs": {"er6": "H'" + ("%08X" % OUT_W)}},
        "rebuilt": {"symbol": "_outline_step",
                    "regs": {"er0": "H'" + ("%08X" % OUT_W)}},
        "steps": 20000000})


# ---- satin_step (H'225F4A) --------------------------------------------
# frame_hub's third arm, taken when H'04E69E is set. It measures the step's
# LENGTH against the last one's rather than its angle, and leaves a reason
# code in H'04E6F6. Two length tables matter and they are different:
# H'059EB6 is the plan's own length, H'059EAE the one the rewind uses.
SAT_EXTRA = dict(
    edfa=0x3DCCCCCD, s77a6=0x0000, e74a=0x00000000, e74e=0x00000000,
    ee7e=0x0000, ee2e=0x3F000000, ee2a=0x41200000, ee32=0x3F800000,
    e6fc=0x00000000, e71c=0x00000000, ee02=0x3F800000, ee0e=0x3DCCCCCD,
    ee1a=0x40400000, e6d6=0x0000, s297a=0x00000000, s9eae=0x41200000,
    s9eb6=0x41200000, prevx=0x41200000, prevy=0x40A00000,
    be02=0x0001, be04=0x0001, curx=0x42480000, cury=0x42700000)

SAT_MAP = (
    ("edfa", 0x05EDFA, 4), ("s77a6", 0x0577A6, 2),
    ("e74a", 0x04E74A, 4), ("e74e", 0x04E74E, 4),
    ("ee7e", 0x05EE7E, 2), ("ee2e", 0x05EE2E, 4),
    ("ee2a", 0x05EE2A, 4), ("ee32", 0x05EE32, 4),
    ("e6fc", 0x04E6FC, 4), ("e71c", 0x04E71C, 4),
    ("ee02", 0x05EE02, 4), ("ee0e", 0x05EE0E, 4),
    ("ee1a", 0x05EE1A, 4), ("e6d6", 0x04E6D6, 2))


def satin_seed(**kw):
    v = dict(SAT_EXTRA)
    over = {}
    for k in list(kw):
        if k in SAT_EXTRA:
            v[k] = kw.pop(k)
        else:
            over[k] = kw[k]
    # The satin arm compares the step's length against H'04E6E2, so the
    # outline block's default of 1.0 against a plan length of 10 gives a
    # ratio of a tenth and breaks the run before anything interesting.
    over.setdefault("e6e2", 0x41200000)
    sd = outline_seed(**over)

    def put(a, n, size):
        for k in range(size):
            sd["H'" + ("%06X" % (a + k))] = "H'" + (
                "%02X" % ((n >> (8 * (size - 1 - k))) & 0xFF))

    # The clears come FIRST: H'0577A0's sixteen bytes cover H'0577A6 and
    # H'0577A8, the two curl flags, and doing it the other way round left
    # both at zero -- so the curl-seed block was reached by no case at all.
    # Same trap as the cursor under H'05BDF6.
    for k in range(16):
        sd["H'" + ("%06X" % (0x0577A0 + k))] = "H'00"
        sd["H'" + ("%06X" % (0x058748 + k))] = "H'00"
    for name, addr, size in SAT_MAP:
        put(addr, v[name], size)
    ix = (1 << 3) + (1 << 2)
    put(0x05297A + ix, v["s297a"], 4)
    put(0x059EAE + ix, v["s9eae"], 4)
    put(0x059EB6 + ix, v["s9eb6"], 4)
    put(0x059EAE + ((0 << 3) + (1 << 2)), v["s9eae"], 4)
    # the previous block's coordinates, which H'220B20 is handed
    put(0x04EAFA + ((0 << 3) + (1 << 2)), v["prevx"], 4)
    put(0x050A3A + ((0 << 3) + (1 << 2)), v["prevy"], 4)
    # a DIFFERENT pair at the current index, so an off-by-one in prev_ix
    # reads something it should not
    put(0x04EAFA + ((1 << 3) + (1 << 2)), v["curx"], 4)
    put(0x050A3A + ((1 << 3) + (1 << 2)), v["cury"], 4)
    put(0x04EAFA + ((1 << 3) + (2 << 2)), v["curx"], 4)
    put(0x050A3A + ((0 << 3) + (2 << 2)), v["cury"], 4)
    put(0x059EAE + ((1 << 3) + (2 << 2)), v["s9eae"], 4)
    put(0x059EB6 + ((1 << 3) + (2 << 2)), v["s9eb6"], 4)
    put(0x05297A + ((1 << 3) + (2 << 2)), v["s297a"], 4)
    # the cursor LAST, for the reason given in outline_seed
    put(0x05BE02, v["be02"], 2)
    put(0x05BE04, v["be04"], 2)
    return sd


NEARPI = 0x404C430E        # pi + 0.05
NEARPI_LO = 0x4045DCA7     # pi - 0.05
JUSTPI = 0x404961C6        # pi + 0.005, inside the hundredth

SATIN = [
    ("accept",            dict(e700=NEARPI)),
    ("accept-below-pi",   dict(e700=NEARPI_LO)),
    ("accept-inside-hundredth", dict(e700=JUSTPI)),
    ("accept-at-edge",    dict(e700=0x404ED26A)),
    ("accept-run-one",    dict(e700=NEARPI, e6d4=0x0001)),
    ("accept-run-two",    dict(e700=NEARPI, e6d4=0x0002)),
    ("accept-run-three",  dict(e700=NEARPI, e6d4=0x0003)),
    ("accept-run-five",   dict(e700=NEARPI, e6d4=0x0005)),
    ("accept-closing",    dict(e700=NEARPI, e6d4=0x0004, e6aa=0x3F800000,
                               e6b2=0x40000000)),
    ("accept-closing-big", dict(e700=NEARPI, e6aa=TWOPIF)),
    ("accept-closing-trip", dict(e700=NEARPI, e6b2=PIF, ee02=0x3DCCCCCD)),
    ("accept-index-two",  dict(e700=NEARPI, e6f2=0x0002, e6f4=0x0002)),
    ("accept-history",    dict(e700=NEARPI, e6ce=0x0003, e6d0=0x0004,
                               e6b6=0x40000000, e6c2=0x40400000,
                               e710=0x3F800000, e6aa=0x3F000000)),
    ("accept-e71c",       dict(e700=NEARPI, e71c=PIF)),
    ("accept-counters",   dict(e700=NEARPI, e6d2=0x0064, e6d8=0x00C8)),
    ("turn-off-pi",       dict(e700=0x3F800000)),
    ("turn-just-off",     dict(e700=0x40390FDC)),
    ("turn-zero",         dict(e700=0x00000000)),
    ("turn-two-pi",       dict(e700=TWOPIF)),
    ("curl-decide",       dict(e700=NEARPI, s77a6=0x0001)),
    ("curl-decide-other", dict(e700=NEARPI, s77a6=0x0001, e74e=PIF)),
    ("curl-held-one",     dict(e700=NEARPI, ee7e=0x0001)),
    ("curl-held-one-neg", dict(e700=NEARPI, ee7e=0x0001, e74a=PIF)),
    ("curl-held-zero-pos", dict(e700=NEARPI, ee7e=0x0000, e74a=PIF)),
    ("hundredth-trips",   dict(e700=0x40490FDD, edfa=0x3F800000)),
    ("length-ratio-up",   dict(e700=NEARPI, s9eb6=0x42C80000)),
    ("length-ratio-down", dict(e700=NEARPI, s9eb6=0x3DCCCCCD)),
    ("length-ratio-trip", dict(e700=NEARPI, s9eb6=0x42C80000, ee2e=0x3F800000)),
    ("length-diff-trip",  dict(e700=NEARPI, s9eb6=0x42C80000, ee2a=0x3DCCCCCD)),
    ("angle-window-trip", dict(e700=NEARPI, e6e6=PIF, ee32=0x3DCCCCCD)),
    ("angle-window-wide", dict(e700=NEARPI, e6e6=PIF, ee32=0x40490FDC)),
    ("run-of-one",        dict(e700=NEARPI, e6d4=0x0001)),
    ("run-of-two",        dict(e700=NEARPI, e6d4=0x0002)),
    ("run-of-three",      dict(e700=NEARPI, e6d4=0x0003)),
    ("closing-big",       dict(e700=NEARPI, e6aa=TWOPIF)),
    ("closing-trips",     dict(e700=NEARPI, e6b2=PIF, ee02=0x3DCCCCCD)),
    ("index-two",         dict(e700=NEARPI, e6f2=0x0002, e6f4=0x0002)),
    # the wide arm
    ("wide",              dict(e700=0x3F800000)),
    ("wide-len-far",      dict(e700=0x3F800000, s9eae=0x42C80000)),
    ("wide-len-close",    dict(e700=0x3F800000, s9eae=0x41300000)),
    ("wide-ratio-small",  dict(e700=0x3F800000, s9eae=0x42C80000,
                               e6e2=0x3DCCCCCD)),
    ("wide-closing",      dict(e700=0x3F800000, e6ae=0x3F800000)),
    ("wide-closing-big",  dict(e700=0x3F800000, e6ae=TWOPIF)),
    ("wide-closing-trip", dict(e700=0x3F800000, e6ae=0x00000000,
                               ee02=0x3DCCCCCD)),
    ("wide-turn-in",      dict(e700=0x3F800000, ee0e=0x3DCCCCCD)),
    ("wide-turn-out",     dict(e700=0x3C23D70A, ee0e=0x3F800000)),
    ("wide-plan-short",   dict(e700=0x3F800000, s9eb6=0x3DCCCCCD,
                               ee16=0x42C80000, ee1a=0x42C80000)),
    ("wide-plan-long",    dict(e700=0x3F800000, ee16=0x3DCCCCCD)),
    ("wide-e728-big",     dict(e700=0x3F800000, e728=0x42C80000,
                               ee1a=0x3DCCCCCD)),
    ("wide-counters",     dict(e700=0x3F800000, e6d8=0x0020, e6d6=0x0005)),
    ("wide-block-two",    dict(e700=0x3F800000, e6f4=0x0002)),
    # the reason-2 fallback
    # Targeted at the gates the first pass could not tell apart: the angle
    # window needs H'04E6E6 and H'04E6FC to differ, the curl seed needs
    # H'04E74A and H'04E74E to differ, and the H'220B20 arguments only
    # matter when the previous block's coordinates are not zero.
    ("angle-window-live", dict(e700=NEARPI, e6e6=0x40490FDC, e6fc=0x3F800000)),
    ("angle-window-edge", dict(e700=NEARPI, e6e6=0x40490FDC, e6fc=0x3F800000,
                               ee32=0x3FDB0F8D)),
    ("angle-window-neg",  dict(e700=NEARPI, e6e6=0x3F800000, e6fc=0x40490FDC)),
    ("angle-window-far",  dict(e700=NEARPI, e6e6=0x40C90FDA, e6fc=0x00000000,
                               ee32=0x3DCCCCCD)),
    ("curl-seed-live",    dict(e700=NEARPI, s77a6=0x0001, e74a=0x3F800000,
                               e74e=0x40490FDC)),
    ("curl-seed-neg",     dict(e700=NEARPI, s77a6=0x0001, e74a=0x40490FDC,
                               e74e=0x3F800000)),
    ("curl-seed-2pi",     dict(e700=NEARPI, s77a6=0x0001, e74a=0x40C90FDA,
                               e74e=0x00000000)),
    ("curl-run-live",     dict(e700=NEARPI, e74a=0x40490FDC,
                               s297a=0x3F800000)),
    ("curl-run-neg",      dict(e700=NEARPI, e74a=0x3F800000,
                               s297a=0x40490FDC)),
    ("curl-run-one-live", dict(e700=NEARPI, ee7e=0x0001, e74a=0x40490FDC,
                               s297a=0x3F800000)),
    ("hundredth-edge",    dict(e700=0x404961C6, edfa=0x3F800000)),
    ("hundredth-just-over", dict(e700=0x4049A0C0, edfa=0x3F800000)),
    ("ratio-edge",        dict(e700=NEARPI, s9eb6=0x41A00000,
                               e6e2=0x41200000, ee2e=0x3F400000)),
    ("ratio-under",       dict(e700=NEARPI, s9eb6=0x41A00000,
                               e6e2=0x41200000, ee2e=0x3F800000)),
    ("ratio-other-way",   dict(e700=NEARPI, s9eb6=0x41200000,
                               e6e2=0x41A00000, ee2e=0x3F400000)),
    ("ratio-rewind-differs", dict(e700=NEARPI, s9eae=0x42C80000)),
    ("diff-edge",         dict(e700=NEARPI, s9eb6=0x41A00000,
                               e6e2=0x41200000, ee2a=0x40A00000)),
    ("diff-negative",     dict(e700=NEARPI, s9eb6=0x41200000,
                               e6e2=0x41A00000, ee2a=0x3DCCCCCD)),
    ("prev-index-live",   dict(e700=0x3F800000, e6f4=0x0002, e6f2=0x0001)),
    ("prev-index-block3", dict(e700=0x3F800000, e6f4=0x0003, e6f2=0x0002)),
    ("wide-rewind-two",   dict(e700=0x3F800000, s9eae=0x42C80000,
                               e6e2=0x41200000)),
    ("wide-rewind-one",   dict(e700=0x3F800000, s9eae=0x41200000,
                               e6e2=0x41300000)),
    ("wide-rewind-ratio", dict(e700=0x3F800000, s9eae=0x41A00000,
                               e6e2=0x41200000)),
    ("wide-e70a-first",   dict(e700=0x3F800000, s9eb6=0x3DCCCCCD,
                               ee16=0x42C80000, e728=0x00000000,
                               ee1a=0x40400000)),
    ("wide-e70a-second",  dict(e700=0x3F800000, s9eb6=0x3DCCCCCD,
                               ee16=0x42C80000, e728=0x42C80000,
                               ee1a=0x3DCCCCCD)),
    ("wide-closing-live", dict(e700=0x3F800000, e6ae=0x3F800000,
                               e6ba=0x41200000, e6c6=0x41200000)),
    ("wide-shortfall",    dict(e700=0x3F800000, e6d8=0x0040, e6d2=0x0003,
                               ee16=0x00000000)),
    ("fallback-rewind",   dict(e700=NEARPI, s9eb6=0x42C80000,
                               ee2e=0x3F800000, s9eae=0x41A00000,
                               e6e2=0x41200000)),
    # ---- aimed squarely at the mutants nothing could tell apart -------
    # the curl seed, which was unreachable until the H'0577A0 clear was
    # moved ahead of the flag it was wiping
    ("curl-seed-a",       dict(e700=NEARPI, s77a6=0x0001, e74a=0x3F800000,
                               e74e=0x40490FDC, s297a=0x3F000000)),
    ("curl-seed-b",       dict(e700=NEARPI, s77a6=0x0001, e74a=0x40490FDC,
                               e74e=0x3F800000, s297a=0x40000000)),
    ("curl-seed-c",       dict(e700=NEARPI, s77a6=0x0001, e74a=0x00000000,
                               e74e=0x40C90FDA, s297a=0x3F800000)),
    ("curl-seed-d",       dict(e700=NEARPI, s77a6=0x0001, e74a=0x40C90FDA,
                               e74e=0x00000000, s297a=0x40490FDC)),
    ("curl-seed-wide",    dict(e700=0x3F800000, s77a6=0x0001,
                               e74a=0x3F800000, e74e=0x40490FDC)),
    # exact-equality seeds for the boundary tests
    ("edge-wide-gate",    dict(e700=NEARPI, edfa=0x3D4CCC80)),
    ("edge-wide-gate-under", dict(e700=NEARPI, edfa=0x3D4CCC81)),
    ("edge-diff-equal",   dict(e700=NEARPI, s9eb6=0x41A00000,
                               e6e2=0x41200000, ee2a=0x41200000)),
    ("edge-turn-window",  dict(e700=0x3F800000, ee0e=0x3F800000)),
    ("edge-turn-window-hi", dict(e700=0x40C90FDA, ee0e=0x00000000)),
    ("edge-closing-2pi",  dict(e700=0x3F800000, e6ae=0x40C90FDA)),
    ("edge-closing-under", dict(e700=0x3F800000, e6ae=0x40C90FD9)),
    # the previous-block index, which only bites when the block is not 1
    ("prev-block-two",    dict(e700=0x3F800000, be04=0x0002, be02=0x0001,
                               e6f4=0x0002, e6f2=0x0001)),
    ("prev-block-two-p2", dict(e700=0x3F800000, be04=0x0002, be02=0x0002,
                               e6f4=0x0002, e6f2=0x0002)),
    ("prev-coords-differ", dict(e700=0x3F800000, prevx=0x40000000,
                                prevy=0x40400000, curx=0x42C80000,
                                cury=0x42F00000)),
    # the rewind, and the shortfall that is the only way to see it
    ("rewind-two-shortfall", dict(e700=0x3F800000, s9eae=0x42C80000,
                                  e6e2=0x41200000, ee16=0x00000000,
                                  e6d8=0x0040)),
    ("rewind-one-shortfall", dict(e700=0x3F800000, s9eae=0x41200000,
                                  e6e2=0x41200000, ee16=0x00000000,
                                  e6d8=0x0040)),
    ("rewind-ratio-shortfall", dict(e700=0x3F800000, s9eae=0x41F00000,
                                    e6e2=0x41200000, ee16=0x00000000,
                                    e6d8=0x0040)),
    # the reason-2 fallback against the OTHER length table
    ("fallback-tables-differ", dict(e700=NEARPI, s9eb6=0x42C80000,
                                    ee2e=0x3F800000, s9eae=0x41200000,
                                    e6e2=0x41200000)),
    ("fallback-tables-swap", dict(e700=NEARPI, s9eb6=0x41200000,
                                  e6e2=0x41200000, ee2a=0x00000000,
                                  s9eae=0x42C80000)),
    ("curve-says-break",  dict(e700=NEARPI, e6a2=0x0001, e6d4=0x0004,
                               e732=0x3F800000, ee4e=0x40800000,
                               ee4a=0x40800000)),
    ("curve-says-carry",  dict(e700=NEARPI, e6a2=0x0001, e6d4=0x0004,
                               e732=0x3F800000, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
    ("curve-fwd",         dict(e700=NEARPI, e6a2=0x0000, e6d4=0x0004,
                               e72e=0x3F800000, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
    ("reason-two",        dict(e700=NEARPI, s9eb6=0x42C80000, ee2e=0x3F800000,
                               s9eae=0x42C80000, e6e2=0x3DCCCCCD)),
    ("reason-one-kept",   dict(e700=NEARPI, s9eb6=0x42C80000, ee2e=0x3F800000,
                               s9eae=0x41200000)),
    # ---- from the random-seed search: named for the control each caught,
    # with the seed as the search drew it
    # catches: the fallback compares the plan table
    ("fz-the-fallback-compares-the-plan-table", dict(e700=0x40490FDC, e728=0x42C80000, edfa=0x447A0000, s9eae=0x42200000)),
    # ---- targeted: the rewind, two steps back on the width test alone
    # (13 against 10 is wider than 2.0 and the ratio 0.77 is above 0.6), and
    # on the ratio alone (4.0 against 2.2: a difference under 2.0 and a
    # ratio of 0.55, between the 0.5 of the control and the 0.6 tested)
    ("rewind-two-ratio-high", dict(e700=0x3F800000, s9eae=0x41500000, e6e2=0x41200000)),
    ("rewind-ratio-between",  dict(e700=0x3F800000, s9eae=0x40800000, e6e2=0x400CCCCD)),
]

for nm, kw in SATIN:
    cases.append({
        "name": "satin_step/" + nm,
        "seed": satin_seed(**kw),
        "original": {"addr": "H'225F4A",
                     "regs": {"er6": "H'" + ("%08X" % OUT_W)}},
        "rebuilt": {"symbol": "_satin_step",
                    "regs": {"er0": "H'" + ("%08X" % OUT_W)}},
        "steps": 20000000})


# ---- curve_check (H'2269AA) -------------------------------------------
# The routine both arms call immediately before the test that reads
# H'04E736 -- which is why that test could not be controlled from a case
# while this was native. It keeps a three-deep curvature history and
# answers H'FFFF when the newest value falls outside the band the two
# settings scale out of the one before it.
def curve_seed(**kw):
    sd = satin_seed(**kw)
    for k in range(4):
        sd["H'" + ("%06X" % (0x04E736 + k))] = "H'5A"
    return sd


CURVE = [
    ("run-too-short",     dict(e6d4=0x0001)),
    ("run-exactly-two",   dict(e6d4=0x0002)),
    ("run-of-four",       dict(e6d4=0x0004)),
    # the backward arm
    ("back-arm",          dict(e6a2=0x0001)),
    ("back-arm-far",      dict(e6a2=0x0001, e6ba=0x45DAC000)),
    ("back-arm-far-near", dict(e6a2=0x0001, e6ba=0x45DABFFF)),
    ("back-zero-history", dict(e6a2=0x0001, e732=0x00000000)),
    ("back-negative-history", dict(e6a2=0x0001, e732=0xBF800000)),
    ("back-band-low",     dict(e6a2=0x0001, ee4e=0x40800000)),
    ("back-band-high",    dict(e6a2=0x0001, ee4a=0x3DCCCCCD)),
    ("back-band-wide",    dict(e6a2=0x0001, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
    ("back-band-equal",   dict(e6a2=0x0001, ee4e=0x3F800000,
                               ee4a=0x3F800000)),
    # the forward arm
    ("fwd-arm",           dict(e6a2=0x0000)),
    ("fwd-arm-far",       dict(e6a2=0x0000, e6be=0x45DAC000)),
    ("fwd-arm-e70a",      dict(e6a2=0x0000, e70a=0x0001)),
    ("fwd-zero-history",  dict(e6a2=0x0000, e72e=0x00000000)),
    ("fwd-live-history",  dict(e6a2=0x0000, e72e=0x3F800000)),
    ("fwd-negative-history", dict(e6a2=0x0000, e72e=0xBF800000)),
    ("fwd-band-low",      dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4e=0x40800000)),
    ("fwd-band-high",     dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4a=0x3DCCCCCD)),
    ("fwd-ee5a-blocks",   dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4e=0x40800000, ee5a=0x42C80000)),
    ("fwd-ee56-blocks",   dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4a=0x3DCCCCCD, ee56=0x00000000)),
    ("fwd-turn-near-pi",  dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4e=0x40800000, e700=0x40490FDC,
                               ee5e=0x3DCCCCCD)),
    ("fwd-turn-far-pi",   dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4e=0x40800000, e700=0x3F800000,
                               ee5e=0x3DCCCCCD)),
    ("fwd-turn-at-bound", dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4e=0x40800000, e700=0x404C430E,
                               ee5e=0x3D4CCC80)),
    ("fwd-average",       dict(e6a2=0x0000, e72e=0x3F800000,
                               ee4e=0x3C23D70A, ee4a=0x42C80000)),
    ("fwd-average-zero",  dict(e6a2=0x0000, e72e=0x3F000000,
                               ee4e=0x00000000, ee4a=0x42C80000)),
    # the history shift itself
    # ---- geometry that actually curves ---------------------------------
    # The first pass gave H'220B20 three collinear points, so H'04E736 came
    # back at zero and every band test below it compared zero with zero.
    # An arc through (0,0), (10,5), (20,0) gives it something to measure.
    ("arc-back",          dict(e6a2=0x0001, e6ba=0x41200000,
                               e6c6=0x40A00000, e6be=0x41A00000,
                               e6ca=0x00000000, e6da=0x00000000,
                               e6de=0x00000000)),
    ("arc-back-run-two",  dict(e6a2=0x0001, e6d4=0x0002, e6ba=0x41200000,
                               e6c6=0x40A00000, e6be=0x41A00000,
                               e6ca=0x00000000, e6da=0x00000000,
                               e6de=0x00000000, e732=0x3F800000)),
    ("arc-back-neg-count", dict(e6a2=0x0001, e6d4=0xFFFF,
                                e6ba=0x41200000, e6c6=0x40A00000,
                                e6be=0x41A00000, e6ca=0x00000000)),
    ("arc-back-zero-hist", dict(e6a2=0x0001, e732=0x00000000,
                                e6ba=0x41200000, e6c6=0x40A00000,
                                e6be=0x41A00000, e6ca=0x00000000,
                                e6da=0x00000000, e6de=0x00000000)),
    ("arc-back-neg-hist", dict(e6a2=0x0001, e732=0xBF800000,
                               e6ba=0x41200000, e6c6=0x40A00000,
                               e6be=0x41A00000, e6ca=0x00000000,
                               e6da=0x00000000, e6de=0x00000000)),
    ("arc-back-far-signed", dict(e6a2=0x0001, e6ba=0x46EA6000,
                                 e6c6=0x40A00000, e6be=0x41A00000,
                                 e6ca=0x00000000)),
    ("arc-back-band-tight", dict(e6a2=0x0001, e6ba=0x41200000,
                                 e6c6=0x40A00000, e6be=0x41A00000,
                                 e6ca=0x00000000, e6da=0x00000000,
                                 e6de=0x00000000, ee4e=0x3F800000,
                                 ee4a=0x3F800000)),
    ("arc-back-band-swap", dict(e6a2=0x0001, e6ba=0x41200000,
                                e6c6=0x40A00000, e6be=0x41A00000,
                                e6ca=0x00000000, e6da=0x00000000,
                                e6de=0x00000000, ee4e=0x40000000,
                                ee4a=0x3F000000)),
    ("arc-back-hist-two", dict(e6a2=0x0001, e6ba=0x41200000,
                               e6c6=0x40A00000, e6be=0x41A00000,
                               e6ca=0x00000000, e6da=0x00000000,
                               e6de=0x00000000, e72e=0x40000000,
                               e732=0x3F000000)),
    ("arc-fwd",           dict(e6a2=0x0000, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x40A00000, e6ea=0x41A00000,
                               e6ee=0x00000000, e72e=0x3F800000)),
    ("arc-fwd-run-two",   dict(e6a2=0x0000, e6d4=0x0002, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x40A00000, e6ea=0x41A00000,
                               e6ee=0x00000000, e72e=0x3F800000)),
    ("arc-fwd-band-low",  dict(e6a2=0x0000, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x40A00000, e6ea=0x41A00000,
                               e6ee=0x00000000, e72e=0x3F800000,
                               ee4e=0x40800000, ee5a=0x00000000)),
    ("arc-fwd-band-low-blocked", dict(e6a2=0x0000, e6be=0x00000000,
                                      e6ca=0x00000000, e6da=0x41200000,
                                      e6de=0x40A00000, e6ea=0x41A00000,
                                      e6ee=0x00000000, e72e=0x3F800000,
                                      ee4e=0x40800000, ee5a=0x42C80000)),
    ("arc-fwd-band-high", dict(e6a2=0x0000, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x40A00000, e6ea=0x41A00000,
                               e6ee=0x00000000, e72e=0x3F800000,
                               ee4a=0x3C23D70A, ee56=0x00000000)),
    ("arc-fwd-average",   dict(e6a2=0x0000, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x40A00000, e6ea=0x41A00000,
                               e6ee=0x00000000, e72e=0x40000000,
                               e732=0x40400000, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
    # ---- a step along the x axis, so the offset is EXACT ---------------
    # The arc cases above measure something, but nothing anyone can put a
    # band edge on: the offset comes out at 8.9442719, and no seedable
    # setting multiplies the history to exactly that. A step along the x
    # axis does: the heading is zero, the tangent of zero is zero, the
    # scale is sqrt(0*0+1) = 1, and the offset is the measured point's y
    # exactly. With H'04E736 pinned at 4.0 the five band tests below can
    # each be put ON their edge.
    ("flat-back-in-band", dict(e6a2=0x0001, e6ba=0x00000000,
                               e6c6=0x00000000, e6be=0x41200000,
                               e6ca=0x00000000, e6da=0x00000000,
                               e6de=0x40800000, e72e=0x41000000,
                               e732=0x40000000, ee4e=0x40800000,
                               ee4a=0x3F800000)),
    ("flat-back-hist-split", dict(e6a2=0x0001, e6ba=0x00000000,
                                  e6c6=0x00000000, e6be=0x41200000,
                                  e6ca=0x00000000, e6da=0x00000000,
                                  e6de=0x40800000, e72e=0x41000000,
                                  e732=0x3F000000, ee4e=0x40000000,
                                  ee4a=0x3F800000)),
    ("flat-back-edge-low", dict(e6a2=0x0001, e6ba=0x00000000,
                                e6c6=0x00000000, e6be=0x41200000,
                                e6ca=0x00000000, e6da=0x00000000,
                                e6de=0x40800000, e72e=0x41000000,
                                e732=0x40000000, ee4e=0x40800000,
                                ee4a=0x40000000)),
    ("flat-back-edge-high", dict(e6a2=0x0001, e6ba=0x00000000,
                                 e6c6=0x00000000, e6be=0x41200000,
                                 e6ca=0x00000000, e6da=0x00000000,
                                 e6de=0x40800000, e72e=0x41000000,
                                 e732=0x40000000, ee4e=0x40000000,
                                 ee4a=0x3F800000)),
    ("flat-fwd-average",  dict(e6a2=0x0000, e70a=0x0000, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x00000000, e6ea=0x00000000,
                               e6ee=0x40800000, e72e=0x40000000,
                               e732=0x40400000, ee4e=0x40800000,
                               ee4a=0x3F800000, ee5a=0x00000000,
                               ee56=0x00000000)),
    ("flat-fwd-ee5a-edge", dict(e6a2=0x0000, e70a=0x0000, e6be=0x00000000,
                                e6ca=0x00000000, e6da=0x41200000,
                                e6de=0x00000000, e6ea=0x00000000,
                                e6ee=0x40800000, e72e=0x40000000,
                                e732=0x40400000, ee4e=0x3F800000,
                                ee4a=0x3F800000, ee5a=0x40800000)),
    ("flat-fwd-low-edge", dict(e6a2=0x0000, e70a=0x0000, e6be=0x00000000,
                               e6ca=0x00000000, e6da=0x41200000,
                               e6de=0x00000000, e6ea=0x00000000,
                               e6ee=0x40800000, e72e=0x40000000,
                               e732=0x40400000, ee4e=0x40000000,
                               ee4a=0x3F800000, ee5a=0x00000000)),
    ("shift-distinct",    dict(e6d4=0x0001, e72e=0x40000000,
                               e732=0x40400000)),
    ("shift-from-back",   dict(e6a2=0x0001, e72e=0x40000000,
                               e732=0x40400000, ee4e=0x3C23D70A,
                               ee4a=0x42C80000)),
]

for nm, kw in CURVE:
    cases.append({
        "name": "curve_check/" + nm,
        "seed": curve_seed(**kw),
        "original": {"addr": "H'2269AA",
                     "regs": {"er6": "H'" + ("%08X" % OUT_W)}},
        "rebuilt": {"symbol": "_curve_check",
                    "regs": {"er0": "H'" + ("%08X" % OUT_W)}},
        "steps": 20000000})

# ---- stitch_place (H'22AC02) ------------------------------------------
# The hub's spacing arm: it walks the plan and drops a needle penetration
# every `len * H'05EE80` along it, interpolating between plan points, and
# then walks BACKWARDS through a five-slot ring spreading whatever is left
# over. H'0548BA -- the turn -- is read here and nowhere else in this
# spec, so the plan seeder for these cases fills it too.
PLACE_LEN = 0x41200000          # 10.0

STRAIGHT12 = [(0x00000000, 0x00000000, 0x41200000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41F00000, 0x00000000, 0x41200000, 0x00000000), (0x42200000, 0x00000000, 0x41200000, 0x00000000), (0x42480000, 0x00000000, 0x41200000, 0x00000000), (0x42700000, 0x00000000, 0x41200000, 0x00000000), (0x428C0000, 0x00000000, 0x41200000, 0x00000000), (0x42A00000, 0x00000000, 0x41200000, 0x00000000), (0x42B40000, 0x00000000, 0x41200000, 0x00000000), (0x42C80000, 0x00000000, 0x41200000, 0x00000000), (0x42DC0000, 0x00000000, 0x41200000, 0x00000000)]
DIAG12 = [(0x00000000, 0x00000000, 0x411E6455, 0x00000000), (0x40E00000, 0x40E00000, 0x411E6455, 0x00000000), (0x41600000, 0x41600000, 0x411E6455, 0x00000000), (0x41A80000, 0x41A80000, 0x411E6455, 0x00000000), (0x41E00000, 0x41E00000, 0x411E6455, 0x00000000), (0x420C0000, 0x420C0000, 0x411E6455, 0x00000000), (0x42280000, 0x42280000, 0x411E6455, 0x00000000), (0x42440000, 0x42440000, 0x411E6455, 0x00000000), (0x42600000, 0x42600000, 0x411E6455, 0x00000000), (0x427C0000, 0x427C0000, 0x411E6455, 0x00000000), (0x428C0000, 0x428C0000, 0x411E6455, 0x00000000), (0x429A0000, 0x429A0000, 0x411E6455, 0x00000000)]
UNEVEN12 = [(0x00000000, 0x00000000, 0x00000000, 0x00000000), (0x41100000, 0x00000000, 0x41100000, 0x00000000), (0x41A80000, 0x00000000, 0x41400000, 0x00000000), (0x41E00000, 0x00000000, 0x40E00000, 0x00000000), (0x42240000, 0x00000000, 0x41500000, 0x00000000), (0x423C0000, 0x00000000, 0x40C00000, 0x00000000), (0x42700000, 0x00000000, 0x41500000, 0x00000000), (0x42840000, 0x00000000, 0x40C00000, 0x00000000), (0x429E0000, 0x00000000, 0x41500000, 0x00000000), (0x42B00000, 0x00000000, 0x41100000, 0x00000000), (0x42C20000, 0x00000000, 0x41100000, 0x00000000), (0x42DA0000, 0x00000000, 0x41400000, 0x00000000)]
TURNING12 = [(0x00000000, 0x00000000, 0x00000000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41E00000, 0x40C00000, 0x41200000, 0x00000000), (0x42040000, 0x41700000, 0x4124BAE7, 0x00000000), (0x42040000, 0x41D00000, 0x41300000, 0x00000000), (0x41E00000, 0x420C0000, 0x4124BAE7, 0x00000000), (0x41A00000, 0x42240000, 0x41200000, 0x00000000), (0x41200000, 0x42300000, 0x41270B7F, 0x00000000), (0x00000000, 0x42300000, 0x41200000, 0x00000000), (0xC1200000, 0x42240000, 0x41270B7F, 0x00000000), (0xC1900000, 0x420C0000, 0x41200000, 0x00000000)]
TIGHT12 = [(0x00000000, 0x00000000, 0x40000000, 0x00000000), (0x40000000, 0x00000000, 0x40000000, 0x00000000), (0x40800000, 0x00000000, 0x40000000, 0x00000000), (0x40C00000, 0x00000000, 0x40000000, 0x00000000), (0x41000000, 0x00000000, 0x40000000, 0x00000000), (0x41200000, 0x00000000, 0x40000000, 0x00000000), (0x41400000, 0x00000000, 0x40000000, 0x00000000), (0x41600000, 0x00000000, 0x40000000, 0x00000000), (0x41800000, 0x00000000, 0x40000000, 0x00000000), (0x41900000, 0x00000000, 0x40000000, 0x00000000), (0x41A00000, 0x00000000, 0x40000000, 0x00000000), (0x41B00000, 0x00000000, 0x40000000, 0x00000000)]
TURNSCALED = [(0x00000000, 0x00000000, 0x41200000, 0x40490FDB), (0x41200000, 0x00000000, 0x41200000, 0x40490FDB), (0x41A00000, 0x00000000, 0x41200000, 0x40490FDB), (0x41F00000, 0x00000000, 0x41200000, 0x40490FDB), (0x42200000, 0x00000000, 0x41200000, 0x40490FDB), (0x42480000, 0x00000000, 0x41200000, 0x40490FDB), (0x42700000, 0x00000000, 0x41200000, 0x40490FDB), (0x428C0000, 0x00000000, 0x41200000, 0x40490FDB), (0x42A00000, 0x00000000, 0x41200000, 0x40490FDB), (0x42B40000, 0x00000000, 0x41200000, 0x40490FDB), (0x42C80000, 0x00000000, 0x41200000, 0x40490FDB), (0x42DC0000, 0x00000000, 0x41200000, 0x40490FDB)]
SMALLTURN = [(0x00000000, 0x00000000, 0x41200000, 0x3C23D70A), (0x41200000, 0x00000000, 0x41200000, 0x3C23D70A), (0x41A00000, 0x00000000, 0x41200000, 0x3C23D70A), (0x41F00000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42200000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42480000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42700000, 0x00000000, 0x41200000, 0x3C23D70A), (0x428C0000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42A00000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42B40000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42C80000, 0x00000000, 0x41200000, 0x3C23D70A), (0x42DC0000, 0x00000000, 0x41200000, 0x3C23D70A)]
BIGTURN = [(0x00000000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x41200000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x41A00000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x41F00000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42200000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42480000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42700000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x428C0000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42A00000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42B40000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42C80000, 0x00000000, 0x41200000, 0x40C8F5C3), (0x42DC0000, 0x00000000, 0x41200000, 0x40C8F5C3)]
ZEROMID = [(0x00000000, 0x00000000, 0x41200000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41F00000, 0x00000000, 0x00000000, 0x00000000), (0x42200000, 0x00000000, 0x41200000, 0x00000000), (0x42480000, 0x00000000, 0x41200000, 0x00000000), (0x42700000, 0x00000000, 0x41200000, 0x00000000), (0x428C0000, 0x00000000, 0x41200000, 0x00000000), (0x42A00000, 0x00000000, 0x41200000, 0x00000000), (0x42B40000, 0x00000000, 0x41200000, 0x00000000), (0x42C80000, 0x00000000, 0x41200000, 0x00000000), (0x42DC0000, 0x00000000, 0x41200000, 0x00000000)]
NOWHERE3 = [(0x00000000, 0x00000000, 0x41200000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x46EA6000, 0x00000000, 0x41200000, 0x00000000), (0x42200000, 0x00000000, 0x41200000, 0x00000000), (0x42480000, 0x00000000, 0x41200000, 0x00000000), (0x42700000, 0x00000000, 0x41200000, 0x00000000), (0x428C0000, 0x00000000, 0x41200000, 0x00000000), (0x42A00000, 0x00000000, 0x41200000, 0x00000000), (0x42B40000, 0x00000000, 0x41200000, 0x00000000), (0x42C80000, 0x00000000, 0x41200000, 0x00000000), (0x42DC0000, 0x00000000, 0x41200000, 0x00000000)]
NOWHERE1 = [(0x46EA6000, 0x00000000, 0x41200000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41F00000, 0x00000000, 0x41200000, 0x00000000), (0x42200000, 0x00000000, 0x41200000, 0x00000000), (0x42480000, 0x00000000, 0x41200000, 0x00000000), (0x42700000, 0x00000000, 0x41200000, 0x00000000), (0x428C0000, 0x00000000, 0x41200000, 0x00000000), (0x42A00000, 0x00000000, 0x41200000, 0x00000000), (0x42B40000, 0x00000000, 0x41200000, 0x00000000), (0x42C80000, 0x00000000, 0x41200000, 0x00000000), (0x42DC0000, 0x00000000, 0x41200000, 0x00000000)]

MID10K = [(0x00000000, 0x00000000, 0x41200000, 0x00000000), (0x45FA0000, 0x00000000, 0x41200000, 0x00000000), (0x45FA5000, 0x00000000, 0x41200000, 0x00000000), (0x45FAA000, 0x00000000, 0x41200000, 0x00000000), (0x45FAF000, 0x00000000, 0x41200000, 0x00000000), (0x45FB4000, 0x00000000, 0x41200000, 0x00000000), (0x45FB9000, 0x00000000, 0x41200000, 0x00000000), (0x45FBE000, 0x00000000, 0x41200000, 0x00000000), (0x45FC3000, 0x00000000, 0x41200000, 0x00000000), (0x45FC8000, 0x00000000, 0x41200000, 0x00000000), (0x45FCD000, 0x00000000, 0x41200000, 0x00000000)]
SHORT3 = [(0x00000000, 0x00000000, 0x41200000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000)]
ATBOUND = [(0x00000000, 0x00000000, 0x41200000, 0x3F800000), (0x41200000, 0x00000000, 0x41200000, 0x3F800000), (0x41A00000, 0x00000000, 0x41200000, 0x3F800000), (0x41F00000, 0x00000000, 0x41200000, 0x3F800000), (0x42200000, 0x00000000, 0x41200000, 0x3F800000), (0x42480000, 0x00000000, 0x41200000, 0x3F800000), (0x42700000, 0x00000000, 0x41200000, 0x3F800000), (0x428C0000, 0x00000000, 0x41200000, 0x3F800000), (0x42A00000, 0x00000000, 0x41200000, 0x3F800000), (0x42B40000, 0x00000000, 0x41200000, 0x3F800000), (0x42C80000, 0x00000000, 0x41200000, 0x3F800000), (0x42DC0000, 0x00000000, 0x41200000, 0x3F800000)]


ZIGEND = [(0x00000000, 0x00000000, 0x00000000, 0x00000000), (0x41200000, 0x00000000, 0x41200000, 0x00000000), (0x41A00000, 0x00000000, 0x41200000, 0x00000000), (0x41F00000, 0x00000000, 0x41200000, 0x00000000), (0x42200000, 0x00000000, 0x41200000, 0x00000000), (0x42480000, 0x00000000, 0x41200000, 0x00000000), (0x42480000, 0x41200000, 0x41200000, 0x00000000), (0x42200000, 0x41A00000, 0x41624630, 0x00000000), (0x41F00000, 0x41A00000, 0x41200000, 0x00000000), (0x41F00000, 0x41F00000, 0x41200000, 0x00000000), (0x42200000, 0x42200000, 0x41624630, 0x00000000), (0x42480000, 0x42200000, 0x41200000, 0x00000000)]
ARC = [(0x41A00000, 0x00000000, 0x00000000, 0x00000000), (0x41886768, 0x4127428A, 0x412DCA40, 0x00000000), (0x41112698, 0x418E97DA, 0x412DCA40, 0x00000000), (0xBFCA8CAA, 0x419F7F97, 0x412DCA40, 0x00000000), (0xC13C5203, 0x41815C03, 0x412DCA40, 0x00000000), (0xC193E36D, 0x40F44356, 0x412DCA40, 0x00000000), (0xC19DFF2C, 0xC049EA1C, 0x412DCA40, 0x00000000), (0xC17301F9, 0xC1503336, 0x412DCA40, 0x00000000), (0xC0C4B16B, 0xC198419F, 0x412DCA40, 0x00000000), (0x4096A4E5, 0xC19B8126, 0x412DCA40, 0x00000000), (0x4162C63A, 0xC161C5DD, 0x412DCA40, 0x00000000), (0x419BAB6E, 0xC093E3C9, 0x412DCA40, 0x00000000)]
SHRINK = [(0x00000000, 0x00000000, 0x00000000, 0x00000000), (0x41A00000, 0x00000000, 0x41A00000, 0x00000000), (0x42200000, 0x00000000, 0x41A00000, 0x00000000), (0x42700000, 0x00000000, 0x41A00000, 0x00000000), (0x42A00000, 0x00000000, 0x41A00000, 0x00000000), (0x42C80000, 0x00000000, 0x41A00000, 0x00000000), (0x42CA0000, 0x00000000, 0x3F800000, 0x00000000), (0x42CC0000, 0x00000000, 0x3F800000, 0x00000000), (0x42CE0000, 0x00000000, 0x3F800000, 0x00000000), (0x42CF0000, 0x00000000, 0x3F000000, 0x00000000), (0x42D00000, 0x00000000, 0x3F000000, 0x00000000), (0x42D10000, 0x00000000, 0x3F000000, 0x00000000)]
SPARSE = [(0x00000000, 0x00000000, 0x00000000, 0x00000000), (0x40400000, 0x00000000, 0x40400000, 0x00000000), (0x40C00000, 0x00000000, 0x40400000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000), (0x40C00000, 0x00000000, 0x00000000, 0x00000000)]


def pts_negate(rows):
    return [(x, y, ln, t ^ 0x80000000 if t else t) for (x, y, ln, t) in rows]


def place_seed(pts, ee80=0x3F800000, edf2=0x3F800000, ee62=0x00000000,
               eeb4=0x3F800000, eeb8=0x3F800000, ecf6=None):
    """pts is a list of (x, y, len, turn), one-based in the tables."""
    sd = seeds(eeb4=eeb4, eeb8=eeb8, ee80=ee80)
    def l(a, v):
        for k in range(4):
            sd["H'%06X" % (a + k)] = "H'%02X" % ((v >> (24 - 8 * k)) & 0xFF)
    for n, (tx, ty, tlen, tturn) in enumerate(pts, start=1):
        ix = (((n + 1) // 2) << 3) + ((n % 2) if (n % 2) else 2) * 4
        l(0x04EAFA + ix, tx)
        l(0x050A3A + ix, ty)
        l(0x059EB6 + ix, tlen)
        l(0x0548BA + ix, tturn)
    l(0x05EDF2, edf2)
    l(0x05EE62, ee62)
    if ecf6 is not None:
        sd["H'05ECF6"] = "H'%02X" % (ecf6 >> 8)
        sd["H'05ECF7"] = "H'%02X" % (ecf6 & 0xFF)
    sd["H'05BE02"] = "H'00"; sd["H'05BE03"] = "H'01"
    sd["H'05BE04"] = "H'00"; sd["H'05BE05"] = "H'01"
    return sd


PLACE = [
    ("one-step",         1,  STRAIGHT12, {}),
    ("two-steps",        2,  STRAIGHT12, {}),
    ("three-steps",      3,  STRAIGHT12, {}),
    ("five-steps",       5,  STRAIGHT12, {}),
    ("eight-steps",      8,  STRAIGHT12, {}),
    ("twelve-steps",     12, STRAIGHT12, {}),
    ("zero-steps",       0,  STRAIGHT12, {}),
    ("negative-count",   -1, STRAIGHT12, {}),
    ("count-past-plan",  20, STRAIGHT12, {}),
    # The spacing setting decides how many stitches a gap gets.
    ("half-spacing",     8,  STRAIGHT12, dict(ee80=0x3F000000)),
    ("quarter-spacing",  8,  STRAIGHT12, dict(ee80=0x3E800000)),
    ("tenth-spacing",    6,  STRAIGHT12, dict(ee80=0x3DCCCCCD)),
    ("double-spacing",   8,  STRAIGHT12, dict(ee80=0x40000000)),
    ("quadruple",        10, STRAIGHT12, dict(ee80=0x40800000)),
    ("three-quarters",   10, STRAIGHT12, dict(ee80=0x3F400000)),
    ("nine-tenths",      10, STRAIGHT12, dict(ee80=0x3F666666)),
    ("spacing-1-1",      10, STRAIGHT12, dict(ee80=0x3F8CCCCD)),
    # Geometry.
    ("diagonal",         10, DIAG12, {}),
    ("uneven",           10, UNEVEN12, {}),
    ("turning",          10, TURNING12, {}),
    ("tight",            10, TIGHT12, {}),
    ("tight-half",       10, TIGHT12, dict(ee80=0x3F000000)),
    ("uneven-half",      10, UNEVEN12, dict(ee80=0x3F000000)),
    ("turning-half",     10, TURNING12, dict(ee80=0x3F000000)),
    ("uneven-double",    10, UNEVEN12, dict(ee80=0x40000000)),
    ("turning-quarter",  10, TURNING12, dict(ee80=0x3E800000)),
    ("diagonal-third",   10, DIAG12, dict(ee80=0x3EAAAAAB)),
    # A step with no length at all.
    ("zero-length-mid",  8,  ZEROMID, {}),
    # The plan runs out.
    ("nowhere-at-four",  10, NOWHERE3, {}),
    ("nowhere-at-one",   10, NOWHERE1, {}),
    # The corner scaling.
    ("turn-scaled",      10, TURNSCALED,
     dict(edf2=0x3F000000, ee62=0x3DCCCCCD)),
    ("turn-too-small",   10, SMALLTURN,
     dict(edf2=0x3F000000, ee62=0x3DCCCCCD)),
    ("turn-nearly-full", 10, BIGTURN,
     dict(edf2=0x3F000000, ee62=0x3DCCCCCD)),
    ("turn-negative",    10, pts_negate(TURNSCALED),
     dict(edf2=0x3F000000, ee62=0x3DCCCCCD)),
    ("turn-at-bound",    10, TURNSCALED,
     dict(edf2=0x3F000000, ee62=0x40490FDC)),
    ("scaling-off",      10, TURNSCALED,
     dict(edf2=0x3F800000, ee62=0x3DCCCCCD)),
    ("scaling-above-one", 10, TURNSCALED,
     dict(edf2=0x40000000, ee62=0x3DCCCCCD)),
    ("turn-scaled-tiny", 10, TURNSCALED,
     dict(edf2=0x3DCCCCCD, ee62=0x3DCCCCCD)),
    # The two axis scales.
    ("scaled-x",         8,  STRAIGHT12, dict(eeb4=0x40000000)),
    ("scaled-y",         8,  DIAG12, dict(eeb8=0x40000000)),
    ("scaled-both",      8,  DIAG12, dict(eeb4=0x3F000000,
                                          eeb8=0x3F000000)),
    ("scaled-x-diagonal", 8, DIAG12, dict(eeb4=0x40400000)),
    ("zigend",  10, ZIGEND, dict(ee80=0x3F800000)),
    ("zigend-half",  10, ZIGEND, dict(ee80=0x3F000000)),
    ("zigend-07",  10, ZIGEND, dict(ee80=0x3F333333)),
    ("zigend-13",  10, ZIGEND, dict(ee80=0x3FA66666)),
    ("zigend-quarter",  10, ZIGEND, dict(ee80=0x3E800000)),
    ("zigend-085",  10, ZIGEND, dict(ee80=0x3F599999)),
    ("zigend-12",  10, ZIGEND, dict(ee80=0x3F99999A)),
    ("arc",  10, ARC, dict(ee80=0x3F800000)),
    ("arc-half",  10, ARC, dict(ee80=0x3F000000)),
    ("arc-07",  10, ARC, dict(ee80=0x3F333333)),
    ("arc-13",  10, ARC, dict(ee80=0x3FA66666)),
    ("arc-quarter",  10, ARC, dict(ee80=0x3E800000)),
    ("arc-085",  10, ARC, dict(ee80=0x3F599999)),
    ("arc-12",  10, ARC, dict(ee80=0x3F99999A)),
    ("shrink",  10, SHRINK, dict(ee80=0x3F800000)),
    ("shrink-half",  10, SHRINK, dict(ee80=0x3F000000)),
    ("shrink-07",  10, SHRINK, dict(ee80=0x3F333333)),
    ("shrink-13",  10, SHRINK, dict(ee80=0x3FA66666)),
    ("shrink-quarter",  10, SHRINK, dict(ee80=0x3E800000)),
    ("shrink-085",  10, SHRINK, dict(ee80=0x3F599999)),
    ("shrink-12",  10, SHRINK, dict(ee80=0x3F99999A)),
    ("sweep-arc-0p55",   10, ARC, dict(ee80=0x3F0CCCCD)),
    ("sweep-zig-0p55",   10, ZIGEND, dict(ee80=0x3F0CCCCD)),
    ("sweep-shr-0p55",   9,  SHRINK, dict(ee80=0x3F0CCCCD)),
    ("sweep-arc-0p58",   10, ARC, dict(ee80=0x3F147AE1)),
    ("sweep-zig-0p58",   10, ZIGEND, dict(ee80=0x3F147AE1)),
    ("sweep-shr-0p58",   9,  SHRINK, dict(ee80=0x3F147AE1)),
    ("sweep-arc-0p62",   10, ARC, dict(ee80=0x3F1EB852)),
    ("sweep-zig-0p62",   10, ZIGEND, dict(ee80=0x3F1EB852)),
    ("sweep-shr-0p62",   9,  SHRINK, dict(ee80=0x3F1EB852)),
    ("sweep-arc-0p66",   10, ARC, dict(ee80=0x3F28F5C3)),
    ("sweep-zig-0p66",   10, ZIGEND, dict(ee80=0x3F28F5C3)),
    ("sweep-shr-0p66",   9,  SHRINK, dict(ee80=0x3F28F5C3)),
    ("sweep-arc-0p72",   10, ARC, dict(ee80=0x3F3851EC)),
    ("sweep-zig-0p72",   10, ZIGEND, dict(ee80=0x3F3851EC)),
    ("sweep-shr-0p72",   9,  SHRINK, dict(ee80=0x3F3851EC)),
    ("sweep-arc-0p78",   10, ARC, dict(ee80=0x3F47AE14)),
    ("sweep-zig-0p78",   10, ZIGEND, dict(ee80=0x3F47AE14)),
    ("sweep-shr-0p78",   9,  SHRINK, dict(ee80=0x3F47AE14)),
    ("sweep-arc-0p82",   10, ARC, dict(ee80=0x3F51EB85)),
    ("sweep-zig-0p82",   10, ZIGEND, dict(ee80=0x3F51EB85)),
    ("sweep-shr-0p82",   9,  SHRINK, dict(ee80=0x3F51EB85)),
    ("sweep-arc-0p88",   10, ARC, dict(ee80=0x3F6147AE)),
    ("sweep-zig-0p88",   10, ZIGEND, dict(ee80=0x3F6147AE)),
    ("sweep-shr-0p88",   9,  SHRINK, dict(ee80=0x3F6147AE)),
    ("sweep-arc-0p92",   10, ARC, dict(ee80=0x3F6B851F)),
    ("sweep-zig-0p92",   10, ZIGEND, dict(ee80=0x3F6B851F)),
    ("sweep-shr-0p92",   9,  SHRINK, dict(ee80=0x3F6B851F)),
    ("sweep-arc-0p96",   10, ARC, dict(ee80=0x3F75C28F)),
    ("sweep-zig-0p96",   10, ZIGEND, dict(ee80=0x3F75C28F)),
    ("sweep-shr-0p96",   9,  SHRINK, dict(ee80=0x3F75C28F)),
    ("sweep-arc-1p02",   10, ARC, dict(ee80=0x3F828F5C)),
    ("sweep-zig-1p02",   10, ZIGEND, dict(ee80=0x3F828F5C)),
    ("sweep-shr-1p02",   9,  SHRINK, dict(ee80=0x3F828F5C)),
    ("sweep-arc-1p08",   10, ARC, dict(ee80=0x3F8A3D71)),
    ("sweep-zig-1p08",   10, ZIGEND, dict(ee80=0x3F8A3D71)),
    ("sweep-shr-1p08",   9,  SHRINK, dict(ee80=0x3F8A3D71)),
    ("sweep-arc-1p15",   10, ARC, dict(ee80=0x3F933333)),
    ("sweep-zig-1p15",   10, ZIGEND, dict(ee80=0x3F933333)),
    ("sweep-shr-1p15",   9,  SHRINK, dict(ee80=0x3F933333)),
    ("sweep-arc-1p22",   10, ARC, dict(ee80=0x3F9C28F6)),
    ("sweep-zig-1p22",   10, ZIGEND, dict(ee80=0x3F9C28F6)),
    ("sweep-shr-1p22",   9,  SHRINK, dict(ee80=0x3F9C28F6)),
    ("sweep-arc-1p28",   10, ARC, dict(ee80=0x3FA3D70A)),
    ("sweep-zig-1p28",   10, ZIGEND, dict(ee80=0x3FA3D70A)),
    ("sweep-shr-1p28",   9,  SHRINK, dict(ee80=0x3FA3D70A)),
    ("sweep-arc-1p35",   10, ARC, dict(ee80=0x3FACCCCD)),
    ("sweep-zig-1p35",   10, ZIGEND, dict(ee80=0x3FACCCCD)),
    ("sweep-shr-1p35",   9,  SHRINK, dict(ee80=0x3FACCCCD)),
    ("sweep-arc-1p42",   10, ARC, dict(ee80=0x3FB5C28F)),
    ("sweep-zig-1p42",   10, ZIGEND, dict(ee80=0x3FB5C28F)),
    ("sweep-shr-1p42",   9,  SHRINK, dict(ee80=0x3FB5C28F)),
    ("sparse",           3,  SPARSE, {}),
    ("sparse-half",      3,  SPARSE, dict(ee80=0x3F000000)),
    ("sparse-07",        3,  SPARSE, dict(ee80=0x3F333333)),
    ("hold-counter",     3,  SPARSE, dict(ecf6=0x0003)),
    ("hold-counter-one", 3,  SPARSE, dict(ecf6=0x0001)),
    ("hold-counter-long", 10, STRAIGHT12, dict(ecf6=0x0002)),
    ("mid-bound",        2,  MID10K, dict(ee80=0x42C80000)),
    ("short-ring",       3,  SHORT3, {}),
    ("short-ring-wide",  3,  SHORT3, dict(ee80=0x40000000)),
    ("turn-equal-bound", 10, ATBOUND,
     dict(edf2=0x3F000000, ee62=0x3F800000)),
    ("spacing-s06",      10, STRAIGHT12, dict(ee80=0x3F19999A)),
    ("uneven-s06",       10, UNEVEN12, dict(ee80=0x3F19999A)),
    ("spacing-s065",      10, STRAIGHT12, dict(ee80=0x3F266666)),
    ("uneven-s065",       10, UNEVEN12, dict(ee80=0x3F266666)),
    ("spacing-s07",      10, STRAIGHT12, dict(ee80=0x3F333333)),
    ("uneven-s07",       10, UNEVEN12, dict(ee80=0x3F333333)),
    ("spacing-s075",      10, STRAIGHT12, dict(ee80=0x3F400000)),
    ("uneven-s075",       10, UNEVEN12, dict(ee80=0x3F400000)),
    ("spacing-s08",      10, STRAIGHT12, dict(ee80=0x3F4CCCCD)),
    ("uneven-s08",       10, UNEVEN12, dict(ee80=0x3F4CCCCD)),
    ("spacing-s085",      10, STRAIGHT12, dict(ee80=0x3F599999)),
    ("uneven-s085",       10, UNEVEN12, dict(ee80=0x3F599999)),
    ("spacing-s09",      10, STRAIGHT12, dict(ee80=0x3F666666)),
    ("uneven-s09",       10, UNEVEN12, dict(ee80=0x3F666666)),
    ("spacing-s095",      10, STRAIGHT12, dict(ee80=0x3F733333)),
    ("uneven-s095",       10, UNEVEN12, dict(ee80=0x3F733333)),
    ("spacing-s105",      10, STRAIGHT12, dict(ee80=0x3F866666)),
    ("uneven-s105",       10, UNEVEN12, dict(ee80=0x3F866666)),
    ("spacing-s11",      10, STRAIGHT12, dict(ee80=0x3F8CCCCD)),
    ("uneven-s11",       10, UNEVEN12, dict(ee80=0x3F8CCCCD)),
    ("spacing-s12",      10, STRAIGHT12, dict(ee80=0x3F99999A)),
    ("uneven-s12",       10, UNEVEN12, dict(ee80=0x3F99999A)),
    ("spacing-s13",      10, STRAIGHT12, dict(ee80=0x3FA66666)),
    ("uneven-s13",       10, UNEVEN12, dict(ee80=0x3FA66666)),
    ("spacing-s14",      10, STRAIGHT12, dict(ee80=0x3FB33333)),
    ("uneven-s14",       10, UNEVEN12, dict(ee80=0x3FB33333)),
    ("spacing-s15",      10, STRAIGHT12, dict(ee80=0x3FC00000)),
    ("uneven-s15",       10, UNEVEN12, dict(ee80=0x3FC00000)),
    ("spacing-s16",      10, STRAIGHT12, dict(ee80=0x3FCCCCCD)),
    ("uneven-s16",       10, UNEVEN12, dict(ee80=0x3FCCCCCD)),
    ("spacing-s18",      10, STRAIGHT12, dict(ee80=0x3FE66666)),
    ("uneven-s18",       10, UNEVEN12, dict(ee80=0x3FE66666)),
]

for nm, count, pts, kw in PLACE:
    cases.append({
        "name": "stitch_place/" + nm,
        "seed": place_seed(pts, **kw),
        "original": {"addr": "H'22AC02",
                     "regs": {"er6": "H'%08X" % (count & 0xFFFF)}},
        "rebuilt": {"symbol": "_stitch_place",
                    "regs": {"er0": "H'%08X" % (count & 0xFFFF)}},
        "steps": 60000000})

# ---- d_split (H'22F82C) -----------------------------------------------
# A double becomes a mantissa in [0.5, 1) and the power of two that goes
# with it. The zero test looks at the TOP SIXTEEN BITS only, so a value
# with a zero top word answers zero however much is left below it, and the
# sign stays in the mantissa.
DS_EXPO = 0x05EF00
DS_MANT = 0x05EF04

for nm, hi, lo in (
        ("zero",              0x00000000, 0x00000000),
        ("zero-with-low",     0x00000000, 0x12345678),
        ("top-word-zero",     0x0000FFFF, 0xFFFFFFFF),
        ("one",               0x3FF00000, 0x00000000),
        ("half",              0x3FE00000, 0x00000000),
        ("two",               0x40000000, 0x00000000),
        ("four",              0x40100000, 0x00000000),
        ("three",             0x40080000, 0x00000000),
        ("tenth",             0x3FB99999, 0x9999999A),
        ("pi",                0x400921FB, 0x54442D18),
        ("negative-one",      0xBFF00000, 0x00000000),
        ("negative-pi",       0xC00921FB, 0x54442D18),
        ("negative-zero",     0x80000000, 0x00000000),
        ("tiny",              0x00100000, 0x00000001),
        ("denormal",          0x00080000, 0x00000000),
        ("smallest-exponent", 0x00010000, 0x00000000),
        ("largest-exponent",  0x7FE00000, 0x00000000),
        ("infinity",          0x7FF00000, 0x00000000),
        ("nan",               0x7FF80000, 0x00000001),
        ("all-mantissa",      0x3FFFFFFF, 0xFFFFFFFF),
        ("exponent-1022",     0x3FE80000, 0x00000000),
        ("exponent-1023",     0x3FF80000, 0x12345678),
        ("big",               0x4B000000, 0xDEADBEEF),
        ("negative-big",      0xCB000000, 0xDEADBEEF),
        ("top-nibble-set",    0x000F0000, 0x00000000),
        ("sign-only-low",     0x80010000, 0x00000000)):
    seed = seeds()
    for k in range(12):
        seed["H'%06X" % (DS_EXPO + k)] = "H'5A"
    cases.append({
        "name": "d_split/" + nm,
        "seed": seed,
        "original": {"addr": "H'22F82C",
                     "regs": {"er6": "H'%08X" % DS_MANT},
                     "stack": {"H'0004": "4:H'%08X" % hi,
                               "H'0008": "4:H'%08X" % lo,
                               "H'000C": "4:H'%08X" % DS_EXPO}},
        "rebuilt": {"symbol": "_d_split",
                    "regs": {"er0": "H'%08X" % hi,
                             "er1": "H'%08X" % lo,
                             "er2": "H'%08X" % DS_EXPO},
                    "stack": {"H'0004": "4:H'%08X" % DS_MANT}}})

# ---- fp_atan (H'22F8F4) -----------------------------------------------
# A minimax rational in x*x, in double precision, with |v| > 1 folded to
# (|v|-1)/(|v|+1) and pi/4 added at the end. |v| == 1 answers pi/4 outright
# and runs none of the polynomial. The sign is masked off at the top, so
# every value here is checked twice over -- once as itself and once as its
# own negation, which must give the same answer.
for nm, w in (
        ("zero",             0x00000000),
        ("negative-zero",    0x80000000),
        ("one",              0x3F800000),
        ("negative-one",     0xBF800000),
        ("just-under-one",   0x3F7FFFFF),
        ("just-over-one",    0x3F800001),
        ("half",             0x3F000000),
        ("quarter",          0x3E800000),
        ("two",              0x40000000),
        ("three",            0x40400000),
        ("ten",              0x41200000),
        ("hundred",          0x42C80000),
        ("thousand",         0x447A0000),
        ("million",          0x49742400),
        ("huge",             0x7F7FFFFF),
        ("negative-huge",    0xFF7FFFFF),
        ("tiny",             0x33D6BF95),
        ("point-one",        0x3DCCCCCD),
        ("point-nine",       0x3F666666),
        ("point-99",         0x3F7D70A4),
        ("one-point-01",     0x3F8147AE),
        ("sqrt3",            0x3FDDB3D7),
        ("one-over-sqrt3",   0x3F13CD3A),
        ("e",                0x402DF854),
        ("denormal",         0x00000001),
        ("denormal-big",     0x007FFFFF),
        ("smallest-normal",  0x00800000),
        ("negative-two",     0xC0000000),
        ("negative-half",    0xBF000000),
        ("exp255",           0x7F800000),
        ("exp255-mant",      0x7FFFFFFF),
        ("sixteen",          0x41800000),
        ("one-sixteenth",    0x3D800000),
        ("five-quarters",    0x3FA00000),
        # x*x lands exactly halfway between two floats, which is where a
        # float multiply and a double multiply narrowed afterwards would
        # part company if they rounded ties differently.
        ("tie-half",         0x3F000800),
        ("tie-three-quarter", 0x3F400800),
        ("tie-near-one",     0x3F7FF800),
        ("tie-five-eighths", 0x3F200800),
        ("tie-folded",       0x40100800),
        ("tie-folded-big",   0x41200800)):
    cases.append({
        "name": "fp_atan/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'22F8F4", "regs": {"er6": "H'%08X" % w},
                     "result": "er6"},
        "rebuilt": {"symbol": "_fp_atan", "regs": {"er0": "H'%08X" % w},
                    "result": "er0"}})

# ---- fp_atan_signed (H'22F1FC) ----------------------------------------
# H'22F8F4 only ever answers for |v|; this is the wrapper that puts the
# sign back, and it decides the sign by widening v to a DOUBLE and
# comparing that against 0.0 rather than by looking at the float's top bit.
for nm, w in (
        ("zero",            0x00000000),
        ("negative-zero",   0x80000000),
        ("one",             0x3F800000),
        ("negative-one",    0xBF800000),
        ("half",            0x3F000000),
        ("negative-half",   0xBF000000),
        ("tiny",            0x33D6BF95),
        ("negative-tiny",   0xB3D6BF95),
        ("big",             0x461C4000),
        ("negative-big",    0xC61C4000),
        ("huge",            0x7F7FFFFF),
        ("negative-huge",   0xFF7FFFFF),
        ("two",             0x40000000),
        ("negative-two",    0xC0000000),
        ("sqrt3",           0x3FDDB3D7),
        ("negative-sqrt3",  0xBFDDB3D7),
        ("denormal",        0x00000001),
        ("negative-denormal", 0x80000001),
        ("negative-denormal-big", 0x8000FFFF),
        ("negative-denormal-mid", 0x80008000),
        ("negative-smallest-normal", 0x80800000),
        ("point-one",       0x3DCCCCCD),
        ("negative-point-one", 0xBDCCCCCD)):
    cases.append({
        "name": "fp_atan_signed/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'22F1FC", "regs": {"er6": "H'%08X" % w},
                     "result": "er6"},
        "rebuilt": {"symbol": "_fp_atan_signed",
                    "regs": {"er0": "H'%08X" % w}, "result": "er0"}})

# ---- step_angle (H'21E404) --------------------------------------------
# atan2 in [0, 2*pi), with the quadrant put back by hand. The three
# constants come out of RAM: H'04E7CA is pi, H'04E7CE is pi/2 and
# H'04E7D2 is 2*pi -- so a case that does not seed them measures nothing.
ANG_OUT = 0x05EF00
A0 = 0x00000000
A1 = 0x3F800000
A2 = 0x40000000
AN1 = 0xBF800000
AN2 = 0xC0000000
A3 = 0x40400000
AN3 = 0xC0400000
A10 = 0x41200000
AN10 = 0xC1200000
ATINY = 0x3DCCCCCD

for nm, x1, y1, x2, y2 in (
        ("same-point",        A1, A1, A1, A1),
        ("straight-up",       A0, A0, A0, A1),
        ("straight-down",     A0, A1, A0, A0),
        ("straight-right",    A0, A0, A1, A0),
        ("straight-left",     A1, A0, A0, A0),
        ("vertical-offset",   A2, AN1, A2, A3),
        ("vertical-down",     A2, A3, A2, AN1),
        ("vertical-same",     A2, A3, A2, A3),
        ("horizontal-same",   A3, A2, A3, A2),
        ("q1-45",             A0, A0, A1, A1),
        ("q2-135",            A0, A0, AN1, A1),
        ("q3-225",            A0, A0, AN1, AN1),
        ("q4-315",            A0, A0, A1, AN1),
        ("q1-steep",          A0, A0, A1, A10),
        ("q1-shallow",        A0, A0, A10, A1),
        ("q2-steep",          A0, A0, AN1, A10),
        ("q2-shallow",        A0, A0, AN10, A1),
        ("q3-steep",          A0, A0, AN1, AN10),
        ("q3-shallow",        A0, A0, AN10, AN1),
        ("q4-steep",          A0, A0, A1, AN10),
        ("q4-shallow",        A0, A0, A10, AN1),
        ("offset-q1",         A2, A3, A10, A10),
        ("offset-q3",         A10, A10, A2, A3),
        ("negative-origin",   AN3, AN2, AN1, A0),
        ("tiny-step",         A0, A0, ATINY, ATINY),
        ("tiny-back",         A0, A0, 0xBDCCCCCD, 0xBDCCCCCD),
        ("huge-step",         A0, A0, 0x7F000000, 0x7F000000),
        ("saturating-x",      0x7F000000, A0, 0xFF000000, A1),
        ("saturating-y",      A0, 0x7F000000, A1, 0xFF000000),
        ("negative-zero-x",   0x80000000, A0, A0, A1),
        ("negative-zero-y",   A0, 0x80000000, A1, A0),
        ("both-negative-zero", 0x80000000, 0x80000000, A0, A0),
        ("y-equal-negative",  A0, AN2, A1, AN2),
        ("y-equal-left",      A1, AN2, A0, AN2),
        ("denormal-dx",       A0, A0, 0x00000001, A1),
        ("denormal-dy",       A0, A0, A1, 0x00000001),
        # Both operands of a comparison negative, which is the arm H'2009AE
        # reverses -- nothing else in this spec reaches it.
        ("both-y-negative",   A0, AN1, A1, AN2),
        ("both-y-negative-up", A0, AN2, A1, AN1),
        ("both-y-negative-vertical", AN2, AN1, AN2, AN3),
        ("both-y-negative-vertical-up", AN2, AN3, AN2, AN1),
        ("both-x-negative-left", AN1, AN2, AN3, AN2),
        ("both-x-negative-right", AN3, AN2, AN1, AN2),
        ("all-negative-q2",   AN1, AN2, AN3, 0xBF000000),
        ("all-negative-q4",   AN3, 0xBF000000, AN1, AN2)):
    cases.append({
        "name": "step_angle/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'21E404",
                     "regs": {"er6": "H'%08X" % x1},
                     "stack": {"H'0004": "4:H'%08X" % y1,
                               "H'0008": "4:H'%08X" % x2,
                               "H'000C": "4:H'%08X" % y2,
                               "H'0010": "4:H'%08X" % ANG_OUT}},
        "rebuilt": {"symbol": "_step_angle",
                    "regs": {"er0": "H'%08X" % x1,
                             "er1": "H'%08X" % y1,
                             "er2": "H'%08X" % x2},
                    "stack": {"H'0004": "4:H'%08X" % y2,
                              "H'0008": "4:H'%08X" % ANG_OUT}}})

# ---- plan_sweep (H'22B854) --------------------------------------------
# The hub's fourth arm, and the widest-reaching routine in this spec: it
# walks the plan cursor a step at a time, reads three tables indexed by
# that cursor, and hands whole runs to H'22180A -- which is still the
# original's and does real work on both sides.
SW_COUNT = 0x05EF00      # the step count the caller points at
SW_SPARE = 0x05EF04      # the scratch word plan_arm lends it
SW_FLAG  = 0x05EF08      # the caller's answer word


def sweep_seed(count=8, ta=0x0001, tb=0x0001,
               ee36=0x3F800000, ee3a=0x3F800000, ee3e=0x3DCCCCCD,
               curl=(), angles=(), spans=(), flag=0x0000, e6a6=0x0000,
               **kw):
    """seeds() plus everything the sweep reads.

    `curl` is the word table at H'0577A4 indexed by 4*block + 2*pass,
    `angles` the longword table at H'05BDFE indexed by 8*block + 4*pass,
    and `spans` the longword table at H'059EB6 on the same index. Each is
    given as a list of (block, pass, value).
    """
    sd = seeds(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(SW_COUNT, count)
    w(SW_SPARE, 0)
    w(SW_FLAG, flag)
    # the six per-block scales and their two flags, NOT at the values the
    # sweep writes -- or writing them is invisible
    for k in range(6):
        l(0x05ED28 + 4 * k, 0x40000000)
    w(0x05ED40, 0x0005); w(0x05ED42, 0x0005)
    w(0x05ED5C, 0x0007); w(0x05ED5E, 0x0007)
    w(0x04E6A6, e6a6)
    w(0x058748 + 2, ta)
    w(0x058748 + 4, tb)
    l(0x05EE36, ee36)
    l(0x05EE3A, ee3a)
    l(0x05EE3E, ee3e)
    # the three cursor-indexed tables, cleared over the range the sweep
    # can reach and then filled from the lists
    for blk in range(0, 12):
        for ps in (1, 2):
            w(0x0577A4 + 4 * blk + 2 * ps, 0)
            l(0x05BDFE + 8 * blk + 4 * ps, 0)
            l(0x059EB6 + 8 * blk + 4 * ps, 0)
    for blk, ps, v in curl:
        w(0x0577A4 + 4 * blk + 2 * ps, v)
    for blk, ps, v in angles:
        l(0x05BDFE + 8 * blk + 4 * ps, v)
    for blk, ps, v in spans:
        l(0x059EB6 + 8 * blk + 4 * ps, v)
    return sd



def narrow_seed(g6, ge, xs, ys, ee46, **kw):
    """sweep_seed() plus the narrow arm's world: the two ratio tables G6
    (H'059EB6) and GE (H'059EBE) and the coordinates over blocks 0..13, both
    passes, as flat lists in (block, pass) order; H'05EE46; and the two
    tables narrow_fit fills poisoned. The four cases below carry the tables
    the random-seed search drew, verbatim, since it was the tables and not
    the scalars that made narrow_fit answer 3."""
    sd = sweep_seed(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for k, sh in enumerate((24, 16, 8, 0)):
            b(a + k, (v >> sh) & 0xFF)
    for i in range(28):
        blk, ps = i // 2, 1 + i % 2
        l(0x059EB6 + 8 * blk + 4 * ps, g6[i])
        l(0x059EBE + 8 * blk + 4 * ps, ge[i])
        l(0x04EAFA + 8 * blk + 4 * ps, xs[i])
        l(0x050A3A + 8 * blk + 4 * ps, ys[i])
    l(0x04EAF2 + 4, xs[0] - 0x00800000 if xs[0] else 0)
    l(0x05EE46, ee46)
    l(0x05EE72, 0)
    for k in range(16):
        b(0x05874C + 2 * k, 0x5A); b(0x05874C + 2 * k + 1, 0x5A)
        l(0x058F1A + 4 * k, 0x5A5A5A5A)
    return sd


TWO_PI = 0x40C90FDA          # what seeds() puts at H'04E7D2
TWO_PI_F = struct.unpack('>f', struct.pack('>I', TWO_PI))[0]
NEAR_PI = 0x40490FDC

for nm, start, kw in (
        ("plain",             1, dict()),
        ("count-zero",        1, dict(count=0)),
        ("count-one",         1, dict(count=1)),
        ("count-long",        1, dict(count=40)),
        ("count-two",         1, dict(count=2)),
        ("count-three",       1, dict(count=3)),
        ("count-four",        1, dict(count=4)),
        ("count-five",        1, dict(count=5)),
        ("count-six",         1, dict(count=6)),
        ("start-mid",         4, dict()),
        ("empty-table",       1, dict(tb=0x0000)),
        ("empty-table-a",     1, dict(ta=0x0000)),
        ("wide-ratio",        1, dict(ee36=0x3DCCCCCD)),
        ("narrow-ratio",      1, dict(ee3a=0x3DCCCCCD)),
        ("both-over",         1, dict(ee36=0x3DCCCCCD, ee3a=0x3DCCCCCD)),
        ("curl-at-2",         1, dict(curl=((0, 2, 1),))),
        ("curl-spread",       1, dict(curl=((0, 2, 1), (1, 1, 1), (1, 2, 1)))),
        ("angle-over-2pi",    1, dict(angles=((2, 1, 0x41200000),))),
        ("angle-small",       1, dict(angles=((2, 1, 0x3C23D70A),))),
        ("angle-in-band",     1, dict(angles=((2, 1, NEAR_PI),))),
        ("angle-at-edge",     1, dict(angles=((2, 1, 0x3DCCCCCD),))),
        ("spans-live",        1, dict(spans=((1, 1, 0x3F800000),
                                             (1, 2, 0x40000000),
                                             (2, 1, 0x40400000)))),
        ("cursor-preset",     1, dict(be02=0x0002, be04=0x0003)),
        ("e6a6-set",          1, dict()),
        ("even-span",         2, dict(count=9)),
        ("odd-span",          1, dict(count=9)),
        # ---- second round: aimed at what the first left undecided ------
        # the cursors saved on the way in and put back on the way out,
        # distinct so that swapping them shows
        ("cursors-distinct",  1, dict(be02=0x0003, be04=0x0005, count=1)),
        ("cursors-empty",     1, dict(be02=0x0003, be04=0x0005, ta=0, tb=0)),
        ("cursors-wide",      1, dict(be02=0x0003, be04=0x0005,
                                      ee36=0x3DCCCCCD)),
        ("cursors-kept",      1, dict(be02=0x0003, be04=0x0005, count=1,
                                      e6a6=0x0001)),
        # the two ratios differing, which is what tells them apart
        ("ratios-differ",     1, dict(ta=1, tb=6, ee3a=0x3F000000)),
        ("wide-one-only",     1, dict(ta=1, tb=8, ee36=0x3F000000)),
        ("wide-equal",        1, dict(ta=4, tb=4, ee36=0x3F000000)),
        ("narrow-one-only",   1, dict(ta=1, tb=6, ee3a=0x3F000000)),
        ("narrow-equal",      1, dict(ta=4, tb=4, ee3a=0x3F000000)),
        # the narrow arm, at several counts, so the half count and the
        # retry both have something to decide
        ("narrow-odd",        1, dict(count=9, ee3a=0x3DCCCCCD)),
        ("narrow-seven",      1, dict(count=7, ee3a=0x3DCCCCCD)),
        ("narrow-long",       1, dict(count=21, ee3a=0x3DCCCCCD)),
        ("narrow-three",      1, dict(count=3, ee3a=0x3DCCCCCD)),
        ("narrow-both",       1, dict(ta=3, tb=5, count=9,
                                      ee3a=0x3DCCCCCD)),
        ("narrow-start",      3, dict(count=11, ee3a=0x3DCCCCCD)),
        ("narrow-tb-big",     1, dict(tb=7, count=9, ee3a=0x3DCCCCCD)),
        # the closing angle: at two pi exactly, negative, and on the
        # band's upper edge -- which is exact when the band is pi wide,
        # because the seeded 2*pi is exactly twice the seeded pi
        ("angle-at-2pi",      1, dict(angles=((2, 1, 0x40C90FDA),))),
        ("angle-negative",    1, dict(angles=((2, 1, 0xC0400000),))),
        ("angle-high-edge",   1, dict(ee3e=0x40490FDA,
                                      angles=((2, 1, 0x40490FDA),))),
        ("angle-low-edge",    1, dict(ee3e=0x40490FDA,
                                      angles=((2, 1, 0x40490FD9),))),
        # the answer word seeded, so clearing it shows
        ("flag-seeded",       1, dict(flag=0x5A5A)),
        ("flag-seeded-empty", 1, dict(flag=0x5A5A, ta=0, tb=0)),
        # ---- from the random-seed search: named for the control each
        # caught, with the seed as the search drew it
        # catches: the cursors are not saved; the saved cursors are swapped
        ("fz-the-cursors-are-not-saved", 5, dict(angles=[[0, 1, 0x40A00000]], count=13, ee36=0x3FC00000, ee3a=0x45DAC000, ee3e=0x3F800000, flag=0x00005A5A, ta=6, tb=4)),
        # catches: the half count is not halved; the half count rounds up
        ("fz-the-half-count-is-not-halved", 3, dict(angles=[[4, 1, 0x40800000], [6, 2, 0x40800000], [2, 1, 0x40C90FDA], [2, 2, 0x40400000], [2, 1, 0x40200000]], be02=1, be04=2, count=3, ee36=0x3F000000, ee3a=0x3E99999A, ee3e=0x447A0000, ta=0, tb=7)),
        # catches: the retry arm is not taken; the retry flag is set on three
        ("fz-the-retry-arm-is-not-taken", 2, dict(angles=[[3, 2, 0x3F800000], [6, 1, 0x40A00000]], count=24, ee36=0x40000000, ee3a=0x3F000000, ee3e=0x3C23D70A, spans=[[5, 1, 0x40800000], [3, 2, 0x3C23D70A]], ta=0, tb=1)),
        # ---- targeted: an angle of exactly the seeded 2*pi followed by one
        # above it, so a >= at the 2*pi test walks on past a step the
        # original settles on (the earlier angle-at-2pi case converged: its
        # next angle was zero and the even-run step back met it)
        ("two-pi-then-over",  1, dict(angles=((2, 1, 0x40C90FDA), (2, 2, 0x41200000)),
                                      count=8)),
):
    cases.append({
        "name": "plan_sweep/" + nm,
        "seed": sweep_seed(**kw),
        "original": {"addr": "H'22B854",
                     "regs": {"er6": "H'%08X" % start},
                     "stack": {"H'0004": "4:H'%08X" % SW_COUNT,
                               "H'0008": "4:H'%08X" % SW_SPARE,
                               "H'000C": "4:H'%08X" % SW_FLAG}},
        "rebuilt": {"symbol": "_plan_sweep",
                    "regs": {"er0": "H'%08X" % start,
                             "er1": "H'%08X" % SW_COUNT,
                             "er2": "H'%08X" % SW_SPARE},
                    "stack": {"H'0004": "4:H'%08X" % SW_FLAG}},
        "steps": 20000000})

# the narrow arm on real ratio tables -- see narrow_seed
for nm, start, kw in (
        # catches: sweep: the half count is not halved; sweep: the retry is dropped; sweep: the retry flag is set on three
        ("nz-0", 2, dict(count=19, ee36=0x40800000, ee3a=0x3E99999A, ee3e=0x3A83126F, ta=5, tb=2, ee46=0x3F800000,
            g6=(
            0x3F75C28F, 0x3F75C28F, 0x3F800000, 0x3F75C28F, 0x40400000, 0x3F4CCCCD,
            0x3F800000, 0x3F75C28F, 0x3F8CCCCD, 0x3F666666, 0x3F75C28F, 0x3FC00000,
            0x3F75C28F, 0x3F800000, 0x3F4CCCCD, 0x3F000000, 0x40400000, 0x3F800000,
            0x3FC00000, 0x3F800000, 0x3F666666, 0x3F800000, 0x3F8CCCCD, 0x3F666666,
            0x3F800000, 0x3F800000, 0x3FC00000, 0x3F70A3D7),
            ge=(
            0x3F800000, 0x3F75C28F, 0x40400000, 0x3F4CCCCD, 0x3F800000, 0x3F75C28F,
            0x3F8CCCCD, 0x3F666666, 0x3F75C28F, 0x3FC00000, 0x3F75C28F, 0x3F800000,
            0x3F4CCCCD, 0x3F000000, 0x40400000, 0x3F800000, 0x3FC00000, 0x3F800000,
            0x3F666666, 0x3F800000, 0x3F8CCCCD, 0x3F666666, 0x3F800000, 0x3F800000,
            0x3FC00000, 0x3F70A3D7, 0x3E99999A, 0x40A00000),
            xs=(
            0xBF800000, 0x3F800000, 0x40800000, 0x40A00000, 0x40C00000, 0x40C00000,
            0x41300000, 0x41200000, 0x41700000, 0x41500000, 0x41600000, 0x41980000,
            0x41980000, 0x41C00000, 0x41C80000, 0x41F00000, 0x41F00000, 0x41E80000,
            0x42080000, 0x42080000, 0x421C0000, 0x42200000, 0x42200000, 0x422C0000,
            0x42280000, 0x422C0000, 0x42400000, 0x42440000),
            ys=(
            0x40400000, 0x40400000, 0x40000000, 0x3F800000, 0x40000000, 0x40400000,
            0x40800000, 0x40C00000, 0x40E00000, 0x40C00000, 0x41100000, 0x40E00000,
            0x41200000, 0x41200000, 0x41000000, 0x41300000, 0x41500000, 0x41300000,
            0x41500000, 0x41400000, 0x41500000, 0x41600000, 0x41500000, 0x41700000,
            0x41600000, 0x41400000, 0x41600000, 0x41700000))),
        # catches: sweep: the retry does not halve
        ("nz-1", 3, dict(count=21, ee36=0x42C80000, ee3a=0x3DCCCCCD, ee3e=0x3C23D70A, ta=2, tb=6, ee46=0x40400000,
            g6=(
            0x3F800000, 0x3F75C28F, 0x3F75C28F, 0x3F4CCCCD, 0x3F800000, 0x3F8CCCCD,
            0x40400000, 0x3F75C28F, 0x3F800000, 0x3F70A3D7, 0x3F000000, 0x3F75C28F,
            0x3F8CCCCD, 0x40400000, 0x3F800000, 0x3F70A3D7, 0x3FC00000, 0x3F800000,
            0x3F800000, 0x3F800000, 0x3F666666, 0x3F4CCCCD, 0x3F800000, 0x3F000000,
            0x40400000, 0x3F800000, 0x40400000, 0x3F800000),
            ge=(
            0x3F75C28F, 0x3F4CCCCD, 0x3F800000, 0x3F8CCCCD, 0x40400000, 0x3F75C28F,
            0x3F800000, 0x3F70A3D7, 0x3F000000, 0x3F75C28F, 0x3F8CCCCD, 0x40400000,
            0x3F800000, 0x3F70A3D7, 0x3FC00000, 0x3F800000, 0x3F800000, 0x3F800000,
            0x3F666666, 0x3F4CCCCD, 0x3F800000, 0x3F000000, 0x40400000, 0x3F800000,
            0x40400000, 0x3F800000, 0x3F666666, 0x3F800000),
            xs=(
            0x3F800000, 0x40400000, 0x40400000, 0x3F800000, 0x40000000, 0x00000000,
            0xC0000000, 0xC0400000, 0xC0800000, 0xC0A00000, 0xC0E00000, 0xC0000000,
            0xC0400000, 0xC0400000, 0xBF800000, 0xBF800000, 0xC0400000, 0xC0A00000,
            0xC0400000, 0xC0800000, 0xC0800000, 0xC0000000, 0x3F800000, 0x00000000,
            0x3F800000, 0x40800000, 0x40800000, 0x40E00000),
            ys=(
            0x3F800000, 0x40400000, 0x40A00000, 0x40C00000, 0x41100000, 0x41400000,
            0x41400000, 0x41200000, 0x41000000, 0x41200000, 0x41400000, 0x41400000,
            0x41500000, 0x41800000, 0x41980000, 0x41B00000, 0x41A80000, 0x41A00000,
            0x41900000, 0x41A80000, 0x41A00000, 0x41980000, 0x41980000, 0x41880000,
            0x41900000, 0x41A80000, 0x41A00000, 0x41B80000))),
        # catches: sweep: the retry arm is not taken
        ("nz-2", 3, dict(count=24, ee36=0x447A0000, ee3a=0x3E99999A, ee3e=0x447A0000, ta=5, tb=5, ee46=0x40000000,
            g6=(
            0x3F666666, 0x3F70A3D7, 0x3FC00000, 0x3F70A3D7, 0x3F75C28F, 0x3F800000,
            0x40400000, 0x3F75C28F, 0x3F8CCCCD, 0x3F800000, 0x3F75C28F, 0x3F800000,
            0x3F800000, 0x3F000000, 0x3F4CCCCD, 0x3FC00000, 0x3F666666, 0x3F800000,
            0x3F4CCCCD, 0x3F70A3D7, 0x3F666666, 0x3FC00000, 0x3F75C28F, 0x3F800000,
            0x3F8CCCCD, 0x3F8CCCCD, 0x40400000, 0x3F666666),
            ge=(
            0x3FC00000, 0x3F70A3D7, 0x3F75C28F, 0x3F800000, 0x40400000, 0x3F75C28F,
            0x3F8CCCCD, 0x3F800000, 0x3F75C28F, 0x3F800000, 0x3F800000, 0x3F000000,
            0x3F4CCCCD, 0x3FC00000, 0x3F666666, 0x3F800000, 0x3F4CCCCD, 0x3F70A3D7,
            0x3F666666, 0x3FC00000, 0x3F75C28F, 0x3F800000, 0x3F8CCCCD, 0x3F8CCCCD,
            0x40400000, 0x3F666666, 0x3F99999A, 0x3E99999A),
            xs=(
            0x40A00000, 0x41200000, 0x41300000, 0x41400000, 0x41500000, 0x41800000,
            0x41600000, 0x41880000, 0x41700000, 0x41600000, 0x41880000, 0x41980000,
            0x41980000, 0x41B00000, 0x41A00000, 0x41980000, 0x41980000, 0x41980000,
            0x41A80000, 0x41B80000, 0x41B80000, 0x41E00000, 0x41D80000, 0x42000000,
            0x41F00000, 0x41E00000, 0x41F00000, 0x42040000),
            ys=(
            0xC0000000, 0x00000000, 0x40400000, 0x40000000, 0x3F800000, 0x3F800000,
            0x40400000, 0x40A00000, 0x40E00000, 0x41000000, 0x41000000, 0x40E00000,
            0x41000000, 0x40C00000, 0x40A00000, 0x40E00000, 0x41000000, 0x40E00000,
            0x41000000, 0x40C00000, 0x40A00000, 0x41000000, 0x40E00000, 0x41100000,
            0x41100000, 0x41200000, 0x41200000, 0x41200000))),
        # catches: sweep: the half count rounds up
        ("nz-3", 1, dict(count=7, ee36=0x447A0000, ee3a=0, ee3e=0x42C80000, ta=0, tb=5, ee46=0x40000000,
            g6=(
            0x40400000, 0x3F800000, 0x3FE66666, 0x40000000, 0x3FF0A3D7, 0x3FE66666,
            0x400CCCCD, 0x40C00000, 0x40400000, 0x40400000, 0x40C00000, 0x40C00000,
            0x3F800000, 0x3FCCCCCD, 0x40400000, 0x40400000, 0x3F800000, 0x40400000,
            0x40400000, 0x400CCCCD, 0x3FF5C28F, 0x3FF0A3D7, 0x3FCCCCCD, 0x3F800000,
            0x3FF0A3D7, 0x40000000, 0x3FF5C28F, 0x3F800000),
            ge=(
            0x3FE66666, 0x40000000, 0x3FF0A3D7, 0x3FE66666, 0x400CCCCD, 0x40C00000,
            0x40400000, 0x40400000, 0x40C00000, 0x40C00000, 0x3F800000, 0x3FCCCCCD,
            0x40400000, 0x40400000, 0x3F800000, 0x40400000, 0x40400000, 0x400CCCCD,
            0x3FF5C28F, 0x3FF0A3D7, 0x3FCCCCCD, 0x3F800000, 0x3FF0A3D7, 0x40000000,
            0x3FF5C28F, 0x3F800000, 0x41200000, 0x4019999A),
            xs=(
            0xBF800000, 0xBF800000, 0x3F800000, 0x3F800000, 0x40400000, 0x40800000,
            0x40800000, 0x40000000, 0x40A00000, 0x40E00000, 0x41400000, 0x41200000,
            0x41500000, 0x41900000, 0x41A80000, 0x41B00000, 0x41D80000, 0x41C80000,
            0x41E00000, 0x42040000, 0x42100000, 0x42140000, 0x42200000, 0x422C0000,
            0x42340000, 0x42400000, 0x42480000, 0x42400000),
            ys=(
            0x40000000, 0x00000000, 0xC0000000, 0xC0000000, 0x00000000, 0x00000000,
            0x40400000, 0x40C00000, 0x41100000, 0x41300000, 0x41600000, 0x41400000,
            0x41400000, 0x41500000, 0x41300000, 0x41300000, 0x41100000, 0x41400000,
            0x41700000, 0x41500000, 0x41400000, 0x41500000, 0x41500000, 0x41800000,
            0x41700000, 0x41900000, 0x41880000, 0x41900000))),
):
    cases.append({
        "name": "plan_sweep/" + nm,
        "seed": narrow_seed(**kw),
        "original": {"addr": "H'22B854",
                     "regs": {"er6": "H'%08X" % start},
                     "stack": {"H'0004": "4:H'%08X" % SW_COUNT,
                               "H'0008": "4:H'%08X" % SW_SPARE,
                               "H'000C": "4:H'%08X" % SW_FLAG}},
        "rebuilt": {"symbol": "_plan_sweep",
                    "regs": {"er0": "H'%08X" % start,
                             "er1": "H'%08X" % SW_COUNT,
                             "er2": "H'%08X" % SW_SPARE},
                    "stack": {"H'0004": "4:H'%08X" % SW_FLAG}},
        "steps": 40000000})

# ---- plan_blocks (H'21EE46) -------------------------------------------
# The design-list arm. H'05BE08 is the design index and H'05ECEA the last
# one; the table at H'05DD44 holds two words per design, so H'05DD48
# indexed by a design IS H'05DD44 indexed by the next one -- the seeder
# below fills it as one flat run of words for that reason.
SW_START = 0x05EF0C


def fbits(x):
    import struct
    return struct.unpack('>I', struct.pack('>f', x))[0]


def blocks_seed(dd=(1, 2, 3, 4, 5, 6, 7, 8), last=3, ed04=0x3DCCCCCD,
                ed02=0x0000, start=1, pts=None, spread=1.0,
                lens=(1.0,), marks=(0,), span_vals=None,
                eeac=None, ee88=None, poison_list=False, **kw):
    """sweep_seed() plus a whole design list.

    The point tables run as a RAMP by default rather than as zeros: the
    first pass of these cases left them all zero, so the gap between two
    designs came out at zero, the grouping test never fired and three of
    four probes measured nothing. The tables at H'059EB6 and H'04E73A get
    distinct values for the same reason -- copying zero over zero is
    invisible.
    """
    sd = sweep_seed(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(SW_START, start)
    w(0x05ECEA, last)
    w(0x05ED02, ed02)
    w(0x05ED00, 0)
    w(0x05ED26, 0)
    w(0x05ECF4, 0)
    l(0x05ED04, ed04)
    for k in range(32):
        w(0x05DD44 + 2 * k, 0)
    for k, v in enumerate(dd):
        w(0x05DD44 + 2 * k, v)
    for i in range(0, 32):
        l(0x04EAFA + 4 * i, fbits(spread * i))
        l(0x050A3A + 4 * i, fbits(0.0))
        l(0x059EB6 + 4 * i, 0x40000000 + 4 * i if span_vals is None
          else fbits(span_vals[i % len(span_vals)]))
        l(0x04E73A + 4 * i, 0x5A5A0000 + i)
    # the two settings plan_list scales the gap bound by -- seeded only
    # when a case asks. They used to be seeded always, and that moved the
    # gap bound under every plan_blocks and plan_arm case: coverage there
    # went DOWN by five controls before it was noticed.
    if eeac is not None:
        l(0x05EEAC, eeac)
    if ee88 is not None:
        l(0x05EE88, ee88)
    if poison_list:
        # plan_list CLEARS the two-pass table at H'05DD44 -- a thousand
        # entries -- and zero written over zero is invisible. Its head, a
        # slice of the middle and its tail are poisoned so the clear and
        # its two bounds show; the words just past the tail are poisoned
        # too, so a clear that runs one entry long shows as well.
        for k in list(range(0, 48)) + list(range(996, 1016)) + \
                list(range(3990, 4012)):
            b(0x05DD44 + k, 0x5A)
        w(0x05ED24, 0x5A5A)
    if pts:
        for i, x, y in pts:
            l(0x04EAFA + 4 * i, x)
            l(0x050A3A + 4 * i, y)
    # H'21F682 BUILDS the design list -- seeding H'05DD44 and H'05ECEA is
    # pointless, it overwrites both. What it reads instead is the length
    # table at H'0548BA (8*block + 4*pass) and the flag table at H'056800
    # (4*block + 2*pass), so those are what a case has to vary.
    for blk in range(0, 16):
        for ps in (1, 2):
            l(0x0548BA + 8 * blk + 4 * ps, fbits(lens[(2 * blk + ps - 1)
                                                     % len(lens)]))
            w(0x056800 + 4 * blk + 2 * ps, marks[(2 * blk + ps - 1)
                                                 % len(marks)])
    return sd


# spans that differ step by step, so every table store carries its own
# value, and a zigzag of points so a run started one step later draws
# differently
SPANS_RAMP = tuple(0.30 + 0.02 * i for i in range(32))
ZIGZAG = [(i, fbits(2.0 * i), fbits(3.0 if i % 3 == 0 else (-2.0 if i % 3 == 1 else 0.5)))
          for i in range(0, 32)]


def marks_for(count, marked):
    """A flag table that marks exactly the steps in `marked`: the seeder
    indexes `marks` by (2 * block + pass - 1) % len, which for step s is
    (s + 1) % len, so a tuple of count + 2 entries names every step."""
    m = [0] * (count + 2)
    for s in marked:
        m[(s + 1) % (count + 2)] = 1
    return tuple(m)

for nm, kw in (
        ("plain",             dict()),
        ("one-design",        dict(last=1)),
        ("two-designs",       dict(last=2)),
        ("long-list",         dict(last=6, dd=tuple(range(1, 16)))),
        ("second-pass-empty", dict(dd=(1, 2, 0, 0, 0, 0, 0, 0))),
        ("wide-steps",        dict(dd=(1, 9, 17, 25, 33, 41, 49, 57))),
        ("gap-bound-tiny",    dict(ed04=0x3DCCCCCD)),
        ("gap-bound-huge",    dict(ed04=0x461C4000)),
        ("ed02-set",          dict(ed02=0x0001)),
        ("start-past-end",    dict(start=9)),
        ("points-together",   dict(spread=0.0)),
        ("points-far",        dict(spread=100.0)),
        ("designs-long",      dict(dd=(1, 5, 9, 13, 17, 21, 25, 29))),
        ("designs-uneven",    dict(dd=(1, 2, 3, 9, 10, 11, 12, 13))),
        ("last-is-list-end",  dict(last=1, dd=(1, 2, 0, 0))),
        ("start-two",         dict(start=2)),
        ("start-five",        dict(start=5)),
        ("long-run",          dict(last=8, dd=tuple(range(1, 20)))),
        ("lens-ramp",         dict(lens=(1.0, 2.0, 3.0, 4.0, 5.0))),
        ("lens-long",         dict(lens=(50.0,))),
        ("lens-short",        dict(lens=(0.05,))),
        ("lens-mixed",        dict(lens=(0.1, 40.0))),
        ("marks-set",         dict(marks=(1,))),
        ("marks-alternate",   dict(marks=(0, 1))),
        ("marks-and-lens",    dict(marks=(0, 1), lens=(0.1, 40.0))),
        ("marks-sparse",      dict(marks=(0, 0, 0, 1))),
        # the two arms the probes found thinnest: a long list of marked
        # steps is what drives the grouping walk and the drop into
        # plan_sweep, so these push on it from several sides
        ("marks-set-wide",    dict(marks=(1,), spread=100.0)),
        ("marks-set-tight",   dict(marks=(1,), spread=0.01)),
        ("marks-set-bound",   dict(marks=(1,), ed04=0x461C4000)),
        ("marks-set-long",    dict(marks=(1,), lens=(50.0,))),
        ("marks-set-start",   dict(marks=(1,), start=3)),
        ("marks-pairs",       dict(marks=(1, 1, 0, 0))),
        ("marks-triples",     dict(marks=(1, 1, 1, 0))),
        ("marks-ed02",        dict(marks=(1,), ed02=0x0001)),
        # the gap on each of its two bounds: adjacent points are one
        # unit apart at spread 1.0 and eight apart at spread 8.0
        ("gap-on-low",        dict(marks=(1,), ed04=0x3F800000)),
        ("gap-on-high",       dict(marks=(1,), spread=8.0,
                                   ed04=0x461C4000)),
        ("gap-just-high",     dict(marks=(1,), spread=6.0,
                                   ed04=0x461C4000)),
        ("gap-over-high",     dict(marks=(1,), spread=12.0,
                                   ed04=0x461C4000)),
        # design lists of other shapes, from other flag patterns
        ("marks-long-runs",   dict(marks=(1, 1, 1, 1, 0, 0))),
        ("marks-single",      dict(marks=(0, 0, 0, 0, 0, 1))),
        ("marks-edge",        dict(marks=(1, 0, 0, 0, 0, 0, 0, 1))),
        ("marks-dense",       dict(marks=(1, 1, 1, 1, 1, 1, 1, 0))),
        ("marks-lens-ramp",   dict(marks=(1,), lens=(0.5, 1.0, 1.5, 2.0))),
        ("marks-lens-zero",   dict(marks=(1,), lens=(0.0,))),
        ("marks-start-four",  dict(marks=(1,), start=4)),
        ("marks-start-seven", dict(marks=(1, 0), start=7)),
        ("marks-spread-mix",  dict(marks=(1, 0, 1), spread=3.0)),
        # a list whose drop into plan_sweep runs curve_fit's refinement on
        # real geometry -- the shape under which the random-seed search saw
        # the stitch count at H'05ED5C come out one short before the
        # interpolation fix
        ("sweep-drop-live",   dict(count=32, marks=(0, 0, 1, 0, 1, 0, 0, 1),
                                   lens=(0.05, 0.5, 0.625), span_vals=(1.0, 5.0, 1.0),
                                   spread=0.5, start=4, last=3, ta=5, tb=0,
                                   ee36=0x3F800000, ee3a=0x447A0000, eeac=0x3F800000)),
        # ---- from the random-seed search: named for the control each
        # caught, with the seed as the search drew it
        # catches: the gap's low test is >=
        ("fz-the-gap-s-low-test-is", dict(count=27, ed02=0, ee36=0x3D4CCCCD, ee3a=0x3DCCCCCD, ee88=0, eeac=0x461C4000, last=3, lens=[0.625, 40.0, 0.05], marks=[1], pts=[[9, 0x42480000, 0x41480000], [17, 0, 0x41C80000], [22, 0x420C0000, 0x420C0000], [6, 0x41200000, 0x42480000], [3, 0x42200000, 0x41700000]], span_vals=[8.0, 5.0, 8.0, 1.0, 4.0, 9.0], spread=0.0, start=7, ta=2, tb=8)),
        # catches: the gap's high bound is dropped; the hand-over's guard is >=
        ("fz-the-gap-s-high-bound-is-dropped", dict(count=36, ed02=1, ee36=0x40000000, ee3a=0x42C80000, ee88=0x40000000, eeac=0x3F800000, last=1, lens=[50.0, 0.05, 0.05], marks=[0, 0, 0, 0, 0, 1, 1, 1, 1, 1], span_vals=[20.0, 1.0, 12.0, 8.0, 5.0, 1.0, 12.0, 2.0], spread=12.0, start=1, ta=3, tb=5)),
        # catches: the not-grouped counter never moves
        ("fz-the-not-grouped-counter-never-moves", dict(count=24, ed02=0, ee36=0x3FC00000, ee3a=0x41000000, ee88=0, eeac=0x41200000, last=3, lens=[0.5, 2.8125, 0.05, 2.0], marks=[1, 1, 1, 0, 0, 1, 0, 1, 0], spread=0.5, start=1, ta=8, tb=2)),
        # catches: the outer end test is >; the look-ahead's cursor is swapped
        ("fz-the-outer-end-test-is", dict(count=32, ed02=1, ee36=0x3D4CCCCD, ee3a=0x40000000, ee88=0x3F000000, last=8, lens=[2.8125], marks=[1], pts=[[1, 0x41700000, 0x41A00000], [20, 0x41700000, 0x41C80000]], span_vals=[4.0, 5.0, 20.0, 9.0, 1.5, 5.0, 12.0], spread=0.5, start=1, ta=3, tb=2)),
        # catches: the upper gap bound is four, not eight
        ("fz-the-upper-gap-bound-is-four-not-eight", dict(count=15, ed02=0, ee36=0x3F800000, ee3a=0x3C23D70A, eeac=0x461C4000, last=3, lens=[0.5, 0.5, 2.0, 0.01, 5.0], marks=[1], span_vals=[1.5, 5.0, 5.0, 12.0, 2.0], spread=6.0, start=2, ta=8, tb=0)),
        # catches: the mode gate is inverted
        ("fz-the-mode-gate-is-inverted", dict(count=15, ed02=1, ee36=0x40400000, ee3a=0x41000000, ee88=0, last=2, lens=[40.0, 40.0, 0.01], marks=[1, 0, 0, 0, 0, 1, 1, 0, 1, 0], spread=0.5, start=1, ta=2, tb=2)),
        # ---- targeted at the controls the searches could not decide ------
        # the gap exactly on the upper bound, with the lower bound above it
        ("gap-on-high-exact", dict(marks=(1,), spread=8.0, span_vals=(9.0,),
                                   eeac=0x461C4000, ee88=0x3F800000, count=12)),
        # two designs with a long second pass, then one with only a first:
        # the last design's e1 is stale in the original (r2 clear) and
        # measured by the control
        ("last-pass-one-stale", dict(spread=2.0, span_vals=(0.5,), eeac=0x461C4000,
                                     ee88=0x3F800000, count=9,
                                     marks=marks_for(9, {1, 4, 5, 8, 9}))),
        # two not-grouped designs before a group, so the counter of them
        # decides which design the commit starts from
        ("two-long-then-group", dict(spread=2.0, span_vals=(0.5,), eeac=0x461C4000,
                                     ee88=0x3F800000, count=31,
                                     marks=marks_for(31, set(range(1, 9)) | {12, 13, 17, 18}
                                                     | set(range(19, 27)) | {30, 31}))),
        # the first design's own first-pass end counted as its span: the
        # word the control subtracts is the table's untouched H'05DD44 + 4,
        # which the dd seed has to leave at zero for the difference to show
        # two groups of four one-step designs with a two-pass design of
        # two steps each between them: the first group drops into
        # plan_sweep, `next` sets the step word for the design after, the
        # long design is committed from that word (group_commit, the
        # fitter's mode-1 pass walking from it), and the second group
        # drops into plan_sweep from it again -- the only reader of what
        # `next` leaves in w06, twice over, on points that are not a line
        ("two-groups-long-between", dict(count=24,
                                         marks=marks_for(24, set(range(1, 9)) | {10, 12} | set(range(13, 21))),
                                         lens=(0.05, 0.5, 0.625), span_vals=(1.0, 5.0, 1.0),
                                         spread=0.5, pts=ZIGZAG, start=1, last=3, ta=5, tb=0,
                                         ee36=0x3F800000, ee3a=0x447A0000, eeac=0x3F800000)),
        # the same list on a satin run: plan_step walks from the step word
        # instead of the design table, and fit_open keeps the cursor
        # plan_index set from it instead of resetting it from the table, so
        # the long design's commit fits from the word `next` left
        ("two-groups-long-between-satin", dict(count=24, e69e=1,
                                               marks=marks_for(24, set(range(1, 9)) | {10, 12} | set(range(13, 21))),
                                               lens=(0.05, 0.5, 0.625), span_vals=(1.0, 5.0, 1.0),
                                               spread=0.5, pts=ZIGZAG, start=1, last=3, ta=5, tb=0,
                                               ee36=0x3F800000, ee3a=0x447A0000, eeac=0x3F800000)),
        ("first-design-span",  dict(spread=3.0, span_vals=SPANS_RAMP, eeac=0x461C4000,
                                    ee88=0x3F800000, pts=ZIGZAG, count=12, start=1,
                                    lens=(0.05, 3.0), dd=(0,) * 8,
                                    marks=marks_for(12, {2, 3, 4, 5, 7, 11, 12}))),
):
    cases.append({
        "name": "plan_blocks/" + nm,
        "seed": blocks_seed(**kw),
        "original": {"addr": "H'21EE46",
                     "regs": {"er6": "H'%08X" % SW_START},
                     "stack": {"H'0004": "4:H'%08X" % SW_COUNT,
                               "H'0008": "4:H'%08X" % SW_FLAG}},
        "rebuilt": {"symbol": "_plan_blocks",
                    "regs": {"er0": "H'%08X" % SW_START,
                             "er1": "H'%08X" % SW_COUNT,
                             "er2": "H'%08X" % SW_FLAG}},
        "steps": 30000000})

# ---- curve_fit (H'22180A) ---------------------------------------------
# The straight-run segment fitter. Its inputs are the plan tables, the
# block scales, the prev-point words, and a handful of flags; its six
# native callees read more globals still. Cases hand it a short run and
# vary the mode word (f+104) and the geometry. The four out/param pointers
# sit in scratch outside the frame window so the words it leaves there are
# compared.
CF_RUN, CF_SPARE, CF_W14, CF_FLAG = 0x05EF10, 0x05EF14, 0x05EF18, 0x05EF1C


def fit_seed(run=6, ixarg=1, pts=None, eeb4=0x3F800000, eeb8=0x3F800000,
             ee8c=0x3F800000, ecec=0x00000000, ecf0=0x00000000,
             e6a2=0x0000, edf2=0x00000000, spare=2, spans=None, eec4=None,
             **kw):
    sd = seeds(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(CF_RUN, run); w(CF_FLAG, 0); w(CF_SPARE, 0); w(CF_W14, 0)
    l(0x05EEB4, eeb4); l(0x05EEB8, eeb8); l(0x05EE8C, ee8c)
    l(0x05ECEC, ecec); l(0x05ECF0, ecf0)
    w(0x04E6A2, e6a2); l(0x05EDF2, edf2)
    w(0x05ED62, 0); w(0x05ED64, 0); w(0x05ED60, 0)
    w(0x05BE02, 1); w(0x05BE04, 1); w(0x05BE06, 2); w(0x05BE08, spare)

    def decode(step):
        pp = step % 2 or 2
        blk = (step + 1) // 2
        return 8 * blk + 4 * pp
    for k in range(0, 48):
        l(0x04EAFA + 4 * k, 0x46EA6000)
        l(0x050A3A + 4 * k, 0x00000000)
        l(0x059EB6 + 4 * k, fbits(1.0 + k))
    for step, x, y in (pts or []):
        ix = decode(step)
        l(0x04EAFA + ix, x)
        l(0x050A3A + ix, y)
    for step, v in (spans or []):
        l(0x059EB6 + decode(step), v)
    if eec4 is not None:
        l(0x05EEC4, eec4)        # the running mean: the threshold when E6A2 is set
    return sd


def line(n, dx=1.0, dy=0.0):
    return [(s, fbits(s * dx), fbits(s * dy)) for s in range(1, n + 1)]


def arc(n):
    import math
    return [(s, fbits(10.0 * math.cos(s * 0.4)), fbits(10.0 * math.sin(s * 0.4)))
            for s in range(1, n + 1)]


def arc_r(n, step, r):
    import math
    return [(s, fbits(r * math.cos(s * step)), fbits(r * math.sin(s * step)))
            for s in range(1, n + 1)]


# the geometry the random-seed search drew that reached H'22EA74
FZ078 = dict(pts=[(1, 0x3F800000, 0x3F000000), (2, 0x40000000, 0x3F800000),
                  (3, 0x40400000, 0x3FC00000), (4, 0x40800000, 0x40000000),
                  (5, 0x40A00000, 0x40200000), (6, 0x40C00000, 0x40400000),
                  (7, 0x40E00000, 0x4059999A), (8, 0x41000000, 0x40800000),
                  (9, 0x41100000, 0x40900000), (10, 0x41200000, 0x40A00000)],
             run=10, e69e=1, ecec=0x40800000, ecf0=0x40000000, ee8c=0x3F000000,
             eeb4=0x3F800000, eeb8=0x3F000000, spare=2)


for nm, ixarg, mode, kw in (
        ("plain",          1, 0, dict(pts=line(6))),
        ("mode-one",       1, 1, dict(pts=line(6))),
        ("short-run",      1, 0, dict(run=2, pts=line(2))),
        ("long-run",       1, 0, dict(run=12, pts=line(12))),
        ("curved",         1, 0, dict(pts=arc(6))),
        ("curved-mode",    1, 1, dict(pts=arc(6))),
        ("start-mid",      3, 0, dict(pts=line(8))),
        ("scaled",         1, 0, dict(pts=line(6), eeb4=0x40000000,
                                      eeb8=0x3F000000)),
        ("prev-seeded",    1, 0, dict(pts=line(6), ecec=0x40800000,
                                      ecf0=0x40000000)),
        ("e6a2-mean",      1, 0, dict(pts=line(6), e6a2=0x0001,
                                      edf2=0x40000000)),
        ("run-past-plan",  1, 0, dict(run=20, pts=line(4))),
        ("spans-live",     1, 0, dict(pts=arc(6), spans=[(s, fbits(1.0 + s))
                                                         for s in range(1, 7)])),
        # ---- with H'04E69E set, which is how plan_arm's sweep arm really
        # reaches this: plan_step then goes STRAIGHT ON instead of reading
        # the two-pass table (all zero here, which ended every case above at
        # its first step), so the refinement runs on real geometry. The
        # random-seed search that found the interpolation reading the wrong
        # frame slots started from these shapes.
        ("straight-e69e",       1, 0, dict(pts=line(6), e69e=1)),
        ("straight-e69e-mean",  1, 0, dict(pts=line(6), e69e=1, e6a2=1)),
        ("straight-e69e-mode",  1, 1, dict(pts=line(6), e69e=1)),
        ("straight-arc-e69e",   1, 0, dict(pts=arc(8), run=8, e69e=1)),
        ("straight-arc-mean",   1, 0, dict(pts=arc(11), run=11, e69e=1, e6a2=1,
                                           ecec=0x40800000, ecf0=0x40000000,
                                           edf2=0x40800000, ee8c=0x3F000000,
                                           eeb8=0x3F000000, spare=3)),
        ("straight-diag-scaled", 1, 0, dict(run=10, pts=line(8, 1.0, -1.0), e69e=1,
                                            e7da=0, ecec=0x40800000, ee8c=0x40000000,
                                            eeb4=0x40000000, eeb8=0x3F000000, spare=1)),
        ("straight-walk-e69e",  2, 0, dict(run=9, e69e=1, e6a2=1, spare=2,
                                           pts=[(1, fbits(1.0), fbits(2.0)), (2, fbits(2.0), fbits(2.0)),
                                                (3, fbits(5.0), fbits(1.0)), (4, fbits(5.0), fbits(4.0)),
                                                (5, fbits(8.0), fbits(4.0)), (6, fbits(7.0), fbits(7.0)),
                                                (7, fbits(9.0), fbits(9.0)), (8, fbits(12.0), fbits(9.0)),
                                                (9, fbits(12.0), fbits(12.0))])),
        # ---- targeted at the controls the searches could not decide ------
        # H'05EDF2 exactly on and just over 1.0, over the geometry that
        # reached H'22EA74; the mean at H'05EEC4 seeded so the refinement's
        # loop-back bound has something between 0.09 and 0.5 to measure
        # (H'04E6A2 set is what makes the mean the threshold)
        ("edf2-exactly-one",   2, 0, dict(FZ078, edf2=0x3F800000)),
        ("edf2-just-over",     2, 0, dict(FZ078, edf2=0x3F800001)),
        ("ring-arc-mean-0",    1, 0, dict(run=14, pts=arc_r(14, 0.4, 10.0), e69e=1, e6a2=1, eec4=0x3E99999A)),
        ("ring-arc-mean-1",    1, 0, dict(run=14, pts=arc_r(14, 0.8, 6.0), e69e=1, e6a2=1, eec4=0x3E99999A)),
        ("ring-arc-mean-2",    1, 0, dict(run=14, pts=arc_r(14, 0.25, 20.0), e69e=1, e6a2=1, eec4=0x3E99999A)),
        ("ring-arc-mean-3",    1, 0, dict(run=14, pts=arc_r(14, 1.2, 4.0), e69e=1, e6a2=1, eec4=0x3E99999A)),
        ("ring-arc-0",         1, 0, dict(run=14, pts=arc_r(14, 0.4, 10.0), e69e=1)),
        ("ring-arc-1",         1, 0, dict(run=14, pts=arc_r(14, 0.8, 6.0), e69e=1)),
        ("loopback-mean-low",  1, 0, dict(run=8, pts=arc_r(8, 0.6, 8.0), e69e=1, e6a2=1, eec4=0x3D4CCCCD)),
        ("loopback-mean-mid",  1, 0, dict(run=8, pts=arc_r(8, 0.6, 8.0), e69e=1, e6a2=1, eec4=0x3E99999A)),
        ("loopback-mean-half", 1, 0, dict(run=8, pts=arc_r(8, 0.6, 8.0), e69e=1, e6a2=1, eec4=0x3F000000)),
        ("loopback-mean-one",  1, 0, dict(run=8, pts=arc_r(8, 0.6, 8.0), e69e=1, e6a2=1, eec4=0x3F800000)),
        # ---- from the random-seed search: named for the control each
        # caught, with the seed as the search drew it
        # catches: the 22EA74 gate uses > not <
        ("fz-the-22ea74-gate-uses-not", 2, 0, dict(e69e=1, e6a2=0, ecec=0x40800000, ecf0=0x40000000, edf2=0x40800000, ee8c=0x3F000000, eeb4=0x3F800000, eeb8=0x3F000000, pts=[[1, 0x3F800000, 0x3F000000], [2, 0x40000000, 0x3F800000], [3, 0x40400000, 0x3FC00000], [4, 0x40800000, 0x40000000], [5, 0x40A00000, 0x40200000], [6, 0x40C00000, 0x40400000]], run=6, spans=[[1, 0x3D4CCCCD], [2, 0x3F800000], [3, 0x41100000], [4, 0x3D4CCCCD], [5, 0x40000000], [6, 0x3F000000]], spare=2)),
        # catches: the commit slot 02 comes from the wrong place; the advance NOWHERE test is >=; the first offset uses the second point; the max-pick is a min-pick; the interpolation numerator uses the wrong span; the two offsets write the same slot; the two axis scales are swapped in advance; the interpolation is inverted
        ("fz-the-commit-slot-02-comes-from-the-wrong-", 1, 0, dict(e69e=1, e6a2=0, ecec=0, ecf0=0, edf2=0x3F800000, ee8c=0x40000000, eeb4=0x3F000000, eeb8=0x40000000, pts=[[1, 0x409CCF87, 0x3F7E4BF7], [2, 0x40935EA9, 0x3FF93A4D], [3, 0x40840DBF, 0x4034AF83], [4, 0x405EF237, 0x40658DD0], [5, 0x402CE591, 0x4086A2A7], [6, 0x3FE7E8B2, 0x40952052], [7, 0x3F598ED5, 0x409DAC05], [8, 0xBE158066, 0x409FEE89], [9, 0xBF9168CB, 0x409BD0CD], [10, 0xC0052AC0, 0x40917CD3], [11, 0xC03C5203, 0x40815C03]], run=13, spare=3)),
        # catches: the ring wrap tests four
        ("fz-the-ring-wrap-tests-four", 1, 0, dict(e69e=1, e6a2=0, e7da=0, ecec=0x40800000, ecf0=0, edf2=0, ee8c=0x40000000, eeb4=0x40000000, eeb8=0x3F000000, pts=[[1, 0x3F800000, 0xBF800000], [2, 0x40000000, 0xC0000000], [3, 0x40400000, 0xC0400000], [4, 0x40800000, 0xC0800000], [5, 0x40A00000, 0xC0A00000], [6, 0x40C00000, 0xC0C00000], [7, 0x40E00000, 0xC0E00000], [8, 0x41000000, 0xC1000000]], run=10, spare=1)),
):
    cases.append({
        "name": "curve_fit/" + nm,
        "seed": fit_seed(run=kw.pop("run", 6), ixarg=ixarg, **kw),
        "original": {"addr": "H'22180A",
                     "regs": {"er6": "H'%08X" % ixarg},
                     "stack": {"H'0004": "4:H'%08X" % CF_RUN,
                               "H'0008": "4:H'%08X" % CF_SPARE,
                               "H'000C": "4:H'%08X" % CF_W14,
                               "H'0010": "4:H'%08X" % CF_FLAG,
                               "H'0014": "2:H'%04X" % mode}},
        "rebuilt": {"symbol": "_curve_fit",
                    "regs": {"er0": "H'%08X" % ixarg,
                             "er1": "H'%08X" % CF_RUN,
                             "er2": "H'%08X" % CF_SPARE},
                    # a sixteen-bit argument on GCC's stack sits in the LOW
                    # HALF of a four-byte slot: as "2:" this put the word two
                    # bytes short of where the C reads it, and every direct
                    # case ran the C with mode zero -- which is why the mode
                    # arm's controls could only be caught through group_commit
                    "stack": {"H'0004": "4:H'%08X" % CF_W14,
                              "H'0008": "4:H'%08X" % CF_FLAG,
                              "H'000C": "4:H'0000%04X" % mode}},
        "steps": 40000000})

# ---- narrow_fit (H'22C32C) --------------------------------------------
# The narrow arm's curl classifier. plan_sweep reaches it, but only ever
# with the cursor-indexed ratio/coordinate tables cleared, so the sweep
# cases exercise its tail and nothing of the classification. These call it
# directly on real ratio and coordinate profiles: it walks the cursor
# H'05BE04 from *w10 to w1E over the ratio table H'059EB6 (longwords at
# 8*block + 4*pass, pass 1 or 2) and the point tables H'04EAFA / H'050A3A on
# the same index, filling the scale table H'058F1A and the flag table
# H'05874C, and leaves a reason word through *w12 (3/2/1/FFFF) and a step
# index through *w04. The four caller words sit in the H'05EF00 scratch,
# outside the frame window, so *w04 / *w12 are compared.
NF_W10, NF_W04, NF_W12, NF_CNT = 0x05EF00, 0x05EF04, 0x05EF08, 0x05EF0C


def curl_seed(start=1, count=16, w1e=8, f0c=0x3DCCCCCD, f08=0x3DCCCCCD,
              ee3a=0x3F000000, ee46=0x3E490FDB, ratios=(), coords=(),
              be04=0x0000, ee72=0x00000000, **kw):
    sd = seeds(e7d2=0x40C90FDA, **kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(NF_W10, start); w(NF_CNT, count); w(NF_W04, 0); w(NF_W12, 0x5A5A)
    l(0x05EE3A, ee3a); l(0x05EE46, ee46)
    w(0x05BE04, be04); l(0x05EE72, ee72)
    # poison the scale and flag tables the second pass fills, so every write
    # it makes is visible rather than landing on the value already there
    for x in range(0, 22):
        l(0x058F1A + 4 * x, 0x5A5A5A5A)
        w(0x05874C + 2 * x, 0x5A5A)
    # clear the three cursor-indexed tables over the reachable span, plus
    # one block below the start (the routine looks one back), then fill
    for blk in range(0, 20):
        for ps in (1, 2):
            l(0x059EB6 + 8 * blk + 4 * ps, 0)
            l(0x04EAFA + 8 * blk + 4 * ps, 0)
            l(0x050A3A + 8 * blk + 4 * ps, 0)
    for blk, ps, v in ratios:
        l(0x059EB6 + 8 * blk + 4 * ps, v)
    for blk, ps, x, y in coords:
        l(0x04EAFA + 8 * blk + 4 * ps, x)
        l(0x050A3A + 8 * blk + 4 * ps, y)
    return sd


def _ramp(n, a1, a2, step1=0.0, step2=0.0):
    """ratio table: pass 1 starts at a1, pass 2 at a2, each +step per block"""
    out = []
    for blk in range(0, n + 2):
        out.append((blk, 1, fbits(a1 + step1 * blk)))
        out.append((blk, 2, fbits(a2 + step2 * blk)))
    return out


def _corner(n, base, at, jump):
    """flat ratios that jump on one pass at block `at`"""
    out = []
    for blk in range(0, n + 2):
        v1 = base + (jump if blk >= at else 0.0)
        out.append((blk, 1, fbits(v1)))
        out.append((blk, 2, fbits(base)))
    return out


def _pts(n, dx1=1.0, dy1=0.0, dx2=1.0, dy2=0.3, curve=0.0):
    import math
    out = []
    for blk in range(0, n + 2):
        cx = curve * blk * blk
        out.append((blk, 1, fbits(blk * dx1), fbits(blk * dy1 + cx)))
        out.append((blk, 2, fbits(blk * dx2), fbits(blk * dy2 + cx)))
    return out


def _dip(n, base=1.0, at=4, depth=0.5, pass2=True, hi=1.0):
    """flat ratios with a downward dip on one pass at block `at` -- the shape
    the first-pass divergence scan is actually looking for (a value that
    falls below 0.95x the running one and below the block after it)."""
    dp, fp = (2, 1) if pass2 else (1, 2)
    out = []
    for blk in range(0, n + 2):
        out.append((blk, dp, fbits(base * depth if blk == at else base)))
        out.append((blk, fp, fbits(hi)))
    return out


def _dips(n, base=1.0, ats=(4,), depth=0.5):
    """several dips on pass 2, so a sharper one can sit behind a shallower"""
    out = []
    for blk in range(0, n + 2):
        v = base
        for k, a in enumerate(ats):
            if blk == a:
                v = base * (depth ** (k + 1))
        out.append((blk, 2, fbits(v)))
        out.append((blk, 1, fbits(base)))
    return out


def _prof(n, base=1.0, dips=()):
    """flat `base` on both passes, with explicit (block, pass, value) dips --
    the general shape, so a case can dip both rails and put a sharper dip
    behind a shallower one."""
    over = {(blk, ps): v for blk, ps, v in dips}
    out = []
    for blk in range(0, n + 2):
        for ps in (1, 2):
            out.append((blk, ps, fbits(over.get((blk, ps), base))))
    return out


def _fold(n, turn=6):
    """coordinates that march out then fold back toward the anchor on the e1
    rail while the r0 rail keeps going -- what makes the anchor distance
    shrink under the consecutive-point distance (reason 2)."""
    out = []
    for blk in range(0, n + 2):
        e = blk if blk <= turn else 2 * turn - blk        # out then back
        out.append((blk, 2, fbits(float(e)), fbits(0.0)))  # e1 rail folds
        out.append((blk, 1, fbits(float(blk)), fbits(3.0)))  # r0 rail runs
    return out


def _swap_prof(n, B=5, e1pass=1):
    """e1 rail gently declining (never dropping >5% a block, so it does not
    self-diverge) with a small up-notch at B+1, while the r0 rail is flat
    with a sharp dip at B. The r0 divergence at B then confirms against the
    low e1 value -- the both-rail corner that reaches the role swap with
    e1 == 1."""
    r0pass = 2 if e1pass == 1 else 1
    out = []
    for blk in range(0, n + 2):
        e1v = 1.0 - 0.02 * blk
        if blk == B + 1:
            e1v = 1.0 - 0.02 * (B - 1)          # notch back up above B
        r0v = 0.4 if blk == B else 1.0
        out.append((blk, e1pass, fbits(e1v)))
        out.append((blk, r0pass, fbits(r0v)))
    return out


def _e1const(n, e1pass=2, ax=5.0, ay=5.0, dr=1.0):
    """the e1 rail pinned to one point while the r0 rail runs -- so the
    anchor distance stays zero and the consecutive-point distance does not,
    which is what drives reason 2."""
    r0pass = 1 if e1pass == 2 else 2
    out = []
    for blk in range(0, n + 2):
        out.append((blk, e1pass, fbits(ax), fbits(ay)))
        out.append((blk, r0pass, fbits(blk * dr), fbits(0.0)))
    return out


def _arc(n, r=10.0, th=0.35, off=1.0):
    import math
    out = []
    for blk in range(0, n + 2):
        a = blk * th
        out.append((blk, 1, fbits(r * math.cos(a)), fbits(r * math.sin(a))))
        out.append((blk, 2, fbits((r + off) * math.cos(a)),
                    fbits((r + off) * math.sin(a))))
    return out


for nm, kw in (
        ("line-smooth",   dict(ratios=_ramp(8, 1.0, 1.0), coords=_pts(8))),
        ("line-long",     dict(w1e=14, count=30, ratios=_ramp(14, 1.0, 1.0),
                               coords=_pts(14))),
        ("line-short",    dict(w1e=3, count=8, ratios=_ramp(3, 1.0, 1.0),
                               coords=_pts(3))),
        ("ramp-up",       dict(ratios=_ramp(8, 1.0, 1.0, 0.05, 0.05),
                               coords=_pts(8))),
        ("ramp-split",    dict(ratios=_ramp(8, 1.0, 1.2, 0.02, -0.02),
                               coords=_pts(8))),
        ("corner-p1",     dict(ratios=_corner(8, 1.0, 4, 0.6),
                               coords=_pts(8))),
        ("corner-early",  dict(ratios=_corner(8, 1.0, 2, 0.8),
                               coords=_pts(8))),
        ("corner-late",   dict(w1e=12, count=26, ratios=_corner(12, 1.0, 9, 0.7),
                               coords=_pts(12))),
        ("arc-gentle",    dict(ratios=_ramp(8, 1.0, 1.0), coords=_arc(8, th=0.2))),
        ("arc-sharp",     dict(ratios=_ramp(8, 1.0, 1.0), coords=_arc(8, th=0.6))),
        ("arc-long",      dict(w1e=14, count=30, ratios=_ramp(14, 1.0, 1.0),
                               coords=_arc(14, th=0.3))),
        ("shrink",        dict(coords=_pts(8, dx1=1.0, dx2=1.0, dy2=0.0,
                                           curve=0.0),
                               ratios=_ramp(8, 1.0, 1.0))),
        ("swap-order",    dict(f0c=0x3F400000, f08=0x3DCCCCCD,
                               ratios=_ramp(8, 1.0, 1.2), coords=_pts(8))),
        ("gate-both-big", dict(f0c=0x3F800000, f08=0x3F800000,
                               ratios=_ramp(8, 1.0, 1.0), coords=_pts(8))),
        ("start-mid",     dict(start=4, w1e=12, count=26,
                               ratios=_ramp(12, 1.0, 1.0), coords=_pts(12))),
        ("count-odd",     dict(count=15, ratios=_ramp(8, 1.0, 1.0),
                               coords=_pts(8))),
        ("cursor-preset", dict(be04=0x0003, ratios=_ramp(8, 1.0, 1.0),
                               coords=_pts(8))),
        ("angle-band-wide", dict(ee46=0x3F490FDB, ratios=_ramp(8, 1.0, 1.0),
                                 coords=_arc(8, th=0.5))),
        ("f-equal-edge",  dict(f0c=0x3F000000, f08=0x3F000000,
                               ratios=_ramp(8, 1.0, 1.0), coords=_pts(8))),
        ("ratios-live",   dict(w1e=10, count=22,
                               ratios=_ramp(10, 0.8, 1.1, 0.03, 0.01),
                               coords=_arc(10, th=0.25))),
        # ---- profiles that actually diverge (dip on pass 2) so the second
        # pass runs, points get accepted, and the tables get filled --------
        ("dip-mid",       dict(w1e=10, count=22, ratios=_dip(10, at=5),
                               coords=_pts(10))),
        ("dip-early",     dict(w1e=10, count=22, ratios=_dip(10, at=2),
                               coords=_pts(10))),
        ("dip-late",      dict(w1e=12, count=26, ratios=_dip(12, at=9),
                               coords=_pts(12))),
        ("dip-deep",      dict(w1e=10, count=22, ratios=_dip(10, at=5,
                               depth=0.2), coords=_pts(10))),
        ("dip-shallow",   dict(w1e=10, count=22, ratios=_dip(10, at=5,
                               depth=0.9), coords=_pts(10))),
        ("dip-pass1",     dict(w1e=10, count=22, ratios=_dip(10, at=5,
                               pass2=False), f0c=0x3F400000, f08=0x3DCCCCCD,
                               coords=_pts(10))),
        ("dip-arc",       dict(w1e=10, count=22, ratios=_dip(10, at=5),
                               coords=_arc(10, th=0.3))),
        ("dip-arc-sharp", dict(w1e=10, count=22, ratios=_dip(10, at=5),
                               coords=_arc(10, th=0.55))),
        ("dip-fold",      dict(w1e=10, count=22, ratios=_dip(10, at=6),
                               coords=_pts(10, dx1=1.0, dx2=-0.4, dy2=0.2))),
        ("dip-two",       dict(w1e=12, count=26, ratios=_dips(12, ats=(4, 8)),
                               coords=_pts(12))),
        ("dip-two-deep",  dict(w1e=12, count=26,
                               ratios=_dips(12, ats=(4, 8), depth=0.35),
                               coords=_pts(12))),
        ("dip-behind",    dict(w1e=12, count=26,
                               ratios=_dips(12, ats=(7, 3), depth=0.4),
                               coords=_pts(12))),
        ("dip-long",      dict(w1e=16, count=34, ratios=_dip(16, at=8),
                               coords=_arc(16, th=0.2))),
        ("dip-band",      dict(w1e=10, count=22, ratios=_dip(10, at=5),
                               ee46=0x3F490FDB, coords=_arc(10, th=0.5))),
        # ---- both rails dipping, so the confirm step and the back-scan see
        # a divergence on the OTHER pass too (the role swap and reason 3) ---
        ("both-dip",      dict(w1e=12, count=26, coords=_pts(12),
                               ratios=_prof(12, dips=(
                                   (5, 2, 0.5), (4, 1, 0.5))))),
        ("both-dip-adj",  dict(w1e=12, count=26, coords=_pts(12),
                               ratios=_prof(12, dips=(
                                   (6, 2, 0.4), (5, 1, 0.4), (6, 1, 0.6))))),
        ("both-dip-deep", dict(w1e=12, count=26, coords=_pts(12),
                               ratios=_prof(12, dips=(
                                   (6, 2, 0.2), (5, 1, 0.2))))),
        ("behind-sharp",  dict(w1e=14, count=30, coords=_pts(14),
                               ratios=_prof(14, dips=(
                                   (9, 2, 0.6), (8, 2, 0.55),
                                   (4, 1, 0.3), (9, 1, 0.5))))),
        ("behind-two",    dict(w1e=14, count=30, coords=_arc(14, th=0.15),
                               ratios=_prof(14, dips=(
                                   (10, 2, 0.5), (6, 1, 0.35),
                                   (10, 1, 0.6), (3, 2, 0.4))))),
        # ---- folding geometry: the anchor distance shrinks under the
        # consecutive-point distance (reason 2, and its minimum-run guard) --
        ("fold-mid",      dict(w1e=12, count=26, coords=_fold(12, turn=6),
                               ratios=_prof(12, dips=((6, 2, 0.5),)))),
        ("fold-late",     dict(w1e=14, count=30, coords=_fold(14, turn=9),
                               ratios=_prof(14, dips=((9, 2, 0.5),)))),
        ("fold-early",    dict(w1e=10, count=22, coords=_fold(10, turn=3),
                               ratios=_prof(10, dips=((3, 2, 0.5),)))),
        ("fold-both",     dict(w1e=12, count=26, coords=_fold(12, turn=7),
                               ratios=_prof(12, dips=(
                                   (7, 2, 0.5), (6, 1, 0.5))))),
        # ---- the role swap reached with e1 == 1 (f0C > f08 at the gate),
        # both rails dipping so the confirm step swaps ---------------------
        ("swap-e1-one",   dict(w1e=12, count=26, f0c=0x3F400000,
                               f08=0x3DCCCCCD, coords=_pts(12),
                               ratios=_prof(12, dips=(
                                   (5, 1, 0.5), (4, 2, 0.5))))),
        ("swap-e1-one-b", dict(w1e=12, count=26, f0c=0x3F400000,
                               f08=0x3DCCCCCD, coords=_arc(12, th=0.15),
                               ratios=_prof(12, dips=(
                                   (6, 1, 0.4), (5, 2, 0.4), (6, 2, 0.6))))),
        # ---- the e1 rail pinned, so the anchor distance is zero: reason 2
        # when the run is long enough, its minimum-run guard when it is not -
        ("pin-long",      dict(w1e=12, count=26, coords=_e1const(12),
                               ratios=_prof(12, dips=((7, 2, 0.5),)))),
        ("pin-longer",    dict(w1e=14, count=30, coords=_e1const(14),
                               ratios=_prof(14, dips=((9, 2, 0.5),)))),
        ("pin-short",     dict(w1e=8, count=18, coords=_e1const(8),
                               ratios=_prof(8, dips=((3, 2, 0.5),)))),
        ("pin-mid",       dict(w1e=10, count=22, coords=_e1const(10),
                               ratios=_prof(10, dips=((5, 2, 0.5),)))),
        # reason 2 actually written (=2): the pinned rail with the run
        # starting far enough in that BE04 - r1 >= 5 at the test -----------
        ("pin-start5",    dict(start=5, w1e=13, count=28, coords=_e1const(13),
                               ratios=_prof(13, dips=((8, 2, 0.5),)))),
        ("pin-start6",    dict(start=6, w1e=14, count=30, coords=_e1const(14),
                               ratios=_prof(14, dips=((9, 2, 0.5),)))),
        # the role swap reached with e1 == 1 by a both-rail corner where the
        # r0 rail diverges and confirms against the low e1 rail ------------
        ("swap-corner",   dict(w1e=12, count=26, f0c=0x3F400000,
                               f08=0x3DCCCCCD, coords=_pts(12),
                               ratios=_swap_prof(12, B=5))),
        ("swap-corner-b", dict(w1e=14, count=30, f0c=0x3F400000,
                               f08=0x3DCCCCCD, coords=_arc(14, th=0.12),
                               ratios=_swap_prof(14, B=7))),
):
    cases.append({
        "name": "narrow_fit/" + nm,
        "seed": curl_seed(**kw),
        "original": {"addr": "H'22C32C",
                     "regs": {"er6": "H'%08X" % NF_W10},
                     "stack": {"H'0004": "2:H'%04X" % kw.get("w1e", 8),
                               "H'0006": "4:H'%08X" % kw.get("f0c", 0x3DCCCCCD),
                               "H'000A": "4:H'%08X" % kw.get("f08", 0x3DCCCCCD),
                               "H'000E": "4:H'%08X" % NF_W04,
                               "H'0012": "4:H'%08X" % NF_W12,
                               "H'0016": "4:H'%08X" % NF_CNT}},
        "rebuilt": {"symbol": "_narrow_fit",
                    "regs": {"er0": "H'%08X" % NF_W10,
                             "er1": "H'%08X" % kw.get("w1e", 8),
                             "er2": "H'%08X" % kw.get("f0c", 0x3DCCCCCD)},
                    "stack": {"H'0004": "4:H'%08X" % kw.get("f08", 0x3DCCCCCD),
                              "H'0008": "4:H'%08X" % NF_W04,
                              "H'000C": "4:H'%08X" % NF_W12,
                              "H'0010": "4:H'%08X" % NF_CNT}},
        "steps": 40000000})

# ---- group_commit (H'21E7EA) ------------------------------------------
# plan_blocks reaches it, but only ever with the design-index state H'05ED24
# at 0, so the ED24 == 1 arm (two consecutive long designs) and the argmax
# tie-break never fire from the block suite. These call it directly on a
# hand-built design table at H'05DD44 (three words a record at +0/+2/+4,
# indexed by 4*index) and vary that state. The five caller words sit in the
# H'05EF20 scratch, outside the frame window; curve_fit runs for real on
# both sides, so whatever the seed makes it do, the two agree.
GC_W06, GC_CNT, GC_W04 = 0x05EF20, 0x05EF24, 0x05EF28
GC_END, GC_FLAG = 0x05EF2C, 0x05EF30


def group_seed(ed24=0, words=None, start=1, end=6, run=6, ixarg=1, flag=0,
               ed04=0x3F000000, coords=None, **kw):
    sd = seeds(be04=ixarg, **kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    # the design table: a flat run of boundary words. DD46(k)=word[2k+1],
    # DD48(k)=word[2k+2], so word[2k+2]-word[2k+1] is design k's second-rail
    # length -- the value the scans test.
    if words is None:
        words = [0, 1, 4, 5, 8, 9, 12, 13, 16, 17, 20, 21, 24, 25, 28, 29, 32]
    for j, v in enumerate(words):
        w(0x05DD44 + 2 * j, v)
    w(0x05ED24, ed24)
    w(0x05ECEA, end)
    l(0x05ED04, ed04)
    l(0x05ED08, 0)
    l(0x05ED0C, 0)
    # the point tables the turn scan and curve_fit read, as a ramp
    for i in range(0, 96):
        l(0x04EAFA + 4 * i, fbits(float(i)))
        l(0x050A3A + 4 * i, fbits(0.0))
        l(0x059EB6 + 4 * i, 0x40000000 + 4 * i)
    for i, x, y in (coords or []):
        l(0x04EAFA + 4 * i, x)
        l(0x050A3A + 4 * i, y)
    # a few scalars curve_fit's mode arm leans on
    l(0x05EE8C, 0x3F800000)
    l(0x05EEC4, 0)
    l(0x05EEB4, 0x3F800000)
    l(0x05EEB8, 0x3F800000)
    # the five caller words
    w(GC_W06, ixarg)
    w(GC_CNT, run)
    w(GC_W04, start)
    w(GC_END, end)
    w(GC_FLAG, flag)
    return sd


def _boundaries(diffs, gap=1):
    """word chain for designs whose second-rail lengths are `diffs`; each
    first rail is `gap` long."""
    words = [0]
    for d in diffs:
        words.append(words[-1] + gap)      # DD46(k)
        words.append(words[-1] + d)        # DD48(k) = DD44(k+1)
    return words


for nm, kw in (
        ("scan-plain",   dict(ed24=0)),
        ("scan-short",   dict(ed24=0, end=3)),
        ("scan-long",    dict(ed24=0, end=10)),
        ("two-long",     dict(ed24=1, words=_boundaries([3, 3, 3, 3, 3, 3]))),
        ("two-long-mid", dict(ed24=1,
                              words=_boundaries([1, 3, 3, 1, 3, 3, 3]))),
        ("two-long-late", dict(ed24=1, end=9,
                               words=_boundaries([1, 1, 3, 1, 3, 3, 3, 3]))),
        ("two-long-none", dict(ed24=1, words=_boundaries([1, 1, 1, 1, 1]))),
        ("tie-max",      dict(ed24=0, words=_boundaries([2, 5, 5, 2, 3]))),
        ("tie-all",      dict(ed24=0, words=_boundaries([4, 4, 4, 4, 4]))),
        ("tie-late",     dict(ed24=0, end=8,
                              words=_boundaries([2, 3, 6, 6, 6, 2, 3]))),
        ("max-first",    dict(ed24=0, words=_boundaries([7, 2, 2, 2, 2]))),
        ("max-last",     dict(ed24=0, words=_boundaries([2, 2, 2, 2, 7]))),
        ("flag-neg",     dict(ed24=0, flag=0xFFFF)),
        ("start-two",    dict(ed24=0, start=2)),
        ("end-at-ecea",  dict(ed24=0, end=5)),
        ("turn-arc",     dict(ed24=0, coords=[(i, fbits(10.0 *
                              __import__('math').cos(i * 0.3)),
                              fbits(10.0 * __import__('math').sin(i * 0.3)))
                              for i in range(0, 40)])),
        ("run-long",     dict(ed24=0, run=12)),
        ("ratio-preset", dict(ed24=0, ed04=0x40000000)),
        # a second rail of exactly two: diff == 2 passes the >= 2 test but
        # not a >= 3 one, so it separates the two-long boundary
        ("two-long-2",   dict(ed24=1, words=_boundaries([2, 2, 2, 2, 2]))),
        ("two-long-2mid", dict(ed24=1,
                               words=_boundaries([2, 1, 2, 2, 1, 2, 2]))),
        ("two-long-2late", dict(ed24=1, end=9,
                                words=_boundaries([1, 2, 1, 2, 2, 2, 2, 2]))),
        # tied maxima whose two designs sit in different point-table regions
        # and carry different curvature, so which one the argmax keeps flips
        # the join and shows
        ("tie-spike-early", dict(ed24=0, end=8,
                                 words=_boundaries([5, 2, 2, 5, 2, 2, 2]),
                                 coords=[(3, fbits(0.0), fbits(9.0)),
                                         (4, fbits(0.0), fbits(-9.0))])),
        ("tie-spike-late", dict(ed24=0, end=8,
                                words=_boundaries([2, 2, 5, 2, 2, 5, 2]),
                                coords=[(11, fbits(0.0), fbits(9.0)),
                                        (12, fbits(0.0), fbits(-9.0))])),
        ("tie-two",      dict(ed24=0, end=6,
                              words=_boundaries([3, 6, 3, 6, 3]),
                              coords=[(4, fbits(2.0), fbits(8.0)),
                                      (10, fbits(8.0), fbits(2.0))])),
        # the tie-two layout ties the max second rail at designs 1 and 3;
        # their DD46/DD48 boundaries map (via plan_index -> 8*block+4*pass)
        # to point slots 7/13 and 18/24. Spiking those with opposite
        # curvature makes the argmax's first-vs-last choice flip the join.
        ("tie-flip",     dict(ed24=0, end=6,
                              words=_boundaries([3, 6, 3, 6, 3]),
                              coords=[(7, fbits(0.0), fbits(40.0)),
                                      (13, fbits(0.0), fbits(-40.0)),
                                      (18, fbits(0.0), fbits(-40.0)),
                                      (24, fbits(0.0), fbits(40.0))])),
        ("tie-flip-b",   dict(ed24=0, end=6,
                              words=_boundaries([3, 6, 3, 6, 3]),
                              coords=[(7, fbits(30.0), fbits(5.0)),
                                      (13, fbits(-30.0), fbits(5.0)),
                                      (18, fbits(-30.0), fbits(-5.0)),
                                      (24, fbits(30.0), fbits(-5.0))])),
):
    cases.append({
        "name": "group_commit/" + nm,
        "seed": group_seed(**kw),
        "original": {"addr": "H'21E7EA",
                     "regs": {"er6": "H'%08X" % GC_W06},
                     "stack": {"H'0004": "4:H'%08X" % GC_CNT,
                               "H'0008": "4:H'%08X" % GC_W04,
                               "H'000C": "4:H'%08X" % GC_END,
                               "H'0010": "4:H'%08X" % GC_FLAG}},
        "rebuilt": {"symbol": "_group_commit",
                    "regs": {"er0": "H'%08X" % GC_W06,
                             "er1": "H'%08X" % GC_CNT,
                             "er2": "H'%08X" % GC_W04},
                    "stack": {"H'0004": "4:H'%08X" % GC_END,
                              "H'0008": "4:H'%08X" % GC_FLAG}},
        "steps": 40000000})

# ---- join_offsets (H'2278B4) ------------------------------------------
# group_commit's long-run emit. It reaches it, but the two ratios it writes
# to H'05ED08 / H'05ED0C are overwritten by group_commit's own tail before
# they are compared, so only rail 1's join (through the swap) and never the
# failure flag or the flush is exercised from there. These call it directly,
# with the two ratio pointers and the flag in scratch so all three are
# compared. cursor_advance is self-contained (it fails when a rail's block
# index walks down to zero), which is what the failure cases lean on.
JO_ED08, JO_ED0C, JO_FLAG = 0x05EF20, 0x05EF24, 0x05EF28


def join_seed(runlen=8, pass1=1, block1=6, pass2=2, block2=6,
              span=0x40000000, ed04=0x3F800000, curve1=0.0, curve2=0.0,
              coords=None, **kw):
    sd = seeds(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    l(0x05ED04, ed04)
    w(JO_FLAG, 0x5A5A)
    l(JO_ED08, 0x5A5A5A5A)
    l(JO_ED0C, 0x5A5A5A5A)
    # the span table and the two point tables, indexed by 8*block + 4*pass.
    # pass 1 gets curve1's bow, pass 2 curve2's, so each rail's offset comes
    # out where the case wants it.
    for blk in range(0, 20):
        for ps in (1, 2):
            idx = 8 * blk + 4 * ps
            l(0x00059EB6 + idx, span)
            cx = (curve1 if ps == 1 else curve2)
            l(0x0004EAFA + idx, fbits(float(blk)))
            l(0x00050A3A + idx, fbits(cx * blk * blk))
    for blk, ps, x, y in (coords or []):
        idx = 8 * blk + 4 * ps
        l(0x0004EAFA + idx, x)
        l(0x00050A3A + idx, y)
    return sd


for nm, kw in (
        ("straight",      dict()),
        ("bow-rail1",     dict(curve1=0.3)),
        ("bow-rail2",     dict(curve2=0.3)),
        ("bow-both",      dict(curve1=0.3, curve2=-0.2)),
        ("bow-deep",      dict(curve1=0.6, curve2=0.5)),
        ("run-short",     dict(runlen=4)),
        ("run-long",      dict(runlen=14, block1=12, block2=12)),
        ("start-pass2",   dict(pass1=2, pass2=1)),
        ("blocks-apart",  dict(block1=8, block2=5, curve1=0.3)),
        # the span sits below 0.9*ED04, so the loop never settles and walks
        # each rail's block down to zero -- the failure flag
        ("fail-lowspan",  dict(span=0x3E800000, block1=3, block2=3)),
        ("fail-tinyblock", dict(block1=1, block2=1, span=0x3E000000)),
        ("fail-longrun",  dict(runlen=20, span=0x3D000000, block1=4,
                               block2=4)),
        # span just at / just under the 0.9*ED04 edge
        ("span-edge",     dict(span=0x3F666666, ed04=0x3F800000)),
        ("span-under",    dict(span=0x3F633333, ed04=0x3F800000, block1=10,
                               block2=10)),
        ("ed04-scaled",   dict(ed04=0x40000000, span=0x40000000, curve1=0.3)),
):
    cases.append({
        "name": "join_offsets/" + nm,
        "seed": join_seed(**kw),
        "original": {"addr": "H'2278B4",
                     "regs": {"er6": "H'%08X" % kw.get("runlen", 8)},
                     "stack": {"H'0004": "2:H'%04X" % kw.get("pass1", 1),
                               "H'0006": "2:H'%04X" % kw.get("block1", 6),
                               "H'0008": "2:H'%04X" % kw.get("pass2", 2),
                               "H'000A": "2:H'%04X" % kw.get("block2", 6),
                               "H'000C": "4:H'%08X" % JO_ED08,
                               "H'0010": "4:H'%08X" % JO_ED0C,
                               "H'0014": "4:H'%08X" % JO_FLAG}},
        "rebuilt": {"symbol": "_join_offsets",
                    "regs": {"er0": "H'%08X" % kw.get("runlen", 8),
                             "er1": "H'%08X" % kw.get("pass1", 1),
                             "er2": "H'%08X" % kw.get("block1", 6)},
                    "stack": {"H'0004": "4:H'%08X" % kw.get("pass2", 2),
                              "H'0008": "4:H'%08X" % kw.get("block2", 6),
                              "H'000C": "4:H'%08X" % JO_ED08,
                              "H'0010": "4:H'%08X" % JO_ED0C,
                              "H'0014": "4:H'%08X" % JO_FLAG}},
        "steps": 40000000})

# ---- rail_emit (H'227FA2) ---------------------------------------------
# group_commit's per-rail emit. As with join_offsets its result in *acc is
# overwritten by group_commit's tail before it is compared, so it gets its
# own cases with the accumulator and flag in scratch. It leaves in *acc the
# forward neighbour distance minus the backward one, flushed to zero below
# the epsilon; at pass 1 or block 1 the backward step is skipped, so *acc is
# just the forward distance. pass and block are register arguments in the
# rebuilt, so there is no word-on-the-stack padding to worry about here.
RE_ACC, RE_FLAG = 0x05EF20, 0x05EF24


def rail_seed(n=1, pass_=2, block=6, curve=0.0, coords=None, **kw):
    sd = seeds(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(RE_FLAG, 0x5A5A)
    l(RE_ACC, 0x5A5A5A5A)
    for blk in range(0, 20):
        for ps in (1, 2):
            idx = 8 * blk + 4 * ps
            l(0x0004EAFA + idx, fbits(float(blk)))
            l(0x00050A3A + idx, fbits(curve * blk * blk))
    for blk, ps, x, y in (coords or []):
        idx = 8 * blk + 4 * ps
        l(0x0004EAFA + idx, x)
        l(0x00050A3A + idx, y)
    return sd


for nm, kw in (
        ("straight",     dict()),
        ("bow",          dict(curve=0.3)),
        ("bow-deep",     dict(curve=0.7)),
        ("bow-neg",      dict(curve=-0.4)),
        ("n-two",        dict(n=2, curve=0.3)),
        ("n-three",      dict(n=3, block=8, curve=0.3)),
        ("pass-one",     dict(pass_=1, curve=0.3)),     # backward step skipped
        ("block-one",    dict(block=1, curve=0.3)),     # backward step skipped
        ("block-low",    dict(block=2, curve=0.3)),
        ("block-high",   dict(block=12, curve=0.3)),
        ("pass-two-blk3", dict(pass_=2, block=3, curve=0.4)),
        # an asymmetric point: the forward neighbour far, the backward one on
        # top of the centre, so forward-minus-backward is clearly non-zero.
        # For n=1, pass=2, block=6 the points are centre (6,2), backward (6,1)
        # and forward (7,1).
        ("asym",         dict(block=6, coords=[(6, 1, fbits(6.0), fbits(0.0)),
                                               (7, 1, fbits(26.0), fbits(0.0))])),
        # the two neighbour distances differ by only ~0.0003 -- under the
        # ~0.00098 epsilon, so the difference is flushed to a clean zero
        # rather than left as a tiny non-zero float
        ("flush",        dict(block=6, coords=[(6, 1, fbits(5.0), fbits(0.0)),
                                               (7, 1, fbits(7.0003), fbits(0.0))])),
):
    cases.append({
        "name": "rail_emit/" + nm,
        "seed": rail_seed(**kw),
        "original": {"addr": "H'227FA2",
                     "regs": {"er6": "H'%08X" % kw.get("n", 1)},
                     "stack": {"H'0004": "2:H'%04X" % kw.get("pass_", 2),
                               "H'0006": "2:H'%04X" % kw.get("block", 6),
                               "H'0008": "4:H'%08X" % RE_ACC,
                               "H'000C": "4:H'%08X" % RE_FLAG}},
        "rebuilt": {"symbol": "_rail_emit",
                    "regs": {"er0": "H'%08X" % kw.get("n", 1),
                             "er1": "H'%08X" % kw.get("pass_", 2),
                             "er2": "H'%08X" % kw.get("block", 6)},
                    "stack": {"H'0004": "4:H'%08X" % RE_ACC,
                              "H'0008": "4:H'%08X" % RE_FLAG}},
        "steps": 40000000})

# ---- pass_mode (H'2237BC) ---------------------------------------------
# The hub's pass-mode decider. The frame suite reaches it, but always with a
# run state that leaves the mode word H'04E6F6 at 0, so the whole mode
# calculation -- the even/odd base, the edge-flag arms and the pass-length
# clamp -- never shows. These call it directly on a hand-seeded H'04E6xx run
# state, with the mode-out word in scratch so it is compared.
PM_FP = 0x05EF20


def pass_seed(r3=1, w30=0, e6a2=1, e6f6=0, e6d2=2, e6d4=4, e6d6=0, e6d8=10,
              e73c=3, e70a=1, e70e=3, e6a8=0, e6a0=0, e69c=0, e69e=0,
              edca=0x20, e548ca=0x3F800000, e5ee0e=0x3F000000, coords=None,
              **kw):
    sd = seeds(**kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    for a, v in ((0x04E6A2, e6a2), (0x04E6F6, e6f6), (0x04E6D2, e6d2),
                 (0x04E6D4, e6d4), (0x04E6D6, e6d6), (0x04E6D8, e6d8),
                 (0x04E73C, e73c), (0x04E70A, e70a), (0x04E70E, e70e),
                 (0x04E6A8, e6a8), (0x04E6A0, e6a0), (0x04E69C, e69c),
                 (0x04E69E, e69e)):
        w(a, v)
    l(0x05EDCA, edca)
    l(0x000548CA, e548ca)
    l(0x0005EE0E, e5ee0e)
    for k in range(0, 8):
        b(0x04E690 + k, 0)                 # the per-step flags, clear
    w(PM_FP, 0x5A5A)                        # the mode-out word, poisoned
    for blk in range(0, 20):
        for ps in (1, 2):
            idx = 8 * blk + 4 * ps
            l(0x0004EAFA + idx, fbits(float(blk)))
            l(0x00050A3A + idx, fbits(float(ps)))
    for blk, ps, x, y in (coords or []):
        idx = 8 * blk + 4 * ps
        l(0x0004EAFA + idx, x)
        l(0x00050A3A + idx, y)
    return sd


for nm, kw in (
        ("even",         dict(e6d4=4, e73c=3)),
        ("odd",          dict(e6d4=5, e6d2=2)),
        ("even-vs-odd",  dict(e6d4=4, e73c=1, e6d2=7)),   # bases differ
        ("clamp",        dict(e73c=0)),                    # E6F6 >= E6D8
        ("clamp-neg",    dict(e73c=0xFFFC)),               # E73C < 0
        ("a2-zero",      dict(e6a2=0, w30=0, e70a=1)),
        ("a2-zero-w30",  dict(e6a2=0, w30=1)),
        ("a2-zero-70a0", dict(e6a2=0, w30=0, e70a=0)),
        ("e70e-one-a8",  dict(e70e=1, e6a8=1)),            # the >1 vs >0 edge
        ("e70e-one",     dict(e70e=1, e6a8=0, e6d6=3)),
        ("e70e-two",     dict(e70e=2, e6a8=0, e6d6=0)),
        ("e6d6-pos",     dict(e70e=1, e6a8=0, e6d6=4)),
        ("e69e-set",     dict(e70e=3, e69e=1, e6d8=6, e73c=1)),
        ("e69c-set",     dict(e70e=3, e69e=0, e69c=1, e6d8=6, e73c=1)),
        ("f6-preset",    dict(e6f6=0xFFFF)),               # E6F6 <= 0 path
        ("r3-zero",      dict(r3=0)),                      # first gate
        ("mode-big",     dict(e6d8=14, e73c=2)),
):
    cases.append({
        "name": "pass_mode/" + nm,
        "seed": pass_seed(**kw),
        "original": {"addr": "H'2237BC",
                     "regs": {"er6": "H'%08X" % kw.get("r3", 1)},
                     "stack": {"H'0004": "2:H'%04X" % kw.get("w30", 0),
                               "H'0006": "4:H'%08X" % PM_FP}},
        "rebuilt": {"symbol": "_pass_mode",
                    "regs": {"er0": "H'%08X" % kw.get("r3", 1),
                             "er1": "H'%08X" % kw.get("w30", 0),
                             "er2": "H'%08X" % PM_FP}},
        "steps": 40000000})

# ---- fp_sin / fp_cos (H'22F258 / H'22F8E0, core H'22FB94) --------------
# The double-precision sine and cosine. frame_transform_load calls them, but
# only at the one heading H'05EE92 holds, so these test the argument
# reduction and the quadrants directly over many angles -- including a few
# past 102943 (65535 * pi/2), where the core takes its Cody-Waite arm.
import math as _math

_ANGLES = [
    ("zero", 0.0), ("tiny", 1e-6), ("p1", 0.1), ("p5", 0.5),
    ("pi6", _math.pi / 6), ("pi4", _math.pi / 4), ("pi3", _math.pi / 3),
    ("pi2", _math.pi / 2), ("two", 2.0), ("three", 3.0),
    ("pi", _math.pi), ("fourpi3", 4 * _math.pi / 3),
    ("threepi2", 3 * _math.pi / 2), ("twopi", 2 * _math.pi),
    ("fivepi2", 5 * _math.pi / 2), ("neg-p5", -0.5), ("neg-pi4", -_math.pi / 4),
    ("neg-pi2", -_math.pi / 2), ("neg-pi", -_math.pi), ("neg-two", -2.0),
    ("ten", 10.0), ("hundred", 100.0), ("thousand", 1000.0),
    ("tenk", 10000.0), ("near-limit", 100000.0),
    ("big", 200000.0), ("big2", 1.0e6), ("big3", 1.0e7),
    ("huge", 1.0e8), ("huge2", 1.0e10), ("neg-huge", -1.0e8),
    ("p25", 0.25), ("p75", 0.75), ("onep5", 1.5), ("six", 6.0),
    ("seven", 7.0), ("forty", 40.0), ("ninety", 90.0),
]
for _sym, _addr in (("fp_sin", "H'22F258"), ("fp_cos", "H'22F8E0")):
    for nm, ang in _ANGLES:
        w = fbits(ang)
        cases.append({
            "name": _sym + "/" + nm,
            "seed": seeds(),
            "original": {"addr": _addr, "regs": {"er6": "H'%08X" % w},
                         "result": "er6"},
            "rebuilt": {"symbol": "_" + _sym, "regs": {"er0": "H'%08X" % w},
                        "result": "er0"},
            "steps": 40000000})

# ---- plan_step (H'2277C8) ---------------------------------------------
# The next plan step, straight on or out of the two-pass list at H'05DD44.
# H'05ED26 CLEAR is what sends it to the list -- the seeder defaults it
# clear for that reason. The first draft defaulted it set, and once the
# routine's own inverted test was fixed every "list" case here went
# straight on and measured nothing about the list.
# plan_list passes the SAME word as both halves of the list cursor, so the
# "alias" cases do the same; the others give the halves words of their own.
PS_STEP, PS_A, PS_B = 0x05EF10, 0x05EF12, 0x05EF14
PS_FLAG, PS_PASS, PS_BLOCK = 0x05EF16, 0x05EF18, 0x05EF1A


def step_seed(step=3, a=1, b=1, ecea=4, e69e=0, ed26=0, dd=None, **kw):
    sd = seeds(e69e=e69e, **kw)

    def b_(ad, v):
        sd["H'%06X" % ad] = "H'%02X" % (v & 0xFF)

    def w(ad, v):
        b_(ad, v >> 8); b_(ad + 1, v)

    w(PS_STEP, step); w(PS_A, a); w(PS_B, b); w(PS_FLAG, 0x5A5A)
    w(PS_PASS, 0x5A5A); w(PS_BLOCK, 0x5A5A)
    w(0x05ECEA, ecea); w(0x05ED26, ed26)
    for k, v in enumerate(dd if dd is not None else
                          [10 + k for k in range(48)]):
        w(0x05DD44 + 2 * k, v)
    return sd


for nm, mode, count, alias, kw in (
        ("straight-e69e",     0, 60, False, dict(e69e=1)),
        ("straight-mode-one", 1, 60, False, dict()),
        ("straight-mode-two", 2, 60, False, dict()),
        ("straight-ed26",     0, 60, False, dict(ed26=1)),
        ("straight-ed26-e69e", 0, 60, False, dict(ed26=1, e69e=1)),
        ("list-a-one",        0, 60, False, dict(a=1, b=1)),
        ("list-a-two",        0, 60, False, dict(a=2, b=1)),
        ("list-a-three",      0, 60, False, dict(a=3, b=1)),
        ("list-b-to-end",     0, 60, False, dict(a=2, b=3, ecea=4)),
        ("list-b-past-end",   0, 60, False, dict(a=2, b=4, ecea=4)),
        ("list-b-negative",   0, 60, False, dict(a=2, b=0xFFFE, ecea=4)),
        ("over-count",        0, 8,  False, dict(e69e=1, step=8)),
        ("list-over-count",   0, 12, False, dict(a=2, b=1)),
        ("list-at-count",     0, 14, False, dict(a=2, b=1)),
        ("at-count",          0, 8,  False, dict(e69e=1, step=7)),
        # a count at or past H'8000, where the signed test the original
        # makes and an unsigned one disagree: signed, every step is past
        # a negative count; unsigned, none is
        ("count-high-bit",    0, 0x8000, False, dict(e69e=1, step=4)),
        ("count-all-ones",    0, 0xFFFF, False, dict(e69e=1, step=4)),
        ("to-zero",           0, 8,  False, dict(e69e=1, step=0xFFFF)),
        ("negative",          0, 8,  False, dict(e69e=1, step=0xFFF0)),
        ("list-entry-zero",   0, 60, False, dict(a=1, b=1, dd=[0] * 48)),
        ("list-entry-big",    0, 12, False, dict(a=1, b=1)),
        ("alias-one",         0, 60, True,  dict(a=1)),
        ("alias-two",         0, 60, True,  dict(a=2)),
        ("alias-three",       0, 60, True,  dict(a=3)),
        ("alias-past-end",    0, 60, True,  dict(a=5, ecea=4)),
):
    a_at, b_at = (PS_A, PS_A) if alias else (PS_A, PS_B)
    cases.append({
        "name": "plan_step/" + nm,
        "seed": step_seed(**kw),
        "original": {"addr": "H'2277C8",
                     "regs": {"er6": "H'%08X" % mode},
                     "stack": {"H'0004": "2:H'%04X" % count,
                               "H'0006": "4:H'%08X" % PS_STEP,
                               "H'000A": "4:H'%08X" % PS_PASS,
                               "H'000E": "4:H'%08X" % PS_BLOCK,
                               "H'0012": "4:H'%08X" % a_at,
                               "H'0016": "4:H'%08X" % b_at,
                               "H'001A": "4:H'%08X" % PS_FLAG}},
        "rebuilt": {"symbol": "_plan_step",
                    "regs": {"er0": "H'%08X" % mode,
                             "er1": "H'%08X" % count,
                             "er2": "H'%08X" % PS_STEP},
                    "stack": {"H'0004": "4:H'%08X" % PS_PASS,
                              "H'0008": "4:H'%08X" % PS_BLOCK,
                              "H'000C": "4:H'%08X" % a_at,
                              "H'0010": "4:H'%08X" % b_at,
                              "H'0014": "4:H'%08X" % PS_FLAG}}})

# ---- plan_list (H'21F682) ---------------------------------------------
# Builds the design list plan_blocks walks, one plan step at a time from
# H'2277C8 (still native). The flag table at H'056800 is what closes a
# design, the span table at H'059EB6 what the gap bound is made of, and
# H'05EEAC and H'05EE88 cap and scale it -- so those are the levers.
for nm, start, kw in (
        ("unmarked",          1, dict()),
        ("all-marked",        1, dict(marks=(1,))),
        ("alternate",         1, dict(marks=(0, 1))),
        ("sparse",            1, dict(marks=(0, 0, 0, 1))),
        ("pairs",             1, dict(marks=(1, 1, 0, 0))),
        ("long-runs",         1, dict(marks=(0, 0, 0, 0, 0, 1))),
        ("start-three",       3, dict(marks=(0, 0, 0, 1))),
        ("start-five",        5, dict(marks=(0, 0, 1))),
        ("count-short",       1, dict(marks=(0, 1), count=4)),
        ("count-long",        1, dict(marks=(0, 0, 1), count=30)),
        ("spans-ramp",        1, dict(marks=(0, 0, 0, 1),
                                      span_vals=(1.0, 2.0, 3.0, 4.0, 5.0))),
        ("spans-one-big",     1, dict(marks=(0, 0, 0, 1),
                                      span_vals=(1.0, 1.0, 9.0, 1.0))),
        ("spans-equal",       1, dict(marks=(0, 0, 0, 1),
                                      span_vals=(3.0,))),
        ("spans-tiny",        1, dict(marks=(0, 0, 0, 1),
                                      span_vals=(0.01, 0.02))),
        ("cap-low",           1, dict(marks=(0, 0, 0, 1), eeac=0x3F800000,
                                      span_vals=(1.0, 2.0, 3.0, 4.0))),
        ("cap-high",          1, dict(marks=(0, 0, 0, 1), eeac=0x461C4000,
                                      span_vals=(1.0, 2.0, 3.0, 4.0))),
        ("scale-half",        1, dict(marks=(0, 0, 0, 1), ee88=0x3F000000)),
        ("scale-zero",        1, dict(marks=(0, 0, 0, 1), ee88=0x00000000)),
        ("lens-in-band",      1, dict(marks=(0, 0, 0, 1),
                                      lens=(0.5, 1.0, 2.0, 3.0))),
        ("lens-long",         1, dict(marks=(0, 0, 0, 1), lens=(50.0,))),
        ("lens-short",        1, dict(marks=(0, 0, 0, 1), lens=(0.01,))),
        ("lens-mixed",        1, dict(marks=(0, 1), lens=(0.01, 1.0, 50.0))),
        # ---- second round ----------------------------------------------
        # The span tables above repeat every four entries, so the running
        # maximum saturates at the table's peak whichever way round the
        # span is indexed -- and the reversed index at H'21F996 decided
        # nothing. A ramp with no repeats and a cap too high to bite does.
        ("ramp-unmarked",     1, dict(eeac=0x461C4000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        ("ramp-short",        1, dict(eeac=0x461C4000, count=5,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        ("ramp-down",         1, dict(eeac=0x461C4000,
                                      span_vals=tuple(float(33 - i) for i in
                                                      range(1, 33)))),
        ("ramp-start-four",   4, dict(eeac=0x461C4000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        # long designs, so the measuring loop runs and keeps what it finds
        ("long-design",       1, dict(marks=(0, 0, 0, 0, 1), count=30,
                                      eeac=0x461C4000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        ("longer-design",     1, dict(marks=(0, 0, 0, 0, 0, 0, 0, 1),
                                      count=40, eeac=0x461C4000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        ("long-flat-spans",   1, dict(marks=(0, 0, 0, 0, 0, 1), count=30,
                                      eeac=0x461C4000, span_vals=(2.0,))),
        ("long-one-spike",    1, dict(marks=(0, 0, 0, 0, 0, 1), count=30,
                                      eeac=0x461C4000,
                                      span_vals=(1.0, 1.0, 1.0, 1.0, 1.0,
                                                 9.0, 1.0, 1.0))),
        ("long-capped",       1, dict(marks=(0, 0, 0, 0, 1), count=30,
                                      eeac=0x41200000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        ("long-scaled",       1, dict(marks=(0, 0, 0, 0, 1), count=30,
                                      eeac=0x461C4000, ee88=0x40000000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        ("two-long-designs",  1, dict(marks=(0, 0, 0, 1, 0, 0, 0, 1),
                                      count=40, eeac=0x461C4000,
                                      span_vals=tuple(float(i) for i in
                                                      range(1, 33)))),
        # ---- third round: every bound EXACT ----------------------------
        # With H'04E7DA at 0.0625 the look-ahead bound is 10 * that =
        # 0.625 and the short-turn bound 45 * that = 2.8125, both exact,
        # and 2*pi less either is exact too (every term is a multiple of
        # the seeded 2*pi's last place). So a step can sit ON a bound.
        ("edge-look-low",     1, dict(e7da=0x3D800000, lens=(0.625,))),
        ("edge-look-high",    1, dict(e7da=0x3D800000,
                                      lens=(TWO_PI_F - 0.625,))),
        ("edge-turn-low",     1, dict(e7da=0x3D800000, lens=(2.8125,))),
        ("edge-turn-high",    1, dict(e7da=0x3D800000,
                                      lens=(TWO_PI_F - 2.8125,))),
        ("edge-between",      1, dict(e7da=0x3D800000, lens=(1.0,))),
        # one in-band step in four, so WHICH step the look-ahead reads
        # decides whether the flag clears
        ("look-one-in-two",   1, dict(e7da=0x3D800000, lens=(50.0, 1.0))),
        ("look-one-in-four",  1, dict(e7da=0x3D800000,
                                      lens=(50.0, 50.0, 50.0, 1.0))),
        ("look-first-of-four", 1, dict(e7da=0x3D800000,
                                       lens=(1.0, 50.0, 50.0, 50.0))),
        ("look-third-of-four", 1, dict(e7da=0x3D800000,
                                       lens=(50.0, 50.0, 1.0, 50.0))),
        ("look-at-end",       1, dict(e7da=0x3D800000, count=5,
                                      lens=(50.0, 50.0, 50.0, 1.0))),
        # a long design whose spans sit exactly on half the largest, and
        # one whose spans sit between half and all of it
        ("half-max-edge",     1, dict(marks=(0, 0, 0, 0, 0, 0, 0, 1),
                                      count=40, eeac=0x461C4000,
                                      span_vals=(2.0, 4.0))),
        ("above-half-max",    1, dict(marks=(0, 0, 0, 0, 0, 0, 0, 1),
                                      count=40, eeac=0x461C4000,
                                      span_vals=(3.0, 4.0))),
        # ---- from the random-seed search: named for the control each
        # caught, with the seed as the search drew it
        # catches: the cursor starts from the start, not the step before
        ("fz-the-cursor-starts-from-the-start-not-the", 7, dict(count=3, ed02=0, ee36=0x41200000, ee3a=0x3FC00000, eeac=0x3F800000, last=3, lens=[40.0], marks=[1], span_vals=[12.0, 0.5, 5.0, 1.0, 5.0], spread=0.01, ta=4, tb=3)),
        # catches: the look-ahead uses the real cursor; the look-ahead test is >=
        ("fz-the-look-ahead-uses-the-real-cursor", 2, dict(count=6, e7da=0x3C8EFA03, ed02=0, ee36=0x3A83126F, ee3a=0x41000000, ee88=0x40000000, eeac=0x41200000, last=2, lens=[3.0, 2.8125, 2.8125, 2.8125, 50.0, 0.01], marks=[1, 1, 0, 0, 1], span_vals=[8.0, 3.0, 4.0, 5.0, 5.0], spread=0.01, ta=6, tb=7)),
):
    cases.append({
        "name": "plan_list/" + nm,
        "seed": blocks_seed(poison_list=True,
                            **dict(dict(eeac=0x41200000, ee88=0x3F800000),
                                   **kw)),
        "original": {"addr": "H'21F682",
                     "regs": {"er6": "H'%08X" % start},
                     "stack": {"H'0004": "4:H'%08X" % SW_COUNT,
                               "H'0008": "4:H'%08X" % SW_FLAG}},
        "rebuilt": {"symbol": "_plan_list",
                    "regs": {"er0": "H'%08X" % start,
                             "er1": "H'%08X" % SW_COUNT,
                             "er2": "H'%08X" % SW_FLAG}},
        "steps": 30000000})

# ---- step_classify (H'223DD4) -----------------------------------------
# The hub's fourth arm: which arm a new run starts in. Every input it reads
# is seeded explicitly here rather than left to seeds(), and every word it
# writes is POISONED first -- the lesson of three earlier rounds in this
# block, where a correct store of the value already there showed nothing.
CL_OUT = 0x05EF30
CL_PI = 0x40490FDC            # what seeds() puts at H'04E7CA
CL_PI_F = struct.unpack('>f', struct.pack('>I', CL_PI))[0]

CL_DEFAULTS = dict(
    e700=CL_PI, e7ca=CL_PI, e7d2=0x40C90FDA,
    edfa=0x3F000000, ee06=0x3E99999A, ee12=0x3DCCCCCD,
    ee16=0x42C80000, ee1a=0x3F800000, ee2a=0x3DCCCCCD,
    ee2e=0x3F000000, edfe=0x3DCCCCCD,
    e6e2=0x3F800000, span=0x3F800000, length=0x40000000,
    be02=0x0001, be04=0x0001, e6f2=0x0001, e6f4=0x0001,
    e6d2=0x0002, e6d4=0x0004, e6d8=0x0008,
    e6ba=0x00000000, e6c6=0x00000000, e6be=0x41200000, e6ca=0x40A00000,
    e6da=0x41A00000, e6de=0x00000000, e6ea=0x41F00000, e6ee=0x40A00000,
    e714=0x00000000, e718=0x3F800000, e71c=0x40000000,
    e72c=0x0007,
    e69c=0x0000, e69e=0x0000, e6a0=0x0000, e6a2=0x0000, e70a=0x0000)

CL_MAP = (
    ("e700", 0x04E700, 4), ("e7ca", 0x04E7CA, 4), ("e7d2", 0x04E7D2, 4),
    ("edfa", 0x05EDFA, 4), ("ee06", 0x05EE06, 4), ("ee12", 0x05EE12, 4),
    ("ee16", 0x05EE16, 4), ("ee1a", 0x05EE1A, 4), ("ee2a", 0x05EE2A, 4),
    ("ee2e", 0x05EE2E, 4), ("edfe", 0x05EDFE, 4), ("e6e2", 0x04E6E2, 4),
    ("be02", 0x05BE02, 2), ("be04", 0x05BE04, 2),
    ("e6f2", 0x04E6F2, 2), ("e6f4", 0x04E6F4, 2),
    ("e6d2", 0x04E6D2, 2), ("e6d4", 0x04E6D4, 2), ("e6d8", 0x04E6D8, 2),
    ("e6ba", 0x04E6BA, 4), ("e6c6", 0x04E6C6, 4), ("e6be", 0x04E6BE, 4),
    ("e6ca", 0x04E6CA, 4), ("e6da", 0x04E6DA, 4), ("e6de", 0x04E6DE, 4),
    ("e6ea", 0x04E6EA, 4), ("e6ee", 0x04E6EE, 4),
    ("e714", 0x04E714, 4), ("e718", 0x04E718, 4), ("e71c", 0x04E71C, 4),
    ("e72c", 0x04E72C, 2),
    ("e69c", 0x04E69C, 2), ("e69e", 0x04E69E, 2), ("e6a0", 0x04E6A0, 2),
    ("e6a2", 0x04E6A2, 2), ("e70a", 0x04E70A, 2))


def classify_seed(**kw):
    v = dict(CL_DEFAULTS)
    v.update(kw)
    sd = seeds()

    def b(a, x):
        sd["H'%06X" % a] = "H'%02X" % (x & 0xFF)

    def put(a, x, n):
        for i in range(n):
            b(a + i, x >> (8 * (n - 1 - i)))

    for key, addr, n in CL_MAP:
        put(addr, v[key], n)
    ix = 8 * v["be04"] + 4 * v["be02"]
    put(0x059EB6 + ix, v["span"], 4)
    put(0x0548BA + ix, v["length"], 4)
    # the outputs, poisoned so that storing them always shows
    put(CL_OUT, 0x5A5A, 2)
    for a, n in ((0x04E6D0, 2), (0x04E73C, 2), (0x04E706, 4),
                 (0x04E732, 4), (0x04E728, 4), (0x04E6F6, 2),
                 (0x04E6F8, 4), (0x04E6D6, 2)):
        put(a, 0x5A5A5A5A, n)
    put(0x056800 + 4 * v["e6f4"] + 2 * v["e6f2"], 0x0000, 2)
    return sd


def clf(x):
    return fbits(x)


for nm, kw in (
        # a reversal, and the span close to the last: SATIN
        ("satin",               dict()),
        ("satin-refused",       dict(e6a0=0x0001)),
        ("satin-span-above",    dict(span=clf(1.05))),
        ("satin-span-below",    dict(span=clf(0.95))),
        # a reversal whose span is not close enough, so OUTLINE
        ("outline-ratio-low",   dict(span=clf(0.25))),
        ("outline-ratio-high",  dict(span=clf(4.0))),
        ("outline-diff-above",  dict(span=clf(1.5))),
        ("outline-diff-below",  dict(span=clf(0.7))),
        # a reversal, not satin, and not close enough to pi for outline:
        # the TOO-SHARP arm, which measures an offset and may flag
        ("sharp-flags",         dict(span=clf(4.0), e700=clf(CL_PI_F + 0.3),
                                     ee1a=clf(1000.0))),
        ("sharp-offset-big",    dict(span=clf(4.0), e700=clf(CL_PI_F + 0.3),
                                     ee1a=0x00000000)),
        ("sharp-span-big",      dict(span=clf(4.0), e700=clf(CL_PI_F + 0.3),
                                     ee1a=clf(1000.0), ee16=clf(0.5))),
        # the turn exactly on the reversal bound, and exactly on the
        # outline bound (both exact: pi_f plus a power of two)
        ("turn-on-reversal",    dict(e700=clf(CL_PI_F + 0.5))),
        ("turn-on-outline",     dict(span=clf(4.0), ee12=clf(0.125),
                                     e700=clf(CL_PI_F + 0.125))),
        ("turn-below-pi",       dict(e700=clf(CL_PI_F - 0.25))),
        # NOT a reversal: STITCH-PLACE when the span holds steady
        ("place-low-turn",      dict(e700=clf(0.1))),
        ("place-high-turn",     dict(e700=clf(6.2))),
        ("place-refused",       dict(e700=clf(0.1), e6a0=0x0001)),
        ("place-span-differs",  dict(e700=clf(0.1), span=clf(2.0),
                                     ee1a=clf(1000.0))),
        ("between-turns",       dict(e700=clf(1.0))),
        ("turn-on-low-edge",    dict(e700=0x3E99999A)),
        ("turn-on-high-edge",   dict(e700=clf(6.2831854820251465 - 0.25),
                                     ee06=clf(0.25))),
        # flags already up on the way in, and how the tail treats them
        ("tail-outline-set",    dict(e700=clf(1.0), e6a2=0x0001)),
        ("tail-sharp-set",      dict(e700=clf(1.0), e70a=0x0001)),
        ("tail-place-set",      dict(e700=clf(1.0), e69c=0x0001)),
        ("tail-place-refused",  dict(e700=clf(1.0), e69c=0x0001,
                                     e6a0=0x0001)),
        ("tail-satin-refused",  dict(e700=clf(1.0), e69e=0x0001,
                                     e6a0=0x0001)),
        # the cursor somewhere else, so the table index is not the default
        ("cursor-moved",        dict(be02=0x0002, be04=0x0003)),
        ("flag-index-moved",    dict(e6f2=0x0002, e6f4=0x0003)),
        # ---- second round: the first left nine undecided, eight of them
        # wanting a value exactly on a bound or a pair of inputs that
        # separates the two sides of a mutation
        # the two ratios inverted: a ratio that fails one way round and
        # passes the other, with the difference bound loose enough that
        # passing the ratio would have made it satin
        ("ratio-below-loose",   dict(span=clf(0.25), ee2a=clf(1.0))),
        ("ratio-above-loose",   dict(span=clf(4.0), ee2a=clf(5.0))),
        # the ratio exactly on its bound, and the difference exactly on its
        ("ratio-on-bound",      dict(span=clf(0.5), ee2a=clf(1.0))),
        ("diff-on-bound",       dict(span=clf(1.5), ee2a=clf(0.5))),
        # a flat too-sharp step, so the offset is exactly |y| = 3.0, on
        # the bound it is tested against
        ("sharp-offset-on-bound", dict(span=clf(4.0),
                                       e700=clf(CL_PI_F + 0.3),
                                       e6de=0x00000000, e6ee=clf(3.0),
                                       ee1a=clf(3.0))),
        # the upper turn edge with nothing subtracted from 2*pi, so there
        # is nothing to round: the first attempt at this edge took the same
        # path as a turn well past it, so it was not on the edge at all
        ("turn-on-2pi",         dict(e700=0x40C90FDA, ee06=0x00000000)),
        # the steady-span test on its bound, and with a span BELOW the
        # last, which only the absolute value keeps positive
        ("steady-on-bound",     dict(e700=clf(0.1), span=clf(1.5),
                                     edfe=clf(0.5))),
        ("steady-span-below",   dict(e700=clf(0.1), span=clf(0.5))),
):
    cases.append({
        "name": "step_classify/" + nm,
        "seed": classify_seed(**kw),
        "original": {"addr": "H'223DD4",
                     "regs": {"er6": "H'%08X" % CL_OUT}},
        "rebuilt": {"symbol": "_step_classify",
                    "regs": {"er0": "H'%08X" % CL_OUT}},
        "steps": 20000000})

# ---- step_plot (H'22952A) ---------------------------------------------
# Walks the plan and aims at each point. It reads the point tables at
# H'04EAFA / H'050A3A, the span table H'059EB6, the two axis scales
# H'05EEB4 / H'05EEB8, and the prev-point words H'05ECEC / H'05ECF0; it
# stops at the first coordinate >= 7000.0. plan_index, step_length and
# move_to_target are all C, so the whole call tree runs on both sides.
PLOT_OUT = 0x05EF38
NOWHERE = 0x46EA6000


def plot_seed(count=3, pts=None, ecec=0x00000000, ecf0=0x00000000,
              eeb4=0x3F800000, eeb8=0x3F800000, ecf6=0x0000, e75a=0x0001,
              spans=None, e6a8=0x0000, **kw):
    # step_plot calls move_to_target (H'22A29A), which honours the H'05ECF6
    # hold-off and writes screen state; seed it quiet.
    sd = seeds(e75a=e75a, **kw)

    def b(a, v):
        sd["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, v >> 8); b(a + 1, v)

    def l(a, v):
        b(a, v >> 24); b(a + 1, v >> 16); b(a + 2, v >> 8); b(a + 3, v)

    w(0x04E6A8, e6a8)
    w(0x05ECF6, ecf6)
    l(0x05ECEC, ecec)
    l(0x05ECF0, ecf0)
    l(0x05EEB4, eeb4)
    l(0x05EEB8, eeb8)
    w(0x05BE02, 0x0001)
    w(0x05BE04, 0x0001)
    # the point tables and span table, cleared then filled from `pts`
    # (a list of (step, x, y)) via the same (block,pass) decode plan_index
    # uses: pass = parity(step) with 0 -> 2, block = (step+1)//2, then
    # ix = 8*block + 4*pass.
    for k in range(0, 40):
        l(0x04EAFA + 4 * k, 0x46EA6000)   # default: NOWHERE, stops the walk
        l(0x050A3A + 4 * k, 0x00000000)
        l(0x059EB6 + 4 * k, 0x40000000 + 4 * k)
    def decode(step):
        p = step % 2 or 2
        blk = (step + 1) // 2
        return 8 * blk + 4 * p
    for step, x, y in (pts or []):
        ix = decode(step)
        l(0x04EAFA + ix, x)
        l(0x050A3A + ix, y)
    for step, v in (spans or []):
        l(0x059EB6 + decode(step), v)
    return sd


F1_0, F2_0, F3_0, F0_5 = 0x3F800000, 0x40000000, 0x40400000, 0x3F000000

for nm, count, kw in (
        ("empty",             0,  dict()),
        ("one-point",         1,  dict(pts=[(1, F1_0, F2_0)])),
        ("three-points",      3,  dict(pts=[(1, F1_0, F0_5), (2, F2_0, F1_0),
                                            (3, F3_0, F0_5)])),
        ("stops-early",       5,  dict(pts=[(1, F1_0, F1_0), (2, F2_0, F2_0)])),
        ("first-is-nowhere",  3,  dict(pts=[])),
        ("scaled-x",          2,  dict(pts=[(1, F1_0, F1_0), (2, F2_0, F1_0)],
                                       eeb4=F2_0)),
        ("scaled-y",          2,  dict(pts=[(1, F1_0, F1_0), (2, F1_0, F2_0)],
                                       eeb8=F0_5)),
        ("prev-seeded",       2,  dict(pts=[(1, F2_0, F3_0), (2, F3_0, F2_0)],
                                       ecec=F1_0, ecf0=F1_0)),
        ("holdoff",           2,  dict(pts=[(1, F1_0, F1_0), (2, F2_0, F2_0)],
                                       ecf6=0x0003)),
        ("negative-coords",   2,  dict(pts=[(1, 0xBF800000, 0xC0000000),
                                            (2, 0xC0400000, 0xBF000000)])),
        ("spans-live",        3,  dict(pts=[(1, F1_0, F1_0), (2, F2_0, F2_0),
                                            (3, F3_0, F3_0)],
                                       spans=[(1, F1_0), (2, F2_0), (3, F3_0)])),
        ("count-negative",    0xFFFF, dict(pts=[(1, F1_0, F1_0)])),
        ("long-walk",         8,  dict(pts=[(k, F1_0 + 0x100000 * k,
                                             F1_0 + 0x80000 * k)
                                            for k in range(1, 9)])),
        # E6A8 seeded non-zero, so clearing it on the way in is visible
        ("e6a8-set",          2,  dict(pts=[(1, F1_0, F1_0), (2, F2_0, F2_0)],
                                       e6a8=0x0001)),
):
    cases.append({
        "name": "step_plot/" + nm,
        "seed": plot_seed(count=count, **kw),
        "original": {"addr": "H'22952A", "regs": {"er6": "H'%08X" % count}},
        "rebuilt": {"symbol": "_step_plot", "regs": {"er0": "H'%08X" % count}},
        "steps": 20000000})

# ---- step_place (H'2259D6) --------------------------------------------
# The hub's stitch-place arm. It reads much the same state step_classify
# does, plus the placed-length table H'0548BA and the last placed length
# H'04E6F8, and the small angles H'04E7DA, H'05EE0E and H'04E6E6. Cases
# seed every input explicitly and poison every output, the same discipline
# step_classify's cases use.
PL_OUT = 0x05EF34
PL_PI = 0x40490FDC
PL_PI_F = struct.unpack('>f', struct.pack('>I', PL_PI))[0]
TWO_PI_F2 = struct.unpack('>f', struct.pack('>I', 0x40C90FDA))[0]

PL_DEFAULTS = dict(CL_DEFAULTS)
PL_DEFAULTS.update(
    edf6=0x3DCCCCCD,
    e6f8=0x3F800000, length=clf(1.0), e7da=0x3C8EFA03,
    ee0e=0x40490FDB, e6e6=0x40000000, e6a8=0x0000,
    e704=0x0000, e724=0x00000000,
    e6da=0x41A00000, e6de=0x00000000, e6ea=0x41F00000, e6ee=0x40A00000,
    eb06=0x00000000, a46=0x40000000)
PL_MAP = CL_MAP + (
    ("edf6", 0x05EDF6, 4), ("e7da", 0x04E7DA, 4),
    ("e6f8", 0x04E6F8, 4), ("ee0e", 0x05EE0E, 4), ("e6e6", 0x04E6E6, 4),
    ("e6a8", 0x04E6A8, 2), ("e704", 0x04E704, 2), ("e724", 0x04E724, 4),
    ("eb06", 0x04EB06, 4), ("a46", 0x050A46, 4))


def place_arm_seed(**kw):
    v = dict(PL_DEFAULTS)
    v.update(kw)
    sd = seeds()

    def b(a, x):
        sd["H'%06X" % a] = "H'%02X" % (x & 0xFF)

    def put(a, x, n):
        for i in range(n):
            b(a + i, x >> (8 * (n - 1 - i)))

    for key, addr, n in PL_MAP:
        put(addr, v[key], n)
    ix = 8 * v["be04"] + 4 * v["be02"]
    put(0x059EB6 + ix, v["span"], 4)
    put(0x0548BA + ix, v["length"], 4)
    if "length2" in v:
        put(0x0548BA + 8 * v["e6f4"] + 4 * v["e6f2"], v["length2"], 4)
    put(PL_OUT, 0x5A5A, 2)
    # NOT E704: it is the gate, read-modify-written, and poisoning it to
    # 0x5A5A forces every case straight to the break -- the mistake that
    # first made all 24 cases take one path.
    # NOT E6F8 either: it is an INPUT (the placed length the first band
    # measures against) that the routine also writes, and poisoning it put
    # 1.5e16 there in every case -- which the first band takes as "near the
    # wrap", so the band's edge and its index could never be seen to matter.
    for a, n in ((0x04E720, 4),
                 (0x04E6D6, 2), (0x04E724, 4), (0x04E6A2, 2),
                 (0x04E6D4, 2), (0x04E6D0, 2), (0x04E73C, 2),
                 (0x04E6BA, 4), (0x04E6C6, 4), (0x04E6BE, 4), (0x04E6CA, 4),
                 (0x04E718, 4), (0x04E706, 4), (0x04E70A, 2),
                 (0x04E6F6, 2), (0x04E728, 4)):
        put(a, 0x5A5A5A5A, n)
    put(0x05BDF6 + 8 * v["e6f4"] + 4 * v["e6f2"], 0x5A5A5A5A, 4)
    put(0x056800 + 4 * v["e6f4"] + 2 * v["e6f2"], 0x0000, 2)
    # THE CURSOR LAST. The turn table's entry (1, 1) is H'05BDF6 + 12 =
    # H'05BE02, the cursor's own pass word (the trap outline_seed names),
    # and the poison above went over the cursor in every case for four
    # rounds: the span and length were read from index H'5A5A * 12, and
    # eleven of the twelve controls this arm carried as undecided were
    # undecided for that. With e6f2 = e6f4 = 1 the accept path's turn store
    # still lands on the cursor -- on both sides, as the machine does it.
    put(0x05BE02, v["be02"], 2)
    put(0x05BE04, v["be04"], 2)
    return sd


for nm, kw in (
        # length near the placed length -> first band passes, run continues
        ("keep",                dict()),
        ("keep-span-above",     dict(span=clf(1.4))),
        ("keep-span-below",     dict(span=clf(0.7))),
        # length far from the placed length -> first band fails -> decide
        ("length-far",          dict(length=clf(3.0))),
        ("length-on-edge",      dict(length=clf(1.0 + 0.1),
                                     ee06=clf(0.1))),
        # the second band, on the turn H'04E700
        ("turn-mid-band",       dict(e700=clf(3.0))),
        ("turn-near-zero",      dict(e700=clf(0.05))),
        ("turn-near-2pi",       dict(e700=clf(TWO_PI_F2 - 0.05))),
        # the third band feeds the E704 counter; a command step (E6A8)
        # takes the value from H'05EE0E and skips the span test
        ("far-counts",          dict(e700=clf(3.0), e6e2=clf(1.0),
                                     span=clf(1.0), ee06=clf(0.01),
                                     edf6=clf(0.01))),
        ("command-step",        dict(e6a8=0x0001)),
        ("command-far",         dict(e6a8=0x0001, e700=clf(3.0),
                                     ee0e=clf(0.1))),
        # the span factor-of-two test, both sides
        ("span-factor-just",    dict(span=clf(1.9), e6e2=clf(1.0),
                                     edfe=clf(1000.0))),
        ("span-factor-over",    dict(span=clf(2.5), e6e2=clf(1.0),
                                     edfe=clf(1000.0))),
        ("span-below-half",     dict(span=clf(0.4), e6e2=clf(1.0),
                                     edfe=clf(1000.0))),
        ("span-diff-over",      dict(span=clf(5.0), e6e2=clf(1.0))),
        # decide -> the run has already gone too far
        ("too-far",             dict(length=clf(3.0), e704=0x0001)),
        # decide -> accept as an outline run (closing angle near pi but not
        # exactly on it)
        ("decide-accept",       dict(length=clf(3.0), e6e6=clf(PL_PI_F),
                                     e724=clf(0.2))),
        ("decide-on-pi",        dict(length=clf(3.0), e6e6=clf(PL_PI_F),
                                     e724=clf(PL_PI_F))),
        ("decide-outside-ee12", dict(length=clf(3.0), e6e6=clf(6.0),
                                     e724=clf(0.1))),
        # decide -> the sharp arm flags
        ("decide-sharp-flags",  dict(length=clf(3.0), e6e6=clf(6.0),
                                     e724=clf(0.1), ee16=clf(1000.0),
                                     ee1a=clf(1000.0))),
        ("decide-sharp-span",   dict(length=clf(3.0), e6e6=clf(6.0),
                                     e724=clf(0.1), ee16=0x00000000)),
        # the closing-angle wrap, when E6E6 - E724 goes negative
        ("decide-wrap",         dict(length=clf(3.0), e6e6=clf(0.1),
                                     e724=clf(6.0))),
        # the third band's E704 increment, and its effect at `decide`:
        # E704 starts 0, the mid-band turn increments it to 1, and the span
        # then fails so `decide` sees E704 >= 1 and breaks
        ("far-incr-break",      dict(e700=clf(3.0), edf6=clf(5.0),
                                     span=clf(5.0), e6e2=clf(1.0))),
        ("far-noincr",          dict(e700=clf(0.05), edf6=clf(5.0),
                                     span=clf(5.0), e6e2=clf(1.0))),
        # block E with a span ABOVE the last, so the e6e2/span factor runs
        ("factor-above-keep",   dict(e700=clf(0.05), edf6=clf(5.0),
                                     span=clf(1.5), e6e2=clf(1.0),
                                     edfe=clf(1000.0))),
        ("factor-above-break",  dict(e700=clf(0.05), edf6=clf(5.0),
                                     span=clf(3.0), e6e2=clf(1.0),
                                     edfe=clf(1000.0))),
        ("factor-above-edge",   dict(e700=clf(0.05), edf6=clf(5.0),
                                     span=clf(2.0), e6e2=clf(1.0),
                                     edfe=clf(1000.0))),
        # ---- second round: with E700 near the wrap so block B passes and
        # the KEEP path is actually reachable (the first round sent every
        # case to `decide`, so no keep/decide split could be seen) --------
        # W = a turn just inside the wrap; every case below sets EDF6 so the
        # second band passes and EE06 so the first does.
        ("keep-ratio-above",    dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(1.1),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("decide-ratio-above",  dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(3.0),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("half-ratio-above",    dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(2.0),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("third-ratio-above",   dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(3.0),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("keep-ratio-below",    dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(0.9),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("decide-ratio-below",  dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(0.3),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("half-ratio-below",    dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(0.5),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        # the span-difference band, keep vs decide, and diff exactly on EDFE
        ("keep-diff",           dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(1.2),
                                     e6e2=clf(1.0), edfe=clf(0.5))),
        ("decide-diff",         dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(2.0),
                                     e6e2=clf(1.0), edfe=clf(0.5))),
        ("diff-on-edge",        dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(1.5),
                                     e6e2=clf(1.0), edfe=clf(0.5))),
        ("span-equals-last",    dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(1.0),
                                     e6e2=clf(1.0), edfe=clf(0.5))),
        # the first band: keep vs decide split on the band-A difference,
        # with everything downstream set to keep
        ("band1-keep",          dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), length=clf(1.05),
                                     e6f8=clf(1.0), span=clf(1.1),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("band1-seam",          dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), length=clf(1.2),
                                     e6f8=clf(1.0), span=clf(1.1),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("band1-index",         dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), be02=0x0001, be04=0x0002,
                                     e6f2=0x0001, e6f4=0x0001,
                                     length=clf(1.2), length2=clf(9.0),
                                     e6f8=clf(1.0), span=clf(1.1),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        ("band1-subtract",      dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.15), length=clf(1.2),
                                     e6f8=clf(1.0), span=clf(1.1),
                                     e6e2=clf(1.0), edfe=clf(1000.0))),
        # the third band's x5 vs x10 and the far increment made to matter
        ("band3-x5-x10",        dict(e7da=clf(0.4), e700=clf(3.0),
                                     edf6=clf(5.0), span=clf(5.0),
                                     e6e2=clf(1.0), e6e6=clf(PL_PI_F + 0.0005),
                                     e724=clf(0.0))),
        ("far-flips-accept",    dict(e700=clf(3.0), edf6=clf(5.0),
                                     e7da=clf(0.01), span=clf(5.0),
                                     e6e2=clf(1.0), e6e6=clf(PL_PI_F + 0.0005),
                                     e724=clf(0.0))),
        # a command step that reaches block C and would fail the span test
        ("command-keeps",       dict(e6a8=0x0001, e700=clf(0.05),
                                     edf6=clf(0.1), ee06=clf(0.3),
                                     span=clf(9.0), e6e2=clf(1.0))),
        # decide, closing angle just off pi: below the floor (break) and
        # just above it (accept)
        ("accept-below-floor",  dict(length=clf(3.0),
                                     e6e6=clf(PL_PI_F + 0.0005), e724=clf(0.0))),
        ("accept-above-floor",  dict(length=clf(3.0),
                                     e6e6=clf(PL_PI_F + 0.01), e724=clf(0.0))),
        ("far-high-bit",        dict(length=clf(3.0), e704=0x8000,
                                     e6e6=clf(PL_PI_F + 0.01), e724=clf(0.0))),
        # the cursor and flag index moved
        ("cursor-moved",        dict(be02=0x0002, be04=0x0003)),
        ("flag-index-moved",    dict(e6f2=0x0002, e6f4=0x0003)),
        # ---- targeted at the controls left undecided ----------------------
        # the accept floor: the closing angle E6E6 - E724 must be controlled,
        # and E724 is what step_angle computes from H'04EB06/H'050A46 to
        # H'04E6DA/DE -- so the anchor goes to the origin and the step is
        # horizontal, which makes E724 exactly zero
        ("accept-floor-below",  dict(length=clf(3.0), e6e6=clf(PL_PI_F + 0.0005),
                                     a46=0x00000000)),
        ("accept-floor-above",  dict(length=clf(3.0), e6e6=clf(PL_PI_F + 0.01),
                                     a46=0x00000000)),
        # the span difference NEGATIVE and outside the band, with the ratio
        # still in: a difference not made absolute would keep the run
        ("diff-negative-out",   dict(e700=clf(0.05), edf6=clf(0.1),
                                     ee06=clf(0.3), span=clf(0.6),
                                     e6e2=clf(1.0), edfe=clf(0.3))),
        # ---- from the random-seed search: named for the control each
        # caught, with the seed as the search drew it
        # catches: the above-last ratio is inverted
        ("fz-the-above-last-ratio-is-inverted", dict(e6a2=1, e6e2=0x3DCCCCCD, e6ea=0x41700000, e6f2=3, e700=0x3D4CCCCD, e718=0x40C00000, e7da=0x3B8EFA03, edf6=0x3DCCCCCD, edfe=0x447A0000, ee06=0x3E99999A, span=0x41000000)),
):
    cases.append({
        "name": "step_place/" + nm,
        "seed": place_arm_seed(**kw),
        "original": {"addr": "H'2259D6",
                     "regs": {"er6": "H'%08X" % PL_OUT}},
        "rebuilt": {"symbol": "_step_place",
                    "regs": {"er0": "H'%08X" % PL_OUT}},
        "steps": 20000000})

# ---- plan_arm (H'220BB0) ----------------------------------------------
# The choice, and nothing else: H'04E69E picks the sweep or H'21EE46.
for nm, kw in (
        ("sweep",             dict(e69e=0x0001)),
        ("sweep-count-one",   dict(e69e=0x0001, count=1)),
        ("sweep-count-long",  dict(e69e=0x0001, count=20)),
        ("sweep-empty",       dict(e69e=0x0001, tb=0x0000, ta=0x0000)),
        ("other-arm",         dict(e69e=0x0000)),
        ("other-arm-long",    dict(e69e=0x0000, count=20)),
        ("other-arm-two",     dict(e69e=0x0000, count=2)),
        ("other-arm-eight",   dict(e69e=0x0000, count=8)),
        ("sweep-flag-seeded", dict(e69e=0x0001, flag=0x5A5A)),
        ("sweep-empty-flag",  dict(e69e=0x0001, ta=0, tb=0, flag=0x5A5A)),
        ("other-flag-seeded", dict(e69e=0x0000, flag=0x5A5A)),
):
    cases.append({
        "name": "plan_arm/" + nm,
        "seed": sweep_seed(**kw),
        "original": {"addr": "H'220BB0",
                     "regs": {"er6": "H'%08X" % SW_COUNT},
                     "stack": {"H'0004": "4:H'%08X" % SW_FLAG}},
        "rebuilt": {"symbol": "_plan_arm",
                    "regs": {"er0": "H'%08X" % SW_COUNT,
                             "er1": "H'%08X" % SW_FLAG}},
        "steps": 20000000})

# ---- fp_tan (H'22F48C) ------------------------------------------------
# Cody and Waite's TAN with the argument measured in eighths of a turn.
# The four things a case has to work are the OCTANT (n & 3, which decides
# the reciprocal and the sign between them), the SIGN of the argument, the
# 1e7 range check, and the values where the tangent itself runs away.
#
# The range check compares |float(x * 4/pi)| against 1e7, so the argument
# that sits exactly on it is 1e7 * pi/4 = 7853981.63, which is between the
# two representable floats H'4AEFAF3A and H'4AEFAF3C -- both are here.
for nm, w in (
        # the eight octants, walked round once
        ("zero",              0x00000000),
        ("pi-over-8",         0x3EC90FDB),
        ("pi-over-4",         0x3F490FDB),
        ("3pi-over-8",        0x3F96CBE4),
        ("pi-over-2",         0x3FC90FDB),
        ("5pi-over-8",        0x3FFB53D1),
        ("3pi-over-4",        0x4016CBE4),
        ("7pi-over-8",        0x402FEDDF),
        ("pi",                0x40490FDB),
        ("9pi-over-8",        0x406231D6),
        ("5pi-over-4",        0x407B53D1),
        ("3pi-over-2",        0x4096CBE4),
        ("7pi-over-4",        0x40AFEDDF),
        ("15pi-over-8",       0x40BC7EDD),
        ("two-pi",            0x40C90FDB),
        # the same, negative: the sign is taken off at the front and put
        # back at the very end, and the odd octants toggle it on the way
        ("neg-pi-over-8",     0xBEC90FDB),
        ("neg-pi-over-4",     0xBF490FDB),
        ("neg-3pi-over-8",    0xBF96CBE4),
        ("neg-pi-over-2",     0xBFC90FDB),
        ("neg-5pi-over-8",    0xBFFB53D1),
        ("neg-3pi-over-4",    0xC016CBE4),
        ("neg-pi",            0xC0490FDB),
        ("neg-5pi-over-4",    0xC07B53D1),
        ("neg-3pi-over-2",    0xC096CBE4),
        ("neg-7pi-over-4",    0xC0AFEDDF),
        # an argument that lands on an exact octant boundary, so the
        # fraction is zero and the octant is the whole answer
        ("one-octant",        0x3F490FDB),
        ("two-octants",       0x3FC90FDB),
        ("boundary-below",    0x3F490FDA),
        ("boundary-above",    0x3F490FDC),
        # sizes
        ("half",              0x3F000000),
        ("one",               0x3F800000),
        ("neg-one",           0xBF800000),
        ("tiny",              0x358637BD),
        ("very-tiny",         0x1E3CE508),
        ("denormal",          0x00000001),
        ("neg-zero",          0x80000000),
        ("hundred",           0x42C80000),
        ("thousand",          0x447A0000),
        ("million",           0x49742400),
        # the range check, from both sides
        ("range-just-under",  0x4AEFAF3A),
        ("range-on-it",       0x4AEFAF3B),
        ("range-just-over",   0x4AEFAF3C),
        ("range-over",        0x4B189680),
        # the four octants past the bound: the fraction is zeroed, so the
        # octant IS the answer -- 0, 1.0, the saturated reciprocal of zero,
        # and -1.0, in that order
        ("range-octant-0",    0x4B189681),
        ("range-octant-1",    0x4B189682),
        ("range-octant-3",    0x4B189683),
        ("range-well-over",   0x4CBEBC20),
        # past 2^31, where d_to_long saturates and the octant comes out of
        # H'7FFFFFFF rather than out of the value
        ("past-2-30",         0x4E800000),
        ("past-2-31",         0x4F000000),
        ("huge",              0x7149F2CA),
        ("saturating",        0x7F000000),
        ("neg-huge",          0xF149F2CA),
        ("neg-saturating",    0xFF000000)):
    cases.append({
        "name": "fp_tan/" + nm,
        "seed": seeds(),
        "original": {"addr": "H'22F48C", "regs": {"er6": "H'%08X" % w},
                     "result": "er6"},
        "rebuilt": {"symbol": "_fp_tan",
                    "regs": {"er0": "H'%08X" % w}, "result": "er0"}})

# ---- offset_from_line (H'220A8A) --------------------------------------
# |m*(x0-x1) - y0 + y1| / sqrt(m*m + 1), with m the tangent of `heading`.
# H'22F48C, the tangent, is the one thing under this pair that is still
# native, so the headings below are chosen to work it: the two where the
# tangent runs away (pi/2 and 3*pi/2), one either side of each of them,
# and two past the range check it does its argument reduction behind.
OFF_OUT = 0x05EF00


def off_seed():
    """seeds() with a marker in the out word.

    Several of the cases below measure a point that lies exactly ON the
    line, so the right answer is zero -- and the scratch is already zero,
    so a correct run would write nothing and the case would prove nothing.
    The marker makes the store itself visible.
    """
    sd = seeds()
    for k in range(4):
        sd["H'" + ("%06X" % (OFF_OUT + k))] = "H'5A"
    return sd

H0     = 0x00000000     # 0
HPI8   = 0x3EC90FDB     # pi/8
HPI4   = 0x3F490FDB     # pi/4       -- slope 1
H3PI8  = 0x3F96CBE4     # 3*pi/8
HPI2   = 0x3FC90FDB     # pi/2       -- the tangent runs away
H5PI8  = 0x3FFB53D1     # 5*pi/8
H3PI4  = 0x4016CBE4     # 3*pi/4     -- slope -1
HPI    = 0x40490FDB     # pi
H5PI4  = 0x407B53D1     # 5*pi/4
H3PI2  = 0x4096CBE4     # 3*pi/2     -- and again
H7PI4  = 0x40AFEDDF     # 7*pi/4
H2PI   = 0x40C90FDB     # 2*pi
HNPI4  = 0xBF490FDB     # -pi/4, which step_angle never produces
HTINY  = 0x358637BD     # 1e-6
HFAR   = 0x447A0000     # 1000.0, well past a reduction anyone wants
HHUGE  = 0x7F000000     # and past the range check outright

P0     = 0x00000000
P0_1   = 0x3DCCCCCD     # 0.1
P1     = 0x3F800000
P2_5   = 0x40200000
P5     = 0x40A00000
PN5    = 0xC0A00000
P7     = 0x40E00000
PN7    = 0xC0E00000
P10    = 0x41200000
P12    = 0x41400000
P20    = 0x41A00000
PN3    = 0xC0400000
PBIG   = 0x46F23000     # 31000.0
PSAT   = 0x7F000000

for nm, x0, y0, x1, y1, hd in (
        # the flat line: the offset is just the difference in y
        ("flat/on-it",        P0,   P0,   P0, P0, H0),
        ("flat/above",        P0,   P5,   P0, P0, H0),
        ("flat/below",        P0,   PN5,  P0, P0, H0),
        ("flat/along",        P10,  P0,   P0, P0, H0),
        ("flat/cancels",      P0,   P5,   P0, P5, H0),
        # slope 1 and slope -1
        ("diag/above",        P0,   P5,   P0, P0, HPI4),
        ("diag/beside",       P5,   P0,   P0, P0, HPI4),
        ("diag/on-it",        P5,   P5,   P0, P0, HPI4),
        ("diag/back",         P5,   P7,   P1, P2_5, H3PI4),
        # the two headings the tangent runs away at, and their neighbours
        ("steep/just-under",  P5,   P0,   P0, P0, H3PI8),
        ("steep/at-pi-2",     P5,   P0,   P0, P0, HPI2),
        ("steep/just-over",   P5,   P0,   P0, P0, H5PI8),
        ("steep/at-3pi-2",    P5,   P0,   P0, P0, H3PI2),
        ("steep/on-it",       P0,   P5,   P0, P0, HPI2),
        # once round the circle
        ("round/pi",          P5,   P7,   P1, P2_5, HPI),
        ("round/5pi-4",       P5,   P7,   P1, P2_5, H5PI4),
        ("round/7pi-4",       P5,   P7,   P1, P2_5, H7PI4),
        ("round/2pi",         P5,   P7,   P1, P2_5, H2PI),
        ("round/pi-8",        P5,   P7,   P1, P2_5, HPI8),
        # headings step_angle cannot produce, which the tangent still sees
        ("range/negative",    P5,   P7,   P1, P2_5, HNPI4),
        ("range/tiny",        P5,   P7,   P1, P2_5, HTINY),
        ("range/far",         P5,   P7,   P1, P2_5, HFAR),
        ("range/huge",        P5,   P7,   P1, P2_5, HHUGE),
        # negative coordinates, and both operands of a subtract negative
        ("negative/quadrant", PN5,  PN7,  PN3, 0xBF800000, HPI4),
        ("negative/x-only",   PN5,  P7,   P1, P2_5, HPI4),
        ("negative/y-only",   P5,   PN7,  P1, P2_5, HPI4),
        # what the sign-clearing at the end is for
        ("sign/negative-num", P0,   P10,  P0, P0, H0),
        ("sign/positive-num", P0,   P0,   P0, P10, H0),
        ("sign/negative-zero", 0x80000000, P0, P0, P0, H0),
        # sizes
        ("size/tiny",         P0_1, P0,   P0, P0, HPI2),
        ("size/big",          PBIG, P0,   P0, P0, HPI2),
        ("size/saturating",   PSAT, P0,   0xFF000000, P0, HPI4),
        ("size/mixed",        P20,  P12,  P2_5, P0_1, H3PI8)):
    cases.append({
        "name": "offset_from_line/" + nm,
        "seed": off_seed(),
        "original": {"addr": "H'220A8A",
                     "regs": {"er6": "H'%08X" % x0},
                     "stack": {"H'0004": "4:H'%08X" % y0,
                               "H'0008": "4:H'%08X" % x1,
                               "H'000C": "4:H'%08X" % y1,
                               "H'0010": "4:H'%08X" % hd,
                               "H'0014": "4:H'%08X" % OFF_OUT}},
        "rebuilt": {"symbol": "_offset_from_line",
                    "regs": {"er0": "H'%08X" % x0,
                             "er1": "H'%08X" % y0,
                             "er2": "H'%08X" % x1},
                    "stack": {"H'0004": "4:H'%08X" % y1,
                              "H'0008": "4:H'%08X" % hd,
                              "H'000C": "4:H'%08X" % OFF_OUT}}})

# ---- offset_from_step (H'220B20) --------------------------------------
# The same measurement with the heading taken from a step rather than
# handed over. The line is anchored at the step's START and runs on for
# ever, so "beyond-the-end" and "behind-the-start" below measure the
# perpendicular offset and not a distance to the segment -- which is the
# whole difference between this and step_length, and the reason a point
# level with the step but a long way past it still measures as close.
for nm, x0, y0, x1, y1, x2, y2 in (
        ("collinear",         P20,  P0,   P0,  P0,   P10,  P0),
        ("perpendicular",     P0,   P5,   P0,  P0,   P10,  P0),
        ("right-angle",       P10,  P10,  P0,  P0,   P10,  P0),
        ("arc",               P0,   P0,   P10, P5,   P20,  P0),
        ("reverse-step",      P0,   P5,   P10, P0,   P0,   P0),
        ("vertical-step",     P5,   P0,   P0,  P0,   P0,   P10),
        ("vertical-down",     P5,   P0,   P0,  P10,  P0,   P0),
        ("step-at-45",        P0,   P10,  P0,  P0,   P10,  P10),
        ("step-steep",        P10,  P0,   P0,  P0,   P1,   P10),
        ("step-shallow",      P0,   P10,  P0,  P0,   P10,  P1),
        # the step has no length, so step_angle answers zero and the line
        # comes out flat wherever the two points are
        ("degenerate-step",   P5,   P7,   P2_5, P2_5, P2_5, P2_5),
        ("point-on-start",    P2_5, P2_5, P2_5, P2_5, P10,  P10),
        # an infinite line, not a segment
        ("beyond-the-end",    0x42C80000, P2_5, P0, P0, P10, P0),
        ("behind-the-start",  0xC2C80000, P2_5, P0, P0, P10, P0),
        # quadrants
        ("q2-step",           P5,   P0,   P0,  P0,   PN5,  P5),
        ("q3-step",           P5,   P0,   P0,  P0,   PN5,  PN5),
        ("q4-step",           P0,   P5,   P0,  P0,   P5,   PN5),
        ("all-negative",      PN5,  PN7,  PN3, PN5,  0xC1200000, 0xC1400000),
        # sizes
        ("tiny-step",         P1,   P0,   P0,  P0,   P0_1, P0_1),
        ("tiny-offset",       P0,   P0_1, P0,  P0,   P10,  P0),
        ("far-point",         P0,   PBIG, P0,  P0,   P10,  P0),
        ("saturating",        PSAT, P0,   0xFF000000, P0, P10, P10),
        ("mixed",             P20,  P12,  P2_5, P0_1, P7,  P5)):
    cases.append({
        "name": "offset_from_step/" + nm,
        "seed": off_seed(),
        "original": {"addr": "H'220B20",
                     "regs": {"er6": "H'%08X" % x0},
                     "stack": {"H'0004": "4:H'%08X" % y0,
                               "H'0008": "4:H'%08X" % x1,
                               "H'000C": "4:H'%08X" % y1,
                               "H'0010": "4:H'%08X" % x2,
                               "H'0014": "4:H'%08X" % y2,
                               "H'0018": "4:H'%08X" % OFF_OUT}},
        "rebuilt": {"symbol": "_offset_from_step",
                    "regs": {"er0": "H'%08X" % x0,
                             "er1": "H'%08X" % y0,
                             "er2": "H'%08X" % x1},
                    "stack": {"H'0004": "4:H'%08X" % y1,
                              "H'0008": "4:H'%08X" % x2,
                              "H'000C": "4:H'%08X" % y2,
                              "H'0010": "4:H'%08X" % OFF_OUT}}})

# ---- step_cursor_read (H'22A9A2) --------------------------------------
# The cursor is a longword the caller owns; H'05EDCA is where the runner
# keeps it, and the two out-parameters go in the scratch at H'05EF00.
CUR = 0x05EDCA
OUT1 = 0x05EF00
OUT2 = 0x05EF04

for nm, kw in (
        ("first-step",      dict(edca=0x00000001, e69a=0x0005,
                                 path=[(FSTEP, F3_5, MOVE)])),
        ("second-step",     dict(edca=0x00000002, e69a=0x0005,
                                 path=[(FSTEP, F3_5, MOVE),
                                       (F100, FN3_5, STOP)])),
        ("cursor-zero",     dict(edca=0x00000000, e69a=0x0005,
                                 path=[(FSTEP, F3_5, MOVE)])),
        ("cursor-negative", dict(edca=0xFFFFFFFF, e69a=0x0005,
                                 path=[(FSTEP, F3_5, MOVE)])),
        ("all-five-lanes",  dict(edca=0x00000001, e69a=0x0005,
                                 path=[(FSTEP, F3_5,
                                        (0x01, 0x02, 0x0A, 0x62, 0x63))])),
        ("empty-commands",  dict(edca=0x00000001, e69a=0x0005,
                                 path=[(FSTEP, F3_5, NONE)])),
        ("past-the-path",   dict(edca=0x00000009, e69a=0x0005,
                                 path=[(FSTEP, F3_5, MOVE)])),
        ("stale-commands",  dict(edca=0x00000001, e69a=0x0005,
                                 cmd=(0x11, 0x22, 0x33, 0x44, 0x55),
                                 path=[(FSTEP, F3_5, NONE)]))):
    add("step_cursor_read/" + nm, 0x22A9A2, "step_cursor_read", kw)

for c in cases:
    if c["name"].startswith("step_cursor_read/"):
        c["original"]["regs"] = {"er6": "H'%08X" % CUR}
        c["original"]["stack"] = {"H'0004": "4:H'%08X" % OUT1,
                                  "H'0008": "4:H'%08X" % OUT2}
        c["rebuilt"]["regs"] = {"er0": "H'%08X" % CUR,
                                "er1": "H'%08X" % OUT1,
                                "er2": "H'%08X" % OUT2}

# ---- step_cursor_rewind (H'22AA50) ------------------------------------
FIVE = [(FSTEP, F3_5, MOVE), (F100, F3_5, STITCH), (F10, FN3_5, MOVE),
        (F2, F1, (0x0A, 0x62, 0, 0, 0)), (F0, F0, STOP)]

for nm, kw in (
        ("past-the-end",    dict(edca=0x00000009, e69a=0x0005, path=FIVE)),
        ("at-the-end",      dict(edca=0x00000006, e69a=0x0005, path=FIVE)),
        ("one-before",      dict(edca=0x00000005, e69a=0x0005, path=FIVE)),
        ("from-one",        dict(edca=0x00000001, e69a=0x0005, path=FIVE)),
        ("from-two",        dict(edca=0x00000002, e69a=0x0005, path=FIVE)),
        ("from-three",      dict(edca=0x00000003, e69a=0x0005, path=FIVE)),
        ("cursor-zero",     dict(edca=0x00000000, e69a=0x0005, path=FIVE)),
        ("cursor-negative", dict(edca=0xFFFFFFFF, e69a=0x0005, path=FIVE)),
        ("empty-path",      dict(edca=0x00000001, e69a=0x0000, path=FIVE)),
        ("one-step-path",   dict(edca=0x00000001, e69a=0x0001, path=FIVE)),
        ("long-path",       dict(edca=0x00000002, e69a=0x000A, path=FIVE))):
    add("step_cursor_rewind/" + nm, 0x22AA50, "step_cursor_rewind", kw)

for c in cases:
    if c["name"].startswith("step_cursor_rewind/"):
        c["original"]["regs"] = {"er6": "H'%08X" % CUR}
        c["rebuilt"]["regs"] = {"er0": "H'%08X" % CUR}

# ---- design_step_read (H'227394) --------------------------------------
# H'04E752 CLEAR keeps H'21CF70 out of it; SET runs the real reader, which
# is what the two "live" cases do.
for nm, kw in (
        ("plain",           dict(e75e=100, e760=3, ecmd=(0x02, 0, 0, 0, 0))),
        ("carried",         dict(e75e=100, e760=3, e776=F100, e77a=F3_5,
                                 ecmd=(0x02, 0, 0, 0, 0))),
        ("zero-step",       dict(e75e=0, e760=0, ecmd=(0x02, 0, 0, 0, 0))),
        ("zero-step-no-cmd", dict(e75e=0, e760=0, ecmd=(0, 0, 0, 0, 0))),
        ("negative-step",   dict(e75e=0xFF9C, e760=0xFFFD,
                                 ecmd=(0x02, 0, 0, 0, 0))),
        ("all-commands",    dict(e75e=100, e760=3,
                                 ecmd=(0x01, 0x02, 0x0A, 0x62, 0x63))),
        ("gappy-commands",  dict(e75e=100, e760=3,
                                 ecmd=(0x01, 0x00, 0x0A, 0x00, 0x63))),
        ("no-commands",     dict(e75e=100, e760=3, ecmd=(0, 0, 0, 0, 0))),
        ("more-to-come",    dict(e75e=100, e760=3, e76c=0x0001,
                                 ecmd=(0x02, 0, 0, 0, 0))),
        ("more-to-come-far", dict(e75e=100, e760=3, e76c=0x0001, e786=F100,
                                  ecmd=(0x02, 0, 0, 0, 0))),
        ("stale-commands",  dict(e75e=100, e760=3, cmd=(1, 2, 3, 4, 5),
                                 ecmd=(0x02, 0, 0, 0, 0))),
        ("live-reader",     dict(e752=0x0001, e75e=100, e760=3,
                                 ecmd=(0x02, 0, 0, 0, 0))),
        ("live-reader-more", dict(e752=0x0001, e76c=0x0001, e75e=100,
                                  e760=3, ecmd=(0x02, 0, 0, 0, 0))),
        # The two arms that only run when H'21CF70 says the design is over.
        ("live-reader-empty", dict(e752=0x0001, e75e=0, e760=0,
                                   ecmd=(0, 0, 0, 0, 0))),
        ("second-read-empty", dict(e752=0x0000, e76c=0x0001, e75e=100,
                                   e760=3, ecmd=(0x02, 0, 0, 0, 0))),
        ("second-read-empty-zero", dict(e752=0x0000, e76c=0x0001, e75e=0,
                                        e760=0, ecmd=(0, 0, 0, 0, 0))),
        ("second-read-empty-full", dict(e752=0x0000, e76c=0x0001, e75e=100,
                                        e760=3,
                                        ecmd=(0x01, 0x02, 0x0A, 0x62, 0))),
        # The design buffer past its end: H'21CF70 answers zero and the
        # two end-of-design arms run.
        ("buffer-full-zero", dict(e752=0x0001, fb2=0x0001C000, e75e=0,
                                  e760=0, ecmd=(0, 0, 0, 0, 0))),
        ("buffer-full-move", dict(e752=0x0000, e76c=0x0001, fb2=0x0001C000,
                                  e75e=100, e760=3,
                                  ecmd=(0x02, 0, 0, 0, 0))),
        ("buffer-full-move-gap", dict(e752=0x0000, e76c=0x0001,
                                      fb2=0x0001C000, e75e=100, e760=3,
                                      ecmd=(0x01, 0x00, 0x0A, 0, 0))),
        ("buffer-full-move-full", dict(e752=0x0000, e76c=0x0001,
                                       fb2=0x0001C000, e75e=100, e760=3,
                                       ecmd=(0x01, 0x02, 0x0A, 0x62, 0x63))),
        ("buffer-full-mode-1", dict(e752=0x0001, fb2=0x0001C000, fac=0x01,
                                    e75e=0, e760=0, ecmd=(0, 0, 0, 0, 0))),
        ("buffer-full-mode-2", dict(e752=0x0001, fb2=0x0001C000, fac=0x02,
                                    e75e=0, e760=0, ecmd=(0, 0, 0, 0, 0)))):
    add("design_step_read/" + nm, 0x227394, "design_step_read", kw)

for c in cases:
    if c["name"].startswith("design_step_read/"):
        c["original"]["regs"] = {"er6": "H'%08X" % OUT1}
        c["original"]["stack"] = {"H'0004": "4:H'%08X" % OUT2}
        c["rebuilt"]["regs"] = {"er0": "H'%08X" % OUT1,
                                "er1": "H'%08X" % OUT2}

# ---- curve_emit (H'229790) --------------------------------------------
# path_smooth calls this to lay a cut corner down as a satin rail over the
# four control points P0..P3 at H'04E78C..H'04E7A8. It is driven directly
# here over a range of polygons -- straight, gently curved and sharply
# turned, perturbed and not -- because path_smooth reaches it at only one
# geometry, and the loop's per-step coordinates only reach memory when the
# motor actually walks, so every point is kept inside move_to_target's
# +-3400 range.
def curve_emit_seed(p0, p1, p2, p3, ee9a=F0, ee98=0x0000, eeb4=F1, eeb8=F1,
                    e7b4=0x40A00000, e7ca=0x40490FDC, e7b8=0x0000):
    s = seeds(e78c=fbits(p0[0]), e79c=fbits(p0[1]),
              e790=fbits(p1[0]), e7a0=fbits(p1[1]),
              e798=fbits(p3[0]), e7a8=fbits(p3[1]),
              ee9a=ee9a, ee98=ee98, eeb4=eeb4, eeb8=eeb8, e7ca=e7ca, e7b8=e7b8)

    def put(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            s["H'%06X" % (a + i)] = "H'%02X" % ((v >> sh) & 0xFF)

    # seeds() forces P2 and the base H'04E7B4 to fixed values; curve_emit
    # reads all three, so set them for real.
    put(0x04E794, fbits(p2[0]))            # X2
    put(0x04E7A4, fbits(p2[1]))            # Y2
    put(0x04E7B4, e7b4)                    # the per-step advance and divisor
    return s


for nm, kw in (
        ("straight",
         dict(p0=(0, 0), p1=(10, 0), p2=(20, 0), p3=(30, 0))),
        ("straight-perturbed",
         dict(p0=(0, 0), p1=(10, 0), p2=(20, 0), p3=(30, 0), ee9a=fbits(0.1))),
        ("gentle-curve",
         dict(p0=(0, 0), p1=(10, 4), p2=(22, 6), p3=(34, 4))),
        ("corner",
         dict(p0=(0, 0), p1=(15, 0), p2=(15, 15), p3=(0, 15))),
        ("sharp-turn",
         dict(p0=(0, 0), p1=(20, 0), p2=(2, 3), p3=(0, 20))),
        ("right-angle",
         dict(p0=(-20, 0), p1=(0, 0), p2=(0, 20), p3=(20, 20))),
        ("raw-distance",
         dict(p0=(0, 0), p1=(10, 5), p2=(24, 6), p3=(34, 2),
              ee9a=fbits(0.2), ee98=0x0001)),
        ("no-final-p3",
         dict(p0=(0, 0), p1=(12, 3), p2=(24, 3), p3=(34, 0), e7b8=0x0001)),
        ("short-p1p2",
         dict(p0=(-10, 0), p1=(10, 8), p2=(11, 9), p3=(30, 20))),
        ("negatives",
         dict(p0=(-30, -20), p1=(-15, -5), p2=(-3, -8), p3=(-25, -18))),
        ("scaled",
         dict(p0=(6, -4), p1=(14, 3), p2=(24, 4), p3=(32, 1),
              eeb4=fbits(1.5), eeb8=fbits(0.75), ee9a=fbits(0.1))),
        ("few-steps",
         dict(p0=(0, 0), p1=(6, 1), p2=(12, 1), p3=(18, 0), e7b4=fbits(8.0))),
        ("more-steps",
         dict(p0=(0, 0), p1=(10, 4), p2=(22, 6), p3=(34, 4), e7b4=fbits(3.0))),
        ("perturbed-corner",
         dict(p0=(0, 0), p1=(15, 0), p2=(15, 15), p3=(0, 15),
              ee9a=fbits(0.15))),
        ("half-turn",
         dict(p0=(0, 0), p1=(20, 2), p2=(1, 1), p3=(20, -2))),
        ("wide-turn",
         dict(p0=(-25, 0), p1=(-8, 12), p2=(8, 12), p3=(25, 0)))):
    cases.append({
        "name": "curve_emit/" + nm,
        "seed": curve_emit_seed(**kw),
        "original": {"addr": "H'229790"},
        "rebuilt": {"symbol": "_curve_emit"},
        "steps": 200000000})

# ---- outer_max / outer_min (H'207B3E / H'207BAC) ----------------------
# The design-extent edge helpers: the far or near of four floats, pushed out
# by ten. The module hands the first value in ER6 and the other three
# stacked (the routine's two-slot prologue reads them at @(H'0C/10/14));
# the rebuild takes four ordinary arguments, so ER0/ER1/ER2 and one stacked
# slot. Compared by the returned float over vectors that put the edge at
# each position, tie it, and mix the signs.
_EXTENT_VECS = [
    ("v0-max", (30.0, 10.0, 20.0, 5.0)),
    ("v1-max", (10.0, 40.0, 20.0, 5.0)),
    ("v2-max", (10.0, 20.0, 55.0, 5.0)),
    ("v3-max", (10.0, 20.0, 5.0, 70.0)),
    ("all-equal", (25.0, 25.0, 25.0, 25.0)),
    ("tie-top", (40.0, 40.0, 10.0, 5.0)),
    ("negatives", (-30.0, -10.0, -50.0, -5.0)),
    ("mixed", (-40.0, 60.0, -20.0, 15.0)),
    ("zeros", (0.0, 0.0, 0.0, 0.0)),
    ("near-zero", (0.001, -0.002, 0.0, -0.0005)),
    ("v0-min", (-70.0, 10.0, 20.0, 5.0)),
    ("small-span", (12.25, 12.5, 12.0, 12.75)),
    ("large", (3000.0, -3000.0, 1500.0, -1500.0)),
    ("fractional", (1.5, -2.5, 3.25, -0.75)),
]
for _sym, _addr in (("outer_max", "H'207B3E"), ("outer_min", "H'207BAC")):
    for nm, (a, b, c, d) in _EXTENT_VECS:
        va, vb, vc, vd = (fbits(a), fbits(b), fbits(c), fbits(d))
        cases.append({
            "name": _sym + "/" + nm,
            "seed": seeds(),
            "original": {"addr": _addr,
                         "regs": {"er6": "H'%08X" % va},
                         "stack": {"H'0004": "4:H'%08X" % vb,
                                   "H'0008": "4:H'%08X" % vc,
                                   "H'000C": "4:H'%08X" % vd},
                         "result": "er6"},
            "rebuilt": {"symbol": "_" + _sym,
                        "regs": {"er0": "H'%08X" % va,
                                 "er1": "H'%08X" % vb,
                                 "er2": "H'%08X" % vc},
                        "stack": {"H'0004": "4:H'%08X" % vd},
                        "result": "er0"},
            "steps": 40000000})

# ---- pair_min_mag (H'205388) ------------------------------------------
# Locks a pair of floats to the smaller magnitude, each keeping its sign.
# Seed the two at scratch RAM (H'05EF10 / H'05EF14, both in the block seeds()
# clears), hand the routine their addresses -- the first in ER6 and the
# second stacked for the original, ER0/ER1 for the rebuild -- and compare the
# two words it writes back.
_PA, _PB = 0x0005EF10, 0x0005EF14
for nm, (a, b) in (
        ("a-smaller", (10.0, 40.0)),
        ("b-smaller", (55.0, 12.0)),
        ("equal", (25.0, 25.0)),
        ("equal-opposite", (25.0, -25.0)),
        ("both-negative", (-30.0, -12.0)),
        ("a-neg-b-pos", (-8.0, 20.0)),
        ("a-pos-b-neg", (30.0, -5.0)),
        ("zero-a", (0.0, 15.0)),
        ("zero-b", (15.0, 0.0)),
        ("neg-zero-a", (-0.0, 15.0)),
        ("tiny", (0.001, -0.0005)),
        ("large", (3000.0, -1500.0))):
    sd = dict(seeds())
    for addr, v in ((_PA, fbits(a)), (_PB, fbits(b))):
        for i, sh in enumerate((24, 16, 8, 0)):
            sd["H'%06X" % (addr + i)] = "H'%02X" % ((v >> sh) & 0xFF)
    cases.append({
        "name": "pair_min_mag/" + nm,
        "seed": sd,
        "original": {"addr": "H'205388",
                     "regs": {"er6": "H'%08X" % _PA},
                     "stack": {"H'0004": "4:H'%08X" % _PB}},
        "rebuilt": {"symbol": "_pair_min_mag",
                    "regs": {"er0": "H'%08X" % _PA, "er1": "H'%08X" % _PB}},
        "steps": 40000000})

# ---- extent_fits (H'208388) -------------------------------------------
# Does the design's rotated box fit the region? Seed the item record (scale,
# rotation and mirror at H'02001C+0/1/5/6, the two offsets at +C/+E), the two
# design dimensions the H'0201DC index reaches in the H'028ECE / H'028F06
# tables, and the region limits at H'0203E8 / H'0203EA, then compare the
# byte it answers with. It reads globals and writes none, so the answer is
# the whole of the comparison.
def extent_seed(x=50, y=50, rot=36, mir=0, w1=100, w2=80,
                v28=0, v2a=0, e8=300, ea=300, tbl=0):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, (v >> 8) & 0xFF); b(a + 1, v & 0xFF)

    b(0x02001C, x); b(0x02001D, y); b(0x020021, mir); b(0x020022, rot)
    b(0x0201DC, tbl)
    w(0x028ECE + 2 * tbl, w1); w(0x028F06 + 2 * tbl, w2)
    w(0x020028, v28 & 0xFFFF); w(0x02002A, v2a & 0xFFFF)
    w(0x0203E8, e8); w(0x0203EA, ea)
    return s


for nm, kw in (
        ("centred-fits",     dict()),
        ("tight-region",     dict(e8=100, ea=100)),
        ("narrow-y",         dict(ea=90)),
        ("rotated-45",       dict(rot=45)),
        ("rotated-min",      dict(rot=0)),
        ("rotated-max",      dict(rot=72)),
        ("mirror-on",        dict(mir=1)),
        ("mirror-rotated",   dict(mir=1, rot=54)),
        ("scaled-up",        dict(x=150, y=120)),
        ("scaled-down",      dict(x=10, y=10)),
        ("zero-width",       dict(w1=0)),
        ("zero-height",      dict(w2=0)),
        ("offset-centre",    dict(v28=20, v2a=-15)),
        ("offset-out",       dict(v28=40, e8=200)),
        ("big-design",       dict(w1=260, w2=240)),
        ("skinny",           dict(w1=200, w2=8)),
        # x-field and y-field differ, and the box fits under the true x
        # scale but not under the y one -- so which field scales x decides.
        ("x-scale-decides",  dict(x=50, y=100, w1=160, w2=30, e8=200, ea=200)),
        # rotated a half turn and shifted left, so corner A's x alone falls
        # below zero while every other bound holds.
        ("corner-a-off-left", dict(rot=72, v28=-25)),
        ("second-item",      dict()),
        ("index-nonzero",    dict(tbl=3, w1=140, w2=110))):
    kw2 = dict(kw)
    it = 2 if nm == "second-item" else 0
    s = extent_seed(**kw2) if it == 0 else None
    if it != 0:
        # rebuild the seed at a different record slot
        base = seeds(item=it)
        s = dict(base)

        def _b(a, v, _s=s):
            _s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

        def _w(a, v):
            _b(a, (v >> 8) & 0xFF); _b(a + 1, v & 0xFF)
        _b(0x02001C + it * 16, 60); _b(0x02001D + it * 16, 60)
        _b(0x020021 + it * 16, 0); _b(0x020022 + it * 16, 40)
        _b(0x0201DC + it * 0x12, 0)
        _w(0x028ECE, 90); _w(0x028F06, 70)
        _w(0x020028 + it * 16, 0); _w(0x02002A + it * 16, 0)
        _w(0x0203E8, 300); _w(0x0203EA, 300)
    cases.append({
        "name": "extent_fits/" + nm,
        "seed": s,
        "original": {"addr": "H'208388", "result": "r6l"},
        "rebuilt": {"symbol": "_extent_fits", "result": "r0l"},
        "steps": 40000000})

# ---- fits_x / fits_y (H'208BDE / H'208F9A) ----------------------------
# Does the design box, at its current position and a mode-tweaked rotation,
# still clear the x (or y) region edge? Seed the record, the two design
# dimensions, the position and edge and the state, hand mode in ER6/ER0, and
# compare the byte. Some cases sit inside the edge and some overflow it; two
# per axis exercise the position/state short-circuits.
def fits_seed(x=50, y=50, w1=40, w2=40, rot=36, mir=0,
              xpos=0, ypos=0, e8=3000, ea=3000, state=0):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, (v >> 8) & 0xFF); b(a + 1, v & 0xFF)
    b(0x02001C, x); b(0x02001D, y); b(0x020021, mir); b(0x020022, rot)
    b(0x0201DC, 0); w(0x028ECE, w1); w(0x028F06, w2)
    w(0x020028, xpos & 0xFFFF); w(0x02002A, ypos & 0xFFFF)
    w(0x0203E8, e8); w(0x0203EA, ea); b(0x0203D7, state)
    return s


for sym, addr, tag, seedkw, mode in (
        ("fits_x", "H'208BDE", "fits",       dict(xpos=0, e8=3000), 0),
        ("fits_x", "H'208BDE", "overflow",   dict(xpos=290, e8=2600), 0),
        ("fits_x", "H'208BDE", "mode1",      dict(xpos=40, e8=2800), 1),
        ("fits_x", "H'208BDE", "mirror",     dict(mir=1, xpos=40, e8=2800), 0),
        ("fits_x", "H'208BDE", "rotated",    dict(rot=45, xpos=60, e8=2500), 0),
        ("fits_x", "H'208BDE", "big-design", dict(w1=260, w2=240, e8=2000), 0),
        ("fits_x", "H'208BDE", "guard-hi",   dict(xpos=100, state=7, e8=500), 0),
        ("fits_x", "H'208BDE", "guard-lo",   dict(xpos=-100, state=3, e8=500), 0),
        ("fits_y", "H'208F9A", "fits",       dict(ypos=0, ea=3000), 0),
        ("fits_y", "H'208F9A", "overflow",   dict(ypos=290, ea=2600), 0),
        ("fits_y", "H'208F9A", "mode1",      dict(ypos=40, ea=2800), 1),
        ("fits_y", "H'208F9A", "mirror",     dict(mir=1, ypos=40, ea=2800), 0),
        ("fits_y", "H'208F9A", "rotated",    dict(rot=54, ypos=60, ea=2500), 0),
        ("fits_y", "H'208F9A", "guard-hi",   dict(ypos=100, state=5, ea=500), 0),
        ("fits_y", "H'208F9A", "guard-lo",   dict(ypos=-100, state=2, ea=500), 0),
        # boundary cases: a rotated design with the position placed so the
        # fit/overflow decision turns on the projection, catching body
        # mutants. Edges swept in small steps across the boundary.
        ("fits_x", "H'208BDE", "tight-928", dict(w1=100, w2=60, rot=45, xpos=80, e8=928), 0),
        ("fits_x", "H'208BDE", "tight-934", dict(w1=100, w2=60, rot=45, xpos=80, e8=934), 0),
        ("fits_x", "H'208BDE", "tight-940", dict(w1=100, w2=60, rot=45, xpos=80, e8=940), 0),
        ("fits_x", "H'208BDE", "tight-946", dict(w1=100, w2=60, rot=45, xpos=80, e8=946), 0),
        ("fits_x", "H'208BDE", "tight-m1",  dict(w1=100, w2=60, rot=45, xpos=80, e8=980), 1),
        ("fits_x", "H'208BDE", "tight-m1b", dict(w1=100, w2=60, rot=45, xpos=80, e8=1010), 1),
        ("fits_x", "H'208BDE", "tight-r20", dict(w1=100, w2=60, rot=20, xpos=80, e8=980), 0),
        ("fits_x", "H'208BDE", "tight-r20b",dict(w1=100, w2=60, rot=20, xpos=80, e8=1000), 0),
        ("fits_x", "H'208BDE", "tight-neg", dict(w1=100, w2=60, rot=100, xpos=80, e8=940), 0),
        # rotation field 66 puts branch 1 (ang+rot near 180 deg) on the
        # binding edge, so the first-projection and mode-1 offset show.
        ("fits_x", "H'208BDE", "b1-936", dict(w1=100, w2=60, rot=66, xpos=80, e8=936), 0),
        ("fits_x", "H'208BDE", "b1-940", dict(w1=100, w2=60, rot=66, xpos=80, e8=940), 0),
        ("fits_x", "H'208BDE", "b1-m1-926", dict(w1=100, w2=60, rot=66, xpos=80, e8=926), 1),
        ("fits_x", "H'208BDE", "b1-m1-930", dict(w1=100, w2=60, rot=66, xpos=80, e8=930), 1),
        ("fits_y", "H'208F9A", "tight-928", dict(w1=100, w2=60, rot=45, ypos=80, ea=928), 0),
        ("fits_y", "H'208F9A", "tight-940", dict(w1=100, w2=60, rot=45, ypos=80, ea=940), 0),
        ("fits_y", "H'208F9A", "tight-m1",  dict(w1=100, w2=60, rot=45, ypos=80, ea=980), 1),
        ("fits_y", "H'208F9A", "guard-lo8",  dict(ypos=-100, state=8, ea=500), 0)):
    cases.append({
        "name": sym + "/" + tag,
        "seed": fits_seed(**seedkw),
        "original": {"addr": addr, "regs": {"er6": "H'%08X" % mode},
                     "result": "r6l"},
        "rebuilt": {"symbol": "_" + sym, "regs": {"er0": "H'%08X" % mode},
                    "result": "r0l"},
        "steps": 40000000})

# ---- travel_room (H'2082DE) -------------------------------------------
# Is the motor still short of a region bound? Seed the four region words and
# the two motor-position registers, hand the routine mode (ER6 / stacked) and
# which (a stacked word / ER1), and compare the byte. Bounds: up_x=E8+E0,
# lo_x=E0-E8, up_y=E2+EA, lo_y=E2-EA -- here 1200/800 and 1150/850.
def travel_seed(fd54=900, fd56=900, e8=200, e0v=1000, e2v=1000, ea=150):
    s = dict(seeds())

    def w(a, v):
        s["H'%06X" % a] = "H'%02X" % ((v >> 8) & 0xFF)
        s["H'%06X" % (a + 1)] = "H'%02X" % (v & 0xFF)
    w(0x0203E8, e8); w(0x0203E0, e0v); w(0x0203E2, e2v); w(0x0203EA, ea)
    w(0xFFFD54, fd54 & 0xFFFF); w(0xFFFD56, fd56 & 0xFFFF)
    return s


for nm, mode, which, kw in (
        ("x-up-room",    1, 1, dict(fd54=900)),
        ("x-up-limit",   1, 1, dict(fd54=1300)),
        ("x-up-exact",   1, 1, dict(fd54=1200)),
        ("x-lo-room",    1, 0, dict(fd54=900)),
        ("x-lo-limit",   1, 0, dict(fd54=700)),
        ("x-lo-exact",   1, 0, dict(fd54=800)),
        ("y-up-room",    2, 1, dict(fd56=900)),
        ("y-up-limit",   2, 1, dict(fd56=1200)),
        ("y-lo-room",    2, 0, dict(fd56=900)),
        ("y-lo-limit",   2, 0, dict(fd56=800)),
        ("neg-x-room",   1, 1, dict(fd54=-500)),
        ("mode-zero",    0, 1, dict()),
        ("mode-three",   3, 1, dict())):
    cases.append({
        "name": "travel_room/" + nm,
        "seed": travel_seed(**kw),
        "original": {"addr": "H'2082DE",
                     "regs": {"er6": "H'%08X" % mode},
                     "stack": {"H'0004": "2:H'%04X" % which},
                     "result": "r6l"},
        "rebuilt": {"symbol": "_travel_room",
                    "regs": {"er0": "H'%08X" % mode, "er1": "H'%08X" % which},
                    "result": "r0l"},
        "steps": 40000000})

# ---- hoop_place (H'20398C) --------------------------------------------
# The module's largest routine. H'FFFEEA sequences it (0 positions the
# design, 1 starts motion, 2 steps it) and H'0203D7 selects the case. Seed a
# small design that fits a large region so the positioning deltas clear the
# ten-unit threshold and the case bodies actually run, drive each phase and
# state, and compare the motor-position registers and position tables it
# writes. FFFED2/FFFED3 are held above one on the positioning cases so the
# motion hand-off is skipped and the state machine is what gets measured.
def hoop_seed(d7=1, feea=0, fed6=1, fef8=0, fed2=2, fed3=2,
              x=50, y=50, w1=40, w2=40, rot=36, mir=0,
              e8=250, ea=150, e0v=1200, e2v=1000,
              d50=500, d52=500, d54=500, d56=500, d4e=6,
              px=0, py=0, fd4a=0, m886=0, m89e=0, m8e8e=0x02):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, (v >> 8) & 0xFF); b(a + 1, v & 0xFF)

    # the design record and the fit geometry (as extent_fits reads it)
    b(0x02001C, x); b(0x02001D, y); b(0x020021, mir); b(0x020022, rot)
    b(0x0201DC, 0)
    w(0x028ECE, w1); w(0x028F06, w2)
    w(0x020028, px & 0xFFFF); w(0x02002A, py & 0xFFFF)
    w(0x0203E8, e8); w(0x0203EA, ea)
    w(0x0203E0, e0v); w(0x0203E2, e2v)
    # the sequencing and gate bytes
    b(0xFFFEF8, fef8); b(0xFFFED6, fed6); b(0xFFFEEA, feea); b(0x0203D7, d7)
    b(0xFFFED2, fed2); b(0xFFFED3, fed3)
    w(0xFFFED4, 0x0000)
    # the motor-position registers, and the stepping-phase inputs
    w(0xFFFD50, d50); w(0xFFFD52, d52); w(0xFFFD54, d54); w(0xFFFD56, d56)
    w(0xFFFD4E, d4e)
    b(0xFFFD4A, fd4a); b(0x020886, m886); b(0x02089E, m89e); b(0x028E8E, m8e8e)
    b(0x020889, 0x00)
    return s


_cases = []
# positioning phase: FFFEEA = 0, one per state 1..10
for st in range(1, 11):
    _cases.append(("pos-%d" % st, dict(d7=st, feea=0)))
# a couple of positioning cases that reach the motion hand-off
_cases.append(("pos-1-motion", dict(d7=1, feea=0, fed2=0, fed3=0)))
# state 2 with the motor position near the top bound, so its carry loop fires
_cases.append(("pos-2-clamp", dict(d7=2, feea=0, d52=1130, d50=930)))
# motion-start phase: FFFEEA = 1
_cases.append(("motion-start", dict(feea=1, fed2=0, fed3=0)))
_cases.append(("motion-blocked", dict(feea=1, fed2=2, fed3=0)))
# stepping phase: FFFEEA = 2, FFFD4A set, one per tail state 1..8
for st in range(1, 9):
    _cases.append(("step-%d" % st, dict(d7=st, feea=2, fed2=0, fed3=0, fd4a=1)))
# stepping edge: FFFD4A clear takes the reset path
_cases.append(("step-reset", dict(feea=2, fed2=0, fed3=0, fd4a=0, m8e8e=0x02)))
# entry gates
_cases.append(("gate-nofit", dict(feea=0, w1=260, w2=240)))   # extent_fits == 0
_cases.append(("gate-fed6-clear", dict(feea=0, fed6=0)))
_cases.append(("gate-fef8-set", dict(feea=0, fef8=1)))
_cases.append(("phase-blocked", dict(feea=2, fed2=2)))
for nm, kw in _cases:
    cases.append({
        "name": "hoop_place/" + nm,
        "seed": hoop_seed(**kw),
        "original": {"addr": "H'20398C"},
        "rebuilt": {"symbol": "_hoop_place"},
        "steps": 400000000})

# ---- hoop_nudge (H'203380) --------------------------------------------
# The sibling positioner: ten directional nudges gated by fits_x / fits_y and
# travel_room, each moving the position and display registers a unit (ten on
# the display) or setting the blocked flag. Reuses hoop_seed; a small design
# in a roomy region fits, so the nudges move, and a big design blocks.
_ncases = []
for st in range(1, 11):
    _ncases.append(("nudge-%d" % st, dict(d7=st, feea=0)))
# a big design that overflows, so fits_x/fits_y refuse and the flag is set
_ncases.append(("blocked-1", dict(d7=1, feea=0, w1=260, w2=240)))
_ncases.append(("blocked-3", dict(d7=3, feea=0, w1=260, w2=240)))
# the motor pinned at a bound, so travel_room refuses the display step
_ncases.append(("no-room-1", dict(d7=1, feea=0, d56=1150)))
# the motor placed so the down/right steps have room and run their display
# updates (travel_room's lower bounds are around 850)
_ncases.append(("room-5", dict(d7=5, feea=0, d56=1000)))
_ncases.append(("room-4", dict(d7=4, feea=0, d56=1000, d54=1000)))
# motion hand-off, re-run and finish phases
_ncases.append(("motion", dict(feea=1, fed2=0, fed3=0)))
_ncases.append(("rerun", dict(feea=2, d7=5, fed2=0, fed3=0)))
_ncases.append(("finish", dict(feea=2, d7=0xFF, fed2=0, fed3=0)))
_ncases.append(("finish-blocked", dict(feea=2, d7=0xFF, fed2=2, fed3=0)))
_ncases.append(("gate-nofit", dict(feea=0, w1=260, w2=240, e8=120, ea=120)))
_ncases.append(("gate-fed6", dict(feea=0, fed6=0)))
for nm, kw in _ncases:
    cases.append({
        "name": "hoop_nudge/" + nm,
        "seed": hoop_seed(**kw),
        "original": {"addr": "H'203380"},
        "rebuilt": {"symbol": "_hoop_nudge"},
        "steps": 400000000})

# ---- settings_poll (H'2096B0) -----------------------------------------
# Poll the design record for a change against its shadow at H'020426. Seed
# the record, the eleven shadow bytes, the H'0201DF table entry and the
# H'FFFEFB reload flag; compare the returned byte and the shadow bytes it
# writes. item_record_valid accepts only a record of fixed constants, so a
# change returns 1 (and reloads) only when the record is NOT that.
_POLL = [(0, 0x020426), (1, 0x020427), (2, 0x02042A), (3, 0x02042B),
         (4, 0x02042C), (5, 0x020428), (6, 0x020429), (7, 0x02042D),
         (8, 0x02042E), (0xB, 0x020430), (0xA, 0x020431)]
_VALID_REC = [0x32, 0x32, 0x32, 0x32, 0x5F, 0x00, 0x24, 0x32, 0x32,
              0x00, 0x00, 0x00, 0, 0, 0, 0]


def poll_seed(rec=None, shadow_over=None, fefb=0, table=0):
    rec = list(_VALID_REC) if rec is None else rec
    s = dict(seeds(item=0))

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    b(0x020422, 0); b(0x0201DF, table); b(0xFFFEFB, fefb)
    for off, v in enumerate(rec):
        b(0x02001C + off, v)
    for off, sh in _POLL:
        b(sh, rec[off])                 # shadows default to matching
    for sh, v in (shadow_over or {}).items():
        b(sh, v)
    return s


_invalid = list(_VALID_REC); _invalid[6] = 0x99    # breaks item_record_valid
for nm, kw in (
        # table=2 skips a field loop that would otherwise return 1
        ("table-skip",      dict(table=2, rec=list(_invalid),
                                 shadow_over={0x020426: 0x77})),
        # field 0 reads rec+0: rec+1 differs but its shadow matches, so only a
        # mutant that reads the wrong byte would fire
        ("f0-mapping",      dict(rec=[0x32, 0x55, 0x32, 0x32, 0x5F, 0x00,
                                      0x24, 0x32, 0x32, 0, 0, 0, 0, 0, 0, 0])),
        ("reload-valid",    dict(fefb=1)),
        ("reload-invalid",  dict(fefb=1, rec=list(_invalid))),
        ("no-change",       dict()),
        ("f0-invalid",      dict(rec=list(_invalid), shadow_over={0x020426: 0x77})),
        ("f0-valid",        dict(shadow_over={0x020426: 0x77})),
        ("f5-invalid",      dict(rec=list(_invalid), shadow_over={0x020428: 0x77})),
        ("f8-invalid",      dict(rec=list(_invalid), shadow_over={0x02042E: 0x77})),
        ("fB-invalid",      dict(rec=list(_invalid), shadow_over={0x020430: 0x77})),
        ("fA-invalid",      dict(rec=list(_invalid), shadow_over={0x020431: 0x77})),
        ("multi-invalid",   dict(rec=list(_invalid),
                                 shadow_over={0x020427: 0x77, 0x020429: 0x66})),
        ("change-but-valid", dict(shadow_over={0x02042C: 0x77}))):
    cases.append({
        "name": "settings_poll/" + nm,
        "seed": poll_seed(**kw),
        "original": {"addr": "H'2096B0", "result": "r6l"},
        "rebuilt": {"symbol": "_settings_poll", "result": "r0l"},
        "steps": 40000000})

# ---- the link finalise trio (H'2020C4 / H'202152 / H'2021E4) ----------
# Each writes fixed values to the card-work RAM. Poison the regions they
# touch so the writes are a visible change, seed what they read, and compare
# the memory left behind.
def link_seed(fefc=0, slot=3, extra=None):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    b(0x020422, 0)                    # item 0
    b(0xFFFEEC, fefc)
    # poison every target region with 0x5A
    for base, n in ((0x0201DC, 0x20), (0x024080, 0x40), (0x0240B8, 0x40),
                    (0x024455, 0x30), (0x024460, 0x40), (0x024480, 0x60),
                    (0x0244A2, 0x40), (0x0244BE, 0x40)):
        for i in range(n):
            b(base + i, 0x5A)
    b(0x0201DC, slot)                 # the slot card_bufs_clear indexes by
    for a, v in (extra or {}).items():
        b(a, v)
    return s


for sym, addr, kw in (
        ("record_reset",    "H'2020C4", dict(fefc=0x00)),
        ("record_reset",    "H'2020C4", dict(fefc=0x08)),
        ("card_bufs_clear", "H'202152", dict(slot=3)),
        ("card_bufs_clear", "H'202152", dict(slot=0)),
        ("card_header_init", "H'2021E4", dict())):
    tag = ("cmd8" if kw.get("fefc") == 8 else "plain") if sym == "record_reset" \
        else ("slot%d" % kw.get("slot", 0) if sym == "card_bufs_clear" else "init")
    cases.append({
        "name": sym + "/" + tag,
        "seed": link_seed(**kw),
        "original": {"addr": addr},
        "rebuilt": {"symbol": "_" + sym},
        "steps": 40000000})

# ---- the session-slot layer (H'2191F4/217E78/218968/218D12/2180A8) ----
# These stand on the stream/card leaves that are C already, so a correct
# transcription always matches; the seeds are shaped so the mutants are
# observable while the stream loops stay short.
def slot_seed(**over):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    # a seedable RAM window so slot records land where we control them
    l(0x000208EE, 0x00000000)
    l(0x00021CB4, 0x00028800)
    b(0x00020D14, 0)                 # optional-pointer gates off by default
    b(0x00020D13, 0)
    l(0x00021DD6 - 2, 0)             # region_clear: 021DD6 = 0 (no flash)
    for a, v in over.items():
        (l if a[0] == 'l' else b)(int(a[1:], 16), v)
    return s


# slot_load_valid: control the record's +2 pointer at src = idx*64 + window
def _slot_load_case(nm, idx, ptr):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    src = (idx << 6) + 0x00028800
    for i in range(0x40):
        b(src + i, 0x5A)             # fill the record
    for i, sh in enumerate((24, 16, 8, 0)):  # record+2 = the pointer
        b(src + 2 + i, (ptr >> sh) & 0xFF)
    for i in range(0x40):
        b(0x00020D04 + i, 0x00)     # poison the destination
    cases.append({
        "name": "slot_load_valid/" + nm, "seed": s,
        "original": {"addr": "H'217E78", "regs": {"er6": "H'%08X" % idx},
                     "result": "r6"},
        "rebuilt": {"symbol": "_slot_load_valid",
                    "regs": {"er0": "H'%08X" % idx}, "result": "r0"},
        "steps": 40000000})


_slot_load_case("valid-idx0", 0, 0x00123456)
_slot_load_case("invalid-idx0", 0, 0xE0000000)
_slot_load_case("valid-idx2", 2, 0x00ABCDEF)
_slot_load_case("boundary", 0, 0x00DFFFFF)
_slot_load_case("just-over", 0, 0x00E00000)

# region_defaults: 021DD6 = 0 -> region_clear returns 0 -> answer 0
cases.append({
    "name": "region_defaults/no-region", "seed": slot_seed(),
    "original": {"addr": "H'2191F4", "result": "r6"},
    "rebuilt": {"symbol": "_region_defaults", "result": "r0"},
    "steps": 40000000})


# slot_pointers_check: the 0x14-byte pointer block copied from src = the
# mode's H'020D0x pointer + window; control the five pointers it checks.
def _ptr_check_case(nm, mode, ptrs, d14=0, d13=0):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00020D06, 0); l(0x00020D0A, 0); l(0x00020D0E, 0)  # src = 0 + window
    b(0x00020D14, d14); b(0x00020D13, d13)
    for i in range(0x14):
        b(0x00028800 + i, 0x00)
    for k, p in enumerate(ptrs):               # five longwords at the window
        l(0x00028800 + 4 * k, p)
    for i in range(0x18):
        b(0x00021B8A + i, 0xA5)                # poison the destination block
    cases.append({
        "name": "slot_pointers_check/" + nm, "seed": s,
        "original": {"addr": "H'2180A8", "regs": {"er6": "H'%08X" % mode},
                     "result": "r6"},
        "rebuilt": {"symbol": "_slot_pointers_check",
                    "regs": {"er0": "H'%08X" % mode}, "result": "r0"},
        "steps": 40000000})


_V = 0x00100000
_ptr_check_case("all-ok", 0, [_V, _V, _V, _V, _V])
_ptr_check_case("first-bad", 0, [0xE0000000, _V, _V, _V, _V])
_ptr_check_case("third-bad", 0, [_V, _V, 0xFF000000, _V, _V])
_ptr_check_case("mode1-ok", 1, [_V, _V, _V, _V, _V])
_ptr_check_case("mode2-ok", 2, [_V, _V, _V, _V, _V])
_ptr_check_case("gated-4-bad", 0, [_V, _V, _V, 0xE0000000, _V], d14=1)
_ptr_check_case("gated-4-off", 0, [_V, _V, _V, 0xE0000000, _V], d14=0)
_ptr_check_case("gated-5-bad", 0, [_V, _V, _V, _V, 0xE0000000], d14=1, d13=1)
_ptr_check_case("second-bad", 0, [_V, 0xE0000000, _V, _V, _V])


# mode 0 must read its own source pointer (H'020D06), distinct from mode 1's:
# mode 0's block is all-valid, mode 1's (at a different source) has a bad one.
def _ptr_distinct_case():
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00020D06, 0x000000)          # mode 0 -> window + 0   = H'028800
    l(0x00020D0A, 0x000200)          # mode 1 -> window + 200 = H'028A00
    for k in range(5):
        l(0x00028800 + 4 * k, _V)            # mode 0's block: all valid
    l(0x00028A00 + 0, 0xE0000000)            # mode 1's block: first bad
    for k in range(1, 5):
        l(0x00028A00 + 4 * k, _V)
    for i in range(0x18):
        b(0x00021B8A + i, 0xA5)
    cases.append({
        "name": "slot_pointers_check/mode0-distinct", "seed": s,
        "original": {"addr": "H'2180A8", "regs": {"er6": "H'00000000"},
                     "result": "r6"},
        "rebuilt": {"symbol": "_slot_pointers_check",
                    "regs": {"er0": "H'00000000"}, "result": "r0"},
        "steps": 40000000})


_ptr_distinct_case()


# stream_load: read one/two short blocks into H'028F48. Keep lengths small
# and seeks zero so the stream loops are short.
def _stream_load_case(nm, mode, d1a=4, d1e=4, f40=0):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00028F40, f40)
    l(0x00020D1A, d1a); l(0x00020D1E, d1e)
    l(0x00021B96, 0); l(0x00021B9A, 0)       # seeks zero
    l(0x00020D06, 0)                         # stream base -> window
    cases.append({
        "name": "stream_load/" + nm, "seed": s,
        "original": {"addr": "H'218968", "regs": {"er6": "H'%08X" % mode},
                     "result": "r6"},
        "rebuilt": {"symbol": "_stream_load",
                    "regs": {"er0": "H'%08X" % mode}, "result": "r0"},
        "steps": 40000000})


_stream_load_case("mode0", 0)
_stream_load_case("mode1", 1, d1a=4)
_stream_load_case("mode2", 2, d1e=6)
_stream_load_case("mode1-overrun", 1, d1a=0x1000, f40=0x23B00)
# distinct reach lengths so the 028F44 write must read 020D1A, not 020D1E
_stream_load_case("mode1-reach", 1, d1a=4, d1e=8)
_stream_load_case("mode2-reach", 2, d1a=4, d1e=8)


# slot_header_load: seed a short stream record (header byte 6 = mode 0, so
# stream_sync_mode(0) returns after one record) and a small body.
def _hdr_case(nm, idx, w=2, h=2, mode_byte=0):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00020D06, 0)                      # stream base -> window H'028800
    l(0x00021B8A, 0)                      # seek 0
    # the stream record at H'028800: 7 header bytes, then body
    rec = [0x41, 0x42, 0x43, 0x44, w, h, mode_byte]
    for i in range(w * h + 16):
        rec.append(0x60 + (i & 0x0F))
    for i, v in enumerate(rec):
        b(0x00028800 + i, v)
    for i in range(0x40):
        b(0x0002452E + i, 0x00)           # poison the body destination
    cases.append({
        "name": "slot_header_load/" + nm, "seed": s,
        "original": {"addr": "H'218D12", "regs": {"er6": "H'%08X" % idx},
                     "result": "r6"},
        "rebuilt": {"symbol": "_slot_header_load",
                    "regs": {"er0": "H'%08X" % idx}, "result": "r0"},
        "steps": 60000000})


_hdr_case("idx0-mode0", 0, w=2, h=2, mode_byte=0)
_hdr_case("idx1-mode0", 1, w=3, h=2, mode_byte=0)
_hdr_case("mode10", 0, w=2, h=2, mode_byte=0x10)
_hdr_case("mode20", 0, w=2, h=1, mode_byte=0x20)


# ---- the slot-command handlers (H'219844, H'2198D0) ------------------
# These stand entirely on C sub-calls, so a correct transcription matches on
# any seed that runs to the end; the cases exist to make the glue -- the
# range test, the H'1B stride, which sub-calls run, the stream mode and the
# answer -- visible to the mutants. slot_load_valid copies the slot's
# 64-byte record over H'020D04.., so every field the later steps read
# (H'020D06, H'020D13/14 the stream flags, H'020D1A/1E the block lengths)
# comes OUT of the record -- they have to be seeded in the record at the
# folded source, not at their absolute address, or the copy wipes them. The
# window holds the all-zero stream slot_header_load/stream_load read; the
# header tables are poisoned so the slot_header_load index shows.
def _slotcmd_seed(count, cc0):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    b(0x000208EC, count)                        # design count
    b(0x000208ED, 0x7F)                         # the next byte, distinct, so
    #                                             a count read one byte off shows
    b(0x00021CC0, (cc0 >> 8) & 0xFF)            # stride count, word big-endian
    b(0x00021CC1, cc0 & 0xFF)
    l(0x00028F40, 0)                            # stream fill position 0
    for i in range(0x40):
        b(0x00028800 + i, 0)                    # window: all-zero stream
    for i in range(0x40):                       # mode-1 source block at +200
        b(0x00028A00 + i, 0)
    for i in range(0x20):
        b(0x000244DA + i, 0xFF)                 # poison header tables
    for i in range(0x40):
        b(0x00020D04 + i, 0xFF)                 # poison record buffer
    return s, b, l


def _slotcmd_case(nm, sym, addr, arg, mode, count=4, cc0=0,
                  d14=0, d13=0, d1a=4, d1e=8, d06a=0, ptrblk=False,
                  steps=90000000):
    s, b, l = _slotcmd_seed(count, cc0)
    folded = ((arg - 1) + cc0 * 0x1B) & 0xFFFF
    off = (folded << 6) & 0xFFFF
    if off & 0x8000:
        off -= 0x10000
    src = (off + 0x00028800) & 0xFFFFFF
    for i in range(0x40):
        b(src + i, 0)                           # zero record at the folded src
    if src != 0x00028800:
        # a marker, so a wrong stride or a missing fold loads the window's
        # zeros instead; only when the record is NOT the window itself, or it
        # would poison the pointer block the header seeks on.
        b(src + 0x00, 0x5A)
    l(src + 0x06, d06a)                         # -> H'020D0A, mode-1's source
    b(src + 0x0F, d13)                          # -> H'020D13 stream flag
    b(src + 0x10, d14)                          # -> H'020D14 stream flag
    l(src + 0x16, d1a)                          # -> H'020D1A mode-1 length
    l(src + 0x1A, d1e)                          # -> H'020D1E mode-2 length
    if ptrblk:
        # distinctive pointer block at the mode-1 source (H'028A00), past the
        # seek word so slot_header_load still seeks 0: only the later pointers
        # differ, which shows when the wrong mode is used.
        for i in range(0x04, 0x14):
            b(0x00028A00 + i, 0xC3)
    cases.append({
        "name": sym[1:] + "/" + nm, "seed": s,
        "original": {"addr": addr, "regs": {"er6": "H'%08X" % arg},
                     "stack": {"H'0004": "2:H'%04X" % mode}, "result": "r6"},
        "rebuilt": {"symbol": sym,
                    "regs": {"er0": "H'%08X" % arg, "er1": "H'%08X" % mode},
                    "result": "r0"},
        "steps": steps})


# slot_load_header (H'219844): load record, check pointers(mode), header(0)
_slotcmd_case("in-range", "_slot_load_header", "H'219844", arg=3, mode=0, count=5)
_slotcmd_case("boundary", "_slot_load_header", "H'219844", arg=5, mode=0, count=5)
_slotcmd_case("just-over", "_slot_load_header", "H'219844", arg=6, mode=0, count=5)
_slotcmd_case("arg1", "_slot_load_header", "H'219844", arg=1, mode=0, count=5)
_slotcmd_case("stride", "_slot_load_header", "H'219844", arg=1, mode=0, count=5, cc0=2)
_slotcmd_case("mode1-ptr", "_slot_load_header", "H'219844", arg=3, mode=1,
              count=5, d06a=0x200, ptrblk=True)

# slot_load_stream (H'2198D0): load record, pointers(0), then stream by flag
_slotcmd_case("flag14", "_slot_load_stream", "H'2198D0", arg=3, mode=0,
              count=5, d14=1)
_slotcmd_case("flag13", "_slot_load_stream", "H'2198D0", arg=3, mode=0,
              count=5, d13=1)
_slotcmd_case("noflag", "_slot_load_stream", "H'2198D0", arg=3, mode=0, count=5)
_slotcmd_case("boundary", "_slot_load_stream", "H'2198D0", arg=5, mode=0, count=5)
_slotcmd_case("just-over", "_slot_load_stream", "H'2198D0", arg=6, mode=0, count=5)
_slotcmd_case("stride", "_slot_load_stream", "H'2198D0", arg=1, mode=0,
              count=5, cc0=2, d14=1)
# flag 020D14 held at 2: the ==1 test must not read as "!=0"
_slotcmd_case("flag14-two", "_slot_load_stream", "H'2198D0", arg=3, mode=0,
              count=5, d14=2)
# a mode-1 read the stream cannot satisfy: the answer must be the read's 0,
# not a constant 1
_slotcmd_case("flag14-fail", "_slot_load_stream", "H'2198D0", arg=3, mode=0,
              count=5, d14=1, d1a=0x30000)
# mode carried in the second argument: the pointer check must stay mode 0
_slotcmd_case("mode1-ptr", "_slot_load_stream", "H'2198D0", arg=3, mode=1,
              count=5, d06a=0x200, ptrblk=True)


# ---- stream_seek_ptr (H'2181C2) and slot_load_seek (H'219888) --------
# stream_seek_ptr seeks the stream to the long at H'021B92; slot_load_seek
# loads the slot record, checks its pointers, and seeks there. stream_seek
# writes the position at H'021CAC and clears H'021DD2, both poisoned here so
# the seek shows even when its result is thrown away.
def _seekptr_case(nm, ptr92, ptr96=0):
    s, b, l = _slotcmd_seed(5, 0)
    l(0x00020D06, 0)                       # stream base -> the window
    l(0x00021B92, ptr92)                   # the pointer stream_seek_ptr reads
    l(0x00021B96, ptr96)                   # a different pointer next to it
    l(0x00021CAC, 0xFFFFFFFF)              # poison the stream position
    l(0x00021DD2, 0x5A5A5A5A)              # and the block-mode word
    cases.append({
        "name": "stream_seek_ptr/" + nm, "seed": s,
        "original": {"addr": "H'2181C2", "result": "r6"},
        "rebuilt": {"symbol": "_stream_seek_ptr", "result": "r0"},
        "steps": 40000000})


_seekptr_case("zero", 0)
_seekptr_case("short", 0x10)
_seekptr_case("page-bit", 0x120)
_seekptr_case("distinct", 0x10, ptr96=0x120)   # 021B92 must be read, not 96


def _seek_case(nm, arg, mode, count=5, cc0=0, d06a=0, src1p92=None):
    s, b, l = _slotcmd_seed(count, cc0)
    folded = ((arg - 1) + cc0 * 0x1B) & 0xFFFF
    off = (folded << 6) & 0xFFFF
    if off & 0x8000:
        off -= 0x10000
    src = (off + 0x00028800) & 0xFFFFFF
    for i in range(0x40):
        b(src + i, 0)
    if src != 0x00028800:
        b(src + 0x00, 0x5A)
    l(src + 0x06, d06a)
    l(0x00021CAC, 0xFFFFFFFF)               # poison so the seek shows
    l(0x00021DD2, 0x5A5A5A5A)
    if src1p92 is not None:
        # the mode-1 pointer source (H'028A00): valid pointers, but its
        # H'021B92 seeks somewhere the window's zero does not, so reading the
        # window instead of this source shows in the stream position.
        l(0x00028A00 + 0x08, src1p92)
    cases.append({
        "name": "slot_load_seek/" + nm, "seed": s,
        "original": {"addr": "H'219888", "regs": {"er6": "H'%08X" % arg},
                     "stack": {"H'0004": "2:H'%04X" % mode}, "result": "r6"},
        "rebuilt": {"symbol": "_slot_load_seek",
                    "regs": {"er0": "H'%08X" % arg, "er1": "H'%08X" % mode},
                    "result": "r0"},
        "steps": 90000000})


_seek_case("in-range", arg=3, mode=0)
_seek_case("just-over", arg=6, mode=0)
_seek_case("arg1", arg=1, mode=0)
_seek_case("stride", arg=1, mode=0, cc0=2)
_seek_case("mode1-ptr", arg=3, mode=1, d06a=0x200, src1p92=0x30)


# ---- the one-line alias arms and slot_cmd_remove ---------------------
# stream_pop / stream_pop_arm are stream_get by another name; seed the
# stream position at a known byte and read it back.
def _pop_case(nm, sym, addr, at, byte):
    s, b, l = _slotcmd_seed(5, 0)
    l(0x00021CAC, at)                          # the stream position
    b(at, byte)                                # the byte it points at
    cases.append({
        "name": sym[1:] + "/" + nm, "seed": s,
        "original": {"addr": addr, "result": "r6l"},
        "rebuilt": {"symbol": sym, "result": "r0l"},
        "steps": 40000000})


_pop_case("byte", "_stream_pop", "H'2181DE", 0x00028810, 0x42)
_pop_case("byte", "_stream_pop_arm", "H'2198CA", 0x00028810, 0x9C)

# region_defaults_arm is region_defaults by another name; with no region
# (H'021DD6 = 0, from slot_seed) it answers 0.
cases.append({
    "name": "region_defaults_arm/no-region", "seed": slot_seed(),
    "original": {"addr": "H'219994", "result": "r6"},
    "rebuilt": {"symbol": "_region_defaults_arm", "result": "r0"},
    "steps": 40000000})


# slot_cmd_remove (H'21993E): both gates open (selected over a live region),
# the slot in range and valid, then free the hoop chain and shift the slots
# below it down -- which drops the count at H'0208EC. The index is the bare
# number minus one, no window stride.
def _remove_case(nm, arg, count=5, cca=1, dd6=1, badrec=None, head=0):
    s, b, l = _slotcmd_seed(count, 0)
    b(0x00021CCA, (cca >> 8) & 0xFF); b(0x00021CCB, cca & 0xFF)
    b(0x00021DD6, (dd6 >> 8) & 0xFF); b(0x00021DD7, dd6 & 0xFF)
    idx = (arg - 1) & 0xFFFF
    off = (idx << 6) & 0xFFFF
    if off & 0x8000:
        off -= 0x10000
    src = (off + 0x00028800) & 0xFFFFFF
    for i in range(0x40):
        b(src + i, 0)
    l(src + 0x02, head if badrec is None else badrec)   # -> H'020D06
    cases.append({
        "name": "slot_cmd_remove/" + nm, "seed": s,
        "original": {"addr": "H'21993E", "regs": {"er6": "H'%08X" % arg},
                     "result": "r6"},
        "rebuilt": {"symbol": "_slot_cmd_remove",
                    "regs": {"er0": "H'%08X" % arg}, "result": "r0"},
        "steps": 90000000})


_remove_case("gate-cca", arg=3, cca=0)
_remove_case("gate-dd6", arg=3, dd6=0)
_remove_case("just-over", arg=6)
_remove_case("bad-record", arg=3, badrec=0x00E00000)
_remove_case("body", arg=3)
_remove_case("body-arg2", arg=2)


# ---- the dispatcher itself (H'20A934, link_command) ------------------
# A void state machine over the FFFExx command RAM. Seed a safe session --
# nothing selected, no card in the slot, the region idle -- so the
# execution arms' sub-calls run their short paths, and drive the setup,
# validation, pivot and both dispatches by the command byte in H'FFFED1 and
# the phase in H'FFFEE8. link_command writes no result, so the memory it
# leaves is the whole comparison.
def linkcmd_seed(fed1=0x09, fed0hi=0x00, ph=0x00, eec=0x00, a7=0x04, a6=0x04,
                 fedb=0x44, fed9=0x01, d872=0x00, d873=0x00, extra=None):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    b(0x00020422, 0)                        # item 0
    for i in range(0x20):
        b(0x000201DC + i, 0)                # the item tables, cleared
    b(0x000201DC, 1)                        # slot 1 (one-based)
    b(0x00FFFED0, fed0hi)                   # command word: high byte (errors)
    b(0x00FFFED1, fed1)                     #   low byte: busy bit + command
    b(0x00FFFEE8, ph)                       # phase
    b(0x00FFFEEC, eec)                      # current command
    b(0x000206A7, a7); b(0x000206A6, a6)    # validation parameters
    b(0x000206A1, 10); b(0x000206A2, 1)
    b(0x000206A3, 1); b(0x000206AB, 0)
    b(0x00FFFED9, fed9); b(0x00FFFEDB, fedb)
    b(0x00020872, d872); b(0x00020873, d873)
    b(0x00021CCC, 0)                        # session_close's short path
    b(0x00FFFFD7, 0xC0)                     # no card: session_reopen skips
    b(0x00021DD6, 0); b(0x00021DD7, 0)      # region idle
    b(0x00024080, 0)
    for a, v in (extra or {}).items():
        b(a, v)
    return s


def _linkcmd_case(nm, steps=200000000, **kw):
    cases.append({
        "name": "link_command/" + nm, "seed": linkcmd_seed(**kw),
        "original": {"addr": "H'20A934"},
        "rebuilt": {"symbol": "_link_command"},
        "steps": steps})


# a fresh command each: busy bit + code in H'FFFED1, validation set to accept
for code in (0x08, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x80, 0xA0, 0xC0):
    _linkcmd_case("fresh-%02X" % code, fed1=code | 0x01)

# validation rejects -- each error branch drops the command (no execution)
_linkcmd_case("rej10-a6",   fed1=0x11, a7=0x04, a6=0x00)
_linkcmd_case("rej10-a3",   fed1=0x11, a7=0x04, extra={0x000206A3: 0x0F})
_linkcmd_case("rej10-span", fed1=0x11, a7=0x04, extra={0x000206A1: 0, 0x000206AB: 5})
_linkcmd_case("rej10-fed9", fed1=0x11, a7=0x00, fed9=0x00)
_linkcmd_case("rej10-fedb", fed1=0x11, a7=0x00, fedb=0x00)
_linkcmd_case("rej10-bit2", fed1=0x11, a7=0x00, fedb=0x40)
_linkcmd_case("rej10-cnt",  fed1=0x11, a7=0x00, fedb=0x44, extra={0x000208EC: 0x0F})
_linkcmd_case("acc10-noa7", fed1=0x11, a7=0x00, fedb=0x44, extra={0x000208EC: 0x05})

_linkcmd_case("rej20-a6",   fed1=0x21, a7=0x04, a6=0x00)
_linkcmd_case("rej20-sum",  fed1=0x21, a7=0x04, extra={0x000206A2: 0, 0x000206A3: 0})
_linkcmd_case("rej20-fed9", fed1=0x21, a7=0x00, fed9=0x00)
_linkcmd_case("rej20-fedb", fed1=0x21, a7=0x00, fedb=0x00)
_linkcmd_case("acc20-noa7", fed1=0x21, a7=0x00, fedb=0x02)

_linkcmd_case("rej40-a6",   fed1=0x41, a7=0x04, a6=0x00)
_linkcmd_case("rej40-a3",   fed1=0x41, a7=0x04, extra={0x000206A3: 0})
_linkcmd_case("rej40-fed9", fed1=0x41, a7=0x00, fed9=0x00)
_linkcmd_case("rej40-fedb", fed1=0x41, a7=0x00, fedb=0x00)
_linkcmd_case("rej40-bit2", fed1=0x41, a7=0x00, fedb=0x40)
_linkcmd_case("acc40-noa7", fed1=0x41, a7=0x00, fedb=0x44)

# a code that is not in the table -> nothing dispatched
_linkcmd_case("unknown", fed1=0x19)
# no fresh command this tick (busy bit set but no code) -> straight to pivot
_linkcmd_case("idle", fed1=0x01, eec=0x00)
# busy over an error at the pivot -> abort
_linkcmd_case("abort", fed1=0x01, fed0hi=0x01, ph=0x02, eec=0x08)

# continuation ticks into phase 3: the gate bit up, the heavy execution path
_linkcmd_case("ph3-10a", fed1=0x01, fed0hi=0x02, ph=0x03, eec=0x10)
_linkcmd_case("ph3-10b", fed1=0x01, fed0hi=0x02, ph=0x03, eec=0x10, a7=0x00)
_linkcmd_case("ph3-20a", fed1=0x01, fed0hi=0x04, ph=0x03, eec=0x20)
_linkcmd_case("ph3-20b", fed1=0x01, fed0hi=0x04, ph=0x03, eec=0x20, a7=0x00)
_linkcmd_case("ph3-40a", fed1=0x01, fed0hi=0x08, ph=0x03, eec=0x40)
_linkcmd_case("ph3-40b", fed1=0x01, fed0hi=0x08, ph=0x03, eec=0x40, a7=0x00)
# a slot at the page boundary: (slot-1)/H'1B is 0 but /H'1A would be 1, so
# the page divisor shows
_linkcmd_case("ph3-20q", fed1=0x01, fed0hi=0x04, ph=0x03, eec=0x20, a7=0x00,
              extra={0x000201DC: 0x1B})
# code 80 down the defaults-reload branch (H'0206A7 bit 2 clear) with a
# region to clear (H'021DD6 = 1): region_defaults writes the card header,
# which card_slot_scan (the other branch) does not
_linkcmd_case("scan-def", fed1=0x81, a7=0x08, extra={0x00021DD6: 0x01})
# design-count flag arm (H'FFFEDB bit 2 set): count over the limit clears
# bit 3, under sets it -- seed bit 3 the opposite way so the change shows
_linkcmd_case("dcflag-hi", fed1=0x09, fedb=0x4C, extra={0x000208EC: 0x0F})
_linkcmd_case("dcflag-lo", fed1=0x09, fedb=0x04, extra={0x000208EC: 0x02})


# ---- card_design_extract (H'20D006) ----------------------------------
# The last native leaf under link_command. It positions the item across the
# card, picks a page, scans it for the H'80 H'81 that ends the design
# before, and copies the design that follows into H'02452E. Seed a runnable
# item and, for the success paths, a card window with a boundary and a short
# design AA BB 80 81 after it.
def _cde_case(nm, slot=5, fed9=0x02, f445f=0, dfitem=0, a2=1, a3=10, cc0=0,
              a7=0x00, limit=0x100, page=0, design=True, extra=None,
              steps=80000000):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    b(0x00020422, 0)                        # item 0
    b(0x00FFFED9, fed9)
    b(0x0002445F, f445f)
    b(0x000201DF, dfitem)                   # item 0's H'0201DF
    b(0x000206A3, a3); b(0x000206A2, a2)
    b(0x000206A7, a7)
    b(0x00021CC0, (cc0 >> 8) & 0xFF); b(0x00021CC1, cc0 & 0xFF)
    l(0x00020768, limit)
    for i in range(0x40):                   # the page tables
        b(0x000206B7 + i, page)
        b(0x000206CF + i, page)
    for i in range(0x40):                   # poison the stitch buffer
        b(0x0002452E + i, 0x5A)
    for i in range(0x10):                   # and the work-buffer bytes
        b(0x000240B8 + i, 0x5A)
    b(0x00024481, 0x5A); b(0x00024482, 0x5A); b(0x00024483, 0x5A)
    b(0x000206AD, 0x5A); b(0x000206A4, 0x00)
    if design:
        window = 0x00C00000 if (a7 & 0x01) else 0x00280000
        src = window + (page << 16) + 4
        # a boundary, then a short design ending in its own terminator
        for i, v in enumerate((0x80, 0x81, 0xAA, 0xBB, 0x80, 0x81)):
            b(src + i, v)
    for a, v in (extra or {}).items():
        b(a, v)
    cases.append({
        "name": "card_design_extract/" + nm, "seed": s,
        "original": {"addr": "H'20D006", "regs": {"er6": "H'%08X" % slot},
                     "result": "r6l"},
        "rebuilt": {"symbol": "_card_design_extract",
                    "regs": {"er0": "H'%08X" % slot}, "result": "r0l"},
        "steps": steps})


# success down both card windows
_cde_case("win2", a7=0x00)
_cde_case("winc", a7=0x01)
# a nonzero card stride, so H'021CC0 x H'1B in the position shows
_cde_case("stride", cc0=1, a3=0x20)
# the gate checks, each an early zero
_cde_case("gate-fed9", fed9=0x00, design=False)
_cde_case("gate-445f", f445f=0x01, design=False)
_cde_case("gate-df",   dfitem=0x01, design=False)
_cde_case("gate-a3",   a3=0x00, design=False)
# ---- sew_command (H'20545A) ------------------------------------------
# A void state machine over the mode byte H'0203D6 and the phase H'FFFEEA.
# It stands on extent_seed's record -- the same fields it reads -- plus the
# motion flags, the hoop origin, the fit limit, and for mode 3 a stitch
# buffer. Poison what it writes so the writes show. link-shaped: memory is
# the whole comparison.
def sew_seed(mode=1, ph=0, ed2=0, ed3=0, ed9=0x00, dba=0, ed6=1, e0=0x0400,
             e2=0x0400, lim=0x40000000, s862=0, end=0, stitches=(),
             extent=None, extra=None):
    s = extent_seed(**(extent or {}))

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def w(a, v):
        b(a, (v >> 8) & 0xFF); b(a + 1, v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    b(0x000203D6, mode); b(0x00FFFEEA, ph)
    b(0x00FFFED2, ed2); b(0x00FFFED3, ed3)
    b(0x00FFFED9, ed9); b(0x00FFFDBA, dba); b(0x00FFFED6, ed6)
    b(0x000203D5, 0x5A)
    w(0x000203E0, e0); w(0x000203E2, e2)
    l(0x00020864, 0); l(0x00020868, 0)
    l(0x000205AA, lim)
    for a in (0x00FFFD50, 0x00FFFD52):           # the hoop target, poisoned
        w(a, 0x5A5A)
    w(0x00FFFD54, 0x1234); w(0x00FFFD56, 0x2345)   # the sew-end fallback
    b(0x00FFFD48, 0x5A); l(0x00FFFD64, 0x5A5A5A5A)
    l(0x00FFFD68, 0x5A5A5A5A); l(0x00FFFD6C, 0x5A5A5A5A)
    w(0x00FFFED4, 0x0000); b(0x00FFFEDD, 0x00)
    b(0x00020862, s862)
    l(0x0002076C, end)
    for i, v in enumerate(stitches):
        b(0x00028F48 + i, v)
    for a, v in (extra or {}).items():
        b(a, v)
    return s


def _sew_case(nm, steps=300000000, **kw):
    cases.append({
        "name": "sew_command/" + nm, "seed": sew_seed(**kw),
        "original": {"addr": "H'20545A"},
        "rebuilt": {"symbol": "_sew_command"},
        "steps": steps})


# the three early returns before any mode runs
_sew_case("early-dba",   mode=1, ed9=0x10, dba=0)
_sew_case("early-ed6",   mode=1, ed6=0)
_sew_case("early-extent", mode=1, extent=dict(v28=40, e8=200))
# mode 1: the four placement phases, and the motion gate closed
for ph in range(4):
    _sew_case("m1-ph%d" % ph, mode=1, ph=ph)
    _sew_case("m1-ph%d-mir" % ph, mode=1, ph=ph, extent=dict(mir=1))
_sew_case("m1-busy", mode=1, ph=1, ed2=2)
# mode 2: go to the record's position, then idle
_sew_case("m2-ph0", mode=2, ph=0)
_sew_case("m2-ph1", mode=2, ph=1)
_sew_case("m2-busy", mode=2, ph=0, ed2=2)
# mode 3: sew. A buffer of one delta, a code-01 pair, a code-02 pair, then
# the end marker; H'02076C names the last byte so the end trips.
STITCHES = (0x05, 0x03, 0x80, 0x01, 0x02, 0xFE, 0x80, 0x02, 0xFC, 0x04,
            0x80, 0x81)
_sew_case("m3-ph0", mode=3, ph=0, stitches=STITCHES, end=len(STITCHES) - 1)
_sew_case("m3-ph1", mode=3, ph=1, s862=1, stitches=STITCHES,
          end=len(STITCHES) - 1)
_sew_case("m3-ph1-short", mode=3, ph=1, s862=1, stitches=STITCHES, end=3)
_sew_case("m3-ph1-idle", mode=3, ph=1, s862=0, stitches=STITCHES,
          end=len(STITCHES) - 1)
_sew_case("m3-ph2", mode=3, ph=2)
_sew_case("m3-ph3", mode=3, ph=3)
_sew_case("m3-ph3-busy", mode=3, ph=3, ed2=2)
_sew_case("m3-ph4", mode=3, ph=4)
# an unknown mode does nothing
_sew_case("m5", mode=5, ph=0)
# a plain delta closes the pass after one pair, so to reach the table the
# buffer must LEAD with a code that keeps the run going (02 -> H'206966):
# two of those, then a code that stops it (01 -> H'2068F8), then a delta.
RUN = (0x80, 0x02, 0x03, 0xFD, 0x80, 0x02, 0x02, 0x01, 0x80, 0x01, 0x04,
       0xFC, 0x05, 0x03, 0x80, 0x81)
_sew_case("m3-run", mode=3, ph=1, s862=1, stitches=RUN, end=len(RUN) - 1)
# the end named at the last byte of the first pair, so it trips exactly
_sew_case("m3-run-end", mode=3, ph=1, s862=1, stitches=RUN, end=3)
# and one byte short of it, so it does not
_sew_case("m3-run-end1", mode=3, ph=1, s862=1, stitches=RUN, end=2)
# a code not in the table (0B) stops the run like 81 does
_sew_case("m3-run-unk", mode=3, ph=1, s862=1,
          stitches=(0x80, 0x02, 0x01, 0x01, 0x80, 0x0B, 0x05, 0x03), end=7)
# a motion flag at exactly one is still idle
_sew_case("m1-ph1-ed2one", mode=1, ph=1, ed2=1, ed3=1)
# the record offset nonzero, so the tens in the hoop target show
_sew_case("m1-ph0-offset", mode=1, ph=0, extent=dict(v28=20, v2a=-15))
_sew_case("m2-ph0-offset", mode=2, ph=0, extent=dict(v28=20, v2a=-15))
# a nonzero angle, so the degrees-to-radians arithmetic shows
_sew_case("m1-ph0-rot45", mode=1, ph=0, extent=dict(rot=45))
_sew_case("m1-ph1-rot45", mode=1, ph=1, extent=dict(rot=45))
# a nonzero card slot, so the scale-table index shows
_sew_case("m1-ph0-slot1", mode=1, ph=0, extent=dict(tbl=1))
# a fit limit between the two ratios (1.0 and 1.25), so only one passes
_sew_case("m1-ph1-limit", mode=1, ph=1, lim=0x3F900000)
# a previous x position that differs from the y one, so the |move| that
# the fit measures reads the right slot
_sew_case("m1-ph1-prev", mode=1, ph=1,
          extra={0x00020864: 0x42, 0x00020865: 0x48, 0x00020866: 0,
                 0x00020867: 0})
# H'208B28 answers 0 when the angle byte is H'24 -- extent_seed's default 36
# -- so the fit block is skipped in every case above. At rot=20 it opens,
# and the phase-1 rotation lands |x| > |y| with a ratio inside the limit, so
# the unit ratio and the fit flag are both written.
_sew_case("m1-ph1-rot20", mode=1, ph=1, extent=dict(rot=20))
_sew_case("m1-ph1-rot20-prev", mode=1, ph=1, extent=dict(rot=20),
          extra={0x00020864: 0x42, 0x00020865: 0x48, 0x00020866: 0,
                 0x00020867: 0})
# the end at pair 2, where pair 2 is a code that STOPS the run: tripping a
# pair early leaves the run flag up, tripping on time takes it down
_sew_case("m3-run-end-01", mode=3, ph=1, s862=1, end=3,
          stitches=(0x80, 0x02, 0x03, 0xFD, 0x80, 0x01, 0x02, 0x01, 0x80,
                    0x81))


# ---- sew_command's three leaves ------------------------------------
# All over the record sew_seed already carries. rotation_oblique and
# record_changed answer a byte; replace_design is void and writes the hoop
# position at H'FFFD50/52, which sew_seed poisons -- so give it a real one.
def _leaf_case(nm, sym, addr, result="r6l", rres="r0l", steps=60000000, **kw):
    c = {"name": sym[1:] + "/" + nm, "seed": sew_seed(**kw),
         "original": {"addr": addr}, "rebuilt": {"symbol": sym},
         "steps": steps}
    if result:
        c["original"]["result"] = result
        c["rebuilt"]["result"] = rres
    cases.append(c)


# rotation_oblique: the five cardinal angle bytes answer 0, others 1
for nm, rot in (("cardinal-24", 0x24), ("cardinal-36", 0x36),
                ("cardinal-48", 0x48), ("cardinal-12", 0x12),
                ("cardinal-00", 0x00), ("oblique-45", 45), ("oblique-20", 20),
                ("oblique-13", 0x13)):
    _leaf_case(nm, "_rotation_oblique", "H'208B28", extent=dict(rot=rot))

# record_changed: against the defaults (H'FFFEFB = 1) or the shadow
SHADOW = {0x00020426: 50, 0x00020427: 50, 0x00020428: 0, 0x00020429: 36}


def _rc(nm, fefb, extent=None, shadow=None):
    ex = dict(SHADOW); ex.update(shadow or {}); ex[0x00FFFEFB] = fefb
    _leaf_case(nm, "_record_changed", "H'209AB6", extent=extent, extra=ex)


_rc("default-same", 1)
_rc("default-x", 1, extent=dict(x=51))
_rc("default-y", 1, extent=dict(y=51))
_rc("default-mir", 1, extent=dict(mir=1))
_rc("default-rot", 1, extent=dict(rot=45))
_rc("shadow-same", 0)
_rc("shadow-x", 0, shadow={0x00020426: 49})
_rc("shadow-y", 0, shadow={0x00020427: 49})
_rc("shadow-mir", 0, shadow={0x00020428: 1})
_rc("shadow-rot", 0, shadow={0x00020429: 45})
# with the one-shot up, a shadow difference alone does not count
_rc("default-ignores-shadow", 1, shadow={0x00020426: 49})


# replace_design: the shadow is the old record, the record the new one.
# The hoop position sits at an offset from the origin (H'0400, H'0400).
def _rd(nm, x=0x0420, y=0x03F0, extent=None, shadow=None, extra=None):
    ex = dict(SHADOW); ex.update(shadow or {}); ex.update(extra or {})
    ex[0x00FFFD50] = (x >> 8) & 0xFF; ex[0x00FFFD51] = x & 0xFF
    ex[0x00FFFD52] = (y >> 8) & 0xFF; ex[0x00FFFD53] = y & 0xFF
    _leaf_case(nm, "_replace_design", "H'206ADE", result=None,
               extent=extent, extra=ex, steps=120000000)


_rd("unchanged")
_rd("scale-x-doubled", shadow={0x00020426: 25})
_rd("scale-y-halved", shadow={0x00020427: 100})
_rd("angle-changed", shadow={0x00020429: 45})
_rd("angle-changed-neg", shadow={0x00020429: 20})
# a mirror change turns the offset through the old angle and corrects by
# quadrant: one case per sign pair of the turned offset (old angle 36 = 0
# degrees, so the quadrant is the offset's own)
_rd("mirror-pp", x=0x0420, y=0x0410, shadow={0x00020428: 1})
_rd("mirror-nn", x=0x03E0, y=0x03F0, shadow={0x00020428: 1})
_rd("mirror-pn", x=0x0420, y=0x03F0, shadow={0x00020428: 1})
_rd("mirror-np", x=0x03E0, y=0x0410, shadow={0x00020428: 1})
# a mirror change with no x offset: the quadrant step is skipped
_rd("mirror-ax-zero", x=0x0400, y=0x0410, shadow={0x00020428: 1})
# a mirror change with a nonzero old angle, so the turn is real
_rd("mirror-old-angle", shadow={0x00020428: 1, 0x00020429: 45})
# both angle and mirror changed
_rd("angle-and-mirror", shadow={0x00020428: 1, 0x00020429: 20})
# the result leaves the hoop: restore the sewing start
_rd("out-x", x=0x0480, extent=dict(e8=0x10))
_rd("out-y", y=0x0480, extent=dict(ea=0x10))
_rd("in-tight", x=0x0408, y=0x0408, extent=dict(e8=0x10, ea=0x10))
# a nonzero record offset moves the origin; with the identity mapping it
# cancels out, so pair it with a scale change to make the origin show
_rd("offset-scaled", extent=dict(v28=20, v2a=-15), shadow={0x00020426: 25})
# sew_seed's sewing start (H'1234, H'2345) is itself out of the hoop, so
# after an x-restore the y-test fires too and re-restores both -- masking
# which start slot the first restore read. A start inside the hoop, with x
# and y distinct, lets the first restore stand alone.
_rd("out-x-start-inside", x=0x0480, extent=dict(e8=0x10),
    extra={0x00FFFD54: 0x04, 0x00FFFD55: 0x10, 0x00FFFD56: 0x03,
           0x00FFFD57: 0xF0})


# the range checks (H'0206A4 bit 5), each an early zero. The third reject,
# 0206A3 < e0, is unreachable -- passing sum >= pos already forces
# 0206A3 >= e0 -- so it is faithful dead code with no case of its own.
_cde_case("rng-sum",   slot=0x50, a2=1, a3=1, design=False)      # sum < pos
_cde_case("rng-e0",    slot=1, a2=1, design=False)              # e0 <= 0
# a page with no boundary within the limit -> H'0206A4 bit 2
_cde_case("scan-fail", limit=0x20, design=False)


# ---- slot_cmd_open (H'219746) ----------------------------------------
# The fullest arm. On top of the slot-command seed it needs the slot-run
# gate (H'021CCA selected, H'021DD6 region state) and the record's H'020D12
# bit 3, which picks which pair of card leaves the body walks. The body's
# leaves are native and do real card work; a case that leaves the gate shut
# (H'021CCA = 0) skips them and exercises only the validate-and-tail glue.
def _slotopen_case(nm, arg, mode, count=5, cc0=0, cca=0, dd6=0, d12=0,
                   d06a=0, ptrblk=False, ptr92=None, badptr=None,
                   badrec=None, steps=200000000):
    s, b, l = _slotcmd_seed(count, cc0)
    folded = ((arg - 1) + cc0 * 0x1B) & 0xFFFF
    off = (folded << 6) & 0xFFFF
    if off & 0x8000:
        off -= 0x10000
    src = (off + 0x00028800) & 0xFFFFFF
    for i in range(0x40):
        b(src + i, 0)
    if src != 0x00028800:
        b(src + 0x00, 0x5A)
    l(src + 0x06, d06a)                         # -> H'020D0A, mode-1's source
    b(src + 0x0E, d12)                          # -> H'020D12, the leaf-pair bit
    if badrec is not None:
        l(src + 0x02, badrec)                   # -> H'020D06, slot_load_valid's
    #                                             pointer; bad -> it answers 0
    # the slot-run gate, read after the record loads (not in the record)
    b(0x00021CCA, (cca >> 8) & 0xFF); b(0x00021CCB, cca & 0xFF)
    b(0x00021DD6, (dd6 >> 8) & 0xFF); b(0x00021DD7, dd6 & 0xFF)
    if ptrblk:
        for i in range(0x04, 0x14):
            b(0x00028A00 + i, 0xC3)
    if badptr is not None:
        l(0x00028800 + 0x00, badptr)            # window[0] -> 021B8A, bad
    if ptr92 is not None:
        # mode-0 pointer source is the window; point 021B92 (its +8 long) at
        # a stream offset carrying an even-length H'80 H'81 design, so
        # H'2181E4 finds the terminator and H'218944 answers 1.
        l(0x00028800 + 0x08, ptr92)
        # a four-byte design AA BB 80 81: it ends in the terminator at an even
        # length, but its first bytes are not 80 81, so the "not ready" marker
        # overwriting H'028F48 with 80 81 would show.
        b(0x00028800 + ptr92 + 0, 0xAA)
        b(0x00028800 + ptr92 + 1, 0xBB)
        b(0x00028800 + ptr92 + 2, 0x80)
        b(0x00028800 + ptr92 + 3, 0x81)
    cases.append({
        "name": "slot_cmd_open/" + nm, "seed": s,
        "original": {"addr": "H'219746", "regs": {"er6": "H'%08X" % arg},
                     "stack": {"H'0004": "2:H'%04X" % mode}, "result": "r6"},
        "rebuilt": {"symbol": "_slot_cmd_open",
                    "regs": {"er0": "H'%08X" % arg, "er1": "H'%08X" % mode},
                    "result": "r0"},
        "steps": steps})


# early returns: the range test and each guarded sub-call answering 0
_slotopen_case("just-over", arg=6, mode=0)
_slotopen_case("bad-record", arg=3, mode=0, badrec=0x00E00000)
_slotopen_case("bad-pointer", arg=3, mode=0, badptr=0x00E00000)
# no H'80 H'81 in the stream, so H'218944 answers 0 and the arm returns 0
_slotopen_case("no-design", arg=3, mode=0)
# the body walked, each H'020D12 bit-3 branch, gate open (selected, region 0)
_slotopen_case("body-lo", arg=3, mode=0, cca=1, dd6=0, d12=0x00, ptr92=0x20)
_slotopen_case("body-hi", arg=3, mode=0, cca=1, dd6=0, d12=0x08, ptr92=0x20)
# a runnable design but the gate shut: by region mid-change, and by nothing
# selected -- the arm still answers 1, the body just does not run
_slotopen_case("gate-region", arg=3, mode=0, cca=1, dd6=1, ptr92=0x20)
_slotopen_case("gate-region2", arg=3, mode=0, cca=1, dd6=2, ptr92=0x20)
_slotopen_case("gate-sel", arg=3, mode=0, cca=0, dd6=0, ptr92=0x20)
# mode carried in the second argument: a bad pointer in the mode-1 source
# means the check must read that source, not the window
_slotopen_case("ptr-mode", arg=3, mode=1, d06a=0x200, ptrblk=True)


# ---- the card leaves under slot_cmd_open ------------------------------
# design_pull (H'2181E4), design_fetch (H'218944), design_crc_ok (H'21845A)
# and page_crc_ok (H'21849A). The stream is the seedable H'028800 window
# (H'021CB4 from slot_seed) at record base 0 (H'020D06), so the slot's data
# pointer H'021B92 is a plain offset into the window. The window's page link
# at +H'FC is zero, so a stream that runs past the page wraps to the window
# start: a design with no terminator is read round and round until the
# H'23A50 limit.
def crc16(bs):
    crc = 0
    for x in bs:
        crc ^= x << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x8005) & 0xFFFF if crc & 0x8000 \
                else (crc << 1) & 0xFFFF
    return crc


def _card_leaf_seed(ptr=0x20, design=(0xAA, 0xBB, 0x80, 0x81), fill=0x00,
                    link=0, buf=None, length=None, ref=None):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00020D06, 0)                            # record base 0
    l(0x00021B92, ptr)                          # the slot's data pointer
    for i in range(0x100):
        b(0x00028800 + i, fill)                 # the window page
    l(0x00028800 + 0xFC, link)                  # its page link
    for i, v in enumerate(design or ()):
        b(0x00028800 + ptr + i, v)
    l(0x00028F40, 0x11111111)                   # length: a marker to overwrite
    for i in range(0x20):
        b(0x00028F48 + i, 0x33)                 # the buffer: marker bytes
    for i in range(0x100):
        b(0x00021CCE + i, 0x55)                 # the page copy: marker bytes
    if buf is not None:
        for i, v in enumerate(buf):
            b(0x00028F48 + i, v)
    if length is not None:
        l(0x00028F40, length)
    if ref is not None:
        b(0x00021EE2, ref >> 8); b(0x00021EE3, ref & 0xFF)
    b(0x00021EEA, 0x77); b(0x00021EEB, 0x77)    # the computed slot: marker
    return s


def _pull_case(nm, dst=0x00028F48, steps=60000000, **kw):
    cases.append({
        "name": "design_pull/" + nm, "seed": _card_leaf_seed(**kw),
        "original": {"addr": "H'2181E4", "regs": {"er6": "H'%08X" % dst},
                     "result": "er6"},
        "rebuilt": {"symbol": "_design_pull", "regs": {"er0": "H'%08X" % dst},
                    "result": "er0"},
        "steps": steps})


def _leaf16(nm, sym, addr, steps=60000000, **kw):
    cases.append({
        "name": sym[1:] + "/" + nm, "seed": _card_leaf_seed(**kw),
        "original": {"addr": addr, "result": "r6"},
        "rebuilt": {"symbol": sym, "result": "r0"},
        "steps": steps})


# design_pull: the terminator at an even length is the answer
_pull_case("even-4")
_pull_case("first-word", design=(0x80, 0x81))
# an odd-length 80 81 is passed over; the even one after it counts
_pull_case("odd-skip", design=(0xAA, 0x80, 0x81, 0xCC, 0x80, 0x81))
# the pair has an order
_pull_case("swapped-pair", design=(0x81, 0x80, 0xAA, 0xBB, 0x80, 0x81))
# 81 alone, 80 alone: neither ends it
_pull_case("lone-bytes", design=(0x81, 0x81, 0x80, 0xAA, 0x80, 0x81))
# the pointer selects where in the window the design starts
_pull_case("ptr-40", ptr=0x40)
# the destination is the argument
_pull_case("dst-alt", dst=0x00028F60)
# no terminator: the window is read round and round to the limit, answer 0.
# The window is filled with a byte so the buffer shows how far it was filled.
_pull_case("none", design=(), fill=0x11, steps=90000000)

# design_fetch: the length lands at H'028F40, the answer is whether any
_leaf16("present", "_design_fetch", "H'218944")
_leaf16("present-6", "_design_fetch", "H'218944",
        design=(0xAA, 0x80, 0x81, 0xCC, 0x80, 0x81))
_leaf16("absent", "_design_fetch", "H'218944", design=(), fill=0x11,
        steps=90000000)

# design_crc_ok: the CRC over the buffer less the terminator against H'021EE2
_DES = (0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x80, 0x81)
_leaf16("match", "_design_crc_ok", "H'21845A", buf=_DES, length=len(_DES),
        ref=crc16(_DES[:-2]))
_leaf16("mismatch", "_design_crc_ok", "H'21845A", buf=_DES, length=len(_DES),
        ref=crc16(_DES[:-2]) ^ 0x0001)
# a CRC that happens to include the terminator, offered as the reference
_leaf16("with-terminator", "_design_crc_ok", "H'21845A", buf=_DES,
        length=len(_DES), ref=crc16(_DES))
# a different length, so the count is read and not assumed
_leaf16("match-6", "_design_crc_ok", "H'21845A", buf=_DES, length=6,
        ref=crc16(_DES[:4]))
# the length's high word set: only the low word counts
_leaf16("high-word", "_design_crc_ok", "H'21845A", buf=_DES,
        length=0x0001000A, ref=crc16(_DES[:-2]))

# page_crc_ok: one H'FC page from the pointer into H'021CCE, then its CRC
_PAGE = tuple((i * 7 + 3) & 0xFF for i in range(0xFC))
_leaf16("match", "_page_crc_ok", "H'21849A", ptr=0, design=_PAGE,
        ref=crc16(_PAGE))
_leaf16("mismatch", "_page_crc_ok", "H'21849A", ptr=0, design=_PAGE,
        ref=crc16(_PAGE) ^ 0x0100)
# the seek follows the page link when the pointer is a page or more in; a
# link that fails pointer_ok poisons the stream, and the leaf answers 0
# without computing anything
_leaf16("seek-fail", "_page_crc_ok", "H'21849A", ptr=0x1FC, design=_PAGE,
        link=0x00E00000, ref=crc16(_PAGE))
# a page starting mid-window: the bytes past +FC come from the link, which
# is zero, so the wrap back to the window start is part of the page
_WRAP = tuple((i * 5 + 1) & 0xFF for i in range(0x80))
_leaf16("mid-page", "_page_crc_ok", "H'21849A", ptr=0x7C, design=_WRAP,
        ref=crc16(_WRAP + tuple([0] * 0x7C)))


# ---- the small leaves the loop and the session reached natively --------
# Twelve routines in app_ports.c, two slot-layer ones in app_link.c and the
# unsigned divide in app_float.c. Seeds are the frame defaults plus the
# bytes each routine reads, with poison where it writes and a guard byte
# just past each write so an overrun shows.
import casestub


def _plain_seed(bytes_=(), longs=(), words=(), vector=False, stub_flash=False,
                stub=()):
    s = dict(seeds())

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    for a, v in bytes_:
        b(a, v)
    for a, v in words:
        b(a, v >> 8); b(a + 1, v & 0xFF)
    for a, v in longs:
        l(a, v)
    if vector:
        # the boot ROM's per-turn service, JMP @@H'04: point it at the tick
        # counter H'21878C the way ports_routines.json does
        l(0x000004, 0x0021878C)
        b(0x0208EC, 0)
    if stub_flash:
        # the recording stub over both flash drivers (casestub.py): the real
        # drivers do not return under the harness, and the stub sums the page
        # and the source it was handed at H'0204F4 / H'0204F8, and counts the
        # calls at H'0204F1
        casestub.seed_into(b)
    for addr, sym in stub:
        # an RTS over a routine on both images: by address in the original,
        # by symbol in the rebuild (the harness resolves a key that starts
        # with an underscore through app.sym)
        b(addr, 0x54); b(addr + 1, 0x70)
        s[sym] = "H'54"; s[sym + "+H'01"] = "H'70"
    return s


def _pcase(nm, sym, addr, result=None, rres=None, regs=None, rregs=None,
           steps=8000000, **kw):
    c = {"name": sym[1:] + "/" + nm, "seed": _plain_seed(**kw),
         "original": {"addr": addr}, "rebuilt": {"symbol": sym},
         "steps": steps}
    if regs:
        c["original"]["regs"] = regs
        c["rebuilt"]["regs"] = rregs
    if result:
        c["original"]["result"] = result
        c["rebuilt"]["result"] = rres
    cases.append(c)


POISON12 = tuple((0x0203D4 + i, 0xA5) for i in range(0x0C))

# link_slots_clear: twelve bytes, and the thirteenth stays
_pcase("clears", "_link_slots_clear", "H'216908",
       bytes_=POISON12 + ((0x0203E0, 0x5A),))

# bit_delay: memory-silent; both counts
_pcase("short", "_bit_delay", "H'216972", bytes_=((0xFFFED9, 0x00),))
_pcase("long", "_bit_delay", "H'216972", bytes_=((0xFFFED9, 0x02),))

# serial_tick_service: everything it drops seeded up; kind 5 resets, 9 not
TICK = ((0x02089E, 1), (0x020886, 1), (0xFFFED8, 0xFF), (0xFFFEE5, 1),
        (0xFFFEE6, 1), (0xFFFF60, 0xFF), (0xFFFFD2, 0x00), (0xFFFFB2, 0xFF),
        (0x02088C, 0x11), (0x020888, 0x22), (0x020887, 0x33)) + POISON12
for nm, kind in (("kind-5", 5), ("kind-9", 9), ("kind-7", 7), ("kind-3", 3)):
    _pcase(nm, "_serial_tick_service", "H'21689E",
           bytes_=TICK + ((0x020889, kind),),
           words=((0xFFFED4, 0x1234), (0x02088E, 0x4455),
                  (0x020890, 0x6677)))

# session_housekeeping: the flag's five outcomes
HK = ((0x0205A8, 0x00), (0x020889, 0x05), (0xFFFED8, 0xFF), (0x02088C, 0x11),
      (0x020888, 0x22), (0x020887, 0x33))
_pcase("busy", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 2), (0xFFFED3, 0), (0xFFFEE5, 1),
                    (0x020886, 0), (0x02089E, 0)))
_pcase("idle-reset", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 1), (0xFFFED3, 1), (0xFFFEE5, 1),
                    (0x020886, 0), (0x02089E, 0)))
_pcase("idle-tx-busy", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 0), (0xFFFED3, 0), (0xFFFEE5, 1),
                    (0x020886, 1), (0x02089E, 0)))
_pcase("idle-rx-busy", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 0), (0xFFFED3, 0), (0xFFFEE5, 1),
                    (0x020886, 0), (0x02089E, 1)))
_pcase("idle-slot", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 0), (0xFFFED3, 0), (0xFFFEE5, 0),
                    (0x0203DF, 0x10), (0x020886, 0), (0x02089E, 0)))
_pcase("idle-slot-first", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 0), (0xFFFED3, 0), (0xFFFEE5, 0),
                    (0x0203D4, 0x01), (0x020886, 0), (0x02089E, 0)))
_pcase("busy-y", "_session_housekeeping", "H'20823A",
       bytes_=HK + ((0xFFFED2, 0), (0xFFFED3, 2), (0xFFFEE5, 1),
                    (0x020886, 0), (0x02089E, 0)))

# link_advance: a new request, then each state with the motion idle or not.
# The ready sequence runs in states 0 and 1; its step byte H'FFFEE7 is set to
# 5, the one step that neither starts the motors nor -- as the closing block
# past step 7 does -- clears the two link slots. With the closing block the
# slots came back zero either way and two controls on them survived.
LA = ((0xFFFDBD, 0x10), (0xFFFDBF, 0x10), (0xFFFEF4, 0xBB), (0x0203D4, 0),
      (0x0203D5, 0), (0xFFFED2, 0), (0xFFFED3, 0), (0xFFFEE7, 0x05),
      (0xFFFDBA, 0), (0x020886, 0), (0x02089E, 0))
XY = ((0xFFFD50, 0x1111), (0xFFFD52, 0x2222))


def _la(nm, st, extra=(), **kw):
    _pcase(nm, "_link_advance", "H'210A30",
           bytes_=LA + ((0xFFFDBE, st),) + tuple(extra), words=XY,
           vector=True, **kw)


_la("new-request", 5, extra=((0xFFFDBF, 0x11),))
_la("st0", 0)
_la("st0-closing", 0, extra=((0xFFFEE7, 0x09),))     # the slots cleared again
_la("st1-hold", 1, extra=((0x0203D4, 1),))
_la("st1-advance", 1, steps=60000000)
for st in range(2, 10):
    _la("st%d" % st, st)
_la("st5-busy-x", 5, extra=((0xFFFED2, 2),))
_la("st5-busy-y", 5, extra=((0xFFFED3, 2),))
_la("st10", 10)
_la("st255", 255)

# colour_table_load: thirty-two bytes and a guard
_pcase("loads", "_colour_table_load", "H'21CC60",
       bytes_=tuple((0x021F8C + i, 0xEE) for i in range(0x20))
       + ((0x021FAC, 0x5A),))

# card_ports_init: both port 6 starting states; always 1
for nm, p6 in (("p6-low", 0x00), ("p6-high", 0xFF)):
    _pcase(nm, "_card_ports_init", "H'2193AE", result="r6", rres="r0",
           bytes_=((0xFFFFC9, 0x00), (0xFFFFCB, p6), (0xFFFFC7, 0x00))
           + tuple((0x021F8C + i, 0xEE) for i in range(0x20)),
           words=((0x021CC0, 0x1234), (0x021CCA, 0), (0x021CC8, 0)))

# identity_copy: twenty bytes and a guard
_pcase("copies", "_identity_copy", "H'2116BA",
       bytes_=tuple((0x028E7A + i, 0xEE) for i in range(0x14))
       + ((0x028E8E, 0x5A),))

# design_buffer_clear: markers through the H'7D00 bytes, and the guard after
_pcase("clears", "_design_buffer_clear", "H'21C9AA",
       bytes_=((0x028F48, 0x77), (0x028F49, 0x77), (0x02A000, 0x77),
               (0x02F000, 0x77), (0x030C46, 0x77), (0x030C47, 0x77),
               (0x030C48, 0x5A)))

# terminator_stamp / terminator_restore: the H'021EF2 word table gives the
# offset; both bytes there and the two save slots are poisoned
TERM = ((0x021F72, 0xEE), (0x021F73, 0xEE),
        (0x03C7D8, 0x11), (0x03C7D9, 0x22),          # index 0 -> H'10
        (0x03C9C8, 0x33), (0x03C9C9, 0x44),          # index 2 -> H'200
        (0x03D7C8, 0x55), (0x03D7C9, 0x66))          # index 3 -> H'1000
TERMW = ((0x021EF2, 0x0010), (0x021EF4, 0x0080), (0x021EF6, 0x0200),
         (0x021EF8, 0x1000))
for nm, idx in (("idx0", 0), ("idx2", 2), ("idx3", 3)):
    _pcase(nm, "_terminator_stamp", "H'21C748", bytes_=TERM, words=TERMW,
           regs={"er6": "H'%08X" % idx}, rregs={"er0": "H'%08X" % idx})
for nm, idx in (("idx0", 0), ("idx2", 2), ("idx3", 3)):
    _pcase(nm, "_terminator_restore", "H'21C7AC", result="r6l", rres="r0l",
           bytes_=TERM + ((0x021F72, 0xAA), (0x021F73, 0xBB)), words=TERMW,
           regs={"er6": "H'%08X" % idx}, rregs={"er0": "H'%08X" % idx})

# int_udiv: both of the original's paths -- a divisor that fits sixteen
# bits (two DIVXU.W) and one that does not (the shift-subtract)
for nm, a, b in (("small", 100, 7), ("small-max", 0xFFFFFFFF, 3),
                 ("small-mid", 0x12345678, 0x1234), ("small-exact", 0x30, 0x10),
                 ("small-lt", 5, 7), ("big", 0x80000000, 0x10000),
                 ("big-eq", 0xFFFFFFFF, 0xFFFFFFFF), ("big-mid", 0x12345678, 0x23456),
                 ("big-lt", 5, 0x20000), ("big-max", 0xFFFFFFFF, 0x10001)):
    _pcase(nm, "_int_udiv", "H'20068C", result="er6", rres="er0",
           regs={"er6": "H'%08X" % a, "er5": "H'%08X" % b},
           rregs={"er0": "H'%08X" % a, "er1": "H'%08X" % b})

# H'216938 is delay_service (H'213BA0) again at another address: the same
# thirty bytes. It is compared against the C delay_service directly.
for nm, units, d9 in (("3-short", 3, 0x00), ("2-long", 2, 0x02), ("0", 0, 0)):
    _pcase(nm, "_delay_service", "H'216938", vector=True,
           bytes_=((0xFFFED9, d9),),
           regs={"er6": "H'%08X" % units}, rregs={"er0": "H'%08X" % units})
    cases[-1]["name"] = "delay_service_twin/" + nm


# ---- design_blocks_expand (H'218846) and slot_sew_check (H'219354) -----
# The stream is the H'028800 window (page link zero, so it wraps); a record
# is a seven-byte header -- four bytes, width, height, mode -- and width x
# height bitmap bytes (x2 for mode H'10, x12 for H'20), which
# stream_read_record puts at H'020D49. The expansion syncs to a mode-0
# record and then appends one record's bitmap per block.
def _rec(w, h, mode=0, fill=None, hdr=(0xC0, 0xC1, 0xC2, 0xC3)):
    n = w * h * {0: 1, 0x10: 2, 0x20: 12}.get(mode, 0)
    body = tuple(((fill if fill is not None else 0x30) + i) & 0xFF
                 for i in range(n))
    return tuple(hdr) + (w, h, mode) + body


def _expand_seed(records, ptr=0x20, blocks=2, link=0):
    s = slot_seed()

    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)

    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00020D06, 0)
    l(0x00021B8A, ptr)
    b(0x00020D05, blocks - 1)
    for i in range(0x100):
        b(0x00028800 + i, 0)
    l(0x00028800 + 0xFC, link)
    at = 0x00028800 + ptr
    for r in records:
        for v in r:
            b(at, v); at += 1
    for i in range(0x40):
        b(0x0004D2D0 + i, 0xEE)                 # the image: poison
    return s


def _expand_case(nm, records, steps=8000000, **kw):
    cases.append({
        "name": "design_blocks_expand/" + nm, "seed": _expand_seed(records, **kw),
        "original": {"addr": "H'218846", "result": "r6"},
        "rebuilt": {"symbol": "_design_blocks_expand", "result": "r0"},
        "steps": steps})


SYNC = _rec(1, 1, fill=0x10)
_expand_case("two-blocks", (SYNC, _rec(2, 3, fill=0x40), _rec(3, 2, fill=0x50)))
_expand_case("one-block", (SYNC, _rec(4, 1, fill=0x40)), blocks=1)
_expand_case("three-blocks", (SYNC, _rec(1, 2, fill=0x40), _rec(2, 2, fill=0x50),
                              _rec(3, 1, fill=0x60)), blocks=3)
# the sync passes over a mode-H'10 record before the first mode-0 one
_expand_case("sync-skips", (_rec(2, 1, mode=0x10, fill=0x70), SYNC,
                            _rec(2, 3, fill=0x40), _rec(3, 2, fill=0x50)))
# an unknown mode where a block should be: stream_read_record answers 0,
# the sync gives up, and the kind test fails
_expand_case("bad-mode", (SYNC, _rec(2, 3, fill=0x40), _rec(1, 1, mode=0x30)))
# a seek through a link that fails pointer_ok
_expand_case("seek-fail", (SYNC, _rec(2, 3, fill=0x40)), ptr=0x1FC,
             link=0x00E00000)
# a zero-area block appends nothing
_expand_case("zero-block", (SYNC, _rec(0, 5, fill=0x40), _rec(2, 1, fill=0x50)))


def _sewcheck_case(nm, arg, count=5, cc0=0, d12=0x08, badrec=None,
                   badptr=None, records=None, blocks=2, d06a=0,
                   steps=8000000):
    s, b, l = _slotcmd_seed(count, cc0)
    folded = ((arg - 1) + cc0 * 0x1B) & 0xFFFF
    off = (folded << 6) & 0xFFFF
    if off & 0x8000:
        off -= 0x10000
    src = (off + 0x00028800) & 0xFFFFFF
    for i in range(0x40):
        b(src + i, 0)
    if src != 0x00028800:
        b(src + 0x00, 0x5A)
    b(src + 0x01, blocks - 1)                   # -> H'020D05, the block count
    l(src + 0x06, d06a)                         # -> H'020D0A, mode-1's source
    b(src + 0x0E, d12)                          # -> H'020D12, the bit-3 gate
    if badrec is not None:
        l(src + 0x02, badrec)
    if badptr is not None:
        l(0x00028800 + 0x00, badptr)            # window[0] -> 021B8A
    if records is not None:
        ptr = 0x20
        l(0x00028800 + 0x00, ptr)               # window[0] -> 021B8A = ptr
        at = 0x00028800 + ptr
        for r in records:
            for v in r:
                b(at, v); at += 1
    for i in range(0x40):
        b(0x0004D2D0 + i, 0xEE)
    cases.append({
        "name": "slot_sew_check/" + nm, "seed": s,
        "original": {"addr": "H'219354", "regs": {"er6": "H'%08X" % arg},
                     "result": "r6"},
        "rebuilt": {"symbol": "_slot_sew_check", "regs": {"er0": "H'%08X" % arg},
                    "result": "r0"},
        "steps": steps})


_sewcheck_case("just-over", arg=6)
_sewcheck_case("bad-record", arg=3, badrec=0x00E00000)
_sewcheck_case("bad-pointer", arg=3, badptr=0x00E00000)
_sewcheck_case("no-bit3", arg=3, d12=0x00,
               records=(SYNC, _rec(2, 3, fill=0x40), _rec(3, 2, fill=0x50)))
_sewcheck_case("expand", arg=3,
               records=(SYNC, _rec(2, 3, fill=0x40), _rec(3, 2, fill=0x50)))
_sewcheck_case("expand-fail", arg=3,
               records=(SYNC, _rec(2, 3, fill=0x40), _rec(1, 1, mode=0x30)))
_sewcheck_case("stride", arg=1, cc0=1,
               records=(SYNC, _rec(2, 3, fill=0x40), _rec(3, 2, fill=0x50)))
# the pointer check reads the mode-0 source, the window: with a mode-1 source
# elsewhere (H'020D0A = H'200 -> H'028A00, all zero) and a bad pointer only in
# the window, checking the wrong source would pass
_sewcheck_case("ptr-source", arg=3, badptr=0x00E00000, d06a=0x200)


# ---- the next six: H'209DE4, H'21CD00, H'211700, H'20D876, H'210CFA/DB0 --
# record_shadow_take: the current item's record into the shadow
def _shadow(nm, item):
    rec = 0x0002001C + (item << 4)
    bs = tuple((rec + i, 0x40 + item * 0x10 + i) for i in range(0x10))
    bs += tuple((0x00020432 + i, 0xEE) for i in range(7)) + ((0x0002042F, 0xEE),)
    bs += ((0x00020422, item), (0x00028245, 0x37))
    _pcase(nm, "_record_shadow_take", "H'209DE4", bytes_=bs,
           longs=((0x00028F40, 0x00012345), (0x0002057A, 0xEEEEEEEE)))


_shadow("item0", 0)
_shadow("item3", 3)
_shadow("item27", 27)

# bus_state_check: the boot ROM identity at H'000100 against the copy at
# H'230382 (BOSV in the dump), then the two probe bytes; ASTCR seeded H'FF
DUMP = open('../MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin', 'rb').read()
COPY = tuple(DUMP[0x230382:0x230386])
ROM = tuple(DUMP[0x100:0x104])
assert COPY == ROM, (COPY, ROM)


def _bus(nm, rom=ROM, copy=COPY, p108=0x46, p2340=0x0C):
    bs = tuple((0x000100 + i, v) for i, v in enumerate(rom))
    bs += tuple((0x230382 + i, v) for i, v in enumerate(copy))
    bs += ((0x000108, p108), (0x002340, p2340), (0xFFFFED, 0xFF))
    _pcase(nm, "_bus_state_check", "H'21CD00", bytes_=bs)


_bus("match-46")
_bus("match-not-46", p108=0x47, p2340=0x0C)         # the 2340 probe is not asked
_bus("differ-0c", rom=(0x42, 0x4F, 0x53, 0x57))
_bus("differ-not-0c", rom=(0x42, 0x4F, 0x53, 0x57), p2340=0x0D)
_bus("differ-last", rom=ROM[:3] + (0x00,), p108=0x46)  # last byte decides
# a copy byte of H'80 or above is sign-extended and never matches the ROM's
_bus("high-copy", rom=(0x80, 0x4F, 0x53, 0x56), copy=(0x80, 0x4F, 0x53, 0x56),
     p108=0x46, p2340=0x0D)

# identity_write: the gate, then the write through the strap's flash driver.
# H'270000 is the identity's flash home; twenty bytes at H'028E7A go there.
IW = ((0xFFFEF7, 0x00), (0x020886, 0), (0x02089E, 0), (0xFFFED8, 0x00),
      (0xFFFED9, 0x00)) + tuple((0x028E7A + i, 0x50 + i) for i in range(0x14))
_pcase("gate-ed8-bit0", "_identity_write", "H'211700",
       bytes_=IW + ((0xFFFED8, 0x01),))
_pcase("gate-ed8-bit1", "_identity_write", "H'211700",
       bytes_=IW + ((0xFFFED8, 0x02),))
_pcase("gate-ed8-bit5", "_identity_write", "H'211700",
       bytes_=IW + ((0xFFFED8, 0x20),))
_pcase("gate-tx-busy", "_identity_write", "H'211700",
       bytes_=IW + ((0x020886, 1),))
_pcase("gate-rx-busy", "_identity_write", "H'211700",
       bytes_=IW + ((0x02089E, 1),))
# The two flash drivers are the recording stub (casestub.py), as in every
# other spec: run for real, the strap's driver programs nothing the
# comparison can see over the dump's own identity and never returns over an
# erased home, and the no-strap driver never returns at all. Stubbed, both
# paths run, and the page and source each was handed show at H'0204F4/F8.
_pcase("write-strap", "_identity_write", "H'211700", stub_flash=True,
       bytes_=IW + ((0xFFFED9, 0x02), (0xFFFED8, 0xC4)), steps=60000000)
_pcase("write-nostrap", "_identity_write", "H'211700", stub_flash=True,
       bytes_=IW + ((0xFFFED8, 0xC4),), steps=60000000)

# settings_request_run: each arm of H'0206AE but 1, which scans CARD at
# H'250000 and so sits inside the collision footprint
SR = ((0x000206A7, 0xFE), (0x000206A9, 0x03), (0x000206A6, 0x00))
_pcase("req-3-nothing", "_settings_request_run", "H'20D876",
       bytes_=SR + ((0x000206AE, 0x03),))
_pcase("req-2-erase", "_settings_request_run", "H'20D876", stub_flash=True,
       bytes_=SR + ((0x000206AE, 0x02),), steps=60000000)
# The probe arm hands the driver the address of a four-byte STACK temp as
# its source, and two stacks never agree, so the source sum H'0204F8 is
# left out of the comparison for this case alone; the page sum and the
# H'0206A7 answer (which, with the stub programming nothing, is "no") are
# compared. Run for real, the driver programs a whole 64K page from that
# temp -- the original's stack contents -- which is why it is stubbed.
_pcase("req-4-probe", "_settings_request_run", "H'20D876", stub_flash=True,
       bytes_=SR + ((0x000206AE, 0x04),), steps=60000000)
cases[-1]["exclude"] = ["H'0204F8:H'04"]
# Arm 8: H'13880 bytes cleared and handed to the driver. Run for real the
# driver never returns from that transfer on either side; stubbed, the
# clear and the call are compared.
_pcase("req-8-clear", "_settings_request_run", "H'20D876", stub_flash=True,
       bytes_=SR + ((0x000206AE, 0x08), (0x00028F48, 0x77), (0x0003C7C7, 0x77),
                    (0x0003C7C8, 0x5A)), steps=90000000)

# calibrate_x, calibrate_y and link_restart_wait each wait on an interrupt
# handler -- the motor timers' for the first two, the serial port's for the
# third -- and run for real neither side returns (tried, 200 million steps).
# So the routine that arms the wait is stubbed with an RTS on both images,
# the way dispatch_routines.json stubs motion_reset for its H'12 and H'13
# passes: motion_reset here (by address and by symbol), and for the link
# restart link_session_reset, which is what raises the busy byte. What the
# cases then measure is the glue -- targets, request bytes, the clears and
# the polls -- and not the moves or the reset, which have their own specs.
CAL = ((0xFFFED2, 0), (0xFFFED3, 0), (0xFFFDBF, 0x11), (0xFFFEF4, 0x22),
       (0xFFFD47, 0x77), (0xFFFD43, 0x77), (0xFFFD44, 0x77))
CALW = ((0xFFFD50, 0x0100), (0xFFFD52, 0x0100), (0xFFFD54, 0x0100),
        (0xFFFD56, 0x0100))
MOTION_STUB = ((0x21187C, "_motion_reset"),)
_pcase("run", "_calibrate_x", "H'210CFA", bytes_=CAL, words=CALW,
       stub=MOTION_STUB)
_pcase("run", "_calibrate_y", "H'210DB0", bytes_=CAL, words=CALW,
       stub=MOTION_STUB)
# with the motion busy the first wait would spin: not a case, since neither
# side could return -- the idle seed above is the only one that can
_pcase("run", "_link_restart_wait", "H'21C91A", vector=True,
       bytes_=((0x020886, 0), (0x02089E, 0), (0x020889, 0x05),
               (0x02088A, 0x00), (0xFFFED9, 0x00)),
       stub=((0x2167F2, "_link_session_reset"),))


# ---- the 78-102 tier: H'227294, H'228CEC, H'21C05E, H'21C3DC, H'21C80A,
# H'219540 and its helpers H'2182AA, H'2187E0, H'218E20 ------------------
def _stk(c, orig, reb):
    """Attach stacked arguments: dicts of offset -> 'n:H'xx' strings."""
    if orig:
        c["original"]["stack"] = orig
    if reb:
        c["rebuilt"]["stack"] = reb
    return c


# frame_codes_handover: five codes at H'04E695 into words at H'04E7BE + 2..
def _fch(nm, codes):
    bs = tuple((0x04E695 + i, v) for i, v in enumerate(codes))
    bs += tuple((0x04E7C0 + i, 0xEE) for i in range(12))       # slots 1-6
    _pcase(nm, "_frame_codes_handover", "H'227294", bytes_=bs)


_fch("five-plain", (0x05, 0x07, 0x10, 0x20, 0x33))
_fch("zero-stops", (0x05, 0x00, 0x09, 0x09, 0x09))
_fch("skips", (0x0A, 0x0B, 0x60, 0x11, 0x63))
_fch("skips-tail", (0x11, 0x61, 0x62, 0x22, 0x0B))
_fch("negative", (0x85, 0xFF, 0x80, 0x7F, 0x01))
_fch("all-skip", (0x0A, 0x0B, 0x60, 0x61, 0x62))

# move_step_count: dx in ER6, then dy and the two out-pointers stacked; the
# C takes dx, dy, divided, count in that order (er0, er1, er2, stack).
DIV, CNT = 0x00021E00, 0x00021E02


def _msc(nm, dx, dy, count_in=0x0000, thr=0x40A00000, step=0x40000000):
    c = {"name": "move_step_count/" + nm,
         "seed": _plain_seed(words=((DIV, 0xEEEE), (CNT, count_in)),
                             longs=((0x05EEAC, thr), (0x05EEB0, step))),
         "original": {"addr": "H'228CEC", "regs": {"er6": "H'%08X" % dx}},
         "rebuilt": {"symbol": "_move_step_count",
                     "regs": {"er0": "H'%08X" % dx, "er1": "H'%08X" % dy,
                              "er2": "H'%08X" % DIV}},
         "steps": 8000000}
    _stk(c, {"H'0004": "4:H'%08X" % dy, "H'0008": "4:H'%08X" % DIV,
             "H'000C": "4:H'%08X" % CNT},
         {"H'0004": "4:H'%08X" % CNT})
    cases.append(c)


_msc("small", 0x40400000, 0x40800000)               # 3, 4 under 5: one step
_msc("exact", 0x41400000, 0x40400000)               # 12 / 2 = 6
_msc("remainder", 0x41500000, 0x40400000)           # 13 / 2 = 6.5 -> 7
_msc("dy-larger", 0x40400000, 0x41A00000)           # 3, 20 -> 20 / 2 = 10
_msc("negative-dx", 0xC1400000, 0x40400000)         # -12 -> 6
_msc("negative-dy", 0x40400000, 0xC1A00000)         # -20 -> 10
_msc("forced", 0x40400000, 0x40800000, count_in=0x03E7)   # 4 / 2 = 2
_msc("at-threshold", 0x40A00000, 0x40400000)        # 5 is not over 5
_msc("just-over", 0x40A00001, 0x40400000)           # 5+ / 2 -> 3

# design_blocks_measure: the working design at H'03C7C8
def _dbm(nm, design, count=1, steps=8000000):
    bs = tuple((0x03C7C8 + i, v) for i, v in enumerate(design))
    bs += ((0x028244, count),)
    bs += tuple((0x021F1E + i, 0xEE) for i in range(8))
    bs += tuple((0x021F48 + i, 0xEE) for i in range(8))
    bs += tuple((0x021EF4 + i, 0xEE) for i in range(8))
    bs += tuple((0x028270 + i, 0xEE) for i in range(4))
    bs += tuple((0x028285 + i, 0xEE) for i in range(4))
    _pcase(nm, "_design_blocks_measure", "H'21C05E", bytes_=bs, steps=steps,
           words=((0xFFFED4, 0x0000),))


D1 = (0x05, 0x03, 0x0A, 0xFE, 0xF0, 0x04, 0x02, 0x02)       # deltas
_dbm("one-block", D1 + (0x80, 0x81))
_dbm("two-blocks", D1 + (0x80, 0x01, 0x11, 0x22, 0x33, 0x44, 0x80, 0x81),
     count=2)
# count 1 with an H'80 H'01: the block closes as the last, the 01 becomes 81
_dbm("last-cut", D1 + (0x80, 0x01, 0x11, 0x22, 0x80, 0x81), count=1)
_dbm("odd-codes", D1 + (0x80, 0x03, 0x11, 0x22, 0x80, 0x0F, 0x33, 0x44,
                        0x80, 0x81), count=3)
_dbm("even-codes", (0x05, 0x05, 0x80, 0x02, 0x10, 0xF0, 0x80, 0x0E, 0x20,
                    0x20, 0x80, 0x81))
_dbm("skip-80-80", (0x05, 0x05, 0x80, 0x80, 0x7F, 0x7F, 0x01, 0x01, 0x80,
                    0x81))
_dbm("unknown-code", (0x05, 0x05, 0x80, 0x55, 0x01, 0x01, 0x80, 0x81))
# an even code whose pair starts with 80: taken as a delta, not a command
_dbm("even-then-80", (0x05, 0x05, 0x80, 0x02, 0x80, 0x05, 0x01, 0x01, 0x80,
                      0x81))
# spans past ninety, so the tenths tell a divisor of ten from nine
_dbm("big-span", (0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x80, 0x81))
_dbm("negatives", (0xFB, 0xFD, 0xF6, 0x02, 0x10, 0xFC, 0x80, 0x81))
# no terminator at all: read to H'7CF6, cut and flagged
_dbm("overrun", (0x01, 0x01), steps=60000000)

# design_blocks_fit: spans in the tables, the item's slot, the hoop bounds
def _dbf(nm, spans, count=None, e8=0x0100, ea=0x0100, slot=2, item=0,
         rec=(0x32, 0x32)):
    bs = ((0x000201DC + 0x12 * item, slot), (0x020422, item),
          (0x028244, len(spans) if count is None else count))
    bs += ((0x02001C + (item << 4), rec[0]), (0x02001D + (item << 4), rec[1]),
           (0x020021 + (item << 4), 0x00))
    ws = ((0x0203E8, e8), (0x0203EA, ea),
          (0x028ECE + slot * 2, 0xEEEE), (0x028F06 + slot * 2, 0xEEEE),
          (0x020028 + (item << 4), 0), (0x02002A + (item << 4), 0))
    for i, (a, b) in enumerate(spans):
        ws += ((0x021F1E + i * 2, a), (0x021F48 + i * 2, b))
    _pcase(nm, "_design_blocks_fit", "H'21C3DC", result="r6l", rres="r0l",
           bytes_=bs, words=ws, steps=20000000)


_dbf("all-fit", ((0x0010, 0x0020), (0x0010, 0x0030), (0x0010, 0x0010)))
_dbf("second-fails", ((0x0010, 0x0020), (0x0700, 0x0030), (0x0010, 0x0010)))
_dbf("first-fails", ((0x0700, 0x0700),))
_dbf("none", ())
_dbf("clamp-zero", ((0x0010, 0x0020),), e8=0, ea=0)
_dbf("clamp-over", ((0x0010, 0x0020),), e8=0x0700, ea=0x0900)
_dbf("bounds-kept", ((0x0010, 0x0020),), e8=0x060E, ea=0x07D0)
_dbf("max-tracks", ((0x0010, 0x0030), (0x0010, 0x0020), (0x0010, 0x0040)))
_dbf("slot-5", ((0x0010, 0x0020),), slot=5, item=3)

# design_copy_prepare: the working design copied to H'028F48, prepared,
# and the two table words put back
def _dcp(nm, design, slot=2, item=0, steps=20000000):
    bs = tuple((0x03C7C8 + i, v) for i, v in enumerate(design))
    bs += tuple((0x028F48 + i, 0xEE) for i in range(len(design) + 4))
    bs += ((0x000201DC + 0x12 * item, slot), (0x020422, item))
    _pcase(nm, "_design_copy_prepare", "H'21C80A", bytes_=bs, steps=steps,
           words=((0x028ECE + slot * 2, 0x1234), (0x028F06 + slot * 2, 0x5678)),
           longs=((0x028F44, 0xEEEEEEEE),))


_dcp("short", (0x05, 0x03, 0x0A, 0xFE, 0x80, 0x81))
# an 81 as a delta byte, and an 81 that is not the terminator's
_dcp("odd-81", (0x05, 0x81, 0x80, 0x03, 0x01, 0x01, 0x80, 0x81, 0x77, 0x77))
# a colour code straight before the terminator: design_prepare's colour arm
# takes the pair after it as a step, so 80 03 80 81 eats the end and the
# scan runs to its bound, and the shift then counts down from what the
# caller left in ER1 -- H'21C80A's copy count in E1 over the H'028F06 word
# in R1, which design_copy_prepare now hands over. The case that used to be
# refused: 6 << 16 | H'5678 bytes copied up from H'028F48.
_dcp("colour-eats-end", (0x05, 0x81, 0x80, 0x03, 0x80, 0x81, 0x77, 0x77), steps=60000000)
_dcp("slot-5", (0x01, 0x01, 0x80, 0x81), slot=5, item=3)

# design_stream_copy / design_put_marker / design_append: through the
# stream window at H'028800, as the card leaves are
def _dsc_seed(stream, ptr=0x20, cbc=0x10, link=0):
    s = _card_leaf_seed(ptr=ptr, design=stream, link=link)
    def b(a, v):
        s["H'%06X" % a] = "H'%02X" % (v & 0xFF)
    def l(a, v):
        for i, sh in enumerate((24, 16, 8, 0)):
            b(a + i, (v >> sh) & 0xFF)
    l(0x00021CBC, cbc)
    for i in range(0x40):
        b(0x0003C7C8 + i, 0xEE)                 # the working design: poison
    return s


BLK0 = (0x01, 0x02, 0x03, 0x04, 0x80, 0x01)
BLK1 = (0x11, 0x12, 0x80, 0x01)
BLK2 = (0x21, 0x22, 0x23, 0x24, 0x80, 0x81)


def _dsc(nm, stream, skip, dst=0x0003C7D8, steps=8000000, **kw):
    c = {"name": "design_stream_copy/" + nm, "seed": _dsc_seed(stream, **kw),
         "original": {"addr": "H'2182AA", "regs": {"er6": "H'%08X" % dst},
                      "result": "er6"},
         "rebuilt": {"symbol": "_design_stream_copy",
                     "regs": {"er0": "H'%08X" % dst, "er1": "H'%08X" % skip},
                     "result": "er0"},
         "steps": steps}
    _stk(c, {"H'0004": "2:H'%04X" % skip}, None)
    cases.append(c)


_dsc("skip0", BLK0 + BLK1 + BLK2, 0)
_dsc("skip1", BLK0 + BLK1 + BLK2, 1)
_dsc("skip2", BLK0 + BLK1 + BLK2, 2)
_dsc("skip-81", BLK2 + BLK1, 1)                 # an 80 81 ends a block too
# an 80 xx (neither 01 nor 81) in a skipped block drops the pair after it
_dsc("skip-command", (0x01, 0x02, 0x80, 0x55, 0x80, 0x01, 0x99, 0x99) + BLK1
     + BLK2, 1)
# an 80 82 on an odd length in the copy is dropped with its neighbours
_dsc("drop-82", (0x01, 0x02, 0x80, 0x82, 0xAA, 0xBB, 0xCC, 0xDD, 0x03, 0x04,
                 0x80, 0x01) + BLK2, 0)
# an 80 82 on an even length is kept
_dsc("keep-82", (0x01, 0x02, 0x03, 0x80, 0x82, 0x04, 0x80, 0x01) + BLK2, 0)
# an 80 01 on an odd length does not end it
_dsc("odd-01", (0x01, 0x80, 0x01, 0x02, 0x80, 0x01) + BLK2, 0)
_dsc("seek-fail", BLK0 + BLK2, 0, ptr=0x1FC, link=0x00E00000)
_dsc("dst", BLK0 + BLK2, 0, dst=0x0003C7E0)

for nm, a, b in (("plain", 0x11, 0x22), ("zero-b", 0x33, 0x00)):
    c = {"name": "design_put_marker/" + nm, "seed": _dsc_seed((), cbc=0x08),
         "original": {"addr": "H'2187E0", "regs": {"er6": "H'%08X" % a}},
         "rebuilt": {"symbol": "_design_put_marker",
                     "regs": {"er0": "H'%08X" % a, "er1": "H'%08X" % b}},
         "steps": 8000000}
    _stk(c, {"H'0004": "2:H'%04X" % b}, None)
    cases.append(c)

for nm, skip, stream, ptr, link in (("skip0", 0, BLK0 + BLK2, 0x20, 0),
                                    ("skip1", 1, BLK0 + BLK1 + BLK2, 0x20, 0),
                                    ("seek-fail", 0, BLK0 + BLK2, 0x1FC,
                                     0x00E00000)):
    cases.append({
        "name": "design_append/" + nm,
        "seed": _dsc_seed(stream, ptr=ptr, link=link),
        "original": {"addr": "H'218E20", "regs": {"er6": "H'%08X" % skip},
                     "result": "r6"},
        "rebuilt": {"symbol": "_design_append", "regs": {"er0": "H'%08X" % skip},
                    "result": "r0"},
        "steps": 8000000})


# slot_open_sew: the slot-command seed with a bit-3 record, the pointer
# block, the palette gate and a stream of colour blocks at the window's +20
def _sos(nm, arg, skip=0, a=0x1E, b=0x00, count=5, cc0=0, d12=0x08, d15=0,
         cca=1, dd6=0, kind=1, item=0, stream=BLK0 + BLK1 + BLK2,
         steps=60000000):
    s, bb, l = _slotcmd_seed(count, cc0)
    folded = ((arg - 1) + cc0 * 0x1B) & 0xFFFF
    off = (folded << 6) & 0xFFFF
    if off & 0x8000:
        off -= 0x10000
    src = (off + 0x00028800) & 0xFFFFFF
    for i in range(0x40):
        bb(src + i, 0)
    if src != 0x00028800:
        bb(src + 0x00, 0x5A)
    bb(src + 0x0E, d12)                         # -> H'020D12
    bb(src + 0x11, d15)                         # -> H'020D15
    bb(0x00021CCA, (cca >> 8) & 0xFF); bb(0x00021CCB, cca & 0xFF)
    bb(0x00021DD6, (dd6 >> 8) & 0xFF); bb(0x00021DD7, dd6 & 0xFF)
    bb(0x00021CC8, 0); bb(0x00021CC9, 1)        # status starts 1
    bb(0x00020422, item)
    bb(0x000201DF + 0x12 * item, kind)
    l(0x00028800 + 0x08, 0x20)                  # window +8 -> 021B92 = stream
    for i, v in enumerate(stream):
        bb(0x00028800 + 0x20 + i, v)
    l(0x00021CBC, 0x10)
    for i in range(0x40):
        bb(0x0003C7C8 + i, 0xEE)
    c = {"name": "slot_open_sew/" + nm, "seed": s,
         "original": {"addr": "H'219540", "regs": {"er6": "H'%08X" % arg},
                      "result": "r6"},
         "rebuilt": {"symbol": "_slot_open_sew",
                     "regs": {"er0": "H'%08X" % arg, "er1": "H'%08X" % skip,
                              "er2": "H'%08X" % a},
                     "result": "r0"},
         "steps": steps}
    # GCC passes the fourth argument on the stack in a four-byte slot, the
    # word in its low half; the original's three are two-byte words
    _stk(c, {"H'0004": "2:H'%04X" % skip, "H'0006": "2:H'%04X" % a,
             "H'0008": "2:H'%04X" % b},
         {"H'0004": "4:H'%08X" % b})
    cases.append(c)


_sos("just-over", arg=6)
_sos("no-bit3", arg=3, d12=0x00)
_sos("append", arg=3)
_sos("append-skip1", arg=3, skip=1)
_sos("marker-b", arg=3, a=0x1E, b=0x07)
_sos("no-marker", arg=3, a=0, b=0)
_sos("marker-from-d15", arg=3, d15=0x0F)
# a kind-0 item forces the status to 1 whatever the leaves said
_sos("kind0", arg=3, kind=0)
_sos("kind0-skip1", arg=3, kind=0, skip=1)     # the append path, block two


# ---- card_page_locate (H'20C62C), frame_source_select (H'21CD9A),
# frame_scale_setup (H'21D58C) --------------------------------------------
# The locator's world: the strap, the H'02445F latch, the item's kind, the
# design count H'0206A3 from first slot H'0206A2, the stride H'021CC0, the
# two block tables and the pointer it leaves at H'020874.
def _cpl_bytes(strap=1, latch=0, kind=0, a2=2, a3=5, a7=0, item=0, slot=4,
               a6=0xFF, a8=0x00):
    bs = ((0xFFFED9, 0x02 if strap else 0x00), (0x02445F, latch),
          (0x0201DF + 0x12 * item, kind), (0x0201DC + 0x12 * item, slot),
          (0x020422, item), (0x0206A2, a2), (0x0206A3, a3), (0x0206A7, a7),
          (0x0206A6, a6), (0x0206A4, 0x00), (0x0206A8, a8), (0x0206A9, 0x77))
    bs += tuple((0x0206B7 + i, 0x10 + i) for i in range(8))
    bs += tuple((0x0206CF + i, 0x40 + i) for i in range(8))
    return bs


def _cpl(nm, slot, mode, cc0=0, **kw):
    c = {"name": "card_page_locate/" + nm,
         "seed": _plain_seed(bytes_=_cpl_bytes(slot=slot, **kw),
                             words=((0x021CC0, cc0),),
                             longs=((0x020874, 0x00021E10),
                                    (0x00021E10, 0xA1B2C3D4))),
         "original": {"addr": "H'20C62C", "regs": {"er6": "H'%08X" % slot},
                      "result": "r6l"},
         "rebuilt": {"symbol": "_card_page_locate",
                     "regs": {"er0": "H'%08X" % slot, "er1": "H'%08X" % mode},
                     "result": "r0l"},
         "steps": 8000000}
    _stk(c, {"H'0004": "2:H'%04X" % mode}, None)
    cases.append(c)


_cpl("mode-5", 4, 0x05)                 # neither a locate nor a read
_cpl("mode-0a-read", 4, 0x0A)           # one byte through the pointer
_cpl("no-strap", 4, 0x00, strap=0)
_cpl("latched", 4, 0x00, latch=1)
_cpl("kind-2", 4, 0x00, kind=2)
_cpl("no-designs", 4, 0x00, a3=0)
_cpl("past-range", 8, 0x00)             # 2 + 5 = 7 < 8
_cpl("at-first", 2, 0x00)               # folded - first = 0, not > 0
_cpl("below-first", 1, 0x00)
_cpl("ok-280000", 4, 0x00)              # table H'0206B7, pointer set
_cpl("ok-mode-9", 4, 0x09)              # located, no pointer
_cpl("ok-c00000", 4, 0x00, a7=1)        # table H'0206CF
_cpl("last-in-range", 7, 0x00)          # 2 + 5 = 7, within 5 = count
_cpl("stride", 4, 0x00, cc0=1, a2=0x1D, a3=5)   # folded 4 + 27 = 31
_cpl("item-3", 4, 0x00, item=3)
# The kind byte the locator hands the card-pass gate is recorded only by the
# gate's THIRD call (H'0206A8 reaching 2), which runs the whole settings
# bring-up to do it. The case: an empty card header at H'280000 (so the
# bring-up's scan has nothing to walk and comes back), the flash driver
# stubbed, the probe's source sum excluded. The first time this was tried
# the two sides parted inside settings_bringup itself, and that was a real
# fault there -- the header count less one taken as a byte -- fixed since;
# with it the gate's kind lands at H'0206A9 and its control is decidable.
_third = {"name": "card_page_locate/third-call-bringup",
          "seed": _plain_seed(bytes_=_cpl_bytes(slot=4, a8=0x02, a6=0x00)
                              + tuple((0x280024 + i, 0x00) for i in range(4))
                              + tuple((0x280030 + i, 0x00) for i in range(4)),
                              words=((0x021CC0, 0),),
                              longs=((0x020874, 0x00021E10),
                                     (0x00021E10, 0xA1B2C3D4)),
                              stub_flash=True),
          "original": {"addr": "H'20C62C", "regs": {"er6": "H'%08X" % 4},
                       "stack": {"H'0004": "2:H'0000"}, "result": "r6l"},
          "rebuilt": {"symbol": "_card_page_locate",
                      "regs": {"er0": "H'%08X" % 4, "er1": "H'%08X" % 0},
                      "result": "r0l"},
          "exclude": ["H'0204F8:H'04"],
          "steps": 20000000}
cases.append(_third)

# frame_source_select: the length, the move count, the item's kind and
# attribute bit, and the locator's world for the card path, which an item
# of kind 0 takes (the locator wants kind 0; kinds 0, 1 and 3 all choose).
def _fss(nm, kind, attr=0, merge=None, steps=20000000, **kw):
    bs = _cpl_bytes(kind=kind, **kw)
    bs += ((0xFFFDB0, 0x0B), (0x0240B8 + 4, 0x08 if attr else 0x00),
           (0x021FAC, 0x77), (0x021FC3, 0x77), (0x028E8E, 0xFF))
    if merge is not None:
        bs += ((0x020402, merge),)
    c = {"name": "frame_source_select/" + nm,
         "seed": _plain_seed(bytes_=bs, longs=((0x028F40, 0x00001000),
                                               (0x021FBA, 0xEEEEEEEE),
                                               (0x044E00, 0xEEEEEEEE),
                                               (0x021FAE, 0xEEEEEEEE),
                                               (0x020406, 0x00028A00))),
         "original": {"addr": "H'21CD9A", "result": "r6"},
         "rebuilt": {"symbol": "_frame_source_select", "result": "r0"},
         "steps": steps}
    cases.append(c)


_fss("kind-2", 2)                       # H'FFFF
_fss("kind-0", 0)                       # answers without choosing
_fss("kind-3", 3)
_fss("kind-1-attr", 1, attr=1)          # selector 1: the working design
_fss("kind-1-default", 1)               # selector 0: seek the slot
_fss("kind-1-default-len", 1, )
cases[-1]["seed"]["H'028F42"] = "H'20"; cases[-1]["seed"]["H'028F43"] = "H'00"

# frame_scale_setup: the two scales, the length, and the selector it does
# NOT reset -- a stale H'021FAC comes through when nothing chooses
def _fsc(nm, kind=1, attr=0, merge=None, stale=0x00, x=0x32, y=0x32,
         item=0, **kw):
    bs = _cpl_bytes(kind=kind, item=item, **kw)
    rec = 0x02001C + (item << 4)
    bs += ((rec, x), (rec + 1, y), (0x0240B8 + 4, 0x08 if attr else 0x00),
           (0x021FAC, stale), (0x021FC2, 0x77))
    if merge is not None:
        bs += ((0x020402, merge),)
    _pcase(nm, "_frame_scale_setup", "H'21D58C", bytes_=bs, steps=20000000,
           longs=((0x028F40, 0x00001000), (0x021FBE, 0xEEEEEEEE),
                  (0x044E04, 0xEEEEEEEE), (0x021FB2, 0xEEEEEEEE),
                  (0x02040A, 0x00028B00)))


_fsc("attr", attr=1)
_fsc("kind3-merge", kind=3, merge=1)
_fsc("kind3-no-merge", kind=3, merge=0)
_fsc("card", kind=0)                    # the locator says yes: selector 3
_fsc("stale", stale=0x07)               # nothing chooses: the buffer
_fsc("stale-2", stale=0x02, merge=1)    # a stale 2 still picks the merge
_fsc("scales-low", x=0x10, y=0x20)      # both factors 1.0
_fsc("scales-mixed", x=0x64, y=0x10)
_fsc("item-3", item=3, attr=1)
# H'32 is the identity either way (50 * 2 / 100 = 1.0), so the threshold
# only shows one past it
_fsc("scale-just-over", x=0x33, y=0x32)


# ---- step_next (H'21CF70) and step_command_decode (H'21D214) -----------
# The step cursor's reader. Its world: the two sources the frame set up
# (pointer H'044E00 + offset H'021FAE, pointer H'044E04 + offset H'021FB2),
# the selector H'021FAC, the pending-move count H'021FC3 with its tables,
# the progress factor H'021FBA, and -- for the stream form -- the stream
# window. The design read through the pointer sits in RAM at H'028F48.
SDX, SDY, SREC = 0x00021E00, 0x00021E02, 0x00021E04


def _sn_bytes(design, sel=1, moves=0, latch=0, pair=None):
    bs = tuple((0x028F48 + i, v) for i, v in enumerate(design))
    bs += ((0x021FAC, sel), (0x021FC3, moves), (0x028E8E, 0xFB | (latch << 2)),
           (0xFFFEF2, 0x77), (0x020002, 0x77), (0x021FB6, 0x66), (0x021FB7, 0x66))
    bs += tuple((0xFFFD6F + i, 0x30 + i) for i in range(1, 6))    # move tables
    bs += tuple((0xFFFD7F + i, 0x40 + i) for i in range(1, 6))
    bs += tuple((0xFFFD8F + i, 0x50 + i) for i in range(1, 6))
    bs += tuple((0xFFFD9F + i, 0x60 + i) for i in range(1, 6))
    bs += tuple((0x021E00 + i, 0xEE) for i in range(14))
    bs += ((0x0003C7C8 + 0x1B57E, 0x77), (0x0003C7C8 + 0x1B57F, 0x77),
           (0x00028F48 + 0x1B57E, 0x77), (0x00028F48 + 0x1B57F, 0x77))
    if pair is not None:
        bs += ((0x021FB6, pair[0]), (0x021FB7, pair[1]))
    return bs


def _sn_longs(off=0, pos=0, base=0x00028F48, base2=0x00028F48,
              factor=0x3F800000):
    return ((0x044E00, base), (0x021FAE, off), (0x044E04, base2),
            (0x021FB2, pos), (0x021FBA, factor), (0x044E08, 0xEEEEEEEE),
            (0x020874, 0x00021E10), (0x00021E10, 0x0A0B0C0D))


def _sn(nm, design=(0x05, 0x03, 0x80, 0x81), steps=8000000, longs=(),
        seed_extra=None, **kw):
    s = _plain_seed(bytes_=_sn_bytes(design, **kw),
                    longs=_sn_longs(**dict(longs)), vector=True)
    if seed_extra:
        s.update(seed_extra)
    c = {"name": "step_next/" + nm, "seed": s,
         "original": {"addr": "H'21CF70", "regs": {"er6": "H'%08X" % SDX},
                      "result": "r6"},
         "rebuilt": {"symbol": "_step_next",
                     "regs": {"er0": "H'%08X" % SDX, "er1": "H'%08X" % SDY,
                              "er2": "H'%08X" % SREC},
                     "result": "r0"},
         "steps": steps}
    _stk(c, {"H'0004": "4:H'%08X" % SDY, "H'0008": "4:H'%08X" % SREC}, None)
    cases.append(c)


# past the design area's end: cut and flagged, by selector
for sel in (1, 2, 3, 0):
    _sn("past-end-sel%d" % sel, sel=sel,
        longs=(("base2", 0x0003C7C8), ("pos", 0x00007D01)))
_sn("at-end", sel=1, longs=(("base2", 0x0003C7C8), ("pos", 0x00007D00)))
_sn("latched", latch=1)
# a plain pair through the pointer, selectors 1 and 2, with an offset
_sn("plain-sel1", design=(0x05, 0x03, 0x0A, 0xFE, 0x80, 0x81))
_sn("plain-sel2-off2", sel=2, design=(0x05, 0x03, 0x0A, 0xFE, 0x80, 0x81),
    longs=(("off", 2),))
_sn("negative", design=(0xFB, 0xF0, 0x80, 0x81))
# the progress byte: offset times the factor
_sn("progress", design=(0x05, 0x03, 0x0A, 0xFE, 0x80, 0x81),
    longs=(("off", 4), ("factor", 0x41200000)))           # 4 * 10 = 40
# pending moves come first, from the tables, counting down
_sn("moves-2", moves=2)
_sn("moves-1", moves=1)
# selector 3 reads two bytes through the card page pointer
_sn("card-sel3", sel=3)
# any other selector pops two bytes from the stream
_sn("stream-sel0", sel=0)
# the terminators
_sn("end-81", design=(0x80, 0x81))
_sn("end-88", design=(0x80, 0x88))
# commands: an odd code (colour), an even code (jump), 80 80 with and
# without the 7, and an unknown code
_sn("cmd-03", design=(0x80, 0x03, 0x11, 0x22, 0x80, 0x81))
_sn("cmd-04", design=(0x80, 0x04, 0xF1, 0x22, 0x80, 0x81))
_sn("cmd-80-07", design=(0x80, 0x80, 0x07, 0x22, 0x80, 0x81))
_sn("cmd-80-06", design=(0x80, 0x80, 0x06, 0x22, 0x80, 0x81))
_sn("cmd-55", design=(0x80, 0x55, 0x11, 0x22, 0x80, 0x81))
# a command that comes out of the pending-move tables (80 03 at index 1):
# the decoder's own next pair then comes from the design, the count being
# spent
_sn("cmd-from-moves", design=(0x05, 0x03, 0x80, 0x81), moves=1)
cases[-1]["seed"]["H'FFFD70"] = "H'80"; cases[-1]["seed"]["H'FFFD80"] = "H'03"

# step_command_decode alone: the pair at H'021FB6, base, the three
# out-pointers stacked (base last)
def _scd(nm, pair, design=(0x11, 0x22, 0x80, 0x81), sel=1, moves=0):
    s = _plain_seed(bytes_=_sn_bytes(design, sel=sel, moves=moves, pair=pair),
                    longs=_sn_longs())
    c = {"name": "step_command_decode/" + nm, "seed": s,
         "original": {"addr": "H'21D214", "regs": {"er6": "H'00021FB6"},
                      "result": "r6l"},
         "rebuilt": {"symbol": "_step_command_decode",
                     "regs": {"er0": "H'00021FB6", "er1": "H'00028F48",
                              "er2": "H'%08X" % SDX},
                     "result": "r0l"},
         "steps": 8000000}
    _stk(c, {"H'0004": "4:H'00028F48", "H'0008": "4:H'%08X" % SREC,
             "H'000C": "4:H'%08X" % SDX, "H'0010": "4:H'%08X" % SDY},
         {"H'0004": "4:H'%08X" % SDY, "H'0008": "4:H'%08X" % SREC})
    cases.append(c)


_scd("odd-03", (0x80, 0x03))
_scd("odd-0B", (0x80, 0x0B))
_scd("odd-0F", (0x80, 0x0F), design=(0xF0, 0x0F, 0x80, 0x81))
_scd("even-04", (0x80, 0x04))
_scd("even-0E", (0x80, 0x0E))
_scd("80-07", (0x80, 0x80), design=(0x07, 0x22, 0x80, 0x81))
_scd("80-other", (0x80, 0x80))
_scd("unknown-08", (0x80, 0x08))
_scd("unknown-55", (0x80, 0x55))
_scd("odd-moves", (0x80, 0x03), moves=2)
_scd("even-sel3", (0x80, 0x04), sel=3)
_scd("odd-stream", (0x80, 0x03), sel=0)


# ---- sew_time_estimate (H'212F68) --------------------------------------
# The design in the sewing buffer; the speed curve at H'20018C and the
# constant at H'200218 are the prologue's own data, the same in both
# images. R0 on entry is the slew's "previous" -- a register leak the C
# takes as its argument -- so the cases set it on both sides alike.
def _ste(nm, design, prev=0, steps=20000000):
    bs = tuple((0x028F48 + i, v) for i, v in enumerate(design))
    cases.append({
        "name": "sew_time_estimate/" + nm, "seed": _plain_seed(bytes_=bs),
        "original": {"addr": "H'212F68", "regs": {"er0": "H'%08X" % prev},
                     "result": "r6"},
        "rebuilt": {"symbol": "_sew_time_estimate",
                    "regs": {"er0": "H'%08X" % prev}, "result": "r0"},
        "steps": steps})


END = (0x80, 0x81)
_ste("three-small", (0x05, 0x03, 0x0A, 0xFE, 0x02, 0x02) + END)
_ste("one", (0x05, 0x03) + END)
_ste("empty", END)
# the ring holds the last three stitches; a big one falls out after three
_ste("ring", (0x40, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01) + END)
# components on the curve's edge and past it: H'46, H'47 (the line), and
# a pair that cannot reach H'7D0 -- bytes stop at H'7F -- so the cap is
# transcribed but out of reach here
_ste("at-46", (0x46, 0x00) + END)
_ste("past-46", (0x47, 0x00) + END)
_ste("max-7f", (0x7F, 0x80) + END)
# codes: a colour code takes the pair after it as a stitch; 8 does not;
# H'10 is left in place and read again as a stitch byte; 80 80 skips three
_ste("code-03", (0x05, 0x03, 0x80, 0x03, 0x30, 0x30, 0x05, 0x03) + END)
# (8 and H'10 leave the walk one byte behind, so the byte after them pairs
# with the code byte itself and the design has to be laid out for that;
# 80 80 skips the three after the second 80. Laid out otherwise the walk
# never meets an aligned 80 81 and neither side returns -- tried.)
_ste("code-08", (0x05, 0x03, 0x80, 0x08, 0x55) + END)
_ste("code-10", (0x05, 0x03, 0x80, 0x10, 0x55) + END)
_ste("code-80", (0x05, 0x03, 0x80, 0x80, 0x11, 0x22) + END)
_ste("code-0F", (0x80, 0x0F, 0x30, 0x30) + END)
# the slew: a previous speed the first turn cannot drop H'14 below, and one
# already clamped to 100
_ste("prev-50", (0x05, 0x03) + END, prev=0x50)
_ste("prev-200", (0x05, 0x03, 0x05, 0x03) + END, prev=0x200)
# a long run of the largest stitches, so the total clears a minute and the
# answer is not 0 -- the short designs above all answer 0
_ste("long", (0x7F, 0x08) * 600 + END, steps=60000000)
_ste("long-mixed", sum((((0x10 + (i & 7)) & 0xFF, 0x7F) for i in range(400)), ())
     + END, steps=60000000)
# The answer's unit is about 55,000 tenths, so anything that moves one
# stitch's time moves nothing the comparison can see; these long designs
# turn per-stitch effects into whole units. On the curve's edge; a ring
# where one big stitch in four is what the ring of six remembers; and a
# sawtooth whose drops the slew has to walk down H'14 at a time.
_ste("at-46-long", (0x46, 0x00) * 600 + END, steps=60000000)
_ste("ring-long", ((0x7F, 0x08) + (0x01, 0x01) * 3) * 600 + END, steps=60000000)
_ste("sawtooth", ((0x7F, 0x08) + (0x01, 0x01) * 5) * 400 + END, steps=60000000)
_ste("sawtooth-prev", ((0x7F, 0x08) + (0x01, 0x01) * 5) * 400 + END, prev=0x200,
     steps=60000000)
# a negative dy every stitch: |dy| is 16, the raw byte would be H'FFF0
_ste("neg-long", (0x01, 0xF0) * 600 + END, steps=60000000)
# The per-stitch constant H'38 can only show where the total sits just
# under a unit boundary, so this design's stitch count is chosen -- in
# float32, as the routine computes -- so that 56 a stitch rounds down to
# one answer and 57 a stitch rounds up to the next. Zero stitches take the
# curve's first entry (0) and the constant alone; the buffer is a fill.
import struct
def _f32(x):
    return struct.unpack('>f', struct.pack('>f', x))[0]
_SCALE = struct.unpack('>f', bytes.fromhex('3F8B020C'))[0]
def _answer(n, per):
    return int(_f32(_f32(_f32(float(n * per)) / _f32(60000.0)) * _SCALE))
_N = next(n for n in range(14000, 15900) if _answer(n, 56) != _answer(n, 57))
c = {"name": "sew_time_estimate/offset-boundary",
     "seed": _plain_seed(bytes_=((0x028F48 + 2 * _N, 0x80), (0x028F49 + 2 * _N, 0x81))),
     "fill": {"H'028F48:H'%04X" % (2 * _N): "H'00"},
     "original": {"addr": "H'212F68", "regs": {"er0": "H'00000000"}, "result": "r6"},
     "rebuilt": {"symbol": "_sew_time_estimate", "regs": {"er0": "H'00000000"},
                 "result": "r0"},
     "steps": 60000000}
cases.append(c)
# the gate shut: status may drop and the design is cut instead
_sos("gate-shut", arg=3, cca=0)
_sos("stride", arg=1, cc0=1)


# ---- link_position_request (H'207C1A) -----------------------------------
# The H'0203DC = 1 handler, by phase H'FFFEEA. Phase 0 is the geometry: the
# item's record (scales at +0/+1, mirror +5, angle +6, offsets +C/+E), its
# slot's width and height in the H'028ECE / H'028F06 tables, the hoop
# H'0203E0/E2, the corrections H'FFFDC4/C6 and the position H'FFFD50/52.
def _lpr(nm, phase=0, item=0, slot=2, x=0x32, y=0x32, mir=0, rot=0x24,
         xoff=0, yoff=0, width=0x0100, height=0x0200, hx=0x0400, hy=0x0500,
         dc4=0, dc6=0, px=0x0080, py=0x0090, tx=0, rx=0, steps=20000000):
    rec = 0x02001C + (item << 4)
    bs = ((0xFFFEEA, phase), (0x020422, item), (0x0201DC + 0x12 * item, slot),
          (rec, x), (rec + 1, y), (rec + 5, mir), (rec + 6, rot),
          (0x020886, tx), (0x02089E, rx), (0x020889, 0x77), (0x0203DC, 0x01),
          (0x0203F8, 0xEE), (0x0203F9, 0xEE), (0x0203FA, 0xEE), (0x0203FB, 0xEE))
    ws = ((rec + 0x0C, xoff & 0xFFFF), (rec + 0x0E, yoff & 0xFFFF),
          (0x028ECE + slot * 2, width), (0x028F06 + slot * 2, height),
          (0x0203E0, hx), (0x0203E2, hy), (0xFFFDC4, dc4 & 0xFFFF),
          (0xFFFDC6, dc6 & 0xFFFF), (0xFFFD50, px & 0xFFFF), (0xFFFD52, py & 0xFFFF))
    _pcase(nm, "_link_position_request", "H'207C1A", bytes_=bs, words=ws,
           vector=True, steps=steps)


_lpr("phase0-plain")
_lpr("phase0-angle", rot=20)
_lpr("phase0-angle-45", rot=45)
# H'24 is skipped as "no angle", and it IS zero radians (5 x 36 - 180), so
# the skip only shows on another byte the test could mistake for it
_lpr("phase0-angle-36", rot=0x36)
_lpr("phase0-mirror", mir=1)
_lpr("phase0-mirror-angle", mir=1, rot=60)
_lpr("phase0-scales", x=0x64, y=0x19)
_lpr("phase0-offsets", xoff=12, yoff=-7, dc4=5, dc6=-3)
_lpr("phase0-far", px=0x0700, py=0x0800)             # both clamp to zero
_lpr("phase0-far-x", px=0x0700)
_lpr("phase0-busy", tx=1)                            # geometry, no reset
_lpr("phase0-item3", item=3, slot=5, rot=30)
_lpr("phase1-idle", phase=1)
_lpr("phase1-busy", phase=1, rx=1)
_lpr("phase2-idle", phase=2)
_lpr("phase2-busy", phase=2, tx=1)
_lpr("phase3", phase=3)


# ---- stitch_direction_classify (H'212C74) --------------------------------
# The step counts H'FFFD58/5A, the direction bits H'FFFF00, the four
# counters H'02087C-7F and the flag byte H'020423. dx is never 0: the
# original's angle is then an uninitialised stack float.
def _sdc(nm, dx, dy, dirbits, c7c=0, c7d=0, c7e=0, c7f=0):
    bs = ((0xFFFF00, dirbits), (0x020423, 0xEE), (0x02087C, c7c),
          (0x02087D, c7d), (0x02087E, c7e), (0x02087F, c7f))
    _pcase(nm, "_stitch_direction_classify", "H'212C74", bytes_=bs,
           words=((0xFFFD58, dx), (0xFFFD5A, dy)), steps=8000000)


# 45 degrees in each quadrant: flag bits 4..7, and only 0..3 for the bands
_sdc("q-both", 10, 10, 0x03)
_sdc("q-y-only", 10, 10, 0x02)             # angle - pi: about -135 degrees
_sdc("q-neither", 10, 10, 0x00)            # angle + pi: 225 -> past the bands
_sdc("q-x-only", 10, 10, 0x01)             # -45: on the band's edge
# the -15..-45 band with x only: 30 degrees down
_sdc("band-a", 100, 58, 0x01)              # atan(0.58) = 30.1 deg -> -30
_sdc("band-a-count", 100, 58, 0x01, c7e=1, c7c=2)
_sdc("band-a-limits", 100, 58, 0x01, c7e=2, c7c=3)
_sdc("band-a-edge-15", 100, 27, 0x01)      # -15.1 deg, just inside
_sdc("band-a-edge-14", 100, 25, 0x01)      # -14.0, outside: counters clear
# the 135..165 band with y only: angle - pi of a 30-degree move lands at
# -150; with neither bit, angle + pi of 30 degrees lands at 210, so the
# band is reached from x-only-negated? No: it is the y-only quadrant's
# mirror -- 150 degrees comes from atan of a negative ratio plus pi
_sdc("band-b", 100, 0xFFC6, 0x00)          # atan(-0.58) = -30 + 180 = 150
_sdc("band-b-count", 100, 0xFFC6, 0x00, c7f=1, c7d=2)
_sdc("band-b-limits", 100, 0xFFC6, 0x00, c7f=2, c7d=3)
_sdc("band-b-edge-165", 100, 0xFFE5, 0x00)   # -15.1 + 180 = 164.9, inside
_sdc("band-b-edge-166", 100, 0xFFE7, 0x00)   # -14.0 + 180 = 166.0, outside
# neither band: counters seeded and cleared
_sdc("none-clears", 100, 10, 0x03, c7c=2, c7d=1, c7e=1, c7f=2)
_sdc("steep", 10, 100, 0x03)
_sdc("negative-dx", 0xFF9C, 58, 0x01)      # a negative count: atan of a negative
# y only with a negative ratio: -30 less pi is -210, no band -- but plus pi
# it would be 150 and in one, which is what tells the two quadrant fixes
_sdc("y-only-neg", 100, 0xFFC6, 0x02)
# 133 degrees: outside the second band's lower edge at 135
_sdc("band-b-edge-133", 100, 0xFF95, 0x00)
# 45.6 degrees down: just outside the first band's -45 edge
_sdc("band-a-edge-45", 100, 102, 0x01)


# ---- item_defaults_if_invalid (H'2094E4), sew_output_step (H'21D7A0),
# move_output (H'228A9C) --------------------------------------------------
VALID_REC = (0x32, 0x32, 0x32, 0x32, 0x5F, 0x00, 0x24, 0x32, 0x32, 0x00, 0x00,
             0x00)


def _rec_bytes(item=0, valid=True):
    rec = 0x02001C + (item << 4)
    bs = tuple((rec + i, v) for i, v in enumerate(VALID_REC))
    if not valid:
        bs += ((rec + 4, 0x5E),)
    bs += ((0x020422, item),) + tuple((0x020426 + i, 0xEE) for i in range(12))
    return bs


_pcase("valid", "_item_defaults_if_invalid", "H'2094E4", bytes_=_rec_bytes())
_pcase("invalid", "_item_defaults_if_invalid", "H'2094E4",
       bytes_=_rec_bytes(valid=False))
_pcase("invalid-item2", "_item_defaults_if_invalid", "H'2094E4",
       bytes_=_rec_bytes(item=2, valid=False))

# the writer's world: the output at H'03D000 + H'021FB2, the progress
# factor, the link and drop flags, the totals
OUT = 0x0003D000
SDXP, SDYP, SKP = 0x00021E20, 0x00021E22, 0x00021E24


def _sos_bytes(sel=1, tx=0, rx=0, e8e=0x00, last=0x77, dxb=0x05, dyb=0xFB,
               kind=0, item=0, valid=True):
    bs = ((0x021FAC, sel), (0x020886, tx), (0x02089E, rx), (0x028E8E, e8e),
          (0x021FC2, last), (0xFFFEF3, 0xEE), (0x020889, 0x77),
          (0xFFFED7, 0x00), (0x04E75A, 0xEE), (0x04E75B, 0xEE),
          (0x04E75C, 0xEE), (0x04E75D, 0xEE))
    bs += tuple((OUT + i, 0xEE) for i in range(8))
    bs += ((OUT + 0x1B57E, 0xEE), (OUT + 0x1B57F, 0xEE))
    bs += ((SDXP, 0x00), (SDXP + 1, dxb), (SDYP, 0x00), (SDYP + 1, dyb),
           (SKP, kind >> 8), (SKP + 1, kind & 0xFF))
    bs += _rec_bytes(item=item, valid=valid)
    return bs


def _sosw(pos=4, factor=0x3F800000):
    return ((0x044E04, OUT), (0x021FB2, pos), (0x021FBE, factor),
            (0x044E08, 0xEEEEEEEE))


def _sost(nm, pos=4, steps=20000000, words=(), longs=(), **kw):
    c = {"name": "sew_output_step/" + nm,
         "seed": _plain_seed(bytes_=_sos_bytes(**kw), vector=True,
                             words=((0x02040E, 0x0100), (0x020410, 0x0200),
                                    (0xFFFED4, 0x0000)) + tuple(words),
                             longs=_sosw(pos=pos) + tuple(longs)),
         "original": {"addr": "H'21D7A0", "regs": {"er6": "H'%08X" % SDXP},
                      "result": "r6"},
         "rebuilt": {"symbol": "_sew_output_step",
                     "regs": {"er0": "H'%08X" % SDXP, "er1": "H'%08X" % SDYP,
                              "er2": "H'%08X" % SKP},
                     "result": "r0"},
         "steps": steps}
    _stk(c, {"H'0004": "4:H'%08X" % SDYP, "H'0008": "4:H'%08X" % SKP}, None)
    cases.append(c)


# progress unchanged (H'021FC2 = 4 * 1.0 = 4): the kinds
_sost("plain", last=4)
_sost("colour", last=4, kind=2)
_sost("jump", last=4, kind=1)
_sost("end", last=4, kind=3)
_sost("unknown-kind", last=4, kind=5)
_sost("negative-deltas", last=4, dxb=0xF0, dyb=0x80)
# the progress changed: sent when the link is quiet, with bit 3 already up
# (one wait), with neither bit (eleven waits), or not at all when busy
_sost("progress-sent-bit3", e8e=0x08, steps=60000000)
_sost("progress-sent-waits", e8e=0x00, steps=60000000)
_sost("progress-tx-busy", tx=1)
_sost("progress-rx-busy", rx=1)
# past the output's end, by selector
for sel in (1, 2, 3, 0):
    _sost("past-end-sel%d" % sel, sel=sel, pos=0x0074BF, last=0x77)
_sost("at-end", pos=0x0074BE, last=0x77)
# the design being dropped: defaults if the record is bad, not for selector 2
_sost("dropping-valid", e8e=0x04, last=4)
_sost("dropping-invalid", e8e=0x04, last=4, valid=False)
_sost("dropping-sel2-invalid", e8e=0x04, last=4, valid=False, sel=2)
# dropping AND the progress changed: the send is skipped for the drop
_sost("dropping-progress", e8e=0x04, last=0x77)


# move_output: the frame's five codes and the reset flag, over the writer's
# world with the previous step's state seeded
def _mo(nm, dx=0x0005, dy=0xFFFB, last=0, codes=(0, 0, 0, 0, 0), reset=0,
        kind=0, prev=(0x0003, 0x0004), prev_codes=(0, 0, 0, 0, 0),
        steps=20000000):
    bs = _sos_bytes(last=4)
    bs += ((0x04E7BA, 0x00), (0x04E7BB, reset))
    bs += tuple((0x04E68B + i, v) for i, v in enumerate(codes))
    ws = ((0x04E758, kind), (0x04E7BC, prev[0]), (0x04E7BE, prev[1]),
          (0x02040E, 0x0100), (0x020410, 0x0200), (0xFFFED4, 0x0000))
    ws += tuple((0x04E7C0 + 2 * i, v) for i, v in enumerate(prev_codes))
    c = {"name": "move_output/" + nm,
         "seed": _plain_seed(bytes_=bs, words=ws, vector=True, longs=_sosw()),
         "original": {"addr": "H'228A9C", "regs": {"er6": "H'%08X" % dx}},
         "rebuilt": {"symbol": "_move_output",
                     "regs": {"er0": "H'%08X" % dx, "er1": "H'%08X" % dy,
                              "er2": "H'%08X" % last}},
         "steps": steps}
    _stk(c, {"H'0004": "2:H'%04X" % dy, "H'0006": "2:H'%04X" % last}, None)
    cases.append(c)


_mo("plain")
_mo("reset-flag", reset=1, prev_codes=(2, 0, 0, 0, 7))    # cleared, not written
_mo("kind-2", kind=2, prev_codes=(0x11, 0, 0, 0, 0))     # nothing at all
_mo("kind-1", kind=1)                                    # becomes 2
_mo("codes", codes=(0x05, 0x07, 0x10, 0x20, 0x33))
_mo("codes-skipped", codes=(0x0A, 0x60, 0x61, 0x62, 0x44))
_mo("codes-kind", codes=(0x0B, 0x05, 0x63, 0, 0))
_mo("codes-negative", codes=(0x85, 0xFF, 0, 0, 0))
_mo("last-fills", last=1, codes=(0x05, 0, 0, 0, 0))
_mo("last-with-one", last=1, codes=(0x05, 0x01, 0, 0, 0))   # a 1 stops the fill
_mo("last-zero", last=0, codes=(0x05, 0, 0, 0, 0))
_mo("prev-colour", prev_codes=(2, 0, 0, 0, 0))            # the written step is 80 01
_mo("prev-end", prev_codes=(3, 0, 0, 0, 0))


# ---- stitch_plan (H'2131DA) ---------------------------------------------
# The sewing buffer from the position H'FFFD64, the two limits H'FFFD4B/4C,
# the last speed H'020880 and the flag H'020882; the target H'FFFD50/52 the
# take moves. The speed curve is the prologue's data, the same in both.
def _stp(nm, design, pos=0, lo=5, hi=10, last=0x0000, flag=0, steps=20000000):
    bs = tuple((0x028F48 + pos + i, v) for i, v in enumerate(design))
    bs += ((0xFFFD4B, lo), (0xFFFD4C, hi), (0x020882, flag), (0xFFFEE4, 0x77),
           (0x020424, 0xEE), (0x020425, 0xEE))
    _pcase(nm, "_stitch_plan", "H'2131DA", bytes_=bs, steps=steps,
           words=((0x020880, last), (0xFFFD50, 0x0100), (0xFFFD52, 0x0100)),
           longs=((0xFFFD64, pos),))


E = (0x80, 0x81)
# plain stitches: one to four ahead, the largest component picks the speed
_stp("one", (0x05, 0x03) + E)
_stp("four", (0x05, 0x03, 0x0A, 0x02, 0x03, 0x14, 0x01, 0x01, 0x30, 0x30) + E)
_stp("negative", (0xFB, 0xF0, 0x80, 0x7F) + E)            # H'80 stays -128
_stp("big", (0x7F, 0x7F, 0x60, 0x10) + E)                 # past the curve
# commands as the first pair: colour, end, 80 80, unknown
_stp("first-colour", (0x80, 0x03, 0x05, 0x03) + E)
_stp("first-end", E)
_stp("first-80", (0x80, 0x80, 0x05, 0x03) + E)
_stp("first-unknown", (0x80, 0x55, 0x05, 0x03) + E)
# commands after a stitch: the state byte is not set, the speed pinned
_stp("second-colour", (0x05, 0x03, 0x80, 0x03, 0x05, 0x03) + E)
_stp("second-end", (0x05, 0x03) + E)
# a jump run: short, middling and long against the limits (5 -> 50, 10 -> 100)
_stp("jump-short", (0x80, 0x02, 0x05, 0x03, 0x02, 0x02) + E)
_stp("jump-middle", (0x80, 0x02, 0x30, 0x03, 0x20, 0x02) + E)      # 48+32 = 80
_stp("jump-middle-flag", (0x80, 0x02, 0x30, 0x03, 0x20, 0x02) + E, flag=1)
_stp("jump-long", (0x80, 0x02, 0x60, 0x03, 0x50, 0x02) + E)        # 96+80
_stp("jump-long-late", (0x05, 0x03, 0x80, 0x02, 0x60, 0x03, 0x50, 0x02) + E)
# two jumps then a stitch: the run sum decides; three jumps: always long
_stp("two-jumps-short", (0x80, 0x02, 0x05, 0x03, 0x80, 0x04, 0x05, 0x03,
                         0x02, 0x02) + E)
_stp("two-jumps-middle", (0x80, 0x02, 0x20, 0x03, 0x80, 0x04, 0x20, 0x03,
                          0x20, 0x02) + E)
_stp("two-jumps-long", (0x80, 0x02, 0x40, 0x03, 0x80, 0x04, 0x40, 0x03,
                        0x20, 0x02) + E)
_stp("three-jumps", (0x80, 0x02, 0x05, 0x03, 0x80, 0x04, 0x05, 0x03, 0x80, 0x06,
                     0x05, 0x03, 0x02, 0x02) + E)
# a jump run met by another command: backed out, floored at the low limit
_stp("jump-then-colour", (0x80, 0x02, 0x05, 0x03, 0x80, 0x03, 0x05, 0x03) + E)
_stp("jump-then-end", (0x80, 0x02, 0x05, 0x03) + E)
# a second jump command at a later pair ends the look-ahead
_stp("jump-after-jump", (0x80, 0x02, 0x05, 0x03, 0x02, 0x02, 0x80, 0x04, 0x05,
                         0x03, 0x02, 0x02) + E)
# the slew against the last speed, and the clamp
_stp("slew", (0x05, 0x03) + E, last=0x0050)
_stp("slew-clamp", (0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F) + E,
     last=0x0064)
# the take: a colour code and the pair after it; an end; 80 80
_stp("take-colour", (0x80, 0x03, 0x05, 0x03, 0x02, 0x02) + E)
_stp("take-80", (0x80, 0x80, 0x05, 0x03, 0x02, 0x02) + E)
# the take of a jump run: following jumps and one stitch, stopped by a
# command; and not merged when the look-ahead asked for state 5
_stp("take-jump-run", (0x80, 0x02, 0x05, 0x03, 0x80, 0x04, 0x05, 0x03,
                       0x02, 0x02, 0x01, 0x01) + E)
_stp("take-jump-stopped", (0x80, 0x02, 0x05, 0x03, 0x80, 0x04, 0x05, 0x03,
                           0x80, 0x03, 0x02, 0x02) + E)
_stp("take-jump-state5", (0x80, 0x02, 0x30, 0x03, 0x20, 0x02, 0x01, 0x01) + E)
_stp("offset", (0x11, 0x11, 0x05, 0x03, 0x0A, 0x02) + E, pos=2)
# the curve's edge (H'46 = 70 is the last table entry; 71 is the line) and
# a plain first pair with the flag up, which the look-ahead clears
_stp("curve-edge", (0x45, 0x03, 0x46, 0x03, 0x47, 0x01) + E)
_stp("plain-flag", (0x05, 0x03) + E, flag=1)
# THE END MARKER PINS THE SPEED: a look-ahead that reaches H'80 H'81 with a
# pair already seen sets H'1FF, so a case that wants the curve, the slew or
# a jump run's effect on the maximum has to run the four pairs out on plain
# stitches first. The cases above that end straight in the marker check the
# state byte and the flags; these check the speed.
P3 = (0x01, 0x01, 0x01, 0x01, 0x01, 0x01)
_stp("negative-plain", (0xFB, 0xF0, 0x03, 0x80) + P3[:4] + E)   # 16; H'80 stays -128
_stp("negative-x-plain", (0xF0, 0x03, 0x03, 0x80) + P3[:4] + E) # the x byte the larger
_stp("big-plain", (0x7F, 0x7F, 0x60, 0x10) + P3[:4] + E)
_stp("curve-45", (0x45, 0x03) + P3 + E)
_stp("curve-46", (0x46, 0x03) + P3 + E)
_stp("curve-47", (0x47, 0x01) + P3 + E)
_stp("slew-plain", (0x05, 0x03, 0x05, 0x03, 0x05, 0x03, 0x05, 0x03) + E, last=0x0050)
_stp("jump-short-plain", (0x80, 0x02, 0x05, 0x03, 0x02, 0x02) + P3 + E)
_stp("jump-middle-plain", (0x80, 0x02, 0x30, 0x03, 0x20, 0x02) + P3 + E)
_stp("jump-long-plain", (0x80, 0x02, 0x60, 0x03, 0x50, 0x02) + P3 + E)
_stp("jump-after-jump-plain", (0x80, 0x02, 0x05, 0x03, 0x02, 0x02, 0x80, 0x04, 0x30,
                               0x03, 0x20, 0x02, 0x01, 0x01, 0x01, 0x01) + E)
_stp("two-jumps-short-plain", (0x80, 0x02, 0x05, 0x03, 0x80, 0x04, 0x05, 0x03,
                               0x02, 0x02) + P3 + E)



# ---- block_table_order (H'20D2D6) ----------------------------------------
# The two block tables, their counts, the design count H'0206A3 and the
# rank tables. R6L is the slot count that picks the pass.
def _bto(nm, slots, table, first=0, count=None, order_poison=True):
    base = 0x0206F4 if slots == 0x18 else 0x020724
    cnt = 0x0206A0 if slots == 0x18 else 0x0206AC
    rank = 0x0206B8 if slots == 0x18 else 0x0206D0
    ws = tuple((base + 2 * i, v) for i, v in enumerate(table))
    n = len([v for v in table if 0 < v < 0x8000]) if count is None else count
    bs = ((cnt, first), (0x0206A3, n), (0x0206A4, 0x00))
    if order_poison:
        bs += tuple((rank + i, 0xEE) for i in range(slots))
    # the OTHER pass's count and rank table too, so a count that picks the
    # wrong pass -- or no pass, for H'19 -- has something to show against
    bs += ((0x0206AC if slots == 0x18 else 0x0206A0, 0x00),)
    bs += tuple(((0x0206D0 if slots == 0x18 else 0x0206B8) + i, 0xEE)
                for i in range(0x20 if slots == 0x18 else 0x18))
    # the other table and count, so a pass that touched them would show
    other = 0x020724 if slots == 0x18 else 0x0206F4
    ws += tuple((other + 2 * i, 0x1111) for i in range(0x18 if slots == 0x20 else 0x20))
    c = {"name": "block_table_order/" + nm,
         "seed": _plain_seed(bytes_=bs, words=ws),
         "original": {"addr": "H'20D2D6", "regs": {"er6": "H'%08X" % slots}},
         "rebuilt": {"symbol": "_block_table_order",
                     "regs": {"er0": "H'%08X" % slots}},
         "steps": 20000000}
    cases.append(c)


T18 = [0] * 0x18
T18[0:6] = [0x0300, 0x0100, 0x0200, 0x8000, 0x0050, 0x0400]
_bto("first-plain", 0x18, T18)
T18d = list(T18); T18d[2] = 0x0100                       # a repeat of slot 1
_bto("first-duplicate", 0x18, T18d)
_bto("first-from-2", 0x18, T18, first=2)
_bto("first-fewer", 0x18, T18, count=2)
_bto("first-more", 0x18, T18, count=7)                   # asks for more than exist
T18m = list(T18); T18m[3] = 0x8000; T18m[4] = 0x0050; T18m[5] = 0x0400
_bto("first-marker", 0x18, T18m)
T18e = list(T18); T18e[1] = 0x9000; T18e[2] = 0x0000     # a high and a zero
_bto("first-skips", 0x18, T18e)
_bto("neither", 0x19, T18)                               # not a pass: nothing
T20 = [0] * 0x20
T20[0:6] = [0x0300, 0x0100, 0x0200, 0x8000, 0x0050, 0x0400]
_bto("second-plain", 0x20, T20)
T20d = list(T20); T20d[5] = 0x0300                       # repeat: written to the FIRST table
_bto("second-duplicate", 0x20, T20d)
T20h = list(T20); T20h[0x1A] = 0x0200; T20h[0x1C] = 0x0200   # repeat past H'18: lands in itself
_bto("second-duplicate-high", 0x20, T20h)
_bto("second-from-3", 0x20, T20, first=3)
# the running value stepping over two repeats; a high word right before a
# design (only H'8000 exactly is the marker); the first slot honoured in the
# maximum and in the repeat pass
T18t = list(T18); T18t[2] = 0x0100; T18t[4] = 0x0100
_bto("first-two-duplicates", 0x18, T18t)
T18h = list(T18); T18h[3] = 0x9000
_bto("first-high-marker", 0x18, T18h)
T18f = list(T18); T18f[5] = 0x0200                       # repeats slot 2, from 2
_bto("first-from-2-duplicate", 0x18, T18f, first=2)
T18g = list(T18); T18g[5] = 0x0100                       # repeats slot 1, before the first
_bto("first-from-2-earlier-repeat", 0x18, T18g, first=2)



# ---- design_extent (H'21B72A) -------------------------------------------
# Item 2's scale bytes and design index, the sewing buffer, and everything
# the routine writes poisoned. The mirror byte is stacked, the rotation is
# in R6L; H'24 is zero degrees, each step five degrees.
def _dex(nm, design, rot=0x24, mirror=0x00, sx=1, sy=1, item=2, idx=5,
         steps=20000000):
    bs = tuple((0x028F48 + i, v) for i, v in enumerate(design))
    bs += ((0x020422, item), (0x02001C + 16 * item, sx),
           (0x02001D + 16 * item, sy), (0x0201DC + 18 * item, idx),
           (0xFFFDE4, 0xEE), (0xFFFDE5, 0xEE))
    ws = ((0x028ECE + 2 * idx, 0xEEEE), (0x028F06 + 2 * idx, 0xEEEE),
          (0xFFFE76, 0xEEEE), (0xFFFE78, 0xEEEE))
    ls = tuple((a, 0xEEEEEEEE) for a in (0xFFFE82, 0xFFFE86, 0xFFFE8A, 0xFFFE8E,
                                         0xFFFE68, 0xFFFE70, 0xFFFE36, 0xFFFE3A))
    c = {"name": "design_extent/" + nm,
         "seed": _plain_seed(bytes_=bs, words=ws, longs=ls),
         "original": {"addr": "H'21B72A", "regs": {"er6": "H'%08X" % rot},
                      "stack": {"H'0004": "2:H'%04X" % mirror}},
         "rebuilt": {"symbol": "_design_extent",
                     "regs": {"er0": "H'%08X" % mirror, "er1": "H'%08X" % rot}},
         "steps": steps}
    cases.append(c)


END = (0x80, 0x81)
SQUARE = (10, 0, 0, 10, 0xF6, 0, 0, 0xF6)                  # a 10 x 10 loop
LSHAPE = (30, 5, 0x9C, 0x14, 0x14, 0xCE)                    # 30,5 / -100,20 / 20,-50
_dex("empty", END)
_dex("square", SQUARE + END)
_dex("lshape", LSHAPE + END)
for nm, rot in (("rot-45", 0x2D), ("rot-90", 0x36), ("rot-neg-90", 0x12),
                ("rot-neg-180", 0x00), ("rot-180", 0x48), ("rot-odd", 0x07),
                ("rot-135", 0x3F), ("rot-max", 0xFF)):
    _dex(nm, LSHAPE + END, rot=rot)
_dex("mirror", LSHAPE + END, mirror=0x01)
_dex("mirror-rot", LSHAPE + END, mirror=0x01, rot=0x2D)
_dex("mirror-2-is-none", LSHAPE + END, mirror=0x02)
_dex("mirror-high-byte", LSHAPE + END, mirror=0x0100)       # only the low byte
_dex("scale-3-2", LSHAPE + END, sx=3, sy=2)
_dex("scale-big", LSHAPE + END, sx=200, sy=255)
_dex("scale-rot", LSHAPE + END, sx=3, sy=2, rot=0x2D)
_dex("negative", (0x9C, 0xCE, 0x9C, 0xCE) + END)
_dex("extremes", (0x80, 0x03, 0x7F, 0x80, 0x7F, 0x80) + END)   # 127 / -128 twice
# commands: a code of 1..H'0F other than 8 and H'0B takes the pair after it
_dex("colour-code", (0x80, 0x03, 30, 5) + LSHAPE + END)
_dex("jump-code", (0x80, 0x02, 30, 5) + LSHAPE + END)
_dex("code-0F", (0x80, 0x0F, 30, 5) + LSHAPE + END)
_dex("code-08", (0x80, 0x08, 30, 5) + LSHAPE + END)          # nothing: 30,5 is its own pair
_dex("code-0B", (0x80, 0x0B, 30, 5) + LSHAPE + END)
_dex("code-10", (0x80, 0x10, 30, 5) + LSHAPE + END)
_dex("code-00", (0x80, 0x00, 30, 5) + LSHAPE + END)
_dex("code-80-80", (0x80, 0x80, 30, 5) + LSHAPE + END)      # the dead arm
_dex("code-then-command", (0x80, 0x03, 0x80, 0x81, 30, 5) + END)  # takes 80 81 as a stitch
# A code that does nothing is told from one that takes the pair after it
# only when that pair is itself a command: taken, H'80 H'81 is a stitch of
# -128 and the walk goes on; left, it ends the walk. With a plain pair after
# the code the two read the same, since either way it is measured once.
for nm, code in (("code-08-then-end", 0x08), ("code-0B-then-end", 0x0B),
                 ("code-10-then-end", 0x10), ("code-00-then-end", 0x00)):
    _dex(nm, (0x80, code, 0x80, 0x81, 30, 5) + END)
_dex("item-0", LSHAPE + END, item=0, idx=0)
_dex("item-7", LSHAPE + END, item=7, idx=0x1F)
_dex("no-terminator", LSHAPE, steps=200000000)               # the whole buffer


spec = {
    "_comment": [
        "The four routines screen_frame_update calls directly, and the",
        "step cursor, the hub, the smoother and the small geometry the",
        "whole screen block leans on. Generated by gen_frame_cases.py;",
        "edit that, not this.",
        "",
        "H'227294, H'22F8E0, H'22F258, H'21CD9A and H'21D58C are still",
        "the original's and are reached natively, so both sides run the",
        "same bytes for them.",
        "",
        "The stitch_place plans carry real geometry on purpose: the first",
        "set had every point at the same coordinates, which passed and",
        "measured nothing.",
    ],
    "originalImage": "EmbroideryModule/MemoryDump-EmbroideryModule-"
                     "SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin",
    "rebuiltImage": "/tmp/emb_merged.bin",
    "symbols": "EmbroideryModule/application/app.sym",
    "cases": cases,
}
open('frame_routines.json', 'w').write(json.dumps(spec, indent=2) + "\n")
print(len(cases), "cases")
