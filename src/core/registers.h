#ifndef Z8_REGISTERS_H
#define Z8_REGISTERS_H
#include <stdint.h>

enum { Z8_A = 0, Z8_B = 1, Z8_C = 2, Z8_D = 3, Z8_NUM_REGS = 4 };

typedef struct {
    uint8_t r[Z8_NUM_REGS];
    uint16_t pc;
    uint16_t sp;
    uint8_t flags;
    uint8_t ir; /* opcode of the most recently executed instruction */
} Z8Regs;

void z8_regs_reset(Z8Regs *regs);
const char *z8_reg_name(int reg);
/* Case-insensitive lookup; returns -1 if not a register. */
int z8_reg_parse(const char *name);
#endif
