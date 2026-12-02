/* A page loader for the banks the boot ROM will not download to.
 *
 * The ROM's own download commands all ask the flash what it is first, and
 * take only the parts whose answer they recognise. The data flash at
 * H'500000 answers nothing at all -- flash_identify reads the two cells
 * back unchanged and calls it H'0A, not flash -- so 'M', 'Z', 'PB' and 'PS'
 * each refuse it, and refuse it before writing anything.
 *
 * The machine writes that bank all the same. The application saves its
 * settings there through vector slot 3, flash_write_block at H'000ADC,
 * which reads the page into the RAM buffer, patches it, programs it back,
 * and never asks what the device is. This is that routine driven from the
 * serial link instead of from the application: the host sends an address
 * and a page, and the loader hands them to the same entry point.
 *
 * It runs from RAM, loaded a byte at a time with the ROM's 'w' command --
 * which reads every byte straight back, so the host knows it arrived. The
 * only flash write needed to reach it is the four bytes at H'200004, where
 * 'G' looks for somewhere to jump; 'M' patches those in place and the host
 * puts them back afterwards. Nothing else in the machine reads that
 * longword: normal boot and 'S' both use H'200000.
 *
 * None of it can be in the on-chip RAM. Section 15 of the H8/3003 manual:
 * 512 bytes, H'FFFD10 to H'FFFF0F in the 16-Mbyte modes -- and the boot ROM
 * has nearly all of it, with its state block at H'FFFD10, its flash page
 * buffer at H'FFFE10 and its stack starting at H'FFFDF4 and growing down
 * between the two. So the code, the page buffer and the loader's own stack
 * all go in external RAM, and the loader is told where: three bytes after
 * its first 'O', high first, naming a workspace of H'300 bytes. The page
 * buffer is at the base of it and the stack runs down from H'300 above,
 * which leaves 512 bytes of stack -- against the 30-odd bytes this loader
 * puts on it and the 20 flash_write_block saves on top of that, so there
 * is room to spare for whatever it nests below. The host never sends the
 * loader's own code address: every branch here is relative and every call
 * absolute, so the code does not care where it was put.
 *
 * Standing on its own stack is what makes that safe. The ROM's stack has
 * at most a hundred-odd bytes left above its state block by the time 'G'
 * arrives, and flash_write_block wants most of that; the two registers
 * swapped at entry and exit cost four instructions and take the question
 * away.
 *
 * What the registers survive here is read off the ROM's own bytes and not
 * off its symbol table. send_serial_data_byte at H'000472 writes R6H and
 * R6L and nothing else. get_rx_data_full_bit at H'00053C pushes R5 at
 * entry, pops it at exit, and in between touches only R5L and R6L -- E5 is
 * never written, which is what lets the workspace address be built a byte
 * at a time with a RECV between each one. Its line-error service at
 * H'00049A costs R6 and leaves everything else alone. So ER0 to ER4, E5
 * and E6 all come through a call untouched, and the loader keeps the ROM's
 * stack pointer in ER4, the workspace in ER5, the destination in ER2, the
 * buffer cursor in ER3 and the count in R1 across every one of them.
 *
 * flash_write_block saves ER0, ER1, ER2, ER4 and ER5 itself, so only ER3
 * and ER6 need rebuilding after it -- which is why the read-back loop takes
 * its cursor from ER5 again rather than from where the copy left it.
 *
 * 'G' arrives by JSR, from the halt loop's pass through serial_service, so
 * the RTS at the end comes back into the ROM with the link still up: the
 * host can sum what it wrote with 'L' and restart with 'X' without a reset
 * in between. ER4, ER5 and ER6 are saved because those are the registers a
 * routine is expected to hand back, and that return lands in the middle of
 * one.
 *
 * The protocol is the ROM's 'PB' idiom, so a trace of it reads the same
 * way. The loader asks with 'E'; the host answers 'Y' to send a record or
 * anything else to stop; the loader echoes the 'Y'; the host sends three
 * address bytes, high first, then 256 bytes of data. Unlike 'PB' the status
 * byte that follows is about the page just sent and nothing else: the
 * loader reads the page back out of the flash and compares it, 'O' if it
 * matches and 'N' if it does not. An 'N' ends the download where it stands.
 */

	.h8300h
	.text

	.equ	SEND,  0x000472		/* send_serial_data_byte: byte in R6L */
	.equ	RECV,  0x00053C		/* get_rx_data_full_bit: blocks, R6L */
	.equ	WRITE, 0x000ADC		/* flash_write_block: ER6, then stack */
	.equ	BUFSZ, 256		/* the flash page, and the ROM buffer */
	.equ	STKTOP, 0x300		/* workspace base to the top of ours */

	.global	_start
_start:
	mov.l	er4,@-er7		/* on the ROM's stack, while we are */
	mov.l	er5,@-er7
	mov.l	er6,@-er7

	mov.b	#'O',r6l		/* up, and listening */
	jsr	@SEND:24

	sub.l	er5,er5			/* the workspace, three bytes of it */
	jsr	@RECV:24
	extu.w	r6
	mov.w	r6,e5
	jsr	@RECV:24
	mov.b	r6l,r5h
	jsr	@RECV:24
	mov.b	r6l,r5l

	mov.l	er7,er4			/* keep the ROM's stack pointer */
	mov.l	er5,er7			/* and stand on our own */
	add.l	#STKTOP,er7

ask:
	mov.b	#'E',r6l		/* a record, if there is one */
	jsr	@SEND:24
	jsr	@RECV:24
	cmp.b	#'Y',r6l
	bne	stop
	mov.b	#'Y',r6l		/* taking it */
	jsr	@SEND:24

	sub.l	er2,er2			/* three bytes of destination */
	jsr	@RECV:24
	extu.w	r6
	mov.w	r6,e2
	jsr	@RECV:24
	mov.b	r6l,r2h
	jsr	@RECV:24
	mov.b	r6l,r2l

	mov.l	er5,er3			/* then the page itself, raw */
	mov.w	#BUFSZ,r1
take:
	jsr	@RECV:24
	mov.b	r6l,@er3
	adds	#1,er3
	dec.w	#1,r1
	bne	take

	/* flash_write_block(src in ER6, dst then len pushed, deepest
	 * first). It loads the page, copies the block over it, programs it
	 * and polls the device; it returns the size of the last piece it
	 * wrote, which says nothing about whether the write took. Its
	 * trampoline saves ER0, ER1, ER2, ER4 and ER5, so only ER3 and ER6
	 * need picking up again afterwards. */
	mov.l	#BUFSZ,er0
	mov.l	er0,@-er7
	mov.l	er2,@-er7
	mov.l	er5,er6
	jsr	@WRITE:24
	adds	#4,er7
	adds	#4,er7

	mov.l	er5,er3			/* so read it back and see */
	mov.w	#BUFSZ,r1
check:
	mov.b	@er3,r6l
	mov.b	@er2,r6h
	cmp.b	r6h,r6l
	bne	bad
	adds	#1,er3
	adds	#1,er2
	dec.w	#1,r1
	bne	check

	mov.b	#'O',r6l		/* that page is in the flash */
	jsr	@SEND:24
	bra	ask

bad:
	mov.b	#'N',r6l		/* and this one is not */
	jsr	@SEND:24
	bra	home

stop:
	mov.b	#'O',r6l		/* nothing more was asked for */
	jsr	@SEND:24

home:
	mov.l	er4,er7			/* back onto the ROM's stack */
	mov.l	@er7+,er6
	mov.l	@er7+,er5
	mov.l	@er7+,er4
	rts
