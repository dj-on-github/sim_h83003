/* The link-session command processor and the helpers it leans on.
 *
 * H'20A934 is one of main_dispatch's arms: it takes a command from the host
 * link and drives the card and design machinery in two stages -- a
 * validation pass that checks the command against the session state, then an
 * execution pass that carries it out. It is being taken apart from the
 * bottom up, its native helpers first.
 *
 * THE FINALISE TRIO
 * H'2020C4, H'202152 and H'2021E4 run one after another when a transfer
 * finishes, to put the card-work RAM back to a clean slate. They take no
 * arguments and write fixed values, so each is a straight transcription and
 * the comparison is the block of memory it leaves behind.
 */
#include "app_native.h"

/* H'2020C4 -- reset item 0's record metadata. Item H'020422 is forced to 0
 * and the per-item tables at H'0201DC.. are set to their defaults; when the
 * pending command is H'08 the item is also marked type 2. */
void record_reset(void)
{
    unsigned i;

    REG8(0x00020422UL) = 0;                     /* item 0, and every index
                                                 * below is item 0 * 0x12 */
    REG8(0x000201DCUL) = 0x01;
    REG8(0x000201DDUL) = 0x00;
    REG8(0x000201DEUL) = 0xFF;
    if (REG8(0x00FFFEECUL) == 0x08)
        REG8(0x000201DFUL) = 0x02;
    for (i = 0; i < 0x0C; i++)
        REG8(0x000201E2UL + i) = 0x00;
}

/* H'202152 -- clear the card slot's design buffers. The slot number is the
 * current item's H'0201DC byte; H'024080 is armed, the slot's entry there
 * and in H'0240B8 are set, and two run-length tables are cleared. */
void card_bufs_clear(void)
{
    unsigned i;
    u32 slot;

    REG8(0x00024080UL) = 0x01;
    slot = REG8(0x000201DCUL + item_base());
    REG8(0x00024080UL + slot) = 0x00;
    slot = REG8(0x000201DCUL + item_base());
    REG8(0x000240B8UL + slot) = 0x84;
    for (i = 0; i < 0x0A; i++)
        REG8(0x00024455UL + i) = 0x00;
    for (i = 0; i < 0x20; i++)
        REG8(0x00024460UL + i) = 0x00;
}

/* H'2021E4 -- lay down the card transfer header and clear its three
 * twenty-eight-byte tables. */
void card_header_init(void)
{
    unsigned i;

    REG8(0x00024480UL) = 0x01;
    REG8(0x00024481UL) = 0x00;
    REG8(0x00024482UL) = 0x09;
    REG8(0x00024483UL) = 0x3E;
    REG8(0x00024484UL) = 0xFF;
    REG8(0x00024485UL) = 0x00;
    for (i = 0; i < 0x1C; i++) {
        REG8(0x00024486UL + i) = 0x00;
        REG8(0x000244A2UL + i) = 0x00;
        REG8(0x000244BEUL + i) = 0x00;
    }
}
