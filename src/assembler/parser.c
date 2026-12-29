#include "parser.h"
#include "i18n/i18n.h"
#include "core/registers.h"
#include <stdio.h>
#include <string.h>

static int perr(Z8Stmt *st, const Z8Token *t, const char *msg) {
    st->err_col = t->col; st->err_len = t->len;
    snprintf(st->err, sizeof st->err, "%s", TR(msg));
    return 0;
}

static int tok_reg(const Z8Token *t) { return t->type == T_IDENT ? z8_reg_parse(t->text) : -1; }

static int parse_operand(const Z8Line *L, Z8Stmt *st, int a, int b) {
    const Z8Token *T = L->tok;
    if (a == b) return perr(st, &T[a], "Missing operand");
    if (st->nops == Z8_MAX_OPERANDS) return perr(st, &T[a], "Too many operands");
    Z8Operand *o = &st->ops[st->nops++];
    memset(o, 0, sizeof *o);
    o->col = T[a].col; o->len = T[b - 1].col + T[b - 1].len - T[a].col;
    o->first = a; o->last = b; o->reg = -1; o->kind = OPD_EXPR;
    if (b - a == 1 && tok_reg(&T[a]) >= 0) { o->kind = OPD_REG; o->reg = tok_reg(&T[a]); return 1; }
    if (b - a == 1 && T[a].type == T_STRING) { o->kind = OPD_STR; return 1; }
    if (T[a].type == T_LBRACK) {
        if (T[b - 1].type != T_RBRACK) return perr(st, &T[a], "Expected ']' to close memory operand");
        int f = a + 1, l = b - 1;
        if (f == l) return perr(st, &T[a], "Empty memory operand");
        o->kind = OPD_MEM;
        if (l - f == 1 && tok_reg(&T[f]) >= 0) {
            o->kind = OPD_MEMX; o->reg = tok_reg(&T[f]); o->first = o->last = f;
            return 1;
        }
        if (l - f >= 3 && tok_reg(&T[l - 1]) >= 0 && T[l - 2].type == T_OP && T[l - 2].value == '+') {
            o->kind = OPD_MEMX; o->reg = tok_reg(&T[l - 1]); l -= 2;
        } else if (l - f >= 3 && tok_reg(&T[f]) >= 0 && T[f + 1].type == T_OP && T[f + 1].value == '+') {
            o->kind = OPD_MEMX; o->reg = tok_reg(&T[f]); f += 2;
        }
        o->first = f; o->last = l;
    }
    return 1;
}

int z8_parse_line(const Z8Line *L, Z8Stmt *st) {
    const Z8Token *T = L->tok;
    int i = 0;
    st->label = st->head = NULL; st->kind = ST_EMPTY; st->nops = 0; st->err[0] = 0; st->err_col = 1; st->err_len = 1;
    if (T[0].type == T_IDENT && T[1].type == T_COLON) { st->label = &T[0]; i = 2; }
    if (T[i].type == T_END) return 1;
    st->head = &T[i];
    if (T[i].type == T_IDENT && T[i + 1].type == T_ASSIGN) {
        st->kind = ST_ASSIGN;
        return parse_operand(L, st, i + 2, L->count);
    }
    if (T[i].type == T_IDENT) st->kind = ST_INSN;
    else if (T[i].type == T_DIRECTIVE) st->kind = ST_DIRECTIVE;
    else return perr(st, &T[i], "Expected an instruction, directive or label");
    i++;
    if (T[i].type == T_END) return 1;
    /* Allow ".equ NAME value" without a comma. */
    if (st->kind == ST_DIRECTIVE && !z8_stricmp(st->head->text, ".equ") && T[i].type == T_IDENT &&
        T[i + 1].type != T_COMMA && T[i + 1].type != T_END) {
        parse_operand(L, st, i, i + 1);
        i++;
    }
    int a = i;
    for (;; i++) {
        if (T[i].type == T_COMMA || T[i].type == T_END) {
            if (!parse_operand(L, st, a, i)) return 0;
            if (T[i].type == T_END) break;
            a = i + 1;
        }
    }
    return 1;
}

static long efail(Z8Eval *e, const Z8Token *t, const char *fmt, const char *arg) {
    if (!e->failed) {
        e->failed = 1; e->err_col = t->col; e->err_len = t->len;
        snprintf(e->err, sizeof e->err, TR(fmt), arg);
    }
    return 0;
}

static long expr(Z8Eval *e, int minprec);

static long primary(Z8Eval *e) {
    const Z8Token *t = &e->line->tok[e->pos];
    if (e->pos >= e->end) return efail(e, &e->line->tok[e->pos > 0 ? e->pos - 1 : 0], "Incomplete expression%s", "");
    e->pos++;
    switch (t->type) {
    case T_NUMBER: return t->value;
    case T_HERE: return e->here;
    case T_OP:
        if (t->value == '-') return -primary(e);
        if (t->value == '+') return primary(e);
        if (t->value == '~') return ~primary(e);
        return efail(e, t, "Unexpected operator in expression%s", "");
    case T_LPAREN: {
        long v = expr(e, 0);
        if (e->pos >= e->end || e->line->tok[e->pos].type != T_RPAREN) return efail(e, t, "Missing ')'%s", "");
        e->pos++;
        return v;
    }
    case T_IDENT: {
        int lo = !z8_stricmp(t->text, "lo"), hi = !z8_stricmp(t->text, "hi");
        if ((lo || hi) && e->pos < e->end && e->line->tok[e->pos].type == T_LPAREN) {
            long v = primary(e);
            return lo ? (v & 0xFF) : ((v >> 8) & 0xFF);
        }
        if (z8_reg_parse(t->text) >= 0) return efail(e, t, "Register '%s' cannot be used in an expression", t->text);
        long v = 0;
        if (!e->resolve(e->ctx, t->text, &v)) return efail(e, t, "Undefined symbol '%s'", t->text);
        return v;
    }
    default: return efail(e, t, "Expected a value%s", "");
    }
}

static int prec(long op) {
    switch (op) {
    case '|': return 1; case '^': return 2; case '&': return 3;
    case OPX_SHL: case OPX_SHR: return 4;
    case '+': case '-': return 5;
    case '*': case '/': case '%': return 6;
    }
    return 0;
}

static long expr(Z8Eval *e, int minprec) {
    long l = primary(e);
    while (!e->failed && e->pos < e->end) {
        const Z8Token *t = &e->line->tok[e->pos];
        if (t->type != T_OP || prec(t->value) <= minprec) break;
        e->pos++;
        long r = expr(e, prec(t->value));
        if (e->failed) break;
        switch (t->value) {
        case '+': l += r; break;
        case '-': l -= r; break;
        case '*': {
            long long m = (long long)l * r;
            if (m > 0xFFFFFF || m < -0xFFFFFF) return efail(e, t, "Expression result is out of range%s", "");
            l = (long)m; break;
        }
        case '/': case '%':
            if (!r) return efail(e, t, "Division by zero in expression%s", "");
            l = t->value == '/' ? l / r : l % r; break;
        case '&': l &= r; break;
        case '|': l |= r; break;
        case '^': l ^= r; break;
        case OPX_SHL: case OPX_SHR:
            if (r < 0 || r > 16) return efail(e, t, "Shift count must be 0..16%s", "");
            if (t->value == OPX_SHL) {
                long long m = (long long)l * (1LL << r);
                if (m > 0xFFFFFF || m < -0xFFFFFF) return efail(e, t, "Expression result is out of range%s", "");
                l = (long)m;
            } else l >>= r;
            break;
        }
        if (l > 0xFFFFFF || l < -0xFFFFFF) return efail(e, t, "Expression result is out of range%s", "");
    }
    return l;
}

int z8_eval(Z8Eval *e, int first, int last, long *out) {
    e->pos = first; e->end = last; e->failed = 0; e->err[0] = 0;
    if (first == last) { *out = 0; return 1; }
    *out = expr(e, 0);
    if (!e->failed && e->pos < e->end) efail(e, &e->line->tok[e->pos], "Unexpected token after expression%s", "");
    return !e->failed;
}
