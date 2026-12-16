/* The artista 180 application: the xystitch protocol. NEW IN V5.02.
 *
 * Nothing here is a reconstruction. It lets a computer on the PC port sew a
 * design stitch by stitch: it sends blocks of commands -- start, stitch,
 * movexy, setspeed, stop, finish -- and the machine carries them out. The
 * wire format, and what the computer is to do about every answer, is in
 * xystitch_protocol.md; this file is the machine's half of it.
 *
 * THE PORT IS SHARED WITH THE BOOT ROM. The old download protocol lives in
 * the boot ROM and is polled through rom_host_service, one echoed character
 * at a time. A block is 255 bytes with no echo, which polling from the main
 * loop would lose, so this takes SCI1's receive interrupt. The two keep out
 * of each other's way by the first byte: a session can only begin with a
 * `start' block, whose first byte is a command count of one, and H'01 is
 * not a letter of the old protocol. The interrupt leaves any other first
 * byte in RDR with its flag up, turns itself off, and the boot ROM's poll
 * finds the byte exactly as it always did. From `start' to the end of the
 * session the port is this file's alone.
 *
 * MOVING THE HOOP WITH A STOCK MODULE. No embroidery module has a "go to
 * x,y" message, and the module's firmware is not changed. Two things it does
 * have are put together instead:
 *
 *   - H'02 in the request byte at H'11A614 (the module's sew_command) sends
 *     the frame to the placement in the slot record, counted from the middle
 *     of the hoop, and puts the module's stitch cursor back to the start of
 *     its design buffer. That is an absolute move, but a coarse one: the
 *     placement is in half millimetres to a V3 module and whole ones to a
 *     V1.
 *   - stitch data, sent as message 5 sub-code 7, is signed pairs of tenths
 *     of a millimetre. The module takes one pair for each H'01 in H'11A616
 *     and makes the move on the H'02 that follows, which is how it sews any
 *     design.
 *
 * So a run of stitches is: the hoop placed on the whole millimetre by the
 * first stitch, the stitches sent down as pairs, and the pairs sewn one to a
 * turn of the shaft. Every run starts with an absolute placement, so an
 * error cannot build up over a design.
 *
 * THE MOTOR is run by the machine's own pedal path, given a pedal. While a
 * session lasts pedal_scan takes its zone from here and speed_target_set its
 * target, so the settings and the embroidery speed limit still apply on top.
 *
 * STARTING AND STOPPING IT is not only a matter of software. The board lets
 * the motor run only if somebody is pressing the foot control or the reverse
 * button -- P4 bit 5 is up while either is down -- when it is started, with
 * the pulse motor_brake_pulse gives on P6 bit 2. The service book's block
 * diagram has it as "Watch-dog for safety during embroidering". Once let it
 * runs on with nothing pressed, but a stop ends that: after the run the
 * motor has to be started by a press again. Three jobs on a real machine
 * showed it, and the third that leaving the pulse out makes no difference.
 *
 * So the motor is not stopped between runs. It is rested, the way states
 * H'0F to H'11 of module_state_machine do it for a long jump: at the top of
 * the stroke the speed is put to nought and nothing else, MOTOR_MODE staying
 * at 1 with no brake and no pulse, and putting the speed back sets it
 * turning with nobody pressing anything.
 *
 * The start is the machine's own as well. Its embroidery is not started by a
 * tap: pedal_hold_service wants the button down for half a second, and starts
 * the motor with it still down. Twice on the real machine a start made 50 ms
 * after the press came to nothing. So none is made here until the line has
 * been up for HOLD_MS, with the hoop in place, so that the motor turns at
 * once and while somebody is still pressing.
 *
 * It is stopped for good wherever a person is expected at the needle or the
 * computer has gone quiet, and after that only a press starts it: at a
 * change of thread, with the foot up, at the end, and when anything has gone
 * wrong. `log' keeps what the pins and the motor did, for whoever has to
 * find out why one would not turn.
 */
#include "app.h"

/* ---- the wire ---------------------------------------------------------- */

#define CMD_START     0x10
#define CMD_STITCH    0x20
#define CMD_MOVEXY    0x34
#define CMD_SETSPEED  0x41
#define CMD_STOP      0x52
#define CMD_FINISH    0x60

#define RPL_DONE      0x04
#define RPL_ACK       0x06
#define RPL_NACK      0x15
#define RPL_STATUS    0x53

#define NACK_LINE     0x01    /* a line error, or bytes missing or over     */
#define NACK_CRC      0x02
#define NACK_COMMAND  0x03    /* a command byte that is not one             */
#define NACK_PARAM    0x04    /* a parameter out of bounds                  */
#define NACK_SHAPE    0x05    /* the commands do not fill the block exactly */
#define NACK_ALONE    0x06    /* start or finish sharing a block            */
#define NACK_BUSY     0x07    /* the last block is still being carried out  */

#define STATUS_WAITING 0x00   /* the block goes on once this is seen to     */
#define STATUS_ABORT   0x01   /* the session is over                        */

/* ---- the state ---------------------------------------------------------
 * At a fixed address, because this image has no .bss of its own in RAM. The
 * 10K from H'0E1800 to H'0E4000 is external RAM that cold_start's list
 * steps over and that no routine here or in the V1.47 or V3.01 ROM names;
 * a dump of a running V3.01 machine has power-on noise all through it.
 *
 * This is the last kilobyte of it. What lies below the gap is the buffer a
 * sewing pattern is loaded into, H'0E0000 to H'0E1800, and nothing checks
 * the length of what goes in; the longest pattern in the V1.47, V2.08 and
 * V3.01 ROMs is 1450 bytes. The comparison cases use H'0E2000 as scratch.
 *
 * `magic' is what says app_init has been here. Until then every hook in this
 * file does nothing. From then until a block begins to arrive the two bytes
 * of it are all that is ever written, and the rest is not even set up: the
 * comparison cases run in a machine that has booted, and they hold the rest
 * of the application to the original byte for byte. */
#define XY_LISTENING 0x5859
#define XY_LIVE      0x5941

struct xy {
    u16 magic;

    /* shared with the interrupts */
    volatile u8  rx_n;            /* bytes of a block so far                */
    volatile u8  rx_ready;        /* a whole block is in rx                 */
    volatile u8  rx_bad;          /* something in it was lost               */
    volatile u16 rx_at;           /* when the last byte came, in ms         */
    volatile u8  tx_in, tx_out;
    volatile u8  session;         /* the port belongs to a session          */
    volatile u16 ms;              /* counts up, a millisecond at a time     */

    u8  state;
    u8  step;
    u8  busy;                     /* a block is being carried out           */
    u8  seq;                      /* the number of the last block taken     */
    u8  held;                     /* the screen and the motor are ours too  */
    u8  quit;                     /* the menu box was pressed               */
    u8  woken;
    u16 since;                    /* when this state was entered, in ms     */
    u16 gone;                     /* when the hoop was last set moving      */
    u16 takes;                    /* and for how long it moves, in ms       */

    u8  hoop;
    u8  engaged;                  /* the module is waiting for a pair       */
    u8  planned;                  /* and it has one it has not been let make */
    u8  placed;                   /* the slot record is this file's         */
    u16 hoop_w, hoop_h;           /* tenths of a millimetre                 */

    u8  pos, left;                /* where in blk, and commands still to do */
    short x, y;                   /* where the needle is over               */
    u8  speed;                    /* percent                                */
    u8  after;                    /* and what it is once the run is sewn    */
    u8  still;                    /* the run is a move without a stitch     */
    u8  count;                    /* pairs in the run                       */
    u8  at;                       /* pairs sewn                             */
    u8  key;                      /* the reverse key's walk                 */
    u8  told;                     /* the foot has been asked for            */
    const char *why;

    volatile u8 drive;            /* the zone given to pedal_scan           */
    u8  resting;                  /* at the top, let run, at no speed       */
    u8  pressed;                  /* something was down when it was started */
    u8  refused;                  /* starts that came to nothing            */
    u8  tries;                    /* and of this one                        */
    u8  from;                     /* where the shaft was when it started    */
    u8  pulses;                   /* on P6 bit 2, for the log               */
    u8  log_at, log_round;        /* the next entry; whether it has wrapped */
    volatile u8 line;             /* for how long P4 bit 5 has been up, in
                                     fours of milliseconds, up to H'FF      */

    u16 sizes[3];                 /* what KIND_SIZE held before the session */
    u8  pace[128];                /* each pair's speed                      */
    volatile u8 rx[256];
    u8  blk[256];
    volatile u8 tx[256];
};

#define XY ((struct xy *)0x000E3C00UL)

/* What the motor was told and what it did: one entry each time any of it
 * changes, and as the shaft passes the top, the bottom and H'03. The last
 * 256, in the same spare RAM, left standing when the session ends. */
struct motor_log {
    u16 ms;
    u8  p4;                       /* bit 0 the brake, bit 5 the press       */
    u8  mode, needle, speed, pulses;
    u8  pedal, adc3, adc5;        /* A/D channels 2, 3 and 5                */
};

#define LOG ((struct motor_log *)0x000E3000UL)

typedef char log_fits[sizeof(struct motor_log) == 10 ? 1 : -1];

/* bernina180sendpattern --state reads these two. */
typedef char xy_at_pressed[__builtin_offsetof(struct xy, pressed) == 0x3A ? 1 : -1];
typedef char xy_at_log[__builtin_offsetof(struct xy, log_at) == 0x3F ? 1 : -1];

typedef char xy_fits[sizeof(struct xy) <= 0x0400 ? 1 : -1];

enum {
    ST_OFF,
    ST_WAKE, ST_SETTLE, ST_SCREEN, ST_HOME, ST_HOOP, ST_CENTRE, /* start   */
    ST_IDLE,                        /* in session, waiting for a block     */
    ST_NEXT,                        /* the next command of the block       */
    ST_PLACE,                       /* the run laid down and placed        */
    ST_FOOT,                        /* waiting for the presser foot        */
    ST_DOWN, ST_MOVE,               /* sewing it                           */
    ST_LAST, ST_REST,               /* the needle up, and the shaft still  */
    ST_REFUSED,                     /* the board did not let the motor run */
    ST_OVER,                        /* the module let go of                */
    ST_COLOUR,                      /* `stop': waiting for the reverse key */
    ST_CLOSE                        /* leaving                             */
};

/* The machine's own things this works through. */
#define MS            (XY->ms)
#define NEEDLE        REG8(0x00FFFEC0UL)    /* 6,4,7,3,5,1,2,0 in a turn   */
#define FOOT_DOWN     (MACHINE_FLAGS & 0x08)
#define KEY_DOWN      (MACHINE_FLAGS & 0x02)
#define PRESSED       (P4DR & 0x20)         /* foot control or reverse key */
#define MOTOR_STILL   (MOTOR_MODE == 0x00 || MOTOR_MODE == 0x05)
#define MODULE_STATE  REG8(0x00114D78UL)
#define SEND          REG8(0x0011F2A1UL)
#define SEND_SUB      REG8(0x0011F2A2UL)
#define MOVE_TIME     REG16(0x0011A662UL)
#define STITCHES      0x00104D48UL          /* message 5 sub-code 7's data */

#define KIND_SIZE(i)  REG16(0x00104C96UL + 0x38 * (u32)(i) + 2 * 0x1C)
                             /* the three size tables' entry for kind H'1C */

#define RUN_MAX       100    /* stitches laid down at a time               */
#define STEP_MAX      120    /* the furthest sewn in one turn, 12.0 mm     */
#define SLOW          0x1E   /* the module state machine's own slow speed  */
#define REST_MAX      5000   /* ms between blocks before a new press       */
#define HOLD_MS       600    /* a press before it starts the motor; the
                                machine's own sewing wants 500             */
#define HELD          (XY->line >= HOLD_MS / 4)

/* ---- the port ----------------------------------------------------------
 * SCR1 is shared with the interrupts, so its bits are moved with the one
 * instruction that cannot be split. */
#define RIE_ON()   __asm__ volatile("bset #6,@0xffffba:8" ::: "cc", "memory")
#define RIE_OFF()  __asm__ volatile("bclr #6,@0xffffba:8" ::: "cc", "memory")
#define TIE_ON()   __asm__ volatile("bset #7,@0xffffba:8" ::: "cc", "memory")
#define TIE_OFF()  __asm__ volatile("bclr #7,@0xffffba:8" ::: "cc", "memory")

static int live(void) { return XY->magic == XY_LIVE; }

/* Whether the next byte on the port is this file's. */
static int ours(void)
{
    return live() && (XY->session != 0 || XY->rx_n != 0);
}

/* The first byte of what may be a `start': everything set up for it. Only
 * from the interrupt. The buffers at the end are not worth the time. */
static void wake(void)
{
    u8 *p = (u8 *)XY;
    u8 n;

    for (n = 2; n < (u8)__builtin_offsetof(struct xy, pace); n++) p[n] = 0x00;
    XY->magic = XY_LIVE;
}

/* And when the last of it is over, nothing again. */
static void sleep_if_done(void)
{
    u8 ccr;

    if (XY->session != 0 || XY->state != ST_OFF) return;
    __asm__ volatile("stc ccr,%X0\n\torc #0x80,ccr" : "=r"(ccr) :: "cc", "memory");
    if (XY->rx_n == 0 && XY->tx_in == XY->tx_out) XY->magic = XY_LISTENING;
    __asm__ volatile("ldc %X0,ccr" :: "r"(ccr) : "cc", "memory");
}

void xystitch_rxi_body(void)
{
    const u8 b = RDR1;
    u8 n;

    if (!ours() && b != 0x01) {
        RIE_OFF();              /* the boot ROM's: leave it where it lies */
        return;
    }
    if (!live()) wake();
    SSR1 &= (u8)~SSR_RDRF;
    XY->rx_at = MS;

    if (XY->rx_ready) return;   /* one block at a time */
    n = XY->rx_n;
    if (n == 0xFF) { XY->rx_bad = 1; return; }
    XY->rx[n] = b;
    XY->rx_n = ++n;
    if (n >= 2 && n == XY->rx[1]) XY->rx_ready = 1;
}

void xystitch_eri_body(void)
{
    if (!ours()) {
        RIE_OFF();              /* serial_rx_error_nak answers for these */
        return;
    }
    (void)RDR1;
    SSR1 &= (u8)~(SSR_RX_ERRORS | SSR_RDRF);
    XY->rx_at = MS;
    XY->rx_bad = 1;
    if (XY->rx_n == 0) XY->rx_n = 1;
}

void xystitch_txi_body(void)
{
    const u8 at = XY->tx_out;

    if (at == XY->tx_in) { TIE_OFF(); return; }
    TDR1 = XY->tx[at];
    SSR1 &= (u8)~SSR_TDRE;
    XY->tx_out = (u8)(at + 1);
}

void isr_sci1_eri(void) __attribute__((interrupt_handler));
void isr_sci1_eri(void) { xystitch_eri_body(); }

void isr_sci1_rxi(void) __attribute__((interrupt_handler));
void isr_sci1_rxi(void) { xystitch_rxi_body(); }

void isr_sci1_txi(void) __attribute__((interrupt_handler));
void isr_sci1_txi(void) { xystitch_txi_body(); }

void xystitch_init(void)
{
    XY->magic = XY_LISTENING;
    xystitch_listen();
}

/* CRC-16/CCITT-FALSE: H'1021, from H'FFFF, nothing reflected or inverted. */
static u16 crc16(u16 crc, u8 b)
{
    u8 i;

    crc ^= (u16)((u16)b << 8);
    for (i = 8; i != 0; i--)
        crc = (u16)((crc & 0x8000) ? ((u16)(crc << 1) ^ 0x1021) : (crc << 1));
    return crc;
}

static void reply(u8 code, const u8 *body, u8 n)
{
    u16 crc = 0xFFFF;
    u8 at = XY->tx_in;
    u8 i;

#define PUT(v) do { const u8 v_ = (u8)(v); XY->tx[at++] = v_; } while (0)
    PUT(code);
    crc = crc16(crc, code);
    PUT(n + 4);
    crc = crc16(crc, (u8)(n + 4));
    for (i = 0; i < n; i++) { PUT(body[i]); crc = crc16(crc, body[i]); }
    PUT(crc >> 8);
    PUT(crc);
#undef PUT
    XY->tx_in = at;
    TIE_ON();
}

static void reply_seq(u8 code)
{
    const u8 seq = XY->seq;

    reply(code, &seq, 1);
}

static void reply_nack(u8 why)
{
    u8 body[2];

    body[0] = why;
    body[1] = XY->seq;
    reply(RPL_NACK, body, 2);
}

static void reply_status(u8 kind, const char *text)
{
    u8 body[64];
    u8 n = 1;

    body[0] = kind;
    while (*text && n < sizeof body) body[n++] = (u8)*text++;
    reply(RPL_STATUS, body, n);
}

static void enter(u8 state)
{
    XY->state = state;
    XY->step = 0;
    XY->since = MS;
}

static void log_step(void)
{
    const struct motor_log *was = &LOG[(u8)(XY->log_at - 1)];
    const u8 p4 = P4DR, mode = MOTOR_MODE, code = NEEDLE;
    const u8 speed = REG8(0x0011A84EUL);
    struct motor_log *e;

    if (((was->p4 ^ p4) & 0x21) == 0 && was->mode == mode &&
        (was->speed == 0) == (speed == 0) && was->pulses == XY->pulses &&
        (was->needle == code ||
         (code != 0x04 && code != 0x03 && code != 0x02))) return;

    e = &LOG[XY->log_at];
    e->ms     = MS;
    e->p4     = p4;
    e->mode   = mode;
    e->needle = code;
    e->speed  = speed;
    e->pulses = XY->pulses;
    e->pedal  = REG8(0x0011A253UL);
    e->adc3   = REG8(0x0011A254UL);
    e->adc5   = REG8(0x0011A256UL);
    if (++XY->log_at == 0) XY->log_round = 1;
}

/* From motor_brake_pulse: too short for the tick to see. */
void xystitch_pulsed(void)
{
    if (live()) XY->pulses++;
}

/* Every millisecond, with the machine's own counters. Those are all spoken
 * for: each is set back by whoever is timing something, and H'11A6D8, which
 * nobody sets back, is the sewing-hours meter and stands still whenever the
 * motor does. Only while there is something to time. */
void xystitch_tick(void)
{
    if (!live()) return;
    XY->ms++;
    if (!PRESSED) XY->line = 0;
    else if ((XY->ms & 3) == 0 && XY->line != 0xFF) XY->line++;
    if (XY->held) log_step();
}

static u16 waited(void) { return (u16)(MS - XY->since); }

static short word_at(const u8 *p)
{
    return (short)(u16)(((u16)p[0] << 8) | (u16)p[1]);
}

static int inside(short v, u16 size)
{
    const short half = (short)(size >> 1);

    return v >= (short)-half && v <= half;
}

/* Everything about a block that can be known without carrying any of it out.
 * Nought is a good block. */
static u8 block_check(u8 n)
{
    const u8 *p = (const u8 *)XY->rx;
    const u8 commands = p[0];
    u16 crc = 0xFFFF;
    u8 i, at;

    if (n < 4) return NACK_SHAPE;
    for (i = 0; i < (u8)(n - 2); i++) crc = crc16(crc, p[i]);
    if (crc != (u16)word_at(p + n - 2)) return NACK_CRC;

    n = (u8)(n - 2);
    at = 2;
    for (i = 0; i < commands; i++) {
        u8 c, len;

        if (at >= n) return NACK_SHAPE;
        c = p[at];
        switch (c) {
        case CMD_START: case CMD_FINISH:
            if (commands != 1) return NACK_ALONE;
            break;
        case CMD_STITCH: case CMD_MOVEXY: case CMD_SETSPEED: case CMD_STOP:
            break;
        default:
            return NACK_COMMAND;
        }
        len = (u8)(1 + (c & 0x0F));     /* the low half counts parameters */
        if ((u16)at + len > n) return NACK_SHAPE;

        if (c == CMD_MOVEXY && XY->session &&
            (!inside(word_at(p + at + 1), XY->hoop_w) ||
             !inside(word_at(p + at + 3), XY->hoop_h))) return NACK_PARAM;
        if (c == CMD_SETSPEED && p[at + 1] > 100) return NACK_PARAM;
        if (c == CMD_STOP && (p[at + 1] == 0 || p[at + 2] > 99 ||
                              p[at + 1] > p[at + 2])) return NACK_PARAM;
        at = (u8)(at + len);
    }
    return (u8)(at == n ? 0 : NACK_SHAPE);
}

/* A block is all here, or as much of it as is coming. */
static void block_take(void)
{
    const u8 n = XY->rx_n;
    u8 why, i;

    if (XY->rx_bad || !XY->rx_ready) why = NACK_LINE;
    else                             why = block_check(n);

    if (why != 0) {
        reply_nack(why);
    } else if (XY->rx[0] == 0) {
        /* No commands: "where have you got to". */
        if (XY->session) reply_seq(XY->busy ? RPL_ACK : RPL_DONE);
    } else if (XY->busy || (XY->state != ST_OFF && XY->state != ST_IDLE)) {
        reply_nack(NACK_BUSY);
    } else if (SERVICE_MODE_FLAG & 0x80) {
        reply_status(STATUS_ABORT, "The machine is in service mode");
    } else if (XY->rx[2] != CMD_START && !XY->session) {
        reply_status(STATUS_ABORT, "No session: send start first");
    } else {
        for (i = 0; i < n; i++) XY->blk[i] = XY->rx[i];
        XY->left = XY->blk[0];
        XY->pos  = 2;
        XY->busy = 1;
        if (XY->blk[2] == CMD_START) {
            XY->session = 1;
            XY->seq   = 0;
            XY->quit  = 0;
            XY->held  = 0;
            XY->drive = 0;
            XY->placed = 0;
            XY->engaged = 0;
            XY->planned = 0;
            XY->resting = 0;
            XY->tries = 0;
            XY->woken = 0;
            XY->speed = 50;
            enter(ST_WAKE);
        } else {
            XY->seq++;
            enter(ST_NEXT);
        }
        reply_seq(RPL_ACK);
    }
    XY->rx_bad = 0;
    XY->rx_ready = 0;
    XY->rx_n = 0;
}

/* Every wait in the machine comes through here by way of rom_host_service.
 * Answers one when the port is this file's and the boot ROM is not to look
 * at it. */
u8 xystitch_poll(void)
{
    if (!live()) return 0;

    if (XY->rx_n != 0) {
        /* In this order: a byte that comes in between the two reads would
         * otherwise have been received after now, and the silence since it
         * would be sixty-five seconds. */
        const u16 last = XY->rx_at;
        const u16 quiet = (u16)(MS - last);

        /* A spoilt block is answered once the line has gone quiet, so that
         * the rest of it is not taken for the next one. */
        if (XY->rx_ready ? (!XY->rx_bad || quiet > 30) : quiet > 30)
            block_take();
    }
    sleep_if_done();
    return (u8)ours();
}

/* The receive interrupt put back up, once the boot ROM has finished with the
 * letter it was dropped for. Not while the two ports are bridged: then every
 * byte on this one is the module's. */
void xystitch_listen(void)
{
    if (XY->magic != XY_LISTENING && !live()) return;
    if (SCR1 & 0x40) return;
    if (!ours()) {
        if (REG8(0x00FFFD1EUL) != 0) return;            /* mid-command */
        if (REG8(0x00FFFD1CUL) & 0x06) return;          /* bridged */
        if (SSR1 & (SSR_RDRF | SSR_RX_ERRORS)) return;  /* not read yet */
    }
    RIE_ON();
}

/* ---- the pedal --------------------------------------------------------- */

u8 xystitch_active(void)
{
    return (u8)(live() && XY->held != 0);
}

/* The zone, for pedal_scan. Nought the moment the module is being put away,
 * which waits for the motor to stop. */
u8 xystitch_zone(void)
{
    if (REG8(0x00114D83UL) != 0 || MODULE_STATE != 0x04) return 0x00;
    return XY->drive;
}

/* The target, for speed_target_set: 0 to 100% laid over H'19 to H'DC, which
 * is what the pedal's own travel is stretched onto. */
u8 xystitch_target(void)
{
    if (xystitch_zone() == 0 || SPEED_LIMIT == 0x00) return 0x00;
    return (u8)(0x19 + (u16)((u16)0xC3 * (u16)XY->speed) / 100);
}

/* What speed_scale made of it, which at the slow end is less than the machine
 * ever gives the motor in its own embroidery: there the limit itself is the
 * target, and it is never under SLOW. Only to get the shaft going: on the
 * last stitch of a run it would coast past the top. */
u8 xystitch_floor(u8 target)
{
    return (u8)(XY->at == 0 && target != 0x00 && target < SLOW ? SLOW : target);
}

/* A pass of the motor's own service now rather than when the machine next
 * comes round to it. Two, because main_motor_service puts out the speed it
 * was given the time before. */
static void motor_pass(void)
{
    pedal_service();
    main_motor_service();
    main_motor_service();
}

/* Started, which takes a press: main_motor_service gives the pulse as it
 * goes from nought to one. */
static void motor_start(void)
{
    XY->pressed = 1;
    XY->resting = 0;
    XY->from = NEEDLE;
    SPEED_FLAGS &= (u8)~0x40;
    SPEED_LIMIT = SLOW;
    XY->drive = 0x04;
    motor_pass();
}

/* Set turning again after a rest. */
static void motor_resume(void)
{
    XY->pressed = (u8)(PRESSED != 0);
    XY->resting = 0;
    XY->from = NEEDLE;
    SPEED_LIMIT = SLOW;
    motor_pass();
}

/* Stopped where it stands, with the needle up already: what
 * main_motor_service does to a motor it takes to be stalled. The ordinary
 * stop goes looking for the top, which from the top is a whole turn. */
static void motor_drop(void)
{
    XY->drive = 0x00;
    XY->resting = 0;
    PEDAL_MODE = 0x00;
    if (MOTOR_STILL) return;
    P4DR |= 0x01;
    motor_brake_pulse();
    MOTOR_MODE = 0x04;
    motor_pass();
}

static void motor_stop(void)
{
    if (XY->resting) { motor_drop(); return; }
    XY->drive = 0x00;
    if (XY->held && !MOTOR_STILL) {
        SPEED_FLAGS |= 0x40;
        PEDAL_MODE = 0x00;
    }
}

/* ---- the module -------------------------------------------------------- */

/* One byte of the twelve at H'11A612, and the message that carries them. */
static void ask(u32 which, u8 what)
{
    SEND = 0x03;
    link_param_move_clear();
    REG8(which) = what;
    link_send_start();
}

/* The slot record's placement, in whole millimetres given as tenths, and the
 * record sent. Half millimetres is what the record holds. */
static void place_send(short x, short y)
{
    REG16(PAT_A(0x0C)) = (u16)(short)(x / 5);
    REG16(PAT_A(0x0E)) = (u16)(short)(y / 5);
    SEND = 0x02;
    link_send_start();
}

/* Nothing on its way to the module or from it. Less than module_link_quiet,
 * which also wants both ends' busy bits down: they go up with the first pair
 * of a run and stay up until run_over. */
static u8 line_clear(void)
{
    return (u8)(REG8(0x0011F29EUL) == 0 && REG8(0x0011F2B6UL) == 0);
}

/* The run is over: the module told to stop waiting for the next pair, with
 * the message module_wait_reset sends when a design is stopped. */
static void run_over(void)
{
    XY->engaged = 0;
    REG8(0x00114D50UL) &= (u8)~0x03;
    ask(0x0011A61AUL, 0x04);
}

/* The same when a run is broken off. If that was between a plan and its
 * move, the module holds on to the move and is busy for ever after, so it is
 * let make it, with the needle up, and only then let go of. Nought while
 * there is more to wait for. */
static u8 move_now(void);

static u8 run_drop(void)
{
    if (!XY->engaged) return 1;
    if (!line_clear()) return 0;
    if (XY->planned && (NEEDLE == 0x04 || NEEDLE == 0x06)) {
        (void)move_now();
        return 0;
    }
    if ((u16)(MS - XY->gone) < 0x0200) return 0;    /* longer than any */
    run_over();
    return 1;
}

/* The next pair planned. The answer is message 8, with how long the move
 * will take; H'1FFF is what is left there if none came. */
static u8 plan(void)
{
    if (!line_clear()) return 0;
    MOVE_TIME = 0x1FFF;
    ask(0x0011A616UL, 0x01);
    link_delay(0x0008);
    if (MOVE_TIME == 0x1FFF) return 0;
    XY->planned = 1;
    return 1;
}

static u8 move_now(void)
{
    if (!line_clear()) return 0;
    XY->takes = MOVE_TIME;
    ask(0x0011A616UL, 0x02);
    XY->gone = MS;
    XY->planned = 0;
    return 1;
}

/* How fast the shaft may turn for the move just planned: module_state_0D's
 * sum, which gives a turn in milliseconds as 2.1 times the move and H'33
 * over, and the limit as 15000 over that.
 *
 * One thing is added. The hoop is sent off at code 3 and the needle is down
 * again at code 2, three eighths of a turn later, and for a long move at
 * full speed the original's sum comes out a little short of that: the
 * needle goes in with the hoop still running. A design off a card seldom has
 * stitches that long; a computer may send nothing else. So a turn is never
 * let be shorter than the move, and the message that starts it, need. */
static u8 limit_for_move(void)
{
    const float base = (float)(u32)REG8(0x00114DBFUL);
    const float ms = (float)(u32)MOVE_TIME;
    float v;

    if (MOVE_TIME == 0x01FF) return SLOW;
    if (REG8(0x0057FF80UL) < 0xB4)
        v = (float)(long)(short)(u16)((u16)REG8(0x00114DBEUL) + 3) / 10.0f
              * ms + base + -5.0f;
    else
        v = (float)(u32)REG8(0x00114DBEUL) / 10.0f * ms + base;
    v = 60.0f / (v / 1000.0f * 4.0f);
    if (!((float)(u32)REG8(0x00114DC0UL) >= v))
        v = (float)(u32)REG8(0x00114DC0UL);
    {
        const u16 turn = (u16)(((u32)MOVE_TIME + 26) * 8 / 3);
        const u16 most = (u16)(15000u / turn);

        if (v > (float)(u32)most) v = (float)(u32)most;
        if (v < (float)(u32)SLOW) v = (float)(u32)SLOW;
    }
    return (u8)((u8)(int)v - 1);
}

/* ---- the screen -------------------------------------------------------- */

static void show_colour(u8 n, u8 of)
{
    char buf[6];

    int_to_decimal((short)(u16)n, buf);
    buf[2] = 0x00;
    text_top_CB(buf);
    int_to_decimal((short)(u16)of, buf);
    buf[2] = 0x00;
    text_top_102(buf);
}

/* ---- the work ---------------------------------------------------------- */

static void done(void)
{
    XY->busy = 0;
    if (XY->blk[2] == CMD_START) {
        u8 body[6];

        body[0] = XY->seq;
        body[1] = XY->hoop;
        body[2] = (u8)(XY->hoop_w >> 8);
        body[3] = (u8)XY->hoop_w;
        body[4] = (u8)(XY->hoop_h >> 8);
        body[5] = (u8)XY->hoop_h;
        reply(RPL_DONE, body, 6);
    } else {
        reply_seq(RPL_DONE);
    }
    enter(ST_IDLE);
}

/* The session ended by this side. The motor is let run down first, so the
 * computer hears about it once nothing is moving. */
static void abort_with(const char *why)
{
    motor_stop();
    XY->why = why;
    enter(ST_CLOSE);
}

static const char NO_ANSWER[] = "The embroidery module stopped answering";
static const char NO_MODULE[] = "The embroidery module is not attached";

/* The next commands turned into a run: the hoop placed near the first
 * target, and the stitches up to the next thing that has to wait. */
static void run_build(void)
{
    u32 to = STITCHES;
    short bx = 0, by = 0;
    u8 n = 0;

    XY->still = 0;
    while (XY->left != 0 && n < RUN_MAX) {
        const u8 *p = &XY->blk[XY->pos];
        short tx = XY->x, ty = XY->y;
        u8 used = 1, bytes = 1, sewn = 1;
        short dx, dy;

        if (p[0] == CMD_SETSPEED) {
            /* Inside a run it only changes the pace; before one,
             * ST_NEXT has already had it. */
            XY->speed = p[1];
            XY->pos = (u8)(XY->pos + 2);
            XY->left--;
            continue;
        }
        if (p[0] == CMD_MOVEXY) {
            tx = word_at(p + 1);
            ty = word_at(p + 3);
            bytes = 5;
            if (XY->left > 1 && p[5] == CMD_STITCH) { used = 2; bytes = 6; }
            else                                    sewn = 0;
        } else if (p[0] != CMD_STITCH) {
            break;
        }
        if (n != 0 && !sewn) break;

        if (n == 0) {
            /* Towards nought, so the placement never leaves the hoop. */
            bx = (short)(tx / 10 * 10);
            by = (short)(ty / 10 * 10);
            dx = (short)(tx - bx);
            dy = (short)(ty - by);
        } else {
            dx = (short)(tx - XY->x);
            dy = (short)(ty - XY->y);
            if (dx > STEP_MAX || dx < -STEP_MAX ||
                dy > STEP_MAX || dy < -STEP_MAX) break;
        }
        REG8(to) = (u8)dx;
        REG8(to + 1) = (u8)dy;
        to += 2;
        XY->pace[n++] = XY->speed;
        XY->x = tx;
        XY->y = ty;
        XY->pos = (u8)(XY->pos + bytes);
        XY->left = (u8)(XY->left - used);
        if (!sewn) { XY->still = 1; break; }
    }
    XY->count = n;
    XY->at = 0;
    XY->after = XY->speed;

    /* The module looks four pairs ahead and crawls when it can see the end.
     * The end of a run is not the end of a design, so it is kept out of
     * sight behind pairs that are never reached; slowing for the last
     * stitch is done from here. */
    for (n = 0; n < 6; n++) {
        REG8(to++) = 0x00;
        REG8(to++) = 0x00;
    }
    REG8(to++) = 0x80;
    REG8(to++) = 0x81;
    REG32(0x0011F53AUL) = to - STITCHES;

    place_send(bx, by);
}

/* Bringing the machine to the sewing panel with the hoop found and centred.
 * Answers nought while the machine's own service is still wanted. */
static u8 start_step(void)
{
    const u8 quiet = module_link_quiet();
    u8 i;

    switch (XY->state) {
    case ST_WAKE:
        if (MODULE_STATE == 0x04) { enter(ST_SETTLE); return 0; }
        if (MODULE_STATE == 0xEE && !XY->woken) {
            /* Put away for sewing: what the embroidery key does. */
            XY->woken = 1;
            module_restart();
            XY->since = MS;
            return 0;
        }
        if (waited() > (MODULE_STATE == 0xEE ? 1000u : 8000u)) abort_with(NO_MODULE);
        return 0;

    case ST_SETTLE:
        if (!MOTOR_STILL) { abort_with("The machine is sewing"); return 1; }
        if (!quiet || REG8(0x0011B0A8UL) != 0 || REG8(0x00114D72UL) != 0 ||
            REG8(0x00114D7EUL) != 0 || REG8(0x00114D69UL) != 0 ||
            REG8(0x00114DB9UL) != 0 || REG16(0x0011A63AUL) != 0 ||
            (REG8(0x00114D66UL) != 0 && REG8(0x00114D62UL) < 0x0A)) {
            if (waited() > 15000u)
                abort_with(REG8(0x00114DB9UL) != 0
                           ? "The machine is showing a message: clear it"
                           : !quiet ? NO_ANSWER : "The machine is busy");
            return 0;
        }
        if (waited() < 200) return 0;
        if (NEEDLE != 0x04 && NEEDLE != 0x06)
            abort_with("Turn the handwheel: the needle must be at the top");
        else if (FOOT_DOWN)
            abort_with("Raise the presser foot to start");
        else if (SPEED_FLAGS & 0x01)
            abort_with("Switch off the bobbin winder");
        else {
            XY->held = 1;
            enter(ST_SCREEN);
        }
        return 1;

    case ST_SCREEN:
        if (XY->step == 0) {
            REG8(0x00114D66UL) = 0x00;      /* the machine's own sewing off */
            REG8(0x00114D65UL) = 0x00;
            REG8(0x00114D62UL) = 0x0A;
            REG8(0x00114D7BUL) = 0x00;
            REG8(0x00114D93UL) = 0x00;
            REG8(0x00114D98UL) = 0x00;
            REG8(0x0011F30EUL) = 0x00;
            REG8(0x00114D8EUL) = 0x04;
            screen_switch(0x23, 0x01, 0x00);
            XY->step = 1;
        } else if (REG8(0x0011A169UL) == 0x23 && REG8(0x0011B0A8UL) == 0) {
            ask(0x0011A612UL, 0x01);        /* find home, and the hoop */
            enter(ST_HOME);
        } else if (waited() > 5000u) {
            abort_with("The machine is busy");
        }
        return 1;

    case ST_HOME:
        if (!quiet) {
            if (waited() > 40000u) abort_with(NO_ANSWER);
            XY->step = 0;
            return 1;
        }
        /* The hoop's size comes in a message of its own after the one that
         * says the homing is over. */
        if (XY->step == 0) { XY->step = 1; XY->since = MS; return 1; }
        if (waited() < 250) return 1;
        XY->hoop   = REG8(0x00114D4EUL);
        XY->hoop_w = REG16(0x0011A626UL);
        XY->hoop_h = REG16(0x0011A628UL);
        if (XY->hoop == 0 || XY->hoop_w == 0 || XY->hoop_h == 0)
            abort_with("No hoop is attached");
        else
            enter(ST_HOOP);
        return 1;

    case ST_HOOP:
        if (!quiet) {
            if (waited() > 10000u) abort_with(NO_ANSWER);
            return 1;
        }
        if (XY->step == 0) {
            /* A design of no size, so that it fits wherever it is put. */
            REG8(0x0011A660UL) = 0x00;
            REG8(PAT_B(0x00)) = 0x1C;
            REG8(PAT_B(0x03)) = 0x00;
            REG8(PAT_B(0x05)) = 0x00;
            stitch_reset_current();
            for (i = 0; i < 3; i++) {
                XY->sizes[i] = KIND_SIZE(i);
                KIND_SIZE(i) = 0x0000;
            }
            XY->placed = 1;
            SEND = 0x05;
            SEND_SUB = 0x02;
            link_send_start();
        } else if (XY->step == 1) {
            SEND = 0x01;
            link_send_start();
        } else if (XY->step == 2) {
            place_send(0, 0);
        } else {
            ask(0x0011A614UL, 0x02);
            enter(ST_CENTRE);
            return 1;
        }
        XY->step++;
        return 1;

    case ST_CENTRE:
    default:
        if (!quiet) {
            if (waited() > 20000u) abort_with(NO_ANSWER);
            return 1;
        }
        XY->x = 0;
        XY->y = 0;
        done();
        return 1;
    }
}

static void place_step(void)
{
    if (XY->step < 3 ? !module_link_quiet() : !line_clear()) {
        if (waited() > 20000u) abort_with(NO_ANSWER);
        return;
    }
    XY->since = MS;
    switch (XY->step) {
    case 0:
        ask(0x0011A614UL, 0x02);
        break;
    case 1:
        SEND = 0x05;
        SEND_SUB = 0x07;
        REG8(0x0011F2B2UL) = 0x00;
        link_send_start();
        break;
    case 2:
        XY->engaged = 1;
        if (!plan() || !move_now()) { abort_with(NO_ANSWER); return; }
        break;
    default:
        /* The odd millimetre the placement left. */
        link_delay(0x0030);
        XY->told = 0;
        enter(XY->still ? ST_OVER : ST_FOOT);
        return;
    }
    XY->step++;
}

/* Held until the shaft is at [code], or no longer at it, with the motor
 * looked after meanwhile. Nought, and the session over, if it is stuck. */
static u8 needle_wait(u8 code, u8 at)
{
    const u16 from = MS;

    while ((NEEDLE == code) != (at != 0)) {
        if ((u16)(MS - from) > 4000) {
            abort_with("The motor did not turn");
            return 0;
        }
        link_delay(0x0001);
        if (REG16(0x00114DE2UL) >= 0x000A) service_tick();
    }
    return 1;
}

static void ask_for(const char *what)
{
    XY->told = 1;
    message_beep(0x0006);
    reply_status(STATUS_WAITING, what);
}

/* The pair is laid down and the hoop is in place. A motor that is resting is
 * set turning, and otherwise one is started on a press. `key' is nought
 * until whatever is pressed has been let go: a button held while the foot
 * comes down does not count. */
static void foot_step(void)
{
    if (!FOOT_DOWN || (SPEED_FLAGS & 0x01)) {
        motor_stop();
        XY->key = 0;
        if (XY->told == 0)
            ask_for(FOOT_DOWN
                ? "Switch off the bobbin winder, then hold the reverse button"
                : "Lower the foot, then hold the reverse button until it sews");
        XY->since = MS;
        return;
    }
    if (XY->resting) {
        motor_resume();
    } else {
        if (!PRESSED) {
            XY->key = 1;
            if (XY->told == 0)
                ask_for("Hold the reverse button until it sews");
            return;
        }
        if (XY->told == 0) XY->key = 1;
        if (XY->key == 0 || !HELD || !MOTOR_STILL) return;
        motor_start();
    }
    MACHINE_FLAGS &= (u8)~0x20;
    XY->told = 0;
    XY->speed = XY->pace[0];
    enter(ST_DOWN);
}

/* The shaft has not moved since it was started. While something is pressed
 * the start is made again, from the beginning, and again.
 * With nothing pressed a press is asked for. Nought while there is time. */
static u8 start_failed(void)
{
    if (XY->at != 0 || NEEDLE != XY->from) { XY->tries = 0; return 0; }
    if (waited() < 1000) return 0;
    motor_drop();
    if (XY->pressed && ++XY->tries >= 10) {
        abort_with("The motor did not turn");
    } else {
        if (!XY->pressed && XY->refused != 0xFF) XY->refused++;
        enter(ST_REFUSED);
    }
    return 1;
}

/* The shaft turning. One pair is already under the needle when it starts;
 * each turn plans the next as the needle goes down and moves as it comes
 * clear, the two places module_state_0D and 0E do it. */
static void sew_step(void)
{
    const u8 want = (REG8(0x0057FF80UL) < 0xB4) ? 0x07 : 0x03;

    if (XY->state == ST_FOOT) { foot_step(); return; }

    if (!FOOT_DOWN) {
        abort_with("The presser foot was raised while sewing");
        return;
    }

    if (XY->state == ST_DOWN) {
        const u8 code = NEEDLE;

        if (start_failed()) return;
        if (waited() > 6000) { abort_with("The motor did not turn"); return; }
        if (code != 0x05 && code != 0x01 && code != 0x02) return;

        if (++XY->at >= XY->count) { enter(ST_LAST); return; }
        /* Not before the hoop is still. The module works the next move out
         * on top of the one it is making, so a pair planned while the hoop
         * is travelling cuts that travel short -- and leaves a V1 module
         * starting one axis on the plan from then on. module_state_0D waits
         * for code 5 to be over, which is nearly always enough; the time the
         * module itself gave for the move makes it certain. H'01FF is not a
         * time, it is the module asking for the slowest speed. */
        if (!needle_wait(0x05, 0)) return;
        if (XY->takes != 0x01FF) {
            while ((u16)(MS - XY->gone) < (u16)(XY->takes + 8)) {
                link_delay(0x0001);
                if (REG16(0x00114DE2UL) >= 0x000A) service_tick();
            }
        }
        if (!plan()) { abort_with(NO_ANSWER); return; }
        XY->speed = XY->pace[XY->at];
        SPEED_LIMIT = (XY->at + 1 >= XY->count) ? SLOW : limit_for_move();
        enter(ST_MOVE);
    }

    /* The bottom of the stroke is when the rest of the machine gets its
     * turn, the touch screen with the menu box on it above all. From there
     * on the loop is kept, because the needle coming clear is not to be
     * missed. module_state_0E lets go in the same place. */
    if (NEEDLE <= 0x02) {
        if (waited() > 6000) abort_with("The motor did not turn");
        return;
    }

    if (!needle_wait(want, 1)) return;
    if (!move_now()) { abort_with(NO_ANSWER); return; }
    enter(ST_DOWN);
}

/* The last stitch is in: up to the top and rest there. The shaft runs on a
 * little with the speed gone; should it run as far as the cloth, it is taken
 * round once more. */
static void rest_step(void)
{
    const u8 code = NEEDLE;

    if (XY->state == ST_LAST) {
        if (waited() > 6000) { abort_with("The motor did not turn"); return; }
        if (code == 0x05 || code == 0x01 || code == 0x02) return;
        if ((code == 0x00 || code == 0x06) && !needle_wait(0x04, 1)) return;
        SPEED_LIMIT = 0x00;
        motor_pass();
        XY->from = NEEDLE;
        enter(ST_REST);
        return;
    }
    if (code != XY->from) { XY->from = code; XY->since = MS; }
    if (waited() < 120) return;
    if (code == 0x05 || code == 0x01 || code == 0x02 || code == 0x00 ||
        (code == 0x03 && XY->quit)) {       /* too low to start a new job */
        if (++XY->tries > 3) {
            abort_with("The needle did not stop at the top");
            return;
        }
        SPEED_LIMIT = SLOW;
        enter(ST_LAST);
        return;
    }
    XY->tries = 0;
    XY->resting = 1;
    enter(ST_OVER);
}

/* On the press and not on the letting go. The hoop goes to the first stitch
 * while the button is still down, and foot_step starts the motor. */
static void colour_step(void)
{
    if (!KEY_DOWN) {
        XY->key = 1;
        XY->since = MS;
    } else if (XY->key == 1 && waited() > 50) {
        enter(ST_NEXT);
    }
}

/* One pass, from embroidery_service. One when the rest of that routine is to
 * be left alone. */
u8 xystitch_step(void)
{
    u8 i;

    if (!live() || XY->state == ST_OFF) return 0;

    if (XY->state > ST_SCREEN && XY->state != ST_CLOSE) {
        if (MODULE_STATE != 0x04)                abort_with(NO_MODULE);
        else if (REG8(0x0011A169UL) != 0x23)     abort_with("Stopped at the machine");
        else if (XY->quit) {
            /* Not between a plan and its move, where the needle may be in
             * the cloth: the run ends on this stitch first. */
            if (XY->state == ST_DOWN && XY->at != 0) {
                SPEED_LIMIT = SLOW;
                enter(ST_LAST);
            }
            else if (XY->state != ST_LAST && XY->state != ST_REST)
                abort_with("Stopped at the machine");
        }
    }

    /* A hand may be on its way to the needle. */
    if (XY->resting && !FOOT_DOWN) motor_stop();

    switch (XY->state) {
    case ST_WAKE: case ST_SETTLE: case ST_SCREEN:
    case ST_HOME: case ST_HOOP:   case ST_CENTRE:
        return start_step();

    case ST_IDLE:
        if (XY->resting && waited() > REST_MAX) motor_stop();
        return 1;

    case ST_NEXT:
        if (XY->left == 0) { done(); return 1; }
        switch (XY->blk[XY->pos]) {
        case CMD_SETSPEED:
            XY->speed = XY->blk[XY->pos + 1];
            XY->pos = (u8)(XY->pos + 2);
            XY->left--;
            return 1;
        case CMD_STOP:
            show_colour(XY->blk[XY->pos + 1], XY->blk[XY->pos + 2]);
            XY->pos = (u8)(XY->pos + 3);
            XY->left--;
            XY->key = 0;
            motor_stop();
            message_beep(0x0008);
            reply_status(STATUS_WAITING,
                         "Change the thread, then hold the reverse button until it sews");
            enter(ST_COLOUR);
            return 1;
        case CMD_FINISH:
            XY->why = 0;
            XY->busy = 0;
            motor_stop();
            reply_seq(RPL_DONE);
            enter(ST_CLOSE);
            return 1;
        default:
            if (!module_link_quiet()) {
                if (waited() > 5000) abort_with(NO_ANSWER);
                return 1;
            }
            if (!XY->still) MACHINE_FLAGS |= 0x20;
            run_build();
            enter(ST_PLACE);
            return 1;
        }

    case ST_PLACE:
        place_step();
        return 1;

    case ST_FOOT: case ST_DOWN: case ST_MOVE:
        sew_step();
        return 1;

    case ST_LAST: case ST_REST:
        rest_step();
        return 1;

    case ST_REFUSED:
        if (MOTOR_STILL) {
            XY->key = 1;
            if (!XY->pressed)
                ask_for(XY->refused < 2
                    ? "The motor stopped: hold the reverse button until it sews"
                    : "Press the foot control and keep it down while it sews");
            else
                XY->told = 1;
            enter(ST_FOOT);
        } else if (waited() > 6000) {
            abort_with("The motor did not turn");
        }
        return 1;

    case ST_OVER:
        if (line_clear()) {
            run_over();
            XY->speed = XY->after;
            enter(ST_NEXT);
        } else if (waited() > 1000) {
            abort_with(NO_ANSWER);
        }
        return 1;

    case ST_COLOUR:
        colour_step();
        return 1;

    case ST_CLOSE:
    default:
        motor_stop();
        if (XY->held && !MOTOR_STILL && waited() < 6000) return 1;
        if (XY->why != 0) {
            reply_status(STATUS_ABORT, XY->why);
            XY->why = 0;
        }
        XY->busy = 0;
        if (XY->held && MODULE_STATE == 0x04) {
            if ((!run_drop() || !module_link_quiet()) &&
                waited() < 12000u) return 1;
            REG8(0x00114D66UL) = 0x00;
            REG8(0x00114D62UL) = 0x00;
            if (XY->placed) {
                for (i = 0; i < 3; i++) KIND_SIZE(i) = XY->sizes[i];
                XY->placed = 0;
            }
            if (REG8(0x0011A169UL) == 0x23) {
                module_buffers_clear();
                REG8(0x00114D8EUL) = 0x01;
                REG8(0x00114D9BUL) = 0x01;
                screen_switch(0x12, 0x01, 0x00);
            }
        }
        if (XY->tx_in != XY->tx_out) return 1;  /* the last word out first */
        XY->held = 0;
        XY->session = 0;
        XY->state = ST_OFF;
        return 0;
    }
}

/* The sewing panel's boxes while a session has it: the menu box ends it and
 * the rest, which work on a design this is not sewing, do nothing. */
void xystitch_press(u16 box)
{
    if (box == 0x0001) XY->quit = 1;
}
