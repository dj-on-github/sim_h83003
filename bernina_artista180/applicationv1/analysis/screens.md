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
