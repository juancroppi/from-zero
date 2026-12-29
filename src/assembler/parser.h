#ifndef Z8_PARSER_H
#define Z8_PARSER_H
#include "lexer.h"

typedef enum { OPD_EXPR, OPD_REG, OPD_MEM, OPD_MEMX, OPD_STR } Z8OpdKind;

typedef struct {
    Z8OpdKind kind;
    int reg;          /* register or index register */
    int first, last;  /* token range [first, last) of the expression */
    int col, len;
} Z8Operand;

typedef enum { ST_EMPTY, ST_INSN, ST_DIRECTIVE, ST_ASSIGN } Z8StmtKind;

#define Z8_MAX_OPERANDS 48

typedef struct {
    const Z8Token *label;
    const Z8Token *head;
    Z8StmtKind kind;
    Z8Operand ops[Z8_MAX_OPERANDS];
    int nops;
    int err_col, err_len;
    char err[128];
} Z8Stmt;

int z8_parse_line(const Z8Line *L, Z8Stmt *st);

typedef int (*Z8Resolve)(void *ctx, const char *name, long *value);

typedef struct {
    const Z8Line *line;
    int pos, end;
    long here;
    Z8Resolve resolve;
    void *ctx;
    int failed;
    int err_col, err_len;
    char err[128];
} Z8Eval;

/* Evaluate tokens [first,last). Returns 0 on failure with details in ev. */
int z8_eval(Z8Eval *ev, int first, int last, long *out);
#endif
