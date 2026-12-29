#include "debugger.h"
#include "core/lowlevel.h"
#include <stdlib.h>
#include <string.h>

static void on_step(void *u, const Z8Activity *a) {
    Z8Debugger *d = u;
    z8_trace_push(&d->trace, a);
    if (a->insn.def) d->op_hist[a->insn.def->op]++;
    int irq = (a->uses & USE_IRQ) != 0;
    Z8Op op = a->insn.def ? a->insn.def->op : OP_COUNT;
    if (irq || op == OP_CALL) {
        if (d->nframes < Z8_MAX_FRAMES) {
            Z8Frame *f = &d->frames[d->nframes];
            f->target = a->after.pc;
            f->ret = irq ? a->before.pc : (uint16_t)(a->insn.addr + a->insn.def->length);
            f->sp = a->after.sp; f->irq = irq;
        }
        d->nframes++;
    } else if ((op == OP_RET || op == OP_RETI) && d->nframes > 0) d->nframes--;
}

Z8Debugger *z8_dbg_new(void) {
    Z8Debugger *d = calloc(1, sizeof *d);
    if (!d) abort();
    z8_machine_reset(&d->m);
    z8_exec_init(&d->ex, &d->m);
    d->ex.breaks = d->breaks; d->ex.on_step = on_step; d->ex.user = d;
    z8_dbg_mark(d);
    return d;
}

void z8_dbg_free(Z8Debugger *d) { if (d) { z8_program_free(d->prog); free(d); } }

void z8_dbg_mark(Z8Debugger *d) { d->mark = d->m.regs; d->mark_gen = d->m.mem.generation; }

void z8_dbg_reset(Z8Debugger *d) {
    z8_machine_reset(&d->m);
    z8_trace_clear(&d->trace);
    memset(d->op_hist, 0, sizeof d->op_hist);
    d->nframes = 0;
    if (d->prog) {
        for (int a = d->prog->low; a <= d->prog->high; a++)
            if (d->prog->map[a]) d->m.mem.data[a] = d->prog->image[a];
        d->m.regs.pc = d->prog->entry;
        z8_exec_ready(&d->ex);
    } else d->ex.state = EX_IDLE;
    z8_dbg_mark(d);
}

void z8_dbg_load(Z8Debugger *d, Z8Program *p) {
    if (d->prog != p) z8_program_free(d->prog);
    d->prog = p;
    z8_dbg_clear_breaks(d);
    z8_dbg_reset(d);
}

int z8_dbg_has_break(const Z8Debugger *d, uint16_t a) { return d->breaks[a >> 3] >> (a & 7) & 1; }

void z8_dbg_set_break(Z8Debugger *d, uint16_t a, int on) {
    if (z8_dbg_has_break(d, a) == !!on) return;
    d->breaks[a >> 3] ^= (uint8_t)(1 << (a & 7));
    d->nbreaks += on ? 1 : -1;
}

int z8_dbg_toggle_break(Z8Debugger *d, uint16_t a) {
    int on = !z8_dbg_has_break(d, a);
    z8_dbg_set_break(d, a, on);
    return on;
}

void z8_dbg_clear_breaks(Z8Debugger *d) { memset(d->breaks, 0, sizeof d->breaks); d->nbreaks = 0; }

static int editable(Z8Debugger *d) { return d->ex.state != EX_RUNNING && d->ex.state != EX_IDLE; }

int z8_dbg_edit_reg(Z8Debugger *d, int r, uint8_t v) {
    if (!editable(d) || r < 0 || r > 3) return 0;
    z8_dbg_mark(d); d->m.regs.r[r] = v; return 1;
}
int z8_dbg_edit_flags(Z8Debugger *d, uint8_t f) {
    if (!editable(d)) return 0;
    z8_dbg_mark(d); d->m.regs.flags = f & Z8_FLAGS_ALL; return 1;
}
int z8_dbg_edit_mem(Z8Debugger *d, uint16_t a, uint8_t v) {
    if (!editable(d) || !(z8_mem_perms(a) & PERM_W)) return 0;
    z8_dbg_mark(d);
    return z8_bus_write(&d->m, a, v);
}

int z8_dbg_search(Z8Debugger *d, uint16_t start, const uint8_t *pat, int len) {
    if (len <= 0) return -1;
    /* Refresh the raw mirror of the I/O registers; the bus never reads these bytes. */
    for (int p = 0; p < PORT_COUNT; p++) d->m.mem.data[Z8_MMIO_BASE + p] = z8_io_peek(&d->m.io, p);
    int64_t i = z8_mem_find(d->m.mem.data + start, (size_t)(Z8_MEM_SIZE - start), pat, (size_t)len);
    if (i >= 0) return start + (int)i;
    i = z8_mem_find(d->m.mem.data, Z8_MEM_SIZE, pat, (size_t)len);
    return (int)i;
}

Z8ExecState z8_dbg_run_sync(Z8Debugger *d, int limit) {
    z8_exec_run(&d->ex);
    z8_exec_slice(&d->ex, limit, 0);
    if (d->ex.state == EX_RUNNING) { d->ex.state = EX_PAUSED; d->ex.reason = STOP_BUDGET; }
    return d->ex.state;
}
