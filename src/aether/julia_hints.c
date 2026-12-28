/* Julia lines in Aether's words.
 *
 * A hurried model with Julia habits writes `using Printf`, `function main()
 * ... end`, names without `let` (`trips = Dict{String, Vector{Int}}()`), `for
 * line in lines ... end`, `global n += 1`, `tryparse(Int, s)` and `===
 * nothing`, `push!(get!(d, k, Int[]), v)`, `sort(xs, by = x -> ...)`,
 * `println("$x")` with `@sprintf`, and counts from 1 (a model tester's Julia
 * series, round 795, 2026-12-07). Those lines stopped the parser with
 * messages about a token ("missing operator or `=` between `Dict` and `{`?").
 * When the program is plainly Julia, an error on a Julia line is told the
 * line as Aether writes it, with Julia's 1-based indexes counted from 0, and,
 * as for Lua (lua_hints.c) and Scala (scala_hints.c), the hint ends with the
 * count of the other Julia lines and the Aether form of each Julia form they
 * use.
 *
 * aetherJuliaLineHint(line) gives that hint, or NULL when the program is not
 * Julia or the line is not one this file knows. */

#include "aether/matlab_hints.h"
#include "aether/fortran_hints.h"
#include "aether/julia_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} JlBuf;

static void bputn(JlBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) { b->ok = false; return; }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(JlBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(JlBuf *b, const char *fmt, ...) {
    char tmp[900];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) { b->ok = false; return; }
    bput(b, tmp);
}

static void binit(JlBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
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

static bool startsWith(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(a, w, wl) == 0;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return startsWith(a, b, w) && (a + wl == b || !wordCh(a[wl]));
}

static bool endsWith(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(b - wl, w, wl) == 0;
}

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
    return c;
}

/* A Julia name, with the `!` of `push!(`. */
static const char *nameEnd(const char *c, const char *b) {
    const char *e = wordEnd(c, b);
    if (e + 1 < b && *e == '!' && e[1] == '(') e++;
    return e;
}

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

static const char *skipQuote(const char *q, const char *b) {
    if (pscalStackLow()) return b;
    char qc = *q;
    for (q++; q < b && *q != qc; q++) {
        if (*q == '\\' && q + 1 < b) {
            q++;
            continue;
        }
        /* Julia's `$(expr)` in a string, with quotes of its own: `"avg $(@sprintf("%.1f", a))"` */
        if (qc == '"' && *q == '$' && q + 1 < b && q[1] == '(') {
            int d = 0;
            for (q++; q < b; q++) {
                if (*q == '"') {
                    q = skipQuote(q, b);
                    continue;
                }
                if (*q == '(') d++;
                else if (*q == ')' && --d == 0) break;
            }
            if (q >= b) return b;
        }
    }
    return q < b ? q : b;
}

static const char *matchClose(const char *open, const char *b) {
    char o = *open, c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == o) d++;
        else if (*q == c && --d == 0) return q;
    }
    return NULL;
}

/* The top-level pieces of [a, b) split at `sep` (`,` or `;`). */
static int splitAt(const char *a, const char *b, char sep, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    const char *x0 = a, *y0 = b;
    trim(&x0, &y0);
    if (x0 >= y0) return 0;
    for (const char *q = a; q <= b; q++) {
        if (q < b && *q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) d++;
        else if (q < b && (*q == ')' || *q == ']' || *q == '}')) d--;
        else if (q == b || (*q == sep && d == 0)) {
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

static int splitArgs(const char *a, const char *b, const char **pa, const char **pb, int max) {
    return splitAt(a, b, ',', pa, pb, max);
}

/* The code of [a, b) before a `#` or `//` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (*q == '#' || (q[0] == '/' && q + 1 < b && q[1] == '/')) return q;
    }
    return b;
}

static bool lineCode(const char *src, int line, const char **a, const char **b) {
    const char *ls = lineAt(src, line);
    if (!ls) return false;
    *a = ls;
    *b = codeEnd(ls, lineEnd(ls));
    trim(a, b);
    return true;
}

static int lineCount(const char *src) {
    int n = 1;
    for (const char *c = src; *c; c++) if (*c == '\n' && c[1]) n++;
    return n;
}

/* the line ends with `;` as written: mended already (lineCode's trim drops
 * the `;`, so `b[-1] == ';'` after it never held) */
static bool juliaCallIn(const char *a, const char *b);
static bool lineMended(const char *src, int line) {
    const char *ls = lineAt(src, line);
    if (!ls) return false;
    const char *e = codeEnd(ls, lineEnd(ls));
    while (e > ls && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--;
    /* a line ending `;` that still calls Julia's `strip` was not written from a
     * hint, and its indexes are Julia's still (a model tester's round 1180:
     * `let (d, ok) = try_parse_int(strip(parts[3]));`) */
    return e > ls && e[-1] == ';' && !juliaCallIn(ls, e);
}

/* `strip(`, `haskey(` and the like as free calls: Julia's, in no other language here */
static bool juliaCallIn(const char *a, const char *b) {
    static const char *const kCalls[] = { "strip(", "lstrip(", "rstrip(", "haskey(", "isempty(", "occursin(",
                                          "uppercase(", "lowercase(", "startswith(", "endswith(" };
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            for (c++; c < b && *c != '"'; c++)
                if (*c == '\\') c++;
            continue;
        }
        if (c > a && (isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')) continue;
        for (size_t k = 0; k < sizeof(kCalls) / sizeof(kCalls[0]); k++) {
            size_t n = strlen(kCalls[k]);
            if ((size_t)(b - c) >= n && strncmp(c, kCalls[k], n) == 0) return true;
        }
    }
    return false;
}

static PSCAL_THREAD_LOCAL const char *g_src;
/* the lists whose literal index the hint's line shifted, for the other lines
 * that index them from 1 still */
static PSCAL_THREAD_LOCAL char g_shift[4][48];
static PSCAL_THREAD_LOCAL int g_nshift;
/* the line ends with `;`: mended already, its indexes counted from 0 */
static PSCAL_THREAD_LOCAL bool g_zero;
/* lineForm's depth: a line's form asked for inside another line's hint
 * carries no notes of its own */
static PSCAL_THREAD_LOCAL int g_formDepth;

static bool lineForm(int l, char *out, size_t n);
/* the program the note on the other lines was given for, and the last line
 * hinted: the note once per program, a line's hint once */
static PSCAL_THREAD_LOCAL unsigned long g_noteSum, g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;

static unsigned long srcSum(const char *src) {
    unsigned long h = 5381;
    for (const char *c = src; *c; c++) h = h * 33 + (unsigned char)*c;
    return h ? h : 1;
}

/* True when the word w is used anywhere in the program. */
static bool wordUsed(const char *w) {
    size_t wl = strlen(w);
    for (const char *c = g_src; (c = strstr(c, w)) != NULL; c += wl)
        if ((c == g_src || !wordCh(c[-1])) && !wordCh(c[wl])) return true;
    return false;
}

/* `w` declared or set somewhere: `let w`, `let (x, w) = ...`, `w = ...`. A
 * mended `if !ok {` only reads it (a walk ahead of a model tester's Julia
 * series, round 1162, where that read made the parse's flag `dOk`). */
static bool wordSet(const char *w) {
    size_t wl = strlen(w);
    for (const char *c = g_src; (c = strstr(c, w)) != NULL; c += wl) {
        if ((c != g_src && wordCh(c[-1])) || wordCh(c[wl])) continue;
        const char *q = c + wl;
        while (*q == ' ' || *q == '\t') q++;
        if (*q == '=' && q[1] != '=') return true;
        const char *p = c;
        while (p > g_src && (p[-1] == ' ' || p[-1] == '\t')) p--;
        if (p - g_src >= 3 && strncmp(p - 3, "let", 3) == 0 && (p - 3 == g_src || !wordCh(p[-4]))) return true;
        if (*q == ')') {
            const char *ls = c;
            while (ls > g_src && ls[-1] != '\n') ls--;
            while (*ls == ' ' || *ls == '\t') ls++;
            if (strncmp(ls, "let (", 5) == 0 || strncmp(ls, "let(", 4) == 0) return true;
        }
    }
    return false;
}

/* ---- blocks ---- */

static bool isElseLine(const char *a, const char *b) {
    return startsWord(a, b, "elseif") || startsWord(a, b, "else") || startsWith(a, b, "} else");
}

/* The line of the `end` (or `}`) that closes the block opened on line `line`,
 * indented `ind`, or 0. */
static int blockEnd(int line, int ind) {
    int n = lineCount(g_src);
    for (int l = line + 1; l <= n; l++) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(ls);
        if (li < ind) return 0;
        if (li > ind) continue;
        if (spanIs(a, b, "end") || spanIs(a, b, "}")) return l;
        if (isElseLine(a, b)) continue;
        return 0;
    }
    return 0;
}

/* The line that opens the block an `end` on line `line` closes, or 0. */
static int blockOpen(int line, int ind) {
    for (int l = line - 1; l >= 1; l--) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(ls);
        if (li < ind) return 0;
        if (li > ind) continue;
        if (isElseLine(a, b)) continue;
        return l;
    }
    return 0;
}

/* ---- telling Julia from the rest ---- */

static bool interpIn(const char *q, const char *e) {
    for (const char *d = q + 1; d + 1 < e; d++) {
        if (*d == '\\') { d++; continue; }
        if (*d == '$' && (isalpha((unsigned char)d[1]) || d[1] == '_' || d[1] == '(')) return true;
    }
    return false;
}

static bool looksLikeJulia(const char *src) {
    /* MATLAB's `function ... end` and `for i = 1:n` (matlab_hints.c, a
     * model tester's round 1253): not Julia's */
    if (aetherLooksLikeMatlab(src)) return false;
    if (aetherLooksLikeFortran(src)) return false;
    int ends = 0;
    unsigned strong = 0;
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        if (*a == '$' || *a == '<') return false; /* PHP */
        if (spanIs(a, b, "then") || endsWith(a, b, " then") || endsWith(a, b, " do") || startsWord(a, b, "local"))
            return false; /* Lua */
        if (spanIs(a, b, "end")) ends++;
        if (startsWith(a, b, "function ") && memchr(a, '(', (size_t)(b - a)) && !endsWith(a, b, "{")) strong |= 1u << 0;
        if (startsWord(a, b, "elseif")) strong |= 1u << 1;
        if (startsWith(a, b, "using ") && b - a > 6 && isupper((unsigned char)a[6])) strong |= 1u << 2;
        if (startsWith(a, b, "struct ") || startsWith(a, b, "mutable struct ")) strong |= 1u << 3;
        if (startsWord(a, b, "for") && strstr(a, " in 1:") && strstr(a, " in 1:") < b) strong |= 1u << 4;
        for (const char *c = a; c < b; c++) {
            if (*c == '"') {
                const char *e = skipQuote(c, b);
                if (interpIn(c, e)) strong |= 1u << 15;
                /* `"$(best[1])"`: Kotlin's is `${...}`, PHP's `{$...}`, Ruby's `#{...}` */
                if (startsWith(a, b, "println(") || startsWith(a, b, "print("))
                    for (const char *q = c + 1; q + 1 < e; q++)
                        if (q[0] == '$' && q[1] == '(' && q[-1] != '\\') strong |= 1u << 11;
                c = e;
                continue;
            }
            bool ws = c == a || !(wordCh(c[-1]) || c[-1] == '.');
            if (!ws) continue;
            if (startsWith(c, b, "push!(") || startsWith(c, b, "get!(") || startsWith(c, b, "append!(") ||
                startsWith(c, b, "sort!("))
                strong |= 1u << 5;
            else if (startsWith(c, b, "Dict{") || startsWith(c, b, "Dict("))
                strong |= 1u << 6;
            else if (startsWith(c, b, "nothing") && !wordCh(c[7])) {
                strong |= 1u << 7;
                /* `best = nothing`, `x === nothing`: a value no other language here spells so */
                const char *p = c;
                while (p > a && p[-1] == ' ') p--;
                if (p > a && p[-1] == '=') strong |= 1u << 12;
            }
            else if (startsWith(c, b, "tryparse("))
                strong |= 1u << 8;
            /* Julia's functions that Python and the rest spell as methods
             * (`line.strip()`): still there once the blocks and prints are
             * mended (a walk ahead of a model tester's Julia series, round
             * 1162, where only `tryparse` was left and the lines went unhinted) */
            else if (startsWith(c, b, "strip(") || startsWith(c, b, "lstrip(") || startsWith(c, b, "rstrip(") ||
                     startsWith(c, b, "haskey(") || startsWith(c, b, "isempty(") || startsWith(c, b, "occursin(") ||
                     startsWith(c, b, "uppercase(") || startsWith(c, b, "lowercase(") ||
                     startsWith(c, b, "startswith(") || startsWith(c, b, "endswith(")) {
                /* not a function the program declares itself */
                char decl[40];
                const char *pe = memchr(c, '(', (size_t)(b - c));
                snprintf(decl, sizeof(decl), "fn %.*s(", (int)(pe - c), c);
                if (!strstr(src, decl)) strong |= 1u << 13;
            }
            else if (startsWith(c, b, "@sprintf(") || startsWith(c, b, "@printf("))
                strong |= 1u << 9;
            else if (startsWith(c, b, "::Int") || startsWith(c, b, "::String") || startsWith(c, b, "::Float64") ||
                     startsWith(c, b, "::Vector") || startsWith(c, b, "::Dict") || startsWith(c, b, "::Bool"))
                strong |= 1u << 10;
        }
    }
    int bits = 0;
    for (unsigned x = strong & ~((1u << 15) | (1u << 12)); x; x &= x - 1) bits++;
    /* a print's `$(expr)` is Julia's alone, and is still there when every `end` is mended; so is a
     * `"$x"` with one of Julia's own words once the blocks are mended (Kotlin's `"$x"` comes with
     * `fun`, `val` and `null`, none of which is counted here) */
    bool interp = strong & (1u << 15);
    /* `strip(x)` and the like as free functions are Julia's alone (Python, Ruby
     * and the rest spell them as methods): still there once every `end`,
     * `tryparse` and print is mended (a model tester's round 1180, whose
     * `name = strip(parts[1])` was told only "declare it first with `let`") */
    return (ends >= 1 && (bits >= 1 || interp)) || bits >= 2 || (bits >= 1 && interp) ||
           (strong & ((1u << 11) | (1u << 12) | (1u << 13)));
}

/* ---- types ---- */

static bool isStructName(const char *w, size_t wl) {
    int n = lineCount(g_src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        const char *s = NULL;
        if (startsWith(a, b, "mutable struct ")) s = skipSp(a + 15, b);
        else if (startsWord(a, b, "struct")) s = skipSp(a + 6, b);
        else if (startsWord(a, b, "type")) s = skipSp(a + 4, b);
        if (s && (size_t)(b - s) >= wl && strncmp(s, w, wl) == 0 && !wordCh(s[wl])) return true;
    }
    return false;
}

/* Julia's type [a, b) in Aether's words. */
static bool xlType(JlBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return false;
    if (spanIs(a, b, "String") || spanIs(a, b, "AbstractString") || spanIs(a, b, "SubString{String}") ||
        spanIs(a, b, "Char") || spanIs(a, b, "Text"))
        bput(o, "Text");
    else if (spanIs(a, b, "Int") || spanIs(a, b, "Int64") || spanIs(a, b, "Int32") || spanIs(a, b, "Integer"))
        bput(o, "Int");
    else if (spanIs(a, b, "Float64") || spanIs(a, b, "Float32") || spanIs(a, b, "AbstractFloat") ||
             spanIs(a, b, "Real"))
        bput(o, "Real");
    else if (spanIs(a, b, "Bool"))
        bput(o, "Bool");
    else if (startsWith(a, b, "Vector{") || startsWith(a, b, "AbstractVector{") || startsWith(a, b, "Array{")) {
        const char *q = memchr(a, '{', (size_t)(b - a)), *e = q ? matchClose(q, b) : NULL;
        const char *pa[2], *pb[2];
        if (!e || e + 1 != b) return false;
        int n = splitArgs(q + 1, e, pa, pb, 2);
        if (n < 1 || (n == 2 && !spanIs(pa[1], pb[1], "1"))) return false;
        if (!xlType(o, pa[0], pb[0])) return false;
        bput(o, "[]");
    } else if (startsWith(a, b, "Set{")) {
        /* `Set{String}()` is a map to `true` (a model tester's Julia series,
         * round 1162) */
        const char *q = a + 3, *e = matchClose(q, b);
        if (!e || e + 1 != b) return false;
        bput(o, "Map[");
        if (!xlType(o, q + 1, e)) return false;
        bput(o, ", Bool]");
    } else if (startsWith(a, b, "Dict{")) {
        const char *q = a + 4, *e = matchClose(q, b);
        const char *pa[2], *pb[2];
        if (!e || e + 1 != b || splitArgs(q + 1, e, pa, pb, 2) != 2) return false;
        bput(o, "Map[");
        if (!xlType(o, pa[0], pb[0])) return false;
        bput(o, ", ");
        if (!xlType(o, pa[1], pb[1])) return false;
        bput(o, "]");
    } else if (isupper((unsigned char)*a) && wordEnd(a, b) == b && isStructName(a, (size_t)(b - a)))
        bputn(o, a, (size_t)(b - a));
    else
        return false;
    return o->ok;
}

static bool typeX(const char *a, const char *b, char *out, size_t n) {
    JlBuf o;
    binit(&o, out, n);
    return xlType(&o, a, b);
}

/* "X[]" -> "X"; a Text's element is a Text */
static bool elemOf(const char *t, char *out, size_t n) {
    size_t l = strlen(t);
    if (l > 2 && strcmp(t + l - 2, "[]") == 0) {
        snprintf(out, n, "%.*s", (int)(l - 2), t);
        return true;
    }
    if (strcmp(t, "Text") == 0) {
        snprintf(out, n, "Text");
        return true;
    }
    return false;
}

static bool mapParts(const char *t, char *k, char *v, size_t n) {
    if (strncmp(t, "Map[", 4) != 0) return false;
    const char *a = t + 4, *b = t + strlen(t) - 1;
    const char *pa[2], *pb[2];
    if (*b != ']' || splitArgs(a, b, pa, pb, 2) != 2) return false;
    snprintf(k, n, "%.*s", (int)(pb[0] - pa[0]), pa[0]);
    snprintf(v, n, "%.*s", (int)(pb[1] - pa[1]), pa[1]);
    return true;
}

static bool isListType(const char *t) {
    size_t l = strlen(t);
    return (l > 2 && strcmp(t + l - 2, "[]") == 0) || strcmp(t, "Text") == 0;
}

/* ---- what the program declares ---- */

typedef enum { JD_NONE, JD_ASSIGN, JD_LET, JD_TRY, JD_FOR, JD_FORPAIR, JD_PARAM } JlDeclKind;

typedef struct {
    JlDeclKind kind;
    int line, slot;
    const char *ia, *ib; /* the value, or the loop's collection */
    const char *ta, *tb; /* the type written */
    bool aether;         /* ta is Aether's (a mended line) */
} JlDecl;

static bool nameAt(const char *c, const char *b, const char *w, size_t wl) {
    return (size_t)(b - c) >= wl && strncmp(c, w, wl) == 0 && (c + wl == b || !wordCh(c[wl]));
}

/* The top-level `=` of an assignment in [a, b) (not `==`, `=>`, `<=`, `>=`,
 * `!=`), or NULL; *op is the `+` of `+=` and the like, or 0. */
static const char *assignAt(const char *a, const char *b, char *op) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (*q == '=' && d == 0) {
            if (q + 1 < b && (q[1] == '=' || q[1] == '>')) return NULL;
            if (q > a && (q[-1] == '=' || q[-1] == '!' || q[-1] == '<' || q[-1] == '>')) return NULL;
            *op = 0;
            if (q > a && strchr("+-*/%", q[-1])) *op = q[-1];
            return q;
        }
    }
    return NULL;
}

/* The end of the statement at a: its `;` outside texts and brackets, or b */
static const char *stmtEnd(const char *a, const char *b) {
    int dep = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            c = skipQuote(c, b);
            if (c >= b) break;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') dep++;
        else if ((*c == ')' || *c == ']' || *c == '}') && dep > 0) dep--;
        else if (*c == ';' && dep == 0) return c;
    }
    return b;
}

/* `nothing`, or `nothing;` on a mended line, as a declaration's value */
static bool nothingInit(const char *a, const char *b) {
    if (!a || !b) return false;
    while (b > a && (b[-1] == ' ' || b[-1] == ';')) b--;
    return spanIs(a, b, "nothing");
}

/* `best = nothing`, or `let best = nothing` with Julia's value kept */
static bool nothingDecl(JlDecl d) {
    return (d.kind == JD_ASSIGN || (d.kind == JD_LET && !d.ta)) && nothingInit(d.ia, d.ib);
}

static JlDecl declOf(const char *w, size_t wl) {
    JlDecl d;
    memset(&d, 0, sizeof(d));
    int n = lineCount(g_src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        const char *s = a;
        if (startsWord(s, b, "global") || startsWord(s, b, "local") || startsWord(s, b, "const"))
            s = skipSp(wordEnd(s, b), b);
        /* Aether's own `let`, a mended line, and each `let` after a `;` on it:
         * `let bestFound: Bool = false; let bestCity: Text = "";` (a model
         * tester's round 814: the second was not seen, and `bestCity = city`
         * further on was told as a first assignment) */
        for (const char *st = s; st && st < b;) {
            const char *se = stmtEnd(st, b);
            if (startsWord(st, se, "let")) {
                const char *p = skipSp(st + 3, se);
                if (startsWord(p, se, "mut")) p = skipSp(p + 3, se);
                if (p < se && *p == '(') {
                    const char *e = matchClose(p, se);
                    const char *pa[3], *pb[3];
                    int np = e ? splitArgs(p + 1, e, pa, pb, 3) : 0;
                    for (int i = 0; i < np; i++)
                        if ((size_t)(pb[i] - pa[i]) == wl && strncmp(pa[i], w, wl) == 0) {
                            d.kind = JD_TRY;
                            d.slot = i;
                            d.line = l;
                            d.ia = e + 1;
                            d.ib = se;
                            return d;
                        }
                } else if (nameAt(p, se, w, wl)) {
                    const char *q = skipSp(p + wl, se);
                    if (q < se && *q == ':') {
                        d.ta = skipSp(q + 1, se);
                        const char *e = d.ta;
                        int dep = 0;
                        while (e < se && !(dep == 0 && *e == '=')) {
                            if (*e == '[' || *e == '(') dep++;
                            else if (*e == ']' || *e == ')') dep--;
                            e++;
                        }
                        d.tb = e;
                        trim(&d.ta, &d.tb);
                        d.aether = true;
                        q = e;
                    }
                    if (q < se && *q == '=') {
                        d.kind = JD_LET;
                        d.ia = skipSp(q + 1, se);
                        d.ib = se;
                        d.line = l;
                        return d;
                    }
                    d.ta = d.tb = NULL;
                    d.aether = false;
                }
            }
            st = se < b ? skipSp(se + 1, b) : NULL;
        }
        /* `w = ...`, `w::T = ...` */
        if (nameAt(s, b, w, wl)) {
            char op = 0;
            const char *q = skipSp(s + wl, b), *eq = assignAt(s, b, &op);
            if (eq && !op && (eq == q || (startsWith(q, b, "::") && q < eq))) {
                if (eq != q) {
                    d.ta = q + 2;
                    d.tb = eq;
                    trim(&d.ta, &d.tb);
                }
                const char *v = skipSp(eq + 1, b);
                d.kind = startsWith(v, b, "tryparse(") ? JD_TRY : JD_ASSIGN;
                d.ia = v;
                d.ib = b;
                d.line = l;
                return d;
            }
        }
        /* `for w in xs`, `loop w in xs {`, `for (k, w) in d` */
        if (startsWord(a, b, "for") || startsWord(a, b, "loop")) {
            const char *v = skipSp(a + (*a == 'f' ? 3 : 4), b), *in = strstr(v, " in ");
            if (in && in < b) {
                const char *it = skipSp(in + 4, b), *ie = b;
                while (ie > it && (ie[-1] == '{' || ie[-1] == ' ')) ie--;
                if (*v == '(') {
                    const char *e = matchClose(v, b);
                    const char *pa[3], *pb[3];
                    int np = e ? splitArgs(v + 1, e, pa, pb, 3) : 0;
                    for (int i = 0; i < np; i++)
                        if ((size_t)(pb[i] - pa[i]) == wl && strncmp(pa[i], w, wl) == 0) {
                            d.kind = JD_FORPAIR;
                            d.slot = i;
                            d.ia = it;
                            d.ib = ie;
                            d.line = l;
                            return d;
                        }
                } else if (nameAt(v, b, w, wl) && skipSp(v + wl, b) == in + 1) {
                    d.kind = JD_FOR;
                    d.ia = it;
                    d.ib = ie;
                    d.line = l;
                    return d;
                }
            }
        }
        /* a parameter, `function f(w::T)` or `fn f(w: T)` */
        if (startsWord(a, b, "function") || startsWord(a, b, "fn")) {
            const char *po = memchr(a, '(', (size_t)(b - a)), *pe = po ? matchClose(po, b) : NULL;
            const char *pa[12], *pb[12];
            int np = pe ? splitArgs(po + 1, pe, pa, pb, 12) : 0;
            for (int i = 0; i < np; i++)
                if (nameAt(pa[i], pb[i], w, wl)) {
                    const char *q = skipSp(pa[i] + wl, pb[i]);
                    d.kind = JD_PARAM;
                    d.line = l;
                    if (startsWith(q, pb[i], "::")) {
                        d.ta = q + 2;
                        d.tb = pb[i];
                    } else if (q < pb[i] && *q == ':') {
                        d.ta = skipSp(q + 1, pb[i]);
                        d.tb = pb[i];
                        d.aether = true;
                    }
                    return d;
                }
        }
    }
    return d;
}

static bool typeOfExpr(const char *a, const char *b, char *out, size_t n, int depth);

static bool typeOfName(const char *w, size_t wl, char *out, size_t n, int depth) {
    if (depth > 6) return false;
    JlDecl d = declOf(w, wl);
    char t[96], k[96], v[96];
    switch (d.kind) {
    case JD_LET:
    case JD_ASSIGN:
    case JD_PARAM:
        if (d.ta && d.tb > d.ta) {
            if (d.aether) {
                snprintf(out, n, "%.*s", (int)(d.tb - d.ta), d.ta);
                return true;
            }
            return typeX(d.ta, d.tb, out, n);
        }
        if (d.kind == JD_PARAM || nothingInit(d.ia, d.ib)) return false;
        return typeOfExpr(d.ia, d.ib, out, n, depth + 1);
    case JD_TRY: {
        const char *f = d.ia;
        while (f < d.ib && (*f == ' ' || *f == '=')) f++;
        bool real = strstr(f, "Float") && strstr(f, "Float") < d.ib;
        real = real || (startsWith(f, d.ib, "try_parse_float("));
        snprintf(out, n, "%s", d.slot == 1 ? "Bool" : real ? "Real" : "Int");
        return true;
    }
    case JD_FOR: {
        int dep = 0;
        for (const char *q = d.ia; q < d.ib; q++) {
            if (*q == '(' || *q == '[') dep++;
            else if (*q == ')' || *q == ']') dep--;
            else if (dep == 0 && (*q == ':' || (q[0] == '.' && q + 1 < d.ib && q[1] == '.'))) {
                snprintf(out, n, "Int");
                return true;
            }
        }
        if (startsWith(d.ia, d.ib, "eachindex(")) {
            snprintf(out, n, "Int");
            return true;
        }
        if (!typeOfExpr(d.ia, d.ib, t, sizeof(t), depth + 1)) return false;
        if (mapParts(t, k, v, sizeof(k))) {
            snprintf(out, n, "%s", k);
            return true;
        }
        return elemOf(t, out, n);
    }
    case JD_FORPAIR: {
        const char *ia = d.ia, *ib = d.ib;
        if (startsWith(ia, ib, "pairs(") && ib[-1] == ')') {
            ia += 6;
            ib--;
        }
        if (!typeOfExpr(ia, ib, t, sizeof(t), depth + 1) || !mapParts(t, k, v, sizeof(k))) return false;
        snprintf(out, n, "%s", d.slot == 0 ? k : v);
        return true;
    }
    default:
        return false;
    }
}

/* A field's type in a `struct` (Julia's) or `type` (Aether's) declaration. */
static bool fieldType(const char *rec, size_t rl, const char *f, size_t fl, char *out, size_t n) {
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        const char *s = NULL;
        if (startsWith(a, b, "mutable struct ")) s = skipSp(a + 15, b);
        else if (startsWord(a, b, "struct")) s = skipSp(a + 6, b);
        if (!s || !nameAt(s, b, rec, rl)) continue;
        const char *ls = lineAt(g_src, l);
        int end = blockEnd(l, indentOf(ls));
        for (int m = l + 1; end && m < end; m++) {
            const char *x, *y;
            if (!lineCode(g_src, m, &x, &y) || x >= y) continue;
            if (nameAt(x, y, f, fl)) {
                const char *q = skipSp(x + fl, y);
                return startsWith(q, y, "::") && typeX(q + 2, y, out, n);
            }
        }
    }
    return false;
}

/* The end of the operand at c: a literal, a name or a call, with its
 * postfixes. */
static const char *operandEnd(const char *c, const char *b) {
    const char *q = c;
    if (q >= b) return NULL;
    if (*q == '"') q = skipQuote(q, b) + 1;
    else if (*q == '\'') {
        if (q + 2 < b && q[2] == '\'') q += 3;
        else return NULL;
    } else if (*q == '(' || *q == '[') {
        const char *e = matchClose(q, b);
        if (!e) return NULL;
        q = e + 1;
    } else if (*q == '@') {
        q = nameEnd(q + 1, b);
    } else if (wordCh(*q)) {
        if (isdigit((unsigned char)*q)) {
            while (q < b && (isdigit((unsigned char)*q) || (*q == '.' && q + 1 < b && isdigit((unsigned char)q[1]))))
                q++;
        } else
            q = nameEnd(q, b);
    } else
        return NULL;
    for (;;) {
        if (q + 1 < b && *q == '.' && wordCh(q[1]) && !isdigit((unsigned char)q[1])) {
            q = wordEnd(q + 1, b);
            continue;
        }
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) {
            const char *e = matchClose(q, b);
            if (!e) return NULL;
            q = e + 1;
            continue;
        }
        break;
    }
    return q;
}

static bool typeOfOperand(const char *a, const char *b, char *out, size_t n, int depth) {
    char t[96] = "", k[96], v[96];
    const char *c = a;
    if (*c == '"' || *c == '\'') {
        snprintf(t, sizeof(t), "Text");
        c = *c == '"' ? skipQuote(c, b) + 1 : c + 3;
    } else if (isdigit((unsigned char)*c)) {
        const char *e = c;
        bool real = false;
        while (e < b && (isdigit((unsigned char)*e) || *e == '.')) {
            if (*e == '.') real = true;
            e++;
        }
        snprintf(t, sizeof(t), "%s", real ? "Real" : "Int");
        c = e;
    } else if (*c == '(') {
        const char *e = matchClose(c, b);
        if (!e || !typeOfExpr(c + 1, e, t, sizeof(t), depth + 1)) return false;
        c = e + 1;
    } else if (*c == '[') {
        const char *e = matchClose(c, b);
        const char *pa[256], *pb[256];
        if (!e || splitArgs(c + 1, e, pa, pb, 256) < 1 || !typeOfExpr(pa[0], pb[0], k, sizeof(k), depth + 1))
            return false;
        snprintf(t, sizeof(t), "%s[]", k);
        c = e + 1;
    } else if (wordCh(*c) || *c == '@') {
        const char *w = *c == '@' ? c : c, *we = nameEnd(*c == '@' ? c + 1 : c, b);
        if (spanIs(w, we, "true") || spanIs(w, we, "false")) {
            snprintf(t, sizeof(t), "Bool");
            c = we;
        } else if (we < b && *we == '{') {
            /* `Dict{K, V}()`, `Vector{T}()` */
            const char *e = matchClose(we, b);
            if (!e || !typeX(w, e + 1, t, sizeof(t))) return false;
            c = e + 1;
            if (c < b && *c == '(') {
                const char *f = matchClose(c, b);
                if (!f) return false;
                c = f + 1;
            }
        } else if (we + 1 < b && we[0] == '[' && we[1] == ']') {
            /* `Int[]` */
            if (!typeX(w, we, k, sizeof(k))) return false;
            snprintf(t, sizeof(t), "%s[]", k);
            c = we + 2;
        } else if (we < b && *we == '(') {
            const char *e = matchClose(we, b);
            const char *pa[4], *pb[4];
            if (!e) return false;
            int np = splitArgs(we + 1, e, pa, pb, 4);
            char a0[96] = "";
            if (np >= 1) typeOfExpr(pa[0], pb[0], a0, sizeof(a0), depth + 1);
            if (spanIs(w, we, "split")) snprintf(t, sizeof(t), "Text[]");
            else if (spanIs(w, we, "length") || spanIs(w, we, "count") || spanIs(w, we, "div") ||
                     spanIs(w, we, "Int") || spanIs(w, we, "parse_int") || spanIs(w, we, "int"))
                snprintf(t, sizeof(t), "Int");
            else if (spanIs(w, we, "sum") || spanIs(w, we, "maximum") || spanIs(w, we, "minimum") ||
                     spanIs(w, we, "first") || spanIs(w, we, "last") || spanIs(w, we, "max_of") ||
                     spanIs(w, we, "min_of")) {
                if (!a0[0] || !elemOf(a0, t, sizeof(t))) return false;
            } else if ((spanIs(w, we, "parse") || spanIs(w, we, "tryparse")) && np >= 1) {
                if (!typeX(pa[0], pb[0], t, sizeof(t))) return false;
            } else if (spanIs(w, we, "strip") || spanIs(w, we, "lowercase") || spanIs(w, we, "uppercase") ||
                       spanIs(w, we, "string") || spanIs(w, we, "join") || spanIs(w, we, "replace") ||
                       spanIs(w, we, "trim") || spanIs(w, we, "lower") || spanIs(w, we, "upper") ||
                       spanIs(w, we, "int_to_text") || spanIs(w, we, "format_float") || spanIs(w, we, "@sprintf"))
                snprintf(t, sizeof(t), "Text");
            else if (spanIs(w, we, "keys") || spanIs(w, we, "values")) {
                if (!a0[0] || !mapParts(a0, k, v, sizeof(k))) return false;
                snprintf(t, sizeof(t), "%s[]", spanIs(w, we, "keys") ? k : v);
            } else if (spanIs(w, we, "collect") && a0[0] && mapParts(a0, k, v, sizeof(k)) && !strcmp(v, "Bool")) {
                snprintf(t, sizeof(t), "%s[]", k); /* a set's items */
            } else if (spanIs(w, we, "collect") || spanIs(w, we, "sort") || spanIs(w, we, "reverse") ||
                       spanIs(w, we, "unique") || spanIs(w, we, "sorted") || spanIs(w, we, "abs")) {
                if (!a0[0]) return false;
                snprintf(t, sizeof(t), "%s", a0);
            } else if (spanIs(w, we, "haskey") || spanIs(w, we, "isempty") || spanIs(w, we, "occursin") ||
                       spanIs(w, we, "startswith") || spanIs(w, we, "endswith") || spanIs(w, we, "isnothing") ||
                       spanIs(w, we, "has") || spanIs(w, we, "contains"))
                snprintf(t, sizeof(t), "Bool");
            else if ((spanIs(w, we, "get") || spanIs(w, we, "get!")) && a0[0]) {
                if (!mapParts(a0, k, v, sizeof(k))) return false;
                snprintf(t, sizeof(t), "%s", v);
            } else if (spanIs(w, we, "round") || spanIs(w, we, "sqrt") || spanIs(w, we, "float") ||
                       spanIs(w, we, "Float64") || spanIs(w, we, "mean"))
                snprintf(t, sizeof(t), "Real");
            else if (isupper((unsigned char)*w) && isStructName(w, (size_t)(we - w)))
                snprintf(t, sizeof(t), "%.*s", (int)(we - w), w);
            else {
                /* a function of the program's own, `function f(...)::T` */
                int nl = lineCount(g_src);
                for (int l = 1; l <= nl && !t[0]; l++) {
                    const char *x, *y;
                    if (!lineCode(g_src, l, &x, &y) || !startsWord(x, y, "function")) continue;
                    const char *nm = skipSp(x + 8, y);
                    if (!nameAt(nm, y, w, (size_t)(we - w))) continue;
                    const char *po = nm + (we - w), *pe = po < y && *po == '(' ? matchClose(po, y) : NULL;
                    const char *r = pe ? skipSp(pe + 1, y) : NULL;
                    if (r && startsWith(r, y, "::") && !typeX(r + 2, y, t, sizeof(t))) return false;
                }
                if (!t[0]) return false;
            }
            c = e + 1;
        } else {
            if (!typeOfName(w, (size_t)(we - w), t, sizeof(t), depth + 1)) return false;
            c = we;
        }
    } else
        return false;
    /* the postfixes */
    while (c < b) {
        if (*c == '[') {
            const char *e = matchClose(c, b);
            if (!e) return false;
            if (mapParts(t, k, v, sizeof(k))) snprintf(t, sizeof(t), "%s", v);
            else if (!elemOf(t, k, sizeof(k))) return false;
            else snprintf(t, sizeof(t), "%s", k);
            c = e + 1;
        } else if (*c == '.' && c + 1 < b && wordCh(c[1])) {
            const char *f = c + 1, *fe = wordEnd(f, b);
            if (!fieldType(t, strlen(t), f, (size_t)(fe - f), k, sizeof(k))) return false;
            snprintf(t, sizeof(t), "%s", k);
            c = fe;
        } else
            return false;
    }
    snprintf(out, n, "%s", t);
    return t[0] != '\0';
}

static bool typeOfExpr(const char *a, const char *b, char *out, size_t n, int depth) {
    if (pscalStackLow()) return false;
    if (depth > 8) return false;
    trim(&a, &b);
    if (a >= b) return false;
    /* a comparison or a test is a Bool, a `/` a Real */
    int d = 0;
    bool slash = false;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0) {
            if ((q[0] == '=' && q + 1 < b && q[1] == '=') || (q[0] == '!' && q + 1 < b && q[1] == '=') ||
                (q[0] == '&' && q + 1 < b && q[1] == '&') || (q[0] == '|' && q + 1 < b && q[1] == '|') ||
                ((q[0] == '<' || q[0] == '>') && !(q > a && (q[-1] == '-' || q[-1] == '=')))) {
                snprintf(out, n, "Bool");
                return true;
            }
            if (*q == '/') slash = true;
        }
    }
    if (*a == '!') {
        snprintf(out, n, "Bool");
        return true;
    }
    if (slash) {
        snprintf(out, n, "Real");
        return true;
    }
    if (*a == '-') a = skipSp(a + 1, b);
    const char *e = operandEnd(a, b);
    if (!e) return false;
    char t[96];
    if (!typeOfOperand(a, e, t, sizeof(t), depth)) return false;
    /* `n * 1.0`: a Real anywhere makes the sum one */
    if (strcmp(t, "Int") == 0) {
        for (const char *q = e; q < b; q++) {
            if (*q == '"') {
                q = skipQuote(q, b);
                continue;
            }
            if (isdigit((unsigned char)*q) && (q == e || !wordCh(q[-1]))) {
                const char *r = q;
                while (r < b && (isdigit((unsigned char)*r) || *r == '.')) {
                    if (*r == '.') snprintf(t, sizeof(t), "Real");
                    r++;
                }
                q = r - 1;
            }
        }
    }
    snprintf(out, n, "%s", t);
    return true;
}

/* ---- `nothing` ---- */

/* `x = tryparse(Int, s)`: the Bool that says whether it parsed */
static void okNameFor(const char *w, size_t wl, char *out, size_t n) {
    int tries = 0, nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b)) continue;
        for (const char *c = a; c < b; c++)
            if (startsWith(c, b, "tryparse(") || startsWith(c, b, "try_parse_")) tries++;
    }
    /* a mended `let (km, ok) = ...` keeps its name */
    JlDecl d = declOf(w, wl);
    if (d.kind == JD_TRY && d.slot == 0) {
        const char *a, *b;
        if (lineCode(g_src, d.line, &a, &b)) {
            const char *p = strchr(a, '(');
            const char *e = p && p < b ? matchClose(p, b) : NULL;
            const char *pa[3], *pb[3];
            if (e && startsWord(a, b, "let") && splitArgs(p + 1, e, pa, pb, 3) == 2) {
                snprintf(out, n, "%.*s", (int)(pb[1] - pa[1]), pa[1]);
                return;
            }
        }
    }
    if (tries <= 1 && !wordSet("ok")) snprintf(out, n, "ok");
    else snprintf(out, n, "%.*sOk", (int)wl, w);
}

/* `best = nothing`, later `best = (city, km)`: the tuple's line and its parts */
typedef struct {
    int line;      /* the tuple's line */
    int np;
    char part[4][48];
    char ptype[4][48];
    char found[56];
} JlNothing;

/* `best = nothing` mended already, to `let bestFound: Bool = false; let
 * bestCity: Text = ""; let bestKm: Int = 0;`: the parts from that line */
static bool nothingVarMended(const char *w, size_t wl, JlNothing *nv) {
    char found[64];
    snprintf(found, sizeof(found), "%.*sFound", (int)wl, w);
    size_t fl = strlen(found);
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b, *f = NULL;
        if (!lineCode(g_src, l, &a, &b)) continue;
        for (const char *c = a; c < b && !f; c++)
            if ((c == a || c[-1] == ' ' || c[-1] == ';') && startsWith(c, b, "let ")) {
                const char *n0 = skipSp(c + 4, b);
                if ((size_t)(b - n0) >= fl && strncmp(n0, found, fl) == 0 && !wordCh(n0[fl])) f = n0 + fl;
            }
        if (!f) continue;
        memset(nv, 0, sizeof(*nv));
        snprintf(nv->found, sizeof(nv->found), "%s", found);
        for (const char *c = f; c < b && nv->np < 4; c++) {
            if (!(c[-1] == ' ' || c[-1] == ';') || !startsWith(c, b, "let ")) continue;
            const char *n0 = skipSp(c + 4, b), *n1 = wordEnd(n0, b);
            if ((size_t)(n1 - n0) <= wl || strncmp(n0, w, wl) != 0) continue;
            snprintf(nv->part[nv->np], sizeof(nv->part[0]), "%.*s", (int)(n1 - n0), n0);
            const char *q = skipSp(n1, b);
            if (q < b && *q == ':') {
                const char *t0 = skipSp(q + 1, b), *t1 = t0;
                while (t1 < b && *t1 != '=') t1++;
                trim(&t0, &t1);
                snprintf(nv->ptype[nv->np], sizeof(nv->ptype[0]), "%.*s", (int)(t1 - t0), t0);
            }
            nv->np++;
            c = n1;
        }
        return nv->np >= 2;
    }
    return false;
}

/* `best = (city, km)` mended already, to `bestCity = city; bestKm = km;
 * bestFound = true;` (the line the tuple hint gives): the parts from it */
static bool nothingTupleMended(const char *w, size_t wl, int from, JlNothing *nv) {
    int nl = lineCount(g_src);
    size_t fl = strlen(nv->found);
    for (int l = from + 1; l <= nl; l++) {
        const char *a, *b, *c;
        if (!lineCode(g_src, l, &a, &b)) continue;
        bool set = false;
        for (c = a; c < b && !set; c++)
            if ((c == a || !wordCh(c[-1])) && (size_t)(b - c) > fl && strncmp(c, nv->found, fl) == 0 &&
                !wordCh(c[fl])) {
                const char *q = skipSp(c + fl, b);
                set = q < b && *q == '=' && q[1] != '=' && startsWord(skipSp(q + 1, b), b, "true");
            }
        if (!set) continue;
        nv->np = 0;
        for (c = a; c < b && nv->np < 4;) {
            const char *s = skipSp(c, b), *e = s;
            while (e < b && *e != ';') e++;
            const char *n1 = wordEnd(s, e), *q = skipSp(n1, e);
            if ((size_t)(n1 - s) > wl && strncmp(s, w, wl) == 0 && isupper((unsigned char)s[wl]) &&
                !spanIs(s, n1, nv->found) && q < e && *q == '=' && q[1] != '=') {
                const char *v0 = skipSp(q + 1, e), *v1 = e;
                trim(&v0, &v1);
                snprintf(nv->part[nv->np], sizeof(nv->part[0]), "%.*s", (int)(n1 - s), s);
                if (!typeOfExpr(v0, v1, nv->ptype[nv->np], sizeof(nv->ptype[0]), 0)) return false;
                nv->np++;
            }
            c = e < b ? e + 1 : b;
        }
        if (nv->np < 2) return false;
        nv->line = l;
        return true;
    }
    return false;
}

/* the tuple that `w`, declared on line `from`, is set to later: `best = (city, km)` */
static bool tupleVarAfter(const char *w, size_t wl, int from, JlNothing *nv) {
    memset(nv, 0, sizeof(*nv));
    snprintf(nv->found, sizeof(nv->found), "%.*sFound", (int)wl, w);
    if (nothingTupleMended(w, wl, from, nv)) return true;
    int nl = lineCount(g_src);
    for (int l = from + 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || !nameAt(a, b, w, wl)) continue;
        char op = 0;
        const char *eq = assignAt(a, b, &op), *v = eq ? skipSp(eq + 1, b) : NULL;
        if (!v || op || *v != '(' || skipSp(a + wl, b) != eq) continue;
        const char *e = matchClose(v, b);
        const char *pa[4], *pb[4];
        int np = e ? splitArgs(v + 1, e, pa, pb, 4) : 0;
        if (np < 2) return false;
        nv->line = l;
        nv->np = np;
        for (int i = 0; i < np; i++) {
            if (wordEnd(pa[i], pb[i]) == pb[i] && pb[i] > pa[i])
                snprintf(nv->part[i], sizeof(nv->part[i]), "%.*s%c%.*s", (int)wl, w, toupper((unsigned char)*pa[i]),
                         (int)(pb[i] - pa[i] - 1), pa[i] + 1);
            else
                snprintf(nv->part[i], sizeof(nv->part[i]), "%.*s%d", (int)wl, w, i + 1);
            if (!typeOfExpr(pa[i], pb[i], nv->ptype[i], sizeof(nv->ptype[i]), 0)) return false;
        }
        return true;
    }
    return false;
}

static bool nothingVar(const char *w, size_t wl, JlNothing *nv) {
    JlDecl d = declOf(w, wl);
    if (!nothingDecl(d)) return nothingVarMended(w, wl, nv);
    return tupleVarAfter(w, wl, d.line, nv);
}

static const char *zeroOf(const char *t) {
    return strcmp(t, "Text") == 0 ? "\"\"" : strcmp(t, "Real") == 0 ? "0.0" : strcmp(t, "Bool") == 0 ? "false"
                                                                                                     : "0";
}

/* `best[0]` somewhere: the tuple's indexes count from 0, as Aether's do. Not
 * on a line mended already (it ends `;`): `let name: Text = trim(parts[0]);`
 * was the hint's own shift, and the lines still in Julia count from 1 (a walk
 * ahead of a model tester's Julia series, round 1162, where the next line was
 * told `parts[2]` for Julia's `parts[2]`). */
static bool tupleZeroBased(const char *w, size_t wl) {
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || lineMended(g_src, l)) continue;
        for (const char *c = a; c + wl + 3 <= b; c++)
            if (strncmp(c, w, wl) == 0 && (c == a || !wordCh(c[-1])) && strncmp(c + wl, "[0]", 3) == 0) return true;
    }
    return false;
}

/* `w === nothing` and the like, as Aether's Bool */
static bool nothingTest(JlBuf *o, const char *w, size_t wl, bool isNothing) {
    JlDecl d = declOf(w, wl);
    JlNothing nv;
    char ok[64];
    if (d.kind == JD_TRY && d.slot == 0) {
        okNameFor(w, wl, ok, sizeof(ok));
        bfmt(o, "%s%s", isNothing ? "!" : "", ok);
    } else if (nothingVar(w, wl, &nv))
        bfmt(o, "%s%s", isNothing ? "!" : "", nv.found);
    else
        return false;
    return o->ok;
}

/* ---- Julia's expressions ---- */

static bool xlExpr(JlBuf *o, const char *a, const char *b);

static bool xlArgs(JlBuf *o, const char *a, const char *b) {
    const char *pa[12], *pb[12];
    int n = splitArgs(a, b, pa, pb, 12);
    if (n < 0) return false;
    for (int i = 0; i < n; i++) {
        if (i) bput(o, ", ");
        if (!xlExpr(o, pa[i], pb[i])) return false;
    }
    return o->ok;
}

/* an index into a list counted from 1, counted from 0 */
static bool xlIndex(JlBuf *o, const char *base, const char *a, const char *b) {
    trim(&a, &b);
    if (a >= b) return false;
    if (g_zero && !startsWith(a, b, "end")) return xlExpr(o, a, b);
    /* a list the program reads as `best[0]` counts from 0 already (a model tester's round 815) */
    if (base && *base && !startsWith(a, b, "end") && tupleZeroBased(base, strlen(base))) return xlExpr(o, a, b);
    if (wordEnd(a, b) == b && isdigit((unsigned char)*a)) {
        long v = strtol(a, NULL, 10);
        if (v < 1) return false;
        bfmt(o, "%ld", v - 1);
        size_t bl = strlen(base);
        bool known = false;
        for (int i = 0; i < g_nshift; i++) known |= strcmp(g_shift[i], base) == 0;
        if (!known && g_nshift < 4 && bl > 0 && bl < sizeof(g_shift[0]) && wordEnd(base, base + bl) == base + bl)
            snprintf(g_shift[g_nshift++], sizeof(g_shift[0]), "%s", base);
    } else if (spanIs(a, b, "end"))
        bfmt(o, "length(%s) - 1", base);
    else if (startsWith(a, b, "end")) {
        const char *q = skipSp(a + 3, b);
        if (q >= b || *q != '-') return false;
        bfmt(o, "length(%s) - 1 ", base);
        bputn(o, q, (size_t)(b - q));
    } else if (endsWith(a, b, "+ 1") || endsWith(a, b, "+1")) {
        const char *e = b - (b[-2] == '+' ? 2 : 3);
        while (e > a && e[-1] == ' ') e--;
        return xlExpr(o, a, e);
    } else {
        bool simple = wordEnd(a, b) == b;
        if (!simple) bput(o, "(");
        if (!xlExpr(o, a, b)) return false;
        bput(o, simple ? " - 1" : ") - 1");
    }
    return o->ok;
}

static bool xlOperand(JlBuf *o, const char *a, const char *b) {
    char t[800];
    JlBuf tb;
    binit(&tb, t, sizeof(t));
    const char *c = a;
    if (*c == '"') {
        const char *e = skipQuote(c, b);
        if (interpIn(c, e)) return false;
        bputn(&tb, c, (size_t)(e + 1 - c));
        c = e + 1;
    } else if (*c == '\'') {
        if (c + 2 >= b || c[2] != '\'' || c[1] == '"') return false;
        bfmt(&tb, "\"%c\"", c[1]);
        c += 3;
    } else if (*c == '(') {
        const char *e = matchClose(c, b);
        if (!e) return false;
        bput(&tb, "(");
        if (!xlArgs(&tb, c + 1, e)) return false;
        bput(&tb, ")");
        c = e + 1;
    } else if (*c == '[') {
        const char *e = matchClose(c, b);
        if (!e) return false;
        for (const char *q = c; q + 4 < e; q++)
            if (strncmp(q, " for ", 5) == 0) return false; /* a comprehension */
        bput(&tb, "[");
        if (!xlArgs(&tb, c + 1, e)) return false;
        bput(&tb, "]");
        c = e + 1;
    } else if (isdigit((unsigned char)*c)) {
        const char *e = c;
        while (e < b && (isdigit((unsigned char)*e) || (*e == '.' && e + 1 < b && isdigit((unsigned char)e[1])))) e++;
        if (e < b && (isalpha((unsigned char)*e) || *e == '_')) return false;
        bputn(&tb, c, (size_t)(e - c));
        c = e;
    } else if (wordCh(*c)) {
        const char *w = c, *we = nameEnd(c, b);
        size_t wl = (size_t)(we - w);
        char ty[96];
        if (spanIs(w, we, "true") || spanIs(w, we, "false")) {
            bputn(&tb, w, wl);
            c = we;
        } else if (spanIs(w, we, "nothing") || spanIs(w, we, "missing") || spanIs(w, we, "function") ||
                   spanIs(w, we, "do") || spanIs(w, we, "end")) {
            return false;
        } else if (we < b && *we == '{') {
            /* `Dict{K, V}()`, `Vector{T}()` */
            const char *e = matchClose(we, b);
            if (!e || e + 2 >= b + 1 || e[1] != '(') return false;
            const char *f = matchClose(e + 1, b);
            if (!f) return false;
            const char *x = e + 2, *y = f;
            trim(&x, &y);
            if (spanIs(w, we, "Dict") || spanIs(w, we, "Set")) {
                if (x != y) return false;
                bput(&tb, "{}");
            } else if (spanIs(w, we, "Vector") || spanIs(w, we, "Array")) {
                if (x != y) return false;
                bput(&tb, "[]");
            } else
                return false;
            c = f + 1;
        } else if (we + 1 < b && we[0] == '[' && we[1] == ']' && typeX(w, we, ty, sizeof(ty))) {
            bput(&tb, "[]");
            c = we + 2;
        } else if (we < b && *we == '(') {
            const char *e = matchClose(we, b);
            if (!e) return false;
            const char *pa[6], *pb[6];
            int np = splitArgs(we + 1, e, pa, pb, 6);
            /* `sort(xs; rev = true)` and keywords: the parts after `;` */
            bool rev = false;
            for (int i = 0; i < np; i++) {
                const char *sc = NULL;
                /* not a `;` in a text: `split(line, ";")` (a walk ahead of a
                 * model tester's Julia series, round 1162) */
                for (const char *q = pa[i]; q < pb[i]; q++) {
                    if (*q == '"') {
                        q = skipQuote(q, pb[i]);
                        if (q >= pb[i]) break;
                        continue;
                    }
                    if (*q == ';') sc = q;
                }
                const char *x = sc ? sc + 1 : pa[i];
                x = skipSp(x, pb[i]);
                if (startsWith(x, pb[i], "rev")) {
                    const char *v = strchr(x, '=');
                    if (!v || v >= pb[i]) return false;
                    v = skipSp(v + 1, pb[i]);
                    if (!spanIs(v, pb[i], "true")) return false;
                    rev = true;
                    if (sc) pb[i] = sc;
                    else { np = i; break; }
                } else if (startsWith(x, pb[i], "by") || startsWith(x, pb[i], "lt") || startsWith(x, pb[i], "dims") ||
                           startsWith(x, pb[i], "digits") || startsWith(x, pb[i], "keepempty") || sc)
                    return false;
            }
            char a0[400] = "", a1[400] = "", a2[400] = "";
            JlBuf b0, b1, b2;
            binit(&b0, a0, sizeof(a0));
            binit(&b1, a1, sizeof(a1));
            binit(&b2, a2, sizeof(a2));
            bool tparse = spanIs(w, we, "parse") || spanIs(w, we, "tryparse");
            if (np >= 1 && !tparse && !xlExpr(&b0, pa[0], pb[0])) return false;
            if (np >= 2 && !xlExpr(&b1, pa[1], pb[1])) return false;
            if (np >= 3 && !xlExpr(&b2, pa[2], pb[2])) return false;
            char t0[96] = "";
            if (np >= 1) typeOfExpr(pa[0], pb[0], t0, sizeof(t0), 0);
            if (spanIs(w, we, "length") && np == 1) bfmt(&tb, "length(%s)", a0);
            else if (spanIs(w, we, "sum") && np == 1) bfmt(&tb, "sum(%s)", a0);
            else if (spanIs(w, we, "maximum") && np == 1) bfmt(&tb, "max_of(%s)", a0);
            else if (spanIs(w, we, "minimum") && np == 1) bfmt(&tb, "min_of(%s)", a0);
            else if ((spanIs(w, we, "keys") || spanIs(w, we, "values")) && np == 1)
                bfmt(&tb, "%.*s(%s)", (int)wl, w, a0);
            /* a `Set{String}()`, a map to `true` here: its items are its keys */
            else if (spanIs(w, we, "collect") && np == 1 && strncmp(t0, "Map[", 4) == 0 &&
                     strlen(t0) > 7 && strcmp(t0 + strlen(t0) - 7, ", Bool]") == 0)
                bfmt(&tb, "keys(%s)", a0);
            else if (spanIs(w, we, "collect") && np == 1) bput(&tb, a0);
            else if (spanIs(w, we, "sort") && np == 1) bfmt(&tb, "%s(%s)", rev ? "sorted_desc" : "sorted", a0);
            else if (spanIs(w, we, "reverse") && np == 1) bfmt(&tb, "reversed(%s)", a0);
            else if (spanIs(w, we, "split") && (np == 1 || np == 2)) bfmt(&tb, "split(%s, %s)", a0, np == 2 ? a1 : "\" \"");
            else if (spanIs(w, we, "join") && np == 2) bfmt(&tb, "join(%s, %s)", a0, a1);
            else if (spanIs(w, we, "strip") && np == 1) bfmt(&tb, "trim(%s)", a0);
            else if (spanIs(w, we, "lowercase") && np == 1) bfmt(&tb, "lower(%s)", a0);
            else if (spanIs(w, we, "uppercase") && np == 1) bfmt(&tb, "upper(%s)", a0);
            else if (spanIs(w, we, "haskey") && np == 2) bfmt(&tb, "has(%s, %s)", a0, a1);
            else if (spanIs(w, we, "get") && np == 3) bfmt(&tb, "get(%s, %s, %s)", a0, a1, a2);
            else if (spanIs(w, we, "occursin") && np == 2) bfmt(&tb, "contains(%s, %s)", a1, a0);
            else if (spanIs(w, we, "startswith") && np == 2) bfmt(&tb, "starts_with(%s, %s)", a0, a1);
            else if (spanIs(w, we, "endswith") && np == 2) bfmt(&tb, "ends_with(%s, %s)", a0, a1);
            else if (spanIs(w, we, "isempty") && np == 1) bfmt(&tb, "(length(%s) == 0)", a0);
            else if (spanIs(w, we, "abs") && np == 1) bfmt(&tb, "abs(%s)", a0);
            else if (spanIs(w, we, "first") && np == 1 && wordEnd(a0, a0 + strlen(a0)) == a0 + strlen(a0))
                bfmt(&tb, "%s[0]", a0);
            else if (spanIs(w, we, "last") && np == 1 && wordEnd(a0, a0 + strlen(a0)) == a0 + strlen(a0))
                bfmt(&tb, "%s[length(%s) - 1]", a0, a0);
            else if (spanIs(w, we, "parse") && np == 2) {
                if (!typeX(pa[0], pb[0], ty, sizeof(ty))) return false;
                if (!strcmp(ty, "Int")) bfmt(&tb, "parse_int(%s)", a1);
                else if (!strcmp(ty, "Real")) bfmt(&tb, "parse_float(%s)", a1);
                else return false;
            } else if (spanIs(w, we, "string") && np == 1) {
                if (!strcmp(t0, "Int")) bfmt(&tb, "int_to_text(%s)", a0);
                else if (!strcmp(t0, "Real")) bfmt(&tb, "real_to_text(%s)", a0);
                else if (!strcmp(t0, "Text")) bput(&tb, a0);
                else return false;
            } else if ((spanIs(w, we, "Float64") || spanIs(w, we, "float")) && np == 1)
                bfmt(&tb, "(%s * 1.0)", a0);
            else if (spanIs(w, we, "isnothing") && np == 1 && wordEnd(pa[0], pb[0]) == pb[0]) {
                if (!nothingTest(&tb, pa[0], (size_t)(pb[0] - pa[0]), true)) return false;
            } else if (spanIs(w, we, "tryparse") || spanIs(w, we, "push!") || spanIs(w, we, "get!") ||
                       spanIs(w, we, "append!") || spanIs(w, we, "println") || spanIs(w, we, "print") ||
                       spanIs(w, we, "round") || we[-1] == '!')
                return false;
            else if (isupper((unsigned char)*w) && isStructName(w, wl)) {
                /* `Trip(city, km)` is `new Trip { city: city, km: km }` */
                int nl = lineCount(g_src), sl = 0;
                for (int l = 1; l <= nl && !sl; l++) {
                    const char *x, *y;
                    if (!lineCode(g_src, l, &x, &y)) continue;
                    const char *s = startsWith(x, y, "mutable struct ") ? skipSp(x + 15, y)
                                    : startsWord(x, y, "struct")       ? skipSp(x + 6, y)
                                                                       : NULL;
                    if (s && nameAt(s, y, w, wl)) sl = l;
                }
                int end = sl ? blockEnd(sl, indentOf(lineAt(g_src, sl))) : 0;
                if (!end) return false;
                bfmt(&tb, "new %.*s { ", (int)wl, w);
                int fi = 0;
                for (int m = sl + 1; m < end; m++) {
                    const char *x, *y;
                    if (!lineCode(g_src, m, &x, &y) || x >= y) continue;
                    const char *fe = wordEnd(x, y);
                    if (fi >= np) return false;
                    char av[300];
                    JlBuf ab;
                    binit(&ab, av, sizeof(av));
                    if (!xlExpr(&ab, pa[fi], pb[fi])) return false;
                    bfmt(&tb, "%s%.*s: %s", fi ? ", " : "", (int)(fe - x), x, av);
                    fi++;
                }
                if (fi != np) return false;
                bput(&tb, " }");
            } else {
                bputn(&tb, w, wl);
                bput(&tb, "(");
                if (np >= 1) bput(&tb, a0);
                if (np >= 2) bfmt(&tb, ", %s", a1);
                if (np >= 3) bfmt(&tb, ", %s", a2);
                if (np > 3) {
                    for (int i = 3; i < np; i++) {
                        bput(&tb, ", ");
                        if (!xlExpr(&tb, pa[i], pb[i])) return false;
                    }
                }
                bput(&tb, ")");
            }
            if (!b0.ok || !b1.ok || !b2.ok) return false;
            c = e + 1;
        } else {
            JlNothing nv;
            if (nothingVar(w, wl, &nv)) {
                /* `best[2]` is `bestKm` */
                if (we < b && *we == '[') {
                    const char *e = matchClose(we, b);
                    if (!e) return false;
                    const char *x = we + 1, *y = e;
                    trim(&x, &y);
                    long i = wordEnd(x, y) == y && isdigit((unsigned char)*x) ? strtol(x, NULL, 10) : -1;
                    /* a program that reads `best[0]` counts from 0 already (a model tester's round 814) */
                    if (!tupleZeroBased(w, wl)) i--;
                    if (i < 0 || i >= nv.np) return false;
                    bput(&tb, nv.part[i]);
                    c = e + 1;
                } else
                    return false;
            } else {
                bputn(&tb, w, wl);
                c = we;
            }
        }
    } else
        return false;
    /* the postfixes */
    while (c < b) {
        if (*c == '[') {
            const char *e = matchClose(c, b);
            if (!e) return false;
            char ty[96] = "", k[96], v[96];
            bool known = typeOfOperand(a, c, ty, sizeof(ty), 0);
            const char *x = c + 1, *y = e;
            trim(&x, &y);
            char base[400];
            snprintf(base, sizeof(base), "%s", t);
            bput(&tb, "[");
            if ((known && mapParts(ty, k, v, sizeof(k))) || (!known && *x == '"')) {
                if (!xlExpr(&tb, x, y)) return false;
            } else if (known && isListType(ty)) {
                if (!xlIndex(&tb, base, x, y)) return false;
            } else
                return false;
            bput(&tb, "]");
            c = e + 1;
            continue;
        }
        if (*c == '.' && c + 1 < b && wordCh(c[1])) {
            const char *fe = wordEnd(c + 1, b);
            if (fe < b && *fe == '(') return false;
            bputn(&tb, c, (size_t)(fe - c));
            c = fe;
            continue;
        }
        return false;
    }
    if (!tb.ok) return false;
    bput(o, t);
    return o->ok;
}

/* `expr` as Aether writes it, or false. */
static bool xlExpr(JlBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    /* `isempty(late) ? "none" : join(...)`: Aether has `c ? a : b` too (a
     * walk ahead of a model tester's Julia series, round 1162) */
    {
        const char *qm = NULL, *col = NULL;
        int d = 0;
        bool inq = false;
        for (const char *q = a; q < b; q++) {
            if (inq) {
                if (*q == '\\' && q + 1 < b) q++;
                else if (*q == '"') inq = false;
                continue;
            }
            if (*q == '"') inq = true;
            else if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') d--;
            else if (d == 0 && q > a && q + 1 < b && q[-1] == ' ' && q[1] == ' ') {
                if (*q == '?' && !qm) qm = q;
                else if (*q == ':' && qm && !col) col = q;
            }
        }
        if (qm && col) {
            if (!xlExpr(o, a, qm)) return false;
            bput(o, " ? ");
            if (!xlExpr(o, qm + 1, col)) return false;
            bput(o, " : ");
            return xlExpr(o, col + 1, b);
        }
    }
    const char *c = a;
    while (c < b) {
        if (*c == ' ' || *c == '\t') {
            bputn(o, c, 1);
            c++;
            continue;
        }
        if (startsWith(c, b, "===") || startsWith(c, b, "!==")) {
            bput(o, *c == '=' ? "==" : "!=");
            c += 3;
            continue;
        }
        if ((c[0] == '-' || c[0] == '=') && c + 1 < b && c[1] == '>') return false; /* a closure, a pair */
        if (*c == '^' || *c == '?' || *c == ':' || *c == '$' || (unsigned char)*c >= 0x80) return false;
        if (*c == '.' && c + 1 < b && strchr("+-*/=<>!", c[1])) return false; /* broadcasting */
        if (strchr("+-*/%<>=!&|", *c)) {
            bputn(o, c, 1);
            c++;
            continue;
        }
        const char *e = operandEnd(c, b);
        if (!e) return false;
        /* `x === nothing`, `x !== nothing` */
        if (wordEnd(c, e) == e && !isdigit((unsigned char)*c)) {
            const char *q = skipSp(e, b);
            if (startsWith(q, b, "===") || startsWith(q, b, "!==") || startsWith(q, b, "==") ||
                startsWith(q, b, "!=")) {
                bool neg = *q == '!';
                const char *r = skipSp(q + (q[2] == '=' ? 3 : 2), b);
                if (startsWord(r, b, "nothing")) {
                    if (!nothingTest(o, c, (size_t)(e - c), !neg)) return false;
                    c = r + 7;
                    continue;
                }
                /* `best == ("", 0)`, the tuple's "not set yet" (a model tester's round 814) */
                JlNothing tv;
                const char *rc = *r == '(' ? matchClose(r, b) : NULL;
                if (rc && nothingVar(c, (size_t)(e - c), &tv)) {
                    bfmt(o, "%s%s", neg ? "" : "!", tv.found);
                    c = rc + 1;
                    continue;
                }
            }
        }
        if (!xlOperand(o, c, e)) return false;
        c = e;
    }
    return o->ok;
}

/* ---- printing ---- */

/* `@sprintf("%.1f", x)`'s format with its arguments as println's */
static bool xlFormat(JlBuf *o, const char *fa, const char *fb, const char **pa, const char **pb, int np, int *nargs,
                     bool *newline) {
    int ai = 0;
    const char *seg = fa;
    bool any = *nargs > 0;
    for (const char *q = fa; q <= fb; q++) {
        bool spec = q < fb && *q == '%';
        bool nl = q + 1 < fb && q[0] == '\\' && q[1] == 'n' && q + 2 == fb;
        if (q < fb && !spec && !nl) {
            if (*q == '\\') q++;
            continue;
        }
        if (q > seg) {
            bfmt(o, "%s\"%.*s\"", any ? ", " : "", (int)(q - seg), seg);
            any = true;
        }
        if (q == fb) break;
        if (nl) {
            if (newline) *newline = true;
            break;
        }
        const char *p = q + 1;
        int prec = -1;
        if (p < fb && *p == '%') {
            bfmt(o, "%s\"%%\"", any ? ", " : "");
            any = true;
            q = p;
            seg = p + 1;
            continue;
        }
        if (p < fb && *p == '.' && p + 2 < fb && isdigit((unsigned char)p[1]) && p[2] == 'f') {
            prec = p[1] - '0';
            p += 3;
        } else if (p < fb && (*p == 'd' || *p == 's' || *p == 'i'))
            p++;
        else if (p < fb && *p == 'f') {
            prec = 6;
            p++;
        } else
            return false; /* a width */
        if (ai >= np) return false;
        bput(o, any ? ", " : "");
        if (prec >= 0) bput(o, "format_float(");
        if (!xlExpr(o, pa[ai], pb[ai])) return false;
        if (prec >= 0) bfmt(o, ", %d)", prec);
        ai++;
        any = true;
        q = p - 1;
        seg = p;
    }
    if (ai != np) return false;
    *nargs = any ? 1 : 0;
    return o->ok;
}

/* one of println's arguments: an interpolated text, `@sprintf(...)`, or a value */
static bool xlPrintArg(JlBuf *o, const char *a, const char *b, int *nargs) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (*a == '"' && skipQuote(a, b) == b - 1) {
        const char *e = b - 1, *seg = a + 1;
        for (const char *d = a + 1; d <= e; d++) {
            bool at = d < e && *d == '$' && d + 1 < e && (isalpha((unsigned char)d[1]) || d[1] == '_' || d[1] == '(');
            if (d < e && *d == '\\') {
                d++;
                continue;
            }
            if (d < e && !at) continue;
            if (d > seg) {
                bfmt(o, "%s\"%.*s\"", *nargs ? ", " : "", (int)(d - seg), seg);
                (*nargs)++;
            }
            if (d == e) break;
            const char *xa, *xb;
            if (d[1] == '(') {
                const char *cl = matchClose(d + 1, e);
                if (!cl) return false;
                xa = d + 2;
                xb = cl;
                seg = cl + 1;
            } else {
                xa = d + 1;
                xb = wordEnd(xa, e);
                seg = xb;
            }
            if (!xlPrintArg(o, xa, xb, nargs)) return false;
            d = seg - 1;
        }
        return o->ok;
    }
    if (startsWith(a, b, "@sprintf(") && b[-1] == ')') {
        const char *pa[8], *pb[8];
        int np = splitArgs(a + 9, b - 1, pa, pb, 8);
        if (np < 1 || *pa[0] != '"') return false;
        return xlFormat(o, pa[0] + 1, pb[0] - 1, pa + 1, pb + 1, np - 1, nargs, NULL);
    }
    /* `round(x, digits = 1)` */
    if (startsWith(a, b, "round(") && b[-1] == ')') {
        const char *pa[3], *pb[3];
        int np = splitArgs(a + 6, b - 1, pa, pb, 3);
        const char *dg = np == 2 ? strstr(pa[1], "digits") : NULL;
        if (np == 1 && wordEnd(a + 6, b - 1) == b - 1) {
            /* round(x): a whole number */
        }
        if (dg && dg < pb[1]) {
            const char *v = strchr(dg, '=');
            v = v ? skipSp(v + 1, pb[1]) : NULL;
            if (!v || !isdigit((unsigned char)*v)) return false;
            bput(o, *nargs ? ", format_float(" : "format_float(");
            if (!xlExpr(o, pa[0], pb[0])) return false;
            bfmt(o, ", %c)", *v);
            (*nargs)++;
            return o->ok;
        }
    }
    if (*nargs) bput(o, ", ");
    if (!xlExpr(o, a, b)) return false;
    (*nargs)++;
    return o->ok;
}

/* `println(...)`, `print(...)`, `@printf(...)` as Aether's `fx { println(...); }` */
static bool xlPrintLine(JlBuf *o, const char *a, const char *b) {
    bool printf = startsWith(a, b, "@printf(");
    bool ln = startsWith(a, b, "println(");
    if (!printf && !ln && !startsWith(a, b, "print(")) return false;
    const char *p = memchr(a, '(', (size_t)(b - a)), *e = matchClose(p, b);
    if (!e || e + 1 != b) return false;
    char args[800];
    JlBuf ab;
    binit(&ab, args, sizeof(args));
    int nargs = 0;
    if (printf) {
        const char *pa[8], *pb[8];
        int np = splitArgs(p + 1, e, pa, pb, 8);
        if (np < 1 || *pa[0] != '"') return false;
        bool nl = false;
        if (!xlFormat(&ab, pa[0] + 1, pb[0] - 1, pa + 1, pb + 1, np - 1, &nargs, &nl)) return false;
        ln = nl;
    } else {
        const char *pa[12], *pb[12];
        int np = splitArgs(p + 1, e, pa, pb, 12);
        if (np < 0) return false;
        for (int i = 0; i < np; i++)
            if (!xlPrintArg(&ab, pa[i], pb[i], &nargs)) return false;
    }
    if (!ab.ok) return false;
    bfmt(o, "fx { %s(%s); }", ln ? "println" : "print", nargs ? args : "\"\"");
    return o->ok;
}

/* ---- the note on the other Julia lines ---- */

enum {
    JF_BLOCK = 1 << 0, JF_LET = 1 << 1, JF_DICT = 1 << 2, JF_PUSH = 1 << 3, JF_INDEX = 1 << 4, JF_NOTHING = 1 << 5,
    JF_PRINT = 1 << 6, JF_LAMBDA = 1 << 7, JF_GLOBAL = 1 << 8, JF_RETURN = 1 << 9, JF_TYPE = 1 << 10,
    JF_STRUCT = 1 << 11, JF_USING = 1 << 12, JF_RANGE = 1 << 13,
};

static unsigned jlFormsOf(int line, const char *a, const char *b) {
    unsigned f = 0;
    if (startsWord(a, b, "using") || startsWord(a, b, "import")) return JF_USING;
    /* Aether's own lines, mended already */
    if (startsWord(a, b, "fn") || startsWord(a, b, "type") || startsWord(a, b, "loop") || startsWord(a, b, "ret") ||
        startsWith(a, b, "fx {") || spanIs(a, b, "}") || spanIs(a, b, "} else {"))
        return 0;
    if (startsWith(a, b, "mutable struct ") || startsWord(a, b, "struct")) f |= JF_STRUCT;
    bool aetherBlock = endsWith(a, b, "{");
    if (startsWord(a, b, "function") || ((startsWord(a, b, "for") || startsWord(a, b, "while") ||
                                          startsWord(a, b, "if")) && !aetherBlock) ||
        startsWord(a, b, "elseif") || spanIs(a, b, "else") || spanIs(a, b, "end"))
        f |= JF_BLOCK;
    if (startsWord(a, b, "for")) {
        const char *in = strstr(a, " in ");
        if (in && in < b && memchr(in, ':', (size_t)(b - in))) f |= JF_RANGE;
    }
    if (startsWord(a, b, "global") || startsWord(a, b, "local")) f |= JF_GLOBAL;
    if (startsWord(a, b, "return")) f |= JF_RETURN;
    bool inFx = strstr(a, "fx {") && strstr(a, "fx {") < b;
    if (!inFx && (startsWith(a, b, "println(") || startsWith(a, b, "print(") || startsWith(a, b, "@printf(")))
        f |= JF_PRINT;
    /* a mended `let name: Map[Text, Int[]] = ...`: its type is Aether's */
    const char *scan = a;
    if (startsWord(a, b, "let")) {
        char lop = 0;
        const char *leq = assignAt(a, b, &lop);
        if (leq && !lop) scan = leq + 1;
    }
    for (const char *c = scan; c < b; c++) {
        if (*c == '"') {
            const char *e = skipQuote(c, b);
            if (interpIn(c, e)) f |= JF_PRINT;
            c = e;
            continue;
        }
        bool ws = c == scan || !(wordCh(c[-1]) || c[-1] == '.');
        if (c[0] == '-' && c + 1 < b && c[1] == '>') f |= JF_LAMBDA;
        else if (c[0] == ':' && c + 1 < b && c[1] == ':') f |= JF_TYPE;
        else if (!ws) continue;
        else if (startsWith(c, b, "push!(") || startsWith(c, b, "get!(") || startsWith(c, b, "append!(") ||
                 startsWith(c, b, "sort!("))
            f |= JF_PUSH;
        else if (startsWith(c, b, "Dict{") || startsWith(c, b, "Dict(") || startsWith(c, b, "haskey("))
            f |= JF_DICT;
        else if (startsWord(c, b, "nothing") || startsWith(c, b, "tryparse(") || startsWith(c, b, "isnothing("))
            f |= JF_NOTHING;
        else if (startsWith(c, b, "@sprintf(")) f |= JF_PRINT;
        else if (startsWith(c, b, "String[]") || startsWith(c, b, "Int[]") || startsWith(c, b, "Float64[]") ||
                 startsWith(c, b, "Vector{"))
            f |= JF_TYPE;
    }
    /* a name's first assignment, without `let` */
    if (!startsWord(a, b, "let") && wordCh(*a) && !isdigit((unsigned char)*a)) {
        const char *s = a;
        if (startsWord(s, b, "global") || startsWord(s, b, "local") || startsWord(s, b, "const"))
            s = skipSp(wordEnd(s, b), b);
        const char *we = wordEnd(s, b);
        char op = 0;
        const char *eq = assignAt(s, b, &op);
        if (we > s && eq && !op && (skipSp(we, b) == eq || startsWith(skipSp(we, b), b, "::"))) {
            JlDecl d = declOf(s, (size_t)(we - s));
            /* `bestCity = city; bestKm = km; bestFound = true;`, a tuple line mended as the hint wrote it:
             * its names are the parts that `best = nothing`'s line declares, and a `let` here would
             * make new ones inside the block */
            JlNothing nv;
            bool part = false;
            for (const char *t = s + 1; t + 5 <= b && !part; t++) {
                if (strncmp(t, "Found", 5) != 0 || (t + 5 < b && wordCh(t[5]))) continue;
                const char *w0 = t;
                while (w0 > a && wordCh(w0[-1])) w0--;
                size_t wl = (size_t)(t - w0);
                part = wl > 0 && wl < (size_t)(we - s) && strncmp(s, w0, wl) == 0 &&
                       isupper((unsigned char)s[wl]) && nothingVar(w0, wl, &nv) && nv.line == line;
            }
            if (d.line == line && (d.kind == JD_ASSIGN || d.kind == JD_TRY) && !part) f |= JF_LET;
        }
    }
    /* `parts[2]`: counted from 1, but only beside another Julia form */
    if (f)
        for (const char *c = a; c + 2 < b; c++)
            if (c[0] == '[' && (isdigit((unsigned char)c[1]) || startsWord(c + 1, b, "end")) && c > a &&
                wordCh(c[-1])) {
                f |= JF_INDEX;
                break;
            }
    return f;
}

static int formItems(unsigned forms, const char **items) {
    static const struct { unsigned f; const char *text; } kItems[] = {
        { JF_BLOCK, "a block is `{ ... }`: `function f(x::Int)` is `fn f(x: Int) -> Int {`, `for x in xs` is "
                    "`loop x in xs {`, `if c` is `if c {`, and each `end` is `}`" },
        { JF_LET, "a first assignment is a `let`, typed for a list or a map: `xs = String[]` is "
                  "`let xs: Text[] = [];`" },
        { JF_INDEX, "a list counts from 0: `parts[1]` is `parts[0]`" },
        { JF_NOTHING, "`x = tryparse(Int, s)` is `let (x, ok) = try_parse_int(s);`, and `x === nothing` is `!ok`" },
        { JF_DICT, "`Dict{String, Int}()` is `{}`, typed `Map[Text, Int]`" },
        { JF_PUSH, "`push!(xs, v)` is `xs = xs + [v];`, `push!(get!(d, k, Int[]), v)` is "
                   "`d[k] = get(d, k, []) + [v];`" },
        { JF_PRINT, "`println(\"a $x\")` is `fx { println(\"a \", x); }`, `@sprintf(\"%.1f\", x)` is "
                    "`format_float(x, 1)`" },
        { JF_GLOBAL, "`global n += 1` is `n += 1;`" },
        { JF_LAMBDA, "no closures: `sort(xs, by = x -> ...)` is a record per item, sorted with "
                     "`sorted_by(rs, \"field\")`" },
        { JF_RETURN, "`return x` is `ret x;`" },
        { JF_RANGE, "`for i in 1:n` is `loop i in 1..n + 1 {`" },
        { JF_TYPE, "`String` is `Text`, `Float64` is `Real`, `Vector{Int}` is `Int[]`" },
        { JF_STRUCT, "`struct P ... end` is `type P { x: Int; }`, and `P(1, 2)` is `new P { x: 1, y: 2 }`" },
        { JF_USING, "leave out `using`" },
    };
    int n = 0;
    for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); i++)
        if (forms & kItems[i].f) items[n++] = kItems[i].text;
    return n;
}

static void restNote(int skipFrom, int skipTo, int skipAlso, int skipAlso2, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    int nl = lineCount(g_src);
    note[0] = '\0';
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if ((l >= skipFrom && l <= skipTo) || l == skipAlso || l == skipAlso2) continue;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        unsigned f = jlFormsOf(l, a, b);
        if (f) {
            forms |= f;
            count++;
            if (!first) first = l;
            last = l;
        }
    }
    if (count < 3) return;
    const char *items[24];
    int ni = formItems(forms, items);
    JlBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still Julia, and the build tells them one at a time: in Aether, ", count,
         first, last);
    size_t keep = nb.u;
    for (int i = 0; i < ni; i++) {
        size_t before = nb.u;
        bfmt(&nb, "%s%s", i ? "; " : "", items[i]);
        if (!nb.ok || nb.u > 760) {
            nb.ok = true;
            nb.u = before;
            note[nb.u] = '\0';
            bput(&nb, "; the rest line by line");
            break;
        }
        keep = nb.u;
    }
    (void)keep;
    bput(&nb, ".");
    if (!nb.ok) note[0] = '\0';
}

static PSCAL_THREAD_LOCAL char g_jlHint[2600];

/* " Line 12's `parts[1]` is `parts[0]` too.": a line not mended yet that
 * indexes a list this hint's line shifted */
static void shiftNote(int skipFrom, int skipTo, int skipAlso, int skipAlso2, char *note, size_t n) {
    JlBuf nb;
    binit(&nb, note, n);
    int told = 0, nl = lineCount(g_src);
    for (int l = 1; l <= nl && told < 3; l++) {
        const char *a, *b;
        if ((l >= skipFrom && l <= skipTo) || l == skipAlso || l == skipAlso2) continue;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        /* mended lines are Aether's, counted from 0 */
        if (!juliaCallIn(a, b) &&
            (startsWord(a, b, "let") || startsWith(a, b, "fx {") || lineMended(g_src, l) || b[-1] == '{' || b[-1] == '}'))
            continue;
        for (int i = 0; i < g_nshift && told < 3; i++) {
            size_t wl = strlen(g_shift[i]);
            for (const char *c = a; c + wl + 2 < b && told < 3; c++) {
                if (strncmp(c, g_shift[i], wl) != 0 || (c > a && wordCh(c[-1])) || c[wl] != '[') continue;
                const char *x = c + wl + 1, *y = matchClose(c + wl, b);
                if (!y || wordEnd(x, y) != y || !isdigit((unsigned char)*x)) continue;
                long v = strtol(x, NULL, 10);
                char form[600];
                if (v < 1 || !lineForm(l, form, sizeof(form))) continue;
                /* the whole line, ending in `;`: a mended index is never shifted twice */
                bfmt(&nb, " Line %d indexes `%s` from 1 too: in Aether it is `%s`.", l, g_shift[i], form);
                told++;
                break;
            }
        }
    }
    if (!nb.ok) note[0] = '\0';
}

static const char *withRestAlso(char *hint, size_t hn, int skipFrom, int skipTo, int skipAlso, int skipAlso2) {
    if (g_formDepth > 0) return hint;
    char note[1100], shift[400] = "";
    if (g_nshift) shiftNote(skipFrom, skipTo, skipAlso, skipAlso2, shift, sizeof(shift));
    if (shift[0] && strlen(hint) + strlen(shift) + 1 < hn) strcat(hint, shift);
    unsigned long sum = srcSum(g_src);
    note[0] = '\0';
    if (g_noteSum != sum) restNote(skipFrom, skipTo, skipAlso, skipAlso2, note, sizeof(note));
    if (note[0]) g_noteSum = sum;
    size_t l = strlen(hint);
    if (note[0] && l + strlen(note) + 1 < hn) snprintf(hint + l, hn - l, "%s", note);
    return hint;
}

/* the other Julia lines but lines skipFrom to skipTo */
static const char *withRest(char *hint, size_t hn, int skipFrom, int skipTo) {
    return withRestAlso(hint, hn, skipFrom, skipTo, 0, 0);
}

/* the other Julia lines but a block's first line and its `end` */
static const char *withRestEnd(char *hint, size_t hn, int line, int end) {
    return withRestAlso(hint, hn, line, line, end, 0);
}

/* ---- sorting with `by` ---- */

/* `sort(collect(keys(trips)), by = c -> (-sum(trips[c]), c))`: a record per
 * item, sorted on its fields, the minor key first. */
/* `loop` set: the sort heads a `for` loop whose variable is `name` (a walk
 * ahead of a model tester's Julia series, round 1162), so the rows are
 * `<name>Rows` and the told line opens the loop over them. */
static bool xlSortBy(const char *name, size_t nl, const char *a, const char *b, char *out, size_t on, char *rec,
                     size_t rn, bool loop) {
    if (!startsWith(a, b, "sort(") || b[-1] != ')') return false;
    const char *pa[4], *pb[4];
    int np = splitArgs(a + 5, b - 1, pa, pb, 4);
    if (np < 2) return false;
    const char *coll = pa[0], *collEnd = pb[0];
    /* `sort(xs; by = ...)` */
    const char *sc = memchr(coll, ';', (size_t)(collEnd - coll));
    const char *byA = NULL, *byB = NULL;
    bool rev = false;
    for (int i = 1; i < np; i++) {
        const char *x = skipSp(pa[i], pb[i]);
        if (startsWith(x, pb[i], "by")) {
            const char *eq = memchr(x, '=', (size_t)(pb[i] - x));
            if (!eq) return false;
            byA = skipSp(eq + 1, pb[i]);
            byB = pb[i];
        } else if (startsWith(x, pb[i], "rev")) {
            rev = strstr(x, "true") && strstr(x, "true") < pb[i];
        } else
            return false;
    }
    if (sc || !byA) return false;
    /* `c -> key` */
    const char *pw = byA, *pwe = wordEnd(pw, byB), *arrow = skipSp(pwe, byB);
    if (pwe == pw || !startsWith(arrow, byB, "->")) return false;
    const char *ka = skipSp(arrow + 2, byB), *kb = byB;
    trim(&ka, &kb);
    const char *keys[4], *keyEnds[4];
    int nk = 1;
    if (*ka == '(' && matchClose(ka, kb) == kb - 1) {
        nk = splitArgs(ka + 1, kb - 1, keys, keyEnds, 4);
        if (nk < 1) return false;
    } else {
        keys[0] = ka;
        keyEnds[0] = kb;
    }
    char collX[300], itemT[96], ct[96];
    JlBuf cb;
    binit(&cb, collX, sizeof(collX));
    if (!xlExpr(&cb, coll, collEnd) || !typeOfExpr(coll, collEnd, ct, sizeof(ct), 0) || !elemOf(ct, itemT, sizeof(itemT)))
        return false;
    snprintf(rec, rn, "%c%.*sKey", toupper((unsigned char)*name), (int)nl - 1, name + 1);
    char fields[400], fill[600], sortX[400];
    JlBuf fb, lb, sb;
    binit(&fb, fields, sizeof(fields));
    binit(&lb, fill, sizeof(fill));
    binit(&sb, sortX, sizeof(sortX));
    bfmt(&fb, "item: %s;", itemT);
    bfmt(&lb, "item: %.*s", (int)(pwe - pw), pw);
    char rows[64], sorted[400];
    if (loop) snprintf(rows, sizeof(rows), "%.*sRows", (int)nl, name);
    else snprintf(rows, sizeof(rows), "rows");
    snprintf(sorted, sizeof(sorted), "%s", rows);
    /* the minor key first */
    for (int i = nk - 1; i >= 0; i--) {
        const char *x = keys[i], *y = keyEnds[i];
        bool desc = rev;
        if (*x == '-') {
            desc = !desc;
            x = skipSp(x + 1, y);
        }
        const char *field;
        char fname[40];
        if (spanIs(x, y, "") || ((size_t)(y - x) == (size_t)(pwe - pw) && strncmp(x, pw, (size_t)(pwe - pw)) == 0))
            field = "item";
        else {
            const char *fw = x, *fwe = wordEnd(x, y);
            if (fwe > fw && fwe < y && *fwe == '(') snprintf(fname, sizeof(fname), "%.*s", (int)(fwe - fw), fw);
            else snprintf(fname, sizeof(fname), "key%d", i + 1);
            char ft[96], fx[300];
            /* the key's type, with the item's name bound to the item's type */
            JlBuf xb;
            binit(&xb, fx, sizeof(fx));
            if (!xlExpr(&xb, x, y)) return false;
            if (!typeOfExpr(x, y, ft, sizeof(ft), 0)) {
                /* `sum(trips[c])`: c is the item */
                if (startsWith(x, y, "sum(") || startsWith(x, y, "length(") || startsWith(x, y, "count("))
                    snprintf(ft, sizeof(ft), "Int");
                else
                    return false;
            }
            bfmt(&fb, " %s: %s;", fname, ft);
            bfmt(&lb, ", %s: %s", fname, fx);
            field = fname;
        }
        char next[400];
        snprintf(next, sizeof(next), "%s(%s, \"%s\")", desc ? "sorted_by_desc" : "sorted_by", sorted, field);
        snprintf(sorted, sizeof(sorted), "%s", next);
    }
    if (!fb.ok || !lb.ok) return false;
    if (loop)
        snprintf(out, on,
                 "Aether has no closures; sort records on their fields, the minor key first: declare `type %s { %s }` "
                 "before `fn main`, then `let %s: %s[] = []; loop %.*s in %s { %s = %s + [new %s { %s }]; } "
                 "loop r in %s { let %.*s: %s = r.item;`",
                 rec, fields, rows, rec, (int)(pwe - pw), pw, collX, rows, rows, rec, fill, sorted, (int)nl, name,
                 itemT);
    else
        snprintf(out, on,
                 "Aether has no closures; sort records on their fields, the minor key first: declare `type %s { %s }` "
                 "before `fn main`, then `let rows: %s[] = []; loop %.*s in %s { rows = rows + [new %s { %s }]; } "
                 "let %.*s: %s[] = []; loop r in %s { %.*s = %.*s + [r.item]; }`",
                 rec, fields, rec, (int)(pwe - pw), pw, collX, rec, fill, (int)nl, name, itemT, sorted, (int)nl, name,
                 (int)nl, name);
    return true;
}

/* ---- a line ---- */

static const char *jlHint(int line);

/* Line l's Aether form, taken from its own hint, or false. Its hint goes
 * where the caller's does, so call this before writing the caller's. */
static bool lineForm(int l, char *out, size_t n) {
    static const char kL[] = "this is Julia: in Aether the line is `";
    if (g_formDepth >= 2) return false;
    const char *src = g_src;
    char shift[4][48];
    int nshift = g_nshift;
    memcpy(shift, g_shift, sizeof(shift));
    unsigned long noteSum = g_noteSum;
    bool zero = g_zero;
    /* the caller's hint may be written already: keep it */
    char *saved = malloc(sizeof(g_jlHint));
    if (!saved) return false;
    memcpy(saved, g_jlHint, sizeof(g_jlHint));
    g_formDepth++;
    const char *oh = jlHint(l);
    g_formDepth--;
    g_src = src;
    g_zero = zero;
    g_noteSum = noteSum; /* the note is the caller's to give */
    /* the caller's shifted lists, and the line's own */
    for (int i = 0; i < g_nshift && nshift < 4; i++) {
        bool known = false;
        for (int j = 0; j < nshift; j++) known |= strcmp(shift[j], g_shift[i]) == 0;
        if (!known) memcpy(shift[nshift++], g_shift[i], sizeof(shift[0]));
    }
    g_nshift = nshift;
    memcpy(g_shift, shift, sizeof(shift));
    static const char kB[] = "keep each part and a Bool: `"; /* `best = nothing` */
    const char *s0 = oh && strncmp(oh, kL, sizeof(kL) - 1) == 0 ? oh + sizeof(kL) - 1 : NULL;
    const char *kb = oh && !s0 && strncmp(oh, "this is Julia: ", 15) == 0 ? strstr(oh, kB) : NULL;
    if (kb) s0 = kb + sizeof(kB) - 1;
    const char *s1 = s0 ? strchr(s0, '`') : NULL;
    if (s1) snprintf(out, n, "%.*s", (int)(s1 - s0), s0);
    memcpy(g_jlHint, saved, sizeof(g_jlHint));
    free(saved);
    return s1 != NULL;
}

/* A test of `km === nothing` on [a, b) whose `km = tryparse(...)` is not
 * mended yet: that line's Aether form, for the test's `ok` to exist. */
static int nothingDeclNote(const char *a, const char *b, char *note, size_t n) {
    note[0] = '\0';
    for (const char *c = a; c < b; c++) {
        if (!wordCh(*c) || (c > a && wordCh(c[-1]))) continue;
        const char *we = wordEnd(c, b);
        const char *q = skipSp(we, b);
        bool test = (startsWith(q, b, "===") || startsWith(q, b, "!==") || startsWith(q, b, "==") ||
                     startsWith(q, b, "!=")) &&
                    startsWord(skipSp(q + (q[2] == '=' ? 3 : 2), b), b, "nothing");
        if (!test) {
            c = we - 1;
            continue;
        }
        JlDecl d = declOf(c, (size_t)(we - c));
        const char *x, *y;
        char form[700];
        JlNothing nv;
        bool unset = d.kind == JD_TRY || (d.kind == JD_ASSIGN && nothingVar(c, (size_t)(we - c), &nv));
        if (unset && d.line > 0 && lineCode(g_src, d.line, &x, &y) && !startsWord(x, y, "let") &&
            lineForm(d.line, form, sizeof(form))) {
            snprintf(note, n, ", and line %d, which sets `%.*s`, is `%s`", d.line, (int)(we - c), c, form);
            return d.line;
        }
        c = we - 1;
    }
    return 0;
}

static const char *jlHint(int line) {
    if (pscalStackLow()) return NULL;
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeJulia(src)) return NULL;
    g_src = src;
    g_nshift = 0;
    const char *ls = lineAt(src, line), *a, *b;
    if (!ls || !lineCode(src, line, &a, &b) || a >= b) return NULL;
    g_zero = lineMended(src, line);
    int ind = indentOf(ls);
    char *hint = g_jlHint;
    size_t hn = sizeof(g_jlHint);
    char out[1200];
    JlBuf o;
    binit(&o, out, sizeof(out));

    /* `using Printf` */
    if (startsWord(a, b, "using") || startsWord(a, b, "import")) {
        int last = line;
        for (int l = line + 1;; l++) {
            const char *x, *y;
            if (!lineCode(src, l, &x, &y)) break;
            if (x == y) continue;
            if (!startsWord(x, y, "using") && !startsWord(x, y, "import")) break;
            last = l;
        }
        if (last > line)
            snprintf(hint, hn, "this is Julia: Aether has its lists, maps, text and `format_float` built in, with no "
                     "import, so leave out lines %d to %d.", line, last);
        else
            snprintf(hint, hn, "this is Julia: Aether has its lists, maps, text and `format_float` built in, with no "
                     "import, so leave out this line.");
        return withRest(hint, hn, line, last);
    }
    /* `function f(x::Int)::Int` */
    if (startsWord(a, b, "function")) {
        const char *nm = skipSp(a + 8, b), *ne = wordEnd(nm, b);
        const char *pe = ne < b && *ne == '(' ? matchClose(ne, b) : NULL;
        int end = blockEnd(line, ind);
        if (pe) {
            const char *pa[12], *pb[12];
            int np = splitArgs(ne + 1, pe, pa, pb, 12);
            bool typed = np >= 0;
            char params[400];
            JlBuf pbuf;
            binit(&pbuf, params, sizeof(params));
            for (int i = 0; i < np && typed; i++) {
                const char *pw = pa[i], *pwe = wordEnd(pw, pb[i]), *q = skipSp(pwe, pb[i]);
                if (pwe == pw || !startsWith(q, pb[i], "::")) {
                    typed = false;
                    break;
                }
                bfmt(&pbuf, "%s%.*s: ", i ? ", " : "", (int)(pwe - pw), pw);
                if (!xlType(&pbuf, q + 2, pb[i])) typed = false;
            }
            char rt[96] = "";
            const char *r = skipSp(pe + 1, b);
            if (startsWith(r, b, "::")) {
                if (!typeX(r + 2, b, rt, sizeof(rt))) typed = false;
            } else if (spanIs(nm, ne, "main"))
                snprintf(rt, sizeof(rt), "Void");
            else {
                /* the type of what it returns, or Void */
                snprintf(rt, sizeof(rt), "Void");
                for (int l = line + 1; end && l < end; l++) {
                    const char *x, *y;
                    if (!lineCode(src, l, &x, &y) || !startsWord(x, y, "return")) continue;
                    const char *v = skipSp(x + 6, y);
                    if (v < y && !typeOfExpr(v, y, rt, sizeof(rt), 0)) typed = false;
                    break;
                }
            }
            if (typed && pbuf.ok) {
                bfmt(&o, "fn %.*s(%s) -> %s {", (int)(ne - nm), nm, params, rt);
                if (end)
                    snprintf(hint, hn, "this is Julia: in Aether the line is `%s`, and its `end`, line %d, is `}`.",
                             out, end);
                else
                    snprintf(hint, hn, "this is Julia: in Aether the line is `%s`.", out);
                return withRestEnd(hint, hn, line, end);
            }
            if (end)
                snprintf(hint, hn, "this is Julia: a function is `fn name(a: Int, b: Text) -> Int { ... }`, each "
                         "parameter with its type, `-> Void` when it returns nothing, and its `end`, line %d, is `}`.",
                         end);
            else
                snprintf(hint, hn, "this is Julia: a function is `fn name(a: Int, b: Text) -> Int { ... }`, each "
                         "parameter with its type, `-> Void` when it returns nothing.");
            return withRestEnd(hint, hn, line, end);
        }
        goto generic;
    }
    /* `struct Trip ... end` */
    if (startsWith(a, b, "mutable struct ") || startsWord(a, b, "struct")) {
        const char *nm = skipSp(a + (*a == 'm' ? 15 : 6), b), *ne = wordEnd(nm, b);
        int end = blockEnd(line, ind);
        if (ne == nm || !end) goto generic;
        bfmt(&o, "type %.*s {", (int)(ne - nm), nm);
        for (int l = line + 1; l < end; l++) {
            const char *x, *y;
            if (!lineCode(src, l, &x, &y) || x >= y) continue;
            const char *fe = wordEnd(x, y), *q = skipSp(fe, y);
            if (fe == x || !startsWith(q, y, "::")) goto generic;
            bfmt(&o, " %.*s: ", (int)(fe - x), x);
            if (!xlType(&o, q + 2, y)) goto generic;
            bput(&o, ";");
        }
        bput(&o, " }");
        if (!o.ok) goto generic;
        snprintf(hint, hn, "this is Julia: a struct is a record, so lines %d to %d are `%s`, and `%.*s(...)` is "
                 "`new %.*s { field: value, ... }`.", line, end, out, (int)(ne - nm), nm, (int)(ne - nm), nm);
        return withRest(hint, hn, line, end);
    }
    /* `for x in xs`, `for (k, v) in d`, `for i in 1:n` */
    if (startsWord(a, b, "for") && !endsWith(a, b, "{")) {
        const char *v = skipSp(a + 3, b), *in = strstr(v, " in ");
        if (!in || in >= b) in = strstr(v, " = ");
        if (!in || in >= b) goto generic;
        const char *va = v, *vb = in, *it = skipSp(in + 3 + (in[1] == 'i'), b), *ie = b;
        trim(&va, &vb);
        int end = blockEnd(line, ind);
        char extra[300] = "";
        char itX[300];
        JlBuf ib;
        binit(&ib, itX, sizeof(itX));
        /* a range `a:b` */
        const char *colon = NULL;
        int dep = 0;
        for (const char *q = it; q < ie; q++) {
            if (*q == '(' || *q == '[') dep++;
            else if (*q == ')' || *q == ']') dep--;
            else if (*q == ':' && dep == 0) {
                if (colon) goto generic; /* a step */
                colon = q;
            }
        }
        if (*va == '(') {
            const char *e = matchClose(va, vb + 1);
            const char *pa[3], *pb[3];
            if (!e || splitArgs(va + 1, e, pa, pb, 3) != 2) goto generic;
            const char *ia = it, *iz = ie;
            if (startsWith(ia, iz, "pairs(") && iz[-1] == ')') {
                ia += 6;
                iz--;
            }
            char t[96], k[96], vt[96];
            if (startsWith(ia, iz, "enumerate(") && iz[-1] == ')') {
                if (!xlExpr(&ib, ia + 10, iz - 1) || !typeOfExpr(ia + 10, iz - 1, t, sizeof(t), 0) ||
                    !elemOf(t, vt, sizeof(vt)))
                    goto generic;
                bfmt(&o, "loop %.*s in 1..length(%s) + 1 {", (int)(pb[0] - pa[0]), pa[0], itX);
                snprintf(extra, sizeof(extra), ", its first line `let %.*s: %s = %s[%.*s - 1];`",
                         (int)(pb[1] - pa[1]), pa[1], vt, itX, (int)(pb[0] - pa[0]), pa[0]);
            } else {
                if (!xlExpr(&ib, ia, iz) || !typeOfExpr(ia, iz, t, sizeof(t), 0) || !mapParts(t, k, vt, sizeof(k)))
                    goto generic;
                bfmt(&o, "loop %.*s in %s {", (int)(pb[0] - pa[0]), pa[0], itX);
                snprintf(extra, sizeof(extra), ", its first line `let %.*s: %s = %s[%.*s];`", (int)(pb[1] - pa[1]),
                         pa[1], vt, itX, (int)(pb[0] - pa[0]), pa[0]);
            }
        } else if (colon) {
            char lo[200], hi[200];
            JlBuf lb, hb;
            binit(&lb, lo, sizeof(lo));
            binit(&hb, hi, sizeof(hi));
            if (!xlExpr(&lb, it, colon) || !xlExpr(&hb, colon + 1, ie)) goto generic;
            char *endp;
            long hv = strtol(hi, &endp, 10);
            if (*endp == '\0' && hi[0]) bfmt(&o, "loop %.*s in %s..%ld {", (int)(vb - va), va, lo, hintPlus(hv, 1));
            else bfmt(&o, "loop %.*s in %s..%s + 1 {", (int)(vb - va), va, lo, hi);
        } else if (startsWith(it, ie, "eachindex(") && ie[-1] == ')') {
            if (!xlExpr(&ib, it + 10, ie - 1)) goto generic;
            bfmt(&o, "loop %.*s in 1..length(%s) + 1 {", (int)(vb - va), va, itX);
        } else if (startsWith(it, ie, "sort(") && wordEnd(va, vb) == vb) {
            /* `for t in sort(collect(keys(lent)), by = t -> (-lent[t], t))` */
            char rec[64];
            if (!xlSortBy(va, (size_t)(vb - va), it, ie, out, sizeof(out), rec, sizeof(rec), true)) goto generic;
            if (end)
                snprintf(hint, hn, "this is Julia: %s, and its `end`, line %d, is `}`.", out, end);
            else
                snprintf(hint, hn, "this is Julia: %s.", out);
            return withRestEnd(hint, hn, line, end);
        } else {
            if (!xlExpr(&ib, it, ie)) goto generic;
            bfmt(&o, "loop %.*s in %s {", (int)(vb - va), va, itX);
        }
        if (!o.ok || !ib.ok) goto generic;
        if (end)
            snprintf(hint, hn, "this is Julia: in Aether the line is `%s`%s, and its `end`, line %d, is `}`.", out,
                     extra, end);
        else
            snprintf(hint, hn, "this is Julia: in Aether the line is `%s`%s.", out, extra);
        return withRestEnd(hint, hn, line, end);
    }
    /* `while c`, `if c`, `elseif c`, `else` */
    if ((startsWord(a, b, "while") || startsWord(a, b, "if") || startsWord(a, b, "elseif")) && !endsWith(a, b, "{")) {
        const char *kw = a, *ke = wordEnd(a, b);
        char cond[600];
        JlBuf cb;
        binit(&cb, cond, sizeof(cond));
        if (!xlExpr(&cb, ke, b) || !cond[0]) goto generic;
        bool elif = spanIs(kw, ke, "elseif");
        bfmt(&o, "%s %s {", elif ? "} else if" : spanIs(kw, ke, "if") ? "if" : "while", cond);
        int end = elif ? 0 : blockEnd(line, ind);
        char dnote[900];
        int dline = nothingDeclNote(ke, b, dnote, sizeof(dnote));
        if (end)
            snprintf(hint, hn, "this is Julia: in Aether the line is `%s`, its `end`, line %d, is `}`%s.", out, end,
                     dnote);
        else
            snprintf(hint, hn, "this is Julia: in Aether the line is `%s`%s.", out, dnote);
        return withRestAlso(hint, hn, line, line, end, dline);
    }
    if (spanIs(a, b, "else")) {
        snprintf(hint, hn, "this is Julia: in Aether the line is `} else {`.");
        return withRest(hint, hn, line, line);
    }
    /* `end` */
    if (spanIs(a, b, "end")) {
        int open = blockOpen(line, ind);
        /* an opener with no `{` yet: a lone `}` here would close the block around it */
        const char *ox, *oy;
        char opener[800];
        if (open && lineCode(src, open, &ox, &oy) && !endsWith(ox, oy, "{") &&
            lineForm(open, opener, sizeof(opener))) {
            snprintf(hint, hn, "this is Julia: this `end` closes line %d's block, which has no `{` yet: in Aether "
                     "line %d is `%s`, and this `end` is `}`.", open, open, opener);
            return withRestEnd(hint, hn, open, line);
        }
        if (open)
            snprintf(hint, hn, "this is Julia: Aether closes a block with `}`, so this `end`, which closes line %d's "
                     "block, is `}`.", open);
        else
            snprintf(hint, hn, "this is Julia: Aether closes a block with `}`, so this `end` is `}`.");
        return withRest(hint, hn, line, line);
    }
    /* `length(parts) != 3 && (skipped += 1; continue)`, `d < 0 && continue`,
     * `ok || return`: a test and the statements it guards on one line, which
     * stopped with "expected ')'" and no hint (a model tester's Julia series,
     * round 1162). In Aether it is an `if`, its test negated for `||`. */
    {
        const char *op = NULL;
        int dp = 0;
        bool inq = false, assign = false;
        for (const char *q = a; q + 1 < b; q++) {
            if (inq) {
                if (*q == '\\') q++;
                else if (*q == '"') inq = false;
                continue;
            }
            if (*q == '"') inq = true;
            else if (*q == '(' || *q == '[' || *q == '{') dp++;
            else if (*q == ')' || *q == ']' || *q == '}') dp--;
            else if (dp == 0 && ((q[0] == '&' && q[1] == '&') || (q[0] == '|' && q[1] == '|'))) op = q;
            else if (dp == 0 && !op && *q == '=' && q[1] != '=' && q > a && !strchr("=!<>", q[-1])) assign = true;
        }
        const char *r = op ? skipSp(op + 2, b) : NULL;
        if (op && !assign && r < b) {
            const char *s0 = r, *s1 = b;
            if (*r == '(') {
                const char *e = matchClose(r, b);
                if (e && e + 1 == b) { s0 = r + 1; s1 = e; }
            }
            char body[300];
            JlBuf bb;
            binit(&bb, body, sizeof(body));
            bool ok = true;
            int ns = 0;
            for (const char *x = s0; x < s1 && ok;) {
                const char *y = x;
                int d2 = 0;
                while (y < s1 && !(d2 == 0 && *y == ';')) {
                    if (*y == '(' || *y == '[') d2++;
                    else if (*y == ')' || *y == ']') d2--;
                    y++;
                }
                const char *u = x, *v = y;
                trim(&u, &v);
                if (u < v) {
                    if (ns++) bput(&bb, " ");
                    if (spanIs(u, v, "continue") || spanIs(u, v, "break")) {
                        bputn(&bb, u, (size_t)(v - u));
                        bput(&bb, ";");
                    } else if (startsWord(u, v, "return")) {
                        const char *w = skipSp(u + 6, v);
                        if (w == v) bput(&bb, "ret;");
                        else {
                            bput(&bb, "ret ");
                            ok = xlExpr(&bb, w, v);
                            bput(&bb, ";");
                        }
                    } else {
                        const char *ne = u;
                        while (ne < v && (wordCh(*ne) || *ne == '.')) ne++;
                        const char *oe = skipSp(ne, v);
                        bool aop = oe + 1 < v && ((strchr("+-*/", *oe) && oe[1] == '=') || (*oe == '=' && oe[1] != '='));
                        if (ne > u && aop) {
                            const char *w = skipSp(oe + (*oe == '=' ? 1 : 2), v);
                            bputn(&bb, u, (size_t)(ne - u));
                            bput(&bb, *oe == '=' ? " = " : " ");
                            if (*oe != '=') { bputn(&bb, oe, 2); bput(&bb, " "); }
                            ok = w < v && xlExpr(&bb, w, v);
                            bput(&bb, ";");
                        } else
                            ok = false;
                    }
                }
                x = y < s1 ? y + 1 : y;
            }
            if (ok && ns > 0 && bb.ok) {
                bput(&o, "if ");
                if (*op == '|') bput(&o, "!(");
                const char *ca = a, *cb = op;
                trim(&ca, &cb);
                if (!xlExpr(&o, ca, cb)) goto generic;
                if (*op == '|') bput(&o, ")");
                bfmt(&o, " { %s }", body);
                if (!o.ok) goto generic;
                snprintf(hint, hn, "this is Julia: in Aether the line is `%s`.", out);
                return withRest(hint, hn, line, line);
            }
        }
    }
    /* `return x` */
    if (startsWord(a, b, "return")) {
        const char *v = skipSp(a + 6, b);
        if (v == b) bput(&o, "ret;");
        else {
            bput(&o, "ret ");
            const char *pa[4], *pb[4];
            int np = splitArgs(v, b, pa, pb, 4);
            if (np > 1) {
                bput(&o, "(");
                for (int i = 0; i < np; i++) {
                    if (i) bput(&o, ", ");
                    if (!xlExpr(&o, pa[i], pb[i])) goto generic;
                }
                bput(&o, ")");
            } else if (!xlExpr(&o, v, b))
                goto generic;
            bput(&o, ";");
        }
        if (!o.ok) goto generic;
        snprintf(hint, hn, "this is Julia: in Aether the line is `%s`.", out);
        return withRest(hint, hn, line, line);
    }
    /* `push!(xs, v)`, `push!(get!(d, k, Int[]), v)`, `append!(xs, ys)` */
    bool bangless = startsWith(a, b, "push(") || startsWith(a, b, "append("); /* the `!` dropped */
    if (startsWith(a, b, "push!(") || startsWith(a, b, "append!(") || bangless) {
        bool app = *a == 'a';
        const char *p = a + (app ? 7 : 5) - (bangless ? 1 : 0), *e = matchClose(p, b);
        const char *pa[3], *pb[3];
        if (!e || e + 1 != b || splitArgs(p + 1, e, pa, pb, 3) != 2) goto generic;
        char v[300];
        JlBuf vb;
        binit(&vb, v, sizeof(v));
        if (!xlExpr(&vb, pa[1], pb[1])) goto generic;
        bool getBang = startsWith(pa[0], pb[0], "get!(");
        if ((getBang || startsWith(pa[0], pb[0], "get(")) && pb[0][-1] == ')') {
            const char *ga[4], *gb[4];
            int ng = splitArgs(pa[0] + (getBang ? 5 : 4), pb[0] - 1, ga, gb, 4);
            if (ng != 3 && ng != 2) goto generic; /* `get(d, k)`: a list's default is `[]` */
            char d[200], k[200], def[200];
            JlBuf db, kb, fb;
            binit(&db, d, sizeof(d));
            binit(&kb, k, sizeof(k));
            binit(&fb, def, sizeof(def));
            if (!xlExpr(&db, ga[0], gb[0]) || !xlExpr(&kb, ga[1], gb[1])) goto generic;
            if (ng == 2) bput(&fb, "[]");
            else if (!xlExpr(&fb, ga[2], gb[2])) goto generic;
            bfmt(&o, "%s[%s] = get(%s, %s, %s) + %s%s%s;", d, k, d, k, def, app ? "" : "[", v, app ? "" : "]");
        } else {
            char x[300], xt[96] = "";
            JlBuf xb;
            binit(&xb, x, sizeof(x));
            if (!xlExpr(&xb, pa[0], pb[0])) goto generic;
            size_t xtl = typeOfExpr(pa[0], pb[0], xt, sizeof(xt), 0) ? strlen(xt) : 0;
            /* a `Set{String}()`, now a `Map[Text, Bool]`, takes its key with
             * `true` (a model tester's Julia series, round 1162) */
            if (!app && xtl > 10 && strncmp(xt, "Map[", 4) == 0 && strcmp(xt + xtl - 7, ", Bool]") == 0)
                bfmt(&o, "%s[%s] = true;", x, v);
            else
                bfmt(&o, "%s = %s + %s%s%s;", x, x, app ? "" : "[", v, app ? "" : "]");
        }
        if (!o.ok) goto generic;
        snprintf(hint, hn, "this is Julia: in Aether the line is `%s`.", out);
        return withRest(hint, hn, line, line);
    }
    /* `println(...)`, `@printf(...)` */
    if (startsWith(a, b, "println(") || startsWith(a, b, "print(") || startsWith(a, b, "@printf(")) {
        if (!xlPrintLine(&o, a, b)) goto generic;
        snprintf(hint, hn, "this is Julia: in Aether the line is `%s`: Aether has no `$x` interpolation, so the "
                 "values are separate arguments, and `println` puts nothing between them.", out);
        return withRest(hint, hn, line, line);
    }
    /* `let best: (Text, Int) = ("", 0);`: a tuple kept in a variable, set later
     * with `best = (city, km)` (a model tester's round 814) */
    if (startsWord(a, b, "let")) {
        const char *p = skipSp(a + 3, b), *pe = wordEnd(p, b);
        size_t wl = (size_t)(pe - p);
        JlDecl d = wl ? declOf(p, wl) : (JlDecl){ 0 };
        JlNothing nv;
        const char *v = d.ia, *ve = NULL;
        if (d.kind == JD_LET && d.line == line && v && *v == '(' && (ve = matchClose(v, b)) &&
            tupleVarAfter(p, wl, line, &nv)) {
            const char *pa[4], *pb[4];
            if (splitArgs(v + 1, ve, pa, pb, 4) != nv.np) goto generic;
            /* `best == ("", 0)` stands for "not set yet"; `best[0]` counts from 0 */
            bool cmp = false, zero = false;
            int nl = lineCount(src);
            for (int l = 1; l <= nl; l++) {
                const char *x, *y;
                if (!lineCode(src, l, &x, &y)) continue;
                for (const char *c = x; c + wl < y; c++) {
                    if (strncmp(c, p, wl) != 0 || (c > x && wordCh(c[-1])) || wordCh(c[wl])) continue;
                    const char *q = skipSp(c + wl, y);
                    if ((startsWith(q, y, "==") || startsWith(q, y, "!=")) && *skipSp(q + 2, y) == '(') cmp = true;
                    if (startsWith(q, y, "[0]")) zero = true;
                }
            }
            if (cmp) bfmt(&o, "let %s: Bool = false; ", nv.found);
            for (int i = 0; i < nv.np; i++) {
                bfmt(&o, "%slet %s: %s = ", i ? " " : "", nv.part[i], nv.ptype[i]);
                if (!xlExpr(&o, pa[i], pb[i])) goto generic;
                bput(&o, ";");
            }
            char tup[400] = "", uses[300], names[200];
            JlBuf tb, ub, nb;
            binit(&tb, tup, sizeof(tup));
            binit(&ub, uses, sizeof(uses));
            binit(&nb, names, sizeof(names));
            const char *x, *y;
            if (nv.line && lineCode(src, nv.line, &x, &y)) {
                char op = 0;
                const char *teq = assignAt(x, y, &op), *tv = teq ? skipSp(teq + 1, y) : NULL;
                const char *te = tv && *tv == '(' ? matchClose(tv, y) : NULL;
                const char *ta[4], *tz[4];
                if (te && splitArgs(tv + 1, te, ta, tz, 4) == nv.np) {
                    for (int i = 0; i < nv.np; i++) {
                        bfmt(&tb, "%s%s = ", i ? " " : "", nv.part[i]);
                        if (!xlExpr(&tb, ta[i], tz[i])) goto generic;
                        bput(&tb, ";");
                    }
                    if (cmp) bfmt(&tb, " %s = true;", nv.found);
                }
            }
            for (int i = 0; i < nv.np; i++) {
                bfmt(&ub, "%s`%.*s[%d]`", i ? ", " : "", (int)wl, p, zero ? i : i + 1);
                bfmt(&nb, "%s`%s`", i ? ", " : "", nv.part[i]);
            }
            if (!o.ok || !tb.ok || !ub.ok || !nb.ok) goto generic;
            JlBuf hb;
            binit(&hb, hint, hn);
            bfmt(&hb, "this is Julia: a tuple is made only by a function's `ret`, so keep each part%s: `%s`; then ",
                 cmp ? ", and a Bool for whether it is set" : "", out);
            if (tup[0]) bfmt(&hb, "line %d's `%.*s = (...)` is `%s`, ", nv.line, (int)wl, p, tup);
            if (cmp) bfmt(&hb, "`%.*s == (...)` is `!%s`, ", (int)wl, p, nv.found);
            bfmt(&hb, "and %s are %s.", uses, names);
            if (!hb.ok) goto generic;
            return withRest(hint, hn, line, line);
        }
    }
    /* an assignment */
    {
        const char *s = a;
        bool global = false;
        if (startsWord(s, b, "global") || startsWord(s, b, "local") || startsWord(s, b, "const")) {
            global = *s == 'g';
            s = skipSp(wordEnd(s, b), b);
        }
        char op = 0;
        const char *eq = assignAt(s, b, &op);
        /* `let best = nothing`: Julia's value under Aether's `let` (a model tester's round 813) */
        bool letNothing = false;
        if (eq && !op && startsWord(s, b, "let") && nothingInit(skipSp(eq + 1, b), b)) {
            const char *p = skipSp(s + 3, b), *pe = wordEnd(p, b);
            if (pe > p && skipSp(pe, b) == eq) {
                s = p;
                letNothing = true;
            }
        }
        if (eq && wordCh(*s) && (letNothing || !startsWord(s, b, "let"))) {
            const char *lhsEnd = op ? eq - 1 : eq, *we = wordEnd(s, lhsEnd);
            const char *la = s, *lb = lhsEnd;
            trim(&la, &lb);
            const char *v = skipSp(eq + 1, b);
            size_t wl = (size_t)(we - s);
            const char *after = skipSp(we, lhsEnd);
            bool plain = after == lhsEnd || startsWith(after, lhsEnd, "::");
            JlDecl d = plain ? declOf(s, wl) : (JlDecl){ 0 };
            bool first = plain && d.line == line && (d.kind == JD_ASSIGN || d.kind == JD_TRY || letNothing) && !op &&
                         !global;
            char rhs[700];
            JlBuf rb;
            binit(&rb, rhs, sizeof(rhs));
            JlNothing nv;
            /* `km = tryparse(Int, parts[2])` */
            if (first && startsWith(v, b, "tryparse(") && b[-1] == ')') {
                const char *pa[3], *pb[3];
                char ty[32], ok[64];
                if (splitArgs(v + 9, b - 1, pa, pb, 3) != 2 || !typeX(pa[0], pb[0], ty, sizeof(ty))) goto generic;
                if (!xlExpr(&rb, pa[1], pb[1])) goto generic;
                okNameFor(s, wl, ok, sizeof(ok));
                if (!strcmp(ty, "Int")) bfmt(&o, "let (%.*s, %s) = try_parse_int(%s);", (int)wl, s, ok, rhs);
                else if (!strcmp(ty, "Real")) bfmt(&o, "let (%.*s, %s) = try_parse_float(%s);", (int)wl, s, ok, rhs);
                else goto generic;
                /* the line that tests it */
                int test = 0, nl = lineCount(src);
                for (int l = line + 1; l <= nl && !test; l++) {
                    const char *x, *y;
                    if (!lineCode(src, l, &x, &y)) continue;
                    for (const char *c = x; c + wl < y; c++)
                        if (strncmp(c, s, wl) == 0 && (c == x || !wordCh(c[-1])) && !wordCh(c[wl])) {
                            const char *q = skipSp(c + wl, y);
                            if ((startsWith(q, y, "===") || startsWith(q, y, "==")) &&
                                startsWord(skipSp(q + (q[2] == '=' ? 3 : 2), y), y, "nothing"))
                                test = l;
                        }
                }
                if (test)
                    snprintf(hint, hn, "this is Julia: in Aether the line is `%s`, and line %d's `%.*s === nothing` "
                             "is `!%s`.", out, test, (int)wl, s, ok);
                else
                    snprintf(hint, hn, "this is Julia: in Aether the line is `%s`, and `%.*s === nothing` is `!%s`.",
                             out, (int)wl, s, ok);
                return withRest(hint, hn, line, line);
            }
            /* `best = nothing`, then `best = (city, km)` */
            if (first && nothingInit(v, b)) {
                if (!nothingVar(s, wl, &nv)) goto generic;
                char uses[400];
                bfmt(&o, "let %s: Bool = false;", nv.found);
                for (int i = 0; i < nv.np; i++) bfmt(&o, " let %s: %s = %s;", nv.part[i], nv.ptype[i], zeroOf(nv.ptype[i]));
                JlBuf ub;
                binit(&ub, uses, sizeof(uses));
                bool zb = tupleZeroBased(s, wl);
                for (int i = 0; i < nv.np; i++) bfmt(&ub, "%s`%.*s[%d]`", i ? ", " : "", (int)wl, s, zb ? i : i + 1);
                /* the tuple line's own words */
                const char *x, *y;
                char tup[400] = "";
                JlBuf tb2;
                binit(&tb2, tup, sizeof(tup));
                if (nv.line && lineCode(src, nv.line, &x, &y)) {
                    const char *teq = assignAt(x, y, &op), *tv = teq ? skipSp(teq + 1, y) : NULL;
                    const char *te = tv && *tv == '(' ? matchClose(tv, y) : NULL;
                    const char *ta[4], *tz[4];
                    /* a tuple line mended already says nothing here */
                    if (te && splitArgs(tv + 1, te, ta, tz, 4) == nv.np) {
                        for (int i = 0; i < nv.np; i++) {
                            bfmt(&tb2, "%s = ", nv.part[i]);
                            if (!xlExpr(&tb2, ta[i], tz[i])) goto generic;
                            bput(&tb2, "; ");
                        }
                        bfmt(&tb2, "%s = true;", nv.found);
                    }
                }
                char names[200];
                JlBuf nb;
                binit(&nb, names, sizeof(names));
                for (int i = 0; i < nv.np; i++) bfmt(&nb, "%s`%s`", i ? ", " : "", nv.part[i]);
                if (!o.ok || !tb2.ok || !ub.ok || !nb.ok) goto generic;
                if (!tup[0])
                    snprintf(hint, hn, "this is Julia: Aether has no `nothing`, so keep each part and a Bool: `%s`; "
                             "then `%.*s === nothing` is `!%s`, and %s are %s.", out, (int)wl, s, nv.found, uses,
                             names);
                else
                    snprintf(hint, hn, "this is Julia: Aether has no `nothing`, and a tuple is made only by a "
                             "function's `ret`, so keep each part and a Bool: `%s`; then `%.*s === nothing` is `!%s`, "
                             "line %d's `%.*s = (...)` is `%s`, and %s are %s.", out, (int)wl, s, nv.found, nv.line,
                             (int)wl, s, tup, uses, names);
                return withRest(hint, hn, line, line);
            }
            /* `best = (city, km)` for a `best = nothing` */
            if (plain && *v == '(' && nothingVar(s, wl, &nv) && nv.line == line) {
                const char *te = matchClose(v, b);
                const char *ta[4], *tz[4];
                if (!te || splitArgs(v + 1, te, ta, tz, 4) != nv.np) goto generic;
                for (int i = 0; i < nv.np; i++) {
                    bfmt(&o, "%s%s = ", i ? " " : "", nv.part[i]);
                    if (!xlExpr(&o, ta[i], tz[i])) goto generic;
                    bput(&o, ";");
                }
                bfmt(&o, " %s = true;", nv.found);
                if (!o.ok) goto generic;
                snprintf(hint, hn, "this is Julia: a tuple is made only by a function's `ret`, so the line is `%s`.",
                         out);
                return withRest(hint, hn, line, line);
            }
            /* the same once `best = nothing` is mended to `let bestFound: Bool = false; ...` */
            if (plain && !op && *v == '(') {
                char found[64];
                snprintf(found, sizeof(found), "%.*sFound", (int)wl, s);
                const char *te = matchClose(v, b);
                const char *ta[4], *tz[4];
                int np = te && te + 1 == b ? splitArgs(v + 1, te, ta, tz, 4) : 0;
                if (np >= 2 && wordUsed(found)) {
                    for (int i = 0; i < np; i++) {
                        if (wordEnd(ta[i], tz[i]) == tz[i] && tz[i] > ta[i])
                            bfmt(&o, "%s%.*s%c%.*s = ", i ? " " : "", (int)wl, s, toupper((unsigned char)*ta[i]),
                                 (int)(tz[i] - ta[i] - 1), ta[i] + 1);
                        else
                            bfmt(&o, "%s%.*s%d = ", i ? " " : "", (int)wl, s, i + 1);
                        if (!xlExpr(&o, ta[i], tz[i])) goto generic;
                        bput(&o, ";");
                    }
                    bfmt(&o, " %s = true;", found);
                    if (!o.ok) goto generic;
                    snprintf(hint, hn, "this is Julia: a tuple is made only by a function's `ret`, so the line is "
                             "`%s`.", out);
                    return withRest(hint, hn, line, line);
                }
            }
            /* `cities = sort(collect(keys(trips)), by = c -> (-sum(trips[c]), c))` */
            if (plain && !op && startsWith(v, b, "sort(")) {
                char rec[64];
                if (xlSortBy(s, wl, v, b, out, sizeof(out), rec, sizeof(rec), false)) {
                    snprintf(hint, hn, "this is Julia: %s.", out);
                    return withRest(hint, hn, line, line);
                }
            }
            /* the value */
            if (!xlExpr(&rb, v, b)) goto generic;
            if (first) {
                char ty[96] = "";
                if (d.ta && d.tb > d.ta) {
                    if (!typeX(d.ta, d.tb, ty, sizeof(ty))) goto generic;
                } else if (!strcmp(rhs, "[]")) {
                    /* `xs = Int[]` gives its type; `xs = []`, the `push!` that fills it */
                    if (!typeOfExpr(v, b, ty, sizeof(ty), 0)) {
                        int nl = lineCount(src);
                        for (int l = line + 1; l <= nl && !ty[0]; l++) {
                            const char *x, *y;
                            if (!lineCode(src, l, &x, &y) || !startsWith(x, y, "push!(")) continue;
                            const char *pa[3], *pb[3];
                            const char *pe = matchClose(x + 5, y);
                            char et[96];
                            if (pe && splitArgs(x + 6, pe, pa, pb, 3) == 2 && spanIs(pa[0], pb[0], "") == false &&
                                (size_t)(pb[0] - pa[0]) == wl && strncmp(pa[0], s, wl) == 0 &&
                                typeOfExpr(pa[1], pb[1], et, sizeof(et), 0))
                                snprintf(ty, sizeof(ty), "%s[]", et);
                        }
                    }
                } else
                    typeOfExpr(v, b, ty, sizeof(ty), 0);
                bool needType = !strcmp(rhs, "[]") || !strcmp(rhs, "{}");
                if (needType && !ty[0]) goto generic;
                if (ty[0]) bfmt(&o, "let %.*s: %s = %s;", (int)wl, s, ty, rhs);
                else bfmt(&o, "let %.*s = %s;", (int)wl, s, rhs);
            } else {
                char lhs[300];
                JlBuf lbuf;
                binit(&lbuf, lhs, sizeof(lhs));
                const char *lz = lb;
                if (plain) lz = we;
                if (!xlExpr(&lbuf, la, lz)) goto generic;
                if (op) bfmt(&o, "%s %c= %s;", lhs, op, rhs);
                else bfmt(&o, "%s = %s;", lhs, rhs);
            }
            if (!o.ok) goto generic;
            /* a line that is Aether already says nothing new */
            {
                const char *x = a, *y = b;
                if (spanIs(x, y, out) || (strlen(out) == (size_t)(y - x) + 1 && strncmp(out, x, (size_t)(y - x)) == 0))
                    goto generic;
            }
            if (first)
                snprintf(hint, hn, "this is Julia: in Aether the line is `%s`; a name's first assignment is a `let`.",
                         out);
            else
                snprintf(hint, hn, "this is Julia: in Aether the line is `%s`.", out);
            return withRest(hint, hn, line, line);
        }
    }
generic:
    {
        unsigned f = jlFormsOf(line, a, b);
        if (!f) return NULL;
        const char *items[24];
        int ni = formItems(f, items);
        JlBuf hb;
        binit(&hb, hint, hn);
        bput(&hb, "this is Julia: in Aether, ");
        for (int i = 0; i < ni; i++) bfmt(&hb, "%s%s", i ? "; " : "", items[i]);
        bput(&hb, ".");
        if (!hb.ok) return NULL;
        return withRest(hint, hn, line, line);
    }
}

const char *aetherJuliaLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = jlHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}

/* `bestFound`, `bestCity` and `bestKm` set on a line mended as the tuple hint
 * writes it while `best = nothing` is still Julia: "declare it first with
 * `let`" at each of them could put a `let` inside the block, a new name the
 * block forgets (a walk ahead of a model tester's round 811). Names the line
 * that declares them, in full once per program. */
const char *aetherJuliaNothingPartHint(const char *name) {
    static PSCAL_THREAD_LOCAL char hint[900];
    static PSCAL_THREAD_LOCAL unsigned long told;
    hintLinesReset();
    const char *src = aetherGetLastSource();
    if (!src || !name || !looksLikeJulia(src)) return NULL;
    g_src = src;
    size_t nl = strlen(name);
    const char *res = NULL;
    for (size_t wl = 1; wl < nl && wl < 48 && !res; wl++) {
        if (!isupper((unsigned char)name[wl])) continue;
        JlDecl d = declOf(name, wl);
        JlNothing nv;
        if (!nothingDecl(d) || !nothingVar(name, wl, &nv)) continue;
        bool is = strcmp(name, nv.found) == 0;
        for (int i = 0; i < nv.np && !is; i++) is = strcmp(name, nv.part[i]) == 0;
        if (!is) continue;
        unsigned long sum = srcSum(src);
        JlBuf o;
        binit(&o, hint, sizeof(hint));
        if (told == sum)
            bfmt(&o, "line %d declares `%s` too, in the same `let`s.", d.line, name);
        else {
            bfmt(&o, "this is Julia: `%s` is one of the names that line %d, `%.*s = nothing`, keeps in Aether: "
                 "`let %s: Bool = false;", name, d.line, (int)wl, name, nv.found);
            for (int i = 0; i < nv.np; i++)
                bfmt(&o, " let %s: %s = %s;", nv.part[i], nv.ptype[i], zeroOf(nv.ptype[i]));
            bput(&o, "`; the lines that set them after that stay as they are.");
        }
        if (o.ok) {
            told = sum;
            res = hint;
        }
    }
    g_src = NULL;
    return res;
}

/* `loop city in trips {`, mended from Julia's `for (city, kms) in trips` with
 * no line for the value, and `kms` read in its block: the hint named another
 * block's `kms = trips[c]`, whose `let` would not reach here (a model tester's
 * round 813). The value's line, when the name is set from that map elsewhere. */
/* The loop around `line` that walks a map's keys while `name`, set from that
 * map elsewhere, is read in it: the value's line, in hint, or NULL. */
static const char *loopValueAt(const char *src, const char *name, int line, bool julia, char *hint, size_t hn) {
    size_t nl = strlen(name);
    const char *ls = lineAt(src, line);
    int ind = ls ? indentOf(ls) : 0;
    int nlines = lineCount(src);
    for (int l = line - 1; l >= 1 && ind > 0; l--) {
        const char *a, *b, *x = lineAt(src, l);
        if (!x || !lineCode(src, l, &a, &b) || a >= b) continue;
        int li = indentOf(x);
        if (li >= ind) continue;
        ind = li;
        if (startsWord(a, b, "fn") || startsWord(a, b, "function")) break;
        if (!startsWord(a, b, "loop") || !endsWith(a, b, "{")) continue;
        const char *k = skipSp(a + 4, b), *ke = wordEnd(k, b);
        const char *in = skipSp(ke, b);
        if (ke == k || !startsWord(in, b, "in")) continue;
        const char *m = skipSp(in + 2, b), *me = wordEnd(m, b);
        size_t ml = (size_t)(me - m);
        if (!ml || skipSp(me, b) != b - 1 || ((size_t)(ke - k) == nl && strncmp(k, name, nl) == 0)) continue;
        /* the name is set from this map elsewhere: `kms = trips[c]` */
        bool fromMap = false;
        for (int j = 1; j <= nlines && !fromMap; j++) {
            const char *p, *q;
            if (!lineCode(src, j, &p, &q)) continue;
            if (startsWord(p, q, "let")) p = skipSp(p + 3, q);
            if (!nameAt(p, q, name, nl)) continue;
            char op = 0;
            const char *eq = assignAt(p, q, &op);
            if (!eq || op) continue;
            const char *v = skipSp(eq + 1, q);
            fromMap = (size_t)(q - v) > ml && strncmp(v, m, ml) == 0 && v[ml] == '[';
        }
        if (!fromMap) continue;
        /* the value's type, from `let trips: Map[Text, Int[]] = ...` */
        JlDecl d = declOf(m, ml);
        if (d.kind != JD_LET || !d.aether || !d.ta || !startsWith(d.ta, d.tb, "Map[") || d.tb[-1] != ']') return NULL;
        const char *c = d.ta + 4, *te = d.tb - 1;
        int dep = 0;
        for (; c < te; c++) {
            if (*c == '[' || *c == '(') dep++;
            else if (*c == ']' || *c == ')') dep--;
            else if (*c == ',' && dep == 0) break;
        }
        if (c >= te) return NULL;
        const char *t0 = skipSp(c + 1, te), *t1 = te;
        trim(&t0, &t1);
        if (t1 <= t0) return NULL;
        int kl = (int)(ke - k);
        if (julia)
            snprintf(hint, hn, "this is Julia: line %d, `loop %.*s in %.*s {`, sets only the key, where Julia's "
                     "`for (%.*s, %s) in %.*s` set both: in Aether that loop's first line is "
                     "`let %s: %.*s = %.*s[%.*s];`.", l, kl, k, (int)ml, m, kl, k, name, (int)ml, m, name,
                     (int)(t1 - t0), t0, (int)ml, m, kl, k);
        else
            snprintf(hint, hn, "line %d, `loop %.*s in %.*s {`, walks the keys and sets only `%.*s`: read the "
                     "value in that loop's first line, `let %s: %.*s = %.*s[%.*s];`.", l, kl, k, (int)ml, m, kl, k,
                     name, (int)(t1 - t0), t0, (int)ml, m, kl, k);
        return hint;
    }
    return NULL;
}

/* `loop city in trips {`, mended from Julia's `for (city, kms) in trips` with
 * no line for the value, and `kms` read in its block: the hint named another
 * block's `kms = trips[c]`, whose `let` would not reach here (a model tester's
 * round 813). The value's line, when the name is set from that map elsewhere. */
const char *aetherJuliaLoopValueHint(const char *name, int line) {
    static PSCAL_THREAD_LOCAL char hint[700];
    hintLinesReset();
    const char *src = aetherGetLastSource();
    if (!src || !name || line < 2 || strlen(name) > 48 || !looksLikeJulia(src)) return NULL;
    g_src = src;
    const char *res = loopValueAt(src, name, line, true, hint, sizeof(hint));
    g_src = NULL;
    return res;
}

/* Whether a declaration of `name` above `line` still holds there: no line
 * between them is indented less than it (its block has not ended). */
static bool declVisibleAt(const char *src, const char *name, int line) {
    size_t nl = strlen(name);
    for (int l = 1; l < line; l++) {
        const char *a, *b, *x = lineAt(src, l);
        if (!x || !lineCode(src, l, &a, &b) || a >= b) continue;
        const char *p = startsWord(a, b, "let") ? skipSp(a + 3, b) : a;
        if (startsWord(p, b, "mut")) p = skipSp(p + 3, b);
        bool decl = nameAt(p, b, name, nl);
        if (!decl && startsWord(a, b, "loop")) decl = nameAt(skipSp(a + 4, b), b, name, nl);
        if (!decl && (startsWord(a, b, "fn") || startsWord(a, b, "function"))) {
            const char *po = memchr(a, '(', (size_t)(b - a));
            for (const char *c = po; c && c + nl <= b && !decl; c++)
                decl = (c[-1] == '(' || c[-1] == ' ' || c[-1] == ',') && strncmp(c, name, nl) == 0 && !wordCh(c[nl]);
        }
        if (!decl) continue;
        int di = indentOf(x);
        bool ended = false;
        for (int j = l + 1; j < line && !ended; j++) {
            const char *p2, *q2, *y = lineAt(src, j);
            if (!y || !lineCode(src, j, &p2, &q2) || p2 >= q2) continue;
            ended = indentOf(y) < di;
        }
        if (!ended) return true;
    }
    return false;
}

/* rea's "not in scope" for `kms` read in a loop over a map's keys, where the
 * name is set from that map in another, ended block: rea's own hint, "declare
 * it before that block", would leave it empty in this loop, and the program
 * would print a wrong answer with no error (a walk ahead of a model tester's
 * round 814). Asked only when rea has found the name out of scope; the line of
 * its first such use, once per name and program. */
const char *aetherLoopValueScopeHint(const char *name, int *lineOut) {
    static PSCAL_THREAD_LOCAL char hint[700];
    static PSCAL_THREAD_LOCAL unsigned long toldSum;
    static PSCAL_THREAD_LOCAL char told[16][64];
    static PSCAL_THREAD_LOCAL int ntold;
    hintLinesReset();
    const char *src = aetherGetLastSource();
    if (!src || !name || !lineOut || strlen(name) >= 48) return NULL;
    unsigned long sum = srcSum(src);
    if (sum != toldSum) {
        toldSum = sum;
        ntold = 0;
    }
    for (int i = 0; i < ntold; i++)
        if (strcmp(told[i], name) == 0) return NULL;
    g_src = src;
    bool julia = looksLikeJulia(src);
    size_t nl = strlen(name);
    const char *res = NULL;
    int nlines = lineCount(src);
    for (int l = 2; l <= nlines && !res; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        /* a use: the name as a word, on a line that does not set it */
        const char *p = startsWord(a, b, "let") ? skipSp(a + 3, b) : a;
        if (nameAt(p, b, name, nl)) {
            char op = 0;
            const char *eq = assignAt(p, b, &op);
            if (eq && !op && skipSp(p + nl, b) <= eq) continue;
        }
        bool used = false;
        for (const char *c = a; c + nl <= b && !used; c++)
            used = strncmp(c, name, nl) == 0 && (c == a || !wordCh(c[-1])) && !wordCh(c[nl]);
        if (!used || declVisibleAt(src, name, l)) continue;
        res = loopValueAt(src, name, l, julia, hint, sizeof(hint));
        if (res) *lineOut = l;
    }
    if (res && ntold < 16) snprintf(told[ntold++], sizeof(told[0]), "%s", name);
    g_src = NULL;
    return res;
}

/* A `}` that closes nothing at the foot of a Julia program whose `if c`,
 * `while c` or `for x in xs` line took no `{` while its `end` became `}`: that
 * `}` closed the block around it, and "leave this `}` out" would end `main`
 * early (a model tester's round 813). The header's line, in Aether's words. */
const char *aetherJuliaBracelessHint(int line) {
    static PSCAL_THREAD_LOCAL char hint[900];
    hintLinesReset();
    const char *src = aetherGetLastSource();
    if (!src || line < 3 || !looksLikeJulia(src)) return NULL;
    g_src = src;
    const char *res = NULL;
    for (int l = line - 1; l >= 1 && !res; l--) {
        const char *a, *b, *x = lineAt(src, l);
        if (!x || !lineCode(src, l, &a, &b) || a >= b) continue;
        if (!(startsWord(a, b, "if") || startsWord(a, b, "while") || startsWord(a, b, "elseif") ||
              startsWord(a, b, "for")) || endsWith(a, b, "{") || endsWith(a, b, ";"))
            continue;
        int hi = indentOf(x), close = 0;
        bool body = false;
        for (int j = l + 1; j < line; j++) {
            const char *p, *q, *y = lineAt(src, j);
            if (!y || !lineCode(src, j, &p, &q) || p >= q) continue;
            int ji = indentOf(y);
            if (ji > hi) {
                body = true;
                continue;
            }
            if (ji == hi && spanIs(p, q, "}")) close = j;
            break;
        }
        if (!body || !close) continue;
        char form[800];
        g_src = src;
        if (!lineForm(l, form, sizeof(form)) || !endsWith(form, form + strlen(form), "{")) break;
        snprintf(hint, sizeof(hint), "this is Julia: line %d has no `{`, so line %d's `}`, its `end` once, closes the "
                 "block around it, and this `}` closes nothing: in Aether line %d is `%s`.", l, close, l, form);
        res = hint;
    }
    g_src = NULL;
    return res;
}
