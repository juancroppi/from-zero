#include "ui/application.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Color region_color(Z8RegionId id) {
    switch (id) {
    case REG_RAM: return mix(th.dim, th.acc3, .3f);
    case REG_STACK: return th.acc3;
    case REG_PROGRAM: return th.acc;
    case REG_EXPANSION: return mix(th.acc, th.acc3, .5f);
    case REG_FB: case REG_MMIO: return th.acc2;
    case REG_ROM: return mix(th.err, th.acc2, .4f);
    default: return th.line;
    }
}

static void select_addr(int a) { app.mem_sel = a & 0xFFFF; app.mem_nibble = 0; }

/* Query: 0x1234 / 1234 / label jumps; "text" or "DE AD BE EF" searches. */
static void query(const char *in) {
    char buf[64]; snprintf(buf, sizeof buf, "%s", in);
    char *q = buf;
    while (*q == ' ') q++;
    for (size_t k = strlen(q); k && q[k - 1] == ' '; k--) q[k - 1] = 0;
    if (!*q) return;
    uint8_t pat[64]; int n = 0;
    if (*q == '"') {
        for (q++; *q && *q != '"' && n < 64; q++) pat[n++] = (uint8_t)*q;
    } else {
        const Z8Symbol *s = DBG->prog ? z8_find_symbol(DBG->prog, q) : NULL;
        if (s) { app_mem_goto((int)s->value); app.mem_follow = 0; return; }
        if (strchr(q, ' ')) {
            char *c = q;
            while (*c && n < 64) {
                char *e = strchr(c, ' ');
                if (e) *e++ = 0;
                int v = parse_hex(c, 255);
                if (v < 0) { app_log(LOG_WARN, TR("Search bytes as hex pairs, e.g. 4A 00 FF")); return; }
                pat[n++] = (uint8_t)v;
                if (!e) break;
                c = e; while (*c == ' ') c++;
            }
        } else {
            int v = parse_hex(q, 0xFFFF);
            if (v < 0) { app_log(LOG_WARN, TR("Unknown address or label '%s'. Use \"quotes\" to search text."), q); return; }
            app_mem_goto((int)v); app.mem_follow = 0; return;
        }
    }
    int a = z8_dbg_search(DBG, (uint16_t)(app.mem_sel + 1), pat, n);
    if (a < 0) { app_log(LOG_WARN, TR("Pattern not found in memory")); return; }
    app_mem_goto(a); app.mem_follow = 0;
    app_log(LOG_OK, TR("Found at 0x%04X"), a);
}

void panel_memory(Rect r) {
    Z8Machine *m = CPU;
    r_fill(r, th.inset);
    int x = r.x + S(12), y = r.y + S(10), bh = S(26);

    Rect fq = rect(x, y, imin(S(250), r.w / 3), bh);
    if (ui_field(fq, app.mem_query, sizeof app.mem_query, TR("Go to / find (Ctrl+G)"))) query(app.mem_query);
    ui_tip(fq, TR("Jump: 8000, 0x200 or a label.\nFind bytes: 48 65 6C\nFind text: \"Hello\""));
    x += fq.w + S(10);
    static const char *fm[] = {"HEX", "DEC", "BIN", "ASCII"};
    for (int i = 0; i < 4; i++) {
        int w = r_text_w(FONT_UI, fm[i]) + S(16);
        if (x + w > r.x + r.w - S(8)) { x = r.x + S(12); y += bh + S(6); }
        if (ui_button(rect(x, y, w, bh), fm[i], app.mem_fmt == i ? BTN_ACTIVE : BTN_NORMAL)) app.mem_fmt = i;
        x += w + S(4);
    }
    x += S(8);
    Rect fb = rect(x, y, S(92), bh);
    if (fb.x + fb.w < r.x + r.w) {
        if (ui_button(fb, TR("FOLLOW PC"), app.mem_follow ? BTN_ACTIVE : BTN_NORMAL)) app.mem_follow = !app.mem_follow;
        ui_tip(fb, TR("Keep the program counter in view"));
    }
    y += bh + S(10);

    /* memory map strip */
    Rect strip = rect(r.x + S(12), y, r.w - S(24), S(14));
    for (int i = 0; i < z8_region_count; i++) {
        const Z8Region *g = &z8_regions[i];
        int a = strip.x + (int)(g->start * strip.w / 65536), b = strip.x + (int)((g->end + 1) * strip.w / 65536);
        Rect seg = rect(a, y, imax(2, b - a - 1), strip.h);
        r_fill(seg, mix(th.inset, region_color(g->id), .45f));
        ui_tip(seg, "%s  0x%04X-0x%04X", TR(g->name), g->start, g->end);
    }
    r_fill(rect(strip.x + m->regs.pc * strip.w / 65536 - 1, y - S(3), S(3), strip.h + S(6)), th.acc2);
    r_fill(rect(strip.x + app.mem_sel * strip.w / 65536, y, S(2), strip.h), 0xFFFFFF);
    if (ui_mouse_clicked(strip)) { app_mem_goto((ui.mx - strip.x) * 65536 / strip.w); app.mem_follow = 0; }
    y += S(22);
    static const struct { const char *n; int a; } jumps[] = {{"RAM", 0}, {"STACK", 0x7FC0}, {"CODE", 0x8000}, {"EXP", 0xC000}, {"VIDEO", 0xF000}, {"ROM", 0xFF00}};
    x = r.x + S(12);
    for (int i = 0; i < 6; i++) {
        int w = r_text_w(FONT_UI, TR(jumps[i].n)) + S(14);
        if (x + w > r.x + r.w - S(8)) { x = r.x + S(12); y += S(26); }
        if (ui_button(rect(x, y, w, S(22)), TR(jumps[i].n), BTN_GHOST)) { app_mem_goto(jumps[i].a); app.mem_follow = 0; }
        x += w + S(2);
    }
    y += S(30);

    int cw = r_cw(FONT_CODE), lh = r_lh(FONT_CODE) + S(5);
    int cellc = app.mem_fmt == 0 ? 3 : app.mem_fmt == 1 ? 4 : app.mem_fmt == 2 ? 10 : 2;
    int avail = (r.w - S(40)) / cw - 6;
    int per = 16, ascii = app.mem_fmt != 3;
    while (per > 2 && per * cellc + (ascii ? per + 2 : 0) > avail) per /= 2;
    int info_h = S(78);
    Rect grid = rect(r.x, y + lh, r.w, r.y + r.h - info_h - (y + lh));
    int rows = imax(1, grid.h / lh);

    if (app.mem_follow) select_addr(m->regs.pc);
    int reveal = 0;
    if (app.mem_top < 0) { app.mem_top = (app.mem_sel / per - rows / 3) * per; }
    if (app.mem_follow) reveal = 1;

    if (ui.focus == FOCUS_MEM) {
        int d = 0;
        if (ui_key(K_LEFT)) d = -1; else if (ui_key(K_RIGHT)) d = 1;
        else if (ui_key(K_UP)) d = -per; else if (ui_key(K_DOWN)) d = per;
        else if (ui_key(K_PGUP)) d = -per * rows; else if (ui_key(K_PGDN)) d = per * rows;
        if (d) { select_addr(iclamp(app.mem_sel + d, 0, 0xFFFF)); reveal = 1; app.mem_follow = 0; }
        for (int i = 0; i < ui.nchars; i++) {
            int c = toupper((unsigned char)ui.chars[i]);
            if (!isxdigit(c)) continue;
            int nib = isdigit(c) ? c - '0' : c - 'A' + 10;
            uint16_t a = (uint16_t)app.mem_sel;
            uint8_t v = z8_peek(m, a);
            v = app.mem_nibble ? (uint8_t)((v & 0xF0) | nib) : (uint8_t)((v & 0x0F) | nib << 4);
            if (!z8_dbg_edit_mem(DBG, a, v)) { app_log(LOG_WARN, TR("Cannot edit 0x%04X (%s)"), a, DBG->ex.state == EX_RUNNING ? TR("pause first") : TR("not writable")); break; }
            if (app.mem_nibble) { select_addr(a + 1); reveal = 1; } else app.mem_nibble = 1;
        }
        ui.nchars = 0;
    }
    if (ui.wheel && ui_hover(grid)) { app.mem_top -= ui.wheel * 4 * per; ui.wheel = 0; app.mem_follow = 0; }
    app.mem_top -= app.mem_top % per;
    if (reveal) {
        if (app.mem_sel < app.mem_top) app.mem_top = app.mem_sel / per * per;
        if (app.mem_sel >= app.mem_top + rows * per) app.mem_top = (app.mem_sel / per - rows + 1) * per;
    }
    static int off; off = app.mem_top / per * lh;
    ui_scroll(grid, &off, 65536 / per * lh + (grid.h - rows * lh));
    if (ui.active == &off) app.mem_follow = 0;
    app.mem_top = iclamp(off / lh * per, 0, 65536 - rows * per);

    int gx = r.x + S(14), cx0 = gx + 6 * cw, ax0 = cx0 + per * cellc * cw + cw;
    for (int i = 0; i < per; i++) r_textf(FONT_CODE, cx0 + i * cellc * cw, y, th.faint, per && cellc == 2 ? "%X" : "%02X", i);
    r_hline(r.x, grid.y - S(3), r.w, th.line);

    Z8Insn cur; int curlen = z8_fetch(m, m->regs.pc, &cur) == FAULT_NONE ? cur.def->length : 1;
    ui_nav_region(grid, FOCUS_MEM);
    ui_nav_skip(1);
    r_clip(grid);
    for (int row = 0; row < rows; row++) {
        int base = app.mem_top + row * per, ry = grid.y + row * lh;
        const Z8Region *g = z8_region_at((uint16_t)base);
        r_fill(rect(r.x, ry, S(3), lh), mix(th.inset, region_color(g->id), .6f));
        r_textf(FONT_CODE, gx, ry + S(2), th.dim, "%04X", base);
        for (int i = 0; i < per; i++) {
            int a = base + i;
            int perms = z8_mem_perms((uint32_t)a);
            uint8_t v = z8_peek(m, (uint16_t)a);
            int digits = cellc - 1;
            Rect c = rect(cx0 + i * cellc * cw - S(2), ry, digits * cw + S(4), lh);
            int kind = DBG->prog ? DBG->prog->map[a] : 0;
            Color col = v ? th.text : th.faint;
            if (kind == MAP_CODE_START || kind == MAP_CODE) { col = th.acc; r_fill_a(c, th.acc, 14); }
            else if (kind == MAP_DATA) { col = mix(th.acc3, th.text, .4f); }
            if (a >= m->regs.sp && a < Z8_STACK_TOP) { col = th.acc3; r_fill_a(c, th.acc3, 30); }
            if (m->mem.stamp[a] > DBG->mark_gen) { col = th.acc2; r_fill_a(c, th.acc2, 50); }
            if (a >= m->regs.pc && a < m->regs.pc + curlen) { r_fill(c, mix(th.inset, th.acc2, a == m->regs.pc ? .55f : .3f)); col = 0xFFFFFF; }
            if (ui_hover(c)) { r_frame(c, th.line2); ui.cursor = CUR_HAND; }
            if (a == app.mem_sel) { r_fill(c, th.sel); r_frame(c, ui.focus == FOCUS_MEM ? th.acc : th.dim); col = 0xFFFFFF;
                if (app.mem_nibble) r_fill(rect(c.x + S(2) + cw, ry + lh - S(3), cw, S(2)), th.acc); }
            if (ui_clicked(c)) { select_addr(a); ui.focus = FOCUS_MEM; app.mem_follow = 0; }
            char t[12];
            char ch = (v >= 32 && v < 127) ? (char)v : '.';
            if (!perms) snprintf(t, sizeof t, "%.*s", digits, "--------");
            else if (app.mem_fmt == 0) snprintf(t, sizeof t, "%02X", v);
            else if (app.mem_fmt == 1) snprintf(t, sizeof t, "%3d", v);
            else if (app.mem_fmt == 2) { char b[9]; bin8(v, b); snprintf(t, sizeof t, "%.4s %.4s", b, b + 4); }
            else snprintf(t, sizeof t, "%c", ch);
            r_text(FONT_CODE, c.x + S(2), ry + S(2), t, perms ? col : th.line2);
            if (ascii) {
                Rect ac = rect(ax0 + i * cw, ry, cw, lh);
                if (a == app.mem_sel) r_fill(ac, th.sel);
                r_textn(FONT_CODE, ac.x, ry + S(2), perms ? &ch : " ", 1, ch == '.' ? th.faint : col);
                if (ui_clicked(ac)) { select_addr(a); ui.focus = FOCUS_MEM; app.mem_follow = 0; }
            }
        }
    }
    ui_nav_skip(0);
    if (ui.focus == FOCUS_MEM) r_frame(grid, mix(th.inset, th.acc, .5f));
    r_unclip();

    /* inspector */
    Rect inf = rect(r.x, r.y + r.h - info_h, r.w, info_h);
    r_fill(inf, th.panel); r_hline(inf.x, inf.y, inf.w, th.line);
    uint16_t a = (uint16_t)app.mem_sel;
    const Z8Region *g = z8_region_at(a);
    uint8_t v = z8_peek(m, a);
    char b[9]; bin8(v, b);
    int ix = inf.x + S(14), iy = inf.y + S(10);
    r_clip(inf);
    ix += r_textf(FONT_BOLD, ix, iy, th.acc, "0x%04X", a) + S(14);
    ix += r_textf(FONT_UI, ix, iy, th.text, "%02X  %3u  %4d  %s  '%c'", v, v, (int8_t)v, b, v >= 32 && v < 127 ? v : '.') + S(14);
    r_textf(FONT_UI, ix, iy, region_color(g->id), "%s [%s%s%s]", TR(g->name), g->perms & PERM_R ? "R" : "-", g->perms & PERM_W ? "W" : "-", g->perms & PERM_X ? "X" : "-");
    iy += S(22); ix = inf.x + S(14);
    const char *lab = z8_label_at(DBG->prog, a);
    char extra[160] = "";
    if (g->id == REG_MMIO) snprintf(extra, sizeof extra, TR("Port %s: %s"), z8_ports[a - Z8_MMIO_BASE].name, TR(z8_ports[a - Z8_MMIO_BASE].on_write));
    else if (g->perms & PERM_X) {
        char d[96]; z8_disasm(m->mem.data, a, DBG->prog, d, sizeof d);
        snprintf(extra, sizeof extra, TR("%s%s%sAs code: %s"), lab ? lab : "", lab ? "   " : "", "", d);
    } else if (!g->perms) snprintf(extra, sizeof extra, "%s", TR("Unmapped: any access faults the CPU"));
    else snprintf(extra, sizeof extra, TR("Word at this address: 0x%04X"), v | z8_peek(m, (uint16_t)(a + 1)) << 8);
    r_text(FONT_UI, ix, iy, extra, th.dim);
    iy += S(24);
    struct { const char *n; Color c; } leg[] = {{TR("code"), th.acc}, {TR("data"), mix(th.acc3, th.text, .4f)}, {TR("stack"), th.acc3}, {TR("PC / changed"), th.acc2}};
    for (int i = 0; i < 4; i++) {
        r_fill(rect(ix, iy + S(3), S(8), S(8)), leg[i].c);
        ix += S(14) + r_text(FONT_SMALL, ix + S(14), iy, leg[i].n, th.dim) + S(16);
    }
    r_text(FONT_SMALL, ix, iy, TR("Type hex digits to edit"), th.faint);
    r_unclip();
}
