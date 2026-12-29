; Bulk memory helpers built on the x86 string instructions.
; RDI and RSI are callee-saved under the Windows x64 ABI.
bits 64
default rel
%include "common.inc"
section .text

; void z8_mem_fill(rcx dst, edx value, r8 count)
EXPORT z8_mem_fill
    push rdi
    mov rdi, rcx
    mov eax, edx
    mov rcx, r8
    cld
    rep stosb
    pop rdi
    ret

; void z8_mem_copy(rcx dst, rdx src, r8 count)  (ranges must not overlap)
EXPORT z8_mem_copy
    push rdi
    push rsi
    mov rdi, rcx
    mov rsi, rdx
    mov rcx, r8
    cld
    rep movsb
    pop rsi
    pop rdi
    ret

; int64_t z8_mem_find(rcx hay, rdx hay_len, r8 needle, r9 needle_len)
EXPORT z8_mem_find
    push rsi
    push rdi
    cld
    test r9, r9
    jz .missing
    cmp rdx, r9
    jb .missing
    sub rdx, r9             ; last valid start offset
    mov r10, rcx
    xor r11d, r11d
.scan:
    lea rsi, [r10 + r11]
    mov rdi, r8
    mov rcx, r9
    repe cmpsb
    je .found
    inc r11
    cmp r11, rdx
    jbe .scan
.missing:
    mov rax, -1
    jmp .out
.found:
    mov rax, r11
.out:
    pop rdi
    pop rsi
    ret

; uint32_t z8_mem_checksum(rcx data, rdx count)
; Fletcher-16: s1 = (s1 + byte) % 255, s2 = (s2 + s1) % 255.
EXPORT z8_mem_checksum
    xor r8d, r8d
    xor r9d, r9d
    test rdx, rdx
    jz .done
.loop:
    movzx eax, byte [rcx]
    add r8d, eax
    cmp r8d, 255
    jb .s1
    sub r8d, 255
.s1:
    add r9d, r8d
    cmp r9d, 255
    jb .s2
    sub r9d, 255
.s2:
    inc rcx
    dec rdx
    jnz .loop
.done:
    shl r9d, 8
    lea eax, [r8 + r9]
    ret
