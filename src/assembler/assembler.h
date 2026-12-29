#ifndef Z8_ASSEMBLER_H
#define Z8_ASSEMBLER_H
#include <stdint.h>
#include "core/memory.h"

typedef enum { MAP_NONE, MAP_CODE_START, MAP_CODE, MAP_DATA } Z8MapKind;

typedef struct { char name[64]; long value; int line; int is_const; int pending; } Z8Symbol;
typedef struct { int line, col, len, warning; char msg[160]; } Z8Diag;
typedef struct { int line; uint16_t addr; int len; int is_code; } Z8Listing;

typedef struct Z8Program {
    uint8_t image[Z8_MEM_SIZE];
    uint8_t map[Z8_MEM_SIZE];
    uint16_t entry;
    int low, high; /* inclusive bounds of emitted bytes; low > high if empty */
    int code_bytes, data_bytes, insn_count;
    Z8Symbol *syms; int nsyms, capsyms;
    Z8Diag *diags; int ndiags, capdiags;
    int errors, warnings;
    Z8Listing *lines; int nlines, caplines;
    int source_lines;
} Z8Program;

/* Assemble source. The result is always allocated; check ->errors. */
Z8Program *z8_assemble(const char *source);
/* Wrap raw machine code loaded at `base`. */
Z8Program *z8_program_from_binary(const uint8_t *data, int len, uint16_t base, uint16_t entry);
void z8_program_free(Z8Program *p);
const Z8Symbol *z8_find_symbol(const Z8Program *p, const char *name);
const char *z8_label_at(const Z8Program *p, uint16_t addr);
/* Source line (1-based) for an address, or 0. */
int z8_line_for_addr(const Z8Program *p, uint16_t addr);
const Z8Listing *z8_listing_for_line(const Z8Program *p, int line);
/* Address of the first instruction on or after `line`, or -1. */
int z8_code_addr_for_line(const Z8Program *p, int line, int *actual_line);
#endif
