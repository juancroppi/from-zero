#ifndef Z8_LIBRARY_H
#define Z8_LIBRARY_H

typedef struct { const char *id; const char *group; const char *text; const char *text_es; } Z8EmbeddedExample;
extern const Z8EmbeddedExample z8_embedded[];
extern const int z8_embedded_count;

typedef struct {
    const char *id, *group;
    char name[64], level[24], desc[400], expect[400], concepts[200];
    char goal[200]; /* challenge: expected terminal output (with \n escapes decoded) */
    int speed;      /* suggested speed index or -1 */
    char *source;   /* source without metadata header */
} Z8Example;

int z8_library_count(void);
/* Swaps every entry in place to the given language; pointers to entries stay valid. */
void z8_library_set_lang(int lang);
const Z8Example *z8_library_get(int i);
const Z8Example *z8_library_find(const char *id);
void z8_example_parse(const char *text, Z8Example *e);
/* 1 if terminal output satisfies the challenge goal. */
int z8_example_goal_met(const Z8Example *e, const char *output);
#endif
