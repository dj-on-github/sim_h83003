#!/usr/bin/env python3
"""Calls V1 makes that the C routine at the same address does not.

This is the check that would have found module_sew_screen's missing
embroidery_panel_save in a second instead of after a day's work on the
comparison harness. For every C routine whose comment claims a V1 address,
it reads V1's own instructions at that address, collects the BSR and JSR
targets, maps each target back to whichever C routine claims IT, and asks
whether the C body mentions that routine at all.

    python3 tools/missedcall.py [--all] [--extra] [--routine NAME]

  --all       also list the calls that DO line up, per routine
  --extra     the OTHER direction: what the C calls that V1, at that
              address, does not. screen_touch's H'72 arm called
              stitch_stroke_toggle where V1 calls preview_stroke_draw, and
              that is a missing call from one side and an invented one from
              this side -- so --extra would have found it independently,
              and it does: put the bug back and it prints "the C calls
              stitch_stroke_toggle, and V1 here does not", and with the fix
              it is silent. It is a SEPARATE worklist from the forward
              one.

              It reports 5 routines and all five are one false class: the C
              factoring into a call what the original writes out inline.
              module_running_gate and module_ready_gate both call
              module_running, which V1 has at H'23443C and calls from four
              places in the H'2277xx region and from NEITHER gate -- each
              gate writes the 04-or-06 test out itself, at H'2344A2 and
              H'234550, which is module_running's body verbatim.
              panel_strip_box's hitbox_kind, panel_strip_draw's
              panel_strip_box and sew_service's sew_set_67D_5 are the same
              shape. Nothing mechanical
              separates that from a call to the WRONG routine, which is
              what screen_touch's was, so this list has to be read.

              Two bugs put the first count at 67. A routine whose span was
              SKIPPED for want of an RTS still ran this pass, against
              whatever range the previous routine had left behind, and the
              targets were taken from the last span instead of all of them.
              Both matter more in THIS direction: a short span
              under-reports V1's calls, and under-reporting V1 here means
              over-reporting the C -- the mirror of the forward check,
              where a short span is the safe way to be wrong.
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

The N-addresses-for-N-routines convention is handled now, in order: see
bodies(). A comment opening "H'222618, H'222688. The strip's contents
shifted left and right" names two routines, and giving both addresses to
the first made picker_back read as calling the wrong one. Two addresses
over ONE routine still both go to it, which is the ROM-duplicate form.

A false class that remains, and dominates what is left: a comment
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
through whatever the body calls, three deep. That can hide a real omission wherever the
helper happens to call the same routine for its own reasons -- it
under-reports, which for a worklist is the right way to be wrong, and the
module_sew_screen check below still passes with it on.

Where it stands now: ONE of the 677 routines with a usable claim reports
anything, 56 further calls are set aside as shared epilogues, and that one
is false. The ones read along the way were redraw_after_edit and
isr_itu4_a_body, both false and both of which taught the tool something
(the block comment above, and that an interrupt body ends in RTE rather
than RTS), and module_sew_screen's, which was real: an
embroidery_panel_save() the C had left out.

The one that is left:

    hoop_move_screen, H'227FF8, calls the eight named hoop handlers at
    H'2367C6 to H'2369A0 and the C body calls hoop_nudge() with the same
    direction code and offsets instead.

It is false, and the LINKER says so rather than a reading. app_panel.c has
the family twice -- hoop_nudge beside hoop_move_screen, and
module_hoop_nudge with the eight named wrappers -- and both come out at
H'22873C in app.sym: identical-code folding collapsed them, so they are one
body and not two. V1's JSR to module_hoop_up and the C's
hoop_nudge(0x01, 0, -1) reach the same instructions with the same
arguments. Two representations of one routine is a factoring the port made
and not a difference, and there is nothing in the tree that could tell them
apart.

What HAS been established is that the tool works -- remove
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
    """symbol -> ([claimed addresses], the C body's text).

    Two passes. The first walks each file into GROUPS: the addresses a
    comment opens with, and the non-static routines that follow it before
    the next comment. The second hands the addresses out:

      as many addresses as routines  one each, in order. The tree writes
                                     "H'222618, H'222688. The strip's
                                     contents shifted left and right" over
                                     dialog_scroll_left and
                                     dialog_scroll_right, and the four
                                     arrows the same way with four.
      two addresses, one routine     both to it -- the ROM-duplicate form,
                                     "H'228118 and H'22815C", where the
                                     second is the one module_sew_screen
                                     calls.
      anything else                  the first address to the first
                                     routine and the rest unowned, which
                                     costs recall and not precision.

    Doing this with a running "pending" list instead was tried first and
    assigned nothing at all -- owner[H'22815C] came out None and the call
    was skipped for want of an owner. Two passes, so there is somewhere to
    put the group before it has to be resolved.
    """
    out = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        groups = []          # [(addresses, [names]), ...]
        pending_addrs = None
        pending_text = ''
        blocks, in_block, name, depth, acc = [], False, None, 0, []
        bodies_by_name = {}
        for line in open(path).read().split('\n'):
            s_ = line.strip()
            if name is None:
                if not in_block and s_.startswith('/*'):
                    if not blocks:
                        blocks = []
                    blocks.append([s_])
                    in_block = '*/' not in s_
                    if not in_block:
                        tail = s_[s_.index('*/') + 2:].strip()
                        m2 = FUNC.match(tail)
                        if m2 and not tail.startswith('static'):
                            hit = ADDR.findall(s_[:s_.index('*/')])
                            if hit:
                                groups.append(([hit[0]], [m2.group(1)]))
                                bodies_by_name[m2.group(1)] = tail
                            blocks = []
                            continue
                    continue
                if in_block:
                    blocks[-1].append(s_)
                    if s_.endswith('*/'):
                        in_block = False
                    continue
                m = FUNC.match(line)
                if not (m and line.rstrip().endswith(('{', ')'))
                        and not line.rstrip().endswith(';')):
                    continue
                if blocks:
                    # a new comment block ends the previous group
                    text = ' '.join(' '.join(b) for b in blocks)
                    head = ' '.join(blocks[-1]).lstrip('/* ')
                    cut = len(head)
                    for mm in re.finditer(r'\.(?:\s|$)', head):
                        if ADDR.search(head[:mm.start()]):
                            cut = mm.start()
                            break
                    opening = head[:cut]
                    lead = re.match(
                        r"\s*H'2[0-9A-F]{5}"
                        r"(?:\s*(?:,|and)\s*H'2[0-9A-F]{5})*",
                        opening)
                    disowned = ('NOT PLACED', 'NO V1 ADDRESS',
                                'THE ADDRESS IS NOT AN ENTRY',
                                'is not an entry', 'UNREACHABLE',
                                "is V2's")
                    if lead and 'not V2' not in opening \
                            and not any(d in text for d in disowned) \
                            and 'was never' not in opening:
                        pending_addrs = ADDR.findall(lead.group(0))
                    else:
                        pending_addrs = None
                    blocks = []
                    if pending_addrs:
                        groups.append((pending_addrs, []))
                if line.lstrip().startswith('static'):
                    # a port helper: it takes no address, and it does not
                    # consume one from the group either.
                    name, acc = m.group(1), [line]
                    depth = line.count('{') - line.count('}')
                    continue
                if groups and pending_addrs is not None:
                    groups[-1][1].append(m.group(1))
                name, acc = m.group(1), [line]
                depth = line.count('{') - line.count('}')
                continue
            acc.append(line)
            depth += line.count('{') - line.count('}')
            if depth <= 0 and '{' in ''.join(acc):
                bodies_by_name[name] = '\n'.join(acc)
                name = None
        for addrs, names in groups:
            if not names:
                continue
            # Always in order, and an address with no routine left to
            # take it stays unowned. The two-over-one special case --
            # "both addresses to the one routine under them" -- was tried
            # for the ROM-duplicate form and is wrong: "H'228478 and
            # H'22829C. The two ways the hoop's own numbers are shown" has
            # one routine under it and the second address belongs to
            # module_scale_show further down. The duplicate form does not
            # need it either, because embroidery_panel_save and its _b copy
            # are BOTH under their comment, so in-order gives them one each
            # and the twin check lets a call to either satisfy both.
            pairs = list(zip([[a] for a in addrs], names))
            for aa, nn in pairs:
                if nn in bodies_by_name:
                    out[nn] = ([int(a, 16) for a in aa], bodies_by_name[nn])
    return out


def all_bodies():
    """name -> body text for EVERY routine, static ones included.

    Needed to follow delegation. app_panel.c writes module_hoop_up as one
    call to module_hoop_nudge, and it is the helper that calls
    link_wait_idle and link_send_start -- so the seven hoop routines each
    read as dropping two calls when the C has them exactly once.

    Matched over the whole file rather than line by line, because a
    signature may span lines: `static void strip_page(u16 index, u16 last,
    u16 step, u8 forward,` breaks over four of them, and a line-based match
    that wanted '{' or ')' at the end skipped it -- so screen_touch's
    scroll arm, which reaches hitbox_list_scroll_on and
    hitbox_list_scroll_back THROUGH strip_page, read as dropping fourteen
    calls. A declaration is excluded by requiring the '{'.
    """
    DEF = re.compile(
        r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long|int)'
        r'\s+\**(\w+)\s*\(([^;{)]*(?:\)[^;{)]*)*?)\)\s*\{',
        re.M | re.S)
    out = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        text = open(path).read()
        for m in DEF.finditer(text):
            i = text.index('{', m.end() - 1)
            depth = 0
            for j in range(i, len(text)):
                if text[j] == '{':
                    depth += 1
                elif text[j] == '}':
                    depth -= 1
                    if depth == 0:
                        break
            body = text[m.start():j + 1]
            out[m.group(1)] = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    return out


_CALLED = re.compile(r'\b([A-Za-z_]\w{2,})\s*\(')


def reaches(text, every, depth=3):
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
    extra = '--extra' in sys.argv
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
    extras = 0
    _tails = 0
    for sym, (ats, text) in sorted(body.items(), key=lambda kv: kv[1][0][0]):
        if only and sym != only:
            continue
        missed, kept, tails = [], [], []
        went = set()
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
            went |= {owner[calls[pc]] for pc in pcs[lo:hi]
                     if calls[pc] in owner}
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
        if extra and spans:
            # THE OTHER DIRECTION: what does the C call that V1, at this
            # address, does not? screen_touch's H'72 arm called
            # stitch_stroke_toggle where V1 calls preview_stroke_draw, and
            # that reads as a missing call from one side and an invented one
            # from this side. Only routines with a claimed address of their
            # own can be checked, since an unclaimed one has no V1 address
            # to look for.
            invented = []
            for n in sorted(set(_CALLED.findall(text))):
                if n == sym or n not in body:
                    continue
                if n in went:
                    continue
                if any(a in went for a in same.get(n, ())):
                    continue
                invented.append(n)
            if invented:
                extras += 1
                print('%s  (%s)' % (sym, ', '.join(
                    "H'%06X..H'%06X" % s_ for s_ in spans)))
                for n in invented:
                    print('    the C calls %s, and V1 here does not' % n)
    print('%d of %d routines with a claimed address call something the C '
          'body does not name' % (reports, len(body)))
    print('%d more calls were into the routine the range ends at, which is '
          'the shared-epilogue case and is not reported' % _tails)
    if extra:
        print('%d routines call something the original does not call from '
              'that address' % extras)


main()
