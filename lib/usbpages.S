/* V210USBSCREENS: what Casio's USB code calls instead of its drawing (lib/usbflash.c copies this to RAM beside the copies of that code).

   Position-independent, and calls nothing but the OS and the copies, by the addresses in the words at the end: an add-in in flash
   may not run while a computer has the storage. Each entry is called as Casio's function would be; a comment has the C of it.

    typedef struct {
        void (*putdisp)(void), (*busy_off)(void); int (*loop)(int), (*save)(int);
        uint16_t const *on, *saving;    // the pages: pairs "how many, colour", 384 x 216 in all
        uint32_t said;                  // the first of its messages: 1 Complete!, 2 Terminated!, 0x100 + an error's number, 0x200 */
	.section .rodata.cg_usbpages, "a"
	.balign 4
	.global _cg_usbpages_code
	.global _cg_usbpages_words
	.global _cg_usbpages_end
	.global _cg_up_nothing
	.global _cg_up_one
	.global _cg_up_key
	.global _cg_up_progress
	.global _cg_up_error
	.global _cg_up_failed
	.global _cg_up_complete
	.global _cg_up_terminated
	.global _cg_up_loop
	.global _cg_up_save
_cg_usbpages_code:
_cg_up_nothing:			/* { return 0; } */
	rts
	mov	#0,r0
_cg_up_one:			/* { return 1; } */
	rts
	mov	#1,r0
_cg_up_key:			/* (int *key) { *key = 1; return 1; } */
	mov	#1,r0
	rts
	mov.l	r0,@r4
_cg_up_progress:		/* { busy_off(); }: for the box with the bar, and for putting Casio's page up */
	mov.l	.Lbusy,r1
	jmp	@r1
	nop
_cg_up_error:			/* (int n) { say(0x100 + n); } */
	mov	#1,r1
	shll8	r1
	extu.b	r4,r4
	bra	say
	or	r4,r1
_cg_up_failed:			/* { say(0x200); } */
	mov	#2,r1
	bra	say
	shll8	r1
_cg_up_complete:		/* { say(1); } */
	bra	say
	mov	#1,r1
_cg_up_terminated:		/* { say(2); } */
	mov	#2,r1
say:				/* { if(!said) said = what; return 0; } */
	mova	.Lsaid,r0
	mov.l	@r0,r2
	tst	r2,r2
	bf	1f
	mov.l	r1,@r0
1:	rts
	mov	#0,r0
_cg_up_loop:			/* (int a) { show(on); return loop(a); } */
	sts.l	pr,@-r15
	mov.l	r4,@-r15
	mov.l	.Lon,r4
	bsr	show
	nop
	mov.l	@r15+,r4
	lds.l	@r15+,pr
	mov.l	.Lloop,r0
	jmp	@r0
	nop
_cg_up_save:			/* (int a) { show(saving); return save(a); } */
	sts.l	pr,@-r15
	mov.l	r4,@-r15
	mov.l	.Lsaving,r4
	bsr	show
	nop
	mov.l	@r15+,r4
	lds.l	@r15+,pr
	mov.l	.Lsave,r0
	jmp	@r0
	nop
show:				/* the page into the OS's screen buffer, and the OS puts it on the panel */
	sts.l	pr,@-r15
	mov.l	.Lvram,r1
	mov.l	.Lpixels,r2
1:	mov.w	@r4+,r3
	mov.w	@r4+,r0
	extu.w	r3,r3
	sub	r3,r2
2:	mov.w	r0,@r1
	dt	r3
	bf.s	2b
	add	#2,r1
	cmp/pl	r2
	bt	1b
	mov.l	.Lbusy,r1
	jsr	@r1
	nop
	mov.l	.Lputdisp,r1
	lds.l	@r15+,pr
	jmp	@r1
	nop
	.balign 4
.Lvram:		.long 0xAC000000
.Lpixels:	.long 384 * 216
_cg_usbpages_words:
.Lputdisp:	.long 0
.Lbusy:		.long 0
.Lloop:		.long 0
.Lsave:		.long 0
.Lon:		.long 0
.Lsaving:	.long 0
.Lsaid:		.long 0
_cg_usbpages_end:
