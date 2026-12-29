#include "ui/application.h"
#include <stdio.h>
#include <string.h>

void draw_flags(Rect r, uint8_t flags, int interactive) {
    static const char *n[] = {"Z", "C", "N", "V", "I"};
    int gap = S(5), w = (r.w - gap * 4) / 5;
    for (int i = 0; i < 5; i++) {
        Rect b = rect(r.x + i * (w + gap), r.y, w, r.h);
        int on = flags >> i & 1;
        float fl = app.flag_flash[i];
        Color c = i == 4 ? th.acc3 : th.acc;
        r_fill(b, on ? mix(th.panel, c, .22f) : th.inset);
        if (fl > 0) r_fill_a(b, th.acc2, (int)(fl * 90));
        r_frame(b, on ? mix(th.panel, c, .7f) : th.line2);
        r_text_c(FONT_BOLD, b, n[i], on ? c : th.faint);
        ui_tip(b, "%s%s", z8_flag_help(i), interactive ? TR("\nClick to toggle.") : "");
        if (interactive && ui_hover(b)) ui.cursor = CUR_HAND;
        if (interactive && ui_clicked(b) && !z8_dbg_edit_flags(DBG, (uint8_t)(flags ^ (1 << i))))
            app_log(LOG_WARN, TR("Pause execution to edit flags"));
    }
}

void draw_leds(Rect r) {
    uint8_t v = CPU->io.led;
    int step = r.w / 8, rad = imin(step / 3, r.h / 3);
    for (int i = 0; i < 8; i++) {
        int cx = r.x + step * i + step / 2, cy = r.y + r.h / 2, on = v >> (7 - i) & 1;
        if (on) { r_glow(cx, cy, rad * 3, th.acc, 110); r_circle(cx, cy, rad, th.acc); r_circle(cx - rad / 3, cy - rad / 3, imax(1, rad / 3), mix(th.acc, 0xFFFFFF, .6f)); }
        else { r_circle(cx, cy, rad, th.line); r_circle(cx, cy, imax(1, rad - 1), mix(th.inset, th.acc, .08f)); }
    }
    ui_tip(r, TR("LED panel on I/O port 2. Current value 0x%02X (%d)."), v, v);
}

static void kv(int x, int y, int w, const char *k, const char *val, Color c, const char *tip) {
    r_text(FONT_UI, x, y, k, th.dim);
    r_text_r(FONT_UI, x + w, y, val, c);
    ui_tip(rect(x, y, w, r_lh(FONT_UI) + S(2)), "%s", tip);
}

static int edit_reg = -1, edit_fresh;
static char edit_buf[8];

void panel_registers(Rect r) {
    Z8Machine *m = CPU;
    Z8Regs *g = &m->regs;
    for (int i = 0; i < 4; i++) {
        if (g->r[i] != app.shown_r[i]) { app.reg_flash[i] = 1; app.shown_r[i] = g->r[i]; }
        app.reg_flash[i] = ui_approach(app.reg_flash[i], 0, 3.5f);
    }
    for (int i = 0; i < 5; i++) {
        if ((g->flags ^ app.shown_f) >> i & 1) app.flag_flash[i] = 1;
        app.flag_flash[i] = ui_approach(app.flag_flash[i], 0, 3.5f);
    }
    app.shown_f = g->flags;

    r_fill(r, th.panel);
    r_vline(r.x, r.y, r.h, th.line);
    int *off = &app.scroll[8];
    static int content;
    r_clip(r);
    int x = r.x + S(14), w = r.w - S(28), y = r.y + S(12) - *off, lh = r_lh(FONT_UI) + S(5);

    /* current instruction */
    char ins[96]; app_current_insn(ins, sizeof ins);
    ui_section(rect(x, y, w, 0), TR("NEXT INSTRUCTION")); y += S(22);
    Rect ib = rect(x, y, w, S(34));
    r_fill(ib, th.inset); r_frame(ib, th.line);
    r_fill(rect(ib.x, ib.y, S(2), ib.h), app_state_color());
    r_textf(FONT_SMALL, x + S(10), y + (ib.h - r_lh(FONT_SMALL)) / 2, th.dim, "%04X", g->pc);
    r_text_fit(FONT_BOLD, x + S(48), y + (ib.h - r_lh(FONT_BOLD)) / 2, w - S(54), DBG->ex.state == EX_HALTED ? TR("(halted)") : ins,
               DBG->ex.state == EX_FAULT ? th.err : th.acc2);
    Z8Insn in;
    if (z8_fetch(m, g->pc, &in) == FAULT_NONE) {
        ui_tip(ib, TR("%s: %s\nClick for reference."), in.def->mnemonic, TR(in.def->behavior));
        if (ui_clicked(ib)) app_show_isa(in.def->mnemonic);
    }
    y += S(46);

    ui_section(rect(x, y, w, 0), TR("REGISTERS")); y += S(22);
    static const char *help[] = {"General-purpose 8-bit register.", "General-purpose 8-bit register, handy as an index.",
                                 "General-purpose register. LOOP uses C as its counter.", "General-purpose 8-bit register."};
    for (int i = 0; i < 4; i++) {
        Rect b = rect(x, y, w, S(46));
        int changed = g->r[i] != DBG->mark.r[i];
        float fl = app.reg_flash[i];
        r_fill(b, changed ? mix(th.inset, th.acc2, .08f) : th.inset);
        r_fill_a(b, th.acc2, (int)(fl * 50));
        r_frame(b, changed ? mix(th.line, th.acc2, .5f) : th.line);
        r_text(FONT_BIG, x + S(10), y + (b.h - r_lh(FONT_BIG)) / 2, z8_reg_name(i), th.acc3);
        Color vc = changed ? th.acc2 : th.text;
        Rect vr = rect(x + S(34), y + S(4), S(40), S(20));
        if (edit_reg == i && ui.focus == FOCUS_FIELD && ui.field == edit_buf) {
            if (edit_fresh && (ui.nchars || ui.key)) { if (ui.nchars) edit_buf[0] = 0; edit_fresh = 0; }
            if (ui_field(rect(vr.x - S(4), vr.y - S(1), S(52), S(22)), edit_buf, 5, "")) {
                int v = parse_hex(edit_buf, 255);
                if (v < 0) app_log(LOG_WARN, TR("Enter a hex value between 00 and FF"));
                else if (!z8_dbg_edit_reg(DBG, i, (uint8_t)v)) app_log(LOG_WARN, TR("Pause execution to edit registers"));
                edit_reg = -1; ui.focus = FOCUS_NONE;
            }
        } else {
            r_textf(FONT_BOLD, vr.x, vr.y + S(2), vc, "%02X", g->r[i]);
            ui_tip(vr, TR("%s: %s\nClick to edit (hex)."), z8_reg_name(i), TR(help[i]));
            if (ui_hover(vr)) ui.cursor = CUR_HAND;
            if (ui_clicked(vr)) {
                if (DBG->ex.state == EX_RUNNING || DBG->ex.state == EX_IDLE) app_log(LOG_WARN, TR("Pause execution to edit registers"));
                else { edit_reg = i; edit_fresh = 1; snprintf(edit_buf, sizeof edit_buf, "%02X", g->r[i]); ui_focus_field(edit_buf); }
            }
        }
        char ch = (g->r[i] >= 32 && g->r[i] < 127) ? (char)g->r[i] : '.';
        r_text_r(FONT_SMALL, x + w - S(8), y + S(8), fmt("%3d  %4d  '%c'", g->r[i], (int8_t)g->r[i], ch), th.dim);
        ui_tip(rect(x + w - S(110), y + S(6), S(104), S(16)), TR("Unsigned %d, signed %d, ASCII '%c'"), g->r[i], (int8_t)g->r[i], ch);
        int bw = (w - S(42)) / 8;
        for (int k = 0; k < 8; k++) {
            int bit = 7 - k, on = g->r[i] >> bit & 1;
            Rect bb = rect(x + S(34) + k * bw + (k >= 4 ? S(2) : 0), y + S(28), bw - S(3), S(12));
            r_fill(bb, on ? mix(th.inset, changed ? th.acc2 : th.acc, .75f) : th.line);
            ui_tip(bb, TR("Bit %d (value %d). Click to flip."), bit, 1 << bit);
            if (ui_clicked(bb) && !z8_dbg_edit_reg(DBG, i, (uint8_t)(g->r[i] ^ (1 << bit))))
                app_log(LOG_WARN, TR("Pause execution to edit registers"));
        }
        y += S(51);
    }
    y += S(8);
    ui_section(rect(x, y, w, 0), TR("FLAGS")); y += S(22);
    draw_flags(rect(x, y, w, S(26)), g->flags, 1); y += S(40);

    ui_section(rect(x, y, w, 0), TR("POINTERS")); y += S(22);
    kv(x, y, w, "PC", fmt("0x%04X", g->pc), th.acc2, TR("Program counter: address of the next instruction to execute.")); y += lh;
    kv(x, y, w, "SP", fmt("0x%04X", g->sp), g->sp != DBG->mark.sp ? th.acc2 : th.text, TR("Stack pointer: address of the top byte of the stack. The stack grows downward from 0x8000.")); y += lh;
    const Z8InsnDef *ir = m->instructions ? z8_isa_lookup(g->ir) : NULL;
    kv(x, y, w, "IR", ir ? fmt("0x%02X %s", g->ir, ir->mnemonic) : "--", th.text, TR("Instruction register: opcode of the last executed instruction.")); y += lh + S(10);

    ui_section(rect(x, y, w, 0), TR("EXECUTION")); y += S(22);
    kv(x, y, w, TR("State"), z8_exec_state_name(DBG->ex.state), app_state_color(), TR("Current state of the execution engine.")); y += lh;
    kv(x, y, w, TR("Instructions"), fmt("%llu", (unsigned long long)m->instructions), th.text, TR("Number of instructions executed since reset.")); y += lh;
    kv(x, y, w, TR("Cycles"), fmt("%llu", (unsigned long long)m->cycles), th.text, TR("Total CPU cycles consumed. Each instruction has a fixed cycle cost.")); y += lh;
    if (m->irqs) { kv(x, y, w, TR("Interrupts"), fmt("%llu", (unsigned long long)m->irqs), th.acc3, TR("Timer interrupts serviced.")); y += lh; }
    y += S(10);

    ui_section(rect(x, y, w, 0), fmt("LEDS  0x%02X", m->io.led)); y += S(20);
    draw_leds(rect(x, y, w, S(30))); y += S(42);

    int used = Z8_STACK_TOP - g->sp;
    ui_section(rect(x, y, w, 0), fmt(TR("STACK  %d byte%s"), used, used == 1 ? "" : "s")); y += S(22);
    if (!used) { r_text(FONT_UI, x, y, TR("(empty)"), th.faint); y += lh; }
    for (int i = 0; i < used && i < 12; i++) {
        uint16_t a = (uint16_t)(g->sp + i);
        uint8_t v = m->mem.data[a];
        const char *tag = "";
        for (int f = 0; f < DBG->nframes && f < Z8_MAX_FRAMES; f++) {
            int ra = DBG->frames[f].sp + (DBG->frames[f].irq ? 1 : 0);
            if (a == ra) tag = fmt("ret %04X", DBG->frames[f].ret);
        }
        Rect row = rect(x, y, w, lh);
        if (ui_hover(row)) r_fill(row, th.panel2);
        r_textf(FONT_UI, x, y, i ? th.faint : th.acc3, "%04X", a);
        r_textf(FONT_UI, x + S(50), y, m->mem.stamp[a] > DBG->mark_gen ? th.acc2 : th.text, "%02X", v);
        r_textf(FONT_SMALL, x + S(80), y + S(1), th.dim, "%3d", v);
        r_text_r(FONT_SMALL, x + w, y + S(1), tag, th.acc3);
        ui_tip(row, TR("Click to inspect in memory"));
        if (ui_clicked(row)) app_mem_goto(a);
        y += lh;
    }
    if (used > 12) { r_textf(FONT_SMALL, x, y, th.dim, TR("+ %d more"), used - 12); y += lh; }
    if (DBG->nframes) {
        y += S(10);
        ui_section(rect(x, y, w, 0), TR("CALL STACK")); y += S(22);
        for (int f = imin(DBG->nframes, Z8_MAX_FRAMES) - 1, k = 0; f >= 0 && k < 8; f--, k++) {
            Z8Frame *fr = &DBG->frames[f];
            const char *l = z8_label_at(DBG->prog, fr->target);
            r_text_fit(FONT_UI, x, y, w, fmt("%s%s", fr->irq ? "IRQ " : "", l ? l : fmt("0x%04X", fr->target)), th.acc2);
            y += lh;
        }
    }
    content = y + *off - r.y + S(12);
    ui_scroll(r, off, content);
    r_unclip();
}
