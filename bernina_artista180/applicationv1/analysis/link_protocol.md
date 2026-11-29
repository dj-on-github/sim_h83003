# The module link — V1 speaks one message fewer

The serial link to the embroidery module is a message number, a sub-code and
a byte stream, dispatched through two tables in the transmit interrupt. Both
builds do it the same way and V2 has one more of each.

                        V1                      V2
    txi body            H'228F82                H'230E2E
    message number in   H'11EEC3                H'11F09F
    bound               CMP.B #H'0D  (14)       CMP.B #H'0E  (15)
    message table       H'229144                H'23102A

    message 5 at        H'22971A                H'23162A
    sub-code in         H'11EEC4                H'11F0A0
    bound               CMP.B #H'0C  (13)       CMP.B #H'0D  (14)
    sub-table           H'22973C                H'23164C

**Every entry they share pairs.** All fourteen message handlers and all
thirteen sub-code handlers map to exactly what the code map predicts from
V2's -- no swaps, no reordering, nothing the alignment had to be told. The
link layer is the best-behaved part of this port.

What V2 added:

  * **message H'0F**, handler H'23233E -- eight bytes about the pattern being
    stitched, and only when the sub-code is 1. `tx_msg_0F` in the C.
  * **message 5 sub-code H'0E**, which in V2 is
    `tx_blk_short(0x0010, 0x0011A35BUL, 0)`.

Both are absent from V1 and both of their arms come out of the C.

Note that the two bodies V2 reaches through them are *not* absent -- V2's
sub-code H'0B block, the one whose base is H'44E00 in V2 and H'4D2D0 in V3,
is sub-code H'0B here as well. Only the two additions at the end of each
table are new.
