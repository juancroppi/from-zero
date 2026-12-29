#include "i18n.h"
#include <stdint.h>
#include <string.h>

#define SLOTS 4096 /* power of two, well above the table size */

static int lang = Z8_LANG_EN;
static short slots[SLOTS]; /* index + 1 */
static int ready;

static uint32_t hash(const char *s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    return h;
}

void z8_lang_set(int l) { lang = l == Z8_LANG_ES ? Z8_LANG_ES : Z8_LANG_EN; }
int z8_lang(void) { return lang; }

const char *z8_tr_lookup(const char *en) {
    if (!en) return 0;
    if (!ready) {
        for (int i = 0; i < z8_es_count && i < SLOTS / 2; i++) {
            uint32_t h = hash(z8_es_table[i].en) & (SLOTS - 1);
            while (slots[h]) h = (h + 1) & (SLOTS - 1);
            slots[h] = (short)(i + 1);
        }
        ready = 1;
    }
    for (uint32_t h = hash(en) & (SLOTS - 1); slots[h]; h = (h + 1) & (SLOTS - 1))
        if (!strcmp(z8_es_table[slots[h] - 1].en, en)) return z8_es_table[slots[h] - 1].es;
    return 0;
}

const char *z8_tr(const char *en) {
    if (!en || !*en) return en;
    const char *es = z8_tr_lookup(en);
    if (!es) return en;
    if (lang == Z8_LANG_ES) return es;
    /* Context prefixes are lowercase letters followed by '|'. */
    const char *p = en;
    while (*p >= 'a' && *p <= 'z') p++;
    return (p > en && *p == '|') ? p + 1 : en;
}
