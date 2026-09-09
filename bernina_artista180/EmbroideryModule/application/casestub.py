"""The recording stub the case generators seed over the flash drivers.

H'21CA22 and H'21CAEC are the two H'100-byte drivers the loaders copy down to
H'021DD8 and jump to. Neither can run under the harness: the copy's per-word
status poll waits for a bit the dump's card window never raises. Stubbing the
DRIVERS rather than any of their callers is what stops the stub rotting every
time another caller is reconstructed, which it did four times.

It records rather than merely returning, because the page a loader writes
arrives on the stack and a bare RTS throws it away.

THE PAGE AND THE SOURCE ARE SUMMED SEPARATELY. They used to go into one
longword, and that made the card-detect probe at H'20D876 untestable: it
hands the driver the address of a four-byte STACK temporary as its source,
and two stacks never agree. Kept apart, a case that cannot compare the
source can exclude H'0204F8 and still compare the page.

    H'0204F4   running sum of every page written
    H'0204F8   running sum of every source given
    H'0204F1   how many times it was called

      PUSH.L ER4                   01 00 6D F4
      PUSH.L ER5                   01 00 6D F5
      PUSH.L ER6                   01 00 6D F6
      MOV.L @(H'0010:16,ER7),ER5   01 00 6F 75 00 10   the stacked page
      MOV.L @H'0204F4:24,ER4       01 00 6B 24 00 02 04 F4
      ADD.L ER5,ER4                0A D4
      MOV.L ER4,@H'0204F4:24       01 00 6B A4 00 02 04 F4
      MOV.L @H'0204F8:24,ER4       01 00 6B 24 00 02 04 F8
      ADD.L ER6,ER4                0A E4               ER6 is the source
      MOV.L ER4,@H'0204F8:24       01 00 6B A4 00 02 04 F8
      MOV.B @H'0204F1:24,R6H       6A 26 00 02 04 F1
      INC.B R6H                    0A 06
      MOV.B R6H,@H'0204F1:24       6A A6 00 02 04 F1
      POP.L ER6                    01 00 6D 76
      POP.L ER5                    01 00 6D 75
      POP.L ER4                    01 00 6D 74
      RTS                          54 70

ER4, ER5 and ER6 are pushed and popped because the callers use all three
across the call.
"""

DRIVERS = (0x21CA22, 0x21CAEC)

BYTES = [0x01, 0x00, 0x6D, 0xF4,
         0x01, 0x00, 0x6D, 0xF5,
         0x01, 0x00, 0x6D, 0xF6,
         0x01, 0x00, 0x6F, 0x75, 0x00, 0x10,
         0x01, 0x00, 0x6B, 0x24, 0x00, 0x02, 0x04, 0xF4,
         0x0A, 0xD4,
         0x01, 0x00, 0x6B, 0xA4, 0x00, 0x02, 0x04, 0xF4,
         0x01, 0x00, 0x6B, 0x24, 0x00, 0x02, 0x04, 0xF8,
         0x0A, 0xE4,
         0x01, 0x00, 0x6B, 0xA4, 0x00, 0x02, 0x04, 0xF8,
         0x6A, 0x26, 0x00, 0x02, 0x04, 0xF1,
         0x0A, 0x06,
         0x6A, 0xA6, 0x00, 0x02, 0x04, 0xF1,
         0x01, 0x00, 0x6D, 0x76,
         0x01, 0x00, 0x6D, 0x75,
         0x01, 0x00, 0x6D, 0x74,
         0x54, 0x70]

def seed_into(put, drivers=DRIVERS):
    """Call `put(address, byte)` for the stub and the three counters."""
    for a, v in ((0x0204F4, 0), (0x0204F5, 0), (0x0204F6, 0), (0x0204F7, 0),
                 (0x0204F8, 0), (0x0204F9, 0), (0x0204FA, 0), (0x0204FB, 0),
                 (0x0204F1, 0)):
        put(a, v)
    for base in drivers:
        for i, v in enumerate(BYTES):
            put(base + i, v)
