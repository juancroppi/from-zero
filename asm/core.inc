; Shared scaffolding for the ZERO-8 core written in NASM.
; Public functions follow the Windows x64 ABI and are declared in src/core/*.h
; and src/hardware/*.h. Narrow arguments may carry garbage in their upper bits.
%ifndef Z8_CORE_INC
%define Z8_CORE_INC
%include "common.inc"
%include "z8_layout.inc"

; Frame for functions that call others. Saves every callee-saved register and
; reserves 48 bytes of outgoing arguments plus %1 bytes of locals at [rsp+LOCALS].
%define LOCALS 48
%macro ENTER 1
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    %assign %%frame ((LOCALS + (%1) + 15) & ~15) + 8
    sub rsp, %%frame
%endmacro
%macro LEAVE 1
    %assign %%frame ((LOCALS + (%1) + 15) & ~15) + 8
    add rsp, %%frame
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
%endmacro

; Zero %2 bytes at [%1]. Clobbers rax, rcx, rdi.
%macro ZERO 2
    lea rdi, [%1]
    mov ecx, %2
    xor eax, eax
    rep stosb
%endmacro

; Copy %3 bytes from [%2] to [%1]. Clobbers rcx, rsi, rdi.
%macro COPY 3
    lea rdi, [%1]
    lea rsi, [%2]
    mov ecx, %3
    rep movsb
%endmacro

; Upper-case the ASCII byte in %1 (32-bit register). Clobbers r11d.
%macro UPPER 1
    lea r11d, [%1 - 'a']
    cmp r11d, 25
    ja %%done
    sub %1, 32
%%done:
%endmacro

; Jump through a table of 32-bit relative offsets. Clobbers r10, r11.
%macro DISPATCH 2
    lea r10, [%1]
    movsxd r11, dword [r10 + %2*4]
    add r10, r11
    jmp r10
%endmacro
; JTAB table, function, label, ... targets function.label. Must be in .text.
%macro JTAB 3-*
align 4
%1:
%%base:
%xdefine %%fn %2
%rotate 2
%rep %0-2
    dd %%fn %+ .%1 - %%base
%rotate 1
%endrep
%endmacro

; String table: STRTAB name, "a", "b", ... defines an array of pointers.
%macro STRTAB 2-*
%assign %%n %0-1
%rotate 1
%assign %%i 0
%rep %%n
%%s %+ %%i: db %1, 0
%assign %%i %%i+1
%rotate 1
%endrep
align 8, db 0
%1:
%assign %%i 0
%rep %%n
    dq %%s %+ %%i
%assign %%i %%i+1
%endrep
%endmacro

; Pad from the start of a record (%1) up to offset %2.
%macro AT 2
    times (%2) - ($ - %1) db 0
%endmacro
%endif
