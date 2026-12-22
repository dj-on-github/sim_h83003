# The screens of the artista 180

Every screen the application can show, numbered the way the firmware numbers
it, so that what is happening on the real machine or in a simulation can be
talked about exactly: "it went from H'02 to H'3E" rather than "it went to a
message".

## The numbers

A screen's number is the byte at **`H'11A169`**. `screen_switch` sets it, and
the dispatcher at `H'22382A` runs one body for it every pass through the
table of seventy-nine at `H'2238B0`. The numbers run from **`H'00` to
`H'4E`** with no gaps; every one has a body, and some bodies serve more than
one number (shown below). Numbers are given in hex the way the firmware and
the README write them, with the decimal after.

Messages are not screens. They all appear on screen `H'3E` (or `H'08` for a
help page), and which one is a separate number, the message's index in the
table at `H'11B2A2`.

## How the pictures were made

Each picture is the panel as the **original ROM** (`Bernina180_20260816.bin`)
draws it in the simulator: the machine is booted to the sewing screen, the
screen number is put in `H'11A169` with `H'11B0A8` ("just arrived") raised,
and the main loop is left to run for fifteen million steps. No module is
attached.

Read them with three things in mind:

* **They show the screen's furniture, not every state of it.** A grid that
  is empty here (the embroidery pattern grids, the queue) is empty because
  nothing has been put in it, not because it is always empty.
* **Three screens draw a picture someone else chooses** -- the message
  screen `H'3E`, the help page `H'08` and the tutorial page `H'3A`. Each was
  primed the way the firmware primes it, with one example picture. The
  example is named in the entry.
* **Dialogs are drawn over whatever was there.** Several screens are a
  window over the sewing screen, and the sewing screen shows round the edge.

`H'0B` is the only number that does not stay put: it hands on at once to
`H'0C` or `H'0D`, so its picture is `H'0C`.

To make them again:

```bash
dart run tool/screen_gallery.dart bernina_artista180/Bernina180_20260816.bin doc/screens
```

It takes about seven minutes, writes `screen_XX.png` for each number, and
writes `gallery.csv` beside them with the screen each one ended on.
`artista180_screens.pdf` is this document laid out for printing.

## Where the names come from

The last column of the index says how sure each name is:

* **panel** -- the name is read off the screen itself (its title, or text no
  other screen has).
* **code** -- the name comes from the reconstruction (the body's comment or
  the README part about it), and the picture agrees.
* **unconfirmed** -- the name is a description of the picture, not an
  identification, and is marked (?) . Where the code comment and the
  picture disagree, the entry says so; the picture is from the original ROM,
  so where the two differ it is the comment that needs another look.

A wrong name is worse than no name, because it will be believed; so a
screen with nothing to go on is left as "(unnamed)".

## Index

| No. | Dec | Name | Named from |
| --- | --- | --- | --- |
| [`H'00`](#h00) | 0 | Touch-screen calibration | code |
| [`H'01`](#h01) | 1 | Contrast (?) | **unconfirmed** |
| [`H'02`](#h02) | 2 | Stitch selection | code |
| [`H'03`](#h03) | 3 | Menu grid | code |
| [`H'04`](#h04) | 4 | Menu grid, with the queue strip | code |
| [`H'05`](#h05) | 5 | Stitch categories, 5.5 mm | panel |
| [`H'06`](#h06) | 6 | Stitch categories, 9 mm | panel |
| [`H'07`](#h07) | 7 | Stitch selection, with the queue strip | code |
| [`H'08`](#h08) | 8 | Help page | code |
| [`H'09`](#h09) | 9 | Length typed in | code |
| [`H'0A`](#h0a) | 10 | Length, maximum (?) | **unconfirmed** |
| [`H'0B`](#h0b) | 11 | Needle position (fork) | code |
| [`H'0C`](#h0c) | 12 | Needle position, five positions | panel |
| [`H'0D`](#h0d) | 13 | Needle position, seven positions | panel |
| [`H'0E`](#h0e) | 14 | Help menu | panel |
| [`H'0F`](#h0f) | 15 | Creative consultant: fabric | panel |
| [`H'10`](#h10) | 16 | Creative consultant: technique | panel |
| [`H'11`](#h11) | 17 | Creative consultant: recommendation | panel |
| [`H'12`](#h12) | 18 | Embroidery: which kind of pattern | code |
| [`H'13`](#h13) | 19 | Embroidery pattern grid (module) | code |
| [`H'14`](#h14) | 20 | Embroidery pattern grid (personal) | code |
| [`H'15`](#h15) | 21 | Embroidery: design position (layout 2) | code |
| [`H'16`](#h16) | 22 | Embroidery: size and density (layout 1) | code |
| [`H'17`](#h17) | 23 | Service menu | panel |
| [`H'18`](#h18) | 24 | Service menu, stitch view | panel |
| [`H'19`](#h19) | 25 | Balance, picture version (?) | **unconfirmed** |
| [`H'1A`](#h1a) | 26 | Foot control test | code |
| [`H'1B`](#h1b) | 27 | Foot control (?) | **unconfirmed** |
| [`H'1C`](#h1c) | 28 | Configuration: 170 or 180 | panel |
| [`H'1D`](#h1d) | 29 | Display test | code |
| [`H'1E`](#h1e) | 30 | Machine version | panel |
| [`H'1F`](#h1f) | 31 | Embroidery module service | panel |
| [`H'20`](#h20) | 32 | Moving the hoop | code |
| [`H'21`](#h21) | 33 | Module version | code |
| [`H'22`](#h22) | 34 | Demonstration | code |
| [`H'23`](#h23) | 35 | Embroidery sewing panel | code |
| [`H'24`](#h24) | 36 | Embroidery: design turned and mirrored | code |
| [`H'25`](#h25) | 37 | Alphabets, 5.5 mm | panel |
| [`H'26`](#h26) | 38 | Alphabets, 9 mm | panel |
| [`H'27`](#h27) | 39 | Setup program | panel |
| [`H'28`](#h28) | 40 | Sewing light | panel |
| [`H'29`](#h29) | 41 | Beeper | panel |
| [`H'2A`](#h2a) | 42 | Motor speed | panel |
| [`H'2B`](#h2b) | 43 | Stitch length, width and needle position (setup) | code |
| [`H'2C`](#h2c) | 44 | Upper thread tension (setup) | panel |
| [`H'2D`](#h2d) | 45 | Thread tension (0–10) | panel |
| [`H'2E`](#h2e) | 46 | Functions (choosing the function bar) | code |
| [`H'2F`](#h2f) | 47 | Start screen | panel |
| [`H'30`](#h30) | 48 | Stitch queue | code |
| [`H'31`](#h31) | 49 | Hoop moved by hand | code |
| [`H'32`](#h32) | 50 | Three lists | code |
| [`H'33`](#h33) | 51 | Stitch grid with feed-direction panel, 1 (?) | **unconfirmed** |
| [`H'34`](#h34) | 52 | Stitch grid with feed-direction panel, 2 (?) | **unconfirmed** |
| [`H'35`](#h35) | 53 | Stitch grid with feed-direction panel, 3 (?) | **unconfirmed** |
| [`H'36`](#h36) | 54 | Stitch grid with feed-direction panel, 4 (?) | **unconfirmed** |
| [`H'37`](#h37) | 55 | Embroidery memory | panel |
| [`H'38`](#h38) | 56 | Embroidery pattern list (personal) | code |
| [`H'39`](#h39) | 57 | Tutorial topics | panel |
| [`H'3A`](#h3a) | 58 | Tutorial page | code |
| [`H'3B`](#h3b) | 59 | Tutorial: beginning to sew | panel |
| [`H'3C`](#h3c) | 60 | Tutorial: tips and tricks | panel |
| [`H'3D`](#h3d) | 61 | Tutorial: embroidery module | panel |
| [`H'3E`](#h3e) | 62 | Message | code |
| [`H'3F`](#h3f) | 63 | Balance | panel |
| [`H'40`](#h40) | 64 | (unnamed) | **unconfirmed** |
| [`H'41`](#h41) | 65 | Memory (sewing) | panel |
| [`H'42`](#h42) | 66 | Queue editing panel | code |
| [`H'43`](#h43) | 67 | Queue as a strip | code |
| [`H'44`](#h44) | 68 | Queue editing | code |
| [`H'45`](#h45) | 69 | Queue, third screen | code |
| [`H'46`](#h46) | 70 | Number keypad | panel |
| [`H'47`](#h47) | 71 | Number keypad, from the queue | code |
| [`H'48`](#h48) | 72 | Confirm: return to basic setting | panel |
| [`H'49`](#h49) | 73 | Confirm: delete memory | panel |
| [`H'4A`](#h4a) | 74 | Embroidery setup menu | panel |
| [`H'4B`](#h4b) | 75 | Versions, machine and module | panel |
| [`H'4C`](#h4c) | 76 | Warning: motif not saved | panel |
| [`H'4D`](#h4d) | 77 | Confirm: save motif | panel |
| [`H'4E`](#h4e) | 78 | Embroidery lettering layout | code |

## The screens

<a id="h00"></a>

### H'00 (0) -- Touch-screen calibration

![Screen H'00: Touch-screen calibration](screen_00.png)

Two targets to press. Reached only from the service menu; the way back is the calibration finishing. *Named from: code.*

<a id="h01"></a>

### H'01 (1) -- Contrast (?)

![Screen H'01: Contrast (?)](screen_01.png)

Two buttons, an empty circle marked − and a shaded one marked +, with ok and esc. The code comment calls this body the thread trimmer; the picture looks far more like display contrast. Neither is confirmed. *Named from: unconfirmed.*

<a id="h02"></a>

### H'02 (2) -- Stitch selection

![Screen H'02: Stitch selection](screen_02.png)

The main sewing screen: practical stitches 1–15, the bars for length and width, the function bar along the bottom. Shares its body with H'07. *Named from: code.*

<a id="h03"></a>

### H'03 (3) -- Menu grid

![Screen H'03: Menu grid](screen_03.png)

The sewing screen's layout with a different grid. What the grid holds depends on the menu chosen; here it shows the alphabet. Shares its body with H'04. *Named from: code.*

<a id="h04"></a>

### H'04 (4) -- Menu grid, with the queue strip

![Screen H'04: Menu grid, with the queue strip](screen_04.png)

H'03 with the stitch queue's strip beside it. Same body as H'03. Shares its body with H'03. *Named from: code.*

<a id="h05"></a>

### H'05 (5) -- Stitch categories, 5.5 mm

![Screen H'05: Stitch categories, 5.5 mm](screen_05.png)

Six categories (101, 301, 401, 601, 701, 901), all 5.5 mm. *Named from: panel.*

<a id="h06"></a>

### H'06 (6) -- Stitch categories, 9 mm

![Screen H'06: Stitch categories, 9 mm](screen_06.png)

Ten categories (101 to 1001), 9 mm, the ones with ✛ being the sideways-motion groups. *Named from: panel.*

<a id="h07"></a>

### H'07 (7) -- Stitch selection, with the queue strip

![Screen H'07: Stitch selection, with the queue strip](screen_07.png)

H'02 with the queue's strip beside it. Same body as H'02. Shares its body with H'02. *Named from: code.*

<a id="h08"></a>

### H'08 (8) -- Help page

![Screen H'08: Help page](screen_08.png)

The help for whatever box was pressed while help was on. The picture is chosen by the box (table at H'11B29E). Shown here with the first one, straight stitch. *Named from: code.*

<a id="h09"></a>

### H'09 (9) -- Length typed in

![Screen H'09: Length typed in](screen_09.png)

A number keypad with a millimetre field. The code reads it as a stitch length typed as a number; the icon here is a buttonhole length. *Named from: code.*

<a id="h0a"></a>

### H'0A (10) -- Length, maximum (?)

![Screen H'0A: Length, maximum (?)](screen_0A.png)

A handwheel picture and a box reading "0mm max.", with ok and esc. The code calls the body the stitch length. *Named from: unconfirmed.*

<a id="h0b"></a>

### H'0B (11) -- Needle position (fork)

![Screen H'0B: Needle position (fork)](screen_0B.png)

Not a screen of its own: it draws nothing and hands on at once to H'0C or H'0D, by which needle-position setting is in force. The picture here is therefore H'0C. *Named from: code.*

<a id="h0c"></a>

### H'0C (12) -- Needle position, five positions

![Screen H'0C: Needle position, five positions](screen_0C.png)

"manual", positions 0 to 4 round the needle. *Named from: panel.*

<a id="h0d"></a>

### H'0D (13) -- Needle position, seven positions

![Screen H'0D: Needle position, seven positions](screen_0D.png)

"manual", positions 0 to 6 round the needle. *Named from: panel.*

<a id="h0e"></a>

### H'0E (14) -- Help menu

![Screen H'0E: Help menu](screen_0E.png)

Thread tension, Tutorial, Creative consultant. *Named from: panel.*

<a id="h0f"></a>

### H'0F (15) -- Creative consultant: fabric

![Screen H'0F: Creative consultant: fabric](screen_0F.png)

Fine, medium and firm fabrics in three columns. *Named from: panel.*

<a id="h10"></a>

### H'10 (16) -- Creative consultant: technique

![Screen H'10: Creative consultant: technique](screen_10.png)

Seaming, overcasting, topstitching, buttonhole and the rest. *Named from: panel.*

<a id="h11"></a>

### H'11 (17) -- Creative consultant: recommendation

![Screen H'11: Creative consultant: recommendation](screen_11.png)

Presser foot, needle, feed dog, tension, foot pressure, stabiliser. README part 39 calls H'11 "a pattern by its number"; the picture comes from a table, and this is what the original ROM draws for it from a cold start. *Named from: panel.*

<a id="h12"></a>

### H'12 (18) -- Embroidery: which kind of pattern

![Screen H'12: Embroidery: which kind of pattern](screen_12.png)

Two choices: the module's patterns and the personal (teddy) ones. *Named from: code.*

<a id="h13"></a>

### H'13 (19) -- Embroidery pattern grid (module)

![Screen H'13: Embroidery pattern grid (module)](screen_13.png)

The designs built into the module, in a 3×3 grid with arrows. The module icon is top left; the teddy box goes to H'14. Empty here because no module answered. *Named from: code.*

<a id="h14"></a>

### H'14 (20) -- Embroidery pattern grid (personal)

![Screen H'14: Embroidery pattern grid (personal)](screen_14.png)

The same grid for the teddy side, which includes what is on a PC card. The teddy is top left; the module box goes back to H'13. Empty here because no module answered. *Named from: code.*

<a id="h15"></a>

### H'15 (21) -- Embroidery: design position (layout 2)

![Screen H'15: Embroidery: design position (layout 2)](screen_15.png)

Where the design sits in the hoop: eight arrows, centre, two rotations, check, show, del. *Named from: code.*

<a id="h16"></a>

### H'16 (22) -- Embroidery: size and density (layout 1)

![Screen H'16: Embroidery: size and density (layout 1)](screen_16.png)

The design's size and stitch settings, "max mm", show. *Named from: code.*

<a id="h17"></a>

### H'17 (23) -- Service menu

![Screen H'17: Service menu](screen_17.png)

TEST 1, BLC 2, the LCD and touch-screen tests, CONFIG, S.P.M. MAX., AUTO START STOP, V?, DEMO MODE, the hours and stitch counters. *Named from: panel.*

<a id="h18"></a>

### H'18 (24) -- Service menu, stitch view

![Screen H'18: Service menu, stitch view](screen_18.png)

The service screen's other face: P-PRINT with the practical-stitch grid. *Named from: panel.*

<a id="h19"></a>

### H'19 (25) -- Balance, picture version (?)

![Screen H'19: Balance, picture version (?)](screen_19.png)

"Balance" over three pictures of a tree, with "Original" and two arrows. The code comment calls this body the needle-position setting; the panel says Balance. Compare H'3F. *Named from: unconfirmed.*

<a id="h1a"></a>

### H'1A (26) -- Foot control test

![Screen H'1A: Foot control test](screen_1A.png)

The pedal picture with OK, F and a reading. *Named from: code.*

<a id="h1b"></a>

### H'1B (27) -- Foot control (?)

![Screen H'1B: Foot control (?)](screen_1B.png)

The same pedal picture with no OK and no reading. Probably a stage of the same test; not confirmed. *Named from: unconfirmed.*

<a id="h1c"></a>

### H'1C (28) -- Configuration: 170 or 180

![Screen H'1C: Configuration: 170 or 180](screen_1C.png)

"When modifying the configuration, the machine will be reset…" The code comment calls this body the motor test; the panel is plainly CONFIG from the service menu. *Named from: panel.*

<a id="h1d"></a>

### H'1D (29) -- Display test

![Screen H'1D: Display test](screen_1D.png)

The whole panel driven black. *Named from: code.*

<a id="h1e"></a>

### H'1E (30) -- Machine version

![Screen H'1E: Machine version](screen_1E.png)

V03.01. *Named from: panel.*

<a id="h1f"></a>

### H'1F (31) -- Embroidery module service

![Screen H'1F: Embroidery module service](screen_1F.png)

MEM CARD, F A, X, Y, the hoop reference and V?. *Named from: panel.*

<a id="h20"></a>

### H'20 (32) -- Moving the hoop

![Screen H'20: Moving the hoop](screen_20.png)

Eight arrows and esc. *Named from: code.*

<a id="h21"></a>

### H'21 (33) -- Module version

![Screen H'21: Module version](screen_21.png)

Blank apart from the module's icon here, because no module answered. *Named from: code.*

<a id="h22"></a>

### H'22 (34) -- Demonstration

![Screen H'22: Demonstration](screen_22.png)

The embroidery demonstration: a design, colour 1 of 4, time and size. *Named from: code.*

<a id="h23"></a>

### H'23 (35) -- Embroidery sewing panel

![Screen H'23: Embroidery sewing panel](screen_23.png)

menu, colour, layout 1 and 2, M+ and M−, the design area. *Named from: code.*

<a id="h24"></a>

### H'24 (36) -- Embroidery: design turned and mirrored

![Screen H'24: Embroidery: design turned and mirrored](screen_24.png)

Left and right arrows round the design, ok. *Named from: code.*

<a id="h25"></a>

### H'25 (37) -- Alphabets, 5.5 mm

![Screen H'25: Alphabets, 5.5 mm](screen_25.png)

Three lettering styles at 5.5 mm. *Named from: panel.*

<a id="h26"></a>

### H'26 (38) -- Alphabets, 9 mm

![Screen H'26: Alphabets, 9 mm](screen_26.png)

Four lettering styles at 9 mm and the large one at 30, 20 and 15 mm. *Named from: panel.*

<a id="h27"></a>

### H'27 (39) -- Setup program

![Screen H'27: Setup program](screen_27.png)

Personal program, functions, stitch length/width/needle position, beeper, motor speed, thread tension, start screen, return to basic setting, sewing light, service, contrast. The code comment calls this body the queue's own menu; the panel says otherwise. *Named from: panel.*

<a id="h28"></a>

### H'28 (40) -- Sewing light

![Screen H'28: Sewing light](screen_28.png)

The bulb, on and off. *Named from: panel.*

<a id="h29"></a>

### H'29 (41) -- Beeper

![Screen H'29: Beeper](screen_29.png)

Which events beep (stitch pattern, functions, feed dog, thread control, bobbin winder, embroidery end) and on, off, 1 2 3. *Named from: panel.*

<a id="h2a"></a>

### H'2A (42) -- Motor speed

![Screen H'2A: Motor speed](screen_2A.png)

The top speed, shown as 880, with arrows, reset, ok and esc. *Named from: panel.*

<a id="h2b"></a>

### H'2B (43) -- Stitch length, width and needle position (setup)

![Screen H'2B: Stitch length, width and needle position (setup)](screen_2B.png)

A small dialog with reset, ok and esc over the sewing screen. *Named from: code.*

<a id="h2c"></a>

### H'2C (44) -- Upper thread tension (setup)

![Screen H'2C: Upper thread tension (setup)](screen_2C.png)

Tension pictures and a +2 to −2 scale with arrows. `upper_tension_screen` keeps it at `H'57FF8F` in flash; it was once taken for the foot pressure. *Named from: panel.*

<a id="h2d"></a>

### H'2D (45) -- Thread tension (0–10)

![Screen H'2D: Thread tension (0–10)](screen_2D.png)

The same tension pictures with a 0 to 10 bar, over the sewing screen: the tension of the stitch, edited by `stitch_tension_screen`. It was once taken for the needle position. *Named from: panel.*

<a id="h2e"></a>

### H'2E (46) -- Functions (choosing the function bar)

![Screen H'2E: Functions (choosing the function bar)](screen_2E.png)

Every function icon in a grid, reset, arrows, ok and esc. *Named from: code.*

<a id="h2f"></a>

### H'2F (47) -- Start screen

![Screen H'2F: Start screen](screen_2F.png)

The Welcome picture, on and off. *Named from: panel.*

<a id="h30"></a>

### H'30 (48) -- Stitch queue

![Screen H'30: Stitch queue](screen_30.png)

The queue's screen: the sewing layout with the queue's boxes in the grid. Shares its body with H'44, H'45. *Named from: code.*

<a id="h31"></a>

### H'31 (49) -- Hoop moved by hand

![Screen H'31: Hoop moved by hand](screen_31.png)

A circle with the needle point, eight arrows, check, ok and esc. *Named from: code.*

<a id="h32"></a>

### H'32 (50) -- Three lists

![Screen H'32: Three lists](screen_32.png)

Three choices: a quilt block, a sliding buttonhole foot, a foot. *Named from: code.*

<a id="h33"></a>

### H'33 (51) -- Stitch grid with feed-direction panel, 1 (?)

![Screen H'33: Stitch grid with feed-direction panel, 1 (?)](screen_33.png)

Stitches 39 and 40 with a panel of a foot between two curved arrows. The code calls H'33 to H'36 the four alphabet screens; the picture does not show letters. Not confirmed. Shares its body with H'34, H'35, H'36. *Named from: unconfirmed.*

<a id="h34"></a>

### H'34 (52) -- Stitch grid with feed-direction panel, 2 (?)

![Screen H'34: Stitch grid with feed-direction panel, 2 (?)](screen_34.png)

As H'33. Same body as H'33. Shares its body with H'33, H'35, H'36. *Named from: unconfirmed.*

<a id="h35"></a>

### H'35 (53) -- Stitch grid with feed-direction panel, 3 (?)

![Screen H'35: Stitch grid with feed-direction panel, 3 (?)](screen_35.png)

Stitches 41 to 48 with the same panel. Same body as H'33. Shares its body with H'33, H'34, H'36. *Named from: unconfirmed.*

<a id="h36"></a>

### H'36 (54) -- Stitch grid with feed-direction panel, 4 (?)

![Screen H'36: Stitch grid with feed-direction panel, 4 (?)](screen_36.png)

As H'35. Same body as H'33. Shares its body with H'33, H'34, H'35. *Named from: unconfirmed.*

<a id="h37"></a>

### H'37 (55) -- Embroidery memory

![Screen H'37: Embroidery memory](screen_37.png)

mem, layout 1, store, memo in %, fifteen slots, del, ok. *Named from: panel.*

<a id="h38"></a>

### H'38 (56) -- Embroidery pattern list (personal)

![Screen H'38: Embroidery pattern list (personal)](screen_38.png)

The teddy, fifteen slots, arrows, del and ok. *Named from: code.*

<a id="h39"></a>

### H'39 (57) -- Tutorial topics

![Screen H'39: Tutorial topics](screen_39.png)

Beginning to sew, FHS system, Help, Tips and tricks, CPS, Embroidery module, Embroidery software. *Named from: panel.*

<a id="h3a"></a>

### H'3A (58) -- Tutorial page

![Screen H'3A: Tutorial page](screen_3A.png)

A whole-screen page of the tutorial, the picture chosen on one of the topic screens. Shown here with the first one handed over, the embroidery module. *Named from: code.*

<a id="h3b"></a>

### H'3B (59) -- Tutorial: beginning to sew

![Screen H'3B: Tutorial: beginning to sew](screen_3B.png)

Winding and inserting the bobbin, threading, needle threader, selecting stitch, feet, feed dog. *Named from: panel.*

<a id="h3c"></a>

### H'3C (60) -- Tutorial: tips and tricks

![Screen H'3C: Tutorial: tips and tricks](screen_3C.png)

Delicate materials, decorative threads, stabilisers, topstitching, leather and the rest. *Named from: panel.*

<a id="h3d"></a>

### H'3D (61) -- Tutorial: embroidery module

![Screen H'3D: Tutorial: embroidery module](screen_3D.png)

Connection, hoop sizes, patterns, design cards, layout, instruction manual. *Named from: panel.*

<a id="h3e"></a>

### H'3E (62) -- Message

![Screen H'3E: Message](screen_3E.png)

A message put up and waited on. Which message is a separate number (table at H'11B2A2); shown here with message 1, "Lower presser foot". *Named from: code.*

<a id="h3f"></a>

### H'3F (63) -- Balance

![Screen H'3F: Balance](screen_3F.png)

"Balance" over three stitch pictures, Original, reset, ok, esc. *Named from: panel.*

<a id="h40"></a>

### H'40 (64) -- (unnamed)

![Screen H'40: (unnamed)](screen_40.png)

Draws the stitch selection screen; nothing distinguishes it in a cold render. *Named from: unconfirmed.*

<a id="h41"></a>

### H'41 (65) -- Memory (sewing)

![Screen H'41: Memory (sewing)](screen_41.png)

mem, memo in %, fifteen slots, arrows, del, ok, esc. *Named from: panel.*

<a id="h42"></a>

### H'42 (66) -- Queue editing panel

![Screen H'42: Queue editing panel](screen_42.png)

Function icons laid over the stitch grid, with arrows. *Named from: code.*

<a id="h43"></a>

### H'43 (67) -- Queue as a strip

![Screen H'43: Queue as a strip](screen_43.png)

A frame with two arrows and esc; the strip is empty here. *Named from: code.*

<a id="h44"></a>

### H'44 (68) -- Queue editing

![Screen H'44: Queue editing](screen_44.png)

The queue's screen with store and ok. Shares its body with H'30, H'45. *Named from: code.*

<a id="h45"></a>

### H'45 (69) -- Queue, third screen

![Screen H'45: Queue, third screen](screen_45.png)

The queue's screen without the store box. Shares its body with H'30, H'44. *Named from: code.*

<a id="h46"></a>

### H'46 (70) -- Number keypad

![Screen H'46: Number keypad](screen_46.png)

"No." and the digits: a pattern by its number. Shares its body with H'47. *Named from: panel.*

<a id="h47"></a>

### H'47 (71) -- Number keypad, from the queue

![Screen H'47: Number keypad, from the queue](screen_47.png)

As H'46, reached while a queue is being built. Same body as H'46. Shares its body with H'46. *Named from: code.*

<a id="h48"></a>

### H'48 (72) -- Confirm: return to basic setting

![Screen H'48: Confirm: return to basic setting](screen_48.png)

"Are you sure that you wish to return the machine to the basic setting?" yes / no. *Named from: panel.*

<a id="h49"></a>

### H'49 (73) -- Confirm: delete memory

![Screen H'49: Confirm: delete memory](screen_49.png)

"Do you really want to delete the contents of this memory?" yes / no. *Named from: panel.*

<a id="h4a"></a>

### H'4A (74) -- Embroidery setup menu

![Screen H'4A: Embroidery setup menu](screen_4A.png)

Version, Screen, Adjustment of hoop. *Named from: panel.*

<a id="h4b"></a>

### H'4B (75) -- Versions, machine and module

![Screen H'4B: Versions, machine and module](screen_4B.png)

V03.01 beside the machine, the module's line beside the module. *Named from: panel.*

<a id="h4c"></a>

### H'4C (76) -- Warning: motif not saved

![Screen H'4C: Warning: motif not saved](screen_4C.png)

"This motif has not yet been saved… Save:" yes / no. *Named from: panel.*

<a id="h4d"></a>

### H'4D (77) -- Confirm: save motif

![Screen H'4D: Confirm: save motif](screen_4D.png)

"Do you want to save this motif before you continue? Save:" yes / no. *Named from: panel.*

<a id="h4e"></a>

### H'4E (78) -- Embroidery lettering layout

![Screen H'4E: Embroidery lettering layout](screen_4E.png)

Lettering on a circle, along a line, the three shapes, layout 1. Reached from box ten of the sewing panel; the routine behind it does nothing (README part 32). *Named from: code.*

