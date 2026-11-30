/* The artista 180 application, rebuilt in C: the stitch database, and
 * making a pattern current.
 *
 * Part of the reconstruction. app.h holds the addresses these
 * routines work through and the declaration of every one of them
 * that another file calls.
 */
#include "app.h"

/* The descriptor for a pattern, and the base of its working copy. */
u32 stitch_record(u16 n)
{
    return STITCH_TABLE + (u32)((u16)0x0018 * n);
}

u32 stitch_work(u16 n)
{
    return STITCH_WORKING + (u32)(u16)(n << 4);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are the six stitch_param readers and
 * pattern_is_group, and every one of them is itself unreachable.
 *
 * H'2027FC is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'2027FC. One byte out of a pattern's data, by index. */
u8 pattern_byte(u16 n, u16 index)
{
    u32 p;

    if (STITCH_SET == 0xAA) p = REG32(stitch_record(n));
    else                    p = REG32(stitch_record(n) + 4);

    if (REG8(p + 7) & 0x80) p = REG32(p + 0x14);

    return REG8(p + index);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are the six stitch_param readers, and
 * every one of them is itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* Which kind to answer by. The working copy's own kind wins, but only when
 * it has one and only when the caller asked for it; otherwise the
 * catalogue's. This is the head of all six readers. */
static u8 stitch_kind(u16 n, u8 use_working)
{
    u8 kind = (u8)(REG8(stitch_work(n)) & 0x3F);

    if (kind == 0 || use_working == 0) kind = REG8(stitch_record(n) + 0x16);
    return kind;
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are pattern_params_publish,
 * pattern_take_up, queue_put_params, sew_params_from_pattern and
 * stitch_params_reload_one, and every one of them is itself unreachable.
 *
 * H'202B7A is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'202B7A. */
u8 stitch_param_1(u16 n, u8 use_working)
{
    switch (stitch_kind(n, use_working)) {
    case 0x80: return REG8(0x0057D000UL + (u32)(u16)(n << 2));
    case 0x81: case 0x82: case 0x01: case 0x02:
        return REG8(stitch_work(n) + 1);
    default:
        return pattern_byte(n, 0x0009);
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are pattern_params_publish,
 * pattern_take_up, queue_put_params, sew_params_from_pattern and
 * stitch_params_reload_one, and every one of them is itself unreachable.
 *
 * H'202A06 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'202A06. */
u8 stitch_param_2(u16 n, u8 use_working)
{
    switch (stitch_kind(n, use_working)) {
    case 0x80:
        return REG8(0x57B6D7UL + (u32)(u16)(n << 2));
    case 0x81:
        if (!STITCH_ALT_MODE) return REG8(stitch_work(n) + 2);
        return REG8(0x57B6D7UL + (u32)(u16)(n << 2));
    case 0x82:
        if (STITCH_ALT_MODE) return REG8(stitch_work(n) + 3);
        return REG8(stitch_work(n) + 2);
    case 0x01:
        if (!STITCH_ALT_MODE) return REG8(stitch_work(n) + 2);
        return pattern_byte(n, 0x000B);
    case 0x02:
        if (STITCH_ALT_MODE) return REG8(stitch_work(n) + 3);
        return REG8(stitch_work(n) + 2);
    default:
        return pattern_byte(n, 0x000B);
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are pattern_params_publish,
 * pattern_take_up, queue_put_params and stitch_params_reload_one, and
 * every one of them is itself unreachable.
 *
 * H'20290C is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'20290C. The only one whose data byte holds two things: the low nibble
 * is this parameter and the high nibble is something else. */
u8 stitch_param_4(u16 n, u8 use_working)
{
    switch (stitch_kind(n, use_working)) {
    case 0x80: return REG8(0x57B6D9UL + (u32)(u16)(n << 2));
    case 0x81: case 0x82: case 0x01: case 0x02:
        return REG8(stitch_work(n) + 4);
    default:
        return (u8)(pattern_byte(n, 0x000D) & 0x0F);
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are pattern_params_publish,
 * pattern_take_up, queue_entry_reset, queue_put_params,
 * sew_params_from_pattern and stitch_params_reload_one, and every one of
 * them is itself unreachable.
 *
 * H'202C70 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* V2's H'202C70 leaves the pattern number behind at H'11A37E whether or not
 * it goes on to use it. V1 does not: the routine has no counterpart in the
 * code map at all, V1 never names H'11A37E anywhere -- V2 names it twice --
 * and every queue_add_entry case had the original leaving that word alone
 * while the rebuild wrote it.
 *
 * app_service.c still reads H'11A37E for the service screen. That read is
 * V2's address too and is just as wrong, but it is in diag_screen's
 * neighbourhood, which does not align at all and wants its own pass. */
u8 stitch_param_5(u16 n, u8 use_working)
{
    u8 kind;

    kind = (u8)(REG8(stitch_work(n)) & 0x3F);
    if (kind == 0 || use_working == 0) kind = REG8(stitch_record(n) + 0x16);

    switch (kind) {
    case 0x81: case 0x82: case 0x01: case 0x02:
        return REG8(stitch_work(n) + 5);
    default:
        return pattern_byte(n, 0x000F);
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are queue_put_params and
 * stitch_params_reload_one, and every one of them is itself unreachable.
 *
 * H'202D6E is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'202D6E. No catalogue value and no default: outside the working copy
 * this parameter simply does not exist. */
u8 stitch_param_6(u16 n, u8 use_working)
{
    switch (stitch_kind(n, use_working)) {
    case 0x81: case 0x82: case 0x01: case 0x02:
        return REG8(stitch_work(n) + 6);
    default:
        return 0;
    }
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its callers are queue_put_params and
 * stitch_params_reload_one, and every one of them is itself unreachable.
 *
 * H'202E38 is V2's: V1 does not call that address.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* H'202E38. */
u8 stitch_param_7(u16 n, u8 use_working)
{
    switch (stitch_kind(n, use_working)) {
    case 0x81: case 0x01:
        if (!STITCH_ALT_MODE) return REG8(stitch_work(n) + 7);
        return 0;
    case 0x82: case 0x02:
        if (STITCH_ALT_MODE) return REG8(stitch_work(n) + 8);
        return REG8(stitch_work(n) + 7);
    default:
        return 0;
    }
}

/* H'206732. All six back into the working copy, each behind its own "this
 * one is present" flag, and the working copy's kind set to say it now holds
 * something. The kind becomes 2 in the alternate mode and 1 otherwise; bit 7
 * of the kind byte is the one thing kept across the write.
 *
 * The leading argument is a mark: when it is set, something elsewhere is
 * told the pattern has been edited.
 */
/* NOT PLACED. H'206732 is the address applicationv2's comment for this routine
 * claims, which means the port's model never translated it -- and the two
 * images put almost nothing in the same place, so it is V2's. In V1 it is
 * two stores into H'119DC0 and H'119DBF, and queue_record_set claims the same address. tools/v2addr.py is what finds these. */

void stitch_params_set(u8 mark, u16 n,
                       u8 f1, u8 v1, u8 f2, u8 v2, u8 f3, u8 v3,
                       u8 f4, u8 v4, u8 f5, u8 v5, u8 f6, u8 v6,
                       u8 f7, u8 v7)
{
    u32 w = stitch_work(n);
    u8 kind = (u8)(REG8(w) & 0x3F);

    if (kind == 0) kind = 0x01;

    if (mark != 0) {
        REG8(0x00115C82UL) |= 0x01;
        REG8(0x00110D0BUL) &= (u8)~0x08;
    }

    if (f1 != 0) REG8(w + 1) = v1;

    if (STITCH_ALT_MODE) {
        if (f2 != 0) REG8(w + 3) = v2;
        if (f5 != 0) REG8(w + 8) = v5;
        kind = 0x02;
    } else {
        if (f2 != 0) REG8(w + 2) = v2;
        if (f5 != 0) REG8(w + 7) = v5;
    }

    if (f3 != 0) REG8(w + 4) = v3;
    if (f4 != 0) REG8(w + 5) = v4;
    if (f6 != 0) REG8(w + 6) = v6;
    if (f7 != 0) REG8(w + 9) = v7;

    REG8(w) = (u8)(REG8(w) & 0x80);
    REG8(w) = (u8)(REG8(w) | kind);
}

/* UNREACHABLE in this build, and kept only as transcription.
 *
 * Reached from nowhere: its only caller is stitch_params_reload, which is
 * itself unreachable.
 *
 * Left in place rather than deleted, the same way module_fetch_step is.
 */
/* One pattern's six parameters read out of the catalogue and written into
 * its working copy. Reading with use_working clear is what makes this a
 * reload of the defaults rather than a copy of what is already there. */
static void stitch_params_reload_one(u16 n)
{
    u8 p6 = stitch_param_6(n, 0);
    u8 p7 = stitch_param_7(n, 0);
    u8 p5 = stitch_param_5(n, 0);
    u8 p4 = stitch_param_4(n, 0);
    u8 p2 = stitch_param_2(n, 0);
    u8 p1 = stitch_param_1(n, 0);

    stitch_params_set(0, n, 1, p1, 1, p2, 1, p4, 1, p5, 1, p7, 1, p6, 1, 0);
}

/* NOT PLACED. H'208A46 is the tail RTS of the routine before it, nothing in
 * V1 calls that address, and nothing in this build calls this routine
 * either. See analysis/unplaced_routines.md.
 *
 * The two reserved patterns, H'03FE and H'03FF. */
void stitch_params_reload(void)
{
    stitch_params_reload_one(0x03FE);
    stitch_params_reload_one(0x03FF);
}

/* ---- making a pattern current --------------------------------------------
 * H'205E70 and everything under it. Choosing a stitch is not a matter of
 * setting one number: the pattern's parameters have to be brought out of the
 * database into the live sewing block, the limits and the motor positions
 * recomputed from them, and the panel told what has changed. This is the
 * layer that does it, built from the bottom up.
 *
 * Three blocks of RAM matter throughout:
 *
 *   H'FFFEE2..H'FFFEFF  the live sewing parameters, what the interrupt
 *                       handlers and the motors read
 *   H'115D94..H'FFFEF9  the pattern's own copy, as selected
 *   H'11A3AE..H'11A3B8  a saved set, so a temporary change can be undone
 *
 * H'115C82 collects "this changed" bits for whatever redraws the panel.
 */

/* NOT PLACED. The two parameters the knobs drive, each held in a pair of
 * bytes and stored at twice the value it is given. Which of the two is the
 * stitch width and which the length is not established here.
 *
 * Both named H'201016, which is sew_variant_load -- the original there
 * copies H'12 bytes out of the table at H'115CC4 into H'115D8E -- and
 * sew_variant_load passes its own case at that address. One case each is
 * dropped. */
u8 sew_param_a_set(u8 v)
{
    /* V2 writes two addresses here; both were mapped onto H'119DB3, which
     * left the store doubled. V1 writes it once. */
    v = (u8)(v << 1);
    REG8(0x00119DB3UL) = v;
    return v;
}

/* NOT ENTERED BY ANY CASE. It has four callers and every one of
 * them is never entered: pattern_params_publish, pattern_take_up,
 * stitch_working_load and sew_params_clamp. */
u8 sew_param_b_set(u8 v)
{
    /* H'11A3E2 is V2's; V1's image never names it. Only H'119DB4 is
     * written here. */
    v = (u8)(v << 1);
    REG8(0x00119DB4UL) = v;
    return v;
}

/* H'200E46. Walks back down the catalogue while byte +H'17 of the
 * descriptor reads 1, and hands back the first value that is not. Byte
 * H'17 marks a pattern as a continuation of the one before it, so this is
 * how the head of a run is found -- though what it returns is the marker,
 * not where it stopped. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'200E46: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

u16 stitch_run_head(u16 n)
{
    u8 mark = REG8(stitch_record(n) + 0x17);

    while (mark == 0x01) {
        n--;
        mark = REG8(stitch_record(n) + 0x17);
    }
    return mark;
}

/* H'200D5A, H'200D76. Two of the "busy" bits let go. */
void sew_clear_busy_3(void)
{
    REG8(0x00110D07UL) &= (u8)~0x08;
    REG8(0x00115C93UL) = 0;
}

void sew_clear_busy_4(void)
{
    REG8(0x00110D07UL) &= (u8)~0x10;
    REG8(0x00115C93UL) = 0;
}

/* H'200D0A. Bit 6 of H'110D04 down, and nothing else: the exact opposite of
 * sew_edge_off_b, and five instructions like it. V2's H'201834 is eleven --
 * bit 7 of H'110D05 and bit 5 of H'FFFEF8 down and H'115DAC cleared on top
 * -- and the port carried all three. */
void sew_stop_flags_clear(void)
{
    REG8(0x00110D04UL) &= (u8)~0x40;
}

/* H'201BB0. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'201BB0: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void sew_flag_copy_6(void)
{
    if (REG8(0xFFFEF5UL) & 0x40) REG8(0x00FFFEF5UL) |= 0x40;
}

/* H'206646, H'206662. Two bytes of a block on the bus at H'0E0000. */
/* NOT PLACED -- but only the CODE addresses. H'206646 and H'206662 are the
 * two applicationv2's comment claims, word for word, and in V1 H'206646 is
 * the middle of a different sequence altogether: read H'060000, NOT it,
 * keep it at H'119DB8, and the same again sixteen bytes later into
 * H'119DB9. So the port never found these two one-line getters in V1, and
 * no JSR or BSR names either address.
 *
 * The DATA address is a different question and the answer is the other way:
 * H'0E0010 is in the bus block at H'0E0000, which is at the same place in
 * both machines, so reading it is right rather than untranslated. The two
 * halves of this comment are not in conflict -- V2's code address is wrong
 * here and V2's bus address is not.
 *
 * NOT ENTERED BY ANY CASE. Nothing in V1 calls it: V2 works the
 * stitch time from stitch_length_limit() less bus_byte_10(), and V1
 * reads one byte at H'0E0013 instead. */
u8 bus_byte_10(void) { return REG8(0x0E0010UL); }
/* NOT ENTERED BY ANY CASE. Its one caller is stitch_length_limit,
 * which is never entered either. H'0E0011 is in the shared bus block,
 * the same way H'0E0010 above is. */
u8 bus_byte_11(void) { return REG8(0x0E0011UL); }

/* H'204800 and H'204824. The stitch length as the operator sees it.
 *
 * H'115D88 holds it in fifteenths of the machine's own unit and offset by
 * the block byte at H'0E0010; the screen works in whole units. The two are
 * the round trip: fifteen-hundredths out with rounding, and back the other
 * way with the flags that say the pattern has been changed.
 *
 * The offset goes the other way round here than in V3. This build adds the
 * block byte on the way out (H'2066CE) and takes it off on the way back
 * (H'2066E6); V3 subtracts at H'2066C0 and adds at H'204822.
 */
u8 stitch_length_shown(void)
{
    const short scaled =
        (short)((short)(0x0F * (u16)REG8(0x00115D88UL)) + 0x0032);

    /* H'20481C. The quotient is the answer: V2 adds the block byte to it on
     * the way out. */
    return (u8)((short)scaled / 100);
}

/* H'204824. Seventeen instructions: scale, store, and raise two bits. V2
 * takes bus_byte_10 off the argument first and raises two more bits
 * afterwards -- H'FFFEF7 bit 3 down and H'FFFEF5 bit 6 up -- and the C had
 * all of it. H'20482C multiplies the argument as it stands. */
void stitch_length_choose(u8 shown)
{
    const short scaled = (short)((short)(0x64 * (u16)shown) + 0x0007);

    REG8(0x00115D88UL) = (u8)((u8)((short)scaled / 15) + 0xFE);

    REG8(0x00110D04UL) |= 0x08;
    REG8(0x00FFFEFAUL) |= 0x80;
}

/* H'200F62. The pattern's working parameters out to the live ones.
 *
 * Twelve bytes at H'115D94 go to the hardware's parameter page at H'FFFEE2,
 * and four of them are wanted in more than one place: H'115D97 and H'115D99
 * are each kept a second time in the H'115C8x pair and, doubled, in the
 * H'119DBx pair; H'115D9D goes to two of the live bytes. H'115D9B is masked
 * to its low nibble on the way.
 *
 * V2's H'201B32 is eleven instructions shorter and writes H'11A3AB and
 * H'11A3AD where V1 writes the H'FFFEE5/H'115C84/H'119DB3 and
 * H'FFFEE7/H'FFFEE8/H'115C86/H'119DB4 groups. Neither of those two
 * addresses exists in this build. The source blocks pair byte for byte at a
 * constant offset -- V2's H'11A4C8 to H'11A4D3 against V1's H'115D94 to
 * H'115D9F -- which is what made the rest of it readable.
 *
 * What was here before had been translated twice over: V2's
 * "H'11A3AB = H'11A4CB" came out as H'115D97 assigned to itself, both sides
 * having been mapped onto the same V1 address. H'FFFEE9's source had become
 * H'115C86 instead of H'115D9A, and nine of the stores were missing.
 *
 * Called from the end of sew_variant_load and the end of stitch_begin, and
 * from nowhere else -- V1's image holds exactly two references to it, where
 * V2 has four. Three of V2's four are inside pattern_make_current, which in
 * this build does not call it at all.
 */
void sew_params_publish(void)
{
    u8 v;

    REG8(0x00FFFEE2UL) = REG8(0x00115D94UL);
    REG8(0x00FFFEE3UL) = REG8(0x00115D95UL);

    v = REG8(0x00115D97UL);
    REG8(0x00FFFEE5UL) = v;
    REG8(0x00115C84UL) = v;
    REG8(0x00119DB3UL) = (u8)(v << 1);

    REG8(0x00FFFEE6UL) = REG8(0x00115D98UL);

    v = REG8(0x00115D99UL);
    REG8(0x00FFFEE7UL) = v;
    REG8(0x00FFFEE8UL) = v;
    REG8(0x00115C86UL) = v;
    REG8(0x00119DB4UL) = (u8)(v << 1);

    REG8(0x00FFFEE9UL) = REG8(0x00115D9AUL);
    REG8(0x00FFFEEAUL) = (u8)(REG8(0x00115D9BUL) & 0x0F);

    v = REG8(0x00115D9DUL);
    REG8(0x00FFFEEDUL) = v;
    REG8(0x00FFFEECUL) = v;

    REG8(0x00FFFEEBUL) = REG8(0x00115D9CUL);
    REG8(0x00FFFEEEUL) = REG8(0x00115D9EUL);
    REG8(0x00FFFEEFUL) = REG8(0x00115D9FUL);
}

/* H'2068DC, H'206A78. Eleven bytes put aside and put back. What is saved is
 * the live set; what is restored writes both halves of the two pairs. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'2068DC: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void sew_params_save(void)
{
    REG8(0x0011A3AEUL) = REG8(0xFFFEEAUL);
    REG8(0x0011A3AFUL) = REG8(0x00115C84UL);
    REG8(0x0011A3B0UL) = REG8(0x00119DB3UL);
    REG8(0x0011A3B1UL) = REG8(0x00115D97UL);
    REG8(0x0011A3B2UL) = REG8(0xFFFEE6UL);
    REG8(0x0011A3B3UL) = REG8(0x00FFFEE7UL);
    REG8(0x0011A3B4UL) = REG8(0x00119DB4UL);
    REG8(0x0011A3B5UL) = REG8(0x0011A3ADUL);
    REG8(0x0011A3B6UL) = REG8(0xFFFEE9UL);
    REG8(0x0011A3B7UL) = REG8(0xFFFEECUL);
    REG8(0x0011A3B8UL) = REG8(0xFFFEEDUL);
}

/* THE ADDRESS IS NOT AN ENTRY either. H'206A78 is the other half of the
 * pair above and nothing in V1 reaches it: no JSR or BSR names it, no jump
 * lands on it, and no longword in the image points at it. Nothing in the C
 * calls it, and the eleven bytes it works through -- H'11A3AD to H'11A3B8,
 * and H'11A3E2 -- are addresses V1's image never names. It is kept as
 * transcription with its twin. */
void sew_params_restore(void)
{
    u8 v;

    REG8(0xFFFEEAUL) = REG8(0x0011A3AEUL);
    REG8(0x00115C84UL) = REG8(0x0011A3AFUL);
    v = REG8(0x0011A3B0UL);
    REG8(0x00119DB3UL) = v;
    REG8(0x00119DB3UL) = v;
    REG8(0x00115D97UL) = REG8(0x0011A3B1UL);
    REG8(0xFFFEE6UL) = REG8(0x0011A3B2UL);
    REG8(0x00FFFEE7UL) = REG8(0x0011A3B3UL);
    v = REG8(0x0011A3B4UL);
    REG8(0x0011A3E2UL) = v;
    REG8(0x00119DB4UL) = v;
    REG8(0x0011A3ADUL) = REG8(0x0011A3B5UL);
    REG8(0xFFFEE9UL) = REG8(0x0011A3B6UL);
    REG8(0xFFFEECUL) = REG8(0x0011A3B7UL);
    REG8(0xFFFEEDUL) = REG8(0x0011A3B8UL);
}

/* H'201BCE. The live parameters copied the other way, into the pattern's
 * copy, with three of them unpacked out of the bytes they share. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'201BCE: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void sew_params_capture(void)
{
    u8 v;

    v = REG8(0xFFFEF5UL);
    REG8(0x00FFFEF5UL) = v;
    REG8(0x0011A4ECUL) = (u8)(v & 0x03);

    v = REG8(0xFFFEF6UL);
    REG8(0x00FFFEF6UL) = v;
    REG8(0x00119DB2UL) = (u8)((v >> 6) & 0x03);
    REG8(0x00FFFEEAUL) = (u8)(REG8(0xFFFEF6UL) & 0x0F);

    REG8(0x00FFFEEDUL) = REG8(0xFFFEF7UL);
    REG8(0x00FFFEF8UL) = REG8(0xFFFEF8UL);
    REG8(0x00FFFEEAUL) = REG8(0xFFFEEAUL);
    REG8(0x00115C84UL) = REG8(0x00115C84UL);
    REG8(0x00115DA1UL) = REG8(0x00FFFEE7UL);
    REG8(0x00FFFEECUL) = REG8(0xFFFEECUL);
    REG8(0x0011A4E8UL) = REG8(0xFFFEFBUL);
    REG8(0x00FFFEFCUL) = REG8(0xFFFEFCUL);

    REG8(0x00110CFAUL) = (u8)((REG8(0xFFFEF9UL) & 0xF0) >> 4);
    REG8(0x00110CF8UL) = (u8)(REG8(0xFFFEF9UL) & 0x0F);
}

/* H'201016. Eighteen bytes of the pattern's copy loaded from a row of a
 * table of pointers at H'115CC4, chosen by H'115D84. */
void sew_variant_load(void)
{
    u8 i;
    u32 row;

    for (i = 0; i < 0x12; i++) {
        row = REG32(0x00115CC4UL + (u32)(short)(u16)(REG8(0x00115D84UL) << 2));
        REG8(0x00115D8EUL + i) = REG8(row + i);
    }
    /* H'20105C. V1 ends by publishing. The two stores that were here --
     * H'FFFEE6 from H'115D98, and H'11A4F0, which this build has not got --
     * were one line of sew_params_publish inlined and one of V2's.
     *
     * H'201074 takes the current pattern's record off the table pointer and
     * loads the defaults when bit 7 of its byte H'16 is set. */
    if (REG8(stitch_record(REG16(0x00115CB2UL)) + 0x16) & 0x80) {
        pattern_defaults_load();
    }

    sew_params_publish();
}

/* H'205B30. The widths capped for the mode the machine is in.
 *
 * The entry is H'205B30, two pushes before the H'205B34 the cases named --
 * calling there left two words on the stack and the original never
 * returned, which is why all three cases read as unrunnable.
 *
 * Three things happen in order. The low nibble of H'FFFEF6 is the mode; a
 * mode of its own raises bit 0 of H'110D0D -- "take the width from the
 * pattern" -- and pins H'FFFEEA at H'05. Then bit 4 of H'FFFEF8, the
 * alternate-mode bit, is arbitrated: the H'AA data set never has it, and
 * otherwise it follows H'FFFEF8 bits 2 and 3 or, failing those, bit 6 of
 * H'110D0C. Last, one of three eight-entry tables gives the cap on the
 * first width -- alternate mode, else the H'AA set, else the H'B4 set --
 * and anything outside mode 1..8 takes the cap from H'FFFEE6 instead and
 * republishes the pattern's own width while clearing the bit that asked.
 * Both widths are then held down to their caps.
 *
 * The port had the arbitration and nothing else: not the mode nibble, not
 * the three tables, and not the two clamps. That is the whole of the rest
 * of this routine, and it runs from every service tick.
 */
static u8 mode_cap_default(void)
{
    const u8 cap = REG8(0xFFFEE6UL);

    if (REG8(0x00110D0DUL) & 0x01) {
        const u8 w = REG8(0x00115D97UL);

        REG8(0x00115C84UL) = w;
        REG8(0x00119DB3UL) = (u8)(w << 1);
        REG8(0x00110D0DUL) &= (u8)~0x01;
    }
    return cap;
}

void sew_mode_arbitrate(void)
{
    static const u8 cap_alt[8] = { 0x4D, 0x4B, 0x3F, 0x33, 0x26, 0x1A, 0x0E, 0x00 };
    static const u8 cap_aa[8]  = { 0x3A, 0x3C, 0x28, 0x14, 0x00, 0x00, 0x00, 0x00 };
    static const u8 cap_b4[8]  = { 0x23, 0x24, 0x18, 0x0C, 0x00, 0x00, 0x00, 0x00 };

    const u8 mode = (u8)(REG8(0xFFFEF6UL) & 0x0F);
    const u8 idx = (u8)(mode - 1);
    u8 cap;
    u8 v;

    if (mode != 0) {
        REG8(0x00110D0DUL) |= 0x01;
        REG8(0xFFFEEAUL) = 0x05;
    }

    if (STITCH_SET == 0xAA) {
        REG8(0xFFFEF8UL) &= (u8)~0x10;
    } else {
        v = REG8(0xFFFEF8UL);
        if ((v & 0x04) || (v & 0x08)) {
            REG8(0xFFFEF8UL) = (u8)(v | 0x10);
            if (REG8(0x00115D95UL) & 0x02) REG8(0x00110D0CUL) |= 0x40;
            else                         REG8(0x00110D0CUL) &= (u8)~0x40;
        } else if (REG8(0x00110D0CUL) & 0x40) {
            REG8(0xFFFEF8UL) |=        0x10;
        } else {
            REG8(0xFFFEF8UL) &= (u8)~0x10;
        }
    }

    if (REG8(0xFFFEF8UL) & 0x10) {
        cap = (idx <= 0x07) ? cap_alt[idx] : mode_cap_default();
    } else if (STITCH_SET == 0xAA) {
        cap = (idx <= 0x07) ? cap_aa[idx] : mode_cap_default();
    } else {
        cap = (idx <= 0x07) ? cap_b4[idx] : mode_cap_default();
    }

    if (REG8(0x00115C84UL) > cap) {
        REG8(0x00115C84UL) = cap;
        REG8(0x00119DB3UL) = (u8)(cap << 1);
    }

    v = REG8(0xFFFEE9UL);
    if (REG8(0x00115C86UL) > v) {
        REG8(0x00115C86UL) = v;
        REG8(0x00119DB4UL) = (u8)(v << 1);
    }
}

/* H'203E34, H'203E6C, H'203EC2, H'203FF8. Four small watchers: each notices
 * that something has moved and raises a bit in H'115C82, or drives a pin. */
/* H'203E34. The TOP nibble of H'FFFEF9 watched, kept at H'110CFA, and the
 * panel told when it moves. V2's H'205E78 compares two bytes whole and the
 * port copied the remembered byte over the live one -- the wrong way round
 * -- so H'FFFEF9 was being overwritten and H'110CFA never written at all. */
void sew_watch_7DE(void)
{
    const u8 v = (u8)((REG8(0x00FFFEF9UL) & 0xF0) >> 4);

    if (v != REG8(0x00110CFAUL)) {
        REG8(0x00115C82UL) |= 0x02;
        REG8(0x00110CFAUL) = v;
    }
}

void sew_watch_7E1(void)
{
    u8 v = REG8(0x00119DB2UL);

    if (v == 0x02 || v == 0x03) {
        if (!(REG8(0x00110D08UL) & 0x20)) {
            REG8(0x00115C82UL) |= 0x02;
            REG8(0x00110D08UL) |= 0x20;
        }
    } else {
        if (REG8(0x00110D08UL) & 0x20) {
            REG8(0x00115C82UL) |= 0x02;
            REG8(0x00110D08UL) &= (u8)~0x20;
        }
    }
}

void sew_needle_stop_pin(void)
{
    if (REG8(0x00FFFEF6UL) & 0x20) {
        REG8(0xFFFEC7UL) |=        0x02;
        REG8(0xFFFEC7UL) &= (u8)~0x04;
    } else {
        REG8(0xFFFEC7UL) &= (u8)~0x02;
        REG8(0xFFFEC7UL) |=        0x04;
    }
}

void sew_watch_67D(void)
{
    u8 on = (REG8(0x00115C81UL) & 0x20) != 0;

    if (REG8(0x00110D0BUL) & 0x01) on = !on;

    if (on) REG8(0x00115C82UL) |=        0x20;
    else    REG8(0x00115C82UL) &= (u8)~0x20;
}

/* H'203C38. H'29 less the pattern's own byte.
 *
 * NINE instructions. V2's H'205A76 is twenty-one: it reads the setting at
 * H'57FF8F, forces it to H'08 when it is over H'10, adds it to the byte
 * along with H'F8, and clamps the sum into H'00..H'28 before the subtract.
 * V1 has none of that -- no flash read, no offset, no clamp -- and the port
 * carried all of it, which left H'115CA4 one out at every service tick and
 * was the last difference in service_tick and stitch_state_init. */
void sew_limit_6BB(void)
{
    REG8(0x00115CA4UL) = (u8)(0x29 - REG8(0x00FFFEECUL));
}

/* H'203438. Interpolates between two ends by a percentage, and offsets the
 * result by H'115CB0. The multiply is 16-bit and its product is sign
 * extended before the divide, the same as elsewhere in this ROM. */
u8 sew_interpolate(u8 percent, u8 from, u8 to)
{
    u16 span = (u16)((u16)from - (u16)to);
    u16 p    = (u16)(span * (u16)percent);
    short q  = (short)((short)p / (short)0x0064);

    return (u8)((u8)((u8)q + REG8(0x00115CB0UL)) + to);
}

/* H'203476. The offset the interpolation above works from.
 *
 * The address was H'2051EA, which is V2's and is not a call target in V1 at
 * all. With the right one comes the clamp at H'2034C4: the width out of
 * H'FFFEEA is taken as it stands only while it is H'0A or less, and
 * ANYTHING ABOVE H'0A is read as FIVE, not as itself. The port had no clamp,
 * so every width over ten put H'115CB0 somewhere it never goes. */
void sew_offset_set(void)
{
    u8 a = REG8(0x00FFFEEAUL);
    u8 top = 0x64;
    u8 b = REG8(0x00115C84UL);
    u8 extra = 0;
    u16 t;

    if (STITCH_SET == 0xB4 && !(REG8(0xFFFEF8UL) & 0x10)) {
        if (b > 0x38) b = 0x38;
        top = 0x38;
        extra = (u8)((short)((short)(0x0064 - (u16)top) / (short)2));
    }

    if (a > 0x0A) a = 0x05;

    t = (u16)((u16)((u16)top - (u16)b) * (u16)a);
    REG8(0x00115CB0UL) = (u8)((u8)((short)((short)t / (short)10)) + extra);
}

/* H'203818. How far past one of four limits the counter at H'FFFEF2 has
 * gone, or zero if it is still inside.
 *
 * Eight bits, all of it. V2's H'2055AC is the same routine in sixteen: it
 * reads the word at H'FFFF00 against word limits at H'11A4BA, H'11A4BC,
 * H'11A4BE and H'11A4C0, and returns a word. V1 reads the byte at H'FFFEF2
 * against bytes at H'115D8A to H'115D8D and returns a byte -- the result
 * accumulates in R6H and leaves in R6L.
 *
 * The limits are the same family stitch_fetch_next writes; see the note
 * there. The byte-for-word pairing is eight independent sightings across
 * the two routines, and this one has the four limits in the same order,
 * which is what makes the individual pairs certain rather than just the
 * block.
 */
u8 sew_limit_overshoot(void)
{
    const u8 now = REG8(0x00FFFEF2UL);
    const u8 which = REG8(0x00115D89UL);
    u8 edge;

    if (which == 0x00) {
        edge = REG8(0x00115D8AUL);
        if (now >= edge) return (u8)(now - edge);
    } else if (which == 0x01) {
        edge = REG8(0x00115D8BUL);
        if (now <= edge) return (u8)(edge - now);
    } else if (which == 0x02) {
        edge = REG8(0x00115D8CUL);
        if (now >= edge) return (u8)(now - edge);
    } else if (which == 0x03) {
        edge = REG8(0x00115D8DUL);
        if (now <= edge) return (u8)(edge - now);
    }
    return 0;
}

/* H'200E96. The width scaled for the display, capped at H'64, and the
 * length's own scaled value pushed into H'FFFEE5 on the way past.
 *
 * It RETURNS the scaled width -- H'200F14 puts it in R6L -- and never writes
 * H'FFFEE4; the caller does that. The C had it as void, writing H'FFFEE4 and
 * H'FFFEE5 itself and OR-ing bit 7 of H'FFFEE5 back in, none of which is
 * here. The H'FFFEE5 store is conditional on the value having moved, and it
 * is written plain: H'200F04 compares the low seven bits and H'200F08 stores
 * the whole byte.
 *
 * The else arm takes H'115D97 as it stands rather than scaling it, and does
 * not touch H'115C84.
 */
u8 sew_display_scale(u8 v)
{
    const u8 cap = 0x64;
    u8 b;

    if (!(REG8(0xFFFEF8UL) & 0x10) && STITCH_SET == 0xB4) {
        v = (u8)((short)((short)(u16)((u16)(0x12 * (u16)v) + 5) / (short)10));
        b = (u8)((short)((short)(u16)((u16)(0x12 * (u16)REG8(0x00115D97UL))
                                      + 5) / (short)10));
        if (b > cap) b = cap;
    } else {
        b = REG8(0x00115D97UL);
    }

    if ((u8)(REG8(0xFFFEE5UL) & 0x7F) != b) REG8(0xFFFEE5UL) = b;

    if (v > cap) v = cap;
    return v;
}

/* H'201C88. The hour and stitch counters. H'110D0E counts up while the
 * motor is turning and rolls a service counter every H'EA60; the two
 * longwords at H'110D16 and H'110D12 are lifetime totals, one of them only
 * while the pedal is down. */
void sew_counters_tick(void)
{
    u8 v;

    if ((REG8(0x00110D04UL) & 0x80) && REG8(0xFFFEC8UL) != 0) {
        if (REG16(0x00110D0EUL) >= 0xEA60) {
            REG16(0x00110D0EUL) = (u16)(REG16(0x00110D0EUL) + 0x15A0);
            v = (u8)(REG8(0x00119DAFUL) + 1);
            REG8(0x00119DAFUL) = v;
            if (v >= 0x02) {
                REG8(0x00119DAFUL) = 0;
                REG8(0x00110D06UL) |= 0x10;
            }
            REG32(0x00110D16UL) = REG32(0x00110D16UL) + 1;
            if (REG8(0xFFFEC4UL) & 0x01) {
                REG32(0x00110D12UL) = REG32(0x00110D12UL) + 1;
            }
        }
        REG16(0x00110D10UL) = REG16(0x00110D0EUL);
    } else if (!(REG8(0x00110D04UL) & 0x80)) {
        REG16(0x00110D0EUL) = REG16(0x00110D10UL);
    }

    if (!(REG8(0x00115C82UL) & 0x80)) {
        REG8(0x00110D06UL) |= 0x08;
    } else if (REG8(0x00110D06UL) & 0x08) {
        REG8(0x00110D06UL) &= (u8)~0x08;
        REG32(0x00110D1AUL) = REG32(0x00110D1AUL) + 1;
    }
}

/* H'20076E, H'200764. A byte copy. The count is in ER4, source in ER5 and
 * destination in ER6, which is not the convention anything else here uses --
 * these two are hand-written and their callers set the registers directly.
 * H'200764 is the same thing with the top half of the count cleared, so it
 * takes a 16-bit length. */
void mem_copy_long(u8 *dst, const u8 *src, u32 n)
{
    if (n == 0) return;
    do {
        *dst++ = *src++;
        n--;
    } while (n != 0);
}

void mem_copy(u8 *dst, const u8 *src, u16 n)
{
    mem_copy_long(dst, src, (u32)n);
}

/* H'20453C, H'2045FE. The selected pattern's data streamed into the buffer
 * at H'0E0000, a chunk at a time. H'119DB1 is how many chunks the whole is
 * cut into and H'119DB0 is which one is next; the chunk size follows from
 * H'1800 divided by the count. */
void stitch_chunk_load(void)
{
    u8  chunks = REG8(0x00119DB1UL);
    u16 size   = (u16)((short)((short)0x1800 / (short)(u16)chunks));
    u8  index  = REG8(0x00119DB0UL);
    u32 offset = (u32)(short)(u16)(size * (u16)index);
    u32 src;

    REG8(0x00119DB0UL) = (u8)(index + 1);

    if (STITCH_SET == 0xAA) src = REG32(stitch_record(REG16(0x00115CB2UL)));
    else                    src = REG32(stitch_record(REG16(0x00115CB2UL)) + 4);

    mem_copy((u8 *)(0x0E0000UL + offset), (const u8 *)(src + offset), size);
}

void stitch_chunk_first(void)
{
    REG8(0x00119DB0UL) = 0x00;
    REG8(0x00119DB1UL) = 0x10;
    stitch_chunk_load();
}

/* H'20666E. The smaller of two bytes out of the loaded pattern. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'20666E: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

u8 stitch_length_limit(void)
{
    u8 a = REG8(0x0E0013UL);
    u8 b = bus_byte_11();

    if (a >= b) a = b;
    return a;
}

/* H'200D3C, H'2040EC, H'204134. */
void sew_clear_67D_5(void)
{
    REG8(0x00115C82UL) &= (u8)~0x20;
    REG8(0x00115C81UL) &= (u8)~0x20;
}

void sew_set_67D_5(void)
{
    if (!(REG8(0x00FFFEF5UL) & 0x08)) {
        REG8(0x00115C82UL) |= 0x20;
        REG8(0x00115C81UL) |= 0x20;
    } else {
        sew_clear_67D_5();
    }
}

/* H'203F8A. The variant the pattern is shown in, when the machine is in the
 * mode where that is chosen by hand. */
void sew_variant_select(void)
{
    u8 v;

    if (REG8(0xFFFEFDUL) == 0x02) {
        v = (u8)(REG8(0xFFFEFAUL) & 0x07);
        if (v == 0) REG8(0x00115D84UL) = 0;
        else        REG8(0x00115D84UL) = (u8)(v + 0xFF);
        return;
    }

    if (REG8(0x00110D0BUL) & 0x01) {
        if (!(REG8(0x00115C80UL) & 0x80)) {
            REG8(0x00110D09UL) |= 0x20;
            REG8(0x00115C80UL) |= 0x80;
        }
    } else {
        REG8(0x00115C80UL) &= (u8)~0x80;
    }
}

/* H'20404E, H'204070. */
void sew_variant_service(void)
{
    if (!(REG8(0x00110D04UL) & 0x08)) {
        if (REG8(0x00115D95UL) & 0x08) sew_variant_select();
        else                         sew_watch_67D();
    }
}

void sew_mode_bit_service(void)
{
    if (REG8(0x00FFFEF8UL) & 0x80) REG8(0x00110D0BUL) |=        0x01;
    else                         REG8(0x00110D0BUL) &= (u8)~0x01;
    sew_variant_service();
}

/* H'207E00. Both knob parameters clamped down to what the pattern allows. */
/* THE ADDRESS IS NOT AN ENTRY. Nothing in V1 reaches H'207E00: no JSR or
 * BSR names it, no jump lands on it, and no longword in the image points
 * at it. A case entering the original there does not return, so there is
 * nothing to compare the body against. It is kept as transcription, the
 * same way module_fetch_step is; where V1 keeps this routine, if it keeps
 * one at all, is open. */

void sew_params_clamp(u8 max_a, u8 max_b)
{
    u8 a = REG8(0x00115C84UL);

    if (a > max_a) {
        REG8(0x00115C84UL) = max_a;
        sew_param_a_set(max_a);
    }
    if (REG8(0x00FFFEE7UL) > max_b) {
        REG8(0x00FFFEE7UL) = max_b;
        sew_param_b_set(max_b);
    }
}

/* H'200CF6. Bit 6 of H'110D04 up, and nothing else.
 *
 * FIVE instructions. V2's H'2017E2 is twenty-four: after the bit it asks
 * H'110D08 bits 1 and 3, or H'110D07 bit 5, and writes H'00 or H'01 into
 * H'110CF8 by one of four paths. V1 writes H'110CF8 nowhere, and nothing in
 * V1 reads it either -- it was V2's own latch byte.
 *
 * V2's sew_edge_on_a (H'2017BA, empty) and sew_edge_off_a (H'2017BC) went
 * with it: both were reached only from V2's sew_latch_7D4_7, which V1 has
 * not got, so neither is in this build. sew_edge_off_a's three stores are
 * what sew_stop_flags_clear does in V2 and does not do here. */
void sew_edge_off_b(void)
{
    REG8(0x00110D04UL) |= 0x40;
}

/* H'200D1E. The low nibble of H'FFFEF9 kept at H'110CFB, and the one of
 * sew_stop_flags_clear / sew_edge_off_b that goes with it run every time.
 *
 * ELEVEN instructions, where V2 has two routines of seventeen and sixteen.
 * V2's pair latch on H'FFFEF5 bit 7 and on H'110CF8, remember the last
 * state in H'114D88 and H'114D89, and call only on a change -- one pair
 * going to sew_edge_on_a/sew_edge_off_a and the other to
 * sew_stop_flags_clear/sew_edge_off_b. V1 keeps neither latch byte: it
 * stores the nibble and calls unconditionally, and H'2041CC is its only
 * caller, so V2's H'20189E has no slot here at all. H'114D88 and H'114D89
 * are the two addresses analysis/unplaced_ram.md held back as colliding on
 * H'110CFB; they collided because V1 has one byte where V2 has two. */
void sew_latch_7D4_7(void)
{
    const u8 v = (u8)(REG8(0x00FFFEF9UL) & 0x0F);

    REG8(0x00110CFBUL) = v;

    if (v == 0) sew_stop_flags_clear();
    else        sew_edge_off_b();
}

/* H'200D92, H'203EF4. */
void sew_busy_release(void)
{
    u8 v;

    REG8(0x00110D04UL) &= (u8)~0x10;
    v = REG8(0x00110D07UL);
    if ((v & 0x08) || (v & 0x10)) REG8(0x00115C82UL) |= 0x02;
    sew_clear_busy_3();
    sew_clear_busy_4();
}

/* Bit 4 of H'FFFEF6 is the pattern asking to be sewn a fixed number of
 * times rather than continuously. Without it, whatever was counting is let
 * go; with it, the count is armed once. */
void sew_repeat_service(void)
{
    u8 v;

    if (!(REG8(0x00FFFEF6UL) & 0x10) || (REG8(0x00110D06UL) & 0x01)) {
        sew_busy_release();
        return;
    }
    if (REG8(0x00110D08UL) & 0x01) return;
    if (REG8(0x00110D04UL) & 0x10) return;

    REG8(0x00110D04UL) |= 0x10;

    v = REG8(0x00110D07UL);
    if (!(v & 0x20)) {
        /* The original tests the same bit twice here, so the three checks
         * that follow the second test can never run: with the bit clear it
         * leaves at once, and with it set it never reaches them. Written
         * the same way, and the unreachable half is left out rather than
         * guessed at. */
        return;
    }

    REG8(0x00110D07UL) |= 0x08;
    REG8(0x00115C82UL) |= 0x02;
}
