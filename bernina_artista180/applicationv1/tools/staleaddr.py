#!/usr/bin/env python3
"""Which addresses in the C are V2's and were never translated.

The mechanical port left behind every address the data map could not place.
A store to one of them writes somewhere this build does not use: it compiles,
it runs, the routine's own cases may well pass, and it surfaces as a
*caller's* case failing on a byte the original never touched.

The map cannot find them -- that is why they were left. But the two images
can: an address V1's code never mentions and V2's does is V2's, whatever the
map says. That is all this does, and it is the cheapest triage available.

Four classes come out, and only the first is actionable in bulk:

  V2 only      V1 never refs it, V2 does        stale, must change
  both         both ref it                      per-site check; the ranges
                                                 overlap, so counting cannot
                                                 settle these
  V1 only      V1 refs it, V2 does not          fine
  neither      neither refs it directly         a computed base or an offset
                                                 into a block; fine -- and
                                                 that line was an assertion
                                                 until the class was read,
                                                 so see below

The "both" class is the trap. H'115CBA is referenced 150 times by V2 and 11
by V1, and H'115C86 19 times by V1 and once by V2 -- the same H'115Cxx page
holds live variables in both builds, so neither a range rule nor the map's
vote count can decide a site. Read the routine.

tools/bothsites.py is that reading, done mechanically: for each site it asks
whether V1's own listing names the address inside the V1 routine the C
routine stands for. Of the 102 places here, 83 are confirmed that way, 11
are in transcription and 8 are file-scope macros with no routine to look
inside. Those eight were read by hand and are recorded in app.h beside the
macros, and one of them was worth the trouble -- ITEM_LIST_DISPLAY's
H'11AEF6, which is V2's address and collides with panel_strip_box's memo
word for key 2.

So the right order is: this tool to sort the classes, bothsites.py to clear
the "both" one, and a reading only for what is left.

The "neither" class was read the same way and is 31 places in 22 addresses,
four of them live. All four are what the class says they are, and each is
now recorded where it lives:

  H'0E0006, H'0E0007, H'0E0013   pattern_make_current, and V1 builds all
        three in a register -- SUB.L ER6,ER6; MOV.B #H'13,R6L; MOV.L
        #H'000E0000,ER5; ADD.L ER5,ER6 at H'204D4A, and the same shape at
        H'204CA2 and H'204CB6 -- so the listing never spells the address.
  H'115C69   tx_msg_0B, and it is a base MINUS ONE that neither build
        reads: V1 writes the four cases out one at a time from H'115C6A
        (H'2291F0, H'229208 and the two after them) where the C folds them
        into one index.

The other 27 are in routines nothing reaches. One of them was reported as
live until today for a reason worth knowing: picker_pos_low is written on
ONE line, live_spans wanted a definition line ending in ')' or '{', so the
site fell outside every span and site_is_live answered True by its own
default. A one-line routine always counted as live however its comment
described it.

The L column counts the places in routines the build can reach. Five are
left and all five are false, which is now checkable rather than asserted:

  H'11AE2A, H'11B08A, H'11AE2C   app.h macros. A site at FILE SCOPE is in
        no routine at all, so site_is_live answers True by its own default
        -- it is not a finding, it is the absence of one. All four ITEM_*
        macros carry V2's addresses and every routine that reads them is
        unreachable; tools/reach.py says so, and app.h records it beside
        the macros, collision with panel_strip_box's key-2 memo word
        included.
  H'3CBE7A, H'3CE472   help_picture and help_picture_module's data
        pointers, and tools/reach.py confirms neither routine has a caller.

H'11A3E2 was the sixth until today and was never a site: sew_params_clamp's
comment QUOTES the two lines the C used to have, H'11A3E2 among them, and
the scan was reading prose. Comments are blanked now -- see strip_comments
-- and a quoted sample is the one thing in a file that is certainly not a
use.

A non-zero L is still a question, not a finding. Read the routine.

  python3 tools/staleaddr.py [--class v2only|both|v1only|neither] [--top N]
  python3 tools/staleaddr.py --class both --sites
  python3 tools/staleaddr.py --class both --sites --addr 115CBA,11AEF6

--sites prints every PLACE rather than a count of them, with the routine
each one is in and whether that routine is live. The "both" class exists
BECAUSE counting cannot settle it, so a tally is the wrong output shape for
exactly the class that needs the most reading; --sites is the worklist.

Run it from the REPOSITORY ROOT. The paths below are relative, and from
anywhere else the globs match nothing; it now dies rather than report the
nought that looks like good news.

Needs the two disassemblies cached; it makes them if they are missing.
"""
import collections
import glob
import os
import re
import subprocess
import sys

ROOT = 'bernina_artista180'
V1_IMAGE = f'{ROOT}/artista180_v1_flat.bin'
V2_IMAGE = f'{ROOT}/MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin'
V1_END, V2_END = 0x23C97C, 0x24E6AF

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
CACHE = _cache_dir()
SRC = f'{ROOT}/applicationv1'


def disasm(image, end, path):
    if os.path.exists(path) and os.path.getsize(path) > 0:
        return open(path).read()
    out = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', image, '--start', '200000',
         '--end', f'{end:06X}', '--no-bytes', '--no-labels'],
        capture_output=True, text=True).stdout
    os.makedirs(CACHE, exist_ok=True)
    open(path, 'w').write(out)
    return out


def refs(text):
    c = collections.Counter()
    for a in re.findall(r"H'0*([0-9A-F]{5,6})\b", text):
        c[a.zfill(6)] += 1
    return c


# A site in a routine the build cannot reach is not work: module_slots_clear
# alone holds a dozen of the worst addresses, and it is marked UNREACHABLE
# with its V2 address in the comment. Splitting live from unreachable is what
# makes the list actionable -- without it the top of the list is all
# transcription.
DEF = re.compile(r'^(?:static\s+)?(?:const\s+)?'
                 r'(?:void|u8|u16|u32|s8|s16|s32|int|long|short|float|char)'
                 r'\s*\**\s*(\w+)\s*\(')
DEAD = ('NO V1 ADDRESS', 'UNREACHABLE', 'NOT PLACED', 'DELETED',
        'THE ADDRESS IS NOT AN ENTRY', 'NOT A CALLABLE ENTRY')


def strip_comments(text):
    """Comments blanked, line numbering kept.

    A doc comment that QUOTES the code it is correcting used to count as a
    site: app_queue.c's note on sew_params_clamp shows the two lines the C
    had, H'11A3E2 among them, and staleaddr reported that prose as a live
    use of a V2-only address. The quoted sample is the one thing in the file
    that is certainly NOT a use. Blank the comments and keep the newlines,
    so every line number still points where it did.
    """
    def blank(m):
        return re.sub(r'[^\n]', ' ', m.group(0))
    text = re.sub(r'/\*.*?\*/', blank, text, flags=re.S)
    return re.sub(r'//[^\n]*', blank, text)


def live_spans(path):
    """[(first_line, last_line, live, name)] for each function in a file.

    A definition written on ONE line -- "u8 picker_pos_low(void) { return
    REG8(0x001158CDUL); }" -- used to be missed here, because the test
    wanted the line to end with ')' or '{'. The site then fell outside every
    span and site_is_live answered True by its own default, so a one-line
    routine always counted as live however its comment described it.
    picker_pos_low is NOT PLACED and its H'1158CD was being reported as work
    for that reason alone.
    """
    lines = open(path).read().split('\n')
    out, i = [], 0
    while i < len(lines):
        if DEF.match(lines[i]) and (lines[i].rstrip().endswith(')')
                                    or lines[i].rstrip().endswith('{')
                                    or lines[i].rstrip().endswith('}')):
            if '{' in lines[i] and lines[i].rstrip().endswith('}'):
                p, blk = i - 1, []
                while p >= 0 and (lines[p].strip() == '' or
                                  lines[p].lstrip().startswith('*') or
                                  lines[p].lstrip().startswith('/*') or
                                  lines[p].strip().endswith('*/')):
                    blk.append(lines[p])
                    p -= 1
                txt = '\n'.join(blk)
                out.append((i + 1, i + 1,
                            not any(d in txt for d in DEAD),
                            DEF.match(lines[i]).group(1)))
                i += 1
                continue
            j = i
            while j + 1 < len(lines) and not lines[j].rstrip().endswith('{') \
                    and not lines[j].rstrip().endswith(';'):
                j += 1
            if lines[j].rstrip().endswith('{'):
                k = j + 1
                while k < len(lines) and not lines[k].startswith('}'):
                    k += 1
                p, blk = i - 1, []
                while p >= 0 and (lines[p].strip() == '' or
                                  lines[p].lstrip().startswith('*') or
                                  lines[p].lstrip().startswith('/*') or
                                  lines[p].strip().endswith('*/')):
                    blk.append(lines[p])
                    p -= 1
                txt = '\n'.join(blk)
                out.append((i + 1, k + 1,
                            not any(d in txt for d in DEAD),
                            DEF.match(lines[i]).group(1)))
                i = k
        i += 1
    return out


def site_is_live(spans, line):
    for a, b, live, _name in spans:
        if a <= line <= b:
            return live
    return True      # a table or a macro outside any function


def enclosing(spans, line):
    """The name of the function a line is inside, or '' at file scope."""
    for a, b, _live, name in spans:
        if a <= line <= b:
            return name
    return ''


def main():
    want = 'v2only'
    top = 20
    only = None
    list_sites = False
    args = sys.argv[1:]
    for i, a in enumerate(args):
        if a == '--class':
            want = args[i + 1]
        elif a == '--top':
            top = int(args[i + 1])
        elif a == '--cases':
            want = 'cases'
        elif a == '--sites':
            list_sites = True
        elif a == '--addr':
            # Ask about named addresses rather than the worst of a class:
            # settling one routine means asking about the dozen bytes it
            # touches, and "is H'104078 in V1" is the whole question.
            only = [x.strip().upper().lstrip('H').lstrip("'")
                    for x in args[i + 1].split(',')]

    r1 = refs(disasm(V1_IMAGE, V1_END, f'{CACHE}/v1.asm'))
    r2 = refs(disasm(V2_IMAGE, V2_END, f'{CACHE}/v2.asm'))

    occ = collections.Counter()
    live = collections.Counter()
    files = collections.defaultdict(set)
    sites = collections.defaultdict(list)
    # ROOT is relative, so this must be run from the repository root. Run
    # from tools/ or from applicationv1/ the globs match nothing and every
    # count comes out nought -- which reads as "no stale addresses" and is
    # the most misleading thing this tool could possibly say. Die instead.
    sources = sorted(glob.glob(f'{SRC}/*.c') + glob.glob(f'{SRC}/*.h'))
    if not sources:
        sys.exit('staleaddr: no sources under %s/ -- run this from the '
                 'repository root (%s), not from %s'
                 % (SRC, os.path.abspath(os.path.join(
                     os.path.dirname(os.path.abspath(__file__)),
                     '..', '..', '..')), os.getcwd()))
    for f in sources:
        spans = live_spans(f) if f.endswith('.c') else []
        text = strip_comments(open(f).read())
        starts = [0]
        for ch in text.split('\n'):
            starts.append(starts[-1] + len(ch) + 1)
        for m in re.finditer(r'0x00([0-9A-F]{6})UL', text):
            a = m.group(1)
            if a.startswith('FF') or a < '0E0000':
                continue
            n = text.count('\n', 0, m.start()) + 1
            islive = site_is_live(spans, n)
            if islive:
                live[a] += 1
            sites[a].append((os.path.basename(f), n, islive,
                             enclosing(spans, n)))
        for a in re.findall(r'0x00([0-9A-F]{6})UL', text):
            # Hardware registers and ROM are the same in both builds.
            #
            # The lower bound used to be H'100000, which threw away the
            # whole H'0Fxxxx page -- and that page is RAM, not hardware.
            # H'0FFFF2 against H'0FFFE1 in MOD_NUMBERS is exactly the kind
            # of thing this sweep exists to find, and it was invisible.
            # H'0E0000 is the real floor: below it is the data area both
            # builds share.
            if a.startswith('FF') or a < '0E0000':
                continue
            occ[a] += 1
            files[a].add(os.path.basename(f))

    klass = {}
    for a in occ:
        if r1[a] == 0 and r2[a] > 0:
            klass[a] = 'v2only'
        elif r1[a] and r2[a]:
            klass[a] = 'both'
        elif r1[a]:
            klass[a] = 'v1only'
        else:
            klass[a] = 'neither'

    tally = collections.Counter(klass.values())
    places = collections.Counter()
    for a, k in klass.items():
        places[k] += occ[a]
    print(f'addresses the C uses: {len(occ)} in {sum(occ.values())} places')
    for k, label in (('v2only', 'V2 only  (stale, must change)'),
                     ('both', 'both builds (per-site check) '),
                     ('v1only', 'V1 only  (fine)             '),
                     ('neither', 'neither (computed/offset)   ')):
        print(f'  {label}: {tally[k]:4} in {places[k]:5} places')

    if only:
        print()
        for a in only:
            if a not in occ:
                print(f"  H'{a}  not used by the C   "
                      f'V1 refs {r1[a]:3}  V2 refs {r2[a]:3}')
            else:
                print(f"  H'{a}  {occ[a]:3} places   V1 refs {r1[a]:3}  "
                      f'V2 refs {r2[a]:3}   {klass[a]}'
                      f"   {' '.join(sorted(files[a])[:3])}")
        return

    dead_only = sum(1 for a in occ
                    if klass[a] == 'v2only' and live[a] == 0)
    print(f'  of the V2-only, {dead_only} occur ONLY in routines the build'
          ' cannot reach')

    if want == 'cases':
        # The SPEC can carry stale addresses too, and a fill that names one
        # sets a byte nothing in this build reads -- so the case is weaker
        # than its name says and nothing will ever say so. setting_toggle_C7
        # had six cases filling H'57EFC7 where the routine reads H'57B0F3.
        #
        # Three addresses that came out of this and turned out to be fine
        # are listed in `computed` below, each with why. Everything else
        # that has ever been reported here was a real stale fill.
        import json as _json
        spec = _json.load(open(os.path.join(SRC, 'routines.json')))
        places = collections.Counter()
        where = collections.defaultdict(list)
        # Settled: a base V1 reaches only by computing it, so its first byte
        # is named in neither image and a fill of it is perfectly good.
        # Checked one at a time; a new one belongs here only with its reason.
        computed = {
            '115DC6',   # stitch_work(n) -- the working-parameter slots
            '115A72',   # H'115A4E + H'12 * 2 -- pattern record 2
            '0E0200',   # the thumbnail bitmap, cleared as a 6E0-byte block
        }
        for case in spec['cases']:
            keys = list((case.get('fill') or {}).keys())
            keys += list((case.get('seed') or {}).keys())
            for k in keys:
                a = k.split(':')[0].upper().zfill(6)
                if a.startswith('FF') or a < '0E0000' or a in computed:
                    continue
                if r1[a] == 0 and r2[a] > 0:
                    places[a] += 1
                    if len(where[a]) < 3:
                        where[a].append(case['name'])
        print(f'\n{sum(places.values())} fill or seed keys in'
              f' {len(places)} V2-only addresses, worst first:')
        for a, n in sorted(places.items(), key=lambda x: -x[1])[:top]:
            print(f"  H'{a}  {n:4} cases   V1 refs {r1[a]:3}"
                  f"  V2 refs {r2[a]:3}")
            for nm in where[a]:
                print(f'          {nm}')
        return

    if list_sites:
        chosen = [a for a in occ if klass[a] == want
                  and (only is None or a in only)]
        chosen.sort(key=lambda a: (-live[a], -occ[a]))
        print(f'\n{want}, every place: {sum(occ[a] for a in chosen)} in '
              f'{len(chosen)} addresses, '
              f'{sum(live[a] for a in chosen)} of them live')
        for a in chosen:
            print(f"\n  H'{a}   V1 refs {r1[a]}  V2 refs {r2[a]}"
                  f"   ({occ[a]} places, {live[a]} live)")
            for fn, ln, islive, name in sites[a]:
                print('      %-4s %s:%-5d %s'
                      % ('live' if islive else '--', fn, ln,
                         name or '(file scope)'))
        return

    print(f'\n{want}, worst first (L = places in LIVE routines):')
    rows = [(a, live[a], occ[a]) for a in occ if klass[a] == want]
    rows = [r for r in rows if r[1] > 0] + [r for r in rows if r[1] == 0]
    for a, nlive, n in sorted(rows, key=lambda x: (-x[1], -x[2]))[:top]:
        print(f"  H'{a}  {n:3} places  L{nlive:3}   V1 refs {r1[a]:3}"
              f"  V2 refs {r2[a]:3}"
              f"   {' '.join(sorted(files[a])[:3])}")


main()
