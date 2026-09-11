# H'22180A reconstruction dossier

Full reverse-engineering of H'22180A, ready to execute as `curve_fit` (or
similar) in app_hub.c/app_move.c. NOT yet built — this is the analysis a
verified reconstruction stands on. 1,023 instructions, H'22180A–H'2225FC.

Annotated listing (SP-tracked, every @(disp,ER7) shown as `f+NN`) is
regenerated with:
    dart run tool/disasm.dart <dump> --start 22180A --count 1100 --out /tmp/d.txt
    head -1023 /tmp/d.txt | python3 /tmp/spannot.py /dev/stdin

## What it is
The straight-run segment fitter the plan machinery calls (callers:
plan_sweep at H'22BCCC/BDD0/BE3C/BE92 via nat_stk4lw, and H'21EDD0/21EE14).
It builds a working set of up to five point/vector slots, hands them to the
native fitter H'226C12, then loops (pass R2 = 1..2, ring index at f+00
walked mod R1=5) calling the sub-fitters, accumulating a result, and
finally emits via H'220C3A.

## Arguments (module ABI: ER6 + stacked; caller pushes word first)
Post-prologue frame offsets (28 bytes of pushed regs + 0xD4 frame):
- ER6 on entry = start index `ix`  -> saved word at f+D4
- f+F4 = args0  = &run-end-word     (plan_sweep's &w1A)
- f+F8 = args1  = spare_at pointer
- f+FC = args2  = &w14 pointer  (a word; prologue truncates @f+FC to word)
- f+100 = args3 = flag_at pointer -> held in ER3 throughout
- f+104 = word  = a mode flag (0 from plan_sweep); gates several arms
          (BEQ/BNE at 221836, 221EDC, 221F5C, 221FE2, 222286, 22256C)

## Frame map (212 bytes, F = ER7 after `ADD #-0xD4`)
Scalar longwords (all cleared to 0 in prologue unless noted):
  f+02, f+06, f+0A, f+0E, f+12, f+16, f+1A, f+1E, f+22, f+26,
  f+2A, f+2E, f+32, f+42, f+46, f+4A, f+4E, f+52, f+56, f+5C(=1),
  f+60, f+64, f+68(=3F666666), f+6C, f+7E
Scalar words: f+00 (ring cursor, =1), f+36 f+38 f+3A f+3C f+3E f+40 (=0),
  f+5A (=ix-1), f+5E, f+7C(=2 then reused), f+82(=1), f+D4 (saved ix)
Local ARRAYS, five entries each unless noted:
  f+7C : stride 8, longword pairs   (point x?) — filled from f+A8/f+80 idioms
  f+84 : stride 8, init 46EA6000    (NOWHERE) — vector/target table A
  f+88 : stride 8, init 46EA6000    — table B (via ER5=&f+88 loop)
  f+A4 : stride 8, longword pairs   — point y table
  f+A8 : stride 8                   — paired with f+A4
  f+AC : stride 8, init 46EA6000    — table C
  f+B0 : stride 8, init 46EA6000    — table D
  (init loop R2=1..5 at 2218CE writes 46EA6000 to f+84[k], f+AC[k]=f+88..,
   f+B0.. ; note the +0x84/+0xAC/+0x88/+0xB0 bases with 8*k)

## Native callees — exact stacked arg layout (nearest-RA arg first)
All reached via bespoke thunks; args are frame POINTERS unless marked (val).
226C12 (~306 insns)  ER6=&f+5A:
  &w1A(=@f+F4 val), &f+84, &f+AC, i(word val @f+00), &f+5C, &f+3C, &f+36, flag(ER3)
22703E (~154)  ER6=&f+4E:
  &f+4A, blk(word val @f+84?)*, i(word E1), &f+84, &f+AC, &f+22, &f+1A, &f+0A, &f+12
  (*arg1 word: re-read listing 221C7C — it is `MOV.W @f+00,R6; PUSH.W` = ring i;
   arg2 `PUSH.W E1`. Verify both word pushes at 221C7A/221C80.)
22EA74 (~127)  ER6=&f+84:
  &f+0A, i(word @f+0A? re-check 221CDA), &f+AC, &f+84, f+68(val), f+64(val), f+4A(val), f+4E(val)
  (re-read 221CB0-221D1C: pushes are f+68 val, f+64 val, &f+4A? — CONFIRM against listing)
228248 (~251)  ER6=&f+3C:
  &f+36, &f+56, &f+84, &f+AC, &f+4E, &f+4A, &f+2A, &f+64
22A3E6 (~66, called twice)  ER6=0:
  &f+7C[i], &f+A4[i]?, &f+A8[i], &f+80[i]  — four ring-indexed slot pointers
  (indices computed 8*i at 22201E.. ; CONFIRM which four bases: f+A8,f+80,f+A4,f+7C)
220C3A (?)  ER6=@H'05ED60 (word val):
  &f+00, &f+2A, &f+22, &f+1A, &f+02, &f+84, &f+AC

## Block structure (labels by address)
- 22180A prologue + array init loop (to 221946)
- 221946 clear more scalars; plan_index(f+7C→2) at 2219FE; set 05BE06/08
- 221A30 CALL 226C12 (the fitter); if run-end (@f+F4) <= ix (f+D4) -> FFFF, exit(2225D2)
        else if @flag(ER3) < 0 -> exit
- 221AB6 loop R2=1..2: copy f+7C[k]->f+22, f+A4[k]->f+1A, clear f+02  (seed working pt)
- 221B58 OUTER loop R2=1..2:
    221B64 copy f+3E->f+3C, f+38->f+36 (per pass)
    221BB6 read 05BE02/04 -> f+40/f+3A; CALL 2277C8 (plan_step) ER6=0
    221C18 if @flag>=0 -> 221D2E (advance) else:
       221C20 if R2==2: set 05ED60=1; CALL 22703E;
          if 05EDF2 > 1.0 and f+64 < f+68 (2009AE): CALL 22EA74; -> 221F8E
       else -> 222568 (finish path)
    221D2E advance: ix2=8*BE04+4*BE02; if EAFA[ix2]>=NOWHERE -> 222568
       scale EAFA[ix2]*05EEB4 -> f+0A[k]; 050A3A[ix2]*05EEB8 -> f+02[k]?;
       save 05ECEC/F0 -> 05ECF8/FC; set 05ECEC/F0 from f+0A[k]/f+78; loop
    221E4A CALL 228248 (per-run fit); then f+104 arm:
       221EDC if word f+104!=0: compute 0.5*(f+4A*05EE8C + f+4E*05EE8C)+f+60 running
          mean -> 05EEC4 (count f+5E)
       221F5C if f+104==0 and 04E6A2!=0: f+2A = 05EEC4
       221F74 clear 05ED64 if f+5C set
    221F8E MAIN accumulation:
       pick max(f+02,f+06) vs f+2A (2009AE); if f+2A<=0 skip;
       else ring++ (mod R1); if f+104==0 and f+7C[i]<NOWHERE: CALL 22A3E6 (#1)
       copy working slots; step_angle(21E404) unless 05ED60 set;
       offset_from_line(220A8A) x2 -> f+2E,f+32; f+52=max; if f+52<f+42 -> 2224E8
       else ring++; if f+104==0 and f+7C[i]<NOWHERE: CALL 22A3E6 (#2)
       f+6C = f+52-f+42; if >0: f+46 = (f+2A-f+42)/(f+56-f+46)...  else f+46=0
       loop R2=1..2 blending: f+A4[k]=... *f+46 + ...; copy f+7C/f+A4 slots
       if f+2A>0.09(3DB851EC) and f+46>0 -> back to 221F8E; else 2224E8
    2224E8 loop R2=1..2: commit working slots f+0A->f+22, f+12->f+1A, f+2E->f+02
       if 05ED60==0 -> back to 221B58 (next pass) else 222568
    222568 finish: if f+104==0: CALL 220C3A (emit); 
    2225D2 *args1(@f+F8) word = 0; epilogue.

## Build plan
1. Six thunks in app_native.h (bespoke asm, exact push order above). Verify
   each by a probe: call H'22180A original vs a stub that only calls the
   thunk, compare — or trust the layout and rely on the full byte-compare.
2. Transcribe body into C using REG32(f-locals as a u8 buf[212]) — but the
   frame is EXCLUDED from the comparison window, so locals can be plain C
   variables/arrays; only GLOBAL writes and the out-param targets
   (&w1A/@f+F8/&w14/flag) are compared.
3. Case generator: seed the plan tables (04EAFA/050A3A/059EB6), the block
   scales (05EEB4/B8/8C), 05ECEC/F0, 05ED44.., 04E6A2, and the six callees'
   own global inputs; vary f+104 mode, ix, and run length.
4. Byte-exact compare; debug with tool/write_diff.dart.
5. Mutation controls once green.

## CAVEATS / to CONFIRM before trusting (do not skip)
- The three "*"/"CONFIRM" lines above: re-read the exact word-vs-longword
  pushes at 221C7A-221C80 (22703E), 221CB0-221D1C (22EA74), 22201E-22206E
  and 2222BE-222312 (22A3E6 indices). The auto-parser guessed some sources.
- f+FC truncation-to-word at 221854-22185E: confirm it is `@arg &= 0xFFFF`.
- Whether f+84 and f+88 are one interleaved array or two; same for f+A4/f+A8.
