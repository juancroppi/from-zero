; I/O ports, terminal, random generator and timer (src/hardware/io.h).
bits 64
default rel
%include "core.inc"
extern z8_kbd_reset, z8_kbd_push, z8_kbd_pop, z8_kbd_peek
extern z8_fb_get, z8_fb_set, z8_fb_command

section .text

; void z8_io_reset(rcx io, rdx fb)
EXPORT z8_io_reset
    push rdi
    mov r8, rcx
    ZERO r8, IO_SIZE
    pop rdi
    mov [r8 + IO_fb], rdx
    mov word [r8 + IO_lfsr], Z8_RAND_SEED
    mov word [r8 + IO_vector], Z8_DEFAULT_VECTOR
    ret

; int z8_io_valid(ecx port)
EXPORT z8_io_valid
    xor eax, eax
    cmp ecx, PORT_COUNT
    setb al
    ret

; int z8_port_parse(rcx name)
EXPORT z8_port_parse
    lea r8, [z8_ports]
    xor r9d, r9d
.row:
    mov rdx, [r8]
    mov r10, rcx
.cmp:
    movzx eax, byte [r10]
    UPPER eax
    cmp al, [rdx]
    jne .next
    inc rdx
    inc r10
    test eax, eax
    jnz .cmp
    mov eax, r9d
    ret
.next:
    add r8, PORTINFO_SIZE
    inc r9d
    cmp r9d, PORT_COUNT
    jb .row
    mov eax, -1
    ret

; int z8_io_can_write(ecx port, dl v)
EXPORT z8_io_can_write
    xor eax, eax
    cmp ecx, PORT_COUNT
    jae .out
    cmp ecx, PORT_DISP
    jne .ok
    cmp dl, Z8_DISP_FILL
    ja .out
.ok:
    mov eax, 1
.out:
    ret

; void z8_term_putc(rcx io, dl c)
EXPORT z8_term_putc
    movzx edx, dl
    mov [rcx + IO_last_char], dl
    inc qword [rcx + IO_term_total]
    movsxd r8, dword [rcx + IO_term_len]
    cmp edx, 13
    je .out
    cmp edx, 8
    jne .append
    test r8d, r8d
    jz .out
    dec r8
    mov [rcx + IO_term_len], r8d
    mov byte [rcx + r8 + IO_term], 0
    ret
.append:
    cmp r8d, Z8_TERM_CAP - 1
    jl .filter
    ; Drop the older half of the buffer.
    sub r8, Z8_TERM_CAP / 2
    mov [rcx + IO_term_len], r8d
    xor r9d, r9d
.shift:
    mov al, [rcx + r9 + IO_term + Z8_TERM_CAP / 2]
    mov [rcx + r9 + IO_term], al
    inc r9
    cmp r9, r8
    jb .shift
.filter:
    cmp edx, 9
    jne .notab
    mov edx, ' '
.notab:
    cmp edx, 10
    je .store
    lea eax, [rdx - 32]
    cmp eax, 126 - 32
    mov eax, '.'
    cmova edx, eax
.store:
    mov [rcx + r8 + IO_term], dl
    mov byte [rcx + r8 + IO_term + 1], 0
    inc dword [rcx + IO_term_len]
.out:
    ret

; void z8_term_clear(rcx io)
EXPORT z8_term_clear
    mov dword [rcx + IO_term_len], 0
    mov byte [rcx + IO_term], 0
    ret

; eax = next LFSR state after io->lfsr. Clobbers r8d, r9d.
lfsr_next:
    movzx eax, word [rcx + IO_lfsr]
    mov r8d, 8
.loop:
    xor r9d, r9d
    shr eax, 1
    sbb r9d, r9d
    and r9d, 0xB400
    xor eax, r9d
    dec r8d
    jnz .loop
    ret

; uint8_t z8_io_read(rcx io, edx port)
EXPORT z8_io_read
    inc dword [rcx + IO_io_ops]
    cmp edx, PORT_KEY
    je .key
    cmp edx, PORT_RAND
    jne z8_io_peek
    call lfsr_next
    mov [rcx + IO_lfsr], ax
    movzx eax, al
    ret
.key:
    add rcx, IO_kbd
    jmp z8_kbd_pop

%macro PEEK8 1
    movzx eax, byte [rcx + %1]
    ret
%endmacro

; uint8_t z8_io_peek(rcx io, edx port)
EXPORT z8_io_peek
    cmp edx, PORT_COUNT
    jae .none
    mov edx, edx
    DISPATCH peek_tab, rdx
.text:  PEEK8 IO_last_char
.key:   add rcx, IO_kbd
        jmp z8_kbd_peek
.led:   PEEK8 IO_led
.disp:  PEEK8 IO_disp_cmd
.keys:  PEEK8 {IO_kbd + KBD_count}
.px:    PEEK8 IO_plot_x
.py:    PEEK8 IO_plot_y
.plot:  movzx edx, byte [rcx + IO_plot_x]
        movzx r8d, byte [rcx + IO_plot_y]
        mov rcx, [rcx + IO_fb]
        jmp z8_fb_get
.rand:  call lfsr_next
        movzx eax, al
        ret
.timer: PEEK8 IO_timer
.vecl:  PEEK8 IO_vector
.vech:  PEEK8 {IO_vector + 1}
.none:  xor eax, eax
        ret

; void z8_io_write(rcx io, edx port, r8b v)
EXPORT z8_io_write
    inc dword [rcx + IO_io_ops]
    cmp edx, PORT_COUNT
    jae .none
    mov edx, edx
    movzx r8d, r8b
    DISPATCH write_tab, rdx
.text:  mov edx, r8d
        jmp z8_term_putc
.key:   add rcx, IO_kbd
        mov edx, r8d
        jmp z8_kbd_push
.led:   mov [rcx + IO_led], r8b
        ret
.disp:  mov [rcx + IO_disp_cmd], r8b
        inc dword [rcx + IO_fb_writes]
        mov rcx, [rcx + IO_fb]
        mov edx, r8d
        jmp z8_fb_command
.keys:  add rcx, IO_kbd
        jmp z8_kbd_reset
.px:    and r8d, 31
        mov [rcx + IO_plot_x], r8b
        ret
.py:    and r8d, 31
        mov [rcx + IO_plot_y], r8b
        ret
.plot:  inc dword [rcx + IO_fb_writes]
        mov r9d, r8d
        movzx edx, byte [rcx + IO_plot_x]
        movzx r8d, byte [rcx + IO_plot_y]
        mov rcx, [rcx + IO_fb]
        jmp z8_fb_set
.rand:  imul eax, r8d, 0x0101
        mov edx, Z8_RAND_SEED
        test r8d, r8d
        cmovz eax, edx
        mov [rcx + IO_lfsr], ax
        ret
.timer: mov [rcx + IO_timer], r8b
        imul eax, r8d, Z8_TIMER_UNIT
        mov [rcx + IO_timer_left], eax
        mov dword [rcx + IO_irq_pending], 0
        ret
.vecl:  mov [rcx + IO_vector], r8b
        ret
.vech:  mov [rcx + IO_vector + 1], r8b
.none:  ret

; void z8_io_tick(rcx io, edx cycles)
EXPORT z8_io_tick
    movzx eax, byte [rcx + IO_timer]
    test eax, eax
    jz .out
    mov r8d, [rcx + IO_timer_left]
    sub r8d, edx
    jg .store
    mov dword [rcx + IO_irq_pending], 1
    imul eax, eax, Z8_TIMER_UNIT
.again:
    add r8d, eax
    test r8d, r8d
    jle .again
.store:
    mov [rcx + IO_timer_left], r8d
.out:
    ret

JTAB peek_tab, z8_io_peek, text, key, led, disp, keys, px, py, plot, rand, timer, vecl, vech
JTAB write_tab, z8_io_write, text, key, led, disp, keys, px, py, plot, rand, timer, vecl, vech

section .rdata
%macro PORTS 1
    %1 "TEXT", "Last character written", "Append a character to the terminal"
    %1 "KEY", "Next key code, or 0 if none", "Inject a key code into the buffer"
    %1 "LED", "Current LED pattern", "Set the 8 LEDs (bit 7 leftmost)"
    %1 "DISP", "Last display command", "0 clear, 1 invert, 2 fill the display"
    %1 "KEYS", "Number of buffered keys", "Discard all buffered keys"
    %1 "PLOTX", "Plot X coordinate", "Set plot X (0-31, wraps)"
    %1 "PLOTY", "Plot Y coordinate", "Set plot Y (0-31, wraps)"
    %1 "PLOT", "Pixel at (X,Y): 0 or 1", "Set pixel at (X,Y): 0 off, else on"
    %1 "RAND", "Next pseudo-random byte", "Reseed the generator (0 = default seed)"
    %1 "TIMER", "Timer setting", "Interrupt every n*64 cycles (0 = off)"
    %1 "VECL", "Interrupt vector low byte", "Set interrupt vector low byte"
    %1 "VECH", "Interrupt vector high byte", "Set interrupt vector high byte"
%endmacro

%macro PORT_STR 3
%assign n n+1
ps_%+n: db %1, 0
pr_%+n: db %2, 0
pw_%+n: db %3, 0
%endmacro
%macro PORT_ROW 3
%assign n n+1
    dq ps_%+n, pr_%+n, pw_%+n
%endmacro

%assign n 0
PORTS PORT_STR
%if n != PORT_COUNT
%error "io.asm: port table does not match PORT_COUNT"
%endif
align 8, db 0
global z8_ports
z8_ports:
%assign n 0
PORTS PORT_ROW
