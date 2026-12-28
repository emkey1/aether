/* F# lines in Aether's words.
 *
 * A hurried model with F# habits (a model tester's F# series, round 1358,
 * 2026-12-10) writes `open System`, `type Reading = { Station: string; ... }`,
 * lists with `;` between the items, `let mutable n = 0` and `n <- n + 1`,
 * `let parse (line: string) : Reading option =` with `match line.Split(',')
 * with | [| s; d; t |] -> ...` and `match Double.TryParse(t) with | true, v ->
 * Some { ... } | _ -> None`, pipelines (`xs |> List.groupBy (fun r ->
 * r.Station) |> List.sortBy fst`), `for (k, rs) in groups do`, `List.min`,
 * `List.average`, `List.exists (fun t -> t < 0.0)`, `if c then a else b` as a
 * value and `printfn "%s: %d, %.1f" a n x`. The OCaml module took it for OCaml
 * and told `open(System);`. When the program is plainly F#, the error line, up
 * to eight more of its F# lines from the top and the lines Aether does without
 * are told in Aether, as the Nim module tells Nim: blocks by indentation get
 * their `}` on their last line, a function that gives an option gives a pair,
 * `(value, found)`, and a pipeline's steps become the loops and builtins that do
 * the same.
 *
 * aetherFSharpLineHint(line) gives that hint, or NULL when the program is not F#
 * or the line is not one this file can tell. AETHER_FSHARP_DEBUG=1 prints the
 * module's reading of each line to stderr, for its tests. */

#include "aether/fsharp_hints.h"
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

static bool endsWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return endsWith(a, b, w) && (b - n == a || !wordCh(b[-(long)n - 1]));
}

static bool hasWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    for (const char *c = a; c + n <= b; c++)
        if (!memcmp(c, w, n) && (c == a || !wordCh(c[-1])) && (c + n == b || !wordCh(c[n]))) return true;
    return false;
}

static bool hasText(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    for (const char *c = a; c + n <= b; c++)
        if (!memcmp(c, w, n)) return true;
    return false;
}

/* past the closing quote of the string whose opening quote is q, or NULL */
static const char *strEnd(const char *q, const char *b, bool verbatim) {
    for (const char *c = q + 1; c < b; c++) {
        if (*c == '\n') return NULL;
        if (!verbatim && *c == '\\' && c + 1 < b) {
            c++;
            continue;
        }
        if (*c == '"') {
            if (verbatim && c + 1 < b && c[1] == '"') {
                c++;
                continue;
            }
            return c + 1;
        }
    }
    return NULL;
}

/* a char literal at c (`','`, `'\n'`): past it, or NULL */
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

enum { FS_K_ID, FS_K_NUM, FS_K_STR, FS_K_FSTR, FS_K_CHR, FS_K_OP, FS_K_END };

typedef struct {
    int k;
    const char *a, *b; /* the text; for a string, its contents */
    bool real, raw;
} NTok;

#define NMAXT 900
static PSCAL_THREAD_LOCAL NTok g_t[NMAXT + 1];
static PSCAL_THREAD_LOCAL int g_nt, g_p, g_lim, g_end;

/* tokens of a..b after those there are; a dotted name (`List.map`,
 * `Double.TryParse`, `r.Temp`) is one token when its parts are words */
static bool lexCore(const char *a, const char *b) {
    const char *c = a;
    while (c < b) {
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') break;
        if (c + 1 < b && c[0] == '(' && c[1] == '*' && !(c + 2 < b && c[2] == ')')) {
            const char *e = c + 2;
            while (e + 1 < b && !(e[0] == '*' && e[1] == ')')) e++;
            if (e + 1 >= b) return false;
            c = e + 2;
            continue;
        }
        if (g_nt >= NMAXT) return false;
        NTok *t = &g_t[g_nt];
        memset(t, 0, sizeof(*t));
        if (*c == '$' && c + 1 < b && c[1] == '"') {
            const char *e = strEnd(c + 1, b, false);
            if (!e) return false;
            t->k = FS_K_FSTR;
            t->a = c + 2;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (*c == '"' || (*c == '@' && c + 1 < b && c[1] == '"')) {
            bool raw = *c == '@';
            const char *q = raw ? c + 1 : c;
            if (q + 2 < b && q[1] == '"' && q[2] == '"') return false;
            const char *e = strEnd(q, b, raw);
            if (!e) return false;
            t->k = FS_K_STR;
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
            t->k = FS_K_CHR;
            t->a = c + 1;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (identStart(*c)) {
            const char *s = c;
            while (c < b && (wordCh(*c) || *c == '\'')) c++;
            while (c + 1 < b && *c == '.' && identStart(c[1])) {
                c++;
                while (c < b && (wordCh(*c) || *c == '\'')) c++;
            }
            t->k = FS_K_ID;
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
            } else if (c < b && *c == '.' && !(c + 1 < b && c[1] == '.')) {
                t->real = true; /* `3.` */
                c++;
            }
            if (c + 1 < b && (*c == 'e' || *c == 'E') &&
                (isdigit((unsigned char)c[1]) || ((c[1] == '-' || c[1] == '+') && c + 2 < b && isdigit((unsigned char)c[2])))) {
                t->real = true;
                c += 2;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            t->k = FS_K_NUM;
            t->a = s;
            t->b = c;
            /* `10L`, `1.5f`, `2.0m` */
            if (c < b && strchr("LlfFmMuy", *c) && !(c + 1 < b && wordCh(c[1]))) {
                if (*c == 'f' || *c == 'F' || *c == 'm' || *c == 'M') t->real = true;
                c++;
            }
            g_nt++;
            continue;
        }
        static const char *const ops[] = { "|>", "<|", "<-", "->", "::", "<>", ">=", "<=", "&&", "||", "..", ":=",
                                           ">>", "**", "+=", "-=", NULL };
        int len = 1;
        for (int i = 0; ops[i]; i++)
            if (startsWith(c, b, ops[i])) {
                len = (int)strlen(ops[i]);
                break;
            }
        t->k = FS_K_OP;
        t->a = c;
        t->b = c + len;
        c += len;
        g_nt++;
    }
    g_t[g_nt].k = FS_K_END;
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
    return i >= 0 && i < g_end && (g_t[i].k == FS_K_ID || g_t[i].k == FS_K_OP) && spanIs(g_t[i].a, g_t[i].b, w);
}
static bool at(const char *w) { return g_p < g_lim && tIs(g_p, w); }
static bool atEnd(void) { return g_p >= g_lim; }
static void tokText(int i, char *o, size_t n) { snprintf(o, n, "%.*s", (int)(g_t[i].b - g_t[i].a), g_t[i].a); }

/* the token that closes the bracket at i, or -1 */
static int closeOf(int i) {
    int d = 0;
    for (int k = i; k < g_end; k++) {
        if (g_t[k].k != FS_K_OP || g_t[k].b - g_t[k].a != 1) continue;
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
        if (g_t[k].k == FS_K_OP && g_t[k].b - g_t[k].a == 1) {
            char c = *g_t[k].a;
            if (c == '(' || c == '[' || c == '{') d++;
            else if (c == ')' || c == ']' || c == '}') d--;
        }
        if (d == 0 && tIs(k, w)) return k;
    }
    return -1;
}

/* the last such token, or -1 */
static int findTopLast(int i, int e, const char *w) {
    int d = 0, r = -1;
    for (int k = i; k < e; k++) {
        if (g_t[k].k == FS_K_OP && g_t[k].b - g_t[k].a == 1) {
            char c = *g_t[k].a;
            if (c == '(' || c == '[' || c == '{') d++;
            else if (c == ')' || c == ']' || c == '}') d--;
        }
        if (d == 0 && tIs(k, w)) r = k;
    }
    return r;
}

static const char *const kKeywords[] = { "let", "mutable", "if", "then", "else", "elif", "for", "in", "do", "while",
                                         "match", "with", "when", "fun", "function", "type", "open", "rec", "and",
                                         "or", "of", "begin", "end", "yield", "return", "try", "finally", "not",
                                         "true", "false", "null", "done", "to", "downto", NULL };

static bool isKeyword(int i) {
    if (i < 0 || i >= g_end || g_t[i].k != FS_K_ID) return false;
    for (int k = 0; kKeywords[k]; k++)
        if (spanIs(g_t[i].a, g_t[i].b, kKeywords[k])) return true;
    return false;
}

/* ---- the program's plan ---- */

#define NMAXL 800
#define NXL 900

enum { FS_L_BLANK, FS_L_CMT, FS_L_CODE };
enum { FS_R_SAME, FS_R_OK, FS_R_DEL, FS_R_FAIL };
enum { FS_O_NONE, FS_O_IF, FS_O_ELIF, FS_O_ELSE, FS_O_FOR, FS_O_WHILE, FS_O_PROC, FS_O_TYPEREC, FS_O_MATCH, FS_O_ARM, FS_O_LETBLK, FS_O_AETH, FS_O_OTHER };
enum { FS_M_NONE, FS_M_ARRAY, FS_M_PARSE, FS_M_OPT, FS_M_VALUE, FS_M_TRYGET };

enum {
    FS_F_OPEN = 1u << 0, FS_F_BLOCK = 1u << 1, FS_F_DECL = 1u << 2, FS_F_TYPE = 1u << 3, FS_F_MAP = 1u << 4,
    FS_F_LIST = 1u << 5, FS_F_MUT = 1u << 6, FS_F_PRINT = 1u << 7, FS_F_MATCH = 1u << 8, FS_F_PARSE = 1u << 9,
    FS_F_FUN = 1u << 10, FS_F_METHOD = 1u << 11, FS_F_SORT = 1u << 12, FS_F_SORTKEY = 1u << 13, FS_F_FMT = 1u << 14,
    FS_F_CONV = 1u << 15, FS_F_OP = 1u << 16, FS_F_PIPE = 1u << 17, FS_F_MAIN = 1u << 18, FS_F_OPTION = 1u << 19,
    FS_F_GROUP = 1u << 20, FS_F_LAMBDA = 1u << 21
};

typedef struct {
    char name[48];
    char ty[64];
    int line, end;
    bool sortedKeys; /* a map whose keys an F# program walks in order */
    /* a map's entry, `kv` in `fun kv -> kv.Value`: `kv.Key` is kvKey, `kv.Value` is kvMap[kvKey] */
    char kvMap[64], kvKey[48], kvVt[48];
} NVar;

typedef struct {
    char name[48];
    int nf;
    char fn[16][32];
    char ft[16][48];
    bool pair; /* rows of a key and a value, as `fst` and `snd` read them */
    char src[48], srcVt[48]; /* rows made from a map's entries: `r.Value` is src[r.key] */
} NTy;

typedef struct {
    char name[48];
    int line, end;
    char ret[64]; /* Aether's type, or "" */
    char optTy[64]; /* for an option: the value's type */
    bool opt, isMain;
    int np;
    char pn[8][32];
    char pt[8][64];
} NProc;

typedef struct {
    const char *ls, *le; /* the line */
    const char *a, *b;   /* its code, trimmed, without a comment */
    int ind, kind, res;
    int lend;    /* a statement's last line (continued) */
    int cont;    /* the line whose statement this one continues */
    int open;    /* O_... */
    int bend;    /* an opener's block's last line */
    int parent;  /* the opener whose block holds the line */
    int next;    /* the next member of an `if` or `match` chain */
    int spanEnd; /* the last line this line's text tells */
    int inSpan;  /* the line whose text tells this one */
    int head;    /* an arm's `match` line */
    bool aeth, done, member, noCloser, inlineBody, closesSelf;
    bool orphan; /* a last arm whose `match` and first arms are Aether already */
    unsigned forms;
    int mkind, marity; /* a `match` line's kind, and an array pattern's length */
    char mvar[48], mok[48];
    char mkey[96]; /* `match d.TryGetValue(k) with`: k */
    char xl[NXL];
    int marm; /* a `match` line's first arm */
    int usedFrom, usedTo;
    char defName[48];
    char why[240];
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
    char pre[1200]; /* statements that go before the line's own (a pipeline's loops) */
    char mapName[48]; /* a declaration's name, for the loop that builds its value */
    bool mapUsed;
    char built[48];   /* the name of the last list or map a pipeline step built */
    char agg[16];     /* what the last aggregate was: `mean`, `total`, `n` */
    unsigned forms;
} NCx;

static PSCAL_THREAD_LOCAL NCx g_ncx;
static PSCAL_THREAD_LOCAL char g_fsHint[6000];
static PSCAL_THREAD_LOCAL const char *g_fsLastSrc;
static PSCAL_THREAD_LOCAL size_t g_fsLastLen;
static PSCAL_THREAD_LOCAL int g_fsLastLine;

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

/* the record type that has every one of these fields */
static NTy *tyWithFields(NCx *cx, char fs[][32], int n) {
    for (int i = 0; i < cx->nty; i++) {
        NTy *t = &cx->ty[i];
        bool all = n > 0;
        for (int k = 0; k < n && all; k++)
            if (!fieldTy(t, fs[k])) all = false;
        if (all) return t;
    }
    return NULL;
}

static NProc *findProc(NCx *cx, const char *name) {
    for (int i = 0; i < cx->nf; i++)
        if (!strcmp(cx->f[i].name, name)) return &cx->f[i];
    return NULL;
}

/* an F# type in Aether's words: `int`, `float`, `string list`,
 * `list<string>`, `Map<string, int>`, `Dictionary<string, int>` */
static bool fsType(NCx *cx, const char *a, const char *b, char *o, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return false;
    if (spanIs(a, b, "Int") || spanIs(a, b, "Real") || spanIs(a, b, "Text") || spanIs(a, b, "Bool")) {
        snprintf(o, n, "%.*s", (int)(b - a), a);
        return true;
    }
    static const struct {
        const char *f, *t;
    } base[] = { { "int", "Int" },       { "int32", "Int" },   { "int64", "Int" },     { "Int32", "Int" },
                 { "Int64", "Int" },     { "float", "Real" },  { "double", "Real" },   { "Double", "Real" },
                 { "decimal", "Real" },  { "float32", "Real" }, { "string", "Text" },  { "String", "Text" },
                 { "char", "Text" },     { "bool", "Bool" },   { "Boolean", "Bool" } };
    for (size_t i = 0; i < sizeof(base) / sizeof(base[0]); i++)
        if (spanIs(a, b, base[i].f)) {
            snprintf(o, n, "%s", base[i].t);
            return true;
        }
    char e[64];
    /* postfix: `string list`, `int array`, `float seq`, `int[]` */
    static const char *const post[] = { " list", " array", " seq", " ResizeArray", NULL };
    for (int i = 0; post[i]; i++)
        if (endsWith(a, b, post[i])) {
            if (!fsType(cx, a, b - strlen(post[i]), e, sizeof(e)) || isMap(e)) return false;
            snprintf(o, n, "%s[]", e);
            return true;
        }
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        if (!fsType(cx, a, b - 2, e, sizeof(e)) || isMap(e)) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    /* generic: `list<T>`, `Map<string, V>` */
    const char *lt = memchr(a, '<', (size_t)(b - a));
    if (lt && b[-1] == '>') {
        const char *ia = lt + 1, *ib = b - 1;
        if (spanIs(a, lt, "list") || spanIs(a, lt, "List") || spanIs(a, lt, "array") || spanIs(a, lt, "seq") ||
            spanIs(a, lt, "ResizeArray")) {
            if (!fsType(cx, ia, ib, e, sizeof(e)) || isMap(e)) return false;
            snprintf(o, n, "%s[]", e);
            return true;
        }
        if (spanIs(a, lt, "Map") || spanIs(a, lt, "Dictionary")) {
            int d = 0;
            const char *cm = NULL;
            for (const char *c = ia; c < ib; c++) {
                if (*c == '<') d++;
                else if (*c == '>') d--;
                else if (*c == ',' && d == 0 && !cm) cm = c;
            }
            char k[64], v[64];
            if (!cm || !fsType(cx, ia, cm, k, sizeof(k)) || strcmp(k, "Text") || !fsType(cx, cm + 1, ib, v, sizeof(v)))
                return false;
            snprintf(o, n, "Map[Text, %s]", v);
            return true;
        }
        return false;
    }
    char nm[64];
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

static NVar *findVs(NCx *cx, const char *s) { return findV(cx, s, s + strlen(s)); }

static NVar *addV(NCx *cx, const char *a, const char *b, const char *ty, int end) {
    if (b - a <= 0 || b - a >= 48) return NULL;
    /* the same name on the same line again: the same variable */
    for (int i = cx->nv - 1; i >= 0; i--)
        if (cx->v[i].line == cx->line && spanIs(a, b, cx->v[i].name)) {
            snprintf(cx->v[i].ty, sizeof(cx->v[i].ty), "%s", ty);
            cx->v[i].kvMap[0] = cx->v[i].kvKey[0] = cx->v[i].kvVt[0] = '\0';
            cx->v[i].end = end > 0 ? end : cx->n;
            return &cx->v[i];
        }
    if (cx->nv >= 500) return NULL;
    NVar *v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%.*s", (int)(b - a), a);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
    v->line = cx->line;
    v->end = end > 0 ? end : cx->n;
    return v;
}

static NVar *addVs(NCx *cx, const char *s, const char *ty, int end) { return addV(cx, s, s + strlen(s), ty, end); }

static bool wordOnly(const char *s) {
    if (!*s) return false;
    for (; *s; s++)
        if (!wordCh(*s)) return false;
    return true;
}

/* a name no variable has here: `base`, else `base2`, `base3` */
static void freshName(NCx *cx, const char *base, char *o, size_t n) {
    snprintf(o, n, "%s", base);
    for (int k = 2; k < 9 && findVs(cx, o); k++) snprintf(o, n, "%s%d", base, k);
}

/* ---- expressions ---- */

enum { FS_P_OR = 1, FS_P_AND, FS_P_NOT, FS_P_CMP, FS_P_ADD, FS_P_MUL, FS_P_UN, FS_P_ATOM };

typedef struct {
    char s[1300];
    char t[64];
    int pr;
    /* a lambda, `fun r -> body`: its parameters and its body's tokens */
    bool lam;
    int lamFrom, lamTo, nlp;
    char lp[2][32];
    /* a function named, not called: `fst`, `parse` */
    bool fref;
    /* `None`, or `Some x` with x in s */
    bool none, some;
    /* a call that gives an option: s is the call, t the value's type */
    bool opt;
    /* a map whose keys are walked in order (`List.sortBy fst`) */
    bool skeys;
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
    v->lam = v->fref = v->none = v->some = v->opt = v->skeys = false;
    return true;
}

static void paren(XV *v, int need) {
    if (v->pr >= need) return;
    char tmp[1300];
    snprintf(tmp, sizeof(tmp), "(%s)", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    v->pr = FS_P_ATOM;
}

static bool isIntLit(const char *s) {
    if (*s == '-') s++;
    if (!*s) return false;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return false;
    return true;
}

static void asReal(XV *v) {
    if (strcmp(v->t, "Int")) return;
    if (isIntLit(v->s)) {
        size_t n = strlen(v->s);
        if (n + 3 < sizeof(v->s)) memcpy(v->s + n, ".0", 3);
    } else {
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "real(%s)", v->s);
        snprintf(v->s, sizeof(v->s), "%s", tmp);
        v->pr = FS_P_ATOM;
    }
    snprintf(v->t, sizeof(v->t), "Real");
}

static bool asText(XV *v) {
    char tmp[1300];
    if (!strcmp(v->t, "Text")) return true;
    if (!strcmp(v->t, "Int")) snprintf(tmp, sizeof(tmp), "int_to_text(%s)", v->s);
    else if (!strcmp(v->t, "Real")) snprintf(tmp, sizeof(tmp), "real_to_text(%s)", v->s);
    else if (!strcmp(v->t, "Bool")) snprintf(tmp, sizeof(tmp), "(if %s { \"true\" } else { \"false\" })", v->s);
    else return false;
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    snprintf(v->t, sizeof(v->t), "Text");
    v->pr = FS_P_ATOM;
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

/* an expression in source text a..b (an interpolated string's `{...}`) */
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

/* expressions from token `from` to `to`, separated by `sep` */
static int xList(NCx *cx, int from, int to, const char *sep, XV *a, int max) {
    int n = 0, i = from;
    while (i < to) {
        int e = findTop(i, to, sep);
        if (e < 0) e = to;
        if (n >= max) return -1;
        if (e > i && !xSub(cx, i, e, &a[n])) return -1;
        if (e > i) n++;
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
    return xset(v, "Text", FS_P_ATOM, "%s", out);
}

/* a printf format's pieces and arguments, as `println`'s arguments
 * (`asArgs`) or as a Text sum: `%s`, `%d`, `%i`, `%f`, `%.1f`, `%g`, `%b`,
 * `%A`, `%O`, `%c`, `%%`, a width (`%5d`, `%-8s`) refused */
static bool fmtPrintf(const NTok *f, XV *args, int na, bool asArgs, NBuf *o, int *pieces) {
    int ai = 0, np = 0;
    char lit[1300];
    size_t ln = 0;
    for (const char *c = f->a; c <= f->b; c++) {
        if (c < f->b && *c != '%') {
            if (ln + 2 < sizeof(lit)) lit[ln++] = *c;
            continue;
        }
        if (c < f->b && c + 1 < f->b && c[1] == '%') {
            if (ln + 2 < sizeof(lit)) lit[ln++] = '%';
            c++;
            continue;
        }
        if (ln) {
            bputf(o, "%s\"%.*s\"", np ? (asArgs ? ", " : " + ") : "", (int)ln, lit);
            np++;
            ln = 0;
        }
        if (c >= f->b) break;
        /* a conversion */
        const char *d = c + 1;
        int prec = -1;
        if (d < f->b && *d == '.') {
            d++;
            prec = hintNumber(&d, f->b);
        }
        if (d >= f->b || ai >= na) return false;
        char cv = *d;
        XV x = args[ai++];
        if (cv == 'f' || cv == 'F' || cv == 'e' || cv == 'g' || cv == 'G') {
            if (cv == 'e') return false;
            asReal(&x);
            if (strcmp(x.t, "Real")) return false;
            if (cv == 'f' || cv == 'F' || prec >= 0) {
                char tmp[1300];
                snprintf(tmp, sizeof(tmp), "format_float(%s, %d)", x.s, prec < 0 ? 6 : prec);
                xset(&x, "Text", FS_P_ATOM, "%s", tmp);
            }
        } else if (cv == 'd' || cv == 'i' || cv == 'u') {
            if (strcmp(x.t, "Int") && x.t[0]) return false;
            if (!x.t[0]) snprintf(x.t, sizeof(x.t), "Int");
        } else if (cv == 's' || cv == 'A' || cv == 'O' || cv == 'b' || cv == 'c') {
        } else
            return false;
        if (prec >= 0 && cv != 'f' && cv != 'F' && cv != 'g') return false;
        if (!asArgs) {
            if (!x.t[0] || !asText(&x)) return false;
            paren(&x, FS_P_ADD + 1);
        }
        bputf(o, "%s%s", np ? (asArgs ? ", " : " + ") : "", x.s);
        np++;
        c = d;
    }
    if (ai != na) return false;
    if (!np) bput(o, "\"\"");
    *pieces = np;
    return o->ok;
}

/* `$"{name}: {n} ({x:F1})"`: pieces as `println`'s arguments or a Text sum */
static bool fmtInterp(NCx *cx, const char *a, const char *b, NBuf *o, bool asArgs, int *pieces) {
    int np = 0;
    const char *lit = a;
    for (const char *c = a; c <= b; c++) {
        if (c < b && *c != '{') continue;
        if (c < b && c + 1 < b && c[1] == '{') return false;
        if (c > lit) {
            bputf(o, "%s\"%.*s\"", np ? (asArgs ? ", " : " + ") : "", (int)(c - lit), lit);
            np++;
        }
        if (c >= b) break;
        const char *e = memchr(c, '}', (size_t)(b - c));
        if (!e) return false;
        const char *xa = c + 1, *xb = e, *col = NULL;
        int d = 0;
        for (const char *z = xa; z < xb; z++) {
            if (*z == '(' || *z == '[') d++;
            else if (*z == ')' || *z == ']') d--;
            else if (*z == ':' && d == 0) {
                col = z;
                break;
            }
        }
        XV x;
        if (!xText(cx, xa, col ? col : xb, &x)) return false;
        if (col) {
            /* `:F1`, `:0.0`, `:N2` */
            const char *s = col + 1;
            int prec = -1;
            if ((*s == 'F' || *s == 'f' || *s == 'N') && s + 1 < xb && isdigit((unsigned char)s[1])) prec = atoi(s + 1);
            else if (startsWith(s, xb, "0.")) {
                prec = 0;
                for (const char *z = s + 2; z < xb && *z == '0'; z++) prec++;
            } else
                return false;
            asReal(&x);
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "format_float(%s, %d)", x.s, prec);
            xset(&x, "Text", FS_P_ATOM, "%s", tmp);
        }
        if (!asArgs) {
            if (!x.t[0] || !asText(&x)) return false;
            paren(&x, FS_P_ADD + 1);
        }
        bputf(o, "%s%s", np ? (asArgs ? ", " : " + ") : "", x.s);
        np++;
        c = e;
        lit = e + 1;
    }
    if (!np) bput(o, "\"\"");
    *pieces = np;
    return o->ok;
}

static bool xApply(NCx *cx, const char *nm, XV *a, int na, XV *v);
static bool xAtom(NCx *cx, XV *v);
static bool xPost(NCx *cx, XV *v);

/* a module's function, not a variable's field: `List.map`, `String.concat` */
static bool isModFn(const char *s) {
    static const char *const mods[] = { "List.", "Seq.", "Array.", "String.", "Map.", "Set.", "Option.", "Double.",
                                        "Int32.", "Int64.", "Math.", "Console.", "Char.", "System.", "Dictionary.",
                                        NULL };
    for (int i = 0; mods[i]; i++)
        if (!strncmp(s, mods[i], strlen(mods[i]))) return true;
    return false;
}

/* names that apply to the atoms after them */
static bool isFnName(NCx *cx, const char *s) {
    static const char *const fns[] = { "printfn", "printf", "sprintf", "eprintfn", "failwith", "float", "int",
                                       "string", "not", "fst", "snd", "Some", "abs", "max", "min", "sqrt", "round",
                                       "ignore", "floor", "ceil", "truncate", "decimal", "double", "char", NULL };
    if (isModFn(s)) return true;
    for (int i = 0; fns[i]; i++)
        if (!strcmp(s, fns[i])) return true;
    return findProc(cx, s) != NULL;
}

/* the token at i starts an argument: a name, a literal, a bracket */
static bool argStart(int i) {
    if (i >= g_lim) return false;
    NTok *t = &g_t[i];
    if (t->k == FS_K_NUM || t->k == FS_K_STR || t->k == FS_K_FSTR || t->k == FS_K_CHR) return true;
    if (t->k == FS_K_ID) return !isKeyword(i) || tIs(i, "true") || tIs(i, "false");
    return tIs(i, "(") || tIs(i, "[") || tIs(i, "{");
}

/* `fun r -> body` from `from` (at `fun`) to `to` */
static bool xLambda(int from, int to, XV *v) {
    int ar = findTop(from + 1, to, "->");
    if (ar < 0 || ar + 1 >= to) return false;
    memset(v, 0, sizeof(*v));
    v->lam = true;
    v->pr = FS_P_ATOM;
    v->lamFrom = ar + 1;
    v->lamTo = to;
    int i = from + 1;
    if (tIs(i, "(") && closeOf(i) == ar - 1) {
        /* `fun (s, rs) ->` */
        int c = ar - 1;
        int cm = findTop(i + 1, c, ",");
        if (cm < 0 || cm != i + 2 || c != i + 4 || g_t[i + 1].k != FS_K_ID || g_t[i + 3].k != FS_K_ID) return false;
        tokText(i + 1, v->lp[0], sizeof(v->lp[0]));
        tokText(i + 3, v->lp[1], sizeof(v->lp[1]));
        v->nlp = 2;
        return true;
    }
    if (ar != i + 1 || g_t[i].k != FS_K_ID) return false;
    tokText(i, v->lp[0], sizeof(v->lp[0]));
    v->nlp = 1;
    return true;
}

/* a lambda's body with its parameter bound to the type ty */
static bool xLamBody(NCx *cx, const XV *f, const char *ty, const char *ty2, XV *out) {
    if (!f->lam) return false;
    addVs(cx, f->lp[0], ty, cx->line);
    if (f->nlp == 2) addVs(cx, f->lp[1], ty2 ? ty2 : "", cx->line);
    return xSub(cx, f->lamFrom, f->lamTo, out);
}

/* `if c then a elif d then b else e` as a value */
static bool xIfExpr(NCx *cx, XV *v) {
    int end = g_lim, i = g_p;
    char out[1300];
    NBuf o;
    binit(&o, out, sizeof(out));
    char ty[64] = "";
    for (bool first = true;; first = false) {
        int th = findTop(i + 1, end, "then");
        if (th < 0) return false;
        int ne = findTop(th + 1, end, "else"), nl = findTop(th + 1, end, "elif");
        int nx = ne < 0 ? nl : nl < 0 ? ne : (ne < nl ? ne : nl);
        if (nx < 0) return false;
        XV c, a;
        if (!xSub(cx, i + 1, th, &c) || !xSub(cx, th + 1, nx, &a)) return false;
        bputf(&o, "%sif %s { %s }", first ? "" : " else ", c.s, a.s);
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", a.t);
        if (tIs(nx, "elif")) {
            i = nx;
            continue;
        }
        if (tIs(nx + 1, "if")) {
            i = nx + 1;
            continue;
        }
        XV e;
        if (!xSub(cx, nx + 1, end, &e)) return false;
        bputf(&o, " else { %s }", e.s);
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", e.t);
        break;
    }
    g_p = end;
    cx->forms |= FS_F_BLOCK;
    return o.ok && xset(v, ty, FS_P_OR, "%s", out);
}

/* `{ Station = s; Day = d; Temp = v }` */
static bool xRecord(NCx *cx, int from, int to, XV *v) {
    char fs[16][32];
    int nfs = 0, starts[16], ends[16];
    int i = from;
    while (i < to) {
        int e = findTop(i, to, ";");
        if (e < 0) e = to;
        if (e > i) {
            if (nfs >= 16 || g_t[i].k != FS_K_ID || !tIs(i + 1, "=")) return false;
            tokText(i, fs[nfs], sizeof(fs[nfs]));
            starts[nfs] = i + 2;
            ends[nfs] = e;
            nfs++;
        }
        i = e + 1;
    }
    NTy *ty = tyWithFields(cx, fs, nfs);
    if (!ty) return false;
    char out[1300];
    NBuf o;
    binit(&o, out, sizeof(out));
    bputf(&o, "new %s {", ty->name);
    for (int k = 0; k < nfs; k++) {
        XV x;
        if (!xSub(cx, starts[k], ends[k], &x)) return false;
        if (!strcmp(fieldTy(ty, fs[k]), "Real")) asReal(&x);
        bputf(&o, "%s %s: %s", k ? "," : "", fs[k], x.s);
    }
    bput(&o, " }");
    cx->forms |= FS_F_TYPE;
    return o.ok && xset(v, ty->name, FS_P_ATOM, "%s", out);
}

/* a dotted name: a variable's fields and methods, `r.Temp`, `rs.Length`,
 * `s.Trim` before `()` */
static bool xDotted(NCx *cx, const char *a, const char *b, XV *v, char *method, size_t mn) {
    method[0] = '\0';
    const char *dot = memchr(a, '.', (size_t)(b - a));
    const char *e = dot ? dot : b;
    NVar *var = findV(cx, a, e);
    if (!xset(v, var ? var->ty : "", FS_P_ATOM, "%.*s", (int)(e - a), a)) return false;
    v->skeys = var && var->sortedKeys;
    NTy *rt = var ? findTy(cx, var->ty) : NULL;
    if (var && (var->kvMap[0] || (rt && rt->src[0]))) {
        /* a map's entry: `kv.Key` and `kv.Value` */
        if (!dot) return !var->kvMap[0];
        const char *m = dot + 1;
        const char *nd = memchr(m, '.', (size_t)(b - m));
        const char *me = nd ? nd : b;
        char key[96];
        if (var->kvMap[0]) snprintf(key, sizeof(key), "%s", var->kvKey);
        else snprintf(key, sizeof(key), "%s.key", var->name);
        if (spanIs(m, me, "Key")) {
            if (!xset(v, "Text", FS_P_ATOM, "%s", key)) return false;
            dot = nd;
        } else if (spanIs(m, me, "Value")) {
            if (var->kvMap[0] ? !xset(v, var->kvVt, FS_P_ATOM, "%s[%s]", var->kvMap, key)
                              : !xset(v, rt->srcVt, FS_P_ATOM, "%s[%s]", rt->src, key))
                return false;
            dot = nd;
        } else if (var->kvMap[0])
            return false;
        cx->forms |= FS_F_MAP;
    }
    while (dot) {
        const char *m = dot + 1;
        const char *nd = memchr(m, '.', (size_t)(b - m));
        const char *me = nd ? nd : b;
        char nm[48];
        if (me - m >= (long)sizeof(nm)) return false;
        snprintf(nm, sizeof(nm), "%.*s", (int)(me - m), m);
        NTy *ty = findTy(cx, v->t);
        const char *ft = ty ? fieldTy(ty, nm) : NULL;
        if (ft) {
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "%s.%s", v->s, nm);
            if (!xset(v, ft, FS_P_ATOM, "%s", tmp)) return false;
        } else if (!strcmp(nm, "Length") || !strcmp(nm, "Count")) {
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "length(%s)", v->s);
            if (!xset(v, "Int", FS_P_ATOM, "%s", tmp)) return false;
        } else if (!nd) {
            snprintf(method, mn, "%s", nm);
            return true;
        } else
            return false;
        dot = nd;
    }
    return true;
}

/* a method called on a value: `s.Trim()`, `line.Split(',')`, `d.ContainsKey(k)` */
static bool xMethod(NCx *cx, XV *recv, const char *m, XV *a, int na, XV *v) {
    char tmp[1300];
    cx->forms |= FS_F_METHOD;
    if (!strcmp(m, "Trim") && na == 0) return xset(v, "Text", FS_P_ATOM, "trim(%s)", recv->s);
    if ((!strcmp(m, "ToLower") || !strcmp(m, "ToLowerInvariant")) && na == 0)
        return xset(v, "Text", FS_P_ATOM, "lower(%s)", recv->s);
    if ((!strcmp(m, "ToUpper") || !strcmp(m, "ToUpperInvariant")) && na == 0)
        return xset(v, "Text", FS_P_ATOM, "upper(%s)", recv->s);
    if (!strcmp(m, "Split") && na == 1 && !strcmp(a[0].t, "Text"))
        return xset(v, "Text[]", FS_P_ATOM, "split(%s, %s)", recv->s, a[0].s);
    if (!strcmp(m, "ToString") && na == 0) {
        XV x = *recv;
        if (!asText(&x)) return false;
        *v = x;
        return true;
    }
    if (!strcmp(m, "Contains") && na == 1) {
        if (isMap(recv->t)) return xset(v, "Bool", FS_P_ATOM, "has(%s, %s)", recv->s, a[0].s);
        return xset(v, "Bool", FS_P_ATOM, "contains(%s, %s)", recv->s, a[0].s);
    }
    if (!strcmp(m, "ContainsKey") && na == 1) return xset(v, "Bool", FS_P_ATOM, "has(%s, %s)", recv->s, a[0].s);
    if (!strcmp(m, "StartsWith") && na == 1) return xset(v, "Bool", FS_P_ATOM, "starts_with(%s, %s)", recv->s, a[0].s);
    if (!strcmp(m, "EndsWith") && na == 1) return xset(v, "Bool", FS_P_ATOM, "ends_with(%s, %s)", recv->s, a[0].s);
    if (!strcmp(m, "Replace") && na == 2)
        return xset(v, "Text", FS_P_ATOM, "replace(%s, %s, %s)", recv->s, a[0].s, a[1].s);
    if (!strcmp(m, "IndexOf") && na == 1) return xset(v, "Int", FS_P_ATOM, "index_of(%s, %s)", recv->s, a[0].s);
    if (!strcmp(m, "Substring") && (na == 1 || na == 2)) {
        if (na == 1) return xset(v, "Text", FS_P_ATOM, "%s[%s..length(%s)]", recv->s, a[0].s, recv->s);
        paren(&a[1], FS_P_ADD + 1);
        snprintf(tmp, sizeof(tmp), "%s[%s..%s + %s]", recv->s, a[0].s, a[0].s, a[1].s);
        return xset(v, "Text", FS_P_ATOM, "%s", tmp);
    }
    return false;
}

/* the arguments after a function's name: atoms with their fields, until an
 * operator or a keyword */
static int xAppArgs(NCx *cx, XV *a, int max) {
    int n = 0;
    while (argStart(g_p) && n < max) {
        /* `(fun r -> ...)` */
        if (tIs(g_p, "(") && tIs(g_p + 1, "fun")) {
            int c = closeOf(g_p);
            if (c < 0 || !xLambda(g_p + 1, c, &a[n])) return -1;
            g_p = c + 1;
            n++;
            continue;
        }
        if (!xPost(cx, &a[n])) return -1;
        n++;
    }
    return n;
}

static bool renameWord(char *s, size_t n, const char *from, const char *to);

/* `dict [ "tea", 2.50; "cake", 3.00 ]`, `Map.ofList [ ("a", 1); ... ]`: a map literal */
static bool xDictLit(NCx *cx, XV *v) {
    int lb = g_p + 1, c = closeOf(lb);
    if (c < 0) return false;
    int from = lb + 1, to = c;
    if (tIs(from, "|") && tIs(to - 1, "|")) {
        from++;
        to--;
    }
    XV *ks = (XV *)calloc(48, sizeof(XV)), *vs = (XV *)calloc(48, sizeof(XV));
    bool ok = ks && vs;
    int n = 0;
    char vt[64] = "";
    for (int i = from; ok && i < to;) {
        int e = findTop(i, to, ";");
        if (e < 0) e = to;
        if (e > i) {
            int ia = i, ib = e;
            if (tIs(ia, "(") && closeOf(ia) == ib - 1) {
                ia++;
                ib--;
            }
            int cm = findTop(ia, ib, ",");
            if (cm < 0 || n >= 48 || !xSub(cx, ia, cm, &ks[n]) || strcmp(ks[n].t, "Text") || !xSub(cx, cm + 1, ib, &vs[n]) ||
                !vs[n].t[0])
                ok = false;
            else {
                if (!vt[0] || (!strcmp(vt, "Int") && !strcmp(vs[n].t, "Real"))) snprintf(vt, sizeof(vt), "%s", vs[n].t);
                n++;
            }
        }
        i = e + 1;
    }
    char out[1300];
    NBuf o;
    binit(&o, out, sizeof(out));
    bput(&o, "{");
    for (int k = 0; ok && k < n; k++) {
        if (!strcmp(vt, "Real")) asReal(&vs[k]);
        if (strcmp(vs[k].t, vt)) ok = false;
        bputf(&o, "%s%s: %s", k ? ", " : "", ks[k].s, vs[k].s);
    }
    bput(&o, "}");
    free(ks);
    free(vs);
    if (!ok || !o.ok || !n) return false;
    g_p = c + 1;
    cx->forms |= FS_F_MAP;
    char mt[80];
    snprintf(mt, sizeof(mt), "Map[Text, %s]", vt);
    return xset(v, mt, FS_P_ATOM, "%s", out);
}

/* `(match d.TryGetValue(k) with | true, n -> n | _ -> 0)`: `if has(d, k) { d[k] } else { 0 }` */
static bool xMatchValue(NCx *cx, int from, int to, XV *v) {
    int w = findTop(from, to, "with");
    if (w < 0 || g_t[from].k != FS_K_ID || !endsWith(g_t[from].a, g_t[from].b, ".TryGetValue") || !tIs(from + 1, "(") ||
        closeOf(from + 1) != w - 1)
        return false;
    NVar *mv = findV(cx, g_t[from].a, g_t[from].b - 12);
    if (!mv || !isMap(mv->ty)) return false;
    char vt[64], mn[48];
    valOf(mv->ty, vt, sizeof(vt));
    snprintf(mn, sizeof(mn), "%s", mv->name);
    XV k;
    if (!xSub(cx, from + 2, w - 1, &k) || strcmp(k.t, "Text")) return false;
    int i = w + 1;
    if (tIs(i, "|")) i++;
    int bar = findTop(i, to, "|");
    if (bar < 0) return false;
    int a1 = findTop(i, bar, "->"), a2 = findTop(bar + 1, to, "->");
    if (a1 != i + 3 || !tIs(i, "true") || !tIs(i + 1, ",") || g_t[i + 2].k != FS_K_ID || a2 < 0) return false;
    bool wild = (a2 == bar + 2 && tIs(bar + 1, "_")) || (a2 == bar + 4 && tIs(bar + 1, "false") && tIs(bar + 2, ","));
    if (!wild) return false;
    char nm[48], got[200];
    tokText(i + 2, nm, sizeof(nm));
    snprintf(got, sizeof(got), "%s[%s]", mn, k.s);
    addVs(cx, nm, vt, cx->line);
    XV e1, e2;
    if (!xSub(cx, a1 + 1, bar, &e1) || !xSub(cx, a2 + 1, to, &e2)) return false;
    if (!renameWord(e1.s, sizeof(e1.s), nm, got)) return false;
    if (!strcmp(e1.t, "Real") || !strcmp(e2.t, "Real")) {
        asReal(&e1);
        asReal(&e2);
    }
    cx->forms |= FS_F_MATCH | FS_F_MAP;
    return xset(v, e1.t, FS_P_OR, "if has(%s, %s) { %s } else { %s }", mn, k.s, e1.s, e2.s);
}

static bool xApp(NCx *cx, XV *v) {
    if ((at("dict") || at("readOnlyDict") || at("Map") || at("Map.ofList") || at("Map.ofSeq") || at("Map.ofArray")) &&
        tIs(g_p + 1, "["))
        return xDictLit(cx, v);
    if (at("sprintf") && g_p + 1 < g_lim && g_t[g_p + 1].k == FS_K_STR) {
        /* `sprintf "%s x%d" a n`: a text */
        NTok *f = &g_t[g_p + 1];
        g_p += 2;
        XV *a = (XV *)calloc(12, sizeof(XV));
        if (!a) return false;
        int na = xAppArgs(cx, a, 12);
        char out[1300];
        NBuf o;
        binit(&o, out, sizeof(out));
        int np = 0;
        bool ok = na >= 0 && fmtPrintf(f, a, na, false, &o, &np);
        free(a);
        if (!ok) return false;
        cx->forms |= FS_F_FMT;
        return xset(v, "Text", np > 1 ? FS_P_ADD : FS_P_ATOM, "%s", out);
    }
    if (g_p < g_lim && g_t[g_p].k == FS_K_ID && !isKeyword(g_p)) {
        char nm[64];
        tokText(g_p, nm, sizeof(nm));
        bool adj = g_p + 1 < g_lim && tIs(g_p + 1, "(") && g_t[g_p].b == g_t[g_p + 1].a;
        if (isFnName(cx, nm) && !adj && argStart(g_p + 1)) {
            g_p++;
            XV *a = (XV *)calloc(8, sizeof(XV));
            if (!a) return false;
            int na = xAppArgs(cx, a, 8);
            bool ok = na > 0 && xApply(cx, nm, a, na, v);
            free(a);
            return ok;
        }
        if (isFnName(cx, nm) && !adj && !argStart(g_p + 1) && (!strcmp(nm, "fst") || !strcmp(nm, "snd") ||
                                                              findProc(cx, nm) || isModFn(nm))) {
            /* a function passed along: `List.sortBy fst`, `List.choose parse` */
            g_p++;
            if (!xset(v, "", FS_P_ATOM, "%s", nm)) return false;
            v->fref = true;
            return true;
        }
    }
    return xPost(cx, v);
}

static bool xUn(NCx *cx, XV *v) {
    if (pscalStackLow()) return false;
    if (at("-")) {
        g_p++;
        XV x;
        if (!xUn(cx, &x)) return false;
        paren(&x, FS_P_UN);
        return xset(v, x.t, FS_P_UN, "-%s", x.s);
    }
    if (at("not")) {
        g_p++;
        XV x;
        if (!xUn(cx, &x)) return false;
        paren(&x, FS_P_UN);
        cx->forms |= FS_F_OP;
        return xset(v, "Bool", FS_P_UN, "!%s", x.s);
    }
    return xApp(cx, v);
}

static bool xMul(NCx *cx, XV *v) {
    if (!xUn(cx, v)) return false;
    for (;;) {
        const char *op = at("*") ? "*" : at("/") ? "/" : at("%") ? "%" : NULL;
        if (!op) return true;
        g_p++;
        XV r;
        if (!xUn(cx, &r)) return false;
        paren(v, FS_P_MUL);
        paren(&r, FS_P_MUL + 1);
        bool ints = !strcmp(v->t, "Int") && !strcmp(r.t, "Int");
        const char *t = !strcmp(v->t, "Real") || !strcmp(r.t, "Real") ? "Real" : "Int";
        if (!strcmp(op, "/") && ints) op = "div";
        else if (!strcmp(op, "/") && (!v->t[0] || !r.t[0])) t = "";
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, op, r.s);
        if (!xset(v, t, FS_P_MUL, "%s", tmp)) return false;
    }
}

static bool xAdd(NCx *cx, XV *v) {
    if (!xMul(cx, v)) return false;
    for (;;) {
        const char *op = at("+") ? "+" : at("-") ? "-" : at("^") ? "^" : NULL;
        if (!op) return true;
        g_p++;
        XV r;
        if (!xMul(cx, &r)) return false;
        if (!strcmp(op, "^")) {
            op = "+";
            cx->forms |= FS_F_OP;
        }
        paren(v, FS_P_ADD);
        paren(&r, FS_P_ADD + 1);
        const char *t = !strcmp(v->t, "Text") || !strcmp(r.t, "Text") ? "Text"
                        : !strcmp(v->t, "Real") || !strcmp(r.t, "Real") ? "Real"
                        : v->t[0] ? v->t : r.t;
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, op, r.s);
        if (!xset(v, t, FS_P_ADD, "%s", tmp)) return false;
    }
}

/* `x :: xs` and `xs @ ys` */
static bool xCons(NCx *cx, XV *v) {
    if (!xAdd(cx, v)) return false;
    for (;;) {
        bool cons = at("::");
        if (!cons && !at("@")) return true;
        g_p++;
        XV r;
        if (!xAdd(cx, &r)) return false;
        char tmp[1300];
        if (cons) {
            snprintf(tmp, sizeof(tmp), "[%s] + %s", v->s, r.s);
            char lt[64];
            snprintf(lt, sizeof(lt), "%s", r.t[0] ? r.t : "");
            if (!lt[0] && v->t[0]) snprintf(lt, sizeof(lt), "%s[]", v->t);
            if (!xset(v, lt, FS_P_ADD, "%s", tmp)) return false;
        } else {
            paren(&r, FS_P_ADD + 1);
            snprintf(tmp, sizeof(tmp), "%s + %s", v->s, r.s);
            if (!xset(v, v->t[0] ? v->t : r.t, FS_P_ADD, "%s", tmp)) return false;
        }
        cx->forms |= FS_F_LIST;
    }
}

static bool xCmp(NCx *cx, XV *v) {
    if (!xCons(cx, v)) return false;
    static const char *const ops[][2] = { { "=", "==" }, { "<>", "!=" }, { "<=", "<=" },
                                          { ">=", ">=" }, { "<", "<" },   { ">", ">" } };
    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        if (!at(ops[i][0])) continue;
        g_p++;
        XV r;
        if (!xCons(cx, &r)) return false;
        if (!strcmp(v->t, "Real")) asReal(&r);
        if (!strcmp(r.t, "Real")) asReal(v);
        paren(v, FS_P_CMP + 1);
        paren(&r, FS_P_CMP + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, ops[i][1], r.s);
        return xset(v, "Bool", FS_P_CMP, "%s", tmp);
    }
    return true;
}

static bool xAnd(NCx *cx, XV *v) {
    if (!xCmp(cx, v)) return false;
    while (at("&&")) {
        g_p++;
        XV r;
        if (!xCmp(cx, &r)) return false;
        paren(v, FS_P_AND);
        paren(&r, FS_P_AND);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s && %s", v->s, r.s);
        if (!xset(v, "Bool", FS_P_AND, "%s", tmp)) return false;
    }
    return true;
}

static bool xOr(NCx *cx, XV *v) {
    if (!xAnd(cx, v)) return false;
    while (at("||")) {
        g_p++;
        XV r;
        if (!xAnd(cx, &r)) return false;
        paren(v, FS_P_OR);
        paren(&r, FS_P_OR);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s || %s", v->s, r.s);
        if (!xset(v, "Bool", FS_P_OR, "%s", tmp)) return false;
    }
    return true;
}

/* `x |> f a` is `f a x` */
static bool xE(NCx *cx, XV *v) {
    if (pscalStackLow()) return false;
    if (at("if")) return xIfExpr(cx, v);
    if (!xOr(cx, v)) return false;
    while (at("|>")) {
        g_p++;
        if ((at("printfn") || at("printf")) && g_p + 1 < g_lim && g_t[g_p + 1].k == FS_K_STR) {
            /* `... |> printfn "by spent: %s"`: the print, as a statement */
            bool nl = at("printfn");
            NTok *f = &g_t[g_p + 1];
            g_p += 2;
            XV *a = (XV *)calloc(12, sizeof(XV));
            if (!a) return false;
            int na = xAppArgs(cx, a, 11);
            char out[1300];
            NBuf o;
            binit(&o, out, sizeof(out));
            int np = 0;
            bool ok = false;
            if (na >= 0) {
                a[na++] = *v;
                ok = fmtPrintf(f, a, na, true, &o, &np);
            }
            free(a);
            if (!ok || !xset(v, "Stmt", FS_P_ATOM, "fx { %s(%s); }", nl ? "println" : "print", out)) return false;
            cx->forms |= FS_F_PRINT | FS_F_PIPE;
            continue;
        }
        if (g_p >= g_lim || g_t[g_p].k != FS_K_ID || isKeyword(g_p)) return false;
        char nm[64];
        tokText(g_p, nm, sizeof(nm));
        g_p++;
        XV *a = (XV *)calloc(9, sizeof(XV));
        if (!a) return false;
        int na = xAppArgs(cx, a, 8);
        if (na < 0) {
            free(a);
            return false;
        }
        a[na++] = *v;
        cx->forms |= FS_F_PIPE;
        bool ok = xApply(cx, nm, a, na, v);
        free(a);
        if (!ok) return false;
    }
    return true;
}

/* ---- atoms, calls and the list functions ---- */

static void capFirst(const char *s, char *o, size_t n) {
    snprintf(o, n, "%s", s);
    if (o[0]) o[0] = (char)toupper((unsigned char)o[0]);
}

/* a name for a list or map a step builds: from the declaration's name or the
 * receiver's, with a suffix (`rsTemps`, `readingsByStation`) */
static void buildName(NCx *cx, const XV *recv, const char *suffix, char *o, size_t n) {
    const char *base = cx->mapName[0] ? cx->mapName : wordOnly(recv->s) ? recv->s : "items";
    /* `let names = xs |> List.map (fun i -> i.Name) |> ...`: not `namesNames` */
    if (cx->mapName[0] && !strcasecmp(cx->mapName, suffix)) base = wordOnly(recv->s) ? recv->s : "items";
    char cs[48], nm[96];
    capFirst(suffix, cs, sizeof(cs));
    snprintf(nm, sizeof(nm), "%s%s", base, cs);
    if (strlen(nm) >= 40) snprintf(nm, sizeof(nm), "items%s", cs);
    freshName(cx, nm, o, n);
    snprintf(cx->built, sizeof(cx->built), "%s", o);
}

static bool preAdd(NCx *cx, const char *fmt, ...) {
    char tmp[1300];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    size_t u = strlen(cx->pre);
    if (r < 0 || u + (size_t)r + 2 >= sizeof(cx->pre)) return false;
    snprintf(cx->pre + u, sizeof(cx->pre) - u, "%s ", tmp);
    return true;
}

/* a lambda's body for an element of type et (and a second parameter of type
 * et2): its text, and the statements it needs before it, kept apart from the
 * line's own */
static bool lamBody(NCx *cx, const XV *f, const char *et, const char *et2, XV *body, char *pre, size_t pn) {
    char saved[1200];
    snprintf(saved, sizeof(saved), "%s", cx->pre);
    cx->pre[0] = '\0';
    bool ok = xLamBody(cx, f, et, et2, body);
    snprintf(pre, pn, "%s", cx->pre);
    snprintf(cx->pre, sizeof(cx->pre), "%s", saved);
    return ok;
}

/* a function passed by name, `parse` or `fst`, as a lambda's body would read */
static bool frefBody(NCx *cx, const XV *f, const char *param, XV *body) {
    NProc *p = findProc(cx, f->s);
    if (!p || p->np != 1) return false;
    if (!xset(body, p->opt ? p->optTy : p->ret, FS_P_ATOM, "%s(%s)", p->name, param)) return false;
    body->opt = p->opt;
    return true;
}

static int xStmtRange(NCx *cx, int from, int to, NBuf *o, char *why, size_t wn);
static int xStmts(NCx *cx, int from, int to, NBuf *o);

/* `List.choose (fun l -> match parse l with Some r -> Some r | None -> ...; None) xs` */
static bool xChoose(NCx *cx, XV *f, XV *xs, XV *v) {
    char et[64];
    if (!isList(xs->t)) return false;
    elemOf(xs->t, et, sizeof(et));
    char p[32];
    snprintf(p, sizeof(p), "%s", f->lam ? f->lp[0] : "x");
    char inner[1300];
    NBuf in;
    binit(&in, inner, sizeof(inner));
    char vt[64] = "";
    char name[48];
    buildName(cx, xs, "chosen", name, sizeof(name));
    if (f->fref || (f->lam && !tIs(f->lamFrom, "match") && !tIs(f->lamFrom, "if"))) {
        /* the body is an option itself: `parse l` */
        XV b;
        char bp[1200] = "";
        if (f->fref) {
            if (!frefBody(cx, f, p, &b)) return false;
        } else if (!lamBody(cx, f, et, NULL, &b, bp, sizeof(bp)))
            return false;
        if (!b.opt) return false;
        char r[48], ok[64];
        freshName(cx, "found", r, sizeof(r));
        snprintf(ok, sizeof(ok), "%sOk", r);
        snprintf(vt, sizeof(vt), "%s", b.t);
        bputf(&in, "%slet (%s, %s) = %s; if %s { %s = %s + [%s]; }", bp, r, ok, b.s, ok, name, name, r);
    } else if (f->lam && tIs(f->lamFrom, "match")) {
        addVs(cx, f->lp[0], et, cx->line);
        int w = findTop(f->lamFrom + 1, f->lamTo, "with");
        if (w < 0) return false;
        XV s;
        char sp[1200] = "";
        {
            char saved[1200];
            snprintf(saved, sizeof(saved), "%s", cx->pre);
            cx->pre[0] = '\0';
            bool ok = xSub(cx, f->lamFrom + 1, w, &s);
            snprintf(sp, sizeof(sp), "%s", cx->pre);
            snprintf(cx->pre, sizeof(cx->pre), "%s", saved);
            if (!ok || !s.opt) return false;
        }
        int i = w + 1;
        if (tIs(i, "|")) i++;
        char r[48] = "", ok[64] = "";
        char someBody[1300] = "", noneBody[1300] = "";
        bool haveSome = false, haveNone = false;
        while (i < f->lamTo) {
            int e = findTop(i, f->lamTo, "|");
            if (e < 0) e = f->lamTo;
            int ar = findTop(i, e, "->");
            if (ar < 0) return false;
            if (tIs(i, "Some") && ar == i + 2 && g_t[i + 1].k == FS_K_ID) {
                tokText(i + 1, r, sizeof(r));
                snprintf(ok, sizeof(ok), "%sOk", r);
                addVs(cx, r, s.t, cx->line);
                /* `Some r` again, or `Some x` of another value */
                if (!tIs(ar + 1, "Some")) return false;
                XV x;
                if (!xSub(cx, ar + 2, e, &x)) return false;
                snprintf(vt, sizeof(vt), "%s", x.t);
                snprintf(someBody, sizeof(someBody), "%s = %s + [%s];", name, name, x.s);
                haveSome = true;
            } else if ((tIs(i, "None") || tIs(i, "_")) && ar == i + 1) {
                /* statements, then `None` */
                int last = findTopLast(ar + 1, e, ";");
                int ve = last < 0 ? ar + 1 : last + 1;
                if (!(tIs(ve, "None") && ve + 1 == e)) return false;
                NBuf nb;
                binit(&nb, noneBody, sizeof(noneBody));
                int k = ar + 1;
                while (last >= 0 && k < last) {
                    int se = findTop(k, last, ";");
                    if (se < 0) se = last;
                    char st[600];
                    NBuf sb;
                    binit(&sb, st, sizeof(st));
                    char why[120];
                    if (xStmtRange(cx, k, se, &sb, why, sizeof(why)) != FS_R_OK) return false;
                    bputf(&nb, "%s%s", nb.u ? " " : "", st);
                    k = se + 1;
                }
                if (!nb.ok) return false;
                haveNone = true;
            } else
                return false;
            i = e + 1;
        }
        if (!haveSome || !r[0]) return false;
        bputf(&in, "%slet (%s, %s) = %s; if %s { %s }", sp, r, ok, s.s, ok, someBody);
        if (haveNone && noneBody[0]) bputf(&in, " else { %s }", noneBody);
    } else if (f->lam && tIs(f->lamFrom, "if")) {
        /* `if c then Some x else None` */
        addVs(cx, f->lp[0], et, cx->line);
        int th = findTop(f->lamFrom + 1, f->lamTo, "then"), el = findTop(f->lamFrom + 1, f->lamTo, "else");
        if (th < 0 || el < 0 || !tIs(th + 1, "Some") || !(tIs(el + 1, "None") && el + 2 == f->lamTo)) return false;
        XV c, x;
        if (!xSub(cx, f->lamFrom + 1, th, &c) || !xSub(cx, th + 2, el, &x)) return false;
        snprintf(vt, sizeof(vt), "%s", x.t);
        bputf(&in, "if %s { %s = %s + [%s]; }", c.s, name, name, x.s);
    } else
        return false;
    if (!vt[0] || !in.ok) return false;
    char lt[64];
    snprintf(lt, sizeof(lt), "%s[]", vt);
    if (!preAdd(cx, "let %s: %s = []; loop %s in %s { %s }", name, lt, p, xs->s, inner)) return false;
    addVs(cx, name, lt, scopeEnd(cx, cx->line));
    cx->forms |= FS_F_PIPE | FS_F_OPTION;
    return xset(v, lt, FS_P_ATOM, "%s", name);
}

/* a sort's keys, `(fun r -> (-r.Score, r.Name))`: each a field, highest
 * first when negated; with a map of lists, `(fun (k, rs) -> (-(rs |>
 * List.averageBy ...), k))`, its key or one value worked out of the list */
typedef struct {
    int from, to;
    bool desc;
} NComp;

static int sortComps(const XV *f, NComp *c, int max) {
    int a = f->lamFrom, b = f->lamTo;
    if (tIs(a, "(") && closeOf(a) == b - 1 && findTop(a + 1, b - 1, ",") >= 0) {
        a++;
        b--;
    }
    int n = 0, i = a;
    while (i < b) {
        int e = findTop(i, b, ",");
        if (e < 0) e = b;
        if (n >= max || e <= i) return -1;
        c[n].desc = false;
        c[n].from = i;
        c[n].to = e;
        if (tIs(i, "-")) {
            c[n].desc = true;
            c[n].from = i + 1;
        }
        n++;
        i = e + 1;
    }
    return n;
}

/* `d |> Seq.sortBy (fun kv -> (-kv.Value.F, kv.Key))`: by its keys alone, its
 * keys in order; else a row for each key, with the value sorted by */
static bool xSortEntries(NCx *cx, XV *f, XV *xs, NComp *c, int nc, bool descAll, XV *v) {
    char vt[64], kk[64];
    valOf(xs->t, vt, sizeof(vt));
    snprintf(kk, sizeof(kk), "%s.Key", f->lp[0]);
    int valComp = -1;
    for (int k = 0; k < nc; k++) {
        int a = c[k].from, b = c[k].to;
        if (tIs(a, "(") && closeOf(a) == b - 1) {
            a++;
            b--;
        }
        if (b == a + 1 && tIs(a, kk)) {
            c[k].from = a;
            c[k].to = b;
            continue;
        }
        if (valComp >= 0) return false;
        valComp = k;
    }
    cx->forms |= FS_F_MAP | FS_F_SORT;
    if (valComp < 0) {
        if (descAll || nc != 1 || c[0].desc) return false;
        *v = *xs;
        v->skeys = true;
        return true;
    }
    char base[48], tyName[64], rows[48], key[48];
    snprintf(base, sizeof(base), "%s", wordOnly(xs->s) ? xs->s : cx->mapName[0] ? cx->mapName : "items");
    capFirst(base, tyName, sizeof(tyName));
    strncat(tyName, "Row", sizeof(tyName) - strlen(tyName) - 1);
    if (findTy(cx, tyName) || cx->nty >= 16 || strlen(xs->s) >= 48 || strlen(vt) >= 48) return false;
    char rb[64];
    snprintf(rb, sizeof(rb), "%sRows", base);
    freshName(cx, rb, rows, sizeof(rows));
    freshName(cx, "key", key, sizeof(key));
    NVar *kv = addVs(cx, f->lp[0], "", cx->line);
    if (!kv) return false;
    snprintf(kv->kvMap, sizeof(kv->kvMap), "%s", xs->s);
    snprintf(kv->kvKey, sizeof(kv->kvKey), "%s", key);
    snprintf(kv->kvVt, sizeof(kv->kvVt), "%s", vt);
    char saved[1200], aggPre[1200];
    snprintf(saved, sizeof(saved), "%s", cx->pre);
    cx->pre[0] = '\0';
    XV x;
    bool ok = xSub(cx, c[valComp].from, c[valComp].to, &x);
    snprintf(aggPre, sizeof(aggPre), "%s", cx->pre);
    snprintf(cx->pre, sizeof(cx->pre), "%s", saved);
    kv->kvMap[0] = '\0';
    if (!ok || (strcmp(x.t, "Real") && strcmp(x.t, "Int"))) {
        cx->forms |= FS_F_SORTKEY;
        return false;
    }
    /* the field is named for what it holds: `Spent` for `kv.Value.Spent` */
    char field[32] = "value";
    const char *ld = strrchr(x.s, '.');
    if (ld && wordOnly(ld + 1) && strlen(ld + 1) < sizeof(field) && strcmp(ld + 1, "key")) snprintf(field, sizeof(field), "%s", ld + 1);
    NTy *ty = &cx->ty[cx->nty++];
    memset(ty, 0, sizeof(*ty));
    snprintf(ty->name, sizeof(ty->name), "%s", tyName);
    ty->pair = true;
    snprintf(ty->src, sizeof(ty->src), "%s", xs->s);
    snprintf(ty->srcVt, sizeof(ty->srcVt), "%s", vt);
    snprintf(ty->fn[0], sizeof(ty->fn[0]), "key");
    snprintf(ty->ft[0], sizeof(ty->ft[0]), "Text");
    snprintf(ty->fn[1], sizeof(ty->fn[1]), "%s", field);
    snprintf(ty->ft[1], sizeof(ty->ft[1]), "%s", x.t);
    ty->nf = 2;
    char sorts[1300];
    snprintf(sorts, sizeof(sorts), "%s", rows);
    for (int k = nc - 1; k >= 0; k--) {
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", (c[k].desc != descAll) ? "sorted_by_desc" : "sorted_by", sorts,
                 k == valComp ? field : "key");
        snprintf(sorts, sizeof(sorts), "%s", tmp);
    }
    if (!preAdd(cx,
                "type %s { key: Text; %s: %s; } let %s: %s[] = []; loop %s in keys(%s) { %s%s = %s + [new %s { key: %s, "
                "%s: %s }]; } %s = %s;",
                tyName, field, x.t, rows, tyName, key, xs->s, aggPre, rows, rows, tyName, key, field, x.s, rows, sorts))
        return false;
    char lt[80];
    snprintf(lt, sizeof(lt), "%s[]", tyName);
    addVs(cx, rows, lt, scopeEnd(cx, cx->line));
    snprintf(cx->built, sizeof(cx->built), "%s", rows);
    cx->forms |= FS_F_SORTKEY;
    return xset(v, lt, FS_P_ATOM, "%s", rows);
}

static bool xSortBy(NCx *cx, XV *f, XV *xs, bool descAll, XV *v) {
    if (f->fref) {
        /* `List.sortBy fst` on a map: its keys in order */
        if (isMap(xs->t) && !strcmp(f->s, "fst") && !descAll) {
            *v = *xs;
            v->skeys = true;
            cx->forms |= FS_F_SORT;
            return true;
        }
        return false;
    }
    if (!f->lam) return false;
    NComp c[4];
    int nc = sortComps(f, c, 4);
    if (nc <= 0) return false;
    if (isList(xs->t)) {
        /* records, by their fields */
        char et[64];
        elemOf(xs->t, et, sizeof(et));
        NTy *ty = findTy(cx, et);
        if (!ty || f->nlp != 1) return false;
        char out[1300];
        snprintf(out, sizeof(out), "%s", xs->s);
        for (int k = nc - 1; k >= 0; k--) {
            int a = c[k].from, b = c[k].to;
            bool par = tIs(a, "(") && closeOf(a) == b - 1;
            if (par) {
                a++;
                b--;
            }
            char nm[64];
            tokText(a, nm, sizeof(nm));
            size_t pl = strlen(f->lp[0]);
            if (b != a + 1 || g_t[a].k != FS_K_ID || strncmp(nm, f->lp[0], pl) || nm[pl] != '.' ||
                !fieldTy(ty, nm + pl + 1)) {
                cx->forms |= FS_F_SORTKEY;
                return false;
            }
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", (c[k].desc != descAll) ? "sorted_by_desc" : "sorted_by", out,
                     nm + pl + 1);
            snprintf(out, sizeof(out), "%s", tmp);
        }
        cx->forms |= FS_F_SORT;
        return xset(v, xs->t, FS_P_ATOM, "%s", out);
    }
    if (isMap(xs->t) && f->nlp == 1) return xSortEntries(cx, f, xs, c, nc, descAll, v);
    if (!isMap(xs->t) || f->nlp != 2) return false;
    /* a map of lists: a row for each key, with the value worked out of its list */
    char vt[64];
    valOf(xs->t, vt, sizeof(vt));
    const char *kp = f->lp[0], *vp = f->lp[1];
    int valComp = -1;
    for (int k = 0; k < nc; k++) {
        int a = c[k].from, b = c[k].to;
        if (b == a + 1 && tIs(a, kp)) continue;
        if (valComp >= 0) return false;
        valComp = k;
    }
    char base[48], tyName[64], rows[48];
    snprintf(base, sizeof(base), "%s", cx->mapName[0] ? cx->mapName : wordOnly(xs->s) ? xs->s : "items");
    capFirst(base, tyName, sizeof(tyName));
    strncat(tyName, "Row", sizeof(tyName) - strlen(tyName) - 1);
    if (findTy(cx, tyName) || cx->nty >= 16) return false;
    char rb[64];
    snprintf(rb, sizeof(rb), "%sRows", base);
    freshName(cx, rb, rows, sizeof(rows));
    char agg[1300] = "", aggPre[1200] = "", field[16] = "v", ft[64] = "";
    if (valComp >= 0) {
        addVs(cx, kp, "Text", cx->line);
        addVs(cx, vp, vt, cx->line);
        char saved[1200];
        snprintf(saved, sizeof(saved), "%s", cx->pre);
        cx->pre[0] = '\0';
        cx->agg[0] = '\0';
        XV x;
        int a = c[valComp].from, b = c[valComp].to;
        bool ok = xSub(cx, a, b, &x);
        snprintf(aggPre, sizeof(aggPre), "%s", cx->pre);
        snprintf(cx->pre, sizeof(cx->pre), "%s", saved);
        if (!ok || (strcmp(x.t, "Real") && strcmp(x.t, "Int"))) {
            cx->forms |= FS_F_SORTKEY;
            return false;
        }
        snprintf(agg, sizeof(agg), "%s", x.s);
        snprintf(ft, sizeof(ft), "%s", x.t);
        if (cx->agg[0]) snprintf(field, sizeof(field), "%s", cx->agg);
    }
    NTy *ty = &cx->ty[cx->nty++];
    memset(ty, 0, sizeof(*ty));
    snprintf(ty->name, sizeof(ty->name), "%s", tyName);
    ty->pair = true;
    snprintf(ty->fn[0], sizeof(ty->fn[0]), "key");
    snprintf(ty->ft[0], sizeof(ty->ft[0]), "Text");
    ty->nf = 1;
    if (valComp >= 0) {
        snprintf(ty->fn[1], sizeof(ty->fn[1]), "%s", field);
        snprintf(ty->ft[1], sizeof(ty->ft[1]), "%s", ft);
        ty->nf = 2;
    }
    char sorts[1300];
    snprintf(sorts, sizeof(sorts), "%s", rows);
    for (int k = nc - 1; k >= 0; k--) {
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", (c[k].desc != descAll) ? "sorted_by_desc" : "sorted_by", sorts,
                 k == valComp ? field : "key");
        snprintf(sorts, sizeof(sorts), "%s", tmp);
    }
    bool ok;
    if (valComp >= 0)
        ok = preAdd(cx,
                    "type %s { key: Text; %s: %s; } let %s: %s[] = []; loop %s in keys(%s) { let %s: %s = %s[%s]; %s%s = "
                    "%s + [new %s { key: %s, %s: %s }]; } %s = %s;",
                    tyName, field, ft, rows, tyName, kp, xs->s, vp, vt, xs->s, kp, aggPre, rows, rows, tyName, kp,
                    field, agg, rows, sorts);
    else
        ok = preAdd(cx, "type %s { key: Text; } let %s: %s[] = []; loop %s in keys(%s) { %s = %s + [new %s { key: %s }]; } %s = %s;",
                    tyName, rows, tyName, kp, xs->s, rows, rows, tyName, kp, rows, sorts);
    if (!ok) return false;
    char lt[80];
    snprintf(lt, sizeof(lt), "%s[]", tyName);
    addVs(cx, rows, lt, scopeEnd(cx, cx->line));
    snprintf(cx->built, sizeof(cx->built), "%s", rows);
    cx->forms |= FS_F_SORTKEY | FS_F_SORT;
    return xset(v, lt, FS_P_ATOM, "%s", rows);
}

/* `List.f a xs`, `Seq.f`, `Array.f`: the last argument is the list */
static bool xListFn(NCx *cx, const char *fn, XV *a, int na, XV *v) {
    XV *xs = &a[na - 1];
    char et[64] = "";
    if (isList(xs->t)) elemOf(xs->t, et, sizeof(et));
    cx->forms |= FS_F_PIPE;
    if (na == 1) {
        if (!strcmp(fn, "length")) return xset(v, "Int", FS_P_ATOM, "length(%s)", xs->s);
        if (!strcmp(fn, "isEmpty")) return xset(v, "Bool", FS_P_CMP, "length(%s) == 0", xs->s);
        if (!et[0]) return false;
        if (!strcmp(fn, "head")) return xset(v, et, FS_P_ATOM, "%s[0]", xs->s);
        if (!strcmp(fn, "sum")) {
            snprintf(cx->agg, sizeof(cx->agg), "total");
            return xset(v, et, FS_P_ATOM, "sum(%s)", xs->s);
        }
        if (!strcmp(fn, "min")) return xset(v, et, FS_P_ATOM, "min_of(%s)", xs->s);
        if (!strcmp(fn, "max")) return xset(v, et, FS_P_ATOM, "max_of(%s)", xs->s);
        if (!strcmp(fn, "average")) {
            if (strcmp(et, "Real")) return false;
            snprintf(cx->agg, sizeof(cx->agg), "mean");
            return xset(v, "Real", FS_P_MUL, "sum(%s) / length(%s)", xs->s, xs->s);
        }
        if (!strcmp(fn, "sort")) {
            cx->forms |= FS_F_SORT;
            return xset(v, xs->t, FS_P_ATOM, "sorted(%s)", xs->s);
        }
        if (!strcmp(fn, "sortDescending")) {
            cx->forms |= FS_F_SORT;
            return xset(v, xs->t, FS_P_ATOM, "sorted_desc(%s)", xs->s);
        }
        if (!strcmp(fn, "rev")) return xset(v, xs->t, FS_P_ATOM, "reversed(%s)", xs->s);
        if (!strcmp(fn, "distinct")) return xset(v, xs->t, FS_P_ATOM, "unique(%s)", xs->s);
        return false;
    }
    if (na != 2) return false;
    XV *f = &a[0];
    if (!strcmp(fn, "contains")) return xset(v, "Bool", FS_P_ATOM, "contains(%s, %s)", xs->s, f->s);
    if (!strcmp(fn, "choose")) return xChoose(cx, f, xs, v);
    if (!strcmp(fn, "sortBy")) return xSortBy(cx, f, xs, false, v);
    if (!strcmp(fn, "sortByDescending")) return xSortBy(cx, f, xs, true, v);
    if (!strcmp(fn, "map") && f->fref && (!strcmp(f->s, "fst") || !strcmp(f->s, "snd"))) {
        bool first = !strcmp(f->s, "fst");
        if (isMap(xs->t) && first) {
            if (xs->skeys) return xset(v, "Text[]", FS_P_ATOM, "sorted(keys(%s))", xs->s);
            return xset(v, "Text[]", FS_P_ATOM, "keys(%s)", xs->s);
        }
        NTy *ty = et[0] ? findTy(cx, et) : NULL;
        if (!ty || !ty->pair || (!first && ty->nf < 2)) return false;
        const char *fld = first ? "key" : ty->fn[1];
        const char *ftp = first ? "Text" : ty->ft[1];
        char name[48], row[48];
        buildName(cx, xs, first ? "keys" : fld, name, sizeof(name));
        freshName(cx, "row", row, sizeof(row));
        if (!preAdd(cx, "let %s: %s[] = []; loop %s in %s { %s = %s + [%s.%s]; }", name, ftp, row, xs->s, name, name, row,
                    fld))
            return false;
        char lt[64];
        snprintf(lt, sizeof(lt), "%s[]", ftp);
        addVs(cx, name, lt, scopeEnd(cx, cx->line));
        return xset(v, lt, FS_P_ATOM, "%s", name);
    }
    if (!et[0]) return false;
    if (!strcmp(fn, "iter") && f->lam && f->nlp == 1) {
        /* statements run for each element: a loop before the line, which is then empty */
        addVs(cx, f->lp[0], et, cx->line);
        char body[NXL];
        NBuf bb;
        binit(&bb, body, sizeof(body));
        if (xStmts(cx, f->lamFrom, f->lamTo, &bb) != FS_R_OK) return false;
        if (!preAdd(cx, "loop %s in %s { %s }", f->lp[0], xs->s, body)) return false;
        cx->forms |= FS_F_LAMBDA;
        return xset(v, "Void", FS_P_ATOM, "%s", "");
    }
    /* the lambda's body for an element */
    char p[32];
    snprintf(p, sizeof(p), "%s", f->lam ? f->lp[0] : "x");
    if (f->lam && f->nlp != 1) return false;
    XV b;
    char bp[1200] = "";
    if (f->fref) {
        if (!frefBody(cx, f, p, &b) || b.opt) return false;
    } else if (!f->lam || !lamBody(cx, f, et, NULL, &b, bp, sizeof(bp)))
        return false;
    cx->forms |= FS_F_LAMBDA;
    if (!strcmp(fn, "maxBy") || !strcmp(fn, "minBy")) {
        size_t pl = strlen(p);
        NTy *ty = findTy(cx, et);
        if (bp[0] || strncmp(b.s, p, pl) || b.s[pl] != '.' || !ty || !fieldTy(ty, b.s + pl + 1)) {
            cx->forms |= FS_F_SORTKEY;
            return false;
        }
        cx->forms |= FS_F_SORT;
        return xset(v, et, FS_P_ATOM, "%s(%s, \"%s\")[0]", fn[1] == 'a' ? "sorted_by_desc" : "sorted_by", xs->s,
                    b.s + pl + 1);
    }
    if (!b.t[0]) return false;
    char name[48];
    if (!strcmp(fn, "map") || !strcmp(fn, "averageBy")) {
        size_t pl = strlen(p);
        char suf[48];
        if (!strncmp(b.s, p, pl) && b.s[pl] == '.' && wordOnly(b.s + pl + 1) && strlen(b.s + pl + 1) < 40)
            snprintf(suf, sizeof(suf), "%ss", b.s + pl + 1);
        else snprintf(suf, sizeof(suf), "mapped");
        XV rb = *xs;
        NTy *rty = findTy(cx, et);
        if (rty && rty->src[0] && wordOnly(rty->src)) snprintf(rb.s, sizeof(rb.s), "%s", rty->src);
        buildName(cx, &rb, suf, name, sizeof(name));
        char lt[64];
        snprintf(lt, sizeof(lt), "%s[]", b.t);
        if (!preAdd(cx, "let %s: %s = []; loop %s in %s { %s%s = %s + [%s]; }", name, lt, p, xs->s, bp, name, name, b.s))
            return false;
        addVs(cx, name, lt, scopeEnd(cx, cx->line));
        if (!strcmp(fn, "map")) return xset(v, lt, FS_P_ATOM, "%s", name);
        if (strcmp(b.t, "Real")) return false;
        snprintf(cx->agg, sizeof(cx->agg), "mean");
        cx->built[0] = '\0';
        return xset(v, "Real", FS_P_MUL, "sum(%s) / length(%s)", name, name);
    }
    if (!strcmp(fn, "filter")) {
        if (strcmp(b.t, "Bool")) return false;
        buildName(cx, xs, "kept", name, sizeof(name));
        if (!preAdd(cx, "let %s: %s = []; loop %s in %s { %sif %s { %s = %s + [%s]; } }", name, xs->t, p, xs->s, bp, b.s,
                    name, name, p))
            return false;
        addVs(cx, name, xs->t, scopeEnd(cx, cx->line));
        return xset(v, xs->t, FS_P_ATOM, "%s", name);
    }
    if (!strcmp(fn, "exists") || !strcmp(fn, "forall")) {
        if (strcmp(b.t, "Bool")) return false;
        bool ex = fn[0] == 'e';
        buildName(cx, xs, ex ? "any" : "all", name, sizeof(name));
        if (!ex) paren(&b, FS_P_UN);
        if (!preAdd(cx, "let %s: Bool = %s; loop %s in %s { %sif %s%s { %s = %s; } }", name, ex ? "false" : "true", p,
                    xs->s, bp, ex ? "" : "!", b.s, name, ex ? "true" : "false"))
            return false;
        addVs(cx, name, "Bool", scopeEnd(cx, cx->line));
        cx->built[0] = '\0';
        return xset(v, "Bool", FS_P_ATOM, "%s", name);
    }
    if (!strcmp(fn, "sumBy")) {
        if (strcmp(b.t, "Int") && strcmp(b.t, "Real")) return false;
        buildName(cx, xs, "total", name, sizeof(name));
        if (!preAdd(cx, "let %s: %s = %s; loop %s in %s { %s%s = %s + %s; }", name, b.t, strcmp(b.t, "Real") ? "0" : "0.0",
                    p, xs->s, bp, name, name, b.s))
            return false;
        addVs(cx, name, b.t, scopeEnd(cx, cx->line));
        snprintf(cx->agg, sizeof(cx->agg), "total");
        return xset(v, b.t, FS_P_ATOM, "%s", name);
    }
    if (!strcmp(fn, "groupBy")) {
        if (strcmp(b.t, "Text")) return false;
        char mt[80];
        snprintf(mt, sizeof(mt), "Map[Text, %s]", xs->t);
        size_t pl = strlen(p);
        char suf[48];
        if (!strncmp(b.s, p, pl) && b.s[pl] == '.' && wordOnly(b.s + pl + 1) && strlen(b.s + pl + 1) < 40)
            snprintf(suf, sizeof(suf), "by%s", b.s + pl + 1);
        else snprintf(suf, sizeof(suf), "byKey");
        suf[2] = (char)toupper((unsigned char)suf[2]);
        buildName(cx, xs, suf, name, sizeof(name));
        char key[600];
        char kdecl[700] = "";
        if (!strncmp(b.s, p, pl) && b.s[pl] == '.' && wordOnly(b.s + pl + 1)) snprintf(key, sizeof(key), "%s", b.s);
        else {
            char kn[48];
            freshName(cx, "key", kn, sizeof(kn));
            snprintf(kdecl, sizeof(kdecl), "let %s: Text = %s; ", kn, b.s);
            snprintf(key, sizeof(key), "%s", kn);
        }
        if (!preAdd(cx, "let %s: %s = {}; loop %s in %s { %s%sif !has(%s, %s) { %s[%s] = []; } %s[%s] = %s[%s] + [%s]; }",
                    name, mt, p, xs->s, bp, kdecl, name, key, name, key, name, key, name, key, p))
            return false;
        addVs(cx, name, mt, scopeEnd(cx, cx->line));
        cx->forms |= FS_F_GROUP;
        return xset(v, mt, FS_P_ATOM, "%s", name);
    }
    return false;
}

static bool xApply(NCx *cx, const char *nm, XV *a, int na, XV *v) {
    if (!strcmp(nm, "Some") && na == 1) {
        *v = a[0];
        v->some = true;
        cx->forms |= FS_F_OPTION;
        return true;
    }
    if (!strcmp(nm, "not") && na == 1) {
        paren(&a[0], FS_P_UN);
        cx->forms |= FS_F_OP;
        return xset(v, "Bool", FS_P_UN, "!%s", a[0].s);
    }
    if ((!strcmp(nm, "float") || !strcmp(nm, "double")) && na == 1) {
        cx->forms |= FS_F_CONV;
        if (!strcmp(a[0].t, "Real")) {
            *v = a[0];
            return true;
        }
        if (strcmp(a[0].t, "Int")) return false;
        return xset(v, "Real", FS_P_ATOM, "real(%s)", a[0].s);
    }
    if (!strcmp(nm, "int") && na == 1) {
        cx->forms |= FS_F_CONV;
        if (!strcmp(a[0].t, "Int")) {
            *v = a[0];
            return true;
        }
        if (strcmp(a[0].t, "Real")) return false;
        return xset(v, "Int", FS_P_ATOM, "int(%s)", a[0].s);
    }
    if (!strcmp(nm, "string") && na == 1) {
        cx->forms |= FS_F_CONV;
        *v = a[0];
        return asText(v);
    }
    if ((!strcmp(nm, "abs") || !strcmp(nm, "sqrt")) && na == 1) {
        const char *t = !strcmp(nm, "sqrt") ? "Real" : a[0].t;
        return xset(v, t, FS_P_ATOM, "%s(%s)", nm, a[0].s);
    }
    if ((!strcmp(nm, "max") || !strcmp(nm, "min")) && na == 2) {
        const char *t = !strcmp(a[0].t, "Real") || !strcmp(a[1].t, "Real") ? "Real" : a[0].t;
        return xset(v, t, FS_P_ATOM, "%s(%s, %s)", nm, a[0].s, a[1].s);
    }
    if ((!strcmp(nm, "fst") || !strcmp(nm, "snd")) && na == 1) {
        NTy *ty = findTy(cx, a[0].t);
        if (!ty || !ty->pair) return false;
        if (nm[0] == 'f') return xset(v, "Text", FS_P_ATOM, "%s.key", a[0].s);
        if (ty->nf < 2) return false;
        return xset(v, ty->ft[1], FS_P_ATOM, "%s.%s", a[0].s, ty->fn[1]);
    }
    if (!strcmp(nm, "String.concat") && na == 2) {
        cx->forms |= FS_F_METHOD;
        return xset(v, "Text", FS_P_ATOM, "join(%s, %s)", a[1].s, a[0].s);
    }
    if (!strcmp(nm, "String.length") && na == 1) return xset(v, "Int", FS_P_ATOM, "length(%s)", a[0].s);
    if (!strncmp(nm, "List.", 5) || !strncmp(nm, "Seq.", 4) || !strncmp(nm, "Array.", 6)) {
        const char *fn = strchr(nm, '.') + 1;
        for (int i = 0; i < na; i++)
            if (a[i].none || a[i].some) return false;
        return xListFn(cx, fn, a, na, v);
    }
    NProc *p = findProc(cx, nm);
    if (p && na == p->np) {
        char out[1300];
        NBuf o;
        binit(&o, out, sizeof(out));
        bputf(&o, "%s(", nm);
        for (int i = 0; i < na; i++) {
            if (a[i].lam || a[i].fref) return false;
            if (!strcmp(p->pt[i], "Real")) asReal(&a[i]);
            bputf(&o, "%s%s", i ? ", " : "", a[i].s);
        }
        bput(&o, ")");
        if (!o.ok || !xset(v, p->opt ? p->optTy : p->ret, FS_P_ATOM, "%s", out)) return false;
        v->opt = p->opt;
        cx->forms |= FS_F_FUN;
        return true;
    }
    return false;
}

/* a static method: `String.Join(", ", xs)`, `Math.Abs(x)` */
static bool xStatic(NCx *cx, const char *nm, XV *a, int na, XV *v) {
    if (!strcmp(nm, "String.Join") && na == 2) return xset(v, "Text", FS_P_ATOM, "join(%s, %s)", a[1].s, a[0].s);
    if (!strcmp(nm, "String.IsNullOrEmpty") && na == 1) return xset(v, "Bool", FS_P_CMP, "%s == \"\"", a[0].s);
    if (!strcmp(nm, "String.IsNullOrWhiteSpace") && na == 1) return xset(v, "Bool", FS_P_CMP, "trim(%s) == \"\"", a[0].s);
    if ((!strcmp(nm, "Math.Abs") || !strcmp(nm, "abs")) && na == 1) return xset(v, a[0].t, FS_P_ATOM, "abs(%s)", a[0].s);
    if (!strcmp(nm, "Math.Sqrt") && na == 1) return xset(v, "Real", FS_P_ATOM, "sqrt(%s)", a[0].s);
    if ((!strcmp(nm, "Math.Max") || !strcmp(nm, "Math.Min")) && na == 2) {
        const char *t = !strcmp(a[0].t, "Real") || !strcmp(a[1].t, "Real") ? "Real" : a[0].t;
        return xset(v, t, FS_P_ATOM, "%s(%s, %s)", nm[6] == 'a' ? "max" : "min", a[0].s, a[1].s);
    }
    (void)cx;
    return false;
}

/* `(a, b)` after a name: its arguments */
static int xParenArgs(NCx *cx, int open, XV *a, int max) {
    int c = closeOf(open);
    if (c < 0) return -1;
    int n = c == open + 1 ? 0 : xList(cx, open + 1, c, ",", a, max);
    if (n < 0) return -1;
    g_p = c + 1;
    return n;
}

static bool xAtom(NCx *cx, XV *v) {
    if (atEnd()) return false;
    NTok *t = &g_t[g_p];
    switch (t->k) {
    case FS_K_NUM: {
        g_p++;
        char num[64];
        size_t k = 0;
        for (const char *c = t->a; c < t->b && k + 3 < sizeof(num); c++)
            if (*c != '_') num[k++] = *c;
        num[k] = '\0';
        if (t->real && k && num[k - 1] == '.') snprintf(num + k, sizeof(num) - k, "0");
        if (t->real && !strpbrk(num, ".eE")) snprintf(num + k, sizeof(num) - k, ".0");
        return xset(v, t->real ? "Real" : "Int", FS_P_ATOM, "%s", num);
    }
    case FS_K_STR: g_p++; return strLit(t, v);
    case FS_K_CHR:
        g_p++;
        if (t->b - t->a == 1 && *t->a == '"') return xset(v, "Text", FS_P_ATOM, "\"\\\"\"");
        return xset(v, "Text", FS_P_ATOM, "\"%.*s\"", (int)(t->b - t->a), t->a);
    case FS_K_FSTR: {
        g_p++;
        char out[1300];
        NBuf o;
        binit(&o, out, sizeof(out));
        int np = 0;
        if (!fmtInterp(cx, t->a, t->b, &o, false, &np)) return false;
        cx->forms |= FS_F_FMT;
        return xset(v, "Text", np > 1 ? FS_P_ADD : FS_P_ATOM, "%s", out);
    }
    case FS_K_OP: {
        if (at("(")) {
            int c = closeOf(g_p);
            if (c < 0 || c == g_p + 1) return false;
            if (tIs(g_p + 1, "match")) {
                if (!xMatchValue(cx, g_p + 2, c, v)) return false;
                g_p = c + 1;
                return true;
            }
            if (findTop(g_p + 1, c, ",") >= 0) return false;
            if (tIs(g_p + 1, "fun")) return false;
            XV x;
            if (!xSub(cx, g_p + 1, c, &x)) return false;
            g_p = c + 1;
            *v = x;
            return true;
        }
        if (at("[")) {
            int c = closeOf(g_p);
            if (c < 0) return false;
            int from = g_p + 1, to = c;
            if (tIs(from, "|") && tIs(to - 1, "|")) {
                from++;
                to--;
            }
            const char *sep = findTop(from, to, ";") >= 0 ? ";" : ",";
            if (findTop(from, to, "for") >= 0 || findTop(from, to, "..") >= 0) return false;
            XV *items = (XV *)calloc(64, sizeof(XV));
            if (!items) return false;
            int n = to > from ? xList(cx, from, to, sep, items, 64) : 0;
            if (n < 0) {
                free(items);
                return false;
            }
            char out[1300];
            NBuf o;
            binit(&o, out, sizeof(out));
            bput(&o, "[");
            char et[64] = "";
            for (int i = 0; i < n; i++) {
                if (!et[0]) snprintf(et, sizeof(et), "%s", items[i].t);
                bputf(&o, "%s%s", i ? ", " : "", items[i].s);
            }
            bput(&o, "]");
            free(items);
            g_p = c + 1;
            if (!strcmp(sep, ";")) cx->forms |= FS_F_LIST;
            char lt[64] = "";
            if (et[0]) snprintf(lt, sizeof(lt), "%s[]", et);
            return o.ok && xset(v, lt, FS_P_ATOM, "%s", out);
        }
        if (at("{")) {
            int c = closeOf(g_p);
            if (c < 0) return false;
            int from = g_p + 1;
            if (!xRecord(cx, from, c, v)) return false;
            g_p = c + 1;
            return true;
        }
        return false;
    }
    case FS_K_ID: {
        char nm[96];
        tokText(g_p, nm, sizeof(nm));
        if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
            g_p++;
            return xset(v, "Bool", FS_P_ATOM, "%s", nm);
        }
        if (!strcmp(nm, "None")) {
            g_p++;
            xset(v, "", FS_P_ATOM, "%s", "");
            v->none = true;
            cx->forms |= FS_F_OPTION;
            return true;
        }
        if (!strcmp(nm, "String.Empty")) {
            g_p++;
            return xset(v, "Text", FS_P_ATOM, "\"\"");
        }
        if (isKeyword(g_p)) return false;
        if (!strcmp(nm, "new") && g_p + 1 < g_lim && g_t[g_p + 1].k == FS_K_ID) {
            g_p++;
            tokText(g_p, nm, sizeof(nm));
        }
        if ((!strcmp(nm, "Dictionary") || !strcmp(nm, "ResizeArray") || !strcmp(nm, "List")) && tIs(g_p + 1, "<")) {
            /* `Dictionary<string, int>()`: an empty map; `ResizeArray<T>()`: an empty list */
            int gt = -1, d = 0;
            for (int k = g_p + 1; k < g_lim && gt < 0; k++) {
                if (tIs(k, "<")) d++;
                else if (tIs(k, ">") && --d == 0) gt = k;
            }
            char ty[64];
            if (gt < 0 || !tIs(gt + 1, "(") || !tIs(gt + 2, ")")) return false;
            char span[160];
            snprintf(span, sizeof(span), "%s%.*s", strcmp(nm, "Dictionary") ? "ResizeArray" : "Dictionary",
                     (int)(g_t[gt].b - g_t[g_p + 1].a), g_t[g_p + 1].a);
            if (!fsType(cx, span, span + strlen(span), ty, sizeof(ty))) return false;
            g_p = gt + 3;
            cx->forms |= isMap(ty) ? FS_F_MAP : FS_F_LIST;
            return xset(v, ty, FS_P_ATOM, "%s", isMap(ty) ? "{}" : "[]");
        }
        bool adj = g_p + 1 < g_lim && tIs(g_p + 1, "(") && g_t[g_p].b == g_t[g_p + 1].a;
        const char *dot = strchr(nm, '.');
        NVar *var = findV(cx, nm, dot ? nm + (dot - nm) : nm + strlen(nm));
        if (!var && adj && (findProc(cx, nm) || strchr(nm, '.'))) {
            /* `parse(l)`, `String.Join(", ", xs)` */
            g_p++;
            XV *a = (XV *)calloc(8, sizeof(XV));
            if (!a) return false;
            int na = xParenArgs(cx, g_p, a, 8);
            bool ok = na >= 0 && (findProc(cx, nm) ? xApply(cx, nm, a, na, v) : xStatic(cx, nm, a, na, v));
            free(a);
            return ok;
        }
        if (!var && isFnName(cx, nm)) {
            g_p++;
            if (!xset(v, "", FS_P_ATOM, "%s", nm)) return false;
            v->fref = true;
            return true;
        }
        if (!var) return false;
        char method[48];
        int at0 = g_p;
        if (!xDotted(cx, g_t[at0].a, g_t[at0].b, v, method, sizeof(method))) return false;
        g_p++;
        if (method[0]) {
            /* `s.Trim()`, `line.Split(',')` */
            if (!(adj || (g_p < g_lim && tIs(g_p, "(")))) return false;
            XV *a = (XV *)calloc(8, sizeof(XV));
            if (!a) return false;
            int na = xParenArgs(cx, g_p, a, 8);
            XV recv = *v;
            bool ok = na >= 0 && xMethod(cx, &recv, method, a, na, v);
            free(a);
            return ok;
        }
        return true;
    }
    default: return false;
    }
}

static bool xPost(NCx *cx, XV *v) {
    if (!xAtom(cx, v)) return false;
    for (;;) {
        /* `.ToLower()` after a call, `.Length` */
        if (at(".") && g_p + 1 < g_lim && g_t[g_p + 1].k == FS_K_ID && g_t[g_p].b == g_t[g_p + 1].a) {
            char nm[96];
            tokText(g_p + 1, nm, sizeof(nm));
            if (strchr(nm, '.')) return false;
            g_p += 2;
            NTy *ty = findTy(cx, v->t);
            const char *ft = ty ? fieldTy(ty, nm) : NULL;
            char tmp[1300];
            if (ft) {
                snprintf(tmp, sizeof(tmp), "%s.%s", v->s, nm);
                if (!xset(v, ft, FS_P_ATOM, "%s", tmp)) return false;
            } else if (!strcmp(nm, "Length") || !strcmp(nm, "Count")) {
                snprintf(tmp, sizeof(tmp), "length(%s)", v->s);
                if (!xset(v, "Int", FS_P_ATOM, "%s", tmp)) return false;
            } else if (at("(")) {
                XV *a = (XV *)calloc(8, sizeof(XV));
                if (!a) return false;
                int na = xParenArgs(cx, g_p, a, 8);
                XV recv = *v;
                bool ok = na >= 0 && xMethod(cx, &recv, nm, a, na, v);
                free(a);
                if (!ok) return false;
            } else
                return false;
            continue;
        }
        /* `xs.[i]`, `xs[i]` */
        bool dotIdx = at(".") && tIs(g_p + 1, "[");
        if (dotIdx || (at("[") && g_p > 0 && g_t[g_p].a == g_t[g_p - 1].b)) {
            int o = dotIdx ? g_p + 1 : g_p;
            int c = closeOf(o);
            if (c < 0) return false;
            XV i;
            if (!xSub(cx, o + 1, c, &i)) return false;
            g_p = c + 1;
            char et[64] = "";
            if (isList(v->t)) elemOf(v->t, et, sizeof(et));
            else if (isMap(v->t)) valOf(v->t, et, sizeof(et));
            else if (!strcmp(v->t, "Text")) snprintf(et, sizeof(et), "Text");
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "%s[%s]", v->s, i.s);
            if (!xset(v, et, FS_P_ATOM, "%s", tmp)) return false;
            continue;
        }
        return true;
    }
}

/* ---- statements ---- */

static void stmtText(NCx *cx, int l, const char **a, const char **b) {
    *a = cx->L[l].a;
    *b = cx->L[cx->L[l].lend ? cx->L[l].lend : l].b;
}

/* each whole word `from` in s becomes `to` */
static bool renameWord(char *s, size_t n, const char *from, const char *to) {
    char out[1300];
    size_t k = 0, fl = strlen(from), tl = strlen(to);
    for (const char *c = s; *c;) {
        if (!strncmp(c, from, fl) && (c == s || !wordCh(c[-1])) && !wordCh(c[fl])) {
            if (k + tl + 1 >= sizeof(out)) return false;
            memcpy(out + k, to, tl);
            k += tl;
            c += fl;
            continue;
        }
        if (k + 2 >= sizeof(out)) return false;
        out[k++] = *c++;
    }
    out[k] = '\0';
    if (k + 1 > n) return false;
    memcpy(s, out, k + 1);
    return true;
}

static NProc *curProc(NCx *cx) { return cx->curProc >= 0 ? &cx->f[cx->curProc] : NULL; }

/* statements from token `from` to `to`, separated by `;` */
static int xStmts(NCx *cx, int from, int to, NBuf *o) {
    int i = from;
    while (i < to) {
        int e = findTop(i, to, ";");
        if (e < 0) e = to;
        if (e > i) {
            char st[NXL];
            NBuf sb;
            binit(&sb, st, sizeof(st));
            char why[160];
            int r = xStmtRange(cx, i, e, &sb, why, sizeof(why));
            if (r != FS_R_OK) return FS_R_FAIL;
            if (st[0]) bputf(o, "%s%s", o->u ? " " : "", st);
        }
        i = e + 1;
    }
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

/* `printfn "fmt" a b`, `printfn $"..."` */
static int xPrint(NCx *cx, int from, int to, NBuf *o) {
    bool nl = tIs(from, "printfn");
    if (!nl && !tIs(from, "printf")) return FS_R_FAIL;
    if (from + 1 >= to) return FS_R_FAIL;
    NTok *f = &g_t[from + 1];
    char args[1300];
    NBuf ab;
    binit(&ab, args, sizeof(args));
    int np = 0;
    if (f->k == FS_K_FSTR) {
        if (from + 2 != to || !fmtInterp(cx, f->a, f->b, &ab, true, &np)) return FS_R_FAIL;
    } else if (f->k == FS_K_STR) {
        int sp = g_p, sl = g_lim;
        g_p = from + 2;
        g_lim = to;
        XV *a = (XV *)calloc(12, sizeof(XV));
        if (!a) return FS_R_FAIL;
        int na = xAppArgs(cx, a, 12);
        bool ok = na >= 0 && g_p == to && fmtPrintf(f, a, na, true, &ab, &np);
        free(a);
        g_p = sp;
        g_lim = sl;
        if (!ok) return FS_R_FAIL;
    } else
        return FS_R_FAIL;
    bputf(o, "fx { %s(%s); }", nl ? "println" : "print", args);
    cx->forms |= FS_F_PRINT;
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

/* `let [mutable] name [: T] = e` */
static int xDecl(NCx *cx, int from, int to, NBuf *o) {
    int i = from + 1;
    if (tIs(i, "mutable")) i++;
    if (i >= to || g_t[i].k != FS_K_ID || isKeyword(i) || memchr(g_t[i].a, '.', (size_t)(g_t[i].b - g_t[i].a)))
        return FS_R_FAIL;
    char name[48];
    tokText(i, name, sizeof(name));
    i++;
    char ann[64] = "";
    if (tIs(i, ":")) {
        int eq = findTop(i + 1, to, "=");
        if (eq < 0 || eq == i + 1 || !fsType(cx, g_t[i + 1].a, g_t[eq - 1].b, ann, sizeof(ann))) return FS_R_FAIL;
        i = eq;
    }
    if (!tIs(i, "=")) return FS_R_FAIL;
    snprintf(cx->mapName, sizeof(cx->mapName), "%s", name);
    cx->built[0] = '\0';
    XV e;
    bool ok = xSub(cx, i + 1, to, &e);
    cx->mapName[0] = '\0';
    if (!ok || e.none || e.some || e.opt || e.lam || e.fref) return FS_R_FAIL;
    if (!strcmp(ann, "Real")) asReal(&e);
    const char *ty = ann[0] ? ann : e.t;
    if (!ty[0] || !strcmp(ty, "Void") || !strcmp(ty, "Stmt")) return FS_R_FAIL;
    char tyc[64];
    snprintf(tyc, sizeof(tyc), "%s", ty);
    if (cx->pre[0] && cx->built[0] && !strcmp(e.s, cx->built) && strcmp(e.s, name)) {
        /* the step's own list or map is the value: it takes the name */
        if (!renameWord(cx->pre, sizeof(cx->pre), e.s, name)) return FS_R_FAIL;
    } else if (!(cx->pre[0] && !strcmp(e.s, name)))
        bputf(o, "let %s: %s = %s;", name, tyc, e.s);
    NVar *v = addVs(cx, name, tyc, scopeEnd(cx, cx->line));
    if (v) v->sortedKeys = e.skeys;
    cx->forms |= FS_F_DECL;
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

static int xStmtRange(NCx *cx, int from, int to, NBuf *o, char *why, size_t wn) {
    if (pscalStackLow()) return FS_R_FAIL;
    if (from >= to) return FS_R_FAIL;
    char saved[1200];
    snprintf(saved, sizeof(saved), "%s", cx->pre);
    cx->pre[0] = '\0';
    char st[NXL];
    NBuf sb;
    binit(&sb, st, sizeof(st));
    int r = FS_R_FAIL;
    NProc *f = curProc(cx);
    int arrow = findTop(from, to, "<-");
    if (tIs(from, "let")) r = xDecl(cx, from, to, &sb);
    else if (tIs(from, "printfn") || tIs(from, "printf")) r = xPrint(cx, from, to, &sb);
    else if (tIs(from, "if")) {
        int th = findTop(from + 1, to, "then");
        int el = th < 0 ? -1 : findTop(th + 1, to, "else");
        XV c;
        if (th > from + 1 && xSub(cx, from + 1, th, &c)) {
            char t1[NXL], t2[NXL];
            NBuf b1, b2;
            binit(&b1, t1, sizeof(t1));
            binit(&b2, t2, sizeof(t2));
            if (xStmts(cx, th + 1, el < 0 ? to : el, &b1) == FS_R_OK &&
                (el < 0 || xStmts(cx, el + 1, to, &b2) == FS_R_OK)) {
                bputf(&sb, "if %s { %s }", c.s, t1);
                if (el >= 0) bputf(&sb, " else { %s }", t2);
                cx->forms |= FS_F_BLOCK;
                r = sb.ok ? FS_R_OK : FS_R_FAIL;
            }
        }
    } else if (arrow > from) {
        XV l, v;
        if (xSub(cx, from, arrow, &l) && xSub(cx, arrow + 1, to, &v) && !v.none && !v.lam) {
            if (!strcmp(l.t, "Real")) asReal(&v);
            bputf(&sb, "%s = %s;", l.s, v.s);
            cx->forms |= FS_F_DECL;
            r = sb.ok ? FS_R_OK : FS_R_FAIL;
        }
    } else if (to == from + 2 && tIs(from, "(") && tIs(from + 1, ")")) {
        r = FS_R_OK; /* `()`: nothing */
    } else if (g_t[from].k == FS_K_ID && endsWith(g_t[from].a, g_t[from].b, ".Add") && tIs(from + 1, "(") &&
               closeOf(from + 1) == to - 1) {
        /* `xs.Add(x)`, `d.Add(k, v)` */
        NVar *var = findV(cx, g_t[from].a, g_t[from].b - 4);
        XV a[2];
        int na = xList(cx, from + 2, to - 1, ",", a, 2);
        if (var && na == 1 && isList(var->ty)) {
            bputf(&sb, "%s = %s + [%s];", var->name, var->name, a[0].s);
            r = FS_R_OK;
        } else if (var && na == 2 && isMap(var->ty)) {
            bputf(&sb, "%s[%s] = %s;", var->name, a[0].s, a[1].s);
            r = FS_R_OK;
        }
        cx->forms |= FS_F_METHOD;
    } else {
        XV e;
        if (xSub(cx, from, to, &e) && !e.lam && !e.fref) {
            if (f && f->opt && e.some) {
                if (!strcmp(f->optTy, "Real")) asReal(&e);
                bputf(&sb, "ret (%s, true);", e.s);
                r = FS_R_OK;
            } else if (f && f->opt && e.none) {
                char z[96];
                zeroOf(f->optTy, z, sizeof(z));
                bputf(&sb, "ret (%s, false);", z);
                r = FS_R_OK;
            } else if (!e.some && !e.none && !e.opt && !strcmp(e.t, "Stmt")) {
                bput(&sb, e.s);
                r = FS_R_OK;
            } else if (!e.some && !e.none && !e.opt && !strcmp(e.t, "Void")) {
                if (e.s[0]) bputf(&sb, "%s;", e.s);
                r = FS_R_OK;
            } else if (!e.some && !e.none && !e.opt && f && !f->opt && f->ret[0] && strcmp(f->ret, "Void") && e.t[0]) {
                if (!strcmp(f->ret, "Real")) asReal(&e);
                bputf(&sb, "ret %s;", e.s);
                cx->forms |= FS_F_FUN;
                r = FS_R_OK;
            }
            if (r == FS_R_OK && !sb.ok) r = FS_R_FAIL;
        }
    }
    if (r == FS_R_OK) {
        if (cx->pre[0]) {
            size_t pl = strlen(cx->pre);
            while (pl && cx->pre[pl - 1] == ' ') cx->pre[--pl] = '\0';
            bputf(o, "%s%s%s", cx->pre, st[0] ? " " : "", st);
        } else
            bput(o, st);
        if (!o->ok) r = FS_R_FAIL;
    }
    snprintf(cx->pre, sizeof(cx->pre), "%s", saved);
    (void)why;
    (void)wn;
    return r;
}

/* ---- the openers ---- */

/* `if c then` and `elif c then`, `else if c then`, each with a body after it or below */
static int xIfHead(NCx *cx, int l, NBuf *o, bool elif) {
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    int s = elif && tIs(0, "else") ? 1 : 0;
    int th = findTop(s + 1, g_nt, "then");
    if (th < 0) return FS_R_FAIL;
    XV c;
    if (!xSub(cx, s + 1, th, &c) || cx->pre[0]) return FS_R_FAIL;
    bputf(o, "%sif %s {", elif ? "} else " : "", c.s);
    if (th + 1 < g_nt) {
        char body[NXL];
        NBuf bb;
        binit(&bb, body, sizeof(body));
        if (xStmts(cx, th + 1, g_nt, &bb) != FS_R_OK) return FS_R_FAIL;
        bputf(o, " %s", body);
        cx->L[l].inlineBody = true;
    }
    cx->forms |= FS_F_BLOCK;
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

static int xElse(NCx *cx, int l, NBuf *o) {
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    bput(o, "} else {");
    if (g_nt > 1) {
        char body[NXL];
        NBuf bb;
        binit(&bb, body, sizeof(body));
        if (xStmts(cx, 1, g_nt, &bb) != FS_R_OK) return FS_R_FAIL;
        if (body[0]) bputf(o, " %s", body);
        cx->L[l].inlineBody = true;
    }
    cx->forms |= FS_F_BLOCK;
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

static int xWhile(NCx *cx, int l, NBuf *o) {
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    int d = findTopLast(1, g_nt, "do");
    if (d < 0 || d + 1 != g_nt) return FS_R_FAIL;
    XV c;
    if (!xSub(cx, 1, d, &c) || cx->pre[0]) return FS_R_FAIL;
    bputf(o, "loop %s {", c.s);
    cx->forms |= FS_F_BLOCK;
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

/* `for x in xs do`, `for (k, rs) in groups do`, `for i in 0 .. n - 1 do`, `for i = 1 to n do` */
static int xFor(NCx *cx, int l, NBuf *o) {
    NLine *L = &cx->L[l];
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    int d = findTopLast(1, g_nt, "do");
    if (d < 0) return FS_R_FAIL;
    int in = findTop(1, d, "in");
    int end = L->bend > l ? L->bend : l;
    char head[NXL];
    NBuf h;
    binit(&h, head, sizeof(head));
    cx->forms |= FS_F_BLOCK;
    if (in < 0) {
        int eq = findTop(1, d, "=");
        int to = findTop(1, d, "to");
        if (eq != 2 || to < 0 || g_t[1].k != FS_K_ID) return FS_R_FAIL;
        char iv[48];
        tokText(1, iv, sizeof(iv));
        XV lo, hi;
        if (!xSub(cx, 3, to, &lo) || !xSub(cx, to + 1, d, &hi)) return FS_R_FAIL;
        paren(&hi, FS_P_ADD);
        bputf(&h, "loop %s in %s..%s + 1 {", iv, lo.s, hi.s);
        addVs(cx, iv, "Int", end);
    } else {
        int dd = findTop(in + 1, d, "..");
        if (dd >= 0) {
            if (in != 2 || g_t[1].k != FS_K_ID) return FS_R_FAIL;
            char iv[48];
            tokText(1, iv, sizeof(iv));
            XV lo, hi;
            if (!xSub(cx, in + 1, dd, &lo) || !xSub(cx, dd + 1, d, &hi)) return FS_R_FAIL;
            size_t hl = strlen(hi.s);
            if (hl > 4 && !strcmp(hi.s + hl - 4, " - 1")) hi.s[hl - 4] = '\0';
            else {
                paren(&hi, FS_P_ADD);
                strncat(hi.s, " + 1", sizeof(hi.s) - strlen(hi.s) - 1);
            }
            bputf(&h, "loop %s in %s..%s {", iv, lo.s, hi.s);
            addVs(cx, iv, "Int", end);
        } else {
            XV e;
            if (!xSub(cx, in + 1, d, &e)) return FS_R_FAIL;
            if (cx->pre[0]) {
                size_t pl = strlen(cx->pre);
                while (pl && cx->pre[pl - 1] == ' ') cx->pre[--pl] = '\0';
                bputf(&h, "%s ", cx->pre);
                cx->pre[0] = '\0';
            }
            bool pair = tIs(1, "(") && closeOf(1) == in - 1 && in == 6 && tIs(3, ",") && g_t[2].k == FS_K_ID &&
                        g_t[4].k == FS_K_ID;
            /* `for KeyValue(k, v) in d do` */
            int pk = 2, pv = 4;
            if (!pair && tIs(1, "KeyValue") && tIs(2, "(") && closeOf(2) == in - 1 && in == 7 && tIs(4, ",") &&
                g_t[3].k == FS_K_ID && g_t[5].k == FS_K_ID) {
                pair = true;
                pk = 3;
                pv = 5;
            }
            if (in == 2 && g_t[1].k == FS_K_ID && isList(e.t)) {
                char iv[48], et[64];
                tokText(1, iv, sizeof(iv));
                elemOf(e.t, et, sizeof(et));
                bputf(&h, "loop %s in %s {", iv, e.s);
                addVs(cx, iv, et, end);
            } else if (in == 2 && g_t[1].k == FS_K_ID && isMap(e.t)) {
                /* `for kv in d do`: its keys, with `kv.Key` and `kv.Value` read from them */
                char kn[48], key[48], vt[64];
                tokText(1, kn, sizeof(kn));
                valOf(e.t, vt, sizeof(vt));
                freshName(cx, "key", key, sizeof(key));
                if (e.skeys) bputf(&h, "loop %s in sorted(keys(%s)) {", key, e.s);
                else bputf(&h, "loop %s in keys(%s) {", key, e.s);
                addVs(cx, key, "Text", end);
                NVar *kv = addVs(cx, kn, "", end);
                if (!kv || strlen(e.s) >= sizeof(kv->kvMap) || strlen(vt) >= sizeof(kv->kvVt)) return FS_R_FAIL;
                snprintf(kv->kvMap, sizeof(kv->kvMap), "%s", e.s);
                snprintf(kv->kvKey, sizeof(kv->kvKey), "%s", key);
                snprintf(kv->kvVt, sizeof(kv->kvVt), "%s", vt);
                cx->forms |= FS_F_MAP;
            } else if (pair && isMap(e.t)) {
                char kv[48], vv[48], vt[64];
                tokText(pk, kv, sizeof(kv));
                tokText(pv, vv, sizeof(vv));
                valOf(e.t, vt, sizeof(vt));
                if (e.skeys) bputf(&h, "loop %s in sorted(keys(%s)) {", kv, e.s);
                else bputf(&h, "loop %s in keys(%s) {", kv, e.s);
                if (strcmp(vv, "_")) bputf(&h, " let %s: %s = %s[%s];", vv, vt, e.s, kv);
                addVs(cx, kv, "Text", end);
                addVs(cx, vv, vt, end);
                cx->forms |= FS_F_GROUP;
            } else if (pair && isList(e.t)) {
                char et[64], kv[48], vv[48], row[48];
                elemOf(e.t, et, sizeof(et));
                NTy *ty = findTy(cx, et);
                if (!ty || !ty->pair) return FS_R_FAIL;
                tokText(pk, kv, sizeof(kv));
                tokText(pv, vv, sizeof(vv));
                freshName(cx, "row", row, sizeof(row));
                bputf(&h, "loop %s in %s { let %s: Text = %s.key;", row, e.s, kv, row);
                addVs(cx, kv, "Text", end);
                if (strcmp(vv, "_") && ty->nf > 1) {
                    bputf(&h, " let %s: %s = %s.%s;", vv, ty->ft[1], row, ty->fn[1]);
                    addVs(cx, vv, ty->ft[1], end);
                }
            } else
                return FS_R_FAIL;
        }
    }
    bput(o, head);
    if (d + 1 < g_nt) {
        char body[NXL];
        NBuf bb;
        binit(&bb, body, sizeof(body));
        if (xStmts(cx, d + 1, g_nt, &bb) != FS_R_OK) return FS_R_FAIL;
        bputf(o, " %s", body);
        L->inlineBody = true;
    }
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

static NProc *procAt(NCx *cx, int l) {
    for (int i = 0; i < cx->nf; i++)
        if (cx->f[i].line == l) return &cx->f[i];
    return NULL;
}

static void procHead(NProc *f, NBuf *o) {
    bputf(o, "fn %s(", f->name);
    for (int i = 0; i < f->np; i++) bputf(o, "%s%s: %s", i ? ", " : "", f->pn[i], f->pt[i]);
    bputf(o, ") -> %s {", f->ret);
}

static int xProcHead(NCx *cx, int l, NBuf *o, char *why, size_t wn) {
    NProc *f = procAt(cx, l);
    if (!f) return FS_R_FAIL;
    cx->forms |= FS_F_FUN;
    if (f->isMain) {
        snprintf(why, wn, "an Aether program runs its lines from the top, so `let main argv =` goes");
        cx->L[l].noCloser = true;
        cx->forms |= FS_F_MAIN;
        return FS_R_DEL;
    }
    if (!f->ret[0] || f->np < 0) return FS_R_FAIL;
    if (f->opt) cx->forms |= FS_F_OPTION;
    procHead(f, o);
    for (int i = 0; i < f->np; i++) addVs(cx, f->pn[i], f->pt[i], f->end);
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

/* `match e with`: the `if` chain's first statement */
static int xMatchHead(NCx *cx, int l, NBuf *o, char *why, size_t wn) {
    NLine *L = &cx->L[l];
    int fa = L->marm;
    if (!fa || cx->L[fa].open != FS_O_ARM) return FS_R_FAIL;
    cx->forms |= FS_F_MATCH;
    char pname[48] = "";
    for (int m = fa; m && !pname[0]; m = cx->L[m].next) {
        const char *aa, *ab;
        stmtText(cx, m, &aa, &ab);
        if (!lexRange(aa, ab)) continue;
        int ar = findTop(1, g_nt, "->");
        if (ar < 0) continue;
        int s = 1, e = findTop(1, ar, "when");
        if (e < 0) e = ar;
        if (tIs(s, "(") && closeOf(s) == e - 1) {
            s++;
            e--;
        }
        if (tIs(s, "true") && tIs(s + 1, ",") && s + 3 == e && g_t[s + 2].k == FS_K_ID) tokText(s + 2, pname, sizeof(pname));
        else if (tIs(s, "Some") && s + 2 == e && g_t[s + 1].k == FS_K_ID) tokText(s + 1, pname, sizeof(pname));
    }
    if (!strcmp(pname, "_")) pname[0] = '\0';
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    int w = g_nt - 1;
    int end = scopeEnd(cx, l);
    char ok[64];
    snprintf(ok, sizeof(ok), "%sOk", pname);
    if (g_t[1].k == FS_K_ID && endsWith(g_t[1].a, g_t[1].b, ".TryGetValue") && tIs(2, "(") && closeOf(2) == w - 1) {
        /* `match d.TryGetValue(k) with`: `let vOk: Bool = has(d, k);`, and the arms test it */
        NVar *mv = findV(cx, g_t[1].a, g_t[1].b - 12);
        cx->forms |= FS_F_MAP;
        if (!mv || !isMap(mv->ty) || cx->pre[0]) return FS_R_FAIL;
        XV k;
        if (!xSub(cx, 3, w - 1, &k) || strcmp(k.t, "Text") || strlen(k.s) >= sizeof(L->mkey) || cx->pre[0]) return FS_R_FAIL;
        if (pname[0]) snprintf(ok, sizeof(ok), "%sOk", pname);
        else freshName(cx, "found", ok, sizeof(ok));
        bputf(o, "let %s: Bool = has(%s, %s);", ok, mv->name, k.s);
        addVs(cx, ok, "Bool", end);
        L->mkind = FS_M_TRYGET;
        snprintf(L->mvar, sizeof(L->mvar), "%s", mv->name);
        snprintf(L->mok, sizeof(L->mok), "%s", ok);
        snprintf(L->mkey, sizeof(L->mkey), "%s", k.s);
        return o->ok ? FS_R_OK : FS_R_FAIL;
    }
    if (g_t[1].k == FS_K_ID && endsWith(g_t[1].a, g_t[1].b, ".TryParse") && tIs(2, "(") && closeOf(2) == w - 1) {
        const char *n = g_t[1].a;
        if (startsWith(n, g_t[1].b, "System.")) n += 7;
        bool real = startsWith(n, g_t[1].b, "Double.") || startsWith(n, g_t[1].b, "Single.") ||
                    startsWith(n, g_t[1].b, "Decimal.") || startsWith(n, g_t[1].b, "Float.");
        bool intp = startsWith(n, g_t[1].b, "Int32.") || startsWith(n, g_t[1].b, "Int64.") ||
                    startsWith(n, g_t[1].b, "Int.");
        cx->forms |= FS_F_PARSE;
        if ((!real && !intp) || !pname[0]) return FS_R_FAIL;
        XV x;
        if (!xSub(cx, 3, w - 1, &x) || strcmp(x.t, "Text")) return FS_R_FAIL;
        bputf(o, "let (%s, %s) = %s(%s);", pname, ok, real ? "try_parse_real" : "try_parse_int", x.s);
        addVs(cx, pname, real ? "Real" : "Int", end);
        addVs(cx, ok, "Bool", end);
        L->mkind = FS_M_PARSE;
    } else {
        XV e;
        if (!xSub(cx, 1, w, &e)) return FS_R_FAIL;
        if (e.opt) {
            if (!pname[0]) return FS_R_FAIL;
            bputf(o, "let (%s, %s) = %s;", pname, ok, e.s);
            addVs(cx, pname, e.t, end);
            addVs(cx, ok, "Bool", end);
            L->mkind = FS_M_OPT;
            cx->forms |= FS_F_OPTION;
        } else if (isList(e.t) || !strcmp(e.t, "Text") || !strcmp(e.t, "Int")) {
            L->mkind = isList(e.t) ? FS_M_ARRAY : FS_M_VALUE;
            if (wordOnly(e.s) && !cx->pre[0]) {
                snprintf(pname, sizeof(pname), "%s", e.s);
                snprintf(why, wn, "a `match` is an `if` chain, from line %d on", fa);
                snprintf(L->mvar, sizeof(L->mvar), "%s", pname);
                return FS_R_DEL;
            }
            freshName(cx, isList(e.t) ? "parts" : "key", pname, sizeof(pname));
            bputf(o, "let %s: %s = %s;", pname, e.t, e.s);
            addVs(cx, pname, e.t, end);
        } else
            return FS_R_FAIL;
    }
    snprintf(L->mvar, sizeof(L->mvar), "%s", pname);
    snprintf(L->mok, sizeof(L->mok), "%s", ok);
    if (cx->pre[0]) {
        char t[NXL];
        size_t pl = strlen(cx->pre);
        while (pl && cx->pre[pl - 1] == ' ') cx->pre[--pl] = '\0';
        snprintf(t, sizeof(t), "%s %s", cx->pre, o->s);
        cx->pre[0] = '\0';
        binit(o, o->s, o->n);
        bput(o, t);
    }
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

/* `| pattern [when guard] -> [body]` */
static int xArm(NCx *cx, int l, NBuf *o) {
    NLine *L = &cx->L[l];
    int h = L->head;
    NLine *H = h ? &cx->L[h] : NULL;
    if (!H && !L->orphan) return FS_R_FAIL;
    if (H && (!H->mkind || H->res == FS_R_FAIL || !H->mvar[0])) return FS_R_FAIL;
    cx->forms |= FS_F_MATCH;
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    int ar = findTop(1, g_nt, "->");
    if (ar < 0) return FS_R_FAIL;
    int pe = findTop(1, ar, "when");
    bool guard = pe >= 0;
    if (pe < 0) pe = ar;
    int s = 1, e = pe;
    if (tIs(s, "(") && closeOf(s) == e - 1) {
        s++;
        e--;
    }
    bool first = H && H->marm == l, last = !L->next;
    bool wild = e == s + 1 && tIs(s, "_");
    if (!H) {
        /* the `if` chain is open above it: only a last catch-all can follow */
        bool catchAll = wild || (last && ((tIs(s, "None") && e == s + 1) ||
                                          (tIs(s, "false") && tIs(s + 1, ",") && s + 3 == e)));
        if (!catchAll) return FS_R_FAIL;
        wild = true;
    }
    char cond[700] = "", binds[700] = "";
    NBuf cb, bb;
    binit(&cb, cond, sizeof(cond));
    binit(&bb, binds, sizeof(binds));
    int end = L->bend > l ? L->bend : l;
    if (!wild) switch (H->mkind) {
        case FS_M_PARSE:
            cx->forms |= FS_F_PARSE;
            if (tIs(s, "true") && tIs(s + 1, ",") && s + 3 == e) bput(&cb, H->mok);
            else if (tIs(s, "false") && tIs(s + 1, ",") && s + 3 == e) {
                if (last) wild = true;
                else bputf(&cb, "!%s", H->mok);
            } else
                return FS_R_FAIL;
            break;
        case FS_M_OPT:
            cx->forms |= FS_F_OPTION;
            if (tIs(s, "Some") && s + 2 == e) bput(&cb, H->mok);
            else if (tIs(s, "None") && e == s + 1) {
                if (last) wild = true;
                else bputf(&cb, "!%s", H->mok);
            } else
                return FS_R_FAIL;
            break;
        case FS_M_ARRAY: {
            if (!tIs(s, "[") || closeOf(s) != e - 1) return FS_R_FAIL;
            int ia = s + 1, ib = e - 1;
            if (tIs(ia, "|") && tIs(ib - 1, "|")) {
                ia++;
                ib--;
            }
            NVar *mv = findVs(cx, H->mvar);
            char et[64] = "Text";
            if (mv && isList(mv->ty)) elemOf(mv->ty, et, sizeof(et));
            int n = 0, i = ia;
            while (i < ib) {
                int se = findTop(i, ib, ";");
                if (se < 0) se = ib;
                if (se != i + 1 || g_t[i].k != FS_K_ID) return FS_R_FAIL;
                char nm[48];
                tokText(i, nm, sizeof(nm));
                if (strcmp(nm, "_")) {
                    bputf(&bb, "%slet %s: %s = %s[%d];", bb.u ? " " : "", nm, et, H->mvar, n);
                    addVs(cx, nm, et, end);
                }
                n++;
                i = se + 1;
            }
            bputf(&cb, "length(%s) == %d", H->mvar, n);
            break;
        }
        case FS_M_VALUE: {
            int i = s, n = 0;
            while (i < e) {
                int se = findTop(i, e, "|");
                if (se < 0) se = e;
                XV x;
                if (se != i + 1 || (g_t[i].k != FS_K_STR && g_t[i].k != FS_K_NUM && g_t[i].k != FS_K_CHR) || !xSub(cx, i, se, &x))
                    return FS_R_FAIL;
                bputf(&cb, "%s%s == %s", n ? " || " : "", H->mvar, x.s);
                n++;
                i = se + 1;
            }
            if (n > 1 && guard) {
                char t[700];
                snprintf(t, sizeof(t), "(%s)", cond);
                binit(&cb, cond, sizeof(cond));
                bput(&cb, t);
            }
            break;
        }
        case FS_M_TRYGET: {
            cx->forms |= FS_F_MAP;
            NVar *mv = findVs(cx, H->mvar);
            char vt[64] = "";
            if (mv && isMap(mv->ty)) valOf(mv->ty, vt, sizeof(vt));
            if (tIs(s, "true") && tIs(s + 1, ",") && s + 3 == e && g_t[s + 2].k == FS_K_ID && vt[0]) {
                bput(&cb, H->mok);
                char nm[48];
                tokText(s + 2, nm, sizeof(nm));
                if (strcmp(nm, "_")) {
                    bputf(&bb, "let %s: %s = %s[%s];", nm, vt, H->mvar, H->mkey);
                    addVs(cx, nm, vt, end);
                }
            } else if (tIs(s, "false") && tIs(s + 1, ",") && s + 3 == e) {
                if (last) wild = true;
                else bputf(&cb, "!%s", H->mok);
            } else
                return FS_R_FAIL;
            break;
        }
        default: return FS_R_FAIL;
        }
    if (guard) {
        XV g;
        if (!xSub(cx, pe + 1, ar, &g)) return FS_R_FAIL;
        paren(&g, FS_P_AND);
        bputf(&cb, "%s%s", cond[0] ? " && " : "", g.s);
    }
    if (cx->pre[0] || !cb.ok || !bb.ok) return FS_R_FAIL;
    if (!cond[0]) {
        if (first) return FS_R_FAIL;
        bput(o, "} else {");
    } else
        bputf(o, "%sif %s {", first ? "" : "} else ", cond);
    if (binds[0]) bputf(o, " %s", binds);
    if (ar + 1 < g_nt) {
        char body[NXL];
        NBuf bd;
        binit(&bd, body, sizeof(body));
        if (xStmts(cx, ar + 1, g_nt, &bd) != FS_R_OK) return FS_R_FAIL;
        if (body[0]) bputf(o, " %s", body);
        L->inlineBody = true;
    }
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

/* `type R = { A: string; B: int }` */
static int xType(NCx *cx, int l, NBuf *o) {
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (!lexRange(a, b)) return FS_R_FAIL;
    cx->forms |= FS_F_TYPE;
    if (g_t[1].k != FS_K_ID || !tIs(2, "=")) return FS_R_FAIL;
    char nm[48];
    tokText(1, nm, sizeof(nm));
    NTy *ty = findTy(cx, nm);
    if (!ty) return FS_R_FAIL;
    bputf(o, "type %s {", nm);
    for (int i = 0; i < ty->nf; i++) bputf(o, " %s: %s;", ty->fn[i], ty->ft[i]);
    bput(o, " }");
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

static bool isProcHead(const char *a, const char *b) {
    if (!startsWord(a, b, "let")) return false;
    const char *c = a + 3;
    while (c < b && isspace((unsigned char)*c)) c++;
    if (startsWord(c, b, "rec")) {
        c += 3;
        while (c < b && isspace((unsigned char)*c)) c++;
    }
    if (startsWord(c, b, "mutable") || c >= b || !identStart(*c)) return false;
    while (c < b && (wordCh(*c) || *c == '\'')) c++;
    while (c < b && isspace((unsigned char)*c)) c++;
    return c < b && (*c == '(' || identStart(*c));
}

/* a single-line function: `let f (x: int) = x * 2` */
static int xProcLine(NCx *cx, int l, NBuf *o) {
    NProc *f = procAt(cx, l);
    if (!f || f->isMain || f->np < 0) return FS_R_FAIL;
    cx->forms |= FS_F_FUN;
    int eq = -1, d = 0;
    for (int k = 0; k < g_nt; k++) {
        if (tIs(k, "(")) d++;
        else if (tIs(k, ")")) d--;
        else if (d == 0 && tIs(k, "=")) {
            eq = k;
            break;
        }
    }
    if (eq < 0) return FS_R_FAIL;
    int saved = cx->curProc;
    cx->curProc = (int)(f - cx->f);
    for (int i = 0; i < f->np; i++) addVs(cx, f->pn[i], f->pt[i], l);
    XV x;
    bool ok = xSub(cx, eq + 1, g_nt, &x);
    cx->curProc = saved;
    if (!ok || cx->pre[0] || x.none || x.some || x.opt || x.lam || x.fref) return FS_R_FAIL;
    if (!f->ret[0]) {
        if (!x.t[0]) return FS_R_FAIL;
        snprintf(f->ret, sizeof(f->ret), "%s", x.t);
    }
    if (!strcmp(f->ret, "Real")) asReal(&x);
    procHead(f, o);
    if (!strcmp(f->ret, "Void")) bputf(o, " %s; }", x.s);
    else bputf(o, " ret %s; }", x.s);
    return o->ok ? FS_R_OK : FS_R_FAIL;
}

static int xLine(NCx *cx, int l, NBuf *o, char *why, size_t wn) {
    const char *a, *b;
    stmtText(cx, l, &a, &b);
    if (startsWord(a, b, "open") || startsWord(a, b, "module") || startsWord(a, b, "namespace")) {
        snprintf(why, wn, "Aether's builtins need no `open`");
        cx->forms |= FS_F_OPEN;
        return FS_R_DEL;
    }
    if (startsWith(a, b, "[<")) {
        snprintf(why, wn, "an Aether program runs its lines from the top");
        cx->forms |= FS_F_MAIN;
        return FS_R_DEL;
    }
    if (startsWord(a, b, "type")) return xType(cx, l, o);
    if (!lexRange(a, b)) return FS_R_FAIL;
    if (tIs(0, "match") && tIs(g_nt - 1, "with")) return xMatchHead(cx, l, o, why, wn);
    NProc *f = curProc(cx);
    if (f && f->isMain && g_nt == 1 && g_t[0].k == FS_K_NUM) {
        snprintf(why, wn, "the program's exit code goes with `main`");
        cx->forms |= FS_F_MAIN;
        return FS_R_DEL;
    }
    if (tIs(0, "let") && isProcHead(a, b)) return xProcLine(cx, l, o);
    return xStmtRange(cx, 0, g_nt, o, why, wn);
}

/* ---- the plan ---- */

static bool isAethLine(const char *a, const char *b) {
    if (a >= b) return false;
    if (startsWith(a, b, "//")) return true;
    char e = b[-1];
    if (e != ';' && e != '{' && e != '}') return false;
    static const char *const fs[] = { "printfn", "printf", "mutable", "then", "elif", "match", "with", "fun", "not",
                                      NULL };
    for (int i = 0; fs[i]; i++)
        if (hasWord(a, b, fs[i])) return false;
    if (hasText(a, b, "<-") || hasText(a, b, "|>") || (!startsWord(a, b, "fn") && hasText(a, b, "->"))) return false;
    /* `type R = { A: string; B: int }` and `{ Name = s; N = 1 }` */
    if (startsWord(a, b, "type")) {
        const char *c = a + 4;
        while (c < b && isspace((unsigned char)*c)) c++;
        while (c < b && wordCh(*c)) c++;
        while (c < b && isspace((unsigned char)*c)) c++;
        if (c < b && *c == '=') return false;
    }
    if (startsWord(a, b, "let") && !memchr(a, ':', (size_t)(b - a)) && !startsWith(a, b, "let (")) return false;
    return true;
}

/* ---- what the Aether lines say ---- */

/* `fn f(a: T, b: U) -> R {` */
static void aethProc(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = cx->L[L->lend].b;
    if (!startsWord(a, b, "fn") || cx->nf >= 32) return;
    NProc f;
    memset(&f, 0, sizeof(f));
    const char *c = a + 2;
    while (c < b && isspace((unsigned char)*c)) c++;
    const char *ne = c;
    while (ne < b && wordCh(*ne)) ne++;
    if (ne == c || ne >= b || *ne != '(' || ne - c >= (long)sizeof(f.name)) return;
    snprintf(f.name, sizeof(f.name), "%.*s", (int)(ne - c), c);
    if (findProc(cx, f.name)) return;
    const char *p = ne + 1;
    int d = 1;
    const char *pe = p;
    while (pe < b && d > 0) {
        if (*pe == '(' || *pe == '[') d++;
        else if (*pe == ')' || *pe == ']') d--;
        if (d > 0) pe++;
    }
    if (pe >= b) return;
    for (const char *q = p; q < pe && f.np < 8;) {
        const char *cm = q;
        int dd = 0;
        while (cm < pe && !(dd == 0 && *cm == ',')) {
            if (*cm == '[' || *cm == '(') dd++;
            else if (*cm == ']' || *cm == ')') dd--;
            cm++;
        }
        const char *col = memchr(q, ':', (size_t)(cm - q));
        if (!col) return;
        const char *na = q, *nb = col, *ta = col + 1, *tb = cm;
        trim(&na, &nb);
        trim(&ta, &tb);
        if (nb - na >= 32 || tb - ta >= 64) return;
        snprintf(f.pn[f.np], sizeof(f.pn[f.np]), "%.*s", (int)(nb - na), na);
        snprintf(f.pt[f.np], sizeof(f.pt[f.np]), "%.*s", (int)(tb - ta), ta);
        f.np++;
        q = cm < pe ? cm + 1 : pe;
    }
    const char *ar = strstr(pe, "->");
    if (!ar || ar >= b) return;
    const char *ra = ar + 2, *rb = b;
    if (rb > ra && rb[-1] == '{') rb--;
    trim(&ra, &rb);
    if (rb - ra >= (long)sizeof(f.ret)) return;
    snprintf(f.ret, sizeof(f.ret), "%.*s", (int)(rb - ra), ra);
    size_t rl = strlen(f.ret);
    if (f.ret[0] == '(' && rl > 8 && !strcmp(f.ret + rl - 7, ", Bool)")) {
        f.opt = true;
        snprintf(f.optTy, sizeof(f.optTy), "%.*s", (int)(rl - 8), f.ret + 1);
    }
    f.line = l;
    f.end = L->bend > l ? L->bend : l;
    cx->f[cx->nf++] = f;
}

/* `type R { A: Text; B: Int; }` */
static void aethType(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = cx->L[L->lend].b;
    if (!startsWord(a, b, "type") || b[-1] != '}' || cx->nty >= 16) return;
    const char *c = a + 4;
    while (c < b && isspace((unsigned char)*c)) c++;
    const char *ne = c;
    while (ne < b && wordCh(*ne)) ne++;
    const char *br = ne;
    while (br < b && isspace((unsigned char)*br)) br++;
    if (ne == c || br >= b || *br != '{' || ne - c >= 48) return;
    NTy t;
    memset(&t, 0, sizeof(t));
    snprintf(t.name, sizeof(t.name), "%.*s", (int)(ne - c), c);
    if (findTy(cx, t.name)) return;
    for (const char *q = br + 1; q < b - 1 && t.nf < 16;) {
        const char *se = memchr(q, ';', (size_t)(b - 1 - q));
        if (!se) se = b - 1;
        const char *col = memchr(q, ':', (size_t)(se - q));
        if (col) {
            const char *na = q, *nb = col, *ta = col + 1, *tb = se;
            trim(&na, &nb);
            trim(&ta, &tb);
            if (nb > na && nb - na < 32 && tb > ta && tb - ta < 48) {
                snprintf(t.fn[t.nf], sizeof(t.fn[t.nf]), "%.*s", (int)(nb - na), na);
                snprintf(t.ft[t.nf], sizeof(t.ft[t.nf]), "%.*s", (int)(tb - ta), ta);
                t.nf++;
            }
        }
        q = se + 1;
    }
    if (t.nf) cx->ty[cx->nty++] = t;
}

/* the variables an Aether line declares: each `let x: T`, `let (v, vOk) =`
 * and `loop x in xs` in it */
static void aethLearn(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = cx->L[L->lend].b;
    int blk = L->open == FS_O_AETH && L->bend > l ? L->bend : scopeEnd(cx, l);
    const char *brace = NULL;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = skipLit(c, b);
            c = e > c ? e - 1 : c;
            continue;
        }
        if (*c == '{' && !brace) brace = c;
        if (c > a && wordCh(c[-1])) continue;
        int end = brace && brace < c ? blk : scopeEnd(cx, l);
        if (startsWord(c, b, "let")) {
            const char *q = c + 3;
            while (q < b && isspace((unsigned char)*q)) q++;
            if (q < b && *q == '(') {
                const char *cm = memchr(q, ',', (size_t)(b - q)), *cl = memchr(q, ')', (size_t)(b - q));
                if (!cm || !cl || cl < cm) continue;
                const char *na = q + 1, *nb = cm, *oa = cm + 1, *ob = cl;
                trim(&na, &nb);
                trim(&oa, &ob);
                const char *eq = cl + 1;
                while (eq < b && isspace((unsigned char)*eq)) eq++;
                if (eq >= b || *eq != '=') continue;
                const char *ca = eq + 1;
                while (ca < b && isspace((unsigned char)*ca)) ca++;
                char ty[64] = "";
                if (startsWith(ca, b, "try_parse_real(")) snprintf(ty, sizeof(ty), "Real");
                else if (startsWith(ca, b, "try_parse_int(")) snprintf(ty, sizeof(ty), "Int");
                else {
                    const char *fe = ca;
                    while (fe < b && wordCh(*fe)) fe++;
                    char fnm[48];
                    if (fe - ca < (long)sizeof(fnm)) {
                        snprintf(fnm, sizeof(fnm), "%.*s", (int)(fe - ca), ca);
                        NProc *p = findProc(cx, fnm);
                        if (p && p->opt) snprintf(ty, sizeof(ty), "%s", p->optTy);
                    }
                }
                if (ty[0]) {
                    addV(cx, na, nb, ty, end);
                    addV(cx, oa, ob, "Bool", end);
                }
                continue;
            }
            const char *ne = q;
            while (ne < b && wordCh(*ne)) ne++;
            const char *col = ne;
            while (col < b && isspace((unsigned char)*col)) col++;
            if (col >= b || *col != ':') continue;
            const char *ta = col + 1, *tb = ta;
            int d = 0;
            while (tb < b && !(d == 0 && (*tb == '=' || *tb == ';'))) {
                if (*tb == '[') d++;
                else if (*tb == ']') d--;
                tb++;
            }
            trim(&ta, &tb);
            char ty[64];
            if (tb > ta && tb - ta < (long)sizeof(ty)) {
                snprintf(ty, sizeof(ty), "%.*s", (int)(tb - ta), ta);
                addV(cx, q, ne, ty, end);
            }
            continue;
        }
        if (startsWord(c, b, "loop")) {
            const char *q = c + 4;
            while (q < b && isspace((unsigned char)*q)) q++;
            const char *ne = q;
            while (ne < b && wordCh(*ne)) ne++;
            const char *in = ne;
            while (in < b && isspace((unsigned char)*in)) in++;
            if (ne == q || !startsWord(in, b, "in")) continue;
            const char *xa = in + 2, *xb = memchr(xa, '{', (size_t)(b - xa));
            if (!xb) continue;
            trim(&xa, &xb);
            int lend2 = blk;
            bool range = false;
            for (const char *z = xa; z + 1 < xb; z++)
                if (z[0] == '.' && z[1] == '.') range = true;
            if (range) {
                addV(cx, q, ne, "Int", lend2);
                continue;
            }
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
            if (el[0]) addV(cx, q, ne, el, lend2);
        }
    }
}

/* an Aether line before a `match`'s arms, as its head: `let (v, vOk) =
 * try_parse_real(s);`, `let (r, rOk) = parse(l);`, `let parts: Text[] = ...;` */
static bool aethMatchHead(NCx *cx, int h) {
    NLine *H = &cx->L[h];
    const char *a = H->a, *b = cx->L[H->lend].b;
    if (!startsWord(a, b, "let") || b[-1] != ';') return false;
    const char *q = a + 3;
    while (q < b && isspace((unsigned char)*q)) q++;
    {
        /* `let tOk: Bool = has(d, k);`, a `TryGetValue` mended */
        const char *ne = q;
        while (ne < b && wordCh(*ne)) ne++;
        const char *hs = strstr(ne, ": Bool = has(");
        if (ne > q && ne - q < 48 && hs == ne && b - a > 4 && b[-2] == ')') {
            const char *ia = hs + 13, *ib = b - 2;
            const char *cm = memchr(ia, ',', (size_t)(ib - ia));
            if (cm) {
                const char *ma = ia, *mb = cm, *ka = cm + 1, *kb = ib;
                trim(&ma, &mb);
                trim(&ka, &kb);
                if (mb > ma && mb - ma < 48 && kb > ka && kb - ka < 96) {
                    snprintf(H->mok, sizeof(H->mok), "%.*s", (int)(ne - q), q);
                    snprintf(H->mvar, sizeof(H->mvar), "%.*s", (int)(mb - ma), ma);
                    snprintf(H->mkey, sizeof(H->mkey), "%.*s", (int)(kb - ka), ka);
                    H->mkind = FS_M_TRYGET;
                    return true;
                }
            }
        }
    }
    if (q < b && *q == '(') {
        const char *cm = memchr(q, ',', (size_t)(b - q)), *cl = memchr(q, ')', (size_t)(b - q));
        if (!cm || !cl || cl < cm) return false;
        const char *na = q + 1, *nb = cm, *oa = cm + 1, *ob = cl;
        trim(&na, &nb);
        trim(&oa, &ob);
        if (nb - na >= 48 || ob - oa >= 48 || nb == na || ob == oa) return false;
        snprintf(H->mvar, sizeof(H->mvar), "%.*s", (int)(nb - na), na);
        snprintf(H->mok, sizeof(H->mok), "%.*s", (int)(ob - oa), oa);
        H->mkind = hasText(cl, b, "try_parse_") ? FS_M_PARSE : FS_M_OPT;
        return true;
    }
    const char *ne = q;
    while (ne < b && wordCh(*ne)) ne++;
    const char *col = ne;
    while (col < b && isspace((unsigned char)*col)) col++;
    if (ne == q || ne - q >= 48 || col >= b || *col != ':') return false;
    const char *ta = col + 1;
    while (ta < b && isspace((unsigned char)*ta)) ta++;
    const char *eq = memchr(ta, '=', (size_t)(b - ta));
    if (!eq) return false;
    const char *tb = eq;
    trim(&ta, &tb);
    snprintf(H->mvar, sizeof(H->mvar), "%.*s", (int)(ne - q), q);
    H->mkind = endsWith(ta, tb, "[]") ? FS_M_ARRAY : (spanIs(ta, tb, "Text") || spanIs(ta, tb, "Int")) ? FS_M_VALUE : FS_M_NONE;
    return H->mkind != FS_M_NONE;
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

/* open brackets less closed ones; an Aether line's `{` opens a block, not a continuation */
static int bracketNet(const char *a, const char *b, bool braces) {
    int n = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = skipLit(c, b);
            c = e > c ? e - 1 : c;
            continue;
        }
        if (*c == '(' || *c == '[' || (braces && *c == '{')) n++;
        else if (*c == ')' || *c == ']' || (braces && *c == '}')) n--;
    }
    return n;
}

static int nextHead(NCx *cx, int l) {
    for (int k = l + 1; k <= cx->n; k++)
        if (cx->L[k].kind == FS_L_CODE && !cx->L[k].cont) return k;
    return 0;
}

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
        if (K->kind == FS_L_BLANK) continue;
        K->inSpan = head;
        K->res = FS_R_DEL;
        K->done = true;
        snprintf(K->why, sizeof(K->why), "line %d holds the whole %s", head, what);
    }
}

static bool startsIf(const char *a, const char *b) { return startsWord(a, b, "if"); }

static bool isElseLine(const char *a, const char *b) { return startsWord(a, b, "else") || startsWord(a, b, "elif"); }

static int openerOf(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = cx->L[L->lend].b;
    /* `} else {` opens a block as well as closing one */
    if (L->aeth) return braceNet(a, b) > 0 || (a[0] == '}' && b[-1] == '{') ? FS_O_AETH : FS_O_NONE;
    if (a[0] == '|' && !startsWith(a, b, "||") && !startsWith(a, b, "|>") && hasText(a, b, "->")) return FS_O_ARM;
    if (startsWord(a, b, "for") && hasWord(a, b, "do")) return FS_O_FOR;
    if (startsWord(a, b, "while") && endsWord(a, b, "do")) return FS_O_WHILE;
    if (startsWord(a, b, "elif")) return FS_O_ELIF;
    if (startsWord(a, b, "else")) {
        const char *c = a + 4;
        while (c < b && isspace((unsigned char)*c)) c++;
        return startsIf(c, b) ? FS_O_ELIF : FS_O_ELSE;
    }
    if (startsIf(a, b) && hasWord(a, b, "then")) {
        if (endsWord(a, b, "then")) return FS_O_IF;
        int nx = nextHead(cx, L->lend);
        if (nx && cx->L[nx].ind == L->ind && isElseLine(cx->L[nx].a, cx->L[cx->L[nx].lend].b) &&
            !hasWord(a, b, "else"))
            return FS_O_IF;
        return FS_O_NONE;
    }
    if (startsWord(a, b, "let") && b[-1] == '=' && isProcHead(a, b)) return FS_O_PROC;
    return FS_O_NONE;
}

/* `type R = { ... }` and the functions, before the lines are told */
static void prePass(NCx *cx) {
    for (int l = 1; l <= cx->n; l++)
        if (cx->L[l].kind == FS_L_CODE && !cx->L[l].cont && cx->L[l].aeth) aethType(cx, l);
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->aeth || !startsWord(L->a, L->b, "type")) continue;
        const char *a, *b;
        stmtText(cx, l, &a, &b);
        if (!lexRange(a, b) || g_t[1].k != FS_K_ID || !tIs(2, "=") || !tIs(3, "{") || cx->nty >= 16) continue;
        int c = closeOf(3);
        if (c != g_nt - 1) continue;
        NTy t;
        memset(&t, 0, sizeof(t));
        tokText(1, t.name, sizeof(t.name));
        int i = 4;
        bool ok = true;
        while (i < c && ok) {
            if (tIs(i, ";") || tIs(i, "mutable")) {
                i++;
                continue;
            }
            if (g_t[i].k != FS_K_ID || !tIs(i + 1, ":") || t.nf >= 16) {
                ok = false;
                break;
            }
            int e = i + 2;
            while (e < c && !tIs(e, ";") && !tIs(e, "mutable") && !(g_t[e].k == FS_K_ID && tIs(e + 1, ":"))) e++;
            if (e == i + 2) {
                ok = false;
                break;
            }
            tokText(i, t.fn[t.nf], sizeof(t.fn[t.nf]));
            if (!fsType(cx, g_t[i + 2].a, g_t[e - 1].b, t.ft[t.nf], sizeof(t.ft[t.nf]))) ok = false;
            t.nf++;
            i = e;
        }
        if (ok && t.nf) cx->ty[cx->nty++] = t;
    }
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->aeth || !isProcHead(L->a, L->b) || cx->nf >= 32) continue;
        const char *a, *b;
        stmtText(cx, l, &a, &b);
        if (!lexRange(a, b)) continue;
        NProc f;
        memset(&f, 0, sizeof(f));
        int i = 1;
        if (tIs(i, "rec")) i++;
        tokText(i, f.name, sizeof(f.name));
        i++;
        bool untyped = false;
        while (i < g_nt && !tIs(i, "=") && !tIs(i, ":")) {
            if (tIs(i, "(")) {
                int c = closeOf(i);
                if (c < 0) break;
                if (c > i + 1) {
                    if (g_t[i + 1].k != FS_K_ID || !tIs(i + 2, ":") || c == i + 3 || f.np >= 8) {
                        untyped = true;
                        i = c + 1;
                        continue;
                    }
                    tokText(i + 1, f.pn[f.np], sizeof(f.pn[f.np]));
                    if (!fsType(cx, g_t[i + 3].a, g_t[c - 1].b, f.pt[f.np], sizeof(f.pt[f.np]))) untyped = true;
                    f.np++;
                }
                i = c + 1;
            } else if (g_t[i].k == FS_K_ID) {
                untyped = true;
                i++;
            } else
                break;
        }
        int prev = 0;
        for (int k = l - 1; k >= 1 && !prev; k--)
            if (cx->L[k].kind == FS_L_CODE && !cx->L[k].cont) prev = k;
        if (!strcmp(f.name, "main") && prev && startsWith(cx->L[prev].a, cx->L[prev].b, "[<")) f.isMain = true;
        if (untyped && !f.isMain) f.np = -1;
        int eq = findTop(i, g_nt, "=");
        if (tIs(i, ":") && eq > i + 1) {
            const char *ra = g_t[i + 1].a, *rb = g_t[eq - 1].b;
            if (endsWith(ra, rb, " option")) {
                if (fsType(cx, ra, rb - 7, f.optTy, sizeof(f.optTy))) {
                    f.opt = true;
                    snprintf(f.ret, sizeof(f.ret), "(%s, Bool)", f.optTy);
                }
            } else if (!fsType(cx, ra, rb, f.ret, sizeof(f.ret)))
                f.ret[0] = '\0';
            if (spanIs(ra, rb, "unit")) snprintf(f.ret, sizeof(f.ret), "Void");
        } else if (L->open == FS_O_PROC) {
            /* no type: an option when the body gives `Some { ... }`, nothing when it prints */
            int end = L->bend > l ? L->bend : l, last = 0;
            for (int k = l + 1; k <= end; k++) {
                NLine *K = &cx->L[k];
                if (K->kind != FS_L_CODE || K->cont) continue;
                last = k;
                const char *s = strstr(K->a, "Some {");
                if (s && s < K->b && !f.opt) {
                    char fs[16][32];
                    int nfs = 0;
                    for (const char *c = s + 6; c < K->b && *c != '}' && nfs < 16;) {
                        while (c < K->b && (isspace((unsigned char)*c) || *c == ';')) c++;
                        const char *ne = c;
                        while (ne < K->b && wordCh(*ne)) ne++;
                        if (ne == c) break;
                        snprintf(fs[nfs++], 32, "%.*s", (int)(ne - c), c);
                        while (ne < K->b && *ne != ';' && *ne != '}') ne++;
                        c = ne;
                    }
                    NTy *ty = tyWithFields(cx, fs, nfs);
                    if (ty) {
                        f.opt = true;
                        snprintf(f.optTy, sizeof(f.optTy), "%s", ty->name);
                        snprintf(f.ret, sizeof(f.ret), "(%s, Bool)", f.optTy);
                    }
                }
            }
            if (!f.opt && last && (startsWord(cx->L[last].a, cx->L[last].b, "printfn") ||
                                   startsWord(cx->L[last].a, cx->L[last].b, "printf") ||
                                   startsWord(cx->L[last].a, cx->L[last].b, "for")))
                snprintf(f.ret, sizeof(f.ret), "Void");
        }
        f.line = l;
        f.end = L->bend > l ? L->bend : l;
        cx->f[cx->nf++] = f;
    }
    for (int l = 1; l <= cx->n; l++)
        if (cx->L[l].kind == FS_L_CODE && !cx->L[l].cont && cx->L[l].aeth) aethProc(cx, l);
}

static void translate(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    NBuf o;
    binit(&o, L->xl, sizeof(L->xl));
    cx->line = l;
    unsigned before = cx->forms;
    cx->forms = 0;
    cx->pre[0] = '\0';
    cx->built[0] = '\0';
    cx->agg[0] = '\0';
    cx->mapName[0] = '\0';
    int r = FS_R_FAIL;
    switch (L->open) {
    case FS_O_IF: r = xIfHead(cx, l, &o, false); break;
    case FS_O_ELIF: r = xIfHead(cx, l, &o, true); break;
    case FS_O_ELSE: r = xElse(cx, l, &o); break;
    case FS_O_FOR: r = xFor(cx, l, &o); break;
    case FS_O_WHILE: r = xWhile(cx, l, &o); break;
    case FS_O_PROC: r = xProcHead(cx, l, &o, L->why, sizeof(L->why)); break;
    case FS_O_ARM: r = xArm(cx, l, &o); break;
    case FS_O_NONE: r = xLine(cx, l, &o, L->why, sizeof(L->why)); break;
    default: break;
    }
    if (cx->pre[0] && r == FS_R_OK) r = FS_R_FAIL;
    cx->pre[0] = '\0';
    if (r == FS_R_OK) {
        size_t n = strlen(L->xl);
        while (n && L->xl[n - 1] == ' ') L->xl[--n] = '\0';
    }
    L->forms = cx->forms;
    cx->forms |= before;
    if (L->res == FS_R_SAME || !L->done) L->res = r;
    L->done = true;
}

/* each block's `}` on its last line */
static void closers(NCx *cx) {
    for (int o = cx->n; o >= 1; o--) {
        NLine *O = &cx->L[o];
        if (O->kind != FS_L_CODE || O->cont || !O->open || O->noCloser || O->inSpan) continue;
        if (O->next) continue;
        if (O->res != FS_R_OK && O->res != FS_R_SAME) continue;
        int e = O->bend;
        if (e < o || (e == o && !O->inlineBody)) continue;
        int nx = nextHead(cx, cx->L[e].lend ? cx->L[e].lend : e);
        /* the next line closes the block itself: a `}`, or an arm or `else` told as `} else {` */
        if (nx && cx->L[nx].ind <= O->ind &&
            (cx->L[nx].a[0] == '}' || (O->open == FS_O_AETH && !cx->L[nx].aeth && cx->L[nx].ind == O->ind &&
                                       (cx->L[nx].open == FS_O_ARM || cx->L[nx].open == FS_O_ELSE || cx->L[nx].open == FS_O_ELIF))))
            continue;
        if (O->open == FS_O_AETH) {
            int net = braceNet(O->a[0] == '}' ? O->a + 1 : O->a, O->b);
            for (int k = o + 1; k <= e; k++)
                if (cx->L[k].kind == FS_L_CODE && cx->L[k].aeth && cx->L[k].parent == o && !cx->L[k].open)
                    net += braceNet(cx->L[k].a, cx->L[k].b);
            if (net <= 0) continue;
        }
        int u = unitOf(cx, e);
        NLine *U = &cx->L[u];
        if (strlen(U->closeText) + 3 >= sizeof(U->closeText)) continue;
        strcat(U->closeText, " }");
    }
    for (int l = 1; l <= cx->n; l++) {
        NLine *L = &cx->L[l];
        if (!L->closeText[0] || L->res == FS_R_FAIL) continue;
        if (L->res == FS_R_SAME) {
            snprintf(L->xl, sizeof(L->xl), "%.*s", (int)(cx->L[L->lend].b - L->a), L->a);
            L->res = FS_R_OK;
        } else if (L->res == FS_R_DEL) {
            L->xl[0] = '\0';
            L->res = FS_R_OK;
        }
        size_t n = strlen(L->xl);
        const char *ct = L->closeText;
        if (!n) ct++;
        if (n + strlen(ct) + 1 < sizeof(L->xl)) strcat(L->xl, ct);
    }
}

static bool trailingOp(const char *a, const char *b) {
    static const char *const ops[] = { "|>", "&&", "||", "+", "::", "@", ",", "<-", NULL };
    for (int i = 0; ops[i]; i++)
        if (endsWith(a, b, ops[i])) return true;
    return false;
}

static bool leadingOp(const char *a, const char *b) {
    return startsWith(a, b, "|>") || startsWith(a, b, "&&") || startsWith(a, b, "||") || startsWith(a, b, "::");
}

/* an opener with its body on its own line, `| _ -> None` or `if c then x`:
 * the lines below it are not its block, however deep (a deleted `let main
 * argv =` leaves its body indented) */
static bool inlineOpen(NCx *cx, int l) {
    NLine *L = &cx->L[l];
    const char *a = L->a, *b = cx->L[L->lend].b;
    switch (L->open) {
    case FS_O_ARM: return !endsWith(a, b, "->");
    case FS_O_IF:
    case FS_O_ELIF: return !endsWord(a, b, "then");
    case FS_O_ELSE: return !spanIs(a, b, "else");
    case FS_O_FOR:
    case FS_O_WHILE: return !endsWord(a, b, "do");
    default: return false;
    }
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
        bool cmt = false;
        for (const char *c = a; c < b; c++) {
            if (*c == '"' || *c == '\'') {
                const char *e = skipLit(c, b);
                c = e > c ? e - 1 : c;
                continue;
            }
            if (*c == '/' && c + 1 < b && c[1] == '/') {
                const char *t = a;
                while (t < c && isspace((unsigned char)*t)) t++;
                if (t == c) break; /* a whole-line comment is Aether's own */
                b = c;
                cmt = true;
                break;
            }
        }
        (void)cmt;
        trim(&a, &b);
        L->a = a;
        L->b = b;
        L->kind = a < b ? FS_L_CODE : FS_L_BLANK;
        L->lend = l;
    }
    bool *pre = (bool *)calloc((size_t)n + 2, sizeof(bool));
    if (!pre) return NULL;
    for (int l = 1; l <= n; l++)
        if (cx->L[l].kind == FS_L_CODE) pre[l] = isAethLine(cx->L[l].a, cx->L[l].b);
    /* statements over several lines: open brackets, a trailing or leading
     * operator, or a `let x =` with its value below */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || startsWith(L->a, L->b, "//")) continue;
        bool valBlock = !pre[l] && (startsWord(L->a, L->b, "let") || startsWord(L->a, L->b, "type")) &&
                        L->b[-1] == '=' && !isProcHead(L->a, L->b);
        int depth = bracketNet(L->a, L->b, !pre[l]);
        int e = l;
        for (;;) {
            int k = e + 1;
            while (k <= n && (cx->L[k].kind != FS_L_CODE || startsWith(cx->L[k].a, cx->L[k].b, "//"))) k++;
            if (k > n) break;
            NLine *K = &cx->L[k], *E = &cx->L[e];
            bool more = depth > 0 || (!pre[l] && trailingOp(E->a, E->b)) || (!pre[l] && leadingOp(K->a, K->b)) ||
                        (valBlock && K->ind > L->ind);
            if (!more) break;
            K->cont = l;
            depth += bracketNet(K->a, K->b, !pre[l]);
            e = k;
        }
        L->lend = e;
        for (int k = l + 1; k < e; k++)
            if (!cx->L[k].cont) cx->L[k].cont = l;
        l = e;
    }
    free(pre);
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind == FS_L_CODE && !L->cont) L->aeth = isAethLine(L->a, cx->L[L->lend].b);
    }
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind == FS_L_CODE && !L->cont) L->open = openerOf(cx, l);
    }
    /* the blocks, by indentation */
    int stk[256], sp = 0, prevEnd = 0;
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || startsWith(L->a, L->b, "//")) continue;
        while (sp > 0 && cx->L[stk[sp - 1]].ind >= L->ind) {
            cx->L[stk[sp - 1]].bend = prevEnd;
            sp--;
        }
        L->parent = sp ? stk[sp - 1] : 0;
        if (L->open && inlineOpen(cx, l)) L->bend = L->lend;
        else if (L->open && sp < 256) stk[sp++] = l;
        prevEnd = L->lend;
    }
    while (sp > 0) {
        cx->L[stk[sp - 1]].bend = prevEnd;
        sp--;
    }
    /* the chains: `if` / `elif` / `else`, and a `match`'s arms */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->aeth) continue;
        int nx = nextHead(cx, L->bend > l ? L->bend : L->lend);
        if (!nx || cx->L[nx].ind != L->ind || cx->L[nx].aeth) continue;
        int k = cx->L[nx].open;
        bool ok = false;
        if (L->open == FS_O_IF || L->open == FS_O_ELIF) ok = k == FS_O_ELIF || k == FS_O_ELSE;
        else if (L->open == FS_O_ARM) ok = k == FS_O_ARM;
        if (ok) {
            L->next = nx;
            cx->L[nx].member = true;
        }
    }
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->aeth || L->open || !startsWord(L->a, L->b, "match") ||
            !endsWord(L->a, cx->L[L->lend].b, "with"))
            continue;
        int fa = nextHead(cx, L->lend);
        if (!fa || cx->L[fa].open != FS_O_ARM || cx->L[fa].member) continue;
        L->marm = fa;
        for (int m = fa; m; m = cx->L[m].next) cx->L[m].head = l;
    }
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->open != FS_O_ARM || L->member || L->head) continue;
        int h = 0;
        for (int k = l - 1; k >= 1 && !h; k--)
            if (cx->L[k].kind == FS_L_CODE && !cx->L[k].cont && !startsWith(cx->L[k].a, cx->L[k].b, "//")) h = k;
        if (!h || !cx->L[h].aeth || !aethMatchHead(cx, h)) continue;
        cx->L[h].marm = l;
        for (int m = l; m; m = cx->L[m].next) cx->L[m].head = h;
    }
    /* a last arm after an `if` chain that was its `match` */
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->open != FS_O_ARM || L->member || L->head) continue;
        int k = 0;
        for (int j = l - 1; j >= 1 && !k; j--) {
            NLine *J = &cx->L[j];
            if (J->kind != FS_L_CODE || J->cont || startsWith(J->a, J->b, "//")) continue;
            if (J->ind <= L->ind) k = j;
        }
        if (!k || cx->L[k].ind != L->ind || !cx->L[k].aeth) continue;
        const char *ka = cx->L[k].a, *kb = cx->L[cx->L[k].lend].b;
        if (startsWord(ka, kb, "if") || startsWith(ka, kb, "} else if ")) L->orphan = true;
    }
    prePass(cx);
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        cx->line = l;
        if (L->kind == FS_L_BLANK) {
            L->res = FS_R_SAME;
            continue;
        }
        if (L->cont || L->done) continue;
        cx->curProc = -1;
        for (int i = 0; i < cx->nf; i++)
            if (l > cx->f[i].line && l <= cx->f[i].end) cx->curProc = i;
        if (L->aeth) {
            cx->line = l;
            aethLearn(cx, l);
            NProc *f = procAt(cx, l);
            if (f)
                for (int i = 0; i < f->np; i++) addVs(cx, f->pn[i], f->pt[i], f->end);
            L->res = FS_R_SAME;
            L->done = true;
            continue;
        }
        translate(cx, l);
    }
    for (int l = 1; l <= n; l++) {
        NLine *L = &cx->L[l];
        if (L->kind != FS_L_CODE || L->cont || L->lend <= l || L->inSpan) continue;
        if (L->res == FS_R_OK || L->res == FS_R_DEL) markSpan(cx, l, L->lend, "statement");
        else
            for (int k = l + 1; k <= L->lend; k++) cx->L[k].res = L->res;
    }
    closers(cx);
    return cx;
}

/* ---- is it F#? ---- */

/* F#'s own marks, on lines that do not end with `;`: strong ones that no
 * other language has (`printfn`, `let mutable`, `open System`, `[<EntryPoint>]`,
 * `.TryParse(`, .NET's `.Split(` and `.Trim()`, `List.groupBy`, `List.choose`,
 * `List.averageBy`, `ResizeArray`) and weaker ones it shares with OCaml (`|>
 * List.`, `fun x ->`, `Some`, `[|`); OCaml's own (`Printf.printf`, `;;`,
 * `done`) say it is not F# */
bool aetherLooksLikeFSharp(const char *src) {
    if (!src) return false;
    int very = 0, strong = 0, weak = 0, arms = 0, aeth = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        /* OCaml's own, and other languages' */
        if (hasText(a, b, "Printf.") || hasText(a, b, "print_endline") || hasText(a, b, "print_string") ||
            hasText(a, b, "print_int") || hasText(a, b, "Hashtbl.") || startsWith(a, b, "let () =") ||
            endsWith(a, b, ";;") || endsWord(a, b, "in") || spanIs(a, b, "done") || spanIs(a, b, "begin") ||
            spanIs(a, b, "end") || startsWord(a, b, "def") || startsWith(a, b, "#include") || startsWord(a, b, "proc") ||
            startsWord(a, b, "echo") || startsWord(a, b, "func"))
            return false;
        char e = b[-1];
        if (e == ';' || e == '{' || e == '}') {
            aeth++;
            continue;
        }
        if (a[0] == '|' && a + 1 < b && a[1] == ' ' && hasText(a, b, "->")) arms++;
        static const char *const vm[] = { "printfn ", "printfn\"", "let mutable ", "open System", "[<EntryPoint>]", NULL };
        bool v = false;
        for (int i = 0; vm[i] && !v; i++)
            if (hasText(a, b, vm[i])) v = true;
        if (v) {
            very++;
            continue;
        }
        static const char *const sm[] = { ".TryParse(", ".Split(", ".Trim()", ".ToLower()", ".ToUpper()",
                                          "List.groupBy", "List.choose", "List.averageBy", "List.sumBy", "List.maxBy",
                                          "List.minBy", "List.sortBy", "List.countBy", "ResizeArray", "Dictionary<",
                                          "Seq.", NULL };
        bool st = false;
        for (int i = 0; sm[i] && !st; i++)
            if (hasText(a, b, sm[i])) st = true;
        if (st) {
            strong++;
            continue;
        }
        static const char *const wm[] = { "|> List.", "|> Array.", "fun ", " <- ", "Some ", "[|", " option =",
                                          "String.concat", NULL };
        for (int i = 0; wm[i]; i++)
            if (hasText(a, b, wm[i])) {
                weak++;
                break;
            }
    }
    return very >= 1 || strong >= 2 || (strong >= 1 && weak + arms >= 2) || (arms >= 1 && strong + weak >= 1) ||
           (arms >= 1 && aeth >= 5);
}

/* ---- the hint ---- */

/* the forms for lines the hint does not tell, most needed first */
static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { FS_F_PRINT, "`printfn \"%s: %d\" a n` is `fx { println(a, \": \", n); }`, and `%.1f` is `format_float(x, 1)`" },
    { FS_F_OPTION, "a function that gives `T option` gives a pair, `-> (T, Bool)`: `Some x` is `ret (x, true);` and "
                "`None` is `ret (new T { }, false);`; `match f x with Some r ->` is `let (r, rOk) = f(x); if rOk {`" },
    { FS_F_PARSE, "`match Double.TryParse(s) with | true, v ->` is `let (v, vOk) = try_parse_real(s); if vOk {`, and "
               "`Int32.TryParse` is `try_parse_int`" },
    { FS_F_MATCH, "a `match` is an `if` chain: `match parts with | [| a; b |] ->` is `if length(parts) == 2 { let a: Text "
               "= parts[0]; let b: Text = parts[1];`, and `| _ ->` is `} else {`" },
    { FS_F_MAP, "`Dictionary<string, int>()` is `{}`, as in `let d: Map[Text, Int] = {};`, `dict [ \"a\", 1 ]` is "
             "`{\"a\": 1}`, `d.[k] <- v` is `d[k] = v;`, `d.ContainsKey(k)` is `has(d, k)`, `match d.TryGetValue(k) with | "
             "true, v ->` is `let vOk: Bool = has(d, k); if vOk { let v: V = d[k];`, and `for KeyValue(k, v) in d do` is `loop k in keys(d) { let v: "
             "V = d[k];`" },
    { FS_F_GROUP, "`List.groupBy (fun r -> r.K) xs` is a map of lists: `let groups: Map[Text, T[]] = {}; loop r in xs { if "
               "!has(groups, r.K) { groups[r.K] = []; } groups[r.K] = groups[r.K] + [r]; }`, and `for (k, rs) in groups "
               "do` is `loop k in sorted(keys(groups)) { let rs: T[] = groups[k];`" },
    { FS_F_PIPE, "a pipeline step is a loop: `xs |> List.map (fun r -> r.F)` is `let fs: T[] = []; loop r in xs { fs = fs + "
              "[r.F]; }`, and `List.filter`, `List.exists` and `List.choose` are loops too; `List.min`, `List.max` and "
              "`List.sum` are `min_of`, `max_of` and `sum`" },
    { FS_F_SORT, "`List.sortBy (fun r -> r.F) xs` is `sorted_by(xs, \"F\")`, and `List.maxBy (fun r -> r.F) xs` is "
              "`sorted_by_desc(xs, \"F\")[0]`, each sort stable" },
    { FS_F_SORTKEY, "a sort by a computed value, such as a mean, is a sort by a field: a type `type Row { key: Text; mean: "
                 "Real; }`, a list of them, then `rows = sorted_by_desc(sorted_by(rows, \"key\"), \"mean\");`" },
    { FS_F_FUN, "`let f (a: int) : float =` is `fn f(a: Int) -> Real {`, and its last value `x` is `ret x;`" },
    { FS_F_BLOCK, "a block is in braces, not by indentation: `for x in xs do` is `loop x in xs {`, `if c then` is "
               "`if c {`, `elif c then` is `} else if c {`, `else` is `} else {`, and a block ends with `}`; `if c then a "
               "else b` as a value is `if c { a } else { b }`" },
    { FS_F_TYPE, "`type R = { Name: string; N: int }` is `type R { Name: Text; N: Int; }`, and `{ Name = s; N = 1 }` is "
              "`new R { Name: s, N: 1 }`" },
    { FS_F_DECL, "`let x = 0` and `let mutable x = 0` are `let x: Int = 0;`, with `int` as `Int`, `float` as `Real`, "
              "`string` as `Text` and `T list` as `T[]`, and `x <- e` is `x = e;`" },
    { FS_F_LIST, "`[ a; b ]` is `[a, b]`, and `x :: xs` is `[x] + xs`" },
    { FS_F_METHOD, "`s.Trim()` is `trim(s)`, `s.ToLower()` is `lower(s)`, `s.Split(',')` is `split(s, \",\")`, "
                "`xs.Length` is `length(xs)`, and `String.concat sep xs` is `join(xs, sep)`" },
    { FS_F_FMT, "`sprintf \"%d\" n` is `int_to_text(n)`, and `$\"{a}: {b}\"` is `a + \": \" + b`" },
    { FS_F_OP, "`=` and `<>` in a test are `==` and `!=`, `not` is `!`, and `^` on texts is `+`" },
    { FS_F_CONV, "`float n` is `real(n)`, and `int x` is `int(x)`" },
    { FS_F_LAMBDA, "Aether passes no functions: a `fun x -> ...` is the loop it stands for" },
    { FS_F_MAIN, "`[<EntryPoint>]` and `let main argv =` go: an Aether program runs its lines from the top" },
    { FS_F_OPEN, "`open System` goes: Aether's builtins need no `open`" },
};

typedef struct {
    int line;
    bool del;
} NTold;

static void putLines(NBuf *h, NCx *cx, int l) {
    if (cx->L[l].spanEnd > l) bputf(h, "%d to %d", l, cx->L[l].spanEnd);
    else bputf(h, "%d", l);
}
static const char *fsHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1 || !aetherLooksLikeFSharp(src)) return NULL;
    if (src == g_fsLastSrc && strlen(src) == g_fsLastLen && line == g_fsLastLine) {
        snprintf(g_fsHint, sizeof(g_fsHint), "this is F#: the hint above tells line %d.", line);
        return g_fsHint;
    }
    NCx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    if (getenv("AETHER_FSHARP_DEBUG"))
        for (int l = 1; l <= cx->n; l++)
            fprintf(stderr, "fs %3d %c %s\n", l, "SODF"[cx->L[l].res & 3],
                    cx->L[l].res == FS_R_OK ? cx->L[l].xl : cx->L[l].res == FS_R_DEL ? cx->L[l].why : "");
    int target = line;
    int delLead = 0;
    if (cx->L[line].res == FS_R_DEL) {
        int l = unitOf(cx, line);
        if (l != line && cx->L[l].res == FS_R_OK) target = l;
        else {
            delLead = l;
            target = 0;
            for (int k = 1; k <= cx->n && !target; k++)
                if (cx->L[k].res == FS_R_OK && !cx->L[k].inSpan) target = k;
            if (!target && !delLead) return NULL;
        }
    } else if (cx->L[line].res != FS_R_OK) {
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == FS_L_BLANK) continue;
            if (cx->L[l].res == FS_R_OK && !cx->L[l].inSpan) target = l;
            break;
        }
        if (!target)
            for (int l = 1; l <= cx->n && !target; l++)
                if (cx->L[l].res == FS_R_OK && !cx->L[l].inSpan) target = l;
        if (!target && cx->L[line].res != FS_R_FAIL) return NULL;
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
            if (told[l] || L->res != FS_R_OK || L->inSpan || total + strlen(L->xl) > 1100) continue;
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
        if (told[l] || L->res == FS_R_SAME || L->res == FS_R_FAIL || L->inSpan || L->cont) continue;
        if (L->res == FS_R_DEL) {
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
        if (told[l] || L->res != FS_R_DEL || L->inSpan || !L->usedTo) continue;
        bool all = true;
        for (int u = L->usedFrom; u <= L->usedTo && all; u++)
            if (cx->L[u].res == FS_R_OK && !told[u]) all = false;
        if (!all) continue;
        items[ni].line = l;
        items[ni].del = true;
        ni++;
        told[l] = true;
        for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
    }
    NBuf h;
    binit(&h, g_fsHint, sizeof(g_fsHint));
    NLine *F = &cx->L[target];
    if (delLead && delEnd > delLead)
        bputf(&h, "this is F#: delete lines %d to %d: %s.", delLead, delEnd, cx->L[delLead].why);
    else if (delLead) bputf(&h, "this is F#: delete line %d: %s.", delLead, cx->L[delLead].why);
    else if (!target) bput(&h, "this is F#:");
    else if (target == line && F->spanEnd <= target) bputf(&h, "this is F#: in Aether the line is `%s`.", F->xl);
    else {
        bput(&h, "this is F#: in Aether line");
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
        bputf(&h, " %s F# %s: in Aether %s `%s`.", cx->L[l].spanEnd > l ? "are" : "is", delLead ? "as well" : "too",
              cx->L[l].spanEnd > l ? "they are" : "it is", cx->L[l].xl);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putLines(&h, cx, items[rest[i]].line);
        }
        bputf(&h, " are F# %s: in Aether they are ", delLead ? "as well" : "too");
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
        if (L->kind == FS_L_BLANK || L->inSpan || L->cont || (L->res != FS_R_OK && L->res != FS_R_FAIL)) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
    }
    if (more) {
        bool only = !target && !delLead && !ni;
        if (more == 1 && cx->L[firstMore].spanEnd > firstMore)
            bputf(&h, only ? " lines %d to %d are still F#" : " Lines %d to %d are F# as well", firstMore,
                  cx->L[firstMore].spanEnd);
        else if (more == 1) bputf(&h, only ? " line %d is still F#" : " Line %d is F# as well", firstMore);
        else bputf(&h, only ? " %d lines, %d to %d, are still F#" : " %d more lines, %d to %d, are still F#", more,
                   firstMore, lastMore);
        int nf = 0;
        unsigned shown = 0;
        unsigned pending = 0;
        for (int l = 1; l <= cx->n; l++) {
            NLine *L = &cx->L[l];
            if (told[l] || L->kind == FS_L_BLANK || L->inSpan || L->cont || (L->res != FS_R_OK && L->res != FS_R_FAIL)) continue;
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
        g_fsLastSrc = src;
        g_fsLastLen = strlen(src);
        g_fsLastLine = line;
    }
    return g_fsHint;
}

const char *aetherFSharpLineHint(int line) { return fsHint(line); }
