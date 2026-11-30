#!/usr/bin/env python3
"""Calls V1 makes that the C routine at the same address does not.

This is the check that would have found module_sew_screen's missing
embroidery_panel_save in a second instead of after a day's work on the
comparison harness. For every C routine whose comment claims a V1 address,
it reads V1's own instructions at that address, collects the BSR and JSR
targets, maps each target back to whichever C routine claims IT, and asks
whether the C body mentions that routine at all.

    python3 tools/missedcall.py [--all] [--routine NAME]

  --all       also list the calls that DO line up, per routine
  --routine   just this one

Run it from anywhere; paths are taken from this file's location.

How the range is decided, and what that costs: a routine runs from its
claimed address up to the next claimed address above it. That is right when
the tree claims both ends and too long when it does not, so a call reported
for a routine may belong to the unclaimed code after it. The address is
printed with every report for that reason -- check it in the listing before
believing it.

Three kinds of false report, all of them common enough to expect:

  * gcc INLINING. A call the C makes through a macro, or that the author
    wrote out by hand instead of calling, is a real call with no function
    name in the body. message_show_held and the REG8 macros come out this
    way.
  * a target the tree has not placed. V1 calling an address no C routine
    claims is not reportable here and is not reported -- those are
    notplaced.py's business.
  * a tail call or a shared epilogue. Two routines ending in the same code
    means the lower one's calls read as the upper one's.

So this is a worklist, not a bug list. A name on it is a question: does the
original really call that, from inside this routine, and does the C not?
"""
import os
import re
import sys
import glob
import bisect
import subprocess

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
IMAGE = os.path.join(os.path.dirname(HERE), 'artista180_v1_flat.bin')

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long'
                  r'|int|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')
ADDR = re.compile(r"H'(2[0-9A-F]{5})")
CALL = re.compile(r"^\s+H'([0-9A-F]{6})\s+(?:BSR|JSR)\s+@?H'([0-9A-F]{6})")


def _cache_dir():
    import tempfile
    named = os.environ.get('APPV1_CACHE')
    if named:
        return named
    for cand in sorted(glob.glob(
            '/private/tmp/claude-*/-Users-*-sim-h83003/*/scratchpad'),
            reverse=True):
        if os.path.isdir(cand):
            return cand
    out = os.path.join(tempfile.gettempdir(), 'appv1-asm-cache')
    os.makedirs(out, exist_ok=True)
    return out


def listing():
    """V1's disassembly, as lines. Made once and cached."""
    path = os.path.join(_cache_dir(), 'v1_full.asm')
    if not (os.path.exists(path) and os.path.getsize(path) > 0):
        with open(path, 'w') as out:
            subprocess.run(
                ['dart', 'run', 'tool/disasm.dart', IMAGE,
                 '--start', '200000', '--end', '23C97C'],
                cwd=ROOT, stdout=out, check=True)
    return open(path).read().split('\n')


def bodies():
    """symbol -> (claimed address, the C body's text)."""
    out = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        blocks, in_block, name, depth, acc = [], False, None, 0, []
        for line in open(path).read().split('\n'):
            s = line.strip()
            if name is None:
                if not in_block and s.startswith('/*'):
                    blocks.append([s])
                    in_block = not s.endswith('*/')
                    continue
                if in_block:
                    blocks[-1].append(s)
                    if s.endswith('*/'):
                        in_block = False
                    continue
                m = FUNC.match(line)
                if m and line.rstrip().endswith(('{', ')')) \
                        and not line.rstrip().endswith(';'):
                    text = ' '.join(' '.join(b) for b in blocks)
                    # The claim is in the block IMMEDIATELY above, not in
                    # the oldest one since the last routine. Joining them
                    # all read a section header's address as this routine's
                    # and lost every real claim behind one -- which is the
                    # mistake claimedaddr.py's own comment warns about, made
                    # again here.
                    head = (' '.join(blocks[-1]) if blocks else '').lstrip('/* ')
                    cut = len(head)
                    for mm in re.finditer(r'\.(?:\s|$)', head):
                        if ADDR.search(head[:mm.start()]):
                            cut = mm.start()
                            break
                    # ALL the addresses in the claim, not just the first:
                    # embroidery_panel_save opens "H'228118 and H'22815C"
                    # and it was the SECOND that module_sew_screen calls.
                    hits = ADDR.findall(head[:cut])
                    # a comment saying what the address is NOT does not claim it
                    if hits and 'not V2' not in head[:cut] \
                            and 'NOT PLACED' not in text \
                            and 'was never' not in head[:cut]:
                        name, acc, depth = m.group(1), [line], \
                            line.count('{') - line.count('}')
                        out[name] = [[int(h, 16) for h in hits], '']
                    blocks = []
                continue
            acc.append(line)
            depth += line.count('{') - line.count('}')
            if depth <= 0 and '{' in ''.join(acc):
                out[name][1] = '\n'.join(acc)
                name = None
    return {k: (v[0], v[1]) for k, v in out.items() if v[1]}


def main():
    show_all = '--all' in sys.argv
    only = None
    if '--routine' in sys.argv:
        only = sys.argv[sys.argv.index('--routine') + 1]

    body = bodies()
    owner = {}
    for sym, (ats, _) in body.items():
        for at in ats:
            owner.setdefault(at, sym)
    starts = sorted(owner)

    calls = {}
    for line in listing():
        m = CALL.match(line)
        if m:
            calls.setdefault(int(m.group(1), 16), int(m.group(2), 16))

    pcs = sorted(calls)
    import sys as _s
    print('DEBUG claimed=%d owner=%d calls=%d' % (len(body), len(owner), len(calls)), file=_s.stderr)
    print('DEBUG sew=%r' % (body.get("module_sew_screen",(None,))[0],), file=_s.stderr)
    hit=sum(1 for pc in calls if calls[pc] in owner)
    print('DEBUG targets that map to a claimed routine: %d of %d' % (hit, len(calls)), file=_s.stderr)
    reports = 0
    for sym, (ats, text) in sorted(body.items(), key=lambda kv: kv[1][0][0]):
        if only and sym != only:
            continue
        missed, kept = [], []
        spans = []
        for at in ats:
            i = bisect.bisect_right(starts, at)
            end = starts[i] if i < len(starts) else 0x23C97C
            spans.append((at, end))
            lo = bisect.bisect_left(pcs, at)
            hi = bisect.bisect_left(pcs, end)
            for pc in pcs[lo:hi]:
                tgt = calls[pc]
                who = owner.get(tgt)
                if who is None or who == sym:
                    continue
                (kept if re.search(r'\b%s\s*\(' % re.escape(who), text)
                 else missed).append((pc, tgt, who))
        if missed:
            reports += 1
            print('%s  (%s)' % (sym, ', '.join(
                "H'%06X..H'%06X" % s_ for s_ in spans)))
            for pc, tgt, who in missed:
                print("    H'%06X calls H'%06X = %s -- not in the C body"
                      % (pc, tgt, who))
        if show_all and kept:
            print('%s  lines up: %s'
                  % (sym, ', '.join(sorted({w for _, _, w in kept}))))
    print('%d of %d routines with a claimed address call something the C '
          'body does not name' % (reports, len(body)))


main()
