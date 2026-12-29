#include "application.h"
#include "platform/windows/win32_platform.h"
#include "assembler/lexer.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

App app;

static const char *TEMPLATE =
    "; New ZERO-8 program\n"
    "; F7 assemble, F5 run, F11 step\n\n"
    "start:\n"
    "    LDI A, 6\n"
    "    LDI B, 7\n"
    "    MUL A, B\n"
    "    PRINT msg\n"
    "    PRINT A\n"
    "    HLT\n\n"
    "msg: .asciz \"The answer is \"\n";
static const char *TEMPLATE_ES =
    "; Nuevo programa para ZERO-8\n"
    "; F7 ensamblar, F5 ejecutar, F11 paso\n\n"
    "start:\n"
    "    LDI A, 6\n"
    "    LDI B, 7\n"
    "    MUL A, B\n"
    "    PRINT msg\n"
    "    PRINT A\n"
    "    HLT\n\n"
    "msg: .asciz \"La respuesta es \"\n";
#define NEW_TEMPLATE TR2(TEMPLATE, TEMPLATE_ES)

static void set_title(void) { plat_set_title(fmt("%s%s - FROM ZERO", app.name, app.dirty ? " *" : "")); }

void app_log(int level, const char *f, ...) {
    if (app.nlog == LOG_CAP) { memmove(app.log, app.log + 1, (LOG_CAP - 1) * sizeof *app.log); app.nlog--; }
    LogLine *l = &app.log[app.nlog++];
    l->level = level;
    va_list ap; va_start(ap, f); vsnprintf(l->text, sizeof l->text, f, ap); va_end(ap);
    snprintf(app.status, sizeof app.status, "%s", l->text);
    app.status_level = level; app.status_time = ui.now;
}

void app_init(void) {
    memset(&app, 0, sizeof app);
    z8_lang_set(Z8_LANG_ES);
    z8_library_set_lang(Z8_LANG_ES);
    app.dbg = z8_dbg_new();
    app.speed = Z8_SPEED_COUNT - 1;
    app.show_bytes = app.show_side = app.cpu_animate = 1;
    app.left_w = 230; app.right_w = 290; app.bottom_h = 230;
    app.mem_sel = app.mem_top = 0x8000;
    app.cpu_phase = -1; app.tour = -1;
    theme_set(0);
    ed_set_text("");
    app.seen_version = ed_version();
    app_refresh_files();
}

static void collect(Z8Settings *s) {
    z8_settings_default(s);
    s->lang = z8_lang();
    s->theme = app.theme; s->crt = app.crt; s->show_side = app.show_side; s->show_bytes = app.show_bytes;
    s->cpu_animate = app.cpu_animate; s->mem_fmt = app.mem_fmt; s->lessons = app.lessons_done;
    s->left_w = (int)(app.left_w + .5f); s->right_w = (int)(app.right_w + .5f); s->bottom_h = (int)(app.bottom_h + .5f);
    for (int i = 0; i < z8_library_count() && i < (int)sizeof app.solved; i++)
        if (app.solved[i]) z8_settings_mark_solved(s, z8_library_get(i)->id);
}

void app_settings_open(const char *path) {
    Z8Settings s;
    snprintf(app.settings_path, sizeof app.settings_path, "%s", path);
    z8_settings_load(&s, path);
    app_set_lang(s.lang);
    app.theme = s.theme; theme_set(app.theme);
    app.crt = s.crt; app.show_side = s.show_side; app.show_bytes = s.show_bytes;
    app.cpu_animate = s.cpu_animate; app.mem_fmt = s.mem_fmt; app.lessons_done = s.lessons;
    app.left_w = (float)s.left_w; app.right_w = (float)s.right_w; app.bottom_h = (float)s.bottom_h;
    for (int i = 0; i < z8_library_count() && i < (int)sizeof app.solved; i++)
        app.solved[i] = (char)z8_settings_solved(&s, z8_library_get(i)->id);
    collect(&s);
    z8_settings_format(&s, app.saved_settings, sizeof app.saved_settings);
}

void app_settings_flush(void) {
    if (!app.settings_path[0]) return;
    Z8Settings s; char now[1024];
    collect(&s);
    z8_settings_format(&s, now, sizeof now);
    if (!strcmp(now, app.saved_settings)) return;
    memcpy(app.saved_settings, now, sizeof now); /* one attempt per change */
    if (!z8_settings_save(&s, app.settings_path)) app_log(LOG_WARN, TR("Could not save settings to %s"), app.settings_path);
}

void app_shutdown(void) {
    app_settings_flush();
    z8_dbg_free(app.dbg); app.dbg = NULL;
    z8_program_free(app.live); app.live = NULL;
    ed_free();
}

void app_refresh_files(void) {
    char d[1024]; plat_projects_dir(d, sizeof d);
    app.nfiles = plat_list_files(d, app.files, 64);
}

const Z8Program *app_view_prog(void) { return app.stale ? app.live : DBG->prog; }

Color app_state_color(void) {
    switch (DBG->ex.state) {
    case EX_RUNNING: return th.acc;
    case EX_PAUSED: return th.acc2;
    case EX_INPUT: return th.acc3;
    case EX_FAULT: return th.err;
    case EX_READY: return th.acc3;
    default: return th.dim;
    }
}

void app_current_insn(char *o, int n) {
    Z8Insn in;
    Z8Fault f = z8_fetch(CPU, CPU->regs.pc, &in);
    if (f == FAULT_NONE) z8_format_insn(&in, DBG->prog, o, (size_t)n);
    else snprintf(o, (size_t)n, "(%s)", z8_fault_name(f));
}

void app_sync_breaks(void) {
    ed_breaks_changed = 0;
    if (!DBG->prog || app.stale) return;
    z8_dbg_clear_breaks(DBG);
    int keep[ED_MAX_BREAKS], n = 0;
    for (int i = 0; i < ed_nbreaks; i++) {
        int line, a = z8_code_addr_for_line(DBG->prog, ed_breaks[i], &line);
        if (a < 0 || z8_dbg_has_break(DBG, (uint16_t)a)) continue;
        z8_dbg_set_break(DBG, (uint16_t)a, 1);
        keep[n++] = line;
    }
    memcpy(ed_breaks, keep, sizeof keep);
    ed_nbreaks = n;
}

void app_toggle_addr_break(uint16_t a) {
    int line = z8_line_for_addr(DBG->prog, a);
    if (line && !app.stale) { ed_toggle_break(line); app_sync_breaks(); }
    else z8_dbg_toggle_break(DBG, a);
}

static void after_reset(void) {
    app.step_acc = 0; app.frame_until = 0; app.cpu_phase = -1; app.has_check = 0;
    memcpy(app.shown_r, CPU->regs.r, 4); app.shown_f = CPU->regs.flags;
}

int app_assemble(void) {
    Z8Program *p = z8_assemble(ed_text());
    z8_program_free(app.live); app.live = NULL; app.live_pending = 0;
    if (p->errors) {
        app.live = p; app.stale = 1;
        app.bottom = BOT_MSG; app.view = VIEW_CODE;
        app_log(LOG_ERR, TR("Assembly failed: %d error%s. Line %d: %s"), p->errors, p->errors > 1 ? TR2("s", "es") : "", p->diags[0].line, p->diags[0].msg);
        ed_goto(p->diags[0].line, p->diags[0].col);
        return 0;
    }
    z8_dbg_load(DBG, p);
    app.stale = 0;
    app_sync_breaks();
    after_reset();
    if (app.bottom == BOT_MSG && !p->warnings) app.bottom = BOT_TERM;
    app_log(p->warnings ? LOG_WARN : LOG_OK, TR("Assembled %d instructions (%d bytes) at 0x%04X%s"), p->insn_count,
            p->code_bytes + p->data_bytes, p->entry, p->warnings ? TR(" with warnings") : "");
    return 1;
}

static int confirm_discard(void) {
    if (!app.dirty) return 1;
    int r = plat_confirm_save(app.name);
    return r == 1 ? app_save(0) : r == 0;
}
int app_can_close(void) { return confirm_discard(); }

static void open_doc(const char *name, const char *path, const char *src, const Z8Example *ex) {
    snprintf(app.name, sizeof app.name, "%s", name);
    snprintf(app.path, sizeof app.path, "%s", path);
    app.example = ex;
    ed_set_text(src);
    app.seen_version = ed_version();
    app.dirty = 0;
    app.screen = SCR_WORK; app.view = VIEW_CODE; app.bottom = BOT_TERM;
    app.scroll[0] = app.scroll[1] = app.scroll[2] = app.scroll[3] = app.scroll[4] = 0;
    ui.focus = FOCUS_EDITOR;
    app.tour = -1; app.has_check = 0;
    z8_dbg_load(DBG, NULL);
    set_title();
}

void app_new(void) {
    if (!confirm_discard()) return;
    open_doc(TR("untitled"), "", NEW_TEMPLATE, NULL);
    app.speed = Z8_SPEED_COUNT - 1;
    app_assemble();
}

void app_set_lang(int lang) {
    lang = lang == Z8_LANG_ES ? Z8_LANG_ES : Z8_LANG_EN;
    if (lang == z8_lang()) return;
    const Z8Example *e = app.example;
    const char *old = e ? e->source : NEW_TEMPLATE;
    int pristine = DBG->prog && !app.path[0] && !app.dirty && !app.stale &&
                   ed_version() == app.seen_version && !strcmp(ed_text(), old);
    z8_lang_set(lang);
    z8_library_set_lang(lang);
    ui.animating = 1;
    if (!app.name[0]) return;
    if (!app.path[0] && (e || pristine)) {
        snprintf(app.name, sizeof app.name, "%s", e ? e->name : TR("untitled"));
        set_title();
    }
    /* Replace an untouched built-in program, unless a run is under way. */
    Z8ExecState st = DBG->ex.state;
    if (pristine && (st == EX_READY || st == EX_HALTED || st == EX_FAULT || st == EX_STOPPED)) {
        int keep[ED_MAX_BREAKS], n = ed_nbreaks, line = ed_cursor_line(), col = ed_cursor_col();
        memcpy(keep, ed_breaks, sizeof keep);
        ed_set_text(e ? e->source : NEW_TEMPLATE);
        app.seen_version = ed_version();
        memcpy(ed_breaks, keep, sizeof keep);
        ed_nbreaks = n;
        ed_goto(line, col);
        Z8Program *p = z8_assemble(ed_text());
        z8_program_free(app.live); app.live = NULL; app.live_pending = 0;
        z8_dbg_load(DBG, p);
        app_sync_breaks();
        after_reset();
    } else if (app_view_prog() && app_view_prog()->ndiags) {
        /* Diagnostics are worded when assembled. */
        Z8Program *p = z8_assemble(ed_text());
        if (app.stale) { z8_program_free(app.live); app.live = p; }
        else {
            Z8Program *q = DBG->prog;
            if (!p->errors && p->ndiags == q->ndiags) memcpy(q->diags, p->diags, (size_t)p->ndiags * sizeof *p->diags);
            z8_program_free(p);
        }
    }
    if (app.has_check && e && DBG->prog) z8_challenge_check(e, DBG->prog, &app.check);
    app_log(LOG_INFO, TR("Language: English"));
}

void app_load_example(int i) {
    const Z8Example *e = z8_library_get(i);
    if (!e || !confirm_discard()) return;
    open_doc(e->name, "", e->source, e);
    app.speed = e->speed >= 0 && e->speed < Z8_SPEED_COUNT ? e->speed : Z8_SPEED_COUNT - 1;
    app_assemble();
}

static void load_path(const char *path) {
    char err[160];
    if (strlen(path) >= sizeof app.path) { plat_error(TR("The file path is too long.")); return; }
    if (z8_has_ext(path, ".z8bin") || z8_has_ext(path, ".bin")) {
        int n; char *b = z8_read_file(path, &n);
        if (!b) { plat_error(TR("Could not read the file.")); return; }
        Z8Program *p = z8_bin_unpack((uint8_t *)b, n, err, sizeof err);
        free(b);
        if (!p) { plat_error(err); return; }
        char *src = z8_disasm_program(p);
        z8_program_free(p);
        if (!src) { plat_error(TR("Out of memory.")); return; }
        const char *base = strrchr(path, '\\'), *fwd = strrchr(path, '/');
        if (fwd && (!base || fwd > base)) base = fwd;
        open_doc(base ? base + 1 : path, "", src, NULL);
        free(src);
        app_assemble();
        app_log(LOG_INFO, TR("Loaded machine code and disassembled it"));
        return;
    }
    Z8Project pr;
    if (!z8_project_load(path, &pr, err, sizeof err)) { plat_error(err); return; }
    open_doc(pr.name, path, pr.source, NULL);
    for (int i = 0; i < pr.nbreaks && i < ED_MAX_BREAKS; i++) ed_breaks[ed_nbreaks++] = pr.breaks[i];
    if (pr.speed >= 0 && pr.speed < Z8_SPEED_COUNT) app.speed = pr.speed;
    z8_project_clear(&pr);
    app_assemble();
}
void app_open_path(const char *path) { if (confirm_discard()) load_path(path); }
void app_open(void) {
    char p[1024];
    if (confirm_discard() && plat_file_dialog(DLG_OPEN, NULL, p, sizeof p)) load_path(p);
}

int app_save(int save_as) {
    char p[1024], name[96];
    snprintf(p, sizeof p, "%s", app.path);
    snprintf(name, sizeof name, "%s", app.name);
    if (save_as || !p[0]) {
        char def[128]; int k = 0;
        for (const char *c = app.name; *c && k < 100; c++) def[k++] = strchr("\\/:*?\"<>| ", *c) ? '_' : *c;
        def[k] = 0;
        if (!plat_file_dialog(DLG_SAVE, p[0] ? p : def, p, sizeof p)) return 0;
        const char *b = strrchr(p, '\\');
        snprintf(name, sizeof name, "%s", b ? b + 1 : p);
        char *dot = strrchr(name, '.'); if (dot && dot != name) *dot = 0;
    }
    Z8Project pr; memset(&pr, 0, sizeof pr);
    snprintf(pr.name, sizeof pr.name, "%s", name);
    pr.source = (char *)ed_text(); pr.speed = app.speed;
    pr.nbreaks = imin(ed_nbreaks, Z8_MAX_SAVED_BREAKS);
    memcpy(pr.breaks, ed_breaks, (size_t)pr.nbreaks * sizeof(int));
    if (!z8_project_save(p, &pr)) { plat_error(TR("Could not save the file.")); app_log(LOG_ERR, TR("Save failed: %s"), p); return 0; }
    snprintf(app.path, sizeof app.path, "%s", p);
    snprintf(app.name, sizeof app.name, "%s", name);
    app.dirty = 0; set_title();
    app_refresh_files();
    app_log(LOG_OK, TR("Saved %s"), p);
    return 1;
}

void app_export(void) {
    if ((app.stale || !DBG->prog) && !app_assemble()) return;
    Z8Program *p = DBG->prog;
    if (p->high < p->low) { app_log(LOG_WARN, TR("Nothing to export")); return; }
    char path[1024];
    if (!plat_file_dialog(DLG_EXPORT, TR("program"), path, sizeof path)) return;
    if (!z8_has_ext(path, ".bin") && !z8_has_ext(path, ".lst") && !z8_has_ext(path, ".z8bin")) {
        plat_error(TR("Export files must end in .z8bin, .bin or .lst."));
        return;
    }
    int ok;
    if (z8_has_ext(path, ".bin")) ok = z8_write_file(path, p->image + p->low, p->high - p->low + 1);
    else if (z8_has_ext(path, ".lst")) {
        size_t cap = (size_t)ed_line_count() * 330 + strlen(ed_text()) + 512, k = 0; char *o = malloc(cap);
        if (!o) { plat_error(TR("Out of memory.")); return; }
        const char *src = ed_text(); int line = 1;
        k += (size_t)snprintf(o, cap, TR("; %s  entry 0x%04X\n"), app.name, p->entry);
        while (*src && k + 400 < cap) {
            const char *e = strchr(src, '\n'); int n = e ? (int)(e - src) : (int)strlen(src);
            const Z8Listing *l = z8_listing_for_line(p, line);
            char hx[16] = "", ad[8] = "";
            if (l) { snprintf(ad, sizeof ad, "%04X", l->addr); z8_format_bytes(p->image + l->addr, imin(4, l->len), hx, sizeof hx); }
            k += (size_t)snprintf(o + k, cap - k, "%-4s  %-11s  %.*s\n", ad, hx, n, src);
            if (!e) break;
            src = e + 1; line++;
        }
        ok = z8_write_file(path, o, (int)k); free(o);
    } else {
        int n; uint8_t *b = z8_bin_pack(p, &n);
        ok = b && z8_write_file(path, b, n); free(b);
    }
    if (ok) app_log(LOG_OK, TR("Exported machine code to %s"), path);
    else { plat_error(TR("Could not write the export file.")); app_log(LOG_ERR, TR("Export failed")); }
}

static int ensure_ready(void) {
    if ((app.stale || !DBG->prog) && !app_assemble()) return 0;
    if (DBG->ex.state == EX_HALTED || DBG->ex.state == EX_FAULT || DBG->ex.state == EX_STOPPED) app_reset();
    return 1;
}

void app_check_challenge(void) {
    if (!app.example || !app.example->goal[0]) return;
    if ((app.stale || !DBG->prog) && !app_assemble()) return;
    z8_challenge_check(app.example, DBG->prog, &app.check);
    app.has_check = 1;
    if (app.check.passed) {
        app.solved[app.example - z8_library_get(0)] = 1;
        app_log(LOG_OK, "%s", app.check.summary);
    } else {
        if (app.check.detail[0]) app_log(LOG_INFO, "%s", app.check.detail);
        app_log(LOG_WARN, "%s", app.check.summary);
    }
}

static void on_halt_state(void) {
    Z8Exec *e = &DBG->ex;
    switch (e->reason) {
    case STOP_FAULT: {
        int line = z8_line_for_addr(DBG->prog, CPU->fault_addr);
        if (app.example && app.example->goal[0] && !app.stale) { z8_challenge_check(app.example, DBG->prog, &app.check); app.has_check = 1; }
        app_log(LOG_ERR, TR("%s at 0x%04X (line %d): %s"), z8_fault_name(CPU->fault), CPU->fault_addr, line, CPU->fault_msg);
        break;
    }
    case STOP_HALT:
        if (app.example && app.example->goal[0]) app_check_challenge();
        else app_log(LOG_INFO, TR("Halted after %llu instructions, %llu cycles%s"),
                       (unsigned long long)CPU->instructions, (unsigned long long)CPU->cycles,
                       app.example && !strcmp(app.example->id, "benchmark") ? TR(". See INFO (Ctrl+6) for the breakdown.") : "");
        break;
    case STOP_BREAKPOINT: case STOP_BRK:
        app_log(LOG_INFO, TR("%s at 0x%04X"), z8_stop_reason_name(e->reason), CPU->regs.pc); break;
    default: break;
    }
    int line = z8_line_for_addr(DBG->prog, CPU->regs.pc);
    if (line && !app.stale && e->state != EX_HALTED) ed_reveal(line);
}

void app_run_toggle(void) {
    if (z8_exec_active(&DBG->ex)) { z8_exec_pause(&DBG->ex); on_halt_state(); return; }
    if (!ensure_ready()) return;
    z8_dbg_mark(DBG);
    z8_exec_run(&DBG->ex);
    app.step_acc = 1; app.frame_until = 0; app.cpu_phase = -1;
    if (app.bottom == BOT_MSG) app.bottom = BOT_TERM;
    ui.focus = FOCUS_TERM;
}
void app_stop(void) {
    if (DBG->ex.state == EX_IDLE || DBG->ex.state == EX_STOPPED) return;
    z8_exec_stop(&DBG->ex);
    app_log(LOG_INFO, TR("Stopped at 0x%04X. Run or Reset starts over."), CPU->regs.pc);
}
void app_reset(void) {
    if ((app.stale || !DBG->prog) ) { app_assemble(); return; }
    z8_dbg_reset(DBG);
    after_reset();
    app_log(LOG_INFO, TR("Machine reset"));
}
void app_step(int kind) {
    if (DBG->ex.state == EX_HALTED || DBG->ex.state == EX_FAULT || DBG->ex.state == EX_STOPPED) {
        if (!app.stale) { app_log(LOG_WARN, TR("Execution has ended. Press Reset (Ctrl+R) to start again.")); return; }
    }
    if (!ensure_ready()) return;
    z8_exec_pause(&DBG->ex);
    z8_dbg_mark(DBG);
    app.last_step_time = ui.now; app.cpu_phase = -1;
    if (kind == 1) z8_exec_step_over(&DBG->ex);
    else if (kind == 2) {
        if (CPU->call_depth == 0) app_log(LOG_INFO, TR("Not inside a subroutine; stepping one instruction"));
        z8_exec_step_out(&DBG->ex);
    } else z8_exec_step(&DBG->ex);
    if (CPU->waiting_input) { ui.focus = FOCUS_TERM; app.bottom = BOT_TERM; app_log(LOG_INFO, TR("INPUT is waiting for a key. Type in the terminal.")); }
    on_halt_state();
}

void app_send_key(int k) {
    if (!z8_kbd_push(&CPU->io.kbd, (uint8_t)k)) { app_log(LOG_WARN, TR("Keyboard buffer is full")); return; }
    if (CPU->waiting_input && DBG->ex.state == EX_PAUSED) app_step(0);
}

void app_mem_goto(int a) {
    app.mem_sel = a & 0xFFFF; app.mem_top = -1; app.mem_nibble = 0; app.view = VIEW_MEM;
}
void app_show_isa(const char *m) {
    for (int i = 0; i < OP_COUNT; i++)
        if (!z8_stricmp(z8_isa[i].mnemonic, m)) { app.isa_sel = i; break; }
    app.side = SIDE_ISA; app.show_side = 1; app.isa_query[0] = 0; app.side_scroll[SIDE_ISA] = -1;
}
void app_start_tour(void) {
    for (int i = 0; i < z8_library_count(); i++)
        if (!strcmp(z8_library_get(i)->id, "addition")) {
            const Z8Example *e = z8_library_get(i);
            if (!confirm_discard()) return;
            app.dirty = 0; app_load_example(i);
            if (app.example == e) app.tour = 0;
        }
}

void app_tick(double dt) {
    if (ed_version() != app.seen_version) {
        app.seen_version = ed_version();
        if (!app.dirty) { app.dirty = 1; set_title(); }
        if (!app.stale) { app.stale = 1; z8_exec_pause(&DBG->ex); }
        app.edit_time = ui.now; app.live_pending = 1;
    }
    if (app.live_pending && ui.now - app.edit_time > 0.35) {
        z8_program_free(app.live);
        app.live = z8_assemble(ed_text());
        app.live_pending = 0;
    }
    if (ed_breaks_changed) app_sync_breaks();
    if (!ui.down) app_settings_flush();

    Z8Exec *e = &DBG->ex;
    if (!z8_exec_active(e)) return;
    int ips = e->mode == RUN_FREE ? z8_speeds[app.speed] : 0;
    if (ips) {
        app.step_acc += dt * ips;
        int n = (int)app.step_acc;
        if (n > 0) {
            app.step_acc -= n;
            if (app.step_acc > 2) app.step_acc = 0;
            z8_dbg_mark(DBG);
            z8_exec_slice(e, n, 0);
            app.last_step_time = ui.now;
            if (ips <= 20) { int l = z8_line_for_addr(DBG->prog, CPU->regs.pc); if (l) ed_reveal(l); }
        }
    } else if (ui.now >= app.frame_until) {
        z8_dbg_mark(DBG);
        double t0 = plat_time();
        int free_run = e->mode == RUN_FREE;
        while (z8_exec_active(e)) {
            CPU->frame_wait = 0;
            int before = (int)CPU->instructions;
            z8_exec_slice(e, 20000, free_run);
            if (e->state == EX_INPUT) break;
            if (free_run && CPU->has_last && CPU->last.insn.def && CPU->last.insn.def->op == OP_WAIT &&
                (int)CPU->instructions != before && CPU->frame_wait >= 0 && CPU->last.insn.imm == CPU->frame_wait) {
                app.frame_until = ui.now + CPU->frame_wait * 0.016;
                break;
            }
            if (plat_time() - t0 > 0.008) break;
        }
        app.last_step_time = ui.now;
    }
    if (!z8_exec_active(e)) on_halt_state();
}
