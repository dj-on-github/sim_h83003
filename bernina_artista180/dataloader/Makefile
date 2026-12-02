# The loader is position independent: every branch in it is relative and
# every call is an absolute address in the boot ROM, so there is nothing to
# relocate and the link address below is only there to satisfy the linker.
# bernina180flashtool carries the bytes as a literal and decides at run time
# where in RAM they go.
CROSS   = h8300-elf-
CC      = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
OBJDUMP = $(CROSS)objdump

ASFLAGS = -mh
LDFLAGS = -mh -nostdlib -nostartfiles -Wl,-Ttext=0 -Wl,-e,_start

all: loader.bin loader.lst

loader.o: loader.S
	$(CC) $(ASFLAGS) -c $< -o $@

loader.elf: loader.o
	$(CC) $(LDFLAGS) $< -o $@

loader.bin: loader.elf
	$(OBJCOPY) -O binary $< $@
	@echo "size: $$(wc -c < $@) bytes"

# The disassembly, so a change to the source can be read against the ROM
# entry points it calls rather than taken on trust.
loader.lst: loader.elf
	$(OBJDUMP) -d $< > $@

# The literal bernina180flashtool holds. `make blob` after editing the
# source, and paste the result over LOADER in the tool; `make check` says
# whether what is in the tool is what this source builds.
blob: loader.bin
	@python3 blob.py loader.bin

check: loader.bin
	@python3 blob.py --check loader.bin ../bernina180flashtool

clean:
	$(RM) loader.o loader.elf loader.bin loader.lst
.PHONY: all blob check clean
