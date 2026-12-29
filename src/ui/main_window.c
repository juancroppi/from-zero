#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include "main_window.h"
#include "application.h"
#include "platform/windows/win32_platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern HWND fz_hwnd;

static int menu_from_keys;

static void shortcuts(void) {
    if (ui_keymod(K_F5, 0, 0)) app_run_toggle();
    if (ui_keymod(K_F5, 0, 1)) app_stop();
    if (ui_keymod(K_F6, 0, 0)) z8_exec_pause(&DBG->ex);
    if (ui_keymod(K_F7, 0, 0)) app_assemble();
    if (ui_keymod(K_F8, 0, 0)) app_run_toggle();
    if (ui_keymod(K_F9, 0, 0)) { ed_toggle_break(ed_cursor_line()); app_sync_breaks(); }
    if (ui_keymod(K_F10, 0, 0)) app_step(1);
    if (ui_keymod(K_F11, 0, 0)) app_step(0);
    if (ui_keymod(K_F11, 0, 1)) app_step(2);
    if (ui_keymod(K_F1, 0, 0)) { char w[32]; ed_mnemonic_at_cursor(w, sizeof w); app_show_isa(w); }
    if (ui_keymod('R', 1, 0)) app_reset();
    if (ui_keymod('S', 1, 0)) app_save(0);
    if (ui_keymod('S', 1, 1)) app_save(1);
    if (ui_keymod('O', 1, 0)) app_open();
    if (ui_keymod('N', 1, 0)) app_new();
    if (ui_keymod('E', 1, 0)) app_export();
    if (ui_keymod('B', 1, 0)) app.show_side = !app.show_side;
    if (ui_keymod('G', 1, 0)) { app.view = VIEW_MEM; app.mem_query[0] = 0; ui_focus_field(app.mem_query); }
    if (ui_keymod(K_F12, 0, 0)) { app.menu_open = 1; menu_from_keys = 1; }
    for (int i = 0; i < VIEW_COUNT; i++)
        if (ui_keymod('1' + i, 1, 0)) {
            app.view = i;
            if (ui.focus == FOCUS_NONE || ui.focus == FOCUS_EDITOR || ui.focus == FOCUS_MEM || ui.focus == FOCUS_FIELD)
                ui.focus = i == VIEW_CODE ? FOCUS_EDITOR : i == VIEW_MEM ? FOCUS_MEM : FOCUS_NONE;
        }
}

static void terminal_keys(void) {
    if (ui.focus != FOCUS_TERM) return;
    for (int i = 0; i < ui.nchars; i++) app_send_key((unsigned char)ui.chars[i]);
    ui.nchars = 0;
    static const int map[][2] = {{K_ENTER, Z8_KEY_ENTER}, {K_BACK, Z8_KEY_BACKSPACE}, {K_UP, Z8_KEY_UP},
                                 {K_DOWN, Z8_KEY_DOWN}, {K_LEFT, Z8_KEY_LEFT}, {K_RIGHT, Z8_KEY_RIGHT}};
    for (int i = 0; i < 6; i++) if (ui_key(map[i][0])) app_send_key(map[i][1]);
    if (ui_key(K_ESC)) ui.focus = app.view == VIEW_CODE ? FOCUS_EDITOR : FOCUS_NONE;
    if (ui_key(K_PGUP)) app.scroll[0] = imax(0, app.scroll[0] - S(120));
    if (ui_key(K_PGDN)) app.scroll[0] += S(120);
}

static int tool_pad;
static int tool(int *x, int y, const char *label, int style, const char *tip) {
    Rect b = rect(*x, y, r_text_w(FONT_UI, label) + tool_pad, S(30));
    *x += b.w + S(5);
    ui_tip(b, "%s", tip);
    return ui_button(b, label, style);
}

static Rect menu_anchor;

static void topbar(Rect r) {
    r_fill(r, th.panel);
    r_hline(0, r.h - 1, r.w, th.line);
    int y = (r.h - S(30)) / 2, x = S(14);
    int es = z8_lang() == Z8_LANG_ES;
    int compact = r.w < S(es ? 1400 : 1280);
    tool_pad = es && r.w < S(1100) ? S(12) : S(20);

    /* logo mark */
    Rect lg = rect(x, y + S(4), S(22), S(22));
    r_frame(lg, th.acc); r_frame(inset(lg, S(6)), th.acc);
    r_fill(rect(lg.x + S(10), lg.y - S(2), S(3), S(6)), th.panel);
    int lw = S(30) + (compact ? 0 : r_text(FONT_BOLD, x + S(32), y + (S(30) - r_lh(FONT_BOLD)) / 2, "FROM ZERO", th.acc) + S(14));
    Rect home = rect(x, y, lw, S(30));
    ui_tip(home, TR("Back to the welcome screen"));
    if (ui_hover(home)) ui.cursor = CUR_HAND;
    if (ui_clicked(home)) { z8_exec_pause(&DBG->ex); app.screen = SCR_WELCOME; }
    x += lw + S(6);

    menu_anchor = rect(x, y, S(56), S(30));
    if (tool(&x, y, TR("FILE"), app.menu_open ? BTN_ACTIVE : BTN_GHOST, TR("File and view options (F12)"))) { app.menu_open = !app.menu_open; menu_from_keys = ui.focus == FOCUS_NAV; }
    x += S(6); r_vline(x, y + S(4), S(22), th.line2); x += S(12);

    Z8ExecState st = DBG->ex.state;
    int active = z8_exec_active(&DBG->ex);
    int ended = !app.stale && (st == EX_HALTED || st == EX_FAULT || st == EX_STOPPED);
    int dis = ended ? BTN_DISABLED : 0;
    if (tool(&x, y, TR("BUILD"), app.stale ? BTN_ACTIVE : 0, TR("Assemble the source into machine code (F7)"))) app_assemble();
    Rect run = rect(x, y, imax(S(78), r_text_w(FONT_BOLD, TR("RUN")) + S(16)), S(30));
    app.tour_target[4] = run;
    ui_tip(run, active ? TR("Pause execution (F5)") : TR("Run continuously (F5)"));
    if (ui_button(run, active ? TR("PAUSE") : TR("RUN"), active ? BTN_ACTIVE : BTN_PRIMARY)) app_run_toggle();
    x += run.w + S(5);
    app.tour_target[2] = rect(x, y, r_text_w(FONT_UI, TR("STEP")) + tool_pad, S(30));
    if (tool(&x, y, TR("STEP"), dis, TR("Step into: execute one instruction (F11)"))) app_step(0);
    if (tool(&x, y, TR("OVER"), dis, TR("Step over: run a whole subroutine call (F10)"))) app_step(1);
    if (tool(&x, y, TR("OUT"), dis | (CPU->call_depth ? 0 : BTN_DISABLED), TR("Step out: run until the current subroutine returns (Shift+F11)"))) app_step(2);
    if (tool(&x, y, TR("STOP"), (st == EX_IDLE || st == EX_STOPPED || st == EX_READY) ? BTN_DISABLED : 0, TR("Stop this run, keeping state for inspection (Shift+F5)"))) app_stop();
    if (tool(&x, y, TR("RESET"), 0, TR("Reset the machine and reload the program (Ctrl+R)"))) app_reset();

    /* speed */
    x += S(8);
    Rect sp = rect(x, y, S(118), S(30));
    r_fill(sp, th.inset); r_frame(sp, th.line2);
    Rect dn = rect(sp.x, y, S(26), S(30)), up = rect(sp.x + sp.w - S(26), y, S(26), S(30));
    if (ui_button(dn, "-", BTN_GHOST) && app.speed > 0) app.speed--;
    if (ui_button(up, "+", BTN_GHOST) && app.speed < Z8_SPEED_COUNT - 1) app.speed++;
    r_text_c(FONT_UI, sp, TR(z8_speed_names[app.speed]), th.acc3);
    if (ui.wheel && ui_hover(sp)) { app.speed = iclamp(app.speed + ui.wheel, 0, Z8_SPEED_COUNT - 1); ui.wheel = 0; }
    ui_tip(rect(sp.x + S(26), y, sp.w - S(52), S(30)), TR("Execution speed in instructions per second. Slow it down to watch each step."));
    x += sp.w + S(16);

    /* status */
    const char *sn = z8_exec_state_name(st);
    int sw = r_text_w(FONT_BOLD, sn) + S(36);
    Rect sb = rect(r.w - sw - S(14), y, sw, S(30));
    Color c = app_state_color();
    r_fill(sb, mix(th.panel, c, .12f)); r_frame(sb, mix(th.panel, c, .5f));
    r_glow(sb.x + S(13), y + S(15), S(10), c, 120); r_circle(sb.x + S(13), y + S(15), S(4), c);
    r_text(FONT_BOLD, sb.x + S(25), y + (S(30) - r_lh(FONT_BOLD)) / 2, sn, c);
    int room = sb.x - x - S(14);
    if (room > S(60)) {
        char nm[128]; snprintf(nm, sizeof nm, "%s%s", app.name, app.dirty ? " *" : "");
        int tw = imin(room, r_text_w(FONT_UI, nm));
        r_text_fit(FONT_UI, sb.x - S(14) - tw, y + (S(30) - r_lh(FONT_UI)) / 2, room, nm, th.dim);
    }
}

#define MENU_N 11
static Rect menu_rect(void) { return rect(menu_anchor.x, menu_anchor.y + menu_anchor.h + S(4), S(TR2(250, 300)), MENU_N * S(30) + S(8)); }

static void menu(void) {
    static int ksel = -1;
    if (!app.menu_open) { ksel = -1; return; }
    Rect m = menu_rect();
    r_fill_a(rect(m.x + 4, m.y + 4, m.w, m.h), 0, 140);
    r_fill(m, th.panel2); r_frame(m, th.line2);
    char th_l[48]; snprintf(th_l, sizeof th_l, TR("Theme: %s"), TR(theme_name(app.theme)));
    const char *it[MENU_N][2] = {{TR("New program"), "Ctrl+N"}, {TR("Open..."), "Ctrl+O"}, {TR("Save"), "Ctrl+S"}, {TR("Save as..."), "Ctrl+Shift+S"},
                             {TR("Export machine code..."), "Ctrl+E"},
                             {"Idioma / Language", TR2("English", "Español")}, {TR("Sidebar"), app.show_side ? TR("on") : TR("off")},
                             {TR("Machine code column"), app.show_bytes ? TR("on") : TR("off")}, {TR("CRT effect"), app.crt ? TR("on") : TR("off")},
                             {th_l, ""}, {TR("Guided tour"), ""}};
    int pick = -1;
    if (menu_from_keys) { ksel = 0; menu_from_keys = 0; }
    if (ui_key(K_DOWN) || (ui.key == K_TAB && !ui.shift && ui_key(K_TAB))) ksel = (ksel + 1) % MENU_N;
    if (ui_key(K_UP) || ui_key(K_TAB)) ksel = ksel <= 0 ? MENU_N - 1 : ksel - 1;
    if ((ui_key(K_ENTER) || ui_key(K_SPACE)) && ksel >= 0) pick = ksel;
    for (int i = 0; i < MENU_N; i++) {
        Rect b = rect(m.x + 1, m.y + S(4) + i * S(30), m.w - 2, S(30));
        if (i == 5 || i == MENU_N - 1) r_hline(b.x + S(8), b.y, b.w - S(16), th.line2);
        int h = ui_hover(b) || ksel == i;
        if (h) { r_fill(b, mix(th.panel2, th.acc, .15f)); ui.cursor = CUR_HAND; }
        r_text(FONT_UI, b.x + S(12), b.y + (b.h - r_lh(FONT_UI)) / 2, it[i][0], h ? th.acc : th.text);
        r_text_r(FONT_SMALL, b.x + b.w - S(12), b.y + (b.h - r_lh(FONT_SMALL)) / 2, it[i][1], th.dim);
        if (ui.observe) ui.observe(b, it[i][0], 1);
        if (ui_mouse_clicked(b)) pick = i;
    }
    if (pick == 5) { app_set_lang(z8_lang() == Z8_LANG_ES ? Z8_LANG_EN : Z8_LANG_ES); return; }
    if (pick > 5) pick--;
    if (pick < 0) return;
    if (pick < 5 || pick == 9) { app.menu_open = 0; ksel = -1; }
    switch (pick) {
    case 0: app_new(); break; case 1: app_open(); break; case 2: app_save(0); break; case 3: app_save(1); break;
    case 4: app_export(); break; case 5: app.show_side = !app.show_side; break;
    case 6: app.show_bytes = !app.show_bytes; break; case 7: app.crt = !app.crt; break;
    case 8: app.theme = (app.theme + 1) % THEME_COUNT; theme_set(app.theme); break;
    case 9: app_start_tour(); break;
    }
}

static void splitter(Rect hit, float *val, int vertical, int sign, float lo, float hi) {
    static int grab; static float start;
    int hov = ui_hover(hit);
    if (hov && ui.pressed && !ui.active) { ui.active = val; ui.pressed = 0; grab = vertical ? ui.mx : ui.my; start = *val; }
    if (ui.active == val) {
        float v = start + sign * ((vertical ? ui.mx : ui.my) - grab) / g_scale;
        *val = v < lo ? lo : v > hi ? hi : v;
    }
    if (hov || ui.active == val) {
        ui.cursor = vertical ? CUR_SIZEWE : CUR_SIZENS;
        if (vertical) r_fill(rect(hit.x + hit.w / 2 - 1, hit.y, 2, hit.h), th.acc);
        else r_fill(rect(hit.x, hit.y + hit.h / 2 - 1, hit.w, 2), th.acc);
    }
}

static void code_view(Rect r) {
    const Z8Example *e = app.example;
    if (e) {
        int challenge = e->goal[0] != 0;
        int w = r.w - S(28);
        int desc_h = challenge ? r_wrap(FONT_UI, 0, 0, w, e->desc, 0, 0) : 0;
        int failed = challenge && app.has_check && !app.check.passed && !app.stale;
        int fb_h = failed ? r_wrap(FONT_SMALL, 0, 0, w, app.check.summary, 0, 0) + r_wrap(FONT_SMALL, 0, 0, w, app.check.detail, 0, 0) + S(4) : 0;
        int th_ = challenge ? desc_h + fb_h + S(26) : r_lh(FONT_UI);
        Rect b = rect(r.x, r.y, r.w, th_ + S(14));
        r_fill(b, mix(th.panel, challenge ? th.acc2 : th.acc3, .06f));
        r_hline(b.x, b.y + b.h - 1, b.w, th.line);
        if (challenge) {
            int solved = app.solved[e - z8_library_get(0)];
            r_wrap(FONT_UI, b.x + S(14), b.y + S(8), w, e->desc, th.text, 1);
            if (failed) {
                int fy = b.y + S(10) + desc_h;
                fy += r_wrap(FONT_SMALL, b.x + S(14), fy, w, app.check.summary, th.err, 1);
                r_wrap(FONT_SMALL, b.x + S(14), fy, w, app.check.detail, th.dim, 1);
            }
            Rect cb = rect(b.x + b.w - S(84), b.y + b.h - S(28), S(72), S(22));
            r_text_fit(FONT_SMALL, b.x + S(14), cb.y + (cb.h - r_lh(FONT_SMALL)) / 2, w - S(84), solved ? TR("SOLVED") : e->expect, solved ? th.acc : th.acc2);
            ui_tip(cb, TR("Run your solution against the hidden tests"));
            if (ui_button(cb, TR("CHECK"), 0)) { if (z8_exec_active(&DBG->ex)) z8_exec_pause(&DBG->ex); app_check_challenge(); }
        } else {
            r_text_fit(FONT_UI, b.x + S(14), b.y + S(7), w - S(60), e->desc, th.dim);
            r_text_r(FONT_SMALL, b.x + b.w - S(12), b.y + S(9), "INFO >", th.acc3);
            ui_tip(b, TR("%s\n\nExpected: %s"), e->desc, e->expect);
            if (ui_hover(b)) ui.cursor = CUR_HAND;
            if (ui_clicked(b)) app.view = VIEW_INFO;
        }
        r.y += b.h; r.h -= b.h;
    }
    /* context help strip */
    Rect help = rect(r.x, r.y + r.h - S(26), r.w, S(26));
    r.h -= help.h;
    r_fill(help, th.panel); r_hline(help.x, help.y, help.w, th.line);
    char mn[32]; ed_mnemonic_at_cursor(mn, sizeof mn);
    const Z8InsnDef *d = NULL;
    for (int i = 0; i < OP_COUNT && mn[0]; i++) if (!_stricmp(z8_isa[i].mnemonic, mn)) { d = &z8_isa[i]; break; }
    int hy = help.y + (help.h - r_lh(FONT_SMALL)) / 2;
    if (d) {
        int k = r_text(FONT_SMALL, help.x + S(12), hy, d->mnemonic, th.acc);
        r_text_fit(FONT_SMALL, help.x + S(22) + k, hy, help.w - k - S(34), TR(d->behavior), th.dim);
        if (ui_mouse_clicked(help)) app_show_isa(mn);
    } else {
        const char *hint = TR("F1 instruction reference   F9 breakpoint   Ctrl+/ comment   Ctrl+Tab next pane");
        if (r_text_w(FONT_SMALL, hint) > help.w - S(24)) hint = TR("F1 reference   F9 breakpoint   Ctrl+Tab next pane");
        r_text_fit(FONT_SMALL, help.x + S(12), hy, help.w - S(24), hint, th.faint);
    }

    EdView v = {0};
    v.prog = app_view_prog();
    v.show_bytes = app.show_bytes;
    Z8ExecState st = DBG->ex.state;
    if (!app.stale && st != EX_HALTED && st != EX_STOPPED && st != EX_IDLE) v.exec_line = z8_line_for_addr(DBG->prog, CPU->regs.pc);
    if (st == EX_RUNNING && (z8_speeds[app.speed] == 0 || z8_speeds[app.speed] > 20)) v.exec_line = 0;
    if (!app.stale && CPU->fault) v.fault_line = v.exec_line;
    ed_draw(r, &v);
    int lh = r_lh(FONT_CODE) + S(6);
    app.tour_target[0] = rect(r.x + S(4), r.y + S(4), imin(r.w - S(8), S(420)), lh * 6 + S(8));
    int bw = 17 * r_cw(FONT_SMALL) + S(26);
    app.tour_target[1] = rect(r.x + r.w - bw, r.y + S(4), bw, lh * 6 + S(8));
}

static void statusbar(Rect r) {
    r_fill(r, th.panel); r_hline(0, r.y, r.w, th.line);
    int y = r.y + (r.h - r_lh(FONT_SMALL)) / 2;
    char right[128];
    snprintf(right, sizeof right, TR("%sLn %d, Col %d   PC %04X   %llu cyc"), app.stale ? TR("MODIFIED - press F7   ") : "",
             ed_cursor_line(), ed_cursor_col(), CPU->regs.pc, (unsigned long long)CPU->cycles);
    r_text_r(FONT_SMALL, r.w - S(12), y, right, app.stale ? th.acc2 : th.dim);
    Color c = app.status_level == LOG_ERR ? th.err : app.status_level == LOG_WARN ? th.acc2 : app.status_level == LOG_OK ? th.acc : th.dim;
    r_text_fit(FONT_SMALL, S(12), y, r.w - r_text_w(FONT_SMALL, right) - S(40), app.status, c);
}

static void workspace(void) {
    r_fill(rect(0, 0, g_w, g_h), th.bg);
    int menu_key = 0;
    if (app.menu_open) {
        if (ui_key(K_ESC) || ui_key(K_F12) || (ui.pressed && !inside(menu_rect(), ui.mx, ui.my))) { app.menu_open = 0; ui.pressed = 0; }
        /* Keep keystrokes meant for the menu away from the panels beneath it. */
        menu_key = ui.key; ui.key = 0; ui.nchars = 0;
        ui_nav_begin(0);
    } else { shortcuts(); ui_nav_begin(!app.menu_open); terminal_keys(); }

    int top = S(48), bot = S(24), H = g_h - top - bot;
    int show_side = app.show_side && g_w >= S(900);
    int lw = show_side ? S(app.left_w) : 0, rw = S(app.right_w);
    if (g_w < S(760)) rw = 0;
    /* Keep the centre usable when both side panels are dragged wide. */
    int excess = lw + rw - (g_w - S(420));
    if (excess > 0 && lw && rw) {
        int a = imin(excess / 2, imax(0, lw - S(180))); lw -= a;
        int c = imin(excess - a, imax(0, rw - S(250))); rw -= c;
        lw -= imin(excess - a - c, imax(0, lw - S(180)));
    }
    int cw = g_w - lw - rw;
    int bh = imin(S(app.bottom_h), H - S(200));
    bh = imax(bh, S(90));
    int ch = H - bh;

    int overlay = app.menu_open || tour_blocks_input();
    ui.blocked = overlay;
    Rect sl = rect(lw - S(3), top, S(6), H), sr = rect(g_w - rw - S(3), top, S(6), H), sbm = rect(lw, top + ch - S(3), cw, S(6));
    /* splitters take input priority */
    if (show_side) splitter(sl, &app.left_w, 1, 1, 180, 400);
    if (rw) splitter(sr, &app.right_w, 1, -1, 250, 420);
    splitter(sbm, &app.bottom_h, 0, -1, 100, (H - S(200)) / g_scale);

    topbar(rect(0, 0, g_w, top));
    ui_nav_group(1);
    if (show_side) panel_side(rect(0, top, lw, H));
    app.tour_target[6] = rect(0, top, imax(lw, S(40)), H);
    ui_nav_group(4);
    if (rw) panel_registers(rect(g_w - rw, top, rw, H));
    ui_nav_group(2);
    app.tour_target[3] = rect(g_w - rw + S(8), top + S(100), rw - S(16), S(230));

    /* view tabs */
    static const char *names[VIEW_COUNT] = {"CODE", "CPU", "MEMORY", "MACHINE", "HARDWARE", "INFO", "LEARN"};
    r_fill(rect(lw, top, cw, S(34)), th.panel);
    r_hline(lw, top + S(34), cw, th.line);
    const char *lab[VIEW_COUNT];
    int total = 0; for (int i = 0; i < VIEW_COUNT; i++) total += r_text_w(FONT_UI, lab[i] = TR(names[i]));
    if (z8_lang() == Z8_LANG_ES && total + VIEW_COUNT * S(8) + S(12) > cw) {
        static const char *brief[VIEW_COUNT] = {"CÓD", "CPU", "MEM", "MÁQ", "HW", "INFO", "GUÍA"};
        total = 0; for (int i = 0; i < VIEW_COUNT; i++) total += r_text_w(FONT_UI, lab[i] = brief[i]);
    }
    int padw = iclamp((cw - total - S(12)) / VIEW_COUNT, S(4), S(26));
    int x = lw + S(6);
    for (int i = 0; i < VIEW_COUNT; i++) {
        Rect t = rect(x, top, r_text_w(FONT_UI, lab[i]) + padw, S(34));
        if (lab[i] != TR(names[i])) ui_tip(t, "%s (Ctrl+%d)", TR(names[i]), i + 1);
        else ui_tip(t, "Ctrl+%d", i + 1);
        if (ui_tab(t, lab[i], app.view == i)) {
            app.view = i;
            if (ui.focus == FOCUS_EDITOR || ui.focus == FOCUS_MEM || ui.focus == FOCUS_FIELD)
                ui.focus = i == VIEW_CODE ? FOCUS_EDITOR : i == VIEW_MEM ? FOCUS_MEM : FOCUS_NONE;
        }
        x += t.w;
    }
    Rect v = rect(lw, top + S(35), cw, ch - S(35));
    if (app.view != VIEW_CODE && app.view != VIEW_MEM) ui_nav_page(v);
    switch (app.view) {
    case VIEW_CODE: code_view(v); break;
    case VIEW_CPU: panel_cpu(v); break;
    case VIEW_MEM: panel_memory(v); break;
    case VIEW_DISASM: panel_disasm(v); break;
    case VIEW_HW: panel_hardware(v); break;
    case VIEW_INFO: panel_info(v); break;
    case VIEW_LEARN: panel_learn(v); break;
    }
    r_unclip();
    Rect b = rect(lw, top + ch, cw, bh);
    app.tour_target[5] = b;
    ui_nav_group(3);
    panel_bottom(b);
    statusbar(rect(0, g_h - bot, g_w, bot));

    if (ui.active == &app.left_w) r_fill(rect(lw - 1, top, 2, H), th.acc);
    if (ui.active == &app.right_w) r_fill(rect(g_w - rw - 1, top, 2, H), th.acc);
    if (ui.active == &app.bottom_h) r_fill(rect(lw, top + ch - 1, cw, 2), th.acc);
    if (ui.pressed && ui.focus == FOCUS_FIELD) ui.focus = FOCUS_NONE;

    ui.blocked = 0;
    ui_nav_group(5);
    draw_tour();
    if (menu_key) ui.key = menu_key;
    menu();
    if (app.live_pending) ui.animating = 1;
}

void main_window_frame(void) {
    ui_begin();
    if (app.screen == SCR_BOOT) screen_boot();
    else if (app.screen == SCR_WELCOME) { ui_nav_begin(1); screen_welcome(); }
    else workspace();
    r_unclip();
    ui_end();
}

/* ---------------- Win32 host ---------------- */
static int need_frame = 1;
static double last_frame;

static int in_frame;
static int swallow_char; /* the key press was a command; drop the character it produces */

static void present(void) {
    if (in_frame) return; /* modal dialogs pump messages from inside a frame */
    in_frame = 1;
    double now = plat_time();
    ui.dt = now - last_frame; if (ui.dt > 0.1) ui.dt = 0.1;
    ui.now = now; last_frame = now;
    app_tick(ui.dt);
    int was = ui.pressed || ui.key || ui.nchars || ui.wheel || ui.released;
    main_window_frame();
    HDC dc = GetDC(fz_hwnd);
    BitBlt(dc, 0, 0, g_w, g_h, (HDC)r_dc(), 0, 0, SRCCOPY);
    ReleaseDC(fz_hwnd, dc);
    need_frame = was; /* one more frame so state changes settle */
    /* A modal dialog may have swallowed the button release. */
    if (ui.down && GetCapture() != fz_hwnd) ui.down = 0;
    in_frame = 0;
}

/* Scale for a given DPI, reduced if needed so the minimum layout fits the monitor. */
static float scale_for(UINT dpi, RECT work) {
    float scale = (dpi ? dpi : 96) / 96.0f;
    float fit = (work.bottom - work.top) / 680.0f, fitw = (work.right - work.left) / 1040.0f;
    if (fitw < fit) fit = fitw;
    if (fit > 0.5f && scale > fit) scale = fit;
    return scale;
}

static void set_scale(float s) {
    if (s == g_scale) return;
    float k = s / g_scale;
    for (int i = 0; i < 16; i++) app.scroll[i] = (int)(app.scroll[i] * k);
    for (int i = 0; i < 3; i++) if (app.side_scroll[i] > 0) app.side_scroll[i] = (int)(app.side_scroll[i] * k);
    ui.active = NULL;
    r_init(s);
    need_frame = 1;
}

static void flush_input(void) { if (ui.pressed || ui.released || ui.key || ui.nchars) present(); }

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) { r_resize(LOWORD(lp), HIWORD(lp)); if (app.dbg) present(); }
        return 0;
    case 0x02E0: { /* WM_DPICHANGED */
        RECT *nr = (RECT *)lp;
        MONITORINFO mi; mi.cbSize = sizeof mi;
        RECT work = *nr;
        if (GetMonitorInfoW(MonitorFromRect(nr, MONITOR_DEFAULTTONEAREST), &mi)) work = mi.rcWork;
        set_scale(scale_for(HIWORD(wp), work));
        SetWindowPos(h, NULL, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top, SWP_NOZORDER | SWP_NOACTIVATE);
        if (app.dbg) present();
        return 0;
    }
    case WM_ENDSESSION: if (wp) app_settings_flush(); return 0;
    case WM_ACTIVATEAPP: if (wp && app.dbg && app.side == SIDE_FILES && !in_frame) { app_refresh_files(); need_frame = 1; } break;
    case WM_GETMINMAXINFO: { MINMAXINFO *mi = (MINMAXINFO *)lp; mi->ptMinTrackSize.x = S(1000); mi->ptMinTrackSize.y = S(640); return 0; }
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); BitBlt(dc, 0, 0, g_w, g_h, (HDC)r_dc(), 0, 0, SRCCOPY); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: ui.mx = GET_X_LPARAM(lp); ui.my = GET_Y_LPARAM(lp); need_frame = 1; return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        flush_input(); SetCapture(h);
        ui.mx = GET_X_LPARAM(lp); ui.my = GET_Y_LPARAM(lp);
        ui.down = ui.pressed = 1; ui.dbl = msg == WM_LBUTTONDBLCLK;
        ui.shift = (wp & MK_SHIFT) != 0; ui.ctrl = (wp & MK_CONTROL) != 0;
        present(); return 0;
    case WM_LBUTTONUP: ReleaseCapture(); ui.down = 0; ui.released = 1; present(); return 0;
    case WM_CAPTURECHANGED: if (ui.down) { ui.down = 0; need_frame = 1; } return 0;
    case WM_MOUSEWHEEL: {
        static int acc; /* precision touchpads send deltas below 120 */
        acc += GET_WHEEL_DELTA_WPARAM(wp);
        ui.wheel += acc / 120; acc %= 120; need_frame = 1; return 0;
    }
    case WM_SYSKEYDOWN:
        if (wp != VK_F10) break;
        /* fallthrough */
    case WM_KEYDOWN:
        if (wp == VK_SHIFT || wp == VK_CONTROL || wp == VK_MENU) return 0;
        flush_input();
        swallow_char = 0;
        /* AltGr arrives as Ctrl+Alt and types characters such as [ ] on many layouts. */
        if (GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) < 0) return 0;
        ui.key = (int)wp; ui.ctrl = GetKeyState(VK_CONTROL) < 0; ui.shift = GetKeyState(VK_SHIFT) < 0;
        swallow_char = app.screen != SCR_WORK || app.menu_open || ui.focus == FOCUS_NAV || ui.focus == FOCUS_NONE;
        present(); return 0;
    case WM_SYSKEYUP: if (wp == VK_F10) return 0; break;
    case WM_CHAR:
        if (swallow_char) { swallow_char = 0; return 0; }
        if (wp >= 32 && wp < 127) { if (ui.nchars == 63) present(); ui.chars[ui.nchars++] = (char)wp; need_frame = 1; }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            static const LPCWSTR c[] = {IDC_ARROW, IDC_IBEAM, IDC_HAND, IDC_SIZEWE, IDC_SIZENS};
            SetCursor(LoadCursorW(NULL, c[ui.cursor])); return TRUE;
        }
        break;
    case WM_DROPFILES: {
        wchar_t w[1024]; char p[2048];
        if (!in_frame && app.dbg) {
            in_frame = 1;
            UINT n = DragQueryFileW((HDROP)wp, 0, NULL, 0);
            if (n >= 1024 || (n && DragQueryFileW((HDROP)wp, 0, w, 1024) && !WideCharToMultiByte(CP_UTF8, 0, w, -1, p, sizeof p, NULL, NULL)))
                plat_error(TR("The file path is too long."));
            else if (n && (GetFileAttributesW(w) & FILE_ATTRIBUTE_DIRECTORY) && GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES)
                plat_error(TR("Drop a program file, not a folder."));
            else if (n) { app.menu_open = 0; app_open_path(p); }
            in_frame = 0; need_frame = 1;
        }
        DragFinish((HDROP)wp); return 0;
    }
    case WM_CLOSE:
        if (in_frame) return 0;
        in_frame = 1;
        { int ok = app_can_close(); in_frame = 0; ui.down = 0; need_frame = 1; if (ok) DestroyWindow(h); }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* Headless capture used for visual checks: --shot out.bmp [example] [view] [steps] [w] [h] [bottom|-1] [scale%] */
static int screenshot(int argc, char **argv) {
    r_init(argc > 9 ? iclamp(atoi(argv[9]), 75, 300) / 100.0f : 1); app_init();
    int w = argc > 6 ? iclamp(atoi(argv[6]), 640, 4096) : 1440, h = argc > 7 ? iclamp(atoi(argv[7]), 480, 4096) : 900;
    r_resize(w, h);
    ui.now = 10; ui.dt = 0.016; ui.mx = ui.my = -100;
    const char *what = argc > 3 ? argv[3] : "welcome";
    if (!strcmp(what, "boot")) { main_window_frame(); ui.now += 1.2; }
    else if (!strcmp(what, "welcome")) app.screen = SCR_WELCOME;
    else if (!strcmp(what, "tour")) { app_start_tour(); }
    else if (!strcmp(what, "menu")) { app_load_example(1); app.menu_open = 1; }
    else {
        for (int i = 0; i < z8_library_count(); i++) if (!strcmp(z8_library_get(i)->id, what)) app_load_example(i);
        int steps = argc > 5 ? atoi(argv[5]) : 0;
        if (steps < 0) z8_dbg_run_sync(DBG, 2000000);
        for (int i = 0; i < steps; i++) app_step(0);
        app.view = argc > 4 ? iclamp(atoi(argv[4]), 0, VIEW_COUNT - 1) : 0;
        if (argc > 8 && atoi(argv[8]) >= 0) { app.bottom = iclamp(atoi(argv[8]), 0, 3); app.side = SIDE_ISA; app.isa_sel = OP_MUL; }
        app.last_step_time = 0;
    }
    main_window_frame(); ui.now += 5; main_window_frame();
    return r_save_bmp(argv[2]) ? 0 : 1;
}

int main_window_run(int argc, char **argv) {
    z8_lang_set(Z8_LANG_ES); /* startup errors precede app_init */
    if (argc > 2 && !strcmp(argv[1], "--shot")) return screenshot(argc, argv);
    /* The manifest requests per-monitor v2 awareness; these cover hosts without it. */
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    typedef BOOL (WINAPI *SetCtx)(HANDLE);
    typedef UINT (WINAPI *GetDpi)(HWND);
    SetCtx set_ctx = (SetCtx)(void (*)(void))GetProcAddress(u32, "SetProcessDpiAwarenessContext");
    GetDpi get_dpi = (GetDpi)(void (*)(void))GetProcAddress(u32, "GetDpiForWindow");
    if (!set_ctx || !set_ctx((HANDLE)(INT_PTR)-4)) SetProcessDPIAware();
    HDC sdc = GetDC(NULL); UINT dpi = (UINT)GetDeviceCaps(sdc, LOGPIXELSX); ReleaseDC(NULL, sdc);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    r_init(scale_for(dpi, wa));
    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc; wc.style = CS_DBLCLKS; wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"FromZeroWindow";
    wc.hIcon = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    RegisterClassExW(&wc);
    int w = imin(S(1440), wa.right - wa.left), h = imin(S(900), wa.bottom - wa.top);
    r_resize(w, h);
    fz_hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, L"FROM ZERO", WS_OVERLAPPEDWINDOW,
                              wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2, w, h, NULL, NULL, wc.hInstance, NULL);
    if (!fz_hwnd) { plat_error(TR("Could not create the application window.")); return 1; }
    if (get_dpi && get_dpi(fz_hwnd) && get_dpi(fz_hwnd) != dpi) {
        set_scale(scale_for(get_dpi(fz_hwnd), wa));
        w = imin(S(1440), wa.right - wa.left); h = imin(S(900), wa.bottom - wa.top);
        SetWindowPos(fz_hwnd, NULL, wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    BOOL dark = TRUE; DwmSetWindowAttribute(fz_hwnd, 20, &dark, sizeof dark);
    app_init();
    char cfg[1024]; plat_settings_path(cfg, sizeof cfg);
    app_settings_open(cfg);
    if (argc > 1) { app.screen = SCR_WELCOME; app_open_path(argv[1]); }
    ShowWindow(fz_hwnd, w < S(1300) ? SW_MAXIMIZE : SW_SHOW);
    last_frame = plat_time();
    for (;;) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { app_shutdown(); r_shutdown(); return 0; }
            TranslateMessage(&m); DispatchMessageW(&m);
        }
        int busy = DBG->ex.state == EX_RUNNING || ui.animating;
        if (need_frame || busy) {
            double el = plat_time() - last_frame;
            if (need_frame || el >= 0.015) present();
            else MsgWaitForMultipleObjects(0, NULL, FALSE, 5, QS_ALLINPUT);
        } else WaitMessage();
    }
}
