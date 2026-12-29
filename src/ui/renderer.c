#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "renderer.h"
#include "i18n/i18n.h"

static const Theme themes[THEME_COUNT] = {
    {"Phosphor", 0x07090A, 0x0E1213, 0x141A1B, 0x090C0C, 0x1F2A2A, 0x31403F, 0xC9D3D0, 0x7C8C88, 0x4A5855,
     0x4CF08C, 0xFFB547, 0x4FD6E8, 0xE5605A, 0x1D3B33},
    {"Amber", 0x0A0806, 0x13100C, 0x1B1610, 0x0D0A07, 0x2C2419, 0x45392A, 0xDCCDB6, 0x94846C, 0x5C5040,
     0xFFB23E, 0xFFE08A, 0x7FC8B8, 0xF0604A, 0x3D2E18},
    {"Ice", 0x07090D, 0x0E1219, 0x141A24, 0x090C12, 0x1F2938, 0x30405A, 0xC8D2E0, 0x7A879C, 0x48546A,
     0x5CC8FF, 0xFFB86B, 0xB69CFF, 0xF0677A, 0x1C3350},
};
Theme th;
void theme_set(int i) { th = themes[iclamp(i, 0, THEME_COUNT - 1)]; }
const char *theme_name(int i) { return themes[i].name; }

float g_scale = 1;
int g_w, g_h;
static HDC dc;
static HBITMAP bmp;
static uint32_t *px;
static Rect clip;

typedef struct { int cw, lh, gw; uint8_t *g; } Font;
static Font fonts[FONT_COUNT];

static void build_font(Font *f, int size, int weight) {
    HDC d = CreateCompatibleDC(NULL);
    HFONT hf = CreateFontW(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    SelectObject(d, hf);
    TEXTMETRICW tm;
    GetTextMetricsW(d, &tm);
    f->cw = tm.tmAveCharWidth; f->lh = tm.tmHeight; f->gw = f->cw + 4;
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    int W = f->gw * 192, H = f->lh;
    bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    uint32_t *bits;
    HBITMAP b = CreateDIBSection(d, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (!b) { MessageBoxW(NULL, TR2(L"Could not create fonts.", L"No se pudieron crear las fuentes."), L"FROM ZERO", MB_ICONERROR); ExitProcess(1); }
    SelectObject(d, b);
    memset(bits, 0, (size_t)W * H * 4);
    SetBkMode(d, TRANSPARENT); SetTextColor(d, RGB(255, 255, 255));
    for (int i = 0; i < 191; i++) { wchar_t ch = (wchar_t)(i < 95 ? 32 + i : 160 + i - 95); TextOutW(d, i * f->gw + 1, 0, &ch, 1); }
    GdiFlush();
    free(f->g);
    f->g = malloc((size_t)W * H);
    if (!f->g) abort();
    for (int i = 0; i < 191; i++)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < f->gw; x++) f->g[(i * H + y) * f->gw + x] = (uint8_t)(bits[y * W + i * f->gw + x] >> 8);
    DeleteDC(d); DeleteObject(b); DeleteObject(hf);
}

void r_init(float scale) {
    g_scale = scale;
    if (!dc) dc = CreateCompatibleDC(NULL);
    build_font(&fonts[FONT_SMALL], S(12), FW_NORMAL);
    build_font(&fonts[FONT_UI], S(14), FW_NORMAL);
    build_font(&fonts[FONT_BOLD], S(14), FW_BOLD);
    build_font(&fonts[FONT_CODE], S(15), FW_NORMAL);
    build_font(&fonts[FONT_BIG], S(22), FW_BOLD);
    build_font(&fonts[FONT_TITLE], S(64), FW_BOLD);
}

void r_resize(int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (bmp && w == g_w && h == g_h) return;
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HBITMAP nb = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!nb) { if (bmp) return; MessageBoxW(NULL, TR2(L"Could not allocate the drawing surface.", L"No se pudo reservar la superficie de dibujo."), L"FROM ZERO", MB_ICONERROR); ExitProcess(1); }
    px = bits;
    SelectObject(dc, nb);
    if (bmp) DeleteObject(bmp);
    bmp = nb; g_w = w; g_h = h;
    r_unclip();
}
void *r_dc(void) { return dc; }
void r_shutdown(void) {
    if (dc) DeleteDC(dc);
    if (bmp) DeleteObject(bmp);
    dc = NULL; bmp = NULL; px = NULL;
    for (int i = 0; i < FONT_COUNT; i++) { free(fonts[i].g); fonts[i].g = NULL; }
}

int r_save_bmp(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    BITMAPFILEHEADER fh; BITMAPINFOHEADER ih;
    memset(&fh, 0, sizeof fh); memset(&ih, 0, sizeof ih);
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + g_w * g_h * 4;
    ih.biSize = sizeof ih; ih.biWidth = g_w; ih.biHeight = -g_h; ih.biPlanes = 1; ih.biBitCount = 32;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(px, 4, (size_t)g_w * g_h, f);
    fclose(f);
    return 1;
}

static Rect isect(Rect a, Rect b) {
    int x0 = imax(a.x, b.x), y0 = imax(a.y, b.y), x1 = imin(a.x + a.w, b.x + b.w), y1 = imin(a.y + a.h, b.y + b.h);
    return rect(x0, y0, imax(0, x1 - x0), imax(0, y1 - y0));
}
void r_clip(Rect r) { clip = isect(r, rect(0, 0, g_w, g_h)); }
void r_unclip(void) { clip = rect(0, 0, g_w, g_h); }
Rect r_get_clip(void) { return clip; }

static inline uint32_t blend(uint32_t d, uint32_t s, int a) {
    uint32_t rb = ((s & 0xFF00FF) * a + (d & 0xFF00FF) * (256 - a)) >> 8 & 0xFF00FF;
    uint32_t g = ((s & 0x00FF00) * a + (d & 0x00FF00) * (256 - a)) >> 8 & 0x00FF00;
    return rb | g;
}
static inline uint32_t addc(uint32_t d, uint32_t s, int a) {
    int r = (d >> 16 & 255) + ((s >> 16 & 255) * a >> 8), g = (d >> 8 & 255) + ((s >> 8 & 255) * a >> 8),
        b = (d & 255) + ((s & 255) * a >> 8);
    return (uint32_t)(imin(r, 255) << 16 | imin(g, 255) << 8 | imin(b, 255));
}
Color mix(Color a, Color b, float t) { return blend(a, b, iclamp((int)(t * 256), 0, 256)); }

void r_fill(Rect r, Color c) {
    r = isect(r, clip);
    for (int y = r.y; y < r.y + r.h; y++) { uint32_t *p = px + y * g_w + r.x; for (int x = 0; x < r.w; x++) p[x] = c; }
}
void r_fill_a(Rect r, Color c, int a) {
    if (a <= 0) return;
    if (a >= 256) { r_fill(r, c); return; }
    r = isect(r, clip);
    for (int y = r.y; y < r.y + r.h; y++) { uint32_t *p = px + y * g_w + r.x; for (int x = 0; x < r.w; x++) p[x] = blend(p[x], c, a); }
}
void r_hline(int x, int y, int w, Color c) { r_fill(rect(x, y, w, 1), c); }
void r_vline(int x, int y, int h, Color c) { r_fill(rect(x, y, 1, h), c); }
void r_frame(Rect r, Color c) {
    r_hline(r.x, r.y, r.w, c); r_hline(r.x, r.y + r.h - 1, r.w, c);
    r_vline(r.x, r.y, r.h, c); r_vline(r.x + r.w - 1, r.y, r.h, c);
}
static inline void put(int x, int y, Color c, int a) {
    if (inside(clip, x, y)) { uint32_t *p = px + y * g_w + x; *p = blend(*p, c, a); }
}
void r_line(int x0, int y0, int x1, int y1, Color c) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        put(x0, y0, c, 256);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
void r_circle(int cx, int cy, int rad, Color c) {
    for (int y = -rad - 1; y <= rad + 1; y++)
        for (int x = -rad - 1; x <= rad + 1; x++) {
            float d = sqrtf((float)(x * x + y * y)) - rad;
            int a = (int)((0.5f - d) * 256);
            if (a > 0) put(cx + x, cy + y, c, imin(a, 256));
        }
}
void r_glow(int cx, int cy, int rad, Color c, int s) {
    Rect r = isect(rect(cx - rad, cy - rad, rad * 2, rad * 2), clip);
    for (int y = r.y; y < r.y + r.h; y++)
        for (int x = r.x; x < r.x + r.w; x++) {
            float d = 1.0f - (float)((x - cx) * (x - cx) + (y - cy) * (y - cy)) / (float)(rad * rad);
            if (d > 0) px[y * g_w + x] = addc(px[y * g_w + x], c, (int)(d * d * s));
        }
}
void r_glow_rect(Rect b, int sp, Color c, int s) {
    Rect r = isect(inset(b, -sp), clip);
    for (int y = r.y; y < r.y + r.h; y++) {
        int dy = y < b.y ? b.y - y : y >= b.y + b.h ? y - (b.y + b.h) + 1 : 0;
        for (int x = r.x; x < r.x + r.w; x++) {
            int dx = x < b.x ? b.x - x : x >= b.x + b.w ? x - (b.x + b.w) + 1 : 0;
            if (!dx && !dy) { x = b.x + b.w - 1; continue; }
            float d = 1.0f - sqrtf((float)(dx * dx + dy * dy)) / sp;
            if (d > 0) px[y * g_w + x] = addc(px[y * g_w + x], c, (int)(d * d * s));
        }
    }
}
void r_grid(Rect r, int step, Color c) {
    for (int x = r.x; x < r.x + r.w; x += step) r_vline(x, r.y, r.h, c);
    for (int y = r.y; y < r.y + r.h; y += step) r_hline(r.x, y, r.w, c);
}
void r_corners(Rect r, int l, Color c) {
    int x1 = r.x + r.w - 1, y1 = r.y + r.h - 1;
    r_hline(r.x, r.y, l, c); r_vline(r.x, r.y, l, c);
    r_hline(x1 - l + 1, r.y, l, c); r_vline(x1, r.y, l, c);
    r_hline(r.x, y1, l, c); r_vline(r.x, y1 - l + 1, l, c);
    r_hline(x1 - l + 1, y1, l, c); r_vline(x1, y1 - l + 1, l, c);
}
void r_tri(int x, int y, int s, int dir, Color c) {
    for (int i = 0; i < s; i++) {
        int half = (s - i) / 2 + ((s - i) & 1);
        if (dir == 0) r_vline(x + i, y - half, half * 2, c);
        else if (dir == 3) r_vline(x - i, y - half, half * 2, c);
        else if (dir == 1) r_hline(x - half, y + i, half * 2, c);
        else r_hline(x - half, y - i, half * 2, c);
    }
}
void r_scanlines(Rect r, int s) {
    r = isect(r, clip);
    int step = imax(2, S(3));
    for (int y = r.y; y < r.y + r.h; y++)
        if (y % step == 0) { uint32_t *p = px + y * g_w; for (int x = r.x; x < r.x + r.w; x++) p[x] = blend(p[x], 0, s); }
}
void r_vignette(Rect b) {
    Rect r = isect(b, clip);
    int e = S(40);
    for (int y = r.y; y < r.y + r.h; y++) {
        int dy = imin(y - b.y, b.y + b.h - 1 - y);
        for (int x = r.x; x < r.x + r.w; x++) {
            int d = imin(dy, imin(x - b.x, b.x + b.w - 1 - x));
            if (d >= e) { x = b.x + b.w - 1 - e; continue; }
            int a = (e - d) * (e - d) * 120 / (e * e);
            px[y * g_w + x] = blend(px[y * g_w + x], 0, a);
        }
    }
}

int r_cw(int f) { return fonts[f].cw; }
int r_lh(int f) { return fonts[f].lh; }
/* Decodes one UTF-8 sequence to a Latin-1 glyph code ('?' for anything else). */
static int utf8_next(const char *s, int n, int *adv) {
    int c = (unsigned char)s[0], k = c >= 0xF0 && c < 0xF8 ? 4 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xC2 && c < 0xE0 ? 2 : 1;
    *adv = 1;
    if (c < 128) return c;
    if (k == 1 || k > n) return '?';
    for (int i = 1; i < k; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) return '?';
    *adv = k;
    return c <= 0xC3 ? (c & 3) << 6 | ((unsigned char)s[1] & 63) : '?';
}
static int utf8_len(const char *s, int n) { int k = 0, a; for (int i = 0; i < n; i += a, k++) utf8_next(s + i, n - i, &a); return k; }
int r_text_w(int f, const char *s) { return utf8_len(s, (int)strlen(s)) * fonts[f].cw; }

static void glyphs(int fi, int x, int y, const char *s, int n, Color c, int add) {
    Font *f = &fonts[fi];
    if (y >= clip.y + clip.h || y + f->lh <= clip.y) return;
    int y0 = imax(0, clip.y - y), y1 = imin(f->lh, clip.y + clip.h - y);
    for (int i = 0, adv = 1; i < n; i += adv, x += f->cw) {
        if (x >= clip.x + clip.w) break;
        int ch = utf8_next(s + i, n - i, &adv);
        if (x + f->gw < clip.x) continue;
        if (ch == ' ') continue;
        if (ch < 32 || (ch > 126 && ch < 160)) ch = '?';
        const uint8_t *g = f->g + (ch < 160 ? ch - 32 : ch - 160 + 95) * f->lh * f->gw;
        int gx = x - 1, a0 = imax(0, clip.x - gx), a1 = imin(f->gw, clip.x + clip.w - gx);
        for (int yy = y0; yy < y1; yy++) {
            const uint8_t *row = g + yy * f->gw;
            uint32_t *p = px + (y + yy) * g_w;
            for (int xx = a0; xx < a1; xx++) {
                int a = row[xx];
                if (!a) continue;
                p[gx + xx] = add ? addc(p[gx + xx], c, a * add >> 8) : blend(p[gx + xx], c, a + (a >> 7));
            }
        }
    }
}
int r_textn(int f, int x, int y, const char *s, int n, Color c) { glyphs(f, x, y, s, n, c, 0); return utf8_len(s, n) * fonts[f].cw; }
int r_text(int f, int x, int y, const char *s, Color c) { return r_textn(f, x, y, s, (int)strlen(s), c); }
int r_textf(int f, int x, int y, Color c, const char *fmt, ...) {
    char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    return r_text(f, x, y, b, c);
}
void r_text_glow(int f, int x, int y, const char *s, Color c) {
    int n = (int)strlen(s), d = imax(1, fonts[f].lh / 16);
    for (int k = 1; k <= 3; k++) {
        int o = d * k, a = 40 / k;
        glyphs(f, x - o, y, s, n, c, a); glyphs(f, x + o, y, s, n, c, a);
        glyphs(f, x, y - o, s, n, c, a); glyphs(f, x, y + o, s, n, c, a);
    }
    glyphs(f, x, y, s, n, c, 0);
}
void r_text_c(int f, Rect r, const char *s, Color c) {
    r_text(f, r.x + (r.w - r_text_w(f, s)) / 2, r.y + (r.h - fonts[f].lh) / 2, s, c);
}
void r_text_r(int f, int right, int y, const char *s, Color c) { r_text(f, right - r_text_w(f, s), y, s, c); }
void r_text_fit(int f, int x, int y, int maxw, const char *s, Color c) {
    int len = (int)strlen(s), n = utf8_len(s, len), m = maxw / fonts[f].cw;
    if (m <= 0) return;
    if (n <= m) { r_textn(f, x, y, s, len, c); return; }
    int keep = m < 3 ? m : m - 2, b = 0, a;
    for (int i = 0; i < keep; i++, b += a) utf8_next(s + b, len - b, &a);
    r_textn(f, x, y, s, b, c);
    if (m < 3) return;
    r_text(f, x + (m - 2) * fonts[f].cw, y, "..", c);
}
int r_wrap(int f, int x, int y, int w, const char *s, Color c, int draw) {
    int cols = imax(8, w / fonts[f].cw), lh = fonts[f].lh + S(4), h = 0;
    while (*s) {
        int n = 0, brk = -1, len = (int)strlen(s);
        for (int k = 0, a; s[n] && s[n] != '\n' && k < cols; k++, n += a) {
            if (s[n] == ' ') brk = n;
            utf8_next(s + n, len - n, &a);
        }
        int adv = n;
        if (s[n] == '\n') adv = n + 1;
        else if (s[n] && s[n] != ' ' && brk > 0) { n = brk; adv = n + 1; }
        else if (s[n] == ' ') adv = n + 1;
        if (draw) r_textn(f, x, y + h, s, n, c);
        h += lh; s += adv;
    }
    return h;
}
