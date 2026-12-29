#include "ui/application.h"
#include <stdio.h>
#include <string.h>

/* ---------------- disassembly ---------------- */
static uint16_t rows[65536];
static int nrows;

void panel_disasm(Rect r) {
    Z8Machine *m = CPU; Z8Program *p = DBG->prog;
    r_fill(r, th.inset);
    if (!p || p->high < p->low) { r_text_c(FONT_UI, r, TR("Assemble a program to see its machine code."), th.faint); return; }
    nrows = 0; int pcrow = -1;
    for (int a = p->low; a <= p->high;) {
        if (!p->map[a]) { a++; continue; }
        if (a == m->regs.pc) pcrow = nrows;
        rows[nrows++] = (uint16_t)a;
        if (p->map[a] == MAP_DATA) { a++; continue; }
        char t[96]; int n = z8_disasm(m->mem.data, (uint16_t)a, NULL, t, sizeof t);
        /* Resynchronise if self-modifying code changed an instruction's length. */
        for (int k = 1; k < n; k++)
            if (a + k == m->regs.pc || a + k > p->high || !p->map[a + k] || p->map[a + k] == MAP_DATA) { n = k; break; }
        a += n;
    }
    int lh = r_lh(FONT_CODE) + S(6), cw = r_cw(FONT_CODE);
    int *off = &app.scroll[4];
    static int last_pc = -1;
    if (pcrow >= 0 && last_pc != m->regs.pc && DBG->ex.state != EX_RUNNING) {
        int yy = pcrow * lh;
        if (yy < *off || yy > *off + r.h - 2 * lh) *off = imax(0, yy - r.h / 3);
        last_pc = m->regs.pc;
    }
    ui_scroll(r, off, nrows * lh + S(16));
    r_clip(r);
    ui_nav_offset(imax(0, *off / lh));
    for (int i = imax(0, *off / lh); i < nrows && i * lh < *off + r.h; i++) {
        if (p->map[rows[i]] == MAP_DATA) ui_nav_offset(1);
        uint16_t a = rows[i];
        int y = r.y + S(8) + i * lh - *off, x = r.x + S(30);
        Rect row = rect(r.x, y, r.w - S(10), lh);
        char t[96], hx[16]; int n = 1;
        int data = p->map[a] == MAP_DATA;
        if (data) snprintf(t, sizeof t, ".db 0x%02X", m->mem.data[a]);
        else {
            n = z8_disasm(m->mem.data, a, p, t, sizeof t);
            if (i + 1 < nrows && rows[i + 1] < a + n) n = rows[i + 1] - a;
        }
        z8_format_bytes(m->mem.data + a, n, hx, sizeof hx);
        if (a == m->regs.pc) { r_fill_a(row, th.acc2, 40); r_tri(r.x + S(12), y + lh / 2, S(8), 0, th.acc2); }
        else if (ui_hover(row)) r_fill(row, th.panel);
        if (z8_dbg_has_break(DBG, a)) r_circle(r.x + S(15), y + lh / 2, S(5), th.err);
        int ty = y + S(3);
        r_textf(FONT_CODE, x, ty, th.dim, "%04X", a);
        r_text(FONT_CODE, x + 6 * cw, ty, hx, th.faint);
        r_text(FONT_CODE, x + 19 * cw, ty, t, data ? th.acc3 : th.acc);
        const char *l = z8_label_at(p, a);
        if (l) r_textf(FONT_CODE, x + 44 * cw, ty, th.acc2, "; %s", l);
        else if (data && m->mem.data[a] >= 32 && m->mem.data[a] < 127) r_textf(FONT_CODE, x + 44 * cw, ty, th.faint, "; '%c'", m->mem.data[a]);
        if (!data) {
            ui_tip(row, TR("Click to toggle a breakpoint"));
            if (ui_clicked(row)) app_toggle_addr_break(a);
        }
    }
    r_unclip();
}

/* ---------------- hardware ---------------- */
void panel_hardware(Rect r) {
    Z8IO *io = &CPU->io;
    r_fill(r, th.bg);
    r_grid(r, S(24), mix(th.bg, th.line, .35f));
    int wide = r.w > S(700);
    int sz = wide ? imin(r.w / 2 - S(40), r.h - S(150)) : imin(r.w - S(60), r.h / 2 - S(60));
    sz = imax(sz, 64);
    int x = r.x + S(24), y = r.y + S(18);
    ui_label(x, y, fmt(TR("DISPLAY  0xF000  %d px"), z8_fb_count(io->fb)));
    draw_display(rect(x, y + S(28), sz, sz));
    int ly = y + S(28) + sz + S(18);
    ui_label(x, ly, fmt(TR("LEDS  port 2  0x%02X"), io->led));
    draw_leds(rect(x, ly + S(18), sz, S(30)));

    Rect t = wide ? rect(x + sz + S(36), y, r.x + r.w - (x + sz + S(36)) - S(20), r.h - S(36))
                  : rect(x, ly + S(60), r.w - S(48), r.y + r.h - ly - S(70));
    r_clip(t);
    int *off = &app.scroll[5];
    int lh = r_lh(FONT_UI) + S(8);
    ui_scroll(t, off, (PORT_COUNT + 8) * lh);
    y = t.y - *off;
    ui_section(rect(t.x, y, t.w - S(14), 0), TR("I/O PORTS")); y += S(24);
    for (int i = 0; i < PORT_COUNT; i++, y += lh) {
        Rect row = rect(t.x, y - S(4), t.w - S(14), lh);
        uint8_t v = z8_io_peek(io, i);
        int hot = CPU->has_last && (CPU->last.uses & (USE_IO_IN | USE_IO_OUT)) && CPU->last.port == i;
        if (hot) r_fill_a(row, th.acc, 30); else if (i & 1) r_fill(row, th.panel);
        r_textf(FONT_UI, t.x + S(6), y, th.faint, "%2d", i);
        r_text(FONT_BOLD, t.x + S(34), y, z8_ports[i].name, th.acc3);
        r_textf(FONT_BOLD, t.x + S(92), y, v ? th.acc : th.dim, "%02X", v);
        r_text_fit(FONT_SMALL, t.x + S(124), y + S(2), row.w - S(128), TR(z8_ports[i].on_write), th.dim);
        ui_tip(row, TR("Port %d (MMIO 0x%04X)\nIN:  %s\nOUT: %s"), i, Z8_MMIO_BASE + i, TR(z8_ports[i].on_read), TR(z8_ports[i].on_write));
    }
    y += S(12);
    ui_section(rect(t.x, y, t.w - S(14), 0), TR("DEVICES")); y += S(24);
    r_textf(FONT_UI, t.x, y, th.text, TR("Keyboard buffer  %d/%d"), io->kbd.count, Z8_KEYBUF); y += lh;
    r_textf(FONT_UI, t.x, y, th.text, TR("Timer            %s"), io->timer ? fmt(TR("%d cycles, %d left"), io->timer * Z8_TIMER_UNIT, io->timer_left) : TR("timer|off")); y += lh;
    r_textf(FONT_UI, t.x, y, th.text, TR("IRQ vector       0x%04X%s"), io->vector, io->irq_pending ? TR(" (pending)") : ""); y += lh;
    r_textf(FONT_UI, t.x, y, th.text, TR("I/O operations   %u"), io->io_ops); y += lh;
    r_textf(FONT_UI, t.x, y, th.text, TR("Chars written    %llu"), (unsigned long long)io->term_total);
    r_unclip();
}

/* ---------------- program info ---------------- */
static int para(int x, int *y, int w, const char *title, const char *body) {
    ui_section(rect(x, *y, w, 0), title); *y += S(24);
    *y += r_wrap(FONT_UI, x, *y, w, body, th.text, 1) + S(16);
    return 0;
}

void panel_info(Rect r) {
    static int content;
    Z8Machine *m = CPU; Z8Program *p = DBG->prog;
    r_fill(r, th.inset);
    int *off = &app.scroll[6];
    ui_scroll(r, off, content);
    r_clip(r);
    int w = imin(r.w - S(60), S(720)), x = r.x + (r.w - w) / 2, y = r.y + S(24) - *off, lh = r_lh(FONT_UI) + S(6);
    r_text(FONT_BIG, x, y, app.name, th.acc); y += S(36);
    const Z8Example *e = app.example;
    if (e) {
        r_textf(FONT_SMALL, x, y, th.acc2, "%s", e->level); y += S(26);
        para(x, &y, w, TR("ABOUT"), e->desc);
        para(x, &y, w, TR("EXPECTED BEHAVIOR"), e->expect);
        para(x, &y, w, TR("CONCEPTS"), e->concepts);
    } else para(x, &y, w, TR("FILE"), app.path[0] ? app.path : TR("Not saved yet."));

    ui_section(rect(x, y, w, 0), TR("MEASURED EXECUTION")); y += S(26);
    const char *k[] = {TR("INSTRUCTIONS"), TR("CYCLES"), TR("CYCLES / INSTR")};
    char v[3][32];
    snprintf(v[0], 32, "%llu", (unsigned long long)m->instructions);
    snprintf(v[1], 32, "%llu", (unsigned long long)m->cycles);
    snprintf(v[2], 32, "%.2f", m->instructions ? (double)m->cycles / (double)m->instructions : 0.0);
    int cw = (w - S(20)) / 3;
    for (int i = 0; i < 3; i++) {
        Rect b = rect(x + i * (cw + S(10)), y, cw, S(64));
        r_fill(b, th.panel); r_frame(b, th.line);
        ui_label(b.x + S(10), b.y + S(8), k[i]);
        r_text_fit(FONT_BIG, b.x + S(10), b.y + S(30), cw - S(16), v[i], th.text);
    }
    y += S(80);
    if (m->instructions) {
        uint32_t cat[CAT_COUNT] = {0};
        for (int i = 0; i < OP_COUNT; i++) cat[z8_isa[i].cat] += DBG->op_hist[i];
        for (int i = 0; i < CAT_COUNT; i++) {
            if (!cat[i]) continue;
            float f = (float)cat[i] / (float)m->instructions;
            r_text(FONT_UI, x, y, z8_category_name((Z8Category)i), th.dim);
            Rect bar = rect(x + S(150), y + S(4), w - S(220), S(8));
            r_fill(bar, th.line); r_fill(rect(bar.x, bar.y, imax(1, (int)(bar.w * f)), bar.h), th.acc);
            r_text_r(FONT_UI, x + w, y, fmt("%.1f%%", f * 100), th.text);
            y += lh;
        }
    }
    y += S(16);
    if (p) {
        ui_section(rect(x, y, w, 0), TR("IMAGE")); y += S(24);
        r_textf(FONT_UI, x, y, th.text, TR("Entry 0x%04X   Range 0x%04X-0x%04X"), p->entry, p->low & 0xFFFF, imax(0, p->high)); y += lh;
        r_textf(FONT_UI, x, y, th.text, TR("%d instructions, %d code bytes, %d data bytes"), p->insn_count, p->code_bytes, p->data_bytes); y += lh + S(16);
        if (p->nsyms) {
            ui_section(rect(x, y, w, 0), TR("SYMBOLS")); y += S(24);
            for (int i = 0; i < p->nsyms; i++, y += lh) {
                Z8Symbol *s = &p->syms[i];
                Rect row = rect(x, y - S(2), w, lh);
                if (ui_hover(row)) { r_fill(row, th.panel2); ui.cursor = CUR_HAND; }
                r_textf(FONT_UI, x, y, th.dim, "%04lX", s->value & 0xFFFF);
                r_text(FONT_UI, x + S(60), y, s->name, s->is_const ? th.acc3 : th.acc2);
                r_text_r(FONT_SMALL, x + w, y, fmt(TR("%s  line %d"), s->is_const ? "const" : TR("label"), s->line), th.faint);
                if (ui_clicked(row)) { if (s->is_const) { app.view = VIEW_CODE; ed_goto(s->line, 1); } else app_mem_goto((int)s->value); }
            }
        }
    }
    content = y + *off - r.y + S(30);
    r_unclip();
}
