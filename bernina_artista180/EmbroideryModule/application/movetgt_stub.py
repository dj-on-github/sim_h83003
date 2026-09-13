#!/usr/bin/env python3
"""A recording stub for move_to_target (H'22A29A), for the routines above it
whose cases would otherwise run the whole move planner -- which, past a few
steps, ends in the boot ROM's serial service and never comes back on
either image. The stub records what it was handed and returns:

  H'05EF20 word  how many calls
  H'05EF22 long  the sum of the x arguments (as bit patterns)
  H'05EF26 long  the sum of the y arguments
  H'05EF2A long  the last x
  H'05EF2E long  the last y

Two copies, one per ABI -- the original's over H'22A29A (x in ER6, y
stacked), the rebuild's over the _move_to_target symbol (x in ER0, y in
ER1) -- so the stub follows the routine across builds.
"""
LOG = 0x05EF20
_rec_common = [
    0x6B, 0x25, 0x00, 0x05, 0xEF, 0x20,              # MOV.W @H'05EF20,R5
    0x0B, 0x55,                                      # INC.W #1,R5
    0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x20,              # MOV.W R5,@H'05EF20
    0x01, 0x00, 0x6B, 0x25, 0x00, 0x05, 0xEF, 0x22,  # MOV.L @H'05EF22,ER5
    0x0A, 0xE5,                                      # ADD.L ER6,ER5
    0x01, 0x00, 0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x22,  # MOV.L ER5,@H'05EF22
    0x01, 0x00, 0x6B, 0xA6, 0x00, 0x05, 0xEF, 0x2A,  # MOV.L ER6,@H'05EF2A
]
_rec_y = [
    0x01, 0x00, 0x6B, 0x25, 0x00, 0x05, 0xEF, 0x26,  # MOV.L @H'05EF26,ER5
    0x0A, 0xE5,                                      # ADD.L ER6,ER5
    0x01, 0x00, 0x6B, 0xA5, 0x00, 0x05, 0xEF, 0x26,  # MOV.L ER5,@H'05EF26
    0x01, 0x00, 0x6B, 0xA6, 0x00, 0x05, 0xEF, 0x2E,  # MOV.L ER6,@H'05EF2E
    0x01, 0x00, 0x6D, 0x75,                          # POP.L ER5
    0x01, 0x00, 0x6D, 0x76,                          # POP.L ER6
    0x54, 0x70,                                      # RTS
]
STUB = ([0x01, 0x00, 0x6D, 0xF6, 0x01, 0x00, 0x6D, 0xF5]   # PUSH.L ER6 ; PUSH.L ER5
        + _rec_common
        + [0x01, 0x00, 0x6F, 0x76, 0x00, 0x0C]              # MOV.L @(H'0C,ER7),ER6  (y)
        + _rec_y)
STUB_GCC = ([0x01, 0x00, 0x6D, 0xF6, 0x01, 0x00, 0x6D, 0xF5, 0x0F, 0x86]  # pushes ; MOV.L ER0,ER6
            + _rec_common
            + [0x0F, 0x96]                                    # MOV.L ER1,ER6  (y)
            + _rec_y)


def seed_into(b, seed, at=0x22A29A, symbol="_move_to_target"):
    for i, v in enumerate(STUB):
        b(at + i, v)
    for i, v in enumerate(STUB_GCC):
        seed["%s+H'%02X" % (symbol, i)] = "H'%02X" % v
    for i in range(0x12):
        b(LOG + i, 0)
