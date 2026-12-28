#ifndef CODIN_RESOURCE_H
#define CODIN_RESOURCE_H

/* Icons / menus / dialogs */
#define IDI_APP_ICON    101
#define IDR_MENU        102
#define IDR_ACCEL       103
#define IDD_FIND        104
#define IDD_GOTO        105
#define IDD_TAB         106

/* Controls */
#define IDC_STATUS      900
#define IDC_GUTTER      901
#define IDC_TREE        902
#define IDC_SPLITTER    903
#define IDC_TABS        904

#define IDC_FIND_TEXT    1001
#define IDC_FIND_REPLACE 1002
#define IDC_FIND_CASE    1003
#define IDC_FIND_WORD    1004
#define IDC_FIND_REPL    1005
#define IDC_FIND_ALL     1006
#define IDC_FIND_WRAP    1007

#define IDC_GOTO_LINE    1010
#define IDC_GOTO_HINT    1011

#define IDC_TAB_EDIT     1020
#define IDC_TAB_SPIN     1021

/* Commands */
#define ID_FILE_NEW         40001
#define ID_FILE_OPEN        40002
#define ID_FILE_SAVE        40003
#define ID_FILE_SAVEAS      40004
#define ID_FILE_EXIT        40005
#define ID_FILE_OPENFOLDER  40006
#define ID_FILE_CLOSETAB    40007

#define ID_EDIT_UNDO        40010
#define ID_EDIT_REDO        40011
#define ID_EDIT_CUT         40012
#define ID_EDIT_COPY        40013
#define ID_EDIT_PASTE       40014
#define ID_EDIT_DELETE      40015
#define ID_EDIT_SELECTALL   40016

#define ID_SEARCH_FIND      40020
#define ID_SEARCH_REPLACE   40021
#define ID_SEARCH_NEXT      40022
#define ID_SEARCH_GOTO      40023

#define ID_VIEW_LINENUM     40030
#define ID_VIEW_AUTOINDENT  40031
#define ID_VIEW_TAB         40032
#define ID_VIEW_FONT        40033
#define ID_VIEW_TREE        40034
#define ID_VIEW_TREE_REFRESH 40035
#define ID_VIEW_SYNTAX      40036
#define ID_VIEW_NEXT_TAB    40037
#define ID_VIEW_PREV_TAB    40038

#define ID_HELP_ABOUT       40040

/* Syntax selection: ID_LANG_PLAIN + LangId (order matches the LangId enum) */
#define ID_LANG_AUTO        40200
#define ID_LANG_PLAIN       40201
#define ID_LANG_C           40202
#define ID_LANG_CPP         40203
#define ID_LANG_CS          40204
#define ID_LANG_JAVA        40205
#define ID_LANG_D           40206
#define ID_LANG_JS          40207
#define ID_LANG_GO          40208
#define ID_LANG_RUST        40209
#define ID_LANG_PYTHON      40210
#define ID_LANG_JSON        40211
#define ID_LANG_XML         40212
#define ID_LANG_LUA         40213
#define ID_LANG_INI         40214
#define ID_LANG_BASH        40215
#define ID_LANG_PHP         40216
#define ID_LANG_RUBY        40217
#define ID_LANG_SQL         40218
#define ID_LANG_POWERSHELL  40219
#define ID_LANG_YAML        40220
#define ID_LANG_CSS         40221
#define ID_LANG_MARKDOWN    40222
#define ID_LANG_R           40223
#define ID_LANG_SWIFT       40224
#define ID_LANG_KOTLIN      40225
#define ID_LANG_PERL        40226
#define ID_LANG_MAKEFILE    40227
#define ID_LANG_DOCKERFILE  40228
#define ID_LANG_BATCH       40229
#define ID_LANG_VB          40230
#define ID_LANG_PASCAL      40231
#define ID_LANG_FORTRAN     40232
#define ID_LANG_ADA         40233
#define ID_LANG_HASKELL     40234
#define ID_LANG_ERLANG      40235
#define ID_LANG_ELIXIR      40236
#define ID_LANG_CLOJURE     40237
#define ID_LANG_SCALA       40238
#define ID_LANG_GROOVY      40239
#define ID_LANG_JULIA       40240
#define ID_LANG_MATLAB      40241
#define ID_LANG_LATEX       40242
#define ID_LANG_ASSEMBLY    40243
#define ID_LANG_COBOL       40244

/* Recent files */
#define ID_RECENT_FIRST     40100
#define ID_RECENT_LAST      (ID_RECENT_FIRST + 9)
#define ID_RECENT_CLEAR     40110
#define ID_RECENT_EMPTY     40111

#endif
