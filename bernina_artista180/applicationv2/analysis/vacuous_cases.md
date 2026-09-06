# Twenty cases where the original does not return either

These twenty fail with "the original did not return" *and* "the rebuild did
not return". They are not evidence about the C: the V2 ROM itself runs past
eight million steps without coming back, so there is nothing for the
comparison to compare.

    item_preview_plain
    item_preview cat=05 (plain)
    item_preview cat=0F (plain)
    queue_entry_reset                       (and seven more of its family)
    pattern_reset_current (the dialog is up)
    screen_body_10 (just arrived)           (and the other stitch set)
    screen_body_17 (just arrived)           (and a plain pass)
    screen_body_18 (just arrived)           (and two more)
    screen_body_37 (a press on a colour box)

All twenty reach item_preview_plain, which is 99 instructions and lines up
with V3's exactly:

    const u32 src = REG32(item_descriptor(item) + 0x0C);
    const u16 w = header_word_0(src), h = header_word_1(src);
    const u16 x0 = 0x009A - w / 2, y0 = 0x0014 - h / 2;
    bitmap_draw(x0, y0, w + x0, h + y0, src, LCD_FRAME_A);

y0 is unsigned. A picture more than H'28 pixels tall makes it wrap to near
H'FFFF, and bitmap_draw then walks sixty-five thousand rows. The machine
would hang the same way; nothing here is wrong with the reconstruction.

What is wrong is the case. The item number each one seeds was chosen against
V3's pattern data, and in this image the descriptor at that number points at
a picture of a different size. Putting them right means picking item numbers
out of the V2 catalogue rather than translating V3's, which is a data job
rather than a code one and has not been done.

They are left in the spec, and counted as failures, rather than removed:
removing them would flatter the score for a reason that has nothing to do
with the C being right.
