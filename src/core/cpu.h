/* The functions declared in src/core and src/hardware are implemented in asm/.
 * Struct layouts reach the assembly through tools/gen_asm.c. */
#ifndef Z8_CPU_H
#define Z8_CPU_H
#include <stdint.h>
#include "registers.h"
#include "flags.h"
#include "isa.h"
#include "memory.h"
#include "hardware/io.h"

typedef enum {
    FAULT_NONE, FAULT_OPCODE, FAULT_MEMORY, FAULT_DIVZERO, FAULT_STACK_OVER,
    FAULT_STACK_UNDER, FAULT_PC, FAULT_OPERAND, FAULT_COUNT
} Z8Fault;

typedef enum { STEP_OK, STEP_HALT, STEP_BREAK, STEP_WAIT_INPUT, STEP_FRAME, STEP_FAULT } Z8StepResult;

/* Components used by one executed instruction. */
enum {
    USE_FETCH = 1 << 0, USE_DECODE = 1 << 1, USE_REG_READ = 1 << 2, USE_ALU = 1 << 3,
    USE_REG_WRITE = 1 << 4, USE_FLAGS = 1 << 5, USE_MEM_READ = 1 << 6, USE_MEM_WRITE = 1 << 7,
    USE_STACK = 1 << 8, USE_IO_IN = 1 << 9, USE_IO_OUT = 1 << 10, USE_BRANCH = 1 << 11,
    USE_IRQ = 1 << 12, USE_CONTROL = 1 << 13
};

typedef struct {
    Z8Insn insn;
    Z8Regs before, after;
    uint32_t uses;
    uint8_t regs_read, regs_written; /* bit masks */
    uint8_t alu_a, alu_b, alu_out;
    char alu_op[8];
    uint16_t mem_addr;
    uint8_t mem_val, mem_old;
    uint8_t port, io_val;
    uint16_t cycles;
    int taken;
} Z8Activity;

typedef struct {
    Z8Regs regs;
    Z8Memory mem;
    Z8IO io;
    int halted;
    int waiting_input;
    int frame_wait;
    Z8Fault fault;
    uint16_t fault_addr;
    char fault_msg[128];
    uint64_t cycles, instructions, irqs;
    int call_depth;
    Z8Activity last;
    int has_last;
} Z8Machine;

void z8_machine_reset(Z8Machine *m);
/* Bus access with permission checks. Return 0 on violation. */
int z8_bus_read(Z8Machine *m, uint32_t addr, uint8_t *out);
int z8_bus_write(Z8Machine *m, uint32_t addr, uint8_t v);
/* Inspection without side effects. */
uint8_t z8_peek(const Z8Machine *m, uint16_t addr);
/* Fetch and decode at addr without executing. */
Z8Fault z8_fetch(const Z8Machine *m, uint16_t addr, Z8Insn *out);
Z8StepResult z8_step(Z8Machine *m);
const char *z8_fault_name(Z8Fault f);
#endif
