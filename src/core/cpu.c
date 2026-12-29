#include "cpu.h"
#include "i18n/i18n.h"
#include "lowlevel.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define PRINT_LIMIT 1024
#define IRQ_CYCLES 6

const char *z8_fault_name(Z8Fault f) {
    static const char *n[] = {"No fault", "Invalid opcode", "Invalid memory access", "Division by zero",
                              "Stack overflow", "Stack underflow", "Invalid program counter", "Invalid operand"};
    return f < FAULT_COUNT ? TR(n[f]) : "?";
}

void z8_machine_reset(Z8Machine *m) {
    memset(m, 0, sizeof *m);
    z8_regs_reset(&m->regs);
    z8_mem_reset(&m->mem);
    z8_io_reset(&m->io, m->mem.data + Z8_FB_BASE);
}

static void stamp_fb(Z8Machine *m, const uint8_t *old) {
    for (int i = 0; i < Z8_FB_BYTES; i++)
        if (old[i] != m->io.fb[i]) m->mem.stamp[Z8_FB_BASE + i] = ++m->mem.generation;
}

static void port_write(Z8Machine *m, int port, uint8_t v) {
    if (port == PORT_DISP || port == PORT_PLOT) {
        uint8_t old[Z8_FB_BYTES];
        memcpy(old, m->io.fb, sizeof old);
        z8_io_write(&m->io, port, v);
        stamp_fb(m, old);
    } else z8_io_write(&m->io, port, v);
}

uint8_t z8_peek(const Z8Machine *m, uint16_t a) {
    if (a >= Z8_MMIO_BASE && a < Z8_MMIO_BASE + PORT_COUNT) return z8_io_peek(&m->io, a - Z8_MMIO_BASE);
    return m->mem.data[a];
}

int z8_bus_read(Z8Machine *m, uint32_t a, uint8_t *out) {
    if (!(z8_mem_perms(a) & PERM_R)) return 0;
    if (a >= Z8_MMIO_BASE && a < Z8_MMIO_BASE + PORT_COUNT) *out = z8_io_read(&m->io, (int)(a - Z8_MMIO_BASE));
    else *out = m->mem.data[a];
    return 1;
}

static int can_write(uint32_t a, uint8_t v) {
    if (!(z8_mem_perms(a) & PERM_W)) return 0;
    if (a >= Z8_MMIO_BASE && a < Z8_MMIO_BASE + PORT_COUNT) return z8_io_can_write((int)(a - Z8_MMIO_BASE), v);
    return 1;
}

int z8_bus_write(Z8Machine *m, uint32_t a, uint8_t v) {
    if (!can_write(a, v)) return 0;
    if (a >= Z8_MMIO_BASE && a < Z8_MMIO_BASE + PORT_COUNT) {
        port_write(m, (int)(a - Z8_MMIO_BASE), v);
        m->mem.stamp[a] = ++m->mem.generation;
    } else {
        z8_mem_poke(&m->mem, (uint16_t)a, v);
        if (a >= Z8_FB_BASE && a < Z8_FB_BASE + Z8_FB_BYTES) m->io.fb_writes++;
    }
    return 1;
}

Z8Fault z8_fetch(const Z8Machine *m, uint16_t addr, Z8Insn *out) {
    memset(out, 0, sizeof *out);
    out->addr = addr;
    if (!(z8_mem_perms(addr) & PERM_X)) return FAULT_PC;
    out->bytes[0] = m->mem.data[addr];
    const Z8InsnDef *d = z8_isa_lookup(out->bytes[0]);
    if (!d) return FAULT_OPCODE;
    if (!(z8_mem_perms((uint32_t)addr + d->length - 1) & PERM_X)) return FAULT_PC;
    return z8_decode(m->mem.data + addr, addr, out) == DEC_OK ? FAULT_NONE : FAULT_OPERAND;
}

static Z8StepResult fault(Z8Machine *m, Z8Fault f, const char *fmt, ...) {
    m->fault = f;
    m->fault_addr = m->regs.pc;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m->fault_msg, sizeof m->fault_msg, TR(fmt), ap);
    va_end(ap);
    return STEP_FAULT;
}

static int stack_room(const Z8Machine *m, int n) { return m->regs.sp - n >= Z8_STACK_BASE && m->regs.sp <= Z8_STACK_TOP; }
static int stack_has(const Z8Machine *m, int n) { return m->regs.sp + n <= Z8_STACK_TOP && m->regs.sp >= Z8_STACK_BASE; }

static void push(Z8Machine *m, Z8Activity *a, uint8_t v) {
    m->regs.sp--;
    a->mem_old = m->mem.data[m->regs.sp];
    z8_mem_poke(&m->mem, m->regs.sp, v);
    a->mem_addr = m->regs.sp; a->mem_val = v;
    a->uses |= USE_STACK | USE_MEM_WRITE;
}

static uint8_t pop(Z8Machine *m, Z8Activity *a) {
    uint8_t v = m->mem.data[m->regs.sp];
    a->mem_addr = m->regs.sp; a->mem_val = v; a->mem_old = v;
    a->uses |= USE_STACK | USE_MEM_READ;
    m->regs.sp++;
    return v;
}

static uint8_t rd(Z8Machine *m, Z8Activity *a, int r) {
    a->uses |= USE_REG_READ; a->regs_read |= (uint8_t)(1 << r);
    return m->regs.r[r];
}
static void wr(Z8Machine *m, Z8Activity *a, int r, uint8_t v) {
    a->uses |= USE_REG_WRITE; a->regs_written |= (uint8_t)(1 << r);
    m->regs.r[r] = v;
}
static void setf(Z8Machine *m, Z8Activity *a, uint8_t mask, uint8_t v) {
    a->uses |= USE_FLAGS;
    m->regs.flags = z8_flags_merge(m->regs.flags, mask, v);
}
static uint8_t alu(Z8Activity *a, const char *op, uint8_t x, uint8_t y, uint8_t out) {
    a->uses |= USE_ALU; a->alu_a = x; a->alu_b = y; a->alu_out = out;
    snprintf(a->alu_op, sizeof a->alu_op, "%s", op);
    return out;
}

static Z8StepResult finish(Z8Machine *m, Z8Activity *a, int cycles, Z8StepResult res) {
    a->cycles = (uint16_t)cycles;
    a->after = m->regs;
    m->cycles += (uint64_t)cycles;
    z8_io_tick(&m->io, cycles);
    m->last = *a;
    m->has_last = 1;
    return res;
}

static Z8StepResult take_irq(Z8Machine *m) {
    uint16_t vec = m->io.vector;
    if (!stack_room(m, 3)) return fault(m, FAULT_STACK_OVER, "No stack space to service interrupt (SP=0x%04X)", m->regs.sp);
    if (!(z8_mem_perms(vec) & PERM_X)) return fault(m, FAULT_PC, "Interrupt vector 0x%04X is not executable", vec);
    Z8Activity a;
    memset(&a, 0, sizeof a);
    a.before = m->regs;
    a.insn.addr = m->regs.pc;
    a.insn.imm = vec;
    a.uses = USE_IRQ | USE_BRANCH | USE_CONTROL;
    a.taken = 1;
    uint16_t ret = m->regs.pc;
    push(m, &a, ret >> 8);
    push(m, &a, ret & 0xFF);
    push(m, &a, m->regs.flags);
    setf(m, &a, Z8_FLAG_I, 0);
    m->regs.pc = vec;
    m->io.irq_pending = 0;
    m->irqs++;
    m->call_depth++;
    return finish(m, &a, IRQ_CYCLES, STEP_OK);
}

Z8StepResult z8_step(Z8Machine *m) {
    if (m->fault) return STEP_FAULT;
    if (m->halted) return STEP_HALT;
    m->waiting_input = 0;
    m->frame_wait = 0;
    if (m->io.irq_pending && (m->regs.flags & Z8_FLAG_I)) return take_irq(m);

    Z8Activity act;
    Z8Activity *a = &act;
    memset(a, 0, sizeof act);
    uint16_t pc = m->regs.pc;

    /* FETCH + DECODE */
    Z8Fault f = z8_fetch(m, pc, &a->insn);
    if (f == FAULT_PC) return fault(m, f, "Cannot execute code at 0x%04X (%s region)", pc, TR(z8_region_at(pc)->name));
    if (f == FAULT_OPCODE) return fault(m, f, "Opcode 0x%02X at 0x%04X is not a ZERO-8 instruction", a->insn.bytes[0], pc);
    if (f == FAULT_OPERAND) return fault(m, f, "Malformed operand bytes for %s at 0x%04X", a->insn.def->mnemonic, pc);

    const Z8Insn *in = &a->insn;
    const Z8InsnDef *d = in->def;
    int r = in->reg, s = in->reg2;
    uint16_t imm = in->imm;
    uint16_t next = (uint16_t)(pc + d->length);
    int cycles = d->cycles;
    Z8StepResult res = STEP_OK;
    uint8_t x = 0, y = 0, v = 0;
    uint32_t p = 0, ea = 0;
    int cond = 0;
    a->before = m->regs;
    a->uses = USE_FETCH | USE_DECODE;

    /* EXECUTE. Every validation happens before any state is modified. */
    switch (d->op) {
    case OP_NOP: a->uses |= USE_CONTROL; break;
    case OP_MOV: wr(m, a, r, rd(m, a, s)); break;
    case OP_LDI: wr(m, a, r, (uint8_t)imm); break;
    case OP_LDM: case OP_LDMX:
        ea = imm;
        if (d->op == OP_LDMX) ea += rd(m, a, s);
        if (!z8_bus_read(m, ea, &v)) return fault(m, FAULT_MEMORY, "Cannot read from 0x%04X (unmapped)", (unsigned)ea);
        a->uses |= USE_MEM_READ; a->mem_addr = (uint16_t)ea; a->mem_val = a->mem_old = v;
        wr(m, a, r, v);
        break;
    case OP_STM: case OP_STMX:
        ea = imm;
        if (d->op == OP_STMX) ea += rd(m, a, s);
        v = rd(m, a, r);
        if (!can_write(ea, v)) {
            if (ea >= Z8_MMIO_BASE && ea < Z8_MMIO_BASE + PORT_COUNT)
                return fault(m, FAULT_OPERAND, "Value %u is not valid for port %s", v, z8_ports[ea - Z8_MMIO_BASE].name);
            return fault(m, FAULT_MEMORY, "Cannot write to 0x%04X (%s)", (unsigned)ea, ea > 0xFFFF ? TR("beyond address space") : TR(z8_region_at((uint16_t)ea)->name));
        }
        a->mem_old = z8_peek(m, (uint16_t)ea);
        z8_bus_write(m, ea, v);
        a->uses |= USE_MEM_WRITE; a->mem_addr = (uint16_t)ea; a->mem_val = v;
        break;
    case OP_PUSH:
        if (!stack_room(m, 1)) return fault(m, FAULT_STACK_OVER, "Stack is full (SP=0x%04X)", m->regs.sp);
        push(m, a, rd(m, a, r));
        break;
    case OP_POP:
        if (!stack_has(m, 1)) return fault(m, FAULT_STACK_UNDER, "POP from an empty stack (SP=0x%04X)", m->regs.sp);
        wr(m, a, r, pop(m, a));
        break;
    case OP_XCHG: x = rd(m, a, r); y = rd(m, a, s); wr(m, a, r, y); wr(m, a, s, x); break;

    case OP_ADD: case OP_ADDI: case OP_ADC: case OP_SUB: case OP_SUBI: case OP_SBB: case OP_CMP: case OP_CMPI: {
        int immf = d->form == F_RI;
        int sub = d->op >= OP_SUB;
        int carry = (d->op == OP_ADC || d->op == OP_SBB) && (m->regs.flags & Z8_FLAG_C);
        x = rd(m, a, r); y = immf ? (uint8_t)imm : rd(m, a, s);
        p = sub ? z8_alu_sub(x, y, carry) : z8_alu_add(x, y, carry);
        v = alu(a, d->mnemonic, x, y, Z8_ALU_VALUE(p));
        if (d->op != OP_CMP && d->op != OP_CMPI) wr(m, a, r, v);
        setf(m, a, FA, Z8_ALU_FLAGS(p));
        break;
    }
    case OP_MUL:
        x = rd(m, a, r); y = rd(m, a, s);
        p = z8_alu_mul(x, y);
        v = alu(a, "MUL", x, y, (uint8_t)p);
        if (r != s) wr(m, a, s, (uint8_t)(p >> 8));
        wr(m, a, r, v);
        setf(m, a, FA, (uint8_t)(z8_flags_zn(v) | (p > 255 ? Z8_FLAG_C | Z8_FLAG_V : 0)));
        break;
    case OP_DIV:
        x = rd(m, a, r); y = rd(m, a, s);
        if (!y) return fault(m, FAULT_DIVZERO, "DIV %s, %s: divisor register %s is zero", z8_reg_name(r), z8_reg_name(s), z8_reg_name(s));
        v = alu(a, "DIV", x, y, (uint8_t)(x / y));
        if (r != s) wr(m, a, s, (uint8_t)(x % y));
        wr(m, a, r, v);
        setf(m, a, FA, z8_flags_zn(v));
        break;
    case OP_INC: case OP_DEC:
        x = rd(m, a, r);
        p = d->op == OP_INC ? z8_alu_add(x, 1, 0) : z8_alu_sub(x, 1, 0);
        wr(m, a, r, alu(a, d->mnemonic, x, 1, Z8_ALU_VALUE(p)));
        setf(m, a, FZN, Z8_ALU_FLAGS(p));
        break;
    case OP_NEG:
        x = rd(m, a, r);
        p = z8_alu_sub(0, x, 0);
        wr(m, a, r, alu(a, "NEG", 0, x, Z8_ALU_VALUE(p)));
        setf(m, a, FA, Z8_ALU_FLAGS(p));
        break;

    case OP_AND: case OP_ANDI: case OP_OR: case OP_ORI: case OP_XOR: case OP_XORI: case OP_TEST: case OP_TESTI:
        x = rd(m, a, r); y = d->form == F_RI ? (uint8_t)imm : rd(m, a, s);
        if (d->op == OP_OR || d->op == OP_ORI) v = x | y;
        else if (d->op == OP_XOR || d->op == OP_XORI) v = x ^ y;
        else v = x & y;
        alu(a, d->mnemonic, x, y, v);
        if (d->op != OP_TEST && d->op != OP_TESTI) wr(m, a, r, v);
        setf(m, a, FA, z8_flags_zn(v));
        break;
    case OP_NOT:
        x = rd(m, a, r);
        v = alu(a, "NOT", x, 0xFF, (uint8_t)~x);
        wr(m, a, r, v); setf(m, a, FA, z8_flags_zn(v));
        break;
    case OP_SHL: case OP_SHR: case OP_ROL: case OP_ROR:
        x = rd(m, a, r);
        p = d->op == OP_SHL ? z8_bit_shl(x) : d->op == OP_SHR ? z8_bit_shr(x) : d->op == OP_ROL ? z8_bit_rol(x) : z8_bit_ror(x);
        wr(m, a, r, alu(a, d->mnemonic, x, 1, Z8_ALU_VALUE(p)));
        setf(m, a, FA, Z8_ALU_FLAGS(p));
        break;
    case OP_SETBIT: case OP_CLRBIT:
        x = rd(m, a, r); y = (uint8_t)(1 << imm);
        wr(m, a, r, alu(a, d->mnemonic, x, y, d->op == OP_SETBIT ? (uint8_t)(x | y) : (uint8_t)(x & ~y)));
        break;

    case OP_JMP: case OP_JZ: case OP_JNZ: case OP_JC: case OP_JNC: case OP_JN: case OP_JP: {
        uint8_t fl = m->regs.flags;
        switch (d->op) {
        case OP_JMP: cond = 1; break;
        case OP_JZ: cond = (fl & Z8_FLAG_Z) != 0; break;
        case OP_JNZ: cond = !(fl & Z8_FLAG_Z); break;
        case OP_JC: cond = (fl & Z8_FLAG_C) != 0; break;
        case OP_JNC: cond = !(fl & Z8_FLAG_C); break;
        case OP_JN: cond = (fl & Z8_FLAG_N) != 0; break;
        default: cond = !(fl & Z8_FLAG_N); break;
        }
        if (cond && !(z8_mem_perms(imm) & PERM_X)) return fault(m, FAULT_PC, "%s target 0x%04X is not executable", d->mnemonic, imm);
        a->uses |= USE_CONTROL;
        if (cond) { next = imm; a->taken = 1; a->uses |= USE_BRANCH; }
        break;
    }
    case OP_CALL:
        if (!(z8_mem_perms(imm) & PERM_X)) return fault(m, FAULT_PC, "CALL target 0x%04X is not executable", imm);
        if (!stack_room(m, 2)) return fault(m, FAULT_STACK_OVER, "Stack overflow during CALL (SP=0x%04X)", m->regs.sp);
        push(m, a, next >> 8); push(m, a, next & 0xFF);
        next = imm; a->taken = 1; a->uses |= USE_BRANCH | USE_CONTROL;
        m->call_depth++;
        break;
    case OP_RET: case OP_RETI: {
        int n = d->op == OP_RETI ? 3 : 2;
        if (!stack_has(m, n)) return fault(m, FAULT_STACK_UNDER, "%s with no return address on the stack", d->mnemonic);
        int base = m->regs.sp + (n - 2);
        uint16_t t = (uint16_t)(m->mem.data[base] | m->mem.data[base + 1] << 8);
        if (!(z8_mem_perms(t) & PERM_X)) return fault(m, FAULT_PC, "Return address 0x%04X is not executable", t);
        if (n == 3) setf(m, a, Z8_FLAGS_ALL, pop(m, a));
        uint8_t lo = pop(m, a); pop(m, a);
        a->mem_addr--; a->mem_val = a->mem_old = lo;
        next = t; a->taken = 1; a->uses |= USE_BRANCH | USE_CONTROL;
        if (m->call_depth > 0) m->call_depth--;
        break;
    }
    case OP_LOOP:
        x = rd(m, a, Z8_C);
        v = (uint8_t)(x - 1);
        if (v && !(z8_mem_perms(imm) & PERM_X)) return fault(m, FAULT_PC, "LOOP target 0x%04X is not executable", imm);
        wr(m, a, Z8_C, alu(a, "LOOP", x, 1, v));
        a->uses |= USE_CONTROL;
        if (v) { next = imm; a->taken = 1; a->uses |= USE_BRANCH; }
        break;
    case OP_HLT: m->halted = 1; res = STEP_HALT; a->uses |= USE_CONTROL; break;

    case OP_IN:
        if (!z8_io_valid(imm)) return fault(m, FAULT_OPERAND, "I/O port %u does not exist", imm);
        v = z8_io_read(&m->io, imm);
        a->uses |= USE_IO_IN; a->port = (uint8_t)imm; a->io_val = v;
        wr(m, a, r, v);
        break;
    case OP_OUT:
        v = rd(m, a, r);
        if (!z8_io_valid(imm)) return fault(m, FAULT_OPERAND, "I/O port %u does not exist", imm);
        if (!z8_io_can_write(imm, v)) return fault(m, FAULT_OPERAND, "Value %u is not valid for port %s", v, z8_ports[imm].name);
        port_write(m, imm, v);
        a->uses |= USE_IO_OUT; a->port = (uint8_t)imm; a->io_val = v;
        break;
    case OP_PRINT: {
        int n = 0;
        for (;; n++) {
            ea = (uint32_t)imm + n;
            if (!(z8_mem_perms(ea) & PERM_R) || (ea >= Z8_MMIO_BASE && ea < Z8_MMIO_BASE + PORT_COUNT))
                return fault(m, FAULT_MEMORY, "PRINT string runs into invalid memory at 0x%04X", (unsigned)ea);
            if (!m->mem.data[ea]) break;
            if (n == PRINT_LIMIT) return fault(m, FAULT_MEMORY, "PRINT string at 0x%04X has no terminator within %d bytes", imm, PRINT_LIMIT);
        }
        a->uses |= USE_MEM_READ | USE_IO_OUT;
        a->mem_addr = imm; a->mem_val = a->mem_old = m->mem.data[imm];
        a->port = PORT_TEXT; a->io_val = a->mem_val;
        for (int i = 0; i < n; i++) z8_io_write(&m->io, PORT_TEXT, m->mem.data[imm + i]);
        cycles += n;
        break;
    }
    case OP_PRINTR: {
        char buf[4];
        v = rd(m, a, r);
        snprintf(buf, sizeof buf, "%u", v);
        for (char *c = buf; *c; c++) z8_io_write(&m->io, PORT_TEXT, (uint8_t)*c);
        a->uses |= USE_IO_OUT; a->port = PORT_TEXT; a->io_val = v;
        break;
    }
    case OP_INPUT:
        if (!m->io.kbd.count) { m->waiting_input = 1; return STEP_WAIT_INPUT; }
        v = z8_io_read(&m->io, PORT_KEY);
        a->uses |= USE_IO_IN; a->port = PORT_KEY; a->io_val = v;
        wr(m, a, r, v);
        break;
    case OP_BRK: res = STEP_BREAK; a->uses |= USE_CONTROL; break;
    case OP_WAIT: cycles += imm; m->frame_wait = imm; res = STEP_FRAME; a->uses |= USE_CONTROL; break;
    case OP_CLEAR: z8_term_clear(&m->io); a->uses |= USE_IO_OUT; a->port = PORT_TEXT; break;
    case OP_EI: setf(m, a, Z8_FLAG_I, Z8_FLAG_I); a->uses |= USE_CONTROL; break;
    case OP_DI: setf(m, a, Z8_FLAG_I, 0); a->uses |= USE_CONTROL; break;
    default: return fault(m, FAULT_OPCODE, "Unhandled opcode");
    }

    m->regs.ir = d->opcode;
    m->regs.pc = next;
    m->instructions++;
    return finish(m, a, cycles, res);
}
