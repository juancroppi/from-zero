#ifndef Z8_LEXER_H
#define Z8_LEXER_H

typedef enum {
    T_END, T_IDENT, T_DIRECTIVE, T_NUMBER, T_STRING, T_COMMA, T_COLON, T_LBRACK, T_RBRACK,
    T_LPAREN, T_RPAREN, T_OP, T_HERE, T_ASSIGN, T_ERROR
} Z8TokType;

/* Multi-character operators. */
enum { OPX_SHL = 256, OPX_SHR = 257 };

typedef struct {
    Z8TokType type;
    int col, len;     /* 1-based column and length in the source line */
    long value;       /* number, or operator code */
    char text[256];
    int text_len;
} Z8Token;

#define Z8_MAX_TOKENS 128

typedef struct {
    Z8Token tok[Z8_MAX_TOKENS];
    int count;
    int comment_col; /* 0 if none */
} Z8Line;

/* Tokenize one line (no newline). On error the last token is T_ERROR and its text is the message. */
int z8_lex_line(const char *src, int len, Z8Line *out);
int z8_stricmp(const char *a, const char *b);
#endif
