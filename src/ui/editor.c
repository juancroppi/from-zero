#include "editor.h"
#include "ui.h"
#include "core/isa.h"
#include "assembler/disassembler.h"
#include "assembler/lexer.h"
#include "platform/windows/win32_platform.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *buf;
static int len, cap, cur, anchor, version;
static int *lines, nlines, lcap;
static int scroll_y, scroll_x, want_col = -1, follow, view_h = 400, line_h = 20;
int ed_breaks[ED_MAX_BREAKS], ed_nbreaks, ed_breaks_changed;

typedef struct { char *text; int cur; int moved; int nbreaks; int breaks[ED_MAX_BREAKS]; } Snap;
#define UNDO 100
#define UNDO_BYTES (32 * 1024 * 1024)

static void *xrealloc(void *p, size_t n) { void *r = realloc(p, n); if (!r) abort(); return r; }
static void *xmalloc(size_t n) { return xrealloc(NULL, n); }
static Snap undo[UNDO], redo[UNDO];
static int nundo, nredo, last_kind;

static void reindex(void) {
    nlines = 0;
    for (int i = -1; i < len; i++) {
        if (i >= 0 && buf[i] != '\n') continue;
        if (nlines == lcap) { lcap = lcap ? lcap * 2 : 256; lines = xrealloc(lines, (size_t)lcap * sizeof *lines); }
        lines[nlines++] = i + 1;
    }
}
static void reserve(int n) { if (n + 1 > cap) { cap = (n + 1) * 2; buf = xrealloc(buf, (size_t)cap); } }
static int line_of(int pos) {
    int lo = 0, hi = nlines - 1;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (lines[m] <= pos) lo = m; else hi = m - 1; }
    return lo;
}
static int line_end(int l) { return l + 1 < nlines ? lines[l + 1] - 1 : len; }
static int line_len(int l) { return line_end(l) - lines[l]; }

static void clear_snaps(Snap *s, int *n) { while (*n) free(s[--*n].text); }
static void push_snap(Snap *s, int *n) {
    int limit = imax(4, imin(UNDO, UNDO_BYTES / (len + 1)));
    while (*n >= limit) { free(s[0].text); memmove(s, s + 1, (size_t)(*n - 1) * sizeof *s); (*n)--; }
    Snap *k = &s[(*n)++];
    k->text = xmalloc((size_t)len + 1); memcpy(k->text, buf, (size_t)len + 1); k->cur = cur;
    k->moved = 0; k->nbreaks = ed_nbreaks; memcpy(k->breaks, ed_breaks, sizeof ed_breaks);
}
static void restore(Snap *from, int *nf, Snap *to, int *nt) {
    if (!*nf) return;
    push_snap(to, nt);
    Snap s = from[--*nf];
    if (s.moved) { to[*nt - 1].moved = 1; ed_nbreaks = s.nbreaks; memcpy(ed_breaks, s.breaks, sizeof ed_breaks); ed_breaks_changed = 1; }
    len = (int)strlen(s.text); reserve(len); memcpy(buf, s.text, (size_t)len + 1); free(s.text);
    cur = anchor = s.cur; reindex(); version++; follow = 1; last_kind = 0;
}

void ed_set_text(const char *s) {
    len = (int)strlen(s); reserve(len); memcpy(buf, s, (size_t)len + 1);
    cur = anchor = scroll_x = scroll_y = 0; want_col = -1; last_kind = 0;
    clear_snaps(undo, &nundo); clear_snaps(redo, &nredo);
    ed_nbreaks = 0; reindex(); version++;
}
void ed_free(void) {
    clear_snaps(undo, &nundo); clear_snaps(redo, &nredo);
    free(buf); free(lines); buf = NULL; lines = NULL; len = cap = nlines = lcap = 0;
}
const char *ed_text(void) { return buf; }
int ed_version(void) { return version; }
int ed_line_count(void) { return nlines; }
int ed_cursor_line(void) { return line_of(cur) + 1; }
int ed_cursor_col(void) { return cur - lines[line_of(cur)] + 1; }

void ed_goto(int line, int col) {
    int l = iclamp(line - 1, 0, nlines - 1);
    cur = anchor = lines[l] + iclamp(col - 1, 0, line_len(l));
    follow = 1;
}
void ed_reveal(int line) {
    int y = (line - 1) * line_h;
    if (y < scroll_y + line_h || y > scroll_y + view_h - 2 * line_h) scroll_y = imax(0, y - view_h / 3);
}

int ed_has_break(int line) { for (int i = 0; i < ed_nbreaks; i++) if (ed_breaks[i] == line) return 1; return 0; }
void ed_toggle_break(int line) {
    ed_breaks_changed = 1;
    for (int i = 0; i < nundo; i++) undo[i].moved = 0;
    for (int i = 0; i < nredo; i++) redo[i].moved = 0;
    for (int i = 0; i < ed_nbreaks; i++) if (ed_breaks[i] == line) { ed_breaks[i] = ed_breaks[--ed_nbreaks]; return; }
    if (ed_nbreaks < ED_MAX_BREAKS) ed_breaks[ed_nbreaks++] = line;
}

static void replace(int a, int b, const char *s, int n, int kind) {
    if (kind == 0 || kind != last_kind) push_snap(undo, &nundo);
    last_kind = kind;
    clear_snaps(redo, &nredo);
    int l = line_of(a) + 1, delta = 0;
    for (int i = a; i < b; i++) delta -= buf[i] == '\n';
    for (int i = 0; i < n; i++) delta += s[i] == '\n';
    if (delta) {
        int at_start = a == lines[l - 1];
        for (int i = 0; i < ed_nbreaks; i++)
            if (ed_breaks[i] > l || (at_start && delta > 0 && ed_breaks[i] == l)) {
                ed_breaks[i] += delta;
                if (ed_breaks[i] < l) ed_breaks[i] = l;
            }
        if (ed_nbreaks && nundo) undo[nundo - 1].moved = 1;
        ed_breaks_changed = 1;
    }
    reserve(len + n - (b - a));
    memmove(buf + a + n, buf + b, (size_t)(len - b) + 1);
    memcpy(buf + a, s, (size_t)n);
    len += n - (b - a);
    cur = anchor = a + n;
    reindex(); version++; follow = 1; want_col = -1;
}
static void ins(const char *s, int n, int kind) { replace(imin(cur, anchor), imax(cur, anchor), s, n, cur == anchor ? kind : 0); }
void ed_insert(const char *s) { ins(s, (int)strlen(s), 0); }

static int isw(int c) { return isalnum(c) || c == '_'; }
static int word_left(int p) { while (p > 0 && buf[p - 1] == ' ') p--; if (p > 0 && !isw((unsigned char)buf[p - 1])) return p - 1; while (p > 0 && isw((unsigned char)buf[p - 1])) p--; return p; }
static int word_right(int p) { if (p < len && !isw((unsigned char)buf[p]) && buf[p] != ' ') return p + 1; while (p < len && isw((unsigned char)buf[p])) p++; while (p < len && buf[p] == ' ') p++; return p; }

void ed_word_at_cursor(char *o, int n) {
    int a = cur, b = cur;
    while (a > 0 && isw((unsigned char)buf[a - 1])) a--;
    while (b < len && isw((unsigned char)buf[b])) b++;
    snprintf(o, (size_t)n, "%.*s", b - a, buf + a);
}
void ed_mnemonic_at_cursor(char *o, int n) {
    int l = line_of(cur), p = lines[l], e = line_end(l);
    o[0] = 0;
    for (int k = 0; k < 2; k++) {
        while (p < e && buf[p] == ' ') p++;
        int s = p;
        while (p < e && isw((unsigned char)buf[p])) p++;
        if (p < e && buf[p] == ':') { p++; continue; }
        snprintf(o, (size_t)n, "%.*s", p - s, buf + s);
        return;
    }
}

static void move_to(int p, int keep) { cur = iclamp(p, 0, len); if (!keep) anchor = cur; follow = 1; last_kind = 0; }
static void move_lines(int d) {
    int l = line_of(cur);
    if (want_col < 0) want_col = cur - lines[l];
    int t = l + d;
    if (t < 0) { move_to(0, ui.shift); return; }
    if (t >= nlines) { move_to(len, ui.shift); return; }
    move_to(lines[t] + imin(want_col, line_len(t)), ui.shift);
}

static void toggle_comment(void) {
    int l0 = line_of(imin(cur, anchor)), l1 = line_of(imax(cur, anchor));
    int a = lines[l0], b = line_end(l1);
    char *o = xmalloc((size_t)(b - a) + 2 * (size_t)(l1 - l0 + 1) + 1); int k = 0;
    int p0 = a; while (p0 < b && buf[p0] == ' ') p0++;
    int remove = p0 < b && buf[p0] == ';';
    for (int l = l0; l <= l1; l++) {
        int s = lines[l], e = line_end(l);
        if (remove) {
            while (s < e && buf[s] == ' ') o[k++] = buf[s++];
            if (s < e && buf[s] == ';') { s++; if (s < e && buf[s] == ' ') s++; }
        } else if (e > s) { o[k++] = ';'; o[k++] = ' '; }
        memcpy(o + k, buf + s, (size_t)(e - s)); k += e - s;
        if (l < l1) o[k++] = '\n';
    }
    replace(a, b, o, k, 0);
    if (l1 > l0) anchor = a;
    free(o);
}

static void handle_keys(void) {
    int a = imin(cur, anchor), b = imax(cur, anchor), l = line_of(cur);
    if (ui.nchars) { ins(ui.chars, ui.nchars, 1); ui.nchars = 0; return; }
    int k = ui.key;
    if (!k) return;
    if (k != K_UP && k != K_DOWN && k != K_PGUP && k != K_PGDN) want_col = -1;
    int page = imax(1, view_h / line_h - 1);
    if (ui.ctrl) {
        switch (k) {
        case 'A': anchor = 0; cur = len; break;
        case 'C': case 'X':
            if (a == b) { a = lines[l]; b = imin(len, line_end(l) + 1); }
            plat_clipboard_set(buf + a, b - a);
            if (k == 'X') replace(a, b, "", 0, 0);
            break;
        case 'V': {
            char *c = plat_clipboard_get();
            if (c) {
                int n = (int)strlen(c), m = 0; char *o = xmalloc((size_t)n * 4 + 1);
                for (int i = 0; i < n; i++) {
                    unsigned char ch = (unsigned char)c[i];
                    if (ch == '\t') { memcpy(o + m, "    ", 4); m += 4; }
                    else if (ch == '\n' || (ch >= 32 && ch < 127)) o[m++] = (char)ch;
                }
                ins(o, m, 0); free(o); free(c);
            }
            break;
        }
        case 'Z': if (ui.shift) restore(redo, &nredo, undo, &nundo); else restore(undo, &nundo, redo, &nredo); break;
        case 'Y': restore(redo, &nredo, undo, &nundo); break;
        case 'D': {
            int s = lines[l], n = line_len(l), col = cur - s;
            char *o = xmalloc((size_t)n + 1); o[0] = '\n'; memcpy(o + 1, buf + s, (size_t)n);
            replace(s + n, s + n, o, n + 1, 0); free(o);
            cur = anchor = s + n + 1 + col; break;
        }
        case 0xBF: toggle_comment(); break; /* VK_OEM_2 '/' */
        case K_LEFT: move_to(word_left(cur), ui.shift); break;
        case K_RIGHT: move_to(word_right(cur), ui.shift); break;
        case K_HOME: move_to(0, ui.shift); break;
        case K_END: move_to(len, ui.shift); break;
        case K_BACK: if (a == b) a = word_left(cur); if (a != b) replace(a, b, "", 0, 0); break;
        default: return;
        }
        ui.key = 0; return;
    }
    switch (k) {
    case K_LEFT: move_to(a != b && !ui.shift ? a : cur - 1, ui.shift); break;
    case K_RIGHT: move_to(a != b && !ui.shift ? b : cur + 1, ui.shift); break;
    case K_UP: move_lines(-1); break;
    case K_DOWN: move_lines(1); break;
    case K_PGUP: move_lines(-page); break;
    case K_PGDN: move_lines(page); break;
    case K_HOME: { int s = lines[l], p = s; while (buf[p] == ' ') p++; move_to(cur == p ? s : p, ui.shift); break; }
    case K_END: move_to(line_end(l), ui.shift); break;
    case K_BACK:
        if (a != b) replace(a, b, "", 0, 0);
        else if (cur > 0) {
            int n = 1, col = cur - lines[l], blank = col > 0;
            for (int i = lines[l]; i < cur; i++) if (buf[i] != ' ') blank = 0;
            if (blank) n = (col - 1) % 4 + 1;
            replace(cur - n, cur, "", 0, 2);
        }
        break;
    case K_DEL: if (a != b) replace(a, b, "", 0, 0); else if (cur < len) replace(cur, cur + 1, "", 0, 2); break;
    case K_ENTER: {
        char t[80]; int n = 0, s = lines[line_of(a)];
        t[n++] = '\n';
        while (buf[s + n - 1] == ' ' && s + n - 1 < a && n < 60) t[n++] = ' ';
        if (n == 1 && a > s && buf[a - 1] == ':') { memcpy(t + 1, "    ", 4); n += 4; }
        ins(t, n, 0); break;
    }
    case K_TAB: ins("    ", 4 - (a - lines[line_of(a)]) % 4, 0); break;
    case K_ESC: if (a == b) ui.focus = FOCUS_NONE; anchor = cur; return;
    default: return;
    }
    ui.key = 0;
}

static void highlight(int x, int y, const char *s, int n) {
    int cw = r_cw(FONT_CODE), i = 0, seen_head = 0;
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        int st = i; Color col = th.text;
        if (c == ' ') { i++; continue; }
        if (c == ';') { r_textn(FONT_CODE, x + i * cw, y, s + i, n - i, mix(th.faint, th.dim, .55f)); return; }
        if (c == '"' || c == '\'') {
            i++;
            while (i < n && s[i] != c) { if (s[i] == '\\') i++; i++; }
            i = imin(n, i + 1); col = mix(th.acc2, th.text, .35f);
        } else if (isalpha(c) || c == '_' || c == '.') {
            while (i < n && (isw((unsigned char)s[i]) || s[i] == '.')) i++;
            char w[64]; snprintf(w, sizeof w, "%.*s", i - st, s + st);
            if (c == '.') { col = th.acc3; seen_head = 1; }
            else if (!seen_head && i < n && s[i] == ':') col = th.acc2;
            else if (!seen_head) { seen_head = 1; col = z8_isa_is_mnemonic(w) ? th.acc : th.acc2; }
            else if (i - st == 1 && toupper(c) >= 'A' && toupper(c) <= 'D') col = th.acc3;
            else col = th.text;
        } else if (isdigit(c) || c == '$') {
            i++;
            while (i < n && isw((unsigned char)s[i])) i++;
            col = mix(th.acc2, th.err, .3f);
        } else { i++; col = th.dim; }
        r_textn(FONT_CODE, x + st * cw, y, s + st, i - st, col);
    }
}

static const Z8Diag *diag_at(const Z8Program *p, int line) {
    if (!p) return NULL;
    for (int i = 0; i < p->ndiags; i++) if (p->diags[i].line == line) return &p->diags[i];
    return NULL;
}

void ed_draw(Rect r, const EdView *v) {
    int cw = r_cw(FONT_CODE);
    line_h = r_lh(FONT_CODE) + S(6);
    view_h = r.h;
    int focused = ui.focus == FOCUS_EDITOR;
    if (focused) handle_keys();

    r_fill(r, th.inset);
    int gut = S(26) + 4 * r_cw(FONT_SMALL) + S(10);
    int bytes_w = v->show_bytes && r.w > S(520) ? 17 * r_cw(FONT_SMALL) + S(16) : 0;
    Rect text = rect(r.x + gut, r.y, r.w - gut - bytes_w - S(10), r.h);
    int pad = S(8), tx = text.x + S(8);

    int cl = line_of(cur);
    if (follow) {
        int y = cl * line_h;
        if (y < scroll_y) scroll_y = y;
        if (y + line_h + pad * 2 > scroll_y + r.h) scroll_y = y + line_h + pad * 2 - r.h;
        int x = (cur - lines[cl]) * cw;
        if (x < scroll_x) scroll_x = imax(0, x - 8 * cw);
        if (x > scroll_x + text.w - 3 * cw) scroll_x = x - text.w + 8 * cw;
        follow = 0;
    }
    int content = nlines * line_h + r.h / 2;
    r_fill(rect(r.x, r.y, gut, r.h), th.panel);
    r_vline(r.x + gut - 1, r.y, r.h, th.line);
    if (bytes_w) { r_fill(rect(text.x + text.w, r.y, bytes_w + S(10), r.h), mix(th.inset, th.panel, .6f)); r_vline(text.x + text.w, r.y, r.h, th.line); }
    ui_scroll(r, &scroll_y, content);

    /* mouse */
    int my = ui.my - r.y - pad + scroll_y, mx = ui.mx - tx + scroll_x + cw / 2;
    int ml = my < 0 ? 0 : imin(my / line_h, nlines - 1);
    int mc = mx < 0 ? 0 : imin(mx / cw, line_len(ml));
    Rect gr = rect(r.x, r.y, gut, r.h);
    ui_nav_region(r, FOCUS_EDITOR);
    if (ui_hover(gr)) {
        ui.cursor = CUR_HAND;
        const Z8Diag *d = diag_at(v->prog, ml + 1);
        if (d) ui_tip(gr, TR("Line %d: %s"), ml + 1, d->msg); else ui_tip(gr, TR("Click to toggle a breakpoint (F9)"));
        if (ui_mouse_clicked(gr)) ed_toggle_break(ml + 1);
    }
    if (ui_hover(text)) ui.cursor = CUR_IBEAM;
    if (ui_mouse_clicked(text)) {
        ui.focus = FOCUS_EDITOR; focused = 1; want_col = -1;
        int p = lines[ml] + mc;
        if (ui.dbl) {
            int a = p, b = p;
            while (a > 0 && isw((unsigned char)buf[a - 1])) a--;
            while (b < len && isw((unsigned char)buf[b])) b++;
            anchor = a; cur = b;
        } else { move_to(p, ui.shift); follow = 0; ui.active = &buf; }
    }
    if (ui.active == &buf) {
        cur = lines[ml] + mc;
        if (ui.my < r.y) { scroll_y -= line_h / 2; ui.animating = 1; }
        if (ui.my > r.y + r.h) { scroll_y += line_h / 2; ui.animating = 1; }
    }

    cl = line_of(cur);
    int a = imin(cur, anchor), b = imax(cur, anchor);
    int first = imax(0, scroll_y / line_h), last = imin(nlines - 1, (scroll_y + r.h) / line_h);
    r_clip(r);
    for (int l = first; l <= last; l++) {
        int y = r.y + pad + l * line_h - scroll_y, ty = y + S(3), sy = y + (line_h - r_lh(FONT_SMALL)) / 2;
        int ln = l + 1, s = lines[l], n = line_len(l);
        const Z8Diag *d = diag_at(v->prog, ln);
        Rect row = rect(text.x, y, r.w - gut, line_h);
        int exec = ln == v->exec_line;
        Color ec = ln == v->fault_line ? th.err : th.acc2;
        if (exec || ln == v->fault_line) { r_fill_a(row, ec, 38); r_fill(rect(text.x, y, S(2), line_h), ec); }
        else if (d) r_fill_a(row, d->warning ? th.acc2 : th.err, 22);
        else if (l == cl && focused) r_fill(rect(text.x, y, text.w, line_h), mix(th.inset, th.panel2, .8f));

        int gx = r.x + S(12), gy = y + line_h / 2;
        if (ed_has_break(ln)) { r_glow(gx, gy, S(11), th.err, 70); r_circle(gx, gy, S(5), th.err); }
        else if (d) r_fill(rect(gx - S(3), gy - S(3), S(6), S(6)), d->warning ? th.acc2 : th.err);
        else if (ui_hover(gr) && ml == l) r_circle(gx, gy, S(5), mix(th.panel, th.err, .35f));
        if (exec) r_tri(gx - S(3), gy, S(8), 0, ec);
        r_text_r(FONT_SMALL, r.x + gut - S(10), sy, fmt("%d", ln), exec ? ec : l == cl ? th.text : th.faint);

        if (bytes_w) {
            const Z8Listing *li = z8_listing_for_line(v->prog, ln);
            if (li) {
                char hx[16]; z8_format_bytes(v->prog->image + li->addr, imin(4, li->len), hx, sizeof hx);
                int bx = text.x + text.w + S(10);
                r_textf(FONT_SMALL, bx, sy, th.faint, "%04X", li->addr);
                r_text(FONT_SMALL, bx + 5 * r_cw(FONT_SMALL), sy, hx, exec ? ec : li->is_code ? th.dim : mix(th.acc3, th.faint, .5f));
            }
        }

        r_clip(rect(text.x, r.y, text.w, r.h));
        int x0 = tx - scroll_x;
        if (a != b && a <= s + n && b > s) {
            int sa = imax(a, s) - s, sb = imin(b, s + n) - s;
            r_fill(rect(x0 + sa * cw, y, (sb - sa) * cw + (b > s + n ? cw / 2 : 0), line_h), th.sel);
        }
        highlight(x0, ty, buf + s, n);
        if (d) {
            Color dc = d->warning ? th.acc2 : th.err;
            int ux = x0 + (d->col - 1) * cw, uw = imax(1, d->len) * cw;
            for (int i = 0; i < uw; i += 2) r_fill(rect(ux + i, y + line_h - 3 + (i / 2 & 1), 2, 1), dc);
            r_text(FONT_SMALL, x0 + (n + 4) * cw, sy, d->msg, mix(dc, th.inset, .2f));
        }
        if (l == cl && focused) r_fill(rect(x0 + (cur - s) * cw, y + S(2), imax(2, S(2)), line_h - S(4)), th.acc);
        r_clip(r);
    }
    r_unclip();
}
