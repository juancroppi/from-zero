#ifndef Z8_DISASSEMBLER_H
#define Z8_DISASSEMBLER_H
#include <stddef.h>
#include "core/isa.h"
#include "assembler.h"

/* Format a decoded instruction. `syms` (optional) substitutes label names. */
void z8_format_insn(const Z8Insn *in, const Z8Program *syms, char *out, size_t cap);
/* Disassemble one instruction from a 64K image; returns bytes consumed. */
int z8_disasm(const uint8_t *mem, uint16_t addr, const Z8Program *syms, char *out, size_t cap);
void z8_format_bytes(const uint8_t *b, int n, char *out, size_t cap);
/* Produce re-assemblable source for a whole program (malloc'd). */
char *z8_disasm_program(const Z8Program *p);
#endif
