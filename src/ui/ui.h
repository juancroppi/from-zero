/* Immediate-mode widgets and input state. */
#ifndef FZ_UI_H
#define FZ_UI_H
#include "renderer.h"
#include "i18n/i18n.h"

/* Key codes match Win32 virtual keys. */
enum { K_BACK = 8, K_TAB = 9, K_ENTER = 13, K_ESC = 27, K_SPACE = 32, K_PGUP = 33, K_PGDN = 34, K_END = 35,
       K_HOME = 36, K_LEFT = 37, K_UP = 38, K_RIGHT = 39, K_DOWN = 40, K_DEL = 46,
       K_F1 = 112, K_F2, K_F3, K_F4, K_F5, K_F6, K_F7, K_F8, K_F9, K_F10, K_F11, K_F12 };

enum { CUR_ARROW, CUR_IBEAM, CUR_HAND, CUR_SIZEWE, CUR_SIZENS };
enum { FOCUS_NONE, FOCUS_EDITOR, FOCUS_TERM, FOCUS_MEM, FOCUS_FIELD, FOCUS_NAV };

typedef struct {
    int mx, my, down, pressed, released, dbl, rpressed, wheel;
    int key, ctrl, shift, alt;
    char chars[64]; int nchars;
    int focus, cursor;
    const void *active;
    const void *field;
    double now, dt;
    char tip[1024];
    int blocked;
    int animating;
    /* Optional observer used by automated UI tests. */
    void (*observe)(Rect r, const char *label, int enabled);
} UI;
extern UI ui;

void ui_begin(void);
void ui_end(void);
int ui_hover(Rect r);
int ui_clicked(Rect r);            /* also registers r as a keyboard stop */
int ui_mouse_clicked(Rect r);      /* mouse only */
/* Keyboard navigation. Every stop registers once per frame in drawing order. */
void ui_nav_begin(int enabled);
void ui_nav_group(int group);      /* Ctrl+Tab jumps between groups */
void ui_nav_region(Rect r, int focus); /* a pane that owns the keyboard once entered */
void ui_nav_skip(int skip);
void ui_nav_offset(int n);         /* keeps identities stable in virtualized lists */
void ui_nav_page(Rect area);       /* PgUp/PgDn scroll the largest pane inside area */
int ui_nav_count(void);
Rect ui_nav_rect(void);
int ui_key(int k);                 /* consumes the key */
int ui_keymod(int k, int ctrl, int shift);
void ui_tip(Rect r, const char *fmt, ...);

enum { BTN_NORMAL, BTN_PRIMARY, BTN_ACTIVE, BTN_GHOST, BTN_DISABLED = 16 };
int ui_button(Rect r, const char *label, int style);
int ui_tab(Rect r, const char *label, int active);
/* Returns 1 when Enter is pressed. */
int ui_field(Rect r, char *buf, int cap, const char *placeholder);
void ui_focus_field(char *buf);
/* Vertical scrolling for a viewport. `off` is in pixels. */
void ui_scroll(Rect view, int *off, int content);
void ui_label(int x, int y, const char *s);
void ui_section(Rect r, const char *title);
float ui_approach(float v, float target, float speed);
const char *fmt(const char *f, ...);
void bin8(uint8_t v, char out[9]);
/* Strict hex parse (optional 0x prefix). Returns -1 if invalid or above max. */
int parse_hex(const char *s, int max);
#endif
