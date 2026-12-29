#include "ui.h"
#include "platform/windows/win32_platform.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

UI ui;
static char last_tip[1024];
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

/* ---- keyboard navigation ---- */
#define NAV_MAX 1024
#define NAV_GROUPS 8
typedef struct { Rect r, vis; int group, idx, focus; char *field; } Stop;
static Stop stops[2][NAV_MAX];
static int nstops[2], cur_list;
static int nav_on, nav_group, nav_idx[NAV_GROUPS], nav_skip, nav_activate, nav_reveal;
static int sel_group = -1, sel_idx;
static Rect sel_rect;
static int sel_seen, scroll_dy, page_dy;
static Rect scroll_view, page_area;
static struct { Rect v; int *off; int max; } scrolls[16];
static int nscrolls;

void ui_begin(void) { ui.tip[0] = 0; ui.cursor = CUR_ARROW; ui.animating = 0; ui.blocked = 0; nav_on = 0; nav_skip = 0; nscrolls = 0; }

static int find_sel(void) {
    int p = cur_list ^ 1, last = -1;
    for (int i = 0; i < nstops[p]; i++) {
        Stop *s = &stops[p][i];
        if (ui.focus != FOCUS_NAV) {
            if (s->focus == ui.focus && (ui.focus != FOCUS_FIELD || ui.field == s->field)) return i;
        } else if (s->group == sel_group) {
            if (s->idx == sel_idx) return i;
            if (last < 0 || s->idx < sel_idx) last = i;
        }
    }
    return last;
}

static void select_stop(Stop *s) {
    sel_group = s->group; sel_idx = s->idx; nav_reveal = 1;
    if (s->focus == FOCUS_FIELD) { ui.focus = FOCUS_FIELD; ui.field = s->field; }
    else ui.focus = s->focus;
}

void ui_nav_begin(int enabled) {
    nav_group = 0; nav_activate = nav_reveal = sel_seen = 0;
    nav_on = enabled;
    if (!enabled) return; /* suspended: keep the selection for later */
    cur_list ^= 1;
    nstops[cur_list] = 0;
    memset(nav_idx, 0, sizeof nav_idx);
    if (ui.pressed && ui.focus == FOCUS_NAV) ui.focus = FOCUS_NONE;
    Stop *prev = stops[cur_list ^ 1];
    int n = nstops[cur_list ^ 1];
    if (!n) return;
    int at = ui.focus == FOCUS_NONE ? -1 : find_sel();
    if (ui.focus == FOCUS_NAV) {
        if (at < 0) { ui.focus = FOCUS_NONE; return; }
        sel_idx = prev[at].idx;
    }
    if (ui.key == K_TAB && (ui.ctrl || ui.focus != FOCUS_EDITOR)) {
        int dir = ui.shift ? -1 : 1, t;
        if (at < 0) t = dir > 0 ? 0 : n - 1;
        else {
            t = (at + dir + n) % n;
            if (ui.ctrl) {
                for (int k = 0; k < n && prev[t].group == prev[at].group; k++) t = (t + dir + n) % n;
                while (dir < 0 && t > 0 && prev[t - 1].group == prev[t].group) t--;
            }
        }
        select_stop(&prev[t]);
        ui.key = 0;
        return;
    }
    if (ui.focus != FOCUS_NAV || ui.ctrl) return;
    if (ui_key(K_ENTER) || ui_key(K_SPACE)) nav_activate = 1;
    else if (ui_key(K_ESC)) ui.focus = FOCUS_NONE;
    else if (ui.key == K_DOWN || ui.key == K_RIGHT || ui.key == K_UP || ui.key == K_LEFT) {
        int t = at + (ui.key == K_DOWN || ui.key == K_RIGHT ? 1 : -1);
        if (t >= 0 && t < n && prev[t].group == prev[at].group && prev[t].focus == FOCUS_NAV) select_stop(&prev[t]);
        ui.key = 0;
    } else if (ui.key == K_PGDN || ui.key == K_PGUP) {
        scroll_dy = (ui.key == K_PGDN ? 1 : -1) * S(160);
        scroll_view = prev[at].vis;
        ui.key = 0;
    }
    ui.nchars = 0;
}

void ui_nav_page(Rect area) {
    if (!nav_on || ui.ctrl || (ui.focus != FOCUS_NONE && ui.focus != FOCUS_NAV)) return;
    if (ui.key != K_PGDN && ui.key != K_PGUP) return;
    page_dy = (ui.key == K_PGDN ? 1 : -1) * imax(S(60), area.h * 3 / 4);
    page_area = area;
    ui.key = 0;
}

void ui_nav_group(int g) { nav_group = iclamp(g, 0, NAV_GROUPS - 1); }
void ui_nav_skip(int s) { nav_skip = s; }
void ui_nav_offset(int n) { nav_idx[nav_group] += n; }
int ui_nav_count(void) { return nstops[cur_list]; }
Rect ui_nav_rect(void) { return sel_seen ? sel_rect : rect(0, 0, 0, 0); }

static Rect overlap(Rect a, Rect b) {
    int x0 = imax(a.x, b.x), y0 = imax(a.y, b.y), x1 = imin(a.x + a.w, b.x + b.w), y1 = imin(a.y + a.h, b.y + b.h);
    return rect(x0, y0, imax(0, x1 - x0), imax(0, y1 - y0));
}

/* Returns 1 if this stop was activated from the keyboard. */
static int nav_stop(Rect r, int focus, char *field) {
    if (!nav_on || nav_skip || r.w <= 0 || r.h <= 0 || nstops[cur_list] >= NAV_MAX) return 0;
    Stop *s = &stops[cur_list][nstops[cur_list]++];
    s->r = r; s->vis = r_get_clip(); s->group = nav_group; s->idx = nav_idx[nav_group]++; s->focus = focus; s->field = field;
    if (ui.focus != FOCUS_NAV || focus != FOCUS_NAV || s->group != sel_group || s->idx != sel_idx) return 0;
    sel_rect = overlap(r, s->vis); sel_seen = 1;
    if (nav_reveal) {
        if (r.y < s->vis.y) scroll_dy = r.y - s->vis.y - S(8);
        else if (r.y + r.h > s->vis.y + s->vis.h) scroll_dy = r.y + r.h - s->vis.y - s->vis.h + S(8);
        scroll_view = s->vis;
    }
    return nav_activate;
}

void ui_nav_region(Rect r, int focus) { nav_stop(r, focus, NULL); }

static void nav_end(void) {
    if (nav_on) { /* order stops by group, keeping drawing order inside each */
        static Stop tmp[NAV_MAX];
        int n = nstops[cur_list], k = 0;
        for (int g = 0; g < NAV_GROUPS; g++)
            for (int i = 0; i < n; i++) if (stops[cur_list][i].group == g) tmp[k++] = stops[cur_list][i];
        memcpy(stops[cur_list], tmp, (size_t)n * sizeof *tmp);
    }
    if (page_dy) {
        int best = -1;
        for (int i = 0; i < nscrolls; i++) {
            Rect v = scrolls[i].v;
            if (scrolls[i].max > 0 && inside(page_area, v.x + v.w / 2, v.y + v.h / 2) &&
                (best < 0 || v.w * v.h > scrolls[best].v.w * scrolls[best].v.h)) best = i;
        }
        if (best >= 0) {
            *scrolls[best].off = iclamp(*scrolls[best].off + page_dy, 0, scrolls[best].max);
            ui.animating = 1;
        }
        page_dy = 0;
    }
    if (scroll_dy) {
        for (int i = 0; i < nscrolls; i++) {
            Rect v = scrolls[i].v;
            if (scrolls[i].max > 0 && v.y >= scroll_view.y - S(4) && v.y + v.h <= scroll_view.y + scroll_view.h + S(4) &&
                v.x >= scroll_view.x - S(4) && v.x + v.w <= scroll_view.x + scroll_view.w + S(4) &&
                (!sel_seen || nav_reveal || inside(v, sel_rect.x + sel_rect.w / 2, sel_rect.y + sel_rect.h / 2))) {
                *scrolls[i].off = iclamp(*scrolls[i].off + scroll_dy, 0, scrolls[i].max);
                ui.animating = 1;
                break;
            }
        }
        scroll_dy = 0;
    }
    if (nav_on && sel_seen && ui.focus == FOCUS_NAV && sel_rect.w > 0) {
        r_unclip();
        r_frame(sel_rect, 0xFFFFFF);
        r_frame(inset(sel_rect, 1), th.acc2);
        if (S(2) > 2) r_frame(inset(sel_rect, 2), th.acc2);
    }
}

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
    if (nav_stop(r, FOCUS_NAV, NULL)) return 1;
    return ui_mouse_clicked(r);
}
int ui_mouse_clicked(Rect r) {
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
    nav_stop(r, FOCUS_FIELD, buf);
    if (ui_mouse_clicked(r)) { ui_focus_field(buf); foc = 1; }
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
    if (nscrolls < 16) { scrolls[nscrolls].v = v; scrolls[nscrolls].off = off; scrolls[nscrolls++].max = max; }
    Rect track = rect(v.x + v.w - S(10), v.y, S(10), v.h);
    if (max > 0) {
        int th_h = imax(S(24), (int)((long long)v.h * v.h / content));
        if (ui_mouse_clicked(track)) ui.active = off;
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
    nav_end();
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
