; Shared macros for the ZERO-8 host routines (Windows x64 ABI).
; ZERO-8 flag bits: Z=0x01 C=0x02 N=0x04 V=0x08 I=0x10

%macro EXPORT 1
    global %1
%1:
%endmacro

; Pack AL (result) and the host ZF/CF/SF/OF into EAX as result | flags<<8.
; Clobbers R10, R11. Must immediately follow the flag-producing instruction.
%macro PACK_FLAGS 0
    setz r10b
    setc r11b
    seto dl
    movzx eax, al
    movzx r10d, r10b
    movzx r11d, r11b
    movzx edx, dl
    lea r10d, [r10 + r11*2]
    lea r10d, [r10 + rdx*8]
    mov r11d, eax
    shr r11d, 7
    lea r10d, [r10 + r11*4]
    shl r10d, 8
    or eax, r10d
%endmacro

; Pack AL with carry in R11D (0/1); Z and N come from AL, V is clear.
%macro PACK_SHIFT 0
    movzx eax, al
    xor r10d, r10d
    test eax, eax
    setz r10b
    lea r10d, [r10 + r11*2]
    mov edx, eax
    shr edx, 7
    lea r10d, [r10 + rdx*4]
    shl r10d, 8
    or eax, r10d
%endmacro
