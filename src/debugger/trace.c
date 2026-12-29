#include "trace.h"
#include <stdarg.h>
#include <stdio.h>

void z8_trace_clear(Z8Trace *t) { t->head = t->count = 0; t->total = 0; }

void z8_trace_push(Z8Trace *t, const Z8Activity *a) {
    Z8TraceEntry *e = &t->e[(t->head + t->count) % Z8_TRACE_CAP];
    if (t->count < Z8_TRACE_CAP) t->count++;
    else t->head = (t->head + 1) % Z8_TRACE_CAP;
    e->seq = ++t->total;
    e->act = *a;
}

const Z8TraceEntry *z8_trace_get(const Z8Trace *t, int i) {
    if (i < 0 || i >= t->count) return NULL;
    return &t->e[(t->head + i) % Z8_TRACE_CAP];
}

static void add(char *o, size_t cap, size_t *k, const char *fmt, ...) {
    if (*k + 1 >= cap) return;
    if (*k) o[(*k)++] = ' ';
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(o + *k, cap - *k, fmt, ap);
    va_end(ap);
    if (n > 0) *k = (*k + (size_t)n < cap) ? *k + (size_t)n : cap - 1;
}

void z8_describe_effects(const Z8Activity *a, char *o, size_t cap) {
    size_t k = 0;
    o[0] = 0;
    if (a->uses & USE_IRQ) add(o, cap, &k, "IRQ");
    for (int i = 0; i < 4; i++)
        if (a->regs_written & (1 << i)) add(o, cap, &k, "%s=%02X", z8_reg_name(i), a->after.r[i]);
    if (a->uses & USE_MEM_WRITE) add(o, cap, &k, "[%04X]=%02X", a->mem_addr, a->mem_val);
    else if (a->uses & USE_MEM_READ) add(o, cap, &k, "[%04X]->%02X", a->mem_addr, a->mem_val);
    if (a->before.sp != a->after.sp) add(o, cap, &k, "SP=%04X", a->after.sp);
    if (a->uses & (USE_IO_IN | USE_IO_OUT)) add(o, cap, &k, "%s:%02X", z8_ports[a->port].name, a->io_val);
    if (a->before.flags != a->after.flags) { char f[6]; z8_flags_format(a->after.flags, f); add(o, cap, &k, "%s", f); }
    if (a->taken) add(o, cap, &k, "->%04X", a->after.pc);
}
