#include "test.h"
#include "i18n/i18n.h"
#include "project/challenge.h"
#include "project/settings.h"
#include "hardware/io.h"
#include <stdlib.h>

/* Collects the printf conversions of a format string. */
static void specs(const char *s, char *o) {
    int k = 0;
    for (; *s && k < 100; s++) {
        if (*s != '%') continue;
        o[k++] = *s++;
        while (*s && strchr("-+ #0123456789.*lh", *s)) o[k++] = *s++;
        if (!*s) break;
        o[k++] = *s;
    }
    o[k] = 0;
}

static void has(const char *en) {
    if (!z8_tr_lookup(en)) printf("  missing translation: %s\n", en);
    CHECK(z8_tr_lookup(en) != NULL);
}

static void lang(int l) { z8_lang_set(l); z8_library_set_lang(l); }

static void run(const char *id) {
    const Z8Example *e = z8_library_find(id);
    CHECK(e != NULL);
    t_load(e ? e->source : "HLT");
    EQ(z8_dbg_run_sync(T, 200000), EX_HALTED);
}

static void solve(const char *word) {
    char src[200];
    snprintf(src, sizeof src, "LDI A, 5\nl: PRINT A\nPRINT nl\nDEC A\nJNZ l\nPRINT go\nHLT\nnl: .asciz \"\\n\"\ngo: .asciz \"%s\"", word);
    Z8Program *p = z8_assemble(src);
    Z8ChallengeResult r;
    CHECK(z8_challenge_check(z8_library_find("c2_countdown"), p, &r));
    z8_program_free(p);
}

void test_i18n(void) {
    EQ(z8_lang(), Z8_LANG_EN);
    Z8Settings s; z8_settings_default(&s); EQ(s.lang, Z8_LANG_ES);

    for (int i = 0; i < z8_es_count; i++) {
        char a[128], b[128];
        specs(z8_es_table[i].en, a); specs(z8_es_table[i].es, b);
        STREQ(a, b);
        CHECK(z8_tr_lookup(z8_es_table[i].en) == z8_es_table[i].es); /* no duplicates */
        for (const unsigned char *c = (const unsigned char *)z8_es_table[i].es; *c; c++)
            CHECK(*c < 0xC4); /* the renderer only has Latin-1 glyphs */
    }
    for (int i = 0; i < OP_COUNT; i++) has(z8_isa[i].behavior);
    for (int i = 0; i < CAT_COUNT; i++) has(z8_category_name((Z8Category)i));
    for (int i = 0; i < 5; i++) has(z8_flag_help(i));
    for (int i = 0; i < z8_region_count; i++) has(z8_regions[i].name);
    for (int i = 0; i < PORT_COUNT; i++) { has(z8_ports[i].on_read); has(z8_ports[i].on_write); }
    for (int i = 0; i <= EX_STOPPED; i++) has(z8_exec_state_name((Z8ExecState)i));
    for (int i = 1; i <= STOP_BUDGET; i++) has(z8_stop_reason_name((Z8StopReason)i));
    for (int i = 0; i < FAULT_COUNT; i++) has(z8_fault_name((Z8Fault)i));
    STREQ(TR("timer|off"), "off");
    STREQ(TR("not in the table"), "not in the table");
    solve("Despegue!");

    int n = z8_library_count();
    int *insns = calloc((size_t)n, sizeof *insns);
    for (int i = 0; i < n; i++) { t_load(z8_library_get(i)->source); insns[i] = T->prog->insn_count; }
    const Z8Example *first = z8_library_get(0);

    lang(Z8_LANG_ES);
    CHECK(z8_library_get(0) == first);
    STREQ(TR("timer|off"), "apagado");
    for (int i = 0; i < n; i++) {
        const Z8Example *e = z8_library_get(i);
        CHECK(z8_embedded[i].text_es != NULL);
        CHECK(e->name[0] && e->level[0] && e->desc[0] && e->expect[0] && e->concepts[0]);
        CHECK(strlen(e->desc) < sizeof e->desc - 1 && strlen(e->expect) < sizeof e->expect - 1);
        for (const unsigned char *c = (const unsigned char *)e->source; *c; c++) if (*c > 127) { CHECK(0); break; }
        t_load(e->source);
        EQ(T->prog->warnings, 0);
        EQ(T->prog->insn_count, insns[i]);
        z8_dbg_run_sync(T, 100000);
        CHECK(T->ex.state != EX_FAULT);
        if (e->goal[0]) {
            Z8ChallengeResult r;
            CHECK(!z8_challenge_check(e, T->prog, &r));
            CHECK(strstr(r.summary, "se esperaba") != NULL);
        }
    }
    free(insns);
    run("hello"); CHECK(strstr(OUTS, "Hola, Mundo!") != NULL);
    run("stack_demo"); CHECK(strstr(OUTS, "ROMA -> AMOR") != NULL);
    run("text_processor");
    CHECK(strstr(OUTS, "HOLA DESDE LA MAQUINA") && strstr(OUTS, "Vocales: 9  Palabras: 4") && strstr(OUTS, "KROD GHVGH OD PDTXLQD"));
    solve("Liftoff!"); solve("Despegue!");

    Z8Program *p = z8_assemble("FOO A");
    CHECK(p->errors && strstr(p->diags[0].msg, "desconocida"));
    z8_program_free(p);
    p = z8_assemble("LDI A, 999\nHLT");
    CHECK(p->errors && strstr(p->diags[0].msg, "Valor inmediato"));
    z8_program_free(p);
    EQ(t_run("DIV A, B"), EX_FAULT);
    CHECK(strstr(M->fault_msg, "divisor") && strstr(M->fault_msg, "cero"));
    lang(Z8_LANG_EN);
    STREQ(z8_exec_state_name(EX_READY), "READY");
}
