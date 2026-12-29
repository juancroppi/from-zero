/* Headless UI tests: drives the real interface with synthetic input and a stub platform layer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include "ui/application.h"
#include "ui/main_window.h"
#include "platform/windows/win32_platform.h"

void *fz_hwnd;
static char dir[512], dlg_path[600], clip[4096], last_error[256];
static int confirm_answer = 0, errors;
static double fake_time;

double plat_time(void) { return fake_time += 0.0005; }
void plat_clipboard_set(const char *s, int n) { snprintf(clip, sizeof clip, "%.*s", n, s); }
char *plat_clipboard_get(void) { return _strdup(clip); }
int plat_file_dialog(DlgKind k, const char *i, char *o, int cap) { (void)k; (void)i;  if (!dlg_path[0]) return 0; snprintf(o, (size_t)cap, "%s", dlg_path); return 1; }
int plat_confirm_save(const char *n) { (void)n; return confirm_answer; }
void plat_error(const char *m) { errors++; snprintf(last_error, sizeof last_error, "%s", m); }
void plat_set_title(const char *t) { (void)t; }
void plat_quit(void) {}
void plat_projects_dir(char *o, int cap) { snprintf(o, (size_t)cap, "%s", dir); }
int plat_list_files(const char *d, char names[][260], int max) { (void)d; (void)max; strcpy(names[0], "t.fzproj"); return 1; }
static int folders;
void plat_open_folder(const char *d) { (void)d; folders++; }
void plat_settings_path(char *o, int cap) { snprintf(o, (size_t)cap, "%s\\settings.ini", dir); }

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

typedef struct { Rect r; char label[64]; int en; } W;
static W ws[256]; static int nw;
static void observe(Rect r, const char *l, int en) {
    if (nw < 256) { ws[nw].r = r; snprintf(ws[nw].label, 64, "%s", l); ws[nw++].en = en; }
}
static void frame(void) { nw = 0; ui.now += 0.05; ui.dt = 0.05; app_tick(0.05); main_window_frame(); }
static W *find(const char *l) { for (int i = nw - 1; i >= 0; i--) if (!strncmp(ws[i].label, l, strlen(l)) && (ws[i].label[strlen(l)] == 0 || l[strlen(l)-1] == ' ' )) return &ws[i]; return NULL; }
static void click_at(int x, int y) { ui.mx = x; ui.my = y; ui.down = ui.pressed = 1; frame(); ui.down = 0; ui.released = 1; frame(); }
static int click(const char *l) {
    frame(); W *w = find(l);
    if (!w) { fails++; printf("  FAIL: no widget '%s'\n", l); return 0; }
    click_at(w->r.x + w->r.w / 2, w->r.y + w->r.h / 2); return 1;
}
static void key(int k, int c, int s) { ui.key = k; ui.ctrl = c; ui.shift = s; frame(); ui.ctrl = ui.shift = 0; }
static void type(const char *s) { while (*s) { ui.nchars = 0; while (*s && ui.nchars < 60) ui.chars[ui.nchars++] = *s++; frame(); } }
static void settle(void) { for (int i = 0; i < 400 && DBG->ex.state == EX_RUNNING; i++) frame(); frame(); }
static void load(const char *id) { for (int i = 0; i < z8_library_count(); i++) if (!strcmp(z8_library_get(i)->id, id)) { app.dirty = 0; app_load_example(i); frame(); return; } }
static void source(const char *s) { ed_set_text(s); app.seen_version = ed_version(); app_assemble(); ui.focus = FOCUS_EDITOR; frame(); }
static void set_dlg(const char *n) { snprintf(dlg_path, sizeof dlg_path, "%s\\%s", dir, n); }
#define ST (DBG->ex.state)

static unsigned rng = 12345;
static int rnd(int n) { rng = rng * 1103515245u + 12345u; return (int)((rng >> 8) % (unsigned)n); }

static void fuzz(int n) {
    static const int keys[] = {K_BACK, K_TAB, K_ENTER, K_ESC, K_PGUP, K_PGDN, K_END, K_HOME, K_LEFT, K_UP, K_RIGHT, K_DOWN, K_DEL, K_F1, K_F5, K_F7, K_F9, K_F10, K_F11};
    const char *ctrl = "ACVXYZDGB1234567R";
    dlg_path[0] = 0;
    for (int i = 0; i < n; i++) {
        int a = rnd(10);
        if (a < 3) click_at(rnd(g_w), rnd(g_h));
        else if (a == 3) { ui.mx = rnd(g_w); ui.my = rnd(g_h); ui.down = ui.pressed = 1; frame(); ui.mx = rnd(g_w + 200) - 100; ui.my = rnd(g_h + 200) - 100; frame(); ui.down = 0; ui.released = 1; frame(); }
        else if (a == 4) { ui.mx = rnd(g_w); ui.my = rnd(g_h); ui.wheel = rnd(7) - 3; frame(); }
        else if (a < 7) key(keys[rnd(19)], rnd(5) == 0, rnd(2));
        else if (a == 7) key(rnd(8) ? ctrl[rnd(17)] : 0xBF, 1, 0);
        else if (a == 8) { char s[2] = {"A1F ,;[]\"'"[rnd(10)], 0}; type(s); }
        else { ui.mx = rnd(g_w); ui.my = rnd(g_h); ui.down = ui.pressed = ui.dbl = 1; frame(); ui.down = 0; ui.released = 1; frame(); }
        if (i % 300 == 299) { load(z8_library_get(rnd(z8_library_count()))->id); app.view = rnd(VIEW_COUNT); }
    }
    app.left_w = 230; app.right_w = 290; app.bottom_h = 230; app.show_side = app.show_bytes = 1; app.menu_open = 0; app.tour = -1;
    app.mem_fmt = 0; app.mem_follow = 0; app.speed = 6; app.isa_query[0] = 0;
}

/* Move keyboard focus to a labelled widget. */
static int tab_to(const char *l) {
    frame();
    for (int i = 0; i < 200; i++) {
        key(K_TAB, ui.focus == FOCUS_EDITOR, 0);
        frame();
        W *w = find(l); Rect f = ui_nav_rect();
        if (w && f.w && f.x == w->r.x && f.y == w->r.y) return 1;
    }
    fails++; printf("  FAIL: cannot tab to '%s'\n", l); return 0;
}

static void release_features(void) {
    load("addition");
    app.speed = 0; key(K_F8, 0, 0); CHECK(ST == EX_RUNNING); key(K_F6, 0, 0); CHECK(ST == EX_PAUSED);
    key(K_F8, 0, 0); CHECK(ST == EX_RUNNING); key(K_F8, 0, 0); CHECK(ST == EX_PAUSED); app.speed = 6;
    set_dlg("t.fzproj"); key('S', 1, 0); set_dlg("u\xC3\xB1.z8asm"); key('S', 1, 1); CHECK(!strcmp(app.name, "u\xC3\xB1"));
    int e0 = errors; set_dlg("t.fzproj"); key('E', 1, 0); CHECK(errors == e0 + 1); dlg_path[0] = 0;
    click("FILES"); click("OPEN FOLDER"); CHECK(folders == 1); click("LIBRARY");

    /* keyboard navigation */
    load("addition");
    ui.focus = FOCUS_EDITOR; ed_goto(1, 1); key(K_TAB, 0, 0); CHECK(ed_text()[0] == ' ' && ui.focus == FOCUS_EDITOR);
    key('Z', 1, 0); app_assemble(); app.dirty = 0;
    key(K_TAB, 1, 0); CHECK(ui.focus == FOCUS_NAV);
    key(K_TAB, 1, 1); CHECK(ui.focus == FOCUS_NAV);
    ui.focus = FOCUS_NONE; frame();
    key(K_TAB, 0, 0); Rect a = ui_nav_rect(); CHECK(a.w > 0);
    key(K_TAB, 0, 0); Rect b = ui_nav_rect(); CHECK(b.x != a.x);
    key(K_TAB, 0, 1); CHECK(ui_nav_rect().x == a.x);
    tab_to("STEP"); key(K_ENTER, 0, 0); CHECK(CPU->instructions == 1 && ui.focus == FOCUS_NAV);
    key(K_SPACE, 0, 0); CHECK(CPU->instructions == 2);
    tab_to("MEMORY"); key(K_ENTER, 0, 0); CHECK(app.view == VIEW_MEM);
    for (int i = 0; i < 30 && ui.focus != FOCUS_MEM; i++) key(K_TAB, 0, 0);
    CHECK(ui.focus == FOCUS_MEM);
    int sel = app.mem_sel; key(K_RIGHT, 0, 0); CHECK(app.mem_sel == sel + 1);
    key('1', 1, 0); CHECK(ui.focus == FOCUS_EDITOR);
    key('6', 1, 0); frame(); CHECK(ui.focus == FOCUS_NONE);
    key(K_PGDN, 0, 0); CHECK(app.scroll[6] > 0); key(K_PGUP, 0, 0); CHECK(app.scroll[6] == 0);
    key('1', 1, 0); CHECK(ui.focus == FOCUS_EDITOR);
    key(K_ESC, 0, 0); CHECK(ui.focus == FOCUS_NONE);
    key(K_F12, 0, 0); CHECK(app.menu_open); key(K_UP, 0, 0); key(K_UP, 0, 0); key(K_ENTER, 0, 0); CHECK(app.theme == 1);
    key(K_F12, 0, 0); CHECK(!app.menu_open);
    /* every view offers stops, and focus scrolls into view */
    for (int v = 0; v < VIEW_COUNT; v++) { app.view = v; frame(); CHECK(ui_nav_count() > 40); }
    app.view = VIEW_CODE; app.side_scroll[0] = 0; ui.focus = FOCUS_EDITOR; frame();
    ui.focus = FOCUS_NONE; key(K_TAB, 1, 0); key(K_TAB, 1, 0); key(K_TAB, 1, 0); key(K_TAB, 0, 1); frame(); frame();
    CHECK(app.side_scroll[0] > 0 && ui_nav_rect().h > 0);
    app.side_scroll[0] = 0;
    app.screen = SCR_WELCOME; ui.focus = FOCUS_NONE; frame();
    key(K_TAB, 0, 0); key(K_TAB, 0, 0); key(K_ENTER, 0, 0); CHECK(app.screen == SCR_WORK);

    /* challenge feedback */
    load("c1_double"); source("LDI A, 21\nLDI A, 42\nPRINT A\nHLT");
    click("CHECK"); CHECK(app.has_check && !app.check.passed && strstr(app.status, "Hidden test"));
    source("LDI A, 21\nl: JMP l"); click("RUN"); frame(); click("CHECK");
    CHECK(ST == EX_PAUSED && strstr(app.status, "did not finish"));

    /* persistence */
    char cfg[600]; plat_settings_path(cfg, sizeof cfg); remove(cfg);
    app_shutdown(); app_init(); app_settings_open(cfg); CHECK(app.theme == 0);
    app.theme = 2; app.crt = 1; app.left_w = 300; app.lessons_done = 5; app.solved[26] = 1;
    frame();
    app_shutdown(); app_init(); app_settings_open(cfg);
    CHECK(app.theme == 2 && !strcmp(th.name, theme_name(2)) && app.crt && app.left_w == 300 && app.lessons_done == 5 && app.solved[26]);
    app_shutdown(); app_init();
    z8_write_file(cfg, "\x01\x02junk", 6); app_settings_open(cfg); CHECK(app.theme == 0 && app.show_side);
    remove(cfg); app.settings_path[0] = 0;
    app_set_lang(Z8_LANG_EN);

    /* DPI scales */
    load("sorting");
    for (int i = 0; i < 4; i++) {
        static const float sc[] = {1.25f, 1.5f, 1.75f, 2.0f}; float s = sc[i];
        r_init(s); r_resize(S(1280), S(720));
        for (int v = 0; v < VIEW_COUNT; v++) { app.view = v; frame(); }
        W *w = find("RESET"); CHECK(w && w->r.x + w->r.w < g_w && w->r.h == S(30));
    }
    r_init(1); r_resize(1440, 900);
}

static void language(void) {
    char cfg[600]; plat_settings_path(cfg, sizeof cfg); remove(cfg);
    app_shutdown(); app_init(); app_settings_open(cfg);
    CHECK(z8_lang() == Z8_LANG_ES);
    app.screen = SCR_WELCOME; ui.focus = FOCUS_NONE;
    click("English"); CHECK(z8_lang() == Z8_LANG_EN && app.screen == SCR_WELCOME);
    frame();
    app_shutdown(); app_init(); app_settings_open(cfg); CHECK(z8_lang() == Z8_LANG_EN);
    app.screen = SCR_WELCOME;
    click("Español"); CHECK(z8_lang() == Z8_LANG_ES);

    load("hello");
    CHECK(!strcmp(app.name, "Hola Mundo") && strstr(ed_text(), "Hola, Mundo!"));
    ed_toggle_break(4); app_sync_breaks(); CHECK(DBG->nbreaks == 1);
    app.view = VIEW_INFO;
    click("ARCHIVO"); click("Idioma / Language");
    CHECK(z8_lang() == Z8_LANG_EN && app.menu_open && app.view == VIEW_INFO);
    CHECK(!strcmp(app.name, "Hello World") && strstr(ed_text(), "Hello, World!") && DBG->nbreaks == 1 && !app.dirty);
    click("Idioma / Language"); key(K_ESC, 0, 0);
    CHECK(z8_lang() == Z8_LANG_ES);
    ed_nbreaks = 0; app_sync_breaks();
    click("EJECUTAR"); settle(); CHECK(strstr(CPU->io.term, "Hola, Mundo!") != NULL);

    /* a paused run and edited code are left alone */
    click("REINICIAR"); click("PASO");
    app_set_lang(Z8_LANG_EN); CHECK(CPU->instructions == 1 && !strcmp(app.name, "Hello World"));
    app_set_lang(Z8_LANG_ES);
    app.view = VIEW_CODE; ui.focus = FOCUS_EDITOR; ed_goto(1, 1); type(";"); frame();
    app_set_lang(Z8_LANG_EN); CHECK(app.dirty && ed_text()[0] == ';');
    app_set_lang(Z8_LANG_ES);

    app.dirty = 0; app_new(); CHECK(!strcmp(app.name, "sin título") && strstr(ed_text(), "La respuesta es"));
    source("FOO\nBAR"); CHECK(strstr(app.status, "2 errores") != NULL);
    app_set_lang(Z8_LANG_EN); CHECK(strstr(app.live->diags[0].msg, "Unknown") != NULL);
    app_set_lang(Z8_LANG_ES);

    /* every view renders in Spanish, also at the minimum size */
    load("subroutines");
    for (int i = 0; i < 12; i++) app_step(0);
    for (int z = 0; z < 2; z++) {
        if (z) r_resize(1000, 640);
        for (int v = 0; v < VIEW_COUNT; v++) {
            app.view = v; app.side = v % 3; app.bottom = v % 4; frame();
            W *w = find("+"); CHECK(w && w->r.x + w->r.w + S(110) < g_w);
        }
        app.view = VIEW_CPU;
        for (int p = 0; p < 6; p++) { app.cpu_phase = p; frame(); }
        app.view = VIEW_LEARN;
        for (int p = 0; p < 9; p++) { app.learn_page = p; frame(); }
    }
    r_resize(1440, 900);
    app.side = SIDE_EXAMPLES; app.cpu_phase = -1; app.learn_page = 0;
    remove(cfg); app.settings_path[0] = 0;
    app_set_lang(Z8_LANG_EN);
}

int main(int argc, char **argv) {
    snprintf(dir, sizeof dir, "%s\\fz_ui_test", getenv("TEMP"));
    _mkdir(dir);
    r_init(1); r_resize(1440, 900); app_init(); ui.observe = observe;
    CHECK(z8_lang() == Z8_LANG_ES);
    app_set_lang(Z8_LANG_EN);

    /* boot and welcome */
    frame(); CHECK(app.screen == SCR_BOOT);
    key(K_SPACE, 0, 0); CHECK(app.screen == SCR_WELCOME);

    /* guided tour */
    key('1', 0, 0); CHECK(app.tour == 0);
    click("NEXT"); click("NEXT"); CHECK(app.tour == 2);
    click("STEP"); CHECK(app.tour == 3 && CPU->regs.r[0] == 10);
    click("STEP"); click("STEP"); CHECK(app.tour == 4);
    click("RUN"); settle(); CHECK(app.tour == 5);
    click("NEXT"); click("FINISH"); CHECK(app.tour == -1);

    /* execution controls */
    load("stack_demo");
    source("LDI A, 1\nCALL f\nCALL f\nNOP\nHLT\nf: INC B\nINC B\nRET");
    click("STEP"); CHECK(CPU->regs.r[0] == 1);
    click("OVER"); settle(); CHECK(CPU->regs.r[1] == 2 && CPU->regs.pc == 0x8006);
    click("STEP"); CHECK(CPU->call_depth == 1);
    click("OUT"); settle(); CHECK(CPU->regs.pc == 0x8009);
    click("STOP"); CHECK(ST == EX_STOPPED);
    click("RESET"); CHECK(ST == EX_READY);
    ed_goto(4, 1); key(K_F9, 0, 0); CHECK(DBG->nbreaks == 1);
    click("RUN"); settle(); CHECK(ST == EX_PAUSED && DBG->ex.reason == STOP_BREAKPOINT);
    click("-"); CHECK(app.speed == 5); click("+"); CHECK(app.speed == 6);
    click("RESET"); key(K_F11, 0, 0); key(K_F10, 0, 0); settle(); CHECK(CPU->regs.pc == 0x8006);
    key(K_F11, 0, 0); key(K_F11, 0, 1); settle(); CHECK(CPU->regs.pc == 0x8009);
    key(K_F5, 0, 1); CHECK(ST == EX_STOPPED);
    key('R', 1, 0); CHECK(ST == EX_READY);
    app.speed = 0; key(K_F5, 0, 0); CHECK(ST == EX_RUNNING); click("PAUSE"); CHECK(ST == EX_PAUSED); app.speed = 6;

    /* editor */
    ui.focus = FOCUS_EDITOR; key('A', 1, 0); type("NOP"); key(K_ENTER, 0, 0); type("HLT");
    CHECK(!strcmp(ed_text(), "NOP\nHLT") && app.dirty && app.stale);
    key('Z', 1, 0); CHECK(!strcmp(ed_text(), "NOP\n"));
    key('Y', 1, 0); CHECK(!strcmp(ed_text(), "NOP\nHLT"));
    key(0xBF, 1, 0); CHECK(!strcmp(ed_text(), "NOP\n; HLT"));
    key(0xBF, 1, 0); key('D', 1, 0); CHECK(!strcmp(ed_text(), "NOP\nHLT\nHLT"));
    key('A', 1, 0); key('X', 1, 0); CHECK(!ed_text()[0]); key('V', 1, 0); CHECK(!strcmp(ed_text(), "NOP\nHLT\nHLT"));
    key(K_BACK, 0, 0); CHECK(click("BUILD") && app.bottom == BOT_MSG && app.stale);
    key(K_END, 0, 0); type("T"); click("BUILD"); CHECK(!app.stale && app.bottom == BOT_TERM);

    /* files */
    set_dlg("t.fzproj"); ed_nbreaks = 0; ed_toggle_break(2); key('S', 1, 0); CHECK(!app.dirty);
    key('N', 1, 0); CHECK(!strcmp(app.name, "untitled"));
    key('O', 1, 0); CHECK(!strcmp(app.name, "t") && DBG->nbreaks == 1);
    set_dlg("t.z8bin"); key('E', 1, 0); key('O', 1, 0); CHECK(DBG->prog && DBG->prog->insn_count == 3);
    set_dlg("t.bin"); key('E', 1, 0); key('O', 1, 0); CHECK(DBG->prog && DBG->prog->insn_count == 3);
    set_dlg("t.lst"); key('E', 1, 0); { char *l = z8_read_file(dlg_path, NULL); CHECK(l && strstr(l, "8000")); free(l); }
    set_dlg("missing.z8asm"); key('O', 1, 0); CHECK(errors == 1);
    ui.focus = FOCUS_EDITOR; type(" "); confirm_answer = -1; key('N', 1, 0); CHECK(app.dirty && !app_can_close()); confirm_answer = 0;
    dlg_path[0] = 0;

    /* views */
    load("sorting");
    const char *tabs[] = {"CODE", "CPU", "MEMORY", "MACHINE", "HARDWARE", "INFO", "LEARN"};
    for (int i = 6; i >= 0; i--) { click(tabs[i]); CHECK(app.view == i); }
    for (int i = 6; i >= 0; i--) { key('1' + i, 1, 0); CHECK(app.view == i); }
    click("TRACE"); CHECK(app.bottom == BOT_TRACE); click("LOG"); CHECK(app.bottom == BOT_LOG);
    click("MESSAGES"); CHECK(app.bottom == BOT_MSG); click("TERMINAL"); CHECK(app.bottom == BOT_TERM);
    click("FILES"); CHECK(app.side == SIDE_FILES); click("ISA"); CHECK(app.side == SIDE_ISA);
    click("Filter instructions"); type("XOR"); click("LIBRARY"); CHECK(app.side == SIDE_EXAMPLES); app.isa_query[0] = 0;
    key('B', 1, 0); CHECK(!app.show_side); key('B', 1, 0); CHECK(app.show_side);

    /* cpu phases */
    click("CPU"); click("STEP"); click("PHASE>"); CHECK(app.cpu_phase == 0);
    for (int i = 0; i < 6 && app.cpu_phase >= 0; i++) click("PHASE>");
    CHECK(app.cpu_phase == -1); click("ANIM"); CHECK(!app.cpu_animate); click("ANIM");

    /* memory */
    key('G', 1, 0); type("1234"); key(K_ENTER, 0, 0); CHECK(app.mem_sel == 0x1234);
    key('G', 1, 0); type("\"ZERO-8\""); key(K_ENTER, 0, 0); CHECK(app.mem_sel == 0xFF00);
    key('G', 1, 0); type("arr"); key(K_ENTER, 0, 0); CHECK(app.mem_sel == z8_find_symbol(DBG->prog, "arr")->value);
    const char *f[] = {"DEC", "BIN", "ASCII", "HEX"}; int fi[] = {1, 2, 3, 0};
    for (int i = 0; i < 4; i++) { click(f[i]); CHECK(app.mem_fmt == fi[i]); }
    click("ROM"); CHECK(app.mem_sel == 0xFF00); click("VIDEO"); CHECK(app.mem_sel == 0xF000);
    click("RAM"); ui.focus = FOCUS_MEM; type("A5"); CHECK(CPU->mem.data[0] == 0xA5 && app.mem_sel == 1);
    key(K_DOWN, 0, 0); CHECK(app.mem_sel == 17);
    click("FOLLOW PC"); CHECK(app.mem_sel == CPU->regs.pc); click("FOLLOW PC");

    /* lessons */
    click("LEARN"); app.learn_page = 0;
    for (int i = 1; i < 9; i++) { click("NEXT >"); CHECK(app.learn_page == i); }
    click("TRY A PROGRAM"); CHECK(app.view == VIEW_CODE);

    /* reference */
    ed_goto(5, 6); key(K_F1, 0, 0); CHECK(app.side == SIDE_ISA && !strcmp(z8_isa[app.isa_sel].mnemonic, "CALL"));
    click("INSERT EXAMPLE"); CHECK(strstr(ed_text(), "CALL print_digit") != NULL);

    /* challenges */
    const char *ch[][2] = {{"c1_double", "SHL A"}, {"c2_countdown", "l: PRINT A\nPRINT nl\nDEC A\nJNZ l\n"},
        {"c3_count_bits", "LDI C, 8\nl: SHL A\nJNC s\nINC B\ns: LOOP l\n"},
        {"c4_sum_evens", "LDI B, 0\nLDI C, count\nl: LDM A, [nums+B]\nTEST A, 1\nJNZ s\nADD D, A\ns: INC B\nLOOP l\n"}};
    for (int i = 0; i < 4; i++) {
        load(ch[i][0]); int idx = (int)(app.example - z8_library_get(0));
        click("RUN"); settle(); CHECK(!app.solved[idx] && app.status_level == LOG_WARN);
        ed_goto(2, 1); ed_goto(ed_line_count(), 1);
        for (int l = 1; l < 10; l++) { ed_goto(l, 1); char w[32]; ed_goto(l, 7); ed_word_at_cursor(w, 32); if (!strcmp(w, "TODO")) { ed_goto(l, 1); break; } }
        ui.focus = FOCUS_EDITOR; snprintf(clip, sizeof clip, "%s\n", ch[i][1]); key('V', 1, 0);
        click("RUN"); settle(); CHECK(app.solved[idx]);
    }

    /* interactive input */
    load("calculator"); click("RUN"); settle(); CHECK(ST == EX_INPUT);
    type("6*7"); key(K_ENTER, 0, 0); settle(); CHECK(strstr(CPU->io.term, "= 42") != NULL);
    key(K_ESC, 0, 0); CHECK(ui.focus == FOCUS_EDITOR);

    /* menu */
    click("FILE"); CHECK(app.menu_open); key(K_ESC, 0, 0); CHECK(!app.menu_open);
    click("FILE"); key(K_UP, 0, 0); key(K_UP, 0, 0); key(K_ENTER, 0, 0); CHECK(app.theme == 1);
    key(K_UP, 0, 0); key(K_ENTER, 0, 0); CHECK(app.crt); app.crt = 0; app.theme = 0; theme_set(0);
    type("zz"); CHECK(!app.dirty); key(K_ESC, 0, 0);

    /* regressions from the audit */
    load("addition"); source("LDI A, 0x2A\nNOP\nHLT"); click("STEP");
    int rx = g_w - 290 + 14 + 34 + 8, ry = 48 + 12 + 22 + 46 + 22 + 12;
    click_at(rx, ry); type("7F"); key(K_ENTER, 0, 0); CHECK(CPU->regs.r[0] == 0x7F);
    click_at(rx, ry); type("1z"); key(K_ENTER, 0, 0); CHECK(CPU->regs.r[0] == 0x7F && app.status_level == LOG_WARN);
    key('G', 1, 0); type("0x40 "); key(K_ENTER, 0, 0); CHECK(app.mem_sel == 0x40);
    key('G', 1, 0); type("+5"); key(K_ENTER, 0, 0); CHECK(app.mem_sel == 0x40);
    key('G', 1, 0); type("5A 45"); key(K_ENTER, 0, 0); CHECK(app.mem_sel == 0xFF00);
    app.view = VIEW_CODE; ui.focus = FOCUS_EDITOR;
    ed_toggle_break(2); ed_goto(1, 1); key('A', 1, 0); key(K_DEL, 0, 0);
    key('Z', 1, 0); CHECK(ed_has_break(2) && DBG->nbreaks == 1);
    ed_goto(3, 4); type(" "); ed_toggle_break(3); key('Z', 1, 0); CHECK(ed_has_break(3));
    char before[96]; snprintf(before, sizeof before, "%s", app.name);
    set_dlg("no_such_dir\\x.z8asm"); key('S', 1, 1); CHECK(!strcmp(app.name, before) && app.dirty); dlg_path[0] = 0;
    app.dirty = 0; app_start_tour(); CHECK(app.tour == 0); app_new(); CHECK(app.tour == -1);
    load("c1_double"); int c1 = (int)(app.example - z8_library_get(0)); app.solved[c1] = 0;
    source("LDI A, 21\nLDI B, 2\nMUL A, B\nPRINT A\nHLT"); click("RUN"); settle(); CHECK(!app.solved[c1]);

    release_features();
    language();

    int n = argc > 1 ? atoi(argv[1]) : 1500;
    fuzz(n);
    r_resize(1000, 640); fuzz(n / 2);
    app_shutdown(); r_shutdown();
    printf("%d ui checks, %d failures\n", checks, fails);
    return fails != 0;
}
