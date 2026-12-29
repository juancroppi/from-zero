#ifndef FZ_PLATFORM_H
#define FZ_PLATFORM_H
#include <stddef.h>

double plat_time(void); /* seconds */
void plat_clipboard_set(const char *s, int len);
char *plat_clipboard_get(void); /* malloc'd or NULL */

typedef enum { DLG_OPEN, DLG_SAVE, DLG_EXPORT } DlgKind;
int plat_file_dialog(DlgKind kind, const char *initial, char *out, int cap);
/* 1 = yes, 0 = no, -1 = cancel */
int plat_confirm_save(const char *name);
void plat_error(const char *msg);
void plat_set_title(const char *title);
void plat_quit(void);
void plat_projects_dir(char *out, int cap);
int plat_list_files(const char *dir, char names[][260], int max);
void plat_open_folder(const char *dir);
/* Path of the per-user settings file, or "" if unavailable. */
void plat_settings_path(char *out, int cap);
#endif
