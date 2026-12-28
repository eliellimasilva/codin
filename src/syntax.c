#include <windows.h>
#include <richedit.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "syntax.h"

/* ------------------------------------------------------------------ */
/* Colors (light theme, close to the classic native look)             */
/* ------------------------------------------------------------------ */
#define C_TEXT     RGB(0x1E, 0x1E, 0x1E)
#define C_COMMENT  RGB(0x00, 0x80, 0x00)
#define C_STRING   RGB(0xA3, 0x15, 0x15)
#define C_NUMBER   RGB(0x09, 0x86, 0x58)
#define C_KEYWORD  RGB(0x00, 0x00, 0xC0)
#define C_PREPROC  RGB(0x80, 0x80, 0x00)
#define C_TAG      RGB(0x80, 0x00, 0x00)

#define MAX_HIGHLIGHT_CHARS 400000

/* ------------------------------------------------------------------ */
/* Keyword tables                                                      */
/* ------------------------------------------------------------------ */
static const wchar_t * const kwC[] = {
    L"auto", L"break", L"case", L"char", L"const", L"continue", L"default", L"do",
    L"double", L"else", L"enum", L"extern", L"float", L"for", L"goto", L"if",
    L"inline", L"int", L"long", L"register", L"restrict", L"return", L"short",
    L"signed", L"sizeof", L"static", L"struct", L"switch", L"typedef", L"union",
    L"unsigned", L"void", L"volatile", L"while", L"_Bool", L"bool", L"true",
    L"false", L"NULL", L"size_t"
};

static const wchar_t * const kwCpp[] = {
    L"auto", L"break", L"case", L"char", L"const", L"continue", L"default", L"do",
    L"double", L"else", L"enum", L"extern", L"float", L"for", L"goto", L"if",
    L"inline", L"int", L"long", L"register", L"restrict", L"return", L"short",
    L"signed", L"sizeof", L"static", L"struct", L"switch", L"typedef", L"union",
    L"unsigned", L"void", L"volatile", L"while", L"bool", L"true", L"false", L"nullptr",
    L"alignas", L"alignof", L"and", L"and_eq", L"asm", L"bitand", L"bitor", L"catch",
    L"class", L"compl", L"concept", L"const_cast", L"constexpr", L"consteval",
    L"constinit", L"decltype", L"delete", L"dynamic_cast", L"explicit", L"export",
    L"friend", L"mutable", L"namespace", L"new", L"noexcept", L"not", L"not_eq",
    L"operator", L"or", L"or_eq", L"private", L"protected", L"public",
    L"reinterpret_cast", L"requires", L"static_assert", L"static_cast", L"template",
    L"this", L"thread_local", L"throw", L"try", L"typeid", L"typename", L"using",
    L"virtual", L"wchar_t", L"xor", L"xor_eq", L"co_await", L"co_return", L"co_yield",
    L"char8_t", L"char16_t", L"char32_t", L"override", L"final", L"NULL", L"size_t"
};

static const wchar_t * const kwCs[] = {
    L"abstract", L"as", L"base", L"bool", L"break", L"byte", L"case", L"catch", L"char",
    L"checked", L"class", L"const", L"continue", L"decimal", L"default", L"delegate",
    L"do", L"double", L"else", L"enum", L"event", L"explicit", L"extern", L"false",
    L"finally", L"fixed", L"float", L"for", L"foreach", L"goto", L"if", L"implicit",
    L"in", L"int", L"interface", L"internal", L"is", L"lock", L"long", L"namespace",
    L"new", L"null", L"object", L"operator", L"out", L"override", L"params", L"private",
    L"protected", L"public", L"readonly", L"ref", L"return", L"sbyte", L"sealed", L"short",
    L"sizeof", L"stackalloc", L"static", L"string", L"struct", L"switch", L"this",
    L"throw", L"true", L"try", L"typeof", L"uint", L"ulong", L"unchecked", L"unsafe",
    L"ushort", L"using", L"var", L"virtual", L"void", L"volatile", L"while", L"async",
    L"await", L"dynamic", L"get", L"set", L"yield", L"partial", L"record", L"init", L"with"
};

static const wchar_t * const kwJava[] = {
    L"abstract", L"assert", L"boolean", L"break", L"byte", L"case", L"catch", L"char",
    L"class", L"const", L"continue", L"default", L"do", L"double", L"else", L"enum",
    L"extends", L"final", L"finally", L"float", L"for", L"goto", L"if", L"implements",
    L"import", L"instanceof", L"int", L"interface", L"long", L"native", L"new",
    L"package", L"private", L"protected", L"public", L"return", L"short", L"static",
    L"strictfp", L"super", L"switch", L"synchronized", L"this", L"throw", L"throws",
    L"transient", L"try", L"void", L"volatile", L"while", L"var", L"record", L"sealed",
    L"permits", L"true", L"false", L"null", L"yield"
};

static const wchar_t * const kwD[] = {
    L"abstract", L"alias", L"align", L"asm", L"assert", L"auto", L"body", L"bool",
    L"break", L"byte", L"case", L"cast", L"catch", L"cdouble", L"cent", L"cfloat",
    L"char", L"class", L"const", L"continue", L"creal", L"dchar", L"debug", L"default",
    L"delegate", L"delete", L"deprecated", L"do", L"double", L"else", L"enum", L"export",
    L"extern", L"false", L"final", L"finally", L"float", L"for", L"foreach",
    L"foreach_reverse", L"function", L"goto", L"idouble", L"if", L"ifloat", L"immutable",
    L"import", L"in", L"inout", L"int", L"interface", L"invariant", L"ireal", L"is",
    L"lazy", L"long", L"macro", L"mixin", L"module", L"new", L"nothrow", L"null", L"out",
    L"override", L"package", L"pragma", L"private", L"protected", L"public", L"pure",
    L"real", L"ref", L"return", L"scope", L"shared", L"short", L"static", L"struct",
    L"super", L"switch", L"synchronized", L"template", L"this", L"throw", L"true",
    L"try", L"typeid", L"typeof", L"ubyte", L"ucent", L"uint", L"ulong", L"union",
    L"unittest", L"ushort", L"version", L"void", L"wchar_t", L"while", L"with",
    L"__gshared", L"__traits"
};

static const wchar_t * const kwJs[] = {
    L"break", L"case", L"catch", L"class", L"const", L"continue", L"debugger", L"default",
    L"delete", L"do", L"else", L"export", L"extends", L"finally", L"for", L"function",
    L"if", L"import", L"in", L"instanceof", L"let", L"new", L"return", L"static", L"super",
    L"switch", L"this", L"throw", L"try", L"typeof", L"var", L"void", L"while", L"with",
    L"yield", L"async", L"await", L"true", L"false", L"null", L"undefined", L"of",
    L"interface", L"type", L"enum", L"implements", L"private", L"protected", L"public",
    L"readonly", L"declare", L"namespace", L"abstract", L"any", L"boolean", L"number",
    L"string", L"symbol", L"never", L"unknown", L"keyof", L"infer", L"is", L"as",
    L"from", L"get", L"set", L"constructor", L"require", L"module"
};

static const wchar_t * const kwGo[] = {
    L"break", L"case", L"chan", L"const", L"continue", L"default", L"defer", L"else",
    L"fallthrough", L"for", L"func", L"go", L"goto", L"if", L"import", L"interface",
    L"map", L"package", L"range", L"return", L"select", L"struct", L"switch", L"type",
    L"var", L"true", L"false", L"nil", L"iota"
};

static const wchar_t * const kwRust[] = {
    L"as", L"async", L"await", L"break", L"const", L"continue", L"crate", L"dyn", L"else",
    L"enum", L"extern", L"false", L"fn", L"for", L"if", L"impl", L"in", L"let", L"loop",
    L"match", L"mod", L"move", L"mut", L"pub", L"ref", L"return", L"self", L"Self",
    L"static", L"struct", L"super", L"trait", L"true", L"type", L"unsafe", L"use",
    L"where", L"while", L"abstract", L"become", L"box", L"do", L"final", L"macro",
    L"override", L"priv", L"typeof", L"unsized", L"virtual", L"yield", L"try", L"union"
};

static const wchar_t * const kwPy[] = {
    L"False", L"None", L"True", L"and", L"as", L"assert", L"async", L"await", L"break",
    L"class", L"continue", L"def", L"del", L"elif", L"else", L"except", L"finally",
    L"for", L"from", L"global", L"if", L"import", L"in", L"is", L"lambda", L"nonlocal",
    L"not", L"or", L"pass", L"raise", L"return", L"try", L"while", L"with", L"yield",
    L"match", L"case", L"self"
};

static const wchar_t * const kwJson[] = { L"true", L"false", L"null" };

static const wchar_t * const kwLua[] = {
    L"and", L"break", L"do", L"else", L"elseif", L"end", L"false", L"for", L"function",
    L"goto", L"if", L"in", L"local", L"nil", L"not", L"or", L"repeat", L"return",
    L"then", L"true", L"until", L"while"
};

static const wchar_t * const kwBash[] = {
    L"if", L"then", L"else", L"elif", L"fi", L"for", L"while", L"do", L"done", L"case",
    L"esac", L"in", L"function", L"select", L"until", L"time", L"local", L"export",
    L"readonly", L"declare", L"typeset", L"return", L"exit", L"break", L"continue",
    L"shift", L"source", L"alias", L"unset", L"set", L"eval", L"exec", L"trap"
};

static const wchar_t * const kwPhp[] = {
    L"abstract", L"and", L"array", L"as", L"break", L"callable", L"case", L"catch", L"class",
    L"clone", L"const", L"continue", L"declare", L"default", L"do", L"echo", L"else", L"elseif",
    L"empty", L"enddeclare", L"endfor", L"endforeach", L"endif", L"endswitch", L"endwhile",
    L"extends", L"final", L"finally", L"fn", L"for", L"foreach", L"function", L"global", L"goto",
    L"if", L"implements", L"include", L"include_once", L"instanceof", L"insteadof", L"interface",
    L"isset", L"list", L"match", L"namespace", L"new", L"or", L"print", L"private", L"protected",
    L"public", L"readonly", L"require", L"require_once", L"return", L"static", L"switch", L"throw",
    L"trait", L"try", L"unset", L"use", L"var", L"while", L"xor", L"yield", L"true", L"false", L"null"
};

static const wchar_t * const kwRuby[] = {
    L"alias", L"and", L"begin", L"break", L"case", L"class", L"def", L"defined?", L"do", L"else",
    L"elsif", L"end", L"ensure", L"false", L"for", L"if", L"in", L"module", L"next", L"nil",
    L"not", L"or", L"redo", L"rescue", L"retry", L"return", L"self", L"super", L"then", L"true",
    L"undef", L"unless", L"until", L"when", L"while", L"yield"
};

static const wchar_t * const kwSql[] = {
    L"select", L"from", L"where", L"insert", L"into", L"values", L"update", L"set", L"delete",
    L"create", L"table", L"drop", L"alter", L"index", L"view", L"join", L"inner", L"left",
    L"right", L"full", L"outer", L"on", L"group", L"by", L"order", L"having", L"limit", L"offset",
    L"union", L"all", L"distinct", L"as", L"and", L"or", L"not", L"null", L"is", L"in", L"between",
    L"like", L"exists", L"case", L"when", L"then", L"else", L"end", L"primary", L"key", L"foreign",
    L"references", L"constraint", L"default", L"auto_increment", L"count", L"sum", L"avg", L"min",
    L"max", L"cast", L"coalesce", L"with", L"recursive", L"transaction", L"commit", L"rollback"
};

static const wchar_t * const kwPowerShell[] = {
    L"function", L"param", L"begin", L"process", L"end", L"if", L"elseif", L"else", L"switch",
    L"foreach", L"for", L"while", L"do", L"until", L"break", L"continue", L"return", L"exit",
    L"trap", L"throw", L"try", L"catch", L"finally", L"class", L"enum", L"filter", L"in",
    L"true", L"false", L"null", L"$true", L"$false", L"$null"
};

static const wchar_t * const kwYaml[] = { L"true", L"false", L"null", L"yes", L"no", L"on", L"off" };

static const wchar_t * const kwCss[] = { L"important" };

static const wchar_t * const kwR[] = {
    L"if", L"else", L"for", L"while", L"repeat", L"in", L"next", L"break", L"function", L"return",
    L"TRUE", L"FALSE", L"NULL", L"NA", L"Inf", L"NaN"
};

static const wchar_t * const kwSwift[] = {
    L"associatedtype", L"class", L"deinit", L"enum", L"extension", L"fileprivate", L"func",
    L"import", L"init", L"inout", L"internal", L"let", L"open", L"operator", L"private", L"protocol",
    L"public", L"static", L"struct", L"subscript", L"typealias", L"var", L"break", L"case", L"continue",
    L"default", L"defer", L"do", L"else", L"fallthrough", L"for", L"guard", L"if", L"in", L"repeat",
    L"return", L"switch", L"where", L"while", L"as", L"catch", L"false", L"is", L"nil", L"rethrows",
    L"super", L"self", L"throw", L"throws", L"true", L"try", L"Any", L"Self"
};

static const wchar_t * const kwKotlin[] = {
    L"as", L"break", L"class", L"continue", L"do", L"else", L"false", L"for", L"fun", L"if",
    L"in", L"interface", L"is", L"null", L"object", L"package", L"return", L"super", L"this",
    L"throw", L"true", L"try", L"typealias", L"typeof", L"val", L"var", L"when", L"while", L"by",
    L"catch", L"constructor", L"delegate", L"dynamic", L"field", L"file", L"finally", L"get", L"import",
    L"init", L"param", L"property", L"receiver", L"set", L"setparam", L"where", L"actual", L"abstract",
    L"annotation", L"companion", L"const", L"crossinline", L"data", L"enum", L"expect", L"external",
    L"final", L"infix", L"inline", L"inner", L"internal", L"lateinit", L"noinline", L"open", L"operator",
    L"out", L"override", L"private", L"protected", L"public", L"reified", L"sealed", L"suspend",
    L"tailrec", L"vararg"
};

static const wchar_t * const kwPerl[] = {
    L"if", L"elsif", L"else", L"unless", L"while", L"until", L"for", L"foreach", L"do", L"my", L"our",
    L"local", L"sub", L"return", L"last", L"next", L"redo", L"goto", L"package", L"use", L"require",
    L"BEGIN", L"END", L"print", L"say", L"undef", L"defined", L"exists", L"true", L"false"
};

static const wchar_t * const kwMakefile[] = {
    L"include", L"ifeq", L"ifneq", L"ifdef", L"ifndef", L"else", L"endif"
};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    const wchar_t * const *kw;
    int kwCount;
    BOOL ci;            /* keywords case-insensitive */
    BOOL slashSlash;    /* // line comment */
    BOOL hashComment;   /* # line comment (not at line start when preproc) */
    BOOL dashComment;   /* -- line comment */
    BOOL semiComment;   /* ; line comment */
    BOOL block;         /* slash-star block comment */
    BOOL preproc;       /* # directive at line start */
    BOOL tripleQuote;   /* Python triple quotes */
    BOOL backtick;      /* `raw` strings */
    BOOL xml;           /* XML/HTML style */
} LangDef;

static const LangDef LANGDEFS[LANG_COUNT] = {
    [LANG_PLAIN]  = { NULL, 0, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_C]      = { kwC, COUNT(kwC), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, TRUE, FALSE, FALSE, FALSE },
    [LANG_CPP]    = { kwCpp, COUNT(kwCpp), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, TRUE, FALSE, FALSE, FALSE },
    [LANG_CS]     = { kwCs, COUNT(kwCs), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, TRUE, FALSE, FALSE, FALSE },
    [LANG_JAVA]   = { kwJava, COUNT(kwJava), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE },
    [LANG_D]      = { kwD, COUNT(kwD), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, TRUE, FALSE, TRUE, FALSE },
    [LANG_JS]     = { kwJs, COUNT(kwJs), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, TRUE, FALSE },
    [LANG_GO]     = { kwGo, COUNT(kwGo), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, TRUE, FALSE },
    [LANG_RUST]   = { kwRust, COUNT(kwRust), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE },
    [LANG_PYTHON] = { kwPy, COUNT(kwPy), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE },
    [LANG_JSON]   = { kwJson, COUNT(kwJson), FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_XML]    = { NULL, 0, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, TRUE },
    [LANG_LUA]    = { kwLua, COUNT(kwLua), FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_INI]    = { NULL, 0, FALSE, FALSE, TRUE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_BASH]   = { kwBash, COUNT(kwBash), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_PHP]    = { kwPhp, COUNT(kwPhp), FALSE, TRUE, TRUE, FALSE, FALSE, TRUE, TRUE, FALSE, FALSE, FALSE },
    [LANG_RUBY]   = { kwRuby, COUNT(kwRuby), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE },
    [LANG_SQL]    = { kwSql, COUNT(kwSql), TRUE, FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_POWERSHELL] = { kwPowerShell, COUNT(kwPowerShell), TRUE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_YAML]   = { kwYaml, COUNT(kwYaml), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_CSS]    = { kwCss, COUNT(kwCss), FALSE, FALSE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE },
    [LANG_MARKDOWN] = { NULL, 0, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_R]      = { kwR, COUNT(kwR), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_SWIFT]  = { kwSwift, COUNT(kwSwift), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, TRUE, FALSE, FALSE, FALSE },
    [LANG_KOTLIN] = { kwKotlin, COUNT(kwKotlin), FALSE, TRUE, FALSE, FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE },
    [LANG_PERL]   = { kwPerl, COUNT(kwPerl), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
    [LANG_MAKEFILE] = { kwMakefile, COUNT(kwMakefile), FALSE, FALSE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
};

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */
static BOOL IsNewline(wchar_t c) { return c == L'\r' || c == L'\n'; }
static BOOL IsSpace(wchar_t c)   { return c == L' ' || c == L'\t'; }
static BOOL IsDigit(wchar_t c)   { return c >= L'0' && c <= L'9'; }
static BOOL IsIdStart(wchar_t c)
{
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'_' || c >= 0x80;
}
static BOOL IsIdPart(wchar_t c) { return IsIdStart(c) || IsDigit(c) || c == L'$'; }

static LONG LineEnd(const wchar_t *b, LONG n, LONG i)
{
    while (i < n && !IsNewline(b[i])) i++;
    return i;
}

static LONG ScanString(const wchar_t *b, LONG n, LONG i, wchar_t q, BOOL backslashEscapes)
{
    LONG j = i + 1;
    while (j < n) {
        wchar_t c = b[j];
        if (backslashEscapes && c == L'\\' && j + 1 < n) { j += 2; continue; }
        if (c == q) return j + 1;
        if (IsNewline(c)) return j;
        j++;
    }
    return j;
}

static LONG ScanTriple(const wchar_t *b, LONG n, LONG i, wchar_t q)
{
    LONG j = i + 3;
    while (j < n) {
        if (b[j] == L'\\' && j + 1 < n) { j += 2; continue; }
        if (b[j] == q && j + 2 < n && b[j + 1] == q && b[j + 2] == q) return j + 3;
        j++;
    }
    return n;
}

static BOOL IsKeyword(const LangDef *ld, const wchar_t *s, LONG len)
{
    if (!ld->kw) return FALSE;
    for (int i = 0; i < ld->kwCount; i++) {
        const wchar_t *k = ld->kw[i];
        if ((LONG)wcslen(k) != len) continue;
        if (ld->ci ? (_wcsnicmp(k, s, (size_t)len) == 0) : (wcsncmp(k, s, (size_t)len) == 0))
            return TRUE;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Run list                                                            */
/* ------------------------------------------------------------------ */
typedef struct { LONG start, end; COLORREF color; } Run;
typedef struct { Run *items; int count, cap; } RunList;

static BOOL AddRun(RunList *rl, LONG s, LONG e, COLORREF c)
{
    if (e <= s) return TRUE;
    if (rl->count == rl->cap) {
        int ncap = rl->cap ? rl->cap * 2 : 256;
        Run *ni = (Run *)realloc(rl->items, (size_t)ncap * sizeof(Run));
        if (!ni) return FALSE;
        rl->items = ni;
        rl->cap = ncap;
    }
    rl->items[rl->count].start = s;
    rl->items[rl->count].end = e;
    rl->items[rl->count].color = c;
    rl->count++;
    return TRUE;
}

static void TokenizeXml(const wchar_t *b, LONG n, RunList *rl)
{
    LONG i = 0;
    while (i < n) {
        if (b[i] != L'<') { i++; continue; }

        /* <!-- comment --> */
        if (i + 3 < n && b[i + 1] == L'!' && b[i + 2] == L'-' && b[i + 3] == L'-') {
            LONG j = i + 4;
            while (j + 2 < n && !(b[j] == L'-' && b[j + 1] == L'-' && b[j + 2] == L'>')) j++;
            LONG e = (j + 2 < n) ? j + 3 : n;
            if (!AddRun(rl, i, e, C_COMMENT)) return;
            i = e;
            continue;
        }

        LONG j = i + 1;
        if (j < n && b[j] == L'/') j++;
        if (!AddRun(rl, i, j, C_TAG)) return; /* "<" or "</" */

        while (j < n && !IsNewline(b[j])) {
            wchar_t c = b[j];
            if (IsSpace(c)) { j++; continue; }
            if (c == L'>') { if (!AddRun(rl, j, j + 1, C_TAG)) return; j++; break; }
            if (c == L'"' || c == L'\'') {
                LONG e = ScanString(b, n, j, c, FALSE);
                if (!AddRun(rl, j, e, C_STRING)) return;
                j = e;
                continue;
            }
            if (IsIdStart(c) || c == L':' || c == L'-' || c == L'@') {
                LONG s = j;
                j++;
                while (j < n && (IsIdPart(b[j]) || b[j] == L'-' || b[j] == L':' || b[j] == L'.')) j++;
                if (!AddRun(rl, s, j, C_TAG)) return;
                continue;
            }
            if (IsDigit(c)) {
                LONG s = j;
                j++;
                while (j < n && (IsDigit(b[j]) || b[j] == L'.')) j++;
                if (!AddRun(rl, s, j, C_NUMBER)) return;
                continue;
            }
            j++;
        }
        i = j;
    }
}

static void ApplyRuns(HWND hEdit, const RunList *rl, LONG n)
{
    CHARRANGE oldSel;
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&oldSel);
    SendMessageW(hEdit, WM_SETREDRAW, FALSE, 0);
    SendMessageW(hEdit, EM_HIDESELECTION, TRUE, 0);

    CHARFORMAT2W cf;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;

    CHARRANGE all = { 0, n };
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&all);
    cf.crTextColor = C_TEXT;
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

    for (int i = 0; i < rl->count; i++) {
        CHARRANGE r = { rl->items[i].start, rl->items[i].end };
        SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&r);
        cf.crTextColor = rl->items[i].color;
        SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    }

    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&oldSel);
    SendMessageW(hEdit, EM_HIDESELECTION, FALSE, 0);
    SendMessageW(hEdit, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hEdit, NULL, FALSE);
}

/* ------------------------------------------------------------------ */
/* Public                                                              */
/* ------------------------------------------------------------------ */
LangId SyntaxLangForPath(const wchar_t *path)
{
    if (!path || !path[0]) return LANG_PLAIN;
    const wchar_t *slash = wcsrchr(path, L'\\');
    const wchar_t *base = slash ? slash + 1 : path;
    if (_wcsicmp(base, L"Makefile") == 0 || _wcsicmp(base, L"makefile") == 0) return LANG_MAKEFILE;
    const wchar_t *dot = wcsrchr(path, L'.');
    if (!dot) return LANG_PLAIN;
    dot++;
    static const struct { const wchar_t *ext; LangId lang; } map[] = {
        { L"c", LANG_C }, { L"h", LANG_C },
        { L"cpp", LANG_CPP }, { L"cc", LANG_CPP }, { L"cxx", LANG_CPP }, { L"hpp", LANG_CPP }, { L"hh", LANG_CPP },
        { L"cs", LANG_CS },
        { L"java", LANG_JAVA },
        { L"d", LANG_D }, { L"di", LANG_D },
        { L"js", LANG_JS }, { L"jsx", LANG_JS }, { L"mjs", LANG_JS }, { L"ts", LANG_JS }, { L"tsx", LANG_JS },
        { L"go", LANG_GO },
        { L"rs", LANG_RUST },
        { L"py", LANG_PYTHON }, { L"pyw", LANG_PYTHON },
        { L"json", LANG_JSON },
        { L"xml", LANG_XML }, { L"html", LANG_XML }, { L"htm", LANG_XML }, { L"xaml", LANG_XML },
        { L"svg", LANG_XML }, { L"rc", LANG_XML }, { L"csproj", LANG_XML }, { L"props", LANG_XML },
        { L"lua", LANG_LUA },
        { L"ini", LANG_INI }, { L"cfg", LANG_INI }, { L"conf", LANG_INI }, { L"toml", LANG_INI },
        { L"sh", LANG_BASH }, { L"bash", LANG_BASH },
        { L"php", LANG_PHP }, { L"phtml", LANG_PHP },
        { L"rb", LANG_RUBY },
        { L"sql", LANG_SQL },
        { L"ps1", LANG_POWERSHELL }, { L"psm1", LANG_POWERSHELL },
        { L"yaml", LANG_YAML }, { L"yml", LANG_YAML },
        { L"css", LANG_CSS },
        { L"md", LANG_MARKDOWN }, { L"markdown", LANG_MARKDOWN },
        { L"r", LANG_R },
        { L"swift", LANG_SWIFT },
        { L"kt", LANG_KOTLIN }, { L"kts", LANG_KOTLIN },
        { L"pl", LANG_PERL }, { L"pm", LANG_PERL },
    };
    for (int i = 0; i < COUNT(map); i++)
        if (_wcsicmp(dot, map[i].ext) == 0) return map[i].lang;
    return LANG_PLAIN;
}

const wchar_t *SyntaxLangName(LangId lang)
{
    static const wchar_t * const names[LANG_COUNT] = {
        [LANG_PLAIN]  = L"Texto",
        [LANG_C]      = L"C",
        [LANG_CPP]    = L"C++",
        [LANG_CS]     = L"C#",
        [LANG_JAVA]   = L"Java",
        [LANG_D]      = L"D",
        [LANG_JS]     = L"JavaScript",
        [LANG_GO]     = L"Go",
        [LANG_RUST]   = L"Rust",
        [LANG_PYTHON] = L"Python",
        [LANG_JSON]   = L"JSON",
        [LANG_XML]    = L"XML/HTML",
        [LANG_LUA]    = L"Lua",
        [LANG_INI]    = L"INI",
        [LANG_BASH]   = L"Bash",
        [LANG_PHP]    = L"PHP",
        [LANG_RUBY]   = L"Ruby",
        [LANG_SQL]    = L"SQL",
        [LANG_POWERSHELL] = L"PowerShell",
        [LANG_YAML]   = L"YAML",
        [LANG_CSS]    = L"CSS",
        [LANG_MARKDOWN] = L"Markdown",
        [LANG_R]      = L"R",
        [LANG_SWIFT]  = L"Swift",
        [LANG_KOTLIN] = L"Kotlin",
        [LANG_PERL]   = L"Perl",
        [LANG_MAKEFILE] = L"Makefile",
    };
    if ((int)lang < 0 || lang >= LANG_COUNT) return L"Texto";
    return names[lang];
}

void SyntaxHighlight(HWND hEdit, LangId lang)
{
    if (lang <= LANG_PLAIN || lang >= LANG_COUNT) return;
    const LangDef *ld = &LANGDEFS[lang];

    GETTEXTLENGTHEX gtl;
    gtl.flags = GTL_NUMCHARS | GTL_PRECISE;
    gtl.codepage = 1200;
    LONG cap = (LONG)SendMessageW(hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    if (cap <= 0 || cap > MAX_HIGHLIGHT_CHARS) return;

    wchar_t *b = (wchar_t *)calloc((size_t)cap + 2, sizeof(wchar_t));
    if (!b) return;

    GETTEXTEX gt;
    memset(&gt, 0, sizeof(gt));
    gt.cb = (DWORD)((size_t)(cap + 2) * sizeof(wchar_t));
    gt.flags = GT_DEFAULT;
    gt.codepage = 1200;
    SendMessageW(hEdit, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)b);
    LONG n = (LONG)wcslen(b);
    if (n <= 0) { free(b); return; }

    RunList rl;
    memset(&rl, 0, sizeof(rl));

    if (ld->xml) {
        TokenizeXml(b, n, &rl);
    } else {
        BOOL lineStart = TRUE;
        LONG i = 0;
        while (i < n) {
            wchar_t c = b[i];

            if (IsNewline(c)) { i++; lineStart = TRUE; continue; }
            if (IsSpace(c)) { i++; continue; }

            /* preprocessor directive */
            if (ld->preproc && lineStart && c == L'#') {
                LONG e = LineEnd(b, n, i);
                if (!AddRun(&rl, i, e, C_PREPROC)) goto done;
                i = e;
                lineStart = FALSE;
                continue;
            }

            /* block comment */
            if (ld->block && c == L'/' && i + 1 < n && b[i + 1] == L'*') {
                LONG j = i + 2;
                while (j + 1 < n && !(b[j] == L'*' && b[j + 1] == L'/')) j++;
                LONG e = (j + 1 < n) ? j + 2 : n;
                if (!AddRun(&rl, i, e, C_COMMENT)) goto done;
                i = e;
                lineStart = FALSE;
                continue;
            }

            /* line comments */
            if ((ld->slashSlash && c == L'/' && i + 1 < n && b[i + 1] == L'/') ||
                (ld->dashComment && c == L'-' && i + 1 < n && b[i + 1] == L'-') ||
                (ld->hashComment && c == L'#') ||
                (ld->semiComment && c == L';')) {
                LONG e = LineEnd(b, n, i);
                if (!AddRun(&rl, i, e, C_COMMENT)) goto done;
                i = e;
                lineStart = FALSE;
                continue;
            }

            /* Python triple quotes */
            if (ld->tripleQuote && (c == L'"' || c == L'\'')) {
                wchar_t q = c;
                if (i + 2 < n && b[i + 1] == q && b[i + 2] == q) {
                    LONG e = ScanTriple(b, n, i, q);
                    if (!AddRun(&rl, i, e, C_STRING)) goto done;
                    i = e;
                    lineStart = FALSE;
                    continue;
                }
            }

            /* strings */
            if (c == L'"' || c == L'\'' || (ld->backtick && c == L'`')) {
                BOOL raw = (c == L'`');
                LONG e = ScanString(b, n, i, c, !raw);
                if (!AddRun(&rl, i, e, C_STRING)) goto done;
                i = e;
                lineStart = FALSE;
                continue;
            }

            /* numbers */
            if (IsDigit(c)) {
                LONG j = i + 1;
                while (j < n) {
                    wchar_t d = b[j];
                    if (IsIdPart(d) || d == L'.') { j++; continue; }
                    if ((d == L'+' || d == L'-') && j > i) {
                        wchar_t p = b[j - 1];
                        if (p == L'e' || p == L'E' || p == L'p' || p == L'P') { j++; continue; }
                    }
                    break;
                }
                if (!AddRun(&rl, i, j, C_NUMBER)) goto done;
                i = j;
                lineStart = FALSE;
                continue;
            }

            /* identifiers and keywords */
            if (IsIdStart(c)) {
                LONG j = i + 1;
                while (j < n && IsIdPart(b[j])) j++;
                if (IsKeyword(ld, b + i, j - i)) {
                    if (!AddRun(&rl, i, j, C_KEYWORD)) goto done;
                }
                i = j;
                lineStart = FALSE;
                continue;
            }

            i++;
            lineStart = FALSE;
        }
    }

done:
    ApplyRuns(hEdit, &rl, n);
    free(rl.items);
    free(b);
}
