#include "ui/application.h"
#include <stdio.h>
#include <string.h>

void draw_display(Rect r) {
    int sz = imin(r.w, r.h);
    int cell = imax(1, sz / 32);
    sz = cell * 32;
    Rect d = rect(r.x + (r.w - sz) / 2, r.y + (r.h - sz) / 2, sz, sz);
    r_fill(inset(d, -S(4)), 0x030504);
    r_frame(inset(d, -S(5)), th.line2);
    Color off = mix(0x030504, th.acc, .07f);
    int gap = cell >= 4 ? 1 : 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int on = z8_fb_get(CPU->io.fb, x, y);
            Rect c = rect(d.x + x * cell, d.y + y * cell, cell - gap, cell - gap);
            r_fill(c, on ? th.acc : off);
            if (on && cell >= 6) r_fill(inset(c, cell / 4), mix(th.acc, 0xFFFFFF, .35f));
        }
    if (app.view == VIEW_HW) ui_nav_region(d, FOCUS_TERM);
    if (ui_mouse_clicked(d)) ui.focus = FOCUS_TERM;
    if (ui.focus == FOCUS_TERM) r_corners(inset(d, -S(7)), S(8), th.acc);
}

static Color lvl(int l) { return l == LOG_ERR ? th.err : l == LOG_WARN ? th.acc2 : l == LOG_OK ? th.acc : th.dim; }

/* Scroll helper that sticks to the bottom. */
static void tail_scroll(Rect v, int *off, int content, int idx) {
    static int prev[4];
    if (*off >= prev[idx]) *off = content;
    ui_scroll(v, off, content);
    prev[idx] = imax(0, content - v.h);
}

static void terminal(Rect r) {
    Z8IO *io = &CPU->io;
    r_fill(r, 0x040706);
    int foc = ui.focus == FOCUS_TERM;
    ui_nav_region(r, FOCUS_TERM);
    if (ui_mouse_clicked(r)) { ui.focus = FOCUS_TERM; foc = 1; }
    int cw = r_cw(FONT_CODE), lh = r_lh(FONT_CODE) + S(3);
    int cols = imax(10, (r.w - S(34)) / cw);
    static int starts[Z8_TERM_CAP + 1], lens[Z8_TERM_CAP + 1];
    int n = 0, s = 0;
    for (int i = 0; i <= io->term_len; i++) {
        if (i == io->term_len || io->term[i] == '\n' || i - s == cols) {
            starts[n] = s; lens[n++] = i - s;
            s = (i < io->term_len && io->term[i] == '\n') ? i + 1 : i;
        }
    }
    int *off = &app.scroll[0];
    Rect v = inset(r, S(4));
    tail_scroll(v, off, n * lh + S(16), 0);
    r_clip(v);
    int x = r.x + S(12), y0 = r.y + S(10) - *off;
    for (int i = imax(0, *off / lh - 1); i < n && i * lh < *off + r.h; i++) {
        char line[512]; int L = imin(lens[i], 511);
        memcpy(line, io->term + starts[i], (size_t)L); line[L] = 0;
        if (app.crt) r_text_glow(FONT_CODE, x, y0 + i * lh, line, th.acc);
        else r_text(FONT_CODE, x, y0 + i * lh, line, th.acc);
    }
    if (CPU->waiting_input || foc) {
        Rect c = rect(x + lens[n - 1] * cw + 1, y0 + (n - 1) * lh, cw, r_lh(FONT_CODE));
        if (CPU->waiting_input) r_fill(c, th.acc3); else r_frame(c, mix(th.acc, 0, .5f));
    }
    if (!io->term_len && !CPU->waiting_input && !z8_exec_active(&DBG->ex))
        r_text(FONT_UI, x + S(16), y0, TR("Terminal output appears here. Press F5 to run."), th.faint);
    if (app.crt) { r_scanlines(v, 90); r_vignette(r); }
    r_unclip();
}

static void trace(Rect r) {
    Z8Trace *t = &DBG->trace;
    int lh = r_lh(FONT_UI) + S(4), cw = r_cw(FONT_UI);
    if (!t->count) { r_text(FONT_UI, r.x + S(12), r.y + S(10), TR("No instructions executed yet."), th.faint); return; }
    int *off = &app.scroll[1];
    tail_scroll(r, off, t->count * lh + S(8), 1);
    r_clip(r);
    ui_nav_offset(imax(0, *off / lh));
    for (int i = imax(0, *off / lh); i < t->count && i * lh < *off + r.h; i++) {
        const Z8TraceEntry *e = z8_trace_get(t, i);
        const Z8Activity *a = &e->act;
        int y = r.y + S(4) + i * lh - *off, x = r.x + S(12);
        Rect row = rect(r.x, y - S(2), r.w - S(10), lh);
        if (ui_hover(row)) r_fill(row, th.panel2);
        char ins[96], eff[128];
        if (a->uses & USE_IRQ) snprintf(ins, sizeof ins, "%s", TR("<interrupt>"));
        else z8_format_insn(&a->insn, DBG->prog, ins, sizeof ins);
        z8_describe_effects(a, eff, sizeof eff);
        r_textf(FONT_UI, x, y, th.faint, "%7llu", (unsigned long long)e->seq);
        r_textf(FONT_UI, x + 9 * cw, y, th.dim, "%04X", a->insn.addr);
        r_text_fit(FONT_UI, x + 15 * cw, y, 22 * cw, ins, th.acc);
        r_text(FONT_UI, x + 38 * cw, y, eff, th.text);
        if (ui_clicked(row)) {
            int l = z8_line_for_addr(DBG->prog, a->insn.addr);
            if (l) { app.view = VIEW_CODE; ed_goto(l, 1); }
        }
    }
    r_unclip();
}

static void messages(Rect r) {
    const Z8Program *p = app_view_prog();
    int lh = r_lh(FONT_UI) + S(6), x = r.x + S(12);
    int fault = CPU->fault != FAULT_NONE;
    int n = (p ? p->ndiags : 0);
    int *off = &app.scroll[2];
    ui_scroll(r, off, (n + fault + 1) * lh + S(10));
    r_clip(r);
    int y = r.y + S(8) - *off;
    if (fault) {
        r_textf(FONT_UI, x, y, th.err, TR("RUNTIME  %s: %s"), z8_fault_name(CPU->fault), CPU->fault_msg);
        y += lh;
    }
    if (!n && !fault) r_text(FONT_UI, x, y, p ? TR("No errors or warnings.") : TR("Assembling..."), th.dim);
    for (int i = 0; i < n; i++, y += lh) {
        const Z8Diag *d = &p->diags[i];
        Rect row = rect(r.x, y - S(3), r.w - S(10), lh);
        if (ui_hover(row)) { r_fill(row, th.panel2); ui.cursor = CUR_HAND; }
        r_text(FONT_BOLD, x, y, d->warning ? TR("WARN ") : "ERROR", d->warning ? th.acc2 : th.err);
        r_textf(FONT_UI, x + S(56), y, th.dim, "%4d:%-3d", d->line, d->col);
        r_text(FONT_UI, x + S(136), y, d->msg, th.text);
        if (ui_clicked(row)) { app.view = VIEW_CODE; ed_goto(d->line, d->col); ui.focus = FOCUS_EDITOR; }
    }
    r_unclip();
}

static void logview(Rect r) {
    int lh = r_lh(FONT_UI) + S(4);
    int *off = &app.scroll[3];
    tail_scroll(r, off, app.nlog * lh + S(12), 3);
    r_clip(r);
    for (int i = imax(0, *off / lh); i < app.nlog && i * lh < *off + r.h; i++)
        r_text(FONT_UI, r.x + S(12), r.y + S(6) + i * lh - *off, app.log[i].text, app.log[i].level == LOG_INFO ? th.text : lvl(app.log[i].level));
    r_unclip();
}

void panel_bottom(Rect r) {
    r_fill(r, th.inset);
    int bar = S(30);
    /* docked display */
    int dw = r.h;
    if (r.w > S(560) && app.view != VIEW_HW) {
        Rect d = rect(r.x + r.w - dw, r.y, dw, r.h);
        r_fill(d, th.panel); r_vline(d.x, d.y, d.h, th.line);
        draw_display(inset(d, S(14)));
        ui_tip(d, TR("32x32 display, framebuffer at 0xF000. %d pixels lit. Click to send keys to the machine."), z8_fb_count(CPU->io.fb));
        r.w -= dw;
    }
    r_fill(rect(r.x, r.y, r.w, bar), th.panel);
    r_hline(r.x, r.y, r.w, th.line); r_hline(r.x, r.y + bar - 1, r.w, th.line);
    const Z8Program *p = app_view_prog();
    int issues = (p ? p->ndiags : 0) + (CPU->fault != 0);
    char msg[32]; snprintf(msg, sizeof msg, issues ? TR("MESSAGES (%d)") : TR("MESSAGES"), issues);
    const char *tabs[] = {"TERMINAL", TR("TRACE"), msg, TR("LOG")};
    int x = r.x + S(6), pad = S(22);
    if (z8_lang() == Z8_LANG_ES) {
        int total = 0;
        for (int i = 0; i < 4; i++) total += r_text_w(FONT_UI, tabs[i]);
        pad = iclamp((r.w - total - S(12)) / 4, S(6), S(22));
    }
    for (int i = 0; i < 4; i++) {
        int w = r_text_w(FONT_UI, tabs[i]) + pad;
        if (ui_tab(rect(x, r.y + 1, w, bar - 1), tabs[i], app.bottom == i)) app.bottom = i;
        if (i == BOT_MSG && issues) r_circle(x + w - S(6), r.y + S(9), S(3), (p && !p->errors && !CPU->fault) ? th.acc2 : th.err);
        x += w;
    }
    const char *hint = CPU->waiting_input ? TR("WAITING FOR INPUT - type here") : ui.focus == FOCUS_TERM ? TR("keyboard -> ZERO-8") : "";
    if (app.bottom == BOT_TERM && x + r_text_w(FONT_SMALL, hint) + S(20) < r.x + r.w)
        r_text_r(FONT_SMALL, r.x + r.w - S(12), r.y + (bar - r_lh(FONT_SMALL)) / 2, hint, CPU->waiting_input ? th.acc3 : th.dim);
    Rect body = rect(r.x, r.y + bar, r.w, r.h - bar);
    switch (app.bottom) {
    case BOT_TERM: terminal(body); break;
    case BOT_TRACE: trace(body); break;
    case BOT_MSG: messages(body); break;
    default: logview(body);
    }
}
