#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "config.h"

#define MAX_PAIRS 128
#define MAX_KEY   64
#define MAX_VAL   2048
#define CFG_PATH_MAX 2048

static wchar_t g_path[CFG_PATH_MAX];
static wchar_t g_keys[MAX_PAIRS][MAX_KEY];
static wchar_t g_vals[MAX_PAIRS][MAX_VAL];
static int g_count;

static void Trim(wchar_t *s)
{
    size_t n = wcslen(s);
    while (n > 0 && (s[n - 1] == L'\r' || s[n - 1] == L'\n' || s[n - 1] == L' ' || s[n - 1] == L'\t'))
        s[--n] = 0;
    size_t i = 0;
    while (s[i] == L' ' || s[i] == L'\t') i++;
    if (i > 0) memmove(s, s + i, (n - i + 1) * sizeof(wchar_t));
}

void CfgInit(const wchar_t *path)
{
    g_count = 0;
    wcsncpy(g_path, path, CFG_PATH_MAX - 1);
    g_path[CFG_PATH_MAX - 1] = 0;

    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;

    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 1024 * 1024) {
        CloseHandle(h);
        return;
    }

    DWORD size = (DWORD)sz.QuadPart, got = 0;
    char *data = (char *)malloc(size + 1);
    if (!data) { CloseHandle(h); return; }
    if (!ReadFile(h, data, size, &got, NULL)) got = 0;
    data[got] = 0;
    CloseHandle(h);

    int wn = MultiByteToWideChar(CP_UTF8, 0, data, (int)got, NULL, 0);
    if (wn <= 0) { free(data); return; }
    wchar_t *w = (wchar_t *)calloc((size_t)wn + 2, sizeof(wchar_t));
    if (!w) { free(data); return; }
    MultiByteToWideChar(CP_UTF8, 0, data, (int)got, w, wn);
    free(data);

    wchar_t *p = w;
    if (*p == 0xFEFF) p++; /* UTF-8 BOM */

    while (*p) {
        wchar_t *line = p;
        while (*p && *p != L'\n') p++;
        if (*p == L'\n') { *p = 0; p++; }
        Trim(line);
        if (!line[0] || line[0] == L';' || line[0] == L'#') continue;
        wchar_t *eq = wcschr(line, L'=');
        if (!eq) continue;
        *eq = 0;
        wchar_t *key = line, *val = eq + 1;
        Trim(key);
        Trim(val);
        if (g_count < MAX_PAIRS) {
            wcsncpy(g_keys[g_count], key, MAX_KEY - 1);
            g_keys[g_count][MAX_KEY - 1] = 0;
            wcsncpy(g_vals[g_count], val, MAX_VAL - 1);
            g_vals[g_count][MAX_VAL - 1] = 0;
            g_count++;
        }
    }
    free(w);
}

const wchar_t *CfgGet(const wchar_t *key, const wchar_t *def)
{
    for (int i = 0; i < g_count; i++)
        if (_wcsicmp(g_keys[i], key) == 0) return g_vals[i];
    return def;
}

void CfgSet(const wchar_t *key, const wchar_t *value)
{
    for (int i = 0; i < g_count; i++) {
        if (_wcsicmp(g_keys[i], key) == 0) {
            wcsncpy(g_vals[i], value, MAX_VAL - 1);
            g_vals[i][MAX_VAL - 1] = 0;
            return;
        }
    }
    if (g_count < MAX_PAIRS) {
        wcsncpy(g_keys[g_count], key, MAX_KEY - 1);
        g_keys[g_count][MAX_KEY - 1] = 0;
        wcsncpy(g_vals[g_count], value, MAX_VAL - 1);
        g_vals[g_count][MAX_VAL - 1] = 0;
        g_count++;
    }
}

static void AppendRaw(char **buf, size_t *len, size_t *cap, const char *s, size_t slen)
{
    if (*len + slen + 1 > *cap) {
        size_t ncap = (*cap) ? (*cap) * 2 : 1024;
        while (ncap < *len + slen + 1) ncap *= 2;
        char *nb = (char *)realloc(*buf, ncap);
        if (!nb) return;
        *buf = nb;
        *cap = ncap;
    }
    memcpy(*buf + *len, s, slen);
    *len += slen;
    (*buf)[*len] = 0;
}

static void AppendUtf8(char **buf, size_t *len, size_t *cap, const wchar_t *ws)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, ws, -1, NULL, 0, NULL, NULL);
    if (n <= 1) return;
    char *tmp = (char *)malloc((size_t)n);
    if (!tmp) return;
    WideCharToMultiByte(CP_UTF8, 0, ws, -1, tmp, n, NULL, NULL);
    AppendRaw(buf, len, cap, tmp, (size_t)(n - 1));
    free(tmp);
}

void CfgSave(void)
{
    static const char header[] = "# Codin - configuracoes (arquivo portatil, fica ao lado do executavel)\r\n";
    if (!g_path[0]) return;
    char *out = NULL;
    size_t len = 0, cap = 0;
    AppendRaw(&out, &len, &cap, header, sizeof(header) - 1);
    for (int i = 0; i < g_count; i++) {
        AppendUtf8(&out, &len, &cap, g_keys[i]);
        AppendRaw(&out, &len, &cap, "=", 1);
        AppendUtf8(&out, &len, &cap, g_vals[i]);
        AppendRaw(&out, &len, &cap, "\r\n", 2);
    }
    if (!out) return;

    HANDLE h = CreateFileW(g_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, out, (DWORD)len, &written, NULL);
        CloseHandle(h);
    }
    free(out);
}
