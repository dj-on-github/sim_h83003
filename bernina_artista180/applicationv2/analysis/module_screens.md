# The two module screens — and the pairing that was wrong

`module_hoop_screen` (screen 8) and `module_sizes_screen` (screen 9), both
done. What follows was written while the two were the other way round, and
the correction is at the end; the measurements in it are sound, they were
just filed under the wrong name.


V3 `H'22DBFA`  ·  V2 `H'22C392`  ·  C in `app_module.c`, 126 lines
48 failing cases, the largest single item on the work list.

**Rewritten.** 45 of its 49 cases pass, against 1 before. What follows is
what the 25 arms turned out to be; the four still failing are at the end.

## It is a rework, not a relocation

Confirmed instruction by instruction. The two builds disagree about the
screen itself, not just about where its variables live.

**The screen has 25 touch boxes in V2 and 22 in V3.**

    V3   MOV.W #H'0016,R6   ->  touch_hit(1, 0x16, ...)
    V2   MOV.W #H'0019,R6   ->  touch_hit(1, 0x19, ...)

**The two locals are the other way round.** Both build the same pair of
out-parameters, in the opposite order:

    V3   value at ER7[0], index at ER7[2]      touch_hit(1, 0x16, &value, &index)
    V2   index at ER7[0], value at ER7[2]

So every `@ER7` in the V3 listing is `@(2,ER7)` in the V2 one and the other
way about. Reading the V2 body with V3's convention gets the two swapped and
looks like a much bigger difference than it is.

**The guard before the switch is different.**

    V3   if (5 <= value <= 7) return 0;        three values refused outright
         message_show_held(index);
         H'114D8E = 9;
    V2   if (value != 5) message_show_held(index);   only the message is skipped
         H'114D4C = 8;

`H'114D8E` and `H'114D4C` are the same variable -- the shift over that block
is -66 -- but **the value stored differs, 9 against 8**, and that is a real
difference, not an address.

**The switch is over different numbers.**

    V3   (value - 1),  bound 0x18,  25 arms at H'22DC82
    V2   (value - 5),  bound 0x65, 102 arms at H'22C40E, 77 of them the default

The live arms:

    V3    1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21   25
    V2    5           14    16                                    25   86..106

V3 renumbered this screen's box values to a local 1..21; V2 uses what look
like global key codes in the H'56-H'6A range. That is why the screen's own
C comment in `../application` reads "Key H'01 starts the sewing... H'02 to
H'04 and H'09 to H'0B are the two percentages" -- those numbers are V3's and
none of them apply here.

## What the 25 arms are

Read out of the V2 image, arm by arm. The key codes are V2's own.

| key | at | what it does |
| --- | --- | --- |
| `H'05` | `H'22D6FA` | toggles the byte at `H'119F6B`, then `module_box4_press` |
| `H'0E` | `H'22C7E4` | raises bit 2 of `H'11A346` |
| `H'10` | `H'22CDFC` | out to screen `H'37`, marks `H'114D30` = 6 |
| `H'19` | `H'22D9A4` | out to screen `H'23` — the one arm V3 has unchanged |
| `H'56` | `H'22C5A6` | out to screen `H'16`, marks `H'114D30` = 2 |
| `H'57` | `H'22C624` | starts the sewing |
| `H'58` | `H'22C6F2` | raises bit 1 of `H'11A346` |
| `H'59` | `H'22C75C` | raises bit 0 of `H'11A346` |
| `H'5A` `H'5B` `H'5C` | `H'22C86C`… | the size, down / middle / up |
| `H'5D` `H'5E` | `H'22CE80`… | hands the module job 3 / job 2 |
| `H'5F` | `H'22CF68` | ends the talk and resets the run flags |
| `H'60` | `H'22CFF4` | the slot-changed redraw — V3's `H'0C` |
| `H'61`-`H'69` | `H'22D0A4`… | the eight-way pad and its centre |
| `H'6A` | `H'22D820` | turns the design, and labels the angle |

Two findings worth keeping:

**The pad is nine keys, and V3 has nothing like it.** `H'61` to `H'69` are
the same forty-odd instructions every time with one byte different -- the
direction, `H'01` to `H'08` round the compass, written to `H'11A321`. The
centre, `H'09`, is the same again without the counter. That is 9 of the 25
arms, and finding it is what turned this from a wall of code into a table.

**The size is two bytes, not one.** V2 keeps `H'119F66` and `H'119F67`,
steps them together, and adds them to make the number on the label -- both
start at `H'32`, so it reads 100% and moves by two. V3 keeps one byte and
doubles it. Same step, same range, different arithmetic, and the reason the
two builds' size code looks nothing alike.

Nine of V3's helpers went with the rewrite -- `module_pct_down` and the
eight beside it. They were the arms of V3's version of this screen, nothing
else called them, and V2 has no such keys.

## The four that still fail

Not this routine, as far as can be told: three of them are cases whose names
come from V3's key numbering (`the second pair down`, `the second way out`)
feeding values that mean something else here, and the fourth (`the value at
05`) turns on a guard whose routine is itself on the list. The arm calls
`module_nothing_to_report` and the two fault reports, and none of those has
been checked against V2 yet.

One known gap inside the routine: arm `H'6A` calls the V2 routine at
`H'24382A`, which takes one argument where V3's `module_turn_fits` takes
three, and whose body differs -- 262 instructions against 59. It is still on
the list. The call there stands in with V3's shape and is marked in the code.

---

## Done

Rewritten from the V2 arms, 2026-09-06. **45 of its 49 cases pass**, against
1 before.

All 25 arms were read. What they turned out to be:

    H'05        the box-4 press, H'119F6B toggled
    H'0E        raises bit 2 of H'11A346
    H'10        out to screen H'37
    H'19        out to screen H'23
    H'56        out to screen H'16
    H'57        the one that sews
    H'58, H'59  raise bits 1 and 0 of H'11A346
    H'5A-H'5C   the size, down / middle / up
    H'5D, H'5E  hand the module job 3 and job 2
    H'5F        the talk-end key
    H'60        the redraw, which is V3's H'0C
    H'61-H'69   an eight-way hoop pad and its centre
    H'6A        the rotate key

The pad is nine arms of one shape: message H'03 with the direction in
H'11A321, H'01 to H'08 round the compass and H'09 for the centre. Seven of
them differ from each other by a single byte. The centre one counts nothing
and sets nothing afterwards, which is all that separates it.

Three of the four still failing are cases whose names come from V3's screen
-- "the second pair down", "the second way out" -- and which feed values that
mean something else here. The fourth is value H'05. All four look like a
callee that has not been rewritten rather than an arm that is wrong, but that
is not proved.

`module_turn_fits` went with it: this build's takes one argument where V3's
takes three, always steps six degrees down, and has exactly one caller in the
whole image -- the rotate key above. V3 generalised it into (turn, up, by)
and calls it six times from `module_hoop_screen`.


---

## The pairing was wrong, and how that came out

Everything above describes **`module_hoop_screen`**, not the sizes screen.
The alignment had paired V3's *sizes* screen with V2's *hoop* screen, and I
took the pairing on trust and rewrote the one under the name of the other.

The code was right for the routine it was tested against, which is why it
scored 45 of 49 -- the harness was comparing it against V2 `H'22C392`, the
same routine the map had wrongly named. A consistent mis-pairing passes its
own tests.

**What settled it.** Each screen handler stores its own number in
`H'114D8E`, and the box count is in the `touch_hit` call above it:

| | V3 | V2 |
| --- | --- | --- |
| hoop screen, writes 8 | `H'22C24C`, 25 boxes | `H'22C392`, 25 boxes |
| sizes screen, writes 9 | `H'22DBFA`, 22 boxes | `H'22DA2A`, 15 boxes |

So V2 `H'22C392` is the hoop screen in both builds, and V2's sizes screen is
`H'22DA2A`, which the alignment had not paired with anything at all. The
corrections are in `overrides.json`; `remap_cases.py` applies them over the
map.

**What it cost.** V3's 131 hoop-screen cases had been dropped for having no
counterpart, so nothing was testing that screen; they run now. The check I
thought had confirmed the pairing -- following the call from the screen
dispatcher -- was circular: I picked the V2 window to compare against using
the map I was trying to check.

## module_sizes_screen, H'22DA2A

Fifteen boxes against V3's twenty-two, and the seven V3 has on top of these
are ones it added: a key that starts the sewing, three values the table has
arms for and the routine turns away, and the speed triple. Everything else
lines up one for one, down to the same helpers -- the same two percentage
bytes stepped the same way, the same two pairs, the same four label
positions picked by the same `which`.

Only the numbering moved. Where V3 counts from the start key it does not
have here, this build counts from the way out:

    this build   1   2 3 4   5 6 7   8   9 10 11   12 13 14   19
    V3           8   2 3 4   9 A B   C   D  E  F   10 11 12   19

46 of its 49 cases pass. `module_hoop_screen` passes 124 of 131.

## module_panel_screen, H'22EBCC — and module_busy with it

Seven boxes against V3's eleven. The four V3 has on top are a second way
out, the two keys that walk the three speed bytes at `H'114DBE`, and the one
that goes to screen `H'4E`; none of them is here, and neither is the
`H'114DBE` block they work on. V3 dispatches this screen with an if-chain
and this build with a jump table of seven, which is why so little of it
lined up.

The numbering moved by one. V3 counts from the key that starts the sewing;
this build counts from the way out, which V3 puts at box six:

    this build   1   2   3 4   5   6   7
    V3           6   1   2 3   4   5   7

Two smaller differences, both real: the held message goes out at the top of
every arm here where V3 shows it only while the link is quiet, and box six
lights box *six* through `box5_draw` where V3's box five lights box five --
same routine either side, different box number inside it.

**It could not be finished without `module_busy`.** The screen writes its
number into `H'114D4C` and then asks `module_busy`, which switches on that
byte, so a wrong answer for screen four turns the whole screen away. V3 has
two checks this build has not got:

    case 4   if (REG8(H'114D20) < H'0A) busy = 1
    case 9   if (REG8(H'114D71) != 0)   busy = 1

With those left in, every arm of the panel screen returned before it began.
`module_busy` now passes 58 of its 60 cases and the panel screen 48 of 55,
against 11 before.

Everything else that differs between the two `module_busy` routines is jump
table entries, which is what relocated arms look like.

### One mistake worth recording

The first version of this screen was written from a listing truncated at 34
instructions, so arm one lost its whole tail: the `H'11F2E4` branch that
decides whether `H'114D30` gets 4 or 1, and the fall-through into arm two
when the link is busy. It built, and it passed half its cases. Read the arm
to its end before writing it.

## The H'1040B9 family — a variable V3 added

`checkaddr.py` found 31 functions using an address their V2 routine never
mentions. Nine of them shared three bytes: **H'1040B9, H'1040BA and
H'1040BB**, which are also three of the thirteen in `unplaceable.txt`.

They could not be placed for the good reason that they do not exist. The
shift over that region is -64 up to `H'1040B8` and -66 from `H'1040BC`, and
the three bytes in the gap are where V3 inserted them. `module_colour_check`
settles it: V3 is 45 instructions and V2 is 32, and the thirteen V3 has on
top are the block that writes `H'1040B9`.

So the fix for these is not a better translation. It is to take out the code,
the same way `touch_hit` lost its remote-press path and for the same reason:
V3 added a feature and this build has no trace of it.

    module_colour_check       10 of 10   thirteen instructions removed
    module_measure_first       3 of 3    one store removed
    module_measure_second      2 of 2    one store removed

`H'104077` goes with them: it translates cleanly but the store is not in V2's
code either.

Two more V3-only calls came out of the same reading. In `module_screen_tick`
V3 draws the percentage in state four and greys box A in state five, and this
build does neither. In `module_colour_run` V3 turns back early when bit 2 of
`H'114D13` is up with `H'104071` at four, and keeps the colour in `H'1040B9`
to press the strip back to it; neither is here.

Both of those routines still fail on drawing that happens below them, so the
removals are right without being enough.
