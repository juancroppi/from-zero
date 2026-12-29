#ifndef Z8_DEBUGGER_H
#define Z8_DEBUGGER_H
#include "core/execution.h"
#include "assembler/assembler.h"
#include "trace.h"

#define Z8_MAX_FRAMES 64

typedef struct { uint16_t target, ret, sp; int irq; } Z8Frame;

typedef struct {
    Z8Machine m;
    Z8Exec ex;
    Z8Trace trace;
    Z8Program *prog; /* owned */
    uint8_t breaks[0x2000];
    int nbreaks;
    Z8Frame frames[Z8_MAX_FRAMES];
    int nframes;
    /* Snapshot taken before the latest user action, used for change highlighting. */
    Z8Regs mark;
    uint32_t mark_gen;
    uint32_t op_hist[OP_COUNT];
} Z8Debugger;

Z8Debugger *z8_dbg_new(void);
void z8_dbg_free(Z8Debugger *d);
/* Takes ownership of prog and resets the machine. Clears breakpoints. */
void z8_dbg_load(Z8Debugger *d, Z8Program *prog);
void z8_dbg_reset(Z8Debugger *d);
void z8_dbg_mark(Z8Debugger *d);
void z8_dbg_set_break(Z8Debugger *d, uint16_t addr, int on);
int z8_dbg_has_break(const Z8Debugger *d, uint16_t addr);
int z8_dbg_toggle_break(Z8Debugger *d, uint16_t addr);
void z8_dbg_clear_breaks(Z8Debugger *d);
/* Manual edits while not running. Return 0 if rejected. */
int z8_dbg_edit_reg(Z8Debugger *d, int reg, uint8_t v);
int z8_dbg_edit_flags(Z8Debugger *d, uint8_t f);
int z8_dbg_edit_mem(Z8Debugger *d, uint16_t addr, uint8_t v);
/* Search memory forward from `start` (wrapping). Returns address or -1. */
int z8_dbg_search(Z8Debugger *d, uint16_t start, const uint8_t *pat, int len);
/* Run to completion or until `limit` instructions (headless helper). */
Z8ExecState z8_dbg_run_sync(Z8Debugger *d, int limit);
#endif
