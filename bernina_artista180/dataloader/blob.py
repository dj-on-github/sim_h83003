#!/usr/bin/env python3
"""Turn loader.bin into the literal bernina180flashtool carries, or check
the one it carries against a fresh build.

The tool is a single file on purpose: it runs on whatever is plugged into
the machine, which is not necessarily the computer with a cross compiler on
it. So the loader's bytes live in the tool rather than beside it, and this
is what keeps the two honest.
"""

import re
import sys

MARK = "LOADER = bytes.fromhex("
WIDTH = 16


def lines(data):
    out = ["LOADER = bytes.fromhex("]
    for off in range(0, len(data), WIDTH):
        row = data[off:off + WIDTH]
        out.append('    "%s"' % "".join("%02x" % b for b in row))
    out.append(")")
    return out


def carried(text):
    """The bytes the tool holds, read out of its source."""
    at = text.find(MARK)
    if at < 0:
        return None
    end = text.find("\n)", at)
    if end < 0:
        return None
    digits = "".join(re.findall(r'"([0-9a-fA-F]*)"', text[at:end]))
    return bytes.fromhex(digits)


def main(argv):
    if argv[:1] == ["--check"]:
        built = open(argv[1], "rb").read()
        have = carried(open(argv[2]).read())
        if have is None:
            print("no LOADER literal in %s" % argv[2])
            return 1
        if have != built:
            print("%s carries %d bytes and %s builds %d; they differ. "
                  "`make blob` has the new ones."
                  % (argv[2], len(have), argv[1], len(built)))
            return 1
        print("%s carries the %d bytes this source builds" % (argv[2],
                                                              len(have)))
        return 0

    print("\n".join(lines(open(argv[0], "rb").read())))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
