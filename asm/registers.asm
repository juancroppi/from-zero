; ZERO-8 register file (src/core/registers.h).
bits 64
default rel
%include "core.inc"
section .text

; void z8_regs_reset(rcx regs)
EXPORT z8_regs_reset
    xor eax, eax
%assign i 0
%rep REGS_SIZE
    mov byte [rcx + i], al
%assign i i+1
%endrep
    mov word [rcx + REGS_pc], Z8_PROGRAM_BASE
    mov word [rcx + REGS_sp], Z8_STACK_TOP
    ret

; const char *z8_reg_name(ecx reg)
EXPORT z8_reg_name
    lea rax, [unknown]
    cmp ecx, 4
    jae .out
    mov ecx, ecx
    lea rax, [names]
    lea rax, [rax + rcx*2]
.out:
    ret

; int z8_reg_parse(rcx name)
EXPORT z8_reg_parse
    test rcx, rcx
    jz .bad
    movzx eax, byte [rcx]
    test eax, eax
    jz .bad
    cmp byte [rcx + 1], 0
    jne .bad
    UPPER eax
    sub eax, 'A'
    cmp eax, 4
    jb .out
.bad:
    mov eax, -1
.out:
    ret

section .rdata
names: db "A", 0, "B", 0, "C", 0, "D", 0
unknown: db "?", 0
