# Build the application. Produces a raw binary that mergeapp splices into a
# full memory image, leaving everything above it as it was.
CROSS   = h8300-elf-
CC      = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
SIZE    = $(CROSS)size

CFLAGS  = -mh -mint32 -Os -ffreestanding -fno-builtin -Wall -Wextra \
          -fomit-frame-pointer
# -lgcc supplies the arithmetic the H8 has no instruction for: 32-bit
# divide and multiply, and the floating point the application uses in its
# coordinate maths. -nostdlib drops it along with the C library, so it is
# named again explicitly.
LDFLAGS = -mh -mint32 -nostdlib -nostartfiles -T app.ld -Wl,--gc-sections
LDLIBS  = -lgcc

# The reconstruction, split by what a routine is for. app.h holds what they
# share: the addresses, and every routine one file offers another.
SRCS = app_boot.c app_flash.c app_keys.c app_motor.c app_stitch.c \
       app_queue.c \
       app_sew.c app_screen.c app_service.c app_isr.c app_hitbox.c \
       app_module.c app_modmath.c app_body.c app_press.c app_sci.c \
       app_panel.c app_queuerec.c

OBJS = vectors.o $(SRCS:.c=.o)

all: app.bin app.sym mergeapp

%.o: %.S ; $(CC) $(CFLAGS) -c $< -o $@
%.o: %.c app.h app_keys.h ../bootrom/h8_3003.h ; $(CC) $(CFLAGS) -c $< -o $@

app.elf: $(OBJS) app.ld
	$(CC) $(LDFLAGS) $(OBJS) -o $@ $(LDLIBS)
	$(SIZE) $@

app.bin: app.elf
	$(OBJCOPY) -O binary $< $@
	@echo "size: $$(wc -c < $@) bytes"

# The symbol file the comparison harness resolves names through, so that
# cases keep working when addresses move -- which they do on every build.
app.sym: app.elf
	$(CROSS)nm -n $< > $@

# Host tool, system compiler.
HOSTCC     = cc
HOSTCFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

mergeapp: mergeapp.c
	$(HOSTCC) $(HOSTCFLAGS) $< -o $@

# The comparison spec is not committed (40 MB, and one past version was 60).
# It is 4,834 hand-written cases, kept in hand_cases.json, plus 1,979 that
# tool/gen_cases.py makes -- eight minutes' work, so this is not part of
# `all`. Run it once after a fresh checkout, and again after editing
# hand_cases.json or gen_cases.py.
# APPDIR names this tree, because there is more than one now; this is the
# default, so the plain form still works here.
routines.json: hand_cases.json ../../tool/gen_cases.py ../../tool/build_routines.py
	cd ../.. && APPDIR=bernina_artista180/applicationv3 python3 tool/gen_cases.py \
	        && APPDIR=bernina_artista180/applicationv3 python3 tool/build_routines.py

clean: ; rm -f *.o app.elf app.bin app.sym mergeapp
.PHONY: all clean
