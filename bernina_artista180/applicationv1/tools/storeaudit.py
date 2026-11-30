#!/usr/bin/env python3
"""Which absolute addresses a routine STORES to, V1's code against the C's.

The comparison harness answers this for the paths its cases reach. This
answers it for the paths they do not, which is most of them: it reads V1's
code and the C's text and asks whether the two write to the same set of
absolute addresses. A store the C makes that V1 does not is the port
carrying V2's RAM or an extra line; a store V1 makes that the C does not is
a line the port dropped. Reads are left out on purpose -- a spurious read
is harmless, and there are ten times as many of them.

It found module_turn_screen reading H'114D6E to choose between two codes
where V1 writes H'01 flat, and config_block_check writing H'57B0F3 where
V1's arm goes straight on. Both were in live routines and neither had a
case that reached the line.

  python3 tools/storeaudit.py [--class c|v1|both] [--max N] [--walk N]

  --class c     only stores the C makes and V1 does not (the default)
  --class v1    only stores V1 makes and the C does not
  --class both  both lists
  --max N       report routines with at most N differences (default 4)
  --walk N      skip routines whose flow walk is over N instructions
                (default 260; a longer walk has probably run past the end)

WHAT IT CANNOT SEE, and every one of these shows up as a false report:

  * a store through a register V1 built up -- "MOV.L #H'000E0000,ER5;
    MOV.B #H'14,R6L; ADD.L ER5,ER6; MOV.L @ER6,ER2" is a store to H'0E0014
    that reads as no store at all. The MOV.L #addr / BSET @ERn idiom IS
    followed, because the port uses it everywhere.
  * a store the C factored into a helper, or V1 wrote out inline. Half of
    what comes out is this: the C's selection_group_start holds the store to
    H'115CBA that V1 makes inside panel_selection_check.
  * an address the C names through a macro the reader did not find. It reads
    #define NAME REG8/16/32(0x...UL) out of app.h, app_keys.h, the bootrom
    header and every app_*.c; a macro defined as a bare address, as
    PICK4_STATE is, is missed.
  * a routine whose claimed address is another routine's, or whose walk ran
    into a jump table and came out somewhere else.

So read every line it prints before believing it. The two real findings came
out of a list of a hundred, and the other ninety-eight were the four kinds
above.

Where it stands: THREE reports. Two are the factoring case -- picture_choice
and module_park, whose stores V1 makes in their callers -- and the third is
the register case, stitch_variants_build's H'0E0014, which is the example
the first bullet above uses. V1 builds it with ADD.L #H'000E0000,ER6 then
ADD.L #H'00000014,ER6 at H'2043C2, so no listing anywhere names it; the
site in app_queue.c says so beside the store, so the report reads without
this header.
"""
import collections
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOP = os.path.dirname(os.path.dirname(ROOT))
IMAGE = os.path.join(os.path.dirname(ROOT), 'artista180_v1_flat.bin')
CODE_FROM, CODE_TO = 0x200000, 0x23C940

# ---- V1's code, disassembled once -------------------------------------
LINE = re.compile(r"^\s+H'([0-9A-F]{6})\s+(\S+)(?:\s+(.*))?$")
CACHE = '/tmp/storeaudit_v1.asm'


def listing():
    if not os.path.exists(CACHE):
        subprocess.run(
            ['dart', 'run', 'tool/disasm.dart', IMAGE,
             '--start', hex(CODE_FROM), '--end', hex(CODE_TO),
             '--no-bytes', '--no-labels', '--out', CACHE],
            cwd=TOP, check=True, capture_output=True)
    insns = {}
    for l in open(CACHE):
        m = LINE.match(l.rstrip())
        if m:
            insns[int(m.group(1), 16)] = (m.group(2), (m.group(3) or '').strip())
    return insns


INSNS = listing()
ORDER = sorted(INSNS)
NEXT = {a: (ORDER[i + 1] if i + 1 < len(ORDER) else None)
        for i, a in enumerate(ORDER)}
IMG = open(IMAGE, 'rb').read()

TGT = re.compile(r"H'([0-9A-F]{4,6})")
TABLE = re.compile(r"@\(H'([0-9A-F]{6}):24,ER\d\)")
COND = ('BEQ', 'BNE', 'BCS', 'BCC', 'BHI', 'BLS', 'BGT', 'BLE', 'BGE', 'BLT',
        'BMI', 'BPL', 'BVS', 'BVC', 'BHS', 'BLO')


def table_entries(addr, most=200):
    out = []
    a = addr
    while len(out) < most:
        v = struct.unpack('>I', IMG[a:a + 4])[0]
        if not (CODE_FROM <= v < CODE_TO):
            break
        out.append(v)
        a += 4
    return out


def walk(entry, limit=4000):
    """The instructions a routine can reach, following branches and the
    jump tables the dispatchers use, stopping at RTS."""
    seen, stack, last_table = set(), [entry], None
    while stack:
        a = stack.pop()
        while a is not None and a not in seen and a in INSNS and len(seen) < limit:
            seen.add(a)
            mn, op = INSNS[a]
            m = TABLE.search(op)
            if m:
                last_table = int(m.group(1), 16)
            if mn in ('RTS', 'RTE', 'SLEEP'):
                break
            if mn in ('JSR', 'BSR'):
                a = NEXT[a]
                continue
            if mn in ('JMP', 'BRA'):
                if '@ER' in op:
                    if last_table is not None:
                        for t in table_entries(last_table):
                            if t not in seen:
                                stack.append(t)
                    break
                t = TGT.search(op)
                if t is None:
                    break
                a = int(t.group(1), 16)
                continue
            if mn in COND:
                t = TGT.search(op)
                if t is not None and int(t.group(1), 16) not in seen:
                    stack.append(int(t.group(1), 16))
            a = NEXT[a]
    return seen


IMM = re.compile(r"#H'([0-9A-F]{6,8}),ER(\d)")
IND = re.compile(r"@ER(\d)")
ABSP = re.compile(r"@H'([0-9A-F]{4,6})(?::\d+)?")


def page(v):
    return v | 0xFF0000 if v < 0x10000 else v


def v1_stores(entry):
    seen = walk(entry)
    out, held = set(), {}
    for a in sorted(seen):
        mn, op = INSNS[a]
        m = IMM.search(op)
        if mn.startswith('MOV') and m:
            held[m.group(2)] = int(m.group(1), 16) & 0xFFFFFF
            continue
        if mn.split('.')[0] in ('BSET', 'BCLR', 'BNOT', 'BST'):
            mi = IND.search(op)
            if mi and mi.group(1) in held:
                out.add(page(held[mi.group(1)]))
                continue
    for a in seen:
        mn, op = INSNS[a]
        m = ABSP.search(op)
        if not m:
            continue
        v = page(int(m.group(1), 16))
        if mn.startswith('MOV'):
            if re.search(r",\s*@H'", op):
                out.add(v)
        elif mn.split('.')[0] in ('BSET', 'BCLR', 'BNOT', 'BST'):
            out.add(v)
    return out


# ---- the C -------------------------------------------------------------
DEF = re.compile(r'^(?:static\s+)?(?:const\s+)?'
                 r'(?:void|u8|u16|u32|s8|s16|s32|int|long|short|float|char)'
                 r'\s*\**\s*(\w+)\s*\(')
ADDR = re.compile(r"^(?:/\*+|\*)\s*H'([0-9A-F]{6})\b")
ADDR_ALL = re.compile(r"H'([0-9A-F]{6})\b")


def functions():
    out = []
    for f in sorted(os.listdir(ROOT)):
        if not (f.startswith('app_') and f.endswith('.c')):
            continue
        lines = open(os.path.join(ROOT, f)).read().split('\n')
        i = 0
        while i < len(lines):
            l = lines[i]
            m = DEF.match(l)
            if m and (l.rstrip().endswith(')') or l.rstrip().endswith('{')):
                hdr, j = [l], i
                while j + 1 < len(lines) and not hdr[-1].rstrip().endswith('{') \
                        and not hdr[-1].rstrip().endswith(';'):
                    j += 1
                    hdr.append(lines[j])
                if hdr[-1].rstrip().endswith('{'):
                    k, body = j + 1, []
                    while k < len(lines) and not lines[k].startswith('}'):
                        body.append(lines[k])
                        k += 1
                    p, blk, near = i - 1, [], None
                    while p >= 0 and (lines[p].strip() == '' or
                                      lines[p].lstrip().startswith('*') or
                                      lines[p].lstrip().startswith('/*') or
                                      lines[p].strip().endswith('*/')):
                        blk.append(lines[p])
                        if lines[p].lstrip().startswith('/*') and near is None:
                            near = list(reversed(blk))
                        p -= 1
                    blk.reverse()
                    txt = '\n'.join(blk)
                    first = ''
                    for b in (near if near else blk):
                        if b.strip() not in ('', '/*', '*'):
                            first = b.strip()
                            break
                    am = ADDR.match(first)
                    if any(s in txt for s in ('NO V1 ADDRESS', 'UNREACHABLE',
                                              'NOT PLACED', 'DELETED')):
                        am = None
                    out.append(dict(name=m.group(1), file=f, line=i + 1,
                                    addr=am.group(1) if am else None,
                                    static=l.lstrip().startswith('static'),
                                    many=len(set(ADDR_ALL.findall(first))) > 1,
                                    body='\n'.join(body)))
                    i = k
            i += 1
    return out


MACRO = re.compile(r"^#define\s+(\w+)\s+REG(?:8|16|32)\(\s*0x([0-9A-Fa-f]+)UL\s*\)")
# The other form: a macro that is a BARE address, written REG16(PICK4_STATE)
# at the use site. Those read as no store at all, because the name is inside
# the REG16 parentheses rather than on the left of the assignment, and the
# three pickers were reported as dropping six stores for that reason alone.
BARE = re.compile(r"^#define\s+(\w+)\s+0x([0-9A-Fa-f]+)UL\s*(?:/\*.*)?$")
MACROS = {}
BARES = {}
for h in (['app.h', 'app_keys.h', '../bootrom/h8_3003.h'] +
          [x for x in os.listdir(ROOT) if x.startswith('app_') and x.endswith('.c')]):
    try:
        for l in open(os.path.join(ROOT, h)):
            m = MACRO.match(l)
            if m:
                MACROS[m.group(1)] = page(int(m.group(2), 16))
            m = BARE.match(l.rstrip())
            if m:
                BARES[m.group(1)] = page(int(m.group(2), 16))
    except OSError:
        pass

CSTORE = re.compile(r"REG(?:8|16|32)\(\s*0x([0-9A-Fa-f]+)UL\s*\)"
                    r"\s*(?:=[^=]|\|=|&=|\^=|\+\+|--)")


MSTORE = re.compile(r"\b(\w+)\s*(?:=[^=]|\|=|&=|\^=|\+\+|--)")
BSTORE = re.compile(r"REG(?:8|16|32)\(\s*(\w+)\s*\)"
                    r"\s*(?:=[^=]|\|=|&=|\^=|\+\+|--)")


def c_stores(body):
    """The addresses the body assigns to: REG8/16/32 of a literal, and the
    macros that name one. A macro only counts when it is on the left of an
    assignment -- counting every mention made every read of HITBOX_TABLE
    read as a store to H'11A672."""
    out = set()
    for m in CSTORE.finditer(body):
        out.add(page(int(m.group(1), 16)))
    for m in MSTORE.finditer(body):
        if m.group(1) in MACROS:
            out.add(MACROS[m.group(1)])
    for m in BSTORE.finditer(body):
        if m.group(1) in BARES:
            out.add(BARES[m.group(1)])
    return out


def main(argv):
    which, most, walk_limit = 'c', 4, 260
    for i, a in enumerate(argv):
        if a == '--class':
            which = argv[i + 1]
        elif a == '--max':
            most = int(argv[i + 1])
        elif a == '--walk':
            walk_limit = int(argv[i + 1])
    calls = set()
    for a, (mn, op) in INSNS.items():
        if mn in ('JSR', 'BSR'):
            m = TGT.search(op)
            if m:
                calls.add(int(m.group(1), 16))
    rows = []
    for f in functions():
        if not f['addr']:
            continue
        a = int(f['addr'], 16)
        if not (CODE_FROM <= a < CODE_TO) or a not in calls:
            continue
        if len(walk(a)) > walk_limit:
            continue
        v1, c = v1_stores(a), c_stores(f['body'])
        only_c, only_v1 = sorted(c - v1), sorted(v1 - c)
        if which in ('c', 'both') and only_c and len(only_c) <= most:
            rows.append(('the C stores to', f, only_c))
        if which in ('v1', 'both') and only_v1 and len(only_v1) <= most:
            rows.append(('V1 stores to', f, only_v1))
    # A static helper is almost always a false report, and for one reason:
    # its header comment names the address (or two) it was factored OUT of,
    # so the walk compares V1's whole caller against the piece of it the
    # helper holds. Every store the caller makes outside the helper then
    # reads as dropped. They are listed last and marked, not hidden, because
    # a real difference can still be in one.
    def helper(f):
        return f['static'] or f['many']

    real = [r for r in rows if not helper(r[1])]
    held = [r for r in rows if helper(r[1])]
    print('%d routines with a difference in what they store'
          ' -- %d of them static helpers or addresses claimed twice'
          % (len(rows), len(held)))
    print('(read every one: the header lists the four kinds of false report)\n')
    for group, label in ((real, None),
                         (held, 'factored out of their caller -- read last')):
        if label and group:
            print('\n  -- %s\n' % label)
        for what, f, addrs in sorted(group, key=lambda r: len(r[2])):
            print("  %-28s %s:%-5d  %s %s"
                  % (f['name'], f['file'], f['line'], what,
                     ' '.join("H'%06X" % x for x in addrs)))


if __name__ == '__main__':
    main(sys.argv[1:])
