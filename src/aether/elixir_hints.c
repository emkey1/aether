/* Elixir lines in Aether's words.
 *
 * A hurried model with Elixir habits writes `defmodule M do ... end` around
 * `def main do ... end` and a call `M.main()`, names without `let`,
 * `Enum.reduce(xs, {%{}, 0}, fn x, {m, n} -> ... end)` with a tuple for its
 * accumulator, `case x do "A" -> ...; _ -> ... end`, `Map.update(m, k, 1,
 * &(&1 + 1))`, `String.split(s, " ", parts: 2)`, `|>` pipes,
 * `Enum.frequencies`, `Enum.sort_by(xs, fn {w, c} -> {-c, w} end)` and
 * `IO.puts("#{x}")` (a model tester's Elixir series, round 822, 2026-12-07).
 * The parser stopped at its first line with "missing operator or `=` between
 * `defmodule` and `LogStats`?". When the program is plainly Elixir, an error
 * on an Elixir line is told the line as Aether writes it, and, as for Lua
 * (lua_hints.c), Scala (scala_hints.c) and Julia (julia_hints.c), the first
 * hint ends with the count of the other Elixir lines and the Aether form of
 * each Elixir form they use.
 *
 * aetherElixirLineHint(line) gives that hint, or NULL when the program is not
 * Elixir or the line is not one this file knows. */

#include "aether/elixir_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} ExBuf;

static void bputn(ExBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(ExBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(ExBuf *b, const char *fmt, ...) {
    char tmp[1400];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) {
        b->ok = false;
        return;
    }
    bput(b, tmp);
}

static void binit(ExBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--;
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

/* w inside [a, b). */
static bool spanHas(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    for (const char *c = a; c + wl <= b; c++)
        if (strncmp(c, w, wl) == 0) return true;
    return false;
}

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
    return c;
}

/* A name with its modules, `String.trim`, and the `?` of `has_key?`. */
static const char *dottedEnd(const char *c, const char *b) {
    const char *e = wordEnd(c, b);
    while (e + 1 < b && *e == '.' && (isalpha((unsigned char)e[1]) || e[1] == '_')) e = wordEnd(e + 1, b);
    if (e < b && (*e == '?' || *e == '!')) e++;
    return e;
}

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

static int indentOf(const char *ls) {
    int n = 0;
    while (ls[n] == ' ' || ls[n] == '\t') n++;
    return n;
}

/* Past the string that opens at q: its closing quote, a `#{...}` with quotes
 * of its own included. */
static const char *skipQuote(const char *q, const char *b) {
    if (pscalStackLow()) return b;
    for (q++; q < b && *q != '"'; q++) {
        if (*q == '\\' && q + 1 < b) {
            q++;
            continue;
        }
        if (*q == '#' && q + 1 < b && q[1] == '{') {
            int d = 0;
            for (q++; q < b; q++) {
                if (*q == '"') {
                    q = skipQuote(q, b);
                    if (q >= b) return b;
                    continue;
                }
                if (*q == '{') d++;
                else if (*q == '}' && --d == 0) break;
            }
            if (q >= b) return b;
        }
    }
    return q < b ? q : b;
}

static bool hasInterp(const char *q, const char *e) {
    for (const char *d = q + 1; d + 1 < e; d++) {
        if (*d == '\\') {
            d++;
            continue;
        }
        if (d[0] == '#' && d[1] == '{') return true;
    }
    return false;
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

/* The top-level pieces of [a, b) split at `sep`. */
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

/* The top-level `->` in [a, b), or NULL. */
static const char *arrowAt(const char *a, const char *b) {
    int d = 0;
    for (const char *q = a; q + 1 < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && q[0] == '-' && q[1] == '>') return q;
    }
    return NULL;
}

/* The code of [a, b) before a `#` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (*q == '#') return q;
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
    for (const char *c = src; *c; c++)
        if (*c == '\n' && c[1]) n++;
    return n;
}

static unsigned long srcSum(const char *src) {
    unsigned long h = 5381;
    for (const char *c = src; *c; c++) h = h * 33 + (unsigned char)*c;
    return h ? h : 1;
}

static PSCAL_THREAD_LOCAL const char *g_src;
/* the program the note on the other lines was given for, and the last line
 * hinted: the note once per program, a line's hint once */
static PSCAL_THREAD_LOCAL unsigned long g_noteSum, g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
static PSCAL_THREAD_LOCAL char g_exHint[3000];

/* ---- blocks ---- */

static bool isEndLine(const char *a, const char *b) {
    return spanIs(a, b, "end") || startsWith(a, b, "end)") || startsWith(a, b, "end,");
}

static bool isElseLine(const char *a, const char *b) { return spanIs(a, b, "else") || startsWith(a, b, "else "); }

/* The line of the `end` that closes the block opened on line `line`, indented
 * `ind`, or 0. */
static int blockEnd(int line, int ind) {
    int n = lineCount(g_src);
    for (int l = line + 1; l <= n; l++) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(ls);
        if (li < ind) return 0;
        if (li > ind) continue;
        if (isEndLine(a, b) || spanIs(a, b, "}") || startsWith(a, b, "})")) return l;
        if (isElseLine(a, b) || startsWith(a, b, "} else")) continue;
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

/* ---- telling Elixir from the rest ---- */

static bool looksLikeElixir(const char *src) {
    unsigned strong = 0;
    int ends = 0, n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        if (isEndLine(a, b)) ends++;
        bool doEnd = endsWith(a, b, " do");
        if (startsWord(a, b, "defmodule")) strong |= 1u << 0;
        if ((startsWord(a, b, "def") || startsWord(a, b, "defp")) && (doEnd || spanHas(a, b, ", do:")))
            strong |= 1u << 1;
        if (startsWord(a, b, "for") && doEnd && spanHas(a, b, " <- ")) strong |= 1u << 2;
        if (startsWord(a, b, "case") && doEnd) strong |= 1u << 3;
        for (const char *c = a; c < b; c++) {
            if (*c == '"') {
                c = skipQuote(c, b);
                continue;
            }
            if (c[0] == '|' && c + 1 < b && c[1] == '>') strong |= 1u << 4;
            if (c[0] == '%' && c + 1 < b && c[1] == '{') strong |= 1u << 8;
            if (c[0] == '&' && c + 1 < b && c[1] == '1') strong |= 1u << 10;
            if (c[0] == '<' && c + 1 < b && c[1] == '>' && c > a && c[-1] == ' ') strong |= 1u << 11;
            bool ws = c == a || !(wordCh(c[-1]) || c[-1] == '.');
            if (!ws) continue;
            if (startsWith(c, b, "IO.puts(") || startsWith(c, b, "IO.inspect(") || startsWith(c, b, "IO.write("))
                strong |= 1u << 5;
            else if (startsWith(c, b, "Enum."))
                strong |= 1u << 6;
            else if (startsWith(c, b, "String.") || startsWith(c, b, "Map.") || startsWith(c, b, "Integer.") ||
                     startsWith(c, b, "Keyword."))
                strong |= 1u << 7;
            else if (startsWord(c, b, "fn") && arrowAt(c, b) && !endsWith(a, b, "{"))
                strong |= 1u << 9;
        }
    }
    /* `|>` is Julia's too, and `String.`, `Map.`, `<>` and `&1` are not
     * Elixir's alone: one of Elixir's own forms besides. `IO.puts(` is
     * Elixir's alone, and the last lines a mended program keeps (a walk
     * ahead of a model tester's round 824). */
    unsigned own = strong & ((1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 6) | (1u << 8) |
                             (1u << 9));
    int bits = 0;
    for (unsigned x = strong; x; x &= x - 1) bits++;
    return (strong & ((1u << 0) | (1u << 5))) || (own && (bits >= 2 || ends >= 1));
}

/* ---- expressions ---- */

static bool xlExpr(ExBuf *o, const char *a, const char *b, int depth);

/* `x |> f(a) |> g` is `g(f(x, a))`: the pipe folded into calls, in out. */
static bool unpipe(const char *a, const char *b, char *out, size_t n) {
    const char *pa[8], *pb[8];
    int np = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return false;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && q[0] == '|' && q + 1 < b && q[1] == '>') {
            if (np >= 7) return false;
            pa[np] = s;
            pb[np] = q;
            np++;
            s = q + 2;
            q++;
        }
    }
    if (np == 0) return false;
    pa[np] = s;
    pb[np] = b;
    np++;
    char cur[700], next[700];
    const char *x = pa[0], *y = pb[0];
    trim(&x, &y);
    if (x >= y || (size_t)(y - x) >= sizeof(cur)) return false;
    snprintf(cur, sizeof(cur), "%.*s", (int)(y - x), x);
    for (int i = 1; i < np; i++) {
        x = pa[i];
        y = pb[i];
        trim(&x, &y);
        const char *ne = dottedEnd(x, y);
        int w;
        if (ne == x) return false;
        if (ne == y)
            w = snprintf(next, sizeof(next), "%.*s(%s)", (int)(ne - x), x, cur);
        else if (*ne == '(' && matchClose(ne, y) == y - 1) {
            const char *ia = ne + 1, *ib = y - 1;
            trim(&ia, &ib);
            if (ia == ib)
                w = snprintf(next, sizeof(next), "%.*s(%s)", (int)(ne - x), x, cur);
            else
                w = snprintf(next, sizeof(next), "%.*s(%s, %.*s)", (int)(ne - x), x, cur, (int)(ib - ia), ia);
        } else
            return false;
        if (w < 0 || (size_t)w >= sizeof(next)) return false;
        memcpy(cur, next, (size_t)w + 1);
    }
    if (strlen(cur) >= n) return false;
    snprintf(out, n, "%s", cur);
    return true;
}

static const struct {
    const char *ex, *ae;
    int argc;
} kCalls[] = {
    { "String.trim", "trim", 1 },
    { "String.downcase", "lower", 1 },
    { "String.upcase", "upper", 1 },
    { "String.length", "length", 1 },
    { "String.contains?", "contains", 2 },
    { "String.starts_with?", "starts_with", 2 },
    { "String.ends_with?", "ends_with", 2 },
    { "String.replace", "replace", 3 },
    { "String.to_integer", "parse_int", 1 },
    { "Integer.to_string", "int_to_text", 1 },
    { "Map.get", "get", 3 },
    { "Map.has_key?", "has", 2 },
    { "Map.keys", "keys", 1 },
    { "Enum.sum", "sum", 1 },
    { "Enum.count", "length", 1 },
    { "Enum.join", "join", 2 },
    { "Enum.sort", "sorted", 1 },
    { "length", "length", 1 },
};

static bool xlCall(ExBuf *o, const char *na, const char *ne, const char *aa, const char *ab, int depth) {
    const char *pa[8], *pb[8];
    int np = splitArgs(aa, ab, pa, pb, 8);
    if (np < 0) return false;
    for (int i = 0; i < np; i++)
        for (const char *c = pa[i]; c + 1 < pb[i]; c++) {
            if (*c == '"') {
                c = skipQuote(c, pb[i]);
                continue;
            }
            if (isalpha((unsigned char)*c) && (c == pa[i] || !wordCh(c[-1]))) {
                const char *we = wordEnd(c, pb[i]);
                if (we < pb[i] && *we == ':' && (we + 1 == pb[i] || we[1] == ' ')) return false; /* `parts: 2` */
                c = we;
            }
        }
    const char *ae = NULL;
    if (spanIs(na, ne, "String.split") && (np == 1 || np == 2)) {
        bput(o, "split(");
        if (!xlExpr(o, pa[0], pb[0], depth + 1)) return false;
        if (np == 1) bput(o, ", \" \")");
        else {
            bput(o, ", ");
            if (!xlExpr(o, pa[1], pb[1], depth + 1)) return false;
            bput(o, ")");
        }
        return o->ok;
    }
    if (spanIs(na, ne, "Map.get") && np == 2) {
        if (!xlExpr(o, pa[0], pb[0], depth + 1)) return false;
        bput(o, "[");
        if (!xlExpr(o, pa[1], pb[1], depth + 1)) return false;
        bput(o, "]");
        return o->ok;
    }
    for (size_t i = 0; i < sizeof(kCalls) / sizeof(kCalls[0]); i++)
        if (spanIs(na, ne, kCalls[i].ex) && np == kCalls[i].argc) ae = kCalls[i].ae;
    if (!ae) {
        /* a function of the program's own, `count_words(xs)` */
        if (isupper((unsigned char)*na) || memchr(na, '.', (size_t)(ne - na))) return false;
        bputn(o, na, (size_t)(ne - na));
    } else
        bput(o, ae);
    bput(o, "(");
    for (int i = 0; i < np; i++) {
        if (i) bput(o, ", ");
        if (!xlExpr(o, pa[i], pb[i], depth + 1)) return false;
    }
    bput(o, ")");
    return o->ok;
}

/* [a, b) in Aether's words: names, numbers, text without `#{...}`, lists,
 * `%{}`, `<>`, `and`/`or`/`not`, pipes and the calls of kCalls; false for
 * anything else (a tuple, an atom, a closure, `nil`). */
static bool xlExpr(ExBuf *o, const char *a, const char *b, int depth) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b || depth > 6) return false;
    char un[700];
    if (unpipe(a, b, un, sizeof(un))) return xlExpr(o, un, un + strlen(un), depth + 1);
    for (const char *c = a; c < b;) {
        if (*c == '"') {
            const char *e = skipQuote(c, b);
            if (e >= b || hasInterp(c, e)) return false;
            bputn(o, c, (size_t)(e + 1 - c));
            c = e + 1;
            continue;
        }
        if (c[0] == '%' && c + 1 < b && c[1] == '{') {
            const char *cl = matchClose(c + 1, b);
            if (!cl || skipSp(c + 2, cl) != cl) return false;
            bput(o, "{}");
            c = cl + 1;
            continue;
        }
        if (c[0] == '<' && c + 1 < b && c[1] == '>') {
            bput(o, "+");
            c += 2;
            continue;
        }
        if (*c == '&' || *c == '{' || *c == '|' || *c == '%') return false;
        if (*c == ':' && c + 1 < b && isalpha((unsigned char)c[1]) && (c == a || !wordCh(c[-1]))) return false;
        if (*c == '[') {
            const char *cl = matchClose(c, b);
            if (!cl) return false;
            char prev = c > a ? c[-1] : 0;
            if (prev && (wordCh(prev) || prev == ']' || prev == ')')) {
                bput(o, "[");
                if (!xlExpr(o, c + 1, cl, depth + 1)) return false;
                bput(o, "]");
            } else {
                const char *pa[32], *pb[32];
                int np = splitArgs(c + 1, cl, pa, pb, 32);
                if (np < 0) return false;
                bput(o, "[");
                for (int i = 0; i < np; i++) {
                    if (i) bput(o, ", ");
                    if (!xlExpr(o, pa[i], pb[i], depth + 1)) return false;
                }
                bput(o, "]");
            }
            c = cl + 1;
            continue;
        }
        if ((isalpha((unsigned char)*c) || *c == '_') && (c == a || !(wordCh(c[-1]) || c[-1] == '.'))) {
            const char *ne = dottedEnd(c, b);
            if (spanIs(c, ne, "and")) bput(o, "&&");
            else if (spanIs(c, ne, "or")) bput(o, "||");
            else if (spanIs(c, ne, "not")) bput(o, "!");
            else if (spanIs(c, ne, "nil") || spanIs(c, ne, "fn") || spanIs(c, ne, "do") || spanIs(c, ne, "end") ||
                     spanIs(c, ne, "case") || spanIs(c, ne, "when"))
                return false;
            else if (ne < b && *ne == '(') {
                const char *cl = matchClose(ne, b);
                if (!cl || !xlCall(o, c, ne, ne + 1, cl, depth)) return false;
                ne = cl + 1;
            } else {
                if (isupper((unsigned char)*c) || ne[-1] == '?') return false;
                bputn(o, c, (size_t)(ne - c));
            }
            c = ne;
            continue;
        }
        bputn(o, c, 1);
        c++;
    }
    return o->ok;
}

/* ---- types ---- */

static bool typeOf(const char *a, const char *b, char *out, size_t n, int depth);

/* The line of the first `name = ...` or `let name: T`, or 0: any statement
 * of a line, `let a: Int = 0; let n: Int = 0; loop x in xs {`. */
static int declLine(const char *w, size_t wl, const char **ea, const char **eb, char *letType, size_t ln) {
    int nl = lineCount(g_src);
    if (letType) letType[0] = '\0';
    for (int l = 1; l <= nl; l++) {
        const char *la, *lb;
        if (!lineCode(g_src, l, &la, &lb) || la >= lb) continue;
        const char *pa[8], *pb[8];
        int np = splitAt(la, lb, ';', pa, pb, 8);
        for (int i = 0; i < np; i++) {
            const char *s = pa[i], *b = pb[i];
            bool let = startsWord(s, b, "let");
            if (let) s = skipSp(s + 3, b);
            if ((size_t)(b - s) <= wl || strncmp(s, w, wl) != 0 || wordCh(s[wl])) continue;
            const char *q = skipSp(s + wl, b);
            if (let && q < b && *q == ':') {
                const char *t = skipSp(q + 1, b), *te = t;
                while (te < b && *te != '=') te++;
                const char *tb = te;
                trim(&t, &tb);
                if (letType && tb > t && (size_t)(tb - t) < ln) snprintf(letType, ln, "%.*s", (int)(tb - t), t);
                q = te;
            }
            if (q < b && *q == '=' && (q + 1 == b || q[1] != '=')) {
                *ea = skipSp(q + 1, b);
                *eb = b;
                return l;
            }
            if (letType) letType[0] = '\0';
        }
    }
    return 0;
}

static bool typeOfName(const char *w, size_t wl, char *out, size_t n, int depth) {
    const char *ea, *eb;
    char lt[96];
    if (depth > 4 || !declLine(w, wl, &ea, &eb, lt, sizeof(lt))) return false;
    if (lt[0]) {
        snprintf(out, n, "%s", lt);
        return true;
    }
    return typeOf(ea, eb, out, n, depth + 1);
}

static bool typeOf(const char *a, const char *b, char *out, size_t n, int depth) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b || depth > 5) return false;
    char un[700];
    if (unpipe(a, b, un, sizeof(un))) return typeOf(un, un + strlen(un), out, n, depth + 1);
    /* `a <> b` is Text, a compare a Bool */
    int d = 0;
    for (const char *q = a; q + 1 < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) break;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && q > a && q[-1] == ' ') {
            if (q[0] == '<' && q[1] == '>') return snprintf(out, n, "Text") > 0;
            if ((q[0] == '=' && q[1] == '=') || (q[0] == '!' && q[1] == '=') ||
                ((q[0] == '<' || q[0] == '>') && (q[1] == ' ' || q[1] == '=')) || startsWord(q, b, "and") ||
                startsWord(q, b, "or"))
                return snprintf(out, n, "Bool") > 0;
        }
    }
    if (*a == '"') return snprintf(out, n, "Text") > 0;
    if (isdigit((unsigned char)*a) || (*a == '-' && a + 1 < b && isdigit((unsigned char)a[1]))) {
        const char *e = a + 1;
        while (e < b && (isdigit((unsigned char)*e) || *e == '_')) e++;
        if (e < b && *e == '.' && e + 1 < b && isdigit((unsigned char)e[1])) return snprintf(out, n, "Real") > 0;
        return snprintf(out, n, "Int") > 0;
    }
    if (spanIs(a, b, "true") || spanIs(a, b, "false")) return snprintf(out, n, "Bool") > 0;
    if (a[0] == '%' && a + 1 < b && a[1] == '{') return snprintf(out, n, "Map[Text, Int]") > 0;
    if (*a == '[') {
        const char *cl = matchClose(a, b);
        const char *pa[64], *pb[64];
        char el[96];
        if (!cl || cl != b - 1) return false;
        int np = splitArgs(a + 1, cl, pa, pb, 64);
        if (np == 0) return snprintf(out, n, "Text[]") > 0;
        if (np < 0 || !typeOf(pa[0], pb[0], el, sizeof(el), depth + 1)) return false;
        return snprintf(out, n, "%s[]", el) > 0;
    }
    if (isalpha((unsigned char)*a) || *a == '_') {
        const char *ne = dottedEnd(a, b);
        if (ne < b && *ne == '(') {
            const char *cl = matchClose(ne, b);
            if (!cl || cl != b - 1) return false;
            if (startsWith(a, ne, "String.split") || spanIs(a, ne, "Map.keys")) return snprintf(out, n, "Text[]") > 0;
            if (spanIs(a, ne, "String.length") || spanIs(a, ne, "Enum.count") || spanIs(a, ne, "Enum.sum") ||
                spanIs(a, ne, "length") || spanIs(a, ne, "String.to_integer"))
                return snprintf(out, n, "Int") > 0;
            if (spanIs(a, ne, "String.contains?") || spanIs(a, ne, "String.starts_with?") ||
                spanIs(a, ne, "String.ends_with?") || spanIs(a, ne, "Map.has_key?"))
                return snprintf(out, n, "Bool") > 0;
            if (startsWith(a, ne, "String.") || spanIs(a, ne, "Integer.to_string") || spanIs(a, ne, "Enum.join"))
                return snprintf(out, n, "Text") > 0;
            if (spanIs(a, ne, "Map.get")) {
                const char *pa[3], *pb[3];
                if (splitArgs(ne + 1, cl, pa, pb, 3) == 3) return typeOf(pa[2], pb[2], out, n, depth + 1);
                return false;
            }
            if (spanIs(a, ne, "Enum.sort")) return typeOf(ne + 1, cl, out, n, depth + 1);
            /* `Enum.frequencies(words)`: a count per item */
            if (spanIs(a, ne, "Enum.frequencies")) {
                char el[96];
                size_t l;
                if (!typeOf(ne + 1, cl, el, sizeof(el), depth + 1) || (l = strlen(el)) < 3 || strcmp(el + l - 2, "[]"))
                    return false;
                el[l - 2] = '\0';
                return snprintf(out, n, "Map[%s, Int]", el) > 0;
            }
            return false;
        }
        if (ne == b && !memchr(a, '.', (size_t)(b - a))) {
            const char *we = wordEnd(a, b);
            if (we == b) return typeOfName(a, (size_t)(b - a), out, n, depth + 1);
        }
        /* `n + 1`: the first operand's */
        const char *we = wordEnd(a, b), *q = skipSp(we, b);
        if (we > a && q < b && (*q == '+' || *q == '-' || *q == '*'))
            return typeOfName(a, (size_t)(we - a), out, n, depth + 1);
    }
    return false;
}

/* ---- the forms of the other lines ---- */

enum {
    EF_BLOCK = 1u << 0,
    EF_LET = 1u << 1,
    EF_REDUCE = 1u << 2,
    EF_CASE = 1u << 3,
    EF_MAP = 1u << 4,
    EF_SPLIT = 1u << 5,
    EF_STRING = 1u << 6,
    EF_COUNT = 1u << 7,
    EF_SORT = 1u << 8,
    EF_EACH = 1u << 9,
    EF_PIPE = 1u << 10,
    EF_PUTS = 1u << 11,
    EF_CONCAT = 1u << 12,
    EF_MODCALL = 1u << 13,
    EF_MODULE = 1u << 14,
};

/* A `def f` or `defp f` in the program. */
static bool defined(const char *w, size_t wl) {
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        const char *s = NULL;
        if (startsWord(a, b, "def")) s = skipSp(a + 3, b);
        else if (startsWord(a, b, "defp")) s = skipSp(a + 4, b);
        else if (startsWord(a, b, "fn")) s = skipSp(a + 2, b);
        if (s && (size_t)(b - s) >= wl && strncmp(s, w, wl) == 0 && !wordCh(s[wl])) return true;
    }
    return false;
}

/* `LogStats.main()`: a call of the program's own function through its module. */
static bool modCall(const char *a, const char *b, const char **fa, const char **fe) {
    if (!isupper((unsigned char)*a)) return false;
    const char *me = wordEnd(a, b);
    if (me >= b || *me != '.') return false;
    const char *f = me + 1, *e = wordEnd(f, b);
    if (e == f || e >= b || *e != '(' || matchClose(e, b) != b - 1 || !defined(f, (size_t)(e - f))) return false;
    *fa = f;
    *fe = e;
    return true;
}

static unsigned exFormsOf(const char *a, const char *b) {
    unsigned f = 0;
    /* Aether's own lines, mended already */
    if (startsWord(a, b, "fn") || startsWord(a, b, "let") || startsWord(a, b, "type") || startsWord(a, b, "loop") ||
        startsWord(a, b, "ret") || startsWith(a, b, "fx {") || spanIs(a, b, "}") || startsWith(a, b, "} else") ||
        b[-1] == ';' || b[-1] == '{')
        return 0;
    if (startsWord(a, b, "defmodule")) return EF_MODULE;
    if (startsWord(a, b, "def") || startsWord(a, b, "defp") || endsWith(a, b, " do") || isEndLine(a, b) ||
        isElseLine(a, b))
        f |= EF_BLOCK;
    if (startsWord(a, b, "case") || (arrowAt(a, b) && !spanHas(a, b, "fn "))) f |= EF_CASE;
    const char *fa, *fe;
    if (modCall(a, b, &fa, &fe)) f |= EF_MODCALL;
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = skipQuote(c, b);
            if (hasInterp(c, e)) f |= EF_PUTS;
            c = e;
            continue;
        }
        if (c[0] == '|' && c + 1 < b && c[1] == '>') f |= EF_PIPE;
        if (c[0] == '<' && c + 1 < b && c[1] == '>') f |= EF_CONCAT;
        if (c[0] == 'p' && startsWith(c, b, "parts:")) f |= EF_SPLIT;
        bool ws = c == a || !(wordCh(c[-1]) || c[-1] == '.');
        if (!ws) continue;
        if (startsWith(c, b, "Enum.reduce(")) f |= EF_REDUCE;
        else if (startsWith(c, b, "Enum.each(") || startsWith(c, b, "Enum.map(")) f |= EF_EACH;
        else if (startsWith(c, b, "Enum.frequencies(") || startsWith(c, b, "Enum.flat_map(")) f |= EF_COUNT;
        else if (startsWith(c, b, "Enum.sort_by(") || startsWith(c, b, "Enum.take(")) f |= EF_SORT;
        else if (startsWith(c, b, "Map.")) f |= EF_MAP;
        else if (startsWith(c, b, "String.")) f |= EF_STRING;
        else if (startsWith(c, b, "IO.puts(")) f |= EF_PUTS;
    }
    /* a tuple given back, `{counts, skipped + 1}` */
    if (*a == '{' && matchClose(a, b) == b - 1) f |= EF_REDUCE;
    /* a name's first assignment, without `let` */
    if ((islower((unsigned char)*a) || *a == '_' || *a == '{') && !startsWord(a, b, "for") && !startsWord(a, b, "if")) {
        const char *s = *a == '{' ? matchClose(a, b) : wordEnd(a, b);
        if (s && *a == '{') s++;
        const char *q = s ? skipSp(s, b) : NULL;
        if (q && q < b && *q == '=' && (q + 1 == b || (q[1] != '=' && q[1] != '>'))) f |= EF_LET;
    }
    return f;
}

static int formItems(unsigned forms, const char **items) {
    static const struct {
        unsigned f;
        const char *text;
    } kItems[] = {
        { EF_BLOCK, "a block is `{ ... }`: `def f(x) do` is `fn f(x: Int) -> Int {`, `for x <- xs do` is "
                    "`loop x in xs {`, `if c do` is `if c {`, and each `end` is `}`" },
        { EF_LET, "a first assignment is a `let` with its type: `xs = []` is `let xs: Text[] = [];`, `m = %{}` is "
                  "`let m: Map[Text, Int] = {};`" },
        { EF_REDUCE, "no closures: `Enum.reduce(xs, {a0, b0}, fn x, {a, b} -> ... end)` is a `let` for each part "
                     "and a `loop x in xs { ... }` that changes them" },
        { EF_CASE, "no `case`: its branches are an `if` chain, `if x == \"A\" { ... } else { ... }`" },
        { EF_MAP, "`Map.update(m, k, 1, &(&1 + 1))` is `m[k] = get(m, k, 0) + 1;`, `Map.get(m, k, 0)` is "
                  "`get(m, k, 0)`" },
        { EF_SPLIT, "`split` has no `parts:`: the first space is `index_of(s, \" \")`, and the two parts "
                    "`s[0..i]` and `s[i + 1..]`" },
        { EF_STRING, "`String.trim(s)` is `trim(s)`, `String.downcase(s)` is `lower(s)`, `String.split(s)` is "
                     "`split(s, \" \")`" },
        { EF_COUNT, "`Enum.flat_map` and `Enum.frequencies` are loops: `freq[w] = get(freq, w, 0) + 1;`" },
        { EF_SORT, "`Enum.sort_by(xs, fn {w, c} -> {-c, w} end)` is a record per pair sorted minor key first, "
                   "`sorted_by_desc(sorted_by(rs, \"w\"), \"c\")`; `Enum.take(xs, 3)` is "
                   "`xs[0..min(3, length(xs))]`" },
        { EF_EACH, "`Enum.each(xs, fn x -> ... end)` is `loop x in xs { ... }`" },
        { EF_PUTS, "`IO.puts(\"#{a}: #{b}\")` is `fx { println(a, \": \", b); }`" },
        { EF_PIPE, "`x |> f(a)` is `f(x, a)`" },
        { EF_CONCAT, "`a <> b` is `a + b`" },
        { EF_MODCALL, "`M.main()` is `main()`" },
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
        unsigned f = exFormsOf(a, b);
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
    ExBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still Elixir, and the build tells them one at a time: in Aether, ",
         count, first, last);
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
    }
    bput(&nb, ".");
    if (!nb.ok) note[0] = '\0';
}

static const char *withRestAlso(char *hint, size_t hn, int skipFrom, int skipTo, int skipAlso, int skipAlso2) {
    char note[1400];
    unsigned long sum = srcSum(g_src);
    note[0] = '\0';
    if (g_noteSum != sum) restNote(skipFrom, skipTo, skipAlso, skipAlso2, note, sizeof(note));
    if (note[0]) g_noteSum = sum;
    size_t l = strlen(hint);
    if (note[0] && l + strlen(note) + 1 < hn) snprintf(hint + l, hn - l, "%s", note);
    return hint;
}

static const char *withRest(char *hint, size_t hn, int line) { return withRestAlso(hint, hn, line, line, 0, 0); }

/* ---- prints ---- */

/* `IO.puts("#{level}: #{n}")` is `println(level, ": ", n)`: the call's
 * arguments in o. */
static bool xlPutsArgs(ExBuf *o, const char *a, const char *b) {
    trim(&a, &b);
    if (a >= b) return false;
    if (*a == '"' && skipQuote(a, b) == b - 1) {
        int nargs = 0;
        const char *s = a + 1, *e = b - 1;
        const char *lit = s;
        for (const char *c = s; c <= e; c++) {
            bool at = c < e && c[0] == '#' && c + 1 < e && c[1] == '{';
            if (c < e && *c == '\\') {
                c++;
                continue;
            }
            if (!at && c < e) continue;
            if (c > lit) {
                bfmt(o, "%s\"%.*s\"", nargs ? ", " : "", (int)(c - lit), lit);
                nargs++;
            }
            if (c == e) break;
            const char *cl = matchClose(c + 1, e);
            if (!cl) return false;
            if (nargs) bput(o, ", ");
            if (!xlExpr(o, c + 2, cl, 1)) return false;
            nargs++;
            c = cl;
            lit = cl + 1;
        }
        if (!nargs) bput(o, "\"\"");
        return o->ok;
    }
    return xlExpr(o, a, b, 1);
}

/* ---- a reduce's accumulator ---- */

typedef struct {
    int line, end, n;
    char outer[2][48]; /* the names the result is bound to */
    char inner[2][48]; /* the closure's names for them */
    char item[48];
} ExReduce;

/* `{counts, skipped} = Enum.reduce(lines, {%{}, 0}, fn line, {counts, skipped} ->`
 * on line `line`: its parts in r, and the pieces of the call in pa/pb. */
static bool reduceAt(int line, ExReduce *r, const char **init, const char **initEnd, const char **xs,
                     const char **xsEnd) {
    const char *a, *b;
    if (!lineCode(g_src, line, &a, &b) || a >= b || !endsWith(a, b, "->")) return false;
    const char *ls = lineAt(g_src, line);
    memset(r, 0, sizeof(*r));
    r->line = line;
    const char *lhs = a, *lhsEnd;
    if (*a == '{') {
        const char *cl = matchClose(a, b);
        if (!cl) return false;
        const char *pa[3], *pb[3];
        int np = splitArgs(a + 1, cl, pa, pb, 2);
        if (np != 2) return false;
        for (int i = 0; i < 2; i++) {
            if (wordEnd(pa[i], pb[i]) != pb[i] || pb[i] - pa[i] >= 48) return false;
            snprintf(r->outer[i], 48, "%.*s", (int)(pb[i] - pa[i]), pa[i]);
        }
        r->n = 2;
        lhsEnd = cl + 1;
    } else {
        lhsEnd = wordEnd(a, b);
        if (lhsEnd == a || lhsEnd - a >= 48) return false;
        snprintf(r->outer[0], 48, "%.*s", (int)(lhsEnd - a), a);
        r->n = 1;
    }
    (void)lhs;
    const char *q = skipSp(lhsEnd, b);
    if (q >= b || *q != '=' || q[1] == '=') return false;
    q = skipSp(q + 1, b);
    if (!startsWith(q, b, "Enum.reduce(")) return false;
    const char *args = q + 12;
    /* the call is open: its arguments run to the `fn` */
    const char *pa[4], *pb[4];
    const char *fnAt = NULL;
    for (const char *c = args; c + 3 < b; c++) {
        if (*c == '"') {
            c = skipQuote(c, b);
            continue;
        }
        if (startsWord(c, b, "fn") && (c[-1] == ' ' || c[-1] == ',')) {
            fnAt = c;
            break;
        }
    }
    if (!fnAt) return false;
    const char *argEnd = fnAt;
    while (argEnd > args && (argEnd[-1] == ' ' || argEnd[-1] == ',')) argEnd--;
    int np = splitArgs(args, argEnd, pa, pb, 3);
    if (np != 2) return false;
    *xs = pa[0];
    *xsEnd = pb[0];
    *init = pa[1];
    *initEnd = pb[1];
    /* `fn line, {counts, skipped} ->` */
    const char *pf = skipSp(fnAt + 2, b), *arrow = b - 2;
    const char *fa[3], *fb[3];
    int nf = splitArgs(pf, arrow, fa, fb, 2);
    if (nf != 2 || wordEnd(fa[0], fb[0]) != fb[0] || fb[0] - fa[0] >= 48) return false;
    snprintf(r->item, 48, "%.*s", (int)(fb[0] - fa[0]), fa[0]);
    if (r->n == 2) {
        const char *ia[3], *ib[3];
        if (*fa[1] != '{') return false;
        const char *cl = matchClose(fa[1], fb[1]);
        if (!cl || splitArgs(fa[1] + 1, cl, ia, ib, 2) != 2) return false;
        for (int i = 0; i < 2; i++) {
            if (wordEnd(ia[i], ib[i]) != ib[i] || ib[i] - ia[i] >= 48) return false;
            snprintf(r->inner[i], 48, "%.*s", (int)(ib[i] - ia[i]), ia[i]);
        }
    } else {
        if (wordEnd(fa[1], fb[1]) != fb[1] || fb[1] - fa[1] >= 48) return false;
        snprintf(r->inner[0], 48, "%.*s", (int)(fb[1] - fa[1]), fa[1]);
    }
    r->end = blockEnd(line, indentOf(ls));
    return true;
}

/* The reduce whose closure holds line `line`, or false. */
static bool enclosingReduce(int line, ExReduce *r) {
    const char *ls = lineAt(g_src, line);
    if (!ls) return false;
    int ind = indentOf(ls);
    for (int l = line - 1; l >= 1; l--) {
        const char *s = lineAt(g_src, l), *a, *b;
        if (!s || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(s);
        if (li >= ind) continue;
        const char *i0, *i1, *x0, *x1;
        if (reduceAt(l, r, &i0, &i1, &x0, &x1)) return r->end == 0 || r->end > line;
        ind = li;
    }
    return false;
}

/* The accumulator of a tuple `{counts, skipped + 1}` whose reduce line is
 * mended already (`let counts: ...; let skipped: ...; loop line in lines {`):
 * the name each part changes, when each was declared before `line`. */
static bool tupleNames(int line, const char *a, const char *b, ExReduce *r) {
    trim(&a, &b);
    if (*a != '{' || matchClose(a, b) != b - 1) return false;
    const char *pa[3], *pb[3];
    int np = splitArgs(a + 1, b - 1, pa, pb, 2);
    if (np != 2) return false;
    memset(r, 0, sizeof(*r));
    r->n = 2;
    for (int i = 0; i < 2; i++) {
        const char *x = pa[i], *y = pb[i];
        if (startsWith(x, y, "Map.update(") || startsWith(x, y, "Map.put(")) x = strchr(x, '(') + 1;
        const char *we = wordEnd(x, y);
        if (we == x || we - x >= 48 || !(islower((unsigned char)*x) || *x == '_')) return false;
        const char *da, *db;
        int dl = declLine(x, (size_t)(we - x), &da, &db, NULL, 0);
        if (!dl || dl >= line) return false;
        snprintf(r->outer[i], 48, "%.*s", (int)(we - x), x);
        snprintf(r->inner[i], 48, "%.*s", (int)(we - x), x);
    }
    return true;
}

/* The reduce that gives back the tuple at [a, b) on line `line`. */
static bool accFor(int line, const char *a, const char *b, ExReduce *r) {
    return enclosingReduce(line, r) || tupleNames(line, a, b, r);
}

/* The statement that sets accumulator part `outer` (`inner` in the closure)
 * to `e`, in o: "" when it is unchanged. */
static bool partStmt(ExBuf *o, const char *outer, const char *inner, const char *a, const char *b) {
    trim(&a, &b);
    size_t il = strlen(inner);
    if (spanIs(a, b, inner)) return true;
    const char *we = wordEnd(a, b);
    if ((size_t)(we - a) == il && strncmp(a, inner, il) == 0) {
        const char *q = skipSp(we, b);
        if (q + 1 < b && (*q == '+' || *q == '-') && q[1] == ' ') {
            ExBuf t;
            char tb[300];
            binit(&t, tb, sizeof(tb));
            if (!xlExpr(&t, q + 1, b, 1)) return false;
            bfmt(o, "%s%s %c= %s;", o->u ? " " : "", outer, *q, tb);
            return o->ok;
        }
    }
    if (startsWith(a, b, "Map.update(") && b[-1] == ')') {
        const char *pa[5], *pb[5];
        if (splitArgs(a + 11, b - 1, pa, pb, 4) != 4 || !spanIs(pa[0], pb[0], inner)) return false;
        /* `&(&1 + 1)` with a start of 1 */
        const char *f = pa[3], *fe = pb[3];
        if (!startsWith(f, fe, "&(&1 + ") || fe[-1] != ')') return false;
        const char *na = f + 7, *nb = fe - 1;
        trim(&na, &nb);
        if (!spanIs(pa[2], pb[2], "1") || !spanIs(na, nb, "1")) return false;
        ExBuf t;
        char key[200];
        binit(&t, key, sizeof(key));
        if (!xlExpr(&t, pa[1], pb[1], 1)) return false;
        bfmt(o, "%s%s[%s] = get(%s, %s, 0) + 1;", o->u ? " " : "", outer, key, outer, key);
        return o->ok;
    }
    if (startsWith(a, b, "Map.put(") && b[-1] == ')') {
        const char *pa[4], *pb[4];
        if (splitArgs(a + 8, b - 1, pa, pb, 3) != 3 || !spanIs(pa[0], pb[0], inner)) return false;
        ExBuf t;
        char key[200], val[300];
        binit(&t, key, sizeof(key));
        if (!xlExpr(&t, pa[1], pb[1], 1)) return false;
        binit(&t, val, sizeof(val));
        if (!xlExpr(&t, pa[2], pb[2], 1)) return false;
        bfmt(o, "%s%s[%s] = %s;", o->u ? " " : "", outer, key, val);
        return o->ok;
    }
    ExBuf t;
    char val[400];
    binit(&t, val, sizeof(val));
    if (!xlExpr(&t, a, b, 1)) return false;
    bfmt(o, "%s%s = %s;", o->u ? " " : "", outer, val);
    return o->ok;
}

/* A tuple `{e1, e2}` that a reduce's closure gives back, as the statements
 * that set the parts that changed. */
static bool tupleStmts(const ExReduce *r, const char *a, const char *b, char *out, size_t n) {
    ExBuf o;
    binit(&o, out, n);
    trim(&a, &b);
    if (r->n == 2) {
        if (*a != '{' || matchClose(a, b) != b - 1) return false;
        const char *pa[3], *pb[3];
        if (splitArgs(a + 1, b - 1, pa, pb, 2) != 2) return false;
        for (int i = 0; i < 2; i++)
            if (!partStmt(&o, r->outer[i], r->inner[i], pa[i], pb[i])) return false;
    } else if (!partStmt(&o, r->outer[0], r->inner[0], a, b))
        return false;
    return o.ok;
}

/* The list that a flat_map's closure around line `line` builds: its name
 * (`error_words`), from `error_words = Enum.flat_map(xs, fn x ->` or that
 * line mended, `let error_words: Text[] = []; loop x in xs {`. */
static bool flatMapFor(int line, char *name, size_t n) {
    const char *ls = lineAt(g_src, line);
    if (!ls) return false;
    int ind = indentOf(ls);
    for (int l = line - 1; l >= 1; l--) {
        const char *s = lineAt(g_src, l), *a, *b;
        if (!s || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(s);
        if (li >= ind) continue;
        ind = li;
        const char *nm = a;
        if (startsWord(a, b, "let")) nm = skipSp(a + 3, b);
        const char *ne = wordEnd(nm, b), *q = skipSp(ne, b);
        if (ne == nm || ne - nm >= (long)n) return false;
        if ((nm == a && q < b && *q == '=' && startsWith(skipSp(q + 1, b), b, "Enum.flat_map(") && endsWith(a, b, "->")) ||
            (nm != a && endsWith(a, b, "{") && spanHas(a, b, "= []; loop "))) {
            snprintf(name, n, "%.*s", (int)(ne - nm), nm);
            return true;
        }
        if (startsWord(a, b, "fn") || startsWord(a, b, "def") || startsWord(a, b, "defp")) return false;
    }
    return false;
}

/* What a branch's body at [a, b) on line `line` gives back, as the
 * statements that keep it: a reduce's tuple sets the parts that changed, a
 * flat_map's list is added to the list it builds (`[]` adds nothing, "").
 * False when the body is neither. */
static bool xlStmt(ExBuf *o, const char *a, const char *b);

/* A branch's own statement once a reduce is mended into a loop: `skipped +=
 * 1`, `Map.update(counts, level, 1, &(&1 + 1))`, `IO.puts(...)` (a model
 * tester's round 824), in out. */
static bool stmtBody(const char *a, const char *b, char *out, size_t n) {
    ExBuf o;
    trim(&a, &b);
    if (b > a && b[-1] == ';') {
        b--;
        trim(&a, &b);
    }
    binit(&o, out, n);
    if (xlStmt(&o, a, b)) return o.ok;
    binit(&o, out, n);
    if ((startsWith(a, b, "Map.update(") || startsWith(a, b, "Map.put(")) && b[-1] == ')') {
        const char *m = skipSp(strchr(a, '(') + 1, b), *me = wordEnd(m, b);
        char nm[48];
        if (me == m || me - m >= (long)sizeof(nm) || *skipSp(me, b) != ',') return false;
        snprintf(nm, sizeof(nm), "%.*s", (int)(me - m), m);
        return partStmt(&o, nm, nm, a, b) && o.u > 0;
    }
    const char *we = wordEnd(a, b), *q = skipSp(we, b);
    if (we == a || q + 2 >= b || !(q[0] == '+' || q[0] == '-' || q[0] == '*') || q[1] != '=') return false;
    char x[400];
    ExBuf xb;
    binit(&xb, x, sizeof(x));
    if (!xlExpr(&xb, skipSp(q + 2, b), b, 1)) return false;
    bfmt(&o, "%.*s %c= %s;", (int)(we - a), a, q[0], x);
    return o.ok;
}

static bool bodyStmts(int line, const char *a, const char *b, char *out, size_t n) {
    trim(&a, &b);
    out[0] = '\0';
    ExReduce red;
    if (*a == '{' && accFor(line, a, b, &red)) return tupleStmts(&red, a, b, out, n);
    char nm[48];
    if (!flatMapFor(line, nm, sizeof(nm))) return stmtBody(a, b, out, n);
    if (spanIs(a, b, "[]")) return true;
    char x[400];
    ExBuf xb, o;
    binit(&xb, x, sizeof(x));
    if (!xlExpr(&xb, a, b, 1)) return false;
    binit(&o, out, n);
    bfmt(&o, "%s = %s + %s;", nm, nm, x);
    return o.ok;
}

/* ---- case ---- */

typedef struct {
    int line;
    const char *pat, *patEnd, *body, *bodyEnd; /* body empty: the branch's lines follow */
} ExBranch;

static int caseBranches(int line, int end, ExBranch *br, int max) {
    int nb = 0, bind = -1;
    for (int l = line + 1; l < end; l++) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(ls);
        if (bind < 0) bind = li;
        if (li != bind) continue;
        const char *ar = arrowAt(a, b);
        if (!ar || nb >= max) return -1;
        br[nb].line = l;
        br[nb].pat = a;
        br[nb].patEnd = ar;
        trim(&br[nb].pat, &br[nb].patEnd);
        br[nb].body = skipSp(ar + 2, b);
        br[nb].bodyEnd = b;
        nb++;
    }
    return nb;
}

/* ---- sorting with a closure ---- */

static bool wordUsed(const char *w) {
    size_t wl = strlen(w);
    for (const char *c = g_src; (c = strstr(c, w)) != NULL; c += wl)
        if ((c == g_src || !wordCh(c[-1])) && !wordCh(c[wl])) return true;
    return false;
}

/* `Map[Text, Int]`'s key and value types. */
static bool mapParts(const char *t, char *k, char *v, size_t n) {
    size_t tl = strlen(t);
    if (strncmp(t, "Map[", 4) != 0 || t[tl - 1] != ']') return false;
    const char *pa[3], *pb[3];
    if (splitArgs(t + 4, t + tl - 1, pa, pb, 2) != 2) return false;
    snprintf(k, n, "%.*s", (int)(pb[0] - pa[0]), pa[0]);
    snprintf(v, n, "%.*s", (int)(pb[1] - pa[1]), pa[1]);
    return true;
}

typedef struct {
    char rec[48];       /* the record type, named here */
    char f[2][48];      /* its fields: the closure's names for a pair */
    char ft[2][64];     /* their types: the map's key and value */
    char src[200];      /* the map, in Aether's words */
    char sortExpr[400]; /* `sorted_by_desc(sorted_by(rows, "w"), "c")` */
    char rows[16];      /* the list of records */
    int take;           /* Enum.take's count, or 0 */
} ExSort;

/* `freqs |> Enum.sort_by(fn {w, c} -> {-c, w} end) |> Enum.take(3)` over a
 * map: a record per pair, sorted by its fields from the minor key up. */
static bool parseSortBy(const char *a, const char *b, ExSort *so) {
    char un[700];
    const char *x = a, *y = b;
    trim(&x, &y);
    if (unpipe(x, y, un, sizeof(un))) {
        x = un;
        y = un + strlen(un);
    }
    memset(so, 0, sizeof(*so));
    const char *pa[4], *pb[4];
    if (startsWith(x, y, "Enum.take(") && y[-1] == ')') {
        if (splitArgs(x + 10, y - 1, pa, pb, 2) != 2 || wordEnd(pa[1], pb[1]) != pb[1] ||
            !isdigit((unsigned char)*pa[1]))
            return false;
        so->take = atoi(pa[1]);
        x = pa[0];
        y = pb[0];
    }
    if (!startsWith(x, y, "Enum.sort_by(") || y[-1] != ')') return false;
    if (splitArgs(x + 13, y - 1, pa, pb, 2) != 2) return false;
    char t[96], k[64], v[64];
    if (!typeOf(pa[0], pb[0], t, sizeof(t), 0) || !mapParts(t, k, v, sizeof(k))) return false;
    ExBuf sb;
    binit(&sb, so->src, sizeof(so->src));
    if (!xlExpr(&sb, pa[0], pb[0], 1)) return false;
    /* `fn {w, c} -> {-c, w} end` */
    const char *f = pa[1], *fe = pb[1];
    if (!startsWord(f, fe, "fn") || !endsWith(f, fe, " end")) return false;
    const char *ar = arrowAt(f + 2, fe - 4);
    if (!ar) return false;
    const char *pat = skipSp(f + 2, ar), *patEnd = ar;
    trim(&pat, &patEnd);
    const char *ka = skipSp(ar + 2, fe - 4), *kb = fe - 4;
    trim(&ka, &kb);
    if (*pat != '{' || matchClose(pat, patEnd) != patEnd - 1) return false;
    const char *na[3], *nb[3];
    if (splitArgs(pat + 1, patEnd - 1, na, nb, 2) != 2) return false;
    for (int i = 0; i < 2; i++) {
        if (wordEnd(na[i], nb[i]) != nb[i] || nb[i] - na[i] >= 48) return false;
        snprintf(so->f[i], 48, "%.*s", (int)(nb[i] - na[i]), na[i]);
    }
    snprintf(so->ft[0], 64, "%s", k);
    snprintf(so->ft[1], 64, "%s", v);
    /* the keys, major first */
    const char *kx[4], *ky[4];
    int nk;
    if (*ka == '{' && matchClose(ka, kb) == kb - 1)
        nk = splitArgs(ka + 1, kb - 1, kx, ky, 3);
    else {
        kx[0] = ka;
        ky[0] = kb;
        nk = 1;
    }
    if (nk < 1) return false;
    snprintf(so->rows, sizeof(so->rows), "%s", wordUsed("rows") ? "pairs" : "rows");
    char cur[400], next[400];
    snprintf(cur, sizeof(cur), "%s", so->rows);
    for (int i = nk - 1; i >= 0; i--) {
        const char *e = kx[i];
        bool desc = *e == '-';
        if (desc) e = skipSp(e + 1, ky[i]);
        int fi = spanIs(e, ky[i], so->f[0]) ? 0 : spanIs(e, ky[i], so->f[1]) ? 1 : -1;
        if (fi < 0) return false;
        int w = snprintf(next, sizeof(next), "%s(%s, \"%s\")", desc ? "sorted_by_desc" : "sorted_by", cur, so->f[fi]);
        if (w < 0 || (size_t)w >= sizeof(next)) return false;
        memcpy(cur, next, (size_t)w + 1);
    }
    snprintf(so->sortExpr, sizeof(so->sortExpr), "%s", cur);
    static const char *const names[] = { "Pair", "Row", "Entry", "Item" };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]) && !so->rec[0]; i++)
        if (!wordUsed(names[i])) snprintf(so->rec, sizeof(so->rec), "%s", names[i]);
    return so->rec[0] != '\0';
}

/* The fields of record type `R` declared in the program, in order (2 at most). */
static int recordFields(const char *r, char f[2][48]) {
    size_t rl = strlen(r);
    for (const char *c = strstr(g_src, "type "); c; c = strstr(c + 1, "type ")) {
        if (c != g_src && wordCh(c[-1])) continue;
        const char *nm = c + 5;
        while (*nm == ' ') nm++;
        if (strncmp(nm, r, rl) != 0 || wordCh(nm[rl])) continue;
        const char *open = strchr(nm, '{');
        const char *close = open ? strchr(open, '}') : NULL;
        if (!close) return 0;
        int n = 0;
        for (const char *q = open + 1; q < close && n < 3; q++) {
            if (!(isalpha((unsigned char)*q) || *q == '_') || wordCh(q[-1])) continue;
            const char *we = wordEnd(q, close), *col = skipSp(we, close);
            if (col < close && *col == ':' && we - q < 48) {
                if (n < 2) snprintf(f[n], 48, "%.*s", (int)(we - q), q);
                n++;
            }
            q = we;
        }
        return n == 2 ? 2 : 0;
    }
    return 0;
}

/* in with each whole word names[i] outside quotes written repl[i]. */
static bool subNames(const char *in, char *out, size_t n, char names[2][48], char repl[2][100]) {
    ExBuf o;
    binit(&o, out, n);
    const char *e = in + strlen(in);
    for (const char *c = in; c < e;) {
        if (*c == '"') {
            const char *q = skipQuote(c, e);
            bputn(&o, c, (size_t)(q + 1 - c));
            c = q + 1;
            continue;
        }
        if (wordCh(*c) && (c == in || !(wordCh(c[-1]) || c[-1] == '.'))) {
            const char *we = wordEnd(c, e);
            int hit = -1;
            for (int i = 0; i < 2; i++)
                if (spanIs(c, we, names[i])) hit = i;
            if (hit >= 0) bput(&o, repl[hit]);
            else bputn(&o, c, (size_t)(we - c));
            c = we;
            continue;
        }
        bputn(&o, c, 1);
        c++;
    }
    return o.ok;
}

/* A closure's body as a statement: `IO.puts(...)` is `fx { println(...); }`. */
static bool xlStmt(ExBuf *o, const char *a, const char *b) {
    trim(&a, &b);
    if (startsWith(a, b, "IO.puts(") && matchClose(a + 7, b) == b - 1) {
        bput(o, "fx { println(");
        if (!xlPutsArgs(o, a + 8, b - 1)) return false;
        bput(o, "); }");
        return o->ok;
    }
    return false;
}

/* ---- the hint for a line ---- */

static const char *exHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeElixir(src)) return NULL;
    g_src = src;
    const char *ls = lineAt(src, line), *a, *b;
    if (!ls || !lineCode(src, line, &a, &b) || a >= b) return NULL;
    int ind = indentOf(ls);
    char *hint = g_exHint;
    size_t hn = sizeof(g_exHint);
    char out[1600];
    ExBuf o;
    binit(&o, out, sizeof(out));

    /* `defmodule LogStats do` */
    if (startsWord(a, b, "defmodule")) {
        const char *nm = skipSp(a + 9, b), *ne = dottedEnd(nm, b);
        int end = blockEnd(line, ind), call = 0, nl = lineCount(src);
        char callNote[300] = "";
        for (int l = 1; l <= nl && !call; l++) {
            const char *x, *y, *fa, *fe;
            if (!lineCode(src, l, &x, &y) || x >= y || (size_t)(y - x) <= (size_t)(ne - nm)) continue;
            if (strncmp(x, nm, (size_t)(ne - nm)) != 0 || x[ne - nm] != '.' || !modCall(x, y, &fa, &fe)) continue;
            call = l;
            snprintf(callNote, sizeof(callNote), ", and line %d's `%.*s` is `%.*s;`", l, (int)(y - x), x,
                     (int)(y - fa), fa);
        }
        if (end)
            snprintf(hint, hn,
                     "this is Elixir: Aether has no module block in one program, so leave out this line and its "
                     "`end`, line %d; each `def` in it is a top-level `fn`%s.",
                     end, callNote);
        else
            snprintf(hint, hn,
                     "this is Elixir: Aether has no module block in one program, so leave out this line and the "
                     "`end` that closes it; each `def` in it is a top-level `fn`%s.",
                     callNote);
        return withRestAlso(hint, hn, line, line, end, call);
    }
    /* `LogStats.main()` */
    const char *fa, *fe;
    if (modCall(a, b, &fa, &fe)) {
        snprintf(hint, hn, "this is Elixir: the functions are top-level in Aether, so the line is `%.*s;`.",
                 (int)(b - fa), fa);
        return withRest(hint, hn, line);
    }
    /* `def main do`, `defp count(xs) do` */
    if (startsWord(a, b, "def") || startsWord(a, b, "defp")) {
        const char *nm = skipSp(wordEnd(a, b), b), *ne = dottedEnd(nm, b);
        int end = blockEnd(line, ind);
        int np = 0;
        const char *pa[12], *pb[12];
        if (ne < b && *ne == '(') {
            const char *cl = matchClose(ne, b);
            if (!cl) return NULL;
            np = splitArgs(ne + 1, cl, pa, pb, 12);
            if (np < 0) return NULL;
        }
        char endNote[80] = "";
        if (end) snprintf(endNote, sizeof(endNote), ", and its `end`, line %d, is `}`", end);
        if (np == 0 && spanIs(nm, ne, "main")) {
            snprintf(hint, hn, "this is Elixir: in Aether the line is `fn main() -> Void {`%s.", endNote);
            return withRestAlso(hint, hn, line, line, end, 0);
        }
        bfmt(&o, "fn %.*s(", (int)(ne - nm), nm);
        for (int i = 0; i < np; i++) bfmt(&o, "%s%.*s: Type", i ? ", " : "", (int)(pb[i] - pa[i]), pa[i]);
        bput(&o, ") -> Type {");
        if (!o.ok) return NULL;
        snprintf(hint, hn,
                 "this is Elixir: a function is `fn name(a: Int, b: Text) -> Int { ... }`, each parameter and the "
                 "result typed (`Void` for none): here `%s` with each `Type` written%s.",
                 out, endNote);
        return withRestAlso(hint, hn, line, line, end, 0);
    }
    /* `end`, `end)` */
    if (isEndLine(a, b)) {
        int open = blockOpen(line, ind);
        const char *x, *y;
        if (open && lineCode(src, open, &x, &y) && spanHas(x, y, "Enum.") && endsWith(x, y, "->"))
            snprintf(hint, hn,
                     "this is Elixir: Aether closes a block with `}`, so this `%.*s` is `}`, the end of line %d's "
                     "loop.",
                     (int)(b - a), a, open);
        else
            snprintf(hint, hn, "this is Elixir: Aether closes a block with `}`, so this `end` is `}`.");
        return withRest(hint, hn, line);
    }
    if (isElseLine(a, b)) {
        snprintf(hint, hn, "this is Elixir: in Aether `else` is `} else {`: the `}` closes the `if` block above it.");
        return withRest(hint, hn, line);
    }
    /* `if c do` */
    if (startsWord(a, b, "if") && endsWith(a, b, " do")) {
        int end = blockEnd(line, ind);
        if (!xlExpr(&o, a + 2, b - 3, 1)) return NULL;
        if (end)
            snprintf(hint, hn, "this is Elixir: in Aether the line is `if %s {`, and its `end`, line %d, is `}`.", out,
                     end);
        else
            snprintf(hint, hn, "this is Elixir: in Aether the line is `if %s {`.", out);
        return withRestAlso(hint, hn, line, line, end, 0);
    }
    /* `for level <- ["ERROR", "WARN"] do` */
    if (startsWord(a, b, "for") && endsWith(a, b, " do")) {
        const char *x = skipSp(a + 3, b), *xe = wordEnd(x, b), *q = skipSp(xe, b);
        if (xe == x || !startsWith(q, b, "<-")) return NULL;
        if (!xlExpr(&o, q + 2, b - 3, 1)) return NULL;
        int end = blockEnd(line, ind);
        char endNote[80] = "";
        if (end) snprintf(endNote, sizeof(endNote), ", and its `end`, line %d, is `}`", end);
        /* a list literal is looped over through a typed `let` */
        char t[96];
        if (out[0] == '[' && typeOf(q + 2, b - 3, t, sizeof(t), 0)) {
            char nm[64];
            snprintf(nm, sizeof(nm), "%.*ss", (int)(xe - x), x);
            if (xe - x > 40 || wordUsed(nm)) snprintf(nm, sizeof(nm), "items");
            snprintf(hint, hn, "this is Elixir: in Aether the line is `let %s: %s = %s; loop %.*s in %s {`%s.", nm, t,
                     out, (int)(xe - x), x, nm, endNote);
        } else
            snprintf(hint, hn, "this is Elixir: in Aether the line is `loop %.*s in %s {`%s.", (int)(xe - x), x, out,
                     endNote);
        return withRestAlso(hint, hn, line, line, end, 0);
    }
    /* `IO.puts("#{level}: #{n}")` */
    if (startsWith(a, b, "IO.puts(") && matchClose(a + 7, b) == b - 1) {
        bput(&o, "fx { println(");
        if (!xlPutsArgs(&o, a + 8, b - 1)) return NULL;
        bput(&o, "); }");
        if (!o.ok) return NULL;
        snprintf(hint, hn, "this is Elixir: in Aether the line is `%s`.", out);
        return withRest(hint, hn, line);
    }
    /* `Enum.each(top, fn {w, c} -> IO.puts("#{w}: #{c}") end)` */
    if (startsWith(a, b, "Enum.each(") && b[-1] == ')') {
        const char *pa[3], *pb[3];
        if (splitArgs(a + 10, b - 1, pa, pb, 2) != 2) return NULL;
        const char *f = pa[1], *fe = pb[1];
        if (!startsWord(f, fe, "fn") || !endsWith(f, fe, " end")) return NULL;
        const char *ar = arrowAt(f + 2, fe - 4);
        if (!ar) return NULL;
        const char *pat = skipSp(f + 2, ar), *patEnd = ar;
        trim(&pat, &patEnd);
        char xs[200], body[600];
        ExBuf xb2, bb;
        binit(&xb2, xs, sizeof(xs));
        binit(&bb, body, sizeof(body));
        if (!xlExpr(&xb2, pa[0], pb[0], 1) || !xlStmt(&bb, ar + 2, fe - 4)) return NULL;
        if (wordEnd(pat, patEnd) == patEnd) {
            snprintf(hint, hn, "this is Elixir: in Aether the line is `loop %.*s in %s { %s }`.", (int)(patEnd - pat),
                     pat, xs, body);
            return withRest(hint, hn, line);
        }
        /* `{w, c}`: a record's fields, from the list's `let top: Pair[]` or its sort */
        const char *na[3], *nb[3];
        if (*pat != '{' || matchClose(pat, patEnd) != patEnd - 1 || splitArgs(pat + 1, patEnd - 1, na, nb, 2) != 2)
            return NULL;
        char names[2][48], fields[2][48], repl[2][100];
        for (int i = 0; i < 2; i++) {
            if (wordEnd(na[i], nb[i]) != nb[i] || nb[i] - na[i] >= 48) return NULL;
            snprintf(names[i], 48, "%.*s", (int)(nb[i] - na[i]), na[i]);
        }
        const char *xa = pa[0], *xe = pb[0];
        if (wordEnd(xa, xe) != xe) return NULL;
        const char *da, *db;
        char lt[96];
        if (!declLine(xa, (size_t)(xe - xa), &da, &db, lt, sizeof(lt))) return NULL;
        ExSort so;
        size_t ll = strlen(lt);
        if (ll > 2 && lt[ll - 2] == '[' && lt[ll - 1] == ']') {
            lt[ll - 2] = '\0';
            if (recordFields(lt, fields) != 2) return NULL;
        } else if (parseSortBy(da, db, &so)) {
            snprintf(fields[0], 48, "%s", so.f[0]);
            snprintf(fields[1], 48, "%s", so.f[1]);
        } else
            return NULL;
        const char *pv = wordUsed("p") ? "pr" : "p";
        for (int i = 0; i < 2; i++) snprintf(repl[i], sizeof(repl[i]), "%s.%s", pv, fields[i]);
        char sub[700];
        if (!subNames(body, sub, sizeof(sub), names, repl)) return NULL;
        snprintf(hint, hn, "this is Elixir: in Aether the line is `loop %s in %s { %s }`.", pv, xs, sub);
        return withRest(hint, hn, line);
    }
    /* `{counts, skipped} = Enum.reduce(lines, {%{}, 0}, fn line, {counts, skipped} ->` */
    ExReduce r;
    const char *ia, *ib, *xa, *xb;
    if (reduceAt(line, &r, &ia, &ib, &xa, &xb)) {
        const char *pa[3], *pb[3];
        int np;
        if (r.n == 2) {
            if (*ia != '{' || matchClose(ia, ib) != ib - 1) return NULL;
            np = splitArgs(ia + 1, ib - 1, pa, pb, 2);
            if (np != 2) return NULL;
        } else {
            pa[0] = ia;
            pb[0] = ib;
            np = 1;
        }
        for (int i = 0; i < np; i++) {
            char t[96], v[300];
            ExBuf vb;
            binit(&vb, v, sizeof(v));
            if (!typeOf(pa[i], pb[i], t, sizeof(t), 0) || !xlExpr(&vb, pa[i], pb[i], 1)) return NULL;
            bfmt(&o, "let %s: %s = %s; ", r.outer[i], t, v);
        }
        char xs[300];
        ExBuf xbuf;
        binit(&xbuf, xs, sizeof(xs));
        if (!xlExpr(&xbuf, xa, xb, 1)) return NULL;
        bfmt(&o, "loop %s in %s {", r.item, xs);
        if (!o.ok) return NULL;
        char names[200] = "";
        bool same = true;
        for (int i = 0; i < r.n; i++)
            if (strcmp(r.outer[i], r.inner[i]) != 0) same = false;
        if (!same && r.n == 2)
            snprintf(names, sizeof(names), "; inside it, `%s` is `%s` and `%s` is `%s`", r.inner[0], r.outer[0],
                     r.inner[1], r.outer[1]);
        else if (!same)
            snprintf(names, sizeof(names), "; inside it, `%s` is `%s`", r.inner[0], r.outer[0]);
        char endNote[80] = "";
        if (r.end) snprintf(endNote, sizeof(endNote), ", its `end)`, line %d, is `}`", r.end);
        if (r.n == 2)
            snprintf(hint, hn,
                     "this is Elixir: Aether has no closures, and a loop changes the names set before it, so the "
                     "line is `%s`%s, and where a branch gives back `{%s, %s + 1}`, the loop sets the part that "
                     "changed, `%s += 1;`%s.",
                     out, endNote, r.inner[0], r.inner[1], r.outer[1], names);
        else
            snprintf(hint, hn,
                     "this is Elixir: Aether has no closures, and a loop changes the names set before it, so the "
                     "line is `%s`%s, and what the closure gives back is set to `%s`%s.",
                     out, endNote, r.outer[0], names);
        return withRestAlso(hint, hn, line, line, r.end, 0);
    }
    /* `case level do` and its branches */
    if (startsWord(a, b, "case") && endsWith(a, b, " do")) {
        int end = blockEnd(line, ind);
        ExBranch br[12];
        int nb = end ? caseBranches(line, end, br, 12) : -1;
        if (nb <= 0) return NULL;
        const char *sa = a + 4, *sb = b - 3;
        trim(&sa, &sb);
        /* `case String.split(s, " ", parts: 2) do` with `[level, msg] ->` */
        if (startsWith(sa, sb, "String.split(") && sb[-1] == ')') {
            const char *pa[4], *pb[4];
            if (splitArgs(sa + 13, sb - 1, pa, pb, 3) != 3 || !startsWith(pa[2], pb[2], "parts:")) return NULL;
            char s[300], sep[60];
            ExBuf t;
            binit(&t, s, sizeof(s));
            if (!xlExpr(&t, pa[0], pb[0], 1)) return NULL;
            binit(&t, sep, sizeof(sep));
            if (!xlExpr(&t, pa[1], pb[1], 1)) return NULL;
            bool plain = wordEnd(s, s + strlen(s)) == s + strlen(s);
            const char *sv = plain ? s : "t";
            if (!plain) bfmt(&o, "let t: Text = %s; ", s);
            bfmt(&o, "let sp: Int = index_of(%s, %s);", sv, sep);
            int two = -1, other = -1;
            for (int i = 0; i < nb; i++) {
                if (*br[i].pat == '[' && two < 0) two = i;
                else if (spanIs(br[i].pat, br[i].patEnd, "_")) other = i;
            }
            if (two < 0) return NULL;
            const char *qa[3], *qb[3];
            const char *cl = matchClose(br[two].pat, br[two].patEnd);
            if (!cl || splitArgs(br[two].pat + 1, cl, qa, qb, 2) != 2) return NULL;
            char test[200] = "", parts[400] = "";
            ExBuf pt;
            binit(&pt, parts, sizeof(parts));
            const char *what[2] = { "[0..sp]", "[sp + 1..]" };
            for (int i = 0; i < 2; i++) {
                if (*qa[i] == '"')
                    snprintf(test, sizeof(test), " && %s%s == %.*s", sv, what[i], (int)(qb[i] - qa[i]), qa[i]);
                else if (wordEnd(qa[i], qb[i]) == qb[i] && !spanIs(qa[i], qb[i], "_"))
                    bfmt(&pt, "%slet %.*s: Text = %s%s;", pt.u ? " " : "", (int)(qb[i] - qa[i]), qa[i], sv, what[i]);
            }
            bfmt(&o, " if sp >= 0%s {", test);
            /* a branch's body on its own line: what it gives back, kept */
            bool twoBody = br[two].body < br[two].bodyEnd;
            if (twoBody) {
                char st[500];
                if (!bodyStmts(br[two].line, br[two].body, br[two].bodyEnd, st, sizeof(st))) return NULL;
                if (st[0]) bfmt(&pt, "%s%s", pt.u ? " " : "", st);
            }
            if (!o.ok || !pt.ok) return NULL;
            char other_[700] = "";
            if (other >= 0) {
                const ExBranch *w = &br[other];
                if (w->body < w->bodyEnd) {
                    char st[500];
                    if (!bodyStmts(w->line, w->body, w->bodyEnd, st, sizeof(st))) return NULL;
                    if (st[0])
                        snprintf(other_, sizeof(other_), ", the `_ -> %.*s` on line %d is `} else { %s`",
                                 (int)(w->bodyEnd - w->body), w->body, w->line, st);
                    else
                        snprintf(other_, sizeof(other_), ", the `_ -> %.*s` on line %d keeps nothing, so leave it out",
                                 (int)(w->bodyEnd - w->body), w->body, w->line);
                } else
                    snprintf(other_, sizeof(other_), ", the `_ ->` on line %d is `} else {`", w->line);
            }
            snprintf(hint, hn,
                     "this is Elixir: Aether has no `case`, and `split` has no `parts:`, so the line is `%s`; the "
                     "branch `%.*s ->` on line %d is `%s`%s%s, and the `end`, line %d, is `}`.",
                     out, (int)(br[two].patEnd - br[two].pat), br[two].pat, br[two].line, parts,
                     twoBody ? "" : " before its own lines", other_, end);
            return withRestAlso(hint, hn, line, line, end, 0);
        }
        /* `case level do` with "A" -> ..., _ -> ...: an `if` chain */
        char subj[200];
        ExBuf sbuf;
        binit(&sbuf, subj, sizeof(subj));
        if (!xlExpr(&sbuf, sa, sb, 1)) return NULL;
        /* the branches give back a reduce's tuple or a flat_map's list: each keeps it */
        char bodies[12][300];
        for (int i = 0; i < nb; i++) {
            bool lit = *br[i].pat == '"' || isdigit((unsigned char)*br[i].pat);
            if (!lit && !spanIs(br[i].pat, br[i].patEnd, "_")) return NULL;
            if (br[i].body >= br[i].bodyEnd || !bodyStmts(br[i].line, br[i].body, br[i].bodyEnd, bodies[i], sizeof(bodies[i])))
                return NULL;
        }
        /* branches with one body: one test with `||` */
        bool first = true;
        for (int i = 0; i < nb;) {
            int j = i + 1;
            bool wild = spanIs(br[i].pat, br[i].patEnd, "_");
            while (!wild && j < nb && !spanIs(br[j].pat, br[j].patEnd, "_") && strcmp(bodies[j], bodies[i]) == 0) j++;
            if (wild)
                bput(&o, first ? "{ " : " } else { ");
            else {
                bput(&o, first ? "if " : " } else if ");
                for (int k = i; k < j; k++)
                    bfmt(&o, "%s%s == %.*s", k > i ? " || " : "", subj, (int)(br[k].patEnd - br[k].pat), br[k].pat);
                bput(&o, " { ");
            }
            bput(&o, bodies[i]);
            first = false;
            i = j;
        }
        bput(&o, " }");
        if (!o.ok) return NULL;
        snprintf(hint, hn, "this is Elixir: Aether has no `case`, so lines %d to %d are `%s`.", line, end, out);
        return withRestAlso(hint, hn, line, end, 0, 0);
    }
    /* `{counts, skipped + 1}` given back inside a reduce, or a branch that gives it */
    {
        ExReduce red;
        const char *ar = arrowAt(a, b);
        const char *ta = ar ? skipSp(ar + 2, b) : a;
        char fm[48];
        if (ar && ta < b && *ta != '{' && flatMapFor(line, fm, sizeof(fm))) {
            char st[600];
            if (!bodyStmts(line, ta, b, st, sizeof(st))) return NULL;
            if (st[0])
                snprintf(hint, hn,
                         "this is Elixir: in Aether the loop adds the list in place of giving it back, so this "
                         "branch is `%s` in the `if` that its `case` becomes.",
                         st);
            else
                snprintf(hint, hn, "this is Elixir: `[]` adds nothing to the list, so in Aether this branch is left out.");
            return withRest(hint, hn, line);
        }
        if (*ta == '{' && accFor(line, ta, b, &red)) {
            char st[600];
            if (!tupleStmts(&red, ta, b, st, sizeof(st))) return NULL;
            if (ar)
                snprintf(hint, hn,
                         "this is Elixir: in Aether the loop sets the parts that changed in place of the tuple, so "
                         "this branch is `%s` in the `if` that its `case` becomes.",
                         st[0] ? st : "{ }");
            else if (st[0])
                snprintf(hint, hn,
                         "this is Elixir: in Aether the loop sets the parts that changed in place of the tuple, so "
                         "the line is `%s`.",
                         st);
            else
                snprintf(hint, hn, "this is Elixir: the tuple changes nothing, so in Aether leave out this line.");
            return withRest(hint, hn, line);
        }
    }
    /* `freqs = Enum.frequencies(words)` */
    const char *we = wordEnd(a, b), *eq = skipSp(we, b);
    if (we > a && (islower((unsigned char)*a) || *a == '_') && eq < b && *eq == '=' && eq + 1 < b && eq[1] != '=' &&
        eq[1] != '>') {
        const char *ea = skipSp(eq + 1, b);
        size_t nl = (size_t)(we - a);
        if (startsWith(ea, b, "Enum.frequencies(") && matchClose(ea + 16, b) == b - 1) {
            char xs[300], t[96];
            ExBuf xb2;
            binit(&xb2, xs, sizeof(xs));
            if (!xlExpr(&xb2, ea + 17, b - 1, 1)) return NULL;
            const char *xa2 = ea + 17, *xb3 = b - 1;
            trim(&xa2, &xb3);
            char el[96] = "Text";
            if (typeOf(xa2, xb3, t, sizeof(t), 0) && endsWith(t, t + strlen(t), "[]") && strlen(t) < sizeof(el))
                snprintf(el, sizeof(el), "%.*s", (int)(strlen(t) - 2), t);
            snprintf(hint, hn,
                     "this is Elixir: in Aether the count is a loop, so the line is `let %.*s: Map[%s, Int] = {}; "
                     "loop w in %s { %.*s[w] = get(%.*s, w, 0) + 1; }`.",
                     (int)nl, a, el, xs, (int)nl, a, (int)nl, a);
            return withRest(hint, hn, line);
        }
        /* `words = Enum.flat_map(lines, fn line ->` */
        if (startsWith(ea, b, "Enum.flat_map(") && endsWith(ea, b, "->")) {
            const char *pa[3], *pb[3];
            const char *fnAt = NULL;
            for (const char *c = ea + 14; c + 3 < b && !fnAt; c++)
                if (startsWord(c, b, "fn") && (c[-1] == ' ' || c[-1] == ',')) fnAt = c;
            if (!fnAt) return NULL;
            const char *argEnd = fnAt;
            while (argEnd > ea + 14 && (argEnd[-1] == ' ' || argEnd[-1] == ',')) argEnd--;
            if (splitArgs(ea + 14, argEnd, pa, pb, 2) != 1) return NULL;
            const char *xn = skipSp(fnAt + 3, b), *xe = wordEnd(xn, b);
            if (xe == xn || skipSp(xe, b) != b - 2) return NULL;
            char xs[300];
            ExBuf xb2;
            binit(&xb2, xs, sizeof(xs));
            if (!xlExpr(&xb2, pa[0], pb[0], 1)) return NULL;
            int end = blockEnd(line, ind);
            char endNote[80] = "";
            if (end) snprintf(endNote, sizeof(endNote), ", its `end)`, line %d, is `}`", end);
            /* the list a branch gives back, as the closure has it: `String.split(String.downcase(msg))` */
            char given[400] = "...";
            for (int l = line + 1; end && l < end; l++) {
                const char *x, *y;
                if (!lineCode(src, l, &x, &y) || x >= y) continue;
                const char *ar = arrowAt(x, y), *ba = ar ? skipSp(ar + 2, y) : y;
                if (ba >= y || spanIs(ba, y, "[]")) continue;
                ExBuf gb;
                binit(&gb, given, sizeof(given));
                if (!xlExpr(&gb, ba, y, 1)) snprintf(given, sizeof(given), "...");
                break;
            }
            snprintf(hint, hn,
                     "this is Elixir: Aether has no closures, so the line is `let %.*s: Text[] = []; loop %.*s in %s "
                     "{`%s, and where a branch gives back a list, the loop adds it, `%.*s = %.*s + %s;`, and `[]` "
                     "adds nothing.",
                     (int)nl, a, (int)(xe - xn), xn, xs, endNote, (int)nl, a, (int)nl, a, given);
            return withRestAlso(hint, hn, line, line, end, 0);
        }
        /* `top = freqs |> Enum.sort_by(fn {w, c} -> {-c, w} end) |> Enum.take(3)` */
        ExSort so;
        if (parseSortBy(ea, b, &so)) {
            char last[500];
            if (so.take)
                snprintf(last, sizeof(last), "let sorted: %s[] = %s; let %.*s: %s[] = sorted[0..min(%d, length(sorted))];",
                         so.rec, so.sortExpr, (int)nl, a, so.rec, so.take);
            else
                snprintf(last, sizeof(last), "let %.*s: %s[] = %s;", (int)nl, a, so.rec, so.sortExpr);
            snprintf(hint, hn,
                     "this is Elixir: Aether sorts records by a field, not by a closure, so keep a record per pair, "
                     "`type %s { %s: %s; %s: %s; }` at the top level, and the line is `let %s: %s[] = []; loop %s in "
                     "keys(%s) { %s = %s + [new %s { %s: %s, %s: %s[%s] }]; } %s`, the minor key sorted first since "
                     "the sorts are stable.",
                     so.rec, so.f[0], so.ft[0], so.f[1], so.ft[1], so.rows, so.rec, so.f[0], so.src, so.rows, so.rows,
                     so.rec, so.f[0], so.f[0], so.f[1], so.src, so.f[0], last);
            return withRest(hint, hn, line);
        }
        /* `name = expr` */
        char t[96];
        bool typed = typeOf(ea, b, t, sizeof(t), 0);
        if (!xlExpr(&o, ea, b, 1)) return NULL;
        const char *da, *db;
        int dl = declLine(a, nl, &da, &db, NULL, 0);
        if (dl && dl < line)
            snprintf(hint, hn, "this is Elixir: in Aether the line is `%.*s = %s;`.", (int)nl, a, out);
        else if (typed)
            snprintf(hint, hn, "this is Elixir: in Aether the line is `let %.*s: %s = %s;`.", (int)nl, a, t, out);
        else
            snprintf(hint, hn,
                     "this is Elixir: a first assignment is a `let` with its type, so the line is `let %.*s: Type = "
                     "%s;` with its `Type` written.",
                     (int)nl, a, out);
        return withRest(hint, hn, line);
    }
    return NULL;
}

const char *aetherElixirLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = exHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}
