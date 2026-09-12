#!/usr/bin/env python3
"""Fail the build if the reconstruction overlaps a routine it calls natively.

An unrebuilt routine reached through an app_native.h thunk is reached by its
ORIGINAL address. If the rebuilt image covers that address, the call still
happens, lands in the reconstruction's own code, and runs whatever routine is
there -- silently, and reading like anything but what it is.

That used to happen constantly, because the code was linked at H'2004B8 and
grew upwards over the original's own routines. It cost a long session to find
once (H'20068C, overrun by _interrupt_controller_init, so "call the divide"
ran the chip bring-up), and eight more were doing it unnoticed in
main_dispatch. The code is now linked at H'231000, in erased flash above the
application, where there is nothing to overrun -- so this check should stay
quiet forever. It is kept because "should" is doing a lot of work in that
sentence: it is what would catch the layout regressing.

Usage: check_native.py <app_code.bin> <source...>
"""
import re
import sys

CODE_BASE = 0x231000    # app.ld: where the reconstructed C is linked
CODE_LIMIT = 0x270000   # app.ld: extended past the H'250000 erased-flash end
                        # into space a later, larger flash carries as erased;
                        # the comparison suite proves the overwrite is safe
WARN_FREE = 0x2000      # warn when this little headroom is left

# nat0(0x20022A), nat_a(0x213BA0, ...), nat_al(0x20C038, ...) and friends.
CALL = re.compile(r"\bnat[0-9A-Za-z_]*\(\s*(0x[0-9A-Fa-f]+)")


def main(argv):
    if len(argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2

    with open(argv[1], "rb") as fh:
        size = len(fh.read())
    end = CODE_BASE + size

    targets = {}
    for path in argv[2:]:
        with open(path) as fh:
            for n, line in enumerate(fh, 1):
                if line.lstrip().startswith("*"):
                    continue            # a comment quoting an address
                for m in CALL.finditer(line):
                    targets.setdefault(int(m.group(1), 16), []).append(
                        "%s:%d" % (path, n))

    bad = [a for a in sorted(targets) if CODE_BASE <= a < end]

    if bad:
        print("check_native: the rebuilt code is H'%06X-H'%06X, and these "
              "routines are called natively INSIDE it:" % (CODE_BASE, end - 1),
              file=sys.stderr)
        for addr in bad:
            print("    H'%06X  called from %s"
                  % (addr, ", ".join(targets[addr])), file=sys.stderr)
        print("Those calls do not reach the original -- the reconstruction's "
              "own code is at those addresses now. Reconstruct each routine "
              "instead of calling it.", file=sys.stderr)
        return 1

    if end > CODE_LIMIT:
        print("check_native: the rebuilt code reaches H'%06X, past the end of "
              "the erased flash at H'%06X" % (end - 1, CODE_LIMIT),
              file=sys.stderr)
        return 1

    if CODE_LIMIT - end < WARN_FREE:
        print("check_native: WARNING only %d bytes of erased flash left above "
              "the image (ends H'%06X, limit H'%06X)"
              % (CODE_LIMIT - end, end - 1, CODE_LIMIT), file=sys.stderr)

    print("check_native: %d native call targets, none inside the image "
          "(H'%06X-H'%06X, %d bytes of headroom)"
          % (len(targets), CODE_BASE, end - 1, CODE_LIMIT - end))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
