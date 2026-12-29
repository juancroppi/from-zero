/* Software drawing layer. Glyphs are rasterized by GDI into a cache and
 * composited into a 32-bit DIB that is presented with BitBlt. */
#ifndef FZ_RENDERER_H
#define FZ_RENDERER_H
#include <stdint.h>

typedef uint32_t Color; /* 0xRRGGBB */
typedef struct { int x, y, w, h; } Rect;

enum { FONT_SMALL, FONT_UI, FONT_BOLD, FONT_CODE, FONT_BIG, FONT_TITLE, FONT_COUNT };

typedef struct {
    const char *name;
    Color bg, panel, panel2, inset, line, line2, text, dim, faint;
    Color acc, acc2, acc3, err, sel;
} Theme;
extern Theme th;
#define THEME_COUNT 3
void theme_set(int i);
const char *theme_name(int i);

extern float g_scale;
extern int g_w, g_h;
static inline int S(float v) { return (int)(v * g_scale + 0.5f); }
static inline Rect rect(int x, int y, int w, int h) { Rect r = {x, y, w, h}; return r; }
static inline Rect inset(Rect r, int d) { return rect(r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d); }
static inline int inside(Rect r, int x, int y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int iclamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

void r_init(float scale);
void r_resize(int w, int h);
void *r_dc(void);
void r_shutdown(void);
int r_save_bmp(const char *path);

void r_clip(Rect r);
void r_unclip(void);
Rect r_get_clip(void);

Color mix(Color a, Color b, float t);
void r_fill(Rect r, Color c);
void r_fill_a(Rect r, Color c, int alpha);
void r_frame(Rect r, Color c);
void r_hline(int x, int y, int w, Color c);
void r_vline(int x, int y, int h, Color c);
void r_line(int x0, int y0, int x1, int y1, Color c);
void r_circle(int cx, int cy, int rad, Color c);
void r_glow(int cx, int cy, int rad, Color c, int strength);
void r_glow_rect(Rect r, int spread, Color c, int strength);
void r_grid(Rect r, int step, Color c);
void r_corners(Rect r, int len, Color c);
void r_tri(int x, int y, int size, int dir, Color c); /* dir 0 right, 1 down, 2 up, 3 left */
void r_scanlines(Rect r, int strength);
void r_vignette(Rect r);

int r_cw(int font);
int r_lh(int font);
int r_text(int font, int x, int y, const char *s, Color c);
int r_textn(int font, int x, int y, const char *s, int n, Color c);
int r_textf(int font, int x, int y, Color c, const char *fmt, ...);
void r_text_glow(int font, int x, int y, const char *s, Color c);
void r_text_c(int font, Rect r, const char *s, Color c);   /* centered */
void r_text_r(int font, int right, int y, const char *s, Color c);
void r_text_fit(int font, int x, int y, int maxw, const char *s, Color c);
int r_text_w(int font, const char *s);
/* Word-wrapped text; returns height used. draw=0 only measures. */
int r_wrap(int font, int x, int y, int w, const char *s, Color c, int draw);
#endif
