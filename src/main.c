#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <objbase.h>
#include <richedit.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "resource.h"
#include "config.h"
#include "syntax.h"
#include "tree.h"

#ifndef MSFTEDIT_CLASS
#define MSFTEDIT_CLASS L"RICHEDIT50W"
#endif
#ifndef EM_REDO
#define EM_REDO (WM_USER + 84)
#endif

#define APP_NAME      L"Codin"
#define PATH_BUF      2048
#define MAX_RECENT    10
#define TIMER_HL      1
#define RECENT_INDEX  6   /* position of the "Arquivos recentes" popup in the File menu */
#define SYNTAX_INDEX  9   /* position of the "Sintaxe" popup in the View menu */
#define SPLIT_WIDTH   4

typedef enum { ENC_UTF8 = 0, ENC_UTF8_BOM, ENC_UTF16LE, ENC_UTF16BE } Encoding;
typedef enum { EOL_CRLF = 0, EOL_LF, EOL_CR } EolMode;

/* ------------------------------------------------------------------ */
/* State                                                               */
/* ------------------------------------------------------------------ */
static HINSTANCE g_hInst;
static HWND g_hwnd, g_hGutter, g_hStatus, g_hFindDlg;
static HFONT g_hFontEdit, g_hFontGutter, g_hFontGutterBold;
static LOGFONTW g_lf;
static wchar_t g_fontFace[LF_FACESIZE] = L"Consolas";
static int g_fontPoints = 11;
static int g_tabWidth = 4;
static BOOL g_autoIndent = TRUE;
static BOOL g_showLineNumbers = TRUE;
static BOOL g_showTree = TRUE;
static wchar_t g_treeRootCfg[PATH_BUF];
static int g_treeWidthCfg;
static int g_gutterWidth = 44;
static int g_lineHeight = 18;
static int g_charWidth = 8;
static wchar_t g_lastDir[PATH_BUF];
static wchar_t g_iniPath[PATH_BUF];
static wchar_t g_recent[MAX_RECENT][PATH_BUF];
static int g_recentCount;
static wchar_t g_search[1024], g_replace[1024];
static BOOL g_matchCase, g_wholeWord, g_wrap = TRUE;
static BOOL g_highlighting, g_bulk;
static WNDPROC g_oldEditProc;

/* ------------------------------------------------------------------ */
/* Tabs: each tab owns one RichEdit control and its own file state     */
/* ------------------------------------------------------------------ */
#define MAX_TABS 24
#define TABBAR_CLASS L"CodinTabs"

static int g_dpi = 96;

typedef struct {
    HWND hEdit;
    wchar_t path[PATH_BUF];
    Encoding enc;
    EolMode eol;
    LangId lang;        /* LANG_AUTO or a language chosen by the user */
    int untitledNo;
} Doc;

static Doc g_docs[MAX_TABS];
static int g_tabCount, g_activeTab;
static HWND g_hTabs;
static HFONT g_hFontTabs;
static int g_tabH = 28;
static int g_tabHover = -1;       /* tab under the mouse, -2 = "+" button */
static int g_tabCloseHover = -1;
static BOOL g_tabMouseTracked;

/* The globals below always refer to the active tab, so the rest of the
   editor code keeps working unchanged. */
#define CUR (g_docs[g_activeTab])
#define g_hEdit (CUR.hEdit)
#define g_path (CUR.path)
#define g_enc (CUR.enc)
#define g_eol (CUR.eol)

static void LayoutChildren(void);
static void HighlightNow(void);
static void SetTitle(void);
static void UpdateStatus(void);
static void UpdateMenuChecks(void);
static void SaveConfig(void);
static void ApplyFontTo(HWND h);
static void ApplyTabStopsTo(HWND h);
static void TabsInvalidate(void);
static int AddDocTab(void);
static void ActivateTab(int idx);
static void RemoveTabAt(int idx);
static void CloseTab(int idx);
static void NextTab(int delta);
static void OpenFileTab(const wchar_t *path);
static BOOL ConfirmSave(void);
static BOOL ConfirmAllTabs(void);
static BOOL LoadFile(const wchar_t *inPath);
static BOOL DoSave(void);
static void AddRecent(const wchar_t *path);
static BOOL IsBlankUntitled(const Doc *d);


/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */
static void Fmt(wchar_t *out, size_t outCount, const wchar_t *fmt, ...)
{
    va_list ap;
    if (outCount == 0) return;
    va_start(ap, fmt);
    _vsnwprintf(out, outCount, fmt, ap);
    out[outCount - 1] = 0;
    va_end(ap);
}

static const wchar_t *BaseName(const wchar_t *path)
{
    const wchar_t *p = wcsrchr(path, L'\\');
    const wchar_t *q = wcsrchr(path, L'/');
    const wchar_t *r = (p > q) ? p : q;
    return r ? r + 1 : path;
}

static BOOL MakeFullPath(const wchar_t *in, wchar_t *out)
{
    DWORD n = GetFullPathNameW(in, PATH_BUF, out, NULL);
    if (n == 0 || n >= PATH_BUF) {
        wcsncpy(out, in, PATH_BUF - 1);
        out[PATH_BUF - 1] = 0;
        return FALSE;
    }
    return TRUE;
}

static LangId ActiveLang(void)
{
    if (CUR.lang != LANG_AUTO) return CUR.lang;
    return SyntaxLangForPath(CUR.path);
}

static void DocLabel(const Doc *d, wchar_t *out, size_t outCount)
{
    if (d->path[0]) wcsncpy(out, BaseName(d->path), outCount - 1);
    else if (d->untitledNo > 1) Fmt(out, outCount, L"Sem título %d", d->untitledNo);
    else wcsncpy(out, L"Sem título", outCount - 1);
    out[outCount - 1] = 0;
}

static const wchar_t *EncName(void)
{
    switch (g_enc) {
    case ENC_UTF8:     return L"UTF-8";
    case ENC_UTF8_BOM: return L"UTF-8 com BOM";
    case ENC_UTF16LE:  return L"UTF-16 LE";
    default:           return L"UTF-16 BE";
    }
}

static const wchar_t *EolName(void)
{
    switch (g_eol) {
    case EOL_CRLF: return L"CRLF";
    case EOL_LF:   return L"LF";
    default:       return L"CR";
    }
}

/* ------------------------------------------------------------------ */
/* Title / status bar / layout                                         */
/* ------------------------------------------------------------------ */
static void SetTitle(void)
{
    wchar_t name[PATH_BUF];
    DocLabel(&CUR, name, PATH_BUF);

    BOOL mod = g_hEdit && SendMessageW(g_hEdit, EM_GETMODIFY, 0, 0) != 0;
    wchar_t title[PATH_BUF + 32];
    Fmt(title, PATH_BUF + 32, L"%s%s - %s", mod ? L"*" : L"", name, APP_NAME);
    SetWindowTextW(g_hwnd, title);
}

static void UpdateStatus(void)
{
    wchar_t part0[128], part1[160], part2[64];
    if (!g_hStatus || !g_hEdit) return;

    CHARRANGE cr;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    int line = (int)SendMessageW(g_hEdit, EM_EXLINEFROMCHAR, 0, cr.cpMin);
    LONG lineStart = (LONG)SendMessageW(g_hEdit, EM_LINEINDEX, line, 0);
    int col = (int)(cr.cpMin - lineStart) + 1;
    if (col < 1) col = 1;
    if (cr.cpMax > cr.cpMin)
        Fmt(part0, 128, L"Linha %d, Coluna %d  (%ld selecionados)", line + 1, col, (long)(cr.cpMax - cr.cpMin));
    else
        Fmt(part0, 128, L"Linha %d, Coluna %d", line + 1, col);

    Fmt(part1, 160, L"%s  |  %s  |  %s", EolName(), EncName(), SyntaxLangName(ActiveLang()));
    Fmt(part2, 64, L"%ld caracteres", (long)GetWindowTextLengthW(g_hEdit));

    SendMessageW(g_hStatus, SB_SETTEXTW, 0, (LPARAM)part0);
    SendMessageW(g_hStatus, SB_SETTEXTW, 1, (LPARAM)part1);
    SendMessageW(g_hStatus, SB_SETTEXTW, 2, (LPARAM)part2);
}

static BOOL UpdateGutterWidth(void)
{
    int lines = (int)SendMessageW(g_hEdit, EM_GETLINECOUNT, 0, 0);
    int digits = 1, t = lines;
    while (t >= 10) { digits++; t /= 10; }
    if (digits < 3) digits = 3;
    int w = digits * g_charWidth + 16;
    if (w < 36) w = 36;
    if (w != g_gutterWidth) {
        g_gutterWidth = w;
        return TRUE;
    }
    return FALSE;
}

static void LayoutChildren(void)
{
    if (!g_hwnd) return;
    RECT rc;
    GetClientRect(g_hwnd, &rc);

    int statusH = 0;
    if (g_hStatus) {
        SendMessageW(g_hStatus, WM_SIZE, 0, 0);
        RECT sr;
        GetWindowRect(g_hStatus, &sr);
        statusH = sr.bottom - sr.top;
    }
    int fullH = rc.bottom - statusH;
    if (fullH < 0) fullH = 0;

    int left = 0;
    if (g_showTree) {
        int tw = TreePanelWidth();
        if (tw < 120) tw = 120;
        int maxW = rc.right - 260;
        if (maxW < 120) maxW = 120;
        if (tw > maxW) tw = maxW;
        TreeLayout(0, 0, tw, fullH, SPLIT_WIDTH);
        left = tw + SPLIT_WIDTH;
    } else {
        TreeLayout(0, 0, 0, 0, SPLIT_WIDTH);
    }

    int top = 0;
    if (g_hTabs) {
        int tw = rc.right - left;
        if (tw < 0) tw = 0;
        SetWindowPos(g_hTabs, NULL, left, 0, tw, g_tabH, SWP_NOZORDER | SWP_SHOWWINDOW);
        top = g_tabH;
    }
    int editH = fullH - top;
    if (editH < 0) editH = 0;

    int gx = left + (g_showLineNumbers ? g_gutterWidth : 0);
    if (g_hGutter) {
        if (g_showLineNumbers) {
            SetWindowPos(g_hGutter, NULL, left, top, g_gutterWidth, editH, SWP_NOZORDER | SWP_SHOWWINDOW);
        } else {
            ShowWindow(g_hGutter, SW_HIDE);
        }
    }
    int ew = rc.right - gx;
    if (ew < 0) ew = 0;
    for (int i = 0; i < g_tabCount; i++) {
        HWND he = g_docs[i].hEdit;
        if (!he) continue;
        UINT flags = SWP_NOZORDER | SWP_NOACTIVATE |
                     ((i == g_activeTab) ? SWP_SHOWWINDOW : SWP_HIDEWINDOW);
        SetWindowPos(he, NULL, gx, top, ew, editH, flags);
    }
}

/* ------------------------------------------------------------------ */
/* Highlighting                                                        */
/* ------------------------------------------------------------------ */
static void HighlightNow(void)
{
    if (!g_hEdit) return;
    BOOL mod = SendMessageW(g_hEdit, EM_GETMODIFY, 0, 0) != 0;
    g_highlighting = TRUE;
    SyntaxHighlight(g_hEdit, ActiveLang());
    SendMessageW(g_hEdit, EM_SETMODIFY, (WPARAM)mod, 0);
    g_highlighting = FALSE;

    if (UpdateGutterWidth()) LayoutChildren();
    if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
    UpdateStatus();
}

static void ScheduleHighlight(void)
{
    KillTimer(g_hwnd, TIMER_HL);
    SetTimer(g_hwnd, TIMER_HL, 120, NULL);
}

/* ------------------------------------------------------------------ */
/* Fonts and tab stops                                                 */
/* ------------------------------------------------------------------ */
static void ApplyTabStopsTo(HWND h)
{
    if (!h) return;
    int dpiX = 96;
    HDC dc = GetDC(g_hwnd);
    if (dc) {
        dpiX = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(g_hwnd, dc);
    }
    if (dpiX <= 0) dpiX = 96;

    LONG step = MulDiv((LONG)g_charWidth * g_tabWidth, 1440, dpiX);
    if (step < 20) step = 20;

    PARAFORMAT2 pf;
    memset(&pf, 0, sizeof(pf));
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_TABSTOPS;
    pf.cTabCount = 32;
    for (int i = 0; i < 32; i++) pf.rgxTabs[i] = step * (i + 1);

    BOOL oldHl = g_highlighting;
    BOOL mod = SendMessageW(h, EM_GETMODIFY, 0, 0) != 0;
    CHARRANGE oldSel;
    SendMessageW(h, EM_EXGETSEL, 0, (LPARAM)&oldSel);
    g_highlighting = TRUE;
    SendMessageW(h, EM_HIDESELECTION, TRUE, 0);
    CHARRANGE all = { 0, -1 };
    SendMessageW(h, EM_EXSETSEL, 0, (LPARAM)&all);
    SendMessageW(h, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
    SendMessageW(h, EM_EXSETSEL, 0, (LPARAM)&oldSel);
    SendMessageW(h, EM_HIDESELECTION, FALSE, 0);
    SendMessageW(h, EM_SETMODIFY, (WPARAM)mod, 0);
    g_highlighting = oldHl;
}

static void ApplyTabStops(void)
{
    for (int i = 0; i < g_tabCount; i++)
        if (g_docs[i].hEdit) ApplyTabStopsTo(g_docs[i].hEdit);
}

static void ApplyFontTo(HWND h)
{
    if (!h) return;

    CHARFORMAT2W cf;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_BOLD | CFM_ITALIC;
    cf.yHeight = g_fontPoints * 20;
    cf.bCharSet = DEFAULT_CHARSET;
    cf.bPitchAndFamily = FIXED_PITCH | FF_MODERN;
    wcsncpy(cf.szFaceName, g_fontFace, LF_FACESIZE - 1);

    BOOL oldHl = g_highlighting;
    BOOL mod = SendMessageW(h, EM_GETMODIFY, 0, 0) != 0;
    g_highlighting = TRUE;
    SendMessageW(h, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    SendMessageW(h, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
    g_highlighting = oldHl;

    ApplyTabStopsTo(h);
    SendMessageW(h, EM_SETMODIFY, (WPARAM)mod, 0);
}

static void ApplyEditorFont(void)
{
    int dpiY = 96;
    HDC dc = GetDC(g_hwnd);
    if (dc) {
        dpiY = GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(g_hwnd, dc);
    }
    if (dpiY <= 0) dpiY = 96;

    memset(&g_lf, 0, sizeof(g_lf));
    g_lf.lfHeight = -MulDiv(g_fontPoints, dpiY, 72);
    g_lf.lfWeight = FW_NORMAL;
    g_lf.lfCharSet = DEFAULT_CHARSET;
    g_lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
    wcsncpy(g_lf.lfFaceName, g_fontFace, LF_FACESIZE - 1);

    if (g_hFontEdit) DeleteObject(g_hFontEdit);
    if (g_hFontGutter) DeleteObject(g_hFontGutter);
    if (g_hFontGutterBold) DeleteObject(g_hFontGutterBold);
    g_hFontEdit = CreateFontIndirectW(&g_lf);
    g_hFontGutter = CreateFontIndirectW(&g_lf);
    LOGFONTW bold = g_lf;
    bold.lfWeight = FW_BOLD;
    g_hFontGutterBold = CreateFontIndirectW(&bold);

    /* measure the font */
    HDC mdc = GetDC(g_hwnd);
    if (mdc) {
        HFONT old = (HFONT)SelectObject(mdc, g_hFontEdit);
        TEXTMETRICW tm;
        if (GetTextMetricsW(mdc, &tm)) g_lineHeight = tm.tmHeight;
        SIZE sz;
        if (GetTextExtentPoint32W(mdc, L"0", 1, &sz) && sz.cx > 0) g_charWidth = sz.cx;
        SelectObject(mdc, old);
        ReleaseDC(g_hwnd, mdc);
    }
    if (g_lineHeight < 8) g_lineHeight = 16;
    if (g_charWidth < 4) g_charWidth = 8;

    for (int i = 0; i < g_tabCount; i++)
        if (g_docs[i].hEdit) ApplyFontTo(g_docs[i].hEdit);
    HighlightNow();
}

/* ------------------------------------------------------------------ */
/* File I/O                                                            */
/* ------------------------------------------------------------------ */
static BOOL WriteAll(HANDLE h, const void *data, DWORD len)
{
    const unsigned char *p = (const unsigned char *)data;
    while (len > 0) {
        DWORD chunk = len > 0x100000 ? 0x100000 : len;
        DWORD written = 0;
        if (!WriteFile(h, p, chunk, &written, NULL) || written != chunk) return FALSE;
        p += chunk;
        len -= chunk;
    }
    return TRUE;
}

static wchar_t *GetEditorText(LONG *outLen)
{
    GETTEXTLENGTHEX gtl;
    gtl.flags = GTL_NUMCHARS | GTL_PRECISE;
    gtl.codepage = 1200;
    LONG n = (LONG)SendMessageW(g_hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    if (n < 0) n = 0;

    wchar_t *buf = (wchar_t *)calloc((size_t)n + 4, sizeof(wchar_t));
    if (!buf) { if (outLen) *outLen = 0; return NULL; }

    GETTEXTEX gt;
    memset(&gt, 0, sizeof(gt));
    gt.cb = (DWORD)((size_t)(n + 4) * sizeof(wchar_t));
    gt.flags = GT_DEFAULT;
    gt.codepage = 1200;
    SendMessageW(g_hEdit, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)buf);
    LONG len = (LONG)wcslen(buf);
    if (outLen) *outLen = len;
    return buf;
}

static wchar_t *GetEditorTextCrlf(LONG *outLen)
{
    GETTEXTLENGTHEX gtl;
    gtl.flags = GTL_NUMCHARS | GTL_PRECISE | GTL_USECRLF;
    gtl.codepage = 1200;
    LONG n = (LONG)SendMessageW(g_hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    if (n < 0) n = 0;

    wchar_t *buf = (wchar_t *)calloc((size_t)n + 4, sizeof(wchar_t));
    if (!buf) { if (outLen) *outLen = 0; return NULL; }

    GETTEXTEX gt;
    memset(&gt, 0, sizeof(gt));
    gt.cb = (DWORD)((size_t)(n + 4) * sizeof(wchar_t));
    gt.flags = GT_USECRLF;
    gt.codepage = 1200;
    SendMessageW(g_hEdit, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)buf);
    LONG len = (LONG)wcslen(buf);
    if (outLen) *outLen = len;
    return buf;
}

static EolMode DetectEol(const wchar_t *s, LONG n)
{
    LONG crlf = 0, lf = 0, cr = 0;
    for (LONG i = 0; i < n; i++) {
        if (s[i] == L'\r') {
            if (i + 1 < n && s[i + 1] == L'\n') { crlf++; i++; }
            else cr++;
        } else if (s[i] == L'\n') {
            lf++;
        }
    }
    if (crlf == 0 && lf == 0 && cr == 0) return EOL_CRLF;
    if (crlf >= lf && crlf >= cr) return EOL_CRLF;
    if (lf >= cr) return EOL_LF;
    return EOL_CR;
}

/* Converts a CRLF text buffer to the requested line ending. */
static wchar_t *ConvertEol(const wchar_t *s, EolMode eol, LONG *outLen)
{
    size_t n = wcslen(s);
    wchar_t *o = (wchar_t *)malloc((n * 2 + 2) * sizeof(wchar_t));
    if (!o) return NULL;
    LONG j = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == L'\r' && s[i + 1] == L'\n') {
            if (eol == EOL_CRLF) { o[j++] = L'\r'; o[j++] = L'\n'; }
            else if (eol == EOL_LF) { o[j++] = L'\n'; }
            else { o[j++] = L'\r'; }
            i++;
        } else {
            o[j++] = s[i];
        }
    }
    o[j] = 0;
    *outLen = j;
    return o;
}

static wchar_t *DecodeBytes(const unsigned char *data, DWORD size)
{
    wchar_t *out = NULL;

    if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        g_enc = ENC_UTF8_BOM;
        int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)data + 3, (int)(size - 3), NULL, 0);
        out = (wchar_t *)calloc((size_t)n + 2, sizeof(wchar_t));
        if (out && n > 0) MultiByteToWideChar(CP_UTF8, 0, (const char *)data + 3, (int)(size - 3), out, n);
    } else if (size >= 2 && data[0] == 0xFF && data[1] == 0xFE) {
        g_enc = ENC_UTF16LE;
        size_t n = (size - 2) / 2;
        out = (wchar_t *)calloc(n + 2, sizeof(wchar_t));
        if (out && n > 0) memcpy(out, data + 2, n * sizeof(wchar_t));
    } else if (size >= 2 && data[0] == 0xFE && data[1] == 0xFF) {
        g_enc = ENC_UTF16BE;
        size_t n = (size - 2) / 2;
        out = (wchar_t *)calloc(n + 2, sizeof(wchar_t));
        if (out) {
            for (size_t i = 0; i < n; i++)
                out[i] = (wchar_t)((data[2 + i * 2] << 8) | data[3 + i * 2]);
        }
    } else {
        g_enc = ENC_UTF8;
        int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, (int)size, NULL, 0);
        if (n > 0) {
            out = (wchar_t *)calloc((size_t)n + 2, sizeof(wchar_t));
            if (out) MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)size, out, n);
        } else {
            /* not valid UTF-8: treat as ANSI (saved back as UTF-8) */
            int m = MultiByteToWideChar(CP_ACP, 0, (const char *)data, (int)size, NULL, 0);
            out = (wchar_t *)calloc((size_t)m + 2, sizeof(wchar_t));
            if (out && m > 0) MultiByteToWideChar(CP_ACP, 0, (const char *)data, (int)size, out, m);
        }
    }
    return out;
}

static void UpdateDirFromPath(const wchar_t *path)
{
    const wchar_t *b = BaseName(path);
    if (!b || b == path) return;
    size_t n = (size_t)(b - path);
    if (n >= PATH_BUF) n = PATH_BUF - 1;
    wcsncpy(g_lastDir, path, n);
    g_lastDir[n] = 0;
}

static void DoFindNext(void);
static void ShowFindDialog(BOOL replaceFocus);
static void DoReplaceOne(void);
static void DoReplaceAll(void);
static void ReadFindControls(void);

static BOOL LoadFile(const wchar_t *inPath);
static BOOL DoSave(void);
static void AddRecent(const wchar_t *path);

static BOOL LoadFile(const wchar_t *inPath)
{
    wchar_t full[PATH_BUF];
    MakeFullPath(inPath, full);

    HANDLE h = CreateFileW(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        wchar_t msg[PATH_BUF + 96];
        Fmt(msg, PATH_BUF + 96, L"Não foi possível abrir o arquivo:\n%s", full);
        MessageBoxW(g_hwnd, msg, APP_NAME, MB_OK | MB_ICONERROR);
        return FALSE;
    }

    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart > 64LL * 1024 * 1024) {
        CloseHandle(h);
        MessageBoxW(g_hwnd, L"Arquivo muito grande (limite de 64 MB).", APP_NAME, MB_OK | MB_ICONERROR);
        return FALSE;
    }
    DWORD size = (DWORD)sz.QuadPart;
    unsigned char *data = (unsigned char *)malloc(size ? size : 1);
    if (!data) { CloseHandle(h); return FALSE; }
    DWORD total = 0;
    while (total < size) {
        DWORD got = 0;
        if (!ReadFile(h, data + total, size - total, &got, NULL) || got == 0) break;
        total += got;
    }
    CloseHandle(h);

    g_enc = ENC_UTF8;
    wchar_t *wbuf = DecodeBytes(data, total);
    free(data);
    if (!wbuf) {
        MessageBoxW(g_hwnd, L"Falha ao ler o arquivo.", APP_NAME, MB_OK | MB_ICONERROR);
        return FALSE;
    }
    g_eol = DetectEol(wbuf, (LONG)wcslen(wbuf));

    g_highlighting = TRUE;
    SendMessageW(g_hEdit, WM_SETTEXT, 0, (LPARAM)wbuf);
    free(wbuf);
    g_highlighting = FALSE;

    ApplyTabStops();
    SendMessageW(g_hEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    CHARRANGE sel = { 0, 0 };
    SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
    SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);

    wcsncpy(g_path, full, PATH_BUF - 1);
    g_path[PATH_BUF - 1] = 0;
    CUR.lang = LANG_AUTO;
    UpdateDirFromPath(full);

    HighlightNow();
    SetTitle();
    UpdateStatus();
    TabsInvalidate();
    AddRecent(full);
    TreeRevealPath(full);
    return TRUE;
}

static BOOL SaveFileTo(const wchar_t *inPath)
{
    wchar_t full[PATH_BUF];
    MakeFullPath(inPath, full);

    LONG rawLen = 0;
    wchar_t *raw = GetEditorTextCrlf(&rawLen);
    if (!raw) return FALSE;
    LONG len = 0;
    wchar_t *txt = ConvertEol(raw, g_eol, &len);
    free(raw);
    if (!txt) return FALSE;

    HANDLE h = CreateFileW(full, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        wchar_t msg[PATH_BUF + 96];
        Fmt(msg, PATH_BUF + 96, L"Não foi possível salvar o arquivo:\n%s", full);
        MessageBoxW(g_hwnd, msg, APP_NAME, MB_OK | MB_ICONERROR);
        free(txt);
        return FALSE;
    }

    BOOL ok = TRUE;
    if (g_enc == ENC_UTF16LE) {
        static const unsigned char bom[2] = { 0xFF, 0xFE };
        ok = WriteAll(h, bom, 2);
        if (ok) ok = WriteAll(h, txt, (DWORD)len * 2);
    } else if (g_enc == ENC_UTF16BE) {
        static const unsigned char bom[2] = { 0xFE, 0xFF };
        ok = WriteAll(h, bom, 2);
        if (ok && len > 0) {
            unsigned char *swap = (unsigned char *)malloc((size_t)len * 2);
            if (swap) {
                for (LONG i = 0; i < len; i++) {
                    wchar_t c = txt[i];
                    swap[i * 2] = (unsigned char)(c >> 8);
                    swap[i * 2 + 1] = (unsigned char)(c & 0xFF);
                }
                ok = WriteAll(h, swap, (DWORD)len * 2);
                free(swap);
            } else {
                ok = FALSE;
            }
        }
    } else {
        int n = WideCharToMultiByte(CP_UTF8, 0, txt, (int)len, NULL, 0, NULL, NULL);
        char *utf8 = (n > 0) ? (char *)malloc((size_t)n) : NULL;
        if (utf8) {
            WideCharToMultiByte(CP_UTF8, 0, txt, (int)len, utf8, n, NULL, NULL);
            if (g_enc == ENC_UTF8_BOM) {
                static const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
                ok = WriteAll(h, bom, 3);
            }
            if (ok) ok = WriteAll(h, utf8, (DWORD)n);
            free(utf8);
        } else {
            ok = (len == 0);
        }
    }
    CloseHandle(h);
    free(txt);

    if (!ok) {
        MessageBoxW(g_hwnd, L"Falha ao gravar o arquivo.", APP_NAME, MB_OK | MB_ICONERROR);
        return FALSE;
    }

    wcsncpy(g_path, full, PATH_BUF - 1);
    g_path[PATH_BUF - 1] = 0;
    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    if (CUR.lang == LANG_AUTO) HighlightNow();
    SetTitle();
    UpdateStatus();
    TabsInvalidate();
    UpdateDirFromPath(full);
    AddRecent(full);
    return TRUE;
}

static BOOL PickOpenPath(wchar_t *out)
{
    out[0] = 0;
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter =
        L"Todos os arquivos (*.*)\0*.*\0"
        L"Arquivos de código\0*.c;*.h;*.cpp;*.hpp;*.cs;*.java;*.d;*.js;*.ts;*.py;*.go;*.rs;*.json;*.xml;*.html;*.css;*.lua;*.sh;*.ini\0"
        L"Arquivos de texto (*.txt)\0*.txt\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = out;
    ofn.nMaxFile = PATH_BUF;
    ofn.lpstrInitialDir = g_lastDir[0] ? g_lastDir : NULL;
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;
    return GetOpenFileNameW(&ofn);
}

static BOOL PickSavePath(wchar_t *out)
{
    out[0] = 0;
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter =
        L"Todos os arquivos (*.*)\0*.*\0"
        L"Arquivos de texto (*.txt)\0*.txt\0";
    ofn.nFilterIndex = 1;
    if (g_path[0]) {
        wcsncpy(out, g_path, PATH_BUF - 1);
        out[PATH_BUF - 1] = 0;
    }
    ofn.lpstrFile = out;
    ofn.nMaxFile = PATH_BUF;
    ofn.lpstrInitialDir = g_lastDir[0] ? g_lastDir : NULL;
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;
    return GetSaveFileNameW(&ofn);
}

static BOOL PickFolderFallback(wchar_t *out)
{
    BROWSEINFOW bi;
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = L"Escolha a pasta para a árvore de arquivos";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return FALSE;
    BOOL ok = SHGetPathFromIDListW(pidl, out);
    CoTaskMemFree(pidl);
    return ok;
}

static BOOL PickFolderPath(wchar_t *out)
{
    out[0] = 0;
    IFileOpenDialog *dlg = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                  &IID_IFileOpenDialog, (void **)&dlg);
    if (FAILED(hr) || !dlg) return PickFolderFallback(out);

    DWORD opts = 0;
    if (SUCCEEDED(dlg->lpVtbl->GetOptions(dlg, &opts)))
        dlg->lpVtbl->SetOptions(dlg, opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);

    const wchar_t *root = TreeGetRoot();
    if (root && root[0]) {
        IShellItem *start = NULL;
        if (SUCCEEDED(SHCreateItemFromParsingName(root, NULL, &IID_IShellItem, (void **)&start)) && start) {
            dlg->lpVtbl->SetFolder(dlg, start);
            start->lpVtbl->Release(start);
        }
    }

    BOOL ok = FALSE;
    if (SUCCEEDED(dlg->lpVtbl->Show(dlg, g_hwnd))) {
        IShellItem *res = NULL;
        if (SUCCEEDED(dlg->lpVtbl->GetResult(dlg, &res)) && res) {
            PWSTR p = NULL;
            if (SUCCEEDED(res->lpVtbl->GetDisplayName(res, SIGDN_FILESYSPATH, &p)) && p) {
                wcsncpy(out, p, PATH_BUF - 1);
                out[PATH_BUF - 1] = 0;
                CoTaskMemFree(p);
                ok = TRUE;
            }
            res->lpVtbl->Release(res);
        }
    }
    dlg->lpVtbl->Release(dlg);
    return ok;
}

static BOOL DoSaveAs(void)
{
    wchar_t path[PATH_BUF];
    if (!PickSavePath(path)) return FALSE;
    return SaveFileTo(path);
}

static BOOL DoSave(void)
{
    if (g_path[0]) return SaveFileTo(g_path);
    return DoSaveAs();
}

static BOOL ConfirmSave(void)
{
    if (!g_hEdit || !SendMessageW(g_hEdit, EM_GETMODIFY, 0, 0)) return TRUE;
    wchar_t name[PATH_BUF];
    if (g_path[0]) wcsncpy(name, BaseName(g_path), PATH_BUF - 1);
    else wcsncpy(name, L"Sem título", PATH_BUF - 1);
    name[PATH_BUF - 1] = 0;
    wchar_t msg[PATH_BUF + 128];
    Fmt(msg, PATH_BUF + 128, L"Deseja salvar as alterações em \"%s\"?", name);
    int r = MessageBoxW(g_hwnd, msg, APP_NAME, MB_YESNOCANCEL | MB_ICONWARNING);
    if (r == IDYES) return DoSave();
    return r == IDNO;
}

static BOOL ConfirmAllTabs(void)
{
    for (int i = 0; i < g_tabCount; i++) {
        if (!g_docs[i].hEdit) continue;
        if (!SendMessageW(g_docs[i].hEdit, EM_GETMODIFY, 0, 0)) continue;
        if (i != g_activeTab) ActivateTab(i);
        if (!ConfirmSave()) return FALSE;
    }
    return TRUE;
}

static void NewFile(void)
{
    if (!IsBlankUntitled(&CUR)) {
        int idx = AddDocTab();
        if (idx < 0) return;
        ActivateTab(idx);
    }

    g_highlighting = TRUE;
    SendMessageW(g_hEdit, WM_SETTEXT, 0, (LPARAM)L"");
    g_highlighting = FALSE;
    ApplyTabStopsTo(g_hEdit);
    SendMessageW(g_hEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    g_path[0] = 0;
    g_enc = ENC_UTF8;
    g_eol = EOL_CRLF;
    CUR.lang = LANG_AUTO;
    HighlightNow();
    SetTitle();
    UpdateStatus();
    UpdateMenuChecks();
    TabsInvalidate();
    SetFocus(g_hEdit);
}

/* Called by the file tree when a file item is selected or activated. */
BOOL TreeOpenFile(const wchar_t *path)
{
    if (!path || !path[0]) return FALSE;
    OpenFileTab(path);
    return TRUE;
}

void AppFocusEditor(void)
{
    if (g_hEdit) SetFocus(g_hEdit);
}

/* ------------------------------------------------------------------ */
/* Configuration and recent files                                      */
/* ------------------------------------------------------------------ */
static void RefreshRecentMenu(void)
{
    HMENU bar = GetMenu(g_hwnd);
    if (!bar) return;
    HMENU file = GetSubMenu(bar, 0);
    if (!file) return;
    HMENU rec = GetSubMenu(file, RECENT_INDEX);
    if (!rec) return;

    while (GetMenuItemCount(rec) > 0) DeleteMenu(rec, 0, MF_BYPOSITION);
    if (g_recentCount == 0) {
        AppendMenuW(rec, MF_STRING | MF_GRAYED, ID_RECENT_EMPTY, L"(nenhum)");
    } else {
        for (int i = 0; i < g_recentCount; i++) {
            wchar_t label[PATH_BUF + 16];
            Fmt(label, PATH_BUF + 16, L"%d  %s", i + 1, g_recent[i]);
            AppendMenuW(rec, MF_STRING, ID_RECENT_FIRST + i, label);
        }
        AppendMenuW(rec, MF_SEPARATOR, 0, NULL);
        AppendMenuW(rec, MF_STRING, ID_RECENT_CLEAR, L"&Limpar lista");
    }
    DrawMenuBar(g_hwnd);
}

static void UpdateMenuChecks(void)
{
    HMENU bar = GetMenu(g_hwnd);
    if (!bar) return;
    CheckMenuItem(bar, ID_VIEW_LINENUM, MF_BYCOMMAND | (g_showLineNumbers ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(bar, ID_VIEW_AUTOINDENT, MF_BYCOMMAND | (g_autoIndent ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(bar, ID_VIEW_TREE, MF_BYCOMMAND | (g_showTree ? MF_CHECKED : MF_UNCHECKED));

    HMENU view = GetSubMenu(bar, 3);
    HMENU syn = view ? GetSubMenu(view, SYNTAX_INDEX) : NULL;
    if (syn) {
        UINT checkId = (CUR.lang == LANG_AUTO) ? ID_LANG_AUTO
                                               : (UINT)(ID_LANG_PLAIN + (int)CUR.lang);
        CheckMenuRadioItem(syn, ID_LANG_AUTO, ID_LANG_MAKEFILE, checkId, MF_BYCOMMAND);
    }
}

static void SaveConfig(void)
{
    wchar_t num[32];
    if (!g_iniPath[0]) return;
    CfgSet(L"FontFace", g_fontFace);
    Fmt(num, 32, L"%d", g_fontPoints);
    CfgSet(L"FontPoints", num);
    Fmt(num, 32, L"%d", g_tabWidth);
    CfgSet(L"TabWidth", num);
    CfgSet(L"AutoIndent", g_autoIndent ? L"1" : L"0");
    CfgSet(L"LineNumbers", g_showLineNumbers ? L"1" : L"0");
    CfgSet(L"TreeShow", g_showTree ? L"1" : L"0");
    CfgSet(L"TreeRoot", TreeGetRoot());
    Fmt(num, 32, L"%d", TreePanelWidth());
    CfgSet(L"TreeWidth", num);
    CfgSet(L"LastDir", g_lastDir);
    Fmt(num, 32, L"%d", g_recentCount);
    CfgSet(L"RecentCount", num);
    for (int i = 0; i < MAX_RECENT; i++) {
        wchar_t key[32];
        Fmt(key, 32, L"Recent%d", i + 1);
        CfgSet(key, i < g_recentCount ? g_recent[i] : L"");
    }
    CfgSave();
}

static void LoadConfig(void)
{
    wchar_t full[PATH_BUF];
    CfgInit(g_iniPath);

    const wchar_t *v = CfgGet(L"FontFace", L"Consolas");
    wcsncpy(g_fontFace, (v && v[0]) ? v : L"Consolas", LF_FACESIZE - 1);
    g_fontFace[LF_FACESIZE - 1] = 0;

    g_fontPoints = _wtoi(CfgGet(L"FontPoints", L"11"));
    if (g_fontPoints < 6) g_fontPoints = 6;
    if (g_fontPoints > 48) g_fontPoints = 48;

    g_tabWidth = _wtoi(CfgGet(L"TabWidth", L"4"));
    if (g_tabWidth < 1) g_tabWidth = 1;
    if (g_tabWidth > 16) g_tabWidth = 16;

    g_autoIndent = _wtoi(CfgGet(L"AutoIndent", L"1")) != 0;
    g_showLineNumbers = _wtoi(CfgGet(L"LineNumbers", L"1")) != 0;
    g_showTree = _wtoi(CfgGet(L"TreeShow", L"1")) != 0;

    v = CfgGet(L"TreeRoot", L"");
    if (v && v[0]) {
        wcsncpy(g_treeRootCfg, v, PATH_BUF - 1);
        g_treeRootCfg[PATH_BUF - 1] = 0;
    }
    int tw = _wtoi(CfgGet(L"TreeWidth", L"0"));
    if (tw >= 120 && tw <= 640) g_treeWidthCfg = tw;

    v = CfgGet(L"LastDir", L"");
    if (v && v[0]) {
        wcsncpy(g_lastDir, v, PATH_BUF - 1);
        g_lastDir[PATH_BUF - 1] = 0;
        if (GetFileAttributesW(g_lastDir) == INVALID_FILE_ATTRIBUTES) g_lastDir[0] = 0;
    }
    if (!g_lastDir[0]) {
        /* default to the folder of the executable: keeps things portable */
        MakeFullPath(g_iniPath, full);
        UpdateDirFromPath(full);
        wcsncpy(g_lastDir, full, PATH_BUF - 1);
        g_lastDir[PATH_BUF - 1] = 0;
    }

    g_recentCount = _wtoi(CfgGet(L"RecentCount", L"0"));
    if (g_recentCount < 0) g_recentCount = 0;
    if (g_recentCount > MAX_RECENT) g_recentCount = MAX_RECENT;
    for (int i = 0; i < g_recentCount; i++) {
        wchar_t key[32];
        Fmt(key, 32, L"Recent%d", i + 1);
        v = CfgGet(key, L"");
        wcsncpy(g_recent[i], v ? v : L"", PATH_BUF - 1);
        g_recent[i][PATH_BUF - 1] = 0;
    }
}

static void AddRecent(const wchar_t *path)
{
    if (!path || !path[0]) return;
    int k = 0;
    for (int i = 0; i < g_recentCount; i++) {
        if (_wcsicmp(g_recent[i], path) != 0) {
            if (k != i) wcscpy(g_recent[k], g_recent[i]);
            k++;
        }
    }
    g_recentCount = k;
    if (g_recentCount >= MAX_RECENT) g_recentCount = MAX_RECENT - 1;
    for (int i = g_recentCount; i > 0; i--) wcscpy(g_recent[i], g_recent[i - 1]);
    wcsncpy(g_recent[0], path, PATH_BUF - 1);
    g_recent[0][PATH_BUF - 1] = 0;
    g_recentCount++;
    RefreshRecentMenu();
    SaveConfig();
}

/* ------------------------------------------------------------------ */
/* Search helpers                                                      */
/* ------------------------------------------------------------------ */
static wchar_t *DupUpper(const wchar_t *s, LONG len)
{
    wchar_t *u = (wchar_t *)malloc(((size_t)len + 1) * sizeof(wchar_t));
    if (!u) return NULL;
    memcpy(u, s, (size_t)len * sizeof(wchar_t));
    u[len] = 0;
    CharUpperBuffW(u, (DWORD)len);
    return u;
}

static BOOL IsWordChar(wchar_t c)
{
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
           c == L'_' || c >= 0x80;
}

/* hayC and needleC are already cased for the comparison. Returns -1 if not found. */
static LONG FindInBuffer(const wchar_t *hay, const wchar_t *hayC, LONG n,
                         const wchar_t *needleC, LONG needleLen,
                         LONG from, LONG limit, BOOL wholeWord)
{
    if (needleLen <= 0) return -1;
    if (from < 0) from = 0;
    if (limit > n) limit = n;
    for (LONG p = from; p + needleLen <= limit; p++) {
        if (wcsncmp(hayC + p, needleC, (size_t)needleLen) != 0) continue;
        if (wholeWord) {
            if (p > 0 && IsWordChar(hay[p - 1])) continue;
            if (p + needleLen < n && IsWordChar(hay[p + needleLen])) continue;
        }
        return p;
    }
    return -1;
}

static BOOL SearchForward(const wchar_t *hay, const wchar_t *hayC, LONG n,
                          const wchar_t *needleC, LONG needleLen,
                          LONG start, BOOL wrap, BOOL wholeWord, LONG *found)
{
    if (start < 0) start = 0;
    if (start > n) start = n;
    LONG p = FindInBuffer(hay, hayC, n, needleC, needleLen, start, n, wholeWord);
    if (p >= 0) { *found = p; return TRUE; }
    if (wrap && start > 0) {
        p = FindInBuffer(hay, hayC, n, needleC, needleLen, 0, start, wholeWord);
        if (p >= 0) { *found = p; return TRUE; }
    }
    return FALSE;
}

static void HideFindDialog(void)
{
    if (g_hFindDlg) ShowWindow(g_hFindDlg, SW_HIDE);
    SetFocus(g_hEdit);
}

/* Refresh caret info after a programmatic selection change. */
static void AfterSelectionChange(void)
{
    UpdateStatus();
    if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
}

static void ReadFindControls(void)
{
    if (!g_hFindDlg) return;
    GetDlgItemTextW(g_hFindDlg, IDC_FIND_TEXT, g_search, 1024);
    GetDlgItemTextW(g_hFindDlg, IDC_FIND_REPLACE, g_replace, 1024);
    g_matchCase = IsDlgButtonChecked(g_hFindDlg, IDC_FIND_CASE) == BST_CHECKED;
    g_wholeWord = IsDlgButtonChecked(g_hFindDlg, IDC_FIND_WORD) == BST_CHECKED;
    g_wrap = IsDlgButtonChecked(g_hFindDlg, IDC_FIND_WRAP) == BST_CHECKED;
}

static void DoFindNext(void)
{
    if (g_search[0] == 0) {
        ShowFindDialog(FALSE);
        return;
    }

    LONG n = 0;
    wchar_t *text = GetEditorText(&n);
    if (!text) return;

    LONG nl = (LONG)wcslen(g_search);
    wchar_t *hayC = g_matchCase ? NULL : DupUpper(text, n);
    wchar_t *needleC = g_matchCase ? NULL : DupUpper(g_search, nl);
    const wchar_t *hc = hayC ? hayC : text;
    const wchar_t *nc = needleC ? needleC : g_search;

    CHARRANGE cr;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    LONG start = cr.cpMax;
    LONG found = -1;
    BOOL ok = SearchForward(text, hc, n, nc, nl, start, g_wrap, g_wholeWord, &found);

    free(hayC);
    if (needleC) free(needleC);
    free(text);

    if (!ok) {
        HWND owner = (g_hFindDlg && IsWindowVisible(g_hFindDlg)) ? g_hFindDlg : g_hwnd;
        MessageBoxW(owner, L"Não foi possível encontrar o texto.", APP_NAME, MB_OK | MB_ICONINFORMATION);
        return;
    }

    CHARRANGE sel = { found, found + nl };
    SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
    SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);
    AfterSelectionChange();
}

static void DoReplaceOne(void)
{
    if (g_search[0] == 0) {
        ShowFindDialog(FALSE);
        return;
    }

    CHARRANGE cr;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    LONG nl = (LONG)wcslen(g_search);

    if (cr.cpMax > cr.cpMin && cr.cpMax - cr.cpMin == nl) {
        LONG n = 0;
        wchar_t *text = GetEditorText(&n);
        if (text && cr.cpMin >= 0 && cr.cpMax <= n) {
            const wchar_t *t = text + cr.cpMin;
            BOOL same;
            if (g_matchCase) {
                same = wcsncmp(t, g_search, (size_t)nl) == 0;
            } else {
                wchar_t *a = DupUpper(t, nl);
                wchar_t *b = DupUpper(g_search, nl);
                same = a && b && wcsncmp(a, b, (size_t)nl) == 0;
                free(a);
                free(b);
            }
            if (same && g_wholeWord) {
                if (cr.cpMin > 0 && IsWordChar(text[cr.cpMin - 1])) same = FALSE;
                if (cr.cpMax < n && IsWordChar(text[cr.cpMax])) same = FALSE;
            }
            if (same) SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)g_replace);
        }
        free(text);
    }
    DoFindNext();
}

static void DoReplaceAll(void)
{
    if (g_search[0] == 0) return;

    LONG n = 0;
    wchar_t *text = GetEditorText(&n);
    if (!text) return;

    LONG nl = (LONG)wcslen(g_search);
    LONG rl = (LONG)wcslen(g_replace);
    wchar_t *hayC = g_matchCase ? NULL : DupUpper(text, n);
    wchar_t *needleC = g_matchCase ? NULL : DupUpper(g_search, nl);
    const wchar_t *hc = hayC ? hayC : text;
    const wchar_t *nc = needleC ? needleC : g_search;

    LONG shift = 0, pos = 0;
    int count = 0;
    BOOL wasBulk = g_bulk;
    g_bulk = TRUE;
    SendMessageW(g_hEdit, WM_SETREDRAW, FALSE, 0);

    for (;;) {
        LONG found = FindInBuffer(text, hc, n, nc, nl, pos, n, g_wholeWord);
        if (found < 0) break;
        LONG ep = found + shift;
        CHARRANGE sel = { ep, ep + nl };
        SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
        SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)g_replace);
        count++;
        shift += rl - nl;
        pos = found + nl;
    }

    SendMessageW(g_hEdit, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hEdit, NULL, FALSE);
    g_bulk = wasBulk;

    free(hayC);
    if (needleC) free(needleC);
    free(text);

    if (count > 0) {
        HighlightNow();
        SetTitle();
        UpdateStatus();
    }

    wchar_t msg[128];
    Fmt(msg, 128, L"Substituições feitas: %d.", count);
    HWND owner = (g_hFindDlg && IsWindowVisible(g_hFindDlg)) ? g_hFindDlg : g_hwnd;
    MessageBoxW(owner, msg, L"Substituir tudo", MB_OK | MB_ICONINFORMATION);
}

/* ------------------------------------------------------------------ */
/* Dialogs                                                             */
/* ------------------------------------------------------------------ */
static INT_PTR CALLBACK FindDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        SetDlgItemTextW(dlg, IDC_FIND_TEXT, g_search);
        SetDlgItemTextW(dlg, IDC_FIND_REPLACE, g_replace);
        CheckDlgButton(dlg, IDC_FIND_CASE, g_matchCase ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dlg, IDC_FIND_WORD, g_wholeWord ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dlg, IDC_FIND_WRAP, g_wrap ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDOK:
            ReadFindControls();
            DoFindNext();
            return TRUE;
        case IDC_FIND_REPL:
            ReadFindControls();
            DoReplaceOne();
            return TRUE;
        case IDC_FIND_ALL:
            ReadFindControls();
            DoReplaceAll();
            return TRUE;
        case IDCANCEL:
            HideFindDialog();
            return TRUE;
        }
        break;

    case WM_CLOSE:
        HideFindDialog();
        return TRUE;
    }
    return FALSE;
}

static void ShowFindDialog(BOOL replaceFocus)
{
    BOOL visibleBefore = g_hFindDlg && IsWindowVisible(g_hFindDlg);

    if (!g_hFindDlg) {
        g_hFindDlg = CreateDialogParamW(g_hInst, MAKEINTRESOURCEW(IDD_FIND), g_hwnd, FindDlgProc, 0);
        if (!g_hFindDlg) return;
    }

    /* prefill with a single-line selection, like most editors do */
    if (!visibleBefore) {
        CHARRANGE cr;
        SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        LONG len = cr.cpMax - cr.cpMin;
        if (len > 0 && len < 500) {
            wchar_t buf[512];
            buf[0] = 0;
            TEXTRANGE tr;
            tr.chrg.cpMin = cr.cpMin;
            tr.chrg.cpMax = cr.cpMax;
            tr.lpstrText = buf;
            SendMessageW(g_hEdit, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
            if (buf[0] && !wcschr(buf, L'\r') && !wcschr(buf, L'\n')) {
                wcsncpy(g_search, buf, 1023);
                g_search[1023] = 0;
                SetDlgItemTextW(g_hFindDlg, IDC_FIND_TEXT, g_search);
            }
        }
    }

    ShowWindow(g_hFindDlg, SW_SHOW);
    SetForegroundWindow(g_hFindDlg);
    HWND target = GetDlgItem(g_hFindDlg, replaceFocus ? IDC_FIND_REPLACE : IDC_FIND_TEXT);
    SetFocus(target);
    SendMessageW(target, EM_SETSEL, 0, -1);
}

static INT_PTR CALLBACK GoToDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        int total = (int)SendMessageW(g_hEdit, EM_GETLINECOUNT, 0, 0);
        int line = (int)SendMessageW(g_hEdit, EM_LINEFROMCHAR, (WPARAM)-1, 0) + 1;
        wchar_t hint[64];
        Fmt(hint, 64, L"(1 - %d)", total);
        SetDlgItemTextW(dlg, IDC_GOTO_HINT, hint);
        SetDlgItemInt(dlg, IDC_GOTO_LINE, (UINT)line, FALSE);
        SendDlgItemMessageW(dlg, IDC_GOTO_LINE, EM_SETSEL, 0, -1);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            BOOL ok = FALSE;
            UINT line = GetDlgItemInt(dlg, IDC_GOTO_LINE, &ok, FALSE);
            int total = (int)SendMessageW(g_hEdit, EM_GETLINECOUNT, 0, 0);
            if (!ok || line < 1 || (int)line > total) {
                MessageBoxW(dlg, L"Número de linha inválido.", L"Ir para a linha", MB_OK | MB_ICONWARNING);
                SendDlgItemMessageW(dlg, IDC_GOTO_LINE, EM_SETSEL, 0, -1);
                SetFocus(GetDlgItem(dlg, IDC_GOTO_LINE));
                return TRUE;
            }
            LONG idx = (LONG)SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)(line - 1), 0);
            CHARRANGE sel = { idx, idx };
            SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
            SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);
            AfterSelectionChange();
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void DoGoToDialog(void)
{
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_GOTO), g_hwnd, GoToDlgProc, 0);
    SetFocus(g_hEdit);
}

static INT_PTR CALLBACK TabDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        HWND spin = GetDlgItem(dlg, IDC_TAB_SPIN);
        SendMessageW(spin, UDM_SETRANGE32, 1, 16);
        SendMessageW(spin, UDM_SETPOS32, 0, g_tabWidth);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            BOOL ok = FALSE;
            UINT v = GetDlgItemInt(dlg, IDC_TAB_EDIT, &ok, FALSE);
            if (!ok || v < 1 || v > 16) {
                MessageBoxW(dlg, L"Use um valor de 1 a 16.", L"Tamanho da tabulação", MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            g_tabWidth = (int)v;
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void DoTabDialog(void)
{
    if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_TAB), g_hwnd, TabDlgProc, 0) == IDOK) {
        ApplyTabStops();
        SaveConfig();
        SetFocus(g_hEdit);
    }
}

static void DoFontDialog(void)
{
    LOGFONTW lf = g_lf;
    CHOOSEFONTW cf;
    memset(&cf, 0, sizeof(cf));
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner = g_hwnd;
    cf.lpLogFont = &lf;
    cf.nFontType = SCREEN_FONTTYPE;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_FIXEDPITCHONLY | CF_NOVERTFONTS | CF_NOSCRIPTSEL;
    if (ChooseFontW(&cf)) {
        wcsncpy(g_fontFace, lf.lfFaceName, LF_FACESIZE - 1);
        g_fontFace[LF_FACESIZE - 1] = 0;
        if (cf.iPointSize > 0) g_fontPoints = cf.iPointSize / 10;
        if (g_fontPoints < 6) g_fontPoints = 6;
        if (g_fontPoints > 48) g_fontPoints = 48;
        ApplyEditorFont();
        SaveConfig();
    }
    SetFocus(g_hEdit);
}

static void DoAbout(void)
{
    wchar_t msg[1024];
    Fmt(msg, 1024,
        L"Codin 1.0\n"
        L"Editor de código portátil para Windows\n\n"
        L"• Um único executável, sem instalação\n"
        L"• Configuração em codin.ini, ao lado do executável\n"
        L"• Abas para vários arquivos, árvore de arquivos e realce de sintaxe\n"
        L"• Escolha de sintaxe antes de salvar, localizar/substituir, ir para linha\n"
        L"• Arquivos recentes e arrastar e soltar\n\n"
        L"Atalhos: Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+F, Ctrl+H, Ctrl+G, F3, Ctrl+W, Ctrl+Tab");
    MessageBoxW(g_hwnd, msg, L"Sobre o Codin", MB_OK | MB_ICONINFORMATION);
}

/* ------------------------------------------------------------------ */
/* Editor subclass: Tab inserts spaces, Enter keeps indentation        */
/* ------------------------------------------------------------------ */
static void DoTabKey(HWND hwnd)
{
    CHARRANGE cr;
    SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&cr);
    int line = (int)SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, cr.cpMin);
    LONG ls = (LONG)SendMessageW(hwnd, EM_LINEINDEX, (WPARAM)line, 0);
    int col = (int)(cr.cpMin - ls);
    if (col < 0) col = 0;

    int spaces = g_tabWidth - (col % g_tabWidth);
    if (spaces < 1) spaces = 1;
    if (spaces > 31) spaces = 31;

    wchar_t buf[32];
    for (int i = 0; i < spaces; i++) buf[i] = L' ';
    buf[spaces] = 0;
    SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)buf);
}

static void DoAutoIndent(HWND hwnd)
{
    CHARRANGE cr;
    SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&cr);
    int line = (int)SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, cr.cpMin);
    LONG ls = (LONG)SendMessageW(hwnd, EM_LINEINDEX, (WPARAM)line, 0);
    LONG prefixLen = cr.cpMin - ls;
    if (prefixLen < 0) prefixLen = 0;
    if (prefixLen > 512) prefixLen = 512;

    wchar_t prefix[520];
    memset(prefix, 0, sizeof(prefix));
    if (prefixLen > 0) {
        TEXTRANGE tr;
        tr.chrg.cpMin = ls;
        tr.chrg.cpMax = ls + prefixLen;
        tr.lpstrText = prefix;
        SendMessageW(hwnd, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
    }

    int indent = 0;
    while (indent < prefixLen && (prefix[indent] == L' ' || prefix[indent] == L'\t')) indent++;

    int last = (int)prefixLen - 1;
    while (last >= indent && (prefix[last] == L' ' || prefix[last] == L'\t')) last--;
    BOOL extra = (last >= indent) && (prefix[last] == L'{' || prefix[last] == L':');

    wchar_t ins[1100];
    int k = 0;
    ins[k++] = L'\r';
    ins[k++] = L'\n';
    for (int i = 0; i < indent && k < 1000; i++) ins[k++] = prefix[i];
    if (extra) {
        for (int i = 0; i < g_tabWidth && k < 1040; i++) ins[k++] = L' ';
    }
    ins[k] = 0;
    SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)ins);
}

static LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && !g_highlighting && !g_bulk) {
        BOOL ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        BOOL shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        BOOL alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        if (wp == VK_RETURN && !ctrl && !alt && g_autoIndent) {
            DoAutoIndent(hwnd);
            return 0;
        }
        if (wp == VK_TAB && !ctrl && !shift && !alt) {
            DoTabKey(hwnd);
            return 0;
        }
        if (ctrl && !alt && !shift && wp == 'Z') {
            SendMessageW(hwnd, WM_UNDO, 0, 0);
            return 0;
        }
        if (ctrl && !alt && !shift && wp == 'Y') {
            SendMessageW(hwnd, EM_REDO, 0, 0);
            return 0;
        }
        if (ctrl && !alt && !shift && wp == 'A') {
            SendMessageW(hwnd, EM_SETSEL, 0, -1);
            return 0;
        }
    }
    return CallWindowProcW(g_oldEditProc, hwnd, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* Tabs: document management                                           */
/* ------------------------------------------------------------------ */
#define TAB_MIN_W 96
#define TAB_MAX_W 240

typedef struct { RECT rc; RECT close; } TabGeom;

static BOOL IsBlankUntitled(const Doc *d)
{
    if (d->path[0] || d->untitledNo < 1 || !d->hEdit) return FALSE;
    return SendMessageW(d->hEdit, EM_GETMODIFY, 0, 0) == 0;
}

static void TabsInvalidate(void)
{
    if (g_hTabs) InvalidateRect(g_hTabs, NULL, FALSE);
}

static HWND CreateEditorControl(HWND parent, int id)
{
    HWND h = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                             WS_CHILD | WS_VSCROLL | WS_HSCROLL |
                             ES_MULTILINE | ES_NOHIDESEL | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                             ES_WANTRETURN,
                             0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    if (!h) return NULL;

    SendMessageW(h, EM_EXLIMITTEXT, 0, 0x7FFFFFF0);
    SendMessageW(h, EM_SETEVENTMASK, 0,
                 ENM_CHANGE | ENM_SELCHANGE | ENM_SCROLL | ENM_SCROLLEVENTS);
    SendMessageW(h, EM_SETBKGNDCOLOR, 0, (LPARAM)RGB(255, 255, 255));
    SendMessageW(h, EM_AUTOURLDETECT, FALSE, 0);

    if (!g_oldEditProc)
        g_oldEditProc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc);
    else
        SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc);

    ApplyFontTo(h);
    return h;
}

static int AddDocTab(void)
{
    if (g_tabCount >= MAX_TABS) {
        wchar_t msg[96];
        Fmt(msg, 96, L"Limite de %d abas atingido.", MAX_TABS);
        MessageBoxW(g_hwnd, msg, APP_NAME, MB_OK | MB_ICONINFORMATION);
        return -1;
    }

    int idx = g_tabCount;
    Doc *d = &g_docs[idx];
    memset(d, 0, sizeof(*d));
    d->lang = LANG_AUTO;
    d->enc = ENC_UTF8;
    d->eol = EOL_CRLF;

    /* lowest unused number for "Sem título N" */
    int no = 1;
    for (;;) {
        BOOL used = FALSE;
        for (int i = 0; i < idx; i++) {
            if (g_docs[i].path[0] == 0 && g_docs[i].untitledNo == no) { used = TRUE; break; }
        }
        if (!used) break;
        no++;
    }
    d->untitledNo = no;

    d->hEdit = CreateEditorControl(g_hwnd, 100 + idx);
    if (!d->hEdit) return -1;
    g_tabCount++;
    TabsInvalidate();
    return idx;
}

static void ActivateTab(int idx)
{
    if (idx < 0 || idx >= g_tabCount) return;
    if (!g_docs[idx].hEdit) return;

    int old = g_activeTab;
    if (idx != old) {
        KillTimer(g_hwnd, TIMER_HL);
        if (old >= 0 && old < g_tabCount && g_docs[old].hEdit) {
            g_activeTab = old;
            HighlightNow(); /* finish a pending highlight in the old tab */
        }
        g_activeTab = idx;
    }

    LayoutChildren();
    UpdateMenuChecks();
    SetTitle();
    UpdateStatus();
    if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
    TabsInvalidate();
    SetFocus(g_docs[idx].hEdit);
}

static void RemoveTabAt(int idx)
{
    if (idx < 0 || idx >= g_tabCount) return;

    HWND h = g_docs[idx].hEdit;
    int old = g_activeTab;
    g_docs[idx].hEdit = NULL;
    if (h) DestroyWindow(h);

    if (idx < g_tabCount - 1)
        memmove(&g_docs[idx], &g_docs[idx + 1], (size_t)(g_tabCount - idx - 1) * sizeof(Doc));
    g_tabCount--;
    memset(&g_docs[g_tabCount], 0, sizeof(Doc));

    if (g_tabCount == 0) {
        g_activeTab = 0;
        AddDocTab();
    } else if (old == idx) {
        g_activeTab = (idx < g_tabCount) ? idx : g_tabCount - 1;
    } else if (old > idx) {
        g_activeTab = old - 1;
    }
    ActivateTab(g_activeTab);
}

static void CloseTab(int idx)
{
    if (idx < 0 || idx >= g_tabCount) return;
    if (idx != g_activeTab) ActivateTab(idx);
    if (g_hEdit && SendMessageW(g_hEdit, EM_GETMODIFY, 0, 0)) {
        if (!ConfirmSave()) return;
    }
    RemoveTabAt(idx);
}

static void NextTab(int delta)
{
    if (g_tabCount <= 1) {
        if (g_hEdit) SetFocus(g_hEdit);
        return;
    }
    int i = (g_activeTab + delta) % g_tabCount;
    if (i < 0) i += g_tabCount;
    ActivateTab(i);
}

/* Opens a file in a tab: reuses the tab when it already holds that file,
   reuses an empty untitled tab, or creates a new tab. */
static void OpenFileTab(const wchar_t *path)
{
    if (!path || !path[0]) return;
    wchar_t full[PATH_BUF];
    MakeFullPath(path, full);

    for (int i = 0; i < g_tabCount; i++) {
        if (g_docs[i].path[0] && _wcsicmp(g_docs[i].path, full) == 0) {
            if (i != g_activeTab) ActivateTab(i);
            else if (g_docs[i].hEdit) SetFocus(g_docs[i].hEdit);
            return;
        }
    }

    BOOL reuse = IsBlankUntitled(&CUR);
    if (!reuse) {
        int idx = AddDocTab();
        if (idx < 0) return;
        ActivateTab(idx);
    }
    if (!LoadFile(full) && !reuse) RemoveTabAt(g_activeTab);
}

/* ------------------------------------------------------------------ */
/* Tabs: tab bar control                                               */
/* ------------------------------------------------------------------ */
static void TabTextFor(int i, wchar_t *out, size_t outCount)
{
    wchar_t name[PATH_BUF];
    DocLabel(&g_docs[i], name, PATH_BUF);
    BOOL mod = g_docs[i].hEdit && SendMessageW(g_docs[i].hEdit, EM_GETMODIFY, 0, 0) != 0;
    Fmt(out, outCount, L"%s%s", mod ? L"*" : L"", name);
}

static int TabLayout(HDC hdc, int totalWidth, TabGeom *geoms, RECT *plus)
{
    int pad = MulDiv(10, g_dpi, 96);
    int minW = MulDiv(TAB_MIN_W, g_dpi, 96);
    int maxW = MulDiv(TAB_MAX_W, g_dpi, 96);
    int closeW = MulDiv(18, g_dpi, 96);
    int plusW = MulDiv(26, g_dpi, 96);

    if (g_tabCount > 0) {
        int avail = totalWidth - plusW;
        if (avail < 0) avail = 0;
        int fit = avail / g_tabCount;
        if (fit < minW) fit = minW;
        if (fit < maxW) maxW = fit;
    }

    HFONT old = (HFONT)SelectObject(hdc, g_hFontTabs);
    int x = 0;
    for (int i = 0; i < g_tabCount; i++) {
        wchar_t txt[PATH_BUF + 8];
        TabTextFor(i, txt, PATH_BUF + 8);
        SIZE sz;
        if (!GetTextExtentPoint32W(hdc, txt, (int)wcslen(txt), &sz)) sz.cx = 60;
        int w = sz.cx + pad * 2 + closeW;
        if (w < minW) w = minW;
        if (w > maxW) w = maxW;

        if (geoms && i < MAX_TABS) {
            geoms[i].rc.left = x;
            geoms[i].rc.top = 0;
            geoms[i].rc.right = x + w;
            geoms[i].rc.bottom = g_tabH;
            int cs = MulDiv(12, g_dpi, 96);
            int cy = g_tabH / 2;
            geoms[i].close.left = x + w - pad - cs;
            geoms[i].close.right = geoms[i].close.left + cs;
            geoms[i].close.top = cy - cs / 2;
            geoms[i].close.bottom = geoms[i].close.top + cs;
        }
        x += w;
    }
    if (plus) {
        plus->left = x;
        plus->right = x + plusW;
        plus->top = 0;
        plus->bottom = g_tabH;
        x += plusW;
    }
    SelectObject(hdc, old);
    return x;
}

static void PaintTabs(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);

    HBRUSH bg = CreateSolidBrush(RGB(240, 240, 240));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    TabGeom geoms[MAX_TABS];
    RECT plus;
    TabLayout(hdc, rc.right, geoms, &plus);

    SetBkMode(hdc, TRANSPARENT);
    HFONT old = (HFONT)SelectObject(hdc, g_hFontTabs);
    int pad = MulDiv(10, g_dpi, 96);
    int lineW = MulDiv(1, g_dpi, 96);
    if (lineW < 1) lineW = 1;

    for (int i = 0; i < g_tabCount && i < MAX_TABS; i++) {
        RECT r = geoms[i].rc;
        BOOL active = (i == g_activeTab);
        BOOL hover = (i == g_tabHover);

        HBRUSH b = CreateSolidBrush(active ? RGB(255, 255, 255)
                                           : (hover ? RGB(248, 248, 248) : RGB(232, 232, 232)));
        FillRect(hdc, &r, b);
        DeleteObject(b);

        HPEN pen = CreatePen(PS_SOLID, 1, RGB(204, 204, 204));
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, r.right - 1, r.top, NULL);
        LineTo(hdc, r.right - 1, r.bottom);
        if (!active) {
            MoveToEx(hdc, r.left, r.bottom - 1, NULL);
            LineTo(hdc, r.right, r.bottom - 1);
        }
        SelectObject(hdc, op);
        DeleteObject(pen);

        if (active) {
            HPEN acc = CreatePen(PS_SOLID, lineW + 1, RGB(0, 120, 215));
            HGDIOBJ oa = SelectObject(hdc, acc);
            MoveToEx(hdc, r.left, r.top + 1, NULL);
            LineTo(hdc, r.right - 1, r.top + 1);
            SelectObject(hdc, oa);
            DeleteObject(acc);
        }

        wchar_t txt[PATH_BUF + 8];
        TabTextFor(i, txt, PATH_BUF + 8);
        RECT tr = r;
        tr.left += pad;
        tr.right = geoms[i].close.left - MulDiv(4, g_dpi, 96);
        if (tr.right < tr.left) tr.right = tr.left;
        SetTextColor(hdc, active ? RGB(0, 0, 0) : RGB(70, 70, 70));
        DrawTextW(hdc, txt, -1, &tr,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

        RECT cr = geoms[i].close;
        if (i == g_tabCloseHover) {
            HBRUSH cb = CreateSolidBrush(RGB(220, 60, 60));
            FillRect(hdc, &cr, cb);
            DeleteObject(cb);
        }
        HPEN xp = CreatePen(PS_SOLID, lineW,
                            (i == g_tabCloseHover) ? RGB(255, 255, 255) : RGB(100, 100, 100));
        HGDIOBJ ox = SelectObject(hdc, xp);
        int inset = MulDiv(3, g_dpi, 96);
        MoveToEx(hdc, cr.left + inset, cr.top + inset, NULL);
        LineTo(hdc, cr.right - inset, cr.bottom - inset);
        MoveToEx(hdc, cr.right - inset, cr.top + inset, NULL);
        LineTo(hdc, cr.left + inset, cr.bottom - inset);
        SelectObject(hdc, ox);
        DeleteObject(xp);
    }

    if (g_tabCount < MAX_TABS) {
        HBRUSH pb = CreateSolidBrush((g_tabHover == -2) ? RGB(224, 224, 224) : RGB(240, 240, 240));
        FillRect(hdc, &plus, pb);
        DeleteObject(pb);
        HPEN pp = CreatePen(PS_SOLID, lineW, RGB(90, 90, 90));
        HGDIOBJ op = SelectObject(hdc, pp);
        int cx = (plus.left + plus.right) / 2;
        int cy = (plus.top + plus.bottom) / 2;
        int s = MulDiv(5, g_dpi, 96);
        MoveToEx(hdc, cx - s, cy, NULL);
        LineTo(hdc, cx + s + 1, cy);
        MoveToEx(hdc, cx, cy - s, NULL);
        LineTo(hdc, cx, cy + s + 1);
        SelectObject(hdc, op);
        DeleteObject(pp);
    }

    SelectObject(hdc, old);

    HPEN bp = CreatePen(PS_SOLID, 1, RGB(204, 204, 204));
    HGDIOBJ ob = SelectObject(hdc, bp);
    MoveToEx(hdc, 0, rc.bottom - 1, NULL);
    LineTo(hdc, rc.right, rc.bottom - 1);
    SelectObject(hdc, ob);
    DeleteObject(bp);

    EndPaint(hwnd, &ps);
}

static void TabsHitTest(HWND hwnd, int x, int y, int *tab, int *closeTab, BOOL *onPlus)
{
    *tab = -1;
    *closeTab = -1;
    *onPlus = FALSE;
    HDC hdc = GetDC(hwnd);
    if (!hdc) return;
    RECT rc;
    GetClientRect(hwnd, &rc);
    TabGeom geoms[MAX_TABS];
    RECT plus;
    TabLayout(hdc, rc.right, geoms, &plus);
    ReleaseDC(hwnd, hdc);

    POINT pt = { x, y };
    if (g_tabCount < MAX_TABS && PtInRect(&plus, pt)) {
        *onPlus = TRUE;
        return;
    }
    for (int i = 0; i < g_tabCount && i < MAX_TABS; i++) {
        if (!PtInRect(&geoms[i].rc, pt)) continue;
        *tab = i;
        if (PtInRect(&geoms[i].close, pt)) *closeTab = i;
        break;
    }
}

static void TabsHover(HWND hwnd, int x, int y)
{
    int tab, closeTab;
    BOOL onPlus;
    TabsHitTest(hwnd, x, y, &tab, &closeTab, &onPlus);
    int newHover = onPlus ? -2 : tab;
    if (newHover != g_tabHover || closeTab != g_tabCloseHover) {
        g_tabHover = newHover;
        g_tabCloseHover = closeTab;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static LRESULT CALLBACK TabsProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        PaintTabs(hwnd);
        return 0;
    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        if (!g_tabMouseTracked) {
            TRACKMOUSEEVENT tme;
            memset(&tme, 0, sizeof(tme));
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            TrackMouseEvent(&tme);
            g_tabMouseTracked = TRUE;
        }
        TabsHover(hwnd, x, y);
        return 0;
    }
    case WM_MOUSELEAVE:
        g_tabMouseTracked = FALSE;
        if (g_tabHover != -1 || g_tabCloseHover != -1) {
            g_tabHover = -1;
            g_tabCloseHover = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        int tab, closeTab;
        BOOL onPlus;
        TabsHitTest(hwnd, x, y, &tab, &closeTab, &onPlus);
        if (onPlus) NewFile();
        else if (closeTab >= 0) CloseTab(closeTab);
        else if (tab >= 0) ActivateTab(tab);
        return 0;
    }
    case WM_MBUTTONDOWN: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        int tab, closeTab;
        BOOL onPlus;
        TabsHitTest(hwnd, x, y, &tab, &closeTab, &onPlus);
        if (tab >= 0) CloseTab(tab);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* Commands                                                            */
/* ------------------------------------------------------------------ */
static void OnCommand(UINT id, HWND ctl, UINT code)
{
    /* notifications from the RichEdit control */
    if (ctl == g_hEdit) {
        if (g_highlighting) return;
        switch (code) {
        case EN_CHANGE:
            if (g_bulk) return;
            SetTitle();
            UpdateStatus();
            ScheduleHighlight();
            TabsInvalidate();
            if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
            return;
        case EN_SELCHANGE:
            UpdateStatus();
            if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
            return;
        case EN_VSCROLL:
            if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
            return;
        default:
            return;
        }
    }

    if (id >= ID_RECENT_FIRST && id <= ID_RECENT_LAST) {
        int i = (int)(id - ID_RECENT_FIRST);
        if (i < g_recentCount) OpenFileTab(g_recent[i]);
        return;
    }

    if (id == ID_LANG_AUTO || (id >= ID_LANG_PLAIN && id <= ID_LANG_MAKEFILE)) {
        CUR.lang = (id == ID_LANG_AUTO) ? LANG_AUTO : (LangId)(id - ID_LANG_PLAIN);
        HighlightNow();
        UpdateMenuChecks();
        TabsInvalidate();
        return;
    }

    switch (id) {
    case ID_FILE_NEW:
        NewFile();
        break;
    case ID_FILE_OPEN: {
        wchar_t path[PATH_BUF];
        if (PickOpenPath(path)) OpenFileTab(path);
        break;
    }
    case ID_FILE_CLOSETAB:
        CloseTab(g_activeTab);
        break;
    case ID_FILE_OPENFOLDER: {
        wchar_t dir[PATH_BUF];
        if (PickFolderPath(dir) && TreeSetRoot(dir)) {
            LayoutChildren();
            SaveConfig();
        }
        SetFocus(g_hEdit);
        break;
    }
    case ID_FILE_SAVE:
        DoSave();
        break;
    case ID_FILE_SAVEAS:
        DoSaveAs();
        break;
    case ID_FILE_EXIT:
        PostMessageW(g_hwnd, WM_CLOSE, 0, 0);
        break;
    case ID_RECENT_CLEAR:
        g_recentCount = 0;
        RefreshRecentMenu();
        SaveConfig();
        break;

    case ID_EDIT_UNDO:
        SendMessageW(g_hEdit, WM_UNDO, 0, 0);
        break;
    case ID_EDIT_REDO:
        SendMessageW(g_hEdit, EM_REDO, 0, 0);
        break;
    case ID_EDIT_CUT:
        SendMessageW(g_hEdit, WM_CUT, 0, 0);
        break;
    case ID_EDIT_COPY:
        SendMessageW(g_hEdit, WM_COPY, 0, 0);
        break;
    case ID_EDIT_PASTE:
        SendMessageW(g_hEdit, WM_PASTE, 0, 0);
        break;
    case ID_EDIT_DELETE:
        SendMessageW(g_hEdit, WM_CLEAR, 0, 0);
        break;
    case ID_EDIT_SELECTALL:
        SendMessageW(g_hEdit, EM_SETSEL, 0, -1);
        break;

    case ID_SEARCH_FIND:
        ShowFindDialog(FALSE);
        break;
    case ID_SEARCH_REPLACE:
        ShowFindDialog(TRUE);
        break;
    case ID_SEARCH_NEXT:
        if (g_hFindDlg && IsWindowVisible(g_hFindDlg)) ReadFindControls();
        DoFindNext();
        break;
    case ID_SEARCH_GOTO:
        DoGoToDialog();
        break;

    case ID_VIEW_LINENUM:
        g_showLineNumbers = !g_showLineNumbers;
        UpdateMenuChecks();
        LayoutChildren();
        if (g_hGutter) InvalidateRect(g_hGutter, NULL, FALSE);
        SaveConfig();
        break;
    case ID_VIEW_AUTOINDENT:
        g_autoIndent = !g_autoIndent;
        UpdateMenuChecks();
        SaveConfig();
        break;
    case ID_VIEW_TREE:
        g_showTree = !g_showTree;
        UpdateMenuChecks();
        LayoutChildren();
        SaveConfig();
        if (g_showTree) SetFocus(g_hEdit);
        break;
    case ID_VIEW_TREE_REFRESH:
        TreeRefresh();
        if (g_path[0]) TreeRevealPath(g_path);
        break;
    case ID_VIEW_TAB:
        DoTabDialog();
        break;
    case ID_VIEW_FONT:
        DoFontDialog();
        break;
    case ID_VIEW_NEXT_TAB:
        NextTab(1);
        break;
    case ID_VIEW_PREV_TAB:
        NextTab(-1);
        break;

    case ID_HELP_ABOUT:
        DoAbout();
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Line-number gutter                                                  */
/* ------------------------------------------------------------------ */
static void PaintGutter(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);

    FillRect(hdc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));

    if (g_hEdit && g_showLineNumbers && rc.right > 2) {
        int first = (int)SendMessageW(g_hEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
        if (first < 0) first = 0;
        int total = (int)SendMessageW(g_hEdit, EM_GETLINECOUNT, 0, 0);
        int caretLine = (int)SendMessageW(g_hEdit, EM_LINEFROMCHAR, (WPARAM)-1, 0);
        int lh = g_lineHeight > 0 ? g_lineHeight : 16;

        LONG y0 = 0;
        LONG idx0 = (LONG)SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)first, 0);
        if (idx0 >= 0) {
            LONG p0 = (LONG)SendMessageW(g_hEdit, EM_POSFROMCHAR, (WPARAM)idx0, 0);
            int py = (int)(short)HIWORD((DWORD_PTR)p0);
            if (py != -1) y0 = py;
        }

        int visLines = rc.bottom / lh + 3;
        SetBkMode(hdc, TRANSPARENT);
        for (int line = first; line < total && line < first + visLines; line++) {
            LONG y = y0 + (LONG)(line - first) * lh;
            if (y > rc.bottom) break;
            if (y + lh < 0) continue;

            BOOL cur = (line == caretLine);
            SelectObject(hdc, cur ? g_hFontGutterBold : g_hFontGutter);
            SetTextColor(hdc, cur ? RGB(0, 0, 0) : RGB(140, 140, 140));

            wchar_t num[24];
            Fmt(num, 24, L"%d", line + 1);
            RECT r;
            r.left = 0;
            r.right = rc.right - 8;
            r.top = y;
            r.bottom = y + lh;
            DrawTextW(hdc, num, -1, &r, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        }
    }

    /* separator line on the right edge */
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(225, 225, 225));
    if (pen) {
        HGDIOBJ old = SelectObject(hdc, pen);
        MoveToEx(hdc, rc.right - 1, 0, NULL);
        LineTo(hdc, rc.right - 1, rc.bottom);
        SelectObject(hdc, old);
        DeleteObject(pen);
    }
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK GutterProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        PaintGutter(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* Main window                                                         */
/* ------------------------------------------------------------------ */
static void CreateChildControls(HWND hwnd)
{
    int dpiX = 96;
    HDC dc = GetDC(hwnd);
    if (dc) {
        dpiX = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(hwnd, dc);
    }
    if (dpiX <= 0) dpiX = 96;
    g_dpi = dpiX;
    g_tabH = MulDiv(28, dpiX, 96);

    g_hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, NULL,
                                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_STATUS, g_hInst, NULL);
    int parts[3];
    parts[0] = MulDiv(220, dpiX, 96);
    parts[1] = MulDiv(480, dpiX, 96);
    parts[2] = -1;
    if (g_hStatus) SendMessageW(g_hStatus, SB_SETPARTS, 3, (LPARAM)parts);

    g_hGutter = CreateWindowExW(0, L"CodinGutter", NULL, WS_CHILD | WS_VISIBLE,
                                0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_GUTTER, g_hInst, NULL);

    /* tab bar header */
    NONCLIENTMETRICSW ncm;
    memset(&ncm, 0, sizeof(ncm));
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        g_hFontTabs = CreateFontIndirectW(&ncm.lfMessageFont);
    g_hTabs = CreateWindowExW(0, TABBAR_CLASS, L"", WS_CHILD | WS_VISIBLE,
                             0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_TABS, g_hInst, NULL);

    ApplyEditorFont();

    g_tabCount = 0;
    g_activeTab = 0;
    if (AddDocTab() >= 0) ActivateTab(0);

    TreeCreate(hwnd, g_hInst);
    if (g_treeWidthCfg > 0) TreeSetPanelWidth(g_treeWidthCfg);
    if (!TreeSetRoot(g_treeRootCfg[0] ? g_treeRootCfg : g_lastDir)) TreeSetRoot(g_lastDir);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g_hwnd = hwnd;
        CreateChildControls(hwnd);
        DragAcceptFiles(hwnd, TRUE);
        RefreshRecentMenu();
        UpdateMenuChecks();
        return 0;

    case WM_SIZE:
        LayoutChildren();
        return 0;

    case WM_SETFOCUS:
        if (g_hEdit) SetFocus(g_hEdit);
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        mmi->ptMinTrackSize.x = 480;
        mmi->ptMinTrackSize.y = 320;
        return 0;
    }

    case WM_COMMAND:
        OnCommand(LOWORD(wp), (HWND)lp, HIWORD(wp));
        return 0;

    case WM_NOTIFY:
        if (TreeNotify(lp)) return 0;
        break;

    case WM_CODIN_LAYOUT:
        LayoutChildren();
        return 0;

    case WM_TIMER:
        if (wp == TIMER_HL) {
            KillTimer(hwnd, TIMER_HL);
            HighlightNow();
            SetTitle();
        }
        return 0;

    case WM_DROPFILES: {
        HDROP hd = (HDROP)wp;
        wchar_t path[PATH_BUF];
        UINT got = DragQueryFileW(hd, 0, path, PATH_BUF);
        DragFinish(hd);
        if (got > 0) {
            DWORD attr = GetFileAttributesW(path);
            if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
                if (TreeSetRoot(path)) {
                    LayoutChildren();
                    SaveConfig();
                }
                SetFocus(g_hEdit);
            } else {
                OpenFileTab(path);
            }
        }
        return 0;
    }

    case WM_CLOSE:
        if (ConfirmAllTabs()) DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        SaveConfig();
        TreeDestroy();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR lpCmdLine, int nShow)
{
    (void)hPrev;
    (void)lpCmdLine;
    g_hInst = hInst;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    if (!LoadLibraryW(L"Msftedit.dll")) {
        MessageBoxW(NULL, L"Não foi possível carregar Msftedit.dll.", APP_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }

    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    /* portable settings file next to the executable */
    DWORD n = GetModuleFileNameW(NULL, g_iniPath, PATH_BUF);
    if (n == 0 || n >= PATH_BUF) {
        g_iniPath[0] = 0;
    } else {
        wchar_t *slash = wcsrchr(g_iniPath, L'\\');
        if (slash) {
            slash[1] = 0;
            if (wcslen(g_iniPath) + 11 < PATH_BUF) wcscat(g_iniPath, L"codin.ini");
        }
    }
    LoadConfig();

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    if (!wc.hIcon) wc.hIcon = (HICON)LoadImageW(NULL, IDI_APPLICATION, IMAGE_ICON, 0, 0, LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"CodinMain";
    if (!RegisterClassExW(&wc)) return 1;

    WNDCLASSEXW wct;
    memset(&wct, 0, sizeof(wct));
    wct.cbSize = sizeof(wct);
    wct.lpfnWndProc = TabsProc;
    wct.hInstance = hInst;
    wct.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wct.lpszClassName = TABBAR_CLASS;
    if (!RegisterClassExW(&wct)) return 1;

    WNDCLASSEXW wcg;
    memset(&wcg, 0, sizeof(wcg));
    wcg.cbSize = sizeof(wcg);
    wcg.lpfnWndProc = GutterProc;
    wcg.hInstance = hInst;
    wcg.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcg.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wcg.lpszClassName = L"CodinGutter";
    if (!RegisterClassExW(&wcg)) return 1;

    HMENU hMenu = LoadMenuW(hInst, MAKEINTRESOURCEW(IDR_MENU));
    g_hwnd = CreateWindowExW(0, L"CodinMain", APP_NAME,
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1040, 720,
                             NULL, hMenu, hInst, NULL);
    if (!g_hwnd) return 1;

    ShowWindow(g_hwnd, nShow);
    UpdateWindow(g_hwnd);

    /* file passed on the command line (also works with "Abrir com") */
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        if (argc > 1 && argv[1][0] && LoadFile(argv[1])) {
            /* keep the saved tree root if it contains the file; otherwise show the file's folder */
            if (!TreeRevealPath(g_path)) {
                wchar_t dir[PATH_BUF];
                wcsncpy(dir, g_path, PATH_BUF - 1);
                dir[PATH_BUF - 1] = 0;
                wchar_t *slash = wcsrchr(dir, L'\\');
                if (slash && slash != dir) {
                    if (slash == dir + 2 && dir[1] == L':') slash[1] = 0;
                    else *slash = 0;
                    if (TreeSetRoot(dir)) {
                        TreeRevealPath(g_path);
                        SaveConfig();
                    }
                }
            } else {
                SaveConfig();
            }
        }
        LocalFree(argv);
    }

    HACCEL hAccel = LoadAcceleratorsW(hInst, MAKEINTRESOURCEW(IDR_ACCEL));
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (g_hFindDlg && IsWindowVisible(g_hFindDlg) && IsDialogMessageW(g_hFindDlg, &msg))
            continue;
        if (hAccel && TranslateAcceleratorW(g_hwnd, hAccel, &msg))
            continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    return (int)msg.wParam;
}
