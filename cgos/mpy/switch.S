! V110PYTHON: void mpy_switch(void **from, void *to): the Python app's scripts have a stack of their own
! (src/py_run.c). What a C function keeps (r8-r14, pr) goes on the stack that is left, its sp into *from;
! then the same back from the other one.
	.text
	.balign 4
	.global _mpy_switch
_mpy_switch:
	sts.l	pr, @-r15
	mov.l	r14, @-r15
	mov.l	r13, @-r15
	mov.l	r12, @-r15
	mov.l	r11, @-r15
	mov.l	r10, @-r15
	mov.l	r9, @-r15
	mov.l	r8, @-r15
	mov.l	r15, @r4
	mov	r5, r15
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r12
	mov.l	@r15+, r13
	mov.l	@r15+, r14
	lds.l	@r15+, pr
	rts
	nop
