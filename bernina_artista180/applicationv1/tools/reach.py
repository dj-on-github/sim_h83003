#!/usr/bin/env python3
"""Every UNREACHABLE claim in the C, checked against the C's own call graph.

"UNREACHABLE in this build, and kept only as transcription" is the note
this tree puts on a routine nothing can get to, and by now some two hundred
routines carry it. Each one was argued in prose, one at a time, and prose
does not get re-checked when a call site comes back -- which is exactly how
the port's other claims have gone wrong. A routine that is called again
after its note was written keeps the note, and the note then reads as a
reason not to look at it.

This takes the other end: build the call graph out of the sources, walk it
from the firmware's real entries, and ask whether the two answers agree.

    reachable, yet the comment says UNREACHABLE    the note is stale, or
                                                   the new caller is wrong
    not reachable, and the comment says nothing    an unnoted dead routine

The entries are the only thing here that is a judgement, and they are the
ones the machine has: cold_start (reset), app_init and alt_entry (the two
the vector table publishes), rom_delay (the boot ROM calls it) and every
isr_*. Everything else a working machine runs, it runs through one of
those. A routine named by a comparison case is NOT an entry: a case can
call anything, so counting cases as entries would make every routine with
a case reachable and answer nothing.

    python3 tools/reach.py [--all] [--family RE]

--all lists every unreachable routine, noted or not. --family restricts the
report to names matching a regular expression, which is how the module link
family was checked: `--family '^(module_|link_|rx_|tx_)'`.

Two things that have to be right or the answer is quietly wrong, both
learned by getting them wrong here first:

  * a definition may sit on one line behind a comment --
    `/* H'236812 */ void module_hoop_up(void) { module_hoop_nudge(...); }`
    is how the eight hoop-direction wrappers are written. A parser that
    wants the line to START with the return type misses all eight, their
    bodies are never scanned, and module_hoop_nudge reads as called by
    nobody. It was the tool's only false report and it looked exactly like
    a finding.
  * the comment block is the one IMMEDIATELY above the definition, read
    upwards and stopping at the first blank line that follows a block.
    Reading a fixed number of lines back picks up the note belonging to the
    routine before, which is the bug tools/claimedaddr.py had: it reported
    a clean sweep because every routine inherited its neighbour's note.
"""
import os
import re
import sys

TYPES = (r'(?:static\s+|const\s+|volatile\s+|inline\s+)*'
         r'(?:void|u8|u16|u32|s8|s16|s32|int|long|short|char|float|double'
         r'|unsigned|signed)\b')
DEF = re.compile(r'^' + TYPES + r'[\w \t\*]*?\b(\w+)\s*\(')
LEAD = re.compile(r'^\s*/\*.*?\*/\s*')
KEYWORDS = {'if', 'while', 'for', 'switch', 'return', 'sizeof', 'do', 'else',
            'break', 'continue', 'case', 'default', 'goto', 'defined'}

# The notes that answer "why does nothing reach this". NO C CALLER is this
# tool's own, and it says the one thing the others do not: the routine IS
# V1's, at the address claimed, with cases of its own -- and nothing in the C
# calls it because V1's way in is not a call the C has. memory_check is
# reached from the reset path, mem_set_long by a fall-through from the word
# entry, and adc_convert_polled by nothing in either build.
PHRASES = ('UNREACHABLE', 'NOT PLACED', 'NOT AN ENTRY', 'NO V1 ADDRESS',
           'NOT ENTERED BY ANY CASE', 'ADDRESS IS RIGHT', 'NOT IN THIS BUILD',
           'NO C CALLER')

ENTRIES = {'cold_start', 'app_init', 'alt_entry', 'rom_delay', 'main'}


def definitions(here):
    """name -> (file, line, body). Bodies are brace-matched, not guessed."""
    out = {}
    for name in sorted(os.listdir(here)):
        if not name.endswith('.c'):
            continue
        lines = open(os.path.join(here, name)).read().split('\n')
        i = 0
        while i < len(lines):
            line = lines[i]
            if not line or line[0] in ' \t':
                i += 1
                continue
            m = DEF.match(LEAD.sub('', line))
            if not m or m.group(1) in KEYWORDS:
                i += 1
                continue
            j = i
            while j < len(lines) and '{' not in lines[j]:
                if lines[j].rstrip().endswith(';'):
                    j = -1
                    break
                j += 1
            if j < 0 or j >= len(lines):
                i += 1
                continue
            depth, k, body = 0, j, []
            while k < len(lines):
                depth += lines[k].count('{') - lines[k].count('}')
                body.append(lines[k])
                if depth <= 0:
                    break
                k += 1
            out[m.group(1)] = (name, i + 1, '\n'.join(body))
            i = k + 1
    return out


def graph(defs):
    names = set(defs)
    calls = {n: set() for n in names}
    for n, (_f, _l, body) in defs.items():
        text = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
        text = re.sub(r'//[^\n]*', '', text)
        text = re.sub(r'"(?:[^"\\]|\\.)*"', '""', text)
        for m in re.finditer(r'\b(\w+)\s*\(', text):
            if m.group(1) in names and m.group(1) != n:
                calls[n].add(m.group(1))
    callers = {n: set() for n in names}
    for n, cs in calls.items():
        for c in cs:
            callers[c].add(n)
    return calls, callers


def note(here, defs, name):
    """The comment blocks immediately above the definition, and no others."""
    f, ln, _body = defs[name]
    lines = open(os.path.join(here, f)).read().split('\n')
    i, out = ln - 2, []
    while i >= 0:
        s = lines[i].strip()
        if s == '':
            if out:
                break
            i -= 1
            continue
        if s.startswith('/*') or s.startswith('*') or s.endswith('*/'):
            j = i
            while j >= 0 and '/*' not in lines[j]:
                j -= 1
            out.insert(0, '\n'.join(lines[max(j, 0):i + 1]))
            i = j - 1
            continue
        break
    return '\n'.join(out)


def main(argv):
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    defs = definitions(here)
    if not defs:
        sys.exit('reach: no .c files under %s' % here)
    calls, callers = graph(defs)

    roots = (ENTRIES | {n for n in defs if n.startswith('isr_')}) & set(defs)
    seen, stack = set(), sorted(roots)
    while stack:
        n = stack.pop()
        if n in seen:
            continue
        seen.add(n)
        stack.extend(calls.get(n, ()))

    want = re.compile(argv[argv.index('--family') + 1]) if '--family' in argv \
        else None
    pick = [n for n in sorted(defs) if want is None or want.search(n)]

    print('%d routines, %d reachable from the entries, %d not'
          % (len(defs), len(seen & set(defs)), len(defs) - len(seen)))
    if want is not None:
        print('   of the %d matching, %d reachable'
              % (len(pick), sum(1 for n in pick if n in seen)))

    stale = [n for n in pick if n in seen and 'UNREACHABLE' in note(here, defs, n)]
    print('\nreachable, yet the comment says UNREACHABLE: %d' % len(stale))
    for n in stale:
        print('   %-30s %s:%d  called by %s'
              % (n, defs[n][0], defs[n][1], ', '.join(sorted(callers[n]))))

    quiet = [n for n in pick
             if n not in seen
             and not any(p in note(here, defs, n) for p in PHRASES)]
    print('\nnot reachable, and the comment says nothing: %d' % len(quiet))
    for n in quiet:
        print('   %-30s %s:%d  callers %s'
              % (n, defs[n][0], defs[n][1],
                 ', '.join(sorted(callers[n])) or 'none'))

    if '--all' in argv:
        print('\nevery unreachable routine:')
        for n in pick:
            if n in seen:
                continue
            tags = [p for p in PHRASES if p in note(here, defs, n)]
            print('   %-30s %s:%-6d %s'
                  % (n, defs[n][0], defs[n][1], ', '.join(tags) or '--'))


if __name__ == '__main__':
    main(sys.argv[1:])
