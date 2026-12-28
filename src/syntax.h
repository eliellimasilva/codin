#ifndef CODIN_SYNTAX_H
#define CODIN_SYNTAX_H

#include <windows.h>

typedef enum {
    LANG_PLAIN = 0,
    LANG_C,
    LANG_CPP,
    LANG_CS,
    LANG_JAVA,
    LANG_D,
    LANG_JS,
    LANG_GO,
    LANG_RUST,
    LANG_PYTHON,
    LANG_JSON,
    LANG_XML,
    LANG_LUA,
    LANG_INI,
    LANG_BASH,
    LANG_PHP,
    LANG_RUBY,
    LANG_SQL,
    LANG_POWERSHELL,
    LANG_YAML,
    LANG_CSS,
    LANG_MARKDOWN,
    LANG_R,
    LANG_SWIFT,
    LANG_KOTLIN,
    LANG_PERL,
    LANG_MAKEFILE,
    LANG_DOCKERFILE,
    LANG_BATCH,
    LANG_VB,
    LANG_PASCAL,
    LANG_FORTRAN,
    LANG_ADA,
    LANG_HASKELL,
    LANG_ERLANG,
    LANG_ELIXIR,
    LANG_CLOJURE,
    LANG_SCALA,
    LANG_GROOVY,
    LANG_JULIA,
    LANG_MATLAB,
    LANG_LATEX,
    LANG_ASSEMBLY,
    LANG_COBOL,
    LANG_COUNT
} LangId;

/* "Automatic" syntax: choose the language from the file extension. */
#define LANG_AUTO ((LangId)-1)

LangId SyntaxLangForPath(const wchar_t *path);
const wchar_t *SyntaxLangName(LangId lang);

/* Applies syntax colors to the RichEdit control. The caller must set the
   modified flag back if it needs to preserve it. */
void SyntaxHighlight(HWND hEdit, LangId lang);

#endif
