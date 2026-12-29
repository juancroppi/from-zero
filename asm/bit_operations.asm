; ZERO-8 single-bit shifts and rotates.
bits 64
default rel
%include "common.inc"
section .text

EXPORT z8_bit_shl
    mov eax, ecx
    xor r11d, r11d
    shl al, 1
    setc r11b
    PACK_SHIFT
    ret

EXPORT z8_bit_shr
    mov eax, ecx
    xor r11d, r11d
    shr al, 1
    setc r11b
    PACK_SHIFT
    ret

EXPORT z8_bit_rol
    mov eax, ecx
    xor r11d, r11d
    rol al, 1
    setc r11b
    PACK_SHIFT
    ret

EXPORT z8_bit_ror
    mov eax, ecx
    xor r11d, r11d
    ror al, 1
    setc r11b
    PACK_SHIFT
    ret

; Brian Kernighan's loop: each iteration clears the lowest set bit.
EXPORT z8_bit_popcount
    movzx ecx, cl
    xor eax, eax
.loop:
    test ecx, ecx
    jz .done
    lea edx, [rcx-1]
    and ecx, edx
    inc eax
    jmp .loop
.done:
    ret
