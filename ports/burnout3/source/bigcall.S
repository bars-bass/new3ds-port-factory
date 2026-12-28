@ uint32_t b3_big(void *fn, const uint32_t *pre, int p, const void *args, int n): вызвать fn(pre[0..p-1], args[0..n-1]); p + n >= 4
	.syntax unified
	.arm
	.section .text.b3_big, "ax", %progbits
	.global b3_big
	.type b3_big, %function
b3_big:
	push {r4, r5, r6, r7, fp, lr}
	mov fp, sp
	ldr r4, [fp, #24]
	add r5, r2, r4
	add r5, r5, #1
	bic r5, r5, #1
	sub sp, sp, r5, lsl #2
	mov r6, r0
	mov ip, sp
	cmp r2, #0
1:	ldrne lr, [r1], #4
	strne lr, [ip], #4
	subsne r2, r2, #1
	bne 1b
2:	subs r4, r4, #4
	blt 3f
	ldmia r3!, {r0, r1, r2, lr}
	stmia ip!, {r0, r1, r2, lr}
	b 2b
3:	adds r4, r4, #4
4:	ldrne lr, [r3], #4
	strne lr, [ip], #4
	subsne r4, r4, #1
	bne 4b
	pop {r0, r1, r2, r3}
	blx r6
	mov sp, fp
	pop {r4, r5, r6, r7, fp, pc}
	.size b3_big, . - b3_big
