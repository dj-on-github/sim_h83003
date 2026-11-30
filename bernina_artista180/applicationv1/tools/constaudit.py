#!/usr/bin/env python3
"""Which byte constants a routine uses, V1's code against the C's text.

The two differences this session found by reading one arm at a time are
both of this shape: speed_scale capping at H'96 where V1 caps at H'7D, and
sensor_a_alarm passing nought to message_beep where V1 passes four. Neither
shows up in the store audit -- the address is right and only the number is
wrong -- and neither shows up in a run until a case reaches that one arm
with the right state.

So: collect the immediate byte constants V1's routine uses, collect the
numeric literals the C's body uses, and report the ones V1 has that the C
has not. That is the direction that matters; the C having extra constants
is usually a loop bound or a shift the compiler spelled out.

  python3 tools/constaudit.py [--max N] [--walk N] [--name NAME]

  --max N     report routines with at most N missing constants (default 3)
  --walk N    skip routines whose flow walk is over N instructions
  --name NAME just this routine, with both sets printed in full

WHAT IT CANNOT SEE, and all of these show up as a false report:

  * a constant the C writes in another base -- 10, 0x0A and '\\n' are the
    same number, and the C's decimal loop bounds are V1's hex ones.
    Numbers under H'10 are therefore left out of the comparison entirely.
  * a bit number. BSET #3 is H'08 in the C and 3 in V1's operand; the bit
    instructions are read as the mask they set, which is right for the C
    and wrong for anything that works on the operand itself.
  * a constant the C reaches through a macro or a table -- KEY_CLR is
    H'7C, cap_alt[] is eight numbers -- which the scan does find in the
    text, so a routine whose constants are all in tables reads as clean
    whether it is or not.
  * a constant that is part of an address. Both sides are filtered to
    bytes, so H'115C84 does not contribute H'84, but a V1 ADD.W #H'FF8B
    does contribute H'8B.
  * a constant that arrives as an ARGUMENT. foot_ramp_one's H'A9, H'AA and
    H'10 are in foot_ramp, which passes them; V1 writes the helper out
    inline at both call sites with the immediates in place, so the audit
    compares a body that has them against a C function that does not. The
    callee direction IS followed -- one level down -- but not this one.
  * a routine the C split into a helper and a wrapper where V1 writes both
    out together: stitch_stop_ask is three stores and stitch_stop_ask_full
    is those three plus the H'20, H'80 and H'10 the audit reports.
  * a constant V1 builds by ADDITION from another one. module_strip_scroll
    is the clearest: the C has the strip's bounds as H'2F, H'EA, H'9E and
    H'C1, and H'230578 writes H'2F and H'9E and then ADDs H'BB and H'23 to
    reach the other two, so the two deltas read as missing. Any pair of
    bounds the original keeps as base-and-span does this.
  * a stride or a count the C never spells out at all: the H'12 slot
    stride reaches the C through PAT_B, which this does follow, but
    module_name_digits and module_stop_send build the same index by hand
    and the compiler folds it, and a key table's length -- picture_choice's
    H'18, service_dispatch's H'56 -- is a switch in the C and a loop
    counter in V1.
  * the SAME number used for two different things, which hides a swap:
    V1's H'7D-then-H'96 pair would have read as clean if the port had
    written H'7D in both places instead of H'96.

WHERE IT STANDS: sixteen reports, every one read and every one false. They
are listed here because the point of a static audit is that today's list
can be compared with the last one, and a list nobody has been through is
not a list:

    H'12 x7   pattern_attr_bit3, module_name_digits, module_stop_send,
              module_sew_sequence, module_cursor_blink,
              module_fetch_sequence -- the H'12 slot stride, built by hand
              and folded by the compiler, which is the fifth bullet above.
    H'40      sci0_module_init. BCLR #6,@H'FFFFB4:8, and the C writes it as
              inline asm with a bare 6 -- a bit number, the second bullet,
              and the asm form hides it twice over.
    H'C8      module_wait_reset. The test is module_wait_pass's, at
              app_modmath.c:1534, and V1 has the two in one routine.
    H'AA      goto_number_screen. The comment there already says it: the
              test on H'57FF80 chooses between two arms that are the same
              instructions, which the compiler duplicated, so the C has
              neither the test nor its constant.
    H'22      embroidery_service. The second half of module_link_quiet's
              six-part gate -- AND.B #H'22 at H'22BB4E and H'22BDF4 --
              which V1 inlines and the C calls.
    (H'28)    panel_bit was the seventeenth and no longer reports, because
              its claim was never its own: the block heading the
              panel-switch family belongs to panel_switch, so V1's
              dispatcher at H'211202 was being compared against four
              instructions, and H'28 is that dispatcher's H'14 table
              entries at H'211240 counted in bytes. The routine carries NO
              V1 ADDRESS now -- V1 writes each key arm out inline -- and
              the comparison has nothing to compare.
    H'10 H'20 module_state_readout. V1 tests the bits of H'110C8A one at a
              time with BTST and the C folds the lot into one mask,
              H'FEFF -- bits 4 and 5 are the two reported.
    H'23 H'BB module_strip_scroll, the base-and-span case the bullets above
              use as their example.
    H'10 H'B4 sew_params_scale_for_mode, and its comment says it: five
              instructions whose three ways out all land on the same one.
    H'20 H'80 sew_row, and H'10/H'20/H'80 for stitch_stop_ask -- the
              split-helper case. V1's H'201384 is the whole of
              sew_param_a_default_restore, which the C has as three
              functions.
    H'10 H'A9 H'AA   foot_ramp_one, the argument case, named in the bullets
              above.

One more was there until the CLIT regex was fixed:
stitch_variants_build's H'14, which the C had as 0x14UL -- see the note on
the regex.
"""
import collections
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import storeaudit as SA              # noqa: E402  (the listing and the walk)

IMM = re.compile(r"#H'([0-9A-F]{2})(?:,|$)")
BIT = re.compile(r"^(BSET|BCLR|BTST|BLD|BST|BNOT)\s+#(\d)")


def v1_consts(entry, limit=4000):
    out = collections.Counter()
    for a in SA.walk(entry, limit):
        mn, op = SA.INSNS.get(a, ('', ''))
        m = BIT.match(mn + ' ' + op)
        if m:
            # The bit number alone; the caller treats 1<<n and 1<<(n+8) as
            # the same report, because a BSET on the HIGH half of a word
            # register is the C's 1<<(n+8) -- H'22E88A's BSET #5,R6H is
            # REG16(...) |= 0x2000.
            out[1 << int(m.group(2))] += 1
            continue
        for v in IMM.findall(op):
            out[int(v, 16)] += 1
    return out


# Up to four hex digits, because the C writes H'12 as 0x0012 wherever it
# is a stride or a screen number -- with two digits only, every routine
# that walks a table read as missing its stride.
#
# The [UuLl]* is not decoration. "\b" after the digits does not match before
# the U of 0x14UL, because U is a word character, so every constant written
# with a suffix was invisible on the C side -- and this tree writes offsets
# that way whenever they are added to an address. stitch_variants_build's
# H'14 was reported as missing while the C had 0x14UL in it twice.
CLIT = re.compile(r'0[xX]([0-9A-Fa-f]{1,4})[UuLl]*\b'
                  r'|(?<![\w.])(\d{1,5})[UuLl]*(?![\w.])')

# A macro is a constant too: HITBOX_STRIDE is H'12 and ITEM_STRIDE H'18,
# and without these every routine that walks a table reads as missing its
# stride.
MACDEF = re.compile(r'^#define\s+(\w+)\s+(?:\(\s*)?'
                    r'(0[xX][0-9A-Fa-f]{1,4}|\d{1,5})[UuLl]*\b')
MACVAL = {}
# Function-like macros too, by their text: PAT_B(off) carries the H'12
# stride and PAT_A the H'0C one, and without them every routine that reads
# a slot field reads as missing its stride.
FUNCMAC = {}
import glob as _glob
for _h in (['app.h', 'app_keys.h', '../bootrom/h8_3003.h']
           + [os.path.basename(_x) for _x in
              _glob.glob(os.path.join(HERE, '..', 'app_*.c'))]):
    try:
        for _l in open(os.path.join(HERE, '..', _h)):
            _fm = re.match(r'^#define\s+(\w+)\(', _l)
            if _fm:
                FUNCMAC[_fm.group(1)] = _l
            _m = MACDEF.match(_l)
            if _m:
                _v = _m.group(2)
                MACVAL[_m.group(1)] = int(_v, 16) if _v.lower().startswith('0x') \
                    else int(_v)
    except OSError:
        pass

# A macro defined as other macros OR'd together -- SSR_RX_ERRORS is
# (SSR_ORER | SSR_FER | SSR_PER), which is H'38 -- read as no constant at
# all, and link_bridge_pass's H'38 was reported as missing for it. Resolved
# here by substitution, a few rounds deep, which is enough for the ones
# this tree has.
_COMPOSED = {}
for _h in (['app.h', 'app_keys.h', '../bootrom/h8_3003.h']
           + [os.path.basename(_x) for _x in
              _glob.glob(os.path.join(HERE, '..', 'app_*.c'))]):
    try:
        for _l in open(os.path.join(HERE, '..', _h)):
            _m = re.match(r'^#define\s+(\w+)\s+\(([^()]*[|+][^()]*)\)\s*$', _l)
            if _m and _m.group(1) not in MACVAL:
                _COMPOSED[_m.group(1)] = _m.group(2)
    except OSError:
        pass
for _round in range(4):
    for _name, _expr in list(_COMPOSED.items()):
        _e = _expr
        for _w in set(re.findall(r'[A-Za-z_]\w*', _e)):
            if _w in MACVAL:
                _e = re.sub(r'\b%s\b' % re.escape(_w), str(MACVAL[_w]), _e)
        if not re.search(r'[A-Za-z_]', _e):
            try:
                MACVAL[_name] = int(eval(_e, {'__builtins__': {}}, {}))
                del _COMPOSED[_name]
            except Exception:
                del _COMPOSED[_name]


# Every byte-sized literal in a macro's DEFINITION, whatever shape the
# definition has. STITCH_ALT_MODE is (REG8(0x00115D95UL) & 0x40), so the
# H'40 the original masks with reaches the C only through the macro's text;
# without this, sew_params_to_working read as missing it. The address in
# the same line contributes nothing, because anything over H'FFFF is
# dropped below.
MACLITS = {}
for _h in (['app.h', 'app_keys.h', '../bootrom/h8_3003.h']
           + [os.path.basename(_x) for _x in
              _glob.glob(os.path.join(HERE, '..', 'app_*.c'))]):
    try:
        for _l in open(os.path.join(HERE, '..', _h)):
            _m = re.match(r'^#define\s+(\w+)(?:\([^)]*\))?\s+(.+)$', _l)
            if not _m:
                continue
            _vals = set()
            for _x in re.finditer(r'0[xX]([0-9A-Fa-f]{1,4})\b|\b(\d{1,5})\b',
                                  _m.group(2)):
                _v = int(_x.group(1), 16) if _x.group(1) else int(_x.group(2))
                if 0 <= _v <= 0xFFFF:
                    _vals.add(_v)
            if _vals:
                MACLITS.setdefault(_m.group(1), set()).update(_vals)
    except OSError:
        pass


def c_consts(body):
    out = collections.Counter()
    # the comment blocks inside a body would otherwise contribute every
    # address and figure anyone wrote down
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    body = re.sub(r'//[^\n]*', '', body)
    for m in CLIT.finditer(body):
        v = int(m.group(1), 16) if m.group(1) else int(m.group(2))
        if 0 <= v <= 0xFFFF:
            out[v & 0xFF] += 1
            out[(v >> 8) & 0xFF] += 1   # H'4B00 is V1's MOV.B #H'4B
            out[v] += 1
    # a complement is the same constant: ~0x20 is how the C spells BCLR #5
    for m in re.finditer(r'~\s*0[xX]([0-9A-Fa-f]{1,2})\b', body):
        out[int(m.group(1), 16)] += 1
    for m in re.finditer(r'\b([A-Z][A-Z0-9_]{2,})\b', body):
        v = MACVAL.get(m.group(1))
        if v is not None and 0 <= v <= 0xFFFF:
            out[v & 0xFF] += 1
            out[(v >> 8) & 0xFF] += 1
            out[v] += 1
        for v in MACLITS.get(m.group(1), ()):
            out[v & 0xFF] += 1
            out[(v >> 8) & 0xFF] += 1
            out[v] += 1
        t = FUNCMAC.get(m.group(1))
        if t:
            for mm in re.finditer(r'0[xX]([0-9A-Fa-f]{1,4})\b', t):
                k = int(mm.group(1), 16)
                out[k & 0xFF] += 1
                out[(k >> 8) & 0xFF] += 1
    return out


def with_callees(f, bodies):
    """The routine's own literals plus those of the C functions it calls.

    V1's walk follows BSR and JSR, so a constant inside a callee counts as
    the caller's -- module_link_quiet's H'21 and H'22 masks turned up in
    every one of the twenty-odd routines that call it, and the H'12 stride
    in every one that walks the slot table. One level is enough to clear
    both."""
    out = c_consts(f['body'])
    for name in set(re.findall(r'\b(\w+)\s*\(', f['body'])):
        b = bodies.get(name)
        if b is not None and name != f['name']:
            out.update(c_consts(b))
    return out


def main(argv):
    most, walk_limit, only = 3, 400, None
    for i, a in enumerate(argv):
        if a == '--max':
            most = int(argv[i + 1])
        elif a == '--walk':
            walk_limit = int(argv[i + 1])
        elif a == '--name':
            only = argv[i + 1]

    calls = set()
    for a, (mn, op) in SA.INSNS.items():
        if mn in ('JSR', 'BSR'):
            m = SA.TGT.search(op)
            if m:
                calls.add(int(m.group(1), 16))

    rows = []
    funcs = SA.functions()
    bodies = {g['name']: g['body'] for g in funcs}
    for f in funcs:
        if not f['addr']:
            continue
        if only and f['name'] != only:
            continue
        a = int(f['addr'], 16)
        if not (SA.CODE_FROM <= a < SA.CODE_TO):
            continue
        if not only and a not in calls:
            continue
        if not only and len(SA.walk(a)) > walk_limit:
            continue
        v1, c = v1_consts(a), with_callees(f, bodies)
        # Below H'10 everything collides with a loop bound or a bit number,
        # and H'FF is every mask's complement.
        def seen(k):
            if c[k]:
                return True
            # 1<<(n+8): the same bit on the high half of a word
            # the two's complement: V1's ADD.B #H'FC is the C's "- 4",
            # and its #H'E7 is "+ -25"
            if c[(0x100 - k) & 0xFF]:
                return True
            if k and (k & (k - 1)) == 0:
                for m in re.finditer(r'0[xX]([0-9A-Fa-f]{1,4})\b', f['body']):
                    if int(m.group(1), 16) == k << 8:
                        return True
            return False

        missing = sorted(k for k in v1
                         if 0x10 <= k < 0xFF and not seen(k))
        if only:
            print(f"{f['name']}  H'{f['addr']}  {f['file']}:{f['line']}")
            print('  V1:', ' '.join("H'%02X" % k for k in sorted(v1)))
            print('  C :', ' '.join("H'%02X" % k for k in sorted(c)))
            print('  V1 has, the C has not:',
                  ' '.join("H'%02X" % k for k in missing) or '(none)')
            return 0
        if missing and len(missing) <= most:
            rows.append((f, missing))

    print('%d routines use a byte constant V1 has and the C has not' % len(rows))
    print('(read every one: the header lists the five kinds of false report)\n')
    for f, missing in sorted(rows, key=lambda r: len(r[1])):
        print("  %-30s %s:%-5d  %s"
              % (f['name'], f['file'], f['line'],
                 ' '.join("H'%02X" % k for k in missing)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
