/* Pascal lines in Aether's words.
 *
 * A hurried model with Pascal habits writes `program Stock;`, `uses
 * SysUtils;`, a `type` block of `TItem = record ... end;`, a `const` array
 * `array[1..12] of string = ('a', 'b');`, a `var` block, `function F(const
 * s: string): integer;` with its own `var` and `Result :=`, and a main
 * `begin ... end.` with `:=`, `for i := 1 to High(a) do`, `if c then ...
 * else begin ... end`, `Pos`, `Copy`, `Val(s, v, code)`, `Inc(n)` and
 * `writeln` (a model tester's Pascal series, round 1074, 2026-12-08). Each
 * such line drew a parse error that told no line, and the record was taken
 * for Lua. When the program is plainly Pascal, an error on a Pascal line is
 * told its whole unit as Aether writes it: a record, a constant or the `var`
 * block; a function's head with its own `var` lines and `begin`; a statement
 * with the `if`, `for`, `while` and `else` heads it hangs from, so that each
 * told line keeps its own braces, and a `begin` it ends on is closed by the
 * line its `end` becomes (`} } }` for three heads). As for OCaml
 * (ocaml_hints.c), the first hint ends with the count of the other Pascal
 * lines and the Aether form of each Pascal form they use.
 *
 * Indexes stay as the program wrote them: an array from 1 gets an unused slot
 * 0, and an array of records grows by one record where the program counts one
 * more (`Inc(n)` before `items[n]`). A variable is declared with `let` where
 * it is first set; it stays at the top only when a function reads it or a
 * line reads it outside the block that set it, since a parameter may not
 * share a top-level name.
 *
 * aetherPascalLineHint(line) gives that hint, or NULL when the program is not
 * Pascal or the line is not one this file knows. */

#include "aether/pascal_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* ---- an output buffer that fails rather than truncates ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} PBuf;

static void bputn(PBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(PBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(PBuf *b, const char *fmt, ...) {
    char tmp[2000];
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

static void binit(PBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

/* ---- text ---- */

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--;
}

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
    return c;
}

/* The whole word w at q, in any case. */
static bool ciWordAt(const char *q, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - q) >= wl && strncasecmp(q, w, wl) == 0 && (q + wl == b || !wordCh(q[wl]));
}

static bool ciSpanIs(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncasecmp(a, w, wl) == 0;
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncmp(a, w, wl) == 0;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(a, w, wl) == 0 && (a + wl == b || !wordCh(a[wl]));
}

static bool ciEndsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    if ((size_t)(b - a) < wl || strncasecmp(b - wl, w, wl) != 0) return false;
    return b - wl == a || !wordCh(b[-(long)wl - 1]);
}

static void copyWord(char *out, size_t n, const char *a, const char *b) {
    size_t l = (size_t)(b - a);
    if (l >= n) l = n - 1;
    memcpy(out, a, l);
    out[l] = '\0';
}

/* The closing quote of the string that opens at q (`'it''s'`, `"a\"b"`), or b. */
static const char *skipStr(const char *q, const char *b) {
    char c = *q;
    for (q++; q < b; q++) {
        if (c == '"' && *q == '\\' && q + 1 < b) {
            q++;
            continue;
        }
        if (*q == c) {
            if (c == '\'' && q + 1 < b && q[1] == '\'') {
                q++;
                continue;
            }
            return q;
        }
    }
    return b;
}

/* The bracket that closes the one at `open`, or NULL. */
static const char *matchClose(const char *open, const char *b) {
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') {
            if (--d == 0) return q;
            if (d < 0) return NULL;
        }
    }
    return NULL;
}

/* The top-level keyword w (any case, a whole word) in [a, b), or NULL. */
static const char *kwAt(const char *a, const char *b, const char *w) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
        else if (d == 0 && (q == a || !wordCh(q[-1])) && ciWordAt(q, b, w)) return q;
    }
    return NULL;
}

/* The top-level operator op in [a, b), or NULL. */
static const char *opAt(const char *a, const char *b, const char *op) {
    size_t ol = strlen(op);
    int d = 0;
    for (const char *q = a; q + ol <= b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
        else if (d == 0 && strncmp(q, op, ol) == 0) return q;
    }
    return NULL;
}

/* The top-level pieces of [a, b) split at sep. */
static int splitAt(const char *a, const char *b, char sep, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    const char *x0 = a, *y0 = b;
    trim(&x0, &y0);
    if (x0 >= y0) return 0;
    for (const char *q = a; q <= b; q++) {
        if (q < b && (*q == '\'' || *q == '"')) {
            q = skipStr(q, b);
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

/* ---- lines ---- */

static PSCAL_THREAD_LOCAL const char *g_src;

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

/* The code of [a, b) before a `//` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (q + 1 < b && q[0] == '/' && q[1] == '/') return q;
    }
    return b;
}

static bool lineCode(int line, const char **a, const char **b) {
    const char *ls = hintLineAt(g_src, line);
    if (!ls) return false;
    *a = ls;
    *b = codeEnd(ls, lineEnd(ls));
    trim(a, b);
    return true;
}

/* A line's indentation in columns, a tab as 4, or -1 for a line with no code. */
static int lineIndent(int line) {
    const char *ls = hintLineAt(g_src, line), *a, *b;
    if (!ls || !lineCode(line, &a, &b) || a >= b) return -1;
    int n = 0;
    for (const char *q = ls; q < a; q++) n += *q == '\t' ? 4 : 1;
    return n;
}

static bool isComment(const char *a, const char *b);

/* The first line after `line` with code that is not a comment, or 0. */
static int nextCodeLine(int line) {
    for (int l = line + 1;; l++) {
        const char *a, *b;
        if (!lineCode(l, &a, &b)) return 0;
        if (a < b && !isComment(a, b)) return l;
    }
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

/* A comment line, `{ ... }` or `(* ... *)`. */
static bool isComment(const char *a, const char *b) {
    if (b - a >= 2 && a[0] == '(' && a[1] == '*') return true;
    if (*a == '{' && b[-1] == '}') {
        for (const char *q = a; q < b; q++)
            if (*q == ';' || *q == '"') return false;
        return true;
    }
    return false;
}

static bool hasBrace(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '{' || *q == '}') return true;
    }
    return false;
}

enum {
    PAS_K_BLANK,
    PAS_K_PROGRAM,
    PAS_K_USES,
    PAS_K_TYPE,
    PAS_K_CONST,
    PAS_K_VAR,
    PAS_K_FUNC,
    PAS_K_BEGIN,
    PAS_K_END,
    PAS_K_ENDDOT,
    PAS_K_IF,
    PAS_K_FOR,
    PAS_K_WHILE,
    PAS_K_ELSE,
    PAS_K_REPEAT,
    PAS_K_UNTIL,
    PAS_K_STMT,
    PAS_K_AE
};

static int classify(const char *a, const char *b) {
    if (a >= b || isComment(a, b)) return PAS_K_BLANK;
    if (hasBrace(a, b)) return PAS_K_AE;
    if (startsWord(a, b, "let") || startsWord(a, b, "fn") || startsWord(a, b, "loop") || startsWord(a, b, "fx") ||
        startsWord(a, b, "ret") || startsWord(a, b, "use"))
        return PAS_K_AE;
    if (ciWordAt(a, b, "program")) return PAS_K_PROGRAM;
    if (ciWordAt(a, b, "uses")) return PAS_K_USES;
    if (ciWordAt(a, b, "type")) return PAS_K_TYPE;
    if (ciWordAt(a, b, "const")) return PAS_K_CONST;
    if (ciWordAt(a, b, "var")) return PAS_K_VAR;
    if (ciWordAt(a, b, "function") || ciWordAt(a, b, "procedure")) return PAS_K_FUNC;
    if (ciSpanIs(a, b, "begin")) return PAS_K_BEGIN;
    if (ciSpanIs(a, b, "end.")) return PAS_K_ENDDOT;
    if (ciWordAt(a, b, "end")) return PAS_K_END;
    if (ciWordAt(a, b, "if")) return PAS_K_IF;
    if (ciWordAt(a, b, "for")) return PAS_K_FOR;
    if (ciWordAt(a, b, "while")) return PAS_K_WHILE;
    if (ciWordAt(a, b, "else")) return PAS_K_ELSE;
    if (ciWordAt(a, b, "repeat")) return PAS_K_REPEAT;
    if (ciWordAt(a, b, "until")) return PAS_K_UNTIL;
    return PAS_K_STMT;
}

static int kindAt(int line) {
    const char *a, *b;
    if (!lineCode(line, &a, &b)) return PAS_K_BLANK;
    return classify(a, b);
}

/* The next line from `line` on with code, or 0. */
static int nextCode(int line, int last) {
    for (int l = line; l <= last; l++)
        if (kindAt(l) != PAS_K_BLANK) return l;
    return 0;
}

/* A call to a Pascal routine that Aether has under another name or not at all. */
static bool pascalCallAt(const char *q, const char *b) {
    static const char *const names[] = {"Inc",     "Dec",      "Val",       "writeln",    "WriteLn",  "Writeln", "write",
                                  "Write",   "IntToStr", "StrToInt",  "FloatToStr", "High",     "Low",     "Pos",
                                  "Copy",    "Length",   "UpperCase", "LowerCase",  "Exit",     "Result",  "readln",
                                  "ReadLn",  "Str",      "SetLength", "Ord",        "Chr",      NULL};
    for (int i = 0; names[i]; i++) {
        size_t l = strlen(names[i]);
        if ((size_t)(b - q) >= l && strncmp(q, names[i], l) == 0 && (q + l == b || !wordCh(q[l]))) return true;
    }
    return false;
}

/* The line still has Pascal in it. */
static bool pasMarks(const char *a, const char *b) {
    int k = classify(a, b);
    if (k == PAS_K_BLANK) return false;
    if (k != PAS_K_STMT && k != PAS_K_AE) return true;
    for (const char *q = a; q < b; q++) {
        if (*q == '\'') return true;
        if (*q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (q + 1 < b && q[0] == ':' && q[1] == '=') return true;
        if (q + 1 < b && q[0] == '<' && q[1] == '>') return true;
        if ((q == a || (!wordCh(q[-1]) && q[-1] != '.')) && pascalCallAt(q, b)) return true;
    }
    return false;
}

/* ---- the program's shape ---- */

#define P_MAXU 3000
#define P_MAXS 32
#define P_MAXV 200
#define P_MAXR 24
#define P_MAXF 24
#define P_MAXA 48
#define P_MAXN 48

enum { PAS_U_SKIP, PAS_U_TYPE, PAS_U_CONST, PAS_U_VAR, PAS_U_FHEAD, PAS_U_MAIN, PAS_U_STMT, PAS_U_END, PAS_U_REPEAT, PAS_U_UNTIL, PAS_U_AE, PAS_U_AEHEAD, PAS_U_AETOP, PAS_U_STRAY };

typedef struct {
    int from, to, kind, scope;
} PUnit;

typedef struct {
    char name[P_MAXN];
    bool isMain, hasResult;
    char ret[64];
    char params[16][P_MAXN];
    int np;
    char ptext[400]; /* the parameters as Aether writes them */
    char asg[P_MAXA][P_MAXN]; /* the names the body sets */
    int nasg;
} PScope;

typedef struct {
    char name[P_MAXN];
    char type[96];  /* `Int`, `TItem[]` */
    char elem[64];  /* an array's element type */
    int lo, hi;     /* an array's bounds, or -1 */
    bool isRec;     /* an array of records, or a record */
    int scope;      /* -1 the program's `var`, -2 a `const`, -3 an Aether `let`, else a function's own */
    bool fnUsed;    /* a function reads it */
    bool loose;     /* main reads it outside the block that set it */
    int line;
} PVar;

typedef struct {
    char name[P_MAXN];
    int nf;
    char fn[P_MAXF][P_MAXN];
    char ft[P_MAXF][64];
} PRec;

typedef struct {
    PUnit u[P_MAXU];
    int nu;
    PScope s[P_MAXS];
    int ns;
    PVar v[P_MAXV];
    int nv;
    PRec r[P_MAXR];
    int nr;
    int lines;
} PProg;

static PRec *findRec(PProg *pg, const char *a, const char *b) {
    for (int i = 0; i < pg->nr; i++)
        if (spanIs(a, b, pg->r[i].name)) return &pg->r[i];
    return NULL;
}

static PVar *findVar(PProg *pg, const char *name, int scope) {
    for (int i = 0; i < pg->nv; i++)
        if (pg->v[i].scope == scope && strcmp(pg->v[i].name, name) == 0) return &pg->v[i];
    return NULL;
}

/* A Pascal type as Aether writes it. */
static bool pasType(PProg *pg, const char *a, const char *b, PVar *v) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    v->lo = v->hi = -1;
    v->elem[0] = '\0';
    v->isRec = false;
    if (ciWordAt(a, b, "array")) {
        const char *q = skipSp(a + 5, b);
        if (q < b && *q == '[') {
            const char *c = matchClose(q, b);
            if (!c) return false;
            const char *dd = opAt(q + 1, c, "..");
            if (!dd) return false;
            char lo[24], hi[24];
            const char *x = q + 1, *y = dd;
            trim(&x, &y);
            copyWord(lo, sizeof(lo), x, y);
            x = dd + 2, y = c;
            trim(&x, &y);
            copyWord(hi, sizeof(hi), x, y);
            char *e1, *e2;
            long l0 = strtol(lo, &e1, 10), h0 = strtol(hi, &e2, 10);
            if (*e1 || !lo[0] || (l0 != 0 && l0 != 1)) return false;
            v->lo = (int)l0;
            v->hi = (*e2 || !hi[0] || h0 > 99999999) ? -1 : (int)h0;
            q = skipSp(c + 1, b);
        } else {
            v->lo = 0;
        }
        if (!ciWordAt(q, b, "of")) return false;
        PVar e;
        memset(&e, 0, sizeof(e));
        if (!pasType(pg, q + 2, b, &e) || e.lo >= 0) return false;
        snprintf(v->elem, sizeof(v->elem), "%s", e.type);
        v->isRec = e.isRec;
        snprintf(v->type, sizeof(v->type), "%s[]", e.type);
        return true;
    }
    static const struct {
        const char *p, *ae;
    } kMap[] = {{"integer", "Int"},  {"longint", "Int"},   {"int64", "Int"},       {"cardinal", "Int"},
                {"word", "Int"},     {"byte", "Int"},      {"smallint", "Int"},    {"shortint", "Int"},
                {"qword", "Int"},    {"longword", "Int"},  {"string", "Text"},     {"ansistring", "Text"},
                {"char", "Text"},    {"shortstring", "Text"}, {"boolean", "Bool"}, {"real", "Real"},
                {"double", "Real"},  {"single", "Real"},   {"extended", "Real"},   {"currency", "Real"},
                {NULL, NULL}};
    const char *e = wordEnd(a, b);
    for (int i = 0; kMap[i].p; i++)
        if (ciSpanIs(a, e, kMap[i].p)) {
            const char *rest = skipSp(e, b);
            if (rest < b && !(*rest == '[' && ciSpanIs(a, e, "string"))) return false;
            snprintf(v->type, sizeof(v->type), "%s", kMap[i].ae);
            return true;
        }
    if (e == b) {
        if (findRec(pg, a, e)) {
            copyWord(v->type, sizeof(v->type), a, e);
            v->isRec = true;
            return true;
        }
        /* Aether's own names, in a program mended part way */
        static const char *const ae[] = {"Int", "Text", "Bool", "Real", NULL};
        for (int i = 0; ae[i]; i++)
            if (spanIs(a, e, ae[i])) {
                snprintf(v->type, sizeof(v->type), "%s", ae[i]);
                return true;
            }
    }
    return false;
}

/* The zero value of an Aether type. */
static bool zeroOf(PProg *pg, const char *t, char *out, size_t n, int depth) {
    if (pscalStackLow()) return false;
    if (!strcmp(t, "Int")) return snprintf(out, n, "0") < (int)n;
    if (!strcmp(t, "Real")) return snprintf(out, n, "0.0") < (int)n;
    if (!strcmp(t, "Text")) return snprintf(out, n, "\"\"") < (int)n;
    if (!strcmp(t, "Bool")) return snprintf(out, n, "false") < (int)n;
    size_t tl = strlen(t);
    if (tl > 2 && !strcmp(t + tl - 2, "[]")) return snprintf(out, n, "[]") < (int)n;
    PRec *r = findRec(pg, t, t + tl);
    if (!r || depth > 2) return false;
    PBuf o;
    binit(&o, out, n);
    bfmt(&o, "new %s {", r->name);
    for (int i = 0; i < r->nf; i++) {
        char z[400];
        if (!zeroOf(pg, r->ft[i], z, sizeof(z), depth + 1)) return false;
        bfmt(&o, "%s %s: %s", i ? "," : "", r->fn[i], z);
    }
    bput(&o, " }");
    return o.ok;
}

/* ---- the scan: units, scopes, declarations ---- */

/* The last line of the statement at `line`: past lines whose parentheses
 * are still open. */
static int stmtEnd(int line, int last) {
    int d = 0;
    for (int l = line; l <= last; l++) {
        const char *a, *b;
        if (!lineCode(l, &a, &b)) return line;
        for (const char *q = a; q < b; q++) {
            if (*q == '\'' || *q == '"') {
                q = skipStr(q, b);
                continue;
            }
            if (*q == '(' || *q == '[') d++;
            else if (*q == ')' || *q == ']') d--;
        }
        if (d <= 0) return l;
    }
    return line;
}

/* After the last top-level `then`, `do` or `else` of [a, b), or NULL. */
static const char *headTail(const char *a, const char *b) {
    const char *t = NULL;
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
        else if (d == 0 && (q == a || !wordCh(q[-1]))) {
            if (ciWordAt(q, b, "then")) t = q + 4;
            else if (ciWordAt(q, b, "do")) t = q + 2;
            else if (ciWordAt(q, b, "else")) t = q + 4;
        }
    }
    return t;
}

static bool isHead(int line) {
    const char *a, *b;
    if (!lineCode(line, &a, &b)) return false;
    int k = classify(a, b);
    if (k == PAS_K_IF || k == PAS_K_FOR || k == PAS_K_WHILE || k == PAS_K_ELSE) return true;
    return k == PAS_K_END && kwAt(a, b, "else");
}

/* The last line of the statement that starts at `line`: its `if`, `for`,
 * `while` and `else` heads with the statement or `begin` each hangs from. */
static int chainEnd(int line, int last) {
    int l = line;
    for (int guard = 0; guard < 60; guard++) {
        const char *a, *b;
        if (!lineCode(l, &a, &b)) return l;
        if (isHead(l)) {
            const char *t = headTail(a, b);
            if (!t) return l;
            t = skipSp(t, b);
            if (t >= b) {
                int m = nextCode(l + 1, last);
                if (!m) return l;
                if (kindAt(m) == PAS_K_BEGIN) return m;
                l = m;
                continue;
            }
            if (ciEndsWord(t, b, "begin")) return l;
            l = stmtEnd(l, last);
        } else {
            if (kindAt(l) == PAS_K_BEGIN) return l;
            l = stmtEnd(l, last);
        }
        int m = nextCode(l + 1, last);
        if (m && kindAt(m) == PAS_K_ELSE) {
            l = m;
            continue;
        }
        return l;
    }
    return l;
}

static bool unitText(int from, int to, char *out, size_t n) {
    PBuf o;
    binit(&o, out, n);
    for (int l = from; l <= to; l++) {
        const char *a, *b;
        if (!lineCode(l, &a, &b) || a >= b || isComment(a, b)) continue;
        if (o.u) bput(&o, " ");
        bputn(&o, a, (size_t)(b - a));
    }
    return o.ok;
}

static void addUnit(PProg *pg, int from, int to, int kind, int scope) {
    if (pg->nu >= P_MAXU) return;
    PUnit *u = &pg->u[pg->nu++];
    u->from = from;
    u->to = to;
    u->kind = kind;
    u->scope = scope;
}

/* Braces opened and closed by an Aether line: closes first, as `} else {`. */
static void braceCount(const char *a, const char *b, int *opens, int *closes) {
    *opens = *closes = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '{') (*opens)++;
        else if (*q == '}') {
            if (*opens > 0) (*opens)--;
            else (*closes)++;
        }
    }
}

/* A function's head, Pascal's or Aether's, into a scope. */
static bool parseHead(PProg *pg, const char *a, const char *b, PScope *s) {
    memset(s, 0, sizeof(*s));
    bool aether = startsWord(a, b, "fn");
    bool isFn = ciWordAt(a, b, "function");
    const char *q = skipSp(a + (aether ? 2 : isFn ? 8 : 9), b);
    const char *ne = wordEnd(q, b);
    if (ne == q) return false;
    copyWord(s->name, sizeof(s->name), q, ne);
    q = skipSp(ne, b);
    PBuf pt;
    binit(&pt, s->ptext, sizeof(s->ptext));
    if (q < b && *q == '(') {
        const char *c = matchClose(q, b);
        if (!c) return false;
        const char *pa[16], *pb[16];
        int ng = splitAt(q + 1, c, aether ? ',' : ';', pa, pb, 16);
        if (ng < 0) return false;
        for (int g = 0; g < ng; g++) {
            const char *x = pa[g], *y = pb[g];
            if (!aether) {
                if (ciWordAt(x, y, "const")) x = skipSp(x + 5, y);
                else if (ciWordAt(x, y, "var")) x = skipSp(x + 3, y);
                else if (ciWordAt(x, y, "out")) x = skipSp(x + 3, y);
            }
            const char *col = opAt(x, y, ":");
            if (!col) return false;
            PVar t;
            memset(&t, 0, sizeof(t));
            if (aether) {
                const char *tx = col + 1, *ty = y;
                trim(&tx, &ty);
                copyWord(t.type, sizeof(t.type), tx, ty);
            } else if (!pasType(pg, col + 1, y, &t))
                return false;
            const char *na[16], *nb[16];
            int nn = splitAt(x, col, ',', na, nb, 16);
            if (nn <= 0) return false;
            for (int i = 0; i < nn && s->np < 16; i++) {
                copyWord(s->params[s->np], P_MAXN, na[i], nb[i]);
                bfmt(&pt, "%s%s: %s", s->np ? ", " : "", s->params[s->np], t.type);
                s->np++;
            }
        }
        q = skipSp(c + 1, b);
    }
    if (aether) {
        if (q + 1 < b && q[0] == '-' && q[1] == '>') {
            const char *r = skipSp(q + 2, b), *re = r;
            while (re < b && *re != '{' && *re != ' ') re++;
            copyWord(s->ret, sizeof(s->ret), r, re);
        } else
            snprintf(s->ret, sizeof(s->ret), "Void");
        s->isMain = strcmp(s->name, "main") == 0;
        s->hasResult = !s->isMain && strcmp(s->ret, "Void") != 0;
        return pt.ok;
    }
    if (isFn) {
        if (q >= b || *q != ':') return false;
        const char *r = q + 1, *re = b;
        if (re > r && re[-1] == ';') re--;
        PVar t;
        memset(&t, 0, sizeof(t));
        if (!pasType(pg, r, re, &t)) return false;
        snprintf(s->ret, sizeof(s->ret), "%s", t.type);
        s->hasResult = true;
    } else
        snprintf(s->ret, sizeof(s->ret), "Void");
    return pt.ok;
}

/* `a, b: T;` into the program's declarations. */
static bool addDecls(PProg *pg, const char *a, const char *b, int scope, int line) {
    trim(&a, &b);
    if (b > a && b[-1] == ';') b--;
    if (a >= b) return true;
    const char *col = opAt(a, b, ":");
    if (!col) return false;
    PVar t;
    memset(&t, 0, sizeof(t));
    if (!pasType(pg, col + 1, b, &t)) return false;
    const char *na[16], *nb[16];
    int nn = splitAt(a, col, ',', na, nb, 16);
    if (nn <= 0) return false;
    for (int i = 0; i < nn && pg->nv < P_MAXV; i++) {
        PVar *v = &pg->v[pg->nv++];
        *v = t;
        copyWord(v->name, sizeof(v->name), na[i], nb[i]);
        v->scope = scope;
        v->line = line;
    }
    return true;
}

/* The `a, b: T;` fields from a to b into a record; with lenient, a field
 * whose type is no type (the `field: Type;` of a pasted template) is
 * passed over rather than spoiling the record. */
static bool recFields(PProg *pg, const char *a, const char *b, PRec *r, bool lenient) {
    const char *pa[P_MAXF], *pb[P_MAXF];
    int n = splitAt(a, b, ';', pa, pb, P_MAXF);
    if (n < 0) return false;
    for (int i = 0; i < n; i++) {
        const char *x = pa[i], *y = pb[i];
        trim(&x, &y);
        if (x >= y) continue;
        const char *col = opAt(x, y, ":");
        if (!col) return false;
        PVar t;
        memset(&t, 0, sizeof(t));
        if (!pasType(pg, col + 1, y, &t)) {
            if (lenient) continue;
            return false;
        }
        const char *na[16], *nb[16];
        int nn = splitAt(x, col, ',', na, nb, 16);
        for (int k = 0; k < nn && r->nf < P_MAXF; k++) {
            const char *p = na[k], *q = nb[k];
            trim(&p, &q);
            if (p >= q || wordEnd(p, q) != q) return false;
            bool dup = false;
            for (int f = 0; f < r->nf; f++) dup |= spanIs(p, q, r->fn[f]);
            if (dup) continue;
            copyWord(r->fn[r->nf], P_MAXN, p, q);
            snprintf(r->ft[r->nf], sizeof(r->ft[0]), "%s", t.type);
            r->nf++;
        }
    }
    return true;
}

/* A record, `TItem = record ... end;`, from its unit's text; also one mended
 * part way, `TItem { name: Text; }` above Pascal's field lines and `end;`. */
static bool parseRecord(PProg *pg, const char *a, const char *b, PRec *r) {
    memset(r, 0, sizeof(*r));
    if (ciWordAt(a, b, "type")) a = skipSp(a + 4, b);
    const char *ne = wordEnd(a, b);
    if (ne == a) return false;
    copyWord(r->name, sizeof(r->name), a, ne);
    const char *q = skipSp(ne, b);
    bool eq = q < b && *q == '=';
    if (eq) q = skipSp(q + 1, b);
    if (q < b && *q == '{') {
        const char *c = matchClose(q, b);
        if (!c || !recFields(pg, q + 1, c, r, true)) return false;
        q = c + 1;
    } else if (eq && ciWordAt(q, b, "record")) {
        q += 6;
    } else {
        return false;
    }
    const char *end = kwAt(q, b, "end");
    if (!end || !recFields(pg, q, end, r, false)) return false;
    return r->nf > 0;
}

/* Aether's `type T { a: Int; b: Text; }` into a record. */
static bool parseAeRecord(const char *a, const char *b, PRec *r) {
    memset(r, 0, sizeof(*r));
    const char *q = skipSp(a + 4, b), *ne = wordEnd(q, b);
    if (ne == q) return false;
    copyWord(r->name, sizeof(r->name), q, ne);
    const char *o = strchr(ne, '{');
    if (!o || o >= b) return false;
    const char *c = matchClose(o, b);
    if (!c) return false;
    const char *pa[P_MAXF], *pb[P_MAXF];
    int n = splitAt(o + 1, c, ';', pa, pb, P_MAXF);
    if (n < 0) return false;
    for (int i = 0; i < n && r->nf < P_MAXF; i++) {
        const char *col = opAt(pa[i], pb[i], ":");
        if (!col) continue;
        const char *x = pa[i], *y = col, *tx = col + 1, *ty = pb[i];
        trim(&x, &y);
        trim(&tx, &ty);
        copyWord(r->fn[r->nf], P_MAXN, x, y);
        copyWord(r->ft[r->nf], sizeof(r->ft[0]), tx, ty);
        r->nf++;
    }
    return r->nf > 0;
}

/* The names a scope's body sets: `x :=`, `Val(s, x, c)`, `Result :=`, `let x`. */
static void addAsg(PScope *s, const char *a, const char *b) {
    if (b - a >= P_MAXN) return;
    char nm[P_MAXN];
    copyWord(nm, sizeof(nm), a, b);
    if (!strcasecmp(nm, "result") || !strcmp(nm, s->name)) snprintf(nm, sizeof(nm), "result");
    for (int i = 0; i < s->nasg; i++)
        if (!strcmp(s->asg[i], nm)) return;
    if (s->nasg < P_MAXA) snprintf(s->asg[s->nasg++], P_MAXN, "%s", nm);
}

static void scanAsg(PScope *s, const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (q + 1 < b && q[0] == ':' && q[1] == '=') {
            const char *e = q;
            while (e > a && (e[-1] == ' ' || e[-1] == '\t')) e--;
            const char *w = e;
            while (w > a && wordCh(w[-1])) w--;
            if (w == e) continue;
            const char *p = w;
            while (p > a && (p[-1] == ' ' || p[-1] == '\t')) p--;
            if (p > a && (p[-1] == '.' || p[-1] == ']')) continue;
            if (p - a >= 3 && ciWordAt(p - 3, b, "for") && (p - 3 == a || !wordCh(p[-4]))) continue;
            addAsg(s, w, e);
        }
        if ((q == a || !wordCh(q[-1])) && (ciWordAt(q, b, "val") || startsWord(q, b, "let"))) {
            bool val = ciWordAt(q, b, "val");
            const char *p = skipSp(q + 3, b);
            if (val && p < b && *p == '(') {
                const char *c = matchClose(p, b);
                const char *pa[4], *pb[4];
                if (c && splitAt(p + 1, c, ',', pa, pb, 4) == 3) addAsg(s, pa[1], wordEnd(pa[1], pb[1]));
            } else if (!val && p < b && *p == '(') {
                const char *c = matchClose(p, b);
                const char *pa[8], *pb[8];
                int n = c ? splitAt(p + 1, c, ',', pa, pb, 8) : 0;
                for (int i = 0; i < n; i++) addAsg(s, pa[i], wordEnd(pa[i], pb[i]));
            } else if (!val) {
                const char *e = wordEnd(p, b);
                if (e > p) addAsg(s, p, e);
            }
        }
    }
}

static bool scanProgram(PProg *pg) {
    int n = pg->lines;
    enum { PAS_M_TOP, PAS_M_TYPE, PAS_M_CONST };
    int mode = PAS_M_TOP, pendKw = 0, scope = -1;
    int gs[128], ng = 0; /* the braces each open group holds */
    for (int l = 1; l <= n;) {
        const char *a, *b;
        int k = kindAt(l);
        if (k == PAS_K_BLANK) {
            l++;
            continue;
        }
        lineCode(l, &a, &b);
        if (ng == 0) {
            scope = -1;
            /* a record told as Aether's `type T { ... }` above the `end;` that
             * closed Pascal's: the braces close it now */
            if (k == PAS_K_END && pg->nu > 0 && !kwAt(a, b, "else")) {
                PUnit *pu = &pg->u[pg->nu - 1];
                const char *pa, *pb;
                if (pu->kind == PAS_U_AETOP && pu->from == pu->to && lineCode(pu->from, &pa, &pb) &&
                    startsWord(pa, pb, "type") && pb > pa && pb[-1] == '}') {
                    addUnit(pg, l, l, PAS_U_STRAY, -1);
                    mode = PAS_M_TOP;
                    l++;
                    continue;
                }
            }
            if (k == PAS_K_PROGRAM || k == PAS_K_USES) {
                addUnit(pg, l, l, PAS_U_SKIP, -1);
                mode = PAS_M_TOP;
                l++;
                continue;
            }
            if (k == PAS_K_TYPE || k == PAS_K_CONST) {
                mode = k == PAS_K_TYPE ? PAS_M_TYPE : PAS_M_CONST;
                const char *r = skipSp(a + (k == PAS_K_TYPE ? 4 : 5), b);
                if (r >= b) {
                    pendKw = l;
                    l++;
                    continue;
                }
                pendKw = 0;
            }
            if (k == PAS_K_VAR) {
                int e = l;
                for (int m = nextCode(l + 1, n); m && kindAt(m) == PAS_K_STMT; m = nextCode(m + 1, n)) e = m;
                addUnit(pg, l, e, PAS_U_VAR, -1);
                mode = PAS_M_TOP;
                l = e + 1;
                continue;
            }
            if (k == PAS_K_FUNC) {
                int e = l, m;
                for (m = nextCode(l + 1, n); m; m = nextCode(m + 1, n)) {
                    int km = kindAt(m);
                    if (km == PAS_K_BEGIN) break;
                    if (km != PAS_K_VAR && km != PAS_K_CONST && km != PAS_K_STMT) {
                        m = 0;
                        break;
                    }
                    e = m;
                }
                if (!m || pg->ns >= P_MAXS) {
                    addUnit(pg, l, e, PAS_U_SKIP, -1);
                    l = e + 1;
                    continue;
                }
                PScope *s = &pg->s[pg->ns];
                if (!parseHead(pg, a, b, s)) {
                    addUnit(pg, l, m, PAS_U_SKIP, -1);
                    l = m + 1;
                    continue;
                }
                scope = pg->ns++;
                for (int x = l + 1; x < m; x++) {
                    const char *xa, *xb;
                    if (!lineCode(x, &xa, &xb) || xa >= xb) continue;
                    int kx = classify(xa, xb);
                    if (kx == PAS_K_VAR) xa = skipSp(xa + 3, xb);
                    if (kx == PAS_K_VAR || kx == PAS_K_STMT) addDecls(pg, xa, xb, scope, x);
                }
                addUnit(pg, l, m, PAS_U_FHEAD, scope);
                gs[ng++] = 1;
                mode = PAS_M_TOP;
                l = m + 1;
                continue;
            }
            if (k == PAS_K_BEGIN) {
                if (pg->ns >= P_MAXS) return false;
                PScope *s = &pg->s[pg->ns];
                memset(s, 0, sizeof(*s));
                snprintf(s->name, sizeof(s->name), "main");
                snprintf(s->ret, sizeof(s->ret), "Void");
                s->isMain = true;
                scope = pg->ns++;
                addUnit(pg, l, l, PAS_U_MAIN, scope);
                gs[ng++] = 1;
                mode = PAS_M_TOP;
                l++;
                continue;
            }
            if (mode == PAS_M_TYPE && (k == PAS_K_AE || k == PAS_K_STMT) && memchr(a, '{', (size_t)(b - a)) &&
                !kwAt(a, b, "end") && l < n) {
                /* `TItem { field: Type; }` above Pascal's field lines and
                 * `end;`: a record mended part way */
                const char *fa, *fb;
                int e = 0;
                if (lineCode(l + 1, &fa, &fb) && opAt(fa, fb, ":") && fb > fa && fb[-1] == ';' &&
                    !memchr(fa, '{', (size_t)(fb - fa))) {
                    for (int m = l + 1; m <= n && m <= l + P_MAXF + 1; m++)
                        if (kindAt(m) == PAS_K_END) {
                            e = m;
                            break;
                        }
                }
                if (e) {
                    addUnit(pg, pendKw ? pendKw : l, e, PAS_U_TYPE, -1);
                    pendKw = 0;
                    l = e + 1;
                    continue;
                }
            }
            if (k == PAS_K_AE) {
                int opens, closes;
                if (startsWord(a, b, "fn") && pg->ns < P_MAXS) {
                    PScope *s = &pg->s[pg->ns];
                    if (parseHead(pg, a, b, s)) {
                        scope = pg->ns++;
                        addUnit(pg, l, l, PAS_U_AEHEAD, scope);
                        braceCount(a, b, &opens, &closes);
                        if (opens > 0 && ng < 128) gs[ng++] = opens;
                        mode = PAS_M_TOP;
                        l++;
                        continue;
                    }
                }
                int e = l;
                braceCount(a, b, &opens, &closes);
                int bal = opens;
                while (bal > 0 && e < n) {
                    e++;
                    const char *ea, *eb;
                    if (!lineCode(e, &ea, &eb)) break;
                    braceCount(ea, eb, &opens, &closes);
                    bal += opens - closes;
                }
                addUnit(pg, l, e, PAS_U_AETOP, -1);
                l = e + 1;
                continue;
            }
            if (mode == PAS_M_TYPE && k == PAS_K_STMT) {
                int e = l;
                if (kwAt(a, b, "record") && !kwAt(a, b, "end")) {
                    for (int m = l + 1; m <= n; m++) {
                        if (kindAt(m) == PAS_K_END) {
                            e = m;
                            break;
                        }
                    }
                }
                addUnit(pg, pendKw ? pendKw : l, e, PAS_U_TYPE, -1);
                pendKw = 0;
                l = e + 1;
                continue;
            }
            if (mode == PAS_M_TYPE && k == PAS_K_TYPE) {
                addUnit(pg, l, l, PAS_U_TYPE, -1);
                l++;
                continue;
            }
            if (mode == PAS_M_CONST && (k == PAS_K_STMT || k == PAS_K_CONST)) {
                int e = l, d = 0;
                for (int m = l; m <= n; m++) {
                    const char *ma, *mb;
                    if (!lineCode(m, &ma, &mb)) break;
                    for (const char *q = ma; q < mb; q++) {
                        if (*q == '\'' || *q == '"') {
                            q = skipStr(q, mb);
                            continue;
                        }
                        if (*q == '(' || *q == '[') d++;
                        else if (*q == ')' || *q == ']') d--;
                    }
                    e = m;
                    if (d <= 0 && mb > ma && mb[-1] == ';') break;
                }
                addUnit(pg, pendKw ? pendKw : l, e, PAS_U_CONST, -1);
                pendKw = 0;
                l = e + 1;
                continue;
            }
            addUnit(pg, l, l, PAS_U_SKIP, -1);
            l++;
            continue;
        }
        /* a body */
        /* a lone `{` below a line that opens its block already: a `begin`
         * told to go and put back as `{` (round 1084) */
        if (k == PAS_K_AE && b - a == 1 && *a == '{' && pg->nu > 0) {
            PUnit *pu = &pg->u[pg->nu - 1];
            const char *pa, *pb;
            if ((pu->kind == PAS_U_AE || pu->kind == PAS_U_AEHEAD) && lineCode(pu->to, &pa, &pb) && pb > pa &&
                pb[-1] == '{') {
                addUnit(pg, l, l, PAS_U_STRAY, scope);
                l++;
                continue;
            }
        }
        if (k == PAS_K_AE) {
            int opens, closes;
            braceCount(a, b, &opens, &closes);
            for (int c = 0; c < closes && ng > 0; c++)
                if (--gs[ng - 1] <= 0) ng--;
            if (opens > 0 && ng < 128) gs[ng++] = opens;
            addUnit(pg, l, l, PAS_U_AE, scope);
            l++;
            continue;
        }
        if (k == PAS_K_END || k == PAS_K_ENDDOT) {
            int e = l;
            if (k == PAS_K_END) {
                if (kwAt(a, b, "else"))
                    e = chainEnd(l, n);
                else {
                    int m = nextCode(l + 1, n);
                    if (m && kindAt(m) == PAS_K_ELSE) e = chainEnd(m, n);
                }
            }
            if (ng > 0) ng--;
            if (e > l) {
                const char *ea, *eb;
                if (lineCode(e, &ea, &eb) && ciEndsWord(ea, eb, "begin") && ng < 128) gs[ng++] = 1;
            }
            addUnit(pg, l, e, PAS_U_END, scope);
            l = e + 1;
            continue;
        }
        if (k == PAS_K_REPEAT) {
            if (ng < 128) gs[ng++] = 1;
            addUnit(pg, l, l, PAS_U_REPEAT, scope);
            l++;
            continue;
        }
        if (k == PAS_K_UNTIL) {
            if (ng > 0) ng--;
            int e = stmtEnd(l, n);
            addUnit(pg, l, e, PAS_U_UNTIL, scope);
            l = e + 1;
            continue;
        }
        /* a `begin` left below the line told for its head, which opens the
         * block with `{` now (round 1083: `fn FindItem(...) {` above it) */
        if (k == PAS_K_BEGIN && ciSpanIs(a, b, "begin") && pg->nu > 0) {
            PUnit *pu = &pg->u[pg->nu - 1];
            const char *pa, *pb;
            if ((pu->kind == PAS_U_AE || pu->kind == PAS_U_AEHEAD) && lineCode(pu->to, &pa, &pb) && pb > pa &&
                pb[-1] == '{') {
                addUnit(pg, l, l, PAS_U_STRAY, scope);
                l++;
                continue;
            }
        }
        if (k == PAS_K_IF || k == PAS_K_FOR || k == PAS_K_WHILE || k == PAS_K_ELSE || k == PAS_K_BEGIN || k == PAS_K_STMT) {
            int e = chainEnd(l, n);
            const char *ea, *eb;
            if (lineCode(e, &ea, &eb) && ciEndsWord(ea, eb, "begin") && ng < 128) gs[ng++] = 1;
            addUnit(pg, l, e, PAS_U_STMT, scope);
            l = e + 1;
            continue;
        }
        addUnit(pg, l, l, PAS_U_SKIP, scope);
        l++;
    }
    return true;
}

/* Records, constants, variables and what each scope sets. */
static void collectDecls(PProg *pg) {
    char txt[6000];
    for (int i = 0; i < pg->nu; i++) {
        PUnit *u = &pg->u[i];
        if (!unitText(u->from, u->to, txt, sizeof(txt))) continue;
        const char *a = txt, *b = txt + strlen(txt);
        if (u->kind == PAS_U_TYPE && pg->nr < P_MAXR) {
            if (parseRecord(pg, a, b, &pg->r[pg->nr])) pg->nr++;
        } else if (u->kind == PAS_U_AETOP && startsWord(a, b, "type") && pg->nr < P_MAXR) {
            if (parseAeRecord(a, b, &pg->r[pg->nr])) pg->nr++;
        }
    }
    for (int i = 0; i < pg->nu; i++) {
        PUnit *u = &pg->u[i];
        if (u->kind == PAS_U_VAR) {
            for (int l = u->from; l <= u->to; l++) {
                const char *a, *b;
                if (!lineCode(l, &a, &b) || a >= b) continue;
                if (ciWordAt(a, b, "var")) a = skipSp(a + 3, b);
                addDecls(pg, a, b, -1, l);
            }
        } else if (u->kind == PAS_U_CONST && pg->nv < P_MAXV) {
            if (!unitText(u->from, u->to, txt, sizeof(txt))) continue;
            const char *a = txt, *b = txt + strlen(txt);
            if (ciWordAt(a, b, "const")) a = skipSp(a + 5, b);
            const char *ne = wordEnd(a, b);
            if (ne == a) continue;
            PVar *v = &pg->v[pg->nv];
            memset(v, 0, sizeof(*v));
            copyWord(v->name, sizeof(v->name), a, ne);
            v->scope = -2;
            v->lo = -1;
            const char *q = skipSp(ne, b);
            if (q < b && *q == ':') {
                const char *eq = opAt(q, b, "=");
                if (!eq || !pasType(pg, q + 1, eq, v)) continue;
            }
            v->line = u->from;
            pg->nv++;
        } else if (u->kind == PAS_U_AETOP) {
            if (!unitText(u->from, u->to, txt, sizeof(txt))) continue;
            /* each `let` of the line: `let items: TItem[] = [...]; let n = 0;` */
            const char *sa[32], *sb[32];
            int nseg = splitAt(txt, txt + strlen(txt), ';', sa, sb, 32);
            for (int si = 0; si < nseg && pg->nv < P_MAXV; si++) {
                const char *a = sa[si], *b = sb[si];
                if (!startsWord(a, b, "let")) continue;
                const char *q = skipSp(a + 3, b), *ne = wordEnd(q, b);
                if (ne == q) continue;
                PVar *v = &pg->v[pg->nv];
                memset(v, 0, sizeof(*v));
                copyWord(v->name, sizeof(v->name), q, ne);
                v->scope = -3;
                v->lo = -1;
                q = skipSp(ne, b);
                if (q < b && *q == ':') {
                    const char *eq = opAt(q, b, "=");
                    const char *tx = q + 1, *ty = eq ? eq : b;
                    trim(&tx, &ty);
                    copyWord(v->type, sizeof(v->type), tx, ty);
                    size_t tl = strlen(v->type);
                    if (tl > 2 && !strcmp(v->type + tl - 2, "[]")) {
                        copyWord(v->elem, sizeof(v->elem), v->type, v->type + tl - 2);
                        v->isRec = findRec(pg, v->elem, v->elem + strlen(v->elem)) != NULL;
                        const char *init = eq ? skipSp(eq + 1, b) : b;
                        v->lo = (init + 5 < b && init[0] == '[' && !strncmp(skipSp(init + 1, b), "new ", 4)) ? 1 : 0;
                    }
                }
                v->line = u->from;
                pg->nv++;
            }
        }
    }
    for (int i = 0; i < pg->nu; i++) {
        PUnit *u = &pg->u[i];
        if (u->scope < 0 || u->kind == PAS_U_FHEAD) continue;
        for (int l = u->from; l <= u->to; l++) {
            const char *a, *b;
            if (lineCode(l, &a, &b)) scanAsg(&pg->s[u->scope], a, b);
        }
    }
    /* the program's variables a function reads */
    for (int i = 0; i < pg->nv; i++) {
        PVar *v = &pg->v[i];
        if (v->scope != -1) continue;
        for (int k = 0; k < pg->nu && !v->fnUsed; k++) {
            PUnit *u = &pg->u[k];
            if (u->scope < 0 || pg->s[u->scope].isMain) continue;
            PScope *s = &pg->s[u->scope];
            bool own = findVar(pg, v->name, u->scope) != NULL;
            for (int p = 0; p < s->np; p++)
                if (!strcmp(s->params[p], v->name)) own = true;
            if (own) continue;
            for (int l = u->from; l <= u->to && !v->fnUsed; l++) {
                const char *a, *b;
                if (!lineCode(l, &a, &b)) continue;
                if (u->kind == PAS_U_FHEAD && l == u->from) continue;
                size_t nl = strlen(v->name);
                for (const char *q = a; q + nl <= b; q++) {
                    if (*q == '\'' || *q == '"') {
                        q = skipStr(q, b);
                        continue;
                    }
                    if ((q == a || (!wordCh(q[-1]) && q[-1] != '.')) && !strncmp(q, v->name, nl) &&
                        (q + nl == b || !wordCh(q[nl]))) {
                        v->fnUsed = true;
                        break;
                    }
                }
            }
        }
    }
}

/* ---- the walk: frames, names and the translation ---- */

#define W_MAXD 128
#define W_MAXN 400

typedef struct {
    PProg *pg;
    int depth;
    int fg[W_MAXD];   /* each frame's group */
    int fl[W_MAXD];   /* the line that opened each frame */
    bool fa[W_MAXD];  /* opened by a `{` on the program's own Aether line */
    int ngid;
    char dn[W_MAXN][P_MAXN];
    int dd[W_MAXN];
    int nd;
    int scope;
    bool collect;
    /* names read outside the block that set them: scope and name */
    int ls[64];
    char ln[64][P_MAXN];
    int nl;
    char codeVar[P_MAXN];
    char okName[16];
    int unit;         /* the unit being translated */
    unsigned forms;
    int closedFrom;   /* an `end`'s opener line */
    int closedCount;
    int also[8];      /* the lines of the blocks an `end` also closes */
    int nalso;
    int alsoNext;     /* the line indented back out of them */
} PW;

static void pushFrame(PW *w, int gid, int line) {
    if (w->depth >= W_MAXD - 1) return;
    w->depth++;
    w->fg[w->depth] = gid;
    w->fl[w->depth] = line;
    w->fa[w->depth] = false;
}

static void popFrame(PW *w) {
    if (w->depth <= 0) return;
    w->depth--;
    while (w->nd > 0 && w->dd[w->nd - 1] > w->depth) w->nd--;
}

/* The frames under an `end`'s own k that its line closes too: blocks the program's
 * own Aether lines opened, each for a `for ... do` or an `if ... then` with no
 * `begin` of its own (round 1113), which the indentation shows end here: the
 * `end` sits deeper than their lines, and the next line is indented back out of
 * them. A function's own frame is never one. */
static int endsAlso(PW *w, int k, int endLine, int lastLine) {
    w->nalso = 0;
    int ei = lineIndent(endLine), nl = nextCodeLine(lastLine);
    const char *a, *b;
    if (ei < 0 || !nl || !lineCode(nl, &a, &b) || a >= b) return 0;
    if (*a == '}' || ciWordAt(a, b, "end") || ciWordAt(a, b, "else") || ciWordAt(a, b, "until")) return 0;
    int ni = lineIndent(nl);
    for (int d = w->depth - k; d > 1 && w->fa[d] && w->nalso < 8; d--) {
        int fi = lineIndent(w->fl[d]);
        if (fi < 0 || fi >= ei || fi < ni) break;
        w->also[w->nalso++] = w->fl[d];
    }
    w->alsoNext = nl;
    return w->nalso;
}

static void declare(PW *w, const char *a, const char *b) {
    if (w->nd >= W_MAXN || b - a >= P_MAXN) return;
    copyWord(w->dn[w->nd], P_MAXN, a, b);
    w->dd[w->nd] = w->depth;
    w->nd++;
}

static bool isLoose(PW *w, int scope, const char *name) {
    for (int i = 0; i < w->nl; i++)
        if (w->ls[i] == scope && !strcmp(w->ln[i], name)) return true;
    return false;
}

static bool visibleName(PW *w, const char *name) {
    for (int i = w->nd - 1; i >= 0; i--)
        if (!strcmp(w->dn[i], name)) return true;
    PProg *pg = w->pg;
    for (int i = 0; i < pg->nv; i++) {
        PVar *v = &pg->v[i];
        if (strcmp(v->name, name)) continue;
        if (v->scope == -2 || v->scope == -3) return true;
        if (v->scope == -1 && (v->fnUsed || (!w->collect && v->loose))) return true;
    }
    if (w->scope >= 0) {
        PScope *s = &pg->s[w->scope];
        for (int p = 0; p < s->np; p++)
            if (!strcmp(s->params[p], name)) return true;
        if (!w->collect && !s->isMain && isLoose(w, w->scope, name)) return true;
    }
    return false;
}

static const char kRes[] = "result";

static bool setInScope(PW *w, const char *name) {
    if (w->scope < 0) return false;
    PScope *s = &w->pg->s[w->scope];
    for (int i = 0; i < s->nasg; i++)
        if (!strcmp(s->asg[i], name)) return true;
    return false;
}

/* A read of `name`: in the first walk, one outside the block that set it. */
static void useName(PW *w, const char *a, const char *b) {
    if (!w->collect || w->scope < 0 || b - a >= P_MAXN) return;
    char nm[P_MAXN];
    copyWord(nm, sizeof(nm), a, b);
    if (!setInScope(w, nm) || visibleName(w, nm) || isLoose(w, w->scope, nm) || w->nl >= 64) return;
    w->ls[w->nl] = w->scope;
    snprintf(w->ln[w->nl], P_MAXN, "%s", nm);
    w->nl++;
}

enum {
    PF_ASSIGN = 1u << 0,
    PF_BEGIN = 1u << 1,
    PF_IF = 1u << 2,
    PF_FOR = 1u << 3,
    PF_WHILE = 1u << 4,
    PF_REPEAT = 1u << 5,
    PF_WRITE = 1u << 6,
    PF_INC = 1u << 7,
    PF_POS = 1u << 8,
    PF_COPY = 1u << 9,
    PF_LEN = 1u << 10,
    PF_VAL = 1u << 11,
    PF_CONV = 1u << 12,
    PF_RESULT = 1u << 13,
    PF_EXIT = 1u << 14,
    PF_STR = 1u << 15,
    PF_OPS = 1u << 16,
};

static bool xExpr(PW *w, PBuf *o, const char *a, const char *b);

/* A known array whose Pascal indexes start at 1. */
static PVar *arrayFrom1(PW *w, const char *a, const char *b) {
    trim(&a, &b);
    if (wordEnd(a, b) != b) return NULL;
    for (int i = 0; i < w->pg->nv; i++) {
        PVar *v = &w->pg->v[i];
        if (spanIs(a, b, v->name) && v->lo == 1) return v;
    }
    return NULL;
}

/* `x + 1` and `length(x) - 1` need parentheses beside a `*`, `/`, `%`, a
 * `-` before them or a `!`. */
static bool needParens(const char *prevOp, const char *next, const char *b) {
    if (!strcmp(prevOp, "*") || !strcmp(prevOp, "/") || !strcmp(prevOp, "%") || !strcmp(prevOp, "-") ||
        !strcmp(prevOp, "!") || !strcmp(prevOp, "div"))
        return true;
    next = skipSp(next, b);
    if (next < b && (*next == '*' || *next == '/' || *next == '.' || *next == '['))
        return true;
    return next < b && (ciWordAt(next, b, "mod") || ciWordAt(next, b, "div"));
}

/* `s` as the receiver of a slice: a name, an index or a field, else in parentheses. */
static bool xOperand(PW *w, PBuf *o, const char *a, const char *b) {
    trim(&a, &b);
    bool simple = true;
    for (const char *q = a; q < b; q++) {
        if (*q == '[') {
            const char *c = matchClose(q, b);
            if (!c) return false;
            q = c;
            continue;
        }
        if (!wordCh(*q) && *q != '.') simple = false;
    }
    if (!simple) bput(o, "(");
    if (!xExpr(w, o, a, b)) return false;
    if (!simple) bput(o, ")");
    return true;
}

/* A start index, 1-based, as 0-based: `1` is `0`, `p + 1` is `p`. */
static bool xIndex0(PW *w, PBuf *o, const char *a, const char *b) {
    char t[600];
    PBuf tb;
    binit(&tb, t, sizeof(t));
    if (!xExpr(w, &tb, a, b) || !tb.ok) return false;
    size_t l = strlen(t);
    if (!strcmp(t, "1")) bput(o, "0");
    else if (l > 4 && !strcmp(t + l - 4, " + 1")) bputn(o, t, l - 4);
    else {
        char *e;
        long v = strtol(t, &e, 10);
        if (!*e && t[0]) bfmt(o, "%ld", hintMinus(v, 1));
        else bfmt(o, "%s - 1", t);
    }
    return true;
}

static bool xCall(PW *w, PBuf *o, const char *n0, const char *n1, const char *open, const char *close,
                  const char *prevOp, const char *b) {
    const char *pa[16], *pb[16];
    int na = splitAt(open + 1, close, ',', pa, pb, 16);
    if (na < 0) return false;
    bool paren = needParens(prevOp, close + 1, b);
    if (ciSpanIs(n0, n1, "pos") && na == 2) {
        w->forms |= PF_POS;
        if (paren) bput(o, "(");
        bput(o, "index_of(");
        if (!xExpr(w, o, pa[1], pb[1])) return false;
        bput(o, ", ");
        if (!xExpr(w, o, pa[0], pb[0])) return false;
        bput(o, ") + 1");
        if (paren) bput(o, ")");
        return true;
    }
    if (ciSpanIs(n0, n1, "copy") && na == 3) {
        w->forms |= PF_COPY;
        if (!xOperand(w, o, pa[0], pb[0])) return false;
        bput(o, "[");
        char i0[600];
        PBuf ib;
        binit(&ib, i0, sizeof(i0));
        if (!xIndex0(w, &ib, pa[1], pb[1]) || !ib.ok) return false;
        bput(o, i0);
        bput(o, "..");
        if (strcmp(i0, "0")) bfmt(o, "%s + ", i0);
        if (!xExpr(w, o, pa[2], pb[2])) return false;
        bput(o, "]");
        return true;
    }
    if ((ciSpanIs(n0, n1, "length") || ciSpanIs(n0, n1, "high")) && na == 1) {
        w->forms |= PF_LEN;
        bool high = ciSpanIs(n0, n1, "high");
        bool from1 = !high && arrayFrom1(w, pa[0], pb[0]);
        if ((high || from1) && paren) bput(o, "(");
        bput(o, "length(");
        if (!xExpr(w, o, pa[0], pb[0])) return false;
        bput(o, ")");
        if (high || from1) bput(o, " - 1");
        if ((high || from1) && paren) bput(o, ")");
        return true;
    }
    if (ciSpanIs(n0, n1, "low") && na == 1) {
        bput(o, arrayFrom1(w, pa[0], pb[0]) ? "1" : "0");
        return true;
    }
    static const struct {
        const char *p, *ae;
    } kConv[] = {{"inttostr", "int_to_text"}, {"floattostr", "real_to_text"}, {"strtoint", "parse_int"},
                 {"uppercase", "upper"},      {"lowercase", "lower"},         {"trim", "trim"},
                 {"abs", "abs"},              {"sqrt", "sqrt"},               {"strtofloat", "parse_float"},
                 {"trunc", "trunc"},          {NULL, NULL}};
    for (int i = 0; kConv[i].p; i++)
        if (ciSpanIs(n0, n1, kConv[i].p)) {
            if (i < 3) w->forms |= PF_CONV;
            bfmt(o, "%s(", kConv[i].ae);
            for (int k = 0; k < na; k++) {
                if (k) bput(o, ", ");
                if (!xExpr(w, o, pa[k], pb[k])) return false;
            }
            bput(o, ")");
            return true;
        }
    static const char *const kNo[] = {"inc",  "dec",    "val",    "writeln", "write", "readln", "read",
                                "exit", "ord",    "chr",    "succ",    "pred",  "round",
                                "str",  "format", "random", "setlength", NULL};
    for (int i = 0; kNo[i]; i++)
        if (ciSpanIs(n0, n1, kNo[i])) return false;
    bputn(o, n0, (size_t)(n1 - n0));
    bput(o, "(");
    for (int k = 0; k < na; k++) {
        if (k) bput(o, ", ");
        if (!xExpr(w, o, pa[k], pb[k])) return false;
    }
    bput(o, ")");
    return true;
}

static bool xExpr(PW *w, PBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return false;
    char prevOp[4] = "";
    bool space = false;
    for (const char *q = a; q < b;) {
        if (*q == ' ' || *q == '\t') {
            space = true;
            q++;
            continue;
        }
        if (space && o->u && o->s[o->u - 1] != '!' && o->s[o->u - 1] != '(' && o->s[o->u - 1] != '[') bput(o, " ");
        space = false;
        if (*q == '\'') {
            w->forms |= PF_STR;
            const char *e = skipStr(q, b);
            if (e >= b) return false;
            bput(o, "\"");
            for (const char *c = q + 1; c < e; c++) {
                if (*c == '\'' && c + 1 < e && c[1] == '\'') {
                    bput(o, "'");
                    c++;
                } else if (*c == '"' || *c == '\\') {
                    char t[3] = {'\\', *c, 0};
                    bput(o, t);
                } else
                    bputn(o, c, 1);
            }
            bput(o, "\"");
            q = e + 1;
            prevOp[0] = '\0';
            continue;
        }
        if (*q == '"') {
            const char *e = skipStr(q, b);
            if (e >= b) return false;
            bputn(o, q, (size_t)(e + 1 - q));
            q = e + 1;
            prevOp[0] = '\0';
            continue;
        }
        if (isdigit((unsigned char)*q)) {
            const char *e = q;
            while (e < b && isdigit((unsigned char)*e)) e++;
            if (e + 1 < b && *e == '.' && isdigit((unsigned char)e[1])) {
                e++;
                while (e < b && isdigit((unsigned char)*e)) e++;
            }
            bputn(o, q, (size_t)(e - q));
            q = e;
            prevOp[0] = '\0';
            continue;
        }
        if (isalpha((unsigned char)*q) || *q == '_') {
            const char *e = wordEnd(q, b);
            if (ciSpanIs(q, e, "and") || ciSpanIs(q, e, "or") || ciSpanIs(q, e, "mod") || ciSpanIs(q, e, "div")) {
                bool and = ciSpanIs(q, e, "and"), or = ciSpanIs(q, e, "or");
                w->forms |= PF_OPS;
                /* Aether's `div` is Pascal's, and its `/` is a real division as Pascal's is */
                const char *op = and ? "&&" : or ? "||" : ciSpanIs(q, e, "mod") ? "%" : "div";
                bput(o, op);
                snprintf(prevOp, sizeof(prevOp), "%s", op);
                q = e;
                continue;
            }
            if (ciSpanIs(q, e, "not")) {
                w->forms |= PF_OPS;
                bput(o, "!");
                snprintf(prevOp, sizeof(prevOp), "!");
                q = skipSp(e, b);
                continue;
            }
            if (ciSpanIs(q, e, "in") || ciSpanIs(q, e, "nil") || ciSpanIs(q, e, "xor") || ciSpanIs(q, e, "shl") ||
                ciSpanIs(q, e, "shr") || ciSpanIs(q, e, "then") || ciSpanIs(q, e, "do") || ciSpanIs(q, e, "else"))
                return false;
            if (ciSpanIs(q, e, "true") || ciSpanIs(q, e, "false")) {
                bput(o, ciSpanIs(q, e, "true") ? "true" : "false");
                q = e;
                prevOp[0] = '\0';
                continue;
            }
            const char *p = skipSp(e, b);
            if (p < b && *p == '(') {
                const char *c = matchClose(p, b);
                if (!c) return false;
                if (!xCall(w, o, q, e, p, c, prevOp, b)) return false;
                q = c + 1;
                prevOp[0] = '\0';
                continue;
            }
            /* `code <> 0` after `Val(s, v, code)` is `!ok`; after the `Val` line
             * is Aether's already, the name read against 0 that nothing sets */
            if (w->codeVar[0] == '\x01' && e - q < P_MAXN) {
                char nm[P_MAXN];
                copyWord(nm, sizeof(nm), q, e);
                const char *r = skipSp(e, b);
                if (!visibleName(w, nm) && !setInScope(w, nm) && r < b && (*r == '<' || *r == '=' || *r == '>'))
                    snprintf(w->codeVar, sizeof(w->codeVar), "%s", nm);
            }
            if (w->codeVar[0] && spanIs(q, e, w->codeVar)) {
                const char *r = skipSp(e, b);
                bool ne = r + 1 < b && r[0] == '<' && r[1] == '>';
                bool eq = r < b && r[0] == '=';
                bool gt = r < b && r[0] == '>' && !(r + 1 < b && r[1] == '=');
                const char *z = skipSp(r + (ne ? 2 : 1), b);
                if ((ne || eq || gt) && z < b && *z == '0' && (z + 1 == b || !wordCh(z[1]))) {
                    bfmt(o, "%s%s", eq ? "" : "!", w->okName);
                    q = z + 1;
                    prevOp[0] = '\0';
                    continue;
                }
                return false;
            }
            PScope *s = w->scope >= 0 ? &w->pg->s[w->scope] : NULL;
            if (s && s->hasResult && (ciSpanIs(q, e, "result") || spanIs(q, e, s->name))) {
                w->forms |= PF_RESULT;
                bput(o, "result");
                useName(w, kRes, kRes + 6);
                q = e;
                prevOp[0] = '\0';
                continue;
            }
            useName(w, q, e);
            bputn(o, q, (size_t)(e - q));
            q = e;
            prevOp[0] = '\0';
            continue;
        }
        if (*q == '.') {
            const char *e = wordEnd(q + 1, b);
            if (e == q + 1) return false;
            bputn(o, q, (size_t)(e - q));
            q = e;
            continue;
        }
        if (*q == '(' || *q == '[') {
            const char *c = matchClose(q, b);
            if (!c) return false;
            if (*q == '(') {
                bput(o, "(");
                if (!xExpr(w, o, q + 1, c)) return false;
                bput(o, ")");
            } else {
                const char *pa[8], *pb[8];
                int n = splitAt(q + 1, c, ',', pa, pb, 8);
                if (n <= 0) return false;
                for (int i = 0; i < n; i++) {
                    bput(o, i ? "][" : "[");
                    if (!xExpr(w, o, pa[i], pb[i])) return false;
                }
                bput(o, "]");
            }
            q = c + 1;
            prevOp[0] = '\0';
            continue;
        }
        if (q + 1 < b && q[0] == ':' && q[1] == '=') return false;
        if (q + 1 < b && q[0] == '<' && q[1] == '>') {
            w->forms |= PF_OPS;
            bput(o, "!=");
            snprintf(prevOp, sizeof(prevOp), "!=");
            q += 2;
            continue;
        }
        if (q + 1 < b && (q[0] == '<' || q[0] == '>') && q[1] == '=') {
            bputn(o, q, 2);
            snprintf(prevOp, sizeof(prevOp), "%.2s", q);
            q += 2;
            continue;
        }
        if (*q == '=') {
            w->forms |= PF_OPS;
            bput(o, "==");
            snprintf(prevOp, sizeof(prevOp), "==");
            q++;
            continue;
        }
        if (strchr("<>+-*/,", *q)) {
            bputn(o, q, 1);
            snprintf(prevOp, sizeof(prevOp), "%c", *q);
            q++;
            continue;
        }
        return false;
    }
    return o->ok;
}

/* The bound after `to`, one past: `n` is `n + 1`, `n - 1` is `n`. */
static bool xUpper(PW *w, PBuf *o, const char *a, const char *b) {
    char t[600];
    PBuf tb;
    binit(&tb, t, sizeof(t));
    if (!xExpr(w, &tb, a, b) || !tb.ok) return false;
    size_t l = strlen(t);
    char *e;
    long v = strtol(t, &e, 10);
    if (!*e && t[0]) bfmt(o, "%ld", hintPlus(v, 1));
    else if (l > 4 && !strcmp(t + l - 4, " - 1")) bputn(o, t, l - 4);
    else bfmt(o, "%s + 1", t);
    return true;
}

static bool xStmt(PW *w, PBuf *o, const char **pp, const char *b, int gid, bool *open);

/* A head's body: a `begin` left open, an inline `begin ... end`, or a statement. */
static bool xBody(PW *w, PBuf *o, const char **pp, const char *b, int gid, bool *open) {
    const char *p = skipSp(*pp, b);
    *open = false;
    if (p >= b) {
        *open = true;
        *pp = p;
        return true;
    }
    if (ciWordAt(p, b, "begin")) {
        w->forms |= PF_BEGIN;
        p = skipSp(p + 5, b);
        for (;;) {
            p = skipSp(p, b);
            if (p >= b) {
                *open = true;
                *pp = p;
                return true;
            }
            if (*p == ';') {
                p++;
                continue;
            }
            if (ciWordAt(p, b, "end")) {
                p = skipSp(p + 3, b);
                if (p < b && *p == ';') p++;
                *pp = p;
                return true;
            }
            bput(o, " ");
            bool op = false;
            if (!xStmt(w, o, &p, b, gid, &op) || op) return false;
        }
    }
    bput(o, " ");
    return xStmt(w, o, pp, b, gid, open);
}

/* The end of a simple statement: a top-level `;`, `else` or `end`. */
static const char *stmtStop(const char *p, const char *b) {
    int d = 0;
    for (const char *q = p; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
        else if (d == 0 && *q == ';') return q;
        else if (d == 0 && (q == p || !wordCh(q[-1])) && (ciWordAt(q, b, "else") || ciWordAt(q, b, "end")))
            return q;
    }
    return b;
}

/* A record array grown where `Inc(n)` counts one more: `items[n]` or
 * `j := n` then `items[j]` within the next lines. */
static PVar *grownArray(PW *w, const char *nm) {
    PUnit *u = &w->pg->u[w->unit];
    char win[3000];
    int last = u->to + 5 > w->pg->lines ? w->pg->lines : u->to + 5;
    if (!unitText(u->from, last, win, sizeof(win))) return NULL;
    char alias[P_MAXN] = "";
    size_t nl = strlen(nm);
    for (const char *q = win; *q; q++) {
        if ((q == win || !wordCh(q[-1])) && wordCh(*q)) {
            const char *e = wordEnd(q, q + strlen(q));
            const char *r = skipSp(e, e + strlen(e));
            if (r[0] == ':' && r[1] == '=') {
                const char *v = skipSp(r + 2, r + strlen(r));
                if (!strncmp(v, nm, nl) && !wordCh(v[nl])) copyWord(alias, sizeof(alias), q, e);
            }
            q = e - 1;
        }
    }
    for (int i = 0; i < w->pg->nv; i++) {
        PVar *v = &w->pg->v[i];
        if (!v->isRec || v->lo < 0) continue;
        size_t vl = strlen(v->name);
        for (const char *q = win; *q; q++) {
            if ((q != win && wordCh(q[-1])) || strncmp(q, v->name, vl)) continue;
            const char *r = q + vl;
            while (*r == ' ') r++;
            if (*r != '[') continue;
            r++;
            while (*r == ' ') r++;
            if ((!strncmp(r, nm, nl) && !wordCh(r[nl])) ||
                (alias[0] && !strncmp(r, alias, strlen(alias)) && !wordCh(r[strlen(alias)])))
                return v;
        }
    }
    return NULL;
}

static bool xSimple(PW *w, PBuf *o, const char *a, const char *b) {
    trim(&a, &b);
    if (a >= b) return true;
    const char *e = wordEnd(a, b);
    const char *p = skipSp(e, b);
    PScope *s = w->scope >= 0 ? &w->pg->s[w->scope] : NULL;
    /* Inc(x), Dec(x, k) */
    if ((ciSpanIs(a, e, "inc") || ciSpanIs(a, e, "dec")) && p < b && *p == '(') {
        const char *c = matchClose(p, b);
        const char *pa[3], *pb[3];
        int n = c ? splitAt(p + 1, c, ',', pa, pb, 3) : -1;
        if (n != 1 && n != 2) return false;
        w->forms |= PF_INC;
        if (!xExpr(w, o, pa[0], pb[0])) return false;
        bput(o, ciSpanIs(a, e, "inc") ? " += " : " -= ");
        if (n == 2) {
            if (!xExpr(w, o, pa[1], pb[1])) return false;
        } else
            bput(o, "1");
        bput(o, ";");
        if (ciSpanIs(a, e, "inc") && wordEnd(pa[0], pb[0]) == pb[0]) {
            char nm[P_MAXN];
            copyWord(nm, sizeof(nm), pa[0], pb[0]);
            PVar *v = grownArray(w, nm);
            char z[600];
            if (v && zeroOf(w->pg, v->elem, z, sizeof(z), 0)) bfmt(o, " %s = %s + [%s];", v->name, v->name, z);
        }
        return true;
    }
    /* Val(s, v, code) */
    if (ciSpanIs(a, e, "val") && p < b && *p == '(') {
        const char *c = matchClose(p, b);
        const char *pa[3], *pb[3];
        if (!c || splitAt(p + 1, c, ',', pa, pb, 3) != 3) return false;
        if (wordEnd(pa[1], pb[1]) != pb[1] || wordEnd(pa[2], pb[2]) != pb[2]) return false;
        w->forms |= PF_VAL;
        snprintf(w->okName, sizeof(w->okName), "ok");
        for (int k = 2; visibleName(w, w->okName) && k < 9; k++) snprintf(w->okName, sizeof(w->okName), "ok%d", k);
        char nm[P_MAXN];
        copyWord(nm, sizeof(nm), pa[1], pb[1]);
        PVar *v = NULL;
        for (int i = 0; i < w->pg->nv && !v; i++)
            if (!strcmp(w->pg->v[i].name, nm)) v = &w->pg->v[i];
        bfmt(o, "let (%s, %s) = %s(", nm, w->okName, v && !strcmp(v->type, "Real") ? "try_parse_real" : "try_parse_int");
        if (!xExpr(w, o, pa[0], pb[0])) return false;
        bput(o, ");");
        declare(w, pa[1], pb[1]);
        declare(w, w->okName, w->okName + strlen(w->okName));
        copyWord(w->codeVar, sizeof(w->codeVar), pa[2], pb[2]);
        return true;
    }
    /* writeln(a, b), write(a), writeln */
    if (ciSpanIs(a, e, "writeln") || ciSpanIs(a, e, "write")) {
        bool ln = ciSpanIs(a, e, "writeln");
        w->forms |= PF_WRITE;
        bfmt(o, "fx { %s(", ln ? "println" : "print");
        if (p < b) {
            if (*p != '(') return false;
            const char *c = matchClose(p, b);
            if (!c || skipSp(c + 1, b) != b) return false;
            const char *pa[16], *pb[16];
            int n = splitAt(p + 1, c, ',', pa, pb, 16);
            if (n < 0) return false;
            for (int k = 0; k < n; k++) {
                if (k) bput(o, ", ");
                /* `x:8` and `r:0:2` mean in Aether what they mean in Pascal */
                const char *col = opAt(pa[k], pb[k], ":");
                if (!xExpr(w, o, pa[k], col ? col : pb[k])) return false;
                if (col) {
                    const char *col2 = opAt(col + 1, pb[k], ":");
                    bput(o, ":");
                    if (!xExpr(w, o, col + 1, col2 ? col2 : pb[k])) return false;
                    if (col2) {
                        bput(o, ":");
                        if (!xExpr(w, o, col2 + 1, pb[k])) return false;
                    }
                }
            }
        } else if (!ln)
            return false;
        bput(o, "); }");
        return true;
    }
    if (ciSpanIs(a, e, "exit")) {
        w->forms |= PF_EXIT;
        if (p < b && *p == '(') {
            const char *c = matchClose(p, b);
            if (!c) return false;
            bput(o, "ret ");
            if (!xExpr(w, o, p + 1, c)) return false;
            bput(o, ";");
            return true;
        }
        if (p != b) return false;
        if (s && s->hasResult) {
            bput(o, "ret result;");
            useName(w, kRes, kRes + 6);
        } else
            bput(o, "ret;");
        return true;
    }
    if ((ciSpanIs(a, e, "break") || ciSpanIs(a, e, "continue")) && p == b) {
        bput(o, ciSpanIs(a, e, "break") ? "break;" : "continue;");
        return true;
    }
    /* x := e */
    const char *as = opAt(a, b, ":=");
    if (as) {
        w->forms |= PF_ASSIGN;
        const char *t0 = a, *t1 = as;
        trim(&t0, &t1);
        char val[1600];
        PBuf vb;
        binit(&vb, val, sizeof(val));
        if (!xExpr(w, &vb, as + 2, b) || !vb.ok) return false;
        if (wordEnd(t0, t1) == t1) {
            char nm[P_MAXN];
            copyWord(nm, sizeof(nm), t0, t1);
            if (s && s->hasResult && (!strcasecmp(nm, "result") || !strcmp(nm, s->name))) {
                w->forms |= PF_RESULT;
                snprintf(nm, sizeof(nm), "result");
            }
            bool let = !visibleName(w, nm);
            bfmt(o, "%s%s = %s;", let ? "let " : "", nm, val);
            if (let) declare(w, nm, nm + strlen(nm));
            return true;
        }
        if (opAt(t0, t1, ",")) return false;
        if (!xExpr(w, o, t0, t1)) return false;
        bfmt(o, " = %s;", val);
        return true;
    }
    /* a procedure's call */
    if (e == b || (*p == '(' && matchClose(p, b) && skipSp(matchClose(p, b) + 1, b) == b)) {
        bool known = false;
        for (int i = 0; i < w->pg->ns; i++)
            if (spanIs(a, e, w->pg->s[i].name)) known = true;
        if (!known) return false;
        if (e == b) {
            bputn(o, a, (size_t)(e - a));
            bput(o, "();");
            return true;
        }
        if (!xExpr(w, o, a, b)) return false;
        bput(o, ";");
        return true;
    }
    return false;
}

static bool xStmt(PW *w, PBuf *o, const char **pp, const char *b, int gid, bool *open) {
    const char *p = skipSp(*pp, b);
    *open = false;
    if (pscalStackLow()) return false;
    int line = w->pg->u[w->unit].from;
    if (ciWordAt(p, b, "if")) {
        w->forms |= PF_IF;
        const char *th = kwAt(p + 2, b, "then");
        if (!th) return false;
        bput(o, "if ");
        if (!xExpr(w, o, p + 2, th)) return false;
        bput(o, " {");
        pushFrame(w, gid, line);
        const char *q = th + 4;
        bool op = false;
        if (!xBody(w, o, &q, b, gid, &op)) return false;
        if (op) {
            *open = true;
            *pp = q;
            return true;
        }
        q = skipSp(q, b);
        if (ciWordAt(q, b, "else")) {
            popFrame(w);
            bput(o, " } else");
            q = skipSp(q + 4, b);
            if (ciWordAt(q, b, "if")) {
                bput(o, " ");
                bool op2 = false;
                if (!xStmt(w, o, &q, b, gid, &op2)) return false;
                *open = op2;
                *pp = q;
                return true;
            }
            bput(o, " {");
            pushFrame(w, gid, line);
            bool op3 = false;
            if (!xBody(w, o, &q, b, gid, &op3)) return false;
            if (op3) {
                *open = true;
                *pp = q;
                return true;
            }
        }
        bput(o, " }");
        popFrame(w);
        q = skipSp(q, b);
        if (q < b && *q == ';') q++;
        *pp = q;
        return true;
    }
    if (ciWordAt(p, b, "for") || ciWordAt(p, b, "while")) {
        bool isFor = ciWordAt(p, b, "for");
        const char *dk = kwAt(p + (isFor ? 3 : 5), b, "do");
        if (!dk) return false;
        if (isFor) {
            w->forms |= PF_FOR;
            const char *v0 = skipSp(p + 3, b), *v1 = wordEnd(v0, b);
            const char *as = skipSp(v1, b);
            if (v1 == v0 || as + 1 >= b || as[0] != ':' || as[1] != '=') return false;
            const char *to = kwAt(as + 2, dk, "to");
            if (!to) return false;
            bput(o, "loop ");
            bputn(o, v0, (size_t)(v1 - v0));
            bput(o, " in ");
            if (!xExpr(w, o, as + 2, to)) return false;
            bput(o, "..");
            if (!xUpper(w, o, to + 2, dk)) return false;
            bput(o, " {");
            pushFrame(w, gid, line);
            declare(w, v0, v1);
        } else {
            w->forms |= PF_WHILE;
            bput(o, "loop while ");
            if (!xExpr(w, o, p + 5, dk)) return false;
            bput(o, " {");
            pushFrame(w, gid, line);
        }
        const char *q = dk + 2;
        bool op = false;
        if (!xBody(w, o, &q, b, gid, &op)) return false;
        if (op) {
            *open = true;
            *pp = q;
            return true;
        }
        bput(o, " }");
        popFrame(w);
        q = skipSp(q, b);
        if (q < b && *q == ';') q++;
        *pp = q;
        return true;
    }
    if (ciWordAt(p, b, "begin")) {
        /* a block of its own, `begin ... end` */
        bput(o, "{");
        pushFrame(w, gid, line);
        const char *q = p;
        bool op = false;
        o->u--, o->s[o->u] = '\0';
        bput(o, "{");
        if (!xBody(w, o, &q, b, gid, &op)) return false;
        if (op) {
            *open = true;
            *pp = q;
            return true;
        }
        bput(o, " }");
        popFrame(w);
        *pp = q;
        return true;
    }
    const char *e = stmtStop(p, b);
    if (!xSimple(w, o, p, e)) return false;
    if (e < b && *e == ';') e++;
    *pp = e;
    return true;
}

/* Each statement of [a, b); a `begin` may only end it. */
static bool xStmts(PW *w, PBuf *o, const char *a, const char *b, int gid, bool *open) {
    const char *p = a;
    bool first = true;
    *open = false;
    while (p < b) {
        p = skipSp(p, b);
        if (p >= b) break;
        if (*p == ';') {
            p++;
            continue;
        }
        if (!first) bput(o, " ");
        bool op = false;
        const char *from = p;
        /* A word that ends a statement and stands where one begins (`then`, `end`) is passed by nothing. */
        if (!xStmt(w, o, &p, b, gid, &op) || p == from) return false;
        first = false;
        if (op) {
            *open = true;
            return skipSp(p, b) >= b;
        }
    }
    return !first;
}

/* An Aether line: its braces, its `let`s and `loop` names, its reads. */
static void aeLine(PW *w, const char *a, const char *b, int line) {
    int gid = ++w->ngid;
    char loopVar[P_MAXN] = "";
    for (const char *q = a; q < b; q++) {
        if (*q == '"' || *q == '\'') {
            q = skipStr(q, b);
            continue;
        }
        if (*q == '{') {
            pushFrame(w, gid, line);
            w->fa[w->depth] = true;
            if (loopVar[0]) {
                declare(w, loopVar, loopVar + strlen(loopVar));
                loopVar[0] = '\0';
            }
            continue;
        }
        if (*q == '}') {
            popFrame(w);
            if (w->depth == 0) w->scope = -1;
            continue;
        }
        if (!(isalpha((unsigned char)*q) || *q == '_') || (q > a && (wordCh(q[-1]) || q[-1] == '.'))) continue;
        const char *e = wordEnd(q, b);
        if (spanIs(q, e, "new")) {
            const char *o = strchr(e, '{');
            const char *c = o && o < b ? matchClose(o, b) : NULL;
            if (c) {
                q = c;
                continue;
            }
        }
        if (spanIs(q, e, "let")) {
            const char *r = skipSp(e, b);
            if (r < b && *r == '(') {
                const char *c = matchClose(r, b);
                const char *pa[8], *pb[8];
                int n = c ? splitAt(r + 1, c, ',', pa, pb, 8) : 0;
                for (int i = 0; i < n; i++) declare(w, pa[i], wordEnd(pa[i], pb[i]));
                /* `let (q, ok) = try_parse_int(qs);`, once `Val(qs, q, code)`: its
                 * `code` is read by the lines still to come */
                if (c && n == 2) {
                    const char *z = skipSp(c + 1, b);
                    if (z < b && *z == '=' && (startsWord(skipSp(z + 1, b), b, "try_parse_int") ||
                                               startsWord(skipSp(z + 1, b), b, "try_parse_real"))) {
                        copyWord(w->okName, sizeof(w->okName), pa[1], wordEnd(pa[1], pb[1]));
                        snprintf(w->codeVar, sizeof(w->codeVar), "\x01");
                    }
                }
                if (c) q = c;
                continue;
            }
            const char *ne = wordEnd(r, b);
            if (ne > r) declare(w, r, ne);
            q = ne > r ? ne - 1 : e - 1;
            continue;
        }
        if (spanIs(q, e, "loop")) {
            const char *r = skipSp(e, b), *ne = wordEnd(r, b);
            if (ne > r && ciWordAt(skipSp(ne, b), b, "in")) {
                copyWord(loopVar, sizeof(loopVar), r, ne);
                q = ne - 1;
                continue;
            }
        }
        static const char *const kw[] = {"let", "loop", "in", "if", "else", "ret", "fx", "while", "break", "continue",
                                   "true", "false", "fn", "and", "or", "not", "type", "new", "use", NULL};
        bool key = false;
        for (int i = 0; kw[i]; i++)
            if (spanIs(q, e, kw[i])) key = true;
        const char *r = skipSp(e, b);
        if (!key && !(r < b && (*r == '(' || *r == ':'))) useName(w, q, e);
        q = e - 1;
    }
}

/* ---- a unit as Aether writes it ---- */

static bool xRecordUnit(PW *w, PUnit *u, PBuf *o) {
    char txt[6000];
    if (!unitText(u->from, u->to, txt, sizeof(txt))) return false;
    PRec r;
    if (!parseRecord(w->pg, txt, txt + strlen(txt), &r)) return false;
    bfmt(o, "type %s {", r.name);
    for (int i = 0; i < r.nf; i++) bfmt(o, " %s: %s;", r.fn[i], r.ft[i]);
    bput(o, " }");
    return true;
}

static bool xConstUnit(PW *w, PUnit *u, PBuf *o) {
    char txt[6000];
    if (!unitText(u->from, u->to, txt, sizeof(txt))) return false;
    const char *a = txt, *b = txt + strlen(txt);
    if (ciWordAt(a, b, "const")) a = skipSp(a + 5, b);
    if (b > a && b[-1] == ';') b--;
    const char *ne = wordEnd(a, b);
    if (ne == a) return false;
    const char *eq = opAt(ne, b, "=");
    if (!eq) return false;
    const char *q = skipSp(ne, b);
    PVar t;
    memset(&t, 0, sizeof(t));
    t.lo = -1;
    if (q < b && *q == ':' && !pasType(w->pg, q + 1, eq, &t)) return false;
    const char *va = skipSp(eq + 1, b), *vb = b;
    trim(&va, &vb);
    if (t.lo >= 0) {
        if (va >= vb || *va != '(') return false;
        const char *c = matchClose(va, vb);
        if (!c) return false;
        const char *pa[200], *pb[200];
        int n = splitAt(va + 1, c, ',', pa, pb, 200);
        if (n <= 0) return false;
        bput(o, "let ");
        bputn(o, a, (size_t)(ne - a));
        bfmt(o, ": %s = [", t.type);
        if (t.lo == 1) {
            char z[600];
            if (!zeroOf(w->pg, t.elem, z, sizeof(z), 0)) return false;
            bfmt(o, "%s, ", z);
        }
        for (int i = 0; i < n; i++) {
            if (i) bput(o, ", ");
            if (!xExpr(w, o, pa[i], pb[i])) return false;
        }
        bput(o, "];");
        return true;
    }
    bput(o, "let ");
    bputn(o, a, (size_t)(ne - a));
    if (t.type[0]) bfmt(o, ": %s", t.type);
    bput(o, " = ");
    if (!xExpr(w, o, va, vb)) return false;
    bput(o, ";");
    return true;
}

/* The `let` that keeps a variable at the top. */
static bool xVarLet(PW *w, PVar *v, PBuf *o) {
    char z[800];
    if (v->lo >= 0) {
        if (v->isRec) {
            if (v->lo == 1) {
                if (!zeroOf(w->pg, v->elem, z, sizeof(z), 0)) return false;
                bfmt(o, "let %s: %s = [%s];", v->name, v->type, z);
            } else
                bfmt(o, "let %s: %s = [];", v->name, v->type);
            return true;
        }
        if (v->hi < 0) {
            bfmt(o, "let %s: %s = [];", v->name, v->type);
            return true;
        }
        if (!zeroOf(w->pg, v->elem, z, sizeof(z), 0)) return false;
        bfmt(o, "let %s: %s = [%s; %d];", v->name, v->type, z, v->hi + 1);
        return true;
    }
    if (!zeroOf(w->pg, v->type, z, sizeof(z), 0)) return false;
    bfmt(o, "let %s = %s;", v->name, z);
    return true;
}

static bool xVarUnit(PW *w, PUnit *u, PBuf *o) {
    bool any = false;
    for (int i = 0; i < w->pg->nv; i++) {
        PVar *v = &w->pg->v[i];
        if (v->scope != -1 || v->line < u->from || v->line > u->to || !(v->fnUsed || v->loose)) continue;
        if (any) bput(o, " ");
        if (!xVarLet(w, v, o)) return false;
        any = true;
    }
    return true;
}

static bool xUnit(PW *w, int ui, PBuf *o) {
    PProg *pg = w->pg;
    PUnit *u = &pg->u[ui];
    w->unit = ui;
    w->closedCount = 0;
    w->nalso = 0;
    char txt[6000];
    switch (u->kind) {
    case PAS_U_SKIP:
        return false;
    case PAS_U_STRAY:
        return true;
    case PAS_U_TYPE:
        return xRecordUnit(w, u, o);
    case PAS_U_CONST:
        return xConstUnit(w, u, o);
    case PAS_U_VAR:
        return xVarUnit(w, u, o);
    case PAS_U_FHEAD:
    case PAS_U_MAIN: {
        PScope *s = &pg->s[u->scope];
        w->scope = u->scope;
        w->nd = 0;
        w->depth = 0;
        w->codeVar[0] = '\0';
        pushFrame(w, ++w->ngid, u->from);
        if (s->isMain) {
            bput(o, "fn main() -> Void {");
            return true;
        }
        bfmt(o, "fn %s(%s) -> %s {", s->name, s->ptext, s->ret);
        if (!w->collect)
            for (int i = 0; i < w->nl; i++) {
                if (w->ls[i] != u->scope) continue;
                PVar *v = findVar(pg, w->ln[i], u->scope);
                char z[600];
                if (!strcmp(w->ln[i], "result")) {
                    if (!zeroOf(pg, s->ret, z, sizeof(z), 0)) return false;
                    bfmt(o, " let result = %s;", z);
                } else if (v) {
                    bput(o, " ");
                    if (!xVarLet(w, v, o)) return false;
                } else
                    return false;
            }
        return true;
    }
    case PAS_U_AEHEAD: {
        const char *a, *b;
        if (!lineCode(u->from, &a, &b)) return false;
        w->scope = u->scope;
        w->nd = 0;
        w->depth = 0;
        w->codeVar[0] = '\0';
        aeLine(w, a, b, u->from);
        w->scope = u->scope;
        return false;
    }
    case PAS_U_AE:
    case PAS_U_AETOP: {
        for (int l = u->from; l <= u->to; l++) {
            const char *a, *b;
            if (!lineCode(l, &a, &b)) continue;
            if (u->kind == PAS_U_AETOP) {
                const char *sa[32], *sb[32];
                int nseg = splitAt(a, b, ';', sa, sb, 32);
                for (int si = 0; si < nseg; si++) {
                    if (!startsWord(sa[si], sb[si], "let")) continue;
                    const char *q = skipSp(sa[si] + 3, sb[si]), *ne = wordEnd(q, sb[si]);
                    int d = w->depth;
                    w->depth = 0;
                    if (ne > q) declare(w, q, ne);
                    w->depth = d;
                }
                continue;
            }
            aeLine(w, a, b, l);
        }
        return false;
    }
    case PAS_U_REPEAT:
        w->forms |= PF_REPEAT;
        bput(o, "loop {");
        pushFrame(w, ++w->ngid, u->from);
        return true;
    case PAS_U_UNTIL: {
        if (!unitText(u->from, u->to, txt, sizeof(txt))) return false;
        const char *a = txt, *b = txt + strlen(txt);
        if (b > a && b[-1] == ';') b--;
        w->forms |= PF_REPEAT;
        bput(o, "if ");
        bool ok = xExpr(w, o, a + 5, b);
        bput(o, " { break; } }");
        popFrame(w);
        return ok;
    }
    case PAS_U_STMT: {
        if (!unitText(u->from, u->to, txt, sizeof(txt))) return false;
        bool open = false;
        int gid = ++w->ngid;
        return xStmts(w, o, txt, txt + strlen(txt), gid, &open);
    }
    case PAS_U_END: {
        if (!unitText(u->from, u->to, txt, sizeof(txt))) return false;
        const char *a = txt, *b = txt + strlen(txt);
        w->forms |= PF_BEGIN;
        int gid = w->depth > 0 ? w->fg[w->depth] : 0;
        int k = 0;
        for (int d = w->depth; d > 0 && w->fg[d] == gid; d--) k++;
        if (k == 0) return false;
        w->closedFrom = w->fl[w->depth];
        w->closedCount = k;
        const char *q = skipSp(a + 3, b);
        if (q < b && *q == ';') q = skipSp(q + 1, b);
        if (q < b && *q == '.') q = skipSp(q + 1, b);
        bool scopeEnd = w->depth == k && w->scope >= 0;
        if (ciWordAt(q, b, "else")) {
            popFrame(w);
            k--;
            bput(o, "} else");
            q = skipSp(q + 4, b);
            bool op = false;
            if (ciWordAt(q, b, "if")) {
                bput(o, " ");
                if (!xStmt(w, o, &q, b, gid, &op)) return false;
            } else {
                bput(o, " {");
                pushFrame(w, gid, u->from);
                if (!xBody(w, o, &q, b, gid, &op)) return false;
                if (!op) {
                    bput(o, " }");
                    popFrame(w);
                }
            }
            if (op) return skipSp(q, b) >= b;
            for (; k > 0; k--) {
                bput(o, " }");
                popFrame(w);
            }
            return true;
        }
        if (q < b) return false;
        if (scopeEnd && pg->s[w->scope].hasResult) {
            bput(o, "ret result; ");
            useName(w, kRes, kRes + 6);
        }
        if (!scopeEnd) k += endsAlso(w, k, u->from, u->to);
        for (int i = 0; i < k; i++) {
            bput(o, i ? " }" : "}");
            popFrame(w);
        }
        if (w->depth == 0) w->scope = -1;
        return true;
    }
    }
    return false;
}

/* The frames a unit leaves when its translation fails: from the scan's shape. */
static void unitShape(PW *w, int ui) {
    PUnit *u = &w->pg->u[ui];
    const char *a, *b;
    switch (u->kind) {
    case PAS_U_FHEAD:
    case PAS_U_MAIN:
        w->scope = u->scope;
        w->nd = 0;
        w->depth = 0;
        pushFrame(w, ++w->ngid, u->from);
        break;
    case PAS_U_STMT:
    case PAS_U_REPEAT:
        if (lineCode(u->to, &a, &b) && (ciEndsWord(a, b, "begin") || u->kind == PAS_U_REPEAT))
            pushFrame(w, ++w->ngid, u->from);
        break;
    case PAS_U_UNTIL:
        popFrame(w);
        break;
    case PAS_U_END: {
        int gid = w->depth > 0 ? w->fg[w->depth] : 0, k = 0;
        for (int d = w->depth; d > 0 && w->fg[d] == gid; d--) k++;
        int x = k < w->depth ? endsAlso(w, k, u->from, u->to) : 0;
        while (w->depth > 0 && w->fg[w->depth] == gid) popFrame(w);
        for (; x > 0; x--) popFrame(w);
        if (lineCode(u->to, &a, &b) && u->to > u->from && ciEndsWord(a, b, "begin"))
            pushFrame(w, ++w->ngid, u->from);
        if (w->depth == 0) w->scope = -1;
        break;
    }
    default:
        break;
    }
}

/* Walk the units in order; translate `target` into out. */
static bool walk(PW *w, int target, PBuf *out) {
    PW *save = (PW *)malloc(sizeof(PW));
    if (!save) return false;
    bool res = false;
    for (int i = 0; i < w->pg->nu; i++) {
        char tmp[6000];
        PBuf tb;
        binit(&tb, tmp, sizeof(tmp));
        if (i == target) {
            w->forms = 0;
            res = xUnit(w, i, out) && out->ok;
            break;
        }
        *save = *w;
        int k = w->pg->u[i].kind;
        bool ok = xUnit(w, i, &tb);
        if (!ok && k != PAS_U_AE && k != PAS_U_AETOP && k != PAS_U_AEHEAD && k != PAS_U_SKIP) {
            int nl = w->nl;
            int ls[64];
            char ln[64][P_MAXN];
            memcpy(ls, w->ls, sizeof(ls));
            memcpy(ln, w->ln, sizeof(ln));
            *w = *save;
            w->nl = nl;
            memcpy(w->ls, ls, sizeof(ls));
            memcpy(w->ln, ln, sizeof(ln));
            unitShape(w, i);
        }
    }
    free(save);
    return res;
}

/* ---- telling Pascal from the rest ---- */

/* A call no Aether program makes: `writeln` and `write` are Aether's too, so
 * they mark Pascal only beside its `begin`, `end;` or `end.`. */
static bool strongCall(const char *q, const char *b) {
    return startsWord(q, b, "Inc") || startsWord(q, b, "Dec") || startsWord(q, b, "Val") ||
           startsWord(q, b, "IntToStr") || startsWord(q, b, "High");
}

/* 2 for a program plainly Pascal (a `begin`, `end;` or `end.` with `:=` or
 * a Pascal call: one mended part way has lost its `:=`), 1 for one mended
 * into Aether's shape whose Pascal calls remain, 0 otherwise. */
static int looksLikePascal(const char *src, int n) {
    int blocks = 0, assigns = 0, calls = 0, strong = 0;
    bool fnMain = false;
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(l, &a, &b) || a >= b) continue;
        int k = classify(a, b);
        if (k == PAS_K_BEGIN || k == PAS_K_ENDDOT || k == PAS_K_PROGRAM || k == PAS_K_USES || (k == PAS_K_END && b[-1] == ';'))
            blocks++;
        if (startsWord(a, b, "fn") && strstr(a, "main()") && strstr(a, "main()") < b) fnMain = true;
        for (const char *q = a; q < b; q++) {
            if (*q == '\'' || *q == '"') {
                q = skipStr(q, b);
                continue;
            }
            if (q + 1 < b && q[0] == ':' && q[1] == '=') assigns++;
            if ((q == a || (!wordCh(q[-1]) && q[-1] != '.')) && skipSp(wordEnd(q, b), b) < b &&
                *skipSp(wordEnd(q, b), b) == '(') {
                if (strongCall(q, b)) strong++, calls++;
                else if (startsWord(q, b, "writeln") || startsWord(q, b, "WriteLn")) calls++;
            }
            if ((q == a || !wordCh(q[-1])) && startsWord(q, b, "writeln") && wordEnd(q, b) + 1 == b && b[-1] == ';')
                strong++, calls++;
        }
    }
    (void)src;
    if (blocks >= 1 && (assigns >= 1 || calls >= 1)) return 2;
    return fnMain && strong >= 1 ? 1 : 0;
}

/* ---- the note on the other lines ---- */

static unsigned formsOfLine(const char *a, const char *b) {
    unsigned f = 0;
    int k = classify(a, b);
    if (k == PAS_K_BEGIN || k == PAS_K_END || k == PAS_K_ENDDOT) f |= PF_BEGIN;
    if (k == PAS_K_IF) f |= PF_IF;
    if (k == PAS_K_FOR) f |= PF_FOR;
    if (k == PAS_K_WHILE) f |= PF_WHILE;
    if (k == PAS_K_REPEAT || k == PAS_K_UNTIL) f |= PF_REPEAT;
    for (const char *q = a; q < b; q++) {
        if (*q == '\'') {
            f |= PF_STR;
            q = skipStr(q, b);
            continue;
        }
        if (*q == '"') {
            q = skipStr(q, b);
            continue;
        }
        if (q + 1 < b && q[0] == ':' && q[1] == '=') f |= PF_ASSIGN;
        if (q + 1 < b && q[0] == '<' && q[1] == '>') f |= PF_OPS;
        if (q > a && wordCh(q[-1])) continue;
        if (ciWordAt(q, b, "writeln") || ciWordAt(q, b, "write")) f |= PF_WRITE;
        if (ciWordAt(q, b, "inc") || ciWordAt(q, b, "dec")) f |= PF_INC;
        if (ciWordAt(q, b, "pos")) f |= PF_POS;
        if (ciWordAt(q, b, "copy")) f |= PF_COPY;
        if (startsWord(q, b, "Length") || ciWordAt(q, b, "high")) f |= PF_LEN;
        if (ciWordAt(q, b, "val")) f |= PF_VAL;
        if (ciWordAt(q, b, "inttostr") || ciWordAt(q, b, "strtoint")) f |= PF_CONV;
        if (startsWord(q, b, "Result")) f |= PF_RESULT;
        if (ciWordAt(q, b, "exit")) f |= PF_EXIT;
        if (ciWordAt(q, b, "and") || ciWordAt(q, b, "or") || ciWordAt(q, b, "not") || ciWordAt(q, b, "mod"))
            f |= PF_OPS;
    }
    return f;
}

static int formItems(unsigned forms, const char **items) {
    static const struct {
        unsigned f;
        const char *text;
    } kItems[] = {
        {PF_ASSIGN, "`x := e` is `x = e;`, and `let x = e;` where `x` is first set"},
        {PF_BEGIN, "`begin ... end` is `{ ... }`"},
        {PF_IF, "`if c then` is `if c {`"},
        {PF_FOR, "`for i := a to b do` is `loop i in a..b + 1 {`"},
        {PF_WHILE, "`while c do` is `loop while c {`"},
        {PF_REPEAT, "`repeat ... until c` is `loop { ... if c { break; } }`"},
        {PF_WRITE, "`writeln(a, b)` is `fx { println(a, b); }`, and `write` is `print`"},
        {PF_INC, "`Inc(x)` is `x += 1;`"},
        {PF_POS, "`Pos(a, s)` is `index_of(s, a) + 1`"},
        {PF_COPY, "`Copy(s, i, n)` is `s[i - 1..i - 1 + n]`"},
        {PF_LEN, "`Length(s)` is `length(s)`, and `High(a)` is `length(a) - 1`"},
        {PF_VAL, "`Val(s, v, code)` is `let (v, ok) = try_parse_int(s);`, with `ok` for `code = 0`"},
        {PF_CONV, "`IntToStr(n)` is `int_to_text(n)`"},
        {PF_RESULT, "`Result := e` is `result = e;`, given back with `ret result;`"},
        {PF_EXIT, "`Exit` is `ret`"},
        {PF_STR, "a text is in double quotes"},
        {PF_OPS, "`=` comparing is `==`, `<>` is `!=`, `and`, `or` and `not` are `&&`, `||` and `!`, and `mod` is "
                 "`%` (`div` is `div`)"},
    };
    int n = 0;
    for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); i++)
        if (forms & kItems[i].f) items[n++] = kItems[i].text;
    return n;
}

static PSCAL_THREAD_LOCAL unsigned long g_noteSum, g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
static PSCAL_THREAD_LOCAL char g_pasHint[3200];

static bool unitIsPascal(PUnit *u);

static void restNote(PProg *pg, int skip, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    note[0] = '\0';
    for (int i = 0; i < pg->nu; i++) {
        PUnit *u = &pg->u[i];
        if (i == skip || u->kind == PAS_U_SKIP || (u->kind == PAS_U_CONST && !unitIsPascal(u))) continue;
        /* a declaration is Pascal's by its shape, a statement by its marks */
        bool shape = u->kind == PAS_U_TYPE || u->kind == PAS_U_CONST || u->kind == PAS_U_VAR || u->kind == PAS_U_FHEAD;
        for (int l = u->from; l <= u->to; l++) {
            const char *a, *b;
            if (!lineCode(l, &a, &b) || a >= b || (!shape && !pasMarks(a, b))) continue;
            forms |= formsOfLine(a, b);
            count++;
            if (!first) first = l;
            last = l;
        }
    }
    if (count < 3) return;
    const char *items[24];
    int ni = formItems(forms, items);
    PBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still Pascal, and the build tells them one at a time: in Aether, ",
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

static bool unitIsPascal(PUnit *u) {
    if (u->kind == PAS_U_SKIP || u->kind == PAS_U_AEHEAD || u->kind == PAS_U_AETOP || u->kind == PAS_U_AE) return false;
    /* a declaration's unit is Pascal's by its shape (`Scores: array[1..5] of
     * integer = (91, 78);` has no other mark), but for Aether's own `const X = 5;` */
    if (u->kind != PAS_U_STMT && u->kind != PAS_U_CONST) return true;
    if (u->kind == PAS_U_CONST) {
        /* `const` above `MaxN = 5;` reads as Aether's too */
        char txt[600];
        if (!unitText(u->from, u->to, txt, sizeof(txt))) return true;
        const char *a = txt, *b = txt + strlen(txt);
        return !startsWord(a, b, "const") || opAt(a, b, ":") || opAt(a, b, "'") || opAt(a, b, "(");
    }
    for (int l = u->from; l <= u->to; l++) {
        const char *a, *b;
        if (lineCode(l, &a, &b) && pasMarks(a, b)) return true;
    }
    return false;
}

static const char *pasHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src) return NULL;
    g_src = src;
    int nl = lineCount(src);
    int kind = nl > P_MAXU ? 0 : looksLikePascal(src, nl);
    if (!kind) return NULL;
    PProg *pg = (PProg *)calloc(1, sizeof(PProg));
    PW *w = (PW *)calloc(1, sizeof(PW));
    const char *res = NULL;
    if (!pg || !w) goto done;
    pg->lines = nl;
    if (!scanProgram(pg)) goto done;
    collectDecls(pg);
    int ui = -1;
    for (int i = 0; i < pg->nu; i++)
        if (pg->u[i].from <= line && line <= pg->u[i].to) ui = i;
    if (ui < 0) goto done;
    /* a `{` put back for a `begin` told to go parses, and the error comes
     * later: that line is told first */
    for (int i = 0; i < ui; i++) {
        const char *sa, *sb;
        if (pg->u[i].kind == PAS_U_STRAY && lineCode(pg->u[i].from, &sa, &sb) && sb - sa == 1 && *sa == '{') {
            ui = i;
            break;
        }
    }
    /* a statement that ends without its `;`: the error shows on the next line */
    if (!unitIsPascal(&pg->u[ui])) {
        if (ui > 0 && unitIsPascal(&pg->u[ui - 1]) && pg->u[ui - 1].to >= line - 1 && pg->u[ui].from == line)
            ui--;
        else
            goto done;
    }
    PUnit *u = &pg->u[ui];
    if (u->kind == PAS_U_SKIP) goto done;
    /* a program in Aether's shape: only a line with a call no Aether program
     * makes (Go's `n, err := f()` beside `writeln` is not Pascal's, and
     * `writeln` outside `fx` keeps FX-001's own hint) */
    if (kind == 1) {
        bool call = false;
        for (int l = u->from; l <= u->to && !call; l++) {
            const char *a, *b;
            if (!lineCode(l, &a, &b)) continue;
            for (const char *q = a; q < b && !call; q++) {
                if (*q == '\'' || *q == '"') {
                    q = skipStr(q, b);
                    continue;
                }
                if ((q == a || (!wordCh(q[-1]) && q[-1] != '.')) && strongCall(q, b)) call = true;
                if ((q == a || !wordCh(q[-1])) && startsWord(q, b, "writeln") && wordEnd(q, b) + 1 == b &&
                    b[-1] == ';')
                    call = true;
            }
        }
        if (!call || u->kind != PAS_U_STMT) goto done;
    }
    /* the first walk finds the names read outside the block that set them */
    w->pg = pg;
    w->scope = -1;
    w->collect = true;
    {
        char scratch[64];
        PBuf sb;
        binit(&sb, scratch, sizeof(scratch));
        walk(w, -1, &sb);
    }
    for (int i = 0; i < w->nl; i++) {
        if (w->ls[i] < 0 || !pg->s[w->ls[i]].isMain) continue;
        for (int k = 0; k < pg->nv; k++)
            if (pg->v[k].scope == -1 && !strcmp(pg->v[k].name, w->ln[i])) pg->v[k].loose = true;
    }
    {
        int keep = w->nl;
        int ls[64];
        char ln[64][P_MAXN];
        memcpy(ls, w->ls, sizeof(ls));
        memcpy(ln, w->ln, sizeof(ln));
        memset(w, 0, sizeof(*w));
        w->pg = pg;
        w->scope = -1;
        w->nl = keep;
        memcpy(w->ls, ls, sizeof(ls));
        memcpy(w->ln, ln, sizeof(ln));
    }
    char told[2000];
    PBuf tb;
    binit(&tb, told, sizeof(told));
    if (!walk(w, ui, &tb) || !tb.ok) goto done;
    PBuf o;
    binit(&o, g_pasHint, sizeof(g_pasHint));
    if (!told[0] && u->kind == PAS_U_STRAY && kindAt(u->from) == PAS_K_BEGIN && ui > 0) {
        bfmt(&o, "in Aether, line %d goes, with nothing in its place: line %d's `{` opens the block already, as "
                 "this `begin` did.",
             u->from, pg->u[ui - 1].to);
    } else if (!told[0] && u->kind == PAS_U_STRAY && kindAt(u->from) == PAS_K_AE && ui > 0) {
        bfmt(&o, "in Aether, line %d goes, with nothing in its place: line %d's `{` opens the block already, and "
                 "a second `{` would need a second `}`.",
             u->from, pg->u[ui - 1].to);
    } else if (!told[0] && u->kind == PAS_U_STRAY) {
        bfmt(&o, "in Aether, line %d goes, with nothing in its place: the record above it is Aether's `type` "
                 "now, which its own `}` closes, so this `end` has nothing to close.",
             u->from);
    } else if (!told[0]) {
        if (u->kind != PAS_U_VAR) goto done;
        if (u->from == u->to)
            bfmt(&o, "in Aether, line %d goes: each of its names is declared with `let` where the program first "
                     "sets it, as that line is told.",
                 u->from);
        else
            bfmt(&o, "in Aether, lines %d to %d go: each of their names is declared with `let` where the program "
                     "first sets it, as that line is told.",
                 u->from, u->to);
    } else {
        if (u->from == u->to)
            bfmt(&o, "in Aether, line %d is `%s`.", u->from, told);
        else
            bfmt(&o, "in Aether, lines %d to %d are `%s`.", u->from, u->to, told);
        /* the range's last line too: a model kept the `end;` of a record and
         * the `begin` of a function told whole (rounds 1079 and 1083) */
        const char *la, *lb;
        if (u->to > u->from && lineCode(u->to, &la, &lb)) {
            const char *le = lb > la && lb[-1] == ';' ? lb - 1 : lb;
            if (ciSpanIs(la, le, "begin"))
                bfmt(&o, " Line %d's `begin` is its `{`.", u->to);
            else if (ciSpanIs(la, le, "end"))
                bfmt(&o, " Line %d's `end` is its `}`.", u->to);
        }
        if (u->kind == PAS_U_VAR) {
            bput(&o, " A function reads these, so they stay at the top; each other name is declared with `let` "
                     "where the program first sets it, as that line is told.");
            for (int i = 0; i < pg->nv; i++) {
                PVar *v = &pg->v[i];
                if (v->scope == -1 && v->line >= u->from && v->line <= u->to && (v->fnUsed || v->loose) &&
                    v->isRec && v->lo == 1) {
                    bfmt(&o, " `%s` holds an unused record at 0 and grows by one where the program counts one "
                             "more, so its indexes stay as written.",
                         v->name);
                    break;
                }
            }
        } else if (u->kind == PAS_U_CONST && strstr(told, "[") && strstr(told, ": ")) {
            for (int i = 0; i < pg->nv; i++) {
                PVar *v = &pg->v[i];
                if (v->scope == -2 && v->line == u->from && v->lo == 1) {
                    bfmt(&o, " Its first item is an unused slot, so `%s[1]` is still the first.", v->name);
                    break;
                }
            }
        } else if (u->kind == PAS_U_FHEAD && pg->s[u->scope].hasResult) {
            bput(&o, " `Result` is a variable of the function's own, `result`, which it gives back with `ret "
                     "result;` before its closing `}`.");
        } else if (u->kind == PAS_U_MAIN) {
            bput(&o, " The program's `begin ... end.` is its entry, `fn main() -> Void { ... }`.");
        } else if (u->kind == PAS_U_END && w->nalso > 0) {
            bput(&o, w->nalso > 1 ? " Its `end` also closes the blocks of lines " : " Its `end` also closes the block of line ");
            for (int i = 0; i < w->nalso; i++)
                bfmt(&o, "%s%d", i == 0 ? "" : i == w->nalso - 1 ? " and " : ", ", w->also[i]);
            bfmt(&o, ", as line %d is indented back out of %s.", w->alsoNext, w->nalso > 1 ? "them" : "it");
        } else if (u->kind == PAS_U_END && w->closedCount > 1) {
            bfmt(&o, " Its `end` closes the %d braces line %d opened.", w->closedCount, w->closedFrom);
        }
    }
    if (!o.ok) goto done;
    {
        char note[1400];
        unsigned long sum = srcSum(src);
        note[0] = '\0';
        if (g_noteSum != sum) restNote(pg, ui, note, sizeof(note));
        if (note[0]) {
            /* a muted pass (the forward declarations') does not use the note up */
            if (!aetherStderrMuted()) g_noteSum = sum;
            size_t l = strlen(g_pasHint);
            if (l + strlen(note) + 1 < sizeof(g_pasHint)) snprintf(g_pasHint + l, sizeof(g_pasHint) - l, "%s", note);
        }
    }
    res = g_pasHint;
done:
    free(pg);
    free(w);
    return res;
}

const char *aetherPascalLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = pasHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}
