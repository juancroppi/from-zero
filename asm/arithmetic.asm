; ZERO-8 arithmetic executed by the host x86-64 ALU.
; Because the host operates on 8-bit registers, its carry, zero, sign and
; overflow flags are exactly the flags an 8-bit CPU would produce.
bits 64
default rel
%include "common.inc"
section .text

; uint32_t z8_alu_add(ecx a, edx b, r8d carry_in)
EXPORT z8_alu_add
    mov eax, ecx
    bt r8d, 0               ; CF = carry_in
    adc al, dl
    PACK_FLAGS
    ret

; uint32_t z8_alu_sub(ecx a, edx b, r8d borrow_in)
EXPORT z8_alu_sub
    mov eax, ecx
    bt r8d, 0               ; CF = borrow_in
    sbb al, dl
    PACK_FLAGS
    ret

; uint32_t z8_alu_mul(ecx a, edx b) -> 16-bit unsigned product
EXPORT z8_alu_mul
    mov eax, ecx
    mul dl                  ; AX = AL * DL
    movzx eax, ax
    ret
