#ifndef CODIN_TREE_H
#define CODIN_TREE_H

#include <windows.h>

/* Sent to the main window when the tree panel needs a new layout. */
#define WM_CODIN_LAYOUT (WM_APP + 10)

/* Implemented in main.c */
BOOL TreeOpenFile(const wchar_t *path);
void AppFocusEditor(void);

/* File tree panel: native tree view + draggable splitter. */
void TreeCreate(HWND parent, HINSTANCE hInst);
void TreeDestroy(void);
void TreeLayout(int x, int y, int w, int h, int splitW);
BOOL TreeSetRoot(const wchar_t *folder);
void TreeRefresh(void);
const wchar_t *TreeGetRoot(void);
BOOL TreeRevealPath(const wchar_t *path);
BOOL TreeNotify(LPARAM lp);
int TreePanelWidth(void);
void TreeSetPanelWidth(int w);

#endif
