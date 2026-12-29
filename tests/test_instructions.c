#include "test.h"

static int covered[OP_COUNT];
static void run(const char *s) {
    EQ(t_run(s), EX_HALTED);
    for (int i = 0; i < OP_COUNT; i++) covered[i] += T->op_hist[i] != 0;
}
#define Z Z8_FLAG_Z
#define C Z8_FLAG_C
#define N Z8_FLAG_N
#define V Z8_FLAG_V

static void branch(const char *op, int flags, int expect) {
    char s[96];
    snprintf(s, sizeof s, "%s t\nLDI A, 1\nHLT\nt: LDI A, 2\nHLT", op);
    t_load(s); FL = (uint8_t)flags;
    z8_dbg_run_sync(T, 10);
    covered[T->trace.e[0].act.insn.def->op]++;
    EQ(R(0), expect ? 2 : 1);
}

void test_instructions(void) {
    run("NOP\nLDI A, 10\nMOV B, A\nLDI C, 3\nXCHG B, C\nHLT");
    EQ(R(0), 10); EQ(R(1), 3); EQ(R(2), 10);

    run("LDI A, 77\nSTM [0x200], A\nLDI B, 2\nSTM [0x200+B], B\nLDM C, [0x200]\nLDM D, [0x200+B]\nHLT");
    EQ(M->mem.data[0x200], 77); EQ(M->mem.data[0x202], 2); EQ(R(2), 77); EQ(R(3), 2);

    run("LDI A, 5\nPUSH A\nLDI A, 6\nPUSH A\nPOP B\nHLT");
    EQ(R(1), 6); EQ(M->regs.sp, 0x7FFF); EQ(M->mem.data[0x7FFF], 5);

    run("LDI A, 200\nLDI B, 100\nADD A, B\nHLT"); EQ(R(0), 44); EQ(FL, C);
    run("LDI A, 127\nADD A, 1\nHLT"); EQ(FL, N | V);
    run("LDI A, 255\nADD A, 1\nLDI B, 1\nLDI C, 2\nADC B, C\nHLT"); EQ(R(1), 4);
    run("LDI A, 3\nLDI B, 5\nSUB A, B\nLDI C, 10\nLDI D, 2\nSBB C, D\nHLT"); EQ(R(0), 254); EQ(R(2), 7);
    run("LDI A, 3\nSUB A, 3\nHLT"); EQ(FL, Z);
    run("LDI A, 20\nLDI B, 20\nMUL A, B\nHLT"); EQ(R(0), 400 & 255); EQ(R(1), 1); EQ(FL, C | V | N);
    run("LDI A, 47\nLDI B, 5\nDIV A, B\nHLT"); EQ(R(0), 9); EQ(R(1), 2);
    run("LDI A, 1\nSUB A, 2\nINC A\nHLT"); EQ(R(0), 0); EQ(FL, Z | C);
    run("LDI A, 0\nDEC A\nHLT"); EQ(R(0), 255); EQ(FL, N);
    run("LDI A, 1\nNEG A\nHLT"); EQ(R(0), 255); EQ(FL, N | C);
    run("LDI A, 4\nLDI B, 9\nCMP A, B\nHLT"); EQ(R(0), 4); CHECK(FL & C);
    run("LDI A, 4\nCMP A, 4\nHLT"); EQ(FL, Z);

    run("LDI A, 0xF0\nLDI B, 0x3C\nAND A, B\nHLT"); EQ(R(0), 0x30);
    run("LDI A, 0xF0\nAND A, 0x0F\nHLT"); EQ(FL, Z);
    run("LDI A, 0xF0\nLDI B, 0x0C\nOR A, B\nOR A, 1\nHLT"); EQ(R(0), 0xFD);
    run("LDI A, 0xFF\nLDI B, 0x0F\nXOR A, B\nXOR A, 0x80\nHLT"); EQ(R(0), 0x70);
    run("LDI A, 0x0F\nNOT A\nHLT"); EQ(R(0), 0xF0); EQ(FL, N);
    run("LDI A, 0x80\nTEST A, A\nHLT"); EQ(FL, N); EQ(R(0), 0x80);
    run("LDI A, 0x80\nTEST A, 1\nHLT"); EQ(FL, Z);

    run("LDI A, 0x81\nSHL A\nHLT"); EQ(R(0), 2); EQ(FL, C);
    run("LDI A, 0x81\nSHR A\nHLT"); EQ(R(0), 0x40); EQ(FL, C);
    run("LDI A, 0x81\nROL A\nHLT"); EQ(R(0), 3); EQ(FL, C);
    run("LDI A, 0x81\nROR A\nHLT"); EQ(R(0), 0xC0); EQ(FL, C | N);
    run("SETBIT A, 5\nSETBIT A, 1\nCLRBIT A, 5\nHLT"); EQ(R(0), 2);

    branch("JMP", 0, 1);
    branch("JZ", Z, 1); branch("JZ", 0, 0);
    branch("JNZ", 0, 1); branch("JNZ", Z, 0);
    branch("JC", C, 1); branch("JC", 0, 0);
    branch("JNC", 0, 1); branch("JNC", C, 0);
    branch("JN", N, 1); branch("JN", 0, 0);
    branch("JP", 0, 1); branch("JP", N, 0);

    run("CALL f\nHLT\nf: LDI A, 9\nRET");
    EQ(R(0), 9); EQ(M->regs.sp, 0x8000); EQ(M->mem.data[0x7FFF], 0x80); EQ(M->mem.data[0x7FFE], 3);
    run("LDI C, 5\nl: INC A\nLOOP l\nHLT"); EQ(R(0), 5); EQ(R(2), 0);

    run("LDI A, 'A'\nOUT A\nLDI B, 'k'\nOUT B, KEY\nIN C\nLDI D, 0xAA\nOUT D, LED\nIN A, LED\nHLT");
    STREQ(OUTS, "A"); EQ(R(2), 'k'); EQ(R(0), 0xAA); EQ(M->io.led, 0xAA);
    run("PRINT s\nLDI A, 205\nPRINT A\nHLT\ns: .asciz \"n=\""); STREQ(OUTS, "n=205");
    run("LDI A, 'z'\nOUT A, KEY\nINPUT B\nHLT"); EQ(R(1), 'z');
    t_load("INPUT A\nHLT");
    EQ(z8_dbg_run_sync(T, 10), EX_INPUT); EQ(M->regs.pc, 0x8000);
    z8_kbd_push(&M->io.kbd, 'y'); z8_exec_slice(&T->ex, 10, 0); EQ(R(0), 'y');

    t_load("BRK\nHLT");
    EQ(z8_dbg_run_sync(T, 10), EX_PAUSED); EQ(T->ex.reason, STOP_BRK); covered[OP_BRK]++;
    run("WAIT 10\nHLT"); EQ(M->cycles, 13);
    run("LDI A, 'x'\nOUT A\nCLEAR\nHLT"); STREQ(OUTS, "");

    /* timer interrupt */
    run("LDI A, lo(isr)\nOUT A, VECL\nLDI A, hi(isr)\nOUT A, VECH\nLDI A, 1\nOUT A, TIMER\nEI\n"
        "w: CMP B, 3\nJNZ w\nDI\nHLT\nisr: INC B\nRETI");
    EQ(R(1), 3); EQ(M->irqs, 3); CHECK(!(FL & Z8_FLAG_I)); EQ(M->regs.sp, 0x8000);

    for (int i = 0; i < OP_COUNT; i++) {
        if (!covered[i]) printf("  untested: %s (0x%02X)\n", z8_isa[i].mnemonic, z8_isa[i].opcode);
        CHECK(covered[i]);
    }
}
