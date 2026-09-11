/* H'22D3F8, the hub, rebuilt in C.
 *
 * frame_command_run calls this once a pass, and it is where the frame's
 * work actually happens: it walks the step cursor forward, turns each step
 * into the drawing coordinates, hands them to whichever of six arms the
 * mode bits select, and decides whether the pass is finished.
 *
 * The three words the caller points it at are its only argument and its
 * only answer. It clears the first on the way in, and the arms below write
 * a NEGATIVE value there to say the pass has to stop.
 *
 * Two loops, and neither is a `for`:
 *
 *   outer   H'22D472  one colour block. Re-entered while the pass is not
 *                     finished (R3 clear) or the block had commands in it
 *                     (E3 set), and left through H'04E75A.
 *   inner   H'22D5D8  one step. Re-entered until the cursor overtakes where
 *                     it started, runs past H'04E69A, or the block index at
 *                     H'05BE04 goes past a thousand.
 *
 * The block index is the same expression fourteen times over:
 *
 *   (H'05BE04 << 3) + (H'05BE02 << 2)   in SIXTEEN bits, then sign-extended
 *
 * -- eight bytes per colour and four per pass within it -- and it indexes
 * six parallel tables: H'04EAFA and H'050A3A (the drawing coordinates),
 * H'059EB6 and H'05297A (what the two arms compute), and H'0548BA (the
 * turn between one step and the next).
 *
 * Still original, reached natively: H'2237BC,
 * H'22952A. H'220BB0 is plan_arm in app_arm.c.
 */

#include "app_native.h"

/* H'05BE02 and H'05BE04 are the pass and the colour block. cursor_advance
 * (H'2276EE) takes their ADDRESSES and moves them on, so this has to be
 * recomputed at every use rather than kept -- which is what the original
 * does. */
static u32 blk_ix(void)
{
    return (u32)(s32)(s16)(u16)((u16)((u16)REG16(0x0005BE04UL) << 3)
                                + (u16)((u16)REG16(0x0005BE02UL) << 2));
}

/* ---- H'223DD4: which arm a new run starts in -----------------------------
 *
 * The fourth of the hub's four arms, taken when no run is under way: it
 * decides which of the other three the NEXT step belongs to, by raising
 * one of their flags. It has no frame at all -- only the caller's answer
 * word, saved on entry and written H'FFFF on one path out.
 *
 *   H'04E69E  satin     the turn is close to pi (a reversal) and this
 *                       step's span is within a ratio and a difference of
 *                       the last one's
 *   H'04E6A2  outline   a reversal that is not a satin step, and closer
 *                       still to pi (H'05EE12)
 *   H'04E70A  the too-sharp arm, from the offset H'220B20 measures
 *   H'04E69C  stitch-place, when the turn is NOT near pi and the span is
 *                       within H'05EDFE of the last one
 *
 * A reversal also shifts the point history down by one, before anything
 * is measured. On the way out, a run that started in the outline or
 * too-sharp arm takes its step count from H'04E72C; one that started in
 * satin or stitch-place with H'04E6A0 already set is REFUSED -- its flags
 * go back down, H'04E6F6 gets reason two and the answer word H'FFFF -- and
 * one that started nowhere sets H'04E6A0.
 *
 * The two span tests in the reversal branch are written out twice in the
 * original, once for a span above the last and once below, differing only
 * in which way round the ratio is taken. They are one test here; the
 * calls are the same in the same order either way.
 */
#define CL_IX()      ((u32)(s32)(s16)(u16)((u16)(REG16(0x0005BE04UL) << 3) + \
                                           (u16)(REG16(0x0005BE02UL) << 2)))
#define CL_FLAG_IX() ((u32)(s32)(s16)(u16)((u16)(REG16(0x0004E6F4UL) << 2) + \
                                           (u16)(REG16(0x0004E6F2UL) << 1)))

static void mark_start(void)
{
    REG16(0x00056800UL + CL_FLAG_IX()) = 0x0001;
}

void step_classify(u32 out)
{
    REG16(out) = 0;

    if (fp_cmp(fp_subtract(REG32(0x0004E700UL), REG32(0x0004E7CAUL)) &
               0x7FFFFFFFUL, REG32(0x0005EDFAUL)) >= 0)
        goto not_reversal;

    /* A reversal: shift the history down by one. */
    REG16(0x0004E6D0UL) = REG16(0x0004E6D2UL);
    REG32(0x0004E6BAUL) = REG32(0x0004E6BEUL);
    REG32(0x0004E6C6UL) = REG32(0x0004E6CAUL);
    REG32(0x0004E714UL) = REG32(0x0004E718UL);
    REG16(0x0004E73CUL) = REG16(0x0004E6D2UL);
    REG16(0x0004E6D2UL) = (u16)(REG16(0x0004E6D8UL) - 1);
    REG32(0x0004E6BEUL) = REG32(0x0004E6DAUL);
    REG32(0x0004E6CAUL) = REG32(0x0004E6DEUL);
    REG32(0x0004E718UL) = REG32(0x0004E71CUL);
    offset_from_step(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                     REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                     REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), 0x0004E732UL);
    REG32(0x0004E706UL) = REG32(0x0004E6E2UL);

    if (!(fp_cmp(REG32(0x00059EB6UL + CL_IX()), REG32(0x0004E6E2UL)) > 0)) {
        if (!(fp_cmp(fp_divide(REG32(0x00059EB6UL + CL_IX()),
                               REG32(0x0004E6E2UL)),
                     REG32(0x0005EE2EUL)) > 0))
            goto try_outline;
    } else {
        if (!(fp_cmp(fp_divide(REG32(0x0004E6E2UL),
                               REG32(0x00059EB6UL + CL_IX())),
                     REG32(0x0005EE2EUL)) > 0))
            goto try_outline;
    }
    if (!(fp_cmp(fp_subtract(REG32(0x00059EB6UL + CL_IX()),
                             REG32(0x0004E6E2UL)) & 0x7FFFFFFFUL,
                 REG32(0x0005EE2AUL)) < 0))
        goto try_outline;

    REG16(0x0004E69EUL) = 0x0001;           /* satin */
    mark_start();
    REG16(0x0004E6D4UL) = (u16)(REG16(0x0004E6D4UL) + 1);
    goto tail;

try_outline:
    if (fp_cmp(fp_subtract(REG32(0x0004E700UL), REG32(0x0004E7CAUL)) &
               0x7FFFFFFFUL, REG32(0x0005EE12UL)) < 0) {
        REG16(0x0004E6A2UL) = 0x0001;       /* outline */
        REG16(0x0004E6D4UL) = (u16)(REG16(0x0004E6D4UL) + 1);
        mark_start();
        goto tail;
    }

sharp:
    offset_from_step(REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                     REG32(0x0004E6BEUL), REG32(0x0004E6CAUL),
                     REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E728UL);
    if (fp_cmp(REG32(0x00059EB6UL + CL_IX()), REG32(0x0005EE16UL)) < 0 &&
        fp_cmp(REG32(0x0004E728UL), REG32(0x0005EE1AUL)) < 0)
        REG16(0x0004E70AUL) = 0x0001;       /* too sharp */
    goto tail;

not_reversal:
    if (!(fp_cmp(REG32(0x0004E700UL), REG32(0x0005EE06UL)) < 0) &&
        fp_cmp(fp_subtract(REG32(0x0004E7D2UL), REG32(0x0005EE06UL)),
               REG32(0x0004E700UL)) >= 0)
        goto tail;
    if (fp_cmp(fp_subtract(REG32(0x00059EB6UL + CL_IX()),
                           REG32(0x0004E6E2UL)) & 0x7FFFFFFFUL,
               REG32(0x0005EDFEUL)) < 0) {
        REG16(0x0004E69CUL) = 0x0001;       /* stitch place */
        REG32(0x0004E6F8UL) = REG32(0x000548BAUL + CL_IX());
        goto tail;
    }
    goto sharp;

tail:
    if (REG16(0x0004E6A2UL) != 0 || REG16(0x0004E70AUL) != 0) {
        REG16(0x0004E6D6UL) = REG16(0x0004E72CUL);
        return;
    }
    if (REG16(0x0004E69CUL) != 0 || REG16(0x0004E69EUL) != 0) {
        if (REG16(0x0004E6A0UL) == 0)
            return;
        REG16(0x0004E6F6UL) = 0x0002;
        REG16(0x0004E69CUL) = 0;
        REG16(0x0004E69EUL) = 0;
        REG16(out) = 0xFFFF;
        return;
    }
    REG16(0x0004E6A0UL) = 0x0001;
}


/* ---- H'2259D6: the stitch-place arm --------------------------------------
 *
 * The arm the hub takes when a place run is under way (H'04E69C set). It
 * decides whether the step in hand keeps the run going, converts it into
 * an outline or too-sharp run, or breaks it. Its only frame is a scratch
 * float and the caller's answer word, saved on the way in and written
 * H'FFFF on the break; the SP-tracker found nothing else, so there is no
 * offset here to misread the way plan_sweep's were.
 *
 * The first three tests all have the same shape: a value made absolute and
 * asked whether it is near zero OR near 2*pi -- outside a band E either
 * side of the wrap. H'04E720 is the turn less the placed length; H'04E700
 * is the turn; and a third quantity is the turn against a per-step angle
 * (H'05EE0E if H'04E6A8 is set, else 5 * H'04E7DA). Only the last of the
 * three, on the way through, counts a "far" step in H'04E704.
 *
 * Then, unless H'04E6A8 marks a command step, the span at H'059EB6 is
 * checked against the last one (H'04E6E2): within H'05EDFE and within a
 * factor of two keeps the run going, and the routine returns with the
 * answer word still zero. Otherwise it drops through to `decide`.
 *
 * `decide` is shared with a run that has already gone too far
 * (H'04E704 >= 1 sends it straight to the break). It shifts the history
 * down, measures the closing angle, and:
 *   - if the closing angle is within H'05EE12 of pi AND at least the
 *     double H'3F50624D_D2F1A9FC (0.001) off pi, ACCEPTS as an outline
 *     run: it plants the angle, raises H'04E6A2, and shifts again;
 *   - otherwise it measures the offset (H'220B20) and raises the too-sharp
 *     flag H'04E70A if the span and the offset are both under bound;
 *   - and on the break it leaves reason one in H'04E6F6.
 *
 * step_angle, step_length and offset_from_step are all C; nothing this
 * calls is native.
 */
#define PL_TURN_IX() ((u32)(s32)(s16)(u16)((u16)(REG16(0x0004E6F4UL) << 3) + \
                                           (u16)(REG16(0x0004E6F2UL) << 2)))

/* |v| lies outside a band `edge` either side of the 0/2*pi wrap. */
static int near_wrap(u32 v, u32 edge)
{
    return fp_cmp(v, edge) < 0 ||
           fp_cmp(fp_subtract(REG32(0x0004E7D2UL), edge), v) < 0;
}

void step_place(u32 out)
{
    u32 f0;

    REG16(out) = 0;

    REG32(0x0004E720UL) =
        fp_subtract(REG32(0x000548BAUL + CL_IX()), REG32(0x0004E6F8UL)) &
        0x7FFFFFFFUL;
    if (!near_wrap(REG32(0x0004E720UL), REG32(0x0005EE06UL)))
        goto decide;

    REG32(0x0004E6F8UL) = REG32(0x000548BAUL + CL_IX());
    if (!near_wrap(REG32(0x0004E700UL), REG32(0x0005EDF6UL)))
        goto decide;

    if (REG16(0x0004E6A8UL) != 0)
        f0 = REG32(0x0005EE0EUL);
    else
        f0 = fp_multiply(REG32(0x0004E7DAUL), 0x40A00000UL);   /* x5 */
    if (!near_wrap(REG32(0x0004E700UL), f0))
        REG16(0x0004E704UL) = (u16)(REG16(0x0004E704UL) + 1);

    if (REG16(0x0004E6A8UL) != 0)
        goto keep;

    if (!(fp_cmp(fp_subtract(REG32(0x00059EB6UL + CL_IX()),
                             REG32(0x0004E6E2UL)) & 0x7FFFFFFFUL,
                 REG32(0x0005EDFEUL)) <= 0))
        goto decide;

    if (fp_cmp(REG32(0x00059EB6UL + CL_IX()), REG32(0x0004E6E2UL)) > 0) {
        if (fp_cmp(fp_divide(REG32(0x0004E6E2UL),
                             REG32(0x00059EB6UL + CL_IX())),
                   0x3F000000UL) >= 0)
            goto keep;
        goto decide;
    }
    if (fp_cmp(fp_divide(REG32(0x00059EB6UL + CL_IX()), REG32(0x0004E6E2UL)),
               0x3F000000UL) >= 0)
        goto keep;
    goto decide;

decide:
    if ((s16)REG16(0x0004E704UL) >= 1)
        goto brk;

    REG16(0x0004E6D6UL) = (u16)(REG16(0x0004E6D8UL) - 1);
    step_angle(REG32(0x0004EB06UL), REG32(0x00050A46UL),
               REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E724UL);

    REG32(0x0004E720UL) = fp_subtract(REG32(0x0004E6E6UL), REG32(0x0004E724UL));
    if ((s32)REG32(0x0004E720UL) < 0)
        REG32(0x0004E720UL) =
            fp_add_sub(REG32(0x0004E720UL), REG32(0x0004E7D2UL));

    if (fp_cmp(fp_subtract(REG32(0x0004E720UL) & 0x7FFFFFFFUL,
                           REG32(0x0004E7CAUL)) & 0x7FFFFFFFUL,
               REG32(0x0005EE12UL)) >= 0)
        goto sharp;

    {
        u32 dv[2];
        const u32 dk[2] = { 0x3F50624DUL, 0xD2F1A9FCUL };

        d_from_float(dv, fp_subtract(REG32(0x0004E720UL) & 0x7FFFFFFFUL,
                                     REG32(0x0004E7CAUL)) & 0x7FFFFFFFUL);
        if (!nat_dcmp_ge((u32)dv, (u32)dk))
            goto brk;
    }

    /* Accept as an outline run. */
    REG32(0x0005BDF6UL + PL_TURN_IX()) = REG32(0x0004E720UL);
    REG16(0x0004E6A2UL) = 0x0001;
    REG16(0x0004E6D4UL) = (u16)(REG16(0x0004E6D4UL) + 1);
    REG16(0x0004E6D0UL) = REG16(0x0004E6D2UL);
    REG32(0x0004E6BAUL) = REG32(0x0004E6BEUL);
    REG32(0x0004E6C6UL) = REG32(0x0004E6CAUL);
    REG16(0x0004E73CUL) = REG16(0x0004E6D2UL);
    REG16(0x0004E6D2UL) = (u16)(REG16(0x0004E6D8UL) - 1);
    REG16(0x00056800UL + CL_FLAG_IX()) = 0x0001;
    REG32(0x0004E6BEUL) = REG32(0x0004E6DAUL);
    REG32(0x0004E6CAUL) = REG32(0x0004E6DEUL);
    step_angle(REG32(0x0004EB06UL), REG32(0x00050A46UL),
               REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E718UL);
    step_length(REG32(0x0004E6BAUL), REG32(0x0004E6C6UL),
                REG32(0x0004E6BEUL), REG32(0x0004E6CAUL), 0x0004E706UL);
    goto keep;

sharp:
    offset_from_step(REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                     REG32(0x0004EB06UL), REG32(0x00050A46UL),
                     REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), 0x0004E728UL);
    if (fp_cmp(REG32(0x00059EB6UL + CL_IX()), REG32(0x0005EE16UL)) < 0 &&
        fp_cmp(REG32(0x0004E728UL), REG32(0x0005EE1AUL)) < 0) {
        REG16(0x0004E70AUL) = 0x0001;
        goto keep;
    }
    /* Not sharp enough to flag: this arm BREAKS, unlike step_classify's. */

brk:
    REG16(0x0004E6F6UL) = 0x0001;
    REG16(out) = 0xFFFF;

keep:
    return;
}

void frame_hub(u32 blk)
{
    /* The sixteen bytes H'2237BC is handed a pointer to. They have to be
     * one object laid out exactly as the original's frame has them -- a
     * word, a word, and three longwords -- so they are addressed through
     * their base rather than declared as five locals. */
    u16 frame[8];
    const u32 f = (u32)frame;

    s16 r3, e3, e2, i;
    u32 start;

    REG16(blk) = 0;
    e3 = 0;
    REG16(f + 0) = 0;
    r3 = 0;
    start = REG32(0x0005EDCAUL);
    REG32(0x0005EDCAUL) = REG32(0x0005EDEAUL);
    for (e2 = 1; e2 <= 5; e2++)
        REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) = 0x00;
    REG32(f + 12) = 0;
    REG32(f + 8) = 0;
    REG16(0x0004E72CUL) = 0x0002;

outer:
    REG16(f + 0) = 0;
    REG16(0x0005ECF6UL) = 0x0001;
    e3 = 0;
    path_smooth(start, blk);
    block_reset();
    r3 = 0;

    if ((s32)REG32(0x0005ECECUL) >= (s32)0x46EA6000UL) {
        /* Nowhere to draw: the block's coordinates go to zero. */
        REG16(0x0005ECF6UL) = 0;
        REG32(0x0005ECECUL) = 0;
        REG32(0x0005ECF0UL) = 0;
        REG32(0x0004E6DAUL) = 0;
        REG32(0x0004E6DEUL) = 0;
    } else {
        REG32(0x0004EAFAUL + blk_ix()) =
            fp_divide(REG32(0x0005ECECUL), REG32(0x0005EEB4UL));
        REG32(0x00050A3AUL + blk_ix()) =
            fp_divide(REG32(0x0005ECF0UL), REG32(0x0005EEB8UL));
        REG32(0x0004E6DAUL) = REG32(0x0004EAFAUL + blk_ix());
        /* The original keeps the index in a local here and never reads it
         * again; the store is dead and is not reproduced. */
        REG32(0x0004E6DEUL) = REG32(0x00050A3AUL + blk_ix());
        cursor_advance(1, 0x0005BE02UL, 0x0005BE04UL, blk);
        REG16(0x0004E6D8UL) = (u16)(REG16(0x0004E6D8UL) + 1);
        REG16(0x0004E73AUL) = (u16)(REG16(0x0004E73AUL) + 1);
    }

inner:
    /* The cursor has overtaken where the pass started: nothing more to do,
     * but remember whether the block had any commands left in it. */
    if ((s32)REG32(0x0005EDCAUL) > (s32)start) {
        for (e2 = 1; e2 <= 5; e2++)
            if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) != 0)
                e3 = 1;
        goto finished;
    }

    e3 = 0;
    step_cursor_read(0x0005EDCAUL, 0x0004E6EAUL, 0x0004E6EEUL);
    for (e2 = 1; e2 <= 5; e2++) {
        i = (s16)(e2 - 1);
        REG8(0x0004E695UL + (u32)(s32)i) = REG8(0x0004E690UL + (u32)(s32)i);
    }
    REG16(0x0004E75AUL) = 0;

    if (REG8(0x0004E690UL) != 0) {
        for (e2 = 1; e2 <= 5; e2++) {
            if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) == 0x63) {
                REG16(0x0004E75AUL) = 0x0001;
                REG16(0x0005ED02UL) = 0x0001;
                goto after;
            }
        }
    }

    /* Any command at all and the step is not drawn: go round for the next
     * one. H'0002 in the frame says so, and it is cleared again below. */
    REG16(f + 2) = 0x0001;
    for (e2 = 1; e2 <= 5; e2++)
        if (REG8(0x0004E690UL + (u32)(s32)(s16)(e2 - 1)) != 0)
            goto inner;
    REG16(f + 2) = 0x0000;

    REG32(0x0004EAFAUL + blk_ix()) = REG32(0x0004E6EAUL);
    REG32(0x00050A3AUL + blk_ix()) = REG32(0x0004E6EEUL);
    REG16(0x0004E6D8UL) = (u16)(REG16(0x0004E6D8UL) + 1);
    {
        const u16 n = (u16)(REG16(0x0004E73AUL) + 1);
        const u16 limit = REG16(0x0004E72CUL);

        REG16(0x0004E73AUL) = n;
        if (!((s16)n < (s16)limit)) {
            step_length(REG32(0x0004E6DAUL), REG32(0x0004E6DEUL), REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                blk_ix() + 0x00059EB6UL);

            /* H'3DB851EC is 0.09: a step shorter than that is not worth
             * drawing, and which flag it raises depends on whether the
             * pass has run past its own limit. */
            if (REG16(0x0004E6A4UL) == 0
                && (s32)REG32(0x00059EB6UL + blk_ix())
                   < (s32)0x3DB851ECUL) {
                if ((s16)REG16(0x0004E73AUL) > (s16)REG16(0x0004E72CUL))
                    REG16(0x0004E6F6UL) = 0x0001;
                else
                    REG16(0x0004E6A0UL) = 0x0001;
                goto after;
            }

            step_angle(REG32(0x0004E6DAUL), REG32(0x0004E6DEUL),
                       REG32(0x0004E6EAUL), REG32(0x0004E6EEUL),
                       blk_ix() + 0x0005297AUL);
            REG32(0x0004E6E6UL) = REG32(0x0005297AUL + blk_ix());
            REG32(0x0004E74EUL) = REG32(0x0004E74AUL);
            REG32(0x0004E74AUL) = REG32(0x0004E746UL);
            REG32(0x0004E746UL) = REG32(0x0005297AUL + blk_ix());
        }
    }

    if (!((s16)REG16(0x0004E73AUL) > (s16)REG16(0x0004E72CUL))) {
        REG16(0x0004E6D2UL) = (u16)(REG16(0x0004E73AUL) - 1);
        REG32(0x0004E6BEUL) = REG32(0x0004E6DAUL);
        REG32(0x0004E6CAUL) = REG32(0x0004E6DEUL);
        REG32(0x0004E718UL) = REG32(0x0004E71CUL);
        goto step_done;
    }

    /* The turn between the last step and this one, brought back into
     * range by adding a full circle (H'04E7D2 is 2*pi) when it comes out
     * negative. H'04E700 keeps its size without the sign. */
    REG32(0x000548BAUL + blk_ix()) =
        fp_subtract(REG32(0x0004E6E6UL), REG32(0x0004E71CUL));
    if ((s32)REG32(0x000548BAUL + blk_ix()) < 0) {
        const u32 k = blk_ix();
        REG32(0x000548BAUL + k) = fp_add_sub(REG32(0x000548BAUL + k),
                                             REG32(0x0004E7D2UL));
    }
    REG32(0x0004E700UL) = REG32(0x000548BAUL + blk_ix()) & 0x7FFFFFFFUL;

    if (REG16(0x0004EB00UL) == 0)
        goto step_done;

    /* Four arms, and the first one that matches takes the step. */
    if (REG16(0x0004E6A4UL) == 0 && REG16(blk) == 0) {
        if (REG16(0x0004E6A2UL) != 0 || REG16(0x0004E70AUL) != 0)
            outline_step(blk);
        else if (REG16(0x0004E69CUL) != 0)
            step_place(blk);
        else if (REG16(0x0004E69EUL) != 0)
            satin_step(blk);
        else
            step_classify(blk);
    }

    REG16(0x0005ED02UL) = 0;
    if ((s16)REG16(blk) < 0)
        REG16(0x0005ED02UL) = 0x0001;
    if ((s16)REG16(blk) < 0)
        goto after;

step_done:
    if (fp_le(REG32(0x0004E71CUL), REG32(0x0004E7D2UL)))
        REG32(0x0004E6FCUL) = REG32(0x0004E71CUL);

    if (!((s16)REG16(0x0004E73AUL) < (s16)REG16(0x0004E72CUL)))
        REG32(0x0004E71CUL) = REG32(0x0005297AUL + blk_ix());

    REG32(0x0004E6DAUL) = REG32(0x0004E6EAUL);
    REG32(0x0004E6DEUL) = REG32(0x0004E6EEUL);
    REG32(0x0004E6E2UL) = REG32(0x00059EB6UL + blk_ix());
    REG16(0x0004E6F2UL) = REG16(0x0005BE02UL);
    REG16(0x0004E6F4UL) = REG16(0x0005BE04UL);
    cursor_advance(1, 0x0005BE02UL, 0x0005BE04UL, blk);

    if (!((s32)(s16)REG16(0x0004E69AUL) >= (s32)REG32(0x0005EDCAUL)))
        goto finished;
    if ((s16)REG16(0x0005BE04UL) > 0x03E8)
        goto finished;
    goto inner;

finished:
    r3 = 0x0001;

after:
    if (!((s16)REG16(0x0004E6D8UL) > 1))
        return;

    if (e3 == 1 && REG16(0x0004E6D8UL) == 0x0002) {
        REG16(0x0004E69EUL) = 0;
        REG16(0x0004E6A2UL) = 0;
        REG16(0x0004E6A4UL) = 0;
        REG16(f + 0) = 0x0002;
        nat_a(0x22952AUL, 0x00000002UL);
        return;
    }

    if (!((s16)REG16(0x0005ECF6UL) > 0)) {
        REG32(f + 12) = fp_multiply(REG32(0x0004EB06UL), REG32(0x0005EEB4UL));
        REG32(f + 8) = fp_multiply(REG32(0x00050A46UL), REG32(0x0005EEB8UL));
    }

    /* H'2237BC decides the pass's mode and writes it into the frame's
     * first word. Only R6 is read on the way in -- E6 is pushed and
     * restored -- so the high half of ER6, which is left over from the
     * pointer the original had there, is not an argument. */
    nat_stkwl(0x2237BCUL, REG16(f + 2), f, (u32)(u16)r3);

    if (!((s16)REG16(f + 0) > 1))
        REG16(f + 0) = 0x0002;
    if (REG16(0x0004E75AUL) != 0)
        REG16(f + 0) = (u16)(REG16(f + 0) + REG16(0x0004E6F6UL));

    if (REG16(0x0004EB00UL) == 0) {
        nat_a(0x22952AUL, (u32)REG16(f + 0));
        goto measure;
    }
    /* Nothing about the design is scaled, mirrored or outlined, so the
     * plain arm can take it whatever the mode bits say. */
    if (REG16(0x0004E6A4UL) != 0
        && REG32(0x0005EEB4UL) == 0x3F800000UL
        && REG32(0x0005EEB8UL) == 0x3F800000UL
        && REG16(0x0005EE96UL) == 0
        && REG16(0x0005EEA2UL) == 0
        && REG32(0x0005EE9AUL) == 0) {
        nat_a(0x22952AUL, (u32)REG16(f + 0));
        goto measure;
    }
    if (REG16(0x0004E6A2UL) != 0 && REG16(0x0004E754UL) == 0) {
        nat_a(0x22952AUL, (u32)REG16(f + 0));
        goto measure;
    }
    if (REG16(0x0004E69EUL) != 0
        && REG32(0x0005EE84UL) == 0x3F800000UL
        && REG16(0x0005EE96UL) == 0
        && REG16(0x0005EEA2UL) == 0
        && REG32(0x0005EEB4UL) == 0x3F800000UL
        && REG32(0x0005EEB8UL) == 0x3F800000UL
        && REG32(0x0005EE9AUL) == 0) {
        nat_a(0x22952AUL, (u32)REG16(f + 0));
        goto measure;
    }
    if (REG16(0x0004E69CUL) != 0
        && REG32(0x0005EE80UL) == 0x3F800000UL
        && REG32(0x0005EEB4UL) == 0x3F800000UL
        && REG32(0x0005EEB8UL) == 0x3F800000UL) {
        nat_a(0x22952AUL, (u32)REG16(f + 0));
        goto measure;
    }
    if (REG16(0x0004E6A2UL) != 0 || REG16(0x0004E69EUL) != 0)
        plan_arm(f, blk);
    else if (REG16(0x0004E69CUL) != 0)
        stitch_place(REG16(f + 0));
    else
        nat_a(0x22952AUL, (u32)REG16(f + 0));

measure:
    /* Past half the plan, or with commands still pending, the pass is
     * over; short of that, H'04E780 says whether to come round again. */
    if (!((s32)(s16)((s32)(s16)REG16(0x0004E69AUL) / 2)
          > (s32)REG32(0x0005EDCAUL))
        && e3 != 1
        && (REG16(0x0004E756UL) != 0 || REG16(0x0004E75CUL) != 0)) {
        if (REG16(0x0004E75CUL) != 0 && REG16(0x0004E780UL) != 0)
            REG16(0x0004E780UL) = 0;
        else
            REG16(0x0004E780UL) = 0x0001;
        return;
    }

    REG16(0x0004E780UL) = 0;
    if (REG16(0x0004E75AUL) != 0)
        return;
    if (r3 == 0 || e3 == 1)
        goto outer;
}
