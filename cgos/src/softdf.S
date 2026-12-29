/* V103PERF: double's x, /, + and - and its comparisons written for this calculator's processor (SH4AL-DSP: no floating point unit, a 32 x 32 = 64 bit multiply).
   The compiler's own (libgcc's, made from C) take 150 to 330 instructions each (a comparison 50) and were half the time of a graph.

   Only the everyday case is here: two normal numbers whose result is a normal number too. All else (zeros, infinities, NaN, the
   very small and very large) goes to libgcc's function with its arguments as they came: the linker puts these in front of it
   (--wrap in CMakeLists.txt; __real_ is libgcc's). The bits are the same for every input: tests/v103perf_softdf.c, run by
   v103perftest.py, compares many millions.

   double: hi:lo in r4:r5 and r6:r7, back in r0:r1. r0-r7, mach and macl are free to use. */
#ifndef M2_HOST
	.text
	.align	5

! ---- x ----
	.global	___wrap___muldf3
___wrap___muldf3:
	mov.l	.Lexp, r3		! 7ff00000
	mov	r4, r1
	and	r3, r1			! a's exponent, in place
	mov	r6, r2
	and	r3, r2			! b's
	tst	r1, r1
	bt	.Lmul_slow
	cmp/eq	r3, r1
	bt	.Lmul_slow
	tst	r2, r2
	bt	.Lmul_slow
	cmp/eq	r3, r2
	bt	.Lmul_slow
	mov.l	.Lbias, r0		! 1024 << 20
	add	r2, r1
	sub	r0, r1			! the result's exponent - 1; below 0 it is a big number here
	mov.l	.Lemax, r0		! 7fc << 20: a carry or two still fit
	cmp/hs	r0, r1
	bt	.Lmul_slow
	mov.l	r8, @-r15
	mov	r4, r8
	mov.l	r9, @-r15
	xor	r6, r8
	mov.l	.Lsign, r9		! 80000000
	and	r9, r8			! the result's sign
	! a: its 53 bits at the top of r4:r5; b: at bits 0 to 53 of r6:r7, once doubled. The product's upper half then has 53 or 54 bits
	mov	#11, r0
	shld	r0, r4
	mov	r5, r2
	shld	r0, r5
	mov	#-21, r0
	shld	r0, r2
	or	r9, r4
	or	r2, r4
	shll	r7
	mov.l	.Lbmask, r2		! 1fffff
	rotcl	r6
	mov.l	.Lbtop, r9		! 200000
	and	r2, r6
	or	r9, r6
	dmulu.l	r5, r7
	sts	macl, r2
	sts	mach, r0
	dmulu.l	r5, r6
	sts	macl, r3
	sts	mach, r5
	clrt
	dmulu.l	r4, r7
	addc	r3, r0
	sts	macl, r3
	sts	mach, r7
	dmulu.l	r4, r6
	sts	macl, r6
	sts	mach, r4
	addc	r5, r6
	mov	#0, r5
	addc	r5, r4
	addc	r3, r0			! (the carry out of the line above is none)
	addc	r7, r6
	addc	r5, r4
	! r4:r6 the upper half, r0:r2 the lower
	tst	r9, r4
	bt/s	1f
	shll	r0			! (54 bits: r0's top bit is wanted below, put back there)
	rotcr	r0
	shlr	r9			! 100000
	shlr	r4
	add	r9, r1
	rotcr	r6			! T: the first bit cut off
1:	bf/s	3f
	or	r2, r0
	tst	r0, r0
	bf/s	2f
	mov	r6, r0
	tst	#1, r0			! half way: to the even one
	bt	3f
2:	sett
	addc	r5, r6
	addc	r5, r4
3:	mov.l	@r15+, r9
	mov	r4, r0
	add	r1, r0
	or	r8, r0
	mov.l	@r15+, r8
	rts
	mov	r6, r1
.Lmul_slow:
	mov.l	.Lreal_mul, r0
	jmp	@r0
	nop
	.align	2
.Lexp:	.long	0x7ff00000
.Lbias:	.long	0x40000000
.Lemax:	.long	0x7fc00000
.Lsign:	.long	0x80000000
.Lbmask: .long	0x001fffff
.Lbtop:	.long	0x00200000
.Lreal_mul: .long ___real___muldf3

! ---- + and - ----
	.macro	ADDSUB name, real, minus
	.align	2
.Lswap\@:
	mov	#-21, r3
	mov.w	.Lrange2\@, r0
	shld	r3, r1
	shld	r3, r2
	mov	r2, r3
	add	#-60, r3
	cmp/hs	r0, r3
	bt	.Lslow\@
	.if	\minus
	mov.l	.Ltop2\@, r0
	xor	r0, r6
	.endif
	mov	r1, r3
	mov	r2, r1
	mov	r4, r0
	mov	r6, r4
	mov	r0, r6
	mov	r5, r0
	mov	r7, r5
	bra	.Lgo\@
	mov	r0, r7
.Lslow\@:
	mov.l	.Lreal\@, r0
	jmp	@r0
	nop
	.align	2
	.if	\minus
.Ltop2\@: .long	0x80000000
	.endif
.Lreal\@: .long	\real
.Lrange2\@: .word	0x7fe - 60
	.align	2
	.global	\name
\name:
	mov	r4, r1
	mov	r6, r2
	shll	r1
	shll	r2
	cmp/hi	r2, r1
	bt	.La\@
	cmp/eq	r2, r1
	bf	.Lswap\@
	cmp/hs	r7, r5
	bf	.Lswap\@
.La\@:	! a is the larger one, or as large (without the signs)
	mov	#-21, r3
	mov.w	.Lrange\@, r0
	shld	r3, r1			! a's exponent
	shld	r3, r2			! b's
	mov	r1, r3
	add	#-60, r3
	cmp/hs	r0, r3			! 60 to 7fd: no result below or above the normal numbers
	bt	.Lslow\@
	mov	r2, r3
	.if	\minus
	mov.l	.Ltop\@, r0
	xor	r0, r6
	.endif
.Lgo\@:
	sub	r1, r3			! -(how far b is shifted down)
	mov	#-54, r1
	cmp/ge	r1, r3
	bf	.Lonly\@		! too small to count (0 too)
	mov.l	r8, @-r15
	mov	r4, r0
	mov.l	.Lhigh\@, r8		! fff00000
	xor	r6, r0			! top bit: the signs differ
	mov.l	r9, @-r15
	mov	r4, r9
	and	r8, r9			! a's sign and exponent
	xor	r9, r4
	not	r8, r2
	and	r2, r6
	neg	r8, r8			! 100000: the bit that isn't written
	or	r8, r4
	or	r8, r6
	sub	r8, r9			! (it is added with the number's bits)
	! b down by -r3, what falls out into r2 (its last bit: anything at all further down)
	tst	r3, r3
	bt/s	.Lsh0\@
	mov	#0, r2
	mov	r3, r1
	add	#32, r1
	cmp/pl	r1
	bf	.Lfar\@
	mov	r7, r2
	shld	r1, r2
	shld	r3, r7
	shll	r0			! T: the signs differ
	mov	r6, r0
	shld	r1, r0
	or	r0, r7
	bt/s	.Lsub\@
	shld	r3, r6
.Ladd\@:
	clrt
	addc	r7, r5
	mov	r8, r0
	addc	r6, r4
	add	r0, r0
	tst	r0, r4
	bt	.Lround\@
	shlr	r4
	rotcr	r5
	add	r8, r9
	rotcr	r2
	movt	r0
	or	r0, r2
.Lround\@:
	shll	r2
	bf/s	.Ldone\@
	mov	#0, r3
	tst	r2, r2
	bf/s	.Lup\@
	mov	r5, r0
	tst	#1, r0
	bt	.Ldone\@
.Lup\@:	sett
	addc	r3, r5
	addc	r3, r4
.Ldone\@:
	mov	r4, r0
	add	r9, r0
	mov.l	@r15+, r9
	mov	r5, r1
	rts
	mov.l	@r15+, r8
.Lonly\@:
	mov	r4, r0
	rts
	mov	r5, r1
.Lsh0\@:
	shll	r0
	bf	.Ladd\@
.Lsub\@:
	clrt
	negc	r2, r2
	subc	r7, r5
	subc	r6, r4
	tst	r8, r4
	bf	.Lround\@
	shll	r2
	rotcl	r5
	rotcl	r4
	sub	r8, r9
	tst	r8, r4
	bf	.Lround\@
	! the first bits went: only when b was shifted by 0 or 1, so nothing is left in r2 and nothing to round
	tst	r4, r4
	bf	.Lnorm\@
	tst	r5, r5
	bt/s	.Lzero\@
	mov	#-11, r0
	mov	r5, r4
	shld	r0, r4
	mov	#21, r0
	shld	r0, r5
	mov	r8, r0			! 21 << 20
	shll2	r0
	sub	r0, r9
	shll2	r0
	sub	r0, r9
	sub	r8, r9
	tst	r8, r4
	bf	.Ldone\@
.Lnorm\@:
	mov.w	.Lk\@, r1		! 1000
	mov	r8, r3
	shll2	r3
	add	r3, r3			! 8 << 20
	mov	#-24, r2
	bra	.Lnext\@
	mov	#8, r6
.Leight\@:
	mov	r5, r0
	shld	r2, r0
	shld	r6, r4
	or	r0, r4
	shld	r6, r5
	sub	r3, r9
.Lnext\@:
	cmp/hs	r1, r4
	bf	.Leight\@
	tst	r8, r4
.Lone\@:
	bf	.Ldone\@
	shll	r5
	rotcl	r4
	sub	r8, r9
	bra	.Lone\@
	tst	r8, r4
.Lzero\@:
	mov.l	@r15+, r9
	mov	#0, r0
	mov.l	@r15+, r8
	rts
	mov	#0, r1
.Lfar\@:	! 32 to 54 down
	add	#32, r1			! 64 - how far: 10 to 32
	mov	r7, r2
	mov	r3, r8
	add	#32, r8			! what is left to do after a whole word
	tst	r8, r8
	bt	.Lfar0\@
	mov	r7, r3
	shld	r1, r3			! (further down still)
	shld	r8, r2
	mov	r6, r7
	shld	r1, r7
	or	r7, r2
	tst	r3, r3
	bt	.Lfar1\@
	mov	#1, r3
	or	r3, r2
.Lfar1\@:
	shld	r8, r6
.Lfar0\@:
	mov	r6, r7
	mov	#0, r6
	mov.l	.Lone20\@, r8
	shll	r0
	bf	.Ladd\@
	bra	.Lsub\@
	nop
	.align	2
.Lrange\@: .word	0x7fe - 60
.Lk\@:	.word	0x1000
	.if	\minus
.Ltop\@: .long	0x80000000
	.endif
.Lhigh\@: .long	0xfff00000
.Lone20\@: .long	0x00100000
	.endm

	ADDSUB	___wrap___adddf3, ___real___adddf3, 0
	ADDSUB	___wrap___subdf3, ___real___subdf3, 1
! ---- / ----
! 1/b to 31 bits from a table and two of Newton's steps, the quotient's first 32 bits with it, then 24 more from what is left over; both
! are at most a little too small, and the last loop puts that right. A quotient is never just half way between two doubles
	.align	5
	.global	___wrap___divdf3
___wrap___divdf3:
	mov.l	.Ldexp, r3		! 7ff00000
	mov	r4, r1
	and	r3, r1
	mov	r6, r2
	and	r3, r2
	tst	r1, r1
	bt	.Ldiv_slow
	cmp/eq	r3, r1
	bt	.Ldiv_slow
	tst	r2, r2
	bt	.Ldiv_slow
	cmp/eq	r3, r2
	bt	.Ldiv_slow
	mov.l	.Ldbias, r0		! 1021 << 20
	sub	r2, r1
	add	r0, r1			! the exponent - 1 if a's bits are below b's, or one less than that
	mov.l	.Ldmax, r0
	cmp/hs	r0, r1
	bf	1f
.Ldiv_slow:
	mov.l	.Lreal_div, r0
	jmp	@r0
	nop
1:	mov.l	r8, @-r15
	mov	r4, r8
	mov.l	r9, @-r15
	xor	r6, r8
	mov.l	r10, @-r15
	mov.l	.Ldfrac, r0		! fffff
	mov.l	.Ldone20, r10		! 100000
	and	r0, r4
	and	r0, r6
	or	r10, r4
	or	r10, r6
	! the first 32 bits of each: r2, r9
	mov	#11, r0
	mov	r4, r2
	shld	r0, r2
	mov	r6, r9
	shld	r0, r9
	mov	#-21, r0
	mov	r5, r3
	shld	r0, r3
	or	r3, r2
	mov	r7, r3
	shld	r0, r3
	or	r3, r9
	! r3 = 2^63 / r9, 0 to 7 too small
	mov	r9, r0
	shll	r0
	mov.l	.Ltable, r3
	shlr16	r0
	shlr8	r0
	mov.b	@(r0, r3), r3
	shll16	r3
	shll8	r3
	sett
	rotcr	r3
	dmulu.l	r9, r3
	sts	mach, r0
	neg	r0, r0
	dmulu.l	r3, r0
	sts	mach, r3
	add	r3, r3
	dmulu.l	r9, r3
	sts	mach, r0
	neg	r0, r0
	dmulu.l	r3, r0
	sts	mach, r3
	add	#-2, r3
	add	r3, r3
	! r2: the first bits; a * 2^31 - r2 * b is left in r5:r4 (below 2^57)
	dmulu.l	r2, r3
	sts	mach, r2
	shlr	r4
	rotcr	r5
	mov	#0, r4
	dmulu.l	r2, r7
	rotcr	r4
	sts	macl, r0
	sts	mach, r9
	mul.l	r2, r6
	clrt
	subc	r0, r4
	sts	macl, r0
	subc	r9, r5
	sub	r0, r5
	! r3: the next
	mov	#7, r0
	mov	r5, r9
	shld	r0, r9
	mov	#-25, r0
	mov	r4, r10
	shld	r0, r10
	or	r10, r9
	dmulu.l	r9, r3
	sts	mach, r3
	shlr2	r3
	mov	r4, r0
	shlr	r3
	shlr8	r0
	dmulu.l	r3, r7
	shll16	r5
	shll8	r5
	or	r0, r5
	shll16	r4
	shll8	r4
	sts	macl, r0
	sts	mach, r9
	mul.l	r3, r6
	clrt
	subc	r0, r4
	sts	macl, r0
	subc	r9, r5
	sub	r0, r5
	clrt
2:	subc	r7, r4
	subc	r6, r5
	bf/s	2b
	add	#1, r3			! (one too many: taken off in the rounding)
	! r2:r5 = the quotient's 55 or 56 bits + 1
	mov	r2, r5
	shll16	r5
	shll8	r5
	shlr8	r2
	mov	#0, r4
	clrt
	addc	r3, r5
	addc	r4, r2
	mov.l	.Ldtop, r0		! 800000
	tst	r0, r2
	bt/s	3f
	mov	#1, r0
	mov.l	.Ldone20, r10
	mov	#3, r0
	clrt
	addc	r0, r5
	add	r10, r1
	addc	r4, r2
	mov	#0, r0
	shlr	r2
	rotcr	r5
3:	clrt
	addc	r0, r5
	addc	r4, r2
	shlr	r2
	rotcr	r5
	shlr	r2
	rotcr	r5
	add	r2, r1
	shll	r1
	shll	r8
	mov	r1, r0
	mov.l	@r15+, r10
	rotcr	r0
	mov.l	@r15+, r9
	mov	r5, r1
	rts
	mov.l	@r15+, r8
	.align	2
.Ldexp:	.long	0x7ff00000
.Ldbias: .long	0x3fd00000
.Ldmax:	.long	0x7fb00000
.Ldfrac: .long	0x000fffff
.Ldone20: .long	0x00100000
.Ldtop:	.long	0x00800000
.Ltable: .long	.Lrecip
.Lreal_div: .long ___real___divdf3
.Lrecip:				! 2^17 / (256.5 + i) - 256
	.byte	255,253,251,249,247,245,243,241,240,238,236,234,232,230,229,227,225,223,221,220,218,216,215,213,211,210,208,206,205,203,201,200
	.byte	198,197,195,194,192,191,189,188,186,185,183,182,180,179,177,176,174,173,172,170,169,167,166,165,163,162,161,159,158,157,156,154
	.byte	153,152,150,149,148,147,145,144,143,142,141,139,138,137,136,135,134,132,131,130,129,128,127,126,124,123,122,121,120,119,118,117
	.byte	116,115,114,113,112,111,110,109,108,107,106,105,104,103,102,101,100,99,98,97,96,95,94,93,92,91,90,89,88,88,87,86
	.byte	85,84,83,82,81,81,80,79,78,77,76,75,75,74,73,72,71,70,70,69,68,67,66,66,65,64,63,63,62,61,60,59
	.byte	59,58,57,56,56,55,54,53,53,52,51,51,50,49,48,48,47,46,46,45,44,44,43,42,42,41,40,40,39,38,38,37
	.byte	36,36,35,34,34,33,32,32,31,30,30,29,29,28,27,27,26,26,25,24,24,23,23,22,21,21,20,20,19,18,18,17
	.byte	17,16,16,15,15,14,13,13,12,12,11,11,10,10,9,9,8,7,7,6,6,5,5,4,4,3,3,2,2,1,1,0

! ---- comparisons ----
! 0: equal, 1: not (NaN too)
	.align	5
	.global	___wrap___eqdf2
	.global	___wrap___nedf2
___wrap___eqdf2:
___wrap___nedf2:
	cmp/eq	r5, r7
	bf	2f
	cmp/eq	r4, r6
	mov	r4, r0
	bf/s	1f
	shll	r0
	mov.l	.Lnan2, r1		! ffe00000: infinity's, doubled
	cmp/hs	r1, r0
	bt	3f
	rts
	mov	#0, r0
1:	mov	r6, r1			! 0 and -0 are equal
	shll	r1
	or	r1, r0
	or	r5, r0
	tst	r0, r0
	mov	#-1, r0
	rts
	negc	r0, r0
2:	rts
	mov	#1, r0
3:	mov.l	.Lreal_eq, r0
	jmp	@r0
	nop
	.align	2
.Lreal_eq: .long ___real___eqdf2
.Lnan2:	.long	0xffe00000

! -1, 0, 1: below, equal, above. What NaN gives is not the same for the two
	.macro	ORDER one, two, real
	.align	5
	.global	\one
	.global	\two
\one:
\two:
	mov.l	7f, r3			! ffe00000: infinity's, doubled
	mov	r4, r0
	shll	r0
	cmp/hs	r3, r0
	mov	r6, r1
	bt/s	9f
	shll	r1
	cmp/hs	r3, r1
	bt/s	9f
	mov	r4, r2
	or	r6, r2
	cmp/pz	r2
	bf	3f
	cmp/eq	r6, r4			! neither has a sign
	bt/s	1f
	cmp/gt	r6, r4
0:	bf/s	2f
	mov	#-1, r0
	rts
	mov	#1, r0
1:	cmp/eq	r7, r5
	bf/s	0b
	cmp/hi	r7, r5
	rts
	mov	#0, r0
2:	rts
	nop
3:	or	r1, r0
	or	r5, r0
	or	r7, r0
	tst	r0, r0
	bt	4f			! 0 and -0
	mov	r4, r2
	xor	r6, r2
	cmp/pz	r2
	bf/s	0b			! one sign: the one that has it is below
	cmp/gt	r6, r4
	cmp/eq	r6, r4			! both: the other way round
	bf/s	0b
	cmp/hi	r4, r6
	cmp/eq	r7, r5
	bf/s	0b
	cmp/hi	r5, r7
4:	rts
	mov	#0, r0
9:	mov.l	8f, r0
	jmp	@r0
	nop
	.align	2
7:	.long	0xffe00000
8:	.long	\real
	.endm

	ORDER	___wrap___ltdf2, ___wrap___ledf2, ___real___ledf2
	ORDER	___wrap___gtdf2, ___wrap___gedf2, ___real___gedf2
#endif
