# Codin

Native, portable code editor for Windows, written in C with the Win32 API.
Inspired by the classic DCode: a single `.exe`, no install, with a native Windows interface.

## Features

- Single executable (`Codin.exe`), no installer and no external dependencies (only `Msftedit.dll` from Windows).
- Portable config in `codin.ini`, created next to the executable.
- Tabs at the top of the editor: several files open at once, each with its own undo history, selection and state.
  Click a tab to switch, the x to close, the + to open a new tab. Use Ctrl+W, Ctrl+Tab and Ctrl+Shift+Tab.
  A tab shows a `*` when the file has unsaved changes.
- Syntax highlighting for C, C++, C#, Java, D, JavaScript/TypeScript, Go, Rust, Python, JSON, XML/HTML, Lua, INI/TOML, Bash, PHP, Ruby, SQL, PowerShell, YAML, CSS, Markdown, R, Swift, Kotlin, Perl, Makefile, Dockerfile, Batch, VB, Pascal, Fortran, Ada, Haskell, Erlang, Elixir, Clojure, Scala, Groovy, Julia, MATLAB, LaTeX, Assembly and COBOL.
- Per-tab syntax choice under View > Syntax: pick the language (or Auto by extension) before saving the file.
  The current language shows in the status bar.
- Line numbers with the current line highlighted.
- Native file tree in the left panel, with square +/- buttons, dotted lines and system icons.
  Folders load on expand; click a file to open; double-click or Enter expands folders and opens files.
  The panel is resizable (drag the divider), can be hidden and refreshed with F5.
- Open a folder in the tree via File > Open folder... (or by dragging a folder onto the window).
- Find and replace (match case, whole word, wrap around).
- Go to line.
- Undo/redo, cut, copy, paste, select all.
- Auto-indent on Enter (increases after `{` or `:`).
- Tab inserts spaces; tab size configurable (1 to 16).
- Configurable font (native font dialog, monospace fonts only).
- Recent files and drag-and-drop files onto the window.
- Opens files from the command line (`Codin.exe file.c`).
- Encoding detection on open: UTF-8 (with or without BOM), UTF-16 LE/BE and ANSI.
- Preserves the file's line ending type (CRLF, LF or CR).

## Shortcuts

| Key | Action |
|---|---|
| Ctrl+N | New |
| Ctrl+O | Open |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save as |
| Ctrl+W | Close current tab |
| Ctrl+Tab / Ctrl+Shift+Tab | Next tab / previous tab |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+X / Ctrl+C / Ctrl+V | Cut / Copy / Paste |
| Ctrl+A | Select all |
| Ctrl+F | Find |
| Ctrl+H | Replace |
| F3 | Find next |
| Ctrl+G | Go to line |
| F5 | Refresh file tree |
| Tab | Insert spaces up to next tab stop |

In the find/replace dialogs: Enter finds next, Esc closes,
Alt+L (Find next), Alt+S (Replace), Alt+T (Replace all) and Alt+F (Close).

## Build

Cross-compile on Linux (MinGW-w64):

```sh
make            # creates build/Codin.exe
make clean
```

On Windows, with MinGW-w64 (gcc and windres) on the PATH:

```bat
build.bat
```

## How it is built

- `src/main.c` – main window, menus, status bar, dialogs, files, search, line-number margin and config.
- `src/tree.c` – file tree panel (native tree view, system icons, resizable divider).
- `src/syntax.c` – syntax highlighting (applies colors to the RichEdit by text ranges).
- `src/config.c` – read and write `codin.ini` in UTF-8.
- `src/app.rc`, `src/resource.h`, `src/app.manifest`, `docs/codin.ico` – menus, shortcuts, dialogs, version, app icon, visual styles (Common Controls 6) and DPI.

## Known limitations

- No regular expression search.
- No split view; at most 24 tabs per window.
- The file tree does not show hidden or system files or folders, ignores folder shortcuts and only refreshes with F5.
- Highlighting applies to the whole document (limited to 400 thousand characters); larger files open without colors.
- ANSI files are converted and saved as UTF-8.
- Fixed light theme; only font and tab size are configurable.
- No monitoring of changes made by another program to the same file.
"