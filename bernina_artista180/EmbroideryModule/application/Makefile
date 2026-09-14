# Build the embroidery-module application. Produces a raw binary that
# mergeapp splices into a full memory image, leaving everything above it as
# it was.
CROSS   = h8300-elf-
CC      = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
SIZE    = $(CROSS)size

CFLAGS  = -mh -mint32 -Os -ffreestanding -fno-builtin -Wall -Wextra \
          -fomit-frame-pointer
# -lgcc supplies the arithmetic the H8 has no instruction for: 32-bit
# divide and multiply, and the floating point the coordinate maths uses.
# -nostdlib drops it along with the C library, so it is named again.
LDFLAGS = -mh -mint32 -nostdlib -nostartfiles -T app.ld -Wl,--gc-sections
LDLIBS  = -lgcc

# The reconstruction, split by what a routine is for. app.h holds what they
# share. Files are added here as they are reconstructed.
SRCS = app_boot.c app_bringup.c app_settings.c app_scramble.c app_float.c \
       app_dispatch.c app_ports.c app_handlers.c app_stitch.c app_sci.c \
       app_motor.c app_screen.c app_double.c app_transform.c app_preview.c app_measure.c app_session.c app_card.c app_panel.c app_leaves.c app_geometry.c app_stream.c app_flash.c app_cardleaf.c app_move.c app_frame.c app_step.c app_hub.c app_smooth.c app_geom.c app_angle.c app_place.c app_outline.c app_arm.c app_fit.c app_curl.c app_group.c app_join.c app_pass.c app_trig.c app_curve.c app_extent.c app_poll.c app_link.c app_sew.c app_fitter.c

OBJS = vectors.o prologue.o $(SRCS:.c=.o)

all: app_low.bin app_code.bin app.sym mergeapp check-native check-callee-save frame_routines.json

%.o: %.S ; $(CC) $(CFLAGS) -c $< -o $@
%.o: %.c app.h app_native.h ../bootrom/h8_3003.h ; $(CC) $(CFLAGS) -c $< -o $@

app.elf: $(OBJS) app.ld
	$(CC) $(LDFLAGS) $(OBJS) -o $@ $(LDLIBS)
	$(SIZE) $@

# Two images, not one: the entry table and the verbatim prologue sit at
# H'200000, the reconstructed code at H'231000, and everything between is the
# original's, which must not be touched. A single flat binary would span the
# gap and splice H'1F0000 bytes of padding over the original's machine code.
app_low.bin: app.elf
	$(OBJCOPY) -O binary -j .apptable -j .prologue $< $@

app_code.bin: app.elf
	$(OBJCOPY) -O binary -j .text -j .data $< $@
	@echo "code: $$(wc -c < $@) bytes at H'231000; low: \
$$(wc -c < app_low.bin) bytes at H'200000"

# The symbol file the comparison harness resolves names through, so that
# cases keep working when addresses move -- which they do on every build.
app.sym: app.elf
	$(CROSS)nm -n $< > $@

# Host tool, system compiler.
HOSTCC     = cc
HOSTCFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

mergeapp: mergeapp.c
	$(HOSTCC) $(HOSTCFLAGS) $< -o $@

# The reconstruction grows upwards from H'2004B8 and will eventually reach
# the addresses it still calls natively. Once it has, those calls land in the
# rebuilt code instead of the original and fail silently, so the build checks.
check-native: app_code.bin ; @python3 check_native.py app_code.bin $(SRCS) app_native.h

# The reconstruction hands design_prepare the end offset the original's
# callers leave in ER1 -- the boot's value, which holds only because every
# routine between main's entry and the call saves the registers it writes.
# check_callee_save.py checks that over the original's whole application,
# routine by routine, for ER0-ER5, against the baseline of routines known to
# write one unsaved (the boot's memory init, main, the float and double
# runtimes' shared-exit fragments, jump tables decoded as code). A routine
# not in the baseline fails the build. The listing it reads is the original
# disassembled from the dump, made here once and kept.
DUMP        = ../MemoryDump-EmbroideryModule-SRMV03.01-NoPCCard-2026-08-25_21-03-18.bin
ORIG_DISASM = orig_disasm.txt
SAVED_REGS  = ER0 ER1 ER2 ER3 ER4 ER5

$(ORIG_DISASM): $(DUMP)
	dart run ../../../tool/disasm.dart $(DUMP) --start 200000 --end 22FFFF --no-bytes --out $@

check-callee-save: $(ORIG_DISASM) check_callee_save.py check_callee_save.baseline
	@for r in $(SAVED_REGS); do \
	  out=$$(python3 check_callee_save.py $(ORIG_DISASM) $$r --baseline check_callee_save.baseline); st=$$?; \
	  echo "$$out" | tail -1; [ $$st -eq 0 ] || exit 1; \
	done

# The frame spec is 88 MB of generated cases and is not committed: it is
# written here from its generator whenever that, or a stub it seeds, changes.
# The other specs are small and stay in the tree. Run the comparison from
# bernina_artista180 as before:
#   dart run ../tool/compare_routines.dart EmbroideryModule/application/frame_routines.json
frame_routines.json: gen_frame_cases.py movestub.py casestub.py
	python3 gen_frame_cases.py

clean: ; rm -f *.o app.elf app.bin app_low.bin app_code.bin app.sym mergeapp
.PHONY: all clean check-native check-callee-save
