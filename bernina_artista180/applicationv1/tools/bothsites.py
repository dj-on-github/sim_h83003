#!/usr/bin/env python3
"""Does V1's own code name the address, in the routine that uses it?

tools/staleaddr.py sorts every absolute address the C uses into four classes
by counting references in the two images. Three of the four are decided by
the count. The fourth is not: when V1's code and V2's both name an address,
counting says nothing about which build a given SITE in the C came from,
and the overlap is real -- H'115CBA is 11 references in V1 and 150 in V2,
H'115C86 is 19 in V1 and 1 in V2, and they are four bytes apart in the same
page. staleaddr's own header says to read the routine, and for 102 places
that is the only honest instruction it can give.

This is the reading, done mechanically. For each site -- an address X used
at a line inside C routine R -- it asks a question with a yes-or-no answer:

    does V1's listing name X anywhere inside the V1 routine R stands for?

R's V1 address comes out of its doc comment, the way tools/claimedaddr.py
reads it, and the span runs from there to the next address V1 calls or holds
as a pointer. A yes means the port did not invent the address at that site:
V1's own code for that routine uses it. A no is a question worth asking.

Because the C factors helpers out of code V1 writes inline -- and that is
half of what tools/storeaudit.py reports -- a site that fails in R is
retried in R's CALLERS, and then in theirs. selection_group_start's store to
H'115CBA is the standard example: V1 makes it inside the screen handler, so
the helper's own span does not hold it and its caller's does.

    python3 tools/bothsites.py [--class both] [--addr A,B] [--all]

Run it from the REPOSITORY ROOT: the paths are relative, and from anywhere
else the globs match nothing and every site reads as fine, which is the most
misleading thing this could say. It dies instead.

WHAT IT CANNOT SEE, all of which read as a false "not found":

  * an address V1 builds in a register -- "MOV.L #H'000E0000,ER5; ADD.L
    ER5,ER6" is a reference to H'0E0014 that the listing never spells. The
    whole H'0E0000 and H'0E4000 group is of this kind.
  * a routine whose claimed address is wrong or is another routine's, in
    which case the span is somebody else's code. claimedaddr.py and
    v2addr.py are what close that off, and both report nothing outstanding,
    so it should be rare now.
  * a span that runs long. The next-entry rule has no idea where a routine
    really ends, and a routine followed by data gets a span reaching to the
    next thing V1 calls -- too generous, so this under-reports.
  * a site at file scope -- a macro in app.h belongs to no routine at all,
    so there is nothing to look inside. Those are listed separately.

Under-reporting is the right way for a worklist to be wrong, which is why
the caller walk goes two deep rather than one.

HOW IT WAS CHECKED, because a tool that reports nothing looks the same
whether it works or not. Take a confirmed site and move the address into a
routine V1 does not use it in -- put H'115CBA where max_speed_screen's
H'57FF94 is -- and it prints

    H'115CBA  app_body.c:1031  max_speed_screen   V1 11 / V2 150

and put it back and the line goes away. Moving the address at a site to a
NEIGHBOUR instead is not a test of this: H'115CBC is in another class, so
the site leaves the list rather than failing in it, and the count drops by
one with nothing printed. Every change to the span rule was checked the
first way, because three of them were wrong:

  * "to the next address V1 calls" -- a routine's own branch targets are in
    the entry set, so the span stopped a few instructions in and fifty-two
    sites read as not-found.
  * a six-digit operand regex -- a long immediate prints with eight digits,
    so every "MOV.L #H'00115180,ER5" read as a reference to H'001151.
  * the fallback for a routine with no comment of its own -- the group
    heading alone puts panel_strip_box at H'210782, which is the routine
    AFTER it; its own inline comments alone put isr_motors_12_body at
    H'209FBE, a mid-routine arm. The minimum of the two is right for both.
"""
import collections
import glob
import os
import re
import subprocess
import sys

ROOT = 'bernina_artista180'
SRC = f'{ROOT}/applicationv1'
V1_IMAGE = f'{ROOT}/artista180_v1_flat.bin'
V2_IMAGE = f'{ROOT}/MemoryDump-SewingMachine-NMMV02.08-2026-08-26_20-18-31.bin'
V1_END, V2_END = 0x23C97C, 0x24E6AF
CODE_FROM, CODE_TO = 0x200000, 0x23C980

ADDR = re.compile(r"H'([0-9A-F]{6})")
# staleaddr counts with H'0*([0-9A-F]{5,6}) -- five digits allowed, leading
# noughts eaten. The two tools must agree on which class an address is in or
# this one is reading a different list from the one it claims to work on, so
# the counting regex here is staleaddr's, not ADDR.
COUNT = re.compile(r"H'0*([0-9A-F]{5,6})\b")
USED = re.compile(r'0x00([0-9A-F]{6})UL')
TYPES = (r'(?:static\s+|const\s+|volatile\s+|inline\s+)*'
         r'(?:void|u8|u16|u32|s8|s16|s32|int|long|short|char|float|double'
         r'|unsigned|signed)\b')
DEF = re.compile(r'^' + TYPES + r'[\w \t\*]*?\b(\w+)\s*\(')
LEAD = re.compile(r'^\s*/\*.*?\*/\s*')
KEYWORDS = {'if', 'while', 'for', 'switch', 'return', 'sizeof', 'do', 'else',
            'break', 'continue', 'case', 'default', 'goto', 'defined'}
# A routine in one of these is transcription, not work -- the same list
# tools/staleaddr.py splits its L column on.
#
# NO C CALLER is deliberately NOT here, though it is also a routine nothing
# reaches. It says the routine IS V1's, at the address claimed, WITH CASES
# OF ITS OWN -- memory_check, mem_set_long and adc_convert_polled -- so a
# wrong address in one of them is caught by its own case and reading it is
# work like any other. Unreachable and unverified are not the same thing.
DEAD = ('NO V1 ADDRESS', 'UNREACHABLE', 'NOT PLACED', 'DELETED',
        'THE ADDRESS IS NOT AN ENTRY', 'NOT A CALLABLE ENTRY')


def cache_dir():
    named = os.environ.get('APPV1_CACHE')
    if named:
        os.makedirs(named, exist_ok=True)
        return named
    out = os.path.join(SRC, '.asmcache')
    os.makedirs(out, exist_ok=True)
    return out


def disasm(image, end, path):
    """The listing, cached. Same cache staleaddr and show.py use."""
    if os.path.exists(path) and os.path.getsize(path) > 0:
        return open(path).read()
    out = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', image, '--start', '200000',
         '--end', f'{end:06X}', '--no-bytes', '--no-labels'],
        capture_output=True, text=True).stdout
    open(path, 'w').write(out)
    return out


def listing_by_address(text):
    """address -> the set of H'xxxxxx the instruction at it names."""
    out = {}
    for line in text.split('\n'):
        m = re.match(r"\s*H'([0-9A-F]{6})\s+(.*)$", line)
        if not m:
            continue
        # COUNT, not ADDR. A long immediate prints with eight digits --
        # "MOV.L #H'00115180,ER5" -- and a six-digit regex takes "001151"
        # out of it, so every MOV.L of an address read as a reference to
        # something else entirely. That alone put the whole H'23Cxxx group
        # in the not-found list, because a table address is loaded exactly
        # that way.
        out[int(m.group(1), 16)] = {a.zfill(6)
                                    for a in COUNT.findall(m.group(2))}
    return out


def v1_entries(data):
    """Every address V1 calls or holds as a four-byte pointer, sorted."""
    out = set()
    for a in range(CODE_FROM, CODE_TO):
        b = data[a]
        if b == 0x5E:
            out.add(int.from_bytes(data[a + 1:a + 4], 'big'))
        elif b == 0x5C and data[a + 1] == 0:
            disp = int.from_bytes(data[a + 2:a + 4], 'big', signed=True)
            out.add(a + 4 + disp)
        elif b == 0x55:
            disp = data[a + 1] - (256 if data[a + 1] >= 128 else 0)
            out.add(a + 2 + disp)
    for a in range(CODE_FROM, CODE_TO, 2):
        v = int.from_bytes(data[a:a + 4], 'big')
        if CODE_FROM <= v < CODE_TO:
            out.add(v)
    return sorted(a for a in out if CODE_FROM <= a < CODE_TO)


def sources():
    files = sorted(glob.glob(f'{SRC}/*.c') + glob.glob(f'{SRC}/*.h'))
    if not files:
        sys.exit('bothsites: no sources under %s/ -- run this from the '
                 'repository root, not from %s' % (SRC, os.getcwd()))
    return files


def strip_comments(text):
    """Comments blanked, line numbering kept.

    The same rule tools/staleaddr.py applies, and for the same reason: a
    doc comment that QUOTES the code it is correcting is the one thing in
    the file that is certainly not a use of the address in it. The two tools
    must agree on what a site is or this one is working on a different list
    from the one it says it is.
    """
    def blank(m):
        return re.sub(r'[^\n]', ' ', m.group(0))
    text = re.sub(r'/\*.*?\*/', blank, text, flags=re.S)
    return re.sub(r'//[^\n]*', blank, text)


def parse():
    """(routines, sites). routines: name -> {file,first,last,claim}."""
    routines, sites = {}, []
    for path in sources():
        base = os.path.basename(path)
        raw = open(path).read()
        lines = raw.split('\n')
        spans = []
        i = 0
        while i < len(lines):
            line = lines[i]
            if line and line[0] not in ' \t':
                m = DEF.match(LEAD.sub('', line))
                if m and m.group(1) not in KEYWORDS:
                    j = i
                    ok = True
                    while j < len(lines) and '{' not in lines[j]:
                        if lines[j].rstrip().endswith(';'):
                            ok = False
                            break
                        j += 1
                    if ok and j < len(lines):
                        depth, k = 0, j
                        while k < len(lines):
                            depth += lines[k].count('{') - lines[k].count('}')
                            if depth <= 0:
                                break
                            k += 1
                        name = m.group(1)
                        spans.append((i + 1, k + 1, name))
                        block = block_above(lines, i)
                        body = '\n'.join(lines[j:k + 1])
                        # A routine with no doc comment of its own often
                        # names its V1 address in an INLINE comment on its
                        # first arm, and that is a better fallback than the
                        # block above: panel_strip_box has nothing above it
                        # and cites H'210076 inside, while the block above
                        # belongs to strip_grey_memo at H'210782 -- which is
                        # AFTER it in V1 and gave a span that missed both of
                        # the H'11AEF6 stores this tool exists to check.
                        inner = '\n'.join(re.findall(r'/\*.*?\*/', body,
                                                     flags=re.S))
                        # With no comment of its own, the routine starts no
                        # later than the EARLIEST address any comment of its
                        # own or of its group names, so take the minimum.
                        # Taking the first inline one instead put
                        # isr_motors_12_body at H'209FBE -- a mid-routine
                        # arm -- and its span then began past five of the
                        # table reads this was asked about. Taking the block
                        # above instead put panel_strip_box at H'210782,
                        # which is the routine AFTER it. Neither candidate
                        # wins on its own; the smaller does.
                        own = first_code_addr(block) if block.strip() else None
                        routines[name] = {
                            'file': base, 'first': i + 1, 'last': k + 1,
                            'claim': own,
                            'inner': sorted(set(code_addrs(inner))),
                            'own': bool(block.strip()),
                            'dead': any(d in block for d in DEAD),
                            'body': body,
                        }
                        i = k + 1
                        continue
            i += 1
        # A routine with no comment of its own is under the block that
        # heads its group -- "H'209C94. ITU0: motors 1 and 2" sits above
        # phase_word and isr_motors_12_body comes after it with nothing.
        # Without this fallback fourteen of this tool's first thirty-five
        # reports were that one routine having no span at all. The same
        # block-heads-a-group shape is in tools/missedcall.py's header.
        last_claim, last_dead = None, False
        for first, _last, name in spans:
            info = routines[name]
            if info['claim'] is None:
                # No doc comment of its own: the routine starts no later
                # than the earliest address either its group's heading or
                # one of its own inline comments names, so take the
                # minimum of the two. Each on its own gets a case wrong --
                # the heading alone puts panel_strip_box at H'210782,
                # which is the routine AFTER it, and the inline addresses
                # alone put isr_motors_12_body at H'209FBE, a mid-routine
                # arm whose span begins past five of the table reads this
                # tool was asked about.
                cands = [a for a in (last_claim, *info['inner'])
                         if a is not None]
                if cands:
                    info['claim'] = min(cands)
                    info['inherited'] = True
            if info['claim'] is not None:
                last_claim = info['claim']
            if not info['own']:
                info['dead'] = info['dead'] or last_dead
            else:
                last_dead = info['dead']

        for n, line in enumerate(strip_comments(raw).split('\n'), 1):
            for a in USED.findall(line):
                if a.startswith('FF') or a < '0E0000':
                    continue
                where = ''
                for first, last, name in spans:
                    if first <= n <= last:
                        where = name
                        break
                sites.append((a, base, n, where))
    return routines, sites


def block_above(lines, defline):
    """The comment blocks immediately above a definition, and no others."""
    i, blocks = defline - 1, []
    while i >= 0:
        s = lines[i].strip()
        if s == '':
            if blocks:
                break
            i -= 1
            continue
        if s.startswith('/*') or s.startswith('*') or s.endswith('*/'):
            j = i
            while j >= 0 and '/*' not in lines[j]:
                j -= 1
            blocks.insert(0, '\n'.join(lines[max(j, 0):i + 1]))
            i = j - 1
            continue
        break
    return '\n'.join(blocks)


def code_addrs(text):
    for h in COUNT.findall(text):
        v = int(h.zfill(6), 16)
        if CODE_FROM <= v < CODE_TO:
            yield v


def first_code_addr(text):
    for v in code_addrs(text):
        return v
    return None


def span_of(claim, entries, data=None):
    """[claim, the end of the routine).

    The first rule tried here was "to the next address V1 calls", and it is
    WRONG in the direction that matters: a routine's own branch targets and
    any longword that happens to point inside it are both in the entry set,
    so the span stopped a few instructions in. needle_position_set came out
    as H'204618..H'204692 when the H'115CBA it was being asked about is at
    H'2046AA, and fifty-two sites read as "not found" for that reason alone.

    The rule now is the routine's own shape: walk forward to the first RTS
    or RTE whose NEXT instruction starts something else -- a known entry, or
    a PUSH, which is how every compiled prologue here opens. An RTS in the
    middle of a routine, which V1 has plenty of, is followed by more of the
    same routine and does not end the walk.
    """
    if claim is None:
        return None
    if data is not None:
        a, limit = claim, min(claim + 0x2000, CODE_TO)
        entryset = set(entries)
        while a < limit - 2:
            if data[a] == 0x54 and data[a + 1] == 0x70:          # RTS
                nxt = a + 2
            elif data[a] == 0x56 and data[a + 1] == 0x70:        # RTE
                nxt = a + 2
            else:
                a += 1
                continue
            if nxt in entryset or data[nxt] == 0x6D or (
                    data[nxt] == 0x01 and data[nxt + 1] == 0x00
                    and data[nxt + 2] == 0x6D):
                return (claim, nxt)
            a += 2
    for e in entries:
        if e > claim:
            return (claim, e)
    return (claim, CODE_TO)


def names_in(span, per_address, want):
    if span is None:
        return False
    lo, hi = span
    for a in range(lo, hi):
        if want in per_address.get(a, ()):
            return True
    return False


def main(argv):
    want_class = 'both'
    only = None
    for i, a in enumerate(argv):
        if a == '--class':
            want_class = argv[i + 1]
        elif a == '--addr':
            only = {x.strip().upper().lstrip("H").lstrip("'")
                    for x in argv[i + 1].split(',')}

    cache = cache_dir()
    v1 = disasm(V1_IMAGE, V1_END, f'{cache}/v1.asm')
    v2 = disasm(V2_IMAGE, V2_END, f'{cache}/v2.asm')
    r1 = collections.Counter(a.zfill(6) for a in COUNT.findall(v1))
    r2 = collections.Counter(a.zfill(6) for a in COUNT.findall(v2))

    per_address = listing_by_address(open(f'{cache}/v1_full.asm').read()
                                     if os.path.exists(f'{cache}/v1_full.asm')
                                     else v1)
    data = open(V1_IMAGE, 'rb').read()
    entries = v1_entries(data)
    routines, sites = parse()

    callers = collections.defaultdict(set)
    for name, info in routines.items():
        body = re.sub(r'/\*.*?\*/', '', info['body'], flags=re.S)
        for m in re.finditer(r'\b(\w+)\s*\(', body):
            if m.group(1) in routines and m.group(1) != name:
                callers[m.group(1)].add(name)

    def klass(a):
        if r1[a] == 0 and r2[a] > 0:
            return 'v2only'
        if r1[a] and r2[a]:
            return 'both'
        if r1[a]:
            return 'v1only'
        return 'neither'

    picked = [s for s in sites
              if klass(s[0]) == want_class
              and (only is None or s[0] in only)]

    found, viacaller, notfound, scopeless, dead = [], [], [], [], []
    for a, base, line, where in picked:
        want = a
        if not where:
            scopeless.append((a, base, line))
            continue
        info = routines.get(where)
        if info is not None and info.get('dead'):
            dead.append((a, base, line, where))
            continue
        if names_in(span_of(info and info['claim'], entries, data),
                    per_address, want):
            found.append((a, base, line, where, where))
            continue
        hit = None
        for up in sorted(callers.get(where, ())):
            if names_in(span_of(routines[up]['claim'], entries, data),
                        per_address, want):
                hit = up
                break
            for up2 in sorted(callers.get(up, ())):
                if names_in(span_of(routines[up2]['claim'], entries, data),
                            per_address, want):
                    hit = '%s <- %s' % (up, up2)
                    break
            if hit:
                break
        if hit:
            viacaller.append((a, base, line, where, hit))
        else:
            notfound.append((a, base, line, where))

    print('%s: %d sites' % (want_class, len(picked)))
    print('   V1 names the address in the routine itself   %d' % len(found))
    print('   ... or in a caller, one or two deep          %d' % len(viacaller))
    print('   not found anywhere -- READ THESE             %d' % len(notfound))
    print('   at file scope, no routine to look inside     %d' % len(scopeless))
    print('   in a routine the build cannot reach           %d' % len(dead))

    if notfound:
        print('\nnot found:')
        for a, base, line, where in notfound:
            print("   H'%s  %s:%-5d %-28s  V1 %d / V2 %d"
                  % (a, base, line, where, r1[a], r2[a]))
    if scopeless:
        print('\nat file scope:')
        for a, base, line in scopeless:
            print("   H'%s  %s:%-5d   V1 %d / V2 %d"
                  % (a, base, line, r1[a], r2[a]))
    if '--all' in argv and dead:
        print('\nin transcription, not work:')
        for a, base, line, where in dead:
            print("   H'%s  %s:%-5d %s" % (a, base, line, where))
    if '--all' in argv:
        print('\nfound in a caller rather than the routine:')
        for a, base, line, where, hit in viacaller:
            print("   H'%s  %s:%-5d %-28s  via %s"
                  % (a, base, line, where, hit))


if __name__ == '__main__':
    main(sys.argv[1:])
