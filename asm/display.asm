; 32x32 monochrome framebuffer (src/hardware/display.h).
bits 64
default rel
%include "core.inc"
section .text

; Locate pixel (edx x, r8d y) in framebuffer rcx: r10 = byte address, eax = bit mask.
%macro PIXEL 0
    and edx, 31
    and r8d, 31
    mov eax, edx
    shr eax, 3
    lea eax, [rax + r8*4]
    lea r10, [rcx + rax]
    mov ecx, edx
    and ecx, 7
    mov eax, 0x80
    shr eax, cl
%endmacro

; int z8_fb_get(rcx fb, edx x, r8d y)
EXPORT z8_fb_get
    PIXEL
    test [r10], al
    setnz al
    movzx eax, al
    ret

; void z8_fb_set(rcx fb, edx x, r8d y, r9d on)
EXPORT z8_fb_set
    PIXEL
    test r9d, r9d
    jz .off
    or [r10], al
    ret
.off:
    not eax
    and [r10], al
    ret

; void z8_fb_command(rcx fb, dl cmd)
EXPORT z8_fb_command
    xor eax, eax
    cmp dl, Z8_DISP_CLEAR
    je .fill
    cmp dl, Z8_DISP_INVERT
    je .invert
    cmp dl, Z8_DISP_FILL
    jne .out
    mov rax, -1
.fill:
    xor edx, edx
.f:
    mov [rcx + rdx*8], rax
    inc edx
    cmp edx, Z8_FB_BYTES / 8
    jb .f
.out:
    ret
.invert:
    xor edx, edx
.i:
    not qword [rcx + rdx*8]
    inc edx
    cmp edx, Z8_FB_BYTES / 8
    jb .i
    ret

; int z8_fb_count(rcx fb)
EXPORT z8_fb_count
    xor eax, eax
    xor r8d, r8d
.next:
    mov rdx, [rcx + r8*8]
.bit:
    test rdx, rdx
    jz .done
    lea r9, [rdx - 1]
    and rdx, r9
    inc eax
    jmp .bit
.done:
    inc r8d
    cmp r8d, Z8_FB_BYTES / 8
    jb .next
    ret
