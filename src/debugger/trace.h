#ifndef Z8_TRACE_H
#define Z8_TRACE_H
#include "core/cpu.h"

#define Z8_TRACE_CAP 1024

typedef struct {
    uint64_t seq;
    Z8Activity act;
} Z8TraceEntry;

typedef struct {
    Z8TraceEntry e[Z8_TRACE_CAP];
    int head, count;
    uint64_t total;
} Z8Trace;

void z8_trace_clear(Z8Trace *t);
void z8_trace_push(Z8Trace *t, const Z8Activity *a);
/* index 0 = oldest retained entry. */
const Z8TraceEntry *z8_trace_get(const Z8Trace *t, int index);
/* Human-readable summary of the effects, e.g. "A=0x1E [0x0100]=05". */
void z8_describe_effects(const Z8Activity *a, char *out, size_t cap);
#endif
