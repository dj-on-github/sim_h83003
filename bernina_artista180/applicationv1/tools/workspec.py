#!/usr/bin/env python3
"""routines.json with rebuiltImage pointed at a private merged image.

trace_case, whowrote and trace_writes take the rebuilt image from the spec,
not from a flag, so they all read /tmp/appv1_merged.bin -- the image a full
run is using. Running one of them against a build newer than that image
reports addresses from the wrong binary, and the symbol names come out
shifted by whatever the build moved: that happened once and the call lists
looked like unnamed addresses.

    python3 tools/workspec.py <merged image> [out.json]

Writes the copy and prints its path.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SPEC = os.path.join(HERE, 'routines.json')

img = sys.argv[1]
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(
    os.path.dirname(img), 'workspec.json')
spec = json.load(open(SPEC))
spec['rebuiltImage'] = img
with open(out, 'w') as f:
    json.dump(spec, f, indent=1)
print(out)
