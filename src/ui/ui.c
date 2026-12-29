#include "ui.h"
#include "platform/windows/win32_platform.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

UI ui;
static char last_tip[512];
static double tip_since;
static int tip_x, tip_y;

const char *fmt(const char *f, ...) {
    static char bufs[8][512]; static int i;
    char *b = bufs[i++ & 7];
    va_list ap; va_start(ap, f); vsnprintf(b, 512, f, ap); va_end(ap);
    return b;
}
void bin8(uint8_t v, char o[9]) { for (int i = 0; i < 8; i++) o[i] = (v >> (7 - i) & 1) ? '1' : '0'; o[8] = 0; }

int parse_hex(const char *s, int max) {
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    if (!*s) return -1;
    int v = 0;
    for (; *s; s++) {
        int c = *s, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        v = v * 16 + d;
        if (v > max) return -1;
    }
    return v;
}

void ui_begin(void) { ui.tip[0] = 0; ui.cursor = CUR_ARROW; ui.animating = 0; ui.blocked = 0; }

float ui_approach(float v, float t, float speed) {
    float k = (float)ui.dt * speed;
    if (k > 1) k = 1;
    v += (t - v) * k;
    if (v - t < 0.01f && t - v < 0.01f) return t;
    ui.animating = 1;
    return v;
}

int ui_hover(Rect r) { return !ui.blocked && inside(r, ui.mx, ui.my) && inside(r_get_clip(), ui.mx, ui.my); }
int ui_clicked(Rect r) {
    if (ui.pressed && !ui.active && ui_hover(r)) { ui.pressed = 0; return 1; }
    return 0;
}
int ui_key(int k) { if (ui.key == k) { ui.key = 0; return 1; } return 0; }
int ui_keymod(int k, int c, int s) { if (ui.key == k && ui.ctrl == c && ui.shift == s) { ui.key = 0; return 1; } return 0; }

void ui_tip(Rect r, const char *f, ...) {
    if (ui.active || !ui_hover(r)) return;
    va_list ap; va_start(ap, f); vsnprintf(ui.tip, sizeof ui.tip, f, ap); va_end(ap);
}

int ui_button(Rect r, const char *label, int style) {
    int dis = style & BTN_DISABLED; style &= 15;
    if (ui.observe) ui.observe(r, label, !dis);
    int hov = !dis && ui_hover(r);
    Color fg = th.text, bg = th.panel2, bd = th.line2;
    if (style == BTN_PRIMARY) { fg = th.bg; bg = hov ? mix(th.acc, 0xFFFFFF, .2f) : th.acc; bd = bg; }
    else if (style == BTN_ACTIVE) { fg = th.acc; bg = mix(th.panel, th.acc, .16f); bd = mix(th.panel, th.acc, .6f); }
    else if (style == BTN_GHOST) { fg = hov ? th.text : th.dim; bg = hov ? th.panel2 : th.panel; bd = hov ? th.line2 : bg; }
    else if (hov) { bg = mix(th.panel2, th.acc, .12f); bd = mix(th.line2, th.acc, .6f); }
    if (dis) { fg = th.faint; bg = th.panel; bd = th.line; }
    if (style != BTN_GHOST || hov) { r_fill(r, bg); r_frame(r, bd); }
    r_text_c(style == BTN_PRIMARY ? FONT_BOLD : FONT_UI, r, label, fg);
    if (hov) ui.cursor = CUR_HAND;
    return !dis && ui_clicked(r);
}

int ui_tab(Rect r, const char *label, int active) {
    int hov = ui_hover(r);
    if (ui.observe) ui.observe(r, label, 1);
    if (hov && !active) r_fill(r, th.panel2);
    r_text_c(FONT_UI, r, label, active ? th.acc : hov ? th.text : th.dim);
    if (active) r_fill(rect(r.x + S(6), r.y + r.h - S(2), r.w - S(12), S(2)), th.acc);
    if (hov) ui.cursor = CUR_HAND;
    return ui_clicked(r);
}

void ui_focus_field(char *buf) { ui.focus = FOCUS_FIELD; ui.field = buf; }

int ui_field(Rect r, char *buf, int cap, const char *ph) {
    int foc = ui.focus == FOCUS_FIELD && ui.field == buf, ret = 0;
    if (ui.observe) ui.observe(r, ph, 1);
    if (ui_hover(r)) ui.cursor = CUR_IBEAM;
    if (ui_clicked(r)) { ui_focus_field(buf); foc = 1; }
    if (foc) {
        int n = (int)strlen(buf);
        for (int i = 0; i < ui.nchars; i++) if (n < cap - 1) buf[n++] = ui.chars[i];
        ui.nchars = 0;
        if (ui_key(K_BACK) && n) n--;
        buf[n] = 0;
        if (ui_keymod('V', 1, 0)) {
            char *c = plat_clipboard_get();
            if (c) { for (char *p = c; *p && *p != '\r' && *p != '\n' && n < cap - 1; p++) buf[n++] = *p; buf[n] = 0; free(c); }
        }
        if (ui_key(K_ENTER)) ret = 1;
        if (ui_key(K_ESC)) { ui.focus = FOCUS_NONE; foc = 0; }
    }
    r_fill(r, th.inset);
    r_frame(r, foc ? th.acc : th.line2);
    int ty = r.y + (r.h - r_lh(FONT_UI)) / 2, cw = r_cw(FONT_UI);
    int n = (int)strlen(buf), vis = imax(1, (r.w - S(14)) / cw);
    const char *s = n > vis ? buf + n - vis : buf;
    if (!n && !foc) r_text_fit(FONT_UI, r.x + S(7), ty, r.w - S(10), ph, th.faint);
    int w = r_text(FONT_UI, r.x + S(7), ty, s, th.text);
    if (foc) r_fill(rect(r.x + S(7) + w, ty, imax(1, S(1.5f)), r_lh(FONT_UI)), th.acc);
    return ret;
}

void ui_scroll(Rect v, int *off, int content) {
    int max = imax(0, content - v.h);
    if (ui.wheel && ui_hover(v)) { *off -= ui.wheel * S(60); ui.wheel = 0; }
    Rect track = rect(v.x + v.w - S(10), v.y, S(10), v.h);
    if (max > 0) {
        int th_h = imax(S(24), (int)((long long)v.h * v.h / content));
        if (ui_clicked(track)) ui.active = off;
        if (ui.active == off) *off = (int)((long long)(ui.my - v.y - th_h / 2) * max / imax(1, v.h - th_h));
        *off = iclamp(*off, 0, max);
        int ty = v.y + (int)((long long)(v.h - th_h) * *off / max);
        r_fill(rect(track.x + S(4), ty, S(4), th_h), ui.active == off || ui_hover(track) ? th.dim : th.line2);
    }
    *off = iclamp(*off, 0, max);
}

void ui_label(int x, int y, const char *s) { r_text(FONT_SMALL, x, y, s, th.dim); }

void ui_section(Rect r, const char *title) {
    int w = r_text(FONT_SMALL, r.x, r.y, title, th.dim);
    r_hline(r.x + w + S(8), r.y + r_lh(FONT_SMALL) / 2, r.w - w - S(8), th.line);
}

void ui_end(void) {
    if (!ui.down) ui.active = NULL;
    if (strcmp(last_tip, ui.tip)) { strcpy(last_tip, ui.tip); tip_since = ui.now; tip_x = ui.mx; tip_y = ui.my; }
    if (ui.pressed) tip_since = ui.now + 5;
    if (ui.tip[0]) {
        if (ui.now - tip_since > 0.45) {
            int w = imin(S(340), r_text_w(FONT_UI, ui.tip) + r_cw(FONT_UI));
            int h = r_wrap(FONT_UI, 0, 0, w, ui.tip, 0, 0);
            Rect b = rect(tip_x + S(12), tip_y + S(20), w + S(20), h + S(12));
            if (b.x + b.w > g_w - 4) b.x = g_w - b.w - 4;
            if (b.y + b.h > g_h - 4) b.y = tip_y - b.h - S(8);
            r_fill_a(rect(b.x + 3, b.y + 3, b.w, b.h), 0, 120);
            r_fill(b, mix(th.panel2, th.line, .5f));
            r_frame(b, th.line2);
            r_fill(rect(b.x, b.y, S(2), b.h), th.acc);
            r_wrap(FONT_UI, b.x + S(10), b.y + S(8), w, ui.tip, th.text, 1);
        } else ui.animating = 1;
    }
    ui.pressed = ui.released = ui.dbl = ui.rpressed = ui.wheel = ui.key = ui.nchars = 0;
}
