#ifndef FZ_EDITOR_H
#define FZ_EDITOR_H
#include "renderer.h"
#include "assembler/assembler.h"

#define ED_MAX_BREAKS 128

void ed_set_text(const char *s);
void ed_free(void);
const char *ed_text(void);
int ed_version(void);
int ed_line_count(void);
int ed_cursor_line(void); /* 1-based */
int ed_cursor_col(void);
void ed_goto(int line, int col);
void ed_reveal(int line);
void ed_insert(const char *s);
/* Word under the cursor. */
void ed_word_at_cursor(char *out, int cap);
/* Mnemonic on the cursor line. */
void ed_mnemonic_at_cursor(char *out, int cap);

extern int ed_breaks[ED_MAX_BREAKS];
extern int ed_nbreaks;
extern int ed_breaks_changed;
void ed_toggle_break(int line);
int ed_has_break(int line);

typedef struct {
    const Z8Program *prog;  /* listing and diagnostics, may be NULL */
    int show_bytes;
    int exec_line;          /* 0 = none */
    int fault_line;
} EdView;
void ed_draw(Rect r, const EdView *v);
#endif
