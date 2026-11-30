# The screen layer — 72 screens against V2's 78

`screen_dispatch` is the backbone: a byte of screen number, a bound, and a
table of handlers. Both builds do it the same way and the numbers do not
quite agree.

    V2  H'223A26   MOV.B @H'11B09A ... CMP.B #H'4D   table at H'223AAC
    V1  H'21DD14   MOV.B @H'115883 ... CMP.B #H'47   table at H'21DDB4

So **V1 has 72 screens and V2 has 78**. The six V2 added are H'48 to H'4D;
their handlers are H'2267F6, H'2269F6, H'226746, H'227A94, H'226B08 and
H'2268F6, and nothing in V1 answers to them.

## The tables line up index for index, with one swap

Of V1's 72 entries, 52 hold exactly the handler the code map predicts from
V2's. Thirteen more the alignment missed but are the same code (below). Five
differ for real: **H'08, H'28, H'3C, H'3D and H'3E**.

And one pair is swapped. V2's screen H'3F is a real screen body; its H'40 is
a bare `BRA` into the dispatch's own epilogue, which is to say it does
nothing. V1 has it the other way round:

    V2 H'3F  H'227B46  MOV.B @H'11ADB6 / BEQ / PUSH 0 / MOV.L #H'00044B00 / JSR
    V1 H'40  H'2217E6  MOV.B @H'11A661 / BEQ / PUSH 0 / MOV.L #H'00044B00 / JSR

    V2 H'40  H'228346  BRA H'228348 -> POP.L ER6 ...   (the epilogue)
    V1 H'3F  H'221EE2  BRA H'221EE4 -> POP.L ER6 ...   (the epilogue)

The code map pairs H'227B46 with H'2217E6 correctly -- the bodies are the
same routine. What moved is the screen *number*. Anything that switches to
screen H'3F in V2 has to switch to H'40 here.

## Why the alignment missed thirteen of them

V1's screen bodies use one register higher than V2's. The dispatch itself
shows it:

    V2  PUSH.W R2 / PUSH.L ER3 / PUSH.L ER4 / PUSH.L ER5 / PUSH.L ER6
    V1              PUSH.W R3 / PUSH.L ER4 / PUSH.L ER5 / PUSH.L ER6

V2 keeps one more register live across the call and everything below shifts
up. In the bodies it reads as `MOV.B #H'xx,R2L` against `MOV.B #H'xx,R3L`
and nothing else:

    V2  MOV.B @H':24,R6L   BEQ H':16   MOV.L #H',ER6   MOV.L #H',ER5   MOV.B #H',R2L
    V1  MOV.B @H':24,R6L   BEQ H':16   MOV.L #H',ER6   MOV.L #H',ER5   MOV.B #H',R3L

`align.py`'s `shape()` blanks addresses but not registers, so every
instruction naming the shifted register reads as different and the run breaks
there. Blank the registers as well and thirteen of the eighteen match twenty
instructions deep; those are in `overrides.json`.

**It does not matter much beyond the screen table.** The obvious worry is
that the headline figure -- 59.7% of instructions aligned -- counts register
allocation as difference, and that the real distance between the builds is
therefore much smaller. Measured, it is not:

    addresses blanked (what align.py does)    59,688 of 100,029   59.7%
    addresses and registers blanked           61,218 of 100,029   61.2%

A point and a half, about 1,500 instructions. The register shift is real and
it is what hid these thirteen handlers, but it is not hiding the other forty
percent. V1 is a different program and 59.7% is close to the true figure.

(Blanking registers for the alignment proper would be a bad trade anyway: it
pairs instructions that really do differ, and the data map draws its votes
from the operands of paired instructions. The measurement above was run
standalone, not through `align.py`.)

## The table itself

Read out of the image at H'21DDB4, 72 longwords, index = screen number.
Every one of these is the inline block `screen_dispatch` jumps to, which is
what each `screen_body_XX` in `app_body.c` is a transcription of. The port
carried V2's addresses on thirteen of them -- H'2245A8, H'224670, H'22483C,
H'226C08, H'224738, H'225D82, H'225A44, H'225AEA, H'225B90, H'225C36,
H'225CDC, H'2256CA and H'224944 -- all of which sit above V1's dispatch and
none of which V1 reaches.

    00 H'21DED4   10 H'21F314   20 H'220674   30 H'21E40E   40 H'2217E6
    01 H'221172   11 H'21F3F6   21 H'22071A   31 H'221740   41 H'2219BC
    02 H'21DF34   12 H'21F85C   22 H'22078E   32 H'221274   42 H'221AA0
    03 H'21E1AE   13 H'21F93C   23 H'21FC98   33 H'221362   43 H'221CC6
    04 H'21E1AE   14 H'21FA36   24 H'21FD3E   34 H'221362   44 H'21E40E
    05 H'21E6DE   15 H'21FB30   25 H'21E86E   35 H'221362   45 H'21E40E
    06 H'21E7A6   16 H'21FBF2   26 H'21E936   36 H'221362   46 H'221DC8
    07 H'21DF34   17 H'21FF30   27 H'2207CE   37 H'21FDE4   47 H'221DC8
    08 H'21E9FE   18 H'2200C6   28 H'2208CE   38 H'21FE8A
    09 H'21EBFA   19 H'2202FA   29 H'2209B2   39 H'21F4A0
    0A H'21ECF4   1A H'2203C0   2A H'220A70   3A H'21F590
    0B H'21F0F6   1B H'22041A   2B H'220B7A   3B H'21F652
    0C H'21EDA2   1C H'220474   2C H'220D1A   3C H'21F700
    0D H'21EF4C   1D H'22051A   2D H'220E68   3D H'21F7AE
    0E H'21F140   1E H'220562   2E H'220FAA   3E H'21EAFE
    0F H'21F208   1F H'2205CE   2F H'221058   3F H'221EE2

H'221EE2 is the dispatch's own epilogue, so screen H'3F has no body -- which
is the swap the section above describes. Screens H'03 and H'04 share one
block, as do H'33 to H'36, H'30 with H'44 and H'45, H'02 with H'07, and
H'46 with H'47.

## The dispatch tables, checked against the C arm by arm

Four of the big tables were decoded out of the image and compared with the
C's switch, not by reading but by partitioning: two screens that share a V1
target must call the same C routine, and two that do not must not.

**screen_dispatch, H'21DDB4, seventy-two longwords indexed by the screen
number.** Sixty-four groups in the image and sixty-four in the C, and the
two partitions are identical -- H'33, H'34, H'35 and H'36 share H'221362,
H'3F is the slot that does nothing, and every other screen has a body of its
own. Nothing to correct.

**screen_touch's message table, H'21B33A, a hundred and twenty-nine
longwords indexed by the message less one.** Twenty-two distinct targets:
ninety-one messages to the "no body" arm, eighteen to the panel group
(H'01..H'0A, H'0C, H'4D, H'50, H'52, H'73, H'74, H'7B, H'80) and twenty with
a body of their own. The C's switch has exactly those twenty and exactly
that panel group.

**module_hoop_screen's table, H'225410, H'6B longwords indexed by the value
less five.** Twenty-four arms -- H'05, H'10, H'19 and H'5B to H'6F -- and
eighty-three values to the arm that answers nought. The C has the same
twenty-four, and the nine pad arms' directions read out of the image are
H'66 to H'08, H'67 to H'01, H'68 to H'02, H'69 to H'07, H'6A to H'09, H'6B
to H'03, H'6C to H'06, H'6D to H'05 and H'6E to H'04, which is what the C
passes module_hoop_step.

**the service dispatch, codes at H'209299 and targets at H'20936C counting
down.** Forty-three codes, and the C's switch names the same forty-three in
the same groups. Every one has a case.

**the help tables.** help_by_value's hundred and thirty-five entries were
compared against the offset each of V1's hundred and thirty-five arms puts
into H'111940: no entry differs. help_kind_key's forty-seven match the words
at H'212732 exactly, and help_kind_value's match the arms behind H'212790
read in reverse, which is the reversed-table idiom. help_by_category's
eleven match the three arms at H'212CFE, H'212D16 and H'212D2E.
