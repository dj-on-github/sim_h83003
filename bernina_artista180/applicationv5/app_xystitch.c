/* The artista 180 application: the xystitch protocol. NEW IN V5.02,
 * and since V5.03 a thread is sewn in one go. V5.04 gets over a byte lost
 * on the module's line, V5.05 can be made to pause, and V5.06 to go on from
 * another stitch. V5.07 lets the hoop's guard times be made longer, and
 * V5.08 takes stitches packed into a fifth of the room. V5.09 can keep the
 * top off the sewing speed, and have the hoop go slower over long moves.
 * V5.10 changes nothing here but where a session's contrast readings start.
 * V5.11 says on the screen that a computer has the machine.
 *
 * Nothing here is a reconstruction. It lets a computer on the PC port sew a
 * design stitch by stitch: it sends blocks of commands -- start, stitch,
 * movexy, setspeed, stop, finish, halt, pause and resume since V5.05, seek
 * and where since V5.06, stitches since V5.08 -- and the machine carries them
 * out. The wire format, and what the computer is to do about every answer, is
 * in xystitch_protocol.md; this file is the machine's half of it.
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
 * A RUN IS A WHOLE THREAD. The motor cannot be stopped and started in the
 * middle of one (below), and the module takes the pairs only from the start
 * of its buffer, so nothing can be added to a run once it is being sewn.
 * Blocks are therefore laid down as they come, in the 30,000 bytes the
 * machine keeps for a pattern to be sent to the module, and sewing begins
 * when something comes that has to wait for it: the next `stop', or
 * `finish'. The acks tell the computer when there is room for another block,
 * so it can send a thread without waiting for any of it to be sewn.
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
 * runs on with nothing pressed, but a stop ends that, with or without the
 * brake and the pulse: V5.02 rested it between two blocks with only the speed
 * at nought, gave the speed back 654 ms later, and on a real machine it did
 * not turn once in five times until it was started with a press.
 *
 * So within a run it is never stopped, except for a long jump, where the
 * hoop needs longer than the needle is out of the cloth. There it is treated
 * as states H'0F to H'11 of module_state_machine treat it: at the top of the
 * stroke the speed is put to nought and nothing else, and given back as soon
 * as the hoop can be sure to arrive in time. Why that rest should be let pass
 * when V5.02's was not is not understood. One pin differs: V5.02 had the
 * thread tension let go, P4 bit 1, which H'0D sees to it is not. Should the
 * motor not turn all the same, a press is asked for and the run goes on from
 * where it stood.
 *
 * A PAUSE in the middle of a run is a stop like any other, so going on takes a
 * press. The stitch being made is the last, and the shaft is brought to rest
 * as at the end of a run. The module does not notice: it has the rest of the
 * pairs and is between two of them, as it is while the presser foot is waited
 * for. So the next pair is asked for where the run left off, and foot_step
 * starts the motor.
 *
 * A SEEK is how the computer goes back over a place where the thread broke, or
 * on past one. Only in a pause: everything that is waiting to be sewn is
 * forgotten, and the hoop is taken to a point with the needle up, in a run of
 * one pair that is never sewn, as for a `movexy' without a stitch. Whatever is
 * sent next is sewn as after `start'.
 *
 * The start is the machine's own as well. Its embroidery is not started by a
 * tap: pedal_hold_service wants the button down for half a second, and starts
 * the motor with it still down. Twice on the real machine a start made 50 ms
 * after the press came to nothing. So none is made here until the line has
 * been up for HOLD_MS, with the hoop in place, so that the motor turns at
 * once and while somebody is still pressing.
 *
 * `log' keeps what the pins and the motor did, for whoever has to find out
 * why one would not turn.
 *
 * THE GUARD TIMES, new in V5.07. A stitch goes: the needle comes out of the
 * cloth, the hoop is sent off, the hoop stops, the needle goes back in. There
 * is no timer for the two gaps. The hoop is sent the moment the shaft says
 * the needle is clear, and the speed is held down so that the needle cannot
 * be back before the hoop has stopped. Two bytes of the settings block make
 * both gaps longer, for a design that pulls or breaks needles: the first is
 * waited out before the hoop is sent, and both are added to the move when
 * the speed is worked out. Both nought is the machine as it was before.
 *
 * PACKED STITCHES, new in V5.08. A `movexy' and a `stitch' are six bytes, and
 * at 19200 baud a long thread took most of a minute to come. `stitches' has up
 * to 255 of them in about one byte each. Sewing goes to and fro, so a step is
 * nearly always much like the one two before it, and only the difference is
 * sent, in as many bits as differences have lately been taking.
 *
 * They are unpacked as they come, from xystitch_poll, a byte or two behind the
 * receive interrupt. Where that leaves them, in UNPACKED, is not the run: a
 * block can still turn out to be damaged. They go into the run in feed(), when
 * the block is known to be good, and what the next block carries on from is
 * put aside in the same place.
 *
 * TWO MORE SETTINGS, new in V5.09, for thread that breaks. The motor setting
 * and `setspeed' make every stitch slower by the same share. The cap on the
 * sewing speed takes off only the top: a stitch that is slower than that
 * already, for its length, is sewn as before.
 *
 * The hoop cannot be given a cap of that kind. Its speed is a table in the
 * module, and a V1 module is at the end of it after ten steps, half a
 * millimetre. But the module makes what it takes for a long jump at half
 * speed, with every step twice as long, and a jump need not be long to be
 * written as one. So what can be set is how far a move has to be to go that
 * way. The needle is kept up for it and the thread let go, as for any jump.
 *
 * THE SCREEN, new in V5.11. A session is run from the machine's own sewing
 * panel, screen H'23, which has no design to show for it: until V5.11 it was
 * an empty hoop among buttons that did nothing. Now the panel is cleared, and
 * says who has the machine. It is still screen H'23 underneath, so everything
 * that asks which screen this is goes on as before, and the menu box, which
 * ends the session, and the colour's number stay where they were.
 */
#include "app.h"

/* ---- the wire ---------------------------------------------------------- */

#define CMD_START     0x10
#define CMD_STITCH    0x20
#define CMD_MOVEXY    0x34
#define CMD_SETSPEED  0x41
#define CMD_STOP      0x52
#define CMD_FINISH    0x60
#define CMD_HALT      0x70
#define CMD_PAUSE     0x80
#define CMD_RESUME    0x90
#define CMD_SEEK      0xA4
#define CMD_WHERE     0xB0
#define CMD_STITCHES  0xC1

#define RPL_DONE      0x04
#define RPL_ACK       0x06
#define RPL_NACK      0x15
#define RPL_STATUS    0x53
#define RPL_WHERE     0x57

#define NACK_LINE     0x01    /* a line error, or bytes missing or over     */
#define NACK_CRC      0x02
#define NACK_COMMAND  0x03    /* a command byte that is not one             */
#define NACK_PARAM    0x04    /* a parameter out of bounds                  */
#define NACK_SHAPE    0x05    /* the commands do not fill the block exactly */
#define NACK_ALONE    0x06    /* a command sharing a block that must not    */
#define NACK_BUSY     0x07    /* there is no room for it yet                */

#define STATUS_WAITING 0x00   /* the block goes on once this is seen to     */
#define STATUS_ABORT   0x01   /* the session is over                        */
#define STATUS_PAUSING 0x02   /* `pause' is here, and the shaft turns yet   */
#define STATUS_PAUSED  0x03   /* and it stands, and stays so until `resume' */
#define STATUS_RESUMED 0x04   /* `resume' is here                           */
#define STATUS_MOVING  0x05   /* `seek' is here; STATUS_PAUSED follows      */

/* ---- the state ---------------------------------------------------------
 * At a fixed address, because this image has no .bss of its own in RAM. The
 * 10K from H'0E1800 to H'0E4000 is external RAM that cold_start's list
 * steps over and that no routine here or in the V1.47 or V3.01 ROM names;
 * a dump of a running V3.01 machine has power-on noise all through it.
 *
 * This is the last kilobyte of it, and the three tables, what contrast_reading
 * keeps at H'0E3A00 and the two bytes of xystitch_breathe come before it. What lies below the gap is the buffer a
 * sewing pattern is loaded into, H'0E0000 to H'0E1800, and nothing checks
 * the length of what goes in; the longest pattern in the V1.47, V2.08 and
 * V3.01 ROMs is 1450 bytes. The comparison cases use H'0E2000 as scratch.
 *
 * `magic' is what says app_init has been here. Until then every hook in this
 * file does nothing. From then until a block begins to arrive the two bytes
 * of it are all that is ever written, besides the tick counting itself up and
 * down again, and the rest is not even set up: the
 * comparison cases run in a machine that has booted, and they hold the rest
 * of the application to the original byte for byte. */
#define XY_LISTENING 0x5859
#define XY_LIVE      0x5941

/* What `stitches' is unpacked with, for x and for y: the two steps before,
 * the last of them first, and eight times what a difference has lately been,
 * more or less. */
struct axis {
    short was[2];
    u16 mean;
};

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
    u8  busy;                     /* some of blk is still to be laid down   */
    u8  roomy;                    /* what the last ack said about room      */
    u8  held;                     /* the screen and the motor are ours too  */
    u8  quit;                     /* the menu box was pressed, or `halt'    */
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
    short x, y;                   /* the last stitch laid down              */
    u8  speed;                    /* percent, of the stitch being sewn      */
    u8  pct;                      /* and of the next one to be laid down    */
    u8  still;                    /* the run is a move without a stitch     */
    u8  jump;                     /* the pair planned is a long jump        */
    u8  tension;                  /* the thread's, put aside for it         */
    u8  starting;                 /* the shaft has not moved yet            */
    u8  key;                      /* the reverse key's walk                 */
    u8  told;                     /* 1 when the foot or a press has been
                                     asked for, 2 when trying again         */
    const char *why;

    volatile u8 drive;            /* the zone given to pedal_scan           */
    u8  sealed;                   /* nothing more goes into the run         */
    u8  pressed;                  /* something was down when it was started */
    u8  refused;                  /* starts that came to nothing            */
    u8  tries;                    /* and of this one                        */
    u8  from;                     /* where the shaft was, when it started   */
    u8  pulses;                   /* on P6 bit 2, for the log               */
    u8  log_at, log_round;        /* the next entry; whether it has wrapped */
    volatile u8 line;             /* for how long P4 bit 5 has been up, in
                                     fours of milliseconds, up to H'FF      */

    u8  loaded;                   /* and the module has it                  */
    u8  moved;                    /* a movexy has had no stitch yet         */
    short to_x, to_y;             /* where to                               */
    short base_x, base_y;         /* where the run is placed                */
    u16 count;                    /* stitches in the run                    */
    u16 at;                       /* stitches sewn                          */
    u16 len;                      /* bytes of it in STITCHES                */
    u16 paces, pace_at;           /* entries in PACES, and the next one     */
    u16 ends, end_at;             /* entries in ENDS, and the next one      */
    u16 taken;                    /* blocks accepted since `start'          */
    u16 finished;                 /* and carried out                        */
    u8  late;                     /* this turn is let go by: see sew_step   */
    u8  saves;                    /* answers the module had to repeat, and
                                     turns let go by, up to H'FF            */
    const char *said;             /* why the last session ended, for --state */
    u8  misses;                   /* turns let go by, one after another     */
    volatile u8 pause;            /* below                                  */
    u8  seek;                     /* below                                  */
    u8  warned;                   /* that the needle is in the way of one   */
    short seek_x, seek_y;         /* where to                               */
    u32 sewn;                     /* stitches since `start' or a `seek'     */

    u8  un_on;                    /* the block coming in is being unpacked  */
    u8  un_n;                     /* stitches of it in UNPACKED             */
    u8  un_at;                    /* where in rx, and what is left of the   */
    u8  un_left, un_bits;         /* byte before that                       */
    u8  un_out;                   /* a stitch in it is outside the hoop     */
    u8  put;                      /* how many of blk's are in the run       */
    u8  top;                      /* the limit the shortest stitch would get */
    short un_fx, un_fy;           /* where the needle was before it         */
    struct axis un[2];            /* as it stands for the block coming in   */
    struct axis packed[2];        /* and after the last one taken           */

    u16 sizes[3];                 /* what KIND_SIZE held before the session */
    u8  shown;                    /* the screen says who has the machine    */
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

/* For each block of the run how many stitches have to be sewn for it to have
 * been carried out, and the run's changes of speed. */
struct pace { u16 at, pct; };

#define ENDS       ((u16 *)0x000E2800UL)
#define ENDS_MAX   1024
#define PACES      ((struct pace *)0x000E2400UL)
#define PACES_MAX  256

/* The needle positions in a block of `stitches', from the hoop's middle. In
 * front of the other two, where the comparison cases have their scratch: they
 * never have a session. */
struct point { short x, y; };

#define UNPACKED   ((struct point *)0x000E2000UL)

typedef char unpacked_fits[255 * sizeof(struct point) <= 0x0400 ? 1 : -1];

typedef char tables_fit[ENDS_MAX * sizeof(u16) == 0x0800 &&
                        PACES_MAX * sizeof(struct pace) == 0x0400 ? 1 : -1];

/* bernina180sendpattern --state reads these. */
typedef char xy_at_pressed[__builtin_offsetof(struct xy, pressed) == 0x3A ? 1 : -1];
typedef char xy_at_count[__builtin_offsetof(struct xy, count) == 0x4C ? 1 : -1];
typedef char xy_at_taken[__builtin_offsetof(struct xy, taken) == 0x5A ? 1 : -1];
typedef char xy_at_saves[__builtin_offsetof(struct xy, saves) == 0x5F ? 1 : -1];
typedef char xy_at_said[__builtin_offsetof(struct xy, said) == 0x60 ? 1 : -1];
typedef char xy_at_log[__builtin_offsetof(struct xy, log_at) == 0x3F ? 1 : -1];

typedef char xy_fits[sizeof(struct xy) <= 0x0400 ? 1 : -1];
typedef char wake_fits[__builtin_offsetof(struct xy, rx) <= 0xFF ? 1 : -1];

/* `pause'. Anything but nought keeps the motor from being started. */
enum { PAUSE_NONE,
       PAUSE_ASKED,                 /* to stop after this stitch            */
       PAUSE_STANDS,                /* and the computer has been told       */
       PAUSE_OVER };                /* to go on, at the next pass           */

/* `seek'. Anything but nought keeps a pause from being over. */
enum { SEEK_NONE,
       SEEK_ASKED,                  /* the run is still to be dropped       */
       SEEK_GOING };                /* and this is the move                 */

enum {
    ST_OFF,
    ST_WAKE, ST_SETTLE, ST_SCREEN, ST_HOME, ST_HOOP, ST_CENTRE, /* start   */
    ST_IDLE,                        /* in session, laying a run down       */
    ST_COLOUR,                      /* the same, waiting for the press that
                                       ends a `stop'                       */
    ST_LOAD,                        /* the run sent down and placed        */
    ST_FOOT,                        /* waiting for the presser foot        */
    ST_DOWN, ST_MOVE,               /* sewing it                           */
    ST_LAST, ST_REST,               /* the needle up, and the shaft still  */
    ST_REFUSED,                     /* the board did not let the motor run */
    ST_OVER,                        /* the module let go of                */
    ST_CLOSE,                       /* leaving                             */
    ST_HELD                         /* paused, with some of the run to sew */
};

/* The machine's own things this works through. */
#define MS            (XY->ms)
#define NEEDLE        REG8(0x00FFFEC0UL)    /* 6,4,5,1,0,2,3,7 in a turn:
                                               up at 4, in the cloth from 1
                                               to 2                        */
#define FOOT_DOWN     (MACHINE_FLAGS & 0x08)
#define KEY_DOWN      (MACHINE_FLAGS & 0x02)
#define PRESSED       (P4DR & 0x20)         /* foot control or reverse key */
#define MOTOR_STILL   (MOTOR_MODE == 0x00 || MOTOR_MODE == 0x05)
#define MODULE_STATE  REG8(0x00114D78UL)
#define SEND          REG8(0x0011F2A1UL)
#define SEND_SUB      REG8(0x0011F2A2UL)
#define MOVE_TIME     REG16(0x0011A662UL)
#define TICKS_DEEP    REG8(0x000E3BFEUL)    /* kept by isr_41              */
#define HELD_UP       REG8(0x000E3BFFUL)    /* HOLDING or a little more    */
#define HOLDING       0x5A
#define STITCHES      0x00104D48UL          /* message 5 sub-code 7's data */
#define STITCHES_END  0x0010C27AUL          /* what pattern_store_clear has */
#define MODULE_SAYS   REG8(0x00114D5CUL)    /* message 8's sub-code        */
#define TENSION       REG8(0x00FFFED1UL)    /* of the upper thread         */

#define KIND_SIZE(i)  REG16(0x00104C96UL + 0x38 * (u32)(i) + 2 * 0x1C)
                             /* the three size tables' entry for kind H'1C */

#define RUN_TAIL      14     /* what run_load puts behind a run            */
#define RUN_BYTES     ((u16)(STITCHES_END - STITCHES - RUN_TAIL))
#define STEP_MAX      120    /* the furthest sewn in one turn, 12.0 mm     */
#define SLOW          0x1E   /* the module state machine's own slow speed  */
#define QUIET         3000   /* ms without a block before a run with no end
                                is sewn as it is                           */
#define HOLD_MS       600    /* a press before it starts the motor; the
                                machine's own sewing wants 500             */
#define HELD          (XY->line >= HOLD_MS / 4)

/* NEW IN V5.07. Milliseconds more, from the needle coming out of the cloth
 * to the hoop being sent off, and from the hoop stopping to the needle going
 * back in. They are read at every stitch, so a change made while sewing
 * counts from the next one. A blank byte reads H'FF, so anything over
 * GUARD_MOST is taken as nought. Fifty each is the most that has been
 * tried: the slowest speed has a limit, and the room it leaves the hoop is
 * not a guess worth making past what has been seen. */
#define GUARD_BEFORE  REG8(0x0057FF96UL)
#define GUARD_AFTER   REG8(0x0057FF97UL)
#define GUARD_MOST    50

/* NEW IN V5.09. The most speed a stitch is given, in percent of what the
 * shortest ones get with the motor setting and `setspeed' as they are; and
 * from how many millimetres on, along x or y, the hoop is moved at half
 * speed. Outside these bounds, a blank byte included, they are as before: no
 * cap, and STEP_MAX. The first is read all the time, the second when a stitch
 * is laid down, which is as it comes from the computer. */
#define SPEED_CAP     REG8(0x0057FF98UL)
#define CAP_LEAST     30
#define HALF_FROM     REG8(0x0057FF99UL)
#define HALF_LEAST    2
#define QUICKEST      10     /* ms the hoop takes for the shortest stitches */

/* ---- the port ----------------------------------------------------------
 * SCR1 is shared with the interrupts, so its bits are moved with the one
 * instruction that cannot be split. */
#define RIE_ON()   __asm__ volatile("bset #6,@0xffffba:8" ::: "cc", "memory")
#define RIE_OFF()  __asm__ volatile("bclr #6,@0xffffba:8" ::: "cc", "memory")
#define TIE_ON()   __asm__ volatile("bset #7,@0xffffba:8" ::: "cc", "memory")
#define TIE_OFF()  __asm__ volatile("bclr #7,@0xffffba:8" ::: "cc", "memory")

static int live(void) { return XY->magic == XY_LIVE; }

/* For contrast_reading: whose sewing it is. NEW IN V5.10. */
int xystitch_session(void) { return live() && XY->session != 0; }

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

    for (n = 2; n < (u8)__builtin_offsetof(struct xy, rx); n++) p[n] = 0x00;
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

/* CRC-16/CCITT-FALSE: H'1021, from H'FFFF, nothing reflected or inverted.
 * The eight steps of a byte at once, which takes half as long. */
static u16 crc16(u16 crc, u8 b)
{
    u8 x = (u8)((u8)(crc >> 8) ^ b);

    x ^= (u8)(x >> 4);
    return (u16)((u16)(crc << 8) ^ ((u16)x << 12) ^ ((u16)x << 5) ^ x);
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

/* Whether the next block can be taken now. Not while anything is being sewn:
 * checking one takes longer than the needle leaves between two waits. */
static u8 room(void)
{
    return (u8)(!XY->busy && !XY->sealed && XY->ends < ENDS_MAX &&
                XY->seek == SEEK_NONE &&
                (XY->state == ST_IDLE || XY->state == ST_COLOUR));
}

/* A received-ack or a completed-ack. The computer has at most one block on
 * its way, so the low byte is enough to say which; of the ones carried out
 * it is told the whole count. */
static void reply_ack(u8 code)
{
    u8 body[4];

    XY->roomy = room();
    body[0] = (u8)(code == RPL_ACK ? XY->taken : XY->finished);
    body[1] = XY->roomy;
    body[2] = (u8)(XY->finished >> 8);
    body[3] = (u8)XY->finished;
    reply(code, body, 4);
}

static void reply_nack(u8 why)
{
    u8 body[2];

    body[0] = why;
    body[1] = (u8)XY->taken;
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

/* ---- a long message to the module ---------------------------------------
 * While one goes out the transmit interrupt is wanted again as soon as it
 * returns, and every millisecond another tick is left on the stack under it:
 * see isr_41. A thread is far longer than the stack would last. So with a
 * few of them there the message waits until they are off it, and two
 * milliseconds more for everything that is not an interrupt. The module gives
 * a message up after 47 ms without a byte; this comes to four or five.
 *
 * From the end of the transmit interrupt, and from that of each tick. The
 * interrupt comes as soon as it is let, so the mask is left up for the tick's
 * own RTE to lower: otherwise that tick would be the first to stay. */
#define TICKS_MOST    6
#define TICKS_FREE    2

/* A byte that comes in the middle of a message makes the receive interrupt
 * stop, wait ten milliseconds and begin the message again. If the module does
 * the same the two can go on for ever, and the ticks of all that waiting are
 * left on the stack. So this end stops after about fifty of them, and
 * whatever it was sending is lost. */
#define TICKS_STORM   48

void xystitch_calm(void)
{
    if (TICKS_DEEP < TICKS_STORM || !live()) return;
    link_send_stop();
    REG8(0x0011F29EUL) = 0x00;
    REG8(0x0011F2B6UL) = 0x00;
}

void xystitch_breathe(void)
{
    if (TICKS_DEEP < TICKS_MOST || !live() || SEND != 0x05 || SEND_SUB != 0x07 ||
        REG8(0x0011F29EUL) != 0x01) return;
    HELD_UP = HOLDING + TICKS_FREE;
    __asm__ volatile("bclr #7,@0xffffb2:8" ::: "cc", "memory");
}

void xystitch_breathed(void)
{
    if (--TICKS_DEEP != 0 || !live() || HELD_UP == 0) return;
    if (HELD_UP != HOLDING) {
        HELD_UP--;
        return;
    }
    __asm__ volatile("orc #0xc0,ccr" ::: "cc", "memory");
    HELD_UP = 0;
    if (REG8(0x0011F29EUL) == 0x01)
        __asm__ volatile("bset #7,@0xffffb2:8" ::: "cc", "memory");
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

/* ---- packed stitches -----------------------------------------------------
 * A step is x and then y. Each is its difference from the step two before it,
 * folded so that it is never negative: 0, -1, 1, -2, 2 are 0 to 4. The low k
 * bits of that are sent as they are, and what is above them as that many ones
 * and a nought, in front. k is how many bits an eighth of `mean' over two
 * takes. Twelve ones, which have no nought behind them, are followed by all
 * sixteen bits. The highest bit of a byte comes first. */
#define MEAN_START    64
#define ONES_MOST     12
#define MEAN_MOST     255       /* no one difference counts for more */
#define STEP_BYTES    8         /* the most one can touch, with its first bit
                                   anywhere in a byte: 2 * 28 bits         */

/* The next `stitches' carries on from nothing. */
static void packed_clear(void)
{
    u8 i;

    for (i = 0; i < 2; i++) {
        XY->packed[i].was[0] = 0;
        XY->packed[i].was[1] = 0;
        XY->packed[i].mean = MEAN_START;
    }
}

/* Both axes. Written out, because a plain assignment is a call of memcpy,
 * and this image has none. */
static void axes_copy(struct axis *to, const struct axis *from)
{
    u8 i;

    for (i = 0; i < 2; i++, to++, from++) {
        to->was[0] = from->was[0];
        to->was[1] = from->was[1];
        to->mean = from->mean;
    }
}

/* Whether there is anywhere to put one. */
static u8 room(void);

/* As much of a `stitches' as has come. Once all of it has, and `whole' says
 * so, it goes to the end. Whatever is in it nothing but UNPACKED and the un_
 * fields are written, for the CRC is not known yet. */
static void unpack(u8 whole)
{
    const u8 *const rx = (const u8 *)XY->rx;
    const u8 have = XY->rx_n;
    u8 at, left, bits, n;
    struct point *to;

    if (!XY->un_on) {
        if (have < 4 || rx[0] != 1 || rx[2] != CMD_STITCHES || !XY->session ||
            !room()) return;
        XY->un_on = 1;
        XY->un_n = 0;
        XY->un_at = 4;
        XY->un_left = 0;
        XY->un_out = 0;
        XY->un_fx = XY->moved ? XY->to_x : XY->x;
        XY->un_fy = XY->moved ? XY->to_y : XY->y;
        axes_copy(XY->un, XY->packed);
    }

    at = XY->un_at;
    left = XY->un_left;
    bits = XY->un_bits;
    n = XY->un_n;
    to = &UNPACKED[n];
    while (n != rx[3] && at <= have && (whole || (u8)(have - at) >= STEP_BYTES)) {
        struct axis *a = XY->un;
        short step[2];
        u8 i;

        for (i = 0; i < 2; i++, a++) {
            u8 ones = 0, k = 0;
            u16 v, m;

            for (m = (u16)(a->mean >> 4); m != 0; m >>= 1) k++;
            for (;;) {
                u8 one;

                if (left == 0) { bits = rx[at++]; left = 8; }
                left--;
                one = (u8)(bits & 0x80);
                bits = (u8)(bits << 1);
                if (!one) break;
                if (++ones == ONES_MOST) { ones = 0; k = 16; break; }
            }
            for (v = ones; k != 0; k--) {
                if (left == 0) { bits = rx[at++]; left = 8; }
                left--;
                v = (u16)(v << 1);
                if (bits & 0x80) v |= 1;
                bits = (u8)(bits << 1);
            }
            m = v > MEAN_MOST ? MEAN_MOST : v;
            a->mean = (u16)(a->mean + m - (a->mean >> 3));
            v = (u16)((v & 1) ? ~(v >> 1) : v >> 1);
            step[i] = (short)(u16)(v + (u16)a->was[1]);
            a->was[1] = a->was[0];
            a->was[0] = step[i];
        }
        to->x = (short)(u16)((u16)(n ? to[-1].x : XY->un_fx) + (u16)step[0]);
        to->y = (short)(u16)((u16)(n ? to[-1].y : XY->un_fy) + (u16)step[1]);
        if (!inside(to->x, XY->hoop_w) || !inside(to->y, XY->hoop_h))
            XY->un_out = 1;
        to++;
        n++;
    }
    XY->un_at = at;
    XY->un_left = left;
    XY->un_bits = bits;
    XY->un_n = n;
}

/* A whole one, its CRC good: what is wrong with it, or nought. */
static u8 unpack_check(u8 n)
{
    if (n < 6 + 1) return (u8)(n == 6 && XY->rx[3] == 0 ? NACK_PARAM : NACK_SHAPE);
    if (XY->rx[3] == 0) return NACK_PARAM;
    /* Refused for its own reason once this comes back. */
    if (!XY->session || !room()) return 0;
    /* From the beginning again if something moved the needle meanwhile. */
    if (XY->un_on && (XY->un_fx != (XY->moved ? XY->to_x : XY->x) ||
                      XY->un_fy != (XY->moved ? XY->to_y : XY->y)))
        XY->un_on = 0;
    unpack(1);
    if (XY->un_n != XY->rx[3] || XY->un_at != (u8)(n - 2) || XY->un_bits != 0)
        return NACK_SHAPE;
    return (u8)(XY->un_out ? NACK_PARAM : 0);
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
        case CMD_START: case CMD_FINISH: case CMD_HALT:
        case CMD_PAUSE: case CMD_RESUME: case CMD_SEEK: case CMD_WHERE:
            if (commands != 1) return NACK_ALONE;
            break;
        case CMD_STITCH: case CMD_MOVEXY: case CMD_SETSPEED: case CMD_STOP:
            break;
        case CMD_STITCHES:              /* as long as the block is */
            return (u8)(commands != 1 ? NACK_ALONE
                                      : unpack_check((u8)(n + 2)));
        default:
            return NACK_COMMAND;
        }
        len = (u8)(1 + (c & 0x0F));     /* the low half counts parameters */
        if ((u16)at + len > n) return NACK_SHAPE;

        if ((c == CMD_MOVEXY || c == CMD_SEEK) && XY->session &&
            (!inside(word_at(p + at + 1), XY->hoop_w) ||
             !inside(word_at(p + at + 3), XY->hoop_h))) return NACK_PARAM;
        if (c == CMD_SETSPEED && p[at + 1] > 100) return NACK_PARAM;
        if (c == CMD_STOP && (p[at + 1] == 0 || p[at + 2] > 99 ||
                              p[at + 1] > p[at + 2])) return NACK_PARAM;
        at = (u8)(at + len);
    }
    return (u8)(at == n ? 0 : NACK_SHAPE);
}

/* ---- laying a run down -------------------------------------------------- */

static void run_clear(void)
{
    XY->count = 0;
    XY->at = 0;
    XY->len = 0;
    XY->paces = 0;
    XY->pace_at = 0;
    XY->still = 0;
    XY->sealed = 0;
    XY->loaded = 0;
}

/* The speed from the next stitch on. Nought if there is no room for it. */
static u8 pace_put(u8 pct)
{
    if (XY->paces == 0 || PACES[XY->paces - 1].at != XY->count) {
        if (XY->paces == PACES_MAX) return 0;
        PACES[XY->paces++].at = XY->count;
    }
    PACES[XY->paces - 1].pct = pct;
    XY->pct = pct;
    return 1;
}

/* The furthest the hoop goes at full speed, in tenths of a millimetre. */
static short full_speed_to(void)
{
    const u8 mm = HALF_FROM;

    return (short)(mm >= HALF_LEAST && mm * 10 < STEP_MAX ? mm * 10 : STEP_MAX);
}

/* A pair put where the last one ends. One further away than can be sewn in a
 * turn, or than the hoop is to go at full speed, is a jump, in the module's own way of writing one: pairs with H'80
 * H'04 in front of them and one without behind, all of it one move. Never
 * with fewer than three in front. Fewer the module may take for a move that
 * can be made without resting the shaft, by its own measure of long. */
static u8 pair_put(short dx, short dy)
{
    const short ax = (short)(dx < 0 ? -dx : dx), ay = (short)(dy < 0 ? -dy : dy);
    const short far = (short)(ax > ay ? ax : ay);
    const u8 jump = (u8)(far > full_speed_to());
    u8 parts = (u8)(far <= STEP_MAX ? 1 : (far + STEP_MAX - 1) / STEP_MAX);
    u32 to = STITCHES + XY->len;

    if (jump && parts < 4) parts = 4;
    if ((u32)XY->len + 4u * parts > RUN_BYTES) return 0;
    XY->len = (u16)(XY->len + 4 * parts - 2);
    if (parts == 1) {                           /* nearly always */
        REG8(to++) = (u8)dx;
        REG8(to) = (u8)dy;
        return 1;
    }
    for (; parts != 0; parts--) {
        const short px = (short)(dx / (short)parts), py = (short)(dy / (short)parts);

        if (parts != 1) { REG8(to++) = 0x80; REG8(to++) = 0x04; }
        REG8(to++) = (u8)px;
        REG8(to++) = (u8)py;
        dx = (short)(dx - px);
        dy = (short)(dy - py);
    }
    return 1;
}

/* One more stitch, or the move of a run that has none. Nought if it does not
 * go in. */
static u8 stitch_put(void)
{
    const short tx = XY->moved ? XY->to_x : XY->x;
    const short ty = XY->moved ? XY->to_y : XY->y;

    if (XY->count == 0) {
        /* Towards nought, so the placement never leaves the hoop. */
        XY->base_x = (short)(tx / 10 * 10);
        XY->base_y = (short)(ty / 10 * 10);
        (void)pace_put(XY->pct);
        if (!pair_put((short)(tx - XY->base_x), (short)(ty - XY->base_y)))
            return 0;
    } else if (!pair_put((short)(tx - XY->x), (short)(ty - XY->y))) {
        return 0;
    }
    XY->count++;
    XY->x = tx;
    XY->y = ty;
    XY->moved = 0;
    return 1;
}

/* [at] stitches of the run are sewn: the blocks that were waiting for no more
 * than that are done with. One ack for all of them. */
static void blocks_done(u16 at)
{
    const u16 was = XY->finished;

    while (XY->end_at < XY->ends && ENDS[XY->end_at] <= at) {
        XY->end_at++;
        XY->finished++;
    }
    if (XY->end_at == XY->ends) XY->end_at = XY->ends = 0;
    if (XY->finished != was) reply_ack(RPL_DONE);
}

/* As much of the block as can be laid down. What cannot stays where it is: a
 * `stop' or a `finish', until everything before it is sewn, or a stitch for
 * which there is no room in this run. */
static void feed(void)
{
    if (!XY->busy || XY->sealed) return;

    while (XY->left != 0) {
        const u8 *p = &XY->blk[XY->pos];
        u8 bytes = 1;

        switch (p[0]) {
        case CMD_SETSPEED:
            if (!pace_put(p[1])) { XY->sealed = 1; return; }
            bytes = 2;
            break;
        case CMD_MOVEXY:
            XY->to_x = word_at(p + 1);
            XY->to_y = word_at(p + 3);
            XY->moved = 1;
            bytes = 5;
            break;
        case CMD_STITCH:
            if (!stitch_put()) { XY->sealed = 1; return; }
            break;
        case CMD_STITCHES:
            /* From where it was left, if the last run had no more room. */
            while (XY->put != p[1]) {
                XY->to_x = UNPACKED[XY->put].x;
                XY->to_y = UNPACKED[XY->put].y;
                XY->moved = 1;
                if (!stitch_put()) { XY->sealed = 1; return; }
                XY->put++;
            }
            break;
        default:
            if (XY->count != 0 || XY->moved) XY->sealed = 1;
            return;
        }
        XY->pos = (u8)(XY->pos + bytes);
        XY->left--;
    }
    XY->busy = 0;
    ENDS[XY->ends++] = (u16)(XY->count + XY->moved);
    if (XY->ends == ENDS_MAX && (XY->count != 0 || XY->moved)) XY->sealed = 1;
}

static const char PAUSED[] = "Paused by the computer";

/* Those that are taken whatever else is going on. They have no number. */
static u8 at_any_time(u8 command)
{
    return (u8)(command == CMD_HALT || command == CMD_PAUSE ||
                command == CMD_RESUME || command == CMD_SEEK ||
                command == CMD_WHERE);
}

/* A block is all here, or as much of it as is coming. */
static void block_take(void)
{
    const u8 n = XY->rx_n;
    const u8 whole = (u8)(!XY->rx_bad && XY->rx_ready);
    u8 why, i;

    /* Not looked at any further while it could not be taken anyway. */
    if (whole && XY->rx[0] != 0 && !at_any_time(XY->rx[2]) &&
        XY->state > ST_COLOUR) {
        reply_nack(NACK_BUSY);
        goto out;
    }
    why = whole ? block_check(n) : NACK_LINE;

    if (why != 0) {
        reply_nack(why);
    } else if (XY->rx[0] == 0) {
        /* No commands: "where have you got to". */
        if (XY->session)
            reply_ack(XY->taken != XY->finished ||
                      (XY->state != ST_OFF && XY->state < ST_IDLE)
                      ? RPL_ACK : RPL_DONE);
    } else if (XY->rx[2] == CMD_HALT && XY->session) {
        /* The abort that comes of it is the answer. */
        if (XY->quit == 0) XY->quit = 2;
    } else if (XY->rx[2] == CMD_PAUSE && XY->session) {
        /* As often as it is sent, so that a lost answer does not matter. */
        if (XY->pause == PAUSE_STANDS) {
            reply_status(STATUS_PAUSED, PAUSED);
        } else {
            XY->pause = PAUSE_ASKED;
            reply_status(STATUS_PAUSING, "Pausing");
        }
    } else if (XY->rx[2] == CMD_RESUME && XY->session) {
        if (XY->pause != PAUSE_NONE) XY->pause = PAUSE_OVER;
        reply_status(STATUS_RESUMED, "Going on");
    } else if (XY->rx[2] == CMD_SEEK && XY->session) {
        /* One after another if need be: only the last counts. */
        if (XY->pause != PAUSE_STANDS && XY->seek == SEEK_NONE) {
            reply_nack(NACK_BUSY);
        } else {
            XY->seek_x = word_at((const u8 *)XY->rx + 3);
            XY->seek_y = word_at((const u8 *)XY->rx + 5);
            XY->seek = SEEK_ASKED;
            XY->warned = 0;
            XY->pause = PAUSE_ASKED;
            reply_status(STATUS_MOVING, "Moving the hoop");
        }
    } else if (XY->rx[2] == CMD_WHERE && XY->session) {
        u8 body[4];

        for (i = 0; i < 4; i++) body[i] = (u8)(XY->sewn >> (24 - 8 * i));
        reply(RPL_WHERE, body, 4);
    } else if (XY->busy || (XY->rx[2] == CMD_START
                            ? XY->state != ST_OFF && (XY->state != ST_IDLE ||
                                                      XY->taken != XY->finished)
                            : XY->session && !room())) {
        reply_nack(NACK_BUSY);
    } else if (SERVICE_MODE_FLAG & 0x80) {
        reply_status(STATUS_ABORT, "The machine is in service mode");
    } else if (XY->rx[2] != CMD_START && !XY->session) {
        reply_status(STATUS_ABORT, "No session: send start first");
    } else if (XY->rx[2] == CMD_START) {
        XY->session = 1;
        contrast_job();
        XY->taken = 0;
        XY->finished = 0;
        XY->ends  = 0;
        XY->end_at = 0;
        XY->busy  = 0;
        XY->quit  = 0;
        XY->pause = PAUSE_NONE;
        XY->seek  = SEEK_NONE;
        XY->sewn  = 0;
        XY->held  = 0;
        XY->drive = 0;
        XY->placed = 0;
        XY->engaged = 0;
        XY->planned = 0;
        XY->moved = 0;
        XY->tries = 0;
        XY->tension = 0;
        XY->woken = 0;
        XY->pct   = 50;
        packed_clear();
        run_clear();
        enter(ST_WAKE);
        reply_ack(RPL_ACK);
    } else {
        if (XY->rx[2] == CMD_STITCHES) {
            axes_copy(XY->packed, XY->un);
            XY->blk[0] = 1;             /* the rest of it is in UNPACKED */
            XY->blk[2] = CMD_STITCHES;
            XY->blk[3] = XY->rx[3];
            XY->put = 0;
        } else {
            packed_clear();
            for (i = 0; i < n; i++) XY->blk[i] = XY->rx[i];
        }
        XY->left = XY->blk[0];
        XY->pos  = 2;
        XY->busy = 1;
        XY->taken++;
        feed();
        reply_ack(RPL_ACK);
    }
out:
    XY->un_on = 0;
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

        if (!XY->rx_ready && !XY->rx_bad) unpack(0);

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

/* What speed_scale makes of the target with [limit] for the limit, in
 * hundredths. Whole numbers: this is worked out at every pass of the motor's
 * service, and with floats the module was at times asked for the next pair
 * too late, at 500 stitches a minute. */
static u32 scaled(u8 limit)
{
    const u32 target = SPEED_TARGET;

    if (SPEED_STATE & 0x02) return target * limit * 100 / 220;
    return (target - 25) * (u32)(limit - 25) * (u32)(SETTING_LIMIT >> 2) /
               (195 * 220 / 100) + 2500;
}

/* NEW IN V5.09. The cap on the sewing speed, on the scale of what speed_scale
 * makes. It is a share of what the shortest stitch would get and never less
 * than what the longest does. H'FF if there is none. */
static u8 speed_cap(void)
{
    const u8 pct = SPEED_CAP;
    u32 most, least;

    if (pct < CAP_LEAST || pct >= 100) return 0xFF;
    if (XY->top <= 25 || SPEED_TARGET <= 25) return 0xFF;
    most = scaled(XY->top) / 100 * pct;
    least = scaled(SLOW);
    if (most < least) most = least;
    return (u8)(most / 100);
}

/* What speed_scale made of it, which at the slow end is less than the machine
 * ever gives the motor in its own embroidery: there the limit itself is the
 * target, and it is never under SLOW. Only to get the shaft going: on the
 * last stitch of a run it would coast past the top. */
u8 xystitch_floor(u8 target)
{
    const u8 cap = speed_cap();

    if (target > cap) target = cap;
    return (u8)((XY->at == 0 || XY->starting) &&
                target != 0x00 && target < SLOW ? SLOW : target);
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
    XY->starting = 1;
    XY->from = NEEDLE;
    SPEED_FLAGS &= (u8)~0x40;
    SPEED_LIMIT = SLOW;
    XY->drive = 0x04;
    motor_pass();
}

/* Stopped where it stands, with the needle up already: what
 * main_motor_service does to a motor it takes to be stalled. The ordinary
 * stop goes looking for the top, which from the top is a whole turn. */
static void motor_drop(void)
{
    XY->drive = 0x00;
    XY->starting = 0;
    PEDAL_MODE = 0x00;
    if (MOTOR_STILL) return;
    P4DR |= 0x01;
    motor_brake_pulse();
    MOTOR_MODE = 0x04;
    motor_pass();
}

static void motor_stop(void)
{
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
    REG8(0x0011F2B5UL) = 0;     /* this end's count of repeats: say_again */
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

/* The line, if it is only busy for a moment: the module speaks up by itself
 * now and then. */
static u8 line_soon(void)
{
    u8 n;

    for (n = 0; n < 6; n++) {
        if (line_clear()) return 1;
        link_delay(0x0001);
    }
    return line_clear();
}

static void saved(void)
{
    if (XY->saves != 0xFF) XY->saves++;
}

/* For an answer that stopped half way: the module made to send it again. It
 * must not be asked again instead: each time it is, it goes on to the next
 * pair.
 *
 * What the link has for this is H'FF, the answer to a bad checksum, and the
 * receive interrupt sends that by itself when it has a checksum to find bad.
 * But the module counts those, never sets the count back when one was
 * enough, and on every fifth gives its message up without sending it. It is
 * left in the middle of sending, where it takes no notice of H'FF, H'AA or
 * nought. Any other byte makes it begin the message again; and while it is
 * still waiting to hear whether the message came, this one, with a single bit
 * up, is as good as H'FF.
 *
 * The receiver is put back to the start of a message, and the frame timer is
 * stopped, or link_timeout would end the second attempt for the first. */
#define SAY_AGAIN 0x01

static void say_again(void)
{
    u8 ccr;

    __asm__ volatile("stc ccr,%X0\n\torc #0xc0,ccr" : "=r"(ccr) :: "cc", "memory");
    REG8(0x00FFFF60UL) &= (u8)~0x02;
    REG16(0x00FFFF72UL) = 0x0000;
    REG8(0x00FFFF71UL) &= 0xF8;
    MOVE_TIME = 0x1FFF;             /* half of one may be there already */
    REG16(0x0011F2BEUL) = 0x0000;
    REG8(0x0011F2BCUL) = 0x00;
    REG8(0x0011F2B9UL) = 0x00;
    REG8(0x0011F2B6UL) = 0x00;
    REG8(0x0011F2B3UL) = SAY_AGAIN;
    REG8(0x0011F29EUL) = 0x08;
    link_send_start();
    __asm__ volatile("ldc %X0,ccr" :: "r"(ccr) : "cc", "memory");
    saved();
}

/* The next pair planned. The answer is message 8, with how long the move
 * will take and, as its sub-code, what kind it is: four is a long jump.
 * H'1FFF is what is left there if none came.
 *
 * The answer is five bytes at H'AE microseconds each, and the receive
 * interrupt is at times nearly that late. When it is later, a byte is lost,
 * and the error interrupt counts it as if it had come: what is stored is then
 * the wrong byte, or only half the time. V5.03 took any time that was not
 * H'1FFF for an answer. On the machine it read H'0000 and found the line
 * still held when the needle came up, and the job was over. So the message
 * has to have ended well, its checksum with it. */
static u8 answered(void)
{
    return (u8)(line_clear() && MOVE_TIME != 0x1FFF);
}

static u8 plan(void)
{
    u8 tries, quiet;
    u16 at;

    if (!line_soon()) return 0;
    MOVE_TIME = 0x1FFF;
    ask(0x0011A616UL, 0x01);
    link_delay(0x0008);
    for (tries = 0; !answered(); tries++) {
        if (tries == 5) return 0;
        /* It begins again ten milliseconds after it is told to. In the
         * middle of a message four without a byte are enough. */
        at = REG16(0x0011F2BEUL);
        quiet = 0;
        while (quiet < (REG8(0x0011F2B6UL) != 0 && at != 0 ? 4 : 16)) {
            link_delay(0x0001);
            if (answered()) break;
            quiet++;
            if (REG16(0x0011F2BEUL) != at) {
                at = REG16(0x0011F2BEUL);
                quiet = 0;
            }
        }
        if (answered()) break;
        say_again();
    }
    /* A frame timer that ran out before the answer was repeated is no news. */
    REG8(0x00FFFF71UL) &= 0xF8;
    XY->planned = 1;
    XY->jump = (u8)(MODULE_SAYS == 0x04);
    return 1;
}

static u8 move_now(void)
{
    if (!line_soon()) return 0;
    XY->takes = MOVE_TIME;
    ask(0x0011A616UL, 0x02);
    XY->gone = MS;
    XY->planned = 0;
    return 1;
}

/* One of the guard times, in milliseconds. */
static u16 guard(u8 v)
{
    return (u16)(v > GUARD_MOST ? 0 : v);
}

/* How fast the shaft may turn for a move of [takes] ms: module_state_0D's
 * sum, which gives a turn in milliseconds as 2.1 times the move and H'33
 * over, and the limit as 15000 over that.
 *
 * One thing is added. A turn is never let be shorter than 8/3 of the move
 * and the message that starts it. That was put in when the needle was taken
 * to go in 3/8 of a turn after the hoop is sent off; a real machine's log has
 * it nearer 5/8, so it is more than is needed and costs some speed. It has
 * been left, because it is what that machine has sewn well with.
 *
 * Since V5.07 the two guard times are added to the move for this, so the
 * turn is longer by 8/3 of them: the same share of it is left for the hoop
 * as before, and the guard times are on top.
 */
static u8 limit_for(u16 takes)
{
    const float base = (float)(u32)REG8(0x00114DBFUL);
    const float ms = (float)(u32)takes;
    float v;

    if (takes == 0x01FF) return SLOW;
    if (REG8(0x0057FF80UL) < 0xB4)
        v = (float)(long)(short)(u16)((u16)REG8(0x00114DBEUL) + 3) / 10.0f
              * ms + base + -5.0f;
    else
        v = (float)(u32)REG8(0x00114DBEUL) / 10.0f * ms + base;
    v = 60.0f / (v / 1000.0f * 4.0f);
    if (!((float)(u32)REG8(0x00114DC0UL) >= v))
        v = (float)(u32)REG8(0x00114DC0UL);
    {
        const u16 turn = (u16)(((u32)takes + 26 + guard(GUARD_BEFORE) +
                                guard(GUARD_AFTER)) * 8 / 3);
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

/* "Under external control" and "via the xystitch protocol", in the coding
 * bitmap_draw reads. The machine has no font with all the letters in it: its
 * messages are pictures, and the letters here are cut out of those. */
#define NOTICE_W 0x00C6
#define NOTICE_H 0x002A

static const u8 NOTICE[] = {
    0x00,0xC5,0x00,0x29,0x1C,0x0B,0x1C,0x0B,0x48,0x0B,0xFC,0x64,0x0B,0xF0,
    0x0B,0x3C,0x0B,0x1C,0x0B,0x48,0x0B,0xB4,0x0B,0xA4,0x0B,0x98,0x0B,0x50,
    0x0B,0x3C,0x0B,0x1C,0x0B,0x48,0x0B,0xB4,0x0B,0xA4,0x0B,0x98,0x0B,0x50,
    0x0B,0x3C,0x0B,0x1C,0x0B,0x48,0x0B,0xB4,0x0B,0xA4,0x0B,0x98,0x0B,0x50,
    0x0B,0x3C,0x0B,0x1C,0x0B,0x04,0x0B,0x04,0x13,0x14,0x13,0x04,0x0B,0x10,
    0x17,0x10,0x0B,0x04,0x0B,0x20,0x17,0x0C,0x0B,0x14,0x0B,0x04,0x17,0x0C,
    0x17,0x10,0x0B,0x04,0x0B,0x04,0x0B,0x04,0x13,0x14,0x17,0x10,0x0B,0x20,
    0x13,0x18,0x17,0x10,0x0B,0x04,0x13,0x0C,0x17,0x04,0x0B,0x04,0x0B,0x0C,
    0x17,0x10,0x0B,0x3C,0x0B,0x1C,0x0B,0x04,0x23,0x0C,0x23,0x0C,0x1F,0x0C,
    0x17,0x1C,0x1F,0x0C,0x0B,0x0C,0x0B,0x08,0x17,0x08,0x1F,0x0C,0x17,0x04,
    0x23,0x08,0x23,0x0C,0x0B,0x1C,0x1B,0x10,0x1F,0x0C,0x23,0x08,0x17,0x04,
    0x17,0x08,0x1F,0x0C,0x0B,0x3C,0x0B,0x1C,0x0B,0x04,0x0F,0x0C,0x0B,0x08,
    0x0F,0x0C,0x0F,0x08,0x0F,0x0C,0x0B,0x0C,0x0F,0x20,0x0F,0x0C,0x0B,0x10,
    0x0B,0x04,0x0B,0x10,0x0B,0x0C,0x0F,0x0C,0x0B,0x0C,0x0F,0x0C,0x0F,0x0C,
    0x0B,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x18,0x0F,0x08,0x0F,0x08,0x0F,0x0C,
    0x0F,0x08,0x0F,0x0C,0x0B,0x0C,0x0B,0x0C,0x0F,0x0C,0x0F,0x0C,0x0F,0x08,
    0x0B,0x3C,0x0B,0x1C,0x0B,0x04,0x0B,0x10,0x0B,0x08,0x0B,0x14,0x0B,0x08,
    0x0B,0x14,0x0B,0x08,0x0B,0x24,0x0B,0x14,0x0B,0x0C,0x0B,0x04,0x0B,0x10,
    0x0B,0x0C,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x10,0x0B,0x18,0x13,0x0C,
    0x0B,0x18,0x0B,0x20,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x0C,
    0x0B,0x10,0x0B,0x14,0x0B,0x08,0x0B,0x3C,0x0B,0x1C,0x0B,0x04,0x0B,0x10,
    0x0B,0x08,0x0B,0x14,0x0B,0x08,0x27,0x08,0x0B,0x24,0x27,0x10,0x0F,0x14,
    0x0B,0x0C,0x27,0x08,0x0B,0x10,0x0B,0x10,0x0B,0x0C,0x1F,0x0C,0x0B,0x18,
    0x0B,0x20,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x0C,0x0B,0x10,
    0x0B,0x14,0x0B,0x08,0x0B,0x3C,0x0B,0x1C,0x0B,0x04,0x0B,0x10,0x0B,0x08,
    0x0B,0x14,0x0B,0x08,0x27,0x08,0x0B,0x24,0x27,0x10,0x0F,0x14,0x0B,0x0C,
    0x27,0x08,0x0B,0x10,0x0B,0x10,0x0B,0x08,0x13,0x08,0x0B,0x0C,0x0B,0x18,
    0x0B,0x20,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x0C,0x0B,0x10,
    0x0B,0x14,0x0B,0x08,0x0B,0x40,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x08,
    0x0B,0x14,0x0B,0x08,0x0B,0x24,0x0B,0x24,0x0B,0x28,0x0B,0x04,0x0B,0x10,
    0x0B,0x0C,0x0B,0x24,0x0B,0x10,0x0B,0x10,0x0B,0x08,0x0B,0x10,0x0B,0x0C,
    0x0B,0x18,0x0B,0x20,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x0C,
    0x0B,0x10,0x0B,0x14,0x0B,0x08,0x0B,0x40,0x0F,0x0C,0x0F,0x08,0x0B,0x10,
    0x0B,0x08,0x0F,0x0C,0x0F,0x08,0x0F,0x10,0x0B,0x08,0x0B,0x24,0x0F,0x10,
    0x0B,0x0C,0x0B,0x04,0x0B,0x10,0x0B,0x0C,0x0F,0x10,0x0B,0x08,0x0B,0x10,
    0x0B,0x10,0x0B,0x08,0x0B,0x0C,0x0F,0x0C,0x0B,0x18,0x0F,0x08,0x0F,0x08,
    0x0F,0x0C,0x0F,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x0C,0x0B,0x10,0x0F,0x0C,
    0x0F,0x08,0x0B,0x44,0x1F,0x0C,0x0B,0x10,0x0B,0x0C,0x23,0x0C,0x1F,0x0C,
    0x0B,0x28,0x1F,0x0C,0x0B,0x0C,0x0B,0x0C,0x13,0x08,0x1F,0x0C,0x0B,0x10,
    0x0B,0x10,0x0B,0x08,0x23,0x0C,0x0B,0x1C,0x1B,0x10,0x1F,0x0C,0x0B,0x10,
    0x0B,0x0C,0x13,0x04,0x0B,0x14,0x1F,0x0C,0x0B,0x4C,0x0F,0x14,0x0B,0x10,
    0x0B,0x10,0x13,0x04,0x0B,0x10,0x17,0x10,0x0B,0x2C,0x17,0x0C,0x0B,0x14,
    0x0B,0x0C,0x0F,0x0C,0x17,0x10,0x0B,0x10,0x0B,0x10,0x0B,0x0C,0x13,0x08,
    0x0B,0x08,0x0B,0x20,0x13,0x18,0x17,0x10,0x0B,0x10,0x0B,0x10,0x0F,0x04,
    0x0B,0x18,0x17,0x10,0x0B,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,
    0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,
    0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xFC,0xB4,0x0B,0x5C,0x0B,0xEC,0x0B,
    0x48,0x0B,0xFC,0x38,0x0B,0x2C,0x0B,0x48,0x0B,0x0C,0x0B,0xD8,0x0B,0x0C,
    0x0B,0x0C,0x0B,0x34,0x0B,0xA0,0x0B,0x8C,0x0B,0x7C,0x0B,0x0C,0x0B,0xD8,
    0x0B,0x20,0x0B,0x34,0x0B,0xA0,0x0B,0x8C,0x0B,0x7C,0x0B,0x0C,0x0B,0xD8,
    0x0B,0x20,0x0B,0x34,0x0B,0xA0,0x0B,0x8C,0x0B,0x04,0x0B,0x14,0x0B,0x04,
    0x0B,0x10,0x17,0x20,0x17,0x04,0x0B,0x04,0x13,0x14,0x17,0x20,0x0B,0x14,
    0x0B,0x04,0x0B,0x14,0x0B,0x08,0x17,0x10,0x17,0x04,0x0B,0x08,0x17,0x0C,
    0x13,0x10,0x0B,0x04,0x13,0x1C,0x0B,0x04,0x13,0x10,0x0B,0x04,0x0B,0x0C,
    0x17,0x0C,0x17,0x0C,0x17,0x18,0x13,0x18,0x17,0x10,0x0B,0x04,0x0B,0x14,
    0x0B,0x04,0x0B,0x08,0x23,0x1C,0x17,0x04,0x23,0x0C,0x1F,0x20,0x0B,0x0C,
    0x0B,0x08,0x0B,0x14,0x0B,0x04,0x1F,0x0C,0x17,0x04,0x0B,0x08,0x17,0x08,
    0x1B,0x0C,0x23,0x18,0x23,0x0C,0x17,0x08,0x1F,0x08,0x17,0x08,0x1F,0x10,
    0x1B,0x10,0x1F,0x0C,0x0B,0x08,0x0B,0x0C,0x0B,0x08,0x0B,0x08,0x0B,0x10,
    0x0B,0x20,0x0B,0x0C,0x0F,0x0C,0x0B,0x08,0x0F,0x0C,0x0B,0x24,0x0B,0x04,
    0x0B,0x10,0x0B,0x0C,0x0B,0x08,0x0B,0x10,0x0B,0x0C,0x0B,0x0C,0x0B,0x0C,
    0x0B,0x0C,0x0F,0x08,0x0F,0x08,0x0F,0x0C,0x0B,0x18,0x0F,0x0C,0x0F,0x08,
    0x0F,0x0C,0x0F,0x0C,0x0F,0x08,0x0B,0x0C,0x0F,0x0C,0x0F,0x08,0x0F,0x08,
    0x0F,0x08,0x0F,0x0C,0x0F,0x08,0x0B,0x08,0x0B,0x0C,0x0B,0x08,0x0B,0x18,
    0x13,0x20,0x0B,0x0C,0x0B,0x10,0x0B,0x08,0x0B,0x14,0x0B,0x20,0x0B,0x04,
    0x0B,0x10,0x0B,0x0C,0x0B,0x08,0x0F,0x20,0x0B,0x0C,0x0B,0x0C,0x0B,0x0C,
    0x0B,0x20,0x0B,0x10,0x0B,0x18,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x14,
    0x0B,0x08,0x0B,0x0C,0x0B,0x14,0x0B,0x08,0x0B,0x20,0x0B,0x14,0x0B,0x08,
    0x0B,0x08,0x0B,0x0C,0x0B,0x08,0x0B,0x0C,0x1F,0x20,0x0B,0x0C,0x0B,0x10,
    0x0B,0x08,0x27,0x24,0x0F,0x18,0x0B,0x08,0x0B,0x0C,0x13,0x18,0x0B,0x0C,
    0x0B,0x0C,0x0B,0x0C,0x0B,0x20,0x0B,0x10,0x0B,0x18,0x0B,0x14,0x0B,0x08,
    0x0B,0x10,0x0B,0x14,0x0B,0x08,0x0B,0x0C,0x0B,0x14,0x0B,0x08,0x0B,0x20,
    0x0B,0x14,0x0B,0x08,0x0B,0x0C,0x0B,0x04,0x0B,0x0C,0x0B,0x08,0x13,0x08,
    0x0B,0x20,0x0B,0x0C,0x0B,0x10,0x0B,0x08,0x27,0x24,0x0F,0x18,0x0B,0x04,
    0x0B,0x18,0x13,0x10,0x0B,0x0C,0x0B,0x0C,0x0B,0x0C,0x0B,0x20,0x0B,0x10,
    0x0B,0x18,0x0B,0x14,0x0B,0x08,0x0B,0x10,0x0B,0x14,0x0B,0x08,0x0B,0x0C,
    0x0B,0x14,0x0B,0x08,0x0B,0x20,0x0B,0x14,0x0B,0x08,0x0B,0x0C,0x0B,0x04,
    0x0B,0x0C,0x0B,0x08,0x0B,0x10,0x0B,0x20,0x0B,0x0C,0x0B,0x10,0x0B,0x08,
    0x0B,0x3C,0x0B,0x04,0x0B,0x18,0x13,0x20,0x0F,0x0C,0x0B,0x0C,0x0B,0x0C,
    0x0B,0x0C,0x0B,0x20,0x0B,0x10,0x0B,0x18,0x0B,0x14,0x0B,0x08,0x0B,0x10,
    0x0B,0x14,0x0B,0x08,0x0B,0x0C,0x0B,0x14,0x0B,0x08,0x0B,0x20,0x0B,0x14,
    0x0B,0x08,0x0B,0x10,0x0F,0x10,0x0B,0x08,0x0B,0x0C,0x0F,0x20,0x0B,0x0C,
    0x0B,0x10,0x0B,0x08,0x0F,0x10,0x0B,0x20,0x0B,0x04,0x0B,0x18,0x13,0x0C,
    0x0B,0x10,0x0B,0x0C,0x0B,0x0C,0x0B,0x0C,0x0B,0x0C,0x0F,0x08,0x0F,0x08,
    0x0B,0x10,0x0B,0x18,0x0F,0x0C,0x0B,0x0C,0x0B,0x10,0x0F,0x0C,0x0F,0x08,
    0x0B,0x0C,0x0F,0x0C,0x0F,0x08,0x0F,0x08,0x0F,0x08,0x0F,0x0C,0x0F,0x08,
    0x0B,0x10,0x0F,0x10,0x0B,0x08,0x23,0x20,0x13,0x04,0x0B,0x10,0x0B,0x0C,
    0x1F,0x20,0x0B,0x0C,0x0B,0x18,0x0B,0x14,0x1F,0x0C,0x13,0x04,0x0B,0x0C,
    0x13,0x08,0x1B,0x0C,0x0B,0x10,0x0B,0x18,0x23,0x0C,0x0B,0x14,0x1F,0x0C,
    0x13,0x08,0x1F,0x10,0x1B,0x10,0x1F,0x0C,0x0B,0x14,0x07,0x14,0x0B,0x0C,
    0x13,0x08,0x0B,0x20,0x0F,0x04,0x0B,0x10,0x0B,0x10,0x17,0x20,0x0B,0x14,
    0x0B,0x14,0x0B,0x18,0x17,0x14,0x0F,0x04,0x0B,0x10,0x0F,0x0C,0x13,0x10,
    0x0B,0x10,0x0B,0x18,0x0B,0x04,0x13,0x10,0x0B,0x18,0x17,0x14,0x0F,0x0C,
    0x17,0x18,0x13,0x18,0x17,0x10,0x0B,0xFC,0x30,0x0B,0xD8,0x0B,0xFC,0xFC,
    0x34,0x0B,0xDC,0x0B,0xFC,0xFC,0x2C,0x13,0xDC,0x0B,0xFC,0xFC,0x2C,0x0F,
    0xE0,0x0B,0xFC,0x0C,0xFC
};

/* The sewing panel just laid out, made over for a session. Screen H'23's body
 * calls this, so the panel comes out right whenever it is drawn again. */
void xystitch_screen(void)
{
    if (!xystitch_active()) return;

    /* The size arrows in the margin, the two arrows beside the colour, and
     * then the canvas with the buttons to the right of it. */
    draw_rect(0x0000, 0x00A0, 0x0023, 0x00EF, LCD_FRAME_A, 0x00, 0x01);
    draw_rect(0x009C, 0x0005, 0x00BE, 0x0027, LCD_FRAME_A, 0x02, 0x01);
    draw_rect(0x0118, 0x0005, 0x013A, 0x0027, LCD_FRAME_A, 0x02, 0x01);
    draw_rect(0x0026, 0x002C, 0x013A, 0x00EA, LCD_FRAME_A, 0x00, 0x01);
    bitmap_draw(0x00B0 - NOTICE_W / 2, 0x0088 - NOTICE_H / 2,
                0x00B0 - NOTICE_W / 2 + NOTICE_W - 1,
                0x0088 - NOTICE_H / 2 + NOTICE_H - 1, NOTICE, LCD_FRAME_A);
    XY->shown = 1;
}

/* ---- the work ---------------------------------------------------------- */

/* `start' carried out. */
static void started(void)
{
    u8 body[6];

    body[0] = 0x00;
    body[1] = XY->hoop;
    body[2] = (u8)(XY->hoop_w >> 8);
    body[3] = (u8)XY->hoop_w;
    body[4] = (u8)(XY->hoop_h >> 8);
    body[5] = (u8)XY->hoop_h;
    reply(RPL_DONE, body, 6);
    XY->roomy = 1;
    enter(ST_IDLE);
}

static void jump_hold(void);

/* The session ended by this side. The motor is let run down first, so the
 * computer hears about it once nothing is moving. */
static void abort_with(const char *why)
{
    motor_stop();
    jump_hold();
    XY->why = why;
    XY->said = why;
    enter(ST_CLOSE);
}

static const char NO_ANSWER[] = "The embroidery module stopped answering";
static const char NO_MODULE[] = "The embroidery module is not attached";

/* The run on its way to the module, which then has all of it. */
static void run_load(void)
{
    u32 to = STITCHES + XY->len;
    u8 n;

    /* The module looks four pairs ahead and crawls when it can see the end.
     * The end of a run may not be the end of a design, so it is kept out of
     * sight behind pairs that are never reached; slowing for the last
     * stitch is done from here. */
    for (n = 0; n < 6; n++) {
        REG8(to++) = 0x00;
        REG8(to++) = 0x00;
    }
    REG8(to++) = 0x80;
    REG8(to++) = 0x81;
    REG32(0x0011F53AUL) = to - STITCHES;
    SEND = 0x05;
    SEND_SUB = 0x07;
    REG8(0x0011F2B2UL) = 0x00;
    link_send_start();
    XY->loaded = 1;
    XY->since = MS;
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
        started();
        return 1;
    }
}

/* A run taken from where it was laid down to where the shaft can turn: 30,000
 * bytes are some twelve seconds on the link. */
static void load_step(void)
{
    if (XY->step < 4 ? !module_link_quiet() : !line_clear()) {
        if (waited() > 30000u) abort_with(NO_ANSWER);
        return;
    }
    XY->since = MS;
    switch (XY->step) {
    case 0:
        if (!XY->loaded) run_load();
        break;
    case 1:
        place_send(XY->base_x, XY->base_y);
        break;
    case 2:
        ask(0x0011A614UL, 0x02);
        break;
    case 3:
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

/* NEW IN V5.07. The needle is out of the cloth: the guard time before the
 * hoop is sent off, with the motor looked after meanwhile. The shaft goes on
 * turning, and limit_for has left room for it. */
static void guard_before(void)
{
    const u16 from = MS;
    const u16 wait = guard(GUARD_BEFORE);

    while ((u16)(MS - from) < wait) {
        link_delay(0x0001);
        if (REG16(0x00114DE2UL) >= 0x000A) service_tick();
    }
}

static void ask_for(const char *what)
{
    XY->told = 1;
    message_beep(0x0006);
    reply_status(STATUS_WAITING, what);
}

/* The speed for the stitch about to be sewn. */
static void pace_take(void)
{
    while (XY->pace_at < XY->paces && PACES[XY->pace_at].at <= XY->at)
        XY->speed = (u8)PACES[XY->pace_at++].pct;
}

/* The hoop is in place, and the motor is started on a press. `key' is nought
 * until whatever is pressed has been let go: a button held while the foot
 * comes down does not count. */
static void foot_step(void)
{
    if (XY->pause != PAUSE_NONE) return;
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
    if (!PRESSED) {
        XY->key = 1;
        MACHINE_FLAGS |= 0x20;
        if (XY->told != 1)
            ask_for("Hold the reverse button until it sews");
        return;
    }
    if (XY->told == 0) XY->key = 1;
    if (XY->key == 0) return;
    /* The thread is held before the motor is started and not after: P4 bit 1
     * is the pin that was up each time the board did not let it run on. */
    MACHINE_FLAGS &= (u8)~0x20;
    if (!HELD || !MOTOR_STILL || (P4DR & 0x02)) return;
    pace_take();
    XY->top = limit_for(QUICKEST);
    motor_start();
    XY->told = 0;
    enter(ST_DOWN);
}

/* The shaft has not moved since it was started, or since it was let turn
 * again after a long jump. While something is pressed the start is made
 * again, from the beginning, and again. With nothing pressed a press is
 * asked for. Nought while there is time. */
static u8 start_failed(void)
{
    if (!XY->starting) return 0;
    if (NEEDLE != XY->from) { XY->starting = 0; XY->tries = 0; return 0; }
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

/* The upper thread let run, as state H'0D does for a long jump, and held
 * again. */
static void jump_slack(void)
{
    if (XY->tension == 0) XY->tension = TENSION;
    TENSION = 0x28;
}

static void jump_hold(void)
{
    if (XY->tension != 0) TENSION = XY->tension;
    XY->tension = 0;
}

/* States H'10 and H'11: the needle kept up, and the thread let go, until a
 * hoop on its way over a long jump is there. They wait for the whole of the
 * move over again, which was begun at H'03; this counts from there. The guard
 * time after the move is waited out as well, since V5.07.
 *
 * Until V5.09 it was 80 ms less, for the time the shaft takes from the top to
 * the cloth. The needle was late enough for that, but the thread is held
 * again here too, and the hoop had 45 ms to go with a V1 module and 70 with a
 * V3: the end of every long jump was pulled against the thread. */
static void jump_rest(void)
{
    const u16 after = guard(GUARD_AFTER);
    const u16 need = (u16)(XY->takes + 26 + after);

    if (!needle_wait(0x04, 1)) return;
    if ((u16)(MS - XY->gone) < need) {
        SPEED_LIMIT = 0x00;
        motor_pass();
        while ((u16)(MS - XY->gone) < need) link_delay(0x0001);
        SPEED_LIMIT = SLOW;
        XY->pressed = (u8)(PRESSED != 0);
        XY->from = NEEDLE;
        XY->starting = 1;
        jump_hold();
        motor_pass();
    }
    jump_hold();
}

/* The shaft turning. One pair is already under the needle when it starts;
 * each turn plans the next as the needle goes down and moves as it comes
 * clear, the two places module_state_0D and 0E do it; for a long jump, 0D
 * and 0F. */
/* The module could not be told to move in time. The hoop stands, so the needle
 * can go down where it was, and the stitch is made on the next turn. */
enum { LATE_DOWN = 1,       /* waiting for the needle to be down again       */
       LATE_UP,             /* or to have been up                            */
       LATE_AGAIN };        /* and the stitch counted already                */

static void turn_let_go(u8 how)
{
    XY->late = how;
    saved();
    if (++XY->misses > 5) abort_with(NO_ANSWER);
}

static void sew_step(void)
{
    u8 saves;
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
        if (XY->late == LATE_UP) {          /* the same hole once more */
            if (code == 0x05 || code == 0x01 || code == 0x02) return;
            XY->late = LATE_AGAIN;
        }
        if (code != 0x05 && code != 0x01 && code != 0x02) return;

        if (XY->late == LATE_AGAIN) {
            XY->late = 0;
        } else {
            XY->sewn++;
            if (++XY->at >= XY->count) { enter(ST_LAST); return; }
        }
        /* Before the next pair is planned, so that there is none to make. */
        if (XY->pause != PAUSE_NONE) { enter(ST_LAST); return; }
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
        if (!line_soon()) { turn_let_go(LATE_UP); return; }
        saves = XY->saves;
        if (!plan()) { abort_with(NO_ANSWER); return; }
        /* A repeated answer may have come too late for this turn. */
        if (saves != XY->saves && (NEEDLE > 0x02 && NEEDLE != 0x05))
            turn_let_go(LATE_DOWN);
        else if (XY->jump)
            jump_slack();
        pace_take();
        SPEED_LIMIT = (XY->jump || XY->at + 1 >= XY->count)
                      ? SLOW : limit_for(MOVE_TIME);
        enter(ST_MOVE);
    }

    /* The bottom of the stroke is when the rest of the machine gets its
     * turn, the touch screen with the menu box on it above all. From there
     * on the loop is kept, because the needle coming clear is not to be
     * missed. module_state_0E lets go in the same place. */
    if (XY->late == LATE_DOWN) {
        if (NEEDLE > 0x02) {
            if (waited() > 6000) abort_with("The motor did not turn");
            return;
        }
        XY->late = 0;
        if (XY->jump) jump_slack();
    }
    if (NEEDLE <= 0x02) {
        blocks_done(XY->at);
        if (waited() > 6000) abort_with("The motor did not turn");
        return;
    }

    if (!needle_wait(want, 1)) return;
    guard_before();
    if (!move_now()) { turn_let_go(LATE_DOWN); return; }
    XY->misses = 0;
    if (XY->jump) {
        jump_rest();
        if (XY->state != ST_MOVE) return;
    }
    enter(ST_DOWN);
}

/* The last stitch is in, or the last before a pause: up to the top and stopped
 * there. The shaft runs on a little with the speed gone; should it run as far
 * as the cloth, it is taken round once more. */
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
    motor_drop();
    if (XY->at < XY->count) {
        blocks_done(XY->at);
        enter(ST_HELD);
    } else {
        enter(ST_OVER);
    }
}

/* Paused in a run. When it is over the hoop goes to the next stitch, with the
 * thread let go as for the first one of a run, and is given the time it wants:
 * somebody may be holding the button already. */
static void held_step(void)
{
    if (XY->step == 0) {
        if (XY->pause != PAUSE_NONE || !line_clear()) {
            if (XY->pause != PAUSE_NONE) XY->since = MS;
            else if (waited() > 1000) abort_with(NO_ANSWER);
            return;
        }
        MACHINE_FLAGS |= 0x20;
        if (!plan() || !move_now()) { abort_with(NO_ANSWER); return; }
        XY->step = 1;
    } else if (line_clear() && (u16)(MS - XY->gone) > (u16)(XY->takes + 26)) {
        XY->told = 0;
        XY->key = 0;
        enter(ST_FOOT);
    } else if ((u16)(MS - XY->gone) > 3000) {
        abort_with(NO_ANSWER);
    }
}

/* What is sewn is done with, and what could not go in with it begins the
 * next run. Blocks left over are waiting for a move that had no stitch. */
static void run_done(void)
{
    const u16 sewn = XY->count;
    u16 i;

    run_over();
    run_clear();
    enter(ST_IDLE);
    for (i = XY->end_at; i < XY->ends; i++)
        ENDS[i] = (u16)(ENDS[i] <= sewn ? 0 : 1);
    blocks_done(0);
}

static void ask_colour(void)
{
    XY->key = 0;
    message_beep(0x0008);
    reply_status(STATUS_WAITING,
                 "Change the thread, then hold the reverse button until it sews");
}

/* On the press and not on the letting go. The hoop goes to the first stitch
 * while the button is still down, and foot_step starts the motor. */
static void colour_step(void)
{
    feed();
    if (XY->pause != PAUSE_NONE) {
        XY->key = 0;
    } else if (!KEY_DOWN) {
        XY->key = 1;
        XY->since = MS;
    } else if (XY->key == 1 && waited() > 50) {
        enter(ST_IDLE);
        return;
    }
    /* The time is put to use: the thread about to be sewn goes down to the
     * module. Nothing moves for that. */
    if (XY->sealed && XY->count != 0 && !XY->loaded && module_link_quiet())
        run_load();
}

/* Nothing on its way. What has come is laid down, and once there is something
 * that has to wait for it, or the computer has gone quiet, it is sewn. */
static void idle_step(void)
{
    feed();
    if (XY->pause != PAUSE_NONE) return;
    if (XY->count == 0 && !XY->moved) {
        blocks_done(0);
        if (!XY->busy) return;
        if (XY->blk[XY->pos] == CMD_FINISH) {
            XY->why = 0;
            XY->busy = 0;
            XY->finished++;
            reply_ack(RPL_DONE);
            motor_stop();
            enter(ST_CLOSE);
        } else {                                            /* `stop' */
            show_colour(XY->blk[XY->pos + 1], XY->blk[XY->pos + 2]);
            XY->pos = (u8)(XY->pos + 3);
            XY->left--;
            motor_stop();
            ask_colour();
            enter(ST_COLOUR);
        }
        return;
    }
    if (!XY->sealed) {
        if (XY->busy || XY->rx_n != 0) return;
        {
            const u16 last = XY->rx_at;

            if ((u16)(MS - last) < QUIET) return;
        }
        XY->sealed = 1;
    }
    if (XY->count == 0) {
        (void)stitch_put();
        XY->still = 1;
    } else {
        MACHINE_FLAGS |= 0x20;
    }
    enter(ST_LOAD);
}

/* A pause that has just been asked for, has come about, or is over. */
static void pause_step(void)
{
    const u8 state = XY->state;

    if (XY->seek != SEEK_NONE) return;
    switch (XY->pause) {
    case PAUSE_ASKED:
        if (state == ST_DOWN && !XY->starting) {
            SPEED_LIMIT = SLOW;
        } else if ((state == ST_IDLE || state == ST_COLOUR ||
                    state == ST_FOOT ||
                    (state == ST_HELD && XY->step == 0)) && MOTOR_STILL) {
            XY->pause = PAUSE_STANDS;
            reply_status(STATUS_PAUSED, PAUSED);
        }
        break;
    case PAUSE_OVER:
        /* What it was waiting for is said again. */
        XY->pause = PAUSE_NONE;
        if (state == ST_COLOUR) ask_colour();
        else if (state == ST_FOOT) { XY->told = 0; XY->key = 0; }
        break;
    default:
        break;
    }
}

/* The hoop on its way to where the computer wants it, in a pause. Nothing is
 * being sewn, so what there is to drop is blocks and pairs. A module that has
 * some of the pairs is told, in ST_OVER, that no more will be asked for. */
static void seek_step(void)
{
    const u8 state = XY->state;

    if (XY->seek == SEEK_NONE) return;
    if (XY->seek == SEEK_GOING) {
        if (state == ST_IDLE) XY->seek = SEEK_NONE;
        return;
    }
    if (state != ST_IDLE && state != ST_COLOUR && state != ST_FOOT &&
        state != ST_HELD) return;               /* an earlier one's move */

    /* Somebody may have turned the handwheel. */
    if (NEEDLE == 0x05 || NEEDLE <= 0x02) {
        if (!XY->warned)
            reply_status(STATUS_WAITING,
                         "Turn the handwheel: the needle must be at the top");
        XY->warned = 1;
        return;
    }

    XY->busy = 0;
    XY->left = 0;
    XY->moved = 0;
    packed_clear();
    XY->ends = 0;
    XY->end_at = 0;
    XY->sewn = 0;
    if (XY->finished != XY->taken) {
        XY->finished = XY->taken;
        reply_ack(RPL_DONE);
    }
    if (state == ST_FOOT || state == ST_HELD) {
        enter(ST_OVER);                         /* and round again */
        return;
    }
    run_clear();
    XY->to_x = XY->seek_x;
    XY->to_y = XY->seek_y;
    XY->moved = 1;
    (void)stitch_put();
    XY->still = 1;
    XY->sealed = 1;
    MACHINE_FLAGS |= 0x20;                      /* the thread let run */
    XY->seek = SEEK_GOING;
    enter(ST_LOAD);
}

/* One pass, from embroidery_service. One when the rest of that routine is to
 * be left alone. */
u8 xystitch_step(void)
{
    u8 i;

    if (!live() || XY->state == ST_OFF) return 0;

    /* Called from the main loop and nowhere else, so there is no tick on the
     * stack. Nothing has set these up before a session. */
    TICKS_DEEP = 0;
    if (XY->state == ST_WAKE) HELD_UP = 0;

    if (XY->state > ST_SCREEN && XY->state != ST_CLOSE) {
        if (MODULE_STATE != 0x04)                abort_with(NO_MODULE);
        else if (REG8(0x0011A169UL) != 0x23)     abort_with("Stopped at the machine");
        else if (XY->quit) {
            /* Not with the needle on its way to the cloth or in it: the
             * stitch being made is the last of the run. */
            if (XY->state == ST_DOWN && !XY->starting) {
                SPEED_LIMIT = SLOW;
                XY->count = (u16)(XY->at + 1);
            } else if (XY->state != ST_MOVE && XY->state != ST_LAST &&
                       XY->state != ST_REST)
                abort_with(XY->quit == 1 ? "Stopped at the machine"
                                         : "Stopped by the computer");
        }
    }

    seek_step();
    pause_step();

    /* The computer is told when there is room again, if an ack has had to
     * say there was none. */
    if (XY->roomy == 0 && room()) reply_ack(RPL_ACK);

    switch (XY->state) {
    case ST_WAKE: case ST_SETTLE: case ST_SCREEN:
    case ST_HOME: case ST_HOOP:   case ST_CENTRE:
        return start_step();

    case ST_IDLE:
        idle_step();
        return 1;

    case ST_COLOUR:
        colour_step();
        return 1;

    case ST_LOAD:
        load_step();
        return 1;

    case ST_FOOT: case ST_DOWN: case ST_MOVE:
        sew_step();
        return 1;

    case ST_LAST: case ST_REST:
        rest_step();
        return 1;

    case ST_HELD:
        held_step();
        return 1;

    case ST_REFUSED:
        if (MOTOR_STILL) {
            XY->key = 1;
            if (!XY->pressed)
                ask_for(XY->refused < 2
                    ? "The motor stopped: hold the reverse button until it sews"
                    : "Press the foot control and keep it down while it sews");
            else
                XY->told = 2;       /* nothing to say unless it is let go of */
            enter(ST_FOOT);
        } else if (waited() > 6000) {
            abort_with("The motor did not turn");
        }
        return 1;

    case ST_OVER:
        if (line_clear()) {
            run_done();
        } else if (waited() > 1000) {
            abort_with(NO_ANSWER);
        }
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
        /* Without `held' if it was a second `start' that was refused, and the
         * screen is still as the first one left it. */
        if ((XY->held || XY->shown) && MODULE_STATE == 0x04) {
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
        /* Still there, if there was no going to another: then it is laid out
         * again without what it said. */
        if (XY->shown && REG8(0x0011A169UL) == 0x23) REG8(0x0011B0A8UL) = 0x01;
        XY->shown = 0;
        XY->session = 0;
        XY->state = ST_OFF;
        return 0;
    }
}

/* The sewing panel's boxes while a session has it: the menu box ends it and
 * the rest, which work on a design this is not sewing, do nothing. */
void xystitch_press(u16 box)
{
    if (box == 0x0001 && XY->quit == 0) XY->quit = 1;
}
