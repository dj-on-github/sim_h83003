#!/usr/bin/env python3
"""Does every routine of the original that writes a register save it first
and restore it before returning?

    python3 check_callee_save.py <disasm.txt> [REG] [--baseline FILE [--update]]

With --baseline, the unpaired routines (and any interrupt handler that
fails) are compared with the register's line in FILE -- one line per
register, the routine start addresses that are known and explained -- and
the exit status is 1 if a routine appears that the line does not have.
--update rewrites that line instead. The build runs it this way for
ER0-ER5 (make check-callee-save); R6 is the result register and is not
checked, since writing it unsaved is how a value comes back.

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

args = [a for a in sys.argv[1:] if not a.startswith('--')]
path = args[0] if args else '/tmp/orig_disasm.txt'
REG = (args[1] if len(args) > 1 else 'ER1').upper()
baseline = sys.argv[sys.argv.index('--baseline') + 1] if '--baseline' in sys.argv else None
update = '--update' in sys.argv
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
bad_isrs = []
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
    if bad:
        bad_isrs.append(rows[k + 1][0])

if baseline:
    found = sorted({st for st, _, _ in unpaired} | set(bad_isrs))
    lines = {}
    try:
        for l in open(baseline):
            if l.strip() and not l.startswith('#'):
                r, *rest = l.split()
                lines[r.upper()] = rest
    except FileNotFoundError:
        pass
    if update:
        lines[REG] = ["%06X" % a for a in found]
        with open(baseline, 'w') as fh:
            fh.write("# check_callee_save.py: the routines known to write each register without\n"
                     "# saving it, by start address -- the boot's memory init, main, the float\n"
                     "# and double runtimes' shared-exit fragments, and jump tables the\n"
                     "# disassembler decodes as code. Each is explained in the README under\n"
                     "# 'The end offset in ER1'. A new one fails the build.\n")
            for r in sorted(lines):
                fh.write("%s %s\n" % (r, " ".join(lines[r])))
        print("baseline %s: %s written with %d routines" % (baseline, REG, len(found)))
    else:
        known = {int(x, 16) for x in lines.get(REG, [])}
        new = [a for a in found if a not in known]
        gone = sorted(known - set(found))
        if gone:
            print("%s: %d baseline routine(s) no longer unpaired: %s" % (REG, len(gone), ", ".join("H'%06X" % a for a in gone)))
        if new:
            print("%s: %d routine(s) write it unsaved and are not in the baseline: %s"
                  % (REG, len(new), ", ".join("H'%06X" % a for a in new)))
            sys.exit(1)
        print("%s: every unpaired routine is in the baseline (%d)" % (REG, len(found)))
