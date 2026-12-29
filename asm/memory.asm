; Memory map and RAM (src/core/memory.h).
bits 64
default rel
%include "core.inc"
extern z8_mem_copy

%define RWX (PERM_R | PERM_W | PERM_X)
%define RW (PERM_R | PERM_W)
%define REGIONS 9

section .text

; const Z8Region *z8_region_at(cx addr)
EXPORT z8_region_at
    movzx ecx, cx
    lea rax, [z8_regions]
    mov edx, REGIONS - 1
.loop:
    cmp ecx, [rax + REGION_end]
    jbe .out
    add rax, REGION_SIZE
    dec edx
    jnz .loop
.out:
    ret

; int z8_mem_perms(ecx addr)
EXPORT z8_mem_perms
    mov eax, RWX
    cmp ecx, Z8_RESERVED_BASE
    jb .out
    xor eax, eax
    cmp ecx, 0xFFFF
    ja .out
    call z8_region_at
    mov eax, [rax + REGION_perms]
.out:
    ret

; void z8_mem_reset(rcx m)
EXPORT z8_mem_reset
    push rdi
    push rsi
    mov rdx, rcx
    ZERO rdx, MEM_SIZE
    COPY {rdx + MEM_data + Z8_ROM_BASE}, rom_id, rom_len
    COPY {rdx + MEM_data + 0xFF40}, rom_tables, rom_tables_len
    pop rsi
    pop rdi
    ret

; void z8_mem_poke(rcx m, dx addr, r8b v)
EXPORT z8_mem_poke
    movzx edx, dx
    mov [rcx + rdx + MEM_data], r8b
    inc dword [rcx + MEM_generation]
    mov eax, [rcx + MEM_generation]
    mov [rcx + rdx*4 + MEM_stamp], eax
    ret

; void z8_mem_load(rcx m, dx addr, r8 src, r9d len)
EXPORT z8_mem_load
    test r9d, r9d
    jle .out
    movzx edx, dx
    mov eax, Z8_MEM_SIZE
    sub eax, edx
    cmp r9d, eax
    cmova r9d, eax
    lea rcx, [rcx + rdx + MEM_data]
    mov rdx, r8
    mov r8d, r9d
    jmp z8_mem_copy
.out:
    ret

%macro REGION 5
%%r:
    AT %%r, REGION_id
    dd %1
    AT %%r, REGION_name
    dq %2
    AT %%r, REGION_start
    dd %3
    AT %%r, REGION_end
    dd %4
    AT %%r, REGION_perms
    dd %5
    AT %%r, REGION_SIZE
%endmacro

section .rdata
rom_id: db "ZERO-8 SYSTEM ROM v1.0 - FROM ZERO", 0
rom_len equ $ - rom_id
; 0xFF40: bit masks 0..7, 0xFF48: masks 7..0, 0xFF50: hex digits.
rom_tables: db 1, 2, 4, 8, 16, 32, 64, 128, 128, 64, 32, 16, 8, 4, 2, 1, "0123456789ABCDEF"
rom_tables_len equ $ - rom_tables

n_ram: db "General RAM", 0
n_stack: db "Stack", 0
n_prog: db "Program", 0
n_exp: db "Expansion RAM", 0
n_res: db "Reserved", 0
n_fb: db "Framebuffer", 0
n_io: db "I/O registers", 0
n_rom: db "System ROM", 0

align 8, db 0
global z8_regions
z8_regions:
    REGION REG_RAM, n_ram, 0x0000, 0x7BFF, RWX
    REGION REG_STACK, n_stack, 0x7C00, 0x7FFF, RWX
    REGION REG_PROGRAM, n_prog, 0x8000, 0xBFFF, RWX
    REGION REG_EXPANSION, n_exp, 0xC000, 0xCFFF, RWX
    REGION REG_RESERVED, n_res, 0xD000, 0xEFFF, 0
    REGION REG_FB, n_fb, 0xF000, 0xF07F, RW
    REGION REG_MMIO, n_io, 0xF080, Z8_MMIO_BASE + PORT_COUNT - 1, RW
    REGION REG_RESERVED, n_res, Z8_MMIO_BASE + PORT_COUNT, 0xFEFF, 0
    REGION REG_ROM, n_rom, 0xFF00, 0xFFFF, PERM_R

global z8_region_count
z8_region_count: dd REGIONS
