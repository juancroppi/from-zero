#include "i18n/i18n.h"
#include "challenge.h"
#include "debugger/debugger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_IN 7
#define CASES 6

typedef struct {
    const char *id;
    const char *input; /* label holding the input bytes, or NULL to inject register A */
    int len;
    uint8_t in[CASES][MAX_IN];
} Spec;

/* The first case is always the visible one. */
static const Spec specs[] = {
    {"c1_double", NULL, 1, {{21}, {0}, {1}, {50}, {77}, {127}}},
    {"c2_countdown", NULL, 1, {{5}, {1}, {3}, {8}, {12}, {20}}},
    {"c3_count_bits", "value", 1, {{0xB7}, {0x00}, {0x01}, {0x80}, {0x5A}, {0xFF}}},
    {"c4_sum_evens", "nums", 7, {
        {3, 8, 15, 22, 7, 30, 11}, {1, 3, 5, 7, 9, 11, 13}, {2, 4, 6, 8, 10, 12, 14},
        {0, 200, 1, 0, 0, 0, 40}, {9, 9, 9, 9, 9, 9, 100}, {130, 31, 17, 64, 5, 2, 255}}},
};

static void expected(int which, const uint8_t *in, const char *liftoff, char *o, size_t n) {
    int v = 0;
    switch (which) {
    case 0: v = in[0] * 2; break;
    case 1: {
        size_t k = 0;
        for (int i = in[0]; i > 0; i--) k += (size_t)snprintf(o + k, n - k, "%d\n", i);
        snprintf(o + k, n - k, "%s", liftoff);
        return;
    }
    case 2: for (int i = 0; i < 8; i++) v += in[0] >> i & 1; break;
    default: for (int i = 0; i < MAX_IN; i++) if (!(in[i] & 1)) v += in[i];
    }
    snprintf(o, n, "%d", v);
}

static void describe(const Spec *s, const uint8_t *in, char *o, size_t n) {
    if (!s->input) snprintf(o, n, "A=%d", in[0]);
    else if (s->len == 1) snprintf(o, n, "%s=0x%02X", s->input, in[0]);
    else snprintf(o, n, "%s=[%d %d %d %d %d %d %d]", s->input, in[0], in[1], in[2], in[3], in[4], in[5], in[6]);
}

static void show(const char *s, char *o, size_t n) {
    size_t k = 0, len = strlen(s);
    while (len && (s[len - 1] == '\n' || s[len - 1] == ' ')) len--;
    if (!len) { snprintf(o, n, "%s", TR("(nothing)")); return; }
    for (size_t i = 0; i < len; i++) {
        if (k + 5 >= n) { strcpy(o + k, "..."); return; }
        if (s[i] == '\n') { o[k++] = '\\'; o[k++] = 'n'; } else o[k++] = s[i];
    }
    o[k] = 0;
}

static int same(const char *a, const char *b) {
    size_t n = strlen(b);
    while (n && (b[n - 1] == '\n' || b[n - 1] == ' ')) n--;
    return strlen(a) == n && !memcmp(a, b, n);
}

/* Register input is delivered right after the first write to A, before any output. */
static Z8ExecState run_case(Z8Debugger *d, int inject, int *injected, int *used_mul) {
    Z8Machine *m = &d->m;
    *injected = inject < 0;
    *used_mul = 0;
    z8_exec_run(&d->ex);
    for (int i = 0; i < Z8_CHALLENGE_BUDGET; i++) {
        z8_exec_slice(&d->ex, 1, 0);
        if (m->has_last && m->last.insn.def && m->last.insn.def->op == OP_MUL) *used_mul = 1;
        if (!*injected && m->has_last && (m->last.regs_written & 1) && !m->io.term_total) {
            m->regs.r[0] = (uint8_t)inject;
            *injected = 1;
        }
        if (d->ex.state != EX_RUNNING) return d->ex.state;
    }
    d->ex.state = EX_PAUSED; d->ex.reason = STOP_BUDGET;
    return EX_PAUSED;
}

int z8_challenge_check(const Z8Example *e, const Z8Program *p, Z8ChallengeResult *o) {
    memset(o, 0, sizeof *o);
    int which = -1;
    for (int i = 0; e && i < (int)(sizeof specs / sizeof *specs); i++) if (!strcmp(specs[i].id, e->id)) which = i;
    if (which < 0 || !p) { snprintf(o->summary, sizeof o->summary, "%s", TR("This program has no challenge checks.")); return 0; }
    const Spec *s = &specs[which];
    o->cases = CASES;
    if (!p->insn_count) {
        snprintf(o->summary, sizeof o->summary, "%s", TR("Your solution has no instructions."));
        snprintf(o->detail, sizeof o->detail, "%s", TR("Write some code, print the result and finish with HLT."));
        return 0;
    }
    int addr = 0;
    if (s->input) {
        const Z8Symbol *y = z8_find_symbol(p, s->input);
        int ok = y && !y->is_const && y->value >= 0 && y->value + s->len <= Z8_RESERVED_BASE;
        for (int i = 0; ok && i < s->len; i++) ok = p->map[y->value + i] == MAP_DATA;
        if (!ok) {
            snprintf(o->summary, sizeof o->summary, TR("Keep the input data labelled '%s'."), s->input);
            snprintf(o->detail, sizeof o->detail, TR("The checker stores test inputs in %d byte%s at '%s: .db ...'."),
                     s->len, s->len > 1 ? "s" : "", s->input);
            return 0;
        }
        addr = (int)y->value;
    }

    Z8Debugger *d = z8_dbg_new();
    d->prog = (Z8Program *)p; /* borrowed; detached before freeing */
    d->ex.on_step = NULL;
    for (int c = 0; c < CASES; c++) {
        z8_dbg_reset(d);
        if (s->input) memcpy(d->m.mem.data + addr, s->in[c], (size_t)s->len);
        int injected, mul;
        Z8ExecState st = run_case(d, s->input ? -1 : s->in[c][0], &injected, &mul);
        char in[64], want[256], w[64], g[64];
        describe(s, s->in[c], in, sizeof in);
        expected(which, s->in[c], TR("Liftoff!"), want, sizeof want);
        if (which == 1 && !same(want, d->m.io.term)) {
            /* A solution written in either language stays valid in the other. */
            char alt[256];
            expected(which, s->in[c], z8_lang() == Z8_LANG_ES ? "Liftoff!" : z8_tr_lookup("Liftoff!"), alt, sizeof alt);
            if (same(alt, d->m.io.term)) memcpy(want, alt, sizeof want);
        }
        const char *kind = c ? TR("Hidden test") : TR("Test");
        if (which == 0 && mul) {
            snprintf(o->summary, sizeof o->summary, "%s", TR("This challenge asks you to double A without using MUL."));
            snprintf(o->detail, sizeof o->detail, "%s", TR("Hint: adding a number to itself or shifting left also doubles it."));
        } else if (st == EX_FAULT) {
            int line = z8_line_for_addr(p, d->m.fault_addr);
            snprintf(o->summary, sizeof o->summary, TR("%s %s: %s on line %d."), kind, in, z8_fault_name(d->m.fault), line);
            snprintf(o->detail, sizeof o->detail, "%s", d->m.fault_msg);
        } else if (st == EX_INPUT) {
            snprintf(o->summary, sizeof o->summary, TR("%s %s: your program waits for keyboard input."), kind, in);
            snprintf(o->detail, sizeof o->detail, "%s", TR("Challenges supply their own input. Remove INPUT."));
        } else if (st != EX_HALTED && d->ex.reason == STOP_BRK) {
            snprintf(o->summary, sizeof o->summary, TR("%s %s: stopped at a BRK instruction."), kind, in);
            snprintf(o->detail, sizeof o->detail, "%s", TR("Remove BRK so the program can run to HLT."));
        } else if (st != EX_HALTED) {
            snprintf(o->summary, sizeof o->summary, TR("%s %s: did not finish within %d instructions."), kind, in, Z8_CHALLENGE_BUDGET);
            snprintf(o->detail, sizeof o->detail, "%s", TR("Check that every loop ends for this input and that execution reaches HLT."));
        } else if (!injected) {
            snprintf(o->summary, sizeof o->summary, "%s", TR("Keep the instruction that loads the input into A."));
            snprintf(o->detail, sizeof o->detail, "%s", TR("The checker replaces that first value of A with test inputs."));
        } else if (!same(want, d->m.io.term)) {
            show(want, w, sizeof w); show(d->m.io.term, g, sizeof g);
            snprintf(o->summary, sizeof o->summary, TR("%s %s: expected %s, got %s"), kind, in, w, g);
            snprintf(o->detail, sizeof o->detail, "%s", c ? TR("Your code works for the example but not for every input. Compute the answer from the input.")
                                                    : TR("Step through your code with F11 and watch the registers."));
        } else { o->cases_passed++; continue; }
        break;
    }
    d->prog = NULL;
    z8_dbg_free(d);
    o->passed = o->cases_passed == CASES;
    if (o->passed) snprintf(o->summary, sizeof o->summary, TR("Challenge solved: %s (%d/%d tests passed)"), e->name, CASES, CASES);
    return o->passed;
}
