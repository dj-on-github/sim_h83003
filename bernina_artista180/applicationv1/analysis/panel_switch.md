# panel_switch — a different key set and one argument fewer

118 cases, 71 of them failing. Two things are wrong and neither is subtle.

## One argument fewer

Both builds read their arguments off the frame the same way. V2 reads three
and V1 reads two:

    V2  H'214FE4  MOV.W @(H'0014:16,ER7),R1      box
        H'214FE8  MOV.B @(H'0017:16,ER7),R2L     step
        H'214FEC  MOV.B @(H'0019:16,ER7),R2H     clear
        H'214FF0  SUB.L ER4,ER4

    V1  H'211212  MOV.W @(H'0014:16,ER7),R1      box
        H'211216  MOV.B @(H'0017:16,ER7),R2L     step
        H'21121A  SUB.L ER4,ER4

The key arrives in R6L in both, so V2 takes `(key, box, step, clear)` and
**V1 takes `(key, box, step)`**. The C has V2's four, and every one of the
eleven call sites passes a `clear`.

## A different key set

Twenty keys each, found by the same walk -- `MOV.B #H'28,R4L`, a list of
twenty bytes, a jump table indexed from the end.

    V2  01 02 03 04 05 06 07 08 09 0A    0C 14 44 46 47 49 6E 6F 76 7B
    V1  01 02 03 04 05 06 07 08 09 0A 0B 0C 14 4D 50 52 73 74 7B 80

  * **H'01 to H'0A are the same in both.**
  * **V1 has an H'0B that V2 has not.** It is why the table rows below it
    look offset: V1's H'0C handler H'211392 is what the code map pairs with
    V2's H'0C handler H'2151B4, so the key corresponds and only its row
    moved.
  * **The high keys shifted up by five.** V2's H'6E, H'6F, H'76 and H'7B map
    -- by the code map, not by guesswork -- to V1's H'73, H'74, H'7B and
    H'80.
  * **The middle four became three.** V2 has H'44, H'46, H'47, H'49; V1 has
    H'4D, H'50, H'52.

Note H'7B is in both lists and means different things: V2's H'7B is the arm
V1 calls H'80, and V1's H'7B is what V2 calls H'76.

## And key H'01 itself differs

Four cases say so directly. `panel_switch (key 01 read)` and `(key 01 clear)`
want H'0040 back and the C returns nought, while `(key 01 step)` and
`(key 01 both)` pass. The C has V2's special case:

    if (step != 0) { REG8(H'FFFEF5) ^= 0x40; hold_start(0x0064); }
    return 0x0000;

V1 returns the bit, which is what every other arm does through `panel_bit`.
So V2 singled key H'01 out and V1 does not.

## Why this is not a small edit

The signature change touches eleven call sites, the key renumbering means
every caller that names a key by number has to be checked against V1's list
rather than translated, and the twenty arms have to be read one at a time --
the code map pairs only four of the twenty handlers, so sixteen are not
simply relocated. It is the second largest single routine left after
screen_request and it wants a session of its own.
