#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win32_platform.h"
#include "i18n/i18n.h"

HWND fz_hwnd;

static void to_w(const char *s, wchar_t *w, int n) { if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n)) w[0] = 0; }
static void to_u(const wchar_t *w, char *s, int n) { if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL)) s[0] = 0; }

double plat_time(void) {
    static LARGE_INTEGER f, t0;
    LARGE_INTEGER t;
    if (!f.QuadPart) { QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); }
    QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - t0.QuadPart) / (double)f.QuadPart;
}

void plat_clipboard_set(const char *s, int len) {
    if (!OpenClipboard(fz_hwnd)) return;
    EmptyClipboard();
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)len * 4 + 4);
    if (g) {
        wchar_t *w = GlobalLock(g);
        int k = 0;
        for (int i = 0; i < len; i++) {
            if (s[i] == '\n') w[k++] = '\r';
            w[k++] = (unsigned char)s[i];
        }
        w[k] = 0;
        GlobalUnlock(g);
        if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g);
    }
    CloseClipboard();
}

char *plat_clipboard_get(void) {
    if (!OpenClipboard(fz_hwnd)) return NULL;
    char *out = NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t *w = GlobalLock(h);
        if (w) {
            int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
            out = malloc((size_t)n + 1);
            if (out) WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

int plat_file_dialog(DlgKind kind, const char *initial, char *out, int cap) {
    wchar_t file[1024] = L"", dir[1024];
    char d[1024];
    plat_projects_dir(d, sizeof d);
    to_w(d, dir, 1024);
    if (initial) to_w(initial, file, 1024);
    OPENFILENAMEW o;
    memset(&o, 0, sizeof o);
    o.lStructSize = sizeof o;
    o.hwndOwner = fz_hwnd;
    o.lpstrFile = file;
    o.nMaxFile = 1024;
    o.lpstrInitialDir = dir;
    o.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    BOOL ok;
    if (kind == DLG_OPEN) {
        o.lpstrFilter = TR2(L"All supported\0*.fzproj;*.z8asm;*.asm;*.z8bin;*.bin\0Projects (*.fzproj)\0*.fzproj\0"
                        L"Assembly (*.z8asm;*.asm)\0*.z8asm;*.asm\0Machine code (*.z8bin;*.bin)\0*.z8bin;*.bin\0",
                        L"Todos los compatibles\0*.fzproj;*.z8asm;*.asm;*.z8bin;*.bin\0Proyectos (*.fzproj)\0*.fzproj\0"
                        L"Ensamblador (*.z8asm;*.asm)\0*.z8asm;*.asm\0Código máquina (*.z8bin;*.bin)\0*.z8bin;*.bin\0");
        o.lpstrTitle = TR2(NULL, L"Abrir");
        o.Flags |= OFN_FILEMUSTEXIST;
        ok = GetOpenFileNameW(&o);
    } else {
        o.Flags |= OFN_OVERWRITEPROMPT;
        if (kind == DLG_SAVE) {
            o.lpstrFilter = TR2(L"FROM ZERO project (*.fzproj)\0*.fzproj\0Assembly source (*.z8asm)\0*.z8asm\0",
                                L"Proyecto de FROM ZERO (*.fzproj)\0*.fzproj\0Código fuente ensamblador (*.z8asm)\0*.z8asm\0");
            o.lpstrTitle = TR2(NULL, L"Guardar como");
            o.lpstrDefExt = L"fzproj";
        } else {
            o.lpstrFilter = TR2(L"ZERO-8 binary (*.z8bin)\0*.z8bin\0Raw binary (*.bin)\0*.bin\0Listing (*.lst)\0*.lst\0",
                                L"Binario ZERO-8 (*.z8bin)\0*.z8bin\0Binario crudo (*.bin)\0*.bin\0Listado (*.lst)\0*.lst\0");
            o.lpstrTitle = TR2(NULL, L"Exportar código máquina");
            o.lpstrDefExt = L"z8bin";
        }
        ok = GetSaveFileNameW(&o);
    }
    if (!ok) {
        DWORD err = CommDlgExtendedError();
        if (err) {
            char m[96]; snprintf(m, sizeof m, TR("The file dialog failed (error 0x%04lX)."), (unsigned long)err);
            plat_error(m);
        }
        return 0;
    }
    to_u(file, out, cap);
    if (!out[0]) { plat_error(TR("The file path is too long.")); return 0; }
    return 1;
}

/* Message box buttons follow the Windows language, so relabel them to match the app. */
static HHOOK box_hook;
static LRESULT CALLBACK box_proc(int code, WPARAM wp, LPARAM lp) {
    if (code == HCBT_ACTIVATE) {
        HWND b = (HWND)wp;
        if (GetDlgItem(b, IDYES)) {
            SetDlgItemTextW(b, IDYES, TR2(L"&Yes", L"&Sí"));
            SetDlgItemTextW(b, IDNO, L"&No");
            SetDlgItemTextW(b, IDCANCEL, TR2(L"Cancel", L"Cancelar"));
        } else {
            SetDlgItemTextW(b, IDOK, TR2(L"OK", L"Aceptar"));
            SetDlgItemTextW(b, IDCANCEL, TR2(L"OK", L"Aceptar")); /* MB_OK boxes may use this id */
        }
    }
    return CallNextHookEx(box_hook, code, wp, lp);
}
static int message_box(const wchar_t *w, UINT flags) {
    box_hook = SetWindowsHookExW(WH_CBT, box_proc, NULL, GetCurrentThreadId());
    int r = MessageBoxW(fz_hwnd, w, L"FROM ZERO", flags);
    if (box_hook) UnhookWindowsHookEx(box_hook);
    box_hook = NULL;
    return r;
}

int plat_confirm_save(const char *name) {
    char m[256]; wchar_t w[256];
    snprintf(m, sizeof m, TR("Save changes to \"%s\"?"), name);
    to_w(m, w, 256);
    int r = message_box(w, MB_YESNOCANCEL | MB_ICONQUESTION);
    return r == IDYES ? 1 : r == IDNO ? 0 : -1;
}

void plat_error(const char *msg) { wchar_t w[512]; to_w(msg, w, 512); message_box(w, MB_OK | MB_ICONERROR); }
void plat_set_title(const char *t) { wchar_t w[256]; to_w(t, w, 256); SetWindowTextW(fz_hwnd, w); }
void plat_quit(void) { PostMessageW(fz_hwnd, WM_CLOSE, 0, 0); }

/* FROMZERO_HOME relocates projects and settings (portable use and testing). */
static int home_override(wchar_t *w, const wchar_t *leaf) {
    DWORD n = GetEnvironmentVariableW(L"FROMZERO_HOME", w, MAX_PATH);
    if (!n || n >= MAX_PATH) return 0;
    CreateDirectoryW(w, NULL);
    wcscat(w, leaf);
    return 1;
}

void plat_settings_path(char *out, int cap) {
    wchar_t w[MAX_PATH + 32];
    if (!home_override(w, L"\\settings.ini")) {
        if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, w))) { out[0] = 0; return; }
        wcscat(w, L"\\FromZero");
        CreateDirectoryW(w, NULL);
        wcscat(w, L"\\settings.ini");
    }
    to_u(w, out, cap);
}

void plat_projects_dir(char *out, int cap) {
    wchar_t w[MAX_PATH + 32];
    if (home_override(w, L"\\projects")) { CreateDirectoryW(w, NULL); to_u(w, out, cap); return; }
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, w))) wcscpy(w, L".");
    wcscat(w, L"\\FromZero");
    CreateDirectoryW(w, NULL);
    to_u(w, out, cap);
}

int plat_list_files(const char *dir, char names[][260], int max) {
    wchar_t w[1100];
    char pat[1100];
    snprintf(pat, sizeof pat, "%s\\*", dir);
    to_w(pat, w, 1100);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const wchar_t *e = wcsrchr(fd.cFileName, L'.');
        if (!e || (_wcsicmp(e, L".fzproj") && _wcsicmp(e, L".z8asm") && _wcsicmp(e, L".z8bin"))) continue;
        to_u(fd.cFileName, names[n], 260);
        if (names[n][0]) n++;
    } while (n < max && FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

void plat_open_folder(const char *dir) {
    wchar_t w[1024]; to_w(dir, w, 1024);
    if ((INT_PTR)ShellExecuteW(fz_hwnd, L"open", w, NULL, NULL, SW_SHOWNORMAL) <= 32) plat_error(TR("Could not open the projects folder."));
}
