#include "lexer.h"
#include "i18n/i18n.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

int z8_stricmp(const char *a, const char *b) {
    for (;; a++, b++) {
        int x = toupper((unsigned char)*a), y = toupper((unsigned char)*b);
        if (x != y || !x) return x - y;
    }
}

static int id_start(int c) { return isalpha(c) || c == '_'; }
static int id_char(int c) { return isalnum(c) || c == '_' || c == '.'; }

static int digit_val(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = toupper(c);
    return (c >= 'A' && c <= 'F') ? c - 'A' + 10 : 99;
}

static int escape(int c) {
    switch (c) {
    case 'n': return '\n'; case 'r': return '\r'; case 't': return '\t';
    case '0': return 0; case 'e': return 27; case 'b': return 8;
    case '\\': case '\'': case '"': return c;
    }
    return -1;
}

static int err(Z8Line *L, int col, int len, const char *msg) {
    Z8Token *t = &L->tok[L->count < Z8_MAX_TOKENS - 1 ? L->count++ : Z8_MAX_TOKENS - 1];
    t->type = T_ERROR; t->col = col + 1; t->len = len > 0 ? len : 1; t->value = 0;
    snprintf(t->text, sizeof t->text, "%s", TR(msg));
    t->text_len = (int)strlen(t->text);
    return 0;
}

static int number(const char *s, int len, int i, int base, int start, Z8Token *t, Z8Line *L, int *end) {
    long v = 0; int digits = 0;
    while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '_')) {
        if (s[i] == '_') {
            if (!digits || i + 1 >= len || digit_val((unsigned char)s[i + 1]) >= base)
                return err(L, i, 1, "'_' may only separate digits");
        } else {
            int d = digit_val((unsigned char)s[i]);
            if (d >= base) {
                char msg[96];
                snprintf(msg, sizeof msg, TR("Invalid digit '%c' in %s number"), s[i], base == 16 ? "hexadecimal" : base == 2 ? TR("binary") : "decimal");
                return err(L, i, 1, msg);
            }
            v = v * base + d; digits++;
            if (v > 0xFFFFF) return err(L, start, i - start + 1, "Number is too large");
        }
        i++;
    }
    if (!digits) return err(L, start, i - start, "Expected digits in number");
    t->type = T_NUMBER; t->value = v; *end = i;
    return 1;
}

int z8_lex_line(const char *s, int len, Z8Line *L) {
    int i = 0;
    L->count = 0; L->comment_col = 0;
    while (i < len) {
        unsigned char c = (unsigned char)s[i];
        if (c == ' ' || c == '\t' || c == '\r') { i++; continue; }
        if (c == ';') { L->comment_col = i + 1; break; }
        if (L->count >= Z8_MAX_TOKENS - 2) return err(L, i, 1, "Line has too many tokens");
        Z8Token *t = &L->tok[L->count];
        int st = i;
        t->col = i + 1; t->value = 0; t->text[0] = 0; t->text_len = 0;
        if (id_start(c) || (c == '.' && i + 1 < len && id_start((unsigned char)s[i + 1]))) {
            t->type = c == '.' ? T_DIRECTIVE : T_IDENT;
            i++;
            while (i < len && id_char((unsigned char)s[i])) i++;
            if (i - st > 63) return err(L, st, i - st, "Identifier is longer than 63 characters");
            memcpy(t->text, s + st, i - st); t->text[i - st] = 0; t->text_len = i - st;
        } else if (isdigit(c)) {
            int base = 10;
            if (c == '0' && i + 1 < len && (s[i + 1] == 'x' || s[i + 1] == 'X')) { base = 16; i += 2; }
            else if (c == '0' && i + 1 < len && (s[i + 1] == 'b' || s[i + 1] == 'B')) { base = 2; i += 2; }
            if (!number(s, len, i, base, st, t, L, &i)) return 0;
        } else if (c == '$') {
            if (i + 1 < len && digit_val((unsigned char)s[i + 1]) < 16) {
                if (!number(s, len, i + 1, 16, st, t, L, &i)) return 0;
            } else { t->type = T_HERE; i++; }
        } else if (c == '\'') {
            int v;
            i++;
            if (i >= len) return err(L, st, 1, "Unterminated character literal");
            v = (unsigned char)s[i++];
            if (v == '\\') {
                v = i < len ? escape((unsigned char)s[i++]) : -1;
                if (v < 0) return err(L, st, i - st, "Unknown escape sequence");
            }
            if (i >= len || s[i] != '\'') return err(L, st, i - st, "Character literal must hold exactly one character");
            i++;
            t->type = T_NUMBER; t->value = v;
        } else if (c == '"') {
            i++;
            for (;;) {
                if (i >= len) return err(L, st, i - st, "Unterminated string");
                int v = (unsigned char)s[i++];
                if (v == '"') break;
                if (v == '\\') {
                    v = i < len ? escape((unsigned char)s[i++]) : -1;
                    if (v < 0) return err(L, i - 1, 2, "Unknown escape sequence");
                }
                if (t->text_len >= 250) return err(L, st, i - st, "String is too long");
                t->text[t->text_len++] = (char)v;
            }
            t->text[t->text_len] = 0;
            t->type = T_STRING;
        } else {
            i++;
            switch (c) {
            case ',': t->type = T_COMMA; break;
            case ':': t->type = T_COLON; break;
            case '[': t->type = T_LBRACK; break;
            case ']': t->type = T_RBRACK; break;
            case '(': t->type = T_LPAREN; break;
            case ')': t->type = T_RPAREN; break;
            case '=': t->type = T_ASSIGN; break;
            case '<': case '>':
                if (i < len && s[i] == c) { i++; t->type = T_OP; t->value = c == '<' ? OPX_SHL : OPX_SHR; break; }
                return err(L, st, 1, "Use << or >> to shift, or lo()/hi() to split an address");
            case '+': case '-': case '*': case '/': case '%': case '&': case '|': case '^': case '~':
                t->type = T_OP; t->value = c; break;
            default: {
                char msg[48];
                snprintf(msg, sizeof msg, TR("Unexpected character '%c'"), c >= 32 && c < 127 ? c : '?');
                return err(L, st, 1, msg);
            }
            }
        }
        t->len = i - st;
        L->count++;
    }
    Z8Token *e = &L->tok[L->count];
    e->type = T_END; e->col = (L->comment_col ? L->comment_col : len + 1); e->len = 1; e->text[0] = 0; e->text_len = 0; e->value = 0;
    return 1;
}
