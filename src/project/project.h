/* File formats: .z8asm (source), .fzproj (project), .z8bin and .bin (machine code). */
#ifndef Z8_PROJECT_H
#define Z8_PROJECT_H
#include <stdint.h>
#include "assembler/assembler.h"

#define Z8_MAX_SAVED_BREAKS 128

typedef struct {
    char name[96];
    char *source; /* malloc'd, LF line endings */
    int breaks[Z8_MAX_SAVED_BREAKS]; /* source lines */
    int nbreaks;
    int speed; /* -1 = unspecified */
} Z8Project;

/* Read a whole file (UTF-8 path). Returns malloc'd NUL-terminated buffer. */
char *z8_read_file(const char *path, int *len);
int z8_write_file(const char *path, const void *data, int len);
char *z8_normalize_text(const char *s);
/* Process arguments converted to UTF-8 (the CRT's argv uses the ANSI code page). */
char **z8_utf8_args(int *argc, char **argv);

void z8_project_clear(Z8Project *p);
/* .fzproj serialization */
char *z8_project_serialize(const Z8Project *p);
int z8_project_parse(const char *text, Z8Project *p, char *err, int errcap);
/* Load/save .fzproj or plain source depending on extension. */
int z8_project_load(const char *path, Z8Project *p, char *err, int errcap);
int z8_project_save(const char *path, const Z8Project *p);

/* .z8bin container. Returns malloc'd bytes. */
uint8_t *z8_bin_pack(const Z8Program *p, int *len);
Z8Program *z8_bin_unpack(const uint8_t *data, int len, char *err, int errcap);
int z8_has_ext(const char *path, const char *ext);
#endif
