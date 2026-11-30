/* The artista 180 application, rebuilt in C: the item index, the
 * configuration block, and writing the settings back.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* ---- the item index ----------------------------------------------------
 * H'20EA48. Builds the lists the menus are drawn from.
 *
 * There is a table of descriptors, H'18 bytes each, at the address held in
 * H'110D1E -- H'500000 on this machine. Byte H'17 of each is its category,
 * and the first two longwords are two pointers to its data; which of the two
 * is the live one depends on the configuration byte, so a machine without
 * the embroidery module sees a different set.
 *
 * The table is walked four times, once per list, taking a different range of
 * categories each time:
 *
 *   below H'10, H'12 and above, exactly H'11, exactly H'10
 *
 * Each list is a count followed by that many table indices, and each is laid
 * down immediately after the one before, with its address left in a chain of
 * pointers for whoever draws from it.
 *
 * Two things about the walk are easy to get wrong, and both were:
 *
 *  - Category 2 is not an entry to pass over, it is where the table ends.
 *    On this machine that is index 959, so the walk stops well short of the
 *    1024 the loop bound allows, and the stale entries beyond it stay out of
 *    the lists.
 *  - Entries are grouped in fives -- a menu row -- and a change of category
 *    pads out to a row boundary before starting the next. Category 1 is
 *    never listed at all.
 */
/* H'20EA98, H'20EBBC, H'20ECFA and H'20EE38 hold H'0F, H'11, H'10 and H'0F:
 * all four categories run one lower than V2's H'10, H'12, H'11 and H'10,
 * the same shift the category numbering carries everywhere else here. */
/* ADDRESS IS RIGHT, and none of the four is an entry: they are the four CMP
 * constants inside scan_items, H'20EA48, which is where V1 asks this
 * question -- 80, 372, 690 and 1008 bytes in. The C has one routine because
 * the four tests are the same shape; V1 writes the test out at each of the
 * four walks. tools/claimedaddr.py reports the first of them "unreached"
 * for that reason, and there is nothing to reach. */
static int category_wanted(u8 category, int list)
{
    switch (list) {
    case LIST_BELOW_10:  return category < 0x0F;
    case LIST_12_AND_UP: return category >= 0x11;
    case LIST_EXACTLY_11: return category == 0x10;
    default:             return category == 0x0F;
    }
}

static int item_wanted(u32 table, int i, u8 category, int list)
{
    const u32 entry = table + (u32)ITEM_STRIDE * (u32)i;

    if (category == 0) return 0;
    if (!category_wanted(category, list)) return 0;

    /* Which of the two pointers counts depends on how the machine is
     * configured; an entry with no data behind it is not listed. */
    return (CONFIG_BLOCK == CONFIG_ALT_POINTER ? REG32(entry)
                                               : REG32(entry + 4)) != 0;
}

/* Where a walk's stores go. [slot] of nought is the first walk, which has
 * the base as an immediate -- H'20EB14 is MOV.W R5,@(H'119E48:24,ER6).
 * The other three read it out of the pointer the walk before them left:
 * H'20EC50, H'20ECF0 and H'20EE2E are MOV.L @H'11A650, @H'11A654 and
 * @H'11A658, and they are inside the store, re-read EVERY time.
 *
 * That is not a detail. The second list is long enough to run past
 * H'11A650 -- its own pointer -- and write an item index over the top of
 * it, and from that store on the base has MOVED. The C held the base in a
 * local, so the overrun changed nothing and the third and fourth lists
 * landed H'460000 away from the original's. Two hundred and eighty-six
 * bytes of difference, and scan_items was being written off as a
 * representation difference in the pointers. */
/* ADDRESS IS RIGHT, and not an entry: 204 bytes into scan_items, H'20EA48.
 * V1 has no routine here either -- the four MOV.L sites the paragraph above
 * names are the whole of it, one at each list. */
static u32 list_base(u32 slot)
{
    return slot == 0 ? MENU_LIST : REG32(slot);
}

static u16 build_item_list(u32 slot, int which)
{
    const u32 table = ITEM_TABLE;
    u16 count = 0;
    u8 previous = REG8(table + ITEM_CATEGORY);   /* entry zero's category */
    int i;

    for (i = 0; i < ITEM_LIMIT; i++) {
        const u8 category =
            REG8(table + (u32)ITEM_STRIDE * (u32)i + ITEM_CATEGORY);

        /* H'20EA86 goes straight to the configuration test: there is no
         * terminator here, and the walk runs the whole H'400. V2 stops on
         * category H'02. */
        if (!item_wanted(table, i, category, which)) continue;

        if (category == previous) {
            if (category != ITEM_CAT_UNLISTED) {
                count++;
                REG16(list_base(slot) + 2 * count) = (u16)i;
            }
        } else if (category == ITEM_CAT_UNLISTED ||
                   previous == ITEM_CAT_UNLISTED) {
            /* A change involving category 1 starts nothing; only a run that
             * was already category 1 continues into the new one.
             *
             * Two bytes of the rebuild are dead here and cannot be
             * otherwise: gcc asks the two questions separately, so
             * H'200CE8 is the path where the category and the previous
             * category are BOTH H'01 -- which the `category == previous'
             * test above has already taken. */
            if (previous == ITEM_CAT_UNLISTED) {
                count++;
                REG16(list_base(slot) + 2 * count) = (u16)i;
                previous = category;
            }
        } else {
            const u16 used = count % MENU_ROW;
            if (used != 0) {
                u16 pad;
                for (pad = 1; (MENU_ROW - used) >= pad; pad++) {
                    count++;
                    REG16(list_base(slot) + 2 * count) = 0;
                }
            }
            count++;
            REG16(list_base(slot) + 2 * count) = (u16)i;
            previous = category;
        }
    }

    REG16(list_base(slot)) = count;
    return count;
}

/* H'20EA48. The four lists built one after another.
 *
 * What the original leaves in the three pointers is the OFFSET from
 * H'119E48, not the address: every store is `MOV.L ER6,@H'11A65x` with ER6
 * the running offset, and every reader is `@(H'119E48:24,ER5)`. The top
 * half of that register is whatever the arithmetic left in it, so the
 * pointers do not read as addresses at all -- the one case here still
 * differs on those four bytes. This build keeps absolute addresses, which
 * is the same thing to every reader in it. */
void scan_items(void)
{
    u16 n;

    /* Each pointer is worked out from the one before as it stands AFTER
     * that walk, not from a running local: H'20ECAC and H'20EDEA read
     * H'11A650 and H'11A654 back out of memory. The offset is a sixteen-bit
     * 2 * (count + 1) sign-extended, which is what H'20ECA4..H'20ECAA
     * does. */
    n = build_item_list(0x00000000UL, LIST_BELOW_10);
    MENU_LIST_2_PTR = MENU_LIST + (u32)(long)(short)(u16)(2 * (n + 1));

    n = build_item_list(0x0011A650UL, LIST_12_AND_UP);
    MENU_LIST_3_PTR =
        MENU_LIST_2_PTR + (u32)(long)(short)(u16)(2 * (n + 1));

    n = build_item_list(0x0011A654UL, LIST_EXACTLY_11);
    MENU_LIST_4_PTR =
        MENU_LIST_3_PTR + (u32)(long)(short)(u16)(2 * (n + 1));

    build_item_list(0x0011A658UL, LIST_EXACTLY_10);
}

/* H'20D99E. Brings the display up: the controller itself, the buffers
 * cleared, and the touch calibration moved out of flash into RAM where the
 * rest of the code reads it.
 *
 * The case named H'2083AA, which is a two-instruction wait on H'119DB7 and
 * nothing to do with the display. H'20D99E is the entry -- PUSH.L ER5,
 * PUSH.L ER6, then JSR lcd_controller_init -- and H'20DA22, H'20DA26 and
 * H'20DA2A are splash_and_config, scan_items and display_init_223010 in
 * that order, which is what settles it.
 *
 * V2 fills six slots of the table at H'119E40 here. V1 fills TWO, and they
 * are in this routine after all: H'20DA56 and H'20DA64 put H'1113E2 and
 * H'11159E in the first two, right after asking first_item_of_category for
 * category 2. The earlier reading had them belonging to "whatever routine
 * H'20DA34 is" -- it is this one. Slots 2 to 5 are never written, and the
 * eleven TABLE_* constants the port carried in app.h were V2's and matched
 * neither; they are gone.
 *
 * V1 does not call build_tables; the C's is empty, so the call is left
 * where it is rather than pretending to a difference. */
void display_init(void)
{
    build_tables();
    lcd_controller_init();
    REG8(0x0011A661UL) = 0x01;

    lcd_buffer_fill(LCD_FRAME_A, 0x00);
    lcd_buffer_fill(LCD_FRAME_B, 0x00);
    lcd_buffer_fill(LCD_FRAME_C, 0x00);

    TOUCH_CAL_X_SCALE = FLASH_CAL_X_SCALE;
    TOUCH_CAL_Y_SCALE = FLASH_CAL_Y_SCALE;
    TOUCH_CAL_X_OFFSET = FLASH_CAL_X_OFFSET;
    TOUCH_CAL_Y_OFFSET = FLASH_CAL_Y_OFFSET;

    splash_and_config();
    scan_items();
    display_init_223010();

    /* The tail: pick the item the machine starts on, and gather the
     * settings the drawing code reads from the H'11B2xx block. The two
     * copies of the chosen position are what the display and the menu each
     * look at. */
    {
        /* H'20DA38 asks for category 2, not 3. */
        const u16 selected = first_item_of_category(0x02, MENU_LIST);

        REG16(0x0011A6C4UL) = 1;
        REG16(0x0011A6C2UL) = 1;
        REG32(0x00119E40UL) = 0x001113E2UL;
        REG32(0x00119E44UL) = 0x0011159EUL;
        REG16(0x0011AED6UL) = REG16(0xFFFEE0UL);
        REG16(0x0011AED8UL) = REG8(0xFFFEFDUL);   /* a byte, widened */
        REG8(0x0011AEDAUL) = REG8(0xFFFEE4UL);
        REG8(0x0011AEDBUL) = REG8(0xFFFEE7UL);
        REG8(0x0011AEDCUL) = REG8(0xFFFEEAUL);
        REG16(0x0011AEDEUL) = selected;
        REG16(0x0011A6C0UL) = selected;
        /* H'20DABC stores H'115883 and nothing else: the second store, of
         * H'11588E over the top of it, is V2's. */
        REG8(0x0011AEE0UL) = REG8(0x00115883UL);
        REG8(0x0011AEE1UL) = 0x01;
        REG8(0x0011AEE2UL) = 0x00;

        finish_22950C();
    }
}

void set_flash_page_buffer(void)
{
    REG32(0xFFFD10UL) = FLASH_PAGE_BUFFER;
}

/* H'206484. The external bus, the shadows of the write-only registers, and
 * two device latches.
 *
 * Registers that cannot be read back have their intended value kept in RAM
 * from H'FFFD30 upwards, and this lays down the starting set. H'FFFD30 is
 * the one for port 4's data direction -- the I2C driver above reads and
 * writes it on every transfer -- and the rest are the same idea for other
 * registers.
 *
 * The last two are not shadows of on-chip registers but of latches out on
 * the bus at H'0A0000 and H'0C0000: each is written for real and then
 * remembered, because reading one back returns whatever the hardware drives
 * rather than what was last asked for.
 */
void port_shadows_init(void)
{
    bus_init();

    REG8(0xFFFD30UL) = 0x00;    /* port 4 data direction */
    REG8(0xFFFD31UL) = 0xFF;
    REG8(0xFFFD32UL) = 0x80;
    REG8(0xFFFD33UL) = 0xFC;
    REG8(0xFFFD34UL) = 0xC3;
    REG8(0xFFFD35UL) = 0x00;
    REG8(0xFFFD36UL) = 0xF0;
    REG8(0xFFFD37UL) = 0x00;

    REG8(0x0A0000UL) = 0x05;
    REG8(0xFFFD38UL) = 0x05;

    REG8(0x0C0000UL) = 0x01;
    REG8(0xFFFD39UL) = 0x01;
}

/* ---- the configuration block in flash -----------------------------------
 * H'57FF80 holds the machine's persistent settings: a stamp, two counters,
 * a handful of single-byte choices, and at H'57FFB0 a copy of the firmware
 * version string that last ran. It is in the application flash, so changing
 * anything in it means a flash write, which is why this is the only part of
 * the bring-up that calls back into the boot ROM for something other than a
 * delay.
 *
 * The block in this machine's image reads
 *
 *   B4 A5 | 00 00 21 2B | 00 2B EF C0 | 03 70 | 0F CE 0C 08 | 53 53 | 32
 *
 * against the factory values written below -- so the two counters have run,
 * and four of the choices have been changed by use. H'57FF90 and H'57FF91
 * are the pair config_to_eeprom copies into the settings store.
 */

/* H'23725A. The ROM's own strcmp. Returns zero, or the difference of the
 * first pair of bytes that differ, taken unsigned and widened to a signed
 * word. */
short str_compare(const char *a, const char *b)
{
    while (*a == *b) {
        if (*a++ == 0) return 0;
        b++;
    }
    return (short)((u8)*a - (u8)*b);
}

/* H'2372C8. The ROM's own strlen. */
u32 str_length(const char *s)
{
    const char *p = s;

    while (*p != 0) p++;
    return (u32)(p - s);
}

/* ---- writing the settings back out ------------------------------------
 * H'218DC0 and the five routines it calls. This is the whole of what the
 * machine keeps across a power cycle, put back into flash in one go:
 *
 *   H'57EED6  seven blocks of H'22 bytes, from H'111734 upwards
 *   H'57EFC4  a word, always 1
 *   H'57EFC6  the splash flag
 *   H'57EFC8  H'12 bytes of beep settings
 *   H'57EFC7  a byte, always 1
 *   H'57FF8A -> H'57FF94, and three single bytes in the machine block
 *
 * Bit 5 of H'110D05 stands for "flash is being written", and is up across
 * the whole of it -- the same bit config_block_check raises.
 *
 * The argument decides how far the reset goes. Non-zero clears the pattern
 * queue and the cache as well, which is what config_block_check asks for
 * when it finds a flash that has never been written.
 */

/* H'2012F2. Bit 7 cleared on byte H'16 of every item descriptor, and the
 * byte at H'0E4010 + H'10 * index zeroed with it. Read-modify-write through
 * a one-byte local, because the flash writer takes an address to copy from.
 *
 * The loop stops one short of the full 1024: CMP.W #H'3FF followed by BCC
 * leaves at index H'3FF, so the last descriptor keeps its bit. */
void item_flags_clear(void)
{
    u16 i;

    FLASH_BUSY |= 0x20;

    for (i = 0; i < 0x03FF; i++) {
        const u32 field = ITEM_TABLE + (u32)ITEM_STRIDE * (u32)i + 0x16;
        u8 b;

        REG8(0x00115DAEUL + ((u32)(u16)(i << 4))) = 0x00;

        b = (u8)(REG8(field) & ~0x80);
        rom_flash_write(&b, field, 1);
    }

    /* H'201370. V1 ends by loading the variant's parameters; the bit this
     * put up in H'115C82 is V2's. */
    FLASH_BUSY &= (u8)~0x20;
    sew_variant_load();
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is user_items_reset, which nothing
 * calls. H'210D7E is V2's, and so is the H'11AE2A the routine indexes
 * through -- V1 names that word nowhere in its image.
 *
 */
/* H'210D7E. The run length in field H'14 of the descriptor the item lists
 * are built from -- the terminator's own descriptor, whose index sits in
 * H'11AE2A.
 *
 * A descriptor is H'18 bytes and the flash writer works on whole blocks, so
 * the descriptor is copied into a local, one field is changed, and the whole
 * thing goes back. The copy is six longwords, which is where the H'18 comes
 * from. */
void item_run_length_set(u16 length)
{
    u8  copy[0x18];
    u32 entry = ITEM_TABLE + (u32)ITEM_STRIDE * (u32)(short)REG16(ITEM_BASE_INDEX);
    int i;

    for (i = 0; i < 6; i++) {
        *(u32 *)&copy[4 * i] = REG32(entry + 4 * (u32)i);
    }
    *(u16 *)&copy[0x14] = length;

    FLASH_BUSY |= 0x20;
    entry = ITEM_TABLE + (u32)ITEM_STRIDE * (u32)(short)REG16(ITEM_BASE_INDEX);
    rom_flash_write(copy, entry, 0x18);
    FLASH_BUSY &= (u8)~0x20;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: nothing in the C calls it, and H'21E1F2 is V2's --
 * in V1 it is in the middle of screen H'03's own block.
 *
 * One user pattern left, and the lists rebuilt round it. */
void user_items_reset(void)
{
    item_run_length_set(0x0001);
    display_init_223010();
}

/* H'218FEE. The factory beep settings -- eight pairs, "does it beep" and
 * "how many times", in the order message_beep indexes them. Built in a
 * local and written as one H'10-byte block.
 *
 * EIGHT identical pairs of H'00, H'01 and nothing else: the frame is H'10
 * bytes, the loop runs to seven and the write is H'10 long. V2 has nine
 * pairs in an H'12-byte block and then overwrites five of them, which is
 * where its H'02s and H'03 come from. */
void beep_defaults_write(void)
{
    u8 d[0x10];
    int i;

    for (i = 0; i <= 7; i++) {
        d[2 * i]     = 0x00;
        d[2 * i + 1] = 0x01;
    }

    rom_flash_write(d, 0x0057B0F4UL, 0x10);
}

/* H'218F9A. The item list put back to one entry and written to flash: the
 * H'802 bytes at H'11A6D2 zeroed, the count and the first entry both set
 * to one, and the block programmed at H'57A800.
 *
 * V2's settings_save calls stitch_records_clear here instead -- the first
 * byte of each of 1024 records at H'57C6D6 -- and the C had that call.
 * H'218F9A is nothing like it. */
void item_list_reset(void)
{
    mem_set(0x0011A6D2UL, 0x00, 0x0802);
    REG16(0x0011A6D2UL) = 0x0001;
    REG16(0x0011A6D4UL) = 0x0001;
    rom_flash_write((const void *)0x0011A6D2UL, 0x0057A800UL, 0x0802);
}

/* H'201A16. The first byte of each of 1024 ten-byte records at H'57C6D6,
 * zeroed. This one does run the whole 1024: BHI, not BCC.
 *
 * Nothing in this build calls it: V2's only caller is settings_save, and
 * V1's calls item_list_reset there. */
/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere, and the record base is V2's: V1's pattern records
 * are the TEN-byte block at H'57D000 -- pattern_defaults_load,
 * pattern_settings_write and the four default-restores are its only users
 * -- and H'57C6D6 is named nowhere in V1's image. H'201A16 is V2's address
 * as well.
 */
void stitch_records_clear(void)
{
    u8  zero = 0x00;
    u16 i;

    FLASH_BUSY |= 0x20;
    for (i = 0; i <= 0x03FF; i++) {
        rom_flash_write(&zero, 0x0057C6D6UL + 10UL * (u32)i, 1);
    }
    FLASH_BUSY &= (u8)~0x20;
}

/* H'223B40. The pattern queue and the two caches beside it, cleared in RAM
 * and then written down over the copies in flash. */
void queue_clear_to_flash(void)
{
    mem_set(0x0011AFE4UL, 0x00, 0x07D2);
    mem_set(0x0011B7B6UL, 0x00, 0x32D5);
    mem_set(0x0011EA8CUL, 0x00, 0x0400);

    rom_flash_write((const void *)0x0011B7B6UL, 0x00568000UL, 0x32D5);
    rom_flash_write((const void *)0x0011EA8CUL, 0x0056B2D6UL, 0x0400);
}

/* H'218DC0. One call before the flash is held busy, not two: V2 asks
 * user_items_reset as well. */
void settings_save(u8 clear_queue)
{
    u8  b;
    u16 w;
    int i;

    item_flags_clear();

    FLASH_BUSY |= 0x20;

    for (i = 0; i < 7; i++) {
        rom_flash_write((const void *)(0x00111734UL + 0x22UL * (u32)i),
                        0x0057B002UL + 0x22UL * (u32)i, 0x22);
    }

    w = 0x0001; rom_flash_write(&w, 0x0057B0F0UL, 2);
    b = 0x01;   rom_flash_write(&b, 0x0057B0F2UL, 1);

    beep_defaults_write();
    item_list_reset();

    if (clear_queue != 0) queue_clear_to_flash();

    rom_flash_write((const void *)0x0057FF8AUL, 0x0057FF94UL, 2);
    /* H'218F54. One write, of H'01: V2 writes H'08 there first. */
    b = 0x01;   rom_flash_write(&b, 0x0057B0F3UL, 1);
    b = 0x32;   rom_flash_write(&b, 0x0057FF92UL, 1);

    FLASH_BUSY &= (u8)~0x20;
}

void config_block_check(void)
{
    u8  b;
    u16 w;
    u32 l;

    FLASH_BUSY |= 0x20;

    if (CONFIG_STAMPED != 0xA5) {
        settings_save(0x01);

        b = 0xB4; rom_flash_write(&b, 0x57FF80UL, 1);
        l = 0;    rom_flash_write(&l, 0x57FF82UL, 4);
        l = 0;    rom_flash_write(&l, 0x57FF86UL, 4);
        w = 0x0370; rom_flash_write(&w, 0x57FF8AUL, 2);
        w = 0x0370; rom_flash_write(&w, 0x57FF94UL, 2);
        b = 0x0F; rom_flash_write(&b, 0x57FF8CUL, 1);
        b = 0x8C; rom_flash_write(&b, 0x57FF8DUL, 1);
        b = 0x08; rom_flash_write(&b, 0x57FF8EUL, 1);
        /* H'206186 goes straight on to H'57FF90. V2's H'208146 writes H'08
         * to H'57B0F3 between the two, and the port had it; V1 writes that
         * byte only in settings_save, and with H'01. */
        b = 0x40; rom_flash_write(&b, 0x57FF90UL, 1);
        b = 0x40; rom_flash_write(&b, 0x57FF91UL, 1);
        b = 0x32; rom_flash_write(&b, 0x57FF92UL, 1);

        /* Ten bytes, which is "NMMV03.01" and its terminator exactly. */
        rom_flash_write((const void *)APP_IDENTITY, CONFIG_VERSION, 10);

        /* A settle after programming that does not settle. The loop leaves
         * on the first pass, because what it tests is the value of the
         * counter before the increment rather than after it, and that is
         * zero. The 50000 it was meant to count to is still computed, into
         * a result nothing reads. Left as it is: it costs five
         * instructions and the flash has finished by now anyway. */
        {
            u16 i = 0;
            while (i++ != 0)
                (void)(i == 50000);
        }

        b = 0xA5; rom_flash_write(&b, 0x57FF81UL, 1);
    } else if (str_compare((const char *)CONFIG_VERSION,
                           (const char *)APP_IDENTITY) != 0) {
        settings_save(0x01);
        rom_flash_write((const void *)APP_IDENTITY, CONFIG_VERSION,
                        str_length((const char *)APP_IDENTITY) + 1);
    }

    FLASH_BUSY &= (u8)~0x20;
}

/* H'20419A. Two pins turned round to inputs: P8 bit 1 and P4 bit 5. Each is
 * cleared in the shadow, written through to the register, and put back. */
void pins_to_input_2061A0(void)
{
    u8 v;

    v = (u8)(P8DDR_SHADOW & (u8)~0x02);
    P8DDR = v;
    P8DDR_SHADOW = v;

    v = (u8)(P4DDR_SHADOW & (u8)~0x20);
    P4DDR = v;
    P4DDR_SHADOW = v;
}

/* H'207AAE. Port B and the input trim.
 *
 * Bits 0 and 1 of port B and bits 2 to 5 of port C become inputs; P4 bit 4
 * becomes an output; bit 7 of the latch at H'0A0000 goes low. Each bit is
 * written through to the register on its own rather than the byte being
 * assembled first, which is what the original does and what matters if any
 * of those pins is watched rather than merely sampled.
 */
void port_b_init(void)
{
    u8 v;

    v = (u8)(PBDDR_SHADOW & (u8)~0x01); PBDDR = v;
    v = (u8)(v             & (u8)~0x02); PBDDR = v;
    PBDDR_SHADOW = v;

    v = (u8)(PCDDR_SHADOW & (u8)~0x04); PCDDR = v;
    v = (u8)(v            & (u8)~0x08); PCDDR = v;
    v = (u8)(v            & (u8)~0x10); PCDDR = v;
    v = (u8)(v            & (u8)~0x20); PCDDR = v;
    PCDDR_SHADOW = v;

    v = (u8)(P4DDR_SHADOW | 0x10);
    P4DDR = v;
    P4DDR_SHADOW = v;

    v = (u8)(LATCH_A_SHADOW & (u8)~0x80);
    LATCH_A = v;
    LATCH_A_SHADOW = v;

    REG8(0x00119DDAUL) = 0;

    INPUT_TRIM = SETTING_TRIM;
    if (INPUT_TRIM <= 0x0A || INPUT_TRIM >= 0xF5) INPUT_TRIM = 0x32;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is queue_items_renumber, which is
 * itself unreachable.
 *
 * H'200D44 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'200D44. One pattern's three side records copied onto another's slot.
 *
 * A pattern carries three things besides its descriptor: a four-byte record
 * at H'57B6D6, a ten-byte one at H'57C6D6 and the sixteen-byte working copy
 * at H'0E4010. The first two are in flash and go back through the boot
 * ROM's writer, so they are read into a frame first; the third is ordinary
 * RAM and is copied straight across.
 *
 * H'110D05 bit 5 is up while the flash is being written, which is what the
 * millisecond handler looks at to leave the bus alone.
 *
 * Every index is multiplied as a word and used without sign extension, so a
 * pattern number past H'0FFF wraps rather than running off the tables.
 */
void item_records_copy(u16 from, u16 to)
{
    u32 head;
    u16 tail[5];
    u32 at;
    u8 n;

    head = REG32(0x0057D000UL + (u32)(u16)((u16)(from << 2)));

    at = 0x0057C6D6UL + (u32)(u16)((u16)(10 * from));
    for (n = 0; n < 5; n++) {
        tail[n] = REG16(at);
        at += 2;
    }

    {
        u32 src = STITCH_WORKING + (u32)(u16)((u16)(from << 4));
        u32 dst = STITCH_WORKING + (u32)(u16)((u16)(to << 4));

        for (n = 4; n != 0; n--) {
            REG32(dst) = REG32(src);
            src += 4;
            dst += 4;
        }
    }

    FLASH_BUSY |= 0x20;
    rom_flash_write(&head, 0x0057D000UL + (u32)(u16)((u16)(to << 2)), 4);
    rom_flash_write(tail, 0x0057C6D6UL + (u32)(u16)((u16)(10 * to)), 0x0A);
    FLASH_BUSY &= (u8)~0x20;
}
