/* Audit coverage: an independent reference model for every encoding, boundary
 * cases, and regressions for defects found during the technical audit. */
#include "test.h"
#include "project/project.h"
#include "project/library.h"
#include <stdlib.h>

enum { Z = 1, C = 2, N = 4, V = 8, I = 16 };

static int zn(int v) { v &= 255; return (v == 0 ? Z : 0) | (v & 0x80 ? N : 0); }
static int sgn(int v) { return v > 127 ? v - 256 : v; }
static int addsub(int a, int b, int c, int sub, int *f) {
    int u = sub ? a - b - c : a + b + c, s = sub ? sgn(a) - sgn(b) - c : sgn(a) + sgn(b) + c;
    *f = zn(u) | (u < 0 || u > 255 ? C : 0) | (s < -128 || s > 127 ? V : 0);
    return u & 255;
}

static void fresh(void) {
    memset(&M->regs, 0, sizeof M->regs);
    M->regs.pc = 0x8000; M->regs.sp = 0x7F00;
    M->halted = 0; M->fault = FAULT_NONE; M->waiting_input = 0; M->call_depth = 0;
    M->cycles = M->instructions = 0;
    z8_io_reset(&M->io, M->mem.data + Z8_FB_BASE);
}
static void put(int op, int r, int r2, int imm) { z8_encode(&z8_isa[op], r, r2, (uint16_t)imm, M->mem.data + M->regs.pc); }

/* Execute one instruction and compare against the reference model. */
static int model_one(int op, int a, int b, int fl, int same) {
    const Z8InsnDef *d = &z8_isa[op];
    uint8_t *mem = M->mem.data;
    fresh();
    int r = 1, s = same ? 1 : 3, imm = b;
    if (same && (d->form == F_RR || d->form == F_RX || d->form == F_XR)) b = a;
    switch (d->form) {
    case F_RBIT: imm = b & 7; break;
    case F_RPORT: imm = PORT_LED; break;
    case F_RM: case F_MR: case F_RX: case F_XR: imm = 0x1000; break;
    case F_A: imm = op == OP_PRINT ? 0x2000 : 0x9000; break;
    default: break;
    }
    put(op, r, s, imm);
    uint8_t e[4] = {0x11, (uint8_t)a, (uint8_t)(b & 3), (uint8_t)b};
    if (op != OP_LOOP) e[2] = 0x22;
    memcpy(M->regs.r, e, 4);
    FL = (uint8_t)fl;
    mem[0x1000] = 0x5C; mem[0x1000 + b] = (uint8_t)(0xA0 ^ b);
    if (b == 0) mem[0x1000] = 0x5C;
    int ea = 0x1000 + ((op == OP_LDMX || op == OP_STMX) ? b : 0);
    int emem = mem[ea];
    memcpy(mem + 0x2000, "hey", 4);
    mem[0x7F00] = 0x34; mem[0x7F01] = 0x90; mem[0x7F02] = 0x91;
    if (op == OP_RETI) mem[0x7F00] = (uint8_t)(0xE0 | (a & 31));
    M->io.led = (uint8_t)b;
    z8_kbd_push(&M->io.kbd, (uint8_t)(b | 1));

    int pc = 0x8000 + d->length, sp = 0x7F00, f = fl, nf = 0, cyc = d->cycles, take = 0, res = STEP_OK;
    const char *out = ""; char num[8];
    int c = (fl & C) != 0;
    switch (op) {
    case OP_NOP: break;
    case OP_MOV: e[r] = (uint8_t)b; break;
    case OP_LDI: e[r] = (uint8_t)imm; break;
    case OP_LDM: case OP_LDMX: e[r] = (uint8_t)emem; break;
    case OP_STM: case OP_STMX: emem = a; break;
    case OP_PUSH: sp--; break;
    case OP_POP: e[r] = 0x34; sp++; break;
    case OP_XCHG: e[r] = (uint8_t)b; e[s] = (uint8_t)a; break;
    case OP_ADD: case OP_ADDI: e[r] = (uint8_t)addsub(a, b, 0, 0, &nf); f = (f & I) | nf; break;
    case OP_ADC: e[r] = (uint8_t)addsub(a, b, c, 0, &nf); f = (f & I) | nf; break;
    case OP_SUB: case OP_SUBI: e[r] = (uint8_t)addsub(a, b, 0, 1, &nf); f = (f & I) | nf; break;
    case OP_SBB: e[r] = (uint8_t)addsub(a, b, c, 1, &nf); f = (f & I) | nf; break;
    case OP_CMP: case OP_CMPI: addsub(a, b, 0, 1, &nf); f = (f & I) | nf; break;
    case OP_MUL: e[s] = (uint8_t)(a * b >> 8); e[r] = (uint8_t)(a * b); f = (f & I) | zn(a * b) | (a * b > 255 ? C | V : 0); break;
    case OP_DIV:
        if (!b) { res = STEP_FAULT; pc = 0x8000; cyc = 0; break; }
        e[s] = (uint8_t)(a % b); e[r] = (uint8_t)(a / b); f = (f & I) | zn(a / b); break;
    case OP_INC: e[r] = (uint8_t)addsub(a, 1, 0, 0, &nf); f = (f & (I | C)) | (nf & ~C); break;
    case OP_DEC: e[r] = (uint8_t)addsub(a, 1, 0, 1, &nf); f = (f & (I | C)) | (nf & ~C); break;
    case OP_NEG: e[r] = (uint8_t)addsub(0, a, 0, 1, &nf); f = (f & I) | nf; break;
    case OP_AND: case OP_ANDI: e[r] = (uint8_t)(a & b); f = (f & I) | zn(e[r]); break;
    case OP_OR: case OP_ORI: e[r] = (uint8_t)(a | b); f = (f & I) | zn(e[r]); break;
    case OP_XOR: case OP_XORI: e[r] = (uint8_t)(a ^ b); f = (f & I) | zn(e[r]); break;
    case OP_TEST: case OP_TESTI: f = (f & I) | zn(a & b); break;
    case OP_NOT: e[r] = (uint8_t)(a ^ 255); f = (f & I) | zn(e[r]); break;
    case OP_SHL: e[r] = (uint8_t)(a * 2); f = (f & I) | zn(e[r]) | (a >= 128 ? C : 0); break;
    case OP_SHR: e[r] = (uint8_t)(a / 2); f = (f & I) | zn(e[r]) | (a % 2 ? C : 0); break;
    case OP_ROL: e[r] = (uint8_t)(a * 2 + a / 128); f = (f & I) | zn(e[r]) | (a >= 128 ? C : 0); break;
    case OP_ROR: e[r] = (uint8_t)(a / 2 + a % 2 * 128); f = (f & I) | zn(e[r]) | (a % 2 ? C : 0); break;
    case OP_SETBIT: e[r] = (uint8_t)(a | 1 << imm); break;
    case OP_CLRBIT: e[r] = (uint8_t)(a & ~(1 << imm)); break;
    case OP_JMP: take = 1; break;
    case OP_JZ: take = !!(fl & Z); break;
    case OP_JNZ: take = !(fl & Z); break;
    case OP_JC: take = c; break;
    case OP_JNC: take = !c; break;
    case OP_JN: take = !!(fl & N); break;
    case OP_JP: take = !(fl & N); break;
    case OP_CALL: take = 1; sp -= 2; break;
    case OP_RET: pc = 0x9034; sp += 2; break;
    case OP_RETI: pc = 0x9190; sp += 3; f = a & 31; break;
    case OP_LOOP: e[2]--; take = e[2] != 0; break;
    case OP_HLT: res = STEP_HALT; break;
    case OP_IN: e[r] = (uint8_t)b; break;
    case OP_OUT: break;
    case OP_PRINT: out = "hey"; cyc += 3; break;
    case OP_PRINTR: snprintf(num, sizeof num, "%d", a); out = num; break;
    case OP_INPUT: e[r] = (uint8_t)(b | 1); break;
    case OP_BRK: res = STEP_BREAK; break;
    case OP_WAIT: res = STEP_FRAME; cyc += imm; break;
    case OP_CLEAR: break;
    case OP_EI: f |= I; break;
    case OP_DI: f &= ~I; break;
    default: return 1;
    }
    if (take) pc = imm;
    int got = z8_step(M);
    int bad = got != res || memcmp(e, M->regs.r, 4) || FL != f || M->regs.pc != pc || M->regs.sp != sp ||
              M->cycles != (uint64_t)cyc || mem[ea] != emem || strcmp(OUTS, out);
    bad |= ((fl ^ FL) & ~d->flags) != 0;
    if (op == OP_OUT) bad |= M->io.led != a;
    if (op == OP_PUSH) bad |= mem[sp] != a;
    if (op == OP_CALL) bad |= mem[sp] != 3 || mem[sp + 1] != 0x80;
    if (bad) printf("  model mismatch %s (0x%02X) a=%d b=%d f=%02X\n", d->mnemonic, d->opcode, a, b, fl);
    return bad;
}

static void model(void) {
    static const int vals[] = {0, 1, 2, 3, 0x0F, 0x10, 0x55, 0x7F, 0x80, 0x81, 0xAA, 0xFE, 0xFF};
    int nv = sizeof vals / sizeof *vals;
    EQ(OP_COUNT, 60);
    z8_machine_reset(M);
    for (int op = 0; op < OP_COUNT; op++) {
        int bad = 0;
        for (int i = 0; i < nv && !bad; i++)
            for (int j = 0; j < nv && !bad; j++)
                for (int k = 0; k < 4 && !bad; k++)
                    bad += model_one(op, vals[i], vals[j], (i * 7 + j * 3 + k * 11 + (k & 1) * 2) & 31, k == 3);
        EQ(bad, 0);
    }
    int bad = 0;
    for (int op = OP_JMP; op <= OP_JP; op++) for (int f = 0; f < 32; f++) bad += model_one(op, 0, 0, f, 0);
    for (int v = 1; v < 256; v += 7) for (int w = 0; w < 256; w += 5) bad += model_one(OP_DIV, w, v, 15, 0);
    EQ(bad, 0);
}

static void faults(int op, int imm, int want) {
    put(op, 0, 1, imm);
    Z8Regs before = M->regs;
    EQ(z8_step(M), STEP_FAULT); EQ(M->fault, want);
    CHECK(!memcmp(&before, &M->regs, sizeof before));
    M->fault = FAULT_NONE;
}

static void boundaries(void) {
    z8_machine_reset(M);
    uint8_t *mem = M->mem.data;
    /* every undefined opcode faults */
    int bad = 0, defined = 0;
    for (int o = 0; o < 256; o++) {
        if (z8_isa_lookup((uint8_t)o)) { defined++; continue; }
        fresh(); mem[0x8000] = (uint8_t)o;
        bad += z8_step(M) != STEP_FAULT || M->fault != FAULT_OPCODE;
    }
    EQ(bad, 0); EQ(defined, OP_COUNT);

    fresh(); M->regs.sp = 0x7C01; faults(OP_CALL, 0x9000, FAULT_STACK_OVER);
    M->regs.sp = 0x7C02; put(OP_CALL, 0, 0, 0x9000); EQ(z8_step(M), STEP_OK); EQ(M->regs.sp, 0x7C00);
    fresh(); faults(OP_CALL, 0xD000, FAULT_PC);
    fresh(); M->regs.sp = 0x7FFF; faults(OP_RET, 0, FAULT_STACK_UNDER);
    fresh(); M->regs.sp = 0x7FFE; faults(OP_RETI, 0, FAULT_STACK_UNDER);
    fresh(); mem[0x7F00] = 0; mem[0x7F01] = 0xE0; faults(OP_RET, 0, FAULT_PC);
    fresh(); FL = 0; put(OP_JZ, 0, 0, 0xE000); EQ(z8_step(M), STEP_OK); EQ(M->regs.pc, 0x8003);
    fresh(); R(2) = 2; faults(OP_LOOP, 0xE000, FAULT_PC);
    fresh(); R(2) = 0; put(OP_LOOP, 0, 0, 0x9000); EQ(z8_step(M), STEP_OK); EQ(R(2), 255); EQ(M->regs.pc, 0x9000);

    /* running off the end of executable memory */
    fresh(); M->regs.pc = 0xCFFF; put(OP_NOP, 0, 0, 0);
    EQ(z8_step(M), STEP_OK); EQ(M->regs.pc, 0xD000);
    EQ(z8_step(M), STEP_FAULT); EQ(M->fault, FAULT_PC);
    fresh(); M->regs.pc = 0xBFFF; put(OP_LDI, 0, 0, 9); EQ(z8_step(M), STEP_OK); EQ(R(0), 9);

    /* PRINT limits */
    fresh(); memset(mem + 0x100, 'x', 1025); faults(OP_PRINT, 0x100, FAULT_MEMORY); STREQ(OUTS, "");
    mem[0x100 + 1024] = 0; EQ(z8_step(M), STEP_OK); EQ(M->io.term_len, 1024);
    fresh(); faults(OP_PRINT, 0xF080, FAULT_MEMORY);
    fresh(); mem[0xCFFF] = 'x'; faults(OP_PRINT, 0xCFFF, FAULT_MEMORY);

    /* interrupts */
    fresh(); FL = I; M->io.irq_pending = 1; M->io.vector = 0xE000; faults(OP_NOP, 0, FAULT_PC);
    fresh(); FL = I; M->io.irq_pending = 1; M->regs.sp = 0x7C02; faults(OP_NOP, 0, FAULT_STACK_OVER);
    fresh(); FL = C; M->io.irq_pending = 1; put(OP_NOP, 0, 0, 0); EQ(z8_step(M), STEP_OK); EQ(M->irqs, 0);

    /* halted machines stay halted; execution limits */
    fresh(); put(OP_HLT, 0, 0, 0); EQ(z8_step(M), STEP_HALT); EQ(z8_step(M), STEP_HALT); EQ(M->instructions, 1);
    t_load("l: JMP l");
    EQ(z8_dbg_run_sync(T, 123), EX_PAUSED); EQ(T->ex.reason, STOP_BUDGET); EQ(M->instructions, 123);
    z8_exec_run(&T->ex); EQ(z8_exec_slice(&T->ex, 0, 0), 0);
}

static void regressions(void) {
    /* a breakpoint must fire once when an interrupt arrives just before it */
    t_load("NOP\nNOP\nHLT\n.org 0x9000\nRETI");
    z8_dbg_set_break(T, 0x8001, 1);
    FL = I; M->io.vector = 0x9000;
    z8_exec_run(&T->ex); z8_exec_slice(&T->ex, 1, 0);
    M->io.irq_pending = 1;
    z8_exec_slice(&T->ex, 10, 0);
    EQ(M->irqs, 1); EQ(T->ex.reason, STOP_BREAKPOINT); EQ(M->regs.pc, 0x8001);
    EQ(z8_dbg_run_sync(T, 10), EX_HALTED);

    /* memory search sees live I/O values */
    z8_dbg_load(T, NULL);
    z8_io_write(&M->io, PORT_LED, 0xD7);
    EQ(z8_dbg_search(T, 0, (const uint8_t *)"\xD7", 1), Z8_MMIO_BASE + PORT_LED);

    /* forward-referencing constants */
    Z8Program *p = z8_assemble("LDI A, K\nK = J + 1\n.equ J, end - start\nstart: NOP\nNOP\nend: HLT");
    EQ(p->errors, 0); EQ(p->image[0x8002], 3);
    z8_program_free(p);
    p = z8_assemble("K = J\nJ = K\nHLT"); CHECK(p->errors > 0); z8_program_free(p);
    p = z8_assemble("K = J\n.ds K\nJ = 2\nHLT"); CHECK(p->errors > 0); z8_program_free(p);
    p = z8_assemble(".org 0xCFFF\nNOP\nNOP\nNOP\nNOP"); EQ(p->errors, 1); z8_program_free(p);

    const char *invalid[] = {".db lo(65536*65536)", ".db lo(0xFFFFF<<16)", ".db 1_", ".db 0x_1", ".db 1__0",
                             ".db 0x", ".db 0b", ".db 12a", ".db 0xG1", "LDI A, -129", "JMP 0x10000", "OUT A, 12",
                             "MOV A, E", "LDM A, 5", "NOP A", "WAIT -1", "A: NOP"};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        p = z8_assemble(invalid[i]);
        if (!p->errors) printf("  accepted: %s\n", invalid[i]);
        CHECK(p->errors > 0);
        z8_program_free(p);
    }
    p = z8_assemble(".db 0b1010_0101, 0Xff, 1_0, $aB\nJMP $+3\nHLT");
    EQ(p->errors, 0);
    CHECK(!memcmp(p->image + 0x8000, (uint8_t[]){0xA5, 0xFF, 10, 0xAB, 0x40, 7, 0x80, 0x4A}, 8));
    z8_program_free(p);

    /* arbitrary binaries survive disassembly and reassembly */
    uint8_t bin[2048]; unsigned seed = 99;
    for (int i = 0; i < 2048; i++) { seed = seed * 1103515245u + 12345u; bin[i] = (uint8_t)(seed >> 16); }
    bin[0] = 0x51; bin[1] = 0; bin[2] = 0x99;
    for (int round = 0; round < 4; round++) {
        p = z8_program_from_binary(bin, sizeof bin, 0x8000, 0x8000);
        char *dis = z8_disasm_program(p);
        Z8Program *q = z8_assemble(dis);
        EQ(q->errors, 0); CHECK(!memcmp(q->image + 0x8000, bin, sizeof bin));
        free(dis); z8_program_free(p); z8_program_free(q);
        for (int i = 0; i < 2048; i++) { seed = seed * 1103515245u + 12345u; bin[i] = (uint8_t)((seed >> 16) & 0x73); }
    }

    /* files */
    const char *tmp = getenv("TEMP");
    char path[600], err[128]; Z8Project pr;
    snprintf(path, sizeof path, "%s\\fz_\xC3\xA9_audit.z8asm", tmp ? tmp : ".");
    CHECK(z8_write_file(path, "NOP\nHLT\n", 8));
    CHECK(z8_write_file(path, "HLT\n", 4));
    if (z8_project_load(path, &pr, err, sizeof err)) { STREQ(pr.source, "HLT\n"); z8_project_clear(&pr); } else CHECK(0);
    CHECK(z8_write_file(path, "NO\0P", 4));
    CHECK(!z8_project_load(path, &pr, err, sizeof err));
}

static void keys(const char *k) { for (; *k; k++) z8_kbd_push(&M->io.kbd, (uint8_t)*k); }

static void programs(void) {
    t_load(z8_library_find("calculator")->source);
    keys("300+1\r5\r1+2+3\r"); z8_dbg_run_sync(T, 100000);
    keys("2+256\r255+0\rq"); EQ(z8_dbg_run_sync(T, 100000), EX_HALTED);
    CHECK(strstr(OUTS, "300+1 = overflow") && strstr(OUTS, "2+256 = overflow"));
    CHECK(strstr(OUTS, "5 ? type") && strstr(OUTS, "1+2+ ? type") && strstr(OUTS, "255+0 = 255"));

    /* No built-in program overwrites its own instructions. */
    for (int i = 0; i < z8_library_count(); i++) {
        const Z8Example *e = z8_library_get(i);
        t_load(e->source);
        if (!strcmp(e->id, "calculator")) keys("1+2\rq");
        CHECK(z8_dbg_run_sync(T, 600000) != EX_FAULT);
        int hit = -1;
        for (int a = T->prog->low; a <= T->prog->high && hit < 0; a++)
            if ((T->prog->map[a] == MAP_CODE || T->prog->map[a] == MAP_CODE_START) && M->mem.stamp[a]) hit = a;
        if (hit >= 0) printf("  %s wrote to code at 0x%04X\n", e->id, hit);
        EQ(hit, -1);
    }
}

void test_audit(void) { model(); boundaries(); regressions(); programs(); }
