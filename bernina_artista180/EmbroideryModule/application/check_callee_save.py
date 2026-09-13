#!/usr/bin/env python3
"""Does every routine of the original that writes a register save it first
and restore it before returning?

    python3 check_callee_save.py <disasm.txt> [ER1]

<disasm.txt> is tool/disasm.dart's listing of the whole dump (the one this
was written against was made with --start 0 and kept at /tmp/orig_disasm.txt).
The register defaults to ER1, the one design_prepare reads as its end
offset (see app_measure.c and the README's "The end offset in ER1").

The application's code, H'2004B8-H'22FFFF, is split into routines at every
JSR/BSR target (plus main, H'20110A) in address order, each trimmed at its
last RTS/RTE. For every write to the register or a half of it (R1, E1,
R1L, R1H for ER1) the routine must PUSH a covering register earlier and
POP it later; a routine that never writes the register passes outright.
Writes within two lines of a .WORD/.LONG are jump-table bytes the
disassembler decoded as code, and are dropped. The interrupt handlers are
found by their RTEs and checked the same way.

What it cannot pair: code laid out with its epilogue before its entry, or
fragments sharing a prologue and exits (the double runtime at H'2009CC..
does both). Those are listed for reading, and tool/trace_case.dart -- which
prints the original's ER1 at every call -- settles them dynamically.
"""
import re, sys

path = sys.argv[1] if len(sys.argv) > 1 else '/tmp/orig_disasm.txt'
REG = (sys.argv[2] if len(sys.argv) > 2 else 'ER1').upper()
n = REG[-1]
HALVES = {'ER' + n: ['ER' + n, 'R' + n, 'E' + n, 'R' + n + 'L', 'R' + n + 'H']}
FAMILY = HALVES['ER' + n]
def covers(pushed, reg):
    return pushed == 'ER' + n or (pushed == 'R' + n and reg in ('R' + n, 'R' + n + 'L', 'R' + n + 'H')) \
        or (pushed == 'E' + n and reg == 'E' + n)

rows = []
for l in open(path):
    m = re.match(r"  H'([0-9A-F]{6})  (.*)$", l.rstrip('\n'))
    if m:
        rows.append((int(m.group(1), 16), m.group(2).strip()))
idx = {a: i for i, (a, _) in enumerate(rows)}
APP_LO, APP_HI = 0x2004B8, 0x230000

targets = {0x20110A}
for a, s in rows:
    m = re.match(r"(JSR|BSR) (?:@)?H'([0-9A-F]{6})(?::\d+)?$", s)
    if m and APP_LO <= int(m.group(2), 16) < APP_HI:
        targets.add(int(m.group(2), 16))
starts = sorted(t for t in targets if t in idx)

fam = "|".join(FAMILY)
WRITE = re.compile(r"^(MOV|ADD|ADDX|SUB|SUBX|AND|OR|XOR|MULXU|MULXS|DIVXU|DIVXS|EXTS|EXTU|INC|DEC|ADDS|SUBS"
                   r"|SHLL|SHLR|SHAL|SHAR|ROTL|ROTR|ROTXL|ROTXR|NOT|NEG|BSET|BCLR|BNOT)\b.*?[ ,](%s)$"
                   r"|(@-ER%s\b|@ER%s\+)" % (fam, n, n))
SAME = re.compile(r"MOV\.[BWL] (%s),\1$" % fam)
def wreg(s):
    m = WRITE.search(s)
    if not m or SAME.match(s):
        return None
    return m.group(2) or 'ER' + n
def is_data(a):
    j = idx[a]
    return any(rows[q][1].startswith('.') for q in range(max(0, j - 2), min(len(rows), j + 3)))

def check(body):
    writes = [(i, a, s, wreg(s)) for i, (a, s) in enumerate(body) if wreg(s) and not is_data(a)]
    bad = []
    for i, a, s, r in writes:
        before = any(re.match(r"PUSH\.[WL] (\w+)$", t) and covers(t.split()[1], r) for _, t in body[:i])
        after = any(re.match(r"POP\.[WL] (\w+)$", t) and covers(t.split()[1], r) for _, t in body[i:])
        if not (before and after):
            bad.append((a, s, before, after))
    return len(writes), bad

untouched = paired = 0
unpaired = []
for k, st in enumerate(starts):
    en = starts[k + 1] if k + 1 < len(starts) else APP_HI
    body = rows[idx[st]:idx.get(en, len(rows))]
    last = max([i for i, (a, s) in enumerate(body) if s in ('RTS', 'RTE')] or [len(body) - 1])
    body = body[:last + 1]
    nw, bad = check(body)
    if nw == 0:
        untouched += 1
    elif not bad:
        paired += 1
    else:
        unpaired.append((st, body[-1][0], bad))

print("%s over %d routines in H'%06X-H'%06X: %d never write it, %d save and restore around every write, %d unpaired"
      % (REG, len(starts), APP_LO, APP_HI, untouched, paired, len(unpaired)))
for st, en, bad in unpaired:
    print("  H'%06X-H'%06X" % (st, en))
    for a, s, b, af in bad[:6]:
        print("      H'%06X  %-36s push-before=%s pop-after=%s" % (a, s, b, af))

# the interrupt handlers: the routine ending at each RTE
print("interrupt handlers (by RTE):")
for j, (a, s) in enumerate(rows):
    if s != 'RTE' or not (APP_LO <= a < APP_HI):
        continue
    k = j - 1
    while k > 0 and rows[k][1] not in ('RTS', 'RTE'):
        k -= 1
    body = rows[k + 1:j + 1]
    nw, bad = check(body)
    pushes = ",".join(t.split()[1] for _, t in body if t.startswith('PUSH')) or "-"
    print("  H'%06X-H'%06X  pushes %s  writes %d%s" % (rows[k + 1][0], a, pushes, nw, "" if not bad else "  UNPAIRED"))
