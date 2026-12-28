/* MATLAB (Octave) lines in Aether's words.
 *
 * A hurried model with MATLAB habits writes `%` comments, `function main()`
 * closed by `end`, a cell array `{'a', 'b'}`, `containers.Map()`,
 * `for i = 1:numel(xs)`, `xs{i}` and `m(k)`, `~=`, `str2double` tested with
 * `isnan`, `isKey`, `xs(end+1) = v`, `fprintf('%s: %.1f\n', ...)` and
 * `strjoin(arrayfun(@num2str, ...))`, and counts from 1 (a model tester's
 * MATLAB series, round 1251, 2026-12-09). The build told its `function` line
 * as Lua's, its cell array as Julia's, and its `for i = 1:numel(readings)` as
 * Lua's with the line itself back, `for i = 1:numel(readings);`, which does
 * not compile (round 1252 and the walk ahead of it).
 *
 * aetherMatlabLineHint(line) tells a parse error's line as Aether writes it,
 * with MATLAB's indexes counted from 0, then the next few lines that are
 * still MATLAB, each as Aether writes it, and closes with the count, range
 * and forms of the rest. A name's type comes from the program: what it is
 * first given, what its `end+1` and map slots are given, and a `str2double`
 * tested for a whole number (`day ~= floor(day)`) is read with
 * `try_parse_int`. NULL when the program is not plainly MATLAB, or when no
 * line near the error is one this file can write. */

#include "aether/matlab_hints.h"
#include "aether/fortran_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- text helpers ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} MBuf;

static void mputn(MBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) { b->ok = false; return; }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void mput(MBuf *b, const char *s) { mputn(b, s, strlen(s)); }

static void mputf(MBuf *b, const char *fmt, ...) {
    char tmp[1200];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) { b->ok = false; return; }
    mput(b, tmp);
}

static char lastCh(const MBuf *b) { return b->u ? b->s[b->u - 1] : '\0'; }

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trimSp(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--;
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncmp(a, w, wl) == 0;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(a, w, wl) == 0 && (a + wl == b || !wordCh(a[wl]));
}

static bool isIdent(const char *a, const char *b) {
    if (a >= b || isdigit((unsigned char)*a)) return false;
    for (const char *c = a; c < b; c++)
        if (!wordCh(*c)) return false;
    return true;
}

static bool isIntLit(const char *a, const char *b) {
    const char *c = a;
    if (c < b && *c == '-') c++;
    if (c >= b) return false;
    for (; c < b; c++)
        if (!isdigit((unsigned char)*c)) return false;
    return true;
}

static bool isNumLit(const char *a, const char *b) {
    const char *c = a;
    if (c < b && *c == '-') c++;
    if (c >= b || !(isdigit((unsigned char)*c) || *c == '.')) return false;
    for (; c < b; c++) {
        if (isdigit((unsigned char)*c) || *c == '.') continue;
        if ((*c == 'e' || *c == 'E') && c + 1 < b) {
            if (c[1] == '-' || c[1] == '+') c++;
            continue;
        }
        return false;
    }
    return true;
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

/* A `'` begins a text unless it follows a name, a number or a closing
 * bracket: there it transposes. */
static bool quoteAt(const char *a, const char *c) {
    if (*c == '"') return true;
    if (*c != '\'') return false;
    if (c == a) return true;
    char p = c[-1];
    return !(wordCh(p) || p == ')' || p == ']' || p == '}' || p == '\'' || p == '.');
}

static const char *quoteEnd(const char *c, const char *b) {
    char q = *c;
    for (const char *p = c + 1; p < b; p++)
        if (*p == q) {
            if (p + 1 < b && p[1] == q) { p++; continue; }
            return p;
        }
    return NULL;
}

static const char *matchClose(const char *a, const char *open, const char *b) {
    char o = *open, c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (q != open && quoteAt(a, q)) {
            const char *e = quoteEnd(q, b);
            if (!e) return NULL;
            q = e;
            continue;
        }
        if (*q == o) d++;
        else if (*q == c && --d == 0) return q;
    }
    return NULL;
}

/* The top-level pieces of [a, b) split at `sep` (one character). */
static int splitTop(const char *a, const char *b, char sep, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && quoteAt(a, q)) {
            const char *e = quoteEnd(q, b);
            if (!e) return -1;
            q = e;
            continue;
        }
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) d++;
        else if (q < b && (*q == ')' || *q == ']' || *q == '}')) d--;
        else if (q == b || (*q == sep && d == 0)) {
            if (n >= max) return -1;
            const char *x = s, *y = q;
            trimSp(&x, &y);
            pa[n] = x;
            pb[n] = y;
            n++;
            s = q + 1;
        }
    }
    return n;
}

/* The top-level pieces of a condition split at `||` (or `&&`). */
static int splitLogic(const char *a, const char *b, const char *op, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && quoteAt(a, q)) {
            const char *e = quoteEnd(q, b);
            if (!e) return -1;
            q = e;
            continue;
        }
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) d++;
        else if (q < b && (*q == ')' || *q == ']' || *q == '}')) d--;
        else if (q == b || (d == 0 && q + 1 < b && q[0] == op[0] && q[1] == op[1])) {
            if (n >= max) return -1;
            const char *x = s, *y = q;
            trimSp(&x, &y);
            pa[n] = x;
            pb[n] = y;
            n++;
            if (q < b) q++;
            s = q + 1;
        }
    }
    return n;
}

/* Where a comment begins in [a, b): a MATLAB `%` or an Aether `//` (*aeth). */
static const char *commentAt(const char *a, const char *b, bool *aeth) {
    *aeth = false;
    for (const char *c = a; c < b; c++) {
        if (quoteAt(a, c)) {
            const char *e = quoteEnd(c, b);
            if (!e) return b;
            c = e;
            continue;
        }
        if (*c == '%') return c;
        if (c + 1 < b && c[0] == '/' && c[1] == '/') { *aeth = true; return c; }
    }
    return b;
}

typedef struct {
    const char *a, *b;   /* the code, trimmed, comment and a last `;` kept */
    const char *ca, *cb; /* a MATLAB `%` comment's text, or ca NULL */
    bool aethCmt;        /* the line has an Aether `//` comment */
    bool ok;
} MLine;

static MLine lineParts(const char *src, int l) {
    MLine m;
    memset(&m, 0, sizeof(m));
    const char *ls = lineAt(src, l);
    if (!ls) return m;
    const char *le = lineEnd(ls), *x = ls, *y = le;
    trimSp(&x, &y);
    bool aeth = false;
    const char *pc = commentAt(x, y, &aeth);
    if (pc < y && !aeth) {
        const char *t = pc;
        while (t < y && *t == '%') t++;
        while (t < y && (*t == ' ' || *t == '\t')) t++;
        m.ca = t;
        m.cb = y;
    }
    m.aethCmt = aeth;
    const char *e = pc;
    trimSp(&x, &e);
    m.a = x;
    m.b = e;
    m.ok = true;
    return m;
}

/* [a, b) without a last `;` */
static void dropSemi(const char *a, const char **b) {
    while (*b > a && ((*b)[-1] == ';' || (*b)[-1] == ' ' || (*b)[-1] == '\t')) (*b)--;
}

/* ---- telling MATLAB from the rest ---- */

static const char *const kMarks[] = {
    "numel(",     "strsplit(",  "str2double(", "str2num(",       "num2str(",  "isKey(",   "containers.Map",
    "cellfun(",   "arrayfun(",  "strjoin(",    "strtrim(",       "disp(",     "fprintf('", "fprintf(\"",
    "sprintf('",  "end+1",      "end + 1",     "isfield(",       "num2cell(", "int2str(", "'UniformOutput'",
    "mat2str(",   "fieldnames(", "endfunction", "endfor",         "endif",
};

bool aetherLooksLikeMatlab(const char *src) {
    if (aetherLooksLikeFortran(src)) return false;
    if (!src) return false;
    hintLinesReset();
    unsigned marks = 0;
    int pct = 0, fns = 0, ends = 0;
    const int nm = (int)(sizeof(kMarks) / sizeof(kMarks[0]));
    for (int l = 1;; l++) {
        const char *ls = lineAt(src, l);
        if (!ls) break;
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trimSp(&a, &b);
        if (a >= b) continue;
        if (*a == '%' && (a + 1 == b || a[1] == ' ' || a[1] == '%' || a[1] == '\t')) pct++;
        /* R's `<-` (R has `strsplit` too) */
        {
            bool q = false;
            for (const char *c = a; c + 2 < b; c++) {
                if (*c == '"') q = !q;
                if (!q && c[0] == '<' && c[1] == '-' && (c == a || c[-1] == ' ')) return false;
            }
        }
        /* Lua's, Python's and Elixir's own words are not MATLAB's */
        if (startsWord(a, b, "local") || startsWord(a, b, "def") || startsWord(a, b, "defmodule") ||
            (b - a > 5 && strncmp(b - 5, " then", 5) == 0) || (b - a > 3 && strncmp(b - 3, " do", 3) == 0))
            return false;
        if (startsWord(a, b, "function")) fns++;
        MLine m = lineParts(src, l);
        const char *cb = m.b;
        dropSemi(m.a, &cb);
        if (spanIs(m.a, cb, "end")) ends++;
        for (const char *c = m.a; c < m.b; c++) {
            if (c == m.a || !(wordCh(c[-1]) || c[-1] == '.'))
                for (int k = 0; k < nm; k++)
                    if (strncmp(c, kMarks[k], strlen(kMarks[k])) == 0) marks |= 1u << k;
            if (quoteAt(m.a, c)) {
                const char *e = quoteEnd(c, m.b);
                if (!e) break;
                c = e;
            }
        }
    }
    int nmk = 0;
    for (unsigned x = marks; x; x &= x - 1) nmk++;
    /* `disp(`, `sprintf('` and `strsplit(` alone are not enough (PHP has
     * `sprintf('`, R `strsplit(`);
     * any other mark is MATLAB's own, and stays one when the rest of the
     * program is mended (a walk ahead of a model tester's MATLAB series:
     * `highs = containers.Map();` was the last line left) */
    unsigned weak = 0;
    for (int k = 0; k < nm; k++)
        if (strcmp(kMarks[k], "disp(") == 0 || strcmp(kMarks[k], "sprintf('") == 0 ||
            strcmp(kMarks[k], "strsplit(") == 0)
            weak |= 1u << k;
    return nmk >= 2 || (marks & ~weak) != 0 || (nmk >= 1 && (pct > 0 || (fns > 0 && ends > 0)));
}

/* ---- the program's names and their types ---- */

typedef enum { ML_K_UNK, ML_K_INT, ML_K_REAL, ML_K_TEXT, ML_K_BOOL, ML_K_LIST, ML_K_MAP } MKind;

typedef struct {
    MKind k, e, ee; /* a list of e; a map of e, or of lists of ee when e is ML_K_LIST */
} MT;

typedef struct {
    char name[40];
    MT t;
    bool parsed; /* given by `str2double` */
    bool whole;  /* tested for a whole number: read with `try_parse_int` */
    bool zero;   /* a loop's name counted from 0 */
    bool fn;     /* a function of the program */
    int decl;    /* the line of its `str2double` */
} MVar;

typedef struct {
    const char *src;
    MVar v[128];
    int nv;
    bool full;
    int curLine; /* the line scanAetherStmt reads */
    struct MNotes {
        char idx[200], parse[300], uniq[220], loop[260], kept[260];
        int need;          /* a told `!xOk` needs this line's `let (x, xOk)` */
        char needName[40];
    } nt;
} MCtx;

static MVar *findVar(MCtx *cx, const char *a, const char *b) {
    size_t n = (size_t)(b - a);
    if (n == 0 || n >= sizeof(cx->v[0].name)) return NULL;
    for (int i = 0; i < cx->nv; i++)
        if (strlen(cx->v[i].name) == n && strncmp(cx->v[i].name, a, n) == 0) return &cx->v[i];
    return NULL;
}

static MVar *addVar(MCtx *cx, const char *a, const char *b) {
    MVar *v = findVar(cx, a, b);
    if (v) return v;
    size_t n = (size_t)(b - a);
    if (n == 0 || n >= sizeof(cx->v[0].name) || cx->nv >= (int)(sizeof(cx->v) / sizeof(cx->v[0]))) {
        cx->full = true;
        return NULL;
    }
    v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    memcpy(v->name, a, n);
    v->name[n] = '\0';
    return v;
}

static MT mk(MKind k) { MT t = { k, ML_K_UNK, ML_K_UNK }; return t; }
static MT mkList(MKind e) { MT t = { ML_K_LIST, e, ML_K_UNK }; return t; }

static bool numeric(MKind k) { return k == ML_K_INT || k == ML_K_REAL; }

static MKind joinScalar(MKind a, MKind b) {
    if (a == ML_K_UNK) return b;
    if (b == ML_K_UNK) return a;
    if (numeric(a) && numeric(b)) return a == ML_K_REAL || b == ML_K_REAL ? ML_K_REAL : ML_K_INT;
    return a;
}

/* A map's slot given t: a list beats a scalar of its element's type. */
static void joinMapValue(MT *m, MT t) {
    if (t.k == ML_K_UNK) return;
    if (t.k == ML_K_LIST) {
        if (m->e != ML_K_LIST) { m->ee = joinScalar(t.e, m->e); m->e = ML_K_LIST; }
        else m->ee = joinScalar(m->ee, t.e);
    } else if (m->e == ML_K_LIST) {
        m->ee = joinScalar(m->ee, t.k);
    } else {
        m->e = joinScalar(m->e, t.k);
    }
}

static void joinType(MT *d, MT s) {
    if (s.k == ML_K_UNK) return;
    if (d->k == ML_K_UNK) { *d = s; return; }
    if (d->k == ML_K_LIST && s.k == ML_K_LIST) { d->e = joinScalar(d->e, s.e); return; }
    if (d->k == ML_K_MAP && s.k == ML_K_MAP) {
        if (s.e == ML_K_LIST) joinMapValue(d, mkList(s.ee));
        else if (s.e != ML_K_UNK) joinMapValue(d, mk(s.e));
        return;
    }
    if (d->k != ML_K_LIST && d->k != ML_K_MAP && s.k != ML_K_LIST && s.k != ML_K_MAP) d->k = joinScalar(d->k, s.k);
}

static bool typeName(MT t, char *out, size_t n) {
    static const char *const kScalar[] = { NULL, "Int", "Real", "Text", "Bool" };
    if (t.k >= ML_K_INT && t.k <= ML_K_BOOL) { snprintf(out, n, "%s", kScalar[t.k]); return true; }
    if (t.k == ML_K_LIST && t.e >= ML_K_INT && t.e <= ML_K_BOOL) { snprintf(out, n, "%s[]", kScalar[t.e]); return true; }
    if (t.k == ML_K_MAP) {
        if (t.e >= ML_K_INT && t.e <= ML_K_BOOL) { snprintf(out, n, "Map[Text, %s]", kScalar[t.e]); return true; }
        if (t.e == ML_K_LIST && t.ee >= ML_K_INT && t.ee <= ML_K_BOOL) {
            snprintf(out, n, "Map[Text, %s[]]", kScalar[t.ee]);
            return true;
        }
    }
    return false;
}

static MT exprType(MCtx *cx, const char *a, const char *b, int depth);

/* an Aether type written in [a, b): `Int`, `Real[]`, `Map[Text, Real[]]` */
static bool aetherScalar(const char *a, const char *b, MKind *k) {
    if (spanIs(a, b, "Int")) *k = ML_K_INT;
    else if (spanIs(a, b, "Real")) *k = ML_K_REAL;
    else if (spanIs(a, b, "Text")) *k = ML_K_TEXT;
    else if (spanIs(a, b, "Bool")) *k = ML_K_BOOL;
    else return false;
    return true;
}

static bool aetherTypeText(const char *a, const char *b, MT *t) {
    trimSp(&a, &b);
    MKind k;
    if (aetherScalar(a, b, &k)) { *t = mk(k); return true; }
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[' && aetherScalar(a, b - 2, &k)) { *t = mkList(k); return true; }
    if (b - a > 11 && strncmp(a, "Map[Text,", 9) == 0 && b[-1] == ']') {
        const char *v0 = a + 9, *v1 = b - 1;
        trimSp(&v0, &v1);
        MT m = mk(ML_K_MAP);
        if (aetherScalar(v0, v1, &k)) m.e = k;
        else if (v1 - v0 > 2 && v1[-1] == ']' && v1[-2] == '[' && aetherScalar(v0, v1 - 2, &k)) { m.e = ML_K_LIST; m.ee = k; }
        else return false;
        *t = m;
        return true;
    }
    return false;
}

/* a line already Aether's: `let n: T = ...`, `let (x, xOk) = try_parse_int(...)`,
 * `loop i in 0..length(xs) {`, `loop v in xs {` */
static bool scanAetherStmt(MCtx *cx, const char *a, const char *b);

/* the lowest-binding top-level operator in [a, b): 1 logic or comparison,
 * 2 `+`/`-`, 3 `*`/`/`, 0 none; *at its place */
static int topOp(const char *a, const char *b, const char **at) {
    int best = 0, d = 0;
    *at = NULL;
    for (const char *q = a; q < b; q++) {
        if (quoteAt(a, q)) {
            const char *e = quoteEnd(q, b);
            if (!e) return 0;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') { d++; continue; }
        if (*q == ')' || *q == ']' || *q == '}') { d--; continue; }
        if (d) continue;
        int lvl = 0;
        if ((q[0] == '&' || q[0] == '|') || (q[0] == '=' && q + 1 < b && q[1] == '=') ||
            (q[0] == '~' && q + 1 < b && q[1] == '=') || q[0] == '<' || q[0] == '>')
            lvl = 1;
        else if (q[0] == '+' || q[0] == '-') {
            const char *p = q;
            while (p > a && p[-1] == ' ') p--;
            if (p > a && (wordCh(p[-1]) || p[-1] == ')' || p[-1] == ']' || p[-1] == '}' || p[-1] == '\'')) {
                /* not `1e-3` */
                if (p == q && (p[-1] == 'e' || p[-1] == 'E') && p - 1 > a && isdigit((unsigned char)p[-2])) lvl = 0;
                else lvl = 2;
            }
        } else if (q[0] == '*' || q[0] == '/') lvl = 3;
        if (lvl && (best == 0 || lvl < best || (lvl == best && lvl != 1))) {
            if (best == 0 || lvl <= best) { best = lvl; *at = q; }
        }
    }
    return best;
}

static MT callType(MCtx *cx, const char *n0, const char *n1, const char *ia, const char *ib, bool brace, int depth) {
    MVar *v = findVar(cx, n0, n1);
    if (v && v->t.k == ML_K_MAP && !brace) return v->t.e == ML_K_LIST ? mkList(v->t.ee) : mk(v->t.e);
    if (v && v->t.k == ML_K_LIST) return mk(v->t.e);
    const char *pa[8], *pb[8];
    int na = splitTop(ia, ib, ',', pa, pb, 8);
    if (na < 1) return mk(ML_K_UNK);
    MT a0 = exprType(cx, pa[0], pb[0], depth + 1);
    if (spanIs(n0, n1, "numel") || spanIs(n0, n1, "length") || spanIs(n0, n1, "size")) return mk(ML_K_INT);
    if (spanIs(n0, n1, "mean") || spanIs(n0, n1, "sqrt") || spanIs(n0, n1, "str2double") ||
        spanIs(n0, n1, "median") || spanIs(n0, n1, "std"))
        return mk(ML_K_REAL);
    if (spanIs(n0, n1, "sum") || ((spanIs(n0, n1, "min") || spanIs(n0, n1, "max")) && na == 1))
        return a0.k == ML_K_LIST ? mk(a0.e) : a0;
    if (spanIs(n0, n1, "min") || spanIs(n0, n1, "max")) {
        MT a1 = na > 1 ? exprType(cx, pa[1], pb[1], depth + 1) : mk(ML_K_UNK);
        return mk(joinScalar(a0.k, a1.k));
    }
    if (spanIs(n0, n1, "abs") || spanIs(n0, n1, "floor") || spanIs(n0, n1, "round") || spanIs(n0, n1, "ceil") ||
        spanIs(n0, n1, "fix") || spanIs(n0, n1, "mod") || spanIs(n0, n1, "rem") || spanIs(n0, n1, "sort") ||
        spanIs(n0, n1, "unique") || spanIs(n0, n1, "fliplr"))
        return a0;
    if (spanIs(n0, n1, "num2str") || spanIs(n0, n1, "sprintf") || spanIs(n0, n1, "strtrim") ||
        spanIs(n0, n1, "upper") || spanIs(n0, n1, "lower") || spanIs(n0, n1, "strjoin") ||
        spanIs(n0, n1, "int2str") || spanIs(n0, n1, "strcat"))
        return mk(ML_K_TEXT);
    if (spanIs(n0, n1, "isKey") || spanIs(n0, n1, "isempty") || spanIs(n0, n1, "isnan") ||
        spanIs(n0, n1, "strcmp") || spanIs(n0, n1, "strcmpi") || spanIs(n0, n1, "any") || spanIs(n0, n1, "all") ||
        spanIs(n0, n1, "ismember"))
        return mk(ML_K_BOOL);
    if (spanIs(n0, n1, "strsplit") || spanIs(n0, n1, "keys")) return mkList(ML_K_TEXT);
    if (spanIs(n0, n1, "values") && a0.k == ML_K_MAP) return a0.e == ML_K_LIST ? mk(ML_K_UNK) : mkList(a0.e);
    return mk(ML_K_UNK);
}

static MT exprType(MCtx *cx, const char *a, const char *b, int depth) {
    if (pscalStackLow()) return mk(ML_K_UNK);
    trimSp(&a, &b);
    if (a >= b || depth > 10) return mk(ML_K_UNK);
    if (*a == '(' && matchClose(a, a, b) == b - 1) return exprType(cx, a + 1, b - 1, depth + 1);
    const char *at;
    int op = topOp(a, b, &at);
    if (op == 1) return mk(ML_K_BOOL);
    if (op == 2 || op == 3) {
        MT l = exprType(cx, a, at, depth + 1), r = exprType(cx, at + 1, b, depth + 1);
        if (op == 3 && *at == '/') return numeric(l.k) || numeric(r.k) ? mk(ML_K_REAL) : mk(ML_K_UNK);
        if (numeric(l.k) && numeric(r.k)) return mk(joinScalar(l.k, r.k));
        return numeric(l.k) ? l : r;
    }
    if (quoteAt(a, a) && quoteEnd(a, b) == b - 1) return mk(ML_K_TEXT);
    if (isNumLit(a, b)) {
        for (const char *c = a; c < b; c++)
            if (*c == '.' || *c == 'e' || *c == 'E') return mk(ML_K_REAL);
        return mk(ML_K_INT);
    }
    if (spanIs(a, b, "true") || spanIs(a, b, "false")) return mk(ML_K_BOOL);
    if (*a == '~') return mk(ML_K_BOOL);
    if (*a == '-') return exprType(cx, a + 1, b, depth + 1);
    if (*a == '[' && matchClose(a, a, b) == b - 1) {
        const char *pa[16], *pb[16];
        int n = splitTop(a + 1, b - 1, ',', pa, pb, 16);
        if (n < 1 || (n == 1 && pa[0] == pb[0])) return mkList(ML_K_UNK);
        MT t0 = exprType(cx, pa[0], pb[0], depth + 1);
        if (t0.k == ML_K_TEXT) return t0;
        if (t0.k == ML_K_LIST) return t0;
        if (t0.k == ML_K_UNK && n > 1) {
            MT t1 = exprType(cx, pa[n - 1], pb[n - 1], depth + 1);
            return t1.k == ML_K_UNK ? mk(ML_K_UNK) : mkList(t1.k);
        }
        return mkList(t0.k);
    }
    if (*a == '{' && matchClose(a, a, b) == b - 1) {
        const char *pa[16], *pb[16];
        int n = splitTop(a + 1, b - 1, ',', pa, pb, 16);
        if (n < 1 || (n == 1 && pa[0] == pb[0])) return mkList(ML_K_UNK);
        return mkList(exprType(cx, pa[0], pb[0], depth + 1).k);
    }
    const char *n1 = a;
    while (n1 < b && wordCh(*n1)) n1++;
    if (n1 == a) return mk(ML_K_UNK);
    if (n1 == b) {
        MVar *v = findVar(cx, a, n1);
        return v ? v->t : mk(ML_K_UNK);
    }
    if ((*n1 == '(' || *n1 == '{') && matchClose(a, n1, b) == b - 1)
        return callType(cx, a, n1, n1 + 1, b - 1, *n1 == '{', depth);
    if (*n1 == '.' && spanIs(n1, b, ".Count")) return mk(ML_K_INT);
    if (*n1 == '[' && matchClose(a, n1, b) == b - 1) {
        MVar *v = findVar(cx, a, n1);
        if (v && v->t.k == ML_K_MAP) return v->t.e == ML_K_LIST ? mkList(v->t.ee) : mk(v->t.e);
        if (v && v->t.k == ML_K_LIST) return mk(v->t.e);
    }
    return mk(ML_K_UNK);
}

/* `day ~= floor(day)`, `floor(day) ~= day`, `mod(day, 1) ~= 0`,
 * `day == round(day)`: the name it tests in *na..*nb */
static bool wholeTerm(const char *a, const char *b, const char **na, const char **nb) {
    trimSp(&a, &b);
    while (a < b && *a == '(' && matchClose(a, a, b) == b - 1) { a++; b--; trimSp(&a, &b); }
    const char *op = NULL;
    for (const char *q = a; q + 1 < b; q++)
        if ((q[0] == '~' || q[0] == '=' || q[0] == '!') && q[1] == '=') { op = q; break; }
    if (!op) return false;
    /* `!=` too: a test mended part way (a model tester's round 1262; read as
     * Real, `day` filled `frost` with `2.0` and `3.0`) */
    const char *l0 = a, *l1 = op, *r0 = op + 2, *r1 = b;
    trimSp(&l0, &l1);
    trimSp(&r0, &r1);
    for (int side = 0; side < 2; side++) {
        const char *x0 = side ? r0 : l0, *x1 = side ? r1 : l1, *y0 = side ? l0 : r0, *y1 = side ? l1 : r1;
        if (!isIdent(x0, x1)) continue;
        static const char *const kFns[] = { "floor(", "round(", "fix(", "ceil(" };
        for (int k = 0; k < 4; k++) {
            size_t fl = strlen(kFns[k]);
            if ((size_t)(y1 - y0) == fl + (size_t)(x1 - x0) + 1 && strncmp(y0, kFns[k], fl) == 0 &&
                strncmp(y0 + fl, x0, (size_t)(x1 - x0)) == 0 && y1[-1] == ')') {
                *na = x0;
                *nb = x1;
                return true;
            }
        }
    }
    /* `mod(day, 1) ~= 0` */
    if (spanIs(r0, r1, "0") && (strncmp(l0, "mod(", 4) == 0 || strncmp(l0, "rem(", 4) == 0) && l1[-1] == ')') {
        const char *pa[3], *pb[3];
        if (splitTop(l0 + 4, l1 - 1, ',', pa, pb, 3) == 2 && spanIs(pa[1], pb[1], "1") && isIdent(pa[0], pb[0])) {
            *na = pa[0];
            *nb = pb[0];
            return true;
        }
    }
    return false;
}

/* The line of the `end` (or Aether `}`) that closes the block opened on
 * `line`, counted by blocks, not indentation; 0 when none. *elseLine gets
 * the first `else` or `elseif` of that block. */
static bool opensBlock(const char *a, const char *b) {
    static const char *const kOpen[] = { "if", "for", "while", "switch", "function", "try", "parfor" };
    for (size_t k = 0; k < sizeof(kOpen) / sizeof(kOpen[0]); k++)
        if (startsWord(a, b, kOpen[k])) return true;
    return b > a && b[-1] == '{' && !(a < b && *a == '}');
}

static bool closesBlock(const char *a, const char *b) {
    return spanIs(a, b, "end") || spanIs(a, b, "}") || spanIs(a, b, "endfunction") || spanIs(a, b, "endif") ||
           spanIs(a, b, "endfor") || spanIs(a, b, "endwhile");
}

static int blockEndOf(const char *src, int line, int *elseLine) {
    int depth = 1;
    if (elseLine) *elseLine = 0;
    for (int l = line + 1;; l++) {
        MLine m = lineParts(src, l);
        if (!m.ok) return 0;
        const char *b = m.b;
        dropSemi(m.a, &b);
        if (m.a >= b) continue;
        if (closesBlock(m.a, b)) {
            if (--depth == 0) return l;
            continue;
        }
        if (depth == 1 && elseLine && !*elseLine &&
            (spanIs(m.a, b, "else") || startsWord(m.a, b, "elseif") || (*m.a == '}' && b[-1] == '{')))
            *elseLine = l;
        if (opensBlock(m.a, b)) {
            /* a one-line `if c, x = 1; end` opens and closes */
            const char *e = b;
            if (!(e - m.a > 4 && strncmp(e - 3, "end", 3) == 0 && !wordCh(e[-4]))) depth++;
        }
    }
}

/* the type a plain `NAME = RHS` gives NAME */
static MT rhsType(MCtx *cx, const char *a, const char *b, bool *parsed) {
    trimSp(&a, &b);
    *parsed = false;
    if (strncmp(a, "containers.Map", 14) == 0) {
        MT t = mk(ML_K_MAP);
        if (strstr(a, "'double'") && strstr(a, "'double'") < b) t.e = ML_K_REAL;
        else if (strstr(a, "'char'") && strstr(a, "'ValueType'") && strstr(a, "'char'") > strstr(a, "'ValueType'") &&
                 strstr(a, "'char'") < b)
            t.e = ML_K_TEXT;
        return t;
    }
    if (strncmp(a, "str2double(", 11) == 0 || strncmp(a, "str2num(", 8) == 0) {
        *parsed = true;
        return mk(ML_K_REAL);
    }
    return exprType(cx, a, b, 0);
}

/* a plain or indexed assignment in [a, b): its name, its index (or NULL) and
 * its right side */
static bool assignParts(const char *a, const char *b, const char **n0, const char **n1, const char **ia,
                        const char **ib, char *brace, const char **ra, const char **rb) {
    const char *p = a;
    while (p < b && wordCh(*p)) p++;
    if (p == a || isdigit((unsigned char)*a)) return false;
    *n0 = a;
    *n1 = p;
    *ia = *ib = NULL;
    *brace = 0;
    while (p < b && *p == ' ') p++;
    if (p < b && (*p == '(' || *p == '{')) {
        const char *c = matchClose(a, p, b);
        if (!c) return false;
        *brace = *p;
        *ia = p + 1;
        *ib = c;
        p = c + 1;
        while (p < b && *p == ' ') p++;
    }
    if (p >= b || *p != '=' || (p + 1 < b && p[1] == '=')) return false;
    *ra = p + 1;
    *rb = b;
    trimSp(ra, rb);
    return *ra < *rb;
}

static bool isEndPlusOne(const char *a, const char *b) {
    trimSp(&a, &b);
    return spanIs(a, b, "end+1") || spanIs(a, b, "end + 1");
}

static bool scanAetherStmt(MCtx *cx, const char *a, const char *b) {
    trimSp(&a, &b);
    dropSemi(a, &b);
    if (startsWord(a, b, "let")) {
        const char *p = a + 3;
        while (p < b && *p == ' ') p++;
        if (p < b && *p == '(') {
            const char *c = matchClose(a, p, b);
            if (!c) return true;
            const char *pa[3], *pb[3];
            if (splitTop(p + 1, c, ',', pa, pb, 3) != 2) return true;
            const char *r = c + 1;
            while (r < b && (*r == ' ' || *r == '=')) r++;
            bool isInt = strncmp(r, "try_parse_int(", 14) == 0, isReal = strncmp(r, "try_parse_real(", 15) == 0;
            MVar *v = (isInt || isReal) ? addVar(cx, pa[0], pb[0]) : NULL;
            if (v) {
                v->t = mk(isInt ? ML_K_INT : ML_K_REAL);
                v->parsed = true;
                if (isInt) v->whole = true;
            }
            return true;
        }
        const char *n1 = p;
        while (n1 < b && wordCh(*n1)) n1++;
        if (n1 == p) return true;
        MVar *v = addVar(cx, p, n1);
        if (!v) return true;
        const char *q = n1;
        while (q < b && *q == ' ') q++;
        if (q < b && *q == ':') {
            const char *eq = q + 1;
            int d = 0;
            for (; eq < b; eq++) {
                if (*eq == '[') d++;
                else if (*eq == ']') d--;
                else if (*eq == '=' && d == 0) break;
            }
            MT t;
            if (aetherTypeText(q + 1, eq, &t)) v->t = t;
            /* `let day: Real = str2double(parts[1]);`, mended part way (a
             * model tester's round 1261): still MATLAB's parse */
            const char *r = eq < b ? eq + 1 : b;
            while (r < b && *r == ' ') r++;
            if (strncmp(r, "str2double(", 11) == 0 || strncmp(r, "str2num(", 8) == 0) {
                v->parsed = true;
                v->t = mk(v->whole ? ML_K_INT : ML_K_REAL);
                if (!v->decl) v->decl = cx->curLine;
            }
        } else if (q < b && *q == '=') {
            const char *r = q + 1;
            while (r < b && *r == ' ') r++;
            if (strncmp(r, "str2double(", 11) == 0 || strncmp(r, "str2num(", 8) == 0) {
                v->parsed = true;
                v->t = mk(v->whole ? ML_K_INT : ML_K_REAL);
                if (!v->decl) v->decl = cx->curLine;
            } else {
                joinType(&v->t, exprType(cx, q + 1, b, 0));
            }
        }
        return true;
    }
    {
        /* `m[k] = m[k] + [v]`: a map of lists */
        const char *n1 = a;
        while (n1 < b && wordCh(*n1)) n1++;
        if (n1 > a && n1 < b && *n1 == '[') {
            const char *c = matchClose(a, n1, b), *q = c ? c + 1 : NULL;
            while (q && q < b && *q == ' ') q++;
            MVar *v = q && q < b && *q == '=' && q + 1 < b && q[1] != '=' ? findVar(cx, a, n1) : NULL;
            if (v && v->t.k == ML_K_MAP) joinMapValue(&v->t, exprType(cx, q + 1, b, 0));
            return q != NULL && q < b && *q == '=';
        }
    }
    if (startsWord(a, b, "loop")) {
        const char *p = a + 4;
        while (p < b && *p == ' ') p++;
        const char *n1 = p;
        while (n1 < b && wordCh(*n1)) n1++;
        MVar *v = n1 > p ? addVar(cx, p, n1) : NULL;
        if (!v) return true;
        const char *r = n1;
        while (r < b && *r == ' ') r++;
        if (!startsWord(r, b, "in")) return true;
        r += 2;
        while (r < b && *r == ' ') r++;
        const char *e = b;
        if (e > r && e[-1] == '{') e--;
        trimSp(&r, &e);
        if (strncmp(r, "0..length(", 10) == 0) { v->t = mk(ML_K_INT); v->zero = true; }
        else if (memchr(r, '.', (size_t)(e - r)) && strstr(r, "..") && strstr(r, "..") < e) v->t = mk(ML_K_INT);
        else {
            MT t = exprType(cx, r, e, 0);
            if (t.k == ML_K_LIST) v->t = mk(t.e);
        }
        return true;
    }
    return false;
}

static void scanProgram(MCtx *cx) {
    const char *src = cx->src;
    /* functions, and names tested for a whole number */
    for (int l = 1;; l++) {
        MLine m = lineParts(src, l);
        if (!m.ok) break;
        if (m.a >= m.b) continue;
        if (startsWord(m.a, m.b, "function")) {
            const char *p = memchr(m.a, '(', (size_t)(m.b - m.a));
            const char *e = p ? p : m.b;
            const char *n1 = e;
            while (n1 > m.a && n1[-1] == ' ') n1--;
            const char *n0 = n1;
            while (n0 > m.a && wordCh(n0[-1])) n0--;
            MVar *v = addVar(cx, n0, n1);
            if (v) v->fn = true;
        }
        const char *ta[16], *tb[16];
        int nt = splitLogic(m.a, m.b, "||", ta, tb, 16);
        for (int t = 0; t < nt; t++) {
            const char *ua[16], *ub[16];
            int nu = splitLogic(ta[t], tb[t], "&&", ua, ub, 16);
            for (int u = 0; u < nu; u++) {
                const char *x0 = ua[u], *x1 = ub[u];
                if (startsWord(x0, x1, "if") || startsWord(x0, x1, "while") || startsWord(x0, x1, "elseif")) {
                    while (x0 < x1 && wordCh(*x0)) x0++;
                }
                const char *na, *nb;
                if (wholeTerm(x0, x1, &na, &nb)) {
                    MVar *v = addVar(cx, na, nb);
                    if (v) v->whole = true;
                }
            }
        }
    }
    /* types: three passes, as one name's type can wait on another's */
    for (int pass = 0; pass < 3; pass++) {
        for (int l = 1;; l++) {
            MLine m = lineParts(src, l);
            if (!m.ok) break;
            if (m.a >= m.b) continue;
            {
                const char *sa0[8], *sb0[8];
                int ns0 = splitTop(m.a, m.b, ';', sa0, sb0, 8);
                bool aeth = false;
                cx->curLine = l;
                for (int s0 = 0; s0 < ns0; s0++) aeth |= scanAetherStmt(cx, sa0[s0], sb0[s0]);
                if (aeth) continue;
            }
            if (startsWord(m.a, m.b, "for")) {
                const char *p = m.a + 3;
                while (p < m.b && (*p == ' ' || *p == '(')) p++;
                const char *q = p;
                while (q < m.b && wordCh(*q)) q++;
                MVar *v = addVar(cx, p, q);
                if (v) {
                    v->t = mk(ML_K_INT);
                    /* `for i = 1:numel(xs)` or `1:length(xs)`, or a `1:n`
                     * whose name indexes: counted from 0 */
                    const char *r = q;
                    while (r < m.b && (*r == ' ' || *r == '=')) r++;
                    if (r < m.b && *r == '1') {
                        const char *s = r + 1;
                        while (s < m.b && *s == ' ') s++;
                        if (s < m.b && *s == ':' && memchr(s + 1, ':', (size_t)(m.b - s - 1)) == NULL) {
                            const char *t0 = s + 1;
                            while (t0 < m.b && *t0 == ' ') t0++;
                            if (strncmp(t0, "numel(", 6) == 0 || strncmp(t0, "length(", 7) == 0) v->zero = true;
                        }
                    }
                }
                continue;
            }
            const char *sa[8], *sb[8];
            int ns = splitTop(m.a, m.b, ';', sa, sb, 8);
            for (int s = 0; s < ns; s++) {
                const char *n0, *n1, *ia, *ib, *ra, *rb;
                char brace;
                if (!assignParts(sa[s], sb[s], &n0, &n1, &ia, &ib, &brace, &ra, &rb)) continue;
                MVar *v = addVar(cx, n0, n1);
                if (!v) continue;
                if (!ia) {
                    bool parsed;
                    MT t = rhsType(cx, ra, rb, &parsed);
                    if (parsed) {
                        v->parsed = true;
                        t = mk(v->whole ? ML_K_INT : ML_K_REAL);
                        if (!v->decl) v->decl = l;
                    }
                    /* `x = unique(x)` and `xs = sort(xs)` keep x's type */
                    joinType(&v->t, t);
                } else if (isEndPlusOne(ia, ib)) {
                    MT e = exprType(cx, ra, rb, 0);
                    if (v->t.k == ML_K_UNK) v->t = mkList(ML_K_UNK);
                    if (v->t.k == ML_K_LIST && e.k != ML_K_LIST && e.k != ML_K_MAP) v->t.e = joinScalar(v->t.e, e.k);
                } else if (v->t.k == ML_K_MAP) {
                    joinMapValue(&v->t, exprType(cx, ra, rb, 0));
                }
            }
        }
    }
}

/* True when NAME has a value before `line` (statement `stmt` of it) in a
 * block still open there: an earlier assignment, a `for`, a parameter or an
 * Aether `let`. */
static bool declaredBefore(MCtx *cx, const char *n0, const char *n1, int line, int stmt) {
    const char *src = cx->src;
    size_t nl = (size_t)(n1 - n0);
    const char *lsHere = lineAt(src, line);
    if (!lsHere) return false;
    /* an earlier statement on the line itself */
    if (stmt > 0) {
        MLine m = lineParts(src, line);
        const char *sa[8], *sb[8];
        int ns = splitTop(m.a, m.b, ';', sa, sb, 8);
        for (int s = 0; s < stmt && s < ns; s++) {
            const char *x0, *x1, *ia, *ib, *ra, *rb;
            char br;
            if (assignParts(sa[s], sb[s], &x0, &x1, &ia, &ib, &br, &ra, &rb) && !ia && (size_t)(x1 - x0) == nl &&
                strncmp(x0, n0, nl) == 0)
                return true;
        }
    }
    int minInd = indentOf(lsHere);
    for (int l = line - 1; l >= 1; l--) {
        const char *ls = lineAt(src, l);
        if (!ls) break;
        MLine m = lineParts(src, l);
        if (m.a >= m.b) continue;
        int ind = indentOf(ls);
        if (ind > minInd) continue; /* inside a block closed since */
        minInd = ind;
        /* `for NAME =`, `function ... NAME(...)`'s parameters, `let NAME`,
         * `let (NAME, ok)`, `loop NAME in`, in any statement of the line
         * (`let widest: Text = ""; let range: Real = -1.0;`) */
        {
            const char *xa[8], *xb[8];
            int nx = splitTop(m.a, m.b, ';', xa, xb, 8);
            bool hit = false, kw = false;
            for (int x = 0; x < nx && !hit; x++) {
                const char *a = xa[x], *b = xb[x];
                const char *p = NULL;
                if (startsWord(a, b, "for")) p = a + 3;
                else if (startsWord(a, b, "loop")) p = a + 4;
                else if (startsWord(a, b, "let")) p = a + 3;
                if (!p) continue;
                kw = true;
                while (p < b && (*p == ' ' || *p == '(')) p++;
                if ((size_t)(b - p) >= nl && strncmp(p, n0, nl) == 0 && (p + nl == b || !wordCh(p[nl]))) hit = true;
                if (startsWord(a, b, "let") && a + 4 < b && a[4] == '(') {
                    const char *c = memchr(p, ')', (size_t)(b - p));
                    for (const char *q = p; c && q + nl <= c; q++)
                        if (strncmp(q, n0, nl) == 0 && !wordCh(q[nl]) && (q == p || !wordCh(q[-1]))) hit = true;
                }
            }
            if (hit) return true;
            if (kw && nx == 1) continue;
        }
        const char *a = m.a, *b = m.b;
        if (startsWord(a, b, "function") || startsWord(a, b, "fn")) {
            const char *o = memchr(a, '(', (size_t)(b - a));
            const char *c = o ? matchClose(a, o, b) : NULL;
            for (const char *q = o; c && q + nl <= c; q++)
                if (strncmp(q, n0, nl) == 0 && !wordCh(q[nl]) && !wordCh(q[-1])) return true;
            /* `function out = f(...)`: out has no value yet */
            continue;
        }
        const char *sa[8], *sb[8];
        int ns = splitTop(a, b, ';', sa, sb, 8);
        for (int s = 0; s < ns; s++) {
            const char *x0, *x1, *ia, *ib, *ra, *rb;
            char br;
            if (assignParts(sa[s], sb[s], &x0, &x1, &ia, &ib, &br, &ra, &rb) && !ia && (size_t)(x1 - x0) == nl &&
                strncmp(x0, n0, nl) == 0)
                return true;
        }
    }
    return false;
}

/* ---- MATLAB to Aether ---- */

static bool xlExpr(MCtx *cx, MBuf *o, const char *a, const char *b);

/* a text literal [c, e] (its quotes included) as Aether's */
static void xlText(MBuf *o, const char *c, const char *e) {
    char q = *c;
    mput(o, "\"");
    for (const char *p = c + 1; p < e; p++) {
        if (*p == q && p + 1 < e && p[1] == q) { mputn(o, p, 1); p++; continue; }
        if (*p == '"') mput(o, "\\\"");
        else if (*p == '\\' && q == '\'') mput(o, "\\\\");
        else mputn(o, p, 1);
    }
    mput(o, "\"");
}

/* an operand: in parentheses when it has an operator of its own */
static bool xlOperand(MCtx *cx, MBuf *o, const char *a, const char *b) {
    trimSp(&a, &b);
    const char *at;
    bool paren = topOp(a, b, &at) != 0;
    if (paren) mput(o, "(");
    if (!xlExpr(cx, o, a, b)) return false;
    if (paren) mput(o, ")");
    return true;
}

/* a told `!xOk` whose `x = str2double(t)` line is still MATLAB: that line
 * is told too, or `xOk` is a name the program never makes (a model
 * tester's round 1262: line 23's `if isnan(temp)` came first, line 18's
 * `let temp: Real = str2double(parts[2]);` unmended above it) */
static void needDecl(MCtx *cx, MVar *p) {
    if (cx->nt.need || p->decl <= 0) return;
    MLine m = lineParts(cx->src, p->decl);
    if (!m.ok) return;
    cx->nt.need = p->decl;
    snprintf(cx->nt.needName, sizeof(cx->nt.needName), "%s", p->name);
}

/* the program indexes `name` MATLAB's way somewhere (`name{` or `name(`)
 * and never as `name[0]` */
static bool countKept(const char *src, const char *n0, const char *n1, char *br) {
    size_t L = (size_t)(n1 - n0);
    bool ml = false;
    for (const char *q = src; *q; q++) {
        if (strncmp(q, n0, L) != 0 || (q > src && wordCh(q[-1])) || wordCh(q[L])) continue;
        const char *r = q + L;
        if (*r == '[') {
            const char *z = r + 1;
            while (*z == ' ') z++;
            if (*z == '0') {
                const char *y = z + 1;
                while (*y == ' ') y++;
                if (*y == ']') return false;
            }
        }
        if (*r == '{' || *r == '(') {
            if (!ml || *r == '{') *br = *r;
            ml = true;
        }
        q += L - 1;
    }
    return ml;
}

static bool xlIndex(MCtx *cx, MBuf *o, const char *n0, const char *n1, char br, const char *a, const char *b) {
    trimSp(&a, &b);
    if (a >= b || memchr(a, ',', (size_t)(b - a)) || memchr(a, ':', (size_t)(b - a))) return false;
    mputn(o, n0, (size_t)(n1 - n0));
    mput(o, "[");
    if (startsWord(a, b, "end")) {
        mputf(o, "length(%.*s) - 1", (int)(n1 - n0), n0);
        const char *r = a + 3;
        trimSp(&r, &b);
        if (r < b) {
            mput(o, " ");
            if (!xlExpr(cx, o, r, b)) return false;
        }
    } else if (isIntLit(a, b) && *a != '-') {
        long v = strtol(a, NULL, 10);
        if (v < 1) return false;
        mputf(o, "%ld", v - 1);
        if (!cx->nt.idx[0])
            snprintf(cx->nt.idx, sizeof(cx->nt.idx), " MATLAB counts from 1, so `%.*s%c%ld%c` is `%.*s[%ld]`.",
                     (int)(n1 - n0), n0, br, v, br == '{' ? '}' : ')', (int)(n1 - n0), n0, v - 1);
    } else {
        MVar *v = isIdent(a, b) ? findVar(cx, a, b) : NULL;
        if (v && v->zero) {
            mputn(o, a, (size_t)(b - a));
        } else {
            if (!xlOperand(cx, o, a, b)) return false;
            mput(o, " - 1");
        }
    }
    mput(o, "]");
    return true;
}

/* `[a, b]`: a list, a list and more (`[xs(k), v]` is `xs[k] + [v]`), or
 * texts joined */
static bool xlBracket(MCtx *cx, MBuf *o, const char *a, const char *b) {
    const char *pa[24], *pb[24];
    int n = splitTop(a, b, ',', pa, pb, 24);
    if (n < 0) return false;
    if (n == 1 && pa[0] == pb[0]) { mput(o, "[]"); return true; }
    for (int i = 0; i < n; i++) {
        /* `[1 2 3]`: MATLAB's space-separated row */
        int d = 0;
        for (const char *q = pa[i]; q < pb[i]; q++) {
            if (quoteAt(pa[i], q)) { const char *e = quoteEnd(q, pb[i]); if (!e) return false; q = e; continue; }
            if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') d--;
            else if (*q == ' ' && d == 0) {
                const char *x = q, *y = q;
                while (x > pa[i] && x[-1] == ' ') x--;
                while (y < pb[i] && *y == ' ') y++;
                if (x > pa[i] && y < pb[i] && (wordCh(x[-1]) || x[-1] == ')' || x[-1] == '\'') &&
                    (wordCh(*y) || *y == '(' || *y == '\'' || *y == '"'))
                    return false;
            }
        }
    }
    MT t0 = exprType(cx, pa[0], pb[0], 0);
    /* `['a: ', s]` joins texts; `["a", "b"]` and `[a, b]` are a list (an
     * Aether line mended part way keeps its list) */
    bool single = false;
    for (int i = 0; i < n; i++)
        if (*pa[i] == '\'' && quoteEnd(pa[i], pb[i]) == pb[i] - 1) single = true;
    if (t0.k == ML_K_TEXT && single) {
        for (int i = 0; i < n; i++) {
            if (exprType(cx, pa[i], pb[i], 0).k != ML_K_TEXT) return false;
            if (i) mput(o, " + ");
            if (!xlExpr(cx, o, pa[i], pb[i])) return false;
        }
        return true;
    }
    if (t0.k == ML_K_LIST && n > 1) {
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, " + [");
        for (int i = 1; i < n; i++) {
            if (i > 1) mput(o, ", ");
            if (!xlExpr(cx, o, pa[i], pb[i])) return false;
        }
        mput(o, "]");
        return true;
    }
    mput(o, "[");
    for (int i = 0; i < n; i++) {
        if (i) mput(o, ", ");
        if (!xlExpr(cx, o, pa[i], pb[i])) return false;
    }
    mput(o, "]");
    return true;
}

static bool xlCall(MCtx *cx, MBuf *o, const char *n0, const char *n1, char br, const char *ia, const char *ib) {
    MVar *v = findVar(cx, n0, n1);
    if (v && v->t.k == ML_K_MAP && br == '(') {
        mputn(o, n0, (size_t)(n1 - n0));
        mput(o, "[");
        if (!xlExpr(cx, o, ia, ib)) return false;
        mput(o, "]");
        return true;
    }
    if (v && v->t.k == ML_K_LIST) return xlIndex(cx, o, n0, n1, br, ia, ib);
    if (br == '{') return false;
    const char *pa[8], *pb[8];
    int na = splitTop(ia, ib, ',', pa, pb, 8);
    if (na < 0) return false;
    if (na == 1 && pa[0] == pb[0]) na = 0;
#define FN(w) spanIs(n0, n1, w)
    if ((FN("numel") || FN("length")) && na == 1) {
        mput(o, "length(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ")");
        return true;
    }
    if (FN("isempty") && na == 1) {
        mput(o, "length(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ") == 0");
        return true;
    }
    if (FN("isKey") && na == 2) {
        mput(o, "has(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ", ");
        if (!xlExpr(cx, o, pa[1], pb[1])) return false;
        mput(o, ")");
        return true;
    }
    if (FN("isnan") && na == 1) {
        MVar *p = isIdent(pa[0], pb[0]) ? findVar(cx, pa[0], pb[0]) : NULL;
        if (!p || !p->parsed) return false;
        needDecl(cx, p);
        mputf(o, "!%sOk", p->name);
        return true;
    }
    if ((FN("strcmp") || FN("strcmpi")) && na == 2) {
        bool neg = lastCh(o) == '!';
        if (neg) mput(o, "(");
        if (FN("strcmpi")) mput(o, "lower(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, FN("strcmpi") ? ") == lower(" : " == ");
        if (!xlExpr(cx, o, pa[1], pb[1])) return false;
        if (FN("strcmpi")) mput(o, ")");
        if (neg) mput(o, ")");
        return true;
    }
    if ((FN("mod") || FN("rem")) && na == 2) {
        if (!xlOperand(cx, o, pa[0], pb[0])) return false;
        mput(o, " % ");
        return xlOperand(cx, o, pa[1], pb[1]);
    }
    if (FN("mean") && na == 1) {
        MT t = exprType(cx, pa[0], pb[0], 0);
        if (t.k != ML_K_LIST || !numeric(t.e)) return false;
        mput(o, "sum(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, t.e == ML_K_INT ? ") * 1.0 / length(" : ") / length(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ")");
        return true;
    }
    if ((FN("min") || FN("max")) && na == 1) {
        mput(o, FN("min") ? "min_of(" : "max_of(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ")");
        return true;
    }
    if ((FN("num2str") || FN("int2str")) && na == 1) {
        MT t = exprType(cx, pa[0], pb[0], 0);
        if (t.k == ML_K_INT || FN("int2str")) mput(o, "int_to_text(");
        else if (t.k == ML_K_REAL) mput(o, "real_to_text(");
        else return false;
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ")");
        return true;
    }
    if (FN("sort") && (na == 1 || na == 2)) {
        bool desc = na == 2 && (spanIs(pa[1], pb[1], "'descend'") || spanIs(pa[1], pb[1], "\"descend\""));
        if (na == 2 && !desc) return false;
        mput(o, desc ? "sorted_desc(" : "sorted(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ")");
        return true;
    }
    if (FN("unique") && na == 1) {
        mput(o, "sorted(unique(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, "))");
        if (!cx->nt.uniq[0])
            snprintf(cx->nt.uniq, sizeof(cx->nt.uniq), " MATLAB's `unique` sorts as well; Aether's keeps each "
                     "value where it first comes, so it is `sorted(unique(%.*s))`.", (int)(pb[0] - pa[0]), pa[0]);
        return true;
    }
    if (FN("strsplit") && (na == 1 || na == 2)) {
        mput(o, "split(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ", ");
        if (na == 2) {
            if (!xlExpr(cx, o, pa[1], pb[1])) return false;
        } else {
            mput(o, "\" \"");
        }
        mput(o, ")");
        return true;
    }
    if (FN("strjoin") && na == 2) {
        MT t = exprType(cx, pa[0], pb[0], 0);
        if (t.k != ML_K_LIST || t.e != ML_K_TEXT) return false;
        mput(o, "join(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ", ");
        if (!xlExpr(cx, o, pa[1], pb[1])) return false;
        mput(o, ")");
        return true;
    }
    if (FN("strtrim") && na == 1) {
        mput(o, "trim(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, ")");
        return true;
    }
    static const char *const kSame[] = { "abs", "sqrt", "floor", "round", "ceil", "min", "max", "sum",
                                         "keys", "values", "upper", "lower" };
    bool same = false;
    for (size_t k = 0; k < sizeof(kSame) / sizeof(kSame[0]); k++)
        if (FN(kSame[k])) same = true;
    if (!same && !(v && v->fn)) return false;
#undef FN
    mputn(o, n0, (size_t)(n1 - n0));
    mput(o, "(");
    for (int i = 0; i < na; i++) {
        if (i) mput(o, ", ");
        if (!xlExpr(cx, o, pa[i], pb[i])) return false;
    }
    mput(o, ")");
    return true;
}

static bool xlExpr(MCtx *cx, MBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trimSp(&a, &b);
    if (a >= b) return false;
    for (const char *c = a; c < b;) {
        char ch = *c;
        if (quoteAt(a, c)) {
            const char *e = quoteEnd(c, b);
            if (!e) return false;
            xlText(o, c, e);
            c = e + 1;
            continue;
        }
        if (ch == '\'') return false; /* a transpose */
        if (ch == '~' && c + 1 < b && c[1] == '=') { mput(o, "!="); c += 2; continue; }
        if (ch == '~') {
            const char *d = c + 1;
            while (d < b && *d == ' ') d++;
            if (strncmp(d, "isempty(", 8) == 0) {
                const char *e = matchClose(a, d + 7, b);
                if (!e) return false;
                mput(o, "length(");
                if (!xlExpr(cx, o, d + 8, e)) return false;
                mput(o, ") > 0");
                c = e + 1;
                continue;
            }
            if (strncmp(d, "isnan(", 6) == 0) {
                const char *e = matchClose(a, d + 5, b);
                MVar *p = e ? findVar(cx, d + 6, e) : NULL;
                if (!p || !p->parsed) return false;
                needDecl(cx, p);
                mputf(o, "%sOk", p->name);
                c = e + 1;
                continue;
            }
            mput(o, "!");
            c++;
            continue;
        }
        if (ch == '&' || ch == '|') {
            mput(o, ch == '&' ? "&&" : "||");
            c += (c + 1 < b && c[1] == ch) ? 2 : 1;
            continue;
        }
        if (ch == '.' && c + 1 < b && (c[1] == '*' || c[1] == '/')) { mputn(o, c + 1, 1); c += 2; continue; }
        if (ch == '^' || ch == '@' || ch == '\\' || (ch == '.' && c + 1 < b && c[1] == '^')) return false;
        if (ch == '[') {
            const char *e = matchClose(a, c, b);
            if (!e || !xlBracket(cx, o, c + 1, e)) return false;
            c = e + 1;
            continue;
        }
        if (ch == '{') {
            const char *e = matchClose(a, c, b);
            if (!e) return false;
            const char *pa[24], *pb[24];
            int n = splitTop(c + 1, e, ',', pa, pb, 24);
            if (n < 0) return false;
            mput(o, "[");
            for (int i = 0; i < n && !(n == 1 && pa[0] == pb[0]); i++) {
                if (i) mput(o, ", ");
                if (!xlExpr(cx, o, pa[i], pb[i])) return false;
            }
            mput(o, "]");
            c = e + 1;
            continue;
        }
        if (wordCh(ch) && (c == a || !wordCh(c[-1]))) {
            if (isdigit((unsigned char)ch)) {
                const char *d = c;
                while (d < b && (isdigit((unsigned char)*d) || *d == '.' ||
                                 ((*d == 'e' || *d == 'E') && d + 1 < b &&
                                  (isdigit((unsigned char)d[1]) || d[1] == '-' || d[1] == '+')))) {
                    if ((*d == 'e' || *d == 'E') && (d[1] == '-' || d[1] == '+')) d++;
                    d++;
                }
                mputn(o, c, (size_t)(d - c));
                c = d;
                continue;
            }
            const char *n1 = c;
            while (n1 < b && wordCh(*n1)) n1++;
            if (spanIs(c, n1, "end")) return false;
            if (n1 < b && *n1 == '.' && n1 + 6 <= b && strncmp(n1, ".Count", 6) == 0 &&
                (n1 + 6 == b || !wordCh(n1[6]))) {
                MVar *m = findVar(cx, c, n1);
                if (!m || m->t.k != ML_K_MAP) return false;
                mputf(o, "length(keys(%s))", m->name);
                c = n1 + 6;
                continue;
            }
            if (n1 < b && (*n1 == '(' || *n1 == '{')) {
                const char *e = matchClose(a, n1, b);
                if (!e || !xlCall(cx, o, c, n1, *n1, n1 + 1, e)) return false;
                c = e + 1;
                continue;
            }
            if (n1 < b && *n1 == '[') {
                /* `parts[1]` where the program still writes `parts{2}`
                 * and never `parts[0]`: MATLAB's count from 1 kept in
                 * Aether's brackets (a model tester's round 1260) */
                const char *e = matchClose(a, n1, b);
                if (!e) return false;
                const char *ia = n1 + 1, *ib = e;
                trimSp(&ia, &ib);
                char br = 0;
                MVar *lv = findVar(cx, c, n1);
                if (lv && lv->t.k == ML_K_LIST && ia < ib && isIntLit(ia, ib) && *ia != '-' &&
                    countKept(cx->src, c, n1, &br)) {
                    long v = strtol(ia, NULL, 10);
                    if (v >= 1) {
                        mputf(o, "%.*s[%ld]", (int)(n1 - c), c, v - 1);
                        if (!cx->nt.kept[0])
                            snprintf(cx->nt.kept, sizeof(cx->nt.kept),
                                     " `%.*s[%ld]` still counts from 1, as MATLAB's `%.*s%c%ld%c` does: Aether's "
                                     "first item is `%.*s[0]`.", (int)(n1 - c), c, v, (int)(n1 - c), c, br, v,
                                     br == '{' ? '}' : ')', (int)(n1 - c), c);
                        c = e + 1;
                        continue;
                    }
                }
                mputn(o, c, (size_t)(n1 - c));
                mput(o, "[");
                if (!xlExpr(cx, o, n1 + 1, e)) return false;
                mput(o, "]");
                c = e + 1;
                continue;
            }
            mputn(o, c, (size_t)(n1 - c));
            c = n1;
            continue;
        }
        mputn(o, c, 1);
        c++;
    }
    return o->ok;
}

/* a condition, a whole-number test on a name read with `try_parse_int`
 * left out */
static bool xlCond(MCtx *cx, MBuf *o, const char *a, const char *b) {
    trimSp(&a, &b);
    while (a < b && *a == '(' && matchClose(a, a, b) == b - 1) { a++; b--; trimSp(&a, &b); }
    const char *ta[16], *tb[16];
    int nt = splitLogic(a, b, "||", ta, tb, 16);
    if (nt < 1) return false;
    int shown = 0;
    for (int t = 0; t < nt; t++) {
        const char *na, *nb;
        if (wholeTerm(ta[t], tb[t], &na, &nb)) {
            MVar *v = findVar(cx, na, nb);
            if (v && v->parsed && v->whole) continue;
        }
        if (shown++) mput(o, " || ");
        if (!xlExpr(cx, o, ta[t], tb[t])) return false;
    }
    return shown > 0 && o->ok;
}

/* `fprintf('%s: %.1f\n', s, x)` as `fx { println(s, ": ", format_float(x, 1)); }`;
 * a `strjoin(arrayfun(@num2str, xs, ...), sep)` argument puts a loop before it */
static const char *freeName(MCtx *cx) {
    static const char *const kNames[] = { "n", "v", "x", "e", "t", "w" };
    for (size_t k = 0; k < sizeof(kNames) / sizeof(kNames[0]); k++) {
        if (findVar(cx, kNames[k], kNames[k] + strlen(kNames[k]))) continue;
        return kNames[k];
    }
    return NULL;
}

static bool xlNumJoin(MCtx *cx, MBuf *pre, MBuf *o, const char *a, const char *b) {
    /* strjoin(arrayfun(@num2str, xs, 'UniformOutput', false), sep) */
    if (strncmp(a, "strjoin(", 8) != 0 || b[-1] != ')') return false;
    const char *pa[3], *pb[3];
    if (splitTop(a + 8, b - 1, ',', pa, pb, 3) != 2) return false;
    const char *qa[5], *qb[5];
    const char *x0 = NULL, *x1 = NULL;
    if (strncmp(pa[0], "arrayfun(", 9) == 0 && pb[0][-1] == ')') {
        int nq = splitTop(pa[0] + 9, pb[0] - 1, ',', qa, qb, 5);
        if (nq < 2 || !(spanIs(qa[0], qb[0], "@num2str") || spanIs(qa[0], qb[0], "@int2str"))) return false;
        x0 = qa[1];
        x1 = qb[1];
    } else if (strncmp(pa[0], "cellfun(", 8) == 0 && pb[0][-1] == ')') {
        int nq = splitTop(pa[0] + 8, pb[0] - 1, ',', qa, qb, 5);
        if (nq < 2 || !spanIs(qa[0], qb[0], "@num2str") || strncmp(qa[1], "num2cell(", 9) != 0) return false;
        x0 = qa[1] + 9;
        x1 = qb[1] - 1;
    } else {
        return false;
    }
    if (!isIdent(x0, x1)) return false;
    MVar *v = findVar(cx, x0, x1);
    if (!v || v->t.k != ML_K_LIST || !numeric(v->t.e)) return false;
    const char *e = freeName(cx);
    if (!e) return false;
    mputf(pre, "let %sTexts: Text[] = []; loop %s in %s { %sTexts = %sTexts + [%s(%s)]; } ", v->name, e, v->name,
          v->name, v->name, v->t.e == ML_K_INT ? "int_to_text" : "real_to_text", e);
    mputf(o, "join(%sTexts, ", v->name);
    if (!xlExpr(cx, o, pa[1], pb[1])) return false;
    mput(o, ")");
    return true;
}

static bool xlPrint(MCtx *cx, MBuf *o, const char *a, const char *b) {
    const char *n1 = a;
    while (n1 < b && wordCh(*n1)) n1++;
    if (n1 >= b || *n1 != '(' || matchClose(a, n1, b) != b - 1) return false;
    const char *pa[16], *pb[16];
    int na = splitTop(n1 + 1, b - 1, ',', pa, pb, 16);
    if (na < 1) return false;
    if (spanIs(a, n1, "disp")) {
        if (na != 1) return false;
        mput(o, "fx { println(");
        if (!xlExpr(cx, o, pa[0], pb[0])) return false;
        mput(o, "); }");
        return true;
    }
    if (!spanIs(a, n1, "fprintf") && !spanIs(a, n1, "printf")) return false;
    int f = 0;
    if (isIntLit(pa[0], pb[0])) f = 1; /* fprintf(1, ...) */
    if (f >= na) return false;
    const char *fa = pa[f], *fb = pb[f];
    if (!quoteAt(fa, fa) || quoteEnd(fa, fb) != fb - 1) return false;
    char q = *fa;
    char preS[600] = "", bodyS[1200] = "";
    MBuf pre = { preS, sizeof(preS), 0, true }, body = { bodyS, sizeof(bodyS), 0, true };
    char lit[400];
    size_t lu = 0;
    int arg = f + 1, pieces = 0;
    bool newline = false;
    for (const char *c = fa + 1; c < fb - 1; c++) {
        if (*c == q && c + 1 < fb - 1 && c[1] == q) { if (lu + 2 < sizeof(lit)) lit[lu++] = q; c++; continue; }
        if (*c == '\\' && c + 1 < fb - 1) {
            char n = c[1];
            if (n == 'n') {
                if (c + 2 != fb - 1) return false; /* only a last `\n` */
                newline = true;
                c++;
                continue;
            }
            if (n == 't' || n == '\\') {
                if (lu + 3 < sizeof(lit)) { lit[lu++] = '\\'; lit[lu++] = n; }
                c++;
                continue;
            }
            return false;
        }
        if (*c == '%' && c + 1 < fb - 1 && c[1] == '%') { if (lu + 2 < sizeof(lit)) lit[lu++] = '%'; c++; continue; }
        if (*c == '%') {
            const char *d = c + 1;
            int prec = -1;
            if (d < fb && (isdigit((unsigned char)*d) || *d == '-')) return false; /* a width */
            if (d < fb && *d == '.') {
                d++;
                prec = hintNumber(&d, fb);
            }
            if (d >= fb - 1 || !strchr("sdifc", *d) || arg >= na) return false;
            if (lu) {
                lit[lu] = '\0';
                if (pieces++) mput(&body, ", ");
                mputf(&body, "\"%s\"", lit);
                lu = 0;
            }
            if (pieces++) mput(&body, ", ");
            MT t = exprType(cx, pa[arg], pb[arg], 0);
            if (*d == 'f') {
                mput(&body, "format_float(");
                if (!xlExpr(cx, &body, pa[arg], pb[arg])) return false;
                if (t.k == ML_K_INT) mput(&body, " * 1.0");
                mputf(&body, ", %d)", prec < 0 ? 6 : prec);
            } else if ((*d == 'd' || *d == 'i') && t.k == ML_K_REAL) {
                mput(&body, "format_float(");
                if (!xlExpr(cx, &body, pa[arg], pb[arg])) return false;
                mput(&body, ", 0)");
            } else {
                if (!xlNumJoin(cx, &pre, &body, pa[arg], pb[arg]) && !xlExpr(cx, &body, pa[arg], pb[arg]))
                    return false;
            }
            arg++;
            c = d;
            continue;
        }
        if (*c == '"') { if (lu + 3 < sizeof(lit)) { lit[lu++] = '\\'; lit[lu++] = '"'; } continue; }
        if (lu + 2 < sizeof(lit)) lit[lu++] = *c;
    }
    if (arg != na) return false;
    if (lu) {
        lit[lu] = '\0';
        if (pieces++) mput(&body, ", ");
        mputf(&body, "\"%s\"", lit);
    }
    if (!pieces || !pre.ok || !body.ok) return false;
    mput(o, preS);
    mputf(o, "fx { %s(%s); }", newline ? "println" : "print", bodyS);
    return true;
}

enum { MK_PLAIN, MK_OPEN, MK_END, MK_ELSE, MK_FUNC };

static void parseNote(MCtx *cx, MVar *v, int line) {
    if (cx->nt.parse[0]) return;
    /* the line that tests it */
    const char *src = cx->src;
    for (int l = line + 1; l < line + 12; l++) {
        MLine m = lineParts(src, l);
        if (!m.ok) break;
        char pat[60];
        snprintf(pat, sizeof(pat), "isnan(%s)", v->name);
        const char *p = m.a < m.b ? strstr(m.a, pat) : NULL;
        if (!p || p >= m.b) continue;
        const char *ca = m.a, *cb = m.b;
        if (startsWord(ca, cb, "if") || startsWord(ca, cb, "elseif") || startsWord(ca, cb, "while")) {
            while (ca < cb && wordCh(*ca)) ca++;
            trimSp(&ca, &cb);
        }
        if (v->whole) {
            /* the test's own whole-number terms, as written */
            const char *ta[16], *tb[16];
            int nt = splitLogic(ca, cb, "||", ta, tb, 16);
            char told[200] = "";
            size_t tu = 0;
            int nTold = 0;
            for (int t = 0; t < nt && tu < sizeof(told); t++) {
                const char *na, *nb;
                bool w = wholeTerm(ta[t], tb[t], &na, &nb) && (size_t)(nb - na) == strlen(v->name) &&
                         strncmp(na, v->name, (size_t)(nb - na)) == 0;
                if (!w && !(spanIs(ta[t], tb[t], pat))) continue;
                tu += (size_t)snprintf(told + tu, sizeof(told) - tu, "%s%.*s", nTold++ ? " || " : "",
                                       (int)(tb[t] - ta[t]), ta[t]);
            }
            snprintf(cx->nt.parse, sizeof(cx->nt.parse), " `try_parse_int` fails on a text that is not a whole "
                     "number, `3.5` as well as `x`, so line %d's `%s` is `!%sOk`.", l, told, v->name);
        } else {
            snprintf(cx->nt.parse, sizeof(cx->nt.parse), " Line %d's `isnan(%s)` is `!%sOk`.", l, v->name, v->name);
        }
        return;
    }
}

/* One statement [a, b) of line `line` (its `stmt`th), as Aether writes it. */
static bool xlStmt(MCtx *cx, MBuf *o, const char *a, const char *b, int line, int stmt, int *kind) {
    trimSp(&a, &b);
    dropSemi(a, &b);
    *kind = MK_PLAIN;
    if (a >= b) return false;
    if (closesBlock(a, b) && !spanIs(a, b, "}")) { mput(o, "}"); *kind = MK_END; return true; }
    if (spanIs(a, b, "else")) { mput(o, "} else {"); *kind = MK_ELSE; return true; }
    if (startsWord(a, b, "elseif")) {
        mput(o, "} else if ");
        if (!xlCond(cx, o, a + 6, b)) return false;
        mput(o, " {");
        *kind = MK_ELSE;
        return true;
    }
    /* a line mended part way: `if numel(parts) ~= 3 {` (a model tester's
     * round 1258), `loop i in 1..numel(xs) + 1 {`, `let p: Text[] = strsplit(s, ',');` */
    if (b - a > 2 && b[-1] == '{' && (startsWord(a, b, "if") || startsWord(a, b, "while"))) {
        b--;
        trimSp(&a, &b);
    }
    if (startsWord(a, b, "loop") && b[-1] == '{') {
        const char *p = a + 4, *e = b - 1;
        trimSp(&p, &e);
        const char *v1 = p;
        while (v1 < e && wordCh(*v1)) v1++;
        const char *r = v1;
        while (r < e && *r == ' ') r++;
        if (v1 == p || !startsWord(r, e, "in")) return false;
        r += 2;
        trimSp(&r, &e);
        /* `1..numel(xs) + 1`: counted from 0 */
        const char *dd = strstr(r, "..");
        if (dd && dd < e && spanIs(r, dd, "1")) {
            const char *x0 = dd + 2;
            while (x0 < e && *x0 == ' ') x0++;
            const char *fnEnd = x0;
            while (fnEnd < e && wordCh(*fnEnd)) fnEnd++;
            if ((spanIs(x0, fnEnd, "numel") || spanIs(x0, fnEnd, "length")) && fnEnd < e && *fnEnd == '(') {
                const char *c = matchClose(a, fnEnd, e), *t = c ? c + 1 : NULL;
                while (t && t < e && *t == ' ') t++;
                if (c && t && (t == e || (e - t >= 3 && t[0] == '+' && spanIs(t + 1 + (t[1] == ' '), e, "1")))) {
                    mputf(o, "loop %.*s in 0..length(", (int)(v1 - p), p);
                    if (!xlExpr(cx, o, fnEnd + 1, c)) return false;
                    mput(o, ") {");
                    if (!cx->nt.loop[0])
                        snprintf(cx->nt.loop, sizeof(cx->nt.loop), " Aether counts from 0: `%.*s` runs from 0 to "
                                 "`length(%.*s) - 1`, and `%.*s[%.*s]` is its item.", (int)(v1 - p), p,
                                 (int)(c - fnEnd - 1), fnEnd + 1, (int)(c - fnEnd - 1), fnEnd + 1, (int)(v1 - p), p);
                    *kind = MK_OPEN;
                    return true;
                }
            }
        }
        mputf(o, "loop %.*s in ", (int)(v1 - p), p);
        if (!xlExpr(cx, o, r, e)) return false;
        mput(o, " {");
        *kind = MK_OPEN;
        return true;
    }
    if (startsWord(a, b, "let")) {
        /* `let NAME: T = RHS` with MATLAB in RHS */
        const char *eq = NULL;
        int d = 0;
        for (const char *q = a; q < b; q++) {
            if (*q == '[' || *q == '(') d++;
            else if (*q == ']' || *q == ')') d--;
            else if (*q == '=' && d == 0 && q + 1 < b && q[1] != '=') { eq = q; break; }
        }
        if (!eq) return false;
        /* `let m: Map[Text, Real] = {};` is Aether's map, not a cell */
        const char *r0 = eq + 1;
        while (r0 < b && *r0 == ' ') r0++;
        if (r0 < b && *r0 == '{') return false;
        /* `let day: Real = str2double(parts[1]);` (round 1261) */
        {
            const char *n0 = a + 3;
            while (n0 < eq && *n0 == ' ') n0++;
            const char *n1 = n0;
            while (n1 < eq && wordCh(*n1)) n1++;
            MVar *pv = n1 > n0 ? findVar(cx, n0, n1) : NULL;
            bool s2d = strncmp(r0, "str2double(", 11) == 0, s2n = strncmp(r0, "str2num(", 8) == 0;
            if (pv && (s2d || s2n) && b[-1] == ')') {
                const char *ia = r0 + (s2d ? 11 : 8);
                mputf(o, "let (%s, %sOk) = %s(", pv->name, pv->name, pv->whole ? "try_parse_int" : "try_parse_real");
                if (!xlExpr(cx, o, ia, b - 1)) return false;
                mput(o, ");");
                parseNote(cx, pv, line);
                return true;
            }
        }
        mputn(o, a, (size_t)(eq + 1 - a));
        mput(o, " ");
        if (!xlExpr(cx, o, eq + 1, b)) return false;
        mput(o, ";");
        return true;
    }
    if (startsWord(a, b, "if") || startsWord(a, b, "while")) {
        bool w = startsWord(a, b, "while");
        const char *c = a + (w ? 5 : 2);
        const char *x = c, *y = b, *ca[1], *cb[1];
        trimSp(&x, &y);
        if (splitTop(x, y, ',', ca, cb, 1) != 1) return false;
        mput(o, w ? "while " : "if ");
        if (!xlCond(cx, o, c, b)) return false;
        mput(o, " {");
        *kind = MK_OPEN;
        return true;
    }
    if (startsWord(a, b, "for") || startsWord(a, b, "parfor")) {
        const char *p = a + (*a == 'p' ? 6 : 3);
        while (p < b && *p == ' ') p++;
        bool paren = p < b && *p == '(';
        if (paren) {
            if (b[-1] != ')') return false;
            p++;
            b--;
        }
        const char *v0 = p, *v1 = p;
        while (v1 < b && wordCh(*v1)) v1++;
        const char *eq = v1;
        while (eq < b && *eq == ' ') eq++;
        if (v1 == v0 || eq >= b || *eq != '=') return false;
        const char *r0 = eq + 1, *r1 = b;
        trimSp(&r0, &r1);
        const char *pa[4], *pb[4];
        int np = splitTop(r0, r1, ':', pa, pb, 4);
        MVar *v = findVar(cx, v0, v1);
        if (np == 2 && v && v->zero && spanIs(pa[0], pb[0], "1") &&
            (strncmp(pa[1], "numel(", 6) == 0 || strncmp(pa[1], "length(", 7) == 0) && pb[1][-1] == ')') {
            const char *x0 = strchr(pa[1], '(') + 1, *x1 = pb[1] - 1;
            mputf(o, "loop %.*s in 0..length(", (int)(v1 - v0), v0);
            if (!xlExpr(cx, o, x0, x1)) return false;
            mput(o, ") {");
            if (!cx->nt.loop[0])
            snprintf(cx->nt.loop, sizeof(cx->nt.loop), " Aether counts from 0: `%.*s` runs from 0 to "
                     "`length(%.*s) - 1`, and `%.*s{%.*s}` is `%.*s[%.*s]`.", (int)(v1 - v0), v0, (int)(x1 - x0), x0,
                     (int)(x1 - x0), x0, (int)(v1 - v0), v0, (int)(x1 - x0), x0, (int)(v1 - v0), v0);
            /* the program's own bracket for it */
            char pat[80];
            snprintf(pat, sizeof(pat), "%.*s(%.*s)", (int)(x1 - x0), x0, (int)(v1 - v0), v0);
            if (strstr(cx->src, pat)) {
                char *br = strstr(cx->nt.loop, "{");
                char *br2 = br ? strchr(br, '}') : NULL;
                if (br && br2) { *br = '('; *br2 = ')'; }
            }
        } else if (np == 2) {
            mputf(o, "loop %.*s in ", (int)(v1 - v0), v0);
            if (!xlExpr(cx, o, pa[0], pb[0])) return false;
            mput(o, "..");
            if (isIntLit(pa[1], pb[1]) && *pa[1] != '-') {
                mputf(o, "%ld", hintPlus(strtol(pa[1], NULL, 10), 1));
            } else {
                if (!xlOperand(cx, o, pa[1], pb[1])) return false;
                mput(o, " + 1");
            }
            mput(o, " {");
        } else if (np == 3 && isIntLit(pa[1], pb[1])) {
            long s = strtol(pa[1], NULL, 10);
            if (s == 0) return false;
            mputf(o, "loop %.*s in ", (int)(v1 - v0), v0);
            if (!xlExpr(cx, o, pa[0], pb[0])) return false;
            mput(o, "..");
            if (!xlOperand(cx, o, pa[2], pb[2])) return false;
            mputf(o, " %s 1 step %ld {", s > 0 ? "+" : "-", s);
        } else if (np == 1) {
            MT t = exprType(cx, r0, r1, 0);
            if (t.k != ML_K_LIST || !numeric(t.e)) return false;
            mputf(o, "loop %.*s in ", (int)(v1 - v0), v0);
            if (!xlExpr(cx, o, r0, r1)) return false;
            mput(o, " {");
        } else {
            return false;
        }
        *kind = MK_OPEN;
        return true;
    }
    if (startsWord(a, b, "function")) {
        const char *p = a + 8, *e = b;
        trimSp(&p, &e);
        const char *outA = NULL, *outB = NULL;
        const char *eq = NULL;
        for (const char *q = p; q < e; q++) {
            if (*q == '(') break;
            if (*q == '=') { eq = q; break; }
        }
        if (eq) {
            outA = p;
            outB = eq;
            trimSp(&outA, &outB);
            if (!isIdent(outA, outB)) return false; /* `[a, b] = f(x)` */
            p = eq + 1;
            trimSp(&p, &e);
        }
        const char *n1 = p;
        while (n1 < e && wordCh(*n1)) n1++;
        if (n1 == p) return false;
        const char *pa[12], *pb[12];
        int np = 0;
        if (n1 < e) {
            if (*n1 != '(' || matchClose(a, n1, e) != e - 1) return false;
            np = splitTop(n1 + 1, e - 1, ',', pa, pb, 12);
            if (np < 0) return false;
            if (np == 1 && pa[0] == pb[0]) np = 0;
        }
        mputf(o, "fn %.*s(", (int)(n1 - p), p);
        for (int i = 0; i < np; i++) mputf(o, "%s%.*s: Type", i ? ", " : "", (int)(pb[i] - pa[i]), pa[i]);
        if (outA) mput(o, ") -> Type {");
        else mput(o, ") -> Void {");
        *kind = MK_FUNC;
        return true;
    }
    if (spanIs(a, b, "continue") || spanIs(a, b, "break")) { mputn(o, a, (size_t)(b - a)); mput(o, ";"); return true; }
    if (spanIs(a, b, "return")) { mput(o, "ret;"); return true; }
    if (startsWord(a, b, "fprintf") || startsWord(a, b, "printf") || startsWord(a, b, "disp")) return xlPrint(cx, o, a, b);
    const char *n0, *n1, *ia, *ib, *ra, *rb;
    char br;
    if (assignParts(a, b, &n0, &n1, &ia, &ib, &br, &ra, &rb)) {
        MVar *v = findVar(cx, n0, n1);
        if (!v) return false;
        if (ia) {
            if (isEndPlusOne(ia, ib)) {
                mputf(o, "%s = %s + [", v->name, v->name);
                if (!xlExpr(cx, o, ra, rb)) return false;
                mput(o, "];");
                return true;
            }
            if (v->t.k == ML_K_MAP && br == '(') {
                mputf(o, "%s[", v->name);
                if (!xlExpr(cx, o, ia, ib)) return false;
                mput(o, "] = ");
                MT t = exprType(cx, ra, rb, 0);
                bool wrap = v->t.e == ML_K_LIST && t.k != ML_K_LIST;
                if (wrap) mput(o, "[");
                if (!xlExpr(cx, o, ra, rb)) return false;
                mput(o, wrap ? "];" : ";");
                return true;
            }
            if (v->t.k == ML_K_LIST) {
                if (!xlIndex(cx, o, n0, n1, br, ia, ib)) return false;
                mput(o, " = ");
                if (!xlExpr(cx, o, ra, rb)) return false;
                mput(o, ";");
                return true;
            }
            return false;
        }
        bool first = !declaredBefore(cx, n0, n1, line, stmt);
        if (strncmp(ra, "str2double(", 11) == 0 && rb[-1] == ')') {
            if (!first) return false;
            mputf(o, "let (%s, %sOk) = %s(", v->name, v->name, v->whole ? "try_parse_int" : "try_parse_real");
            if (!xlExpr(cx, o, ra + 11, rb - 1)) return false;
            mput(o, ");");
            parseNote(cx, v, line);
            return true;
        }
        char tn[64];
        if (first) {
            if (!typeName(v->t, tn, sizeof(tn))) return false;
            mputf(o, "let %s: %s = ", v->name, tn);
        } else {
            mputf(o, "%s = ", v->name);
        }
        if (strncmp(ra, "containers.Map", 14) == 0) {
            if (!first) return false;
            mput(o, "{}");
        } else if ((spanIs(ra, rb, "{}") || spanIs(ra, rb, "[]"))) {
            mput(o, "[]");
        } else {
            if (!xlExpr(cx, o, ra, rb)) return false;
            if (v->t.k == ML_K_REAL && isIntLit(ra, rb)) mput(o, ".0");
        }
        mput(o, ";");
        return true;
    }
    /* a call: `main()`, `report(xs)` */
    const char *c1 = a;
    while (c1 < b && wordCh(*c1)) c1++;
    if (c1 > a && (c1 == b || (*c1 == '(' && matchClose(a, c1, b) == b - 1))) {
        MVar *f = findVar(cx, a, c1);
        if (!f || !f->fn) return false;
        if (c1 == b) {
            mputn(o, a, (size_t)(c1 - a));
            mput(o, "();");
        } else {
            if (!xlCall(cx, o, a, c1, '(', c1 + 1, b - 1)) return false;
            mput(o, ";");
        }
        return true;
    }
    return false;
}

/* Line `line` as Aether writes it, into out; *kind as xlStmt's. False when
 * this file cannot write it. *changed: it differs from the line. */
static bool xlLine(MCtx *cx, int line, char *out, size_t n, int *kind, bool *changed, bool *comment) {
    MLine m = lineParts(cx->src, line);
    *kind = MK_PLAIN;
    *changed = false;
    *comment = false;
    out[0] = '\0';
    if (!m.ok) return false;
    MBuf o = { out, n, 0, true };
    if (m.a >= m.b) {
        if (!m.ca) return false;
        mput(&o, "// ");
        mputn(&o, m.ca, (size_t)(m.cb - m.ca));
        *changed = true;
        *comment = true;
        return o.ok;
    }
    const char *sa[8], *sb[8];
    int ns = splitTop(m.a, m.b, ';', sa, sb, 8);
    if (ns < 1) return false;
    int shown = 0;
    for (int s = 0; s < ns; s++) {
        if (sa[s] >= sb[s]) continue;
        int k;
        if (shown++) mput(&o, " ");
        if (!xlStmt(cx, &o, sa[s], sb[s], line, s, &k)) return false;
        if (k != MK_PLAIN) {
            if (ns > 1 && !(ns == 2 && sa[1] >= sb[1])) return false;
            *kind = k;
        }
    }
    if (m.ca) {
        mput(&o, " // ");
        mputn(&o, m.ca, (size_t)(m.cb - m.ca));
    }
    if (!o.ok) return false;
    /* the same but for spaces and a last `;` */
    const char *x = m.a, *y = m.b, *p = out, *q = out + strlen(out);
    while (y > x && (y[-1] == ';' || y[-1] == ' ')) y--;
    while (q > p && (q[-1] == ';' || q[-1] == ' ')) q--;
    while (x < y && p < q) {
        if (*x == ' ') { x++; continue; }
        if (*p == ' ') { p++; continue; }
        if (*x != *p) break;
        x++;
        p++;
    }
    while (x < y && *x == ' ') x++;
    while (p < q && *p == ' ') p++;
    *changed = !(x == y && p == q) || m.ca;
    return true;
}

/* ---- the hint ---- */

enum {
    MF_COMMENT = 1u << 0, MF_BLOCK = 1u << 1, MF_FOR = 1u << 2, MF_FIRST = 1u << 3, MF_NE = 1u << 4,
    MF_INDEX = 1u << 5, MF_NUMEL = 1u << 6, MF_ISKEY = 1u << 7, MF_PARSE = 1u << 8, MF_APPEND = 1u << 9,
    MF_MAP = 1u << 10, MF_PRINT = 1u << 11
};

static unsigned formsOf(MCtx *cx, int l, const char *xl) {
    MLine m = lineParts(cx->src, l);
    unsigned f = 0;
    if (!m.ok) return 0;
    if (m.ca) f |= MF_COMMENT;
    const char *a = m.a, *b = m.b;
    if (a >= b) return f;
    bool aethBlock = b[-1] == '{' || *a == '}';
    if (!aethBlock && (startsWord(a, b, "if") || startsWord(a, b, "while") || startsWord(a, b, "function") ||
                       startsWord(a, b, "else") || startsWord(a, b, "elseif") || closesBlock(a, b) ||
                       (b - a == 4 && strncmp(a, "end;", 4) == 0)))
        f |= MF_BLOCK;
    if (!aethBlock && startsWord(a, b, "for")) f |= MF_FOR | MF_BLOCK;
    if (xl && strncmp(xl, "let ", 4) == 0 && !startsWord(a, b, "let")) f |= MF_FIRST;
    for (const char *c = a; c < b; c++) {
        if (quoteAt(a, c)) {
            const char *e = quoteEnd(c, b);
            if (!e) break;
            c = e;
            continue;
        }
        bool ws = c == a || !(wordCh(c[-1]) || c[-1] == '.');
        if (*c == '~') f |= MF_NE;
        else if (*c == '{' && c > a && wordCh(c[-1])) f |= MF_INDEX;
        else if (ws && strncmp(c, "numel(", 6) == 0) f |= MF_NUMEL;
        else if (ws && strncmp(c, "isKey(", 6) == 0) f |= MF_ISKEY;
        else if (ws && strncmp(c, "str2double(", 11) == 0) f |= MF_PARSE;
        else if (strncmp(c, "end+1", 5) == 0 || strncmp(c, "end + 1", 7) == 0) f |= MF_APPEND;
        else if (ws && strncmp(c, "containers.Map", 14) == 0) f |= MF_MAP;
        else if (ws && (strncmp(c, "fprintf(", 8) == 0 || strncmp(c, "disp(", 5) == 0)) f |= MF_PRINT;
        else if (ws && wordCh(*c)) {
            const char *n1 = c;
            while (n1 < b && wordCh(*n1)) n1++;
            if (n1 < b && *n1 == '(') {
                MVar *v = findVar(cx, c, n1);
                if (v && (v->t.k == ML_K_MAP || v->t.k == ML_K_LIST)) f |= MF_INDEX;
            }
            c = n1 - 1;
        }
    }
    return f;
}

static void restNote(MCtx *cx, const bool *told, int nLines, bool commentsTold, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    char xl[1200];
    for (int l = 1; l <= nLines; l++) {
        if (told[l]) continue;
        MLine m = lineParts(cx->src, l);
        if (!m.ok) break;
        if (m.a >= m.b && !m.ca) continue;
        if (m.a >= m.b && commentsTold) continue;
        int kind;
        bool changed, cmt;
        bool ok = xlLine(cx, l, xl, sizeof(xl), &kind, &changed, &cmt);
        unsigned f = formsOf(cx, l, ok ? xl : NULL);
        if (commentsTold) f &= ~(unsigned)MF_COMMENT;
        if (ok ? !changed : !f) continue;
        if (!f && !ok) continue;
        forms |= f;
        count++;
        if (!first) first = l;
        last = l;
    }
    if (count < 2) return;
    const char *items[14];
    int ni = 0;
    if (forms & MF_COMMENT) items[ni++] = "a comment begins with `//`";
    if (forms & MF_BLOCK) items[ni++] = "a block is `{ ... }`: `if c` is `if c {`, `else` is `} else {`, and each `end` is `}`";
    if (forms & MF_FOR) items[ni++] = "`for i = 1:numel(xs)` is `loop i in 0..length(xs) {`";
    if (forms & MF_FIRST) items[ni++] = "a name's first value is a `let` with its type, `let n: Int = 0;`";
    if (forms & MF_NE) items[ni++] = "`~=` is `!=` and `~` is `!`";
    if (forms & MF_INDEX) items[ni++] = "an index counts from 0 in `[ ]`, `xs{1}` is `xs[0]`, and a map's `m(k)` is `m[k]`";
    if (forms & MF_NUMEL) items[ni++] = "`numel(xs)` is `length(xs)`";
    if (forms & MF_ISKEY) items[ni++] = "`isKey(m, k)` is `has(m, k)`";
    if (forms & MF_PARSE) items[ni++] = "`x = str2double(t)` is `let (x, xOk) = try_parse_real(t);`, and `isnan(x)` is `!xOk`";
    if (forms & MF_APPEND) items[ni++] = "`xs(end+1) = v` is `xs = xs + [v];`";
    if (forms & MF_MAP) items[ni++] = "`m = containers.Map()` is `let m: Map[Text, Real] = {};`";
    if (forms & MF_PRINT) items[ni++] = "`fprintf('%s %.1f\\n', s, x)` is `fx { println(s, \" \", format_float(x, 1)); }`";
    char body[900];
    size_t bu = (size_t)snprintf(body, sizeof(body), " %d more lines, %d to %d, are still MATLAB, and the build tells "
                                 "them a few at a time: in Aether, ", count, first, last);
    int shown = 0;
    for (int i = 0; i < ni; i++) {
        size_t il = strlen(items[i]);
        if (bu + 2 + il + 24 > 760 && shown > 0) break;
        bu += (size_t)snprintf(body + bu, sizeof(body) - bu, "%s%s", shown == 0 ? "" : "; ", items[i]);
        shown++;
    }
    if (shown < ni) snprintf(body + bu, sizeof(body) - bu, "; the rest line by line.");
    else snprintf(body + bu, sizeof(body) - bu, ".");
    size_t nl = strlen(note);
    if (nl < n) snprintf(note + nl, n - nl, "%s", body);
}

/* " Its `end`, line E, becomes `}`." for an opener on `line` */
static void closerNote(MCtx *cx, int line, int kind, char *out, size_t n) {
    out[0] = '\0';
    if (kind != MK_OPEN && kind != MK_FUNC && kind != MK_ELSE) return;
    int el = 0;
    int e = blockEndOf(cx->src, line, &el);
    if (e <= 0) return;
    MLine m = lineParts(cx->src, e);
    const char *b = m.b;
    dropSemi(m.a, &b);
    if (spanIs(m.a, b, "}")) return;
    if (el > 0 && kind != MK_ELSE) {
        MLine me = lineParts(cx->src, el);
        if (me.a < me.b && *me.a != '}')
            snprintf(out, n, " Its `%s`, line %d, becomes `} else%s {`, and its `end`, line %d, `}`.",
                     startsWord(me.a, me.b, "elseif") ? "elseif" : "else", el,
                     startsWord(me.a, me.b, "elseif") ? " if c" : "", e);
        else snprintf(out, n, " Its `end`, line %d, becomes `}`.", e);
    } else {
        snprintf(out, n, " Its `end`, line %d, becomes `}`.", e);
    }
}

static PSCAL_THREAD_LOCAL char g_matlabHint[3600];
/* the lines the last hint told, its own first */
static PSCAL_THREAD_LOCAL int g_lastTold[96];
static PSCAL_THREAD_LOCAL int g_lastToldN;

const char *aetherMatlabLineHint(int line) {
    const char *src = aetherGetLastSource();
    g_lastToldN = 0;
    if (!src || line < 1) return NULL;
    if (!aetherLooksLikeMatlab(src)) return NULL;
    hintLinesReset();
    static PSCAL_THREAD_LOCAL MCtx cx;
    memset(&cx, 0, sizeof(cx));
    cx.src = src;
    scanProgram(&cx);
    int nLines = 0;
    while (lineAt(src, nLines + 1)) nLines++;
    if (line > nLines) return NULL;
    char xl[1200];
    int kind = MK_PLAIN;
    bool changed = false, cmt = false;
    int target = line;
    bool ok = xlLine(&cx, line, xl, sizeof(xl), &kind, &changed, &cmt);
    if (!ok || !changed) {
        /* the parser can stop a line late: the code line before it */
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            MLine m = lineParts(src, l);
            if (m.a >= m.b && !m.ca) continue;
            memset(&cx.nt, 0, sizeof(cx.nt));
            if (xlLine(&cx, l, xl, sizeof(xl), &kind, &changed, &cmt) && changed) target = l;
            break;
        }
        if (!target) return NULL;
    }
    /* the lines just above that are still MATLAB, an `if` with no `{` above
     * the line it stopped at among them: told first (a walk ahead of a
     * model tester's round 1253, where line 27's `if isKey(lows, city)` was
     * left as it was while line 28 was told, and then its `else` stopped
     * the parser) */
    if (kind != MK_END && !cmt) {
        for (int back = 0; back < 4; back++) {
            int l = target - 1;
            while (l >= 1) {
                MLine m = lineParts(src, l);
                if (m.a < m.b || m.ca) break;
                l--;
            }
            if (l < 1) break;
            char bx[1200];
            int bk;
            bool bch, bcm;
            struct MNotes snap = cx.nt;
            if (!xlLine(&cx, l, bx, sizeof(bx), &bk, &bch, &bcm) || !bch || bcm || bk == MK_END || bk == MK_FUNC) {
                cx.nt = snap;
                break;
            }
            target = l;
            kind = bk;
            snprintf(xl, sizeof(xl), "%s", bx);
        }
    }
    if (kind == MK_END) {
        /* the block an `end` closes, when its first line is still MATLAB:
         * that line is told, with its `end` (a walk ahead of a model
         * tester's MATLAB series, round 1253: line 26's `end` was told `}`
         * while line 23 was still `if isnan(temp)`) */
        int depth = 0, opener = 0;
        for (int l = target - 1; l >= 1; l--) {
            MLine m = lineParts(src, l);
            const char *b = m.b;
            dropSemi(m.a, &b);
            if (m.a >= b) continue;
            if (closesBlock(m.a, b)) { depth++; continue; }
            if (opensBlock(m.a, b) && !(*m.a == '}')) {
                if (depth == 0) { opener = l; break; }
                depth--;
            }
        }
        char ox[1200];
        int ok2;
        bool och, ocm;
        if (opener > 0) {
            memset(&cx.nt, 0, sizeof(cx.nt));
            if (xlLine(&cx, opener, ox, sizeof(ox), &ok2, &och, &ocm) && och) {
                target = opener;
                kind = ok2;
                cmt = false;
                snprintf(xl, sizeof(xl), "%s", ox);
            }
        }
    }
    bool *told = (bool *)calloc((size_t)nLines + 2, sizeof(bool));
    if (!told) return NULL;
    MBuf h = { g_matlabHint, sizeof(g_matlabHint), 0, true };
    g_matlabHint[0] = '\0';
    told[target] = true;
    bool commentsTold = false;
    if (cmt) {
        mputf(&h, "this is MATLAB: a comment begins with `//` in Aether, so %s is `%s`.",
              target == line ? "the line" : "line", xl);
        if (target != line) {
            /* "so line 3 is" */
            h.u = 0;
            g_matlabHint[0] = '\0';
            mputf(&h, "this is MATLAB: a comment begins with `//` in Aether, so line %d is `%s`.", target, xl);
        }
        /* the other `%` comments: told with it */
        int others[8], no = 0, all = 0;
        for (int l = 1; l <= nLines; l++) {
            if (l == target) continue;
            MLine m = lineParts(src, l);
            if (!m.ca) continue;
            all++;
            if (no < 8) others[no++] = l;
            told[l] = m.a >= m.b;
        }
        if (all) {
            mput(&h, " The `%` of ");
            mput(&h, all > 1 ? "lines " : "line ");
            for (int i = 0; i < no; i++)
                mputf(&h, "%s%d", i == 0 ? "" : (i == no - 1 && all == no) ? " and " : ", ", others[i]);
            if (all > no) mputf(&h, " and %d more", all - no);
            mput(&h, " becomes `//` too.");
        }
        commentsTold = true;
    } else {
        if (target == line) mputf(&h, "this is MATLAB: in Aether the line is `%s`.", xl);
        else mputf(&h, "this is MATLAB: in Aether line %d is `%s`.", target, xl);
        char cn[200];
        closerNote(&cx, target, kind, cn, sizeof(cn));
        mput(&h, cn);
    }
    /* the next lines still MATLAB, as Aether writes them */
    {
        int nl[6], nn = 0;
        char items[6][700];
        size_t total = 0;
        for (int l = target + 1; l <= nLines && l <= target + 12 && (nn < 4 || l <= line) && nn < 6; l++) {
            MLine m = lineParts(src, l);
            if (!m.ok) break;
            if (m.a >= m.b && !m.ca) continue;
            if (m.a >= m.b && commentsTold) continue;
            const char *b = m.b;
            dropSemi(m.a, &b);
            if (closesBlock(m.a, b)) break;
            if ((spanIs(m.a, b, "else") || startsWord(m.a, b, "elseif")) && l > line) break;
            int k;
            bool ch, cm;
            struct MNotes snap = cx.nt;
            if (!xlLine(&cx, l, xl, sizeof(xl), &k, &ch, &cm)) { cx.nt = snap; break; }
            if (!ch) { cx.nt = snap; continue; }
            char cn[200] = "";
            int closer = 0;
            if (k == MK_OPEN || k == MK_FUNC) {
                int e = blockEndOf(src, l, NULL);
                MLine me = e > 0 ? lineParts(src, e) : lineParts(src, 0);
                if (e > 0 && me.ok && !(me.a < me.b && *me.a == '}')) {
                    snprintf(cn, sizeof(cn), " (its `end`, line %d, `}`)", e);
                    closer = e;
                }
            }
            int w = snprintf(items[nn], sizeof(items[nn]), "`%s`%s", xl, cn);
            if (w < 0 || (size_t)w >= sizeof(items[nn]) || total + (size_t)w > 1500) { cx.nt = snap; break; }
            total += (size_t)w;
            nl[nn++] = l;
            told[l] = true;
            if (closer > 0 && closer <= nLines) told[closer] = true;
        }
        if (nn == 1) mputf(&h, " Line %d is MATLAB too: in Aether it is %s.", nl[0], items[0]);
        else if (nn > 1) {
            mput(&h, " Lines ");
            for (int i = 0; i < nn; i++) mputf(&h, "%s%d", i == 0 ? "" : i == nn - 1 ? " and " : ", ", nl[i]);
            mput(&h, " are MATLAB too: in Aether they are ");
            for (int i = 0; i < nn; i++) mputf(&h, "%s%s", i == 0 ? "" : i == nn - 1 ? " and " : ", ", items[i]);
            mput(&h, ".");
        }
    }
    if (cx.nt.need > 0 && cx.nt.need <= nLines && cx.nt.need != target && !told[cx.nt.need]) {
        int need = cx.nt.need, nk;
        bool nch, ncm;
        char nm[40], nx[1200];
        snprintf(nm, sizeof(nm), "%s", cx.nt.needName);
        struct MNotes snap = cx.nt;
        if (xlLine(&cx, need, nx, sizeof(nx), &nk, &nch, &ncm) && nch && !ncm) {
            mputf(&h, " `%sOk` comes from line %d, which is MATLAB too: in Aether it is `%s`.", nm, need, nx);
            told[need] = true;
        } else {
            cx.nt = snap;
        }
    }
    if (!commentsTold || cx.nt.loop[0] || cx.nt.idx[0] || cx.nt.parse[0] || cx.nt.uniq[0] || cx.nt.kept[0]) {
        mput(&h, cx.nt.kept);
        mput(&h, cx.nt.loop);
        mput(&h, cx.nt.idx);
        mput(&h, cx.nt.parse);
        mput(&h, cx.nt.uniq);
    }
    char rest[1000] = "";
    restNote(&cx, told, nLines, commentsTold, rest, sizeof(rest));
    mput(&h, rest);
    if (target > 0) g_lastTold[g_lastToldN++] = target;
    for (int l = 1; l <= nLines && g_lastToldN < 96; l++)
        if (told[l] && l != target) g_lastTold[g_lastToldN++] = l;
    free(told);
    return h.ok ? g_matlabHint : NULL;
}

/* SCOPE-001 on `name`, which a MATLAB program sets with no `let`: its first
 * assignment in the function, told (a model tester's round 1260: the
 * nearest one, `frost = sorted(unique(frost));` on line 54, was not the one
 * that needs the `let`, line 9's `frost = [];`) */
static PSCAL_THREAD_LOCAL char g_matlabNoLet[3800];

const char *aetherMatlabNoLetHint(const char *name, int useLine) {
    const char *src = aetherGetLastSource();
    size_t L = name ? strlen(name) : 0;
    if (!src || L == 0 || L > 60 || !aetherLooksLikeMatlab(src)) return NULL;
    int nLines = 1;
    for (const char *q = src; *q; q++)
        if (*q == '\n') nLines++;
    int last = useLine > 0 && useLine <= nLines ? useLine : nLines, start = 1;
    for (int l = last; l >= 1 && useLine > 0; l--) {
        MLine m = lineParts(src, l);
        if (m.ok && (startsWord(m.a, m.b, "fn") || startsWord(m.a, m.b, "function"))) {
            start = l;
            break;
        }
    }
    for (int l = start; l <= last; l++) {
        MLine m = lineParts(src, l);
        if (!m.ok || m.a >= m.b) continue;
        const char *p = m.a;
        if (startsWord(p, m.b, "let")) {
            const char *q = p + 3;
            while (q < m.b && (*q == ' ' || *q == '(')) q++;
            if ((size_t)(m.b - q) > L && strncmp(q, name, L) == 0 && !wordCh(q[L])) return NULL;
            continue;
        }
        if ((size_t)(m.b - p) <= L || strncmp(p, name, L) != 0 || wordCh(p[L])) continue;
        const char *e = p + L;
        while (e < m.b && *e == ' ') e++;
        if (e >= m.b || *e != '=' || (e + 1 < m.b && e[1] == '=')) continue;
        static const char kLine[] = "this is MATLAB: in Aether the line is ";
        static const char kAny[] = "this is MATLAB: ";
        const char *ml = aetherMatlabLineHint(l);
        if (!ml) return NULL;
        if (strncmp(ml, kLine, sizeof(kLine) - 1) == 0)
            snprintf(g_matlabNoLet, sizeof(g_matlabNoLet), "line %d sets `%s` with no `let`, and this is MATLAB: in "
                     "Aether line %d is %s", l, name, l, ml + sizeof(kLine) - 1);
        else if (strncmp(ml, kAny, sizeof(kAny) - 1) == 0)
            snprintf(g_matlabNoLet, sizeof(g_matlabNoLet), "line %d sets `%s` with no `let`, and this is MATLAB: %s",
                     l, name, ml + sizeof(kAny) - 1);
        else
            return NULL;
        return g_matlabNoLet;
    }
    return NULL;
}

/* SCOPE-001 on a MATLAB function's name, `numel` in a line mended part way
 * (`loop i in 1..numel(xs) + 1 {`, a model tester's round 1256): the first
 * line that calls it, told */
static PSCAL_THREAD_LOCAL char g_matlabName[3800];
/* One compile's SCOPE-001s on MATLAB names: a name, or a line, already told
 * by an earlier hint points back to it, so seven errors on lines 10 to 27
 * do not repeat two long hints six times (a model tester's round 1274, an
 * answer of about 4,500 characters). */
static PSCAL_THREAD_LOCAL unsigned g_saidGen;
static PSCAL_THREAD_LOCAL int g_saidLine[256], g_saidBy[256], g_saidN;
static PSCAL_THREAD_LOCAL char g_saidName[24][41];
static PSCAL_THREAD_LOCAL int g_saidNameN;

static int saidName(const char *ident) {
    for (int i = 0; i < g_saidNameN; i++)
        if (strcmp(g_saidName[i], ident) == 0) return i;
    if (g_saidNameN >= 24) return -1;
    snprintf(g_saidName[g_saidNameN], sizeof(g_saidName[0]), "%s", ident);
    return g_saidNameN++;
}

const char *aetherMatlabNameHint(const char *ident) {
    const char *src = aetherGetLastSource();
    size_t L = ident ? strlen(ident) : 0;
    if (!src || L == 0 || L > 40 || !aetherLooksLikeMatlab(src)) return NULL;
    if (aetherLastSourceGen() != g_saidGen) {
        g_saidGen = aetherLastSourceGen();
        g_saidN = g_saidNameN = 0;
    }
    for (int i = 0; i < g_saidNameN; i++) {
        if (strcmp(g_saidName[i], ident) != 0) continue;
        snprintf(g_matlabName, sizeof(g_matlabName),
                 "`%s` is not Aether's: the hint above, at its first use, tells its lines in Aether's words.", ident);
        return g_matlabName;
    }
    int nLines = 1;
    for (const char *q = src; *q; q++)
        if (*q == '\n') nLines++;
    for (int l = 1; l <= nLines; l++) {
        MLine m = lineParts(src, l);
        if (!m.ok || m.a >= m.b) continue;
        bool hit = false, dq = false;
        for (const char *q = m.a; q + L <= m.b && !hit; q++) {
            if (*q == '"') dq = !dq;
            if (dq || strncmp(q, ident, L) != 0 || (q > m.a && wordCh(q[-1])) || (q + L < m.b && wordCh(q[L])))
                continue;
            const char *r = q + L;
            while (r < m.b && *r == ' ') r++;
            hit = r < m.b && *r == '(';
        }
        if (!hit) continue;
        for (int i = 0; i < g_saidN; i++) {
            if (g_saidLine[i] != l) continue;
            int by = g_saidBy[i];
            saidName(ident);
            snprintf(g_matlabName, sizeof(g_matlabName),
                     "`%s` is not Aether's either: line %d is told above, in the hint for `%s`.", ident, l,
                     g_saidName[by]);
            return g_matlabName;
        }
        static const char kLine[] = "this is MATLAB: in Aether the line is ";
        static const char kAny[] = "this is MATLAB: ";
        const char *ml = aetherMatlabLineHint(l);
        if (!ml) return NULL;
        int me = saidName(ident);
        for (int i = 0; me >= 0 && i < g_lastToldN && g_saidN < 256; i++) {
            g_saidLine[g_saidN] = g_lastTold[i];
            g_saidBy[g_saidN++] = me;
        }
        if (strncmp(ml, kLine, sizeof(kLine) - 1) == 0)
            snprintf(g_matlabName, sizeof(g_matlabName), "`%s` is not Aether's, and this is MATLAB: in Aether line %d "
                     "is %s", ident, l, ml + sizeof(kLine) - 1);
        else if (strncmp(ml, kAny, sizeof(kAny) - 1) == 0)
            snprintf(g_matlabName, sizeof(g_matlabName), "`%s` is not Aether's, and this is MATLAB: %s", ident,
                     ml + sizeof(kAny) - 1);
        else
            return NULL;
        return g_matlabName;
    }
    return NULL;
}

/* SCOPE-001 on `isnan` (MATLAB's, C's, Julia's) or `isNaN` (JavaScript's)
 * when its name comes from `let (x, xOk) = try_parse_real(t)`: `!xOk`, in
 * any program (a model tester's round 1263, MATLAB: by the time `if
 * isnan(temp) {` was the last line left, nothing else marked the program
 * as MATLAB) */
static PSCAL_THREAD_LOCAL char g_parsedNan[600];

const char *aetherParsedNanHint(const char *ident) {
    const char *src = aetherGetLastSource();
    if (!src || !ident || !(strcmp(ident, "isnan") == 0 || strcmp(ident, "isNaN") == 0)) return NULL;
    size_t L = strlen(ident);
    int nLines = 1;
    for (const char *q = src; *q; q++)
        if (*q == '\n') nLines++;
    for (int l = 1; l <= nLines; l++) {
        MLine m = lineParts(src, l);
        if (!m.ok || m.a >= m.b) continue;
        for (const char *q = m.a; q + L < m.b; q++) {
            if (strncmp(q, ident, L) != 0 || (q > m.a && wordCh(q[-1])) || q[L] != '(') continue;
            const char *n0 = q + L + 1, *n1 = n0;
            while (n1 < m.b && wordCh(*n1)) n1++;
            if (n1 == n0 || n1 >= m.b || *n1 != ')' || n1 - n0 > 40) return NULL;
            /* `let (temp, tempOk) = try_parse_real(` on an earlier line */
            for (int k = 1; k < l; k++) {
                MLine d = lineParts(src, k);
                if (!d.ok || !startsWord(d.a, d.b, "let")) continue;
                const char *p = d.a + 3;
                while (p < d.b && *p == ' ') p++;
                if (p >= d.b || *p != '(') continue;
                p++;
                while (p < d.b && *p == ' ') p++;
                if ((size_t)(d.b - p) <= (size_t)(n1 - n0) || strncmp(p, n0, (size_t)(n1 - n0)) != 0 ||
                    wordCh(p[n1 - n0]))
                    continue;
                const char *c = p + (n1 - n0);
                while (c < d.b && (*c == ' ' || *c == ',')) c++;
                const char *o0 = c, *o1 = c;
                while (o1 < d.b && wordCh(*o1)) o1++;
                const char *r = o1;
                while (r < d.b && (*r == ' ' || *r == ')' || *r == '=')) r++;
                bool isReal = strncmp(r, "try_parse_real(", 15) == 0, isInt = strncmp(r, "try_parse_int(", 14) == 0;
                if (o1 == o0 || !(isReal || isInt)) continue;
                /* the line with each `isnan(x)` as `!xOk` (`~isnan(x)` and
                 * `!isnan(x)` as `xOk`) */
                char pat[64], fix[400];
                snprintf(pat, sizeof(pat), "%s(%.*s)", ident, (int)(n1 - n0), n0);
                size_t pl = strlen(pat), fu = 0;
                bool fits = true;
                for (const char *x = m.a; x < m.b && fits;) {
                    if ((size_t)(m.b - x) >= pl && strncmp(x, pat, pl) == 0 && !(x > m.a && wordCh(x[-1]))) {
                        bool neg = fu > 0 && (fix[fu - 1] == '!' || fix[fu - 1] == '~');
                        if (neg) fu--;
                        int w = snprintf(fix + fu, sizeof(fix) - fu, "%s%.*s", neg ? "" : "!", (int)(o1 - o0), o0);
                        if (w < 0 || fu + (size_t)w >= sizeof(fix)) fits = false;
                        else fu += (size_t)w;
                        x += pl;
                        continue;
                    }
                    if (fu + 1 >= sizeof(fix)) fits = false;
                    else fix[fu++] = *x++;
                }
                if (!fits) return NULL;
                fix[fu] = '\0';
                snprintf(g_parsedNan, sizeof(g_parsedNan),
                         "Aether has no `%s`: `%.*s` comes from `%s` on line %d, and `%.*s` says whether the text was a "
                         "number, so `%s` is `!%.*s`: in Aether line %d is `%s`.",
                         ident, (int)(n1 - n0), n0, isReal ? "try_parse_real" : "try_parse_int", k, (int)(o1 - o0), o0,
                         pat, (int)(o1 - o0), o0, l, fix);
                return g_parsedNan;
            }
            return NULL;
        }
    }
    return NULL;
}
