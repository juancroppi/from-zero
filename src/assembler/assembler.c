#include "assembler.h"
#include "i18n/i18n.h"
#include "parser.h"
#include "core/isa.h"
#include "core/registers.h"
#include "hardware/io.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Z8Program *p;
    int pass, line;
    long pc;
    int have_entry, overflowed, progress;
    Z8Line L;
    Z8Stmt st;
} Asm;

static void *grow(void *arr, int n, int *cap, size_t sz) {
    if (n < *cap) return arr;
    *cap = *cap ? *cap * 2 : 64;
    void *r = realloc(arr, (size_t)*cap * sz);
    if (!r) abort();
    return r;
}

static void diag(Asm *A, int warn, int col, int len, const char *fmt, ...) {
    Z8Program *p = A->p;
    if (warn) p->warnings++; else p->errors++;
    if (p->ndiags >= 200) return;
    p->diags = grow(p->diags, p->ndiags, &p->capdiags, sizeof *p->diags);
    Z8Diag *d = &p->diags[p->ndiags++];
    d->line = A->line; d->col = col; d->len = len; d->warning = warn;
    va_list ap; va_start(ap, fmt); vsnprintf(d->msg, sizeof d->msg, TR(fmt), ap); va_end(ap);
}

const Z8Symbol *z8_find_symbol(const Z8Program *p, const char *name) {
    for (int i = 0; i < p->nsyms; i++)
        if (!z8_stricmp(p->syms[i].name, name)) return &p->syms[i];
    return NULL;
}

const char *z8_label_at(const Z8Program *p, uint16_t addr) {
    if (!p) return NULL;
    for (int i = 0; i < p->nsyms; i++)
        if (!p->syms[i].is_const && p->syms[i].value == addr) return p->syms[i].name;
    return NULL;
}

static const struct { const char *n; long v; } builtins[] = {
    {"FB", Z8_FB_BASE}, {"MMIO", Z8_MMIO_BASE}, {"ROM", Z8_ROM_BASE}, {"RAM", Z8_RAM_BASE},
    {"KEY_UP", Z8_KEY_UP}, {"KEY_DOWN", Z8_KEY_DOWN}, {"KEY_LEFT", Z8_KEY_LEFT},
    {"KEY_RIGHT", Z8_KEY_RIGHT}, {"KEY_ENTER", Z8_KEY_ENTER}, {"KEY_ESC", Z8_KEY_ESC},
};

static int resolve(void *ctx, const char *name, long *v) {
    Asm *A = ctx;
    const Z8Symbol *s = z8_find_symbol(A->p, name);
    if (s) { if (s->pending) return 0; *v = s->value; return 1; }
    for (size_t i = 0; i < sizeof builtins / sizeof *builtins; i++)
        if (!z8_stricmp(builtins[i].n, name)) { *v = builtins[i].v; return 1; }
    int port = z8_port_parse(name);
    if (port >= 0) { *v = port; return 1; }
    return 0;
}

static Z8Symbol *define(Asm *A, const Z8Token *t, long v, int is_const) {
    if (z8_reg_parse(t->text) >= 0) { diag(A, 0, t->col, t->len, "'%s' is a register and cannot be a symbol", t->text); return NULL; }
    const Z8Symbol *old = z8_find_symbol(A->p, t->text);
    if (old) { diag(A, 0, t->col, t->len, "Symbol '%s' is already defined on line %d", t->text, old->line); return NULL; }
    Z8Program *p = A->p;
    p->syms = grow(p->syms, p->nsyms, &p->capsyms, sizeof *p->syms);
    Z8Symbol *s = &p->syms[p->nsyms++];
    snprintf(s->name, sizeof s->name, "%s", t->text);
    s->value = v; s->line = A->line; s->is_const = is_const; s->pending = 0;
    return s;
}

/* quiet: don't report errors. */
static int eval(Asm *A, const Z8Operand *o, long *v, int quiet) {
    Z8Eval e = {0};
    e.line = &A->L; e.here = A->pc; e.resolve = resolve; e.ctx = A;
    if (o->kind == OPD_MEM || o->kind == OPD_MEMX) {
        if (A->st.kind != ST_INSN) { if (!quiet) diag(A, 0, o->col, o->len, "Expected a value, found a memory operand"); return 0; }
    }
    if (!z8_eval(&e, o->first, o->last, v)) {
        if (!quiet) diag(A, 0, e.err_col, e.err_len, "%s", e.err);
        return 0;
    }
    return 1;
}

static int ranged(Asm *A, const Z8Operand *o, long lo, long hi, const char *what, long *v) {
    *v = 0;
    if (A->pass == 1) return 1;
    if (!eval(A, o, v, 0)) return 0;
    if (*v < lo || *v > hi) { diag(A, 0, o->col, o->len, "%s %ld is out of range (%ld..%ld)", TR(what), *v, lo, hi); return 0; }
    return 1;
}

static int emit(Asm *A, const uint8_t *b, int n, int code) {
    Z8Program *p = A->p;
    const Z8Token *h = A->st.head;
    if (n == 0) return 1;
    if (A->overflowed) return 0;
    if (A->pc + n > Z8_RESERVED_BASE) {
        A->overflowed = 1;
        if (A->pass == 1) diag(A, 0, h->col, h->len, "Output at 0x%04lX goes past the end of writable memory (0xCFFF)", A->pc);
        return 0;
    }
    if (A->pass == 1) {
        for (int i = 0; i < n; i++)
            if (p->map[A->pc + i]) { diag(A, 0, h->col, h->len, "Output overlaps earlier bytes at 0x%04lX", A->pc + i); return 0; }
        for (int i = 0; i < n; i++) p->map[A->pc + i] = code ? (i ? MAP_CODE : MAP_CODE_START) : MAP_DATA;
        if (A->pc < p->low) p->low = (int)A->pc;
        if (A->pc + n - 1 > p->high) p->high = (int)(A->pc + n - 1);
        if (code) {
            p->code_bytes += n; p->insn_count++;
            if (!A->have_entry) { p->entry = (uint16_t)A->pc; A->have_entry = 1; }
        } else p->data_bytes += n;
        p->lines = grow(p->lines, p->nlines, &p->caplines, sizeof *p->lines);
        Z8Listing *l = &p->lines[p->nlines++];
        l->line = A->line; l->addr = (uint16_t)A->pc; l->len = n; l->is_code = code;
    } else if (b) memcpy(p->image + A->pc, b, (size_t)n);
    A->pc += n;
    return 1;
}

static int matches(Z8Form f, const Z8Stmt *s) {
    const Z8Operand *o = s->ops; int n = s->nops;
    switch (f) {
    case F_NONE: return n == 0;
    case F_R: return n == 1 && o[0].kind == OPD_REG;
    case F_RR: return n == 2 && o[0].kind == OPD_REG && o[1].kind == OPD_REG;
    case F_RI: case F_RBIT: return n == 2 && o[0].kind == OPD_REG && o[1].kind == OPD_EXPR;
    case F_RPORT: return (n == 1 || (n == 2 && o[1].kind == OPD_EXPR)) && o[0].kind == OPD_REG;
    case F_RM: return n == 2 && o[0].kind == OPD_REG && o[1].kind == OPD_MEM;
    case F_MR: return n == 2 && o[0].kind == OPD_MEM && o[1].kind == OPD_REG;
    case F_RX: return n == 2 && o[0].kind == OPD_REG && o[1].kind == OPD_MEMX;
    case F_XR: return n == 2 && o[0].kind == OPD_MEMX && o[1].kind == OPD_REG;
    case F_I: case F_A: return n == 1 && o[0].kind == OPD_EXPR;
    }
    return 0;
}

static void do_insn(Asm *A) {
    Z8Stmt *s = &A->st;
    const Z8InsnDef *d = NULL;
    char forms[120] = "";
    int known = 0;
    for (int i = 0; i < OP_COUNT; i++) {
        if (z8_stricmp(z8_isa[i].mnemonic, s->head->text)) continue;
        known = 1;
        if (matches(z8_isa[i].form, s)) { d = &z8_isa[i]; break; }
        size_t k = strlen(forms);
        snprintf(forms + k, sizeof forms - k, "%s%s%s%s", k ? " | " : "", z8_isa[i].mnemonic,
                 z8_isa[i].form == F_NONE ? "" : " ", z8_form_syntax(z8_isa[i].form));
    }
    if (!known) { if (A->pass == 1) diag(A, 0, s->head->col, s->head->len, "Unknown instruction '%s'", s->head->text); return; }
    if (!d) {
        if (A->pass == 1) {
            int col = s->nops ? s->ops[0].col : s->head->col;
            int len = s->nops ? s->ops[s->nops - 1].col + s->ops[s->nops - 1].len - col : s->head->len;
            diag(A, 0, col, len, "Wrong operands. Expected: %s", forms);
        }
        return;
    }
    const Z8Operand *o = s->ops;
    int r = 0, r2 = 0; long v = 0; int ok = 1;
    switch (d->form) {
    case F_NONE: break;
    case F_R: r = o[0].reg; break;
    case F_RR: r = o[0].reg; r2 = o[1].reg; break;
    case F_RI: r = o[0].reg; ok = ranged(A, &o[1], -128, 255, "Immediate value", &v); break;
    case F_RBIT: r = o[0].reg; ok = ranged(A, &o[1], 0, 7, "Bit number", &v); break;
    case F_RPORT:
        r = o[0].reg;
        if (s->nops == 2) ok = ranged(A, &o[1], 0, PORT_COUNT - 1, "I/O port", &v);
        else v = d->op == OP_IN ? PORT_KEY : PORT_TEXT;
        break;
    case F_RX: r2 = o[1].reg; /* fallthrough */
    case F_RM: r = o[0].reg; ok = ranged(A, &o[1], 0, 0xFFFF, "Address", &v); break;
    case F_XR: r2 = o[0].reg; /* fallthrough */
    case F_MR: r = o[1].reg; ok = ranged(A, &o[0], 0, 0xFFFF, "Address", &v); break;
    case F_I: ok = ranged(A, &o[0], 0, 255, "Immediate value", &v); break;
    case F_A:
        ok = ranged(A, &o[0], 0, 0xFFFF, "Address", &v);
        if (ok && A->pass == 2 && d->cat == CAT_FLOW && !(z8_mem_perms((uint32_t)v) & PERM_X))
            diag(A, 1, o[0].col, o[0].len, "Target 0x%04lX is not in executable memory", v);
        break;
    }
    uint8_t b[4] = {0};
    if (ok) z8_encode(d, r, r2, (uint16_t)v, b);
    emit(A, b, d->length, 1);
}

static int is(const char *a, const char *b) { return !z8_stricmp(a, b); }

/* Constants referring forward stay pending (holding their definition address)
 * and are resolved between the two passes. */
static void do_const(Asm *A, const Z8Token *name, const Z8Operand *o) {
    long v = 0;
    if (A->pass == 1) {
        int ok = eval(A, o, &v, 1);
        Z8Symbol *s = define(A, name, ok ? v : A->pc, 1);
        if (s) s->pending = !ok;
        return;
    }
    Z8Symbol *s = (Z8Symbol *)z8_find_symbol(A->p, name->text);
    if (!s || s->line != A->line || !s->pending) return;
    long saved = A->pc;
    A->pc = s->value;
    if (eval(A, o, &v, A->pass == 0)) { s->value = v; s->pending = 0; A->progress = 1; }
    A->pc = saved;
}

static void do_dir(Asm *A) {
    Z8Stmt *s = &A->st;
    const Z8Token *h = s->head;
    const char *n = h->text;
    long v = 0;
    int p1 = A->pass == 1;
    if (A->pass == 0 && !is(n, ".equ")) return;
    if (is(n, ".db") || is(n, ".byte") || is(n, ".ascii") || is(n, ".asciz") || is(n, ".str")) {
        int z = is(n, ".asciz") || is(n, ".str");
        uint8_t buf[4096]; int k = 0;
        if (!s->nops) { if (p1) diag(A, 0, h->col, h->len, "%s needs at least one value", n); return; }
        for (int i = 0; i < s->nops; i++) {
            const Z8Operand *o = &s->ops[i];
            if (k > 3800) { if (p1) diag(A, 0, o->col, o->len, "Too much data on one line"); return; }
            if (o->kind == OPD_STR) {
                const Z8Token *t = &A->L.tok[o->first];
                memcpy(buf + k, t->text, (size_t)t->text_len); k += t->text_len;
            } else {
                v = 0;
                ranged(A, o, -128, 255, "Byte value", &v);
                buf[k++] = (uint8_t)v;
            }
        }
        if (z) buf[k++] = 0;
        emit(A, buf, k, 0);
    } else if (is(n, ".dw") || is(n, ".word")) {
        uint8_t buf[2 * Z8_MAX_OPERANDS];
        if (!s->nops) { if (p1) diag(A, 0, h->col, h->len, "%s needs at least one value", n); return; }
        for (int i = 0; i < s->nops; i++) {
            v = 0;
            ranged(A, &s->ops[i], -32768, 65535, "Word value", &v);
            buf[2 * i] = (uint8_t)v; buf[2 * i + 1] = (uint8_t)(v >> 8);
        }
        emit(A, buf, 2 * s->nops, 0);
    } else if (is(n, ".ds") || is(n, ".space")) {
        long fill = 0;
        if (s->nops < 1 || s->nops > 2) { if (p1) diag(A, 0, h->col, h->len, "Expected: .ds count[, fill]"); return; }
        if (!eval(A, &s->ops[0], &v, !p1)) return;
        if (v < 0 || v > 0xD000) { if (p1) diag(A, 0, s->ops[0].col, s->ops[0].len, "Invalid size %ld", v); return; }
        if (s->nops == 2) ranged(A, &s->ops[1], -128, 255, "Fill value", &fill);
        long at = A->pc;
        if (emit(A, NULL, (int)v, 0) && !p1) memset(A->p->image + at, (int)(fill & 0xFF), (size_t)v);
    } else if (is(n, ".org")) {
        if (s->nops != 1) { if (p1) diag(A, 0, h->col, h->len, "Expected: .org address"); return; }
        if (!eval(A, &s->ops[0], &v, !p1)) return;
        if (v < 0 || v >= Z8_RESERVED_BASE) { if (p1) diag(A, 0, s->ops[0].col, s->ops[0].len, ".org must be within 0x0000..0xCFFF"); return; }
        A->pc = v; A->overflowed = 0;
    } else if (is(n, ".entry")) {
        if (s->nops != 1) { if (p1) diag(A, 0, h->col, h->len, "Expected: .entry address"); return; }
        if (!p1 && ranged(A, &s->ops[0], 0, Z8_RESERVED_BASE - 1, "Entry address", &v)) A->p->entry = (uint16_t)v;
    } else if (is(n, ".equ")) {
        if (s->nops != 2 || s->ops[0].last - s->ops[0].first != 1 || A->L.tok[s->ops[0].first].type != T_IDENT) {
            if (p1) diag(A, 0, h->col, h->len, "Expected: .equ NAME, value");
            return;
        }
        do_const(A, &A->L.tok[s->ops[0].first], &s->ops[1]);
    } else if (p1) diag(A, 0, h->col, h->len, "Unknown directive '%s'", n);
}

static Z8Program *new_prog(void) {
    Z8Program *p = calloc(1, sizeof *p);
    if (!p) abort();
    p->entry = Z8_PROGRAM_BASE; p->low = 0x10000; p->high = -1;
    return p;
}

static void run_pass(Asm *A, const char *src, int pass) {
    {
        A->pass = pass;
        A->pc = Z8_PROGRAM_BASE; A->line = 0; A->overflowed = A->progress = 0;
        const char *c = src;
        for (;;) {
            const char *e = strchr(c, '\n');
            int len = e ? (int)(e - c) : (int)strlen(c);
            A->line++;
            if (!z8_lex_line(c, len, &A->L)) {
                const Z8Token *t = &A->L.tok[A->L.count - 1];
                if (A->pass == 1) diag(A, 0, t->col, t->len, "%s", t->text);
            } else if (!z8_parse_line(&A->L, &A->st)) {
                if (A->pass == 1) diag(A, 0, A->st.err_col, A->st.err_len, "%s", A->st.err);
            } else {
                if (A->st.label && A->pass == 1) define(A, A->st.label, A->pc, 0);
                if (A->st.kind == ST_INSN) { if (pass) do_insn(A); }
                else if (A->st.kind == ST_DIRECTIVE) do_dir(A);
                else if (A->st.kind == ST_ASSIGN) do_const(A, A->st.head, &A->st.ops[0]);
            }
            if (!e) break;
            c = e + 1;
        }
    }
}

Z8Program *z8_assemble(const char *src) {
    Asm *A = calloc(1, sizeof *A);
    if (!A) abort();
    Z8Program *p = A->p = new_prog();
    run_pass(A, src, 1);
    int pending = 0;
    for (int i = 0; i < p->nsyms; i++) pending |= p->syms[i].pending;
    for (int round = 0; pending && round < 64; round++) {
        run_pass(A, src, 0);
        if (!A->progress) break;
    }
    run_pass(A, src, 2);
    p->source_lines = A->line;
    if (!p->errors && !p->insn_count) { A->line = 1; diag(A, 1, 1, 1, "Program contains no instructions"); }
    /* stable sort diagnostics by line */
    for (int i = 1; i < p->ndiags; i++) {
        Z8Diag d = p->diags[i]; int j = i - 1;
        while (j >= 0 && p->diags[j].line > d.line) { p->diags[j + 1] = p->diags[j]; j--; }
        p->diags[j + 1] = d;
    }
    free(A);
    return p;
}

Z8Program *z8_program_from_binary(const uint8_t *data, int len, uint16_t base, uint16_t entry) {
    if (len <= 0 || base + len > Z8_RESERVED_BASE || entry >= Z8_RESERVED_BASE) return NULL;
    Z8Program *p = new_prog();
    memcpy(p->image + base, data, (size_t)len);
    p->low = base; p->high = base + len - 1; p->entry = entry;
    for (int a = base; a <= p->high;) {
        Z8Insn in;
        const Z8InsnDef *d = z8_isa_lookup(p->image[a]);
        if (d && a + d->length - 1 <= p->high && z8_decode(p->image + a, (uint16_t)a, &in) == DEC_OK &&
            (d->form != F_RPORT || z8_io_valid(in.imm))) {
            for (int i = 0; i < d->length; i++) p->map[a + i] = i ? MAP_CODE : MAP_CODE_START;
            p->code_bytes += d->length; p->insn_count++; a += d->length;
        } else { p->map[a++] = MAP_DATA; p->data_bytes++; }
    }
    return p;
}

void z8_program_free(Z8Program *p) {
    if (!p) return;
    free(p->syms); free(p->diags); free(p->lines); free(p);
}

int z8_line_for_addr(const Z8Program *p, uint16_t addr) {
    if (!p) return 0;
    for (int i = 0; i < p->nlines; i++)
        if (addr >= p->lines[i].addr && addr < p->lines[i].addr + p->lines[i].len) return p->lines[i].line;
    return 0;
}

const Z8Listing *z8_listing_for_line(const Z8Program *p, int line) {
    if (!p) return NULL;
    int lo = 0, hi = p->nlines - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (p->lines[mid].line == line) return &p->lines[mid];
        if (p->lines[mid].line < line) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

int z8_code_addr_for_line(const Z8Program *p, int line, int *actual) {
    if (!p) return -1;
    for (int i = 0; i < p->nlines; i++)
        if (p->lines[i].line >= line && p->lines[i].is_code) {
            if (actual) *actual = p->lines[i].line;
            return p->lines[i].addr;
        }
    return -1;
}
