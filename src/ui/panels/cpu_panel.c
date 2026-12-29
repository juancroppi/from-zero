#include "ui/application.h"
#include <stdio.h>
#include <string.h>

enum { PH_FETCH, PH_DECODE, PH_READ, PH_EXEC, PH_WRITE, PH_STORE, PH_N };
enum { C_PC, C_MEM, C_CTRL, C_REGS, C_ALU, C_FLAGS, C_IO, C_N };
static const char *ph_name[PH_N] = {"FETCH", "DECODE", "OPERANDS", "EXECUTE", "WRITEBACK", "STORE"};

/* Which phases this instruction actually went through. */
static int phase_used(const Z8Activity *a, int p) {
    uint32_t u = a->uses;
    switch (p) {
    case PH_FETCH: return (u & USE_FETCH) != 0;
    case PH_DECODE: return (u & USE_DECODE) != 0;
    case PH_READ: return (u & (USE_REG_READ | USE_MEM_READ | USE_IO_IN)) != 0;
    case PH_EXEC: return (u & (USE_ALU | USE_CONTROL)) != 0;
    case PH_WRITE: return (u & (USE_REG_WRITE | USE_FLAGS | USE_BRANCH)) != 0;
    case PH_STORE: return (u & (USE_MEM_WRITE | USE_IO_OUT)) != 0;
    }
    return 0;
}

static int comp_used(const Z8Activity *a, int p, int c) {
    uint32_t u = a->uses;
    if (!phase_used(a, p)) return 0;
    switch (p) {
    case PH_FETCH: return c == C_PC || c == C_MEM;
    case PH_DECODE: return c == C_CTRL;
    case PH_READ: return (c == C_REGS && (u & USE_REG_READ)) || (c == C_MEM && (u & USE_MEM_READ)) || (c == C_IO && (u & USE_IO_IN));
    case PH_EXEC: return (c == C_ALU && (u & USE_ALU)) || (c == C_CTRL && (u & USE_CONTROL));
    case PH_WRITE: return (c == C_REGS && (u & USE_REG_WRITE)) || (c == C_FLAGS && (u & USE_FLAGS)) || (c == C_PC && (u & USE_BRANCH));
    case PH_STORE: return (c == C_MEM && (u & USE_MEM_WRITE)) || (c == C_IO && (u & USE_IO_OUT));
    }
    return 0;
}

static void phase_text(const Z8Activity *a, int p, char *o, size_t n) {
    char t[96], b[16];
    const Z8InsnDef *d = a->insn.def;
    if (!phase_used(a, p)) { snprintf(o, n, TR("%s: not needed for this instruction."), TR(ph_name[p])); return; }
    switch (p) {
    case PH_FETCH: z8_format_bytes(a->insn.bytes, d->length, b, sizeof b);
        snprintf(o, n, TR("FETCH: read %d byte%s [%s] from memory at 0x%04X."), d->length, d->length > 1 ? "s" : "", b, a->insn.addr); break;
    case PH_DECODE: z8_format_insn(&a->insn, DBG->prog, t, sizeof t);
        snprintf(o, n, TR("DECODE: opcode 0x%02X means %s."), d->opcode, t); break;
    case PH_READ: {
        size_t k = (size_t)snprintf(o, n, "%s", TR("OPERANDS:"));
        for (int i = 0; i < 4; i++) if (a->regs_read >> i & 1) k += (size_t)snprintf(o + k, n - k, " %s=0x%02X", z8_reg_name(i), a->before.r[i]);
        if (a->uses & USE_MEM_READ) k += (size_t)snprintf(o + k, n - k, " mem[0x%04X]=0x%02X", a->mem_addr, a->mem_val);
        if (a->uses & USE_IO_IN) snprintf(o + k, n - k, TR(" port %s=0x%02X"), z8_ports[a->port].name, a->io_val);
        break;
    }
    case PH_EXEC:
        if (a->uses & USE_ALU) snprintf(o, n, TR("EXECUTE: ALU computes %s(0x%02X, 0x%02X) = 0x%02X."), a->alu_op, a->alu_a, a->alu_b, a->alu_out);
        else if (d && d->form == F_A) snprintf(o, n, TR("EXECUTE: branch condition %s."), a->taken ? TR("met, jump taken") : TR("not met, continue"));
        else snprintf(o, n, TR("EXECUTE: %s"), d ? TR(d->behavior) : TR("interrupt accepted."));
        break;
    case PH_WRITE: {
        size_t k = (size_t)snprintf(o, n, "%s", TR("WRITEBACK:"));
        for (int i = 0; i < 4; i++) if (a->regs_written >> i & 1) k += (size_t)snprintf(o + k, n - k, " %s <- 0x%02X", z8_reg_name(i), a->after.r[i]);
        if (a->uses & USE_FLAGS) { z8_flags_format(a->after.flags, b); k += (size_t)snprintf(o + k, n - k, TR(" flags %s"), b); }
        if (a->uses & USE_BRANCH) snprintf(o + k, n - k, " PC <- 0x%04X", a->after.pc);
        break;
    }
    default:
        if (a->uses & USE_MEM_WRITE) snprintf(o, n, TR("STORE: wrote 0x%02X to memory at 0x%04X (was 0x%02X)."), a->mem_val, a->mem_addr, a->mem_old);
        else snprintf(o, n, TR("STORE: sent 0x%02X to port %s."), a->io_val, z8_ports[a->port].name);
    }
}

static Rect box(Rect r, const char *title, int on, const char *tip) {
    if (on) r_glow_rect(r, S(14), th.acc, 60);
    r_fill(r, on ? mix(th.panel, th.acc, .1f) : th.panel);
    r_frame(r, on ? th.acc : th.line2);
    r_corners(r, S(8), on ? th.acc : th.dim);
    r_text_fit(FONT_SMALL, r.x + S(10), r.y + S(8), r.w - S(28), title, on ? th.acc : th.dim);
    r_circle(r.x + r.w - S(12), r.y + S(14), S(3), on ? th.acc : th.line2);
    ui_tip(r, "%s", tip);
    return rect(r.x + S(10), r.y + S(28), r.w - S(20), r.h - S(34));
}

static void seg(int x0, int y0, int x1, int y1, int w, Color c) {
    r_fill(rect(imin(x0, x1), imin(y0, y1), (x0 > x1 ? x0 - x1 : x1 - x0) + w, (y0 > y1 ? y0 - y1 : y1 - y0) + w), c);
}

/* Orthogonal bus from source to destination with a travelling pulse. */
static void bus(int x0, int y0, int x1, int y1, int on, float t) {
    Color c = on ? mix(th.bg, th.acc, .8f) : th.line2;
    int w = on ? 2 : 1, mx = (x0 + x1) / 2;
    seg(x0, y0, mx, y0, w, c); seg(mx, y0, mx, y1, w, c); seg(mx, y1, x1, y1, w, c);
    if (!on) return;
    int dir = x1 >= mx ? 0 : 3;
    r_tri(x1 + (dir ? S(7) : -S(7)), y1 + 1, S(7), dir, th.acc);
    if (t >= 0 && t <= 1) {
        int l1 = mx > x0 ? mx - x0 : x0 - mx, l2 = y1 > y0 ? y1 - y0 : y0 - y1, l3 = x1 > mx ? x1 - mx : mx - x1;
        int d = (int)(t * (l1 + l2 + l3)), px, py;
        if (d < l1) { px = x0 + (mx > x0 ? d : -d); py = y0; }
        else if (d < l1 + l2) { px = mx; py = y0 + (y1 > y0 ? d - l1 : l1 - d); }
        else { px = mx + (x1 > mx ? d - l1 - l2 : l1 + l2 - d); py = y1; }
        r_glow(px, py, S(12), th.acc, 160); r_circle(px, py, S(3), 0xFFFFFF);
    }
}

static void vbus(int x, int y0, int x1, int y1, int on, float t) {
    Color c = on ? mix(th.bg, th.acc, .8f) : th.line2;
    int w = on ? 2 : 1, my = (y0 + y1) / 2;
    seg(x, y0, x, my, w, c); seg(x, my, x1, my, w, c); seg(x1, my, x1, y1, w, c);
    if (on && t >= 0 && t <= 1) {
        int px = t < .5f ? x : x1, py = y0 + (int)((y1 - y0) * t);
        r_glow(px, py, S(12), th.acc, 160); r_circle(px, py, S(3), 0xFFFFFF);
    }
}

#define RX(b) ((b).x + (b).w)
#define CY(b) ((b).y + (b).h / 2)
#define CX(b) ((b).x + (b).w / 2)
#define BY(b) ((b).y + (b).h)

void panel_cpu(Rect r) {
    Z8Machine *m = CPU;
    const Z8Activity *a = m->has_last ? &m->last : NULL;
    r_fill(r, th.bg);
    r_grid(r, S(24), mix(th.bg, th.line, .35f));
    r_clip(r);

    /* choose the phase being shown */
    int phase = app.cpu_phase; float t = -1;
    int slow = DBG->ex.state != EX_RUNNING || (z8_speeds[app.speed] && z8_speeds[app.speed] <= 5);
    if (a && phase < 0 && app.cpu_animate && slow) {
        int used[PH_N], n = 0;
        for (int i = 0; i < PH_N; i++) if (phase_used(a, i)) used[n++] = i;
        double dur = DBG->ex.state == EX_RUNNING ? 0.8 / z8_speeds[app.speed] / imax(1, n) : 0.22;
        double e = (ui.now - app.last_step_time) / dur;
        if (e >= 0 && e < n) { phase = used[(int)e]; t = (float)(e - (int)e); ui.animating = 1; }
    }
    int on[C_N] = {0};
    if (a) for (int c = 0; c < C_N; c++)
        for (int p = 0; p < PH_N; p++) if ((phase < 0 || phase == p) && comp_used(a, p, c)) on[c] = 1;
#define ACT(p) (a && (phase < 0 || phase == (p)) && phase_used(a, p))

    /* phase strip */
    int x = r.x + S(14), y = r.y + S(12), W = r.w - S(28);
    int pw = (W - S(150)) / PH_N;
    for (int i = 0; i < PH_N; i++) {
        Rect b = rect(x + i * pw, y, pw - S(4), S(28));
        int u = a && phase_used(a, i), cur = phase == i;
        r_fill(b, cur ? th.acc : u ? mix(th.panel, th.acc, .15f) : th.panel);
        r_frame(b, cur || u ? mix(th.panel, th.acc, cur ? 1 : .5f) : th.line);
        const char *lab = r_text_w(FONT_SMALL, TR(ph_name[i])) + S(6) < b.w ? TR(ph_name[i]) : fmt("%d", i + 1);
        r_text_c(FONT_SMALL, b, lab, cur ? th.bg : u ? th.acc : th.faint);
        if (a) { char s[320]; phase_text(a, i, s, sizeof s); ui_tip(b, TR("%s\nClick to inspect this phase."), s); }
        if (ui_hover(b)) ui.cursor = CUR_HAND;
        if (a && ui_clicked(b)) app.cpu_phase = app.cpu_phase == i ? -1 : i;
    }
    Rect ab = rect(x + W - S(144), y, S(70), S(28)), nb = rect(x + W - S(70), y, S(70), S(28));
    if (ui_button(ab, TR("PHASE>"), a ? BTN_NORMAL : BTN_DISABLED)) {
        int p = app.cpu_phase;
        do p++; while (p < PH_N && !phase_used(a, p));
        app.cpu_phase = p >= PH_N ? -1 : p;
    }
    ui_tip(ab, TR("Step through the internal phases of the last instruction"));
    if (ui_button(nb, "ANIM", app.cpu_animate ? BTN_ACTIVE : BTN_NORMAL)) app.cpu_animate = !app.cpu_animate;
    ui_tip(nb, TR("Replay the phases of each stepped instruction"));
    y += S(38);

    char desc[320];
    if (!a) snprintf(desc, sizeof desc, "%s", TR("Press F11 to execute one instruction and watch the datapath."));
    else if (phase >= 0) phase_text(a, phase, desc, sizeof desc);
    else { char e[128]; z8_describe_effects(a, e, sizeof e); snprintf(desc, sizeof desc, TR("Completed in %d cycle%s. %s"), a->cycles, a->cycles > 1 ? "s" : "", e); }
    r_text_fit(FONT_UI, x, y, W, desc, th.text);
    y += S(30);

    /* While replaying, show pre-instruction values until writeback. */
    const Z8Regs *g = (a && phase >= 0 && phase < PH_WRITE) ? &a->before : &m->regs;
    if (a && app.cpu_phase >= PH_WRITE) g = &a->after;

    int H = r.y + r.h - y - S(14);
    int gx = imax(S(28), W / 14), gy = imax(S(16), H / 14);
    int bw = (W - 2 * gx) / 3, bh = (H - 2 * gy) / 3;
    if (bh < S(70)) bh = S(70);
    Rect B[C_N];
    B[C_PC] = rect(x, y, bw, bh);
    B[C_MEM] = rect(x, y + bh + gy, bw, bh);
    B[C_IO] = rect(x, y + 2 * (bh + gy), bw, bh);
    B[C_CTRL] = rect(x + bw + gx, y, bw, bh);
    B[C_REGS] = rect(x + bw + gx, y + bh + gy, bw, 2 * bh + gy);
    B[C_ALU] = rect(x + 2 * (bw + gx), y + bh + gy, bw, bh);
    B[C_FLAGS] = rect(x + 2 * (bw + gx), y + 2 * (bh + gy), bw, bh);
    Rect info = rect(x + 2 * (bw + gx), y, bw, bh);

    uint32_t u = a ? a->uses : 0;
    /* buses (drawn first) */
    vbus(CX(B[C_PC]), BY(B[C_PC]), CX(B[C_MEM]), B[C_MEM].y, ACT(PH_FETCH), t);
    bus(RX(B[C_MEM]), B[C_MEM].y + bh / 4, B[C_CTRL].x, BY(B[C_CTRL]) - bh / 4, ACT(PH_FETCH) || ACT(PH_DECODE), t);
    bus(RX(B[C_CTRL]), BY(B[C_CTRL]) - S(10), B[C_ALU].x, B[C_ALU].y + S(12), ACT(PH_EXEC) && (u & USE_ALU), t);
    bus(B[C_CTRL].x, B[C_CTRL].y + bh / 3, RX(B[C_PC]), B[C_PC].y + bh / 3, ACT(PH_WRITE) && (u & USE_BRANCH), t);
    int memw = ACT(PH_STORE) && (u & USE_MEM_WRITE), memr = ACT(PH_READ) && (u & USE_MEM_READ);
    if (memw && !memr) bus(B[C_REGS].x, CY(B[C_MEM]) + S(8), RX(B[C_MEM]), CY(B[C_MEM]) + S(8), 1, t);
    else bus(RX(B[C_MEM]), CY(B[C_MEM]) + S(8), B[C_REGS].x, CY(B[C_MEM]) + S(8), memr, t);
    if (ACT(PH_STORE) && (u & USE_IO_OUT)) bus(B[C_REGS].x, CY(B[C_IO]), RX(B[C_IO]), CY(B[C_IO]), 1, t);
    else bus(RX(B[C_IO]), CY(B[C_IO]), B[C_REGS].x, CY(B[C_IO]), ACT(PH_READ) && (u & USE_IO_IN), t);
    bus(RX(B[C_REGS]), CY(B[C_ALU]) - S(10), B[C_ALU].x, CY(B[C_ALU]) - S(10), ACT(PH_EXEC) && (u & USE_ALU) && (u & USE_REG_READ), t);
    bus(B[C_ALU].x, CY(B[C_ALU]) + S(12), RX(B[C_REGS]), CY(B[C_ALU]) + S(12), ACT(PH_WRITE) && (u & USE_ALU) && (u & USE_REG_WRITE), t);
    vbus(CX(B[C_ALU]), BY(B[C_ALU]), CX(B[C_FLAGS]), B[C_FLAGS].y, ACT(PH_WRITE) && (u & USE_FLAGS) && (u & USE_ALU), t);
    vbus(CX(B[C_CTRL]), BY(B[C_CTRL]), CX(B[C_REGS]), B[C_REGS].y, ACT(PH_WRITE) && !(u & USE_ALU) && (u & USE_REG_WRITE), t);

    int lh = r_lh(FONT_UI) + S(4);
    char s[128], s2[32];
    Rect c = box(B[C_PC], TR("PROGRAM COUNTER"), on[C_PC], TR("Holds the address of the next instruction. The stack pointer tracks the top of the stack."));
    r_textf(FONT_BIG, c.x, c.y, on[C_PC] ? th.acc : th.acc2, "%04X", g->pc);
    if (c.h > S(44)) r_textf(FONT_UI, c.x, c.y + S(30), th.dim, "SP %04X", g->sp);

    c = box(B[C_CTRL], TR("CONTROL UNIT"), on[C_CTRL], TR("Decodes the opcode in the instruction register and directs the other components."));
    if (a && a->insn.def) {
        z8_format_insn(&a->insn, DBG->prog, s, sizeof s);
        r_text_fit(FONT_BOLD, c.x, c.y, c.w, s, on[C_CTRL] ? th.acc : th.text);
        if (c.h > lh + S(14)) r_textf(FONT_UI, c.x, c.y + lh, th.dim, "IR %02X", a->insn.def->opcode);
        if (c.h > 2 * lh + S(14)) r_text_fit(FONT_SMALL, c.x, c.y + 2 * lh, c.w, z8_category_name(a->insn.def->cat), th.dim);
    } else r_text(FONT_BOLD, c.x, c.y, a ? TR("INTERRUPT") : TR("idle"), a ? th.acc3 : th.faint);

    c = box(B[C_MEM], TR("MEMORY INTERFACE"), on[C_MEM], TR("Connects the CPU to the 64 KB address space."));
    if (a && (u & (USE_MEM_READ | USE_MEM_WRITE)) && phase != PH_FETCH) {
        r_textf(FONT_BOLD, c.x, c.y, th.text, "%s %04X", u & USE_MEM_WRITE ? TR("WR") : TR("RD"), a->mem_addr);
        if (c.h > lh + S(14)) r_textf(FONT_UI, c.x, c.y + lh, th.acc, TR("data %02X"), a->mem_val);
        if (c.h > 2 * lh + S(14)) r_text_fit(FONT_SMALL, c.x, c.y + 2 * lh, c.w, TR(z8_region_at(a->mem_addr)->name), th.dim);
    } else if (a && a->insn.def) {
        z8_format_bytes(a->insn.bytes, a->insn.def->length, s2, sizeof s2);
        r_textf(FONT_BOLD, c.x, c.y, th.text, TR("FETCH %04X"), a->insn.addr);
        if (c.h > lh + S(14)) r_text_fit(FONT_UI, c.x, c.y + lh, c.w, s2, th.dim);
    } else r_text(FONT_UI, c.x, c.y, TR("idle"), th.faint);

    c = box(B[C_IO], TR("I/O INTERFACE"), on[C_IO], TR("Moves bytes between the CPU and peripheral ports."));
    if (a && (u & (USE_IO_IN | USE_IO_OUT))) {
        r_textf(FONT_BOLD, c.x, c.y, th.text, "%s %s", u & USE_IO_IN ? "IN" : "OUT", z8_ports[a->port].name);
        if (c.h > lh + S(14)) r_textf(FONT_UI, c.x, c.y + lh, th.acc, TR("data %02X"), a->io_val);
    } else r_text(FONT_UI, c.x, c.y, TR("idle"), th.faint);

    c = box(B[C_REGS], TR("REGISTER FILE"), on[C_REGS], TR("Four 8-bit registers. Cyan marks reads, amber marks writes."));
    int rh = imin(S(54), c.h / 4);
    for (int i = 0; i < 4; i++) {
        Rect q = rect(c.x, c.y + i * rh, c.w, rh - S(6));
        int rd = ACT(PH_READ) && (a->regs_read >> i & 1), wr = ACT(PH_WRITE) && (a->regs_written >> i & 1);
        Color k = wr ? th.acc2 : rd ? th.acc3 : th.line2;
        r_fill(q, rd || wr ? mix(th.inset, k, .15f) : th.inset); r_frame(q, k);
        int ty = q.y + (q.h - r_lh(FONT_BOLD)) / 2;
        r_text(FONT_BOLD, q.x + S(8), ty, z8_reg_name(i), th.acc3);
        r_textf(FONT_BOLD, q.x + S(30), ty, wr ? th.acc2 : th.text, "%02X", g->r[i]);
        bin8(g->r[i], s2);
        if (q.w > S(130)) r_text_r(FONT_SMALL, RX(q) - S(8), q.y + (q.h - r_lh(FONT_SMALL)) / 2, s2, th.dim);
    }

    c = box(B[C_ALU], "ALU", on[C_ALU], TR("Arithmetic logic unit: performs arithmetic, logic and shifts."));
    if (a && (u & USE_ALU)) {
        r_text_fit(FONT_BOLD, c.x, c.y, c.w, fmt("%s %02X, %02X", a->alu_op, a->alu_a, a->alu_b), th.text);
        if (c.h > lh + S(14)) r_textf(FONT_BOLD, c.x, c.y + lh, th.acc, "= %02X (%d)", a->alu_out, a->alu_out);
    } else r_text(FONT_UI, c.x, c.y, TR("idle"), th.faint);

    c = box(B[C_FLAGS], TR("FLAGS"), on[C_FLAGS], TR("Status bits recorded by the last ALU operation."));
    draw_flags(rect(c.x, c.y, c.w, imin(S(26), imax(S(16), c.h))), g->flags, 0);

    r_fill(info, th.inset); r_frame(info, th.line);
    r_text(FONT_SMALL, info.x + S(10), info.y + S(8), TR("UP NEXT"), th.dim);
    app_current_insn(s, sizeof s);
    r_text_fit(FONT_UI, info.x + S(10), info.y + S(28), info.w - S(20), DBG->ex.state == EX_HALTED ? TR("(halted)") : s, th.acc2);
    if (info.h > S(70)) r_text_fit(FONT_SMALL, info.x + S(10), info.y + S(28) + lh, info.w - S(20),
                                   fmt(TR("%llu instr / %llu cyc"), (unsigned long long)m->instructions, (unsigned long long)m->cycles), th.dim);
    r_unclip();
}
