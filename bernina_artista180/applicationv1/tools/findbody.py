#!/usr/bin/env python3
"""Where a C routine's body lives in V1, scored on the constants it names.

The alignment pairs routines by instruction shape, which is why it hands a
neighbour's address over when V1's routine is much smaller than V2's or has
been dropped altogether. Sixteen addresses in routines.json carry two
different symbols' cases for that reason, and at most one of the two can be
right.

This scores from the other end. A routine's constants -- the RAM and ROM
addresses it names and the immediates it compares against -- survive the
port even when its shape does not, because they are what the routine is
about. So: take the hex numbers out of the C body, take the hex numbers out
of every window of V1's disassembly, and report the windows that share the
most.

    python3 tools/findbody.py module_pause_toggle
    python3 tools/findbody.py help_page_draw --top 20

A high score is evidence, not proof: read the window before believing it.
Two routines that work on the same block of RAM score alike, and a routine
V1 has not got scores like its nearest neighbour. The three questions that
settle it are the ones in analysis/inherited_from_v2.md: does the original
at that address do what the C does, does something call it from where the C
is called, and is there an immediate only this routine would write.
"""

import re
import subprocess
import sys

IMAGE = 'bernina_artista180/artista180_v1_flat.bin'
CODE_LO, CODE_HI = 0x200000, 0x23C97C
SOURCES = ('app_boot.c', 'app_body.c', 'app_flash.c', 'app_hitbox.c',
           'app_isr.c', 'app_modmath.c', 'app_module.c', 'app_motor.c',
           'app_panel.c', 'app_press.c', 'app_queue.c', 'app_queuerec.c',
           'app_sci.c', 'app_screen.c', 'app_service.c', 'app_sew.c',
           'app_stitch.c')
ROOT = 'bernina_artista180/applicationv1/'


def c_body(name):
    """The text of one C function, from its definition to its closing brace."""
    pat = re.compile(r'^[A-Za-z_][\w \t*]*\b' + re.escape(name) + r'\s*\(')
    for src in SOURCES:
        try:
            lines = open(ROOT + src).read().splitlines()
        except FileNotFoundError:
            continue
        for i, l in enumerate(lines):
            if not pat.match(l) or l.rstrip().endswith(';'):
                continue
            out = []
            for j in range(i, min(i + 400, len(lines))):
                out.append(lines[j])
                if lines[j] == '}':
                    return src, '\n'.join(out)
    return None, None


def constants(text):
    """The hex numbers in a piece of text, as integers, two digits or more."""
    out = set()
    for m in re.finditer(r"0x([0-9A-Fa-f]{2,8})U?L?", text):
        out.add(int(m.group(1), 16))
    for m in re.finditer(r"H'([0-9A-F]{2,8})", text):
        out.add(int(m.group(1), 16))
    return out


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    name = sys.argv[1]
    top = 12
    if '--top' in sys.argv:
        top = int(sys.argv[sys.argv.index('--top') + 1])

    src, body = c_body(name)
    if body is None:
        print(f'no C definition of {name} found')
        return
    want = {c for c in constants(body) if c > 0xFF}
    print(f'{name} is in {src}; {len(want)} constants above H\'FF')
    print('   ' + ' '.join("H'%X" % c for c in sorted(want)))

    r = subprocess.run(
        ['dart', 'run', 'tool/disasm.dart', IMAGE,
         '--start', '%06X' % CODE_LO, '--end', '%06X' % CODE_HI, '--no-bytes'],
        capture_output=True, text=True)
    rows = []
    for l in r.stdout.splitlines():
        m = re.match(r"  H'([0-9A-F]{6})  (.*)", l)
        if m:
            rows.append((int(m.group(1), 16), constants(m.group(2))))

    # A window is the instructions of one plausible routine: step a quarter
    # of the window at a time so a routine cannot fall across two edges.
    size = max(24, min(240, len(body.splitlines()) * 3))
    step = max(4, size // 4)
    scored = []
    for i in range(0, len(rows), step):
        win = rows[i:i + size]
        if not win:
            break
        have = set()
        for _, cs in win:
            have |= cs
        hit = want & have
        if hit:
            scored.append((len(hit), win[0][0], win[-1][0], hit))
    scored.sort(key=lambda t: (-t[0], t[1]))

    print(f'\nwindows of {size} instructions, best {top}:')
    seen = []
    for n, lo, hi, hit in scored:
        if any(abs(lo - s) < size for s in seen):
            continue
        seen.append(lo)
        print(f"  {n:3d} of {len(want)}   H'{lo:06X}-H'{hi:06X}   "
              + ' '.join("H'%X" % c for c in sorted(hit))[:90])
        if len(seen) >= top:
            break


if __name__ == '__main__':
    main()
