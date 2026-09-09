/* H'202D7A, the stitch stepper, rebuilt in C.
 *
 * Request H'0203DA in the main loop's table. It walks the design data and
 * accumulates the frame position, and it is the largest of the handlers --
 * 244 instructions in the main body plus seven blocks reached through two
 * computed jumps, which is why it has a file to itself.
 *
 * THE DATA
 * Design data lives at H'028F48 and H'FFFD64 is the byte offset into it.
 * Stitches are pairs: an X byte and a Y byte, both signed, both doubled
 * before they are added to the position at H'FFFD50 (X) and H'FFFD52 (Y).
 * The sign conventions are opposite on the two axes and reverse with the
 * direction, which is what the four accumulate blocks below are:
 *
 *     forward   X -= a*2   Y += b*2
 *     backward  X += a*2   Y -= b*2
 *
 * An X byte of H'80 is not a coordinate but an escape, and the byte after it
 * is a command. The original dispatches those through a linear search over a
 * code table followed by a jump through an address table -- H'202EA1/H'202EAC
 * going forward, H'2031EA/H'2031F4 going backward, both indexed downwards --
 * and the fifteen forward codes land on only four blocks, the fourteen
 * backward ones on three. They are switches here, with the codes listed as
 * the tables give them.
 *
 * THE SHAPE
 * H'0203DA carries a count in its low six bits and a direction in its top
 * two: H'C0 and H'80 run the forward loop, H'40 and H'00 the backward one.
 * Within a direction the pair decides whether an ordinary stitch counts
 * against the count -- H'80 forward and H'00 backward count every stitch,
 * H'C0 and H'40 count only escapes -- which is how "step one stitch" and
 * "run to the next command" share the same loop.
 *
 * H'FFFEE9 is the phase, and it is stepped only here: 0 does the work and
 * becomes 1 then 2, 2 starts the move, 3 finishes and goes back to 0. An
 * entry phase of 1 cannot happen -- nothing outside this routine writes
 * H'FFFEE9, and phase 0 always runs on to 2 before returning -- which
 * matters because the original skips its register set-up on that path and
 * would run the loops on whatever the caller left in ER0, ER3 and R1H. The
 * reconstruction loads them as phase 0 does; there is nothing else it could
 * sensibly do, and the path is dead.
 *
 * Every byte read from the design is read fresh through REG8: it is external
 * memory and the pointer moves under the loop.
 */

#include "app_native.h"

#define DESIGN      0x00028F48UL   /* the design data */
#define DIR_MASK    0xC0           /* the top of H'0203DA */
#define REQ         0x000203DAUL
#define CURSOR      0xFFFD64UL     /* byte offset into the design */
#define POS_X       0xFFFD50UL
#define POS_Y       0xFFFD52UL
#define HOME_X      0xFFFD54UL
#define HOME_Y      0xFFFD56UL
#define STATUS      0xFFFED7UL

/* The doubled, sign-extended coordinate the original builds with
 * EXTS.W / SHLL.W before every add. */
static u16 delta(u8 v)
{
    return (u16)((s16)(s8)v * 2);
}

/* The escape codes, exactly as the two tables list them. The first group
 * lands on H'202F24 going forward and H'203230 going back, the second on
 * H'202FA6 and H'203274. */
#define CODES_GROUP1  case 0x01: case 0x03: case 0x05: case 0x07: \
                      case 0x09: case 0x0D: case 0x0F
#define CODES_GROUP2  case 0x02: case 0x04: case 0x06: \
                      case 0x0A: case 0x0C: case 0x0E

void stitch_step(void)
{
    u8  phase = REG8(0xFFFEE9UL);
    u8  count, i;
    u32 saved, p;

    if (phase == 0x02) {                        /* H'203304 */
        if (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01) {
            motion_reset();
            motion_start();
            REG8(0xFFFEE9UL)++;
        }
        return;
    }
    if (phase == 0x03) {                        /* H'20332C */
        if (REG8(0xFFFED2UL) <= 0x01 && REG8(0xFFFED3UL) <= 0x01) {
            REG8(0xFFFEE9UL) = 0x00;
            REG8(REQ)        = 0x00;
            REG8(0xFFFD42UL) = 0x01;
        }
        return;
    }
    if (phase != 0x00 && phase != 0x01)
        return;

    if (phase == 0x00) {                        /* H'202DA6 */
        REG8(0xFFFEE9UL) = 0x01;
        count = (u8)(REG8(REQ) & 0x3F);
        saved = REG32(CURSOR);
        p     = saved + DESIGN;
        REG8(0xFFFD42UL) = 0x00;
    } else {
        count = (u8)(REG8(REQ) & 0x3F);         /* the dead path; see above */
        saved = REG32(CURSOR);
        p     = saved + DESIGN;
    }

    /* ---- forward, H'202DCC ------------------------------------------- */
    if ((REG8(REQ) & DIR_MASK) == 0xC0 || (REG8(REQ) & DIR_MASK) == 0x80) {
        for (i = 0; i < count; ) {              /* H'202DE8 */
            u8 a, b;

            p = REG32(CURSOR) + DESIGN;
            a = REG8(p);
            REG32(CURSOR)++;
            p = REG32(CURSOR) + DESIGN;
            b = REG8(p);
            REG32(CURSOR)++;

            if (a != 0x80) {
                REG16(POS_X) -= delta(a);
                REG16(POS_Y) += delta(b);
                if ((REG8(REQ) & DIR_MASK) == 0x80)
                    i++;
            } else {
                switch (b) {
                CODES_GROUP1:                   /* H'202F24 */
                    i++;
                    REG8(STATUS) |= 0x01;
                    p = REG32(CURSOR) + DESIGN;
                    a = REG8(p);
                    REG32(CURSOR)++;
                    p = REG32(CURSOR) + DESIGN;
                    b = REG8(p);
                    REG32(CURSOR)++;
                    REG16(POS_X) -= delta(a);
                    REG16(POS_Y) += delta(b);
                    break;

                CODES_GROUP2:                   /* H'202FA6 */
                    if ((REG8(REQ) & DIR_MASK) == 0x80)
                        i++;
                    p = REG32(CURSOR) + DESIGN;
                    a = REG8(p);
                    REG32(CURSOR)++;
                    p = REG32(CURSOR) + DESIGN;
                    b = REG8(p);
                    REG32(CURSOR)++;
                    REG16(POS_X) -= delta(a);
                    REG16(POS_Y) += delta(b);
                    break;

                case 0x80:                      /* H'203028 -- skip a pair */
                    REG32(CURSOR) += 2;
                    break;

                case 0x81:                      /* H'202EEC -- end of design */
                    REG32(CURSOR) -= 2;
                    i = count;
                    REG8(STATUS) |= 0x40;
                    if ((REG8(REQ) & DIR_MASK) == 0xC0)
                        REG8(STATUS) |= 0x01;
                    break;

                default:                        /* H'20303C -- not a command */
                    break;
                }
            }

            /* H'20303E. Past the design's last byte, recorded at H'02076C:
             * stop, flag it, and put the frame back where it started. */
            if (REG32(0x02076CUL) + DESIGN < p) {
                i = count;
                REG16(0xFFFED4UL) |= 0x0020;
                REG16(POS_X)   = REG16(HOME_X);
                REG16(POS_Y)   = REG16(HOME_Y);
                REG32(CURSOR)  = saved;
                REG8(STATUS)  |= 0x40;
            }
        }
    }

    /* ---- backward, H'20308E ------------------------------------------ */
    if ((REG8(REQ) & DIR_MASK) == 0x40 || (REG8(REQ) & DIR_MASK) == 0x00) {
        /* H'2030A6. Already at the start before doing anything: unlike the
         * loop's own version of this below, it puts the frame home. */
        if (p <= DESIGN) {
            i = count;
            REG16(POS_X)  = REG16(HOME_X);
            REG16(POS_Y)  = REG16(HOME_Y);
            REG32(CURSOR) = 0;
            REG8(STATUS) |= 0x80;
            if ((REG8(REQ) & DIR_MASK) == 0x40)
                REG8(STATUS) |= 0x02;
        }

        for (i = 0; i < count; ) {               /* H'2030F4 */
            u8 a, b, c, d;

            REG32(CURSOR)--;
            p = REG32(CURSOR) + DESIGN;
            b = REG8(p);
            REG32(CURSOR)--;
            p = REG32(CURSOR) + DESIGN;
            a = REG8(p);
            /* The two bytes before the pair, to see whether the pair is
             * itself the tail of an escape. p is left on the second of
             * them, and every test below is against that. */
            p = REG32(CURSOR) + 0x00028F46UL;
            c = REG8(p);
            p = REG32(CURSOR) + 0x00028F47UL;
            d = REG8(p);

            if (c != 0x80) {                     /* H'203168 */
                if (p > DESIGN) {
                    REG16(POS_X) += delta(a);
                    REG16(POS_Y) -= delta(b);
                }
                if ((REG8(REQ) & DIR_MASK) == 0x00)
                    i++;
            } else {                             /* H'2031AE */
                REG32(CURSOR) -= 2;
                switch (d) {
                CODES_GROUP1:                    /* H'203230 */
                    i++;
                    REG8(STATUS) |= 0x02;
                    if (p > DESIGN) {
                        REG16(POS_X) += delta(a);
                        REG16(POS_Y) -= delta(b);
                    }
                    break;

                CODES_GROUP2:                    /* H'203274 */
                    if ((REG8(REQ) & DIR_MASK) == 0x00)
                        i++;
                    if (p > DESIGN) {
                        REG16(POS_X) += delta(a);
                        REG16(POS_Y) -= delta(b);
                    }
                    break;

                case 0x80:                       /* H'2032B8 */
                default:                         /* H'2032BA */
                    break;
                }
            }

            /* H'2032BC. Back at the start of the design: stop and flag it.
             * This one does NOT move the frame home. */
            if (p <= DESIGN) {
                i = count;
                REG32(CURSOR) = 0;
                if ((REG8(REQ) & DIR_MASK) == 0x40)
                    REG8(STATUS) |= 0x02;
                REG8(STATUS) |= 0x80;
            }
        }
    }

    REG8(0xFFFEE9UL)++;                          /* H'2032F4 */
}
