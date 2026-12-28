#ifndef CODIN_CONFIG_H
#define CODIN_CONFIG_H

#include <windows.h>

/* Tiny key=value configuration file (UTF-8). Keeps values in memory. */
void CfgInit(const wchar_t *path);
const wchar_t *CfgGet(const wchar_t *key, const wchar_t *def);
void CfgSet(const wchar_t *key, const wchar_t *value);
void CfgSave(void);

#endif
