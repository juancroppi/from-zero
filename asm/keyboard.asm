; Keyboard ring buffer (src/hardware/keyboard.h).
bits 64
default rel
%include "core.inc"
%if (Z8_KEYBUF & (Z8_KEYBUF - 1)) || (KBD_SIZE % 4)
%error "keyboard.asm: unsupported keyboard layout"
%endif
section .text

; void z8_kbd_reset(rcx k)
EXPORT z8_kbd_reset
    xor eax, eax
%assign i 0
%rep KBD_SIZE / 4
    mov dword [rcx + i], eax
%assign i i+4
%endrep
    ret

; int z8_kbd_push(rcx k, dl key)
EXPORT z8_kbd_push
    xor eax, eax
    test dl, dl
    jz .out
    mov r8d, [rcx + KBD_count]
    cmp r8d, Z8_KEYBUF
    je .full
    add r8d, [rcx + KBD_head]
    and r8d, Z8_KEYBUF - 1
    mov [rcx + r8 + KBD_buf], dl
    inc dword [rcx + KBD_count]
    mov eax, 1
.out:
    ret
.full:
    inc dword [rcx + KBD_dropped]
    ret

; uint8_t z8_kbd_pop(rcx k)
EXPORT z8_kbd_pop
    xor eax, eax
    cmp dword [rcx + KBD_count], 0
    je .out
    movsxd rdx, dword [rcx + KBD_head]
    movzx eax, byte [rcx + rdx + KBD_buf]
    inc edx
    and edx, Z8_KEYBUF - 1
    mov [rcx + KBD_head], edx
    dec dword [rcx + KBD_count]
.out:
    ret

; uint8_t z8_kbd_peek(rcx k)
EXPORT z8_kbd_peek
    xor eax, eax
    cmp dword [rcx + KBD_count], 0
    je .out
    movsxd rdx, dword [rcx + KBD_head]
    movzx eax, byte [rcx + rdx + KBD_buf]
.out:
    ret
