#!/usr/bin/env python3
"""The recording stub that stands in for H'228A9C, the one-step driver.

Imported by gen_move_cases.py and gen_frame_cases.py. It lives in its own
module for the reason the flash drivers' stub does (casestub.py): a stub
copied into two generators is a stub that rots in one of them.
"""
# ---- the recording stub for H'228A9C ---------------------------------
#
# H'228A9C -- take one step -- ends up in H'21D7A0, the design-buffer
# writer, which calls the boot ROM's serial service at H'20022A. Seeding
# both SSRs clear gets the first few calls through it, but by the fourth the
# link's state has moved on and H'20022A never comes back: eight hundred
# million steps later neither side has returned. That is the ORIGINAL doing
# it, not the reconstruction -- both sides hang in the same place -- so the
# cases replace the driver on both images with a stub that records what it
# was handed and returns.
#
#   H'05EF10 word  how many times it was called
#   H'05EF12 long  the sum of the ER6 argument (the y half beside the x step)
#   H'05EF16 word  the sum of the first stacked word (the y step)
#   H'05EF18 word  the sum of the second stacked word (the "not last" flag)
#   H'05EF1A long  the last ER6
#   H'05EF1E word  the last y step
#   H'05EF20 word  the last flag
#
# Sums plus a count plus the last values do not pin down the ORDER of a run
# of steps -- a reconstruction that emitted the same multiset in a different
# order would pass. What they do pin down is every value, how many there
# were, and which one was last, which is what the accumulator arithmetic
# decides.
#
# The stub goes at H'228A9C itself, not at a caller: a stub at the nearest
# caller stops covering the code once that caller is rebuilt.
STUB = [
    0x01, 0x00, 0x6D, 0xF6,                          # PUSH.L ER6
    0x01, 0x00, 0x6D, 0xF5,                          # PUSH.L ER5
    0x6B, 0x25, 0x00, 0x05, 0xEF, 0x10,              # MOV.W @H'05EF10,R5
    0x0B, 0x55,                                      # INC.W #1,R5
    0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x10,              # MOV.W R5,@H'05EF10
    0x01, 0x00, 0x6B, 0x25, 0x00, 0x05, 0xEF, 0x12,  # MOV.L @H'05EF12,ER5
    0x0A, 0xE5,                                      # ADD.L ER6,ER5
    0x01, 0x00, 0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x12,  # MOV.L ER5,@H'05EF12
    0x01, 0x00, 0x6B, 0xA6, 0x00, 0x05, 0xEF, 0x1A,  # MOV.L ER6,@H'05EF1A
    0x6F, 0x75, 0x00, 0x0C,                          # MOV.W @(H'0C,ER7),R5
    0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x1E,              # MOV.W R5,@H'05EF1E
    0x6B, 0x26, 0x00, 0x05, 0xEF, 0x16,              # MOV.W @H'05EF16,R6
    0x09, 0x56,                                      # ADD.W R5,R6
    0x6B, 0xA6, 0x00, 0x05, 0xEF, 0x16,              # MOV.W R6,@H'05EF16
    0x6F, 0x75, 0x00, 0x0E,                          # MOV.W @(H'0E,ER7),R5
    0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x20,              # MOV.W R5,@H'05EF20
    0x6B, 0x26, 0x00, 0x05, 0xEF, 0x18,              # MOV.W @H'05EF18,R6
    0x09, 0x56,                                      # ADD.W R5,R6
    0x6B, 0xA6, 0x00, 0x05, 0xEF, 0x18,              # MOV.W R6,@H'05EF18
    0x01, 0x00, 0x6D, 0x75,                          # POP.L ER5
    0x01, 0x00, 0x6D, 0x76,                          # POP.L ER6
    0x54, 0x70,                                      # RTS
]


def seed_into(b, at=0x228A9C):
    """Lay the recorder over H'228A9C with the caller's byte-seeding hook."""
    for i, v in enumerate(STUB):
        b(at + i, v)
