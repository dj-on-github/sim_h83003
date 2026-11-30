/* The artista 180 application, rebuilt in C: the queue's own list and
 * records, its ranges, and what a press does.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* ---- the queue's own list ----------------------------------------------
 * H'210BF6, H'218D66 and the two little stores below them.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are queue_entry_delete and
 * queue_run_extra, and both of those are unreachable as well. H'210BF6 is
 * V2's and in V1 is in the middle of status_bar_refresh; H'11AE2A and
 * H'11B08A, the two bounds it reads, are V2's RAM -- V1 names neither
 * anywhere in its image.
 *
 * How many entries at [from] and after it are category 1 -- the ones
 * build_item_list leaves out -- plus one. */
u16 queue_run_length(u16 from)
{
    u16 n = 0x0001;
    short at = (short)from;

    for (;;) {
        const short end = (short)(REG16(0x0011AE2AUL) + REG16(0x0011B08AUL));

        at++;
        if (at > end) break;
        if (REG8(ITEM_TABLE +
                 (u32)(long)(short)(u16)(ITEM_STRIDE * (u16)at) + 0x17) != 0x01) {
            break;
        }
        n++;
    }
    return n;
}

/* H'218D66. One value inserted into a counted list of words: the tail is
 * shifted up by one and the count goes up with it. The length handed to the
 * move is worked out from the count *before* the insert, so the word being
 * overwritten is included in what is moved. */
void list_insert(u16 *list, u16 at, u16 value)
{
    const u32 base = (u32)list;
    const u32 n = (u32)(u16)((u16)(REG16(base) - at + 1) << 1);
    const u32 slot = base + (u32)(long)(short)(u16)((u16)(at << 1));

    mem_move((void *)(slot + 2), (const void *)slot, n);
    REG16(slot) = value;
    REG16(base) = (u16)(REG16(base) + 1);
}

/* DELETED: beep_record_byte.
 *
 * It was queue_put_byte10 a second time: the same body, the same address
 * H'222B40, and no caller at all. queue_put_byte10 keeps the address, with
 * twelve cases on it. The four this one carried are dropped with it.
 */

/* H'22281C. A word split into the two bytes at H'11B7B6, low half first.
 *
 * The high half is read back off the stack rather than out of the register,
 * which is what makes the order look the wrong way round in the listing. */
void beep_pair_store(u16 v)
{
    REG8(0x0011B7B6UL) = (u8)v;
    REG8(0x0011B7B7UL) = (u8)(v >> 8);
}

void queue_put_number(u16 rec, u16 v)          /* H'222870: ten bits, bytes 0-1 */
{
    REG8(QREC(rec) + 0) = (u8)v;
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) & 0xFC);
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) |
                               (u8)((u8)(v >> 8) & 0x03));
}

void queue_put_mid4(u16 rec, u8 v)             /* H'2228C4: byte 1 bits 2-5 */
{
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) & 0xC3);
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) |
                               (u8)((u8)(v << 2) & 0x3C));
}

void queue_put_bit6(u16 rec, u8 v)             /* H'222910: byte 1 bit 6 */
{
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) & (u8)~0x40);
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) | v);
}

void queue_put_bit7(u16 rec, u8 v)             /* H'222956: byte 1 bit 7 */
{
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) & (u8)~0x80);
    REG8(QREC(rec) + 1) = (u8)(REG8(QREC(rec) + 1) | v);
}

void queue_put_byte2(u16 rec, u8 v) { REG8(QREC(rec) + 2) = v; }  /* H'22299C */
void queue_put_byte3(u16 rec, u8 v) { REG8(QREC(rec) + 3) = v; }  /* H'2229BC */
void queue_put_byte5(u16 rec, u8 v) { REG8(QREC(rec) + 5) = v; }  /* H'222A24 */
void queue_put_byte6(u16 rec, u8 v) { REG8(QREC(rec) + 6) = v; }  /* H'222A44 */
/* NOT PLACED, both of them. H'229010 and H'22904C are V2's addresses,
 * carried into this file by the port and never translated: in V1 both land
 * in the middle of the serial transmit handler -- H'229010 is AND.B #H'C0
 * followed by a BSR to link_send_stop -- and a case entering either does
 * not return. The SETTERS two lines up were translated and have cases;
 * where V1 keeps the readers, if it keeps them at all, is open. */
u8 queue_get_byte5(u16 rec) { return REG8(QREC(rec) + 5); }
/* NOT ENTERED BY ANY CASE. Nothing in the C calls it. */
u8 queue_get_byte6(u16 rec) { return REG8(QREC(rec) + 6); }
void queue_put_byte10(u16 rec, u8 v) { REG8(QREC(rec) + 10) = v; } /* H'222B40 */

/* The readers that pair with the writers above. Each one is the same shape:
 * the record's own byte, masked down to the field, and handed back with the
 * field still in place rather than shifted down to zero -- except H'222B40,
 * which is the one field wide enough to need shifting. */
/* NOT PLACED: H'228EC8 is V2's, and in V1 it is a text_draw call inside
 * the transmit handler. */
u8 queue_get_bit6(u16 rec)  { return (u8)(REG8(QREC(rec) + 1) & 0x40); }
/* NOT PLACED. H'22299C is a SETTER -- it writes the byte at H'11B7B8 of the
 * record from a stack argument -- and so is the H'222A24 queue_get_low6
 * carried; both are members of a run of thirteen one-byte setters at
 * H'22299C, H'2229BC, ... two apart in the record. The three cases each had
 * were running those and reading back H'FF. V1's getters are elsewhere. */
u8 queue_get_bit7(u16 rec)  { return (u8)(REG8(QREC(rec) + 1) & 0x80); }
/* NOT PLACED, all three: H'229214, H'2290AE and H'229114 are V2's, and in
 * V1 every one of them is inside the transmit handler. */
u8 queue_get_top3(u16 rec)  { return (u8)(REG8(QREC(rec) + 4) & 0x80); }
/* NOT ENTERED BY ANY CASE. Its one caller is queue_panel_draw,
 * which is never entered. */
u8 queue_get_low2(u16 rec)  { return (u8)(REG8(QREC(rec) + 7) & 0x03); }
/* NOT ENTERED BY ANY CASE. Its one caller is queue_panel_draw,
 * which is never entered -- the same reason the other queue getters
 * above are out of reach. */
u8 queue_get_bit3(u16 rec)  { return (u8)(REG8(QREC(rec) + 7) & 0x08); }
/* NOT PLACED -- H'222B40 is queue_put_byte10, and V1 has no read-only
 * high-nibble getter: every read of H'11B7BD in the image is part of a
 * read-modify-write. The three cases that named it are dropped. */
u8 queue_get_high4(u16 rec)
{
    return (u8)((u8)(REG8(QREC(rec) + 7) >> 4) & 0x0F);
}

void queue_put_low6(u16 rec, u8 v)             /* H'2229DC: byte 4 bits 0-5 */
{
    REG8(QREC(rec) + 4) = (u8)(REG8(QREC(rec) + 4) & 0xC0);
    REG8(QREC(rec) + 4) = (u8)(REG8(QREC(rec) + 4) | (u8)(v & 0x3F));
}

/* H'222B60: byte 4 bit 7 -- and only bit 7, though what is or'd in is three
 * bits wide. The value is rotated right three times, so its bottom three
 * bits arrive at the top, and then masked to H'E0. */
void queue_put_top3(u16 rec, u8 v)
{
    u8 k = v;
    u8 i;

    REG8(QREC(rec) + 4) = (u8)(REG8(QREC(rec) + 4) & (u8)~0x80);
    for (i = 0; i < 3; i++) k = (u8)((u8)(k >> 1) | (u8)(k << 7));
    REG8(QREC(rec) + 4) = (u8)(REG8(QREC(rec) + 4) | (u8)(k & 0xE0));
}

void queue_put_low2(u16 rec, u8 v)             /* H'222A64: byte 7 bits 0-1 */
{
    REG8(QREC(rec) + 7) = (u8)(REG8(QREC(rec) + 7) & 0xFC);
    REG8(QREC(rec) + 7) = (u8)(REG8(QREC(rec) + 7) | v);
}

void queue_put_bit3(u16 rec, u8 v)             /* H'222AAA: byte 7 bit 3 */
{
    REG8(QREC(rec) + 7) = (u8)(REG8(QREC(rec) + 7) & (u8)~0x08);
    REG8(QREC(rec) + 7) = (u8)(REG8(QREC(rec) + 7) | (u8)(v >> 1));
}

void queue_put_high4(u16 rec, u8 v)            /* H'222AF2: byte 7 bits 4-7 */
{
    REG8(QREC(rec) + 7) = (u8)(REG8(QREC(rec) + 7) & 0x0F);
    REG8(QREC(rec) + 7) = (u8)(REG8(QREC(rec) + 7) | (u8)(v << 4));
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Six of a pattern's parameters read out of the catalogue and put into a
 * queue record, one getter and one setter each. Every getter is called with
 * its "use the working copy" flag set.
 *
 * V1 has no such routine: queue_record_fill, its only caller, writes the
 * six fields itself and takes them off the panel ports -- H'FFFEEA,
 * H'FFFEE7, H'FFFEE4, H'FFFEEC, H'FFFEFB and H'FFFEFC -- rather than out
 * of the catalogue, and the two sentinel arms write the number alone.
 *
 * Its eight cases named H'222870, which is queue_put_number: the original
 * there writes the low byte to byte 0 and the top two bits to byte 1, and
 * takes the same (rec, number) pair the cases pass. They are repointed to
 * queue_put_number, which is what they were really exercising. */
void queue_put_params(u16 rec, u16 pattern)
{
    queue_put_mid4 (rec, stitch_param_4(pattern, 0x01));
    queue_put_byte2(rec, stitch_param_2(pattern, 0x01));
    queue_put_byte3(rec, stitch_param_1(pattern, 0x01));
    queue_put_low6 (rec, stitch_param_5(pattern, 0x01));
    queue_put_byte5(rec, stitch_param_6(pattern, 0x01));
    queue_put_byte6(rec, stitch_param_7(pattern, 0x01));
}

/* H'222D30. The first entry's pattern number, one on, put back. */
void queue_number_bump(void)
{
    beep_pair_store((u16)(queue_entry_number_first() + 1));
}

/* H'222BCE. One queue record filled in from the machine's current state.
 *
 * Two flags at H'1158E2 and H'1158E3 stand for "nothing here" and "the end
 * of a group": either one writes the two sentinel numbers H'3FF and H'3FE
 * into the record and into its parameters, clears the flag, and stops. The
 * record is zeroed first either way.
 *
 * Otherwise the pattern number goes in and then THIRTEEN fields straight
 * off the panel ports, and finally the byte H'222BAE answered at the top --
 * which is why that call comes first and its answer is carried all the way
 * down.
 *
 * V2 writes six of those thirteen through a routine of its own that reads
 * them out of the pattern's catalogue entry instead, and calls it a fourth
 * time in each sentinel arm; V1 has neither the routine nor the catalogue
 * read. The order is V1's: byte 1's middle four bits go in before its two
 * flag bits, where V2's helper puts them in afterwards. */
void queue_record_fill(u16 rec)
{
    const u8 off = queue_entry_offset(rec);

    mem_set(QREC(rec), 0x00, 0x000D);

    if (REG8(0x001158E2UL) != 0) {
        queue_put_number(rec, 0x03FF);
        REG8(0x001158E2UL) = 0x00;
        return;
    }

    if (REG8(0x001158E3UL) != 0) {
        queue_put_number(rec, 0x03FE);
        REG8(0x001158E3UL) = 0x00;
        return;
    }

    queue_put_number(rec, REG16(0x00FFFEE0UL));
    queue_put_mid4 (rec, REG8(0x00FFFEEAUL));
    queue_put_bit6 (rec, (u8)(REG8(0x00FFFEF6UL) & 0x40));
    queue_put_bit7 (rec, (u8)(REG8(0x00FFFEF6UL) & 0x80));
    queue_put_byte2(rec, REG8(0x00FFFEE7UL));
    queue_put_byte3(rec, REG8(0x00FFFEE4UL));
    queue_put_low6 (rec, REG8(0x00FFFEECUL));
    queue_put_byte5(rec, REG8(0x00FFFEFBUL));
    queue_put_byte6(rec, REG8(0x00FFFEFCUL));
    queue_put_low2 (rec, (u8)(REG8(0x00FFFEF5UL) & 0x03));
    queue_put_bit3 (rec, (u8)(REG8(0x00FFFEF5UL) & 0x10));
    queue_put_high4(rec, (u8)((u8)(REG8(0x00FFFEF9UL) >> 4) & 0x0F));
    queue_put_top3 (rec, (u8)(REG8(0x00FFFEF5UL) & 0x04));
    queue_put_byte10(rec, off);
}

/* H'21D5E4. Whether an entry may go in the list at all: its record's own
 * byte H'17 has to be one of H'02 to H'0E. */
static u8 queue_item_listable(u16 n)
{
    const u8 cat = REG8(stitch_record(n) + 0x17);

    return (u8)((cat >= 0x02 && cat <= 0x0E) ? 0x01 : 0x00);
}

/* H'21D698. An entry taken out of the list, and the position it was at --
 * nought when the list is empty or it was not in it. */
u16 queue_list_drop(u16 at)
{
    const u16 pos = list_position((const u16 *)0x0011A6D2UL, at);

    if (REG16(0x0011A6D2UL) == 0 || pos == 0) return 0x0000;

    list_delete((u16 *)0x0011A6D2UL, pos);
    return pos;
}

/* H'21D646. Room made in the list at H'11A6D2 for one entry.
 *
 * THIRTY-ONE instructions, and ONE list. A full list -- H'0400 entries --
 * takes nothing, nor does an entry queue_item_listable refuses, and an entry
 * already in the list is taken out before it is put back at the end.
 *
 * V2's H'210F24 is fifty-three and works on three lists: it asks
 * queue_run_length how long the run is, refuses when adding it to H'11AEF6
 * would pass H'64, and then opens a slot in H'11AFC0 for the entry and one
 * in each of H'11AEF6 and H'11AE2C for every entry of the run. None of that
 * is here -- V1 reads H'11AEF6 and H'11AE2C nowhere in the routine.
 */
void queue_make_room(u16 at)
{
    if (REG16(0x0011A6D2UL) == 0x0400) return;
    if (queue_item_listable(at) == 0) return;

    if (list_position((const u16 *)0x0011A6D2UL, at) != 0) {
        (void)queue_list_drop(at);
    }

    list_insert((u16 *)0x0011A6D2UL, (u16)(REG16(0x0011A6D2UL) + 1), at);
}

/* H'2226BC. One entry added to the queue.
 *
 * The queue is full at H'3E8 entries and says so with message H'20. Below
 * that the records above the cursor are shifted up by one -- one H'0D-byte
 * record's worth, moved with the ROM's memmove because the two overlap --
 * the number list has a slot opened in it, the new record is filled in from
 * the machine's state, and the picker is redrawn and stepped on by one.
 *
 * The number inserted into the list at H'11AFE4 is the first argument, read
 * back off the stack rather than out of the register it arrived in; the
 * offset stored in the record is the low byte of the second. */
u8 queue_add_entry(u16 number, u16 offset)
{
    const u16 at = REG16(0x001158CCUL);

    /* H'2226D0. A full queue branches straight to the epilogue: no message,
     * and nothing sets a return value, so what comes back is whatever R6
     * still held -- the number. V2 shows message H'20 and returns nought. */
    if ((short)REG16(0x0011AFE4UL) >= 0x03E8) return (u8)number;

    REG8(0x001158DEUL) = 0x01;

    mem_move((void *)(0x0011B7C3UL + (u32)(long)(short)(u16)(13 * at)),
             (const void *)(0x0011B7B6UL + (u32)(long)(short)(u16)(13 * at)),
             (u32)(long)(short)(u16)
                 (13 * (u16)(queue_entry_number_first() - at + 1)));

    list_insert((u16 *)0x0011AFE4UL, (u16)(at + 1), number);
    queue_put_byte10((u16)(at + 1), (u8)offset);
    REG16(0x001158D2UL) = (u16)(REG16(0x001158D2UL) + 1);
    /* H'222758. queue_number_bump is the last thing V1 does -- a call with
     * no argument, which is how it can be told from queue_record_fill. V2
     * goes on to fill the record, draw the picker range and step it
     * forward, and then returns one.
     *
     * And V1 never loads a result. queue_number_bump pops R6 back before
     * it returns, so what comes out of queue_add_entry is what the bump
     * above left in R6: the new value of H'1158D2. That is the H'05 and
     * H'E8 the cases were asking for. */
    queue_number_bump();
    return (u8)REG16(0x001158D2UL);
}

/* ---- taking an entry out again -----------------------------------------
 * The four little readers and the two removers that answer H'218D66 and
 * H'2226BC.
 */

/* H'22B38C. The low byte of the picker position. */
/* NOT PLACED. H'22B38C is the address applicationv2's comment for this routine
 * claims, which means the port's model never translated it -- and the two
 * images put almost nothing in the same place, so it is V2's. In V1 it is
 * a word store into H'110C8A inside the link code -- three cases that named it did not return. tools/v2addr.py is what finds these. */

u8 picker_pos_low(void) { return REG8(0x001158CDUL); }

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is picker_may_leave, which is
 * itself unreachable.
 *
 * H'22B354 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'22B354. Whether the picker's first and last are the same position. */
u8 picker_one_only(void)
{
    return (u8)(REG16(0x001158D0UL) == REG16(0x001158D2UL) ? 1 : 0);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is picker_may_leave, which is
 * itself unreachable.
 *
 * H'22B370 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'22B370. Whether the picker is at or before its first position. */
u8 picker_at_start(void)
{
    return (u8)((short)REG16(0x001158CCUL) > (short)REG16(0x001158D0UL)
                ? 0 : 1);
}

/* H'222D48. The first entry's number, one off, put back. */
void queue_number_drop(void)
{
    beep_pair_store((u16)(queue_entry_number_first() - 1));
}

/* H'218D14. One value taken out of a counted list of words -- the mirror of
 * H'218D66. The tail comes down by one, the word left at the end is zeroed,
 * and the count comes down with it. The length is worked out from the count
 * before the delete, so the word being removed is part of what moves. */
void list_delete(u16 *list, u16 at)
{
    const u32 base = (u32)list;
    const u16 n = (u16)((u16)(REG16(base) - at) << 1);
    const u32 slot = base + (u32)(long)(short)(u16)((u16)(at << 1));

    mem_copy((u8 *)slot, (const u8 *)(slot + 2), n);
    REG16(base + (u32)(long)(short)(u16)((u16)(REG16(base) << 1))) = 0x0000;
    REG16(base) = (u16)(REG16(base) - 1);
}

/* H'222DAE. One queue record taken out: the records above it come down by
 * one, the record left at the end is zeroed, and the stored number comes
 * down with them.
 *
 * The length of the move is the low word of the product, with no sign
 * extension -- so a position past the first entry's number wraps rather than
 * counting backwards. */
void queue_remove_record(u16 at)
{
    const u16 n = (u16)(13 * (u16)(queue_entry_number_first() - at));

    mem_copy((u8 *)(0x0011B7B6UL + (u32)(long)(short)(u16)(13 * at)),
             (const u8 *)(0x0011B7C3UL + (u32)(long)(short)(u16)(13 * at)), n);
    mem_set(0x0011B7B6UL +
            (u32)(long)(short)(u16)(13 * queue_entry_number_first()),
            0x00, 0x000D);
    queue_number_drop();
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is queue_entry_reset, which is
 * itself unreachable.
 *
 * H'2031D0 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2031D0. Four of a pattern's parameters read out of the catalogue and
 * put where the panel and the motors read them. The two that the knobs
 * drive go through their own setters, which double them on the way in; the
 * other two are stored as they come. Everything is read with the working
 * copy *not* consulted, which is what makes this the "as the catalogue has
 * it" version rather than "as the machine has it now". */
void pattern_params_publish(u16 n)
{
    REG8(0x00115C84UL) = stitch_param_1(n, 0x00);
    sew_param_a_set(REG8(0x00115C84UL));
    REG8(0x00FFFEE7UL) = stitch_param_2(n, 0x00);
    sew_param_b_set(REG8(0x00FFFEE7UL));
    REG8(0x00FFFEEAUL) = stitch_param_4(n, 0x00);
    REG8(0x00FFFEECUL) = stitch_param_5(n, 0x00);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is pattern_reset_current, which is
 * itself unreachable.
 *
 * H'2030DC is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2030DC. A pattern taken up: its cached flags cleared down to bit 7, its
 * four parameters copied into the live registers, and a handful of state
 * bits put back.
 *
 * The four are copied only when bit 1 of H'110D08 is up *and* the pedal
 * position is not H'FFFF; either failing, the whole set is recomputed from
 * the catalogue instead. */
void pattern_take_up(u16 n)
{
    const u32 flag = 0x00115DAEUL + (u32)(u16)((u16)(n << 4));

    REG8(flag) = (u8)(REG8(flag) & 0x80);

    if ((REG8(0x00110D08UL) & 0x02) && REG16(0x00FFFEFEUL) != 0xFFFF) {
        REG8(0x00115C84UL) = stitch_param_1(n, 0x01);
        sew_param_a_set(REG8(0x00115C84UL));
        REG8(0x00FFFEE7UL) = stitch_param_2(n, 0x01);
        sew_param_b_set(REG8(0x00FFFEE7UL));
        REG8(0x00FFFEEAUL) = stitch_param_4(n, 0x01);
        REG8(0x00FFFEECUL) = stitch_param_5(n, 0x01);
    } else {
        sew_params_for_pattern(n);
        sew_params_publish();
    }

    REG8(0x00110D05UL) &= (u8)~0x80;
    REG8(0x00FFFEF8UL) &= (u8)~0x20;
    REG8(0x00115DACUL) = 0x00;

    if (REG8(0x00110D04UL) & 0x08) {
        REG8(0x00110D04UL) &= (u8)~0x08;
        REG8(0x00FFFEFAUL) &= (u8)~0x80;
        REG8(0x00FFFEF7UL) &= (u8)~0x08;
        REG8(0x00115C82UL) |= 0x01;
        REG8(0x00110D0BUL) &= (u8)~0x08;
    }
}

/* H'2017EA. Every cached flag in the table cleared down to bit 7, and then
 * the pattern the pedal is on taken up. The loop stops one short of H'400,
 * the same off-by-one item_flags_clear has. */
void pattern_flags_clear_all(void)
{
    u16 i;

    for (i = 0; i < 0x03FF; i++) {
        const u32 flag = 0x00115DAEUL + (u32)(u16)((u16)(i << 4));

        REG8(flag) = (u8)(REG8(flag) & 0x80);
    }

    /* H'20181C. V2 finishes by taking the pattern up again; V1 loads the
     * variant's parameters and puts three things down. */
    sew_variant_load();
    REG8(0x00110D05UL) &= (u8)~0x80;
    REG8(0x00FFFEF8UL) &= (u8)~0x20;
    REG8(0x00115DACUL) = 0x00;
}

/* NOT PLACED, AND NOW WITH NO CALLER AT ALL.
 *
 * A screen handed over.
 *
 * While H'1158DE is up the change is only asked for -- dialog 3 puts the
 * question -- and the only preparation done is for screen H'41. Otherwise
 * H'41 and H'12 both go to the screen properly and everything else only
 * makes itself current, which is what leaves the screen change to whoever
 * asked for it.
 *
 * The six cases that named H'21C9E4 were exercising screen_back_out, which
 * is the routine there; they are dropped. Where V1 keeps this one, if it
 * keeps one, is open, and the evidence is against it: H'11588E is written
 * in exactly two places in V1's image, both inside the H'21C9xx pair, and
 * both write a flag -- nought in screen_back_out and one at the tail of
 * pattern_strip_restore. Nothing in the build ever puts a screen number
 * there, which is the first thing this routine does. The eleven readers
 * treat it as a flag too.
 *
 * All three of the call sites the port had are gone, each one checked
 * against V1's image and found to be V2's: screen_touch's message H'0F
 * (H'21AE56 remembers the screen and switches to H'41), its message H'72
 * (H'21B2F2 backs out), and screen_request's H'79 (H'21D366 switches to
 * H'12 with nothing looked at first). The routine and dialog_show below
 * it are kept because the code is at H'21C9xx in the image, but nothing
 * in the build reaches them. */
void screen_hand_over(u8 screen)
{
    REG8(0x0011588EUL) = screen;

    if (REG8(0x001158DEUL) != 0) {
        if (REG8(0x0011588EUL) == 0x41) {
            dialog_backdrop_save(0x01);
            screen_remember(0x01);
            screen_put_away();
        }
        dialog_show(0x0003);
        return;
    }

    if (REG8(0x0011588EUL) == 0x41) {
        dialog_backdrop_save(0x01);
        screen_remember(0x01);
        screen_switch(REG8(0x0011588EUL), 0x01, 0x00);
    } else if (REG8(0x0011588EUL) == 0x12) {
        drawing_reset();
        REG8(0x00115883UL) = REG8(0x0011588EUL);
        screen_switch(REG8(0x0011588EUL), 0x01, 0x00);
    } else {
        drawing_reset();
        REG8(0x00115883UL) = REG8(0x0011588EUL);
    }
}

/* H'223940. The whole queue read back out of flash: the two blocks copied
 * in, the number list rebuilt an entry at a time, and the picker redrawn. */
void queue_reload(void)
{
    short i;

    mem_copy((u8 *)0x0011EA8CUL, (const u8 *)0x0056B2D6UL, 0x0400);
    mem_copy((u8 *)0x0011B7B6UL, (const u8 *)0x00568000UL, 0x32D5);

    REG16(0x0011AFE4UL) = queue_entry_number_first();

    for (i = 1; i <= 0x03E8; i++) {
        REG16(0x0011AFE4UL + (u32)(long)(short)(u16)((u16)((u16)i << 1))) =
            queue_entry_number((u16)i);
    }

    /* H'2239AE. V2's picker_rebuild draws the number itself off its
     * [show_number] argument; V1's takes no such argument, so the caller
     * does it. */
    dialog_number_draw(REG16(0x001158CEUL));
    picker_rebuild(REG16(0x001158CEUL));
}

/* ---- the queue's ranges -------------------------------------------------
 * H'11EA8C holds H'100 pairs of words -- a first and a last position each --
 * and H'57B2D6 is the copy of them in flash.
 */

/* H'222E1C. Every range brought into line with the one at H'1158CE after it
 * has moved: a pair whose two halves are equal is cleared, and a pair that
 * starts after the moved one's old start is shifted by however much the
 * moved one grew. */
void queue_ranges_shift(void)
{
    const u32 at = (u32)(long)(short)(u16)((u16)(REG16(0x001158CEUL) << 2));
    const u16 grew = (u16)(REG16(0x0011EA8EUL + at) -
                           REG16(0x0056B2D8UL + at));
    const u16 was  = REG16(0x0011EA8CUL + at);
    short i;

    for (i = 0; i <= 0x00FF; i++) {
        const u32 e = (u32)(long)(short)(u16)((u16)((u16)i << 2));

        if (REG16(0x0011EA8CUL + e) == REG16(0x0011EA8EUL + e)) {
            REG16(0x0011EA8EUL + e) = 0x0000;
            REG16(0x0011EA8CUL + e) = 0x0000;
        } else if ((short)REG16(0x0011EA8CUL + e) > (short)was) {
            REG16(0x0011EA8CUL + e) = (u16)(REG16(0x0011EA8CUL + e) + grew);
            REG16(0x0011EA8EUL + e) = (u16)(REG16(0x0011EA8EUL + e) + grew);
        }
    }
}

/* H'222D60. The queue has been altered: put the entry the cursor is on back
 * into the record, redraw the strip from the cursor to the end, and step on
 * one.
 *
 * screen_dispatch calls this at the top of every pass while H'1158DE is up,
 * and the C had no such routine and no such call -- H'21DD28, two
 * instructions, which is why so many screens ended a pass with the strip
 * undrawn. H'1158DE is put down twice, once before the work and once after,
 * which is what the original does.
 */
void queue_entry_commit(void)
{
    REG8(0x001158DEUL) = 0x00;
    queue_record_fill((u16)(REG16(0x001158CCUL) + 1));
    picker_draw_range((u16)(REG16(0x001158C8UL) + 1),
                      (u16)(REG16(0x001158CCUL) + 1),
                      REG16(0x001158D2UL));
    picker_forward(0x0001);
    REG8(0x001158DEUL) = 0x00;
}

/* H'222F1C. The queue and its ranges written back out to flash: the range at
 * H'1158CE takes the picker's own first and last, the rest are brought into
 * line, and both blocks are programmed with the flash-busy bit up. */
void queue_save_ranges(void)
{
    const u32 at = (u32)(long)(short)(u16)((u16)(REG16(0x001158CEUL) << 2));

    /* H'222F22 is the first instruction after the pushes: V2's H'2295C0
     * clears H'119E94 before it, and that store is not here. */
    FLASH_BUSY |= 0x20;
    rom_flash_write((const void *)0x0011B7B6UL, 0x00568000UL, 0x32D5);

    REG16(0x0011EA8CUL + at) = REG16(0x001158D0UL);
    REG16(0x0011EA8EUL + at) = REG16(0x001158D2UL);
    queue_ranges_shift();

    rom_flash_write((const void *)0x0011EA8CUL, 0x0056B2D6UL, 0x0400);
    FLASH_BUSY &= (u8)~0x20;
}

/* H'222768. One entry taken out from under the cursor, and only when the
 * cursor is past the first position. Emptying the queue puts the picker's
 * left edge back to H'30, with the cursor taken down and put up again round
 * the move. */
void queue_delete_entry(void)
{
    if (REG16(0x001158CCUL) == 0) return;
    if ((short)REG16(0x001158CCUL) <= (short)REG16(0x001158D0UL)) return;

    /* H'222782 goes straight to picker_back: V2's H'228CEC raises H'119E94
     * first, and that byte -- H'1158DE here -- is written nowhere in V1's
     * routine, the same as in queue_save_ranges. */
    picker_back(0x0001);
    REG16(0x001158D2UL) = (u16)(REG16(0x001158D2UL) - 1);
    list_delete((u16 *)0x0011AFE4UL, (u16)(REG16(0x001158CCUL) + 1));

    if (REG16(0x0011AFE4UL) == 0) {
        picker_cursor(0x00);
        REG16(0x001158C8UL) = 0x0030;
        picker_cursor(0x01);
    }

    queue_remove_record((u16)(REG16(0x001158CCUL) + 1));
    picker_draw_range((u16)(REG16(0x001158C8UL) + 1),
                      (u16)(REG16(0x001158CCUL) + 1), REG16(0x001158D2UL));
}

/* H'21D516. Everything the machine holds about the pattern put back to
 * nothing, ready for the next one.
 *
 * H'FFFEF9 is anded with H'F0 and then with H'0F, which can only leave
 * nothing. That is in the original and is kept. */
void pattern_state_reset(void)
{
    pattern_flags_clear_all();

    REG8(0x00FFFEF5UL) &= (u8)~0x08;
    REG8(0x00FFFEF5UL) &= (u8)~0x10;
    REG8(0x00FFFEF6UL) &= (u8)~0x80;
    REG8(0x00FFFEF6UL) &= (u8)~0x40;
    REG8(0x00FFFEF6UL) &= (u8)~0x10;
    REG8(0x00FFFEF5UL) &= (u8)~0x80;
    REG8(0x00FFFEF9UL) = (u8)((u8)(REG8(0x00FFFEF9UL) & 0xF0) & 0x0F);
    REG8(0x00FFFEF5UL) |= 0x04;

    /* H'21D582. The category compared is H'15, not V2's H'16, and the two
     * stores after it are the end of the routine: V2 goes on to mask
     * H'FFFEF6, put the needle-stop picture back when bit 5 is down, mask
     * H'FFFEF5 and raise H'11588E. None of that is here. */
    if (REG8(ITEM_TABLE +
             (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL)) + 0x17) == 0x15) {
        REG8(0x00FFFEFDUL) = 0x01;
    }

    REG8(0x00FFFEFCUL) = 0x00;
    REG8(0x00FFFEFBUL) = 0x00;
}

/* H'201D02, H'201F2E. The nine settings of one pattern, moved between the
 * ten-byte record at H'57C6D6 in flash and the sixteen-byte working copy at
 * H'0E4010. Byte 0 of the record is the "this slot is in use" flag that
 * H'201A16 clears and that the save below sets; the other nine are the
 * settings, and they do not go into the working copy in order:
 *
 *   record +1 +2 +3 +4 +5 +6 +7 +8 +9
 *   work   +1 +2 +7 +3 +8 +4 +5 +6 +9
 *
 * The load also republishes four of them into the panel's own bytes. Which
 * of record +2/+3 and +4/+5 is used depends on bit 6 of H'115D95, the
 * alternate-mode flag: the record carries both sets and the mode picks one.
 */
/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere, and both ends are V2's: the record base H'57C6D6
 * and the working copy H'0E4010. V1's records are the ten-byte block at
 * H'57D000 and its working copies are the H'10-byte records at H'115DAE,
 * which sew_params_from_working and sew_params_to_working move.
 */
void stitch_working_load(u16 n, u8 announce)
{
    const u32 src  = 0x0057C6D6UL + (u32)(u16)(10 * n);
    const u32 work = 0x00115DAEUL + (u32)(u16)((u16)(n << 4));

    REG8(work + 0x01) = REG8(src + 1);
    REG8(work + 0x02) = REG8(src + 2);
    REG8(work + 0x07) = REG8(src + 3);
    REG8(work + 0x03) = REG8(src + 4);
    REG8(work + 0x08) = REG8(src + 5);
    REG8(work + 0x04) = REG8(src + 6);
    REG8(work + 0x05) = REG8(src + 7);
    REG8(work + 0x06) = REG8(src + 8);
    REG8(work + 0x09) = REG8(src + 9);

    REG8(0x00115C84UL) = REG8(src + 1);
    REG8(0x00115C84UL) = REG8(src + 1);
    sew_param_a_set(REG8(src + 1));

    if (REG8(0x00115D95UL) & 0x40) {
        REG8(0x00FFFEE7UL) = REG8(src + 4);
        REG8(0x00115DA1UL) = REG8(src + 4);
        REG8(0x00FFFEFCUL) = REG8(src + 5);
    } else {
        REG8(0x00FFFEE7UL) = REG8(src + 2);
        REG8(0x00115DA1UL) = REG8(src + 2);
        REG8(0x00FFFEFCUL) = REG8(src + 3);
    }
    sew_param_b_set(REG8(0x00FFFEE7UL));

    REG8(0x00FFFEEAUL) = REG8(src + 6);
    REG8(0x00FFFEEAUL) = REG8(src + 6);
    REG8(0x00FFFEECUL) = REG8(src + 7);
    REG8(0x00FFFEECUL) = REG8(src + 7);
    REG8(0x00FFFEFBUL) = REG8(src + 8);
    REG8(0x00115D88UL) = REG8(src + 9);

    if (announce != 0) {
        REG8(0x00110D04UL) |= 0x08;
        REG8(0x00FFFEF7UL) |= 0x08;
        REG8(0x00FFFEFAUL) &= (u8)~0x80;
        REG8(0x00FFFEF5UL) |= 0x40;
    }
}

/* H'201F2E. The same nine the other way, a byte at a time through the boot
 * rom's flash writer, with bit 5 of H'110D05 held up for the length of it.
 * Byte 0 of the record goes to 1, which is what marks the slot as used. */
/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere; the mirror of stitch_working_load above, and V2's
 * for the same two reasons.
 */
void stitch_working_save(u16 n)
{
    const u32 dst  = 0x0057C6D6UL + (u32)(u16)(10 * n);
    const u32 work = 0x00115DAEUL + (u32)(u16)((u16)(n << 4));
    u8 one = 0x01;

    FLASH_BUSY |= 0x20;

    rom_flash_write(&one, dst + 0, 1);
    rom_flash_write((const void *)(work + 0x01), dst + 1, 1);
    rom_flash_write((const void *)(work + 0x03), dst + 4, 1);
    rom_flash_write((const void *)(work + 0x08), dst + 5, 1);
    rom_flash_write((const void *)(work + 0x02), dst + 2, 1);
    rom_flash_write((const void *)(work + 0x07), dst + 3, 1);
    rom_flash_write((const void *)(work + 0x04), dst + 6, 1);
    rom_flash_write((const void *)(work + 0x05), dst + 7, 1);
    rom_flash_write((const void *)(work + 0x06), dst + 8, 1);
    rom_flash_write((const void *)(work + 0x09), dst + 9, 1);

    FLASH_BUSY &= (u8)~0x20;
}

/* H'20F868. A run of boxes scrolled on by one entry.
 *
 * H'20F6F4 slides boxes [first]+1..[last] down over [first], which leaves
 * the last two boxes holding the same thing; the last one is then moved on
 * to the next entry of its own list and the whole run drawn again. The
 * wrap-around point is the count word at the head of the *first* box's
 * list, read before the slide -- a run always shows one list, so the count
 * is the same list's either way, but it is read from the box that is about
 * to be overwritten.
 *
 * What the new entry looks like depends on its kind byte: the nine kinds
 * below are drawn unlit, and everything else asks H'211202 what the field
 * is set to and lights the box if the answer is positive.
 *
 * The answer is the value the first box ends up with, which is the entry
 * the run now starts at. */
u16 hitbox_run_scroll(u16 first, u16 last)
{
    const u32 head = HITBOX_TABLE +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * first);
    const u32 tail = HITBOX_TABLE +
        (u32)(long)(short)(u16)(HITBOX_STRIDE * last);
    const u16 count = REG16(REG32(head + 0x0C));
    u16 value;
    u8  kind;

    hitbox_run_shift((u16)(first + 1), last, first);

    value = REG16(tail + 0x08);
    if (value == count) value = 0x0001;
    else                value = (u16)(value + 1);
    REG16(tail + 0x08) = value;

    kind = REG8(REG32(tail + 0x0C) +
                (u32)(long)(short)(u16)((u16)(value << 1)) + 1);

    /* H'20F8DE to H'20F8F4 is a six-way test, not a range: the kinds drawn
     * unlit are H'04, H'07, H'08, H'0B, H'0C and H'4D, and nothing else.
     * The five compares alternate -- BEQ on H'04, then BCS to the other arm
     * under H'07, BCS to this one under H'09, BCS to the other under H'0B,
     * BCS to this one under H'0D, and BNE on H'4D -- so H'00 to H'03, H'05,
     * H'06, H'09 and H'0A fall THROUGH to the two arms below. The port read
     * it as "under H'0D or H'4D", which drew eight kinds unlit that the
     * original asks panel_switch about.
     *
     * H'12 and H'14 are drawn in state five, and only while bit 0 of
     * H'FFFEF8 is up; everything else asks panel_switch. V2's unlit list is
     * H'04, H'07, H'08, H'0B, H'0C, H'44 and H'46 -- the same six with H'4D
     * where V2 has H'44 and H'46 -- and it has no state-five arm at all.
     *
     * It does not raise H'11588E on the way out either. */
    if (kind == 0x04 || kind == 0x07 || kind == 0x08 ||
        kind == 0x0B || kind == 0x0C || kind == 0x4D) {
        hitbox_set_state(last, last, 0x00, 0);
    } else if (kind == 0x12 || kind == 0x14) {
        if (REG8(0x00FFFEF8UL) & 0x01) {
            hitbox_set_state(last, last, 0x05, 0);
        }
    } else {
        const u16 on = panel_switch(kind, last, 0);
        hitbox_set_state(last, last, (u8)(((short)on > 0) ? 0x01 : 0x00), 0);
    }

    hitbox_redraw_run(first, last);
    return REG16(head + 0x08);
}

/* H'21C9E4. Backing out of a sub-screen to the one it was opened from.
 *
 * Four screens know how to do this and the rest do nothing at all. Each is
 * named by the screen it is *going back to*, not by the one being left:
 * H'02 and H'30, H'33 and H'35, H'03, and H'46. V2's four arms name H'07
 * and H'45, H'34 and H'36, H'04 and H'47 -- the screen on the way in -- and
 * each works out which of a pair to return to from H'115883. V1 asks
 * nothing: it puts the argument into H'115883 at the end, once, on the way
 * out of any of the four. The repaints and the boxes are the same either
 * side; H'46 only clears the wide panel and has no boxes to put back.
 *
 * Two more of V2's are not here -- screen_leave on the screen returned to,
 * and H'11588E put back up -- and two of V1's are not V2's: finish_22950C,
 * and H'FFFF into H'FFFEFE. */
void screen_back_out(u8 screen)
{
    picker_cursor(0x00);
    finish_22950C();
    REG8(0x0011588EUL) = 0x00;
    REG16(0x00FFFEFEUL) = 0xFFFF;

    if (screen == 0x02 || screen == 0x30) {
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 2, 1);
        hitbox_set_state(0x001F, 0x0020, 0x02, 0);
        draw_rect(0x0115, 0x009D, 0x013B, 0x00C3, LCD_FRAME_A, 0, 1);
        hitbox_set_state(0x0021, 0x0025, 0x04, 0);

        hitbox_set_state(0x000B, 0x000F, 0x03, 0);
        hitbox_redraw_run(0x000B, 0x000F);
        hitbox_set_state(0x0012, 0x0015, 0x03, 0);
        hitbox_redraw_run(0x0012, 0x0015);
    } else if (screen == 0x33 || screen == 0x35) {
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 2, 1);
        hitbox_set_state(0x001A, 0x001B, 0x02, 0);
        draw_rect(0x0115, 0x009D, 0x013B, 0x00C3, LCD_FRAME_A, 0, 1);
        hitbox_set_state(0x0013, 0x0014, 0x04, 0);

        hitbox_set_state(0x0007, 0x0008, 0x03, 0);
        hitbox_redraw_run(0x0007, 0x0008);
        hitbox_set_state(0x000F, 0x0012, 0x03, 0);
        hitbox_redraw_run(0x000F, 0x0012);
    } else if (screen == 0x03) {
        draw_rect(0x002D, 0x009F, 0x00EB, 0x00C1, LCD_FRAME_A, 2, 1);
        hitbox_set_state(0x0024, 0x0025, 0x02, 0);
        draw_rect(0x0115, 0x009D, 0x013B, 0x00C3, LCD_FRAME_A, 0, 1);

        hitbox_set_state(0x0010, 0x0014, 0x03, 0);
        hitbox_redraw_run(0x0010, 0x0014);
        hitbox_set_state(0x001B, 0x001E, 0x03, 0);
        hitbox_redraw_run(0x001B, 0x001E);
    } else if (screen == 0x46) {
        draw_rect(0x0004, 0x009D, 0x013B, 0x00EC, LCD_FRAME_A, 0, 1);
    } else {
        return;
    }

    REG8(0x00115883UL) = screen;
}

/* ---- what a press does --------------------------------------------------
 *
 * H'21AA82 is the biggest routine in the application: a press turned into
 * a message and the message acted on, over sixty-eight screens. Three
 * helpers first, for the shapes it repeats.
 */

/* The six screens that have a queue under them. */
static u8 queue_screen(u8 screen)
{
    return (u8)(screen == 0x04 || screen == 0x07 || screen == 0x34 ||
                screen == 0x36 || screen == 0x45 || screen == 0x47);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are pattern_reset_current and
 * queue_panel_draw, and every one of them is itself unreachable.
 *
 * H'FFFEE2 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* Whether the picker will let the screen go. Asked only while H'FFFEE2 is
 * up -- that is, while the queue dialog is the thing showing. The first
 * test is on the low byte of the position alone, which is what the original
 * asks for. */
u8 picker_may_leave(void)
{
    if (picker_pos_low() == 0) return 0;
    if (picker_at_start() != 0) return 0;
    if (picker_one_only() != 0) return 0;
    return 1;
}

/* The body under messages H'17 and H'18: the pattern strip moved a page
 * back or a page on, with the pressed box taken out of its lit state and
 * put back into it round the move. Six copies in the original, differing
 * only in how far the strip runs, how big a page is, and whether a second
 * run of boxes follows it along. */
static void strip_page(u16 index, u16 last, u16 step, u8 forward,
                       u16 shift_first, u16 shift_last, u16 shift_dest,
                       u16 redraw_first, u16 redraw_last)
{
    u16 was;

    message_show_held(index);

    was = hitbox_find(0x0001, last, REG16(0x00FFFEE0UL));
    hitbox_set_state(was, was, 0x00, 0);

    REG16(0x0011A6C0UL) = forward
        ? hitbox_list_scroll_on(0x0001, last, step)
        : hitbox_list_scroll_back(0x0001, last, step);

    was = hitbox_find(0x0001, last, REG16(0x00FFFEE0UL));
    hitbox_set_state(was, was, 0x01, 0);

    if (redraw_last != 0) {
        hitbox_run_shift(shift_first, shift_last, shift_dest);
        hitbox_redraw_run(redraw_first, redraw_last);
    }
}

/* H'21AA82. What a press does, screen by screen: the biggest single routine
 * in the application and the one everything else on the panel hangs off.
 *
 * It is three dispatches deep. The screen picks a prelude, and six of the
 * twelve screens that have one take the press as a *pattern* -- the boxes of
 * the pattern strip -- and are finished with it. Anything the prelude does
 * not claim falls through to the common body, where the screen picks a
 * second range of boxes to hit-test; that hit yields a message number, and
 * the message number picks one of twenty-four bodies out of a table of a
 * hundred and twenty-four. Eighty-one of the hundred and twenty-four do
 * nothing at all.
 *
 * Two words of local are threaded through the whole thing: the value the
 * box carries, which becomes the message number, and the box's own index.
 *
 * Every path returns zero.
 */
u8 screen_touch(void)
{
    u16 value = 0;                    /* the box's value, then the message */
    /* [index] is deliberately left as it comes, the same way
     * sew_settings_screen's is. H'21AA90 is SUBS #4,ER7 and nothing writes
     * either word before the hit test, so on the screen_leave_check path --
     * a panel key pressed while one of these screens is up -- the original
     * reaches message_show_held with whatever the frame held, and H'115896
     * takes that. Setting it to nought here made every such press write
     * nought instead of the H'FFFF the original writes. */
    u16 index;                        /* and which box it was */
    u8  screen = REG8(0x00115883UL);
    u8  r;

    switch (screen) {

    /* ---- the pattern strip ------------------------------------------- */
    case 0x02: case 0x18: case 0x30: case 0x44:
        if (touch_hit(0x0001, 0x000F, &value, &index) != 0x03) break;
        if (REG8(0x00110D04UL) & 0x80) break;

        if (hitbox_kind(index) == 0) {
            const u16 was = hitbox_find(0x0001, 0x000F, REG16(0x00FFFEE0UL));

            hitbox_set_state(was, was, 0x00, 0);
            hitbox_set_state(index, index, 0x01, 0);
            REG16(0x00FFFEE0UL) = value;
            item_preview(value);
            panel_strip_choose();
        }
        if (REG8(0x00115891UL) != 0) {
            const u8 s = REG8(0x00115883UL);

            if (s != 0x44 && s != 0x30) {
                queue_make_room(REG16(0x00FFFEE0UL));
                screen_switch(0x44, 0x01, 0x00);
            }
        }
        return 0;

    case 0x07: case 0x45:
        if (touch_hit(0x0001, 0x000A, &value, &index) != 0x03) break;
        if (REG8(0x00110D04UL) & 0x80) break;

        if (hitbox_kind(index) == 0) {
            u16 was = hitbox_find(0x0001, 0x000F, REG16(0x00FFFEE0UL));

            hitbox_set_state(was, was, 0x00, 0);
            hitbox_set_state(index, index, 0x01, 0);

            was = hitbox_find(0x0021, 0x0025, REG16(0x00FFFEE0UL));
            if (was != 0) hitbox_set_state(was, was, 0x00, 0);

            REG16(0x00FFFEE0UL) = value;
            item_preview(value);
            panel_strip_choose();
        }
        if (REG8(0x00115891UL) != 0) {
            const u8 s = REG8(0x00115883UL);

            if (s != 0x44 && s != 0x30) {
                queue_make_room(REG16(0x00FFFEE0UL));
                screen_switch(0x44, 0x01, 0x00);
                return 0;
            }
        }
        if (REG32(0x0011589AUL) != 0x0057B024UL) {
            queue_add_entry(REG16(0x00FFFEE0UL), REG8(0x00FFFEFDUL));
            hold_start(0x0096);
        }
        return 0;

    case 0x03:
        if (touch_hit(0x0001, 0x0014, &value, &index) != 0x03) break;
        if (REG8(0x00110D04UL) & 0x80) break;

        if (hitbox_kind(index) == 0) {
            const u16 was = hitbox_find(0x0001, 0x0014, REG16(0x00FFFEE0UL));

            hitbox_set_state(was, was, 0x00, 0);
            hitbox_set_state(index, index, 0x01, 0);
            REG16(0x00FFFEE0UL) = value;
            item_preview(value);
            panel_strip_choose();
        }
        if (REG8(0x00115891UL) != 0) screen_switch(0x44, 0x01, 0x00);
        return 0;

    case 0x04:
        if (touch_hit(0x0001, 0x000F, &value, &index) != 0x03) break;
        if (REG8(0x00110D04UL) & 0x80) break;

        if (hitbox_kind(index) == 0) {
            const u16 was = hitbox_find(0x0001, 0x0014, REG16(0x00FFFEE0UL));

            hitbox_set_state(was, was, 0x00, 0);
            hitbox_set_state(index, index, 0x01, 0);
            REG16(0x00FFFEE0UL) = value;
            item_preview(value);
            panel_strip_choose();
        }
        if (REG8(0x00115891UL) != 0) {
            screen_switch(0x44, 0x01, 0x00);
            return 0;
        }
        queue_add_entry(REG16(0x00FFFEE0UL), REG8(0x00FFFEFDUL));
        hold_start(0x0096);
        return 0;

    case 0x33: case 0x35:
        if (touch_hit(0x0001, 0x0008, &value, &index) != 0x03) break;
        if (REG8(0x00110D04UL) & 0x80) break;

        if (hitbox_kind(index) == 0) {
            const u16 was = hitbox_find(0x0001, 0x0008, REG16(0x00FFFEE0UL));

            hitbox_set_state(was, was, 0x00, 0);
            hitbox_set_state(index, index, 0x01, 0);
            REG16(0x00FFFEE0UL) = value;
            item_preview(value);
            panel_strip_choose();
        }
        if (REG8(0x00115891UL) != 0) screen_switch(0x44, 0x01, 0x00);
        return 0;

    case 0x34: case 0x36:
        if (touch_hit(0x0001, 0x0006, &value, &index) != 0x03) break;
        if (REG8(0x00110D04UL) & 0x80) break;

        if (hitbox_kind(index) == 0) {
            u16 was = hitbox_find(0x0001, 0x0008, REG16(0x00FFFEE0UL));
            u8  now, next;

            hitbox_set_state(was, was, 0x00, 0);
            hitbox_set_state(index, index, 0x01, 0);

            was = hitbox_find(0x0013, 0x0014, REG16(0x00FFFEE0UL));
            if (was != 0) hitbox_set_state(was, was, 0x00, 0);

            /* Moving between the two halves of a two-part pattern drops
             * the mirror flag. The category of the one showing is read
             * unsigned and the category of the one pressed signed, which is
             * in the original. */
            now = REG8(ITEM_TABLE +
                       (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL)) + 0x17);
            if (now == 0x10) {
                next = REG8(ITEM_TABLE +
                            (u32)(long)(short)(u16)(ITEM_STRIDE * value) + 0x17);
                if (next == 0x11) REG8(0x00FFFEFDUL) = 0x00;
            } else if (now == 0x11) {
                next = REG8(ITEM_TABLE +
                            (u32)(long)(short)(u16)(ITEM_STRIDE * value) + 0x17);
                if (next == 0x10) REG8(0x00FFFEFDUL) = 0x00;
            }

            REG16(0x00FFFEE0UL) = value;
            item_preview(value);
            panel_strip_choose();
        }
        if (REG8(0x00115891UL) != 0) {
            screen_switch(0x44, 0x01, 0x00);
            return 0;
        }
        queue_add_entry(REG16(0x00FFFEE0UL), REG8(0x00FFFEFDUL));
        hold_start(0x0096);
        return 0;

    default:
        break;
    }

    /* ---- the rest of the screen -------------------------------------- */
    switch (screen) {
    case 0x02: case 0x18: case 0x30:
        r = touch_hit(0x0010, 0x0019, &value, &index);
        break;

    case 0x07: case 0x45:
        r = touch_hit(0x0010, 0x0011, &value, &index);
        if (r != 0x03) r = touch_hit(0x0016, 0x0020, &value, &index);
        break;

    case 0x03:
        r = touch_hit(0x0015, 0x001E, &value, &index);
        break;

    case 0x04:
        r = touch_hit(0x0015, 0x001A, &value, &index);
        if (r != 0x03) r = touch_hit(0x001F, 0x0025, &value, &index);
        break;

    case 0x33: case 0x35:
        r = touch_hit(0x0009, 0x0012, &value, &index);
        break;

    case 0x34: case 0x36:
        r = touch_hit(0x0009, 0x000E, &value, &index);
        if (r != 0x03) r = touch_hit(0x0015, 0x001B, &value, &index);
        break;

    /* H'21B274. Screen H'42's range is H'06 to H'0D -- the panel strip's two
     * boxes and the four above them included. V2's is H'08 to H'0A, which is
     * what the port had, so a press on box 6, 7, H'0B, H'0C or H'0D did
     * nothing at all. */
    case 0x42: r = touch_hit(0x0006, 0x000D, &value, &index); break;
    case 0x44: r = touch_hit(0x0018, 0x0019, &value, &index); break;
    case 0x46: r = touch_hit(0x0000, 0x0000, &value, &index); break;
    case 0x47: r = touch_hit(0x000E, 0x0012, &value, &index); break;

    default:
        return 0;
    }

    if (r == 0x02) r = screen_leave_check(&value, 0x00);
    if (r != 0x03) {
        /* H'21C462 */
        if (REG8(0x00FFFEF8UL) & 0x80) REG8(0x00FFFEF8UL) &= (u8)~0x80;
        return 0;
    }

    for (;;) {
        /* H'21B320 is CMP.W #H'0080 followed by BHI: the table at H'21B33A
         * is a hundred and twenty-NINE entries, one to H'81. V2's is a
         * hundred and twenty-four, and the port had its bound and its
         * numbers. V1's messages are V2's plus nine from H'40 to H'49 and
         * plus five from H'6D up, which is the same shift the panel keys
         * and the screen numbers carry. */
        if ((u16)(value - 1) > 0x0080) return 0;

        switch (value) {

        /* The panel's own state: sixteen of the hundred and twenty-nine
         * messages are a field of H'211202, stepped on by the press.
         *
         * V2's H'46 is NOT one of them -- H'4F is V1's number for it and it
         * has a body of its own below. */
        case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x06:
        case 0x07: case 0x08: case 0x09: case 0x0A: case 0x0C: case 0x4D:
        case 0x50: case 0x52: case 0x73: case 0x74: case 0x7B: case 0x80:
            panel_switch((u8)value, index, 0x01);
            return 0;

        /* ---- the pattern strip ---------------------------------------- */
        case 0x17: case 0x18: {
            const u8  forward = (u8)(value == 0x18);
            const u8  screen2 = REG8(0x00115883UL);
            u16 last, step;
            u16 sf = 0, sl = 0, sd = 0, rf = 0, rl = 0;

            if (REG8(forward ? 0x0011A664UL : 0x0011A663UL) == 0) return 0;

            switch (screen2) {
            case 0x02: case 0x18: case 0x30: case 0x44:
                last = 0x000F; step = 0x0005; break;
            case 0x07: case 0x45:
                last = 0x000F; step = 0x0005;
                sf = 0x000B; sl = 0x000F; sd = 0x0021;
                rf = 0x0021; rl = 0x0025; break;
            case 0x03: case 0x04:
                last = 0x0014; step = 0x0005; break;
            case 0x33: case 0x35:
                last = 0x0008; step = 0x0002; break;
            case 0x34: case 0x36:
                last = 0x0008; step = 0x0002;
                sf = 0x0007; sl = 0x0008; sd = 0x0013;
                rf = 0x0013; rl = 0x0014; break;
            default:
                return 0;
            }

            strip_page(index, last, step, forward, sf, sl, sd, rf, rl);
            return 0;
        }

        case 0x15: {
            const u8 s = REG8(0x00115883UL);
            u16 first, add, cap;

            if (s == 0x02 || s == 0x07 || s == 0x18 || s == 0x30 || s == 0x45) {
                first = 0x0010; add = 0x000F; cap = 0x0015;
            } else if (s >= 0x03 && s <= 0x04) {
                first = 0x0019; add = 0x0018; cap = 0x001E;
            } else if (s >= 0x33 && s <= 0x36) {
                first = 0x000D; add = 0x000C; cap = 0x0012;
            } else if (s == 0x42) {
                first = 0x0006; add = 0x0005; cap = 0x0007;
            } else {
                return 0;
            }

            message_show_held(index);
            {
                const u16 t = (u16)(REG16(REG32(0x0011589AUL)) + add);
                const u16 to = ((short)t <= (short)cap) ? t : cap;

                REG16(0x0011A6C4UL) = hitbox_run_scroll(first, to);
            }
            return 0;
        }

        /* ---- the queue ------------------------------------------------ */
        case 0x4E: {
            const u8 s = REG8(0x00115883UL);

            message_show_held(index);
            if (REG8(0x00115891UL) != 0) return 0;

            if (s == 0x30 || s == 0x45) {
                screen_switch(REG8(0x0011A65EUL), 0x01, 0x00);
                REG16(0x0011A6C0UL) = REG16(0x0011A6CAUL);
            } else {
                REG8(0x0011A65EUL) = s;
                REG16(0x0011A6CAUL) = REG16(0x0011A6C0UL);
                screen_switch(0x30, 0x01, 0x00);
                REG16(0x0011A6C2UL) = 0x0001;
            }
            return 0;
        }

        case 0x51: {
            const u8 s = REG8(0x00115883UL);

            if (s == 0x04 || s == 0x07 || s == 0x34 || s == 0x36 || s == 0x45) {
                message_show_held(index);
                REG8(0x0011A65DUL) = REG8(0x00115883UL);
                screen_switch(0x43, 0x01, 0x00);
            }
            return 0;
        }

        case 0x0E:
            if (queue_screen(REG8(0x00115883UL))) {
                message_show_held(index);
                queue_delete_entry();
            }
            return 0;

        /* H'21BF7E. Eleven instructions after the screen test: the
         * message, screen_remember(H'01) and screen_switch to H'41. The
         * port had screen_hand_over(H'41), which is V2's -- it writes
         * H'11588E, asks H'1158DE and saves the backdrop first, and V1
         * does none of the three. */
        case 0x0F:
            if (queue_screen(REG8(0x00115883UL))) {
                message_show_held(index);
                screen_remember(0x01);
                screen_switch(0x41, 0x01, 0x00);
            }
            return 0;

        case 0x10:
            if (queue_screen(REG8(0x00115883UL))) {
                message_show_held(index);
                queue_save_ranges();
            }
            return 0;

        case 0x49:
            if (REG8(0x0011AFE2UL) != 0 && queue_screen(REG8(0x00115883UL))) {
                message_show_held(index);
                picker_back(0x0001);
            }
            return 0;

        case 0x4A:
            if (REG8(0x0011AFE3UL) != 0 && queue_screen(REG8(0x00115883UL))) {
                message_show_held(index);
                picker_forward(0x0001);
            }
            return 0;

        /* H'21C060. Neither arm asks H'110D04 and neither writes H'FFFEE2:
         * H'21C07A goes straight from message_show_held to the store and
         * the switch, and H'21C0C2 is a BRA to the next instruction. V2 has
         * the bit-7 gate on the way in and sets H'FFFEE2 to one there and
         * to nought on the way back, and the port had all three. */
        case 0x11: {
            const u8 s = REG8(0x00115883UL);

            if (s == 0x04 || s == 0x07 || s == 0x34 || s == 0x36 || s == 0x45) {
                message_show_held(index);
                REG8(0x0011A65CUL) = REG8(0x00115883UL);
                screen_switch(0x42, 0x01, 0x00);
            } else if (s == 0x42) {
                message_show_held(index);
                /* V1 has no screen stack: screen_stack_pop was V2's. */
                dialog_backdrop_save(0x01);
                screen_switch(REG8(0x0011A65CUL), 0x01, 0x00);
            }
            return 0;
        }

        /* V2's H'4A (pattern_state_reset) and H'4B (screen H'2D) would be
         * V1's H'53 and H'54, and both of those go to the default arm:
         * H'21C45E, which returns nought and does nothing. Dropped. */

        case 0x0B:
            /* H'21C0E4 is three calls and no gate. V2 asks H'FFFEE2 and
             * picker_may_leave first and goes to its screen H'3F; V1 goes
             * straight to screen H'40. */
            message_show_held(index);
            screen_remember(0x01);
            screen_switch(0x40, 0x01, 0x00);
            return 0;

        case 0x0D:
            message_show_held(index);
            REG8(0x0011A65FUL) = REG8(0x00115883UL);
            REG16(0x0011A6D0UL) = REG16(0x0011A6C0UL);
            screen_switch(0x46, 0x01, 0x00);
            return 0;

        /* ---- the boxes that lead somewhere ---------------------------- */
        case 0x12:
            if (hitbox_kind(index) == 0x05) return 0;
            message_show_held(index);
            screen_remember(0x01);
            screen_switch(0x09, 0x01, 0x00);
            return 0;

        /* H'21C188. Eleven instructions and no gate: V2 asks bit 7 of
         * H'110D04 first and remembers the screen by writing H'11ADB5
         * itself, and the port had both. V1 sets H'FFFEFD and then calls
         * screen_remember(H'01) -- H'21A102, the same call messages H'12
         * and H'14 make -- which writes H'115884, H'11588C and H'11A6B8.
         * H'11ADB5 is not written here at all. */
        case 0x13:
            if (hitbox_kind(index) == 0x05) return 0;
            message_show_held(index);
            REG8(0x00FFFEFDUL) = 0x02;
            screen_remember(0x01);
            screen_switch(0x0B, 0x01, 0x00);
            return 0;

        case 0x14:
            if (hitbox_kind(index) == 0x05) return 0;
            message_show_held(index);
            screen_remember(0x01);
            screen_switch(0x0A, 0x01, 0x00);
            return 0;

        /* H'21C13A. The stroke number stepped on, wrapping at two -- and
         * nothing else: no message held, no greyed-box test. This is V1's
         * H'4F, V2's H'46, which the port had sitting in the panel-switch
         * group above.
         *
         * V2's H'4C and H'4D -- the working copy loaded and saved -- would
         * be V1's H'55 and H'56, and both go to the default arm. Dropped. */
        case 0x4F:
            if (REG8(0x00FFFEFDUL) == 0x02) REG8(0x00FFFEFDUL) = 0x00;
            else                            REG8(0x00FFFEFDUL)++;
            return 0;

        /* ---- coming back from a sub-screen ---------------------------- */
        case 0x72: {
            const u8 s = REG8(0x00115883UL);

            if (REG8(0x00110D04UL) & 0x80) return 0;

            switch (s) {
            case 0x02: case 0x30:
                pattern_strip_restore((u8)((s == 0x02) ? 0x07 : 0x45));
                queue_reload();
                if (hitbox_find(0x000B, 0x000F, REG16(0x00FFFEE0UL)) != 0) {
                    value = 0x0018;
                    continue;
                }
                hold_start(0x0064);
                return 0;

            case 0x33: case 0x35:
                pattern_strip_restore((u8)((s == 0x35) ? 0x36 : 0x34));
                queue_reload();
                if (hitbox_find(0x0007, 0x0008, REG16(0x00FFFEE0UL)) != 0) {
                    value = 0x0018;
                    continue;
                }
                hold_start(0x0064);
                return 0;

            case 0x03:
                pattern_strip_restore(0x04);
                queue_reload();
                if (hitbox_find(0x0010, 0x0014, REG16(0x00FFFEE0UL)) != 0) {
                    value = 0x0018;
                    continue;
                }
                hold_start(0x0064);
                return 0;

            case 0x46:
                pattern_strip_restore(0x47);
                queue_reload();
                hold_start(0x0064);
                return 0;

            /* H'21C308. screen_back_out is named by the screen it goes
             * back TO: H'36 hands it H'35 and H'34 hands it H'33. The port
             * passed the screen being left, which is one of the two names
             * screen_back_out does nothing for. */
            case 0x34: case 0x36:
                screen_back_out((u8)((s == 0x36) ? 0x35 : 0x33));
                /* The second call in each arm was stitch_stroke_toggle,
                 * which is H'214624 and, as the comment above that routine
                 * says, draws NOTHING. V1 calls H'21421C here --
                 * preview_stroke_draw -- at H'21C362 on the first arm and
                 * H'21C3AA on the second, and between H'21C308 and the
                 * hold_start it does not reach H'214624 at all: the only
                 * calls are two screen_back_out, two bitmap_draw, two
                 * H'21421C and the hold_start. screen_body_33 makes BOTH
                 * calls and keeps them; this arm makes only this one. */
                if (REG8(0x00115883UL) == 0x35) {
                    bitmap_draw(0x005E, 0x005E, 0x00E8, 0x00C1,
                                (const u8 *)0x0036E106UL, LCD_FRAME_A);
                    preview_stroke_draw((u16)REG8(0x00FFFEFDUL), 0x01, 0x01);
                } else {
                    bitmap_draw(0x005E, 0x005E, 0x00E8, 0x00C1,
                                (const u8 *)0x0036E3CBUL, LCD_FRAME_A);
                    preview_stroke_draw((u16)REG8(0x00FFFEFDUL), 0x00, 0x01);
                }
                hold_start(0x0064);
                return 0;

            /* H'21C29C, H'21C3FC and H'21C422. Four separate arms, each
             * naming the screen it goes back to: H'07 to H'02, H'45 to
             * H'30, H'04 to H'03 and H'47 to H'46. The port had one arm for
             * all four, handed screen_back_out the screen being left, and
             * followed it with screen_hand_over -- which is V2's and writes
             * H'11588E. V1 calls screen_back_out and hold_start, and
             * nothing else. */
            case 0x07: screen_back_out(0x02); hold_start(0x0064); return 0;
            case 0x45: screen_back_out(0x30); hold_start(0x0064); return 0;
            case 0x04: screen_back_out(0x03); hold_start(0x0064); return 0;
            case 0x47: screen_back_out(0x46); hold_start(0x0064); return 0;

            default:
                return 0;
            }
        }

        /* H'57EFC4 holds a message the machine wants acting on next, which
         * is taken here and put through the same table. */
        case 0x7F: {
            const u16 next = REG16(0x0057B0F0UL);

            if (next == 0) return 0;
            value = next;
            index = 0x0000;
            /* H'21C448 is the branch back and nothing else: V2 raises
             * H'119E84 -- H'11588E here -- before it, and V1 does not. */
            continue;
        }

        case 0x81:
            REG8(0x00FFFEF8UL) |= 0x20;
            return 0;

        default:
            return 0;
        }
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is pattern_reset_current, which is
 * itself unreachable.
 *
 * H'22B218 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'22B218. The entry under the cursor put back to its plain settings.
 *
 * Everything the panel can change goes back to nothing -- both mirror
 * flags, the tie-off, the needle position and the stitch length -- except
 * the field H'222B60 writes, which goes to 4 rather than 0, and the byte at
 * +H'0A, which is set to 1 for a category H'16 pattern and left alone for
 * every other kind. The stitch length is then read back out of the
 * catalogue, so the entry ends up holding what the pattern says rather than
 * what the operator had made of it.
 *
 * The panel and the picture of the entry are drawn again at the end.
 *
 * The pattern number is the entry's own plus the offset byte, which is how
 * a run of entries that share a number are told apart.
 */
void queue_entry_reset(void)
{
    pattern_params_publish((u16)(
        queue_entry_offset(REG16(0x001158CCUL)) +
        queue_entry_number(REG16(0x001158CCUL))));

    queue_put_bit6(REG16(0x001158CCUL), 0x00);
    queue_put_bit7(REG16(0x001158CCUL), 0x00);
    queue_put_bit3(REG16(0x001158CCUL), 0x00);
    queue_put_low2(REG16(0x001158CCUL), 0x00);
    queue_put_high4(REG16(0x001158CCUL), 0x00);
    queue_put_top3(REG16(0x001158CCUL), 0x04);

    if (REG8(ITEM_TABLE + (u32)(long)(short)(u16)
             (ITEM_STRIDE * queue_entry_number(REG16(0x001158CCUL))) +
             ITEM_CATEGORY) == 0x16) {
        queue_put_byte10(REG16(0x001158CCUL), 0x01);
    }

    queue_put_byte6(REG16(0x001158CCUL), 0x00);
    queue_put_byte5(REG16(0x001158CCUL), 0x00);
    queue_put_low6(REG16(0x001158CCUL), stitch_param_5((u16)(
        queue_entry_offset(REG16(0x001158CCUL)) +
        queue_entry_number(REG16(0x001158CCUL))), 0x00));

    queue_panel_draw(0x0000);
    picker_preview(0x008C, 0x0023, REG16(0x001158CCUL), 0x01);
}

/* H'21D516. "Put this back to how it started", which means one of two
 * things depending on what is showing.
 *
 * With the queue dialog up -- H'FFFEE2 -- it is the entry under the cursor
 * that goes back, and only when the picker will let it: the same three
 * questions as everywhere else. Otherwise it is the pattern itself, taken
 * up again from the catalogue with every panel flag put down.
 *
 * The second half is H'21D516 almost word for word, minus the needle
 * picture and the last mask, and with the catalogue read rather than the
 * flags simply cleared. H'FFFEF9 is anded with H'F0 and then with H'0F,
 * which can only leave nothing; that is in the original, as it is there.
 *
 * NOT PLACED. Its five cases named H'21D516, which is pattern_state_reset
 * -- the original there calls pattern_flags_clear_all and then the exact
 * bit sequence that routine has -- so they were running a routine this one
 * is not, and they are dropped. Where V1 keeps this one is open.
 */
void pattern_reset_current(void)
{
    if (REG8(0x00FFFEE2UL) != 0) {
        if (picker_may_leave()) queue_entry_reset();
        return;
    }

    pattern_take_up((u16)(REG16(0x00FFFEE0UL) + REG8(0x00FFFEFDUL)));

    REG8(0x00FFFEF5UL) &= (u8)~0x08;
    REG8(0x00FFFEF5UL) &= (u8)~0x10;
    REG8(0x00FFFEF6UL) &= (u8)~0x80;
    REG8(0x00FFFEF6UL) &= (u8)~0x40;
    REG8(0x00FFFEF6UL) &= (u8)~0x10;
    REG8(0x00FFFEF5UL) &= (u8)~0x80;
    REG8(0x00FFFEF9UL) = (u8)((u8)(REG8(0x00FFFEF9UL) & 0xF0) & 0x0F);
    REG8(0x00FFFEF5UL) |= 0x04;

    if (REG8(ITEM_TABLE +
             (u32)(u16)(ITEM_STRIDE * REG16(0x00FFFEE0UL)) +
             ITEM_CATEGORY) == 0x16) {
        REG8(0x00FFFEFDUL) = 0x01;   /* H'2230D4; V3 writes nought */
    }

    REG8(0x00FFFEFCUL) = 0x00;
    REG8(0x00FFFEFBUL) = 0x00;
    REG8(0x0011588EUL) = 0x01;
}

/* ---- V2's three-list delete ---------------------------------------------
 * V2's H'210C46 to H'210FCA. Deleting one position from the queue moves
 * three lists at once there: H'11A6D2, which is what the strip shows; and
 * H'11AE2C and H'11AEF6, which are the patterns behind it and the slots
 * they are written to.
 *
 * V1 moves ONE list. queue_list_drop at H'21D698 is the whole of it --
 * nineteen instructions over H'11A6D2 -- and H'11AE2A, H'11AE2C, H'11AEF6
 * and H'11B08A are V2's RAM that V1 names nowhere. All three routines below
 * are unreachable and say so.
 */

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller is queue_entry_delete, which is
 * unreachable and says so. H'210C46 is V2's.
 */
/* What the runs at positions [first] to [last] cost beyond their
 * own places: each run is queue_run_length long and one of that is the
 * position itself. */
u16 queue_run_extra(u16 first, u16 last)
{
    u16 total = 0x0000;
    short at;

    for (at = (short)first; at <= (short)last; at++) {
        total = (u16)(total + (u16)(queue_run_length(
            REG16(ITEM_LIST_OUT +
                  (u32)(long)(short)(u16)((u16)((u16)at << 1)))) - 1));
    }
    return total;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is queue_items_renumber, which is
 * itself unreachable.
 *
 * H'210E94 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'210E94. One pattern's descriptor written over another's.
 *
 * The H'18 bytes are read into a frame first and the frame is what the boot
 * ROM's writer is given -- it cannot read the flash it is programming. */
void item_descriptor_copy(u16 from, u16 to)
{
    u32 rec[6];
    u32 src = STITCH_TABLE + (u32)(long)(short)(u16)(ITEM_STRIDE * from);
    u8 n;

    for (n = 0; n < 6; n++) {
        rec[n] = REG32(src);
        src += 4;
    }

    FLASH_BUSY |= 0x20;
    rom_flash_write(rec,
                    STITCH_TABLE + (u32)(long)(short)(u16)(ITEM_STRIDE * to),
                    0x18);
    FLASH_BUSY &= (u8)~0x20;
}

/* NOT PLACED, and nothing in this build calls it. H'23C96A is not a routine
 * at all: H'23C966..H'23C972 is a table of seven JMP @@aa:8 thunks into the
 * boot ROM -- @@H'04 is rom_host_service at H'1090, @@H'0C is the flash
 * writer at H'0ADC, which is what H'23C96A reaches. The two cases called
 * the flash writer with this routine's arguments and the original never
 * came back; they are dropped.
 *
 * The patterns the queue names copied down onto the slots the
 * display list gives them, descriptor and side records both.
 *
 * H'11AE2C says which pattern each position is and H'11AEF6 says where it
 * is to end up; the run length is set from H'11AE2C's own count first, so
 * that everything downstream agrees about how long the list is. */
void queue_items_renumber(void)
{
    short i;

    item_run_length_set(REG16(ITEM_LIST_IN));

    for (i = 1; i <= (short)REG16(ITEM_LIST_IN); i++) {
        const u32 o = (u32)(long)(short)(u16)((u16)((u16)i << 1));

        item_descriptor_copy(REG16(ITEM_LIST_IN + o),
                             REG16(ITEM_LIST_DISPLAY + o));
        item_records_copy(REG16(ITEM_LIST_IN + o),
                          REG16(ITEM_LIST_DISPLAY + o));
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its one caller was queue_edit_press, and V1's
 * H'21D724 calls queue_list_drop -- H'21D698, nineteen instructions over
 * the one list at H'11A6D2 -- in its place. H'210FCA is V2's, and the
 * H'11AE2A and H'11B08A that queue_run_length reads are V2's RAM: V1 names
 * neither anywhere.
 *
 * The position the cursor is on taken out of the queue.
 *
 * Position one is the queue itself and cannot go; the answer is zero and
 * nothing moves. Otherwise the run at that position is measured, the
 * position comes out of the strip's list, the run's worth of entries comes
 * out of the two pattern lists at the place the runs before it have pushed
 * them to, and every slot after that comes back by the run's length.
 *
 * The answer is the position, which is where the strip is filled from
 * again. */
u16 queue_entry_delete(void)
{
    u16 run;
    short at;
    short i;

    if ((short)REG16(0x0011A6C0UL) <= 0x0001) return 0x0000;

    run = queue_run_length(REG16(ITEM_LIST_OUT +
        (u32)(long)(short)(u16)((u16)(REG16(0x0011A6C0UL) << 1))));

    at = (short)(REG16(0x0011A6C0UL) +
                 queue_run_extra(0x0001, (u16)(REG16(0x0011A6C0UL) - 1)));

    list_delete((u16 *)ITEM_LIST_OUT, REG16(0x0011A6C0UL));

    for (i = 1; i <= (short)run; i++) {
        list_delete((u16 *)ITEM_LIST_IN, (u16)at);
        list_delete((u16 *)ITEM_LIST_DISPLAY, (u16)at);
    }

    for (i = at; i <= (short)REG16(ITEM_LIST_DISPLAY); i++) {
        const u32 o = (u32)(long)(short)(u16)((u16)((u16)i << 1));

        REG16(ITEM_LIST_DISPLAY + o) =
            (u16)(REG16(ITEM_LIST_DISPLAY + o) - run);
    }

    return REG16(0x0011A6C0UL);
}

/* H'223E6C. The live settings watched while the queue's editing panel is up,
 * and the first change of them written into the entry the cursor is on.
 *
 * V2 watches three and this build watches twelve, which is the other way
 * round from everything else in this cluster: V2 is 73 instructions here and
 * V1 is 242, and only 49 line up. The C had V2's three.
 *
 * It keeps its own copy of each, as a word, in H'11EE8E to H'11EEA4 -- V2
 * uses H'11F080, H'11F082 and H'11F084, none of which V1 mentions. [fresh]
 * takes the copies and returns; every other pass walks the twelve in order
 * and acts on the FIRST that has moved, then returns, so one pass is one
 * change however many have happened.
 *
 * Each is read straight out of the settings mirror at H'FFFExx rather than
 * through a getter, which is what V1 does:
 *
 *     copy      read from              written with        offset
 *     11EE8E    FFFEEA                 queue_put_mid4      byte 1 bits 2-5
 *     11EE90    FFFEF6 & H'40          queue_put_bit6      byte 1 bit 6
 *     11EE92    FFFEF6 & H'80          queue_put_bit7      byte 1 bit 7
 *     11EE96    FFFEE4                 queue_put_byte3     byte 3
 *     11EE94    FFFEE7                 queue_put_byte2     byte 2
 *     11EE98    FFFEEC                 queue_put_low6      byte 4 bits 0-5
 *     11EE9A    FFFEFB                 queue_put_byte5     byte 5
 *     11EE9C    FFFEFC                 queue_put_byte6     byte 6
 *     11EE9E    FFFEF5 & H'03          queue_put_low2      byte 7 bits 0-1
 *     11EEA0    FFFEF5 & H'10          queue_put_bit3      byte 7 bit 3
 *     11EEA2    FFFEF9 >> 4 & H'0F     queue_put_high4     byte 7 bits 4-7
 *     11EEA4    FFFEF5 & H'04          queue_put_top3      byte 7 top 3
 *
 * H'11EE94 and H'11EE96 are taken in that order and tested in the other,
 * which is why the table above is not sorted.
 *
 * Two of the twelve redraw the preview when they move -- the two flags in
 * byte 1 -- and the other ten do not. None of the twelve raises H'1158DE,
 * and there is no picker_may_leave gate on any of it: V2 asks that question
 * before writing anything and V1 does not ask it at all.
 */
void queue_settings_track(u8 fresh)
{
    if (fresh != 0) {
        REG16(0x0011EE8EUL) = (u16)REG8(0x00FFFEEAUL);
        REG16(0x0011EE90UL) = (u16)(u8)(REG8(0x00FFFEF6UL) & 0x40);
        REG16(0x0011EE92UL) = (u16)(u8)(REG8(0x00FFFEF6UL) & 0x80);
        REG16(0x0011EE94UL) = (u16)REG8(0x00FFFEE7UL);
        REG16(0x0011EE96UL) = (u16)REG8(0x00FFFEE4UL);
        REG16(0x0011EE98UL) = (u16)REG8(0x00FFFEECUL);
        REG16(0x0011EE9AUL) = (u16)REG8(0x00FFFEFBUL);
        REG16(0x0011EE9CUL) = (u16)REG8(0x00FFFEFCUL);
        REG16(0x0011EE9EUL) = (u16)(u8)(REG8(0x00FFFEF5UL) & 0x03);
        REG16(0x0011EEA0UL) = (u16)(u8)(REG8(0x00FFFEF5UL) & 0x10);
        REG16(0x0011EEA2UL) = (u16)(u8)((REG8(0x00FFFEF9UL) >> 4) & 0x0F);
        REG16(0x0011EEA4UL) = (u16)(u8)(REG8(0x00FFFEF5UL) & 0x04);
        return;
    }

    if ((u16)REG8(0x00FFFEEAUL) != REG16(0x0011EE8EUL)) {
        queue_put_mid4(PICK_POS, REG8(0x00FFFEEAUL));
        REG16(0x0011EE8EUL) = (u16)REG8(0x00FFFEEAUL);
        return;
    }

    if ((u16)(u8)(REG8(0x00FFFEF6UL) & 0x40) != REG16(0x0011EE90UL)) {
        queue_put_bit6(PICK_POS, (u8)(REG8(0x00FFFEF6UL) & 0x40));
        REG16(0x0011EE90UL) = (u16)(u8)(REG8(0x00FFFEF6UL) & 0x40);
        picker_preview(0x0084, 0x0059, PICK_POS, 0x01);
        return;
    }

    if ((u16)(u8)(REG8(0x00FFFEF6UL) & 0x80) != REG16(0x0011EE92UL)) {
        queue_put_bit7(PICK_POS, (u8)(REG8(0x00FFFEF6UL) & 0x80));
        REG16(0x0011EE92UL) = (u16)(u8)(REG8(0x00FFFEF6UL) & 0x80);
        picker_preview(0x0084, 0x0059, PICK_POS, 0x01);
        return;
    }

    if ((u16)REG8(0x00FFFEE4UL) != REG16(0x0011EE96UL)) {
        queue_put_byte3(PICK_POS, REG8(0x00FFFEE4UL));
        REG16(0x0011EE96UL) = (u16)REG8(0x00FFFEE4UL);
        return;
    }

    if ((u16)REG8(0x00FFFEE7UL) != REG16(0x0011EE94UL)) {
        queue_put_byte2(PICK_POS, REG8(0x00FFFEE7UL));
        REG16(0x0011EE94UL) = (u16)REG8(0x00FFFEE7UL);
        return;
    }

    if ((u16)REG8(0x00FFFEECUL) != REG16(0x0011EE98UL)) {
        queue_put_low6(PICK_POS, REG8(0x00FFFEECUL));
        REG16(0x0011EE98UL) = (u16)REG8(0x00FFFEECUL);
        return;
    }

    if ((u16)REG8(0x00FFFEFBUL) != REG16(0x0011EE9AUL)) {
        queue_put_byte5(PICK_POS, REG8(0x00FFFEFBUL));
        REG16(0x0011EE9AUL) = (u16)REG8(0x00FFFEFBUL);
        return;
    }

    if ((u16)REG8(0x00FFFEFCUL) != REG16(0x0011EE9CUL)) {
        queue_put_byte6(PICK_POS, REG8(0x00FFFEFCUL));
        REG16(0x0011EE9CUL) = (u16)REG8(0x00FFFEFCUL);
        return;
    }

    if ((u16)(u8)(REG8(0x00FFFEF5UL) & 0x03) != REG16(0x0011EE9EUL)) {
        queue_put_low2(PICK_POS, (u8)(REG8(0x00FFFEF5UL) & 0x03));
        REG16(0x0011EE9EUL) = (u16)(u8)(REG8(0x00FFFEF5UL) & 0x03);
        return;
    }

    if ((u16)(u8)(REG8(0x00FFFEF5UL) & 0x10) != REG16(0x0011EEA0UL)) {
        queue_put_bit3(PICK_POS, (u8)(REG8(0x00FFFEF5UL) & 0x10));
        REG16(0x0011EEA0UL) = (u16)(u8)(REG8(0x00FFFEF5UL) & 0x10);
        return;
    }

    if ((u16)(u8)((REG8(0x00FFFEF9UL) >> 4) & 0x0F) != REG16(0x0011EEA2UL)) {
        queue_put_high4(PICK_POS, (u8)((REG8(0x00FFFEF9UL) >> 4) & 0x0F));
        REG16(0x0011EEA2UL) = (u16)(u8)((REG8(0x00FFFEF9UL) >> 4) & 0x0F);
        return;
    }

    if ((u16)(u8)(REG8(0x00FFFEF5UL) & 0x04) != REG16(0x0011EEA4UL)) {
        queue_put_top3(PICK_POS, (u8)(REG8(0x00FFFEF5UL) & 0x04));
        REG16(0x0011EEA4UL) = (u16)(u8)(REG8(0x00FFFEF5UL) & 0x04);
    }
}

/* H'2241FC. Screen H'42's press: the queue's editing panel.
 *
 * V2 has 521 instructions here and eleven boxes, dispatched by a search
 * through a table at H'22ACD6; six of them are the controls of the panel
 * itself, each asking three questions before it will move. V1 has 126, and
 * 104 of them line up, so the pairing is right and the C was carrying 395
 * instructions this build has not got.
 *
 * What is left is four boxes and no panel: a step back, a step on, and the
 * two "add a marker" keys. No queue_panel_draw anywhere -- not in the fresh
 * arm, not after any box -- no hitbox work, no H'1158DE, and none of the six
 * controls. The touch range is H'0E to H'11, four boxes, where V2 asks for
 * H'0B to H'15.
 *
 * The box numbers are their own, not V2's plus a constant: H'49, H'4A, H'85
 * and H'87 against V2's H'40, H'41, H'80 and H'82.
 *
 * picker_preview is called with H'0084 and H'0059 where V2 passes H'008C and
 * H'0023, and it is the only thing the fresh arm does besides raising
 * H'11EEA6.
 *
 * The two marker keys raise H'1158E2 and H'1158E3 after calling
 * queue_add_entry and throw its answer away. V2 raises the byte first and
 * puts it back down if the add refused.
 */
void queue_edit_screen(u8 fresh)
{
    u16 value = 0, index = 0;

    if (fresh != 0) {
        picker_preview(0x0084, 0x0059, PICK_POS, 0x00);
        REG8(0x0011EEA6UL) = 0x01;
    }

    if (REG8(0x0011EEA6UL) == 0x01) {
        queue_settings_track(0x01);
        REG8(0x0011EEA6UL) = 0x00;
    } else {
        queue_settings_track(0x00);
    }

    if (touch_hit(0x000E, 0x0011, &value, &index) != 0x03) return;

    if (value == 0x0049) {                /* a step back along the queue */
        message_show_held(index);
        picker_back(0x0001);
        picker_preview(0x0084, 0x0059, PICK_POS, 0x00);
        REG8(0x0011EEA6UL) = 0x01;
        return;
    }

    if (value == 0x004A) {                /* and a step on */
        message_show_held(index);
        picker_forward(0x0001);
        picker_preview(0x0084, 0x0059, PICK_POS, 0x00);
        REG8(0x0011EEA6UL) = 0x01;
        return;
    }

    if (value == 0x0085) {                /* the two markers, H'3FF and
                                           * H'3FE */
        message_show_held(index);
        queue_add_entry(0x03FF, 0x0000);
        REG8(0x001158E2UL) = 0x01;
        picker_preview(0x0084, 0x0059, PICK_POS, 0x00);
        return;
    }

    if (value == 0x0087) {
        message_show_held(index);
        queue_add_entry(0x03FE, 0x0000);
        REG8(0x001158E3UL) = 0x01;
        picker_preview(0x0084, 0x0059, PICK_POS, 0x00);
        return;
    }
}

/* NO V1 ADDRESS. The low six bits of a record's byte nought -- the reader
 * that pairs with the writer at H'2229DC.
 *
 * The comment used to claim H'222A24, and cases there failed: H'222A24 is
 * another WRITER, the one that puts a byte into the record's byte one, and
 * H'222A44 and H'222A64 are the two after it. V1 has no reader routine for
 * byte nought at all -- H'203CE2, inside queue_entry_unpack, is the only
 * place in the image that reads it, and it reads it inline. So this is a
 * helper of the port's with nothing to point at, and it keeps no address
 * rather than keeping a wrong one. */
u8 queue_get_low6(u16 rec)
{
    return (u8)(REG8(QREC(rec) + 4) & 0x3F);
}

/* H'223398. The boxes of a run given their own numbers, drawn as digits in
 * the top left of each. The number starts at [start] and counts on.
 *
 * The original copies the whole H'12-byte box entry into a frame first and
 * works from the copy, which changes nothing outside it. */
void hitbox_numbers_draw(u16 first, u16 last, u16 start)
{
    u16 n = start;
    short i;

    for (i = (short)first; i <= (short)last; i++) {
        const u32 e = REG32(0x0011A672UL) +
            (u32)(long)(short)(u16)(0x0012 * (u16)i);
        const u16 bx = REG16(e + 0x00);
        const u16 by = REG16(e + 0x02);
        char text[4];

        int_to_decimal((short)n, text);
        n = (u16)(n + 1);
        text_draw(text, (u16)(bx + 0x0E), (u16)(by + 0x01),
                  (u16)(bx + 0x1F), (u16)(by + 0x08), 0x0001, 0x00,
                  (const u8 *)0x00115500UL);
    }
}

/* H'223BC4. A run of boxes marked with whether the range they stand for is
 * one entry or more. A box already in some state of its own is left alone. */
void picker_range_mark(u16 first, u16 last, u16 which)
{
    u16 w = which;
    short i;

    if ((short)first < 1) return;

    for (i = (short)first; i <= (short)last; i++, w = (u16)(w + 1)) {
        if (hitbox_kind((u16)i) != 0) continue;

        if (REG16(0x0011EA8CUL + (u32)(long)(short)(u16)((u16)(w << 2))) ==
            REG16(0x0011EA8EUL + (u32)(long)(short)(u16)((u16)(w << 2)))) {
            hitbox_paint((u16)i, 0x00);
        } else {
            hitbox_paint((u16)i, 0x01);
        }
    }
}

/* H'223C42. One of the ranges closed up: every entry above its first taken
 * out of the queue, the picker's ends brought back to it, the queue's ranges
 * written down again and the picker rebuilt. */
void picker_range_close(u16 box, u16 which)
{
    const u32 off = (u32)(long)(short)(u16)((u16)(which << 2));
    u16 at;
    short i;

    if (REG16(0x0011EA8CUL + off) == REG16(0x0011EA8EUL + off)) return;

    at = (u16)(REG16(0x0011EA8CUL + off) + 1);

    for (i = (short)at; i <= (short)REG16(0x0011EA8EUL + off); i++) {
        queue_remove_record(at);
    }

    REG16(0x001158D2UL) = REG16(0x0011EA8CUL + off);
    REG16(0x001158D0UL) = REG16(0x0011EA8CUL + off);

    queue_save_ranges();
    picker_rebuild(which);
    picker_range_mark(box, box, which);
}

/* H'223CFC. The bar across the bottom of the module screens: how full the
 * machine's own store is, as a percentage of a hundred, drawn from x H'2D to
 * H'C4 in the back buffer. Anything outside nought to a hundred is left
 * alone; nought and a hundred are the two ends drawn whole. */
void percent_bar_draw(void)
{
    const float step = 1.5252523f;
    const float base = 45.0f - 1.5252523f;
    const u16 raw = (u16)(((u16)REG8(0x00568001UL) << 8) |
                          (u16)REG8(0x00568000UL));
    const short n = (short)((long)(short)raw / 10);
    u16 x;

    if (n < 0) return;
    if (n > 0x0064) return;

    if (n == 0x0064) {
        draw_rect(0x002D, 0x0007, 0x00C4, 0x0025, LCD_FRAME_B, 0x02, 0x01);
        return;
    }

    if (n == 0) {
        draw_rect(0x002D, 0x0007, 0x00C4, 0x0025, LCD_FRAME_B, 0x00, 0x01);
        return;
    }

    x = (u16)(int)((float)n * step + base + 0.5f);
    draw_rect(0x002D, 0x0007, x, 0x0025, LCD_FRAME_B, 0x02, 0x01);
    draw_rect((u16)(x + 1), 0x0007, 0x00C4, 0x0025, LCD_FRAME_B, 0x00, 0x01);
}

/* H'22345A. The picker strip five screens share: fifteen numbered boxes with
 * a page of the queue's ranges in them, two arrows, and the four keys along
 * the bottom.
 *
 * ANY non-zero [mode] lays the whole thing out -- H'223460 tests the
 * argument against nought and nothing else. V2 has one arm for 1 and
 * another for 2 that only puts the two marks back, and the C had both, so
 * every case calling this with 3 (21 of its 24) did nothing at all where
 * the original drew the screen.
 * H'1158EA is which range the first box stands for and H'1158EC which box
 * the cursor is on; H'11EE8C and H'11EE8D remember whether each arrow has
 * been drawn, so that reaching an end blanks one and leaving it puts it
 * back.
 *
 * Paging is by five: H'17 goes back a page and H'18 on a page, and each
 * scrolls the strip itself with a region copy in both buffers rather than
 * drawing it again.
 */
void picker_strip_screen(u16 mode)
{
    u16 value = 0, index = 0;

    if (mode != 0x0000) {
        REG8(0x0011EE8CUL) = 0x00;
        REG8(0x0011EE8DUL) = 0x01;
        hitbox_blit(0x0010, LCD_FRAME_A, 0x003B053FUL);
        /* H'223496. The three go up together, and that is all: V2 also
         * copies H'1158CE into H'1158E4, raises H'1158DF, calls picker_goto
         * and picker_cursor and pushes the screen stack on the way out.
         * None of it is here. */
        REG16(0x001158ECUL) = 0x0001;
        REG16(0x001158CEUL) = 0x0001;
        REG16(0x001158EAUL) = 0x0001;

        percent_bar_draw();
        hitbox_numbers_draw(0x0001, 0x000F, REG16(0x001158EAUL));
        picker_range_mark(0x0001, 0x000F, REG16(0x001158EAUL));
        hitbox_set_state(0x0001, 0x0001, 0x01, 0);
        picker_rebuild(0x0001);
    }

    /* V2 asks H'119EEF here and closes a range on it. H'119EEF is V2's --
     * nine places in the C and V1 refs none of them -- and H'223500 goes
     * straight from the layout to the touch. */

    if (touch_hit(0x0001, 0x0015, &value, &index) != 0x03) return;

    /* The box numbers are V1's own, not V2's shifted: H'10 and H'11 page,
     * H'12 and H'13 are the arrows, H'14 closes a range and H'15 leaves.
     * V2 numbers them H'17, H'18, H'40, H'41, H'0E and H'19, and the C had
     * those, so every press the original read as a page or an arrow fell
     * through here and did nothing.
     *
     * The fifteen boxes are the fall-through, tested last and with no
     * hitbox_flag gate in front of them -- H'2238C8 goes straight to
     * hitbox_kind. */

    if (value == 0x0010) {
        /* A page back. */
        if ((short)REG16(0x001158EAUL) < 0x0006) return;
        message_show_held(index);

        region_copy(0x0008, 0x002C, 0x00C2, 0x0071, 0x0053,
                    LCD_FRAME_A, LCD_FRAME_A);
        if ((short)REG16(0x001158ECUL) <= 0x000F) {
            hitbox_set_state(REG16(0x001158ECUL), REG16(0x001158ECUL), 0x00, 0);
        }
        region_copy(0x0008, 0x002C, 0x00C2, 0x0071, 0x0053,
                    LCD_FRAME_B, LCD_FRAME_B);
        REG16(0x001158ECUL) = (u16)(REG16(0x001158ECUL) + 5);
        if ((short)REG16(0x001158ECUL) <= 0x000F) {
            hitbox_set_state(REG16(0x001158ECUL), REG16(0x001158ECUL), 0x01, 0);
        }
        REG16(0x001158EAUL) = (u16)(REG16(0x001158EAUL) - 5);
        hitbox_numbers_draw(0x0001, 0x0005, REG16(0x001158EAUL));
        picker_range_mark(0x0001, 0x0005, REG16(0x001158EAUL));

        if ((short)REG16(0x001158EAUL) < 0x0006) {
            REG8(0x0011EE8CUL) = 0x00;
            hitbox_blit(0x0010, LCD_FRAME_A, 0x003B053FUL);
        }
        if (REG8(0x0011EE8DUL) == 0) {
            REG8(0x0011EE8DUL) = 0x01;
            hitbox_blit(0x0011, LCD_FRAME_A, 0x003B057BUL);
        }
        return;
    }

    if (value == 0x0011) {
        /* And a page on. */
        if ((short)REG16(0x001158EAUL) >= 0x00F1) return;
        message_show_held(index);

        region_copy(0x0008, 0x0053, 0x00C2, 0x0098, 0x002C,
                    LCD_FRAME_A, LCD_FRAME_A);
        if ((short)REG16(0x001158ECUL) <= 0x000F) {
            hitbox_set_state(REG16(0x001158ECUL), REG16(0x001158ECUL), 0x00, 0);
        }
        region_copy(0x0008, 0x0053, 0x00C2, 0x0098, 0x002C,
                    LCD_FRAME_B, LCD_FRAME_B);
        REG16(0x001158ECUL) = (u16)(REG16(0x001158ECUL) - 5);
        if ((short)REG16(0x001158ECUL) <= 0x000F) {
            hitbox_set_state(REG16(0x001158ECUL), REG16(0x001158ECUL), 0x01, 0);
        }
        REG16(0x001158EAUL) = (u16)(REG16(0x001158EAUL) + 5);
        hitbox_numbers_draw(0x000B, 0x000F, (u16)(REG16(0x001158EAUL) + 10));
        picker_range_mark(0x000B, 0x000F, (u16)(REG16(0x001158EAUL) + 10));

        if (REG16(0x001158EAUL) == 0x00F1) {
            REG8(0x0011EE8DUL) = 0x00;
            hitbox_blit(0x0011, LCD_FRAME_A, 0x003B05B7UL);
        }
        if (REG8(0x0011EE8CUL) == 0) {
            REG8(0x0011EE8CUL) = 0x01;
            hitbox_blit(0x0010, LCD_FRAME_A, 0x003B0503UL);
        }
        return;
    }

    if (value == 0x0012) {
        /* H'223844. V2 does not save the backdrop after either arrow. */
        if (REG8(0x0011AFE2UL) == 0) return;
        message_show_held(index);
        picker_back(0x0001);
        dialog_backdrop_save(0x01);
        return;
    }

    if (value == 0x0013) {
        if (REG8(0x0011AFE3UL) == 0) return;
        message_show_held(index);
        picker_forward(0x0001);
        dialog_backdrop_save(0x01);
        return;
    }

    if (value == 0x0014) {
        /* H'22387A. V2 puts up dialog H'02 here; V1 closes the range the
         * cursor is on and redraws the bar. */
        message_show_held(index);
        picker_range_close(REG16(0x001158ECUL), REG16(0x001158CEUL));
        percent_bar_draw();
        return;
    }

    if (value == 0x0015) {
        /* H'2238A2. No screen_stack_pop, no backdrop save and H'1158DF is
         * left alone -- V2 does all three. */
        message_show_held(index);
        lcd_buffer_fill(LCD_FRAME_B, 0x00);
        screen_from_slot(0x01);
        REG8(0x0011A662UL) = 0x01;
        return;
    }

    /* One of the fifteen: the cursor moves to it. */
    if (hitbox_kind(index) != 0) return;

    hitbox_set_state(REG16(0x001158ECUL), REG16(0x001158ECUL), 0x00, 0);
    picker_range_mark(REG16(0x001158ECUL), REG16(0x001158ECUL),
                      REG16(0x001158CEUL));
    hitbox_set_state(index, index, 0x01, 0);
    REG16(0x001158ECUL) = index;
    REG16(0x001158CEUL) = (u16)(REG16(0x001158EAUL) + index - 1);
    picker_rebuild(REG16(0x001158CEUL));
}

/* H'206732. A pattern's cached parameters written into its queue record,
 * each one only if its own flag says so.
 *
 * Sixteen arguments: whether to mark the queue dirty, which record, and
 * then seven flag-and-value pairs. The record is the sixteen bytes at
 * H'0E4010 plus the slot times sixteen, and the seven land at offsets H'01,
 * H'03, H'04, H'05, H'08, H'06 and H'09 -- except that two of them move when
 * bit 6 of H'115D95 is down, to H'02 and H'07 instead, which is the same
 * pair of fields for the other kind of stitch.
 *
 * Byte nought's low six bits are rewritten last: one normally, two when bit
 * 6 was up, and bit 7 is the only thing kept from what was there. A record
 * whose low bits were already nought counts as one. */
/* NOT PLACED. H'206732 is the address applicationv2's comment for this routine
 * claims, which means the port's model never translated it -- and the two
 * images put almost nothing in the same place, so it is V2's. In V1 it is
 * two stores into H'119DC0 and H'119DBF, and stitch_params_set claims the same address. tools/v2addr.py is what finds these. */

void queue_record_set(u8 mark, u16 slot,
                      u8 set_a, u8 a, u8 set_b, u8 b, u8 set_c, u8 c,
                      u8 set_d, u8 d, u8 set_e, u8 e, u8 set_f, u8 f,
                      u8 set_g, u8 g)
{
    const u32 rec = 0x00115DAEUL + (u32)(u16)((u16)slot << 4);
    u8 kind = (u8)(REG8(rec) & 0x3F);

    if (kind == 0x00) kind = 0x01;

    if (mark != 0) {
        REG8(0x00115C82UL) |= 0x01;
        REG8(0x00110D0BUL) &= (u8)~0x08;
    }

    if (set_a != 0) REG8(rec + 0x01) = a;

    if (REG8(0x00115D95UL) & 0x40) {
        if (set_b != 0) REG8(rec + 0x03) = b;
        if (set_e != 0) REG8(rec + 0x08) = e;
        kind = 0x02;
    } else {
        if (set_b != 0) REG8(rec + 0x02) = b;
        if (set_e != 0) REG8(rec + 0x07) = e;
    }

    if (set_c != 0) REG8(rec + 0x04) = c;
    if (set_d != 0) REG8(rec + 0x05) = d;
    if (set_f != 0) REG8(rec + 0x06) = f;
    if (set_g != 0) REG8(rec + 0x09) = g;

    REG8(rec) = (u8)(REG8(rec) & 0x80);
    REG8(rec) = (u8)(REG8(rec) | kind);
}
