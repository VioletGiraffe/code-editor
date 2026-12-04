; NASM. TODO: an alert
%include "macros.inc"
%define COUNT 10
%macro PRINT 2
	mov	rsi, %1
	mov	rdx, %2
%%skip:
%endmacro
%ifdef DEBUG
	%warning "debug build"
%endif

[bits 64]
default rel
section .data
msg	db	"Hello", 10, 0
len	equ	$ - msg
buf	resb	64
quoted	db	'single', `back\tquoted\n`

section .text
global _start
_start:
	mov	eax, 0x1F
	mov	ebx, 1Fh
	mov	ecx, 0b1010
	mov	edx, 1010b
	mov	r8d, 0o17
	mov	r9w, 17q
	mov	al, $0F
	movss	xmm0, [rel float_value]
	vaddps	ymm1, ymm2, zmm31
	mov	qword [rsp + 8], r15
	jmp	short .local
.local:	times 4 nop
	ret
float_value	dd	1.5e3
bad	db	"unclosed
	nop
