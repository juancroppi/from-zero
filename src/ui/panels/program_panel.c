#include "ui/application.h"
#include "platform/windows/win32_platform.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static Color level_color(const char *g) {
    if (!strcmp(g, "beginner")) return th.acc;
    if (!strcmp(g, "intermediate")) return th.acc3;
    if (!strcmp(g, "advanced")) return th.acc2;
    if (!strcmp(g, "visual")) return mix(th.acc3, th.err, .45f);
    return mix(th.acc2, th.err, .5f);
}

static int row_item(Rect r, const char *label, int sel, Color mark) {
    int hov = ui_hover(r);
    if (sel) { r_fill(r, mix(th.panel, th.acc, .12f)); r_fill(rect(r.x, r.y, S(2), r.h), th.acc); }
    else if (hov) r_fill(r, th.panel2);
    r_fill(rect(r.x + S(14), r.y + r.h / 2 - S(3), S(6), S(6)), mark);
    r_text_fit(FONT_UI, r.x + S(30), r.y + (r.h - r_lh(FONT_UI)) / 2, r.w - S(40), label, sel ? th.acc : hov ? th.text : mix(th.text, th.dim, .3f));
    if (hov) ui.cursor = CUR_HAND;
    return ui_clicked(r);
}

static void examples(Rect r) {
    static int content;
    int *off = &app.side_scroll[0];
    ui_scroll(r, off, content);
    r_clip(r);
    int y = r.y + S(6) - *off;
    const char *grp = "";
    for (int i = 0; i < z8_library_count(); i++) {
        const Z8Example *e = z8_library_get(i);
        if (strcmp(grp, e->group)) {
            grp = e->group;
            char up[32]; int k = 0;
            for (; grp[k] && k < 31; k++) up[k] = (char)toupper((unsigned char)grp[k]);
            up[k] = 0;
            y += S(8);
            r_text(FONT_SMALL, r.x + S(14), y, up, level_color(grp));
            y += S(20);
        }
        Rect it = rect(r.x, y, r.w - S(10), S(26));
        const char *nm = e->name;
        if (!strncmp(nm, "Challenge: ", 11)) nm += 11;
        ui_tip(it, "%s", e->desc);
        if (row_item(it, app.solved[i] ? fmt("%s  [done]", nm) : nm, app.example == e, app.solved[i] ? th.acc : mix(th.panel, level_color(grp), .7f)))
            app_load_example(i);
        y += S(26);
    }
    content = y + *off - r.y + S(10);
    r_unclip();
}

static void files(Rect r) {
    int x = r.x + S(12), w = r.w - S(24), y = r.y + S(12), hw = (w - S(6)) / 2;
    if (ui_button(rect(x, y, hw, S(28)), "NEW", 0)) app_new();
    if (ui_button(rect(x + hw + S(6), y, hw, S(28)), "OPEN...", 0)) app_open();
    y += S(34);
    if (ui_button(rect(x, y, hw, S(28)), "SAVE", 0)) app_save(0);
    if (ui_button(rect(x + hw + S(6), y, hw, S(28)), "EXPORT", 0)) app_export();
    y += S(44);
    ui_section(rect(x, y, w, 0), "SAVED PROJECTS"); y += S(24);
    Rect list = rect(r.x, y, r.w, r.y + r.h - y - S(44));
    int *off = &app.side_scroll[1];
    ui_scroll(list, off, app.nfiles * S(28));
    r_clip(list);
    if (!app.nfiles) r_wrap(FONT_UI, x, y, w, "Projects saved in Documents\\FromZero appear here.", th.faint, 1);
    char d[1024] = "";
    if (app.nfiles) plat_projects_dir(d, sizeof d);
    for (int i = 0; i < app.nfiles; i++) {
        char p[1300];
        snprintf(p, sizeof p, "%s\\%s", d, app.files[i]);
        if (row_item(rect(r.x, y + i * S(28) - *off, r.w - S(10), S(28)), app.files[i], !strcmp(p, app.path),
                     z8_has_ext(p, ".fzproj") ? th.acc : th.acc3)) app_open_path(p);
    }
    r_unclip();
    if (ui_button(rect(x, r.y + r.h - S(38), w, S(28)), "OPEN FOLDER", 0)) { char d[1024]; plat_projects_dir(d, sizeof d); plat_open_folder(d); }
}

static int contains(const char *h, const char *n) {
    for (; *h; h++) {
        int i = 0;
        while (n[i] && toupper((unsigned char)h[i]) == toupper((unsigned char)n[i])) i++;
        if (!n[i]) return 1;
    }
    return !*n;
}

static void reference(Rect r) {
    int x = r.x + S(10), w = r.w - S(20);
    ui_field(rect(x, r.y + S(10), w, S(26)), app.isa_query, sizeof app.isa_query, "Filter instructions");
    const Z8InsnDef *d = &z8_isa[app.isa_sel];
    int det_h = imin(r.h / 2, S(250));
    Rect list = rect(r.x, r.y + S(44), r.w, r.h - S(44) - det_h);
    static int content;
    int *off = &app.side_scroll[2];
    int jump = *off < 0;
    if (jump) *off = 0; else ui_scroll(list, off, content);
    r_clip(list);
    int y = list.y - *off, cat = -1;
    for (int i = 0; i < OP_COUNT; i++) {
        const Z8InsnDef *e = &z8_isa[i];
        if (app.isa_query[0] && !contains(e->mnemonic, app.isa_query) && !contains(e->behavior, app.isa_query)) continue;
        if ((int)e->cat != cat) { cat = e->cat; r_text(FONT_SMALL, x + S(4), y + S(8), z8_category_name(e->cat), th.acc2); y += S(26); }
        if (jump && i == app.isa_sel) { *off = imax(0, y - list.y - list.h / 3); ui.animating = 1; }
        Rect it = rect(r.x, y, r.w - S(10), S(22));
        int sel = i == app.isa_sel;
        if (sel) r_fill(it, mix(th.panel, th.acc, .14f)); else if (ui_hover(it)) r_fill(it, th.panel2);
        r_text(FONT_BOLD, x + S(4), y + S(3), e->mnemonic, sel ? th.acc : th.text);
        r_text_fit(FONT_SMALL, x + S(64), y + S(5), it.w - S(76), z8_form_syntax(e->form), th.dim);
        if (ui_hover(it)) ui.cursor = CUR_HAND;
        if (ui_clicked(it)) app.isa_sel = i;
        y += S(22);
    }
    content = y + (jump ? 0 : *off) - list.y + S(8);
    r_unclip();

    Rect det = rect(r.x, r.y + r.h - det_h, r.w, det_h);
    r_fill(det, th.inset); r_hline(det.x, det.y, det.w, th.line2);
    Rect txt = rect(det.x, det.y + 1, det.w, imax(0, det.h - S(42)));
    static int dcontent, dsel = -1;
    int *doff = &app.scroll[10];
    if (dsel != app.isa_sel) { dsel = app.isa_sel; *doff = 0; }
    ui_scroll(txt, doff, dcontent);
    r_clip(txt);
    y = det.y + S(10) - *doff;
    r_text_fit(FONT_BOLD, x, y, w, fmt("%s %s", d->mnemonic, z8_form_syntax(d->form)), th.acc); y += S(24);
    char fl[8]; z8_flags_mask_text(d->flags, fl);
    r_textf(FONT_SMALL, x, y, th.dim, "OP %02X  %dB  %d CYC  F:%s", d->opcode, d->length, d->cycles, fl); y += S(18);
    r_textf(FONT_SMALL, x, y, th.faint, "[%s]", z8_form_encoding(d->form)); y += S(22);
    y += r_wrap(FONT_UI, x, y, w, d->behavior, th.text, 1) + S(6);
    r_text_fit(FONT_UI, x, y, w, d->example, th.acc3);
    dcontent = y + *doff - txt.y + S(24);
    r_clip(det);
    Rect ib = rect(x, det.y + det.h - S(36), w, S(26));
    if (ui_button(ib, "INSERT EXAMPLE", 0)) { app.view = VIEW_CODE; ed_insert(d->example); ui.focus = FOCUS_EDITOR; }
    r_unclip();
}

void panel_side(Rect r) {
    r_fill(r, th.panel);
    r_vline(r.x + r.w - 1, r.y, r.h, th.line);
    static const char *t[] = {"LIBRARY", "FILES", "ISA"};
    int w = r.w / 3;
    for (int i = 0; i < 3; i++)
        if (ui_tab(rect(r.x + i * w, r.y, w, S(34)), t[i], app.side == i)) { app.side = i; if (i == SIDE_FILES) app_refresh_files(); }
    ui_tip(rect(r.x, r.y, w, S(34)), "Example programs and challenges");
    ui_tip(rect(r.x + 2 * w, r.y, w, S(34)), "Instruction set reference (F1)");
    r_hline(r.x, r.y + S(34), r.w, th.line);
    Rect b = rect(r.x, r.y + S(35), r.w - 1, r.h - S(35));
    if (app.side == SIDE_EXAMPLES) examples(b);
    else if (app.side == SIDE_FILES) files(b);
    else reference(b);
}
