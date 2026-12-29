; Execution controller: run modes and stepping (src/core/execution.h).
bits 64
default rel
%include "core.inc"
extern z8_tr, z8_step, z8_fetch

%macro SETSTATE 3
    mov dword [%1 + EX_state], %2
    mov dword [%1 + EX_reason], %3
%endmacro

; Jump to %2 unless the controller at %1 can run (READY..INPUT). Clobbers eax.
%if EX_RUNNING != EX_READY + 1 || EX_PAUSED != EX_READY + 2 || EX_INPUT != EX_READY + 3
%error "execution.asm: runnable states must be consecutive"
%endif
%macro UNLESS_RUNNABLE 2
    mov eax, [%1 + EX_state]
    sub eax, EX_READY
    cmp eax, EX_INPUT - EX_READY
    ja %2
%endmacro

section .text

; const char *z8_exec_state_name(ecx s)
EXPORT z8_exec_state_name
    mov ecx, ecx
    lea rax, [state_names]
    mov rcx, [rax + rcx*8]
    jmp z8_tr

; const char *z8_stop_reason_name(ecx r)
EXPORT z8_stop_reason_name
    mov ecx, ecx
    lea rax, [reason_names]
    mov rcx, [rax + rcx*8]
    jmp z8_tr

; void z8_exec_init(rcx e, rdx m)
EXPORT z8_exec_init
    push rdi
    mov r8, rcx
    ZERO r8, EX_SIZE
    pop rdi
    mov [r8 + EX_m], rdx
    ret

; void z8_exec_ready(rcx e)
EXPORT z8_exec_ready
    SETSTATE rcx, EX_READY, STOP_NONE
    mov dword [rcx + EX_mode], RUN_FREE
    mov dword [rcx + EX_skip_break], 0
    ret

; int z8_exec_active(rcx e)
EXPORT z8_exec_active
    mov ecx, [rcx + EX_state]
    mov eax, 1
    cmp ecx, EX_RUNNING
    je .out
    cmp ecx, EX_INPUT
    sete al
.out:
    ret

; One step of controller rbx, notifying the observer. Returns the step result.
one:
    sub rsp, 40
    mov rcx, [rbx + EX_m]
    call z8_step
    cmp eax, STEP_FAULT
    je .fault
    cmp eax, STEP_WAIT_INPUT
    je .out
    mov r8, [rbx + EX_on_step]
    test r8, r8
    jz .check
    mov [rsp + 32], eax
    mov rcx, [rbx + EX_user]
    mov rdx, [rbx + EX_m]
    add rdx, M_last
    call r8
    mov eax, [rsp + 32]
.check:
    cmp eax, STEP_HALT
    jne .out
    SETSTATE rbx, EX_HALTED, STOP_HALT
.out:
    add rsp, 40
    ret
.fault:
    SETSTATE rbx, EX_FAULT, STOP_FAULT
    add rsp, 40
    ret

; Z8StepResult z8_exec_step(rcx e)
EXPORT z8_exec_step
    UNLESS_RUNNABLE rcx, .idle
    push rbx
    sub rsp, 32
    mov rbx, rcx
    mov dword [rbx + EX_mode], RUN_FREE
    call one
    cmp eax, STEP_FAULT
    je .out
    cmp eax, STEP_HALT
    je .out
    mov ecx, STOP_STEP
    mov edx, STOP_BRK
    cmp eax, STEP_BREAK
    cmove ecx, edx
    SETSTATE rbx, EX_PAUSED, ecx
.out:
    add rsp, 32
    pop rbx
    ret
.idle:
    mov eax, STEP_HALT
    mov edx, STEP_FAULT
    cmp dword [rcx + EX_state], EX_FAULT
    cmove eax, edx
    ret

; void z8_exec_run(rcx e)
EXPORT z8_exec_run
    UNLESS_RUNNABLE rcx, .out
    SETSTATE rcx, EX_RUNNING, STOP_NONE
    mov dword [rcx + EX_mode], RUN_FREE
    mov dword [rcx + EX_skip_break], 1
.out:
    ret

; void z8_exec_step_over(rcx e)
EXPORT z8_exec_step_over
    UNLESS_RUNNABLE rcx, .idle
    push rbx
    sub rsp, 32 + ((INSN_SIZE + 15) & ~15)
    mov rbx, rcx
    mov rcx, [rbx + EX_m]
    movzx edx, word [rcx + M_regs + REGS_pc]
    lea r8, [rsp + 32]
    call z8_fetch
    mov rcx, rbx
    cmp eax, FAULT_NONE
    jne .single
    mov rdx, [rsp + 32 + INSN_def]
    cmp dword [rdx + DEF_op], OP_CALL
    jne .single
    call z8_exec_run
    mov dword [rbx + EX_mode], RUN_OVER
    movzx eax, byte [rdx + DEF_length]
    add ax, [rsp + 32 + INSN_addr]
    mov [rbx + EX_over_addr], ax
    mov rcx, [rbx + EX_m]
    mov ax, [rcx + M_regs + REGS_sp]
    mov [rbx + EX_over_sp], ax
    jmp .out
.single:
    call z8_exec_step
.out:
    add rsp, 32 + ((INSN_SIZE + 15) & ~15)
    pop rbx
.idle:
    ret

; void z8_exec_step_out(rcx e)
EXPORT z8_exec_step_out
    UNLESS_RUNNABLE rcx, .out
    mov rdx, [rcx + EX_m]
    mov edx, [rdx + M_call_depth]
    dec edx
    jl z8_exec_step
    mov [rcx + EX_out_depth], edx
    call z8_exec_run
    mov dword [rcx + EX_mode], RUN_OUT
.out:
    ret

; void z8_exec_pause(rcx e)
EXPORT z8_exec_pause
    mov eax, [rcx + EX_state]
    cmp eax, EX_RUNNING
    je .pause
    cmp eax, EX_INPUT
    jne .out
.pause:
    SETSTATE rcx, EX_PAUSED, STOP_USER
    mov dword [rcx + EX_mode], RUN_FREE
.out:
    ret

; void z8_exec_stop(rcx e)
EXPORT z8_exec_stop
    cmp dword [rcx + EX_state], EX_IDLE
    je .out
    SETSTATE rcx, EX_STOPPED, STOP_USER
    mov dword [rcx + EX_mode], RUN_FREE
.out:
    ret

; int z8_exec_slice(rcx e, edx budget, r8d yield_frames)
EXPORT z8_exec_slice
    ENTER 0
    mov rbx, rcx
    mov r12d, edx
    mov r13d, r8d
    xor esi, esi            ; instructions executed
.loop:
    cmp esi, r12d
    jge .done
    mov eax, [rbx + EX_state]
    cmp eax, EX_RUNNING
    je .active
    cmp eax, EX_INPUT
    jne .done
.active:
    mov rdi, [rbx + EX_m]
    ; An interrupt is serviced before the instruction at PC; check the breakpoint afterwards.
    xor r14d, r14d
    cmp dword [rdi + M_io + IO_irq_pending], 0
    je .noirq
    test byte [rdi + M_regs + REGS_flags], Z8_FLAG_I
    jz .noirq
    mov r14d, 1
    jmp .step
.noirq:
    cmp dword [rbx + EX_skip_break], 0
    jne .step
    mov rdx, [rbx + EX_breaks]
    test rdx, rdx
    jz .step
    movzx eax, word [rdi + M_regs + REGS_pc]
    bt [rdx], eax
    jnc .step
    mov ecx, STOP_BREAKPOINT
    jmp .pause
.step:
    call one
    cmp eax, STEP_WAIT_INPUT
    je .input
    test r14d, r14d
    jnz .keep
    mov dword [rbx + EX_skip_break], 0
.keep:
    cmp eax, STEP_FAULT
    je .done
    inc esi
    cmp eax, STEP_HALT
    je .done
    mov dword [rbx + EX_state], EX_RUNNING
    mov ecx, STOP_BRK
    cmp eax, STEP_BREAK
    je .pause
    mov rdi, [rbx + EX_m]
    mov edx, [rbx + EX_mode]
    mov ecx, STOP_STEP
    cmp edx, RUN_OVER
    je .over
    cmp edx, RUN_OUT
    jne .frame
    mov edx, [rdi + M_call_depth]
    cmp edx, [rbx + EX_out_depth]
    jle .pause
    jmp .frame
.over:
    mov dx, [rdi + M_regs + REGS_pc]
    cmp dx, [rbx + EX_over_addr]
    jne .frame
    mov dx, [rdi + M_regs + REGS_sp]
    cmp dx, [rbx + EX_over_sp]
    jae .pause
.frame:
    cmp eax, STEP_FRAME
    jne .loop
    test r13d, r13d
    jz .loop
    jmp .done
.input:
    mov dword [rbx + EX_state], EX_INPUT
    jmp .done
.pause:
    SETSTATE rbx, EX_PAUSED, ecx
    mov dword [rbx + EX_mode], RUN_FREE
.done:
    mov eax, esi
    LEAVE 0

section .rdata
STRTAB state_names, "IDLE", "READY", "RUNNING", "PAUSED", "AWAIT INPUT", "HALTED", "FAULT", "STOPPED"
STRTAB reason_names, "", "Paused by user", "Breakpoint hit", "BRK instruction", "Step complete", \
    "Program halted", "CPU fault", "Budget exhausted"
STRTAB z8_speed_names, "1/s", "2/s", "5/s", "20/s", "200/s", "5K/s", "MAX"
global z8_speed_names
global z8_speeds
z8_speeds: dd 1, 2, 5, 20, 200, 5000, 0
