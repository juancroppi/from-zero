/* Persistent user preferences and progress, stored as key=value text. */
#ifndef Z8_SETTINGS_H
#define Z8_SETTINGS_H
#include <stddef.h>

#define Z8_MAX_LESSONS 16

typedef struct {
    int theme, crt, show_side, show_bytes, cpu_animate, mem_fmt;
    int left_w, right_w, bottom_h;
    int lang;         /* 0 Spanish, 1 English */
    unsigned lessons; /* bit i set when lesson i is complete */
    char solved[512]; /* comma-separated challenge ids */
} Z8Settings;

void z8_settings_default(Z8Settings *s);
/* Unknown keys and invalid values keep their defaults. Returns the number of accepted entries. */
int z8_settings_parse(Z8Settings *s, const char *text);
void z8_settings_format(const Z8Settings *s, char *out, size_t cap);
int z8_settings_load(Z8Settings *s, const char *path); /* 0 if missing or unreadable */
int z8_settings_save(const Z8Settings *s, const char *path);
int z8_settings_solved(const Z8Settings *s, const char *id);
void z8_settings_mark_solved(Z8Settings *s, const char *id);
#endif
