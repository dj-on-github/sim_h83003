/* H'209EEE, the design fit-up, rebuilt in C.
 *
 * Run straight after a design is loaded off the card, and again whenever the
 * item's settings change. It reads the design once from end to end, works out
 * how big it is and where its middle sits, records both, and then EDITS THE
 * DESIGN IN PLACE so that stitching it starts from the middle rather than
 * from wherever the first stitch happens to be.
 *
 * WHAT IT LEAVES BEHIND
 *
 *   H'028ECE[design], H'028F06[design]   half the width and half the height,
 *                                        which design_transform scales
 *   H'020582, H'020584                   the same two, unindexed
 *   H'02409C[design]                     how many colours it counted
 *   H'0205AA[colour]                     the byte offset each colour ends at
 *   H'028F40                             the design's length in bytes
 *   H'FFFDC4, H'FFFDC6                   the centre, less H'FFFDC0/C2
 *   H'FFFED4 bit 15                      the design is too far off centre
 *   H'FFFEDD bits 1 and 2, H'FFFED9      it is longer than one of the two
 *     bit 5, H'FFFED4 bit 5              limits at H'020764/68/6C
 *
 * THE ARGUMENT picks between two ways of running: 0 or 2 turn on what the
 * code carries as a flag in its own frame, which does three things -- it
 * writes the two size words for the design, it clears H'FFFDB0, and it
 * mirrors every move command it inserts into the four tables at H'FFFD70,
 * H'FFFD80, H'FFFD90 and H'FFFDA0. Anything else and only the unindexed
 * H'020582/84 pair and the design edit happen. design_transform asks with 1.
 *
 * THE SCAN is the same walk stitch_step and the preview rasterisers do --
 * signed byte pairs doubled, H'80 introducing a command -- and the same
 * fifteen-entry jump table. It tracks the running position's smallest and
 * largest X and Y, which is the bounding box, and counts colour changes.
 *
 * THE EDIT is the interesting half. A design whose middle is not at the
 * origin needs moving there first, and a single stitch byte only reaches
 * +127 or -127, so the offset is turned into a whole number of full steps
 * and a remainder: `-(half / 254)` full ones and `-(half %% 254) / 2` left
 * over. The design is then shifted up in memory by four bytes per step and
 * the gap filled with H'80 H'04 move commands, H'7F or H'81 at a time.
 *
 * THE END OFFSET the shift counts down from is only ever set by the H'81
 * handler, so a design that runs to the length limit without a terminator
 * reaches the shift with whatever the CALLER left in ER1 -- the original
 * saves ER1 at entry, writes it nowhere but that handler, and reads it in
 * both shifts. It is an input, and the C takes it as one: `end_in` is ER1
 * at entry. Nine of the ten callers sit in, or are reached only from, the
 * main loop, which never writes ER1 and whose callees all save what they
 * use; there ER1 is what the boot left when it entered main, H'002303BE
 * (PREPARE_END_MAIN in app.h). The tenth, design_copy_prepare (H'21C80A),
 * has its copy count in E1 and the item's size-Y word in R1 at the call.
 * A run to the limit with the main loop's value would copy 2.3 Mbytes of
 * memory up over the code -- the firmware cannot reach it, since every
 * design design_load produces ends in H'80 H'81 -- but the copy site's is
 * reachable by a colour code straight before the terminator, and cased.
 */

#include "app_native.h"

#define DESIGN      0x00028F48UL
#define LENGTH      0x00028F40UL   /* the design's length in bytes */
#define ITEM        0x00020422UL
#define REC18       0x000201DCUL
#define SIZE_X      0x00028ECEUL
#define SIZE_Y      0x00028F06UL
#define COLOUR_END  0x000205AAUL   /* one longword per colour */
#define COLOUR_N    0x0002409CUL   /* one byte per design */
#define LIMIT_A     0x00020764UL
#define LIMIT_B     0x00020768UL
#define LIMIT_C     0x0002076CUL

/* The four tables the flag mirrors inserted moves into, indexed by H'FFFDB0. */
#define MOVE_A      0xFFFD70UL
#define MOVE_B      0xFFFD80UL
#define MOVE_X      0xFFFD90UL
#define MOVE_Y      0xFFFDA0UL
#define MOVE_N      0xFFFDB0UL

/* The escape codes, in the order the jump table at H'20A048 lists them. */
#define CODES_COLOUR  case 0x01: case 0x03: case 0x05: case 0x07: \
                      case 0x09: case 0x0D: case 0x0F
#define CODES_JUMP    case 0x02: case 0x04: case 0x06: \
                      case 0x0A: case 0x0C: case 0x0E

/* The running position and its bounding box, which four separate copies of
 * the same block in the original update. */
struct box {
    s16 x, y;
    s16 min_x, max_x, min_y, max_y;
};

static void step(struct box *b, u8 a, u8 c)
{
    b->x = (s16)(b->x + (s16)((s16)(s8)a * 2));
    b->y = (s16)(b->y + (s16)((s16)(s8)c * 2));

    if (b->x < b->min_x) b->min_x = b->x;        /* H'209FDE, BGE skips */
    if (b->x > b->max_x) b->max_x = b->x;
    if (b->y > b->max_y) b->max_y = b->y;
    if (b->y < b->min_y) b->min_y = b->y;
}

/* H'20A3C2 and its three copies. An offset too big for one stitch byte
 * becomes a count of full H'7F steps and a half-sized remainder. */
static void centre_steps(s16 sum, u8 *full, u8 *rest)
{
    const s16 half = (s16)((s32)sum / 2);
    const s16 q    = (s16)((s32)half / 254);
    const s16 r    = (s16)((s32)half % 254);

    *full = (u8)(0 - (u8)(u16)q);                /* NEG.B on the low byte */
    *rest = (u8)((s16)((s32)(s16)(0 - r) / 2));
}

/* H'20A6FA and H'20A680: the flag mirrors each inserted move into four
 * parallel tables and steps the index. */
static void mirror(u8 a, u8 b, u8 x, u8 y, int both)
{
    if (both) {
        REG8(MOVE_A + REG8(MOVE_N)) = a;
        REG8(MOVE_B + REG8(MOVE_N)) = b;
    }
    REG8(MOVE_X + REG8(MOVE_N)) = x;
    REG8(MOVE_Y + REG8(MOVE_N)) = y;
}

void design_prepare(u8 how, u32 end_in)
{
    const u32 rec = REC18 + item_base();
    struct box b;
    u32 limit, at, end = end_in;
    u16 design2;
    u8  mode, shift, colour = 1;
    u8  x_full = 0, x_rest = 0, y_full = 0, y_rest = 0;

    REG8(0xFFFED7UL) = (u8)(REG8(0xFFFED7UL) & (u8)~0x20);
    if (REG8(rec) == 0)                          /* H'209F2E */
        return;

    limit = REG32(LIMIT_C);
    b.x = b.y = 0;
    b.min_x = b.max_x = b.min_y = b.max_y = 0;
    REG8(0xFFFEDDUL) = (u8)(REG8(0xFFFEDDUL) & (u8)~0x02);
    REG8(0xFFFEDDUL) = (u8)(REG8(0xFFFEDDUL) & (u8)~0x04);
    mode = (u8)((how == 0x00 || how == 0x02) ? 1 : 0);

    /* ---- the scan, H'209F9A ------------------------------------------- */
    at = 0;
    while (at < limit) {
        const u8 a = REG8(DESIGN + at);
        const u8 c = REG8(DESIGN + at + 1);

        at += 2;
        if (a != 0x80) {
            step(&b, a, c);
            continue;
        }
        switch (c) {
        case 0x81:                              /* H'20A088, the end */
            if (colour != 0 && colour <= 0x3C)
                REG32(COLOUR_END + (u32)(u16)(colour * 4)) = at;
            end = at;
            REG32(LENGTH) = at;
            at = limit;                         /* stop the walk */
            break;

        CODES_COLOUR:                           /* H'20A0B8 */
            step(&b, REG8(DESIGN + at), REG8(DESIGN + at + 1));
            at += 2;
            if (colour != 0 && colour <= 0x3C)
                REG32(COLOUR_END + (u32)(u16)(colour * 4)) = at;
            colour++;
            break;

        CODES_JUMP:                             /* H'20A144 */
            step(&b, REG8(DESIGN + at), REG8(DESIGN + at + 1));
            at += 2;
            break;

        case 0x80:                              /* H'20A1AA */
            at += 2;
            break;

        default:                                /* H'20A1AE */
            break;
        }
    }

    /* ---- what the scan found, H'20A1B4 -------------------------------- */
    design2 = (u16)((u16)REG8(rec) << 1);
    if (mode != 0) {
        REG16(SIZE_X + design2) = (u16)((s16)((s32)(s16)(b.max_x - b.min_x) / 2));
        REG16(SIZE_Y + design2) = (u16)((s16)((s32)(s16)(b.max_y - b.min_y) / 2));
        if (REG16(SIZE_X + design2) >= 0x060E)  /* H'20A24A, unsigned */
            REG16(SIZE_X + design2) = (u16)(REG16(SIZE_X + design2) + 0xFFF6);
        if (REG16(SIZE_Y + design2) >= 0x07D0)
            REG16(SIZE_Y + design2) = (u16)(REG16(SIZE_Y + design2) + 0xFFF6);
    }
    REG16(0x00020582UL) = (u16)((s16)((s32)(s16)(b.max_x - b.min_x) / 2));
    REG16(0x00020584UL) = (u16)((s16)((s32)(s16)(b.max_y - b.min_y) / 2));
    REG8(COLOUR_N + REG8(rec)) = colour;

    /* H'20A32C. The item's rotation byte at its default, or a request of 2,
     * and the centre is simply forgotten. */
    if (REG8(0x00020022UL + ((u32)REG8(ITEM) << 4)) == 0x24 || how == 0x02) {
        REG16(0xFFFDC0UL) = 0;
        REG16(0xFFFDC2UL) = 0;
        REG16(0xFFFDC4UL) = 0;
        REG16(0xFFFDC6UL) = 0;
    } else {
        REG16(0xFFFDC4UL) = (u16)((s16)((s32)(s16)(b.max_x + b.min_x) / 2)
                                  - (s16)REG16(0xFFFDC0UL));
        REG16(0xFFFDC6UL) = (u16)((s16)((s32)(s16)(b.max_y + b.min_y) / 2)
                                  - (s16)REG16(0xFFFDC2UL));
    }

    /* ---- how far it has to be moved, H'20A3B2 ------------------------- */
    {
        const s16 sum_x = (s16)(b.max_x + b.min_x);
        const s16 sum_y = (s16)(b.max_y + b.min_y);

        if (sum_x > 2 || sum_x < -2)
            centre_steps(sum_x, &x_full, &x_rest);
        if (sum_y > 2 || sum_y < -2)
            centre_steps(sum_y, &y_full, &y_rest);

        /* H'20A4FA. Past H'14 either way on either axis and the design is
         * flagged as unplaceable rather than moved. */
        if (sum_x > 0x0014 || sum_x < -0x0014
            || sum_y > 0x0014 || sum_y < -0x0014)
            REG16(0xFFFED4UL) |= 0x8000;
        else
            REG16(0xFFFED4UL) = (u16)(REG16(0xFFFED4UL) & (u16)~0x8000);
    }

    /* H'20A580. The count of move commands to insert: one if there is a
     * remainder on either axis, plus the larger of the two full-step counts,
     * and four bytes each. */
    shift = (u8)((x_rest != 0 || y_rest != 0) ? 1 : 0);
    if ((s16)abs_word((u16)(s16)(s8)x_full) > (s16)abs_word((u16)(s16)(s8)y_full))
        shift = (u8)(shift + (u8)abs_word((u16)(s16)(s8)x_full));
    else
        shift = (u8)(shift + (u8)abs_word((u16)(s16)(s8)y_full));
    shift = (u8)(shift << 2);

    if (mode != 0)                              /* H'20A5EC */
        REG8(MOVE_N) = 0;

    /* ---- the edit, H'20A5FA ------------------------------------------- */
    if (shift != 0) {
        u32 i = end;

        while (i != 0) {                        /* H'20A602, shift it up */
            i--;
            REG8(DESIGN + shift + i) = REG8(DESIGN + i);
        }

        at = 0;
        if (abs_word((u16)(s16)(s8)x_rest) != 0
            || abs_word((u16)(s16)(s8)y_rest) != 0) {   /* H'20A62A */
            REG8(DESIGN + 0) = 0x80;
            REG8(DESIGN + 1) = 0x04;
            REG8(DESIGN + 2) = x_rest;
            REG8(DESIGN + 3) = y_rest;
            at += 4;
            REG32(LENGTH) = REG32(LENGTH) + 4;
            if (mode != 0) {
                mirror(0x80, (u8)at, x_rest, y_rest, 1);
                REG8(MOVE_N)++;
            }
        }

        /* Each mirror byte is written ONCE, in the original's order -- the
         * code and the H'04 (H'20A708/H'20A718), then the x byte, then the
         * y byte, then the count -- and the index is read back from
         * H'FFFDB0 before every store. It matters: the tables are sixteen
         * bytes apart, so the seventeenth move's entry lands on the next
         * table each, its y byte on the count itself, and the count is then
         * that byte plus one. A first version zeroed x and y through
         * mirror() before storing them, and that zero reached the count
         * first. */
        while ((u32)shift > at) {                /* H'20A6DA */
            u8 xb, yb;

            REG8(DESIGN + at + 0) = 0x80;
            REG8(DESIGN + at + 1) = 0x04;
            if (mode != 0) {
                REG8(MOVE_A + REG8(MOVE_N)) = 0x80;
                REG8(MOVE_B + REG8(MOVE_N)) = 0x04;
            }

            if (x_full != 0) {                  /* H'20A720 */
                if ((s8)x_full > 0) { xb = 0x7F; x_full--; }
                else                { xb = 0x81; x_full++; }
            } else {
                xb = 0x00;
            }
            REG8(DESIGN + at + 2) = xb;
            if (mode != 0) REG8(MOVE_X + REG8(MOVE_N)) = xb;

            if (y_full != 0) {                  /* H'20A792 */
                if ((s8)y_full > 0) { yb = 0x7F; y_full--; }
                else                { yb = 0x81; y_full++; }
            } else {
                yb = 0x00;
            }
            REG8(DESIGN + at + 3) = yb;
            if (mode != 0) REG8(MOVE_Y + REG8(MOVE_N)) = yb;

            if (mode != 0)
                REG8(MOVE_N)++;
            REG32(LENGTH) = REG32(LENGTH) + 4;
            at += 4;
        }
    } else if (REG8(DESIGN) != 0x80) {          /* H'20A830 */
        u32 i = end;

        while (i != 0) {
            i--;
            REG8(DESIGN + 4 + i) = REG8(DESIGN + i);
        }
        REG8(DESIGN + 0) = 0x80;
        REG8(DESIGN + 1) = 0x04;
        REG8(DESIGN + 2) = 0x00;
        REG8(DESIGN + 3) = 0x00;
        REG32(LENGTH) = REG32(LENGTH) + 4;
    }

    /* ---- the three length limits, H'20A888 ---------------------------- */
    if (mode != 0 && (REG16(0xFFFED4UL) & 0x8000) == 0)
        REG8(MOVE_N) = 0;

    if (REG32(LENGTH) > REG32(LIMIT_A)) {
        REG8(0xFFFEDDUL) |= 0x02;
        REG8(0xFFFED9UL) |= 0x20;
    }
    if (REG32(LENGTH) > REG32(LIMIT_B)) {
        REG8(0xFFFEDDUL) |= 0x04;
        REG8(0xFFFED9UL) |= 0x20;
    }
    if (REG32(LENGTH) > REG32(LIMIT_C))
        REG16(0xFFFED4UL) |= 0x0020;
}

/* ---- H'212F68: how long the design will take to sew ---------------------
 *
 * Walks the sewing buffer at H'028F48 to its H'80 H'81 end, one stitch
 * pair (or one command with its pair) per turn, and sums a per-stitch time
 * in tenths. A ring of the last three stitches' |dx| and |dy| (six words,
 * dx in the even slots, dy in the odd) gives the largest recent component;
 * that indexes the speed curve at H'20018C (70 words, divided by 100) up
 * to H'46, and above it a line -- (largest - H'46) * 128 + the constant at
 * H'200218, over 100 -- capped at H'7D0 to the constant alone. The speed
 * is slewed against the previous turn's (at most H'14 below it, the
 * previous itself clamped to 100), scaled 18/10, offset by H'38 and
 * floored at 19/1.8 (10), and the sum of those over the design, divided
 * by 60000 and scaled by 1.086, truncated, is the answer.
 *
 * `prev` IS A REGISTER LEAK. The slew's "previous turn" lives in R0, and
 * the routine never initialises it: on the first turn it is whatever the
 * caller had there. Both callers call screen_needs_redraw (H'209C02)
 * straight before, so the first floor is what that leaves in R0 -- the
 * same H'209EEE / H'209C02 register-leak neighbourhood the README's
 * section 1 describes. The C takes it as a parameter and its callers pass
 * 0; the cases pass 0 and nonzero values to both sides alike.
 *
 * Codes: after an H'80, a second byte of 1..H'0F other than 8 makes the
 * NEXT pair a stitch; H'81 ends the walk; H'80 skips three bytes; any
 * other second byte is left where it is and read again as a stitch byte
 * on the next turn -- the original's pointer arithmetic, reproduced. */
u16 sew_time_estimate(u16 prev)
{
    u16 ring[6];
    u32 total = 0, at = 0x00028F48UL;
    const u32 floor_f = fp_divide(0x41980000UL, 0x3FE66666UL);   /* 19 / 1.8 */
    const u16 floor_i = (u16)fp_to_int(floor_f);
    u8 slot = 0, done = 0, i;

    for (i = 0; i < 6; i++)
        ring[i] = 0;
    while (done < 0x1F) {
        u16 largest = 0;
        u32 speed;

        if (slot >= 6)
            slot = 0;
        if (REG8(at) != 0x80) {
            ring[slot]     = abs_word((u16)(s16)(s8)REG8(at));     at++;
            ring[slot + 1] = abs_word((u16)(s16)(s8)REG8(at));     at++;
        } else {
            const s8 code = (s8)REG8(at + 1);

            at++;
            if (code >= 1) {
                if (code != 0x08 && code <= 0x0F) {
                    at++;
                    ring[slot]     = abs_word((u16)(s16)(s8)REG8(at)); at++;
                    ring[slot + 1] = abs_word((u16)(s16)(s8)REG8(at)); at++;
                }
            } else if ((u8)code == 0x81) {
                done = 0x1F;
            } else if ((u8)code == 0x80) {
                at += 3;
            }
        }
        for (i = 0; i < 6; i++)
            if (ring[i] > largest)
                largest = ring[i];
        if (largest <= 0x46)
            speed = (u32)(u16)(REG16(0x0020018CUL + (u32)largest * 2) / 100);
        else if (largest < 0x07D0)
            speed = int_udiv(((u32)(u16)((u16)(largest - 0x46) << 7))
                             + REG16(0x00200218UL), 100);
        else
            speed = (u32)(u16)(REG16(0x00200218UL) / 100);
        if (speed + 0x14 < (u32)prev)
            speed = (u32)(u16)(prev - 0x14);
        prev = (u16)speed;
        if (prev >= 0x64)
            prev = 0x64;
        speed = int_udiv(fp_int_mul(speed, 0x12), 10) + 0x38;
        if ((u32)floor_i > speed)
            speed = floor_i;
        total += speed;
        slot = (u8)(slot + 2);
    }
    return (u16)fp_to_int(fp_multiply(fp_divide(fp_from_uint(total),
                                                0x476A6000UL),
                                      0x3F8B020CUL));
}
