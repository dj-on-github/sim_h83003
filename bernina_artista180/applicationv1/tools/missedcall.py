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

A fourth false class, and the one that dominates what is left: a comment
that HEADS A BLOCK of routines. "/* H'20508C. The end of a stitch when the
pattern has finished ..." sits above stitch_stop_ask, stitch_stop_ask_full
and stitch_next_or_variant, and H'20508C is the LAST of the three -- so
stitch_stop_ask takes the claim, its range is really its neighbour's, and
redraw_after_edit reads as calling the wrong routine when the C has it
right. Nothing mechanical separates that from a real claim; the only
remedy is to read the comment.

A fifth, now handled: a routine that DELEGATES. app_panel.c writes
module_hoop_up as one call to module_hoop_nudge, and it is the helper that
calls link_wait_idle and link_send_start, so all seven hoop routines read
as dropping two calls each. A call is therefore looked for two levels deep,
through whatever the body calls. That can hide a real omission wherever the
helper happens to call the same routine for its own reasons -- it
under-reports, which for a worklist is the right way to be wrong, and the
module_sew_screen check below still passes with it on.

Where it stands as written: 25 of the 610 routines with a usable claim
report something, 49 further calls are set aside as shared epilogues, and
of the ones read so far -- redraw_after_edit and
isr_itu4_a_body, both false and both of which taught the tool something
(the block comment above, and that an interrupt body ends in RTE rather
than RTS), plus module_sew_screen's real one and foot_test_step's, which
is untriaged. The other 53 are the next job and it is not done here. That is the next job and it is not done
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
# RTE as well as RTS: an interrupt body ends in RTE, and without it
# isr_itu4_a_body's range ran past its own three instructions into the next
# routine and reported that routine's three BSRs as calls it had dropped.
RTS = re.compile(r"^\s+H'([0-9A-F]{6})\s+(?:[0-9A-F]{2}\s+)*RT[SE]\b")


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
                    # '*/' ANYWHERE closes it, not only at the end of the
                    # line. app_panel.c writes seven routines as
                    # "/* H'236812 */ void module_hoop_up(void) { ... }",
                    # and testing endswith('*/') left the comment open, so
                    # all seven lines were swallowed into one block and the
                    # next real routine inherited H'236812 as its claim.
                    in_block = '*/' not in s
                    if not in_block:
                        # and the routine on that same line is a routine.
                        tail = s[s.index('*/') + 2:].strip()
                        m2 = FUNC.match(tail)
                        if m2 and not tail.startswith('static'):
                            hit = ADDR.findall(s[:s.index('*/')])
                            if hit:
                                out[m2.group(1)] = [
                                    [int(hit[0], 16)], tail]
                            blocks = []
                    continue
                if in_block:
                    blocks[-1].append(s)
                    if s.endswith('*/'):
                        in_block = False
                    continue
                m = FUNC.match(line)
                # A `static` routine is one the PORT invented -- V1's own
                # routines all have addresses, and the port's helpers do
                # not. So when a comment heads a block, the address belongs
                # to the first NON-static routine under it, not to the
                # static helpers that come first. That is what
                # stitch_stop_ask and foot_ramp_one were taking from
                # stitch_next_or_variant and foot_ramp.
                if m and line.lstrip().startswith('static') \
                        and line.rstrip().endswith(('{', ')')) \
                        and not line.rstrip().endswith(';'):
                    continue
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
                    # ANCHORED: the tree writes "/* H'227AE0. What it
                    # does", so a claim is an address the comment OPENS
                    # with. Searching the opening instead let
                    # choice_screen_1E3 -- whose comment explains in prose
                    # that it has no V1 screen and mentions "touch_hit
                    # (H'20DD0C)" -- claim touch_hit's address, and every
                    # one of the fifty-five calls to touch_hit then read as
                    # a call to a routine nothing names. 75 reports from
                    # that one comment.
                    opening = head[:cut]
                    lead = re.match(
                        r"\s*H'2[0-9A-F]{5}"
                        r"(?:\s*(?:,|and)\s*H'2[0-9A-F]{5})*",
                        opening)
                    if not lead:
                        blocks = []
                        continue
                    listed = ADDR.findall(lead.group(0))
                    # The FIRST, and the last only when the opening names
                    # exactly two -- the "H'228118 and H'22815C"
                    # ROM-duplicate form, where the second is the one
                    # module_sew_screen calls.
                    #
                    # A longer list is a FALSE-REPORT SOURCE and is left
                    # that way on purpose. "H'236FA0, H'236FEC, H'237038 and
                    # H'237084. The four arrows ..." names four addresses
                    # for the four routines under it in order, so
                    # module_page_arrow_back takes H'236FA0 and the other
                    # three addresses have no owner -- calls to them are
                    # simply not reported, which costs recall and not
                    # precision. Handing them out in order was tried and
                    # withdrawn: it dropped the count from 14 reports to 4
                    # and lost the module_sew_screen find with them, by
                    # giving H'22815C to embroidery_panel_save_b, whose name
                    # no caller uses.
                    hits = [listed[0]]
                    if len(listed) == 2:
                        hits.append(listed[1])
                    # a comment saying what the address is NOT does not claim it
                    # A comment that disowns its address does not claim
                    # it. module_reply_buffer opens with H'236A78 and says
                    # in the same breath that the address is inside
                    # module_version_text and the routine has none of its
                    # own -- taking it as a claim handed that routine an
                    # eleven-byte range in the middle of another and every
                    # call in it read as missing.
                    # UNREACHABLE belongs here too, and for the same
                    # reason the others do: pattern_category_12_to_19 opens
                    # with H'2116B0 and says two paragraphs above that
                    # "H'2116B0 is V2's: V1 does not call that address", so
                    # V1's code there is some other routine's and every
                    # call in it is somebody else's.
                    disowned = ('NOT PLACED', 'NO V1 ADDRESS',
                                'THE ADDRESS IS NOT AN ENTRY',
                                'is not an entry', 'UNREACHABLE',
                                "is V2's")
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


def all_bodies():
    """name -> body text for EVERY routine, static ones included.

    Needed to follow delegation. app_panel.c writes module_hoop_up as one
    call to module_hoop_nudge, and it is the helper that calls
    link_wait_idle and link_send_start -- so the seven hoop routines each
    read as dropping two calls when the C has them exactly once, in the
    right place.
    """
    out = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        name, depth, acc = None, 0, []
        for line in open(path).read().split('\n'):
            if name is None:
                bare = line
                if bare.strip().startswith('/*') and '*/' in bare:
                    bare = bare[bare.index('*/') + 2:]
                m = FUNC.match(bare.strip()) if bare is not line \
                    else FUNC.match(line)
                if m and bare.rstrip().endswith(('{', ')', '}')) \
                        and not bare.rstrip().endswith(';'):
                    if bare.rstrip().endswith('}'):
                        out[m.group(1)] = bare
                        continue
                    name, acc = m.group(1), [bare]
                    depth = bare.count('{') - bare.count('}')
                continue
            acc.append(line)
            depth += line.count('{') - line.count('}')
            if depth <= 0 and '{' in ''.join(acc):
                out[name] = re.sub(r'/\*.*?\*/', '', '\n'.join(acc),
                                   flags=re.S)
                name = None
    return out


# \w, not [a-z0-9_]: the tree has motors_pos_FC, motor_1_pos_FF and
# sew_latch_7D4_7, and a lower-case-only class stops at the first capital
# so the name never reaches the '(' and the call reads as absent.
# service_dispatch reported eight calls it makes in plain sight.
_CALLED = re.compile(r'\b([A-Za-z_]\w{2,})\s*\(')


def reaches(text, every, depth=2):
    """Every routine name the body names, following delegation `depth` deep."""
    seen = set(_CALLED.findall(text))
    frontier = set(seen)
    for _ in range(depth):
        nxt = set()
        for n in frontier:
            if n in every:
                nxt |= set(_CALLED.findall(every[n]))
        nxt -= seen
        seen |= nxt
        frontier = nxt
    return seen


def main():
    show_all = '--all' in sys.argv
    only = None
    if '--routine' in sys.argv:
        only = sys.argv[sys.argv.index('--routine') + 1]

    body = bodies()
    every = all_bodies()
    # Routines with the SAME body are the same routine under two names, and
    # a call to either satisfies both. The ROM holds some routines twice and
    # the tree writes them twice to match -- embroidery_panel_save and
    # embroidery_panel_save_b are one region_copy each, byte for byte -- and
    # the port has its own twins too, hoop_nudge against module_hoop_nudge.
    # Without this, giving the second address to the second copy makes every
    # call to it read as missing.
    twins = {}
    for n, t in every.items():
        key = re.sub(r'\s+', '', re.sub(r'/\*.*?\*/', '', t, flags=re.S))
        key = re.sub(r'^[^{]*', '', key)
        if len(key) > 4:
            twins.setdefault(key, []).append(n)
    same = {}
    for group in twins.values():
        for n in group:
            same[n] = group
    owner = {}
    for sym, (ats, _) in body.items():
        for at in ats:
            owner.setdefault(at, sym)
    starts = sorted(owner)

    calls = {}
    rts = []
    for line in listing():
        m = CALL.match(line)
        if m:
            calls.setdefault(int(m.group(1), 16), int(m.group(2), 16))
        r = RTS.match(line)
        if r:
            rts.append(int(r.group(1), 16))
    rts.sort()

    pcs = sorted(calls)
    reports = 0
    _tails = 0
    for sym, (ats, text) in sorted(body.items(), key=lambda kv: kv[1][0][0]):
        if only and sym != only:
            continue
        missed, kept, tails = [], [], []
        named = reaches(text, every)
        spans = []
        for at in ats:
            i = bisect.bisect_right(starts, at)
            end = starts[i] if i < len(starts) else 0x23C97C
            # Also stop at the first RTS. "Up to the next claim" is far too
            # long wherever the tree has not claimed the code in between --
            # link_gap's range ran on and swept up 75 of its neighbours'
            # calls. A routine with more than one RTS is cut short instead,
            # which under-reports, and for a worklist that is the right way
            # to be wrong.
            j = bisect.bisect_left(rts, at)
            if j >= len(rts) or rts[j] >= end:
                # No RTS between the claim and the next one, so there is no
                # telling where this routine stops. help_screen_25's range
                # came out 1,102 bytes that way. Skip it rather than guess.
                continue
            end = rts[j] + 2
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
                ok = who in named or any(a in named
                                         for a in same.get(who, ()))
                (kept if ok else missed).append((pc, tgt, who))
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
