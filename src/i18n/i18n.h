/* User-interface language. English text doubles as the lookup key.
 * The core library starts in English; the application selects Spanish by default. */
#ifndef Z8_I18N_H
#define Z8_I18N_H

enum { Z8_LANG_ES = 0, Z8_LANG_EN = 1 };

void z8_lang_set(int lang);
int z8_lang(void);

/* Returns the translation of `en` for the current language, or `en` itself.
 * A key written "context|text" selects a context-specific translation and shows `text` in English. */
const char *z8_tr(const char *en);
#define TR(s) z8_tr(s)

/* Picks between two texts kept side by side (long passages). */
#define TR2(en, es) (z8_lang() == Z8_LANG_ES ? (es) : (en))

typedef struct { const char *en, *es; } Z8Translation;
extern const Z8Translation z8_es_table[];
extern const int z8_es_count;
/* Spanish text for `en`, or NULL when the table has no entry. */
const char *z8_tr_lookup(const char *en);
#endif
