#include "test.h"
#include "project/project.h"
#include <stdlib.h>

static void err_at(const char *s, int line, int col, const char *frag) {
    Z8Program *p = z8_assemble(s);
    CHECK(p->errors > 0);
    if (p->ndiags) {
        EQ(p->diags[0].line, line); EQ(p->diags[0].col, col);
        if (!strstr(p->diags[0].msg, frag)) printf("  got: %s\n", p->diags[0].msg);
        CHECK(strstr(p->diags[0].msg, frag) != NULL);
    }
    z8_program_free(p);
}

void test_assembler(void) {
    Z8Program *p = z8_assemble("START:\n    LDI A, 10\n    LDI B, 20\n    ADD A, B\n    OUT A\n    HLT\n");
    uint8_t want[] = {0x02, 0, 10, 0x02, 1, 20, 0x10, 0x01, 0x51, 0, 0, 0x4A};
    EQ(p->errors, 0); EQ(p->code_bytes, sizeof want);
    CHECK(!memcmp(p->image + 0x8000, want, sizeof want));
    EQ(z8_find_symbol(p, "start")->value, 0x8000);
    EQ(z8_line_for_addr(p, 0x8003), 3);
    EQ(z8_code_addr_for_line(p, 1, NULL), 0x8000);
    z8_program_free(p);

    p = z8_assemble("K = 3*4\n.equ J, K+1\n.org 0x9000\nl: .db 10, 0x10, 0b101, $FF, 'A', (2+3)*4, 1<<3, hi(l), lo(l)+J, -1 ; c\n"
                    ".dw l\n.ds 2, 7\n.asciz \"hi\\n\"\nHLT\n");
    EQ(p->errors, 0);
    uint8_t d[] = {10, 16, 5, 255, 65, 20, 8, 0x90, 13, 255, 0x00, 0x90, 7, 7, 'h', 'i', 10, 0, 0x4A};
    CHECK(!memcmp(p->image + 0x9000, d, sizeof d));
    EQ(p->entry, 0x9000 + sizeof d - 1);
    z8_program_free(p);

    err_at("NOP\n  FOO A", 2, 3, "Unknown instruction");
    err_at("JMP nowhere", 1, 5, "Undefined symbol");
    err_at("LDI A, 300", 1, 8, "out of range");
    err_at("LDI 5, A", 1, 5, "Wrong operands");
    err_at("x: NOP\nx: NOP", 2, 1, "already defined");
    err_at("LDI A, 0b102", 1, 12, "Invalid digit");
    err_at(".db \"abc", 1, 5, "Unterminated");
    err_at("ADD A,", 1, 7, "Missing operand");
    err_at("LDM A, [5", 1, 8, "']'");
    err_at(".db 1/0", 1, 6, "zero");
    err_at("SETBIT A, 8", 1, 11, "Bit number");
    err_at(".org 0xE000", 1, 6, ".org");
    err_at("NOP @", 1, 5, "Unexpected");
    err_at(".foo 1", 1, 1, "Unknown directive");

    /* every documented example assembles, and disassembly round-trips */
    for (int i = 0; i < OP_COUNT; i++) {
        char src[256];
        snprintf(src, sizeof src, "score=0x100\ntable=0x200\nmsg=0x300\nagain=0x8000\ndone=0x8000\nsmaller=0x8000\n"
                 "bigger=0x8000\nnegative=0x8000\npositive=0x8000\nprint_digit=0x8000\n%s", z8_isa[i].example);
        p = z8_assemble(src);
        EQ(p->errors, 0); EQ(p->image[0x8000], z8_isa[i].opcode);
        char t[96];
        EQ(z8_disasm(p->image, 0x8000, NULL, t, sizeof t), z8_isa[i].length);
        Z8Program *q = z8_assemble(t);
        EQ(q->errors, 0); CHECK(!memcmp(p->image + 0x8000, q->image + 0x8000, z8_isa[i].length));
        z8_program_free(p); z8_program_free(q);
    }

    /* file formats */
    Z8Project a = {"demo", "NOP\nHLT\n", {1, 2}, 2, 3}, b;
    char err[128];
    char *s = z8_project_serialize(&a);
    CHECK(z8_project_parse(s, &b, err, sizeof err));
    STREQ(b.name, "demo"); STREQ(b.source, a.source); EQ(b.nbreaks, 2); EQ(b.breaks[1], 2); EQ(b.speed, 3);
    z8_project_clear(&b); free(s);
    CHECK(!z8_project_parse("junk", &b, err, sizeof err));

    p = z8_assemble(".org 0x100\nLDI A, 1\nHLT");
    int n; uint8_t *bin = z8_bin_pack(p, &n);
    Z8Program *q = z8_bin_unpack(bin, n, err, sizeof err);
    CHECK(q != NULL);
    if (q) {
        EQ(q->entry, 0x100);
        char *dis = z8_disasm_program(q);
        Z8Program *r = z8_assemble(dis);
        EQ(r->errors, 0); CHECK(!memcmp(r->image, p->image, 0x10000));
        free(dis); z8_program_free(r); z8_program_free(q);
    }
    bin[15] ^= 1;
    CHECK(!z8_bin_unpack(bin, n, err, sizeof err));
    free(bin); z8_program_free(p);
}
