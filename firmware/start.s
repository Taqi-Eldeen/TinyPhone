	.syntax unified
	.arch armv5te
	.section .text._start, "ax", %progbits
	.code 32
	.global _start
_start:					@ r0 = USB functions, or 0 to run without a PC
	push	{r4, lr}
	ldr	r1, =__bss
	ldr	r2, =__end
	mov	r3, #0
1:	cmp	r1, r2
	strlo	r3, [r1], #4
	blo	1b
	mov	r1, sp
	mov	r4, sp			@ the boot ROM stack is only 1280 bytes: use our own
	ldr	sp, =0x7000CFC0
	ldr	r2, =fw_main
	blx	r2
	mov	sp, r4
	pop	{r4, pc}
	.ltorg
	.global __aeabi_uidiv
	.global __aeabi_uidivmod
	.type __aeabi_uidiv, %function
	.type __aeabi_uidivmod, %function
__aeabi_uidiv:
__aeabi_uidivmod:			@ r0 / r1 -> r0, remainder r1
	mov	r2, r0
	mov	r0, #0
	mov	r3, #1
1:	cmp	r1, #0x80000000
	cmplo	r1, r2
	lsllo	r1, r1, #1
	lsllo	r3, r3, #1
	blo	1b
2:	cmp	r2, r1
	subhs	r2, r2, r1
	addhs	r0, r0, r3
	lsr	r1, r1, #1
	lsrs	r3, r3, #1
	bne	2b
	mov	r1, r2
	bx	lr
