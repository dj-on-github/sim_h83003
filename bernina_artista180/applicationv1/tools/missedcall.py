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

Where it stands as written: 210 of the 750 routines with a usable claim
report something, 68 further calls are set aside as shared epilogues, and
NONE of the 210 has been triaged. That is the next job and it is not done
here. What HAS been established is that the tool works -- remove
embroidery_panel_save() from module_sew_screen's H'01 arm and it prints

    H'227BC6 calls H'22815C = embroidery_panel_save -- not in the C body

and put it back and the line goes away. It was checked that way after every
change to the claim logic, because three of those changes were wrong:
joining all the comment blocks read a section header's address as the
routine's, taking every address in the opening gave one routine four
unrelated ranges and 246 reports, and a comment that disowns its address
("NO V1 ADDRESS: inlined") was being read as claiming it.

One more trap, in case the figures here ever go to nought: disasm.dart puts
a raw-byte column between the address and the mnemonic, and the first
version of CALL did not allow for it. It matched no line in a 4 MB listing
and the tool reported a tree with no calls in it, which looks exactly like
a clean bill of health. If this prints 0 of 0, the pattern is broken, not
the tree.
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
# disasm.dart prints a raw-byte column between the address and the mnemonic
# -- "  H'2003AA  55 5C      BSR H'200408" -- and a regex without the
# "(?:[0-9A-F]{2} )*" in the middle matches NOTHING, which reads as a tree
# with no calls in it rather than as a broken pattern.
CALL = re.compile(r"^\s+H'([0-9A-F]{6})\s+(?:[0-9A-F]{2}\s+)*"
                  r"(?:BSR|JSR)\s+@?H'([0-9A-F]{6})")


def _cache_dir():
    """Where the cached disassemblies live.

    Deterministic on purpose. An earlier version globbed
    /private/tmp/claude-*/.../scratchpad and took the highest by name, which
    picked a DIFFERENT session's cache -- one holding a v1_full.asm of
    another 4 MB shape -- and every call in it read as no calls at all. A
    cache that silently answers with somebody else's data is worse than no
    cache, so there is no guessing here: APPV1_CACHE if it is set, else a
    gitignored directory beside the tree, which is regenerated on demand.
    """
    named = os.environ.get('APPV1_CACHE')
    if named:
        os.makedirs(named, exist_ok=True)
        return named
    out = os.path.join(
        os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
        '.asmcache')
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
                    # Normally the FIRST address in the opening is the
                    # routine's. Two are taken only in the "H'228118 and
                    # H'22815C" form, which is how the tree writes a routine
                    # the ROM holds twice -- and it was the second of those
                    # that module_sew_screen calls. Taking every address in
                    # the opening instead gave one routine four unrelated
                    # ranges and 246 reports, nearly all of them a second
                    # claimant stealing an address from its real owner.
                    opening = head[:cut]
                    pair = re.match(
                        r"\s*H'(2[0-9A-F]{5})\s+and\s+H'(2[0-9A-F]{5})\s*$",
                        opening)
                    if pair:
                        hits = [pair.group(1), pair.group(2)]
                    else:
                        found = ADDR.findall(opening)
                        hits = found[:1]
                    # a comment saying what the address is NOT does not claim it
                    # A comment that disowns its address does not claim
                    # it. module_reply_buffer opens with H'236A78 and says
                    # in the same breath that the address is inside
                    # module_version_text and the routine has none of its
                    # own -- taking it as a claim handed that routine an
                    # eleven-byte range in the middle of another and every
                    # call in it read as missing.
                    disowned = ('NOT PLACED', 'NO V1 ADDRESS',
                                'THE ADDRESS IS NOT AN ENTRY',
                                'is not an entry')
                    if hits and 'not V2' not in head[:cut] \
                            and not any(d in text for d in disowned) \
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
    reports = 0
    _tails = 0
    for sym, (ats, text) in sorted(body.items(), key=lambda kv: kv[1][0][0]):
        if only and sym != only:
            continue
        missed, kept, tails = [], [], []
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
                # A call to the very routine this range ENDS at is the
                # shared-epilogue case: the range is only bounded by the
                # next claim, so the last instructions may belong to code
                # the tree has not claimed, and its tail call reads as this
                # routine's. Counted separately rather than dropped.
                if tgt == end:
                    tails.append((pc, tgt, who))
                    continue
                (kept if re.search(r'\b%s\s*\(' % re.escape(who), text)
                 else missed).append((pc, tgt, who))
        _tails += len(tails)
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
    print('%d more calls were into the routine the range ends at, which is '
          'the shared-epilogue case and is not reported' % _tails)


main()
