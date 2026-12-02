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
 * only flash write needed to install it is the four bytes at H'200004,
 * where 'G' looks for somewhere to jump; 'M' patches those in place and the
 * host puts them back afterwards. Nothing else in the machine reads that
 * longword: normal boot and 'S' both use H'200000.
 *
 * 'G' arrives by JSR, from the halt loop's pass through serial_service, so
 * the RTS at the end comes back into the ROM with the link still up: the
 * host can sum what it wrote with 'L' and restart with 'X' without a reset
 * in between. Every register is saved, because that return lands in the
 * middle of a routine that has its own.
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

	.global	_start
_start:
	mov.l	er0,@-er7
	mov.l	er1,@-er7
	mov.l	er2,@-er7
	mov.l	er3,@-er7
	mov.l	er4,@-er7
	mov.l	er5,@-er7
	mov.l	er6,@-er7

	/* The page goes under the stack. Everything below the pointer is
	 * free by definition, which is more than can be said for any fixed
	 * address in a RAM map this reconstruction has not finished. */
	sub.l	#BUFSZ,er7
	mov.l	er7,er5

	mov.b	#'O',r6l		/* up, and listening */
	jsr	@SEND:24

ask:
	mov.b	#'E',r6l		/* a record, if there is one */
	jsr	@SEND:24
	jsr	@RECV:24
	cmp.b	#'Y',r6l
	bne	stop
	mov.b	#'Y',r6l		/* taking it */
	jsr	@SEND:24

	sub.l	er4,er4			/* three bytes of address, high first */
	jsr	@RECV:24
	extu.w	r6
	mov.w	r6,e4
	jsr	@RECV:24
	mov.b	r6l,r4h
	jsr	@RECV:24
	mov.b	r6l,r4l

	mov.l	er5,er3			/* then the page itself, raw */
	mov.w	#BUFSZ,r2
take:
	jsr	@RECV:24
	mov.b	r6l,@er3
	adds	#1,er3
	dec.w	#1,r2
	bne	take

	/* flash_write_block(src in ER6, dst then len pushed, deepest
	 * first). It loads the page, copies the block over it, programs it
	 * and polls the device; it returns the size of the last piece it
	 * wrote, which says nothing about whether the write took. */
	mov.l	#BUFSZ,er0
	mov.l	er0,@-er7
	mov.l	er4,@-er7
	mov.l	er5,er6
	jsr	@WRITE:24
	adds	#4,er7
	adds	#4,er7

	mov.l	er5,er3			/* so read it back and see */
	mov.l	er4,er2
	mov.w	#BUFSZ,r1
check:
	mov.b	@er3,r0l
	mov.b	@er2,r0h
	cmp.b	r0h,r0l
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
	add.l	#BUFSZ,er7
	mov.l	@er7+,er6
	mov.l	@er7+,er5
	mov.l	@er7+,er4
	mov.l	@er7+,er3
	mov.l	@er7+,er2
	mov.l	@er7+,er1
	mov.l	@er7+,er0
	rts
