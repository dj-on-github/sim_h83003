/* Bernina embroidery module boot ROM (BOSV01.43), rewritten in C.
 *
 * Reconstructed from the module's own ROM at H'000000 upward. The module runs
 * the same H8/3003 as the sewing machine and its boot ROM follows the same
 * scheme: bring the machine up, greet the serial link, decide whether the
 * application flash holds a program, and either hand over to it or sit in a
 * loop running the download protocol.
 *
 * PART 1 (scaffold) -- what is reconstructed here:
 *   - the reset entry and stack (vectors.S)
 *   - the vector table, trampolines and boot-ABI slots (vectors.S)
 *   - boot_main's decision flow (verified against the disassembly at H'002984)
 *   - the delay loop (H'00046E)
 *   - the serial primitives sci_getchar / sci_putchar (H'000494 / H'0004BA)
 *   - the handover to the application (H'00045A)
 *
 * Everything boot_main leans on -- the two init routines, the two
 * application-present checks, and the whole serial download service -- is a
 * STUB, clearly marked, to be reconstructed in later parts. A stub returns; it
 * does not pretend to have done something.
 */

#include "h8_3003.h"

/* Defined lower down; the bring-up and the handshake use them. */
void delay(u16 units);
u8   sci_getchar(void);
void sci_putchar(u8 c);

/* ---- routines still to reconstruct (stubs) ----------------------------- */

/* The serial service / download protocol, vector slot 1 -> H'0017CA.
 * Reconstructed lower down: the dispatcher, its framing helpers, the state-0
 * command parser and all per-command handlers. Only the flash-driver leaf
 * routines remain stubbed. Forward-declared here because the boot decision
 * calls it. */
void serial_service(void);

/* ---- boot-ABI slots the application calls through JSR @@aa:8 -----------
 * Three of these are one-line accessors for CHAN_SELECTION (H'FFFD1C), the
 * byte the boot ROM and the application share to agree on which serial
 * channel is live and whether the host has asked to bridge the two ports.
 * They take nothing and hand a word back in R6; the shims in vectors.S move
 * GCC's R0 result into R6.
 */

/* Slot 5 -> H'002BDC. Make SCI0 the live channel -- set CHAN_SELECTION bit 1
 * -- and report that it is now set. */
int sel_sci0(void)
{
    CHAN_SELECTION |= CHAN_SCI0;
    return 1;
}

/* Slot 6 -> H'002BF0. Which channel is live: 1 for SCI0, 0 for SCI1, read from
 * CHAN_SELECTION bit 1. */
int sci0_selected(void)
{
    return (CHAN_SELECTION & CHAN_SCI0) ? 1 : 0;
}

/* Slot 22 -> H'002C06. Whether the host has asked for the port bridge:
 * CHAN_SELECTION bit 2, set by the 'Q' command in the download protocol
 * (H'002592) and cleared when the bridge returns. */
int bridge_requested(void)
{
    return (CHAN_SELECTION & CHAN_BRIDGE) ? 1 : 0;
}

/* Slot 3 -> H'000EC0. Programs a run of bytes into the application flash.
 * Reconstructed below the flash driver it leans on; see the definition after
 * flash_page_program_c. Its arguments arrive the ROM's way -- a source pointer
 * in ER6 and the flash address and length on the stack -- which the vec3_slot
 * shim in vectors.S moves into GCC's argument registers. */
void boot_slot3(u32 src, u32 flash_addr, u32 length);

/* Slot 4 -> H'002A00, bridges the two serial ports back to back.
 *
 * Two ring buffers relay bytes between SCI0 and SCI1 until a four-byte
 * terminator has been seen going each way, at which point it returns 1. Ring A
 * carries SCI0 -> SCI1, ring B carries SCI1 -> SCI0; each is 0x6F entries with
 * a write and a read index that wrap past 0x6E. A single shared target byte is
 * matched against the relayed stream to spot the terminator; the sequence of
 * expected bytes is 'T','r','M','E' indexed by how many have matched so far
 * (the first, at match count == term, is 'T').
 *
 * The terminator seed arrives in the high word of the caller's ER6 (the shim
 * in vectors.S hands it over in R0). */

/* Ring A: SCI0 -> SCI1. */
#define BR_A_WR   REG8(0xFFFE12UL)             /* write index */
#define BR_A_RD   REG8(0xFFFE13UL)             /* read index  */
static volatile u8 *const BR_A_BUF = (volatile u8 *)0xFFFE14UL;
/* Ring B: SCI1 -> SCI0. */
#define BR_B_WR   REG8(0xFFFE10UL)             /* write index */
#define BR_B_RD   REG8(0xFFFE11UL)             /* read index  */
static volatile u8 *const BR_B_BUF = (volatile u8 *)0xFFFE87UL;

#define SCI_TDRE  0x80    /* transmit data register empty */
#define SCI_RDRF  0x40    /* receive data register full   */
#define SCI_ERR   0x38    /* ORER | FER | PER             */

/* H'0029D8 -- empty ring A. */
static void bridge_ring_a_reset(void)
{
    BR_A_RD = 0;
    BR_A_WR = 0;
}

/* H'0029EC -- empty ring B. (The original's guessed symbol name
 * "serial_protocol_main" is a misnomer; the routine only zeroes the pair.) */
static void bridge_ring_b_reset(void)
{
    BR_B_RD = 0;
    BR_B_WR = 0;
}

int serial_bridge(u16 term)
{
    u8 target = 0;   /* R5H: the byte both directions are watching for */
    int a_run = 0;   /* R3:  consecutive SCI0->SCI1 bytes that matched */
    int b_run = 0;   /* E3:  consecutive SCI1->SCI0 bytes that matched */
    u8 idx, byte;

    bridge_ring_a_reset();                  /* H'002A0C */
    bridge_ring_b_reset();                  /* H'002A0E */
    CHAN_SELECTION &= (u8)~CHAN_BRIDGE;     /* H'002A16 -- request consumed */

    /* Announce readiness with 'O' on SCI1. H'002A26 */
    while (!(SSR1 & SCI_TDRE)) { }
    TDR1 = 0x4F;
    SSR1 &= (u8)~SCI_TDRE;

    for (;;) {
        /* H'002A34 -- both directions have run the terminator out. */
        if (a_run == 4 && b_run == 4)
            return 1;                       /* H'002BCA */

        /* SCI0 -> SCI1: pass the next queued byte on. H'002A42 */
        if (SSR1 & SCI_TDRE) {
            if (BR_A_WR != BR_A_RD) {
                idx = BR_A_RD;
                BR_A_RD = (u8)(idx + 1);
                byte = BR_A_BUF[idx];
                TDR1 = byte;
                a_run = (byte == target) ? a_run + 1 : 0;
                SSR1 &= (u8)~SCI_TDRE;
                if (BR_A_RD > 0x6E)
                    BR_A_RD = 0;
            }
        }

        /* SCI1 -> SCI0: pass the next queued byte on. H'002A90 */
        if (SSR0 & SCI_TDRE) {
            if (BR_B_WR != BR_B_RD) {
                idx = BR_B_RD;
                BR_B_RD = (u8)(idx + 1);
                byte = BR_B_BUF[idx];
                TDR0 = byte;
                b_run = (byte == target) ? b_run + 1 : 0;
                SSR0 &= (u8)~SCI_TDRE;
                if (BR_B_RD > 0x6E)
                    BR_B_RD = 0;
            }
        }

        /* SCI0 receive error: drain, clear, flag with '!' on SCI1. H'002ADE */
        if (SSR0 & SCI_ERR) {
            (void)RDR0;
            SSR0 &= (u8)~SCI_ERR;
            TDR1 = 0x21;
            SSR1 &= (u8)~SCI_TDRE;
        }

        /* SCI0 received a byte: queue it for SCI1. H'002AF4 */
        if (SSR0 & SCI_RDRF) {
            idx = BR_A_WR;
            BR_A_WR = (u8)(idx + 1);
            BR_A_BUF[idx] = RDR0;
            if (BR_A_WR > 0x6E)
                BR_A_WR = 0;
            SSR0 &= (u8)~SCI_RDRF;
            /* Arm the next byte to watch for. H'002B2E */
            if (a_run == term)   target = 0x54;   /* 'T' */
            else if (a_run == 1) target = 0x72;   /* 'r' */
            else if (a_run == 2) target = 0x4D;   /* 'M' */
            else if (a_run == 3) target = 0x45;   /* 'E' */
        }

        /* SCI1 receive error: drain, clear, flag with '!' on SCI1. H'002B52 */
        if (SSR1 & SCI_ERR) {
            (void)RDR1;
            SSR1 &= (u8)~SCI_ERR;
            TDR1 = 0x21;
            SSR1 &= (u8)~SCI_TDRE;
        }

        /* SCI1 received a byte: queue it for SCI0. H'002B68 */
        if (SSR1 & SCI_RDRF) {
            idx = BR_B_WR;
            BR_B_WR = (u8)(idx + 1);
            BR_B_BUF[idx] = RDR1;
            if (BR_B_WR > 0x6E)
                BR_B_WR = 0;
            SSR1 &= (u8)~SCI_RDRF;
            if (b_run == term)   target = 0x54;   /* 'T' */
            else if (b_run == 1) target = 0x72;   /* 'r' */
            else if (b_run == 2) target = 0x4D;   /* 'M' */
            else if (b_run == 3) target = 0x45;   /* 'E' */
        }
    }
}

/* ---- bring-up ----------------------------------------------------------
 * boot_init_2942 (H'002942) is the spine: pointer init, bus init, both SCI
 * channels, then the boot state byte and the channel-selection flags.
 */

/* H'00290C. External bus controller and port 8 direction. */
static void bus_init(void)
{
    ABWCR = 0xFD;
    BRCR  = 0x00;
    ASTCR = 0xFF;
    WCER  = 0x00;
    WCR   = 0xF1;
    P8DDR = 0x1E;
}

/* H'00292A. The protocol's working pointer starts at the state block. */
static void ptr_init(void)
{
    BOOT_PTR_10 = 0x00FFFE10UL;
}

/* H'000760. Both SCI channels come up the same way: stop, 8N1 at BRR H'11,
 * settle, then enable transmit and receive. */
static void sci0_init(void)
{
    SCR0 = 0x00;
    SMR0 = 0x00;
    BRR0 = 0x11;
    delay(1);
    SCR0 = SCR_TE | SCR_RE;   /* H'30 */
}

/* H'000744. */
static void sci1_init(void)
{
    SCR1 = 0x00;
    SMR1 = 0x00;
    BRR1 = 0x11;
    delay(1);
    SCR1 = SCR_TE | SCR_RE;   /* H'30 */
}

/* H'002942. */
static void boot_init_2942(void)
{
    ptr_init();
    bus_init();
    sci1_init();
    sci0_init();

    BOOT_STATE_1E = 0;
    CHAN_SELECTION &= (u8)~0x02;   /* BCLR #1 */
    CHAN_SELECTION &= (u8)~0x04;   /* BCLR #2 */
    CHAN_SELECTION &= 0xC7;        /* clear bits 3-5 */
    CHAN_SELECTION &= 0x3F;        /* clear bits 6-7 */
}

/* H'0006A4. Send a NUL-terminated string, character by character. */
static void send_string(const char *s)
{
    u8 c;
    while ((c = (u8)*s++) != 0)
        sci_putchar(c);
}

/* H'0006D6. Sends the sign-on banner "BOS" (the string at H'00010C). */
static void boot_init_06D6(void)
{
    send_string("BOS");
}

/* ---- the application-present checks ------------------------------------ */

/* H'0005BE. RDRF of the currently-selected channel, non-zero when a byte is
 * waiting. */
static u16 rx_ready(void)
{
    if (CHAN_SELECTION & CHAN_SCI0)
        return (u8)(SSR0 & SSR_RDRF);
    return (u8)(SSR1 & SSR_RDRF);
}

/* H'000536. If a receive error is latched, drain the byte and clear it, and
 * report "not clean" (0); otherwise report clean (1). The original clears the
 * error bits with a read-modify-write of SSR (AND H'C7) rather than the
 * single-bit write the transmit/receive paths use -- reproduced as it stands. */
static u16 rx_error_check(void)
{
    if (CHAN_SELECTION & CHAN_SCI0) {
        if ((SSR0 & SSR_RX_ERRORS) == 0)
            return 1;
        (void)sci_getchar();
        SSR0 = (u8)(SSR0 & 0xC7);
        BOOT_STATE_1E = 0;
        return 0;
    }
    if ((SSR1 & SSR_RX_ERRORS) == 0)
        return 1;
    (void)sci_getchar();
    SSR1 = (u8)(SSR1 & 0xC7);
    BOOT_STATE_1E = 0;
    return 0;
}

/* The two-byte host handshake, "EB", from the identity area at H'000142. */
static const u8 handshake_seq[2] = { 'E', 'B' };

/* H'0016F0. Wait up to H'01F4 (500) passes for the host to send "EB" on
 * either channel; return 1 the moment it matches, 0 on timeout. Each pass
 * looks at SCI0 then SCI1. The SCI1 branch echoes each matched byte back and
 * answers a mismatch with 'Q'; the SCI0 branch is silent.
 *
 * The SCI0 match index is never initialised in the original (its MOV into the
 * low byte is immediately overwritten and the high byte is left as it was).
 * Taken here as zero, the evident intent -- the same latent fault the sewing
 * machine's reconstruction notes in its escape matcher. */
static u16 app_check_16F0(void)
{
    u8  idx0 = 0;   /* SCI0 match index (R4H) */
    u8  idx1 = 0;   /* SCI1 match index (R4L) */
    u32 tries;

    (void)sci_getchar();          /* H'0016FA: one byte flushed */

    for (tries = 0; tries != 0x1F4; tries++) {
        delay(1);

        /* SCI0 -- silent */
        CHAN_SELECTION |= CHAN_SCI0;       /* select SCI0 */
        if (rx_ready()) {
            u8 got = sci_getchar();
            if (got == handshake_seq[idx0]) {
                if (++idx0 == 2)
                    return 1;
            } else {
                idx0 = 0;
            }
        } else {
            rx_error_check();
        }

        /* SCI1 -- echoes */
        CHAN_SELECTION &= (u8)~CHAN_SCI0;  /* select SCI1 */
        if (rx_ready()) {
            u8 got = sci_getchar();
            if (got == handshake_seq[idx1]) {
                sci_putchar(handshake_seq[idx1]);
                if (++idx1 == 2)
                    return 1;
            } else {
                sci_putchar('Q');
                idx1 = 0;
            }
        } else {
            rx_error_check();
        }
    }

    CHAN_SELECTION &= (u8)~CHAN_SCI0;      /* leave SCI1 selected */
    return 0;
}

/* H'0028FA. An application is present when the top byte of its entry (slot 0
 * of the table at H'200000) is zero; the boot ROM hands over only then. */
static u16 app_check_28FA(void)
{
    if (REG8(0x200000UL) != 0)
        return 0;
    return 1;
}

/* ---- timing ------------------------------------------------------------
 * The original spins a fixed inner count (H'0144) per outer unit rather than
 * using a timer -- see delay_loop at H'00046E. Reproduced as counted loops.
 * INNER_SCALE compensates for GCC's tighter inner loop and is provisional
 * until calibrated against the module the way the sewing machine's was.
 */
#define ORIGINAL_INNER_COUNT 0x144
#define INNER_SCALE 2
#define INNER_COUNT (ORIGINAL_INNER_COUNT * INNER_SCALE)

void delay(u16 units)
{
    u16 i, j;

    for (i = 0; i < units; i++)
        for (j = 0; j < INNER_COUNT; j++)
            __asm__ volatile ("");
}

/* ---- serial ------------------------------------------------------------
 * CHAN_SELECTION bit 1 picks the channel: set -> SCI0, clear -> SCI1. Status
 * flags are cleared by writing a constant, never by SSR &= ~mask: the SCI
 * clears a flag on a write of 0 and ignores a write of 1, so a
 * read-modify-write also clears any flag that became set in the window and
 * loses the byte. The original uses BCLR, a single instruction; these do the
 * same by writing the complement of the one bit as a constant.
 */

/* sci_getchar, H'000494. Reads the selected channel's RDR and clears RDRF.
 * Does not wait; callers test readiness first through the status routine. */
u8 sci_getchar(void)
{
    u8 c;

    if (CHAN_SELECTION & CHAN_SCI0) {
        c = RDR0;
        SSR0 = (u8)~SSR_RDRF;      /* clear RDRF, leave the rest asserted */
    } else {
        c = RDR1;
        SSR1 = (u8)~SSR_RDRF;
    }
    return c;
}

/* sci_putchar, H'0004BA. Waits for TDRE, writes TDR, clears TDRE. */
void sci_putchar(u8 c)
{
    if (CHAN_SELECTION & CHAN_SCI0) {
        while (!(SSR0 & SSR_TDRE))
            ;
        TDR0 = c;
        SSR0 = (u8)~SSR_TDRE;
    } else {
        while (!(SSR1 & SSR_TDRE))
            ;
        TDR1 = c;
        SSR1 = (u8)~SSR_TDRE;
    }
}

/* ---- handover ----------------------------------------------------------
 * H'00045A: fetch the application entry from slot 0 of its table at H'200000
 * and jump to it. It never returns.
 */
static void app_enter(void)
{
    __asm__ volatile (
        "mov.l   @0x200000:32, er0\n\t"
        "jmp     @er0\n\t"
        ::: "er0");
}

/* ---- serial download service ------------------------------------------
 * The download path is a byte-driven state machine. BOOT_STATE_1E holds the
 * current state; serial_service (H'0017CA) is polled in a tight loop from the
 * boot decision and, each pass, dispatches to the handler for the current
 * state through a 247-entry table at H'00180C. State 0 (H'001BE8) parses a
 * command letter and moves to that command's starting state; the remaining
 * states carry out each command's sub-protocol -- address entry, flash
 * programming, and so on.
 *
 * Reconstructed here: the dispatcher, the two framing helpers it uses, the
 * state-0 command parser, and every per-command handler. The handler functions
 * keep their original ROM addresses in their names so the dispatch table stays
 * faithful. The only remaining stubs are the flash-driver leaf routines the
 * flash-touching handlers call (flash_identify, page load/program and the
 * per-device download paths) -- a larger subsystem left for a later pass.
 */

/* H'0005D8. Transmit-ready (TDRE) of the selected channel as a 0/non-zero
 * word. serial_service does nothing on a pass where the transmitter is busy. */
static u16 tx_ready(void)
{
    if (CHAN_SELECTION & CHAN_SCI0)
        return (u8)(SSR0 & SSR_TDRE);
    return (u8)(SSR1 & SSR_TDRE);
}

/* H'0004E2. Receive-error gate. A clean line reports 1. On a framing, parity
 * or overrun error it drains the byte, clears the error bits (a read-modify-
 * write of SSR, AND H'C7, exactly as the original), answers '!', resets the
 * state and reports 0. */
static u16 sci_status(void)
{
    if (CHAN_SELECTION & CHAN_SCI0) {
        if ((SSR0 & SSR_RX_ERRORS) == 0)
            return 1;
        (void)sci_getchar();
        SSR0 = (u8)(SSR0 & 0xC7);
        sci_putchar('!');
        BOOT_STATE_1E = 0;
        return 0;
    }
    if ((SSR1 & SSR_RX_ERRORS) == 0)
        return 1;
    (void)sci_getchar();
    SSR1 = (u8)(SSR1 & 0xC7);
    sci_putchar('!');
    BOOT_STATE_1E = 0;
    return 0;
}

/* ---- helpers shared by the per-command handlers ------------------------ */

/* The BIOS version byte lives at H'00010B in the ROM (H'0E); the 'V' command
 * reports it as two hex digits. Kept as a constant here. */
#define BIOS_VERSION 0x0Eu

/* H'000452 / H'000456. Mask / unmask interrupts around a flash operation. */
static inline void disable_interrupts(void) { __asm__ volatile ("orc  #0x80,ccr"); }
static inline void enable_interrupts(void)  { __asm__ volatile ("andc #0x7f,ccr"); }

/* H'000464. Start the loaded application through the alternate entry (the long
 * word at H'200004). Does not return. */
static void app_enter_alt(void)
{
    __asm__ volatile (
        "mov.l   @0x200004:32, er0\n\t"
        "jmp     @er0\n\t"
        ::: "er0");
}

/* H'000448. Reset: reload the stack pointer and re-enter the boot decision. */
static void boot_reset(void)
{
    __asm__ volatile (
        "mov.l   #0x00FFFDF4, er7\n\t"
        "jsr     @_boot_main:24\n\t");
}

/* H'0005F2. Read one hex digit from the link, echoing it, after stepping the
 * state on. A non-hex character is echoed as '?' and drops back to state 0. */
static u8 hex_read(void)
{
    u8 c, nib, ech;
    BOOT_STATE_1E++;
    c = sci_getchar();
    nib = c;
    ech = c;
    if (c >= '0' && c <= '9') {
        nib = (u8)(c - '0');
    } else if (c >= 'A' && c <= 'F') {
        nib = (u8)(c - 'A' + 10);
    } else {
        BOOT_STATE_1E = 0;
        ech = '?';
    }
    sci_putchar(ech);
    return nib;
}

/* H'000638. Like hex_read, but a non-hex character drops to the given escape
 * state rather than to state 0 -- the flash-modify data entry uses a non-hex
 * byte to mark the end of a block. */
static u8 hex_digit_or(u8 escape)
{
    u8 c, nib, ech;
    BOOT_STATE_1E++;
    c = sci_getchar();
    nib = c;
    ech = c;
    if (c >= '0' && c <= '9') {
        nib = (u8)(c - '0');
    } else if (c >= 'A' && c <= 'F') {
        nib = (u8)(c - 'A' + 10);
    } else {
        BOOT_STATE_1E = escape;
        ech = '?';
    }
    sci_putchar(ech);
    return nib;
}

/* H'000688. Send the low nibble of a byte as an ASCII hex digit. */
static void send_hex_nibble(u8 v)
{
    v &= 0x0F;
    if (v <= 9)
        sci_putchar((u8)(v + '0'));
    else
        sci_putchar((u8)(v + ('A' - 10)));
}

/* H'0006E8. Reprogram the selected channel's bit rate: stop the channel, load
 * BRR, let it settle, then restart transmit and receive. */
static void sci_set_bitrate(u8 rate)
{
    if (CHAN_SELECTION & CHAN_SCI0) {
        delay(10);
        SCR0 = 0;
        SMR0 = 0;
        BRR0 = rate;
        delay(1);
        SCR0 = 0x30;
        delay(10);
    } else {
        delay(10);
        SCR1 = 0;
        SMR1 = 0;
        BRR1 = rate;
        delay(1);
        SCR1 = 0x30;
        delay(10);
    }
}

/* H'0016B8. Sum `count` bytes starting at `start`, returning the 32-bit total. */
static u32 byte_sum(const u8 *start, u32 count)
{
    u32 sum = 0;
    while (count-- != 0)
        sum += *start++;
    return sum;
}

/* ---- flash driver leaf routines (still to reconstruct) -----------------
 * The embroidery module's flash driver is a larger subsystem than the sewing
 * machine's: flash_identify recognises more device families (codes H'01,
 * H'02, H'06-H'09, H'0B, H'0C, H'0D, and H'0A = not-flash/RAM) and there is a
 * separate download and page-program path for each. These leaf routines touch
 * the flash hardware directly and are reconstructed in a later pass; the state
 * handlers below call them through these clearly-marked stubs.
 *
 * flash_identify returns 0 here, so every flash operation takes the safe
 * "no device" ('V') path until the driver is reconstructed; the program- and
 * download paths are wired up but do nothing yet. */
/* H'0007CA. Identify the flash device in the bank containing `addr` and return
 * a family code (0 = none):
 *   H'01..H'04  Atmel AT29 (dev A4/13/DA/D5)   H'06/H'07  Fujitsu (dev AD/D5)
 *   H'08/H'09   AMD (dev AD/D5)                 H'0A       writable RAM
 *   H'0B        Intel/Sharp 28Fxxx             H'0C       SST 39xxx
 *   H'0D        Macronix (small-sector)
 * The probe forces the bank's external-bus area to 16-bit access, then tries
 * three schemes in turn: the Intel read-identifier command (H'90), a writable-
 * memory test, and the AMD/Fujitsu autoselect unlock (both the H'5555/H'2AAA
 * and the small-sector H'555/H'2AA addressing). The branch structure -- with
 * its fall-through device-code chain -- mirrors the ROM exactly. */
static u8 flash_identify(u32 addr)          /* H'0007CA */
{
    u32 base = addr & 0x00FF0000UL;
    volatile u8  *b  = (volatile u8  *)base;
    volatile u16 *bw = (volatile u16 *)base;
    u8  saved_abwcr = ABWCR;
    u16 saved_word;
    u16 saved_hw2 = 0;          /* E0 in the ROM; only loaded on the H'90 path */
    u8  sav_5555, sav_2aaa, sav_mfr, sav_dev;
    u8  code = 0;
    u8  area, mask;

    /* Force this bank's external area to 16-bit access for the probe. */
    area = (u8)((base >> 21) & 0xFF);
    mask = 1;
    while (area-- != 0)
        mask = (u8)(mask << 1);
    if (mask == 1)
        mask = 0;
    ABWCR = (u8)(saved_abwcr & (u8)~mask);
    delay(1);

    /* --- Intel/Sharp read-identifier probe (command H'90) --- */
    saved_word = *bw;
    *bw = 0x0090;
    if (b[1] == 0xB0 && b[3] == 0xD0)
        code = 0x0B;                        /* Intel/Sharp 28Fxxx */
    delay(1);
    if (code != 0) {
        *bw = 0x00FF;                       /* Intel read-array reset */
        return code;                        /* ROM leaves ABWCR modified here */
    }

    /* --- writable-memory (RAM) detection --- */
    if (*bw == 0x0090) {
        saved_hw2 = *(volatile u16 *)(base + 2);
        *bw = 0x3344;
        *(volatile u16 *)(base + 2) = 0;
        if (b[0] == 0x33 && b[1] == 0x44) {
            *(volatile u16 *)(base + 2) = saved_hw2;
            *bw = saved_word;
            return 0x0A;                    /* RAM (ROM leaves ABWCR modified) */
        }
        if (b[0] == 0x33) {
            *(volatile u16 *)(base + 2) = saved_hw2;
            *bw = saved_word;
            ABWCR = saved_abwcr;
            return 0x0A;                    /* RAM */
        }
        /* neither: fall through to the AMD probe */
    } else if (*bw == 0) {
        u8 saved_b2 = b[2];
        b[2] = 0x33;
        (void)b[4];
        if (b[2] == 0x33) {
            b[2] = saved_b2;
            *(volatile u16 *)(base + 2) = saved_hw2; /* ROM stores stale E0 here */
            *bw = saved_word;
            ABWCR = saved_abwcr;
            return 0x0A;                    /* RAM */
        }
        /* else fall through */
    }

    /* not writable / not Intel: restore the bus and try the AMD/Fujitsu probe */
    ABWCR = saved_abwcr;

    /* --- AMD/Fujitsu large-sector autoselect (H'5555 / H'2AAA) --- */
    sav_5555 = b[0x5555];
    sav_2aaa = b[0x2AAA];
    sav_mfr  = b[0];
    sav_dev  = b[1];
    delay(11);
    b[0x5555] = 0xAA;
    b[0x2AAA] = 0x55;
    b[0x5555] = 0x90;                       /* autoselect */
    delay(11);
    if (b[0] == sav_mfr && b[1] == sav_dev &&
        b[0x5555] == 0x90 && b[0x2AAA] == 0x55) {
        code = 0x0A;                        /* writes echoed back: RAM */
        goto amd_reset;
    }
    if (b[0] == 0x33)
        goto amd_reset;                     /* stale command byte: nothing */
    if (b[0] == 0xBF)                       /* SST */
        goto id_sst;
    if (b[0] == 0x01)                       /* AMD */
        goto id_amd;
    if (b[0] == 0x04)                       /* Fujitsu */
        goto id_fuj;
    if (b[0] != 0x1F)                       /* not Atmel: nothing */
        goto amd_reset;
    /* Atmel (mfr H'1F) */
    if      (b[1] == 0xA4) code = 0x01;
    else if (b[1] == 0x13) code = 0x02;
    else if (b[1] == 0xDA) code = 0x03;
    else if (b[1] == 0xD5) code = 0x04;
    /* fall through -- the ROM lets later matches override, so this mirrors it */
id_fuj:
    if      (b[1] == 0xAD) code = 0x06;
    else if (b[1] == 0xD5) code = 0x07;
id_amd:
    if      (b[1] == 0xAD) code = 0x08;
    else if (b[1] == 0xD5) code = 0x09;
id_sst:
    if (b[1] == 0x04) { b[0] = 0xFF; code = 0x0C; }
amd_reset:
    b[0x5555] = 0xAA;
    b[0x2AAA] = 0x55;
    b[0x5555] = 0xF0;                       /* AMD read-array reset */
    if (code == 0) {
        /* small-sector AMD probe (H'555 / H'2AA), e.g. Macronix */
        b[0x555] = 0xAA;
        b[0x2AA] = 0x55;
        b[0x555] = 0x90;
        if (b[0] != 0x33 && b[0] == 0xC2 && b[1] == 0xAD)
            code = 0x0D;                    /* Macronix */
        b[0x555] = 0xF0;
    }
    if (code == 0x0A) {
        b[0x5555] = sav_5555;               /* RAM: put the scratch bytes back */
        b[0x2AAA] = sav_2aaa;
    }
    delay(11);
    return code;
}
/* H'000786. DMAC short-address block transfer of `count` bytes: `src` goes to
 * channel-A (MAR0A), `dst` to channel-B (MAR0B). Used to move a 256-byte page
 * between the RAM page buffer and flash; the caller picks the direction by
 * choosing which pointer is source and which is destination. */
static void dma_block_transfer(u32 src, u32 dst, u16 count)
{
    while (DTCR0A & 0x80u)                   /* wait for any previous transfer */
        ;
    MAR0A  = src;
    MAR0B  = dst;
    ETCR0A = count;
    DTCR0B = 0x10;
    DTCR0A = 0x16;
    DTCR0B &= (u8)~0x80u;  DTCR0B |= 0x80u;  /* re-arm channel B */
    DTCR0A &= (u8)~0x80u;  DTCR0A |= 0x80u;  /* re-arm channel A -> start */
}

/* H'000C22. Issue the AMD/Atmel program-enable unlock (AA, 55, A0). */
static void flash_amd_program_setup(u32 addr)
{
    u32 base = addr & 0x00FF0000UL;
    *(volatile u8 *)(base + 0x5555) = 0xAA;
    *(volatile u8 *)(base + 0x2AAA) = 0x55;
    *(volatile u8 *)(base + 0x5555) = 0xA0;
}

/* H'000D5A. Poll the DQ6 toggle bit at `addr`, giving up after 17 tries.
 * Returns 1 if it stopped toggling in time, 0 on timeout. */
static u16 flash_poll_toggle_short(u32 addr)
{
    volatile u8 *p = (volatile u8 *)addr;
    u16 tries = 0;
    for (;;) {
        u8 a = p[0];
        u8 b = p[0];
        if (((a ^ b) & 0x40) == 0)
            break;
        if (tries >= 0x11u) {
            tries++;
            break;
        }
        tries++;
        delay(1);
    }
    return (tries < 0x11u) ? 1 : 0;
}

/* H'000DA6. Wait (indefinitely) for the DQ6 toggle bit at `addr` to settle. */
static u16 flash_poll_toggle_wait(u32 addr)
{
    volatile u8 *p = (volatile u8 *)addr;
    u8 a, b;
    do {
        a = p[0];
        b = p[0];
    } while (((a ^ b) & 0x40) != 0);
    return 1;
}

/* H'000C5A / H'000CB4. Device-specific dummy-read unlock sequences (results
 * discarded); the two variants differ only in the final address read. */
static void flash_read_seq_a(u32 addr)      /* H'000C5A */
{
    volatile u8 *b = (volatile u8 *)(addr & 0x00FF0000UL);
    (void)b[0x1823]; (void)b[0x1820]; (void)b[0x1822];
    (void)b[0x0418]; (void)b[0x041B]; (void)b[0x0419]; (void)b[0x041A];
}
static void flash_read_seq_b(u32 addr)      /* H'000CB4 */
{
    volatile u8 *b = (volatile u8 *)(addr & 0x00FF0000UL);
    (void)b[0x1823]; (void)b[0x1820]; (void)b[0x1822];
    (void)b[0x0418]; (void)b[0x041B]; (void)b[0x0419]; (void)b[0x040A];
}

/* H'000DC6. Erase the block at `addr` (command 20, confirm D0) and wait. */
static void flash_erase_block(u32 addr)
{
    volatile u8 *p = (volatile u8 *)addr;
    p[0] = 0x20;
    p[0] = 0xD0;
    (void)flash_poll_toggle_wait(addr);
}

/* H'000A88. Read the 256-byte flash page at `addr` into the RAM page buffer. */
static void flash_page_load(u32 addr)
{
    dma_block_transfer(addr & 0x00FFFF00UL, FLASH_PAGE_BUF, 0x0100);
}

/* H'000E18. Program the 256-byte page at `addr` from the RAM page buffer using
 * the Atmel/AMD page-load mode (unlock + A0, load the whole page, then poll the
 * DQ6 toggle bit). Returns 1 if programming completed in time, else 0. */
static u16 flash_page_program(u32 addr)
{
    flash_amd_program_setup(addr);
    dma_block_transfer(FLASH_PAGE_BUF, addr & 0x00FFFF00UL, 0x0100);
    return flash_poll_toggle_short(addr);
}

/* H'000E50. Program the 256-byte page at `addr` byte-by-byte (the H'0C device
 * path): dummy-read unlock, block erase, then per-byte program (write 10 then
 * the data byte) each followed by a DQ6 toggle poll. Returns 1. */
static u16 flash_page_program_c(u32 addr)
{
    u32 base = addr & 0x00FFFF00UL;
    volatile u8 *fb = (volatile u8 *)base;
    const volatile u8 *buf = (const volatile u8 *)FLASH_PAGE_BUF;
    u16 i;

    flash_read_seq_a(base);
    flash_erase_block(base);
    for (i = 0; i < 0x100u; i++) {
        volatile u8 *dst = fb + i;
        u8 a, b;
        *dst = 0x10;
        *dst = buf[i];
        do {
            a = fb[0];
            b = fb[0];
        } while (((a ^ b) & 0x40) != 0);
    }
    flash_read_seq_b(base);
    return 1;
}

/* H'000EC0 (boot-ABI slot 3). Program a run of `length` bytes from `src` into
 * the application flash starting at `flash_addr`.
 *
 * First it settles on a program method for the region the address falls in.
 * CHAN_SELECTION remembers, per region, which method a device wants: bits 3-5
 * hold the region index (addr >> 21) and bits 6-7 the method -- 01 = page
 * program, 10 = byte-by-byte, 11 = "identify the device now". If the region is
 * already selected with a settled method (bits 6-7 == 01 or 10) the method is
 * reused; otherwise the device is probed with flash_identify and the result
 * recorded back into bits 6-7.
 *
 * Then it walks the run a page at a time, read-modify-writing each 256-byte
 * page: load the page into the RAM buffer, overlay the new bytes at their
 * offset by DMA, and program the page back with the chosen method. A run that
 * starts mid-page is split at the page boundary. */
void boot_slot3(u32 src, u32 flash_addr, u32 length)
{
    u8 sel    = CHAN_SELECTION;
    u8 region = (u8)((flash_addr >> 21) & 0xFF);
    u8 method;
    u8 done   = 0;

    if ((sel & 0xC0) != 0 && ((sel >> 3) & 0x07) == region &&
        ((sel >> 6) & 0x03) != 3) {
        /* Region already selected with a settled method -- reuse it. */
        method = (((sel >> 6) & 0x03) == 1) ? 0x01 : 0x0C;
    } else {
        /* Probe the device and record the method in CHAN_SELECTION. */
        method = flash_identify(flash_addr & 0x00FFFF00UL);
        sel = (u8)((CHAN_SELECTION & 0xC7) | ((region & 0x07) << 3));
        CHAN_SELECTION = sel;
        if (method == 0x01)
            CHAN_SELECTION = (u8)((sel & 0x3F) | 0x40);
        else if (method == 0x0C)
            CHAN_SELECTION = (u8)((sel & 0x3F) | 0x80);
    }

    do {
        u8  offset = (u8)(flash_addr & 0xFF);
        u16 chunk;

        flash_page_load(flash_addr);
        if ((u32)offset + length <= 0x100UL) {
            chunk = (u16)length;
            done  = 1;
        } else {
            chunk = (u16)(0x100 - offset);
        }
        dma_block_transfer(src, FLASH_PAGE_BUF + offset, chunk);
        if (method == 0x01)
            (void)flash_page_program(flash_addr);
        else if (method == 0x0C)
            (void)flash_page_program_c(flash_addr);
        src        += chunk;
        flash_addr += chunk;
        length     -= chunk;
    } while (!done);
}

/* H'000584. Blocking read of one byte from the active SCI channel. While the
 * receive register is empty it runs the error gate (sci_status). Clears RDRF
 * with a bit-clear (as the ROM does), unlike sci_getchar which writes a
 * constant. */
static u8 sci_read_wait(void)
{
    u8 v;
    if (CHAN_SELECTION & CHAN_SCI0) {
        while (!(SSR0 & SSR_RDRF))
            (void)sci_status();
        v = RDR0;
        SSR0 &= (u8)~SSR_RDRF;
    } else {
        while (!(SSR1 & SSR_RDRF))
            (void)sci_status();
        v = RDR1;
        SSR1 &= (u8)~SSR_RDRF;
    }
    return v;
}

/* H'000ABE. DATA# poll of DQ7 at `addr`; returns 1 once DQ7 reads 1 (operation
 * complete), or 0 after H'3A98 tries. */
static u16 flash_poll_dq7(u32 addr)
{
    volatile u8 *p = (volatile u8 *)addr;
    u16 tries = 0;
    for (;;) {
        if (p[0] & 0x80)
            break;
        if (tries >= 0x3A98u) {
            tries++;
            break;
        }
        tries++;
        delay(1);
    }
    return (tries < 0x3A98u) ? 1 : 0;
}

/* H'000D0E. DQ6 toggle poll with the long (H'2AF8) timeout. */
static u16 flash_poll_toggle_long(u32 addr)
{
    volatile u8 *p = (volatile u8 *)addr;
    u16 tries = 0;
    for (;;) {
        u8 a = p[0];
        u8 b = p[0];
        if (((a ^ b) & 0x40) == 0)
            break;
        if (tries >= 0x2AF8u) {
            tries++;
            break;
        }
        tries++;
        delay(1);
    }
    return (tries < 0x2AF8u) ? 1 : 0;
}

/* H'00105C. AMD chip erase (AA/55/80/55/10) at `base`, then long toggle poll. */
static u16 flash_chip_erase(u32 base)
{
    *(volatile u8 *)(base + 0x5555) = 0xAA;
    *(volatile u8 *)(base + 0x2AAA) = 0x55;
    *(volatile u8 *)(base + 0x5555) = 0x80;
    *(volatile u8 *)(base + 0x2AAA) = 0x55;
    *(volatile u8 *)(base + 0x5555) = 0x10;
    return flash_poll_toggle_long(base);
}

/* H'000B00. AMD large-sector erase (H'5555/H'2AAA unlock, command 30) + DQ7. */
static void flash_erase_sector(u32 addr)
{
    u32 base = addr & 0x00FF0000UL;
    u32 off;
    *(volatile u8 *)(base + 0x5555) = 0xAA;
    *(volatile u8 *)(base + 0x2AAA) = 0x55;
    *(volatile u8 *)(base + 0x5555) = 0x80;
    *(volatile u8 *)(base + 0x5555) = 0xAA;
    *(volatile u8 *)(base + 0x2AAA) = 0x55;
    for (off = 0; off < 0x10000UL; off += 0x10000UL)
        *(volatile u8 *)(base + off) = 0x30;
    delay(1);
    (void)flash_poll_dq7(base);
}

/* H'000B80. AMD small-sector erase (H'555/H'2AA unlock, command 30) + DQ7. */
static void flash_erase_sector_small(u32 addr)
{
    u32 base = addr & 0x00FF0000UL;
    *(volatile u8 *)(base + 0x555) = 0xAA;
    *(volatile u8 *)(base + 0x2AA) = 0x55;
    *(volatile u8 *)(base + 0x555) = 0x80;
    *(volatile u8 *)(base + 0x555) = 0xAA;
    *(volatile u8 *)(base + 0x2AA) = 0x55;
    *(volatile u8 *)base = 0x30;
    delay(1);
    (void)flash_poll_dq7(base);
}

/* H'000BE2. Intel block erase (20, confirm D0) with the 70/status-bit-7 poll. */
static void flash_erase_intel(u32 addr)
{
    u32 base = addr & 0x00FF0000UL;
    volatile u16 *bw = (volatile u16 *)base;
    *bw = 0x0020;
    *bw = 0x00D0;
    for (;;) {
        *bw = 0x0070;
        if (*(volatile u16 *)(base + 2) & 0x0080)
            break;
    }
    *bw = 0x00FF;
    delay(1);
}

/* H'0010AC. Atmel A4 (code H'01) bank download. Per 256-byte page: handshake
 * E/Y, receive the page into the RAM buffer, then unlock + DMA-program it while
 * pipelining the previous page's DQ6 poll into the loop-continue flag. */
static void download_stream_a4(u32 addr)
{
    u32 dst = addr;
    volatile u8 *buf = (volatile u8 *)FLASH_PAGE_BUF;
    u16 ok = 1;
    sci_putchar('O');
    while (ok == 1) {
        u16 i;
        sci_putchar('E');
        if (sci_read_wait() != 'Y') {
            sci_putchar('N');
            (void)flash_poll_toggle_short(dst);
            ok = 0;
            continue;
        }
        sci_putchar('Y');
        for (i = 0; i < 0x100u; i++)
            buf[i] = sci_read_wait();
        sci_putchar((ok == 1) ? 'O' : 'V');
        ok = flash_poll_toggle_short(dst);
        flash_amd_program_setup(dst);
        dma_block_transfer(FLASH_PAGE_BUF, dst, 0x0100);
        dst += 0x100;
    }
}

/* H'00120E. AMD/Fujitsu (codes H'06..H'09) bank download: large-sector erase at
 * each 64K boundary, then per-byte program (unlock + A0 + data, no poll). */
static void download_stream_amd(u32 addr)
{
    u32 dst = addr;
    u16 ok = 1;
    sci_putchar('O');
    while (ok == 1) {
        u32 base;
        u16 i;
        sci_putchar('E');
        if (sci_read_wait() != 'Y') {
            sci_putchar('N');
            ok = 0;
            continue;
        }
        if ((dst & 0xFFFFUL) == 0)
            flash_erase_sector(dst);
        sci_putchar('Y');
        base = dst & 0x00FF0000UL;
        for (i = 0; i < 0x100u; i++) {
            u8 d = sci_read_wait();
            *(volatile u8 *)(base + 0x5555) = 0xAA;
            *(volatile u8 *)(base + 0x2AAA) = 0x55;
            *(volatile u8 *)(base + 0x5555) = 0xA0;
            *(volatile u8 *)(dst + i) = d;
        }
        sci_putchar((ok == 1) ? 'O' : 'V');
        dst += 0x100;
    }
}

/* H'0015F6. Atmel (code H'02) bank download: chip-erase first, then per-byte
 * program (unlock + A0 + data, DQ6 poll). Note the ROM writes every data byte
 * to the page base rather than to base+offset -- reproduced faithfully. */
static void download_stream_02(u32 addr)
{
    u32 dst = addr;
    u16 ok;
    ok = flash_chip_erase(dst);
    sci_putchar((ok == 1) ? 'O' : 'V');
    while (ok != 0) {
        u32 base;
        u16 i;
        sci_putchar('E');
        if (sci_read_wait() != 'Y') {
            sci_putchar('N');
            ok = 0;
            continue;
        }
        sci_putchar('Y');
        for (i = 0; i < 0x100u; i++) {
            u8 d = sci_read_wait();
            base = dst & 0x00FF0000UL;
            *(volatile u8 *)(base + 0x5555) = 0xAA;
            *(volatile u8 *)(base + 0x2AAA) = 0x55;
            *(volatile u8 *)(base + 0x5555) = 0xA0;
            *(volatile u8 *)dst = d;         /* ROM programs the page base each byte */
            ok = flash_poll_toggle_short(dst);
        }
        sci_putchar((ok == 1) ? 'O' : 'V');
        dst += 0x100;
    }
}

/* H'00116C. SST (code H'0C) bank download: erase each page (20/D0), then
 * per-byte program (write 10 then data) with a DQ6 toggle wait after each. */
static void download_stream_0c(u32 addr)
{
    u32 dst = addr;
    u16 ok = 1;
    sci_putchar('O');
    flash_read_seq_a(dst);
    while (ok == 1) {
        u16 i;
        sci_putchar('E');
        if (sci_read_wait() != 'Y') {
            sci_putchar('N');
            flash_read_seq_b(dst);
            ok = 0;
            continue;
        }
        flash_erase_block(dst);
        sci_putchar('Y');
        for (i = 0; i < 0x100u; i++) {
            u8 d = sci_read_wait();
            volatile u8 *p = (volatile u8 *)(dst + i);
            *p = 0x10;
            *p = d;
            (void)flash_poll_toggle_wait(dst);
        }
        sci_putchar((ok == 1) ? 'O' : 'V');
        dst += 0x100;
    }
}

/* H'0012E2. Intel/Sharp (code H'0B) bank download: block-erase at each 64K
 * boundary, then per-word program (40, data word, 70/status poll, FF). */
static void download_stream_0b(u32 addr)
{
    u32 dst = addr;
    u16 ok = 1;
    sci_putchar('O');
    while (ok == 1) {
        u16 i;
        sci_putchar('E');
        if (sci_read_wait() != 'Y') {
            sci_putchar('N');
            ok = 0;
            continue;
        }
        if ((dst & 0xFFFFUL) == 0)
            flash_erase_intel(dst);
        sci_putchar('Y');
        for (i = 0; i < 0x100u; i += 2) {
            u8  hi = sci_read_wait();
            u8  lo = sci_read_wait();
            u16 w  = (u16)(((u16)hi << 8) | lo);
            *(volatile u16 *)dst = 0x0040;
            *(volatile u16 *)(dst + i) = w;
            for (;;) {
                *(volatile u16 *)dst = 0x0070;
                if (*(volatile u16 *)(dst + 2) & 0x0080)
                    break;
            }
            *(volatile u16 *)dst = 0x00FF;
        }
        sci_putchar((ok == 1) ? 'O' : 'V');
        dst += 0x100;
    }
}

/* H'0013C0. Macronix (code H'0D) bank download: small-sector erase at each 64K
 * boundary, then per-byte program (H'555/H'2AA unlock + A0 + data, no poll). */
static void download_stream_0d(u32 addr)
{
    u32 dst = addr;
    u16 ok = 1;
    sci_putchar('O');
    while (ok == 1) {
        u32 base;
        u16 i;
        sci_putchar('E');
        if (sci_read_wait() != 'Y') {
            sci_putchar('N');
            ok = 0;
            continue;
        }
        if ((dst & 0xFFFFUL) == 0)
            flash_erase_sector_small(dst);
        sci_putchar('Y');
        base = dst & 0x00FF0000UL;
        for (i = 0; i < 0x100u; i++) {
            u8 d = sci_read_wait();
            *(volatile u8 *)(base + 0x555) = 0xAA;
            *(volatile u8 *)(base + 0x2AA) = 0x55;
            *(volatile u8 *)(base + 0x555) = 0xA0;
            *(volatile u8 *)(dst + i) = d;
        }
        sci_putchar((ok == 1) ? 'O' : 'V');
        dst += 0x100;
    }
}

/* H'00157A. SST (code H'0C) single-sector download: dummy-read unlock, erase,
 * then receive+program one 256-byte page byte-by-byte with a DQ6 toggle wait. */
static void download_page_0c(u32 addr)
{
    u16 i;
    sci_putchar('O');
    flash_read_seq_a(addr);
    flash_erase_block(addr);
    sci_putchar('E');
    for (i = 0; i < 0x100u; i++) {
        u8 d = sci_read_wait();
        volatile u8 *p = (volatile u8 *)(addr + i);
        *p = 0x10;
        *p = d;
        (void)flash_poll_toggle_wait(addr);
    }
    flash_read_seq_b(addr);
    sci_putchar('O');
}

/* H'0014EA. Atmel A4 (code H'01) single-sector download: receive one page into
 * the RAM buffer, then unlock + DMA-program it and DQ6-poll. */
static void download_page_a4(u32 addr)
{
    volatile u8 *buf = (volatile u8 *)FLASH_PAGE_BUF;
    u16 ok;
    u16 i;
    sci_putchar('O');
    sci_putchar('E');
    for (i = 0; i < 0x100u; i++)
        buf[i] = sci_read_wait();
    flash_amd_program_setup(addr);
    dma_block_transfer(FLASH_PAGE_BUF, addr, 0x0100);
    ok = flash_poll_toggle_short(addr);
    sci_putchar((ok == 1) ? 'O' : 'V');
}

/* H'001494. RAM (code H'0A) single-sector download: receive 256 bytes straight
 * into RAM at `addr`. */
static void download_ram(u32 addr)
{
    u16 i;
    sci_putchar('O');
    sci_putchar('E');
    for (i = 0; i < 0x100u; i++)
        *(volatile u8 *)(addr + i) = sci_read_wait();
    sci_putchar('O');
}


/* ---- per-command sub-protocol handlers --------------------------------
 * Each is reached from state 0 once a command letter selects its starting
 * state. The function names keep each handler's original ROM address so the
 * dispatch table below stays faithful; the leading comment names its role.
 * The flash-touching handlers are complete state machines that call the flash
 * leaf routines above (still stubbed).
 */

/* H'001D92. Read command: accumulate one hex digit of the address. */
static void h_1D92(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'001DC8. Read command: fetch the byte and send its high nibble. The window
 * H'204000..H'207FFF is protected and reads back as H'FF. */
static void h_1DC8(void)
{
    u32 a = BOOT_ADDR_ACC;
    if (a >= 0x00204000UL && a < 0x00208000UL)
        BOOT_DATA_20 = 0xFF;
    else
        BOOT_DATA_20 = *(volatile u8 *)a;
    send_hex_nibble((u8)(BOOT_DATA_20 >> 4));
    BOOT_STATE_1E = 0x08;
}

/* H'001E10. Read command: send the low nibble, step the address, and loop
 * until the requested count (BOOT_STATE_1F) is exhausted. */
static void h_1E10(void)
{
    u32 a = BOOT_ADDR_ACC;
    if (a >= 0x00204000UL && a < 0x00208000UL)
        BOOT_DATA_20 = 0xFF;
    else
        BOOT_DATA_20 = *(volatile u8 *)a;
    send_hex_nibble(BOOT_DATA_20);
    BOOT_ADDR_ACC = a + 1;
    if (--BOOT_STATE_1F == 0)
        BOOT_STATE_1E = 0x12;        /* done -> ack 'O' */
    else
        BOOT_STATE_1E = 0x07;        /* next byte */
}

/* H'001E7C. Write command: accumulate one hex digit of the address. */
static void h_1E7C(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'001EB2. Write command: accumulate one hex digit of the data byte. */
static void h_1EB2(void)
{
    if (!rx_ready())
        return;
    BOOT_DATA_20 = (u8)((BOOT_DATA_20 << 4) + hex_read());
}

/* H'001EDC. Write command: store the byte, verify by read-back, and for the
 * streaming write ('W', count H'FF) advance and take the next byte. */
static void h_1EDC(void)
{
    BOOT_STATE_1E = 0x13;                        /* assume NAK 'N' */
    *(volatile u8 *)BOOT_ADDR_ACC = BOOT_DATA_20;
    if (*(volatile u8 *)BOOT_ADDR_ACC == BOOT_DATA_20)
        BOOT_STATE_1E = 0x12;                    /* verified -> ack 'O' */
    if (BOOT_STATE_1F == 0xFF) {
        BOOT_ADDR_ACC = BOOT_ADDR_ACC + 1;
        BOOT_DATA_20 = 0;
        BOOT_STATE_1E = 0x0F;                    /* next data byte */
    }
}

/* H'001F3A / H'001F4C / H'001F5E. Acknowledge and return to idle. */
static void h_1F3A(void) { sci_putchar('O'); BOOT_STATE_1E = 0; }
static void h_1F4C(void) { sci_putchar('N'); BOOT_STATE_1E = 0; }
static void h_1F5E(void) { sci_putchar('V'); BOOT_STATE_1E = 0; }

/* H'001F70. Baud command: accumulate one hex digit of the new divisor. */
static void h_1F70(void)
{
    if (!rx_ready())
        return;
    BOOT_DATA_20 = (u8)((BOOT_DATA_20 << 4) + hex_read());
}

/* H'001F9A. Baud command: apply the new divisor, re-announce, and confirm the
 * host is still there. If the handshake fails, fall back to the default
 * divisor (H'11) and keep announcing until it answers. */
static void h_1F9A(void)
{
    sci_set_bitrate(BOOT_DATA_20);
    delay(500);
    boot_init_06D6();                            /* re-announce "BOS" */
    if (app_check_16F0() == 0) {
        sci_set_bitrate(0x11);
        do {
            boot_init_06D6();
        } while (app_check_16F0() == 0);
    }
    BOOT_STATE_1E = 0;
}

/* H'001FD6 / H'001FF4. Version command: send the BIOS version byte as two hex
 * digits (high nibble first). */
static void h_1FD6(void)
{
    send_hex_nibble((u8)(BIOS_VERSION >> 4));
    BOOT_STATE_1E = 0x33;
}
static void h_1FF4(void)
{
    send_hex_nibble(BIOS_VERSION);
    BOOT_STATE_1E = 0;
}

/* H'00200A. Reset the module. */
static void h_200A(void)
{
    disable_interrupts();
    delay(10);
    boot_reset();                                /* does not return */
}

/* H'00201E. Extra acknowledge ('O') then idle. */
static void h_201E(void)
{
    sci_putchar('O');
    BOOT_STATE_1E = 0;
}

/* H'002030. Identify command: send the three sign-on strings (originally at
 * H'000110, H'000127 and H'00013A). */
static void h_2030(void)
{
    send_string("BERNINA Electronic AG\r");      /* H'000110 */
    send_string("BiosVersion: 1.43\r");          /* H'000127 */
    send_string("Sep 00\r");                     /* H'00013A */
    BOOT_STATE_1E = 0;
}

/* H'00205A. Download command: choose a bank ('B') or sector ('S') download. */
static void h_205A(void)
{
    u8 c;
    if (!rx_ready())
        return;
    c = sci_getchar();
    if (c == 'B') {
        sci_putchar('B');
        BOOT_STATE_1E = 0x64;
    } else if (c == 'S') {
        sci_putchar('S');
        BOOT_STATE_1E = 0x6E;
    } else {
        BOOT_STATE_1E = 0x13;                    /* NAK 'N' */
    }
}

/* H'00209C. Bank download: accumulate one hex digit of the bank address. */
static void h_209C(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'0020D2. Bank download: place the bank at (addr & FFFF) << 16, identify the
 * device and hand the stream to the matching flash download path. */
static void h_20D2(void)
{
    u32 addr = (BOOT_ADDR_ACC & 0xFFFFUL) << 16;
    u8  code;
    BOOT_ADDR_ACC = addr;
    code = flash_identify(addr);
    if (code == 0x01)
        download_stream_a4(addr);
    else if (code >= 0x06 && code <= 0x09)
        download_stream_amd(addr);
    else if (code == 0x02)
        download_stream_02(addr);
    else if (code == 0x0C)
        download_stream_0c(addr);
    else if (code == 0x0B)
        download_stream_0b(addr);
    else if (code == 0x0D)
        download_stream_0d(addr);
    else {
        BOOT_STATE_1E = 0x14;                    /* no device -> ack 'V' */
        return;
    }
    BOOT_STATE_1E = 0;
}

/* H'0021A8. Sector download: accumulate one hex digit of the sector address. */
static void h_21A8(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'0021DE. Sector download: place the sector at addr << 8, identify the
 * device and hand the stream to the matching page-download path. */
static void h_21DE(void)
{
    u32 addr = BOOT_ADDR_ACC << 8;
    u8  code;
    BOOT_ADDR_ACC = addr;
    code = flash_identify(addr);
    if (code == 0x0C)
        download_page_0c(addr);
    else if (code == 0x01)
        download_page_a4(addr);
    else if (code == 0x0A)
        download_ram(addr);
    else {
        BOOT_STATE_1E = 0x14;                    /* no device -> ack 'V' */
        return;
    }
    BOOT_STATE_1E = 0;
}

/* H'002254. Flash-byte command: accumulate one hex digit of the address. */
static void h_2254(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'00228A. Flash-byte command: accumulate one hex digit of the data byte. */
static void h_228A(void)
{
    if (!rx_ready())
        return;
    BOOT_DATA_20 = (u8)((BOOT_DATA_20 << 4) + hex_read());
}

/* H'0022B4. Flash-byte command: read-modify-write one byte of a flash page.
 * The page is loaded into the RAM buffer at FLASH_PAGE_BUF, the byte patched
 * at its offset, then the page programmed back for the identified device. */
static void h_22B4(void)
{
    u8 code;
    disable_interrupts();
    code = flash_identify(BOOT_ADDR_ACC);
    if (code == 0x01) {
        flash_page_load(BOOT_ADDR_ACC);
        *(volatile u8 *)(FLASH_PAGE_BUF + (BOOT_ADDR_ACC & 0xFF)) = BOOT_DATA_20;
        BOOT_STATE_1E = (flash_page_program(BOOT_ADDR_ACC) == 1) ? 0x12 : 0x14;
    } else if (code == 0x0C) {
        flash_page_load(BOOT_ADDR_ACC);
        *(volatile u8 *)(FLASH_PAGE_BUF + (BOOT_ADDR_ACC & 0xFF)) = BOOT_DATA_20;
        BOOT_STATE_1E = (flash_page_program_c(BOOT_ADDR_ACC) == 1) ? 0x12 : 0x14;
    } else {
        BOOT_STATE_1E = 0x14;
    }
    enable_interrupts();
}

/* H'002380. Modify command: accumulate one hex digit of the address. */
static void h_2380(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'0023B6. Modify command: load the target page into the RAM buffer and go to
 * the data-entry state for the identified device. */
static void h_23B6(void)
{
    u8 code;
    disable_interrupts();
    code = flash_identify(BOOT_ADDR_ACC);
    if (code == 0x01) {
        flash_page_load(BOOT_ADDR_ACC);
        BOOT_STATE_1E++;                         /* -> H'93 data entry */
    } else if (code == 0x0C) {
        flash_page_load(BOOT_ADDR_ACC);
        BOOT_STATE_1E = 0x97;                    /* -> 0x0C-part data entry */
    } else {
        BOOT_STATE_1E = 0x14;
    }
    enable_interrupts();
}

/* H'002410. Modify command: accumulate one hex digit of a data byte; a non-hex
 * character (H'96) ends the block. */
static void h_2410(void)
{
    if (!rx_ready())
        return;
    BOOT_DATA_20 = (u8)((BOOT_DATA_20 << 4) + hex_digit_or(0x96));
}

/* H'00243A. Modify command: store the byte into the page buffer; when the page
 * fills, program it and load the next one. */
static void h_243A(void)
{
    *(volatile u8 *)(FLASH_PAGE_BUF + (BOOT_ADDR_ACC & 0xFF)) = BOOT_DATA_20;
    BOOT_ADDR_ACC = BOOT_ADDR_ACC + 1;
    if ((BOOT_ADDR_ACC & 0xFF) == 0) {
        disable_interrupts();
        flash_page_program(BOOT_ADDR_ACC - 1);
        enable_interrupts();
        BOOT_STATE_1E = 0x92;                    /* load next page */
    } else {
        BOOT_STATE_1E = 0x93;                    /* next data byte */
    }
}

/* H'0024A0. Modify command: program the final (partial) page and finish. */
static void h_24A0(void)
{
    disable_interrupts();
    flash_page_program(BOOT_ADDR_ACC - 1);
    enable_interrupts();
    BOOT_STATE_1E = 0;
}

/* H'0024C2. Modify command (0x0C part): accumulate a data digit; H'9A ends. */
static void h_24C2(void)
{
    if (!rx_ready())
        return;
    BOOT_DATA_20 = (u8)((BOOT_DATA_20 << 4) + hex_digit_or(0x9A));
}

/* H'0024EC. Modify command (0x0C part): store the byte; program a full page. */
static void h_24EC(void)
{
    *(volatile u8 *)(FLASH_PAGE_BUF + (BOOT_ADDR_ACC & 0xFF)) = BOOT_DATA_20;
    BOOT_ADDR_ACC = BOOT_ADDR_ACC + 1;
    if ((BOOT_ADDR_ACC & 0xFF) == 0) {
        disable_interrupts();
        flash_page_program_c(BOOT_ADDR_ACC - 1);
        enable_interrupts();
        BOOT_STATE_1E = 0x92;
    } else {
        BOOT_STATE_1E = 0x97;
    }
}

/* H'002552. Modify command (0x0C part): program the final page and finish. */
static void h_2552(void)
{
    disable_interrupts();
    flash_page_program_c(BOOT_ADDR_ACC - 1);
    enable_interrupts();
    BOOT_STATE_1E = 0;
}

/* H'002574. Confirm command: expect 'Q', echo it and set the confirmed bit
 * (bit 2 of CHAN_SELECTION). */
static void h_2574(void)
{
    if (!rx_ready())
        return;
    if (sci_getchar() == 'Q') {
        sci_putchar('Q');
        CHAN_SELECTION |= 0x04;
        BOOT_STATE_1E = 0;
    } else {
        BOOT_STATE_1E = 0x13;
    }
}

/* H'0025AC / H'0025DA / H'002608. 'TrME' escape sequence: after the command
 * letter 'T', expect 'r', then 'M', then 'E'. On 'E' the module pauses and
 * switches the active channel to SCI1. */
static void h_25AC(void)
{
    if (!rx_ready())
        return;
    if (sci_getchar() == 'r') {
        sci_putchar('r');
        BOOT_STATE_1E = 0xBF;
    } else {
        BOOT_STATE_1E = 0x13;
    }
}
static void h_25DA(void)
{
    if (!rx_ready())
        return;
    if (sci_getchar() == 'M') {
        sci_putchar('M');
        BOOT_STATE_1E = 0xC0;
    } else {
        BOOT_STATE_1E = 0x13;
    }
}
static void h_2608(void)
{
    if (!rx_ready())
        return;
    if (sci_getchar() == 'E') {
        sci_putchar('E');
        delay(100);
        BOOT_STATE_1E = 0;
        CHAN_SELECTION &= (u8)~CHAN_SCI0;        /* select SCI1 */
    } else {
        BOOT_STATE_1E = 0x13;
    }
}

/* H'002648. Checksum command: accumulate one hex digit of the start address. */
static void h_2648(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'00267E. Checksum command: stash the start address in the page-buffer slot
 * and start collecting the byte count. */
static void h_267E(void)
{
    *(volatile u32 *)FLASH_PAGE_BUF = BOOT_ADDR_ACC;
    BOOT_ADDR_ACC = 0;
    BOOT_STATE_1E = 0xCF;
}

/* H'0026A8. Checksum command: accumulate one hex digit of the byte count. */
static void h_26A8(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'0026DE. Checksum command: sum the region. The protected window
 * H'204000..H'207FFF answers with the fixed value H'AFAFAFAF. */
static void h_26DE(void)
{
    u32 start = *(volatile u32 *)FLASH_PAGE_BUF;
    if (start >= 0x00204000UL && start < 0x00208000UL)
        BOOT_ADDR_ACC = 0xAFAFAFAFUL;
    else
        BOOT_ADDR_ACC = byte_sum((const u8 *)start, BOOT_ADDR_ACC);
    BOOT_STATE_1E++;                             /* -> H'D6, emit the sum */
}

/* H'002742..H'00283E. Checksum command: send the 32-bit sum as eight hex
 * digits, most-significant nibble first, then acknowledge with 'O'. The ROM
 * emits some of these nibbles by shifting the accumulator and a couple by
 * reading the middle bytes of the long word, and bundles a few into one
 * service pass; the eight handlers here each emit one nibble per pass, which
 * puts exactly the same eight characters on the wire. */
static void h_2742(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >> 28)); BOOT_STATE_1E++; }
static void h_276A(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >> 24)); BOOT_STATE_1E++; }
static void h_2792(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >> 20)); BOOT_STATE_1E++; }
static void h_27BA(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >> 16)); BOOT_STATE_1E++; }
static void h_27DA(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >> 12)); BOOT_STATE_1E++; }
static void h_27FE(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >>  8)); BOOT_STATE_1E++; }
static void h_2816(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC >>  4)); BOOT_STATE_1E++; }
static void h_283E(void) { send_hex_nibble((u8)(BOOT_ADDR_ACC));       BOOT_STATE_1E = 0x12; }

/* H'002854. Go command: start the loaded application through the alternate
 * entry vector. Does not return. */
static void h_2854(void)
{
    BOOT_STATE_1E = 0;
    app_enter_alt();
}

/* H'002864. Halt command: mask interrupts and keep running the service loop
 * forever (the machine stays in the download monitor). */
static void h_2864(void)
{
    BOOT_STATE_1E = 0;
    disable_interrupts();
    for (;;)
        serial_service();
}

/* H'002876. Dump command: accumulate one hex digit of the address. */
static void h_2876(void)
{
    if (!rx_ready())
        return;
    BOOT_ADDR_ACC = (BOOT_ADDR_ACC << 4) + hex_read();
}

/* H'0028AA. Dump command: send 256 raw bytes from the address, then ack 'O'. */
static void h_28AA(void)
{
    u8 i;
    BOOT_DATA_20 = 0;
    do {
        i = BOOT_DATA_20;
        sci_putchar(*(volatile u8 *)(BOOT_ADDR_ACC + i));
        BOOT_DATA_20 = (u8)(i + 1);
    } while (BOOT_DATA_20 != 0);
    BOOT_STATE_1E = 0x12;
}

/* H'001BE8. State 0: parse one command letter and move to that command's
 * starting state. The command set is G H I J K L M N P R S T V W X Y Z r w
 * (letter table at H'001C1F, dispatched through the small jump table at
 * H'001C32). An unknown letter is NAKed with 'Q'; 'K' just acks with 'O'
 * without changing state; 'S' starts the loaded application straight away.
 * Every command echoes its ack letter, then the address accumulator and the
 * data byte are cleared. Nothing happens unless a byte is already waiting. */
static void state0_cmd(void)
{
    u8 cmd, ack;

    if (!rx_ready())
        return;

    cmd = sci_getchar();
    ack = cmd;

    switch (cmd) {
    case 'G': BOOT_STATE_1E = 0xA0; break;
    case 'H': BOOT_STATE_1E = 0xE6; break;
    case 'I': BOOT_STATE_1E = 0x50; break;
    case 'J': BOOT_STATE_1E = 0x28; break;
    case 'K': ack = 'O';            break;   /* ack only, no state change */
    case 'L': BOOT_STATE_1E = 0xC8; BOOT_ADDR_ACC = 0; break;
    case 'M': BOOT_STATE_1E = 0x8C; break;
    case 'N': BOOT_STATE_1E = 0xF0; break;
    case 'P': BOOT_STATE_1E = 0x5A; break;
    case 'R': BOOT_STATE_1E = 0x01; BOOT_STATE_1F = 0x20; break;
    case 'S':                                /* run the application */
        sci_putchar('S');
        delay(10);
        app_enter();                         /* does not return */
        return;
    case 'T': BOOT_STATE_1E = 0xBE; break;
    case 'V': BOOT_STATE_1E = 0x32; break;
    case 'W': BOOT_STATE_1E = 0x09; BOOT_STATE_1F = 0xFF; break;
    case 'X': BOOT_STATE_1E = 0x3C; break;
    case 'Y': BOOT_STATE_1E = 0xB4; break;
    case 'Z': BOOT_STATE_1E = 0x79; break;
    case 'r': BOOT_STATE_1E = 0x01; BOOT_STATE_1F = 0x01; break;
    case 'w': BOOT_STATE_1E = 0x09; BOOT_STATE_1F = 0x01; break;
    default:  ack = 'Q';            break;   /* unknown command */
    }

    sci_putchar(ack);
    BOOT_ADDR_ACC = 0;
    BOOT_DATA_20 = 0;
}

/* H'0017CA. The dispatcher. Do nothing until the transmitter is free and the
 * line is clean, then run the handler for the current state. A state above
 * H'F6 (and every unused slot in the table) resets the state to H'13. */
void serial_service(void)
{
    u8 state;

    if (tx_ready() == 0)
        return;
    if (sci_status() != 1)
        return;

    state = BOOT_STATE_1E;
    if (state > 0xF6) {
        BOOT_STATE_1E = 0x13;
        return;
    }

    switch (state) {
    case 0x00:                     state0_cmd(); break;
    case 0x01: case 0x02: case 0x03:
    case 0x04: case 0x05: case 0x06:            h_1D92(); break;
    case 0x07:                                  h_1DC8(); break;
    case 0x08:                                  h_1E10(); break;
    case 0x09: case 0x0A: case 0x0B:
    case 0x0C: case 0x0D: case 0x0E:            h_1E7C(); break;
    case 0x0F: case 0x10:                       h_1EB2(); break;
    case 0x11:                                  h_1EDC(); break;
    case 0x12:                                  h_1F3A(); break;
    case 0x13:                                  h_1F4C(); break;
    case 0x14:                                  h_1F5E(); break;
    case 0x28: case 0x29:                       h_1F70(); break;
    case 0x2A:                                  h_1F9A(); break;
    case 0x32:                                  h_1FD6(); break;
    case 0x33:                                  h_1FF4(); break;
    case 0x3C:                                  h_200A(); break;
    case 0x46:                                  h_201E(); break;
    case 0x50:                                  h_2030(); break;
    case 0x5A:                                  h_205A(); break;
    case 0x64: case 0x65:                       h_209C(); break;
    case 0x66:                                  h_20D2(); break;
    case 0x6E: case 0x6F: case 0x70: case 0x71: h_21A8(); break;
    case 0x72:                                  h_21DE(); break;
    case 0x79: case 0x7A: case 0x7B:
    case 0x7C: case 0x7D: case 0x7E:            h_2254(); break;
    case 0x7F: case 0x80:                       h_228A(); break;
    case 0x81:                                  h_22B4(); break;
    case 0x8C: case 0x8D: case 0x8E:
    case 0x8F: case 0x90: case 0x91:            h_2380(); break;
    case 0x92:                                  h_23B6(); break;
    case 0x93: case 0x94:                       h_2410(); break;
    case 0x95:                                  h_243A(); break;
    case 0x96:                                  h_24A0(); break;
    case 0x97: case 0x98:                       h_24C2(); break;
    case 0x99:                                  h_24EC(); break;
    case 0x9A:                                  h_2552(); break;
    case 0xA0:                                  h_2854(); break;
    case 0xB4:                                  h_2574(); break;
    case 0xBE:                                  h_25AC(); break;
    case 0xBF:                                  h_25DA(); break;
    case 0xC0:                                  h_2608(); break;
    case 0xC8: case 0xC9: case 0xCA:
    case 0xCB: case 0xCC: case 0xCD:            h_2648(); break;
    case 0xCE:                                  h_267E(); break;
    case 0xCF: case 0xD0: case 0xD1:
    case 0xD2: case 0xD3: case 0xD4:            h_26A8(); break;
    case 0xD5:                                  h_26DE(); break;
    case 0xD6:                                  h_2742(); break;
    case 0xD7:                                  h_276A(); break;
    case 0xD8:                                  h_2792(); break;
    case 0xD9:                                  h_27BA(); break;
    case 0xDA:                                  h_27DA(); break;
    case 0xDB:                                  h_27FE(); break;
    case 0xDC:                                  h_2816(); break;
    case 0xDD:                                  h_283E(); break;
    case 0xE6:                                  h_2864(); break;
    case 0xF0: case 0xF1: case 0xF2:
    case 0xF3: case 0xF4: case 0xF5:            h_2876(); break;
    case 0xF6:                                  h_28AA(); break;
    default:                                    BOOT_STATE_1E = 0x13; break;
    }
}

/* ---- the boot decision, H'002984 --------------------------------------
 * Structure verified against the disassembly. An application is taken to be
 * present only when the first check is not 1 and the second is not zero;
 * otherwise the module announces 'M' and runs the download service forever.
 * On success it announces 'N' and hands over.
 */
void boot_main(void)
{
    boot_init_2942();
    boot_init_06D6();

    if (app_check_16F0() != 1 && app_check_28FA() != 0) {
        /* application present */
        CHAN_SELECTION &= (u8)~BOOT_FAILED_FLAG;
        sci_putchar('N');
        delay(10);
        app_enter();                 /* does not return */
        return;
    }

    /* no application: run the download protocol */
    sci_putchar('M');
    delay(10);
    CHAN_SELECTION |= BOOT_FAILED_FLAG;
    for (;;)
        serial_service();
}
