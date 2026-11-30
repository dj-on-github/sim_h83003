#!/usr/bin/env python3
"""Comments that call an address unplaced when the tree has placed it.

A doc comment saying "H'22815C is not placed, so it is not written" is a
decision recorded in prose, and prose does not get re-checked when somebody
later finds the routine. That is exactly what happened:
module_sew_screen's case H'01 arm said H'22815C was unplaced and left the
call out, while app_press.c had carried embroidery_panel_save -- whose own
comment names H'228118 and H'22815C -- for as long as anyone can remember.
The two sentences never met, and the four stitch-screen cases disagreed on
4,858 bytes of frame buffer until a case could reach that far.

This reads every comment for a phrase that writes an address off, then asks
whether any OTHER comment in the tree claims that same address for a
routine. A hit is a contradiction: one of the two sentences is wrong.

    python3 tools/notplaced.py

Do not quote a write-off sentence you are correcting: this reads prose, so
a quoted claim reads as a claim and the correction reports itself for ever.
Paraphrase instead, the way app_press.c's H'22BEC4 note does.

False reports:
  * a routine deliberately kept at a V2 address it shares with a V1 one.
    Read both comments; the question is which address the BODY belongs to.
  * "not V2's H'209FB0" names an address only to say what it is not, and
    phrases like that are skipped -- but only the ones listed in _NOT_OURS.
"""
import os
import re
import glob
import collections

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

FUNC = re.compile(r'^(?:static\s+)?(?:void|u8|u16|u32|short|char|float|long'
                  r'|int|u8\s*\*|char\s*\*)\s+\**(\w+)\s*\(')
ADDR = re.compile(r"H'(2[0-9A-F]{5})")

# Phrases that write an address off. 'NOT PLACED' on its own is left out
# on purpose: it is the standard self-annotation -- "NOT PLACED. H'2483E0
# is V2's own address" -- where the address named is V2's and nothing is
# being written off. What this wants is the other shape, where one routine
# says ANOTHER address is unplaced: "calls H'22815C, which is not placed".
_WRITTEN_OFF = (
    'is not placed', 'is unplaced', 'was not placed',
    'is not written', 'so it is not written',
)
# Phrases that name an address only to deny it.
_NOT_OURS = ("not V2's", "not v2's", 'V2 shows', "V2's own address",
             'V2 has', 'V3 has', 'was never')


def comments():
    """(symbol, path, lineno, text) for the comment above each routine."""
    out = []
    for path in sorted(glob.glob(os.path.join(HERE, 'app_*.c'))):
        blocks, in_block, start = [], False, 0
        for i, line in enumerate(open(path).read().split('\n'), 1):
            s = line.strip()
            if not in_block and s.startswith('/*'):
                if not blocks:
                    start = i
                blocks.append([s])
                in_block = not s.endswith('*/')
                continue
            if in_block:
                blocks[-1].append(s)
                if s.endswith('*/'):
                    in_block = False
                continue
            m = FUNC.match(line)
            if m and line.rstrip().endswith(('{', ')', '}')) \
                    and not line.rstrip().endswith(';'):
                out.append((m.group(1), os.path.basename(path), start,
                            ' '.join(' '.join(b) for b in blocks)))
                blocks = []
    return out


def _opening(text):
    """The comment up to its first full stop, with the /* stripped."""
    t = text.lstrip('/* ')
    cut = len(t)
    for m in re.finditer(r'\.(?:\s|$)', t):
        # a full stop inside an address list -- "H'228118 and H'22815C." --
        # is the end of the claim, which is what we want; one before any
        # address at all is not, so require an address to have appeared.
        if ADDR.search(t[:m.start()]):
            cut = m.start()
            break
    return t[:cut]


def main():
    rows = comments()
    # Who claims each address, from a comment that is NOT writing it off.
    claimed = collections.defaultdict(list)
    for sym, path, ln, text in rows:
        if any(p in text for p in _WRITTEN_OFF):
            continue
        # Only the OPENING sentence counts as a claim. The tree's
        # convention is "/* H'228118 and H'22815C. What it does", so an
        # address after the first full stop is prose -- and prose is where
        # H'23C940 ("where V1's code ends") and every other landmark lives.
        # Taking every address in the block gave 92 contradictions, nearly
        # all of them a boundary marker read as a claim.
        head = _opening(text)
        for a in sorted(set(ADDR.findall(head))):
            seg = head[max(0, head.find(a) - 40):head.find(a)]
            if any(p in seg for p in _NOT_OURS):
                continue
            claimed[a].append((sym, path, ln))
    hits = 0
    for sym, path, ln, text in rows:
        # The address has to sit just BEFORE the phrase: "calls H'22815C,
        # which is not placed". Any address anywhere in the block matched
        # 61 blocks, nearly all of them prose that happened to share a
        # paragraph with the write-off.
        near = set()
        for p_ in _WRITTEN_OFF:
            at = text.find(p_)
            while at != -1:
                near.update(ADDR.findall(text[max(0, at - 80):at]))
                at = text.find(p_, at + 1)
        if not near:
            continue
        for a in sorted(near):
            if a in claimed:
                hits += 1
                print("H'%s  %s:%d says unplaced, but:" % (a, path, ln))
                for s2, p2, l2 in claimed[a]:
                    print('      %s claims it at %s:%d' % (s2, p2, l2))
    print('%d contradictions in %d routines with a comment'
          % (hits, len(rows)))


main()
