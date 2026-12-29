#include "test.h"
#include "core/lowlevel.h"

static uint32_t ref(int a, int b, int c, int sub) {
    int r = sub ? a - b - c : a + b + c;
    uint8_t v = (uint8_t)r;
    int sr = sub ? (int8_t)a - (int8_t)b - c : (int8_t)a + (int8_t)b + c;
    int f = z8_flags_zn(v) | ((r < 0 || r > 255) ? Z8_FLAG_C : 0) | ((sr < -128 || sr > 127) ? Z8_FLAG_V : 0);
    return v | (uint32_t)f << 8;
}
static uint32_t pk(int v, int c) { return (uint8_t)v | (uint32_t)(z8_flags_zn((uint8_t)v) | (c ? Z8_FLAG_C : 0)) << 8; }

static void raw(const uint8_t *b, int n) {
    z8_dbg_load(T, NULL);
    z8_mem_load(&M->mem, 0x8000, b, n);
    z8_exec_ready(&T->ex);
}

static void expect_fault(Z8Fault f) {
    Z8Regs before = M->regs;
    EQ(z8_step(M), STEP_FAULT);
    EQ(M->fault, f);
    CHECK(!memcmp(&before, &M->regs, sizeof before));
    CHECK(M->fault_msg[0] != 0);
    EQ(z8_step(M), STEP_FAULT);
}

void test_cpu(void) {
    int bad = 0;
    for (int a = 0; a < 256; a++) {
        for (int b = 0; b < 256; b++) {
            for (int c = 0; c < 2; c++) {
                bad += z8_alu_add(a, b, c) != ref(a, b, c, 0);
                bad += z8_alu_sub(a, b, c) != ref(a, b, c, 1);
            }
            bad += z8_alu_mul(a, b) != (uint32_t)(a * b);
        }
        bad += z8_bit_shl(a) != pk(a << 1, a >> 7);
        bad += z8_bit_shr(a) != pk(a >> 1, a & 1);
        bad += z8_bit_rol(a) != pk(a << 1 | a >> 7, a >> 7);
        bad += z8_bit_ror(a) != pk(a >> 1 | a << 7, a & 1);
        int pc = 0; for (int i = 0; i < 8; i++) pc += a >> i & 1;
        bad += z8_bit_popcount(a) != (uint32_t)pc;
    }
    EQ(bad, 0);

    z8_machine_reset(M);
    EQ(M->regs.pc, 0x8000); EQ(M->regs.sp, 0x8000); EQ(FL, 0);
    char f[6]; z8_flags_format(Z8_FLAG_Z | Z8_FLAG_I, f); STREQ(f, "ZcnvI");
    EQ(z8_reg_parse("c"), 2); EQ(z8_reg_parse("E"), -1);

    /* decoder round trip for every instruction */
    for (int i = 0; i < OP_COUNT; i++) {
        const Z8InsnDef *d = &z8_isa[i];
        CHECK(z8_isa_lookup(d->opcode) == d);
        EQ(d->length, z8_form_length(d->form));
        uint8_t b[4]; Z8Insn in;
        z8_encode(d, 2, 3, 5, b);
        EQ(z8_decode(b, 0x8000, &in), DEC_OK);
        CHECK(in.def == d);
        if (d->form != F_NONE && d->form != F_I && d->form != F_A) EQ(in.reg, 2);
    }
    Z8Insn in; uint8_t x[] = {0xFF};
    EQ(z8_decode(x, 0, &in), DEC_BAD_OPCODE);

    raw((uint8_t[]){0xEE}, 1); expect_fault(FAULT_OPCODE);
    raw((uint8_t[]){0x02, 0x07, 0x01}, 3); expect_fault(FAULT_OPERAND);
    raw((uint8_t[]){0x01, 0x05}, 2); expect_fault(FAULT_OPERAND);
    raw((uint8_t[]){0x34, 0x00, 0x08}, 3); expect_fault(FAULT_OPERAND);
    raw((uint8_t[]){0x51, 0x00, 0x40}, 3); expect_fault(FAULT_OPERAND);
    raw((uint8_t[]){0x51, 0x00, 0x03}, 3); R(0) = 9; expect_fault(FAULT_OPERAND);
    raw((uint8_t[]){0x17, 0x01}, 2); R(0) = 5; expect_fault(FAULT_DIVZERO);
    raw((uint8_t[]){0x03, 0x00, 0x00, 0xD0}, 4); expect_fault(FAULT_MEMORY);
    raw((uint8_t[]){0x05, 0x00, 0x00, 0xFF}, 4); expect_fault(FAULT_MEMORY);
    raw((uint8_t[]){0x04, 0x01, 0xFF, 0xFF}, 4); R(1) = 1; expect_fault(FAULT_MEMORY);
    raw((uint8_t[]){0x08, 0x00}, 2); expect_fault(FAULT_STACK_UNDER);
    raw((uint8_t[]){0x48}, 1); expect_fault(FAULT_STACK_UNDER);
    raw((uint8_t[]){0x07, 0x00}, 2); M->regs.sp = Z8_STACK_BASE; expect_fault(FAULT_STACK_OVER);
    raw((uint8_t[]){0x40, 0x00, 0xE0}, 3); expect_fault(FAULT_PC);
    raw((uint8_t[]){0x00}, 1); M->regs.pc = 0xF000; expect_fault(FAULT_PC);
    raw((uint8_t[]){0x00}, 1); M->regs.pc = 0xCFFF; M->mem.data[0xCFFF] = 0x40; expect_fault(FAULT_PC);

    EQ(t_run("f: CALL f"), EX_FAULT); EQ(M->fault, FAULT_STACK_OVER);

    /* fault message formatting */
    raw((uint8_t[]){0xEE}, 1); expect_fault(FAULT_OPCODE);
    STREQ(M->fault_msg, "Opcode 0xEE at 0x8000 is not a ZERO-8 instruction");
    EQ(t_run("LDI B, 5\nDIV B, C"), EX_FAULT);
    STREQ(M->fault_msg, "DIV B, C: divisor register C is zero");
    EQ(t_run("LDI A, 200\nOUT A, DISP"), EX_FAULT);
    STREQ(M->fault_msg, "Value 200 is not valid for port DISP");
    raw((uint8_t[]){0x52, 0x00, 0x10}, 3); memset(M->mem.data + 0x1000, 'x', 1100); expect_fault(FAULT_MEMORY);
    STREQ(M->fault_msg, "PRINT string at 0x1000 has no terminator within 1024 bytes");

    /* decimal output of every width */
    EQ(t_run("PRINT A\nLDI A, 9\nPRINT A\nLDI A, 10\nPRINT A\nLDI A, 99\nPRINT A\nLDI A, 100\nPRINT A\nLDI A, 205\nPRINT A\nHLT"), EX_HALTED);
    STREQ(OUTS, "091099100205");

    /* counters and activity */
    t_load("LDI A, 3\nADD A, 4\nSTM [0x100], A\nHLT");
    t_steps(2);
    EQ(M->instructions, 2); EQ(M->cycles, 4); EQ(M->regs.ir, 0x11);
    CHECK(M->last.uses & USE_ALU); EQ(M->last.alu_out, 7); EQ(M->last.regs_written, 1);
    t_steps(1);
    CHECK(M->last.uses & USE_MEM_WRITE); EQ(M->last.mem_addr, 0x100);
}
