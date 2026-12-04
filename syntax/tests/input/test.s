#include "defs.h"
#define SIZE 16
# a comment line. TODO: an alert
	.section .text
	.globl	main
	.type	main, @function
main:
	pushq	%rbp			# save the frame pointer
	movq	%rsp, %rbp; subq $SIZE, %rsp
	movl	$0x1F, -4(%rbp)
	movl	$0b101, %eax
	movl	$017, %ecx
	call	puts@PLT
	fld	%st(1)
1:	decl	%ecx
	jnz	1b
	jmp	2f
2:	leave	/* block comment */ ; ret
	.string	"hello\n\101"
	.byte	'a, '\n, 42
	.float	0f1.5e3
/* a block comment
   over two lines */
	ldr	x0, [sp, #16]	// AArch64 comment
	.ascii	"unclosed
	nop
