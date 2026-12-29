#include "test.h"
#include "project/library.h"
#include <stdlib.h>

static void load(const char *id) {
    const Z8Example *e = z8_library_find(id);
    CHECK(e != NULL);
    t_load(e ? e->source : "HLT");
}
static void keys(const char *k) { for (; *k; k++) z8_kbd_push(&M->io.kbd, (uint8_t)*k); }
static void frames(int n) {
    z8_exec_run(&T->ex);
    for (int i = 0; i < n && T->ex.state == EX_RUNNING; i++) z8_exec_slice(&T->ex, 200000, 1);
    CHECK(T->ex.state != EX_FAULT);
}
static int sym(const char *s) { const Z8Symbol *y = z8_find_symbol(T->prog, s); return y ? (int)y->value : 0; }

static void challenge(const char *id, const char *solution) {
    const Z8Example *e = z8_library_find(id);
    CHECK(e != NULL);
    if (!e) return;
    EQ(t_run(e->source), EX_HALTED);
    CHECK(!z8_example_goal_met(e, OUTS));
    const char *at = strstr(e->source, "; TODO");
    CHECK(at != NULL);
    if (!at) return;
    char *s = malloc(strlen(e->source) + strlen(solution) + 8);
    sprintf(s, "%.*s%s\n%s", (int)(at - e->source), e->source, solution, at);
    EQ(t_run(s), EX_HALTED);
    if (!z8_example_goal_met(e, OUTS)) printf("  %s got: %s\n", id, OUTS);
    CHECK(z8_example_goal_met(e, OUTS));
    free(s);
}

void test_examples(void) {
    int n = 0;
    for (int i = 0; i < z8_library_count(); i++) {
        const Z8Example *e = z8_library_get(i);
        CHECK(e->name[0] && e->level[0] && e->desc[0] && e->expect[0] && e->concepts[0]);
        if (strcmp(e->group, "challenges")) n++;
        t_load(e->source);
        EQ(T->prog->warnings, 0);
        char *dis = z8_disasm_program(T->prog);
        Z8Program *q = z8_assemble(dis);
        CHECK(!q->errors && !memcmp(q->image, T->prog->image, 0x10000));
        free(dis); z8_program_free(q);
    }
    CHECK(n >= 25);

    static const char *expect[][2] = {
        {"hello", "Hello, World!\n"},
        {"addition", "Result: 30"},
        {"counter", "1 2 3 4 5 6 7 8 9 10 "},
        {"registers", "A=40 B=10 C=30 D=20"},
        {"binary", "181 = 10110101"},
        {"memory_writer", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"},
        {"multiplication", "12 x 11 = 132\nMUL says 132\n200 x 3 = 2*256 + 88"},
        {"division", "100 / 7 = 14 r 2\n9 / 0 = error: division by zero\n255 / 16 = 15 r 15\n"},
        {"fibonacci", "0 1 1 2 3 5 8 13 21 34 55 89 144 233"},
        {"array_sum", "Sum of small array: 150\nSum of big array: 3*256 + 132"},
        {"find_max", "Max = 97 at index 4"},
        {"sorting", "Before: 64 25 12 90 22 11 25 3 \nAfter:  3 11 12 22 25 25 64 90 "},
        {"stack_demo", "STRESSED -> DESSERTS\nenter outer\n  inner\nleave outer\n"},
        {"subroutines", "------------\n10 = 0x0A\n127 = 0x7F\n200 = 0xC8\n255 = 0xFF\n------------\n"},
        {"primes", "2 3 5 7 11 13 17 19 23 29 31 37 41 43 47 53 59 61 67 71 73 79 83 89 97 "},
        {"text_processor", "Hello from the machine\nHELLO FROM THE MACHINE\nVowels: 7  Words: 4\nKHOOR IURP WKH PDFKLQH"},
        {"pixel_art", "Drawing...\nDone.\n"},
        {"benchmark", "ALU test...\nMemory test...\nCall test...\nBenchmark complete\n"},
    };
    for (size_t i = 0; i < sizeof expect / sizeof *expect; i++) {
        load(expect[i][0]);
        EQ(z8_dbg_run_sync(T, 1000000), EX_HALTED);
        STREQ(OUTS, expect[i][1]);
    }
    uint64_t cyc = M->cycles;
    z8_dbg_reset(T); z8_dbg_run_sync(T, 1000000); EQ(M->cycles, cyc);

    load("pixel_art"); z8_dbg_run_sync(T, 100000);
    CHECK(z8_fb_get(M->io.fb, 0, 0) && z8_fb_get(M->io.fb, 31, 31) && z8_fb_get(M->io.fb, 9, 8));

    load("random_walk"); EQ(z8_dbg_run_sync(T, 100000), EX_HALTED);
    char first[1024]; snprintf(first, sizeof first, "%s", OUTS);
    CHECK(strstr(first, "Final position: ") != NULL); CHECK(R(3) <= 20);
    z8_dbg_reset(T); z8_dbg_run_sync(T, 100000); STREQ(OUTS, first);

    load("memory_challenge"); EQ(z8_dbg_run_sync(T, 100000), EX_HALTED);
    int sum = 0;
    for (int i = 0; i < 256; i++) { sum += M->mem.data[0x1000 + i]; EQ(M->mem.data[0x1000 + i], M->mem.data[0x11FF - i]); }
    char want[32]; snprintf(want, sizeof want, "checksum = %d", sum & 255);
    CHECK(strstr(OUTS, want) != NULL);

    load("calculator");
    keys("12*7\r9/0\r"); z8_dbg_run_sync(T, 100000);
    keys("200+100\r3-8\r"); z8_dbg_run_sync(T, 100000);
    keys("17/5\r4?2\rq"); EQ(z8_dbg_run_sync(T, 100000), EX_HALTED);
    CHECK(strstr(OUTS, "12*7 = 84\n") && strstr(OUTS, "9/0 = cannot divide by zero") && strstr(OUTS, "200+100 = overflow"));
    CHECK(strstr(OUTS, "3-8 = -5") && strstr(OUTS, "17/5 = 3") && strstr(OUTS, "unknown operator") && strstr(OUTS, "bye"));

    load("clock"); frames(2); CHECK(strstr(OUTS, "23:59:5") != NULL);
    frames(40); CHECK(strstr(OUTS, "00:00:") != NULL);

    load("led_panel"); frames(1); EQ(M->io.led, 1); frames(1); EQ(M->io.led, 2); frames(200);

    load("life"); frames(1);
    int pop = 0; for (int i = 0; i < 256; i++) pop += M->mem.data[0x2000 + i];
    EQ(pop, 17); EQ(z8_fb_count(M->io.fb), 68);
    frames(4); /* glider moved one cell diagonally */
    CHECK(M->mem.data[0x2000 + 0x23] && M->mem.data[0x2000 + 0x44]);

    load("pong");
    uint8_t *mem = M->mem.data;
    int py = sym("py"), by = sym("by"), sc = sym("score");
    frames(1); keys("w"); frames(1); EQ(mem[py], 9);
    keys("s"); frames(1); EQ(mem[py], 12);
    for (int i = 0; i < 80; i++) { int y = mem[by] - 4; mem[py] = (uint8_t)(y < 0 ? 0 : y > 24 ? 24 : y); frames(1); }
    CHECK(mem[sc] >= 1);
    for (int i = 0; i < 400 && T->ex.state == EX_RUNNING; i++) { mem[py] = mem[by] < 16 ? 24 : 0; frames(1); }
    EQ(T->ex.state, EX_HALTED); CHECK(strstr(OUTS, "GAME OVER") != NULL);

    challenge("c1_double", "SHL A");
    challenge("c2_countdown", "l: PRINT A\nPRINT nl\nDEC A\nJNZ l");
    challenge("c3_count_bits", "LDI C, 8\nl: SHL A\nJNC s\nINC B\ns: LOOP l");
    challenge("c4_sum_evens", "LDI B, 0\nLDI C, count\nl: LDM A, [nums+B]\nTEST A, 1\nJNZ s\nADD D, A\ns: INC B\nLOOP l");
}
