#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "resource.h"
#include "tree.h"

#ifndef PATH_BUF
#define PATH_BUF 2048
#endif

#define SPLIT_CLASS   L"CodinSplit"
#define DEFAULT_WIDTH 240

/* ------------------------------------------------------------------ */
/* State                                                               */
/* ------------------------------------------------------------------ */
static HWND g_parent, g_tree, g_split;
static HTREEITEM g_rootItem, g_selItem;
static wchar_t g_root[PATH_BUF];
static int g_panelWidth;
static BOOL g_suppress;          /* ignore selection changes we make ourselves */
static HFONT g_font;
static HIMAGELIST g_images;      /* system image list (not owned) */
static int g_iconClosed = -1, g_iconOpen = -1;
static WNDPROC g_oldTreeProc;

static void ActivateItem(HTREEITEM item);
static void TreeSubclassProcInit(void);

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */
static void JoinPath(const wchar_t *dir, const wchar_t *name, wchar_t *out, size_t outCount)
{
    size_t n = wcslen(dir);
    BOOL hasSep = (n > 0 && (dir[n - 1] == L'\\' || dir[n - 1] == L'/'));
    _snwprintf(out, outCount, hasSep ? L"%s%s" : L"%s\\%s", dir, name);
    out[outCount - 1] = 0;
}

static BOOL IsDirPath(const wchar_t *path)
{
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static BOOL IsSkippedDir(const WIN32_FIND_DATAW *fd)
{
    if ((fd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) return FALSE;
    return (fd->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

static BOOL IsDotEntry(const WIN32_FIND_DATAW *fd)
{
    if (fd->cFileName[0] != L'.') return FALSE;
    return fd->cFileName[1] == 0 ||
           (fd->cFileName[1] == L'.' && fd->cFileName[2] == 0);
}

static BOOL UnderRoot(const wchar_t *path, const wchar_t **rest)
{
    size_t n = wcslen(g_root);
    if (n == 0 || _wcsnicmp(path, g_root, n) != 0) return FALSE;
    if (n == 3 && g_root[1] == L':' && g_root[2] == L'\\') {
        *rest = path + n;
        return TRUE;
    }
    if (path[n] == L'\\' || path[n] == L'/') {
        *rest = path + n + 1;
        return TRUE;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Icons (system image list, like Windows Explorer)                    */
/* ------------------------------------------------------------------ */
static int SysIconIndex(const wchar_t *name, DWORD attr, BOOL open)
{
    SHFILEINFOW sfi;
    memset(&sfi, 0, sizeof(sfi));
    UINT flags = SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES;
    if (open) flags |= SHGFI_OPENICON;
    if (!SHGetFileInfoW(name, attr, &sfi, sizeof(sfi), flags)) return -1;
    return sfi.iIcon;
}

static int FileIconIndex(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    wchar_t probe[64];
    if (dot && dot != name && wcslen(dot) < 40) {
        wcscpy(probe, L"file");
        wcscat(probe, dot);
    } else {
        wcscpy(probe, L"file");
    }
    return SysIconIndex(probe, FILE_ATTRIBUTE_NORMAL, FALSE);
}

/* ------------------------------------------------------------------ */
/* Tree items                                                          */
/* ------------------------------------------------------------------ */
static const wchar_t *ItemPath(HTREEITEM item)
{
    if (!item) return NULL;
    TVITEMW tv;
    memset(&tv, 0, sizeof(tv));
    tv.mask = TVIF_PARAM;
    tv.hItem = item;
    if (!TreeView_GetItem(g_tree, &tv)) return NULL;
    return (const wchar_t *)tv.lParam;
}

static void AddDummy(HTREEITEM parent)
{
    TVINSERTSTRUCTW ins;
    memset(&ins, 0, sizeof(ins));
    ins.hParent = parent;
    ins.hInsertAfter = TVI_LAST;
    ins.item.mask = TVIF_TEXT | TVIF_PARAM;
    ins.item.pszText = L"";
    ins.item.lParam = 0;
    TreeView_InsertItem(g_tree, &ins);
}

static BOOL IsDummy(HTREEITEM item)
{
    return item && ItemPath(item) == NULL;
}

static BOOL DirHasChildren(const wchar_t *dir)
{
    wchar_t pat[PATH_BUF];
    JoinPath(dir, L"*", pat, PATH_BUF);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    BOOL found = FALSE;
    do {
        if (IsDotEntry(&fd)) continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
        if (IsSkippedDir(&fd)) continue;
        found = TRUE;
        break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return found;
}

static HTREEITEM AddNode(HTREEITEM parent, const wchar_t *name, const wchar_t *full,
                         BOOL isDir, BOOL hasChildren)
{
    wchar_t *dup = _wcsdup(full);
    if (!dup) return NULL;

    TVINSERTSTRUCTW ins;
    memset(&ins, 0, sizeof(ins));
    ins.hParent = parent;
    ins.hInsertAfter = TVI_LAST;
    ins.item.mask = TVIF_TEXT | TVIF_PARAM;
    ins.item.pszText = (LPWSTR)name;
    ins.item.lParam = (LPARAM)dup;

    if (g_images) {
        int img = isDir ? g_iconClosed : FileIconIndex(name);
        if (img >= 0) {
            ins.item.mask |= TVIF_IMAGE | TVIF_SELECTEDIMAGE;
            ins.item.iImage = img;
            ins.item.iSelectedImage = img;
        }
    }

    HTREEITEM item = TreeView_InsertItem(g_tree, &ins);
    if (!item) {
        free(dup);
        return NULL;
    }
    if (isDir && hasChildren) AddDummy(item);
    return item;
}

typedef struct {
    wchar_t **items;
    int count, cap;
} NameList;

static void NameListAdd(NameList *l, const wchar_t *name)
{
    if (l->count == l->cap) {
        int nc = l->cap ? l->cap * 2 : 16;
        wchar_t **ni = (wchar_t **)realloc(l->items, (size_t)nc * sizeof(wchar_t *));
        if (!ni) return;
        l->items = ni;
        l->cap = nc;
    }
    wchar_t *d = _wcsdup(name);
    if (d) l->items[l->count++] = d;
}

static void NameListFree(NameList *l)
{
    for (int i = 0; i < l->count; i++) free(l->items[i]);
    free(l->items);
    l->items = NULL;
    l->count = l->cap = 0;
}

static int CmpNamePtr(const void *a, const void *b)
{
    const wchar_t *x = *(const wchar_t *const *)a;
    const wchar_t *y = *(const wchar_t *const *)b;
    int r = _wcsicmp(x, y);
    return r ? r : wcscmp(x, y);
}

/* Lists subfolders first, then files, each group in alphabetical order. */
static void InsertChildren(HTREEITEM parent, const wchar_t *dir)
{
    wchar_t pat[PATH_BUF];
    JoinPath(dir, L"*", pat, PATH_BUF);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    NameList dirs = { 0 }, files = { 0 };
    do {
        if (IsDotEntry(&fd)) continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
        if (IsSkippedDir(&fd)) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) NameListAdd(&dirs, fd.cFileName);
        else NameListAdd(&files, fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);

    if (dirs.count > 1) qsort(dirs.items, (size_t)dirs.count, sizeof(wchar_t *), CmpNamePtr);
    if (files.count > 1) qsort(files.items, (size_t)files.count, sizeof(wchar_t *), CmpNamePtr);

    wchar_t full[PATH_BUF];
    for (int i = 0; i < dirs.count; i++) {
        JoinPath(dir, dirs.items[i], full, PATH_BUF);
        AddNode(parent, dirs.items[i], full, TRUE, DirHasChildren(full));
    }
    for (int i = 0; i < files.count; i++) {
        JoinPath(dir, files.items[i], full, PATH_BUF);
        AddNode(parent, files.items[i], full, FALSE, FALSE);
    }
    NameListFree(&dirs);
    NameListFree(&files);
}

static void ExpandFolder(HTREEITEM item, const wchar_t *path)
{
    HTREEITEM child = TreeView_GetChild(g_tree, item);
    if (!IsDummy(child)) return;   /* already filled */
    TreeView_DeleteItem(g_tree, child);
    InsertChildren(item, path);
}

static void SetFolderIcon(HTREEITEM item, BOOL open)
{
    if (!g_images) return;
    int idx = open ? g_iconOpen : g_iconClosed;
    if (idx < 0) return;
    TVITEMW tv;
    memset(&tv, 0, sizeof(tv));
    tv.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    tv.hItem = item;
    tv.iImage = idx;
    tv.iSelectedImage = idx;
    TreeView_SetItem(g_tree, &tv);
}

static void ActivateItem(HTREEITEM item)
{
    const wchar_t *p = ItemPath(item);
    if (!p) return;
    if (IsDirPath(p)) {
        UINT st = TreeView_GetItemState(g_tree, item, TVIS_EXPANDED);
        TreeView_Expand(g_tree, item, (st & TVIS_EXPANDED) ? TVE_COLLAPSE : TVE_EXPAND);
    } else if (TreeOpenFile(p)) {
        AppFocusEditor();
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */
int TreePanelWidth(void)
{
    if (g_panelWidth > 0) return g_panelWidth;
    int dpi = 96;
    HDC dc = GetDC(g_parent);
    if (dc) {
        dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(g_parent, dc);
    }
    if (dpi <= 0) dpi = 96;
    g_panelWidth = MulDiv(DEFAULT_WIDTH, dpi, 96);
    return g_panelWidth;
}

void TreeSetPanelWidth(int w)
{
    if (w < 120) w = 120;
    if (w > 640) w = 640;
    g_panelWidth = w;
}

const wchar_t *TreeGetRoot(void)
{
    return g_root;
}

BOOL TreeSetRoot(const wchar_t *folder)
{
    if (!g_tree || !folder || !folder[0]) return FALSE;
    wchar_t full[PATH_BUF];
    if (!GetFullPathNameW(folder, PATH_BUF, full, NULL)) return FALSE;

    size_t len = wcslen(full);
    while (len > 3 && (full[len - 1] == L'\\' || full[len - 1] == L'/')) full[--len] = 0;
    if (len == 2 && full[1] == L':') {
        full[2] = L'\\';
        full[3] = 0;
        len = 3;
    }
    if (!IsDirPath(full)) return FALSE;

    wchar_t label[PATH_BUF];
    const wchar_t *slash = wcsrchr(full, L'\\');
    if (len == 3 && full[1] == L':') wcsncpy(label, full, PATH_BUF - 1);
    else if (slash && slash[1]) wcsncpy(label, slash + 1, PATH_BUF - 1);
    else wcsncpy(label, full, PATH_BUF - 1);
    label[PATH_BUF - 1] = 0;

    g_suppress = TRUE;
    TreeView_DeleteAllItems(g_tree);
    g_suppress = FALSE;

    wcsncpy(g_root, full, PATH_BUF - 1);
    g_root[PATH_BUF - 1] = 0;
    g_selItem = NULL;

    g_rootItem = AddNode(TVI_ROOT, label, g_root, TRUE, DirHasChildren(g_root));
    if (g_rootItem) {
        g_suppress = TRUE;
        TreeView_Expand(g_tree, g_rootItem, TVE_EXPAND);
        g_suppress = FALSE;
    }
    return g_rootItem != NULL;
}

void TreeRefresh(void)
{
    if (!g_tree || !g_root[0]) return;
    wchar_t keep[PATH_BUF];
    wcsncpy(keep, g_root, PATH_BUF - 1);
    keep[PATH_BUF - 1] = 0;
    TreeSetRoot(keep);
}

/* Expands the folders along the path and selects the item. Returns TRUE if
   the path is inside the current tree root and the item exists. */
BOOL TreeRevealPath(const wchar_t *path)
{
    if (!g_tree || !g_rootItem || !path || !path[0]) return FALSE;
    const wchar_t *rest = NULL;
    if (!UnderRoot(path, &rest) || !rest[0]) return FALSE;

    wchar_t work[PATH_BUF];
    wcsncpy(work, rest, PATH_BUF - 1);
    work[PATH_BUF - 1] = 0;

    if (!(TreeView_GetItemState(g_tree, g_rootItem, TVIS_EXPANDED) & TVIS_EXPANDED)) {
        g_suppress = TRUE;
        TreeView_Expand(g_tree, g_rootItem, TVE_EXPAND);
        g_suppress = FALSE;
    }

    HTREEITEM cur = g_rootItem;
    wchar_t *p = work;
    BOOL found = FALSE;
    while (p && p[0]) {
        wchar_t *sep = wcschr(p, L'\\');
        if (sep) *sep = 0;

        HTREEITEM child = TreeView_GetChild(g_tree, cur);
        HTREEITEM hit = NULL;
        while (child) {
            const wchar_t *cp = ItemPath(child);
            const wchar_t *nm = cp ? wcsrchr(cp, L'\\') : NULL;
            if (nm && _wcsicmp(nm + 1, p) == 0) {
                hit = child;
                break;
            }
            child = TreeView_GetNextSibling(g_tree, child);
        }
        if (!hit) break;

        cur = hit;
        if (!sep) {
            found = TRUE;
            break;
        }
        g_suppress = TRUE;
        TreeView_Expand(g_tree, cur, TVE_EXPAND);
        g_suppress = FALSE;
        p = sep + 1;
    }
    if (!found) return FALSE;

    g_suppress = TRUE;
    TreeView_SelectItem(g_tree, cur);
    TreeView_EnsureVisible(g_tree, cur);
    g_suppress = FALSE;
    g_selItem = cur;
    return TRUE;
}

BOOL TreeNotify(LPARAM lp)
{
    NMHDR *hdr = (NMHDR *)lp;
    if (!hdr || !g_tree || hdr->hwndFrom != g_tree) return FALSE;

    switch (hdr->code) {
    case TVN_SELCHANGEDW: {
        NMTREEVIEWW *ntv = (NMTREEVIEWW *)lp;
        if (g_suppress) return TRUE;
        const wchar_t *p = (const wchar_t *)ntv->itemNew.lParam;
        if (!p || IsDirPath(p)) return TRUE;
        if (TreeOpenFile(p)) {
            g_selItem = ntv->itemNew.hItem;
        } else {
            /* save was cancelled: keep the previous selection */
            g_suppress = TRUE;
            TreeView_SelectItem(g_tree, g_selItem ? g_selItem : g_rootItem);
            g_suppress = FALSE;
        }
        return TRUE;
    }
    case TVN_ITEMEXPANDINGW: {
        NMTREEVIEWW *ntv = (NMTREEVIEWW *)lp;
        if (ntv->action == TVE_EXPAND) {
            const wchar_t *p = (const wchar_t *)ntv->itemNew.lParam;
            if (p) ExpandFolder(ntv->itemNew.hItem, p);
        }
        return TRUE;
    }
    case TVN_ITEMEXPANDEDW: {
        NMTREEVIEWW *ntv = (NMTREEVIEWW *)lp;
        SetFolderIcon(ntv->itemNew.hItem, ntv->action == TVE_EXPAND);
        return TRUE;
    }
    case TVN_DELETEITEMW: {
        NMTREEVIEWW *ntv = (NMTREEVIEWW *)lp;
        if (ntv->itemOld.lParam) free((void *)ntv->itemOld.lParam);
        return TRUE;
    }
    case NM_DBLCLK: {
        /* The control itself toggles folders on double click; only files
           need handling here (open and return focus to the editor). */
        DWORD mp = GetMessagePos();
        TVHITTESTINFO ht;
        memset(&ht, 0, sizeof(ht));
        ht.pt.x = (short)LOWORD(mp);
        ht.pt.y = (short)HIWORD(mp);
        ScreenToClient(g_tree, &ht.pt);
        HTREEITEM it = TreeView_HitTest(g_tree, &ht);
        const wchar_t *p = ItemPath(it);
        if (p && !IsDirPath(p) && TreeOpenFile(p)) AppFocusEditor();
        return FALSE;
    }
    case NM_CLICK: {
        /* Open even when the clicked file is already the selected item. */
        DWORD mp = GetMessagePos();
        TVHITTESTINFO ht;
        memset(&ht, 0, sizeof(ht));
        ht.pt.x = (short)LOWORD(mp);
        ht.pt.y = (short)HIWORD(mp);
        ScreenToClient(g_tree, &ht.pt);
        HTREEITEM it = TreeView_HitTest(g_tree, &ht);
        const wchar_t *p = ItemPath(it);
        if (p && !IsDirPath(p) && TreeOpenFile(p)) g_selItem = it;
        return FALSE;
    }
    }
    return FALSE;
}

void TreeLayout(int x, int y, int w, int h, int splitW)
{
    if (!g_tree) return;
    if (w <= 0) {
        ShowWindow(g_tree, SW_HIDE);
        if (g_split) ShowWindow(g_split, SW_HIDE);
        return;
    }
    SetWindowPos(g_tree, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (g_split)
        SetWindowPos(g_split, NULL, x + w, y, splitW, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

/* ------------------------------------------------------------------ */
/* Splitter between the tree and the editor                            */
/* ------------------------------------------------------------------ */
static LRESULT CALLBACK SplitProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)wp;
    (void)lp;
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(215, 215, 215));
        if (pen) {
            HGDIOBJ old = SelectObject(dc, pen);
            int x = rc.right / 2;
            MoveToEx(dc, x, rc.top, NULL);
            LineTo(dc, x, rc.bottom);
            SelectObject(dc, old);
            DeleteObject(pen);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
        return TRUE;
    case WM_LBUTTONDOWN:
        SetCapture(hwnd);
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == hwnd) {
            POINT pt;
            pt.x = (short)LOWORD(lp);
            pt.y = (short)HIWORD(lp);
            ClientToScreen(hwnd, &pt);
            ScreenToClient(g_parent, &pt);
            TreeSetPanelWidth(pt.x);
            PostMessageW(g_parent, WM_CODIN_LAYOUT, 0, 0);
        }
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() == hwnd) {
            ReleaseCapture();
            PostMessageW(g_parent, WM_CODIN_LAYOUT, 0, 0);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* Tree subclass: Enter activates the selected item                    */
/* ------------------------------------------------------------------ */
static LRESULT CALLBACK TreeSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        HTREEITEM it = TreeView_GetSelection(hwnd);
        if (it) ActivateItem(it);
        return 0;
    }
    return CallWindowProcW(g_oldTreeProc, hwnd, msg, wp, lp);
}

static void TreeSubclassProcInit(void)
{
    g_oldTreeProc = (WNDPROC)SetWindowLongPtrW(g_tree, GWLP_WNDPROC, (LONG_PTR)TreeSubclassProc);
}

/* ------------------------------------------------------------------ */
/* Creation                                                            */
/* ------------------------------------------------------------------ */
void TreeCreate(HWND parent, HINSTANCE hInst)
{
    g_parent = parent;

    WNDCLASSEXW wcs;
    memset(&wcs, 0, sizeof(wcs));
    wcs.cbSize = sizeof(wcs);
    wcs.lpfnWndProc = SplitProc;
    wcs.hInstance = hInst;
    wcs.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcs.lpszClassName = SPLIT_CLASS;
    RegisterClassExW(&wcs);

    /* Plain tree view: native look with square +/- boxes and dotted lines. */
    g_tree = CreateWindowExW(0, WC_TREEVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASBUTTONS | TVS_HASLINES |
        TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_DISABLEDRAGDROP,
        0, 0, 0, 0, parent, (HMENU)(INT_PTR)IDC_TREE, hInst, NULL);
    g_split = CreateWindowExW(0, SPLIT_CLASS, L"", WS_CHILD | WS_VISIBLE,
        0, 0, 0, 0, parent, (HMENU)(INT_PTR)IDC_SPLITTER, hInst, NULL);
    if (!g_tree) return;

    NONCLIENTMETRICSW ncm;
    memset(&ncm, 0, sizeof(ncm));
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    if (g_font) SendMessageW(g_tree, WM_SETFONT, (WPARAM)g_font, FALSE);

    SHFILEINFOW sfi;
    memset(&sfi, 0, sizeof(sfi));
    g_images = (HIMAGELIST)SHGetFileInfoW(L"folder", FILE_ATTRIBUTE_DIRECTORY, &sfi,
                                          sizeof(sfi),
                                          SHGFI_SYSICONINDEX | SHGFI_SMALLICON |
                                          SHGFI_USEFILEATTRIBUTES);
    if (g_images) {
        TreeView_SetImageList(g_tree, g_images, TVSIL_NORMAL);
        g_iconClosed = SysIconIndex(L"folder", FILE_ATTRIBUTE_DIRECTORY, FALSE);
        g_iconOpen = SysIconIndex(L"folder", FILE_ATTRIBUTE_DIRECTORY, TRUE);
    }

    TreeSubclassProcInit();
}

void TreeDestroy(void)
{
    if (g_font) {
        DeleteObject(g_font);
        g_font = NULL;
    }
    /* g_images belongs to the system (SHGetFileInfo): do not destroy it. */
}
