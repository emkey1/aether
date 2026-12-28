/* Nim lines in Aether's words.
 *
 * A hurried model with Nim habits (a model tester's Nim series, round 1351,
 * 2026-12-10) writes `import std/[strutils, tables]`, `#` comments, `type Item
 * = object` with its fields indented below it, `let lines = @[...]`, `var items
 * = initTable[string, Item]()`, blocks by indentation and `:`, `inc skipped`,
 * `case kind` with `of "in":`, `try:` / `except ValueError:` around
 * `parseInt`, `name notin items`, `proc mean(it: Item): float =` with `result =
 * ...`, calls written as methods (`parts[0].toLowerAscii()`), `toSeq(items.keys)`,
 * `rows.sort(proc (a, b: Item): int = ...)` and `echo &"{it.name}: ..."`.
 * Nothing told it in Nim's words: line 1's `import` had the general import
 * hint. When the program is plainly Nim, the error line, up to eight more of
 * its Nim lines from the top and the lines Aether does without are told in
 * Aether, as the Zig module tells Zig. Aether's blocks are in braces, so each
 * block's `}` rides on the block's last line, and a short block is told whole
 * on its first line.
 *
 * aetherNimLineHint(line) gives that hint, or NULL when the program is not Nim
 * or the line is not one this file can tell. AETHER_NIM_DEBUG=1 prints the
 * module's reading of each line to stderr, for its tests. */

#include "aether/nim_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- text ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} NBuf;

static void binit(NBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = n > 0;
    if (n) s[0] = '\0';
}

static void bputn(NBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(NBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bputf(NBuf *b, const char *fmt, ...) {
    char tmp[3000];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(tmp)) {
        b->ok = false;
        return;
    }
    bputn(b, tmp, (size_t)r);
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }
static bool identStart(char c) { return isalpha((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && isspace((unsigned char)**a)) (*a)++;
    while (*b > *a && isspace((unsigned char)(*b)[-1])) (*b)--;
}

static bool startsWith(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) >= n && !memcmp(a, w, n);
}

/* `strstr(a, s)` held to the line [a, e): no mark holds a newline, so it finds
 * what strstr finds on the line, without reading the rest of the program
 * (unbounded, a page of short lines took aetherLooksLikeNim quadratic time,
 * 41 s for 44 KB of model prose) */
static const char *lineFind(const char *a, const char *e, const char *s) {
    size_t n = strlen(s);
    for (const char *c = a; c + n <= e; c++)
        if (*c == *s && !memcmp(c, s, n)) return c;
    return NULL;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return startsWith(a, b, w) && (a + n == b || !wordCh(a[n]));
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) == n && !memcmp(a, w, n);
}

static bool endsWith(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) >= n && !memcmp(b - n, w, n);
}

static bool hasWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    for (const char *c = a; c + n <= b; c++)
        if (!memcmp(c, w, n) && (c == a || !wordCh(c[-1])) && (c + n == b || !wordCh(c[n]))) return true;
    return false;
}

/* past the closing quote of the string whose opening quote is q, or NULL */
static const char *strEnd(const char *q, const char *b, bool raw) {
    for (const char *c = q + 1; c < b; c++) {
        if (*c == '\n') return NULL;
        if (!raw && *c == '\\' && c + 1 < b) {
            c++;
            continue;
        }
        if (*c == '"') {
            if (raw && c + 1 < b && c[1] == '"') {
                c++;
                continue;
            }
            return c + 1;
        }
    }
    return NULL;
}

/* a char literal at c (`'x'`, `'\n'`): past it, or NULL */
static const char *chrEnd(const char *c, const char *b) {
    if (c + 2 < b && c[1] != '\\' && c[2] == '\'') return c + 3;
    if (c + 3 < b && c[1] == '\\' && c[3] == '\'') return c + 4;
    return NULL;
}

/* past a string or char literal at c, or c when there is none */
static const char *skipLit(const char *c, const char *b) {
    if (*c == '"') {
        const char *e = strEnd(c, b, false);
        return e ? e : b;
    }
    if (*c == '\'') {
        const char *e = chrEnd(c, b);
        return e ? e : c + 1;
    }
    return c;
}

/* ---- tokens ---- */

enum { NIM_K_ID, NIM_K_NUM, NIM_K_STR, NIM_K_FSTR, NIM_K_CHR, NIM_K_OP, NIM_K_END };

typedef struct {
    int k;
    const char *a, *b; /* the text; for a string, its contents */
    bool real, raw;
} NTok;

#define NMAXT 900
static PSCAL_THREAD_LOCAL NTok g_t[NMAXT + 1];
static PSCAL_THREAD_LOCAL int g_nt, g_p, g_lim, g_end;

/* tokens of a..b after those there are */
static bool lexCore(const char *a, const char *b) {
    const char *c = a;
    while (c < b) {
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (*c == '#') {
            while (c < b && *c != '\n') c++;
            continue;
        }
        if (g_nt >= NMAXT) return false;
        NTok *t = &g_t[g_nt];
        memset(t, 0, sizeof(*t));
        bool fmtStart = startsWith(c, b, "fmt\"") && (c == a || !wordCh(c[-1]));
        if ((*c == '&' && c + 1 < b && c[1] == '"') || fmtStart) {
            const char *q = *c == '&' ? c + 1 : c + 3;
            const char *e = strEnd(q, b, false);
            if (!e) return false;
            t->k = NIM_K_FSTR;
            t->a = q + 1;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (*c == '"' || ((*c == 'r' || *c == 'R') && c + 1 < b && c[1] == '"' && (c == a || !wordCh(c[-1])))) {
            bool raw = *c != '"';
            const char *q = raw ? c + 1 : c;
            if (q + 2 < b && q[1] == '"' && q[2] == '"') return false;
            const char *e = strEnd(q, b, raw);
            if (!e) return false;
            t->k = NIM_K_STR;
            t->raw = raw;
            t->a = q + 1;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (*c == '\'') {
            const char *e = chrEnd(c, b);
            if (!e) return false;
            t->k = NIM_K_CHR;
            t->a = c + 1;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (identStart(*c)) {
            const char *s = c;
            while (c < b && wordCh(*c)) c++;
            t->k = NIM_K_ID;
            t->a = s;
            t->b = c;
            g_nt++;
            continue;
        }
        if (isdigit((unsigned char)*c)) {
            const char *s = c;
            while (c < b && (isdigit((unsigned char)*c) || *c == '_')) c++;
            if (c + 1 < b && *c == '.' && isdigit((unsigned char)c[1])) {
                t->real = true;
                c++;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            if (c + 1 < b && (*c == 'e' || *c == 'E') &&
                (isdigit((unsigned char)c[1]) || ((c[1] == '-' || c[1] == '+') && c + 2 < b && isdigit((unsigned char)c[2])))) {
                t->real = true;
                c += 2;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            if (c < b && *c == '\'') {
                c++;
                while (c < b && wordCh(*c)) c++;
            }
            t->k = NIM_K_NUM;
            t->a = s;
            t->b = c;
            g_nt++;
            continue;
        }
        static const char *const ops[] = { "..<", "..", "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "&=", "->", "=>", NULL };
        int len = 1;
        for (int i = 0; ops[i]; i++)
            if (startsWith(c, b, ops[i])) {
                len = (int)strlen(ops[i]);
                break;
            }
        t->k = NIM_K_OP;
        t->a = c;
        t->b = c + len;
        c += len;
        g_nt++;
    }
    g_t[g_nt].k = NIM_K_END;
    g_t[g_nt].a = g_t[g_nt].b = b;
    return true;
}

static bool lexRange(const char *a, const char *b) {
    g_nt = 0;
    bool ok = lexCore(a, b);
    g_p = 0;
    g_lim = g_end = g_nt;
    return ok;
}

static bool tIs(int i, const char *w) {
    return i >= 0 && i < g_end && (g_t[i].k == NIM_K_ID || g_t[i].k == NIM_K_OP) && spanIs(g_t[i].a, g_t[i].b, w);
}
static bool at(const char *w) { return g_p < g_lim && tIs(g_p, w); }
static bool atEnd(void) { return g_p >= g_lim; }
static void tokText(int i, char *o, size_t n) { snprintf(o, n, "%.*s", (int)(g_t[i].b - g_t[i].a), g_t[i].a); }

/* the token that closes the bracket at i, or -1 */
static int closeOf(int i) {
    int d = 0;
    for (int k = i; k < g_end; k++) {
        if (g_t[k].k != NIM_K_OP || g_t[k].b - g_t[k].a != 1) continue;
        char c = *g_t[k].a;
        if (c == '(' || c == '[' || c == '{') d++;
        else if (c == ')' || c == ']' || c == '}') {
            if (--d == 0) return k;
            if (d < 0) return -1;
        }
    }
    return -1;
}

/* the first token from i to e at bracket depth 0 that is w, or -1 */
static int findTop(int i, int e, const char *w) {
    int d = 0;
    for (int k = i; k < e; k++) {
        if (g_t[k].k == NIM_K_OP && g_t[k].b - g_t[k].a == 1) {
            char c = *g_t[k].a;
            if (c == '(' || c == '[' || c == '{') d++;
            else if (c == ')' || c == ']' || c == '}') d--;
        }
        if (d == 0 && tIs(k, w)) return k;
    }
    return -1;
}

/* ---- the program's plan ---- */

#define NMAXL 800
#define NXL 900

enum { NIM_L_BLANK, NIM_L_CMT, NIM_L_CODE };
enum { NIM_R_SAME, NIM_R_OK, NIM_R_DEL, NIM_R_FAIL };
enum { NIM_O_NONE, NIM_O_IF, NIM_O_ELIF, NIM_O_ELSE, NIM_O_FOR, NIM_O_WHILE, NIM_O_PROC, NIM_O_TYPESEC, NIM_O_TYPEOBJ, NIM_O_TRY, NIM_O_EXCEPT, NIM_O_FINALLY,
       NIM_O_CASE, NIM_O_OF, NIM_O_WHEN, NIM_O_AETH, NIM_O_OTHER };

enum {
    NIM_F_IMPORT = 1u << 0, NIM_F_BLOCK = 1u << 1, NIM_F_DECL = 1u << 2, NIM_F_TYPE = 1u << 3, NIM_F_TABLE = 1u << 4,
    NIM_F_SEQ = 1u << 5, NIM_F_INC = 1u << 6, NIM_F_ECHO = 1u << 7, NIM_F_CASE = 1u << 8, NIM_F_TRY = 1u << 9,
    NIM_F_PROC = 1u << 10, NIM_F_METHOD = 1u << 11, NIM_F_SORT = 1u << 12, NIM_F_SORTKEY = 1u << 13, NIM_F_FMT = 1u << 14,
    NIM_F_CONV = 1u << 15, NIM_F_OP = 1u << 16, NIM_F_COMMENT = 1u << 17, NIM_F_MAIN = 1u << 18, NIM_F_DISCARD = 1u << 19,
    NIM_F_COUNT = 1u << 20, NIM_F_MAPIT = 1u << 21
};

typedef struct {
    char field[32]; /* "" for the element itself */
    bool desc;
} NKey;

typedef struct {
    char name[48];
    char ty[64];
    int line, end;
} NVar;

typedef struct {
    char name[48];
    int nf;
    char fn[16][32];
    char ft[16][48];
} NTy;

typedef struct {
    char name[48];
    int line, end;
    char ret[64];
    int np;
    char pn[8][32];
    char pt[8][64];
    bool isMain, usesResult, cmp, oneLine;
    int nkeys;
    NKey keys[4];
    int sortLine;
} NProc;

typedef struct {
    const char *ls, *le; /* the line */
    const char *a, *b;   /* its code, trimmed, without a comment */
    const char *ca, *cb; /* its comment's text */
    int ind, kind, res;
    int lend;    /* a statement's last line (continued in brackets) */
    int cont;    /* the line whose statement this one continues */
    int open;    /* O_... */
    int bend;    /* an opener's block's last line */
    int parent;  /* the opener whose block holds the line */
    int next;    /* the next member of an `if`, `case` or `try` chain */
    int spanEnd; /* the last line this line's text tells */
    int inSpan;  /* the line whose text tells this one */
    bool aeth, done, member, noCloser, resultClose;
    unsigned forms;
    char xl[NXL];
    char why[240];
    char defName[48];
    int usedFrom, usedTo;
    char closeText[128];
} NLine;

typedef struct {
    const char *src;
    int n;
    NLine *L;
    NVar v[500];
    int nv;
    NTy ty[16];
    int nty;
    NProc f[32];
    int nf;
    int line, curProc;
    char pre[900]; /* statements that go before the line's own (`mgetOrPut`, `mapIt`) */
    char mapName[48]; /* a declaration's name, for its `mapIt` (a model tester's round 1354) */
    bool mapUsed;
    unsigned forms;
} NCx;

static PSCAL_THREAD_LOCAL NCx g_ncx;
static PSCAL_THREAD_LOCAL char g_nimHint[6000];
static PSCAL_THREAD_LOCAL const char *g_nimLastSrc;
static PSCAL_THREAD_LOCAL size_t g_nimLastLen;
static PSCAL_THREAD_LOCAL int g_nimLastLine;

static const char *const kMainWhy = "an Aether program runs its lines from the top, so `proc main() =` and its call go";

/* ---- names and types ---- */

static bool isList(const char *t) {
    size_t n = strlen(t);
    return n > 2 && !strcmp(t + n - 2, "[]");
}

static void elemOf(const char *t, char *o, size_t n) {
    size_t k = strlen(t);
    snprintf(o, n, "%.*s", (int)(k >= 2 ? k - 2 : 0), t);
}

static bool isMap(const char *t) { return !strncmp(t, "Map[Text, ", 10); }

static void valOf(const char *t, char *o, size_t n) {
    size_t k = strlen(t);
    if (!isMap(t) || k < 12) {
        o[0] = '\0';
        return;
    }
    snprintf(o, n, "%.*s", (int)(k - 11), t + 10);
}


static NTy *findTy(NCx *cx, const char *name) {
    for (int i = 0; i < cx->nty; i++)
        if (!strcmp(cx->ty[i].name, name)) return &cx->ty[i];
    return NULL;
}

static const char *fieldTy(NTy *t, const char *f) {
    for (int i = 0; t && i < t->nf; i++)
        if (!strcmp(t->fn[i], f)) return t->ft[i];
    return NULL;
}

static NProc *findProc(NCx *cx, const char *name) {
    for (int i = 0; i < cx->nf; i++)
        if (!strcmp(cx->f[i].name, name)) return &cx->f[i];
    return NULL;
}

/* a Nim type in Aether's words */
static bool nimType(NCx *cx, const char *a, const char *b, char *o, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (startsWord(a, b, "var")) a += 3;
    trim(&a, &b);
    if (a >= b) return false;
    /* Aether's own spellings, in a program mended part way */
    if (spanIs(a, b, "Int") || spanIs(a, b, "Real") || spanIs(a, b, "Text") || spanIs(a, b, "Bool")) {
        snprintf(o, n, "%.*s", (int)(b - a), a);
        return true;
    }
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        char e[64];
        if (!nimType(cx, a, b - 2, e, sizeof(e)) || isMap(e)) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    if (startsWith(a, b, "Map[Text,") && b[-1] == ']') {
        char v[64];
        if (!nimType(cx, a + 9, b - 1, v, sizeof(v))) return false;
        snprintf(o, n, "Map[Text, %s]", v);
        return true;
    }
    static const char *const ints[] = { "int", "int8", "int16", "int32", "int64", "uint", "uint8", "uint16",
                                        "uint32", "uint64", "Natural", "Positive", NULL };
    for (int i = 0; ints[i]; i++)
        if (spanIs(a, b, ints[i])) {
            snprintf(o, n, "Int");
            return true;
        }
    if (spanIs(a, b, "float") || spanIs(a, b, "float32") || spanIs(a, b, "float64")) {
        snprintf(o, n, "Real");
        return true;
    }
    if (spanIs(a, b, "string") || spanIs(a, b, "char")) {
        snprintf(o, n, "Text");
        return true;
    }
    if (spanIs(a, b, "bool")) {
        snprintf(o, n, "Bool");
        return true;
    }
    if ((startsWith(a, b, "seq[") || startsWith(a, b, "openArray[")) && b[-1] == ']') {
        const char *in = memchr(a, '[', (size_t)(b - a)) + 1;
        char e[64];
        if (!nimType(cx, in, b - 1, e, sizeof(e)) || isMap(e)) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    if ((startsWith(a, b, "Table[") || startsWith(a, b, "TableRef[") || startsWith(a, b, "OrderedTable[")) &&
        b[-1] == ']') {
        const char *in = memchr(a, '[', (size_t)(b - a)) + 1;
        int d = 0;
        const char *comma = NULL;
        for (const char *c = in; c < b - 1 && !comma; c++) {
            if (*c == '[') d++;
            else if (*c == ']') d--;
            else if (*c == ',' && d == 0) comma = c;
        }
        char k[64], v[64];
        if (!comma || !nimType(cx, in, comma, k, sizeof(k)) || strcmp(k, "Text") ||
            !nimType(cx, comma + 1, b - 1, v, sizeof(v)))
            return false;
        snprintf(o, n, "Map[Text, %s]", v);
        return true;
    }
    char nm[48];
    if (b - a >= (long)sizeof(nm)) return false;
    snprintf(nm, sizeof(nm), "%.*s", (int)(b - a), a);
    if (findTy(cx, nm)) {
        snprintf(o, n, "%s", nm);
        return true;
    }
    return false;
}

static void zeroOf(const char *t, char *o, size_t n) {
    if (!strcmp(t, "Int")) snprintf(o, n, "0");
    else if (!strcmp(t, "Real")) snprintf(o, n, "0.0");
    else if (!strcmp(t, "Text")) snprintf(o, n, "\"\"");
    else if (!strcmp(t, "Bool")) snprintf(o, n, "false");
    else if (isList(t)) snprintf(o, n, "[]");
    else if (isMap(t)) snprintf(o, n, "{}");
    else if (t[0]) snprintf(o, n, "new %s { }", t);
    else o[0] = '\0';
}

/* the last line of the block that holds line l, or the program's last */
static int scopeEnd(NCx *cx, int l) {
    int p = cx->L[l].parent;
    return p ? cx->L[p].bend : cx->n;
}

static NVar *findV(NCx *cx, const char *a, const char *b) {
    NVar *best = NULL;
    for (int i = 0; i < cx->nv; i++) {
        NVar *v = &cx->v[i];
        if (!spanIs(a, b, v->name) || v->line > cx->line || v->end < cx->line) continue;
        best = v;
    }
    return best;
}

static NVar *addV(NCx *cx, const char *a, const char *b, const char *ty, int end);

/* `it` inside `xs.mapIt(...)`: an element, on this line only */
static void itVar(NCx *cx, const char *ty) {
    static const char kIt[] = "it";
    for (int i = cx->nv - 1; i >= 0; i--)
        if (!strcmp(cx->v[i].name, kIt) && cx->v[i].line == cx->line && cx->v[i].end == cx->line) {
            snprintf(cx->v[i].ty, sizeof(cx->v[i].ty), "%s", ty);
            return;
        }
    addV(cx, kIt, kIt + 2, ty, cx->line);
}

static bool wordOnly(const char *s) {
    if (!*s) return false;
    for (; *s; s++)
        if (!wordCh(*s)) return false;
    return true;
}

/* text w in a..b, not followed by a word character */
static bool spanHasWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    for (const char *c = a; c + n <= b; c++)
        if (!memcmp(c, w, n) && (c + n == b || !wordCh(c[n]))) return true;
    return false;
}

static NVar *addV(NCx *cx, const char *a, const char *b, const char *ty, int end) {
    if (cx->nv >= 500 || b - a <= 0 || b - a >= 48) return NULL;
    NVar *v = &cx->v[cx->nv++];
    snprintf(v->name, sizeof(v->name), "%.*s", (int)(b - a), a);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
    v->line = cx->line;
    v->end = end > 0 ? end : cx->n;
    return v;
}

static bool nameUsed(NCx *cx, const char *w) {
    for (int l = 1; l <= cx->n; l++)
        if (cx->L[l].kind == NIM_L_CODE && hasWord(cx->L[l].a, cx->L[l].b, w)) return true;
    return false;
}

/* ---- expressions ---- */

enum { NIM_P_OR = 1, NIM_P_AND, NIM_P_NOT, NIM_P_CMP, NIM_P_ADD, NIM_P_MUL, NIM_P_UN, NIM_P_ATOM };

typedef struct {
    char s[1300];
    char t[64];
    int pr;
} XV;

static bool xset(XV *v, const char *t, int pr, const char *fmt, ...) {
    char tmp[1300];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(v->s)) return false;
    memcpy(v->s, tmp, (size_t)r + 1);
    if (t != v->t) snprintf(v->t, sizeof(v->t), "%s", t); /* a caller may keep the type it has */
    v->pr = pr;
    return true;
}

static void paren(XV *v, int need) {
    if (v->pr >= need) return;
    char tmp[1300];
    snprintf(tmp, sizeof(tmp), "(%s)", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    v->pr = NIM_P_ATOM;
}

static bool isIntLit(const char *s) {
    if (*s == '-') s++;
    if (!*s) return false;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return false;
    return true;
}

/* an Int where a Real is wanted: a literal gets `.0` */
static void asReal(XV *v) {
    if (strcmp(v->t, "Int")) return;
    if (isIntLit(v->s)) {
        size_t n = strlen(v->s);
        if (n + 3 < sizeof(v->s)) memcpy(v->s + n, ".0", 3);
    }
    snprintf(v->t, sizeof(v->t), "Real");
}

/* a value as Text, for a concatenation */
static bool asText(XV *v) {
    char tmp[1300];
    if (!strcmp(v->t, "Text")) return true;
    if (!strcmp(v->t, "Int")) snprintf(tmp, sizeof(tmp), "int_to_text(%s)", v->s);
    else if (!strcmp(v->t, "Real")) snprintf(tmp, sizeof(tmp), "real_to_text(%s)", v->s);
    else return false;
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    snprintf(v->t, sizeof(v->t), "Text");
    v->pr = NIM_P_ATOM;
    return true;
}

static bool xE(NCx *cx, XV *v);

/* the expression from token `from` to `to`, exactly */
static bool xSub(NCx *cx, int from, int to, XV *v) {
    int sp = g_p, sl = g_lim;
    g_p = from;
    g_lim = to;
    bool ok = from < to && xE(cx, v) && g_p == to;
    g_p = sp;
    g_lim = sl;
    return ok;
}

/* an expression in source text a..b (a format string's `{...}`) */
static bool xText(NCx *cx, const char *a, const char *b, XV *v) {
    int snt = g_nt, sp = g_p, sl = g_lim, se = g_end;
    bool ok = lexCore(a, b);
    int to = g_nt;
    if (ok) {
        g_end = to;
        ok = xSub(cx, snt, to, v);
    }
    g_nt = snt;
    g_p = sp;
    g_lim = sl;
    g_end = se;
    return ok;
}

/* comma-separated expressions from token `from` to `to` */
static int xArgs(NCx *cx, int from, int to, XV *a, int max) {
    int n = 0, i = from;
    while (i < to) {
        int e = findTop(i, to, ",");
        if (e < 0) e = to;
        if (n >= max) return -1;
        /* a named argument (`order = Descending`) */
        if (g_t[i].k == NIM_K_ID && tIs(i + 1, "=") && i + 1 < e) return -1;
        if (!xSub(cx, i, e, &a[n])) return -1;
        n++;
        i = e + 1;
    }
    return n;
}

static bool strLit(const NTok *t, XV *v) {
    char out[1300];
    size_t k = 0;
    out[k++] = '"';
    for (const char *c = t->a; c < t->b && k + 4 < sizeof(out); c++) {
        if (t->raw) {
            if (*c == '"' && c + 1 < t->b && c[1] == '"') {
                out[k++] = '\\';
                out[k++] = '"';
                c++;
                continue;
            }
            if (*c == '\\') out[k++] = '\\';
        }
        out[k++] = *c;
    }
    out[k++] = '"';
    out[k] = '\0';
    return xset(v, "Text", NIM_P_ATOM, "%s", out);
}

static bool fmtEmit(NCx *cx, const char *a, const char *b, NBuf *o, bool asArgs, int *pieces);

static bool xCall(NCx *cx, const char *nm, XV *a, int na, XV *v);

/* `Item(name: n, moves: 1)` */
static bool xObj(NCx *cx, NTy *ty, int from, int to, XV *v) {
    char out[1300];
    NBuf o;
    binit(&o, out, sizeof(out));
    bputf(&o, "new %s {", ty->name);
    int i = from, nf = 0;
    while (i < to) {
        int e = findTop(i, to, ",");
        if (e < 0) e = to;
        if (g_t[i].k != NIM_K_ID || !tIs(i + 1, ":")) return false;
        char f[32];
        tokText(i, f, sizeof(f));
        const char *ft = fieldTy(ty, f);
        XV x;
        if (!ft || !xSub(cx, i + 2, e, &x)) return false;
        if (!strcmp(ft, "Real")) asReal(&x);
        bputf(&o, "%s %s: %s", nf ? "," : "", f, x.s);
        nf++;
        i = e + 1;
    }
    bput(&o, nf ? " }" : " }");
    cx->forms |= NIM_F_TYPE;
    return o.ok && xset(v, ty->name, NIM_P_ATOM, "%s", out);
}

/* `if c: a elif d: b else: e` as a value (a model tester's round 1354) */
static bool xIfExpr(NCx *cx, XV *v) {
    int end = g_lim, i = g_p;
    char out[1300];
    NBuf o;
    binit(&o, out, sizeof(out));
    char ty[64] = "";
    for (bool first = true;; first = false) {
        int col = findTop(i + 1, end, ":");
        if (col < 0) return false;
        int ne = findTop(col + 1, end, "else"), nl = findTop(col + 1, end, "elif");
        int nx = ne < 0 ? nl : nl < 0 ? ne : (ne < nl ? ne : nl);
        if (nx < 0) return false;
        XV c, a;
        if (!xSub(cx, i + 1, col, &c) || !xSub(cx, col + 1, nx, &a)) return false;
        bputf(&o, "%sif %s { %s }", first ? "" : " else ", c.s, a.s);
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", a.t);
        if (tIs(nx, "elif")) {
            i = nx;
            continue;
        }
        XV e;
        if (!tIs(nx + 1, ":") || !xSub(cx, nx + 2, end, &e)) return false;
        bputf(&o, " else { %s }", e.s);
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", e.t);
        break;
    }
    g_p = end;
    cx->forms |= NIM_F_BLOCK;
    return o.ok && xset(v, ty, NIM_P_OR, "%s", out);
}

/* `xs.mapIt(f(it))`: a list built before the line (a model tester's round 1354) */
static bool xMapIt(NCx *cx, XV *v, XV *body) {
    char nm[48];
    if (cx->mapName[0] && !cx->mapUsed) {
        snprintf(nm, sizeof(nm), "%s", cx->mapName);
        cx->mapUsed = true;
    } else {
        char base[24] = "mapped";
        if (wordOnly(v->s) && strlen(v->s) < sizeof(base)) snprintf(base, sizeof(base), "%s", v->s);
        const char *f = !strncmp(body->s, "it.", 3) ? body->s + 3 : NULL;
        if (f && wordOnly(f) && strlen(f) < 20) snprintf(nm, sizeof(nm), "%s%c%ss", base, toupper((unsigned char)f[0]), f + 1);
        else snprintf(nm, sizeof(nm), "%sMapped", base);
        if (findV(cx, nm, nm + strlen(nm))) return false;
    }
    if (!body->t[0]) return false;
    char lt[64];
    snprintf(lt, sizeof(lt), "%s[]", body->t);
    size_t u = strlen(cx->pre);
    int r = snprintf(cx->pre + u, sizeof(cx->pre) - u, "let %s: %s = []; loop it in %s { %s = %s + [%s]; } ", nm, lt,
                     v->s, nm, nm, body->s);
    if (r < 0 || (size_t)r >= sizeof(cx->pre) - u) return false;
    cx->forms |= NIM_F_MAPIT;
    return xset(v, lt, NIM_P_ATOM, "%s", nm);
}

static bool xAtom(NCx *cx, XV *v) {
    if (atEnd()) return false;
    NTok *t = &g_t[g_p];
    char w[64];
    if (t->k == NIM_K_NUM) {
        char num[64];
        size_t k = 0;
        for (const char *c = t->a; c < t->b && *c != '\'' && k + 1 < sizeof(num); c++)
            if (*c != '_') num[k++] = *c;
        num[k] = '\0';
        g_p++;
        return xset(v, t->real ? "Real" : "Int", NIM_P_ATOM, "%s", num);
    }
    if (t->k == NIM_K_STR) {
        g_p++;
        return strLit(t, v);
    }
    if (t->k == NIM_K_CHR) {
        g_p++;
        return xset(v, "Text", NIM_P_ATOM, "\"%.*s\"", (int)(t->b - t->a), t->a);
    }
    if (t->k == NIM_K_FSTR) {
        g_p++;
        char out[1300];
        NBuf o;
        binit(&o, out, sizeof(out));
        int pieces = 0;
        if (!fmtEmit(cx, t->a, t->b, &o, false, &pieces) || !o.ok) return false;
        cx->forms |= NIM_F_FMT;
        return xset(v, "Text", pieces > 1 ? NIM_P_ADD : NIM_P_ATOM, "%s", out);
    }
    if (t->k == NIM_K_OP) {
        bool seq = at("@") && tIs(g_p + 1, "[");
        if (at("(")) {
            int c = closeOf(g_p);
            if (c < 0 || findTop(g_p + 1, c, ",") >= 0) return false;
            XV in;
            if (!xSub(cx, g_p + 1, c, &in)) return false;
            g_p = c + 1;
            return xset(v, in.t, NIM_P_ATOM, "(%s)", in.s);
        }
        if (seq || at("[")) {
            int o0 = seq ? g_p + 1 : g_p;
            int c = closeOf(o0);
            if (c < 0) return false;
            XV *el = (XV *)malloc(sizeof(XV) * 40);
            if (!el) return false;
            int n = xArgs(cx, o0 + 1, c, el, 40);
            if (n < 0) {
                free(el);
                return false;
            }
            char out[1300];
            NBuf o;
            binit(&o, out, sizeof(out));
            bput(&o, "[");
            char ty[64] = "";
            bool real = false;
            for (int i = 0; i < n; i++) {
                if (!strcmp(el[i].t, "Real")) real = true;
                if (!ty[0]) snprintf(ty, sizeof(ty), "%s", el[i].t);
            }
            for (int i = 0; i < n; i++) {
                if (real) asReal(&el[i]);
                bputf(&o, "%s%s", i ? ", " : "", el[i].s);
            }
            bput(&o, "]");
            free(el);
            g_p = c + 1;
            if (real) snprintf(ty, sizeof(ty), "Real");
            char lt[64] = "";
            if (ty[0]) snprintf(lt, sizeof(lt), "%s[]", ty);
            cx->forms |= NIM_F_SEQ;
            return o.ok && xset(v, lt, NIM_P_ATOM, "%s", out);
        }
        return false;
    }
    if (t->k != NIM_K_ID) return false;
    tokText(g_p, w, sizeof(w));
    if (!strcmp(w, "if")) return xIfExpr(cx, v);
    if (!strcmp(w, "true") || !strcmp(w, "false")) {
        g_p++;
        return xset(v, "Bool", NIM_P_ATOM, "%s", w);
    }
    if (!strcmp(w, "nil")) return false;
    /* `initTable[string, Item]()`, `newSeq[int]()` */
    if (tIs(g_p + 1, "[")) {
        int c = closeOf(g_p + 1);
        if (c > 0 && tIs(c + 1, "(")) {
            int c2 = closeOf(c + 1);
            if (c2 < 0) return false;
            const char *ta = g_t[g_p + 2].a, *tb = g_t[c].a;
            char ty[64];
            if (!strcmp(w, "initTable") || !strcmp(w, "newTable") || !strcmp(w, "initOrderedTable") ||
                !strcmp(w, "newOrderedTable")) {
                char full[128];
                snprintf(full, sizeof(full), "Table[%.*s]", (int)(tb - ta), ta);
                if (!nimType(cx, full, full + strlen(full), ty, sizeof(ty))) return false;
                g_p = c2 + 1;
                cx->forms |= NIM_F_TABLE;
                return xset(v, ty, NIM_P_ATOM, "{}");
            }
            /* `initCountTable[string]()`: a map of counts (a model tester's round 1354) */
            if (!strcmp(w, "initCountTable") || !strcmp(w, "newCountTable")) {
                if (c2 != c + 2 || !nimType(cx, ta, tb, ty, sizeof(ty)) || strcmp(ty, "Text")) return false;
                g_p = c2 + 1;
                cx->forms |= NIM_F_COUNT;
                return xset(v, "Map[Text, Int]", NIM_P_ATOM, "{}");
            }
            if (!strcmp(w, "newSeq") || !strcmp(w, "newSeqOfCap")) {
                char e[64];
                if (!nimType(cx, ta, tb, e, sizeof(e))) return false;
                if (!strcmp(w, "newSeq") && c2 != c + 2) return false;
                snprintf(ty, sizeof(ty), "%s[]", e);
                g_p = c2 + 1;
                cx->forms |= NIM_F_SEQ;
                return xset(v, ty, NIM_P_ATOM, "[]");
            }
            return false;
        }
    }
    if (tIs(g_p + 1, "(")) {
        int c = closeOf(g_p + 1);
        if (c < 0) return false;
        NTy *ty = findTy(cx, w);
        if (ty) {
            bool ok = xObj(cx, ty, g_p + 2, c, v);
            g_p = c + 1;
            return ok;
        }
        XV *a = (XV *)malloc(sizeof(XV) * 6);
        if (!a) return false;
        int na = xArgs(cx, g_p + 2, c, a, 6);
        g_p = c + 1;
        bool ok = na >= 0 && xCall(cx, w, a, na, v);
        free(a);
        return ok;
    }
    g_p++;
    if (!strcmp(w, "SortOrder") && at(".") && g_p + 1 < g_lim && g_t[g_p + 1].k == NIM_K_ID) {
        tokText(g_p + 1, w, sizeof(w));
        g_p += 2;
        return xset(v, "", NIM_P_ATOM, "%s", w);
    }
    NVar *var = findV(cx, t->a, t->b);
    return xset(v, var ? var->ty : "", NIM_P_ATOM, "%s", w);
}

static bool xPost(NCx *cx, XV *v) {
    if (!xAtom(cx, v)) return false;
    for (;;) {
        if (at(".") && g_p + 1 < g_lim && g_t[g_p + 1].k == NIM_K_ID) {
            char m[48];
            tokText(g_p + 1, m, sizeof(m));
            g_p += 2;
            NTy *ty = findTy(cx, v->t);
            const char *ft = ty ? fieldTy(ty, m) : NULL;
            if (ft && !at("(")) {
                paren(v, NIM_P_ATOM);
                char tmp[1300];
                snprintf(tmp, sizeof(tmp), "%s.%s", v->s, m);
                if (!xset(v, ft, NIM_P_ATOM, "%s", tmp)) return false;
                continue;
            }
            if (!strcmp(m, "mapIt") && at("(")) {
                int c = closeOf(g_p);
                if (c < 0 || !isList(v->t)) return false;
                char el[64];
                elemOf(v->t, el, sizeof(el));
                itVar(cx, el);
                XV body;
                if (!xSub(cx, g_p + 1, c, &body)) return false;
                g_p = c + 1;
                if (!xMapIt(cx, v, &body)) return false;
                cx->forms |= NIM_F_METHOD;
                continue;
            }
            XV *a = (XV *)malloc(sizeof(XV) * 6);
            if (!a) return false;
            a[0] = *v;
            int na = 1;
            if (at("(")) {
                int c = closeOf(g_p);
                int k = c < 0 ? -1 : xArgs(cx, g_p + 1, c, a + 1, 5);
                if (k < 0) {
                    free(a);
                    return false;
                }
                na += k;
                g_p = c + 1;
            }
            bool ok = xCall(cx, m, a, na, v);
            free(a);
            if (!ok) return false;
            cx->forms |= NIM_F_METHOD;
            continue;
        }
        if (at("[")) {
            int c = closeOf(g_p);
            if (c < 0) return false;
            for (int k = g_p + 1; k < c; k++)
                if (tIs(k, "..") || tIs(k, "..<") || tIs(k, "^")) return false;
            XV ix;
            if (!xSub(cx, g_p + 1, c, &ix)) return false;
            char ty[64] = "";
            if (isList(v->t)) elemOf(v->t, ty, sizeof(ty));
            else if (isMap(v->t)) valOf(v->t, ty, sizeof(ty));
            else if (!strcmp(v->t, "Text")) snprintf(ty, sizeof(ty), "Text");
            paren(v, NIM_P_ATOM);
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "%s[%s]", v->s, ix.s);
            if (!xset(v, ty, NIM_P_ATOM, "%s", tmp)) return false;
            g_p = c + 1;
            continue;
        }
        break;
    }
    return true;
}

static bool xUn(NCx *cx, XV *v) {
    if (pscalStackLow()) return false;
    if (at("-")) {
        g_p++;
        XV x;
        if (!xUn(cx, &x)) return false;
        paren(&x, NIM_P_UN);
        return xset(v, x.t, NIM_P_UN, "-%s", x.s);
    }
    if (at("$")) {
        g_p++;
        XV x;
        if (!xUn(cx, &x)) return false;
        cx->forms |= NIM_F_FMT;
        if (!asText(&x)) return false;
        *v = x;
        return true;
    }
    if (at("not")) {
        g_p++;
        XV x;
        if (!xUn(cx, &x)) return false;
        paren(&x, NIM_P_UN);
        cx->forms |= NIM_F_OP;
        return xset(v, "Bool", NIM_P_UN, "!%s", x.s);
    }
    return xPost(cx, v);
}

static bool xMul(NCx *cx, XV *v) {
    if (!xUn(cx, v)) return false;
    for (;;) {
        const char *op = at("*") ? "*" : at("/") ? "/" : at("div") ? "div" : at("mod") ? "%" : NULL;
        if (!op) return true;
        g_p++;
        XV r;
        if (!xUn(cx, &r)) return false;
        if (!strcmp(op, "%")) cx->forms |= NIM_F_OP;
        paren(v, NIM_P_MUL);
        paren(&r, NIM_P_MUL + 1);
        const char *t = !strcmp(op, "/") || !strcmp(v->t, "Real") || !strcmp(r.t, "Real") ? "Real" : "Int";
        if (!strcmp(op, "div") || !strcmp(op, "%")) t = "Int";
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, op, r.s);
        if (!xset(v, t, NIM_P_MUL, "%s", tmp)) return false;
    }
}

static bool xAdd(NCx *cx, XV *v) {
    if (!xMul(cx, v)) return false;
    for (;;) {
        const char *op = at("+") ? "+" : at("-") ? "-" : NULL;
        if (!op) return true;
        g_p++;
        XV r;
        if (!xMul(cx, &r)) return false;
        paren(v, NIM_P_ADD);
        paren(&r, NIM_P_ADD + 1);
        const char *t = !strcmp(v->t, "Real") || !strcmp(r.t, "Real") ? "Real" : !strcmp(v->t, "Int") ? "Int" : v->t;
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, op, r.s);
        if (!xset(v, t, NIM_P_ADD, "%s", tmp)) return false;
    }
}

/* `a & b`: texts (or lists) joined */
static bool xAmp(NCx *cx, XV *v) {
    if (!xAdd(cx, v)) return false;
    bool first = true;
    while (at("&")) {
        g_p++;
        XV r;
        if (!xAdd(cx, &r)) return false;
        /* texts join in any grouping; numbers keep theirs */
        bool texts = !strcmp(v->t, "Text") && !strcmp(r.t, "Text");
        if (first && v->pr <= NIM_P_ADD && !texts) paren(v, NIM_P_ATOM);
        if (r.pr <= NIM_P_ADD && !texts) paren(&r, NIM_P_ATOM);
        if (strcmp(v->t, r.t) && !(isList(v->t) && isList(r.t))) {
            if (!strcmp(v->t, "Text") && strcmp(r.t, "Text")) return false;
        }
        cx->forms |= NIM_F_OP;
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s + %s", v->s, r.s);
        char t[64];
        snprintf(t, sizeof(t), "%s", v->t);
        if (!xset(v, t, NIM_P_ADD, "%s", tmp)) return false;
        first = false;
    }
    return true;
}

static bool xCmp(NCx *cx, XV *v) {
    if (!xAmp(cx, v)) return false;
    static const char *const ops[] = { "==", "!=", "<=", ">=", "<", ">", NULL };
    for (int i = 0; ops[i]; i++)
        if (at(ops[i])) {
            g_p++;
            XV r;
            if (!xAmp(cx, &r)) return false;
            if (!strcmp(v->t, "Real")) asReal(&r);
            if (!strcmp(r.t, "Real")) asReal(v);
            paren(v, NIM_P_CMP + 1);
            paren(&r, NIM_P_CMP + 1);
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, ops[i], r.s);
            return xset(v, "Bool", NIM_P_CMP, "%s", tmp);
        }
    bool notin = at("notin");
    if (notin || at("in")) {
        g_p++;
        XV r;
        if (!xAmp(cx, &r)) return false;
        char tmp[1300];
        if (at("..") || at("..<")) {
            bool open = at("..<");
            g_p++;
            XV hi;
            if (!xAmp(cx, &hi)) return false;
            paren(v, NIM_P_CMP + 1);
            snprintf(tmp, sizeof(tmp), "%s%s >= %s && %s %s %s%s", notin ? "!(" : "", v->s, r.s, v->s, open ? "<" : "<=",
                     hi.s, notin ? ")" : "");
            return xset(v, "Bool", notin ? NIM_P_UN : NIM_P_AND, "%s", tmp);
        }
        if (isMap(r.t)) {
            snprintf(tmp, sizeof(tmp), "%shas(%s, %s)", notin ? "!" : "", r.s, v->s);
            cx->forms |= NIM_F_TABLE;
        } else if (isList(r.t) || !strcmp(r.t, "Text"))
            snprintf(tmp, sizeof(tmp), "%scontains(%s, %s)", notin ? "!" : "", r.s, v->s);
        else return false;
        return xset(v, "Bool", notin ? NIM_P_UN : NIM_P_ATOM, "%s", tmp);
    }
    return true;
}

static bool xNot(NCx *cx, XV *v) { return xCmp(cx, v); }

static bool xAnd(NCx *cx, XV *v) {
    if (!xNot(cx, v)) return false;
    while (at("and")) {
        g_p++;
        XV r;
        if (!xNot(cx, &r)) return false;
        paren(v, NIM_P_AND);
        paren(&r, NIM_P_AND);
        cx->forms |= NIM_F_OP;
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s && %s", v->s, r.s);
        if (!xset(v, "Bool", NIM_P_AND, "%s", tmp)) return false;
    }
    return true;
}

static bool xOr(NCx *cx, XV *v) {
    if (!xAnd(cx, v)) return false;
    while (at("or")) {
        g_p++;
        XV r;
        if (!xAnd(cx, &r)) return false;
        paren(v, NIM_P_OR);
        paren(&r, NIM_P_OR);
        cx->forms |= NIM_F_OP;
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s || %s", v->s, r.s);
        if (!xset(v, "Bool", NIM_P_OR, "%s", tmp)) return false;
    }
    return true;
}

static bool xE(NCx *cx, XV *v) { return xOr(cx, v); }

/* a call, `f(a, b)` or `a.f(b)` */
static bool xCall(NCx *cx, const char *nm, XV *a, int na, XV *v) {
#define IS(w) (!strcmp(nm, (w)))
    char et[64];
    if (IS("len") && na == 1) return xset(v, "Int", NIM_P_ATOM, "length(%s)", a[0].s);
    if ((IS("toLowerAscii") || IS("toLower")) && na == 1) return xset(v, "Text", NIM_P_ATOM, "lower(%s)", a[0].s);
    if ((IS("toUpperAscii") || IS("toUpper")) && na == 1) return xset(v, "Text", NIM_P_ATOM, "upper(%s)", a[0].s);
    if (IS("strip") && na == 1) return xset(v, "Text", NIM_P_ATOM, "trim(%s)", a[0].s);
    if (IS("split") && na == 2) return xset(v, "Text[]", NIM_P_ATOM, "split(%s, %s)", a[0].s, a[1].s);
    if (IS("join") && na == 2) return xset(v, "Text", NIM_P_ATOM, "join(%s, %s)", a[0].s, a[1].s);
    if (IS("join") && na == 1) return xset(v, "Text", NIM_P_ATOM, "join(%s, \"\")", a[0].s);
    if ((IS("contains") || IS("hasKey")) && na == 2) {
        if (isMap(a[0].t)) {
            cx->forms |= NIM_F_TABLE;
            return xset(v, "Bool", NIM_P_ATOM, "has(%s, %s)", a[0].s, a[1].s);
        }
        return IS("contains") && xset(v, "Bool", NIM_P_ATOM, "contains(%s, %s)", a[0].s, a[1].s);
    }
    if (IS("getOrDefault") && (na == 2 || na == 3) && isMap(a[0].t)) {
        valOf(a[0].t, et, sizeof(et));
        char z[96];
        if (na == 3) {
            if (!strcmp(et, "Real")) asReal(&a[2]);
            snprintf(z, sizeof(z), "%s", a[2].s);
        } else zeroOf(et, z, sizeof(z));
        if (!z[0]) return false;
        cx->forms |= NIM_F_TABLE;
        return xset(v, et, NIM_P_ATOM, "get(%s, %s, %s)", a[0].s, a[1].s, z);
    }
    /* `t.mgetOrPut(k, v)`: the entry, put first when it is missing */
    if (IS("mgetOrPut") && na == 3 && isMap(a[0].t)) {
        valOf(a[0].t, et, sizeof(et));
        if (!strcmp(et, "Real")) asReal(&a[2]);
        size_t u = strlen(cx->pre);
        int r = snprintf(cx->pre + u, sizeof(cx->pre) - u, "if !has(%s, %s) { %s[%s] = %s; } ", a[0].s, a[1].s,
                         a[0].s, a[1].s, a[2].s);
        if (r < 0 || (size_t)r >= sizeof(cx->pre) - u) return false;
        cx->forms |= NIM_F_TABLE;
        return xset(v, et, NIM_P_ATOM, "%s[%s]", a[0].s, a[1].s);
    }
    if ((IS("toFloat") || IS("float") || IS("float64")) && na == 1) {
        cx->forms |= NIM_F_CONV;
        if (!strcmp(a[0].t, "Real")) return xset(v, "Real", a[0].pr, "%s", a[0].s);
        return xset(v, "Real", NIM_P_ATOM, "real(%s)", a[0].s);
    }
    if (IS("toInt") && na == 1) return xset(v, "Int", NIM_P_ATOM, "round(%s)", a[0].s);
    if (IS("int") && na == 1) {
        if (!strcmp(a[0].t, "Int")) return xset(v, "Int", a[0].pr, "%s", a[0].s);
        return xset(v, "Int", NIM_P_ATOM, "trunc(%s)", a[0].s);
    }
    if (IS("formatFloat") && (na == 3 || na == 2)) {
        if (na == 3 && strcmp(a[1].s, "ffDecimal")) return false;
        if (na == 2 && strcmp(a[1].s, "ffDecimal")) return false;
        const char *d = na == 3 ? a[2].s : "6";
        cx->forms |= NIM_F_FMT;
        if (!strcmp(a[0].t, "Int")) return xset(v, "Text", NIM_P_ATOM, "format_float(real(%s), %s)", a[0].s, d);
        return xset(v, "Text", NIM_P_ATOM, "format_float(%s, %s)", a[0].s, d);
    }
    if (IS("abs") && na == 1) return xset(v, a[0].t, NIM_P_ATOM, "abs(%s)", a[0].s);
    if ((IS("min") || IS("max")) && na == 2) {
        const char *t = !strcmp(a[0].t, "Real") || !strcmp(a[1].t, "Real") ? "Real" : a[0].t;
        if (!strcmp(t, "Real")) {
            asReal(&a[0]);
            asReal(&a[1]);
        }
        return xset(v, t, NIM_P_ATOM, "%s(%s, %s)", nm, a[0].s, a[1].s);
    }
    if ((IS("min") || IS("max")) && na == 1 && isList(a[0].t)) {
        elemOf(a[0].t, et, sizeof(et));
        return xset(v, et, NIM_P_ATOM, "%s_of(%s)", nm, a[0].s);
    }
    if (IS("sum") && na == 1 && isList(a[0].t)) {
        elemOf(a[0].t, et, sizeof(et));
        return xset(v, et, NIM_P_ATOM, "sum(%s)", a[0].s);
    }
    if (IS("sorted") && (na == 1 || na == 2) && isList(a[0].t)) {
        bool desc = na == 2 && !strcmp(a[1].s, "Descending");
        if (na == 2 && !desc && strcmp(a[1].s, "Ascending")) return false;
        cx->forms |= NIM_F_SORT;
        return xset(v, a[0].t, NIM_P_ATOM, "%s(%s)", desc ? "sorted_desc" : "sorted", a[0].s);
    }
    if (IS("reversed") && na == 1) return xset(v, a[0].t, NIM_P_ATOM, "reversed(%s)", a[0].s);
    if (IS("toSeq") && na == 1) {
        if (!strncmp(a[0].s, "keys(", 5) || !strncmp(a[0].s, "values(", 7) || isList(a[0].t)) {
            cx->forms |= NIM_F_TABLE;
            *v = a[0];
            return true;
        }
        return false;
    }
    if ((IS("keys") || IS("values")) && na == 1 && isMap(a[0].t)) {
        if (IS("keys")) snprintf(et, sizeof(et), "Text[]");
        else {
            char vt[64];
            valOf(a[0].t, vt, sizeof(vt));
            snprintf(et, sizeof(et), "%s[]", vt);
        }
        cx->forms |= NIM_F_TABLE;
        return xset(v, et, NIM_P_ATOM, "%s(%s)", nm, a[0].s);
    }
    if ((IS("startsWith") || IS("endsWith")) && na == 2)
        return xset(v, "Bool", NIM_P_ATOM, "%s(%s, %s)", IS("startsWith") ? "starts_with" : "ends_with", a[0].s, a[1].s);
    if (IS("replace") && na == 3) return xset(v, "Text", NIM_P_ATOM, "replace(%s, %s, %s)", a[0].s, a[1].s, a[2].s);
    if (IS("repeat") && na == 2 && !strcmp(a[0].t, "Text"))
        return xset(v, "Text", NIM_P_ATOM, "repeat(%s, %s)", a[0].s, a[1].s);
    if (IS("find") && na == 2) return xset(v, "Int", NIM_P_ATOM, "index_of(%s, %s)", a[0].s, a[1].s);
    if (IS("count") && na == 2) return xset(v, "Int", NIM_P_ATOM, "count(%s, %s)", a[0].s, a[1].s);
    if (IS("parseInt") || IS("parseFloat")) {
        cx->forms |= NIM_F_TRY;
        return false;
    }
    if ((IS("ord") || IS("chr")) && na == 1) return xset(v, IS("ord") ? "Int" : "Text", NIM_P_ATOM, "%s(%s)", nm, a[0].s);
    if ((IS("sqrt") || IS("ln") || IS("exp")) && na == 1) return xset(v, "Real", NIM_P_ATOM, "%s(%s)", nm, a[0].s);
    if (IS("pow") && na == 2) return xset(v, "Real", NIM_P_ATOM, "pow(%s, %s)", a[0].s, a[1].s);
    if ((IS("floor") || IS("ceil") || IS("round")) && na == 1) return xset(v, "Int", NIM_P_ATOM, "%s(%s)", nm, a[0].s);
    NProc *f = findProc(cx, nm);
    if (f && !f->cmp && !f->isMain && f->np == na) {
        char out[1300];
        NBuf o;
        binit(&o, out, sizeof(out));
        bputf(&o, "%s(", nm);
        for (int i = 0; i < na; i++) {
            if (!strcmp(f->pt[i], "Real")) asReal(&a[i]);
            bputf(&o, "%s%s", i ? ", " : "", a[i].s);
        }
        bput(&o, ")");
        cx->forms |= NIM_F_PROC;
        return o.ok && xset(v, f->ret, NIM_P_ATOM, "%s", out);
    }
    return false;
#undef IS
}

/* a format string's pieces: `println` arguments, or one Text */
static bool fmtEmit(NCx *cx, const char *a, const char *b, NBuf *o, bool asArgs, int *pieces) {
    char lit[1300];
    size_t ll = 0;
    int n = 0;
    const char *c = a;
    while (c <= b) {
        bool flush = c == b || (*c == '{' && !(c + 1 < b && c[1] == '{'));
        if (flush && ll) {
            lit[ll] = '\0';
            bputf(o, "%s\"%s\"", n ? (asArgs ? ", " : " + ") : "", lit);
            n++;
            ll = 0;
        }
        if (c == b) break;
        if ((*c == '{' && c + 1 < b && c[1] == '{') || (*c == '}' && c + 1 < b && c[1] == '}')) {
            if (ll + 2 < sizeof(lit)) lit[ll++] = *c;
            c += 2;
            continue;
        }
        if (*c == '\\' && c + 1 < b) {
            if (ll + 3 < sizeof(lit)) {
                lit[ll++] = c[0];
                lit[ll++] = c[1];
            }
            c += 2;
            continue;
        }
        if (*c == '{') {
            const char *e = memchr(c, '}', (size_t)(b - c));
            if (!e) return false;
            const char *xa = c + 1, *xb = e, *spec = NULL;
            for (const char *z = xa; z < xb; z++)
                if (*z == ':') {
                    spec = z + 1;
                    xb = z;
                    break;
                }
            XV x;
            if (!xText(cx, xa, xb, &x)) return false;
            if (spec) {
                int d = -1;
                char sp[16];
                snprintf(sp, sizeof(sp), "%.*s", (int)(e - spec), spec);
                if (sp[0] == '.' && isdigit((unsigned char)sp[1]) && (sp[2] == 'f' || sp[2] == '\0')) d = sp[1] - '0';
                if (d < 0) return false;
                char tmp[1300];
                snprintf(tmp, sizeof(tmp), "format_float(%s%s%s, %d)", strcmp(x.t, "Int") ? "" : "real(", x.s,
                         strcmp(x.t, "Int") ? "" : ")", d);
                xset(&x, "Text", NIM_P_ATOM, "%s", tmp);
            }
            if (!asArgs) {
                if (!asText(&x)) return false;
                if (x.pr <= NIM_P_ADD) paren(&x, NIM_P_ATOM);
            }
            bputf(o, "%s%s", n ? (asArgs ? ", " : " + ") : "", x.s);
            n++;
            c = e + 1;
            continue;
        }
        if (*c == '"') {
            if (ll + 3 < sizeof(lit)) {
                lit[ll++] = '\\';
                lit[ll++] = '"';
            }
            c++;
            continue;
        }
        if (ll + 2 < sizeof(lit)) lit[ll++] = *c;
        c++;
    }
    if (!n && !asArgs) bput(o, "\"\"");
    if (pieces) *pieces = n;
    return o->ok;
}

/* ---- comparing functions ---- */

static bool keyOperand(const char *x, const char *p, char *field, size_t fn) {
    size_t l = strlen(p);
    if (strncmp(x, p, l)) return false;
    x += l;
    if (!*x) {
        field[0] = '\0';
        return true;
    }
    if (*x != '.' || !identStart(x[1])) return false;
    for (const char *c = x + 1; *c; c++)
        if (!wordCh(*c)) return false;
    snprintf(field, fn, "%s", x + 1);
    return true;
}

/* `cmp(a.f, b.f)`, `-cmp(...)`, `cmp(b.f, a.f)`, `a.f - b.f` (spaces gone): a key */
static bool keyExpr(const char *e, const char *p1, const char *p2, NKey *k) {
    bool neg = false;
    if (*e == '-') {
        neg = true;
        e++;
    }
    if (!strncmp(e, "system.", 7)) e += 7;
    char x[96], y[96];
    if (!strncmp(e, "cmp(", 4)) {
        const char *c = e + 4;
        const char *comma = strchr(c, ',');
        const char *close = comma ? strchr(comma, ')') : NULL;
        if (!comma || !close || close[1] || comma - c >= 96 || close - comma - 1 >= 96) return false;
        snprintf(x, sizeof(x), "%.*s", (int)(comma - c), c);
        snprintf(y, sizeof(y), "%.*s", (int)(close - comma - 1), comma + 1);
    } else {
        const char *m = strchr(e, '-');
        if (!m || m - e >= 96 || strlen(m + 1) >= 96) return false;
        snprintf(x, sizeof(x), "%.*s", (int)(m - e), e);
        snprintf(y, sizeof(y), "%s", m + 1);
    }
    char f1[32], f2[32];
    bool rev;
    if (keyOperand(x, p1, f1, sizeof(f1)) && keyOperand(y, p2, f2, sizeof(f2))) rev = false;
    else if (keyOperand(x, p2, f1, sizeof(f1)) && keyOperand(y, p1, f2, sizeof(f2))) rev = true;
    else return false;
    if (strcmp(f1, f2)) return false;
    snprintf(k->field, sizeof(k->field), "%s", f1);
    k->desc = rev != neg;
    return true;
}

/* a comparing function's body: its keys, primary first, or -1 (it computes) */
static int cmpKeysText(const char *a, const char *b, const char *p1, const char *p2, NKey *k, int max) {
    char buf[1600];
    size_t n = 0;
    for (const char *c = a; c < b && n + 2 < sizeof(buf); c++) {
        if (*c == ' ' || *c == '\t' || *c == '\r') continue;
        if (*c == '#') {
            while (c < b && *c != '\n') c++;
            c--;
            continue;
        }
        if (*c == '\n' || *c == ';') {
            if (n && buf[n - 1] != ';' && buf[n - 1] != ':') buf[n++] = ';';
            continue;
        }
        buf[n++] = *c;
    }
    buf[n] = '\0';
    int nk = 0;
    char tie[48] = "";
    char *save = NULL;
    for (char *st = strtok_r(buf, ";", &save); st; st = strtok_r(NULL, ";", &save)) {
        char *e = NULL;
        if (!strncmp(st, "let", 3) || !strncmp(st, "var", 3)) {
            char *eq = strchr(st, '=');
            if (!eq || eq[1] == '=' || eq - st - 3 <= 0 || eq - st - 3 >= 48) return -1;
            snprintf(tie, sizeof(tie), "%.*s", (int)(eq - st - 3), st + 3);
            e = eq + 1;
        } else if (!strncmp(st, "result=", 7)) {
            snprintf(tie, sizeof(tie), "result");
            e = st + 7;
        } else if (!strncmp(st, "if", 2)) {
            char *col = strchr(st, ':');
            if (!col) return -1;
            char *then = col + 1;
            if (!strncmp(then, "return", 6) && (!then[6] || (tie[0] && !strcmp(then + 6, tie)))) continue;
            if (!strncmp(then, "return", 6)) e = then + 6;
            else {
                char *eq = strchr(then, '=');
                if (!eq || eq[1] == '=') return -1;
                e = eq + 1;
            }
        } else if (!strncmp(st, "return", 6)) {
            if (tie[0] && !strcmp(st + 6, tie)) continue;
            e = st + 6;
        } else if (tie[0] && !strncmp(st, tie, strlen(tie)) && st[strlen(tie)] == '=')
            e = st + strlen(tie) + 1;
        else if (tie[0] && !strcmp(st, tie))
            continue;
        else e = st;
        if (nk >= max) return -1;
        if (!keyExpr(e, p1, p2, &k[nk])) return -1;
        nk++;
    }
    return nk > 0 ? nk : -1;
}

/* ---- statements ---- */

static bool isAethLine(const char *a, const char *b);

/* the source of line l's statement, through the lines it continues on */
static void stmtText(NCx *cx, int l, const char **a, const char **b) {
    *a = cx->L[l].a;
    *b = cx->L[cx->L[l].lend ? cx->L[l].lend : l].b;
}

static int xStmtText(NCx *cx, const char *a, const char *b, NBuf *o, char *why, size_t wn);

/* `echo a, b` and `echo &"..."` */
static int xEcho(NCx *cx, int from, int to, NBuf *o, bool newline) {
    if (tIs(from, "(") && closeOf(from) == to - 1) {
        from++;
        to--;
    }
    char out[1500];
    NBuf ab;
    binit(&ab, out, sizeof(out));
    int n = 0, i = from;
    while (i < to) {
        int e = findTop(i, to, ",");
        if (e < 0) e = to;
        if (n) bput(&ab, ", ");
        if (g_t[i].k == NIM_K_FSTR && e == i + 1) {
            int pieces = 0;
            if (!fmtEmit(cx, g_t[i].a, g_t[i].b, &ab, true, &pieces)) return NIM_R_FAIL;
            cx->forms |= NIM_F_FMT;
        } else {
            int s = i;
            if (tIs(s, "$")) s++;
            XV x;
            if (!xSub(cx, s, e, &x)) return NIM_R_FAIL;
            bput(&ab, x.s);
        }
        n++;
        i = e + 1;
    }
    bputf(o, "fx { %s(%s); }", newline ? "println" : "print", out);
    cx->forms |= NIM_F_ECHO;
    return ab.ok && o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* `xs.sort(...)`'s argument tokens from..to on list `xs`: the Aether sort */
static int xSortArgs(NCx *cx, const XV *xs, int from, int to, NBuf *o) {
    char el[64];
    if (!isList(xs->t)) return NIM_R_FAIL;
    elemOf(xs->t, el, sizeof(el));
    NTy *st = findTy(cx, el);
    NKey keys[4];
    int nk = 0;
    bool desc = false;
    if (from == to) nk = 0;
    else if (tIs(from, "proc") || tIs(from, "func")) {
        /* `proc (a, b: T): int = body` */
        int op = from + 1;
        if (!tIs(op, "(")) return NIM_R_FAIL;
        int cp = closeOf(op);
        if (cp < 0) return NIM_R_FAIL;
        char p1[32] = "", p2[32] = "";
        int np = 0;
        for (int k = op + 1; k < cp; k++)
            if (g_t[k].k == NIM_K_ID && (tIs(k + 1, ",") || tIs(k + 1, ":")) && !tIs(k - 1, ":")) {
                if (np == 0) tokText(k, p1, sizeof(p1));
                else if (np == 1) tokText(k, p2, sizeof(p2));
                np++;
            }
        int eq = findTop(cp + 1, to, "=");
        if (np != 2 || eq < 0 || eq + 1 >= to) return NIM_R_FAIL;
        nk = cmpKeysText(g_t[eq + 1].a, g_t[to - 1].b, p1, p2, keys, 4);
    } else {
        char w[64];
        int e = to;
        if (tIs(from, "system") && tIs(from + 1, ".")) from += 2;
        tokText(from, w, sizeof(w));
        int c1 = findTop(from, to, ",");
        if (c1 >= 0) e = c1;
        bool cmpName = e == from + 1 && !strcmp(w, "cmp");
        if (e > from + 1 && !strcmp(w, "cmp") && tIs(from + 1, "[")) cmpName = closeOf(from + 1) == e - 1;
        if (cmpName) {
            nk = 0;
            if (c1 >= 0) {
                int d = c1 + 1;
                if (tIs(d, "order") && tIs(d + 1, "=")) d += 2;
                if (tIs(d, "SortOrder") && tIs(d + 1, ".")) d += 2;
                if (d + 1 == to && tIs(d, "Descending")) desc = true;
                else if (!(d + 1 == to && tIs(d, "Ascending"))) return NIM_R_FAIL;
            }
        } else if (e == from + 1 && (!strcmp(w, "Descending") || !strcmp(w, "Ascending"))) {
            desc = !strcmp(w, "Descending");
        } else if (e == from + 1 && g_t[from].k == NIM_K_ID) {
            NProc *f = findProc(cx, w);
            if (!f) return NIM_R_FAIL;
            if (!f->cmp) {
                cx->forms |= st ? NIM_F_SORTKEY : NIM_F_SORT;
                return NIM_R_FAIL;
            }
            nk = f->nkeys;
            memcpy(keys, f->keys, sizeof(keys));
        } else return NIM_R_FAIL;
    }
    if (nk < 0) {
        cx->forms |= st ? NIM_F_SORTKEY : NIM_F_SORT;
        return NIM_R_FAIL;
    }
    cx->forms |= NIM_F_SORT;
    if (nk > 0 && keys[0].field[0]) {
        if (!st) return NIM_R_FAIL;
        char e[1300];
        snprintf(e, sizeof(e), "%s", xs->s);
        for (int i = nk - 1; i >= 0; i--) {
            const char *ft = fieldTy(st, keys[i].field);
            if (!ft || (strcmp(ft, "Int") && strcmp(ft, "Real") && strcmp(ft, "Text"))) return NIM_R_FAIL;
            char t[1300];
            snprintf(t, sizeof(t), "%s(%s, \"%s\")", keys[i].desc ? "sorted_by_desc" : "sorted_by", e, keys[i].field);
            snprintf(e, sizeof(e), "%s", t);
        }
        bputf(o, "%s = %s;", xs->s, e);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    if (nk > 1 || (strcmp(el, "Int") && strcmp(el, "Real") && strcmp(el, "Text"))) return NIM_R_FAIL;
    if (nk == 1) desc = keys[0].desc;
    bputf(o, "%s = %s(%s);", xs->s, desc ? "sorted_desc" : "sorted", xs->s);
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* `let x = e`, `var x: T`, `const X = e` */
static int xTryExpr(NCx *cx, int nameTok, int from, int to, NBuf *o) {
    int ex = findTop(from, to, "except");
    if (ex < 0) return NIM_R_FAIL;
    int col = findTop(ex + 1, to, ":");
    if (col < 0 || col + 1 >= to) return NIM_R_FAIL;
    /* the value tried: `parseInt(s)`, `s.parseInt` or `s.parseInt()` */
    char w0[32] = "";
    int pa = -1, pb = -1, fn = -1;
    if (g_t[from].k == NIM_K_ID && tIs(from + 1, "(") && closeOf(from + 1) == ex - 1) {
        fn = from;
        pa = from + 2;
        pb = ex - 1;
    } else {
        int e = ex;
        if (tIs(e - 1, ")") && tIs(e - 2, "(")) e -= 2;
        if (e - from >= 3 && tIs(e - 2, ".") && g_t[e - 1].k == NIM_K_ID) {
            fn = e - 1;
            pa = from;
            pb = e - 2;
        }
    }
    if (fn < 0) return NIM_R_FAIL;
    tokText(fn, w0, sizeof(w0));
    bool real = !strcmp(w0, "parseFloat");
    if (!real && strcmp(w0, "parseInt")) return NIM_R_FAIL;
    XV sv, fb;
    if (!xSub(cx, pa, pb, &sv) || !xSub(cx, col + 1, to, &fb)) return NIM_R_FAIL;
    if (real) asReal(&fb);
    char nm[48], ok[64];
    tokText(nameTok, nm, sizeof(nm));
    snprintf(ok, sizeof(ok), "%sOk", nm);
    bputf(o, "let (%s, %s) = try_parse_%s(%s); if !%s { %s = %s; }", nm, ok, real ? "real" : "int", sv.s, ok, nm, fb.s);
    addV(cx, g_t[nameTok].a, g_t[nameTok].b, real ? "Real" : "Int", scopeEnd(cx, cx->line));
    addV(cx, ok, ok + strlen(ok), "Bool", scopeEnd(cx, cx->line));
    cx->forms |= NIM_F_TRY;
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

static int xDecl(NCx *cx, int from, int to, NBuf *o, char *why, size_t wn) {
    bool isConst = tIs(from, "const");
    int i = from + 1;
    /* the names */
    int names[6], nn = 0;
    while (i < to && g_t[i].k == NIM_K_ID && nn < 6) {
        names[nn++] = i;
        i++;
        if (tIs(i, "*")) i++;
        if (tIs(i, ",")) i++;
        else break;
    }
    if (!nn) return NIM_R_FAIL;
    char ty[64] = "";
    if (tIs(i, ":")) {
        int eq = findTop(i + 1, to, "=");
        int te = eq < 0 ? to : eq;
        if (te <= i + 1 || !nimType(cx, g_t[i + 1].a, g_t[te - 1].b, ty, sizeof(ty))) return NIM_R_FAIL;
        i = te;
    }
    XV x;
    bool init = false;
    /* `let n = try: parseInt(s) except ValueError: -1` (a model tester's round 1354) */
    if (tIs(i, "=") && tIs(i + 1, "try") && tIs(i + 2, ":") && nn == 1) return xTryExpr(cx, names[0], i + 3, to, o);
    bool mapped = false;
    if (tIs(i, "=")) {
        if (nn == 1) {
            tokText(names[0], cx->mapName, sizeof(cx->mapName));
            cx->mapUsed = false;
        }
        bool ok = xSub(cx, i + 1, to, &x);
        mapped = cx->mapName[0] && cx->mapUsed;
        cx->mapName[0] = '\0';
        cx->mapUsed = false;
        if (!ok) return NIM_R_FAIL;
        /* the whole value was a `mapIt`: the list is built under this name */
        if (mapped) {
            char nm[48];
            tokText(names[0], nm, sizeof(nm));
            if (strcmp(x.s, nm) || (ty[0] && strcmp(ty, x.t))) return NIM_R_FAIL;
            addV(cx, g_t[names[0]].a, g_t[names[0]].b, x.t, scopeEnd(cx, cx->line));
            cx->forms |= NIM_F_DECL;
            return NIM_R_OK;
        }
        init = true;
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", x.t);
        else if (!strcmp(ty, "Real")) asReal(&x);
        else if (!x.t[0] && (!strcmp(x.s, "[]") || !strcmp(x.s, "{}"))) {
        } else if (x.t[0] && strcmp(x.t, ty) && !(isList(ty) && !strcmp(x.s, "[]"))) {
            if (strcmp(x.t, "Int") || strcmp(ty, "Real")) return NIM_R_FAIL;
        }
    } else if (i != to) return NIM_R_FAIL;
    if (!init) {
        if (!ty[0]) return NIM_R_FAIL;
        /* `var qty: int` before `try: qty = parseInt(...)`: the `try` line declares it */
        if (nn == 1) {
            char nm[48];
            tokText(names[0], nm, sizeof(nm));
            int l = cx->line;
            int nx = 0;
            for (int k = cx->L[l].lend + 1; k <= cx->n && !nx; k++)
                if (cx->L[k].kind == NIM_L_CODE && !cx->L[k].cont) nx = k;
            if (nx && cx->L[nx].open == NIM_O_TRY && cx->L[nx].ind == cx->L[l].ind &&
                (!strcmp(ty, "Int") || !strcmp(ty, "Real"))) {
                /* the try's one statement assigns this name from a parse */
                int body = 0;
                for (int k = nx + 1; k <= cx->L[nx].bend && !body; k++)
                    if (cx->L[k].kind == NIM_L_CODE && !cx->L[k].cont) body = k;
                if (body && startsWord(cx->L[body].a, cx->L[body].b, nm) &&
                    (strstr(cx->L[body].a, "parseInt") || strstr(cx->L[body].a, "parseFloat"))) {
                    snprintf(why, wn, "line %d's `try_parse_%s` declares `%s`", nx, strcmp(ty, "Int") ? "real" : "int",
                             nm);
                    snprintf(cx->L[l].defName, sizeof(cx->L[l].defName), "%s", nm);
                    cx->L[l].usedFrom = cx->L[l].usedTo = nx;
                    cx->forms |= NIM_F_TRY;
                    return NIM_R_DEL;
                }
            }
        }
    }
    char z[96] = "";
    if (!init) zeroOf(ty, z, sizeof(z));
    for (int k = 0; k < nn; k++) {
        char nm[48];
        tokText(names[k], nm, sizeof(nm));
        if (k) bput(o, " ");
        const char *val = init ? x.s : z;
        if (ty[0]) bputf(o, "%s %s: %s = %s;", isConst ? "const" : "let", nm, ty, val);
        else bputf(o, "%s %s = %s;", isConst ? "const" : "let", nm, val);
        addV(cx, g_t[names[k]].a, g_t[names[k]].b, ty, scopeEnd(cx, cx->line));
    }
    if (!ty[0] && init && (!strcmp(x.s, "[]") || !strcmp(x.s, "{}"))) return NIM_R_FAIL;
    cx->forms |= NIM_F_DECL;
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* a count table's `t.sort()`: records of key and count, sorted by count then key
 * (a model tester's round 1354) */
static int xCountSort(NCx *cx, XV *t, int af, int at2, NBuf *o) {
    char vt[64];
    valOf(t->t, vt, sizeof(vt));
    if (strcmp(vt, "Int") || !wordOnly(t->s) || strlen(t->s) > 30) return NIM_R_FAIL;
    bool asc = false;
    if (af < at2) {
        char last[32];
        tokText(at2 - 1, last, sizeof(last));
        if (!strcmp(last, "Ascending")) asc = true;
        else if (strcmp(last, "Descending")) return NIM_R_FAIL;
    }
    char tn[48];
    snprintf(tn, sizeof(tn), "%c%sRow", toupper((unsigned char)t->s[0]), t->s + 1);
    const char *v = t->s;
    bputf(o,
          "type %s { key: Text; n: Int; } let %sRows: %s[] = []; loop %sKey in keys(%s) { %sRows = %sRows + [new %s { key: "
          "%sKey, n: %s[%sKey] }]; } %sRows = %s(sorted_by(%sRows, \"key\"), \"n\");",
          tn, v, tn, v, v, v, v, tn, v, v, v, v, asc ? "sorted_by" : "sorted_by_desc", v);
    cx->forms |= NIM_F_COUNT;
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* line l's count table t was sorted before it, in Nim or as told */
static bool countSorted(NCx *cx, int l, const char *t) {
    char a1[64], a2[80];
    snprintf(a1, sizeof(a1), "%s.sort", t);
    snprintf(a2, sizeof(a2), "%sRows = sorted_by", t);
    for (int k = 1; k < l && k <= cx->n; k++) {
        NLine *K = &cx->L[k];
        if (K->kind != NIM_L_CODE) continue;
        if (spanHasWord(K->a, K->b, a1) || spanHasWord(K->a, K->b, a2)) return true;
    }
    return false;
}

static int xStmtTok(NCx *cx, int from, int to, NBuf *o, char *why, size_t wn) {
    char w[64] = "";
    if (from >= to) return NIM_R_FAIL;
    if (g_t[from].k == NIM_K_ID) tokText(from, w, sizeof(w));
    if (!strcmp(w, "import") || !strcmp(w, "include") || (!strcmp(w, "from") && findTop(from, to, "import") > 0)) {
        snprintf(why, wn, "Aether's builtins need no `import`");
        cx->forms |= NIM_F_IMPORT;
        return NIM_R_DEL;
    }
    if (!strcmp(w, "let") || !strcmp(w, "var") || !strcmp(w, "const")) return xDecl(cx, from, to, o, why, wn);
    if (!strcmp(w, "echo")) return xEcho(cx, from + 1, to, o, true);
    if (!strcmp(w, "stdout") && tIs(from + 1, ".") && g_t[from + 2].k == NIM_K_ID && tIs(from + 3, "(") &&
        closeOf(from + 3) == to - 1) {
        char m[32];
        tokText(from + 2, m, sizeof(m));
        if (!strcmp(m, "writeLine") || !strcmp(m, "write")) return xEcho(cx, from + 4, to - 1, o, !strcmp(m, "writeLine"));
        return NIM_R_FAIL;
    }
    if (!strcmp(w, "inc") || !strcmp(w, "dec")) {
        int a = from + 1, b = to;
        if (tIs(a, "(") && closeOf(a) == to - 1) {
            a++;
            b--;
        }
        int c = findTop(a, b, ",");
        XV x, n;
        /* `inc t.mgetOrPut(k, 0)`: `t[k] = get(t, k, 0) + 1;` */
        int e0 = c < 0 ? b : c;
        if (e0 - a >= 6 && tIs(e0 - 1, ")")) {
            int op = -1;
            for (int k = a; k < e0; k++)
                if (tIs(k, "mgetOrPut") && tIs(k - 1, ".") && tIs(k + 1, "(") && closeOf(k + 1) == e0 - 1) op = k;
            if (op > a) {
                XV t, ab[3];
                int na2 = xArgs(cx, op + 2, e0 - 1, ab, 3);
                if (xSub(cx, a, op - 1, &t) && isMap(t.t) && na2 == 2 && (c < 0 || xSub(cx, c + 1, b, &n))) {
                    cx->forms |= NIM_F_INC | NIM_F_TABLE;
                    bputf(o, "%s[%s] = get(%s, %s, %s) %s %s;", t.s, ab[0].s, t.s, ab[0].s, ab[1].s,
                          !strcmp(w, "inc") ? "+" : "-", c >= 0 ? n.s : "1");
                    return o->ok ? NIM_R_OK : NIM_R_FAIL;
                }
                return NIM_R_FAIL;
            }
        }
        if (!xSub(cx, a, c < 0 ? b : c, &x)) return NIM_R_FAIL;
        /* `inc(counts, k)` on a count table */
        if (isMap(x.t)) {
            if (c < 0 || strcmp(w, "inc")) return NIM_R_FAIL;
            int c2 = findTop(c + 1, b, ",");
            XV k;
            if (!xSub(cx, c + 1, c2 < 0 ? b : c2, &k) || (c2 >= 0 && !xSub(cx, c2 + 1, b, &n))) return NIM_R_FAIL;
            cx->forms |= NIM_F_COUNT;
            bputf(o, "%s[%s] = get(%s, %s, 0) + %s;", x.s, k.s, x.s, k.s, c2 >= 0 ? n.s : "1");
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        if (c >= 0 && !xSub(cx, c + 1, b, &n)) return NIM_R_FAIL;
        cx->forms |= NIM_F_INC;
        bputf(o, "%s %s= %s;", x.s, !strcmp(w, "inc") ? "+" : "-", c >= 0 ? n.s : "1");
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    if (!strcmp(w, "discard")) {
        if (from + 1 == to) {
            snprintf(why, wn, "`discard` goes: an empty branch is `{ }`");
            cx->forms |= NIM_F_DISCARD;
            return NIM_R_DEL;
        }
        XV x;
        if (!xSub(cx, from + 1, to, &x)) return NIM_R_FAIL;
        bputf(o, "%s;", x.s);
        return NIM_R_OK;
    }
    if ((!strcmp(w, "continue") || !strcmp(w, "break")) && from + 1 == to) {
        bputf(o, "%s;", w);
        return NIM_R_OK;
    }
    if (!strcmp(w, "return")) {
        if (from + 1 == to) {
            bput(o, "ret;");
            return NIM_R_OK;
        }
        XV x;
        if (!xSub(cx, from + 1, to, &x)) return NIM_R_FAIL;
        if (cx->curProc >= 0 && !strcmp(cx->f[cx->curProc].ret, "Real")) asReal(&x);
        cx->forms |= NIM_F_PROC;
        bputf(o, "ret %s;", x.s);
        return NIM_R_OK;
    }
    /* `if c: stmt` on one line */
    if (!strcmp(w, "if")) {
        int col = findTop(from + 1, to, ":");
        if (col < 0 || col + 1 >= to) return NIM_R_FAIL;
        XV c;
        if (!xSub(cx, from + 1, col, &c)) return NIM_R_FAIL;
        const char *sa = g_t[col + 1].a, *sb = g_t[to - 1].b;
        if (g_t[to - 1].k == NIM_K_STR || g_t[to - 1].k == NIM_K_FSTR || g_t[to - 1].k == NIM_K_CHR) sb++;
        char cond[1300];
        snprintf(cond, sizeof(cond), "%s", c.s);
        char body[1300], w2[200];
        NBuf bo;
        binit(&bo, body, sizeof(body));
        int r = xStmtText(cx, sa, sb, &bo, w2, sizeof(w2));
        if (r != NIM_R_OK) return NIM_R_FAIL;
        cx->forms |= NIM_F_BLOCK;
        bputf(o, "if %s { %s }", cond, body);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    /* `main()` when `proc main() =` goes */
    if (g_t[from].k == NIM_K_ID && tIs(from + 1, "(") && closeOf(from + 1) == to - 1 && to == from + 3) {
        NProc *f = findProc(cx, w);
        if (f && f->isMain) {
            snprintf(why, wn, "%s", kMainWhy);
            cx->forms |= NIM_F_MAIN;
            return NIM_R_DEL;
        }
    }
    /* the assignment */
    static const char *const aops[] = { "=", "+=", "-=", "*=", "/=", "&=", NULL };
    for (int k = 0; aops[k]; k++) {
        int e = findTop(from, to, aops[k]);
        if (e <= from) continue;
        XV l, r;
        if (!xSub(cx, from, e, &l) || !xSub(cx, e + 1, to, &r)) return NIM_R_FAIL;
        if (!strcmp(l.t, "Real")) asReal(&r);
        if (cx->curProc >= 0 && !strcmp(l.s, "result")) cx->forms |= NIM_F_PROC;
        bputf(o, "%s %s %s;", l.s, !strcmp(aops[k], "&=") ? "+=" : aops[k], r.s);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    /* `xs.add(x)`, `t.del(k)`, `xs.sort(...)`, a procedure's call */
    if (tIs(to - 1, ")")) {
        int op = -1;
        {
            int d = 0;
            for (int k = to - 1; k >= from; k--) {
                if (tIs(k, ")") || tIs(k, "]")) d++;
                else if (tIs(k, "(") || tIs(k, "[")) {
                    if (--d == 0) {
                        op = k;
                        break;
                    }
                }
            }
        }
        if (op <= from || g_t[op - 1].k != NIM_K_ID) return NIM_R_FAIL;
        char m[48];
        tokText(op - 1, m, sizeof(m));
        bool method = op - 2 > from && tIs(op - 2, ".");
        XV recv;
        int af = op + 1, at2 = to - 1;
        if (method) {
            if (!xSub(cx, from, op - 2, &recv)) return NIM_R_FAIL;
        } else if (op - 1 == from && (!strcmp(m, "add") || !strcmp(m, "del") || !strcmp(m, "sort") || !strcmp(m, "reverse"))) {
            int c = findTop(af, at2, ",");
            int re = c < 0 ? at2 : c;
            if (!xSub(cx, af, re, &recv)) return NIM_R_FAIL;
            af = c < 0 ? at2 : c + 1;
            method = true;
        }
        if (method) {
            if (!strcmp(m, "add")) {
                XV x;
                if (!xSub(cx, af, at2, &x)) return NIM_R_FAIL;
                if (!isList(recv.t)) return NIM_R_FAIL;
                char el[64];
                elemOf(recv.t, el, sizeof(el));
                if (!strcmp(el, "Real")) asReal(&x);
                cx->forms |= NIM_F_SEQ;
                bputf(o, "%s = %s + [%s];", recv.s, recv.s, x.s);
                return o->ok ? NIM_R_OK : NIM_R_FAIL;
            }
            if (!strcmp(m, "del") && isMap(recv.t)) {
                XV k;
                if (!xSub(cx, af, at2, &k)) return NIM_R_FAIL;
                bputf(o, "remove(%s, %s);", recv.s, k.s);
                return NIM_R_OK;
            }
            if (!strcmp(m, "inc") && isMap(recv.t)) {
                int c = findTop(af, at2, ",");
                XV k, n;
                if (!xSub(cx, af, c < 0 ? at2 : c, &k) || (c >= 0 && !xSub(cx, c + 1, at2, &n))) return NIM_R_FAIL;
                cx->forms |= NIM_F_COUNT;
                bputf(o, "%s[%s] = get(%s, %s, 0) + %s;", recv.s, k.s, recv.s, k.s, c >= 0 ? n.s : "1");
                return o->ok ? NIM_R_OK : NIM_R_FAIL;
            }
            if (!strcmp(m, "sort") && isMap(recv.t)) return xCountSort(cx, &recv, af, at2, o);
            if (!strcmp(m, "sort")) return xSortArgs(cx, &recv, af, at2, o);
            /* `t.mgetOrPut(k, v)` alone: only the put */
            if (!strcmp(m, "mgetOrPut")) {
                XV x;
                if (!xSub(cx, from, to, &x) || !cx->pre[0]) return NIM_R_FAIL;
                return NIM_R_OK;
            }
            if (!strcmp(m, "reverse") && af == at2) {
                bputf(o, "%s = reversed(%s);", recv.s, recv.s);
                return NIM_R_OK;
            }
        }
        XV x;
        if (!xSub(cx, from, to, &x)) return NIM_R_FAIL;
        bputf(o, "%s;", x.s);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    /* `xs.sort` without parentheses */
    if (to - from >= 3 && tIs(to - 2, ".") && tIs(to - 1, "sort")) {
        XV recv;
        if (!xSub(cx, from, to - 2, &recv)) return NIM_R_FAIL;
        if (isMap(recv.t)) return xCountSort(cx, &recv, to, to, o);
        return xSortArgs(cx, &recv, to, to, o);
    }
    return NIM_R_FAIL;
}

/* a statement in source text a..b */
static int xStmtText(NCx *cx, const char *a, const char *b, NBuf *o, char *why, size_t wn) {
    if (pscalStackLow()) return NIM_R_FAIL;
    int snt = g_nt, sp = g_p, sl = g_lim, se = g_end;
    int r = NIM_R_FAIL;
    char savedPre[sizeof(cx->pre)];
    snprintf(savedPre, sizeof(savedPre), "%s", cx->pre);
    cx->pre[0] = '\0';
    if (lexCore(a, b)) {
        int to = g_nt;
        g_end = g_lim = to;
        char st[NXL];
        NBuf so;
        binit(&so, st, sizeof(st));
        r = xStmtTok(cx, snt, to, &so, why, wn);
        if (r == NIM_R_OK && !so.ok) r = NIM_R_FAIL;
        if (r == NIM_R_OK) {
            bput(o, cx->pre);
            bput(o, st);
            while (o->u > 0 && o->s[o->u - 1] == ' ') o->s[--o->u] = '\0';
        }
    }
    snprintf(cx->pre, sizeof(cx->pre), "%s", savedPre);
    g_nt = snt;
    g_p = sp;
    g_lim = sl;
    g_end = se;
    return r;
}

/* ---- the plan ---- */

/* an Aether line: it ends with `;`, `{` or `}` and has no Nim word */
static bool isAethLine(const char *a, const char *b) {
    if (a >= b) return false;
    if (startsWith(a, b, "//")) return true;
    char e = b[-1];
    if (e != ';' && e != '{' && e != '}') return false;
    static const char *const nim[] = { "echo", "inc", "dec", "discard", "proc", "notin", "elif", "and", "or", "not",
                                       NULL };
    for (int i = 0; nim[i]; i++)
        if (hasWord(a, b, nim[i])) return false;
    for (const char *c = a; c + 1 < b; c++)
        if ((c[0] == '@' && c[1] == '[') || (c[0] == '&' && c[1] == '"')) return false;
    return true;
}

static int braceNet(const char *a, const char *b) {
    int n = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = skipLit(c, b);
            c = e > c ? e - 1 : c;
            continue;
        }
        if (*c == '{') n++;
        else if (*c == '}') n--;
    }
    return n;
}

/* open `(` and `[` less closed ones: a statement continues while it is above 0
 * (an Aether line's `{` opens a block, not a continuation) */
static int bracketNet(const char *a, const char *b) {
    int n = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = skipLit(c, b);
            c = e > c ? e - 1 : c;
            continue;
        }
        if (*c == '(' || *c == '[') n++;
        else if (*c == ')' || *c == ']') n--;
    }
    return n;
}

static int openerOf(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = cx->L[L->lend].b;
    /* `loop i in 0..length(xs) { let x: T = xs[i];` opens a block too */
    if (L->aeth) return braceNet(a, b) > 0 ? NIM_O_AETH : NIM_O_NONE;
    if (spanIs(a, b, "type")) return NIM_O_TYPESEC;
    if (endsWith(a, b, "object") && memchr(a, '=', (size_t)(b - a))) return NIM_O_TYPEOBJ;
    if ((startsWord(a, b, "proc") || startsWord(a, b, "func") || startsWord(a, b, "method")) && b[-1] == '=')
        return NIM_O_PROC;
    if (startsWord(a, b, "case")) {
        int nx = 0;
        for (int k = L->lend + 1; k <= cx->n && !nx; k++)
            if (cx->L[k].kind == NIM_L_CODE && !cx->L[k].cont) nx = k;
        return nx && cx->L[nx].ind > L->ind ? NIM_O_CASE : NIM_O_NONE;
    }
    if (b[-1] != ':') return NIM_O_NONE;
    if (startsWord(a, b, "if")) return NIM_O_IF;
    if (startsWord(a, b, "elif")) return NIM_O_ELIF;
    if (startsWord(a, b, "else")) return NIM_O_ELSE;
    if (startsWord(a, b, "for")) return NIM_O_FOR;
    if (startsWord(a, b, "while")) return NIM_O_WHILE;
    if (startsWord(a, b, "try")) return NIM_O_TRY;
    if (startsWord(a, b, "except")) return NIM_O_EXCEPT;
    if (startsWord(a, b, "finally")) return NIM_O_FINALLY;
    if (startsWord(a, b, "of")) return NIM_O_OF;
    if (startsWord(a, b, "when")) return NIM_O_WHEN;
    return NIM_O_OTHER;
}

/* the next statement line after line l */
static int nextHead(NCx *cx, int l) {
    for (int k = l + 1; k <= cx->n; k++)
        if (cx->L[k].kind == NIM_L_CODE && !cx->L[k].cont) return k;
    return 0;
}

/* the line that tells line l: itself, the statement it continues, or the span that holds it */
static int unitOf(NCx *cx, int l) {
    if (cx->L[l].cont) l = cx->L[l].cont;
    while (cx->L[l].inSpan) l = cx->L[l].inSpan;
    return l;
}

static void markSpan(NCx *cx, int head, int end, const char *what) {
    NLine *H = &cx->L[head];
    if (end > H->spanEnd) H->spanEnd = end;
    for (int k = head + 1; k <= end; k++) {
        NLine *K = &cx->L[k];
        if (K->kind == NIM_L_BLANK) continue;
        K->inSpan = head;
        K->res = NIM_R_DEL;
        K->done = true;
        snprintf(K->why, sizeof(K->why), "line %d holds the whole %s", head, what);
    }
}

/* the types and procedures, before the lines are told */
static void prePass(NCx *cx) {
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont) continue;
        cx->line = l;
        const char *a = L->a, *b = cx->L[L->lend].b;
        if (L->open == NIM_O_TYPEOBJ && cx->nty < 16) {
            const char *s = a;
            if (startsWord(s, b, "type")) s += 4;
            while (s < b && isspace((unsigned char)*s)) s++;
            const char *ne = s;
            while (ne < b && wordCh(*ne)) ne++;
            if (ne == s || ne - s >= 48) continue;
            NTy *t = &cx->ty[cx->nty];
            memset(t, 0, sizeof(*t));
            snprintf(t->name, sizeof(t->name), "%.*s", (int)(ne - s), s);
            cx->nty++;
        }
    }
    /* the fields, now that every type has its name */
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || L->open != NIM_O_TYPEOBJ) continue;
        const char *s = L->a, *b = L->b;
        if (startsWord(s, b, "type")) s += 4;
        while (s < b && isspace((unsigned char)*s)) s++;
        const char *ne = s;
        while (ne < b && wordCh(*ne)) ne++;
        char nm[48];
        snprintf(nm, sizeof(nm), "%.*s", (int)(ne - s), s);
        NTy *t = findTy(cx, nm);
        if (!t) continue;
        for (int k = l + 1; k <= L->bend; k++) {
            NLine *K = &cx->L[k];
            if (K->kind != NIM_L_CODE || K->cont) continue;
            const char *col = memchr(K->a, ':', (size_t)(K->b - K->a));
            if (!col) {
                t->nf = -1;
                break;
            }
            char ft[48];
            if (!nimType(cx, col + 1, K->b, ft, sizeof(ft))) {
                t->nf = -1;
                break;
            }
            /* `a, b: int`, `name*: string` */
            const char *c = K->a;
            while (c < col && t->nf >= 0) {
                while (c < col && (isspace((unsigned char)*c) || *c == ',')) c++;
                const char *we = c;
                while (we < col && wordCh(*we)) we++;
                if (we == c) break;
                if (t->nf < 16 && we - c < 32) {
                    snprintf(t->fn[t->nf], sizeof(t->fn[0]), "%.*s", (int)(we - c), c);
                    snprintf(t->ft[t->nf], sizeof(t->ft[0]), "%s", ft);
                    t->nf++;
                }
                c = we;
                if (c < col && *c == '*') c++;
            }
        }
        if (t->nf < 0) t->nf = 0;
    }
    /* Aether's own types and functions, in a program mended part way:
     * `type Item { name: Text; n: Int; }` and `fn mean(it: Item) -> Real {` */
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || !L->aeth || !startsWord(L->a, L->b, "type")) continue;
        const char *s = L->a + 4;
        while (s < L->b && isspace((unsigned char)*s)) s++;
        const char *ne = s;
        while (ne < L->b && wordCh(*ne)) ne++;
        if (ne == s || ne - s >= 48 || cx->nty >= 16) continue;
        /* the text to the `}` that closes it */
        char buf[1200];
        NBuf tb;
        binit(&tb, buf, sizeof(buf));
        int depth = 0;
        for (int k = l; k <= cx->n && k < l + 40; k++) {
            if (cx->L[k].kind != NIM_L_CODE) continue;
            bputn(&tb, cx->L[k].a, (size_t)(cx->L[k].b - cx->L[k].a));
            bput(&tb, ";");
            depth += braceNet(cx->L[k].a, cx->L[k].b);
            if (depth <= 0) break;
        }
        char *ob = strchr(buf, '{'), *cb = strrchr(buf, '}');
        if (!tb.ok || !ob || !cb || cb < ob) continue;
        *cb = '\0';
        NTy *t = &cx->ty[cx->nty];
        memset(t, 0, sizeof(*t));
        snprintf(t->name, sizeof(t->name), "%.*s", (int)(ne - s), s);
        char *save = NULL;
        for (char *f = strtok_r(ob + 1, ";", &save); f && t->nf < 16; f = strtok_r(NULL, ";", &save)) {
            char *col = strchr(f, ':');
            if (!col) continue;
            const char *fa = f, *fb = col;
            trim(&fa, &fb);
            const char *ta = col + 1, *tb2 = col + strlen(col);
            trim(&ta, &tb2);
            if (fb - fa <= 0 || fb - fa >= 32 || tb2 - ta <= 0 || tb2 - ta >= 48) continue;
            snprintf(t->fn[t->nf], sizeof(t->fn[0]), "%.*s", (int)(fb - fa), fa);
            snprintf(t->ft[t->nf], sizeof(t->ft[0]), "%.*s", (int)(tb2 - ta), ta);
            t->nf++;
        }
        cx->nty++;
    }
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || !L->aeth || !startsWord(L->a, L->b, "fn") || cx->nf >= 32) continue;
        cx->line = l;
        if (!lexRange(L->a, L->b) || g_nt < 4 || g_t[1].k != NIM_K_ID || !tIs(2, "(")) continue;
        int cp = closeOf(2);
        if (cp < 0) continue;
        NProc *f = &cx->f[cx->nf];
        memset(f, 0, sizeof(*f));
        tokText(1, f->name, sizeof(f->name));
        f->line = l;
        f->end = L->bend > l ? L->bend : l;
        bool bad = false;
        for (int k = 3; k < cp && !bad;) {
            int e = findTop(k, cp, ",");
            if (e < 0) e = cp;
            if (g_t[k].k != NIM_K_ID || !tIs(k + 1, ":") || e <= k + 2 || f->np >= 8 ||
                !nimType(cx, g_t[k + 2].a, g_t[e - 1].b, f->pt[f->np], sizeof(f->pt[0]))) {
                bad = true;
                break;
            }
            tokText(k, f->pn[f->np], sizeof(f->pn[0]));
            f->np++;
            k = e + 1;
        }
        if (bad) continue;
        if (tIs(cp + 1, "-") && tIs(cp + 2, ">")) {
            int te = cp + 3;
            while (te < g_nt && !tIs(te, "{")) te++;
            if (te == cp + 3 || !nimType(cx, g_t[cp + 3].a, g_t[te - 1].b, f->ret, sizeof(f->ret))) continue;
        } else if (tIs(cp + 1, "->")) {
            int te = cp + 2;
            while (te < g_nt && !tIs(te, "{")) te++;
            if (te == cp + 2 || !nimType(cx, g_t[cp + 2].a, g_t[te - 1].b, f->ret, sizeof(f->ret))) continue;
        } else snprintf(f->ret, sizeof(f->ret), "Void");
        cx->nf++;
    }
    /* the procedures */
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || L->aeth) continue;
        if (!startsWord(L->a, L->b, "proc") && !startsWord(L->a, L->b, "func")) continue;
        if (cx->nf >= 32) break;
        const char *a = L->a, *b = cx->L[L->lend].b;
        cx->line = l;
        if (!lexRange(a, b) || g_nt < 4 || g_t[1].k != NIM_K_ID) continue;
        int i = 2;
        if (tIs(i, "*")) i++;
        if (!tIs(i, "(")) continue;
        int cp = closeOf(i);
        if (cp < 0) continue;
        NProc *f = &cx->f[cx->nf];
        memset(f, 0, sizeof(*f));
        tokText(1, f->name, sizeof(f->name));
        f->line = l;
        f->end = L->open == NIM_O_PROC ? L->bend : L->lend;
        f->oneLine = L->open != NIM_O_PROC;
        /* the parameters: `a, b: Item; n: int` */
        int pend[8], npend = 0;
        bool bad = false;
        for (int k = i + 1; k < cp && !bad;) {
            if (g_t[k].k != NIM_K_ID) {
                bad = true;
                break;
            }
            if (f->np >= 8 || npend >= 8) {
                bad = true;
                break;
            }
            tokText(k, f->pn[f->np], sizeof(f->pn[0]));
            pend[npend++] = f->np;
            f->np++;
            k++;
            if (tIs(k, ",")) {
                k++;
                continue;
            }
            if (!tIs(k, ":")) {
                bad = true;
                break;
            }
            int te = k + 1;
            int d = 0;
            while (te < cp) {
                if (tIs(te, "[") || tIs(te, "(")) d++;
                else if (tIs(te, "]") || tIs(te, ")")) d--;
                else if (d == 0 && (tIs(te, ",") || tIs(te, ";") || tIs(te, "="))) break;
                te++;
            }
            char ty[64];
            if (te == k + 1 || tIs(te, "=") || !nimType(cx, g_t[k + 1].a, g_t[te - 1].b, ty, sizeof(ty))) {
                bad = true;
                break;
            }
            for (int q = 0; q < npend; q++) snprintf(f->pt[pend[q]], sizeof(f->pt[0]), "%s", ty);
            npend = 0;
            k = te < cp ? te + 1 : te;
        }
        if (bad || npend) continue;
        int eq = findTop(cp + 1, g_nt, "=");
        if (eq < 0) continue;
        if (tIs(cp + 1, ":")) {
            int te = cp + 2;
            while (te < eq && !tIs(te, "{")) te++;
            if (te == cp + 2 || !nimType(cx, g_t[cp + 2].a, g_t[te - 1].b, f->ret, sizeof(f->ret))) continue;
        } else snprintf(f->ret, sizeof(f->ret), "Void");
        f->isMain = !strcmp(f->name, "main") && f->np == 0 && !strcmp(f->ret, "Void");
        for (int k = l + 1; k <= f->end; k++)
            if (cx->L[k].kind == NIM_L_CODE && hasWord(cx->L[k].a, cx->L[k].b, "result")) f->usesResult = true;
        if (f->oneLine && eq + 1 < g_nt && hasWord(g_t[eq + 1].a, b, "result")) f->usesResult = true;
        cx->nf++;
    }
    /* the comparing functions: `rows.sort(byStock)` */
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || L->aeth) continue;
        const char *s = strstr(L->a, "sort(");
        if (!s || s >= L->b) continue;
        for (int i = 0; i < cx->nf; i++) {
            NProc *f = &cx->f[i];
            if (f->np != 2 || !hasWord(s, L->b, f->name)) continue;
            const char *ba = NULL, *bb = cx->L[f->end].b;
            /* the body: after the header's `=` */
            if (!lexRange(cx->L[f->line].a, cx->L[cx->L[f->line].lend].b)) continue;
            int eq = findTop(0, g_nt, "=");
            if (eq < 0) continue;
            ba = g_t[eq].b;
            if (f->oneLine) bb = cx->L[cx->L[f->line].lend].b;
            int nk = cmpKeysText(ba, bb, f->pn[0], f->pn[1], f->keys, 4);
            if (nk > 0) {
                f->cmp = true;
                f->nkeys = nk;
                f->sortLine = l;
            }
        }
    }
}

/* ---- the openers ---- */

static int xFor(NCx *cx, int l, NBuf *o) {
    NLine *L = &cx->L[l];
    if (!lexRange(L->a, cx->L[L->lend].b - 1)) return NIM_R_FAIL;
    int in = findTop(1, g_nt, "in");
    if (in < 2) return NIM_R_FAIL;
    int v1 = 1, v2 = -1;
    if (g_t[1].k != NIM_K_ID) return NIM_R_FAIL;
    if (in == 4 && tIs(2, ",") && g_t[3].k == NIM_K_ID) v2 = 3;
    else if (in != 2) return NIM_R_FAIL;
    int end = scopeEnd(cx, l);
    end = L->bend;
    const char *ia = g_t[in + 1].a;
    (void)ia;
    char n1[48], n2[48] = "";
    tokText(v1, n1, sizeof(n1));
    if (v2 > 0) tokText(v2, n2, sizeof(n2));
    int rg = findTop(in + 1, g_nt, "..");
    int rgo = findTop(in + 1, g_nt, "..<");
    cx->forms |= NIM_F_BLOCK;
    if ((rg > 0 || rgo > 0) && v2 < 0) {
        int r = rg > 0 ? rg : rgo;
        XV lo, hi;
        if (!xSub(cx, in + 1, r, &lo) || !xSub(cx, r + 1, g_nt, &hi)) return NIM_R_FAIL;
        if (rg > 0) {
            if (isIntLit(hi.s)) snprintf(hi.s, sizeof(hi.s), "%ld", hintPlus(strtol(hi.s, NULL, 10), 1));
            else {
                paren(&hi, NIM_P_ADD);
                char tmp[1300];
                snprintf(tmp, sizeof(tmp), "%s + 1", hi.s);
                snprintf(hi.s, sizeof(hi.s), "%s", tmp);
            }
        }
        bputf(o, "loop %s in %s..%s {", n1, lo.s, hi.s);
        addV(cx, g_t[v1].a, g_t[v1].b, "Int", end);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    /* `countup(a, b)` */
    if (tIs(in + 1, "countup") && tIs(in + 2, "(") && v2 < 0) {
        int c = closeOf(in + 2);
        int cm = findTop(in + 3, c, ",");
        XV lo, hi;
        if (c != g_nt - 1 || cm < 0 || !xSub(cx, in + 3, cm, &lo) || !xSub(cx, cm + 1, c, &hi)) return NIM_R_FAIL;
        paren(&hi, NIM_P_ADD);
        bputf(o, "loop %s in %s..%s + 1 {", n1, lo.s, hi.s);
        addV(cx, g_t[v1].a, g_t[v1].b, "Int", end);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    /* the thing looped over, without `.items`, `.pairs`, `.keys`, `.values` */
    int ie = g_nt;
    char how[16] = "";
    if (ie - 2 > in + 1 && tIs(ie - 2, ".") && g_t[ie - 1].k == NIM_K_ID) {
        tokText(ie - 1, how, sizeof(how));
        if (!strcmp(how, "items") || !strcmp(how, "pairs") || !strcmp(how, "keys") || !strcmp(how, "values") ||
            !strcmp(how, "mitems") || !strcmp(how, "mpairs"))
            ie -= 2;
        else how[0] = '\0';
    }
    XV xs;
    if (!xSub(cx, in + 1, ie, &xs)) return NIM_R_FAIL;
    if (isList(xs.t)) {
        char el[64];
        elemOf(xs.t, el, sizeof(el));
        if (v2 < 0 && (!how[0] || !strcmp(how, "items") || !strcmp(how, "mitems"))) {
            bputf(o, "loop %s in %s {", n1, xs.s);
            addV(cx, g_t[v1].a, g_t[v1].b, el, end);
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        if (v2 > 0 && (!how[0] || !strcmp(how, "pairs") || !strcmp(how, "mpairs"))) {
            bputf(o, "loop %s in 0..length(%s) { let %s: %s = %s[%s];", n1, xs.s, n2, el, xs.s, n1);
            addV(cx, g_t[v1].a, g_t[v1].b, "Int", end);
            addV(cx, g_t[v2].a, g_t[v2].b, el, end);
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        return NIM_R_FAIL;
    }
    if (isMap(xs.t)) {
        char vt[64];
        valOf(xs.t, vt, sizeof(vt));
        cx->forms |= NIM_F_TABLE;
        if (v2 < 0 && !strcmp(how, "keys")) {
            bputf(o, "loop %s in keys(%s) {", n1, xs.s);
            addV(cx, g_t[v1].a, g_t[v1].b, "Text", end);
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        if (v2 < 0 && !strcmp(how, "values")) {
            bputf(o, "loop %s in values(%s) {", n1, xs.s);
            addV(cx, g_t[v1].a, g_t[v1].b, vt, end);
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        if (v2 > 0 && (!how[0] || !strcmp(how, "pairs")) && !strcmp(vt, "Int") && wordOnly(xs.s) && countSorted(cx, l, xs.s)) {
            cx->forms |= NIM_F_COUNT;
            bputf(o, "loop %sRow in %sRows { let %s: Text = %sRow.key; let %s: Int = %sRow.n;", n1, xs.s, n1, n1, n2, n1);
            addV(cx, g_t[v1].a, g_t[v1].b, "Text", end);
            addV(cx, g_t[v2].a, g_t[v2].b, "Int", end);
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        if (v2 > 0 && (!how[0] || !strcmp(how, "pairs") || !strcmp(how, "mpairs"))) {
            bputf(o, "loop %s in keys(%s) { let %s: %s = %s[%s];", n1, xs.s, n2, vt, xs.s, n1);
            addV(cx, g_t[v1].a, g_t[v1].b, "Text", end);
            addV(cx, g_t[v2].a, g_t[v2].b, vt, end);
            return o->ok ? NIM_R_OK : NIM_R_FAIL;
        }
        return NIM_R_FAIL;
    }
    /* `keys(m)` or `values(m)` already */
    if (v2 < 0 && (!strncmp(xs.s, "keys(", 5) || !strncmp(xs.s, "values(", 7))) {
        bputf(o, "loop %s in %s {", n1, xs.s);
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    return NIM_R_FAIL;
}

/* `if c:`, `elif c:`, `while c:` */
static int xCondHead(NCx *cx, int l, NBuf *o, const char *kw) {
    NLine *L = &cx->L[l];
    if (!lexRange(L->a, cx->L[L->lend].b - 1)) return NIM_R_FAIL;
    XV c;
    if (!xSub(cx, 1, g_nt, &c)) return NIM_R_FAIL;
    cx->forms |= NIM_F_BLOCK;
    bputf(o, "%s %s {", kw, c.s);
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* `proc f(a: T): R =` */
static int xProcHead(NCx *cx, int l, NBuf *o, char *why, size_t wn) {
    NProc *f = NULL;
    for (int i = 0; i < cx->nf; i++)
        if (cx->f[i].line == l) f = &cx->f[i];
    if (!f) return NIM_R_FAIL;
    NLine *L = &cx->L[l];
    if (f->cmp) {
        NTy *st = NULL;
        snprintf(why, wn, "%s", f->keys[0].field[0] ? "`sorted_by(rs, \"field\")` needs no comparing function"
                                                    : "`sorted(xs)` and `sorted_desc(xs)` need no comparing function");
        (void)st;
        snprintf(L->defName, sizeof(L->defName), "%s", f->name);
        L->usedFrom = L->usedTo = f->sortLine;
        L->noCloser = true;
        cx->forms |= NIM_F_SORT;
        if (f->end > l) markSpan(cx, l, f->end, "function");
        return NIM_R_DEL;
    }
    if (f->isMain) {
        snprintf(why, wn, "%s", kMainWhy);
        L->noCloser = true;
        cx->forms |= NIM_F_MAIN;
        return NIM_R_DEL;
    }
    for (int i = 0; i < f->np; i++) addV(cx, f->pn[i], f->pn[i] + strlen(f->pn[i]), f->pt[i], f->end);
    static const char kResult[] = "result";
    if (f->usesResult) addV(cx, kResult, kResult + 6, f->ret, f->end);
    bputf(o, "fn %s(", f->name);
    for (int i = 0; i < f->np; i++) bputf(o, "%s%s: %s", i ? ", " : "", f->pn[i], f->pt[i]);
    bputf(o, ") -> %s {", f->ret);
    cx->forms |= NIM_F_PROC;
    if (f->usesResult && strcmp(f->ret, "Void")) {
        char z[96];
        zeroOf(f->ret, z, sizeof(z));
        bputf(o, " let result: %s = %s;", f->ret, z);
        L->resultClose = true;
    }
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* `type Item = object` and its fields */
static int xTypeHead(NCx *cx, int l, NBuf *o) {
    NLine *L = &cx->L[l];
    const char *s = L->a, *b = L->b;
    if (startsWord(s, b, "type")) s += 4;
    while (s < b && isspace((unsigned char)*s)) s++;
    const char *ne = s;
    while (ne < b && wordCh(*ne)) ne++;
    char nm[48];
    snprintf(nm, sizeof(nm), "%.*s", (int)(ne - s), s);
    NTy *t = findTy(cx, nm);
    if (!t || !t->nf) return NIM_R_FAIL;
    bputf(o, "type %s {", nm);
    for (int i = 0; i < t->nf; i++) bputf(o, " %s: %s;", t->fn[i], t->ft[i]);
    bput(o, " }");
    cx->forms |= NIM_F_TYPE;
    L->noCloser = true;
    if (L->bend > l) markSpan(cx, l, L->bend, "type");
    return o->ok ? NIM_R_OK : NIM_R_FAIL;
}

/* `try:` around a parse, and its `except:` */
static int xTryHead(NCx *cx, int l, NBuf *o) {
    NLine *L = &cx->L[l];
    int ex = L->next;
    if (!ex || cx->L[ex].open != NIM_O_EXCEPT || cx->L[ex].next) return NIM_R_FAIL;
    int body = 0, nb = 0;
    for (int k = l + 1; k <= L->bend; k++)
        if (cx->L[k].kind == NIM_L_CODE && !cx->L[k].cont) {
            if (!body) body = k;
            nb++;
        }
    if (nb != 1) return NIM_R_FAIL;
    const char *a, *b;
    stmtText(cx, body, &a, &b);
    if (!lexRange(a, b)) return NIM_R_FAIL;
    int i = 0;
    bool decl = tIs(0, "let") || tIs(0, "var");
    if (decl) i = 1;
    if (g_t[i].k != NIM_K_ID || !tIs(i + 1, "=")) return NIM_R_FAIL;
    char nm[48];
    tokText(i, nm, sizeof(nm));
    int r = i + 2;
    bool real;
    int ea, eb;
    if ((tIs(r, "parseInt") || tIs(r, "parseFloat")) && tIs(r + 1, "(") && closeOf(r + 1) == g_nt - 1) {
        real = tIs(r, "parseFloat");
        ea = r + 2;
        eb = g_nt - 1;
    } else if (g_nt - 1 > r && (tIs(g_nt - 1, "parseInt") || tIs(g_nt - 1, "parseFloat")) && tIs(g_nt - 2, ".")) {
        real = tIs(g_nt - 1, "parseFloat");
        ea = r;
        eb = g_nt - 2;
    } else if (g_nt - 3 > r && tIs(g_nt - 1, ")") && tIs(g_nt - 2, "(") &&
               (tIs(g_nt - 3, "parseInt") || tIs(g_nt - 3, "parseFloat")) && tIs(g_nt - 4, ".")) {
        real = tIs(g_nt - 3, "parseFloat");
        ea = r;
        eb = g_nt - 4;
    } else return NIM_R_FAIL;
    XV s;
    if (!xSub(cx, ea, eb, &s)) return NIM_R_FAIL;
    char sText[1300];
    snprintf(sText, sizeof(sText), "%s", s.s);
    /* the except block's lines */
    char eb2[1300];
    NBuf eo;
    binit(&eo, eb2, sizeof(eb2));
    int ne = 0;
    for (int k = ex + 1; k <= cx->L[ex].bend; k++) {
        NLine *K = &cx->L[k];
        if (K->kind != NIM_L_CODE || K->cont) continue;
        if (K->open) return NIM_R_FAIL;
        const char *ka, *kb;
        stmtText(cx, k, &ka, &kb);
        char t[1300], w[200];
        NBuf to;
        binit(&to, t, sizeof(t));
        cx->line = k;
        int rr = xStmtText(cx, ka, kb, &to, w, sizeof(w));
        cx->line = l;
        if (rr == NIM_R_DEL) continue;
        if (rr != NIM_R_OK) return NIM_R_FAIL;
        bputf(&eo, "%s%s", ne ? " " : "", t);
        ne++;
    }
    /* the name: declared by this line, or set from it */
    NVar *had = findV(cx, nm, nm + strlen(nm));
    bool prior = had != NULL;
    char ok[64];
    snprintf(ok, sizeof(ok), "%sOk", nm);
    if (nameUsed(cx, ok)) snprintf(ok, sizeof(ok), "%sOk2", nm);
    const char *fn = real ? "try_parse_real" : "try_parse_int";
    if (prior && !decl) {
        char tmp[64];
        snprintf(tmp, sizeof(tmp), "%sV", nm);
        bputf(o, "let (%s, %s) = %s(%s); if !%s { %s } %s = %s;", tmp, ok, fn, sText, ok, eb2, nm, tmp);
    } else {
        bputf(o, "let (%s, %s) = %s(%s); if !%s { %s }", nm, ok, fn, sText, ok, eb2);
        addV(cx, nm, nm + strlen(nm), real ? "Real" : "Int", scopeEnd(cx, l));
    }
    /* a deleted `var qty: int` above, if any, is its declaration */
    for (int k = 1; k < l; k++)
        if (cx->L[k].res == NIM_R_DEL && !strcmp(cx->L[k].defName, nm)) cx->L[k].usedFrom = cx->L[k].usedTo = l;
    cx->forms |= NIM_F_TRY;
    L->noCloser = true;
    markSpan(cx, l, cx->L[ex].bend, "`try`");
    return o->ok && eo.ok ? NIM_R_OK : NIM_R_FAIL;
}

/* `case k` and its `of` lines */
static int xCaseHead(NCx *cx, int l, NBuf *o, char *why, size_t wn) {
    NLine *L = &cx->L[l];
    if (!lexRange(L->a, cx->L[L->lend].b)) return NIM_R_FAIL;
    int e = g_nt;
    if (tIs(e - 1, ":")) e--;
    XV k;
    if (!xSub(cx, 1, e, &k)) return NIM_R_FAIL;
    paren(&k, NIM_P_CMP + 1);
    char key[1300];
    snprintf(key, sizeof(key), "%s", k.s);
    /* the members */
    int mem[12], nm = 0;
    int m = L->open == NIM_O_CASE ? nextHead(cx, l) : nextHead(cx, L->lend);
    while (m && nm < 12 && (cx->L[m].open == NIM_O_OF || cx->L[m].open == NIM_O_ELSE || cx->L[m].open == NIM_O_ELIF)) {
        mem[nm++] = m;
        if (cx->L[m].open == NIM_O_ELSE) break;
        m = cx->L[m].next;
    }
    if (!nm || cx->L[mem[0]].open != NIM_O_OF) return NIM_R_FAIL;
    /* each `of`'s test */
    char cond[12][600];
    bool allDiscard = true;
    for (int i = 0; i < nm; i++) {
        NLine *M = &cx->L[mem[i]];
        int nb = 0;
        bool disc = true;
        for (int q = mem[i] + 1; q <= M->bend; q++)
            if (cx->L[q].kind == NIM_L_CODE && !cx->L[q].cont) {
                nb++;
                if (!spanIs(cx->L[q].a, cx->L[q].b, "discard")) disc = false;
            }
        if (M->open != NIM_O_OF) continue;
        if (!disc || !nb) allDiscard = false;
        if (!lexRange(M->a, cx->L[M->lend].b - 1)) return NIM_R_FAIL;
        NBuf c;
        binit(&c, cond[i], sizeof(cond[i]));
        int s = 1, n = 0;
        while (s < g_nt) {
            int ce = findTop(s, g_nt, ",");
            if (ce < 0) ce = g_nt;
            XV v;
            if (!xSub(cx, s, ce, &v)) return NIM_R_FAIL;
            bputf(&c, "%s%s == %s", n ? " || " : "", key, v.s);
            n++;
            s = ce + 1;
        }
        if (!c.ok) return NIM_R_FAIL;
    }
    cx->forms |= NIM_F_CASE;
    bool hasElse = cx->L[mem[nm - 1]].open == NIM_O_ELSE;
    if (allDiscard && hasElse && nm > 1) {
        /* `of "in": discard` / `of "out": discard` / `else: ...`: one test */
        NBuf c;
        char all[1300];
        binit(&c, all, sizeof(all));
        for (int i = 0; i < nm - 1; i++) {
            /* `k == a || k == b` as `k != a && k != b` */
            char *s = cond[i];
            char tmp[600];
            NBuf t;
            binit(&t, tmp, sizeof(tmp));
            for (char *z = s; *z; z++) {
                if (!strncmp(z, " == ", 4)) {
                    bput(&t, " != ");
                    z += 3;
                } else if (!strncmp(z, " || ", 4)) {
                    bput(&t, " && ");
                    z += 3;
                } else bputn(&t, z, 1);
            }
            bputf(&c, "%s%s", i ? " && " : "", tmp);
        }
        bputf(o, "if %s {", all);
        /* a short `else` body: the whole `case` on this line */
        {
            NLine *E = &cx->L[mem[nm - 1]];
            char body[NXL];
            NBuf bo;
            binit(&bo, body, sizeof(body));
            int ns = 0;
            bool simple = true;
            for (int q = mem[nm - 1] + 1; q <= E->bend && simple; q++) {
                NLine *Q = &cx->L[q];
                if (Q->kind != NIM_L_CODE || Q->cont) continue;
                if (Q->open || Q->lend > q) {
                    simple = false;
                    break;
                }
                char t[NXL], w2[200];
                NBuf tb;
                binit(&tb, t, sizeof(t));
                cx->line = q;
                int rr = xStmtText(cx, Q->a, Q->b, &tb, w2, sizeof(w2));
                cx->line = l;
                if (rr != NIM_R_OK) simple = false;
                else {
                    bputf(&bo, " %s", t);
                    ns++;
                }
            }
            if (simple && ns && ns <= 4 && bo.ok && o->u + bo.u + 3 < 170) {
                bputf(o, "%s }", body);
                snprintf(L->why, sizeof(L->why), "%s", "");
                L->noCloser = true;
                cx->forms |= NIM_F_BLOCK;
                markSpan(cx, l, E->bend, "`case`");
                return o->ok ? NIM_R_OK : NIM_R_FAIL;
            }
        }
        for (int i = 0; i < nm; i++) {
            NLine *M = &cx->L[mem[i]];
            M->res = NIM_R_DEL;
            M->done = true;
            M->noCloser = i < nm - 1;
            snprintf(M->why, sizeof(M->why), "the `case` on line %d is one `if`", l);
            if (i < nm - 1)
                for (int q = mem[i] + 1; q <= M->bend; q++)
                    if (cx->L[q].kind == NIM_L_CODE) {
                        cx->L[q].res = NIM_R_DEL;
                        cx->L[q].done = true;
                        snprintf(cx->L[q].why, sizeof(cx->L[q].why), "the `case` on line %d is one `if`", l);
                    }
        }
        /* the `else` block's `}` closes this `if` */
        cx->L[mem[nm - 1]].noCloser = false;
        L->noCloser = true;
        (void)why;
        (void)wn;
        return o->ok ? NIM_R_OK : NIM_R_FAIL;
    }
    /* an `if` chain: this line goes, each `of` is a test */
    for (int i = 0; i < nm; i++) {
        NLine *M = &cx->L[mem[i]];
        NBuf mo;
        binit(&mo, M->xl, sizeof(M->xl));
        if (M->open == NIM_O_ELSE) bput(&mo, "} else {");
        else bputf(&mo, "%sif %s {", i ? "} else " : "", cond[i]);
        M->res = mo.ok ? NIM_R_OK : NIM_R_FAIL;
        M->done = true;
        M->member = i > 0;
    }
    snprintf(why, wn, "Aether has no `case`: the `of` lines below it are an `if` chain on `%s`", key);
    L->noCloser = true;
    return NIM_R_DEL;
}

/* ---- the lines in order ---- */

static void aethLearn(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b;
    if (startsWord(a, b, "let") || startsWord(a, b, "const")) {
        const char *c = a + (startsWord(a, b, "let") ? 3 : 5);
        while (c < b && isspace((unsigned char)*c)) c++;
        if (*c == '(') {
            /* `let (n, nOk) = try_parse_int(s);` */
            const char *cm = memchr(c, ',', (size_t)(b - c));
            if (!cm) return;
            const char *na = c + 1, *nb = cm;
            trim(&na, &nb);
            bool real = strstr(c, "try_parse_real") != NULL;
            addV(cx, na, nb, real ? "Real" : "Int", scopeEnd(cx, l));
            const char *oa = cm + 1, *ob = memchr(oa, ')', (size_t)(b - oa));
            if (ob) {
                trim(&oa, &ob);
                addV(cx, oa, ob, "Bool", scopeEnd(cx, l));
            }
            return;
        }
        const char *ne = c;
        while (ne < b && wordCh(*ne)) ne++;
        const char *col = ne;
        while (col < b && isspace((unsigned char)*col)) col++;
        if (col < b && *col == ':') {
            const char *ta = col + 1, *tb = ta;
            int d = 0;
            while (tb < b && !(d == 0 && *tb == '=')) {
                if (*tb == '[') d++;
                else if (*tb == ']') d--;
                tb++;
            }
            trim(&ta, &tb);
            char ty[64];
            if (tb - ta < (long)sizeof(ty)) {
                snprintf(ty, sizeof(ty), "%.*s", (int)(tb - ta), ta);
                addV(cx, c, ne, ty, scopeEnd(cx, l));
            }
        }
        return;
    }
    if (startsWord(a, b, "loop")) {
        const char *c = a + 4;
        while (c < b && isspace((unsigned char)*c)) c++;
        const char *ne = c;
        while (ne < b && wordCh(*ne)) ne++;
        const char *in = ne;
        while (in < b && isspace((unsigned char)*in)) in++;
        if (!startsWord(in, b, "in")) return;
        const char *xa = in + 2, *xb = b;
        if (xb[-1] == '{') xb--;
        trim(&xa, &xb);
        const char *dd = NULL;
        for (const char *z = xa; z + 1 < xb && !dd; z++)
            if (z[0] == '.' && z[1] == '.') dd = z;
        if (dd) {
            addV(cx, c, ne, "Int", L->bend);
            return;
        }
        /* `sorted(keys(m))`, `sorted_desc(xs)`, `reversed(xs)`: the same elements */
        for (bool again = true; again;) {
            again = false;
            static const char *const wr[] = { "sorted(", "sorted_desc(", "reversed(", NULL };
            for (int k = 0; wr[k]; k++)
                if (startsWith(xa, xb, wr[k]) && xb[-1] == ')') {
                    xa += strlen(wr[k]);
                    xb--;
                    trim(&xa, &xb);
                    again = true;
                }
        }
        NVar *v = findV(cx, xa, xb);
        char el[64] = "";
        if (v && isList(v->ty)) elemOf(v->ty, el, sizeof(el));
        else if (startsWith(xa, xb, "keys(")) snprintf(el, sizeof(el), "Text");
        else if (startsWith(xa, xb, "values(") && xb[-1] == ')') {
            NVar *m = findV(cx, xa + 7, xb - 1);
            if (m && isMap(m->ty)) valOf(m->ty, el, sizeof(el));
        }
        if (el[0]) addV(cx, c, ne, el, L->bend);
        return;
    }
}

static void translate(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    NBuf o;
    binit(&o, L->xl, sizeof(L->xl));
    cx->line = l;
    unsigned before = cx->forms;
    cx->forms = 0;
    cx->pre[0] = '\0';
    int r = NIM_R_FAIL;
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    switch (L->open) {
    case NIM_O_IF: r = xCondHead(cx, l, &o, "if"); break;
    case NIM_O_ELIF:
        bput(&o, "} else ");
        r = xCondHead(cx, l, &o, "if");
        break;
    case NIM_O_ELSE:
        bput(&o, "} else {");
        r = NIM_R_OK;
        break;
    case NIM_O_WHILE: r = xCondHead(cx, l, &o, "loop"); break;
    case NIM_O_FOR: r = xFor(cx, l, &o); break;
    case NIM_O_PROC: r = xProcHead(cx, l, &o, L->why, sizeof(L->why)); break;
    case NIM_O_TYPEOBJ: r = xTypeHead(cx, l, &o); break;
    case NIM_O_TYPESEC:
        snprintf(L->why, sizeof(L->why), "each type is `type Item { ... }`");
        L->noCloser = true;
        cx->forms |= NIM_F_TYPE;
        r = NIM_R_DEL;
        break;
    case NIM_O_TRY: r = xTryHead(cx, l, &o); break;
    case NIM_O_CASE: r = xCaseHead(cx, l, &o, L->why, sizeof(L->why)); break;
    case NIM_O_WHEN:
        if (strstr(L->a, "isMainModule")) {
            snprintf(L->why, sizeof(L->why), "an Aether program runs its lines from the top, so `when isMainModule:` goes");
            L->noCloser = true;
            cx->forms |= NIM_F_MAIN;
            r = NIM_R_DEL;
        }
        break;
    case NIM_O_NONE:
        if (startsWord(a, b, "case")) {
            r = xCaseHead(cx, l, &o, L->why, sizeof(L->why));
            break;
        }
        if (startsWord(a, b, "proc") || startsWord(a, b, "func")) {
            /* `proc f(x: int): int = x * 2` */
            NProc *f = NULL;
            for (int i = 0; i < cx->nf; i++)
                if (cx->f[i].line == l) f = &cx->f[i];
            if (!f || f->usesResult) break;
            if (f->cmp) {
                r = xProcHead(cx, l, &o, L->why, sizeof(L->why));
                break;
            }
            if (!lexRange(a, b)) break;
            int eq = findTop(0, g_nt, "=");
            if (eq < 0) break;
            NBuf h;
            char head[600];
            binit(&h, head, sizeof(head));
            if (xProcHead(cx, l, &h, L->why, sizeof(L->why)) != NIM_R_OK) break;
            if (!lexRange(a, b)) break;
            eq = findTop(0, g_nt, "=");
            XV x;
            cx->curProc = (int)(f - cx->f);
            bool ok = xSub(cx, eq + 1, g_nt, &x);
            cx->curProc = -1;
            if (!ok) break;
            if (!strcmp(f->ret, "Real")) asReal(&x);
            bputf(&o, "%s ret %s; }", head, x.s);
            r = o.ok ? NIM_R_OK : NIM_R_FAIL;
            break;
        }
        r = xStmtText(cx, a, b, &o, L->why, sizeof(L->why));
        break;
    default: break;
    }
    /* an opener's head that would need a statement before it */
    if (cx->pre[0] && r == NIM_R_OK) r = NIM_R_FAIL;
    cx->pre[0] = '\0';
    if (r == NIM_R_FAIL) {
        unsigned seen = cx->forms;
        L->forms = seen;
    } else L->forms = cx->forms;
    cx->forms |= before;
    if (L->res == NIM_R_SAME || !L->done) L->res = r;
    L->done = true;
}

/* a short block whole on its first line: `if c { a; b; }` */
static void spans(NCx *cx) {
    for (int h = 1; h <= cx->n; h++) {
        NLine *H = &cx->L[h];
        if (H->kind != NIM_L_CODE || H->cont || H->inSpan || H->res != NIM_R_OK || H->spanEnd > h || H->member) continue;
        if (H->open != NIM_O_IF && H->open != NIM_O_FOR && H->open != NIM_O_WHILE && H->open != NIM_O_PROC) continue;
        /* the chain: `if`, `elif`, `else` */
        int mem[4], nm = 0;
        for (int m = h; m && nm < 4; m = cx->L[m].next) mem[nm++] = m;
        if (nm == 4 || cx->L[mem[nm - 1]].next) continue;
        int end = cx->L[mem[nm - 1]].bend;
        char out[NXL];
        NBuf o;
        binit(&o, out, sizeof(out));
        int stmts = 0;
        bool ok = true;
        NProc *f = NULL;
        if (H->open == NIM_O_PROC)
            for (int i = 0; i < cx->nf; i++)
                if (cx->f[i].line == h) f = &cx->f[i];
        for (int i = 0; i < nm && ok; i++) {
            NLine *M = &cx->L[mem[i]];
            if (M->res != NIM_R_OK) ok = false;
            bputf(&o, "%s%s", i ? " " : "", M->xl);
            int bodyN = 0;
            for (int k = mem[i] + 1; k <= M->bend && ok; k++) {
                NLine *K = &cx->L[k];
                if (K->kind != NIM_L_CODE || K->cont) continue;
                if (K->open || K->lend > k || K->spanEnd > k) {
                    ok = false;
                    break;
                }
                if (K->res == NIM_R_DEL && !K->defName[0] && strstr(K->why, "discard")) continue;
                if (K->res != NIM_R_OK) {
                    ok = false;
                    break;
                }
                bodyN++;
                stmts++;
                /* a procedure of one statement: `ret x;` */
                if (f && bodyN == 1) {
                    if (!strncmp(K->xl, "result = ", 9)) {
                        char t[NXL];
                        snprintf(t, sizeof(t), "ret %s", K->xl + 9);
                        bputf(&o, " %s", t);
                        continue;
                    }
                }
                bputf(&o, " %s", K->xl);
            }
            if (!bodyN && H->open != NIM_O_IF) ok = false;
        }
        if (!ok || stmts > 4 || (f && stmts != 1)) continue;
        if (f) {
            /* only `result = x` or `return x`, one statement */
            if (stmts != 1 || !strstr(out, " ret ")) continue;
            /* `let result: R = ...;` is not needed */
            char *lr = strstr(out, " let result: ");
            if (lr) {
                char *semi = strchr(lr + 1, ';');
                if (semi) {
                    memmove(lr, semi + 1, strlen(semi + 1) + 1);
                    o.u = strlen(out);
                }
            }
        }
        bput(&o, " }");
        if (!o.ok || strlen(out) > 170) continue;
        snprintf(H->xl, sizeof(H->xl), "%s", out);
        H->resultClose = false;
        for (int i = 0; i < nm; i++) cx->L[mem[i]].noCloser = true;
        markSpan(cx, h, end, H->open == NIM_O_PROC ? "function" : "block");
    }
}

/* each block's `}` on its last line */
static void closers(NCx *cx) {
    for (int o = cx->n; o >= 1; o--) {
        NLine *O = &cx->L[o];
        if (O->kind != NIM_L_CODE || O->cont || !O->open || O->noCloser || O->inSpan) continue;
        if (O->open == NIM_O_TYPEOBJ || O->open == NIM_O_TYPESEC || O->open == NIM_O_CASE || O->open == NIM_O_WHEN) continue;
        if (O->next) continue;
        if (O->res != NIM_R_OK && O->res != NIM_R_SAME && O->open != NIM_O_ELSE) continue;
        if (O->spanEnd >= O->bend && O->spanEnd > o) continue;
        int e = O->bend;
        if (e <= o) continue;
        /* the tester's own `}` */
        int nx = nextHead(cx, cx->L[e].lend ? cx->L[e].lend : e);
        if (nx && cx->L[nx].ind <= O->ind && cx->L[nx].a[0] == '}') continue;
        if (O->open == NIM_O_AETH) {
            /* its own `{` less the `}` its lines close; a block inside it
             * closes itself */
            int net = braceNet(O->a, O->b);
            for (int k = o + 1; k <= e; k++)
                if (cx->L[k].kind == NIM_L_CODE && cx->L[k].aeth && cx->L[k].parent == o && !cx->L[k].open)
                    net += braceNet(cx->L[k].a, cx->L[k].b);
            if (net <= 0) continue;
        }
        int u = unitOf(cx, e);
        NLine *U = &cx->L[u];
        const char *ct = O->resultClose ? " ret result; }" : " }";
        if (strlen(U->closeText) + strlen(ct) + 1 >= sizeof(U->closeText)) continue;
        strcat(U->closeText, ct);
    }
    /* the `}` joins the line's text */
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (!L->closeText[0]) continue;
        if (L->res == NIM_R_FAIL) continue;
        if (L->res == NIM_R_SAME) {
            snprintf(L->xl, sizeof(L->xl), "%.*s", (int)(L->b - L->a), L->a);
            L->res = NIM_R_OK;
        } else if (L->res == NIM_R_DEL) {
            L->xl[0] = '\0';
            L->res = NIM_R_OK;
            L->usedTo = 0;
            L->defName[0] = '\0';
        }
        size_t n = strlen(L->xl);
        const char *ct = L->closeText;
        if (!n) ct++;
        if (n + strlen(ct) + 1 < sizeof(L->xl)) strcat(L->xl, ct);
    }
}

static unsigned markForms(const char *a, const char *b) {
    static const struct {
        const char *m;
        unsigned bit;
    } fm[] = { { "import ", NIM_F_IMPORT }, { "let ", NIM_F_DECL },        { "var ", NIM_F_DECL },        { "object", NIM_F_TYPE },
               { "initTable", NIM_F_TABLE }, { "notin", NIM_F_TABLE },      { "toSeq", NIM_F_TABLE },      { "hasKey", NIM_F_TABLE },
               { "@[", NIM_F_SEQ },          { ".add(", NIM_F_SEQ },        { "inc ", NIM_F_INC },         { "dec ", NIM_F_INC },
               { "echo", NIM_F_ECHO },       { "case ", NIM_F_CASE },       { "of ", NIM_F_CASE },         { "try", NIM_F_TRY },
               { "except", NIM_F_TRY },      { "parseInt", NIM_F_TRY },     { "parseFloat", NIM_F_TRY },   { "proc ", NIM_F_PROC },
               { "result", NIM_F_PROC },     { ".toLowerAscii", NIM_F_METHOD }, { ".split(", NIM_F_METHOD }, { ".len", NIM_F_METHOD },
               { ".join(", NIM_F_METHOD },   { ".sort", NIM_F_SORT },       { "sorted", NIM_F_SORT },      { "formatFloat", NIM_F_FMT },
               { "$", NIM_F_FMT },           { "&\"", NIM_F_FMT },          { "toFloat", NIM_F_CONV },     { "float(", NIM_F_CONV },
               { " and ", NIM_F_OP },        { " or ", NIM_F_OP },          { "not ", NIM_F_OP },          { " & ", NIM_F_OP },
               { " mod ", NIM_F_OP },        { "isMainModule", NIM_F_MAIN }, { "discard", NIM_F_DISCARD } };
    unsigned f = 0;
    for (size_t i = 0; i < sizeof(fm) / sizeof(fm[0]); i++) {
        size_t n = strlen(fm[i].m);
        for (const char *c = a; c + n <= b; c++)
            if (!memcmp(c, fm[i].m, n)) {
                f |= fm[i].bit;
                break;
            }
    }
    if (b > a && b[-1] == ':') f |= NIM_F_BLOCK;
    return f;
}

/* Nim's own marks, on lines with no `;`: strong ones (`import std/...`, a
 * `proc f(...) =` header, `initTable[`, `toLowerAscii`, `ffDecimal`, `toSeq(`,
 * `= object`, `isMainModule`, `proc (a, b: T)`) and weaker ones (`echo`, `inc n`, `discard`,
 * `@[`, `notin`, `seq[`, `&"`); another language's own lines (`def`, `begin`,
 * `end`, `fi`, `done`, `#include`) say it is not Nim */
bool aetherLooksLikeNim(const char *src) {
    if (!src) return false;
    int strong = 0, weak = 0, echo = 0, blk = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        if (startsWord(a, b, "def") || startsWith(a, b, "print(") || spanIs(a, b, "begin") || spanIs(a, b, "end") ||
            startsWith(a, b, "end;") || startsWith(a, b, "end.") || spanIs(a, b, "fi") || spanIs(a, b, "done") ||
            spanIs(a, b, "esac") || startsWith(a, b, "#include") || startsWith(a, b, "#!/"))
            return false;
        if (a < b && b[-1] != ';' && !startsWith(a, b, "//")) {
            static const char *const imp[] = { "import std/", "import strutils", "import tables", "import sequtils",
                                               "import strformat", "import algorithm", NULL };
            for (int i = 0; imp[i]; i++)
                if (startsWith(a, b, imp[i])) {
                    strong++;
                    break;
                }
            if ((startsWord(a, b, "proc") || startsWord(a, b, "func")) && b[-1] == '=') strong++;
            if (endsWith(a, b, "= object") || endsWith(a, b, "= ref object")) strong++;
            static const char *const sm[] = { "initTable[", "toLowerAscii", "ffDecimal", "toSeq(", "isMainModule",
                                              "mgetOrPut(", "newSeq[", "toTable(", "proc (", "proc(",
                                              "initCountTable[", ".mapIt(", NULL };
            for (int i = 0; sm[i]; i++) {
                const char *f = lineFind(a, le, sm[i]);
                if (f && f < b) {
                    strong++;
                    break;
                }
            }
            if (startsWord(a, b, "echo")) echo = 1;
            /* a block opened with `:`, as Python's are; Python has no `echo` */
            if (b[-1] == ':' && (startsWord(a, b, "for") || startsWord(a, b, "while") || startsWord(a, b, "if") ||
                                 startsWord(a, b, "elif") || startsWord(a, b, "else") || startsWord(a, b, "try") ||
                                 startsWord(a, b, "except") || startsWord(a, b, "of")))
                blk = 1;
            if ((startsWord(a, b, "inc") || startsWord(a, b, "dec")) && a + 4 < b && a[3] == ' ' && wordCh(a[4]))
                weak++;
            else if (spanIs(a, b, "discard")) weak++;
            else {
                static const char *const wm[] = { "@[", " notin ", "seq[", "&\"", "fmt\"", NULL };
                for (int i = 0; wm[i]; i++) {
                    const char *f = lineFind(a, le, wm[i]);
                    /* `&"` and `fmt"` open a string, not close one (`import "fmt"`) */
                    if (f && f < b && (i < 3 || f == a || (f[-1] != '"' && !wordCh(f[-1])))) {
                        weak++;
                        break;
                    }
                }
            }
        }
        ls = *le ? le + 1 : le;
    }
    return strong >= 2 || (strong >= 1 && strong + weak + echo >= 2) || (weak >= 1 && weak + echo >= 2) ||
           (echo && blk);
}

static NCx *planFor(const char *src) {
    NCx *cx = &g_ncx;
    free(cx->L);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    cx->curProc = -1;
    hintLinesReset();
    int n = 0;
    while (hintLineAt(src, n + 1)) n++;
    if (n == 0 || n > NMAXL) return NULL;
    cx->n = n;
    cx->L = (NLine *)calloc((size_t)n + 2, sizeof(NLine));
    if (!cx->L) return NULL;
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        L->ls = hintLineAt(src, l);
        const char *le = strchr(L->ls, '\n');
        L->le = le ? le : L->ls + strlen(L->ls);
        const char *a = L->ls, *b = L->le;
        int ind = 0;
        while (a + ind < b && (a[ind] == ' ' || a[ind] == '\t')) ind++;
        L->ind = ind;
        for (const char *c = a; c < b; c++) {
            if (*c == '"' || *c == '\'') {
                const char *e = skipLit(c, b);
                c = e > c ? e - 1 : c;
                continue;
            }
            if (*c == '/' && c + 1 < b && c[1] == '/') break;
            if (*c == '#') {
                L->ca = c + 1;
                L->cb = b;
                b = c;
                break;
            }
        }
        trim(&a, &b);
        L->a = a;
        L->b = b;
        L->kind = a < b ? NIM_L_CODE : L->ca ? NIM_L_CMT : NIM_L_BLANK;
        L->lend = l;
    }
    /* statements over several lines: open brackets, or a trailing `,` or operator */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont) continue;
        int depth = bracketNet(L->a, L->b);
        int e = l;
        const char *tb = L->b;
        while (e < n && (depth > 0 || (tb > L->a && (tb[-1] == ',' || tb[-1] == '&' || endsWith(L->a, tb, " and") ||
                                                       endsWith(L->a, tb, " or"))))) {
            int k = e + 1;
            while (k <= n && cx->L[k].kind != NIM_L_CODE) k++;
            if (k > n) break;
            cx->L[k].cont = l;
            depth += bracketNet(cx->L[k].a, cx->L[k].b);
            tb = cx->L[k].b;
            e = k;
        }
        L->lend = e;
        for (int k = l + 1; k < e; k++)
            if (cx->L[k].kind != NIM_L_CODE) cx->L[k].cont = l;
        l = e;
    }
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind == NIM_L_CODE && !L->cont) L->aeth = isAethLine(L->a, cx->L[L->lend].b);
    }
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind == NIM_L_CODE && !L->cont) L->open = openerOf(cx, l);
    }
    /* the blocks, by indentation */
    int stk[256], sp = 0, prevEnd = 0;
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont) continue;
        while (sp > 0 && cx->L[stk[sp - 1]].ind >= L->ind) {
            cx->L[stk[sp - 1]].bend = prevEnd;
            sp--;
        }
        L->parent = sp ? stk[sp - 1] : 0;
        if (L->open && sp < 256) stk[sp++] = l;
        prevEnd = L->lend;
    }
    while (sp > 0) {
        cx->L[stk[sp - 1]].bend = prevEnd;
        sp--;
    }
    /* the chains: `if` / `elif` / `else`, `of`, `try` / `except` */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || L->aeth) continue;
        int nx = nextHead(cx, L->bend > l ? L->bend : L->lend);
        if (!nx || cx->L[nx].ind != L->ind || cx->L[nx].aeth) continue;
        int k = cx->L[nx].open;
        bool ok = false;
        if (L->open == NIM_O_IF || L->open == NIM_O_ELIF) ok = k == NIM_O_ELIF || k == NIM_O_ELSE;
        else if (L->open == NIM_O_OF) ok = k == NIM_O_OF || k == NIM_O_ELSE || k == NIM_O_ELIF;
        else if (L->open == NIM_O_TRY || L->open == NIM_O_EXCEPT) ok = k == NIM_O_EXCEPT || k == NIM_O_FINALLY;
        if (ok) {
            L->next = nx;
            cx->L[nx].member = true;
        }
    }
    prePass(cx);
    /* each line in order */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        cx->line = l;
        if (L->kind == NIM_L_BLANK) {
            L->res = NIM_R_SAME;
            continue;
        }
        if (L->cont) continue;
        if (L->kind == NIM_L_CMT) {
            if (L->done) continue;
            if (l == 1 && L->ca && L->ca[0] == '!') {
                L->res = NIM_R_DEL;
                snprintf(L->why, sizeof(L->why), "Aether runs the file itself");
            } else {
                const char *ca = L->ca, *cb = L->cb;
                while (ca < cb && *ca == '#') ca++;
                trim(&ca, &cb);
                snprintf(L->xl, sizeof(L->xl), "// %.*s", (int)(cb - ca), ca);
                L->res = NIM_R_OK;
                L->forms = NIM_F_COMMENT;
            }
            L->done = true;
            continue;
        }
        if (L->done) continue;
        /* the procedure a line is in */
        cx->curProc = -1;
        for (int i = 0; i < cx->nf; i++)
            if (l > cx->f[i].line && l <= cx->f[i].end) cx->curProc = i;
        if (L->aeth) {
            aethLearn(cx, l);
            L->res = NIM_R_SAME;
            L->done = true;
            continue;
        }
        translate(cx, l);
        if (L->res == NIM_R_FAIL) L->forms |= markForms(L->a, cx->L[L->lend].b);
    }
    /* a statement's other lines go with it */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != NIM_L_CODE || L->cont || L->lend <= l || L->inSpan) continue;
        if (L->res == NIM_R_OK || L->res == NIM_R_DEL) markSpan(cx, l, L->lend, "statement");
        else
            for (int k = l + 1; k <= L->lend; k++) cx->L[k].res = L->res;
    }
    spans(cx);
    closers(cx);
    return cx;
}

/* ---- the hint ---- */

/* the forms for lines the hint does not tell, most needed first: a program
 * prints (`fx`), and a model writes its own sort when it is not told one (a
 * model tester's round 1352) */
static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { NIM_F_ECHO, "`echo a, b` and `echo &\"{a}: {b}\"` are `fx { println(a, \": \", b); }`" },
    { NIM_F_SORT, "`xs.sort()` is `xs = sorted(xs);`, and a sort by fields with `cmp` is "
              "`rs = sorted_by_desc(sorted_by(rs, \"name\"), \"score\");`, each sort stable" },
    { NIM_F_SORTKEY, "a sort by a computed value, such as a mean, is a sort by a field: add `mean: Real` to the type, set "
                 "it on each record, then `rs = sorted_by_desc(sorted_by(rs, \"name\"), \"mean\");`" },
    { NIM_F_TRY, "`try: n = parseInt(s)` with `except ValueError:` is `let (n, nOk) = try_parse_int(s); if !nOk { ... }`, "
             "and `parseFloat` is `try_parse_real`" },
    { NIM_F_CASE, "`case k` with `of \"a\":` and `else:` is `if k == \"a\" { ... } else { ... }`" },
    { NIM_F_PROC, "`proc f(a: int): float =` is `fn f(a: Int) -> Real {`, and `result = x` or `return x` is `ret x;`" },
    { NIM_F_COUNT, "`initCountTable[string]()` is `{}`, a `Map[Text, Int]`, and `t.inc(k)` is `t[k] = get(t, k, 0) + 1;`; "
               "`t.sort()` then `for k, n in t:` is a sort of records: `type KeyCount { key: Text; n: Int; }`, a "
               "list `rows` of them from `keys(t)`, then `rows = sorted_by_desc(sorted_by(rows, \"key\"), \"n\");`" },
    { NIM_F_MAPIT, "`xs.mapIt(it.name)` is a list built in a loop: `let names: Text[] = []; loop it in xs { names = names + "
               "[it.name]; }`" },
    { NIM_F_TABLE, "`initTable[string, V]()` is `{}`, a `Map[Text, V]`; `k in t` and `k notin t` are `has(t, k)` and "
               "`!has(t, k)`, and `toSeq(t.keys)` is `keys(t)`" },
    { NIM_F_BLOCK, "a block is in braces, not by indentation and `:`: `for x in xs:` is `loop x in xs {`, `if c:` is "
               "`if c {`, `elif c:` is `} else if c {`, and a block ends with `}`" },
    { NIM_F_FMT, "`formatFloat(x, ffDecimal, 1)` and `{x:.1f}` are `format_float(x, 1)`, and `$n` is `int_to_text(n)`" },
    { NIM_F_TYPE, "`type Item = object` with its fields below is `type Item { name: Text; n: Int; }`, and "
              "`Item(name: s)` is `new Item { name: s }`" },
    { NIM_F_DECL, "`var n = 0` and `let s = \"x\"` are `let n: Int = 0;` and `let s: Text = \"x\";`, with `int` as `Int`, "
              "`float` as `Real`, `string` as `Text` and `seq[T]` as `T[]`" },
    { NIM_F_SEQ, "`@[a, b]` is `[a, b]`, and `xs.add(x)` is `xs = xs + [x];`" },
    { NIM_F_METHOD, "`s.toLowerAscii()` is `lower(s)`, `s.split(',')` is `split(s, \",\")`, `xs.len` is `length(xs)`, and "
                "a call `x.f(y)` is `f(x, y)`" },
    { NIM_F_INC, "`inc n` is `n += 1;`" },
    { NIM_F_OP, "`and`, `or` and `not` are `&&`, `||` and `!`, `&` on texts is `+`, and `mod` is `%`" },
    { NIM_F_CONV, "`x.toFloat` and `float(x)` are `real(x)`" },
    { NIM_F_MAIN, "`proc main() =` and its call go: an Aether program runs its lines from the top" },
    { NIM_F_DISCARD, "`discard` goes: an empty branch is `{ }`" },
    { NIM_F_COMMENT, "a comment starts with `//`, not `#`" },
    { NIM_F_IMPORT, "`import std/[...]` goes: Aether's builtins need no import" },
};

typedef struct {
    int line;
    bool del;
} NTold;

static void putLines(NBuf *h, NCx *cx, int l) {
    if (cx->L[l].spanEnd > l) bputf(h, "%d to %d", l, cx->L[l].spanEnd);
    else bputf(h, "%d", l);
}

static const char *nimHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1 || !aetherLooksLikeNim(src)) return NULL;
    if (src == g_nimLastSrc && strlen(src) == g_nimLastLen && line == g_nimLastLine) {
        snprintf(g_nimHint, sizeof(g_nimHint), "this is Nim: the hint above tells line %d.", line);
        return g_nimHint;
    }
    NCx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    if (getenv("AETHER_NIM_DEBUG"))
        for (int l = 1; l <= cx->n; l++)
            fprintf(stderr, "nim %3d %c %s\n", l, "SODF"[cx->L[l].res & 3],
                    cx->L[l].res == NIM_R_OK ? cx->L[l].xl : cx->L[l].res == NIM_R_DEL ? cx->L[l].why : "");
    int target = line;
    int delLead = 0;
    if (cx->L[line].res == NIM_R_DEL) {
        int l = unitOf(cx, line);
        if (l != line && cx->L[l].res == NIM_R_OK) target = l;
        else {
            delLead = l;
            target = 0;
            for (int k = 1; k <= cx->n && !target; k++)
                if (cx->L[k].res == NIM_R_OK && !cx->L[k].inSpan) target = k;
            if (!target && !delLead) return NULL;
        }
    } else if (cx->L[line].res != NIM_R_OK) {
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == NIM_L_BLANK) continue;
            if (cx->L[l].res == NIM_R_OK && !cx->L[l].inSpan) target = l;
            break;
        }
        if (!target)
            for (int l = 1; l <= cx->n && !target; l++)
                if (cx->L[l].res == NIM_R_OK && !cx->L[l].inSpan) target = l;
        if (!target && cx->L[line].res != NIM_R_FAIL) return NULL;
    } else if (cx->L[line].inSpan) {
        target = unitOf(cx, line);
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    int delEnd = delLead && cx->L[delLead].spanEnd > delLead ? cx->L[delLead].spanEnd : delLead;
    for (int k = delLead; delLead && k <= delEnd; k++) told[k] = true;
    NTold items[24];
    int ni = 0, nk = 0;
    size_t total = 0;
    if (target) {
        items[0].line = target;
        items[0].del = false;
        ni = nk = 1;
        total = strlen(cx->L[target].xl);
        told[target] = true;
        for (int k = target + 1; k <= cx->L[target].spanEnd; k++) told[k] = true;
    }
    if (delLead && cx->L[delLead].usedTo)
        for (int l = cx->L[delLead].usedFrom; l <= cx->L[delLead].usedTo && nk < 8; l++) {
            NLine *L = &cx->L[l];
            if (told[l] || L->res != NIM_R_OK || L->inSpan || total + strlen(L->xl) > 1100) continue;
            items[ni].line = l;
            items[ni].del = false;
            ni++;
            nk++;
            total += strlen(L->xl);
            told[l] = true;
            for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
        }
    for (int l = 1; l <= cx->n && ni < 22; l++) {
        NLine *L = &cx->L[l];
        if (told[l] || L->res == NIM_R_SAME || L->res == NIM_R_FAIL || L->inSpan || L->cont) continue;
        if (L->res == NIM_R_DEL) {
            if (!L->usedTo) {
                items[ni].line = l;
                items[ni].del = true;
                ni++;
                told[l] = true;
                for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
            }
            continue;
        }
        if (nk >= 8 || total + strlen(L->xl) > 1100) continue;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
        for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
    }
    for (int l = 1; l <= cx->n && ni < 22; l++) {
        NLine *L = &cx->L[l];
        if (told[l] || L->res != NIM_R_DEL || L->inSpan || !L->usedTo) continue;
        bool all = true;
        for (int u = L->usedFrom; u <= L->usedTo && all; u++)
            if (cx->L[u].res == NIM_R_OK && !told[u]) all = false;
        if (!all) continue;
        items[ni].line = l;
        items[ni].del = true;
        ni++;
        told[l] = true;
        for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
    }
    NBuf h;
    binit(&h, g_nimHint, sizeof(g_nimHint));
    NLine *F = &cx->L[target];
    if (delLead && delEnd > delLead)
        bputf(&h, "this is Nim: delete lines %d to %d: %s.", delLead, delEnd, cx->L[delLead].why);
    else if (delLead) bputf(&h, "this is Nim: delete line %d: %s.", delLead, cx->L[delLead].why);
    else if (!target) bput(&h, "this is Nim:");
    else if (target == line && F->spanEnd <= target) bputf(&h, "this is Nim: in Aether the line is `%s`.", F->xl);
    else {
        bput(&h, "this is Nim: in Aether line");
        if (F->spanEnd > target) bput(&h, "s");
        bput(&h, " ");
        putLines(&h, cx, target);
        bputf(&h, " %s `%s`.", F->spanEnd > target ? "are" : "is", F->xl);
    }
    int rest[24], nr = 0;
    for (int i = delLead || !target ? 0 : 1; i < ni; i++)
        if (!items[i].del) rest[nr++] = i;
    for (int i = 1; i < nr; i++)
        for (int k = i; k > 0 && items[rest[k]].line < items[rest[k - 1]].line; k--) {
            int t = rest[k];
            rest[k] = rest[k - 1];
            rest[k - 1] = t;
        }
    if (nr == 1) {
        int l = items[rest[0]].line;
        bput(&h, cx->L[l].spanEnd > l ? " Lines " : " Line ");
        putLines(&h, cx, l);
        bputf(&h, " %s Nim %s: in Aether %s `%s`.", cx->L[l].spanEnd > l ? "are" : "is", delLead ? "as well" : "too",
              cx->L[l].spanEnd > l ? "they are" : "it is", cx->L[l].xl);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putLines(&h, cx, items[rest[i]].line);
        }
        bputf(&h, " are Nim %s: in Aether they are ", delLead ? "as well" : "too");
        for (int i = 0; i < nr; i++)
            bputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", cx->L[items[rest[i]].line].xl);
        bput(&h, ".");
    }
    bool done[24] = { false };
    for (int i = 0; i < ni; i++) {
        if (!items[i].del || done[i]) continue;
        const char *why = cx->L[items[i].line].why;
        int grp[24], ng = 0;
        for (int k = i; k < ni; k++)
            if (items[k].del && !done[k] && !strcmp(cx->L[items[k].line].why, why)) {
                grp[ng++] = k;
                done[k] = true;
            }
        bput(&h, ng > 1 || cx->L[items[i].line].spanEnd > items[i].line ? " Delete lines " : " Delete line ");
        for (int k = 0; k < ng; k++) {
            bput(&h, k == 0 ? "" : k == ng - 1 ? " and " : ", ");
            putLines(&h, cx, items[grp[k]].line);
        }
        bputf(&h, ": %s.", why);
    }
    int more = 0, firstMore = 0, lastMore = 0;
    unsigned toldForms = 0;
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (told[l]) {
            toldForms |= L->forms;
            continue;
        }
        if (L->kind == NIM_L_BLANK || L->inSpan || L->cont || (L->res != NIM_R_OK && L->res != NIM_R_FAIL)) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
    }
    if (more) {
        bool only = !target && !delLead && !ni;
        if (more == 1 && cx->L[firstMore].spanEnd > firstMore)
            bputf(&h, only ? " lines %d to %d are still Nim" : " Lines %d to %d are Nim as well", firstMore,
                  cx->L[firstMore].spanEnd);
        else if (more == 1) bputf(&h, only ? " line %d is still Nim" : " Line %d is Nim as well", firstMore);
        else bputf(&h, only ? " %d lines, %d to %d, are still Nim" : " %d more lines, %d to %d, are still Nim", more,
                   firstMore, lastMore);
        int nf = 0;
        unsigned shown = 0;
        unsigned pending = 0;
        for (int l = 1; l <= cx->n; l++) {
            NLine *L = &cx->L[l];
            if (told[l] || L->kind == NIM_L_BLANK || L->inSpan || L->cont || (L->res != NIM_R_OK && L->res != NIM_R_FAIL)) continue;
            pending |= L->forms;
        }
        for (int pass = 0; pass < 2 && nf < 5; pass++)
            for (size_t i = 0; i < sizeof(kForms) / sizeof(kForms[0]) && nf < 5; i++) {
                unsigned bit = kForms[i].bit;
                if (!(pending & bit) || (shown & bit) || (pass == 0 && (toldForms & bit))) continue;
                if (h.u + strlen(kForms[i].text) + 60 > 1600) continue;
                bputf(&h, "%s%s", nf == 0 ? ": in Aether, " : "; ", kForms[i].text);
                shown |= bit;
                nf++;
            }
        bput(&h, nf ? "; and each statement ends with `;`." : ".");
    }
    free(told);
    if (!h.ok) return NULL;
    if (!aetherStderrMuted()) {
        g_nimLastSrc = src;
        g_nimLastLen = strlen(src);
        g_nimLastLine = line;
    }
    return g_nimHint;
}

const char *aetherNimLineHint(int line) { return nimHint(line); }
