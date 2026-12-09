/* Lua lines in Aether's words.
 *
 * A hurried model with Lua habits writes `local`, `function ... end`,
 * `if c then ... end`, `for i, v in ipairs(xs) do`, `#xs`, `~=`, `..`,
 * `tonumber(s)` and `nil`, and counts from 1 (a model tester's Lua series,
 * round 758, 2026-12-07). Each of those stopped the parser with a message
 * about the token, not the line ("missing operator or `=` between `local` and
 * `function`?"), and a model mended one token a round. When the program is
 * plainly Lua -- a line that is only `end`, beside `local`, `then` or `do` --
 * a parse error on a Lua line is told the line as Aether writes it, with
 * Lua's 1-based indexes counted from 0.
 *
 * aetherLuaLineHint(line) gives that hint, or NULL when the program is not
 * Lua or the line is not one this file can write. When three lines or more
 * besides it are still Lua, the hint ends with their count and range and the
 * Aether form of each Lua form they use (restNote): the build stops at one
 * line an error, and the tester's series took a round a line (round 764). */

#include "aether/lua_hints.h"
#include "aether/matlab_hints.h"
#include "aether/fortran_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} LuaBuf;

typedef struct {
    const char *src;
    char shiftFrom[64], shiftTo[64]; /* the first 1-based index moved */
    char shiftName[48];              /* the list it indexes */
    char okName[40];                 /* the Bool a `tonumber` local gives */
    char nilName[40];                /* a `local x = nil` the program tests */
    bool usedOk, usedNilFound;
} LuaCtx;

static void bputn(LuaBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) { b->ok = false; return; }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(LuaBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bputf(LuaBuf *b, const char *fmt, int len, const char *s) {
    char tmp[512];
    int w = snprintf(tmp, sizeof(tmp), fmt, len, s);
    if (w < 0 || (size_t)w >= sizeof(tmp)) { b->ok = false; return; }
    bput(b, tmp);
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r' || (*b)[-1] == ';')) (*b)--;
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncmp(a, w, wl) == 0;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(a, w, wl) == 0 && (a + wl == b || !wordCh(a[wl]));
}

static bool endsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) > wl && strncmp(b - wl, w, wl) == 0 && !wordCh(b[-(long)wl - 1]);
}

/* The start of 1-based line `line`, or NULL. */
static const char *lineAt(const char *src, int line) {
    return hintLineAt(src, line);
}

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

static int indentOf(const char *ls) {
    int n = 0;
    while (ls[n] == ' ' || ls[n] == '\t') n++;
    return n;
}

/* Lua's library calls and its `..` beside a text: no Aether program writes
 * them, so they mark a program still part Lua once its `end`s are mended. */
static bool luaMarkerAt(const char *src, const char *c) {
    static const char *const kMarks[] = {
        "table.insert(", "table.sort(", "table.concat(", "table.remove(", "string.format(", "string.gmatch(",
        "string.sub(", "string.len(", "string.find(", "ipairs(", "pairs(", "tonumber(", "tostring(",
    };
    if (c > src && (wordCh(c[-1]) || c[-1] == '.')) return false;
    for (size_t k = 0; k < sizeof(kMarks) / sizeof(kMarks[0]); k++)
        if (strncmp(c, kMarks[k], strlen(kMarks[k])) == 0) return true;
    return false;
}

/* 2 when the program is plainly Lua (a line that is only `end`, beside
 * `local`, `then` or `do`), 1 when a Lua library call or `..` beside a text
 * marks it, 0 otherwise. */
static int luaLevel(const char *src) {
    int ends = 0, luaish = 0, marks = 0;
    /* MATLAB's `function ... end` and `~=` (matlab_hints.c, a model
     * tester's round 1252): not Lua's */
    if (aetherLooksLikeMatlab(src)) return 0;
    if (aetherLooksLikeFortran(src)) return 0;
    for (const char *ls = src; ls && *ls;) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trim(&a, &b);
        if (spanIs(a, b, "end") || spanIs(a, b, "end)")) ends++;
        if (startsWord(a, b, "local") || endsWord(a, b, "then") || endsWord(a, b, "do")) luaish++;
        /* Elixir's `do` and `end` (elixir_hints.c, a model tester's round 822): a
         * `defmodule`, `def f do`, `case x do`, a `fn x ->` or a branch's `->`, a pipe,
         * `IO.puts(`, `Enum.` or `%{` is not Lua's */
        if (startsWord(a, b, "defmodule") || ((startsWord(a, b, "def") || startsWord(a, b, "defp") ||
                                               startsWord(a, b, "case")) && endsWord(a, b, "do")) ||
            (b - a >= 2 && b[-1] == '>' && b[-2] == '-'))
            return 0;
        for (const char *c = a; c + 2 < b; c++)
            if ((c[0] == '|' && c[1] == '>') || (c[0] == '%' && c[1] == '{') || strncmp(c, "IO.puts(", 8) == 0 ||
                strncmp(c, "Enum.", 5) == 0)
                return 0;
        /* Pascal's `begin`, `end.`, `uses` and `:=` (a walk ahead of a model
         * tester's Pascal series, round 1074, whose `type ... record` was
         * told as Lua): not Lua's */
        if (spanIs(a, b, "begin") || endsWord(a, b, "begin") || spanIs(a, b, "end.") || startsWord(a, b, "uses") ||
            startsWord(a, b, "program"))
            return 0;
        {
            bool q = false;
            for (const char *c = a; c + 1 < b; c++) {
                if (*c == '"' || *c == '\'') q = !q;
                if (!q && c[0] == ':' && c[1] == '=') return 0;
            }
        }
        bool inStr = false;
        for (const char *c = a; c < b && !marks; c++) {
            if (*c == '"') inStr = !inStr;
            if (inStr) continue;
            if (luaMarkerAt(src, c)) marks++;
            /* `"skipped " .. n` and `x ~= y` */
            if ((c[0] == '"' && strncmp(c + 1, " .. ", 4) == 0) || strncmp(c, " .. \"", 5) == 0 ||
                strncmp(c, " ~= ", 4) == 0)
                marks++;
        }
        ls = *le ? le + 1 : NULL;
    }
    return ends >= 1 && luaish >= 1 ? 2 : marks >= 1 ? 1 : 0;
}

static bool looksLikeLua(const char *src) { return luaLevel(src) > 0; }

/* The line number of the `end` that closes the block opened on line `line`
 * (indented `ind`), or 0. */
static int blockEnd(const char *src, int line, int ind) {
    const char *ls = lineAt(src, line + 1);
    for (int l = line + 1; ls; l++) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trim(&a, &b);
        if (indentOf(ls) == ind && spanIs(a, b, "end")) return l;
        if (indentOf(ls) < ind && a < b) return 0;
        ls = *le ? le + 1 : NULL;
    }
    return 0;
}

/* True when the word `w` (length wl) is used on lines from..to. */
static bool usedIn(const char *src, int from, int to, const char *w, size_t wl) {
    const char *ls = lineAt(src, from);
    for (int l = from; ls && l <= to; l++) {
        const char *le = lineEnd(ls);
        for (const char *c = ls; c + wl <= le; c++) {
            if (strncmp(c, w, wl) == 0 && (c == ls || !wordCh(c[-1])) && !wordCh(c[wl]) && c[-1] != '.') return true;
        }
        ls = *le ? le + 1 : NULL;
    }
    return false;
}

/* `local NAME = tonumber(` somewhere, or the line already mended to `let
 * (NAME, ok) = try_parse_int(`: NAME's tests for nil read the Bool, whose
 * name goes to `ok` (40 bytes). */
static bool isTonumberLocal(const char *src, const char *w, size_t wl, char *ok) {
    for (const char *c = strstr(src, "local "); c; c = strstr(c + 1, "local ")) {
        const char *n = c + 6;
        while (*n == ' ') n++;
        if (strncmp(n, w, wl) != 0 || wordCh(n[wl])) continue;
        const char *q = n + wl;
        while (*q == ' ') q++;
        if (*q != '=') continue;
        q++;
        while (*q == ' ') q++;
        if (strncmp(q, "tonumber(", 9) == 0) { strcpy(ok, "ok"); return true; }
    }
    for (const char *c = strstr(src, "let ("); c; c = strstr(c + 1, "let (")) {
        const char *n = c + 5;
        while (*n == ' ') n++;
        if (strncmp(n, w, wl) != 0 || wordCh(n[wl])) continue;
        const char *q = n + wl;
        while (*q == ' ') q++;
        if (*q != ',') continue;
        q++;
        while (*q == ' ') q++;
        const char *k0 = q;
        while (wordCh(*q)) q++;
        if (q == k0 || q - k0 >= 40) continue;
        const char *r = q;
        while (*r == ' ') r++;
        if (*r != ')') continue;
        r++;
        while (*r == ' ') r++;
        if (*r != '=') continue;
        r++;
        while (*r == ' ') r++;
        if (strncmp(r, "try_parse_", 10) != 0) continue;
        snprintf(ok, 40, "%.*s", (int)(q - k0), k0);
        return true;
    }
    return false;
}

static bool isNilLocal(const char *src, const char *w, size_t wl) {
    for (const char *c = strstr(src, "local "); c; c = strstr(c + 1, "local ")) {
        const char *n = c + 6;
        while (*n == ' ') n++;
        if (strncmp(n, w, wl) != 0 || wordCh(n[wl])) continue;
        const char *q = n + wl;
        while (*q == ' ') q++;
        if (*q != '=') continue;
        q++;
        while (*q == ' ') q++;
        if (strncmp(q, "nil", 3) == 0 && !wordCh(q[3])) return true;
    }
    return false;
}

/* The end of the bracketed span starting at `open` ('(' or '['), within
 * [open, b), or NULL. Strings are skipped. */
static const char *matchClose(const char *open, const char *b) {
    char o = *open, c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '"' || *q == '\'') {
            char qc = *q;
            for (q++; q < b && *q != qc; q++) if (*q == '\\' && q + 1 < b) q++;
            if (q >= b) return NULL;
            continue;
        }
        if (*q == o) d++;
        else if (*q == c && --d == 0) return q;
    }
    return NULL;
}

/* The top-level comma-separated pieces of [a, b). */
static int splitArgs(const char *a, const char *b, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && (*q == '"' || *q == '\'')) {
            char qc = *q;
            for (q++; q < b && *q != qc; q++) if (*q == '\\' && q + 1 < b) q++;
            continue;
        }
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) d++;
        else if (q < b && (*q == ')' || *q == ']' || *q == '}')) d--;
        else if (q == b || (*q == ',' && d == 0)) {
            if (n >= max) return -1;
            const char *x = s, *y = q;
            trim(&x, &y);
            pa[n] = x;
            pb[n] = y;
            n++;
            s = q + 1;
        }
    }
    return n;
}

static bool xlExpr(LuaCtx *cx, LuaBuf *o, const char *a, const char *b, bool printJoin);

/* The type a written declaration gives `w`: `let w: T` or `local w = {}`
 * used as a map of numbers (Map[Text, Int]) or a list (Text[]). Copies the
 * type to `out` (48 bytes); false when none is written. */
static bool declaredType(const char *src, const char *w, size_t wl, char *out) {
    for (const char *c = strstr(src, "let "); c; c = strstr(c + 1, "let ")) {
        const char *n = c + 4;
        while (*n == ' ') n++;
        if (strncmp(n, w, wl) != 0 || wordCh(n[wl])) continue;
        const char *q = n + wl;
        while (*q == ' ') q++;
        if (*q != ':') continue;
        q++;
        while (*q == ' ') q++;
        const char *e = q;
        while (*e && *e != '=' && *e != ';' && *e != '\n') e++;
        while (e > q && e[-1] == ' ') e--;
        if (e == q || e - q >= 48) continue;
        snprintf(out, 48, "%.*s", (int)(e - q), q);
        return true;
    }
    char pat[64];
    snprintf(pat, sizeof(pat), "table.insert(%.*s,", (int)wl, w);
    for (const char *c = strstr(src, "local "); c; c = strstr(c + 1, "local ")) {
        const char *n = c + 6;
        while (*n == ' ') n++;
        if (strncmp(n, w, wl) != 0 || wordCh(n[wl])) continue;
        const char *q = n + wl;
        while (*q == ' ') q++;
        if (*q != '=') continue;
        q++;
        while (*q == ' ') q++;
        if (strncmp(q, "{}", 2) != 0) continue;
        snprintf(out, 48, "%s", strstr(src, pat) ? "Text[]" : "Map[Text, Int]");
        return true;
    }
    return false;
}

/* The element type of the list a loop variable `w` walks: `loop w in xs` or
 * `for _, w in ipairs(xs)`, `xs` declared `T[]`. */
static bool loopVarType(const char *src, const char *w0, size_t wl, char *out) {
    char w[64];
    if (wl >= sizeof(w)) return false;
    snprintf(w, sizeof(w), "%.*s", (int)wl, w0);
    for (const char *c = strstr(src, w); c; c = strstr(c + 1, w)) {
        if (c > src && wordCh(c[-1])) continue;
        if (wordCh(c[wl])) continue;
        const char *q = c + wl;
        while (*q == ' ') q++;
        if (strncmp(q, "in ", 3) != 0) continue;
        q += 3;
        while (*q == ' ') q++;
        if (strncmp(q, "ipairs(", 7) == 0) q += 7;
        const char *e = q;
        while (wordCh(*e)) e++;
        if (e == q) continue;
        char ty[48];
        if (!declaredType(src, q, (size_t)(e - q), ty)) continue;
        size_t tl = strlen(ty);
        if (tl < 3 || strcmp(ty + tl - 2, "[]") != 0) continue;
        snprintf(out, 48, "%.*s", (int)(tl - 2), ty);
        return true;
    }
    return false;
}

/* The type of the value a later `w = <expr>` gives: an element of a map or a
 * list with a written type, a loop variable over a typed list, or a literal. */
static bool assignedType(const char *src, const char *from, const char *w0, size_t wl, char *out) {
    char w[64];
    if (wl >= sizeof(w)) return false;
    snprintf(w, sizeof(w), "%.*s", (int)wl, w0);
    for (const char *c = strstr(from, w); c; c = strstr(c + 1, w)) {
        if ((c > src && (wordCh(c[-1]) || c[-1] == '.')) || wordCh(c[wl])) continue;
        const char *q = c + wl;
        while (*q == ' ') q++;
        if (*q != '=' || q[1] == '=') continue;
        q++;
        while (*q == ' ') q++;
        if (*q == '"') { snprintf(out, 48, "Text"); return true; }
        if (isdigit((unsigned char)*q) || (*q == '-' && isdigit((unsigned char)q[1]))) {
            snprintf(out, 48, "Int");
            return true;
        }
        const char *e = q;
        while (wordCh(*e)) e++;
        if (e == q) continue;
        char ty[48];
        if (*e == '[' && declaredType(src, q, (size_t)(e - q), ty)) {
            size_t tl = strlen(ty);
            if (strncmp(ty, "Map[", 4) == 0) {
                const char *comma = strchr(ty, ',');
                if (!comma) continue;
                comma++;
                while (*comma == ' ') comma++;
                snprintf(out, 48, "%.*s", (int)(ty + tl - 1 - comma), comma);
                return true;
            }
            if (tl > 2 && strcmp(ty + tl - 2, "[]") == 0) {
                snprintf(out, 48, "%.*s", (int)(tl - 2), ty);
                return true;
            }
            continue;
        }
        if ((*e == ';' || *e == '\n' || *e == ' ' || *e == '\0') &&
            (loopVarType(src, q, (size_t)(e - q), ty) || declaredType(src, q, (size_t)(e - q), ty))) {
            snprintf(out, 48, "%s", ty);
            return true;
        }
    }
    return false;
}

/* `w == nil` or `w ~= nil` somewhere in the program. */
static bool nilTested(const char *src, const char *w0, size_t wl) {
    char w[64];
    if (wl >= sizeof(w)) return false;
    snprintf(w, sizeof(w), "%.*s", (int)wl, w0);
    for (const char *c = strstr(src, w); c; c = strstr(c + 1, w)) {
        if ((c > src && (wordCh(c[-1]) || c[-1] == '.')) || wordCh(c[wl])) continue;
        const char *q = c + wl;
        while (*q == ' ') q++;
        if ((q[0] == '=' || q[0] == '~') && q[1] == '=') {
            q += 2;
            while (*q == ' ') q++;
            if (strncmp(q, "nil", 3) == 0 && !wordCh(q[3])) return true;
        }
    }
    return false;
}

/* `X == nil` / `X ~= nil` as Aether's test, or false. */
static bool xlNilTest(LuaCtx *cx, LuaBuf *o, const char *a, const char *b) {
    const char *x = a, *y = b;
    trim(&x, &y);
    if (y - x < 7 || strncmp(y - 3, "nil", 3) != 0 || (y - x > 3 && wordCh(y[-4]))) return false;
    const char *op = y - 3;
    while (op > x && op[-1] == ' ') op--;
    if (op - x < 3 || op[-1] != '=' || (op[-2] != '=' && op[-2] != '~')) return false;
    bool eq = op[-2] == '=';
    const char *l1 = op - 2;
    while (l1 > x && l1[-1] == ' ') l1--;
    /* `m[k] == nil`: the key is not in the map */
    if (l1 > x && l1[-1] == ']') {
        const char *ob = x;
        while (ob < l1 && *ob != '[') ob++;
        if (ob < l1 && matchClose(ob, l1) == l1 - 1) {
            bput(o, eq ? "!has(" : "has(");
            bputn(o, x, (size_t)(ob - x));
            bput(o, ", ");
            if (!xlExpr(cx, o, ob + 1, l1 - 1, false)) return false;
            bput(o, ")");
            return true;
        }
    }
    bool word = true;
    for (const char *q = x; q < l1; q++) if (!wordCh(*q)) word = false;
    if (!word || l1 == x) return false;
    char ok[40];
    if (isTonumberLocal(cx->src, x, (size_t)(l1 - x), ok)) {
        bput(o, eq ? "!" : "");
        bput(o, ok);
        snprintf(cx->okName, sizeof(cx->okName), "%s", ok);
        cx->usedOk = true;
        return true;
    }
    if ((isNilLocal(cx->src, x, (size_t)(l1 - x)) || strstr(cx->src, "found: Bool")) &&
        (size_t)(l1 - x) < sizeof(cx->nilName)) {
        snprintf(cx->nilName, sizeof(cx->nilName), "%.*s", (int)(l1 - x), x);
        bput(o, eq ? "!found" : "found");
        cx->usedNilFound = true;
        return true;
    }
    return false;
}

/* `string.format("%s: %d", a, b)` as println's arguments. */
static bool xlFormatArgs(LuaCtx *cx, LuaBuf *o, const char *a, const char *b) {
    const char *pa[12], *pb[12];
    int n = splitArgs(a, b, pa, pb, 12);
    if (n < 1 || pb[0] - pa[0] < 2 || *pa[0] != '"' || pb[0][-1] != '"') return false;
    const char *f = pa[0] + 1, *fe = pb[0] - 1, *lit = f;
    int arg = 1, pieces = 0;
    for (const char *c = f; c <= fe; c++) {
        if (c < fe && *c != '%') continue;
        if (c < fe && c + 1 < fe && c[1] == '%') { c++; continue; }
        if (c > lit) {
            bput(o, pieces++ ? ", \"" : "\"");
            bputn(o, lit, (size_t)(c - lit));
            bput(o, "\"");
        }
        if (c == fe) break;
        const char *s = c + 1;
        int prec = -1;
        if (*s == '.' && isdigit((unsigned char)s[1])) { prec = s[1] - '0'; s += 2; }
        if (*s != 's' && *s != 'd' && *s != 'i' && *s != 'f' && *s != 'g') return false;
        if (arg >= n) return false;
        bput(o, pieces++ ? ", " : "");
        if (prec >= 0 && *s == 'f') bput(o, "format_float(");
        if (!xlExpr(cx, o, pa[arg], pb[arg], false)) return false;
        if (prec >= 0 && *s == 'f') {
            char p[16];
            snprintf(p, sizeof(p), ", %d)", prec);
            bput(o, p);
        }
        arg++;
        c = s;
        lit = s + 1;
    }
    return arg == n && pieces > 0;
}

/* One Lua expression in Aether's words. `printJoin`: a top-level `..` is an
 * argument break (println takes the parts one by one). */
static bool xlExpr(LuaCtx *cx, LuaBuf *o, const char *a, const char *b, bool printJoin) {
    trim(&a, &b);
    /* split at top-level ` and ` / ` or ` so each nil test is seen whole */
    {
        int d = 0;
        for (const char *q = a; q < b; q++) {
            if (*q == '"' || *q == '\'') {
                char qc = *q;
                for (q++; q < b && *q != qc; q++) if (*q == '\\' && q + 1 < b) q++;
                continue;
            }
            if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') d--;
            else if (d == 0 && q > a && q[-1] == ' ' &&
                     ((strncmp(q, "and ", 4) == 0) || (strncmp(q, "or ", 3) == 0))) {
                size_t wl = q[0] == 'a' ? 3 : 2;
                if (!xlExpr(cx, o, a, q - 1, printJoin)) return false;
                bput(o, q[0] == 'a' ? " && " : " || ");
                return xlExpr(cx, o, q + wl + 1, b, printJoin);
            }
        }
    }
    if (xlNilTest(cx, o, a, b)) return true;
    if (startsWord(a, b, "not")) {
        const char *r = a + 3;
        while (r < b && *r == ' ') r++;
        bool simple = true; /* a name, a call or a parenthesized test */
        for (const char *q = r; q < b; q++)
            if (*q == ' ') simple = false;
        bput(o, simple ? "!" : "!(");
        if (!xlExpr(cx, o, r, b, false)) return false;
        if (!simple) bput(o, ")");
        return true;
    }
    for (const char *c = a; c < b;) {
        if (*c == '"' || *c == '\'') {
            char qc = *c;
            const char *s = c;
            for (c++; c < b && *c != qc; c++) if (*c == '\\' && c + 1 < b) c++;
            if (c >= b) return false;
            c++;
            if (qc == '\'' && memchr(s + 1, '"', (size_t)(c - s - 2))) return false;
            bput(o, "\"");
            bputn(o, s + 1, (size_t)(c - s - 2));
            bput(o, "\"");
            continue;
        }
        if (c[0] == '~' && c + 1 < b && c[1] == '=') { bput(o, "!="); c += 2; continue; }
        if (c[0] == '.' && c + 1 < b && c[1] == '.') {
            if (c + 2 < b && c[2] == '.') return false;
            while (o->u > 0 && o->s[o->u - 1] == ' ') o->s[--o->u] = '\0';
            bput(o, printJoin ? ", " : " + ");
            c += 2;
            while (c < b && *c == ' ') c++;
            continue;
        }
        if (*c == '#' && c + 1 < b && (wordCh(c[1]) || c[1] == '(')) {
            const char *s = c + 1, *e = s;
            if (*s == '(') {
                e = matchClose(s, b);
                if (!e) return false;
                e++;
            } else {
                while (e < b && (wordCh(*e) || *e == '.')) e++;
            }
            bput(o, "length(");
            if (!xlExpr(cx, o, s, e, false)) return false;
            bput(o, ")");
            c = e;
            continue;
        }
        if (*c == '[') {
            const char *e = matchClose(c, b);
            if (!e) return false;
            const char *x = c + 1, *y = e;
            trim(&x, &y);
            bool num = x < y;
            for (const char *q = x; q < y; q++) if (!isdigit((unsigned char)*q)) num = false;
            if (num && !(y - x == 1 && *x == '0')) {
                long v = strtol(x, NULL, 10);
                char t[24];
                snprintf(t, sizeof(t), "[%ld]", v - 1);
                if (!cx->shiftFrom[0]) {
                    /* the indexed name, for the note */
                    const char *w = c;
                    while (w > a && (wordCh(w[-1]) || w[-1] == '.')) w--;
                    snprintf(cx->shiftFrom, sizeof(cx->shiftFrom), "%.*s[%ld]", (int)(c - w), w, v);
                    snprintf(cx->shiftTo, sizeof(cx->shiftTo), "%.*s[%ld]", (int)(c - w), w, v - 1);
                    snprintf(cx->shiftName, sizeof(cx->shiftName), "%.*s", (int)(c - w), w);
                }
                bput(o, t);
            } else {
                bput(o, "[");
                if (!xlExpr(cx, o, c + 1, e, false)) return false;
                bput(o, "]");
            }
            c = e + 1;
            continue;
        }
        if (*c == '(') {
            const char *e = matchClose(c, b);
            if (!e) return false;
            bput(o, "(");
            if (!xlExpr(cx, o, c + 1, e, false)) return false;
            bput(o, ")");
            c = e + 1;
            continue;
        }
        if (*c == '{' || *c == '}') return false;
        if (isalpha((unsigned char)*c) || *c == '_') {
            const char *s = c;
            while (c < b && (wordCh(*c) || (*c == '.' && c + 1 < b && isalpha((unsigned char)c[1])))) c++;
            size_t wl = (size_t)(c - s);
            const char *after = c;
            while (after < b && *after == ' ') after++;
            bool call = after < b && *after == '(';
            if ((wl == 3 && strncmp(s, "nil", 3) == 0) || (wl == 4 && strncmp(s, "then", 4) == 0) ||
                (wl == 2 && strncmp(s, "do", 2) == 0) || (wl == 3 && strncmp(s, "end", 3) == 0) ||
                (wl == 8 && strncmp(s, "function", 8) == 0))
                return false;
            if (call) {
                const char *e = matchClose(after, b);
                if (!e) return false;
                static const struct { const char *lua, *ae; } kCalls[] = {
                    { "string.len", "length" }, { "string.upper", "upper" }, { "string.lower", "lower" },
                    { "string.rep", "repeat" }, { "math.floor", "floor" }, { "math.abs", "abs" },
                    { "math.max", "max" }, { "math.min", "min" }, { "tostring", "int_to_text" },
                };
                const char *ae = NULL;
                for (size_t k = 0; k < sizeof(kCalls) / sizeof(kCalls[0]); k++)
                    if (strlen(kCalls[k].lua) == wl && strncmp(s, kCalls[k].lua, wl) == 0) ae = kCalls[k].ae;
                if (!ae && (memchr(s, '.', wl) || (wl == 8 && strncmp(s, "tonumber", 8) == 0) ||
                            (wl == 6 && strncmp(s, "ipairs", 6) == 0) || (wl == 5 && strncmp(s, "pairs", 5) == 0)))
                    return false;
                if (ae) bput(o, ae); else bputn(o, s, wl);
                bput(o, "(");
                const char *pa[12], *pb[12];
                int n = splitArgs(after + 1, e, pa, pb, 12);
                if (n < 0) return false;
                for (int i = 0; i < n; i++) {
                    if (i) bput(o, ", ");
                    if (pb[i] > pa[i] && !xlExpr(cx, o, pa[i], pb[i], false)) return false;
                }
                bput(o, ")");
                c = e + 1;
                continue;
            }
            bputn(o, s, wl);
            continue;
        }
        bputn(o, c, 1);
        c++;
    }
    return o->ok;
}

/* The block opener's Aether form after its condition: ` {`. */
static bool xlCond(LuaCtx *cx, LuaBuf *o, const char *a, const char *b, const char *kw) {
    const char *e = b - strlen(kw);
    while (e > a && e[-1] == ' ') e--;
    const char *x = a, *y = e;
    trim(&x, &y);
    /* `if (c) then`: the parentheses stay out */
    if (*x == '(' && matchClose(x, y) == y - 1) { x++; y--; }
    if (!xlExpr(cx, o, x, y, false)) return false;
    bput(o, " {");
    return true;
}

/* " Its `else`, line N, becomes `} else {`, and its `end`, line M, `}`."
 * for the `if` on `line`, appended to `note`. */
static void ifTailNote(const char *src, int line, int ind, char *note, size_t n) {
    char parts[200] = "";
    size_t pu = 0;
    int endLine = 0;
    const char *ls = lineAt(src, line + 1);
    for (int l = line + 1; ls && !endLine; l++) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trim(&a, &b);
        if (indentOf(ls) < ind && a < b) break;
        if (indentOf(ls) == ind) {
            if (spanIs(a, b, "end")) endLine = l;
            else if (spanIs(a, b, "else"))
                pu += (size_t)snprintf(parts + pu, sizeof(parts) > pu ? sizeof(parts) - pu : 0,
                                       "its `else`, line %d, becomes `} else {`, ", l);
            else if (startsWord(a, b, "elseif"))
                pu += (size_t)snprintf(parts + pu, sizeof(parts) > pu ? sizeof(parts) - pu : 0,
                                       "its `elseif`, line %d, becomes `} else if ... {`, ", l);
        }
        ls = *le ? le + 1 : NULL;
    }
    if (!endLine || pu >= sizeof(parts)) return;
    size_t nl = strlen(note);
    if (pu)
        snprintf(note + nl, n - nl, " Then %sand its `end`, line %d, `}`.", parts, endLine);
    else
        snprintf(note + nl, n - nl, " Its `end`, line %d, becomes `}`.", endLine);
}

/* The other lines, still Lua, that index `name` with a number from 1:
 * " Lines 27 and 29 count `parts` from 1 too." appended to `note`. */
static void otherShiftsNote(const char *src, int line, const char *name, char *note, size_t n) {
    size_t wl = strlen(name);
    int found[4], nf = 0;
    const char *ls = src;
    for (int l = 1; ls && *ls && nf < 4; l++) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trim(&a, &b);
        /* a line already Aether's ends with `;`, `{` or `}` */
        bool mended = le > ls && (le[-1] == ';' || le[-1] == '{' || le[-1] == '}');
        if (l != line && !mended) {
            for (const char *c = a; c + wl < b; c++) {
                if (strncmp(c, name, wl) != 0 || (c > a && wordCh(c[-1])) || c[wl] != '[') continue;
                const char *d = c + wl + 1;
                if (!isdigit((unsigned char)*d) || *d == '0') continue;
                while (isdigit((unsigned char)*d)) d++;
                if (*d == ']') { found[nf++] = l; break; }
            }
        }
        ls = *le ? le + 1 : NULL;
    }
    if (!nf) return;
    size_t nl = strlen(note);
    char list[64] = "";
    size_t lu = 0;
    for (int i = 0; i < nf; i++)
        lu += (size_t)snprintf(list + lu, sizeof(list) - lu, "%s%d", i == 0 ? "" : i == nf - 1 ? " and " : ", ",
                               found[i]);
    snprintf(note + nl, n - nl, " %s %s count `%s` from 1 too.", nf > 1 ? "Lines" : "Line", list, name);
}

/* The rest of the program, when three lines or more besides `line` are still
 * Lua: the build tells them one error at a time, a round each, so a model
 * mending only the line named needs a round per line (26 for round 758's
 * 50 lines). " 29 more lines, 16 to 49, are still Lua, and the build tells
 * them one at a time: in Aether, indexes count from 0, so Lua's `parts[2]` is
 * `parts[1]`; ..." -- one clause per Lua form those lines use, the 1-based
 * index first (missed, it runs and gives wrong output), up to about 560
 * characters, then "the rest line by line." */
enum {
    LR_INDEX = 1 << 0, LR_LOCAL = 1 << 1, LR_FUNC = 1 << 2, LR_BLOCK = 1 << 3, LR_ELSE = 1 << 4,
    LR_ELSEIF = 1 << 5, LR_NE = 1 << 6, LR_LEN = 1 << 7, LR_CAT = 1 << 8, LR_IPAIRS = 1 << 9,
    LR_PAIRS = 1 << 10, LR_INSERT = 1 << 11, LR_SORT = 1 << 12, LR_PRINT = 1 << 13, LR_TONUM = 1 << 14,
    LR_NIL = 1 << 15,
};

static unsigned luaFormsOf(const char *a, const char *b, char *idx, size_t idxN) {
    unsigned f = 0;
    if (startsWord(a, b, "local")) {
        const char *s = a + 5;
        while (s < b && *s == ' ') s++;
        f |= startsWord(s, b, "function") ? LR_FUNC : LR_LOCAL;
    }
    if (startsWord(a, b, "function")) f |= LR_FUNC;
    if (endsWord(a, b, "then") || endsWord(a, b, "do") || spanIs(a, b, "end") || spanIs(a, b, "end)")) f |= LR_BLOCK;
    if (spanIs(a, b, "else")) f |= LR_ELSE | LR_BLOCK;
    if (startsWord(a, b, "elseif")) f |= LR_ELSEIF | LR_BLOCK;
    if (startsWord(a, b, "print")) f |= LR_PRINT;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            char qc = *c;
            for (c++; c < b && *c != qc; c++) if (*c == '\\' && c + 1 < b) c++;
            continue;
        }
        if (c + 1 < b && c[0] == '-' && c[1] == '-') break;
        bool wordStart = c == a || !(wordCh(c[-1]) || c[-1] == '.');
        if (c + 1 < b && c[0] == '~' && c[1] == '=') f |= LR_NE;
        else if (*c == '#' && c + 1 < b && (wordCh(c[1]) || c[1] == '(')) f |= LR_LEN;
        else if (c + 1 < b && c[0] == '.' && c[1] == '.' && (c + 2 >= b || c[2] != '.')) { f |= LR_CAT; c++; }
        else if (wordStart && strncmp(c, "ipairs(", 7) == 0) f |= LR_IPAIRS;
        else if (wordStart && strncmp(c, "pairs(", 6) == 0) f |= LR_PAIRS;
        else if (wordStart && strncmp(c, "table.insert(", 13) == 0) f |= LR_INSERT;
        else if (wordStart && strncmp(c, "table.sort(", 11) == 0) f |= LR_SORT;
        else if (wordStart && strncmp(c, "tonumber(", 9) == 0) f |= LR_TONUM;
        else if (wordStart && strncmp(c, "nil", 3) == 0 && (c + 3 >= b || !wordCh(c[3]))) {
            /* only a map's `m[k] == nil`; a local's `nil` is told on its line */
            const char *q = c;
            while (q > a && q[-1] == ' ') q--;
            if (q - a >= 2 && (q[-1] == '=') && (q[-2] == '=' || q[-2] == '~')) {
                q -= 2;
                while (q > a && q[-1] == ' ') q--;
                if (q > a && q[-1] == ']') f |= LR_NIL;
            }
        }
        else if (wordStart && wordCh(*c) && !isdigit((unsigned char)*c)) {
            /* `parts[1]`: a name indexed by a number from 1 */
            const char *w = c;
            while (c < b && wordCh(*c)) c++;
            if (c + 2 < b && *c == '[' && isdigit((unsigned char)c[1]) && c[1] != '0') {
                const char *d = c + 1;
                long v = 0;
                while (d < b && isdigit((unsigned char)*d)) v = v * 10 + (*d++ - '0');
                if (d < b && *d == ']') {
                    f |= LR_INDEX;
                    if (!idx[0])
                        snprintf(idx, idxN, "indexes count from 0, so Lua's `%.*s[%ld]` is `%.*s[%ld]`", (int)(c - w),
                                 w, v, (int)(c - w), w, v - 1);
                }
            }
            c--;
        }
    }
    return f;
}

static void restNote(const char *src, int skipFrom, int skipTo, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    /* lines whose only Lua is a 1-based index: they compile as they are,
     * and no error will stop on them (round 767's `balances[parts[1]] = 0`) */
    int silent[4], nSilent = 0, nSilentAll = 0;
    char idx[140] = "";
    const char *ls = src;
    for (int l = 1; ls && *ls; l++) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        /* a line already Aether's ends with `;`, `{` or `}` (looked at
         * before trim, which drops a `;`) */
        const char *y = le;
        while (y > ls && (y[-1] == ' ' || y[-1] == '\t' || y[-1] == '\r')) y--;
        bool mended = y > ls && (y[-1] == ';' || y[-1] == '{' || y[-1] == '}');
        trim(&a, &b);
        if ((l < skipFrom || l > skipTo) && a < b && !mended) {
            unsigned f = luaFormsOf(a, b, idx, sizeof(idx));
            if (f == LR_INDEX) {
                if (nSilent < 4) silent[nSilent++] = l;
                nSilentAll++;
            }
            if (f) {
                forms |= f;
                count++;
                if (!first) first = l;
                last = l;
            }
        }
        ls = *le ? le + 1 : NULL;
    }
    /* ": change lines 26 and 28 too, which compile as they are, so no error
     * will stop on them" -- told as a thing to do: round 771's tester mended
     * every other Lua line at once and left these, told only that they
     * compile, and the program ran and printed the amounts as names */
    char where[120] = "";
    if (nSilent) {
        size_t wu = (size_t)snprintf(where, sizeof(where), ": change %s ", nSilentAll > 1 ? "lines" : "line");
        for (int i = 0; i < nSilent; i++)
            wu += (size_t)snprintf(where + wu, sizeof(where) > wu ? sizeof(where) - wu : 0, "%s%d",
                                   i == 0 ? "" : (i == nSilent - 1 && nSilentAll == nSilent) ? " and " : ", ", silent[i]);
        if (nSilentAll > nSilent && wu < sizeof(where))
            wu += (size_t)snprintf(where + wu, sizeof(where) - wu, " and %d more", nSilentAll - nSilent);
        if (wu < sizeof(where))
            snprintf(where + wu, sizeof(where) - wu, " too, which compile%s as %s, so no error will stop on %s",
                     nSilentAll > 1 ? "" : "s", nSilentAll > 1 ? "they are" : "it is", nSilentAll > 1 ? "them" : "it");
    }
    char idxClause[280];
    snprintf(idxClause, sizeof(idxClause), "%s%s", idx, where);
    bool idxTold = strstr(note, "so Lua's `") != NULL;
    if (count < 3) {
        /* too few for the whole note, but the silent lines still need naming */
        if (nSilent && !idxTold) {
            size_t nl = strlen(note);
            if (nl < n)
                snprintf(note + nl, n - nl, " In Aether %s.", idxClause);
        }
        return;
    }
    char blk[160] = "";
    if (forms & LR_BLOCK)
        snprintf(blk, sizeof(blk), "`then` and `do` are `{`%s%s, and `end` is `}`",
                 forms & LR_ELSE ? ", `else` is `} else {`" : "",
                 forms & LR_ELSEIF ? ", `elseif c then` is `} else if c {`" : "");
    const char *items[16];
    int ni = 0;
    /* the line's own note may have told it already */
    if ((forms & LR_INDEX) && !idxTold) items[ni++] = idxClause;
    if (forms & LR_LOCAL) items[ni++] = "`local x = v` is `let x = v;`";
    if (forms & LR_FUNC) items[ni++] = "`function f(a)` is `fn f(a: Type) -> Type {`";
    if (forms & LR_BLOCK) items[ni++] = blk;
    if (forms & LR_NE) items[ni++] = "`~=` is `!=`";
    if (forms & LR_LEN) items[ni++] = "`#xs` is `length(xs)`";
    if (forms & LR_IPAIRS) items[ni++] = "`for _, v in ipairs(xs) do` is `loop v in xs {`";
    if (forms & LR_PAIRS) items[ni++] = "`for k, v in pairs(m) do` is `loop k in m {`, with `m[k]` for `v`";
    if ((forms & LR_PRINT) && (forms & LR_CAT))
        items[ni++] = "`print(a .. b)` is `fx { println(a, b); }`, and `..` elsewhere is `+`";
    else if (forms & LR_PRINT) items[ni++] = "`print(a)` is `fx { println(a); }`";
    else if (forms & LR_CAT) items[ni++] = "`..` is `+`";
    if (forms & LR_INSERT) items[ni++] = "`table.insert(xs, v)` is `xs = xs + [v];`";
    if (forms & LR_SORT) items[ni++] = "`table.sort(xs)` is `xs = sorted(xs);`";
    if (forms & LR_TONUM) items[ni++] = "`local n = tonumber(s)` is `let (n, ok) = try_parse_int(s);`";
    if (forms & LR_NIL) items[ni++] = "`m[k] == nil` is `!has(m, k)`";
    char body[640];
    size_t bu = (size_t)snprintf(body, sizeof(body), " %d more lines, %d to %d, are still Lua, and the build tells them "
                                 "one at a time: in Aether, ", count, first, last);
    int shown = 0;
    for (int i = 0; i < ni; i++) {
        size_t il = strlen(items[i]);
        /* the clause, its "; " and a closing "; the rest line by line." */
        if (bu + 2 + il + 24 > 560 && shown > 0) break;
        bu += (size_t)snprintf(body + bu, sizeof(body) - bu, "%s%s", shown == 0 ? "" : "; ", items[i]);
        shown++;
    }
    if (shown < ni) snprintf(body + bu, sizeof(body) - bu, "; the rest line by line.");
    else snprintf(body + bu, sizeof(body) - bu, ".");
    size_t nl = strlen(note);
    if (nl < n) snprintf(note + nl, n - nl, "%s", body);
}

/* `hint` with restNote's word on the other Lua lines, those from `skipFrom`
 * to `skipTo` left out. */
static const char *withRest(char *hint, size_t n, const char *src, int skipFrom, int skipTo) {
    restNote(src, skipFrom, skipTo, hint, n);
    return hint;
}

/* The last line written, bare, for aetherLuaLibraryHint. */
static PSCAL_THREAD_LOCAL char g_luaLastOut[600];

const char *aetherLuaLineHint(int line) {
    static PSCAL_THREAD_LOCAL char hint[1600];
    g_luaLastOut[0] = '\0';
    hintLinesReset();
    const char *src = aetherGetLastSource();
    int level = src && line > 0 ? luaLevel(src) : 0;
    if (!level) return NULL;
    const char *ls = lineAt(src, line);
    if (!ls) return NULL;
    const char *le = lineEnd(ls), *a = ls, *b = le;
    /* only a marker of Lua: a line written as Aether's keeps its own hint
     * (`let t: Text = "a" .. "b";`) */
    if (level == 1) {
        const char *y = le;
        while (y > ls && (y[-1] == ' ' || y[-1] == '\t' || y[-1] == '\r')) y--;
        if (y > ls && (y[-1] == ';' || y[-1] == '{' || y[-1] == '}')) return NULL;
    }
    trim(&a, &b);
    if (a >= b) return NULL;
    /* a trailing `-- comment` */
    for (const char *q = a; q + 1 < b; q++) {
        if (*q == '"' || *q == '\'') {
            char qc = *q;
            for (q++; q < b && *q != qc; q++) if (*q == '\\' && q + 1 < b) q++;
            continue;
        }
        if (q[0] == '-' && q[1] == '-') { b = q; trim(&a, &b); break; }
    }
    if (a >= b) return NULL;
    int ind = indentOf(ls);
    char outS[600], noteS[1000] = "";
    LuaBuf o = { outS, sizeof(outS), 0, true };
    outS[0] = '\0';
    LuaCtx cx;
    memset(&cx, 0, sizeof(cx));
    cx.src = src;
    char *note = noteS;
    size_t noteN = sizeof(noteS);

    bool isLocal = startsWord(a, b, "local");
    const char *s = a;
    if (isLocal) {
        s += 5;
        while (s < b && *s == ' ') s++;
    }
    /* `local function split(s, sep)` / `function main()` */
    if (startsWord(s, b, "function")) {
        const char *n0 = s + 8;
        while (n0 < b && *n0 == ' ') n0++;
        const char *n1 = n0;
        while (n1 < b && (wordCh(*n1) || *n1 == '.' || *n1 == ':')) n1++;
        if (n1 == n0 || n1 >= b || *n1 != '(') return NULL;
        const char *pe = matchClose(n1, b);
        if (!pe) return NULL;
        int endLine = blockEnd(src, line, ind);
        if ((size_t)(n1 - n0) == 5 && strncmp(n0, "split", 5) == 0 && endLine > line) {
            snprintf(hint, sizeof(hint), "this is Lua: Aether has `split(t, sep)` built in, giving a `Text[]`, so "
                     "leave out this function, lines %d to %d; the calls to it stay as they are. A `[^,]+` match "
                     "drops empty pieces and `split` keeps them: `split(\",9\", \",\")` is `[\"\", \"9\"]`.",
                     line, endLine);
            return withRest(hint, sizeof(hint), src, line, endLine);
        }
        const char *pa[12], *pb[12];
        int np = splitArgs(n1 + 1, pe, pa, pb, 12);
        if (np < 0) return NULL;
        bool main = (size_t)(n1 - n0) == 4 && strncmp(n0, "main", 4) == 0 && (np == 0 || (np == 1 && pa[0] == pb[0]));
        if (main) {
            bput(&o, "fn main() -> Void {");
        } else {
            bput(&o, "fn ");
            bputn(&o, n0, (size_t)(n1 - n0));
            bput(&o, "(");
            int shown = 0;
            for (int i = 0; i < np; i++) {
                if (pa[i] == pb[i]) continue;
                bput(&o, shown++ ? ", " : "");
                bputn(&o, pa[i], (size_t)(pb[i] - pa[i]));
                bput(&o, ": Type");
            }
            bput(&o, ") -> Type {");
            snprintf(note, noteN, " Each parameter takes its type, and the function the type it returns.");
        }
        if (endLine > 0) {
            size_t nl = strlen(note);
            snprintf(note + nl, noteN - nl, " Its `end`, line %d, becomes `}`.", endLine);
        }
        goto done;
    }
    if (isLocal) {
        /* `local x = nil`: a first value of its type and a Bool beside it */
        const char *n0 = s, *n1 = s;
        while (n1 < b && wordCh(*n1)) n1++;
        const char *q = n1;
        while (q < b && *q == ' ') q++;
        if (n1 == n0) return NULL;
        int nl = (int)(n1 - n0);
        if (q >= b) {
            snprintf(hint, sizeof(hint), "this is Lua: a variable is made with `let` and its first value, `let %.*s: "
                     "Int = 0;` or `let %.*s: Text = \"\";`.", nl, n0, nl, n0);
            return withRest(hint, sizeof(hint), src, line, line);
        }
        if (*q == ',') return NULL;
        if (*q != '=') return NULL;
        const char *v = q + 1, *ve = b;
        trim(&v, &ve);
        if (spanIs(v, ve, "nil")) {
            bool tested = nilTested(src, n0, (size_t)nl);
            char ty[48];
            const char *tested1 = ", and since the program tests it for `nil`, a Bool beside it says whether it is "
                                  "set, `let found: Bool = false;`, with `found = true;` where it is set";
            if (assignedType(src, le, n0, (size_t)nl, ty) &&
                (!strcmp(ty, "Int") || !strcmp(ty, "Text") || !strcmp(ty, "Real") || !strcmp(ty, "Bool"))) {
                const char *first = !strcmp(ty, "Int") ? "0" : !strcmp(ty, "Text") ? "\"\"" : !strcmp(ty, "Real") ? "0.0"
                                                                                                        : "false";
                snprintf(hint, sizeof(hint), "this is Lua: Aether has no `nil`, so `%.*s` starts at a value of its "
                         "type, `let %.*s: %s = %s;`%s.", nl, n0, nl, n0, ty, first, tested ? tested1 : "");
            } else {
                snprintf(hint, sizeof(hint), "this is Lua: Aether has no `nil`, so `%.*s` starts at a value of its "
                         "type, `let %.*s: Int = 0;` for an Int or `let %.*s: Text = \"\";` for a Text%s.", nl, n0, nl,
                         n0, nl, n0, tested ? tested1 : "");
            }
            return withRest(hint, sizeof(hint), src, line, line);
        }
        if (spanIs(v, ve, "{}")) {
            char pat[48];
            snprintf(pat, sizeof(pat), "table.insert(%.*s,", nl, n0);
            bool list = strstr(src, pat) != NULL;
            snprintf(pat, sizeof(pat), "%.*s[", nl, n0);
            bool map = false;
            for (const char *c = strstr(src, pat); c; c = strstr(c + 1, pat)) {
                if (c > src && (wordCh(c[-1]) || c[-1] == '#')) continue;
                const char *e = matchClose(c + nl, lineEnd(c));
                if (!e) continue;
                const char *r = e + 1;
                while (*r == ' ') r++;
                if (*r == '=' && r[1] != '=') map = true;
            }
            if (map == list) return NULL;
            snprintf(hint, sizeof(hint), "this is Lua: `{}` is a map in Aether and `[]` a list, and an empty one is "
                     "made with its type: `let %.*s: %s = %s;`.", nl, n0, map ? "Map[Text, Int]" : "Text[]",
                     map ? "{}" : "[]");
            return withRest(hint, sizeof(hint), src, line, line);
        }
        if (spanIs(v, ve, "{")) {
            /* a list written over the lines below */
            const char *nx = *le ? le + 1 : NULL;
            const char *na = nx, *nb = nx ? lineEnd(nx) : NULL;
            if (nx) trim(&na, &nb);
            if (!nx || na >= nb || (*na != '"' && *na != '\'' && !isdigit((unsigned char)*na))) return NULL;
            int close = 0;
            const char *cl = nx;
            for (int l = line + 1; cl; l++) {
                const char *ce = lineEnd(cl), *x = cl, *y = ce;
                trim(&x, &y);
                if (x < y && *x == '}') { close = l; break; }
                cl = *ce ? ce + 1 : NULL;
            }
            const char *ty = isdigit((unsigned char)*na) ? "Int[]" : "Text[]";
            if (close)
                snprintf(hint, sizeof(hint), "this is Lua: a list is written in `[` and `]` in Aether, `let %.*s: %s = [`, "
                         "and its closing `}`, line %d, becomes `];`.", nl, n0, ty, close);
            else
                snprintf(hint, sizeof(hint), "this is Lua: a list is written in `[` and `]` in Aether, `let %.*s: %s = [`.",
                         nl, n0, ty);
            return withRest(hint, sizeof(hint), src, line, line);
        }
        if (startsWord(v, ve, "tonumber") && v + 8 < ve && v[8] == '(') {
            const char *e = matchClose(v + 8, ve);
            if (!e || e != ve - 1) return NULL;
            bput(&o, "let (");
            bputn(&o, n0, (size_t)nl);
            bput(&o, ", ok) = try_parse_int(");
            if (!xlExpr(&cx, &o, v + 9, e, false)) return NULL;
            bput(&o, ");");
            snprintf(note, noteN, " `ok` is false where Lua's `tonumber` gives `nil`, so `if %.*s == nil then` "
                     "is `if !ok {`.", nl, n0);
            goto done;
        }
        bput(&o, "let ");
        bputn(&o, n0, (size_t)nl);
        bput(&o, " = ");
        if (!xlExpr(&cx, &o, v, ve, false)) return NULL;
        bput(&o, ";");
        goto done;
    }
    if (spanIs(a, b, "end")) {
        bput(&o, "}");
        goto done;
    }
    if (spanIs(a, b, "else")) {
        bput(&o, "} else {");
        goto done;
    }
    if (startsWord(a, b, "elseif") && endsWord(a, b, "then")) {
        bput(&o, "} else if ");
        if (!xlCond(&cx, &o, a + 6, b, "then")) return NULL;
        goto done;
    }
    if (startsWord(a, b, "if") && endsWord(a, b, "then")) {
        bput(&o, "if ");
        if (!xlCond(&cx, &o, a + 2, b, "then")) return NULL;
        ifTailNote(src, line, ind, note, noteN);
        goto done;
    }
    if (startsWord(a, b, "while") && endsWord(a, b, "do")) {
        bput(&o, "loop ");
        if (!xlCond(&cx, &o, a + 5, b, "do")) return NULL;
        goto done;
    }
    if (startsWord(a, b, "for") && endsWord(a, b, "do")) {
        const char *h = a + 3, *he = b - 2;
        trim(&h, &he);
        const char *in = NULL;
        for (const char *q = h; q + 4 <= he; q++)
            if (strncmp(q, " in ", 4) == 0) { in = q; break; }
        int endLine = blockEnd(src, line, ind);
        if (in) {
            const char *pa[3], *pb[3];
            int nv = splitArgs(h, in, pa, pb, 3);
            const char *it = in + 4, *ite = he;
            trim(&it, &ite);
            bool ip = startsWord(it, ite, "ipairs"), pr = startsWord(it, ite, "pairs");
            if ((ip || pr) && nv == 2) {
                const char *open = it + (ip ? 6 : 5);
                while (open < ite && *open == ' ') open++;
                if (open >= ite || *open != '(' || matchClose(open, ite) != ite - 1) return NULL;
                char coll[200];
                LuaBuf cb = { coll, sizeof(coll), 0, true };
                coll[0] = '\0';
                if (!xlExpr(&cx, &cb, open + 1, ite - 1, false) || !cb.ok) return NULL;
                int kl = (int)(pb[0] - pa[0]), vl = (int)(pb[1] - pa[1]);
                bool kUsed = !(kl == 1 && *pa[0] == '_') && endLine > line &&
                             usedIn(src, line + 1, endLine - 1, pa[0], (size_t)kl);
                bool vUsed = !(vl == 1 && *pa[1] == '_') && endLine > line &&
                             usedIn(src, line + 1, endLine - 1, pa[1], (size_t)vl);
                if (ip && !kUsed) {
                    bputf(&o, "loop %.*s in ", vl, pa[1]);
                    bput(&o, coll);
                    bput(&o, " {");
                } else if (ip) {
                    bputf(&o, "loop %.*s in 0..length(", kl, pa[0]);
                    bput(&o, coll);
                    bputf(&o, ") { let %.*s = ", vl, pa[1]);
                    bput(&o, coll);
                    bputf(&o, "[%.*s];", kl, pa[0]);
                    snprintf(note, noteN, " Aether counts from 0, so `%.*s` runs from 0 to `length(%s) - 1`.", kl, pa[0],
                             coll);
                } else {
                    bputf(&o, "loop %.*s in ", kl, pa[0]);
                    bput(&o, coll);
                    bput(&o, " {");
                    if (vUsed) {
                        bputf(&o, " let %.*s = ", vl, pa[1]);
                        bput(&o, coll);
                        bputf(&o, "[%.*s];", kl, pa[0]);
                    }
                }
            } else if (nv == 1 && startsWord(it, ite, "string.gmatch")) {
                const char *open = it + 13;
                if (open >= ite || *open != '(' || matchClose(open, ite) != ite - 1) return NULL;
                const char *ga[3], *gb[3];
                if (splitArgs(open + 1, ite - 1, ga, gb, 3) != 2) return NULL;
                char sep[64] = "";
                if (gb[1] - ga[1] == 7 && strncmp(ga[1], "\"[^", 3) == 0 && strncmp(gb[1] - 3, "]+\"", 3) == 0)
                    snprintf(sep, sizeof(sep), "\"%c\"", ga[1][3]);
                else if (strncmp(ga[1], "\"[^\" .. ", 8) == 0 && gb[1] - ga[1] > 16 &&
                         strncmp(gb[1] - 8, " .. \"]+\"", 8) == 0)
                    snprintf(sep, sizeof(sep), "%.*s", (int)(gb[1] - 8 - (ga[1] + 8)), ga[1] + 8);
                else if (gb[1] - ga[1] == 5 && strncmp(ga[1], "\"%S+\"", 5) == 0)
                    snprintf(sep, sizeof(sep), "\" \"");
                if (!sep[0]) return NULL;
                bputf(&o, "loop %.*s in split(", (int)(pb[0] - pa[0]), pa[0]);
                if (!xlExpr(&cx, &o, ga[0], gb[0], false)) return NULL;
                bput(&o, ", ");
                bput(&o, sep);
                bput(&o, ") {");
            } else {
                return NULL;
            }
        } else {
            /* `for i = 1, #xs do` */
            const char *eq = memchr(h, '=', (size_t)(he - h));
            if (!eq) return NULL;
            const char *pa[3], *pb[3];
            int n = splitArgs(eq + 1, he, pa, pb, 3);
            if (n != 2) return NULL;
            const char *v0 = h, *v1 = eq;
            trim(&v0, &v1);
            if (spanIs(pa[0], pb[0], "1") && *pa[1] == '#') {
                char coll[160];
                LuaBuf cb = { coll, sizeof(coll), 0, true };
                coll[0] = '\0';
                if (!xlExpr(&cx, &cb, pa[1] + 1, pb[1], false) || !cb.ok) return NULL;
                bputf(&o, "loop %.*s in 0..length(", (int)(v1 - v0), v0);
                bput(&o, coll);
                bput(&o, ") {");
                snprintf(note, noteN, " Aether counts from 0: `%.*s` runs from 0 to `length(%s) - 1`, and `%s[%.*s]` "
                         "is the item.", (int)(v1 - v0), v0, coll, coll, (int)(v1 - v0), v0);
            } else {
                bputf(&o, "loop %.*s in ", (int)(v1 - v0), v0);
                if (!xlExpr(&cx, &o, pa[0], pb[0], false)) return NULL;
                bput(&o, "..");
                if (!xlExpr(&cx, &o, pa[1], pb[1], false)) return NULL;
                bput(&o, " + 1 {");
            }
        }
        if (endLine > 0) {
            size_t nl = strlen(note);
            snprintf(note + nl, noteN - nl, " Its `end`, line %d, becomes `}`.", endLine);
        }
        goto done;
    }
    if (startsWord(a, b, "return")) {
        const char *v = a + 6, *ve = b;
        trim(&v, &ve);
        if (v >= ve) { bput(&o, "ret;"); goto done; }
        bput(&o, "ret ");
        if (!xlExpr(&cx, &o, v, ve, false)) return NULL;
        bput(&o, ";");
        goto done;
    }
    if (spanIs(a, b, "break")) { bput(&o, "break;"); goto done; }
    if (spanIs(a, b, "goto continue")) {
        snprintf(hint, sizeof(hint), "this is Lua: Aether has `continue`, so this is `continue;`, and the "
                 "`::continue::` label goes.");
        return withRest(hint, sizeof(hint), src, line, line);
    }
    if (b - a > 4 && a[0] == ':' && a[1] == ':' && b[-1] == ':' && b[-2] == ':') {
        snprintf(hint, sizeof(hint), "this is Lua: Aether has no labels: leave out `%.*s`, and the `goto` that "
                 "jumps to it is `continue;` or `break;`.", (int)(b - a), a);
        return withRest(hint, sizeof(hint), src, line, line);
    }
    /* calls: `table.insert(xs, v)`, `table.sort(xs)`, `print(...)`, `main()` */
    {
        const char *n1 = a;
        while (n1 < b && (wordCh(*n1) || *n1 == '.')) n1++;
        if (n1 > a && n1 < b && *n1 == '(' && matchClose(n1, b) == b - 1) {
            const char *pa[12], *pb[12];
            int na = splitArgs(n1 + 1, b - 1, pa, pb, 12);
            if (na < 0) return NULL;
            size_t wl = (size_t)(n1 - a);
            if (wl == 12 && strncmp(a, "table.insert", 12) == 0 && na == 2) {
                char coll[160];
                LuaBuf cb = { coll, sizeof(coll), 0, true };
                coll[0] = '\0';
                if (!xlExpr(&cx, &cb, pa[0], pb[0], false) || !cb.ok) return NULL;
                bput(&o, coll);
                bput(&o, " = ");
                bput(&o, coll);
                bput(&o, " + [");
                if (!xlExpr(&cx, &o, pa[1], pb[1], false)) return NULL;
                bput(&o, "];");
                goto done;
            }
            if (wl == 10 && strncmp(a, "table.sort", 10) == 0 && (na == 1 || na == 2)) {
                bool desc = false;
                if (na == 2) {
                    /* `function(a, b) return a > b end` */
                    const char *f = pa[1], *fe = pb[1];
                    if (!startsWord(f, fe, "function") || !endsWord(f, fe, "end")) return NULL;
                    const char *r = strstr(f, "return ");
                    if (!r || r > fe) return NULL;
                    r += 7;
                    const char *x = r, *y = r;
                    while (y < fe && wordCh(*y)) y++;
                    const char *op = y;
                    while (op < fe && *op == ' ') op++;
                    if (op >= fe || (*op != '<' && *op != '>')) return NULL;
                    desc = *op == '>';
                    const char *z = op + 1;
                    while (z < fe && *z == ' ') z++;
                    const char *z1 = z;
                    while (z1 < fe && wordCh(*z1)) z1++;
                    const char *rest = z1;
                    while (rest < fe && *rest == ' ') rest++;
                    if (!startsWord(rest, fe, "end") || y == x || z1 == z) return NULL;
                    /* `a.score > b.score` and the like sort records: not written here */
                }
                char coll[160];
                LuaBuf cb = { coll, sizeof(coll), 0, true };
                coll[0] = '\0';
                if (!xlExpr(&cx, &cb, pa[0], pb[0], false) || !cb.ok) return NULL;
                bput(&o, coll);
                bput(&o, desc ? " = sorted_desc(" : " = sorted(");
                bput(&o, coll);
                bput(&o, ");");
                snprintf(note, noteN, " `%s` is a sorted copy; Aether has no sort in place%s.", desc ? "sorted_desc" : "sorted",
                         na == 2 ? " and no function written inside a call" : "");
                goto done;
            }
            if ((wl == 5 && (strncmp(a, "print", 5) == 0 || strncmp(a, "write", 5) == 0)) ||
                (wl == 8 && strncmp(a, "io.write", 8) == 0)) {
                bool nl = wl == 5;
                bput(&o, nl ? "fx { println(" : "fx { print(");
                for (int i = 0; i < na; i++) {
                    if (i) bput(&o, ", ");
                    const char *x = pa[i], *y = pb[i];
                    if (startsWord(x, y, "string.format") && x + 13 < y && x[13] == '(' &&
                        matchClose(x + 13, y) == y - 1) {
                        if (!xlFormatArgs(&cx, &o, x + 14, y - 1)) return NULL;
                    } else if (!xlExpr(&cx, &o, x, y, true)) {
                        return NULL;
                    }
                }
                bput(&o, "); }");
                if (nl && na > 1)
                    snprintf(note, noteN, " Lua's `print` puts a tab between its values and Aether's puts none.");
                goto done;
            }
            if (memchr(a, '.', wl)) return NULL;
            if (!xlExpr(&cx, &o, a, b, false)) return NULL;
            bput(&o, ";");
            goto done;
        }
    }
    /* assignments: `skipped = skipped + 1`, `balances[k] = 0` */
    {
        const char *eq = NULL;
        int d = 0;
        for (const char *q = a; q < b; q++) {
            if (*q == '"' || *q == '\'') {
                char qc = *q;
                for (q++; q < b && *q != qc; q++) if (*q == '\\' && q + 1 < b) q++;
                continue;
            }
            if (*q == '[' || *q == '(') d++;
            else if (*q == ']' || *q == ')') d--;
            else if (d == 0 && *q == '=' && q[1] != '=' && q > a && q[-1] != '=' && q[-1] != '~' && q[-1] != '<' &&
                     q[-1] != '>') {
                eq = q;
                break;
            }
        }
        if (!eq) return NULL;
        const char *l0 = a, *l1 = eq;
        trim(&l0, &l1);
        if (!xlExpr(&cx, &o, l0, l1, false)) return NULL;
        bput(&o, " = ");
        if (!xlExpr(&cx, &o, eq + 1, b, false)) return NULL;
        bput(&o, ";");
    }
done:
    if (!o.ok || o.u == 0) return NULL;
    /* the same text: nothing to say (the line is already Aether, and the
     * error is another one's) */
    {
        const char *x = ls, *y = le;
        while (x < y && (*x == ' ' || *x == '\t')) x++;
        while (y > x && (y[-1] == ' ' || y[-1] == '\t' || y[-1] == '\r')) y--;
        if ((size_t)(y - x) == o.u && strncmp(x, outS, o.u) == 0) return NULL;
    }
    {
        size_t nl = strlen(note);
        if (cx.shiftFrom[0]) {
            nl += (size_t)snprintf(note + nl, noteN > nl ? noteN - nl : 0,
                                   " Aether counts from 0, so Lua's `%s` is `%s`.", cx.shiftFrom, cx.shiftTo);
            if (nl < noteN) otherShiftsNote(src, line, cx.shiftName, note, noteN);
            nl = strlen(note);
        }
        if (nl < noteN && cx.usedNilFound)
            nl += (size_t)snprintf(note + nl, noteN - nl,
                                   " Aether has no `nil`: the Bool `found` beside `%s` says whether it is set, so "
                                   "where `%s` is set, `found = true;` is too.", cx.nilName, cx.nilName);
        if (nl < noteN && cx.usedOk && !strstr(note, "try_parse_int"))
            snprintf(note + nl, noteN - nl, " `%s` is the Bool from the `try_parse_int` that reads the number, true "
                     "when it is one.", cx.okName);
    }
    snprintf(g_luaLastOut, sizeof(g_luaLastOut), "%s", outS);
    snprintf(hint, sizeof(hint), "this is Lua: in Aether the line is `%s`.%s", outS, noteS);
    return withRest(hint, sizeof(hint), src, line, line);
}

/* `table.insert(names, k)` and `table.sort(names)` parse as calls and stop
 * at SCOPE-001 for `table`, which has no line to hang a rewrite on: each
 * line that uses the library, in Aether's words. NULL for other names or
 * when no line can be written. */
const char *aetherLuaLibraryHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[900];
    hintLinesReset();
    if (!ident || (strcmp(ident, "table") != 0 && strcmp(ident, "string") != 0 && strcmp(ident, "io") != 0 &&
                   strcmp(ident, "math") != 0))
        return NULL;
    const char *src = aetherGetLastSource();
    if (!src || !looksLikeLua(src)) return NULL;
    size_t il = strlen(ident);
    char items[700] = "";
    size_t iu = 0;
    int shown = 0;
    const char *ls = src;
    for (int l = 1; ls && *ls && shown < 3; l++) {
        const char *le = lineEnd(ls);
        bool uses = false, inStr = false;
        for (const char *c = ls; c + il < le; c++) {
            if (*c == '"') inStr = !inStr;
            if (inStr) continue;
            if (strncmp(c, ident, il) == 0 && c[il] == '.' && (c == ls || (!wordCh(c[-1]) && c[-1] != '.'))) {
                uses = true;
                break;
            }
        }
        if (uses && aetherLuaLineHint(l) && g_luaLastOut[0]) {
            int w = snprintf(items + iu, sizeof(items) - iu, "%sline %d is `%s`", shown ? ", " : "", l, g_luaLastOut);
            if (w < 0 || (size_t)w >= sizeof(items) - iu) break;
            iu += (size_t)w;
            shown++;
        }
        ls = *le ? le + 1 : NULL;
    }
    if (!shown) return NULL;
    snprintf(hint, sizeof(hint), "this is Lua's `%s` library, which Aether does not have: in Aether, %s.", ident,
             items);
    return hint;
}
