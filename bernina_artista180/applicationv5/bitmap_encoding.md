# How bitmaps are encoded in the firmware

The sewing machine's firmware stores its pictures in three different codings,
and its embroidery module sends a fourth. Which one a picture is in is not
marked in the picture: each drawing routine takes one coding, and the code
that calls it has to know.

| Coding | Drawn by | Address (V3.01) | Used for | Size of picture |
| --- | --- | --- | --- | --- |
| [Pixel runs](#1-pixel-runs) | `bitmap_draw` | `H'20F192` | icons, digits, stitch pictures, messages | any |
| [Byte runs](#2-byte-runs) | `image_load` | `H'20F128` | screen backgrounds | whole screen |
| [LZW](#3-lzw) | `bitmap_draw_lzw` | `H'20F4DC` | illustrated help pages | whole screen |
| [One bit per pixel](#4-one-bit-per-pixel) | several | see below | designs from the embroidery module | any |

All numbers of more than one byte are big-endian. `H'` marks hexadecimal.
Addresses are those of the V3.01 ROM. V5 replaces the code but leaves the
picture data where it was, so they hold for V5 too. V1 and V2 were not looked
at for this document.

## The screen

Everything ends up in a frame buffer, which is not compressed:

- 320 × 240 pixels, 2 bits each, so 4 pixels to a byte, 80 bytes (`H'50`) to a
  row and 19,200 bytes (`H'4B00`) in all.
- Rows run from the top down. In a byte the **leftmost** pixel is in the
  highest two bits.

      address = buffer + (320 * y + x) / 4
      shift   = 6 - 2 * (x & 3)
      pixel   = (byte >> shift) & 3

| Value | On the screen | |
| --- | --- | --- |
| 0 | light | the background |
| 1 | light grey | not used by any picture in the ROM |
| 2 | dark grey | bars, frames, buttons that can't be pressed |
| 3 | black | lines and text |

Avoid value 1. Besides being unused, the original `draw_hline` has no case for
it and can write a wrong byte.

| Buffer | Address | |
| --- | --- | --- |
| `LCD_FRAME_A` | `H'040000` | the visible picture |
| `LCD_FRAME_B` | `H'044B00` | a second one, for highlights and cursors |
| `LCD_SCRATCH` | `H'0E8010` | ordinary RAM; a screen is unpacked here, then copied to frame A |

## 1. Pixel runs

The common one. Four bytes of header, then one byte per run:

| Offset | Size | |
| --- | --- | --- |
| 0 | 2 | width **less one** |
| 2 | 2 | height **less one** |
| 4 | 1 each | runs |

      bit  7 6 5 4 3 2   1 0
           run length    value

- A run is 1 to 63 pixels. A longer one is split: 100 pixels of value 0 are
  `FC 94`, 63 and 37.
- Runs go on from the end of one row to the start of the next. Rows are not
  padded and there is no marker between them.
- There is no end marker and no length. The picture ends when width × height
  pixels have been produced.
- A length of 0 must not be used. The decoder counts down before it tests, so
  it would come out as 256 pixels.
- The data can be at any address, odd ones included.

### Example

A small marker, at `H'34BD2D`, is 5 × 4 pixels in 11 bytes:

    00 04  00 03  04 0F 04 2B 04 0F 04

| Bytes | |
| --- | --- |
| `00 04` | width 4 + 1 = 5 |
| `00 03` | height 3 + 1 = 4 |
| `04` | 1 pixel of 0 |
| `0F` | 3 pixels of 3 |
| `04` | 1 of 0 |
| `2B` | 10 of 3: all of the second and third rows |
| `04` `0F` `04` | 1 of 0, 3 of 3, 1 of 0 |

    . # # # .
    # # # # #
    # # # # #
    . # # # .

### Drawing one

    bitmap_draw(x0, y0, x1, y1, picture, buffer);

**`bitmap_draw` does not read the header.** It fills the rectangle it is given,
whose corners are both included, and starts on the runs at offset 4. If the
rectangle is not the size of the picture, the rows come out skewed, and the
decoder may run on into the data after it. For a picture of unknown size, take
the size from the header:

    bitmap_draw(x, y, x + header_word_0(p), y + header_word_1(p), p, buffer);

No 1 is subtracted, because the header already holds the size less one.

`bitmap_draw_mirrored` (`H'2102B8`) takes the same data and a mode: 0 as it is,
1 left to right, 2 top to bottom, 3 both.

### Where they are

- **Icons and small parts**: 171 of them, one after another, from `H'34B898`
  to `H'34FC6F`.
- **Messages**: 34 of 298 × 204 pixels, text and frame in one picture. The
  pointer table is the one `H'11B2A2` points to, indexed by message number. It
  goes on with smaller pictures, mostly 74 × 45.
- **The stitch catalogue**: records of 24 bytes from `H'500000`, one per
  pattern (the address is kept at `H'114DD2`). Each has three pictures:

  | Offset | Picture | Size |
  | --- | --- | --- |
  | `+H'08` | the button | 40 × 48, or 35 × 35 |
  | `+H'0C` | the pattern in a combination | mostly 30 high, the width varies |
  | `+H'10` | the large preview | 184 × 160, or 273 × 160 |

- **Fonts**, which are next.

### Fonts

A font is a table of pointers, one for each character from `!` (`H'21`) up,
and each glyph is a picture in this coding with a width of its own. The tables are
in RAM and the glyphs in the ROM:

    glyph = the longword at  font + 4 * character - H'84

`text_draw` (`H'21700A`) sets the glyphs next to each other with their bottom
rows level. There are four fonts, and **none has all the letters**:

| Table | Digits are | Characters in it |
| --- | --- | --- |
| `H'11936E` | 17 high | `0`–`9` `.` `V` |
| `H'1196EA` | 9 high | `0`–`9` `a` `c` `m` |
| `H'119A66` | 8 high | `0`–`9` `.` `%` `V` `f` `g` `i` `m` `n` `o` `°` |
| `H'119DE6` | 6 high | `0`–`9` `F` `m` |

A character that is not there has a null pointer, which the code does not test
for, and a space would read the longword before the table. Text outside these
sets has to be a picture. That is why V5.11's "Under external control via the
xystitch protocol" is one: `NOTICE` in `app_xystitch.c`.

## 2. Byte runs

For whole screens. It is made of 16-bit words and has no width or height:

| Offset | Size | |
| --- | --- | --- |
| 0 | 2 | number of words, **counting this one** |
| 2 | 2 each | runs: the length in the high byte, the byte to repeat in the low one |

- What is repeated is a frame buffer **byte**, four pixels. `FF 00` is 255
  bytes of `H'00`, or 1,020 light pixels; `04 AA` is 16 dark grey ones.
- A run is 1 to 255 bytes, and goes on from one row to the next.
- The lengths add up to 19,200 for a full screen. `image_load` doesn't check
  that, and writes whatever the runs say.
- It has to start at an even address, because it is read as words.

      image_load(picture, buffer);

It fills straight on from the address it is given, so it can only draw full
rows, and is used for whole screens.

The plainest one in the ROM, at `H'32E610`, starts `01 D3 FF 00 FF 00 …`: 467
words, or 934 bytes, the first runs all background.

The ROM has 56 of these. The records that describe most screens begin with a
pointer to one, followed by the rectangle to copy to the visible frame.

## 3. LZW

For the help pages, which mix drawings with text:

| Offset | Size | |
| --- | --- | --- |
| 0 | 2 | width less one, always `H'013F` |
| 2 | 2 | height less one, always `H'00EF` |
| 4 | 1 each | codes |

It is ordinary LZW with these particulars:

- Codes are always **8 bits**. There is no code to clear the dictionary and
  none to end the picture, which ends when all the pixels are there.
- The alphabet has **three** symbols. Value 1 can't be coded:

  | Code | Pixel value |
  | --- | --- |
  | 0 | 0 |
  | 1 | 2 |
  | 2 | 3 |

- New entries are numbered from 3. After entry `H'100` the numbering goes back
  to 3 and the dictionary starts again. `H'100` itself can't be reached with
  an 8-bit code.
- The code for the entry just being made is allowed, as in other LZW coders,
  and is common.
- As with pixel runs, rows are not padded, and the drawing routine doesn't
  read the header.

The first page, at `H'53FA94`, starts `01 3F 00 EF 02 03 04 05 06 …`. Code 2 is
one black pixel, 3 is the entry being made, two black pixels, 4 is three, and
so on: a black line along the top.

    bitmap_draw_lzw(0, 0, H'013F, H'00EF, picture, buffer);

The decoder works in fixed RAM: the dictionary at `H'0FF710`, 257 entries of a
prefix word, a character and a spare byte; the string just decoded, ending at
`H'0FFC12`; and three words at `H'11A858`. So only one picture can be decoded
at a time.

There are 32 pages, one after another from `H'53FA94` to `H'564F6F`. Their
pointers are entries 6 to 37 of the table that `H'11B2A6` points to. Entries 1
to 4 and 39 of the **same table** are in the byte-run coding.

## 4. One bit per pixel

Pictures of the user's own designs come from the embroidery module, over the
serial link, and are kept in RAM. They are not compressed: 1 bit per pixel,
the leftmost pixel in the highest bit, rows padded to whole bytes. A set bit is
drawn black.

| Picture | Where | Size | Drawn by |
| --- | --- | --- | --- |
| The design in the hoop | `H'1040C1` | width in **bytes** at `H'1040BC`, rows at `H'1040BD` | `module_design_bitmap` |
| One colour of the design | records from `H'104D4A` | in the record | `module_colour_bitmap` |
| Thumbnails | `H'104D4A` | 40 × 35, always 175 bytes | `module_thumb_draw` |

A **colour record** is four words and then the pixels. The next colour's
record follows straight after:

| Offset | |
| --- | --- |
| 0 | width in bytes |
| 2 | rows |
| 4 | position across, in bytes |
| 6 | position down, in rows |
| 8 | the pixels, width × rows bytes |

A module with V1 firmware sends no records. It sends one plain bitmap per
colour, each the size of the whole picture, with that size at `H'1040BE` (bytes
across) and `H'1040BF` (rows).

In a **thumbnail** the first set bit is not part of the picture. Its column says
how wide the pattern is, and the drawing routine uses it to centre the pattern
and to leave out everything from there to the right.

## Choosing a coding for a new picture

Use pixel runs. They work for any size, need no working RAM and can be used
with every drawing routine that takes a picture. They are not always the
smallest: the same pictures, coded each way, come to

| | Pixel runs | Byte runs | LZW |
| --- | --- | --- | --- |
| the 56 screens the ROM has as byte runs | 231,122 bytes | **373,024** | — |
| the 32 pages the ROM has as LZW | 258,090 bytes | 287,764 | **152,796** |

(bold: as the ROM has them). So LZW is worth its trouble for a full page of
drawings and text. Byte runs are the simplest to unpack, a fill for each run,
and not the smallest.

## Reference code

Python, without other libraries. Pixels are a `bytes` with one value (0 to 3)
for each, row by row.

```python
def word(rom, at):
    return rom[at] << 8 | rom[at + 1]


def runs_decode(rom, at):
    """Pixel runs: (width, height, pixels, address after it)."""
    width, height = word(rom, at) + 1, word(rom, at + 2) + 1
    pixels, at = bytearray(), at + 4
    while len(pixels) < width * height:
        pixels += bytes([rom[at] & 3]) * (rom[at] >> 2)
        at += 1
    return width, height, bytes(pixels), at


def runs_encode(width, height, pixels):
    out = bytearray([*divmod(width - 1, 256), *divmod(height - 1, 256)])
    i = 0
    while i < len(pixels):
        n = 1
        while n < 63 and pixels[i + n:i + n + 1] == pixels[i:i + 1]:
            n += 1
        out.append(n << 2 | pixels[i])
        i += n
    return bytes(out)


def screen_decode(rom, at):
    """Byte runs: (frame buffer bytes, address after it)."""
    count, out = word(rom, at), bytearray()
    for i in range(1, count):
        out += bytes([rom[at + 2 * i + 1]]) * rom[at + 2 * i]
    return bytes(out), at + 2 * count


def screen_encode(frame):
    out, i = bytearray(2), 0
    while i < len(frame):
        n = 1
        while n < 255 and frame[i + n:i + n + 1] == frame[i:i + 1]:
            n += 1
        out += bytes([n, frame[i]])
        i += n
    out[0:2] = divmod(len(out) // 2, 256)
    return bytes(out)


def lzw_decode(rom, at):
    """LZW: (width, height, pixels, address after it)."""
    width, height = word(rom, at) + 1, word(rom, at + 2) + 1
    strings = {0: b'\0', 1: b'\2', 2: b'\3'}
    last = strings[rom[at + 4]]
    pixels, at, new = bytearray(last), at + 5, 3
    while len(pixels) < width * height:
        code = rom[at]
        at += 1
        this = last + last[:1] if code >= new else strings[code]
        strings[new] = last + this[:1]
        pixels += this
        last = this
        new = 3 if new == 0x100 else new + 1
    return width, height, bytes(pixels[:width * height]), at


def lzw_encode(width, height, pixels):
    start = {b'\0': 0, b'\2': 1, b'\3': 2}
    out = bytearray([*divmod(width - 1, 256), *divmod(height - 1, 256)])
    codes, new, string = dict(start), 3, b''
    for value in pixels:
        longer = string + bytes([value])
        if longer in codes:
            string = longer
            continue
        out.append(codes[string])
        codes[longer] = new
        new += 1
        if new > 0x100:
            codes, new = dict(start), 3
        string = longer[-1:]
    out.append(codes[string])
    return bytes(out)


def unpack(frame):
    """Frame buffer bytes to pixels."""
    return bytes(b >> s & 3 for b in frame for s in (6, 4, 2, 0))


def save_pgm(name, width, height, pixels):
    """A picture that most viewers open."""
    with open(name, 'wb') as f:
        f.write(b'P5 %d %d 3\n' % (width, height))
        f.write(bytes(3 - p for p in pixels))
```

With the full memory dump in this folder, where the address is the offset in
the file:

```python
rom = open('MemoryDump-SewingMachine-2026-08-16_13-07-11.bin', 'rb').read()
save_pgm('bobbin.pgm', *lzw_decode(rom, 0x53FA94)[:3])
save_pgm('balance.pgm', 320, 240, unpack(screen_decode(rom, 0x30ADC0)[0]))
save_pgm('foot.pgm', *runs_decode(rom, 0x3D7F20)[:3])
```

## How this was checked

The layouts are from the drawing routines as rebuilt here: `bitmap_draw`,
`bitmap_draw_lzw` and `text_draw` in `app_screen.c`, `image_load` in
`app_boot.c`, and the `module_*` ones in `app_module.c`. The first three
codings were then tried on the V3.01 dump. All the pictures found were decoded
and coded again, with these results:

| Coding | Pictures | Came back byte for byte the same |
| --- | --- | --- |
| Pixel runs | 1,628 | all |
| Byte runs | 56 | all |
| LZW | 32 | all |

So the encoders above do what Bernina's own tool did. The count of pixel-run
pictures is of those found through the catalogue, the fonts and rows of three
or more in the ROM; there may be a few more. The one-bit pictures are only in
RAM, and are described from the code alone.
