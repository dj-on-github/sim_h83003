#!/usr/bin/env python3
"""One function, both builds, side by side.

Working through the differing functions means the same three things every
time: what the V3 disassembly does, what the V2 one does instead, and what
the C already says. This puts all three on the screen so the work is reading
rather than fetching.

Usage:  python3 show.py <name> [--v3-only] [--v2-only] [--width N]
        python3 show.py --list
"""
# NOTE: this is the applicationv1 tree. The tool names its two sides
# "V3" and "V2" because it was written for that pair; here the "V3"
# (reference) side is the V2 build and the "V2" (target) side is V1.

import json
import os
import re
import subprocess
import sys
from bisect import bisect_right

ROOT = 'bernina_artista180'
V3_IMAGE = f'{ROOT}/MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin'
V2_IMAGE = f'{ROOT}/artista180_v1_flat.bin'
ANALYSIS = f'{ROOT}/applicationv1/analysis'

def _cache_dir():
    """Where the cached disassemblies live.

    The path below was one session's scratchpad, written in by hand, and it
    will not exist in the next one -- the directory carries a session id.
    APPV1_CACHE or the first scratchpad that is actually there wins, and
    failing both it falls back to the system temp directory. Nothing here is
    precious: every file in it is regenerated from the images on demand.
    """
    import glob as _glob
    import tempfile as _tempfile
    named = os.environ.get('APPV1_CACHE')
    if named:
        return named
    for cand in sorted(_glob.glob(
            '/private/tmp/claude-*/-Users-*-sim-h83003/*/scratchpad'),
            reverse=True):
        if os.path.isdir(cand):
            return cand
    out = os.path.join(_tempfile.gettempdir(), 'appv1-asm-cache')
    os.makedirs(out, exist_ok=True)
    return out

SCRATCH = _cache_dir()
CASES = f'{ROOT}/applicationv2/routines.json'

# Where each build's code stops being code.
V3_END, V2_END = 0x24E6AF, 0x23C97C


def routine_starts():
    spec = json.load(open(CASES))
    out = {}
    for c in spec['cases']:
        sym = c['rebuilt'].get('symbol')
        addr = c['original'].get('addr')
        if sym and addr:
            out.setdefault(sym, int(addr, 16))
    return out


def disasm(image, start, end):
    r = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', image, '--start', f'{start:06X}',
         '--end', f'{end:06X}', '--no-bytes', '--no-labels'],
        capture_output=True, text=True)
    return [l for l in r.stdout.splitlines() if l.startswith("  H'")]


def extent(lines, hard_end):
    """From the entry to the RTS that ends it.

    A routine here ends at an RTS or RTE that is not inside it, and the ones
    inside are always reached by a branch that comes back. Taking the *last*
    RTS before the next routine's entry would overrun; taking the first is
    wrong for anything with an early return. So this takes the first RTS
    after which the next instruction is not branched to from within what has
    been read so far -- which in practice is the first RTS followed by a PUSH
    or by the next routine's frame.
    """
    for i, l in enumerate(lines):
        text = l.split('  ', 3)[-1] if '  ' in l else l
        if re.search(r'\b(RTS|RTE)\b', text):
            nxt = lines[i + 1] if i + 1 < len(lines) else ''
            if re.search(r'\b(PUSH|MOV\.L\s+#H\'[0-9A-F]+,ER7|SUB\.L)\b', nxt):
                return lines[:i + 1]
    return lines


def stretches_for(v3_start, next_start):
    """The unaligned stretches that fall inside this routine.

    functions.txt attributes a stretch to the routine that precedes it, which
    is right often enough to be the list to work from and wrong often enough
    that the routine itself can turn out to match perfectly. Printing where
    the stretch actually starts settles which it is straight away.
    """
    import re as _re
    INSTR = _re.compile(r"^\s+H'([0-9A-F]{6})\s\s")
    def addrs(path):
        return [int(m.group(1), 16)
                for m in (INSTR.match(l) for l in open(path)) if m]
    try:
        a = addrs(f'{SCRATCH}/v3.asm')
        b = addrs(f'{SCRATCH}/v2.asm')
        gaps = json.load(open(f'{ANALYSIS}/gaps.json'))
    except FileNotFoundError:
        return []
    out = []
    for a0, a1, b0, b1 in gaps:
        at = a[a0] if a0 < len(a) else None
        if at is None or not (v3_start <= at < next_start):
            continue
        out.append((at, a[a1 - 1] if a1 > a0 else at,
                    b[b0] if b0 < len(b) else 0,
                    b[b1 - 1] if b1 > b0 else 0, a1 - a0, b1 - b0))
    return out


def main():
    starts = routine_starts()
    if '--list' in sys.argv:
        for n in sorted(starts):
            print(n)
        return

    name = sys.argv[1]
    if not name.startswith('_'):
        name = '_' + name
    if name not in starts:
        print(f'no routine called {name}')
        return
    v3 = starts[name]
    code = {int(k, 16): int(v, 16)
            for k, v in json.load(open(f'{ANALYSIS}/map.json'))['code'].items()}
    v2 = code.get(v3)

    others = sorted(starts.values())
    i = bisect_right(others, v3)
    v3_stop = min(others[i] if i < len(others) else V3_END, v3 + 0x1000)

    print(f"{name}   V3 H'{v3:06X}   V2 "
          f"{'H\'%06X' % v2 if v2 else '(entry did not align)'}")
    print('=' * 100)
    a = extent(disasm(V3_IMAGE, v3, v3_stop), V3_END)
    b = extent(disasm(V2_IMAGE, v2, min(v2 + (v3_stop - v3) + 0x400, V2_END)),
               V2_END) if v2 else []
    print(f'V3: {len(a)} instructions      V2: {len(b)} instructions')
    st = stretches_for(v3, v3_stop)
    if st:
        print('stretches that did not line up, attributed here:')
        for a0, a1, b0, b1, na, nb in st:
            inside = 'in the routine' if a0 <= (
                int(a[-1].split()[0][2:], 16) if a else 0) else 'after it'
            print(f"  V3 H'{a0:06X}-H'{a1:06X} ({na})   "
                  f"V2 H'{b0:06X}-H'{b1:06X} ({nb})   {inside}")
    else:
        print('no unaligned stretch starts inside this routine')
    print('-' * 100)
    for k in range(max(len(a), len(b))):
        l = a[k].strip() if k < len(a) else ''
        r = b[k].strip() if k < len(b) else ''
        print(f'{l:<48} | {r}')


if __name__ == '__main__':
    main()
