#include "i18n/i18n.h"
#include "project.h"
#include "core/lowlevel.h"
#include "assembler/lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>

static FILE *open_utf8(const char *path, const wchar_t *mode) {
    wchar_t w[1024];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024)) return NULL;
    return _wfopen(w, mode);
}

char *z8_read_file(const char *path, int *len) {
    FILE *f = open_utf8(path, L"rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0 || n > 4 * 1024 * 1024) { fclose(f); return NULL; }
    char *b = malloc((size_t)n + 1);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    if (b) { b[n] = 0; if (len) *len = (int)n; }
    return b;
}

/* Write to a temporary file first so a failed save never truncates the original. */
int z8_write_file(const char *path, const void *data, int len) {
    wchar_t w[1024], tmp[1040];
    if (len < 0 || !MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024)) return 0;
    _snwprintf(tmp, 1040, L"%ls.fztmp", w);
    tmp[1039] = 0;
    FILE *f = _wfopen(tmp, L"wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, (size_t)len, f) == (size_t)len;
    ok = fclose(f) == 0 && ok;
    if (ok) ok = MoveFileExW(tmp, w, MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) DeleteFileW(tmp);
    return ok;
}

char **z8_utf8_args(int *argc, char **argv) {
    int n;
    wchar_t **w = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!w) return argv;
    char **out = calloc((size_t)n + 1, sizeof *out);
    if (!out) { LocalFree(w); return argv; }
    for (int i = 0; i < n; i++) {
        int k = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
        out[i] = malloc((size_t)k + 1);
        if (!out[i]) abort();
        WideCharToMultiByte(CP_UTF8, 0, w[i], -1, out[i], k, NULL, NULL);
    }
    LocalFree(w);
    *argc = n;
    return out;
}

char *z8_normalize_text(const char *s) {
    if ((unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) s += 3;
    size_t n = strlen(s), tabs = 0;
    for (size_t i = 0; i < n; i++) tabs += s[i] == '\t';
    char *o = malloc(n + tabs * 3 + 1), *w = o;
    if (!o) abort();
    int col = 0;
    for (; *s; s++) {
        if (*s == '\r') continue;
        if (*s == '\t') { do { *w++ = ' '; col++; } while (col % 4); continue; }
        *w++ = *s;
        col = *s == '\n' ? 0 : col + 1;
    }
    *w = 0;
    return o;
}

int z8_has_ext(const char *path, const char *ext) {
    size_t a = strlen(path), b = strlen(ext);
    return a >= b && !z8_stricmp(path + a - b, ext);
}

void z8_project_clear(Z8Project *p) { free(p->source); memset(p, 0, sizeof *p); p->speed = -1; }

char *z8_project_serialize(const Z8Project *p) {
    size_t cap = strlen(p->source) + 2048;
    char *o = malloc(cap);
    if (!o) abort();
    size_t k = (size_t)snprintf(o, cap, "FROMZERO-PROJECT 1\nname=%s\n", p->name);
    if (p->speed >= 0) k += (size_t)snprintf(o + k, cap - k, "speed=%d\n", p->speed);
    k += (size_t)snprintf(o + k, cap - k, "breaks=");
    for (int i = 0; i < p->nbreaks; i++) k += (size_t)snprintf(o + k, cap - k, i ? ",%d" : "%d", p->breaks[i]);
    snprintf(o + k, cap - k, "\n--- source ---\n%s", p->source);
    return o;
}

int z8_project_parse(const char *text, Z8Project *p, char *err, int cap) {
    memset(p, 0, sizeof *p); p->speed = -1;
    char *t = z8_normalize_text(text);
    const char *magic = "FROMZERO-PROJECT 1\n";
    if (strncmp(t, magic, strlen(magic))) { snprintf(err, cap, "%s", TR("Not a FROM ZERO project (or unsupported version)")); free(t); return 0; }
    char *c = t + strlen(magic);
    for (;;) {
        char *e = strchr(c, '\n');
        if (!e) { snprintf(err, cap, "%s", TR("Project file has no source section")); free(t); return 0; }
        *e = 0;
        if (!strcmp(c, "--- source ---")) { p->source = z8_normalize_text(e + 1); break; }
        if (!strncmp(c, "name=", 5)) snprintf(p->name, sizeof p->name, "%s", c + 5);
        else if (!strncmp(c, "speed=", 6)) p->speed = atoi(c + 6);
        else if (!strncmp(c, "breaks=", 7)) {
            char *q = c + 7;
            while (*q && p->nbreaks < Z8_MAX_SAVED_BREAKS) {
                char *end; long v = strtol(q, &end, 10);
                if (end == q) break;
                if (v > 0) p->breaks[p->nbreaks++] = (int)v;
                q = *end == ',' ? end + 1 : end;
            }
        }
        c = e + 1;
    }
    free(t);
    return 1;
}

static void base_name(const char *path, char *o, size_t n) {
    const char *b = path;
    for (const char *c = path; *c; c++) if (*c == '/' || *c == '\\') b = c + 1;
    snprintf(o, n, "%s", b);
    char *dot = strrchr(o, '.');
    if (dot && dot != o) *dot = 0;
}

int z8_project_load(const char *path, Z8Project *p, char *err, int cap) {
    int len;
    char *t = z8_read_file(path, &len);
    if (!t) { snprintf(err, cap, "%s", TR("Could not read file (missing, inaccessible or larger than 4 MB)")); return 0; }
    if (memchr(t, 0, (size_t)len)) { snprintf(err, cap, "%s", TR("File is binary or UTF-16 encoded; expected plain text")); free(t); return 0; }
    int ok = 1;
    if (z8_has_ext(path, ".fzproj")) ok = z8_project_parse(t, p, err, cap);
    else { memset(p, 0, sizeof *p); p->speed = -1; p->source = z8_normalize_text(t); }
    if (ok && !p->name[0]) base_name(path, p->name, sizeof p->name);
    free(t);
    return ok;
}

int z8_project_save(const char *path, const Z8Project *p) {
    if (z8_has_ext(path, ".fzproj")) {
        char *s = z8_project_serialize(p);
        int ok = z8_write_file(path, s, (int)strlen(s));
        free(s);
        return ok;
    }
    return z8_write_file(path, p->source, (int)strlen(p->source));
}

static void w16(uint8_t *b, int v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static int r16(const uint8_t *b) { return b[0] | b[1] << 8; }

uint8_t *z8_bin_pack(const Z8Program *p, int *len) {
    int n = p->high >= p->low ? p->high - p->low + 1 : 0;
    if (!n) return NULL;
    uint8_t *b = malloc((size_t)n + 14);
    if (!b) return NULL;
    memcpy(b, "Z8BN", 4);
    b[4] = 1; b[5] = 0;
    w16(b + 6, p->low); w16(b + 8, p->entry); w16(b + 10, n);
    w16(b + 12, (int)z8_mem_checksum(p->image + p->low, (size_t)n));
    memcpy(b + 14, p->image + p->low, (size_t)n);
    *len = n + 14;
    return b;
}

Z8Program *z8_bin_unpack(const uint8_t *b, int len, char *err, int cap) {
    Z8Program *p;
    if (len >= 4 && !memcmp(b, "Z8BN", 4)) {
        if (len < 14 || b[4] != 1) { snprintf(err, cap, "%s", TR("Unsupported or truncated .z8bin header")); return NULL; }
        int n = r16(b + 10);
        if (n != len - 14) { snprintf(err, cap, "%s", TR(".z8bin length mismatch")); return NULL; }
        if ((int)z8_mem_checksum(b + 14, (size_t)n) != r16(b + 12)) { snprintf(err, cap, "%s", TR(".z8bin checksum mismatch")); return NULL; }
        p = z8_program_from_binary(b + 14, n, (uint16_t)r16(b + 6), (uint16_t)r16(b + 8));
    } else p = z8_program_from_binary(b, len, Z8_PROGRAM_BASE, Z8_PROGRAM_BASE);
    if (!p) snprintf(err, cap, "%s", TR("Binary is empty or does not fit in memory"));
    return p;
}
