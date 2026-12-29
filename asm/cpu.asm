; ZERO-8 CPU: bus, fetch and the instruction interpreter (src/core/cpu.h).
bits 64
default rel
%include "core.inc"

extern z8_tr, z8_regs_reset, z8_reg_name, z8_flags_zn, z8_flags_merge
extern z8_mem_reset, z8_mem_perms, z8_mem_poke, z8_region_at
extern z8_isa_lookup, z8_decode
extern z8_ports, z8_io_reset, z8_io_valid, z8_io_can_write, z8_io_read, z8_io_peek
extern z8_io_write, z8_io_tick, z8_term_clear
extern z8_alu_add, z8_alu_sub, z8_alu_mul
extern z8_bit_shl, z8_bit_shr, z8_bit_rol, z8_bit_ror

%define PRINT_LIMIT 1024
%define IRQ_CYCLES 6

; Field offsets from the start of a Z8Machine.
%define R_PC (M_regs + REGS_pc)
%define R_SP (M_regs + REGS_sp)
%define R_FL (M_regs + REGS_flags)
%define R_IR (M_regs + REGS_ir)
%define DATA (M_mem + MEM_data)
%define STAMP (M_mem + MEM_stamp)
%define GEN (M_mem + MEM_generation)
%define IOF(f) rbx + M_io + IO_ %+ f

section .text

; const char *z8_fault_name(ecx f)
EXPORT z8_fault_name
    cmp ecx, FAULT_COUNT
    jae .unknown
    mov ecx, ecx
    lea rax, [fault_names]
    mov rcx, [rax + rcx*8]
    jmp z8_tr
.unknown:
    lea rax, [unknown]
    ret

; void z8_machine_reset(rcx m)
EXPORT z8_machine_reset
    ENTER 0
    mov rbx, rcx
    ZERO rbx, M_SIZE
    lea rcx, [rbx + M_regs]
    call z8_regs_reset
    lea rcx, [rbx + M_mem]
    call z8_mem_reset
    lea rcx, [rbx + M_io]
    lea rdx, [rbx + DATA + Z8_FB_BASE]
    call z8_io_reset
    LEAVE 0

; port_write(rcx m, edx port, r8d v): writes a port and stamps changed framebuffer bytes.
port_write:
    cmp edx, PORT_DISP
    je .fb
    cmp edx, PORT_PLOT
    je .fb
    add rcx, M_io
    jmp z8_io_write
.fb:
    ENTER Z8_FB_BYTES
    mov rbx, rcx
    mov r12d, edx
    mov r13d, r8d
    mov rax, [rbx + M_io + IO_fb]
    COPY {rsp + LOCALS}, rax, Z8_FB_BYTES
    lea rcx, [rbx + M_io]
    mov edx, r12d
    mov r8d, r13d
    call z8_io_write
    mov rdx, [rbx + M_io + IO_fb]
    xor ecx, ecx
.loop:
    mov al, [rsp + LOCALS + rcx]
    cmp al, [rdx + rcx]
    je .same
    inc dword [rbx + GEN]
    mov eax, [rbx + GEN]
    mov [rbx + rcx*4 + STAMP + Z8_FB_BASE*4], eax
.same:
    inc ecx
    cmp ecx, Z8_FB_BYTES
    jb .loop
    LEAVE Z8_FB_BYTES

; uint8_t z8_peek(rcx m, dx a)
EXPORT z8_peek
    movzx edx, dx
    lea eax, [rdx - Z8_MMIO_BASE]
    cmp eax, PORT_COUNT
    jb .mmio
    movzx eax, byte [rcx + rdx + DATA]
    ret
.mmio:
    add rcx, M_io
    mov edx, eax
    jmp z8_io_peek

; int z8_bus_read(rcx m, edx a, r8 out)
EXPORT z8_bus_read
    push rbx
    push rsi
    push rdi
    sub rsp, 32
    mov rbx, rcx
    mov esi, edx
    mov rdi, r8
    mov ecx, esi
    call z8_mem_perms
    and eax, PERM_R
    jz .out
    lea edx, [rsi - Z8_MMIO_BASE]
    cmp edx, PORT_COUNT
    jb .mmio
    mov al, [rbx + rsi + DATA]
    jmp .store
.mmio:
    lea rcx, [rbx + M_io]
    call z8_io_read
.store:
    mov [rdi], al
    mov eax, 1
.out:
    add rsp, 32
    pop rdi
    pop rsi
    pop rbx
    ret

; can_write(ecx a, edx v) -> eax
can_write:
    push rbx
    push rsi
    sub rsp, 40
    mov ebx, ecx
    mov esi, edx
    call z8_mem_perms
    xor ecx, ecx
    test eax, PERM_W
    setnz cl
    mov eax, ecx
    jz .out
    lea ecx, [rbx - Z8_MMIO_BASE]
    cmp ecx, PORT_COUNT
    jae .out
    mov edx, esi
    call z8_io_can_write
.out:
    add rsp, 40
    pop rsi
    pop rbx
    ret

; int z8_bus_write(rcx m, edx a, r8b v)
EXPORT z8_bus_write
    push rbx
    push rsi
    push rdi
    sub rsp, 32
    mov rbx, rcx
    mov esi, edx
    movzx edi, r8b
    mov ecx, esi
    mov edx, edi
    call can_write
    test eax, eax
    jz .out
    lea edx, [rsi - Z8_MMIO_BASE]
    cmp edx, PORT_COUNT
    jae .ram
    mov rcx, rbx
    mov r8d, edi
    call port_write
    inc dword [rbx + GEN]
    mov eax, [rbx + GEN]
    mov [rbx + rsi*4 + STAMP], eax
    jmp .ok
.ram:
    lea rcx, [rbx + M_mem]
    mov edx, esi
    mov r8d, edi
    call z8_mem_poke
    lea eax, [rsi - Z8_FB_BASE]
    cmp eax, Z8_FB_BYTES
    jae .ok
    inc dword [rbx + M_io + IO_fb_writes]
.ok:
    mov eax, 1
.out:
    add rsp, 32
    pop rdi
    pop rsi
    pop rbx
    ret

; Z8Fault z8_fetch(rcx m, dx addr, r8 out)
EXPORT z8_fetch
    ENTER 0
    mov rbx, rcx
    movzx r12d, dx
    mov r13, r8
    ZERO r13, INSN_SIZE
    mov [r13 + INSN_addr], r12w
    mov ecx, r12d
    call z8_mem_perms
    test eax, PERM_X
    jz .bad_pc
    movzx ecx, byte [rbx + r12 + DATA]
    mov [r13 + INSN_bytes], cl
    call z8_isa_lookup
    test rax, rax
    jz .bad_op
    movzx ecx, byte [rax + DEF_length]
    lea ecx, [r12 + rcx - 1]
    call z8_mem_perms
    test eax, PERM_X
    jz .bad_pc
    lea rcx, [rbx + r12 + DATA]
    mov edx, r12d
    mov r8, r13
    call z8_decode
    mov ecx, FAULT_OPERAND
    cmp eax, DEC_OK
    mov eax, FAULT_NONE
    cmovne eax, ecx
    jmp .out
.bad_pc:
    mov eax, FAULT_PC
    jmp .out
.bad_op:
    mov eax, FAULT_OPCODE
.out:
    LEAVE 0

; ---------------------------------------------------------------- faults

; format(rcx dst, edx cap, r8 fmt, r9 args[]): a minimal snprintf for fault
; messages. Supports %s, %d, %u and %0<n>X; each argument is one qword.
format:
    push rbx
    push rsi
    push rdi
    push rbp
    sub rsp, 24
    lea rbx, [rcx + rdx - 1]        ; last usable position holds the terminator
    mov rdi, rcx
    mov rsi, r8
    mov rbp, r9
.next:
    mov al, [rsi]
    test al, al
    jz .end
    inc rsi
    cmp al, '%'
    je .spec
    call .put
    jmp .next
.spec:
    xor r8d, r8d                    ; minimum width
.width:
    movzx eax, byte [rsi]
    inc rsi
    lea ecx, [rax - '0']
    cmp ecx, 9
    ja .conv
    imul r8d, r8d, 10
    add r8d, ecx
    jmp .width
.conv:
    mov r9, [rbp]
    add rbp, 8
    cmp al, 's'
    je .string
    mov r10d, 10
    cmp al, 'X'
    jne .num
    mov r10d, 16
.num:
    mov eax, r9d
    lea r11, [rsp + 16]             ; digits are produced backwards
.digit:
    xor edx, edx
    div r10d
    lea rcx, [hexdigits]
    mov dl, [rcx + rdx]
    dec r11
    mov [r11], dl
    test eax, eax
    jnz .digit
    lea rcx, [rsp + 16]
    sub rcx, r11
.pad:
    cmp r8d, ecx
    jle .emit
    mov al, '0'
    call .put
    dec r8d
    jmp .pad
.emit:
    mov al, [r11]
    call .put
    inc r11
    dec ecx
    jnz .emit
    jmp .next
.string:
    mov al, [r9]
    test al, al
    jz .next
    inc r9
    call .put
    jmp .string
.end:
    mov byte [rdi], 0
    add rsp, 24
    pop rbp
    pop rdi
    pop rsi
    pop rbx
    ret
.put:
    cmp rdi, rbx
    jae .full
    mov [rdi], al
    inc rdi
.full:
    ret

; ---------------------------------------------------------------- z8_step
; Register plan for z8_step and its private helpers:
;   rbx machine   rsi activity   rdi definition
;   r12 r         r13 s          r14 imm        r15 next
;   ebp scratch that survives calls

%define L_ACT LOCALS
%define L_ARGS (L_ACT + ((ACT_SIZE + 7) & ~7))
%define L_CYC (L_ARGS + 24)
%define L_RES (L_CYC + 4)
%define L_X (L_CYC + 8)
%define L_Y (L_CYC + 12)
%define L_TMP (L_CYC + 16)
%define FRAME (L_CYC + 24 - LOCALS)

%define ACT(f) rsi + ACT_ %+ f
%define MACH(f) rbx + f

%macro USE 1
    or dword [ACT(uses)], %1
%endmacro

; Record a register read and load it into a 32-bit register.
%macro RD 2
    USE USE_REG_READ
    mov eax, 1
    mov ecx, %{2}d
    shl eax, cl
    or [ACT(regs_read)], al
    movzx %1, byte [rbx + %2 + M_regs + REGS_r]
%endmacro

; Write an 8-bit register value into ZERO-8 register %1.
%macro WR 2
    USE USE_REG_WRITE
    mov eax, 1
    mov ecx, %{1}d
    shl eax, cl
    or [ACT(regs_written)], al
    mov [rbx + %1 + M_regs + REGS_r], %2
%endmacro

; Merge the flags in r8d through mask %1.
%macro SETF 1
    USE USE_FLAGS
    movzx ecx, byte [MACH(R_FL)]
    mov edx, %1
    call z8_flags_merge
    mov [MACH(R_FL)], al
%endmacro

%macro SETF_ZN 1
    mov ecx, %1
    call z8_flags_zn
    mov r8d, eax
    SETF Z8_FLAGS_ARITH
%endmacro

; Record the ALU activity for L_X, L_Y and result %1 (8-bit register).
%macro ALU 1
    mov [ACT(alu_out)], %1
    call alu_record
%endmacro

%macro MEMREC 2
    mov [ACT(mem_addr)], %1
    mov [ACT(mem_val)], %2
    mov [ACT(mem_old)], %2
%endmacro

%macro IOREC 3
    USE %1
    mov byte [ACT(port)], %2
    mov byte [ACT(io_val)], %3
%endmacro

%macro TAKE 1
    mov r15d, %1
    mov dword [ACT(taken)], 1
    USE USE_BRANCH
%endmacro

%macro LOAD_XY 0
    RD edx, r12
    mov [rsp + L_X], edx
    cmp dword [rdi + DEF_form], F_RI
    mov edx, r14d
    je %%have
    RD edx, r13
%%have:
    mov [rsp + L_Y], edx
%endmacro

; Fault with up to three arguments already stored at L_ARGS.
%macro FAULT 2
    mov edx, %1
    lea r8, [%2]
    jmp fault
%endmacro
%macro ARG 2
    mov qword [rsp + L_ARGS + %1*8], %2
%endmacro

%macro NEED_X 2
    mov ecx, %1
    call z8_mem_perms
    test eax, PERM_X
    jz %2
%endmacro

%macro NEED_ROOM 2
    movzx ecx, word [MACH(R_SP)]
    ARG 0, rcx
    cmp ecx, Z8_STACK_BASE + %1
    jb %2
    cmp ecx, Z8_STACK_TOP
    ja %2
%endmacro
%macro NEED_STACK 2
    movzx ecx, word [MACH(R_SP)]
    ARG 0, rcx
    cmp ecx, Z8_STACK_TOP - %1
    ja %2
    cmp ecx, Z8_STACK_BASE
    jb %2
%endmacro

; push(dl v)
push8:
    dec word [MACH(R_SP)]
    movzx edx, dl
    mov r8d, edx
    movzx edx, word [MACH(R_SP)]
    mov al, [rbx + rdx + DATA]
    mov [ACT(mem_old)], al
    mov [ACT(mem_addr)], dx
    mov [ACT(mem_val)], r8b
    USE USE_STACK | USE_MEM_WRITE
    lea rcx, [rbx + M_mem]
    jmp z8_mem_poke

; eax = pop8()
pop8:
    movzx ecx, word [MACH(R_SP)]
    movzx eax, byte [rbx + rcx + DATA]
    MEMREC cx, al
    USE USE_STACK | USE_MEM_READ
    inc word [MACH(R_SP)]
    ret

; Called only from z8_step's frame: 8 bytes of return address shift the locals.
alu_record:
    USE USE_ALU
    mov al, [rsp + 8 + L_X]
    mov [ACT(alu_a)], al
    mov al, [rsp + 8 + L_Y]
    mov [ACT(alu_b)], al
    mov rdx, [rdi + DEF_mnemonic]
    xor ecx, ecx
.copy:
    mov al, [rdx + rcx]
    mov [ACT(alu_op) + rcx], al
    test al, al
    jz .out
    inc ecx
    cmp ecx, 7
    jb .copy
.out:
    ret

%macro COPYREGS 2
    mov rax, [%2]
    mov [%1], rax
    mov ax, [%2 + 8]
    mov [%1 + 8], ax
%endmacro
%if REGS_SIZE != 10 || (ACT_SIZE % 8) || ACT_insn != 0
%error "cpu.asm: unsupported Z8Regs or Z8Activity layout"
%endif

; Z8StepResult z8_step(rcx m)
EXPORT z8_step
    mov eax, STEP_FAULT
    cmp dword [rcx + M_fault], 0
    jne .early
    mov eax, STEP_HALT
    cmp dword [rcx + M_halted], 0
    jne .early
    jmp .run
.early:
    ret
.run:
    ENTER FRAME
    mov rbx, rcx
    lea rsi, [rsp + L_ACT]
    mov dword [MACH(M_waiting_input)], 0
    mov dword [MACH(M_frame_wait)], 0
    mov dword [rsp + L_RES], STEP_OK
    mov rdi, rsi
    mov ecx, ACT_SIZE
    xor eax, eax
    rep stosb
    movzx ebp, word [MACH(R_PC)]

    cmp dword [IOF(irq_pending)], 0
    je .fetch
    test byte [MACH(R_FL)], Z8_FLAG_I
    jnz take_irq

    ; FETCH + DECODE
.fetch:
    mov rcx, rbx
    mov edx, ebp
    mov r8, rsi
    call z8_fetch
    cmp eax, FAULT_NONE
    jne .fetch_fault
    mov rdi, [rsi + INSN_def]
    movzx r12d, byte [rsi + INSN_reg]
    movzx r13d, byte [rsi + INSN_reg2]
    movzx r14d, word [rsi + INSN_imm]
    movzx r15d, byte [rdi + DEF_length]
    add r15d, ebp
    movzx eax, byte [rdi + DEF_cycles]
    mov [rsp + L_CYC], eax
    COPYREGS {ACT(before)}, {rbx + M_regs}
    mov dword [ACT(uses)], USE_FETCH | USE_DECODE
    ; EXECUTE. Every validation happens before any state is modified.
    mov eax, [rdi + DEF_op]
    DISPATCH op_tab, rax

.fetch_fault:
    cmp eax, FAULT_PC
    je .f_pc
    cmp eax, FAULT_OPCODE
    je .f_op
    mov rax, [rsi + INSN_def]
    mov rax, [rax + DEF_mnemonic]
    ARG 0, rax
    ARG 1, rbp
    FAULT FAULT_OPERAND, msg_operand
.f_op:
    movzx eax, byte [rsi + INSN_bytes]
    ARG 0, rax
    ARG 1, rbp
    FAULT FAULT_OPCODE, msg_opcode
.f_pc:
    ARG 0, rbp
    mov ecx, ebp
    call z8_region_at
    mov rcx, [rax + REGION_name]
    call z8_tr
    ARG 1, rax
    FAULT FAULT_PC, msg_exec

take_irq:
    NEED_ROOM 3, .no_room
    movzx r14d, word [IOF(vector)]
    ARG 0, r14
    NEED_X r14d, .bad_vec
    COPYREGS {ACT(before)}, {rbx + M_regs}
    mov [rsi + INSN_addr], bp
    mov [rsi + INSN_imm], r14w
    mov dword [ACT(uses)], USE_IRQ | USE_BRANCH | USE_CONTROL
    mov dword [ACT(taken)], 1
    mov edx, ebp
    shr edx, 8
    call push8
    mov edx, ebp
    call push8
    movzx edx, byte [MACH(R_FL)]
    call push8
    xor r8d, r8d
    SETF Z8_FLAG_I
    mov [MACH(R_PC)], r14w
    mov dword [IOF(irq_pending)], 0
    inc qword [MACH(M_irqs)]
    inc dword [MACH(M_call_depth)]
    mov dword [rsp + L_CYC], IRQ_CYCLES
    jmp finish
.no_room:
    FAULT FAULT_STACK_OVER, msg_irq_room
.bad_vec:
    FAULT FAULT_PC, msg_irq_vec

; fault(edx kind, r8 fmt)
fault:
    mov [MACH(M_fault)], edx
    mov ax, [MACH(R_PC)]
    mov [MACH(M_fault_addr)], ax
    mov rcx, r8
    call z8_tr
    lea rcx, [MACH(M_fault_msg)]
    mov edx, M_fault_msg_SIZE
    mov r8, rax
    lea r9, [rsp + L_ARGS]
    call format
    mov eax, STEP_FAULT
    jmp step_out

commit:
    mov al, [rdi + DEF_opcode]
    mov [MACH(R_IR)], al
    mov [MACH(R_PC)], r15w
    inc qword [MACH(M_instructions)]
finish:
    mov edx, [rsp + L_CYC]
    mov [ACT(cycles)], dx
    add [MACH(M_cycles)], rdx
    COPYREGS {ACT(after)}, {rbx + M_regs}
    lea rcx, [rbx + M_io]
    call z8_io_tick
    lea rcx, [rbx + M_last]
    xor eax, eax
.copy:
    mov rdx, [rsi + rax]
    mov [rcx + rax], rdx
    add eax, 8
    cmp eax, ACT_SIZE
    jb .copy
    mov dword [MACH(M_has_last)], 1
    mov eax, [rsp + L_RES]
step_out:
    LEAVE FRAME

; ---------------------------------------------------------------- data movement

op_NOP:
    USE USE_CONTROL
    jmp commit

op_MOV:
    RD edx, r13
store_r:                            ; r = dl
    WR r12, dl
    jmp commit

op_LDI:
    mov edx, r14d
    jmp store_r

op_LDMX:
    RD eax, r13
    add r14d, eax
op_LDM:
    mov rcx, rbx
    mov edx, r14d
    lea r8, [rsp + L_TMP]
    call z8_bus_read
    test eax, eax
    jz .bad
    USE USE_MEM_READ
    movzx edx, byte [rsp + L_TMP]
    MEMREC r14w, dl
    jmp store_r
.bad:
    ARG 0, r14
    FAULT FAULT_MEMORY, msg_read

op_STMX:
    RD eax, r13
    add r14d, eax
op_STM:
    RD ebp, r12
    mov ecx, r14d
    mov edx, ebp
    call can_write
    test eax, eax
    jz .bad
    mov rcx, rbx
    mov edx, r14d
    call z8_peek
    mov [ACT(mem_old)], al
    mov rcx, rbx
    mov edx, r14d
    mov r8d, ebp
    call z8_bus_write
    USE USE_MEM_WRITE
    mov [ACT(mem_addr)], r14w
    mov [ACT(mem_val)], bpl
    jmp commit
.bad:
    ARG 0, r14
    lea eax, [r14 - Z8_MMIO_BASE]
    cmp eax, PORT_COUNT
    jb bad_port_value
    lea rcx, [msg_beyond]
    cmp r14d, 0xFFFF
    ja .tr
    mov ecx, r14d
    call z8_region_at
    mov rcx, [rax + REGION_name]
.tr:
    call z8_tr
    ARG 1, rax
    FAULT FAULT_MEMORY, msg_write

; eax = port, ebp = value
bad_port_value:
    ARG 0, rbp
    imul eax, eax, PORTINFO_SIZE
    lea rcx, [z8_ports]
    mov rax, [rcx + rax]
    ARG 1, rax
    FAULT FAULT_OPERAND, msg_port_value

op_PUSH:
    NEED_ROOM 1, .full
    RD edx, r12
    call push8
    jmp commit
.full:
    FAULT FAULT_STACK_OVER, msg_push

op_POP:
    NEED_STACK 1, .empty
    call pop8
    mov edx, eax
    jmp store_r
.empty:
    FAULT FAULT_STACK_UNDER, msg_pop

op_XCHG:
    RD edx, r12
    RD r8d, r13
    WR r12, r8b
    WR r13, dl
    jmp commit

; ---------------------------------------------------------------- arithmetic

op_ADC:
    call carry_in
    jmp add_go
op_ADD:
op_ADDI:
    xor r8d, r8d
add_go:
    LOAD_XY
    mov ecx, [rsp + L_X]
    call z8_alu_add
    jmp arith_store

op_SBB:
    call carry_in
    jmp sub_go
op_SUB:
op_SUBI:
    xor r8d, r8d
sub_go:
    LOAD_XY
    mov ecx, [rsp + L_X]
    call z8_alu_sub
    jmp arith_store

op_CMP:
op_CMPI:
    LOAD_XY
    mov ecx, [rsp + L_X]
    xor r8d, r8d
    call z8_alu_sub
    mov ebp, eax
    ALU bpl
    jmp packed_flags

carry_in:
    movzx r8d, byte [MACH(R_FL)]
    and r8d, Z8_FLAG_C
    setnz r8b
    movzx r8d, r8b
    ret

; eax = packed ALU result
arith_store:
    mov ebp, eax
    ALU bpl
    WR r12, bpl
packed_flags:
    mov r8d, ebp
    shr r8d, 8
    SETF Z8_FLAGS_ARITH
    jmp commit

op_MUL:
    LOAD_XY
    mov ecx, [rsp + L_X]
    call z8_alu_mul
    mov ebp, eax
    ALU bpl
    call store_pair
    mov ecx, ebp
    call z8_flags_zn
    mov r8d, eax
    cmp ebp, 255
    jbe .flags
    or r8d, Z8_FLAG_C | Z8_FLAG_V
.flags:
    SETF Z8_FLAGS_ARITH
    jmp commit

; Low byte of ebp to r, high byte to s unless they are the same register.
store_pair:
    cmp r12d, r13d
    je .low
    mov edx, ebp
    shr edx, 8
    WR r13, dl
.low:
    WR r12, bpl
    ret

op_DIV:
    LOAD_XY
    test edx, edx
    jz .zero
    mov eax, [rsp + L_X]
    div dl                          ; al = quotient, ah = remainder
    movzx ebp, ax
    ALU bpl
    call store_pair
    SETF_ZN ebp
    jmp commit
.zero:
    mov ecx, r12d
    call z8_reg_name
    ARG 0, rax
    mov ecx, r13d
    call z8_reg_name
    ARG 1, rax
    ARG 2, rax
    FAULT FAULT_DIVZERO, msg_div

%macro UNARY 0
    RD edx, r12
    mov [rsp + L_X], edx
    mov dword [rsp + L_Y], 1
    mov ecx, edx
    mov edx, 1
    xor r8d, r8d
%endmacro

op_INC:
    UNARY
    call z8_alu_add
    jmp incdec
op_DEC:
    UNARY
    call z8_alu_sub
incdec:
    mov ebp, eax
    ALU bpl
    WR r12, bpl
    mov r8d, ebp
    shr r8d, 8
    SETF FZN
    jmp commit

op_NEG:
    RD edx, r12
    mov dword [rsp + L_X], 0
    mov [rsp + L_Y], edx
    xor ecx, ecx
    xor r8d, r8d
    call z8_alu_sub
    jmp arith_store

; ---------------------------------------------------------------- logic and bits

op_AND:
op_ANDI:
    LOAD_XY
    mov ebp, [rsp + L_X]
    and ebp, edx
    jmp logic_store
op_OR:
op_ORI:
    LOAD_XY
    mov ebp, [rsp + L_X]
    or ebp, edx
    jmp logic_store
op_XOR:
op_XORI:
    LOAD_XY
    mov ebp, [rsp + L_X]
    xor ebp, edx
logic_store:
    ALU bpl
    WR r12, bpl
logic_flags:
    SETF_ZN ebp
    jmp commit
op_TEST:
op_TESTI:
    LOAD_XY
    mov ebp, [rsp + L_X]
    and ebp, edx
    ALU bpl
    jmp logic_flags
op_NOT:
    RD ebp, r12
    mov [rsp + L_X], ebp
    mov dword [rsp + L_Y], 0xFF
    xor ebp, 0xFF
    jmp logic_store

%macro SHIFT 2
op_%1:
    UNARY
    call %2
    jmp arith_store
%endmacro
SHIFT SHL, z8_bit_shl
SHIFT SHR, z8_bit_shr
SHIFT ROL, z8_bit_rol
SHIFT ROR, z8_bit_ror

%macro BITOP 0
    RD ebp, r12
    mov [rsp + L_X], ebp
    mov ecx, r14d
    mov edx, 1
    shl edx, cl
    mov [rsp + L_Y], edx
%endmacro
op_SETBIT:
    BITOP
    or ebp, edx
    jmp bit_store
op_CLRBIT:
    BITOP
    not edx
    and ebp, edx
bit_store:
    ALU bpl
    mov edx, ebp
    jmp store_r

; ---------------------------------------------------------------- control flow

%macro JCC 3
op_%1:
    test byte [MACH(R_FL)], %2
    %3 op_JMP
    jmp op_NOP
%endmacro
JCC JZ, Z8_FLAG_Z, jnz
JCC JNZ, Z8_FLAG_Z, jz
JCC JC, Z8_FLAG_C, jnz
JCC JNC, Z8_FLAG_C, jz
JCC JN, Z8_FLAG_N, jnz
JCC JP, Z8_FLAG_N, jz

op_JMP:
    NEED_X r14d, .bad
    USE USE_CONTROL
    TAKE r14d
    jmp commit
.bad:
    mov rax, [rdi + DEF_mnemonic]
    ARG 0, rax
    ARG 1, r14
    FAULT FAULT_PC, msg_jump

op_CALL:
    ARG 0, r14
    NEED_X r14d, .bad
    NEED_ROOM 2, .full
    mov edx, r15d
    shr edx, 8
    call push8
    mov edx, r15d
    call push8
    USE USE_CONTROL
    TAKE r14d
    inc dword [MACH(M_call_depth)]
    jmp commit
.bad:
    FAULT FAULT_PC, msg_call
.full:
    FAULT FAULT_STACK_OVER, msg_call_full

op_RET:
    NEED_STACK 2, ret_empty
    xor ebp, ebp
    jmp do_ret
op_RETI:
    NEED_STACK 3, ret_empty
    mov ebp, 1
do_ret:
    lea eax, [rcx + rbp]
    movzx r14d, word [rbx + rax + DATA]
    ARG 0, r14
    NEED_X r14d, .bad
    test ebp, ebp
    jz .addr
    call pop8
    mov r8d, eax
    SETF Z8_FLAGS_ALL
.addr:
    call pop8
    call pop8
    dec word [ACT(mem_addr)]
    mov [ACT(mem_val)], r14b
    mov [ACT(mem_old)], r14b
    USE USE_CONTROL
    TAKE r14d
    cmp dword [MACH(M_call_depth)], 0
    jle commit
    dec dword [MACH(M_call_depth)]
    jmp commit
.bad:
    FAULT FAULT_PC, msg_ret
ret_empty:
    mov rax, [rdi + DEF_mnemonic]
    ARG 0, rax
    FAULT FAULT_STACK_UNDER, msg_ret_empty

op_LOOP:
    mov r12d, 2                     ; LOOP counts in C
    UNARY
    lea ebp, [rcx - 1]
    movzx ebp, bpl
    test ebp, ebp
    jz .store
    ARG 0, r14
    NEED_X r14d, .bad
.store:
    ALU bpl
    WR r12, bpl
    USE USE_CONTROL
    test ebp, ebp
    jz commit
    TAKE r14d
    jmp commit
.bad:
    FAULT FAULT_PC, msg_loop

op_HLT:
    mov dword [MACH(M_halted)], 1
    mov dword [rsp + L_RES], STEP_HALT
    jmp op_NOP

; ---------------------------------------------------------------- I/O

bad_port:
    ARG 0, r14
    FAULT FAULT_OPERAND, msg_port

op_IN:
    mov ecx, r14d
    call z8_io_valid
    test eax, eax
    jz bad_port
    lea rcx, [rbx + M_io]
    mov edx, r14d
    call z8_io_read
    movzx edx, al
    IOREC USE_IO_IN, r14b, dl
    jmp store_r

op_OUT:
    RD ebp, r12
    mov ecx, r14d
    call z8_io_valid
    test eax, eax
    jz bad_port
    mov ecx, r14d
    mov edx, ebp
    call z8_io_can_write
    test eax, eax
    mov eax, r14d
    jz bad_port_value
    mov rcx, rbx
    mov edx, r14d
    mov r8d, ebp
    call port_write
    IOREC USE_IO_OUT, r14b, bpl
    jmp commit

op_PRINT:
    xor ebp, ebp
.scan:
    lea r12d, [r14 + rbp]
    ARG 0, r12
    mov ecx, r12d
    call z8_mem_perms
    test eax, PERM_R
    jz .bad
    lea eax, [r12 - Z8_MMIO_BASE]
    cmp eax, PORT_COUNT
    jb .bad
    cmp byte [rbx + r12 + DATA], 0
    je .ok
    cmp ebp, PRINT_LIMIT
    je .long
    inc ebp
    jmp .scan
.ok:
    mov al, [rbx + r14 + DATA]
    USE USE_MEM_READ
    MEMREC r14w, al
    IOREC USE_IO_OUT, PORT_TEXT, al
    add [rsp + L_CYC], ebp
    xor r12d, r12d
.emit:
    cmp r12d, ebp
    jae commit
    lea eax, [r14 + r12]
    movzx r8d, byte [rbx + rax + DATA]
    lea rcx, [rbx + M_io]
    mov edx, PORT_TEXT
    call z8_io_write
    inc r12d
    jmp .emit
.bad:
    FAULT FAULT_MEMORY, msg_print
.long:
    ARG 0, r14
    ARG 1, PRINT_LIMIT
    FAULT FAULT_MEMORY, msg_print_long

%macro PUTC 0
    lea r8d, [rax + '0']
    lea rcx, [rbx + M_io]
    mov edx, PORT_TEXT
    call z8_io_write
%endmacro

op_PRINTR:
    RD ebp, r12
    IOREC USE_IO_OUT, PORT_TEXT, bpl
    mov eax, ebp
    xor edx, edx
    mov ecx, 10
    div ecx
    mov r13d, edx                   ; units
    xor edx, edx
    div ecx
    mov r12d, edx                   ; tens
    test eax, eax
    jz .no_hundreds
    PUTC
.no_hundreds:
    cmp ebp, 10
    jb .units
    mov eax, r12d
    PUTC
.units:
    mov eax, r13d
    PUTC
    jmp commit

op_INPUT:
    cmp dword [rbx + M_io + IO_kbd + KBD_count], 0
    je .wait
    lea rcx, [rbx + M_io]
    mov edx, PORT_KEY
    call z8_io_read
    movzx edx, al
    IOREC USE_IO_IN, PORT_KEY, dl
    jmp store_r
.wait:
    mov dword [MACH(M_waiting_input)], 1
    mov eax, STEP_WAIT_INPUT
    jmp step_out

; ---------------------------------------------------------------- system

op_BRK:
    mov dword [rsp + L_RES], STEP_BREAK
    jmp op_NOP

op_WAIT:
    add [rsp + L_CYC], r14d
    mov [MACH(M_frame_wait)], r14d
    mov dword [rsp + L_RES], STEP_FRAME
    jmp op_NOP

op_CLEAR:
    lea rcx, [rbx + M_io]
    call z8_term_clear
    IOREC USE_IO_OUT, PORT_TEXT, 0
    jmp commit

op_EI:
    mov r8d, Z8_FLAG_I
    SETF Z8_FLAG_I
    jmp op_NOP
op_DI:
    xor r8d, r8d
    SETF Z8_FLAG_I
    jmp op_NOP

; One handler per instruction; a missing op_<id> label fails the build.
%macro OP_ENTRY 9
    dd op_%1 - op_tab
%endmacro
align 4
op_tab:
ISA_ROWS OP_ENTRY

section .rdata
hexdigits: db "0123456789ABCDEF"
unknown: db "?", 0
STRTAB fault_names, "No fault", "Invalid opcode", "Invalid memory access", "Division by zero", \
    "Stack overflow", "Stack underflow", "Invalid program counter", "Invalid operand"

; Format strings are translation keys in src/i18n/es.c.
msg_irq_room: db "No stack space to service interrupt (SP=0x%04X)", 0
msg_irq_vec: db "Interrupt vector 0x%04X is not executable", 0
msg_exec: db "Cannot execute code at 0x%04X (%s region)", 0
msg_opcode: db "Opcode 0x%02X at 0x%04X is not a ZERO-8 instruction", 0
msg_operand: db "Malformed operand bytes for %s at 0x%04X", 0
msg_read: db "Cannot read from 0x%04X (unmapped)", 0
msg_port_value: db "Value %u is not valid for port %s", 0
msg_write: db "Cannot write to 0x%04X (%s)", 0
msg_beyond: db "beyond address space", 0
msg_push: db "Stack is full (SP=0x%04X)", 0
msg_pop: db "POP from an empty stack (SP=0x%04X)", 0
msg_div: db "DIV %s, %s: divisor register %s is zero", 0
msg_jump: db "%s target 0x%04X is not executable", 0
msg_call: db "CALL target 0x%04X is not executable", 0
msg_call_full: db "Stack overflow during CALL (SP=0x%04X)", 0
msg_ret_empty: db "%s with no return address on the stack", 0
msg_ret: db "Return address 0x%04X is not executable", 0
msg_loop: db "LOOP target 0x%04X is not executable", 0
msg_port: db "I/O port %u does not exist", 0
msg_print: db "PRINT string runs into invalid memory at 0x%04X", 0
msg_print_long: db "PRINT string at 0x%04X has no terminator within %d bytes", 0
