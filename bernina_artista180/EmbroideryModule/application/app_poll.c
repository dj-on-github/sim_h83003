/* H'2096B0 -- poll the design record for a settings change (settings_poll).
 *
 * One of main_dispatch's arms. It keeps a shadow copy of eleven of the
 * current item's record bytes at H'020426.. and, each turn, compares the
 * live record against it. The first byte that differs is copied into the
 * shadow; if item_record_valid then reports the record NOT yet valid, the
 * settings are reloaded (item_settings_load) and the routine answers 1 -- a
 * change was taken. A differing byte whose record already reads valid is
 * absorbed into the shadow and the scan goes on. No change, or a table entry
 * that marks the item unpollable, answers 0.
 *
 * The shadow addresses are not in record order -- the original lists them as
 * the fields were declared -- so the pairing is spelled out rather than
 * derived. Both callees are C already (item_settings_load H'209542,
 * item_record_valid H'20935A).
 */
#include "app_native.h"

/* one byte of the current item's sixteen-byte record at H'02001C */
static u8 rec_byte(u32 off)
{
    const u32 base = (u32)(s32)(s16)(u16)((u16)REG8(0x00020422UL) << 4);
    return REG8(0x0002001CUL + base + off);
}

/* the eleven polled fields: record offset, and the shadow byte it maps to */
static const struct { u8 off; u32 shadow; } POLL_FIELDS[] = {
    { 0x00, 0x00020426UL }, { 0x01, 0x00020427UL }, { 0x02, 0x0002042AUL },
    { 0x03, 0x0002042BUL }, { 0x04, 0x0002042CUL }, { 0x05, 0x00020428UL },
    { 0x06, 0x00020429UL }, { 0x07, 0x0002042DUL }, { 0x08, 0x0002042EUL },
    { 0x0B, 0x00020430UL }, { 0x0A, 0x00020431UL },
};

u8 settings_poll(void)
{
    unsigned i;

    /* a record flagged H'02 in the H'0201DF table is not polled */
    if (REG8(0x000201DFUL + item_base()) == 2)
        return 0;

    /* the one-shot reload request */
    if (REG8(0x00FFFEFBUL) == 1) {
        REG8(0x00FFFEFBUL) = 0;
        item_settings_load();
        return (u8)(item_record_valid() == 0);
    }

    for (i = 0; i < sizeof POLL_FIELDS / sizeof POLL_FIELDS[0]; i++) {
        const u8 v = rec_byte(POLL_FIELDS[i].off);

        if (v != REG8(POLL_FIELDS[i].shadow)) {
            REG8(POLL_FIELDS[i].shadow) = v;
            if (item_record_valid() == 0) {
                item_settings_load();
                return 1;
            }
        }
    }
    return 0;
}
