; ZERO-8 status flags (src/core/flags.h).
bits 64
default rel
%include "core.inc"
extern z8_tr
section .text

; uint8_t z8_flags_zn(cl v)
EXPORT z8_flags_zn
    xor eax, eax
    mov edx, Z8_FLAG_Z
    test cl, cl
    cmovz eax, edx
    mov edx, Z8_FLAG_N
    cmovs eax, edx
    ret

; uint8_t z8_flags_merge(cl flags, dl mask, r8b value)
EXPORT z8_flags_merge
    and r8d, edx
    not edx
    and ecx, edx
    or ecx, r8d
    and ecx, Z8_FLAGS_ALL
    mov eax, ecx
    ret

; void z8_flags_format(cl flags, rdx out)
EXPORT z8_flags_format
    movzx r8d, cl
    lea r9, [letters]
    xor ecx, ecx
.loop:
    mov al, [r9 + rcx]
    bt r8d, ecx
    jc .store
    add al, 32
.store:
    mov [rdx + rcx], al
    inc ecx
    cmp ecx, 5
    jb .loop
    mov byte [rdx + 5], 0
    ret

; const char *z8_flag_name(ecx bit)
EXPORT z8_flag_name
    lea rax, [unknown]
    cmp ecx, 5
    jae .out
    mov ecx, ecx
    lea rax, [names]
    mov rax, [rax + rcx*8]
.out:
    ret

; const char *z8_flag_help(ecx bit)
EXPORT z8_flag_help
    cmp ecx, 5
    jae .none
    mov ecx, ecx
    lea rax, [help]
    mov rcx, [rax + rcx*8]
    jmp z8_tr
.none:
    lea rax, [empty]
    ret

section .rdata
letters: db "ZCNVI"
unknown: db "?", 0
empty: db 0
STRTAB names, "ZERO", "CARRY", "NEGATIVE", "OVERFLOW", "INTERRUPT"
STRTAB help, \
    "ZERO: set when the result of the last operation was 0. Tested by JZ and JNZ.", \
    "CARRY: set on unsigned overflow, on a borrow in subtraction, or by the bit shifted out. Tested by JC and JNC.", \
    "NEGATIVE: copies bit 7 of the result, the sign bit of a signed number. Tested by JN and JP.", \
    "OVERFLOW: set when a signed result does not fit in -128..127, or a product exceeds 255.", \
    "INTERRUPT ENABLE: when set, the timer interrupt may interrupt the program. Controlled by EI and DI."
