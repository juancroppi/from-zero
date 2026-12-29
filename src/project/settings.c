#include "settings.h"
#include "project.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEADER "FROMZERO-SETTINGS 1"

static const struct { const char *key; size_t off; int lo, hi, def; } keys[] = {
#define K(n, lo, hi, d) {#n, offsetof(Z8Settings, n), lo, hi, d}
    K(theme, 0, 2, 0), K(crt, 0, 1, 0), K(show_side, 0, 1, 1), K(show_bytes, 0, 1, 1),
    K(cpu_animate, 0, 1, 1), K(mem_fmt, 0, 3, 0), K(left_w, 180, 400, 230),
    K(right_w, 250, 420, 290), K(bottom_h, 100, 4000, 230), K(lang, 0, 1, 0),
};
#define NKEYS (int)(sizeof keys / sizeof *keys)
#define FIELD(s, i) (*(int *)((char *)(s) + keys[i].off))

void z8_settings_default(Z8Settings *s) {
    memset(s, 0, sizeof *s);
    for (int i = 0; i < NKEYS; i++) FIELD(s, i) = keys[i].def;
}

int z8_settings_solved(const Z8Settings *s, const char *id) {
    size_t n = strlen(id);
    for (const char *c = s->solved; *c;) {
        size_t k = strcspn(c, ",");
        if (k == n && !strncmp(c, id, n)) return 1;
        c += k + (c[k] == ',');
    }
    return 0;
}

void z8_settings_mark_solved(Z8Settings *s, const char *id) {
    size_t n = strlen(id), k = strlen(s->solved);
    if (!n || strspn(id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != n) return;
    if (z8_settings_solved(s, id) || k + n + 2 > sizeof s->solved) return;
    snprintf(s->solved + k, sizeof s->solved - k, "%s%s", k ? "," : "", id);
}

static int number(const char *v, long lo, long hi, long *out) {
    size_t n = strspn(v, "0123456789");
    if (!n || n > 6 || v[n]) return 0;
    *out = strtol(v, NULL, 10);
    return *out >= lo && *out <= hi;
}

int z8_settings_parse(Z8Settings *s, const char *t) {
    z8_settings_default(s);
    if (!t || strncmp(t, HEADER, strlen(HEADER))) return 0;
    t += strlen(HEADER);
    if (*t == '\r') t++;
    if (*t != '\n') return 0;
    int ok = 0;
    while (*t) {
        size_t n = strcspn(t, "\r\n");
        char line[600];
        if (n && n < sizeof line) {
            memcpy(line, t, n); line[n] = 0;
            char *v = strchr(line, '=');
            long x;
            if (v) {
                *v++ = 0;
                if (!strcmp(line, "lessons")) { if (number(v, 0, (1L << Z8_MAX_LESSONS) - 1, &x)) { s->lessons = (unsigned)x; ok++; } }
                else if (!strcmp(line, "solved")) {
                    for (char *c = v; c;) {
                        char *e = strchr(c, ',');
                        if (e) *e++ = 0;
                        z8_settings_mark_solved(s, c);
                        c = e;
                    }
                    ok++;
                } else for (int i = 0; i < NKEYS; i++)
                    if (!strcmp(line, keys[i].key) && number(v, keys[i].lo, keys[i].hi, &x)) { FIELD(s, i) = (int)x; ok++; }
            }
        }
        t += n;
        t += strspn(t, "\r\n");
    }
    return ok;
}

void z8_settings_format(const Z8Settings *s, char *o, size_t cap) {
    size_t k = (size_t)snprintf(o, cap, HEADER "\n");
    for (int i = 0; i < NKEYS && k < cap; i++) k += (size_t)snprintf(o + k, cap - k, "%s=%d\n", keys[i].key, FIELD(s, i));
    if (k < cap) snprintf(o + k, cap - k, "lessons=%u\nsolved=%s\n", s->lessons, s->solved);
}

int z8_settings_load(Z8Settings *s, const char *path) {
    z8_settings_default(s);
    int n;
    char *t = path && *path ? z8_read_file(path, &n) : NULL;
    if (!t) return 0;
    int ok = n <= 16384 && !memchr(t, 0, (size_t)n) && z8_settings_parse(s, t) > 0;
    free(t);
    return ok;
}

int z8_settings_save(const Z8Settings *s, const char *path) {
    char b[1024];
    z8_settings_format(s, b, sizeof b);
    return z8_write_file(path, b, (int)strlen(b));
}
