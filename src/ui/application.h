#ifndef FZ_APPLICATION_H
#define FZ_APPLICATION_H
#include "ui.h"
#include "editor.h"
#include "debugger/debugger.h"
#include "assembler/disassembler.h"
#include "project/project.h"
#include "project/library.h"
#include "project/challenge.h"
#include "project/settings.h"

enum { SCR_BOOT, SCR_WELCOME, SCR_WORK };
enum { VIEW_CODE, VIEW_CPU, VIEW_MEM, VIEW_DISASM, VIEW_HW, VIEW_INFO, VIEW_LEARN, VIEW_COUNT };
enum { SIDE_EXAMPLES, SIDE_FILES, SIDE_ISA };
enum { BOT_TERM, BOT_TRACE, BOT_MSG, BOT_LOG };
enum { LOG_INFO, LOG_OK, LOG_WARN, LOG_ERR };

typedef struct { int level; char text[320]; } LogLine;
#define LOG_CAP 200
#define TOUR_STEPS 7

typedef struct {
    Z8Debugger *dbg;
    Z8Program *live;      /* background assembly of the current text (diagnostics) */
    int screen, view, side, bottom;
    char name[96], path[1024];
    const Z8Example *example;
    int dirty, stale;     /* unsaved edits / edits since last assembly */
    int seen_version;
    double edit_time;
    int live_pending;
    int speed, show_bytes, crt, theme, show_side;
    double step_acc, frame_until, last_step_time;
    float left_w, right_w, bottom_h; /* unscaled */
    LogLine log[LOG_CAP]; int nlog;
    char status[320]; int status_level; double status_time;
    /* memory view */
    int mem_sel, mem_top, mem_fmt, mem_follow, mem_nibble;
    char mem_query[64];
    /* cpu view */
    int cpu_phase; /* -1 = all */
    int cpu_animate;
    /* reference */
    int isa_sel;
    char isa_query[32];
    int side_scroll[3], scroll[16];
    int tour; /* -1 off */
    Rect tour_target[TOUR_STEPS];
    int learn_page;
    char files[64][260]; int nfiles;
    char solved[64];
    float reg_flash[4], flag_flash[5];
    uint8_t shown_r[4], shown_f;
    int menu_open;
    unsigned lessons_done;
    Z8ChallengeResult check;
    int has_check;
    char settings_path[1024];
    char saved_settings[1024];
} App;
extern App app;
#define DBG (app.dbg)
#define CPU (&app.dbg->m)

void app_init(void);
void app_shutdown(void);
/* Switches the interface language (Z8_LANG_ES or Z8_LANG_EN). */
void app_set_lang(int lang);
/* Load preferences from `path` and keep that file updated. */
void app_settings_open(const char *path);
void app_settings_flush(void);
void app_check_challenge(void);
void app_tick(double dt);
int app_can_close(void);
void app_log(int level, const char *f, ...);
void app_new(void);
void app_open(void);
void app_open_path(const char *path);
int app_save(int save_as);
void app_export(void);
void app_load_example(int i);
int app_assemble(void);
void app_run_toggle(void);
void app_stop(void);
void app_reset(void);
void app_step(int kind); /* 0 into, 1 over, 2 out */
void app_sync_breaks(void);
void app_toggle_addr_break(uint16_t a);
void app_refresh_files(void);
void app_mem_goto(int addr);
void app_show_isa(const char *mnemonic);
void app_start_tour(void);
void app_send_key(int k);
const Z8Program *app_view_prog(void);
Color app_state_color(void);
void app_current_insn(char *o, int n);

/* panels */
void panel_registers(Rect r);
void panel_memory(Rect r);
void panel_bottom(Rect r);
void panel_cpu(Rect r);
void panel_side(Rect r);
void panel_disasm(Rect r);
void panel_hardware(Rect r);
void panel_info(Rect r);
void panel_learn(Rect r);
void screen_boot(void);
void screen_welcome(void);
void draw_tour(void);
int tour_blocks_input(void);
void draw_display(Rect r);
void draw_leds(Rect r);
void draw_flags(Rect r, uint8_t flags, int interactive);
#endif
