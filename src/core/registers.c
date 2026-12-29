#include "registers.h"
#include "memory.h"
#include <ctype.h>
#include <string.h>

void z8_regs_reset(Z8Regs *regs) {
    memset(regs, 0, sizeof *regs);
    regs->pc = Z8_PROGRAM_BASE;
    regs->sp = Z8_STACK_TOP;
}

const char *z8_reg_name(int reg) {
    static const char *n[] = {"A", "B", "C", "D"};
    return (reg >= 0 && reg < 4) ? n[reg] : "?";
}

int z8_reg_parse(const char *name) {
    if (!name || !name[0] || name[1]) return -1;
    int c = toupper((unsigned char)name[0]);
    return (c >= 'A' && c <= 'D') ? c - 'A' : -1;
}
