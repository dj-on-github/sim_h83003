#!/usr/bin/env python3
"""Where the translation was applied to only one side of a store.

`translate.py` rewrote V2 addresses into V1 ones wherever the data map had
an entry. Two things go wrong when it has an entry for some addresses and
not others, and both leave a mark in the C that can be grepped for.

Addresses are normalised to their value first: `0x00FFFEEA` and
`0xFFFEEA` are the same address, and comparing the literal text misses
the pair. The first draft did exactly that and under-reported.

**A store whose two sides are the same address.** V2's

    MOV.B @H'11A4CB,R6L
    MOV.B R6L,@H'11A3AB

becomes `REG8(X) = REG8(X)` when the map sends both H'11A4CB and H'11A3AB
to the same V1 address. The store then does nothing, and whatever V1 really
wrote there is lost. Nineteen of these were in the tree when this was
written, and the one in sew_params_publish was hiding three destinations.

**Two consecutive stores from one source to different destinations.** The
translated store and the stale one, left side by side:

    REG8(0x0011A3BDUL) = REG8(0x00115DA1UL);   <- V2's destination
    REG8(0x00115C9CUL) = REG8(0x00115DA1UL);   <- V1's

Neither is a false positive worth filtering: a self-assignment through a
volatile pointer is never something anybody meant to write, and a doubled
store is at best redundant.

What this cannot do is say what the right address is. It says where to
look; the routine's own listing says what to write. Where V1 has
restructured -- sew_params_publish turns V2's one destination into three --
there is no rename that fixes it.

  python3 tools/halftrans.py [--self] [--double]

With neither flag, both.

Where the eleven it reports now stand: every one of them is inside a
routine already marked UNREACHABLE or NOT AN ENTRY --
sew_params_from_pattern, sew_params_capture and module_fault_report -- so
none can be settled against the original and none is costing a case. They
are the inventory of what has to be worked out when those three are
placed, which is why they are left where they are rather than guessed at.

"""
import collections
import glob
import os
import re
import sys

SRC = os.path.join(os.path.dirname(__file__), '..')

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

CACHE = _cache_dir()

SELF = re.compile(r'REG(8|16|32)\((0x[0-9A-Fa-f]+UL)\)\s*=\s*'
                  r'REG\1\((0x[0-9A-Fa-f]+UL)\)\s*;')
STORE = re.compile(r'REG8\((0x00[0-9A-F]{6})UL\) = REG8\((0x00[0-9A-F]{6})UL\);')
BRANCH = re.compile(r'\b(if|else|case|default)\b|\?')


def refs(path):
    c = collections.Counter()
    if not os.path.exists(path):
        return c
    for a in re.findall(r"H'0*([0-9A-F]{5,6})\b", open(path).read()):
        c[a.zfill(6)] += 1
    return c


def main():
    want_self = '--self' in sys.argv or '--double' not in sys.argv
    want_dbl = '--double' in sys.argv or '--self' not in sys.argv
    r1, r2 = refs(f'{CACHE}/v1.asm'), refs(f'{CACHE}/v2.asm')
    files = sorted(glob.glob(os.path.join(SRC, '*.c')))

    if want_self:
        n = 0
        print('stores whose two sides are the same address:')
        for f in files:
            for i, line in enumerate(open(f).read().split('\n'), 1):
                # A fixed one gets quoted in the comment explaining it, so
                # skip comment lines or the sweep reports its own notes.
                stripped = line.lstrip()
                if stripped.startswith(('*', '/*', '//')):
                    continue
                m = SELF.search(line)
                # Normalise before comparing: 0x00FFFEEA and 0xFFFEEA are the
                # same address written two ways, and the first draft of this
                # compared the literal text and so missed every such pair.
                if m and int(m.group(2)[:-2], 16) == int(m.group(3)[:-2], 16):
                    print(f'  {os.path.basename(f)}:{i}  {line.strip()}')
                    n += 1
        print(f'  -- {n} found\n')

    if want_dbl:
        n = 0
        print('consecutive stores from one source to different destinations:')
        for f in files:
            lines = open(f).read().split('\n')
            for i in range(len(lines) - 1):
                # Both stores have to actually run. An if/else chain or a
                # switch writing different destinations from one source is
                # ordinary code, and was most of the first draft's output.
                if BRANCH.search(lines[i]) or BRANCH.search(lines[i + 1]):
                    continue
                a, b = STORE.search(lines[i]), STORE.search(lines[i + 1])
                if not (a and b) or a.group(2) != b.group(2):
                    continue
                d1, d2 = a.group(1)[4:10], b.group(1)[4:10]
                if d1 == d2:
                    continue
                # The signal is one destination this build never names.
                # Without that it is merely a doubled store.
                stale = [d for d in (d1, d2) if r1[d] == 0 and r2[d] > 0]
                if not stale:
                    continue
                print(f'  {os.path.basename(f)}:{i+1}  '
                      f'{a.group(2)[4:10]} -> {d1} and {d2}'
                      f'   stale: {" ".join(stale)}')
                n += 1
        print(f'  -- {n} found')


main()
