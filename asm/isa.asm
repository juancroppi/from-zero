; Instruction table, decoder and encoder (src/core/isa.h).
; The rows come from Z8_ISA_LIST in that header through the generated include.
bits 64
default rel
%include "core.inc"
extern z8_tr

%define LEN_0 1
%define LEN_1 2
%define LEN_2 2
%define LEN_3 3
%define LEN_4 3
%define LEN_5 3
%define LEN_6 4
%define LEN_7 4
%define LEN_8 4
%define LEN_9 4
%define LEN_10 2
%define LEN_11 3

section .text

; const Z8InsnDef *z8_isa_lookup(cl opcode)
EXPORT z8_isa_lookup
    movzx ecx, cl
    lea rax, [by_opcode]
    mov rax, [rax + rcx*8]
    ret

; int z8_isa_is_mnemonic(rcx name)
EXPORT z8_isa_is_mnemonic
    lea r8, [z8_isa]
    mov r9d, OP_COUNT
.row:
    mov rdx, [r8 + DEF_mnemonic]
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
    mov eax, 1
    ret
.next:
    add r8, DEF_SIZE
    dec r9d
    jnz .row
    xor eax, eax
    ret

; int z8_form_length(ecx f)
EXPORT z8_form_length
    mov ecx, ecx
    lea rax, [lengths]
    movzx eax, byte [rax + rcx]
    ret

; const char *z8_form_syntax(ecx f)
EXPORT z8_form_syntax
    mov ecx, ecx
    lea rax, [syntax]
    mov rcx, [rax + rcx*8]
    jmp z8_tr

; const char *z8_form_encoding(ecx f)
EXPORT z8_form_encoding
    mov ecx, ecx
    lea rax, [encoding]
    mov rax, [rax + rcx*8]
    ret

; const char *z8_category_name(ecx c)
EXPORT z8_category_name
    mov ecx, ecx
    lea rax, [categories]
    mov rcx, [rax + rcx*8]
    jmp z8_tr

; void z8_flags_mask_text(cl mask, rdx out)
EXPORT z8_flags_mask_text
    movzx r8d, cl
    and r8d, Z8_FLAGS_ALL
    jnz .some
    mov word [rdx], '-'
    ret
.some:
    lea r9, [letters]
    xor ecx, ecx
.loop:
    bt r8d, ecx
    jnc .skip
    mov al, [r9 + rcx]
    mov [rdx], al
    inc rdx
.skip:
    inc ecx
    cmp ecx, 5
    jb .loop
    mov byte [rdx], 0
    ret

; Z8DecodeStatus z8_decode(rcx b, dx addr, r8 out)
EXPORT z8_decode
    movzx eax, byte [rcx]
    lea r9, [by_opcode]
    mov r9, [r9 + rax*8]
    mov [r8 + INSN_def], r9
    mov [r8 + INSN_addr], dx
    mov byte [r8 + INSN_reg], 0
    mov byte [r8 + INSN_reg2], 0
    mov word [r8 + INSN_imm], 0
    mov [r8 + INSN_bytes], al
    test r9, r9
    jz .bad_op
    movzx edx, byte [r9 + DEF_length]
    mov eax, 1
.copy:
    cmp eax, edx
    jae .copied
    mov r10b, [rcx + rax]
    mov [r8 + rax + INSN_bytes], r10b
    inc eax
    jmp .copy
.copied:
    mov eax, [r9 + DEF_form]
    DISPATCH dec_tab, rax
.r:
    mov al, [rcx + 1]
    mov [r8 + INSN_reg], al
    jmp .check
.rr:
    call split
    jmp .check
.rbit:
    mov al, [rcx + 1]
    mov [r8 + INSN_reg], al
    movzx eax, byte [rcx + 2]
    mov [r8 + INSN_imm], ax
    cmp eax, 7
    ja .bad
    jmp .check
.ri:
    mov al, [rcx + 1]
    mov [r8 + INSN_reg], al
    movzx eax, byte [rcx + 2]
    mov [r8 + INSN_imm], ax
    jmp .check
.rm:
    mov al, [rcx + 1]
    mov [r8 + INSN_reg], al
    mov ax, [rcx + 2]
    mov [r8 + INSN_imm], ax
    jmp .check
.rx:
    call split
    mov ax, [rcx + 2]
    mov [r8 + INSN_imm], ax
    jmp .check
.i:
    movzx eax, byte [rcx + 1]
    mov [r8 + INSN_imm], ax
    jmp .check
.a:
    mov ax, [rcx + 1]
    mov [r8 + INSN_imm], ax
.check:
    mov al, [r8 + INSN_reg]
    or al, [r8 + INSN_reg2]
    cmp al, 3
    ja .bad
    mov eax, DEC_OK
    ret
.bad:
    mov eax, DEC_BAD_OPERAND
    ret
.bad_op:
    mov eax, DEC_BAD_OPCODE
    ret

split:
    movzx eax, byte [rcx + 1]
    mov edx, eax
    shr eax, 4
    and edx, 15
    mov [r8 + INSN_reg], al
    mov [r8 + INSN_reg2], dl
    ret

; int z8_encode(rcx d, edx r, r8d r2, r9w imm, [rsp+40] out)
EXPORT z8_encode
    mov rax, [rsp + 40]
    mov r10b, [rcx + DEF_opcode]
    mov [rax], r10b
    movzx r9d, r9w
    push rcx
    mov ecx, [rcx + DEF_form]
    DISPATCH enc_tab, rcx
.r:
    mov [rax + 1], dl
    jmp .done
.rr:
    shl edx, 4
    or edx, r8d
    mov [rax + 1], dl
    jmp .done
.ri:
    mov [rax + 1], dl
    mov [rax + 2], r9b
    jmp .done
.rx:
    shl edx, 4
    or edx, r8d
.rm:
    mov [rax + 1], dl
    mov [rax + 2], r9w
    jmp .done
.i:
    mov [rax + 1], r9b
    jmp .done
.a:
    mov [rax + 1], r9w
.done:
    pop rcx
    movzx eax, byte [rcx + DEF_length]
    ret

JTAB dec_tab, z8_decode, check, r, rr, ri, rbit, ri, rm, rm, rx, rx, i, a
JTAB enc_tab, z8_encode, done, r, rr, ri, ri, ri, rm, rm, rx, rx, i, a

%macro ROW_STR 9
mn_%1: db %3, 0
beh_%1: db %8, 0
ex_%1: db %9, 0
%endmacro

%macro ROW_DEF 9
row_%1:
    AT row_%1, DEF_op
    dd OP_%1
    AT row_%1, DEF_opcode
    db %2
    AT row_%1, DEF_mnemonic
    dq mn_%1
    AT row_%1, DEF_form
    dd %4
    AT row_%1, DEF_length
    db LEN_%4
    AT row_%1, DEF_cycles
    db %5
    AT row_%1, DEF_cat
    dd %6
    AT row_%1, DEF_flags
    db %7
    AT row_%1, DEF_behavior
    dq beh_%1
    AT row_%1, DEF_example
    dq ex_%1
    AT row_%1, DEF_SIZE
%endmacro

%macro ROW_MAP 9
%xdefine SLOT_%2 row_%1
%endmacro

section .rdata
ISA_ROWS ROW_STR
ISA_ROWS ROW_MAP

letters: db "ZCNVI"
lengths:
%assign i 0
%rep 12
    db LEN_%+i
%assign i i+1
%endrep

STRTAB syntax, "", "r", "dst, src", "r, imm8", "r, bit", "r[, port]", \
    "r, [addr]", "[addr], r", "r, [addr+x]", "[addr+x], r", "imm8", "addr"
STRTAB encoding, "op", "op rr", "op ds", "op rr ii", "op rr bb", "op rr pp", \
    "op rr lo hi", "op rr lo hi", "op rx lo hi", "op rx lo hi", "op ii", "op lo hi"
STRTAB categories, "Data movement", "Arithmetic", "Logic", "Bit manipulation", \
    "Control flow", "Input / output", "System"

align 8, db 0
global z8_isa
z8_isa:
ISA_ROWS ROW_DEF

by_opcode:
%assign i 0
%rep 256
%ifdef SLOT_%[i]
    dq SLOT_%[i]
%else
    dq 0
%endif
%assign i i+1
%endrep
