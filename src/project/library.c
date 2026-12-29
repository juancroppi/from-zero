#include "library.h"
#include "project.h"
#include "i18n/i18n.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Z8Example *lib, *langs[2];
static int cur_lang = Z8_LANG_EN;

static void field(char *dst, size_t n, const char *v) {
    size_t k = strlen(dst);
    snprintf(dst + k, n - k, "%s%s", k ? " " : "", v);
}

void z8_example_parse(const char *text, Z8Example *e) {
    char *t = z8_normalize_text(text), *c = t;
    e->speed = -1;
    while (!strncmp(c, "; @", 3)) {
        char *end = strchr(c, '\n');
        if (!end) end = c + strlen(c);
        char save = *end; *end = 0;
        char *key = c + 3, *val = strchr(key, ' ');
        if (val) {
            *val++ = 0;
            if (!strcmp(key, "name")) field(e->name, sizeof e->name, val);
            else if (!strcmp(key, "level")) field(e->level, sizeof e->level, val);
            else if (!strcmp(key, "desc")) field(e->desc, sizeof e->desc, val);
            else if (!strcmp(key, "expect")) field(e->expect, sizeof e->expect, val);
            else if (!strcmp(key, "concepts")) field(e->concepts, sizeof e->concepts, val);
            else if (!strcmp(key, "speed")) e->speed = atoi(val);
            else if (!strcmp(key, "goal")) {
                size_t k = 0;
                for (; *val && k < sizeof e->goal - 1; val++) {
                    if (val[0] == '\\' && val[1] == 'n') { e->goal[k++] = '\n'; val++; }
                    else e->goal[k++] = *val;
                }
                e->goal[k] = 0;
            }
        }
        *end = save;
        c = save ? end + 1 : end;
    }
    while (*c == '\n') c++;
    e->source = z8_normalize_text(c);
    free(t);
}

static void init(void) {
    if (lib) return;
    lib = calloc((size_t)z8_embedded_count + 1, sizeof *lib);
    langs[Z8_LANG_EN] = calloc((size_t)z8_embedded_count + 1, sizeof *lib);
    langs[Z8_LANG_ES] = calloc((size_t)z8_embedded_count + 1, sizeof *lib);
    if (!lib || !langs[0] || !langs[1]) abort();
    for (int i = 0; i < z8_embedded_count; i++) {
        const Z8EmbeddedExample *x = &z8_embedded[i];
        Z8Example *en = &langs[Z8_LANG_EN][i], *es = &langs[Z8_LANG_ES][i];
        en->id = x->id; en->group = x->group;
        z8_example_parse(x->text, en);
        if (x->text_es) { es->id = x->id; es->group = x->group; z8_example_parse(x->text_es, es); }
        else *es = *en;
    }
    memcpy(lib, langs[cur_lang], (size_t)z8_embedded_count * sizeof *lib);
}

void z8_library_set_lang(int lang) {
    lang = lang == Z8_LANG_ES ? Z8_LANG_ES : Z8_LANG_EN;
    init();
    if (lang == cur_lang) return;
    cur_lang = lang;
    memcpy(lib, langs[lang], (size_t)z8_embedded_count * sizeof *lib);
}

int z8_library_count(void) { return z8_embedded_count; }
const Z8Example *z8_library_get(int i) { init(); return (i >= 0 && i < z8_embedded_count) ? &lib[i] : NULL; }
const Z8Example *z8_library_find(const char *id) {
    init();
    for (int i = 0; i < z8_embedded_count; i++) if (!strcmp(lib[i].id, id)) return &lib[i];
    return NULL;
}

static size_t trimmed(const char *s) {
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == ' ')) n--;
    return n;
}

int z8_example_goal_met(const Z8Example *e, const char *out) {
    if (!e || !e->goal[0]) return 0;
    size_t a = trimmed(e->goal), b = trimmed(out);
    return a == b && !memcmp(e->goal, out, a);
}
